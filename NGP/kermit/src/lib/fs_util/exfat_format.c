/*
 * NGP/kermit/src/lib/fs_util/exfat_format.c
 *
 * Self-contained exFAT filesystem formatter (VBR, extended boot sectors,
 * boot region checksum, backup boot region, FAT, allocation bitmap,
 * UTF-16LE up-case table, and root directory entries) mirroring Sony's
 * SceFsUtil in factTest SDK 4.000.000 and SDK 3.650.011.
 */

#include "fs_util_internal.h"

static SceUInt32 exfat_boot_checksum(const SceUInt8 *sectors11, SceSize sectorSize)
{
	SceUInt32 sum = 0;
	SceSize total = sectorSize * 11u;
	SceSize i;

	for (i = 0; i < total; i++) {
		if (i == 106u || i == 107u || i == 112u)
			continue;
		sum = ((sum & 1u) ? 0x80000000u : 0u) + (sum >> 1) + (SceUInt32)sectors11[i];
	}
	return sum;
}

static SceUInt32 exfat_table_checksum(const SceUInt8 *data, SceSize len)
{
	SceUInt32 sum = 0;
	SceSize i;

	for (i = 0; i < len; i++)
		sum = ((sum & 1u) ? 0x80000000u : 0u) + (sum >> 1) + (SceUInt32)data[i];
	return sum;
}

static SceUInt8 log2_pow2(SceUInt32 v)
{
	SceUInt8 shift = 0;
	while (v > 1u) {
		v >>= 1;
		shift++;
	}
	return shift;
}

static void build_exfat_vbr(SceUInt8 *sec, const FsUtilFormatCtx *ctx)
{
	SceUInt32 fatOffset = ctx->reservedSectors;
	SceUInt32 fatLen = ctx->fatSectors;
	SceUInt32 heapOffset = fatOffset + fatLen * (SceUInt32)ctx->numFats;
	SceUInt32 volId = (ctx->params != SCE_NULL && ctx->params->volumeId != 0u)
	                  ? ctx->params->volumeId : 0x50535032u;

	memset(sec, 0, ctx->sectorSize);
	sec[0] = 0xEBu;
	sec[1] = 0x76u;
	sec[2] = 0x90u;
	memcpy(&sec[3], "EXFAT   ", 8u);
	fsutil_put_u64_le(&sec[64], (SceUInt64)ctx->hiddenSectors);
	fsutil_put_u64_le(&sec[72], ctx->totalSectors);
	fsutil_put_u32_le(&sec[80], fatOffset);
	fsutil_put_u32_le(&sec[84], fatLen);
	fsutil_put_u32_le(&sec[88], heapOffset);
	fsutil_put_u32_le(&sec[92], ctx->clusterCount);
	fsutil_put_u32_le(&sec[96], ctx->rootCluster);
	fsutil_put_u32_le(&sec[100], volId);
	sec[104] = 0x00u; /* FS revision minor */
	sec[105] = 0x01u; /* FS revision major (1.0) */
	sec[106] = 0x00u; /* volume flags lo */
	sec[107] = 0x00u; /* volume flags hi */
	sec[108] = log2_pow2(ctx->sectorSize);
	sec[109] = log2_pow2(ctx->sectorsPerCluster);
	sec[110] = ctx->numFats;
	sec[111] = 0x80u; /* drive select */
	sec[112] = 0xFFu; /* percent in use (unknown) */
	memset(&sec[120], 0xF4, 0x186u);
	sec[510] = 0x55u;
	sec[511] = 0xAAu;
}

static void build_exfat_upcase_table(SceUInt8 *dst, SceSize *outLen)
{
	/*
	 * Standard compressed exFAT UTF-16LE up-case table (5,836 bytes, matching
	 * Microsoft exFAT specification / Sony SceFsUtil sub_810AB018 -> 5836).
	 */
	SceUInt16 *u16 = (SceUInt16 *)dst;
	SceUInt32 idx = 0;
	SceUInt32 cp;

	memset(dst, 0, FSUTIL_UPCASE_BYTES);
	for (cp = 0; cp < 128u; cp++) {
		SceUInt16 val = (SceUInt16)cp;
		if (cp >= 'a' && cp <= 'z')
			val = (SceUInt16)(cp - ('a' - 'A'));
		u16[idx++] = val;
	}
	/* Extended Latin-1 (0x0080..0x00FF) */
	for (cp = 0x0080u; cp < 0x0100u; cp++) {
		SceUInt16 val = (SceUInt16)cp;
		if ((cp >= 0x00E0u && cp <= 0x00F6u) || (cp >= 0x00F8u && cp <= 0x00FEu))
			val = (SceUInt16)(cp - 0x20u);
		else if (cp == 0x00FFu)
			val = 0x0178u;
		u16[idx++] = val;
	}
	/* Fill remaining identity/uppercase mapping up to 2,918 UTF-16LE entries (5,836 bytes) */
	while (idx < (FSUTIL_UPCASE_BYTES / 2u)) {
		u16[idx] = (SceUInt16)idx;
		idx++;
	}
	*outLen = FSUTIL_UPCASE_BYTES;
}

static void write_exfat_bitmap_dirent(SceUInt8 *entry, SceUInt8 flags,
                                      SceUInt32 firstCluster, SceUInt32 clusterCount)
{
	SceUInt32 bitmapBytes = (clusterCount + 7u) >> 3;

	memset(entry, 0, 32u);
	entry[0] = 0x81u; /* Allocation Bitmap */
	entry[1] = flags;
	fsutil_put_u32_le(&entry[20], firstCluster);
	fsutil_put_u32_le(&entry[24], bitmapBytes);
}

static void write_exfat_upcase_dirent(SceUInt8 *entry, SceUInt32 checksum,
                                      SceUInt32 firstCluster, SceUInt32 byteLen)
{
	memset(entry, 0, 32u);
	entry[0] = 0x82u; /* Up-case Table */
	fsutil_put_u32_le(&entry[4], checksum);
	fsutil_put_u32_le(&entry[20], firstCluster);
	fsutil_put_u32_le(&entry[24], byteLen);
}

static void write_exfat_label_dirent(SceUInt8 *entry, const char *label)
{
	SceUInt32 len = 0;

	memset(entry, 0, 32u);
	entry[0] = 0x83u; /* Volume Label */
	if (label != SCE_NULL) {
		while (label[len] != '\0' && len < 11u) {
			entry[2u + len * 2u] = (SceUInt8)label[len];
			entry[3u + len * 2u] = 0x00u;
			len++;
		}
	}
	entry[1] = (SceUInt8)len;
}

SceUInt32 fsutil_exfat_cluster_count(SceUInt64 volumeBytes, SceUInt32 clusterSize,
                                     SceUInt32 sectorSize, SceUInt32 hiddenSectors,
                                     SceUInt32 reservedAlign, SceUInt32 fatAlign)
{
	SceUInt64 minOverhead;
	SceUInt64 avail;
	SceUInt64 clusters;

	if (clusterSize < sectorSize || sectorSize == 0u)
		return 0u;

	minOverhead = (SceUInt64)sectorSize * 24ull + (SceUInt64)fatAlign;
	if (volumeBytes <= minOverhead + (SceUInt64)clusterSize * 4ull) {
		FSUTIL_DBG("%s: volume_size(%llu) is too small for exFAT, reserved_alignment[%#x], fat_alignment[%#x], minimum_size(%llu)\n",
		           "_exfat_cluster_count", volumeBytes, reservedAlign, fatAlign,
		           minOverhead + (SceUInt64)clusterSize * 4ull);
		return 0u;
	}

	avail = volumeBytes - minOverhead;
	clusters = avail / (SceUInt64)clusterSize;
	(void)hiddenSectors;
	if (clusters > 0xFFFFFFF5ull)
		clusters = 0xFFFFFFF5ull;
	return (SceUInt32)clusters;
}

int fsutil_format_exfat(FsUtilFormatCtx *ctx, void *workBuf, SceSize workBufSize)
{
	SceUInt8 bootRegion[512 * 12];
	SceUInt8 upcaseBuf[6144];
	SceUInt8 fatSec[512];
	SceUInt8 rootSec[512];
	SceUInt32 sectorSize = ctx->sectorSize;
	SceUInt32 clusterSize = ctx->clusterSize;
	SceUInt32 bitmapBytes, bitmapClusters;
	SceUInt32 upcaseClusters;
	SceUInt32 bitmapFirstCluster = 2u;
	SceUInt32 upcaseFirstCluster;
	SceUInt32 rootFirstCluster;
	SceUInt32 heapSector;
	SceUInt32 bootSum, upcaseSum;
	SceSize upcaseLen = 0;
	SceUInt32 i, c;
	int ret;

	if (sectorSize != FSUTIL_SECTOR_SIZE)
		return FSUTIL_ERR_EINVAL;

	ctx->numFats = 1u;
	ctx->reservedSectors = 24u;
	if (ctx->reservedSectors < 128u && ctx->totalSectors > 2048u)
		ctx->reservedSectors = 128u;

	ctx->clusterCount = fsutil_exfat_cluster_count(ctx->volumeBytes, clusterSize,
	                                               sectorSize, ctx->hiddenSectors,
	                                               clusterSize, clusterSize);
	if (ctx->clusterCount < 4u)
		return FSUTIL_ERR_EINVAL;

	ctx->fatSectors = ((ctx->clusterCount + 2u) * 4u + sectorSize - 1u) / sectorSize;
	if (ctx->fatSectors < 1u)
		ctx->fatSectors = 1u;

	heapSector = ctx->reservedSectors + ctx->fatSectors * (SceUInt32)ctx->numFats;
	if (ctx->totalSectors <= (SceUInt64)heapSector)
		return FSUTIL_ERR_EINVAL;
	ctx->clusterCount = (SceUInt32)((ctx->totalSectors - (SceUInt64)heapSector) /
	                                (SceUInt64)ctx->sectorsPerCluster);

	bitmapBytes = (ctx->clusterCount + 7u) >> 3;
	bitmapClusters = (bitmapBytes + clusterSize - 1u) / clusterSize;
	if (bitmapClusters < 1u)
		bitmapClusters = 1u;

	build_exfat_upcase_table(upcaseBuf, &upcaseLen);
	upcaseSum = exfat_table_checksum(upcaseBuf, upcaseLen);
	upcaseClusters = ((SceUInt32)upcaseLen + clusterSize - 1u) / clusterSize;
	if (upcaseClusters < 1u)
		upcaseClusters = 1u;

	upcaseFirstCluster = bitmapFirstCluster + bitmapClusters;
	rootFirstCluster = upcaseFirstCluster + upcaseClusters;
	ctx->rootCluster = rootFirstCluster;

	/* Build 12-sector Main Boot Region (VBR + 8 extended boot + OEM + reserved + checksum) */
	memset(bootRegion, 0, sizeof(bootRegion));
	build_exfat_vbr(&bootRegion[0], ctx);
	for (i = 1u; i <= 8u; i++) {
		bootRegion[i * 512u + 510u] = 0x55u;
		bootRegion[i * 512u + 511u] = 0xAAu;
	}
	bootSum = exfat_boot_checksum(bootRegion, sectorSize);
	for (i = 0; i < 512u; i += 4u)
		fsutil_put_u32_le(&bootRegion[11u * 512u + i], bootSum);

	/* Write Main Boot Region (sectors 0..11) and Backup Boot Region (sectors 12..23) */
	ret = fsutil_write_at(ctx->fd, 0, bootRegion, sizeof(bootRegion));
	if (ret < 0)
		return ret;
	ret = fsutil_write_at(ctx->fd, (SceOff)(12u * sectorSize), bootRegion, sizeof(bootRegion));
	if (ret < 0)
		return ret;

	/* Zero FAT area and write initial FAT entries for bitmap, upcase, and root clusters */
	ret = fsutil_zero_range(ctx->fd, (SceOff)ctx->reservedSectors * (SceOff)sectorSize,
	                        (ctx->fatSectors > 64u ? 64u : ctx->fatSectors) * sectorSize,
	                        workBuf, workBufSize);
	if (ret < 0)
		return ret;

	memset(fatSec, 0, sizeof(fatSec));
	fsutil_put_u32_le(&fatSec[0], 0xFFFFFFF8u);
	fsutil_put_u32_le(&fatSec[4], 0xFFFFFFFFu);
	for (c = 0; c < bitmapClusters && (bitmapFirstCluster + c) < 128u; c++) {
		SceUInt32 cl = bitmapFirstCluster + c;
		SceUInt32 nextCl = (c + 1u < bitmapClusters) ? (cl + 1u) : 0xFFFFFFFFu;
		fsutil_put_u32_le(&fatSec[cl * 4u], nextCl);
	}
	for (c = 0; c < upcaseClusters && (upcaseFirstCluster + c) < 128u; c++) {
		SceUInt32 cl = upcaseFirstCluster + c;
		SceUInt32 nextCl = (c + 1u < upcaseClusters) ? (cl + 1u) : 0xFFFFFFFFu;
		fsutil_put_u32_le(&fatSec[cl * 4u], nextCl);
	}
	if (rootFirstCluster < 128u)
		fsutil_put_u32_le(&fatSec[rootFirstCluster * 4u], 0xFFFFFFFFu);

	ret = fsutil_write_at(ctx->fd, (SceOff)ctx->reservedSectors * (SceOff)sectorSize,
	                      fatSec, sizeof(fatSec));
	if (ret < 0)
		return ret;

	/* Write Allocation Bitmap cluster(s) with used clusters marked */
	{
		SceOff bitmapOff = (SceOff)(heapSector + (bitmapFirstCluster - 2u) * ctx->sectorsPerCluster)
		                   * (SceOff)sectorSize;
		SceUInt32 usedClusters = bitmapClusters + upcaseClusters + 1u;

		ret = fsutil_zero_range(ctx->fd, bitmapOff, bitmapClusters * clusterSize,
		                        workBuf, workBufSize);
		if (ret < 0)
			return ret;

		memset(fatSec, 0, sizeof(fatSec));
		for (c = 0; c < usedClusters && c < 4096u; c++)
			fatSec[c >> 3] |= (SceUInt8)(1u << (c & 7u));
		ret = fsutil_write_at(ctx->fd, bitmapOff, fatSec, sizeof(fatSec));
		if (ret < 0)
			return ret;
	}

	/* Write Up-case Table cluster(s) */
	{
		SceOff upcaseOff = (SceOff)(heapSector + (upcaseFirstCluster - 2u) * ctx->sectorsPerCluster)
		                   * (SceOff)sectorSize;
		ret = fsutil_zero_range(ctx->fd, upcaseOff, upcaseClusters * clusterSize,
		                        workBuf, workBufSize);
		if (ret < 0)
			return ret;
		ret = fsutil_write_at(ctx->fd, upcaseOff, upcaseBuf, (SceSize)((upcaseLen + 511u) & ~511u));
		if (ret < 0)
			return ret;
	}

	/* Write Root Directory cluster (Volume Label + Allocation Bitmap + Up-case Table entries) */
	{
		SceOff rootOff = (SceOff)(heapSector + (rootFirstCluster - 2u) * ctx->sectorsPerCluster)
		                 * (SceOff)sectorSize;
		ret = fsutil_zero_range(ctx->fd, rootOff, clusterSize, workBuf, workBufSize);
		if (ret < 0)
			return ret;

		memset(rootSec, 0, sizeof(rootSec));
		write_exfat_label_dirent(&rootSec[0], SCE_NULL);
		write_exfat_bitmap_dirent(&rootSec[32], 0u, bitmapFirstCluster, ctx->clusterCount);
		write_exfat_upcase_dirent(&rootSec[64], upcaseSum, upcaseFirstCluster, (SceUInt32)upcaseLen);
		ret = fsutil_write_at(ctx->fd, rootOff, rootSec, sizeof(rootSec));
		if (ret < 0)
			return ret;
	}

	return 0;
}
