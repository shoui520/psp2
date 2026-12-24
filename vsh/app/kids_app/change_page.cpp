/*
 * ChangePage (change_page.h).
 */
#include <std/stdlib.h>
#include "kids_app_exit.h"
#include "parental_control.h"
#include "change_page.h"

using namespace paf;

#define ID_PAGE		0xC451D614

ChangePage::ChangePage(Plugin *plugin)
	: AppPage(plugin, IDParam((uint32_t)ID_PAGE), Plugin::PageOpenParam()), m_content(plugin)
{
	m_view = &m_content;
}

ChangePage::~ChangePage()
{
}

int ChangePage::Open()
{
	if (PageBase::IsOpen())
		return 0;
	m_content.AddListener(this);
	return PageBase::Open();
}

int ChangePage::Close()
{
	if (!PageBase::IsOpen())
		return 0;

	sce_paf_printf_dummy();
	int error = PageBase::Close();

	m_content.Destroy();
	m_content.RemoveListener(this);
	return error;
}

void ChangePage::OnInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	sce_paf_printf_dummy();
	m_content.Create(GetRoot());
	AppPage::OnInit(eventCode, handler, event);
}

void ChangePage::OnDecide(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void ChangePage::OnButton(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void ChangePage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender != &m_content)
		return;
	switch (event) {
	case APP_VIEW_EVENT_OK:
		ParentalControlSave();
		if (KidsAppIsTemporary() == true)
			KidsAppExit();
		break;
	case APP_VIEW_EVENT_CANCEL:
		ParentalControlReload();
		if (KidsAppIsTemporary() == true)
			KidsAppExit();
		break;
	default:
		AppPage::OnViewEvent(sender, event, arg);
		break;
	}
}
