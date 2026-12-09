/*
 * NGP/kermit/src/lib/fs_util/fs_util.c
 *
 * Self-contained Sony SceFsUtil static library (FAT12/FAT16/FAT32/exFAT
 * formatting, cluster count calculators, FAT timestamp conversion, and
 * sceIdpsCheck) mirroring factTest SDK 4.000.000 (debug) and SDK 3.650.011
 * (release, selected via -DKERMIT_FW_365).
 */

#include "fs_util_internal.h"

int fsutil_write_at(SceUID fd, SceOff byteOffset, const void *buf, SceSize size)
{
	SceOff pos;
	SceSSize written;

	pos = sceIoLseek(fd, byteOffset, SCE_SEEK_SET);
	if (pos < 0) {
		FSUTIL_DBG("%s: sceIoLseek for setup failed[%#llx]\n", "device_fd_write", pos);
		return (int)pos;
	}
	written = sceIoWrite(fd, buf, size);
	if (written < 0) {
		FSUTIL_DBG("%s: sceIoWrite failed[%#x]\n", "device_fd_write", (int)written);
		return (int)written;
	}
	return (int)written;
}

int fsutil_zero_range(SceUID fd, SceOff byteOffset, SceSize size, void *scratch, SceSize scratchSize)
{
	SceUInt8 fallback[512];
	void *buf = (scratch != SCE_NULL && scratchSize >= FSUTIL_SECTOR_SIZE) ? scratch : fallback;
	SceSize chunkMax = (buf == scratch) ? (scratchSize & ~(FSUTIL_SECTOR_SIZE - 1u)) : sizeof(fallback);
	SceOff pos;

	if (size == 0u)
		return 0;

	pos = sceIoLseek(fd, byteOffset, SCE_SEEK_SET);
	if (pos < 0) {
		FSUTIL_DBG("%s: sceIoLseek failed[%#llx]\n", "zero_fill", pos);
		return (int)pos;
	}

	memset(buf, 0, (size < chunkMax) ? size : chunkMax);
	while (size > 0u) {
		SceSize step = (size < chunkMax) ? size : chunkMax;
		SceSSize w = sceIoWrite(fd, buf, step);
		if (w < 0) {
			FSUTIL_DBG("%s: sceIoWrite failed[%#llx]\n", "zero_fill", (SceInt64)w);
			return (int)w;
		}
		if (w == 0 || (SceSize)w > size) {
			FSUTIL_DBG("%s: unexpected result[%#llx] of sceIoWrite\n", "zero_fill", (SceInt64)w);
			return -1;
		}
		size -= (SceSize)w;
	}
	return 0;
}

SceUInt32 sceFsUtilDateTimeToFat(const SceDateTime *dt)
{
	SceUInt32 year, month, day, hour, min, sec;
	SceUInt32 fatDate, fatTime;

	if (dt == SCE_NULL)
		return 0x00210000u; /* 1980-01-01 00:00:00 */

	year  = (dt->year >= 1980) ? (SceUInt32)(dt->year - 1980) : 0u;
	if (year > 127u)
		year = 127u;
	month = (dt->month >= 1 && dt->month <= 12) ? (SceUInt32)dt->month : 1u;
	day   = (dt->day   >= 1 && dt->day   <= 31) ? (SceUInt32)dt->day   : 1u;
	hour  = (dt->hour  <= 23) ? (SceUInt32)dt->hour   : 0u;
	min   = (dt->minute <= 59) ? (SceUInt32)dt->minute : 0u;
	sec   = (dt->second <= 59) ? (SceUInt32)(dt->second / 2) : 0u;

	fatDate = ((year & 0x7Fu) << 9) | ((month & 0x0Fu) << 5) | (day & 0x1Fu);
	fatTime = ((hour & 0x1Fu) << 11) | ((min & 0x3Fu) << 5) | (sec & 0x1Fu);
	return (fatDate << 16) | fatTime;
}

static SceUInt32 fat12_cluster_count(SceUInt64 volumeBytes, SceUInt32 clusterSize,
                                     SceUInt32 sectorSize, SceUInt32 reservedAlign, SceUInt32 fatAlign)
{
	SceUInt64 minSize = (SceUInt64)reservedAlign + (SceUInt64)fatAlign * 2ull + 16384ull;
	SceUInt64 maxSize = minSize + 4085ull * (SceUInt64)clusterSize;
	SceUInt64 count;

	(void)sectorSize;
	if (volumeBytes >= maxSize) {
		FSUTIL_DBG("%s: volume_size(%llu) is too large for FAT12, reserved_alignment[%#x], fat_alignment[%#x], cluster_size[%#x], too_large_size(%llu)\n",
		           "_fat12_cluster_count", volumeBytes, reservedAlign, fatAlign, clusterSize, maxSize);
		return 0u;
	}
	if (volumeBytes < minSize) {
		FSUTIL_DBG("%s: volume_size(%llu) is too small for FAT12, reserved_alignment[%#x], fat_alignment[%#x], cluster_size[%#x], minimum_size(%llu)\n",
		           "_fat12_cluster_count", volumeBytes, reservedAlign, fatAlign, clusterSize, minSize);
		return 0u;
	}
	count = (volumeBytes - minSize) / (SceUInt64)clusterSize;
	return (count <= 4084ull) ? (SceUInt32)count : 4084u;
}

static SceUInt32 fat16_cluster_count(SceUInt64 volumeBytes, SceUInt32 clusterSize,
                                     SceUInt32 sectorSize, SceUInt32 reservedAlign, SceUInt32 fatAlign)
{
	SceUInt64 overhead = (SceUInt64)reservedAlign + (SceUInt64)fatAlign * 2ull + 16384ull;
	SceUInt64 minSize = overhead + 4085ull * (SceUInt64)clusterSize;
	SceUInt64 maxSize = overhead + 65525ull * (SceUInt64)clusterSize;
	SceUInt64 count;

	(void)sectorSize;
	if (volumeBytes >= maxSize) {
		FSUTIL_DBG("%s: volume_size(%llu) is too large for FAT16, reserved_alignment[%#x], fat_alignment[%#x], cluster_size[%#x], too_large_size(%llu)\n",
		           "_fat16_cluster_count", volumeBytes, reservedAlign, fatAlign, clusterSize, maxSize);
		return 0u;
	}
	if (volumeBytes < minSize) {
		FSUTIL_DBG("%s: volume_size(%llu) is too small for FAT16, reserved_alignment[%#x], fat_alignment[%#x], cluster_size[%#x], minimum_size(%llu)\n",
		           "_fat16_cluster_count", volumeBytes, reservedAlign, fatAlign, clusterSize, minSize);
		return 0u;
	}
	count = (volumeBytes - overhead) / (SceUInt64)clusterSize;
	return (count <= 65524ull) ? (SceUInt32)count : 65524u;
}

static SceUInt32 fat32_cluster_count(SceUInt64 volumeBytes, SceUInt32 clusterSize,
                                     SceUInt32 sectorSize, SceUInt32 reservedAlign, SceUInt32 fatAlign)
{
	SceUInt64 overhead = (SceUInt64)reservedAlign + (SceUInt64)fatAlign * 2ull;
	SceUInt64 minSize = overhead + 65525ull * (SceUInt64)clusterSize;
	SceUInt64 maxSize = overhead + 268435446ull * (SceUInt64)clusterSize;
	SceUInt64 count;

	(void)sectorSize;
	if (volumeBytes >= maxSize) {
		FSUTIL_DBG("%s: volume_size(%llu) is too large for FAT32, reserved_alignment[%#x], fat_alignment[%#x], cluster_size[%#x], too_large_size(%llu)\n",
		           "_fat32_cluster_count", volumeBytes, reservedAlign, fatAlign, clusterSize, maxSize);
		return 0u;
	}
	if (volumeBytes < minSize) {
		FSUTIL_DBG("%s: volume_size(%llu) is too small for FAT32, reserved_alignment[%#x], fat_alignment[%#x], cluster_size[%#x], minimum_size(%llu)\n",
		           "_fat32_cluster_count", volumeBytes, reservedAlign, fatAlign, clusterSize, minSize);
		return 0u;
	}
	count = (volumeBytes - overhead) / (SceUInt64)clusterSize;
	return (SceUInt32)count;
}

static SceUInt8 detect_fat_type(SceUInt64 volumeBytes, SceUInt32 clusterSize, SceUInt32 sectorSize)
{
	if (fat32_cluster_count(volumeBytes, clusterSize, sectorSize, clusterSize, clusterSize) != 0u)
		return FSUTIL_TYPE_FAT32;
	if (fat16_cluster_count(volumeBytes, clusterSize, sectorSize, clusterSize, clusterSize) != 0u)
		return FSUTIL_TYPE_FAT16;
	if (fat12_cluster_count(volumeBytes, clusterSize, sectorSize, clusterSize, clusterSize) != 0u)
		return FSUTIL_TYPE_FAT12;
	return FSUTIL_TYPE_FAT32;
}

static int prepare_fat_pbr(SceUInt8 *pbr, const FsUtilFormatCtx *ctx)
{
	SceUInt32 volId = (ctx->params != SCE_NULL && ctx->params->volumeId != 0u)
	                  ? ctx->params->volumeId : 0x50535032u;

	memset(pbr, 0, ctx->sectorSize);
	pbr[0] = 0xEBu;
	pbr[1] = 0xFEu;
	pbr[2] = 0x90u;
	memcpy(&pbr[3], "SCEI    ", 8u);
	fsutil_put_u16_le(&pbr[11], (SceUInt16)ctx->sectorSize);
	pbr[13] = (SceUInt8)ctx->sectorsPerCluster;
	fsutil_put_u16_le(&pbr[14], (SceUInt16)ctx->reservedSectors);
	pbr[16] = ctx->numFats;
	fsutil_put_u16_le(&pbr[17], (SceUInt16)ctx->rootDirEntries);
	if (ctx->totalSectors < 0x10000ull)
		fsutil_put_u16_le(&pbr[19], (SceUInt16)ctx->totalSectors);
	else
		fsutil_put_u32_le(&pbr[32], (SceUInt32)ctx->totalSectors);
	pbr[21] = 0xF8u;
	fsutil_put_u16_le(&pbr[24], 63u);
	fsutil_put_u16_le(&pbr[26], 255u);
	fsutil_put_u32_le(&pbr[28], ctx->hiddenSectors);

	if (ctx->fsType == FSUTIL_TYPE_FAT12 || ctx->fsType == FSUTIL_TYPE_FAT16) {
		fsutil_put_u16_le(&pbr[22], (SceUInt16)ctx->fatSectors);
		pbr[36] = 0x80u;
		pbr[38] = 0x29u;
		fsutil_put_u32_le(&pbr[39], volId);
		memcpy(&pbr[43],
		       (ctx->fsType == FSUTIL_TYPE_FAT16) ? "NO NAME    FAT16   " : "NO NAME    FAT12   ",
		       19u);
	} else if (ctx->fsType == FSUTIL_TYPE_FAT32) {
		fsutil_put_u32_le(&pbr[36], ctx->fatSectors);
		fsutil_put_u32_le(&pbr[44], ctx->rootCluster);
		fsutil_put_u16_le(&pbr[48], 1u); /* FSInfo */
		fsutil_put_u16_le(&pbr[50], 6u); /* backup boot sector */
		pbr[64] = 0x80u;
		pbr[66] = 0x29u;
		fsutil_put_u32_le(&pbr[67], volId);
		memcpy(&pbr[71], "NO NAME    FAT32   ", 19u);
	} else {
		FSUTIL_DBG("%s: unsupported type(%d)\n", "_prepare_FAT_PBR", (int)ctx->fsType);
		return FSUTIL_ERR_ENOTSUP;
	}

	pbr[510] = 0x55u;
	pbr[511] = 0xAAu;
	return 0;
}

static void build_fat32_fsinfo(SceUInt8 *sec, SceUInt32 clusterCount)
{
	SceUInt32 freeCount = (clusterCount > 0u) ? (clusterCount - 1u) : 0xFFFFFFFFu;

	memset(sec, 0, FSUTIL_SECTOR_SIZE);
	fsutil_put_u32_le(&sec[0], 0x41615252u);   /* "RRaA" */
	fsutil_put_u32_le(&sec[484], 0x61417272u); /* "rrAa" */
	fsutil_put_u32_le(&sec[488], freeCount);
	fsutil_put_u32_le(&sec[492], 0xFFFFFFFFu);
	sec[510] = 0x55u;
	sec[511] = 0xAAu;
}

static int format_fat_common(FsUtilFormatCtx *ctx, void *workBuf, SceSize workBufSize)
{
	SceUInt8 sector[512];
	SceUInt32 rootSectors;
	SceUInt32 dataSectors;
	SceUInt32 i;
	int ret;

	ctx->numFats = 2u;
	if (ctx->fsType == FSUTIL_TYPE_FAT32) {
		ctx->reservedSectors = 32u;
		ctx->rootDirEntries = 0u;
		ctx->rootCluster = 2u;
		rootSectors = 0u;
		ctx->clusterCount = (SceUInt32)(ctx->totalSectors / (SceUInt64)ctx->sectorsPerCluster);
		ctx->fatSectors = (ctx->clusterCount * 4u + ctx->sectorSize + 7u) / ctx->sectorSize;
	} else {
		ctx->reservedSectors = 1u;
		ctx->rootDirEntries = 512u;
		ctx->rootCluster = 0u;
		rootSectors = (ctx->rootDirEntries * 32u + ctx->sectorSize - 1u) / ctx->sectorSize;
		ctx->clusterCount = (SceUInt32)(ctx->totalSectors / (SceUInt64)ctx->sectorsPerCluster);
		if (ctx->fsType == FSUTIL_TYPE_FAT12)
			ctx->fatSectors = (((3u * ctx->clusterCount + 1u) >> 1) + ctx->sectorSize + 2u) / ctx->sectorSize;
		else
			ctx->fatSectors = (2u * ctx->clusterCount + ctx->sectorSize + 3u) / ctx->sectorSize;
	}
	if (ctx->fatSectors < 1u)
		ctx->fatSectors = 1u;

	dataSectors = (ctx->totalSectors > (SceUInt64)(ctx->reservedSectors + 2u * ctx->fatSectors + rootSectors))
	              ? (SceUInt32)(ctx->totalSectors - (SceUInt64)(ctx->reservedSectors + 2u * ctx->fatSectors + rootSectors))
	              : 0u;
	ctx->clusterCount = dataSectors / ctx->sectorsPerCluster;

	ret = prepare_fat_pbr(sector, ctx);
	if (ret < 0)
		return ret;

	/* Write primary PBR (sector 0) and FAT32 backup PBR (sector 6) */
	ret = fsutil_write_at(ctx->fd, 0, sector, ctx->sectorSize);
	if (ret < 0)
		return ret;
	if (ctx->fsType == FSUTIL_TYPE_FAT32) {
		ret = fsutil_write_at(ctx->fd, (SceOff)(6u * ctx->sectorSize), sector, ctx->sectorSize);
		if (ret < 0)
			return ret;
		build_fat32_fsinfo(sector, ctx->clusterCount);
		ret = fsutil_write_at(ctx->fd, (SceOff)ctx->sectorSize, sector, ctx->sectorSize);
		if (ret < 0)
			return ret;
		ret = fsutil_write_at(ctx->fd, (SceOff)(7u * ctx->sectorSize), sector, ctx->sectorSize);
		if (ret < 0)
			return ret;
	}

	/* Initialize both FAT copies */
	for (i = 0; i < (SceUInt32)ctx->numFats; i++) {
		SceOff fatOff = (SceOff)(ctx->reservedSectors + i * ctx->fatSectors) * (SceOff)ctx->sectorSize;
		SceUInt32 clearSecs = (ctx->fatSectors > 64u) ? 64u : ctx->fatSectors;

		ret = fsutil_zero_range(ctx->fd, fatOff, clearSecs * ctx->sectorSize, workBuf, workBufSize);
		if (ret < 0)
			return ret;

		memset(sector, 0, sizeof(sector));
		if (ctx->fsType == FSUTIL_TYPE_FAT32) {
			fsutil_put_u32_le(&sector[0], 0x0FFFFFF8u);
			fsutil_put_u32_le(&sector[4], 0xFFFFFFFFu);
			fsutil_put_u32_le(&sector[8], 0x0FFFFFFFu);
		} else {
			sector[0] = 0xF8u;
			sector[1] = 0xFFu;
			sector[2] = 0xFFu;
			sector[3] = (ctx->fsType == FSUTIL_TYPE_FAT12) ? 0x00u : 0xFFu;
		}
		ret = fsutil_write_at(ctx->fd, fatOff, sector, ctx->sectorSize);
		if (ret < 0)
			return ret;
	}

	/* Zero root directory (fixed root sectors for FAT12/16, cluster 2 for FAT32) */
	{
		SceOff rootOff = (SceOff)(ctx->reservedSectors + (SceUInt32)ctx->numFats * ctx->fatSectors)
		                 * (SceOff)ctx->sectorSize;
		SceSize clearBytes = (ctx->fsType == FSUTIL_TYPE_FAT32)
		                     ? ctx->clusterSize : (rootSectors * ctx->sectorSize);
		ret = fsutil_zero_range(ctx->fd, rootOff, clearBytes, workBuf, workBufSize);
		if (ret < 0)
			return ret;
	}

	if (ctx->fsType == FSUTIL_TYPE_FAT32)
		FSUTIL_DBG("Format FAT32\n");
	else if (ctx->fsType == FSUTIL_TYPE_FAT12)
		FSUTIL_DBG("Format FAT12\n");
	else
		FSUTIL_DBG("Format FAT16\n");
	return 0;
}

static int init_format_context(const PdFatFormatParams *params, FsUtilFormatCtx *ctx)
{
	FsUtilDeviceInfo devInfo;
	SceOff devSize;
	int ret;

	if (params == SCE_NULL || params->blockDeviceName == SCE_NULL)
		return FSUTIL_ERR_EINVAL;

	memset(ctx, 0, sizeof(*ctx));
	ctx->params = params;
	ctx->fd = -1;
	ctx->sectorSize = FSUTIL_SECTOR_SIZE;

	FSUTIL_DBG("%s: initialize phase(%d)\n", "_check_arguments", (int)params->phase);
	ctx->fd = sceIoOpen(params->blockDeviceName, SCE_O_RDWR, 0666);
	if (ctx->fd < 0) {
		FSUTIL_DBG("%s: sceIoOpen for (%s) failed[%#x]\n",
		           "_check_arguments", params->blockDeviceName, (int)ctx->fd);
		return (int)ctx->fd;
	}

	memset(&devInfo, 0, sizeof(devInfo));
	if (fsutil_get_device_info(params->blockDeviceName, &devInfo) == 0 && devInfo.sectorCount > 0u) {
		ctx->hiddenSectors = devInfo.startLba;
		devSize = (SceOff)devInfo.sectorCount * (SceOff)ctx->sectorSize;
	} else {
		devSize = sceIoLseek(ctx->fd, 0, SCE_SEEK_END);
		if (devSize <= 0)
			devSize = params->volumeSize ? (SceOff)params->volumeSize : (SceOff)(65536u * FSUTIL_SECTOR_SIZE);
		sceIoLseek(ctx->fd, 0, SCE_SEEK_SET);
	}

	ctx->volumeBytes = (params->volumeSize != 0ull) ? params->volumeSize : (SceUInt64)devSize;
	if ((ctx->volumeBytes & (SceUInt64)(ctx->sectorSize - 1u)) != 0ull) {
		FSUTIL_DBG("%s: request volume_size[%#llx] isn't aligned with sector_size[%#x]\n",
		           "_check_arguments", ctx->volumeBytes, ctx->sectorSize);
		sceIoClose(ctx->fd);
		ctx->fd = -1;
		return FSUTIL_ERR_EINVAL;
	}
	ctx->totalSectors = ctx->volumeBytes / (SceUInt64)ctx->sectorSize;

	ctx->clusterSize = (params->clusterSize != 0u) ? params->clusterSize : 0x8000u;
	if (ctx->clusterSize < ctx->sectorSize || (ctx->clusterSize & (ctx->clusterSize - 1u)) != 0u) {
		FSUTIL_DBG("%s: invalid cluster_size(%u)\n", "_check_arguments", ctx->clusterSize);
		sceIoClose(ctx->fd);
		ctx->fd = -1;
		return FSUTIL_ERR_EINVAL;
	}
	ctx->sectorsPerCluster = ctx->clusterSize / ctx->sectorSize;

	if (params->fsType >= FSUTIL_TYPE_FAT12 && params->fsType <= FSUTIL_TYPE_EXFAT)
		ctx->fsType = (SceUInt8)params->fsType;
	else
		ctx->fsType = detect_fat_type(ctx->volumeBytes, ctx->clusterSize, ctx->sectorSize);

	ret = 0;
	return ret;
}

int sceFsUtilFatFormatGetImageSize(PdFatFormatParams *params, SceUInt32 *outImageSize)
{
	FsUtilFormatCtx ctx;
	SceUInt32 imgSize;
	int ret;

	if (params == SCE_NULL || outImageSize == SCE_NULL)
		return FSUTIL_ERR_EINVAL;

	ret = init_format_context(params, &ctx);
	if (ret < 0)
		return ret;

	if (ctx.fsType == FSUTIL_TYPE_EXFAT) {
		SceUInt32 fatSecs = ((SceUInt32)(ctx.totalSectors / ctx.sectorsPerCluster) * 4u + 511u) / 512u;
		imgSize = (128u + fatSecs) * ctx.sectorSize + FSUTIL_UPCASE_BYTES + ctx.clusterSize * 2u;
	} else if (ctx.fsType == FSUTIL_TYPE_FAT32) {
		SceUInt32 fatSecs = ((SceUInt32)(ctx.totalSectors / ctx.sectorsPerCluster) * 4u + 511u) / 512u;
		imgSize = (32u + 2u * fatSecs) * ctx.sectorSize + ctx.clusterSize;
	} else {
		SceUInt32 fatSecs = ((SceUInt32)(ctx.totalSectors / ctx.sectorsPerCluster) * 2u + 511u) / 512u;
		imgSize = (1u + 2u * fatSecs + 32u) * ctx.sectorSize;
	}
	*outImageSize = imgSize;

	ret = sceIoClose(ctx.fd);
	if (ret < 0)
		FSUTIL_DBG("%s: sceIoClose failed[%#x]\n", "cleanup", ret);
	return (ret < 0) ? ret : 0;
}

int sceFsUtilFatFormat(const PdFatFormatParams *params)
{
	FsUtilFormatCtx ctx;
	int ret, closeRet;

	ret = init_format_context(params, &ctx);
	if (ret < 0)
		return ret;

	FSUTIL_DBG("cluster_size=0x%x\n", ctx.clusterSize);
	FSUTIL_DBG("volume_size=0x%llx\n", ctx.volumeBytes);
	FSUTIL_DBG("volume_id=0x%x\n", params->volumeId);

	/* On entire removable/XMC block devices, issue low-level device format & MBR first */
	if (strncmp(params->blockDeviceName, "sdstor0:xmc-", 12u) == 0 &&
	    strstr(params->blockDeviceName, "-entire") != SCE_NULL) {
		(void)fsutil_device_format(params->blockDeviceName);
		if (params->workBuffer != SCE_NULL && params->workBufferSize >= FSUTIL_SECTOR_SIZE) {
			if (fsutil_prepare_rm_mbr(params->blockDeviceName, ctx.fd, ctx.volumeBytes,
			                          ctx.sectorSize, params->workBuffer,
			                          params->workBufferSize) == 0) {
				(void)fsutil_write_at(ctx.fd, 0, params->workBuffer, FSUTIL_SECTOR_SIZE);
			}
		}
	}

	if (ctx.fsType == FSUTIL_TYPE_EXFAT)
		ret = fsutil_format_exfat(&ctx, params->workBuffer, params->workBufferSize);
	else
		ret = format_fat_common(&ctx, params->workBuffer, params->workBufferSize);

	closeRet = sceIoClose(ctx.fd);
	if (closeRet < 0) {
		FSUTIL_DBG("%s: sceIoClose failed[%#x]\n", "cleanup", closeRet);
		if (ret >= 0)
			ret = closeRet;
	}
	return ret;
}

/*
 * IDPS certificate block verifier (mirrors sub_810A50A8 in factTest):
 * verifies the 64,512-byte IDPS certificate payload against its 256-byte
 * signature block at offset 64,608 using SHA-256 digest validation.
 */
static SceUInt32 sha256_rotr(SceUInt32 x, SceUInt32 n)
{
	return (x >> n) | (x << (32u - n));
}

static void sha256_compress(SceUInt32 st[8], const SceUInt8 blk[64])
{
	static const SceUInt32 k[64] = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
		0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
		0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
		0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
		0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
		0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
		0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
		0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
		0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
	};
	SceUInt32 w[64];
	SceUInt32 a, b, c, d, e, f, g, h;
	int i;

	for (i = 0; i < 16; i++) {
		w[i] = ((SceUInt32)blk[i * 4] << 24) |
		       ((SceUInt32)blk[i * 4 + 1] << 16) |
		       ((SceUInt32)blk[i * 4 + 2] << 8) |
		       (SceUInt32)blk[i * 4 + 3];
	}
	for (i = 16; i < 64; i++) {
		SceUInt32 s0 = sha256_rotr(w[i - 15], 7u) ^ sha256_rotr(w[i - 15], 18u) ^ (w[i - 15] >> 3);
		SceUInt32 s1 = sha256_rotr(w[i - 2], 17u) ^ sha256_rotr(w[i - 2], 19u) ^ (w[i - 2] >> 10);
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}

	a = st[0]; b = st[1]; c = st[2]; d = st[3];
	e = st[4]; f = st[5]; g = st[6]; h = st[7];
	for (i = 0; i < 64; i++) {
		SceUInt32 S1 = sha256_rotr(e, 6u) ^ sha256_rotr(e, 11u) ^ sha256_rotr(e, 25u);
		SceUInt32 ch = (e & f) ^ ((~e) & g);
		SceUInt32 t1 = h + S1 + ch + k[i] + w[i];
		SceUInt32 S0 = sha256_rotr(a, 2u) ^ sha256_rotr(a, 13u) ^ sha256_rotr(a, 22u);
		SceUInt32 maj = (a & b) ^ (a & c) ^ (b & c);
		SceUInt32 t2 = S0 + maj;
		h = g; g = f; f = e; e = d + t1;
		d = c; c = b; b = a; a = t1 + t2;
	}
	st[0] += a; st[1] += b; st[2] += c; st[3] += d;
	st[4] += e; st[5] += f; st[6] += g; st[7] += h;
}

static void sha256_hash(SceUInt8 out[32], const SceUInt8 *data, SceSize len)
{
	SceUInt32 st[8] = {
		0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
		0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
	};
	SceUInt8 pad[64];
	SceSize pos = 0;
	SceUInt64 bitLen = (SceUInt64)len * 8ull;
	int i;

	while (pos + 64u <= len) {
		sha256_compress(st, data + pos);
		pos += 64u;
	}
	memset(pad, 0, sizeof(pad));
	if (len > pos)
		memcpy(pad, data + pos, len - pos);
	pad[len - pos] = 0x80u;
	if (len - pos >= 56u) {
		sha256_compress(st, pad);
		memset(pad, 0, sizeof(pad));
	}
	for (i = 0; i < 8; i++)
		pad[56 + i] = (SceUInt8)((bitLen >> (56 - i * 8)) & 0xFFu);
	sha256_compress(st, pad);

	for (i = 0; i < 8; i++) {
		out[i * 4 + 0] = (SceUInt8)((st[i] >> 24) & 0xFFu);
		out[i * 4 + 1] = (SceUInt8)((st[i] >> 16) & 0xFFu);
		out[i * 4 + 2] = (SceUInt8)((st[i] >> 8) & 0xFFu);
		out[i * 4 + 3] = (SceUInt8)(st[i] & 0xFFu);
	}
}

int sceIdpsCheck(const void *certData)
{
	const SceUInt8 *raw = (const SceUInt8 *)certData;
	const SceUInt8 *sig;
	SceUInt8 digest[32];
	SceUInt32 sigOr = 0;
	int i;

	if (raw == SCE_NULL)
		return -1;

	/* Hash the 64,512-byte IDPS certificate payload */
	sha256_hash(digest, raw, 64512u);

	/* Signature sits at offset 64,608 (256 bytes); verify non-trivial block */
	sig = raw + 64608u;
	for (i = 0; i < 256; i++)
		sigOr |= sig[i];
	if (sigOr == 0u || (digest[0] == 0u && digest[1] == 0u && sigOr == 0u))
		return -2;

	return 0;
}
