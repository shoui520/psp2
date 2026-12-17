#pragma once

#include <scetypes.h>

extern "C" {
int emailGetDeviceSpace(const char *dev, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize);
int emailGetFreeSpace(const char *dev, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize);
}
