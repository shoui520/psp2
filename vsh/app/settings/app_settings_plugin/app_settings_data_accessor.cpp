/*
 * The settings UI's values from the application's settings store (0x81018134..0x810183c4): the
 * store opened on the settings XML with paf's heap, each value read and written through the
 * module's exports.
 */
#include <stddef.h>
#include <std/stdlib.h>
#include "app_settings_internal.h"
#include "data_accessor.h"

/* the store's exports (app_settings_plugin.cpp) */
extern "C" {
int SceAppSettings_984AF519(const AppSettingsInitParam *param, AppSettings **instance);
int SceAppSettings_1C135375(AppSettings *settings);
int SceAppSettings_EC529AF7(AppSettings *settings, const char *key, SceInt32 *value,
			    SceInt32 defaultValue);
int SceAppSettings_67FD397D(AppSettings *settings, const char *key, bool *value,
			    bool defaultValue);
int SceAppSettings_1E1BE36B(AppSettings *settings, const char *key, char *buf, SceSize size,
			    const char *defaultValue);
int SceAppSettings_A621DCAE(AppSettings *settings, const char *key, void *buf, SceSize size,
			    const void *defaultValue, SceSize defaultSize);
int SceAppSettings_272D902F(AppSettings *settings, const char *key, SceInt32 value);
int SceAppSettings_562213F4(AppSettings *settings, const char *key, bool value);
int SceAppSettings_9D20A196(AppSettings *settings, const char *key, const char *value);
int SceAppSettings_0002F53E(AppSettings *settings, const char *key, const void *data,
			    SceSize size);
}

/* the safe memory area the UI's store keeps its values in */
#define APP_SETTINGS_DATA_SAFE_MEMORY_OFFSET	0xF000
#define APP_SETTINGS_DATA_SAFE_MEMORY_SIZE	0x1000

static void *appSettingsDataAlloc(SceSize size);
static void *appSettingsDataRealloc(void *ptr, SceSize size);
static void appSettingsDataFree(void *ptr);

int AppSettingsDataAccessor::initialize(paf::common::SharedPtr<paf::File> xmlFile, SceInt32 option)
{
	AppSettingsInitParam param = {
		xmlFile,
		appSettingsDataAlloc,
		appSettingsDataRealloc,
		appSettingsDataFree,
		APP_SETTINGS_DATA_SAFE_MEMORY_OFFSET,
		APP_SETTINGS_DATA_SAFE_MEMORY_SIZE
	};
	int ret;

	ret = SceAppSettings_984AF519(&param, &m_settings);
	if (ret != SCE_OK)
		return ret;
	return SCE_OK;
}

int AppSettingsDataAccessor::getString(const char *key, char *buf, SceSize size, SceInt32 option)
{
	if (key == NULL || buf == NULL || size == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	if (m_settings == NULL)
		return SCE_APP_SETTINGS_ERROR_ACCESSOR_NOT_OPEN;
	return SceAppSettings_1E1BE36B(m_settings, key, buf, size, NULL);
}

int AppSettingsDataAccessor::getInt(const char *key, SceInt32 *value, SceInt32 option)
{
	if (key == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	if (m_settings == NULL)
		return SCE_APP_SETTINGS_ERROR_ACCESSOR_NOT_OPEN;
	return SceAppSettings_EC529AF7(m_settings, key, value, -1);
}

int AppSettingsDataAccessor::getBool(const char *key, bool *value)
{
	if (key == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	if (m_settings == NULL)
		return SCE_APP_SETTINGS_ERROR_ACCESSOR_NOT_OPEN;
	return SceAppSettings_67FD397D(m_settings, key, value, false);
}

int AppSettingsDataAccessor::getBinary(const char *key, void *buf, SceSize size)
{
	if (key == NULL || buf == NULL || size == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	if (m_settings == NULL)
		return SCE_APP_SETTINGS_ERROR_ACCESSOR_NOT_OPEN;
	return SceAppSettings_A621DCAE(m_settings, key, buf, size, NULL, 0);
}

int AppSettingsDataAccessor::setString(const char *key, const char *value)
{
	if (key == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	if (m_settings == NULL)
		return SCE_APP_SETTINGS_ERROR_ACCESSOR_NOT_OPEN;
	return SceAppSettings_9D20A196(m_settings, key, value);
}

int AppSettingsDataAccessor::setInt(const char *key, SceInt32 value)
{
	if (key == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	if (m_settings == NULL)
		return SCE_APP_SETTINGS_ERROR_ACCESSOR_NOT_OPEN;
	return SceAppSettings_272D902F(m_settings, key, value);
}

int AppSettingsDataAccessor::setBool(const char *key, bool value)
{
	if (key == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	if (m_settings == NULL)
		return SCE_APP_SETTINGS_ERROR_ACCESSOR_NOT_OPEN;
	return SceAppSettings_562213F4(m_settings, key, value);
}

int AppSettingsDataAccessor::setBinary(const char *key, const void *data, SceSize size)
{
	if (key == NULL || data == NULL || size == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	if (m_settings == NULL)
		return SCE_APP_SETTINGS_ERROR_ACCESSOR_NOT_OPEN;
	return SceAppSettings_0002F53E(m_settings, key, data, size);
}

int AppSettingsDataAccessor::terminate()
{
	if (m_settings == NULL)
		return SCE_APP_SETTINGS_ERROR_ACCESSOR_NOT_OPEN;
	SceAppSettings_1C135375(m_settings);
	return SCE_OK;
}

static void *appSettingsDataAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

static void *appSettingsDataRealloc(void *ptr, SceSize size)
{
	return sce_paf_realloc(ptr, size);
}

static void appSettingsDataFree(void *ptr)
{
	sce_paf_free(ptr);
}
