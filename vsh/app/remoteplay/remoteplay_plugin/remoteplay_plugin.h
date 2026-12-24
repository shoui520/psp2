/* What the application's plugin gives its main program. */
#ifndef REMOTEPLAY_PLUGIN_H
#define REMOTEPLAY_PLUGIN_H

#include <appmgr.h>
#include <plugin.h>

/* the plugin's interface 0 */
struct RemotePlayInterface {
	void (*onAppEvent)(const SceAppMgrAppEvent *event);
};

/* what the main program does for the plugin */
void RequestShutdown();
bool IsShutdownRequested();

void RemotePlaySetParam(paf::Plugin::InitParam2 *param);
void RemotePlayInit(paf::Plugin *plugin);
void RemotePlayStart(paf::Plugin *plugin);
void RemotePlayStop(paf::Plugin *plugin);
void RemotePlayExit(paf::Plugin *plugin);

#endif /* REMOTEPLAY_PLUGIN_H */
