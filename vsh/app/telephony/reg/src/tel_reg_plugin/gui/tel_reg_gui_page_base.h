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
#include <widget/core/widget.h>
#include <widget/w_scene.h>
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

	TelRegGuiPageBase();

	static TelephonyResult Prepare(paf::Plugin *plugin);
	static TelephonyResult Initialize();
	static TelephonyResult Terminate();
	/* the busy indicator over every page */
	static void ShowBusyIndicator();
	static void HideBusyIndicator();
	/* the plugin the pages open from */
	paf::Plugin *GetPlugin();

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
	virtual void OnCancelEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void OnActivateEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* a widget event a listener added by AddEventListener caught */
	virtual void OnWidgetEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void AddEventListener(paf::ui::Widget *parent, paf::IDParam id, int32_t eventType,
		void *userdata);
	virtual void DeleteEventListener(paf::ui::Widget *parent, paf::IDParam id,
		int32_t eventType);
	/* a job's work, on the job thread with the job lock held */
	virtual int32_t RunJob(uint32_t jobId)
	{
		return 0;
	}
	/* a job done, before it is let go */
	virtual void OnJobFinished(int32_t result, uint32_t jobId)
	{
	}
	virtual bool IsJobCanceled(uint32_t jobId);
	/* the analog sticks' input, while m_analogInput is set */
	virtual void OnAnalogInput(const paf::inputdevice::Data *data);

	/* the page's scene opened, and closed */
	paf::ui::Widget *OpenPage();
	void ClosePage();
	/* a job run for the page on the plugin's job queue, and one canceled */
	int32_t AddJob(uint32_t jobId);
	int32_t CancelJob(uint32_t jobId);
	/* a job done: the page told, the job let go */
	void FinishJob(int32_t result, uint32_t jobId);

	/* the scenes' events, handed to the open page of the scene */
	static void OnInitEventCallback(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	static void OnCancelEventCallback(int32_t type, paf::ui::Handler *self,
		paf::ui::Event *event, void *userdata);
	static void OnActivateEventCallback(int32_t type, paf::ui::Handler *self,
		paf::ui::Event *event, void *userdata);
	static void OnWidgetEventCallback(int32_t type, paf::ui::Handler *self,
		paf::ui::Event *event, void *userdata);

protected:
	/* the page's scene once open */
	paf::ui::Widget *m_scene;
	/* the jobs the page runs, by their ID, and the lock they run under */
	paf::map<uint32_t, paf::common::SharedPtr<paf::job::JobItem> > m_jobs;
	paf::thread::Mutex m_jobMutex;

public:
	/* the page takes the analog sticks' input */
	bool m_analogInput;

	static TelRegGuiPageTransition s_transition;
	static bool s_stopped;

private:
	static paf::Plugin *s_plugin;
	static paf::vector<PageEntry> s_pages;
	static paf::common::SharedPtr<paf::inputdevice::InputListener> s_inputListener;

	static void CreateInputListener();
	static void DestroyInputListener();

	friend class TelRegGuiInputListener;
	friend class IntenralDelegateJobItem;
};

inline TelRegGuiPageBase::~TelRegGuiPageBase()
{
}

/* a page whose widget events go to the member functions of T its event table names, T's
   widget event handlers kept while its scene is open (name ours) */
template <class T>
class TelRegGuiEventPage : public TelRegGuiPageBase {
public:
	typedef void (T::*EventFunc)(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);

	/* a widget's event and the member function it goes to; a table of them ends with no
	   function */
	struct EventHandler {
		uint32_t m_widgetId;
		int32_t m_eventType;
		EventFunc m_func;
		void *m_userdata;
	};

	virtual ~TelRegGuiEventPage()
	{
	}

	/* the scene's cancel and activate events taken, the event table's handlers added */
	virtual void OnInitEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata)
	{
		paf::ui::Scene *scene = static_cast<paf::ui::Widget *>(self)->m_scene;

		self->AddEventCallback(paf::ui::Scene::CB_SCENE_ONCANCEL, OnCancelEventCallback);
		self->AddEventCallback(paf::ui::Scene::CB_SCENE_ACTIVATE, OnActivateEventCallback);
		m_eventHandlers.clear();

		const EventHandler *table = GetEventTable();

		for (int32_t i = 0; table[i].m_func != NULL; ++i)
			AddEventHandler(scene, paf::IDParam(table[i].m_widgetId), table[i].m_eventType,
				table[i].m_func, table[i].m_userdata);
		OnInit(type, self, event, userdata);
	}

	virtual void OnWidgetEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata)
	{
		for (typename paf::vector<EventHandler>::iterator it = m_eventHandlers.begin();
		     it != m_eventHandlers.end(); ++it) {
			if (it->m_widgetId == static_cast<paf::ui::Widget *>(self)->m_name.GetIDHash() &&
			    it->m_eventType == type) {
				(GetEventTarget()->*it->m_func)(type, self, event, userdata);
				return;
			}
		}
	}

	/* the event of the parent's child with the ID sent to func, once */
	virtual void AddEventHandler(paf::ui::Widget *parent, const paf::IDParam &id,
		int32_t eventType, EventFunc func, void *userdata)
	{
		uint32_t widgetId = id.GetIDHash();

		for (typename paf::vector<EventHandler>::iterator it = m_eventHandlers.begin();
		     it != m_eventHandlers.end(); ++it) {
			if (it->m_widgetId == widgetId && it->m_eventType == eventType)
				return;
		}

		EventHandler handler = { widgetId, eventType, func, userdata };

		m_eventHandlers.push_back(handler);
		TelRegGuiPageBase::AddEventListener(parent, id, eventType, userdata);
	}

	/* every event handler of the parent's child with the ID taken off */
	virtual void DeleteEventHandler(paf::ui::Widget *parent, const paf::IDParam &id)
	{
		typename paf::vector<EventHandler>::iterator it = m_eventHandlers.begin();

		while (it != m_eventHandlers.end()) {
			if (it->m_widgetId == id.GetIDHash()) {
				TelRegGuiPageBase::DeleteEventListener(parent, id, it->m_eventType);
				it = m_eventHandlers.erase(it);
			} else {
				++it;
			}
		}
	}

	/* the handler of one event of the parent's child with the ID taken off */
	virtual void DeleteEventHandler(paf::ui::Widget *parent, const paf::IDParam &id,
		int32_t eventType)
	{
		for (typename paf::vector<EventHandler>::iterator it = m_eventHandlers.begin();
		     it != m_eventHandlers.end(); ++it) {
			if (it->m_widgetId == id.GetIDHash() && it->m_eventType == eventType) {
				m_eventHandlers.erase(it);
				break;
			}
		}
		TelRegGuiPageBase::DeleteEventListener(parent, id, eventType);
	}

	/* the handlers added when the scene opens */
	virtual const EventHandler *GetEventTable() = 0;
	/* the page the handlers are called on */
	virtual T *GetEventTarget() = 0;

protected:
	paf::vector<EventHandler> m_eventHandlers;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

/* the parent's child with the hash, when it is a T */
#define TEL_REG_FIND_CHILD(T, parent, hash)                                                   \
	((parent)->FindChild(paf::IDParam((hash)), 0) != NULL &&                          \
	 (parent)->FindChild(paf::IDParam((hash)), 0)->IsInherit(T::TypeName())           \
	 ? static_cast<T *>((parent)->FindChild(paf::IDParam((hash)), 0))                  \
	 : NULL)

#endif /* TEL_REG_GUI_PAGE_BASE_H */
