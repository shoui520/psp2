/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): application settings store wrapper (SceAppSettings).
 */
#ifndef PANORAMA_SETTINGS_H
#define PANORAMA_SETTINGS_H

#include <stdint.h>
#include <plugin.h>
#include <std/string>

struct AppSettings;

class PanoramaSettings {
public:
	PanoramaSettings(paf::Plugin *plugin);
	virtual ~PanoramaSettings();

	virtual int Initialize();
	virtual int Terminate();
	virtual int Sync();
	virtual int LoadDefaults();
	virtual int GetInt(const char *key, int defaultValue);
	virtual paf::string GetString(const char *key, const char *defaultValue);
	virtual int SetInt(const char *key, int value);
	virtual int SetString(const char *key, const char *value);

private:
	int OpenSettings();

	paf::Plugin *m_plugin;
	AppSettings *m_settings;
};

#endif /* PANORAMA_SETTINGS_H */
