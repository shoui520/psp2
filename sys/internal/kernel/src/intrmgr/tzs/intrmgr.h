/*
 * SceKernelIntrMgr, secure-world build (slb2:kbl/SceKernelIntrMgr).
 *
 * Sony built it from the os0 intrmgr.c with TrustZone-only parts (the
 * monitor call table, the L2 cache controller and kernel-area services), plus
 * dmacmgr_tzs.c, usleep.c and access_mode.c. It calls the ForTZS libraries of
 * the secure kernel.
 */
#pragma once

/* the ForTZS imports under their os0 names, before any declaration */
#if !defined(INTRMGR_SKBL)
#include <kernel/sysmem/debug_tzs.h>
#endif

#include <fw.h>
#include <scetypes.h>
#include <kernel/sysmem/sysmem.h>
#include <kernel/sysmem/utils.h>
#include <kernel/sysmem/pmmgr.h>
#include <kernel/sysmem/debug.h>
#include <kernel/error.h>
#include <kernel/intrmgr.h>
#include <kernel/intrmgr_tzs.h>
#include "../intrmgr_state.h"
#include <kernel/sysmem/dipsw.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/sysmem/sysroot.h>
#include <kernel/excpmgr.h>

/* SKBL builds this module into the secure kernel boot loader (INTRMGR_SKBL) */

/* intrmgr.c */
extern IntrState g_intrState;
extern volatile GicCpuInterface *volatile g_intrCpuInterface;
extern SceKernelMonitorCallHandler *g_moncallTable;
extern SceUID g_moncallTableUid;

#if !defined(INTRMGR_SKBL)
int IllegalContext(void);
#endif

/* intrmgr_entry.S */
extern SceExcpmgrHandler monitorFiqEntry, monitorSmcEntry;
void enableInterrupts(void);

/* monitor calls of dmacmgr_tzs.c (names unknown) */
#define DMAC_MONCALL_SET_ACCESS0	0x168
#define DMAC_MONCALL_SET_ACCESS1	0x169

/* dmacmgr_tzs.c */
int initDmacSecure(void);

/* usleep.c */
int InitUsleepTimer(int remap);

/* access_mode.c */
int RegisterAccessModeMonitorCall(void);
