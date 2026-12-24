/*
 * An application's settings, kept as values by name: SafeMemSettings keeps them in the
 * application's safe memory. "SafeMemSettings" is Sony's (its semaphore and its jobs name it);
 * the other names are ours.
 */
#ifndef SAFE_MEM_SETTINGS_H
#define SAFE_MEM_SETTINGS_H

#include <stddef.h>
#include <stdint.h>
#include <std/map>
#include <std/string>
#include <job/job.h>
#include "setting_value.h"

typedef paf::map<paf::string, SettingValue> SettingMap;

class SettingsBase {
public:
	virtual ~SettingsBase()
	{
	}

	virtual int32_t Load() = 0;
	virtual int32_t Save() = 0;
	virtual int32_t SaveAsync(paf::job::JobQueue *queue) = 0;

	virtual int32_t Reset()
	{
		return 0;
	}

	virtual int32_t GetInt(const char *name, int32_t defaultValue) = 0;
	virtual paf::string GetString(const char *name, const char *defaultValue) = 0;
	virtual int32_t SetInt(const char *name, int32_t value) = 0;
	virtual int32_t SetString(const char *name, const char *value) = 0;
};

class SafeMemSettings : public SettingsBase {
public:
	SafeMemSettings();
	virtual ~SafeMemSettings();

	virtual int32_t Load();
	virtual int32_t Save();
	virtual int32_t SaveAsync(paf::job::JobQueue *queue);
	virtual int32_t GetInt(const char *name, int32_t defaultValue);
	virtual paf::string GetString(const char *name, const char *defaultValue);
	virtual int32_t SetInt(const char *name, int32_t value);
	virtual int32_t SetString(const char *name, const char *value);

	SettingMap m_values;
};

#endif
