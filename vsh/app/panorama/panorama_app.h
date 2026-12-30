/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): main application class (PanoramaApp).
 */
#ifndef PANORAMA_APP_H
#define PANORAMA_APP_H

#include <stdint.h>
#include <plugin.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <std/map>
#include <std/string>
#include <vsh/cdlg/src/photoreview_dialog/src/event_dispatcher.h>
#include <vsh/cdlg/src/photoreview_dialog/src/gui_dialog.h>
#include <vsh/cdlg/src/photoreview_dialog/src/plugin_app.h>
#include "panorama_bg_page.h"
#include "panorama_controller.h"
#include "panorama_settings.h"

struct DbCheckResult;

struct PanoramaHeapEntry {
	paf::memory::HeapAllocator *m_heap;
	size_t m_size;
	void *m_memory;
};

class PanoramaHeapManager {
public:
	PanoramaHeapManager(paf::memory::HeapAllocator *parent);
	~PanoramaHeapManager();

private:
	paf::memory::HeapAllocator *m_parent;
	paf::map<paf::string, PanoramaHeapEntry> m_map;
};

class PanoramaApp : public EventListener, public PluginApp {
public:
	enum JobSlot {
		JOB_SLOT_INIT = 0,
		JOB_SLOT_RESUME = 1,
		JOB_SLOT_COUNT = 2
	};

	enum AppState {
		APP_STATE_NONE = 0,
		APP_STATE_READY = 2,
		APP_STATE_NO_MEMORY_CARD = 3
	};

	PanoramaApp(paf::Plugin *plugin);
	virtual ~PanoramaApp();

	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	virtual int Init(paf::Plugin *plugin);
	virtual int Start(paf::Plugin *plugin);
	virtual int Stop(paf::Plugin *plugin);
	virtual int Exit(paf::Plugin *plugin);
	virtual void OnJobRemoved(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item);

	void Initialize(paf::Plugin *plugin);
	void StartInternal(paf::Plugin *plugin);
	int32_t Launch(const paf::string &command);
	int32_t Relaunch(const paf::string &command);
	void Resume();
	void Suspend();

	static void JobRemovedCB(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item,
				 void *userdata);

private:
	void SetupTempDirs();
	void OnControllerEvent(int32_t event);
	void ShowInitError(int errorCode);
	void LoadModules();

	PanoramaHeapManager m_heapManager;
	PanoramaBgPage m_bgPage;
	PanoramaController m_controller;
	GuiImageDialog m_imageDialog;
	GuiMessageDialog m_messageDialog;
	PanoramaSettings m_settings;
	paf::string m_command;
	int m_state;
	paf::common::JobSlots m_jobSlots;
	int m_dbCheckResult;
};

#endif /* PANORAMA_APP_H */
