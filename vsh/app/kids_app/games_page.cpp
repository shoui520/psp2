/*
 * GamesPage (games_page.h).
 */
#include "parental_control.h"
#include "games_page.h"
#include "kids_app_ratings.h"

using namespace paf;

#define ID_PAGE		0x2A7942DC

GamesPage::GamesPage(Plugin *plugin)
	: AppPage(plugin, IDParam((uint32_t)ID_PAGE), Plugin::PageOpenParam()), m_content(plugin)
{
	m_view = &m_content;
}

GamesPage::~GamesPage()
{
}

int GamesPage::Open()
{
	if (PageBase::IsOpen())
		return 0;
	m_content.AddListener(this);
	return PageBase::Open();
}

int GamesPage::Close()
{
	if (!PageBase::IsOpen())
		return 0;

	int error = PageBase::Close();

	m_content.Destroy();
	m_content.RemoveListener(this);
	return error;
}

void GamesPage::OnInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	m_content.Create(GetRoot());
	AppPage::OnInit(eventCode, handler, event);
}

void GamesPage::OnDecide(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void GamesPage::OnButton(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void GamesPage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender != &m_content)
		return;
	switch (event) {
	case APP_VIEW_EVENT_OK:
		ParentalControlSave();
		Notify(APP_PAGE_EVENT_CLOSE, NULL);
		break;
	case APP_VIEW_EVENT_CANCEL:
		ParentalControlReload();
		Notify(APP_PAGE_EVENT_CLOSE, NULL);
		break;
	default:
		AppPage::OnViewEvent(sender, event, arg);
		break;
	}
}
