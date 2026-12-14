/*
 * top_window_base.h: Shared TopTabBase and TopWindowBase scroll/snap container
 * used by both topmenu_plugin and applauncher_plugin (0x812845A8..0x81286222).
 */
#ifndef SHELL_TOPMENU_TOP_WINDOW_BASE_H
#define SHELL_TOPMENU_TOP_WINDOW_BASE_H

#include <stdint.h>
#include <scetypes.h>
#include <std/list>
#include <std/map>
#include <std/vector>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <widget/w_scroll_view_base.h>
#include <widget/core/widget.h>

class TopTabBase;
class TopWindowBase;

typedef void (*TopmenuEventCallback)(SceInt32 eventType, void *sender, SceInt32 eventArg,
				     void *userData);

class TopmenuEventListener {
public:
	TopmenuEventListener() : m_callback(NULL), m_userData(NULL), m_pendingDelete(false) {}
	TopmenuEventListener(TopmenuEventCallback cb, void *userData)
		: m_callback(cb), m_userData(userData), m_pendingDelete(false)
	{
	}
	virtual ~TopmenuEventListener() {}
	virtual int Invoke(SceInt32 eventType, void *sender, SceInt32 eventArg)
	{
		m_callback(eventType, sender, eventArg, m_userData);
		return 0;
	}

	TopmenuEventCallback m_callback;
	void *m_userData;
	bool m_pendingDelete;
};

namespace paf {
template<> inline __attribute__((always_inline))
list<TopmenuEventListener *, allocator<TopmenuEventListener *> >::iterator
list<TopmenuEventListener *, allocator<TopmenuEventListener *> >::erase(iterator where)
{
	_Node *node = where.node;
	_Node *next = node->next;
	node->next->prev = node->prev;
	node->prev->next = node->next;
	operator delete(node);
	--count;
	return iterator(next);
}
}

class TopmenuEventListenerList {
public:
	TopmenuEventListenerList() : m_dispatching(false) {}
	virtual ~TopmenuEventListenerList()
	{
		for (paf::list<TopmenuEventListener *>::iterator it = m_listeners.begin();
		     it != m_listeners.end(); ++it) {
			delete *it;
		}
		m_listeners.clear();
	}

	void AddListener(TopmenuEventListener *listener)
	{
		for (paf::list<TopmenuEventListener *>::iterator it = m_listeners.begin();
		     it != m_listeners.end(); ++it) {
			if (*it == listener)
				return;
		}
		m_listeners.push_back(listener);
	}

	void RemoveListener(TopmenuEventCallback cb, void *userData)
	{
		for (paf::list<TopmenuEventListener *>::iterator it = m_listeners.begin();
		     it != m_listeners.end(); ++it) {
			TopmenuEventListener *listener = *it;
			if (listener != NULL && listener->m_callback == cb &&
			    listener->m_userData == userData) {
				if (m_dispatching) {
					listener->m_pendingDelete = true;
				} else {
					m_listeners.erase(it);
					delete listener;
				}
				return;
			}
		}
	}

	void Dispatch(SceInt32 eventType, void *sender, SceInt32 eventArg)
	{
		m_dispatching = true;
		for (paf::list<TopmenuEventListener *>::iterator it = m_listeners.begin();
		     it != m_listeners.end(); ++it) {
			TopmenuEventListener *listener = *it;
			if (listener != NULL)
				listener->Invoke(eventType, sender, eventArg);
		}
		m_dispatching = false;

		paf::list<TopmenuEventListener *>::iterator it = m_listeners.begin();
		while (it != m_listeners.end()) {
			TopmenuEventListener *listener = *it;
			if (listener == NULL || listener->m_pendingDelete) {
				paf::list<TopmenuEventListener *>::iterator nextIt = it;
				++nextIt;
				m_listeners.erase(it);
				delete listener;
				it = nextIt;
			} else {
				++it;
			}
		}
	}

	paf::list<TopmenuEventListener *> m_listeners;
	bool m_dispatching;
};

class TopmenuEventEmitter {
public:
	TopmenuEventEmitter() {}
	virtual ~TopmenuEventEmitter()
	{
		while (m_eventMap.size() != 0) {
			paf::map<SceInt32, TopmenuEventListenerList *>::iterator it =
				m_eventMap.begin();
			delete it->second;
			m_eventMap.erase(it->first);
		}
	}

	void AddEventListener(SceInt32 eventType, TopmenuEventCallback cb, void *userData)
	{
		TopmenuEventListener *listener = new TopmenuEventListener(cb, userData);
		paf::map<SceInt32, TopmenuEventListenerList *>::iterator it =
			m_eventMap.find(eventType);
		if (it == m_eventMap.end()) {
			TopmenuEventListenerList *list = new TopmenuEventListenerList();
			list->AddListener(listener);
			m_eventMap.insert(paf::pair<SceInt32, TopmenuEventListenerList *>(
				eventType, list));
		} else if (it->second != NULL) {
			it->second->AddListener(listener);
		}
	}

	void RemoveEventListener(SceInt32 eventType, TopmenuEventCallback cb, void *userData)
	{
		paf::map<SceInt32, TopmenuEventListenerList *>::iterator it =
			m_eventMap.find(eventType);
		if (it != m_eventMap.end() && it->second != NULL)
			it->second->RemoveListener(cb, userData);
	}

	void DispatchEvent(SceInt32 eventType, void *sender, SceInt32 eventArg)
	{
		paf::map<SceInt32, TopmenuEventListenerList *>::iterator it =
			m_eventMap.find(eventType);
		if (it != m_eventMap.end() && it->second != NULL)
			it->second->Dispatch(eventType, sender, eventArg);
	}

	paf::map<SceInt32, TopmenuEventListenerList *> m_eventMap;
};

struct TopTabEventLess {
	bool operator()(const SceInt32 &lhs, const SceInt32 &rhs) const
	{
		return lhs < rhs;
	}
};

class TopTabEventEmitter {
public:
	TopTabEventEmitter() {}
	virtual ~TopTabEventEmitter()
	{
		while (m_eventMap.size() != 0) {
			paf::map<SceInt32, TopmenuEventListenerList *, TopTabEventLess>::iterator it =
				m_eventMap.begin();
			delete it->second;
			m_eventMap.erase(it->first);
		}
	}

	void AddEventListener(SceInt32 eventType, TopmenuEventCallback cb, void *userData)
	{
		TopmenuEventListener *listener = new TopmenuEventListener(cb, userData);
		paf::map<SceInt32, TopmenuEventListenerList *, TopTabEventLess>::iterator it =
			m_eventMap.find(eventType);
		if (it == m_eventMap.end()) {
			TopmenuEventListenerList *list = new TopmenuEventListenerList();
			list->AddListener(listener);
			m_eventMap.insert(paf::pair<SceInt32, TopmenuEventListenerList *>(
				eventType, list));
		} else if (it->second != NULL) {
			it->second->AddListener(listener);
		}
	}

	void RemoveEventListener(SceInt32 eventType, TopmenuEventCallback cb, void *userData)
	{
		paf::map<SceInt32, TopmenuEventListenerList *, TopTabEventLess>::iterator it =
			m_eventMap.find(eventType);
		if (it != m_eventMap.end() && it->second != NULL)
			it->second->RemoveListener(cb, userData);
	}

	void DispatchEvent(SceInt32 eventType, void *sender, SceInt32 eventArg)
	{
		paf::map<SceInt32, TopmenuEventListenerList *, TopTabEventLess>::iterator it =
			m_eventMap.find(eventType);
		if (it != m_eventMap.end() && it->second != NULL)
			it->second->Dispatch(eventType, sender, eventArg);
	}

	paf::map<SceInt32, TopmenuEventListenerList *, TopTabEventLess> m_eventMap;
};

/* TopTabBase (68 bytes, 0x812845A8) */
class TopTabBase : public TopTabEventEmitter {
public:
	TopTabBase(paf::Plugin *plugin, TopWindowBase *window, const paf::IDParam &templateId,
		   const paf::IDParam &rootWidgetId);
	virtual ~TopTabBase();
	virtual void OnEnterViewport(bool fromAbove) { (void)fromAbove; }
	virtual void OnLeaveViewport(bool fromAbove) { (void)fromAbove; }

	bool IsVisibleInViewport(const paf::math::v4 *boundsSize, paf::ui::Widget *overrideWidget);
	void UpdateViewportVisibility();

	paf::ui::Widget *m_widget;		/* +0x10 */
	paf::Plugin *m_plugin;			/* +0x14 */
	paf::ui::ScrollView *m_scrollView;	/* +0x18 */
	SceInt32 m_inViewport;			/* +0x1C */
	SceInt32 m_prevInViewport;		/* +0x20 */
	paf::math::v2 m_lastViewPos;		/* +0x28 */
	SceInt32 m_index;			/* +0x30 */
	SceInt32 m_tabKind;			/* +0x34 */
	paf::math::v2 m_hitShrink;		/* +0x38 */
	SceInt32 m_pageKey;			/* +0x40 */
};

/* TopWindowBase (60 bytes, 0x81284EB4) */
class TopWindowBase : public TopmenuEventEmitter {
public:
	typedef paf::vector<TopTabBase *>::iterator iterator;

	TopWindowBase(paf::Plugin *plugin, SceInt32 layoutOrientation,
		      SceUInt32 initialCapacity, SceInt32 tabSpacing);
	virtual ~TopWindowBase();
	virtual void LayoutCustom(int layoutMode) { (void)layoutMode; }
	virtual void ScrollToTab(TopTabBase *tab, float durationSec);
	virtual void ScrollToTabAnimated(TopTabBase *tab);

	void LayoutVertical(int layoutMode);
	void LayoutHorizontal(int layoutMode);
	void UpdateTabLayout(int layoutMode);
	bool InsertTabInternal(TopTabBase *tab, bool appendEnd, TopTabBase *afterTab);
	void AddTab(TopTabBase *tab, bool appendEnd, TopTabBase *afterTab);
	bool RemoveTabInternal(TopTabBase *tab, TopTabBase ***outNextIter);
	void RemoveTab(TopTabBase ***outNextIter, TopTabBase *tab);
	void MoveTabAfter(TopTabBase *tab, TopTabBase *afterTab);
	void AttachScrollView(paf::ui::ScrollView *scrollView);
	TopTabBase *FindFocusedTab();
	TopTabBase *FindNearestTab();
	TopTabBase *FindTabByPageKey(SceInt32 pageKey);
	TopTabBase *FindTabBySnapId(SceInt32 snapId);
	TopTabBase *GetNextTab(TopTabBase *tab);
	TopTabBase *GetPrevTab(TopTabBase *tab);
	SceInt32 GetTabSnapId(TopTabBase *tab);
	void RefreshLayoutImmediate();
	void RefreshLayoutDefault();

	paf::Plugin *m_plugin;			/* +0x10 */
	paf::ui::ScrollView *m_scrollView;	/* +0x14 */
	SceInt32 m_layoutOrientation;		/* +0x18 */
	paf::vector<TopTabBase *> m_tabs;	/* +0x1C (16 bytes) */
	SceInt32 m_nextPageKey;			/* +0x2C */
	SceUInt32 m_initialCapacity;		/* +0x30 */
	SceInt32 m_tabSpacing;			/* +0x34 */
	bool m_emitEvents;			/* +0x38 */
};

typedef char TopTabBaseSizeCheck[sizeof(TopTabBase) == 72 ? 1 : -1];
typedef char TopWindowBaseSizeCheck[sizeof(TopWindowBase) == 60 ? 1 : -1];

#endif /* SHELL_TOPMENU_TOP_WINDOW_BASE_H */
