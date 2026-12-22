/*
 * SceSettings psn_settings_plugin — public plugin lifecycle entrypoints
 * (0x81065514..0x810655ba CEX).
 */
#ifndef VSH_APP_SETTINGS_PSN_SETTINGS_PLUGIN_H
#define VSH_APP_SETTINGS_PSN_SETTINGS_PLUGIN_H

namespace paf {
class Plugin;
}

void psnSettingsPluginInit(paf::Plugin *plugin);
void psnSettingsPluginStart(paf::Plugin *plugin);
void psnSettingsPluginStop(paf::Plugin *plugin);
void psnSettingsPluginExit(paf::Plugin *plugin);

#endif /* VSH_APP_SETTINGS_PSN_SETTINGS_PLUGIN_H */
