/* The manual's plugin: it starts the application's work and ends it. */
#include "game_manual_plugin.h"
#include "manual.h"

using namespace paf;

#define MANUAL_DRAW_PRIORITY	70

void GameManualSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = MANUAL_DRAW_PRIORITY;
	param->surface_pool_size = 0;
}

void GameManualInit(Plugin *plugin)
{
}

void GameManualStart(Plugin *plugin)
{
	if (ManualApp::Start(plugin) < 0) {
		ManualApp::Stop();
		plugin->PageCloseAll();
		Plugin::UnloadAsync("game_manual_plugin", NULL, Plugin::LoadUnloadOption_None);
	}
}

void GameManualStop(Plugin *plugin)
{
	plugin->PageCloseAll();
}

void GameManualExit(Plugin *plugin)
{
	ManualApp::Stop();
}
