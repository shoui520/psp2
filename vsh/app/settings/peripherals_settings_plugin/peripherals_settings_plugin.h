/*
 * SceSettings peripherals_settings_plugin (0x810617c6..0x810639d6 CEX):
 * Peripherals settings (wireless controller port assign, vibration,
 * BD remote control registration, external keyboard settings).
 */
#ifndef SETTINGS_PERIPHERALS_SETTINGS_PLUGIN_H
#define SETTINGS_PERIPHERALS_SETTINGS_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>

void peripheralsSettingsPluginInit(paf::Plugin *plugin);
void peripheralsSettingsPluginExit(paf::Plugin *plugin);

#endif /* SETTINGS_PERIPHERALS_SETTINGS_PLUGIN_H */
