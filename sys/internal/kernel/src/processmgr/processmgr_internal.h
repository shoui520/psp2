/*
 * SceProcessmgr internals shared by the module's sources.
 *
 * Source files follow Sony's (from the 4.00 debug records): processmgr.c and
 * budget.c; the kernel libc time wrappers at the end of the module have no
 * debug records (libctime.c, name unknown).
 */

#ifndef PROCESSMGR_INTERNAL_H
#define PROCESSMGR_INTERNAL_H

#include <scetypes.h>
#include <fw.h>
#include <kernel/error.h>
#include <kernel/sysmem/sysmem.h>
#include <kernel/sysmem/debug.h>
#include <kernel/sysmem/procevent.h>
#include <kernel/threadcb.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/sysmem/dipsw.h>
#include <kernel/sysmem/suspend.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/sysmem/uid_class.h>
#include <kernel/sysmem/uid_guid.h>
#include <kernel/intrmgr.h>
#include <kernel/acmgr.h>
#include <kernel/iofilemgr_driver.h>
#include <kernel/sysmem/sysroot.h>
#include <kernel/sysmem/utils.h>
#include <kernel/excpmgr.h>
#include <kernel/modulemgr_driver.h>
#include <kernel/process.h>
#include <kernel/processmgr_driver.h>

/* SceProcessObject.attr */
#define PROCESS_ATTR_LOAD_DEBUG		0x00010000	/* name unknown: LoadProcessImage flag */
#define PROCESS_ATTR_NOT_ACTIVE		0x00400000	/* not counted in the budget's active processes */
#define PROCESS_ATTR_PRIORITY		0x10000000	/* the given main thread priority */
#define PROCESS_ATTR_STACK_SIZE		0x20000000	/* the given main thread stack size */
#define PROCESS_ATTR_LOAD_FLAG		0x40000000
#define PROCESS_ATTR_SUSPENDED		0x80000000	/* created suspended (preload) */

/* requests queued to the process event thread */
#define PROCESS_REQUEST_EXIT		0x01
#define PROCESS_REQUEST_KILL		0x02
#define PROCESS_REQUEST_SUSPEND		0x04
#define PROCESS_REQUEST_RESUME		0x08
#define PROCESS_REQUEST_DEBUG_SUSPEND	0x10
#define PROCESS_REQUEST_FORCE_KILL	0x20
#define PROCESS_REQUEST_EXIT_SPAWN	0x40
#define PROCESS_REQUEST_FORCE_SUSPEND	0x80

/* process event handler events: sysmem/procevent.h */

#define PROCESS_THREAD_VECTOR_MAX	192

/* the line of a debug record in Sony's processmgr.c: the 3.6x builds' source is shorter */
#define FW_LINE(_line, _line36x)	((_line) - ((_line) - (_line36x)) * !FW_IS_400)

_Static_assert(sizeof(ProcessBudget) == 0x74, "ProcessBudget size");

/* the system call state in TPIDRURO (see the module manager) */
static inline SceUInt32 ProcessSyscallEnter(void)
{
	SceUInt32 t;

	__asm__ volatile("mrc p15, 0, %0, c13, c0, 3" : "=r"(t));
	__asm__ volatile("mcr p15, 0, %0, c13, c0, 3" :: "r"(t << 16) : "memory");
	return t;
}

static inline void ProcessSyscallLeave(SceUInt32 t)
{
	__asm__ volatile("mcr p15, 0, %0, c13, c0, 3" :: "r"(t) : "memory");
}

/* processmgr.c */
extern SceClass g_processClass;
SceProcessObject *GetCurrentProcess(void);

/* libctime.c */
SceUInt32 ProcessmgrLibcClock(void);
int ProcessmgrLibcGmtime_r(const SceKernelTime *t, ProcessTm *tm);
int ProcessmgrLibcLocaltime_r(const SceKernelTime *t, ProcessTm *tm);
int ProcessmgrLibcMktime(ProcessTm *tm, SceKernelTime *t, ProcessTimezone *tz);

/* budget.c */
extern ProcessBudget *g_gameBudget;
extern ProcessBudget *g_kernelBudget;
int BudgetLock(ProcessBudget *budget);
int BudgetUnlock(ProcessBudget *budget);
SceUID BudgetGetKernelBudgetId(void);
int BudgetIDtoBudgetObj(SceUID budgetId, ProcessBudget **budget);
int SetBudget(SceUInt32 type, SceUID addressSpace, ProcessBudget *budget);
int CreateDefaultBudget(void);

#endif
