/*
 * PsnPage (psn_page.h).
 */
#include "parental_control.h"
#include "psn_page.h"

using namespace paf;

#define ID_PAGE		0xB3CDA640

PsnPage::PsnPage(Plugin *plugin)
	: AppPage(plugin, IDParam((uint32_t)ID_PAGE), Plugin::PageOpenParam()), m_content(plugin)
{
	m_view = &m_content;
}

PsnPage::~PsnPage()
{
}

int PsnPage::Open()
{
	if (PageBase::IsOpen())
		return 0;
	m_content.AddListener(this);
	return PageBase::Open();
}

int PsnPage::Close()
{
	if (!PageBase::IsOpen())
		return 0;

	int error = PageBase::Close();

	m_content.Destroy();
	m_content.RemoveListener(this);
	return error;
}

void PsnPage::OnInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	m_content.Create(GetRoot());
	AppPage::OnInit(eventCode, handler, event);
}

void PsnPage::OnDecide(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PsnPage::OnButton(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PsnPage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender != &m_content)
		return;
	switch (event) {
	case APP_VIEW_EVENT_OK:
	case APP_VIEW_EVENT_CANCEL:
		Notify(APP_PAGE_EVENT_CLOSE, NULL);
		break;
	default:
		AppPage::OnViewEvent(sender, event, arg);
		break;
	}
}
