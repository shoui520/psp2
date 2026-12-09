/*
 * SceCompatDialogPlugin: CompatMenuRoot, WaitJob, QA combo listener, and
 * page stack controller (0x810003DC..0x810037DC).
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <inputdevice/inputdevice.h>
#include <inputdevice/pad/pad.h>
#include <job/job.h>
#include <math/math.h>
#include <plugin.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/core/uiinputlistener.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "compat_dialog_plugin.h"
#include "compat_menu_root.h"
#include "compat_dialogs.h"
#include "compat_offscreen.h"
#include "compat_pocketstation.h"
#include "ps1_menu.h"
#include "psp_menu.h"
#include "ps1mc_data_manager.h"
#include "ps1mc_menu.h"

using namespace paf;

CompatMenuRoot *g_compatMenuRoot = NULL;
static SceUInt8 s_closingFlag = 0;
CompatSettings g_compatSettings;
CompatQaInfo g_compatQaInfo;
CompatRuntimeConfig g_compatConfig;
SceBool g_compatQaRevealed = SCE_FALSE;
static common::SharedPtr<inputdevice::InputListener> s_qaInputListener;
static string s_rootEmptyStr("");

static inline __attribute__((always_inline)) bool IsStandaloneDialogMode(
	const CompatDialogParam *param)
{
	if (param == NULL)
		return false;
	SceUInt8 m = param->config.mode;
	return (m >= 2 && m <= 8);
}

/* 0x8105B830 / 0x8100341C */
class CompatQaComboListener : public ui::UIPadListener {
public:
	CompatQaComboListener(ui::Environment *env, PageHistoryEntry *rootEntry)
		: ui::UIPadListener(env)
		, m_rootEntry(rootEntry)
		, m_reservedFlag(0)
	{
	}

	virtual ~CompatQaComboListener()
	{
	}

	virtual void OnUpdate(const inputdevice::Data *data)
	{
		if ((data->m_pad_data->buttons & 0xD02u) != 0xD02u)
			return;
		if (g_compatQaRevealed != SCE_FALSE)
			return;

		SceInt32 oldCount;
		SceInt32 newCount;
		if (g_compatConfig.mode != 0) {
			oldCount = Ps1MenuGetTopItemCount();
			g_compatQaRevealed = SCE_TRUE;
			newCount = Ps1MenuGetTopItemCount();
		} else {
			oldCount = PspMenuGetTopItemCount();
			g_compatQaRevealed = SCE_TRUE;
			newCount = PspMenuGetTopItemCount();
		}

		if (newCount != oldCount && m_rootEntry != NULL && m_rootEntry->listView != NULL) {
			static_cast<ui::ListView *>(m_rootEntry->listView)->InsertCell(
				0, oldCount, static_cast<uint32_t>(newCount - oldCount));
		}
	}

private:
	PageHistoryEntry *m_rootEntry;
	SceUInt8 m_reservedFlag;
};

typedef char CompatQaComboListenerSizeCheck[sizeof(CompatQaComboListener) == 248 ? 1 : -1];

/* 0x8100076E */
CompatWaitJob::CompatWaitJob(float waitMs, CompatWaitCallback cb, void *userData)
	: job::JobItem("WaitJob", NULL)
	, m_sleepMs(0)
	, m_cb(cb)
	, m_userData(userData)
{
	SceInt32 ticks = static_cast<SceInt32>(waitMs / 13.3f);
	if (ticks <= 0)
		ticks = 1;
	m_sleepMs = ticks;
}

/* 0x810033BA / 0x810033DA */
CompatWaitJob::~CompatWaitJob()
{
	m_sleepMs = 0;
}

/* 0x810033FE */
int32_t CompatWaitJob::Run()
{
	thread::Sleep(m_sleepMs);
	return 0;
}

/* 0x8100340A */
void CompatWaitJob::Finish(int32_t result)
{
	(void)result;
	m_cb(-1, NULL, NULL, m_userData);
}

/* 0x810032CA */
static __attribute__((noinline)) void OnCloseWaitFinished(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	CompatMenuRoot *root = static_cast<CompatMenuRoot *>(userData);
	if (root != NULL && root->m_callback != NULL)
		root->m_callback(0, &g_compatSettings);
}

/* 0x810007C8 */
static __attribute__((noinline)) void ScheduleCloseWaitJob(CompatMenuRoot *root, float waitMs)
{
	common::SharedPtr<job::JobItem> item(
		new CompatWaitJob(waitMs, OnCloseWaitFinished, root));
	job::JobQueue::default_queue->Enqueue(item);
}

/* 0x81003284 */
static __attribute__((noinline)) void OnOffscreenTitleReady(void)
{
	if (g_compatConfig.mode == 1) {
		SceUID thid = sceKernelCreateThread(
			"CompatDialogCreateScreenThread",
			Ps1CreateScreenThreadEntry,
			0x10000100,
			0x1000u,
			0,
			0,
			NULL);
		sceKernelStartThread(thid, 4u, NULL);
	}
}

/* 0x8100334E */
static __attribute__((noinline)) void OnPopFadeDeleteWidget(Timer *timer,
	ui::AnimListener *listener, void *widget, void *userData, void *opt)
{
	(void)timer;
	(void)listener;
	(void)widget;
	(void)opt;
	ui::Widget *w = static_cast<ui::Widget *>(userData);
	if (w != NULL)
		w->DestroyWidget();
}

/* 0x810003DC */
CompatMenuRoot::CompatMenuRoot(const CompatDialogParam *param,
	CompatDialogDoneCallback callback)
	: m_callback(callback)
	, m_pageStack(NULL)
	, m_param(param)
	, m_screenModePopupId(0)
	, m_screenModeListItem(NULL)
	, m_backTouchPopupId(0)
	, m_customScreenGroup(NULL)
	, m_customScreenKeepAspect(0)
	, m_customScreenPlane(NULL)
	, m_backTouchZone(0)
{
	if (IsStandaloneDialogMode(param))
		return;

	Plugin::PageOpenParam openParam;
	openParam.fade = true;
	openParam.overwrite_draw_priority = 1;
	openParam.fade_time_ms = 2;
	ui::Scene *scene = g_compatPlugin->PageOpen(IDParam("back_ground_page_id"), openParam);
	if (g_compatPlugin != NULL && scene != NULL) {
		PageHistoryStack *stack = new PageHistoryStack();
		if (stack != NULL)
			stack->m_entries = new vector<PageHistoryEntry *>();
		m_pageStack = stack;

		PageHistoryEntry *entry = new PageHistoryEntry(scene, "back_ground_page_id");
		if (m_pageStack != NULL && entry != NULL)
			m_pageStack->m_entries->push_back(entry);

		FurlPageController::Create(g_compatPlugin, scene);
	}
}

/* 0x810005C2 */
CompatMenuRoot::~CompatMenuRoot()
{
	if (IsStandaloneDialogMode(m_param))
		return;

	if (g_ps1CustomInputListener.get() != NULL)
		inputdevice::DelInputListener(g_ps1CustomInputListener);

	CompatOffscreenDestroy();
	inputdevice::DelInputListener(s_qaInputListener);

	Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	closeParam.fade_time_ms = 2;

	Ps1McMenuDestroy();
	Ps1McDataManager::Destroy();

	if (FurlPageController::Instance() != NULL)
		FurlPageController::Instance()->Pop();
	FurlPageController::Destroy();

	if (m_pageStack != NULL) {
		vector<PageHistoryEntry *> *vec = m_pageStack->m_entries;
		if (vec != NULL && !vec->empty()) {
			PageHistoryEntry *top = (*vec)[vec->size() - 1];
			if (top != NULL) {
				vec->pop_back();
				if (top->widget != NULL)
					top->widget = NULL;
				if (!top->pageId.empty())
					top->pageId.erase(0, static_cast<size_t>(-1));
				delete top;
			}
		}
		delete m_pageStack;
		m_pageStack = NULL;
	}

	g_compatPlugin->PageClose(IDParam("back_ground_page_id"), closeParam);
}

/* 0x810008EA */
void CompatMenuRoot::SetupBackgroundAndHeader(const wchar_t *title)
{
	if (m_pageStack == NULL)
		return;
	PageHistoryEntry *entry = m_pageStack->GetFromTop(0);
	if (entry == NULL || entry->widget == NULL)
		return;

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(entry->widget, IDParam("plane_back_ground_template"), tplParam);

	ui::Widget *bgWidget = entry->widget->FindChild(IDParam("plane_back_ground"), 0);
	if (bgWidget != NULL && bgWidget->IsInherit(ui::Plane::TypeName())) {
		intrusive_ptr<graph::Surface> bgTex =
			g_compatPlugin->GetTexture(IDParam("tex_back_ground"));
		static_cast<ui::Plane *>(bgWidget)->SetTexture(bgTex, 0, 0);
	}

	Plugin::TemplateOpenParam hdrTplParam;
	g_compatPlugin->TemplateOpen(entry->widget, IDParam("plane_page_header_template"), hdrTplParam);

	ui::Widget *hdrWidget = entry->widget->FindChild(IDParam("plane_top_menu_header"), 0);
	if (hdrWidget != NULL && hdrWidget->IsInherit(ui::Plane::TypeName()))
		entry->headerPlane = hdrWidget;
	else
		entry->headerPlane = NULL;

	ui::Widget *titleWidget = entry->widget->FindChild(IDParam("text_top_menu_title"), 0);
	if (titleWidget != NULL && titleWidget->IsInherit(ui::Text::TypeName()) && title != NULL) {
		wstring titleStr(title, sce_paf_wcslen(title));
		static_cast<ui::Text *>(titleWidget)->SetString(titleStr, 0);
	}

	ui::Widget *closeWidget = entry->widget->FindChild(IDParam("button_close_psp_menu"), 0);
	ui::Button *closeBtn = NULL;
	if (closeWidget != NULL && closeWidget->IsInherit(ui::Button::TypeName())) {
		closeBtn = static_cast<ui::Button *>(closeWidget);
		closeBtn->SetName("base_psp_menu_close");
		closeBtn->Hide(0xff, NULL, NULL, 0.0f);
		closeBtn->m_enable_long_press = true;
		closeBtn->m_long_press_flag = true;
		closeBtn->m_long_press_msec = 2000;
		closeBtn->SetGestureMask(closeBtn->m_touch_gesture_mask | 4u, false);
		closeBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(CompatMenuOnCloseButton, NULL), true);
		closeBtn->Show(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	}
	entry->closeButton = closeBtn;
}

/* 0x81001362 */
void CompatMenuRoot::SetupTopMenuContent(void)
{
	sceClibMemset(&g_compatSettings, 0, sizeof(g_compatSettings));
	if (m_param != NULL)
		sceClibMemcpy_safe(&g_compatSettings, &m_param->settings, sizeof(g_compatSettings));

	PspMenuInitQaInfo(this);

	if (m_param != NULL) {
		g_compatConfig = m_param->config;
		if (g_compatConfig.mode == 1)
			Ps1MenuSetDiscCount(g_compatConfig.discCount);
	}

	g_compatQaRevealed = SCE_FALSE;
	if (m_pageStack == NULL)
		return;

	PageHistoryEntry *entry = m_pageStack->GetFromTop(0);
	if (entry != NULL) {
		if (entry->listView != NULL) {
			ui::ListView *lv = static_cast<ui::ListView *>(entry->listView);
			SceInt32 itemCount = (g_compatConfig.mode == 1)
				? Ps1MenuGetTopItemCount()
				: PspMenuGetTopItemCount();

			lv->Clear();
			lv->SetScrollType(static_cast<ui::ListView::ScrollType>(0));
			math::v2 margin(250.0f, 250.0f);
			lv->SetGenerateMargin(margin);

			ui::listview::ItemFactory *factory = (g_compatConfig.mode == 1)
				? Ps1MenuCreateTopItemFactory()
				: PspMenuCreateTopItemFactory();
			if (factory != NULL) {
				lv->SetItemFactory(factory);
				lv->InsertSegment(0, 1);
				lv->SetSegmentLayoutType(0, static_cast<ui::ListView::LayoutType>(2));
				math::v4 cellSize(0.0f, 80.0f, 0.0f, 0.0f);
				lv->SetCellSizeDefault(0, cellSize);
				lv->BlockSync();
				lv->InsertCell(0, 0, static_cast<uint32_t>(itemCount));
				lv->UnblockSync();
			}
		}

		if (entry->headerPlane != NULL && entry->headerPlane->m_env != NULL) {
			common::SharedPtr<inputdevice::InputListener> listener(
				new CompatQaComboListener(entry->headerPlane->m_env, entry));
			s_qaInputListener = listener;
			if (s_qaInputListener.get() != NULL) {
				s_qaInputListener->m_type = inputdevice::DEVICE_TYPE_PAD;
				inputdevice::AddInputListener(s_qaInputListener);
			}
		}
	}

	if (g_compatConfig.mode == 1) {
		wstring title;
		if (g_compatConfig.ps1Title != NULL)
			title.assign(g_compatConfig.ps1Title, sce_paf_wcslen(g_compatConfig.ps1Title));

		SceInt32 fbHeight = 0;
		void *fbBase = g_compatConfig.cbGetFrameBuffer(&fbHeight);
		if (entry != NULL) {
			SceUInt8 *bandDst = static_cast<SceUInt8 *>(fbBase)
				+ (2560 * fbHeight - 153600);
			CompatOffscreenCreate(g_compatPlugin, entry->widget, bandDst);
			CompatOffscreenDrawText(title, OnOffscreenTitleReady);
		}
	}
}

/* 0x81001908 */
void CompatMenuRoot::PushWidgetToFurl(ui::Widget *parent, const string &childName)
{
	if (parent == NULL)
		return;
	ui::Widget *child = parent->FindChild(IDParam(childName), 0);
	if (child != NULL)
		FurlPageController::Instance()->PushWithFade(child);
}

/* 0x81001992 */
void CompatMenuRoot::BuildTopMenu(void)
{
	if (m_pageStack == NULL)
		return;
	PageHistoryEntry *entry = m_pageStack->GetFromTop(0);
	if (entry == NULL || entry->widget == NULL)
		return;

	ui::Widget *bg = entry->widget->FindChild(IDParam("plane_back_ground"), 0);
	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(bg, IDParam("list_view_top_menu_template"), tplParam);

	ui::Widget *lvWidget = entry->widget->FindChild(IDParam("list_view_top_menu"), 0);
	if (lvWidget != NULL && lvWidget->IsInherit(ui::ListView::TypeName()))
		entry->listView = lvWidget;
	else
		entry->listView = NULL;

	PushWidgetToFurl(entry->widget, string("list_view_top_menu"));
	SetupTopMenuContent();
}

/* 0x81001D3A */
void CompatMenuRoot::FadeTopPageWidgets(bool hide)
{
	if (m_pageStack == NULL)
		return;
	PageHistoryEntry *entry = m_pageStack->GetFromTop(0);
	if (entry == NULL)
		return;

	if (entry->listView != NULL) {
		if (hide)
			entry->listView->Hide(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
		else
			entry->listView->Show(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	}
	if (entry->prevListView != NULL) {
		if (hide)
			entry->prevListView->Hide(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
		else
			entry->prevListView->Show(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	}
	if (entry->headerPlane != NULL) {
		if (hide)
			entry->headerPlane->Hide(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
		else
			entry->headerPlane->Show(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	}
	if (entry->closeButton != NULL) {
		if (hide)
			entry->closeButton->Hide(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
		else
			entry->closeButton->Show(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	}
	if (entry->backButton != NULL) {
		if (hide)
			entry->backButton->Hide(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
		else
			entry->backButton->Show(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	}
}

/* 0x810023F6 */
SceInt32 CompatMenuAbort(SceBool isAborted)
{
	if (g_compatMenuRoot != NULL && s_closingFlag == 0) {
		s_closingFlag = 1;
		float waitMs = static_cast<float>(isAborted ? 16.66 : 400.0);
		ScheduleCloseWaitJob(g_compatMenuRoot, waitMs);
	}
	return 0;
}

/* 0x81002446 */
void CompatMenuCloseAllPages(void)
{
	if (g_compatMenuRoot != NULL && g_compatMenuRoot->m_pageStack != NULL) {
		for (;;) {
			PageHistoryEntry *entry = g_compatMenuRoot->m_pageStack->GetFromTop(0);
			if (entry == NULL)
				break;

			if (entry->listView != NULL)
				ScePafWidget_A96A0B4A(entry->listView, 1);
			if (entry->closeButton != NULL)
				ScePafWidget_A96A0B4A(entry->closeButton, 1);
			if (entry->backButton != NULL)
				ScePafWidget_A96A0B4A(entry->backButton, 1);

			if (entry->pageId[0] == 'b' &&
			    sce_paf_strcmp(entry->pageId.c_str(), "back_ground_page_id") == 0) {
				ui::Widget *hdr = entry->widget->FindChild(
					IDParam("plane_top_menu_header"), 0);
				if (hdr != NULL && hdr->IsInherit(ui::Plane::TypeName())) {
					hdr->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
						ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
					math::v4 curPos = hdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
					curPos.set_x(0.0f);
					hdr->SetPos(curPos, new Timer(200.0f, 0, 0, -1, NULL),
						ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
				}
				if (entry->closeButton != NULL)
					entry->closeButton->Show(0xff, NULL, NULL, 0.0f);
				break;
			}

			ui::Widget *popped = FurlPageController::Instance()->Pop();
			if (popped != NULL)
				popped->DestroyWidget();

			Ps1MenuClosePageById(g_compatMenuRoot, entry->pageId);

			vector<PageHistoryEntry *> *vec = g_compatMenuRoot->m_pageStack->m_entries;
			if (vec != NULL && !vec->empty()) {
				PageHistoryEntry *top = (*vec)[vec->size() - 1];
				if (top != NULL) {
					vec->pop_back();
					if (top->widget != NULL)
						top->widget = NULL;
					if (!top->pageId.empty())
						top->pageId.erase(0, static_cast<size_t>(-1));
					delete top;
				}
			}
		}
	}

	SceBool isAborted = SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_COMPAT);
	CompatMenuAbort(isAborted);
}

/* 0x8100289A */
void CompatMenuOnCloseButton(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	CompatMenuCloseAllPages();
}

/* 0x810028AE */
SceInt32 CompatMenuSetBilinearFilter(SceUInt8 enabled)
{
	g_compatSettings.bilinearFilter = enabled;
	return 0;
}

/* 0x810028BC */
void CompatMenuOnBilinearCheckBox(int32_t eventId, ui::Widget *widget)
{
	(void)eventId;
	if (widget != NULL) {
		ui::CheckBox *cb = static_cast<ui::CheckBox *>(widget);
		g_compatSettings.bilinearFilter = cb->IsChecked() ? 1 : 0;
	}
}

/* 0x810028D4 */
void CompatMenuRoot::PopPageWithAnimation(PageHistoryEntry *poppedEntry)
{
	ui::Widget *popped = FurlPageController::Instance()->Pop();
	if (popped != NULL) {
		popped->SetMetaAlpha(0.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f, OnPopFadeDeleteWidget, popped);
	}

	if (poppedEntry != NULL && poppedEntry->widget != NULL) {
		ui::Widget *hdr = poppedEntry->widget->FindChild(
			IDParam("plane_top_menu_header"), 0);
		if (hdr != NULL && hdr->IsInherit(ui::Plane::TypeName())) {
			hdr->SetMetaAlpha(0.0f, new Timer(200.0f, 0, 0, -1, NULL),
				ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			math::v4 curPos = hdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			curPos.set_x(400.0f);
			hdr->SetPos(curPos, new Timer(200.0f, 0, 0, -1, NULL),
				ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		}
	}

	if (m_pageStack == NULL)
		return;

	vector<PageHistoryEntry *> *vec = m_pageStack->m_entries;
	if (vec != NULL && !vec->empty()) {
		PageHistoryEntry *top = (*vec)[vec->size() - 1];
		if (top != NULL) {
			vec->pop_back();
			if (top->widget != NULL)
				top->widget = NULL;
			if (!top->pageId.empty())
				top->pageId.erase(0, static_cast<size_t>(-1));
			delete top;
		}
	}

	PageHistoryEntry *prev = m_pageStack->GetFromTop(0);
	if (prev == NULL || prev->widget == NULL)
		return;

	ui::Widget *prevHdr = prev->widget->FindChild(IDParam("plane_top_menu_header"), 0);
	if (prevHdr != NULL && prevHdr->IsInherit(ui::Plane::TypeName())) {
		prevHdr->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		math::v4 curPos = prevHdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		curPos.set_x(0.0f);
		prevHdr->SetPos(curPos, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}

	ui::Widget *lvWidget = prev->widget->FindChild(IDParam("list_view_top_menu"), 0);
	if (lvWidget != NULL && lvWidget->IsInherit(ui::ListView::TypeName())) {
		lvWidget->m_hit_detect_mode = 0;
		lvWidget->m_hit_detect_b_mode = 0;
	}

	if (prev->closeButton != NULL)
		prev->closeButton->Show(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	if (prev->backButton != NULL)
		prev->backButton->Show(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
}

/* 0x810032DE */
void CompatMenuResetListItemsAlpha(ui::ListView *listView)
{
	if (listView == NULL)
		return;
	SceInt32 count = listView->GetCellNum(0);
	for (SceInt32 i = 0; i < count; ++i) {
		ui::Widget *item = listView->GetListItem(0, i);
		if (item != NULL)
			item->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8100332E */
SceBool CompatMenuIsPspQaRevealed(void)
{
	if (g_compatConfig.mode == 0)
		return g_compatQaRevealed == SCE_TRUE;
	return SCE_FALSE;
}

/* 0x8100335C */
void CompatMenuDimOtherListItems(SceInt32 activeIndex, ui::ListView *listView)
{
	if (listView == NULL)
		return;
	SceInt32 count = listView->GetCellNum(0);
	for (SceInt32 i = 0; i < count; ++i) {
		if (i == activeIndex)
			continue;
		ui::Widget *item = listView->GetListItem(0, i);
		if (item != NULL)
			item->SetMetaAlpha(0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8100348E */
const wchar_t *CompatGetPluginString(const IDParam &id)
{
	return g_compatPlugin->GetString(id);
}

/* 0x810034A4 */
SceInt32 CompatMenuInitState(void)
{
	g_compatMenuRoot = NULL;
	s_closingFlag = 0;
	return 0;
}

/* 0x810034BC */
SceInt32 CompatMenuOpen(const CompatDialogParam *param, CompatDialogDoneCallback callback)
{
	SceInt32 ret = 0;
	if (g_compatMenuRoot != NULL) {
		ret = COMPAT_DIALOG_ERROR_ALREADY_OPEN;
	} else {
		g_compatMenuRoot = new CompatMenuRoot(param, callback);
	}

	CompatPocketStationInit();

	if (g_compatPlugin != NULL && g_compatMenuRoot != NULL) {
		const wchar_t *title = g_compatPlugin->GetString(IDParam("msg_settings"));
		g_compatMenuRoot->SetupBackgroundAndHeader(title);
		g_compatMenuRoot->BuildTopMenu();
	}

	const CompatDialogParam *p = g_compatMenuRoot->m_param;
	SceInt32 mode = 0;
	if (p != NULL && p->config.mode >= 2 && p->config.mode <= 8)
		mode = p->config.mode;

	switch (mode) {
	case 2:
		CompatShowManualConfirmDialog();
		break;
	case 3:
		CompatShowErrorDialog(p != NULL ? p->config.errorCode : 0);
		break;
	case 4:
	case 5:
		CompatShowInfoDialog(mode);
		break;
	case 6:
		CompatShowNoticeConfirmDialog();
		break;
	case 7:
		CompatShowDisconnectDialog();
		break;
	case 8:
		CompatShowMessageDialog();
		break;
	default:
		break;
	}

	return ret;
}

/* 0x81003634 */
SceInt32 CompatMenuTerm(void)
{
	if (g_compatMenuRoot != NULL) {
		delete g_compatMenuRoot;
		g_compatMenuRoot = NULL;
	}
	CompatPocketStationTerm();
	return 0;
}

/* 0x81003662 */
SceUInt8 CompatMenuGetBilinearFilter(void)
{
	return g_compatSettings.bilinearFilter;
}
