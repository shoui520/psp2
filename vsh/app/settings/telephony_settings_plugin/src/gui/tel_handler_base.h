#ifndef TEL_HANDLER_BASE_H
#define TEL_HANDLER_BASE_H

#include <std/map>
#include <std/string>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <ui_manager/ui_manager.h>

#define TEL_FIND_CHILD(parent, Type, hash) \
	(((parent)->FindChild(paf::IDParam(hash), 0) != NULL && \
	  (parent)->FindChild(paf::IDParam(hash), 0)->IsInherit(Type::TypeName())) \
		 ? static_cast<Type *>((parent)->FindChild(paf::IDParam(hash), 0)) \
		 : static_cast<Type *>(NULL))

namespace telephony {
namespace settings {

class TelHandlerBase {
public:
	enum {
		ERROR_ALREADY_EXISTS = -2136014816,	/* 0x80AF0020 */
		ERROR_NO_MEMORY = -2136014814,		/* 0x80AF0022 */
		ERROR_NOT_FOUND = -2136014811		/* 0x80AF0025 */
	};

	TelHandlerBase() {}
	virtual const char *GetPageId() = 0;
	virtual ~TelHandlerBase() = 0;

	virtual void OnPageOpen() {}
	virtual void OnPageClose() {}
	virtual void OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page) {}
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page) {}
	virtual SceInt32 OnCheckVisible(const char *elementId, bool *outVisible)
	{
		(void)elementId;
		*outVisible = true;
		return 0;
	}
	virtual SceInt32 OnPreCreate(const char *elementId, Element *element) { return 0; }
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget) { return 0; }
	virtual SceInt32 OnPress(const char *elementId, const char *newValue,
				 paf::ui::Widget *widget) { return 0; }
	virtual void OnEventCallback(int type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData) {}
	virtual int AddEventCallback(paf::ui::Widget *widget, int type, void *userData);
	virtual int DeleteEventCallback(paf::ui::Widget *widget, int type);
	virtual int OnDelegateJobRun(unsigned int jobId) { return 0; }
	virtual void OnDelegateJobFinish(unsigned int jobId) {}
	virtual bool IsDelegateJobCanceled(unsigned int jobId);

	int StartDelegateJob(unsigned int jobId);
	int CancelDelegateJob(unsigned int jobId);
	void OnInternalDelegateJobFinished(paf::job::JobItem *item, unsigned int jobId);

	static void RegisterHandler(TelHandlerBase *handler);
	static void UnregisterHandler(TelHandlerBase *handler);
	static int SetPlugin(paf::Plugin *plugin);
	static int ClearHandlers();
	static paf::Plugin *GetPlugin();
	static void StartBusyIndicator();
	static void StopBusyIndicator();

	static void OnStartPageTransitionStatic(const char *pageId, SceInt32 type,
						paf::ui::Scene *page);
	static void OnPageActivateStatic(const char *pageId, SceInt32 type,
					 paf::ui::Scene *page);
	static void OnPageDeactivateStatic(const char *pageId, SceInt32 type,
					   paf::ui::Scene *page);
	static SceInt32 OnCheckVisibleStatic(const char *elementId, bool *outVisible);
	static SceInt32 OnPreCreateStatic(const char *elementId, Element *element);
	static SceInt32 OnPostCreateStatic(const char *elementId, paf::ui::Widget *widget);
	static SceInt32 OnPressStatic(const char *elementId, const char *newValue,
				      paf::ui::Widget *widget);
	static void OnEventCallbackStatic(int type, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userData);

protected:
	paf::ui::Scene *m_page;
	paf::map<unsigned int, paf::common::SharedPtr<paf::job::JobItem> > m_jobs;
};

inline TelHandlerBase::~TelHandlerBase() {}

template <typename Derived>
class TelHandlerEventMixin : public TelHandlerBase {
public:
	typedef void (Derived::*WidgetEventCallback)(int type, paf::ui::Handler *handler,
						     paf::ui::Event *event, void *userData);

	struct WidgetEventEntry {
		SceUInt32 widgetHash;
		int type;
		WidgetEventCallback callback;
		void *userData;
	};

	TelHandlerEventMixin() {}
	virtual ~TelHandlerEventMixin() {}

	/* 0x811B13C0 */
	virtual void OnEventCallback(int type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData)
	{
		SceUInt32 hash = static_cast<paf::ui::Widget *>(handler)->m_name.GetIDHash();
		for (typename paf::vector<WidgetEventEntry>::iterator it = m_widgetEvents.begin();
		     it != m_widgetEvents.end(); ++it) {
			if (it->widgetHash == hash && it->type == type) {
				Derived *target = GetEventTarget();
				(target->*(it->callback))(type, handler, event, userData);
				return;
			}
		}
	}

	/* 0x811B142C */
	virtual void AddWidgetCallback(paf::ui::Widget *widget, int type,
				       WidgetEventCallback cb, void *userData)
	{
		for (typename paf::vector<WidgetEventEntry>::iterator it = m_widgetEvents.begin();
		     it != m_widgetEvents.end(); ++it) {
			if (widget->m_name.GetIDHash() == it->widgetHash && it->type == type)
				return;
		}
		WidgetEventEntry entry;
		entry.widgetHash = widget->m_name.GetIDHash();
		entry.type = type;
		entry.callback = cb;
		entry.userData = userData;
		m_widgetEvents.push_back(entry);
		TelHandlerBase::AddEventCallback(widget, type, userData);
	}

	/* 0x811B14E0 */
	virtual void DeleteWidgetCallbacks(paf::ui::Widget *widget)
	{
		typename paf::vector<WidgetEventEntry>::iterator it = m_widgetEvents.begin();
		while (it != m_widgetEvents.end()) {
			if (widget->m_name.GetIDHash() == it->widgetHash) {
				TelHandlerBase::DeleteEventCallback(widget, it->type);
				it = m_widgetEvents.erase(it);
			} else {
				++it;
			}
		}
	}

	/* 0x811B1580 */
	virtual void DeleteWidgetCallback(paf::ui::Widget *widget, int type)
	{
		for (typename paf::vector<WidgetEventEntry>::iterator it = m_widgetEvents.begin();
		     it != m_widgetEvents.end(); ++it) {
			if (widget->m_name.GetIDHash() == it->widgetHash && it->type == type) {
				m_widgetEvents.erase(it);
				break;
			}
		}
		TelHandlerBase::DeleteEventCallback(widget, type);
	}

	virtual Derived *GetEventTarget() { return static_cast<Derived *>(this); }

protected:
	paf::vector<WidgetEventEntry> m_widgetEvents;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_HANDLER_BASE_H */
