#include <livespace_db/lsdb_keys.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include <widget/w_rich_text.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "checker.h"

using namespace paf;

#define CHECKER_FADE_TIME	300.0f
#define CHECKER_TEXT_FADE_TIME	500.0f
#define CHECKER_FONT_SIZE	20.0f
#define CHECKER_CELL_HEIGHT	64.0f
#define CHECKER_BUSY_MARGIN	10.0f

#define CHECKER_EV_TEXT_READY	0x100004
#define CHECKER_EV_DECIDE	0x10000008
#define CHECKER_TEXT_TIMER	(ui::Handler::CB_INTERVAL | 0xC8A)

/* nothing uses these two */
static const math::v4 s_screenSize(960.0f, 544.0f, 0.0f, 0.0f);
static const math::v4 s_textColor(0.8f, 0.8f, 0.8f, 1.0f);

/* a color's bytes as floats from 0 to 1 */
static inline math::v4 UnpackColor(uint32_t color)
{
	uint16x8_t wide = vmovl_u8(vreinterpret_u8_u32(vdup_n_u32(color)));

	return math::v4(sce::Vectormath::Simd::Aos::Vector4(vmulq_f32(
		vcvtq_f32_u32(vmovl_u16(vget_low_u16(wide))), vdupq_n_f32(1.0f / 255.0f))));
}

/* makes the list's items, a button for each log */
class CheckerItemFactory : public ui::listview::ItemFactory {
public:
	CheckerItemFactory(CheckerApp *app) : m_app(app)
	{
	}
	virtual ~CheckerItemFactory()
	{
	}

	virtual ui::ListItem *Create(CreateParam &param);
	virtual void Start(StartParam &param)
	{
	}

	CheckerApp *m_app;
};

CheckerViewer::CheckerViewer(CheckerApp *app)
	: m_app(app), m_busyIndicator(NULL), m_busyPlaced(false), m_busy(false)
{
	Plugin::PageOpenParam openParam;
	openParam.fade = true;
	openParam.transition_type = Plugin::TransitionType_SlideFromBottom;
	ui::Scene *page = app->m_plugin->PageOpen(IDParam(CHECKER_ID_PAGE_MAIN), openParam);
	if (page == NULL) {
		m_app->ShowError(CHECKER_ERROR_NO_PAGE, CHECKER_EVENT_EXIT);
		return;
	}

	ui::Widget *logText = page->FindChild(IDParam(CHECKER_ID_LOG_TEXT), 0);
	if (logText != NULL)
		logText->Hide(0xff, NULL, NULL, 0.0f);

	ui::Text *waitText = static_cast<ui::Text *>(page->FindChild(IDParam(CHECKER_ID_WAIT_TEXT),
								      0));
	const wchar_t *message = m_app->m_plugin->GetString(IDParam(CHECKER_ID_MSG_WAIT));
	waitText->SetString(wstring(message));
	waitText->AddEventListener(CHECKER_EV_TEXT_READY,
				   new ui::EventCBListener(OnWaitTextReady, this), false);
}

CheckerViewer::~CheckerViewer()
{
	m_busyIndicator = NULL;
	m_app = NULL;
}

void CheckerViewer::ShowBusy(bool show)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(CHECKER_ID_PAGE_MAIN));

	if (page == NULL || !m_busyPlaced || m_busyIndicator == NULL)
		return;
	if (m_busy != show) {
		if (show) {
			m_busyIndicator->Start();
			m_busy = true;
		} else {
			m_busyIndicator->Stop();
			m_busy = false;
		}
	}
}

void CheckerViewer::ShowWait(bool show)
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(CHECKER_ID_PAGE_MAIN));

	if (page == NULL)
		return;

	ui::Widget *waitText = page->FindChild(IDParam(CHECKER_ID_WAIT_TEXT), 0);
	if (waitText == NULL)
		return;
	if (show)
		waitText->Show(0xff, new Timer(CHECKER_FADE_TIME), NULL, 0.0f);
	else
		waitText->Hide(0xff, new Timer(CHECKER_FADE_TIME), NULL, 0.0f);
}

int32_t CheckerViewer::Open(ui::Widget *page)
{
	ShowWait(true);
	m_busyIndicator = CHECKER_FIND_CHILD(page, ui::BusyIndicator, CHECKER_ID_BUSY_INDICATOR);
	ShowBusy(true);
	return 0;
}

void CheckerViewer::ShowResult()
{
	ui::Scene *page = m_app->m_plugin->PageRoot(IDParam(CHECKER_ID_PAGE_MAIN));

	if (page == NULL) {
		m_app->ShowError(CHECKER_ERROR_NO_PAGE, CHECKER_EVENT_EXIT);
		return;
	}

	ui::ListView *list = static_cast<ui::ListView *>(page->FindChild(IDParam(CHECKER_ID_LIST_VIEW),
									 0));
	if (list != NULL) {
		list->SetScrollType(ui::ListView::SCROLL_TYPE_VERTICAL);
		list->SetItemFactory(new CheckerItemFactory(m_app));
		list->InsertSegment(0, 1);
		list->SetCellSizeDefault(0, math::v4(0.0f, CHECKER_CELL_HEIGHT, 0.0f, 0.0f));
		list->InsertCell(0, 0, m_app->m_checker->GetLogNum());
	}

	ui::RichText *text = static_cast<ui::RichText *>(page->FindChild(IDParam(CHECKER_ID_LOG_TEXT),
									 0));
	if (text != NULL) {
		text->ScePafWidget_6A60296B(3, CHECKER_FONT_SIZE);

		const char *log = m_app->m_checker->GetLogText(0);
		text->SetCText(log, sce_paf_strlen(log));
		text->AddEventListener(CHECKER_EV_DECIDE, new ui::EventCBListener(OnTextReady, this),
				       false);
	}
}

/* a log's button: shows its text */
void CheckerViewer::OnItem(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	if (self == NULL)
		return;

	ui::ListItem *item = static_cast<ui::ListItem *>(static_cast<ui::Widget *>(self)->m_parent);
	CheckerApp *app = static_cast<CheckerApp *>(userdata);
	if (item == NULL || app == NULL)
		return;

	ui::Scene *page = app->m_plugin->PageRoot(IDParam(CHECKER_ID_PAGE_MAIN));
	if (page == NULL)
		return;

	ui::RichText *text = static_cast<ui::RichText *>(page->FindChild(IDParam(CHECKER_ID_LOG_TEXT),
									 0));
	if (text == NULL)
		return;
	app->m_viewer->ShowBusy(true);
	text->Hide(0xff, NULL, NULL, 0.0f);

	const char *log = app->m_checker->GetLogText(item->GetCellIndex());
	text->SetCText(log, sce_paf_strlen(log));
	text->AddEventListener(CHECKER_EV_DECIDE,
			       new ui::EventCBListener(OnTextReady, app->m_viewer), false);
}

void CheckerViewer::OnTextReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	if (self == NULL)
		return;
	self->SetTimerListener(CHECKER_TEXT_TIMER, 0.0f,
			       new ui::EventCBListener(OnTextShown, userdata));
}

/* puts the busy indicator before the text */
void CheckerViewer::OnWaitTextReady(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	CheckerViewer *viewer = static_cast<CheckerViewer *>(userdata);
	ui::Scene *page = viewer->m_app->m_plugin->PageRoot(IDParam(CHECKER_ID_PAGE_MAIN));
	ui::Text *waitText = CHECKER_FIND_CHILD(page, ui::Text, CHECKER_ID_WAIT_TEXT);
	math::v4 textPos = waitText->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	math::v4 textSize = *waitText->GetSize(0);
	ui::BusyIndicator *busy = CHECKER_FIND_CHILD(page, ui::BusyIndicator,
						     CHECKER_ID_BUSY_INDICATOR);
	math::v4 busySize = *busy->GetSize(0);

	textPos.set_x(textPos.extract_x() -
		      (busySize.extract_x() * 0.5f + textSize.extract_x() * 0.5f) -
		      CHECKER_BUSY_MARGIN);
	busy->SetPos(math::v4(textPos.extract_x(), textPos.extract_y(), 0.0f, 0.0f));
	viewer->m_busyPlaced = true;
	viewer->ShowBusy(true);
}

void CheckerViewer::OnTextShown(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	ui::RichText *text = static_cast<ui::RichText *>(self);
	CheckerViewer *viewer = static_cast<CheckerViewer *>(userdata);

	if (text == NULL)
		return;
	if (text->m_prepare_count > 0)
		return;
	text->KillTimer(CHECKER_TEXT_TIMER);
	viewer->ShowWait(false);
	viewer->ShowBusy(false);
	text->Show(0xff, new Timer(CHECKER_TEXT_FADE_TIME), NULL, 0.0f);
}

ui::ListItem *CheckerItemFactory::Create(CreateParam &param)
{
	if (m_app != NULL) {
		m_app->m_plugin->TemplateOpen(param.m_parent, IDParam("list_item_template"),
					      Plugin::TemplateOpenParam());
	}

	ui::ListItem *item = static_cast<ui::ListItem *>(param.m_parent->FindChild(IDParam("list_item"),
										   0));
	if (item == NULL)
		return item;

	item->SetName("");
	item->SetSize(param.m_list_view->GetCellSize(param.m_segment, param.m_cell));
	if (param.m_list_view->GetSegmentLayoutType(param.m_segment) !=
	    ui::ListView::LAYOUT_TYPE_GRID) {
		if (param.m_list_view->m_scroll_type != ui::ListView::SCROLL_TYPE_VERTICAL)
			item->SetAdjustY(1);
		else
			item->SetAdjust(1);
	}

	ui::Widget *button = item->FindChild(IDParam("list_item_button"), 0);
	if (button != NULL) {
		wstring name;
		uint32_t color;

		if (m_app->m_checker->GetLogName(param.m_cell, name, &color) != 0) {
			button->SetString(wstring(L"ERROR"));
		} else {
			button->SetString(name);
			button->SetColor(UnpackColor(color));
			button->AddEventListener(CHECKER_EV_DECIDE,
						 new ui::EventCBListener(CheckerViewer::OnItem, m_app),
						 false);
		}
	}
	return item;
}
