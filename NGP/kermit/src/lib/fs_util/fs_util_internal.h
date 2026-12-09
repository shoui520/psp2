/*
 * NGP/kermit/src/lib/fs_util/fs_util_internal.h
 *
 * Internal declarations for Sony's SceFsUtil static library
 * (FAT12/FAT16/FAT32/exFAT formatter and NGP/SD MBR builder).
 *
 * SDK 4.000.000 (debug build) compiles full diagnostic logging;
 * SDK 3.650.011 (release build, KERMIT_FW_365) strips diagnostic prints.
 */

#ifndef NGP_KERMIT_FS_UTIL_INTERNAL_H
#define NGP_KERMIT_FS_UTIL_INTERNAL_H

#include "libpd.h"

#define FSUTIL_ERR_EINVAL      ((int)0x80010016u)
#define FSUTIL_ERR_ENOSPC      ((int)0x8001001Cu)
#define FSUTIL_ERR_ENOTSUP     ((int)0x80010086u)

#define FSUTIL_TYPE_AUTO       0u
#define FSUTIL_TYPE_FAT12      1u
#define FSUTIL_TYPE_FAT16      2u
#define FSUTIL_TYPE_FAT32      3u
#define FSUTIL_TYPE_EXFAT      4u

#define FSUTIL_SECTOR_SIZE     512u
#define FSUTIL_UPCASE_BYTES    5836u

#ifdef KERMIT_FW_365
#define FSUTIL_DBG(fmt, ...)   ((void)0)
#else
#define FSUTIL_DBG(fmt, ...)   printf(fmt, ##__VA_ARGS__)
#endif

typedef struct FsUtilDeviceInfo {
	SceUInt32 startLba;
	SceUInt32 sectorCount;
	SceUInt32 blockSize;
	SceUInt32 reserved;
} FsUtilDeviceInfo;

typedef struct FsUtilFormatCtx {
	const PdFatFormatParams *params;
	SceUID     fd;
	SceUInt64  volumeBytes;
	SceUInt64  totalSectors;
	SceUInt32  hiddenSectors;
	SceUInt32  sectorSize;
	SceUInt32  clusterSize;
	SceUInt32  sectorsPerCluster;
	SceUInt32  reservedSectors;
	SceUInt32  fatSectors;
	SceUInt32  clusterCount;
	SceUInt32  rootCluster;
	SceUInt32  rootDirEntries;
	SceUInt8   numFats;
	SceUInt8   fsType;
	SceUInt8   pad[2];
} FsUtilFormatCtx;

static inline void fsutil_put_u16_le(SceUInt8 *p, SceUInt16 v)
{
	p[0] = (SceUInt8)(v & 0xFFu);
	p[1] = (SceUInt8)((v >> 8) & 0xFFu);
}

static inline void fsutil_put_u32_le(SceUInt8 *p, SceUInt32 v)
{
	p[0] = (SceUInt8)(v & 0xFFu);
	p[1] = (SceUInt8)((v >> 8) & 0xFFu);
	p[2] = (SceUInt8)((v >> 16) & 0xFFu);
	p[3] = (SceUInt8)((v >> 24) & 0xFFu);
}

static inline void fsutil_put_u64_le(SceUInt8 *p, SceUInt64 v)
{
	fsutil_put_u32_le(p, (SceUInt32)(v & 0xFFFFFFFFu));
	fsutil_put_u32_le(p + 4, (SceUInt32)(v >> 32));
}

int fsutil_write_at(SceUID fd, SceOff byteOffset, const void *buf, SceSize size);
int fsutil_zero_range(SceUID fd, SceOff byteOffset, SceSize size, void *scratch, SceSize scratchSize);

/* exfat_format.c */
SceUInt32 fsutil_exfat_cluster_count(SceUInt64 volumeBytes, SceUInt32 clusterSize,
                                     SceUInt32 sectorSize, SceUInt32 hiddenSectors,
                                     SceUInt32 reservedAlign, SceUInt32 fatAlign);
int       fsutil_format_exfat(FsUtilFormatCtx *ctx, void *workBuf, SceSize workBufSize);

/* mbr.c */
int fsutil_get_device_info(const char *devName, FsUtilDeviceInfo *outInfo);
int fsutil_device_format(const char *devName);
int fsutil_prepare_mbr(const char *devName, SceUInt8 partType, void *mbrBuf,
                       SceSize bufSize, SceUInt64 volumeSize);
int fsutil_prepare_rm_mbr(const char *devName, SceUID fd, SceUInt64 volumeSize,
                          SceUInt32 sectorSize, void *mbrBuf, SceUInt32 bufSize);

#endif /* NGP_KERMIT_FS_UTIL_INTERNAL_H */
