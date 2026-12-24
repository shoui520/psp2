/*
 * MenuPage (menu_page.h).
 */
#include <stddef.h>
#include "../common/src/auth_plugin/auth_plugin.h"
#include "kids_app_plugin.h"
#include "menu_page.h"
#include "parental_control.h"

using namespace paf;

#define ID_PAGE			0xECBE9578
#define MENU_PAGE_PRIORITY	151

#define AUTH_PLUGIN_NAME	"auth_plugin"
#define AUTH_PLUGIN_RESOURCE	"vs0:vsh/common/auth_plugin.rco"
#define AUTH_PLUGIN_INTERFACE	1
#define AUTH_PLUGIN_PRIORITY	100

MenuPage::MenuPage(Plugin *plugin)
	: AppPage(plugin, IDParam((uint32_t)ID_PAGE), Plugin::PageOpenParam()), m_menuView(plugin)
{
	m_view = &m_menuView;
}

MenuPage::~MenuPage()
{
}

int MenuPage::Open()
{
	if (PageBase::IsOpen())
		return 0;
	m_openParam.overwrite_draw_priority = MENU_PAGE_PRIORITY;
	return PageBase::Open();
}

static inline void UnloadAuthPlugin()
{
	if (Plugin::Find(AUTH_PLUGIN_NAME) != NULL)
		Plugin::UnloadAsync(AUTH_PLUGIN_NAME, NULL, 0);
}

int MenuPage::Close()
{
	UnloadAuthPlugin();
	ParentalControlRemoveListener(this);
	m_menuView.Destroy();
	m_menuView.RemoveListener(this);
	return PageBase::Close();
}

void MenuPage::ChangePasscode()
{
	if (Plugin::Find(AUTH_PLUGIN_NAME) == NULL) {
		Plugin::InitParam param;

		param.name = AUTH_PLUGIN_NAME;
		param.caller_name = KIDS_APP_PLUGIN_NAME;
		param.draw_priority = AUTH_PLUGIN_PRIORITY;
		param.set_param_func = AuthPluginPreInit;
		param.init_func = AuthPluginInit;
		param.start_func = AuthPluginStart;
		param.stop_func = AuthPluginStop;
		param.exit_func = AuthPluginTerm;
		param.resource_file = AUTH_PLUGIN_RESOURCE;
		param.param = this;
		Plugin::LoadAsync(param, AuthPluginLoadedCB, 0);
	}
}

void MenuPage::AuthPluginLoadedCB(Plugin *plugin)
{
	void *self = plugin->m_param;

	if (self != NULL) {
		AuthPluginInterface *auth = (AuthPluginInterface *)plugin->GetInterface(AUTH_PLUGIN_INTERFACE);

		auth->startAuth(AUTH_TYPE_PARENTAL, AUTH_MODE_CHANGE, AuthFinishedCB, self);
	}
}

void MenuPage::AuthFinishedCB(int32_t result, void *userdata)
{
	if (userdata != NULL)
		UnloadAuthPlugin();
}

void MenuPage::OnInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	ParentalControlAddListener(this);
	m_menuView.AddListener(this);
	m_menuView.Create(GetRoot());
	AppPage::OnInit(eventCode, handler, event);
}

void MenuPage::OnDecide(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void MenuPage::OnButton(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void MenuPage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_menuView) {
		switch (event) {
		case MENU_VIEW_EVENT_FEATURES:
			Notify(MENU_PAGE_EVENT_FEATURES, NULL);
			break;
		case MENU_VIEW_EVENT_GAMES:
			Notify(MENU_PAGE_EVENT_GAMES, NULL);
			break;
		case MENU_VIEW_EVENT_PSN:
			Notify(MENU_PAGE_EVENT_PSN, NULL);
			break;
		case MENU_VIEW_EVENT_DURATION:
			Notify(MENU_PAGE_EVENT_DURATION, NULL);
			break;
		case MENU_VIEW_EVENT_PASSCODE:
			ChangePasscode();
			break;
		default:
			AppPage::OnViewEvent(sender, event, arg);
			break;
		}
	}
	if (ParentalControlIsSender(sender) && event == PARENTAL_CONTROL_EVENT_SAVED)
		m_menuView.Update();
}
