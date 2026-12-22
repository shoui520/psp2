/*
 * IDU settings plugin — plugin lifecycle and UI callbacks
 * (0x8104a01c..0x8104d440 CEX).
 */
#ifndef IDU_SETTINGS_PLUGIN_IDU_SETTINGS_PLUGIN_H
#define IDU_SETTINGS_PLUGIN_IDU_SETTINGS_PLUGIN_H

#include <plugin.h>

void iduSettingsPluginInit(paf::Plugin *plugin);
void iduSettingsPluginStop(paf::Plugin *plugin);

#endif /* IDU_SETTINGS_PLUGIN_IDU_SETTINGS_PLUGIN_H */
