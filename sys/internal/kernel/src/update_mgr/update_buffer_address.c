#include <threadmgr/threadmgr.h>
#include <update_mgr/update_mgr.h>
#include <threadmgr/fast_mutex_object.h>
#include "update_objects.h"

int UpdateUtilKA2UA(const void *kernelBuffer, SceUID pid, void **userBuffer)
{
	UpdateUtilBufferEntry *entry;
	int result, index;

	if (!userBuffer || !kernelBuffer || pid <= 0)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	result = lockFastMutex((SceKernelFastMutex *)&updateTableMutex);
	if (result)
		return result;
	for (index = 0; index < 4; index++) {
		entry = &updateBufferTable[index];
		if (entry->kernelBuffer == kernelBuffer && entry->pid == pid && entry->allocated == 1)
			break;
	}
	if (index == 4) {
		result = SCE_SBL_US_ERROR_NOT_FOUND;
	} else {
		*userBuffer = updateBufferTable[index].userBuffer;
		result = 0;
	}
	sceKernelUnlockFastMutex((SceKernelFastMutex *)&updateTableMutex);
	return result;
}

int UpdateUtilUA2KA(const void *userBuffer, SceUID pid, void **kernelBuffer)
{
	UpdateUtilBufferEntry *entry;
	int result, index;

	if (!userBuffer || !kernelBuffer || pid <= 0)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	result = lockFastMutex((SceKernelFastMutex *)&updateTableMutex);
	if (result)
		return result;
	for (index = 0; index < 4; index++) {
		entry = &updateBufferTable[index];
		if (entry->userBuffer == userBuffer && entry->pid == pid && entry->allocated == 1)
			break;
	}
	if (index == 4) {
		result = SCE_SBL_US_ERROR_NOT_FOUND;
	} else {
		*kernelBuffer = updateBufferTable[index].kernelBuffer;
		result = 0;
	}
	sceKernelUnlockFastMutex((SceKernelFastMutex *)&updateTableMutex);
	return result;
}
