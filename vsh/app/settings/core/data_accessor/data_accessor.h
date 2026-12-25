/*
 * Where the settings UI reads and writes the values its elements show (the settings core's
 * data_accessor directory): an application's own settings store here. Class and method names
 * are ours.
 */
#ifndef APP_SETTINGS_DATA_ACCESSOR_H
#define APP_SETTINGS_DATA_ACCESSOR_H

#include <stddef.h>
#include <scetypes.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include "app_settings_error.h"

class AppSettings;

/* the values by key, from wherever the settings live */
class DataAccessor {
public:
	virtual ~DataAccessor()
	{
	}

	/* the slots around initialize and terminate are not used by the application store; their
	   names are ours */
	virtual int create() = 0;
	virtual int initialize(paf::common::SharedPtr<paf::File> xmlFile, SceInt32 option) = 0;
	/* the UI passes 1 as option, which neither the registry nor the application store reads */
	virtual int getString(const char *key, char *buf, SceSize size, SceInt32 option) = 0;
	virtual int getInt(const char *key, SceInt32 *value, SceInt32 option = 1) = 0;
	virtual int getBool(const char *key, bool *value) = 0;
	virtual int getBinary(const char *key, void *buf, SceSize size) = 0;
	virtual int setString(const char *key, const char *value) = 0;
	virtual int setInt(const char *key, SceInt32 value) = 0;
	virtual int setBool(const char *key, bool value) = 0;
	virtual int setBinary(const char *key, const void *data, SceSize size) = 0;
	virtual int terminate() = 0;
#ifdef SYSTEM_SETTINGS_CORE
	virtual int remove(const char *category) = 0;
#else
	virtual int remove() = 0;
#endif
};

/* the application's settings store (AppSettings::getInstance on the settings XML) */
class AppSettingsDataAccessor : public DataAccessor {
public:
	AppSettingsDataAccessor()
	{
		m_settings = NULL;
	}

	virtual int create()
	{
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	}

	virtual int initialize(paf::common::SharedPtr<paf::File> xmlFile, SceInt32 option);
	virtual int getString(const char *key, char *buf, SceSize size, SceInt32 option);
	virtual int getInt(const char *key, SceInt32 *value, SceInt32 option = 1);
	virtual int getBool(const char *key, bool *value);
	virtual int getBinary(const char *key, void *buf, SceSize size);
	virtual int setString(const char *key, const char *value);
	virtual int setInt(const char *key, SceInt32 value);
	virtual int setBool(const char *key, bool value);
	virtual int setBinary(const char *key, const void *data, SceSize size);
	virtual int terminate();

#ifdef SYSTEM_SETTINGS_CORE
	virtual int remove(const char *category)
#else
	virtual int remove()
#endif
	{
		return SCE_APP_SETTINGS_ERROR_NOT_INITIALIZED;
	}

	AppSettings *m_settings;
};

#endif
