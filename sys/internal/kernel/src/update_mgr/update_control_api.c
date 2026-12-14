#include <kernel/sysmem/cpu.h>
#include <kernel/sysmem/sysmem.h>
#include "update_internal.h"
#include <kernel/acmgr.h>
#include <kernel/syscall.h>

int sceSblUsGetUpdateModeForUser(SceUpdateMode *output)
{
	SceUpdateMode mode = 0;
	unsigned int state;
	int result;

	if (!SceSblACMgrForKernel_sceSblACMgrIsSystemProgram(0))
		return SCE_SBL_US_ERROR_PERMISSION_DENIED;
	state = sceSyscallEnter();
	result = SpkgUtilGetUpdateMode(&mode);
	if (result == 0)
		result = sceKernelCopyToUser(output, &mode, sizeof(mode));
	sceSyscallLeave(state);
	return result;
}

int sceSblUsSetUpdateModeForUser(SceUpdateMode mode)
{
	unsigned int state;
	int result;

	if (!SceSblACMgrForKernel_sceSblACMgrIsSystemProgram(0))
		return SCE_SBL_US_ERROR_PERMISSION_DENIED;
	state = sceSyscallEnter();
	result = SpkgUtilSetUpdateMode(mode);
	sceSyscallLeave(state);
	return result;
}

int sceSblUsCheckSystemIntegrityForUser(void)
{
	unsigned int state;

	if (!SceSblACMgrForKernel_sceSblACMgrIsSystemProgram(0))
		return SCE_SBL_US_ERROR_PERMISSION_DENIED;
	state = sceSyscallEnter();
	sceSyscallLeave(state);
	return 0;
}

int sceSblUsPowerControlForUser(int operation, int flags)
{
	unsigned int state;
	int result;

	if (!SceSblACMgrForKernel_sceSblACMgrIsSystemProgram(0))
		return SCE_SBL_US_ERROR_PERMISSION_DENIED;
	state = sceSyscallEnter();
	result = SpkgUtilPowerControl(operation, flags);
	sceSyscallLeave(state);
	return result;
}

int sceSblUsGetApplicableVersionForUser(int type, UpdateApplicableVersion *output)
{
	UpdateApplicableVersion info;
	unsigned int state;
	int result;

	if (!SceSblACMgrForKernel_sceSblACMgrIsSystemProgram(0))
		return SCE_SBL_US_ERROR_PERMISSION_DENIED;
	state = sceSyscallEnter();
	result = SpkgInfoUtilGetApplicableVersion(type, &info);
	if (result == 0)
		result = sceKernelCopyToUser(output, &info, sizeof(info));
	sceSyscallLeave(state);
	return result;
}
