#include <stddef.h>
#include <scetypes.h>
#include <framework.h>
#include <rtc/rtc.h>
#include <std/stdio.h>
#include <widget/core/environment.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_slidebar.h>
#include "manual.h"
#include "manual_ids.h"
#include "manual_input.h"
#include "manual_page_factory.h"
#include "manual_page_visualizer.h"
#include "manual_source.h"
#include "manual_viewer.h"
#include "media_detect.h"

extern "C" int sceAppMgrDestroyAppByAppId(SceUID appId);

using namespace paf;

#define MANUAL_CELL_WIDTH	960.0f
#define MANUAL_CELL_HEIGHT	544.0f
#define MANUAL_FADE_TIME	200.0f
#define MANUAL_BUTTON_FADE_TIME	300.0f
#define MANUAL_HOLD_MSEC	500
#define MANUAL_REPEAT_MSEC	300
#define MANUAL_REPEAT_RATE	750
#define MANUAL_HOLD_TIMER	(ui::Handler::CB_INTERVAL | 0xC8A)
#define MANUAL_HOLD_INTERVAL	750.0f
/* a page is not turned again by the button's repeat before this, in microseconds */
#define MANUAL_TURN_INTERVAL	750000
#define MANUAL_KEYCODE_LAYOUT	0x80

/* the events of the buttons, the list and the slider */
#define MANUAL_EV_BUTTON_RELEASE	0x10000006
#define MANUAL_EV_BUTTON_HOLD		0x10000007
#define MANUAL_EV_BUTTON_DECIDE		0x10000008
#define MANUAL_EV_LIST_SCROLL		0x10000001
#define MANUAL_EV_KEY			0x10003
#define MANUAL_EV_TAP			0x20004
#define MANUAL_EV_SLIDER_VALUE		0
#define MANUAL_EV_SLIDER_END		2
#define MANUAL_EV_SLIDER_DRAG		0x20001000

#define MANUAL_KEY_REPEAT		27

static bool s_firstSnap = true;

static const math::v4 s_textColor(0.8f, 0.8f, 0.8f, 1.0f);
static const math::v4 s_cellSize(MANUAL_CELL_WIDTH, MANUAL_CELL_HEIGHT, 0.0f, 0.0f);
static const IDParam s_listId("MANUAL_VIEWER");

/* how the list is laid out */
struct ManualListParam {
	math::v4 size;
	math::v4 pos;
	math::v4 color;
	math::v2 generateMargin;
	math::v2 viewMargin;
};

/* the page's widget the item shows */
#define MANUAL_CALL_PAGE(item, call)							\
	do {										\
		intrusive_ptr<ui::filelist::Visualizer> visualizer =			\
			ui::filelist::GetVisualizer(item);				\
		ManualPageVisualizer *page = visualizer.get() != NULL &&		\
			visualizer->IsInherit(ManualPageVisualizer::TypeName()) ?	\
			static_cast<ManualPageVisualizer *>(visualizer.get()) : NULL;	\
		if (page != NULL)							\
			page->call;							\
	} while (0)

ManualViewer::ManualViewer(ManualApp *app, int32_t pageNum)
	: m_app(app), m_pageNum(pageNum), m_layout(MANUAL_LAYOUT_SINGLE), m_list(NULL),
	  m_footerShown(false), m_page(0), m_lastTurnTime(0), m_sliderShown(false), m_ready(false)
{
	Plugin::RegistFactoryTable(g_factorySlideFileList.m_name, g_factorySlideFileList);

	static InitEventFunctionEntry2 s_events[] = {
		{ IDParam(MANUAL_ID_BUTTON_PREV), OnInitPrevButton, this },
		{ IDParam(MANUAL_ID_BUTTON_NEXT), OnInitNextButton, this },
		{ IDParam(MANUAL_ID_BUTTON_LAYOUT), OnInitLayoutButton, this },
		{ IDParam(MANUAL_ID_BUTTON_PAGE), OnInitPageButton, this },
		{ IDParam(static_cast<uint32_t>(0)), NULL, NULL },
	};

	Plugin::PageOpenParam param;
	param.event_handler_table = s_events;
	ui::Scene *page = app->m_plugin->PageOpen(IDParam(MANUAL_ID_PAGE_MAIN), param);
	if (page == NULL) {
		m_app->ShowError(MANUAL_ERROR_NOT_READY, MANUAL_EVENT_EXIT);
		return;
	}
	page->AddEventListener(MANUAL_EV_KEY, new ui::EventCBListener(OnPageKey, this), false);

	ui::BusyIndicator *busy = MANUAL_FIND_CHILD(page, ui::BusyIndicator, MANUAL_ID_BUSY);
	if (busy != NULL) {
		busy->ui::Widget::Show(new Timer(MANUAL_BUTTON_FADE_TIME), NULL, 0.0f);
		busy->Start();
	}

	if (m_app->IsGameCard()) {
		MediaDetectCreate(false);
		MediaDetectMgr *mgr = MediaDetectGetInstance();
		if (mgr != NULL)
			mgr->RegisterCallback(MEDIA_DETECT_EVENT_CARD_REMOVED, OnMediaEvent, this);
	}
}

ManualViewer::~ManualViewer()
{
	Plugin::RemoveFactoryTable(g_factorySlideFileList.m_name);
	if (m_padListener.get() != NULL) {
		inputdevice::DelInputListener(m_padListener);
		m_padListener.reset();
	}
	if (m_stickListener.get() != NULL) {
		inputdevice::DelInputListener(m_stickListener);
		m_stickListener.reset();
	}
	if (m_app->IsGameCard()) {
		MediaDetectMgr *mgr = MediaDetectGetInstance();
		if (mgr != NULL)
			mgr->UnregisterCallback(MEDIA_DETECT_EVENT_CARD_REMOVED, OnMediaEvent, this);
		MediaDetectDestroy();
	}
	m_app = NULL;
}

int32_t ManualViewer::Initialize()
{
	return 0;
}

void ManualViewer::ShowSlider(bool show)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;
	ui::Plane *plane = MANUAL_FIND_CHILD(page, ui::Plane, MANUAL_ID_SLIDER_PLANE);
	if (plane == NULL)
		return;
	ui::SlideBar *slider = MANUAL_FIND_CHILD(page, ui::SlideBar, MANUAL_ID_SLIDER);
	if (slider == NULL)
		return;
	ui::Widget *label = slider->GetLabelWidget((ui::SlideBar::LabelId)0);
	if (label == NULL)
		return;

	plane->m_pre_dispatch = true;
	plane->EnableFocusEvent(false);
	if (show) {
		plane->SetParent(plane->m_parent, NULL, 6);
		plane->SetMetaAlpha(1.0f, new Timer(MANUAL_FADE_TIME), ui::Widget::ANIM_META_ALPHA, 0,
				    0.0f, OnSliderShownCB, this);
		label->SetMetaAlpha(1.0f, new Timer(MANUAL_FADE_TIME), ui::Widget::ANIM_META_ALPHA, 0,
				    0.0f, NULL, NULL);
	} else {
		plane->SetMetaAlpha(0.0f, new Timer(MANUAL_FADE_TIME), ui::Widget::ANIM_META_ALPHA, 0,
				    0.0f, OnSliderHiddenCB, this);
		label->SetMetaAlpha(0.0f, new Timer(MANUAL_FADE_TIME), ui::Widget::ANIM_META_ALPHA, 0,
				    0.0f, NULL, NULL);
	}
	m_sliderShown = show;
}

/* the buttons at the first and the last page hidden, the focus' ways between the others set */
void ManualViewer::UpdateButtons()
{
	ui::listview::ListPos pos = m_list->GetCurrentPos();

	if (m_app == NULL || m_app->m_source == NULL)
		return;
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;

	float time = 0.0f;
	if (m_footerShown)
		time = MANUAL_BUTTON_FADE_TIME;

	ui::Button *prev = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PREV);
	if (prev != NULL) {
		ui::Button *pageButton = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PAGE);

		if (pos.m_cell == 0) {
			prev->Hide(time, 0.0f);
			if (pageButton != NULL) {
				pageButton->SetFocusDirection(2, IDParam(MANUAL_ID_BUTTON_PAGE));
				pageButton->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
			}
		} else {
			ManualShowWidget(prev, time);
			if (pageButton != NULL)
				pageButton->SetFocusDirection(2, IDParam(MANUAL_ID_BUTTON_PREV));
		}
	}

	ui::Button *next = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_NEXT);
	if (next != NULL) {
		ui::Button *layout = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_LAYOUT);

		if (pos.m_cell == (int32_t)m_pageNum - 1) {
			next->Hide(time, 0.0f);
			if (layout != NULL)
				layout->SetFocusDirection(3, IDParam(MANUAL_ID_BUTTON_LAYOUT));
			ui::Button *pageButton =
				MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PAGE);
			if (pageButton != NULL)
				pageButton->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
		} else {
			ManualShowWidget(next, time);
			if (layout != NULL)
				layout->SetFocusDirection(3, IDParam(MANUAL_ID_BUTTON_NEXT));
		}
	}

	ui::Button *pageButton = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PAGE);
	if (pageButton != NULL && m_pageNum == 1)
		pageButton->Disable(false);
}

/* the footer shown when it is hidden and hidden when it is shown */
void ManualViewer::ShowFooter(bool transition)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;

	ui::Plane *footer = MANUAL_FIND_CHILD(page, ui::Plane, MANUAL_ID_FOOTER);
	if (footer != NULL) {
		footer->m_pre_dispatch = true;
		footer->EnableFocusEvent(false);
		if (m_footerShown) {
			if (transition)
				ScePafWidget_F1176ACC(footer, common::transition::Type_SlideFromBottom2,
						      0.0f, OnFooterHidden, this);
			else
				footer->SetMetaAlpha(0.0f, new Timer(MANUAL_FADE_TIME),
						     ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		} else {
			footer->SetParent(footer->m_parent, NULL, 6);
			if (transition)
				ScePafWidget_44B22ACA(footer, common::transition::Type_SlideFromBottom2,
						      0.0f, OnFooterShownCB, this);
			else
				footer->SetMetaAlpha(1.0f, new Timer(MANUAL_FADE_TIME),
						     ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
						     OnFooterFadeInCB, this);
		}
		m_footerShown = !m_footerShown;
	}
	UpdateButtons();
}

void ManualViewer::EnablePageFocus(bool enable)
{
	m_list->EnableFocusEvent(enable);
	for (uint32_t i = 0; i < m_list->GetGeneratedNum(); i++) {
		SlideFileList *list = m_list;
		ui::listview::ListPos pos = list->GetGeneratedPos(i);
		ui::ListItem *item = list->GetListItem(pos.m_segment, pos.m_cell);

		if (item != NULL)
			MANUAL_CALL_PAGE(item, EnableScrollFocus(enable));
	}
}

/* where the list stops: the middle of each cell, or between the two shown */
void ManualViewer::SetSnapPoints(int32_t layout, SlideFileList *list, uint32_t pageNum)
{
	switch (layout) {
	case MANUAL_LAYOUT_SINGLE:
	{
		float width = list->GetCellSizeDefault(0).extract_x();
		float pos = width * 0.5f;

		if (s_firstSnap) {
			for (uint32_t i = 0; i < pageNum; i++) {
				list->AddSnapPoint(ui::ScrollViewSnapPoint(math::v2(pos, 0.0f)));
				pos += width;
			}
		} else {
			for (uint32_t i = 0; i < pageNum; i++) {
				list->UpdateSnapPoint(i, ui::ScrollViewSnapPoint(math::v2(pos, 0.0f)));
				pos += width;
			}
		}
		break;
	}
	case MANUAL_LAYOUT_DOUBLE:
	{
		float width = list->GetCellSizeDefault(0).extract_x();
		float pos = width;

		for (uint32_t i = 0; i < pageNum; i++) {
			list->UpdateSnapPoint(i, ui::ScrollViewSnapPoint(math::v2(pos, 0.0f)));
			pos += width;
		}
		break;
	}
	}
	s_firstSnap = false;
}

intrusive_ptr<ui::filelist::SegmentSource> ManualViewer::CreateSegmentSource()
{
	if (m_app->m_plugin == NULL)
		return intrusive_ptr<ui::filelist::SegmentSource>();

	intrusive_ptr<filelist::BasicSegmentSource> source(new filelist::BasicSegmentSource());
	ManualPageFactory::Param param(m_app->m_plugin, s_cellSize, m_app);
	common::SharedPtr<ManualPageFactory> factory(new ManualPageFactory(param));
	intrusive_ptr<filelist::NullCellSource> cells(
		new filelist::NullCellSource(factory, m_pageNum));
	source->InsertSegment(0, intrusive_ptr<ui::filelist::CellSource>(cells.get()),
			      ui::filelist::SegmentListAccessor::OptionParam(
				      ui::ListView::LAYOUT_TYPE_LIST, NULL, false, true));
	return intrusive_ptr<ui::filelist::SegmentSource>(source.get());
}

math::v2 ManualViewer::GetGenerateMargin(const int32_t &layout)
{
	math::v2 margin(0.0f, 0.0f);

	switch (layout) {
	case MANUAL_LAYOUT_SINGLE:
		margin = math::v2(s_cellSize.extract_x(), s_cellSize.extract_x());
		break;
	case MANUAL_LAYOUT_DOUBLE:
		margin = math::v2(s_cellSize.extract_x() * 0.5f, s_cellSize.extract_x() * 0.5f);
		break;
	}
	return margin;
}

math::v2 ManualViewer::GetViewMargin(const int32_t &layout)
{
	math::v2 margin(0.0f, 0.0f);

	switch (layout) {
	case MANUAL_LAYOUT_SINGLE:
		margin = math::v2(0.0f, 0.0f);
		break;
	case MANUAL_LAYOUT_DOUBLE:
		margin = math::v2(0.0f, s_cellSize.extract_x() * 0.5f);
		break;
	}
	return margin;
}

SlideFileList *ManualViewer::CreateList(ui::Widget *parent, const IDParam &id)
{
	if (parent == NULL || m_app->m_plugin == NULL)
		return NULL;

	ManualListParam param;

	param.size = s_cellSize;
	param.pos = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	param.color = math::v4(0.0f, 0.0f, 0.0f, 1.0f);
	param.viewMargin = GetViewMargin(m_layout);
	param.generateMargin = GetGenerateMargin(m_layout);

	SlideFileList *list = static_cast<SlideFileList *>(m_app->m_plugin->CreateWidgetWithStyleType(
		parent, "slide_file_list", id, "style_file_list", IDParam(static_cast<uint32_t>(0))));
	if (list == NULL)
		return NULL;

	list->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	list->SetAlign(0, 0, 0, NULL);
	list->SetSize(param.size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	list->SetPos(param.pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	list->SetColor(param.color, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	list->m_clip_children = false;
	list->SetScrollType(ui::ListView::SCROLL_TYPE_HORIZONTAL);
	list->m_snap_mode = ui::ListView::SNAP_MODE_PAGE;
	list->SetMoveDirection(1);
	list->ScePafWidget_5B94F2B4(param.viewMargin, NULL);
	list->SetGenerateMargin(param.generateMargin);
	list->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	list->SetVerticalScrollBar(NULL);
	list->SetHorizontalScrollBar(NULL);
	list->SetScrollBarController(NULL);
	return list;
}

int32_t ManualViewer::Open(ui::Widget *page, int32_t startPage)
{
	if (page == NULL)
		return MANUAL_ERROR_NOT_READY;

	m_list = CreateList(page, s_listId);
	if (m_list == NULL)
		return MANUAL_ERROR_NOT_READY;

	intrusive_ptr<ui::filelist::SegmentSource> source = CreateSegmentSource();
	if (source.get() == NULL)
		return MANUAL_ERROR_NOT_READY;

	int32_t cell = startPage - 1;

	m_list->BlockSync();
	m_list->SetSegmentSource(source);
	m_list->ScePafWidget_69860A6F();
	for (uint32_t i = 0; i < m_list->GetSegmentNum(); i++) {
		math::v4 size = s_cellSize;
		m_list->SetCellSizeDefault(i, size);
	}
	m_list->UnblockSync();

	m_list->AddEventListener(ui::Handler::CB_STATE_READY,
				 new ui::EventCBListener(OnListReady, this), false);
	m_list->AddEventListener(MANUAL_EV_LIST_SCROLL,
				 new ui::EventCBListener(OnListScrolled, this), false);
	m_list->EnableEvent(0xFFF0);
	m_list->SetGestureMask(m_list->m_touch_gesture_mask | 1, true);
	m_list->AddEventListener(MANUAL_EV_TAP, new ui::EventCBListener(OnListTap, this), true);
	SetSnapPoints(m_layout, m_list, m_pageNum);
	m_list->SetFocus(0, cell, ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
	EnablePageFocus(false);
	ShowFooter(true);
	ShowSlider(false);

	ui::SlideBar *slider = MANUAL_FIND_CHILD(page, ui::SlideBar, MANUAL_ID_SLIDER);
	if (slider != NULL) {
		slider->SetMaxValue(m_pageNum - 1);
		slider->SetValue(cell, false);
		slider->SetFocusDirection(0, IDParam(MANUAL_ID_SLIDER));
		slider->AddEventListener(MANUAL_EV_SLIDER_VALUE,
					 new ui::EventCBListener(OnSliderChangedCB, this), false);
		slider->AddEventListener(MANUAL_EV_SLIDER_DRAG,
					 new ui::EventCBListener(OnSliderDraggedCB, this), false);
		slider->AddEventListener(MANUAL_EV_SLIDER_END,
					 new ui::EventCBListener(OnSliderEnd, this), false);
	}
	return 0;
}

int32_t ManualViewer::SetLayout(int32_t layout)
{
	math::v4 size;

	switch (layout) {
	case MANUAL_LAYOUT_SINGLE:
		size = s_cellSize;
		break;
	case MANUAL_LAYOUT_DOUBLE:
		size = math::v4(s_cellSize.extract_x() * 0.5f, s_cellSize.extract_y(), 0.0f, 0.0f);
		break;
	}

	math::v2 viewMargin = GetViewMargin(layout);
	math::v2 generateMargin = GetGenerateMargin(layout);

	m_layout = layout;
	m_list->SetCellSizeDefault(0, size);
	m_list->SetGenerateMargin(generateMargin);
	m_list->ScePafWidget_5B94F2B4(viewMargin, NULL);
	for (uint32_t i = 0; i < m_list->GetGeneratedNum(); i++) {
		SlideFileList *list = m_list;
		ui::listview::ListPos pos = list->GetGeneratedPos(i);
		ui::ListItem *item = list->GetListItem(pos.m_segment, pos.m_cell);

		if (item != NULL)
			MANUAL_CALL_PAGE(item, SetCellSize(size));
	}
	SetSnapPoints(layout, m_list, m_pageNum);
	m_list->SetFocus(0, m_page - 1, ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
	return 0;
}

void ManualViewer::SetPage(int32_t number)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;

	ui::Button *button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PAGE);
	if (button != NULL) {
		wchar_t text[12];

		sce_paf_swprintf(text, 12, L"%d / %d", number, m_pageNum);
		button->SetString(wstring(text));
	}
	m_page = number;
	m_app->SaveHistory();
}

void ManualViewer::ScrollRight()
{
	ui::ListItem *item = m_list->GetCurrentItem();

	if (item != NULL)
		MANUAL_CALL_PAGE(item, ScrollRight());
}

void ManualViewer::ScrollLeft()
{
	ui::ListItem *item = m_list->GetCurrentItem();

	if (item != NULL)
		MANUAL_CALL_PAGE(item, ScrollLeft());
}

void ManualViewer::ScrollUp()
{
	ui::ListItem *item = m_list->GetCurrentItem();

	if (item != NULL)
		MANUAL_CALL_PAGE(item, ScrollUp());
}

void ManualViewer::ScrollDown()
{
	ui::ListItem *item = m_list->GetCurrentItem();

	if (item != NULL)
		MANUAL_CALL_PAGE(item, ScrollDown());
}

void ManualViewer::ZoomIn()
{
	ui::ListItem *item = m_list->GetCurrentItem();

	if (item != NULL)
		MANUAL_CALL_PAGE(item, ZoomIn());
}

void ManualViewer::ZoomOut()
{
	ui::ListItem *item = m_list->GetCurrentItem();

	if (item != NULL)
		MANUAL_CALL_PAGE(item, ZoomOut());
}

void ManualViewer::RemoveInputListeners()
{
	if (m_padListener.get() != NULL) {
		inputdevice::DelInputListener(m_padListener);
		m_padListener.reset();
	}
	if (m_stickListener.get() != NULL) {
		inputdevice::DelInputListener(m_stickListener);
		m_stickListener.reset();
	}
}

void ManualViewer::OnInitPrevButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Button *button = static_cast<ui::Button *>(self);

	button->AddEventListener(MANUAL_EV_BUTTON_DECIDE, new ui::EventCBListener(OnPrev, userdata),
				 false);
	button->AddEventListener(MANUAL_EV_BUTTON_HOLD, new ui::EventCBListener(OnPrevHold, userdata),
				 false);
	button->AddEventListener(MANUAL_EV_BUTTON_RELEASE,
				 new ui::EventCBListener(OnPrevRelease, userdata), false);
	button->EnableLongPress(MANUAL_HOLD_MSEC, true);
	button->EnableRepeat(MANUAL_REPEAT_MSEC, MANUAL_REPEAT_RATE);
	button->SetFocusDirection(3, IDParam(MANUAL_ID_BUTTON_PAGE));
	button->SetFocusDirection(0, IDParam(MANUAL_ID_BUTTON_PREV));
	button->SetFocusDirection(2, IDParam(MANUAL_ID_BUTTON_PREV));
	button->m_focus_in_group = false;
}

void ManualViewer::OnInitNextButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Button *button = static_cast<ui::Button *>(self);

	button->AddEventListener(MANUAL_EV_BUTTON_DECIDE, new ui::EventCBListener(OnNext, userdata),
				 false);
	button->AddEventListener(MANUAL_EV_BUTTON_HOLD, new ui::EventCBListener(OnNextHold, userdata),
				 false);
	button->AddEventListener(MANUAL_EV_BUTTON_RELEASE,
				 new ui::EventCBListener(OnNextRelease, userdata), false);
	button->EnableLongPress(MANUAL_HOLD_MSEC, true);
	button->EnableRepeat(MANUAL_REPEAT_MSEC, MANUAL_REPEAT_RATE);
	button->SetFocusDirection(2, IDParam(MANUAL_ID_BUTTON_LAYOUT));
	button->SetFocusDirection(0, IDParam(MANUAL_ID_BUTTON_NEXT));
	button->SetFocusDirection(3, IDParam(MANUAL_ID_BUTTON_NEXT));
	button->m_focus_in_group = false;
}

void ManualViewer::OnInitLayoutButton(int32_t type, ui::Handler *self, ui::Event *e,
				      void *userdata)
{
	ui::Button *button = static_cast<ui::Button *>(self);

	button->AddEventListener(MANUAL_EV_BUTTON_DECIDE,
				 new ui::EventCBListener(OnLayoutButton, userdata), false);
	button->SetFocusDirection(3, IDParam(MANUAL_ID_BUTTON_NEXT));
	button->SetFocusDirection(2, IDParam(MANUAL_ID_BUTTON_PAGE));
	button->SetFocusDirection(0, IDParam(MANUAL_ID_BUTTON_LAYOUT));
	ScePafWidget_21125870(button, MANUAL_KEYCODE_LAYOUT);
	button->m_keycode_capture = true;
	button->m_focus_in_group = false;
}

void ManualViewer::OnInitPageButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::Button *button = static_cast<ui::Button *>(self);

	button->AddEventListener(MANUAL_EV_BUTTON_DECIDE,
				 new ui::EventCBListener(OnPageButton, userdata), false);
	button->SetFocusDirection(3, IDParam(MANUAL_ID_BUTTON_LAYOUT));
	button->SetFocusDirection(2, IDParam(MANUAL_ID_BUTTON_PREV));
	button->SetFocusDirection(0, IDParam(MANUAL_ID_BUTTON_PAGE));
	ScePafWidget_EC6175D6(button, true);
}

void ManualViewer::CancelPageJobs()
{
	if (m_list == NULL)
		return;
	for (uint32_t i = 0; i < m_list->GetGeneratedNum(); i++) {
		SlideFileList *list = m_list;
		ui::listview::ListPos pos = list->GetGeneratedPos(i);
		ui::ListItem *item = list->GetListItem(pos.m_segment, pos.m_cell);

		if (item != NULL)
			MANUAL_CALL_PAGE(item, CancelJobs());
	}
}

/* the card taken out: the application ends */
void ManualViewer::OnMediaEvent(int event, void *arg, int reserved, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (event == MEDIA_DETECT_EVENT_CARD_REMOVED) {
		if (viewer != NULL) {
			if (viewer->m_list != NULL)
				viewer->m_list->BlockSync();
			viewer->CancelPageJobs();
		}
		sceAppMgrDestroyAppByAppId(-2);
	}
}

void ManualViewer::OnSliderChanged(int32_t type, ui::Handler *self, ui::Event *e)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;
	ui::SlideBar *slider = MANUAL_FIND_CHILD(page, ui::SlideBar, MANUAL_ID_SLIDER);
	if (slider == NULL)
		return;

	int32_t value = slider->m_value;
	if (m_pageNum >= (uint32_t)(value + 1)) {
		SetPage(value + 1);
		m_list->SetFocus(0, value, ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
	}
}

void ManualViewer::OnSliderDragged(int32_t type, ui::Handler *self, ui::Event *e)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;
	ui::SlideBar *slider = MANUAL_FIND_CHILD(page, ui::SlideBar, MANUAL_ID_SLIDER);
	if (slider == NULL)
		return;
	ui::Widget *label = slider->GetLabelWidget((ui::SlideBar::LabelId)0);
	if (label == NULL)
		return;

	int32_t value = slider->m_value;
	if (m_app->m_source != NULL && m_pageNum >= (uint32_t)(value + 1)) {
		wchar_t text[12];

		sce_paf_swprintf(text, 12, L"%d / %d", value + 1, m_pageNum);
		label->SetString(wstring(text));
	}
}

void ManualViewer::OnFooterShown(int32_t type, ui::Handler *self, ui::Event *e)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;

	ui::Button *button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PAGE);
	if (button != NULL) {
		if (button->IsButtonEnabled()) {
			button->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
		} else {
			ui::Button *layout =
				MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_LAYOUT);
			if (layout != NULL)
				layout->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
		}
	}
	EnablePageFocus(false);
}

void ManualViewer::OnFooterFadeIn(Timer *timer, ui::AnimListener *listener, void *widget,
				  void *userdata, void *opt)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;

	ui::Button *button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PAGE);
	if (button != NULL) {
		if (button->IsButtonEnabled()) {
			button->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
		} else {
			ui::Button *layout =
				MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_LAYOUT);
			if (layout != NULL)
				layout->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
		}
	}
	EnablePageFocus(false);
}

void ManualViewer::OnSliderShown(Timer *timer, ui::AnimListener *listener, void *widget,
				 void *userdata, void *opt)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;

	ui::SlideBar *slider = MANUAL_FIND_CHILD(page, ui::SlideBar, MANUAL_ID_SLIDER);
	if (slider != NULL) {
		slider->ui::Widget::Show(NULL, NULL, 0.0f);
		slider->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
	}
	EnablePageFocus(false);
}

void ManualViewer::OnSliderHidden(Timer *timer, ui::AnimListener *listener, void *widget,
				  void *userdata, void *opt)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;

	ui::SlideBar *slider = MANUAL_FIND_CHILD(page, ui::SlideBar, MANUAL_ID_SLIDER);
	if (slider != NULL)
		slider->Hide(0.0f, 0.0f);
}

void ManualViewer::UpdateSlider()
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page != NULL) {
		ui::Plane *plane = MANUAL_FIND_CHILD(page, ui::Plane, MANUAL_ID_SLIDER_PLANE);
		if (plane != NULL) {
			ui::SlideBar *slider = MANUAL_FIND_CHILD(page, ui::SlideBar, MANUAL_ID_SLIDER);
			if (slider != NULL)
				slider->SetValue(m_list->GetCurrentPos().m_cell, false);
		}
	}
}

void ManualViewer::OnPrev(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer == NULL)
		return;
	Framework *framework = Framework::Instance();
	if (framework != NULL && !framework->GetEnvironmentInstance()->m_focus_enabled &&
	    viewer->m_sliderShown)
		return;

	viewer->m_list->ScePafWidget_AD706F2A(math::v2(-1.0f, 0.0f), NULL);
	rtc::GetCurrentTick(&viewer->m_lastTurnTime);
	viewer->UpdateSlider();
}

void ManualViewer::OnPrevHold(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	ui::Scene *page = viewer->m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;
	ui::Button *button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PREV);
	if (button == NULL)
		return;

	viewer->m_list->ScePafWidget_AD706F2A(math::v2(-1.0f, 0.0f), NULL);
	button->SetTimerListener(MANUAL_HOLD_TIMER, MANUAL_HOLD_INTERVAL,
				 new ui::EventCBListener(OnPrev, viewer));
}

void ManualViewer::OnPrevRelease(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	ui::Scene *page = viewer->m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;
	ui::Button *button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PREV);
	if (button != NULL)
		button->KillTimer(MANUAL_HOLD_TIMER);
}

void ManualViewer::OnNext(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer == NULL)
		return;
	Framework *framework = Framework::Instance();
	if (framework != NULL && !framework->GetEnvironmentInstance()->m_focus_enabled &&
	    viewer->m_sliderShown)
		return;

	viewer->m_list->ScePafWidget_AD706F2A(math::v2(1.0f, 0.0f), NULL);
	rtc::GetCurrentTick(&viewer->m_lastTurnTime);
	viewer->UpdateSlider();
}

void ManualViewer::OnNextHold(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	ui::Scene *page = viewer->m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;
	ui::Button *button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_NEXT);
	if (button == NULL)
		return;

	viewer->m_list->ScePafWidget_AD706F2A(math::v2(1.0f, 0.0f), NULL);
	button->SetTimerListener(MANUAL_HOLD_TIMER, MANUAL_HOLD_INTERVAL,
				 new ui::EventCBListener(OnNext, viewer));
}

void ManualViewer::OnNextRelease(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	ui::Scene *page = viewer->m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;
	ui::Button *button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_NEXT);
	if (button != NULL)
		button->KillTimer(MANUAL_HOLD_TIMER);
}

void ManualViewer::OnLayoutButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer != NULL && viewer->m_ready && !viewer->m_sliderShown)
		viewer->SetLayout(viewer->m_layout == MANUAL_LAYOUT_SINGLE ? MANUAL_LAYOUT_DOUBLE :
									     MANUAL_LAYOUT_SINGLE);
}

/* the page turned while the focus rests on a button and its key is held */
void ManualViewer::OnPageKey(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer == NULL)
		return;
	ui::Scene *page = viewer->m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;
	if ((e->GetDetail() & 0xFF) != MANUAL_KEY_REPEAT)
		return;

	SceUInt64 time;
	rtc::GetCurrentTick(&time);

	ui::Button *prev = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PREV);
	if (prev != NULL && prev->m_cursor_on &&
	    time - viewer->m_lastTurnTime > MANUAL_TURN_INTERVAL) {
		viewer->m_list->ScePafWidget_AD706F2A(math::v2(-1.0f, 0.0f), NULL);
		viewer->m_lastTurnTime = time;
	}
	ui::Button *next = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_NEXT);
	if (next != NULL && next->m_cursor_on &&
	    time - viewer->m_lastTurnTime > MANUAL_TURN_INTERVAL) {
		viewer->m_list->ScePafWidget_AD706F2A(math::v2(1.0f, 0.0f), NULL);
		viewer->m_lastTurnTime = time;
	}
}

void ManualViewer::OnPageButton(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer != NULL) {
		viewer->ShowSlider(true);
		viewer->ShowFooter(false);
	}
}

void ManualViewer::OnListReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer == NULL)
		return;
	ui::Scene *page = viewer->m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return;

	Framework *framework = Framework::Instance();
	bool focusEnabled = framework != NULL ?
		framework->GetEnvironmentInstance()->m_focus_enabled : true;

	viewer->m_padListener = common::SharedPtr<inputdevice::InputListener>(
		new ManualPadListener(viewer, focusEnabled));
	inputdevice::AddInputListener(viewer->m_padListener);

	framework = Framework::Instance();
	if (framework != NULL) {
		viewer->m_stickListener = common::SharedPtr<inputdevice::InputListener>(
			new ManualStickListener(framework->GetEnvironmentInstance(), viewer,
						focusEnabled));
		inputdevice::AddInputListener(viewer->m_stickListener);
	}

	ui::BusyIndicator *busy = MANUAL_FIND_CHILD(page, ui::BusyIndicator, MANUAL_ID_BUSY);
	if (busy != NULL) {
		busy->Stop();
		busy->Hide(MANUAL_BUTTON_FADE_TIME, 0.0f);
		viewer->m_ready = true;
	}
}

bool ManualViewer::IsButtonFocused()
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(MANUAL_ID_PAGE_MAIN));
	if (page == NULL)
		return false;

	ui::Button *button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PREV);
	if (button != NULL && button->m_cursor_on)
		return true;
	button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_NEXT);
	if (button != NULL && button->m_cursor_on)
		return true;
	button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_LAYOUT);
	if (button != NULL && button->m_cursor_on)
		return true;
	button = MANUAL_FIND_CHILD(page, ui::Button, MANUAL_ID_BUTTON_PAGE);
	if (button != NULL && button->m_cursor_on)
		return true;
	return false;
}

void ManualViewer::OnListScrolled(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer == NULL || viewer->m_app == NULL || viewer->m_app->m_source == NULL)
		return;

	int32_t number = viewer->m_list->GetCurrentPos().m_cell + 1;
	if (viewer->m_page == number)
		return;

	viewer->SetPage(number);
	if (viewer->m_footerShown)
		viewer->UpdateButtons();
	viewer->UpdateSlider();
	if (!viewer->IsButtonFocused()) {
		ui::ListItem *item = viewer->m_list->GetCurrentItem();

		if (item != NULL)
			MANUAL_CALL_PAGE(item, SetScrollFocus());
	}
	if (viewer->m_sliderShown) {
		viewer->ShowFooter(false);
		viewer->ShowSlider(false);
	}
}

void ManualViewer::OnListTap(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	viewer->ShowFooter(!viewer->m_sliderShown);
	if (viewer->m_sliderShown)
		viewer->ShowSlider(false);
}

void ManualViewer::OnSliderChangedCB(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer != NULL)
		viewer->OnSliderChanged(type, self, e);
}

void ManualViewer::OnSliderDraggedCB(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer != NULL)
		viewer->OnSliderDragged(type, self, e);
}

void ManualViewer::OnSliderEnd(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer != NULL && e->m_data[0] == 0) {
		viewer->ShowFooter(false);
		viewer->ShowSlider(false);
	}
}

void ManualViewer::OnFooterShownCB(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer != NULL)
		viewer->OnFooterShown(type, self, e);
}

void ManualViewer::OnFooterHidden(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer != NULL) {
		viewer->EnablePageFocus(true);

		ui::ListItem *item = viewer->m_list->GetCurrentItem();
		if (item != NULL)
			MANUAL_CALL_PAGE(item, SetScrollFocus());
	}
}

void ManualViewer::OnFooterFadeInCB(Timer *timer, ui::AnimListener *listener, void *widget,
				    void *userdata, void *opt)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer != NULL)
		viewer->OnFooterFadeIn(timer, listener, widget, userdata, opt);
}

void ManualViewer::OnSliderShownCB(Timer *timer, ui::AnimListener *listener, void *widget,
				   void *userdata, void *opt)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer != NULL)
		viewer->OnSliderShown(timer, listener, widget, userdata, opt);
}

void ManualViewer::OnSliderHiddenCB(Timer *timer, ui::AnimListener *listener, void *widget,
				    void *userdata, void *opt)
{
	ManualViewer *viewer = static_cast<ManualViewer *>(userdata);

	if (viewer != NULL)
		viewer->OnSliderHidden(timer, listener, widget, userdata, opt);
}
