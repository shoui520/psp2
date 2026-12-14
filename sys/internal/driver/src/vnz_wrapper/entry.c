/* CodecEngineWrapper process event dispatch (Sony entry.c). */
#include <kernel/sysmem/debug.h>
#include <kernel/processmgr_driver.h>
#include <kernel/modulemgr_driver.h>
#include <kernel/sysmem/procevent.h>
#include <kernel/sysmem/suspend.h>
#include <kernel/threadmgr_driver.h>
#include <driver/pervasive.h>
#include "venezia_internal.h"

int _veneziaWrapperModuleProcessExit(SceUID pid, ProcEventParam *param, void *common)
{
	CodecEngineProcExitHandler *handlers = getProcExitHandlers();
	int status = 0, codecStatus, hwdStatus, veneziaStatus;
	unsigned int i;
	SceUInt32 type;

#if FW_DEBUG
	sceKernelAssert(handlers != NULL, SCE_DBGINFO(334), __builtin_return_address(0));
#endif
	for (i = 0; i != 4; i++) {
		if (handlers[i] != NULL) {
			int ret = handlers[i](pid, param, common);

			if (ret < 0)
				status = ret;
		}
	}
	type = param->type;
	codecStatus = _sceCodecEngineProcessExitEntry(pid, type);
	hwdStatus = releaseVeneziaVipProcessStorage(pid, type);
	if (hwdStatus >= 0)
		hwdStatus = codecStatus < 0 ? codecStatus : 0;
	veneziaStatus = _sceVeneziaProcessExitEntry(pid, type);
	if (veneziaStatus < 0)
		return veneziaStatus;
	return hwdStatus != 0 ? hwdStatus : status;
}

/* name unknown: the registered process-create callback. */
int codecEngineProcessCreateHandler(SceUID pid, ProcEventCreateParam *param, void *common)
{
	SceUInt32 type = param->type;
	int ret;

	ret = _sceVeneziaProcessCreateEntryInternal2(pid, type);
	if (ret < 0)
		return ret;
	ret = _sceHwd0ProcessCreateEntry(pid, type);
	if (ret < 0)
		return ret;
	return _sceCodecEngineProcessCreateEntry(pid, type);
}

/* name unknown: system suspend/resume event callback. */
unsigned int codecEngineSystemEventHandler(int phase, unsigned int event)
{
	int ret;

	switch (phase) {
	case 0:
		switch (event) {
		case 0x200:
			return _sceVeneziaStartSystemSuspend();
		case 0x401:
			_sceVeneziaPrintBlockingCalls(0);
			return 0;
		case 0x402:
			return _sceVeneziaIsSystemSuspended() ? 0 : -1;
		case 0x400e:
			ret = suspendSystem();
			if (ret < 0)
				return ret;
			return ScePervasiveForDriver_E0711D42();
		}
		break;
	case 1:
		switch (event) {
		case 0x1000e:
			ret = ScePervasiveForDriver_D58E3A30();
			if (ret < 0)
				return ret;
			ret = _sceVeneziaSystemResumePhase0();
			if (ret < 0)
				return ret;
			return resumeHwd();
		case 0x100000:
			return resumeSystem();
		}
		break;
	}
	return 0;
}

/* name unknown: boot thread entry. */
int codecEngineStartPhase2(void *arg)
{
	int ret = ScePervasiveForDriver_D58E3A30();

	if (ret < 0)
		return ret;
	ret = _sceVeneziaStartEntryPhase2();
	if (ret < 0)
		return ret;
	return initializeVeneziaVipProcesses();
}

/* name unknown: registered process-start callback. */
int codecEngineProcessResumeHandler(SceUID pid, unsigned int event)
{
	int ret;

	if (event != 0x10000)
		return 0;
	ret = _sceCodecEngineProcessResume(pid);
	if (ret < 0)
		return ret;
	ret = _sceVeneziaProcessResume(pid);
	if (ret < 0)
		return ret;
	return _sceHwd0ProcessResume(pid);
}

/* name unknown: registered process-stop callback. */
int codecEngineProcessSuspendHandler(SceUID pid, unsigned int event)
{
	int ret;

	switch (event) {
	case 0x10f:
		ret = _sceVeneziaStartProcessSuspend(pid);
		if (ret < 0)
			return ret;
		return _sceHwd0StartProcessSuspend(pid);
	case 0x201:
		_sceVeneziaPrintBlockingCalls(pid);
		return 0;
	case 0x202:
		if (!sceCodecEngineDsp0IsProcessSuspended(pid))
			return -1;
		return isHwdProcessSuspended(pid) ? 0 : -1;
	case 0x800:
		ret = _sceVeneziaProcessSuspendPhase0(pid);
		if (ret < 0)
			return ret;
		return _sceCodecEngineProcessSuspendPhase0(pid);
	}
	return 0;
}

int _veneziaWrapperModuleProcessKill(SceUID pid, ProcEventParam *param, void *common)
{
	CodecEngineProcExitHandler *handlers = getProcKillHandlers();
	int status = 0, codecStatus, hwdStatus, veneziaStatus;
	unsigned int i;
	SceUInt32 type;

#if FW_DEBUG
	sceKernelAssert(handlers != NULL, SCE_DBGINFO(366), __builtin_return_address(0));
#endif
	for (i = 0; i != 4; i++) {
		if (handlers[i] != NULL) {
			int ret = handlers[i](pid, param, common);

			if (ret < 0)
				status = ret;
		}
	}
	type = param->type;
	codecStatus = _sceCodecEngineProcessExitEntry(pid, type);
	hwdStatus = releaseVeneziaVipProcessStorage(pid, type);
	if (hwdStatus >= 0)
		hwdStatus = codecStatus < 0 ? codecStatus : 0;
	if (hwdStatus)
		status = hwdStatus;
	veneziaStatus = _sceVeneziaProcessExitEntry(pid, type);
	if (veneziaStatus < 0)
		return veneziaStatus;
	return status;
}

const SceKernelProcEventHandler codecEngineProcessEvents = {
	.size = sizeof(SceKernelProcEventHandler),
	.create = codecEngineProcessCreateHandler,
	.exit = _veneziaWrapperModuleProcessExit,
	.kill = _veneziaWrapperModuleProcessKill,
	.suspend = (ProcEventPhaseHandler)codecEngineProcessSuspendHandler,
	.resume = (ProcEventPhaseHandler)codecEngineProcessResumeHandler,
};
