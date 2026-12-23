#include <framework.h>
#include <plugin.h>
#include <std/stdio.h>
#include <widget/w_list_item.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_bar.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include "manual.h"
#include "manual_ids.h"
#include "manual_image_job.h"
#include "manual_page_visualizer.h"
#include "manual_source.h"
#include "manual_viewer.h"
#include "slide_file_list.h"

using namespace paf;

/* the item's timer: it puts back a page that left the screen */
#define MANUAL_PAGE_TIMER		(ui::Handler::CB_INTERVAL | 0xA000)
#define MANUAL_PAGE_TIMER_INTERVAL	16.6667f

/* the touch events of a page */
#define MANUAL_EV_TAP			0x20004
#define MANUAL_EV_DOUBLE_TAP		0x20005
#define MANUAL_EV_PINCH_BEGIN		0x20013
#define MANUAL_EV_PINCH			0x20014
#define MANUAL_EV_PINCH_END		0x20015
#define MANUAL_EV_TEXT_READY		0x100004

#define MANUAL_PAGE_TOUCH_EVENTS	0xFFF0
#define MANUAL_PAGE_GESTURES		0x32
#define MANUAL_PAGE_DRAG_MODE		0x110
#define MANUAL_PAGE_PINCH_MODE		0x200

/* a touch's last event: released, or taken away */
#define MANUAL_TOUCH_RELEASED		0x42
#define MANUAL_TOUCH_CANCELED		0x47

#define MANUAL_ZOOM_MAX			3.0f
#define MANUAL_ZOOM_TEXT_MAX		2.99f
#define MANUAL_ZOOM_IN_STEP		1.02f
#define MANUAL_ZOOM_OUT_STEP		0.98f
#define MANUAL_ZOOM_TIME		300.0f

#define MANUAL_PAGE_WIDTH		960.0f
#define MANUAL_PAGE_HEIGHT		544.0f
#define MANUAL_HALF_PAGE_WIDTH		480.0f

#define MANUAL_WARNING_FONT_SIZE	27.0f
#define MANUAL_WARNING_FONT_SIZE_HALF	8.1f
#define MANUAL_NUMBER_FONT_SIZE		72.0f
#define MANUAL_NUMBER_FONT_SIZE_HALF	36.0f
#define MANUAL_NUMBER_FADE_TIME		200.0f

static const char s_manualVisualizerTypeName[] = "gui_manual_visualizer";

/* the first page shown was faded in */
static bool s_firstShown = false;

/* a touch of the environment, taken by its port and ID */
static inline ui::TouchInfo *GetTouchInfo(ui::Environment *env, uint32_t port, uint32_t id)
{
	ui::TouchInfo *touch = &env->m_touch_state[port][id];

	touch->m_port = port;
	touch->m_id = id;
	return touch;
}

/* the smallest and the largest size a pinch gives the widget */
static inline math::v4 GetPinchLimitMin(ui::Widget *widget)
{
	if (widget->m_pinch_limit == NULL)
		return math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	return math::v4(widget->m_pinch_limit[0].x, widget->m_pinch_limit[0].y,
			widget->m_pinch_limit[0].z, 0.0f);
}

static inline math::v4 GetPinchLimitMax(ui::Widget *widget)
{
	if (widget->m_pinch_limit == NULL)
		return math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	return math::v4(widget->m_pinch_limit[1].x, widget->m_pinch_limit[1].y,
			widget->m_pinch_limit[1].z, 0.0f);
}

static inline math::v2 XY(const math::v4 &v)
{
	return math::v2(v.getImpl().getXY());
}

static inline bool IsSamePos(math::v2 a, math::v2 b)
{
	return ((a.getImpl().getX() == b.getImpl().getX()) &
		(a.getImpl().getY() == b.getImpl().getY())).getAsBool();
}

inline bool ManualPageVisualizer::IsWarningPage() const
{
	return m_app != NULL && m_index == 0 && m_app->HasWarningPage();
}

bool ManualPageVisualizer::IsInherit(const char *type) const
{
	if (type == s_manualVisualizerTypeName)
		return true;
	return BasicVisualizer::IsInherit(type);
}

const char *ManualPageVisualizer::GetTypeName() const
{
	return s_manualVisualizerTypeName;
}

const char *ManualPageVisualizer::TypeName()
{
	return s_manualVisualizerTypeName;
}

void ManualPageVisualizer::StartTimer()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	item->KillTimer(MANUAL_PAGE_TIMER);
	item->SetTimerListener(MANUAL_PAGE_TIMER, MANUAL_PAGE_TIMER_INTERVAL,
			       new ui::EventCBListener(OnTimerCB, this));
}

/* the page's image made to take the taps, the drags and the pinches */
void ManualPageVisualizer::EnableZoom()
{
	if (m_zoomEnabled)
		return;
	ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (image != NULL) {
		image->EnableEvent(MANUAL_PAGE_TOUCH_EVENTS);
		image->SetGestureMask(image->m_touch_gesture_mask | MANUAL_PAGE_GESTURES, true);
		image->SetDragMode(MANUAL_PAGE_DRAG_MODE);
		image->SetPinchMode(MANUAL_PAGE_PINCH_MODE);
		image->SetDragLimitMin(math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		image->SetDragLimitMax(math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		image->AddEventListener(MANUAL_EV_TAP, new ui::EventCBListener(OnTapCB, this), true);
		image->AddEventListener(MANUAL_EV_DOUBLE_TAP,
					new ui::EventCBListener(OnDoubleTapCB, this), true);
		if (IsWarningPage()) {
			image->AddEventListener(MANUAL_EV_PINCH_BEGIN,
						new ui::EventCBListener(OnPinchBeginCB, this), false);
			image->AddEventListener(MANUAL_EV_PINCH,
						new ui::EventCBListener(OnPinchCB, this), false);
			image->AddEventListener(MANUAL_EV_PINCH_END,
						new ui::EventCBListener(OnPinchEndCB, this), false);
		}
		image->EnableFocusEvent(false);
	}
	m_zoomEnabled = true;
}

/* the page zooms from the size to three times it; touches count around it too */
void ManualPageVisualizer::SetZoomLimits(const math::v4 &size)
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::Text *text = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
	if (text != NULL) {
		math::v4 minSize = size;
		math::v4 maxSize = size * MANUAL_ZOOM_MAX;

		text->SetPinchLimitMin(minSize);
		text->SetPinchLimitMax(maxSize);
		text->SetHitBox(3, GetPinchLimitMax(text) + *item->GetSize(0) * 2.0f,
				math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (image != NULL) {
		math::v4 minSize = size;
		math::v4 maxSize = size * MANUAL_ZOOM_MAX;

		image->SetPinchLimitMin(minSize);
		image->SetPinchLimitMax(maxSize);
		image->SetHitBox(3, GetPinchLimitMax(image) + *item->GetSize(0) * 2.0f,
				 math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}
}

void ManualPageVisualizer::LoadImage(const IDParam &id, const string &path,
				     graph::SurfacePool *pool,
				     const graph::Surface::LoadOption *option, int32_t status)
{
	if (m_listItem == NULL)
		return;
	ui::Widget *widget = m_listItem->FindChild(id, 0);
	if (widget == NULL)
		return;

	common::SharedPtr<job::JobItem> job(
		new NgpImageJob(this, widget, path, pool != NULL ? pool : m_surfacePool, option,
				status));
	m_jobSlots.Enqueue(m_jobSlots.FreeIndex(),
			   ui::filelist::Manager::GetJobQueue(ui::filelist::Manager::QUEUE_TYPE_SLOW),
			   job);
}

void ManualPageVisualizer::LoadImage(const IDParam &id, OpenFunc openFunc, void *userdata,
				     const string &path, graph::SurfacePool *pool,
				     const graph::Surface::LoadOption *option, int32_t status)
{
	if (m_listItem == NULL)
		return;
	ui::Widget *widget = m_listItem->FindChild(id, 0);
	if (widget == NULL)
		return;

	common::SharedPtr<job::JobItem> job(
		new PspImageJob(this, widget, path, openFunc, userdata,
				pool != NULL ? pool : m_surfacePool, option, status));
	m_jobSlots.Enqueue(m_jobSlots.FreeIndex(),
			   ui::filelist::Manager::GetJobQueue(ui::filelist::Manager::QUEUE_TYPE_SLOW),
			   job);
}

wstring ManualPageVisualizer::GetWarningText()
{
	wstring text(L"");

	switch (m_app->GetWarningType()) {
	case MANUAL_WARNING_ENGLISH:
		text = m_app->m_plugin->GetString(IDParam(MANUAL_ID_WARNING_ENGLISH1));
		text += m_app->m_plugin->GetString(IDParam(MANUAL_ID_WARNING_ENGLISH2));
		text += m_app->m_plugin->GetString(IDParam(MANUAL_ID_WARNING_ENGLISH3));
		break;
	case MANUAL_WARNING_COMMON:
		text = m_app->m_plugin->GetString(IDParam(MANUAL_ID_WARNING_COMMON1));
		text += m_app->m_plugin->GetString(IDParam(MANUAL_ID_WARNING_COMMON2));
		text += m_app->m_plugin->GetString(IDParam(MANUAL_ID_WARNING_COMMON3));
		break;
	case MANUAL_WARNING_JAPAN:
		text = m_app->m_plugin->GetString(IDParam(MANUAL_ID_WARNING_JAPAN));
		break;
	case MANUAL_WARNING_AMERICA:
		text = m_app->m_plugin->GetString(IDParam(MANUAL_ID_WARNING_AMERICA1));
		text += m_app->m_plugin->GetString(IDParam(MANUAL_ID_WARNING_AMERICA2));
		text += m_app->m_plugin->GetString(IDParam(MANUAL_ID_WARNING_AMERICA3));
		break;
	}
	return text;
}

void ManualPageVisualizer::Setup()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	if (m_app->m_viewer->m_layout == MANUAL_LAYOUT_DOUBLE)
		item->SetSize(math::v4(MANUAL_HALF_PAGE_WIDTH, MANUAL_PAGE_HEIGHT, 0.0f, 0.0f));

	math::v4 size = *item->GetSize(0);

	ui::Plane *left = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_EDGE_LEFT);
	ui::Plane *right = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_EDGE_RIGHT);
	if (left != NULL && right != NULL) {
		left->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
		right->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
	}

	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	if (view != NULL) {
		view->SetSize(size);
		if (IsWarningPage())
			view->SetVerticalBarMargin(math::v4(35.0f, 73.0f, 13.0f, 0.0f));
		else
			view->SetVerticalBarMargin(math::v4(9.0f, 73.0f, 13.0f, 0.0f));
		view->SetHorizontalScrollBar(NULL);
		if (IsWarningPage())
			view->SetVerticalScrollBar(NULL);
		view->m_drag_dir = 1;
		view->SetMinViewSize(XY(size));
		if (!view->m_drag_begun)
			view->ui::Widget::m_focus_target = false;
	}

	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (image != NULL) {
		image->SetSize(size);
		image->SetColor(math::v4(0.0f, 0.0f, 0.0f, 1.0f));
		image->SetMetaAlpha(1.0f);
	}

	if (IsWarningPage()) {
		ui::Text *number = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_NUMBER);
		if (number != NULL)
			number->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
		ui::Text *text = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
		if (text != NULL) {
			text->SetMetaAlpha(0.0f);
			text->SetSize(size);
			if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE)
				scePafWidgetSetFontSize(text, MANUAL_WARNING_FONT_SIZE,
							graph::TextStyleAttribute_Point, 0, 0);
			else
				scePafWidgetSetFontSize(text, MANUAL_WARNING_FONT_SIZE_HALF,
							graph::TextStyleAttribute_Point, 0, 0);
			text->SetString(GetWarningText());
			text->AddEventListener(MANUAL_EV_TEXT_READY,
					       new ui::EventCBListener(OnTextReadyCB, this), false);
		}
		ui::Plane *left = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_EDGE_LEFT);
		ui::Plane *right = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_EDGE_RIGHT);
		if (left != NULL && right != NULL) {
			if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE) {
				left->ui::Widget::Show(0xff, NULL, NULL, 0.0f);
				right->ui::Widget::Show(0xff, NULL, NULL, 0.0f);
			} else {
				left->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
				right->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
			}
		}
	} else {
		ui::Text *number = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_NUMBER);
		if (number != NULL) {
			wchar_t label[4];

			if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE) {
				number->SetPos(math::v4(-438.0f, 240.0f, 0.0f, 0.0f));
				scePafWidgetSetFontSize(number, MANUAL_NUMBER_FONT_SIZE,
							graph::TextStyleAttribute_Point, 0, 0);
			} else {
				number->SetPos(math::v4(-219.0f, 256.0f, 0.0f, 0.0f));
				scePafWidgetSetFontSize(number, MANUAL_NUMBER_FONT_SIZE_HALF,
							graph::TextStyleAttribute_Point, 0, 0);
			}
			sce_paf_swprintf(label, sizeof(label) / sizeof(label[0]), L"%d", m_index + 1);
			number->SetString(label);
			number->ui::Widget::Show(0xff, new Timer(MANUAL_NUMBER_FADE_TIME), NULL, 0.0f);
		}
		ui::Text *text = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
		if (text != NULL) {
			text->SetSize(size);
			text->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
		}

		string path = m_app->GetPagePath(m_index + 1);
		uint32_t type = m_app->GetContentType();
		graph::Surface::LoadOption option;

		option.data_load_heap = m_app->m_loadHeap;
		option.decode_heap = m_app->m_decodeHeap;
		switch (type) {
		case 0:
		case 1:
		case 2:
		case 3:
			LoadImage(IDParam(MANUAL_ID_CELL_IMAGE), PspManualSource::OpenPage,
				  m_app->m_source, path, m_app->m_surfacePool, &option, -1);
			break;
		default:
			LoadImage(IDParam(MANUAL_ID_CELL_IMAGE), path, m_app->m_surfacePool, &option,
				  -1);
			break;
		}

		ui::Plane *left = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_EDGE_LEFT);
		ui::Plane *right = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_EDGE_RIGHT);
		if (left != NULL && right != NULL) {
			left->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
			right->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
		}
	}

	SetZoomLimits(size);
	if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE)
		EnableZoom();
	StartTimer();
}

ManualPageVisualizer::ManualPageVisualizer(ui::Widget *parent, Plugin *plugin,
					   const IDParam &templateId, const IDParam &itemId,
					   int32_t index, ManualApp *app)
	: BasicVisualizer(parent, plugin, templateId, itemId), m_index(index), m_app(app),
	  m_zoomEnabled(false), m_defaultFocus(0.0f, 0.0f), m_textReady(false),
	  m_pinchDistance(0.0f), m_touch0(0.0f, 0.0f, 0.0f, 0.0f), m_touch1(0.0f, 0.0f, 0.0f, 0.0f)
{
	Setup();
}

void ManualPageVisualizer::DisableZoom()
{
	if (!m_zoomEnabled)
		return;
	ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (image != NULL) {
		image->DisableEvent(MANUAL_PAGE_TOUCH_EVENTS);
		image->SetGestureMask(image->m_touch_gesture_mask & ~MANUAL_PAGE_GESTURES, true);
		if (IsWarningPage()) {
			image->DeleteEventListener(MANUAL_EV_PINCH_BEGIN, NULL);
			image->DeleteEventListener(MANUAL_EV_PINCH, NULL);
			image->DeleteEventListener(MANUAL_EV_PINCH_END, NULL);
		}
	}
	m_zoomEnabled = false;
}

ManualPageVisualizer::~ManualPageVisualizer()
{
	if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE)
		DisableZoom();
}

/* the page sized to fill the view across, or to fit half the screen; its top shown */
void ManualPageVisualizer::FitImage()
{
	ManualViewer *viewer = m_app->m_viewer;
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view =
		MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	if (view == NULL)
		return;
	ui::Plane *image =
		MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (image == NULL)
		return;
	ui::Text *text =
		MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
	if (text == NULL)
		return;

	intrusive_ptr<graph::Surface> surface;
	if (image->GetTexture(surface) < 0 || surface.get() == NULL)
		return;

float width = MANUAL_PAGE_WIDTH;
	ui::Scene *scene = image->m_scene;
	if (scene == NULL)
		return;
	if (scene->m_screen != NULL)
		width = scene->m_screen->m_surface->GetWidth();

	math::v4 size(0.0f, 0.0f, 0.0f, 0.0f);
	switch (viewer->m_layout) {
	case MANUAL_LAYOUT_SINGLE:
	{
		float scale = width / surface->GetWidth();
		float height = surface->GetHeight() * scale;

		size.set_x(surface->GetWidth() * scale);
		size.set_y(height);
		image->SetSize(size);
		text->SetSize(size);

		float viewHeight = view->GetSize(0)->extract_y();
		float top = 0.0f;
		if (viewHeight < height)
			top = (height - viewHeight) * 0.5f;
		view->SetViewFocus(math::v2(0.0f, top), NULL, true, false);
		break;
	}
	case MANUAL_LAYOUT_DOUBLE:
	{
		if (surface->GetHeight() > MANUAL_PAGE_HEIGHT) {
			if ((float)surface->GetWidth() / surface->GetHeight() <=
			    MANUAL_HALF_PAGE_WIDTH / MANUAL_PAGE_HEIGHT) {
				size.set_x(surface->GetWidth() *
					   (MANUAL_PAGE_HEIGHT / surface->GetHeight()));
				size.set_y(MANUAL_PAGE_HEIGHT);
			} else {
				size.set_y(surface->GetHeight() *
					   (MANUAL_HALF_PAGE_WIDTH / surface->GetWidth()));
				size.set_x(MANUAL_HALF_PAGE_WIDTH);
			}
		} else {
			size.set_y(surface->GetHeight() *
				   (MANUAL_HALF_PAGE_WIDTH / surface->GetWidth()));
			size.set_x(MANUAL_HALF_PAGE_WIDTH);
		}
		image->SetSize(size);
		text->SetSize(size);

		float viewHeight = view->GetSize(0)->extract_y();
		float top = 0.0f;
		if (viewHeight < size.extract_y())
			top = (size.extract_y() - viewHeight) * 0.5f;
		view->SetViewFocus(math::v2(0.0f, top), NULL, true, false);
		break;
	}
	}
	m_defaultFocus = view->GetViewFocus();
	SetZoomLimits(size);
}

/* the page laid out again for the cell's new size */
void ManualPageVisualizer::SetCellSize(const math::v4 &size)
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE)
		EnableZoom();
	else
		DisableZoom();
	item->SetSize(size);

	ui::Plane *left = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_EDGE_LEFT);
	ui::Plane *right = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_EDGE_RIGHT);
	if (left != NULL && right != NULL) {
		bool warning = IsWarningPage();

		if (warning && m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE) {
			left->ui::Widget::Show(0xff, NULL, NULL, 0.0f);
			right->ui::Widget::Show(0xff, NULL, NULL, 0.0f);
		} else {
			left->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
			right->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
		}
	}

	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	if (view != NULL) {
		view->SetSize(size);
		view->SetMinViewSize(XY(size));
		if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE) {
			ui::ScrollBar *bar = static_cast<ui::ScrollBar *>(
				m_app->m_plugin->CreateWidget(view, ui::ScrollBar::TypeName(),
							      IDParam(MANUAL_ID_SCROLL_BAR),
							      IDParam(MANUAL_ID_SCROLL_BAR_STYLE)));
			if (bar != NULL) {
				view->SetVerticalScrollBar(bar);
				view->ResetBarShown();
			}
		} else {
			view->SetVerticalScrollBar(NULL);
		}
	}

	ui::Text *number = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_NUMBER);
	if (number != NULL && number->m_show_a_sum >= 0.02f) {
		if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE) {
			number->SetPos(math::v4(-438.0f, 240.0f, 0.0f, 0.0f));
			scePafWidgetSetFontSize(number, MANUAL_NUMBER_FONT_SIZE,
						graph::TextStyleAttribute_Point, 0, 0);
		} else {
			number->SetPos(math::v4(-219.0f, 256.0f, 0.0f, 0.0f));
			scePafWidgetSetFontSize(number, MANUAL_NUMBER_FONT_SIZE_HALF,
						graph::TextStyleAttribute_Point, 0, 0);
		}
	}

	ui::Text *text = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
	if (text != NULL && IsWarningPage()) {
		text->SetMetaAlpha(0.0f);
		text->SetSize(size);
		if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE) {
			scePafWidgetSetFontSize(text, MANUAL_WARNING_FONT_SIZE,
						graph::TextStyleAttribute_Point, 0, 0);
		} else {
			text->SetScale(math::v4(1.0f, 1.0f, 1.0f, 0.0f));
			scePafWidgetSetFontSize(text, MANUAL_WARNING_FONT_SIZE_HALF,
						graph::TextStyleAttribute_Point, 0, 0);
		}
		ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
		if (image != NULL)
			image->SetSize(size);
		SetZoomLimits(size);
	}

	if (!IsWarningPage())
		FitImage();
}

/* the page's image arrived */
void ManualPageVisualizer::SetIconTexture(ui::Widget *widget,
					  const intrusive_ptr<graph::Surface> &surf, int status)
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (image != NULL) {
		image->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		image->ui::Widget::Hide(0xff, NULL, NULL, 0.0f);
	}
	BasicVisualizer::SetIconTexture(widget, surf, status);

	math::v4 size;
	if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE)
		size = math::v4(MANUAL_PAGE_WIDTH, MANUAL_PAGE_HEIGHT, 0.0f, 0.0f);
	else
		size = math::v4(MANUAL_HALF_PAGE_WIDTH, MANUAL_PAGE_HEIGHT, 0.0f, 0.0f);
	SetCellSize(size);

	ui::Text *number = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_NUMBER);
	if (number != NULL)
		number->ui::Widget::Hide(0xff, new Timer(MANUAL_NUMBER_FADE_TIME), NULL, 0.0f);

	if (IsWarningPage() && m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE) {
		ui::Plane *left = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_EDGE_LEFT);
		ui::Plane *right = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_EDGE_RIGHT);
		if (left != NULL && right != NULL) {
			left->ui::Widget::Show(0xff, NULL, NULL, 0.0f);
			right->ui::Widget::Show(0xff, NULL, NULL, 0.0f);
		}
	}

	if (image != NULL) {
		if (!s_firstShown && m_app->m_startPage == m_index + 1) {
			image->ui::Widget::Show(0xff, new Timer(MANUAL_ZOOM_TIME), NULL, 0.0f);
			s_firstShown = true;
		} else {
			image->ui::Widget::Show(0xff, NULL, NULL, 0.0f);
		}
	}
}

void ManualPageVisualizer::OnLoadError()
{
	m_app->ShowError(MANUAL_ERROR_BROKEN, MANUAL_EVENT_EXIT);
}

/* the view kept on the page: in its middle where the page is the smaller */
void ManualPageVisualizer::ClampFocus(math::v2 &focus, const math::rect &view, const math::rect &page)
{
	if (view.width() > page.width())
		focus = focus * math::v2(0.0f, 1.0f);
	else if (view.right() > page.right())
		focus = focus - math::v2(view.right() - page.right(), 0.0f);
	else if (view.left() < page.left())
		focus = focus - math::v2(view.left() - page.left(), 0.0f);

	if (view.height() > page.height())
		focus = focus * math::v2(1.0f, 0.0f);
	else if (view.top() > page.top())
		focus = focus - math::v2(0.0f, view.top() - page.top());
	else if (view.bottom() < page.bottom())
		focus = focus - math::v2(0.0f, view.bottom() - page.bottom());
}

void ManualPageVisualizer::ZoomIn()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	ui::Text *text = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
	if (view == NULL || image == NULL || text == NULL)
		return;

	math::v4 maxSize = GetPinchLimitMax(image);
	math::v4 size = *image->GetSize(0);
	if (size.extract_x() == maxSize.extract_x())
		return;
	size = size * MANUAL_ZOOM_IN_STEP;
	if (size.extract_x() > maxSize.extract_x())
		size = maxSize;
	if (size.extract_x() <= maxSize.extract_x()) {
		math::v2 focus = view->GetViewFocus();
		math::v2 half = focus * math::v2(0.5f, 0.5f);
		math::v2 newFocus = (focus + half) * MANUAL_ZOOM_IN_STEP - half;
		math::rect viewRect(newFocus, XY(*view->GetSize(0)));
		math::rect pageRect(math::v2(0.0f, 0.0f), XY(size));
		ClampFocus(newFocus, viewRect, pageRect);

		view->SetMinViewSize(XY(maxSize));
		image->SetSize(size);
		float scale = size.extract_x() / GetPinchLimitMin(image).extract_x();
		text->SetScale(math::v4(scale, scale, scale, scale));
		view->SetViewFocus(newFocus, NULL, true, true);
		view->SetMinViewSize(XY(*item->GetSize(0)));
		view->m_focus_wrap = true;
	}
}

void ManualPageVisualizer::ZoomOut()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	ui::Text *text = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
	if (view == NULL || image == NULL || text == NULL)
		return;

	math::v4 minSize = GetPinchLimitMin(image);
	math::v4 size = *image->GetSize(0);
	if (size.extract_x() == minSize.extract_x())
		return;
	size = size * MANUAL_ZOOM_OUT_STEP;
	if (size.extract_x() < minSize.extract_x())
		size = minSize;
	if (size.extract_x() >= minSize.extract_x()) {
		math::v2 focus = view->GetViewFocus();
		math::v2 half = focus * math::v2(0.5f, 0.5f);
		math::v2 newFocus = (focus + half) * MANUAL_ZOOM_OUT_STEP - half;
		math::rect viewRect(newFocus, XY(*view->GetSize(0)));
		math::rect pageRect(math::v2(0.0f, 0.0f), XY(size));
		ClampFocus(newFocus, viewRect, pageRect);

		image->SetSize(size);
		float scale = size.extract_x() / minSize.extract_x();
		text->SetScale(math::v4(scale, scale, scale, scale));
		view->SetViewFocus(newFocus, NULL, true, true);
		view->m_focus_wrap = true;
	}
}

void ManualPageVisualizer::ScrollUp()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (view == NULL || image == NULL)
		return;
	view->ScePafWidget_AD706F2A(math::v2(0.0f, 1.0f), NULL);
}

void ManualPageVisualizer::ScrollDown()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (view == NULL || image == NULL)
		return;
	view->ScePafWidget_AD706F2A(math::v2(0.0f, -1.0f), NULL);
}

void ManualPageVisualizer::ScrollRight()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (view == NULL || image == NULL)
		return;
	view->ScePafWidget_AD706F2A(math::v2(1.0f, 0.0f), NULL);
}

void ManualPageVisualizer::ScrollLeft()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (view == NULL || image == NULL)
		return;
	view->ScePafWidget_AD706F2A(math::v2(-1.0f, 0.0f), NULL);
}

void ManualPageVisualizer::SetScrollFocus()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	if (view != NULL)
		view->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
}

void ManualPageVisualizer::EnableScrollFocus(bool enable)
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	if (view != NULL)
		view->EnableFocusEvent(enable);
}

void ManualPageVisualizer::CancelJobs()
{
	m_jobSlots.CancelAll();
}

void ManualPageVisualizer::Start()
{
	Visualizer::Start();
}

void ManualPageVisualizer::Stop()
{
	ui::ListItem *item = GetListItem();

	if (item != NULL)
		item->KillTimer(MANUAL_PAGE_TIMER);
	BasicVisualizer::Stop();
}

void ManualPageVisualizer::OnTap(int32_t type, ui::Handler *self, ui::Event *e)
{
	ManualViewer *viewer = m_app->m_viewer;
	bool sliderShown = viewer->m_sliderShown;

	viewer->ShowFooter(!sliderShown);
	if (sliderShown)
		m_app->m_viewer->ShowSlider(false);
}

void ManualPageVisualizer::AnimateSize(const math::v4 &size, const math::v2 &focus,
				       const math::v2 &viewSize, float time)
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	if (view == NULL || image == NULL)
		return;
	view->SetMinViewSize(viewSize);
	image->SetSize(size, new Timer(time), ui::Widget::ANIM_SIZE, 1, 0.0f, OnSizeFinishedCB, this);
	view->SetViewFocus(focus, new Timer(time), false, false);
	ScePafMisc_CAABF0B0(0x7F, time);
}

/* the page zoomed all the way in around the touch, or back out */
void ManualPageVisualizer::OnDoubleTap(int32_t type, ui::Handler *self, ui::Event *e)
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	ui::Text *text = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
	if (view == NULL || image == NULL || text == NULL)
		return;

	ui::HitInfo *hit = NULL;
	if (image->m_env != NULL)
		hit = &image->m_env->m_touch_hit[0][0];

	math::v4 minSize = GetPinchLimitMin(image);
	math::v4 maxSize = GetPinchLimitMax(image);
	float width = image->GetSize(0)->extract_x();
	if (width == minSize.extract_x()) {
		math::v4 size = maxSize;
		float scale = size.extract_x() / width;
		math::v2 focus = view->GetViewFocus();
		math::v2 pos;

		if (hit != NULL && hit->m_widget == image)
			pos = XY(hit->LocalPos());
		else
			pos = math::v2(0.0f, 0.0f);
		math::v2 newFocus = (focus + pos) * scale - pos;
		math::rect viewRect(newFocus, XY(*view->GetSize(0)));
		math::rect pageRect(math::v2(0.0f, 0.0f), XY(size));
		ClampFocus(newFocus, viewRect, pageRect);
		AnimateSize(size, newFocus, XY(maxSize), MANUAL_ZOOM_TIME);
		text->SetScale(*text->GetScale(0) * scale);
	} else {
		AnimateSize(minSize, math::v2(0.0f, 0.0f), XY(maxSize), MANUAL_ZOOM_TIME);
		text->SetScale(math::v4(1.0f, 1.0f, 1.0f, 0.0f));
	}
}

void ManualPageVisualizer::OnSizeFinished(Timer *timer, ui::AnimListener *listener, void *widget,
					  void *userdata, void *opt)
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	if (view != NULL)
		view->SetMinViewSize(XY(*item->GetSize(0)));
}

/* the page shown takes the focus; one off the screen is put back as it was */
void ManualPageVisualizer::OnTimer(int32_t type)
{
	if (type != MANUAL_PAGE_TIMER)
		return;
	ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;
	ui::ListView *listView = item->GetListView();
	if (listView == NULL)
		return;
	SlideFileList *list = listView->IsInherit(SlideFileList::TypeName()) ?
		static_cast<SlideFileList *>(listView) : NULL;
	if (list == NULL)
		return;

	ui::listview::ListPos pos = list->GetCurrentPos();
	if (pos.m_segment == item->GetSegmentIndex() && pos.m_cell == item->GetCellIndex()) {
		if (!m_app->m_viewer->m_footerShown && !m_app->m_viewer->m_sliderShown) {
			ui::ScrollView *view =
				MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
			if (view != NULL && !view->m_cursor_on)
				view->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
		}
		return;
	}
	if (pos.m_segment == -1) {
		if (pos.m_cell == -1)
			return;
	}
	if (!list->IsItemShown(item)) {
		ui::ScrollView *view =
			MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
		ui::Plane *image =
			MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
		ui::Text *text =
			MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
		if (view != NULL && image != NULL && text != NULL) {
			math::v4 minSize(0.0f, 0.0f, 0.0f, 0.0f);

			minSize = GetPinchLimitMin(image);
			if (!(*image->GetSize(0) == minSize)) {
				image->SetSize(minSize);
				text->SetSize(minSize);
			}
			if (!IsSamePos(m_defaultFocus, view->GetViewFocus()))
				view->SetViewFocus(m_defaultFocus, NULL, true, false);
			if (IsWarningPage())
				text->SetScale(math::v4(1.0f, 1.0f, 1.0f, 0.0f));
		}
	}
}

/* the warning's text was laid out: the page takes its size */
void ManualPageVisualizer::OnTextReady()
{
	ui::ListItem *item = GetListItem();

	if (item == NULL)
		return;
	ui::ScrollView *view =
		MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	if (view == NULL)
		return;
	ui::Text *text =
		MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
	if (text == NULL)
		return;
	if (IsWarningPage()) {
		if (!s_firstShown && m_app->m_startPage == 1) {
			text->SetMetaAlpha(1.0f, new Timer(MANUAL_ZOOM_TIME));
			s_firstShown = true;
		} else {
			text->SetMetaAlpha(1.0f);
		}

		if (m_app->m_viewer->m_layout != MANUAL_LAYOUT_DOUBLE) {
			ui::ScrollBar *bar = static_cast<ui::ScrollBar *>(
				m_app->m_plugin->CreateWidget(view, ui::ScrollBar::TypeName(),
							      IDParam(MANUAL_ID_SCROLL_BAR),
							      IDParam(MANUAL_ID_SCROLL_BAR_STYLE)));
			if (bar != NULL)
				view->SetVerticalScrollBar(bar);
		}

		float top = 0.0f;
		float viewHeight = view->GetSize(0)->extract_y();
		if (viewHeight < text->GetSize(0)->extract_y())
			top = (text->GetSize(0)->extract_y() - viewHeight) * 0.5f;
		math::v2 focus(0.0f, top);
		view->SetViewFocus(focus, NULL, true, false);
		view->ResetBarShown();
		m_defaultFocus = view->GetViewFocus();

		ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
		if (image != NULL)
			image->SetSize(*text->GetSize(0));
		SetZoomLimits(*text->GetSize(0));
		m_textReady = true;
	}
}

void ManualPageVisualizer::OnPinchBegin(int32_t type, ui::Handler *self)
{
	if (m_app->m_viewer->m_layout == MANUAL_LAYOUT_DOUBLE)
		return;
	if (!IsWarningPage())
		return;
	if (self == NULL)
		return;

	ui::Environment *env = static_cast<ui::Widget *>(self)->m_env;
	ui::TouchInfo *touch0 = GetTouchInfo(env, 0, 0);
	ui::TouchInfo *touch1 = GetTouchInfo(env, 0, 1);
	if (touch0 == NULL || touch1 == NULL)
		return;
	if (touch0->m_type == MANUAL_TOUCH_RELEASED || touch0->m_type == MANUAL_TOUCH_CANCELED ||
	    touch1->m_type == MANUAL_TOUCH_RELEASED || touch1->m_type == MANUAL_TOUCH_CANCELED)
		return;
	m_pinchDistance = 0.0f;
}

float ManualPageVisualizer::GetDistance(const math::v4 &a, const math::v4 &b)
{
	float dx = b.extract_x() - a.extract_x();
	float dy = b.extract_y() - a.extract_y();

	return __builtin_sqrtf(dx * dx + dy * dy);
}

/* the warning's text scaled as the pinch sizes the page, the view kept around the touches */
void ManualPageVisualizer::OnPinch(int32_t type, ui::Handler *self)
{
	if (m_app->m_viewer->m_layout == MANUAL_LAYOUT_DOUBLE)
		return;
	if (!IsWarningPage())
		return;
	if (self == NULL)
		return;

	ui::Environment *env = static_cast<ui::Widget *>(self)->m_env;
	ui::TouchInfo *touch0 = GetTouchInfo(env, 0, 0);
	ui::TouchInfo *touch1 = GetTouchInfo(env, 0, 1);
	if (touch0 == NULL || touch1 == NULL)
		return;
	if (touch0->m_type == MANUAL_TOUCH_RELEASED || touch0->m_type == MANUAL_TOUCH_CANCELED ||
	    touch1->m_type == MANUAL_TOUCH_RELEASED || touch1->m_type == MANUAL_TOUCH_CANCELED)
		return;

	if (m_touch0 == touch0->m_line_end)
		return;
	m_touch0 = touch0->m_line_end;
	if (m_touch1 == touch1->m_line_end)
		return;
	m_touch1 = touch1->m_line_end;

	float distance = GetDistance(touch0->m_line_end, touch1->m_line_end);
	if ((int32_t)m_pinchDistance == (int32_t)distance)
		return;
	bool zoomIn = false;
	if ((int32_t)distance > (int32_t)m_pinchDistance)
		zoomIn = true;
	m_pinchDistance = distance;

	math::v4 pos0 = touch0->m_line_end;
	math::v4 pos1 = touch1->m_line_end;
	math::v2 center((pos0.extract_x() + pos1.extract_x()) * 0.5f,
			(pos0.extract_y() + pos1.extract_y()) * 0.5f);

	ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;
	ui::ScrollView *view = MANUAL_FIND_CHILD(item, ui::ScrollView, MANUAL_ID_CELL_SCROLL);
	ui::Plane *image = MANUAL_FIND_CHILD(item, ui::Plane, MANUAL_ID_CELL_IMAGE);
	ui::Text *text = MANUAL_FIND_CHILD(item, ui::Text, MANUAL_ID_CELL_TEXT);
	if (view == NULL || image == NULL || text == NULL)
		return;

	if (zoomIn) {
		math::v4 maxSize = GetPinchLimitMax(image);
		math::v4 size = *image->GetSize(0);

		if ((int32_t)maxSize.extract_x() == (int32_t)size.extract_x())
			return;
		if ((int32_t)maxSize.extract_x() <= (int32_t)size.extract_x())
			return;
		math::v4 minSize = GetPinchLimitMin(image);
		float scale = (float)(int32_t)size.extract_x() / (float)(int32_t)minSize.extract_x();
		if (scale >= MANUAL_ZOOM_TEXT_MAX)
			return;

		math::v2 focus = view->GetViewFocus();
		math::v2 half = center * math::v2(0.5f, 0.5f);
		math::v2 newFocus = (focus + half) * MANUAL_ZOOM_IN_STEP - half;
		math::rect viewRect(newFocus, XY(*view->GetSize(0)));
		math::rect pageRect(math::v2(0.0f, 0.0f), XY(size));
		ClampFocus(newFocus, viewRect, pageRect);
		view->SetMinViewSize(XY(maxSize));
		text->SetScale(math::v4(scale, scale, scale, scale));
		view->SetViewFocus(newFocus, NULL, true, true);
		view->SetMinViewSize(XY(*item->GetSize(0)));
	} else {
		math::v4 minSize = GetPinchLimitMin(image);
		math::v4 size = *image->GetSize(0);

		if ((int32_t)minSize.extract_x() == (int32_t)size.extract_x()) {
			text->SetScale(math::v4(1.0f, 1.0f, 1.0f, 0.0f));
			return;
		}
		if ((int32_t)minSize.extract_x() >= (int32_t)size.extract_x())
			return;
		float scale = (float)(int32_t)size.extract_x() / (float)(int32_t)minSize.extract_x();
		if (scale == 1.0f)
			return;
		if (scale < 1.0f) {
			text->SetScale(math::v4(1.0f, 1.0f, 1.0f, 0.0f));
			return;
		}

		math::v2 focus = view->GetViewFocus();
		math::v2 half = center * math::v2(0.5f, 0.5f);
		math::v2 newFocus = (focus + half) * MANUAL_ZOOM_OUT_STEP - half;
		math::rect viewRect(newFocus, XY(*view->GetSize(0)));
		math::rect pageRect(math::v2(0.0f, 0.0f), XY(size));
		ClampFocus(newFocus, viewRect, pageRect);
		text->SetScale(math::v4(scale, scale, scale, scale));
		view->SetViewFocus(newFocus, NULL, true, true);
	}
}

void ManualPageVisualizer::OnPinchEnd()
{
	if (m_app->m_viewer->m_layout == MANUAL_LAYOUT_DOUBLE)
		return;
	if (!IsWarningPage())
		return;
	m_pinchDistance = 0.0f;
}

void ManualPageVisualizer::OnTapCB(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	static_cast<ManualPageVisualizer *>(userdata)->OnTap(type, self, e);
}

void ManualPageVisualizer::OnDoubleTapCB(int32_t type, ui::Handler *self, ui::Event *e,
					 void *userdata)
{
	static_cast<ManualPageVisualizer *>(userdata)->OnDoubleTap(type, self, e);
}

void ManualPageVisualizer::OnSizeFinishedCB(Timer *timer, ui::AnimListener *listener, void *widget,
					    void *userdata, void *opt)
{
	static_cast<ManualPageVisualizer *>(userdata)->OnSizeFinished(timer, listener, widget,
								      userdata, opt);
}

void ManualPageVisualizer::OnTimerCB(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	static_cast<ManualPageVisualizer *>(userdata)->OnTimer(type);
}

void ManualPageVisualizer::OnTextReadyCB(int32_t type, ui::Handler *self, ui::Event *e,
					 void *userdata)
{
	static_cast<ManualPageVisualizer *>(userdata)->OnTextReady();
}

void ManualPageVisualizer::OnPinchBeginCB(int32_t type, ui::Handler *self, ui::Event *e,
					  void *userdata)
{
	static_cast<ManualPageVisualizer *>(userdata)->OnPinchBegin(type, self);
}

void ManualPageVisualizer::OnPinchCB(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	static_cast<ManualPageVisualizer *>(userdata)->OnPinch(type, self);
}

void ManualPageVisualizer::OnPinchEndCB(int32_t type, ui::Handler *self, ui::Event *e,
					void *userdata)
{
	static_cast<ManualPageVisualizer *>(userdata)->OnPinchEnd();
}
