#include <kernel/iofilemgr_driver.h>
#include "update_internal.h"

SceUID StorageUtileGetPartitionFd(uint32_t partition, uint8_t active)
{
	char path[64];
	int result;

	result = StorageUtilGetPartitionPath(partition, active, path, sizeof(path));
	if (!result)
		result = sceIoOpen(path, 0x4000003, 0);
	return result;
}
