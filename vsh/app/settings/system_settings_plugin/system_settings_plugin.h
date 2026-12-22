/*
 * SceSettings system_settings_plugin (0x810c1cba..0x810c2f80 CEX):
 * Top-level Settings menu visibility, Flight Mode async toggle (BT/WLAN/WWAN),
 * Parental Controls / Security auth gate, and CEX debug-menu unlock gesture.
 */
#ifndef SETTINGS_SYSTEM_SETTINGS_PLUGIN_H
#define SETTINGS_SYSTEM_SETTINGS_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>

void systemSettingsPluginInit(paf::Plugin *plugin);
#if FW_TYPE_CEX
void systemSettingsPluginStart(paf::Plugin *plugin);
void systemSettingsPluginStop(paf::Plugin *plugin);
#endif
void systemSettingsPluginExit(paf::Plugin *plugin);

#endif /* SETTINGS_SYSTEM_SETTINGS_PLUGIN_H */
