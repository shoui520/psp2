#include <sysmem/cpu.h>
#include <sysmem/sysmem.h>
#include "update_internal.h"
#include <acmgr/acmgr.h>
#include <intrmgr/syscall.h>

int sceSblUsVerifyPupSegmentByIdForUser(const char *path, uint64_t seg_id)
{
	char buffer[1024];
	unsigned int state;
	int result;

	if (!SceSblACMgrForKernel_sceSblACMgrIsSystemProgram(0))
		return SCE_SBL_US_ERROR_PERMISSION_DENIED;
	state = sceSyscallEnter();
	result = sceKernelStrncpyFromUser(buffer, path, sizeof(buffer));
	if (result >= 0 && result != 1024)
		result = sceSblUsVerifyPupSegmentById(buffer, seg_id);
	else
		result = SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	sceSyscallLeave(state);
	return result;
}
