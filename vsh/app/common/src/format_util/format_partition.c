/*
 * Reusable VSH user-mode storage partition formatting helpers over appmgr's FatFormat.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sceerror.h>
#include <kernel/iofilemgr.h>
#include <libkernel/libkernel.h>
#include <rtc.h>
#include <sdstor/mbr.h>
#include <vshbridge/vshbridge.h>
#include "fat_format_internal.h"
#include "format_partition.h"

/* ScePafStdc / SceProcessmgr / SceVshBridge helpers used by user-mode formatters */
extern void *sce_paf_memalign(SceSize align, SceSize size);
extern void sce_paf_free(void *ptr);
extern void *sce_paf_memset(void *dst, int ch, SceSize len);
extern int sce_paf_strcmp(const char *s1, const char *s2);
extern int sce_paf_snprintf(char *buf, SceSize size, const char *fmt, ...);
extern void sce_paf_printf_dummy(const char *fmt, ...);
extern int sceKernelPowerLock(int type);
extern int sceKernelPowerUnlock(int type);
extern int vshAppMgrCloudDataGetMcId(int type, void *mcId);
extern int vshAppMgrCloudDataSetMcId(int type, const void *mcId);

/* VSH mount IDs (from iofilemgr/mount.c) */
#define VSH_MOUNT_VD0	0x400
#define VSH_MOUNT_UR0	0x600
#define VSH_MOUNT_UD0	0x700
#define VSH_MOUNT_UX0	0x800

/* Partition format configuration table (16 entries x 12 bytes) */
typedef struct VshPartitionFormatConfig {
	uint8_t partitionCode;
	uint8_t fsType;
	uint8_t reserved[2];
	uint32_t clusterSize;
	uint32_t flags;
} VshPartitionFormatConfig;

static const VshPartitionFormatConfig s_partitionConfigs[16] = {
	{ 0x01, 0xDA, { 0, 0 }, 0x00000000, 0x00000000 },
	{ 0x02, 0xDA, { 0, 0 }, 0x00000000, 0x00000000 },
	{ 0x02, 0xDA, { 0, 0 }, 0x00000000, 0x00000000 },
	{ 0x03, 0x06, { 0, 0 }, 0x00001000, 0x00000000 },
	{ 0x03, 0x06, { 0, 0 }, 0x00001000, 0x00000000 },
	{ 0x0C, 0x06, { 0, 0 }, 0x00004000, 0x00000000 },
	{ 0x06, 0x06, { 0, 0 }, 0x00001000, 0x01000001 },
	{ 0x04, 0x06, { 0, 0 }, 0x00001000, 0x00000001 },
	{ 0x05, 0x06, { 0, 0 }, 0x00001000, 0x01000101 },
	{ 0x0B, 0x06, { 0, 0 }, 0x00004000, 0x01000101 },
	{ 0x0E, 0x06, { 0, 0 }, 0x00004000, 0x00000000 },
	{ 0x07, 0x07, { 0, 0 }, 0x00008000, 0x01000101 },
	{ 0x08, 0x07, { 0, 0 }, 0x00008000, 0x00010000 },
	{ 0x00, 0x00, { 0, 0 }, 0x00000000, 0x00000000 },
	{ 0x00, 0x00, { 0, 0 }, 0x00000000, 0x00000000 },
	{ 0x00, 0x00, { 0, 0 }, 0x00000000, 0x00000000 },
};

static const uint64_t s_xmcVolumeThresholds[6] = {
	0x00000000E6668000ULL,
	0x00000001CCCD0000ULL,
	0x00000003999A0000ULL,
	0x0000000733338000ULL,
	0x0000000E66666600ULL,
	0xFFFFFFFFFFFFFFFFULL,
};

static const SceMbrPartitionEntry s_xmcPartitionEntries[16] = {
	{ 0x8000, 0x8000, 13, 0xDA, 1, 0xFFF, 0 },
	{ 0x10000, 0, 8, 7, 1, 0xFFF, 0 },
};

static uint32_t *s_formatInitialImageSizePtr = NULL;
static uint32_t *s_formatWrittenDataSizePtr = NULL;

int vshFormatDevice(const char *deviceName, uint8_t fsType, uint32_t clusterSize,
		    uint32_t reservedClusterSize, uint64_t volumeSize)
{
	SceDateTime localTime;
	uint32_t serial = 0;
	void *workBuf;
	AppmgrFatFormatArguments args;
	int ret;

	(void)reservedClusterSize;

	if (sceRtcGetCurrentClockLocalTime(&localTime) >= 0)
		serial = appmgrPackFatDateTime(&localTime);

	workBuf = sce_paf_memalign(0x1000U, 0x40000U);
	if (workBuf == NULL) {
		ret = SCE_ERROR_ERRNO_ENOMEM;
		goto done;
	}

	args.volumeSize = volumeSize;
	args.deviceName = deviceName;
	args.buffer = workBuf;
	args.bufferSize = 0x40000U;
	args.clusterSize = clusterSize;
	args.initialImageSize = 0;
	args.writtenDataSize = 0;
	args.serial = serial;
	args.volumeLabel = NULL;
	args.phase = 0;

	s_formatInitialImageSizePtr = &args.initialImageSize;
	s_formatWrittenDataSizePtr = &args.writtenDataSize;

	switch (fsType) {
	case 6:
		args.type = 2;
		break;
	case 7:
		args.type = 4;
		break;
	case 11:
		args.type = 3;
		break;
	default:
		args.type = 0;
		break;
	}

	if (sce_paf_strcmp(deviceName, "sdstor0:xmc-lp-ign-entire") == 0) {
		uint32_t mcId[2] = { 0, 0 };
		int mcRet = vshAppMgrCloudDataGetMcId(1, mcId);
		sce_paf_printf_dummy((const char *)(uintptr_t)mcRet);
	}

	sceKernelPowerLock(0);
	ret = FatFormat(&args);
	if (ret >= 0) {
		sceIoSync(args.deviceName, 0);
		if (sce_paf_strcmp(deviceName, "sdstor0:xmc-lp-ign-entire") == 0)
			vshAppMgrCloudDataSetMcId(1, NULL);
	}
	sceKernelPowerUnlock(0);
	sce_paf_free(workBuf);

done:
	s_formatInitialImageSizePtr = NULL;
	s_formatWrittenDataSizePtr = NULL;
	return ret;
}

SceUID vshOpenPartitionDevice(uint8_t partitionCode, uint8_t active)
{
	char devicePath[1024];
	const char *fmt;
	const char *activeTag;
	const char *partName;

	sce_paf_memset(devicePath, 0, sizeof(devicePath));
	sce_paf_memset(devicePath, 0, sizeof(devicePath));
	activeTag = (active & 1) ? "act-" : "ina-";

	switch (partitionCode) {
	case 0x01:
		fmt = "sdstor0:int-lp-%s%s";
		activeTag = "ign-";
		partName = "idstor";
		break;
	case 0x02:
		fmt = "sdstor0:int-lp-%s%s";
		partName = "sloader";
		break;
	case 0x03:
		fmt = "sdstor0:int-lp-%s%s";
		partName = "os";
		break;
	case 0x04:
		fmt = "sdstor0:int-lp-%s%s";
		activeTag = "ign-";
		partName = "vsh";
		break;
	case 0x05:
		fmt = "sdstor0:int-lp-%s%s";
		activeTag = "ign-";
		partName = "vshdata";
		break;
	case 0x06:
		fmt = "sdstor0:int-lp-%s%s";
		activeTag = "ign-";
		partName = "vtrm";
		break;
	case 0x07:
		fmt = "sdstor0:int-lp-%s%s";
		activeTag = "ign-";
		partName = "user";
		break;
	case 0x08:
		fmt = "sdstor0:xmc-lp-%s%s";
		activeTag = "ign-";
		partName = "userext";
		break;
	case 0x09:
		fmt = "sdstor0:gcd-lp-%s%s";
		activeTag = "ign-";
		partName = "gamero";
		break;
	case 0x0A:
		fmt = "sdstor0:gcd-lp-%s%s";
		activeTag = "ign-";
		partName = "gamerw";
		break;
	case 0x0B:
		fmt = "sdstor0:int-lp-%s%s";
		activeTag = "ign-";
		partName = "updater";
		break;
	case 0x0C:
		fmt = "sdstor0:int-lp-%s%s";
		activeTag = "ign-";
		partName = "sysdata";
		break;
	case 0x0E:
		fmt = "sdstor0:int-lp-%s%s";
		activeTag = "ign-";
		partName = "pidata";
		break;
	case 0xFF:
		fmt = "sdstor0:int-lp-%s%s";
		partName = "entire";
		break;
	default:
		return SCE_ERROR_ERRNO_EINVAL;
	}

	sce_paf_snprintf(devicePath, sizeof(devicePath) - 1, fmt, activeTag, partName);
	return sceIoOpen(devicePath, SCE_O_RDWR, 0);
}

int vshFormatPartition(int partitionCode, int externalMediaMode)
{
	const VshPartitionFormatConfig *config = NULL;
	const char *deviceName = NULL;
	const char *mountPoint;
	int mountId;
	uint64_t volumeSize = 0;
	SceIoStat stat;
	unsigned int idx;

	for (idx = 0; idx < 16U; ++idx) {
		if (s_partitionConfigs[idx].partitionCode == partitionCode) {
			config = &s_partitionConfigs[idx];
			break;
		}
	}
	if (config == NULL)
		return SCE_ERROR_ERRNO_EINVAL;

	switch (config->partitionCode) {
	case 0x08:
		if (externalMediaMode != 0) {
			switch (externalMediaMode) {
			case 1:
				deviceName = "sdstor0:int-lp-ign-userext";
				break;
			case 2:
				deviceName = "sdstor0:xmc-lp-ign-entire";
				break;
			case 3:
				deviceName = "sdstor0:xmc-lp-ign-userext";
				break;
			default:
				break;
			}
		} else {
			char nvsFlag[8];
			nvsFlag[0] = (char)-1;
			if ((int)vshSblSsGetNvsData(5, nvsFlag, 1) < 0 || (nvsFlag[0] & 1) != 0)
				deviceName = "sdstor0:xmc-lp-ign-entire";
			else
				deviceName = "sdstor0:int-lp-ign-userext";
		}
		mountPoint = "ux0:";
		mountId = VSH_MOUNT_UX0;
		break;
	case 0x07:
		deviceName = "sdstor0:int-lp-ign-user";
		mountPoint = "ur0:";
		mountId = VSH_MOUNT_UR0;
		break;
	case 0x0B:
		deviceName = "sdstor0:int-lp-ign-updater";
		mountPoint = "ud0:";
		mountId = VSH_MOUNT_UD0;
		break;
	case 0x05:
		deviceName = "sdstor0:int-lp-ign-vshdata";
		mountPoint = "vd0:";
		mountId = VSH_MOUNT_VD0;
		break;
	default:
		return SCE_ERROR_ERRNO_EINVAL;
	}

	if (sceIoGetstat(mountPoint, &stat) == 0 && vshIoUmount(mountId, 0, 0, 0) != 0)
		vshIoUmount(mountId, 1, 0, 0);

	if (config->partitionCode == 0x08 && externalMediaMode == 3) {
		void *scratchBuf;
		SceUID fd;
		SceOff devSize;
		int devRet;

		devRet = sceIoDevctl("sdstor0:", 2, (void *)"mcd-lp-ign-entire", 18, NULL, 0);
		if (devRet < 0)
			sce_paf_printf_dummy((const char *)(uintptr_t)devRet);

		scratchBuf = sce_paf_memalign(0x1000U, 0x40000U);
		if (scratchBuf == NULL)
			return SCE_ERROR_ERRNO_ENOMEM;

		fd = vshOpenPartitionDevice(config->partitionCode, 1);
		if (fd < 0) {
			sce_paf_free(scratchBuf);
			return fd;
		}

		devSize = sceIoLseek(fd, 0, SCE_SEEK_END);
		if (devSize >= 0) {
			uint64_t align = (uint64_t)config->clusterSize;
			uint64_t alignMask = ~(align - 1ULL);
			uint64_t selectedSize = (s_xmcVolumeThresholds[0] + align - 1ULL) & alignMask;
			unsigned int tier;

			for (tier = 0; tier < 5U; ++tier) {
				if ((uint64_t)devSize < s_xmcVolumeThresholds[tier + 1]) {
					selectedSize = (s_xmcVolumeThresholds[tier] & alignMask) -
						       (uint64_t)s_xmcPartitionEntries[tier].offset;
					break;
				}
			}
			volumeSize = selectedSize;
		} else {
			volumeSize = 0;
		}

		sceIoClose(fd);
		sce_paf_free(scratchBuf);
	}

	return vshFormatDevice(deviceName, config->fsType, config->clusterSize,
			       config->clusterSize, volumeSize);
}
