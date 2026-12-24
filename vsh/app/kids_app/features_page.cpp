/*
 * FeaturesPage (features_page.h).
 */
#include "parental_control.h"
#include "features_page.h"

using namespace paf;

#define ID_PAGE		0x0ADBE4D8

#define FEATURES_PAGE_PRIORITY	151

FeaturesPage::FeaturesPage(Plugin *plugin)
	: AppPage(plugin, IDParam((uint32_t)ID_PAGE), Plugin::PageOpenParam()), m_content(plugin)
{
	m_view = &m_content;
}

FeaturesPage::~FeaturesPage()
{
}

int FeaturesPage::Open()
{
	if (PageBase::IsOpen())
		return 0;
	m_content.AddListener(this);
	m_openParam.overwrite_draw_priority = FEATURES_PAGE_PRIORITY;
	return PageBase::Open();
}

int FeaturesPage::Close()
{
	if (!PageBase::IsOpen())
		return 0;

	int error = PageBase::Close();

	m_content.Destroy();
	m_content.RemoveListener(this);
	return error;
}

void FeaturesPage::OnInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	m_content.Create(GetRoot());
	AppPage::OnInit(eventCode, handler, event);
}

void FeaturesPage::OnDecide(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void FeaturesPage::OnButton(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void FeaturesPage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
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
