/* C representation of paf::common::CallList and its list<CallItem> nodes. */
#ifndef PAF_COMMON_CALL_LIST_H
#define PAF_COMMON_CALL_LIST_H

#include "../std/stdc++/new.h"
#include "../thread/mutex.h"
#include <stddef.h>

typedef void (*Function)(void *userdata);

typedef struct CallItem {
	Function m_func;
	void *m_data;
} CallItem;

typedef struct CallItemNode {
	struct CallItemNode *prev;
	struct CallItemNode *next;
	CallItem val;
} CallItemNode;

typedef struct CallItemList {
	CallItemNode *root_node;
	unsigned int count;
	/* Each empty C++ allocator still occupies a byte in the list object. */
	unsigned char alloc_value;
	unsigned char alloc_node;
} CallItemList;

typedef struct CallList {
	CallItemList m_list;
	CallItemNode *m_iterator;
	unsigned char m_iterator_updated;
	RMutex m_item_mtx;
} CallList;

typedef char CallItemNodeSizeCheck[sizeof(CallItemNode) == 16 ? 1 : -1];
typedef char CallListSizeCheck[sizeof(CallList) == 56 ? 1 : -1];
typedef char CallListMutexOffsetCheck[offsetof(CallList, m_item_mtx) == 24 ? 1 : -1];

/* C spellings of Sony's C++ ABI entry points. */
#define CallListRegister _ZN3paf6common8CallList8RegisterEPFvPvES2_
#define CallListUnregister _ZN3paf6common8CallList10UnregisterEPFvPvES2_
#define CallListGetNum _ZN3paf6common8CallList6GetNumEv
#define CallListUpdate _ZN3paf6common8CallList6UpdateEPNS_6thread5MutexE
#define CallListConstruct _ZN3paf6common8CallListC1Ev
#define CallListConstructBase _ZN3paf6common8CallListC2Ev

void CallListRegister(CallList *self, Function entry, void *userdata);
void CallListUnregister(CallList *self, Function entry, void *userdata);
unsigned int CallListGetNum(CallList *self);
void CallListUpdate(CallList *self, Mutex *extMtx);
CallList *CallListConstruct(CallList *self);
CallList *CallListConstructBase(CallList *self);

#ifdef PAF_BUILD_2014
static inline __attribute__((always_inline)) void CallListPushBack(CallItemList *list, const CallItem *item)
{
	if (!list->root_node)
		return;

	CallItemNode *node = (CallItemNode *)PafNew(sizeof(*node));

	if (node) {
		node->val.m_func = item->m_func;
		node->val.m_data = item->m_data;
	} else {
		node = list->root_node;
	}
	if (node != list->root_node) {
		node->prev = list->root_node->prev;
		node->next = list->root_node;
		list->root_node->prev->next = node;
		list->root_node->prev = node;
		++list->count;
	}
}

static inline __attribute__((always_inline)) void CallListUpdateInline(CallList *self, Mutex *extMtx)
{
	CallItemNode *item = self->m_list.root_node;

	if (item)
		item = item->next;
	self->m_iterator = item;
	while (item != self->m_list.root_node) {
		_ZN3paf6thread6RMutex4LockEv(&self->m_item_mtx);
		if (extMtx)
			_ZN3paf6thread5Mutex6UnlockEv(extMtx);
		item->val.m_func(item->val.m_data);
		_ZN3paf6thread6RMutex6UnlockEv(&self->m_item_mtx);
		if (extMtx)
			_ZN3paf6thread5Mutex4LockEv(extMtx);
		item = self->m_iterator;
		if (self->m_iterator_updated) {
			self->m_iterator_updated = 0;
		} else if (item) {
			item = item->next;
			self->m_iterator = item;
		}
	}
}
#else
void CallListPushBack(CallItemList *list, const CallItem *item);
#endif

/* the allocation-failure handler in ScePafStdc */
extern int ScePafStdc_D608246A(void);

/* CallList's constructor, inline in Sony's header: MainThreadCallList's listener builds its
   list with it too */
static inline __attribute__((always_inline)) CallList *CallListInitialize(CallList *self)
{
	self->m_list.count = 0;
	CallItemNode *root = (CallItemNode *)PafNew(sizeof(*root));
#ifndef PAF_BUILD_2014
	if (!root)
		ScePafStdc_D608246A();
#endif
	self->m_list.root_node = root;
	if (root) {
		root->prev = root;
		root->next = root;
		root = self->m_list.root_node;
	}
	self->m_iterator = root;
	self->m_iterator_updated = 0;
	_ZN3paf6thread6RMutexC1EPKci(&self->m_item_mtx, "ScePafCallListItem", 0);
	return self;
}

#endif
