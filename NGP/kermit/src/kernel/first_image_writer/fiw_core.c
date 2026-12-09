/*
 * SceSblFirstImageWriter core: SLB2/SLSK personalization via F00D update_service_sm,
 * shared user/kernel buffer table, raw eMMC device I/O, NVS access, PS LED, and shutdown.
 */

#include "fiw_private.h"

int g_fiwSmId = -1;
SceUID g_fiwHeapUid = -1;
int g_fiwNandVendor = -1;

static SceKernelFastMutex g_fiwIoMutex;
static SceKernelFastMutex g_fiwTableMutex;
SceSdifHostInfo g_fiwSdifHostInfo;
static SceSblFIWMemEntry g_fiwMemTable[SCE_FIW_TABLE_SLOTS];

static const char *const g_fiwUserBlockNames[SCE_FIW_TABLE_SLOTS] = {
	"SceSblFIWUser0",
	"SceSblFIWUser1",
	"SceSblFIWUser2",
	"SceSblFIWUser3",
	SCE_NULL,
	SCE_NULL,
	SCE_NULL,
	SCE_NULL
};

static const char *const g_fiwKernelBlockNames[SCE_FIW_TABLE_SLOTS] = {
	"SceSblFIWKernel0",
	"SceSblFIWKernel1",
	"SceSblFIWKernel2",
	"SceSblFIWKernel3",
	SCE_NULL,
	SCE_NULL,
	SCE_NULL,
	SCE_NULL
};

/* 0x90-byte SELF authentication info template for update_service_sm */
static const SceUInt32 g_fiwSmSelfAuthTemplate[0x24] = {
	0x00000001u, 0x28080000u, 0x00000000u, 0x00000000u,
	0x00000080u, 0x00f000c0u, 0x00000000u, 0xffffffffu,
	0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
	0x03800980u, 0x00c30000u, 0x09800000u, 0x00000080u,
	0x00000000u, 0x00000000u, 0x00000000u, 0xffffffffu,
	0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
	0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
	0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
	0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
};

/* Sony hashed SceKernelDebugInfo records from SceSblFirstImageWriter.elf */
static const SceKernelDebugInfo g_dbgStartSm       = { 0x41a87fbdu, 0x62dcd94fu, 0x53fdd746u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgGetMediaType  = { 0x41a87fbdu, 0x06be8cd8u, 0x53fdd746u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgSmNotFound    = { 0x41a87fbdu, 0xe2f6e7b0u, 0x035dafe1u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgSetupSmFail   = { 0x41a87fbdu, 0x1ad83b90u, 0x035dafe1u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgStopSmFail    = { 0x41a87fbdu, 0xd4dd386bu, 0x4ee497e0u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgAllocPaVec    = { 0x41a87fbdu, 0xcb353563u, 0x21665870u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgInitIoMutex   = { 0x41a87fbdu, 0x5257ebfcu, 0xc172efddu, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgInitTblMutex  = { 0x41a87fbdu, 0x58d47e89u, 0xc172efddu, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgFiniTblMutex  = { 0x41a87fbdu, 0x3161af81u, 0x248d26e6u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgCreateHeap    = { 0x41a87fbdu, 0x7eeff91fu, 0xc172efddu, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgFiniIoMutex   = { 0x41a87fbdu, 0xe30e94adu, 0x248d26e6u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgCreatePayload = { 0x41a87fbdu, 0xe751a410u, 0x6cebb08bu, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgLoadSmFail    = { 0x41a87fbdu, 0xa663749eu, 0x6cebb08bu, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgInvokeSlsk    = { 0x41a87fbdu, 0xcbea9ff7u, 0x6cebb08bu, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgSlskResp      = { 0x41a87fbdu, 0xa716e303u, 0x6cebb08bu, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgMemShort1     = { 0x41a87fbdu, 0x35480919u, 0x4e495063u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgGetPaVec1     = { 0x41a87fbdu, 0x5a2f9e73u, 0x4e495063u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgMemShort2     = { 0x41a87fbdu, 0xb43b739du, 0x4e495063u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgGetPaVec2     = { 0x41a87fbdu, 0x194b7031u, 0x4e495063u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgMemShort3     = { 0x41a87fbdu, 0xc5dc36bcu, 0x4e495063u, SCE_NULL, 0, SCE_NULL };
static const SceKernelDebugInfo g_dbgRangeTooLarge = { 0x41a87fbdu, 0x9f04edaeu, 0x4e495063u, SCE_NULL, 0, SCE_NULL };

/* ===== SLB2 / SLSK Personalization ===== */

static int fiwSlb2RenameEntry(SceSlb2Header *slb2, SceSlb2Entry *entries,
			      const char *oldName, const char *newName)
{
	size_t oldLen, newLen;
	SceUInt32 i;

	if (slb2 == SCE_NULL || entries == SCE_NULL || oldName == SCE_NULL || newName == SCE_NULL)
		return SCE_SBL_FIW_ERROR_INVAL;
	oldLen = strnlen(oldName, 32);
	if (oldLen == 32)
		return SCE_SBL_FIW_ERROR_INVAL;
	newLen = strnlen(newName, 32);
	if (newLen == 32)
		return SCE_SBL_FIW_ERROR_INVAL;
	if (slb2->magic != SCE_FIW_SLB2_MAGIC)
		return SCE_SBL_FIW_ERROR_BAD_MAGIC;
	if (slb2->fileCount == 0)
		return SCE_SBL_FIW_ERROR_NOENT;

	for (i = 0; i < slb2->fileCount; i++) {
		if (memcmp(oldName, entries[i].fileName, oldLen) == 0) {
			memset(entries[i].fileName, 0, sizeof(entries[i].fileName));
			memcpy(entries[i].fileName, newName, newLen);
			return SCE_OK;
		}
	}
	return SCE_SBL_FIW_ERROR_NOENT;
}

static int fiwSlb2FindEntry(const SceSlb2Header *slb2, const SceSlb2Entry *entries,
			    const char *name, SceUInt32 *outSector, SceUInt32 *outSize)
{
	size_t len;
	SceUInt32 i;

	if (slb2 == SCE_NULL || entries == SCE_NULL || name == SCE_NULL)
		return SCE_SBL_FIW_ERROR_BAD_MAGIC;
	if (slb2->magic != SCE_FIW_SLB2_MAGIC)
		return SCE_SBL_FIW_ERROR_BAD_MAGIC;
	len = strnlen(name, 32);
	if (len == 32 || slb2->fileCount == 0)
		return SCE_SBL_FIW_ERROR_BAD_MAGIC;

	for (i = 0; i < slb2->fileCount; i++) {
		if (memcmp(name, entries[i].fileName, len) == 0) {
			if (outSector != SCE_NULL)
				*outSector = entries[i].sectorOffset;
			if (outSize != SCE_NULL)
				*outSize = entries[i].byteSize;
			return SCE_OK;
		}
	}
	return SCE_SBL_FIW_ERROR_BAD_MAGIC;
}

static int fiwGetPaVec(void *vaddr, SceSize size, SceUID heapUid, SceSblPARangeVector *vec)
{
	int ret = sceSblSsInfraAllocatePARangeVector(vaddr, size, heapUid, vec);
	if (ret != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgAllocPaVec,
					"sceSblSsInfraAllocatePARangeVector() failure = 0x%x\n",
					ret);
		return SCE_SBL_FIW_ERROR_IO;
	}
	return SCE_OK;
}

static int fiwSetupSm(const char *smPath)
{
	SceSblSmCommContext130 ctx;
	int ret;

	memset(&ctx, 0, sizeof(ctx));
	memcpy(ctx.selfAuthInfo, g_fiwSmSelfAuthTemplate, sizeof(ctx.selfAuthInfo));
	ret = sceSblACMgrGetMediaTypeForKernel(smPath, &ctx.mediaType);
	if (ret < 0) {
		sceKernelPrintfWithInfo(0, &g_dbgGetMediaType,
					"%s : get media type failed (%x)\n",
					"_sceSblFIWSetupSm", ret);
		return ret;
	}
	ctx.selfType = (ctx.selfType & ~0xfu) | 2u;
	ret = sceSblSmCommStartSm(0, smPath, 0, &ctx, &g_fiwSmId);
	if (ret != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgStartSm,
					"[ERROR] sceSblSmCommStartSm() failure = 0x%x\n", ret);
		return ret;
	}
	return SCE_OK;
}

static int fiwLoadSm(void)
{
	SceIoStatRaw stat;
	const char *smPath = "sd0:sm/update_service_sm_sd.self";
	int ret;

	if (g_fiwSmId != -1)
		return SCE_SBL_FIW_ERROR_INVAL;

	if (sceIoGetstat(smPath, &stat) != 0)
		smPath = SCE_NULL;
	if (sceSblQafMgrIsAllowHost0() != 0 &&
	    sceIoGetstat("host0:update_service_sm.self", &stat) == 0) {
		smPath = "host0:update_service_sm.self";
	}
	if (smPath == SCE_NULL) {
		sceKernelPrintfWithInfo(0, &g_dbgSmNotFound, "secure module not found\n");
		return SCE_SBL_FIW_ERROR_INVAL;
	}

	ret = fiwSetupSm(smPath);
	if (ret != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgSetupSmFail, "_sceSblFIWSetupSm() = 0x%x\n", ret);
		return ret;
	}
	return SCE_OK;
}

static void fiwStopSmIfLoaded(void)
{
	if (g_fiwSmId != -1) {
		int stopRes[2] = { -1, -1 };
		int ret = sceSblSmCommStopSm(g_fiwSmId, stopRes);
		if (ret != 0) {
			sceKernelPrintfWithInfo(0, &g_dbgStopSmFail,
						"_sceSblFIWStopSm() failure = 0x%x\n", ret);
		}
		g_fiwSmId = -1;
	}
}

static int fiwPersonalizeSlskEntry(const char *sourceName, const char *destName,
				   const char *prevName, const char *retiredName,
				   SceSlb2Header *slb2)
{
	SceUID heapUid = g_fiwHeapUid;
	SceSlb2Entry *entries = (slb2 != SCE_NULL) ? slb2->entryList : SCE_NULL;
	SceUInt32 srcSector = 0, srcSize = 0;
	SceSlskHeader *slsk;
	SceUInt8 *payloadAddr;
	SceSize payloadSize;
	SceSize cleanSize;
	SceKernelAllocHeapMemoryOpt allocOpt;
	SceSblPARangeVector *dataVec = SCE_NULL;
	SceSblPARangeVector *vecVec = SCE_NULL;
	SceSblEncIndSlskPacket *packet = SCE_NULL;
	int svcResult = 0;
	int ret;

	if (fiwSlb2FindEntry(slb2, entries, sourceName, &srcSector, &srcSize) != 0 ||
	    fiwSlb2FindEntry(slb2, entries, prevName, SCE_NULL, SCE_NULL) != 0) {
		ret = SCE_SBL_FIW_ERROR_BAD_MAGIC;
		goto done;
	}

	slsk = (SceSlskHeader *)((SceUInt8 *)slb2 + (srcSector << 9));
	if (slsk->magic != SCE_FIW_SLSK_MAGIC) {
		ret = SCE_SBL_FIW_ERROR_BAD_MAGIC;
		goto done;
	}

	payloadAddr = (SceUInt8 *)slsk + slsk->headerSize - SCE_FIW_SLSK_PERSONALIZATION_SIZE;
	payloadSize = slsk->bodySize + SCE_FIW_SLSK_PERSONALIZATION_SIZE;
	if (payloadAddr == SCE_NULL || payloadSize == 0) {
		ret = SCE_SBL_FIW_ERROR_INVAL;
		sceKernelPrintfWithInfo(0, &g_dbgCreatePayload,
					"create packet payload failure = 0x%x\n", ret);
		goto done;
	}

	allocOpt.size = sizeof(allocOpt);
	allocOpt.reserved0 = 0;
	allocOpt.align = 0x1000;
	allocOpt.reserved1[0] = 0;
	allocOpt.reserved1[1] = 0;

	dataVec = (SceSblPARangeVector *)sceKernelAllocHeapMemory(heapUid, sizeof(*dataVec));
	if (dataVec == SCE_NULL) {
		ret = SCE_SBL_FIW_ERROR_NOMEM;
		sceKernelPrintfWithInfo(0, &g_dbgMemShort1, "memory shortage\n");
		sceKernelPrintfWithInfo(0, &g_dbgCreatePayload,
					"create packet payload failure = 0x%x\n", ret);
		goto done;
	}

	ret = fiwGetPaVec(payloadAddr, payloadSize, heapUid, dataVec);
	if (ret != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgGetPaVec1, "_sceSblFIWGetPAVec() failure = 0x%x\n", ret);
		goto fail_payload;
	}

	vecVec = (SceSblPARangeVector *)sceKernelAllocHeapMemoryWithOption(heapUid, 32, &allocOpt);
	if (vecVec == SCE_NULL) {
		ret = SCE_SBL_FIW_ERROR_NOMEM;
		sceKernelPrintfWithInfo(0, &g_dbgMemShort2, "memory shortage\n");
		goto fail_payload;
	}

	ret = fiwGetPaVec(dataVec->entries, dataVec->count * sizeof(SceSblPARangeEntry), heapUid, vecVec);
	if (ret != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgGetPaVec2, "_sceSblFIWGetPAVec() failure = 0x%x\n", ret);
		goto fail_payload;
	}

	packet = (SceSblEncIndSlskPacket *)sceKernelAllocHeapMemory(heapUid, sizeof(*packet));
	if (packet == SCE_NULL) {
		ret = SCE_SBL_FIW_ERROR_NOMEM;
		sceKernelPrintfWithInfo(0, &g_dbgMemShort3, "memory shortage\n");
		goto fail_payload;
	}

	memset(packet, 0, sizeof(*packet));
	packet->vectorVec = *vecVec;
	packet->dataVec = *dataVec;
	if (vecVec->count >= 498u) {
		ret = SCE_SBL_FIW_ERROR_NOMEM;
		sceKernelPrintfWithInfo(0, &g_dbgRangeTooLarge, "range is too large\n");
		goto fail_payload;
	}

	packet->mode = 1;
	memcpy(packet->entries, vecVec->entries, vecVec->count * sizeof(SceSblPARangeEntry));

	sceKernelDcacheCleanRange(dataVec->entries,
				  (dataVec->count * sizeof(SceSblPARangeEntry) + 31u) & ~31u);
	cleanSize = (srcSize + 31u) & ~31u;
	sceKernelDcacheCleanRange(slsk, cleanSize);

	ret = fiwLoadSm();
	if (ret != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgLoadSmFail, "_sceSblFIWLoadSm() failure = 0x%x\n", ret);
		goto cleanup_allocs;
	}

	ret = sceSblSmCommCallFunc(g_fiwSmId, SCE_SBL_SM_COMM_FID_SM_ENCIND_SLSK,
				   &svcResult, packet, sizeof(*packet));
	if (ret != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgInvokeSlsk,
					"invoke SCE_SBL_SM_COMM_FID_SM_ENCIND_SLSK failure = 0x%x\n",
					ret);
	} else if (svcResult != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgSlskResp,
					"SCE_SBL_SM_COMM_FID_SM_ENCIND_SLSK failure = 0x%x\n",
					svcResult);
		ret = svcResult;
	} else {
		sceKernelDcacheInvalidateRange(slsk, cleanSize);
		ret = fiwSlb2RenameEntry(slb2, entries, prevName, retiredName);
		if (ret == 0)
			ret = fiwSlb2RenameEntry(slb2, entries, sourceName, destName);
	}
	goto cleanup_allocs;

fail_payload:
	if (packet != SCE_NULL) {
		sceKernelFreeHeapMemory(heapUid, packet);
		packet = SCE_NULL;
	}
	if (vecVec != SCE_NULL) {
		sceKernelFreeHeapMemory(heapUid, vecVec);
		vecVec = SCE_NULL;
	}
	if (dataVec != SCE_NULL) {
		sceKernelFreeHeapMemory(heapUid, dataVec);
		dataVec = SCE_NULL;
	}
	sceKernelPrintfWithInfo(0, &g_dbgCreatePayload,
				"create packet payload failure = 0x%x\n", ret);
	goto done;

cleanup_allocs:
	sceKernelFreeHeapMemory(heapUid, dataVec);
	sceKernelFreeHeapMemory(heapUid, vecVec);
	sceKernelFreeHeapMemory(heapUid, packet);
done:
	fiwStopSmIfLoaded();
	return ret;
}

/* ===== Shared User/Kernel Buffer Table ===== */

int fiwAllocateBuffer(SceOff length, void **outKernelBase)
{
	SceKernelAllocMemBlockKernelOpt kernelOpt;
	SceKernelAllocMemBlockKernelOpt userOpt;
	SceUID userBlockUid = 0;
	SceUID kernelBlockUid;
	void *userBase = SCE_NULL;
	void *kernelBase = SCE_NULL;
	SceSize alignedSize;
	int slot = -1;
	int i;
	int ret;

	if (length == 0 || outKernelBase == SCE_NULL)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;

	ret = sceKernelLockFastMutex(&g_fiwTableMutex);
	if (ret != 0)
		return ret;

	for (i = 0; i < SCE_FIW_TABLE_SLOTS; i++) {
		if (g_fiwMemTable[i].kernelBase == SCE_NULL &&
		    g_fiwMemTable[i].inUse == 0 &&
		    g_fiwMemTable[i].busy == 0) {
			slot = i;
			break;
		}
	}
	if (slot < 0) {
		ret = SCE_SBL_FIW_DEV_ERROR_NOMEM;
		goto unlock;
	}

	alignedSize = ((SceSize)length + 0xfffu) & ~0xfffu;
	if (sceKernelGetProcessId() == SCE_KERNEL_PROCESS_ID) {
		memset(&kernelOpt, 0, sizeof(kernelOpt));
		kernelOpt.size = sizeof(kernelOpt);
		kernelOpt.alignment = 0x1000;
		kernelBlockUid = sceKernelAllocMemBlockForKernel(g_fiwKernelBlockNames[slot],
								 0x1020d006u, alignedSize,
								 &kernelOpt);
		if (kernelBlockUid < 0) {
			ret = SCE_SBL_FIW_DEV_ERROR_NOMEM;
			goto unlock;
		}
		if (sceKernelGetMemBlockBase(kernelBlockUid, &kernelBase) != 0) {
			ret = SCE_SBL_FIW_DEV_ERROR_NOMEM;
			goto unlock;
		}
		userBlockUid = 0;
	} else {
		memset(&userOpt, 0, sizeof(userOpt));
		userOpt.size = sizeof(userOpt);
		userOpt.attr = 0x80;
		userOpt.alignment = 0x1000;
		userOpt.pid = sceKernelGetProcessId();
		userBlockUid = sceKernelAllocMemBlockForKernel(g_fiwUserBlockNames[slot],
							       0x0c20d060u, alignedSize,
							       &userOpt);
		if (userBlockUid < 0) {
			ret = SCE_SBL_FIW_DEV_ERROR_NOMEM;
			goto unlock;
		}
		if (sceKernelGetMemBlockBase(userBlockUid, &userBase) != 0) {
			ret = SCE_SBL_FIW_DEV_ERROR_NOMEM;
			goto unlock;
		}
		memset(&kernelOpt, 0, sizeof(kernelOpt));
		kernelOpt.size = sizeof(kernelOpt);
		kernelOpt.attr = 0x01000040u;
		kernelOpt.alignment = 0x1000;
		kernelOpt.mirrorBlockId = userBlockUid;
		kernelBlockUid = sceKernelAllocMemBlockForKernel(g_fiwKernelBlockNames[slot],
								 0x6020d006u, 0, &kernelOpt);
		if (kernelBlockUid < 0) {
			ret = SCE_SBL_FIW_DEV_ERROR_NOMEM;
			goto unlock;
		}
		if (sceKernelGetMemBlockBase(kernelBlockUid, &kernelBase) != 0) {
			ret = SCE_SBL_FIW_DEV_ERROR_NOMEM;
			goto unlock;
		}
	}

	if (kernelBase == SCE_NULL) {
		ret = SCE_SBL_FIW_DEV_ERROR_NOMEM;
		goto unlock;
	}

	g_fiwMemTable[slot].kernelBase = kernelBase;
	g_fiwMemTable[slot].userBase = userBase;
	g_fiwMemTable[slot].size = (SceSize)length;
	g_fiwMemTable[slot].inUse = 1;
	g_fiwMemTable[slot].busy = 0;
	g_fiwMemTable[slot].pid = sceKernelGetProcessId();
	g_fiwMemTable[slot].kernelBlockUid = kernelBlockUid;
	g_fiwMemTable[slot].userBlockUid = userBlockUid;
	*outKernelBase = kernelBase;
	ret = SCE_OK;

unlock:
	sceKernelUnlockFastMutex(&g_fiwTableMutex);
	return ret;
}

int fiwReleaseBuffer(void *kernelBase)
{
	int ret;
	int i;

	if (kernelBase == SCE_NULL)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;

	ret = sceKernelLockFastMutex(&g_fiwTableMutex);
	if (ret != 0)
		return ret;

	ret = SCE_SBL_FIW_DEV_ERROR_NOT_FOUND;
	for (i = 0; i < SCE_FIW_TABLE_SLOTS; i++) {
		if (g_fiwMemTable[i].kernelBase == kernelBase && g_fiwMemTable[i].inUse == 1) {
			g_fiwMemTable[i].inUse = 0;
			ret = SCE_OK;
		}
		if (g_fiwMemTable[i].kernelBase != SCE_NULL &&
		    g_fiwMemTable[i].inUse == 0 &&
		    g_fiwMemTable[i].busy == 0) {
			sceKernelFreeMemBlock(g_fiwMemTable[i].kernelBlockUid);
			if (g_fiwMemTable[i].userBlockUid > 0)
				sceKernelFreeMemBlock(g_fiwMemTable[i].userBlockUid);
			g_fiwMemTable[i].kernelBase = SCE_NULL;
			g_fiwMemTable[i].userBase = SCE_NULL;
			g_fiwMemTable[i].size = 0;
			g_fiwMemTable[i].inUse = 0;
			g_fiwMemTable[i].busy = 0;
			g_fiwMemTable[i].pid = -1;
			g_fiwMemTable[i].kernelBlockUid = 0;
			g_fiwMemTable[i].userBlockUid = 0;
		}
	}

	sceKernelUnlockFastMutex(&g_fiwTableMutex);
	return ret;
}

/* ===== Raw eMMC Device I/O ===== */

int fiwReadDevice(SceOff offset, SceOff length, void *buf)
{
	int oldLevel;
	SceUID fd;
	int ret;
	SceUInt8 *dst = (SceUInt8 *)buf;

	oldLevel = sceKernelSetThreadAccessLevel(0x80);
	if (oldLevel < 0)
		return oldLevel;

	fd = sceIoOpen("sdstor0:int-lp-act-entire", 0x04000003, 0);
	if (fd < 0)
		return fd;

	if (((offset | length) & 0x1ffll) != 0) {
		ret = SCE_SBL_FIW_DEV_ERROR_INVAL;
		goto done;
	}

	ret = sceKernelLockFastMutex(&g_fiwIoMutex);
	if (ret != 0)
		goto done;

	if (sceIoLseek(fd, offset, 0) < 0) {
		ret = SCE_SBL_FIW_DEV_ERROR_IO;
		goto done;
	}

	while (length > 0) {
		SceOff chunk = (length > 0x100000ll) ? 0x100000ll : length;
		if (sceIoRead(fd, dst, (SceSize)chunk) != (int)chunk) {
			ret = SCE_SBL_FIW_DEV_ERROR_IO;
			break;
		}
		dst += (SceSize)chunk;
		length -= chunk;
	}

done:
	sceIoClose(fd);
	sceKernelUnlockFastMutex(&g_fiwIoMutex);
	sceKernelSetThreadAccessLevel(oldLevel);
	return ret;
}

int fiwWriteDevice(SceOff offset, SceOff length, const void *buf)
{
	int oldLevel;
	SceUID fd;
	int ret;
	const SceUInt8 *src = (const SceUInt8 *)buf;

	oldLevel = sceKernelSetThreadAccessLevel(0x80);
	if (oldLevel < 0)
		return oldLevel;

	fd = sceIoOpen("sdstor0:int-lp-act-entire", 0x04000003, 0);
	if (fd < 0)
		return fd;

	ret = sceKernelLockFastMutex(&g_fiwIoMutex);
	if (ret == 0) {
		if (sceIoLseek(fd, offset, 0) < 0) {
			ret = SCE_SBL_FIW_DEV_ERROR_IO;
		} else {
			while (length > 0) {
				SceOff chunk = (length > 0x100000ll) ? 0x100000ll : length;
				if (sceIoWrite(fd, src, (SceSize)chunk) != (int)chunk) {
					ret = SCE_SBL_FIW_DEV_ERROR_IO;
					goto done;
				}
				src += (SceSize)chunk;
				length -= chunk;
			}
			sceIoSync("sdstor0:int-lp-act-entire", 0);
		}
	}

done:
	sceIoClose(fd);
	sceKernelUnlockFastMutex(&g_fiwIoMutex);
	sceKernelSetThreadAccessLevel(oldLevel);
	return ret;
}

int fiwGetDeviceStat(SceIoStatRaw *stat)
{
	int oldLevel;
	SceUID fd;
	int ret;

	oldLevel = sceKernelSetThreadAccessLevel(0x80);
	if (oldLevel < 0)
		return oldLevel;

	fd = sceIoOpen("sdstor0:int-lp-act-entire", 0x04000003, 0);
	if (fd < 0)
		return fd;

	ret = sceKernelLockFastMutex(&g_fiwIoMutex);
	if (ret == 0) {
		SceOff size = sceIoLseek(fd, 0, 2);
		if (size < 0) {
			ret = SCE_SBL_FIW_DEV_ERROR_IO;
		} else {
			memset(stat, 0, sizeof(*stat));
			stat->st_size = size;
		}
	}

	sceIoClose(fd);
	sceKernelUnlockFastMutex(&g_fiwIoMutex);
	sceKernelSetThreadAccessLevel(oldLevel);
	return ret;
}

/* ===== Module Init / Fini & Table Lookups ===== */

int fiwInit(void)
{
	SceKernelHeapCreateOpt heapOpt;
	int ret;
	int i;

	ret = sceKernelInitializeFastMutex(&g_fiwIoMutex, "SceSblFirstImageWriter", 0, SCE_NULL);
	if (ret != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgInitIoMutex, "sceKernelInitializeFastMutex failure\n");
		return ret;
	}

	ret = sceKernelInitializeFastMutex(&g_fiwTableMutex, "SceSblFirstImageWriterTable", 0, SCE_NULL);
	if (ret != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgInitTblMutex, "sceKernelInitializeFastMutex failure\n");
		return ret;
	}

	for (i = 0; i < SCE_FIW_TABLE_SLOTS; i++) {
		g_fiwMemTable[i].kernelBase = SCE_NULL;
		g_fiwMemTable[i].userBase = SCE_NULL;
		g_fiwMemTable[i].size = 0;
		g_fiwMemTable[i].inUse = 0;
		g_fiwMemTable[i].busy = 0;
		g_fiwMemTable[i].pid = -1;
		g_fiwMemTable[i].kernelBlockUid = 0;
		g_fiwMemTable[i].userBlockUid = 0;
	}

	memset(&heapOpt, 0, sizeof(heapOpt));
	heapOpt.size = sizeof(heapOpt);
	heapOpt.attr = 1;
	g_fiwHeapUid = sceKernelCreateHeap("SceSblFIW", 0x20000, &heapOpt);
	if (g_fiwHeapUid < 0) {
		sceKernelPrintfWithInfo(0, &g_dbgCreateHeap, "sceKernelCreateHeap() failure\n");
		return SCE_SBL_FIW_DEV_ERROR_NOMEM;
	}

	fiwPowerShutdownInit();
	return SCE_OK;
}

int fiwFini(void)
{
	if (sceKernelFinalizeFastMutex(&g_fiwIoMutex) != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgFiniIoMutex, "sceKernelFinalizeFastMutex failure\n");
	}
	if (sceKernelFinalizeFastMutex(&g_fiwTableMutex) != 0) {
		sceKernelPrintfWithInfo(0, &g_dbgFiniTblMutex, "sceKernelFinalizeFastMutex failure\n");
	}
	if (g_fiwHeapUid > 0)
		sceKernelDeleteHeap(g_fiwHeapUid);
	return SCE_OK;
}

int fiwLookupUserAddr(void *kernelBase, void **outUserBase)
{
	SceUID pid = sceKernelGetProcessId();
	int ret;
	int i;

	if (kernelBase == SCE_NULL || outUserBase == SCE_NULL)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;

	ret = sceKernelLockFastMutex(&g_fiwTableMutex);
	if (ret != 0)
		return ret;

	for (i = 0; i < SCE_FIW_TABLE_SLOTS; i++) {
		if (g_fiwMemTable[i].kernelBase == kernelBase &&
		    g_fiwMemTable[i].pid == pid &&
		    g_fiwMemTable[i].inUse == 1) {
			*outUserBase = g_fiwMemTable[i].userBase;
			sceKernelUnlockFastMutex(&g_fiwTableMutex);
			return SCE_OK;
		}
	}

	sceKernelUnlockFastMutex(&g_fiwTableMutex);
	return SCE_SBL_FIW_DEV_ERROR_NOT_FOUND;
}

int fiwLookupKernelAddr(void *userBase, void **outKernelBase)
{
	SceUID pid = sceKernelGetProcessId();
	int ret;
	int i;

	if (userBase == SCE_NULL || outKernelBase == SCE_NULL)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;

	ret = sceKernelLockFastMutex(&g_fiwTableMutex);
	if (ret != 0)
		return ret;

	for (i = 0; i < SCE_FIW_TABLE_SLOTS; i++) {
		if (g_fiwMemTable[i].userBase == userBase &&
		    g_fiwMemTable[i].pid == pid &&
		    g_fiwMemTable[i].inUse == 1) {
			*outKernelBase = g_fiwMemTable[i].kernelBase;
			sceKernelUnlockFastMutex(&g_fiwTableMutex);
			return SCE_OK;
		}
	}

	sceKernelUnlockFastMutex(&g_fiwTableMutex);
	return SCE_SBL_FIW_DEV_ERROR_NOT_FOUND;
}

/* ===== Personalize / Shutdown / NVS / LED ===== */

int fiwDoPersonalize(SceSlb2Header *slb2)
{
	int ret;

	ret = fiwPersonalizeSlskEntry("second_loader.enc", "second_loader.enp",
				      "second_loader.enp", "second_loader.enp_", slb2);
	if (ret == 0) {
		ret = fiwPersonalizeSlskEntry("secure_kernel.enc", "secure_kernel.enp",
					      "secure_kernel.enp", "secure_kernel.enp_", slb2);
	}
	return ret;
}

int fiwShutdown(void)
{
	fiwPowerShutdownCores();
	return sceSysconSetPowerMode(0, 0);
}

int fiwReadNvs(SceUInt32 offset, void *buf, SceSize length)
{
	if (buf == SCE_NULL || length == 0 || length > 0x20u)
		return SCE_SBL_FIW_ERROR_INVAL;
	return sceSysconNvsReadData(offset, buf, length);
}

int fiwWriteNvs(SceUInt32 offset, const void *buf, SceSize length)
{
	if (buf == SCE_NULL || length == 0 || length > 0x20u)
		return SCE_SBL_FIW_ERROR_INVAL;
	return sceSysconNvsWriteData(offset, buf, length);
}

int fiwSetPsLed(SceBool enable)
{
	SceUInt32 mode;
	int ret;

	mode = (SceUInt32)sceGpioSetPortMode(0, 7, 0);
	if (mode > 1u)
		return (int)mode;
	if (enable != 0) {
		ret = sceSysconCtrlLED(64, 1);
		if (ret == 0) {
			sceGpioPortSet(0, 7);
			return SCE_OK;
		}
		return ret;
	}
	ret = sceSysconCtrlLED(64, 0);
	if (ret != 0)
		return ret;
	sceGpioPortClear(0, 7);
	return SCE_OK;
}
