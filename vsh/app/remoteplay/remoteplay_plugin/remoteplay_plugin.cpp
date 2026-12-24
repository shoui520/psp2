/* The application's plugin: it makes the application and passes paf's calls on to it. */
#include <thread/thread.h>
#include "remoteplay_plugin.h"
#include "ui/remoteplay_app.h"

using namespace paf;

RemotePlayApp *g_app;

static void OnAppEvent(const SceAppMgrAppEvent *event);

static RemotePlayInterface s_interface = {
	OnAppEvent
};

void RemotePlaySetParam(Plugin::InitParam2 *param)
{
	g_app = new RemotePlayApp();
	if (g_app != NULL)
		g_app->OnSetParam(param);
}

void RemotePlayInit(Plugin *plugin)
{
	plugin->SetInterface(0, &s_interface);
	if (g_app != NULL)
		g_app->OnInit(plugin);
}

void RemotePlayStart(Plugin *plugin)
{
	if (g_app != NULL)
		g_app->OnStart(plugin);
}

void RemotePlayStop(Plugin *plugin)
{
	if (g_app != NULL)
		g_app->OnStop(plugin);
}

void RemotePlayExit(Plugin *plugin)
{
	if (g_app != NULL) {
		g_app->OnExit(plugin);
		delete g_app;
	}
	g_app = NULL;
	while (thread::CallQueue::main_thread_callqueue.NumItems() != 0)
		thread::Sleep(16);
}

static void OnAppEvent(const SceAppMgrAppEvent *event)
{
	if (g_app != NULL)
		g_app->OnAppEvent(event);
}
