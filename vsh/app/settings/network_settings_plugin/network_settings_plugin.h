/*
 * SceSettings network_settings_plugin (0x8105d834..0x8105e43a CEX):
 * Network settings top menu: telephony visibility/state, Wi-Fi vs Dolce Wi-Fi,
 * internet connection status/test gating, and secret telephony_cs gesture unlock.
 */
#ifndef SETTINGS_NETWORK_SETTINGS_PLUGIN_H
#define SETTINGS_NETWORK_SETTINGS_PLUGIN_H

#include <plugin.h>

void networkSettingsPluginInit(paf::Plugin *plugin);
void networkSettingsPluginExit(paf::Plugin *plugin);

#endif /* SETTINGS_NETWORK_SETTINGS_PLUGIN_H */
