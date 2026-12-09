/*
 * NGP/kermit/src/lib/fs_util/mbr.c
 *
 * Self-contained SceFsUtil storage device query, low-level format, and
 * NGP/SD MBR partition table preparation (_fs_util_get_device_info,
 * _fs_util_device_format, _fs_util_prepare_mbr, _fs_util_prepare_rm_mbr)
 * mirroring factTest SDK 4.000.000 and SDK 3.650.011.
 */

#include "fs_util_internal.h"

#define NGP_MBR_MAGIC_STR   "Sony Computer Entertainment Inc."
#define NGP_MBR_VERSION     3u
#define NGP_PART_ENTRY_SZ   17u
#define NGP_PART_COUNT      16u
#define NGP_PART_TABLE_OFF  80u

static int parse_sdstor_subname(const char *devName, const char **outSub, int *outSubLen)
{
	int len = 0;

	if (devName == SCE_NULL || strncmp(devName, "sdstor0:", 8u) != 0)
		return -1;
	while (devName[8 + len] != '\0') {
		len++;
		if (len >= 32)
			return -2;
	}
	*outSub = devName + 8;
	*outSubLen = len + 1;
	return 0;
}

int fsutil_get_device_info(const char *devName, FsUtilDeviceInfo *outInfo)
{
	const char *sub = SCE_NULL;
	int subLen = 0;
	int rc;

	if (outInfo == SCE_NULL) {
		FSUTIL_DBG("%s: buf_size(%u) != expected(%u)\n", "_fs_util_get_device_info", 0u, 16u);
		return FSUTIL_ERR_EINVAL;
	}
	rc = parse_sdstor_subname(devName, &sub, &subLen);
	if (rc < 0) {
		if (rc == -1)
			FSUTIL_DBG("%s: unsupported block_device_name(%s)\n", "_fs_util_get_device_info",
			           devName ? devName : "(NULL)");
		return FSUTIL_ERR_EINVAL;
	}
	return sceIoDevctl("sdstor0:", 1u, (void *)sub, subLen, outInfo, (int)sizeof(*outInfo));
}

int fsutil_device_format(const char *devName)
{
	const char *sub = SCE_NULL;
	int subLen = 0;
	int rc;

	rc = parse_sdstor_subname(devName, &sub, &subLen);
	if (rc < 0) {
		if (rc == -1)
			FSUTIL_DBG("%s: unsupported block_device_name(%s)\n", "_fs_util_device_format",
			           devName ? devName : "(NULL)");
		return FSUTIL_ERR_EINVAL;
	}
	return sceIoDevctl("sdstor0:", 2u, (void *)sub, subLen, SCE_NULL, 0);
}

static int entire_partition_id(const char *devName)
{
	FsUtilDeviceInfo tmp;

	if (devName == SCE_NULL || strlen(devName) <= 8u)
		return -1;

	switch (devName[8]) {
	case 'i': return 0;
	case 'e': return 1;
	case 'g': return 2;
	case 'x':
		if (fsutil_get_device_info("sdstor0:xmc-lp-act-entire", &tmp) == 0)
			return 3;
		FSUTIL_DBG("%s: block_device(%s) is emulation\n", "_entire_partition_id", devName);
		return -1;
	default:
		FSUTIL_DBG("%s: unexpected (%c), block_device_name(%s)\n",
		           "_entire_partition_id", devName[8], devName);
		return -1;
	}
}

static void init_ngp_mbr_header(SceUInt8 *mbr, SceUInt32 sectorCount,
                                SceUInt32 startLba, SceUInt8 partCode, SceUInt8 partType)
{
	SceUInt8 *pe = mbr + NGP_PART_TABLE_OFF;

	memset(mbr, 0, FSUTIL_SECTOR_SIZE);
	memcpy(mbr, NGP_MBR_MAGIC_STR, 32u);
	fsutil_put_u32_le(&mbr[32], NGP_MBR_VERSION);
	fsutil_put_u32_le(&mbr[36], sectorCount);

	/* Primary Sony partition entry (17 bytes) */
	fsutil_put_u32_le(&pe[0], startLba);
	fsutil_put_u32_le(&pe[4], (sectorCount > startLba) ? (sectorCount - startLba) : 0u);
	pe[8] = partCode;
	pe[9] = partType;

	/* Mirror into fdisk partition slot 0 when FAT/exFAT type 0x07 */
	if (partType == 0x07u && partCode >= 8u && partCode <= 10u) {
		mbr[446] = 0x00u;
		mbr[450] = partType;
		fsutil_put_u32_le(&mbr[454], startLba);
		fsutil_put_u32_le(&mbr[458], (sectorCount > startLba) ? (sectorCount - startLba) : 0u);
	}

	mbr[510] = 0x55u;
	mbr[511] = 0xAAu;
}

int fsutil_prepare_mbr(const char *devName, SceUInt8 partType, void *mbrBuf,
                       SceSize bufSize, SceUInt64 volumeSize)
{
	FsUtilDeviceInfo info;
	SceUInt8 *mbr = (SceUInt8 *)mbrBuf;
	int ret, id;

	memset(&info, 0, sizeof(info));
	ret = fsutil_get_device_info(devName, &info);
	if (ret != 0) {
		FSUTIL_DBG("%s: _fs_util_get_device_info for (%s) failed[%#x]\n",
		           "_fs_util_prepare_mbr", devName ? devName : "(NULL)", ret);
		return ret;
	}

	if (bufSize != FSUTIL_SECTOR_SIZE) {
		FSUTIL_DBG("%s: buf_size(%u) != expected(%u)\n", "_prepare_mbr",
		           (unsigned int)bufSize, FSUTIL_SECTOR_SIZE);
		return FSUTIL_ERR_EINVAL;
	}

	id = entire_partition_id(devName);
	if (id == 1) { /* SD / external media */
		SceUInt32 startLba = info.blockSize >> 9;
		SceUInt32 partSectors;
		if (volumeSize != 0ull) {
			SceUInt64 needed = (volumeSize >> 9) + (SceUInt64)startLba;
			if ((SceUInt64)info.sectorCount < needed) {
				FSUTIL_DBG("%s: _prepare_mbr for SD failed[%#x], volume_size[%#llx], device_sectorCount[%#x], device_blockSize[%#x], necessary_sectors[%#llx]\n",
				           "_fs_util_prepare_mbr", FSUTIL_ERR_ENOSPC, volumeSize,
				           info.sectorCount, info.blockSize, needed);
				return FSUTIL_ERR_ENOSPC;
			}
			partSectors = (SceUInt32)(volumeSize >> 9);
		} else {
			partSectors = (info.sectorCount > startLba) ? (info.sectorCount - startLba) : 0u;
		}
		memset(mbr, 0, bufSize);
		mbr[446] = 0x00u;
		mbr[450] = partType;
		fsutil_put_u32_le(&mbr[454], startLba);
		fsutil_put_u32_le(&mbr[458], partSectors);
		mbr[510] = 0x55u;
		mbr[511] = 0xAAu;
		return 0;
	}
	if (id == 2) { /* Game Card */
		init_ngp_mbr_header(mbr, info.sectorCount, 0x200u, 9u, 0x07u);
		return 0;
	}
	if (id == 3) { /* Removable Memory Card (XMC) */
		init_ngp_mbr_header(mbr, info.sectorCount, 0x200u, 8u, 0x07u);
		return 0;
	}
	if (id == 0)
		return FSUTIL_ERR_ENOTSUP;

	FSUTIL_DBG("%s: invalid id(%d)\n", "_fs_util_prepare_mbr", id);
	return FSUTIL_ERR_EINVAL;
}

int fsutil_prepare_rm_mbr(const char *devName, SceUID fd, SceUInt64 volumeSize,
                          SceUInt32 sectorSize, void *mbrBuf, SceUInt32 bufSize)
{
	FsUtilDeviceInfo info;
	SceUInt8 *dst = (SceUInt8 *)mbrBuf;
	SceUInt8 *readSlot;
	int ret;

	(void)sectorSize;

	memset(&info, 0, sizeof(info));
	ret = fsutil_get_device_info(devName, &info);
	if (ret != 0)
		return ret;

	readSlot = (bufSize >= 0x400u) ? (dst + FSUTIL_SECTOR_SIZE) : dst;
	ret = sceIoPread(fd, readSlot, FSUTIL_SECTOR_SIZE, 0);
	if (ret < 0) {
		FSUTIL_DBG("%s: sceIoPread failed[%#x]\n", "_fs_util_prepare_rm_mbr", ret);
		return ret;
	}

	/* Preserve existing valid NGP MBR if signature & version match */
	if (readSlot[510] == 0x55u && readSlot[511] == 0xAAu &&
	    memcmp(readSlot, NGP_MBR_MAGIC_STR, 32u) == 0 &&
	    ((SceUInt32)readSlot[32] | ((SceUInt32)readSlot[33] << 8) |
	     ((SceUInt32)readSlot[34] << 16) | ((SceUInt32)readSlot[35] << 24)) == NGP_MBR_VERSION) {
		if (bufSize >= 0x400u)
			memcpy(dst, readSlot, FSUTIL_SECTOR_SIZE);
		return 0;
	}

	if (bufSize < 0x400u)
		return fsutil_prepare_mbr(devName, 0x07u, dst, FSUTIL_SECTOR_SIZE, volumeSize);
	return 0;
}
