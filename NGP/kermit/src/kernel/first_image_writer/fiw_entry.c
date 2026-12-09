/*
 * SceSblFirstImageWriter: usermode syscall exports (SceSblFirstImageWriter),
 * kernel driver exports (SceSblFirstImageWriterForDriver), and module lifecycle.
 */

#include "fiw_private.h"

/* ===== SceSblFirstImageWriter (user syscalls) ===== */

int sceSblFIWAllocateForUser(SceOff length, void **userBaseOut)
{
	void *kernelBase = SCE_NULL;
	void *userBase = SCE_NULL;
	int ret;

	if (!sceSblACMgrIsSystemProgramForKernel(0))
		return SCE_SBL_FIW_ERROR_PERM;
	ret = fiwAllocateBuffer(length, &kernelBase);
	if (ret == 0) {
		ret = fiwLookupUserAddr(kernelBase, &userBase);
		if (ret == 0)
			return sceKernelCopyToUser(userBaseOut, &userBase, sizeof(userBase));
	}
	return ret;
}

int sceSblFIWReleaseForUser(void *userBase)
{
	void *kernelBase = SCE_NULL;
	int ret;

	if (!sceSblACMgrIsSystemProgramForKernel(0))
		return SCE_SBL_FIW_ERROR_PERM;
	ret = fiwLookupKernelAddr(userBase, &kernelBase);
	if (ret == 0)
		return fiwReleaseBuffer(kernelBase);
	return ret;
}

int sceSblFIWReadForUser(SceUInt32 sectorPos, SceUInt32 nSector, void *userBase)
{
	void *kernelBase;
	int ret;

	if (!sceSblACMgrIsSystemProgramForKernel(0))
		return SCE_SBL_FIW_ERROR_PERM;
	ret = fiwLookupKernelAddr(userBase, &kernelBase);
	if (ret == 0)
		return fiwReadDevice((SceOff)(sectorPos << 9), (SceOff)(nSector << 9), kernelBase);
	return ret;
}

int sceSblFIWWriteForUser(SceUInt32 sectorPos, SceUInt32 nSector, void *userBase)
{
	void *kernelBase;
	int ret;

	if (!sceSblACMgrIsSystemProgramForKernel(0))
		return SCE_SBL_FIW_ERROR_PERM;
	ret = fiwLookupKernelAddr(userBase, &kernelBase);
	if (ret == 0)
		return fiwWriteDevice((SceOff)(sectorPos << 9), (SceOff)(nSector << 9), kernelBase);
	return ret;
}

int sceSblFIWGetstatForUser(SceIoStatRaw *userStat)
{
	SceIoStatRaw stat;
	int ret;

	ret = fiwGetDeviceStat(&stat);
	if (ret == 0)
		return sceKernelCopyToUser(userStat, &stat, sizeof(stat));
	return ret;
}

int sceSblFIWDoPersonalizeForUser(void *userBase)
{
	void *kernelBase;
	int ret;

	if (!sceSblACMgrIsSystemProgramForKernel(0))
		return SCE_SBL_FIW_ERROR_PERM;
	ret = fiwLookupKernelAddr(userBase, &kernelBase);
	if (ret == 0)
		return fiwDoPersonalize((SceSlb2Header *)kernelBase);
	return ret;
}

int sceSblFIWShutdownForUser(void)
{
	if (!sceSblACMgrIsSystemProgramForKernel(0))
		return SCE_SBL_FIW_ERROR_PERM;
	return fiwShutdown();
}

int sceSblFIWReadNVSForUser(SceUInt32 offset, void *data, SceSize length)
{
	SceUInt8 kbuf[0x20];
	int ret;

	if (data == SCE_NULL || length == 0 || length > sizeof(kbuf))
		return SCE_SBL_FIW_ERROR_INVAL;
	ret = fiwReadNvs(offset, kbuf, length);
	if (ret == 0)
		return sceKernelCopyToUser(data, kbuf, length);
	return ret;
}

int sceSblFIWWriteNVSForUser(SceUInt32 offset, const void *data, SceSize length)
{
	SceUInt8 kbuf[0x20];
	int ret;

	if (data == SCE_NULL || length == 0 || length > sizeof(kbuf))
		return SCE_SBL_FIW_ERROR_INVAL;
	ret = sceKernelCopyFromUser(kbuf, data, length);
	if (ret == 0)
		return fiwWriteNvs(offset, kbuf, length);
	return ret;
}

int sceSblFIWSetPSLedForUser(SceBool enable)
{
	return fiwSetPsLed(enable);
}

/* ===== SceSblFirstImageWriterForDriver (kernel exports) ===== */

int sceSblFIWAllocateForDriver(SceOff length, void **base)
{
	return fiwAllocateBuffer(length, base);
}

int sceSblFIWReleaseForDriver(void *base)
{
	return fiwReleaseBuffer(base);
}

int sceSblFIWReadForDriver(SceUInt32 sectorPos, SceUInt32 nSector, void *data)
{
	return fiwReadDevice((SceOff)(sectorPos << 9), (SceOff)(nSector << 9), data);
}

int sceSblFIWWriteForDriver(SceUInt32 sectorPos, SceUInt32 nSector, const void *data)
{
	return fiwWriteDevice((SceOff)(sectorPos << 9), (SceOff)(nSector << 9), data);
}

int sceSblFIWGetstatForDriver(SceIoStatRaw *stat)
{
	return fiwGetDeviceStat(stat);
}

int sceSblFIWDoPersonalizeForDriver(void *data)
{
	return fiwDoPersonalize((SceSlb2Header *)data);
}

int sceSblFIWShutdownForDriver(void)
{
	return fiwShutdown();
}

int sceSblFIWReadNVSForDriver(SceUInt32 offset, void *data, SceSize length)
{
	return fiwReadNvs(offset, data, length);
}

int sceSblFIWWriteNVSForDriver(SceUInt32 offset, const void *data, SceSize length)
{
	return fiwWriteNvs(offset, data, length);
}

int sceSblFIWSetPSLedForDriver(SceBool enable)
{
	return fiwSetPsLed(enable);
}

/* ===== SceSblFirstImageWriter (eMMC partitioning & NAND firmware syscalls) ===== */

int sceSblFIWIsSupportPartitioningForUser(SceUInt64 *resultOut)
{
	SceUInt64 unitSize = 0;
	int supported;

	if (resultOut == SCE_NULL)
		return 0;
	supported = fiwIsSupportPartitioning(&unitSize);
	if (sceKernelCopyToUser(resultOut, &unitSize, sizeof(unitSize)) != 0)
		return 0;
	return supported;
}

int sceSblFIWConfigurePartitionsForUser(const SceSblFIWGpPartitionConfig *gpCfg,
					const SceSblFIWEnhancedAreaConfig *enhCfg)
{
	SceSblFIWGpPartitionConfig kGp;
	SceSblFIWEnhancedAreaConfig kEnh;
	int ret;

	if (gpCfg == SCE_NULL || enhCfg == SCE_NULL)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;
	ret = sceKernelCopyFromUser(&kGp, gpCfg, sizeof(kGp));
	if (ret == 0) {
		ret = sceKernelCopyFromUser(&kEnh, enhCfg, sizeof(kEnh));
		if (ret == 0)
			return fiwConfigurePartitions(&kGp, &kEnh);
	}
	return ret;
}

int sceSblFIWCheckPartitionInfoForUser(const SceSblFIWGpPartitionConfig *gpCfg,
				       const SceSblFIWEnhancedAreaConfig *enhCfg)
{
	SceSblFIWGpPartitionConfig kGp;
	SceSblFIWEnhancedAreaConfig kEnh;
	int ret;

	if (gpCfg == SCE_NULL || enhCfg == SCE_NULL)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;
	ret = sceKernelCopyFromUser(&kGp, gpCfg, sizeof(kGp));
	if (ret == 0) {
		ret = sceKernelCopyFromUser(&kEnh, enhCfg, sizeof(kEnh));
		if (ret == 0)
			return fiwCheckPartitionInfo(&kGp, &kEnh);
	}
	return ret;
}

int sceSblFIWGetVendorIdForUser(SceUInt8 *pVendorId)
{
	SceUInt8 vendorId;
	int ret;

	ret = fiwGetVendorId(&vendorId);
	if (ret == 0)
		return sceKernelCopyToUser(pVendorId, &vendorId, sizeof(vendorId));
	return ret;
}

int sceSblFIWGetCIDForUser(void *pCid, SceSize length)
{
	SceUInt8 cid[16];
	int ret;

	if (pCid == SCE_NULL || length < sizeof(cid))
		return SCE_SBL_FIW_ERROR_INVAL;
	ret = fiwGetCid(cid, sizeof(cid));
	if (ret == 0)
		return sceKernelCopyToUser(pCid, cid, sizeof(cid));
	return ret;
}

int sceSblFIWNandFirmInitUpdateForUser(void)
{
	return fiwNandFirmInitUpdate();
}

int sceSblFIWNandFirmGetVersionForUser(SceUInt32 *result1, SceUInt32 *result2)
{
	SceUInt32 ver1, ver2;
	int ret;

	ret = fiwNandFirmGetVersion(&ver1, &ver2);
	if (ret == 0) {
		ret = sceKernelCopyToUser(result1, &ver1, sizeof(ver1));
		if (ret == 0)
			return sceKernelCopyToUser(result2, &ver2, sizeof(ver2));
	}
	return ret;
}

int sceSblFIWNandFirmDoUpdateForUser(const void *data, SceSize length)
{
	void *kernelAddr = SCE_NULL;
	SceSize mappedSize = 0;
	SceSize offset = 0;
	SceUID mapUid;
	int ret;

	if (data == SCE_NULL || length == 0)
		return SCE_SBL_FIW_ERROR_INVAL;
	ret = sceKernelIsAccessibleRangeProc(0, 0x10, data, length);
	if (ret < 0)
		return ret;
	mapUid = sceKernelUserMap("SceSblFIWNandFirm", 1, data, length,
				  &kernelAddr, &mappedSize, &offset);
	if (mapUid < 0)
		return mapUid;
	ret = fiwNandFirmDoUpdate((const SceUInt8 *)kernelAddr + offset, length);
	sceKernelUserUnmap(mapUid, data, length);
	return ret;
}

/* ===== Module lifecycle ===== */

int module_start(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	fiwInit();
	fiwPowerClockInit();
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	fiwPowerClockFini();
	fiwFini();
	return SCE_KERNEL_START_SUCCESS;
}
