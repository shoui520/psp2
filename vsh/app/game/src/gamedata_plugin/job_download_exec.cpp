#include <vsh/app/online_storage/src/np_ubs.h>
#include "gamedata_jobs.h"
#include "gamedata_plugin.h"

#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <rtc.h>
#include <appmgr.h>
#include <thread/thread.h>
#include <common/char_encoding.h>
#include <file/localfile.h>
#include <file/openurl.h>
#include <graphics/surface/surface.h>
#include <widget/w_box.h>
#include <widget/w_dialog.h>
#include <widget/w_progress_bar.h>
#include <widget/w_text.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <livespace_db/lsdb_keys.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <plugins.h>

typedef void (*PlusTransferProgressCb)(SceUInt64 transferred, SceUInt64 total, void *userData);
typedef void (*DaProgressCallback)(SceUInt64 current, SceUInt64 total, void *userData);

extern "C" {
int32_t sceAppMgrGetRunningAppIdListForShell(SceUID *appIdList, int32_t maxCount);
int32_t sceAppMgrGetNameById(SceUID appId, char *name);
}

int plusInitializeServices(SceUInt16 initFlags, int reserved, SceUInt8 loadLanguage);
int plusTerminateServices(SceUInt16 termFlags);
int plusCancelActiveTransfer(void);
int plusFindServerListEntry(const char *titleId, SceNpUbsSaveDataEntry *outEntry,
			    bool *outCorrupted);
int plusDownloadIconToCache(const char *titleId, paf::string &outPath, paf::job::JobItem *job,
			    bool *outCorrupted);
int plusDownloadSaveData(const char *titleId, int reserved, SceUInt64 dataLimit,
			 DaProgressCallback extractCb, void *extractUserData,
			 PlusTransferProgressCb downloadCb, void *downloadUserData,
			 bool *outCorrupted);
SceUInt64 plusGetLastRequiredSpace(void);
extern "C" SceInt32 plusRemoveAutoUploadSavedataEntry(const char *dirName, SceUInt8 *outCorrupted);

paf::string gamedataGetLocalizedTitle(const char *titleId);
void gamedataSetupIconLoadOption(int32_t mode, paf::graph::Surface::LoadOption *opt);
int32_t gamedataUnlockAndCleanBackup(const char *titleId, const bool *deleteAllUsers);

#define GAMEDATA_ERR_CANCELED		((int32_t)0x80104806)
#define GAMEDATA_ERR_APP_RUNNING	((int32_t)0x8010481C)
#define GAMEDATA_ERR_STORAGE_FULL	((int32_t)0x801048DE)
#define PLUS_ERR_HTTP_ABORT		((int32_t)0x80550707)
#define PLUS_ERR_TRANSFER_CANCEL	((int32_t)0x801048C8)

static const paf::ui::Dialog::PartsList s_downloadDialogParts[] = {
	{ 1,  paf::IDParam(0xD0791765u) },
	{ 2,  paf::IDParam(0xBC6FB8CBu) },
	{ 12, paf::IDParam(0x5049F5E4u) },
	{ 5,  paf::IDParam(0xD52D6A9Eu) },
	{ 18, paf::IDParam(0x8EED7923u) },
	{ 19, paf::IDParam(0x71D8557Bu) },
	{ 0,  paf::IDParam() }
};

static PlusDownloadOverwriteCheckJob *s_activeDownloadJob = NULL;

class DownloadExecCancelConfirmHandler : public CommonGuiDialogHandler {
public:
	DownloadExecCancelConfirmHandler(bool *cancelFlag, PlusDownloadOverwriteCheckJob *job)
		: m_cancelFlag(cancelFlag), m_job(job)
	{
	}

	virtual ~DownloadExecCancelConfirmHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 4) {
			if (m_cancelFlag != NULL)
				*m_cancelFlag = false;
			if (m_job != NULL)
				m_job->Cancel();
			plusCancelActiveTransfer();
		} else if (button == 5) {
			SceCommonGuiDialog_BC311DC0(dialogId);
		}
	}

private:
	bool *m_cancelFlag;
	PlusDownloadOverwriteCheckJob *m_job;
};

class DownloadExecProgressCancelHandler : public CommonGuiDialogHandler {
public:
	DownloadExecProgressCancelHandler(paf::Plugin *plugin, bool *cancelFlag,
					  int32_t *confirmId, PlusDownloadOverwriteCheckJob *job)
		: m_plugin(plugin), m_cancelFlag(cancelFlag), m_confirmId(confirmId), m_job(job)
	{
	}

	virtual ~DownloadExecProgressCancelHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)dialogId;
		(void)button;
		CommonGuiLayoutDialogParam param;
		const wchar_t *msg = m_plugin->GetString(paf::IDParam(0xAE9CEA4Du));
		param.text = (msg != NULL) ? msg : L"";
		param.layout = SceCommonGuiDialog_6CD802FC;
		param.handler = new DownloadExecCancelConfirmHandler(m_cancelFlag, m_job);
		*m_confirmId = SceCommonGuiDialog_CCFCD9A6(&param);
	}

private:
	paf::Plugin *m_plugin;
	bool *m_cancelFlag;
	int32_t *m_confirmId;
	PlusDownloadOverwriteCheckJob *m_job;
};

void PlusDownloadOverwriteCheckJob::UpdateProgressBar()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_progressDialogId, 18);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	if (w == NULL)
		return;

	paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(w);
	float dlPart = 0.0f;
	float extPart = 0.0f;
	if (m_barCurDownloadTotal > 0) {
		float ratio = static_cast<float>(m_barCurDownloadDone) /
			      static_cast<float>(m_barCurDownloadTotal);
		if (ratio > 1.0f)
			ratio = 1.0f;
		dlPart = ratio * 0.8f;
	}
	if (m_barCurExtractTotal > 0) {
		float ratio = static_cast<float>(m_barCurExtractDone) /
			      static_cast<float>(m_barCurExtractTotal);
		if (ratio > 1.0f)
			ratio = 1.0f;
		extPart = ratio * 0.2f;
	}

	float totalWork = static_cast<float>(m_totalWorkBytes);
	float itemWeight = static_cast<float>(m_currentItemTotal) / totalWork;
	float basePct = (static_cast<float>(m_completedWorkBytes) / totalWork) * 100.0f;
	float curPct = ((extPart + dlPart) * itemWeight) * 100.0f;

	paf::thread::RMutex::main_thread_mutex.Lock();
	bar->SetValueAsync(basePct + curPct, true, paf::ui::ProgressBar::BAR_FORE);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

void PlusDownloadOverwriteCheckJob::UpdateRemainingTime(int64_t extraBytes)
{
	UpdateProgressBar();

	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (m_lastEtaTick + 5000000ULL > now.tick)
		return;
	m_lastEtaTick = now.tick;

	int64_t dlBytes = m_downloadBytesAccum + m_curDownloadBytes;
	int64_t extBytes = m_extractBytesAccum + m_curExtractBytes;

	float dlRate = 0.6f;
	if (dlBytes > 0) {
		dlRate = static_cast<float>(m_downloadTimeAccum + m_curDownloadTime) /
			 static_cast<float>(dlBytes);
	}
	int64_t dlRem = m_totalWorkBytes - (m_completedWorkBytes + m_curDownloadBytes);
	if (m_downloadFinished)
		dlRem = m_totalWorkBytes - (m_completedWorkBytes + m_currentItemTotal);
	if (dlRem < 0)
		dlRem = 0;

	float extRate = 20.0f;
	if (extBytes > 0) {
		extRate = static_cast<float>(m_extractTimeAccum + m_curExtractTime) /
			  static_cast<float>(extBytes);
	}
	int64_t extRem = m_totalWorkBytes + extraBytes - (m_completedWorkBytes + m_curExtractBytes);
	if (extRem < 0)
		extRem = 0;

	float remUs = static_cast<float>(dlRem) * dlRate + static_cast<float>(extRem) * extRate;
	if (remUs >= 0.0f) {
		float totalSec = remUs / 1000000.0f;
		paf::wstring etaText;
		int32_t secInt = static_cast<int32_t>(totalSec);
		if (totalSec < 120.0f) {
			wchar_t numBuf[32];
			sce_paf_swprintf(numBuf, 32, L"%d", secInt);
			const wchar_t *fmt = m_plugin->GetString(paf::IDParam(0x95954687u));
			etaText = shellFormatText(fmt, numBuf);
		} else {
			wchar_t numBuf[32];
			sce_paf_swprintf(numBuf, 32, L"%d", secInt / 60);
			const wchar_t *fmt = m_plugin->GetString(paf::IDParam(0x1F2827C8u));
			etaText = shellFormatText(fmt, numBuf);
		}
		paf::thread::RMutex::main_thread_mutex.Lock();
		paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_progressDialogId, 19);
		if (w != NULL)
			w->SetString(etaText);
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}
}

void PlusDownloadOverwriteCheckJob::OnDownloadProgress(uint64_t transferred, uint64_t total)
{
	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (transferred == 0 && total == 0) {
		SceRtcTick cur;
		sceRtcGetCurrentTick(&cur);
		m_lastProgressTick = cur.tick;
		return;
	}

	uint64_t delta = now.tick - m_lastProgressTick;
	m_curDownloadBytes = static_cast<int64_t>(transferred);
	m_curDownloadTime += static_cast<int64_t>(delta);
	m_barCurDownloadDone = static_cast<int64_t>(transferred);
	m_barCurDownloadTotal = static_cast<int64_t>(total);
	m_lastProgressTick = now.tick;

	UpdateRemainingTime(m_currentItemTotal);

	if (transferred >= total) {
		m_downloadFinished = true;
		m_downloadBytesAccum += m_curDownloadBytes;
		m_downloadTimeAccum += m_curDownloadTime;
		m_curDownloadBytes = 0;
		m_curDownloadTime = 0;
	}
}

PlusDownloadOverwriteCheckJob::PlusDownloadOverwriteCheckJob(
	paf::Plugin *plugin, paf::vector<PlusDownloadEntry *> *downloadList,
	paf::map<paf::string, AppDataMapEntry> *itemMap, DoneCallback cb, void *userData)
	: paf::job::JobItem("Job_DownloadExec", NULL),
	  m_plugin(plugin),
	  m_downloadList(downloadList),
	  m_itemMap(itemMap),
	  m_userData(userData),
	  m_callback(cb),
	  m_errors(),
	  m_cancelRequested(false),
	  m_progressDialogId(-1),
	  m_confirmDialogId(-1),
	  m_totalWorkBytes(0),
	  m_completedWorkBytes(0),
	  m_currentItemTotal(0)
{
	s_activeDownloadJob = this;
	sce_paf_memset(&m_barCurDownloadTotal, 0, 0x20);
}

PlusDownloadOverwriteCheckJob::~PlusDownloadOverwriteCheckJob()
{
	s_activeDownloadJob = NULL;
}

void PlusDownloadOverwriteCheckJob::Cancel()
{
	plusCancelActiveTransfer();
	paf::job::JobItem::Cancel();
}

bool gamedataIsAppRunning(const char *titleId);

extern bool gamedataIsParentAppRunning(const char *titleId);

int32_t PlusDownloadOverwriteCheckJob::CheckAppRunning(const char *titleId, bool *outHasMatch)
{
	*outHasMatch = false;
	SceNpUbsSaveDataEntry entry;
	sce_paf_memset(&entry, 0, sizeof(entry));
	int32_t ret = plusFindServerListEntry(titleId, &entry, NULL);
	if (ret < 0)
		return ret;

	paf::map<paf::string, AppDataMapEntry>::iterator it = m_itemMap->begin();
	for (; it != m_itemMap->end(); ++it) {
		paf::string prefix;
		paf::string dirName(entry.info.name);
		paf::string::size_type sep = dirName.find("_");
		if (sep != paf::string::npos)
			prefix = dirName.substr(0, sep);
		if (sce_paf_strncmp(it->second.saveDir.c_str(), prefix.c_str(), 15) == 0 &&
		    (gamedataIsAppRunning(it->first.c_str()) ||
		     gamedataIsParentAppRunning(it->first.c_str()))) {
			*outHasMatch = true;
			return ret;
		}
	}
	return ret;
}

int32_t PlusDownloadOverwriteCheckJob::LoadIconSurface(
	const char *titleId, paf::intrusive_ptr<paf::graph::Surface> *outIcon)
{
	paf::string iconPath;
	int32_t ret = plusDownloadIconToCache(titleId, iconPath, this, NULL);
	if (ret != 0)
		return ret;

	paf::OpenUrl url;
	url.RegisterOpenFunc(paf::LocalFile::OpenUrl);
	int32_t err = 0;
	paf::common::SharedPtr<paf::File> file = url.Open(iconPath.c_str(), 1, 0, &err);
	paf::graph::Surface::LoadOption opt;
	gamedataSetupIconLoadOption(0, &opt);
	paf::intrusive_ptr<paf::graph::Surface> surf =
		paf::graph::Surface::Load(m_plugin->m_surface_pool, file, &opt);
	*outIcon = surf;
	return 0;
}

void PlusDownloadOverwriteCheckJob::OpenProgressDialog(
	const char *titleId, paf::intrusive_ptr<paf::graph::Surface> icon,
	int32_t curIndex, int32_t totalCount)
{
	(void)titleId;
	(void)icon;
	(void)curIndex;
	(void)totalCount;
	CommonGuiLayoutDialogParam param;
	const wchar_t *msg = m_plugin->GetString(paf::IDParam(0x0B83467Cu));
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_95087497;
	param.handler = new DownloadExecProgressCancelHandler(m_plugin, &m_cancelRequested,
							      &m_confirmDialogId, this);
	m_progressDialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	paf::ui::Widget *dlgWidget = SceCommonGuiDialog_8947FC23(m_progressDialogId, 4);
	if (dlgWidget != NULL && dlgWidget->IsInherit(paf::ui::Dialog::TypeName())) {
		paf::ui::Dialog *dlg = static_cast<paf::ui::Dialog *>(dlgWidget);
		paf::ui::Widget *oldText = dlg->FindChild(paf::IDParam(0x66EA7A2Fu), 0);
		if (oldText != NULL) {
			paf::ui::Widget *boxA = dlg->FindChild(paf::IDParam(0xA937E21Du), 0);
			if (boxA != NULL && !boxA->IsInherit(paf::ui::Box::TypeName()))
				boxA = NULL;
			paf::ui::Widget *boxB = dlg->FindChild(paf::IDParam(0xB73334A0u), 0);
			if (boxB != NULL && !boxB->IsInherit(paf::ui::Box::TypeName()))
				boxB = NULL;
			if (boxA != NULL && boxB != NULL) {
				paf::Plugin::TemplateOpenParam openParam;
				openParam.sibling = boxB;
				if (m_plugin->TemplateOpen(boxA, paf::IDParam(0x070F708Au),
							   openParam) >= 0) {
					dlg->SetPartsList(s_downloadDialogParts);
					oldText->DestroyWidget();
					paf::ui::Widget *iconWidget =
						dlg->FindChild(paf::IDParam(0xD52D6A9Eu), 0);
					if (iconWidget != NULL)
						iconWidget->Hide(0.0f, 0.0f);
				}
			}
		}
	}

	paf::ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(m_progressDialogId, 18);
	if (barWidget != NULL) {
		paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(barWidget);
		bar->SetLabelMode(paf::ui::ProgressBar::LABEL_MODE_PERCENTAGE);
		bar->SetMaxValue(100.0f);
		bar->SetValue(0.0f, true, paf::ui::ProgressBar::BAR_FORE);
	}
}

int32_t PlusDownloadOverwriteCheckJob::Run()
{
	int32_t ret = plusInitializeServices(0x18E, 0, 0);
	bool anyStarted = false;
	bool storageFull = false;

	if (ret >= 0 && m_downloadList != NULL && !m_downloadList->empty()) {
		int32_t totalActive = 0;
		for (paf::vector<PlusDownloadEntry *>::iterator it = m_downloadList->begin();
		     it != m_downloadList->end(); ++it) {
			PlusDownloadEntry *entry = *it;
			if (entry->state != 3) {
				m_totalWorkBytes += static_cast<int64_t>(entry->fileSize);
				++totalActive;
			}
		}

		int32_t curIdx = 0;
		for (paf::vector<PlusDownloadEntry *>::iterator it = m_downloadList->begin();
		     it != m_downloadList->end(); ++it) {
			PlusDownloadEntry *entry = *it;
			if (entry->state == 3)
				continue;

			++curIdx;
			m_currentItemTotal = static_cast<int64_t>(entry->fileSize);
			m_downloadFinished = false;

			SceNpUbsSaveDataEntry cloudEntry;
			sce_paf_memset(&cloudEntry, 0, sizeof(cloudEntry));
			plusFindServerListEntry(entry->saveDataDirName, &cloudEntry, NULL);

			paf::intrusive_ptr<paf::graph::Surface> icon;
			LoadIconSurface(entry->saveDataDirName, &icon);
			paf::string titleName = gamedataGetLocalizedTitle(entry->saveDataDirName);

			if (m_progressDialogId < 0) {
				OpenProgressDialog(entry->saveDataDirName, icon, curIdx,
						   totalActive);
			} else {
				paf::thread::RMutex::main_thread_mutex.Lock();
				paf::ui::Widget *textW =
					SceCommonGuiDialog_8947FC23(m_progressDialogId, 2);
				if (textW != NULL) {
					paf::wstring wTitle;
					paf::common::Utf8ToUtf16(titleName, &wTitle, 0);
					textW->SetString(wTitle);
				}
				paf::ui::Widget *iconW =
					SceCommonGuiDialog_8947FC23(m_progressDialogId, 5);
				if (iconW != NULL) {
					iconW->SetTexture(icon);
					if (iconW->GetColor().extract_w() < 0.02f)
						iconW->Show(0xFF, NULL, NULL, 0.0f);
				}
				if (totalActive > 1) {
					paf::ui::Widget *cntW =
						SceCommonGuiDialog_8947FC23(m_progressDialogId, 12);
					if (cntW != NULL) {
						wchar_t curBuf[32];
						wchar_t totBuf[32];
						sce_paf_swprintf(curBuf, 32, L"%d", curIdx);
						sce_paf_swprintf(totBuf, 32, L"%d", totalActive);
						const wchar_t *fmt =
							m_plugin->GetString(paf::IDParam(0x0EE5CF9Du));
						paf::wstring text =
							shellFormatText(fmt, curBuf, totBuf);
						cntW->SetString(text);
					}
				}
				paf::thread::RMutex::main_thread_mutex.Unlock();
			}

			bool appRunning = false;
			ret = CheckAppRunning(entry->saveDataDirName, &appRunning);
			if (appRunning) {
				ret = GAMEDATA_ERR_APP_RUNNING;
			} else if (ret >= 0) {
				anyStarted = true;
				if (storageFull) {
					ret = GAMEDATA_ERR_STORAGE_FULL;
				} else {
					ret = plusDownloadSaveData(entry->saveDataDirName,
								   0, 0,
								   DownloadProgressCb, this,
								   ExtractProgressCb, this, NULL);
				}
			}

			if (ret == PLUS_ERR_HTTP_ABORT || ret == PLUS_ERR_TRANSFER_CANCEL)
				break;

			if (ret != 0) {
				if (ret == GAMEDATA_ERR_STORAGE_FULL)
					storageFull = true;
				PlusOverwriteItem errItem;
				errItem.itemType = 0;
				errItem.contentId = entry->saveDataDirName;
				errItem.flags = ret;
				errItem.size = plusGetLastRequiredSpace();
				m_errors.push_back(errItem);
			}

			m_barCurExtractDone = m_currentItemTotal;
			UpdateProgressBar();
			plusRemoveAutoUploadSavedataEntry(entry->saveDataDirName, NULL);
			if (ret == 0) {
				bool unlocked = false;
				gamedataUnlockAndCleanBackup(entry->saveDataDirName, &unlocked);
			}

			if (IsCanceled() || m_cancelRequested) {
				ret = GAMEDATA_ERR_CANCELED;
				break;
			}

			m_completedWorkBytes += static_cast<int64_t>(entry->fileSize);
			m_downloadBytesAccum += m_curExtractBytes;
			m_downloadTimeAccum += m_curExtractTime;
			m_curDownloadBytes = 0;
			m_curDownloadTime = 0;
			m_curExtractBytes = 0;
			m_curExtractTime = 0;
			m_barCurDownloadTotal = 0;
			m_barCurDownloadDone = 0;
			m_barCurExtractTotal = 0;
			m_barCurExtractDone = 0;
		}
	}

	if (!IsCanceled() && anyStarted) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_progressDialogId, 18);
		paf::thread::RMutex::main_thread_mutex.Unlock();
		if (w != NULL) {
			paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(w);
			paf::thread::RMutex::main_thread_mutex.Lock();
			bar->SetValueAsync(100.0f, true, paf::ui::ProgressBar::BAR_FORE);
			paf::thread::RMutex::main_thread_mutex.Unlock();

			wchar_t numBuf[32];
			sce_paf_swprintf(numBuf, 32, L"%d", 0);
			const wchar_t *fmt = m_plugin->GetString(paf::IDParam(0x95954687u));
			paf::wstring etaText = shellFormatText(fmt, numBuf);

			paf::thread::RMutex::main_thread_mutex.Lock();
			paf::ui::Widget *etaW = SceCommonGuiDialog_8947FC23(m_progressDialogId, 19);
			if (etaW != NULL)
				etaW->SetString(etaText);
			paf::thread::RMutex::main_thread_mutex.Unlock();
			paf::thread::Sleep(500);
		}
	}

	if (m_progressDialogId >= 0 || m_confirmDialogId >= 0) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		if (m_confirmDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_confirmDialogId);
			m_confirmDialogId = -1;
		}
		if (m_progressDialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_progressDialogId);
			m_progressDialogId = -1;
		}
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}

	plusTerminateServices(0x18E);
	if (!m_errors.empty())
		ret = 2;
	return ret;
}

void PlusDownloadOverwriteCheckJob::Finish(int result)
{
	if (IsCanceled() && result != 1)
		result = 1;
	if (m_callback != NULL)
		m_callback(result, m_errors, m_userData);
}

void PlusDownloadOverwriteCheckJob::ExtractProgressCb(uint64_t extracted, uint64_t total,
						      void *userData)
{
	(void)userData;
	PlusDownloadOverwriteCheckJob *job = s_activeDownloadJob;
	if (job == NULL)
		return;

	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (extracted == 0 && total == 0) {
		SceRtcTick cur;
		sceRtcGetCurrentTick(&cur);
		job->m_lastProgressTick = cur.tick;
		return;
	}

	if (extracted < total) {
		uint64_t delta = now.tick - job->m_lastProgressTick;
		job->m_curExtractBytes = static_cast<int64_t>(extracted);
		job->m_barCurExtractDone = static_cast<int64_t>(extracted);
		job->m_barCurExtractTotal = static_cast<int64_t>(total);
		job->m_curExtractTime += static_cast<int64_t>(delta);
	}
	job->m_lastProgressTick = now.tick;
	job->UpdateRemainingTime(static_cast<int64_t>(total));

	if (extracted == total) {
		job->m_extractBytesAccum += job->m_curExtractBytes;
		job->m_extractTimeAccum += job->m_curExtractTime;
		job->m_curExtractBytes = 0;
		job->m_curExtractTime = 0;
	}
}

void PlusDownloadOverwriteCheckJob::DownloadProgressCb(uint64_t transferred, uint64_t total,
						       void *userData)
{
	(void)userData;
	if (s_activeDownloadJob != NULL)
		s_activeDownloadJob->OnDownloadProgress(transferred, total);
}
