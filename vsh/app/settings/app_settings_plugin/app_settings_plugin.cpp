/*
 * SceAppSettings's settings store (0x8100057A..0x81001588): the instance an application gets with
 * AppSettings::getInstance, the values read and written by key under the module's mutex, each
 * write flushed to the INI file or the safe memory area.
 */
#include <stddef.h>
#include <std/new>
#include <std/string.h>
#include <std/ctype.h>
#include <thread/thread.h>
#include <plugin.h>
#include <vsh/app/common/include/ini_file_processor/ini_file_processor.h>
#include "app_settings_internal.h"
#include "ui_manager.h"

/* a key: at most 127 letters, digits, '_' and '/' */
#define APP_SETTINGS_KEY_MAX_LENGTH	127
#define PAF_CTYPE_ALNUM			7	/* upper, lower and digit */

/* the settings UI, made by the plugin's init; shown between show and its term callback */
static UIManager *s_uiManager = NULL;
static bool s_shown = false;
static AppSettingsTermCallback s_termCallback = NULL;
static UIManagerCallbacks s_callbacks;

extern "C" int SceAppSettings_984AF519(const AppSettingsInitParam *param, AppSettings **instance);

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

/*
 * The interface paf::Plugin::GetInterface(1) gives the application: each call fails before the
 * plugin's init made the settings UI.
 */
static int appSettingsShow(const AppSettingsInterfaceCallbacks *callbacks);
static int appSettingsCloseAllPages();

static int appSettingsOpen(paf::common::SharedPtr<paf::File> xmlFile, const char *pageId)
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return s_uiManager->open(xmlFile, pageId, 0);
}

static int appSettingsBackToPage(const char *pageId)
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::backToPage(pageId, false);
}

static int appSettingsAddElement(const char *afterId, Element *element)
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::addElement(afterId, element);
}

static int appSettingsRemoveElement(const char *elementId)
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::removeElement(elementId);
}

static int appSettingsReloadElement(const char *elementId)
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::reloadElement(elementId, false);
}

static int appSettingsEnableElement(const char *elementId)
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::enableElement(elementId);
}

static int appSettingsDisableElement(const char *elementId)
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::disableElement(elementId);
}

static int appSettingsReloadPage()
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::reloadPage(false, NULL);
}

static int appSettingsReloadPage2()
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::reloadPage2(false);
}

static int appSettingsSetFooterButtonStatus(SceInt32 status, const char *buttonId)
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::setFooterButtonStatus(status, buttonId);
}

/* no settings UI: no button */
static paf::ui::Button *appSettingsAddFooterButton(const char *buttonId, paf::wstring *label,
						   SceInt32 position)
{
	if (s_uiManager == NULL)
		return NULL;
	return UIManager::addFooterButton(buttonId, label, position);
}

static int appSettingsShowFooter()
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::showFooter();
}

static int appSettingsHideFooter()
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::hideFooter();
}

static int appSettingsShowBackButton()
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::showBackButton();
}

static int appSettingsHideBackButton()
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::hideBackButton();
}

static int appSettingsEditText(const char *elementId)
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	return UIManager::editText(elementId);
}

/* the interface's table (slot names from ScePaf-RE's app_settings.h) */
struct AppSettingsInterface {
	int (*show)(const AppSettingsInterfaceCallbacks *callbacks);
	int (*open)(paf::common::SharedPtr<paf::File> xmlFile, const char *pageId);
	int (*backToPage)(const char *pageId);
	int (*addElement)(const char *afterId, Element *element);
	int (*removeElement)(const char *elementId);
	int (*reloadElement)(const char *elementId);
	int (*enableElement)(const char *elementId);
	int (*disableElement)(const char *elementId);
	int (*reloadPage)();
	int (*reloadPage2)();
	int (*setFooterButtonStatus)(SceInt32 status, const char *buttonId);
	paf::ui::Button *(*addFooterButton)(const char *buttonId, paf::wstring *label,
					    SceInt32 position);
	int (*showFooter)();
	int (*hideFooter)();
	int (*showBackButton)();
	int (*hideBackButton)();
	int (*editText)(const char *elementId);
	int (*closeAllPages)();
};

static AppSettingsInterface s_interface = {
	appSettingsShow,
	appSettingsOpen,
	appSettingsBackToPage,
	appSettingsAddElement,
	appSettingsRemoveElement,
	appSettingsReloadElement,
	appSettingsEnableElement,
	appSettingsDisableElement,
	appSettingsReloadPage,
	appSettingsReloadPage2,
	appSettingsSetFooterButtonStatus,
	appSettingsAddFooterButton,
	appSettingsShowFooter,
	appSettingsHideFooter,
	appSettingsShowBackButton,
	appSettingsHideBackButton,
	appSettingsEditText,
	appSettingsCloseAllPages
};

/* the plugin's pre-init, start and stop steps: nothing to do */
extern "C" void SceAppSettings_B3935DD3(paf::Plugin *plugin)
{
}

/* the plugin's init: the settings UI made and the interface set */
extern "C" void SceAppSettings_D906433B(paf::Plugin *plugin)
{
	s_termCallback = NULL;
	sce_paf_memset(&s_callbacks, 0, sizeof(s_callbacks));
	s_uiManager = new UIManager();
	s_shown = false;
	plugin->SetInterface(1, &s_interface);
}

extern "C" void SceAppSettings_ED46CAFD(paf::Plugin *plugin)
{
}

extern "C" void SceAppSettings_D58DE5C7(paf::Plugin *plugin)
{
}

/* the plugin's exit: the settings UI deleted */
extern "C" void SceAppSettings_2CE1780F(paf::Plugin *plugin)
{
	if (s_uiManager != NULL) {
		delete s_uiManager;
		s_uiManager = NULL;
	}
}

/* the settings UI ended: torn down, then the application's own term callback */
static void appSettingsOnTerm(SceInt32 result)
{
	if (s_uiManager != NULL)
		s_uiManager->terminate();
	s_shown = false;
	if (s_termCallback != NULL)
		s_termCallback(result);
}

/* the settings UI shown on app_settings_plugin from the settings XML getInstance was given */
static int appSettingsShow(const AppSettingsInterfaceCallbacks *callbacks)
{
	AppSettings *settings;
	int ret;

	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	if (s_shown)
		return SCE_OK;

	s_callbacks.onStartPageTransition = callbacks->onStartPageTransition;
	s_callbacks.onPageActivate = callbacks->onPageActivate;
	s_callbacks.onPageDeactivate = callbacks->onPageDeactivate;
	s_callbacks.onCheckVisible = callbacks->onCheckVisible;
	s_callbacks.onPreCreate = callbacks->onPreCreate;
	s_callbacks.onPostCreate = callbacks->onPostCreate;
	s_callbacks.onPress = callbacks->onPress;
	s_callbacks.onPress2 = callbacks->onPress2;
	s_callbacks.onTerm = appSettingsOnTerm;
	s_callbacks.onGetString = callbacks->onGetString;
	s_callbacks.onGetSurface = callbacks->onGetSurface;
	s_termCallback = callbacks->onTerm;

	ret = s_uiManager->setup(paf::Plugin::Find("app_settings_plugin"), &s_callbacks);
	if (ret != SCE_OK)
		return ret;

	SceAppSettings_984AF519(NULL, &settings);
	paf::common::SharedPtr<paf::File> xmlFile = settings->m_xmlFile;
	ret = s_uiManager->open(xmlFile, NULL, 0);
	if (ret != SCE_OK)
		return ret;
	s_shown = true;
	return SCE_OK;
}

static int appSettingsCloseAllPages()
{
	if (s_uiManager == NULL)
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	if (!s_shown)
		return SCE_OK;
	return s_uiManager->closeAllPages();
}

AppSettingsAllocFunc g_appSettingsAlloc = NULL;
AppSettingsReallocFunc g_appSettingsRealloc = NULL;
AppSettingsFreeFunc g_appSettingsFree = NULL;

static AppSettings s_appSettings;
static paf::thread::RMutex s_appSettingsMutex("SceSettingsAppSettingsLwMutex", 0);

static int setDefaultValue(const char *key, const char *defaultValue, void *arg);

static inline int checkKey(const char *key)
{
	if (sce_paf_strlen(key) > APP_SETTINGS_KEY_MAX_LENGTH)
		return SCE_APP_SETTINGS_ERROR_KEY_TOO_LONG;
	if (key[0] == '\0')
		return SCE_APP_SETTINGS_ERROR_BAD_KEY;
	for (const SceUChar8 *p = (const SceUChar8 *)key; *p != '\0'; p++) {
		if ((sce_paf_look_ctype_table(*p) & PAF_CTYPE_ALNUM) == 0 && *p != '_' && *p != '/')
			return SCE_APP_SETTINGS_ERROR_BAD_KEY;
	}
	return SCE_OK;
}

/* the settings XML read through the parser, each default passed to setDefaultValue */
inline int AppSettings::parseDefaults()
{
	AppSettingsXmlParser parser;
	int ret;

	ret = parser.initialize();
	if (ret != SCE_OK)
		return ret;
	ret = parser.parse(m_xmlFile, setDefaultValue, this);
	if (ret != SCE_OK)
		return ret;
	return parser.terminate();
}

/* the settings XML's defaults written for the keys the file does not have yet */
int AppSettings::loadDefaults()
{
	int ret;

	s_appSettingsMutex.Lock();
	if (m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	if (m_xmlFile.get() == NULL) {
		ret = SCE_OK;
	} else {
		ret = parseDefaults();
		m_accessor->flush();
	}
	s_appSettingsMutex.Unlock();
	return ret;
}

inline int AppSettings::recreate()
{
	int ret;

	s_appSettingsMutex.Lock();
	if (m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = m_accessor->create(0);
	if (ret != SCE_OK) {
		s_appSettingsMutex.Unlock();
		return ret;
	}
	ret = m_accessor->open(0);
	if (ret != SCE_OK) {
		s_appSettingsMutex.Unlock();
		return ret;
	}
	ret = loadDefaults();
	if (ret != SCE_OK) {
		s_appSettingsMutex.Unlock();
		return ret;
	}
	s_appSettingsMutex.Unlock();
	return SCE_OK;
}

inline void AppSettings::terminate()
{
	if (m_path != NULL)
		m_path = NULL;
	if (m_accessor != NULL) {
		m_accessor->close();
		m_accessor->~IniFileAccessor();
		AppSettingsFree(m_accessor);
		m_accessor = NULL;
	}
	if (m_xmlFile.get() != NULL)
		m_xmlFile->Close();
	g_appSettingsAlloc = NULL;
	g_appSettingsRealloc = NULL;
	g_appSettingsFree = NULL;
	m_initialized = false;
}

int AppSettings::initialize(const AppSettingsInitParam *param)
{
	int ret;

	s_appSettingsMutex.Lock();
	if (param == NULL || param->alloc == NULL || param->realloc == NULL ||
	    param->free == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	}
	g_appSettingsAlloc = param->alloc;
	g_appSettingsRealloc = param->realloc;
	g_appSettingsFree = param->free;
	m_xmlFile = param->xmlFile;
	m_path = param->safeMemorySize != 0 ? "" : "savedata0:settings.ini";

	void *mem = AppSettingsAlloc(sizeof(IniFileAccessor));
	if (mem == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NO_MEMORY;
	}
	m_accessor = new (mem) IniFileAccessor(m_path, AppSettingsAlloc, AppSettingsFree,
					       param->safeMemoryOffset, param->safeMemorySize);

	if (m_accessor->isExist() == true) {
		ret = m_accessor->open(0);
		if (ret != SCE_OK) {
			s_appSettingsMutex.Unlock();
			return ret;
		}
		ret = loadDefaults();
		if (ret != SCE_OK) {
			s_appSettingsMutex.Unlock();
			return ret;
		}
	} else {
		ret = recreate();
		if (ret != SCE_OK) {
			s_appSettingsMutex.Unlock();
			return ret;
		}
	}
	m_initialized = true;
	s_appSettingsMutex.Unlock();
	return SCE_OK;
}

/* AppSettings::getInstance: the store, set up on the first call */
extern "C" int SceAppSettings_984AF519(const AppSettingsInitParam *param, AppSettings **instance)
{
	int ret;

	s_appSettingsMutex.Lock();
	if (s_appSettings.m_initialized == true) {
		s_appSettings.m_refCount++;
		*instance = &s_appSettings;
		s_appSettingsMutex.Unlock();
		return SCE_OK;
	}
	s_appSettings.m_refCount++;
	ret = s_appSettings.initialize(param);
	if (ret != SCE_OK) {
		s_appSettings.m_refCount--;
		s_appSettings.terminate();
		s_appSettingsMutex.Unlock();
		return ret;
	}
	*instance = &s_appSettings;
	s_appSettingsMutex.Unlock();
	return SCE_OK;
}

/* the instance given back: the store ends with the last one */
extern "C" int SceAppSettings_1C135375(AppSettings *settings)
{
	s_appSettingsMutex.Lock();
	if (settings->m_initialized) {
		if (--settings->m_refCount == 0)
			settings->terminate();
	}
	s_appSettingsMutex.Unlock();
	return SCE_OK;
}

/* getInt: the default on any error */
extern "C" int SceAppSettings_EC529AF7(AppSettings *settings, const char *key, SceInt32 *value,
				       SceInt32 defaultValue)
{
	int ret;

	if (key == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->getInt(NULL, key, value);
	if (ret != SCE_OK)
		*value = defaultValue;
	s_appSettingsMutex.Unlock();
	return ret;
}

/* getDouble */
extern "C" int SceAppSettings_67E4365B(AppSettings *settings, const char *key, double *value,
				       double defaultValue)
{
	int ret;

	if (key == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->getDouble(NULL, key, value);
	if (ret != SCE_OK)
		*value = defaultValue;
	s_appSettingsMutex.Unlock();
	return ret;
}

/* getBool */
extern "C" int SceAppSettings_67FD397D(AppSettings *settings, const char *key, bool *value,
				       bool defaultValue)
{
	int ret;

	if (key == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->getBool(NULL, key, value);
	if (ret != SCE_OK)
		*value = defaultValue;
	s_appSettingsMutex.Unlock();
	return ret;
}

/* getString: the default (or an empty string) on any error */
extern "C" int SceAppSettings_1E1BE36B(AppSettings *settings, const char *key, char *buf,
				       SceSize size, const char *defaultValue)
{
	int ret;

	if (key == NULL || buf == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->getString(NULL, key, buf, size);
	if (ret != SCE_OK) {
		if (defaultValue != NULL) {
			if (size < sce_paf_strlen(defaultValue) + 1) {
				s_appSettingsMutex.Unlock();
				return SCE_APP_SETTINGS_ERROR_BUFFER_TOO_SMALL;
			}
			sce_paf_strncpy(buf, defaultValue, size);
			buf[size - 1] = '\0';
		} else {
			buf[0] = '\0';
		}
	}
	s_appSettingsMutex.Unlock();
	return ret;
}

/* getBinary: the default (or zeros) on any error */
extern "C" int SceAppSettings_A621DCAE(AppSettings *settings, const char *key, void *buf,
				       SceSize size, const void *defaultValue, SceSize defaultSize)
{
	int ret;

	if (key == NULL || buf == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->getBinary(NULL, key, buf, size);
	if (ret != SCE_OK) {
		if (defaultValue != NULL) {
			if (size < defaultSize) {
				s_appSettingsMutex.Unlock();
				return SCE_APP_SETTINGS_ERROR_BUFFER_TOO_SMALL;
			}
			sce_paf_memcpy(buf, defaultValue, defaultSize);
		} else {
			sce_paf_memset(buf, 0, size);
		}
	}
	s_appSettingsMutex.Unlock();
	return ret;
}

/* setInt */
extern "C" int SceAppSettings_272D902F(AppSettings *settings, const char *key, SceInt32 value)
{
	int ret;

	if (key == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->setInt(NULL, key, value);
	settings->m_accessor->flush();
	s_appSettingsMutex.Unlock();
	return ret;
}

/* setDouble */
extern "C" int SceAppSettings_D1FDF0EB(AppSettings *settings, const char *key, double value)
{
	int ret;

	if (key == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->setDouble(NULL, key, value);
	settings->m_accessor->flush();
	s_appSettingsMutex.Unlock();
	return ret;
}

/* setBool */
extern "C" int SceAppSettings_562213F4(AppSettings *settings, const char *key, bool value)
{
	int ret;

	if (key == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->setBool(NULL, key, value);
	settings->m_accessor->flush();
	s_appSettingsMutex.Unlock();
	return ret;
}

/* setString */
extern "C" int SceAppSettings_9D20A196(AppSettings *settings, const char *key, const char *value)
{
	int ret;

	if (key == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->setString(NULL, key, value);
	settings->m_accessor->flush();
	s_appSettingsMutex.Unlock();
	return ret;
}

/* setBinary */
extern "C" int SceAppSettings_0002F53E(AppSettings *settings, const char *key, const void *data,
				       SceSize size)
{
	int ret;

	if (key == NULL || data == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->setBinary(NULL, key, data, size);
	settings->m_accessor->flush();
	s_appSettingsMutex.Unlock();
	return ret;
}

/* remove */
extern "C" int SceAppSettings_A749C13E(AppSettings *settings, const char *key)
{
	int ret;

	if (key == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = checkKey(key);
	if (ret != SCE_OK)
		return ret;
	s_appSettingsMutex.Lock();
	if (!settings->m_initialized || settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->remove(NULL, key);
	settings->m_accessor->flush();
	s_appSettingsMutex.Unlock();
	return ret;
}

/* reset: the file closed, made again with only the defaults, and closed */
extern "C" int SceAppSettings_75E3F651(AppSettings *settings)
{
	int ret;

	s_appSettingsMutex.Lock();
	if (!settings->m_initialized) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	if (settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->close();
	if (ret != SCE_OK) {
		s_appSettingsMutex.Unlock();
		return ret;
	}
	ret = settings->recreate();
	if (ret != SCE_OK) {
		s_appSettingsMutex.Unlock();
		return ret;
	}
	ret = settings->m_accessor->close();
	if (ret != SCE_OK) {
		s_appSettingsMutex.Unlock();
		return ret;
	}
	s_appSettingsMutex.Unlock();
	return SCE_OK;
}

AppSettings::AppSettings()
{
	m_initialized = false;
	m_path = NULL;
	m_accessor = NULL;
	m_refCount = 0;
}

AppSettings::~AppSettings()
{
	terminate();
}

/* the XML parser's callback: a key the file does not have yet gets its default */
static int setDefaultValue(const char *key, const char *defaultValue, void *arg)
{
	AppSettings *settings = (AppSettings *)arg;
	char value[16];
	int ret;

	if (key == NULL || defaultValue == NULL || settings == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	s_appSettingsMutex.Lock();
	if (settings->m_accessor == NULL) {
		s_appSettingsMutex.Unlock();
		return SCE_APP_SETTINGS_ERROR_NOT_OPEN;
	}
	ret = settings->m_accessor->getString(NULL, key, value, sizeof(value));
	if (ret == SCE_OK || ret == SCE_INI_FILE_PROCESSOR_ERROR_BUFFER_TOO_SMALL ||
	    ret == SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE) {
		s_appSettingsMutex.Unlock();
		return SCE_OK;
	}
	if (ret == SCE_INI_FILE_PROCESSOR_ERROR_NO_SUCH_KEY)
		ret = settings->m_accessor->setString(NULL, key, defaultValue);
	s_appSettingsMutex.Unlock();
	return ret;
}
