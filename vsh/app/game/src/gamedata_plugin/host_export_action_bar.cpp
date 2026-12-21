#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <shell_svc/shell_util.h>
#include <std/stdlib.h>
#include <plugin.h>
#include <job/job.h>
#include <thread/thread.h>
#include <rtc/rtc.h>
#include <math/math.h>
#include <std/string>
#include <std/vector>
#include <std/list>
#include <std/map>
#include <graphics/surface/surface.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_layout.h>
#include <graphics/text/text_style.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_progress_bar.h>
#include <file/localfile.h>
#include <file/openurl.h>
#include <ces/libces_jis.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <livespace_db/lsdb_keys.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <plugins.h>
#include "gamedata_plugin.h"
#include "host_export_view.h"
#include "host_import_view.h"
#include "gamedata_jobs.h"

extern "C" int sceCesMbcsStrToUtf8Str(SceCesMbcsUcsContext *context,
				      const uint8_t *mbcsStr, uint32_t mbcsMax, uint32_t *mbcsLen,
				      uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Len);

/* External helpers in gamedata_util.cpp / gamedata_sfo_util.cpp / gamedata_calc_size.cpp */
void gamedataAdjustPageHeightForBusyBar(bool active);
void gamedataEnqueueShowFreeSpaceJob(void);
void gamedataPlayCommonSE(int32_t seId);
int32_t gamedataCheckUx0TempSpace(uint64_t *outRequired);
bool appInfoSClientGHasTitle(AppInfoSClientG *client, const paf::string *titleId);
int32_t gamedataGetAppInfo(const char *titleId,
			   paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > &outMap);

/* ------------------------------------------------------------------ */
/* Speed estimator & static lookup tables                             */
/* ------------------------------------------------------------------ */

namespace paf {
template<>
inline __attribute__((always_inline))
list<uint32_t, allocator<uint32_t> >::list(const allocator<uint32_t> &al)
	: alloc(al), head(NULL), count(0)
{
	head = static_cast<_list_node<uint32_t> *>(operator new(sizeof(_list_node<uint32_t>)));
	if (head != NULL) {
		head->prev = head;
		head->next = head;
	}
}

template<>
inline __attribute__((always_inline))
list<uint32_t, allocator<uint32_t> >::~list()
{
	if (head != NULL) {
		clear();
		operator delete(head);
		head = NULL;
	}
}
} /* namespace paf */

struct TransferSpeedEstimator {
	TransferSpeedEstimator()
		: startTick(0),
		  isFirstUpdate(false),
		  forceUpdate(false),
		  job(NULL),
		  reserved(0),
		  prevBytes(0),
		  samples(),
		  avgSpeed(0.0f)
	{
	}

	~TransferSpeedEstimator() {}

	void Reset()
	{
		isFirstUpdate = true;
		startTick = 0;
		job = NULL;
		reserved = 0;
		forceUpdate = false;
		avgSpeed = 0.0f;
		prevBytes = 0;
		samples.clear();
	}

	uint64_t startTick;
	bool isFirstUpdate;
	bool forceUpdate;
	void *job;
	uint32_t reserved;
	uint64_t prevBytes;
	paf::list<uint32_t> samples;
	float avgSpeed;
};

static TransferSpeedEstimator s_backupSpeedEstimator;
static TransferSpeedEstimator s_copySpeedEstimator;

paf::thread::RMutex g_transferSpeedMutex("SceGameDataTransferSpeedMutex", 0);
uint64_t g_copySpeedStartTick = 0;
int32_t g_copySpeedCategory = 0;
void *g_copySpeedJob = NULL;
uint64_t g_copySpeedPrevBytes = 0;
paf::list<uint32_t> *g_copySpeedSamplesPtr = &s_copySpeedEstimator.samples;
float g_copySpeedAvg = 0.0f;

struct CategoryOverheadEntry {
	int32_t category;
	uint32_t overheadSeconds;
};

static const CategoryOverheadEntry s_categoryOverheadTable[6] = {
	{ 4, 10 },
	{ 5,  8 },
	{ 7,  8 },
	{ 9, 10 },
	{ 0, 10 },
	{ 1,  8 },
};

static const char *const s_specialTitleIds[] = {
	"PCSC00025",
	"PCSC80003",
	"PCSC00046",
	NULL,
};

/* ------------------------------------------------------------------ */
/* CommonGuiDialog handler & progress updater classes                 */
/* ------------------------------------------------------------------ */

class CopyProgressUpdater : public CommonGuiLayoutDialogOpenHandler {
public:
	CopyProgressUpdater(void *job, int32_t category, paf::Plugin *plugin,
			    bool isDeleteOrPlus)
		: m_curTick(0),
		  m_lastCount(0),
		  m_lastPercent(0.0f),
		  m_category(category),
		  m_job(job),
		  m_plugin(plugin),
		  m_tickCounter(0),
		  m_initialized(false),
		  m_isDeleteOrPlus(isDeleteOrPlus)
	{
	}

	virtual ~CopyProgressUpdater() {}

	virtual void operator()(SceInt32 dialogId)
	{
		uint64_t curCount = 0;
		uint64_t totalCount = 0;
		float totalPercent = 0.0f;
		uint64_t transferredBytes = 0;
		uint64_t totalBytes = 0;
		uint64_t curItemSize = 0;
		uint64_t completedBytes = 0;
		float curItemPercent = 0.0f;
		uint64_t pauseDuration = 0;

		static_cast<OperateContentsJobBase *>(m_job)->GetProgress(
			&totalCount, &curCount, &totalPercent,
			&transferredBytes, &totalBytes, &curItemSize,
			&completedBytes, &curItemPercent);
		bool isStarted = static_cast<OperateContentsJobBase *>(m_job)->m_transferStarted;
		if (gamedataGetHostDirection() == 0)
			pauseDuration = gamedataGetBackupPauseDuration();

		if (m_lastCount != curCount) {
			m_lastCount = curCount;
			paf::ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(dialogId, 18);
			if (barWidget != NULL) {
				paf::ui::ProgressBar *bar =
					static_cast<paf::ui::ProgressBar *>(barWidget);
				bar->SetLabelMode((paf::ui::ProgressBar::LabelMode)2);
				if (totalCount > 1) {
					paf::ui::Widget *label = bar->GetLabelWidget();
					wchar_t buf[32];
					sce_paf_swprintf(buf, 32, L"%llu/%llu", curCount, totalCount);
					paf::wstring labelStr(buf);
					label->SetString(labelStr);
				}
			}
		}

		if (m_lastPercent != totalPercent) {
			m_lastPercent = totalPercent;
			paf::ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(dialogId, 18);
			if (barWidget != NULL) {
				paf::ui::ProgressBar *bar =
					static_cast<paf::ui::ProgressBar *>(barWidget);
				if (m_lastCount == 1)
					bar->SetMaxValue(100.0f);
				bar->SetValue(totalPercent, totalPercent != 0.0f, paf::ui::ProgressBar::BAR_FORE);
			}
			if (totalPercent >= 100.0f) {
				paf::ui::Widget *timeWidget = SceCommonGuiDialog_8947FC23(dialogId, 19);
				if (timeWidget != NULL) {
					const wchar_t *fmt = g_plugin->GetString(
						paf::IDParam((uint32_t)0x95954687));
					paf::wstring formatted = shellFormatText(fmt, L"0");
					paf::wstring out(formatted.c_str());
					timeWidget->SetString(out);
				}
			}
		}

		if (totalPercent >= 100.0f || !isStarted)
			return;

		m_tickCounter++;
		bool doUpdate = false;
		if (s_copySpeedEstimator.isFirstUpdate) {
			if (m_tickCounter % 300 == 0) {
				m_tickCounter = 0;
				s_copySpeedEstimator.isFirstUpdate = false;
				doUpdate = true;
			}
		} else {
			if (m_tickCounter % 150 == 0) {
				m_tickCounter = 0;
				doUpdate = true;
			}
		}

		if (s_copySpeedEstimator.forceUpdate) {
			m_tickCounter = 0;
			s_copySpeedEstimator.forceUpdate = false;
			doUpdate = true;
		}

		if (!doUpdate || transferredBytes == 0)
			return;

		paf::ui::Widget *timeWidget = SceCommonGuiDialog_8947FC23(dialogId, 19);
		if (timeWidget == NULL)
			return;

		paf::rtc::GetCurrentTick(&m_curTick);
		float curSizeF = (float)curItemSize;
		int64_t remCurItem = (int64_t)(curSizeF - curSizeF * (curItemPercent / 100.0f));
		if (remCurItem < 0)
			remCurItem = 0;

		float elapsed = (float)(m_curTick - s_copySpeedEstimator.startTick - pauseDuration);
		float overallSpeed = (float)transferredBytes / elapsed;

		int64_t remCurUs = 0;
		if (s_copySpeedEstimator.avgSpeed > 0.0f)
			remCurUs = (int64_t)((float)remCurItem / s_copySpeedEstimator.avgSpeed);
		else if (overallSpeed > 0.0f)
			remCurUs = (int64_t)((float)remCurItem / overallSpeed);

		uint64_t remOtherBytes = 0;
		if (totalBytes - completedBytes != curItemSize)
			remOtherBytes = totalBytes - completedBytes - curItemSize;

		uint64_t remOtherUs = 0;
		if (overallSpeed > 0.0f)
			remOtherUs = (uint64_t)((float)remOtherBytes / overallSpeed);

		uint32_t perItemOverhead = 0;
		if (!m_isDeleteOrPlus && gamedataGetHostDirection() == 0) {
			perItemOverhead = 10;
			for (int32_t i = 0; i < 6; i++) {
				if (s_categoryOverheadTable[i].category == m_category) {
					perItemOverhead = s_categoryOverheadTable[i].overheadSeconds;
					break;
				}
			}
		}

		uint64_t overheadSec = (uint64_t)perItemOverhead * (totalCount - curCount + 1);
		float totalSec = (float)(remCurUs + remOtherUs) / 1000000.0f + (float)overheadSec;

		paf::wstring timeText;
		wchar_t numBuf[32];
		if (totalSec / 60.0f < 2.0f) {
			int64_t sec = (int64_t)totalSec;
			if (sec < 1)
				sec = 1;
			sce_paf_swprintf(numBuf, 32, L"%lld", sec);
			const wchar_t *fmt = g_plugin->GetString(paf::IDParam((uint32_t)0x95954687));
			timeText = shellFormatText(fmt, numBuf);
		} else {
			int64_t mins = (int64_t)(totalSec / 60.0f);
			sce_paf_swprintf(numBuf, 32, L"%lld", mins);
			const wchar_t *fmt = g_plugin->GetString(paf::IDParam((uint32_t)0x1F2827C8));
			timeText = shellFormatText(fmt, numBuf);
		}
		if (gamedataPatchGetFlag()) {
			paf::wstring out(timeText.c_str());
			timeWidget->SetString(out);
		} else {
			paf::wstring out(timeText.c_str());
			timeWidget->SetString(out);
		}
	}

	uint64_t m_curTick;
	uint64_t m_lastCount;
	float m_lastPercent;
	int32_t m_category;
	void *m_job;
	paf::Plugin *m_plugin;
	int32_t m_tickCounter;
	bool m_initialized;
	bool m_isDeleteOrPlus;
};

class BackupProgressUpdater : public CommonGuiLayoutDialogOpenHandler {
public:
	BackupProgressUpdater(void *job, paf::Plugin *plugin, int32_t isRestore)
		: m_job(job),
		  m_plugin(plugin),
		  m_totalBytes(0),
		  m_curBytes(0),
		  m_lastPercent(0.0f),
		  m_curTick(0),
		  m_lastTitle(L""),
		  m_tickCounter(0),
		  m_initialized(false),
		  m_isRestore(isRestore)
	{
		m_lastTitle.assign((const wchar_t *)NULL, 0);
	}

	virtual ~BackupProgressUpdater() {}

	virtual void operator()(SceInt32 dialogId)
	{
		uint64_t curBytes = 0;
		uint64_t totalBytes = 0;
		float percent = 0.0f;
		paf::wstring itemName;

		if (m_isRestore != 0)
			static_cast<HostRestoreJob *>(m_job)->GetProgress(0, 0, &percent, &curBytes, &totalBytes);
		else
			static_cast<UpdatePatchJob *>(m_job)->GetProgress(0, 0, &percent, &curBytes, &totalBytes);
		static_cast<HostRestoreJob *>(m_job)->GetCurrentTitle(&itemName);
		int32_t state = gamedataGetBackupStage();
		if (m_lastTitle != itemName) {
			m_lastTitle = itemName;
			paf::ui::Widget *titleWidget = SceCommonGuiDialog_8947FC23(dialogId, 2);
			if (titleWidget != NULL)
				titleWidget->SetString(itemName);
		}
		(void)state;

		if (m_lastPercent != percent) {
			m_lastPercent = percent;
			paf::ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(dialogId, 18);
			if (barWidget != NULL) {
				paf::ui::ProgressBar *bar =
					static_cast<paf::ui::ProgressBar *>(barWidget);
				bar->SetLabelMode((paf::ui::ProgressBar::LabelMode)2);
				paf::wstring curStr;
				paf::wstring totStr;
				shellSizeText(&curStr, curBytes);
				shellSizeText(&totStr, totalBytes);
				paf::wstring combined = curStr + L" / " + totStr;
				paf::ui::Widget *label = bar->GetLabelWidget();
				if (label != NULL)
					label->SetString(combined);
				bar->SetValue(percent, percent != 0.0f, paf::ui::ProgressBar::BAR_FORE);
			}
			if (percent >= 100.0f) {
				paf::ui::Widget *timeWidget = SceCommonGuiDialog_8947FC23(dialogId, 19);
				if (timeWidget != NULL) {
					const wchar_t *fmt = g_plugin->GetString(
						paf::IDParam((uint32_t)0x95954687));
					paf::wstring formatted = shellFormatText(fmt, L"0");
					timeWidget->SetString(formatted);
				}
			}
		}

		if (percent >= 100.0f || gamedataIsPromoting())
			return;

		m_tickCounter++;
		bool doUpdate = false;
		if (s_backupSpeedEstimator.isFirstUpdate) {
			if (m_tickCounter % 300 == 0) {
				m_tickCounter = 0;
				s_backupSpeedEstimator.isFirstUpdate = false;
				doUpdate = true;
			}
		} else {
			if (m_tickCounter % 150 == 0) {
				m_tickCounter = 0;
				doUpdate = true;
			}
		}

		if (s_backupSpeedEstimator.forceUpdate) {
			m_tickCounter = 0;
			s_backupSpeedEstimator.forceUpdate = false;
			doUpdate = true;
		}

		if (!doUpdate || curBytes == 0)
			return;

		paf::ui::Widget *timeWidget = SceCommonGuiDialog_8947FC23(dialogId, 19);
		if (timeWidget == NULL)
			return;

		paf::rtc::GetCurrentTick(&m_curTick);
		float elapsed = (float)(m_curTick - s_backupSpeedEstimator.startTick);
		float speed = s_backupSpeedEstimator.avgSpeed;
		if (speed <= 0.0f && elapsed > 0.0f)
			speed = (float)curBytes / elapsed;

		float totalSec = 0.0f;
		if (speed > 0.0f && totalBytes > curBytes)
			totalSec = ((float)(totalBytes - curBytes) / speed) / 1000000.0f;

		paf::wstring timeText;
		wchar_t numBuf[32];
		if (totalSec / 60.0f < 2.0f) {
			int64_t sec = (int64_t)totalSec;
			if (sec < 1)
				sec = 1;
			sce_paf_swprintf(numBuf, 32, L"%lld", sec);
			const wchar_t *fmt = g_plugin->GetString(paf::IDParam((uint32_t)0x95954687));
			timeText = shellFormatText(fmt, numBuf);
		} else {
			int64_t mins = (int64_t)(totalSec / 60.0f);
			sce_paf_swprintf(numBuf, 32, L"%lld", mins);
			const wchar_t *fmt = g_plugin->GetString(paf::IDParam((uint32_t)0x1F2827C8));
			timeText = shellFormatText(fmt, numBuf);
		}
		timeWidget->SetString(timeText);
	}

	void *m_job;
	paf::Plugin *m_plugin;
	uint64_t m_totalBytes;
	uint64_t m_curBytes;
	float m_lastPercent;
	uint64_t m_curTick;
	paf::wstring m_lastTitle;
	int32_t m_tickCounter;
	bool m_initialized;
	int32_t m_isRestore;
};

typedef char BackupProgressUpdaterSize[sizeof(BackupProgressUpdater) == 0x48 ? 1 : -1];

class CopyCancelDialogHandler : public CommonGuiDialogHandler {
public:
	CopyCancelDialogHandler(HostExportActionBar *bar) : m_bar(bar) {}
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		HostExportActionBar::OnCopyCancelButton(dialogId, button, m_bar);
	}
	virtual ~CopyCancelDialogHandler() {}

	HostExportActionBar *m_bar;
};

class CopyCompleteDialogHandler : public CommonGuiDialogHandler {
public:
	CopyCompleteDialogHandler(HostExportActionBar *bar) : m_bar(bar) {}
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
		if (m_bar != NULL) {
			m_bar->m_dialogId = -1;
			m_bar->NotifyEvent(m_bar->m_category == 12 ? 13 : 2);
		}
	}
	virtual ~CopyCompleteDialogHandler() {}

	HostExportActionBar *m_bar;
};

class OverwriteDialogHandler : public CommonGuiDialogHandler {
public:
	OverwriteDialogHandler(HostExportActionBar *bar) : m_bar(bar) {}
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		HostExportActionBar::OnOverwriteConfirmButton(dialogId, button, m_bar);
	}
	virtual ~OverwriteDialogHandler() {}

	HostExportActionBar *m_bar;
};

class RestoreConfirmDialogHandler : public CommonGuiDialogHandler {
public:
	RestoreConfirmDialogHandler(HostExportActionBar *bar) : m_bar(bar) {}
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(dialogId);
		if (m_bar != NULL)
			HostExportActionBar::OnRestoreConfirmButton(dialogId, button, m_bar);
	}
	virtual ~RestoreConfirmDialogHandler() {}

	HostExportActionBar *m_bar;
};

/* ------------------------------------------------------------------ */
/* HostExportActionBar: Ctor / Dtor / Open / Close / UI helpers       */
/* ------------------------------------------------------------------ */

static __attribute__((noinline)) void setActionBarBgColor(paf::ui::Widget *page,
							  const paf::math::v4 &color)
{
	if (page == NULL)
		return;
	paf::ui::Widget *bg = page->FindChild(paf::IDParam((uint32_t)0x7F0A991D), 0);
	if (bg != NULL) {
		paf::graph::DrawObj *drawObj = bg->GetDrawObj(0);
		if (drawObj != NULL) {
			paf::math::v4 c = color;
			drawObj->SetColor(c);
		}
	}
}

static void onActionBarCopyDecide(int32_t, paf::ui::Handler *, paf::ui::Event *, void *userData);

HostExportActionBar::HostExportActionBar(EventCallback cb, void *userData)
	: m_callback(cb),
	  m_userData(userData),
	  m_dialogId(-1),
	  m_cancelDialogId(-1),
	  m_plusLastError(0),
	  m_jobQueue(NULL),
	  m_currentJob(),
	  m_mode(0),
	  m_copyIds(),
	  m_importItems(),
	  m_backupItems(),
	  m_currentTitleId(),
	  m_category(0),
	  m_subCategory(0),
	  m_destPath(),
	  m_icon(),
	  m_srcPath(),
	  m_shellLocked(false),
	  m_selectAllMode(true),
	  m_isBusy(false),
	  m_hasError(false),
	  m_lastError(0),
	  m_isWaiting(false),
	  m_isDone(false),
	  m_confirmCtrl(NULL),
	  m_waitDialogId(-1),
	  m_isPlusOperating(false),
	  m_totalSelectedSize(0),
	  m_mutex("SceGamedataPluginMutexCond", 0),
	  m_cond(m_mutex, "SceGamedataPluginCond", 0),
	  m_shellEventResult(0),
	  m_plusUploadMode(0),
	  m_plusUploadItems(),
	  m_plusDownloadItems()
{
	m_jobQueue = g_jobQueue;
	m_currentJob.reset();
	m_copyIds.clear();
}

void HostExportActionBar::Close()
{
	gamedataAdjustPageHeightForBusyBar(false);
	paf::Plugin::PageCloseParam param;
	param.fade = true;
	g_plugin->PageClose(paf::IDParam((uint32_t)0xEF5A9EA5), param);
}

HostExportActionBar::~HostExportActionBar()
{
	if (m_shellLocked) {
		m_shellEventResult = 0;
		if (sceShellUtilUnlock(1) >= 0) {
			m_mutex.Lock();
			m_cond.Wait(0);
			int32_t res = m_shellEventResult;
			m_shellEventResult = 0;
			m_mutex.Unlock();
			if (res >= 0)
				sceShellUtilRegisterEventHandler(NULL, NULL);
		} else {
			sceShellUtilRegisterEventHandler(NULL, NULL);
		}
		m_shellLocked = false;
	}
	if (m_dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	Close();
}

void HostExportActionBar::Open(int32_t category)
{
	paf::ui::Widget *existing = g_plugin->PageRoot(paf::IDParam((uint32_t)0xEF5A9EA5));
	if (existing != NULL)
		return;

	paf::Plugin::PageOpenParam openParam;
	openParam.fade = true;
	paf::ui::Widget *page = g_plugin->PageOpen(paf::IDParam((uint32_t)0xEF5A9EA5), openParam);
	if (page == NULL)
		return;

	paf::math::v4 bgColor(0.1490196f, 0.15686275f, 0.1803922f, 0.95f);
	if (g_mode == GAMEDATA_MODE_PLUS_UPLOAD)
		bgColor = paf::math::v4(0.0f, 0.21568628f, 0.5686275f, 0.95f);
	setActionBarBgColor(page, bgColor);
	gamedataAdjustPageHeightForBusyBar(true);

	paf::ui::Widget *cancelBtn = page->FindChild(paf::IDParam((uint32_t)0x299842C6), 0);
	if (cancelBtn != NULL) {
		cancelBtn->AddEventListener(0x10000008,
			new paf::ui::EventCBListener(OnCopyButtonDecide, this), 0);
		cancelBtn->ReleaseFocus();
	}

	paf::ui::Widget *selectAllBtn = page->FindChild(paf::IDParam((uint32_t)0x9DE2C00A), 0);
	if (selectAllBtn != NULL) {
		selectAllBtn->AddEventListener(0x10000008,
			new paf::ui::EventCBListener(OnSelectAllButtonDecide, this), 0);

		paf::graph::TextLayout *layout = new paf::graph::TextLayout(NULL, NULL);
		if (layout != NULL) {
			paf::graph::TextStyle style;
			paf::graph::DrawObj *drawObj = selectAllBtn->GetDrawObj(1);
			if (drawObj != NULL && drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
				paf::graph::TextObj *textObj =
					static_cast<paf::graph::TextObj *>(drawObj);
				textObj->GetStyle(0, style);
				layout->SetStyle(0, 0, style);
			}
			layout->SetStyleAttribute((paf::graph::TextStyleAttribute)1, 0, 0, 28.0f);

			paf::wstring selectAllText(g_plugin->GetString(paf::IDParam((uint32_t)0x969EBB29)));
			layout->SetString(selectAllText);
			layout->Update(0, 0, 0);
			paf::math::v2 selectAllBounds;
			layout->GetBounds(selectAllBounds);

			paf::wstring deselectAllText(g_plugin->GetString(paf::IDParam((uint32_t)0x47611287)));
			layout->SetString(deselectAllText);
			layout->Update(0, 0, 0);
			paf::math::v2 deselectAllBounds;
			layout->GetBounds(deselectAllBounds);

			delete layout;
		}

		selectAllBtn->GetSize(0);
		paf::graph::DrawObj *drawObj = selectAllBtn->GetDrawObj(1);
		if (drawObj != NULL && drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
			paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(drawObj);
			textObj->SetStyleAttribute((paf::graph::TextStyleAttribute)1, 0, 0, 22.0f);
		}
		selectAllBtn->ReleaseFocus();
	}

	paf::ui::Widget *deleteBtn = page->FindChild(paf::IDParam((uint32_t)0x5FCD04A0), 0);
	if (deleteBtn != NULL) {
		if (category != 11 && category != 12) {
			deleteBtn->AddEventListener(0x10000008,
				new paf::ui::EventCBListener(OnDeleteButtonDecide, this), 0);
			static_cast<paf::ui::ButtonBase *>(deleteBtn)->Disable(0);
		}
		deleteBtn->ReleaseFocus();
	}

	paf::ui::Widget *copyBtn = page->FindChild(paf::IDParam((uint32_t)0x28D309C4), 0);
	if (copyBtn != NULL) {
		if (!gamedataIsMiniSettingsMode()) {
			if (category == 12) {
				paf::wstring label(g_plugin->GetString(
					paf::IDParam((uint32_t)0x805BECA6)));
				copyBtn->SetString(label);
				copyBtn->AddEventListener(0x10000008,
					new paf::ui::EventCBListener(OnPlusUploadButtonDecide, this), 0);
			} else {
				copyBtn->AddEventListener(0x10000008,
					new paf::ui::EventCBListener(onActionBarCopyDecide, this), 0);
			}
		}
		static_cast<paf::ui::ButtonBase *>(copyBtn)->Disable(0);
		copyBtn->ReleaseFocus();
	}

	if (gamedataIsMiniSettingsMode()) {
		if (selectAllBtn != NULL && deleteBtn != NULL && copyBtn != NULL) {
			paf::math::v4 zeroOffset(0.0f, 0.0f, 0.0f, 0.0f);
			paf::math::v4 pos = deleteBtn->GetPos(0, NULL, zeroOffset);
			selectAllBtn->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			pos = copyBtn->GetPos(0, NULL, zeroOffset);
			deleteBtn->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			copyBtn->Hide(0.0f, 0.0f);
		}
	} else if ((category == 11 || category == 12) &&
		   selectAllBtn != NULL && deleteBtn != NULL && copyBtn != NULL) {
		paf::math::v4 zeroOffset(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 pos = deleteBtn->GetPos(0, NULL, zeroOffset);
		if (selectAllBtn->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL) >= 0) {
			deleteBtn->Hide(0.0f, 0.0f);
			selectAllBtn->SetFocusDirectionWidget(3, copyBtn);
			copyBtn->SetFocusDirectionWidget(2, selectAllBtn);
		}
	}
}

void HostExportActionBar::SetCopyButtonEnabled(bool enabled)
{
	paf::ui::Widget *page = g_plugin->PageRoot(paf::IDParam((uint32_t)0xEF5A9EA5));
	if (page == NULL)
		return;
	paf::ui::ButtonBase *delBtn = static_cast<paf::ui::ButtonBase *>(
		page->FindChild(paf::IDParam((uint32_t)0x5FCD04A0), 0));
	paf::ui::ButtonBase *copyBtn = static_cast<paf::ui::ButtonBase *>(
		page->FindChild(paf::IDParam((uint32_t)0x28D309C4), 0));
	if (enabled) {
		if (delBtn != NULL)
			delBtn->Enable(0);
		if (copyBtn != NULL)
			copyBtn->Enable(0);
	} else {
		if (delBtn != NULL)
			delBtn->Disable(0);
		if (copyBtn != NULL)
			copyBtn->Disable(0);
	}
}

void HostExportActionBar::SetSelectAllMode(bool selectAll)
{
	paf::ui::Widget *page = g_plugin->PageRoot(paf::IDParam((uint32_t)0xEF5A9EA5));
	if (page == NULL)
		return;
	m_selectAllMode = selectAll;
	paf::ui::Widget *btn = page->FindChild(paf::IDParam((uint32_t)0x9DE2C00A), 0);
	if (btn == NULL)
		return;
	if (selectAll) {
		paf::wstring label(g_plugin->GetString(paf::IDParam((uint32_t)0x969EBB29)));
		btn->SetString(label);
	} else {
		paf::wstring label(g_plugin->GetString(paf::IDParam((uint32_t)0x47611287)));
		btn->SetString(label);
	}
}

void HostExportActionBar::SetSelectAllButtonEnabled(bool enabled)
{
	if (g_plugin == NULL)
		return;
	paf::ui::Widget *page = g_plugin->PageRoot(paf::IDParam((uint32_t)0xEF5A9EA5));
	if (page == NULL)
		return;
	paf::ui::Widget *child = page->FindChild(paf::IDParam((uint32_t)0x9DE2C00A), 0);
	paf::ui::ButtonBase *btn = NULL;
	if (child != NULL) {
		paf::ui::Widget *foundChild = page->FindChild(paf::IDParam((uint32_t)0x9DE2C00A), 0);
		if (foundChild->IsInherit(paf::ui::Button::TypeName()))
			btn = static_cast<paf::ui::ButtonBase *>(
				page->FindChild(paf::IDParam((uint32_t)0x9DE2C00A), 0));
	}
	if (btn != NULL) {
		if (enabled)
			btn->Enable(0);
		else
			btn->Disable(0);
	}
}

void HostExportActionBar::ShowErrorDialog(int32_t errorCode, uint64_t requiredSize,
					  HostExportActionBar *self)
{
	(void)self;
	paf::wstring msgText;
	bool useMsgDialog = false;
	paf::IDParam defaultMsgId((uint32_t)0x9997ED01);
	gamedataFormatErrorMessage(g_plugin, errorCode, requiredSize, m_category, m_lastError,
				   &defaultMsgId, &msgText, &useMsgDialog);
	if (useMsgDialog) {
		CommonGuiMessageDialogParam param;
		param.resourcePlugin = g_plugin;
		param.type = errorCode;
		param.defaultButton = 1;
		param.cancelButton = 0;
		param.title.format = msgText;
		param.handler = new CopyCompleteDialogHandler(this);
		m_dialogId = SceCommonGuiDialog_20B141F1(&param);
	} else {
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = g_plugin;
		param.text = msgText;
		param.handler = new CopyCompleteDialogHandler(this);
		m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	}
}

/* ------------------------------------------------------------------ */
/* Internal shell-lock, timer, and job-queue helpers                  */
/* ------------------------------------------------------------------ */

static inline int32_t lockShell(HostExportActionBar *bar)
{
	int32_t ret = sceShellUtilRegisterEventHandler(
		(ShellUtilEventHandler)HostExportActionBar::OnShellUtilEvent, bar);
	if (ret < 0)
		return ret;
	bar->m_shellEventResult = 0;
	ret = sceShellUtilLock(1);
	if (ret < 0) {
		sceShellUtilRegisterEventHandler(NULL, NULL);
		return ret;
	}
	bar->m_mutex.Lock();
	bar->m_cond.Wait(0);
	int32_t evRes = bar->m_shellEventResult;
	bar->m_shellEventResult = 0;
	if (evRes < 0) {
		sceShellUtilRegisterEventHandler(NULL, NULL);
		bar->m_mutex.Unlock();
		return evRes;
	}
	bar->m_mutex.Unlock();
	bar->m_shellLocked = true;
	return 0;
}

static inline void unlockShell(HostExportActionBar *bar)
{
	if (!bar->m_shellLocked)
		return;
	bar->m_shellEventResult = 0;
	if (sceShellUtilUnlock(1) >= 0) {
		bar->m_mutex.Lock();
		bar->m_cond.Wait(0);
		int32_t res = bar->m_shellEventResult;
		bar->m_shellEventResult = 0;
		bar->m_mutex.Unlock();
		if (res >= 0)
			sceShellUtilRegisterEventHandler(NULL, NULL);
	} else {
		sceShellUtilRegisterEventHandler(NULL, NULL);
	}
	bar->m_shellLocked = false;
}

static inline void killProgressTimer()
{
	paf::ui::Widget *page = g_plugin->PageRoot(paf::IDParam((uint32_t)0xEF5A9EA5));
	if (page != NULL)
		page->KillTimer(0x02000001);
}

static inline void setProgressTimer(HostExportActionBar *bar)
{
	paf::ui::Widget *page = g_plugin->PageRoot(paf::IDParam((uint32_t)0xEF5A9EA5));
	if (page != NULL) {
		page->SetTimerListener(0x02000001, 10000.0f,
			new paf::ui::EventCBListener(HostExportActionBar::OnProgressTimer, bar));
	}
}

static void onEmptyDialogCallback(int32_t dialogId, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	bar->m_dialogId = dialogId;
}

static void onTransferComplete(int32_t result, int32_t detailCode, uint64_t requiredSize,
			       const paf::vector<TransferCopyItem> &overwriteItems,
			       void *userData);
static void onHostTransferDone(int32_t result, int32_t detailCode, uint64_t requiredSize,
			       paf::vector<TransferCopyItem> *overwriteItems,
			       void *userData);
static void onPrecheckComplete(int32_t result, int32_t detailCode, uint64_t requiredSize,
			       void *job, void *userData);
static void onTransferComplete(int32_t result, int32_t detailCode, uint64_t requiredSize,
			       const paf::vector<TransferCopyItem> &overwriteItems,
			       void *userData);
static void onDeleteComplete(int32_t result, int32_t detailCode, uint64_t requiredSize,
			     void *userData);
static void onPlusUploadPrepareComplete(int32_t result, int32_t detailCode, uint64_t requiredSize,
					void *userData);
static void onPlusDownloadPrepareComplete(int32_t result, int32_t detailCode, uint64_t requiredSize,
					  void *userData);
static void onPlusOverwriteCheckComplete(int32_t status,
					 const paf::vector<PlusOverwriteItem> &items,
					 void *userData);
static void onPlusDownloadOverwriteComplete(int32_t status,
					    const paf::vector<PlusOverwriteItem> &items,
					    void *userData);
static void onPlusTransferExecComplete(int32_t result, void *userData);
static void onPlusAutoUploadPrepareComplete(int32_t result, const paf::vector<paf::string> *ids,
					    void *userData);
static void onPlusDeleteComplete(int32_t result, void *userData);
static void onHostTransferExecComplete(int32_t result, void *userData);
#ifdef FW_TYPE_TOOL
void onConfirmDialogButton(int32_t dialogId, int32_t button, void *userData);
#else
static void onConfirmDialogButton(int32_t dialogId, int32_t button, void *userData);
#endif
static void onConfirmDialogButtonEx(int32_t dialogId, int32_t button, void *userData);
static void onConfirmDialogWithWaitButton(int32_t dialogId, int32_t button, void *userData);
static void onPlusAutoCancelButton(int32_t, int32_t, void *userData);
static void onPlusCheckAuthComplete(int32_t result, void *userData);

static void onPlusAutoConfirmButton(int32_t dialogId, int32_t button, void *userData);
static void onPlusDeleteCancelButton(int32_t dialogId, int32_t button, void *userData);
static void onPlusDeleteCancelConfirmButton(int32_t dialogId, int32_t button, void *userData);
static void onPlusPrepareCancelButton(int32_t dialogId, int32_t button, void *userData);
static void onHostPrecheckDone(int32_t result, int32_t, uint64_t requiredSize,
			       uint64_t totalSize, paf::vector<HostBackupItem> *backupList,
			       paf::vector<TransferCopyItem> *overwriteList, void *userData);
static void onHostDeleteComplete(int32_t result, int32_t, int32_t, int32_t, int32_t,
				 void *userData);
static void onCancelTransferConfirmButton(int32_t dialogId, int32_t button, void *userData);
void onCancelBackupConfirmButton(int32_t dialogId, int32_t button, void *userData);
static void onProgressBarInit(int32_t, paf::ui::Handler *handler, paf::ui::Event *,
			      void *userData);
static void onPlusErrorOkButton(int32_t dialogId, int32_t button, void *userData);

/* ------------------------------------------------------------------ */
/* HostExportActionBar: Dialogs, Start*, Cancel*, and Callbacks       */
/* ------------------------------------------------------------------ */

static __attribute__((noinline)) void showWaitCancelDialog(HostExportActionBar *bar, uint32_t msgHash)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_plugin;
	param.layout = SceCommonGuiDialog_F8B2D7E1;
	param.text = paf::wstring(g_plugin->GetString(paf::IDParam(msgHash)));
	param.handler = new OverwriteDialogHandler(bar);
	bar->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

void HostExportActionBar::StartCopyJob()
{
	m_isDone = false;
	m_isWaiting = false;
	m_lastError = 0;

	if (gamedataGetHostDirection() == 1 && m_category == 9 && m_mode == 1) {
		uint64_t req = 0;
		int32_t ret = gamedataCheckUx0TempSpace(&req);
		if (ret < 0) {
			ShowErrorDialog(ret, req, this);
			return;
		}
	}

	int32_t lockRet = lockShell(this);
	if (lockRet < 0) {
		ShowErrorDialog(lockRet, 0, this);
		return;
	}

	setProgressTimer(this);
	m_isBusy = true;
	s_copySpeedEstimator.Reset();

	paf::common::SharedPtr<paf::job::JobItem> job;
	if (m_mode != 0) {
		m_lastError = 1;
		showWaitCancelDialog(this, 0x632B6733);
		if (gamedataGetHostDirection() != 0) {
			if (m_category == 9) {
				job = paf::common::SharedPtr<paf::job::JobItem>(
					new OverwriteConfirmationJob(
						reinterpret_cast<OverwriteConfirmationJob::DoneCallback>(onPrecheckComplete),
						m_category, &m_backupItems,
						reinterpret_cast<const Ps1VmcTargetInfo *>(&m_transferState[1]),
						&m_currentTitleId, this));
			} else {
				job = paf::common::SharedPtr<paf::job::JobItem>(
					new OverwriteConfirmationJob(
						reinterpret_cast<OverwriteConfirmationJob::DoneCallback>(onPrecheckComplete),
						m_category, &m_copyIds, m_hasError, this));
			}
		} else {
			job = paf::common::SharedPtr<paf::job::JobItem>(
				new OverwriteConfirmationJob(
					reinterpret_cast<OverwriteConfirmationJob::DoneCallback>(onPrecheckComplete),
					m_category, &m_importItems, &m_currentTitleId,
					m_hasError, this));
		}
	} else {
		m_lastError = 2;
		paf::wstring heading;
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
		m_dialogId = SceCommonGuiDialog_6CE14F66(
			g_plugin, heading, msg, &SceCommonGuiDialog_2A68B4A4, NULL, this);
		if (gamedataGetHostDirection() != 0) {
			if (m_category == 9) {
				job = paf::common::SharedPtr<paf::job::JobItem>(
					new OperatePs1SavedataContentsJob(
						reinterpret_cast<OperatePs1SavedataContentsJob::DoneCallback>(onHostDeleteComplete),
						&m_mode, &m_backupItems, &m_currentTitleId,
						reinterpret_cast<const Ps1VmcTargetInfo *>(&m_transferState[1]),
						this));
			} else {
				job = paf::common::SharedPtr<paf::job::JobItem>(
					new OperateContentsJob(
						reinterpret_cast<OperateContentsJob::DoneCallback>(onHostDeleteComplete),
						&m_mode, &m_copyIds, &m_category, &m_hasError, this));
			}
		} else {
			job = paf::common::SharedPtr<paf::job::JobItem>(
				new OperateHostContentsJob(
					reinterpret_cast<OperateHostContentsJob::DoneCallback>(onHostDeleteComplete),
					&m_mode, &m_importItems, &m_category, &m_hasError,
					&m_currentTitleId, this));
		}
	}

	if (job.get() != NULL) {
		m_jobQueue->Enqueue(job);
		m_currentJob = job;
	}
}

void HostExportActionBar::StartPlusUploadJob()
{
	setProgressTimer(this);
	m_isBusy = true;

	paf::wstring heading;
	paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
	m_dialogId = SceCommonGuiDialog_6CE14F66(
		g_plugin, heading, msg, &SceCommonGuiDialog_F8B2D7E1,
		onPlusPrepareCancelButton, this);

	if (m_category == 11 || m_category == 12) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new PlusUploadPrepareJob(
				g_plugin, &m_copyIds,
				static_cast<paf::map<paf::string, AppDataMapEntry> *>(
					(void *)(uintptr_t)m_plusUploadMode),
				&m_plusUploadItems, onPlusUploadPrepareComplete, this));
		m_jobQueue->Enqueue(job);
		m_currentJob = job;
	} else {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new PlusDownloadPrepareJob(
				g_plugin, &m_copyIds,
				static_cast<paf::map<paf::string, AppDataMapEntry> *>(
					(void *)(uintptr_t)m_plusUploadMode),
				&m_plusDownloadItems, onPlusDownloadPrepareComplete, this));
		m_jobQueue->Enqueue(job);
		m_currentJob = job;
	}
}

void HostExportActionBar::ClearPlusLastError()
{
	m_plusLastError = 0;
}

static void onPlusDeleteCompleteWrap(int32_t result, void *userData);

void HostExportActionBar::StartDeleteJob()
{
	if (lockShell(this) < 0)
		return;

	setProgressTimer(this);
	m_isBusy = true;

	paf::wstring heading;
	paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
	m_dialogId = SceCommonGuiDialog_6CE14F66(
		g_plugin, heading, msg, &SceCommonGuiDialog_F8B2D7E1,
		onPlusDeleteCancelButton, this);
	m_cancelDialogId = -1;
	m_plusLastError = 0;

	paf::common::SharedPtr<paf::job::JobItem> job(
		new PlusDeleteJob(&m_copyIds, onPlusDeleteCompleteWrap, this));
	m_jobQueue->Enqueue(job);
	m_currentJob = job;
}

void HostExportActionBar::NotifyEvent(int32_t eventId)
{
	unlockShell(this);
	m_isBusy = false;
	m_isWaiting = false;
	m_isDone = false;
	m_lastError = 0;
	if (m_callback != NULL)
		m_callback(eventId, m_userData);
}

void HostExportActionBar::StartPlusCopy(paf::vector<paf::string> ids, int32_t dir,
					int32_t category,
					paf::map<paf::string, AppDataMapEntry> *itemMap,
					int32_t hasTotalSize, uint64_t totalSize)
{
	m_mode = dir;
	m_category = category;
	m_copyIds = ids;
	m_plusUploadMode = (int32_t)(uintptr_t)itemMap;
	m_hasError = false;
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}

	paf::IDParam msgId;
	if (m_mode == 1) {
		if (!gamedataCheckBatteryForTransfer()) {
			msgId = paf::IDParam((uint32_t)0x164188BF);
			paf::wstring heading;
			paf::wstring msg(g_plugin->GetString(msgId));
			int32_t btn = SceCommonGuiDialog_EB559AFE(
				g_plugin, heading, msg, &SceCommonGuiDialog_AF75CA6D,
				(CommonGuiDialogOpenFunction)onEmptyDialogCallback, this);
			if (btn != 2) {
				NotifyEvent(0);
				m_isPlusOperating = false;
				return;
			}
		}

		if (hasTotalSize != 0) {
			uint64_t remaining = 0;
			plusGetTelephonyDataUsage(&remaining);
			if (remaining < totalSize) {
				paf::wstring sizeStr;
				shellSizeText(&sizeStr, remaining);
				const wchar_t *fmt = g_plugin->GetString(
					paf::IDParam((uint32_t)0x2CA92B34));
				paf::wstring text = shellFormatText(fmt, sizeStr.c_str());
				paf::wstring heading;
				SceCommonGuiDialog_EB559AFE(
					g_plugin, heading, text, &SceCommonGuiDialog_AF75CA6D,
					(CommonGuiDialogOpenFunction)onEmptyDialogCallback, this);
				if (category == 12)
					ShowErrorDialog((int32_t)0x80104820, 0, this);
				NotifyEvent(0);
				m_isPlusOperating = false;
				return;
			}
			if (plusResetTelephonyDataUsage() == 0) {
				paf::wstring heading;
				paf::wstring text(g_plugin->GetString(
					paf::IDParam((uint32_t)0xEAC623C8)));
				SceCommonGuiDialog_EB559AFE(
					g_plugin, heading, text, &SceCommonGuiDialog_AF75CA6D,
					(CommonGuiDialogOpenFunction)onEmptyDialogCallback, this);
			}
		}

		msgId = paf::IDParam(category == 3 ? (uint32_t)0x1E07F787 : (uint32_t)0xFA5A0133);
	} else {
		msgId = paf::IDParam(m_mode != 0 ? (uint32_t)0xFA5A0133 : (uint32_t)0xD5097C52);
	}

	if (m_isPlusOperating) {
		if (m_category == 3 || m_category == 11 || m_category == 12) {
			if (m_mode != 0)
				StartPlusUploadJob();
			else
				StartDeleteJob();
		} else {
			StartCopyJob();
		}
		m_isPlusOperating = false;
		return;
	}

	paf::wstring heading;
	paf::wstring text(g_plugin->GetString(msgId));
	m_dialogId = SceCommonGuiDialog_6CE14F66(
		g_plugin, heading, text, &SceCommonGuiDialog_92752DE2,
		onConfirmDialogButton, this);
}

void HostExportActionBar::StartVmcCopy(paf::vector<HostBackupItem> items, int32_t mode,
				       const paf::string &titleId, const void *vmcParam)
{
	m_mode = mode;
	m_category = 9;
	m_backupItems = items;
	m_currentTitleId = titleId;
	if (vmcParam != NULL)
		sceClibMemcpy(&m_transferState[1], vmcParam, 16);

	paf::IDParam msgId;
	if (m_mode == 1 && !gamedataCheckBatteryForTransfer()) {
		msgId = paf::IDParam((uint32_t)0x164188BF);
		paf::wstring heading;
		paf::wstring text(g_plugin->GetString(msgId));
		int32_t btn = SceCommonGuiDialog_EB559AFE(
			g_plugin, heading, text, &SceCommonGuiDialog_AF75CA6D,
			(CommonGuiDialogOpenFunction)onEmptyDialogCallback, this);
		if (btn != 2)
			return;
	}

	if (m_mode != 0) {
		uint32_t hash = 0x80873E08;
		if (gamedataIsHostTransferMode())
			hash = 0x17DFD1DE;
		else if (gamedataIsHostUsbMode())
			hash = 0xD9919767;
		msgId = paf::IDParam(hash);
		paf::wstring heading;
		paf::wstring text(g_plugin->GetString(msgId));
		m_dialogId = SceCommonGuiDialog_6CE14F66(
			g_plugin, heading, text, &SceCommonGuiDialog_92752DE2,
			onConfirmDialogButton, this);
	} else {
		paf::wstring heading;
		paf::wstring text(g_plugin->GetString(paf::IDParam((uint32_t)0xD5097C52)));
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = g_plugin;
		param.layout = SceCommonGuiDialog_92752DE2;
		param.text = text;
		param.handler = new RestoreConfirmDialogHandler(this);
		m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	}
}

void HostExportActionBar::StartImport(paf::vector<HostImportSelectedItem> items, int32_t mode,
				      int32_t category, const char *dirPath)
{
	m_mode = mode;
	m_category = category;
	m_importItems = items;
	m_hasError = false;
	if (dirPath != NULL) {
		paf::string s(dirPath);
		m_currentTitleId = s;
	}

	paf::IDParam msgId;
	if (m_mode == 1 && !gamedataCheckBatteryForTransfer()) {
		msgId = paf::IDParam((uint32_t)0x164188BF);
		paf::wstring heading;
		paf::wstring text(g_plugin->GetString(msgId));
		int32_t btn = SceCommonGuiDialog_EB559AFE(
			g_plugin, heading, text, &SceCommonGuiDialog_AF75CA6D,
			(CommonGuiDialogOpenFunction)onEmptyDialogCallback, this);
		if (btn != 2)
			return;
	}

	if (m_mode != 0) {
		uint32_t hash = 0x80873E08;
		if (gamedataIsHostTransferMode())
			hash = 0x17DFD1DE;
		else if (gamedataIsHostUsbMode())
			hash = 0xD9919767;
		msgId = paf::IDParam(hash);
		paf::wstring heading;
		paf::wstring text(g_plugin->GetString(msgId));
		m_dialogId = SceCommonGuiDialog_6CE14F66(
			g_plugin, heading, text, &SceCommonGuiDialog_92752DE2,
			onConfirmDialogButton, this);
	} else {
		msgId = paf::IDParam((uint32_t)0xD5097C52);
		paf::wstring heading;
		paf::wstring text(g_plugin->GetString(msgId));
		m_dialogId = SceCommonGuiDialog_6CE14F66(
			g_plugin, heading, text, &SceCommonGuiDialog_92752DE2,
			onConfirmDialogButton, this);
	}
}

void HostExportActionBar::StartPlusAutoUpload(paf::vector<paf::string> *plusEntries,
					      paf::vector<paf::string> *selectedIds,
					      paf::map<paf::string, AppDataMapEntry> *itemMap)
{
	paf::wstring heading;
	paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
	m_dialogId = SceCommonGuiDialog_6CE14F66(
		g_plugin, heading, msg, &SceCommonGuiDialog_F8B2D7E1,
		onPlusPrepareCancelButton, this);
	m_plusUploadMode = (int32_t)(uintptr_t)itemMap;

	paf::common::SharedPtr<paf::job::JobItem> job(
		new PlusAutoUploadPrepareJob(plusEntries, selectedIds, itemMap,
					     onPlusAutoUploadPrepareComplete, this));
	m_jobQueue->Enqueue(job);
	m_currentJob = job;
}

void HostExportActionBar::CancelOperation()
{
	if (m_jobQueue->NumItems() != 0)
		m_jobQueue->CancelAllItems();
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	if (m_isBusy) {
		paf::wstring heading;
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
		m_dialogId = SceCommonGuiDialog_6CE14F66(
			g_plugin, heading, msg, &SceCommonGuiDialog_2A68B4A4, NULL, this);
	}
}

void HostExportActionBar::OnShellUtilEvent(int32_t result, int32_t mode,
					   int32_t, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	if (mode == 1) {
		if (result < 0 && result != (int32_t)0x80101807) {
			sceShellUtilLock(1);
			return;
		}
		bar->m_shellEventResult = result;
		bar->m_cond.Notify();
	} else if (mode == 2 || mode == 3) {
		if (result < 0) {
			sceShellUtilUnlock(1);
			return;
		}
		bar->m_shellEventResult = result;
		bar->m_cond.Notify();
	}
}

void HostExportActionBar::OnPlusQueryDone()
{
	if (m_cancelDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_cancelDialogId);
		m_cancelDialogId = -1;
	}
	if (m_dialogId >= 0) {
		int32_t id = m_dialogId;
		SceCommonGuiDialog_BC311DC0(id);
		m_dialogId = -1;
		if (id == m_waitDialogId)
			m_waitDialogId = -1;
	}
	if (m_waitDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_waitDialogId);
		m_waitDialogId = -1;
	}
}

int32_t HostExportActionBar::GetPlusLastError()
{
	return m_plusLastError;
}

void HostExportActionBar::OnPlusQueryError()
{
	m_isPlusOperating = false;
	if (m_dialogId != 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	unlockShell(this);
}

void HostExportActionBar::ShowToast(uint32_t texHash)
{
	uint32_t hash = texHash != 0 ? texHash : 0xE14EE8B7;
	GameDataToastParam param;
	param.plugin = g_plugin;
	param.icon = g_plugin->GetTexture(paf::IDParam(hash));
	param.callback = OnToastComplete;
	param.userData = this;
	gamedataShowToastNotification(&param);
}

void HostExportActionBar::UnlockShellAndFinalize(bool notifyEvent)
{
	unlockShell(this);
	m_isBusy = false;
	killProgressTimer();
	if (m_plusUploadItems.size() != 0 || m_plusDownloadItems.size() != 0) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new PlusFinalizeJob(&m_plusUploadItems, &m_plusDownloadItems));
		m_jobQueue->Enqueue(job);
		m_currentJob = job;
	}
	gamedataEnqueueShowFreeSpaceJob();
	if (notifyEvent)
		NotifyEvent(8);
}

void HostExportActionBar::UnlockShellAndNotifyComplete()
{
	unlockShell(this);
	m_isBusy = false;
	killProgressTimer();
	if (m_plusUploadItems.size() != 0 || m_plusDownloadItems.size() != 0) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new PlusFinalizeJob(&m_plusUploadItems, &m_plusDownloadItems));
		m_jobQueue->Enqueue(job);
		m_currentJob = job;
	}
	NotifyEvent(11);
}

/* ------------------------------------------------------------------ */
/* Static event & dialog callbacks                                    */
/* ------------------------------------------------------------------ */

void HostExportActionBar::OnCopyButtonDecide(int32_t, paf::ui::Handler *,
					     paf::ui::Event *, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	gamedataPlayCommonSE(1);
	gamedataAdjustPageHeightForBusyBar(false);
	if (bar->m_callback != NULL)
		bar->m_callback(7, bar->m_userData);
}

void HostExportActionBar::OnSelectAllButtonDecide(int32_t, paf::ui::Handler *,
						  paf::ui::Event *, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar->m_callback != NULL)
		bar->m_callback(5, bar->m_userData);
	else
		gamedataPlayCommonSE(0);
}

void HostExportActionBar::OnPlusUploadButtonDecide(int32_t, paf::ui::Handler *,
						   paf::ui::Event *, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	gamedataPlayCommonSE(0);
	if (bar->m_callback != NULL)
		bar->m_callback(10, bar->m_userData);
}

void HostExportActionBar::OnDeleteButtonDecide(int32_t, paf::ui::Handler *,
					       paf::ui::Event *, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	gamedataPlayCommonSE(0);
	if (bar->m_callback != NULL)
		bar->m_callback(1, bar->m_userData);
}

void HostExportActionBar::OnProgressTimer(int32_t, paf::ui::Handler *,
					  paf::ui::Event *, void *)
{
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND |
			   SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF);
}

void HostExportActionBar::OnToastComplete(void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar != NULL)
		bar->NotifyEvent(4);
}

void HostExportActionBar::OnConfirmCtrlDone(int32_t, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	if (bar->m_confirmCtrl != NULL) {
		delete static_cast<HostAuthConfirmCtrl *>(bar->m_confirmCtrl);
		bar->m_confirmCtrl = NULL;
	}
	bar->NotifyEvent(2);
}

void HostExportActionBar::OnCopyCancelButton(int32_t dialogId, int32_t button, void *userData)
{
	(void)button;
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	bar->m_dialogId = -1;
	paf::wstring heading;
	paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0xAE9CEA4D)));
	bar->m_dialogId = SceCommonGuiDialog_6CE14F66(
		g_plugin, heading, msg, &SceCommonGuiDialog_6CD802FC,
		onCancelTransferConfirmButton, bar);
}

void HostExportActionBar::OnOverwriteConfirmButton(int32_t dialogId, int32_t button, void *userData)
{
	(void)button;
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	bar->m_dialogId = -1;
	if (bar->m_jobQueue->NumItems() != 0)
		bar->m_jobQueue->CancelAllItems();
	paf::wstring heading;
	paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
	bar->m_dialogId = SceCommonGuiDialog_6CE14F66(
		g_plugin, heading, msg, &SceCommonGuiDialog_2A68B4A4, NULL, bar);
}

void HostExportActionBar::OnRestoreConfirmButton(int32_t, int32_t button, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	if (button == 2 || button == 4) {
		if (bar->m_dialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
			bar->m_dialogId = -1;
		}
		bar->m_jobQueue->CancelAllItems();
		if (bar->m_category != 3 && bar->m_category != 11 && bar->m_category != 12) {
			bar->StartCopyJob();
		} else if (bar->m_mode != 0) {
			bar->StartPlusUploadJob();
		} else {
			bar->StartDeleteJob();
		}
	} else if (button == 3 || button == 5) {
		if (bar->m_dialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
			bar->m_dialogId = -1;
		}
		bar->m_jobQueue->CancelAllItems();
		bar->NotifyEvent(0);
	}
}

#ifdef FW_TYPE_TOOL
void onConfirmDialogButton(int32_t dialogId, int32_t button, void *userData)
#else
static void onConfirmDialogButton(int32_t dialogId, int32_t button, void *userData)
#endif
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	bar->m_dialogId = -1;
	if (button == 2 || button == 4) {
		if (bar->m_category == 3 || bar->m_category == 11 || bar->m_category == 12) {
			if (bar->m_mode != 0)
				bar->StartPlusUploadJob();
			else
				bar->StartDeleteJob();
		} else {
			bar->StartCopyJob();
		}
	} else if (button == 3 || button == 5) {
		bar->NotifyEvent(0);
	}
}

static void onConfirmDialogButtonEx(int32_t dialogId, int32_t button, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	bar->m_dialogId = -1;
	bar->m_waitDialogId = -1;
	if (button == 2 || button == 4) {
		if (bar->m_category == 3 || bar->m_category == 11 || bar->m_category == 12) {
			if (bar->m_mode != 0)
				bar->StartPlusUploadJob();
			else
				bar->StartDeleteJob();
		} else {
			bar->StartCopyJob();
		}
	} else if (button == 3 || button == 5) {
		if (bar->m_category == 12)
			bar->ShowErrorDialog((int32_t)0x80104820, 0, bar);
		else
			bar->NotifyEvent(0);
	}
}

static void onPlusAutoCancelButton(int32_t, int32_t, void *userData);
static void onPlusCheckAuthComplete(int32_t result, void *userData);

static void onPlusAutoConfirmButton(int32_t dialogId, int32_t button, void *userData)
{
	(void)button;
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (bar != NULL) {
		paf::wstring heading;
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
		bar->m_dialogId = SceCommonGuiDialog_6CE14F66(
			g_plugin, heading, msg, &SceCommonGuiDialog_F8B2D7E1,
			onPlusAutoCancelButton, bar);
		paf::common::SharedPtr<paf::job::JobItem> job(
			new PlusCheckAuthJob(onPlusCheckAuthComplete, bar));
		bar->m_jobQueue->Enqueue(job);
	}
}

static void onPlusPrepareCancelButton(int32_t, int32_t, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	bar->m_currentJob.reset();
	if (bar->m_jobQueue->NumItems() != 0)
		bar->m_jobQueue->CancelAllItems();
}

static void onPlusAutoCancelButton(int32_t, int32_t, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	bar->m_isPlusOperating = false;
	bar->m_currentJob.reset();
	if (bar->m_jobQueue != NULL && bar->m_jobQueue->NumItems() != 0)
		bar->m_jobQueue->CancelAllItems();
	if (bar->m_callback != NULL)
		bar->m_callback(14, bar->m_userData);
}

static void onPlusDeleteCancelButton(int32_t, int32_t, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	paf::wstring heading;
	paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x856D442C)));
	bar->m_cancelDialogId = SceCommonGuiDialog_6CE14F66(
		g_plugin, heading, msg, &SceCommonGuiDialog_6CD802FC,
		onPlusDeleteCancelConfirmButton, bar);
}

static void onPlusDeleteCancelConfirmButton(int32_t dialogId, int32_t button, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	bar->m_cancelDialogId = -1;
	if (button == 4) {
		bar->m_currentJob.reset();
		if (bar->m_jobQueue->NumItems() != 0)
			bar->m_jobQueue->CancelAllItems();
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		paf::wstring heading;
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
		bar->m_dialogId = SceCommonGuiDialog_6CE14F66(
			g_plugin, heading, msg, &SceCommonGuiDialog_2A68B4A4, NULL, bar);
	}
}

static void onPlusErrorOkButton(int32_t dialogId, int32_t, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (bar != NULL)
		bar->NotifyEvent(9);
}

static void onHostTransferExecComplete(int32_t result, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	if (result < 0)
		bar->ShowErrorDialog(result, 0, bar);
	else
		bar->NotifyEvent(4);
}

static void onPrecheckComplete(int32_t result, int32_t detailCode, uint64_t requiredSize,
			       void *job, void *userData)
{
	(void)detailCode;
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;

	OverwriteConfirmationJob *precheck = static_cast<OverwriteConfirmationJob *>(job);
	int32_t itemCount = (precheck != NULL && precheck->HasOverwriteItems()) ? 1 : 0;
	bar->m_currentJob.reset();

	if (result == 0 && itemCount >= 1) {
		bar->m_isBusy = true;
		s_copySpeedEstimator.Reset();
		if (bar->m_mode == 1 &&
		    ((gamedataGetHostDirection() == 0 && bar->m_category != 13) ||
		     gamedataGetHostDirection() == 1)) {
			if (bar->m_dialogId != -1) {
				SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
				bar->m_dialogId = -1;
			}
			CommonGuiLayoutDialogParam param;
			param.resourcePlugin = g_plugin;
			param.layout = SceCommonGuiDialog_95087497;
			param.text = paf::wstring(g_plugin->GetString(
				paf::IDParam((uint32_t)0x59731C98)));
			if (bar->m_category == 14 && bar->m_mode == 1 && !gamedataIsHostTransferMode())
				param.handler = new OverwriteDialogHandler(bar);
			else
				param.handler = new CopyCancelDialogHandler(bar);
			bar->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
			SceCommonGuiDialog_17091699(
				bar->m_dialogId,
				new CopyProgressUpdater(NULL, bar->m_category, g_plugin, false), 1.0f);
		}
		if (gamedataGetHostDirection() == 0 && bar->m_category == 13) {
			paf::common::SharedPtr<paf::job::JobItem> patchJob(
				new CheckPatchJob(
					reinterpret_cast<CheckPatchJob::DoneCallback>(onHostPrecheckDone),
					&bar->m_importItems, bar));
			bar->m_jobQueue->Enqueue(patchJob);
			bar->m_currentJob = patchJob;
		} else if (gamedataGetHostDirection() == 0) {
			paf::vector<HostImportSelectedItem> importItems;
			paf::vector<HostImportSelectedItem> overwriteHost;
			paf::vector<HostBackupItem> ps1Items;
			paf::vector<HostBackupItem> overwritePs1;
			if (precheck != NULL) {
				precheck->SwapHostItems(&importItems);
				precheck->SwapHostOverwriteItems(&overwriteHost);
				precheck->SwapPs1Items(&ps1Items);
				precheck->SwapPs1OverwriteItems(&overwritePs1);
			}
			OperateHostContentsJob *rawOp = new OperateHostContentsJob(
				onHostTransferDone, &bar->m_mode,
				importItems.empty() ? &bar->m_importItems : &importItems,
				&bar->m_category, &bar->m_hasError, &bar->m_currentTitleId, bar);
			paf::vector<TransferCopyItem> owList;
			rawOp->SetOverwriteList(owList);
			paf::common::SharedPtr<paf::job::JobItem> opJob(rawOp);
			bar->m_jobQueue->Enqueue(opJob);
			bar->m_currentJob = opJob;
		} else {
			paf::vector<paf::string> localItems;
			if (precheck != NULL)
				precheck->SwapLocalItems(&localItems);
			paf::common::SharedPtr<paf::job::JobItem> opJob(
				new OperateContentsJob(onHostTransferDone, &bar->m_mode,
						       localItems.empty() ? &bar->m_copyIds : &localItems,
						       &bar->m_category, &bar->m_hasError, bar));
			bar->m_jobQueue->Enqueue(opJob);
			bar->m_currentJob = opJob;
		}
		return;
	}

	killProgressTimer();
	if (bar->m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}
	bar->m_isBusy = false;

	if (result == 1) {
		bar->NotifyEvent(6);
	} else if (result == 2) {
		bar->m_isBusy = true;
		paf::vector<TransferCopyItem> overwriteList;
		if (precheck != NULL)
			precheck->TakeErrorItems(&overwriteList);
		paf::common::SharedPtr<paf::job::JobItem> execJob(
			new HostTransferExecJob(onHostTransferExecComplete, bar->m_category,
						&bar->m_currentTitleId, &overwriteList, bar));
		bar->m_jobQueue->Enqueue(execJob);
		bar->m_currentJob = execJob;
	} else if (result < 0) {
		bar->ShowErrorDialog(result, requiredSize, bar);
	} else if (itemCount < 1) {
		bar->NotifyEvent(4);
	}
}

static void onTransferComplete(int32_t result, int32_t detailCode, uint64_t requiredSize,
			       const paf::vector<TransferCopyItem> &overwriteItems,
			       void *userData)
{
	(void)detailCode;
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;

	unlockShell(bar);
	killProgressTimer();
	bar->m_isBusy = false;
	bar->m_currentJob.reset();
	if (bar->m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}

	if (result == 0) {
		bar->ShowToast(0);
	} else if (result == 1) {
		bar->NotifyEvent(6);
	} else if (result == 2) {
		bar->m_isBusy = true;
		paf::common::SharedPtr<paf::job::JobItem> execJob(
			new HostTransferExecJob(onHostTransferExecComplete, bar->m_category,
						&bar->m_currentTitleId, &overwriteItems, bar));
		bar->m_jobQueue->Enqueue(execJob);
		bar->m_currentJob = execJob;
	} else {
		bar->ShowErrorDialog(result, requiredSize, bar);
	}
}

static void onDeleteComplete(int32_t result, int32_t detailCode, uint64_t requiredSize, void *userData)
{
	(void)detailCode;
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	unlockShell(bar);
	killProgressTimer();
	bar->m_isBusy = false;
	bar->m_currentJob.reset();
	if (bar->m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}
	if (result < 0)
		bar->ShowErrorDialog(result, requiredSize, bar);
	else
		bar->NotifyEvent(4);
}

static void onPlusTransferExecComplete(int32_t result, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	unlockShell(bar);
	bar->m_isBusy = false;
	killProgressTimer();
	if (bar->m_plusUploadItems.size() != 0 || bar->m_plusDownloadItems.size() != 0) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new PlusFinalizeJob(&bar->m_plusUploadItems, &bar->m_plusDownloadItems));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
	}
	if (result == (int32_t)0x801048D4) {
		bar->NotifyEvent(9);
	} else {
		gamedataEnqueueShowFreeSpaceJob();
		bar->NotifyEvent(8);
	}
}

static void onPlusUploadPrepareComplete(int32_t result, int32_t detailCode, uint64_t requiredSize,
					void *userData)
{
	(void)detailCode;
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	if (bar->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}
	if (result != 0) {
		if (result == (int32_t)0x80550707 || result == (int32_t)0x80104806) {
			bar->UnlockShellAndFinalize(true);
		} else {
			bar->ShowErrorDialog(result, requiredSize, bar);
			bar->UnlockShellAndFinalize(false);
		}
		return;
	}
	paf::common::SharedPtr<paf::job::JobItem> job(
		new PlusOverwriteCheckJob(g_plugin, &bar->m_plusUploadItems, bar->m_category,
					  onPlusOverwriteCheckComplete, bar));
	bar->m_jobQueue->Enqueue(job);
	bar->m_currentJob = job;
}

static void onPlusDownloadPrepareComplete(int32_t result, int32_t detailCode, uint64_t requiredSize,
					  void *userData)
{
	(void)detailCode;
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	if (bar->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}
	if (result != 0) {
		if (result == (int32_t)0x80550707 || result == (int32_t)0x80104806) {
			bar->UnlockShellAndFinalize(true);
		} else {
			bar->ShowErrorDialog(result, requiredSize, bar);
			bar->UnlockShellAndFinalize(false);
		}
		return;
	}
	paf::common::SharedPtr<paf::job::JobItem> job(
		new PlusDownloadOverwriteCheckJob(
			g_plugin, &bar->m_plusDownloadItems,
			reinterpret_cast<paf::map<paf::string, AppDataMapEntry> *>(
				(uintptr_t)bar->m_plusUploadMode),
			onPlusDownloadOverwriteComplete, bar));
	bar->m_jobQueue->Enqueue(job);
	bar->m_currentJob = job;
}

static void onPlusOverwriteCheckComplete(int32_t status,
					 const paf::vector<PlusOverwriteItem> &items,
					 void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (status == 2) {
		bar->m_isBusy = true;
		paf::common::SharedPtr<paf::job::JobItem> job(
			new PlusTransferExecJob(onPlusTransferExecComplete, bar->m_category,
						&items, bar));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
	} else if (bar->m_category == 12) {
		bar->UnlockShellAndNotifyComplete();
	} else {
		bar->UnlockShellAndFinalize(true);
	}
}

static void onPlusDownloadOverwriteComplete(int32_t status,
					    const paf::vector<PlusOverwriteItem> &items,
					    void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (status == 2) {
		bar->m_isBusy = true;
		paf::common::SharedPtr<paf::job::JobItem> job(
			new PlusTransferExecJob(onPlusTransferExecComplete, bar->m_category,
						&items, bar));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
	} else {
		bar->UnlockShellAndFinalize(true);
	}
}

static void onPlusAutoUploadPrepareComplete(int32_t result, const paf::vector<paf::string> *ids,
					    void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	if (bar->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}
	if (result == (int32_t)0x80104806) {
		bar->NotifyEvent(12);
		return;
	}
	if (result < 0) {
		bar->ShowErrorDialog(result, 0, bar);
		return;
	}
	if (ids == NULL)
		return;
	if (ids->size() == 0) {
		bar->NotifyEvent(11);
		return;
	}

	int32_t lockRet = lockShell(bar);
	if (lockRet < 0) {
		bar->ShowErrorDialog(lockRet, 0, bar);
		return;
	}

	paf::wstring heading;
	paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x22CB7A83)));
	bar->m_dialogId = SceCommonGuiDialog_6CE14F66(
		g_plugin, heading, msg, &SceCommonGuiDialog_AF75CA6D,
		onPlusAutoConfirmButton, bar);
	bar->m_isPlusOperating = true;
}

static __attribute__((noinline)) void onPlusDeleteComplete(int32_t result, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	if (bar->m_cancelDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(bar->m_cancelDialogId);
		bar->m_cancelDialogId = -1;
	}
	if (bar->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}
	unlockShell(bar);
	killProgressTimer();
	bar->m_isBusy = false;
	bar->m_currentJob.reset();

	if (result == (int32_t)0x80104806) {
		bar->NotifyEvent(6);
		return;
	}
	if (result < 0) {
		bar->m_plusLastError = result;
		paf::wstring heading;
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x856D442C)));
		bar->m_dialogId = SceCommonGuiDialog_6CE14F66(
			g_plugin, heading, msg, &SceCommonGuiDialog_AF75CA6D,
			onPlusErrorOkButton, bar);
		return;
	}
	bar->NotifyEvent(8);
}

static void onPlusCheckAuthComplete(int32_t result, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL)
		return;
	if (result < 0) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
		bar->m_isPlusOperating = false;
	}
	if (result == (int32_t)0x80104806) {
		unlockShell(bar);
		return;
	}
	if (result >= 0) {
		if (bar->m_callback != NULL)
			bar->m_callback(3, bar->m_userData);
	} else {
		bar->ShowErrorDialog(result, 0, bar);
	}
}

static void onActionBarCopyDecide(int32_t, paf::ui::Handler *, paf::ui::Event *, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	gamedataPlayCommonSE(0);
	if (bar == NULL)
		return;
	if (bar->m_category == 11 || bar->m_category == 3) {
		int32_t lockRet = lockShell(bar);
		if (lockRet < 0) {
			bar->ShowErrorDialog(lockRet, 0, bar);
			return;
		}
		paf::wstring heading;
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
		bar->m_dialogId = SceCommonGuiDialog_6CE14F66(
			g_plugin, heading, msg, &SceCommonGuiDialog_F8B2D7E1,
			onPlusAutoCancelButton, bar);
		paf::common::SharedPtr<paf::job::JobItem> job(
			new PlusCheckAuthJob(onPlusCheckAuthComplete, bar));
		bar->m_jobQueue->Enqueue(job);
	} else if (bar->m_callback != NULL) {
		bar->m_callback(3, bar->m_userData);
	}
}

static void onConfirmDialogWithWaitButton(int32_t dialogId, int32_t button, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	bar->m_dialogId = -1;
	bar->m_waitDialogId = -1;
	if (button == 2 || button == 4) {
		if (bar->m_category == 3 || bar->m_category == 11 || bar->m_category == 12) {
			if (bar->m_mode != 0)
				bar->StartPlusUploadJob();
			else
				bar->StartDeleteJob();
		} else {
			bar->StartCopyJob();
		}
	} else if (button == 3 || button == 5) {
		if (bar->m_category == 12)
			bar->ShowErrorDialog((int32_t)0x80104820, 0, bar);
		else
			bar->NotifyEvent(0);
	}
}

static void onCopyCompleteButton(int32_t dialogId, int32_t, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	bar->m_dialogId = -1;
	bar->NotifyEvent(bar->m_category == 12 ? 13 : 2);
}

static void onCopyProgressDialogOpen(int32_t dialogId, void *userData)
{
	paf::ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(dialogId, 18);
	if (barWidget != NULL) {
		paf::ui::EventCBListener *listener =
			new paf::ui::EventCBListener(onProgressBarInit, userData);
		barWidget->AddEventListener(0x20001000, listener, false);
	}
}

static __attribute__((noinline)) void showProgressDialogInternal(HostExportActionBar *bar, uint32_t msgHash,
				       CommonGuiDialogHandler *handler)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_plugin;
	param.text = paf::wstring(g_plugin->GetString(paf::IDParam(msgHash)));
	param.layout = SceCommonGuiDialog_95087497;
	param.handler = handler != NULL ? handler : new CopyCancelDialogHandler(bar);
	param.waitTransition = true;
	int32_t id = SceCommonGuiDialog_CCFCD9A6(&param);
	bar->m_dialogId = id;
	if (id != -1) {
		paf::ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(id, 18);
		static_cast<paf::ui::ProgressBar *>(barWidget)->SetLabelMode(
			(paf::ui::ProgressBar::LabelMode)2);
	}
}

static __attribute__((noinline)) void openCopyProgressDialog(HostExportActionBar *bar, void *job)
{
	showProgressDialogInternal(bar, 0x59731C98, NULL);
	s_copySpeedEstimator.forceUpdate = true;
	SceCommonGuiDialog_B1BA8D9E(bar->m_dialogId,
				    (CommonGuiDialogOpenFunction)onCopyProgressDialogOpen, job);
	SceCommonGuiDialog_17091699(
		bar->m_dialogId,
		new CopyProgressUpdater(bar->m_currentJob.get(), bar->m_category, g_plugin, false),
		1.0f);
}

static void onSpeedSampleTimer(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);

void gamedataOnCopyProgressTimer(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData)
{
	onSpeedSampleTimer(type, handler, event, userData);
}

static void onSpeedSampleTimer(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	uint64_t curItemSize = 0;
	uint64_t completedBytes = 0;
	float curItemPercent = 0.0f;
	static_cast<OperateContentsJobBase *>(s_copySpeedEstimator.job)->GetProgress(
		NULL, NULL, NULL, NULL, NULL, &curItemSize, &completedBytes, &curItemPercent);
	uint64_t curBytes = (uint64_t)((float)curItemSize * (curItemPercent / 100.0f));
	uint64_t delta = 0;
	if (curBytes > s_copySpeedEstimator.prevBytes)
		delta = curBytes - s_copySpeedEstimator.prevBytes;
	s_copySpeedEstimator.prevBytes = curBytes;

	if (delta == 0 && s_copySpeedEstimator.samples.size() == 36) {
		uint64_t sum = 0;
		int32_t idx = 0;
		for (paf::list<uint32_t>::iterator it = s_copySpeedEstimator.samples.begin();
		     it != s_copySpeedEstimator.samples.end(); ++it) {
			sum += *it;
			idx++;
			if (idx >= 35 && sum == 0)
				return;
		}
	}

	if (s_copySpeedEstimator.samples.size() >= 36)
		s_copySpeedEstimator.samples.pop_front();
	s_copySpeedEstimator.samples.push_back((uint32_t)delta);

	uint64_t total = 0;
	for (paf::list<uint32_t>::iterator it = s_copySpeedEstimator.samples.begin();
	     it != s_copySpeedEstimator.samples.end(); ++it) {
		total += *it;
	}
	if (s_copySpeedEstimator.samples.size() != 0) {
		float denom = (float)(5000 * s_copySpeedEstimator.samples.size()) * 1000.0f;
		s_copySpeedEstimator.avgSpeed = (float)total / denom;
	} else {
		s_copySpeedEstimator.avgSpeed = 0.0f;
	}
}


/* ------------------------------------------------------------------ */
/* Remaining Wave 9b functions (0x810173F2..0x8102124C)               */
/* ------------------------------------------------------------------ */

static void onDeleteConfirmTextLayout(int32_t, paf::ui::Handler *handler,
				      paf::ui::Event *, void *)
{
	if (handler == NULL)
		return;

	paf::ui::Widget *textWidget = static_cast<paf::ui::Widget *>(handler);
	paf::ui::Widget *parent = textWidget->m_parent;
	if (parent != NULL) {
		paf::ui::Widget *sizeWidget =
			parent->FindChild(paf::IDParam((uint32_t)0x185044D8), 0);
		if (sizeWidget != NULL) {
			uint32_t lineCount = 0;
			static_cast<paf::ui::Text *>(textWidget)->GetLineCount(lineCount);
			if (lineCount > 1) {
				paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
				paf::math::v4 *curTextSize = textWidget->GetSize(0);
				paf::math::v4 textSize(
					curTextSize->extract_x() + 50.0f,
					curTextSize->extract_y(),
					curTextSize->extract_z(),
					curTextSize->extract_w());
				textWidget->SetSize(textSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);

				paf::math::v4 curTextPos = textWidget->GetPos(0, NULL, zero);
				paf::math::v4 textPos(
					curTextPos.extract_x() + 50.0f,
					curTextPos.extract_y(),
					curTextPos.extract_z(),
					curTextPos.extract_w());
				textWidget->SetPos(textPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

				paf::math::v4 *curSizeSize = sizeWidget->GetSize(0);
				paf::math::v4 siblingSize(
					curSizeSize->extract_x() - 50.0f,
					curSizeSize->extract_y(),
					curSizeSize->extract_z(),
					curSizeSize->extract_w());
				sizeWidget->SetSize(siblingSize, NULL, 0x10004, 0, 0.0f, NULL,
						    NULL);

				paf::math::v4 curSizePos = sizeWidget->GetPos(0, NULL, zero);
				paf::math::v4 siblingPos(
					curSizePos.extract_x() + 50.0f,
					curSizePos.extract_y(),
					curSizePos.extract_z(),
					curSizePos.extract_w());
				sizeWidget->SetPos(siblingPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			}
		}
	}
	textWidget->DeleteEventCallback(0x00100004, onDeleteConfirmTextLayout, NULL);
}

static void onDeleteConfirmSizeDone(int32_t result, int32_t, uint64_t totalSize, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL || result < 0)
		return;

	bar->m_totalSelectedSize = totalSize;
	paf::wstring sizeText(L"");
	shellSizeText(&sizeText, totalSize);

	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::ui::Widget *container = SceCommonGuiDialog_8947FC23(bar->m_dialogId, 10);
	if (container != NULL) {
		paf::ui::Widget *sizeWidget = NULL;
		if (container->FindChild(paf::IDParam((uint32_t)0x185044D8), 0) != NULL) {
			paf::ui::Widget *cand =
				container->FindChild(paf::IDParam((uint32_t)0x185044D8), 0);
			if (cand->IsInherit(paf::ui::Text::TypeName())) {
				sizeWidget =
					container->FindChild(paf::IDParam((uint32_t)0x185044D8), 0);
			}
		}
		if (sizeWidget != NULL) {
			sizeWidget->Hide(0.0f, 0.0f);
			sizeWidget->SetString(sizeText);
			sizeWidget->Show(0xFF, new paf::Timer(250.0f), NULL, 0.0f);
		}
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

void HostExportActionBar::ShowDeleteConfirmDialog(
	int32_t, const paf::vector<paf::string> *ids,
	const paf::vector<HostBackupItem> *backupItems)
{
	paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0xD5097C52)));
	if (gamedataGetHostDirection() == 1) {
		uint32_t msgHash = 0xD5097C52;
		switch (m_category) {
		case 4:
			msgHash = 0xDB90F695;
			break;
		case 6:
		case 9:
		case 11:
			msgHash = 0x386419E9;
			break;
		case 10:
			msgHash = 0x11126D51;
			break;
		default:
			break;
		}
		msg = g_plugin->GetString(paf::IDParam(msgHash));

		AppInfoSClientG appInfo;
		if (appInfo.Initialize() >= 0) {
			paf::vector<paf::string> installedSpecial;
			for (const char *const *cur = s_specialTitleIds; *cur != NULL; ++cur) {
				paf::string tid(*cur);
				if (appInfo.HasAppInfo(&tid)) {
					installedSpecial.push_back(paf::string(*cur));
				}
			}
			if (!installedSpecial.empty()) {
				bool allSelected = true;
				for (paf::vector<paf::string>::iterator it =
					     installedSpecial.begin();
				     it != installedSpecial.end(); ++it) {
					bool found = false;
					for (paf::vector<paf::string>::iterator sel =
						     m_copyIds.begin();
					     sel != m_copyIds.end(); ++sel) {
						if (sce_paf_strcmp(sel->c_str(), it->c_str()) ==
						    0) {
							found = true;
							break;
						}
					}
					if (!found) {
						allSelected = false;
						break;
					}
				}
				if (allSelected) {
					msg.append(L"\n");
					msg.append(g_plugin->GetString(
						paf::IDParam((uint32_t)0xC61971D6)));
				}
			}
		}
	}

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_plugin;
	param.text = msg;
	param.layout = SceCommonGuiDialog_92752DE2;
	param.handler = new CopyCompleteDialogHandler(this);
	int32_t dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (dialogId < 0)
		return;

	m_dialogId = dialogId;
	if (gamedataGetHostDirection() == 1) {
		paf::ui::Widget *container = SceCommonGuiDialog_8947FC23(m_dialogId, 10);
		if (container == NULL)
			return;
		paf::Plugin::TemplateOpenParam openParam;
		if (g_plugin->TemplateOpen(container, paf::IDParam((uint32_t)0x01965677),
					   openParam) < 0)
			return;

		paf::ui::Widget *labelWidget =
			container->FindChild(paf::IDParam((uint32_t)0xFD16EC23), 0);
		if (labelWidget != NULL) {
			paf::ui::EventCBListener *listener =
				new paf::ui::EventCBListener(onDeleteConfirmTextLayout, NULL);
			labelWidget->AddEventListener(0x00100004, listener, false);
		}

		if (m_totalSelectedSize != 0) {
			paf::ui::Widget *sizeWidget =
				container->FindChild(paf::IDParam((uint32_t)0x185044D8), 0);
			if (sizeWidget != NULL) {
				paf::wstring sizeText;
				shellSizeText(&sizeText, m_totalSelectedSize);
				sizeWidget->SetString(sizeText);
			}
		} else if (backupItems != NULL) {
			paf::ui::Widget *sizeWidget =
				container->FindChild(paf::IDParam((uint32_t)0x185044D8), 0);
			if (sizeWidget != NULL) {
				uint64_t total = 0;
				for (size_t i = 0; i < backupItems->size(); ++i) {
					total += ((uint64_t)(uint8_t)(*backupItems)[i].itemType) << 13;
				}
				m_totalSelectedSize = total;
				paf::wstring sizeText;
				shellSizeText(&sizeText, total);
				sizeWidget->SetString(sizeText);
			}
		} else if (ids != NULL) {
			HostConfirmSizeJob *job =
				new HostConfirmSizeJob(onDeleteConfirmSizeDone, m_category, ids,
						       this);
			if (job != NULL) {
				paf::common::SharedPtr<paf::job::JobItem> sp(job);
				m_jobQueue->Enqueue(sp);
			}
		} else {
			paf::ui::Widget *sizeWidget =
				container->FindChild(paf::IDParam((uint32_t)0x185044D8), 0);
			if (sizeWidget != NULL) {
				paf::wstring dash(L"-");
				sizeWidget->SetString(dash);
			}
		}
	}
}

void HostExportActionBar::StartDelete(const paf::vector<paf::string> *ids, int32_t dir,
				      int32_t category)
{
	m_mode = dir;
	m_category = category;
	m_copyIds = *ids;
	m_hasError = false;

	if (m_mode == 1 && !gamedataCheckBatteryForTransfer()) {
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x164188BF)));
		paf::wstring emptyTitle;
		int32_t ret = SceCommonGuiDialog_EB559AFE(g_plugin, emptyTitle, msg,
							   &SceCommonGuiDialog_AF75CA6D,
							   (CommonGuiDialogOpenFunction)onEmptyDialogCallback, this);
		if (ret != 2)
			return;
	}

	if (m_mode == 0) {
		ShowDeleteConfirmDialog(category, ids, NULL);
		return;
	}

	uint32_t msgHash;
	if (m_category == 11 || m_category == 12) {
		msgHash = 0xFA5A0133;
	} else if (gamedataIsHostTransferMode()) {
		msgHash = 0x17DFD1DE;
	} else if (gamedataIsHostUsbMode()) {
		msgHash = 0xD9919767;
	} else {
		msgHash = 0x80873E08;
	}

	paf::wstring msg(g_plugin->GetString(paf::IDParam(msgHash)));
	paf::wstring emptyTitle;
	m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, msg,
					     &SceCommonGuiDialog_92752DE2,
					     onConfirmDialogButtonEx, this);
}

void gamedataLoadLocalItemInfo(const char *contentId, int32_t category,
			       GameDataItemInfo *outInfo, bool calcSize)
{
	paf::string iconPath;

	switch (category) {
	case 4:
	case 9:
	case 11:
	case 12: {
		AppInfoSClientG appInfo;
		if (appInfo.Initialize() == 0) {
			paf::common::SharedPtr<LsdbIcon> iconInfo(new LsdbIcon());
			paf::string tid(contentId);
			if (appInfo.FindTitleIcon(&tid, &iconInfo, false) == 0) {
				iconPath = iconInfo->iconPath;
			}
		}

		outInfo->title = gamedataGetLocalizedTitle(contentId);

		paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > infoMap(
			new paf::map<uint32_t, LsdbValue>());
		bool isRestricted = false;
		if (gamedataGetAppInfo(contentId, infoMap) == 0) {
			LsdbValue &dateVal = (*infoMap)[0x18B45AA7];
			const char *dateRaw =
				(dateVal.type == 1 && dateVal.text != NULL)
					? dateVal.text->c_str()
					: "";
			if (dateRaw != NULL) {
				paf::string dateIn(dateRaw);
				gamedataFormatSqliteDateTime(dateIn, &outInfo->dateStr);
			}
			LsdbValue &parentalVal = (*infoMap)[0x879D390D];
			int32_t level = (parentalVal.type == 0) ? (int32_t)parentalVal.integer : 0;
			isRestricted = gamedataIsParentalRestricted(level);
		}

		uint64_t appSize = 0;
		if (calcSize) {
			gamedataCalcAppSize(contentId, &appSize, 1, 1, NULL, NULL);
		}
		outInfo->size = appSize;

		if (isRestricted) {
			outInfo->icon = g_plugin->GetTexture(paf::IDParam((uint32_t)0x6F57E251));
		} else {
			paf::OpenUrl openUrl;
			openUrl.RegisterOpenFunc(paf::LocalFile::OpenUrl);
			int32_t openErr = 0;
			paf::common::SharedPtr<paf::File> file =
				openUrl.Open(iconPath.c_str(), 1, 0, &openErr);
			paf::graph::Surface::LoadOption opt;
			opt.decode_heap = g_plugin->m_private_heap;
			opt.data_load_heap = opt.decode_heap;
			opt.extra_flag = true;
			gamedataSetupIconLoadOption(0, &opt);
			outInfo->icon = paf::graph::Surface::Load(g_plugin->m_surface_pool, file,
								  &opt);
		}
		break;
	}
	case 5:
	case 7: {
		LocalSfoInfo *sfo = static_cast<LocalSfoInfo *>(
			sce_paf_malloc(sizeof(LocalSfoInfo)));
		if (sfo == NULL)
			return;
		sce_paf_memset(sfo, 0, sizeof(LocalSfoInfo));

		paf::string dirPath =
			paf::string("ux0:pspemu/PSP/GAME") + "/" + paf::string(contentId);
		gamedataReadLocalSfo(dirPath.c_str(), 1, sfo);
		outInfo->title = sfo->param.title;
		outInfo->dateStr = gamedataFormatDateTime(sfo->mtime);
		outInfo->size = ((uint64_t)sfo->appType) << 10;
		sce_paf_free(sfo);

		uint32_t iconSize = 0;
		void *iconBuf = sce_paf_malloc(0xB400);
		if (iconBuf == NULL)
			return;
		sce_paf_memset(iconBuf, 0, 0xB400);
		if (gamedataReadLocalIcon(dirPath.c_str(), 0xB400, iconBuf, &iconSize) != 0) {
			sce_paf_free(iconBuf);
			return;
		}

		paf::graph::Surface::LoadOption opt;
		opt.decode_heap = g_plugin->m_private_heap;
		opt.data_load_heap = opt.decode_heap;
		gamedataSetupIconLoadOption(1, &opt);
		outInfo->icon = paf::graph::Surface::Load(g_plugin->m_surface_pool, iconBuf,
							  (int64_t)iconSize, &opt);
		sce_paf_free(iconBuf);

		uint64_t totalSize = 0;
		if (calcSize) {
			paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > infoMap(
				new paf::map<uint32_t, LsdbValue>());
			if (gamedataGetAppInfo(contentId, infoMap) != 0) {
				gamedataCalcDirSize(dirPath.c_str(), &totalSize, NULL, NULL, 0,
						    1024);
			} else {
				gamedataCalcAppSize(contentId, &totalSize, 1, 1, NULL, NULL);
			}
		}
		outInfo->size = totalSize;
		break;
	}
	case 6: {
		LocalSfoInfo *sfo = static_cast<LocalSfoInfo *>(
			sce_paf_malloc(sizeof(LocalSfoInfo)));
		if (sfo == NULL)
			return;
		sce_paf_memset(sfo, 0, sizeof(LocalSfoInfo));

		paf::string dirPath =
			paf::string("ux0:pspemu/PSP/SAVEDATA") + "/" + paf::string(contentId);
		gamedataReadLocalSfo(dirPath.c_str(), 0, sfo);
		outInfo->title = sfo->param.title;
		outInfo->dateStr = gamedataFormatDateTime(sfo->mtime);

		uint64_t totalSize = 0;
		if (calcSize) {
			gamedataCalcDirSize(dirPath.c_str(), &totalSize, NULL, NULL, 0, 1024);
		}
		outInfo->size = totalSize;
		sce_paf_free(sfo);

		iconPath = dirPath + "/ICON0.PNG";
		paf::OpenUrl openUrl;
		openUrl.RegisterOpenFunc(paf::LocalFile::OpenUrl);
		int32_t openErr = 0;
		paf::common::SharedPtr<paf::File> file =
			openUrl.Open(iconPath.c_str(), 1, 0, &openErr);
		paf::graph::Surface::LoadOption opt;
		opt.decode_heap = g_plugin->m_private_heap;
		opt.data_load_heap = opt.decode_heap;
		gamedataSetupIconLoadOption(1, &opt);
		outInfo->icon = paf::graph::Surface::Load(g_plugin->m_surface_pool, file, &opt);
		break;
	}
	default:
		break;
	}
}

void gamedataLoadHostItemInfo(uint32_t objectHandle, const char *contentId,
			      uint32_t category, GameDataItemInfo *outInfo)
{
	if (category != 4 && category != 5 && category != 7 && category != 9) {
		paf::vector<paf::common::SharedPtr<HostImportItemEntry> > items =
			HostImportView::GetCurrentItems();
		for (paf::vector<paf::common::SharedPtr<HostImportItemEntry> >::iterator it =
			     items.begin();
		     it != items.end(); ++it) {
			if ((*it)->objectHandle == objectHandle) {
				if (category == 1) {
					gamedataSanitizeUtf8String((*it)->title, &outInfo->title);
				} else {
					outInfo->title = (*it)->title;
				}
				break;
			}
		}
	} else {
		paf::string sfoPath = paf::string(contentId) + "/sce_sys/param.sfo";
		int32_t storageType = 10;
		int32_t sfoMode = 3;
		switch (category) {
		case 5:
			storageType = 13;
			sfoMode = 1;
			break;
		case 7:
			storageType = 16;
			sfoMode = 1;
			break;
		case 9:
			storageType = 18;
			break;
		default:
			break;
		}

		MtpObjectInfo objInfo;
		if (gamedataMtpGetObjectInfo(storageType, sfoPath.c_str(),
					     (uint32_t)sfoPath.size() + 1, &objInfo) != 0)
			return;
		if (objInfo.size > 0x4000)
			return;

		uint32_t sfoSize = (uint32_t)objInfo.size;
		void *sfoBuf = sce_paf_malloc(sfoSize);
		if (sfoBuf == NULL)
			return;

		if (gamedataMtpReadObject(objInfo.handle, 0, sfoSize, sfoBuf) == 0) {
			LocalSfoInfo *sfo = static_cast<LocalSfoInfo *>(
				sce_paf_malloc(sizeof(LocalSfoInfo)));
			if (sfo != NULL) {
				sce_paf_memset(sfo, 0, sizeof(LocalSfoInfo));
				if (gamedataParseLocalSfoBuffer(contentId, sfoMode, sfoBuf,
								sfoSize, sfo) == 0) {
					outInfo->title = sfo->param.title;
				}
				sce_paf_free(sfo);
			}
		}
		sce_paf_free(sfoBuf);
	}

	uint32_t iconBufSize = 0x37000;
	void *iconBuf = sce_paf_malloc(0x37000);
	if (iconBuf == NULL)
		return;
	sce_paf_memset(iconBuf, 0, 0x37000);

	if (category < 2 || category == 6 || category == 8) {
		if (gamedataMtpGetThumb(objectHandle, iconBuf, &iconBufSize) != 0) {
			sce_paf_free(iconBuf);
			return;
		}
	} else {
		paf::string iconPath = paf::string(contentId) + "/sce_sys/icon0.png";
		int32_t storageType = 10;
		switch (category) {
		case 5:
			storageType = 13;
			break;
		case 7:
			storageType = 16;
			break;
		case 9:
			storageType = 18;
			break;
		default:
			break;
		}

		MtpObjectInfo objInfo;
		if (gamedataMtpGetObjectInfo(storageType, iconPath.c_str(),
					     (uint32_t)iconPath.size() + 1, &objInfo) != 0) {
			sce_paf_free(iconBuf);
			return;
		}
		if (objInfo.size > 0x37000) {
			sce_paf_free(iconBuf);
			return;
		}
		iconBufSize = (uint32_t)objInfo.size;
		if (gamedataMtpReadObject(objInfo.handle, 0, iconBufSize, iconBuf) != 0) {
			sce_paf_free(iconBuf);
			return;
		}
	}

	if (category == 8) {
		uint8_t header[32];
		uint8_t rgba[12288];
		gamedataDecodePs1Icon(header, rgba, iconBuf);
		paf::intrusive_ptr<paf::graph::Surface> surf(
			new paf::graph::Surface(g_plugin->m_surface_pool, 16, 16,
						ImageMode_ABGR8888, ImageOrder_Linear,
						1, 1, 0));
		outInfo->icon = surf;
		outInfo->icon->Copy(0, rgba, ImageOrder_Linear, 0, -1);
	} else {
		paf::graph::Surface::LoadOption opt;
		opt.decode_heap = g_plugin->m_private_heap;
		opt.data_load_heap = opt.decode_heap;
		if (category == 4 || category == 9)
			opt.extra_flag = true;
		int32_t iconType = 0;
		if (category <= 2) {
			iconType = 2;
		} else if (category == 5 || category == 6 || category == 7 || category == 3) {
			iconType = 1;
		}
		gamedataSetupIconLoadOption(iconType, &opt);
		outInfo->icon = paf::graph::Surface::Load(g_plugin->m_surface_pool, iconBuf,
							  (int64_t)iconBufSize, &opt);
	}
	sce_paf_free(iconBuf);
}

void HostExportActionBar::ShowBackupProgressDialog(uint32_t msgHash)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_plugin;
	param.text = g_plugin->GetString(paf::IDParam(msgHash));
	param.layout = SceCommonGuiDialog_95087497;
	param.handler = new CopyCancelDialogHandler(this);
	param.waitTransition = true;
	int32_t dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	m_dialogId = dialogId;
	if (dialogId >= 0) {
		paf::ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(dialogId, 18);
		static_cast<paf::ui::ProgressBar *>(barWidget)->SetLabelMode(
			paf::ui::ProgressBar::LABEL_MODE_MANUAL);
	}
}

void HostExportActionBar::ShowTransferProgressDialog(void *userData)
{
	switch (m_lastError) {
	case 3:
	case 6: {
		ShowBackupProgressDialog(0xB45C649E);
		int32_t isRestore = (m_lastError == 6) ? 1 : 0;
		s_backupSpeedEstimator.forceUpdate = true;
		BackupProgressUpdater *updater =
			new BackupProgressUpdater(m_currentJob.get(), g_plugin, isRestore);
		if (updater != NULL) {
			SceCommonGuiDialog_17091699(m_dialogId, updater, 1.0f);
		}
		break;
	}
	case 4: {
		showProgressDialogInternal(this, 0x59731C98, NULL);
		s_copySpeedEstimator.forceUpdate = true;
		SceCommonGuiDialog_B1BA8D9E(m_dialogId,
					    (CommonGuiDialogOpenFunction)onCopyProgressDialogOpen,
					    userData);
		SceCommonGuiDialog_17091699(
			m_dialogId,
			new CopyProgressUpdater(m_currentJob.get(), m_category, g_plugin, false),
			1.0f);
		break;
	}
	case 7: {
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
		paf::wstring emptyTitle;
		m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, msg,
						     &SceCommonGuiDialog_2A68B4A4, NULL, userData);
		break;
	}
	default:
		showWaitCancelDialog(this, 0x632B6733);
		break;
	}
}

int32_t gamedataCalcItemSize(const paf::string &contentId, int32_t category,
			     uint64_t *outSize, int32_t (*cancelCb)(void *), void *userData)
{
	uint64_t size = 0;
	int32_t ret = 0;

	switch (category) {
	case 4:
	case 10:
		ret = gamedataCalcAppSize(contentId.c_str(), &size, 1, 1, cancelCb, userData);
		break;
	case 5:
	case 7: {
		paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > infoMap(
			new paf::map<uint32_t, LsdbValue>());
		if (gamedataGetAppInfo(contentId.c_str(), infoMap) != 0) {
			paf::string dirPath =
				paf::string("ux0:pspemu/PSP/GAME") + "/" + contentId;
			ret = gamedataCalcDirSize(dirPath.c_str(), &size, cancelCb, userData, 0,
						  1024);
		} else {
			ret = gamedataCalcAppSize(contentId.c_str(), &size, 1, 1, cancelCb,
						 userData);
		}
		break;
	}
	case 6: {
		paf::string dirPath = paf::string("ux0:pspemu/PSP/SAVEDATA") + "/" + contentId;
		ret = gamedataCalcDirSize(dirPath.c_str(), &size, cancelCb, userData, 0, 1024);
		break;
	}
	case 8:
	case 9:
	default:
		break;
	}

	if (ret >= 0 && outSize != NULL) {
		*outSize = size;
	}
	return ret;
}

uint64_t gamedataCalcItemsTotalSize(const paf::vector<paf::string> &ids,
				    paf::vector<GameDataSizeEntry> *outEntries,
				    int32_t category, int32_t (*cancelCb)(void *), void *userData)
{
	uint64_t total = 0;
	for (size_t i = 0; i < ids.size(); ++i) {
		GameDataSizeEntry entry;
		if (cancelCb != NULL && cancelCb(userData) != 0)
			break;
		uint64_t itemSize = 0;
		gamedataCalcItemSize(ids[i], category, &itemSize, cancelCb, userData);
		entry.size = itemSize;
		total += itemSize;
		entry.contentId = ids[i];
		outEntries->push_back(entry);
	}
	return total;
}

int32_t gamedataCalcImportItemsTotalSize(paf::vector<HostImportSelectedItem> *items,
					 uint64_t *outTotalSize)
{
	int32_t lastErr = 0;
	uint64_t total = 0;

	for (paf::vector<HostImportSelectedItem>::iterator it = items->begin();
	     it != items->end(); ++it) {
		if (it->itemType == 4 || it->itemType == 5 || it->itemType == 7 ||
		    it->itemType == 9) {
			uint64_t itemSize = 0;
			int32_t err = gamedataMtpGetObjectSize(10, it->itemId, &itemSize);
			if (err < 0)
				lastErr = err;
			it->size = itemSize;
			total += itemSize;
		} else {
			total += it->size;
		}
	}

	if (outTotalSize != NULL)
		*outTotalSize = total;
	return lastErr;
}

struct VmcRawEntry {
	uint8_t header[0x303];
	uint8_t blockCount;
	char sjisTitle[0x40];
	uint8_t pad[0x3C];
	char saveName[0x20];
};
typedef char VmcRawEntrySize[sizeof(VmcRawEntry) == 0x3A0 ? 1 : -1];

int32_t gamedataLoadVmcItemInfo(void *vmcHandle, const char *saveName, GameDataItemInfo *outInfo)
{
	void *iconData = sce_paf_malloc(0x1E000);
	if (iconData == NULL)
		return (int32_t)0x80104802;

	int32_t err = gamedataVmcReadIcon(vmcHandle, saveName, iconData, 0x1E000);
	if (err != 0) {
		sce_paf_free(iconData);
		return err;
	}

	uint8_t header[28];
	uint8_t rgba[12288];
	gamedataDecodePs1Icon(header, rgba, iconData);

	paf::intrusive_ptr<paf::graph::Surface> surf(
		new paf::graph::Surface(g_plugin->m_surface_pool, 16, 16,
					ImageMode_ABGR8888, ImageOrder_Linear,
					1, 1, 0));
	outInfo->icon = surf;
	outInfo->icon->Copy(0, rgba, ImageOrder_Linear, 0, -1);
	sce_paf_free(iconData);

	uint32_t maxEntries = 0;
	uint32_t entryCount = 0;
	err = gamedataVmcGetEntryCount(vmcHandle, &maxEntries, &entryCount);
	if (err != 0)
		return err;

	VmcRawEntry *entries = static_cast<VmcRawEntry *>(sce_paf_malloc(0x3660));
	if (entries == NULL)
		return (int32_t)0x80104802;

	err = gamedataVmcGetEntries(vmcHandle, entries);
	if (err != 0) {
		sce_paf_free(entries);
		return err;
	}

	for (uint32_t i = 0; i < entryCount; ++i) {
		if (sce_paf_strncmp(entries[i].saveName, saveName, 0x20) == 0) {
			outInfo->size = ((uint64_t)entries[i].blockCount) << 13;
			SceCesUcsProfileSheet sheet;
			SceCesSJisUcsProfile *profile = sceCesUcsProfileInitSJis1997Cp932(&sheet);
			SceCesMbcsUcsContext ctx;
			sceCesMbcsUcsContextInit(&ctx, sceCesGetMbcsUcsProfile(profile));
			char utf8Title[128];
			uint32_t srcLen = 0;
			uint32_t dstLen = 0;
			sceCesMbcsStrToUtf8Str(&ctx,
					       reinterpret_cast<const uint8_t *>(
						       entries[i].sjisTitle),
					       64, &srcLen,
					       reinterpret_cast<uint8_t *>(utf8Title),
					       128, &dstLen);
			outInfo->title = paf::string(utf8Title);
			break;
		}
	}

	sce_paf_free(entries);
	return 0;
}

static void onCancelTransferConfirmButton(int32_t dialogId, int32_t button, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	bar->m_dialogId = -1;
	if (button == 5) {
		openCopyProgressDialog(bar, bar);
	} else if (button == 4) {
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
		paf::wstring emptyTitle;
		bar->m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, msg,
							  &SceCommonGuiDialog_2A68B4A4, NULL, bar);
		if (bar->m_jobQueue->NumItems() != 0)
			bar->m_jobQueue->CancelAllItems();
		gamedataCancelCurrentOp();
	}
}

void onCancelBackupConfirmButton(int32_t dialogId, int32_t button, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	bar->m_dialogId = -1;
	bar->m_isWaiting = false;
	if (button == 5) {
		bar->ShowTransferProgressDialog(bar);
	} else if (button == 4) {
		bar->m_isDone = true;
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
		paf::wstring emptyTitle;
		bar->m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, msg,
							  &SceCommonGuiDialog_2A68B4A4, NULL, bar);
		extern void gamedataHttpAbortDownload(void);
		gamedataHttpAbortDownload();
		if (bar->m_jobQueue->NumItems() != 0)
			bar->m_jobQueue->CancelAllItems();
		gamedataCancelCurrentOp();
	}
}

static void onPlusDeleteCompleteWrap(int32_t result, void *userData)
{
	onPlusDeleteComplete(result, userData);
}

static void onHostDeleteComplete(int32_t result, int32_t, int32_t, int32_t, int32_t,
				 void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
	bar->m_dialogId = -1;
	bar->m_currentJob.reset();
	unlockShell(bar);
	bar->m_isBusy = false;
	killProgressTimer();

	if (result == 1) {
		bar->NotifyEvent(6);
	} else if (result != 0) {
		paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0xEA92AAAF)));
		paf::wstring emptyTitle;
		bar->m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, msg,
							  &SceCommonGuiDialog_AF75CA6D,
							  onCopyCompleteButton, bar);
	} else {
		bar->NotifyEvent(2);
	}
}

static void onHostTransferRetryComplete(int32_t result, uint64_t requiredSize,
					paf::vector<TransferCopyItem> errorItems,
					void *userData);

static void onHostTransferDoneImpl(int32_t result, int32_t, uint64_t requiredSize,
				   paf::vector<TransferCopyItem> *overwriteItems,
				   void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	paf::common::SharedPtr<paf::job::JobItem> savedJob;

	if (result != 3) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
		unlockShell(bar);
		bar->m_isBusy = false;
		bar->m_lastError = 0;
		bar->m_currentJob.reset();
		killProgressTimer();
	} else {
		savedJob = bar->m_currentJob;
		bar->m_currentJob.reset();
	}

	gamedataResetTransferOp();

	if (result == 1) {
		bar->NotifyEvent(6);
	} else if (result == 2) {
		bar->m_isBusy = true;
		paf::common::SharedPtr<paf::job::JobItem> job(
			new HostTransferExecJob(onHostTransferExecComplete, bar->m_category,
						&bar->m_currentTitleId, overwriteItems, bar));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
	} else if (result == 3) {
		HostTransferRetryJob *retryJob = NULL;
		if (gamedataGetHostDirection() == 1) {
			if (bar->m_category == 9) {
				retryJob = new HostTransferRetryJob(
					onHostTransferRetryComplete, bar, &bar->m_backupItems,
					reinterpret_cast<const Ps1VmcTargetInfo *>(
						&bar->m_transferState[1]),
					&bar->m_currentTitleId, overwriteItems);
			} else {
				retryJob = new HostTransferRetryJob(
					onHostTransferRetryComplete, bar, bar->m_category,
					bar->m_hasError, &bar->m_copyIds, overwriteItems);
			}
		} else {
			retryJob = new HostTransferRetryJob(
				onHostTransferRetryComplete, bar, bar->m_category,
				bar->m_hasError, &bar->m_importItems, &bar->m_currentTitleId,
				overwriteItems);
		}
		if (retryJob != NULL) {
			if (savedJob.get() != NULL) {
				OperateContentsJobBase *prevJob =
					static_cast<OperateContentsJobBase *>(savedJob.get());
				HostTransferProgressSnapshot snap;
				prevJob->GetProgressSnapshot(&snap);
				retryJob->SetProgressSnapshot(snap);
				retryJob->m_transferCount0 = static_cast<uint32_t>(prevJob->m_totalCount);
				retryJob->m_transferCount1 = static_cast<uint32_t>(prevJob->m_currentCount);
				retryJob->m_progressBytes0 = prevJob->m_totalBytes;
				retryJob->m_progressBytes1 = prevJob->m_completedBytes;
			}
			paf::common::SharedPtr<paf::job::JobItem> job(retryJob);
			bar->m_jobQueue->Enqueue(job);
			bar->m_currentJob = job;
		} else {
			bar->ShowErrorDialog((int32_t)0x80104802, requiredSize, bar);
		}
	} else if (result != 0) {
		bar->ShowErrorDialog(result, requiredSize, bar);
	} else {
		bar->NotifyEvent(4);
	}
}

static void onProgressBarInit(int32_t, paf::ui::Handler *handler, paf::ui::Event *,
			      void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (bar == NULL || handler == NULL)
		return;
	if (!static_cast<paf::ui::Widget *>(handler)->IsInherit(paf::ui::ProgressBar::TypeName()))
		return;
	if (bar->m_currentJob.get() == NULL)
		return;

	uint64_t totalCount = 0;
	uint64_t curCount = 0;
	static_cast<OperateContentsJobBase *>(bar->m_currentJob.get())->GetProgress(
		&totalCount, &curCount, NULL, NULL, NULL, NULL, NULL, NULL);

	paf::ui::ProgressBar *progBar = static_cast<paf::ui::ProgressBar *>(handler);
	progBar->SetLabelMode(paf::ui::ProgressBar::LABEL_MODE_MANUAL);
	if (totalCount > 1) {
		paf::ui::Widget *label = progBar->GetLabelWidget();
		wchar_t buf[32];
		sce_paf_swprintf(buf, 32, L"%llu/%llu", curCount, totalCount);
		label->SetString(paf::wstring(buf));
	}

	paf::ui::Widget *titleWidget = SceCommonGuiDialog_8947FC23(bar->m_dialogId, 2);
	if (titleWidget != NULL) {
		paf::wstring itemName;
		gamedataGetCurrentItemName(&itemName);
		titleWidget->SetString(itemName);
	}
}

static void onHostBackupCopyDone(int32_t result, int32_t, uint64_t requiredSize,
				 paf::vector<uint32_t> *copiedIds,
				 paf::vector<TransferCopyItem> *overwriteList,
				 void *userData);

static void onHostTransferDone(int32_t result, int32_t detailCode, uint64_t requiredSize,
			       paf::vector<TransferCopyItem> *overwriteItems,
			       void *userData);

static void onHostPostInstallDone(int32_t result, int32_t detailCode, uint64_t requiredSize,
				  uint64_t totalSize, paf::vector<PatchCheckEntry> *restoreList,
				  paf::vector<HostTransferResultItem> *resultList,
				  void *userData);

static void onHostRestoreDone(int32_t result, int32_t detailCode, uint64_t requiredSize,
			      paf::vector<PatchCheckEntry> *finalizeList,
			      paf::vector<HostTransferResultItem> *resultList,
			      void *userData);

static void onHostFinalizeDone(int32_t result, int32_t detailCode, uint64_t requiredSize,
			       paf::vector<HostTransferResultItem> *resultList,
			       void *userData);

static void onHostPrecheckDone(int32_t result, int32_t, uint64_t requiredSize,
			       uint64_t totalSize, paf::vector<HostBackupItem> *backupList,
			       paf::vector<TransferCopyItem> *overwriteList, void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (result != 0 || !bar->m_isWaiting) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}
	bar->m_currentJob.reset();
	bar->m_isBusy = false;

	if (result != 0)
		killProgressTimer();

	if (result == 1) {
		bar->NotifyEvent(6);
		return;
	}

	if (result == 2) {
		bar->m_isBusy = true;
		paf::common::SharedPtr<paf::job::JobItem> job(
			new HostTransferExecJob(onHostTransferExecComplete, bar->m_category,
						&bar->m_currentTitleId, overwriteList, bar));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
		return;
	}

	if (result != 0) {
		if (result == (int32_t)0x8010481D) {
			HostAuthConfirmCtrl *ctrl =
				static_cast<HostAuthConfirmCtrl *>(bar->m_confirmCtrl);
			if (ctrl == NULL) {
				ctrl = new HostAuthConfirmCtrl();
				bar->m_confirmCtrl = ctrl;
			}
			if (ctrl != NULL) {
				int32_t openErr = ctrl->Open(
					0, 1, HostExportActionBar::OnConfirmCtrlDone, bar);
				if (openErr >= 0)
					return;
				result = openErr;
			} else {
				result = (int32_t)0x80104802;
			}
		}
		bar->ShowErrorDialog(result, requiredSize, bar);
		return;
	}

	s_backupSpeedEstimator.startTick = 0;
	s_backupSpeedEstimator.job = NULL;
	s_backupSpeedEstimator.reserved = 0;
	s_backupSpeedEstimator.isFirstUpdate = true;
	s_backupSpeedEstimator.forceUpdate = false;
	s_backupSpeedEstimator.prevBytes = 0;
	s_backupSpeedEstimator.avgSpeed = 0.0f;
	s_backupSpeedEstimator.samples.clear();

	s_copySpeedEstimator.startTick = 0;
	s_copySpeedEstimator.job = NULL;
	s_copySpeedEstimator.reserved = 0;
	s_copySpeedEstimator.isFirstUpdate = true;
	s_copySpeedEstimator.forceUpdate = false;
	s_copySpeedEstimator.prevBytes = 0;
	s_copySpeedEstimator.avgSpeed = 0.0f;
	s_copySpeedEstimator.samples.clear();

	if (!backupList->empty()) {
		if (!bar->m_isWaiting)
			bar->ShowBackupProgressDialog(0xB45C649E);
		bar->m_lastError = 3;
		bar->m_isBusy = true;
		paf::common::SharedPtr<paf::job::JobItem> job(
			new UpdatePatchJob(
				reinterpret_cast<UpdatePatchJob::DoneCallback>(onHostBackupCopyDone),
				reinterpret_cast<const paf::vector<PatchCheckEntry> *>(backupList),
				totalSize, bar));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
		if (!bar->m_isWaiting) {
			BackupProgressUpdater *updater =
				new BackupProgressUpdater(bar->m_currentJob.get(), g_plugin, 0);
			if (updater != NULL)
				SceCommonGuiDialog_17091699(bar->m_dialogId, updater, 1.0f);
		}
	} else {
		if (!bar->m_isWaiting)
			showProgressDialogInternal(bar, 0x59731C98, NULL);
		bar->m_lastError = 4;
		bar->m_isBusy = true;
		paf::common::SharedPtr<paf::job::JobItem> job(
			new OperateHostContentsJob(onHostTransferDone, &bar->m_mode,
						   &bar->m_importItems, &bar->m_category,
						   &bar->m_hasError, &bar->m_currentTitleId, bar));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
		if (!bar->m_isWaiting) {
			SceCommonGuiDialog_B1BA8D9E(
				bar->m_dialogId,
				(CommonGuiDialogOpenFunction)onCopyProgressDialogOpen, bar);
			SceCommonGuiDialog_17091699(
				bar->m_dialogId,
				new CopyProgressUpdater(bar->m_currentJob.get(), bar->m_category,
							g_plugin, false),
				1.0f);
		}
	}
}

static void onHostBackupCopyDone(int32_t result, int32_t, uint64_t requiredSize,
				 paf::vector<uint32_t> *copiedIds,
				 paf::vector<TransferCopyItem> *overwriteList,
				 void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (result != 0 || !bar->m_isWaiting) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}
	bar->m_currentJob.reset();
	bar->m_isBusy = false;

	if (result != 0)
		killProgressTimer();

	if (result == 1) {
		bar->NotifyEvent(6);
		return;
	}

	if (result == 2) {
		bar->m_isBusy = true;
		paf::common::SharedPtr<paf::job::JobItem> job(
			new HostTransferExecJob(onHostTransferExecComplete, bar->m_category,
						&bar->m_currentTitleId, overwriteList, bar));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
		return;
	}

	if (result != 0) {
		bar->ShowErrorDialog(result, requiredSize, bar);
		return;
	}

	if (!bar->m_isWaiting) {
		showProgressDialogInternal(bar, 0x59731C98, NULL);
	}
	bar->m_lastError = 4;
	bar->m_isBusy = true;

	s_copySpeedEstimator.isFirstUpdate = true;
	s_copySpeedEstimator.startTick = 0;
	s_copySpeedEstimator.job = NULL;
	s_copySpeedEstimator.reserved = 0;
	s_copySpeedEstimator.forceUpdate = false;
	s_copySpeedEstimator.prevBytes = 0;
	s_copySpeedEstimator.avgSpeed = 0.0f;
	s_copySpeedEstimator.samples.clear();

	OperateHostContentsJob *rawJob = new OperateHostContentsJob(
		onHostTransferDone, &bar->m_mode, &bar->m_importItems, &bar->m_category,
		&bar->m_hasError, &bar->m_currentTitleId, bar);
	if (rawJob != NULL) {
		(void)copiedIds;
	}
	paf::common::SharedPtr<paf::job::JobItem> job(rawJob);
	bar->m_jobQueue->Enqueue(job);
	bar->m_currentJob = job;

	if (!bar->m_isWaiting) {
		SceCommonGuiDialog_B1BA8D9E(
			bar->m_dialogId,
			(CommonGuiDialogOpenFunction)onCopyProgressDialogOpen, bar);
		SceCommonGuiDialog_17091699(
			bar->m_dialogId,
			new CopyProgressUpdater(bar->m_currentJob.get(), bar->m_category,
						g_plugin, false),
			1.0f);
	}
}

static void onHostTransferDone(int32_t result, int32_t detailCode, uint64_t requiredSize,
			       paf::vector<TransferCopyItem> *overwriteItems,
			       void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	paf::vector<HostTransferRetryItem> retryItems;

	if (bar->m_currentJob.get() != NULL) {
		OperateHostContentsJob *curJob =
			static_cast<OperateHostContentsJob *>(bar->m_currentJob.get());
		retryItems = curJob->m_retryItems;
	}

	if (retryItems.empty()) {
		paf::vector<TransferCopyItem> copy(*overwriteItems);
		onHostTransferDoneImpl(result, detailCode, requiredSize, &copy, userData);
		return;
	}

	if (result != 0 || !bar->m_isWaiting) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}
	bar->m_currentJob.reset();
	gamedataResetTransferOp();

	if (result == 1) {
		killProgressTimer();
		bar->m_isBusy = false;
		bar->NotifyEvent(6);
		return;
	}

	paf::vector<HostTransferResultItem> results;
	if (result < 0) {
		HostTransferResultItem errItem;
		errItem.errorCode = result;
		errItem.flags = 0;
		errItem.requiredSize = requiredSize;
		results.push_back(errItem);
	}
	for (uint32_t i = 0; i < overwriteItems->size(); ++i) {
		HostTransferResultItem item;
		item.itemType = (*overwriteItems)[i].itemType;
		item.contentId = (*overwriteItems)[i].contentId;
		item.errorCode = (int32_t)(*overwriteItems)[i].flags;
		item.flags = 1;
		item.requiredSize = 0;
		results.push_back(item);
	}

	HostPostInstallJob *postJob =
		new HostPostInstallJob(onHostPostInstallDone, &results, retryItems, bar);
	if (postJob != NULL) {
		if (!bar->m_isWaiting)
			showWaitCancelDialog(bar, 0x632B6733);
		bar->m_lastError = 5;
		paf::common::SharedPtr<paf::job::JobItem> job(postJob);
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
	} else {
		killProgressTimer();
		bar->ShowErrorDialog((int32_t)0x80104802, requiredSize, bar);
	}
}

static void onHostPostInstallDone(int32_t result, int32_t, uint64_t requiredSize,
				  uint64_t totalSize, paf::vector<PatchCheckEntry> *restoreList,
				  paf::vector<HostTransferResultItem> *resultList,
				  void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	if (result != 0 || !bar->m_isWaiting) {
		SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
		bar->m_dialogId = -1;
	}
	bar->m_currentJob.reset();

	if (result != 0)
		killProgressTimer();

	if (result == 1) {
		bar->m_isBusy = false;
		bar->NotifyEvent(6);
		return;
	}

	if (result == 2) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new HostTransferExecJob2(onHostTransferExecComplete, bar->m_category,
						 &bar->m_currentTitleId, resultList, bar));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
		return;
	}

	if (result != 0) {
		bar->ShowErrorDialog(result, requiredSize, bar);
		return;
	}

	if (!restoreList->empty()) {
		HostRestoreJob *restoreJob =
			new HostRestoreJob(onHostRestoreDone, resultList, restoreList,
					   totalSize, bar);
		if (restoreJob != NULL) {
			if (!bar->m_isWaiting)
				bar->ShowBackupProgressDialog(0xB45C649E);
			bar->m_lastError = 6;
			paf::common::SharedPtr<paf::job::JobItem> job(restoreJob);
			bar->m_jobQueue->Enqueue(job);
			bar->m_currentJob = job;
			if (!bar->m_isWaiting) {
				BackupProgressUpdater *updater = new BackupProgressUpdater(
					bar->m_currentJob.get(), g_plugin, 1);
				if (updater != NULL)
					SceCommonGuiDialog_17091699(bar->m_dialogId, updater,
								    1.0f);
			}
		} else {
			bar->ShowErrorDialog((int32_t)0x80104802, requiredSize, bar);
		}
	} else {
		killProgressTimer();
		bar->m_isBusy = false;
		bar->NotifyEvent(4);
	}
}

static void onHostRestoreDone(int32_t result, int32_t, uint64_t requiredSize,
			      paf::vector<PatchCheckEntry> *finalizeList,
			      paf::vector<HostTransferResultItem> *resultList,
			      void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
	bar->m_dialogId = -1;
	bar->m_isWaiting = false;
	bar->m_currentJob.reset();

	if (result == 2) {
		killProgressTimer();
		paf::common::SharedPtr<paf::job::JobItem> job(
			new HostTransferExecJob2(onHostTransferExecComplete, bar->m_category,
						 &bar->m_currentTitleId, resultList, bar));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
		return;
	}

	if (!finalizeList->empty()) {
		HostFinalizeJob *finJob =
			new HostFinalizeJob(onHostFinalizeDone, resultList, finalizeList, bar);
		if (finJob != NULL) {
			paf::wstring msg(g_plugin->GetString(paf::IDParam((uint32_t)0x632B6733)));
			paf::wstring emptyTitle;
			bar->m_dialogId = SceCommonGuiDialog_6CE14F66(
				g_plugin, emptyTitle, msg, &SceCommonGuiDialog_2A68B4A4, NULL, bar);
			bar->m_lastError = 7;
			bar->m_isBusy = true;
			paf::common::SharedPtr<paf::job::JobItem> job(finJob);
			bar->m_jobQueue->Enqueue(job);
			bar->m_currentJob = job;
		} else {
			killProgressTimer();
			bar->ShowErrorDialog((int32_t)0x80104802, requiredSize, bar);
		}
	} else {
		killProgressTimer();
		bar->m_isBusy = false;
		bar->NotifyEvent(4);
	}
}

static void onHostFinalizeDone(int32_t result, int32_t, uint64_t requiredSize,
			       paf::vector<HostTransferResultItem> *resultList,
			       void *userData)
{
	HostExportActionBar *bar = static_cast<HostExportActionBar *>(userData);
	SceCommonGuiDialog_BC311DC0(bar->m_dialogId);
	bar->m_dialogId = -1;
	bar->m_isWaiting = false;
	bar->m_currentJob.reset();
	unlockShell(bar);
	bar->m_lastError = 0;
	killProgressTimer();
	gamedataResetTransferOp();

	if (result == 1) {
		bar->m_isBusy = false;
		bar->NotifyEvent(6);
	} else if (result == 2) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new HostTransferExecJob2(onHostTransferExecComplete, bar->m_category,
						 &bar->m_currentTitleId, resultList, bar));
		bar->m_jobQueue->Enqueue(job);
		bar->m_currentJob = job;
	} else if (result != 0) {
		bar->ShowErrorDialog(result, requiredSize, bar);
	} else {
		bar->m_isBusy = false;
		bar->NotifyEvent(4);
	}
}

static void onHostTransferRetryComplete(int32_t result, uint64_t requiredSize,
					paf::vector<TransferCopyItem> errorItems,
					void *userData)
{
	(void)errorItems;
	onDeleteComplete(result, 0, requiredSize, userData);
}
