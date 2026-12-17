#include "gamedata_jobs.h"
#include "gamedata_plugin.h"

#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <rtc.h>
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
#include <vsh/app/online_storage/src/plus_auto_upload.h>

struct PlusSaveAppTarget {
	char saveDataDirName[16];
	char titleId[16];
	char extra[64];
	int32_t storageType;
};

typedef void (*PlusTransferProgressCb)(uint64_t transferred, uint64_t total, void *userData);

int plusInitializeServices(uint16_t initFlags, int reserved, uint8_t loadLanguage);
int plusTerminateServices(uint16_t termFlags);
int plusCancelActiveTransfer(void);
int plusUploadSaveData(const PlusSaveAppTarget *target, int reserved, uint64_t dataLimit,
		       int skipPrecheck, PlusTransferProgressCb archiveCb, void *archiveUserData,
		       PlusTransferProgressCb uploadCb, void *uploadUserData,
		       bool *outCorrupted);
uint64_t plusGetLastRequiredSpace(void);

#define GAMEDATA_ERR_CANCELED		((int32_t)0x80104806)
#define GAMEDATA_ERR_STORAGE_FULL	((int32_t)0x801048DE)
#define PLUS_ERR_HTTP_ABORT		((int32_t)0x80550707)
#define PLUS_ERR_TRANSFER_CANCEL	((int32_t)0x801048C8)

paf::string gamedataGetLocalizedTitle(const char *titleId);
void gamedataSetupIconLoadOption(int32_t mode, paf::graph::Surface::LoadOption *opt);
void gamedataLockSaveData(const char *titleId);
int32_t gamedataUnlockAndCleanBackup(const char *titleId, const bool *deleteAllUsers);

extern int32_t g_plusAutoUploadExpectedCount;

static const paf::ui::Dialog::PartsList s_uploadDialogParts[] = {
	{ 1,  paf::IDParam(0xD0791765u) },
	{ 2,  paf::IDParam(0xBC6FB8CBu) },
	{ 12, paf::IDParam(0x5049F5E4u) },
	{ 5,  paf::IDParam(0xD52D6A9Eu) },
	{ 18, paf::IDParam(0x8EED7923u) },
	{ 19, paf::IDParam(0x71D8557Bu) },
	{ 0,  paf::IDParam() }
};

static PlusOverwriteCheckJob *s_activeUploadJob = NULL;

class UploadExecCancelConfirmHandler : public CommonGuiDialogHandler {
public:
	UploadExecCancelConfirmHandler(bool *cancelFlag, PlusOverwriteCheckJob *job)
		: m_cancelFlag(cancelFlag), m_job(job)
	{
	}

	virtual ~UploadExecCancelConfirmHandler() {}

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
	PlusOverwriteCheckJob *m_job;
};

class UploadExecProgressCancelHandler : public CommonGuiDialogHandler {
public:
	UploadExecProgressCancelHandler(paf::Plugin *plugin, bool *cancelFlag,
					int32_t *confirmId, PlusOverwriteCheckJob *job)
		: m_plugin(plugin), m_cancelFlag(cancelFlag), m_confirmId(confirmId), m_job(job)
	{
	}

	virtual ~UploadExecProgressCancelHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)dialogId;
		(void)button;
		CommonGuiLayoutDialogParam param;
		const wchar_t *msg = m_plugin->GetString(paf::IDParam(0xAE9CEA4Du));
		param.text = (msg != NULL) ? msg : L"";
		param.layout = SceCommonGuiDialog_6CD802FC;
		param.handler = new UploadExecCancelConfirmHandler(m_cancelFlag, m_job);
		*m_confirmId = SceCommonGuiDialog_CCFCD9A6(&param);
	}

private:
	paf::Plugin *m_plugin;
	bool *m_cancelFlag;
	int32_t *m_confirmId;
	PlusOverwriteCheckJob *m_job;
};

void PlusOverwriteCheckJob::UpdateProgressBar()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_progressDialogId, 18);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	if (w == NULL)
		return;

	paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(w);
	float arcPart = 0.0f;
	float ulPart = 0.0f;
	if (m_barCurArchiveTotal > 0) {
		float ratio = static_cast<float>(m_barCurArchiveDone) /
			      static_cast<float>(m_barCurArchiveTotal);
		if (ratio > 1.0f)
			ratio = 1.0f;
		arcPart = ratio * 0.1f;
	}
	if (m_barCurUploadTotal > 0) {
		float ratio = static_cast<float>(m_barCurUploadDone) /
			      static_cast<float>(m_barCurUploadTotal);
		if (ratio > 1.0f)
			ratio = 1.0f;
		ulPart = ratio * 0.9f;
	}

	float totalWork = static_cast<float>(m_totalWorkBytes);
	float itemWeight = static_cast<float>(m_currentItemTotal) / totalWork;
	float basePct = (static_cast<float>(m_completedWorkBytes) / totalWork) * 100.0f;
	float curPct = ((ulPart + arcPart) * itemWeight) * 100.0f;

	paf::thread::RMutex::main_thread_mutex.Lock();
	bar->SetValueAsync(basePct + curPct, true, paf::ui::ProgressBar::BAR_FORE);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

void PlusOverwriteCheckJob::UpdateEtaAndProgress(int64_t extraBytes)
{
	UpdateProgressBar();

	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (m_lastEtaTick + 5000000ULL > now.tick)
		return;
	m_lastEtaTick = now.tick;

	int64_t arcBytes = m_archiveBytesAccum + m_curArchiveBytes;
	int64_t arcDone = m_archiveDoneBytes + m_curArchiveBytes;
	int64_t ulBytes = m_uploadBytesAccum + m_curUploadBytes;

	float arcRate;
	int64_t arcRem;
	if (arcBytes <= 0) {
		arcRem = m_archiveTotalBytes - arcDone;
		if (arcRem < 0)
			arcRem = 0;
		arcRate = 20.0f;
	} else {
		arcRem = m_archiveTotalBytes + extraBytes - m_currentArchiveEstimate - arcDone;
		if (arcRem < 0)
			arcRem = 0;
		arcRate = static_cast<float>(m_archiveTimeAccum + m_curArchiveTime) /
			  static_cast<float>(arcBytes);
	}

	float ulRate;
	int64_t ulRem;
	if (ulBytes <= 0) {
		ulRem = m_uploadTotalBytes - (m_uploadDoneBytes + m_curUploadBytes);
		if (ulRem < 0)
			ulRem = 0;
		ulRate = 0.6f;
	} else {
		ulRate = static_cast<float>(m_uploadTimeAccum + m_curUploadTime) /
			 static_cast<float>(ulBytes);
		if (m_uploadFinished) {
			ulRem = m_uploadTotalBytes - (m_uploadDoneBytes + m_currentUploadEstimate);
			if (ulRem < 0)
				ulRem = 0;
		} else {
			ulRem = m_uploadTotalBytes - (m_uploadDoneBytes + m_curUploadBytes);
			if (ulRem < 0)
				ulRem = 0;
		}
	}

	float remUs = static_cast<float>(ulRem) * ulRate + static_cast<float>(arcRem) * arcRate;
	if (remUs >= 0.0f) {
		int32_t extraPhasesUs = 1000000 * (m_totalItemCount - m_phaseIndex);
		float totalSec = (remUs + static_cast<float>(extraPhasesUs) +
				  static_cast<float>(extraPhasesUs)) /
				 1000000.0f;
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

void PlusOverwriteCheckJob::OnUploadProgress(uint64_t transferred, uint64_t total)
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
	m_curUploadBytes = static_cast<int64_t>(transferred);
	m_curUploadTime += static_cast<int64_t>(delta);
	m_barCurUploadDone = static_cast<int64_t>(transferred);
	m_barCurUploadTotal = static_cast<int64_t>(total);
	m_lastProgressTick = now.tick;

	UpdateEtaAndProgress(m_currentArchiveEstimate);

	if (transferred >= total) {
		m_uploadFinished = true;
		m_uploadBytesAccum += m_curUploadBytes;
		m_uploadTimeAccum += m_curUploadTime;
		m_curUploadBytes = 0;
		m_curUploadTime = 0;
	}
}

void PlusOverwriteCheckJob::OnArchiveProgress(uint64_t processed, uint64_t total)
{
	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (processed == 0 && total == 0) {
		SceRtcTick cur;
		sceRtcGetCurrentTick(&cur);
		m_lastProgressTick = cur.tick;
		++m_phaseIndex;
		return;
	}

	if (processed < total) {
		uint64_t delta = now.tick - m_lastProgressTick;
		m_curArchiveBytes = static_cast<int64_t>(processed);
		m_barCurArchiveDone = static_cast<int64_t>(processed);
		m_barCurArchiveTotal = static_cast<int64_t>(total);
		m_curArchiveTime += static_cast<int64_t>(delta);
	}
	m_lastProgressTick = now.tick;

	UpdateEtaAndProgress(static_cast<int64_t>(total));

	if (processed == total) {
		m_archiveBytesAccum += m_curArchiveBytes;
		m_archiveTimeAccum += m_curArchiveTime;
		m_curArchiveBytes = 0;
		m_curArchiveTime = 0;
	}
}

PlusOverwriteCheckJob::PlusOverwriteCheckJob(paf::Plugin *plugin,
					     paf::vector<void *> *uploadList,
					     int32_t category, DoneCallback cb, void *userData)
	: paf::job::JobItem("Job_UploadExec", NULL),
	  m_category(category),
	  m_plugin(plugin),
	  m_uploadList(uploadList),
	  m_userData(userData),
	  m_callback(cb),
	  m_cancelRequested(false),
	  m_progressDialogId(-1),
	  m_confirmDialogId(-1),
	  m_currentItemIndex(0),
	  m_phaseIndex(0),
	  m_totalItemCount(0),
	  m_totalWorkBytes(0),
	  m_completedWorkBytes(0),
	  m_archiveTotalBytes(0),
	  m_archiveDoneBytes(0),
	  m_uploadTotalBytes(0),
	  m_uploadDoneBytes(0),
	  m_currentItemTotal(0),
	  m_currentArchiveEstimate(0),
	  m_currentUploadEstimate(0)
{
	s_activeUploadJob = this;
	sce_paf_memset(&m_barCurArchiveTotal, 0, 0x20);
}

PlusOverwriteCheckJob::~PlusOverwriteCheckJob()
{
	s_activeUploadJob = NULL;
}

void PlusOverwriteCheckJob::Cancel()
{
	plusCancelActiveTransfer();
	paf::job::JobItem::Cancel();
}

void PlusOverwriteCheckJob::AdvanceCompletedItem(PlusUploadEntry *const *it)
{
	int64_t sz = (*it)->fileSize;
	float fsz = static_cast<float>(sz);
	m_archiveDoneBytes = static_cast<int64_t>((fsz * 0.01f + 20480.0f) +
						  static_cast<float>(m_archiveDoneBytes));
	m_uploadDoneBytes += sz;
	m_completedWorkBytes = static_cast<int64_t>((fsz + fsz * 0.01f) +
						    static_cast<float>(m_completedWorkBytes));
	m_curArchiveBytes = 0;
	m_curArchiveTime = 0;
	m_curUploadBytes = 0;
	m_curUploadTime = 0;
	m_barCurArchiveTotal = 0;
	m_barCurArchiveDone = 0;
	m_barCurUploadTotal = 0;
	m_barCurUploadDone = 0;
}

int32_t PlusOverwriteCheckJob::LoadTitleIcon(const char *titleId,
					     paf::intrusive_ptr<paf::graph::Surface> *outIcon)
{
	AppInfoSClientG client;
	int32_t ret = client.Initialize();
	if (ret < 0)
		return ret;

	paf::common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
	paf::string key(titleId);
	ret = client.FindTitleIcon(&key, &icon, false);
	if (ret >= 0) {
		paf::string iconPath(icon->iconPath);
		paf::OpenUrl opener;
		ret = opener.RegisterOpenFunc(paf::LocalFile::OpenUrl);
		if (ret < 0)
			return ret;

		paf::common::SharedPtr<paf::File> file = opener.Open(iconPath.c_str(), 1, 0, &ret);
		if (ret < 0)
			return ret;

		paf::graph::Surface::LoadOption opt;
		opt.decode_heap = g_plugin->m_private_heap;
		opt.data_load_heap = opt.decode_heap;
		gamedataSetupIconLoadOption(0, &opt);
		*outIcon = paf::graph::Surface::Load(g_plugin->m_surface_pool, file, &opt);
	}
	return ret;
}

void PlusOverwriteCheckJob::OpenProgressDialog(int32_t itemCount)
{
	(void)itemCount;
	CommonGuiLayoutDialogParam param;
	const wchar_t *msg = m_plugin->GetString(paf::IDParam(0x59731C98u));
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_95087497;
	param.handler = new UploadExecProgressCancelHandler(m_plugin, &m_cancelRequested,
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
					dlg->SetPartsList(s_uploadDialogParts);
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

int32_t PlusOverwriteCheckJob::Run()
{
	bool storageFull = false;
	bool processedAny = false;
	int32_t autoUploadCount = 0;

	int32_t ret = plusInitializeServices(398, 0, 1);
	if (ret >= 0) {
		for (size_t i = 0; i < m_uploadList->size(); ++i) {
			PlusUploadEntry *entry = static_cast<PlusUploadEntry *>((*m_uploadList)[i]);
			if (entry->state != 3) {
				int64_t sz = entry->fileSize;
				m_uploadTotalBytes += sz;
				m_archiveTotalBytes +=
					static_cast<int64_t>(static_cast<float>(sz) * 0.01f +
							     20480.0f);
				m_totalWorkBytes +=
					sz + static_cast<int64_t>(static_cast<float>(sz) * 0.01f +
								  20480.0f);
				++m_totalItemCount;
			}
		}

		m_archiveBytesAccum = 0;
		m_archiveTimeAccum = 0;
		m_uploadBytesAccum = 0;
		m_uploadTimeAccum = 0;
		m_curArchiveBytes = 0;
		m_curArchiveTime = 0;
		m_curUploadBytes = 0;
		m_curUploadTime = 0;

		SceRtcTick tick;
		sceRtcGetCurrentTick(&tick);
		m_lastEtaTick = tick.tick;

		paf::thread::RMutex::main_thread_mutex.Lock();
		OpenProgressDialog(m_totalItemCount);
		paf::thread::RMutex::main_thread_mutex.Unlock();

		m_currentItemIndex = 0;
		sceRtcGetCurrentTick(&tick);
		m_lastProgressTick = tick.tick;

		for (size_t i = 0; i < m_uploadList->size(); ++i) {
			if (IsCanceled() || m_cancelRequested) {
				ret = GAMEDATA_ERR_CANCELED;
				break;
			}

			PlusUploadEntry *entry = static_cast<PlusUploadEntry *>((*m_uploadList)[i]);
			if (entry->state == 3)
				continue;

			m_uploadFinished = false;
			int64_t sz = entry->fileSize;
			m_currentUploadEstimate = sz;
			m_currentArchiveEstimate =
				static_cast<int64_t>(static_cast<float>(sz) * 0.01f + 20480.0f);
			m_currentItemTotal =
				sz + static_cast<int64_t>(static_cast<float>(sz) * 0.01f +
							  20480.0f);

			paf::string titleName = gamedataGetLocalizedTitle(entry->titleId);
			if (!titleName.empty()) {
				char *p = const_cast<char *>(titleName.c_str());
				for (size_t k = 0; p[k] != '\0'; ++k) {
					if (p[k] == '\n')
						p[k] = ' ';
				}
			}

			paf::intrusive_ptr<paf::graph::Surface> iconSurf;
			LoadTitleIcon(entry->titleId, &iconSurf);

			++m_currentItemIndex;
			wchar_t countBuf[32];
			sce_paf_swprintf(countBuf, 32, L"%d/%d", m_currentItemIndex,
					 m_totalItemCount);

			paf::thread::RMutex::main_thread_mutex.Lock();
			if (m_totalItemCount > 1) {
				paf::ui::Widget *barWidget =
					SceCommonGuiDialog_8947FC23(m_progressDialogId, 18);
				if (barWidget != NULL) {
					paf::ui::ProgressBar *bar =
						static_cast<paf::ui::ProgressBar *>(barWidget);
					paf::ui::Widget *subLabel = bar->GetLabelWidget();
					if (subLabel != NULL)
						subLabel->SetString(paf::wstring(countBuf));
				}
			}

			paf::ui::Widget *titleWidget =
				SceCommonGuiDialog_8947FC23(m_progressDialogId, 2);
			if (titleWidget != NULL) {
				paf::wstring wtitle;
				paf::common::Utf8ToUtf16(titleName, &wtitle, 0);
				titleWidget->SetString(wtitle);
			}

			paf::ui::Widget *iconWidget =
				SceCommonGuiDialog_8947FC23(m_progressDialogId, 5);
			if (iconWidget != NULL) {
				if (iconSurf.get() != NULL) {
					iconWidget->SetTexture(iconSurf);
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defSurf =
						m_plugin->GetTexture(paf::IDParam(0x414FAC00u));
					iconWidget->SetTexture(defSurf);
				}
				if (iconWidget->GetColor().extract_w() < 0.02f)
					iconWidget->Show(0xFF, NULL, NULL, 0.0f);
			}
			paf::thread::RMutex::main_thread_mutex.Unlock();

			PlusSaveAppTarget target;
			sce_paf_memset(&target, 0, sizeof(target));
			sce_paf_strncpy(target.saveDataDirName, entry->saveDataDirName, 15);
			sce_paf_strncpy(target.titleId, entry->titleId, 15);
			target.storageType = entry->storageType;

			if (storageFull) {
				ret = GAMEDATA_ERR_STORAGE_FULL;
			} else {
				ret = plusUploadSaveData(
					&target, 1,
					static_cast<uint64_t>(m_uploadTotalBytes -
							      m_uploadDoneBytes),
					1, StaticUploadProgressCb, NULL,
					StaticArchiveProgressCb, NULL, NULL);
				if (ret == PLUS_ERR_HTTP_ABORT || ret == PLUS_ERR_TRANSFER_CANCEL) {
					processedAny = true;
					break;
				}
				if (ret == 0) {
					if (m_category == 12) {
						uint8_t corrupted = 0;
						ret = plusSetAutoUploadAppSetting(
							target.titleId, 1, &corrupted);
						if (ret == 0)
							++autoUploadCount;
					}
					if (ret == 0)
						plusRemoveAutoUploadSavedataByDirName(
							target.titleId, NULL);
				}
			}

			if (ret != 0) {
				storageFull = (ret == GAMEDATA_ERR_STORAGE_FULL);
				PlusOverwriteItem errItem;
				errItem.itemType = 0;
				errItem.contentId = entry->titleId;
				errItem.flags = ret;
				errItem.size = plusGetLastRequiredSpace();
				m_errorItems.push_back(errItem);
			} else {
				gamedataLockSaveData(target.titleId);
				bool unlocked = false;
				gamedataUnlockAndCleanBackup(target.titleId, &unlocked);
			}

			if (IsCanceled() || m_cancelRequested) {
				ret = GAMEDATA_ERR_CANCELED;
				processedAny = true;
				break;
			}

			PlusUploadEntry *curPtr = entry;
			AdvanceCompletedItem(&curPtr);
			processedAny = true;
		}
	}

	if (!IsCanceled() && processedAny) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		paf::ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(m_progressDialogId, 18);
		paf::thread::RMutex::main_thread_mutex.Unlock();
		if (barWidget != NULL) {
			paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(barWidget);
			paf::thread::RMutex::main_thread_mutex.Lock();
			bar->SetValue(100.0f, true, paf::ui::ProgressBar::BAR_FORE);
			paf::thread::RMutex::main_thread_mutex.Unlock();

			wchar_t zeroBuf[32];
			sce_paf_swprintf(zeroBuf, 32, L"%d", 0);
			const wchar_t *fmt = m_plugin->GetString(paf::IDParam(0x95954687u));
			paf::wstring etaText = shellFormatText(fmt, zeroBuf);

			paf::thread::RMutex::main_thread_mutex.Lock();
			paf::ui::Widget *etaWidget =
				SceCommonGuiDialog_8947FC23(m_progressDialogId, 19);
			if (etaWidget != NULL)
				etaWidget->SetString(etaText);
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

	plusTerminateServices(398);

	if (m_category == 12) {
		if (!m_errorItems.empty() || autoUploadCount != g_plusAutoUploadExpectedCount)
			ret = 2;
	} else if (!m_errorItems.empty()) {
		ret = 2;
	}

	return ret;
}

void PlusOverwriteCheckJob::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_errorItems, m_userData);
}

void PlusOverwriteCheckJob::StaticUploadProgressCb(uint64_t transferred, uint64_t total,
						   void *userData)
{
	(void)userData;
	if (s_activeUploadJob != NULL)
		s_activeUploadJob->OnUploadProgress(transferred, total);
}

void PlusOverwriteCheckJob::StaticArchiveProgressCb(uint64_t processed, uint64_t total,
						    void *userData)
{
	(void)userData;
	if (s_activeUploadJob != NULL)
		s_activeUploadJob->OnArchiveProgress(processed, total);
}
