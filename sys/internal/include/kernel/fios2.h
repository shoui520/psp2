/*
 * SceFios2Kernel: the kernel's FIOS2 overlays, as other modules use them (appmgr mounts
 * application paths with them, iofilemgr resolves paths through them).
 */
#pragma once

#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr_dirent.h>
#include <kernel/iofilemgr_stat.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the SDK's fios2_types.h */
typedef int32_t SceFiosOverlayID;

typedef enum SceFiosOverlayLimits {
	SCE_FIOS_OVERLAY_POINT_MAX = 292	/* an overlay's src and dst, with the NUL */
} SceFiosOverlayLimits;

typedef enum SceFiosOverlayType {
	SCE_FIOS_OVERLAY_TYPE_OPAQUE      = 0,	/* src replaces dst */
	SCE_FIOS_OVERLAY_TYPE_TRANSLUCENT = 1,	/* reads src, then dst; writes dst */
	SCE_FIOS_OVERLAY_TYPE_NEWER       = 2,	/* reads the newer of src and dst; writes dst */
	SCE_FIOS_OVERLAY_TYPE_WRITABLE    = 3	/* reads src, then dst; writes src */
} SceFiosOverlayType;

/*
 * The SDK's SceFiosOverlay. Its reserved bytes are the kernel's: the lengths of the
 * normalized paths and the process the overlay belongs to (-1: every process).
 */
typedef struct SceFiosOverlay {
	uint8_t type;			/* SceFiosOverlayType */
	uint8_t order;
	uint16_t dst_len;
	uint16_t src_len;
	uint16_t reserved;
	SceUID pid;
	SceFiosOverlayID id;
	char dst[SCE_FIOS_OVERLAY_POINT_MAX];
	char src[SCE_FIOS_OVERLAY_POINT_MAX];
} SceFiosOverlay;

_Static_assert(sizeof(SceFiosOverlay) == 0x258, "SceFiosOverlay");

/* a directory handle listing a directory with the overlays merged in */
typedef struct SceFiosKernelDH SceFiosKernelDH;

/* vitasdk: ksceFiosKernelOverlayAdd */
int sceFiosKernelOverlayAddForDriver(SceFiosOverlay *overlay, SceFiosOverlayID *outId);
/* vitasdk: ksceFiosKernelOverlayAddForProcess */
int sceFiosKernelOverlayAddForProcessForDriver(SceUID pid, SceFiosOverlay *overlay, SceFiosOverlayID *outId);
/* vitasdk: ksceFiosKernelOverlayRemove */
int sceFiosKernelOverlayRemoveForDriver(SceFiosOverlayID id);
/* vitasdk: ksceFiosKernelOverlayRemoveForProcess */
int sceFiosKernelOverlayRemoveForProcessForDriver(SceUID pid, SceFiosOverlayID id);
/* vitasdk: ksceFiosKernelOverlayGetInfo */
int sceFiosKernelOverlayGetInfoForDriver(SceFiosOverlayID id, SceFiosOverlay *outOverlay);
/* vitasdk: ksceFiosKernelOverlayGetInfoForProcess */
int sceFiosKernelOverlayGetInfoForProcessForDriver(SceUID pid, SceFiosOverlayID id, SceFiosOverlay *outOverlay);
/* vitasdk: ksceFiosKernelOverlayModify */
int sceFiosKernelOverlayModifyForDriver(SceFiosOverlayID id, SceFiosOverlay *overlay);
/* vitasdk: ksceFiosKernelOverlayModifyForProcess */
int sceFiosKernelOverlayModifyForProcessForDriver(SceUID pid, SceFiosOverlayID id, SceFiosOverlay *overlay);
/* vitasdk: ksceFiosKernelOverlayGetList */
int sceFiosKernelOverlayGetListForDriver(SceUID pid, unsigned int minOrder, unsigned int maxOrder,
				     SceFiosOverlayID *outIds, SceSize maxIds, SceSize *outCount);
/* vitasdk: ksceFiosKernelOverlayResolveSync */
int sceFiosKernelOverlayResolveSyncForDriver(SceUID pid, int resolveFlag, const char *inPath, char *outPath,
				     SceSize maxPath);
/* vitasdk: ksceFiosKernelOverlayResolveWithRangeSync */
int sceFiosKernelOverlayResolveWithRangeSyncForDriver(SceUID pid, int resolveFlag, const char *inPath,
				     char *outPath, SceSize maxPath, uint8_t minOrder,
				     uint8_t maxOrder);
/* vitasdk: ksceFiosKernelOverlayThreadSetDisabled */
int sceFiosKernelOverlayThreadSetDisabledForDriver(int disabled);
int sceFiosKernelOverlayThreadIsDisabledForDriver(void);	/* vitasdk: ksceFiosKernelOverlayThreadIsDisabled */
/* vitasdk: ksceFiosKernelOverlayGetRecommendedScheduler */
int sceFiosKernelOverlayGetRecommendedSchedulerForDriver(int avail, const char *path);
int sceFiosKernelOverlayDHOpenSyncForDriver(SceFiosKernelDH **outDH, const char *path, unsigned int minOrder,
				     unsigned int maxOrder);
int sceFiosKernelOverlayDHReadSyncForDriver(SceFiosKernelDH *dh, SceIoDirent *dirent);
int sceFiosKernelOverlayDHCloseSyncForDriver(SceFiosKernelDH *dh);
int sceFiosKernelOverlayDHStatSyncForDriver(SceFiosKernelDH *dh, SceIoStat *stat);
int sceFiosKernelOverlayDHChstatSyncForDriver(SceFiosKernelDH *dh, SceIoStat *stat, int bits);
int sceFiosKernelOverlayDHSyncSyncForDriver(SceFiosKernelDH *dh, int flag);

#ifdef __cplusplus
}
#endif
