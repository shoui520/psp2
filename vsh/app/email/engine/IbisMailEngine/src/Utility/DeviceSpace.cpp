#include "DeviceSpace.h"
#include <stddef.h>
extern "C" {
#include <kernel/iofilemgr.h>
#include <libkernel/libkernel.h>
}

extern "C" __attribute__((noinline)) int emailGetDeviceSpace(const char *dev, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize)
{
	SceUInt32 devInfo[6];
	sceClibMemset(devInfo, 0, sizeof(devInfo));
	int ret = sceIoDevctl(dev, 0x3001, NULL, 0, devInfo, sizeof(devInfo));
	if (ret == 0) {
		*outMaxSize = ((SceUInt64)devInfo[1] << 32) | devInfo[0];
		*outFreeSize = ((SceUInt64)devInfo[3] << 32) | devInfo[2];
		return 0;
	}
	return ret;
}

extern "C" int emailGetFreeSpace(const char *dev, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize)
{
	if (!dev || !outMaxSize || !outFreeSize)
		return (int)0x80106A03;
	return emailGetDeviceSpace(dev, outMaxSize, outFreeSize);
}
