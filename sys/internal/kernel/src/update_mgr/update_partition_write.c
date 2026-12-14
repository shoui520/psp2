#include <kernel/sysmem/sysmem.h>
#include <kernel/update_mgr.h>
#include <kernel/iofilemgr_driver.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/threadmgr_driver.h>
#include "update_objects.h"

int UpdateUtilWritePartition(const void *buffer, uint64_t size, uint64_t offset,
		const SceMbr *mbr, uint8_t partition,
		int nodeType, UpdateUtilNodeStatus *status)
{
	SceUID heapId = updateHeapId, fd;
	const uint8_t *cursor = buffer;
	SceAllocOpt option;
	void *readBuffer;
	char path[64];
	uint64_t remaining;
	int64_t fileSize;
	SceSize chunk, rounded;
	int permission, result, written;
	unsigned int error;

	permission = sceKernelSetThreadAccessLevel(128);
	if (permission < 0)
		return permission;
	if (!size || !buffer || !mbr) {
		sceKernelSetThreadAccessLevel(permission);
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	}
	result = StorageUtilGetPartitionPath(partition, 0, path, sizeof(path));
	if (result) {
		updateLastResult = partition | 0x0d010002;
		return result;
	}
	fd = StorageUtileGetPartitionFd(partition, 0);
	if (fd < 0) {
		result = SCE_SBL_US_ERROR_IO;
		goto restorePermission;
	}
	fileSize = sceIoLseek(fd, 0, SCE_SEEK_END);
	if (fileSize < 0) {
		updateLastResult = partition | 0x0d010003;
		result = SCE_SBL_US_ERROR_IO;
		goto close;
	}
	option.mmapKind = 0;
	option.mmapBase = NULL;
	option.mmapSize = 0;
	option.size = sizeof(option);
	option.align = 4096;
	readBuffer = sceKernelAllocHeapMemoryWithOption(heapId, 0x40000, &option);
	if (!readBuffer) {
		result = SCE_SBL_US_ERROR_NO_MEMORY;
		goto close;
	}
	if ((uint64_t)fileSize < size) {
		result = SCE_SBL_US_ERROR_INVALID_ARGUMENT;
		goto free;
	}
	remaining = size;
	do {
		if (remaining > 0x40000) {
			chunk = 0x40000;
			rounded = 512;
		} else {
			chunk = remaining;
			rounded = (chunk + 511) >> 9;
		}
		if (sceIoLseek(fd, offset, SCE_SEEK_SET) < 0) {
			error = partition | 3;
			goto ioError;
		}
		rounded <<= 9;
		written = sceIoWrite(fd, cursor, rounded);
		if (written != rounded) {
			error = partition | 5;
			goto ioError;
		}
		sceIoSync(path, 0);
		memset(readBuffer, 255, 0x40000);
		if (sceIoLseek(fd, offset, SCE_SEEK_SET) < 0) {
			error = partition | 3;
			goto ioError;
		}
		if (sceIoRead(fd, readBuffer, written) != written) {
			error = partition | 4;
			goto ioError;
		}
		if (timingsafe_memcmp(cursor, readBuffer, written)) {
			error = partition | 6;
			goto ioError;
		}
		if (status) {
			uint32_t ratio;

			status->progress = 3;
			ratio = remaining / size;
			status->seq_no++;
			status->written_rates = 100 - 100 * ratio;
			UpdateUtilUpdateNodeStatus(nodeType, status);
		}
		remaining -= chunk;
		cursor += chunk;
		offset += rounded;
	} while (remaining);
	result = 0;
	goto free;

ioError:
	result = SCE_SBL_US_ERROR_IO;
	updateLastResult = error | 0x0d010000;
free:
	sceKernelFreeHeapMemory(heapId, readBuffer);
close:
	sceIoClose(fd);
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	return result;
}
