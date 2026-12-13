/*
 * tel_reg_gui_page_base.h: TelRegGuiPageBase, the base of SceTelReg's GUI pages, and the
 * page-wide state its static functions keep: the plugin the pages open from, the open pages
 * by the ID of their scene, how the pages come in and go out, the listener that hands the
 * analog sticks to the pages, and the flag that stops page work once the GUI is being torn
 * down (3.650.011-CEX: 0x81001C2C..0x81003153).
 */
#ifndef TEL_REG_GUI_PAGE_BASE_H
#define TEL_REG_GUI_PAGE_BASE_H

#include <stdint.h>
#include <common/shared_ptr.h>
#include <std/map>
#include <std/vector>
#include <thread/thread.h>
#include "tel_reg_gui.h"

namespace paf {
class IDParam;
namespace inputdevice {
class Data;
class InputListener;
}
namespace job {
class JobItem;
}
namespace ui {
class Event;
class Handler;
class Widget;
}
}

namespace telephony {
namespace reg {
namespace gui {

class TelRegGuiPageTransition;

class TelRegGuiPageBase {
public:
	/* an open page and the ID of its scene (names ours) */
	struct PageEntry {
		uint32_t m_sceneId;
		TelRegGuiPageBase *m_page;
	};

	static TelephonyResult Prepare(paf::Plugin *plugin);
	static TelephonyResult Initialize();
	static TelephonyResult Terminate();
	/* the busy indicator over every page */
	static void ShowBusyIndicator();
	static void HideBusyIndicator();

	static void SetStopped(bool stopped)
	{
		s_stopped = stopped;
	}

	virtual ~TelRegGuiPageBase() = 0;
	/* the ID of the page's scene */
	virtual paf::IDParam GetPageId() const = 0;
	/* the scene's init event: OnInit unless a page takes the event itself */
	virtual void OnInitEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void OnActivateEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void OnCloseEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* a widget event a listener added by AddEventListener caught */
	virtual void OnWidgetEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void AddEventListener(paf::ui::Widget *parent, const paf::IDParam &id,
		int32_t eventType, void *userdata);
	virtual void DeleteEventListener(paf::ui::Widget *parent, const paf::IDParam &id,
		int32_t eventType);
	virtual int32_t GetJobCount() const;
	virtual void OnJobFinished();
	virtual bool IsJobCanceled(uint32_t jobId);
	/* the analog sticks' input, while m_analogInput is set */
	virtual void OnAnalogInput(const paf::inputdevice::Data *data);

protected:
	/* the page's scene once open */
	paf::ui::Widget *m_scene;
	/* the jobs the page runs, by their ID, and the lock they are added and canceled under */
	paf::map<uint32_t, paf::common::SharedPtr<paf::job::JobItem> > m_jobs;
	uint8_t pad_after_jobs[4];
	paf::thread::Mutex m_jobMutex;

public:
	/* the page takes the analog sticks' input */
	bool m_analogInput;

private:
	static paf::Plugin *s_plugin;
	static paf::vector<PageEntry> s_pages;
	static TelRegGuiPageTransition s_transition;
	static bool s_stopped;
	static paf::common::SharedPtr<paf::inputdevice::InputListener> s_inputListener;

	static void CreateInputListener();
	static void DestroyInputListener();

	friend class TelRegGuiInputListener;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_PAGE_BASE_H */
