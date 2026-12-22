/*
 * system_update_plugin.h: SceSettings system_update_plugin entry points
 * and plugin interface registration.
 */
#ifndef SYSTEM_UPDATE_PLUGIN_H
#define SYSTEM_UPDATE_PLUGIN_H

#include <plugin.h>

void systemUpdatePluginSetParam(paf::Plugin::InitParam2 *param);
void systemUpdatePluginOnStart(paf::Plugin *plugin);
void systemUpdatePluginOnStartAfter(paf::Plugin *plugin);
void systemUpdatePluginOnStop(paf::Plugin *plugin);
void systemUpdatePluginOnExit(paf::Plugin *plugin);

#endif
