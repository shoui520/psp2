/*
 * DurationPage (duration_page.h).
 */
#include <stddef.h>
#include "duration_page.h"
#include "parental_control.h"

using namespace paf;

#define ID_PAGE		0xEC6A251E

DurationPage::DurationPage(Plugin *plugin)
	: AppPage(plugin, IDParam((uint32_t)ID_PAGE), Plugin::PageOpenParam()),
	  m_durationView(plugin), m_changeView(plugin), m_timeView(plugin), m_timeButton(NULL)
{
	m_view = &m_durationView;
}

DurationPage::~DurationPage()
{
}

int DurationPage::Open()
{
	if (PageBase::IsOpen())
		return 0;
	m_durationView.AddListener(this);
	m_timeView.AddListener(this);
	m_changeView.AddListener(this);
	return PageBase::Open();
}

int DurationPage::Close()
{
	if (!PageBase::IsOpen())
		return 0;

	int error = PageBase::Close();

	m_durationView.RemoveListener(this);
	m_durationView.Destroy();
	m_timeView.RemoveListener(this);
	m_timeView.Destroy();
	m_changeView.RemoveListener(this);
	m_changeView.Destroy();
	return error;
}

void DurationPage::OnInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	m_durationView.Create(GetRoot());
	AppPage::OnInit(eventCode, handler, event);
}

void DurationPage::OnDecide(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void DurationPage::OnButton(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void DurationPage::OnChangeEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	switch (event) {
	case APP_VIEW_EVENT_OK:
		ParentalControlSave();
		m_changeView.Exit();
		m_durationView.Return();
		break;
	case APP_VIEW_EVENT_CANCEL:
		ParentalControlReloadChange();
		m_changeView.Exit();
		m_durationView.Return();
		break;
	case APP_VIEW_EVENT_EXITED:
		m_changeView.Destroy();
		break;
	default:
		AppPage::OnViewEvent(sender, event, arg);
		break;
	}
}

void DurationPage::OnTimeEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	switch (event) {
	case APP_VIEW_EVENT_OK:
		if (arg != NULL) {
			const TimeViewResult *time = (const TimeViewResult *)arg;
			DurationTime duration = { time->hours, time->minutes, m_timeButton };

			m_durationView.SetTime(duration);
			m_timeButton = NULL;
		}
		m_timeView.Exit();
		m_durationView.Return();
		break;
	case APP_VIEW_EVENT_CANCEL:
		m_timeView.Exit();
		m_durationView.Return();
		break;
	case APP_VIEW_EVENT_EXITED:
		m_timeView.Destroy();
		break;
	default:
		AppPage::OnViewEvent(sender, event, arg);
		break;
	}
}

void DurationPage::OnDurationEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	switch (event) {
	case APP_VIEW_EVENT_OK:
		ParentalControlSave();
		Notify(APP_PAGE_EVENT_CLOSE, NULL);
		break;
	case APP_VIEW_EVENT_CANCEL:
		ParentalControlReload();
		Notify(APP_PAGE_EVENT_CLOSE, NULL);
		break;
	case DURATION_VIEW_EVENT_SET_TIME:
		m_timeView.Create(GetRoot());
		if (arg != NULL) {
			const DurationTime *duration = (const DurationTime *)arg;

			m_timeView.SetTime(duration->hours, duration->minutes);
			m_timeButton = duration->button;
		}
		m_durationView.Leave();
		m_timeView.Enter();
		break;
	case DURATION_VIEW_EVENT_CHANGE_TODAY:
		m_durationView.Leave();
		m_changeView.Create(GetRoot());
		m_changeView.Enter();
		break;
	default:
		AppPage::OnViewEvent(sender, event, arg);
		break;
	}
}

void DurationPage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_durationView)
		OnDurationEvent(sender, event, arg);
	else if (sender == &m_timeView)
		OnTimeEvent(sender, event, arg);
	else if (sender == &m_changeView)
		OnChangeEvent(sender, event, arg);
}
