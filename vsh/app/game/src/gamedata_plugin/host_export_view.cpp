#include "host_export_view.h"

#include <string.h>
#include <std/algorithm>
#include <common/string_util.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_list_view.h>
#include <widget/w_scroll_view_base.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
int32_t sceNetCtlInetGetInfo(int32_t code, void *info);
}

/* External plugin helpers (gamedata_util.cpp / gamedata_host.cpp / gamedata_furl.cpp) */
void gamedataSetHostPageHeader(const paf::wstring &title);
void gamedataShowBackButton(int32_t mode, bool show);
void gamedataSetFocusBackButton(void);
void gamedataShowBusyPage(bool show);
void gamedataHideHostStatusBar(paf::ui::Widget *widget);
void gamedataEnqueueShowFreeSpaceJob(void);
void gamedataPlayCommonSE(int32_t seId);
bool gamedataIsHostTransferMode(void);
bool gamedataIsHostUsbMode(void);
paf::string gamedataFurlMakeListId(GameDataFurlManager *mgr);
void gamedataPlusResetSession(void);
int32_t gamedataAppInfoCheckUpdate(AppInfoSClientG *client, bool flag);

/* Async jobs enqueued by HostExportView */
#include "gamedata_jobs.h"

/* Globals owned by host_export_view.cpp */
HostExportView *g_hostExportView = NULL;

namespace paf {
template<>
__attribute__((noinline))
intrusive_ptr<ui::filelist::CellSource>::intrusive_ptr(
	const intrusive_ptr<ui::filelist::CellSource> &src)
	: m_ptr(src.m_ptr)
{
	if (m_ptr != NULL)
		m_ptr->AddRef();
}

template<>
inline __attribute__((always_inline))
intrusive_ptr<AppDataCellSource>::~intrusive_ptr()
{
	if (m_ptr != NULL)
		m_ptr->Release();
}

template<>
inline __attribute__((always_inline))
intrusive_ptr<ui::filelist::CellSource>::~intrusive_ptr()
{
	if (m_ptr != NULL)
		m_ptr->Release();
}

namespace common {
template<>
inline __attribute__((always_inline))
SharedPtr<AppDataVisualizerFactory>::~SharedPtr()
{
	if (m_ptr != NULL && m_ref_counter->dec_counter() == 1) {
		m_ref_counter->m_deleter(m_ptr);
		if (m_ref_counter->dec_weak_counter() == 1)
			delete m_ref_counter;
	}
}
} /* namespace common */
} /* namespace paf */

namespace {

static const uint32_t kHashTitlePlusUpload    = 0x69AA1E47u;
static const uint32_t kHashTitleAddcont       = 0x727A2558u;
static const uint32_t kHashTitlePspGame       = 0x104C1034u;
static const uint32_t kHashTitlePspSave       = 0xDD8CE5E8u;
static const uint32_t kHashTitlePs1Game       = 0x91F7CB28u;
static const uint32_t kHashTitlePspSave2      = 0x194EE2E4u;
static const uint32_t kHashTitleAddcont2      = 0xA1BABE73u;
static const uint32_t kHashTitlePlusAuto      = 0x54340D36u;
static const uint32_t kHashListParent         = 0xB590A21Fu;
static const uint32_t kHashWaitMsg            = 0x632B6733u;
static const uint32_t kHashInfoButton         = 0x274A95B7u;
static const uint32_t kHashTitleHostTransfer  = 0x0AD0C22Fu;
static const uint32_t kHashTitleHostUsb       = 0x7D7F3541u;
static const uint32_t kHashTitleHostWifi      = 0x4BD8435Au;
static const uint32_t kHashEmptyTextWidget    = 0x4C2F26ADu;
static const uint32_t kHashEmptyTextTemplate  = 0x420670B2u;
static const uint32_t kHashEmptyMsgDefault    = 0x86A8C1ABu;
static const uint32_t kHashEmptyMsgSave       = 0x6C015092u;
static const uint32_t kHashPlusQueryErrMsg    = 0xEA92AAAFu;
static const uint32_t kHashPlusInitErrMsg     = 0x9545EFCDu;
static const uint32_t kHashActionBarPage      = 0xEF5A9EA5u;

static const int32_t kErrCanceled             = (int32_t)0x80104806;
static const int32_t kErrDetailAllocFail      = (int32_t)0x80104802;
static const int32_t kErrDetailItemMissing    = (int32_t)0x80104801;
static const int32_t kErrPlusNoSub            = (int32_t)0x8055085F;
static const int32_t kErrPlusSignIn           = (int32_t)0x80550707;

static inline AppDataCellSource *GetAppDataCellSource(paf::ui::FileList *fileList)
{
	AppDataCellSource *src = NULL;
	if (fileList->GetCellSource(0).get() != NULL) {
		if (fileList->GetCellSource(0)->IsInherit(AppDataCellSource::TypeName())) {
			src = static_cast<AppDataCellSource *>(fileList->GetCellSource(0).get());
		}
	}
	return src;
}

ContentDetailInfo::ContentDetailInfo()
	: dateStr(""),
	  sizeStr(""),
	  size(0),
	  isProtected(false),
	  isAddcont(false),
	  hasSaveData(false),
	  appType(0),
	  detailTextPrimary(L""),
	  detailTextSecondary(L""),
	  detailTextTertiary(L""),
	  detailTextQuaternary(L""),
	  dirPath(""),
	  subDirPath("")
{
	sce_paf_memset(title, 0, sizeof(title));
	sce_paf_memset(subtitle, 0, sizeof(subtitle));
	sce_paf_memset(description, 0, sizeof(description));
}

static inline paf::ui::filelist::SegmentListAccessor::OptionParam MakeSegmentOption()
{
	return paf::ui::filelist::SegmentListAccessor::OptionParam(
		static_cast<paf::ui::ListView::LayoutType>(0), NULL, false, true);
}

static inline void ShowEmptyTextWidget(paf::ui::Widget *widget)
{
	if (!widget->m_transition_complete) {
		widget->m_transition = 0xFF;
		widget->m_transition_complete = true;
		widget->DoTransition_core(0.0f, true);
	}
	ScePafWidget_FF5BC957(widget, NULL, 2, 0.0f, NULL);
}

static inline void HideEmptyTextWidget(paf::ui::Widget *widget)
{
	widget->m_transition_complete = false;
	widget->m_transition = 0xFF;
	widget->DoTransitionReverse_core(0.0f, true);
	ScePafWidget_4588699E(widget, NULL, 2, 0.0f, NULL);
}

class HostExportErrorDialogHandler : public CommonGuiDialogHandler {
public:
	HostExportErrorDialogHandler(HostExportView *view, bool isInitial)
		: m_view(view), m_isInitial(isInitial)
	{
	}

	virtual ~HostExportErrorDialogHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		if (m_view == NULL) {
			return;
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
		m_view->m_dialogId = -1;
		if (m_view->m_category == 3) {
			gamedataClosePluginPages();
		} else if (m_isInitial) {
			m_view->SetupList(m_view->m_category);
		} else if (!m_view->m_isOperating) {
			if (m_view->m_actionBar != NULL) {
				m_view->m_actionBar->m_category = m_view->m_category;
				m_view->ReloadList(false);
				m_view->m_actionBar->SetCopyButtonEnabled(false);
			} else {
				m_view->ReloadList(false);
			}
		}
	}

	HostExportView *m_view;
	bool m_isInitial;
};

} /* anonymous namespace */

void HostExportView::DeselectAll()
{
	if (m_fileList->GetCellNum(0) == 0) {
		return;
	}

	m_selectedIds.clear();

	for (uint32_t i = 0; i < m_fileList->GetCellNum(0); ++i) {
		paf::ui::ListItem *item = m_fileList->GetListItem(0, i);
		if (item == NULL) {
			continue;
		}
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		AppDataItemVisualizer *appVis = NULL;
		if (vis.get() != NULL && vis->IsInherit(AppDataItemVisualizer::TypeName())) {
			appVis = static_cast<AppDataItemVisualizer *>(vis.get());
		}
		paf::IDParam emptyId("");
		filelist::CheckBoxStateParam cbParam(emptyId);
		appVis->SetCheckBoxState(0, cbParam);
	}

	if (m_actionBar != NULL) {
		m_actionBar->SetCopyButtonEnabled(false);
		m_actionBar->SetSelectAllMode(true);
		m_actionBar->m_totalSelectedSize = 0;
	}
}

void HostExportView::ReloadList(bool addGenListener)
{
	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	if (m_fileList == NULL) {
		return;
	}

	if (addGenListener) {
		paf::ui::EventListener *listener =
			new paf::ui::EventCBListener(OnListGenerated, this);
		m_fileList->AddEventListener(0x00100008, listener, false);
	}

	DeselectAll();
	gamedataEnqueueShowFreeSpaceJob();

	AppDataCellSource *src = GetAppDataCellSource(m_fileList);
	if (src != NULL) {
		src->Query(false);
	}
	if (m_detailDialog != NULL) {
		gamedataFurlPop(g_furlMgr);
	}
	if (m_subCtrl != NULL) {
		m_subCtrl->Close();
	}
}

void HostExportView::SetupList(int32_t category)
{
	GameDataFurlManager *furlMgr = g_furlMgr;
	m_selectedIds.clear();
	m_category = category;
	m_appInfoClient.Initialize();

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource(), true);

	switch (category) {
	case 3: {
		m_detailMode = 4;
		paf::wstring title(furlMgr->plugin->GetString(paf::IDParam(kHashTitlePlusUpload)));
		gamedataSetHostPageHeader(title);

		AppDataVisualizerParam visParam(furlMgr->plugin, 12,
						OnVisualizerCreated, this,
						OnVisualizerLoaded, this);
		paf::common::SharedPtr<AppDataItemVisualizerFactory> factory(
			new AppDataItemVisualizerFactory(visParam));
		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, 12, paf::string(""),
					      paf::string((const char *)NULL), true),
			true);
		paf::ui::filelist::SegmentListAccessor::OptionParam optParam = MakeSegmentOption();
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSource(cellSource.get());
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSourceCopy(baseSource);
		segSource->InsertSegment(0, baseSourceCopy, optParam);
		m_cellSource = cellSource.get();
		m_cellSource->SetQueryCallback(OnQueryCompletePlus, this);
		factory->SetCheckBoxEnabled(true);
		factory->m_itemMap = &m_cellSource->m_itemMap;
		m_cellSource->Query(false);
		break;
	}
	case 4: {
		m_detailMode = 2;
		paf::wstring title(furlMgr->plugin->GetString(paf::IDParam(kHashTitleAddcont)));
		gamedataSetHostPageHeader(title);

		AppDataVisualizerParam visParam(furlMgr->plugin, 5,
						OnVisualizerCreated, this, NULL, NULL);
		paf::common::SharedPtr<AppDataItemVisualizerFactory> factory(
			new AppDataItemVisualizerFactory(visParam));
		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, 5, paf::string("ux0:addcont"),
					      paf::string(), true),
			true);
		paf::ui::filelist::SegmentListAccessor::OptionParam optParam = MakeSegmentOption();
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSource(cellSource.get());
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSourceCopy(baseSource);
		segSource->InsertSegment(0, baseSourceCopy, optParam);
		m_cellSource = cellSource.get();
		m_cellSource->SetQueryCallback(OnQueryComplete, this);
		factory->SetCheckBoxEnabled(true);
		if (g_mode == GAMEDATA_MODE_BACKUP_RESTORE) {
			factory->m_excludedList = &m_cellSource->m_excludedEntries;
		}
		m_cellSource->Query(false);
		break;
	}
	case 5: {
		m_detailMode = 1;
		paf::wstring title(furlMgr->plugin->GetString(paf::IDParam(kHashTitlePspGame)));
		gamedataSetHostPageHeader(title);

		AppDataVisualizerParam visParam(furlMgr->plugin, 6,
						OnVisualizerCreated, this, NULL, NULL);
		paf::common::SharedPtr<AppDataItemVisualizerFactory> factory(
			new AppDataItemVisualizerFactory(visParam));
		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, 7, paf::string("ux0:pspemu/PSP/GAME"),
					      paf::string(), true),
			true);
		paf::ui::filelist::SegmentListAccessor::OptionParam optParam = MakeSegmentOption();
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSource(cellSource.get());
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSourceCopy(baseSource);
		segSource->InsertSegment(0, baseSourceCopy, optParam);
		m_cellSource = cellSource.get();
		m_cellSource->SetQueryCallback(OnQueryComplete, this);
		factory->SetCheckBoxEnabled(true);
		break;
	}
	case 6: {
		m_detailMode = 0;
		paf::wstring title(furlMgr->plugin->GetString(paf::IDParam(kHashTitlePspSave)));
		gamedataSetHostPageHeader(title);

		AppDataVisualizerParam visParam(furlMgr->plugin, 1,
						OnVisualizerCreated, this, NULL, NULL);
		paf::common::SharedPtr<AppDataItemVisualizerFactory> factory(
			new AppDataItemVisualizerFactory(visParam));
		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, 1, paf::string("ux0:pspemu/PSP/SAVEDATA"),
					      paf::string(), true),
			true);
		paf::ui::filelist::SegmentListAccessor::OptionParam optParam = MakeSegmentOption();
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSource(cellSource.get());
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSourceCopy(baseSource);
		segSource->InsertSegment(0, baseSourceCopy, optParam);
		m_cellSource = cellSource.get();
		m_cellSource->SetQueryCallback(OnQueryComplete, this);
		factory->SetCheckBoxEnabled(true);
		break;
	}
	case 7: {
		m_detailMode = 1;
		paf::wstring title(furlMgr->plugin->GetString(paf::IDParam(kHashTitlePs1Game)));
		gamedataSetHostPageHeader(title);

		AppDataVisualizerParam visParam(furlMgr->plugin, 8,
						OnVisualizerCreated, this, NULL, NULL);
		paf::common::SharedPtr<AppDataItemVisualizerFactory> factory(
			new AppDataItemVisualizerFactory(visParam));
		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, 8, paf::string("ux0:pspemu/PSP/GAME"),
					      paf::string(), true),
			true);
		paf::ui::filelist::SegmentListAccessor::OptionParam optParam = MakeSegmentOption();
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSource(cellSource.get());
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSourceCopy(baseSource);
		segSource->InsertSegment(0, baseSourceCopy, optParam);
		m_cellSource = cellSource.get();
		m_cellSource->SetQueryCallback(OnQueryComplete, this);
		factory->SetCheckBoxEnabled(true);
		break;
	}
	case 9: {
		m_category = 6;
		m_detailMode = 0;
		paf::wstring title(furlMgr->plugin->GetString(paf::IDParam(kHashTitlePspSave2)));
		gamedataSetHostPageHeader(title);

		AppDataVisualizerParam visParam(furlMgr->plugin, 2,
						OnVisualizerCreated, this, NULL, NULL);
		paf::common::SharedPtr<AppDataItemVisualizerFactory> factory(
			new AppDataItemVisualizerFactory(visParam));
		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, 2, paf::string("ux0:pspemu/PSP/SAVEDATA"),
					      paf::string(), true),
			true);
		paf::ui::filelist::SegmentListAccessor::OptionParam optParam = MakeSegmentOption();
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSource(cellSource.get());
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSourceCopy(baseSource);
		segSource->InsertSegment(0, baseSourceCopy, optParam);
		m_cellSource = cellSource.get();
		m_cellSource->SetQueryCallback(OnQueryComplete, this);
		factory->SetCheckBoxEnabled(true);
		break;
	}
	case 10: {
		m_detailMode = 2;
		paf::wstring title(furlMgr->plugin->GetString(paf::IDParam(kHashTitleAddcont2)));
		gamedataSetHostPageHeader(title);

		AppDataVisualizerParam visParam(furlMgr->plugin, 9,
						OnVisualizerCreated, this, NULL, NULL);
		paf::common::SharedPtr<AppDataItemVisualizerFactory> factory(
			new AppDataItemVisualizerFactory(visParam));
		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, 9, paf::string("ux0:addcont"),
					      paf::string(), true),
			true);
		paf::ui::filelist::SegmentListAccessor::OptionParam optParam = MakeSegmentOption();
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSource(cellSource.get());
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSourceCopy(baseSource);
		segSource->InsertSegment(0, baseSourceCopy, optParam);
		m_cellSource = cellSource.get();
		m_cellSource->SetQueryCallback(OnQueryComplete, this);
		factory->SetCheckBoxEnabled(true);
		break;
	}
	case 11: {
		m_detailMode = 3;
		paf::wstring title(furlMgr->plugin->GetString(paf::IDParam(kHashTitlePlusUpload)));
		gamedataSetHostPageHeader(title);

		AppDataVisualizerParam visParam(furlMgr->plugin, 11,
						OnVisualizerCreated, this,
						OnVisualizerLoaded, this);
		paf::common::SharedPtr<AppDataItemVisualizerFactory> factory(
			new AppDataItemVisualizerFactory(visParam));
		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, 11, paf::string(""),
					      paf::string((const char *)NULL), true),
			true);
		paf::ui::filelist::SegmentListAccessor::OptionParam optParam = MakeSegmentOption();
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSource(cellSource.get());
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSourceCopy(baseSource);
		segSource->InsertSegment(0, baseSourceCopy, optParam);
		m_cellSource = cellSource.get();
		m_cellSource->SetQueryCallback(OnQueryCompletePlus, this);
		factory->SetCheckBoxEnabled(true);
		factory->m_itemMap = &m_cellSource->m_itemMap;
		m_cellSource->Query(false);
		break;
	}
	case 12: {
		m_detailMode = 3;
		paf::wstring title(furlMgr->plugin->GetString(paf::IDParam(kHashTitlePlusAuto)));
		gamedataSetHostPageHeader(title);

		AppDataVisualizerParam visParam(furlMgr->plugin, 13,
						OnVisualizerCreated, this,
						OnVisualizerLoaded, this);
		paf::common::SharedPtr<AppDataItemVisualizerFactory> factory(
			new AppDataItemVisualizerFactory(visParam));
		paf::intrusive_ptr<AppDataCellSource> cellSource(
			new AppDataCellSource(factory, 13, paf::string(""),
					      paf::string((const char *)NULL), true),
			true);
		paf::ui::filelist::SegmentListAccessor::OptionParam optParam = MakeSegmentOption();
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSource(cellSource.get());
		paf::intrusive_ptr<paf::ui::filelist::CellSource> baseSourceCopy(baseSource);
		segSource->InsertSegment(0, baseSourceCopy, optParam);
		m_cellSource = cellSource.get();
		m_cellSource->SetQueryCallback(OnQueryCompletePlus, this);
		factory->SetCheckBoxEnabled(true);
		factory->m_itemMap = &m_cellSource->m_itemMap;
		m_cellSource->Query(false);
		break;
	}
	default:
		break;
	}

	paf::ui::Widget *parent = furlMgr->page->FindChild(paf::IDParam(kHashListParent), 0);
	paf::string listId = gamedataFurlMakeListId(furlMgr);
	m_fileList = static_cast<paf::ui::FileList *>(
		furlMgr->plugin->CreateWidget(parent, "file_list", paf::IDParam(listId),
					      paf::IDParam()));

	m_fileList->SetAlign(0, 2, 0, 0);
	m_fileList->SetAnchor(0, 2, 0, 0);
	paf::math::v4 listSize(960.0f, 384.0f, 0.0f, 0.0f);
	m_fileList->SetSize(listSize, NULL, 0x00010004, 0, 0.0f, NULL, NULL);
	paf::math::v4 listPos(0.0f, 0.0f, 0.0f, 0.0f);
	m_fileList->SetPos(listPos, NULL, 0x00010000, 0, 0.0f, NULL, NULL);
	paf::math::v2 genMargin(150.0f, 150.0f);
	m_fileList->SetGenerateMargin(genMargin);
	paf::math::v4 listColor(1.0f, 1.0f, 1.0f, 0.0f);
	m_fileList->SetColor(listColor, NULL, 0x00010001, 0, 0.0f, NULL, NULL);
	paf::math::v4 barMargin(9.0f, 9.0f, 9.0f, 0.0f);
	m_fileList->SetVerticalBarMargin(barMargin);

	paf::ui::EventListener *backListener = NULL;
	if (m_isSingleMode) {
		backListener = new paf::ui::EventCBListener(OnBackButtonSingle, this);
	} else if (category == 3 || category == 11 || category == 12) {
		backListener = new paf::ui::EventCBListener(OnBackButtonPlus, this);
	} else {
		backListener = new paf::ui::EventCBListener(OnBackButton, this);
	}
	m_fileList->AddEventListener(0x00100002, backListener, false);

	paf::ui::EventListener *timerListener =
		new paf::ui::EventCBListener(OnAppInfoTimer, this);
	m_fileList->SetTimerListener(0x02000001, 1000.0f, timerListener);

	m_fileList->m_clip_mode = 0;

	paf::ui::EventListener *genListener =
		new paf::ui::EventCBListener(OnListGenerated, this);
	m_fileList->AddEventListener(0x00100008, genListener, false);

	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSeg(segSource.get());
	m_fileList->SetSegmentSource(baseSeg);
	gamedataFurlSetTitleWidget(furlMgr, m_fileList);
}

paf::vector<paf::string> g_plusAutoUploadIds;
int32_t g_plusAutoUploadExpectedCount = 0;

HostExportView::HostExportView()
	: m_fileList(NULL),
	  m_detailDialog(NULL),
	  m_subCtrl(NULL),
	  m_actionBar(NULL),
	  m_hasPendingReload(false),
	  m_cellSource(NULL),
	  m_isClosing(false),
	  m_isOperating(false),
	  m_dialogId(-1),
	  m_hasFreeSpace(false),
	  m_isSingleMode(false),
	  m_isFetchingDetail(false),
	  m_cellCount(0)
{
	paf::job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = 0x100000FB;
	opt.stackSize = 0x4000;
	m_jobQueue = new paf::job::JobQueue("SceGameDataHostExportViewJobQueue", &opt);
}

HostExportView *HostExportView::GetInstance()
{
	if (g_hostExportView == NULL) {
		g_hostExportView = new HostExportView();
	}
	return g_hostExportView;
}

void HostExportView::DestroyInstance()
{
	if (g_hostExportView == NULL) {
		return;
	}
	if (g_hostExportView->m_detailDialog != NULL) {
		g_hostExportView->m_detailDialog->Close();
		delete g_hostExportView->m_detailDialog;
		g_hostExportView->m_detailDialog = NULL;
	}
	if (g_hostExportView->m_dialogId >= 0) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		SceCommonGuiDialog_BC311DC0(g_hostExportView->m_dialogId);
		paf::thread::RMutex::main_thread_mutex.Unlock();
		g_hostExportView->m_dialogId = -1;
	}
	delete g_hostExportView;
	g_hostExportView = NULL;
}

void HostExportView::ShowErrorDialog(int32_t errorCode, bool reloadOnClose, uint32_t msgHash)
{
	CommonGuiMessageDialogParam param;
	param.resourcePlugin = g_plugin;
	param.cancelButton = 0;
	param.messageId = msgHash;
	param.defaultButton = 1;
	param.type = errorCode;
	param.handler = new HostExportErrorDialogHandler(this, reloadOnClose);
	m_dialogId = SceCommonGuiDialog_20B141F1(&param);
}

void HostExportView::CheckRelatedItems(AppDataItemVisualizer *vis, HostExportView *view)
{
	if (view == NULL) {
		return;
	}
	AppDataCellSource *src = GetAppDataCellSource(view->m_fileList);
	if (src == NULL) {
		return;
	}

	paf::string titleId(vis->m_titleId.c_str());
	paf::string contentId(vis->m_contentId.c_str());

	if (view->m_subCtrl != NULL) {
		delete view->m_subCtrl;
		view->m_subCtrl = NULL;
	}
	view->m_subCtrl = new HostExportSubCtrl(g_plugin, OnSubCtrlCancel, this);
	if (view->m_subCtrl == NULL) {
		return;
	}

	bool hasOtherRelated = false;
	bool hasSelf = false;
	for (paf::map<paf::string, AppDataMapEntry>::iterator it = src->m_itemMap.begin();
	     it != src->m_itemMap.end(); ++it) {
		if (!titleId.empty() && !it->second.saveDir.empty()) {
			if (sce_paf_strncmp(titleId.c_str(),
					    it->second.saveDir.c_str(), 15) == 0) {
				paf::string entryContentId(it->second.title);
				view->m_subCtrl->AddContentId(entryContentId);
				if (sce_paf_strncmp(contentId.c_str(),
						    it->first.c_str(), 15) != 0) {
					hasOtherRelated = true;
				}
			}
			if (sce_paf_strncmp(it->first.c_str(), titleId.c_str(), 15) == 0) {
				hasSelf = true;
			}
		}
	}

	if (hasOtherRelated && hasSelf) {
		if (&vis->m_info != NULL) {
			char titleBuf[0x104];
			sce_paf_memset(titleBuf, 0, sizeof(titleBuf));
			sce_paf_strncpy(titleBuf, vis->m_info.title, sizeof(titleBuf) - 1);
			view->m_subCtrl->SetTitle(titleBuf);
		}
		paf::intrusive_ptr<paf::graph::Surface> icon;
		vis->GetIcon(&icon);
		view->m_subCtrl->SetIcon(icon);
		if (view->m_subCtrl->Open() < 0) {
			view->m_subCtrl->Close();
			delete view->m_subCtrl;
			view->m_subCtrl = NULL;
		}
	} else {
		if (view->m_subCtrl != NULL) {
			delete view->m_subCtrl;
			view->m_subCtrl = NULL;
		}
	}
}

void HostExportView::StartCategory(int32_t category, bool isInitial)
{
	m_category = category;
	if (g_jobQueue == NULL) {
		return;
	}

	paf::wstring waitText(g_plugin->GetString(paf::IDParam(kHashWaitMsg)));
	paf::wstring emptyTitle;
	m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, waitText,
						 &SceCommonGuiDialog_F8B2D7E1,
						 OnWaitDialogEvent, this);

	if (category == 11 || category == 12) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new HostExportInitJob(OnCategoryInitComplete, isInitial, this));
		g_jobQueue->Enqueue(job);
	} else {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new HostExportInitJob(OnPlusInitComplete, isInitial, this));
		g_jobQueue->Enqueue(job);
	}
}

void HostExportView::RequestClose()
{
	m_isClosing = true;
	if (m_isFetchingDetail && g_jobQueue != NULL) {
		g_jobQueue->CancelAllItems();
	}
	if (m_detailDialog != NULL) {
		gamedataFurlPop(g_furlMgr);
	}
	if (m_subCtrl != NULL) {
		gamedataFurlPop(g_furlMgr);
	}
	if (m_actionBar != NULL && m_isOperating) {
		m_actionBar->CancelOperation();
	} else {
		gamedataClosePluginPages();
	}
}

void HostExportView::RefreshAfterReturn()
{
	if (m_category == 11 || m_category == 3 || m_category == 12) {
		if (m_isOperating) {
			return;
		}
		if (m_actionBar != NULL) {
			m_actionBar->m_category = m_category;
			ReloadList(true);
			m_actionBar->SetCopyButtonEnabled(false);
		} else {
			ReloadList(true);
		}
	} else {
		if (m_isFetchingDetail) {
			g_jobQueue->CancelAllItems();
		}
		if (!m_isOperating) {
			ReloadList(true);
		}
	}
}

void HostExportView::SelectAll()
{
	if (m_fileList->GetCellNum(0) == 0) {
		return;
	}

	m_selectedIds.clear();

	AppDataCellSource *src = GetAppDataCellSource(m_fileList);
	if (src != NULL) {
		paf::vector<paf::string> entries(src->m_entries);
		m_selectedIds = entries;

		if (&src->m_excludedEntries != NULL) {
			for (paf::vector<paf::string>::iterator exIt = src->m_excludedEntries.begin();
			     exIt != src->m_excludedEntries.end(); ++exIt) {
				for (paf::vector<paf::string>::iterator selIt = m_selectedIds.begin();
				     selIt != m_selectedIds.end(); ++selIt) {
					if (sce_paf_strcmp(selIt->c_str(), exIt->c_str()) == 0) {
						m_selectedIds.erase(selIt);
						break;
					}
				}
			}
		}
	}

	for (uint32_t i = 0; i < m_fileList->GetCellNum(0); ++i) {
		paf::ui::ListItem *item = m_fileList->GetListItem(0, i);
		if (item == NULL) {
			continue;
		}
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(AppDataItemVisualizer::TypeName())) {
			continue;
		}
		AppDataItemVisualizer *appVis = static_cast<AppDataItemVisualizer *>(vis.get());
		if (!appVis->IsCheckBoxVisible()) {
			continue;
		}
		paf::IDParam emptyId("");
		filelist::CheckBoxStateParam cbParam(emptyId);
		appVis->SetCheckBoxState(1, cbParam);
	}

	if (m_actionBar != NULL) {
		bool isEmpty = m_selectedIds.empty();
		m_actionBar->SetCopyButtonEnabled(!isEmpty);
		m_actionBar->SetSelectAllMode(isEmpty);
		m_actionBar->m_totalSelectedSize = 0;
	}
}

void HostExportView::SelectAllPlus()
{
	if (m_fileList->GetCellNum(0) == 0) {
		return;
	}

	m_selectedIds.clear();

	AppDataCellSource *src = GetAppDataCellSource(m_fileList);
	paf::map<paf::string, AppDataMapEntry> *itemMap = (src != NULL) ? &src->m_itemMap : NULL;
	if (src == NULL || itemMap != NULL) {
		for (paf::map<paf::string, AppDataMapEntry>::iterator it = itemMap->begin();
		     it != itemMap->end(); ++it) {
			if (it->second.saveSize != 0) {
				m_selectedIds.push_back(it->first);
			}
		}

		for (uint32_t i = 0; i < m_fileList->GetCellNum(0); ++i) {
			paf::ui::ListItem *item = m_fileList->GetListItem(0, i);
			if (item == NULL) {
				continue;
			}
			paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
				paf::ui::filelist::GetVisualizer(item);
			if (vis.get() == NULL || !vis->IsInherit(AppDataItemVisualizer::TypeName())) {
				continue;
			}
			AppDataItemVisualizer *appVis =
				static_cast<AppDataItemVisualizer *>(vis.get());
			if (&appVis->m_info == NULL) {
				continue;
			}
			if (!appVis->IsCheckBoxActive()) {
				continue;
			}
			if (appVis->m_info.size != 0) {
				paf::IDParam emptyId("");
				filelist::CheckBoxStateParam cbParam(emptyId);
				appVis->SetCheckBoxState(1, cbParam);
			} else {
				paf::IDParam emptyId("");
				filelist::CheckBoxStateParam cbParam(emptyId);
				appVis->SetCheckBoxState(0, cbParam);
				appVis->SetEnabled(false);
			}
		}

		if (!m_selectedIds.empty() && m_actionBar != NULL) {
			m_actionBar->SetCopyButtonEnabled(true);
			m_actionBar->SetSelectAllMode(false);
		}
	}
}

void HostExportView::DeselectAllPlus()
{
	if (m_fileList->GetCellNum(0) == 0) {
		return;
	}

	m_selectedIds.clear();

	for (uint32_t i = 0; i < m_fileList->GetCellNum(0); ++i) {
		paf::ui::ListItem *item = m_fileList->GetListItem(0, i);
		if (item == NULL) {
			continue;
		}
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		AppDataItemVisualizer *appVis = NULL;
		if (vis.get() != NULL && vis->IsInherit(AppDataItemVisualizer::TypeName())) {
			appVis = static_cast<AppDataItemVisualizer *>(vis.get());
		}
		if (&appVis->m_info == NULL) {
			continue;
		}
		if (!appVis->IsCheckBoxActive()) {
			continue;
		}
		paf::IDParam emptyId("");
		filelist::CheckBoxStateParam cbParam(emptyId);
		appVis->SetCheckBoxState(0, cbParam);
		if (appVis->m_info.size == 0) {
			appVis->SetEnabled(false);
		}
	}

	if (m_actionBar != NULL) {
		if (m_category == 12) {
			m_actionBar->SetCopyButtonEnabled(true);
		} else {
			m_actionBar->SetCopyButtonEnabled(false);
		}
		m_actionBar->SetSelectAllMode(true);
	}
}

void HostExportView::SyncPlusSelection(HostExportView *view)
{
	if (view == NULL || view->m_category != 12 || view->m_fileList == NULL) {
		return;
	}
	AppDataCellSource *src = GetAppDataCellSource(view->m_fileList);
	if (src == NULL) {
		return;
	}

	uint32_t selectableCount = 0;
	paf::vector<paf::string> selectedCopy(view->m_selectedIds);

	for (paf::map<paf::string, AppDataMapEntry>::iterator it = src->m_itemMap.begin();
	     it != src->m_itemMap.end(); ++it) {
		if (it->second.saveSize != 0) {
			++selectableCount;
		} else {
			paf::vector<paf::string>::iterator found =
				paf::find(selectedCopy.begin(), selectedCopy.end(), it->first);
			if (found != selectedCopy.end()) {
				selectedCopy.erase(found);
			}
		}
	}

	view->m_selectedIds = src->m_plusEntries;

	if (view->m_actionBar != NULL) {
		if (selectableCount == selectedCopy.size() && !selectedCopy.empty()) {
			view->m_actionBar->SetSelectAllMode(false);
		} else {
			view->m_actionBar->SetSelectAllMode(true);
		}
		view->m_actionBar->SetCopyButtonEnabled(false);
	}
}

void HostExportView::UpdateSelectAllButton(int32_t cellCount)
{
	bool enabled = true;
	AppDataCellSource *src = NULL;
	if (m_fileList != NULL) {
		src = GetAppDataCellSource(m_fileList);
	}

	if (src != NULL) {
		if (m_category == 11 || m_category == 12) {
			if (&src->m_itemMap != NULL) {
				for (paf::map<paf::string, AppDataMapEntry>::iterator it =
					     src->m_itemMap.begin();
				     it != src->m_itemMap.end(); ++it) {
					enabled = false;
					if (it->second.saveSize != 0) {
						enabled = true;
						break;
					}
				}
			}
		} else {
			uint32_t excludedCount = 0;
			if (&src->m_excludedEntries != NULL) {
				excludedCount = src->m_excludedEntries.size();
			}
			enabled = (static_cast<uint32_t>(cellCount) != excludedCount);
		}
	}

	if (m_actionBar != NULL) {
		m_actionBar->SetSelectAllButtonEnabled(enabled);
	}
}

void HostExportView::OnCheckBoxDecide(int32_t type, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	HostExportView *self = static_cast<HostExportView *>(userData);
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(
		static_cast<paf::ui::Widget *>(handler));
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(item);
	AppDataItemVisualizer *appVis = NULL;
	if (vis.get() != NULL && vis->IsInherit(AppDataItemVisualizer::TypeName())) {
		appVis = static_cast<AppDataItemVisualizer *>(vis.get());
	}

	const char *contentId = appVis->m_contentId.c_str();
	int32_t cat = self->m_category;
	if ((cat == 11 || cat == 12 || (g_mode == GAMEDATA_MODE_BACKUP_RESTORE && cat == 4)) &&
	    (!appVis->IsCheckBoxActive() || !appVis->IsCheckBoxVisible())) {
		return;
	}

	paf::vector<paf::string>::iterator found =
		paf::find(self->m_selectedIds.begin(), self->m_selectedIds.end(),
			  appVis->m_contentId);
	if (found == self->m_selectedIds.end()) {
		if (self->m_category == 11 || self->m_category == 12) {
			if (&appVis->m_info != NULL && appVis->m_info.size != 0) {
				self->m_selectedIds.push_back(paf::string(contentId));
				paf::IDParam emptyId("");
				filelist::CheckBoxStateParam cbParam(emptyId);
				appVis->SetCheckBoxState(1, cbParam);
			}
		} else {
			self->m_selectedIds.push_back(paf::string(contentId));
			paf::IDParam emptyId("");
			filelist::CheckBoxStateParam cbParam(emptyId);
			appVis->SetCheckBoxState(1, cbParam);
			self->CheckRelatedItems(appVis, self);
		}
	} else {
		self->m_selectedIds.erase(found);
		paf::IDParam emptyId("");
		filelist::CheckBoxStateParam cbParam(emptyId);
		appVis->SetCheckBoxState(0, cbParam);
	}

	if (self->m_actionBar != NULL) {
		if (self->m_category == 12 || !self->m_selectedIds.empty()) {
			self->m_actionBar->SetCopyButtonEnabled(true);
		} else {
			self->m_actionBar->SetCopyButtonEnabled(false);
		}
		self->m_actionBar->m_totalSelectedSize = 0;
	}

	AppDataCellSource *src = GetAppDataCellSource(self->m_fileList);
	if (src != NULL) {
		uint32_t totalSelectable = 0;
		paf::vector<paf::string> selectedCopy(self->m_selectedIds);

		if (self->m_category == 11 || self->m_category == 12) {
			if (&src->m_itemMap != NULL) {
				for (paf::map<paf::string, AppDataMapEntry>::iterator it =
					     src->m_itemMap.begin();
				     it != src->m_itemMap.end(); ++it) {
					if (it->second.saveSize != 0) {
						++totalSelectable;
					} else {
						paf::vector<paf::string>::iterator it2 =
							paf::find(selectedCopy.begin(),
								  selectedCopy.end(), it->first);
						if (it2 != selectedCopy.end()) {
							selectedCopy.erase(it2);
						}
					}
				}
			}
		} else {
			paf::vector<paf::string> entries(src->m_entries);
			totalSelectable = entries.size();
			if (&src->m_excludedEntries != NULL) {
				totalSelectable -= src->m_excludedEntries.size();
			}
		}

		if (self->m_actionBar != NULL) {
			if (totalSelectable == selectedCopy.size()) {
				self->m_actionBar->SetSelectAllMode(false);
			} else if (!self->m_actionBar->m_selectAllMode) {
				self->m_actionBar->SetSelectAllMode(true);
			}
		}
	}
}

void HostExportView::OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData)
{
	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(handler);
	if (widget != NULL && widget->m_parent != NULL) {
		paf::ui::CheckBox *cb = static_cast<paf::ui::CheckBox *>(
			widget->m_parent->FindChild(
				paf::IDParam("filelist_widget_common_check_box_body"), 0));
		if (cb != NULL && cb->m_enable && cb->m_active) {
			gamedataPlayCommonSE(cb->m_is_checked ? 1 : 0);
		}
	}
	OnCheckBoxDecide(type, handler, event, userData);
}

void HostExportView::OnVisualizerCreated(AppDataItemVisualizer *vis, void *userData)
{
	HostExportView *self = static_cast<HostExportView *>(userData);
	paf::ui::Widget *root = vis->GetListItem();

	paf::ui::Widget *itemBtn =
		root->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
	if (itemBtn != NULL && itemBtn->IsInherit(paf::ui::Button::TypeName())) {
		paf::ui::EventListener *listener =
			new paf::ui::EventCBListener(OnItemButtonDecide, self);
		itemBtn->AddEventListener(0x10000008, listener, true);

		int32_t cat = self->m_category;
		if (cat != 11 && cat != 3 && cat != 12) {
			itemBtn->SetHitBox(1, paf::math::v4(300.0f, 0.0f, 0.0f, 0.0f),
					   paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		}
	}

	vis->AddChildEventCallback(paf::IDParam("filelist_widget_common_check_box_body"),
				   0x10000008, OnCheckBoxDecide, self);

	paf::ui::CheckBox *cbWidget = static_cast<paf::ui::CheckBox *>(
		root->FindChild(paf::IDParam("filelist_widget_common_check_box_body"), 0));
	if (cbWidget != NULL) {
		cbWidget->EnableLongPressTextAutoScroll(500);
	}

	paf::ui::Widget *infoBtn = root->FindChild(paf::IDParam(kHashInfoButton), 0);
	if (infoBtn != NULL) {
		paf::ui::EventListener *listener =
			new paf::ui::EventCBListener(OnInfoButtonDecide, self);
		infoBtn->AddEventListener(0x10000008, listener, true);
		infoBtn->SetParent(infoBtn->m_parent, 0, 6);
	}

	if (vis->IsCheckBoxActive()) {
		paf::vector<paf::string>::iterator found =
			paf::find(self->m_selectedIds.begin(), self->m_selectedIds.end(),
				  vis->m_contentId);
		if (found != self->m_selectedIds.end()) {
			paf::IDParam emptyId("");
			filelist::CheckBoxStateParam cbParam(emptyId);
			vis->SetCheckBoxState(1, cbParam);
		}

		paf::ui::Widget *cbBody =
			root->FindChild(paf::IDParam("filelist_widget_common_check_box_body"), 0);
		if (cbBody != NULL) {
			cbBody->SetMetaAlpha(0.0f, NULL, 0x00010003, 0, 0.0f, NULL, NULL);
			paf::Timer *timer = new paf::Timer(0.0f, 0, false);
			cbBody->SetMetaAlpha(1.0f, timer, 0x00010003, 0, 0.0f, NULL, NULL);
			cbBody->EnableFocusEvent(false);
		}
	}
}

void HostExportView::OnInfoButtonDecide(int32_t type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	HostExportView *self = static_cast<HostExportView *>(userData);
	gamedataPlayCommonSE(0);

	int32_t cat = self->m_category;
	if (cat == 4 || cat == 5 || cat == 7 || cat == 10) {
		paf::wstring waitText(g_plugin->GetString(paf::IDParam(kHashWaitMsg)));
		paf::wstring emptyTitle;
		self->m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, waitText,
							       &SceCommonGuiDialog_2A68B4A4,
							       NULL, self);

		paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(
			static_cast<paf::ui::Widget *>(handler));
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		AppDataItemVisualizer *appVis = NULL;
		if (vis.get() != NULL && vis->IsInherit(AppDataItemVisualizer::TypeName())) {
			appVis = static_cast<AppDataItemVisualizer *>(vis.get());
		}

		const char *contentId = appVis->m_contentId.c_str();
		bool isPs1OrPsp = appVis->m_isVitaOrPlus;
		paf::vector<paf::string> subIds(appVis->m_addcontPaths);
		self->m_detailSegIdx = item->GetSegmentIndex();
		self->m_detailCellIdx = item->GetCellIndex();

		GetContentInfoSourceJob *jobRaw = new GetContentInfoSourceJob(
			g_plugin, OnDetailFetchComplete, self->m_category,
			contentId, self, isPs1OrPsp, false);
		if (jobRaw != NULL) {
			if (!subIds.empty()) {
				jobRaw->SetSubContentIds(&subIds);
			}
			paf::common::SharedPtr<paf::job::JobItem> job(jobRaw);
			g_jobQueue->Enqueue(job);
			self->m_isFetchingDetail = true;
		} else {
			SceCommonGuiDialog_BC311DC0(self->m_dialogId);
			self->m_dialogId = -1;
			self->ShowErrorDialog(kErrDetailAllocFail, true, 0);
		}
	} else {
		gamedataShowBackButton(g_mode, true);
		gamedataShowBusyPage(false);

		paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(
			static_cast<paf::ui::Widget *>(handler));
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		AppDataItemVisualizer *appVis = NULL;
		if (vis.get() != NULL && vis->IsInherit(AppDataItemVisualizer::TypeName())) {
			appVis = static_cast<AppDataItemVisualizer *>(vis.get());
		}

		paf::intrusive_ptr<paf::graph::Surface> icon;
		appVis->GetIcon(&icon);

		ContentDetailInfo detail;
		sce_paf_memset(&detail, 0, sizeof(detail));
		sce_paf_strncpy(detail.title, appVis->m_info.title, sizeof(detail.title));
		sce_paf_strncpy(detail.subtitle, appVis->m_info.subtitle, sizeof(detail.subtitle));
		sce_paf_strncpy(detail.description, appVis->m_info.description,
				sizeof(detail.description));
		detail.dateStr = appVis->m_info.dateStr;
		detail.sizeStr = appVis->m_info.sizeStr;
		detail.size = appVis->m_info.size;
		detail.isProtected = appVis->m_info.isProtected;
		detail.hasSaveData = appVis->m_info.hasSaveData;
		detail.appType = appVis->m_info.appType;

		if (self->m_category == 11 || self->m_category == 3 || self->m_category == 12) {
			self->m_detailDialog = new ContentDetailDialog(
				g_plugin, self->m_detailMode, OnDetailDialogClosePlus, self);
		} else {
			self->m_detailDialog = new ContentDetailDialog(
				g_plugin, self->m_detailMode, OnDetailDialogClose, self);
		}
		self->m_detailDialog->SetBasicInfo(appVis->m_contentId.c_str(), detail);
		self->m_detailDialog->SetIcon(icon);
		self->m_detailDialog->Open();
	}
}

void HostExportView::OnDetailDialogClose(int32_t result, int32_t button, void *userData)
{
	(void)button;
	HostExportView *self = static_cast<HostExportView *>(userData);
	if (result == 0) {
		if (self->m_detailDialog != NULL) {
			self->m_detailDialog->Close();
			delete self->m_detailDialog;
			self->m_detailDialog = NULL;
		}
		gamedataShowBackButton(g_mode, false);
	}
}

void HostExportView::OnDetailDialogClosePlus(int32_t result, int32_t button, void *userData)
{
	(void)button;
	HostExportView *self = static_cast<HostExportView *>(userData);
	if (result == 0) {
		if (self->m_detailDialog != NULL) {
			self->m_detailDialog->Close();
		}
		gamedataShowBackButton(g_mode, false);
		delete self->m_detailDialog;
		self->m_detailDialog = NULL;
	}
}

void HostExportView::OnActionBarEvent(int32_t eventId, void *userData)
{
	HostExportView *self = static_cast<HostExportView *>(userData);
	self->m_isOperating = false;
	if (self->m_isClosing) {
		gamedataClosePluginPages();
		return;
	}

	switch (eventId) {
	case 1:
		self->m_isOperating = true;
		if (self->m_actionBar != NULL) {
			if (self->m_category == 3) {
				AppDataCellSource *src = GetAppDataCellSource(self->m_fileList);
				self->m_actionBar->StartPlusCopy(
					self->m_selectedIds, 0, self->m_category,
					&src->m_itemMap, 0, 0);
			} else {
				self->m_actionBar->StartDelete(
					&self->m_selectedIds, 0, self->m_category);
			}
		}
		break;
	case 2:
	case 4:
	case 6:
		self->ReloadList(false);
		if (self->m_actionBar != NULL) {
			self->m_actionBar->SetCopyButtonEnabled(false);
		}
		break;
	case 3: {
		self->m_isOperating = true;
		int32_t cat = self->m_category;
		if (cat == 11 || cat == 3 || cat == 12) {
			AppDataCellSource *src = GetAppDataCellSource(self->m_fileList);
			paf::vector<paf::string> *ids = &self->m_selectedIds;
			if (self->m_category == 12) {
				ids = &g_plusAutoUploadIds;
			}
			uint32_t netInfo[64];
			sce_paf_memset(netInfo, 0, sizeof(netInfo));
			if (sceNetCtlInetGetInfo(2, netInfo) != 0 || netInfo[0] != 2) {
				if (self->m_actionBar != NULL) {
					self->m_actionBar->StartPlusCopy(
						*ids, 1, self->m_category,
						&src->m_itemMap, 0, 0);
				}
			} else {
				paf::common::SharedPtr<paf::job::JobItem> job(
					new CalcSizeJob(OnPlusCopyCheckComplete,
							self->m_category,
							&src->m_itemMap, ids, self));
				self->m_jobQueue->Enqueue(job);
			}
		} else {
			if (self->m_actionBar != NULL) {
				self->m_actionBar->StartCopy(
					self->m_selectedIds, 1, self->m_category);
			}
		}
		break;
	}
	case 5:
		if (self->m_actionBar != NULL && self->m_actionBar->m_selectAllMode) {
			gamedataPlayCommonSE(0);
			if (self->m_category == 11 || self->m_category == 12) {
				self->SelectAllPlus();
			} else {
				self->SelectAll();
			}
		} else {
			gamedataPlayCommonSE(1);
			if (self->m_category == 11 || self->m_category == 12) {
				self->DeselectAllPlus();
			} else {
				self->DeselectAll();
			}
		}
		break;
	case 7:
		if (self->m_actionBar != NULL) {
			self->m_actionBar->Close();
		}
		self->m_fileList = NULL;
		if (g_furlMgr != NULL) {
			gamedataFurlPop(g_furlMgr);
		}
		break;
	case 8:
	case 12:
	case 13:
		if (self->m_actionBar != NULL) {
			self->m_actionBar->m_category = self->m_category;
			self->ReloadList(false);
			self->m_actionBar->SetCopyButtonEnabled(false);
		} else {
			self->ReloadList(false);
		}
		break;
	case 9:
		gamedataPlusResetSession();
		self->StartCategory(self->m_category, false);
		break;
	case 10:
		if (self->m_actionBar != NULL) {
			AppDataCellSource *src = GetAppDataCellSource(self->m_fileList);
			self->m_actionBar->StartPlusAutoUpload(
				&src->m_plusEntries, &self->m_selectedIds, &src->m_itemMap);
		}
		break;
	case 11:
		gamedataClosePluginPages();
		break;
	case 14:
		if (self->m_jobQueue != NULL && self->m_jobQueue->NumItems() != 0) {
			self->m_jobQueue->CancelAllItems();
		}
		break;
	default:
		break;
	}
}

void HostExportView::OnBackButton(int32_t type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	HostExportView *self = static_cast<HostExportView *>(userData);

	if (self->m_actionBar != NULL) {
		gamedataShowBackButton(g_mode, true);
	}
	if (self->m_hasFreeSpace) {
		gamedataHideHostStatusBar(NULL);
	}
	DestroyInstance();

	if (gamedataIsHostTransferMode()) {
		paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitleHostTransfer)));
		gamedataSetHostPageHeader(title);
	} else if (gamedataIsHostUsbMode()) {
		paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitleHostUsb)));
		gamedataSetHostPageHeader(title);
	} else {
		paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitleHostWifi)));
		gamedataSetHostPageHeader(title);
	}
}

void HostExportView::OnBackButtonPlus(int32_t type, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userData;
	DestroyInstance();
	gamedataClosePluginPages();
}

void HostExportView::OnBackButtonSingle(int32_t type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userData;
	DestroyInstance();
	gamedataClosePluginPages();
}

void HostExportView::OnAppInfoTimer(int32_t type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	HostExportView *self = static_cast<HostExportView *>(userData);
	if (self != NULL && self->m_appInfoClient.CheckUpdate(true)) {
		self->ReloadList(false);
	}
}

void HostExportView::OnQueryComplete(int32_t result, uint32_t count, void *userData)
{
	(void)result;
	HostExportView *self = static_cast<HostExportView *>(userData);

	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	if (self == NULL || self->m_fileList == NULL) {
		return;
	}

	self->m_cellCount = static_cast<int32_t>(count);
	if (count != 0) {
		self->UpdateSelectAllButton(static_cast<int32_t>(count));
		return;
	}

	self->m_fileList->DeleteEventCallback(0x00100008, NULL, NULL);

	paf::ui::Widget *emptyText =
		self->m_fileList->FindChild(paf::IDParam(kHashEmptyTextWidget), 0);
	if (emptyText == NULL) {
		paf::Plugin::TemplateOpenParam openParam;
		g_plugin->TemplateOpen(self->m_fileList, paf::IDParam(kHashEmptyTextTemplate),
				       openParam);
		emptyText = self->m_fileList->FindChild(paf::IDParam(kHashEmptyTextWidget), 0);
	}

	if (emptyText != NULL) {
		uint32_t msgHash = kHashEmptyMsgDefault;
		if (self->m_category == 9 || self->m_category == 6) {
			msgHash = kHashEmptyMsgSave;
		}
		paf::wstring msg(g_plugin->GetString(paf::IDParam(msgHash)));
		emptyText->SetString(msg);
		ShowEmptyTextWidget(emptyText);
	}

	if (self->m_actionBar != NULL) {
		self->m_actionBar->Close();
	}
	gamedataShowBackButton(g_mode, true);
	gamedataSetFocusBackButton();
}

void HostExportView::OnQueryCompletePlus(int32_t result, uint32_t count, void *userData)
{
	(void)result;
	HostExportView *self = static_cast<HostExportView *>(userData);

	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	if (self == NULL || self->m_fileList == NULL) {
		return;
	}

	self->m_cellCount = static_cast<int32_t>(count);
	gamedataEnqueueShowFreeSpaceJob();

	if (self->m_actionBar != NULL) {
		self->m_actionBar->OnPlusQueryDone();
		if (self->m_category == 3) {
			int32_t err = self->m_actionBar->GetPlusLastError();
			if (err != 0 && err != kErrPlusNoSub && err != kErrPlusSignIn &&
			    err != kErrCanceled) {
				paf::wstring msg(g_plugin->GetString(
					paf::IDParam(kHashPlusQueryErrMsg)));
				paf::wstring emptyTitle;
				SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, msg,
							    &SceCommonGuiDialog_AF75CA6D,
							    OnErrorDialogButton, self);
			}
			self->m_actionBar->ClearPlusLastError();
		}
	}

	if (count != 0) {
		self->UpdateSelectAllButton(static_cast<int32_t>(count));
	} else {
		self->m_fileList->DeleteEventCallback(0x00100008, NULL, NULL);

		paf::ui::Widget *emptyText =
			self->m_fileList->FindChild(paf::IDParam(kHashEmptyTextWidget), 0);
		if (emptyText == NULL) {
			paf::Plugin::TemplateOpenParam openParam;
			g_plugin->TemplateOpen(self->m_fileList,
					       paf::IDParam(kHashEmptyTextTemplate), openParam);
			emptyText = self->m_fileList->FindChild(
				paf::IDParam(kHashEmptyTextWidget), 0);
		}

		if (emptyText != NULL) {
			paf::wstring msg(g_plugin->GetString(paf::IDParam(kHashEmptyMsgDefault)));
			emptyText->SetString(msg);
			ShowEmptyTextWidget(emptyText);
		}

		if (self->m_actionBar != NULL) {
			self->m_actionBar->Close();
		}
		gamedataShowBackButton(g_mode, true);
		gamedataSetFocusBackButton();
	}

	self->SyncPlusSelection(self);
}

void HostExportView::OnVisualizerLoaded(AppDataItemVisualizer *vis, void *userData)
{
	HostExportView *self = static_cast<HostExportView *>(userData);
	if (vis == NULL || &vis->m_info == NULL || self == NULL) {
		return;
	}

	{
		paf::IDParam emptyId("");
		filelist::CheckBoxStateParam cbParam(emptyId);
		vis->SetCheckBoxState(0, cbParam);
	}

	vis->AddChildEventCallback(paf::IDParam("filelist_widget_common_check_box_body"),
				   0x10000008, OnCheckBoxDecide, self);

	if (vis->m_info.size != 0) {
		vis->SetEnabled(true);

		paf::vector<paf::string>::iterator found =
			paf::find(self->m_selectedIds.begin(), self->m_selectedIds.end(),
				  vis->m_contentId);
		if (found != self->m_selectedIds.end()) {
			paf::IDParam emptyId("");
			filelist::CheckBoxStateParam cbParam(emptyId);
			vis->SetCheckBoxState(1, cbParam);
		}

		paf::ui::Widget *root = vis->GetListItem();
		paf::ui::Widget *itemBtn =
			root->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
		if (itemBtn != NULL && itemBtn->IsInherit(paf::ui::Button::TypeName())) {
			itemBtn->SetHitBox(1, paf::math::v4(300.0f, 0.0f, 0.0f, 0.0f),
					   paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		}

		paf::ui::CheckBox *cbWidget = static_cast<paf::ui::CheckBox *>(
			root->FindChild(paf::IDParam("filelist_widget_common_check_box_body"), 0));
		if (cbWidget != NULL) {
			cbWidget->EnableLongPressTextAutoScroll(500);
		}
	} else {
		vis->SetEnabled(false);

		paf::ui::Widget *root = vis->GetListItem();
		if (root != NULL) {
			paf::ui::Widget *itemBtn =
				root->FindChild(paf::IDParam("filelist_widget_appdata_item_button"),
						0);
			if (itemBtn != NULL &&
			    root->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0)
				    ->IsInherit(paf::ui::Button::TypeName())) {
				paf::ui::Widget *btn = root->FindChild(
					paf::IDParam("filelist_widget_appdata_item_button"), 0);
				if (btn != NULL) {
					btn->SetHitBox(1, paf::math::v4(300.0f, 0.0f, 0.0f, 0.0f),
						       paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				}
			}

			paf::ui::CheckBox *cbWidget = static_cast<paf::ui::CheckBox *>(
				root->FindChild(
					paf::IDParam("filelist_widget_common_check_box_body"), 0));
			if (cbWidget != NULL) {
				cbWidget->DisableLongPressTextAutoScroll();
				cbWidget->m_hit_detect_b_mode = 2;
				cbWidget->m_hit_detect_mode = 2;
			}
		}
	}
}

void HostExportView::OnWaitDialogEvent(int32_t dialogId, int32_t button, void *userData)
{
	(void)dialogId;
	if (button == 3 && userData != NULL && g_jobQueue != NULL) {
		g_jobQueue->CancelAllItems();
	}
}

void HostExportView::OnSubCtrlCancel(int32_t result, void *userData)
{
	(void)result;
	HostExportView *self = static_cast<HostExportView *>(userData);
	if (self != NULL && self->m_subCtrl != NULL) {
		self->m_subCtrl->Close();
	}
}

void HostExportView::OnErrorDialogButton(int32_t dialogId, int32_t button, void *userData)
{
	(void)button;
	(void)userData;
	SceCommonGuiDialog_BC311DC0(dialogId);
}

void HostExportView::OnDummyCallback()
{
}

void HostExportView::OnCategoryInitComplete(int32_t result, bool isInitial, void *userData)
{
	HostExportView *self = static_cast<HostExportView *>(userData);
	if (self == NULL) {
		return;
	}
	if (self->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(self->m_dialogId);
		self->m_dialogId = -1;
	}
	if (result != 0) {
		if (result == kErrCanceled) {
			gamedataClosePluginPages();
		} else {
			self->ShowErrorDialog(result, isInitial, kHashPlusInitErrMsg);
		}
	} else if (isInitial) {
		self->SetupList(self->m_category);
	} else if (!self->m_isOperating) {
		if (self->m_actionBar != NULL) {
			self->m_actionBar->m_category = self->m_category;
			self->ReloadList(false);
			self->m_actionBar->SetCopyButtonEnabled(false);
		} else {
			self->ReloadList(false);
		}
	}
}

void HostExportView::OnPlusInitComplete(int32_t result, bool isInitial, void *userData)
{
	HostExportView *self = static_cast<HostExportView *>(userData);
	if (self == NULL) {
		return;
	}
	if (self->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(self->m_dialogId);
		self->m_dialogId = -1;
	}
	if (result != 0) {
		if (result == kErrCanceled) {
			gamedataClosePluginPages();
		} else {
			self->ShowErrorDialog(result, isInitial, 0);
		}
	} else if (isInitial) {
		self->SetupList(3);
	} else if (!self->m_isOperating) {
		if (self->m_actionBar != NULL) {
			self->m_actionBar->m_category = self->m_category;
			self->ReloadList(false);
			self->m_actionBar->SetCopyButtonEnabled(false);
		} else {
			self->ReloadList(false);
		}
	}
}

void HostExportView::OnPlusCopyCheckComplete(int32_t result, uint64_t totalSize,
					     void *userData)
{
	HostExportView *self = static_cast<HostExportView *>(userData);
	if (self == NULL) {
		return;
	}
	if (result < 0) {
		self->m_actionBar->OnPlusQueryError();
		return;
	}
	if (self->m_actionBar == NULL) {
		return;
	}
	AppDataCellSource *src = GetAppDataCellSource(self->m_fileList);
	self->m_actionBar->StartPlusCopy(self->m_selectedIds, 1, self->m_category,
					 &src->m_itemMap, 1, totalSize);
}

void HostExportView::OnListGenerated(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	paf::ui::ListView *listView = static_cast<paf::ui::ListView *>(handler);
	HostExportView *self = static_cast<HostExportView *>(userData);
	if (listView == NULL) {
		return;
	}

	listView->DeleteEventCallback(0x00100008, NULL, NULL);
	if (self == NULL) {
		return;
	}

	if (listView->GetGeneratedNum() > 0) {
		gamedataShowBackButton(g_mode, false);

		if (self->m_actionBar == NULL) {
			self->m_actionBar = new HostExportActionBar(OnActionBarEvent, self);
		}
		if (self->m_actionBar != NULL) {
			self->m_actionBar->m_category = self->m_category;
			if (g_plugin->PageRoot(paf::IDParam(kHashActionBarPage)) == NULL) {
				self->m_actionBar->Open(self->m_category);
			}
			gamedataShowBusyPage(true);
		}

		paf::ui::Widget *emptyText =
			listView->FindChild(paf::IDParam(kHashEmptyTextWidget), 0);
		if (emptyText != NULL) {
			HideEmptyTextWidget(emptyText);
		}
		listView->OnFocusIn(NULL);
	}

	self->SyncPlusSelection(self);
	self->UpdateSelectAllButton(self->m_cellCount);
}

void HostExportView::OnDetailFetchComplete(int32_t result, int32_t detailType,
					   const HostExportDetailHeader *header,
					   const paf::vector<HostExportDetailSubItem> &subItems,
					   const HostExportDetailStatus *status,
					   void *userData)
{
	HostExportView *self = static_cast<HostExportView *>(userData);
	if (self == NULL) {
		return;
	}

	self->m_isFetchingDetail = false;
	if (result < 0) {
		if (self->m_dialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(self->m_dialogId);
			self->m_dialogId = -1;
		}
		if (result != kErrCanceled) {
			self->ShowErrorDialog(result, false, 0);
		}
		return;
	}

	if (result == 101) {
		if (self->m_fileList == NULL) {
			return;
		}
		paf::ui::ListItem *item = self->m_fileList->GetListItem(
			self->m_detailSegIdx, self->m_detailCellIdx);
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() != NULL && vis->IsInherit(AppDataItemVisualizer::TypeName())) {
			AppDataItemVisualizer *appVis =
				static_cast<AppDataItemVisualizer *>(vis.get());
			gamedataShowBackButton(g_mode, true);
			gamedataShowBusyPage(false);

			paf::intrusive_ptr<paf::graph::Surface> icon;
			appVis->GetIcon(&icon);

			ContentDetailInfo detail;
			sce_paf_memset(&detail, 0, sizeof(detail));
			sce_paf_strncpy(detail.title, appVis->m_info.title, sizeof(detail.title));
			sce_paf_strncpy(detail.subtitle, appVis->m_info.subtitle,
					sizeof(detail.subtitle));
			sce_paf_strncpy(detail.description, appVis->m_info.description,
					sizeof(detail.description));
			detail.dateStr = appVis->m_info.dateStr;
			detail.size = appVis->m_info.size;
			detail.isProtected = appVis->m_info.isProtected;
			detail.isAddcont = appVis->m_info.isAddcont;
			detail.dirPath = paf::string(appVis->m_dirPath);
			detail.subDirPath = paf::string(appVis->m_subDir);

			self->m_detailDialog = new ContentDetailDialog(
				g_plugin, self->m_detailMode, OnDetailDialogClose, self);
			self->m_detailDialog->SetAddcontInfo(appVis->m_contentId.c_str(), detail);
			self->m_detailDialog->SetIcon(icon);
			if (self->m_dialogId >= 0) {
				SceCommonGuiDialog_BC311DC0(self->m_dialogId);
				self->m_dialogId = -1;
			}
			self->m_detailDialog->Open();
		} else {
			if (self->m_dialogId >= 0) {
				SceCommonGuiDialog_BC311DC0(self->m_dialogId);
				self->m_dialogId = -1;
			}
			self->ShowErrorDialog(kErrDetailItemMissing, true, 0);
		}
	} else {
		gamedataShowBackButton(g_mode, true);
		gamedataShowBusyPage(false);

		ContentDetailInfo detail;
		sceClibMemset(&detail, 0, sizeof(detail));
		sce_paf_strncpy(detail.title, header->title.c_str(), sizeof(detail.title));
		detail.sizeStr = header->dateStr;
		detail.size = header->size;
		detail.isProtected = false;
		detail.hasSaveData = false;
		detail.appType = header->appType;

		self->m_detailDialog = new ContentDetailDialog(
			g_plugin, self->m_detailMode, OnDetailDialogClose, self);
		if (self->m_detailDialog != NULL) {
			if (self->m_fileList != NULL) {
				paf::ui::ListItem *item = self->m_fileList->GetListItem(
					self->m_detailSegIdx, self->m_detailCellIdx);
				paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
					paf::ui::filelist::GetVisualizer(item);
				if (vis.get() != NULL && vis->IsInherit(AppDataItemVisualizer::TypeName())) {
					AppDataItemVisualizer *appVis =
						static_cast<AppDataItemVisualizer *>(vis.get());
					paf::intrusive_ptr<paf::graph::Surface> icon(
						appVis->m_icon);
					self->m_detailDialog->SetIcon(icon);
					if (&appVis->m_info != NULL) {
						sceClibMemset(detail.title, 0,
							      sizeof(detail.title));
						sce_paf_strncpy(detail.title,
								appVis->m_info.title,
								sizeof(detail.title));
					}
				}
			}

			self->m_detailDialog->SetDetailInfo(
				self->m_category, detail, detailType, header->versionStr.c_str(),
				header->attrFlags);

			if (!header->parentalLabel.empty() || !header->expirationLabel.empty() ||
			    !header->licenseLabel.empty()) {
				self->m_detailDialog->SetSubLabels(
					header->parentalLabel, header->expirationLabel,
					header->licenseLabel);
			}

			self->m_detailDialog->SetStatusInfo(status->status, status->size);

			paf::vector<HostExportDetailSubItem> itemsCopy(subItems);
			for (paf::vector<HostExportDetailSubItem>::iterator it = itemsCopy.begin();
			     it != itemsCopy.end(); ++it) {
				ContentDetailInfo subInfo;
				paf::wstring tmp;
				sce_paf_strncpy(subInfo.title, it->title.c_str(),
						sizeof(subInfo.title));
				subInfo.size = it->size;

				paf::common::Utf8ToUtf16(it->primaryText, &tmp, 2);
				subInfo.detailTextPrimary = tmp;
				paf::common::Utf8ToUtf16(it->secondaryText, &tmp, 2);
				subInfo.detailTextSecondary = tmp;
				paf::common::Utf8ToUtf16(it->tertiaryText, &tmp, 2);
				subInfo.detailTextTertiary = tmp;
				paf::common::Utf8ToUtf16(it->quaternaryText, &tmp, 2);
				subInfo.detailTextQuaternary = tmp;

				self->m_detailDialog->AddSubItem(subInfo);
			}

			if (self->m_dialogId >= 0) {
				SceCommonGuiDialog_BC311DC0(self->m_dialogId);
				self->m_dialogId = -1;
			}
			self->m_detailDialog->Open();
		}
	}
}

HostExportView::~HostExportView()
{
	if (m_cellSource != NULL) {
		m_cellSource->SetQueryCallback(NULL, NULL);
	}
	if (m_subCtrl != NULL) {
		delete m_subCtrl;
		m_subCtrl = NULL;
	}
	if (m_actionBar != NULL) {
		delete m_actionBar;
		m_actionBar = NULL;
	}
	if (m_jobQueue != NULL) {
		m_jobQueue->CancelAllItems();
		delete m_jobQueue;
		m_jobQueue = NULL;
	}
}
