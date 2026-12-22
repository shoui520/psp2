#ifndef TELEPHONY_SETTINGS_PLUGIN_H
#define TELEPHONY_SETTINGS_PLUGIN_H

#include <plugin.h>

void telephonySettingsPluginInit(paf::Plugin *plugin);
void telephonySettingsPluginStart(paf::Plugin *plugin);
void telephonySettingsPluginStop(paf::Plugin *plugin);
void telephonySettingsPluginExit(paf::Plugin *plugin);

#endif /* TELEPHONY_SETTINGS_PLUGIN_H */
