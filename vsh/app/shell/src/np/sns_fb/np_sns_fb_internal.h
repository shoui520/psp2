/*
 * np_sns_fb_internal.h
 * Internal declarations for SceNpSnsFb server/client subsystem
 * (3.650.011-CEX: 0x81338ADC..0x81342600, heap/mutex: 0x813F85B4..0x813F8920).
 */
#ifndef VSH_APP_SHELL_SRC_NP_SNS_FB_INTERNAL_H
#define VSH_APP_SHELL_SRC_NP_SNS_FB_INTERNAL_H

#include <stddef.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>

#define NP_SNS_FB_ERROR_ALREADY_INITIALIZED	(-2141875199)	/* 0x80559401 */
#define NP_SNS_FB_ERROR_NOT_INITIALIZED		(-2141875198)	/* 0x80559402 */
#define NP_SNS_FB_ERROR_INVALID_ARGUMENT	(-2141875197)	/* 0x80559403 */
#define NP_SNS_FB_ERROR_OUT_OF_MEMORY		(-2141875196)	/* 0x80559404 */
#define NP_SNS_FB_ERROR_ABORTED			(-2141875194)	/* 0x80559406 */
#define NP_SNS_FB_ERROR_INTERNAL		(-2141875192)	/* 0x80559408 */

#define NP_SNS_FB_JOB_ERROR_SHUTDOWN		(-2141911538)	/* 0x8055060E */
#define NP_SNS_FB_JOB_ERROR_NO_THREAD		(-2141911422)	/* 0x80550682 */
#define NP_SNS_FB_JOB_ERROR_DUPLICATE		(-2141911421)	/* 0x80550683 */
#define NP_SNS_FB_JOB_ERROR_ALREADY_STARTED	(-2141911420)	/* 0x80550684 */
#define NP_SNS_FB_JOB_ERROR_STOPPING		(-2141911419)	/* 0x80550685 */
#define NP_SNS_FB_JOB_ERROR_NOT_FOUND		(-2141911418)	/* 0x80550686 */

namespace sce {
namespace Np {
namespace SnsFb {

typedef void *(*AllocFn)(SceSize size);
typedef void (*FreeFn)(void *ptr);

/* Base class for heap-allocated SnsFb objects (vtable 0x8154179C) */
class SnsFbHeapObject {
public:
	SnsFbHeapObject();
	virtual ~SnsFbHeapObject();
	static void *operator new(SceSize size);
	static void operator delete(void *ptr);
};

/* Heap management (0x813F85E0..0x813F882B) */
int snsFbHeapInitCallback(AllocFn allocFn, FreeFn freeFn);
void snsFbHeapTerm(void);
void *snsFbMalloc(SceSize size);
void snsFbFree(void *ptr);

/* Recursive LwMutex wrapper (vtable 0x815417AC, sizeof == 0x28) */
class SnsFbMutex : public SnsFbHeapObject {
public:
	explicit SnsFbMutex(const char *name);
	virtual ~SnsFbMutex();
	void Lock(void);
	void Unlock(void);

private:
	SceUInt32 m_reserved;		/* +0x04 */
	SceKernelLwMutexWork m_work;	/* +0x08 */
};

/* Scoped mutex lock guard (vtable 0x815417BC, sizeof == 0x08) */
class SnsFbLockGuard : public SnsFbHeapObject {
public:
	explicit SnsFbLockGuard(SnsFbMutex *mutex);
	virtual ~SnsFbLockGuard();

private:
	SnsFbMutex *m_mutex;		/* +0x04 */
};

class SnsFbJobQueue;

/* Base class for async server jobs (vtable 0x8153CEA4, sizeof == 0x20) */
class SnsFbJobBase : public SnsFbHeapObject {
public:
	explicit SnsFbJobBase(const char *name);
	virtual ~SnsFbJobBase();
	virtual void OnCancel(int err) = 0;
	virtual int Run(void) = 0;
	virtual void Finish(int err);

	int m_reqId;			/* +0x04 */
	const char *m_name;		/* +0x08 */
	int m_state;			/* +0x0C */
	SnsFbJobBase *m_next;		/* +0x10 */
	SnsFbJobBase *m_prev;		/* +0x14 */
	SnsFbJobQueue *m_queue;		/* +0x18 */
	int m_result;			/* +0x1C */
};

} /* namespace SnsFb */
} /* namespace Np */
} /* namespace sce */

#endif /* VSH_APP_SHELL_SRC_NP_SNS_FB_INTERNAL_H */
