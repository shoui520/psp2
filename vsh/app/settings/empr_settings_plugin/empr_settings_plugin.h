/*
 * EMPR settings plugin (TOOL-only, 0x8104e48c..0x81051a20 TOOL).
 */
#ifndef EMPR_SETTINGS_PLUGIN_H
#define EMPR_SETTINGS_PLUGIN_H

#if FW_TYPE_TOOL

#include <plugin.h>

void emprSettingsPluginInit(paf::Plugin *plugin);
void emprSettingsPluginStart(paf::Plugin *plugin);
void emprSettingsPluginStop(paf::Plugin *plugin);
void emprSettingsPluginExit(paf::Plugin *plugin);

#endif /* FW_TYPE_TOOL */

#endif /* EMPR_SETTINGS_PLUGIN_H */
