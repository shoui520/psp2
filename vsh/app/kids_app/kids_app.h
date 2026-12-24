/*
 * The application, its controller and its dialogs. Names ours.
 */
#ifndef KIDS_APP_H
#define KIDS_APP_H

#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <std/string>
#include "../../cdlg/src/photoreview_dialog/src/event_dispatcher.h"
#include "../../cdlg/src/photoreview_dialog/src/gui_dialog.h"
#include "../../cdlg/src/photoreview_dialog/src/plugin_app.h"
#include "kids_app_controller.h"

class KidsApp : public EventListener, public PluginApp {
public:
	/* the application's job slots */
	enum JobSlot {
		JOB_SLOT_LAUNCH = 0,
		JOB_SLOT_RESUME = 1,
		JOB_SLOT_COUNT = 2
	};

	KidsApp(paf::Plugin *plugin);
	virtual ~KidsApp();

	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	virtual int Init(paf::Plugin *plugin);
	virtual int Start(paf::Plugin *plugin);
	virtual int Stop(paf::Plugin *plugin);
	virtual int Exit(paf::Plugin *plugin);
	/* a slot's job has finished */
	virtual void OnJobRemoved(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item);

	void Initialize(paf::Plugin *plugin);
	int32_t Launch(const paf::string &command);
	int32_t Relaunch(const paf::string &command);
	void Resume();
	void Suspend();
	void OnSystemEvent();

	static void JobRemovedCB(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item,
				 void *userdata);

	KidsAppController m_controller;
	GuiImageDialog m_imageDialog;
	GuiMessageDialog m_messageDialog;
	paf::string m_command;
	paf::common::JobSlots m_jobSlots;
	void *m_reserved;
	/* liblocation_permission */
	SceUID m_locationPermission;
};

#endif
