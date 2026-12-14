/* The timer-backed paf::common::MainThreadCallList singleton. */
#include "call_list.h"
#include "../misc/timer/timer.h"
#include "../std/stdc++/new.h"

typedef struct CallListListener {
	TimerListener base;
	CallList m_list;
	unsigned char m_is_calling;
} CallListListener;

typedef char CallListListenerSizeCheck[sizeof(CallListListener) == 80 ? 1 : -1];

extern int __aeabi_atexit(void *object, void (*destroy)(void *), void *dso);
extern void *__dso_handle;

static Mutex s_giant_lock;
static CallListListener *s_instance;

CallListListener *CallListListenerConstruct(CallListListener *self);
__attribute__((always_inline)) TimerListener *CallListListenerDestroy(TimerListener *base);
void CallListListenerDelete(TimerListener *base);
void CallListListenerOnFinish(TimerListener *base, void *tick_context, void *user_context);

static const struct {
	int offset_to_top;
	const void *type_info;
	TimerListenerVTable methods;
} callListListenerClass = {
	0, NULL, {
		CallListListenerDestroy, CallListListenerDelete,
		TimerListenerOnTick, CallListListenerOnFinish
	}
};

CallListListener *CallListListenerConstruct(CallListListener *self)
{
	Timer *timer = PafNew(sizeof(*timer));
	if (timer) {
		timer->vtable = &timerClass.methods;
		timer->m_is_2d = 0;
		timer->m_is_3d = 0;
		timer->m_param_x_num = 0;
		timer->m_param_x = NULL;
		timer->m_mapped_x = 0.0f;
		TimerInitTimer(timer, 0.01f, 0, 0, -1, NULL);
	}
	self->base.m_data = NULL;
	self->base.m_timer = timer;
	self->base.vtable = &callListListenerClass.methods;
	CallListInitialize(&self->m_list);
	self->m_is_calling = 0;
	TimerListenerList *list = s_default_list;
	ListenerParam param;
	TimerListenerListRegister(list,
		ListenerParamConstruct(&param, &self->base, 1, NULL, NULL));
	return self;
}

#define MainThreadCallListRegister _ZN3paf6common18MainThreadCallList8RegisterEPFvPvES2_
#define MainThreadCallListUnregister _ZN3paf6common18MainThreadCallList10UnregisterEPFvPvES2_

void MainThreadCallListRegister(Function entry, void *userdata)
{
	_ZN3paf6thread5Mutex4LockEv(&s_giant_lock);
	CallListListener *listener = s_instance;
	if (!listener) {
		listener = PafNew(sizeof(*listener));
		if (listener)
			listener = CallListListenerConstruct(listener);
		s_instance = listener;
	}
	CallItem item = { entry, userdata };
	CallListPushBack(&listener->m_list.m_list, &item);
	_ZN3paf6thread5Mutex6UnlockEv(&s_giant_lock);
}

void MainThreadCallListUnregister(Function entry, void *userdata)
{
	CallListListener *toDelete = NULL;

	_ZN3paf6thread5Mutex4LockEv(&s_giant_lock);
	if (s_instance) {
		CallListUnregister(&s_instance->m_list, entry, userdata);
		CallListListener *listener = s_instance;
		if (!listener->m_is_calling && !listener->m_list.m_list.count) {
			s_instance = NULL;
			toDelete = listener;
		}
	}
	_ZN3paf6thread5Mutex6UnlockEv(&s_giant_lock);
	if (toDelete)
		toDelete->base.vtable->Delete(&toDelete->base);
}

TimerListener *CallListListenerDestroy(TimerListener *base)
{
	CallListListener *self = (CallListListener *)base;

	base->vtable = &callListListenerClass.methods;
	TimerListenerListUnregister(s_default_list, base);
	_ZN3paf6thread6RMutexD1Ev(&self->m_list.m_item_mtx);
	CallItemNode *root = self->m_list.m_list.root_node;
	if (root) {
		CallItemNode *item = root->next;
		while (item != root) {
			CallItemNode *next = item->next;
			PafDelete(item);
			root = self->m_list.m_list.root_node;
			item = next;
		}
		PafDelete(root);
	}
	self->m_list.m_list.root_node = (CallItemNode *)~0U;
	self->m_list.m_list.count = ~0U;
	TimerListenerDestroyBase(base);
	return base;
}

void CallListListenerDelete(TimerListener *base)
{
	CallListListenerDestroy(base);
	PafDelete(base);
}

void CallListListenerOnFinish(TimerListener *base, void *tick_context, void *user_context)
{
	CallListListener *self = (CallListListener *)base;

	_ZN3paf6thread5Mutex4LockEv(&s_giant_lock);
	if (s_instance) {
		self->m_is_calling = 1;
#ifdef PAF_BUILD_2014
		CallListUpdateInline(&self->m_list, &s_giant_lock);
#else
		CallListUpdate(&self->m_list, &s_giant_lock);
#endif
		unsigned int count = self->m_list.m_list.count;
		self->m_is_calling = 0;
		if (!count) {
			if (s_instance)
				s_instance->base.vtable->Delete(&s_instance->base);
			s_instance = NULL;
		}
	}
	_ZN3paf6thread5Mutex6UnlockEv(&s_giant_lock);
}

int CallListListenerInitialize(void)
{
#ifdef PAF_BUILD_2014
	_ZN3paf6thread5MutexC1EPKci(&s_giant_lock, "ScePafCallListListenerMutex", 0);
#else
	_ZN3paf6thread5MutexC1EPKci(&s_giant_lock, "ScePafCallListListener", 0);
#endif
	return __aeabi_atexit(&s_giant_lock,
		(void (*)(void *))_ZN3paf6thread5MutexD1Ev, &__dso_handle);
}
