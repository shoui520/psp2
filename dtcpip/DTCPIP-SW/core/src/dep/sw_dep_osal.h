/*
 * Kernel object types behind the dep-layer OSAL helpers (sw_dep_inline.h), and the
 * middleware hooks those helpers call.
 */

#ifndef SW_DEP_OSAL_H
#define SW_DEP_OSAL_H

#include <scetypes.h>
#include <kernel/threadmgr.h>

#ifdef __cplusplus
extern "C" {
#endif

/* lightweight condition-variable event */
struct SwDepEvent {
	SceKernelLwCondWork cond;	/* 0x00 (16 B) */
	SceKernelLwMutexWork mutex;	/* 0x10 (32 B) */
	int signaled;			/* 0x30 (4 B, struct padded to 56 B) */
};

/* thread handle; the trampoline calls entry(user) */
struct SwDepThread {
	int (*entry)(void *user);	/* 0x00 */
	SceUID threadId;		/* 0x04 */
	void *user;			/* 0x08 */
};

int swMwTrace(const char *format, ...);
int SwsGetToolMode(void);
int SwsGetAffinity(void);
int SwMwThreadTrampoline(SceSize args, void *argument);

#ifdef __cplusplus
}
#endif

#endif /* SW_DEP_OSAL_H */
