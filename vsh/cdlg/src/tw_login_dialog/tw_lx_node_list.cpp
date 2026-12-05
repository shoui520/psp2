/*
 * SceTwLoginDialogPlugin / SceTwitterDialogPlugin: LxNodeList and LxAppEventMonitor.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <appmgr.h>
#include <thread/thread.h>
#include "tw_lx.h"

extern "C" {
int _sceAppMgrGetAppState(SceAppMgrAppState *appState, SceSize len, uint32_t version);
int sceAppMgrReceiveSystemEvent(SceAppMgrSystemEvent *systemEvent);
}

using namespace paf;

/* Event queue structure holding pending LxEventData items */
struct LxAppEventQueue {
	uint8_t header[88];
	thread::RMutex mutex;
	list<LxEventData> events;
};

static LxAppEventMonitor *s_lxTaskRoot = NULL;
static LxNodeList *s_lxRootParent = NULL;
static LxAppEventQueue *s_lxEventQueue = NULL;

/* LxNodeList */
__attribute__((noinline)) LxNodeList::LxNodeList(LxNode *parent, int tag)
	: LxNode(parent, tag), m_iter(NULL)
{
}

void LxNodeList::OnUpdate()
{
	IterState state;

	state.item = NULL;
	state.adjusted = 0;
	state.current = (m_children.size() > 0) ? &m_children[0] : NULL;
	m_iter = &state;
	while (state.current != NULL && state.current != &m_children[0] + m_children.size()) {
		state.item = *state.current;
		if (state.item->IsType(2))
			((LxNodeList *)state.item)->OnUpdate();
		if (state.adjusted != 0)
			state.adjusted = 0;
		else
			++state.current;
	}
	m_iter = NULL;
}

void LxNodeList::OnChildAdded(LxNode *child)
{
	(void)child;
	if (m_iter == NULL || m_children.size() == 0)
		return;
	LxNode **base = &m_children[0];
	LxNode **end = base + m_children.size();
	LxNode **it = base;

	while (it != end && *it != m_iter->item)
		++it;
	m_iter->current = it;
}

void LxNodeList::OnChildRemoved(LxNode *child, LxNode *next)
{
	if (m_iter == NULL)
		return;
	LxNode **base = (m_children.size() > 0) ? &m_children[0] : NULL;
	LxNode **end = base + m_children.size();

	if (m_iter->item == child) {
		if (next != NULL && base != NULL) {
			LxNode **it = base;

			while (it != end && *it != next)
				++it;
			m_iter->current = it;
			m_iter->adjusted = 1;
			m_iter->item = next;
		} else {
			m_iter->current = end;
			m_iter->adjusted = 1;
			m_iter->item = NULL;
		}
	} else if (base != NULL) {
		LxNode **it = base;

		while (it != end && *it != m_iter->item)
			++it;
		m_iter->current = it;
	}
}

void LxNodeList::OnChildrenCleared()
{
	if (m_iter == NULL)
		return;
	m_iter->current = (m_children.size() > 0) ? &m_children[0] + m_children.size() : NULL;
	m_iter->adjusted = 1;
	m_iter->item = NULL;
}

/* App event posting and monitor */
__attribute__((noinline)) void LxPostAppEvent(const LxEventData &eventData)
{
	if (s_lxEventQueue == NULL)
		return;
	s_lxEventQueue->mutex.Lock();
	s_lxEventQueue->events.push_back(eventData);
	s_lxEventQueue->mutex.Unlock();
}

void LxAppEventMonitor::OnUpdate()
{
	SceAppMgrAppState appState;

	if (_sceAppMgrGetAppState(&appState, sizeof(appState), 0x03650000U) < 0)
		return;

	uint8_t overlaid = (appState.isSystemUiOverlaid != 0) ? 1 : 0;

	if (overlaid != m_systemUiOverlaid) {
		m_systemUiOverlaid = overlaid;
		LxEventData ev;

		ev.eventId = (overlaid != 0) ? 73 : 74;
		ev.reserved = 0;
		LxPostAppEvent(ev);
	}
	for (SceUInt32 i = 0; i < appState.systemEventNum; ++i) {
		SceAppMgrSystemEvent sysEvent;

		if (sceAppMgrReceiveSystemEvent(&sysEvent) < 0)
			break;
		if (sysEvent.systemEvent == 0x10000003U) {
			m_lastResumeTime = LxGetProcessTime();
			LxEventData ev;

			ev.eventId = 75;
			ev.reserved = 0;
			LxPostAppEvent(ev);
		}
	}
}

void LxInitTaskRoot()
{
	if (s_lxTaskRoot == NULL)
		s_lxTaskRoot = new LxAppEventMonitor(s_lxRootParent, 0);
}

void LxTermTaskRoot()
{
	if (s_lxTaskRoot != NULL) {
		delete s_lxTaskRoot;
		s_lxTaskRoot = NULL;
	}
}
