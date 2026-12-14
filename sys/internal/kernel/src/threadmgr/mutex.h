/*
 * SceKernelThreadMgr: the mutex object (SceUIDMutexObject), shared with the
 * condition variables that wait on it.
 */

#ifndef THREADMGR_MUTEX_H
#define THREADMGR_MUTEX_H

#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmem/spinlock.h>
#include <kernel/mutex.h>
#include "private.h"
#include <kernel/uid_waitable.h>
#include "priority_change.h"

#define MUTEX_ATTR_KERNEL		0x00000040	/* created by the kernel: no boost limits */
#define MUTEX_ATTR_UNLIMITED		0x00004000

/* the mutex state proper (0x30), cleared by the constructor; releaseMutex works on it */
typedef struct ThreadmgrMutexCore {
	uint32_t reserved0;			/* 0x28: zeroed */
	SceUID mutexId;				/* 0x2c: printed as the mutex ID; -1 or a process-type UID */
	ListNode ownerLink;	/* 0x30: in the owner's ownedMutex list */
	int initCount;				/* 0x38 */
	int lockCount;				/* 0x3c */
	struct ThreadCB *owner;	/* 0x40 */
	int ceilingPriority;			/* 0x44 */
	ListNode conds;		/* 0x48: the condition variables bound to it */
	SceUID puid;				/* 0x50: the creating process's PUID */
	uint32_t reserved1;
} ThreadmgrMutexCore;

/* SceUIDMutexObject (0x58) */
typedef struct SceUIDMutexObject {
	SceUID ownerPid;			/* 0x00: the object base's first word */
	SceClass *cls;
	struct UIDEntry *uidEntry;		/* 0x08: the GUID entry */
	void *cacheNext;			/* 0x0c: the next cached object; &uidEntry while in use */
	struct ThreadmgrWaitQueue *next;	/* 0x10: the waiters (ThreadmgrWaitQueue from here) */
	struct ThreadmgrWaitQueue *prev;
	SceKernelSpinlock lock;			/* 0x18 */
	uint32_t waiting;			/* 0x1c */
	uint32_t attr;				/* 0x20 */
	uint32_t reserved;			/* 0x24: zeroed */
	ThreadmgrMutexCore core;		/* 0x28 */
} SceUIDMutexObject;

/* SceUIDCondObject (0x40) */
typedef struct SceUIDCondObject {
	SceUID ownerPid;			/* 0x00: the object base's first word */
	SceClass *cls;
	struct UIDEntry *uidEntry;		/* 0x08: the GUID entry */
	void *cacheNext;			/* 0x0c: the next cached object; &uidEntry while in use */
	struct ThreadmgrWaitQueue *next;	/* 0x10: the waiters (ThreadmgrWaitQueue from here) */
	struct ThreadmgrWaitQueue *prev;
	SceKernelSpinlock lock;			/* 0x18 */
	uint32_t waiting;			/* 0x1c */
	uint32_t attr;				/* 0x20 */
	uint32_t reserved;			/* 0x24: zeroed */
	const void *option;			/* 0x28: from here on cleared by the constructor */
	SceUID mutexId;				/* 0x2c: -1 once the mutex is gone */
	ListNode mutexLink;	/* 0x30: in the mutex's conds list */
	SceUID waitCondId;			/* 0x38: PLACEHOLDER: -1, matched against waiters' */
	SceUID puid;				/* 0x3c */
} SceUIDCondObject;

#define COND_FROM_MUTEX_LINK(link) \
	((SceUIDCondObject *)((uintptr_t)(link) - offsetof(SceUIDCondObject, mutexLink)))
#define MUTEX_FROM_OWNER_LINK(link) \
	((SceUIDMutexObject *)((uintptr_t)(link) - offsetof(SceUIDMutexObject, core.ownerLink)))

_Static_assert(sizeof(SceUIDMutexObject) == 0x58, "SceUIDMutexObject size");

#define PRIORITY_USER_LOW		0x80	/* user priorities are 0x80..0xfb */
#define PRIORITY_USER_COUNT		0x7c
#define PRIORITY_USER_LOWEST		0xfc

typedef void (*ThreadmgrPriorityProbeHandler)(const struct ThreadmgrSchedProbeDescriptor *probe,
	SceUID threadId, SceUID pid, int oldPriority, int newPriority);
typedef void (*ThreadmgrPriorityHook)(SceUID pid, SceUID threadId, int newPriority,
	int oldPriority);

static inline unsigned int ThreadmgrCpuId(void)
{
	uint32_t mpidr;

	__asm__ volatile("mrc p15, 0, %0, c0, c0, 5" : "=r"(mpidr));
	return mpidr & 3;
}

static inline void ListLinkRemove(ListNode *link)
{
	link->next->prev = link->prev;
	link->prev->next = link->next;
}

/*
 * Tells the tracers and the hook that a thread's priority moved. Each caller is a
 * __sched_:change__pri probe site of its own (SCHED_PROBE(site, ...)).
 */
#define notifyPriorityChange(thread, oldPriority, site)				\
	do {									\
		__asm__ volatile(".global " #site "CodeSite\n" #site "CodeSite:");	\
		notifyPriorityChangeAt((thread), (oldPriority), &site##Handler,	\
				       &site##Descriptor);			\
	} while (0)

static inline void notifyPriorityChangeAt(struct ThreadCB *thread, int oldPriority,
					  volatile uintptr_t *handler,
					  const struct ThreadmgrSchedProbeDescriptor *descriptor)
{
	ThreadmgrPriorityProbeHandler probe;
	ThreadmgrPriorityHook hook;
	SceUID threadId;

	if (s_threadmgrRuntime.manager->paHooks[1])
		issueCallPAPriorityHookIntrRequest(ThreadmgrCpuId(), thread->processId,
			thread->threadId, oldPriority, thread->currentPriority);
	probe = (ThreadmgrPriorityProbeHandler)*handler;
	if (probe != NULL) {
		threadId = thread->userThreadId;
		if (threadId < 0)
			threadId = thread->threadId;
		probe(descriptor, threadId, thread->process->pid, oldPriority,
		      thread->currentPriority);
	}
	hook = (ThreadmgrPriorityHook)s_threadmgrRuntime.priorityChangeHook;
	if (hook != NULL) {
		threadId = thread->userThreadId;
		if (threadId < 0)
			threadId = thread->threadId;
		hook(thread->process->pid, threadId,
		     thread->currentPriority, oldPriority);
	}
}

int getMutexInfo(SceUID mutexId, SceKernelMutexInfo *info);
void acquireMutex(SceUIDMutexObject *mutex, struct ThreadCB *thread, int count);
int releaseMutex(ThreadmgrMutexCore *core);
int findNextCeilingPriority(struct ThreadCB *thread);
uint32_t releaseAllMutex(struct ThreadCB *thread);
int mutexProcessExit(SceProcessObject *process);
int lockMutexForCond(SceUID mutexId, int count, SceUInt32 *timeout, int callbacks, SceUID condId);
int unlockMutexForCond(SceUID mutexId, int count);

/* mutex.c */
void startMutex(void);

#endif
