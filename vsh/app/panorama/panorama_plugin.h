/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): the plugin's interface and callbacks.
 */
#ifndef PANORAMA_PLUGIN_H
#define PANORAMA_PLUGIN_H

#include <plugin.h>

#define PANORAMA_PLUGIN_NAME		"panorama_plugin"
#define PANORAMA_PLUGIN_INTERFACE	1

struct PanoramaInterface {
	void (*resume)();
	void (*suspend)();
	void (*launch)(const char *param);
	void (*relaunch)(const char *param);
	void (*onSystemEvent)();
};

void PanoramaPluginSetParam(paf::Plugin::InitParam2 *param);
void PanoramaPluginInit(paf::Plugin *plugin);
void PanoramaPluginStart(paf::Plugin *plugin);
void PanoramaPluginStop(paf::Plugin *plugin);
void PanoramaPluginExit(paf::Plugin *plugin);

#endif /* PANORAMA_PLUGIN_H */
