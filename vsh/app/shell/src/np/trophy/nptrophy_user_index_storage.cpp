/*
 * nptrophy_user_index_storage.cpp: directory lock guard and TRPUSER.DAT
 * user index storage controller for SceNpTrophy
 * (0x812CE3B8..0x812CE46F, 0x812D5AAC..0x812D6027).
 */
#include "nptrophy_core_mgr.h"
#include "nptrophy_storage.h"

static inline bool isCorruptOrMissingIndexError(int err)
{
	if (((static_cast<unsigned int>(err) >> 16) & 0xFFFu) == 0x14u)
		return true;
	return err == -2141907320 || /* 0x80551688 */
	       err == -2141907318 || /* 0x8055168A */
	       err == -2141907316 || /* 0x8055168C */
	       err == NP_TROPHY_ERR_USER_DAT_MISSING;
}

TrophyDataDirGuard::~TrophyDataDirGuard()
{
	if (m_owner != 0) {
		m_owner->arbiter->ReleaseMount(m_owner, m_mountSlot, false);
	}
}

int TrophyDataDirGuard::AcquireUserRoot(TrophyMountSlot *slot, int userId)
{
	TrophyRefCountedMount **mountSlot = &slot->mountPtr;
	int ret = slot->arbiter->AcquireSystemMount(slot, userId, mountSlot);
	if (ret < 0)
		return ret;
	m_mountSlot = mountSlot;
	m_owner = slot;
	return 0;
}

int TrophyDataDirGuard::AcquireTitleData(TrophyMountSlot *slot, int userId,
					 const TrophyCommId *commId)
{
	TrophyRefCountedMount **mountSlot = &slot->dataMountPtr;
	int ret = slot->arbiter->AcquireTitleDataMount(slot, userId, commId, mountSlot);
	if (ret < 0)
		return ret;
	m_mountSlot = mountSlot;
	m_owner = slot;
	return 0;
}

int TrophyDataDirGuard::AcquireTitleBackup(TrophyMountSlot *slot, int userId,
					   const TrophyCommId *commId)
{
	TrophyRefCountedMount **mountSlot = &slot->backupMountPtr;
	int ret = slot->arbiter->AcquireTitleBackupMount(slot, userId, commId, mountSlot);
	if (ret < 0)
		return ret;
	m_mountSlot = mountSlot;
	m_owner = slot;
	return 0;
}

int TrophyDataDirGuard::Release()
{
	if (m_owner != 0) {
		int ret = m_owner->arbiter->ReleaseMount(m_owner, m_mountSlot, false);
		if (ret < 0)
			return ret;
		m_owner = 0;
		m_mountSlot = 0;
	}
	return 0;
}

const char *TrophyDataDirGuard::GetPath() const
{
	return (*m_mountSlot)->GetPath();
}

TrophyUserIndexStorage::TrophyUserIndexStorage(TrophyStorageArbiter *arbiter,
					       const SceKernelOpenPsId *openPsId, int userId)
	: m_arbiter(arbiter),
	  m_userId(userId),
	  m_openPsId(openPsId)
{
}

TrophyUserIndexStorage::~TrophyUserIndexStorage()
{
	if (m_indexFile.IsOpen())
		m_indexFile.Close();
}

bool TrophyUserIndexStorage::IsOpen() const
{
	return static_cast<bool>(m_isOpen);
}

int TrophyUserIndexStorage::Close()
{
	if (m_indexFile.IsOpen()) {
		int ret = m_indexFile.Close();
		if (ret < 0)
			return ret;
	}
	if (m_dirGuard.IsAcquired()) {
		int ret = m_dirGuard.Release();
		if (ret < 0)
			return ret;
	}
	m_isOpen = 0;
	return 0;
}

int TrophyUserIndexStorage::RemoveIndexFile()
{
	TrophyDataDirGuard guard;
	int ret = guard.AcquireUserRoot(reinterpret_cast<TrophyMountSlot *>(m_arbiter), m_userId);
	if (ret < 0)
		return ret;

	char path[256];
	ret = npTrophyJoinBaseFile(path, guard.GetPath(), "TRPUSER.DAT");
	if (ret < 0)
		return ret;

	bool exists = false;
	ret = npTrophyPathExists(path, &exists);
	if (ret < 0)
		return ret;

	if (exists) {
		ret = npTrophyRemoveFile(path);
		if (ret < 0)
			return ret;
	}

	ret = guard.Release();
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyUserIndexStorage::HasAnyInstalledTitleDir(TrophyHandle *handle, int userId,
						    bool *outHasAny)
{
	TrophyDir dir;
	char dirname[256];
	int ret = npTrophyUr0DataRootPath(dirname, userId);
	if (ret < 0)
		return ret;

	bool exists = false;
	ret = npTrophyPathExists(dirname, &exists);
	if (ret < 0)
		return ret;
	if (!exists) {
		*outHasAny = false;
		return 0;
	}

	ret = dir.Open(dirname, true);
	if (ret < 0)
		return ret;

	*outHasAny = false;
	TrophyDirEntry entry;
	bool hasEntry = false;
	for (;;) {
		ret = dir.Read(&entry, &hasEntry);
		if (ret < 0)
			return ret;
		if (!hasEntry)
			break;
		if (entry.kind == 0 &&
		    sceClibStrncmp(entry.name, ".", 2) != 0 &&
		    sceClibStrncmp(entry.name, "..", 3) != 0 &&
		    !npTrophyIsSceTropDirName(entry.name) &&
		    npTrophyParseCommDirName(entry.name, 0)) {
			*outHasAny = true;
			break;
		}
	}

	(void)handle;
	ret = dir.Close();
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyUserIndexStorage::CreateFresh(TrophyHandle *handle, const char *path,
					const TrophyDualTick *commitTicks)
{
	bool hasTitles = false;
	int ret = HasAnyInstalledTitleDir(handle, m_userId, &hasTitles);
	if (ret >= 0) {
		SceRtcTick now;
		now.tick = 0;
		ret = npTrophyGetCurrentTick(&now);
		if (ret >= 0) {
			TrophyUserIndexCreateParams params;
			params.formatFlags = TROPHY_FORMAT_VERSION_V1;
			params.openPsId = m_openPsId;
			params.accountCache = reinterpret_cast<TrophyAccountCache *>(m_userId);

			ret = m_indexFile.Create(handle, path, 0x10603, 6, &params);
			if (ret >= 0 && (!hasTitles || (ret = m_indexFile.SetNeedsRecoveryFlag(handle)) >= 0)) {
				ret = m_indexFile.CommitTransaction(handle, commitTicks);
				if (ret >= 0)
					return 0;
			}
		}
	}

	if (m_indexFile.IsOpen()) {
		m_indexFile.Close();
	}
	RemoveIndexFile();
	return ret;
}

int TrophyUserIndexStorage::Open(TrophyHandle *handle, int accessMode,
				 const TrophyDualTick *commitTicks)
{
	int ret = m_dirGuard.AcquireUserRoot(
		reinterpret_cast<TrophyMountSlot *>(m_arbiter), m_userId);
	if (ret >= 0) {
		char path[256];
		ret = npTrophyJoinBaseFile(path, m_dirGuard.GetPath(), "TRPUSER.DAT");
		if (ret >= 0) {
			bool exists = false;
			ret = npTrophyPathExists(path, &exists);
			if (ret >= 0) {
				if (accessMode == 2) {
					if (exists) {
						TrophyAccountCache *cache =
							reinterpret_cast<TrophyAccountCache *>(m_userId);
						ret = m_indexFile.Open(handle, path, 0x10003, 0, cache);
						if (ret < 0) {
							if (isCorruptOrMissingIndexError(ret)) {
								RemoveIndexFile();
							} else if (m_indexFile.IsOpen()) {
								m_indexFile.Close();
							}
						}
					} else {
						ret = CreateFresh(handle, path, commitTicks);
					}
					if (ret >= 0) {
						m_isOpen = 1;
						return 0;
					}
				} else {
					if (!exists) {
						m_isOpen = 1;
						return 0;
					}
					TrophyAccountCache *cache =
						reinterpret_cast<TrophyAccountCache *>(m_userId);
					ret = m_indexFile.Open(handle, path, 0x10001, 0, cache);
					if (ret < 0) {
						if (isCorruptOrMissingIndexError(ret)) {
							RemoveIndexFile();
						} else if (m_indexFile.IsOpen()) {
							m_indexFile.Close();
						}
					} else {
						m_isOpen = 1;
						return 0;
					}
				}
			}
		}
	}

	if (m_dirGuard.IsAcquired()) {
		m_dirGuard.Release();
	}
	return ret;
}

int TrophyUserIndexStorage::RemoveTitle(TrophyHandle *handle, const TrophyCommId *commId)
{
	TrophyDualTick now;
	now.Clear();
	int ret = npTrophyGetDualTick(&now);
	if (ret < 0)
		return ret;

	ret = m_indexFile.BeginTransaction(handle, 7, 1024);
	if (ret >= 0) {
		bool bound = false;
		uint64_t accountId = 0;
		ret = m_indexFile.BindAccountIfUnbound(
			handle, reinterpret_cast<TrophyAccountCache *>(m_userId), &bound, &accountId);
		if (ret >= 0)
			ret = 0;
	}
	if (ret < 0)
		return ret;

	int removedSlot = -1;
	ret = m_indexFile.RemoveTitle(handle, commId, &removedSlot);
	if (ret < 0)
		return ret;

	ret = m_indexFile.CommitTransaction(handle, &now);
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyUserIndexStorage::AddTitle(TrophyHandle *handle, TrophyTitleRecord *ioRecord)
{
	TrophyUserIndexSummary summary;
	sceClibMemset(&summary, 0, sizeof(summary));
	int ret = m_indexFile.ReadSummary(handle, &summary);
	if (ret < 0)
		return ret;
	if (summary.totalTitles >= TROPHY_MAX_INSTALLED_TITLES)
		return NP_TROPHY_ERR_MAX_TITLES_REACHED;

	TrophyDualTick now;
	now.Clear();
	ret = npTrophyGetDualTick(&now);
	if (ret < 0)
		return ret;

	ret = m_indexFile.BeginTransaction(handle, 6, 1024);
	if (ret >= 0) {
		bool bound = false;
		uint64_t accountId = 0;
		ret = m_indexFile.BindAccountIfUnbound(
			handle, reinterpret_cast<TrophyAccountCache *>(m_userId), &bound, &accountId);
		if (ret >= 0)
			ret = 0;
	}
	if (ret < 0)
		return ret;

	ret = m_indexFile.AddTitle(handle, ioRecord);
	if (ret < 0)
		return ret;

	ret = m_indexFile.CommitTransaction(handle, &now);
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyUserIndexStorage::FindOldestOrBrokenTitle(TrophyHandle *handle,
						    TrophyTitleRecord *outRecord)
{
	if (!m_indexFile.IsOpen()) {
		outRecord->Clear();
		return 0;
	}
	int ret = m_indexFile.FindOldestOrBrokenTitle(handle, outRecord);
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyUserIndexStorage::HasTitle(TrophyHandle *handle, const TrophyCommId *commId,
				     bool *outExists, TrophyTitleRecord *outRecord)
{
	if (!m_indexFile.IsOpen()) {
		outRecord->Clear();
		*outExists = false;
		return 0;
	}
	int ret = m_indexFile.GetTitle(handle, commId, outRecord);
	if (ret == NP_TROPHY_ERR_TITLE_NOT_FOUND) {
		outRecord->Clear();
		*outExists = false;
		return 0;
	}
	if (ret < 0)
		return ret;
	*outExists = true;
	return 0;
}

int TrophyUserIndexStorage::GetTitle(TrophyHandle *handle, const TrophyCommId *commId,
				     TrophyTitleRecord *outRecord)
{
	if (!m_indexFile.IsOpen())
		return NP_TROPHY_ERR_TITLE_NOT_FOUND;
	int ret = m_indexFile.GetTitle(handle, commId, outRecord);
	if (ret < 0)
		return ret;
	if (outRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;
	return 0;
}

int TrophyUserIndexStorage::UpdateTitle(TrophyHandle *handle, const TrophyTitleRecord *record,
					bool markNeedsRecovery)
{
	TrophyDualTick ticks;
	ticks.Clear();
	int ret = npTrophyGetDualTick(&ticks);
	if (ret >= 0) {
		ret = m_indexFile.BeginTransaction(handle, 8, 1024);
		if (ret >= 0) {
			bool bound = false;
			uint64_t accountId = 0;
			ret = m_indexFile.BindAccountIfUnbound(handle,
				reinterpret_cast<TrophyAccountCache *>(m_userId), &bound,
				&accountId);
			if (ret >= 0)
				ret = 0;
		}
		if (ret >= 0) {
			ret = m_indexFile.UpdateTitle(handle, record);
			if (ret >= 0) {
				if (markNeedsRecovery) {
					ret = m_indexFile.SetNeedsRecoveryFlag(handle);
					if (ret >= 0)
						ret = m_indexFile.SetNeedsRecoveryFlag(handle);
				}
				if (ret >= 0) {
					ret = m_indexFile.CommitTransaction(handle, &ticks);
					if (ret >= 0)
						return 0;
				}
			}
		}
	}
	m_indexFile.SetNeedsRecoveryFlag(handle);
	return ret;
}

int TrophyUserIndexStorage::GetNeedsRecovery(TrophyHandle *handle, bool *outNeedsRecovery)
{
	if (!m_indexFile.IsOpen()) {
		*outNeedsRecovery = false;
		return 0;
	}
	int ret = m_indexFile.GetNeedsRecoveryFlag(handle, outNeedsRecovery);
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyUserIndexStorage::CheckNeedsSync(TrophyHandle *handle, bool *outNeeded)
{
	TrophyUserIndexSummary summary;
	sceClibMemset(&summary, 0, sizeof(summary));
	if (!m_indexFile.IsOpen()) {
		*outNeeded = false;
		return 0;
	}
	int ret = m_indexFile.ReadSummary(handle, &summary);
	if (ret >= 0) {
		*outNeeded = (summary.pendingUploadTitles != 0);
		return 0;
	}
	return ret;
}

int TrophyUserIndexStorage::GetJournalStatus(TrophyHandle *handle, void *outStatus)
{
	(void)handle;
	struct TrophyFileJournalStatus {
		uint32_t isDirty;
		uint32_t reserved;
		uint64_t sequence;
	};
	TrophyFileJournalStatus *dst = static_cast<TrophyFileJournalStatus *>(outStatus);
	if (!m_indexFile.IsOpen()) {
		dst->isDirty = 0;
		dst->sequence = 0;
		return 0;
	}
	TrophyJournalState state;
	int ret = m_indexFile.GetJournalState(&state);
	if (ret < 0)
		return ret;
	dst->isDirty = (state.state != 0) ? 1u : 0u;
	dst->sequence = state.sequence;
	return 0;
}

int TrophyUserIndexStorage::EnumerateTitle(TrophyHandle *handle, uint32_t startIndex,
					   uint32_t *outFoundIndex, void *outTitleInfo,
					   void *outSyncInfo)
{
	TrophyTitleRecord record;
	if (!m_indexFile.IsOpen()) {
		*outFoundIndex = 0xFFFFFFFFu;
		return 0;
	}
	int ret = m_indexFile.FindNextTitle(handle, startIndex, outFoundIndex, &record);
	if (ret < 0)
		return ret;
	if (outTitleInfo != NULL)
		record.ExportTitleInfo(outTitleInfo);
	if (outSyncInfo != NULL)
		record.ExportSyncInfo(outSyncInfo);
	return 0;
}

int TrophyUserIndexStorage::ClearNeedsRecovery(TrophyHandle *handle)
{
	TrophyDualTick ticks;
	ticks.Clear();
	int ret = npTrophyGetDualTick(&ticks);
	if (ret < 0)
		return ret;

	ret = m_indexFile.BeginTransaction(handle, 10, 1024);
	if (ret >= 0) {
		bool bound = false;
		uint64_t accountId = 0;
		ret = m_indexFile.BindAccountIfUnbound(handle,
			reinterpret_cast<TrophyAccountCache *>(m_userId), &bound, &accountId);
		if (ret >= 0)
			ret = 0;
	}
	if (ret < 0)
		return ret;

	ret = m_indexFile.ClearNeedsRecoveryFlag(handle);
	if (ret < 0)
		return ret;

	ret = m_indexFile.CommitTransaction(handle, &ticks);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyUserIndexStorage::GetCounts(TrophyHandle *handle, void *outCounts)
{
	uint32_t *out = static_cast<uint32_t *>(outCounts);
	if (!m_indexFile.IsOpen()) {
		out[4] = 0;
		out[5] = 0;
		out[6] = 0;
		out[7] = 0;
		out[0] = 0;
		out[1] = 0;
		out[2] = 0;
		out[3] = 0;
		return 0;
	}

	TrophyUserIndexSummary summary;
	summary.lastSyncAttemptTick.Clear();
	summary.lastSyncSuccessTick.Clear();
	summary.totalTitles = 0;
	summary.installedTitles = 0;
	summary.pendingUploadTitles = 0;
	summary.deferredUploadTitles = 0;
	int ret = m_indexFile.ReadSummary(handle, &summary);
	if (ret < 0)
		return ret;

	*reinterpret_cast<uint64_t *>(&out[4]) = summary.lastSyncAttemptTick.secureTick.tick;
	*reinterpret_cast<uint64_t *>(&out[6]) = summary.lastSyncAttemptTick.localTick.tick;
	out[0] = summary.totalTitles;
	out[1] = summary.installedTitles;
	out[2] = summary.pendingUploadTitles;
	out[3] = summary.deferredUploadTitles;
	return 0;
}

int TrophyUserIndexStorage::GetSyncTicks(TrophyHandle *handle, void *outTicks)
{
	TrophyDualTick *dst = static_cast<TrophyDualTick *>(outTicks);
	if (!m_indexFile.IsOpen()) {
		dst[0].Clear();
		dst[1].Clear();
		return 0;
	}

	TrophyUserIndexSummary summary;
	summary.lastSyncAttemptTick.Clear();
	summary.lastSyncSuccessTick.Clear();
	summary.totalTitles = 0;
	summary.installedTitles = 0;
	summary.pendingUploadTitles = 0;
	summary.deferredUploadTitles = 0;
	int ret = m_indexFile.ReadSummary(handle, &summary);
	if (ret < 0)
		return ret;

	dst[0] = summary.lastSyncAttemptTick;
	dst[1] = summary.lastSyncSuccessTick;
	return 0;
}

int TrophyUserIndexStorage::RecordSyncAttempt(TrophyHandle *handle, const SceRtcTick *tick,
					      int syncResult)
{
	TrophyDualTick now;
	now.Clear();
	int ret = npTrophyGetDualTick(&now);
	if (ret < 0)
		return ret;

	ret = m_indexFile.BeginTransaction(handle, 9, 1024);
	if (ret >= 0) {
		bool bound = false;
		uint64_t accountId = 0;
		ret = m_indexFile.BindAccountIfUnbound(handle,
			reinterpret_cast<TrophyAccountCache *>(m_userId), &bound, &accountId);
		if (ret >= 0)
			ret = 0;
	}
	if (ret < 0)
		return ret;

	const SceRtcTick *successTick = (syncResult == 0 || syncResult == 0x200) ? tick : NULL;
	ret = m_indexFile.UpdateSyncAttemptTicks(handle, tick, successTick);
	if (ret < 0)
		return ret;

	ret = m_indexFile.CommitTransaction(handle, &now);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyUserIndexStorage::RecordSyncSuccess(TrophyHandle *handle, const SceRtcTick *tick,
					      int syncResult)
{
	TrophyDualTick now;
	now.Clear();
	int ret = npTrophyGetDualTick(&now);
	if (ret < 0)
		return ret;

	ret = m_indexFile.BeginTransaction(handle, 9, 1024);
	if (ret >= 0) {
		bool bound = false;
		uint64_t accountId = 0;
		ret = m_indexFile.BindAccountIfUnbound(handle,
			reinterpret_cast<TrophyAccountCache *>(m_userId), &bound, &accountId);
		if (ret >= 0)
			ret = 0;
	}
	if (ret < 0)
		return ret;

	const SceRtcTick *successTick = (syncResult == 0 || syncResult == 0x200) ? tick : NULL;
	ret = m_indexFile.UpdateSyncSuccessTicks(handle, tick, successTick);
	if (ret < 0)
		return ret;

	ret = m_indexFile.CommitTransaction(handle, &now);
	if (ret < 0)
		return ret;
	return 0;
}
