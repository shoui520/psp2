/*
 * SceProcessmgr (os0:kd/processmgr.skprx): the process manager's exports, each declared once
 * with its definition as the prototype.
 */

#pragma once

#include <scetypes.h>
#include <sbl/sblauthmgr.h>

/* the process event parameters processmgr passes to the handlers: sysmem/procevent.h */
#include <kernel/sysmem/procevent.h>
#include <kernel/sysmem/uid_class.h>
#include <kernel/process_info.h>
#include <kernel/process_budget.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SceProcessObject SceProcessObject;	/* processmgr/process.h */

/* the name of a process local storage key */
typedef struct ProcessLocalStorageName {
	char name[0x20];
} ProcessLocalStorageName;

/* name unknown: a process local storage key's name and size */
typedef struct ProcessLocalStorageInfo {
	SceSize size;				/* 0x28 */
	ProcessLocalStorageName name;
	SceSize storageSize;
} ProcessLocalStorageInfo;

/* the user mode addresses LibKernel registers */
typedef struct LibkernelAddresses {
	SceSize size;				/* 0x1c */
	void *addr[6];
} LibkernelAddresses;

typedef SceUInt32 SceKernelTime;		/* the user mode C library's time_t */

/* the user mode struct timeval / struct timezone */
typedef struct ProcessTimeval {
	SceInt32 sec;
	SceInt32 usec;
} ProcessTimeval;

typedef struct ProcessTimezone {
	SceInt32 minuteswest;
	SceInt32 dsttime;
} ProcessTimezone;

/* the user mode struct tm */
typedef struct ProcessTm {
	SceInt32 sec;
	SceInt32 min;
	SceInt32 hour;
	SceInt32 mday;
	SceInt32 mon;
	SceInt32 year;				/* the full year */
	SceInt32 wday;
	SceInt32 yday;
	SceInt32 isdst;
} ProcessTm;

struct SceRtcTick;

/* the kernel libc time implementation rtc registers (SceProcessmgrForDriver_4140D633) */
typedef struct ProcessmgrLibcOps {
	SceSize size;
	SceUInt32 (*clock)(void);
	SceKernelTime (*time)(SceKernelTime *t);
	int (*gettimeofday)(ProcessTimeval *tv, ProcessTimezone *tz);
	int (*gmtime_r)(const SceKernelTime *t, ProcessTm *tm);
	int (*localtime_r)(const SceKernelTime *t, ProcessTm *tm);
	int (*mktime)(ProcessTm *tm, SceKernelTime *t, ProcessTimezone *tz);
	int (*getCurrentTick)(struct SceRtcTick *tick);
	int (*getCurrentSecureTick)(struct SceRtcTick *tick);
} ProcessmgrLibcOps;

/* names from SceSysmodule's error messages */
int sceKernelSetInitialPMCR(SceUID pid, SceUInt32 value);	/* sceKernelSetInitialPMCR */
int sceKernelSetInitialPMUSERENR(SceUID pid, SceUInt32 value);	/* sceKernelSetInitialPMUSERENR */

/* name unknown: the process's SDK version (SceSysmodule: >= 0x1800000 selects another library) */
int SceProcessmgrForDriver_D141C076(SceUID pid, SceUInt32 *sdkVersion);

/* name unknown: convert a system timestamp to the process's running time */
int SceProcessmgrForDriver_8CB01675(SceUID pid, SceUInt64 *time, SceUInt64 srcTime);

int sceKernelSuspendProcess(SceUID pid, SceUInt32 flags, SceUInt32 *timeout);

int sceKernelRegisterCoredumpHandler(void *handler, SceSize stackSize, void *arg);
int sceKernelUnregisterCoredumpHandler(void);
SceUID sceKernelCallCoredumpHandler(SceUID pid);

/* names unknown (os0:kd/deci4p_pamp.skprx) */
SceUID SceProcessmgrForKernel_9BC44974(SceUID pid);
int SceProcessmgrForKernel_EFFF2975(int level, void *buf, SceSize size, SceSize *count);	/* process list */

typedef struct SceKernelProcessResourceLimit {
	SceSize size;				/* 0x10 */
	SceUInt32 limit0;
	SceUInt32 limit1;
	SceUInt32 budgetType;
} SceKernelProcessResourceLimit;

int sceKernelGetProcessResourceLimit(SceUID pid, SceKernelProcessResourceLimit *limit);

/* the options of sceKernelCreateProcess */
typedef struct SceKernelProcessOpt {
	SceSize size;				/* 0x40 */
	SceUInt32 flags;
	SceUInt32 cpuAffinity;			/* flags 0x1000 */
	SceInt32 priority;
	SceSize stackSize;
	SceUInt32 reserved;
	SceUID budgetId;			/* flags 0x4000 */
	SceUID parentPid;			/* flags 0x10000 */
	SceUInt32 kind;				/* flags 0x20000 */
	SceUID prevPid;
	const void *klicensee;			/* flags 0x40000 */
	SceUInt32 limit0;			/* flags 0x80000 */
	SceUInt32 limit1;			/* flags 0x100000 */
	SceSize uniqueHeapSize;			/* flags 0x200000 */
	SceUInt32 resolutionFlags;		/* flags 0x800000: display's, SceProcessmgrForDriver_E1A67C86 */
	SceUInt32 powerConfigFlags;		/* flags 0x1000000: power's, SceProcessmgrForDriver_879153D9 */
} SceKernelProcessOpt;

_Static_assert(sizeof(SceKernelProcessOpt) == 0x40, "SceKernelProcessOpt size");

/*
 * the process event flag (SceProcessObject.eventFlag), which
 * sceKernelWaitProcessEventCompletion waits on
 */
#define PROCESS_EVF_CREATED		0x00000001
#define PROCESS_EVF_STARTED		0x00000002
#define PROCESS_EVF_SUSPENDED		0x00000010
#define PROCESS_EVF_RESUMED		0x00000020
#define PROCESS_EVF_DELETED		0x00000100
#define PROCESS_EVF_NOT_DEBUG_SUSPENDED	0x00010000
#define PROCESS_EVF_DEBUG_RESUME	0x10000000

int SceProcessmgrForDriver_2CEB1C7A(SceUID pid, SceUInt32 *buf, SceSize size);	/* random bytes */
int sceKernelGetSyscallTraceFlag(SceUInt32 *flag);
int SceProcessmgrForDriver_5E882B60(void (*callback)(SceUID pid, int exitStatus));
int SceProcessmgrForDriver_879153D9(SceUID pid, SceUInt32 kind);
int SceProcessmgrForDriver_A1CF74FA(SceUID pid);
int SceProcessmgrForDriver_BA0A06A4(int level, void *buf, SceSize size, SceSize *count);
int SceProcessmgrForDriver_C715591F(void);	/* a process refuses suspend */
int SceProcessmgrForDriver_E1A67C86(SceUID pid, SceUInt32 *value);
int SceProcessmgrForDriver_FC2A424E(void *ptr);
int SceProcessmgrForKernel_8321B827(SceUInt32 *timeout);
int SceProcessmgrForKernel_BC110987(SceUID pid, SceUInt32 event);
int SceProcessmgrForKernel_D5DF895D(void);
int SceProcessmgrForKernel_F160B4D8(SceUID pid, int kind);	/* release the slot */
SceUInt32 sceKernelGetProcessTimeLowCore(void);
SceUInt64 sceKernelGetProcessTimeWideCore(void);
void *sceKernelAllocRemoteProcessHeap(SceUID pid, SceSize size, void *opt);
void *sceKernelAllocRemoteToolHeap(SceUID pid, SceSize size);
int sceKernelGetProcessType(SceUID pid);
int sceKernelKillProcess(SceUID pid, int kind);
int sceKernelResumeProcess(SceUID pid);
int sceKernelSetPMUSERENR(SceUID pid, SceUInt32 value);
int sceKernelSetProcessLibdb(SceUID pid, void *libdb);
int sceKernelSetProcessStatus(SceUID pid, SceUInt32 status);
int sceKernelSetSyscallTraceFlag(SceUID pid, SceUInt32 flag);
SceUID sceKernelSpawnProcessExt(const char *name, SceUInt32 type, const char *path, SceSize args,
				void *argp, const SceKernelProcessOpt *opt, SceUInt32 flags);
int sceKernelStartProcessExt(SceUID pid, int waitDebugger, SceSize args, void *argp, SceUInt32 flags);
int sceKernelWaitProcessEnd(SceUID pid, int *exitStatus, SceUInt32 *timeout);
int sceKernelWaitProcessEventCompletion(SceUID pid, SceUInt32 event, SceUInt32 *timeout);

int SceProcessmgrForDriver_11BEFBBE(void *ptr);
int SceProcessmgrForDriver_1C70501E(SceUID pid);
int sceKernelRegisterKPLS(const char *name, SceSize size);
void *SceProcessmgrForDriver_3B33FFBA(SceSize size, void *opt);
int SceProcessmgrForDriver_4140D633(const ProcessmgrLibcOps *ops);
void *sceKernelAllocOwnProcessHeap(SceSize size, void *opt);
int SceProcessmgrForDriver_594319C7(SceUID pid);
int SceProcessmgrForDriver_5BDA978F(SceUID pid, SceUInt64 *time);
int sceKernelGetRemoteKPLS(SceUID pid, SceUInt32 key, void **addr, int create);
int sceKernelGetRemoteProcessTime(SceUID pid, SceUInt64 *time);
int SceProcessmgrForDriver_C5CF15ED(SceUInt32 key, ProcessLocalStorageInfo *info);
int SceProcessmgrForDriver_E8005AFC(int level, void *buf, SceSize size, SceSize *count);
int sceKernelGetProcessTimeCore(SceUInt64 *time);
/* vitasdk: ksceKernelGetProcessLocalStorageAddr */
void *SceProcessmgrForDriver_EE694840(SceUInt32 key);
int sceKernelLibcGettimeofday(ProcessTimeval *tv, ProcessTimezone *tz);
int SceProcessmgrForKernel_1197DB8A(SceUInt32 index, SceUInt32 value, SceUInt32 control);
SceUID sceKernelSpawnProcess(const char *name, SceUInt32 type, const char *path,
				       SceSize args, void *argp, const SceKernelProcessOpt *opt);
void SceProcessmgrForKernel_344DDE0B(SceUID pid, SceUID prevPid);
int SceProcessmgrForKernel_3EBC93BB(struct SceRtcTick *tick);
int sceKernelDeleteBudget(SceUID budgetId);
int sceKernelStartProcess(SceUID pid, int waitDebugger, SceSize args, void *argp);
int SceProcessmgrForKernel_6DEC45C3(SceUInt32 index, SceUInt32 *value, SceUInt32 *control);
int SceProcessmgrForKernel_8B4086AF(SceUID pid, int kind);	/* reserve a module slot */
void *SceProcessmgrForKernel_923AF3CC(int kind);
SceClass *SceProcessmgrForKernel_98AE4BC8(void);	/* vitasdk: ksceKernelGetUIDProcessClass */
int SceProcessmgrForKernel_9FA66773(SceUInt32 index, SceUInt32 *value, SceUInt32 *control);
SceKernelTime sceKernelLibcTime(SceKernelTime *t);
int SceProcessmgrForKernel_D231AE5B(struct SceRtcTick *tick);
SceUID sceKernelCreateBudget(const char *name, SceUInt32 type,
				       const ProcessBudgetOpt *opt);
int SceProcessmgrForKernel_DDE282CF(SceUInt32 index, SceUInt32 value, SceUInt32 control);
int SceProcessmgrForKernel_E025F5A9(SceUID pid, int index, SceUInt32 *value, SceUInt32 *control);
int SceProcessmgrForKernel_FC80A606(SceUID pid, int index, SceUInt32 value, SceUInt32 control);
void *sceKernelAllocRemoteCDialogHeap(SceUID pid, SceSize size, void *opt);
int sceKernelChangeProcessCpuAffinity(SceUID pid, SceUInt32 cpuAffinity);
SceUID sceKernelCreateProcess(const char *name, SceUInt32 type, const char *path,
			      const SceKernelProcessOpt *opt);
int sceKernelDisablePHWP(SceUID pid, SceUInt32 index);
int sceKernelEnablePHWP(SceUID pid, SceUInt32 index);
int sceKernelExitProcess(int status);
int sceKernelFreeRemoteCDialogHeap(SceUID pid, void *ptr);
int sceKernelFreeRemoteProcessHeap(SceUID pid, void *ptr);
int sceKernelFreeRemoteToolHeap(SceUID pid, void *ptr);
int sceKernelGetBudgetInfo(SceUID budgetId, SceKernelBudgetInfo *info);
int sceKernelGetPHBP(SceUID pid, SceUInt32 index, SceUInt32 *value, SceUInt32 *control);
int sceKernelGetPHWP(SceUID pid, SceUInt32 index, SceUInt32 *value, SceUInt32 *control);
SceUID sceKernelGetProcessApp(SceUID pid);
int sceKernelGetProcessInfo(SceUID pid, SceKernelProcessInfo *info);
void *sceKernelGetProcessLibdb(SceUID pid);
SceUID sceKernelGetProcessMainThreadForDebugger(SceUID pid);
SceUID sceKernelGetProcessParentId(SceUID pid);
int sceKernelGetProcessSelfAuthInfo(SceUID pid, SceSelfAuthInfo *authInfo);
int sceKernelGetProcessStatus(SceUID pid, SceUInt32 *status);
int sceKernelGrowBudget(SceUID budgetId, int index, SceSize size);
int sceKernelIsCDialogAvailable(void);
int sceKernelIsGameBudget(void);
int sceKernelIsProcessSuspending(SceUID pid);
int sceKernelKillProcessForDebugger(SceUID pid, int kind);
int sceKernelProcessAssocApp(SceUID pid, SceUID app);
int sceKernelProcessDebugResume(SceUID pid, SceUInt32 reserved);
int sceKernelProcessDebugSuspend(SceUID pid, SceUInt32 state);
int sceKernelResetGameBudget(void);
int sceKernelResumeProcessForDebugger(SceUID pid);
int sceKernelSetPHBP(SceUID pid, SceUInt32 index, SceUInt32 value, SceUInt32 control);
int sceKernelSetPHWP(SceUID pid, SceUInt32 index, SceUInt32 value, SceUInt32 control);
int sceKernelSuspendProcessForDebugger(SceUID pid);
SceProcessObject *sceKernelUIDtoProcess(SceUID pid);

/* SceProcessmgr: the user syscalls */
void _sceKernelExitProcessForUser(int status);
int _sceKernelGetTimer5RegForUser(void *uaddr);
int _sceKernelRegisterLibkernelAddressesForUser(const LibkernelAddresses *uaddr);
int sceKernelCDialogSessionClose(void);
int sceKernelCDialogSetLeaseLimit(SceUInt32 limit);
int sceKernelCallAbortHandlerForUser(SceUInt32 code, const void *opt);
SceUID sceKernelGetCurrentProcess(void);
SceUID sceKernelGetExtraTty(void);
int sceKernelGetProcessName(char *name, SceSize size);
void *sceKernelGetProcessParam(void);
int sceKernelGetProcessTimeCoreForUser(SceUInt64 *time);
SceUInt32 sceKernelGetProcessTimeLowCoreForUser(void);
SceUInt64 sceKernelGetProcessTimeWideCoreForUser(void);
int sceKernelGetProcessTitleId(char *titleId, SceSize size);
int sceKernelGetRemoteProcessTimeForUser(SceUID pid, SceUInt64 *time);
SceUID sceKernelGetStderr(void);
SceUID sceKernelGetStdin(void);
SceUID sceKernelGetStdout(void);
SceUInt32 sceKernelLibcClock(void);
int sceKernelLibcGettimeofdayForUser(ProcessTimeval *utv, ProcessTimezone *utz);
int sceKernelLibcGmtime_r(const SceKernelTime *ut, ProcessTm *utm);
int sceKernelLibcLocaltime_r(const SceKernelTime *ut, ProcessTm *utm);
int sceKernelLibcMktime(ProcessTm *utm, SceKernelTime *ut, SceUInt64 *uwide);
SceKernelTime sceKernelLibcTimeForUser(SceKernelTime *ut);
int sceKernelPowerLock(int type);
int sceKernelPowerTickForUser(int type);
int sceKernelProcessPowerUnlockForUser(int type);
int sceKernelRegisterProcessTerminationCallback(SceUID pid, SceUID cb);
int sceKernelUnregisterProcessTerminationCallback(SceUID pid, SceUID cb);

#ifdef __cplusplus
}
#endif
