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
	  m_appInfoClient(NULL),
	  m_needReload(false)
{
	m_appInfoClient = new AppInfoSClientG();
	if (m_appInfoClient != NULL)
		m_appInfoClient->Initialize();
}

TwitterSettingsContext::~TwitterSettingsContext()
{
	if (m_appInfoClient != NULL) {
		m_appInfoClient->Terminate();
		delete m_appInfoClient;
		m_appInfoClient = NULL;
	}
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

bool TwitterSettingsContext::isTwitterRestricted()
{
	return (!psnAccountManagerIsMasterAccount() && psnAccountManagerIsTwitterRestricted());
}
