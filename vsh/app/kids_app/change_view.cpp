/*
 * ChangeView (change_view.h).
 */
#include <stddef.h>
#include <std/new>
#include <std/stdlib.h>
#include <graphics/drawobj/text_obj.h>
#include <system/system.h>
#include <widget/w_plane.h>
#include "../../lowlayer/src/shell_svc/shell_util.h"
#include "../common/src/console_info/console_info.h"
#include "change_view.h"
#include "kids_app_util.h"
#include "parental_control.h"

using namespace paf;
using datetime::DateTime;

#define ID_TEMPLATE		0xDF9C886E
#define ID_BASE			0x82D41CE0
#define ID_PANEL		0xA8BEFD5A
#define ID_TEXT_GROUP		0x1D3EF305
#define ID_TEXT_BOX		0xE8D9297C
#define ID_DESCRIPTION		0x1FE25CF8
#define ID_BUTTON_SHORTEN	0x30158114
#define ID_BUTTON_LENGTHEN	0xED16B8AF
#define ID_TEXT_CHANGE		0x184A4760
#define ID_TEXT_REMAINING	0x721F3E4F
#define ID_TEXT_CHANGED		0x62A6196B
#define ID_MSG_TITLE		0x8E1028D4	/* "Change for Today" */

#define SYSTEM_TEXT_ENLARGED	1
#define ENLARGED_TEXT_WIDTH	460.0f
#define ENLARGED_TEXT_HEIGHT	230.0f
#define ENLARGED_TEXT_LINES	4
#define FIT_MARGIN		60.0f

#define CHANGE_STEP		900	/* a quarter of an hour */
#define MAX_DAY_DURATION	85500	/* 23 hours and 45 minutes */

/* the console information's count of changes made here */
#define CONSOLE_INFO_CHANGE_TODAY	241

ChangeView::ChangeView(Plugin *plugin)
	: AppView(plugin), m_shortenButton(NULL), m_lengthenButton(NULL), m_remainingText(NULL),
	  m_changedText(NULL), m_maxChange(0), m_remaining(0), m_change(0), m_previousChange(0),
	  m_reserved(0), m_today(0, 0, 0, 0, 0, 0, 0)
{
}

ChangeView::~ChangeView()
{
}

void ChangeView::Update()
{
	ui::Text *text = APP_FIND_CHILD(m_base, ui::Text, ID_TEXT_CHANGE);

	if (text != NULL)
		text->SetString(FormatDuration(m_change, true));
	if (m_changedText != NULL) {
		if (m_remaining + m_change <= 0)
			m_changedText->SetString(FormatDuration(0, false));
		else
			m_changedText->SetString(FormatDuration(m_remaining + m_change, false));
	}
	if (m_remaining + m_change <= 0)
		m_shortenButton->Disable(false);
	else
		m_shortenButton->Enable(false);
	if (m_change >= m_maxChange)
		m_lengthenButton->Disable(false);
	else
		m_lengthenButton->Enable(false);
	if (m_okButton != NULL && m_changedText != NULL) {
		if (m_change == 0) {
			m_okButton->Disable(false);
			m_changedText->Hide(0xff, NULL, NULL, 0.0f);
		} else {
			m_okButton->Enable(false);
			m_changedText->Show(0xff, NULL, NULL, 0.0f);
		}
	}
}

/* the settings made here are the registry's: nothing waits to be saved */
static inline bool IsSaved()
{
	return ParentalControlGetRestrictMode() == ParentalControlReadRestrictMode() &&
		ParentalControlGetTodayDuration() == ParentalControlReadTodayDuration();
}

/* what is left of today, as the shell counts it */
static inline int32_t GetRemaining()
{
	if (IsSaved())
		return SceShellUtil_6F730976();

	int32_t used = 0;
	int32_t remaining = SceShellUtil_6F730976();

	if (remaining != -1)
		used = ParentalControlReadTodayDuration() - remaining;

	int32_t duration = ParentalControlGetTodayDuration() - used;

	if (duration > MAX_DAY_DURATION)
		duration = MAX_DAY_DURATION;
	else if (duration < 0)
		duration = 0;
	sce_paf_printf_dummy();
	return duration;
}

void ChangeView::Create(ui::Widget *root)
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
	if (m_base == NULL)
		return;
	if ((ScePafMisc_C51EF81D() & SYSTEM_TEXT_ENLARGED) != 0) {
		m_base->FindChild(IDParam((uint32_t)ID_TEXT_GROUP), 0)->SetAdjust(1, 2, 0);

		ui::Widget *box = m_base->FindChild(IDParam((uint32_t)ID_TEXT_BOX), 0);

		box->SetAdjust(0, 0, 0);
		box->SetSize(math::v4(ENLARGED_TEXT_WIDTH, ENLARGED_TEXT_HEIGHT, 0.0f, 0.0f), NULL,
			     ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	ui::Text *description = APP_FIND_CHILD(m_base, ui::Text, ID_DESCRIPTION);

	if (description != NULL) {
		description->AddEventListener(ui::Handler::CB_STATE_READY,
					      NewListener(
						      this, &ChangeView::FitText, description));
		if ((ScePafMisc_C51EF81D() & SYSTEM_TEXT_ENLARGED) != 0) {
			graph::TextObj *text = APP_GET_DRAW_OBJ(description, graph::TextObj);

			text->SetLayoutAttribute(graph::TextLayoutAttribute_MaxLineCount,
						 ENLARGED_TEXT_LINES);
		}
	}
	m_shortenButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_SHORTEN);
	if (m_shortenButton != NULL)
		m_shortenButton->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			NewListener(this, &ChangeView::OnShorten));
	m_lengthenButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_LENGTHEN);
	if (m_lengthenButton != NULL)
		m_lengthenButton->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			NewListener(this, &ChangeView::OnLengthen));
	CreateHeader(m_base, IDParam((uint32_t)ID_MSG_TITLE));
	CreateFooter(m_base);
	if (m_cancelButton != NULL && m_okButton != NULL && m_shortenButton != NULL &&
	    m_lengthenButton != NULL) {
		m_cancelButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_UP, m_shortenButton);
		m_okButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_UP, m_lengthenButton);
		/* sic: the button itself */
		m_okButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_DOWN, m_okButton);
		m_shortenButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_RIGHT, m_lengthenButton);
		m_lengthenButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_LEFT, m_shortenButton);
		m_lengthenButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_DOWN, m_okButton);
	}
	ScePafWidget_42C5A4D4(m_base, 0, 0);
	m_remaining = GetRemaining();
	m_today = DateTime::Now();
	m_change = 0;

	int32_t change;

	if (IsSaved()) {
		change = ParentalControlGetChangeDuration(m_today);
	} else {
		change = ParentalControlGetChangeDuration(m_today);

		int32_t excess = ParentalControlGetTodayDuration() - MAX_DAY_DURATION;

		if (excess > 0)
			change -= excess;

		int32_t duration = ParentalControlGetTodayDuration();

		if (duration < 0)
			change -= duration;
	}
	m_previousChange = change;
	m_maxChange = (23 - m_today.m_hour) * 3600 + (59 - m_today.m_minute) * 60 - m_remaining;
	m_remainingText = APP_FIND_CHILD(m_base, ui::Text, ID_TEXT_REMAINING);
	if (m_remainingText != NULL)
		m_remainingText->SetString(FormatDuration(m_remaining, false));
	m_changedText = APP_FIND_CHILD(m_base, ui::Text, ID_TEXT_CHANGED);
	if (m_changedText != NULL)
		m_changedText->SetString(FormatDuration(m_remaining + m_change, false));
	Update();
}

void ChangeView::Destroy()
{
	m_shortenButton = NULL;
	m_lengthenButton = NULL;
	m_remainingText = NULL;
	m_changedText = NULL;
	m_maxChange = 0;
	m_remaining = 0;
	m_change = 0;
	m_reserved = 0;
	m_previousChange = 0;
	AppView::Destroy();
}

void ChangeView::OnCancel()
{
	Notify(APP_VIEW_EVENT_CANCEL, NULL);
}

void ChangeView::OnOk()
{
	if (ParentalControlGetChangeDuration(m_today) != ParentalControlReadChangeDuration(m_today))
		consoleInfoAddIntAsync(CONSOLE_INFO_CHANGE_TODAY, 1);
	Notify(APP_VIEW_EVENT_OK, NULL);
}

void ChangeView::FitText(ui::Text *text)
{
	if (text == NULL)
		return;

	TextFitter fitter(FIT_MARGIN, 0.0f, 0);

	if (fitter.Fit(APP_GET_DRAW_OBJ(text, graph::TextObj), math::v2(0.0f, 0.0f)))
		text->SetAdjust(2, 2, 2);
}

void ChangeView::OnShorten()
{
	m_change -= CHANGE_STEP;
	Update();
	ParentalControlSetChange(m_today, m_change + m_previousChange);
}

void ChangeView::OnLengthen()
{
	m_change += CHANGE_STEP;
	Update();
	ParentalControlSetChange(m_today, m_change + m_previousChange);
}
