/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): application settings store wrapper (SceAppSettings).
 */
#ifndef PANORAMA_SETTINGS_H
#define PANORAMA_SETTINGS_H

#include <stdint.h>
#include <plugin.h>
#include <std/string>
#include <vsh/app/kids_app/safe_mem_settings.h>

struct AppSettings;

class PanoramaSettings : public SettingsBase {
public:
	PanoramaSettings(paf::Plugin *plugin);
	virtual ~PanoramaSettings();

	virtual int32_t Load();
	virtual int32_t Save();
	virtual int32_t SaveAsync(paf::job::JobQueue *queue);
	virtual int32_t Reset();
	virtual int32_t GetInt(const char *key, int32_t defaultValue);
	virtual paf::string GetString(const char *key, const char *defaultValue);
	virtual int32_t SetInt(const char *key, int32_t value);
	virtual int32_t SetString(const char *key, const char *value);

private:
	int OpenSettings();

	paf::Plugin *m_plugin;
	AppSettings *m_settings;
};

#endif /* PANORAMA_SETTINGS_H */
