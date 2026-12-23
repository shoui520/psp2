/* The checker's plugin: it starts the application's work and ends it. */
#include "checker.h"
#include "checker_plugin.h"

using namespace paf;

#define CHECKER_DRAW_PRIORITY	70

void CheckerSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = CHECKER_DRAW_PRIORITY;
	param->surface_pool_size = 0x80000;
}

void CheckerInit(Plugin *plugin)
{
}

void CheckerStart(Plugin *plugin)
{
	if (CheckerApp::Start(plugin) < 0) {
		CheckerApp::Stop();
		plugin->PageCloseAll();
		Plugin::UnloadAsync("checker_plugin", NULL, Plugin::LoadUnloadOption_None);
	}
}

void CheckerStop(Plugin *plugin)
{
	plugin->PageCloseAll();
}

void CheckerExit(Plugin *plugin)
{
	CheckerApp::Stop();
}
