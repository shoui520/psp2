#include <scetypes.h>
#include <thread/thread.h>
#include "app_settings_internal.h"
#include "ui_manager.h"

extern "C" int module_start(SceSize arglen, const void *argp)
{
	appSettingsRunInitArray();
	return SCE_OK;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	appSettingsRunFiniArray();
	return SCE_OK;
}

/* Wait for the final input lock to be released. */
extern "C" SceInt32 SceSystemSettingsCore_810AF733(const SceInt32 *count)
{
	while (*count > 0)
		paf::thread::Sleep(16);
	return *count;
}

extern "C" SceInt32 SceSystemSettingsCore_D289975C()
{
	return UIManager::s_instance->m_pageStack->getPage(0)->m_footerState;
}

extern "C" DataAccessor *SceSystemSettingsCore_51A8F9FA()
{
	return UIManager::s_instance->m_dataAccessor;
}

extern "C" SceInt32 *SceSystemSettingsCore_5666E5C5()
{
	return UIManager::s_instance->m_inputLock;
}

extern "C" const char *SceSystemSettingsCore_0277BC7A()
{
	return UIManager::s_instance->m_pageStack->getPage(0)->m_pageId.c_str();
}
