#ifndef NGP_KERMIT_SDK_200_SCE_FS_UTIL_H
#define NGP_KERMIT_SDK_200_SCE_FS_UTIL_H

#include "kermit_types.h"
#include "sce_kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SceFsUtilFormatParam {
	SceUInt64   volumeSize;     /* +0x00 */
	const char *blockDevice;    /* +0x08 */
	void       *workBuf;        /* +0x0C */
	SceUInt32   workBufSize;    /* +0x10 */
	SceUInt32   clusterSize;    /* +0x14 */
	SceUInt32   imageSize;      /* +0x18 */
	SceUInt32   writtenBytes;   /* +0x1C */
	SceUInt32   volumeId;       /* +0x20 */
	const char *volumeLabel;    /* +0x24 */
	SceUInt32   phase;          /* +0x28 */
	SceUInt32   fsType;         /* +0x2C (0=auto, 1=FAT12, 2=FAT16, 3=FAT32, 4=exFAT) */
} SceFsUtilFormatParam;

int       sceFsUtilGetDevSize(const char *dev, SceUInt64 *outTotalBytes, SceUInt64 *outFreeBytes);
SceUInt32 sceFsUtilDateTimeToFat(const SceDateTime *dt);
int       sceFsUtilFatFormat(SceFsUtilFormatParam *param);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SDK_200_SCE_FS_UTIL_H */
