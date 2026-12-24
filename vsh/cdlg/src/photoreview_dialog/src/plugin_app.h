/*
 * The base of a plugin's application object, which the photo applications and dialogs share. Names
 * ours.
 */
#ifndef PHOTOREVIEW_DIALOG_PLUGIN_APP_H
#define PHOTOREVIEW_DIALOG_PLUGIN_APP_H

#include <stdint.h>
#include <plugin.h>

/*
 * The application a plugin's object is: the plugin's Init, Start, Stop and Exit, and the plugin it
 * belongs to, whose notify callbacks it may call.
 */
class PluginApp {
public:
	PluginApp(paf::Plugin *plugin);
	virtual ~PluginApp();

	virtual int Init(paf::Plugin *plugin) = 0;
	virtual int Exit(paf::Plugin *plugin) = 0;
	virtual int Start(paf::Plugin *plugin) = 0;
	virtual int Stop(paf::Plugin *plugin) = 0;
	virtual void Notify(int32_t status);

	paf::Plugin *m_plugin;
};

#endif
