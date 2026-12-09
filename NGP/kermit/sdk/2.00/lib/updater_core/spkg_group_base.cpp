/*
 * NGP/kermit/sdk/2.00/lib/updater_core/spkg_group_base.cpp
 *
 * Self-contained SpkgGroupBase: SPKG reader, inspection queue & worker,
 * status polling, progress notification, entry sorting, and error mappers
 * (0x81005304..0x81008816, 0x8101ae08 in manu_updater_peri1.elf).
 */

#include "updater_core_internal.h"

/* Exact Sony spkgType (1..25) -> SBL target table (0x8101D850) */
static const int s_spkgTypeToTarget[25] = {
	 1,  0,  3,  0,  0,  0,  0,  8,
	 9, 10, 11, 12, 13, 14, 15, 16,
	17, 18, 19, 20, 21, 22, 23, 24,
	25
};

/* Exact Sony spkgType (0..25) -> flash write speed (bytes/ms) table (0x8101D8C0) */
static const float s_spkgWriteSpeed[26] = {
	1.0f, 4930.52f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
	1.13f, 1413.23f, 4930.52f, 175.37f, 3.17f, 78.0f, 1.0f, 1.0f,
	0.87f, 0.39f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 4930.52f,
	4930.52f, 1.0f
};

static SceUInt32 getInspectStartBase(int target)
{
	switch (target) {
	case 1:  return 0x80180210u;
	case 4:  return 0x80180690u;
	case 8:  return 0x80180220u;
	case 9:  return 0x80180230u;
	case 10: return 0x80180240u;
	case 11: return 0x80180250u;
	case 12: return 0x80180260u;
	case 13: return 0x80180270u;
	case 14: return 0x80180280u;
	case 15: return 0x80180290u;
	case 16: return 0x801802A0u;
	case 17: return 0x801802B0u;
	case 18: return 0x801802C0u;
	case 19: return 0x801802D0u;
	case 20: return 0x801802E0u;
	case 21: return 0x80180650u;
	case 22: return 0x80180670u;
	case 23: return 0x80180610u;
	case 24: return 0x80180790u;
	case 25: return 0x80180810u;
	default: return 0u;
	}
}

static SceUInt32 getInspectStatusBase(int target)
{
	switch (target) {
	case 1:  return 0x801803F0u;
	case 4:  return 0x801806A0u;
	case 8:  return 0x80180400u;
	case 9:  return 0x80180410u;
	case 10: return 0x80180420u;
	case 11: return 0x80180430u;
	case 12: return 0x80180440u;
	case 13: return 0x80180450u;
	case 14: return 0x80180460u;
	case 15: return 0x80180470u;
	case 16: return 0x80180480u;
	case 17: return 0x80180490u;
	case 18: return 0x801804A0u;
	case 19: return 0x801804B0u;
	case 20: return 0x801804C0u;
	case 21: return 0x80180660u;
	case 22: return 0x80180680u;
	case 23: return 0x80180630u;
	case 24: return 0x801807B0u;
	case 25: return 0x80180830u;
	default: return 0u;
	}
}

/* 0x810054dc */
SpkgGroupBase::SpkgGroupBase()
	: m_entries(4u), m_inspectedCount(0), m_totalFileSize(0),
	  m_inspectedBytes(0), m_processedBytes(0),
	  m_estInspectMs(0), m_estUpdateMs(0)
{
}

/* 0x81005304 / 0x810053ec */
SpkgGroupBase::~SpkgGroupBase()
{
	SceUInt32 count = m_entries.count();
	SceUInt32 i;

	for (i = 0; i < count; i++)
		g_updaterFree(m_entries.get(i));
	m_entries.resetCount();
}

/* 0x8101ae08 */
int SpkgGroupBase::executeUpdateTask(UpdateTask *task)
{
	(void)task;
	return -1;
}

/* 0x8100550c */
float SpkgGroupBase::getWriteSpeed(const SpkgEntry *entry)
{
	if (entry->packedSize != entry->unpackedSize)
		return 4877.99f;
	return s_spkgWriteSpeed[entry->spkgType];
}

/* 0x81005544 */
int SpkgGroupBase::addEntry(const SpkgEntry *entry)
{
	SpkgEntry *copy;

	m_totalFileSize += entry->fileSize;
	copy = (SpkgEntry *)g_updaterMalloc(sizeof(SpkgEntry));
	sceClibMemcpy(copy, entry, sizeof(SpkgEntry));
	copy->state = SPKG_STATE_PENDING;
	return m_entries.append(copy);
}

/* 0x81005584 */
int SpkgGroupBase::readEntryData(SceUID pupFd, const SpkgEntry *entry, void *dst)
{
	SceUInt32 alignedOff = ((SceUInt32)entry->fileOffset) & ~0x1FFu;
	SceUInt32 leadPad = (SceUInt32)entry->fileOffset - alignedOff;
	SceUInt32 totalBytes = (SceUInt32)entry->fileSize + leadPad;
	SceUInt32 remain = totalBytes;
	SceUInt32 chunk = (remain > 0x40000u) ? 0x40000u : remain;
	SceUInt32 curOff = alignedOff;
	SceUInt8 *outPtr = (SceUInt8 *)dst;

	if (entry->fileOffset != (SceUInt64)alignedOff) {
		SceUInt8 *bounce = (SceUInt8 *)g_updaterMemalign(512u, 0x40000u);
		if (bounce == SCE_NULL) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %d %d\n", UPDATER_LOG_TAG_SPKG_BASE, 378, 512, 0x40000);
			return SCE_UPDATER_ERR_NOMEM;
		}

		for (;;) {
			SceSSize nread = sceIoPread(pupFd, bounce, chunk, (SceOff)curOff);
			if (nread < 0) {
				updaterLog("ERROR : ");
				updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_BASE, 397, (int)nread);
				g_updaterFree(bounce);
				return SCE_UPDATER_ERR_PREAD_PUP;
			}
			if (remain == totalBytes) {
				SceSize copyLen = chunk - leadPad;
				sceClibMemcpy(outPtr, bounce + leadPad, copyLen);
				outPtr += copyLen;
			} else {
				sceClibMemcpy(outPtr, bounce, chunk);
				outPtr += chunk;
			}
			remain -= 0x40000u;
			if (chunk != 0x40000u)
				break;
			if (remain <= 0x3FFFFu)
				chunk = remain;
			curOff += (SceUInt32)nread;
		}
		g_updaterFree(bounce);
		return 0;
	}

	for (;;) {
		SceSSize nread = sceIoPread(pupFd, outPtr, chunk, (SceOff)curOff);
		if (nread < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_BASE, 418, (int)nread);
			g_updaterFree(SCE_NULL);
			return SCE_UPDATER_ERR_PREAD_PUP;
		}
		outPtr += chunk;
		remain -= 0x40000u;
		if (chunk != 0x40000u)
			break;
		if (remain <= 0x3FFFFu)
			chunk = remain;
		curOff += (SceUInt32)nread;
	}
	return 0;
}

/* 0x8100575c */
int SpkgGroupBase::enqueueInspectTasks(SceUID pupFd)
{
	SceUInt32 count = m_entries.count();
	SceUInt32 i;
	int ret = 0;

	m_inspectedCount = 0;
	m_inspectedBytes = 0;
	m_processedBytes = 0;

	for (i = 0; i < count; i++) {
		void *item = SCE_NULL;
		UpdateTask *task;
		SpkgEntry *entry;

		ret = g_updateManager->getPowerFlags() ? 0 : 0; /* keep order */
		/* Access active parallel op through UpdateManager */
		extern UpdateParallelOperation *updaterGetActiveParallelOp(void);
		UpdateParallelOperation *par = updaterGetActiveParallelOp();

		ret = par->freeChannel().dequeue(&item, 1);
		if (ret < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_BASE, 173, ret);
			return ret;
		}
		task = (UpdateTask *)item;
		entry = (SpkgEntry *)m_entries.get(i);
		ret = task->configure((SceSize)entry->fileSize, UPDATER_OP_INSPECT, this, (int)i);
		if (ret < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_BASE, 181, ret);
			return ret;
		}
		ret = readEntryData(pupFd, entry, task->buffer());
		if (ret != 0)
			return ret;

		ret = par->workChannel().enqueue(task, 1);
		if (ret < 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_BASE, 207, ret);
			return ret;
		}
	}
	return 0;
}

/* 0x8100589c */
int SpkgGroupBase::getTargetType()
{
	SpkgEntry *first = (SpkgEntry *)m_entries.get(0);
	SceUInt32 idx = first->spkgType - 1u;

	if (idx > 24u)
		return 0;
	return s_spkgTypeToTarget[idx];
}

/* 0x810058c0 */
int SpkgGroupBase::getInspectFlags()
{
	return (vshSblAimgrIsCEX() == 1) ? 9 : 5;
}

/* 0x810058d0 */
int SpkgGroupBase::mapInspectStartError(int target, int sblErr)
{
	SceUInt32 base = getInspectStartBase(target);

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
	default:                        return sblErr;
	}
}

/* 0x8100664c */
void SpkgGroupBase::notifyProgress(int mode)
{
	SceUpdaterProgressInfo info;
	int eventType;
	int ret;

	if (g_progressCallback == SCE_NULL)
		return;

	g_progressElapsedAccumMs += 10u;
	if (g_progressElapsedAccumMs < g_progressIntervalMs)
		return;

	g_progressElapsedAccumMs = 0u;
	ret = sceUpdaterGetProgress(&info);
	if (ret != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_SPKG_BASE, 1205, ret);
		return;
	}

	if (mode == 1)
		eventType = 6;
	else if (mode == 2)
		eventType = 5;
	else
		return;

	g_progressCallback(eventType, 0, info);
}

/* 0x8100673c */
int SpkgGroupBase::pollStatus(int mode, int id, int *outDetailErr)
{
	int stage = 0;
	int detailErr = 0;
	int state = 0;
	int progress = 0;
	int ret;

	*outDetailErr = 0;
	for (;;) {
		ret = sceKernelDelayThread(10000u);
		if (ret != 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %d : %x\n", UPDATER_LOG_TAG_SPKG_BASE, 1084, 10000, ret);
			return ret;
		}
		ret = sblUsGetStatus(mode, id, &stage, &detailErr, &state, &progress);
		if (ret != 0) {
			updaterLog("ERROR : ");
			updaterLog("0x%08x (%d) : %d %u  %u %x %u %u : %x\n",
			           UPDATER_LOG_TAG_SPKG_BASE, 1091, mode, (unsigned int)id,
			           (unsigned int)stage, detailErr, (unsigned int)state,
			           (unsigned int)progress, ret);
			return ret;
		}
		if (state == 5)
			break;
		notifyProgress(mode);
	}
	if (detailErr != 0)
		*outDetailErr = detailErr;
	return 0;
}

/* 0x8100682c */
int SpkgGroupBase::mapInspectStatusError(int target, int sblErr)
{
	SceUInt32 base = getInspectStatusBase(target);

	if (base == 0u)
		return 0;

	/* Exact Sony quirks for targets 14..20 (NOENT/NOMEM swapped) and 22 (NOMEM -> base+0) */
	if (target >= 14 && target <= 20) {
		switch (sblErr) {
		case SCE_SBL_ERR_INVAL: return (int)(base + 0x1u);
		case SCE_SBL_ERR_NOMEM: return (int)(base + 0x2u);
		case SCE_SBL_ERR_NOENT: return (int)(base + 0x3u);
		default:                return sblErr;
		}
	}
	if (target == 22) {
		switch (sblErr) {
		case SCE_SBL_ERR_NOMEM: return (int)(base + 0x0u);
		case SCE_SBL_ERR_INVAL: return (int)(base + 0x1u);
		case SCE_SBL_ERR_NOENT: return (int)(base + 0x2u);
		default:                return sblErr;
		}
	}

	switch (sblErr) {
	case SCE_SBL_ERR_INVAL: return (int)(base + 0x1u);
	case SCE_SBL_ERR_NOENT: return (int)(base + 0x2u);
	case SCE_SBL_ERR_NOMEM: return (int)(base + 0x3u);
	default:                return sblErr;
	}
}

/* 0x81006e34 */
int SpkgGroupBase::mapInspectResultError(int target, int sblErr)
{
	SceUInt32 base = getInspectStatusBase(target);

	if (base == 0u)
		return 0;

	if (target == 8 && sblErr == SCE_SBL_ERR_VERSION)
		return (int)0x8025BFA6u; /* exact constant in manu_updater_peri1.elf */

	switch (sblErr) {
	case SCE_SBL_ERR_INVAL:         return (int)(base + 0x5u);
	case SCE_SBL_ERR_VERSION:       return (int)(base + 0x6u);
	case SCE_SBL_ERR_SAME_VERSION:  return SCE_SBL_ERR_SAME_VERSION;
	case SCE_SBL_ERR_OLDER_VERSION: return SCE_SBL_ERR_OLDER_VERSION;
	case SCE_SBL_ERR_BAD_FORMAT:    return (int)(base + 0x9u);
	case SCE_SBL_ERR_VERIFY_FAIL:   return (int)(base + 0xAu);
	case SCE_SBL_ERR_NOMEM:         return (int)(base + 0xBu);
	case SCE_SBL_ERR_NOENT:         return SCE_SBL_ERR_NOENT;
	case SCE_SBL_ERR_CORRUPT:       return (int)(base + 0xDu);
	default:                        return sblErr;
	}
}

static bool isStrictOlderVersionTarget(int target)
{
	return (target == 1 || target == 9 || target == 10 || target == 21 || target == 22);
}

/* 0x81007e10 */
int SpkgGroupBase::inspectEntry(UpdateTask *task)
{
	SceUInt64 startUs = 0;
	SceUInt64 endUs = 0;
	SpkgEntry *entry;
	int target;
	int flags;
	int reqId = 0;
	int detailErr = 0;
	int ret;

	sceKernelGetSystemTime(&startUs);
	entry = (SpkgEntry *)m_entries.get((SceUInt32)task->entryIndex());
	{
		SceUInt32 idx = entry->spkgType - 1u;
		target = (idx > 24u) ? 0 : s_spkgTypeToTarget[idx];
	}
	flags = getInspectFlags();

	ret = sblUsInspectSpackage(target, task->buffer(), (SceSize)entry->fileSize, flags, &reqId);
	if (ret != 0) {
		int mapped;
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d %llu %x : %x\n",
		           UPDATER_LOG_TAG_SPKG_BASE, 253, target, entry->fileSize, flags, ret);
		mapped = mapInspectStartError(target, ret);
		if (mapped == SCE_SBL_ERR_OLDER_VERSION) {
			if (isStrictOlderVersionTarget(target))
				return mapped;
		} else if (mapped != SCE_SBL_ERR_NOENT && mapped != SCE_SBL_ERR_SAME_VERSION) {
			return mapped;
		}
		markEntrySkipped(entry);
		m_processedBytes += entry->fileSize;
		return 0;
	}

	ret = pollStatus(2, reqId, &detailErr);
	if (ret != 0)
		return mapInspectStatusError(target, ret);

	if (detailErr == 0) {
		float elapsedMs;
		float estMs;
		SceInt64 deltaMs;

		entry->state = SPKG_STATE_INSPECTED;
		m_inspectedBytes += entry->fileSize;
		m_processedBytes += entry->fileSize;
		m_inspectedCount++;

		sceKernelGetSystemTime(&endUs);
		elapsedMs = (float)((endUs - startUs) / 1000uLL);
		estMs = ((float)entry->fileSize / 12623.78f) + 20.3f;
		deltaMs = (SceInt64)(elapsedMs - estMs);
		g_updateManager->adjustEstimatedTime(deltaMs, 0);
		return 0;
	}

	{
		int mapped = mapInspectResultError(target, detailErr);
		if (mapped == SCE_SBL_ERR_OLDER_VERSION) {
			if (isStrictOlderVersionTarget(target))
				return mapped;
		} else if (mapped != SCE_SBL_ERR_NOENT && mapped != SCE_SBL_ERR_SAME_VERSION) {
			return mapped;
		}
		markEntrySkipped(entry);
		m_processedBytes += entry->fileSize;
		return 0;
	}
}

/* 0x81008210 */
void SpkgGroupBase::sortAndFilterEntries(SceUInt8 *outHasWork)
{
	SceUInt32 count = m_entries.count();
	PointerList uniqueFlags(count);
	PointerList snapshot(count);
	SceUInt32 i;

	*outHasWork = 0u;
	if (count <= 1u) {
		SpkgEntry *e = (SpkgEntry *)m_entries.get(0);
		if (e != SCE_NULL && e->state == SPKG_STATE_INSPECTED)
			*outHasWork = 1u;
		return;
	}

	/* Collect unique non-skipped SPKG flag groups */
	for (i = 0; i < count; i++) {
		SpkgEntry *e = (SpkgEntry *)m_entries.get(i);
		SceUInt32 j;
		bool found = false;

		if (e->state == SPKG_STATE_SKIPPED)
			continue;
		for (j = 0; j < uniqueFlags.count(); j++) {
			if (*(SceUInt64 *)uniqueFlags.get(j) == e->flags) {
				found = true;
				break;
			}
		}
		if (!found) {
			SceUInt64 *flg = (SceUInt64 *)g_updaterMalloc(sizeof(SceUInt64));
			*flg = e->flags;
			uniqueFlags.append(flg);
		}
	}

	if (uniqueFlags.count() == 0u) {
		*outHasWork = 0u;
		return;
	}

	/* Clone and replace entries in sequenceNumber order per flag group, then skipped entries */
	for (i = 0; i < count; i++) {
		SpkgEntry *orig = (SpkgEntry *)m_entries.get(i);
		SpkgEntry *copy = (SpkgEntry *)g_updaterMalloc(sizeof(SpkgEntry));
		sceClibMemcpy(copy, orig, sizeof(SpkgEntry));
		snapshot.append(copy);
		g_updaterFree(orig);
	}

	m_entries.resetCount();
	for (i = 0; i < uniqueFlags.count(); i++) {
		SceUInt64 targetFlag = *(SceUInt64 *)uniqueFlags.get(i);
		SceUInt64 seq = 1uLL;
		SceUInt32 j = 0;

		while (j < count) {
			SpkgEntry *e = (SpkgEntry *)snapshot.get(j);
			if (e->state != SPKG_STATE_SKIPPED &&
			    e->flags == targetFlag &&
			    e->sequenceNumber == seq) {
				m_entries.append(e);
				seq++;
				j = 0;
				continue;
			}
			j++;
		}
	}

	for (i = 0; i < count; i++) {
		SpkgEntry *e = (SpkgEntry *)snapshot.get(i);
		if (e->state == SPKG_STATE_SKIPPED)
			m_entries.append(e);
	}

	for (i = 0; i < uniqueFlags.count(); i++)
		g_updaterFree(uniqueFlags.get(i));
	uniqueFlags.resetCount();
	*outHasWork = 1u;
}

/* 0x810087d8 */
int SpkgGroupBase::getPrimarySpkgType(SceUInt32 *outType)
{
	if (m_entries.count() == 0u)
		return SCE_UPDATER_ERR_NOT_FOUND;
	*outType = ((SpkgEntry *)m_entries.get(0))->spkgType;
	return 0;
}

/* 0x810087fc */
int SpkgGroupBase::getInspectedCount(SceUInt32 *outCount)
{
	if (m_entries.count() == 0u)
		return SCE_UPDATER_ERR_NOT_FOUND;
	*outCount = m_inspectedCount;
	return 0;
}
