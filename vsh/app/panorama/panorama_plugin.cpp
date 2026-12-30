/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): plugin callbacks and interface.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string>
#include <graphics/color.h>
#include <plugin.h>
#include "panorama_app.h"
#include "panorama_plugin.h"

using namespace paf;

const char paf::s_empty_name[] = "";

#define PANORAMA_SURFACE_POOL_SIZE	0x00880000u

static PanoramaApp *s_app;

static void Resume();
static void Suspend();
static void Launch(const char *param);
static void Relaunch(const char *param);
static void OnSystemEvent();

static PanoramaInterface s_interface = { Resume, Suspend, Launch, Relaunch, OnSystemEvent };

void PanoramaPluginSetParam(Plugin::InitParam2 *param)
{
	param->surface_pool_size = PANORAMA_SURFACE_POOL_SIZE;
}

void PanoramaPluginInit(Plugin *plugin)
{
	s_app = new PanoramaApp(plugin);
	if (s_app != NULL) {
		s_app->Init(plugin);
		plugin->SetInterface(PANORAMA_PLUGIN_INTERFACE, &s_interface);
	}
}

void PanoramaPluginStart(Plugin *plugin)
{
	if (s_app != NULL)
		s_app->Start(plugin);
}

void PanoramaPluginStop(Plugin *plugin)
{
	if (s_app != NULL)
		s_app->Stop(plugin);
}

void PanoramaPluginExit(Plugin *plugin)
{
	if (s_app != NULL) {
		s_app->Exit(plugin);
		delete s_app;
	}
	s_app = NULL;
}

static void Resume()
{
	if (s_app != NULL)
		s_app->Resume();
}

static void Suspend()
{
	if (s_app != NULL)
		s_app->Suspend();
}

static void Launch(const char *param)
{
	if (s_app != NULL)
		s_app->Launch(string(param));
}

static void Relaunch(const char *param)
{
	if (s_app != NULL)
		s_app->Relaunch(string(param));
}

static void OnSystemEvent()
{
}
