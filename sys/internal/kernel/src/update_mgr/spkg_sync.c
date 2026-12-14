#include <kernel/iofilemgr_driver.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/threadmgr_driver.h>
#include "update_internal.h"
#include "spkg.h"

int SpkgUtilUpdateSpackageSync(SceUID fd, const SceMbr *mbr, int nodeType,
		int packageType, const PupSegment *segment, int flags)
{
	void *buffer = NULL;
	uint32_t requestId = 0, seq_no = 0, nodeResult = 0;
	uint32_t progress = 0, written_rates = 0;
	int result, size;

	if ((fd < 0) | !mbr)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (!segment || segment->size > 0x18000000 || segment->offset > 0x18000000)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	result = UpdateUtilAllocateBuffer(segment->size, &buffer, sceKernelGetProcessId());
	if (result)
		goto release;
	if (sceIoLseek(fd, segment->offset, 0) < 0) {
		result = SCE_SBL_US_ERROR_IO;
		goto release;
	}
	size = sceIoRead(fd, buffer, segment->size);
	if ((uint32_t)size != (uint32_t)segment->size) {
		result = SCE_SBL_US_ERROR_IO;
		goto release;
	}
	sceKernelDcacheCleanRange(buffer, (size + 63) & ~63);
	result = SpkgUtilSpackageTopHalf(1, packageType, buffer,
			segment->size, flags, &requestId);
	if (result)
		goto release;
	for (;;) {
		result = SpkgUtilGetStatus(1, requestId, &seq_no, &nodeResult,
				&progress, &written_rates);
		if (result)
			break;
		if (progress == 5) {
			result = nodeResult;
			break;
		}
		sceKernelDelayThread(100000);
	}
release:
	if (buffer)
		UpdateUtilReleaseBuffer(buffer, sceKernelGetProcessId());
	return result;
}
