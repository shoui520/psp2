/* SceSettings psn_settings_plugin — TwitterSettingsContext */
#include "psn_twitter_internal.h"

bool TwitterSettingsContext::getNeedReload() const
{
	return m_needReload;
}

void TwitterSettingsContext::setNeedReload(bool need)
{
	m_needReload = need;
}

TwitterSettingsContext::TwitterSettingsContext()
	: AppConfigContextBase(),
	  m_needReload(false)
{
	m_appInfoClient = new AppInfoSClientG();
	m_appInfoClient->Initialize();
}

TwitterSettingsContext::~TwitterSettingsContext()
{
	m_appInfoClient->Terminate();
	delete m_appInfoClient;
}

void TwitterSettingsContext::loadParentalConfig()
{
	AppConfigContextBase::loadParentalConfig();
}

void TwitterSettingsContext::createInstance()
{
	if (AppConfigContextBase::s_instance == NULL)
		AppConfigContextBase::s_instance = new TwitterSettingsContext();
}

TwitterSettingsContext *TwitterSettingsContext::getInstance()
{
	return static_cast<TwitterSettingsContext *>(AppConfigContextBase::getInstance());
}

bool TwitterSettingsContext::isTwitterRestricted()
{
	return (!psnAccountManagerIsMasterAccount() && psnAccountManagerIsTwitterRestricted());
}
