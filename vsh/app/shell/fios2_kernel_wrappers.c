/*
 * fios2_kernel_wrappers.c: SceShell's statically linked user-side SceFios2Kernel
 * overlay syscall wrappers (0x8143F198..0x8143F23A on 3.650.011-TOOL).
 * Note: sceFiosKernelOverlayResolveSync (0x8143F1DC) lives in vshbridge_wrappers.c.
 */
#include <stddef.h>
#include <scetypes.h>

typedef SceInt32 SceFiosOverlayID;

#define FIOS_OVERLAY_LIST_MAX	128

typedef struct FiosKernelGetListArgs {
	SceFiosOverlayID *outIds;
	SceSize maxIds;
	SceSize *actualIds;
	SceSize outSize;
	SceUInt32 reservedLo;
	SceUInt32 reservedHi;
} FiosKernelGetListArgs;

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
int _sceFiosKernelOverlayResolveWithRangeSync(SceUID pid, int resolveFlag, const char *inPath,
					      FiosKernelResolveRangeArgs *args);
int _sceFiosKernelOverlayThreadSetDisabled(SceInt32 disabled);
int _sceFiosKernelOverlayThreadIsDisabled(void);
int _sceFiosKernelOverlayGetRecommendedScheduler(int avail, const char *partiallyResolvedPath,
						 FiosKernelSchedulerArgs *args);

/* 0x8143F198 */
int sceFiosKernelOverlayAddForProcess(SceUID pid, const void *overlay, SceFiosOverlayID *outId)
{
	return _sceFiosKernelOverlayAddForProcess(pid, overlay, outId);
}

/* 0x8143F1A0 */
int sceFiosKernelOverlayRemoveForProcess(SceUID pid, SceFiosOverlayID id)
{
	return _sceFiosKernelOverlayRemoveForProcess(pid, id);
}

/* 0x8143F1A8 */
int sceFiosKernelOverlayGetInfoForProcess(SceUID pid, SceFiosOverlayID id, void *outOverlay)
{
	return _sceFiosKernelOverlayGetInfoForProcess(pid, id, outOverlay);
}

/* 0x8143F1B0 */
int sceFiosKernelOverlayModifyForProcess(SceUID pid, SceFiosOverlayID id, const void *newValue)
{
	return _sceFiosKernelOverlayModifyForProcess(pid, id, newValue);
}

/* 0x8143F1B8 */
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

/* 0x8143F1F4 */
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

/* 0x8143F21C */
int sceFiosKernelOverlayThreadSetDisabled(SceInt32 disabled)
{
	return _sceFiosKernelOverlayThreadSetDisabled(disabled);
}

/* 0x8143F224 */
int sceFiosKernelOverlayThreadIsDisabled(void)
{
	return _sceFiosKernelOverlayThreadIsDisabled();
}

/* 0x8143F22C */
int sceFiosKernelOverlayGetRecommendedScheduler(int avail, const char *partiallyResolvedPath)
{
	FiosKernelSchedulerArgs args;

	return _sceFiosKernelOverlayGetRecommendedScheduler(avail, partiallyResolvedPath, &args);
}

#ifdef FW_TYPE_CEX
typedef struct VshCoredumpCreateArgs {
	const char *title;
	SceSize titleLen;
	int appVer;
	char *outPath;
	SceSize outPathSize;
	SceSize titleIdLenDup;
	SceSize titleLenDup;
	SceSize outPathSizeDup;
} VshCoredumpCreateArgs;

int _vshCoredumpCreateDump(SceUID pid, const char *titleId, SceSize titleIdLen,
			   const VshCoredumpCreateArgs *args);

/* 0x81417DD4 (3.650.011-CEX; TOOL copy lives in vshbridge_wrappers.c) */
int vshCoredumpCreateDump(SceUID pid, const char *titleId, SceSize titleIdLen, const char *title,
			  SceSize titleLen, int appVer, char *outPath, SceSize outPathSize)
{
	VshCoredumpCreateArgs args;

	args.title = title;
	args.titleLen = titleLen;
	args.appVer = appVer;
	args.outPath = outPath;
	args.outPathSize = outPathSize;
	args.titleIdLenDup = titleIdLen;
	args.titleLenDup = titleLen;
	args.outPathSizeDup = outPathSize;
	return _vshCoredumpCreateDump(pid, titleId, titleIdLen, &args);
}
#endif
