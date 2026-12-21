/*
 * nptrophy_recovery.cpp: TrophyUserSession::{OpenIndex,EnsureReady},
 * TrophyTitleStorage::{C1,D1,Uninstall}, and TrophyRecovery
 * (0x812CE3A4, 0x812CEA3C..0x812CEBE9, 0x812CFC94..0x812D00BF,
 *  0x812D0134..0x812D01AF, 0x812D063E..0x812D06ED).
 */
#include "nptrophy_core_mgr.h"
#include "nptrophy_storage.h"
#include "nptrophy_net.h"

int TrophyMountSlot::CheckOwner(TrophyHandle *handle) const
{
	return (ownerHandle == handle) ? 0 : NP_TROPHY_ERR_BUSY;
}

int TrophyUserSession::OpenIndex(TrophyHandle *handle)
{
	if (m_indexStorage->IsOpen())
		return 0;

	TrophyDualTick commitTicks;
	sceClibMemset(&commitTicks, 0, sizeof(commitTicks));
	int ret = npTrophyGetDualTick(&commitTicks);
	if (ret >= 0) {
		if (m_indexStorage->IsOpen()) {
			ret = m_indexStorage->Close();
			if (ret >= 0)
				ret = 0;
		} else {
			ret = 0;
		}
		if (ret >= 0) {
			int mode = ((m_flags & 0x30000u) == 0x30000u) ? 2 : 1;
			ret = m_indexStorage->Open(handle, mode, &commitTicks);
			if (ret >= 0)
				return 0;
		}
	}
	if (m_indexStorage->IsOpen())
		m_indexStorage->Close();
	return ret;
}

int TrophyUserSession::EnsureReady(TrophyHandle *handle, uint32_t flags)
{
	if (m_mountSlot == NULL)
		return -2141907300; /* 0x8055169C */

	int ret = m_mountSlot->CheckOwner(handle);
	if (ret < 0)
		return ret;

	if ((flags & 2u) == 0) {
		if ((flags & 1u) == 0 || !m_indexStorage->IsOpen())
			return 0;
		ret = m_indexStorage->IsOpen() ? m_indexStorage->Close() : 0;
		return (ret >= 0) ? 0 : ret;
	}

	ret = OpenIndex(handle);
	if (ret < 0)
		return ret;

	if ((flags & 0x10u) != 0) {
		if (m_mountSlot == NULL || (m_flags & 0x30000u) != 0x30000u)
			return NP_TROPHY_ERR_GENERIC;
		bool needsRecovery;
		ret = m_indexStorage->GetNeedsRecovery(handle, &needsRecovery);
		if (ret < 0)
			return ret;
		if (needsRecovery) {
			TrophyRecovery recovery(this);
			ret = recovery.PerformRecovery(handle);
			if (ret < 0)
				return ret;
		}
		return 0;
	}

	if ((flags & 0x20u) != 0) {
		bool needsRecovery;
		ret = m_indexStorage->GetNeedsRecovery(handle, &needsRecovery);
		if (ret < 0)
			return ret;
		if (needsRecovery)
			return -2141907246; /* 0x805516D2 */
	}
	return 0;
}

int TrophyUserSession::RemoveAllTitles(TrophyHandle *handle)
{
	int ret = EnsureReady(handle, 1u);
	if (ret < 0)
		return ret;
	ret = npTrophyRemoveUr0DataRoot(m_userId);
	if (ret < 0)
		return ret;
	ret = npTrophyRemoveUr0ConfRoot(m_userId);
	if (ret < 0)
		return ret;
	ret = npTrophyRemoveUx0ConfRoot(m_userId);
	return (ret >= 0) ? 0 : ret;
}

int TrophyUserSession::GetUserFileStatus(TrophyHandle *handle, void *outStatus)
{
	int ret = EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	ret = m_indexStorage->GetJournalStatus(handle, outStatus);
	return (ret >= 0) ? 0 : ret;
}

int TrophyUserSession::GetUserTitleInfo(TrophyHandle *handle, void *outInfo)
{
	int ret = EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	ret = m_indexStorage->GetCounts(handle, outInfo);
	return (ret >= 0) ? 0 : ret;
}

int TrophyUserSession::GetNextTitleEntry(TrophyHandle *handle, uint32_t startIndex,
					 uint32_t *outFoundIndex, void *outTitleInfo)
{
	int ret = EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	ret = m_indexStorage->EnumerateTitle(handle, startIndex, outFoundIndex, outTitleInfo,
					     NULL);
	return (ret >= 0) ? 0 : ret;
}

int TrophyStreamEntry::Close()
{
	if (m_stream != NULL) {
		/* vtable +0x08 is stream Close() */
		typedef int (*StreamCloseFn)(void *);
		void **vt = *reinterpret_cast<void ***>(m_stream);
		reinterpret_cast<StreamCloseFn>(vt[2])(m_stream);
		delete m_stream;
		m_stream = NULL;
	}
	if (m_owner != NULL) {
		/* vtable +0x0C is owner Release() */
		typedef void (*OwnerReleaseFn)(void *);
		void **vt = *reinterpret_cast<void ***>(m_owner);
		reinterpret_cast<OwnerReleaseFn>(vt[3])(m_owner);
		m_owner = NULL;
	}
	m_reader = NULL;
	return 0;
}

int TrophyClientSession::FindStream(int streamId, TrophyStreamPoolEntry **outEntry,
				    bool ignoreError)
{
	TrophyLwMutex *mtx = m_pool5.m_mutex;
	if (mtx == NULL)
		return NP_TROPHY_ERR_INVALID_STREAM;

	mtx->Lock();
	TrophyStreamPoolEntry *found = NULL;
	for (unsigned int i = 0; i < NP_TROPHY_POOL_CAP_SMALL; i++) {
		TrophyStreamPoolEntry *entry = m_pool5.m_slots[i];
		if (entry != NULL && entry->m_id == streamId && entry->m_active != 0) {
			found = entry;
			break;
		}
	}
	if (found == NULL) {
		mtx->Unlock();
		return NP_TROPHY_ERR_INVALID_STREAM;
	}

	bool idle = (found->m_inUse != 0);
	int err = NP_TROPHY_ERR_GENERIC;
	if (found->m_lastError < 0)
		err = found->m_lastError;

	if (*outEntry != NULL)
		(*outEntry)->Release();
	*outEntry = found;
	found->AddRef();
	mtx->Unlock();
	return (idle || ignoreError) ? 0 : err;
}

TrophyTitleStorage::TrophyTitleStorage(TrophyUserSession *session, const TrophyCommId *commId)
	: m_session(session),
	  m_titleRecord(NULL),
	  m_userStorage(NULL),
	  m_confStorage(NULL),
	  m_commId(*commId)
{
}

TrophyTitleStorage::~TrophyTitleStorage()
{
	if (m_confStorage != NULL) {
		delete m_confStorage;
		m_confStorage = NULL;
	}
	if (m_userStorage != NULL) {
		delete m_userStorage;
		m_userStorage = NULL;
	}
	if (m_titleRecord != NULL) {
		npTrophyHeapFree(m_titleRecord);
		m_titleRecord = NULL;
	}
}

int TrophyTitleStorage::Close()
{
	if (m_titleRecord == NULL)
		return -2141907300; /* 0x8055169C */

	int ret = m_userStorage->Close();
	if (ret < 0)
		return ret;
	ret = m_confStorage->Close();
	if (ret < 0)
		return ret;

	if (m_confStorage != NULL) {
		delete m_confStorage;
		m_confStorage = NULL;
	}
	if (m_userStorage != NULL) {
		delete m_userStorage;
		m_userStorage = NULL;
	}
	if (m_titleRecord != NULL) {
		npTrophyHeapFree(m_titleRecord);
		m_titleRecord = NULL;
	}
	m_commId.Clear();
	return 0;
}

int TrophyTitleSessionEntry::CloseTitleStorage()
{
	if (m_titleStorage == NULL || !m_titleStorage->IsOpen())
		return 0;
	int ret = m_titleStorage->Close();
	if (ret < 0)
		return ret;
	delete m_titleStorage;
	m_titleStorage = NULL;
	m_titleStorageFlags = 0;
	return 0;
}

void TrophyClientSession::CloseAllTitleStorages()
{
	TrophyLwMutex *mtx = m_pool3.m_mutex;
	mtx->Lock();
	for (unsigned int i = 0; i < NP_TROPHY_POOL_CAP_LARGE; i++) {
		TrophyTitleSessionEntry *entry =
			reinterpret_cast<TrophyTitleSessionEntry *>(m_pool3.m_slots[i]);
		if (entry != NULL)
			entry->CloseTitleStorage();
	}
	mtx->Unlock();
}

int TrophyClientSession::FindTitleSession(int titleSessionId, TrophyTitleSessionEntryBase **outEntry,
					  bool ignoreError)
{
	TrophyLwMutex *mtx = m_pool2.m_mutex;
	if (mtx == NULL)
		return -2141907301; /* 0x8055169B */

	mtx->Lock();
	TrophyTitleSessionEntryBase *found = NULL;
	for (unsigned int i = 0; i < NP_TROPHY_POOL_CAP_LARGE; i++) {
		TrophyTitleSessionEntryBase *entry = m_pool2.m_slots[i];
		if (entry != NULL && entry->m_id == titleSessionId && entry->m_active != 0) {
			found = entry;
			break;
		}
	}
	if (found == NULL) {
		mtx->Unlock();
		return -2141907301; /* 0x8055169B */
	}

	bool idle = (found->m_inUse != 0);
	int err = NP_TROPHY_ERR_GENERIC;
	if (found->m_lastError < 0)
		err = found->m_lastError;

	if (*outEntry != NULL)
		(*outEntry)->Release();
	*outEntry = found;
	found->AddRef();
	mtx->Unlock();
	return (idle || ignoreError) ? 0 : err;
}

int TrophyTitleStorage::Uninstall(TrophyHandle *handle)
{
	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;

	TrophyNoCancelGuard noCancel(handle);
	TrophyPowerLock powerLock;
	powerLock.Lock();

	ret = m_session->m_indexStorage->RemoveTitle(handle, &m_commId);
	if (ret >= 0) {
		ret = TrophyUserStorage::RemoveDirectory(m_session->m_userId, &m_commId);
		if (ret >= 0) {
			ret = TrophyConfStorage::RemoveDirectories(m_session->m_userId, &m_commId);
			if (ret >= 0) {
				powerLock.Unlock();
				ret = 0;
			}
		}
	}
	return ret;
}

TrophyRecovery::TrophyRecovery(TrophyUserSession *session)
	: m_session(session)
{
}

int TrophyRecovery::CheckRecoveryNeeded(TrophyHandle *handle, bool *outNeeded)
{
	int ret = m_session->EnsureReady(handle, 0u);
	if (ret < 0)
		return ret;

	if (m_session->OpenIndex(handle) < 0) {
		*outNeeded = true;
		return 0;
	}

	if (m_session->m_indexStorage->GetNeedsRecovery(handle, outNeeded) < 0) {
		*outNeeded = true;
	}
	return 0;
}

int TrophyRecovery::RebuildTitleRecord(TrophyHandle *handle, const TrophyCommId *commId,
				       TrophyTitleRecord *outRecord)
{
	TrophyUserStorage storage(m_session->m_mountSlot->arbiter, &m_session->m_openPsId,
				  m_session->m_userId, commId);
	int ret = storage.Open(handle, 3u, 1);
	if (ret >= 0) {
		ret = storage.ReadTitleRecord(handle, outRecord);
		if (ret >= 0)
			ret = 0;
	}
	if (storage.IsOpen())
		storage.Close();
	return ret;
}

int TrophyRecovery::VerifyConfStorage(TrophyHandle *handle)
{
	TrophyConfStorage confStorage(m_session->m_userId, &TrophyCommId());
	TrophyConfHandle *confHandle = NULL;
	int ret = confStorage.Open(handle);
	if (ret >= 0) {
		ret = confStorage.ReadConfHandle(handle, &confHandle);
		if (ret >= 0)
			ret = 0;
	}
	if (confHandle != NULL)
		delete confHandle;
	if (confStorage.IsOpen())
		confStorage.Close();
	return ret;
}

int TrophyRecovery::RecoverTitle(TrophyHandle *handle, const TrophyCommId *commId)
{
	TrophyTitleRecord record;
	bool recovered = false;
	if (VerifyConfStorage(handle) >= 0 &&
	    RebuildTitleRecord(handle, commId, &record) >= 0) {
		TrophyUserIndexSummary summary;
		if (m_session->m_indexStorage->GetCounts(handle, &summary) >= 0) {
			bool canAdd = true;
			if (summary.totalTitles >= 100u) {
				TrophyTitleRecord oldest;
				if (m_session->m_indexStorage->FindOldestOrBrokenTitle(
					    handle, &oldest) < 0 ||
				    !oldest.HasInstalledFlag()) {
					canAdd = false;
				} else {
					TrophyTitleStorage victim(m_session, &oldest.commId);
					if (victim.Uninstall(handle) < 0)
						canAdd = false;
				}
			}
			if (canAdd && m_session->m_indexStorage->AddTitle(handle, &record) >= 0)
				recovered = true;
		}
	}

	if (recovered)
		return 0;

	TrophyTitleRecord brokenRecord;
	brokenRecord.SetBrokenForCommId(commId);
	return m_session->m_indexStorage->AddTitle(handle, &brokenRecord);
}

int TrophyRecovery::PerformRecovery(TrophyHandle *handle)
{
	int ret = m_session->EnsureReady(handle, 1u);
	if (ret < 0)
		return ret;

	ret = npTrophyRemoveUr0SceTropDir(m_session->m_userId);
	if (ret < 0)
		return ret;

	ret = m_session->OpenIndex(handle);
	if (ret < 0)
		return ret;

	char userRoot[256];
	ret = npTrophyUr0DataRootPath(userRoot, m_session->m_userId);
	if (ret < 0)
		return ret;

	bool exists = false;
	ret = npTrophyPathExists(userRoot, &exists);
	if (ret < 0)
		return ret;

	if (!exists)
		return 0;

	TrophyDir dir;
	ret = dir.Open(userRoot, true);
	if (ret < 0)
		return ret;

	for (;;) {
		TrophyDirEntry entry;
		bool hasEntry = false;
		ret = dir.Read(&entry, &hasEntry);
		if (ret < 0) {
			dir.Close();
			return ret;
		}
		if (!hasEntry) {
			ret = dir.Close();
			if (ret < 0)
				return ret;
			ret = m_session->m_indexStorage->ClearNeedsRecovery(handle);
			return (ret >= 0) ? 0 : ret;
		}
		if (entry.kind == 0 &&
		    sceClibStrncmp(entry.name, ".", 2u) != 0 &&
		    sceClibStrncmp(entry.name, "..", 3u) != 0 &&
		    !npTrophyIsSceTropDirName(entry.name)) {
			TrophyCommId commId;
			if (npTrophyParseCommDirName(entry.name, &commId)) {
				ret = RecoverTitle(handle, &commId);
				if (ret < 0) {
					dir.Close();
					return ret;
				}
			}
		}
	}
}

int TrophyUserSession::GetAccessMode() const
{
	return ((m_flags & 0x30000u) == 0x30000u) ? 2 : 1;
}

bool TrophyUserSession::CanWrite() const
{
	return m_mountSlot != NULL && (m_flags & 0x30000u) == 0x30000u &&
	       (m_flags & 0x1000000u) != 0;
}

int TrophyTitleStorage::InitStorageObjects()
{
	if (m_titleRecord != NULL) {
		int ret = Close();
		if (ret < 0)
			return ret;
	}

	int ret = NP_TROPHY_ERR_NO_MEMORY;
	m_titleRecord = static_cast<TrophyTitleRecord *>(npTrophyHeapAlloc(sizeof(TrophyTitleRecord)));
	if (m_titleRecord != NULL) {
		m_titleRecord->Clear();
		m_userStorage = new TrophyUserStorage(m_session->m_mountSlot->arbiter,
						      &m_session->m_openPsId,
						      m_session->m_userId, &m_commId);
		if (m_userStorage != NULL) {
			m_confStorage = new TrophyConfStorage(m_session->m_userId, &m_commId);
			if (m_confStorage != NULL)
				return 0;
		}
	}

	if (m_confStorage != NULL) {
		delete m_confStorage;
		m_confStorage = NULL;
	}
	if (m_userStorage != NULL) {
		delete m_userStorage;
		m_userStorage = NULL;
	}
	if (m_titleRecord != NULL) {
		npTrophyHeapFree(m_titleRecord);
		m_titleRecord = NULL;
	}
	return ret;
}

static inline __attribute__((always_inline)) bool isConfOpenBrokenError(int err)
{
	return (((static_cast<uint32_t>(err) >> 16) & 0xFFFu) == 0x14u) ||
	       err == NP_TROPHY_ERR_USER_DAT_MISSING ||
	       err == NP_TROPHY_ERR_TITLE_DAT_MISSING ||
	       err == NP_TROPHY_ERR_TRANS_DAT_MISSING ||
	       err == NP_TROPHY_ERR_CONF_MARKED_BROKEN ||
	       err == NP_TROPHY_ERR_DATA_MARKED_BROKEN ||
	       err == NP_TROPHY_ERR_PARAM_INI_MISSING ||
	       err == NP_TROPHY_ERR_SFM_NOT_FOUND ||
	       err == NP_TROPHY_ERR_PARAM_INI_CORRUPT ||
	       err == NP_TROPHY_ERR_BROKEN_CONF;
}

static inline __attribute__((always_inline)) bool isUserOpenBrokenError(int err)
{
	return (((static_cast<uint32_t>(err) >> 16) & 0xFFFu) == 0x14u) ||
	       err == NP_TROPHY_ERR_USER_DAT_MISSING ||
	       err == NP_TROPHY_ERR_TITLE_DAT_MISSING ||
	       err == NP_TROPHY_ERR_TRANS_DAT_MISSING ||
	       err == NP_TROPHY_ERR_DATA_MARKED_BROKEN ||
	       err == NP_TROPHY_ERR_PARAM_INI_MISSING ||
	       err == NP_TROPHY_ERR_TITLE_DAT_MISSING ||
	       err == NP_TROPHY_ERR_TRANS_DAT_MISSING;
}

int TrophyTitleStorage::Open(TrophyHandle *handle, uint32_t openFlags)
{
	int ret = m_session->EnsureReady(handle, 2u);
	if (ret >= 0) {
		ret = InitStorageObjects();
		if (ret >= 0) {
			ret = m_session->m_indexStorage->GetTitle(handle, &m_commId, m_titleRecord);
			if (ret == static_cast<int>(0x80551693u))
				ret = static_cast<int>(0x805516C6u);
			if (ret >= 0) {
				if ((openFlags & 4u) != 0) {
					ret = m_confStorage->Open(handle);
					if (ret < 0) {
						if (isConfOpenBrokenError(ret)) {
							m_titleRecord->SetBrokenForCommId(NULL);
							if (m_session->CanWrite()) {
								m_session->m_indexStorage->UpdateTitle(
									handle, m_titleRecord, false);
							}
						}
						Close();
						return ret;
					}
				}
				uint32_t userFlags = 0;
				if ((openFlags & 1u) != 0)
					userFlags |= 1u;
				if ((openFlags & 2u) != 0)
					userFlags |= 2u;
				ret = m_userStorage->Open(handle, userFlags,
							  m_session->GetAccessMode());
				if (ret < 0) {
					if (isUserOpenBrokenError(ret)) {
						m_titleRecord->SetBrokenForCommId(NULL);
						if (m_session->CanWrite()) {
							m_session->m_indexStorage->UpdateTitle(
								handle, m_titleRecord, false);
						}
					}
				} else {
					ret = m_userStorage->VerifyTitleRecord(handle,
									       m_titleRecord);
					if (ret >= 0)
						return 0;
					if (ret == NP_TROPHY_ERR_JOURNAL_MISMATCH) {
						if (m_userStorage->ReadTitleRecord(
							    handle, m_titleRecord) >= 0) {
							m_session->m_indexStorage->UpdateTitle(
								handle, m_titleRecord, true);
						}
					}
				}
			}
		}
	}

	if (m_confStorage != NULL) {
		delete m_confStorage;
		m_confStorage = NULL;
	}
	if (m_userStorage != NULL) {
		delete m_userStorage;
		m_userStorage = NULL;
	}
	if (m_titleRecord != NULL) {
		npTrophyHeapFree(m_titleRecord);
		m_titleRecord = NULL;
	}
	return ret;
}

int TrophyTitleStorage::ReadConfHandle(TrophyHandle *handle, TrophyConfHandle **outHandle)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;
	int ret = (m_titleRecord != NULL) ? m_session->EnsureReady(handle, 2u)
					  : NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	if (ret < 0)
		return ret;
	ret = m_confStorage->ReadConfHandle(handle, outHandle);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTitleStorage::ExtractTitleText(TrophyHandle *handle, const TrophyConfHandle *confHandle,
					 void *outTitleDetails)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;
	int ret = (m_titleRecord != NULL) ? m_session->EnsureReady(handle, 2u)
					  : NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	if (ret < 0)
		return ret;
	ret = m_confStorage->ExtractTitleText(handle, confHandle, outTitleDetails);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTitleStorage::ExportTitleInfo(TrophyHandle *handle, void *outInfo)
{
	if (m_titleRecord == NULL)
		return NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	m_titleRecord->ExportTitleInfo(outInfo);
	return 0;
}

int TrophyTitleStorage::ExportSyncInfo(TrophyHandle *handle, void *outInfo)
{
	if (m_titleRecord == NULL)
		return NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	m_titleRecord->ExportSyncInfo(outInfo);
	return 0;
}

int TrophyTitleStorage::GetUnlockedAndAllMasks(TrophyHandle *handle,
					       NpTrophyFlagArray *outUnlocked,
					       NpTrophyFlagArray *outAll)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;
	int ret = (m_titleRecord != NULL) ? m_session->EnsureReady(handle, 2u)
					  : NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	if (ret < 0)
		return ret;
	ret = m_userStorage->GetUnlockedAndAllMasks(handle, outUnlocked, outAll);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyUserSession::GetTitleForRemoval(TrophyHandle *handle, void *outTitleInfo,
					  void *outSyncInfo, void *outGameDetails)
{
	TrophyConfHandle *confHandle = NULL;
	int ret = EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;

	TrophyTitleRecord record;
	record.Clear();
	ret = m_indexStorage->FindOldestOrBrokenTitle(handle, &record);
	if (ret < 0)
		return ret;
	if (!record.HasInstalledFlag())
		return -2141907269; /* 0x805516BB */

	TrophyTitleStorage *storage = NULL;
	if (!record.IsBroken()) {
		storage = new TrophyTitleStorage(this, &record.commId);
		if (storage == NULL) {
			ret = NP_TROPHY_ERR_NO_MEMORY;
		} else {
			if (storage->Open(handle, 7u) < 0 ||
			    storage->ReadConfHandle(handle, &confHandle) < 0 ||
			    storage->ExtractTitleText(handle, confHandle, outGameDetails) < 0) {
				record.SetBrokenForCommId(NULL);
				NpTrophyGameDetails *details =
					static_cast<NpTrophyGameDetails *>(outGameDetails);
				details->numGroups = 0;
				details->numTrophies = 0;
				details->numBronze = 0;
				details->numSilver = 0;
				details->numGold = 0;
				details->numPlatinum = 0;
				sceClibMemset(details->title, 0, sizeof(details->title));
				sceClibMemset(details->description, 0, sizeof(details->description));
			}
			record.ExportTitleInfo(outTitleInfo);
			record.ExportSyncInfo(outSyncInfo);
			ret = 0;
		}
	} else {
		record.ExportTitleInfo(outTitleInfo);
		record.ExportSyncInfo(outSyncInfo);
		ret = 0;
	}

	if (confHandle != NULL)
		delete confHandle;
	if (storage != NULL) {
		if (storage->IsOpen())
			storage->Close();
		delete storage;
	}
	return ret;
}

static int g_nextTrophyPoolId = 0x80000;

static int npTrophyNextPoolId()
{
	int id = 0x80000;
	if (g_nextTrophyPoolId != 0x9FFFF)
		id = g_nextTrophyPoolId + 1;
	g_nextTrophyPoolId = id;
	return id;
}

TrophyStoragePoolEntry::TrophyStoragePoolEntry()
	: m_titleStorage(NULL),
	  m_ownerSessionId(0)
{
}

TrophyStoragePoolEntry::~TrophyStoragePoolEntry()
{
	if (m_titleStorage != NULL) {
		if (m_titleStorage->IsOpen())
			m_titleStorage->Close();
		delete m_titleStorage;
		m_titleStorage = NULL;
	}
}

int TrophyStoragePoolEntry::Init(const TrophyCommId *commId)
{
	m_commId = *commId;
	return 0;
}

int TrophyStoragePoolEntry::CloseStorage()
{
	if (m_titleStorage == NULL)
		return NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	if (m_titleStorage->IsOpen()) {
		int ret = m_titleStorage->Close();
		if (ret < 0)
			return ret;
	}
	if (m_titleStorage != NULL) {
		delete m_titleStorage;
		m_titleStorage = NULL;
	}
	m_ownerSessionId = 0;
	return 0;
}

/* 0x812CA84C */
__attribute__((noinline)) bool TrophyStoragePoolEntry::IsStorageOpen() const
{
	return m_titleStorage != NULL && m_titleStorage->IsOpen();
}

/* 0x812CA862 */
bool TrophyStoragePoolEntry::Equals(const TrophyStoragePoolEntryBase *other) const
{
	return m_commId.Equals(static_cast<const TrophyStoragePoolEntry *>(other)->m_commId);
}

bool TrophyStoragePoolEntry::HasOpenStorageFor(int ownerSessionId) const
{
	if (m_ownerSessionId == ownerSessionId && m_titleStorage != NULL)
		return m_titleStorage->IsOpen();
	return false;
}

int TrophyStoragePoolEntry::EnsureStorageOpen(int ownerSessionId, TrophyHandle *handle,
					      TrophyUserSession *userSession)
{
	if (m_ownerSessionId == ownerSessionId && m_titleStorage != NULL &&
	    m_titleStorage->IsOpen()) {
		return 0;
	}
	if (m_titleStorage != NULL) {
		delete m_titleStorage;
		m_titleStorage = NULL;
	}

	m_titleStorage = new TrophyTitleStorage(userSession, &m_commId);
	if (m_titleStorage == NULL)
		return NP_TROPHY_ERR_NO_MEMORY;

	int ret = m_titleStorage->Open(handle, 7u);
	if (ret >= 0) {
		m_ownerSessionId = ownerSessionId;
		return 0;
	}
	if (m_titleStorage != NULL) {
		delete m_titleStorage;
		m_titleStorage = NULL;
	}
	return ret;
}

int TrophyStoragePoolEntry::UninstallTitle(TrophyHandle *handle, TrophyUserSession *userSession)
{
	if (m_titleStorage != NULL && m_titleStorage->IsOpen()) {
		int ret = CloseStorage();
		if (ret < 0) {
			if (m_titleStorage != NULL) {
				delete m_titleStorage;
				m_titleStorage = NULL;
			}
			return ret;
		}
	}

	m_titleStorage = new TrophyTitleStorage(userSession, &m_commId);
	if (m_titleStorage == NULL)
		return NP_TROPHY_ERR_NO_MEMORY;

	int ret = m_titleStorage->Uninstall(handle);
	if (ret >= 0)
		return 0;

	if (m_titleStorage != NULL) {
		delete m_titleStorage;
		m_titleStorage = NULL;
	}
	return ret;
}

static void closeAllPool3TitleStorages(
	TrophyObjectPool<TrophyStoragePoolEntryBase, NP_TROPHY_POOL_CAP_LARGE,
			 NP_TROPHY_ERR_INVALID_HANDLE> *pool)
{
	TrophyLwMutex *mtx = pool->m_mutex;
	mtx->Lock();
	for (unsigned int i = 0; i < NP_TROPHY_POOL_CAP_LARGE; i++) {
		TrophyStoragePoolEntryBase *entry = pool->m_slots[i];
		if (entry != NULL) {
			reinterpret_cast<TrophyTitleSessionEntry *>(entry)->CloseTitleStorage();
		}
	}
	mtx->Unlock();
}

int TrophyClientSession::CreateStorageSlot(const TrophyCommId *commId,
					   TrophyStoragePoolEntry **outSlot)
{
	TrophyStoragePoolEntry *slot = new TrophyStoragePoolEntry();
	int ret = NP_TROPHY_ERR_NO_MEMORY;
	if (slot != NULL) {
		ret = slot->Init(commId);
		if (ret >= 0) {
			TrophyLwMutex *mtx = m_pool3.m_mutex;
			if (mtx == NULL) {
				ret = -2141907450; /* 0x80551606 */
			} else {
				mtx->Lock();
				TrophyStoragePoolEntryBase **freeSlot = NULL;
				for (unsigned int i = 0; i < NP_TROPHY_POOL_CAP_LARGE; i++) {
					if (m_pool3.m_slots[i] == NULL) {
						freeSlot = &m_pool3.m_slots[i];
						break;
					}
				}
				if (freeSlot == NULL) {
					mtx->Unlock();
					ret = -2141907450; /* 0x80551606 */
				} else {
					int id;
					for (;;) {
						id = npTrophyNextPoolId();
						bool dup = false;
						for (unsigned int i = 0; i < NP_TROPHY_POOL_CAP_LARGE; i++) {
							TrophyStoragePoolEntryBase *e = m_pool3.m_slots[i];
							if (e != NULL && e->m_id == id && e->m_active != 0) {
								dup = true;
								break;
							}
						}
						if (!dup)
							break;
					}
					slot->m_id = id;
					*freeSlot = slot;
					slot->m_refCount = 0;
					slot->m_inUse = 1;
					slot->m_idleNotified = 0;
					slot->m_active = 1;
					slot->m_pool = &m_pool3;
					slot->m_slot = freeSlot;
					m_pool3.m_count++;
					slot->onInit();
					if (outSlot != NULL) {
						if (*outSlot != NULL)
							(*outSlot)->Release();
						*outSlot = slot;
						slot->AddRef();
					}
					mtx->Unlock();
					(*outSlot)->m_destroyed = 1;
					return 0;
				}
			}
		}
	}
	if (slot != NULL)
		delete slot;
	return ret;
}

int TrophyClientSession::AcquireStorageSlot(TrophyTitleSessionEntry **ioSession,
					    const TrophyCommId *commId)
{
	TrophyTitleSessionEntry *ts = *ioSession;
	if (ts->m_storageSlot != NULL &&
	    ts->m_storageSlot->HasOpenStorageFor(ts->m_id) &&
	    ts->m_storageSlot->m_commId.Equals(*commId)) {
		return 0;
	}

	if (ts->m_storageSlot != NULL) {
		if (ts->m_storageSlot->m_titleStorage != NULL &&
		    ts->m_storageSlot->m_titleStorage->IsOpen()) {
			int ret = ts->m_storageSlot->CloseStorage();
			if (ret < 0)
				return ret;
		}
		ts->m_storageSlot->Release();
		ts->m_storageSlot = NULL;
	}

	int ret = CreateStorageSlot(commId, &(*ioSession)->m_storageSlot);
	if (ret < 0)
		return ret;
	closeAllPool3TitleStorages(&m_pool3);
	return 0;
}

int TrophyStorageArbiter::UnregisterMountSlot(void *slot)
{
	m_mutex.Lock();
	void **slots = reinterpret_cast<void **>(m_state);
	int found = -1;
	for (unsigned int i = 0; i < 16u; i++) {
		if (slots[i] == slot) {
			found = static_cast<int>(i);
			break;
		}
	}
	if (found < 0) {
		m_mutex.Unlock();
		return -2141907291; /* 0x805516A5 */
	}
	for (int i = found; i < 15; i++) {
		slots[i] = slots[i + 1];
	}
	slots[15] = NULL;
	m_activeCount--;
	m_mutex.Unlock();
	return 0;
}

/* 0x8140BD3C (ICF) */
TrophyMountRef::TrophyMountRef() : ptr(NULL), refCount(0)
{
}

/* 0x814098DC (ICF) */
TrophyMountRef::~TrophyMountRef()
{
}

/* 0x812CDB8C */
__attribute__((noinline)) bool TrophyMountRef::IsHeld() const
{
	return ptr != NULL;
}

/* 0x812CE20E */
int TrophyMountSlot::Release()
{
	if (arbiter == NULL)
		return -2141907291; /* 0x805516A5 */

	if (userRoot.IsHeld())
		arbiter->ReleaseMount(this, &userRoot.ptr, true);
	if (titleData.IsHeld())
		arbiter->ReleaseMount(this, &titleData.ptr, true);
	if (titleBackup.IsHeld())
		arbiter->ReleaseMount(this, &titleBackup.ptr, true);

	int ret = arbiter->UnregisterMountSlot(this);
	if (ret < 0)
		return ret;

	ownerHandle->ReleaseRef();
	ownerHandle = NULL;
	arbiter = NULL;
	return 0;
}

int TrophyUserSession::Close()
{
	if (m_mountSlot == NULL)
		return NP_TROPHY_ERR_STORAGE_NOT_OPEN;

	if (m_sessionState != 0) {
		TrophyHeapObject *syncClient =
			reinterpret_cast<TrophyHeapObject *>(m_sessionState);
		delete syncClient;
		m_sessionState = 0;
	}
	if (m_indexStorage != NULL) {
		int ret = m_indexStorage->Close();
		if (ret < 0)
			return ret;
		delete m_indexStorage;
		m_indexStorage = NULL;
	}
	m_mountSlot->Release();
	delete m_mountSlot;
	m_userId = 0;
	m_mountSlot = NULL;
	return 0;
}

int TrophyTitleSessionEntry::Close()
{
	if (m_mountSlot != NULL) {
		if (m_mountSlot->IsOpen()) {
			int ret = m_mountSlot->Close();
			if (ret < 0)
				return ret;
		}
		if (m_mountSlot != NULL) {
			m_mountSlot->Release();
			m_mountSlot = NULL;
		}
	}

	if (m_storageSlot != NULL) {
		if (m_storageSlot->IsStorageOpen()) {
			int ret = m_storageSlot->CloseStorage();
			if (ret < 0)
				return ret;
		}
		if (m_storageSlot != NULL) {
			m_storageSlot->Release();
			m_storageSlot = NULL;
		}
	}

	if (m_userSession != NULL) {
		int ret = m_userSession->Close();
		if (ret < 0)
			return ret;
		delete m_userSession;
		m_userSession = NULL;
	}
	return 0;
}

/* 0x812CA356 */
void TrophyTitleSessionEntry::onIdle()
{
	if (m_mountSlot != NULL) {
		m_mountSlot->Close();
		if (m_mountSlot != NULL) {
			m_mountSlot->Release();
			m_mountSlot = NULL;
		}
	}

	if (m_storageSlot != NULL) {
		m_storageSlot->CloseStorage();
		if (m_storageSlot != NULL) {
			m_storageSlot->Release();
			m_storageSlot = NULL;
		}
	}

	if (m_userSession != NULL) {
		m_userSession->Close();
		delete m_userSession;
		m_userSession = NULL;
	}
}

int TrophyTitleStorage::GetTitleProgressView(TrophyHandle *handle,
					     void *outStaticInfo,
					     TrophyTitleProgressView *outProgress)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_userStorage->GetTitleProgressView(handle, outStaticInfo, outProgress);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTitleStorage::GetGroupProgressView(TrophyHandle *handle,
					     int groupId,
					     void *outStaticInfo,
					     TrophyGroupProgressView *outProgress)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_userStorage->GetGroupProgressView(handle, groupId, outStaticInfo, outProgress);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTitleStorage::GetTrophyStateView(TrophyHandle *handle,
					   int trophyId,
					   void *outStaticInfo,
					   TrophyEntryStateView *outState)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_userStorage->GetTrophyStateView(handle, trophyId, outStaticInfo, outState);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTitleStorage::GetGameProgressInfo(TrophyHandle *handle, void *outGameDetails)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_userStorage->GetGameProgressInfo(handle, outGameDetails);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTitleStorage::GetGroupProgressInfo(TrophyHandle *handle, int groupId,
					     void *outGroupDetails)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_userStorage->GetGroupProgressInfo(handle, groupId, outGroupDetails);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTitleStorage::GetTrophyUnlockInfo(TrophyHandle *handle, int trophyId,
					    bool *outVisible, void *outTrophyData)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_userStorage->GetTrophyUnlockInfo(handle, trophyId, outVisible, outTrophyData);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTitleStorage::ExtractTrophyText(TrophyHandle *handle, const TrophyConfHandle *confHandle,
					  int trophyId, bool revealDetails, void *outTrophyDetails)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_confStorage->ExtractTrophyText(handle, confHandle, trophyId,
					       revealDetails, outTrophyDetails);
	if (ret < 0)
		return ret;
	return 0;
}

/* =========================================================================
 * TrophyTrpFile, TrophyTrpEntryStream, TrophyTrpConfSource, TrophyTrpPoolEntry
 * ========================================================================= */
extern "C" {
extern int sceAppMgrTrophyMount(int id, int userId, char *mountPoint);
extern unsigned int sceNetNtohl(unsigned int net32);
extern uint64_t sceNetNtohll(uint64_t net64);
}

int TrophyMountPoint::Mount(int userId)
{
	int ret = sceAppMgrTrophyMount(300, userId, m_mountPoint);
	if (ret >= 0) {
		m_mounted = 1;
		return 0;
	}
	return ret;
}

int TrophyContext::SetTrpConfHandle(TrophyConfHandle **ioHandle)
{
	if (!m_commId.Equals((*ioHandle)->GetConfData()->GetCommId()))
		return NP_TROPHY_ERR_GENERIC;
	if (m_trpConfHandle != NULL)
		delete m_trpConfHandle;
	m_trpConfHandle = *ioHandle;
	*ioHandle = NULL;
	return 0;
}

int TrophyContext::SetConfHandle(TrophyConfHandle **ioHandle)
{
	if (!m_commId.Equals((*ioHandle)->GetConfData()->GetCommId()))
		return NP_TROPHY_ERR_GENERIC;
	if (m_confHandle != NULL)
		delete m_confHandle;
	m_confHandle = *ioHandle;
	*ioHandle = NULL;
	return 0;
}

__attribute__((noinline)) bool TrophyContextEntry::IsSystemContext() const
{
	return m_titleIdMode == 1;
}

bool TrophyContextEntry::IsGameContext() const
{
	if (m_titleIdMode != 1) {
		return m_contextObj->m_commSignature != NULL;
	}
	return false;
}

bool TrophyContextEntry::IsReady() const
{
	if (m_isRegistered != 0)
		return m_isInitialized != 0;
	return false;
}

int TrophyContextEntry::EnsureStorageConfHandle(TrophyHandle *handle,
						  TrophyTitleStorage *titleStorage)
{
	if (m_contextObj->GetConfHandle() != NULL)
		return 0;

	TrophyConfHandle *confHandle = NULL;
	int ret = titleStorage->ReadConfHandle(handle, &confHandle);
	if (ret >= 0) {
		m_contextObj->SetConfHandle(&confHandle);
		return 0;
	}
	if (confHandle != NULL)
		delete confHandle;
	return ret;
}

struct TrophyTrpHeaderDisk {
	uint32_t magic;				/* +0x00: 0xDCA24D00 */
	uint32_t version;			/* +0x04: 2 */
	uint64_t fileSize;			/* +0x08 */
	uint32_t entryCount;			/* +0x10 */
	uint32_t entrySize;			/* +0x14: 0x40 */
	uint32_t devFlag;			/* +0x18 */
	uint8_t sha1[20];			/* +0x1C */
	uint8_t padding[16];			/* +0x30 */
};

struct TrophyTrpHeader {
	uint64_t fileSize;			/* +0x00 */
	uint32_t entryCount;			/* +0x08 */
	uint32_t devFlag;			/* +0x0C */
	uint8_t sha1[20];			/* +0x10 */
	uint8_t pad[4];				/* +0x24 */
};

struct TrophyTrpEntryDisk {
	char name[32];				/* +0x00 */
	uint64_t offset;			/* +0x20 */
	uint64_t size;				/* +0x28 */
	uint32_t flag;				/* +0x30 */
	uint8_t reserved[12];			/* +0x34 */
};

struct TrophyTrpEntry {
	char name[32];				/* +0x00 */
	uint64_t offset;			/* +0x20 */
	uint64_t size;				/* +0x28 */
};

class TrophyTrpFile;
class TrophyTrpEntryStream : public TrophyFileBase {
public:
	TrophyTrpEntryStream();
	virtual ~TrophyTrpEntryStream();

	int OpenEntry(TrophyTrpFile *trpFile, uint32_t entryIndex);
	int OpenByName(TrophyHandle *handle, TrophyTrpFile *trpFile, const char *name);
	virtual int Close();
	virtual bool IsOpen() const;
	virtual int GetSize(SceOff *outSize)
	{
		if (m_trpFile == NULL)
			return NP_TROPHY_ERR_FILE_NOT_OPEN;
		*outSize = static_cast<SceOff>(m_size);
		return 0;
	}
	virtual int Seek(TrophyHandle *handle, SceOff offset, int whence, SceOff *outPos);
	virtual int Truncate(TrophyHandle *handle, SceOff length)
	{
		(void)handle; (void)length;
		return -2141907272;
	}
	virtual int Sync(TrophyHandle *handle) { (void)handle; return 0; }
	virtual int Read(TrophyHandle *handle, void *outBuf, SceSize size, SceSize *outRead);
	virtual int Write(TrophyHandle *handle, const void *srcBuf, SceSize size, SceSize *outWritten)
	{
		(void)handle; (void)srcBuf; (void)size; (void)outWritten;
		return -2141907272;
	}

private:
	TrophyTrpFile *m_trpFile;		/* +0x0C */
	uint64_t m_offset;			/* +0x10 */
	uint64_t m_size;			/* +0x18 */
	uint64_t m_pos;				/* +0x20 */
};

struct TrophyTrpDigestInfo {
	TrophyTrpDigestInfo() : devFlag(0), sha1() { sha1.Clear(); }
	virtual ~TrophyTrpDigestInfo();

	uint32_t devFlag;			/* +0x04 */
	TrophySha1Digest sha1;			/* +0x08 */
};

/* 0x812CCF9C / 0x812CCFAA */
TrophyTrpDigestInfo::~TrophyTrpDigestInfo()
{
}

class TrophyTrpConfSource;
static int readTrpConfData(TrophyTrpConfSource *trpSource, TrophyHandle *handle,
			   TrophyConfData **outConf);

class TrophyTrpFile {
public:
	TrophyTrpFile();
	~TrophyTrpFile();

	int Open(TrophyHandle *handle, const char *path, int flags, SceMode mode);
	bool IsOpen() const;
	int Close();
	int ResetEntries(TrophyHandle *handle);
	int LoadHeaderAndEntries(TrophyHandle *handle, TrophyHashSink *hashSink, uint64_t *outBytes);
	int IsEncrypted(TrophyHandle *handle, bool *outEncrypted);
	int VerifyAndReadMeta(TrophyHandle *handle, TrophyTrpConfSource *owner,
			      const TrophyCommId *commId, TrophyTrpDigestInfo *outDigest,
			      TrophyConfData **outConfData);
	int FindEntry(TrophyHandle *handle, const char *name, uint32_t *outIndex);
	int GetEntry(uint32_t index, TrophyTrpEntry **outEntry);
	int ReadHeader(TrophyHandle *handle, TrophyHashSink *hashSink = NULL, uint64_t *ioBytes = NULL);
	int ReadEntries(TrophyHandle *handle, TrophyHashSink *hashSink = NULL, uint64_t *ioBytes = NULL);
	int SeekRaw(TrophyHandle *handle, uint64_t offset)
	{
		SceOff outPos = 0;
		return m_file.Seek(handle, static_cast<SceOff>(offset), 0, &outPos);
	}
	int ReadRaw(TrophyHandle *handle, void *outBuf, SceSize size, SceSize *outRead)
	{
		return m_file.Read(handle, outBuf, size, outRead);
	}

	TrophyFile m_file;			/* +0x00 */
	int m_parsed;				/* +0x10 */
	TrophyTrpHeader *m_header;		/* +0x14 */
	TrophyTrpEntry *m_entries;		/* +0x18 */
	int m_openStreams;			/* +0x1C */
	int m_reserved;				/* +0x20 */
};

TrophyTrpEntryStream::TrophyTrpEntryStream()
	: m_trpFile(NULL), m_offset(0), m_size(0), m_pos(0)
{
}

TrophyTrpEntryStream::~TrophyTrpEntryStream()
{
	if (m_trpFile != NULL) {
		m_trpFile->m_openStreams--;
		m_trpFile = NULL;
	}
}

int TrophyTrpEntryStream::Close()
{
	if (m_trpFile == NULL)
		return NP_TROPHY_ERR_FILE_NOT_OPEN;
	m_trpFile->m_openStreams--;
	m_trpFile = NULL;
	m_offset = 0;
	m_size = 0;
	m_pos = 0;
	return 0;
}

bool TrophyTrpEntryStream::IsOpen() const
{
	return m_trpFile != NULL;
}

int TrophyTrpEntryStream::Seek(TrophyHandle *handle, SceOff offset, int whence, SceOff *outPos)
{
	(void)handle;
	if (m_trpFile == NULL)
		return NP_TROPHY_ERR_FILE_NOT_OPEN;
	int64_t next = static_cast<int64_t>(m_pos);
	if (whence == 0)
		next = offset;
	else if (whence == 1)
		next += offset;
	else if (whence == 2)
		next = static_cast<int64_t>(m_size) + offset;
	else
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	if (next < 0)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	m_pos = static_cast<uint64_t>(next);
	if (outPos != NULL)
		*outPos = static_cast<SceOff>(m_pos);
	return 0;
}

int TrophyTrpEntryStream::Read(TrophyHandle *handle, void *outBuf, SceSize size, SceSize *outRead)
{
	if (m_trpFile == NULL)
		return NP_TROPHY_ERR_FILE_NOT_OPEN;
	if (m_pos >= m_size) {
		if (outRead != NULL)
			*outRead = 0;
		return 0;
	}
	uint64_t avail = m_size - m_pos;
	SceSize toRead = (static_cast<uint64_t>(size) > avail) ? static_cast<SceSize>(avail) : size;
	int ret = m_trpFile->SeekRaw(handle, m_offset + m_pos);
	if (ret < 0)
		return ret;
	SceSize didRead = 0;
	ret = m_trpFile->ReadRaw(handle, outBuf, toRead, &didRead);
	if (ret < 0)
		return ret;
	m_pos += didRead;
	if (outRead != NULL)
		*outRead = didRead;
	return 0;
}

int TrophyTrpEntryStream::OpenEntry(TrophyTrpFile *trpFile, uint32_t entryIndex)
{
	if (m_trpFile != NULL)
		return NP_TROPHY_ERR_FILE_ALREADY_OPEN;
	if (trpFile->m_openStreams != 0)
		return -2141907303; /* 0x80551699 */

	TrophyTrpEntry *entry = NULL;
	int ret = trpFile->GetEntry(entryIndex, &entry);
	if (ret < 0)
		return ret;

	m_offset = entry->offset;
	m_size = entry->size;
	m_pos = 0;
	trpFile->m_openStreams++;
	m_trpFile = trpFile;

	ret = trpFile->SeekRaw(NULL, m_offset);
	if (ret < 0) {
		trpFile->m_openStreams--;
		m_trpFile = NULL;
		return ret;
	}
	return 0;
}

/* 0x812CD8DA */
int TrophyTrpEntryStream::OpenByName(TrophyHandle *handle, TrophyTrpFile *trpFile, const char *name)
{
	uint32_t idx = 0xFFFFFFFFu;
	int ret = trpFile->FindEntry(handle, name, &idx);
	if (ret < 0)
		return ret;
	if (idx == 0xFFFFFFFFu)
		return static_cast<int>(0x80551698u);
	ret = OpenEntry(trpFile, idx);
	if (ret < 0)
		return ret;
	return 0;
}

TrophyTrpFile::TrophyTrpFile()
	: m_file(), m_parsed(0), m_header(NULL), m_entries(NULL), m_openStreams(0), m_reserved(0)
{
}

TrophyTrpFile::~TrophyTrpFile()
{
	Close();
}

/* 0x812CC80E */
__attribute__((noinline)) bool TrophyTrpFile::IsOpen() const
{
	return m_file.IsOpen();
}

int TrophyTrpFile::Close()
{
	if (m_file.IsOpen())
		m_file.Close();
	if (m_entries != NULL) {
		npTrophyHeapFree(m_entries);
		m_entries = NULL;
	}
	if (m_header != NULL) {
		npTrophyHeapFree(m_header);
		m_header = NULL;
	}
	m_parsed = 0;
	return 0;
}

/* 0x812CCF18 */
__attribute__((noinline)) int TrophyTrpFile::ResetEntries(TrophyHandle *handle)
{
	if (m_parsed == 0)
		return 0;
	if (m_header != NULL) {
		npTrophyHeapFree(m_header);
		m_header = NULL;
	}
	if (m_entries != NULL) {
		npTrophyHeapFree(m_entries);
		m_entries = NULL;
	}
	SceOff outPos = 0;
	int ret = m_file.Seek(handle, 0, 0, &outPos);
	if (ret < 0)
		return ret;
	m_parsed = 0;
	return 0;
}

/* 0x812CCB42 */
__attribute__((noinline)) int TrophyTrpFile::LoadHeaderAndEntries(TrophyHandle *handle,
								  TrophyHashSink *hashSink,
								  uint64_t *outBytes)
{
	if (m_parsed == 1)
		return 0;
	uint64_t bytesRead = 0;
	int ret = ReadHeader(handle, hashSink, &bytesRead);
	if (ret < 0)
		return ret;
	ret = ReadEntries(handle, hashSink, &bytesRead);
	if (ret < 0)
		return ret;
	if (outBytes != NULL)
		*outBytes = bytesRead;
	m_parsed = 1;
	return 0;
}

/* 0x812CCBB6 */
__attribute__((noinline)) int TrophyTrpFile::IsEncrypted(TrophyHandle *handle, bool *outEncrypted)
{
	if (m_parsed != 1) {
		uint64_t bytesRead = 0;
		int ret = ReadHeader(handle, NULL, &bytesRead);
		if (ret < 0)
			return ret;
		ret = ReadEntries(handle, NULL, &bytesRead);
		if (ret < 0)
			return ret;
		m_parsed = 1;
	}
	*outEncrypted = ((m_header->devFlag & 1u) != 0);
	return 0;
}

int TrophyTrpFile::Open(TrophyHandle *handle, const char *path, int flags, SceMode mode)
{
	(void)handle;
	int ret = m_file.Open(path, flags, mode);
	if (ret < 0) {
		Close();
		if (ret == NP_TROPHY_ERR_FILE_NOT_FOUND)
			return -2141907431; /* 0x80551619 */
		return ret;
	}
	m_parsed = 0;
	m_reserved = 0;
	return 0;
}

int TrophyTrpFile::GetEntry(uint32_t index, TrophyTrpEntry **outEntry)
{
	if (index >= m_header->entryCount)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	*outEntry = &m_entries[index];
	return 0;
}

int TrophyTrpFile::ReadHeader(TrophyHandle *handle, TrophyHashSink *hashSink, uint64_t *ioBytes)
{
	TrophyTrpHeaderDisk disk;
	int ret = (hashSink != NULL)
			  ? npTrophyStreamReadExactHashed(&m_file, handle, hashSink, &disk,
							  sizeof(disk), NULL)
			  : npTrophyStreamReadExact(&m_file, handle, &disk, sizeof(disk), NULL);
	if (ret < 0)
		return ret;
	if (ioBytes != NULL)
		*ioBytes += sizeof(disk);

	uint32_t magic = sceNetNtohl(disk.magic);
	uint32_t version = sceNetNtohl(disk.version);
	uint64_t fileSize = sceNetNtohll(disk.fileSize);
	uint32_t entryCount = sceNetNtohl(disk.entryCount);
	uint32_t entrySize = sceNetNtohl(disk.entrySize);
	uint32_t devFlag = sceNetNtohl(disk.devFlag);

	if (magic != 0xDCA24D00u)
		return -2141907430; /* 0x8055161A */
	if (version != 2u)
		return -2141907429; /* 0x8055161B */

	SceOff realSize = 0;
	ret = m_file.GetSize(&realSize);
	if (ret < 0)
		return ret;
	if (fileSize != static_cast<uint64_t>(realSize))
		return -2141907430;
	if (entrySize != 64u)
		return -2141907430;
	if ((devFlag & ~1u) != 0)
		return -2141907430;

	m_header = static_cast<TrophyTrpHeader *>(npTrophyHeapAlloc(sizeof(TrophyTrpHeader)));
	if (m_header == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	m_header->fileSize = fileSize;
	m_header->entryCount = entryCount;
	m_header->devFlag = devFlag;
	sceClibMemcpy_safe(m_header->sha1, disk.sha1, 20u);
	return 0;
}

int TrophyTrpFile::ReadEntries(TrophyHandle *handle, TrophyHashSink *hashSink, uint64_t *ioBytes)
{
	m_entries = static_cast<TrophyTrpEntry *>(
		npTrophyHeapAlloc(sizeof(TrophyTrpEntry) * m_header->entryCount));
	if (m_entries == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	for (uint32_t i = 0; i < m_header->entryCount; i++) {
		TrophyTrpEntryDisk disk;
		int ret = (hashSink != NULL)
				  ? npTrophyStreamReadExactHashed(&m_file, handle, hashSink, &disk,
								  sizeof(disk), NULL)
				  : npTrophyStreamReadExact(&m_file, handle, &disk, sizeof(disk), NULL);
		if (ret < 0) {
			npTrophyHeapFree(m_entries);
			m_entries = NULL;
			return ret;
		}
		if (ioBytes != NULL)
			*ioBytes += sizeof(disk);
		uint64_t offset = sceNetNtohll(disk.offset);
		uint64_t size = sceNetNtohll(disk.size);
		if (offset > m_header->fileSize || offset + size > m_header->fileSize) {
			npTrophyHeapFree(m_entries);
			m_entries = NULL;
			return -2141907430;
		}
		sceClibMemcpy_safe(m_entries[i].name, disk.name, 32u);
		m_entries[i].name[31] = '\0';
		m_entries[i].offset = offset;
		m_entries[i].size = size;
	}
	return 0;
}

int TrophyTrpFile::FindEntry(TrophyHandle *handle, const char *name, uint32_t *outIndex)
{
	if (!m_file.IsOpen())
		return NP_TROPHY_ERR_FILE_NOT_OPEN;
	if (m_parsed != 1) {
		int ret = ReadHeader(handle);
		if (ret < 0)
			return ret;
		ret = ReadEntries(handle);
		if (ret < 0)
			return ret;
		m_parsed = 1;
	}
	for (uint32_t i = 0; i < m_header->entryCount; i++) {
		SceSize len = sceClibStrnlen(name, 0x7FFFFFFFu);
		if (sceClibStrncmp(m_entries[i].name, name, len + 1) == 0) {
			*outIndex = i;
			return 0;
		}
	}
	*outIndex = 0xFFFFFFFFu;
	return 0;
}

class TrophyTrpConfSource : public TrophyConfSourceBase {
public:
	TrophyTrpConfSource();
	virtual ~TrophyTrpConfSource();

	int Open(TrophyHandle *handle, TrophyMountPoint *mountPoint, const TrophyCommId *commId);
	virtual int IsOpen() const { return m_trpFile.IsOpen() ? 1 : 0; }
	virtual int Close() { return m_trpFile.Close(); }
	virtual int EstimateSpace(TrophyHandle *handle, const TrophyExtractOptions *options,
				  uint64_t *outUr0Bytes, uint64_t *outUx0Bytes);
	virtual int OpenAssetStream(TrophyHandle *handle, const char *assetName,
				    TrophyInputStream **outStream);
	virtual int ExtractAssets(TrophyHandle *handle, const TrophyExtractOptions *options,
				  TrophyConfMeta *outMeta, TrophyExtractedAssetReport *outReport,
				  TrophyConfData **outDefaultConf,
				  TrophyConfHandle **outLocalizedConf);

	int IsEncrypted(TrophyHandle *handle, bool *outEncrypted);
	int ReadConfMeta(TrophyHandle *handle, TrophyConfMeta *outMeta, TrophyConfData **outConfData);
	int ReadConfDataQuick(TrophyHandle *handle, TrophyConfData **outConfData);

	int OpenSfmStream(TrophyHandle *handle, int lang, bool fallbackDefault,
			  TrophyTrpEntryStream *outStream, int *outUsedLang);
	int OpenTitleIconStream(TrophyHandle *handle, int lang, bool fallbackDefault,
				TrophyInputStream **outStream);
	int OpenGroupIconStream(TrophyHandle *handle, int groupId, int lang, bool fallbackDefault,
				TrophyInputStream **outStream);
	int OpenTrophyIconStream(TrophyHandle *handle, int trophyId, TrophyInputStream **outStream);
	int ReadConfHandle(TrophyHandle *handle, int lang, uint64_t options,
			   TrophyConfHandle **outHandle);
	inline __attribute__((always_inline)) int ExtractTitleText(TrophyHandle *handle, const TrophyConfHandle *confHandle,
			     void *outTitleDetails);
	inline __attribute__((always_inline)) int ExtractGroupText(TrophyHandle *handle, const TrophyConfHandle *confHandle,
			     int groupId, void *outGroupDetails);
	inline __attribute__((always_inline)) int ExtractTrophyText(TrophyHandle *handle, const TrophyConfHandle *confHandle,
			      int trophyId, bool revealDetails, void *outTrophyDetails);

	TrophyTrpFile m_trpFile;		/* +0x14 */
};

int npTrophyStreamGetSize(void *streamObj, uint64_t *outSize);

/* Stream wrapper returned by TrophyTrpConfSource::OpenAssetStream (0x812CC122..0x812CC3E0) */
class TrophyTrpSourceAssetStream : public TrophyConfSourceStream {
public:
	int Open(TrophyHandle *handle, TrophyTrpFile *trpFile, const char *assetName)
	{
		return m_stream.OpenByName(handle, trpFile, assetName);
	}

	virtual int GetSize(uint64_t *outSize)
	{
		int ret = npTrophyStreamGetSize(&m_stream, outSize);
		return (ret >= 0) ? 0 : ret;
	}

	virtual int Read(TrophyHandle *handle, void *outBuf, SceSize size, SceSize *outRead)
	{
		int ret = handle->GetCancelToken()->GetCancelError();
		if (ret < 0)
			return ret;
		ret = m_stream.Read(handle, outBuf, size, outRead);
		return (ret >= 0) ? 0 : ret;
	}

	virtual int CloseAndRelease()
	{
		int ret = m_stream.Close();
		delete this;
		return ret;
	}

	TrophyTrpEntryStream m_stream;
};

/* 0x812CCFC0 / 0x812CCFE0 / 0x812CD11C / 0x812CD20A / 0x812CD2EA / 0x812CD394 / 0x812CD486 / 0x812CD778 / 0x812CD7A2 */
class TrophyTrpSpaceEstimator {
public:
	TrophyTrpSpaceEstimator() : m_defaultConf(NULL), m_localizedConf(NULL) {}
	~TrophyTrpSpaceEstimator();

	__attribute__((noinline)) int FilterEntry(TrophyHandle *handle, TrophyTrpFile *trpFile,
						  const TrophyExtractOptions *options,
						  uint32_t index, bool *outIncluded,
						  TrophyAssetDesc *outDesc)
	{
		const char *entryName = trpFile->m_entries[index].name;
		int ret = npTrophyParseAssetFilename(entryName, outDesc);
		if (ret < 0)
			return ret;

		bool include = false;
		if (outDesc->IsDefaultLang()) {
			TrophyAssetDesc locDesc;
			locDesc = *outDesc;
			locDesc.SetLang(options->lang);
			char locName[64];
			ret = npTrophyFormatAssetFilename(locName, &locDesc);
			if (ret < 0)
				return ret;
			uint32_t foundIdx = 0xFFFFFFFFu;
			ret = trpFile->FindEntry(handle, locName, &foundIdx);
			if (ret < 0)
				return ret;
			if (foundIdx == 0xFFFFFFFFu)
				include = true;
		} else if (outDesc->HasSpecificLang()) {
			if (outDesc->IsValidLang() && outDesc->GetLang() == options->lang)
				include = true;
		} else {
			include = true;
		}
		*outIncluded = include;
		return 0;
	}

	__attribute__((noinline)) int EstimateUr0(TrophyHandle *handle, TrophyTrpFile *trpFile,
						  const TrophyExtractOptions *options,
						  uint64_t *outBytes)
	{
		if (!trpFile->IsOpen())
			return NP_TROPHY_ERR_FILE_NOT_OPEN;
		int ret = trpFile->ReadEntries(handle);
		if (ret < 0)
			return ret;
		uint64_t total = 0;
		for (uint32_t i = 0; i < trpFile->m_header->entryCount; ++i) {
			TrophyAssetDesc desc;
			bool included = false;
			ret = FilterEntry(handle, trpFile, options, i, &included, &desc);
			if (ret < 0)
				return ret;
			if (included) {
				if (desc.kind != TROPHY_ASSET_TROPHY_ICON ||
				    (options->flags & 8u) != 0) {
					TrophyTrpEntry *entry = NULL;
					ret = trpFile->GetEntry(i, &entry);
					if (ret < 0)
						return ret;
					total += entry->size;
				}
			}
		}
		*outBytes = total;
		return 0;
	}

	__attribute__((noinline)) int EstimateUx0(TrophyHandle *handle, TrophyTrpFile *trpFile,
						  const TrophyExtractOptions *options,
						  uint64_t *outBytes)
	{
		if (!trpFile->IsOpen())
			return NP_TROPHY_ERR_FILE_NOT_OPEN;
		int ret = trpFile->ReadEntries(handle);
		if (ret < 0)
			return ret;
		uint64_t total = 0;
		for (uint32_t i = 0; i < trpFile->m_header->entryCount; ++i) {
			TrophyAssetDesc desc;
			bool included = false;
			ret = FilterEntry(handle, trpFile, options, i, &included, &desc);
			if (ret < 0)
				return ret;
			if (included && desc.kind == TROPHY_ASSET_TROPHY_ICON &&
			    (options->flags & 0x10u) != 0) {
				TrophyTrpEntry *entry = NULL;
				ret = trpFile->GetEntry(i, &entry);
				if (ret < 0)
					return ret;
				total += entry->size;
			}
		}
		*outBytes = total;
		return 0;
	}

	/* 0x812CD2EA */
	__attribute__((noinline)) int HashEntryOnly(TrophyHandle *handle, TrophyTrpFile *trpFile,
						    uint32_t index, TrophyHashSink *hashSink,
						    uint64_t *ioBytes)
	{
		TrophyTrpEntryStream entryStream;
		TrophyTeeStream teeStream;
		int ret = entryStream.OpenEntry(trpFile, index);
		if (ret >= 0) {
			teeStream.Init(&entryStream, NULL, hashSink);
			ret = teeStream.DrainAll(handle);
			if (ret >= 0) {
				*ioBytes += teeStream.GetTotalBytes();
				ret = 0;
			}
		}
		if (entryStream.IsOpen())
			entryStream.Close();
		return ret;
	}

	/* 0x812CD394 */
	__attribute__((noinline)) int ExtractSingleEntry(TrophyHandle *handle,
							 TrophyTrpFile *trpFile, uint32_t index,
							 const TrophyExtractOptions *options,
							 TrophyHashSink *hashSink,
							 uint64_t *ioBytes,
							 TrophyAssetDesc *outDesc,
							 TrophyConfHandle **outConfHandle)
	{
		TrophyTrpEntryStream entryStream;
		TrophyAssetExtractor extractor;
		int ret = entryStream.OpenEntry(trpFile, index);
		if (ret >= 0) {
			ret = extractor.Begin(trpFile->m_entries[index].name, &entryStream,
					      options, hashSink);
			if (ret >= 0) {
				ret = extractor.Process(handle, outDesc);
				if (ret >= 0) {
					*ioBytes += extractor.GetBytesProcessed();
					if (outConfHandle == NULL ||
					    (ret = extractor.TakeConfHandle(outConfHandle)) >= 0)
						ret = 0;
				}
			}
		}
		if (extractor.IsActive())
			extractor.End();
		if (entryStream.IsOpen())
			entryStream.Close();
		return ret;
	}

	/* 0x812CD486 */
	__attribute__((noinline)) int Extract(TrophyHandle *handle, TrophyTrpFile *trpFile,
					      const TrophyExtractOptions *options,
					      TrophyTrpDigestInfo *outDigest,
					      TrophyExtractedAssetReport *outReport)
	{
		TrophySha1Hasher hasher;
		if (!trpFile->IsOpen())
			return NP_TROPHY_ERR_FILE_NOT_OPEN;
		if (outReport != NULL)
			outReport->ResetWithCommId(options->commId, options->lang);
		int ret = 0;
		do {
			ret = trpFile->ResetEntries(handle);
			if (ret < 0)
				break;
			ret = hasher.Init();
			if (ret < 0)
				break;
			uint64_t bytesPos = 0;
			ret = trpFile->LoadHeaderAndEntries(handle, &hasher, &bytesPos);
			if (ret < 0)
				break;

			for (uint32_t i = 0; i < trpFile->m_header->entryCount; ++i) {
				int64_t gap = static_cast<int64_t>(trpFile->m_entries[i].offset - bytesPos);
				if (gap < 0) {
					ret = -2141907430; /* 0x8055161A */
					break;
				}
				ret = npTrophyStreamSkipHashed(&trpFile->m_file, handle, &hasher,
							       gap, NULL);
				if (ret < 0)
					break;
				bytesPos += static_cast<uint64_t>(gap);

				TrophyAssetDesc desc;
				bool included = false;
				ret = FilterEntry(handle, trpFile, options, i, &included, &desc);
				if (ret < 0)
					break;
				if (included) {
					TrophyAssetDesc extractedDesc;
					TrophyConfHandle **confSlot = NULL;
					if (desc.kind == TROPHY_ASSET_SFM) {
						if (desc.GetLang() == -2) {
							if (m_defaultConf != NULL) {
								delete m_defaultConf;
								m_defaultConf = NULL;
							}
							confSlot = &m_defaultConf;
						} else {
							if (m_localizedConf != NULL) {
								delete m_localizedConf;
								m_localizedConf = NULL;
							}
							confSlot = &m_localizedConf;
						}
					}
					ret = ExtractSingleEntry(handle, trpFile, i, options,
								 &hasher, &bytesPos,
								 &extractedDesc, confSlot);
					if (ret < 0)
						break;
					if (outReport != NULL)
						outReport->RecordAsset(&extractedDesc);
				} else if (desc.kind == TROPHY_ASSET_SFM && desc.GetLang() == -2) {
					TrophyAssetDesc parsedDesc;
					TrophyExtractOptions parseOnlyOpts = *options;
					parseOnlyOpts.flags |= 0x10000u;
					ret = ExtractSingleEntry(handle, trpFile, i, &parseOnlyOpts,
								 &hasher, &bytesPos,
								 &parsedDesc, &m_defaultConf);
					if (ret < 0)
						break;
				} else {
					ret = HashEntryOnly(handle, trpFile, i, &hasher, &bytesPos);
					if (ret < 0)
						break;
				}
			}
			if (ret < 0)
				break;

			int64_t tailGap = static_cast<int64_t>(trpFile->m_header->fileSize - bytesPos);
			if (tailGap > 0) {
				ret = npTrophyStreamSkipHashed(&trpFile->m_file, handle, &hasher,
							       tailGap, NULL);
				if (ret < 0)
					break;
				bytesPos += static_cast<uint64_t>(tailGap);
			}
			if (bytesPos != trpFile->m_header->fileSize) {
				ret = -2141907430; /* 0x8055161A */
				break;
			}
			outDigest->devFlag = trpFile->m_header->devFlag;
			ret = hasher.Final(&outDigest->sha1);
			if (ret >= 0)
				return 0;
		} while (0);
		if (ret == -2141907253) /* 0x805516CB */
			ret = -2141907433; /* 0x80551617 */
		trpFile->ResetEntries(handle);
		return ret;
	}

	/* 0x812CD778 */
	__attribute__((noinline)) int TakeDefaultConfData(TrophyConfData **outData)
	{
		if (m_defaultConf == NULL)
			return static_cast<int>(0x80551600u);
		*outData = m_defaultConf->DetachConfData();
		delete m_defaultConf;
		m_defaultConf = NULL;
		return 0;
	}

	/* 0x812CD7A2 */
	__attribute__((noinline)) int TakeLocalizedConfHandle(TrophyConfHandle **outHandle)
	{
		if (m_localizedConf == NULL)
			return static_cast<int>(0x80551600u);
		*outHandle = m_localizedConf;
		m_localizedConf = NULL;
		return 0;
	}

private:
	TrophyConfHandle *m_defaultConf;
	TrophyConfHandle *m_localizedConf;
};

/* 0x812CCFC0 */
TrophyTrpSpaceEstimator::~TrophyTrpSpaceEstimator()
{
	if (m_defaultConf != NULL)
		delete m_defaultConf;
	if (m_localizedConf != NULL)
		delete m_localizedConf;
}

static const uint8_t kZeroSha1[20] = { 0 };

/* 0x812CCD36 */
__attribute__((noinline)) int TrophyTrpFile::VerifyAndReadMeta(TrophyHandle *handle,
							       TrophyTrpConfSource *owner,
							       const TrophyCommId *commId,
							       TrophyTrpDigestInfo *outDigest,
							       TrophyConfData **outConfData)
{
	int ret = 0;
	if (m_parsed != 1) {
		uint64_t bytesRead = 0;
		ret = ReadHeader(handle, NULL, &bytesRead);
		if (ret >= 0) {
			ret = ReadEntries(handle, NULL, &bytesRead);
			if (ret >= 0) {
				m_parsed = 1;
				ret = 0;
			}
		}
	}
	if (ret < 0)
		return ret;
	if (sceClibMemcmp(kZeroSha1, m_header->sha1, 20u) == 0) {
		TrophyTrpSpaceEstimator extractor;
		TrophyExtractOptions opts;
		opts.userId = 0;
		opts.commId = commId;
		opts.parseOptions = 1;
		opts.lang = -2;
		opts.assetMask = 1;
		opts.flags = 0x10000u;
		ret = extractor.Extract(handle, this, &opts, outDigest, NULL);
		if (ret < 0)
			return ret;
		ret = extractor.TakeDefaultConfData(outConfData);
		return (ret < 0) ? ret : 0;
	}
	outDigest->devFlag = m_header->devFlag;
	sceClibMemcpy_safe(outDigest->sha1.bytes, m_header->sha1, 20u);
	ret = readTrpConfData(owner, handle, outConfData);
	return (ret >= 0) ? 0 : ret;
}

/* 0x812CB7B0 */
__attribute__((noinline)) int TrophyTrpConfSource::IsEncrypted(TrophyHandle *handle,
							       bool *outEncrypted)
{
	return m_trpFile.IsEncrypted(handle, outEncrypted);
}

/* 0x812CB7BA */
__attribute__((noinline)) int TrophyTrpConfSource::ReadConfMeta(TrophyHandle *handle,
								TrophyConfMeta *outMeta,
								TrophyConfData **outConfData)
{
	TrophyTrpDigestInfo digest;
	int ret = m_trpFile.VerifyAndReadMeta(handle, this, &GetCommId(), &digest, outConfData);
	if (ret < 0)
		return ret;
	outMeta->Clear();
	outMeta->sourceType = static_cast<uint32_t>(GetSourceKind());
	outMeta->confVersion = digest.devFlag;
	sceClibMemcpy_safe(outMeta->sha1.bytes, digest.sha1.bytes, 20u);
	return 0;
}

/* 0x812CB87E */
__attribute__((noinline)) int TrophyTrpConfSource::ReadConfDataQuick(TrophyHandle *handle,
								     TrophyConfData **outConfData)
{
	int ret = readTrpConfData(this, handle, outConfData);
	return (ret >= 0) ? 0 : ret;
}

/* 0x812CC1B6 */
int TrophyTrpConfSource::ExtractAssets(TrophyHandle *handle, const TrophyExtractOptions *options,
				       TrophyConfMeta *outMeta,
				       TrophyExtractedAssetReport *outReport,
				       TrophyConfData **outDefaultConf,
				       TrophyConfHandle **outLocalizedConf)
{
	TrophyTrpSpaceEstimator extractor;
	TrophyTrpDigestInfo digest;
	int ret = extractor.Extract(handle, &m_trpFile, options, &digest, outReport);
	if (ret < 0)
		return ret;
	if (outDefaultConf != NULL) {
		ret = extractor.TakeDefaultConfData(outDefaultConf);
		if (ret < 0)
			return ret;
	}
	if (outLocalizedConf != NULL) {
		ret = extractor.TakeLocalizedConfHandle(outLocalizedConf);
		if (ret < 0)
			return ret;
	}
	outMeta->Clear();
	outMeta->sourceType = static_cast<uint32_t>(GetSourceKind());
	outMeta->confVersion = digest.devFlag;
	sceClibMemcpy_safe(outMeta->sha1.bytes, digest.sha1.bytes, 20u);
	return 0;
}

/* 0x812CC096 */
int TrophyTrpConfSource::EstimateSpace(TrophyHandle *handle, const TrophyExtractOptions *options,
				       uint64_t *outUr0Bytes, uint64_t *outUx0Bytes)
{
	TrophyTrpSpaceEstimator estimator;
	int ret = estimator.EstimateUr0(handle, &m_trpFile, options, outUr0Bytes);
	if (ret < 0)
		return ret;
	ret = estimator.EstimateUx0(handle, &m_trpFile, options, outUx0Bytes);
	return (ret >= 0) ? 0 : ret;
}

/* 0x812CC122 */
int TrophyTrpConfSource::OpenAssetStream(TrophyHandle *handle, const char *assetName,
					 TrophyInputStream **outStream)
{
	TrophyTrpSourceAssetStream *stream = new TrophyTrpSourceAssetStream();
	if (stream == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = stream->Open(handle, &m_trpFile, assetName);
	if (ret >= 0) {
		*outStream = stream;
		return 0;
	}
	delete stream;
	*outStream = NULL;
	if (ret == static_cast<int>(0x80551698u))
		return NP_TROPHY_ERR_ASSET_NOT_FOUND;
	return ret;
}

TrophyTrpConfSource::TrophyTrpConfSource()
	: TrophyConfSourceBase(1), m_trpFile()
{
}

TrophyTrpConfSource::~TrophyTrpConfSource()
{
}

int TrophyTrpConfSource::Open(TrophyHandle *handle, TrophyMountPoint *mountPoint,
			      const TrophyCommId *commId)
{
	char dirName[32];
	int ret = npTrophyFormatCommDirNamePlain(dirName, commId);
	if (ret >= 0) {
		char path[256];
		ret = npTrophyPathInit(path, 4, mountPoint->GetPath(),
				       "sce_sys/trophy", dirName, "TROPHY.TRP");
		if (ret >= 0) {
			ret = m_trpFile.Open(handle, path, 0x10001, 0);
			if (ret >= 0) {
				SetCommId(commId);
				return 0;
			}
		}
	}
	if (m_trpFile.IsOpen())
		m_trpFile.Close();
	return ret;
}

int TrophyTrpConfSource::OpenSfmStream(TrophyHandle *handle, int lang, bool fallbackDefault,
				       TrophyTrpEntryStream *outStream, int *outUsedLang)
{
	char name[32];
	int ret = npTrophyFormatSfmFilename(name, lang);
	if (ret < 0)
		return ret;
	uint32_t entryIdx = 0xFFFFFFFFu;
	ret = m_trpFile.FindEntry(handle, name, &entryIdx);
	if (ret < 0)
		return ret;
	int usedLang = lang;
	if (entryIdx == 0xFFFFFFFFu && fallbackDefault) {
		ret = npTrophyFormatSfmFilename(name, -1);
		usedLang = -1;
		if (ret < 0)
			return ret;
		ret = m_trpFile.FindEntry(handle, name, &entryIdx);
		if (ret < 0)
			return ret;
	}
	if (entryIdx == 0xFFFFFFFFu)
		return NP_TROPHY_ERR_ASSET_NOT_FOUND;
	ret = outStream->OpenEntry(&m_trpFile, entryIdx);
	if (ret < 0)
		return ret;
	if (outUsedLang != NULL)
		*outUsedLang = usedLang;
	return 0;
}

int TrophyTrpConfSource::ReadConfHandle(TrophyHandle *handle, int lang, uint64_t options,
					TrophyConfHandle **outHandle)
{
	(void)options;
	TrophySignedSfmReader reader;
	int ret = reader.Init(232u);
	if (ret < 0)
		return ret;
	TrophyTrpEntryStream stream;
	int usedLang = -1;
	ret = OpenSfmStream(handle, lang, true, &stream, &usedLang);
	if (ret >= 0) {
		ret = reader.Parse(handle, &stream);
		if (ret >= 0) {
			ret = reader.TakeConfHandle(&GetCommId(), usedLang, outHandle);
			if (ret >= 0)
				ret = 0;
		}
	}
	if (stream.IsOpen())
		stream.Close();
	return ret;
}

int TrophyTrpConfSource::ExtractTitleText(TrophyHandle *handle, const TrophyConfHandle *confHandle,
					  void *outTitleDetails)
{
	TrophyTrpEntryStream stream;
	int ret = OpenSfmStream(handle, confHandle->GetLang(), false, &stream, NULL);
	if (ret >= 0) {
		ret = npTrophyExtractTitleTextInfo(handle, &stream, confHandle, outTitleDetails);
		if (ret >= 0)
			ret = 0;
	}
	if (stream.IsOpen())
		stream.Close();
	return ret;
}

int TrophyTrpConfSource::ExtractGroupText(TrophyHandle *handle, const TrophyConfHandle *confHandle,
					  int groupId, void *outGroupDetails)
{
	TrophyTrpEntryStream stream;
	int ret = OpenSfmStream(handle, confHandle->GetLang(), false, &stream, NULL);
	if (ret >= 0) {
		ret = npTrophyExtractGroupTextInfo(handle, &stream, confHandle,
						   groupId, outGroupDetails);
		if (ret >= 0)
			ret = 0;
	}
	if (stream.IsOpen())
		stream.Close();
	return ret;
}

int TrophyTrpConfSource::ExtractTrophyText(TrophyHandle *handle, const TrophyConfHandle *confHandle,
					   int trophyId, bool revealDetails, void *outTrophyDetails)
{
	TrophyTrpEntryStream stream;
	int ret = OpenSfmStream(handle, confHandle->GetLang(), false, &stream, NULL);
	if (ret >= 0) {
		ret = npTrophyExtractTrophyTextInfo(handle, &stream, confHandle, trophyId,
						    revealDetails, outTrophyDetails);
		if (ret >= 0)
			ret = 0;
	}
	if (stream.IsOpen())
		stream.Close();
	return ret;
}

int TrophyContextEntry::EnsureTrpConfHandle(TrophyHandle *handle, void *trpSourcePtr,
					    uint64_t options)
{
	if (m_contextObj->GetTrpConfHandle() != NULL)
		return 0;

	TrophyTrpConfSource *trpSource = static_cast<TrophyTrpConfSource *>(trpSourcePtr);
	TrophyConfHandle *confHandle = NULL;
	int ret = trpSource->ReadConfHandle(handle, m_contextObj->m_lang, options, &confHandle);
	if (ret >= 0) {
		m_contextObj->SetTrpConfHandle(&confHandle);
		return 0;
	}
	if (confHandle != NULL)
		delete confHandle;
	return ret;
}

TrophyTrpPoolEntry::TrophyTrpPoolEntry()
	: m_trpSource(NULL), m_commId()
{
}

TrophyTrpPoolEntry::~TrophyTrpPoolEntry()
{
	if (m_trpSource != NULL) {
		delete m_trpSource;
		m_trpSource = NULL;
	}
}

int TrophyTrpPoolEntry::Init(TrophyMountPoint *mountPoint, const TrophyCommId *commId)
{
	m_mountPoint = mountPoint;
	m_commId = *commId;
	return 0;
}

bool TrophyTrpPoolEntry::IsOpen() const
{
	return (m_trpSource != NULL && m_trpSource->IsOpen() != 0);
}

int TrophyTrpPoolEntry::EnsureOpen(TrophyHandle *handle)
{
	if (m_trpSource != NULL && m_trpSource->IsOpen() != 0)
		return 0;
	if (m_trpSource != NULL) {
		delete m_trpSource;
		m_trpSource = NULL;
	}
	TrophyTrpConfSource *src = new TrophyTrpConfSource();
	m_trpSource = src;
	if (src == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	int ret = src->Open(handle, m_mountPoint, &m_commId);
	if (ret >= 0)
		return 0;
	delete m_trpSource;
	m_trpSource = NULL;
	return ret;
}

int TrophyTrpPoolEntry::Close()
{
	if (m_trpSource == NULL)
		return -2141907289; /* 0x805516A7 */
	if (m_trpSource->IsOpen() != 0) {
		int ret = m_trpSource->Close();
		if (ret < 0)
			return ret;
	}
	delete m_trpSource;
	m_trpSource = NULL;
	return 0;
}

/* 0x812C8636 */
bool TrophyTrpPoolEntry::Equals(const TrophyTrpPoolEntryBase *other) const
{
	return m_commId.Equals(static_cast<const TrophyTrpPoolEntry *>(other)->m_commId);
}

/* 0x812C8668 */
__attribute__((noinline)) int TrophyTrpPoolEntry::CloseIfOpen()
{
	if (m_trpSource != NULL && m_trpSource->IsOpen() != 0) {
		if (m_trpSource != NULL) {
			if (m_trpSource->IsOpen() != 0) {
				int ret = m_trpSource->Close();
				if (ret < 0)
					return ret;
			}
			delete m_trpSource;
			m_trpSource = NULL;
		}
	}
	return 0;
}

static void closeAllPool4TrpSources(
	TrophyObjectPool<TrophyTrpPoolEntryBase, NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE> *pool)
{
	TrophyLwMutex *mtx = pool->m_mutex;
	mtx->Lock();
	for (unsigned int i = 0; i < NP_TROPHY_POOL_CAP_LARGE; i++) {
		TrophyTrpPoolEntry *entry = static_cast<TrophyTrpPoolEntry *>(pool->m_slots[i]);
		if (entry != NULL)
			entry->CloseIfOpen();
	}
	mtx->Unlock();
}

static int s_trpSlotIdCounter = 0xA0000;

static __attribute__((noinline)) int npTrophyNextPool4Id()
{
	int id = 0xA0000;
	if (s_trpSlotIdCounter != 0xBFFFF)
		id = s_trpSlotIdCounter + 1;
	s_trpSlotIdCounter = id;
	return id;
}

int TrophyClientSession::CreateTrpSlot(const TrophyCommId *commId, TrophyTrpPoolEntry **outSlot)
{
	TrophyTrpPoolEntry *entry = new TrophyTrpPoolEntry();
	if (entry == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	int ret = entry->Init(&m_mountPoint, commId);
	if (ret < 0) {
		delete entry;
		return ret;
	}
	TrophyTrpPoolEntryBase *baseOut = *outSlot;
	ret = m_pool4.RegisterEntry(entry, npTrophyNextPool4Id, &baseOut);
	if (ret < 0) {
		delete entry;
		return ret;
	}
	*outSlot = static_cast<TrophyTrpPoolEntry *>(baseOut);
	entry->m_destroyed = 1;
	return 0;
}

int TrophyClientSession::AcquireTrpSlot(TrophyTitleSessionEntry **ioSession,
					const TrophyCommId *commId)
{
	if (!m_mountPoint.IsMounted()) {
		int ret = m_mountPoint.Mount(m_processId);
		if (ret < 0)
			return ret;
	}
	TrophyTitleSessionEntry *ts = *ioSession;
	if (ts->m_mountSlot != NULL &&
	    ts->m_mountSlot->IsOpen() &&
	    ts->m_mountSlot->m_commId.Equals(*commId)) {
		return 0;
	}
	if (ts->m_mountSlot != NULL) {
		if (ts->m_mountSlot->IsOpen()) {
			int ret = ts->m_mountSlot->Close();
			if (ret < 0)
				return ret;
		}
		ts->m_mountSlot->Release();
		ts->m_mountSlot = NULL;
	}
	int ret = CreateTrpSlot(commId, &(*ioSession)->m_mountSlot);
	if (ret < 0)
		return ret;
	closeAllPool4TrpSources(&m_pool4);
	return 0;
}

int npTrophyTrpExtractTitleText(TrophyConfSourceBase *trpSource, TrophyHandle *handle,
				const TrophyConfHandle *confHandle, void *outTitleDetails)
{
	return static_cast<TrophyTrpConfSource *>(trpSource)->ExtractTitleText(
		handle, confHandle, outTitleDetails);
}

int npTrophyTrpExtractGroupText(TrophyConfSourceBase *trpSource, TrophyHandle *handle,
				const TrophyConfHandle *confHandle, int groupId,
				void *outGroupDetails)
{
	return static_cast<TrophyTrpConfSource *>(trpSource)->ExtractGroupText(
		handle, confHandle, groupId, outGroupDetails);
}

int npTrophyTrpExtractTrophyText(TrophyConfSourceBase *trpSource, TrophyHandle *handle,
				 const TrophyConfHandle *confHandle, int trophyId,
				 bool revealDetails, void *outTrophyDetails)
{
	return static_cast<TrophyTrpConfSource *>(trpSource)->ExtractTrophyText(
		handle, confHandle, trophyId, revealDetails, outTrophyDetails);
}

/* =========================================================================
 * Wave 7: TrophyTitleStorage / TrophyStreamEntry / TRP icon stream openers
 * ========================================================================= */

int TrophyTitleStorage::GetGroupMask(TrophyHandle *handle, uint32_t *outGroupMask)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_userStorage->GetGroupMask(handle, outGroupMask);
	return (ret >= 0) ? 0 : ret;
}

int TrophyTitleStorage::OpenSfmStream(TrophyHandle *handle, TrophyConfStream *stream)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_confStorage->OpenSfmStream(handle, stream);
	return (ret >= 0) ? 0 : ret;
}

int TrophyTitleStorage::OpenTitleIcon(TrophyHandle *handle, TrophyConfIconFile *iconFile)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_confStorage->OpenTitleIcon(handle, iconFile);
	return (ret >= 0) ? 0 : ret;
}

int TrophyTitleStorage::OpenGroupIcon(TrophyHandle *handle, int groupId,
				      TrophyConfIconFile *iconFile)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_confStorage->OpenGroupIcon(handle, groupId, iconFile);
	return (ret >= 0) ? 0 : ret;
}

int TrophyTitleStorage::OpenTrophyIcon(TrophyHandle *handle, int trophyId,
				       TrophyConfIconFile *iconFile)
{
	if (m_titleRecord->IsBroken())
		return NP_TROPHY_ERR_BROKEN_DATA;

	int ret;
	if (m_titleRecord != NULL) {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = 0;
	} else {
		ret = NP_TROPHY_ERR_STORAGE_NOT_OPEN;
	}
	if (ret < 0)
		return ret;

	ret = m_confStorage->OpenTrophyIcon(handle, trophyId, iconFile);
	return (ret >= 0) ? 0 : ret;
}

static int npTrophyStreamGetSize(void *owner, uint64_t *outSize)
{
	SceOff size = 0;
	typedef int (*GetSizeFn)(void *, SceOff *);
	void **vt = *reinterpret_cast<void ***>(owner);
	int ret = reinterpret_cast<GetSizeFn>(vt[2])(owner, &size);
	if (ret >= 0) {
		*outSize = static_cast<uint64_t>(size);
		return 0;
	}
	return ret;
}

static int openTrpTitleIconEntry(TrophyTrpFile *trpFile, TrophyHandle *handle, int lang,
				 bool fallbackDefault, TrophyTrpEntryStream *outStream,
				 int *outUsedLang)
{
	char name[32];
	int ret = npTrophyFormatTitleIconFilename(name, lang, 0);
	if (ret < 0)
		return ret;
	uint32_t entryIdx = 0xFFFFFFFFu;
	ret = trpFile->FindEntry(handle, name, &entryIdx);
	if (ret < 0)
		return ret;
	int usedLang = lang;
	if (entryIdx == 0xFFFFFFFFu && fallbackDefault) {
		ret = npTrophyFormatTitleIconFilename(name, -1, 0);
		usedLang = -1;
		if (ret < 0)
			return ret;
		ret = trpFile->FindEntry(handle, name, &entryIdx);
		if (ret < 0)
			return ret;
	}
	if (entryIdx == 0xFFFFFFFFu)
		return NP_TROPHY_ERR_ASSET_NOT_FOUND;
	ret = outStream->OpenEntry(trpFile, entryIdx);
	if (ret < 0)
		return ret;
	if (outUsedLang != NULL)
		*outUsedLang = usedLang;
	return 0;
}

static int openTrpGroupIconEntry(TrophyTrpFile *trpFile, TrophyHandle *handle, int groupId,
				 int lang, bool fallbackDefault, TrophyTrpEntryStream *outStream,
				 int *outUsedLang)
{
	char name[32];
	int ret = (groupId == -1) ? npTrophyFormatTitleIconFilename(name, lang, 0)
				  : npTrophyFormatGroupIconFilename(name, groupId, lang, 0);
	if (ret < 0)
		return ret;
	uint32_t entryIdx = 0xFFFFFFFFu;
	ret = trpFile->FindEntry(handle, name, &entryIdx);
	if (ret < 0)
		return ret;
	int usedLang = lang;
	if (entryIdx == 0xFFFFFFFFu && fallbackDefault) {
		ret = (groupId == -1) ? npTrophyFormatTitleIconFilename(name, -1, 0)
				      : npTrophyFormatGroupIconFilename(name, groupId, -1, 0);
		usedLang = -1;
		if (ret < 0)
			return ret;
		ret = trpFile->FindEntry(handle, name, &entryIdx);
		if (ret < 0)
			return ret;
	}
	if (entryIdx == 0xFFFFFFFFu)
		return NP_TROPHY_ERR_ASSET_NOT_FOUND;
	ret = outStream->OpenEntry(trpFile, entryIdx);
	if (ret < 0)
		return ret;
	if (outUsedLang != NULL)
		*outUsedLang = usedLang;
	return 0;
}

static inline __attribute__((always_inline)) int openTrpTrophyIconEntry(TrophyTrpFile *trpFile, TrophyHandle *handle, int trophyId,
				  TrophyTrpEntryStream *outStream)
{
	char name[32];
	int ret = npTrophyFormatTrophyIconFilename(name, trophyId, 0);
	if (ret < 0)
		return ret;
	uint32_t entryIdx = 0xFFFFFFFFu;
	ret = trpFile->FindEntry(handle, name, &entryIdx);
	if (ret < 0)
		return ret;
	if (entryIdx == 0xFFFFFFFFu)
		return NP_TROPHY_ERR_ASSET_NOT_FOUND;
	ret = outStream->OpenEntry(trpFile, entryIdx);
	return (ret >= 0) ? 0 : ret;
}

TrophyStreamEntry::TrophyStreamEntry()
	: m_reader(NULL), m_stream(NULL), m_owner(NULL)
{
}

int TrophyStreamEntry::OpenConfStream(TrophyHandle *handle, TrophyTitleStorage *titleStorage,
				      uint64_t *outSize)
{
	if (m_reader != NULL)
		return -2141907279; /* 0x805516B1 */

	TrophyConfStream *stream = new TrophyConfStream();
	if (stream == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = titleStorage->OpenSfmStream(handle, stream);
	TrophyInputStream *stripped = NULL;
	if (ret >= 0)
		ret = stream->GetStrippedStream(handle, &stripped);
	if (ret >= 0 && outSize != NULL)
		ret = npTrophyStreamGetSize(stream, outSize);
	if (ret < 0) {
		delete stream;
		return ret;
	}
	m_reader = stripped;
	m_stream = static_cast<TrophyInputStream *>(static_cast<void *>(stream));
	return 0;
}

/* Per-kind icon file streams (vtables 0x8153AB00 / 0x8153AB58 / 0x8153ABB0) */
class TrophyTitleIconFile : public TrophyConfIconFile {
public:
	TrophyTitleIconFile() {}
	virtual ~TrophyTitleIconFile() {}	/* 0x81432B00 */
};

class TrophyGroupIconFile : public TrophyConfIconFile {
public:
	TrophyGroupIconFile() {}
	virtual ~TrophyGroupIconFile() {}	/* 0x81432B28 */
};

class TrophyTrophyIconFile : public TrophyConfIconFile {
public:
	TrophyTrophyIconFile() {}
	virtual ~TrophyTrophyIconFile() {}	/* 0x81432B50 */
};

int TrophyStreamEntry::OpenTitleIconStream(TrophyHandle *handle, TrophyTitleStorage *titleStorage,
					   uint64_t *outSize)
{
	if (m_reader != NULL)
		return -2141907279; /* 0x805516B1 */

	TrophyConfIconFile *icon = new TrophyTitleIconFile();
	if (icon == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = titleStorage->OpenTitleIcon(handle, icon);
	if (ret >= 0 && outSize != NULL)
		ret = npTrophyStreamGetSize(icon, outSize);
	if (ret < 0) {
		delete icon;
		return ret;
	}
	m_stream = static_cast<TrophyInputStream *>(static_cast<void *>(icon));
	m_reader = static_cast<TrophyInputStream *>(icon);
	return 0;
}

int TrophyStreamEntry::OpenGroupIconStream(TrophyHandle *handle, TrophyTitleStorage *titleStorage,
					   int groupId, uint64_t *outSize)
{
	if (m_reader != NULL)
		return -2141907279; /* 0x805516B1 */

	TrophyConfIconFile *icon = new TrophyGroupIconFile();
	if (icon == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = titleStorage->OpenGroupIcon(handle, groupId, icon);
	if (ret >= 0 && outSize != NULL)
		ret = npTrophyStreamGetSize(icon, outSize);
	if (ret < 0) {
		delete icon;
		return ret;
	}
	m_stream = static_cast<TrophyInputStream *>(static_cast<void *>(icon));
	m_reader = static_cast<TrophyInputStream *>(icon);
	return 0;
}

int TrophyStreamEntry::OpenTrophyIconStream(TrophyHandle *handle, TrophyTitleStorage *titleStorage,
					    int trophyId, uint64_t *outSize)
{
	if (m_reader != NULL)
		return -2141907279; /* 0x805516B1 */

	TrophyConfIconFile *icon = new TrophyTrophyIconFile();
	if (icon == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = titleStorage->OpenTrophyIcon(handle, trophyId, icon);
	if (ret >= 0 && outSize != NULL)
		ret = npTrophyStreamGetSize(icon, outSize);
	if (ret < 0) {
		delete icon;
		return ret;
	}
	m_stream = static_cast<TrophyInputStream *>(static_cast<void *>(icon));
	m_reader = static_cast<TrophyInputStream *>(icon);
	return 0;
}

__attribute__((noinline)) int TrophyTrpConfSource::OpenTitleIconStream(
	TrophyHandle *handle, int lang, bool fallbackDefault, TrophyInputStream **outStream)
{
	TrophyTrpSourceAssetStream *holder = new TrophyTrpSourceAssetStream();
	if (holder == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	int ret = openTrpTitleIconEntry(&m_trpFile, handle, lang, fallbackDefault,
					&holder->m_stream, NULL);
	if (ret < 0) {
		delete holder;
		*outStream = NULL;
		if (ret == NP_TROPHY_ERR_ASSET_NOT_FOUND)
			return NP_TROPHY_ERR_ICON_NOT_FOUND;
		return ret;
	}
	*outStream = static_cast<TrophyInputStream *>(holder);
	return 0;
}

__attribute__((noinline)) int TrophyTrpConfSource::OpenGroupIconStream(
	TrophyHandle *handle, int groupId, int lang, bool fallbackDefault,
	TrophyInputStream **outStream)
{
	TrophyTrpSourceAssetStream *holder = new TrophyTrpSourceAssetStream();
	if (holder == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	int ret = openTrpGroupIconEntry(&m_trpFile, handle, groupId, lang, fallbackDefault,
					&holder->m_stream, NULL);
	if (ret < 0) {
		delete holder;
		*outStream = NULL;
		if (ret == NP_TROPHY_ERR_ASSET_NOT_FOUND)
			return NP_TROPHY_ERR_ICON_NOT_FOUND;
		return ret;
	}
	*outStream = static_cast<TrophyInputStream *>(holder);
	return 0;
}

__attribute__((noinline)) int TrophyTrpConfSource::OpenTrophyIconStream(
	TrophyHandle *handle, int trophyId, TrophyInputStream **outStream)
{
	TrophyTrpSourceAssetStream *holder = new TrophyTrpSourceAssetStream();
	if (holder == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	int ret = openTrpTrophyIconEntry(&m_trpFile, handle, trophyId, &holder->m_stream);
	if (ret < 0) {
		delete holder;
		*outStream = NULL;
		if (ret == NP_TROPHY_ERR_ASSET_NOT_FOUND)
			return NP_TROPHY_ERR_ICON_NOT_FOUND;
		return ret;
	}
	*outStream = static_cast<TrophyInputStream *>(holder);
	return 0;
}

int TrophyStreamEntry::OpenTrpTitleIconStream(TrophyHandle *handle, void *trpSourcePtr, int lang,
					      uint64_t *outSize)
{
	if (m_reader != NULL)
		return -2141907279; /* 0x805516B1 */

	TrophyTrpConfSource *trpSource = static_cast<TrophyTrpConfSource *>(trpSourcePtr);
	TrophyInputStream *stream = NULL;
	int ret = trpSource->OpenTitleIconStream(handle, lang, true, &stream);
	if (ret >= 0 && outSize != NULL)
		ret = static_cast<TrophyTrpSourceAssetStream *>(stream)->GetSize(outSize);
	if (ret < 0) {
		if (stream != NULL)
			delete static_cast<TrophyTrpSourceAssetStream *>(stream);
		return ret;
	}
	m_owner = stream;
	m_reader = stream;
	return 0;
}

int TrophyStreamEntry::OpenTrpGroupIconStream(TrophyHandle *handle, void *trpSourcePtr,
					      int groupId, int lang, uint64_t *outSize)
{
	if (m_reader != NULL)
		return -2141907279; /* 0x805516B1 */

	TrophyTrpConfSource *trpSource = static_cast<TrophyTrpConfSource *>(trpSourcePtr);
	TrophyInputStream *stream = NULL;
	int ret = trpSource->OpenGroupIconStream(handle, groupId, lang, true, &stream);
	if (ret >= 0 && outSize != NULL)
		ret = static_cast<TrophyTrpSourceAssetStream *>(stream)->GetSize(outSize);
	if (ret < 0) {
		if (stream != NULL)
			delete static_cast<TrophyTrpSourceAssetStream *>(stream);
		return ret;
	}
	m_owner = stream;
	m_reader = stream;
	return 0;
}

int TrophyStreamEntry::OpenTrpTrophyIconStream(TrophyHandle *handle, void *trpSourcePtr,
					       int trophyId, uint64_t *outSize)
{
	if (m_reader != NULL)
		return -2141907279; /* 0x805516B1 */

	TrophyTrpConfSource *trpSource = static_cast<TrophyTrpConfSource *>(trpSourcePtr);
	TrophyInputStream *stream = NULL;
	int ret = trpSource->OpenTrophyIconStream(handle, trophyId, &stream);
	if (ret >= 0 && outSize != NULL)
		ret = static_cast<TrophyTrpSourceAssetStream *>(stream)->GetSize(outSize);
	if (ret < 0) {
		if (stream != NULL)
			delete static_cast<TrophyTrpSourceAssetStream *>(stream);
		return ret;
	}
	m_owner = stream;
	m_reader = stream;
	return 0;
}

static int s_streamSlotIdCounter = 0xC0000;

static __attribute__((noinline)) int npTrophyNextPool5Id()
{
	int id = 0xC0000;
	if (s_streamSlotIdCounter != 0xDFFFF)
		id = s_streamSlotIdCounter + 1;
	s_streamSlotIdCounter = id;
	return id;
}

int TrophyClientSession::CreateStreamSlot(TrophyStreamPoolEntry **outSlot)
{
	TrophyStreamEntry *entry = new TrophyStreamEntry();
	if (entry == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = m_pool5.RegisterEntry(entry, npTrophyNextPool5Id, outSlot);
	if (ret < 0) {
		delete entry;
		return ret;
	}
	entry->m_destroyed = 1;
	return 0;
}

/* =========================================================================
 * Wave 8: TrophyContext, TrophyTitleSessionEntry, TrophyUserSession::Open,
 * and TrophyTitleStorage::GetTitleStatusForGame (0x812C82B6..0x812CEF1B)
 * ========================================================================= */

static const TrophySfmVerifyKeyEntry kCommSigKeyEntry = {
	0x00000100u,
	{
		0xe7, 0xf5, 0x9c, 0xf2, 0xac, 0x00, 0x1c, 0x3c,
		0x57, 0x17, 0x1c, 0x82, 0x4d, 0x80, 0x0b, 0x57,
		0x5c, 0xbf, 0x4f, 0x37, 0x6a, 0xa9, 0x00, 0x5e,
		0x7e, 0x15, 0x61, 0xbb, 0xea, 0xc3, 0x7e, 0x30,
		0x84, 0xd0, 0x86, 0xb6, 0x50, 0x0a, 0xb2, 0x53,
		0x5b, 0xba, 0xad, 0xef, 0x28, 0xe5, 0xc5, 0xd4,
		0xc4, 0xaa, 0x02, 0x97, 0xe9, 0x2c, 0x69, 0xde,
		0xa9, 0xa1, 0x94, 0x2d, 0xf4, 0x1e, 0xe5, 0x5f,
		0x34, 0xa1, 0xf4, 0x10, 0xdf, 0x8a, 0xee, 0xc8,
		0x46, 0x4c, 0x44, 0x4e, 0x01, 0x18, 0x0d, 0x66,
		0xf9, 0x72, 0x75, 0x4e, 0x58, 0xba, 0x7b, 0x34,
		0x5c, 0xa0, 0xed, 0x51, 0x04, 0x0e, 0xde, 0x7f,
		0xe8, 0xc3, 0xad, 0x04, 0x97, 0x31, 0x44, 0xd9,
		0x25, 0x1d, 0x2e, 0x94, 0x52, 0x4e, 0x57, 0x14,
		0xf9, 0x95, 0xea, 0xd5, 0x1c, 0x2c, 0xd1, 0xea,
		0x50, 0xec, 0x08, 0x1f, 0x56, 0x7f, 0x8a, 0xce
	},
	{
		0x01, 0x00, 0x01, 0x00
	},
	{
		0xa8, 0xab, 0xd9, 0xbc, 0x89, 0x46, 0x46, 0x2b,
		0xb9, 0xc8, 0x8d, 0x4c, 0x07, 0xed, 0x22, 0x8b,
		0x27, 0xa4, 0xe3, 0x67, 0x15, 0xb0, 0x42, 0x89,
		0x8f, 0xbc, 0xcd, 0xc4, 0x1a, 0x02, 0xe5, 0xb0,
		0xa5, 0xf5, 0xac, 0xf7, 0x99, 0x12, 0x45, 0x58,
		0x97, 0x19, 0x36, 0x00, 0xbc, 0x66, 0x5f, 0x95,
		0xa5, 0xaa, 0x47, 0x84, 0x94, 0x4c, 0x48, 0x6a,
		0xaa, 0x75, 0x7d, 0xd0, 0x73, 0x1d, 0x28, 0xd7
	}
};

static int verifyCommSignature(const TrophyCommId *commId, const void *commSig)
{
	TrophySfmSignature sig;
	sceClibMemcpy_safe(sig.bytes, commSig, 0xA0u);
	sig.length = 0xA0u;

	uint32_t magic = 0;
	uint32_t keyId = 0;
	int ret = TrophySignatureVerifierCore::ParseHeader(&sig, &magic, &keyId);
	if (ret >= 0 && magic != 0xB9DDE13Bu)
		ret = -2141907445; /* 0x8055160B */

	if (ret >= 0) {
		if (keyId == 0xBEEFu || keyId != kCommSigKeyEntry.keyId) {
			ret = -2141907444; /* 0x8055160C */
		} else {
			TrophySignatureVerifierCore core;
			char commStr[16];
			ret = core.Init(&kCommSigKeyEntry);
			if (ret >= 0)
				ret = npTrophyFormatCommId(commId, commStr, 13u);
			if (ret >= 0)
				ret = core.Update(commStr, 12u);
			if (ret >= 0)
				ret = core.Verify(&kCommSigKeyEntry, &sig);
			if (ret >= 0)
				return 0;
		}
	}
	if (ret == NP_TROPHY_ERR_SIG_VERIFIER_MISSING)
		return -2141907445; /* 0x8055160B */
	if (ret == NP_TROPHY_ERR_SIG_VERIFIER_FAILED)
		return -2141907444; /* 0x8055160C */
	return ret;
}

extern int npTrophyResolvePidTitleId(SceUID pid, char *outTitleId);

TrophyContext::TrophyContext()
	: m_titleIdMode(-1),
	  m_commId(),
	  m_commSignature(NULL),
	  m_titleId(NULL),
	  m_confHandle(NULL),
	  m_trpConfHandle(NULL),
	  m_lang(0),
	  m_systemLang(0),
	  m_options(0)
{
	sceClibMemset(m_gradeMasks, 0, sizeof(m_gradeMasks));
}

TrophyContext::~TrophyContext()
{
	if (m_commSignature != NULL)
		npTrophyHeapFree(m_commSignature);
	if (m_titleId != NULL)
		npTrophyHeapFree(m_titleId);
	if (m_trpConfHandle != NULL)
		delete m_trpConfHandle;
	if (m_confHandle != NULL)
		delete m_confHandle;
}

int TrophyContext::Init(int pid, const TrophyCommId *commId, const void *commSig,
			uint64_t options)
{
	char titleId[16];
	int ret = npTrophyResolvePidTitleId(pid, titleId);
	if (ret >= 0) {
		int sysLang = 0;
		ret = npTrophyGetSystemLanguage(&sysLang);
		if (ret >= 0) {
			m_lang = sysLang;
			m_systemLang = sysLang;
			m_commId = *commId;
			m_titleIdMode = pid;

			if (commSig != NULL) {
				ret = verifyCommSignature(commId, commSig);
				if (ret >= 0) {
					m_commSignature = npTrophyHeapAlloc(0xA0u);
					if (m_commSignature == NULL)
						ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
					else
						sceClibMemcpy_safe(m_commSignature, commSig, 0xA0u);
				}
			} else {
				m_commSignature = NULL;
			}

			if (ret >= 0) {
				m_titleId = npTrophyHeapAlloc(0x10u);
				if (m_titleId == NULL) {
					ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
				} else {
					sceClibMemcpy_safe(m_titleId, titleId, 0x10u);
					m_options = options;
					return 0;
				}
			}
		}
	}
	if (m_commSignature != NULL) {
		npTrophyHeapFree(m_commSignature);
		m_commSignature = NULL;
	}
	m_commId.Clear();
	return ret;
}

int TrophyContext::SetGradeMasks(const NpTrophyFlagArray *masks)
{
	sceClibMemcpy_safe(m_gradeMasks, masks, sizeof(m_gradeMasks));
	return 0;
}

int TrophyContextEntry::Init(int mode, int pid, const TrophyCommId *commId, const void *commSig,
			     uint64_t options)
{
	TrophyContext *ctx = new TrophyContext();
	m_contextObj = ctx;
	if (ctx == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = ctx->Init(pid, commId, commSig, options);
	if (ret >= 0) {
		m_titleIdMode = mode;
		return 0;
	}
	delete m_contextObj;
	m_contextObj = NULL;
	return ret;
}

int TrophyContextEntry::SetGradeMasks(const NpTrophyFlagArray *masks)
{
	int ret = m_contextObj->SetGradeMasks(masks);
	if (ret >= 0) {
		m_isInitialized = 1;
		return 0;
	}
	return ret;
}

int TrophyClientSession::CreateContextSlot(int mode, int pid, const TrophyCommId *commId,
					   const void *commSig, uint64_t options,
					   TrophySmallPoolEntry **outSlot)
{
	TrophyContextEntry *entry = new TrophyContextEntry();
	if (entry == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = entry->Init(mode, pid, commId, commSig, options);
	if (ret < 0) {
		delete entry;
		return ret;
	}
	ret = m_contextPool.RegisterEntry(entry, npTrophyNextContextId, outSlot);
	if (ret < 0) {
		delete entry;
		return ret;
	}
	entry->m_destroyed = 1;
	return 0;
}

TrophyTitleSessionEntry::TrophyTitleSessionEntry()
	: m_titleStorage(NULL),
	  m_titleStorageFlags(0),
	  m_cachedConf(NULL),
	  m_cachedFlags(0),
	  m_userSession(NULL),
	  m_storageSlot(NULL),
	  m_mountSlot(NULL)
{
}

TrophyTitleSessionEntry::~TrophyTitleSessionEntry()
{
	if (m_mountSlot != NULL) {
		m_mountSlot->Release();
		m_mountSlot = NULL;
	}
	if (m_storageSlot != NULL) {
		m_storageSlot->Release();
		m_storageSlot = NULL;
	}
	if (m_userSession != NULL) {
		delete m_userSession;
		m_userSession = NULL;
	}
}

int TrophyTitleSessionEntry::InitUserSession()
{
	m_userSession = new TrophyUserSession();
	return (m_userSession != NULL) ? 0 : NP_TROPHY_ERR_OUT_OF_MEMORY;
}

int TrophyTitleSessionEntry::Open(TrophyHandle *handle, int userId, uint32_t flags)
{
	int ret = m_userSession->Open(handle, &m_titleStorage, userId, flags);
	return (ret >= 0) ? 0 : ret;
}

int TrophyClientSession::CreateTitleSessionSlot(TrophyTitleSessionEntryBase **outSlot)
{
	TrophyTitleSessionEntry *entry = new TrophyTitleSessionEntry();
	if (entry == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = entry->InitUserSession();
	if (ret < 0) {
		delete entry;
		return ret;
	}
	ret = m_pool2.RegisterEntry(entry, npTrophyNextStreamId, outSlot);
	if (ret < 0) {
		delete entry;
		return ret;
	}
	entry->m_destroyed = 1;
	return 0;
}

TrophyUserSession::TrophyUserSession()
	: m_userId(0),
	  m_mountSlot(NULL),
	  m_indexStorage(NULL),
	  m_sessionState(0),
	  m_flags(0)
{
}

TrophyUserSession::~TrophyUserSession()
{
	if (m_sessionState != 0) {
		delete reinterpret_cast<TrophyNetClient *>(m_sessionState);
		m_sessionState = 0;
	}
	if (m_indexStorage != NULL) {
		delete m_indexStorage;
		m_indexStorage = NULL;
	}
	if (m_mountSlot != NULL) {
		delete m_mountSlot;
		m_mountSlot = NULL;
	}
}

/* 0x812CE1D8 */
__attribute__((noinline)) TrophyMountSlot::TrophyMountSlot()
	: arbiter(NULL), lockFlags(0), ownerHandle(NULL)
{
}

/* 0x812CE28E */
__attribute__((noinline)) TrophyMountSlot::~TrophyMountSlot()
{
	if (arbiter != NULL)
		Release();
}

/* 0x81135260 (ICF) */
__attribute__((noinline)) bool TrophyMountSlot::IsAcquired() const
{
	return arbiter != NULL;
}

__attribute__((noinline)) bool TrophyMountSlot::IsExclusive() const
{
	return (lockFlags & 0xF0000u) != 0x10000u;
}

__attribute__((noinline)) int TrophyMountSlot::Acquire(TrophyHandle *handle, uint32_t flags)
{
	if (lockFlags != 0)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	TrophyStorageArbiter *arb = NULL;
	int ret = TrophyStorageArbiter::GetInstance(&arb);
	if (ret < 0)
		return ret;
	ownerHandle = handle;
	handle->AddRef();
	lockFlags = flags;
	ret = arb->RegisterMountSlot(this);
	if (ret >= 0) {
		arbiter = arb;
		return 0;
	}
	if (ownerHandle != NULL) {
		ownerHandle->ReleaseRef();
		ownerHandle = NULL;
	}
	return ret;
}

int TrophyUserSession::Open(TrophyHandle *handle, void *owner, int userId, uint32_t flags)
{
	if (owner == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	if (m_mountSlot != NULL)
		return -2141907296; /* 0x805516A0 */

	int ret = npTrophyGetOpenPsId(&m_openPsId);
	if (ret >= 0) {
		TrophyMountSlot *slot = new TrophyMountSlot();
		m_mountSlot = slot;
		if (slot == NULL) {
			ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
		} else {
			ret = slot->Acquire(handle, flags);
			if (ret >= 0) {
				m_userId = userId;
				m_indexStorage = new TrophyUserIndexStorage(
					g_trophyStorageArbiter, &m_openPsId, userId);
				if (m_indexStorage == NULL) {
					ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
				} else {
					TrophyNetClient *netClient = new TrophyNetClient();
					m_sessionState = reinterpret_cast<uint32_t>(netClient);
					if (netClient == NULL) {
						ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
					} else {
						ret = netClient->Init();
						if (ret >= 0) {
							m_flags = flags;
							return 0;
						}
					}
				}
			}
		}
	}
	if (m_sessionState != 0) {
		delete reinterpret_cast<TrophyNetClient *>(m_sessionState);
		m_sessionState = 0;
	}
	if (m_indexStorage != NULL) {
		delete m_indexStorage;
		m_indexStorage = NULL;
	}
	if (m_mountSlot != NULL) {
		if (m_mountSlot->IsAcquired())
			m_mountSlot->Release();
		delete m_mountSlot;
		m_mountSlot = NULL;
	}
	m_userId = 0;
	return ret;
}

static int readTrpConfData(TrophyTrpConfSource *trpSource, TrophyHandle *handle,
			   TrophyConfData **outConf)
{
	TrophyTrpEntryStream stream;
	TrophySfmSignatureStripper stripper;
	TrophySignedSfmParser parser;
	char name[32];

	int ret = npTrophyFormatSfmFilename(name, -2);
	uint32_t entryIdx = 0xFFFFFFFFu;
	if (ret >= 0)
		ret = trpSource->m_trpFile.FindEntry(handle, name, &entryIdx);
	if (ret >= 0 && entryIdx == 0xFFFFFFFFu)
		ret = NP_TROPHY_ERR_ASSET_NOT_FOUND;
	if (ret >= 0)
		ret = stream.OpenEntry(&trpSource->m_trpFile, entryIdx);
	if (ret >= 0)
		ret = stripper.Init(&stream);
	if (ret >= 0)
		ret = parser.InitSigned(1u);
	if (ret >= 0)
		ret = parser.ParseSignedStream(handle, &stripper);
	if (ret >= 0)
		ret = parser.TakeSignedConfData(&trpSource->GetCommId(), outConf);
	if (stripper.IsOpen())
		stripper.Term();
	if (stream.IsOpen())
		stream.Close();
	if (ret == NP_TROPHY_ERR_SIG_VERIFY_FAILED)
		return -2141907433; /* 0x80551617 */
	return ret;
}

int TrophyTitleStorage::GetTitleStatusForGame(TrophyHandle *handle, const TrophyCommId *commId,
					      void *trpSourcePtr, int *outStatus,
					      NpTrophyFlagArray *outGradeMasks)
{
	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;

	TrophyTrpConfSource *trpSource = static_cast<TrophyTrpConfSource *>(trpSourcePtr);
	TrophyConfData *confData = NULL;
	sceClibMemset(outGradeMasks, 0, sizeof(NpTrophyFlagArray) * 4);

	bool isDev = false;
	TrophyConfMeta trpMeta;
	ret = trpSource->IsEncrypted(handle, &isDev);
	if (ret >= 0) {
		if (isDev)
			ret = trpSource->ReadConfMeta(handle, &trpMeta, &confData);
		else
			ret = trpSource->ReadConfDataQuick(handle, &confData);
	}
	if (ret >= 0) {
		if ((confData->GetPlatformMask() & 4u) == 0) {
			delete confData;
			return -2141907263; /* 0x805516C1 */
		}
		ret = confData->ExportGradeMasks(outGradeMasks);
		if (ret >= 0) {
			bool exists = false;
			TrophyTitleRecord rec;
			ret = m_session->m_indexStorage->HasTitle(handle, commId, &exists, &rec);
			if (ret >= 0 && !exists) {
				bool needsRecovery = false;
				ret = m_session->m_indexStorage->GetNeedsRecovery(
					handle, &needsRecovery);
				if (ret >= 0 && needsRecovery) {
					if ((m_session->m_flags & 0x30000u) == 0x30000u) {
						TrophyRecovery recovery(m_session);
						ret = recovery.PerformRecovery(handle);
						if (ret >= 0)
							ret = m_session->m_indexStorage->HasTitle(
								handle, commId, &exists, &rec);
					} else {
						ret = -2141907246; /* 0x805516D2 */
					}
				}
			}
			if (ret >= 0) {
				if (!exists) {
					*outStatus = 2;
				} else if (rec.IsBroken()) {
					*outStatus = 1;
				} else if (rec.titleSnapshot.journal.state != 1u) {
					*outStatus = 2;
				} else if (rec.titleSnapshot.confMeta.confVersion < confData->GetConfVersion()) {
					*outStatus = 4;
				} else {
					*outStatus = 3;
				}
				ret = 0;
			}
		}
	}
	if (confData != NULL)
		delete confData;
	return ret;
}

/* =========================================================================
 * Wave 10a: TrophyUserSession::CheckNetSync (0x812CF316)
 * ========================================================================= */
int npTrophyCheckNetSyncForSession(TrophyUserSession *session, TrophyHandle *handle,
				   bool *outNeeded)
{
	int ret = session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;

	char npEnv[16];
	ret = npTrophyGetNpEnvironment(npEnv);
	if (ret < 0)
		return ret;

	if (!npTrophyIsValidNpEnvironment(npEnv)) {
		*outNeeded = false;
		return 0;
	}

	ret = session->m_indexStorage->CheckNeedsSync(handle, outNeeded);
	return (ret >= 0) ? 0 : ret;
}

/* =========================================================================
 * Wave 9: InstallTitle / UpdateTitle / SetupTitle
 * ========================================================================= */

extern int gameIoGetDeviceSpace(const char *dev, uint64_t *outMax, uint64_t *outFree);
extern "C" int sceAppMgrAppParamGetInt(SceUID pid, int type, int *value);
extern "C" int sceAppMgrGetStatusById(SceUID pid, void *status);

struct TrophyAppMgrStatus {
	uint8_t header[0x0C];
	char titleId[0x10];
	uint8_t trailing[0x64];
};

static const char kTrialTitleWhitelist[3][16] = {
	"PCSF00043",
	"PCSB00060",
	"PCSE00027",
};

static __attribute__((noinline)) int npTrophyResolvePidTrialFlag(SceUID pid, bool *outIsTrial)
{
	if (npTrophyIsFakeTrialFlagEnabled() != 0) {
		*outIsTrial = true;
		return 0;
	}
	int appAttr = 0;
	int ret = sceAppMgrAppParamGetInt(pid, 1, &appAttr);
	if (ret < 0)
		return ret;
	if ((appAttr & 1) == 0) {
		*outIsTrial = false;
		return 0;
	}
	TrophyAppMgrStatus status;
	ret = sceAppMgrGetStatusById(pid, &status);
	if (ret < 0)
		return ret;
	char titleId[16];
	sceClibMemset(titleId, 0, sizeof(titleId));
	if (sceClibStrncmp(status.titleId, "main", 5) == 0)
		sceClibStrncpy(titleId, "NPXS10999", 15);
	else
		sceClibStrncpy(titleId, status.titleId, 15);
	for (int i = 0; i < 3; i++) {
		if (sceClibStrncmp(kTrialTitleWhitelist[i], titleId, sizeof(titleId)) == 0) {
			*outIsTrial = false;
			return 0;
		}
	}
	*outIsTrial = true;
	return 0;
}

int TrophyContext::GetCommSignature(const void **outSig) const
{
	if (m_commSignature == NULL)
		return -2141907447; /* 0x80551609 */
	*outSig = m_commSignature;
	return 0;
}

int TrophyContext::GetTrialFlag(bool *outIsTrial) const
{
	int ret = npTrophyResolvePidTrialFlag(m_titleIdMode, outIsTrial);
	return (ret >= 0) ? 0 : ret;
}

int TrophyContextEntry::MarkRegistered()
{
	m_isRegistered = 1;
	return 0;
}

inline __attribute__((always_inline)) int TrophyTitleStorage::CheckFreeSpace(uint64_t requiredUr0, uint64_t requiredUx0)
{
	uint64_t maxSize = 0;
	uint64_t freeSize = 0;
	int ret = gameIoGetDeviceSpace("ur0:", &maxSize, &freeSize);
	if (ret < 0)
		return ret;
	requiredUr0 += 4096u;
	if (requiredUr0 > freeSize)
		return -2141907435; /* 0x80551615 */
	if (requiredUx0 > 0) {
		ret = gameIoGetDeviceSpace("ux0:", &maxSize, &freeSize);
		if (ret < 0)
			return ret;
		if (freeSize < requiredUx0)
			return -2141907424; /* 0x80551620 */
	}
	return 0;
}

int TrophyTitleStorage::InstallFromContext(TrophyHandle *handle, TrophyContext *context,
					   TrophyConfSource *source, int lang, int *outPlatinumId)
{
	const void *serverTag = NULL;
	TrophyConfData *defaultConf = NULL;
	TrophyConfHandle *localizedConf = NULL;
	TrophyConfMeta confMeta;
	sceClibMemset(&confMeta, 0, sizeof(confMeta));

	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	ret = context->GetCommSignature(&serverTag);
	if (ret < 0)
		return ret;

	uint32_t assetMask = 0;
	ret = TrophyConfStorage::DetermineAssetMask(handle, m_session->m_userId, &assetMask);
	if (ret < 0)
		return ret;

	uint64_t reqUr0 = 0;
	uint64_t reqUx0 = 0;
	ret = TrophyConfStorage::EstimateInstallSpace(handle, source, m_session->m_userId,
						      &m_commId, lang, assetMask,
						      &reqUr0, &reqUx0);
	if (ret >= 0)
		ret = CheckFreeSpace(reqUr0, reqUx0);
	if (ret < 0)
		return ret;

	TrophyDualTick ticks;
	ticks.Clear();
	bool isTrial = false;
	ret = npTrophyGetDualTick(&ticks);
	if (ret >= 0)
		ret = context->GetTrialFlag(&isTrial);
	if (ret >= 0)
		ret = Uninstall(handle);
	if (ret >= 0)
		ret = InitStorageObjects();
	if (ret >= 0) {
		ret = m_confStorage->InstallFromSource(handle, source, lang, assetMask,
						       &confMeta, &defaultConf, NULL);
		if (ret >= 0) {
			TrophyUserStorageInstallArgs args;
			args.ticks = &ticks;
			args.confMeta = &confMeta;
			args.titleFlags = 0x211u;
			args.confData = defaultConf;
			args.serverTag = serverTag;
			args.deferredFlag = isTrial ? 1 : 0;
			ret = m_userStorage->Create(handle, &args, 3u);
			if (ret >= 0) {
				delete defaultConf;
				defaultConf = NULL;
				ret = m_userStorage->CommitTransactions(handle, &ticks,
									m_titleRecord);
				if (ret >= 0)
					ret = m_session->m_indexStorage->AddTitle(
						handle, m_titleRecord);
			}
		}
	}
	if (ret >= 0) {
		(void)outPlatinumId;
		return 0;
	}
	if (m_confStorage != NULL) {
		delete m_confStorage;
		m_confStorage = NULL;
	}
	if (m_userStorage != NULL) {
		delete m_userStorage;
		m_userStorage = NULL;
	}
	if (m_titleRecord != NULL) {
		npTrophyHeapFree(m_titleRecord);
		m_titleRecord = NULL;
	}
	Uninstall(handle);
	if (defaultConf != NULL)
		delete defaultConf;
	if (localizedConf != NULL)
		delete localizedConf;
	return ret;
}

__attribute__((noinline)) int TrophyRecovery::RecoverSingleTitleIfExists(
	TrophyHandle *handle, const TrophyCommId *commId)
{
	char path[256];
	bool exists = false;
	int ret = npTrophyUr0DataDirPath(path, m_session->m_userId, commId, "");
	if (ret >= 0) {
		int exRet = npTrophyPathExists(path, &exists);
		ret = (exRet < 0) ? exRet : 0;
	}
	if (ret < 0)
		return ret;
	if (!exists)
		return 0;
	ret = RecoverTitle(handle, commId);
	if (ret < 0)
		return ret;
	return 0;
}

__attribute__((noinline)) int TrophyUserSession::FindOrRecoverTitle(
	TrophyHandle *handle, const TrophyCommId *commId,
	bool *outExists, TrophyTitleRecord *outRecord)
{
	bool recovered = false;
	for (;;) {
		int ret = m_indexStorage->HasTitle(handle, commId, outExists, outRecord);
		if (ret < 0)
			return ret;
		if (*outExists)
			return 0;
		bool needsRec = false;
		ret = m_indexStorage->GetNeedsRecovery(handle, &needsRec);
		if (ret < 0)
			return ret;
		if (!needsRec || recovered) {
			*outExists = false;
			return 0;
		}
		if (m_mountSlot == NULL || (m_flags & 0x30000u) != 0x30000u)
			return -2141907246; /* 0x805516D2 */
		TrophyRecovery rec(this);
		ret = rec.RecoverSingleTitleIfExists(handle, commId);
		if (ret < 0)
			return ret;
		recovered = true;
	}
}

__attribute__((noinline)) int TrophyTitleStorage::BackupForUpgrade(
	TrophyHandle *handle, TrophyTitleBackupState *outBackup)
{
	TrophyNoCancelGuard noCancel(handle);
	TrophyPowerLock powerLock;
	powerLock.Lock();
	int ret = m_session->m_indexStorage->GetTitle(handle, &m_commId, &outBackup->savedRecord);
	if (ret >= 0) {
		outBackup->hasIndexRecord = 1;
		ret = TrophyUserStorage::BackupDirectory(m_session->m_userId, &m_commId,
							 &outBackup->dataBackedUp);
		if (ret >= 0) {
			ret = TrophyConfStorage::BackupDirectories(m_session->m_userId, &m_commId,
								   outBackup->confBackupFlags);
		}
	}
	if (ret < 0)
		return ret;
	powerLock.Unlock();
	return 0;
}

__attribute__((noinline)) int TrophyTitleStorage::RestoreFromBackup(
	TrophyHandle *handle, TrophyTitleBackupState *backup)
{
	TrophyNoCancelGuard noCancel(handle);
	int ret = TrophyConfStorage::RestoreDirectories(m_session->m_userId, &m_commId,
							backup->confBackupFlags);
	if (ret < 0)
		return ret;
	ret = TrophyUserStorage::RestoreDirectory(m_session->m_userId, &m_commId,
						  &backup->dataBackedUp);
	if (ret < 0)
		return ret;
	if (backup->hasIndexRecord != 0) {
		ret = m_session->m_indexStorage->UpdateTitle(handle, &backup->savedRecord, false);
		if (ret < 0)
			return ret;
		backup->hasIndexRecord = 0;
	}
	return 0;
}

__attribute__((noinline)) int TrophyTitleStorage::MarkBroken(TrophyHandle *handle, int brokenKind)
{
	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	TrophyNoCancelGuard noCancel(handle);
	TrophyPowerLock powerLock;
	powerLock.Lock();

	if (brokenKind == 0) {
		ret = Open(handle, 7u);
		if (ret >= 0) {
			m_titleRecord->SetBrokenForCommId(NULL);
			m_session->m_indexStorage->UpdateTitle(handle, m_titleRecord, false);
			ret = Close();
		}
	} else if (brokenKind == 1) {
		ret = Open(handle, 7u);
		if (ret >= 0) {
			TrophyBrokenMarker marker;
			marker.reason = 0;
			marker.errorCode = -2141907456; /* 0x80551600 */
			ret = m_userStorage->WriteBrokenMarker(handle, &marker);
			if (ret >= 0)
				ret = Close();
		}
	} else if (brokenKind == 2) {
		ret = Open(handle, 7u);
		if (ret >= 0) {
			TrophyBrokenMarker marker;
			marker.reason = 0;
			marker.errorCode = -2141907456; /* 0x80551600 */
			ret = m_confStorage->WriteBrokenMarker(handle, &marker);
			if (ret >= 0)
				ret = Close();
		}
	} else {
		ret = 0;
	}

	if (ret < 0 && m_titleRecord != NULL) {
		if (m_confStorage != NULL) {
			delete m_confStorage;
			m_confStorage = NULL;
		}
		if (m_userStorage != NULL) {
			delete m_userStorage;
			m_userStorage = NULL;
		}
		if (m_titleRecord != NULL) {
			npTrophyHeapFree(m_titleRecord);
			m_titleRecord = NULL;
		}
	}
	return ret;
}

__attribute__((noinline)) int npTrophyMarkTitleBroken(const void *reqBuf)
{
	const uint8_t *raw = static_cast<const uint8_t *>(reqBuf);
	TrophyCommId commId(*reinterpret_cast<const TrophyCommId *>(raw));
	int brokenKind = *reinterpret_cast<const int *>(raw + 12);

	int ret = 0;
	uint8_t ownerBuf[16];
	sceClibMemset(ownerBuf, 0, sizeof(ownerBuf));

	TrophyHandle *handle = new TrophyHandle();
	if (handle == NULL)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	ret = handle->Init();
	if (ret >= 0) {
		TrophyUserSession *session = new TrophyUserSession();
		if (session == NULL) {
			ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
		} else {
			ret = session->Open(handle, ownerBuf, 1, 0x00230002u);
			if (ret >= 0) {
				TrophyTitleStorage *ts = new TrophyTitleStorage(session, &commId);
				if (ts == NULL) {
					ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
				} else {
					ret = ts->MarkBroken(handle, brokenKind);
					if (ret >= 0)
						ret = session->Close();
					delete ts;
				}
			}
			delete session;
		}
	}
	delete handle;
	return ret;
}

int TrophyTitleStorage::UpgradeFromContext(TrophyHandle *handle, TrophyContext *context,
					   TrophyConfSource *source, int lang, int *outPlatinumId)
{
	TrophyUserStorage oldUser(reinterpret_cast<TrophyStorageArbiter *>(m_session->m_mountSlot),
				  &m_session->m_openPsId, m_session->m_userId, &m_commId);
	const void *serverTag = NULL;
	TrophyConfData *defaultConf = NULL;
	TrophyConfMeta confMeta;
	sceClibMemset(&confMeta, 0, sizeof(confMeta));

	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	ret = context->GetCommSignature(&serverTag);
	if (ret < 0)
		return ret;

	uint32_t assetMask = 0;
	ret = TrophyConfStorage::DetermineAssetMask(handle, m_session->m_userId, &assetMask);
	if (ret < 0)
		return ret;

	uint64_t reqUr0 = 0;
	uint64_t reqUx0 = 0;
	ret = TrophyConfStorage::EstimateInstallSpace(handle, source, m_session->m_userId,
						      &m_commId, lang, assetMask,
						      &reqUr0, &reqUx0);
	if (ret >= 0)
		ret = CheckFreeSpace(reqUr0, reqUx0);
	if (ret < 0)
		return ret;

	TrophyDualTick ticks;
	ticks.Clear();
	bool isTrial = false;
	ret = npTrophyGetDualTick(&ticks);
	if (ret >= 0)
		ret = context->GetTrialFlag(&isTrial);
	if (ret >= 0) {
		TrophyPowerLock powerLock;
		powerLock.Lock();
		ret = InitStorageObjects();
		TrophyTitleBackupState backup;
		sceClibMemset(&backup, 0, sizeof(backup));
		if (ret >= 0)
			ret = BackupForUpgrade(handle, &backup);
		if (ret >= 0)
			ret = oldUser.Open(handle, 0x10000003u, 1);
		if (ret < 0)
			RestoreFromBackup(handle, &backup);
		if (ret >= 0) {
			ret = m_confStorage->InstallFromSource(handle, source, lang, assetMask,
							       &confMeta, &defaultConf, NULL);
			if (ret >= 0) {
				TrophyUserStorageInstallArgs args;
				args.ticks = &ticks;
				args.confMeta = &confMeta;
				args.titleFlags = 0x211u;
				args.confData = defaultConf;
				args.serverTag = serverTag;
				args.deferredFlag = isTrial ? 1 : 0;
				ret = m_userStorage->CreateMigrated(handle, &args, 3u, &oldUser);
				if (ret >= 0) {
					delete defaultConf;
					defaultConf = NULL;
					ret = m_userStorage->CommitTransactions(
						handle, &ticks, m_titleRecord);
					if (ret >= 0)
						ret = m_session->m_indexStorage->UpdateTitle(
							handle, m_titleRecord, false);
				}
			}
		}
		if (ret >= 0)
			powerLock.Unlock();
	}
	if (ret >= 0) {
		(void)outPlatinumId;
		return 0;
	}
	if (m_confStorage != NULL) {
		delete m_confStorage;
		m_confStorage = NULL;
	}
	if (m_userStorage != NULL) {
		delete m_userStorage;
		m_userStorage = NULL;
	}
	if (m_titleRecord != NULL) {
		npTrophyHeapFree(m_titleRecord);
		m_titleRecord = NULL;
	}
	if (defaultConf != NULL)
		delete defaultConf;
	return ret;
}

int TrophyTitleStorage::RegisterExistingContext(TrophyHandle *handle, TrophyContext *context,
						  TrophyConfSource *source, int lang,
						  int *outPlatinumId)
{
	if (m_titleRecord != NULL && m_titleRecord->IsBroken())
		return -2141907436; /* 0x80551614 */
	if (m_titleRecord == NULL)
		return -2141907300; /* 0x8055169C */

	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;

	bool needsUx0 = false;
	ret = m_confStorage->NeedsUx0Refresh(handle, m_session->m_userId, &m_commId, &needsUx0);
	if (ret < 0)
		return ret;

	if (needsUx0) {
		uint64_t reqUr0 = 0;
		uint64_t reqUx0 = 0;
		ret = TrophyConfStorage::EstimateInstallSpace(handle, source, m_session->m_userId,
							      &m_commId, lang, 0x10u,
							      &reqUr0, &reqUx0);
		if (ret >= 0)
			ret = CheckFreeSpace(reqUr0, reqUx0);
		if (ret < 0)
			return ret;
	}

	TrophyDualTick ticks;
	ticks.Clear();
	bool isTrial = false;
	ret = npTrophyGetDualTick(&ticks);
	if (ret >= 0)
		ret = context->GetTrialFlag(&isTrial);
	if (ret < 0)
		return ret;

	TrophyPowerLock powerLock;
	powerLock.Lock();
	if (needsUx0) {
		ret = m_confStorage->FlushParams();
		if (ret >= 0) {
			TrophyConfMeta meta;
			ret = m_confStorage->InstallFromSource(handle, source, lang, 0x10u,
							       &meta, NULL, NULL);
		}
	}
	if (ret >= 0)
		ret = m_userStorage->BeginTransactions(handle, 3u, 3u);
	if (ret >= 0) {
		ret = m_userStorage->CommitTransactions(handle, &ticks, m_titleRecord);
		if (ret >= 0)
			ret = m_session->m_indexStorage->UpdateTitle(handle, m_titleRecord, false);
	}
	if (ret >= 0)
		powerLock.Unlock();
	(void)outPlatinumId;
	return ret;
}

int TrophyStoragePoolEntry::SetupTitle(int ownerSessionId, TrophyHandle *handle,
				       TrophyContext *context, TrophyUserSession *userSession)
{
	if (m_ownerSessionId == ownerSessionId && m_titleStorage != NULL &&
	    m_titleStorage->IsOpen())
		return 0;

	if (m_titleStorage != NULL) {
		delete m_titleStorage;
		m_titleStorage = NULL;
	}
	TrophyTitleStorage *ts = new TrophyTitleStorage(userSession, &m_commId);
	m_titleStorage = ts;
	if (ts == NULL)
		return -2141907453; /* 0x80551603 */

	int ret = ts->Open(handle, 7u);
	if (ret >= 0) {
		m_ownerSessionId = ownerSessionId;
		return 0;
	}
	delete m_titleStorage;
	m_titleStorage = NULL;
	return ret;
}

int TrophyStoragePoolEntry::InstallTitle(int ownerSessionId, TrophyHandle *handle,
					 TrophyContext *context, TrophyUserSession *userSession,
					 TrophyConfSource *source, int *outPlatinumId)
{
	if (m_titleStorage != NULL && m_titleStorage->IsOpen()) {
		int ret = CloseStorage();
		if (ret < 0) {
			delete m_titleStorage;
			m_titleStorage = NULL;
			return ret;
		}
	}
	TrophyTitleStorage *ts = new TrophyTitleStorage(userSession, &m_commId);
	m_titleStorage = ts;
	if (ts == NULL)
		return -2141907453; /* 0x80551603 */

	int ret = ts->InstallFromContext(handle, context, source, context->m_lang, outPlatinumId);
	if (ret >= 0) {
		m_ownerSessionId = ownerSessionId;
		return 0;
	}
	delete m_titleStorage;
	m_titleStorage = NULL;
	return ret;
}

int TrophyStoragePoolEntry::UpdateTitle(int ownerSessionId, TrophyHandle *handle,
					TrophyContext *context, TrophyUserSession *userSession,
					TrophyConfSource *source, int *outPlatinumId)
{
	if (m_titleStorage != NULL && m_titleStorage->IsOpen()) {
		int ret = CloseStorage();
		if (ret < 0) {
			delete m_titleStorage;
			m_titleStorage = NULL;
			return ret;
		}
	}
	TrophyTitleStorage *ts = new TrophyTitleStorage(userSession, &m_commId);
	m_titleStorage = ts;
	if (ts == NULL)
		return -2141907453; /* 0x80551603 */

	int ret = ts->UpgradeFromContext(handle, context, source, context->m_lang, outPlatinumId);
	if (ret >= 0) {
		m_ownerSessionId = ownerSessionId;
		return 0;
	}
	delete m_titleStorage;
	m_titleStorage = NULL;
	return ret;
}

/* =========================================================================
 * Wave 10b: UnlockTrophy, DebugUnlockTrophy, DebugLockTrophy
 * ========================================================================= */
static __attribute__((noinline)) int npTrophyResolvePidNetworkFlag(SceUID pid, bool *outHasNetwork)
{
	*outHasNetwork = false;
	int val = 0;
	int ret = sceAppMgrAppParamGetInt(pid, 5, &val);
	if (ret < 0)
		return ret;
	*outHasNetwork = ((val & 1) == 0);
	return 0;
}

static __attribute__((noinline)) int npTrophyResolvePidDebugFlag(SceUID pid, bool *outIsDebug)
{
	*outIsDebug = false;
	int val = 0;
	int ret = sceAppMgrAppParamGetInt(pid, 13, &val);
	if (ret < 0)
		return ret;
	*outIsDebug = ((val & 8) != 0);
	return 0;
}

int TrophyContext::GetNetworkFlag(bool *outHasNetwork) const
{
	int ret = npTrophyResolvePidNetworkFlag(m_titleIdMode, outHasNetwork);
	return (ret >= 0) ? 0 : ret;
}

int TrophyContext::GetDebugFlag(bool *outIsDebug) const
{
	int ret = npTrophyResolvePidDebugFlag(m_titleIdMode, outIsDebug);
	return (ret >= 0) ? 0 : ret;
}

static int buildUnlockActionParams(TrophyContext *context, bool isDebug,
				   TrophyUnlockActionParams *outParams,
				   bool *outOffline)
{
	TrophyDualTick ticks;
	ticks.Clear();
	int ret = npTrophyGetDualTick(&ticks);
	if (ret < 0)
		return ret;

	bool isTrial = false;
	bool hasNet = false;
	bool isDebugFlag = false;
	if (isDebug) {
		isTrial = false;
		hasNet = true;
		isDebugFlag = false;
	} else {
		ret = context->GetTrialFlag(&isTrial);
		if (ret < 0)
			return ret;
		ret = context->GetNetworkFlag(&hasNet);
		if (ret < 0)
			return ret;
		ret = context->GetDebugFlag(&isDebugFlag);
		if (ret < 0)
			return ret;
	}
	bool deferred = isDebug || isDebugFlag;
	outParams->ticks = ticks;
	outParams->offlineFlag = deferred ? 1 : 0;
	outParams->deferredFlag = isTrial ? 1 : 0;
	*outOffline = !(hasNet || deferred);
	return 0;
}

int TrophyTitleStorage::UnlockTrophyCore(TrophyHandle *handle, TrophyContext *context,
					 int trophyId, bool isDebug, int *outPlatinumId)
{
	if (m_titleRecord->IsBroken())
		return -2141907436; /* 0x80551614 */
	TrophyUnlockActionParams params;
	sceClibMemset(&params, 0, sizeof(params));
	bool offline = false;
	int ret = buildUnlockActionParams(context, isDebug, &params, &offline);
	if (ret < 0)
		return ret;

	TrophyPowerLock powerLock;
	ret = m_userStorage->UnlockTrophy(handle, trophyId, &params, 1u, outPlatinumId);
	if (ret < 0)
		return ret;
	if (offline)
		return -2141907425; /* 0x8055161F */

	powerLock.Lock();
	TrophySyncSessionBase *syncSession = NULL;
	if (!isDebug) {
		int syncRet = BuildPeriodicSyncSession(handle, &params.ticks, &syncSession);
		(void)syncRet;
	}
	ret = m_userStorage->BeginTransactions(handle, 4u, 3u);
	if (ret < 0) {
		if (syncSession != NULL)
			delete syncSession;
		return ret;
	}
	ret = m_userStorage->UnlockTrophy(handle, trophyId, &params, 0u, outPlatinumId);
	if (ret >= 0 && syncSession != NULL) {
		uint32_t syncFlags = 0;
		NpTrophyFlagArray syncedTrophies;
		sceClibMemset(&syncedTrophies, 0, sizeof(syncedTrophies));
		ret = m_userStorage->ApplySyncSession(handle, &params.ticks, syncSession,
						      &syncFlags, &syncedTrophies, outPlatinumId);
	}
	if (ret < 0) {
		if (syncSession != NULL)
			delete syncSession;
		return ret;
	}
	ret = m_userStorage->CommitTransactions(handle, &params.ticks, m_titleRecord);
	if (ret >= 0)
		ret = m_session->m_indexStorage->UpdateTitle(handle, m_titleRecord, false);
	if (syncSession != NULL)
		delete syncSession;
	if (ret < 0)
		return ret;
	powerLock.Unlock();
	return 0;
}

int TrophyTitleStorage::UnlockGroupTrophiesCore(TrophyHandle *handle, TrophyContext *context,
						int groupId, bool isDebug, int *outPlatinumId)
{
	if (m_titleRecord->IsBroken())
		return -2141907436; /* 0x80551614 */
	TrophyUnlockActionParams params;
	sceClibMemset(&params, 0, sizeof(params));
	bool offline = false;
	int ret = buildUnlockActionParams(context, isDebug, &params, &offline);
	if (ret < 0)
		return ret;

	TrophyPowerLock powerLock;
	ret = m_userStorage->UnlockGroupTrophies(handle, groupId, &params, 1u, outPlatinumId);
	if (ret < 0)
		return ret;
	if (offline)
		return -2141907425; /* 0x8055161F */

	powerLock.Lock();
	ret = m_userStorage->BeginTransactions(handle, 4u, 3u);
	if (ret < 0)
		return ret;
	ret = m_userStorage->UnlockGroupTrophies(handle, groupId, &params, 0u, outPlatinumId);
	if (ret < 0)
		return ret;
	ret = m_userStorage->CommitTransactions(handle, &params.ticks, m_titleRecord);
	if (ret >= 0)
		ret = m_session->m_indexStorage->UpdateTitle(handle, m_titleRecord, false);
	if (ret < 0)
		return ret;
	powerLock.Unlock();
	return 0;
}

int TrophyTitleStorage::UnlockAllTrophiesCore(TrophyHandle *handle, TrophyContext *context,
					      bool isDebug, int *outPlatinumId)
{
	if (m_titleRecord->IsBroken())
		return -2141907436; /* 0x80551614 */
	TrophyUnlockActionParams params;
	sceClibMemset(&params, 0, sizeof(params));
	bool offline = false;
	int ret = buildUnlockActionParams(context, isDebug, &params, &offline);
	if (ret < 0)
		return ret;

	TrophyPowerLock powerLock;
	ret = m_userStorage->UnlockAllTrophies(handle, &params, 1u, outPlatinumId);
	if (ret < 0)
		return ret;
	if (offline)
		return -2141907425; /* 0x8055161F */

	powerLock.Lock();
	ret = m_userStorage->BeginTransactions(handle, 4u, 3u);
	if (ret < 0)
		return ret;
	ret = m_userStorage->UnlockAllTrophies(handle, &params, 0u, outPlatinumId);
	if (ret < 0)
		return ret;
	ret = m_userStorage->CommitTransactions(handle, &params.ticks, m_titleRecord);
	if (ret >= 0)
		ret = m_session->m_indexStorage->UpdateTitle(handle, m_titleRecord, false);
	if (ret < 0)
		return ret;
	powerLock.Unlock();
	return 0;
}

int TrophyTitleStorage::LockTrophyCore(TrophyHandle *handle, int trophyId, int *outPlatinumId)
{
	if (m_titleRecord->IsBroken())
		return -2141907436; /* 0x80551614 */
	TrophyDualTick ticks;
	ticks.Clear();
	int ret = npTrophyGetDualTick(&ticks);
	if (ret < 0)
		return ret;

	TrophyPowerLock powerLock;
	ret = m_userStorage->LockTrophy(handle, trophyId, 1u, outPlatinumId);
	if (ret < 0)
		return ret;

	powerLock.Lock();
	ret = m_userStorage->BeginTransactions(handle, 4u, 3u);
	if (ret < 0)
		return ret;
	ret = m_userStorage->LockTrophy(handle, trophyId, 0u, outPlatinumId);
	if (ret < 0)
		return ret;
	ret = m_userStorage->CommitTransactions(handle, &ticks, m_titleRecord);
	if (ret >= 0)
		ret = m_session->m_indexStorage->UpdateTitle(handle, m_titleRecord, false);
	if (ret < 0)
		return ret;
	powerLock.Unlock();
	return 0;
}

int TrophyTitleStorage::LockGroupTrophiesCore(TrophyHandle *handle, int groupId,
					      int *outPlatinumId)
{
	if (m_titleRecord->IsBroken())
		return -2141907436; /* 0x80551614 */
	TrophyDualTick ticks;
	ticks.Clear();
	int ret = npTrophyGetDualTick(&ticks);
	if (ret < 0)
		return ret;

	TrophyPowerLock powerLock;
	ret = m_userStorage->LockGroupTrophies(handle, groupId, 1u, outPlatinumId);
	if (ret < 0)
		return ret;

	powerLock.Lock();
	ret = m_userStorage->BeginTransactions(handle, 4u, 3u);
	if (ret < 0)
		return ret;
	ret = m_userStorage->LockGroupTrophies(handle, groupId, 0u, outPlatinumId);
	if (ret < 0)
		return ret;
	ret = m_userStorage->CommitTransactions(handle, &ticks, m_titleRecord);
	if (ret >= 0)
		ret = m_session->m_indexStorage->UpdateTitle(handle, m_titleRecord, false);
	if (ret < 0)
		return ret;
	powerLock.Unlock();
	return 0;
}

int TrophyTitleStorage::LockAllTrophiesCore(TrophyHandle *handle, int *outPlatinumId)
{
	if (m_titleRecord->IsBroken())
		return -2141907436; /* 0x80551614 */
	TrophyDualTick ticks;
	ticks.Clear();
	int ret = npTrophyGetDualTick(&ticks);
	if (ret < 0)
		return ret;

	TrophyPowerLock powerLock;
	ret = m_userStorage->LockAllTrophies(handle, 1u, outPlatinumId);
	if (ret < 0)
		return ret;

	powerLock.Lock();
	ret = m_userStorage->BeginTransactions(handle, 4u, 3u);
	if (ret < 0)
		return ret;
	ret = m_userStorage->LockAllTrophies(handle, 0u, outPlatinumId);
	if (ret < 0)
		return ret;
	ret = m_userStorage->CommitTransactions(handle, &ticks, m_titleRecord);
	if (ret >= 0)
		ret = m_session->m_indexStorage->UpdateTitle(handle, m_titleRecord, false);
	if (ret < 0)
		return ret;
	powerLock.Unlock();
	return 0;
}

int TrophyTitleStorage::UnlockTrophy(TrophyHandle *handle, TrophyContext *context, int trophyId,
				     int *outPlatinumId)
{
	if (m_titleRecord == NULL)
		return -2141907300; /* 0x8055169C */
	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	return UnlockTrophyCore(handle, context, trophyId, false, outPlatinumId);
}

int TrophyTitleStorage::DebugUnlock(TrophyHandle *handle, const TrophyDebugTrophyTarget *target,
				    int *outPlatinumId)
{
	if (m_titleRecord == NULL)
		return -2141907300; /* 0x8055169C */
	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	if (target->scope == 1)
		return UnlockAllTrophiesCore(handle, NULL, true, outPlatinumId);
	if (target->scope == 2)
		return UnlockGroupTrophiesCore(handle, NULL, target->targetId, true, outPlatinumId);
	if (target->scope == 3)
		return UnlockTrophyCore(handle, NULL, target->targetId, true, outPlatinumId);
	return -2141907452; /* 0x80551604 */
}

int TrophyTitleStorage::DebugLock(TrophyHandle *handle, const TrophyDebugTrophyTarget *target,
				  int *outPlatinumId)
{
	if (m_titleRecord == NULL)
		return -2141907300; /* 0x8055169C */
	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;
	if (target->scope == 1)
		return LockAllTrophiesCore(handle, outPlatinumId);
	if (target->scope == 2)
		return LockGroupTrophiesCore(handle, target->targetId, outPlatinumId);
	if (target->scope == 3)
		return LockTrophyCore(handle, target->targetId, outPlatinumId);
	return -2141907452; /* 0x80551604 */
}

/* =========================================================================
 * Wave 11: NetSyncTitles (0x812CECEE..0x812CFC93, 0x812D06EE, 0x812D1428..0x812D17DB,
 *          0x812D272C..0x812D2B63, 0x812D7EF8..0x812D80BF)
 * ========================================================================= */

extern int npSnsFbGetShareTrophy(int *outFlag);
extern int npSnsFbCreateContext(void);
extern int npSnsFbDestroyContext(int ctxId);
extern int npSnsFbPostTrophyBatch(int ctxId, const char *titleName, const char *iconUrl,
				  const void *itemsPtr, int itemCount, int *outFbError);
extern int npTrophyGetSystemLanguage(int *outLang);

bool npTrophyIsSnsFeedEnabled()
{
	int flag = 0;
	int ret = npSnsFbGetShareTrophy(&flag);
	if (ret < 0)
		flag = 0;
	return flag != 0;
}

TrophySnsFeedPublisher::~TrophySnsFeedPublisher()
{
	if (m_snsContext != 0)
		npSnsFbDestroyContext(m_snsContext);
}

class TrophySnsCancelToken : public TrophyScopedCancelToken {
public:
	explicit TrophySnsCancelToken(int snsCtx) : m_snsCtx(snsCtx) {}
	virtual void OnCancel(int errorCode)
	{
		(void)errorCode;
		extern int npSnsFbAbortRequest(int ctxId);
		npSnsFbAbortRequest(m_snsCtx);
	}

private:
	int m_snsCtx;
};

int TrophySnsFeedPublisher::Publish(TrophyHandle *handle, const char *titleName,
				    const char *iconUrl, const TrophySnsFeedItem *items,
				    int itemCount)
{
	TrophySnsCancelToken cancelToken(m_snsContext);
	int ret = cancelToken.Attach(handle);
	if (ret < 0)
		return ret;

	int canceled = 0;
	int snsRet = npSnsFbPostTrophyBatch(m_snsContext, titleName, iconUrl, items, itemCount,
					    &canceled);
	ret = cancelToken.Detach(snsRet);
	if (ret < 0)
		return ret;
	if (canceled != 0)
		return -2141907244; /* 0x805516D4 */
	return 0;
}

int TrophySnsFeedPublisher::PublishBatch(TrophyHandle *handle, const char *titleName,
					 const char *iconUrl, const TrophySnsFeedItem *items,
					 int itemCount)
{
	TrophySnsFeedPublisher publisher;
	int ctx = npSnsFbCreateContext();
	if (ctx < 0)
		return ctx;
	publisher.m_snsContext = ctx;
	return publisher.Publish(handle, titleName, iconUrl, items, itemCount);
}

/* SNS title-icon fetch stream (vtable 0x8153AD94) */
class TrophySnsTitleIconStream : public TrophyNetIconStream {
public:
	TrophySnsTitleIconStream() {}
	virtual ~TrophySnsTitleIconStream() {}	/* 0x81432DBC */
};

int TrophyTitleStorage::PublishUnlockedToSns(TrophyHandle *handle,
					     const NpTrophyFlagArray *unlockedMask)
{
	if (npTrophyBitsetCount(unlockedMask) == 0)
		return 0;
	if (!npTrophyIsSnsFeedEnabled())
		return 0;

	TrophyConfData *confData = NULL;
	int ret = 0;
	if (m_titleRecord->IsBroken()) {
		ret = -2141907436; /* 0x80551614 */
	} else if (m_titleRecord == NULL) {
		ret = -2141907300; /* 0x8055169C */
	} else {
		ret = m_session->EnsureReady(handle, 2u);
		if (ret >= 0)
			ret = m_confStorage->ReadConfData(handle, 0u, &confData);
	}
	if (ret < 0) {
		if (confData != NULL)
			delete confData;
		return ret;
	}

	TrophyConfTrophyDetails *detailsBuf =
		static_cast<TrophyConfTrophyDetails *>(
			npTrophyHeapAlloc(sizeof(TrophyConfTrophyDetails) * 10u));
	TrophySnsFeedItem *itemsBuf = NULL;
	if (detailsBuf == NULL) {
		ret = -2141907453; /* 0x80551603 */
	} else {
		sceClibMemset(detailsBuf, 0, sizeof(TrophyConfTrophyDetails) * 10u);
		itemsBuf = static_cast<TrophySnsFeedItem *>(
			npTrophyHeapAlloc(sizeof(TrophySnsFeedItem) * 10u));
		if (itemsBuf == NULL) {
			ret = -2141907453; /* 0x80551603 */
		} else {
			sceClibMemset(itemsBuf, 0, sizeof(TrophySnsFeedItem) * 10u);
			TrophyConfTitleDetails titleDetails;
			ret = confData->ExtractTitleDetails(&titleDetails);
			if (ret >= 0) {
				int sysLang = 0;
				ret = npTrophyGetSystemLanguage(&sysLang);
				if (ret >= 0) {
					TrophySnsTitleIconStream iconStream;
					TrophyNetClient *netClient =
						reinterpret_cast<TrophyNetClient *>(
							m_session->m_sessionState);
					char iconUrl[256];
					ret = iconStream.OpenTitleIcon(
						handle, netClient->GetHttpTemplate(), NULL,
						&m_commId, sysLang, 0, true, iconUrl);
					if (ret >= 0)
						iconStream.Close();
					if (ret >= 0) {
						int batchCount = 0;
						for (int i = 0; i < 128; i++) {
							if ((unlockedMask->flagBits[i >> 5] &
							     (1u << (i & 31))) == 0)
								continue;
							TrophyConfTrophyDetails *d =
								&detailsBuf[batchCount];
							TrophySnsFeedItem *it =
								&itemsBuf[batchCount];
							sceClibMemset(d, 0, sizeof(*d));
							sceClibMemset(it, 0, sizeof(*it));
							ret = confData->ExtractTrophyDetails(
								static_cast<uint32_t>(i),
								d);
							if (ret < 0)
								break;
							if (d->hidden != 0) {
								it->hidden = 1;
								it->grade = 0;
								it->name = NULL;
								it->detail = NULL;
							} else {
								it->hidden = 0;
								it->grade = d->grade;
								it->name = d->name;
								it->detail = d->detail;
							}
							batchCount++;
							if (batchCount == 10) {
								ret = TrophySnsFeedPublisher::PublishBatch(
									handle,
									titleDetails.titleName,
									iconUrl, itemsBuf, 10);
								if (ret < 0)
									break;
								batchCount = 0;
							}
						}
						if (ret >= 0 && batchCount > 0) {
							ret = TrophySnsFeedPublisher::PublishBatch(
								handle, titleDetails.titleName,
								iconUrl, itemsBuf, batchCount);
						}
						if (ret >= 0)
							ret = 0;
					}
				}
			}
		}
	}

	if (detailsBuf != NULL)
		npTrophyHeapFree(detailsBuf);
	if (itemsBuf != NULL)
		npTrophyHeapFree(itemsBuf);
	if (confData != NULL)
		delete confData;
	return ret;
}

extern bool npTrophyNetIsOnline();

int TrophyTitleStorage::BuildInitialSyncSession(TrophyHandle *handle,
						TrophySyncSessionBase **outSession)
{
	TrophyTitleSyncSession *session = NULL;
	if (npTrophyIsSyncInGameDisabled() != 0)
		return -2141907456; /* 0x80551600 */
	int ret = SceNpManager_A775A452();
	if (ret > 0) {
		if (npTrophyNetIsOnline()) {
			char npEnv[24];
			ret = npTrophyGetNpEnvironment(npEnv);
			if (ret >= 0) {
				if (npTrophyIsValidNpEnvironment(npEnv)) {
					session = new TrophyTitleSyncSession();
					if (session == NULL) {
						ret = -2141907453; /* 0x80551603 */
					} else {
						TrophyHttpTimeouts timeouts;
						timeouts.connectTimeoutUsec = 30000000;
						timeouts.recvTimeoutUsec = 30000000;
						timeouts.sendTimeoutUsec = 30000000;
						ret = session->SetTimeouts(&timeouts);
						if (ret >= 0) {
							SceNpId userNpId;
							npTrophyClearNpId(&userNpId);
							session->ClearAll();
							TrophySyncTitleRequestBase *req = NULL;
							ret = session->AddTitle(&m_commId, 0u, &req);
							if (ret >= 0)
								ret = TrophyTicketClient::FetchNpId(handle, &userNpId);
							if (ret >= 0) {
								ret = session->ExecuteWithFilter(
									handle,
									reinterpret_cast<TrophyNetClient *>(
										m_session->m_sessionState),
									&userNpId);
							}
						}
						if (ret >= 0) {
							ret = 0;
						} else {
							delete session;
							session = NULL;
						}
					}
				} else {
					ret = 0;
				}
			}
		} else {
			ret = 0;
		}
	} else if (ret == 0) {
		ret = 0;
	}
	*outSession = session;
	return ret;
}

int TrophyTitleStorage::BuildPeriodicSyncSession(TrophyHandle *handle,
						 const TrophyDualTick *now,
						 TrophySyncSessionBase **outSession)
{
	TrophyTitleSyncSession *session = NULL;
	if (npTrophyIsSyncInGameDisabled() != 0)
		return -2141907456; /* 0x80551600 */
	int ret = SceNpManager_A775A452();
	if (ret > 0) {
		if (npTrophyNetIsOnline()) {
			char npEnv[24];
			ret = npTrophyGetNpEnvironment(npEnv);
			if (ret >= 0) {
				if (npTrophyIsValidNpEnvironment(npEnv)) {
					TrophyHttpTimeouts timeouts;
					timeouts.connectTimeoutUsec = 30000000;
					timeouts.recvTimeoutUsec = 30000000;
					timeouts.sendTimeoutUsec = 30000000;
					uint64_t intervalSec = 0;
					TrophyNetClient *netClient =
						reinterpret_cast<TrophyNetClient *>(m_session->m_sessionState);
					ret = netClient->GetSyncInterval(handle, &intervalSec, &timeouts);
					if (ret >= 0) {
						bool shouldSync = true;
						if (intervalSec != 0) {
							TrophyTitleRecord rec;
							ret = m_userStorage->ReadTitleRecord(handle, &rec);
							if (ret >= 0) {
								uint64_t lastSync = rec.titleSnapshot.lastUnlockedTick.secureTick.tick;
								if (lastSync != 0 &&
								    lastSync + intervalSec * 1000000ULL > now->secureTick.tick) {
									shouldSync = false;
								}
							}
						}
						if (ret >= 0 && shouldSync) {
							session = new TrophyTitleSyncSession();
							if (session == NULL) {
								ret = -2141907453; /* 0x80551603 */
							} else {
								SceNpId userNpId;
								npTrophyClearNpId(&userNpId);
								ret = m_userStorage->PrepareUploadSyncSession(handle, session);
								if (ret >= 0)
									ret = TrophyTicketClient::FetchNpId(handle, &userNpId);
								if (ret >= 0)
									ret = session->ExecuteWithFilter(handle, netClient, &userNpId);
								if (ret < 0) {
									delete session;
									session = NULL;
								} else {
									ret = 0;
								}
							}
						}
					}
				} else {
					ret = 0;
				}
			}
		} else {
			ret = 0;
		}
	} else if (ret == 0) {
		ret = 0;
	}
	*outSession = session;
	return ret;
}

int TrophyTitleStorage::BuildDownloadSyncSession(TrophyHandle *handle,
						 TrophySyncSessionBase **outSession)
{
	SceNpId npId;
	npTrophyClearNpId(&npId);
	TrophyTitleSyncSession *session = NULL;
	char npEnv[24];
	int ret = npTrophyGetNpEnvironment(npEnv);
	if (ret >= 0) {
		if (!npTrophyIsValidNpEnvironment(npEnv)) {
			ret = 0;
		} else {
			session = new TrophyTitleSyncSession();
			if (session == NULL) {
				ret = -2141907453; /* 0x80551603 */
			} else {
				SceNpId userNpId;
				npTrophyClearNpId(&userNpId);
				session->ClearAll();
				TrophySyncTitleRequestBase *req = NULL;
				ret = session->AddTitle(&m_commId, 0u, &req);
				if (ret >= 0)
					ret = TrophyTicketClient::FetchNpId(handle, &userNpId);
				if (ret >= 0) {
					ret = session->ExecuteWithFilter(
						handle,
						reinterpret_cast<TrophyNetClient *>(
							m_session->m_sessionState),
						&userNpId);
				}
				if (ret >= 0) {
					ret = 0;
				} else {
					delete session;
					session = NULL;
				}
			}
		}
	}
	*outSession = session;
	return ret;
}

int TrophyTitleStorage::InstallFromNetwork(TrophyHandle *handle, TrophyConfSource *source,
					   int lang)
{
	TrophySyncSessionBase *syncSession = NULL;
	TrophyConfHandle *localizedConf = NULL;
	TrophyConfMeta confMeta;
	sceClibMemset(&confMeta, 0, sizeof(confMeta));

	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;

	uint32_t assetMask = 0;
	ret = TrophyConfStorage::DetermineAssetMask(handle, m_session->m_userId, &assetMask);
	if (ret < 0)
		return ret;

	uint64_t reqUr0 = 0;
	uint64_t reqUx0 = 0;
	ret = TrophyConfStorage::EstimateInstallSpace(handle, source, m_session->m_userId,
						      &m_commId, lang, assetMask,
						      &reqUr0, &reqUx0);
	if (ret >= 0)
		ret = CheckFreeSpace(reqUr0, reqUx0);
	if (ret < 0)
		return ret;

	TrophyDualTick ticks;
	ticks.Clear();
	ret = npTrophyGetDualTick(&ticks);
	if (ret >= 0)
		ret = BuildInitialSyncSession(handle, &syncSession);
	if (ret >= 0)
		ret = Uninstall(handle);
	if (ret >= 0)
		ret = InitStorageObjects();
	if (ret >= 0) {
		NpTrophyFlagArray syncedTrophies;
		sceClibMemset(&syncedTrophies, 0, sizeof(syncedTrophies));
		TrophyConfData *defaultConf = NULL;
		ret = m_confStorage->InstallFromSource(handle, source, lang, assetMask,
						       &confMeta, &defaultConf, &localizedConf);
		if (ret >= 0) {
			TrophyUserStorageInstallArgs args;
			args.ticks = &ticks;
			args.confMeta = &confMeta;
			args.titleFlags = 0x211u;
			args.confData = defaultConf;
			args.serverTag = NULL;
			args.deferredFlag = 0;
			ret = m_userStorage->Create(handle, &args, 1u);
			if (ret >= 0) {
				if (defaultConf != NULL)
					delete defaultConf;
				defaultConf = NULL;
				uint32_t syncFlags = 0;
				int platId = -1;
				ret = m_userStorage->ApplyRegisterAndSync(
					handle, &ticks, NULL, true, syncSession,
					&syncFlags, &syncedTrophies, &platId);
				if (ret >= 0) {
					TrophyPowerLock powerLock;
					powerLock.Lock();
					ret = m_userStorage->ReadTitleRecord(handle, m_titleRecord);
					if (ret >= 0) {
						ret = m_userStorage->CommitTransactions(
							handle, &ticks, m_titleRecord);
					}
					if (ret >= 0) {
						ret = m_session->m_indexStorage->AddTitle(
							handle, m_titleRecord);
					}
					if (ret >= 0)
						powerLock.Unlock();
				}
				if (ret >= 0) {
					PublishUnlockedToSns(handle, &syncedTrophies);
					if (syncSession != NULL)
						delete syncSession;
					if (localizedConf != NULL)
						delete localizedConf;
					return 0;
				}
			}
			if (defaultConf != NULL)
				delete defaultConf;
		}
	}

	if (m_confStorage != NULL) {
		delete m_confStorage;
		m_confStorage = NULL;
	}
	if (m_userStorage != NULL) {
		delete m_userStorage;
		m_userStorage = NULL;
	}
	if (m_titleRecord != NULL) {
		npTrophyHeapFree(m_titleRecord);
		m_titleRecord = NULL;
	}
	Uninstall(handle);
	if (syncSession != NULL)
		delete syncSession;
	if (localizedConf != NULL)
		delete localizedConf;
	return ret;
}

int TrophyTitleStorage::BuildUploadSyncSession(TrophyHandle *handle,
					       TrophySyncSessionBase **outSession)
{
	TrophyTitleSyncSession *session = NULL;
	SceNpId npId;
	npTrophyClearNpId(&npId);
	char npEnv[24];
	int ret = npTrophyGetNpEnvironment(npEnv);
	if (ret >= 0) {
		if (!npTrophyIsValidNpEnvironment(npEnv)) {
			ret = 0;
		} else {
			session = new TrophyTitleSyncSession();
			if (session == NULL) {
				ret = -2141907453; /* 0x80551603 */
			} else {
				SceNpId userNpId;
				npTrophyClearNpId(&userNpId);
				ret = m_userStorage->PrepareUploadSyncSession(handle, session);
				if (ret >= 0)
					ret = TrophyTicketClient::FetchNpId(handle, &userNpId);
				if (ret >= 0) {
					ret = session->ExecuteWithFilter(
						handle,
						reinterpret_cast<TrophyNetClient *>(
							m_session->m_sessionState),
						&userNpId);
				}
				if (ret >= 0) {
					ret = TrophyTicketClient::FetchNpId(handle, &npId);
					if (ret >= 0) {
						ret = session->ExecuteWithFilter(
							handle,
							reinterpret_cast<TrophyNetClient *>(
								m_session->m_sessionState),
							&npId);
					}
				}
				if (ret >= 0) {
					ret = 0;
				} else {
					delete session;
					session = NULL;
				}
			}
		}
	}
	*outSession = session;
	return ret;
}

int TrophyTitleStorage::SyncUpload(TrophyHandle *handle, uint32_t *outSyncFlags,
				   int *outPlatinumId)
{
	TrophySyncSessionBase *syncSession = NULL;
	if (m_titleRecord->IsBroken())
		return -2141907436; /* 0x80551614 */
	int ret = (m_titleRecord == NULL) ? -2141907300 /* 0x8055169C */
					  : m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;

	handle->AdvanceProgress(1);
	TrophyDualTick ticks;
	ticks.Clear();
	ret = npTrophyGetDualTick(&ticks);
	if (ret >= 0)
		ret = BuildUploadSyncSession(handle, &syncSession);
	if (ret >= 0) {
		handle->AdvanceProgress(1);
		NpTrophyFlagArray syncedTrophies;
		sceClibMemset(&syncedTrophies, 0, sizeof(syncedTrophies));
		TrophyPowerLock powerLock;
		powerLock.Lock();
		ret = m_userStorage->BeginTransactions(handle, 9u, 3u);
		if (ret >= 0) {
			handle->AdvanceProgress(1);
			ret = m_userStorage->ApplySyncSession(handle, &ticks, syncSession,
							      outSyncFlags, &syncedTrophies,
							      outPlatinumId);
		}
		if (ret >= 0) {
			handle->AdvanceProgress(1);
			ret = m_userStorage->CommitTransactions(handle, &ticks, m_titleRecord);
			if (ret >= 0) {
				ret = m_session->m_indexStorage->UpdateTitle(handle,
									     m_titleRecord,
									     false);
			}
		}
		if (ret >= 0) {
			powerLock.Unlock();
			PublishUnlockedToSns(handle, &syncedTrophies);
			handle->AdvanceProgress(1);
			ret = 0;
		}
	}
	if (syncSession != NULL)
		delete syncSession;
	return ret;
}

int TrophyTitleStorage::SyncDownload(TrophyHandle *handle, uint32_t *outSyncFlags,
				     int *outPlatinumId)
{
	TrophySyncSessionBase *syncSession = NULL;
	if (m_titleRecord->IsBroken())
		return -2141907436; /* 0x80551614 */
	int ret = (m_titleRecord == NULL) ? -2141907300 /* 0x8055169C */
					  : m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;

	handle->AdvanceProgress(1);
	TrophyDualTick ticks;
	ticks.Clear();
	ret = npTrophyGetDualTick(&ticks);
	if (ret >= 0)
		ret = BuildDownloadSyncSession(handle, &syncSession);
	if (ret >= 0) {
		handle->AdvanceProgress(1);
		NpTrophyFlagArray syncedTrophies;
		sceClibMemset(&syncedTrophies, 0, sizeof(syncedTrophies));
		TrophyPowerLock powerLock;
		powerLock.Lock();
		ret = m_userStorage->BeginTransactions(handle, 9u, 3u);
		if (ret >= 0) {
			handle->AdvanceProgress(1);
			ret = m_userStorage->ApplySyncSession(handle, &ticks, syncSession,
							      outSyncFlags, &syncedTrophies,
							      outPlatinumId);
		}
		if (ret >= 0) {
			handle->AdvanceProgress(1);
			ret = m_userStorage->CommitTransactions(handle, &ticks, m_titleRecord);
			if (ret >= 0) {
				ret = m_session->m_indexStorage->UpdateTitle(handle,
									     m_titleRecord,
									     false);
			}
		}
		if (ret >= 0) {
			powerLock.Unlock();
			PublishUnlockedToSns(handle, &syncedTrophies);
			handle->AdvanceProgress(1);
			ret = 0;
		}
	}
	if (syncSession != NULL)
		delete syncSession;
	return ret;
}

int TrophyUserSession::QueryTitleInstallStatus(TrophyHandle *handle, const TrophyCommId *commId,
					       int *outStatus)
{
	TrophyTitleRecord record;
	bool exists = false;
	int ret = FindOrRecoverTitle(handle, commId, &exists, &record);
	if (ret >= 0) {
		if (!exists)
			*outStatus = 2;
		else if (record.IsBroken())
			*outStatus = 1;
		else
			*outStatus = 3;
	}
	return ret;
}

static inline __attribute__((always_inline)) bool isRecoverableSyncConfError(int err)
{
	if (((static_cast<uint32_t>(err) >> 16) & 0xFFFu) == 0x14u)
		return true;
	return err == -2141907320 || err == -2141907318 || err == -2141907316 ||
	       err == -2141907276 || err == -2141907436 || err == -2141907249 ||
	       err == -2141907273 || err == -2141907275 || err == -2141907274 ||
	       err == -2141907250 || err == -2141907306 || err == -2141907252 ||
	       err == -2141907428;
}

TrophyNetSync::TrophyNetSync(TrophyUserSession *session)
	: m_session(session), m_listFetcher(NULL)
{
}

TrophyNetSync::~TrophyNetSync()
{
	if (m_listFetcher != NULL)
		delete m_listFetcher;
}

int TrophyNetSync::SyncLocalTitles(TrophyHandle *handle, uint32_t *outSyncFlags)
{
	for (uint32_t idx = 0; ; ) {
		uint32_t foundIdx = 0;
		TrophyTitleRecord record;
		sceClibMemset(&record, 0, sizeof(record));
		int ret = m_session->m_indexStorage->EnumerateTitle(handle, idx, &foundIdx,
								    &record.commId, NULL);
		if (ret < 0)
			return ret;
		if (foundIdx == 0xFFFFFFFFu)
			return 0;
		if (record.transCounts.pendingCount != 0) {
			TrophyCommId commId = record.commId;
			TrophyTitleStorage ts(m_session, &commId);
			ret = ts.Open(handle, 7u);
			if (isRecoverableSyncConfError(ret)) {
				handle->AdvanceProgress(5);
			} else {
				uint32_t titleFlags = 0;
				int platId = -1;
				if (ret >= 0)
					ret = ts.SyncUpload(handle, &titleFlags, &platId);
				if (ret >= 0)
					ret = ts.Close();
				if (ret < 0)
					return ret;
				*outSyncFlags |= titleFlags;
			}
		}
		idx = foundIdx + 1u;
	}
}

int TrophyNetSync::InstallTitleFromNet(TrophyHandle *handle, int lang,
				       const TrophyCommId *commId)
{
	TrophyNetConfSource confSource;
	int ret = confSource.Open(handle,
				  reinterpret_cast<TrophyNetClient *>(m_session->m_sessionState),
				  commId);
	if (ret < 0)
		return ret;
	TrophyTitleStorage ts(m_session, commId);
	ret = ts.InstallFromNetwork(handle, &confSource, lang);
	if (ret >= 0)
		ret = ts.Close();
	if (ret >= 0)
		ret = confSource.Close();
	return ret;
}

int TrophyNetSync::SyncModifiedTitles(TrophyHandle *handle, bool allowInstall, int lang,
				      uint32_t *outSyncFlags)
{
	for (;;) {
		int count = static_cast<int>(m_listFetcher->GetPageCount());
		if (count == 0)
			break;
		for (int i = 0; i < count; i++) {
			TrophyModifiedPrivacyEntry entry;
			int ret = m_listFetcher->GetEntry(i, &entry);
			if (ret < 0)
				return ret;
			TrophyCommId commId(entry.commId);
			int status = 0;
			ret = m_session->QueryTitleInstallStatus(handle, &commId, &status);
			if (ret < 0)
				return ret;
			if (status == 1 || status == 2) {
				if (allowInstall) {
					ret = InstallTitleFromNet(handle, lang, &commId);
					if (ret < 0)
						return ret;
				}
				handle->AdvanceProgress(5);
			} else if (status == 3) {
				TrophyTitleStorage ts(m_session, &commId);
				ret = ts.Open(handle, 7u);
				if (isRecoverableSyncConfError(ret)) {
					if (allowInstall) {
						ret = InstallTitleFromNet(handle, lang, &commId);
						if (ret < 0)
							return ret;
					}
					handle->AdvanceProgress(5);
				} else {
					uint32_t titleFlags = 0;
					int platId = -1;
					if (ret >= 0)
						ret = ts.SyncDownload(handle, &titleFlags, &platId);
					if (ret >= 0)
						ret = ts.Close();
					if (ret < 0)
						return ret;
					if (outSyncFlags != NULL)
						*outSyncFlags |= titleFlags;
				}
			} else {
				return -2141907456; /* 0x80551600 */
			}
		}
		int ret = m_listFetcher->FetchNextPage(
			handle, reinterpret_cast<TrophyNetClient *>(m_session->m_sessionState));
		if (ret < 0)
			return ret;
	}
	delete m_listFetcher;
	m_listFetcher = NULL;
	return 0;
}

int TrophyNetSync::FetchModifiedList(TrophyHandle *handle, const SceRtcTick *sinceUtc,
				     TrophyProgress *outProgress)
{
	SceNpId rawNpId;
	SceNpId cleanNpId;
	npTrophyClearNpId(&rawNpId);
	int ret = TrophyTicketClient::FetchNpId(handle, &rawNpId);
	if (ret < 0)
		return ret;
	ret = npTrophyCopyNonEmptyNpId(&rawNpId, &cleanNpId);
	if (ret < 0)
		return ret;

	TrophyNetTitleListFetcher *fetcher = new TrophyNetTitleListFetcher();
	if (fetcher == NULL)
		return -2141907453; /* 0x80551603 */
	ret = fetcher->Init(&cleanNpId, sinceUtc);
	if (ret >= 0) {
		ret = fetcher->FetchNextPage(
			handle, reinterpret_cast<TrophyNetClient *>(m_session->m_sessionState));
	}
	if (ret < 0) {
		delete fetcher;
		return ret;
	}
	outProgress->AddTotal(5 * static_cast<int>(fetcher->GetTotalCount()));
	if (m_listFetcher != NULL)
		delete m_listFetcher;
	m_listFetcher = fetcher;
	return 0;
}

int TrophyNetSync::RunPartialSync(TrophyHandle *handle, bool strictErrors)
{
	int ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;

	TrophyDualTick now;
	now.Clear();
	ret = npTrophyGetDualTick(&now);
	if (ret < 0)
		return ret;

	TrophyDualTick syncTicks[2];
	sceClibMemset(syncTicks, 0, sizeof(syncTicks));
	ret = m_session->m_indexStorage->GetSyncTicks(handle, syncTicks);
	if (ret < 0)
		return ret;

	TrophyProgress progress;
	ret = FetchModifiedList(handle, &syncTicks[1].secureTick, &progress);
	if (ret < 0)
		return ret;

	uint32_t counts[8];
	ret = m_session->m_indexStorage->GetCounts(handle, counts);
	if (ret >= 0)
		progress.AddTotal(5 * static_cast<int>(counts[2]));
	else
		return ret;

	handle->SetProgress(&progress);

	uint32_t syncFlags = 0;
	ret = SyncModifiedTitles(handle, false, -2, &syncFlags);
	if (ret < 0)
		return ret;
	ret = SyncLocalTitles(handle, &syncFlags);
	if (ret < 0)
		return ret;
	ret = m_session->m_indexStorage->RecordSyncSuccess(handle, &now.secureTick,
							   static_cast<int>(syncFlags));
	if (ret < 0)
		return ret;
	if (!strictErrors && ((syncFlags & 1u) != 0 || (syncFlags & 0x100u) != 0))
		return -2141907268; /* 0x805516BC */
	handle->CompleteProgress();
	return 0;
}

int TrophyNetSync::RunFullSync(TrophyHandle *handle, int lang)
{
	TrophyDualTick now;
	now.Clear();
	int ret = npTrophyGetDualTick(&now);
	if (ret < 0)
		return ret;
	ret = m_session->EnsureReady(handle, 2u);
	if (ret < 0)
		return ret;

	SceRtcTick zeroTick;
	zeroTick.tick = 0;
	TrophyProgress progress;
	uint32_t counts[8];
	ret = m_session->m_indexStorage->GetCounts(handle, counts);
	if (ret < 0)
		return ret;
	progress.AddTotal(5 * static_cast<int>(counts[2]));

	ret = FetchModifiedList(handle, &zeroTick, &progress);
	if (ret < 0)
		return ret;

	handle->SetProgress(&progress);

	uint32_t syncFlags = 0;
	ret = SyncModifiedTitles(handle, true, lang, NULL);
	if (ret < 0)
		return ret;
	ret = SyncLocalTitles(handle, &syncFlags);
	if (ret < 0)
		return ret;
	ret = m_session->m_indexStorage->RecordSyncAttempt(handle, &now.secureTick,
							   static_cast<int>(syncFlags));
	if (ret < 0)
		return ret;
	handle->CompleteProgress();
	return 0;
}

int TrophyNetSync::Run(TrophyHandle *handle, uint64_t options)
{
	if ((options & 1ull) != 0) {
		int sysLang = 0;
		int ret = npTrophyGetSystemLanguage(&sysLang);
		if (ret < 0)
			return ret;
		return RunFullSync(handle, sysLang);
	}
	return RunPartialSync(handle, (options & 2ull) != 0);
}
