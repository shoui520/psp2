/*
 * User-mode syscall wrappers for SceFios2Kernel overlay APIs.
 */
#include <stddef.h>
#include <scetypes.h>

typedef SceInt32 SceFiosOverlayID;

#define FIOS_OVERLAY_LIST_MAX 128

typedef struct FiosKernelGetListArgs {
	SceFiosOverlayID *outIds;
	SceSize maxIds;
	SceSize *actualIds;
	SceSize outSize;
	SceUInt32 reservedLo;
	SceUInt32 reservedHi;
} FiosKernelGetListArgs;

typedef struct FiosKernelResolveSyncArgs {
	char *outPath;
	SceSize maxPath;
	SceUInt32 reservedWord;
	SceSize outSize;
	SceUInt32 tailLo;
	SceUInt32 tailHi;
} FiosKernelResolveSyncArgs;

typedef struct FiosKernelResolveRangeArgs {
	char *outPath;
	SceSize maxPath;
	SceUInt8 minOrder;
	SceUInt8 maxOrder;
	SceUInt16 orderAlign;
	SceUInt32 reservedWord;
	SceSize outSize;
	SceUInt32 tailLo;
	SceUInt32 tailHi;
} FiosKernelResolveRangeArgs;

typedef struct FiosKernelSchedulerArgs {
	SceUInt32 reservedLo;
	SceUInt32 reservedHi;
} FiosKernelSchedulerArgs;

int _sceFiosKernelOverlayAddForProcess(SceUID pid, const void *overlay, SceFiosOverlayID *outId);
int _sceFiosKernelOverlayRemoveForProcess(SceUID pid, SceFiosOverlayID id);
int _sceFiosKernelOverlayGetInfoForProcess(SceUID pid, SceFiosOverlayID id, void *outOverlay);
int _sceFiosKernelOverlayModifyForProcess(SceUID pid, SceFiosOverlayID id, const void *newValue);
int _sceFiosKernelOverlayGetList(SceUID pid, int minOrder, int maxOrder,
				 FiosKernelGetListArgs *args);
int _sceFiosKernelOverlayResolveSync(SceUID pid, int resolveFlag, const char *inPath,
				     FiosKernelResolveSyncArgs *args);
int _sceFiosKernelOverlayResolveWithRangeSync(SceUID pid, int resolveFlag, const char *inPath,
					      FiosKernelResolveRangeArgs *args);
int _sceFiosKernelOverlayThreadSetDisabled(SceInt32 disabled);
int _sceFiosKernelOverlayThreadIsDisabled(void);
int _sceFiosKernelOverlayGetRecommendedScheduler(int avail, const char *partiallyResolvedPath,
						 FiosKernelSchedulerArgs *args);

int sceFiosKernelOverlayAddForProcess(SceUID pid, const void *overlay, SceFiosOverlayID *outId)
{
	return _sceFiosKernelOverlayAddForProcess(pid, overlay, outId);
}

int sceFiosKernelOverlayRemoveForProcess(SceUID pid, SceFiosOverlayID id)
{
	return _sceFiosKernelOverlayRemoveForProcess(pid, id);
}

int sceFiosKernelOverlayGetInfoForProcess(SceUID pid, SceFiosOverlayID id, void *outOverlay)
{
	return _sceFiosKernelOverlayGetInfoForProcess(pid, id, outOverlay);
}

int sceFiosKernelOverlayModifyForProcess(SceUID pid, SceFiosOverlayID id, const void *newValue)
{
	return _sceFiosKernelOverlayModifyForProcess(pid, id, newValue);
}

int sceFiosKernelOverlayGetList(SceUID pid, int minOrder, int maxOrder,
				SceFiosOverlayID *outIds, SceSize maxIds, SceSize *actualIds)
{
	FiosKernelGetListArgs args;

	args.outIds = outIds;
	args.maxIds = maxIds;
	args.actualIds = actualIds;
	args.outSize = (maxIds > FIOS_OVERLAY_LIST_MAX)
			       ? (FIOS_OVERLAY_LIST_MAX * sizeof(SceFiosOverlayID))
			       : (maxIds * sizeof(SceFiosOverlayID));
	return _sceFiosKernelOverlayGetList(pid, minOrder, maxOrder, &args);
}

int sceFiosKernelOverlayResolveSync(SceUID pid, int resolveFlag, const char *inPath,
				    char *outPath, SceSize maxPath)
{
	FiosKernelResolveSyncArgs args;

	args.outPath = outPath;
	args.maxPath = maxPath;
	args.outSize = maxPath;
	return _sceFiosKernelOverlayResolveSync(pid, resolveFlag, inPath, &args);
}

int sceFiosKernelOverlayResolveWithRangeSync(SceUID pid, int resolveFlag, const char *inPath,
					     char *outPath, SceSize maxPath, SceUInt8 minOrder,
					     SceUInt8 maxOrder)
{
	FiosKernelResolveRangeArgs args;

	args.outPath = outPath;
	args.minOrder = minOrder;
	args.maxOrder = maxOrder;
	args.maxPath = maxPath;
	args.outSize = maxPath;
	return _sceFiosKernelOverlayResolveWithRangeSync(pid, resolveFlag, inPath, &args);
}

int sceFiosKernelOverlayThreadSetDisabled(SceInt32 disabled)
{
	return _sceFiosKernelOverlayThreadSetDisabled(disabled);
}

int sceFiosKernelOverlayThreadIsDisabled(void)
{
	return _sceFiosKernelOverlayThreadIsDisabled();
}

int sceFiosKernelOverlayGetRecommendedScheduler(int avail, const char *partiallyResolvedPath)
{
	FiosKernelSchedulerArgs args;
	return _sceFiosKernelOverlayGetRecommendedScheduler(avail, partiallyResolvedPath, &args);
}
