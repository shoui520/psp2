/*
 * job_upload_exec.cpp: Job_UploadExec (0x8100F514..0x81011066).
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

static const paf::ui::Dialog::PartsList s_uploadDialogParts[] = {
	{ 1,  paf::IDParam(0xD0791765u) },
	{ 2,  paf::IDParam(0xBC6FB8CBu) },
	{ 12, paf::IDParam(0x5049F5E4u) },
	{ 5,  paf::IDParam(0xD52D6A9Eu) },
	{ 18, paf::IDParam(0x8EED7923u) },
	{ 19, paf::IDParam(0x71D8557Bu) },
	{ 0,  paf::IDParam() }
};

static Job_UploadExec *s_activeUploadJob = NULL;

class UploadCancelConfirmHandler : public CommonGuiDialogHandler {
public:
	UploadCancelConfirmHandler(bool *cancelFlag, int *confirmId, Job_UploadExec *job)
		: m_cancelFlag(cancelFlag), m_confirmId(confirmId), m_job(job)
	{
	}

	virtual ~UploadCancelConfirmHandler()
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
	Job_UploadExec *m_job;
};

class UploadProgressCancelHandler : public CommonGuiDialogHandler {
public:
	UploadProgressCancelHandler(paf::Plugin *plugin, bool *cancelFlag, int *confirmId,
				    Job_UploadExec *job)
		: m_plugin(plugin), m_cancelFlag(cancelFlag), m_confirmId(confirmId), m_job(job)
	{
	}

	virtual ~UploadProgressCancelHandler()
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
		param.handler = new UploadCancelConfirmHandler(m_cancelFlag, m_confirmId, m_job);
		int id = SceCommonGuiDialog_CCFCD9A6(&param);
		if (m_confirmId != NULL)
			*m_confirmId = id;
	}

private:
	paf::Plugin *m_plugin;
	bool *m_cancelFlag;
	int *m_confirmId;
	Job_UploadExec *m_job;
};

/* 0x8100F514 */
Job_UploadExec::Job_UploadExec(paf::Plugin *plugin, const OnlineStorageItemInfo &item,
			       bool autoUpload, bool flagB, FinishCallback cb, void *userData)
	: paf::job::JobItem("Job_UploadExec", NULL),
	  m_item(item),
	  m_autoUpload(autoUpload),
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
	  m_archiveTotalBytes(0),
	  m_archiveDoneBytes(0),
	  m_uploadTotalBytes(0),
	  m_uploadDoneBytes(0),
	  m_currentItemTotal(0),
	  m_currentArchiveEstimate(0),
	  m_currentUploadEstimate(0),
	  m_uploadFinished(false),
	  m_archiveBytesAccum(0),
	  m_archiveTimeAccum(0),
	  m_uploadBytesAccum(0),
	  m_uploadTimeAccum(0),
	  m_curArchiveBytes(0),
	  m_curArchiveTime(0),
	  m_curUploadBytes(0),
	  m_curUploadTime(0),
	  m_barCurArchiveTotal(0),
	  m_barCurArchiveDone(0),
	  m_barCurUploadTotal(0),
	  m_barCurUploadDone(0)
{
	s_activeUploadJob = this;
}

/* 0x8100F68C / 0x8100F756 */
Job_UploadExec::~Job_UploadExec()
{
	s_activeUploadJob = NULL;
}

/* 0x8100F766 */
void Job_UploadExec::Cancel(void)
{
	plusCancelActiveTransfer();
	paf::job::JobItem::Cancel();
}

/* 0x8100F776 */
void Job_UploadExec::UpdateProgressBar(void)
{
	paf::ui::Widget *w = onlineStorageGetDialogWidget(m_progressDialogId, 18);
	if (w != NULL) {
		paf::ui::ProgressBar *bar = (paf::ui::ProgressBar *)w;
		float pct = 0.0f;
		if (m_totalWorkBytes > 0) {
			float curPart = 0.0f;
			if (m_barCurArchiveTotal > 0) {
				float arcRatio = (float)(SceInt64)m_barCurArchiveDone
						 / (float)(SceInt64)m_barCurArchiveTotal;
				curPart += arcRatio * (float)m_currentArchiveEstimate;
			}
			if (m_barCurUploadTotal > 0) {
				float ulRatio = (float)(SceInt64)m_barCurUploadDone
						/ (float)(SceInt64)m_barCurUploadTotal;
				curPart += ulRatio * (float)m_currentUploadEstimate;
			}
			float baseDone = (float)(m_archiveDoneBytes + m_uploadDoneBytes);
			float totalWork = (float)m_totalWorkBytes;
			pct = (baseDone / totalWork) * 100.0f + (curPart / totalWork) * 100.0f;
			if (pct > 99.0f)
				pct = 99.0f;
		}
		bar->SetValue(pct, true, paf::ui::ProgressBar::BAR_FORE);
	}
}

/* 0x8100FAA6 */
void Job_UploadExec::UpdateEtaAndProgress(SceInt64 extraBytes)
{
	UpdateProgressBar();

	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (m_lastEtaTick.tick + 5000000ULL > now.tick)
		return;
	m_lastEtaTick.tick = now.tick;

	SceInt64 arcBytes = m_archiveBytesAccum + m_curArchiveBytes;
	SceInt64 arcDone = m_archiveDoneBytes + m_curArchiveBytes;
	SceInt64 ulBytes = m_uploadBytesAccum + m_curUploadBytes;

	float arcRate;
	SceInt64 arcRem;
	if (arcBytes <= 0) {
		arcRem = m_archiveTotalBytes - arcDone;
		if (arcRem < 0)
			arcRem = 0;
		arcRate = 20.0f;
	} else {
		arcRem = m_archiveTotalBytes + extraBytes - m_currentArchiveEstimate - arcDone;
		if (arcRem < 0)
			arcRem = 0;
		arcRate = (float)(m_archiveTimeAccum + m_curArchiveTime) / (float)arcBytes;
	}

	float ulRate;
	SceInt64 ulRem;
	if (ulBytes <= 0) {
		ulRem = m_uploadTotalBytes - (m_uploadDoneBytes + m_curUploadBytes);
		if (ulRem < 0)
			ulRem = 0;
		ulRate = 0.6f;
	} else {
		ulRate = (float)(m_uploadTimeAccum + m_curUploadTime) / (float)ulBytes;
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

	float remUs = (float)ulRem * ulRate + (float)arcRem * arcRate;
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

/* 0x81010110 */
void Job_UploadExec::OnUploadProgress(SceUInt64 transferred, SceUInt64 total)
{
	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (transferred == 0 && total == 0) {
		sceRtcGetCurrentTick(&m_lastProgressTick);
		return;
	}

	SceUInt64 delta = now.tick - m_lastProgressTick.tick;
	m_curUploadBytes = (SceInt64)transferred;
	m_curUploadTime += (SceInt64)delta;
	m_barCurUploadDone = transferred;
	m_barCurUploadTotal = total;
	m_lastProgressTick.tick = now.tick;

	UpdateEtaAndProgress(m_currentArchiveEstimate);

	if (transferred >= total) {
		m_uploadFinished = true;
		m_uploadBytesAccum += m_curUploadBytes;
		m_uploadTimeAccum += m_curUploadTime;
		m_curUploadBytes = 0;
		m_curUploadTime = 0;
	}
}

/* 0x81010244 */
void Job_UploadExec::OnArchiveProgress(SceUInt64 processed, SceUInt64 total)
{
	SceRtcTick now;
	sceRtcGetCurrentTick(&now);
	if (processed == 0 && total == 0) {
		sceRtcGetCurrentTick(&m_lastProgressTick);
		++m_phaseIndex;
		return;
	}

	if (processed < total) {
		SceUInt64 delta = now.tick - m_lastProgressTick.tick;
		m_curArchiveBytes = (SceInt64)processed;
		m_barCurArchiveDone = processed;
		m_barCurArchiveTotal = total;
		m_curArchiveTime += (SceInt64)delta;
	}
	m_lastProgressTick.tick = now.tick;

	UpdateEtaAndProgress((SceInt64)total);

	if (processed == total) {
		m_archiveBytesAccum += m_curArchiveBytes;
		m_archiveTimeAccum += m_curArchiveTime;
		m_curArchiveBytes = 0;
		m_curArchiveTime = 0;
	}
}

/* 0x8101037C */
void Job_UploadExec::OpenProgressDialog(void)
{
	CommonGuiLayoutDialogParam param;
	paf::IDParam msgId(0x59731C98u);
	const wchar_t *msg = m_plugin->GetString(msgId);
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_95087497;
	param.handler = new UploadProgressCancelHandler(m_plugin, &m_cancelRequested,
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
					dlg->SetPartsList(s_uploadDialogParts);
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

/* 0x8101093A */
int Job_UploadExec::Run(void)
{
	paf::string titleCopy;
	int ret = plusInitializeServices(390, 0, 1);
	if (ret >= 0) {
		SceInt64 sz = m_item.fileSize;
		SceInt64 est = (SceInt64)((float)sz * 0.01f + 20480.0f);
		m_uploadTotalBytes = sz;
		m_archiveTotalBytes = est;
		m_totalWorkBytes = sz + est;
		++m_totalPhases;
		m_archiveBytesAccum = 0;
		m_archiveTimeAccum = 0;
		m_uploadBytesAccum = 0;
		m_uploadTimeAccum = 0;
		m_curArchiveBytes = 0;
		m_curArchiveTime = 0;
		m_curUploadBytes = 0;
		m_curUploadTime = 0;
		sceRtcGetCurrentTick(&m_lastEtaTick);

		paf::thread::RMutex::main_thread_mutex.Lock();
		OpenProgressDialog();
		paf::thread::RMutex::main_thread_mutex.Unlock();

		sceRtcGetCurrentTick(&m_lastProgressTick);
		m_uploadFinished = false;
		m_currentUploadEstimate = sz;
		m_currentArchiveEstimate = est;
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

		PlusSaveAppTarget target;
		sce_paf_memset(&target, 0, sizeof(target));
		sce_paf_strncpy(target.saveDataDirName, m_item.saveDataDirName.c_str(), 15);
		sce_paf_strncpy(target.titleId, m_item.titleId.c_str(), 15);
		target.storageType = m_item.storageType;

		plusLoadTelephonyUtil();
		bool corrupted = false;
		ret = plusUploadSaveData(&target, 0, 0, 0,
					 StaticArchiveProgressCb, this,
					 StaticUploadProgressCb, this, &corrupted);
		plusUnloadTelephonyUtil();

		if (ret == PLUS_ERR_HTTP_ABORT || ret == PLUS_ERR_TRANSFER_CANCEL
		    || IsCanceled() || m_cancelRequested) {
			ret = ONLINE_STORAGE_ERR_CANCELED;
		} else {
			int mcState = 2;
			checkServerMcMatchByTitle(target.titleId, &mcState, NULL);
			bool needToggle = false;
			if (mcState == 1) {
				if ((!m_item.autoUpload && m_autoUpload && ret == 0)
				    || (m_item.autoUpload && !m_autoUpload))
					needToggle = true;
			} else {
				needToggle = (m_item.autoUpload != m_autoUpload);
			}

			if (ret == 0)
				plusRemoveAutoUploadSavedataByDirName(target.titleId, NULL);
			if (ret >= 0) {
				if (needToggle) {
					SceUInt8 appCorrupted = 0;
					int setRet = plusSetAutoUploadAppSetting(target.titleId,
										 m_autoUpload ? 1 : 0,
										 &appCorrupted);
					if (setRet >= 0) {
						m_item.autoUpload = m_autoUpload;
					} else {
						if (appCorrupted != 0)
							setRet = plusResetAutoUploadAppList(NULL);
						if (ret == 0)
							ret = setRet;
					}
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

/* 0x81010FBE */
void Job_UploadExec::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_flagB, m_userData);
}

/* 0x81010FDA */
void Job_UploadExec::StaticUploadProgressCb(SceUInt64 transferred, SceUInt64 total, void *userData)
{
	(void)userData;
	if (s_activeUploadJob != NULL)
		s_activeUploadJob->OnUploadProgress(transferred, total);
}

/* 0x81011006 */
void Job_UploadExec::StaticArchiveProgressCb(SceUInt64 processed, SceUInt64 total, void *userData)
{
	(void)userData;
	if (s_activeUploadJob != NULL)
		s_activeUploadJob->OnArchiveProgress(processed, total);
}
