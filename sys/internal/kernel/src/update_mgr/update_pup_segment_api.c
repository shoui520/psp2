#include <kernel/sysmem/cpu.h>
#include <kernel/sysmem/sysmem.h>
#include "update_internal.h"
#include <kernel/acmgr.h>
#include <kernel/syscall.h>

int sceSblUsVerifyPupSegmentForUser(const char *path, uint64_t segment_index)
{
	char buffer[1024];
	unsigned int state;
	int result;

	if (!SceSblACMgrForKernel_sceSblACMgrIsSystemProgram(0))
		return SCE_SBL_US_ERROR_PERMISSION_DENIED;
	state = sceSyscallEnter();
	result = sceKernelStrncpyFromUser(buffer, path, sizeof(buffer));
	if (result >= 0 && result != 1024)
		result = sceSblUsVerifyPupSegment(buffer, segment_index);
	else
		result = SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	sceSyscallLeave(state);
	return result;
}
