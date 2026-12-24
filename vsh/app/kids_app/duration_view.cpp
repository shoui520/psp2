/*
 * DurationView (duration_view.h).
 */
#include <stddef.h>
#include <std/new>
#include <datetime/datetime.h>
#include <timer/timer.h>
#include "duration_view.h"
#include "kids_app_util.h"

using namespace paf;
using datetime::DateTime;

#define ID_TEMPLATE		0x3A21779B
#define ID_BASE			0x7C617543
#define ID_SCROLL_VIEW		0xF6F546E6
#define ID_BUTTON_CHANGE	0x6E1AADFF
#define ID_BUTTON_NONE		0x23FBC321
#define ID_BUTTON_DAILY		0xFB75189E
#define ID_BUTTON_BY_DAY	0x3CAB28A8
#define ID_MARK_NONE		0xF933D550
#define ID_MARK_DAILY		0xBEC48435
#define ID_MARK_BY_DAY		0x98BAE64A
#define ID_MSG_TITLE		0xD13E80E5	/* "Play Duration" */

#define SCROLL_TOP		440.0f
#define DAYS_PER_WEEK		7

/* the buttons of the durations, in ParentalControlDuration's order */
static IDParam s_timeButtonIds[PARENTAL_CONTROL_DURATION_COUNT] = {
	IDParam((uint32_t)0x12CDBBB4), IDParam((uint32_t)0x31CEE99D),
	IDParam((uint32_t)0xFB05B9BF), IDParam((uint32_t)0x872E4355),
	IDParam((uint32_t)0xC6A90935), IDParam((uint32_t)0x7B6F77B0),
	IDParam((uint32_t)0xCFB68610), IDParam((uint32_t)0x8494FBEE)
};

/* the longest a day's duration can be: 23 hours and 45 minutes, in seconds */
#define MAX_DAY_DURATION	85500

DurationView::DurationView(Plugin *plugin)
	: AppView(plugin), m_scrollView(NULL), m_noneButton(NULL), m_dailyButton(NULL),
	  m_byDayButton(NULL), m_changeButton(NULL), m_noneMark(NULL), m_dailyMark(NULL),
	  m_byDayMark(NULL)
{
}

DurationView::~DurationView()
{
}

void DurationView::SetMode(int32_t mode)
{
	if (m_noneMark == NULL || m_dailyMark == NULL || m_byDayMark == NULL || m_changeButton == NULL)
		return;
	if (mode == PARENTAL_CONTROL_RESTRICT_NONE) {
		m_noneMark->Show(0xff, NULL, NULL, 0.0f);
		m_dailyMark->Hide(0xff, NULL, NULL, 0.0f);
		m_byDayMark->Hide(0xff, NULL, NULL, 0.0f);
		m_timeButtons[PARENTAL_CONTROL_DURATION_EVERY_DAY]->Disable(false);
		for (int32_t i = 0; i < DAYS_PER_WEEK; ++i)
			m_timeButtons[i]->Disable(false);
		m_changeButton->Disable(false);
	} else if (mode == PARENTAL_CONTROL_RESTRICT_DAILY) {
		m_noneMark->Hide(0xff, NULL, NULL, 0.0f);
		m_dailyMark->Show(0xff, NULL, NULL, 0.0f);
		m_byDayMark->Hide(0xff, NULL, NULL, 0.0f);
		m_timeButtons[PARENTAL_CONTROL_DURATION_EVERY_DAY]->Enable(false);
		for (int32_t i = 0; i < DAYS_PER_WEEK; ++i)
			m_timeButtons[i]->Disable(false);
		m_changeButton->Enable(false);
	} else if (mode == PARENTAL_CONTROL_RESTRICT_BY_DAY) {
		m_noneMark->Hide(0xff, NULL, NULL, 0.0f);
		m_dailyMark->Hide(0xff, NULL, NULL, 0.0f);
		m_byDayMark->Show(0xff, NULL, NULL, 0.0f);
		m_timeButtons[PARENTAL_CONTROL_DURATION_EVERY_DAY]->Disable(false);
		for (int32_t i = 0; i < DAYS_PER_WEEK; ++i)
			m_timeButtons[i]->Enable(false);
		m_changeButton->Enable(false);
	}
	ParentalControlSetRestrictMode(mode);
}

void DurationView::Create(ui::Widget *root)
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
		m_panel = root->FindChild(IDParam((uint32_t)ID_SCROLL_VIEW), 0);
	} else {
		m_base->Show(0xff, NULL, NULL, 0.0f);
	}
	m_changeButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_CHANGE);
	if (m_changeButton != NULL)
		m_changeButton->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			NewListener(this, &DurationView::OnChangeToday));
	m_scrollView = APP_FIND_CHILD(m_base, ui::ScrollView, ID_SCROLL_VIEW);
	if (m_scrollView != NULL)
		m_scrollView->SetViewFocus(math::v2(0.0f, SCROLL_TOP), new paf::Timer(0.0f), false, false);
	m_noneButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_NONE);
	if (m_noneButton != NULL) {
		m_noneButton->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			NewListener(this, &DurationView::OnNoRestriction));
		m_noneButton->SetFocus(NULL);
	}
	m_dailyButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_DAILY);
	if (m_dailyButton != NULL)
		m_dailyButton->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			NewListener(this, &DurationView::OnDaily));
	m_byDayButton = APP_FIND_CHILD(m_base, ui::Button, ID_BUTTON_BY_DAY);
	if (m_byDayButton != NULL)
		m_byDayButton->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			NewListener(this, &DurationView::OnByDay));
	m_noneMark = APP_FIND_CHILD(m_base, ui::Plane, ID_MARK_NONE);
	m_dailyMark = APP_FIND_CHILD(m_base, ui::Plane, ID_MARK_DAILY);
	m_byDayMark = APP_FIND_CHILD(m_base, ui::Plane, ID_MARK_BY_DAY);
	for (int32_t i = 0; i < PARENTAL_CONTROL_DURATION_COUNT; ++i) {
		const IDParam &id = s_timeButtonIds[i];

		m_timeButtons[i] = m_base->FindChild(id, 0) != NULL &&
			m_base->FindChild(id, 0)->IsInherit(ui::Button::TypeName()) ?
			static_cast<ui::Button *>(m_base->FindChild(id, 0)) : NULL;
		m_timeButtons[i]->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			NewListener(
				this, &DurationView::OnTimeButton, m_timeButtons[i]));
		m_timeButtons[i]->SetString(FormatDuration(ParentalControlGetDuration(i), false));
	}
	if (m_dailyButton != NULL && m_byDayButton != NULL) {
		m_dailyButton->SetFocusDirectionWidget(
			APP_FOCUS_DIRECTION_DOWN, m_timeButtons[PARENTAL_CONTROL_DURATION_EVERY_DAY]);
		m_byDayButton->SetFocusDirectionWidget(
			APP_FOCUS_DIRECTION_UP, m_timeButtons[PARENTAL_CONTROL_DURATION_EVERY_DAY]);
		m_byDayButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_DOWN,
						       m_timeButtons[PARENTAL_CONTROL_DURATION_SUNDAY]);
	}
	SetMode(ParentalControlGetRestrictMode());
	CreateHeader(m_base, IDParam((uint32_t)ID_MSG_TITLE));
	CreateFooter(m_base);
}

void DurationView::Destroy()
{
	m_scrollView = NULL;
	m_noneButton = NULL;
	m_dailyButton = NULL;
	m_changeButton = NULL;
	m_byDayButton = NULL;
	AppView::Destroy();
}

void DurationView::OnCancel()
{
	Notify(APP_VIEW_EVENT_CANCEL, NULL);
}

void DurationView::OnOk()
{
	if (ParentalControlGetRestrictMode() == PARENTAL_CONTROL_RESTRICT_NONE) {
		ParentalControlSetChange(DateTime::Now(), 0);
	} else {
		int32_t change = ParentalControlGetChangeDuration(DateTime::Now());
		int32_t excess = ParentalControlGetTodayDuration() - MAX_DAY_DURATION;

		if (excess > 0)
			ParentalControlSetChange(DateTime::Now(), change - excess);
	}
	Notify(APP_VIEW_EVENT_OK, NULL);
}

int32_t DurationView::GetDurationIndex(ui::Button *button)
{
	if (button != NULL) {
		switch (button->m_name.GetIDHash()) {
		case 0x12CDBBB4:
			return PARENTAL_CONTROL_DURATION_SUNDAY;
		case 0x31CEE99D:
			return PARENTAL_CONTROL_DURATION_MONDAY;
		case 0xFB05B9BF:
			return PARENTAL_CONTROL_DURATION_TUESDAY;
		case 0x872E4355:
			return PARENTAL_CONTROL_DURATION_WEDNESDAY;
		case 0xC6A90935:
			return PARENTAL_CONTROL_DURATION_THURSDAY;
		case 0x7B6F77B0:
			return PARENTAL_CONTROL_DURATION_FRIDAY;
		case 0xCFB68610:
			return PARENTAL_CONTROL_DURATION_SATURDAY;
		case 0x8494FBEE:
			return PARENTAL_CONTROL_DURATION_EVERY_DAY;
		default:
			break;
		}
	}
	return PARENTAL_CONTROL_DURATION_COUNT;
}

void DurationView::SetTime(const DurationTime &time)
{
	int32_t duration = time.hours * 3600 + time.minutes * 60;
	ui::Button *button = time.button;

	button->SetString(FormatDuration(duration, false));
	ParentalControlSetDuration(GetDurationIndex(button), duration);
}

void DurationView::OnChangeToday()
{
	Notify(DURATION_VIEW_EVENT_CHANGE_TODAY, NULL);
}

void DurationView::OnNoRestriction()
{
	SetMode(PARENTAL_CONTROL_RESTRICT_NONE);
}

void DurationView::OnDaily()
{
	SetMode(PARENTAL_CONTROL_RESTRICT_DAILY);
}

void DurationView::OnByDay()
{
	SetMode(PARENTAL_CONTROL_RESTRICT_BY_DAY);
}

void DurationView::OnTimeButton(ui::Button *button)
{
	if (button == NULL)
		return;

	int32_t hours = 0;
	int32_t minutes = 0;
	wstring text;

	button->GetString(text);
	ParseDuration(text, &hours, &minutes);

	DurationTime time = { hours, minutes, button };

	Notify(DURATION_VIEW_EVENT_SET_TIME, &time);
}
