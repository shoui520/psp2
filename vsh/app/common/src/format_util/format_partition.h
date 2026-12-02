/*
 * Reusable VSH user-mode storage partition formatting helpers
 * (shared by auth_reset_plugin, safemode, settings, etc.).
 */
#ifndef VSH_APP_COMMON_FORMAT_UTIL_FORMAT_PARTITION_H
#define VSH_APP_COMMON_FORMAT_UTIL_FORMAT_PARTITION_H

#include <stdint.h>
#include <scetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

int vshFormatDevice(const char *deviceName, uint8_t fsType, uint32_t clusterSize,
		    uint32_t reservedClusterSize, uint64_t volumeSize);
SceUID vshOpenPartitionDevice(uint8_t partitionCode, uint8_t active);
int vshFormatPartition(int partitionCode, int externalMediaMode);

#ifdef __cplusplus
}
#endif

#endif /* VSH_APP_COMMON_FORMAT_UTIL_FORMAT_PARTITION_H */
