/* Sysroot state, descriptor and shared time services. */
#include <stddef.h>
#include <kernel/sysmem/uid_guid.h>
#include <stdint.h>
#include <kernel/kbl_param.h>
#include <kernel/timer_regs.h>
#include <kernel/sysmem/cpu.h>
#include <fw.h>
#include <kernel/sysmem/debug.h>
#include <kernel/error.h>
#include <kernel/threadcb.h>
#include <kernel/sysmem/sysroot_processmgr.h>
#include <kernel/sysmem/sysroot_modulemgr.h>
#include <kernel/sysmem/sysroot_pamgr.h>
#include <kernel/sysmem/sysroot_dfmgr.h>
#include <kernel/sysmem/sysroot_hid.h>
#include <kernel/sysmem/sysroot_bt.h>
#include <kernel/sysmem/sysroot_acmgr.h>
#include <kernel/sysmem/sysroot_process_events.h>
#include <kernel/sysmem/sysroot_dbgp.h>
#include <kernel/sysmem/sysroot_threadmgr.h>
#include <kernel/sysmem/sysroot_init.h>
#include <kernel/sysmem/sysroot_netps.h>
#include <kernel/sysmem/sysroot_appmgr.h>
#include <kernel/sysmem/sysroot.h>
#include <kernel/sysmem/sysclib.h>
#include "sysmem_boot.h"
#if SYSMEM_NSKBL
#include <string.h>
#include <kernel/kernel_boot_param.h>
#include <kernel/sysmem/sysmem.h>
#endif
#include "sysmem_internal.h"

/* 16 bytes sysroot copies whole (a session ID, the debug flags) */
struct SysrootWordBlock128 {
	uint32_t words[4];
} __attribute__((may_alias));

struct SysrootInitCallbackSlot {
	SysrootInitCallback callback;
	void *argument;
};


/*
 * The debugger's event notifiers (deci4p_sdbgp registers them): each sends
 * the host one event. Exported to the modules that raise them.
 */
struct SysrootDebugNotifiers {
	uint32_t size;
	uint32_t vipRpc;		/* event 40 */
	uint32_t veneziaRpc;		/* event 41 */
	uint32_t syscon;		/* event 52, syscon's logger */
	uint32_t appMgr;		/* event 51 */
	uint32_t power[2];		/* event 49 */
};

/* the debugger's profiling timers (deci4p_sdbgp): all reset, one started, one stopped */
struct SysrootProfiler {
	int (*reset)(uint32_t, uint32_t, uint32_t);
	int (*start)(uint32_t, uint32_t, uint32_t);
	int (*stop)(uint32_t, uint32_t, uint32_t);
};

/* a CPU's block the exception vectors are given (excpmgr); sysmem never looks inside */
struct SysrootPerCpu {
	uint8_t data[0x20];
};

struct SysrootState {
	void *object;				/* the UID object header */
	void *cls;
	uint32_t size;
	uint32_t magic;
	volatile SceKernelSpinlock bootHeapLock;
	SceSize bootHeapCapacity;
	uintptr_t bootHeapCursor;
	uint32_t perCpuCount;			/* 0x1c */
	struct SysrootPerCpu *perCpu;		/* 0x20: one per CPU */
	uint32_t bootFlags;
	uint32_t status;
	SceCorelockContext corelock;		/* 0x2c */
	void *modulePrivate[14];
	SceKblParam *kblParam;
	struct SceKernelBootParam *bootArgs;	/* 0x70: cleared after boot */
	SceUInt32 factorySystemSwVersion;
	SceUInt32 pervasiveDword;		/* 0x78: a pervasive register the bootloader read */
	SceUInt32 kermitRevision;		/* 0x7c */
	union {
		uint32_t modelInfo;		/* 0x80 */
		struct {
			uint16_t modelInfoLow;
			uint16_t model;		/* 1 PS Vita, 2 PS TV */
		};
	};
	volatile uint32_t modelCapability;
	volatile SceLongTimerRegisters *sharedTime;
	volatile SceKernelSpinlock initCallbackLock;
	uint32_t initCallbackBase;
	struct SysrootInitCallbackSlot initCallbacks[9][8];
	int (*threadMgrStartAfterProcess)(void);
	int (*iofilemgrStart)(void);
	void *uidPlaceholderObject;		/* 0x2dc: the boot loaders' */
	void *fallbackPUIDEntryHeap;
	char *memBlockNames[9];		/* 0x2e4 */
	SceUID sysrootUid;			/* 0x308 */
	uint32_t sysrootClass;			/* 0x30c */
	void *fallbackAddressSpaceCB;
	void *intrMMUContext;			/* 0x314 */
	void *vbaseResetVector;
	unsigned int *vbaseMonitorVector;	/* 0x31c: MVBAR */
	void *sharedMemory;
	const SysrootAcmgrOps *acmgrOps;
	SysrootAppMgrSpawnProcess appMgrSpawnProcess;
	int (*getShellPid)(void);
	SceUID (*getThreadId)(void);
	int (*isUserModeThread)(void);
	SceUID (*getProcessId)(void);
	uint32_t (*getCurrentProcessCB)(void);
	void *(*getCurrentAddressSpaceCB)(void);
	const SysrootModulemgrOps *modulemgrOps;
	void *(*getCurrentUIDEntryHeapCB)(void);
	void (*returnFromExcpToThread)(void *context, void *thread);
	int (*getThreadAccessLevel)(void);
	int (*trapThreadAfterSyscall)(struct ThreadSyscallFrame *frame, SceUInt32 *result,
				      SceUInt32 request);
	int (*getCurrentThreadAttr)(uint32_t *attr);
	uint32_t registeredPid;			/* 0x35c: DD7821AA sets, 340575CB returns */
	const SysrootProcessmgrRuntimeOps *processmgrRuntimeOps;
	const SysrootProcessmgrOps *processmgrOps;
	int (*licMgrGetLicenseStatus)(void);
	SysrootUtMgrHasFlag utMgrHasPsmTestFlag;
	SysrootUtMgrHasFlag utMgrHasSystemDataFilePlayReadyFlag;
	SysrootBusErrorHandler busErrorHandler;	/* 0x374: deci4p_sdfmgr's, buserror calls it */
	SysrootBusErrorGetInfo busErrorGetInfo;	/* 0x378: buserror's record reader */
	SysrootCoredumpTrigger coredumpTrigger;
	int (*coredumpCancel)(int arg);
	SysrootCoredumpAddThread coredumpAddThread;	/* 0x384: coredump's, for each thread of a faulting process */
	SysrootTtyGetLogRaw ttyGetLogRaw;	/* tty2uart's */
	SysrootUtMgrHasAuthId utMgrHasAuthId;	/* 0x38c: post_ss_mgr's, acmgr asks */
	int (*utMgrGetTrilithiumBuffer)(void *buffer);
	SysrootUtMgrHasFlag utMgrHasNpTestFlag;
	int (*getSystemSwVersion)(void);
	SysrootLedSetMode ledSetMode;		/* 0x39c: power's sceLedSetMode */
	const struct SysrootSelfImage *selfImages;
	int (*getNidName)(uint32_t nid, const char **name);
	SysrootSysStateEvent sysStateEvent;	/* 0x3a8: deci4p_(s)dfmgr's, sysstatemgr reports boot */
	SysrootSendSystemError sendSystemError;	/* 0x3ac: deci4p_sdfmgr's */
	const SysrootDfmgrOps *dfmgrOps;
	SysrootSetSwInfoInt setSwInfoInt;	/* 0x3b4: deci4p_tsmp's */
	SysrootSetSwInfoStr setSwInfoStr;
	SysrootSetSwInfoBin setSwInfoBin;
	int (*syncLocalTime)(void);		/* 0x3c0: deci4p_tsmp's */
	const SysrootProcessEventOps *processEventOps;
	const SysrootDbgpOps *dbgpOps;
	SysrootNetHook dbgpNetAttach;		/* 0x3cc: net_ps's debug hooks, for deci4p_dbgp */
	SysrootNetHook dbgpNetDetach;
	SysrootTmcpCommand tmcpCommand;		/* 0x3d4: deci4p_tmcp's command handler */
	void (*debugHook)(void);		/* 0x3d8: deci4p_sdbgp registers NULL */
	SysrootNetHook sdbgpNetAttach;		/* 0x3dc: the same net_ps hooks, for deci4p_sdbgp */
	SysrootNetHook sdbgpNetDetach;
	int (*appMgrGetAppInfoByPid)(int pid, void *out);	/* 0x3e4: appmgr's, for debuggers */
	int (*appMgrGetAppInfoByAppId)(int appId, void *out);
	int (*appMgrGetAppList)(void *out);
	SysrootPfsMgrGetMountInfo pfsMgrGetMountInfo;	/* 0x3f0: pfsmgr's */
	const SysrootBtOps *btOps;
	const SysrootHidOps *hidOps;
	struct SysrootDebugNotifiers *debugNotifiers;	/* 0x3fc */
	struct SysrootProfiler *profiler;		/* 0x400 */
	SysrootSetBootParameter setBootParameter;
	SysrootSendTargetStatus sendTargetStatus;
	unsigned int (*getTimebaseFrequency)(void);
	uint64_t (*getTimebaseValue)(void);
	volatile uint32_t *(*getTimebaseRegister)(unsigned int bank, unsigned int index);
	uint32_t magicEnd;
};

/* the AutoClockDown idle context lowio's idle loop uses */
struct SysrootAutoClockDownState {
	uint32_t armBaseClkConfig[2];		/* backup of the ARM base clock registers */
	uint32_t disableCountAndFlags;
};

struct SysrootAutoClockDownState SceSysrootForDriver_4B8C305A = { 0 };
/* the state's sysrootClass block, kept for 085C2BCB */
static uint32_t s_sysrootClass;

_Static_assert(sizeof(struct SysrootState) == 0x41c, "Sysroot state size");
_Static_assert(offsetof(struct SysrootState, modulePrivate) == 0x34,
	       "Sysroot module-private pointer table offset");
_Static_assert(offsetof(struct SysrootState, modelCapability) == 0x84,
	       "Sysroot model capability word offset");
_Static_assert(offsetof(struct SysrootState, processmgrOps) == 0x364,
	       "Sysroot process-manager services offset");
_Static_assert(offsetof(struct SysrootState, getThreadAccessLevel) == 0x350,
	       "Sysroot thread access-level service offset");
_Static_assert(offsetof(struct SysrootAutoClockDownState, disableCountAndFlags) == 8,
	       "Sysroot automatic clock-down counter offset");

_Static_assert(offsetof(struct SysrootState, kblParam) == 0x6c,
	       "Sysroot KBL parameter pointer offset");
_Static_assert(offsetof(struct SysrootState, sharedTime) == 0x88,
	       "Sysroot shared time pointer offset");

/* Native BSS starts at NULL; the module startup caller remains unimplemented. */
#if SYSMEM_NSKBL
static struct SysrootState *s_sysrootState;
#else
static struct SysrootState *volatile s_sysrootState;
#endif

#if SYSMEM_NSKBL
#define SYSROOT_MAGIC1	0xba97f5a1
#define SYSROOT_MAGIC2	0xa008b0c3

#if FW_DEBUG
int AssertSysroot(const struct SysrootState *pSysroot)
{
	if (pSysroot->magic != SYSROOT_MAGIC1) {
		SCE_DBG_PRINTF(0xb, 97, "pSysroot->magic1=0x%08x\n", pSysroot->magic);
		SCE_DBG_ASSERT_FAIL(98);
	}
	if (pSysroot->magicEnd != SYSROOT_MAGIC2) {
		SCE_DBG_PRINTF(0xb, 101, "pSysroot->magic2=0x%08x\n", pSysroot->magicEnd);
		SCE_DBG_ASSERT_FAIL(102);
	}
	return 0;
}
#endif /* FW_DEBUG */
#endif

void *sceKernelSysrootAlloc(SceSize size)
{
	struct SysrootState *state = s_sysrootState;
	uint32_t flags;
	uintptr_t cursor, end;

	flags = sceKernelSpinlockLowLockCpuSuspendIntr(&state->bootHeapLock);
	cursor = state->bootHeapCursor;
	end = cursor + size;
	if (end < (uintptr_t)state + state->bootHeapCapacity) {
		state->bootHeapCursor = (end + 0x1f) & ~0x1fU;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_sysrootState->bootHeapLock, flags);
		if (state->status > 2)
			SCE_DBG_PRINTF(0xb, 144,
				"Allocated after kernel heap ready: ptr=%p,size=%d,lr=%p\n",
				(void *)cursor, size, __builtin_return_address(0));
		return (void *)cursor;
	}
	SCE_DBG_PRINTF(0xb, 130, "vheap=0x%08x + 0x%08x > %p + 0x%08x\n",
		      cursor, size, state, state->bootHeapCapacity);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_sysrootState->bootHeapLock, flags);
	SCE_DBG_ASSERT_FAIL(132);
	return NULL;
}

void sceKernelSysrootSetStatus(uint32_t status)
{
	struct SysrootState *state = s_sysrootState;
	uint32_t flags;

	flags = sceKernelSpinlockLowLockCpuSuspendIntr(&state->bootHeapLock);
	state = s_sysrootState;
	if (state->status < status)
		state->status = status;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->bootHeapLock, flags);
}

#if !SYSMEM_NSKBL
int SceSysrootForKernel_BE1EF51C(const SysrootAcmgrOps *ops)
{
	s_sysrootState->acmgrOps = ops;
	return 0;
}

int SceSysrootForKernel_F8769E86(SceUID pid)
{
	const SysrootAcmgrOps *ops = s_sysrootState->acmgrOps;

	return ops ? ops->checkRemapCodeForUser(pid) : 0;
}

int SceSysrootForDriver_51F9C118(SceUID pid, SceUID spawnPid, SceUID prevPid,
				 uint64_t time)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	/* Native dispatch preserves r0 when no table is registered. */
	return ops ? ops->exitSpawn(pid, spawnPid, prevPid, time) : pid;
}

int SceSysrootForDriver_582616EC(SceUID pid, SceUID spawnPid, SceUID prevPid,
				 uint64_t time)
{
	const SysrootProcessEventOps *ops = s_sysrootState->processEventOps;

	return ops ? ops->exitSpawn(pid, spawnPid, prevPid, time) : pid;
}

int SceSysrootForDriver_0F07C3FC(const SysrootProcessEventOps *ops)
{
	if (!ops || ops->size != sizeof(*ops))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	s_sysrootState->processEventOps = ops;
	return 0;
}

int SceSysrootForKernel_3999F917(const SysrootDbgpOps *ops)
{
	if (!ops || ops->size != sizeof(*ops))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	s_sysrootState->dbgpOps = ops;
	return 0;
}

int SceSysrootForDriver_571E5B79(SceUID parentPid, SceUID pid, int flags,
				 void *process, uint64_t time)
{
	const SysrootProcessEventOps *ops = s_sysrootState->processEventOps;

	/* Native r3 is overwritten with the callback table before dispatch. */
	(void)process;
	return ops ? ops->processStart(parentPid, pid, flags, time) : parentPid;
}

int SceSysrootForDriver_9D058A32(SceUID pid, int exitStatus, uint64_t time)
{
	const SysrootProcessEventOps *ops = s_sysrootState->processEventOps;

	return ops ? ops->processExit(pid, exitStatus, time) : pid;
}

int SceSysrootForDriver_B501E861(SceUID pid, uint64_t time)
{
	const SysrootProcessEventOps *ops = s_sysrootState->processEventOps;

	return ops ? ops->processKill(pid, time) : pid;
}

int SceSysrootForDriver_C67A1FA9(SceUID pid, SceUID modid, int percent,
				 const char *path)
{
	const SysrootProcessEventOps *ops = s_sysrootState->processEventOps;

	return ops ? ops->loadProgress(pid, modid, percent, path) : pid;
}

int SceSysrootForDriver_C81B7E2B(SceUID pid, SceUID modid, uint64_t time)
{
	const SysrootProcessEventOps *ops = s_sysrootState->processEventOps;

	return ops ? ops->moduleStart(pid, modid, time) : pid;
}

int SceSysrootForDriver_20D2A0DF(SceUID pid, SceUID modid, uint64_t time)
{
	const SysrootProcessEventOps *ops = s_sysrootState->processEventOps;

	return ops ? ops->moduleStop(pid, modid, time) : pid;
}

int SceSysrootForDriver_421EFC96(SceUID pid)
{
	const SysrootProcessEventOps *ops = s_sysrootState->processEventOps;

	return ops ? ops->processQuery(pid) : SCE_ERROR_ERRNO_ENOTSUP;
}

int SceSysrootForDriver_1D61C837(SceUID pid, SceUID spawnPid, uint64_t time)
{
	const SysrootProcessEventOps *ops = s_sysrootState->processEventOps;

	return ops ? ops->processExitToSpawn(pid, spawnPid, time) : pid;
}
#endif

#if !defined(SYSMEM_SKBL)
/* the current thread's syscall frame (ThreadCB.userFrame), 0 outside a thread */
uint32_t SceSysrootForDriver_44EA3197(void)
{
	const ThreadCB *thread = getCurrentThreadCB();

	return thread ? (uint32_t)thread->userFrame : 0;
}
#endif

#if !SYSMEM_NSKBL
int SceSysrootForKernel_CBD377B7(int (*callback)(void))
{
	s_sysrootState->iofilemgrStart = callback;
	return 0;
}

int SceSysrootForKernel_DD7821AA(uint32_t value)
{
	s_sysrootState->registeredPid = value;
	return 0;
}

#endif

SceSize SceSysrootForKernel_EEB867C0(void)
{
	return sizeof(struct SysrootState);
}

#if !SYSMEM_NSKBL
int SceSysrootForDriver_F804F761(void)
{
	return 0;
}
#endif

__attribute__((noinline))
#if !SYSMEM_NSKBL
void InvokeInitCallback(uint32_t phase, uint32_t kind)
{
	struct SysrootState *state;
	uint32_t flags, current;

#if FW_DEBUG
	if (phase > 8) {
		SCE_DBG_ASSERT_FAIL(2735);
		return;
	}
	if (kind > 1) {
		SCE_DBG_ASSERT_FAIL(2741);
		return;
	}
#endif
	state = s_sysrootState;
	if (phase <= state->initCallbackBase) {
		SCE_DBG_ASSERT_FAIL(2747);
		return;
	}
	flags = sceKernelSpinlockLowLockCpuSuspendIntr(&state->initCallbackLock);
	state = s_sysrootState;
	for (current = state->initCallbackBase + 1; current <= phase; current++) {
		for (unsigned int slot = 0; slot < 8; slot++) {
			struct SysrootInitCallbackSlot *entry = &state->initCallbacks[current][slot];

			if (!entry->callback)
				break;
			sceKernelSpinlockLowUnlockCpuResumeIntr(&state->initCallbackLock, flags);
			/* The native invocation reloads both fields after unlocking. */
			entry->callback(kind, entry->argument);
			state = s_sysrootState;
			flags = sceKernelSpinlockLowLockCpuSuspendIntr(&state->initCallbackLock);
			state = s_sysrootState;
		}
		state->initCallbackBase++;
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->initCallbackLock, flags);
}

void SceSysrootForDriver_93CD44CD(uint32_t phase)
{
#if !FW_DEBUG
	if (phase > 8)
		return;
#endif
	InvokeInitCallback(phase, 0);
}

void SceSysrootForDriver_7C2C10E2(uint32_t phase, uint32_t kind)
{
#if !FW_DEBUG
	if (phase > 8 || kind > 1)
		return;
#endif
	InvokeInitCallback(phase, kind);
}
#endif

#if !defined(SYSMEM_SKBL)
int sceKernelRegisterInitCallback(SysrootInitCallback callback, uint32_t phase,
				  void *argument, int *result)
{
	struct SysrootInitCallbackSlot entry = { callback, argument };
	struct SysrootState *state;
	uint32_t flags, slot;
	int status;

	if (!callback || phase > 8)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	flags = sceKernelSpinlockLowLockCpuSuspendIntr(&s_sysrootState->initCallbackLock);
	state = s_sysrootState;
	if (phase < state->initCallbackBase) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&state->initCallbackLock, flags);
		status = callback(0, argument);
		if (result)
			*result = status;
		return 0;
	}
	for (slot = 0; slot < 8; slot++) {
		if (!state->initCallbacks[phase][slot].callback) {
			state->initCallbacks[phase][slot] = entry;
			status = 0;
			goto unlock;
		}
	}
	status = SCE_KERNEL_ERROR_ILLEGAL_COUNT;
#if FW_DEBUG
	if (sceKernelGetAssertLevel() > 0) {
		SCE_DBG_ASSERT_LEVEL(1, 0, 2719);
		state = s_sysrootState;
	}
#endif
unlock:
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->initCallbackLock, flags);
	return status;
}
#endif

#if !SYSMEM_NSKBL
int SceSysrootForKernel_F10AB792(uint32_t index, struct SysrootSelfInfo *info)
{
	const struct SysrootSelfImage *images;
	SceSize size;

	if (index > 2)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	if (!info)
		return SCE_KERNEL_ERROR_ILLEGAL_ADDR;
	if (info->size != sizeof(*info))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT_SIZE;
	images = s_sysrootState->selfImages;
	if (!images)
		return SCE_ERROR_ERRNO_ENOMEM;
	size = images[index].size;
	if (!size)
		return SCE_ERROR_ERRNO_ENOENT;
	info->selfData = images[index].data;
	info->selfSize = size;
	return 0;
}

void *SceSysrootForKernel_84783B71(void *sessionId)
{
	/* Native KBL byte arrays are word-aligned and read completely before stores. */
	const struct SysrootWordBlock128 *source =
		(const void *)s_sysrootState->kblParam->session_id;
	struct SysrootWordBlock128 *out = sessionId;
	uint32_t word0 = source->words[0], word1 = source->words[1];
	uint32_t word2 = source->words[2], word3 = source->words[3];

	out->words[0] = word0;
	out->words[1] = word1;
	out->words[2] = word2;
	out->words[3] = word3;
	return sessionId;
}

#ifdef SYSMEM_TZS
/* name unknown: the KBL's coredump session key, read a half at a time */
void *SceSysrootForTZS_32546BDB(void *key)
{
	const struct SysrootWordBlock128 *source =
		(const void *)s_sysrootState->kblParam->coredump_session_key;
	struct SysrootWordBlock128 *out = key;
	uint32_t word0 = source[0].words[0], word1 = source[0].words[1];
	uint32_t word2 = source[0].words[2], word3 = source[0].words[3];

	out[0].words[0] = word0;
	out[0].words[1] = word1;
	out[0].words[2] = word2;
	out[0].words[3] = word3;
	word0 = source[1].words[0];
	word1 = source[1].words[1];
	word2 = source[1].words[2];
	word3 = source[1].words[3];
	out[1].words[0] = word0;
	out[1].words[1] = word1;
	out[1].words[2] = word2;
	out[1].words[3] = word3;
	return key;
}
#endif
#endif

#if !defined(SYSMEM_SKBL)
int SceSysrootForDriver_46E72428(void *flags)
{
	const struct SysrootWordBlock128 *source =
		(const void *)s_sysrootState->kblParam->hardware_flags;
	struct SysrootWordBlock128 *out = flags;
	uint32_t word0 = source->words[0], word1 = source->words[1];
	uint32_t word2 = source->words[2], word3 = source->words[3];

	out->words[0] = word0;
	out->words[1] = word1;
	out->words[2] = word2;
	out->words[3] = word3;
	return 0;
}
#endif

#if !SYSMEM_NSKBL
int SceSysrootForKernel_79C9AE10(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	if (kbl->poweroff_factor & SCE_KBL_POWEROFF_USB_ENUM)
		return 1;
	return (kbl->wakeup_factor & 0x7f) == 0x0f;
}
#endif

int sceKernelSysrootIsSafeMode(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;
	uint32_t wakeupFactor, releasedControls;

	if (kbl->boot_flags[3] != 0xff)
		return 1;
	wakeupFactor = kbl->wakeup_factor & 0x7f;
	if (wakeupFactor != 0x0b) {
		if (wakeupFactor != 4)
			return wakeupFactor == 0x1f || wakeupFactor - 0x18 <= 1;
		if (!kbl->suspendinfo_adr)
			return 0;
	}
	releasedControls = ~kbl->hold_ctrl;
	if (((releasedControls >> 8) & 0x54) != 0x54)
		return 0;
	return (releasedControls & 0xc0) == 0;
}

#if !SYSMEM_NSKBL
int sceKernelSysrootGetThreadAccessLevel(void)
{
	int (*getThreadAccessLevel)(void) = s_sysrootState->getThreadAccessLevel;

	return getThreadAccessLevel ? getThreadAccessLevel() : 0;
}

int SceSysrootForKernel_26458702(const SysrootThreadmgrOps *ops)
{
	struct SysrootState *state;

	if (!ops || ops->size != sizeof(*ops))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	state = s_sysrootState;
	state->getThreadAccessLevel = ops->getThreadAccessLevel;
	state->getCurrentAddressSpaceCB = ops->getCurrentAddressSpaceCB;
	state->getCurrentUIDEntryHeapCB = ops->getCurrentUIDEntryHeapCB;
	state->returnFromExcpToThread = ops->returnFromExcpToThread;
	state->getThreadId = ops->getThreadId;
	state->isUserModeThread = ops->isUserModeThread;
	state->threadMgrStartAfterProcess = ops->threadMgrStartAfterProcess;
	state->getCurrentThreadAttr = ops->getCurrentThreadAttr;
	state->getProcessId = ops->getProcessId;
	state->getCurrentProcessCB = ops->getCurrentProcessCB;
	state->trapThreadAfterSyscall = ops->trapThreadAfterSyscall;
	return 0;
}
#endif

#if !defined(SYSMEM_SKBL)
void *sceKernelSysrootGetCurrentAddressSpaceCB(void)
{
	struct SysrootState *state = s_sysrootState;
	void *(*getCurrentAddressSpaceCB)(void) = state->getCurrentAddressSpaceCB;

	return getCurrentAddressSpaceCB ? getCurrentAddressSpaceCB() :
		state->fallbackAddressSpaceCB;
}
#endif

SceUID SceSysrootForKernel_7385CADE(void)
{
	SceUID (*getProcessId)(void) = s_sysrootState->getProcessId;

	return getProcessId ? getProcessId() : SCE_KERNEL_PROCESS_ID;
}

#if !defined(SYSMEM_SKBL)
int sceKernelSysrootIsUserModeThread(void)
{
	int (*isUserModeThread)(void) = s_sysrootState->isUserModeThread;

	return isUserModeThread ? isUserModeThread() : 0;
}
#endif

#if !SYSMEM_NSKBL
uint32_t sceKernelSysrootGetCurrentProcessCB(void)
{
	uint32_t (*callback)(void) = s_sysrootState->getCurrentProcessCB;

	return callback ? callback() : 0;
}

void *sceKernelSysrootGetCurrentUIDEntryHeapCB(void)
{
	void *(*getCurrentUIDEntryHeapCB)(void) = s_sysrootState->getCurrentUIDEntryHeapCB;

	return getCurrentUIDEntryHeapCB ? getCurrentUIDEntryHeapCB() : NULL;
}
#endif

SceUID SceSysrootForKernel_D441DC34(void)
{
	SceUID (*getThreadId)(void) = s_sysrootState->getThreadId;

	return getThreadId ? getThreadId() : -1;
}

#if !SYSMEM_NSKBL
int SysrootModuleStart(const struct SysmemBootContext *context)
{
	struct SysrootState *state = context->sysroot;

	s_sysrootState = state;
	if (state->size != sizeof(*state)) {
		SCE_PRINTF_WITH_INFO(0, 962,
			"Sysroot MISMATCH 0x%08x != 0x%08x (expect)\n",
			state->size, (unsigned int)sizeof(*state));
		state = s_sysrootState;
	}
	s_sysrootClass = state->sysrootClass;
	SceSysrootForDriver_4B8C305A.disableCountAndFlags =
		(state->kblParam->boot_type_indicator_1 & BOOT_TYPE_PRODUCT_MODE) ? 0x14 : 4;
	SceDebugForKernel_0EDA5174((uintptr_t)state->modulePrivate[2]);
	return 0;
}
#endif

struct SysrootPerCpu *SceSysrootForKernel_06182D59(unsigned int cpu)
{
	return &s_sysrootState->perCpu[cpu];
}

uint32_t SceSysrootForKernel_085C2BCB(void)
{
	return s_sysrootClass;
}

#if !SYSMEM_NSKBL
void *sceKernelSysrootGetModulePrivate(unsigned int index)
{
	return s_sysrootState->modulePrivate[index];
}
#endif

void sceKernelSysrootSetModulePrivate(unsigned int index, void *data)
{
	s_sysrootState->modulePrivate[index] = data;
}

#if !SYSMEM_NSKBL
void SceSysrootForKernel_5B5EBFB1(volatile SceLongTimerRegisters *time)
{
	s_sysrootState->sharedTime = time;
}

unsigned int SceSysrootForDriver_8AA268D6(unsigned int capability)
{
	/* the shift by register takes the low byte; 32 and up give 0 */
	return (s_sysrootState->modelCapability >> capability) & 1;
}

int sceKernelCheckModelCapability(unsigned int capability)
{
	switch (capability) {
	case 7:
	case 10:
		return (s_sysrootState->modelCapability >> capability) & 1;
	default:
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}
}
#endif

#if !SYSMEM_NSKBL
/* PLACEHOLDER: unnamed capability/attribute bits in the boot-process template. */
static const SceSelfAuthInfo s_fallbackSelfAuthInfo = {
	.programAuthorityId = UINT64_C(0x2808000000000001),
	.capability = { { 0x00f000c000000080ULL, 0xffffffff00000000ULL } },
	.attribute = { {
		0x00c3000003800980ULL,
		0x0000008009800000ULL,
		0x0000000000000000ULL,
		0xffffffff00000000ULL,
	} },
};
#endif

#if !SYSMEM_NSKBL
int SceSysrootForKernel_733C243E(const SysrootProcessmgrOps *ops)
{
	if (!ops || ops->size != sizeof(*ops))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	s_sysrootState->processmgrOps = ops;
	return 0;
}

int SceSysrootForKernel_4F0A4066(SceUID processId, SceSelfAuthInfo *info)
{
	const SysrootProcessmgrOps *ops = s_sysrootState->processmgrOps;

	if (ops)
		return ops->getSelfAuthInfo(processId, info);
	memcpy(info, &s_fallbackSelfAuthInfo, sizeof(*info));
	return 0;
}

int sceKernelSysrootGetUIDEntryHeap(SceUID processId, void **entryHeap)
{
	struct SysrootState *state = s_sysrootState;
	const SysrootProcessmgrOps *ops = state->processmgrOps;

	if (ops)
		return ops->getUIDEntryHeap(processId, entryHeap);
	*entryHeap = state->fallbackPUIDEntryHeap;
	return 0;
}
#endif

SceUID SceSysrootForKernel_7334F1E8(SceUID processId)
{
	const SysrootProcessmgrOps *ops = s_sysrootState->processmgrOps;

	return ops ? ops->getAddressSpace(processId) : SCE_KERNEL_ADDRESS_SPACE_ID;
}

#if !SYSMEM_NSKBL
int SceSysrootForKernel_EC3124A3(SceUID processId, char *name, SceSize size)
{
	const SysrootProcessmgrOps *ops = s_sysrootState->processmgrOps;

	return ops ? ops->getName(processId, name, size) : SCE_KERNEL_ERROR_ERROR;
}

/* Names unknown; these dispatch the process-manager resource counters. */
int SysrootIncProcessResource(SceUInt32 type)
{
	const SysrootProcessmgrOps *ops = s_sysrootState->processmgrOps;

	return ops ? ops->incResource(type) : 0;
}

int SysrootDecProcessResource(SceUInt32 type)
{
	const SysrootProcessmgrOps *ops = s_sysrootState->processmgrOps;

	return ops ? ops->decResource(type) : 0;
}
#endif

int SysrootPIDtoAddressSpaceCB(SceUID processId, void **addressSpaceCB)
{
	struct SysrootState *state = s_sysrootState;
	const SysrootProcessmgrOps *ops = state->processmgrOps;

	if (ops)
		return ops->pidToAddressSpaceCB(processId, addressSpaceCB);
	*addressSpaceCB = state->fallbackAddressSpaceCB;
	return 0;
}

/* Name unknown. The high word brackets each low-word read. */
static uint64_t ReadSysrootTimeStable(void)
{
	volatile SceLongTimerRegisters *time = s_sysrootState->sharedTime;
	uint32_t low, high;

	do {
		high = time->countHi;
		low = time->countLo;
	} while (high != time->countHi);
	return (uint64_t)high << 32 | low;
}

#if !SYSMEM_NSKBL
int SceSysrootForKernel_1D8DB3A5(uint64_t *time)
{
	if (!time)
		return (int)SCE_KERNEL_ERROR_ILLEGAL_ADDR;
	*time = ReadSysrootTimeStable();
	return 0;
}
#endif

uint64_t SceSysrootForKernel_E20F6FC8(void)
{
	return ReadSysrootTimeStable();
}

#ifdef SYSMEM_SKBL
__attribute__((noinline))
#endif
uint32_t SceSysrootForKernel_41636522(void)
{
	return s_sysrootState->sharedTime->countLo;
}

_Static_assert(offsetof(struct SysrootState, sysrootUid) == 0x308,
	       "Sysroot UID offset");
_Static_assert(offsetof(struct SysrootState, debugNotifiers) == 0x3fc,
	       "Sysroot debug notifiers offset");
_Static_assert(offsetof(struct SysrootState, sendTargetStatus) == 0x408,
	       "Sysroot target status callback offset");

#if !SYSMEM_NSKBL
/* the debugger's event notifiers: read by the modules that raise the events */
uint32_t SceSysrootForDriver_483EF108(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	return notifiers ? notifiers->vipRpc : 0;
}

uint32_t SceSysrootForDriver_49843C16(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	return notifiers ? notifiers->veneziaRpc : 0;
}

uint32_t SceSysrootForDriver_3AE319DA(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	return notifiers ? notifiers->syscon : 0;
}

SceUInt32 SceSysrootForDriver_525B24C5(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	return notifiers ? notifiers->appMgr : 0;
}

uint32_t SceSysrootForDriver_10788257(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	return notifiers ? notifiers->power[0] : 0;
}

uint32_t SceSysrootForDriver_0A52A59C(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	return notifiers ? notifiers->power[1] : 0;
}

void SceSysrootForDriver_A6A0A038(uint32_t notifier)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->vipRpc = notifier;
}

void SceSysrootForDriver_47F19DD3(uint32_t notifier)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->veneziaRpc = notifier;
}

void SceSysrootForDriver_709799BB(uint32_t notifier)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->syscon = notifier;
}

void SceSysrootForDriver_1434D90E(uint32_t notifier)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->appMgr = notifier;
}

void SceSysrootForDriver_9CDE3623(uint32_t notifier)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->power[0] = notifier;
}

void SceSysrootForDriver_B0E3E791(uint32_t notifier)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->power[1] = notifier;
}

void SceSysrootForDriver_0ECD711E(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->vipRpc = 0;
}

void SceSysrootForDriver_5B106EB3(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->veneziaRpc = 0;
}

void SceSysrootForDriver_2C9E7797(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->syscon = 0;
}

void SceSysrootForDriver_D2423D6B(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->appMgr = 0;
}

void SceSysrootForDriver_EB19AAF6(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->power[0] = 0;
}

void SceSysrootForDriver_5458BF6D(void)
{
	struct SysrootDebugNotifiers *notifiers = s_sysrootState->debugNotifiers;

	if (notifiers)
		notifiers->power[1] = 0;
}

int SceSysrootForDriver_FF2DD7AB(struct SysrootDebugNotifiers *notifiers)
{
	if (!notifiers || notifiers->size != sizeof(*notifiers))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	s_sysrootState->debugNotifiers = notifiers;
	return 0;
}

int SceSysrootForKernel_14D81797(struct SysrootProfiler *profiler)
{
	s_sysrootState->profiler = profiler;
	return 0;
}

int SceSysrootForKernel_CD8B5D37(uint32_t a0, uint32_t a1, uint32_t a2)
{
	struct SysrootProfiler *profiler = s_sysrootState->profiler;

	if (!profiler || !profiler->reset)
		return SCE_KERNEL_ERROR_ERROR;
	return profiler->reset(a0, a1, a2);
}

int SceSysrootForKernel_CA8D1A2B(uint32_t a0, uint32_t a1, uint32_t a2)
{
	struct SysrootProfiler *profiler = s_sysrootState->profiler;

	if (!profiler || !profiler->start)
		return SCE_KERNEL_ERROR_ERROR;
	return profiler->start(a0, a1, a2);
}

int SceSysrootForKernel_FF44A7BA(uint32_t a0, uint32_t a1, uint32_t a2)
{
	struct SysrootProfiler *profiler = s_sysrootState->profiler;

	if (!profiler || !profiler->stop)
		return SCE_KERNEL_ERROR_ERROR;
	return profiler->stop(a0, a1, a2);
}

void SceSysrootForDriver_E541959B(SysrootSetBootParameter callback)
{
	s_sysrootState->setBootParameter = callback;
}

void SceSysrootForDriver_9421B223(void)
{
	s_sysrootState->setBootParameter = NULL;
}

int SceSysrootForDriver_7AAC4EE7(const char *key, SceUInt32 value)
{
	SysrootSetBootParameter callback = s_sysrootState->setBootParameter;

	return callback ? callback(key, value) : 0;
}

void SceSysrootForDriver_D56A2F3E(SysrootSendTargetStatus callback)
{
	s_sysrootState->sendTargetStatus = callback;
}

void SceSysrootForDriver_2816A813(void)
{
	s_sysrootState->sendTargetStatus = NULL;
}

int SceSysrootForDriver_39F9C968(SceUInt32 status, SceUInt32 value)
{
	SysrootSendTargetStatus callback = s_sysrootState->sendTargetStatus;

	return callback ? callback(status, value) : 0;
}

#endif

struct SysrootState *sceKernelSysrootGetSysroot(void)
{
	return s_sysrootState;
}

void sceKernelSysrootSetSysroot(SceUID uid)
{
	s_sysrootState->sysrootUid = uid;
}

SceKblParam *sceKernelSysrootGetKblParam(void)
{
	return s_sysrootState->kblParam;
}

#if SYSMEM_NSKBL
/* name unknown: the object of every boot GUID that has none of its own (uid.c's UIDStart) */
void *SysrootGetUIDPlaceholderObject(void)
{
	return s_sysrootState->uidPlaceholderObject;
}

void SysrootSetUIDPlaceholderObject(void *object)
{
	s_sysrootState->uidPlaceholderObject = object;
}
#endif

/* the fields other modules read by offset */
_Static_assert(offsetof(struct SysrootState, status) == 0x28,
	       "Sysroot status offset");
_Static_assert(offsetof(struct SysrootState, bootArgs) == 0x70,
	       "Sysroot bootArgs offset");
_Static_assert(offsetof(struct SysrootState, factorySystemSwVersion) == 0x74,
	       "Sysroot factorySystemSwVersion offset");
_Static_assert(offsetof(struct SysrootState, pervasiveDword) == 0x78,
	       "Sysroot pervasiveDword offset");
_Static_assert(offsetof(struct SysrootState, kermitRevision) == 0x7c,
	       "Sysroot kermitRevision offset");
_Static_assert(offsetof(struct SysrootState, modelInfo) == 0x80,
	       "Sysroot modelInfo offset");
_Static_assert(offsetof(struct SysrootState, fallbackPUIDEntryHeap) == 0x2e0,
	       "Sysroot fallbackPUIDEntryHeap offset");
_Static_assert(offsetof(struct SysrootState, intrMMUContext) == 0x314,
	       "Sysroot intrMMUContext offset");
_Static_assert(offsetof(struct SysrootState, vbaseResetVector) == 0x318,
	       "Sysroot vbaseResetVector offset");
_Static_assert(offsetof(struct SysrootState, sharedMemory) == 0x320,
	       "Sysroot sharedMemory offset");
_Static_assert(offsetof(struct SysrootState, appMgrSpawnProcess) == 0x328,
	       "Sysroot appMgrSpawnProcess offset");
_Static_assert(offsetof(struct SysrootState, getShellPid) == 0x32c,
	       "Sysroot getShellPid offset");
_Static_assert(offsetof(struct SysrootState, registeredPid) == 0x35c,
	       "Sysroot registeredPid offset");
_Static_assert(offsetof(struct SysrootState, licMgrGetLicenseStatus) == 0x368,
	       "Sysroot licMgrGetLicenseStatus offset");
_Static_assert(offsetof(struct SysrootState, utMgrHasPsmTestFlag) == 0x36c,
	       "Sysroot utMgrHasPsmTestFlag offset");
_Static_assert(offsetof(struct SysrootState, utMgrHasSystemDataFilePlayReadyFlag) == 0x370,
	       "Sysroot utMgrHasSystemDataFilePlayReadyFlag offset");
_Static_assert(offsetof(struct SysrootState, busErrorHandler) == 0x374,
	       "Sysroot busErrorHandler offset");
_Static_assert(offsetof(struct SysrootState, busErrorGetInfo) == 0x378,
	       "Sysroot busErrorGetInfo offset");
_Static_assert(offsetof(struct SysrootState, coredumpTrigger) == 0x37c,
	       "Sysroot coredumpTrigger offset");
_Static_assert(offsetof(struct SysrootState, coredumpCancel) == 0x380,
	       "Sysroot coredumpCancel offset");
_Static_assert(offsetof(struct SysrootState, coredumpAddThread) == 0x384,
	       "Sysroot coredumpAddThread offset");
_Static_assert(offsetof(struct SysrootState, ttyGetLogRaw) == 0x388,
	       "Sysroot ttyGetLogRaw offset");
_Static_assert(offsetof(struct SysrootState, utMgrHasAuthId) == 0x38c,
	       "Sysroot utMgrHasAuthId offset");
_Static_assert(offsetof(struct SysrootState, utMgrGetTrilithiumBuffer) == 0x390,
	       "Sysroot utMgrGetTrilithiumBuffer offset");
_Static_assert(offsetof(struct SysrootState, utMgrHasNpTestFlag) == 0x394,
	       "Sysroot utMgrHasNpTestFlag offset");
_Static_assert(offsetof(struct SysrootState, getSystemSwVersion) == 0x398,
	       "Sysroot getSystemSwVersion offset");
_Static_assert(offsetof(struct SysrootState, ledSetMode) == 0x39c,
	       "Sysroot ledSetMode offset");
_Static_assert(offsetof(struct SysrootState, getNidName) == 0x3a4,
	       "Sysroot getNidName offset");
_Static_assert(offsetof(struct SysrootState, sysStateEvent) == 0x3a8,
	       "Sysroot sysStateEvent offset");
_Static_assert(offsetof(struct SysrootState, sendSystemError) == 0x3ac,
	       "Sysroot sendSystemError offset");
_Static_assert(offsetof(struct SysrootState, setSwInfoInt) == 0x3b4,
	       "Sysroot setSwInfoInt offset");
_Static_assert(offsetof(struct SysrootState, setSwInfoStr) == 0x3b8,
	       "Sysroot setSwInfoStr offset");
_Static_assert(offsetof(struct SysrootState, setSwInfoBin) == 0x3bc,
	       "Sysroot setSwInfoBin offset");
_Static_assert(offsetof(struct SysrootState, syncLocalTime) == 0x3c0,
	       "Sysroot syncLocalTime offset");
_Static_assert(offsetof(struct SysrootState, processEventOps) == 0x3c4,
	       "Sysroot processEventOps offset");
_Static_assert(offsetof(struct SysrootState, dbgpOps) == 0x3c8,
	       "Sysroot dbgpOps offset");
_Static_assert(offsetof(struct SysrootState, dbgpNetAttach) == 0x3cc,
	       "Sysroot dbgpNetAttach offset");
_Static_assert(offsetof(struct SysrootState, dbgpNetDetach) == 0x3d0,
	       "Sysroot dbgpNetDetach offset");
_Static_assert(offsetof(struct SysrootState, tmcpCommand) == 0x3d4,
	       "Sysroot tmcpCommand offset");
_Static_assert(offsetof(struct SysrootState, debugHook) == 0x3d8,
	       "Sysroot debugHook offset");
_Static_assert(offsetof(struct SysrootState, sdbgpNetAttach) == 0x3dc,
	       "Sysroot sdbgpNetAttach offset");
_Static_assert(offsetof(struct SysrootState, sdbgpNetDetach) == 0x3e0,
	       "Sysroot sdbgpNetDetach offset");
_Static_assert(offsetof(struct SysrootState, appMgrGetAppInfoByPid) == 0x3e4,
	       "Sysroot appMgrGetAppInfoByPid offset");
_Static_assert(offsetof(struct SysrootState, appMgrGetAppInfoByAppId) == 0x3e8,
	       "Sysroot appMgrGetAppInfoByAppId offset");
_Static_assert(offsetof(struct SysrootState, appMgrGetAppList) == 0x3ec,
	       "Sysroot appMgrGetAppList offset");
_Static_assert(offsetof(struct SysrootState, pfsMgrGetMountInfo) == 0x3f0,
	       "Sysroot pfsMgrGetMountInfo offset");
_Static_assert(offsetof(struct SysrootState, btOps) == 0x3f4,
	       "Sysroot btOps offset");
_Static_assert(offsetof(struct SysrootState, hidOps) == 0x3f8,
	       "Sysroot hidOps offset");

void sceKernelSysrootSetVbaseResetVector(void *vector)
{
	s_sysrootState->vbaseResetVector = vector;
}

void *SceSysrootForKernel_118657C6(void)
{
	return s_sysrootState->intrMMUContext;
}

#if defined(SYSMEM_TZS) || defined(SYSMEM_SKBL)
unsigned int *sceKernelSysrootGetVbaseMonitorVector(void)
{
	return s_sysrootState->vbaseMonitorVector;
}
#endif

#if defined(SYSMEM_SKBL)
void sceKernelSysrootSetVbaseMonitorVector(uint32_t vector)
{
	s_sysrootState->vbaseMonitorVector = (unsigned int *)vector;
}
#endif

#if !SYSMEM_NSKBL
void SceSysrootForKernel_21F5790B(void (*callback)(void))
{
	s_sysrootState->debugHook = callback;
}

void SceSysrootForDriver_27D30DB2(SysrootNetHook callback)
{
	s_sysrootState->sdbgpNetAttach = callback;
}

void SceSysrootForDriver_2D6B2A79(SysrootSendSystemError callback)
{
	s_sysrootState->sendSystemError = callback;
}

uint32_t SceSysrootForKernel_340575CB(void)
{
	return s_sysrootState->registeredPid;
}

uint32_t sceKernelSysrootGetKermitRevision(void)
{
	return s_sysrootState->kermitRevision;
}

void SceSysrootForDriver_42FC9FFF(void)
{
	s_sysrootState->dbgpNetAttach = 0;
}

#endif

void SceSysrootForKernel_59B76D23(void *value)
{
	s_sysrootState->fallbackPUIDEntryHeap = value;
}

#if SYSMEM_NSKBL
/* the boot loaders': the kernel address space, until a process manager answers */
void SysrootSetFallbackAddressSpaceCB(void *addressSpace)
{
	s_sysrootState->fallbackAddressSpaceCB = addressSpace;
}
#endif

uint32_t sceKernelSysrootGetStatus(void)
{
	return s_sysrootState->status;
}

void SceSysrootForKernel_611F17A4(void *context)
{
	s_sysrootState->intrMMUContext = context;
}

#if !SYSMEM_NSKBL
void SceSysrootForKernel_642123EB(void)
{
	s_sysrootState->bootArgs = 0;
}

void SceSysrootForKernel_71DB83A2(int (*callback)(void))
{
	s_sysrootState->licMgrGetLicenseStatus = callback;
}

void SceSysrootForKernel_7B7ED1E9(void)
{
	s_sysrootState->dbgpOps = NULL;
}

void SceSysrootForDriver_82FC6405(SysrootBusErrorGetInfo callback)
{
	s_sysrootState->busErrorGetInfo = callback;
}

void SceSysrootForDriver_8747D415(SysrootBusErrorHandler callback)
{
	s_sysrootState->busErrorHandler = callback;
}

void SceSysrootForDriver_9A8871F1(SysrootAppMgrSpawnProcess callback)
{
	s_sysrootState->appMgrSpawnProcess = callback;
}

void SceSysrootForDriver_A799F22A(SysrootNetHook callback)
{
	s_sysrootState->dbgpNetDetach = callback;
}

void SceSysrootForKernel_B39CD708(int (*callback)(uint32_t nid, const char **name))
{
	s_sysrootState->getNidName = callback;
}

void SceSysrootForDriver_C5EAF5F7(SysrootSysStateEvent callback)
{
	s_sysrootState->sysStateEvent = callback;
}

void SceSysrootForDriver_C728BC61(void)
{
	s_sysrootState->sdbgpNetAttach = 0;
}
#endif

void *sceKernelSysrootGetSharedMemory(void)
{
	return s_sysrootState->sharedMemory;
}

#if !SYSMEM_NSKBL
void SceSysrootForKernel_CC119171(SysrootPfsMgrGetMountInfo callback)
{
	s_sysrootState->pfsMgrGetMountInfo = callback;
}
#endif

void *sceKernelSysrootGetVbaseResetVector(void)
{
	return s_sysrootState->vbaseResetVector;
}

#if !SYSMEM_NSKBL
void SceSysrootForDriver_D02281A8(void)
{
	s_sysrootState->sdbgpNetDetach = 0;
}

uint32_t SceSysrootForKernel_D3872270(void)
{
	return s_sysrootState->factorySystemSwVersion;
}

void SceSysrootForDriver_D4457D4F(SysrootNetHook callback)
{
	s_sysrootState->sdbgpNetDetach = callback;
}

void SceSysrootForDriver_D7207203(void)
{
	s_sysrootState->dbgpNetDetach = 0;
}

void SceSysrootForDriver_ECADF8C3(SysrootNetHook callback)
{
	s_sysrootState->dbgpNetAttach = callback;
}
#endif

#if !defined(SYSMEM_SKBL)
void sceKernelSysrootSetSharedMemory(void *base)
{
	s_sysrootState->sharedMemory = base;
}
#endif

#if !SYSMEM_NSKBL
uint32_t SceSysrootForKernel_FFD6E24D(void)
{
	return s_sysrootState->pervasiveDword;
}

void SceSysrootForDriver_05CD0DD9(SysrootSetSwInfoBin callback)
{
	s_sysrootState->setSwInfoBin = callback;
}

void SceSysrootForDriver_1834D482(SysrootTmcpCommand callback)
{
	s_sysrootState->tmcpCommand = callback;
}

void SceSysrootForDriver_1FFD2AFA(SysrootSetSwInfoInt callback)
{
	s_sysrootState->setSwInfoInt = callback;
}

void SceSysrootForDriver_246AAAB3(SysrootLedSetMode callback)
{
	s_sysrootState->ledSetMode = callback;
}

void SceSysrootForDriver_2BE874EF(int (*callback)(int appId, void *out))
{
	s_sysrootState->appMgrGetAppInfoByPid = callback;
}

void SceSysrootForDriver_3276086B(int (*callback)(void))
{
	s_sysrootState->getSystemSwVersion = callback;
}

void SceSysrootForDriver_35875119(int (*callback)(void *buffer))
{
	s_sysrootState->utMgrGetTrilithiumBuffer = callback;
}

void SceSysrootForDriver_3B19B06B(int (*callback)(int appId, void *out))
{
	s_sysrootState->appMgrGetAppInfoByAppId = callback;
}

void SceSysrootForDriver_400B9793(int (*callback)(int arg))
{
	s_sysrootState->coredumpCancel = callback;
}
#endif

#if !defined(SYSMEM_SKBL)
uint32_t SceSysrootForDriver_4D98B15B(void)
{
	return s_sysrootState->modelInfo;
}
#endif

#if SYSMEM_NSKBL && !defined(SYSMEM_SKBL)
/* name unknown: the boot loader's cache of the secure modules (cacheSecurityModules) */
void SysrootSetSelfImages(const struct SysrootSelfImage *images)
{
	s_sysrootState->selfImages = images;
}
#endif

#if !SYSMEM_NSKBL
void SceSysrootForDriver_5A7FFDC1(void)
{
	s_sysrootState->processEventOps = NULL;
}

void SceSysrootForDriver_70AD47A9(int (*callback)(void *out))
{
	s_sysrootState->appMgrGetAppList = callback;
}

void SceSysrootForDriver_7C0BE393(SysrootSetSwInfoStr callback)
{
	s_sysrootState->setSwInfoStr = callback;
}

void SceSysrootForDriver_9DCD0894(SysrootCoredumpAddThread callback)
{
	s_sysrootState->coredumpAddThread = callback;
}

void SceSysrootForDriver_A12C9950(SysrootUtMgrHasAuthId callback)
{
	s_sysrootState->utMgrHasAuthId = callback;
}

void SceSysrootForDriver_A7A01DF0(void)
{
	s_sysrootState->tmcpCommand = 0;
}

void SceSysrootForDriver_A85FF3B2(void)
{
	s_sysrootState->hidOps = NULL;
}

void SceSysrootForDriver_AA770EF7(SysrootTtyGetLogRaw callback)
{
	s_sysrootState->ttyGetLogRaw = callback;
}

void SceSysrootForDriver_DD473B05(SysrootCoredumpTrigger callback)
{
	s_sysrootState->coredumpTrigger = callback;
}

void SceSysrootForDriver_E06C14FD(void)
{
	s_sysrootState->btOps = NULL;
}

int SceSysrootForDriver_5A4A7F7E(const SysrootBtOps *ops)
{
	if (!ops || ops->size != sizeof(*ops))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	s_sysrootState->btOps = ops;
	return 0;
}

int SceSysrootForDriver_951C7943(uint64_t deviceAddress, void *buffer,
			       int maxCount)
{
	const SysrootBtOps *ops = s_sysrootState->btOps;

	if (!ops)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return ops->getRegisteredInfo(deviceAddress, buffer, maxCount);
}

int SceSysrootForDriver_D1E54BF4(uint64_t deviceAddress)
{
	const SysrootBtOps *ops = s_sysrootState->btOps;

	if (!ops)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return ops->getConnectingInfo(deviceAddress);
}

void SceSysrootForDriver_E25D2FD5(SysrootUtMgrHasFlag callback)
{
	s_sysrootState->utMgrHasPsmTestFlag = callback;
}

void SceSysrootForDriver_E2E88E3E(SysrootUtMgrHasFlag callback)
{
	s_sysrootState->utMgrHasSystemDataFilePlayReadyFlag = callback;
}

void SceSysrootForDriver_E9B4221F(int (*callback)(void))
{
	s_sysrootState->getShellPid = callback;
}
#endif

#if !defined(SYSMEM_SKBL)
int SceSysrootForKernel_0B79E220(uint32_t nid, const char **name)
{
	int (*callback)(uint32_t, const char **) = s_sysrootState->getNidName;

	if (!callback)
		return SCE_ERROR_ERRNO_ENOSYS;
	return callback(nid, name);
}

int sceKernelSysrootIofilemgrStart(void)
{
	return s_sysrootState->iofilemgrStart();
}
#endif

#if !SYSMEM_NSKBL
int sceKernelSysrootGetShellPid(void)
{
	int (*callback)(void) = s_sysrootState->getShellPid;

	return callback ? callback() : -1;
}

int SceSysrootForDriver_67AAB627(void)
{
	int (*callback)(void) = s_sysrootState->getSystemSwVersion;

	return callback ? callback() : -1;
}

void SceSysrootForDriver_ED688AEE(int (*callback)(void))
{
	s_sysrootState->syncLocalTime = callback;
}

void SceSysrootForDriver_EE5D6CE9(SysrootUtMgrHasFlag callback)
{
	s_sysrootState->utMgrHasNpTestFlag = callback;
}
#endif

_Static_assert(offsetof(SceKblParam, boot_flags) == 0x30,
	       "KBL boot_flags offset");
_Static_assert(offsetof(SceKblParam, boot_type_indicator_1) == 0x6c,
	       "KBL boot_type_indicator_1 offset");
_Static_assert(offsetof(SceKblParam, poweroff_factor) == 0xc0,
	       "KBL poweroff_factor offset");
_Static_assert(offsetof(SceKblParam, wakeup_factor) == 0xc4,
	       "KBL wakeup_factor offset");
_Static_assert(offsetof(SceKblParam, hardware_info) == 0xd4,
	       "KBL hardware_info offset");

#if !SYSMEM_NSKBL
uint32_t sceKernelSysrootGetErnieWakeupFactor(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return kbl->wakeup_factor;
}

int SceSysrootForKernel_4373AC96(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return (kbl->wakeup_factor & 0x7f) == 0x17;
}

uint32_t SceSysrootForKernel_50FE3B4D(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return (kbl->boot_flags[5] & 1) ^ 1;
}
#endif

#if !defined(SYSMEM_SKBL)
int SceSysrootForKernel_55392965(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return (kbl->boot_type_indicator_1 >> 2) & 1;
}
#endif

#if !SYSMEM_NSKBL
/* boot_type_indicator_1 as Sony's code reads its upper half (a halfword load) */
typedef union SysrootBootTypeIndicator {
	uint32_t word;
	struct {
		uint16_t low;
		uint16_t high;
	} half;
} SysrootBootTypeIndicator;

uint32_t SceSysrootForDriver_7918D44E(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return ((const SysrootBootTypeIndicator *)&kbl->boot_type_indicator_1)->half.high & 1;
}

uint32_t SceSysrootForKernel_7B7F8171(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return (kbl->boot_type_indicator_1 >> 19) & 1;
}
#endif

#if !defined(SYSMEM_SKBL)
int SceSysrootForKernel_89D19090(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return kbl->boot_type_indicator_1 & 1;
}
#endif

#if !SYSMEM_NSKBL
/* name unknown */
uint32_t SysrootGetBootTypeIndicator2(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return kbl->boot_type_indicator_2;
}

uint32_t SceSysrootForKernel_AB3CC7D0(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return kbl->poweroff_factor;
}

uint32_t SceSysrootForDriver_AE7A8F1D(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return kbl->boot_flags[1] != 0xff;
}

int SceSysrootForKernel_B0E1FC67(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return kbl->boot_flags[0] != 0xff;
}

uint32_t SceSysrootForDriver_E4EA1960(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return (kbl->wakeup_factor & 0x7f) == 1;
}

uint32_t SceSysrootForDriver_930B1342(void)
{
	const SceKblParam *kbl = s_sysrootState->kblParam;

	return kbl->hardware_info;
}

int SceSysrootForKernel_B171CC2D(const SysrootModulemgrOps *ops)
{
	if (!ops || ops->size != sizeof(*ops))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	s_sysrootState->modulemgrOps = ops;
	return 0;
}

void SceSysrootForKernel_0A12227B(SceUID pid, SceUInt32 addr)
{
	const SysrootModulemgrOps *ops = s_sysrootState->modulemgrOps;

	if (ops)
		ops->showCallerInfo(pid, addr);
}
#endif

#if !defined(SYSMEM_SKBL)
int SceSysrootForKernel_FF9F80FF(SceUID pid, SceUInt32 addr,
				struct ModulemgrStubInfo *info)
{
	const SysrootModulemgrOps *ops = s_sysrootState->modulemgrOps;

	return ops ? ops->getStubInfo(pid, addr, info) : (int)SCE_ERROR_ERRNO_ENOSYS;
}

int SceSysrootForKernel_1D84C4D4(SceUID pid, SceUInt32 addr,
			      SceUInt32 *fingerprint, void **textBase, char *name)
{
	const SysrootModulemgrOps *ops = s_sysrootState->modulemgrOps;

	return ops ? ops->getModuleInfoMinByAddr(pid, addr, fingerprint, textBase, name) :
		(int)SCE_ERROR_ERRNO_ENOSYS;
}
#endif

#if !SYSMEM_NSKBL
int sceKernelSysrootBacktrace(SceUID thid,
			      struct SceKernelBacktraceFrameForKernel *frames,
			      SceSize size, SceSize *count, SceUInt32 flags)
{
	const SysrootModulemgrOps *ops = s_sysrootState->modulemgrOps;

	return ops ? ops->backtrace(thid, frames, size, count, flags) : 0;
}

int sceKernelSysrootPrintBacktrace(SceUID pid,
			      const struct SceKernelBacktraceFrameForKernel *frames,
			      SceSize count, SceUInt32 start)
{
	const SysrootModulemgrOps *ops = s_sysrootState->modulemgrOps;

	return ops ? ops->printBacktrace(pid, frames, count, start) : 0;
}

void SceSysrootForDriver_C94C76FA(const struct PamgrTimebaseProvider *provider)
{
	struct SysrootState *state;

	if (provider && provider->size == sizeof(*provider)) {
		unsigned int (*getFrequency)(void) = provider->getFrequency;
		uint64_t (*getValue)(void) = provider->getValue;
		volatile uint32_t *(*getRegister)(unsigned int, unsigned int) =
			provider->getRegister;

		state = s_sysrootState;
		state->getTimebaseFrequency = getFrequency;
		state->getTimebaseValue = getValue;
		state->getTimebaseRegister = getRegister;
	} else {
		state = s_sysrootState;
		state->getTimebaseFrequency = NULL;
		state->getTimebaseValue = NULL;
		state->getTimebaseRegister = NULL;
	}
}

unsigned int SceSysrootForDriver_BFD8F2A2(void)
{
	unsigned int (*getFrequency)(void) = s_sysrootState->getTimebaseFrequency;

	return getFrequency ? getFrequency() : 0;
}

uint64_t SceSysrootForDriver_273EAE53(void)
{
	uint64_t (*getValue)(void) = s_sysrootState->getTimebaseValue;

	return getValue ? getValue() : 0;
}

volatile uint32_t *SceSysrootForDriver_6655F48C(unsigned int bank, unsigned int index)
{
	volatile uint32_t *(*getRegister)(unsigned int, unsigned int) =
		s_sysrootState->getTimebaseRegister;

	return getRegister ? getRegister(bank, index) : NULL;
}
#endif

#if !SYSMEM_NSKBL
void sceKernelSysrootEnableAutoClockDown(void)
{
	uint32_t previous = sceKernelAtomicGetAndAdd32(
		(volatile SceInt32 *)&SceSysrootForDriver_4B8C305A.disableCountAndFlags,
		(uint32_t)-0x10);

	SCE_DBG_ASSERT_CHECK((int32_t)previous > 0x10, 1002);
}

void sceKernelSysrootDisableAutoClockDown(void)
{
	uint32_t previous = sceKernelAtomicGetAndAdd32(
		(volatile SceInt32 *)&SceSysrootForDriver_4B8C305A.disableCountAndFlags, 0x10);

	SCE_DBG_ASSERT_CHECK(previous < 0xf0000000U, 1011);
}

int SceSysrootForKernel_D29BCA77(const SysrootProcessmgrRuntimeOps *ops)
{
	if (!ops || ops->size != sizeof(*ops))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	s_sysrootState->processmgrRuntimeOps = ops;
	return 0;
}

void *SceSysrootForKernel_5F2CE289(struct SceProcessObject *process)
{
	return s_sysrootState->processmgrRuntimeOps->getLibkernelAddr0(process);
}

void *SceSysrootForKernel_AD74BEB3(struct SceProcessObject *process)
{
	return s_sysrootState->processmgrRuntimeOps->getLibkernelAddr2(process);
}

int SceSysrootForKernel_1247A825(SceUID pid, SceUInt32 state)
{
	return s_sysrootState->processmgrRuntimeOps->debugSuspend(pid, state);
}

void *SceSysrootForKernel_2F75C1DC(SceSize size, void *opt)
{
	const SysrootProcessmgrRuntimeOps *ops = s_sysrootState->processmgrRuntimeOps;

	return ops ? ops->allocCurrentHeap(size, opt, __builtin_return_address(0)) : NULL;
}

int SceSysrootForKernel_AE2132FD(void *ptr)
{
	const SysrootProcessmgrRuntimeOps *ops = s_sysrootState->processmgrRuntimeOps;

	return ops ? ops->freeCurrentHeap(ptr) : 0;
}

int SceSysrootForDriver_9AF075D4(SceUID pid)
{
	const SysrootProcessmgrRuntimeOps *ops = s_sysrootState->processmgrRuntimeOps;

	return ops ? ops->inhibitProcEvent(pid) : 0;
}

int SceSysrootForDriver_1B3FA457(SceUID pid)
{
	const SysrootProcessmgrRuntimeOps *ops = s_sysrootState->processmgrRuntimeOps;

	return ops ? ops->permitProcEvent(pid) : 0;
}

int SceSysrootForDriver_CAE820B2(SceUID pid, SceUInt32 *sdkVersion)
{
	const SysrootProcessmgrRuntimeOps *ops = s_sysrootState->processmgrRuntimeOps;

	if (ops)
		return ops->getSdkVersion(pid, sdkVersion);
	*sdkVersion = 0;
	return SCE_KERNEL_ERROR_ERROR;
}
#endif

#if !defined(SYSMEM_SKBL)
int sceKernelSysrootProcessmgrStart2(void)
{
	int result = s_sysrootState->processmgrRuntimeOps->moduleStart2();

	if (result < 0)
		SceDebugForDriver_391B5B74(SCE_DBGINFO_FUNC(579, "sceKernelSysrootProcessmgrStart2"),
				__builtin_return_address(0));
	return result;
}
#endif

#if !SYSMEM_NSKBL
void *sceKernelSysrootGetProcessCBExitDeleteThread(struct SceProcessObject *process)
{
	SCE_DBG_ASSERT_LEVEL(0, s_sysrootState->processmgrRuntimeOps != NULL, 643);
	return s_sysrootState->processmgrRuntimeOps->getLibkernelAddr1(process);
}
#endif

/* Original private dispatcher names are unknown. */
void *SysrootGetProcessObjectHeap(SceUID pid, int kind)
{
	const SysrootProcessmgrRuntimeOps *ops = s_sysrootState->processmgrRuntimeOps;

	return ops ? ops->getObjectHeap(pid, kind) : NULL;
}

#if !SYSMEM_NSKBL
int SysrootCreateProcessLocalStorage(const char *name, SceSize size)
{
	const SysrootProcessmgrRuntimeOps *ops = s_sysrootState->processmgrRuntimeOps;

	return ops ? ops->createLocalStorage(name, size) : (int)SCE_KERNEL_ERROR_ERROR;
}

void *SysrootGetProcessLocalStorageAddr(SceUInt32 key)
{
	const SysrootProcessmgrRuntimeOps *ops = s_sysrootState->processmgrRuntimeOps;

	return ops ? ops->getLocalStorageAddr(key) : NULL;
}

int SysrootGetProcessLocalStorageAddrForPid(SceUID pid, SceUInt32 key,
					 void **addr, int create)
{
	const SysrootProcessmgrRuntimeOps *ops = s_sysrootState->processmgrRuntimeOps;

	return ops ? ops->getLocalStorageAddrForPid(pid, key, addr, create) :
		(int)SCE_KERNEL_ERROR_ERROR;
}
#endif

#if !SYSMEM_NSKBL
void *sceKernelSysrootAllocRemoteProcessHeap(SceUID pid, SceSize size, void *opt)
{
	const SysrootProcessmgrRuntimeOps *ops;

	if (pid == SCE_KERNEL_DUMMY_PROCESS_GAME_ID || pid == SCE_KERNEL_PROCESS_ID ||
	    pid == SCE_KERNEL_DUMMY_PROCESS_SYSTEM_ID)
		return SceSysmemForDriver_B415B5A8(SCE_KERNEL_HEAP_ID, size, opt,
						      __builtin_return_address(0));
	ops = s_sysrootState->processmgrRuntimeOps;
	return ops ? ops->allocRemoteHeap(pid, size, opt, __builtin_return_address(0)) : NULL;
}

int SceSysrootForKernel_7968F091(SceUID pid, void *ptr)
{
	const SysrootProcessmgrRuntimeOps *ops;

	if (pid == SCE_KERNEL_DUMMY_PROCESS_GAME_ID || pid == SCE_KERNEL_PROCESS_ID ||
	    pid == SCE_KERNEL_DUMMY_PROCESS_SYSTEM_ID)
		return SceSysmemForKernel_4233C16D(ptr);
	ops = s_sysrootState->processmgrRuntimeOps;
	return ops ? ops->freeRemoteHeap(pid, ptr) : 0;
}

int SceSysrootForDriver_579CC758(const SysrootDfmgrOps *ops)
{
	if (!ops || ops->size != sizeof(*ops))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	s_sysrootState->dfmgrOps = ops;
	return 0;
}

int SceSysrootForDriver_9A486846(SceInt32 kind, SceUInt32 total,
			      const char *msg, int len)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->updateProgressStarted(kind, total, msg, len) : 0;
}

int SceSysrootForDriver_9EC02A41(SceInt32 kind, SceUInt32 percent)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->updateProgressOngoing(kind, percent) : 0;
}

int SceSysrootForDriver_217B2871(SceUInt32 result, const char *msg, int len)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->updateFinished(result, msg, len) : 0;
}

int SceSysrootForDriver_70A60BBA(SceInt32 kind, SceUInt32 total,
			      const char *msg, int len)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->installProgressStarted(kind, total, msg, len) : 0;
}

int SceSysrootForDriver_79458ACB(SceInt32 kind, SceUInt32 percent)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->installProgressOngoing(kind, percent) : 0;
}

int SceSysrootForDriver_D03741B8(SceUInt32 result, const char *msg, int len)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->installFinished(result, msg, len) : 0;
}

int SceSysrootForDriver_56C4C949(SceInt32 kind, SceUInt32 total,
			      const char *msg, int len)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->uninstallProgressStarted(kind, total, msg, len) : 0;
}

int SceSysrootForDriver_7998F5B5(SceInt32 kind, SceUInt32 percent)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->uninstallProgressOngoing(kind, percent) : 0;
}

int SceSysrootForDriver_0F59B369(SceUInt32 result, const char *msg, int len)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->uninstallFinished(result, msg, len) : 0;
}

int SceSysrootForDriver_97E2FB77(SceInt32 kind, SceUInt32 total,
			      const char *msg, int len)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->saveDataInstallProgressStarted(kind, total, msg, len) : 0;
}

int SceSysrootForDriver_F0C91CD3(SceInt32 kind, SceUInt32 percent)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->saveDataInstallProgressOngoing(kind, percent) : 0;
}

int SceSysrootForDriver_E384DD93(SceUInt32 result, const char *msg, int len)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->saveDataInstallFinished(result, msg, len) : 0;
}

int SceSysrootForDriver_E8EBF179(SceInt32 kind, SceUInt32 total,
			      const char *msg, int len)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->saveDataFormatProgressStarted(kind, total, msg, len) : 0;
}

int SceSysrootForDriver_1BA0C6C1(SceInt32 kind, SceUInt32 percent)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->saveDataFormatProgressOngoing(kind, percent) : 0;
}

int SceSysrootForDriver_D04C7723(SceUInt32 result, const char *msg, int len)
{
	const SysrootDfmgrOps *ops = s_sysrootState->dfmgrOps;

	return ops ? ops->saveDataFormatFinished(result, msg, len) : 0;
}

int SceSysrootForDriver_34281746(const SysrootHidOps *ops)
{
	if (!ops || ops->size != sizeof(*ops))
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	s_sysrootState->hidOps = ops;
	return 0;
}

int SceSysrootForDriver_ED22CF8F(void *buffer, SceSize size, SceUInt32 *count)
{
	const SysrootHidOps *ops = s_sysrootState->hidOps;

	return ops ? ops->dumpDevices(buffer, size, count) : (int)SCE_ERROR_ERRNO_ENOTSUP;
}

int SceSysrootForDriver_DC651D22(void *buffer, SceSize size, SceUInt32 *count)
{
	const SysrootHidOps *ops = s_sysrootState->hidOps;

	return ops ? ops->dumpLists(buffer, size, count) : (int)SCE_ERROR_ERRNO_ENOTSUP;
}
#endif

/*
 * Calls into the services other modules registered. Most return
 * SCE_ERROR_ERRNO_ENOTSUP when nothing is registered; where the
 * original has no fallback value it hands back its first argument unchanged.
 */

void SceSysrootForKernel_0DF574A9(void)
{
	void (*callback)(void) = s_sysrootState->debugHook;

	if (callback != NULL)
		callback();
}

#if !SYSMEM_NSKBL
int sceKernelSysrootDbgpSuspendProcessAndWaitResume(SceUID pid,
	SceUID modid, SceUInt32 stopReason, SceUInt64 time)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return ops->suspendProcessAndWaitResume(pid, modid, stopReason, time);
}

int SceSysrootForKernel_2A03DFA1(void *out)
{
	int (*callback)(void *) = s_sysrootState->appMgrGetAppList;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return callback(out);
}
#endif

#if !defined(SYSMEM_SKBL)
/* sceKernelSysrootLicMgrGetLicenseStatus */
int SceSysrootForDriver_377895EB(void)
{
	int (*callback)(void) = s_sysrootState->licMgrGetLicenseStatus;

	if (callback == NULL)
		return -1;
	return callback();
}
#endif

#if !SYSMEM_NSKBL
int SceSysrootForDriver_38751FB7(SceUID pid, SceUInt32 address, SceUInt32 instruction)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return ops->codeModified(pid, address, instruction);
}

int sceKernelSysrootAppMgrSpawnProcess(const char *name, int type,
	const char *path, SceSize length, const void *args, void *opt, void *out)
{
	return s_sysrootState->appMgrSpawnProcess(name, type, path, length, args, opt, out);
}

int SceSysrootForDriver_3F76D531(SceUID pid)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return pid;
	return ops->processResume(pid);
}

int SceSysrootForDriver_40F28DC6(void *interface)
{
	SysrootNetHook callback = s_sysrootState->sdbgpNetDetach;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return callback(interface);
}

int SceSysrootForDriver_47724459(int event)
{
	SysrootSysStateEvent callback = s_sysrootState->sysStateEvent;

	if (callback == NULL)
		return event;
	return callback(event);
}

int SceSysrootForKernel_4F57A13F(void *mount, void *info)
{
	SysrootPfsMgrGetMountInfo callback = s_sysrootState->pfsMgrGetMountInfo;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return callback(mount, info);
}

int SceSysrootForDriver_5C86E49B(SceUID pid, SceUInt32 status, SceUInt64 time)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return pid;
	return ops->processSpontaneousExit(pid, status, time);
}

int SceSysrootForDriver_6050A467(SceUID pid)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return ops->isDebugTarget(pid);
}

int SceSysrootForDriver_6C036B53(void *interface)
{
	SysrootNetHook callback = s_sysrootState->dbgpNetAttach;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return callback(interface);
}

int SceSysrootForKernel_6D111FA7(int appId, void *out)
{
	int (*callback)(int, void *) = s_sysrootState->appMgrGetAppInfoByAppId;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return callback(appId, out);
}

int SceSysrootForDriver_6D44F190(SceUID pid, SceUInt64 time)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return pid;
	return ops->processKill(pid, time);
}

/* sceKernelSysrootGetPrxDebugFlag */
int SceSysrootForDriver_73522F65(SceUID pid, SceUInt32 *flag)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return ops->getPrxDebugFlag(pid, flag);
}

int SceSysrootForDriver_77CF3FBD(SceUID pid, SceUID spawnPid, SceUInt64 time)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return pid;
	return ops->processExitToSpawn(pid, spawnPid, time);
}

int SceSysrootForDriver_8498E23F(SceUID pid, int exitStatus, SceUInt64 time)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return pid;
	return ops->processExit(pid, exitStatus, time);
}

int SceSysrootForDriver_84C0BE05(SceUID pid)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return pid;
	return ops->appAbort(pid);
}

int SceSysrootForDriver_89532E2F(void)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return ops->isPsButtonCaptured();
}

int sceKernelSysrootTrapThreadAfterSyscall(struct ThreadSyscallFrame *frame, SceUInt32 *result,
					   SceUInt32 request)
{
	return s_sysrootState->trapThreadAfterSyscall(frame, result, request);
}

/* sceKernelSysrootSWBkptGetOriginalOpcode */
int SceSysrootForDriver_9CFF80F9(SceUID pid, void *address, SceUInt32 *opcode)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return ops->swBkptGetOriginalOpcode(pid, address, opcode);
}

int SceSysrootForDriver_A9510EFE(void *interface)
{
	SysrootNetHook callback = s_sysrootState->dbgpNetDetach;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return callback(interface);
}

int SceSysrootForDriver_AA8D34EE(SceUID pid, SceUID modid, SceUInt64 time)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return pid;
	return ops->moduleStop(pid, modid, time);
}

int SceSysrootForDriver_B27B7530(SceUInt32 status0, SceUInt32 status1, SceUInt32 status2)
{
	SysrootBusErrorHandler callback = s_sysrootState->busErrorHandler;

	if (callback == NULL)
		return status0;
	return callback(status0, status1, status2);
}

int SceSysrootForKernel_BF82931F(int appId, void *out)
{
	int (*callback)(int, void *) = s_sysrootState->appMgrGetAppInfoByPid;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return callback(appId, out);
}

int SceSysrootForDriver_CA497324(SceUID pid, SceUID modid, SceUInt64 time)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return pid;
	return ops->moduleStart(pid, modid, time);
}
#endif

int SceSysrootForDriver_CC7A0E63(int type, SceSize size, const char *buffer)
{
	SysrootSendSystemError callback = s_sysrootState->sendSystemError;

	if (callback == NULL)
		return type;
	return callback(type, size, buffer);
}

#if !SYSMEM_NSKBL
int SceSysrootForDriver_CCB8BB5E(void *interface)
{
	SysrootNetHook callback = s_sysrootState->sdbgpNetAttach;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return callback(interface);
}

int SceSysrootForDriver_CD4B84F7(void *buffer, SceSize size)
{
	SysrootBusErrorGetInfo callback = s_sysrootState->busErrorGetInfo;

	if (callback == NULL)
		return 0;
	return callback(buffer, size);
}
#endif

#if !defined(SYSMEM_SKBL)
/* sceKernelSysrootReturnFromExcpToThread */
void sceKernelSysrootReturnFromExcpToThread(void *context, void *thread)
{
	s_sysrootState->returnFromExcpToThread(context, thread);
}
#endif

#if !SYSMEM_NSKBL
int SceSysrootForDriver_F2BC9E1D(SceUID pid)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return pid;
	return ops->processSuspend(pid);
}

int SceSysrootForDriver_F4340469(SceUID parentPid, SceUID pid, SceUInt64 time)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return parentPid;
	return ops->processStart(parentPid, pid, time);
}

int SceSysrootForDriver_06436EF0(SceUInt32 flags, const char *pathName,
	const char *cmdLine, const char *workDir, SceUInt32 *id, SceUInt32 *value,
	SceUID callbackUid, void *status, int async)
{
	SysrootTmcpCommand callback = s_sysrootState->tmcpCommand;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return callback(flags, pathName, cmdLine, workDir, id, value, callbackUid, status,
			async);
}

int SceSysrootForDriver_1160FCA1(SceUID pid, SceUInt32 *flag)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return ops->updateUlobjmgrFlagForLibfiber(pid, flag);
}

/* sceKernelSysrootSetSwInfoStr */
int SceSysrootForDriver_17DD213C(const char *name, SceSize nameLength, const char *str,
				 SceSize strLength)
{
	SysrootSetSwInfoStr callback = s_sysrootState->setSwInfoStr;

	if (callback == NULL)
		return 0;
	return callback(name, nameLength, str, strLength);
}

/* sceKernelSysrootSblUtMgrHasPSMTestFlag (henkaku wiki) */
int SceSysrootForDriver_26AA237C(void)
{
	SysrootUtMgrHasFlag callback = s_sysrootState->utMgrHasPsmTestFlag;

	if (callback == NULL)
		return 0;
	return callback();
}

int SceSysrootForDriver_39F1FD07(SceUID pid)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return 0;
	return ops->isProcessAttached(pid);
}

int SceSysrootForDriver_56D85EB0(SceUInt64 authId)
{
	SysrootUtMgrHasAuthId callback = s_sysrootState->utMgrHasAuthId;

	if (callback == NULL)
		return 0;
	return callback(authId);
}

int SceSysrootForDriver_591BB490(SceUID pid, void *buffer, int size)
{
	SysrootTtyGetLogRaw callback = s_sysrootState->ttyGetLogRaw;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOENT;
	return callback(pid, buffer, size);
}

int SceSysrootForDriver_6219CC14(void *dbgp, void *process, SceUInt32 set, SceUInt32 clear,
	SceUInt32 *flag)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return SCE_ERROR_ERRNO_ENOTSUP;
	return ops->updateUlobjmgrFlagForDbgp(dbgp, process, set, clear, flag);
}

/* sceKernelSysrootSetSwInfoInt */
int SceSysrootForDriver_631141E2(const char *name, SceSize length, SceUInt32 number)
{
	SysrootSetSwInfoInt callback = s_sysrootState->setSwInfoInt;

	if (callback == NULL)
		return 0;
	return callback(name, length, number);
}

int SceSysrootForDriver_65F3D598(void)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return 0;
	return ops->disableWatchpoint(ops);
}

int SceSysrootForDriver_7B4A377C(void)
{
	const SysrootDbgpOps *ops = s_sysrootState->dbgpOps;

	if (ops == NULL)
		return 0;
	return ops->enableWatchpoint(ops);
}

/* sceKernelSysrootCoredumpCancel */
int sceKernelSysrootCoredumpCancel(int arg)
{
	return s_sysrootState->coredumpCancel(arg);
}

int SceSysrootForDriver_9BF782CA(SceUInt32 led, SceUInt32 mode, const void *option)
{
	SysrootLedSetMode callback = s_sysrootState->ledSetMode;

	if (callback == NULL)
		return 0;
	return callback(led, mode, option);
}

/* sceKernelSysrootSetSwInfoBin */
int SceSysrootForDriver_9E96D990(const char *name, SceSize nameLength, const void *data,
				 SceSize dataSize)
{
	SysrootSetSwInfoBin callback = s_sysrootState->setSwInfoBin;

	if (callback == NULL)
		return 0;
	return callback(name, nameLength, data, dataSize);
}

int SceSysrootForDriver_A43599E9(void)
{
	SysrootUtMgrHasFlag callback = s_sysrootState->utMgrHasNpTestFlag;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOENT;
	return callback();
}

int sceKernelSysrootCoredumpTrigger(SceUID pid,
	SceKernelCoredumpStateUpdateCallback update,
	SceKernelCoredumpStateFinishCallback finish,
	SceCoredumpTriggerParam *param)
{
	return s_sysrootState->coredumpTrigger(pid, update, finish, param);
}

/* sceKernelSysrootUtMgrGetTrilithiumBuffer */
int SceSysrootForDriver_D75D4F37(void *buffer)
{
	int (*callback)(void *) = s_sysrootState->utMgrGetTrilithiumBuffer;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOENT;
	return callback(buffer);
}

int SceSysrootForDriver_DABD4A47(void *threadInfo)
{
	SysrootCoredumpAddThread callback = s_sysrootState->coredumpAddThread;

	if (callback == NULL)
		return SCE_ERROR_ERRNO_ENOENT;
	return callback(threadInfo);
}

/* sceKernelSysrootSblUtMgrHasSystemDataFilePlayReadyFlag (henkaku wiki) */
int SceSysrootForDriver_E2515A08(void)
{
	SysrootUtMgrHasFlag callback =
		s_sysrootState->utMgrHasSystemDataFilePlayReadyFlag;

	if (callback == NULL)
		return 0;
	return callback();
}

int SceSysrootForDriver_F404026C(void)
{
	int (*callback)(void) = s_sysrootState->syncLocalTime;

	if (callback == NULL)
		return 0;
	return callback();
}
#endif

/* the result type of the API call in progress, for the debugger */
#define SYSROOT_API_TYPE_INT32		0
#define SYSROOT_API_TYPE_INT64		1
#define SYSROOT_API_TYPE_UINT32		2
#define SYSROOT_API_TYPE_UINT64		3
#define SYSROOT_API_TYPE_RAW		4
#define SYSROOT_API_TYPE_ERROR_MSG	0x80000000

#define SYSROOT_API_DECLARE(_type, _line) do {				\
	ThreadCB *thread = getCurrentThreadCB();			\
									\
	if (thread != NULL && thread->userFrame != NULL)		\
		thread->userFrame->apiDeclare = (_type);		\
	else								\
		SCE_DBG_ASSERT_FAIL(_line);				\
} while (0)

#if !SYSMEM_NSKBL
void sceKernelApiDeclareTypeInt32(void)
{
	SYSROOT_API_DECLARE(SYSROOT_API_TYPE_INT32, 2818);
}

void sceKernelApiDeclareTypeInt64(void)
{
	SYSROOT_API_DECLARE(SYSROOT_API_TYPE_INT64, 2831);
}

void sceKernelApiDeclareTypeUInt32(void)
{
	SYSROOT_API_DECLARE(SYSROOT_API_TYPE_UINT32, 2844);
}

void sceKernelApiDeclareTypeUInt64(void)
{
	SYSROOT_API_DECLARE(SYSROOT_API_TYPE_UINT64, 2857);
}

void sceKernelApiDeclareTypeRaw(void)
{
	SYSROOT_API_DECLARE(SYSROOT_API_TYPE_RAW, 2870);
}

/* the error message's id, flagged */
void sceKernelApiDeclareErrorMsg(uint32_t message)
{
	SYSROOT_API_DECLARE(SYSROOT_API_TYPE_ERROR_MSG | message, 2883);
}

int sceKernelGetModelForCDialog(void)
{
	return s_sysrootState->model << 16;
}

int sceKernelGetModel(void)
{
	return s_sysrootState->model << 16;
}

int sceKernelIsPSVitaTV(void)
{
	return s_sysrootState->model == 2;
}
#endif

/* bootFlags: set when the system resumed rather than booted */
#define SYSROOT_BOOT_FLAG_WARM		0x10

int sceKernelIsColdBoot(void)
{
	return !(s_sysrootState->bootFlags & SYSROOT_BOOT_FLAG_WARM);
}

#if defined(SYSMEM_SKBL)
void sceKernelSysrootSetBootStatus(uint32_t status)
{
	switch (status) {
	case 0:
		s_sysrootState->bootFlags &= ~SYSROOT_BOOT_FLAG_WARM;
		break;
	case SYSROOT_BOOT_FLAG_WARM:
		s_sysrootState->bootFlags |= SYSROOT_BOOT_FLAG_WARM;
		break;
	default:
		SCE_DBG_ASSERT_FAIL(173);
		break;
	}
}
#endif

#if !SYSMEM_NSKBL
/* the current thread's attributes, from the thread manager */
int sceKernelSysrootGetCurrentThreadAttr(uint32_t *attr)
{
#if FW_DEBUG
	int (*callback)(uint32_t *) = s_sysrootState->getCurrentThreadAttr;

	if (callback != NULL)
		return callback(attr);
	SceDebugForDriver_FD753E7A(0, callback != NULL, SCE_DBGINFO(490), __builtin_return_address(0));
#endif
	return s_sysrootState->getCurrentThreadAttr(attr);
}
#endif

#if !defined(SYSMEM_SKBL)
int sceKernelSysrootThreadMgrStartAfterProcess(void)
{
	int ret = s_sysrootState->threadMgrStartAfterProcess();

	if (ret < 0)
		SCE_PANIC(546);
	return ret;
}
#endif

/* the boot-time lock that orders the cores */
void sceKernelSysrootCorelockLock(SceUInt32 core)
{
	SceCpuForKernel_2FF54320(&s_sysrootState->corelock, core);
}

void sceKernelSysrootCorelockUnlock(void)
{
	SceCpuForKernel_FE2B77A3(&s_sysrootState->corelock);
}

/* name unknown: the names of the boot memblocks (sysroot.c); 4 is also the default */
const char *SysrootGetMemBlockName(unsigned int index)
{
	switch (index) {
	case 0:
		return s_sysrootState->memBlockNames[0];
	case 1:
		return s_sysrootState->memBlockNames[1];
	case 2:
		return s_sysrootState->memBlockNames[2];
	case 3:
		return s_sysrootState->memBlockNames[3];
	case 5:
		return s_sysrootState->memBlockNames[5];
	case 6:
		return s_sysrootState->memBlockNames[6];
	case 7:
		return s_sysrootState->memBlockNames[7];
	case 8:
		return s_sysrootState->memBlockNames[8];
	case 4:
	default:
		return s_sysrootState->memBlockNames[4];
	}
}

#if SYSMEM_NSKBL

#define SYSROOT_CPU_COUNT	4
#define SYSROOT_NAME_SIZE	32

/* NSKBL: core 0 builds the sysroot in the block SKBL mapped for it */
int SetupCore0(SceKernelBootParam *param)
{
	struct SysrootState *state;
	SceKblParam *kblParam;
	void *block;
	int cpu;

	cpu = sceKernelCpuId();
	SceCpuForKernel_2FF54320(param->corelock, 0);
	if (cpu == 0) {
		s_sysrootState = param->pSysroot;
		SCE_DBG_ASSERT_CHECK(s_sysrootState == (void *)param->sysroot.vbase, 1024);
		state = s_sysrootState;
		__builtin_memset(state, 0, param->sysroot.psize);
		state->bootHeapCapacity = param->sysroot.psize;
		state->bootHeapCursor = ((uintptr_t)state + sizeof(*state) + 0x1f) & ~0x1fU;
		state->magic = SYSROOT_MAGIC1;
		state->size = sizeof(*state);
		state->magicEnd = SYSROOT_MAGIC2;
		state->bootArgs = param;
		state->bootHeapLock = 0;
#if FW_DEBUG
		AssertSysroot(state);
#endif

		state = s_sysrootState;
		state->perCpuCount = SYSROOT_CPU_COUNT;
		state->perCpu = sceKernelSysrootAlloc(SYSROOT_CPU_COUNT * sizeof(struct SysrootPerCpu));
		block = sceKernelSysrootAlloc(0x2c);
		s_sysrootState->sysrootClass = (uint32_t)block;
		s_sysrootClass = (uint32_t)block;
		sceKernelSysrootSetStatus(1);
		SceCpuForKernel_A65F6F14(&s_sysrootState->corelock);

		state = s_sysrootState;
		state->uidPlaceholderObject = NULL;
		state->fallbackPUIDEntryHeap = NULL;
		state->memBlockNames[0] = sceKernelSysrootAlloc(SYSROOT_NAME_SIZE);
		__builtin_strncpy(s_sysrootState->memBlockNames[0], "SceSysrootFixedHeap", SYSROOT_NAME_SIZE);
		s_sysrootState->memBlockNames[1] = sceKernelSysrootAlloc(SYSROOT_NAME_SIZE);
		__builtin_strncpy(s_sysrootState->memBlockNames[1], "SceSysrootHeap", SYSROOT_NAME_SIZE);
		s_sysrootState->memBlockNames[2] = sceKernelSysrootAlloc(SYSROOT_NAME_SIZE);
		__builtin_strncpy(s_sysrootState->memBlockNames[2], "SceSysrootL2", SYSROOT_NAME_SIZE);
		s_sysrootState->memBlockNames[3] = sceKernelSysrootAlloc(SYSROOT_NAME_SIZE);
		__builtin_strncpy(s_sysrootState->memBlockNames[3], "SceSysrootNPL2", SYSROOT_NAME_SIZE);
		s_sysrootState->memBlockNames[4] = sceKernelSysrootAlloc(SYSROOT_NAME_SIZE);
		__builtin_strncpy(s_sysrootState->memBlockNames[4], "SceSysrootKBL", SYSROOT_NAME_SIZE);
		s_sysrootState->memBlockNames[5] = sceKernelSysrootAlloc(SYSROOT_NAME_SIZE);
		__builtin_strncpy(s_sysrootState->memBlockNames[5], "SceSysrootSimpleMemBlock4K", SYSROOT_NAME_SIZE);
		s_sysrootState->memBlockNames[6] = sceKernelSysrootAlloc(SYSROOT_NAME_SIZE);
		__builtin_strncpy(s_sysrootState->memBlockNames[6], "SceSysrootSimpleMemBlock8K8K", SYSROOT_NAME_SIZE);
		s_sysrootState->memBlockNames[7] = sceKernelSysrootAlloc(SYSROOT_NAME_SIZE);
		__builtin_strncpy(s_sysrootState->memBlockNames[7], "SceSysrootSimpleMemBlock16K", SYSROOT_NAME_SIZE);
		s_sysrootState->memBlockNames[8] = sceKernelSysrootAlloc(SYSROOT_NAME_SIZE);
		__builtin_strncpy(s_sysrootState->memBlockNames[8], "SceSysrootSimpleMemBlock64K", SYSROOT_NAME_SIZE);
		s_sysrootState->fallbackAddressSpaceCB = NULL;

		SCE_DBG_ASSERT_CHECK(param->kblParam->magic == SCE_KBL_PARAM_MAGIC, 1094);
		state = s_sysrootState;
		block = sceKernelSysrootAlloc(sizeof(SceKblParam));
		kblParam = param->kblParam;
		state->kblParam = block;
		__builtin_memcpy(s_sysrootState->kblParam, kblParam, sizeof(SceKblParam));
		DipswSetState(&s_sysrootState->kblParam->dipsw);

		state = s_sysrootState;
		state->registeredPid = -1;
		state->intrMMUContext = NULL;
		state->sharedMemory = NULL;
		state->acmgrOps = NULL;
		state->modulemgrOps = NULL;
		state->getNidName = NULL;
		state->processmgrRuntimeOps = NULL;
		state->processmgrOps = NULL;
		state->isUserModeThread = NULL;
		for (int i = 0; i < 14; i++)
			state->modulePrivate[i] = NULL;
		state->threadMgrStartAfterProcess = NULL;
		state->getThreadId = NULL;
		state->getProcessId = NULL;
		state->getCurrentProcessCB = NULL;
		state->getCurrentAddressSpaceCB = NULL;
		state->getCurrentUIDEntryHeapCB = NULL;
		state->returnFromExcpToThread = NULL;
		state->getThreadAccessLevel = NULL;
		state->trapThreadAfterSyscall = NULL;
		state->getCurrentThreadAttr = NULL;
		state->busErrorHandler = NULL;
		state->sysStateEvent = NULL;
		state->sendSystemError = NULL;
		state->dfmgrOps = NULL;
		state->processEventOps = NULL;
		state->iofilemgrStart = NULL;
		state->appMgrSpawnProcess = NULL;
		state->getShellPid = NULL;
		state->coredumpTrigger = NULL;
		state->coredumpCancel = NULL;
		state->licMgrGetLicenseStatus = NULL;
		state->utMgrHasPsmTestFlag = NULL;
		state->utMgrHasSystemDataFilePlayReadyFlag = NULL;
		state->utMgrHasAuthId = NULL;
		state->utMgrGetTrilithiumBuffer = NULL;
		state->utMgrHasNpTestFlag = NULL;
		state->getSystemSwVersion = NULL;
		state->ledSetMode = NULL;
		state->selfImages = NULL;
		state->dbgpOps = NULL;
		state->dbgpNetAttach = NULL;
		state->dbgpNetDetach = NULL;
		state->tmcpCommand = NULL;
		state->sdbgpNetAttach = NULL;
		state->sdbgpNetDetach = NULL;
		state->appMgrGetAppInfoByPid = NULL;
		state->appMgrGetAppInfoByAppId = NULL;
		state->appMgrGetAppList = NULL;
		state->pfsMgrGetMountInfo = NULL;
		state->debugNotifiers = NULL;
		state->profiler = NULL;
		state->getTimebaseValue = NULL;
		state->getTimebaseRegister = NULL;
		state->sharedTime = (volatile SceLongTimerRegisters *)TIMER_LONG_REG_BASE(5);
		state->initCallbackLock = 0;
		state->initCallbackBase = 0;
		state->modelInfo = param->hardwareDependent[0];
		state->modelCapability = param->hardwareDependent[1];
		state->factorySystemSwVersion = param->socRevision;
		state->pervasiveDword = param->socCacheStatus;
		state->kermitRevision = param->kermitRevision;
#if FW_DEBUG
		AssertSysroot(state);
#endif
	}
	SceCpuForKernel_FE2B77A3(param->corelock);
	return 0;
}

#if defined(SYSMEM_SKBL)
uint32_t SceThreadmgrForDriver_47F6DE49(void)
{
	return SceSysrootForKernel_41636522();
}
#endif
#endif
