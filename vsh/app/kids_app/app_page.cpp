/*
 * AppPage (app_page.h).
 */
#include <stddef.h>
#include "app_page.h"

using namespace paf;

AppPage::AppPage(Plugin *plugin, const IDParam &pageId, const Plugin::PageOpenParam &openParam)
	: PageBase(plugin, pageId, openParam), m_view(NULL), m_enterPending(false),
	  m_leavePending(false)
{
}

AppPage::~AppPage()
{
	m_view = NULL;
}

void AppPage::OnInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	if (m_leavePending) {
		if (m_view != NULL && m_view->IsReady())
			m_view->Leave();
		m_leavePending = false;
		m_enterPending = false;
	} else if (m_enterPending) {
		if (m_view != NULL && m_view->IsReady())
			m_view->Enter();
		m_enterPending = false;
	}
}

void AppPage::Enter()
{
	if (!PageBase::IsOpen()) {
		m_enterPending = true;
		Open();
	} else if (m_view != NULL && m_view->IsReady()) {
		m_view->Enter();
	}
}

void AppPage::Leave()
{
	if (m_view != NULL) {
		if (m_view->IsReady())
			m_view->Leave();
		else
			m_leavePending = true;
	}
}

void AppPage::Return()
{
	if (m_view != NULL && m_view->IsReady())
		m_view->Return();
}

void AppPage::Exit()
{
	if (m_view != NULL && m_view->IsReady())
		m_view->Exit();
}

void AppPage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == m_view)
		OnViewEvent(sender, event, arg);
}

void AppPage::OnViewEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (event == APP_VIEW_EVENT_EXITED)
		Close();
}
