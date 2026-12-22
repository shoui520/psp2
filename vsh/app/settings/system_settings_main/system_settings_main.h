/*
 * SceSettings main orchestrator declarations (vsh/app/settings/system_settings_main).
 */
#ifndef SYSTEM_SETTINGS_MAIN_H
#define SYSTEM_SETTINGS_MAIN_H

#include <scetypes.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <plugin.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*SettingsPrngCallback)(unsigned char *buf, int len);

int settingsPrngSetCallback(SettingsPrngCallback cb);
int settingsPrngHasCallback(void);
int settingsPrngInvokeCallback(unsigned char *buf, int len);
int settingsPrngFips186Step(unsigned char out[20], unsigned char xkey[20],
			    const unsigned char xseed[20]);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus

struct UIManagerCallbacks;
struct SystemSettingsMainInterface;

/* main.cpp helpers */
void settingsModuleLoadStart(void);
void settingsModuleUnload(void);
void settingsWaitModuleLoad(void);

/* system_settings_main.cpp entry points & helpers */
int settingsNetworkInit(void);
int settingsNetworkTerm(void);
void systemSettingsMainInit(paf::Plugin *plugin);
void systemSettingsMainStart(paf::Plugin *plugin);
void systemSettingsMainStop(paf::Plugin *plugin);
void systemSettingsMainExit(paf::Plugin *plugin);

/* Statically-linked settings plugins */
void systemSettingsPluginInit(paf::Plugin *plugin);
#if FW_TYPE_CEX
void systemSettingsPluginStart(paf::Plugin *plugin);
void systemSettingsPluginStop(paf::Plugin *plugin);
#endif

void systemUpdatePluginInit(paf::Plugin *plugin);
void systemUpdatePluginStart(paf::Plugin *plugin);
void systemUpdatePluginStop(paf::Plugin *plugin);
void systemUpdatePluginExit(paf::Plugin *plugin);

void networkSettingsPluginInit(paf::Plugin *plugin);
void networkSettingsPluginStop(paf::Plugin *plugin);

void wifiSettingsPluginInit(paf::Plugin *plugin);
void wifiSettingsPluginStart(paf::Plugin *plugin);
void wifiSettingsPluginExit(paf::Plugin *plugin);

void bluetoothSettingsPluginInit(paf::Plugin *plugin);
void bluetoothSettingsPluginExit(paf::Plugin *plugin);

void telephonySettingsPluginInit(paf::Plugin *plugin);
void telephonySettingsPluginStart(paf::Plugin *plugin);
void telephonySettingsPluginStop(paf::Plugin *plugin);
void telephonySettingsPluginExit(paf::Plugin *plugin);

void psnSettingsPluginInit(paf::Plugin *plugin);
void psnSettingsPluginStart(paf::Plugin *plugin);
void psnSettingsPluginStop(paf::Plugin *plugin);
void psnSettingsPluginExit(paf::Plugin *plugin);

void notificationSettingsPluginInit(paf::Plugin *plugin);
void notificationSettingsPluginExit(paf::Plugin *plugin);

void soundSettingsPluginInit(paf::Plugin *plugin);
void soundSettingsPluginExit(paf::Plugin *plugin);

void locationSettingsPluginInit(paf::Plugin *plugin);
void locationSettingsPluginExit(paf::Plugin *plugin);

void securitySettingsPluginInit(paf::Plugin *plugin);
void securitySettingsPluginStart(paf::Plugin *plugin);
void securitySettingsPluginStop(paf::Plugin *plugin);
void securitySettingsPluginExit(paf::Plugin *plugin);

void datetimeSettingsPluginInit(paf::Plugin *plugin);
void datetimeSettingsPluginStart(paf::Plugin *plugin);
void datetimeSettingsPluginStop(paf::Plugin *plugin);
void datetimeSettingsPluginExit(paf::Plugin *plugin);

void languageSettingsPluginInit(paf::Plugin *plugin);
void languageSettingsPluginStart(paf::Plugin *plugin);
void languageSettingsPluginStop(paf::Plugin *plugin);

void consoleInfoPluginInit(paf::Plugin *plugin);
void consoleInfoPluginStart(paf::Plugin *plugin);
void consoleInfoPluginStop(paf::Plugin *plugin);
void consoleInfoPluginExit(paf::Plugin *plugin);

void resetPluginInit(paf::Plugin *plugin);
void resetPluginExit(paf::Plugin *plugin);

void powersaveSettingsPluginInit(paf::Plugin *plugin);

void iduSettingsPluginInit(paf::Plugin *plugin);
void iduSettingsPluginExit(paf::Plugin *plugin);

void peripheralsSettingsPluginInit(paf::Plugin *plugin);
void peripheralsSettingsPluginExit(paf::Plugin *plugin);

void themeSettingsPluginInit(paf::Plugin *plugin);
void themeSettingsPluginStart(paf::Plugin *plugin);
void themeSettingsPluginStop(paf::Plugin *plugin);
void themeSettingsPluginExit(paf::Plugin *plugin);

void accessibilityPluginInit(paf::Plugin *plugin);
void accessibilityPluginExit(paf::Plugin *plugin);

void debugSettingsPluginInit(paf::Plugin *plugin);
void debugSettingsPluginStart(paf::Plugin *plugin);
void debugSettingsPluginStop(paf::Plugin *plugin);
void debugSettingsPluginExit(paf::Plugin *plugin);

#if FW_TYPE_TOOL
void emprSettingsPluginInit(paf::Plugin *plugin);
void emprSettingsPluginStart(paf::Plugin *plugin);
void emprSettingsPluginStop(paf::Plugin *plugin);
void emprSettingsPluginExit(paf::Plugin *plugin);
#endif

#endif /* __cplusplus */

#endif /* SYSTEM_SETTINGS_MAIN_H */
