/*
 * kids_app_plugin's interface and its start and stop, for the application's main.
 */
#ifndef KIDS_APP_PLUGIN_H
#define KIDS_APP_PLUGIN_H

#include <plugin.h>

#define KIDS_APP_PLUGIN_NAME		"kids_app_plugin"
#define KIDS_APP_PLUGIN_INTERFACE	1

/* the plugin's interface: what the application passes on of its events */
class KidsAppInterface {
public:
	void (*resume)();
	void (*suspend)();
	/* the application is launched again, or for the first time, with a command */
	void (*relaunch)(const char *command);
	void (*launch)(const char *command);
	void (*onSystemEvent)();
};

void KidsAppPluginInit(paf::Plugin *plugin);
void KidsAppPluginStart(paf::Plugin *plugin);
void KidsAppPluginStop(paf::Plugin *plugin);
void KidsAppPluginExit(paf::Plugin *plugin);

#endif
