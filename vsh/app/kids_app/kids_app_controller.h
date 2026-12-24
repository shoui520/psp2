/*
 * What the application starts: the main page, and its listeners. Names ours.
 */
#ifndef KIDS_APP_CONTROLLER_H
#define KIDS_APP_CONTROLLER_H

#include <stdint.h>
#include <plugin.h>
#include <std/string>
#include "../../cdlg/src/photoreview_dialog/src/event_dispatcher.h"
#include "main_page.h"

class KidsAppController : public EventListener, public EventDispatcher {
public:
	KidsAppController(paf::Plugin *plugin);
	virtual ~KidsAppController();

	int32_t Initialize(paf::Plugin *plugin);
	int32_t Open();
	int32_t SetCommand(const paf::string &command);
	int32_t Close();
	int32_t Terminate(paf::Plugin *plugin);
	int32_t Resume();

	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	paf::Plugin *m_plugin;
	MainPage m_mainPage;
};

#endif
