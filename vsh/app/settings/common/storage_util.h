/*
 * SceSettings storage device probe helpers (0x8115b35a..0x8115b420 CEX).
 */
#ifndef SETTINGS_COMMON_STORAGE_UTIL_H
#define SETTINGS_COMMON_STORAGE_UTIL_H

#include <scetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

SceInt32 vshCheckMemoryCard(SceInt32 mode);
SceOff vshGetStorageDeviceSize(const char *devicePath);
SceInt32 vshGetVolumeSize(const char *devicePath, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize);

#ifdef __cplusplus
}
#endif

#endif /* SETTINGS_COMMON_STORAGE_UTIL_H */
