/*
 * SceSettings security_settings_plugin (0x810bf972..0x810c0152 CEX):
 * Security settings & Screen Lock passcode management via auth_plugin.
 */
#include <scetypes.h>
#include <std/string.h>
#include <plugin.h>
#include <system/system.h>
#include <data_accessor/data_accessor.h>
#include <ui_manager/ui_manager.h>
#include "security_settings_plugin.h"

using namespace paf;

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
}

void AuthPluginPreInit(Plugin::InitParam2 *param);
void AuthPluginInit(Plugin *plugin);
void AuthPluginStart(Plugin *plugin);
void AuthPluginStop(Plugin *plugin);
void AuthPluginTerm(Plugin *plugin);

namespace {

typedef SceInt32 (*AuthInterfaceStartFn)(SceInt16 type, SceInt16 mode,
					 void (*cb)(SceInt32, void *), void *userData);

static SecurityPluginManager *s_instance = NULL;

/* 0x810bf9c6 */
void cbStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	SecurityPluginManager::Instance()->onStartPageTransition(pageId, type, page);
}

/* 0x810bf9da */
void cbPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	SecurityPluginManager::Instance()->onPageActivate(pageId, type, page);
}

/* 0x810bf9f2 */
SceInt32 cbCheckVisible(const char *elementId, bool *visible)
{
	return SecurityPluginManager::Instance()->onCheckVisible(elementId, visible);
}

/* 0x810bfa06 */
SceInt32 cbPreCreate(const char *elementId, Element *element)
{
	return SecurityPluginManager::Instance()->onPreCreate(elementId, element);
}

/* 0x810bfa1a */
SceInt32 cbPostCreate(const char *elementId, ui::Widget *widget)
{
	return SecurityPluginManager::Instance()->onPostCreate(elementId, widget);
}

/* 0x810bfa2e */
SceInt32 cbPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	return SecurityPluginManager::Instance()->onPress(elementId, newValue, widget);
}

static UIManagerCallbacks s_callbacks = {
	cbStartPageTransition,
	cbPageActivate,
	NULL,
	cbCheckVisible,
	cbPreCreate,
	cbPostCreate,
	cbPress,
	NULL,
	NULL
};

} /* anonymous namespace */

/* 0x810c0140 */
SecurityPageBase::SecurityPageBase()
{
}

SecurityPageBase::~SecurityPageBase()
{
}

/* 0x810c00bc */
SecurityMainPage::SecurityMainPage()
{
}

/* 0x810c00d4 */
SecurityMainPage::~SecurityMainPage()
{
}

/* 0x810c0110 */
SceInt32 SecurityMainPage::onCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	if (sce_paf_strcmp(elementId, "setting_list_screen_lock") == 0)
		*visible = (system::Model::GetType() == 0);
	return 0;
}

/* 0x810bfe84 */
ScreenLockPage::ScreenLockPage()
	: m_hasPasscode(false)
{
}

/* 0x810bfea0 */
ScreenLockPage::~ScreenLockPage()
{
}

/* 0x810bfedc */
void ScreenLockPage::onStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
	char passcode[32];
	sce_paf_memset(passcode, 0, sizeof(passcode));
	DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
	if (accessor->getString("/CONFIG/SECURITY/SCREEN_LOCK/passcode", passcode, sizeof(passcode), 0) == 0)
		m_hasPasscode = (sce_paf_strlen(passcode) == 4);
}

/* 0x810bff42 */
SceInt32 ScreenLockPage::onPreCreate(const char *elementId, Element *element)
{
	if (sce_paf_strcmp(elementId, "toggle_switch_unlock_control_screen_lock") == 0) {
		if (m_hasPasscode)
			SceAppSettings_736A13B1(element, "1");
		else
			SceAppSettings_736A13B1(element, "0");
	}
	return 0;
}

/* 0x810bff84 */
SceInt32 ScreenLockPage::onPostCreate(const char *elementId, ui::Widget *widget)
{
	(void)widget;
	if (sce_paf_strcmp(elementId, "button_pw_change_screen_lock") == 0) {
		if (m_hasPasscode)
			UIManager::enableElement("button_pw_change_screen_lock");
		else
			UIManager::disableElement("button_pw_change_screen_lock");
	}
	return 0;
}

/* 0x810c004c */
SceInt32 ScreenLockPage::onDisablePasscodeResult(SceInt32 result, void *userData)
{
	ScreenLockPage *self = (ScreenLockPage *)userData;
	if (self == NULL)
		return 0;

	if (result != 0) {
		UIManager::reloadElement("toggle_switch_unlock_control_screen_lock", true);
		return 0;
	}
	DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
	accessor->setString("/CONFIG/SECURITY/SCREEN_LOCK/passcode", "");
	UIManager::disableElement("button_pw_change_screen_lock");
	self->m_hasPasscode = false;
	return 0;
}

/* 0x810c0090 */
SceInt32 ScreenLockPage::onEnablePasscodeResult(SceInt32 result, void *userData)
{
	ScreenLockPage *self = (ScreenLockPage *)userData;
	if (self == NULL)
		return 0;

	if (result != 0) {
		UIManager::reloadElement("toggle_switch_unlock_control_screen_lock", true);
		return 0;
	}
	UIManager::enableElement("button_pw_change_screen_lock");
	self->m_hasPasscode = true;
	return 1;
}

/* 0x810bffc0 */
SceInt32 ScreenLockPage::onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)widget;
	if (sce_paf_strcmp(elementId, "toggle_switch_unlock_control_screen_lock") == 0) {
		if (sce_paf_strcmp(newValue, "0") == 0)
			SecurityPluginManager::Instance()->launchAuth(1, 2, onDisablePasscodeResult, this);
		else
			SecurityPluginManager::Instance()->launchAuth(1, 0, onEnablePasscodeResult, this);
	} else if (sce_paf_strcmp(elementId, "button_pw_change_screen_lock") == 0) {
		SecurityPluginManager::Instance()->launchAuth(1, 1, NULL, NULL);
	}
	return 0;
}

/* 0x810bfa48 */
SecurityPluginManager *SecurityPluginManager::Instance()
{
	if (s_instance == NULL) {
		SecurityPluginManager *mgr = new SecurityPluginManager();
		if (mgr != NULL) {
			mgr->m_currentPage = 0;
			mgr->m_authType = 0;
			mgr->m_authMode = 0;
			mgr->m_authCb = NULL;
			mgr->m_authUserData = NULL;
		}
		s_instance = mgr;
	}
	return s_instance;
}

/* 0x810bfa82 */
void SecurityPluginManager::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

/* 0x810bfbf2 */
void SecurityPluginManager::init(Plugin *plugin)
{
	(void)plugin;
	m_pages.push_back(new SecurityMainPage());
	m_pages.push_back(new ScreenLockPage());
}

/* 0x810bfc80 */
void SecurityPluginManager::term(Plugin *plugin)
{
	(void)plugin;
	for (vector<SecurityPageBase *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	m_pages.clear();
}

/* 0x810bfaba */
void SecurityPluginManager::onStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	if (sce_paf_strcmp(pageId, "setting_list_security_settings") == 0) {
		m_currentPage = 0;
	} else if (sce_paf_strcmp(pageId, "setting_list_screen_lock") == 0) {
		m_currentPage = 1;
	} else {
		return;
	}
	m_pages.at(m_currentPage)->onStartPageTransition(pageId, type, page);
}

/* 0x810bfb14 */
void SecurityPluginManager::onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	m_pages.at(m_currentPage)->onPageActivate(pageId, type, page);
}

/* 0x810bfb44 */
SceInt32 SecurityPluginManager::onCheckVisible(const char *elementId, bool *visible)
{
	return m_pages.at(m_currentPage)->onCheckVisible(elementId, visible);
}

/* 0x810bfb6e */
SceInt32 SecurityPluginManager::onPreCreate(const char *elementId, Element *element)
{
	return m_pages.at(m_currentPage)->onPreCreate(elementId, element);
}

/* 0x810bfb98 */
SceInt32 SecurityPluginManager::onPostCreate(const char *elementId, ui::Widget *widget)
{
	return m_pages.at(m_currentPage)->onPostCreate(elementId, widget);
}

/* 0x810bfbc2 */
SceInt32 SecurityPluginManager::onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	return m_pages.at(m_currentPage)->onPress(elementId, newValue, widget);
}

/* 0x810bfe4a */
void SecurityPluginManager::onAuthComplete(SceInt32 result, void *userData)
{
	SecurityPluginManager *self = (SecurityPluginManager *)userData;
	if (self == NULL)
		return;

	if (self->m_authCb != NULL)
		self->m_authCb(result, self->m_authUserData);
	self->m_authType = 0;
	self->m_authMode = 0;
	self->m_authCb = NULL;
	self->m_authUserData = NULL;
	if (Plugin::Find("auth_plugin") != NULL)
		Plugin::UnloadAsync("auth_plugin", NULL, 0);
}

/* 0x810bfe24 */
void SecurityPluginManager::onAuthPluginLoaded(Plugin *plugin)
{
	SecurityPluginManager *self = (SecurityPluginManager *)plugin->m_param;
	if (self == NULL)
		return;
	AuthInterfaceStartFn *iface = (AuthInterfaceStartFn *)plugin->GetInterface(1);
	(*iface)(self->m_authType, self->m_authMode, onAuthComplete, self);
}

/* 0x810bfcca */
void SecurityPluginManager::loadAuthPlugin()
{
	if (Plugin::Find("auth_plugin") != NULL)
		return;

	Plugin::InitParam param;
	param.name = "auth_plugin";
	param.caller_name = "security_settings_plugin";
	param.set_param_func = AuthPluginPreInit;
	param.init_func = AuthPluginInit;
	param.start_func = AuthPluginStart;
	param.stop_func = AuthPluginStop;
	param.exit_func = AuthPluginTerm;
	param.resource_file = "vs0:vsh/common/auth_plugin.rco";
	param.draw_priority = 100;
	param.param = this;
	Plugin::LoadAsync(param, onAuthPluginLoaded, 0);
}

/* 0x810bfe0e */
void SecurityPluginManager::launchAuth(SceInt16 type, SceInt16 mode,
				       AuthResultCallback cb, void *userData)
{
	m_authType = type;
	m_authMode = mode;
	m_authCb = cb;
	m_authUserData = userData;
	loadAuthPlugin();
}

/* 0x810bf972 */
void securitySettingsPluginInit(Plugin *plugin)
{
	SecurityPluginManager::Instance()->init(plugin);
	plugin->SetInterface(1, &s_callbacks);
}

/* 0x810bf992 */
void securitySettingsPluginStart(Plugin *plugin)
{
	(void)plugin;
	SecurityPluginManager::Instance();
}

/* 0x810bf9a2 */
void securitySettingsPluginStop(Plugin *plugin)
{
	(void)plugin;
	SecurityPluginManager::Instance();
}

/* 0x810bf9b2 */
void securitySettingsPluginExit(Plugin *plugin)
{
	SecurityPluginManager::Instance()->term(plugin);
	SecurityPluginManager::Destroy();
}
