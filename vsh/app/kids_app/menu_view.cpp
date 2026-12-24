/*
 * MenuView (menu_view.h).
 */
#include <stddef.h>
#include <std/new>
#include <std/stdlib.h>
#include <std/string>
#include <common/transition.h>
#include <graphics/text/text_style.h>
#include <system/system.h>
#include <timer/timer.h>
#include <widget/w_plane.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "msg_dialog_util.h"
#include "kids_app_util.h"
#include "menu_view.h"
#include "parental_control.h"

using namespace paf;
using namespace paf::common;

#define ID_TEMPLATE		0xFDC6EE5B
#define ID_BASE			0x98BDDAF7
#define ID_PANEL		0x8D08CF67
#define ID_BUTTON_FEATURES	0xE826D6AA
#define ID_BUTTON_GAMES		0xD20AF438
#define ID_BUTTON_DURATION	0xE7AA767D
#define ID_BUTTON_PASSCODE	0x92C756BD
#define ID_BUTTON_PSN		0x5509A4A0
#define ID_STATE_TEXT		0xADC1C1AE
#define ID_STATE_ICON		0xC0B43AD3
#define ID_TEMPLATE_WELCOME	0x0E6949E3
#define ID_TEX_ALLOWED		0x9EE807EC
#define ID_TEX_RESTRICTED	0xB1812B03

#define ID_MSG_TITLE		0x672AAF09	/* msg_parental_controls */
#define ID_MSG_WELCOME_TITLE	0x667DD236
#define ID_MSG_WELCOME		0x4AEAF53B
#define ID_MSG_NOT_RESTRICTED	0xB6D777DC	/* "Not Restricted" */
#define ID_MSG_NOT_BLOCKED	0x803D03B1	/* "Not Blocked" */
#define ID_MSG_BLOCKED		0x32400CCC	/* "Blocked" */
#define ID_MSG_PARTIAL		0x0E688EA2	/* "Partially Blocked" */
#define ID_MSG_DAILY		0x39CAF7B7	/* "Per Day: Up to %1" */
#define ID_MSG_BY_DAY		0xD65B305D	/* "Restricted by Day" */
#define ID_MSG_LEVEL		0x3C165504	/* msg_level_variable: "Level %1" */

/* the common dialogs' contents (SceCommonGuiDialog_8947FC23) */
#define DIALOG_PART_CONTENTS	10

#define SYSTEM_TEXT_ENLARGED	1

#define FADE_TIME		500.0f
#define STATE_TEXT_WIDTH	335.0f
#define DURATION_MARGIN		10.0f
#define DURATION_MIN_POINT	28.0f
#define ENLARGED_MIN_POINT	27.0f
#define LABEL_MIN_POINT		24.0f
#define PSN_MIN_POINT		22.0f
#define LABEL_LINES		2

/* a touch on a button, and its end (ui::Handler's events) */
#define CB_TOUCH_IN		0x40001
#define CB_TOUCH_OUT		0x40002

/* "About PlayStation Network" in Japanese and Korean, which take smaller letters */
#define LABEL_PSN_JAPANESE	L"PlayStation\u2122Network\u306b\u3064\u3044\u3066"
#define LABEL_PSN_KOREAN	L"PlayStation\u2122Network\uc5d0 \ub300\ud558\uc5ec"

static IDParam GetStateTextId(int32_t state, bool restricted)
{
	switch (state) {
	case PARENTAL_CONTROL_STATE_ALLOWED:
		if (restricted)
			return IDParam((uint32_t)ID_MSG_NOT_RESTRICTED);
		return IDParam((uint32_t)ID_MSG_NOT_BLOCKED);
	case PARENTAL_CONTROL_STATE_PARTIAL:
		return IDParam((uint32_t)ID_MSG_PARTIAL);
	case PARENTAL_CONTROL_STATE_DAILY:
		return IDParam((uint32_t)ID_MSG_DAILY);
	case PARENTAL_CONTROL_STATE_BY_DAY:
		return IDParam((uint32_t)ID_MSG_BY_DAY);
	case PARENTAL_CONTROL_STATE_LEVEL:
		return IDParam((uint32_t)ID_MSG_LEVEL);
	default:
		return IDParam((uint32_t)ID_MSG_BLOCKED);
	}
}

MenuView::MenuView(Plugin *plugin)
	: AppView(plugin), m_featuresButton(NULL), m_gamesButton(NULL), m_durationButton(NULL),
	  m_passcodeButton(NULL), m_psnButton(NULL)
{
}

MenuView::~MenuView()
{
}

void MenuView::OpenWelcomeDialog()
{
	CommonGuiListDialogParam param;

	param.resourcePlugin = m_plugin;
	param.heading = wstring(m_plugin->GetString(IDParam((uint32_t)ID_MSG_WELCOME_TITLE)));
	SceCommonGuiDialog_D44D1EFB(&param, 0, 1,
				    wstring(m_plugin->GetString(IDParam((uint32_t)ID_MSG_WELCOME))));

	int dialogId = SceCommonGuiDialog_BACBA7F2(&param);
	ui::Widget *contents = SceCommonGuiDialog_8947FC23(dialogId, DIALOG_PART_CONTENTS);

	if (contents != NULL)
		m_plugin->TemplateOpen(contents, IDParam((uint32_t)ID_TEMPLATE_WELCOME),
				       Plugin::TemplateOpenParam());
}

/* the state's text, icon and color; the text takes its own width again */
static inline void SetState(Plugin *plugin, ui::Widget *widget, const wstring &text, bool allowed,
			    const math::v4 &restrictedColor, const math::v4 &allowedColor)
{
	widget->SetString(text);

	ui::Widget *icon = widget->FindChild(IDParam((uint32_t)ID_STATE_ICON), 0);

	if (icon != NULL) {
		if (!allowed) {
			icon->SetTexture(plugin->GetTexture(IDParam((uint32_t)ID_TEX_RESTRICTED)));
			widget->SetColor(restrictedColor, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL,
					 NULL);
		} else {
			icon->SetTexture(plugin->GetTexture(IDParam((uint32_t)ID_TEX_ALLOWED)));
			widget->SetColor(allowedColor, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		}
	}

	math::v4 size = *widget->GetSize(0);

	size.set_x(0.0f);
	widget->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	widget->SetAdjust(2);
}

void MenuView::Update()
{
	math::v4 restrictedColor(0.42745098f, 1.0f, 0.047058824f, 1.0f);
	math::v4 allowedColor(1.0f, 1.0f, 1.0f, 1.0f);
	int32_t state = ParentalControlGetFeatureState();
	ui::Widget *widget = m_featuresButton->FindChild(IDParam((uint32_t)ID_STATE_TEXT), 0);

	if (widget != NULL) {
		wstring shown;

		widget->GetString(shown);

		wstring text(m_plugin->GetString(GetStateTextId(state, false)));

		if (sce_paf_wcscmp(shown.c_str(), text.c_str()) != 0)
			SetState(m_plugin, widget, text, state == PARENTAL_CONTROL_STATE_ALLOWED,
				 restrictedColor, allowedColor);
	}

	int32_t level;

	state = ParentalControlGetContentState(&level);
	widget = m_gamesButton->FindChild(IDParam((uint32_t)ID_STATE_TEXT), 0);
	if (widget != NULL) {
		wstring shown;

		widget->GetString(shown);

		wstring format(m_plugin->GetString(GetStateTextId(state, true)));
		wstring text = MsgDialogFormat(format.c_str(), FormatNumber(level).c_str());

		if (sce_paf_wcscmp(shown.c_str(), text.c_str()) != 0)
			SetState(m_plugin, widget, text, state == PARENTAL_CONTROL_STATE_ALLOWED,
				 restrictedColor, allowedColor);
	}

	int32_t duration;

	state = ParentalControlGetDurationState(&duration);
	widget = m_durationButton->FindChild(IDParam((uint32_t)ID_STATE_TEXT), 0);
	if (widget != NULL) {
		wstring shown;

		widget->GetString(shown);

		wstring format(m_plugin->GetString(GetStateTextId(state, true)));
		wstring text = MsgDialogFormat(format.c_str(), FormatDuration(duration, false).c_str());

		if (sce_paf_wcscmp(shown.c_str(), text.c_str()) != 0)
			SetState(m_plugin, widget, text, state == PARENTAL_CONTROL_STATE_ALLOWED,
				 restrictedColor, allowedColor);
	}
}

void MenuView::Create(ui::Widget *root)
{

	if (root == NULL)
		return;
	AppView::Create(root);
	if (m_base == NULL) {
		m_plugin->TemplateOpen(root, IDParam((uint32_t)ID_TEMPLATE),
				       Plugin::TemplateOpenParam());
		m_base = APP_FIND_CHILD(root, ui::Plane, ID_BASE);
		if (m_base != NULL)
			m_base->FindChild(IDParam((uint32_t)APP_ID_CLIPPER), 0)->m_clip_children = true;
		m_panel = root->FindChild(IDParam((uint32_t)ID_PANEL), 0);
	} else {
		m_base->Show(0xff, NULL, NULL, 0.0f);
	}
	m_featuresButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_FEATURES);
	if (m_featuresButton != NULL) {
		m_featuresButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
						   NewListener(this, &MenuView::OnFeatures));

		ui::Text *text = APP_FIND_CHILD(m_featuresButton, ui::Text, ID_STATE_TEXT);

		if (text != NULL) {
			text->AddEventListener(ui::Handler::CB_STATE_READY,
					       NewListener(this, &MenuView::FitStateText, text));
			m_featuresButton->AddEventListener(
				CB_TOUCH_IN,
				NewListener(this, &MenuView::StartScroll, text));
			m_featuresButton->AddEventListener(
				CB_TOUCH_OUT,
				NewListener(this, &MenuView::StopScroll, text));
		}
	}
	m_gamesButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_GAMES);
	if (m_gamesButton != NULL) {
		m_gamesButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
						NewListener(this, &MenuView::OnGames));

		ui::Text *text = APP_FIND_CHILD(m_gamesButton, ui::Text, ID_STATE_TEXT);

		if (text != NULL) {
			text->AddEventListener(ui::Handler::CB_STATE_READY,
					       NewListener(this, &MenuView::FitStateText, text));
			m_gamesButton->AddEventListener(
				CB_TOUCH_IN,
				NewListener(this, &MenuView::StartScroll, text));
			m_gamesButton->AddEventListener(
				CB_TOUCH_OUT,
				NewListener(this, &MenuView::StopScroll, text));
		}
	}
	m_durationButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_DURATION);
	if (m_durationButton != NULL) {
		m_durationButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
						   NewListener(this, &MenuView::OnDuration));

		graph::TextObj *label = static_cast<graph::TextObj *>(
			m_durationButton->GetDrawObj(ui::Button::OBJ_LABEL));

		m_durationButton->AddEventListener(
			ui::Handler::CB_STATE_READY,
			NewListener(this, &MenuView::FitDurationLabel, label));

		ui::Text *text = APP_FIND_CHILD(m_durationButton, ui::Text, ID_STATE_TEXT);

		if (text != NULL) {
			text->AddEventListener(ui::Handler::CB_STATE_READY,
					       NewListener(this, &MenuView::FitStateText, text));
			m_durationButton->AddEventListener(
				CB_TOUCH_IN,
				NewListener(this, &MenuView::StartScroll, text));
			m_durationButton->AddEventListener(
				CB_TOUCH_OUT,
				NewListener(this, &MenuView::StopScroll, text));
		}
	}
	m_passcodeButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_PASSCODE);
	if (m_passcodeButton != NULL) {
		m_passcodeButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
						   NewListener(this, &MenuView::OnPasscode));

		graph::TextObj *label = static_cast<graph::TextObj *>(
			m_passcodeButton->GetDrawObj(ui::Button::OBJ_LABEL));

		m_passcodeButton->AddEventListener(
			ui::Handler::CB_STATE_READY,
			NewListener(this, &MenuView::FitLabel, label));
	}
	m_psnButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_PSN);
	if (m_psnButton != NULL) {
		m_psnButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					      NewListener(this, &MenuView::OnPsn));

		graph::TextObj *label = static_cast<graph::TextObj *>(
			m_psnButton->GetDrawObj(ui::Button::OBJ_LABEL));

		m_psnButton->AddEventListener(ui::Handler::CB_STATE_READY,
					      NewListener(this, &MenuView::FitLabel, label));
	}
	Update();
	CreateHeader(m_base, IDParam((uint32_t)ID_MSG_TITLE));
	if (KidsAppIsFirstLaunch()) {
		OpenWelcomeDialog();
		KidsAppSetFirstLaunch(false);
	}
}

void MenuView::Destroy()
{
	m_featuresButton = NULL;
	m_gamesButton = NULL;
	m_durationButton = NULL;
	m_psnButton = NULL;
	m_passcodeButton = NULL;
	AppView::Destroy();
}

void MenuView::Enter()
{
	if (m_panel != NULL) {
		m_panel->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_panel->SetMetaAlpha(1.0f, new paf::Timer(FADE_TIME), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
				      NULL, NULL);
	}
	if (m_title != NULL && m_header != NULL)
		ScePafCommon_6CF3A3C8(0.0f, m_header, transition::Type_SlideFromTop1, false, false);
	if (m_footer != NULL)
		ScePafCommon_6CF3A3C8(0.0f, m_footer, transition::Type_SlideFromBottom2, false, false);
}

void MenuView::OnFeatures()
{
	Notify(MENU_VIEW_EVENT_FEATURES, NULL);
}

void MenuView::OnGames()
{
	Notify(MENU_VIEW_EVENT_GAMES, NULL);
}

void MenuView::OnPsn()
{
	Notify(MENU_VIEW_EVENT_PSN, NULL);
}

void MenuView::OnDuration()
{
	Notify(MENU_VIEW_EVENT_DURATION, NULL);
}

void MenuView::OnPasscode()
{
	Notify(MENU_VIEW_EVENT_PASSCODE, NULL);
}

void MenuView::FitDurationLabel(graph::TextObj *text)
{
	if (text == NULL || text->m_flags.m_prepare)
		return;

	TextFitter fitter(DURATION_MARGIN, DURATION_MIN_POINT, 0);

	fitter.Fit(text, math::v2(0.0f, 0.0f));
}

void MenuView::FitLabel(graph::TextObj *text)
{
	if (text == NULL || text->m_flags.m_prepare)
		return;
	if ((ScePafMisc_C51EF81D() & SYSTEM_TEXT_ENLARGED) != 0) {
		TextFitter fitter(0.0f, ENLARGED_MIN_POINT, LABEL_LINES);

		fitter.Fit(text, math::v2(0.0f, 0.0f));
	} else {
		TextFitter fitter(0.0f, 0.0f, 0);
		wstring label;

		text->GetString(label);
		if (sce_paf_wcscmp(label.c_str(), wstring(LABEL_PSN_JAPANESE).c_str()) == 0 ||
		    sce_paf_wcscmp(label.c_str(), wstring(LABEL_PSN_KOREAN).c_str()) == 0)
			fitter.m_minPoint = PSN_MIN_POINT;
		else
			fitter.m_minPoint = LABEL_MIN_POINT;
		fitter.m_maxLines = LABEL_LINES;
		fitter.Fit(text, math::v2(0.0f, 0.0f));
	}
}

void MenuView::FitStateText(ui::Text *text)
{
	if (text == NULL)
		return;

	graph::TextObj *obj = APP_GET_DRAW_OBJ(text, graph::TextObj);

	if (obj != NULL && text->GetSize(0)->extract_x() > STATE_TEXT_WIDTH) {
		text->SetAdjust(0);

		math::v4 size = *text->GetSize(0);

		size.set_x(STATE_TEXT_WIDTH);
		text->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		obj->SetLayoutAttribute(graph::TextLayoutAttribute_Ellipsis, true);
	}
}

void MenuView::StartScroll(ui::Text *text)
{
	if (text != NULL)
		text->StartAutoScroll(ui::Text::SCROLL_TYPE_HORIZONTAL);
}

void MenuView::StopScroll(ui::Text *text)
{
	if (text != NULL)
		text->StopAutoScroll();
}
