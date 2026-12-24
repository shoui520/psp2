/*
 * kids_app_plugin's callbacks: the application made, started, stopped and destroyed with it.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string>
#include <plugin.h>
#include "kids_app.h"
#include "kids_app_features.h"
#include "kids_app_plugin.h"
#include "kids_app_ratings.h"

using namespace paf;

static KidsApp *s_app;

static void Resume();
static void Suspend();
static void Relaunch(const char *command);
static void Launch(const char *command);
static void OnSystemEvent();

static KidsAppInterface s_interface = { Resume, Suspend, Relaunch, Launch, OnSystemEvent };

void KidsAppPluginInit(Plugin *plugin)
{
	s_app = new KidsApp(plugin);
	if (s_app != NULL) {
		s_app->Init(plugin);
		plugin->SetInterface(KIDS_APP_PLUGIN_INTERFACE, &s_interface);
	}
}

void KidsAppPluginStart(Plugin *plugin)
{
	if (s_app != NULL)
		s_app->Start(plugin);
}

void KidsAppPluginStop(Plugin *plugin)
{
	if (s_app != NULL)
		s_app->Stop(plugin);
}

void KidsAppPluginExit(Plugin *plugin)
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

static void Relaunch(const char *command)
{
	if (s_app != NULL)
		s_app->Launch(string(command));
}

static void Launch(const char *command)
{
	if (s_app != NULL)
		s_app->Relaunch(string(command));
}

static void OnSystemEvent()
{
}
