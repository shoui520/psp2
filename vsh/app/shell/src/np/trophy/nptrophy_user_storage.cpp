/*
 * nptrophy_user_storage.cpp: TrophyUserStorage lifecycle, broken marker, and
 * title-record reading for SceNpTrophy
 * (0x812D3E84..0x812D3F79, 0x812D43B0..0x812D4467, 0x812D4780..0x812D48A7).
 */
#include "nptrophy_storage.h"
#include "nptrophy_net.h"

TrophyUserStorage::TrophyUserStorage(TrophyStorageArbiter *arbiter,
				     const SceKernelOpenPsId *openPsId,
				     int userId,
				     const TrophyCommId *commId)
	: m_openPsId(openPsId),
	  m_arbiter(arbiter),
	  m_userId(userId),
	  m_commId(commId),
	  m_accessMode(0),
	  m_activeTxnMask(0),
	  m_titleFile(),
	  m_transFile()
{
}

TrophyUserStorage::~TrophyUserStorage()
{
	if (m_titleFile.IsOpen()) {
		m_titleFile.Close();
	}
	if (m_transFile.IsOpen()) {
		m_transFile.Close();
	}
	if (m_dirGuard.IsAcquired()) {
		m_dirGuard.Release();
	}
}

bool TrophyUserStorage::IsOpen() const
{
	return m_titleFile.IsOpen() || m_transFile.IsOpen();
}

int TrophyUserStorage::Close()
{
	if (m_titleFile.IsOpen()) {
		int ret = m_titleFile.Close();
		if (ret < 0)
			return ret;
	}
	if (m_transFile.IsOpen()) {
		int ret = m_transFile.Close();
		if (ret < 0)
			return ret;
	}
	if (m_dirGuard.IsAcquired()) {
		int ret = m_dirGuard.Release();
		if (ret < 0)
			return ret;
	}
	return 0;
}

int TrophyUserStorage::CheckBrokenMarker(TrophyHandle *handle, bool *outBroken)
{
	*outBroken = false;
	TrophySimpleRecordFile markerFile(TROPHY_MAGIC_DATA_STAT);
	if (m_dirGuard.IsAcquired()) {
		char path[256];
		if (npTrophyJoinBaseFileOne(path, m_dirGuard.GetPath(), "TRPSTAT.DAT") >= 0) {
			bool exists = false;
			if (npTrophyPathExists(path, &exists) >= 0 && exists) {
				TrophySimpleHeader header;
				header.formatVersion = 0;
				header.flags = 0;
				if (markerFile.Open(handle, path, 0x10001, 0) >= 0 &&
				    markerFile.ReadHeader(handle, &header) >= 0 &&
				    markerFile.Close() >= 0) {
					*outBroken = true;
				}
			}
		}
	}
	return 0;
}

int TrophyUserStorage::OpenTransFile(TrophyHandle *handle, int accessMode)
{
	uint32_t flags = (accessMode == 2) ? 3u : 1u;
	flags |= 0x10000u;

	char path[256];
	int ret = npTrophyJoinBaseFileOne(path, m_dirGuard.GetPath(), "TRPTRANS.DAT");
	if (ret >= 0) {
		TrophyAccountCache *cache = reinterpret_cast<TrophyAccountCache *>(m_userId);
		ret = m_transFile.Open(handle, path, static_cast<int>(flags), 0, cache, m_commId);
		if (ret >= 0) {
			uint32_t fileFlags = 0;
			ret = m_transFile.GetFormatFlags(&fileFlags);
			if (ret >= 0) {
				if (fileFlags == TROPHY_FORMAT_VERSION_V1)
					return 0;
				ret = NP_TROPHY_ERR_FORMAT_VERSION_MISMATCH;
			}
		}
	}

	if (m_transFile.IsOpen()) {
		m_transFile.Close();
	}
	return ret;
}

int TrophyUserStorage::OpenTitleFile(TrophyHandle *handle, int accessMode)
{
	uint32_t flags = (accessMode == 2) ? 3u : 1u;
	flags |= 0x10000u;

	char path[256];
	int ret = npTrophyJoinBaseFileOne(path, m_dirGuard.GetPath(), "TRPTITLE.DAT");
	if (ret >= 0) {
		TrophyAccountCache *cache = reinterpret_cast<TrophyAccountCache *>(m_userId);
		ret = m_titleFile.Open(handle, path, static_cast<int>(flags), 0, cache, m_commId, 0);
		if (ret >= 0) {
			uint32_t fileFlags = 0;
			ret = m_titleFile.GetFormatFlags(&fileFlags);
			if (ret >= 0) {
				if (fileFlags == TROPHY_FORMAT_VERSION_V1)
					return 0;
				ret = NP_TROPHY_ERR_FORMAT_VERSION_MISMATCH;
			}
		}
	}

	if (m_titleFile.IsOpen()) {
		m_titleFile.Close();
	}
	return ret;
}

int TrophyUserStorage::Open(TrophyHandle *handle, uint32_t openFlags, int accessMode)
{
	TrophyMountSlot *slot = reinterpret_cast<TrophyMountSlot *>(m_arbiter);
	int ret;
	if ((openFlags & 0x10000000u) != 0) {
		ret = m_dirGuard.AcquireTitleBackup(slot, m_userId, m_commId);
	} else {
		ret = m_dirGuard.AcquireTitleData(slot, m_userId, m_commId);
	}
	if (ret >= 0) {
		uint32_t titleFormatFlags = 0;
		uint32_t transFormatFlags = 0;
		if ((openFlags & 1u) != 0) {
			ret = OpenTitleFile(handle, accessMode);
			if (ret >= 0) {
				ret = m_titleFile.GetFormatFlags(&titleFormatFlags);
			}
			if (ret >= 0) {
				TrophyTitleDataSnapshot snap;
				snap.Clear();
				ret = m_titleFile.ReadSnapshot(handle, &snap);
				if (ret >= 0 && snap.confMeta.sourceType == 2 && (openFlags & 2u) != 0) {
					openFlags &= ~2u;
				}
			}
		}
		if (ret >= 0 && (openFlags & 2u) != 0) {
			if ((openFlags & 1u) == 0) {
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
			} else {
				ret = OpenTransFile(handle, accessMode);
				if (ret >= 0) {
					ret = m_titleFile.GetFormatFlags(&transFormatFlags);
				}
				if (ret >= 0 && transFormatFlags != titleFormatFlags) {
					ret = NP_TROPHY_ERR_FLAGS_MISMATCH;
				}
			}
		}
		if (ret >= 0) {
			if (titleFormatFlags == 0 && transFormatFlags == 0) {
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
			} else {
				bool broken = false;
				ret = CheckBrokenMarker(handle, &broken);
				if (ret >= 0) {
					if (broken) {
						ret = NP_TROPHY_ERR_DATA_MARKED_BROKEN;
					} else if (titleFormatFlags != TROPHY_FORMAT_VERSION_V1) {
						ret = NP_TROPHY_ERR_FORMAT_VERSION_MISMATCH;
					} else {
						m_formatFlags = TROPHY_FORMAT_VERSION_V1;
						m_activeTxnMask = 0;
						m_accessMode = accessMode;
						return 0;
					}
				}
			}
		}
	}

	if (m_titleFile.IsOpen()) {
		m_titleFile.Close();
	}
	if (m_transFile.IsOpen()) {
		m_transFile.Close();
	}
	if (m_dirGuard.IsAcquired()) {
		m_dirGuard.Release();
	}
	return ret;
}

int TrophyUserStorage::ReadTitleRecord(TrophyHandle *handle, TrophyTitleRecord *outRecord)
{
	outRecord->commId = *m_commId;
	if (m_titleFile.IsOpen()) {
		int ret = m_titleFile.ReadSnapshot(handle, &outRecord->titleSnapshot);
		if (ret < 0)
			return ret;
	} else {
		outRecord->titleSnapshot.Clear();
	}

	if (m_transFile.IsOpen()) {
		int ret = m_transFile.GetJournal(handle, &outRecord->transJournal);
		if (ret < 0)
			return ret;
		ret = m_transFile.GetCounts(handle, &outRecord->transCounts);
		if (ret < 0)
			return ret;
		return 0;
	}

	outRecord->transJournal.Reset();
	outRecord->transCounts.Clear();
	return 0;
}

int TrophyUserStorage::VerifyTitleRecord(TrophyHandle *handle, const TrophyTitleRecord *expected)
{
	if (m_titleFile.IsOpen()) {
		int ret = m_titleFile.VerifySnapshot(handle, &expected->titleSnapshot);
		if (ret < 0)
			return ret;
	}
	if (m_transFile.IsOpen()) {
		int ret = m_transFile.VerifyJournal(handle, &expected->transJournal);
		if (ret < 0)
			return ret;
	}
	return 0;
}

int TrophyUserStorage::UnlockTrophy(TrophyHandle *handle, int trophyId,
				    const TrophyUnlockActionParams *params, uint32_t options,
				    int *outPlatinumId)
{
	if (!m_titleFile.IsOpen() || !m_transFile.IsOpen())
		return -2141907323; /* 0x80551685 */

	TrophyUnlockRequest req;
	req.trophyId = trophyId;
	req.accountCache = reinterpret_cast<TrophyAccountCache *>(m_userId);
	req.ticks = &params->ticks;
	req.offlineFlag = params->offlineFlag;
	req.deferredFlag = params->deferredFlag;

	TrophyUnlockDelta trophyDelta;
	TrophyUnlockDelta platDelta;
	sceClibMemset(&trophyDelta, 0, sizeof(trophyDelta));
	sceClibMemset(&platDelta, 0, sizeof(platDelta));

	int ret = m_titleFile.UnlockTrophy(handle, &req, options, &trophyDelta, &platDelta);
	if (ret < 0)
		return ret;

	if ((options & 1u) == 0 && trophyDelta.unlockedOffline == 0) {
		TrophyTransUnlockInput uin;
		uin.trophyId = trophyDelta.trophyId;
		uin.grade = trophyDelta.grade;
		uin.accountCache = reinterpret_cast<TrophyAccountCache *>(m_userId);
		uin.ticks = &params->ticks;
		uin.deferredFlag = trophyDelta.unlockedDeferred;
		ret = m_transFile.AddUnlockEntry(handle, &uin);
		if (ret < 0)
			return ret;
	}

	int platId = platDelta.trophyId;
	if (platId != -1 && (options & 1u) == 0 && platDelta.unlockedOffline == 0) {
		TrophyTransUnlockInput pin;
		pin.trophyId = platDelta.trophyId;
		pin.grade = 1;
		pin.accountCache = reinterpret_cast<TrophyAccountCache *>(m_userId);
		pin.ticks = &params->ticks;
		pin.deferredFlag = platDelta.unlockedDeferred;
		ret = m_transFile.AddUnlockEntry(handle, &pin);
		if (ret < 0)
			return ret;
		platId = platDelta.trophyId;
	}
	*outPlatinumId = platId;
	return 0;
}

int TrophyUserStorage::LockTrophy(TrophyHandle *handle, int trophyId, uint32_t options,
				  int *outPlatinumId)
{
	if (!m_titleFile.IsOpen() || !m_transFile.IsOpen())
		return -2141907323; /* 0x80551685 */

	TrophyUnlockDelta trophyDelta;
	TrophyUnlockDelta platDelta;
	sceClibMemset(&trophyDelta, 0, sizeof(trophyDelta));
	sceClibMemset(&platDelta, 0, sizeof(platDelta));

	int ret = m_titleFile.LockTrophy(handle, trophyId, options, &trophyDelta, &platDelta);
	if (ret < 0)
		return ret;

	if ((options & 1u) == 0) {
		ret = m_transFile.RemoveUnlockByTrophyId(handle, trophyId);
		if (ret < 0)
			return ret;
	}

	int platId = platDelta.trophyId;
	if (platId != -1 && (options & 1u) == 0) {
		ret = m_transFile.RemoveUnlockByTrophyId(handle, platId);
		if (ret < 0)
			return ret;
		platId = platDelta.trophyId;
	}
	*outPlatinumId = platId;
	return 0;
}

int TrophyUserStorage::UnlockAllTrophies(TrophyHandle *handle,
					 const TrophyUnlockActionParams *params, uint32_t options,
					 int *outPlatinumId)
{
	if (!m_titleFile.IsOpen() || !m_transFile.IsOpen())
		return -2141907323; /* 0x80551685 */

	TrophyTitleStaticMeta meta;
	TrophyTitleProgressSnapshot progress;
	sceClibMemset(&progress, 0, sizeof(progress));
	int ret = m_titleFile.ReadTitleStaticMeta(handle, &meta);
	if (ret < 0)
		return ret;
	ret = m_titleFile.ReadTitleProgress(handle, &progress);
	if (ret < 0)
		return ret;

	for (int i = 0; i < 128; i++) {
		uint32_t w = static_cast<uint32_t>(i) >> 5;
		uint32_t b = 1u << (static_cast<uint32_t>(i) & 31u);
		if ((meta.allMask.flagBits[w] & b) != 0 &&
		    (meta.platinumMask.flagBits[w] & b) == 0 &&
		    (progress.unlockedMask.flagBits[w] & b) == 0) {
			int platId = -1;
			ret = UnlockTrophy(handle, i, params, options, &platId);
			if (ret < 0)
				return ret;
			if (platId != -1)
				*outPlatinumId = platId;
		}
	}
	return 0;
}

int TrophyUserStorage::LockAllTrophies(TrophyHandle *handle, uint32_t options, int *outPlatinumId)
{
	if (!m_titleFile.IsOpen() || !m_transFile.IsOpen())
		return -2141907323; /* 0x80551685 */

	TrophyTitleStaticMeta meta;
	TrophyTitleProgressSnapshot progress;
	sceClibMemset(&progress, 0, sizeof(progress));
	int ret = m_titleFile.ReadTitleStaticMeta(handle, &meta);
	if (ret < 0)
		return ret;
	ret = m_titleFile.ReadTitleProgress(handle, &progress);
	if (ret < 0)
		return ret;

	for (int i = 0; i < 128; i++) {
		uint32_t w = static_cast<uint32_t>(i) >> 5;
		uint32_t b = 1u << (static_cast<uint32_t>(i) & 31u);
		if ((meta.allMask.flagBits[w] & b) != 0 &&
		    (meta.platinumMask.flagBits[w] & b) == 0 &&
		    (progress.unlockedMask.flagBits[w] & b) != 0) {
			int platId = -1;
			ret = LockTrophy(handle, i, options, &platId);
			if (ret < 0)
				return ret;
			if (platId != -1)
				*outPlatinumId = platId;
		}
	}
	return 0;
}

int TrophyUserStorage::UnlockGroupTrophies(TrophyHandle *handle, int groupId,
					   const TrophyUnlockActionParams *params, uint32_t options,
					   int *outPlatinumId)
{
	if (!m_titleFile.IsOpen() || !m_transFile.IsOpen())
		return -2141907323; /* 0x80551685 */

	TrophyGroupStaticMeta gmeta;
	TrophyGroupProgressSnapshot gprog;
	sceClibMemset(&gprog, 0, sizeof(gprog));
	int ret = m_titleFile.ReadGroupStaticMeta(handle, groupId, &gmeta);
	if (ret < 0)
		return ret;
	ret = m_titleFile.ReadGroupProgress(handle, groupId, &gprog);
	if (ret < 0)
		return ret;

	for (int i = 0; i < 128; i++) {
		uint32_t w = static_cast<uint32_t>(i) >> 5;
		uint32_t b = 1u << (static_cast<uint32_t>(i) & 31u);
		if ((gmeta.allMask.flagBits[w] & b) != 0 &&
		    (gmeta.gradeBits.platinum.flagBits[w] & b) == 0 &&
		    (gprog.unlockedMask.flagBits[w] & b) == 0) {
			int platId = -1;
			ret = UnlockTrophy(handle, i, params, options, &platId);
			if (ret < 0)
				return ret;
			if (platId != -1)
				*outPlatinumId = platId;
		}
	}
	return 0;
}

int TrophyUserStorage::LockGroupTrophies(TrophyHandle *handle, int groupId, uint32_t options,
					 int *outPlatinumId)
{
	if (!m_titleFile.IsOpen() || !m_transFile.IsOpen())
		return -2141907323; /* 0x80551685 */

	TrophyGroupStaticMeta gmeta;
	TrophyGroupProgressSnapshot gprog;
	sceClibMemset(&gprog, 0, sizeof(gprog));
	int ret = m_titleFile.ReadGroupStaticMeta(handle, groupId, &gmeta);
	if (ret < 0)
		return ret;
	ret = m_titleFile.ReadGroupProgress(handle, groupId, &gprog);
	if (ret < 0)
		return ret;

	for (int i = 0; i < 128; i++) {
		uint32_t w = static_cast<uint32_t>(i) >> 5;
		uint32_t b = 1u << (static_cast<uint32_t>(i) & 31u);
		if ((gmeta.allMask.flagBits[w] & b) != 0 &&
		    (gmeta.gradeBits.platinum.flagBits[w] & b) == 0 &&
		    (gprog.unlockedMask.flagBits[w] & b) != 0) {
			int platId = -1;
			ret = LockTrophy(handle, i, options, &platId);
			if (ret < 0)
				return ret;
			if (platId != -1)
				*outPlatinumId = platId;
		}
	}
	return 0;
}

int TrophyUserStorage::GetGroupMask(TrophyHandle *handle, uint32_t *outGroupMask)
{
	TrophyTitleStaticMeta meta;
	int ret = m_titleFile.ReadTitleStaticMeta(handle, &meta);
	if (ret < 0)
		return ret;
	*outGroupMask = meta.groupMask;
	return 0;
}

int TrophyUserStorage::GetUnlockedAndAllMasks(TrophyHandle *handle,
					      NpTrophyFlagArray *outUnlocked,
					      NpTrophyFlagArray *outAll)
{
	TrophyTitleStaticMeta meta;
	int ret = m_titleFile.ReadTitleStaticMeta(handle, &meta);
	if (ret < 0)
		return ret;
	TrophyTitleProgressSnapshot progress;
	sceClibMemset(&progress, 0, sizeof(progress));
	ret = m_titleFile.ReadTitleProgress(handle, &progress);
	if (ret < 0)
		return ret;
	*outUnlocked = progress.unlockedMask;
	*outAll = meta.allMask;
	return 0;
}

int TrophyUserStorage::GetTitleProgressView(TrophyHandle *handle,
					    void *outStaticInfo,
					    TrophyTitleProgressView *outProgress)
{
	TrophyTitleStaticMeta meta;
	int ret = m_titleFile.ReadTitleStaticMeta(handle, &meta);
	if (ret < 0)
		return ret;

	TrophyTitleProgressSnapshot progress;
	sceClibMemset(&progress, 0, sizeof(progress));
	ret = m_titleFile.ReadTitleProgress(handle, &progress);
	if (ret < 0)
		return ret;

	m_commId->CopyTo(&outProgress->commId);
	outProgress->unlockedCounts.platinum = static_cast<uint32_t>(
		npTrophyBitsetAnd(&meta.platinumMask, &progress.unlockedMask, NULL));
	outProgress->unlockedCounts.gold = static_cast<uint32_t>(
		npTrophyBitsetAnd(&meta.goldMask, &progress.unlockedMask, NULL));
	outProgress->unlockedCounts.silver = static_cast<uint32_t>(
		npTrophyBitsetAnd(&meta.silverMask, &progress.unlockedMask, NULL));
	outProgress->unlockedCounts.bronze = static_cast<uint32_t>(
		npTrophyBitsetAnd(&meta.bronzeMask, &progress.unlockedMask, NULL));

	TrophyGradeBitsets gradeBits;
	gradeBits.platinum = meta.platinumMask;
	gradeBits.gold = meta.goldMask;
	gradeBits.silver = meta.silverMask;
	gradeBits.bronze = meta.bronzeMask;
	outProgress->progressPercent = static_cast<uint32_t>(
		npTrophyComputeProgressFromBitsets(&gradeBits, &outProgress->unlockedCounts));
	outProgress->snapshot.lastCommitTick = progress.installedTick;
	outProgress->snapshot.installedTick = progress.lastModifiedTick;
	outProgress->snapshot.lastModifiedTick = progress.lastUnlockedTick;
	outProgress->snapshot.lastUnlockedTick = progress.lastSyncedTick;
	outProgress->snapshot.lastSyncedTick.secureTick.tick = progress.serverTimestamp;
	outProgress->snapshot.lastSyncedTick.localTick = progress.displayUpdatedTick.secureTick;
	outProgress->snapshot.serverTimestamp = progress.displayUpdatedTick.localTick.tick;

	if (outStaticInfo != NULL)
		npTrophyExportTitleStaticInfo(&meta, outStaticInfo);
	return 0;
}

int TrophyUserStorage::GetGroupProgressView(TrophyHandle *handle,
					    int groupId,
					    void *outStaticInfo,
					    TrophyGroupProgressView *outProgress)
{
	TrophyGroupStaticMeta meta;
	int ret = m_titleFile.ReadGroupStaticMeta(handle, groupId, &meta);
	if (ret < 0)
		return ret;

	TrophyGroupProgressSnapshot progress;
	sceClibMemset(&progress, 0, sizeof(progress));
	ret = m_titleFile.ReadGroupProgress(handle, groupId, &progress);
	if (ret < 0)
		return ret;

	outProgress->groupId = groupId;
	outProgress->unlockedCounts.platinum = static_cast<uint32_t>(
		npTrophyBitsetAnd(&meta.gradeBits.platinum, &progress.unlockedMask, NULL));
	outProgress->unlockedCounts.gold = static_cast<uint32_t>(
		npTrophyBitsetAnd(&meta.gradeBits.gold, &progress.unlockedMask, NULL));
	outProgress->unlockedCounts.silver = static_cast<uint32_t>(
		npTrophyBitsetAnd(&meta.gradeBits.silver, &progress.unlockedMask, NULL));
	outProgress->unlockedCounts.bronze = static_cast<uint32_t>(
		npTrophyBitsetAnd(&meta.gradeBits.bronze, &progress.unlockedMask, NULL));
	outProgress->progressPercent = static_cast<uint32_t>(
		npTrophyComputeProgressFromBitsets(&meta.gradeBits, &outProgress->unlockedCounts));
	outProgress->snapshot.lastUnlockedTick = progress.lastUnlockedTick;
	outProgress->snapshot.displayUpdatedTick = progress.displayUpdatedTick;

	if (outStaticInfo != NULL)
		npTrophyExportGroupStaticInfo(&meta, outStaticInfo);
	return 0;
}

int TrophyUserStorage::GetTrophyStateView(TrophyHandle *handle,
					  int trophyId,
					  void *outStaticInfo,
					  TrophyEntryStateView *outState)
{
	TrophyUnlockStateInfo unlock;
	sceClibMemset(&unlock, 0, sizeof(unlock));
	int ret = m_titleFile.ReadTrophyUnlockState(handle, trophyId, &unlock);
	if (ret < 0)
		return ret;

	TrophyEntryStaticMeta meta;
	ret = m_titleFile.ReadTrophyStaticMeta(handle, trophyId, &meta);
	if (ret < 0)
		return ret;

	outState->trophyId = trophyId;
	outState->unlockFlags = 0;
	if (unlock.unlockedOffline != 0)
		outState->unlockFlags |= 1u;
	if (unlock.unlockedDeferred != 0)
		outState->unlockFlags |= 2u;
	outState->unlockedSecureTick = unlock.secureTick;
	outState->unlockedLocalTick = unlock.localTick;
	outState->unlocked = (unlock.unlocked != 0) ? 1u : 0u;
	outState->visible = (unlock.unlocked != 0 || meta.hidden == 0) ? 1u : 0u;

	if (outStaticInfo != NULL)
		npTrophyExportTrophyStaticInfo(&meta, outStaticInfo);
	return 0;
}

int TrophyUserStorage::RemoveDirectory(int userId, const TrophyCommId *commId)
{
	int ret = npTrophyRemoveUr0DataDir(userId, commId, "");
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyUserStorage::GetGameProgressInfo(TrophyHandle *handle, void *outGameDetails)
{
	TrophyTitleProgressView view;
	uint8_t staticBuf[0x80];
	int ret = GetTitleProgressView(handle, staticBuf, &view);
	if (ret < 0)
		return ret;

	NpTrophyGameData *out = static_cast<NpTrophyGameData *>(outGameDetails);
	uint32_t total = view.unlockedCounts.platinum + view.unlockedCounts.gold +
			 view.unlockedCounts.silver + view.unlockedCounts.bronze;
	out->unlockedTrophies = total;
	out->unlockedPlatinum = view.unlockedCounts.platinum;
	out->unlockedGold = view.unlockedCounts.gold;
	out->unlockedSilver = view.unlockedCounts.silver;
	out->unlockedBronze = view.unlockedCounts.bronze;
	out->progressPercentage = view.progressPercent;
	return 0;
}

int TrophyUserStorage::GetGroupProgressInfo(TrophyHandle *handle, int groupId,
					    void *outGroupDetails)
{
	TrophyGroupProgressView view;
	uint8_t staticBuf[0x50];
	int ret = GetGroupProgressView(handle, groupId, staticBuf, &view);
	if (ret < 0)
		return ret;

	NpTrophyGroupData *out = static_cast<NpTrophyGroupData *>(outGroupDetails);
	uint32_t total = view.unlockedCounts.platinum + view.unlockedCounts.gold +
			 view.unlockedCounts.silver + view.unlockedCounts.bronze;
	out->groupId = groupId;
	out->unlockedTrophies = total;
	out->unlockedPlatinum = view.unlockedCounts.platinum;
	out->unlockedGold = view.unlockedCounts.gold;
	out->unlockedSilver = view.unlockedCounts.silver;
	out->unlockedBronze = view.unlockedCounts.bronze;
	out->progressPercentage = view.progressPercent;
	return 0;
}

int TrophyUserStorage::GetTrophyUnlockInfo(TrophyHandle *handle, int trophyId,
					   bool *outVisible, void *outTrophyData)
{
	TrophyEntryStateView state;
	uint8_t staticBuf[0x30];
	int ret = GetTrophyStateView(handle, trophyId, staticBuf, &state);
	if (ret < 0)
		return ret;

	NpTrophyData *out = static_cast<NpTrophyData *>(outTrophyData);
	*outVisible = (state.visible != 0);
	out->trophyId = trophyId;
	out->unlocked = (state.unlocked != 0) ? 1 : 0;
	out->timestamp = state.unlockedSecureTick.tick;
	return 0;
}

int TrophyUserStorage::CreateTransFile(TrophyHandle *handle, uint32_t formatFlags,
				       const void *serverTag)
{
	char path[256];
	int ret = npTrophyJoinBaseFileOne(path, m_dirGuard.GetPath(), "TRPTRANS.DAT");
	if (ret >= 0) {
		TrophyTransCreateParams params;
		params.formatFlags = formatFlags;
		params.openPsId = m_openPsId;
		params.accountCache = reinterpret_cast<TrophyAccountCache *>(m_userId);
		params.commId = m_commId;
		params.serverTag = serverTag;
		params.initialSequence = 0;
		params.initialJournalState = 1;
		params.capacity = 144;
		ret = m_transFile.Create(handle, path, 0x10603, 6, &params);
		if (ret >= 0)
			return 0;
	}
	if (m_transFile.IsOpen())
		m_transFile.Close();
	return ret;
}

int TrophyUserStorage::CreateTitleFile(TrophyHandle *handle, uint32_t formatFlags,
				       const TrophyDualTick *ticks,
				       const TrophyConfMeta *confMeta,
				       uint32_t titleFlags, const TrophyConfData *confData)
{
	char path[256];
	int ret = npTrophyJoinBaseFileOne(path, m_dirGuard.GetPath(), "TRPTITLE.DAT");
	if (ret >= 0) {
		TrophyTitleMigrateParams params;
		params.formatFlags = formatFlags;
		params.openPsId = m_openPsId;
		params.accountCache = reinterpret_cast<TrophyAccountCache *>(m_userId);
		params.commId = m_commId;
		params.confMeta = confMeta;
		params.titleFlags = titleFlags;
		params.confData = confData;
		params.modifiedTick = ticks;
		uint64_t seq0 = 0;
		uint64_t seq1 = 0;
		uint64_t seq2 = 0;
		ret = npTrophyGenerateInitialSequence(&seq0);
		if (ret >= 0)
			ret = npTrophyGenerateInitialSequence(&seq1);
		if (ret >= 0)
			ret = npTrophyGenerateInitialSequence(&seq2);
		if (ret >= 0) {
			ret = m_titleFile.CreateFresh(handle, path, 0x10603, 6, &params);
			if (ret >= 0)
				return 0;
		}
	}
	if (m_titleFile.IsOpen())
		m_titleFile.Close();
	return ret;
}

int TrophyUserStorage::Create(TrophyHandle *handle, const TrophyUserStorageInstallArgs *args,
			      uint32_t fileMask)
{
	uint32_t created = 0;
	TrophyMountSlot *slot = reinterpret_cast<TrophyMountSlot *>(m_arbiter);
	int ret = m_dirGuard.AcquireTitleData(slot, m_userId, m_commId);
	if (ret >= 0) {
		if ((fileMask & 1u) != 0) {
			ret = CreateTitleFile(handle, 0x10000u, args->ticks, args->confMeta,
					      args->titleFlags, args->confData);
			if (ret >= 0)
				created = 1;
		}
		if (ret >= 0 && (fileMask & 2u) != 0) {
			ret = CreateTransFile(handle, 0x10000u, args->serverTag);
			if (ret >= 0) {
				TrophyTransRegisterInput reg;
				reg.ticks = args->ticks;
				reg.deferredFlag = args->deferredFlag;
				ret = m_transFile.AddRegisterEntry(handle, &reg);
				if (ret >= 0)
					created |= 2u;
			}
		}
	}
	if (ret >= 0) {
		m_activeTxnMask = created;
		m_formatFlags = 0x10000u;
		m_accessMode = 2;
		return 0;
	}
	if (m_titleFile.IsOpen())
		m_titleFile.Close();
	if (m_transFile.IsOpen())
		m_transFile.Close();
	if (m_dirGuard.GetPath() != NULL)
		m_dirGuard.Release();
	return ret;
}

int TrophyUserStorage::CreateMigrated(TrophyHandle *handle,
				      const TrophyUserStorageInstallArgs *args,
				      uint32_t fileMask, TrophyUserStorage *oldStorage)
{
	if (fileMask != 3u)
		return -2141907452; /* 0x80551604 */

	TrophyMountSlot *slot = reinterpret_cast<TrophyMountSlot *>(m_arbiter);
	int ret = m_dirGuard.AcquireTitleData(slot, m_userId, m_commId);
	if (ret >= 0) {
		TrophyAccountCache *cache = reinterpret_cast<TrophyAccountCache *>(m_userId);
		char path[256];
		ret = npTrophyJoinBaseFileOne(path, m_dirGuard.GetPath(), "TRPTITLE.DAT");
		if (ret >= 0) {
			TrophyTitleMigrateParams tparams;
			tparams.formatFlags = 0x10000u;
			tparams.openPsId = m_openPsId;
			tparams.accountCache = cache;
			tparams.commId = m_commId;
			tparams.confMeta = args->confMeta;
			tparams.titleFlags = args->titleFlags;
			tparams.confData = args->confData;
			tparams.modifiedTick = args->ticks;
			ret = m_titleFile.CreateMigrated(handle, path, 0x10603, 6,
							 &oldStorage->m_titleFile, &tparams);
		}
		if (ret >= 0) {
			ret = npTrophyJoinBaseFileOne(path, m_dirGuard.GetPath(), "TRPTRANS.DAT");
			if (ret >= 0) {
				TrophyTransMigrateParams xparams;
				xparams.formatFlags = 0x10000u;
				xparams.openPsId = m_openPsId;
				xparams.accountCache = cache;
				xparams.commId = m_commId;
				xparams.serverTag = args->serverTag;
				xparams.capacity = 144;
				ret = m_transFile.CreateMigrated(handle, path, 0x10603, 6,
								 &oldStorage->m_transFile,
								 &xparams);
			}
		}
	}
	if (ret >= 0) {
		m_accessMode = 2;
		m_activeTxnMask = 3u;
		m_formatFlags = 0x10000u;
		return 0;
	}
	if (m_titleFile.IsOpen())
		m_titleFile.Close();
	if (m_transFile.IsOpen())
		m_transFile.Close();
	if (m_dirGuard.GetPath() != NULL)
		m_dirGuard.Release();
	return ret;
}

int TrophyUserStorage::BeginTransactions(TrophyHandle *handle, uint32_t journalState,
					 uint32_t fileMask)
{
	TrophyAccountCache *cache = reinterpret_cast<TrophyAccountCache *>(m_userId);
	if ((fileMask & 1u) != 0) {
		int ret = m_titleFile.BeginTransaction(handle, journalState, 1024);
		if (ret < 0)
			return ret;
		bool bound = false;
		uint64_t seq = 0;
		ret = m_titleFile.BindAccountIfUnbound(handle, cache, &bound, &seq);
		if (ret < 0)
			return ret;
	}
	if (m_transFile.IsOpen() && (fileMask & 2u) != 0) {
		int ret = m_transFile.BeginTransaction(handle, journalState, 1024);
		if (ret < 0)
			return ret;
		bool bound = false;
		uint64_t seq = 0;
		ret = m_transFile.BindAccountIfUnbound(handle, cache, &bound, &seq);
		if (ret < 0)
			return ret;
	}
	m_activeTxnMask = fileMask;
	return 0;
}

int TrophyUserStorage::CommitTransactions(TrophyHandle *handle, const TrophyDualTick *ticks,
					  TrophyTitleRecord *outRecord)
{
	if ((m_activeTxnMask & 1u) != 0) {
		int ret = m_titleFile.CommitTransaction(handle, ticks);
		if (ret < 0)
			return ret;
	}
	if (m_transFile.IsOpen() && (m_activeTxnMask & 2u) != 0) {
		int ret = m_transFile.CommitTransaction(handle, ticks);
		if (ret < 0)
			return ret;
	}
	if (m_titleFile.IsOpen()) {
		int ret = m_titleFile.ReadSnapshot(handle, &outRecord->titleSnapshot);
		if (ret < 0)
			return ret;
	}
	if (m_transFile.IsOpen()) {
		int ret = m_transFile.GetJournal(handle, &outRecord->transJournal);
		if (ret < 0)
			return ret;
		ret = m_transFile.GetCounts(handle, &outRecord->transCounts);
		if (ret < 0)
			return ret;
	}
	m_activeTxnMask = 0;
	return 0;
}

__attribute__((noinline)) int TrophyUserStorage::ApplySyncSessionInternal(
	TrophyHandle *handle, const TrophyDualTick *ticks,
	TrophySyncSessionBase *syncSession,
	uint32_t *outSyncFlags,
					NpTrophyFlagArray *outSyncedTrophies,
					int *outUnlockedPlatinumId)
{
	*outUnlockedPlatinumId = -1;
	*outSyncFlags = 0;
	sceClibMemset(outSyncedTrophies, 0, sizeof(*outSyncedTrophies));

	if (syncSession == NULL) {
		*outSyncFlags = 1u;
		return 0;
	}

	TrophySyncTitleResultBase *result =
		static_cast<TrophyTitleSyncSession *>(syncSession)->FindTitleResult(m_commId);
	if (result == NULL) {
		if (m_transFile.IsOpen()) {
			TrophyTransCounts counts;
			int ret = m_transFile.GetCounts(handle, &counts);
			if (ret < 0)
				return ret;
			if (counts.pendingCount != 0)
				*outSyncFlags |= 0x100u;
		}
		return 0;
	}

	uint32_t unrecognizedCount = 0;
	TrophyUnlockDelta platDelta;
	sceClibMemset(&platDelta, 0, sizeof(platDelta));
	int ret = m_titleFile.MergeSyncResult(handle,
					      reinterpret_cast<TrophyAccountCache *>(m_userId),
					      result, ticks, &unrecognizedCount, &platDelta);
	if (ret < 0)
		return ret;
	if (unrecognizedCount != 0)
		*outSyncFlags |= 0x200u;

	if (!m_transFile.IsOpen())
		return 0;

	TrophyTransCounts remaining;
	ret = m_transFile.ApplySyncResults(handle, result, &remaining, outSyncedTrophies);
	if (ret < 0)
		return ret;
	if (remaining.pendingCount != 0)
		*outSyncFlags |= 0x100u;

	if (platDelta.trophyId != -1 && platDelta.unlocked && !platDelta.unlockedOffline) {
		TrophyTransUnlockInput input;
		input.trophyId = platDelta.trophyId;
		input.grade = platDelta.grade;
		input.accountCache = reinterpret_cast<TrophyAccountCache *>(m_userId);
		input.ticks = ticks;
		input.deferredFlag = platDelta.unlockedDeferred;
		ret = m_transFile.AddUnlockEntry(handle, &input);
		if (ret < 0)
			return ret;
		*outUnlockedPlatinumId = platDelta.trophyId;
	}
	return 0;
}

__attribute__((noinline)) int TrophyUserStorage::ApplySyncSession(
	TrophyHandle *handle, const TrophyDualTick *ticks,
	TrophySyncSessionBase *syncSession, uint32_t *outSyncFlags,
	NpTrophyFlagArray *outSyncedTrophies, int *outUnlockedPlatinumId)
{
	int ret = ApplySyncSessionInternal(handle, ticks, syncSession, outSyncFlags,
					   outSyncedTrophies, outUnlockedPlatinumId);
	return (ret >= 0) ? 0 : ret;
}

__attribute__((noinline)) int TrophyUserStorage::ApplyRegisterAndSync(
	TrophyHandle *handle, const TrophyDualTick *ticks, const char *titleId,
	bool keepDeferred, TrophySyncSessionBase *syncSession, uint32_t *outSyncFlags,
	NpTrophyFlagArray *outSyncedTrophies, int *outUnlockedPlatinumId)
{
	int ret = m_titleFile.UpdateModifiedTicks(handle, ticks);
	if (ret < 0)
		return ret;
	if (titleId != NULL) {
		ret = m_titleFile.RecordTitleId(handle, titleId);
		if (ret < 0)
			return ret;
	}
	if (!keepDeferred) {
		ret = m_titleFile.ClearAllDeferredFlags(handle);
		if (ret < 0)
			return ret;
		ret = m_transFile.ClearAllDeferred(handle);
		if (ret < 0)
			return ret;
	}
	ret = ApplySyncSessionInternal(handle, ticks, syncSession, outSyncFlags, outSyncedTrophies,
			       outUnlockedPlatinumId);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyUserStorage::PrepareUploadSyncSession(TrophyHandle *handle,
						TrophySyncSessionBase *syncSession)
{
	TrophySyncTitleRequestBase *req = NULL;
	int ret = syncSession->AddTitle(m_commId, 128u, &req);
	if (ret < 0)
		return ret;
	ret = m_transFile.PopulateUploadBatch(handle, req);
	if (ret < 0)
		return ret;
	return 0;
}

__attribute__((noinline)) int TrophyUserStorage::WriteBrokenMarker(
	TrophyHandle *handle, const TrophyBrokenMarker *marker)
{
	TrophySimpleRecordFile markerFile(0xCB05E18Fu);
	if (m_dirGuard.IsAcquired()) {
		char path[256];
		bool exists = false;
		if (npTrophyJoinBaseFileOne(path, m_dirGuard.GetPath(), "TRPSTAT.DAT") >= 0 &&
		    npTrophyPathExists(path, &exists) >= 0 && !exists) {
			TrophySimpleHeader hdr;
			hdr.formatVersion = marker->reason;
			hdr.flags = static_cast<uint32_t>(marker->errorCode);
			if (markerFile.Create(handle, path, 0x10603u, 6u, &hdr) >= 0)
				markerFile.Close();
		}
	}
	return 0;
}

__attribute__((noinline)) int TrophyUserStorage::BackupDirectory(int userId,
								 const TrophyCommId *commId,
								 uint8_t *outBackedUp)
{
	int ret = npTrophyRemoveUr0DataDir(userId, commId, "_BK");
	if (ret < 0)
		return ret;
	ret = npTrophyRenameUr0DataDir(userId, commId, "", "_BK");
	if (ret < 0) {
		if (ret == -2141907324)
			return -2141907275; /* 0x805516B5 */
		return ret;
	}
	*outBackedUp = 1;
	return 0;
}

__attribute__((noinline)) int TrophyUserStorage::RestoreDirectory(int userId,
								  const TrophyCommId *commId,
								  uint8_t *ioBackedUp)
{
	if (*ioBackedUp == 0)
		return 0;
	int ret = npTrophyRemoveUr0DataDir(userId, commId, "");
	if (ret < 0)
		return ret;
	ret = npTrophyRenameUr0DataDir(userId, commId, "_BK", "");
	if (ret < 0)
		return ret;
	*ioBackedUp = 0;
	return 0;
}
