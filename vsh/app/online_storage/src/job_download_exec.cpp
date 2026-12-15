/*
 * job_download_exec.cpp: Job_DownloadExec (0x81009480..0x8100AE36).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <rtc.h>
#include <thread/thread.h>
#include <common/char_encoding.h>
#include <widget/w_box.h>
#include <widget/w_dialog.h>
#include <widget/w_progress_bar.h>
#include <widget/w_text.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#include "plus_jobs.h"
#include "plus_savedata_exec.h"
#include "plus_auto_upload.h"

#define ONLINE_STORAGE_ERR_CANCELED		((int)0x80108104)
#define PLUS_ERR_HTTP_ABORT			((int)0x80550707)
#define PLUS_ERR_TRANSFER_CANCEL		((int)0x801048C8)

#include "plugins.h"

static const paf::ui::Dialog::PartsList s_downloadDialogParts[] = {
	{ 1,  paf::IDParam(0xD0791765u) },
	{ 2,  paf::IDParam(0xBC6FB8CBu) },
	{ 12, paf::IDParam(0x5049F5E4u) },
	{ 5,  paf::IDParam(0xD52D6A9Eu) },
	{ 18, paf::IDParam(0x8EED7923u) },
	{ 19, paf::IDParam(0x71D8557Bu) },
	{ 0,  paf::IDParam() }
};

static Job_DownloadExec *s_activeDownloadJob = NULL;

class DownloadCancelConfirmHandler : public CommonGuiDialogHandler {
public:
	DownloadCancelConfirmHandler(bool *cancelFlag, int *confirmId, Job_DownloadExec *job)
		: m_cancelFlag(cancelFlag), m_confirmId(confirmId), m_job(job)
	{
	}

	virtual ~DownloadCancelConfirmHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_confirmId != NULL)
			*m_confirmId = -1;
		if (button == 1) {
			if (m_cancelFlag != NULL)
				*m_cancelFlag = true;
			if (m_job != NULL)
				m_job->Cancel();
		}
	}

private:
	bool *m_cancelFlag;
	int *m_confirmId;
	Job_DownloadExec *m_job;
};

class DownloadProgressCancelHandler : public CommonGuiDialogHandler {
public:
	DownloadProgressCancelHandler(paf::Plugin *plugin, bool *cancelFlag, int *confirmId,
				      Job_DownloadExec *job)
		: m_plugin(plugin), m_cancelFlag(cancelFlag), m_confirmId(confirmId), m_job(job)
	{
	}

	virtual ~DownloadProgressCancelHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (button != 2 || m_plugin == NULL)
			return;
		CommonGuiLayoutDialogParam param;
		paf::IDParam msgId(0xE8F640F8u);
		const wchar_t *msg = m_plugin->GetString(msgId);
		param.text = (msg != NULL) ? msg : L"";
		param.layout = SceCommonGuiDialog_6CD802FC;
		param.priority = 33;
		param.handler = new DownloadCancelConfirmHandler(m_cancelFlag, m_confirmId, m_job);
		int id = SceCommonGuiDialog_CCFCD9A6(&param);
		if (m_confirmId != NULL)
			*m_confirmId = id;
	}

private:
	paf::Plugin *m_plugin;
	bool *m_cancelFlag;
	int *m_confirmId;
	Job_DownloadExec *m_job;
};

/* 0x81009480 */
Job_DownloadExec::Job_DownloadExec(paf::Plugin *plugin, const OnlineStorageItemInfo &item,
				   bool flagA, bool flagB, FinishCallback cb, void *userData)
	: paf::job::JobItem("Job_DownloadExec", NULL),
	  m_item(item),
	  m_flagA(flagA),
	  m_flagB(flagB),
	  m_plugin(plugin),
	  m_userData(userData),
	  m_callback(cb),
	  m_cancelRequested(false),
	  m_progressDialogId(-1),
	  m_confirmDialogId(-1),
	  m_phaseIndex(0),
	  m_totalPhases(0),
	  m_totalWorkBytes(0),
	  m_expectedTotalBytes(0),
	  m_extractTotalBytes(0),
	  m_extractDoneBytes(0),
	  m_downloadTotalBytes(0),
	  m_downloadDoneBytes(0),
	  m_currentItemTotal(0),
	  m_currentExtractEstimate(0),
	  m_currentDownloadEstimate(0),
	  m_downloadFinished(false),
	  m_extractBytesAccum(0),
	  m_extractTimeAccum(0),
	  m_downloadBytesAccum(0),
	  m_downloadTimeAccum(0),
	  m_curExtractBytes(0),
	  m_curExtractTime(0),
	  m_curDownloadBytes(0),
	  m_curDownloadTime(0),
	  m_barCurExtractTotal(0),
	  m_barCurExtractDone(0),
	  m_barCurDownloadTotal(0),
	  m_barCurDownloadDone(0)
{
	s_activeDownloadJob = this;
}

/* 0x81009682 / 0x810097F6 */
Job_DownloadExec::~Job_DownloadExec()
{
	s_activeDownloadJob = NULL;
}

/* 0x81009806 */
void Job_DownloadExec::Cancel(void)
{
	plusCancelActiveTransfer();
	paf::job::JobItem::Cancel();
}

/* 0x81009816 */
void Job_DownloadExec::UpdateProgressBar(void)
{
	paf::ui::Widget *w = onlineStorageGetDialogWidget(m_progressDialogId, 18);
	if (w != NULL) {
		paf::ui::ProgressBar *bar = (paf::ui::ProgressBar *)w;
		float pct = 0.0f;
		if (m_totalWorkBytes > 0) {
			float curPart = 0.0f;
			if (m_barCurExtractTotal > 0) {
				float extRatio = (float)(SceInt64)m_barCurExtractDone
						 / (float)(SceInt64)m_barCurExtractTotal;
				curPart += extRatio * (float)m_currentExtractEstimate;
			}
			if (m_barCurDownloadTotal > 0) {
				float dlRatio = (float)(SceInt64)m_barCurDownloadDone
						/ (float)(SceInt64)m_barCurDownloadTotal;
				curPart += dlRatio * (float)m_currentDownloadEstimate;
			}
			float baseDone = (float)(m_extractDoneBytes + m_downloadDoneBytes);
			float totalWork = (float)m_totalWorkBytes;
			pct = (baseDone / totalWork) * 100.0f + (curPart / totalWork) * 100.0f;
			if (pct > 99.0f)
				pct = 99.0f;
		}
		bar->SetValue(pct, true, paf::ui::ProgressBar::BAR_FORE);
	}
}

/* 0x81009B52 */
void Job_DownloadExec::UpdateEtaAndProgress(SceInt64 extraBytes)
{
	UpdateProgressBar();

	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (m_lastEtaTick.tick + 5000000ULL > now.tick)
		return;
	m_lastEtaTick.tick = now.tick;

	SceInt64 extBytes = m_extractBytesAccum + m_curExtractBytes;
	SceInt64 extDone = m_extractDoneBytes + m_curExtractBytes;
	SceInt64 dlBytes = m_downloadBytesAccum + m_curDownloadBytes;

	float extRate;
	SceInt64 extRem;
	if (extBytes <= 0) {
		extRem = m_extractTotalBytes - extDone;
		if (extRem < 0)
			extRem = 0;
		extRate = 20.0f;
	} else {
		extRem = m_extractTotalBytes + extraBytes - m_currentExtractEstimate - extDone;
		if (extRem < 0)
			extRem = 0;
		extRate = (float)(m_extractTimeAccum + m_curExtractTime) / (float)extBytes;
	}

	float dlRate;
	SceInt64 dlRem;
	if (dlBytes <= 0) {
		dlRem = m_downloadTotalBytes - (m_downloadDoneBytes + m_curDownloadBytes);
		if (dlRem < 0)
			dlRem = 0;
		dlRate = 0.6f;
	} else {
		dlRate = (float)(m_downloadTimeAccum + m_curDownloadTime) / (float)dlBytes;
		if (m_downloadFinished) {
			dlRem = m_downloadTotalBytes - (m_downloadDoneBytes + m_currentDownloadEstimate);
			if (dlRem < 0)
				dlRem = 0;
		} else {
			dlRem = m_downloadTotalBytes - (m_downloadDoneBytes + m_curDownloadBytes);
			if (dlRem < 0)
				dlRem = 0;
		}
	}

	float remUs = (float)dlRem * dlRate + (float)extRem * extRate;
	if (remUs >= 0.0f) {
		int extraPhasesUs = 1000000 * (m_totalPhases - m_phaseIndex);
		float totalSec = (remUs + (float)extraPhasesUs + (float)extraPhasesUs) / 1000000.0f;
		paf::wstring etaText;
		wchar_t numBuf[32];
		int secInt = (int)totalSec;
		if (totalSec < 120.0f) {
			sce_paf_swprintf(numBuf, 32, L"%d", secInt);
			paf::IDParam id(0x95954687u);
			const wchar_t *fmt = m_plugin->GetString(id);
			etaText = shellFormatText(fmt, numBuf);
		} else {
			sce_paf_swprintf(numBuf, 32, L"%d", secInt / 60);
			paf::IDParam id(0x1F2827C8u);
			const wchar_t *fmt = m_plugin->GetString(id);
			etaText = shellFormatText(fmt, numBuf);
		}
		paf::thread::RMutex::main_thread_mutex.Lock();
		paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_progressDialogId, 19);
		if (w != NULL)
			w->SetString(etaText);
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}
}

/* 0x8100A0F6 */
void Job_DownloadExec::OnDownloadProgress(SceUInt64 transferred, SceUInt64 total)
{
	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (transferred == 0 && total == 0) {
		sceRtcGetCurrentTick(&m_lastProgressTick);
		return;
	}

	SceUInt64 delta = now.tick - m_lastProgressTick.tick;
	m_curDownloadBytes = (SceInt64)transferred;
	m_curDownloadTime += (SceInt64)delta;
	m_barCurDownloadDone = transferred;
	m_barCurDownloadTotal = total;
	m_lastProgressTick.tick = now.tick;

	UpdateEtaAndProgress(m_currentExtractEstimate);

	if (transferred >= total) {
		m_downloadFinished = true;
		m_downloadBytesAccum += m_curDownloadBytes;
		m_downloadTimeAccum += m_curDownloadTime;
		m_curDownloadBytes = 0;
		m_curDownloadTime = 0;
	}
}

/* 0x8100ACE6 */
void Job_DownloadExec::OnExtractProgress(SceUInt64 processed, SceUInt64 total, void *userData)
{
	Job_DownloadExec *self = (userData != NULL) ? (Job_DownloadExec *)userData : s_activeDownloadJob;
	if (self == NULL)
		return;
	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (processed == 0 && total == 0) {
		sceRtcGetCurrentTick(&self->m_lastProgressTick);
		++self->m_phaseIndex;
		return;
	}

	if (processed < total) {
		SceUInt64 delta = now.tick - self->m_lastProgressTick.tick;
		self->m_curExtractBytes = (SceInt64)processed;
		self->m_barCurExtractDone = processed;
		self->m_barCurExtractTotal = total;
		self->m_curExtractTime += (SceInt64)delta;
	}
	self->m_lastProgressTick.tick = now.tick;

	self->UpdateEtaAndProgress((SceInt64)total);

	if (processed == total) {
		self->m_extractBytesAccum += self->m_curExtractBytes;
		self->m_extractTimeAccum += self->m_curExtractTime;
		self->m_curExtractBytes = 0;
		self->m_curExtractTime = 0;
	}
}

/* 0x8100A226 */
void Job_DownloadExec::OpenProgressDialog(void)
{
	CommonGuiLayoutDialogParam param;
	paf::IDParam msgId(0xD3539AFDu);
	const wchar_t *msg = m_plugin->GetString(msgId);
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_95087497;
	param.handler = new DownloadProgressCancelHandler(m_plugin, &m_cancelRequested,
							  &m_confirmDialogId, this);
	param.priority = 33;

	m_progressDialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	paf::ui::Widget *dlgWidget = SceCommonGuiDialog_8947FC23(m_progressDialogId, 4);
	if (dlgWidget != NULL && dlgWidget->IsInherit(paf::ui::Dialog::TypeName())) {
		paf::ui::Dialog *dlg = (paf::ui::Dialog *)dlgWidget;
		paf::IDParam oldTextId(0x66EA7A2Fu);
		paf::ui::Widget *oldText = dlg->FindChild(oldTextId, 0);
		if (oldText != NULL) {
			paf::IDParam boxAId(0xA937E21Du);
			paf::ui::Widget *boxA = dlg->FindChild(boxAId, 0);
			if (boxA != NULL && !boxA->IsInherit(paf::ui::Box::TypeName()))
				boxA = NULL;
			paf::IDParam boxBId(0xB73334A0u);
			paf::ui::Widget *boxB = dlg->FindChild(boxBId, 0);
			if (boxB != NULL && !boxB->IsInherit(paf::ui::Box::TypeName()))
				boxB = NULL;
			if (boxA != NULL && boxB != NULL) {
				paf::Plugin::TemplateOpenParam openParam;
				openParam.sibling = boxB;
				paf::IDParam tmplId(0x070F708Au);
				if (m_plugin->TemplateOpen(boxA, tmplId, openParam) >= 0) {
					dlg->SetPartsList(s_downloadDialogParts);
					oldText->DestroyWidget();
				}
			}
		}
	}

	paf::ui::Widget *barWidget = onlineStorageGetDialogWidget(m_progressDialogId, 18);
	if (barWidget != NULL) {
		paf::ui::ProgressBar *bar = (paf::ui::ProgressBar *)barWidget;
		bar->SetLabelMode(paf::ui::ProgressBar::LABEL_MODE_PERCENTAGE);
		bar->SetMaxValue(100.0f);
		bar->SetValue(0.0f, true, paf::ui::ProgressBar::BAR_FORE);
	}
}

/* 0x8100A7E0 */
int Job_DownloadExec::Run(void)
{
	paf::string titleCopy;
	int ret = plusInitializeServices(390, 0, 1);
	if (ret >= 0) {
		SceInt64 sz = m_item.fileSize;
		SceInt64 est = (SceInt64)((float)sz * 0.01f + 20480.0f);
		m_downloadTotalBytes = sz;
		m_extractTotalBytes = est;
		m_totalWorkBytes = sz + est;
		++m_totalPhases;
		m_extractBytesAccum = 0;
		m_extractTimeAccum = 0;
		m_downloadBytesAccum = 0;
		m_downloadTimeAccum = 0;
		m_curExtractBytes = 0;
		m_curExtractTime = 0;
		m_curDownloadBytes = 0;
		m_curDownloadTime = 0;
		sceRtcGetCurrentTick(&m_lastEtaTick);

		paf::thread::RMutex::main_thread_mutex.Lock();
		OpenProgressDialog();
		paf::thread::RMutex::main_thread_mutex.Unlock();

		sceRtcGetCurrentTick(&m_lastProgressTick);
		m_downloadFinished = false;
		m_currentDownloadEstimate = sz;
		m_currentExtractEstimate = est;
		m_currentItemTotal = sz + est;

		titleCopy = m_item.titleName;
		paf::thread::RMutex::main_thread_mutex.Lock();
		paf::ui::Widget *titleWidget = SceCommonGuiDialog_8947FC23(m_progressDialogId, 2);
		if (titleWidget != NULL) {
			onlineStorageReplaceNewlines(titleCopy);
			paf::wstring wtitle;
			paf::common::Utf8ToUtf16(titleCopy, &wtitle, 0);
			titleWidget->SetString(wtitle);
		}
		paf::ui::Widget *iconWidget = SceCommonGuiDialog_8947FC23(m_progressDialogId, 5);
		if (iconWidget != NULL) {
			if (m_item.iconSurface.get() != NULL) {
				iconWidget->SetTexture(m_item.iconSurface);
			} else {
				paf::IDParam defTexId(0x264C5084u);
				paf::intrusive_ptr<paf::graph::Surface> defSurf = m_plugin->GetTexture(defTexId);
				iconWidget->SetTexture(defSurf);
			}
		}
		paf::thread::RMutex::main_thread_mutex.Unlock();

		plusLoadTelephonyUtil();
		bool corrupted = false;
		ret = plusDownloadSaveData(m_item.titleId.c_str(), 0, 0,
					   OnExtractProgress, this,
					   StaticDownloadProgressCb, this, &corrupted);
		plusUnloadTelephonyUtil();

		if (ret == PLUS_ERR_HTTP_ABORT || ret == PLUS_ERR_TRANSFER_CANCEL
		    || IsCanceled() || m_cancelRequested) {
			ret = ONLINE_STORAGE_ERR_CANCELED;
		} else {
			UpdateProgressBar();
			plusRemoveAutoUploadSavedataEntry(m_item.titleId.c_str(), NULL);
			int mcState = 2;
			checkServerMcMatchByTitle(m_item.titleId.c_str(), &mcState, NULL);
			bool needSetAuto = (m_item.autoUpload != m_flagA);
			if (mcState == 1 && m_flagA && ret == 0) {
				m_flagB = true;
				needSetAuto = false;
			}
			if (ret >= 0) {
				if (needSetAuto) {
					SceUInt8 autoCorrupted = 0;
					int setRet = plusSetAutoUploadAppSetting(m_item.titleId.c_str(),
										 m_flagA ? 1 : 0,
										 &autoCorrupted);
					if (setRet >= 0)
						m_item.autoUpload = m_flagA;
					else if (autoCorrupted != 0)
						plusResetAutoUploadAppList(NULL);
				}
				onlineStorageLockSaveData(m_item.titleId.c_str());
				onlineStorageUnlockAndCleanBackup(m_item.titleId.c_str());
			}
		}
	}

	if (!IsCanceled()) {
		paf::ui::Widget *barWidget = onlineStorageGetDialogWidget(m_progressDialogId, 18);
		if (barWidget != NULL) {
			paf::ui::ProgressBar *bar = (paf::ui::ProgressBar *)barWidget;
			bar->SetValue(100.0f, true, paf::ui::ProgressBar::BAR_FORE);
			wchar_t zeroBuf[32];
			sce_paf_swprintf(zeroBuf, 32, L"%d", 0);
			paf::IDParam id(0x95954687u);
			const wchar_t *fmt = m_plugin->GetString(id);
			paf::wstring etaText = shellFormatText(fmt, zeroBuf);
			paf::thread::RMutex::main_thread_mutex.Lock();
			paf::ui::Widget *etaWidget = SceCommonGuiDialog_8947FC23(m_progressDialogId, 19);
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

	plusTerminateServices(390);
	return ret;
}

/* 0x8100ACCA */
void Job_DownloadExec::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_flagB, m_userData);
}

/* 0x8100ADD6 */
void Job_DownloadExec::StaticDownloadProgressCb(SceUInt64 transferred, SceUInt64 total, void *userData)
{
	(void)userData;
	if (s_activeDownloadJob != NULL)
		s_activeDownloadJob->OnDownloadProgress(transferred, total);
}
