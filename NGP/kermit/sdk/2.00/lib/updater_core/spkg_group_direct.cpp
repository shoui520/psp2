/*
 * NGP/kermit/sdk/2.00/lib/updater_core/spkg_group_direct.cpp
 *
 * Self-contained SpkgGroupDirect (direct SBL-flashed SPKG targets)
 * (0x8100a784..0x8100ce08 in manu_updater_peri1.elf).
 */

#include "updater_core_internal.h"

extern UpdateParallelOperation *updaterGetActiveParallelOp(void);

static SceUInt32 getUpdateStartBase(int target)
{
	switch (target) {
	case 1:  return 0x80180130u;
	case 8:  return 0x80180140u;
	case 9:  return 0x80180150u;
	case 10: return 0x80180160u;
	case 11: return 0x80180170u;
	case 12: return 0x80180180u;
	case 13: return 0x80180190u;
	case 14: return 0x801801A0u;
	case 15: return 0x801801B0u;
	case 16: return 0x801801C0u;
	case 17: return 0x801801D0u;
	case 18: return 0x801801E0u;
	case 19: return 0x801801F0u;
	case 20: return 0x80180200u;
	case 23: return 0x80180600u;
	case 24: return 0x80180780u;
	case 25: return 0x80180800u;
	default: return 0u;
	}
}

static SceUInt32 getUpdateStatusBase(int target)
{
	switch (target) {
	case 1:  return 0x80180300u;
	case 8:  return 0x80180310u;
	case 9:  return 0x80180320u;
	case 10: return 0x80180330u;
	case 11: return 0x80180340u;
	case 12: return 0x80180350u;
	case 13: return 0x80180360u;
	case 14: return 0x80180370u;
	case 15: return 0x80180380u;
	case 16: return 0x80180390u;
	case 17: return 0x801803A0u;
	case 18: return 0x801803B0u;
	case 19: return 0x801803C0u;
	case 20: return 0x801803D0u;
	case 23: return 0x80180620u;
	case 24: return 0x801807A0u;
	case 25: return 0x80180820u;
	default: return 0u;
	}
}

/* 0x8100abe8 */
SpkgGroupDirect::SpkgGroupDirect()
	: m_updatedCount(0)
{
}

/* 0x8100abb8 / 0x8100abcc */
SpkgGroupDirect::~SpkgGroupDirect()
{
}

/* 0x8100a784 */
void SpkgGroupDirect::setFileListSpkg(const SpkgEntry *entry)
{
	(void)entry;
}

/* 0x8100a788 */
int SpkgGroupDirect::estimateTime(SpkgTimeEstimate *outEst)
{
	SceUInt32 count = m_entries.count();
	SpkgEntry *first = (SpkgEntry *)m_entries.get(0);
	float totalSzF = (float)m_totalFileSize;
	float baseF = ((float)first->fileSize / 16779.12f) + (totalSzF / 12623.78f);
	float writeSpeed;

	m_estInspectMs = (SceUInt64)(baseF + ((float)count * 20.3f));
	writeSpeed = getWriteSpeed(first);
	m_estUpdateMs = (SceUInt64)(baseF + (totalSzF / writeSpeed) + ((float)count * (20.3f + 180.0f)));

	outEst->inspectMs = m_estInspectMs;
	outEst->updateMs = m_estUpdateMs;
	return 0;
}

/* 0x8100a860 */
void SpkgGroupDirect::markEntrySkipped(SpkgEntry *entry)
{
	float szF = (float)entry->fileSize;
	float speed = getWriteSpeed(entry);
	SceUInt64 skippedMs = (SceUInt64)((20.3f + 180.0f) + (szF / speed));
	SceInt64 delta;

	entry->state = SPKG_STATE_SKIPPED;
	if (m_estUpdateMs >= skippedMs) {
		m_estUpdateMs -= skippedMs;
		delta = -(SceInt64)skippedMs;
	} else {
		delta = -(SceInt64)m_estUpdateMs;
		m_estUpdateMs = 0uLL;
	}
	g_updateManager->adjustEstimatedTime(0, delta);
}

/* 0x8100a900 */
int SpkgGroupDirect::enqueueUpdateTasks(SceUID pupFd)
{
	UpdateParallelOperation *par = updaterGetActiveParallelOp();
	SceUInt32 count = m_entries.count();
	SceUInt32 i;
	int ret = 0;

	m_processedBytes = 0;
	m_updatedCount = 0;

	for (i = 0; i < count; i++) {
		SpkgEntry *entry = (SpkgEntry *)m_entries.get(i);
		void *item = SCE_NULL;
		UpdateTask *task;

		if (entry->state == SPKG_STATE_SKIPPED)
			continue;

		ret = par->freeChannel().dequeue(&item, 1);
		if (ret < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_DIRECT, 85, ret);
			return ret;
		}

		task = (UpdateTask *)item;
		ret = task->configure((SceSize)entry->fileSize, UPDATER_OP_UPDATE, this, (int)i);
		if (ret < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_DIRECT, 93, ret);
			return ret;
		}

		ret = readEntryData(pupFd, entry, task->buffer());
		if (ret != 0)
			return ret;

		ret = par->workChannel().enqueue(task, 1);
		if (ret < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_DIRECT, 120, ret);
			return ret;
		}
	}
	return 0;
}

/* 0x8100ac00 */
int SpkgGroupDirect::mapUpdateStartError(int target, int sblErr)
{
	SceUInt32 base = getUpdateStartBase(target);

	if (base == 0u)
		return 0;

	switch (sblErr) {
	case SCE_SBL_ERR_NOT_SUPPORTED: return (int)(base + 0x1u);
	case SCE_SBL_ERR_INVAL:         return (int)(base + 0x2u);
	case SCE_SBL_ERR_BUSY:          return (int)(base + 0x3u);
	case SCE_SBL_ERR_BAD_FORMAT:    return (int)(base + 0x4u);
	case SCE_SBL_ERR_VERIFY_FAIL:   return (int)(base + 0x5u);
	case SCE_SBL_ERR_NOMEM:         return (int)(base + 0x6u);
	case SCE_SBL_ERR_CORRUPT:       return (int)(base + 0x7u);
	case SCE_SBL_ERR_NOENT:         return (int)(base + 0x8u);
	default:                        return sblErr;
	}
}

/* 0x8100b920 */
int SpkgGroupDirect::mapUpdateStatusError(int target, int sblErr)
{
	SceUInt32 base = getUpdateStatusBase(target);

	if (base == 0u)
		return 0;

	switch (sblErr) {
	case SCE_SBL_ERR_INVAL: return (int)(base + 0x1u);
	case SCE_SBL_ERR_NOENT: return (int)(base + 0x2u);
	case SCE_SBL_ERR_NOMEM: return (int)(base + 0x3u);
	default:                return sblErr;
	}
}

/* 0x8100be3c */
int SpkgGroupDirect::mapUpdateResultError(int target, int sblErr)
{
	SceUInt32 base = getUpdateStatusBase(target);

	if (base == 0u)
		return 0;

	switch (sblErr) {
	case SCE_SBL_ERR_INVAL:         return (int)(base + 0x5u);
	case SCE_SBL_ERR_VERSION:       return (int)(base + 0x6u);
	case SCE_SBL_ERR_SAME_VERSION:  return (int)(base + 0x7u);
	case SCE_SBL_ERR_OLDER_VERSION: return SCE_SBL_ERR_OLDER_VERSION;
	case SCE_SBL_ERR_BAD_FORMAT:    return (int)(base + 0x9u);
	case SCE_SBL_ERR_VERIFY_FAIL:   return (int)(base + 0xAu);
	case SCE_SBL_ERR_NOMEM:         return (int)(base + 0xBu);
	case SCE_SBL_ERR_NOENT:         return (int)(base + 0xCu);
	case SCE_SBL_ERR_CORRUPT:       return (int)(base + 0xDu);
	default:                        return sblErr;
	}
}

/* 0x8100cc8c */
int SpkgGroupDirect::executeUpdateTask(UpdateTask *task)
{
	SceUInt64 startUs = 0;
	SceUInt64 endUs = 0;
	int target;
	int flags;
	SpkgEntry *entry;
	int reqId = 0;
	int detailErr = 0;
	int ret;

	sceKernelGetSystemTime(&startUs);
	target = getTargetType();
	flags = getInspectFlags();
	entry = (SpkgEntry *)m_entries.get((SceUInt32)task->entryIndex());

	ret = sblUsUpdateSpackage(target, task->buffer(), (SceSize)entry->fileSize, flags, &reqId);
	if (ret != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d %llu, %x : %x\n",
		           UPDATER_LOG_TAG_SPKG_DIRECT, 166, target, entry->fileSize, flags, ret);
		return mapUpdateStartError(target, ret);
	}

	ret = pollStatus(1, reqId, &detailErr);
	if (ret != 0)
		return mapUpdateStatusError(target, ret);

	if (detailErr != 0)
		return mapUpdateResultError(target, detailErr);

	entry->state = SPKG_STATE_UPDATED;
	m_updatedCount++;

	sceKernelGetSystemTime(&endUs);
	{
		float elapsedMs = (float)((endUs - startUs) / 1000uLL);
		float szF = (float)entry->fileSize;
		float speed = getWriteSpeed(entry);
		float estMs = (szF / 12623.78f) + (szF / speed) + 20.3f + 180.0f;
		SceInt64 deltaMs = (SceInt64)(elapsedMs - estMs);
		g_updateManager->adjustEstimatedTime(0, deltaMs);
	}
	return 0;
}
