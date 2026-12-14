/* PocketStation title syscall; source filename inferred. */

#include <scetypes.h>
#include <kernel/acmgr.h>
#include <kernel/syscall.h>
#include <kernel/sysmem/sysmem.h>
#include <driver/compat.h>
#include "compat_internal.h"
#include <sceerror.h>

int sceCompatIsPocketStationTitle(const char *titleId)
{
	signed char localTitleId[10];
	SceUInt32 syscall;
	int result;

	syscall = sceSyscallEnter();
	if (sceSblACMgrIsSystemProgram(0) == 1) {
		result = sceKernelCopyFromUser(localTitleId, titleId,
			sizeof(localTitleId));
		if (result >= 0) {
			if (localTitleId[9] != 0)
				return SCE_ERROR_ERRNO_EINVAL;
			result = compatIsPocketStationTitle(localTitleId);
		}
		sceSyscallLeave(syscall);
		return result;
	}
	sceSyscallLeave(syscall);
	return SCE_ERROR_ERRNO_ENOSYS;
}
