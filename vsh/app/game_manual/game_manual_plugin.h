/* The functions of the manual's plugin, which the application gives paf itself. */
#ifndef GAME_MANUAL_GAME_MANUAL_PLUGIN_H
#define GAME_MANUAL_GAME_MANUAL_PLUGIN_H

#include <plugin.h>

void GameManualSetParam(paf::Plugin::InitParam2 *param);
void GameManualInit(paf::Plugin *plugin);
void GameManualStart(paf::Plugin *plugin);
void GameManualStop(paf::Plugin *plugin);
void GameManualExit(paf::Plugin *plugin);

#endif
