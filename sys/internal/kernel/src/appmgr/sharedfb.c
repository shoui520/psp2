/* Shared frame buffers; Sony's source file is sharedfb.c. */

#include <kernel/sysmem/debug.h>
#include <kernel/processmgr_driver.h>
#include <kernel/process.h>
#include <kernel/process_info.h>
#include <kernel/syscall.h>
#include <sharedfb.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/fast_mutex_object.h>
#include <kernel/sysmem/sysmem.h>
#include <kernel/sysmem/procevent.h>
#include <kernel/acmgr.h>
#include <kernel/regmgr.h>
#include <stddef.h>
#include <string.h>
#include <kernel/sysmem/atomic.h>
#include <kernel/sysmem/sysroot.h>
#include <kernel/error.h>
#include <sceerror.h>

struct SharedFbProcess {
	SceUID pid;
	SceUID shareMemBlock;
	signed char vsync;
	unsigned char reserved[3];
	unsigned int state;
};

struct SharedFbPort {
	int index;
	SceUID memBlock;
	SceUID ownerPid;
	unsigned int creationArgument;
	SceUID beginEvent;
	SceUID endEvent;
	SharedFbInfo info;
	struct SharedFbProcess processes[16];
	union {
		struct {
			SceUID assignedPids[8];
			SceUID requestedPids[8];
		};
		SceUID updatePids[16];
	};
};

struct SharedFbManager {
	struct SharedFbPort ports[2];
	unsigned int updateIndex;
	struct SharedFbPort *currentPort;
	SceKernelFastMutex mutex;
	int shellRenderPort;
};

_Static_assert(sizeof(struct SharedFbProcess) == 16, "shared FB process");
_Static_assert(offsetof(struct SharedFbProcess, vsync) == 8, "shared FB vsync");
_Static_assert(offsetof(struct SharedFbProcess, state) == 12, "shared FB state");
_Static_assert(sizeof(struct SharedFbPort) == 432, "shared FB port");
_Static_assert(offsetof(struct SharedFbPort, info) == 24, "shared FB information");
_Static_assert(offsetof(struct SharedFbPort, processes) == 112, "shared FB processes");
_Static_assert(offsetof(struct SharedFbPort, assignedPids) == 368, "shared FB assigned PIDs");
_Static_assert(offsetof(struct SharedFbPort, requestedPids) == 400, "shared FB requested PIDs");
_Static_assert(offsetof(struct SharedFbPort, updatePids) == 368, "shared FB update PIDs");
_Static_assert(sizeof(((struct SharedFbPort *)0)->updatePids) == 64, "shared FB PID storage");
_Static_assert(sizeof(struct SharedFbManager) == 940, "shared FB manager");
_Static_assert(offsetof(struct SharedFbManager, updateIndex) == 864, "shared FB update index");
_Static_assert(offsetof(struct SharedFbManager, currentPort) == 868, "shared FB current port");
_Static_assert(offsetof(struct SharedFbManager, mutex) == 872, "shared FB mutex");
_Static_assert(offsetof(struct SharedFbManager, shellRenderPort) == 936, "shared FB shell port");

struct SharedFbManager gSharedFbManager;

extern int _sceAppMgrIsExistAbortedAppOrDebugSuspendedApp(void);
extern int appmgrAbortProcess(SceUID processId);

int sharedFbProcessCreate(SceUID pid, ProcEventCreateParam *param, void *common);
int sharedFbProcessExit(SceUID pid, ProcEventParam *param, void *common);
int sharedFbProcessKill(SceUID pid, ProcEventParam *param, void *common);
int sharedFbProcessStop(SceUID pid, int event, ProcEventParam *param, void *common);
int sharedFbProcessStart(SceUID pid, int event, ProcEventParam *param, void *common);

const SceKernelProcEventHandler gSharedFbProcessHandler = {
	.size = sizeof(SceKernelProcEventHandler),
	.create = sharedFbProcessCreate,
	.exit = sharedFbProcessExit,
	.kill = sharedFbProcessKill,
	.suspend = sharedFbProcessStop,
	.resume = sharedFbProcessStart,
	.notify = NULL,
};

int sharedFbProcessCreate(SceUID pid, ProcEventCreateParam *param, void *common)
{
	(void)pid;
	(void)param;
	(void)common;
	return 0;
}

#define SHARED_FB_SELECT_PROCESS(port, processId, index, missing) \
	do { \
		if (SHARED_FB_PROCESS_MATCHES(port, processId, 0)) index = 0; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 1)) index = 1; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 2)) index = 2; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 3)) index = 3; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 4)) index = 4; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 5)) index = 5; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 6)) index = 6; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 7)) index = 7; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 8)) index = 8; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 9)) index = 9; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 10)) index = 10; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 11)) index = 11; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 12)) index = 12; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 13)) index = 13; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 14)) index = 14; \
		else if (SHARED_FB_PROCESS_MATCHES(port, processId, 15)) index = 15; \
		else goto missing; \
	} while (0)

#define SHARED_FB_SELECT_FREE_PROCESS(port, index, full) \
	do { \
		if ((port)->processes[0].pid == -1) index = 0; \
		else if ((port)->processes[1].pid == -1) index = 1; \
		else if ((port)->processes[2].pid == -1) index = 2; \
		else if ((port)->processes[3].pid == -1) index = 3; \
		else if ((port)->processes[4].pid == -1) index = 4; \
		else if ((port)->processes[5].pid == -1) index = 5; \
		else if ((port)->processes[6].pid == -1) index = 6; \
		else if ((port)->processes[7].pid == -1) index = 7; \
		else if ((port)->processes[8].pid == -1) index = 8; \
		else if ((port)->processes[9].pid == -1) index = 9; \
		else if ((port)->processes[10].pid == -1) index = 10; \
		else if ((port)->processes[11].pid == -1) index = 11; \
		else if ((port)->processes[12].pid == -1) index = 12; \
		else if ((port)->processes[13].pid == -1) index = 13; \
		else if ((port)->processes[14].pid == -1) index = 14; \
		else if ((port)->processes[15].pid == -1) index = 15; \
		else goto full; \
	} while (0)

#define SHARED_FB_CONTAINS_PID(port, processId) \
	((port)->processes[0].pid == (processId) || (port)->processes[1].pid == (processId) || \
	 (port)->processes[2].pid == (processId) || (port)->processes[3].pid == (processId) || \
	 (port)->processes[4].pid == (processId) || (port)->processes[5].pid == (processId) || \
	 (port)->processes[6].pid == (processId) || (port)->processes[7].pid == (processId) || \
	 (port)->processes[8].pid == (processId) || (port)->processes[9].pid == (processId) || \
	 (port)->processes[10].pid == (processId) || (port)->processes[11].pid == (processId) || \
	 (port)->processes[12].pid == (processId) || (port)->processes[13].pid == (processId) || \
	 (port)->processes[14].pid == (processId) || (port)->processes[15].pid == (processId))

#define SHARED_FB_PROCESS_MATCHES(port, processId, index) \
	((port)->processes[index].pid != -1 && \
	 (port)->processes[index].pid == (processId))

int sharedFbProcessStart(SceUID processId, int event,
			 ProcEventParam *param, void *common)
{
	struct SharedFbPort *port;
	struct SharedFbProcess *process;
	unsigned int portIndex, index;

	(void)param;
	(void)common;
	if (event != 0x20000)
		return 0;
	if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[0], processId))
		portIndex = 0;
	else if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[1], processId))
		portIndex = 1;
	else
		return 0;
	port = &gSharedFbManager.ports[portIndex];
	if (SHARED_FB_PROCESS_MATCHES(port, processId, 0))
		index = 0;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 1))
		index = 1;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 2))
		index = 2;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 3))
		index = 3;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 4))
		index = 4;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 5))
		index = 5;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 6))
		index = 6;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 7))
		index = 7;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 8))
		index = 8;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 9))
		index = 9;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 10))
		index = 10;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 11))
		index = 11;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 12))
		index = 12;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 13))
		index = 13;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 14))
		index = 14;
	else if (SHARED_FB_PROCESS_MATCHES(port, processId, 15))
		index = 15;
	else
		return 0;
	process = &port->processes[index];
	if (process)
		process->state = 1;
	return 0;
}

int sharedFbProcessStop(SceUID processId, int event,
			ProcEventParam *param, void *common)
{
	struct SharedFbPort *port;
	struct SharedFbProcess *process;
	unsigned int portIndex, index, previous;

	(void)common;
	if (event != 0x202)
		return 0;
	if (param && (param->kind & 0x50)) {
		if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[0], processId))
			portIndex = 0;
		else if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[1], processId))
			portIndex = 1;
		else
			goto suspend;
		port = &gSharedFbManager.ports[portIndex];
		SHARED_FB_SELECT_PROCESS(port, processId, index, suspend);
		process = &port->processes[index];
		if (process) {
			previous = __atomic_exchange_n(&process->state, 0, __ATOMIC_RELAXED);
			if (previous == 2 || previous == 4)
				sceKernelSetEventFlag(port->endEvent, 1u << index);
		}
	}
suspend:
	if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[0], processId))
		portIndex = 0;
	else if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[1], processId))
		portIndex = 1;
	else
		return 0;
	port = &gSharedFbManager.ports[portIndex];
	SHARED_FB_SELECT_PROCESS(port, processId, index, done);
	process = &port->processes[index];
	if (process) {
		do {
			previous = AtomicLoadReserved32(&process->state);
			if (previous == 4)
				return -1;
		} while (AtomicStoreReserved32(&process->state, 3));
		process->vsync = 0;
		if (previous == 2)
			sceKernelSetEventFlag(port->endEvent, 1u << index);
	}
done:
	return 0;
}

int sharedFbReleaseProcess(SceUID processId)
{
	struct SharedFbPort *port;
	struct SharedFbProcess *process;
	unsigned int portIndex, index, previous;
	int result;

	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		return result;
	if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[0], processId))
		portIndex = 0;
	else if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[1], processId))
		portIndex = 1;
	else
		goto done;
	port = &gSharedFbManager.ports[portIndex];
	SHARED_FB_SELECT_PROCESS(port, processId, index, done);
	process = &port->processes[index];
	if (!process)
		goto done;
	result = sceKernelFreeMemBlock(process->shareMemBlock);
	if (result < 0) {
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
		return result;
	}
	previous = __atomic_exchange_n(&process->state, 0, __ATOMIC_RELAXED);
	if (previous == 2 || previous == 4)
		sceKernelSetEventFlag(port->endEvent, 1u << index);
	memset(process, 0, sizeof(*process));
	port->processes[index].pid = -1;
	process->shareMemBlock = -1;
done:
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	return 0;
}

int sharedFbProcessKill(SceUID processId, ProcEventParam *param, void *common)
{
	(void)param;
	(void)common;
	return sharedFbReleaseProcess(processId);
}

int sharedFbProcessExit(SceUID processId, ProcEventParam *param, void *common)
{
	(void)param;
	(void)common;
	return sharedFbReleaseProcess(processId);
}

int sharedFbCancelProcessUpdate(SceUID processId)
{
	struct SharedFbPort *port;
	struct SharedFbProcess *process;
	unsigned int portIndex, index, previous;
	int result;

	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		return result;
	if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[0], processId))
		portIndex = 0;
	else if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[1], processId))
		portIndex = 1;
	else
		goto done;
	port = &gSharedFbManager.ports[portIndex];
	SHARED_FB_SELECT_PROCESS(port, processId, index, done);
	process = &port->processes[index];
	if (process) {
		previous = __atomic_exchange_n(&process->state, 0, __ATOMIC_RELAXED);
		if (previous == 2 || previous == 4)
			sceKernelSetEventFlag(port->endEvent, 1u << index);
	}
done:
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	return 0;
}

SceUID sharedFbGetRenderMemBlock(int *size)
{
	struct SharedFbPort *port;
	SceUID memBlock;
	int result, index;

	result = lockFastMutex(&gSharedFbManager.mutex);
	index = result;
	if (result)
		return result;
	if (gSharedFbManager.ports[0].index == 1 ||
	    (index = gSharedFbManager.ports[1].index) == 1) {
		port = &gSharedFbManager.ports[index];
		memBlock = port->memBlock;
		if (size)
			*size = port->info.size;
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
		return memBlock;
	}
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	return SCE_SHARED_FB_ERROR_INVALID_ID;
}

/*
 * May the calling process use a shared framebuffer: a system program, or a non-game program
 * that is a mini application.
 */
static inline int sharedFbCheckAccess(SceUID processId)
{
	SceKernelProcessInfo info;
	int systemProgram, nonGameProgram, result;

	systemProgram = sceSblACMgrIsSystemProgram(0);
	nonGameProgram = SceSblACMgrForDriver_6C5AB07F(processId);
	if (!(systemProgram | nonGameProgram))
		return SCE_ERROR_ERRNO_ENOSYS;
	if (nonGameProgram != 1)
		return 0;
	memset(&info, 0, sizeof(info));
	info.size = sizeof(info);
	result = sceKernelGetProcessInfo(processId, &info);
	if (result < 0)
		return result;
	if (info.type != PROCESS_TYPE_MINI_APP)
		return SCE_ERROR_ERRNO_ENOSYS;
	return 0;
}

SceUID _sceSharedFbOpen(int index, SceUInt32 sdkVersion)
{
	SceUInt32 syscallState = sceSyscallEnter();
	SceKernelAllocMemBlockKernelOpt opt;
	struct SharedFbPort *port;
	struct SharedFbProcess *process;
	SceUID processId, shareMemBlock;
	int result, portIndex, processIndex;

	/* SDK 1.00 up to this firmware's */
	if ((sdkVersion & 0xffff0000) - 0x01000000 >
	    (FW_SDK_VERSION & 0xffff0000) - 0x01000000 || index < 0) {
		result = SCE_SHARED_FB_ERROR_INVALID_ARGUMENT;
		goto done;
	}
	processId = sceKernelGetProcessId();
	result = sharedFbCheckAccess(processId);
	if (result)
		goto done;
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto done;
	if (index == gSharedFbManager.ports[0].index)
		portIndex = 0;
	else if (index == gSharedFbManager.ports[1].index)
		portIndex = 1;
	else {
		result = SCE_SHARED_FB_ERROR_INVALID_ID;
		goto unlock;
	}
	port = &gSharedFbManager.ports[portIndex];
	SHARED_FB_SELECT_FREE_PROCESS(port, processIndex, full);
	process = &port->processes[processIndex];
	*process = (struct SharedFbProcess){ .pid = processId, .state = 1 };
	memset(&opt, 0, sizeof(opt));
	opt.attr = ALLOC_ATTR_SHARE_PHYPAGE | SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_MIRROR_BLOCKID;
	opt.mirror_blockid = port->memBlock;
	opt.size = sizeof(opt);
	shareMemBlock = sceKernelAllocMemBlockForKernel("SceSharedFbShare",
					SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
					port->info.size, &opt);
	if (shareMemBlock < 0) {
		result = shareMemBlock;
		goto unlock;
	}
	process->shareMemBlock = shareMemBlock;
	result = scePUIDOpenByGUIDWithFlags(processId, port->memBlock, 2);
	goto unlock;
full:
	result = SCE_SHARED_FB_ERROR_TOO_MANY_CLIENTS;
unlock:
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
done:
	sceSyscallLeave(syscallState);
	return result;
}

int sceSharedFbClose(SceUID fbId)
{
	SceUInt32 syscallState = sceSyscallEnter();
	struct SharedFbPort *port;
	struct SharedFbProcess *process;
	SceUID processId, memBlock;
	unsigned int index, previous;
	int result, portIndex;

	processId = sceKernelGetProcessId();
	memBlock = scePUIDtoGUID(processId, fbId);
	result = memBlock;
	if (memBlock < 0)
		goto done;
	result = sharedFbCheckAccess(processId);
	if (result)
		goto done;
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto done;
	if (memBlock == gSharedFbManager.ports[0].memBlock)
		portIndex = 0;
	else if (memBlock == gSharedFbManager.ports[1].memBlock)
		portIndex = 1;
	else
		goto missing;
	port = &gSharedFbManager.ports[portIndex];
	SHARED_FB_SELECT_PROCESS(port, processId, index, missing);
	process = &port->processes[index];
	if (!process)
		goto missing;
	result = sceKernelFreeMemBlock(process->shareMemBlock);
	if (result < 0)
		goto unlock;
	previous = __atomic_exchange_n(&process->state, 0, __ATOMIC_RELAXED);
	if (previous == 2 || previous == 4)
		sceKernelSetEventFlag(port->endEvent, 1u << index);
	*process = (struct SharedFbProcess){ .pid = -1, .shareMemBlock = -1 };
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	result = scePUIDClose(processId, fbId);
	if (result >= 0)
		result = 0;
	goto done;
missing:
	result = SCE_SHARED_FB_ERROR_INVALID_ID;
unlock:
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
done:
	sceSyscallLeave(syscallState);
	return result;
}

int sceSharedFbBegin(SceUID fbId, SharedFbInfo *info)
{
	SceUInt32 syscallState = sceSyscallEnter();
	SharedFbInfo record;
	struct SharedFbPort *port;
	struct SharedFbProcess *process;
	SceUID processId, memBlock, beginEvent, endEvent;
	unsigned int index, pattern, expected;
	SceUInt32 timeout;
	signed char vsync;
	int result, portIndex, assigned;

	processId = sceKernelGetProcessId();
	memBlock = scePUIDtoGUID(processId, fbId);
	result = memBlock;
	if (memBlock < 0)
		goto done;
	result = sharedFbCheckAccess(processId);
	if (result)
		goto done;
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto done;
	result = sceKernelCopyFromUser(&record, info, sizeof(record));
	if (result)
		goto unlock;
	vsync = record.vsync;
	memset(&record, 0, sizeof(record));
	result = sceKernelCopyToUser(info, &record, sizeof(record));
	if (result)
		goto unlock;
	if (memBlock == gSharedFbManager.ports[0].memBlock)
		portIndex = 0;
	else if (memBlock == gSharedFbManager.ports[1].memBlock)
		portIndex = 1;
	else
		goto missing;
	port = &gSharedFbManager.ports[portIndex];
	SHARED_FB_SELECT_PROCESS(port, processId, index, missing);
	pattern = 1u << index;
	beginEvent = port->beginEvent;
	process = &port->processes[index];
	endEvent = port->endEvent;
	if (process->state == 3) {
		result = SCE_SHARED_FB_ERROR_INVALID_STATE;
		goto unlock;
	}
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	for (;;) {
		timeout = 160000;
		result = sceKernelWaitEventFlag(beginEvent, pattern, 4, NULL, &timeout);
		if (result != SCE_KERNEL_ERROR_WAIT_TIMEOUT)
			break;
		result = lockFastMutex(&gSharedFbManager.mutex);
		if (result)
			goto done;
		assigned = port->assignedPids[0] == processId ||
			   port->assignedPids[1] == processId ||
			   port->assignedPids[2] == processId ||
			   port->assignedPids[3] == processId ||
			   port->assignedPids[4] == processId ||
			   port->assignedPids[5] == processId ||
			   port->assignedPids[6] == processId ||
			   port->assignedPids[7] == processId;
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
		if (!assigned) {
			SceDebugForDriver_391B74B7("PID=%#x is running, but sharedfb is not assigned\n",
						   processId);
			result = SCE_SHARED_FB_ERROR_INVALID_STATE;
			goto done;
		}
	}
	if (result)
		goto done;
	if (SceSysrootForDriver_9AF075D4(processId)) {
		expected = 2;
		if (__atomic_compare_exchange_n(&process->state, &expected, 1, 0,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			sceKernelSetEventFlag(port->endEvent, pattern);
		result = SCE_SHARED_FB_ERROR_INVALID_STATE;
		goto done;
	}
	expected = 2;
	if (!__atomic_compare_exchange_n(&process->state, &expected, 4, 0,
					 __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
		SceSysrootForDriver_1B3FA457(processId);
		result = SCE_SHARED_FB_ERROR_INVALID_STATE;
		goto done;
	}
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (!result) {
		result = sceKernelCopyToUser(info, &port->info, sizeof(port->info));
		if (!result) {
			process->vsync = vsync;
			sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
			goto done;
		}
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	}
	process->state = 1;
	sceKernelSetEventFlag(endEvent, pattern);
	goto done;
missing:
	result = SCE_SHARED_FB_ERROR_INVALID_ID;
unlock:
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
done:
	sceSyscallLeave(syscallState);
	return result;
}

int sceSharedFbEnd(SceUID fbId)
{
	SceUInt32 syscallState = sceSyscallEnter();
	struct SharedFbPort *port;
	struct SharedFbProcess *process;
	SceUID processId, memBlock, endEvent;
	unsigned int index, pattern;
	int result, portIndex;

	processId = sceKernelGetProcessId();
	memBlock = scePUIDtoGUID(processId, fbId);
	result = memBlock;
	if (memBlock < 0)
		goto done;
	result = sharedFbCheckAccess(processId);
	if (result)
		goto done;
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto done;
	if (memBlock == gSharedFbManager.ports[0].memBlock)
		portIndex = 0;
	else if (memBlock == gSharedFbManager.ports[1].memBlock)
		portIndex = 1;
	else
		goto missing;
	port = &gSharedFbManager.ports[portIndex];
	SHARED_FB_SELECT_PROCESS(port, processId, index, missing);
	process = &port->processes[index];
	endEvent = port->endEvent;
	pattern = 1u << index;
	if (process->state != 4) {
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
		result = -1;
		goto done;
	}
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	process->state = 1;
	sceKernelSetEventFlag(endEvent, pattern);
	SceSysrootForDriver_1B3FA457(sceKernelGetProcessId());
	result = 0;
	goto done;
missing:
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	result = SCE_SHARED_FB_ERROR_INVALID_ID;
done:
	sceSyscallLeave(syscallState);
	return result;
}

#define SHARED_FB_INITIALIZE_PROCESS(port, index) \
	do { \
		(port)->processes[index].pid = -1; \
		(port)->processes[index].shareMemBlock = -1; \
		(port)->processes[index].state = 0; \
	} while (0)

SceUID sceSharedFbCreate(int index, const SceSharedFbCreate *param)
{
	SceUInt32 syscallState = sceSyscallEnter();
	SceSharedFbCreate create;
	struct SharedFbPort *port;
	void *base;
	SceUID memBlock, processId, beginEvent, endEvent;
	int result, portIndex;

	if (!sceSblACMgrIsSystemProgram(0)) {
		result = SCE_ERROR_ERRNO_ENOSYS;
		goto done;
	}
	if (index < 0) {
		result = SCE_SHARED_FB_ERROR_INVALID_ARGUMENT;
		goto done;
	}
	result = sceKernelCopyFromUser(&create, param, sizeof(create));
	if (result)
		goto done;
	memBlock = sceKernelAllocMemBlockForKernel("SceSharedFb",
					SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
					create.AllocMemSize, NULL);
	if (memBlock < 0) {
		result = memBlock;
		goto done;
	}
	base = NULL;
	result = sceKernelGetMemBlockBase(memBlock, &base);
	if (result)
		goto freeMemBlock;
	processId = sceKernelGetProcessId();
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto freeMemBlock;
	if (!gSharedFbManager.ports[0].memBlock)
		portIndex = 0;
	else if (!gSharedFbManager.ports[1].memBlock)
		portIndex = 1;
	else {
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
		result = SCE_SHARED_FB_ERROR_ALREADY_CREATED;
		goto freeMemBlock;
	}
	port = &gSharedFbManager.ports[portIndex];
	if (port == &gSharedFbManager.ports[0])
		port->memBlock = 0;
	else
		port->memBlock = -1;
	port->ownerPid = -1;
	port->beginEvent = -1;
	port->endEvent = -1;
	SHARED_FB_INITIALIZE_PROCESS(port, 0);
	SHARED_FB_INITIALIZE_PROCESS(port, 1);
	SHARED_FB_INITIALIZE_PROCESS(port, 2);
	SHARED_FB_INITIALIZE_PROCESS(port, 3);
	SHARED_FB_INITIALIZE_PROCESS(port, 4);
	SHARED_FB_INITIALIZE_PROCESS(port, 5);
	SHARED_FB_INITIALIZE_PROCESS(port, 6);
	SHARED_FB_INITIALIZE_PROCESS(port, 7);
	SHARED_FB_INITIALIZE_PROCESS(port, 8);
	SHARED_FB_INITIALIZE_PROCESS(port, 9);
	SHARED_FB_INITIALIZE_PROCESS(port, 10);
	SHARED_FB_INITIALIZE_PROCESS(port, 11);
	SHARED_FB_INITIALIZE_PROCESS(port, 12);
	SHARED_FB_INITIALIZE_PROCESS(port, 13);
	SHARED_FB_INITIALIZE_PROCESS(port, 14);
	SHARED_FB_INITIALIZE_PROCESS(port, 15);
	memset(port->assignedPids, -1, sizeof(port->assignedPids));
	memset(port->requestedPids, -1, sizeof(port->requestedPids));
	beginEvent = sceKernelCreateEventFlag("SceSharedFbBegin", 0x9000, 0, NULL);
	endEvent = sceKernelCreateEventFlag("SceSharedFbEnd", 0x9000, 0, NULL);
	port->index = index;
	port->beginEvent = beginEvent;
	port->endEvent = endEvent;
	port->ownerPid = processId;
	port->creationArgument = create.creationArgument;
	port->memBlock = memBlock;
	port->info.base = base;
	port->info.size = create.AllocMemSize;
	result = scePUIDOpenByGUID(processId, memBlock);
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	if (result >= 0)
		goto done;
	sceKernelDeleteEventFlag(beginEvent);
	sceKernelDeleteEventFlag(endEvent);
freeMemBlock:
	sceKernelFreeMemBlock(memBlock);
done:
	sceSyscallLeave(syscallState);
	return result;
}

int sceSharedFbDelete(SceUID fbId)
{
	SceUInt32 syscallState = sceSyscallEnter();
	struct SharedFbPort *port;
	SceUID processId, ownerPid, memBlock;
	int result, portIndex;

	processId = sceKernelGetProcessId();
	memBlock = scePUIDtoGUID(processId, fbId);
	result = memBlock;
	if (memBlock < 0)
		goto done;
	if (!sceSblACMgrIsSystemProgram(0)) {
		result = SCE_ERROR_ERRNO_ENOSYS;
		goto done;
	}
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto done;
	if (memBlock == gSharedFbManager.ports[0].memBlock)
		portIndex = 0;
	else if (memBlock == gSharedFbManager.ports[1].memBlock)
		portIndex = 1;
	else
		goto missing;
	port = &gSharedFbManager.ports[portIndex];
	ownerPid = port->ownerPid;
	if (ownerPid != processId)
		goto missing;
	sceKernelDeleteEventFlag(port->beginEvent);
	sceKernelDeleteEventFlag(port->endEvent);
	port->memBlock = port == &gSharedFbManager.ports[0] ? 0 : -1;
	port->ownerPid = -1;
	port->beginEvent = -1;
	port->endEvent = -1;
	SHARED_FB_INITIALIZE_PROCESS(port, 0);
	SHARED_FB_INITIALIZE_PROCESS(port, 1);
	SHARED_FB_INITIALIZE_PROCESS(port, 2);
	SHARED_FB_INITIALIZE_PROCESS(port, 3);
	SHARED_FB_INITIALIZE_PROCESS(port, 4);
	SHARED_FB_INITIALIZE_PROCESS(port, 5);
	SHARED_FB_INITIALIZE_PROCESS(port, 6);
	SHARED_FB_INITIALIZE_PROCESS(port, 7);
	SHARED_FB_INITIALIZE_PROCESS(port, 8);
	SHARED_FB_INITIALIZE_PROCESS(port, 9);
	SHARED_FB_INITIALIZE_PROCESS(port, 10);
	SHARED_FB_INITIALIZE_PROCESS(port, 11);
	SHARED_FB_INITIALIZE_PROCESS(port, 12);
	SHARED_FB_INITIALIZE_PROCESS(port, 13);
	SHARED_FB_INITIALIZE_PROCESS(port, 14);
	SHARED_FB_INITIALIZE_PROCESS(port, 15);
	memset(port->assignedPids, -1, sizeof(port->assignedPids));
	memset(port->requestedPids, -1, sizeof(port->requestedPids));
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	result = sceKernelFreeMemBlock(memBlock);
	if (result < 0)
		goto done;
	result = scePUIDClose(ownerPid, fbId);
	if (result >= 0)
		result = 0;
	goto done;
missing:
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	result = SCE_SHARED_FB_ERROR_INVALID_ID;
done:
	sceSyscallLeave(syscallState);
	return result;
}

int sceSharedFbUpdateProcessBegin(SceUID fbId, const void *info,
				unsigned int *processCount)
{
	SceUInt32 syscallState = sceSyscallEnter();
	struct SharedFbPort *port;
	SceUID memBlock, processId;
	SceUID firstPid, secondPid, thirdPid, fourthPid;
	unsigned int count, index;
	int result, portIndex;

	if (!sceSblACMgrIsSystemProgram(0)) {
		result = SCE_ERROR_ERRNO_ENOSYS;
		goto done;
	}
	gSharedFbManager.updateIndex = 0;
	gSharedFbManager.currentPort = NULL;
	if (!processCount) {
		result = SCE_SHARED_FB_ERROR_INVALID_ARGUMENT;
		goto done;
	}
	memBlock = scePUIDtoGUID(sceKernelGetProcessId(), fbId);
	result = memBlock;
	if (memBlock < 0)
		goto done;
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto done;
	if (memBlock == gSharedFbManager.ports[0].memBlock)
		portIndex = 0;
	else if (memBlock == gSharedFbManager.ports[1].memBlock)
		portIndex = 1;
	else {
		result = SCE_SHARED_FB_ERROR_INVALID_ID;
		goto unlock;
	}
	port = &gSharedFbManager.ports[portIndex];
	result = sceKernelCopyFromUser(port->info.update, info, 64);
	if (result)
		goto unlock;
	firstPid = port->requestedPids[0];
	secondPid = port->requestedPids[1];
	thirdPid = port->requestedPids[2];
	fourthPid = port->requestedPids[3];
	port->assignedPids[0] = firstPid;
	port->assignedPids[1] = secondPid;
	port->assignedPids[2] = thirdPid;
	port->assignedPids[3] = fourthPid;
	firstPid = port->requestedPids[4];
	secondPid = port->requestedPids[5];
	thirdPid = port->requestedPids[6];
	fourthPid = port->requestedPids[7];
	port->assignedPids[4] = firstPid;
	port->assignedPids[5] = secondPid;
	port->assignedPids[6] = thirdPid;
	port->assignedPids[7] = fourthPid;
	count = 0;
	for (index = 0; index != 8; ++index) {
		processId = port->assignedPids[index];
		if (SHARED_FB_PROCESS_MATCHES(port, processId, 0) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 1) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 2) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 3) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 4) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 5) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 6) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 7) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 8) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 9) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 10) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 11) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 12) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 13) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 14) ||
		    SHARED_FB_PROCESS_MATCHES(port, processId, 15))
			++count;
	}
	result = sceKernelCopyToUser(processCount, &count, sizeof(count));
	if (!result)
		gSharedFbManager.currentPort = port;
unlock:
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
done:
	sceSyscallLeave(syscallState);
	return result;
}

int sceSharedFbUpdateProcess(void)
{
	SceUInt32 syscallState = sceSyscallEnter();
	struct SharedFbPort *port;
	struct SharedFbProcess *process;
	SceUID processId, beginEvent, endEvent;
	unsigned int index, previous, pattern, timeout, *timeoutPtr;
	unsigned int retryCount;
	int result, enabled, vsync;

	if (!sceSblACMgrIsSystemProgram(0)) {
		result = SCE_ERROR_ERRNO_ENOSYS;
		goto done;
	}
	if (gSharedFbManager.updateIndex == 16) {
		result = SCE_SHARED_FB_ERROR_UPDATE_DONE;
		goto done;
	}
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto done;
	port = gSharedFbManager.currentPort;
	processId = port->updatePids[gSharedFbManager.updateIndex];
	SHARED_FB_SELECT_PROCESS(port, processId, index, missing);
	process = &port->processes[index];
	beginEvent = port->beginEvent;
	endEvent = port->endEvent;
	vsync = (unsigned char)process->vsync;
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	do {
		previous = AtomicLoadReserved32(&process->state);
		if (previous != 1) {
			++gSharedFbManager.updateIndex;
			result = SCE_SHARED_FB_ERROR_INVALID_STATE;
			goto done;
		}
	} while (AtomicStoreReserved32(&process->state, 2));
	pattern = 1U << index;
	retryCount = 0;
	sceKernelSetEventFlag(beginEvent, pattern);
	timeout = 20000000;
	timeoutPtr = &timeout;
	for (;;) {
		result = sceKernelWaitEventFlag(endEvent, pattern, 4, NULL, timeoutPtr);
		if (result != SCE_KERNEL_ERROR_WAIT_TIMEOUT)
			break;
		if (_sceAppMgrIsExistAbortedAppOrDebugSuspendedApp()) {
			timeout = 20000000;
			continue;
		}
		SCE_DBG_PRINTF(0, 1772, "[SceSharedFb] Timeout pid=%#x\n", processId);
		if (SceSblACMgrForDriver_E87D1777() &&
		    (sceRegMgrGetKeyInt("/DEVENV/TOOL", "enable_sharedfb_timeout",
					 &enabled) || !enabled)) {
			timeoutPtr = NULL;
			continue;
		}
		if (!appmgrAbortProcess(processId))
			continue;
		if (lockFastMutex(&gSharedFbManager.mutex))
			goto retry;
		SHARED_FB_SELECT_PROCESS(port, processId, index, retryUnlock);
		process = &port->processes[index];
		process->vsync = 0;
		do {
			previous = AtomicLoadReserved32(&process->state);
		} while (AtomicStoreReserved32(&process->state, 0));
		if (previous == 4 || previous == 2) {
			sceKernelSetEventFlag(port->endEvent, 1U << index);
			if (previous == 4)
				SceSysrootForDriver_1B3FA457(processId);
		}
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
		sceKernelKillProcess(processId, 0);
		continue;
retryUnlock:
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
retry:
		if (++retryCount != 1)
			sceKernelSetEventFlag(beginEvent, pattern);
	}
	if (result) {
		lockFastMutex(&gSharedFbManager.mutex);
		++gSharedFbManager.updateIndex;
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
		goto done;
	}
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto done;
	++gSharedFbManager.updateIndex;
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	result = vsync != 0;
	goto done;
missing:
	++gSharedFbManager.updateIndex;
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	result = SCE_SHARED_FB_ERROR_INVALID_ID;
done:
	sceSyscallLeave(syscallState);
	return result;
}

int sceSharedFbUpdateProcessEnd(void)
{
	SceUInt32 syscallState = sceSyscallEnter();
	struct SharedFbPort *port;
	SceUID event, processId;
	unsigned int index;
	int result;

	if (!sceSblACMgrIsSystemProgram(0)) {
		sceSyscallLeave(syscallState);
		return SCE_ERROR_ERRNO_ENOSYS;
	}
	port = gSharedFbManager.currentPort;
	result = lockFastMutex(&gSharedFbManager.mutex);
	SCE_DBG_ASSERT(result == 0, 1847);
	(void)result;
	event = port->beginEvent;
	for (index = 0; index != 16; ++index) {
		processId = port->processes[index].pid;
		if (processId != -1 && processId != port->assignedPids[0] &&
		    processId != port->assignedPids[1] &&
		    processId != port->assignedPids[2] &&
		    processId != port->assignedPids[3] &&
		    processId != port->assignedPids[4] &&
		    processId != port->assignedPids[5] &&
		    processId != port->assignedPids[6] &&
		    processId != port->assignedPids[7])
			sceKernelSetEventFlag(event, 1U << index);
	}
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	sceKernelClearEventFlag(event, 0);
	sceSyscallLeave(syscallState);
	return 0;
}

int sceSharedFbGetInfo(SceUID fbId, SharedFbInfo *info)
{
	SceUInt32 syscallState = sceSyscallEnter();
	SceUID processId, memBlock;
	int result, portIndex;

	processId = sceKernelGetProcessId();
	memBlock = scePUIDtoGUID(processId, fbId);
	result = memBlock;
	if (memBlock < 0)
		goto done;
	result = sharedFbCheckAccess(processId);
	if (result)
		goto done;
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto done;
	if (memBlock == gSharedFbManager.ports[0].memBlock)
		portIndex = 0;
	else if (memBlock == gSharedFbManager.ports[1].memBlock)
		portIndex = 1;
	else {
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
		result = SCE_SHARED_FB_ERROR_INVALID_ID;
		goto done;
	}
	result = sceKernelCopyToUser(info, &gSharedFbManager.ports[portIndex].info,
				     sizeof(SharedFbInfo));
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
done:
	sceSyscallLeave(syscallState);
	return result;
}

int sceSharedFbGetShellRenderPort(void)
{
	SceUInt32 syscallState = sceSyscallEnter();
	int permission, result;

	if (sceSblACMgrIsSystemProgram(0)) {
		permission = sceKernelSetThreadAccessLevel(128);
		result = lockFastMutex(&gSharedFbManager.mutex);
		if (result) {
			sceKernelSetThreadAccessLevel(permission);
			sceSyscallLeave(syscallState);
			return result;
		} else {
			int port = gSharedFbManager.shellRenderPort;

			sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
			result = port;
		}
		sceKernelSetThreadAccessLevel(permission);
		sceSyscallLeave(syscallState);
	} else {
		sceSyscallLeave(syscallState);
		return SCE_ERROR_ERRNO_ENOSYS;
	}
	return result;
}

int sceSharedFbGetRenderingInfo(SceUID processId)
{
	SceUInt32 syscallState = sceSyscallEnter();
	struct SharedFbPort *port;
	struct SharedFbProcess *process;
	unsigned int portIndex, index;
	int result;

	if (!sceSblACMgrIsSystemProgram(0)) {
		result = SCE_ERROR_ERRNO_ENOSYS;
		goto done;
	}
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result)
		goto done;
	if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[0], processId))
		portIndex = 0;
	else if (SHARED_FB_CONTAINS_PID(&gSharedFbManager.ports[1], processId))
		portIndex = 1;
	else
		goto missing;
	port = &gSharedFbManager.ports[portIndex];
	SHARED_FB_SELECT_PROCESS(port, processId, index, missing);
	process = &port->processes[index];
	if (!process)
		goto missing;
	result = process->vsync ? 0 : SCE_SHARED_FB_ERROR_NOT_RENDERING;
	goto unlock;
missing:
	result = SCE_SHARED_FB_ERROR_INVALID_ID;
unlock:
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
done:
	sceSyscallLeave(syscallState);
	return result;
}

int sharedFbInitialize(void)
{
	int result;

	memset(&gSharedFbManager, 0, sizeof(gSharedFbManager));
	gSharedFbManager.ports[0].index = -1;
	gSharedFbManager.ports[1].index = -1;
	result = sceKernelInitializeFastMutex(&gSharedFbManager.mutex,
					     "SceSharedFb", 2, NULL);
	if (result) {
		sceKernelFinalizeFastMutex(&gSharedFbManager.mutex);
		return result;
	}
	sceKernelRegisterProcEventHandler("SceSharedFb", &gSharedFbProcessHandler, NULL);
	return 0;
}

int sharedFbGetMemBlockByIndex(int index, SceUID *memBlock)
{
	SceUInt32 syscallState = sceSyscallEnter();
	int result, portIndex;

	if (!memBlock) {
		sceSyscallLeave(syscallState);
		return SCE_SHARED_FB_ERROR_INVALID_ARGUMENT;
	}
	*memBlock = -1;
	result = lockFastMutex(&gSharedFbManager.mutex);
	portIndex = result;
	if (result) {
		sceSyscallLeave(syscallState);
		return result;
	}
	if (index != gSharedFbManager.ports[0].index) {
		if (index != gSharedFbManager.ports[1].index) {
			sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
			sceSyscallLeave(syscallState);
			return SCE_SHARED_FB_ERROR_INVALID_ID;
		}
		portIndex = 1;
	}
	*memBlock = gSharedFbManager.ports[portIndex].memBlock;
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	sceSyscallLeave(syscallState);
	return 0;
}

int sharedFbSetRequestedPids(SceUID memBlock, const SceUID pids[8])
{
	SceUInt32 syscallState = sceSyscallEnter();
	struct SharedFbPort *port;
	SceUID firstPid, secondPid, thirdPid, fourthPid;
	int result, portIndex;

	result = lockFastMutex(&gSharedFbManager.mutex);
	if (result) {
		sceSyscallLeave(syscallState);
		return result;
	}
	if (memBlock == gSharedFbManager.ports[0].memBlock)
		portIndex = 0;
	else if (memBlock == gSharedFbManager.ports[1].memBlock)
		portIndex = 1;
	else {
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
		sceSyscallLeave(syscallState);
		return SCE_SHARED_FB_ERROR_INVALID_ID;
	}
	port = &gSharedFbManager.ports[portIndex];
	firstPid = pids[0];
	secondPid = pids[1];
	thirdPid = pids[2];
	fourthPid = pids[3];
	port->requestedPids[0] = firstPid;
	port->requestedPids[1] = secondPid;
	port->requestedPids[2] = thirdPid;
	port->requestedPids[3] = fourthPid;
	firstPid = pids[4];
	secondPid = pids[5];
	thirdPid = pids[6];
	fourthPid = pids[7];
	port->requestedPids[4] = firstPid;
	port->requestedPids[5] = secondPid;
	port->requestedPids[6] = thirdPid;
	port->requestedPids[7] = fourthPid;
	sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
	sceSyscallLeave(syscallState);
	return 0;
}

int sharedFbSetShellRenderPort(unsigned int port)
{
	int result;

	if (port > 1)
		return SCE_SHARED_FB_ERROR_INVALID_ARGUMENT;
	result = lockFastMutex(&gSharedFbManager.mutex);
	if (!result) {
		gSharedFbManager.shellRenderPort = port;
		sceKernelUnlockFastMutex(&gSharedFbManager.mutex);
		return 0;
	}
	return result;
}
