/*
 * SceKernelThreadMgr: the calling context of an export (TPIDRURO's syscall
 * flag, the caller's SDK version).
 */

#ifndef THREADMGR_SYSCALL_CONTEXT_H
#define THREADMGR_SYSCALL_CONTEXT_H

#include <stdint.h>
#include <scetypes.h>
#include "private.h"
#include <kernel/sysmem/sysroot.h>

#define USERRO_IN_SYSCALL		0x00010000	/* TPIDRURO: serving a user syscall */
#define SYSCALL_ERROR_BIT		0x40000000	/* set in errors returned to a syscall */
#define SDK_VERSION_KERNEL		THREADMGR_KERNEL_SYSVER	/* kernel callers: the firmware's SDK (0x03650011 on 3.65) */

static inline int ThreadmgrIntrDisabled(void)
{
	uint32_t cpsr;

	__asm__ volatile("mrs %0, cpsr" : "=r"(cpsr));
	return (cpsr >> 7) & 1;
}

/* TPIDRURO: exports save it and shift it left 16 for their duration */
static inline uint32_t ThreadmgrUserRoWord(void)
{
	uint32_t value;

	__asm__ volatile("mrc p15, 0, %0, c13, c0, 3" : "=r"(value));
	return value;
}

static inline void ThreadmgrSetUserRoWord(uint32_t value)
{
	__asm__ volatile("mcr p15, 0, %0, c13, c0, 3" : : "r"(value));
}

static inline int ThreadmgrInSyscall(void)
{
	return (ThreadmgrUserRoWord() & USERRO_IN_SYSCALL) != 0;
}

/*
 * No thread context: Sony lays this error block out first, as the likely
 * path (the exports test it before anything else).
 */
#define ThreadmgrNoContext()	__builtin_expect(currentThreadContext() == NULL, 1)

/* the SDK version the calling thread's process was built with */
static inline void ThreadmgrCallerSdkVersion(struct ThreadCB *thread,
					     SceUInt32 *version)
{
	if (thread == NULL || thread->processId == SCE_KERNEL_PROCESS_ID)
		*version = SDK_VERSION_KERNEL;
	else if (SceSysrootForDriver_CAE820B2(thread->processId, version) < 0)
		*version = 0;
}

#endif
