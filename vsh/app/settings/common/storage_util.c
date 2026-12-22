/*
 * SceSettings storage device probe helpers (0x8115b35a..0x8115b420 CEX).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <libkernel/libkernel.h>
#include <vshbridge.h>
#include "storage_util.h"

SceInt32 vshCheckMemoryCard(SceInt32 mode)
{
	const char *dev = NULL;
	SceUID fd;
	uint8_t nvs;

	if (mode == 0) {
		nvs = 0xFF;
		if ((SceInt32)vshSblSsGetNvsData(5, &nvs, 1) < 0 || (nvs & 1) != 0)
			dev = "sdstor0:xmc-lp-ign-entire";
		else
			dev = "sdstor0:int-lp-ign-userext";
	} else if (mode == 1) {
		dev = "sdstor0:int-lp-ign-userext";
	} else if (mode == 2) {
		dev = "sdstor0:xmc-lp-ign-entire";
	}

	fd = sceIoOpen(dev, SCE_O_RDONLY, 0);
	if (fd < 0)
		return fd;

	sceIoClose(fd);
	return 0;
}

SceOff vshGetStorageDeviceSize(const char *devicePath)
{
	SceUID fd = sceIoOpen(devicePath, SCE_O_RDONLY, 0);
	SceOff size;

	if (fd < 0)
		return (SceOff)fd;

	size = sceIoLseek(fd, 0, SCE_SEEK_END);
	sceIoClose(fd);
	return size;
}

SceInt32 vshGetVolumeSize(const char *devicePath, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize)
{
	struct {
		SceUInt64 maxSize;
		SceUInt64 freeSize;
		SceUInt32 clusterSize;
		SceUInt32 reserved;
	} devInfo;
	SceInt32 ret;

	sceClibMemset(&devInfo, 0, sizeof(devInfo));
	ret = sceIoDevctl(devicePath, 0x3001U, NULL, 0, &devInfo, sizeof(devInfo));
	if (ret == 0) {
		*outMaxSize = devInfo.maxSize;
		*outFreeSize = devInfo.freeSize;
		return 0;
	}
	return ret;
}
