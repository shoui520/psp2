/*
 * nptrophy_journal_file.cpp: journaled binary record file base class, dual
 * clock helper, and TRPUSER.DAT recovery-flag helpers for SceNpTrophy
 * (0x812D7EC0..0x812D7EF7, 0x812D8764..0x812D9539, 0x812DFDAE..0x812DFEB7).
 */
#include "nptrophy_storage.h"
#include "nptrophy_net.h"

extern "C" {
extern unsigned int sceNetHtonl(unsigned int host32);
extern unsigned int sceNetNtohl(unsigned int net32);
extern uint64_t sceNetHtonll(uint64_t host64);
extern uint64_t sceNetNtohll(uint64_t net64);
}

/* On-disk big-endian layout of the 96-byte journal section record */
struct TrophyJournalDiskRecord {
	uint32_t state;
	uint32_t flags;
	uint64_t sequence;
	uint64_t commitSecureTick;
	uint64_t commitLocalTick;
	uint64_t accountId;
	uint8_t reserved[56];
};

/* Host-order layout matching TrophyJournalDiskRecord */
struct TrophyJournalHostRecord {
	uint32_t state;
	uint32_t flags;
	uint64_t sequence;
	uint64_t commitSecureTick;
	uint64_t commitLocalTick;
	uint64_t accountId;
	uint8_t reserved[56];
};

/* On-disk big-endian layout of the 48-byte format header record */
struct TrophyFormatHeaderRecord {
	uint32_t formatVersion;
	uint32_t formatFlags;
	uint8_t reserved[40];
};

/* On-disk big-endian layout of the 48-byte TRPUSER.DAT flags/summary header */
struct TrophyUserIndexFlagsRecord {
	uint32_t flags;
	uint8_t reserved[44];
};

/* On-disk big-endian layout of the 96-byte TRPUSER.DAT summary record (section 0x200) */
struct TrophyUserIndexSummaryDisk {
	uint64_t lastSyncAttemptSecure;		/* +0x00 */
	uint64_t lastSyncAttemptLocal;		/* +0x08 */
	uint64_t lastSyncSuccessSecure;		/* +0x10 */
	uint64_t lastSyncSuccessLocal;		/* +0x18 */
	uint32_t totalTitles;			/* +0x20 */
	uint32_t installedTitles;		/* +0x24 */
	uint32_t reserved[2];			/* +0x28 */
	uint32_t pendingUploadTitles;		/* +0x30 */
	uint32_t deferredUploadTitles;		/* +0x34 */
	uint8_t pad[40];			/* +0x38 */
};

__attribute__((noinline)) void TrophyJournalState::Clear()
{
	sceClibMemset(this, 0, sizeof(*this));
}

/* 0x812DB998 */
__attribute__((noinline)) void TrophyJournalState::Reset()
{
	Clear();
}

__attribute__((noinline)) bool TrophyJournalState::Matches(const TrophyJournalState &other) const
{
	return Equals(other);
}

__attribute__((noinline)) int npTrophyGenerateInitialSequence(uint64_t *outSequence)
{
	SceRtcTick tick;
	tick.tick = 0;
	int ret = npTrophyGetCurrentTick(&tick);
	if (ret < 0)
		return ret;
	*outSequence = tick.tick;
	return 0;
}

__attribute__((noinline)) static int parseCommIdField(const char *str, TrophyCommId *outCommId)
{
	return outCommId->ParseFromString(str);
}

__attribute__((noinline)) static int formatCommIdField(char *outBuf, const TrophyCommId *commId)
{
	return commId->FormatToString(outBuf, 0x10u);
}

bool TrophyJournalState::IsDirty() const
{
	return state != 0 || (flags & 1u) != 0;
}

void TrophyJournalState::MarkDirty()
{
	state = 0;
	flags |= 1u;
}

void TrophyTitleRecord::Clear()
{
	sceClibMemset(this, 0, sizeof(*this));
	slotIndex = -1;
}

bool TrophyTitleRecord::HasInstalledFlag() const
{
	return slotIndex != -1;
}

bool TrophyTitleRecord::IsBroken() const
{
	return titleSnapshot.journal.IsDirty() || transJournal.IsDirty();
}

void TrophyTitleRecord::MarkBroken(int scope)
{
	(void)scope;
	titleSnapshot.journal.MarkDirty();
	transJournal.MarkDirty();
}

static const TrophyRecordSectionSpec kUserIndexSections[3] = {
	{ 0x200, 0x60, 1, 1, 0, 0, 0 },
	{ 0x100, 0x30, 1, 1, 0, 0, 0 },
	{ 0x300, 0xE0, 1, 0, 0, 0, 0 },
};

static inline void unpackJournalRecord(const TrophyJournalDiskRecord *src,
				       TrophyJournalHostRecord *dst)
{
	sceClibMemset(dst, 0, sizeof(*dst));
	dst->state = sceNetNtohl(src->state);
	dst->flags = sceNetHtonl(src->flags);
	dst->sequence = sceNetNtohll(src->sequence);
	dst->commitSecureTick = sceNetNtohll(src->commitSecureTick);
	dst->commitLocalTick = sceNetNtohll(src->commitLocalTick);
	dst->accountId = sceNetNtohll(src->accountId);
}

int npTrophyGetDualTick(TrophyDualTick *outTicks)
{
	int ret = sceRtcGetCurrentTick(&outTicks->localTick);
	if (ret < 0)
		return ret;
	ret = vshRtcGetCurrentSecureTick(&outTicks->secureTick);
	if (ret == -2145054718) { /* 0x80251002 */
		outTicks->secureTick.tick = 0;
		return 0;
	}
	if (ret < 0)
		return ret;
	return 0;
}

static int getCurrentTickCopy(SceRtcTick *outTick)
{
	SceRtcTick now;
	now.tick = 0;
	int ret = npTrophyGetCurrentTick(&now);
	if (ret < 0)
		return ret;
	outTick->tick = now.tick;
	return 0;
}

TrophyJournaledRecordFile::TrophyJournaledRecordFile(uint32_t magic)
	: m_recordFile(magic),
	  m_txnHandle(0),
	  m_workBuf(0),
	  m_workBufSize(0)
{
}

TrophyJournaledRecordFile::~TrophyJournaledRecordFile()
{
	if (m_txnHandle != 0) {
		m_txnHandle->PopNoCancel();
	}
	if (m_workBuf != 0) {
		npTrophyHeapFree(m_workBuf);
	}
}

bool TrophyJournaledRecordFile::IsOpen() const
{
	return m_recordFile.IsOpen();
}

bool TrophyJournaledRecordFile::InTransaction() const
{
	return m_txnHandle != 0;
}

int TrophyJournaledRecordFile::WriteRecord(TrophyHandle *handle, uint32_t sectionIndex,
					   uint32_t recordIndex, SceSize byteOffset,
					   const void *srcBuf, SceSize byteCount)
{
	if (m_txnHandle == 0)
		return NP_TROPHY_ERR_TXN_NOT_OPEN;
	int ret = m_recordFile.WriteRecordRange(handle, sectionIndex, recordIndex,
						byteOffset, srcBuf, byteCount);
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyJournaledRecordFile::ReadRecord(TrophyHandle *handle, uint32_t sectionIndex,
					  uint32_t recordIndex, SceSize byteOffset,
					  void *outBuf, SceSize byteCount)
{
	int ret = m_recordFile.ReadRecordRange(handle, sectionIndex, recordIndex,
					       byteOffset, outBuf, byteCount);
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyJournaledRecordFile::WriteJournalRecord(TrophyHandle *handle, const void *journalHost)
{
	const TrophyJournalHostRecord *host =
		static_cast<const TrophyJournalHostRecord *>(journalHost);
	TrophyJournalDiskRecord disk;
	sceClibMemset(&disk, 0, sizeof(disk));
	disk.state = sceNetHtonl(host->state);
	disk.flags = sceNetHtonl(host->flags);
	disk.sequence = sceNetHtonll(host->sequence);
	disk.commitSecureTick = sceNetHtonll(host->commitSecureTick);
	disk.commitLocalTick = sceNetHtonll(host->commitLocalTick);
	disk.accountId = sceNetHtonll(host->accountId);

	if (m_txnHandle == 0)
		return NP_TROPHY_ERR_TXN_NOT_OPEN;
	int ret = m_recordFile.WriteRecordRange(handle, m_journalSectionIdx, 0, 0,
						&disk, sizeof(disk));
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyJournaledRecordFile::BeginTransaction(TrophyHandle *handle, uint32_t journalState,
						SceSize workBufSize)
{
	handle->PushNoCancel();

	int ret;
	if (m_txnHandle != 0) {
		ret = NP_TROPHY_ERR_TXN_ALREADY_OPEN;
	} else {
		TrophyJournalDiskRecord disk;
		TrophyJournalHostRecord host;
		ret = m_recordFile.ReadRecordRange(handle, m_journalSectionIdx, 0, 0,
						   &disk, sizeof(disk));
		if (ret >= 0) {
			unpackJournalRecord(&disk, &host);
			ret = 0;
		}
		if (ret >= 0) {
			host.state = journalState;
			host.sequence++;
			void *buf = npTrophyHeapAlloc(workBufSize);
			m_workBuf = buf;
			ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
			if (buf != 0) {
				m_workBufSize = workBufSize;
				m_txnHandle = handle;
				ret = 0;
			}
			if (ret >= 0) {
				ret = WriteJournalRecord(handle, &host);
				if (ret >= 0) {
					m_journal.state = host.state;
					m_journal.sequence = host.sequence;
					return 0;
				}
			}
		}
	}

	handle->PopNoCancel();
	if (m_txnHandle != 0) {
		m_txnHandle->PopNoCancel();
		m_txnHandle = 0;
	}
	if (m_workBuf != 0) {
		npTrophyHeapFree(m_workBuf);
		m_workBuf = 0;
		m_workBufSize = 0;
	}
	return ret;
}

int TrophyJournaledRecordFile::CommitTransaction(TrophyHandle *handle,
						 const TrophyDualTick *commitTicks)
{
	if (m_txnHandle == 0)
		return NP_TROPHY_ERR_TXN_NOT_OPEN;

	TrophyJournalDiskRecord disk;
	TrophyJournalHostRecord host;
	int ret = m_recordFile.ReadRecordRange(handle, m_journalSectionIdx, 0, 0,
					       &disk, sizeof(disk));
	if (ret >= 0) {
		unpackJournalRecord(&disk, &host);
		ret = 0;
	}
	if (ret < 0)
		return ret;

	host.sequence++;
	host.state = 0;
	host.commitSecureTick = commitTicks->secureTick.tick;
	host.commitLocalTick = commitTicks->localTick.tick;

	ret = WriteJournalRecord(handle, &host);
	if (ret < 0)
		return ret;

	if (m_txnHandle != 0) {
		m_txnHandle->PopNoCancel();
		m_txnHandle = 0;
	}
	if (m_workBuf != 0) {
		npTrophyHeapFree(m_workBuf);
		m_workBuf = 0;
		m_workBufSize = 0;
	}
	m_journal.state = host.state;
	m_journal.sequence = host.sequence;
	return 0;
}

int TrophyJournaledRecordFile::BindAccountIfUnbound(TrophyHandle *handle,
						    TrophyAccountCache *accountCache,
						    bool *outBound, uint64_t *outAccountId)
{
	TrophyJournalDiskRecord disk;
	TrophyJournalHostRecord host;
	int ret = m_recordFile.ReadRecordRange(handle, m_journalSectionIdx, 0, 0,
					       &disk, sizeof(disk));
	if (ret >= 0) {
		unpackJournalRecord(&disk, &host);
		ret = 0;
	}
	if (ret < 0)
		return ret;

	ret = accountCache->VerifyMatchesAccount(host.accountId);
	if (ret < 0)
		return ret;

	bool hasAccount = false;
	ret = accountCache->HasAccount(&hasAccount);
	if (ret < 0)
		return ret;

	if (!hasAccount || host.accountId != 0) {
		*outBound = false;
	} else {
		ret = accountCache->GetAccountId(&host.accountId);
		if (ret < 0)
			return ret;
		*outBound = true;
		ret = WriteJournalRecord(handle, &host);
		if (ret < 0)
			return ret;
	}

	if (outAccountId != 0) {
		*outAccountId = host.accountId;
	}
	return 0;
}

/* 0x812D9104 */
__attribute__((noinline)) int TrophyJournaledRecordFile::CloseInternal()
{
	if (!m_recordFile.IsOpen())
		return -2141907317; /* 0x8055168B */
	if (m_txnHandle != 0) {
		m_txnHandle->PopNoCancel();
		m_txnHandle = 0;
	}
	if (m_workBuf != 0) {
		npTrophyHeapFree(m_workBuf);
		m_workBuf = 0;
		m_workBufSize = 0;
	}
	int ret = m_recordFile.Close();
	if (ret >= 0)
		return 0;
	return ret;
}

/* 0x812D9530 */
int TrophyJournaledRecordFile::Close()
{
	return CloseInternal();
}

int TrophyJournaledRecordFile::InitHeaderCallback(void *recordBuf, SceSize recordSize,
						  uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	(void)recordIndex;
	const TrophyJournaledCreateParams *params =
		static_cast<const TrophyJournaledCreateParams *>(userCtx);
	TrophyFormatHeaderRecord host;
	sceClibMemset(&host, 0, sizeof(host));
	host.formatVersion = params->formatVersion;
	host.formatFlags = params->formatFlags;

	TrophyFormatHeaderRecord *disk = static_cast<TrophyFormatHeaderRecord *>(recordBuf);
	sceClibMemset(disk, 0, sizeof(*disk));
	disk->formatVersion = sceNetHtonl(host.formatVersion);
	disk->formatFlags = sceNetHtonl(host.formatFlags);
	return 0;
}

int TrophyJournaledRecordFile::InitJournalCallback(void *recordBuf, SceSize recordSize,
						   uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	(void)recordIndex;
	const TrophyJournaledCreateParams *params =
		static_cast<const TrophyJournaledCreateParams *>(userCtx);
	TrophyJournalHostRecord host;
	sceClibMemset(&host, 0, sizeof(host));
	host.state = params->initialJournalState;
	host.flags = 0;
	host.sequence = params->initialSequence;

	int ret = params->accountCache->GetAccountId(&host.accountId);
	if (ret < 0)
		return ret;

	npTrophyCopyOpenPsIdBytes(params->openPsId, host.reserved, 16);

	TrophyJournalDiskRecord *disk = static_cast<TrophyJournalDiskRecord *>(recordBuf);
	sceClibMemset(disk, 0, sizeof(*disk));
	disk->state = sceNetHtonl(host.state);
	disk->flags = sceNetHtonl(host.flags);
	disk->sequence = sceNetHtonll(host.sequence);
	disk->commitSecureTick = sceNetHtonll(host.commitSecureTick);
	disk->commitLocalTick = sceNetHtonll(host.commitLocalTick);
	disk->accountId = sceNetHtonll(host.accountId);
	return 0;
}

int TrophyJournaledRecordFile::LoadMetadata(TrophyHandle *handle, TrophyAccountCache *accountCache,
					    bool expectInTxn, SceSize workBufSize)
{
	int ret = m_recordFile.FindSection(1, &m_headerSectionIdx);
	if (ret >= 0) {
		ret = m_recordFile.FindSection(2, &m_journalSectionIdx);
		if (ret >= 0)
			ret = 0;
	}
	if (ret < 0)
		return ret;

	TrophyFormatHeaderRecord hdrDisk;
	TrophyFormatHeaderRecord hdrHost;
	ret = m_recordFile.ReadRecordRange(handle, m_headerSectionIdx, 0, 0,
					   &hdrDisk, sizeof(hdrDisk));
	if (ret >= 0) {
		sceClibMemset(&hdrHost, 0, sizeof(hdrHost));
		hdrHost.formatVersion = sceNetNtohl(hdrDisk.formatVersion);
		hdrHost.formatFlags = sceNetNtohl(hdrDisk.formatFlags);
		ret = 0;
	}
	if (ret < 0)
		return ret;

	TrophyJournalDiskRecord jrnDisk;
	TrophyJournalHostRecord jrnHost;
	ret = m_recordFile.ReadRecordRange(handle, m_journalSectionIdx, 0, 0,
					   &jrnDisk, sizeof(jrnDisk));
	if (ret >= 0) {
		unpackJournalRecord(&jrnDisk, &jrnHost);
		ret = 0;
	}
	if (ret < 0)
		return ret;

	if (expectInTxn) {
		if (jrnHost.state == 0)
			return -2141907316; /* 0x8055168C */
	} else {
		if (jrnHost.state != 0)
			return -2141907316;
	}

	ret = accountCache->VerifyMatchesAccount(jrnHost.accountId);
	if (ret < 0)
		return ret;

	m_journal.sequence = jrnHost.sequence;
	m_journal.state = jrnHost.state;
	m_journal.flags = jrnHost.flags;

	if (expectInTxn) {
		void *buf = npTrophyHeapAlloc(workBufSize);
		m_workBuf = buf;
		if (buf == 0)
			return NP_TROPHY_ERR_OUT_OF_MEMORY;
		m_workBufSize = workBufSize;
		m_txnHandle = handle;
	}

	m_formatVersion = hdrHost.formatVersion;
	m_formatFlags = hdrHost.formatFlags;
	return 0;
}

int TrophyJournaledRecordFile::Create(TrophyHandle *handle, const char *path, int flags,
				      SceMode mode, const TrophyRecordSectionSpec *userSections,
				      int userSectionCount,
				      const TrophyJournaledCreateParams *params,
				      SceSize workBufSize)
{
	handle->PushNoCancel();

	int totalSections = userSectionCount + 2;
	TrophyRecordSectionSpec *specs = static_cast<TrophyRecordSectionSpec *>(
		npTrophyHeapAlloc(static_cast<SceSize>(totalSections) *
				  sizeof(TrophyRecordSectionSpec)));
	int ret;
	if (specs == 0) {
		ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
	} else {
		TrophyFormatHeaderRecord hdrInit;
		TrophyJournalDiskRecord jrnInit;
		specs[0].sectionId = 1;
		specs[0].recordSize = sizeof(hdrInit);
		specs[0].sectionKind = 1;
		specs[0].recordCount = 1;
		specs[0].initialRecordBuf = &hdrInit;
		specs[0].initCallback = InitHeaderCallback;
		specs[0].initUserCtx = const_cast<TrophyJournaledCreateParams *>(params);

		specs[1].sectionId = 2;
		specs[1].recordSize = sizeof(jrnInit);
		specs[1].sectionKind = 1;
		specs[1].recordCount = 1;
		specs[1].initialRecordBuf = &jrnInit;
		specs[1].initCallback = InitJournalCallback;
		specs[1].initUserCtx = const_cast<TrophyJournaledCreateParams *>(params);

		ret = 0;
		for (int i = 0; i < userSectionCount; i++) {
			if (userSections[i].sectionId <= 0xFFu) {
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
				break;
			}
			specs[i + 2] = userSections[i];
		}

		if (ret >= 0) {
			ret = m_recordFile.Create(handle, path, flags, mode,
						  specs, totalSections, true);
			if (ret >= 0) {
				TrophyAccountCache *cache = params->accountCache;
				ret = LoadMetadata(handle, cache, true, workBufSize);
				if (ret >= 0) {
					npTrophyHeapFree(specs);
					return 0;
				}
			}
		}
	}

	handle->PopNoCancel();
	if (specs != 0) {
		npTrophyHeapFree(specs);
	}
	return ret;
}

int TrophyJournaledRecordFile::Open(TrophyHandle *handle, const char *path, int flags,
				    SceMode mode, TrophyAccountCache *accountCache)
{
	int ret = m_recordFile.Open(handle, path, flags, mode, true);
	if (ret < 0)
		return ret;

	ret = LoadMetadata(handle, accountCache, false, 0);
	if (ret >= 0)
		return 0;

	if (m_recordFile.IsOpen()) {
		Close();
	}
	return ret;
}

int TrophyJournaledRecordFile::GetFormatInfo(uint32_t *outVersion, uint32_t *outFlags) const
{
	if (!m_recordFile.IsOpen())
		return -2141907317; /* 0x8055168B */
	*outVersion = m_formatVersion;
	*outFlags = m_formatFlags;
	return 0;
}

int TrophyJournaledRecordFile::GetFormatFlags(uint32_t *outFlags) const
{
	if (!m_recordFile.IsOpen())
		return -2141907317; /* 0x8055168B */
	*outFlags = m_formatFlags;
	return 0;
}

TrophyUserIndexFile::TrophyUserIndexFile()
	: TrophyJournaledRecordFile(TROPHY_MAGIC_TRPUSER),
	  m_flagsSection(0),
	  m_summarySection(0),
	  m_entriesSection(0)
{
}

int TrophyUserIndexFile::LoadSections()
{
	uint32_t version = 0;
	uint32_t flags = 0;
	int ret = GetFormatInfo(&version, &flags);
	if (ret < 0)
		return ret;
	if (version != TROPHY_FORMAT_VERSION_V1)
		return -2141907319; /* 0x80551689 */

	ret = m_recordFile.FindSection(0x100, &m_flagsSection);
	if (ret >= 0) {
		ret = m_recordFile.FindSection(0x200, &m_summarySection);
		if (ret >= 0) {
			ret = m_recordFile.FindSection(0x300, &m_entriesSection);
			if (ret >= 0)
				ret = 0;
		}
	}
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyUserIndexFile::Create(TrophyHandle *handle, const char *path, int flags,
				SceMode mode, const TrophyUserIndexCreateParams *params)
{
	TrophyRecordSectionSpec userSpecs[3];
	sceClibMemcpy_safe(userSpecs, kUserIndexSections, sizeof(userSpecs));

	TrophyJournaledCreateParams jparams;
	jparams.initialJournalState = 5;
	jparams.formatVersion = TROPHY_FORMAT_VERSION_V1;
	jparams.formatFlags = params->formatFlags;
	jparams.openPsId = params->openPsId;
	jparams.accountCache = params->accountCache;
	jparams.initialSequence = 0;

	int ret = TrophyJournaledRecordFile::Create(handle, path, flags, mode,
						    userSpecs, 3, &jparams, 1024);
	if (ret < 0)
		return ret;

	ret = LoadSections();
	if (ret >= 0)
		return 0;

	if (IsOpen()) {
		Close();
	}
	return ret;
}

int TrophyUserIndexFile::Open(TrophyHandle *handle, const char *path, int flags,
			      SceMode mode, TrophyAccountCache *accountCache)
{
	int ret = TrophyJournaledRecordFile::Open(handle, path, flags, mode, accountCache);
	if (ret == -2141907324) /* 0x80551684 */
		return NP_TROPHY_ERR_USER_DAT_MISSING;
	if (ret < 0)
		return ret;

	ret = LoadSections();
	if (ret >= 0)
		return 0;

	if (IsOpen()) {
		Close();
	}
	return ret;
}

int TrophyUserIndexFile::SetNeedsRecoveryFlag(TrophyHandle *handle)
{
	TrophyUserIndexFlagsRecord disk;
	TrophyUserIndexFlagsRecord host;
	int ret = ReadRecord(handle, m_flagsSection, 0, 0, &disk, sizeof(disk));
	if (ret >= 0) {
		sceClibMemset(&host, 0, sizeof(host));
		host.flags = sceNetNtohl(disk.flags);
		host.flags |= 1u;
		sceClibMemset(&disk, 0, sizeof(disk));
		disk.flags = sceNetHtonl(host.flags);
		ret = WriteRecord(handle, m_flagsSection, 0, 0, &disk, sizeof(disk));
		if (ret >= 0)
			return 0;
	}
	return ret;
}

int TrophyUserIndexFile::GetNeedsRecoveryFlag(TrophyHandle *handle, bool *outNeedsRecovery)
{
	TrophyUserIndexFlagsRecord disk;
	TrophyUserIndexFlagsRecord host;
	int ret = ReadRecord(handle, m_flagsSection, 0, 0, &disk, sizeof(disk));
	if (ret >= 0) {
		sceClibMemset(&host, 0, sizeof(host));
		host.flags = sceNetNtohl(disk.flags);
		*outNeedsRecovery = (host.flags & 1u) != 0;
		return 0;
	}
	return ret;
}

int TrophyUserIndexFile::ReadSummary(TrophyHandle *handle, TrophyUserIndexSummary *outSummary)
{
	TrophyUserIndexSummaryDisk disk;
	TrophyUserIndexSummaryDisk host;
	int ret = ReadRecord(handle, m_summarySection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	host.lastSyncAttemptSecure = sceNetNtohll(disk.lastSyncAttemptSecure);
	host.lastSyncAttemptLocal = sceNetNtohll(disk.lastSyncAttemptLocal);
	host.lastSyncSuccessSecure = sceNetNtohll(disk.lastSyncSuccessSecure);
	host.lastSyncSuccessLocal = sceNetNtohll(disk.lastSyncSuccessLocal);
	host.totalTitles = sceNetNtohl(disk.totalTitles);
	host.installedTitles = sceNetNtohl(disk.installedTitles);
	host.pendingUploadTitles = sceNetNtohl(disk.pendingUploadTitles);
	host.deferredUploadTitles = sceNetNtohl(disk.deferredUploadTitles);

	outSummary->lastSyncAttemptTick.secureTick.tick = host.lastSyncAttemptSecure;
	outSummary->lastSyncAttemptTick.localTick.tick = host.lastSyncAttemptLocal;
	outSummary->lastSyncSuccessTick.secureTick.tick = host.lastSyncSuccessSecure;
	outSummary->lastSyncSuccessTick.localTick.tick = host.lastSyncSuccessLocal;
	outSummary->totalTitles = host.totalTitles;
	outSummary->installedTitles = host.installedTitles;
	outSummary->pendingUploadTitles = host.pendingUploadTitles;
	outSummary->deferredUploadTitles = host.deferredUploadTitles;
	return 0;
}

int TrophyUserIndexFile::ClearNeedsRecoveryFlag(TrophyHandle *handle)
{
	TrophyUserIndexFlagsRecord disk;
	TrophyUserIndexFlagsRecord host;
	int ret = ReadRecord(handle, m_flagsSection, 0, 0, &disk, sizeof(disk));
	if (ret >= 0) {
		sceClibMemset(&host, 0, sizeof(host));
		host.flags = sceNetNtohl(disk.flags);
		host.flags &= ~1u;
		sceClibMemset(&disk, 0, sizeof(disk));
		disk.flags = sceNetHtonl(host.flags);
		ret = WriteRecord(handle, m_flagsSection, 0, 0, &disk, sizeof(disk));
		if (ret >= 0)
			return 0;
	}
	return ret;
}

int TrophyUserIndexFile::UpdateSyncAttemptTicks(TrophyHandle *handle,
						const SceRtcTick *attemptTick,
						const SceRtcTick *successTick)
{
	if (!InTransaction())
		return -2141907314; /* 0x8055168E */

	TrophyUserIndexSummary summary;
	sceClibMemset(&summary, 0, sizeof(summary));
	int ret = ReadSummary(handle, &summary);
	if (ret < 0)
		return ret;

	summary.lastSyncAttemptTick.secureTick = *attemptTick;
	if (successTick != NULL)
		summary.lastSyncAttemptTick.localTick = *successTick;

	ret = WriteSummary(handle, &summary);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyUserIndexFile::UpdateSyncSuccessTicks(TrophyHandle *handle,
						const SceRtcTick *attemptTick,
						const SceRtcTick *successTick)
{
	if (!InTransaction())
		return -2141907314; /* 0x8055168E */

	TrophyUserIndexSummary summary;
	sceClibMemset(&summary, 0, sizeof(summary));
	int ret = ReadSummary(handle, &summary);
	if (ret < 0)
		return ret;

	summary.lastSyncSuccessTick.secureTick = *attemptTick;
	if (successTick != NULL)
		summary.lastSyncSuccessTick.localTick = *successTick;

	ret = WriteSummary(handle, &summary);
	if (ret < 0)
		return ret;
	return 0;
}

/* =========================================================================
 * Additional helpers for TrophyRecovery & storage Open/AddTitle/GetTitle
 * ========================================================================= */

/* 0x812DF6A0 */
void TrophyTitleDataSnapshot::Clear()
{
	journal.Clear();
	confMeta.Clear();
	sceClibMemset(&summary, 0, sizeof(summary));
	sceClibMemset(&lastUnlockedTick, 0, sizeof(lastUnlockedTick));
	sceClibMemset(&progressRevision, 0, sizeof(progressRevision));
}

__attribute__((noinline)) TrophyConfMeta::TrophyConfMeta()
{
	sourceType = 0;
	confVersion = 0;
	sha1.Clear();
}

void TrophyConfMeta::Clear()
{
	sourceType = 0;
	confVersion = 0;
	sha1.Clear();
}

/* 0x812DB9B2 */
__attribute__((noinline)) void TrophyTransCounts::Clear()
{
	sceClibMemset(this, 0, sizeof(*this));
}

bool TrophyTitleRecord::HasPendingUpload() const
{
	return transCounts.pendingCount != 0;
}

bool TrophyTitleRecord::HasDeferredUploadOnly() const
{
	return transCounts.pendingCount == 0 && transCounts.deferredCount != 0;
}

void TrophyTitleRecord::SetBrokenForCommId(const TrophyCommId *id)
{
	if (id != 0) {
		commId = *id;
	}
	titleSnapshot.journal.MarkDirty();
	transJournal.MarkDirty();
}

__attribute__((noinline)) static bool hasTitleInstalledBit(const TrophyTitleRecord *rec)
{
	return (rec->titleSnapshot.summary.titleFlags & 0x100u) != 0;
}

__attribute__((noinline)) void npTrophyUnpackBitset32(const uint8_t *packed, uint32_t *outMask)
{
	*outMask = 0;
	for (int i = 0; i < 32; i++) {
		if ((packed[i / 8] & (1u << (i % 8))) != 0) {
			*outMask |= (1u << i);
		}
	}
}

__attribute__((noinline)) void npTrophyUnpackBitset128(const uint8_t *packed,
						       NpTrophyFlagArray *outBits)
{
	outBits->flagBits[0] = 0;
	outBits->flagBits[1] = 0;
	outBits->flagBits[2] = 0;
	outBits->flagBits[3] = 0;
	for (int i = 0; i < 128; i++) {
		if ((packed[i / 8] & (1u << (i % 8))) != 0) {
			outBits->flagBits[i >> 5] |= (1u << (i & 31));
		}
	}
}

static inline void unpackBitset32(const uint8_t *packed, uint32_t *outMask)
{
	npTrophyUnpackBitset32(packed, outMask);
}

static inline void unpackBitset128(const uint8_t *packed, NpTrophyFlagArray *outBits)
{
	npTrophyUnpackBitset128(packed, outBits);
}

__attribute__((noinline)) int TrophyJournaledRecordFile::AppendRecord(TrophyHandle *handle,
								      uint32_t sectionIndex,
								      const void *recordBuf,
								      SceSize recordSize,
								      uint32_t *outRecordIndex)
{
	if (m_txnHandle == NULL)
		return NP_TROPHY_ERR_TXN_NOT_OPEN;
	int ret = m_recordFile.AppendRecord(handle, sectionIndex, recordBuf, recordSize,
					    outRecordIndex);
	if (ret < 0)
		return ret;
	return 0;
}

__attribute__((noinline)) int TrophyJournaledRecordFile::MoveRecord(TrophyHandle *handle,
								    uint32_t sectionIndex,
								    uint32_t fromIndex,
								    uint32_t toIndex)
{
	if (m_txnHandle == NULL)
		return NP_TROPHY_ERR_TXN_NOT_OPEN;
	int ret = m_recordFile.MoveRecord(handle, sectionIndex, fromIndex, toIndex,
					  m_workBuf, m_workBufSize);
	if (ret < 0)
		return ret;
	return 0;
}

__attribute__((noinline)) int TrophyJournaledRecordFile::ReadCommitTicks(TrophyHandle *handle,
									 TrophyDualTick *outTicks)
{
	TrophyJournalDiskRecord disk;
	int ret = m_recordFile.ReadRecordRange(handle, m_journalSectionIdx, 0, 0,
					       &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	TrophyJournalHostRecord host;
	unpackJournalRecord(&disk, &host);
	outTicks->secureTick.tick = host.commitSecureTick;
	outTicks->localTick.tick = host.commitLocalTick;
	return 0;
}

int TrophyJournaledRecordFile::GetJournalState(TrophyJournalState *outState) const
{
	if (!m_recordFile.IsOpen())
		return -2141907317; /* 0x8055168B */
	outState->state = m_journal.state;
	outState->flags = m_journal.flags;
	outState->sequence = m_journal.sequence;
	return 0;
}

/* On-disk 320-byte (0x140) TRPTRANS.DAT section 0x100 header */
struct TrophyTransHeaderDisk {
	char commIdStr[16];			/* +0x00 */
	uint32_t capacity;			/* +0x10 */
	uint32_t totalCount;			/* +0x14 */
	uint32_t syncedCount;			/* +0x18 */
	uint32_t deferredCount;			/* +0x1C */
	uint8_t serverTag[256];			/* +0x20 */
	uint8_t reserved[32];			/* +0x120 */
};

int TrophyTransDataFile::LoadSectionsAndVerifyCommId(TrophyHandle *handle,
						     const TrophyCommId *expectedCommId)
{
	uint32_t version = 0;
	uint32_t flags = 0;
	int ret = GetFormatInfo(&version, &flags);
	if (ret < 0)
		return ret;
	if (version != TROPHY_FORMAT_VERSION_V1 && version != TROPHY_FORMAT_VERSION_V1_1)
		return -2141907319; /* 0x80551689 */

	ret = m_recordFile.FindSection(0x100, &m_headerSection);
	if (ret < 0)
		return ret;
	ret = m_recordFile.FindSection(0x200, &m_slotsSection);
	if (ret < 0)
		return ret;

	TrophyTransHeaderDisk disk;
	TrophyTransHeaderDisk host;
	ret = ReadRecord(handle, m_headerSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	host.capacity = sceNetNtohl(disk.capacity);
	host.totalCount = sceNetNtohl(disk.totalCount);
	host.syncedCount = sceNetNtohl(disk.syncedCount);
	host.deferredCount = sceNetNtohl(disk.deferredCount);
	sceClibMemcpy_safe(host.serverTag, disk.serverTag, 0x100u);

	TrophyCommId fileCommId;
	ret = parseCommIdField(host.commIdStr, &fileCommId);
	if (ret < 0)
		return ret;
	if (!expectedCommId->Equals(fileCommId))
		return NP_TROPHY_ERR_COMM_ID_MISMATCH;

	m_capacity = host.capacity;
	return 0;
}

int TrophyTransDataFile::Open(TrophyHandle *handle, const char *path, int flags, SceMode mode,
			      TrophyAccountCache *accountCache, const TrophyCommId *expectedCommId)
{
	int ret = TrophyJournaledRecordFile::Open(handle, path, flags, mode, accountCache);
	if (ret == -2141907324) /* 0x80551684 */
		return NP_TROPHY_ERR_TRANS_DAT_MISSING;
	if (ret < 0)
		return ret;

	ret = LoadSectionsAndVerifyCommId(handle, expectedCommId);
	if (ret >= 0)
		return 0;

	if (IsOpen()) {
		Close();
	}
	return ret;
}

int TrophyTransDataFile::GetJournal(TrophyHandle *handle, TrophyJournalState *outJournal) const
{
	(void)handle;
	int ret = GetJournalState(outJournal);
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyTransDataFile::GetCounts(TrophyHandle *handle, TrophyTransCounts *outCounts)
{
	TrophyTransHeaderDisk disk;
	TrophyTransHeaderDisk host;
	int ret = ReadRecord(handle, m_headerSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	host.capacity = sceNetNtohl(disk.capacity);
	host.totalCount = sceNetNtohl(disk.totalCount);
	host.syncedCount = sceNetNtohl(disk.syncedCount);
	host.deferredCount = sceNetNtohl(disk.deferredCount);
	sceClibMemcpy_safe(host.serverTag, disk.serverTag, 0x100u);

	outCounts->pendingCount = host.totalCount - host.syncedCount - host.deferredCount;
	outCounts->deferredCount = host.deferredCount;
	return 0;
}

/* On-disk 80-byte (0x50) TRPTITLE.DAT section 0x100 conf meta */
struct TrophyConfMetaDisk {
	uint32_t sourceType;			/* +0x00 */
	uint32_t formatReserve;			/* +0x04 */
	uint8_t headerReserve[8];		/* +0x08 */
	uint32_t confVersion;			/* +0x10 */
	uint8_t sha1[20];			/* +0x14 */
	uint8_t trailingReserve[44];		/* +0x28 */
};

/* On-disk 288-byte (0x120) TRPTITLE.DAT section 0x300 title meta */
struct TrophyTitleMetaDisk {
	char commIdStr[16];			/* +0x00 */
	uint64_t trophySetVersion;		/* +0x10 */
	uint32_t versionReserve;		/* +0x18 */
	uint32_t numTrophies;			/* +0x1C */
	uint32_t titleFlags;			/* +0x20 */
	uint8_t flagsReserve[4];		/* +0x24 */
	uint8_t hiddenMask[32];			/* +0x28 */
	uint8_t allMask[32];			/* +0x48 */
	uint8_t platinumMask[32];		/* +0x68 */
	uint8_t goldMask[32];			/* +0x88 */
	uint8_t silverMask[32];			/* +0xA8 */
	uint8_t bronzeMask[32];			/* +0xC8 */
	uint8_t groupMask[16];			/* +0xE8 */
	uint8_t trailingReserve[40];		/* +0xF8 */
};

/* On-disk 160-byte (0xA0) TRPTITLE.DAT section 0x600 title progress */
struct TrophyTitleProgressDisk {
	uint64_t progressRevision;		/* +0x00 */
	uint64_t revisionReserve;		/* +0x08 */
	uint64_t lastCommitSecure;		/* +0x10 */
	uint64_t lastCommitLocal;		/* +0x18 */
	uint64_t installedSecure;		/* +0x20 */
	uint64_t installedLocal;		/* +0x28 */
	uint64_t lastModifiedSecure;		/* +0x30 */
	uint64_t lastModifiedLocal;		/* +0x38 */
	uint64_t lastUnlockedSecure;		/* +0x40 */
	uint64_t lastUnlockedLocal;		/* +0x48 */
	uint64_t lastSyncedSecure;		/* +0x50 */
	uint32_t flags;				/* +0x58 */
	uint32_t flagsReserve;			/* +0x5C */
	uint8_t unlockedMask[32];		/* +0x60 */
	uint8_t trailingReserve[32];		/* +0x80 */
};

int TrophyTitleDataFile::LoadSectionIndices()
{
	int ret = m_recordFile.FindSection(0x100, &m_confMetaSection);
	if (ret < 0)
		return ret;
	ret = m_recordFile.FindSection(0x200, &m_titleIdSection);
	if (ret < 0)
		return ret;
	ret = m_recordFile.FindSection(0x300, &m_titleMetaSection);
	if (ret < 0)
		return ret;
	ret = m_recordFile.FindSection(0x400, &m_groupMetaSection);
	if (ret < 0)
		return ret;
	ret = m_recordFile.FindSection(0x500, &m_trophyMetaSection);
	if (ret < 0)
		return ret;
	ret = m_recordFile.FindSection(0x600, &m_progressSection);
	if (ret < 0)
		return ret;
	ret = m_recordFile.FindSection(0x700, &m_groupProgressSection);
	if (ret < 0)
		return ret;
	ret = m_recordFile.FindSection(0x800, &m_trophyUnlockSection);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTitleDataFile::ReadTitleStaticMeta(TrophyHandle *handle,
					     TrophyTitleStaticMeta *outMeta)
{
	TrophyTitleMetaDisk disk;
	TrophyTitleMetaDisk host;
	int ret = ReadRecord(handle, m_titleMetaSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	host.trophySetVersion = sceNetNtohll(disk.trophySetVersion);
	host.versionReserve = sceNetNtohl(disk.versionReserve);
	host.numTrophies = sceNetNtohl(disk.numTrophies);
	host.titleFlags = sceNetNtohl(disk.titleFlags);
	sceClibMemcpy_safe(host.hiddenMask, disk.hiddenMask, sizeof(host.hiddenMask));
	sceClibMemcpy_safe(host.allMask, disk.allMask, sizeof(host.allMask));
	sceClibMemcpy_safe(host.platinumMask, disk.platinumMask, sizeof(host.platinumMask));
	sceClibMemcpy_safe(host.goldMask, disk.goldMask, sizeof(host.goldMask));
	sceClibMemcpy_safe(host.silverMask, disk.silverMask, sizeof(host.silverMask));
	sceClibMemcpy_safe(host.bronzeMask, disk.bronzeMask, sizeof(host.bronzeMask));
	sceClibMemcpy_safe(host.groupMask, disk.groupMask, sizeof(host.groupMask));

	sceClibMemset(outMeta, 0, sizeof(*outMeta));
	ret = parseCommIdField(host.commIdStr, &outMeta->commId);
	if (ret < 0)
		return ret;

	uint32_t groupCount = 0;
	ret = m_recordFile.GetRecordCount(m_groupProgressSection, &groupCount);
	if (ret < 0)
		return ret;
	outMeta->hasGroups = (groupCount != 0) ? 1 : 0;

	outMeta->numTrophies = host.numTrophies;
	uint32_t flags = 0;
	if ((host.titleFlags & 1u) != 0)
		flags |= 1u;
	if ((host.titleFlags & 2u) != 0)
		flags |= 2u;
	if ((host.titleFlags & 0x10u) != 0)
		flags |= 0x10u;
	if ((host.titleFlags & 0x20u) != 0)
		flags |= 0x20u;
	if ((host.titleFlags & 0x100u) != 0)
		flags |= 0x100u;
	if ((host.titleFlags & 0x200u) != 0)
		flags |= 0x200u;
	outMeta->titleFlags = flags;

	unpackBitset32(host.groupMask, &outMeta->groupMask);
	unpackBitset128(host.allMask, &outMeta->allMask);
	unpackBitset128(host.hiddenMask, &outMeta->hiddenMask);
	unpackBitset128(host.platinumMask, &outMeta->platinumMask);
	unpackBitset128(host.goldMask, &outMeta->goldMask);
	unpackBitset128(host.silverMask, &outMeta->silverMask);
	unpackBitset128(host.bronzeMask, &outMeta->bronzeMask);
	return 0;
}

int TrophyTitleDataFile::LoadSections(TrophyHandle *handle,
				      const TrophyCommId *expectedCommId,
				      TrophyTitleStaticMeta *outMeta)
{
	uint32_t version = 0;
	uint32_t flags = 0;
	int ret = GetFormatInfo(&version, &flags);
	if (ret < 0)
		return ret;
	if (version != TROPHY_FORMAT_VERSION_V1)
		return -2141907319; /* 0x80551689 */

	ret = LoadSectionIndices();
	if (ret < 0)
		return ret;

	TrophyTitleStaticMeta meta;
	ret = ReadTitleStaticMeta(handle, &meta);
	if (ret < 0)
		return ret;
	if (!expectedCommId->Equals(meta.commId))
		return NP_TROPHY_ERR_COMM_ID_MISMATCH;

	if (outMeta != 0) {
		*outMeta = meta;
	}
	return 0;
}

int TrophyTitleDataFile::ReadSummaryMeta(TrophyHandle *handle,
					 TrophyTitleSummaryMeta *outSummary)
{
	TrophyTitleMetaDisk disk;
	TrophyTitleMetaDisk host;
	int ret = ReadRecord(handle, m_titleMetaSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	host.trophySetVersion = sceNetNtohll(disk.trophySetVersion);
	host.versionReserve = sceNetNtohl(disk.versionReserve);
	host.numTrophies = sceNetNtohl(disk.numTrophies);
	host.titleFlags = sceNetNtohl(disk.titleFlags);

	outSummary->numTrophies = host.numTrophies;
	outSummary->trophySetVersion = host.trophySetVersion;
	uint32_t flags = 0;
	if ((host.titleFlags & 1u) != 0)
		flags |= 1u;
	if ((host.titleFlags & 2u) != 0)
		flags |= 2u;
	if ((host.titleFlags & 0x10u) != 0)
		flags |= 0x10u;
	if ((host.titleFlags & 0x20u) != 0)
		flags |= 0x20u;
	if ((host.titleFlags & 0x100u) != 0)
		flags |= 0x100u;
	if ((host.titleFlags & 0x200u) != 0)
		flags |= 0x200u;
	outSummary->titleFlags = flags;
	return 0;
}

int TrophyTitleDataFile::ReadProgressTicksAndRevision(TrophyHandle *handle,
						      TrophyDualTick *outLastUnlocked,
						      uint64_t *outRevision)
{
	TrophyTitleProgressDisk disk;
	TrophyTitleProgressDisk host;
	int ret = ReadRecord(handle, m_progressSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	host.progressRevision = sceNetNtohll(disk.progressRevision);
	host.lastCommitSecure = sceNetNtohll(disk.lastCommitSecure);
	host.lastCommitLocal = sceNetNtohll(disk.lastCommitLocal);
	host.installedSecure = sceNetNtohll(disk.installedSecure);
	host.installedLocal = sceNetNtohll(disk.installedLocal);
	host.lastModifiedSecure = sceNetNtohll(disk.lastModifiedSecure);
	host.lastModifiedLocal = sceNetNtohll(disk.lastModifiedLocal);
	host.lastUnlockedSecure = sceNetNtohll(disk.lastUnlockedSecure);
	host.lastUnlockedLocal = sceNetNtohll(disk.lastUnlockedLocal);
	host.lastSyncedSecure = sceNetNtohll(disk.lastSyncedSecure);
	host.flags = sceNetNtohl(disk.flags);

	if (outLastUnlocked != 0) {
		uint64_t sec = host.installedSecure;
		if (sec < host.lastModifiedSecure)
			sec = host.lastModifiedSecure;
		if (sec == 0)
			sec = host.lastUnlockedSecure;

		uint64_t loc = host.installedLocal;
		if (loc < host.lastModifiedLocal)
			loc = host.lastModifiedLocal;
		if (loc == 0)
			loc = host.lastSyncedSecure;

		outLastUnlocked->secureTick.tick = sec;
		outLastUnlocked->localTick.tick = loc;
	}
	if (outRevision != 0) {
		*outRevision = host.progressRevision;
	}
	return 0;
}

int TrophyTitleDataFile::ReadTitleProgress(TrophyHandle *handle,
					   TrophyTitleProgressSnapshot *outProgress)
{
	int ret = ReadCommitTicks(handle, &outProgress->lastCommitTick);
	if (ret < 0)
		return ret;
	TrophyTitleProgressDisk disk;
	TrophyTitleProgressDisk host;
	ret = ReadRecord(handle, m_progressSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	host.progressRevision = sceNetNtohll(disk.progressRevision);
	host.lastCommitSecure = sceNetNtohll(disk.lastCommitSecure);
	host.lastCommitLocal = sceNetNtohll(disk.lastCommitLocal);
	host.installedSecure = sceNetNtohll(disk.installedSecure);
	host.installedLocal = sceNetNtohll(disk.installedLocal);
	host.lastModifiedSecure = sceNetNtohll(disk.lastModifiedSecure);
	host.lastModifiedLocal = sceNetNtohll(disk.lastModifiedLocal);
	host.lastUnlockedSecure = sceNetNtohll(disk.lastUnlockedSecure);
	host.lastUnlockedLocal = sceNetNtohll(disk.lastUnlockedLocal);
	host.lastSyncedSecure = sceNetNtohll(disk.lastSyncedSecure);
	host.flags = sceNetNtohl(disk.flags);
	sceClibMemcpy_safe(host.unlockedMask, disk.unlockedMask, sizeof(host.unlockedMask));

	outProgress->installedTick.secureTick.tick = host.lastCommitSecure;
	outProgress->installedTick.localTick.tick = host.lastCommitLocal;
	outProgress->lastModifiedTick.secureTick.tick = host.installedSecure;
	outProgress->lastModifiedTick.localTick.tick = host.installedLocal;
	outProgress->lastUnlockedTick.secureTick.tick = host.lastModifiedSecure;
	outProgress->lastUnlockedTick.localTick.tick = host.lastModifiedLocal;
	outProgress->lastSyncedTick.secureTick.tick = host.lastUnlockedSecure;
	outProgress->lastSyncedTick.localTick.tick = host.lastUnlockedLocal;
	outProgress->serverTimestamp = host.lastSyncedSecure;

	uint64_t dispSec = host.installedSecure;
	if (dispSec < host.lastModifiedSecure)
		dispSec = host.lastModifiedSecure;
	if (dispSec == 0)
		dispSec = host.lastUnlockedSecure;

	uint64_t dispLoc = host.installedLocal;
	if (dispLoc < host.lastModifiedLocal)
		dispLoc = host.lastModifiedLocal;
	if (dispLoc == 0)
		dispLoc = host.lastUnlockedLocal;

	outProgress->displayUpdatedTick.secureTick.tick = dispSec;
	outProgress->displayUpdatedTick.localTick.tick = dispLoc;
	unpackBitset128(host.unlockedMask, &outProgress->unlockedMask);
	return 0;
}

int TrophyTitleDataFile::ReadSnapshot(TrophyHandle *handle,
				      TrophyTitleDataSnapshot *outSnapshot)
{
	int ret = GetJournalState(&outSnapshot->journal);
	if (ret < 0)
		return ret;

	TrophyConfMetaDisk disk;
	TrophyConfMetaDisk host;
	ret = ReadRecord(handle, m_confMetaSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	host.sourceType = sceNetNtohl(disk.sourceType);
	host.confVersion = sceNetNtohl(disk.confVersion);
	sceClibMemcpy_safe(host.sha1, disk.sha1, 20u);

	outSnapshot->confMeta.sourceType = host.sourceType;
	outSnapshot->confMeta.confVersion = host.confVersion;
	ret = outSnapshot->confMeta.sha1.Set(host.sha1, 20u);
	if (ret < 0)
		return ret;

	ret = ReadSummaryMeta(handle, &outSnapshot->summary);
	if (ret < 0)
		return ret;

	ret = ReadProgressTicksAndRevision(handle, &outSnapshot->lastUnlockedTick,
					   &outSnapshot->progressRevision);
	if (ret < 0)
		return ret;

	return 0;
}

int TrophyTitleDataFile::Open(TrophyHandle *handle, const char *path, int flags, SceMode mode,
			      TrophyAccountCache *accountCache,
			      const TrophyCommId *expectedCommId,
			      TrophyTitleStaticMeta *outMeta)
{
	int ret = TrophyJournaledRecordFile::Open(handle, path, flags, mode, accountCache);
	if (ret == -2141907324) /* 0x80551684 */
		return NP_TROPHY_ERR_TITLE_DAT_MISSING;
	if (ret < 0)
		return ret;

	ret = LoadSections(handle, expectedCommId, outMeta);
	if (ret >= 0)
		return 0;

	if (IsOpen()) {
		Close();
	}
	return ret;
}

/* On-disk 224-byte (0xE0) TRPUSER.DAT section 0x300 title record */
struct TrophyUserIndexEntryDisk {
	char commIdStr[16];			/* +0x00 */
	uint32_t inUse;				/* +0x10 */
	uint8_t inUseReserve[12];		/* +0x14 */
	uint32_t confSourceType;		/* +0x20 */
	uint8_t confSourceReserve[12];		/* +0x24 */
	uint8_t confSha1[20];			/* +0x30 */
	uint32_t confVersion;			/* +0x44 */
	uint8_t confVersionReserve[8];		/* +0x48 */
	uint32_t titleNumTrophies;		/* +0x50 */
	uint32_t titleFlags;			/* +0x54 */
	uint8_t titleFlagsReserve[8];		/* +0x58 */
	uint64_t trophySetVersion;		/* +0x60 */
	uint32_t titleJournalState;		/* +0x70 */
	uint32_t titleJournalFlags;		/* +0x74 */
	uint64_t titleJournalSeq;		/* +0x78 */
	uint64_t progressRevision;		/* +0x80 */
	uint8_t revisionReserve[8];		/* +0x88 */
	uint64_t lastUnlockedSecure;		/* +0x90 */
	uint64_t lastUnlockedLocal;		/* +0x98 */
	uint32_t transJournalState;		/* +0xA0 */
	uint32_t transJournalFlags;		/* +0xA4 */
	uint64_t transJournalSeq;		/* +0xA8 */
	uint32_t transPendingCount;		/* +0xB0 */
	uint32_t transDeferredCount;		/* +0xB4 */
	uint8_t trailingReserve[40];		/* +0xB8 */
};

static void packUserIndexEntry(const TrophyUserIndexEntryDisk *src,
			       TrophyUserIndexEntryDisk *dst)
{
	sceClibMemset(dst, 0, sizeof(*dst));
	sceClibMemcpy_safe(dst->commIdStr, src->commIdStr, sizeof(dst->commIdStr));
	dst->inUse = sceNetHtonl(src->inUse);
	dst->confSourceType = sceNetHtonl(src->confSourceType);
	sceClibMemcpy_safe(dst->confSha1, src->confSha1, 20u);
	dst->confVersion = sceNetHtonl(src->confVersion);
	dst->titleNumTrophies = sceNetHtonl(src->titleNumTrophies);
	dst->titleFlags = sceNetHtonl(src->titleFlags);
	dst->trophySetVersion = sceNetHtonll(src->trophySetVersion);
	dst->titleJournalState = sceNetHtonl(src->titleJournalState);
	dst->titleJournalFlags = sceNetHtonl(src->titleJournalFlags);
	dst->titleJournalSeq = sceNetHtonll(src->titleJournalSeq);
	dst->progressRevision = sceNetHtonll(src->progressRevision);
	dst->lastUnlockedSecure = sceNetHtonll(src->lastUnlockedSecure);
	dst->lastUnlockedLocal = sceNetHtonll(src->lastUnlockedLocal);
	dst->transJournalState = sceNetHtonl(src->transJournalState);
	dst->transJournalFlags = sceNetHtonl(src->transJournalFlags);
	dst->transJournalSeq = sceNetHtonll(src->transJournalSeq);
	dst->transPendingCount = sceNetHtonl(src->transPendingCount);
	dst->transDeferredCount = sceNetHtonl(src->transDeferredCount);
}

static inline __attribute__((always_inline)) int unpackEntryToRecord(int slotIndex, const TrophyUserIndexEntryDisk *host,
			       TrophyTitleRecord *outRecord)
{
	outRecord->Clear();
	outRecord->slotIndex = slotIndex;
	int ret = parseCommIdField(host->commIdStr, &outRecord->commId);
	if (ret < 0)
		return ret;
	outRecord->titleSnapshot.confMeta.sourceType = host->confSourceType;
	ret = outRecord->titleSnapshot.confMeta.sha1.Set(host->confSha1, 20u);
	if (ret < 0)
		return ret;
	outRecord->titleSnapshot.confMeta.confVersion = host->confVersion;
	outRecord->titleSnapshot.summary.numTrophies = host->titleNumTrophies;
	outRecord->titleSnapshot.summary.titleFlags = host->titleFlags;
	outRecord->titleSnapshot.summary.trophySetVersion = host->trophySetVersion;
	outRecord->titleSnapshot.journal.state = host->titleJournalState;
	outRecord->titleSnapshot.journal.flags = host->titleJournalFlags;
	outRecord->titleSnapshot.journal.sequence = host->titleJournalSeq;
	outRecord->titleSnapshot.progressRevision = host->progressRevision;
	outRecord->titleSnapshot.lastUnlockedTick.secureTick.tick = host->lastUnlockedSecure;
	outRecord->titleSnapshot.lastUnlockedTick.localTick.tick = host->lastUnlockedLocal;
	outRecord->transJournal.state = host->transJournalState;
	outRecord->transJournal.flags = host->transJournalFlags;
	outRecord->transJournal.sequence = host->transJournalSeq;
	outRecord->transCounts.pendingCount = host->transPendingCount;
	outRecord->transCounts.deferredCount = host->transDeferredCount;
	return 0;
}

int TrophyUserIndexFile::ReadEntryRaw(TrophyHandle *handle, uint32_t slotIndex,
				      void *outHostEntry)
{
	TrophyUserIndexEntryDisk disk;
	TrophyUserIndexEntryDisk *dst = static_cast<TrophyUserIndexEntryDisk *>(outHostEntry);
	int ret = ReadRecord(handle, m_entriesSection, slotIndex, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(dst, 0, sizeof(*dst));
	sceClibMemcpy_safe(dst->commIdStr, disk.commIdStr, sizeof(dst->commIdStr));
	dst->inUse = sceNetNtohl(disk.inUse);
	dst->confSourceType = sceNetNtohl(disk.confSourceType);
	sceClibMemcpy_safe(dst->confSha1, disk.confSha1, 20u);
	dst->confVersion = sceNetNtohl(disk.confVersion);
	dst->titleNumTrophies = sceNetNtohl(disk.titleNumTrophies);
	dst->titleFlags = sceNetNtohl(disk.titleFlags);
	dst->trophySetVersion = sceNetNtohll(disk.trophySetVersion);
	dst->titleJournalState = sceNetNtohl(disk.titleJournalState);
	dst->titleJournalFlags = sceNetNtohl(disk.titleJournalFlags);
	dst->titleJournalSeq = sceNetNtohll(disk.titleJournalSeq);
	dst->progressRevision = sceNetNtohll(disk.progressRevision);
	dst->lastUnlockedSecure = sceNetNtohll(disk.lastUnlockedSecure);
	dst->lastUnlockedLocal = sceNetNtohll(disk.lastUnlockedLocal);
	dst->transJournalState = sceNetNtohl(disk.transJournalState);
	dst->transJournalFlags = sceNetNtohl(disk.transJournalFlags);
	dst->transJournalSeq = sceNetNtohll(disk.transJournalSeq);
	dst->transPendingCount = sceNetNtohl(disk.transPendingCount);
	dst->transDeferredCount = sceNetNtohl(disk.transDeferredCount);
	return 0;
}

int TrophyUserIndexFile::WriteSummary(TrophyHandle *handle,
				      const TrophyUserIndexSummary *summary)
{
	TrophyUserIndexSummary cur;
	int ret = ReadSummary(handle, &cur);
	if (ret < 0)
		return ret;

	if (cur.lastSyncAttemptTick.secureTick.tick == summary->lastSyncAttemptTick.secureTick.tick &&
	    cur.lastSyncAttemptTick.localTick.tick == summary->lastSyncAttemptTick.localTick.tick &&
	    cur.lastSyncSuccessTick.secureTick.tick == summary->lastSyncSuccessTick.secureTick.tick &&
	    cur.lastSyncSuccessTick.localTick.tick == summary->lastSyncSuccessTick.localTick.tick &&
	    cur.totalTitles == summary->totalTitles &&
	    cur.installedTitles == summary->installedTitles &&
	    cur.pendingUploadTitles == summary->pendingUploadTitles &&
	    cur.deferredUploadTitles == summary->deferredUploadTitles) {
		return 0;
	}

	TrophyUserIndexSummaryDisk disk;
	sceClibMemset(&disk, 0, sizeof(disk));
	disk.lastSyncAttemptSecure = sceNetHtonll(summary->lastSyncAttemptTick.secureTick.tick);
	disk.lastSyncAttemptLocal = sceNetHtonll(summary->lastSyncAttemptTick.localTick.tick);
	disk.lastSyncSuccessSecure = sceNetHtonll(summary->lastSyncSuccessTick.secureTick.tick);
	disk.lastSyncSuccessLocal = sceNetHtonll(summary->lastSyncSuccessTick.localTick.tick);
	disk.totalTitles = sceNetHtonl(summary->totalTitles);
	disk.installedTitles = sceNetHtonl(summary->installedTitles);
	disk.pendingUploadTitles = sceNetHtonl(summary->pendingUploadTitles);
	disk.deferredUploadTitles = sceNetHtonl(summary->deferredUploadTitles);

	return WriteRecord(handle, m_summarySection, 0, 0, &disk, sizeof(disk));
}

int TrophyUserIndexFile::FindTitle(TrophyHandle *handle, const TrophyCommId *commId,
				   int *outSlotIndex, TrophyTitleRecord *outRecord)
{
	uint32_t count = 0;
	int ret = m_recordFile.GetRecordCount(m_entriesSection, &count);
	if (ret < 0)
		return ret;

	for (uint32_t i = 0; i < count; i++) {
		TrophyUserIndexEntryDisk host;
		ret = ReadEntryRaw(handle, i, &host);
		if (ret < 0)
			return ret;
		if (host.inUse == 1 && commId->EqualsString(host.commIdStr)) {
			*outSlotIndex = static_cast<int>(i);
			if (outRecord != 0) {
				ret = unpackEntryToRecord(static_cast<int>(i), &host, outRecord);
				if (ret < 0)
					return ret;
			}
			return 0;
		}
	}

	*outSlotIndex = -1;
	if (outRecord != 0) {
		outRecord->Clear();
	}
	return 0;
}

int TrophyUserIndexFile::ReadTitleAt(TrophyHandle *handle, uint32_t slotIndex,
				     TrophyTitleRecord *outRecord)
{
	TrophyUserIndexEntryDisk host;
	int ret = ReadEntryRaw(handle, slotIndex, &host);
	if (ret < 0)
		return ret;
	if (host.inUse != 1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	return unpackEntryToRecord(static_cast<int>(slotIndex), &host, outRecord);
}

int TrophyUserIndexFile::FindNextTitle(TrophyHandle *handle, uint32_t startIndex,
				       uint32_t *outFoundIndex, TrophyTitleRecord *outRecord)
{
	if (startIndex == 0xFFFFFFFFu)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	uint32_t count = 0;
	int ret = m_recordFile.GetRecordCount(m_entriesSection, &count);
	if (ret < 0)
		return ret;

	for (uint32_t i = startIndex; i < count; i++) {
		TrophyUserIndexEntryDisk host;
		ret = ReadEntryRaw(handle, i, &host);
		if (ret < 0)
			return ret;
		if (host.inUse == 1) {
			ret = unpackEntryToRecord(static_cast<int>(i), &host, outRecord);
			if (ret < 0)
				return ret;
			*outFoundIndex = i;
			return 0;
		}
	}

	*outFoundIndex = 0xFFFFFFFFu;
	outRecord->Clear();
	return 0;
}

int TrophyUserIndexFile::AddTitle(TrophyHandle *handle, TrophyTitleRecord *ioRecord)
{
	if (!InTransaction())
		return NP_TROPHY_ERR_TXN_NOT_OPEN;
	if (ioRecord->slotIndex != -1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	if (ioRecord->commId.IsEmpty())
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	int foundSlot = -1;
	int ret = FindTitle(handle, &ioRecord->commId, &foundSlot, 0);
	if (ret < 0)
		return ret;
	if (foundSlot != -1)
		return NP_TROPHY_ERR_TITLE_ALREADY_EXISTS;

	uint32_t count = 0;
	ret = m_recordFile.GetRecordCount(m_entriesSection, &count);
	if (ret < 0)
		return ret;

	foundSlot = -1;
	for (uint32_t i = 0; i < count; i++) {
		TrophyUserIndexEntryDisk host;
		ret = ReadEntryRaw(handle, i, &host);
		if (ret < 0)
			return ret;
		if (host.inUse == 0) {
			foundSlot = static_cast<int>(i);
		}
	}
	foundSlot = -1;

	TrophyUserIndexEntryDisk host;
	sceClibMemset(&host, 0, sizeof(host));
	ret = ioRecord->commId.FormatToString(host.commIdStr, sizeof(host.commIdStr));
	if (ret < 0)
		return ret;
	host.inUse = 1;
	host.confSourceType = ioRecord->titleSnapshot.confMeta.sourceType;
	ret = ioRecord->titleSnapshot.confMeta.sha1.CopyTo(host.confSha1, 20u);
	if (ret < 0)
		return ret;
	host.confVersion = ioRecord->titleSnapshot.confMeta.confVersion;
	host.titleNumTrophies = ioRecord->titleSnapshot.summary.numTrophies;
	host.titleFlags = ioRecord->titleSnapshot.summary.titleFlags;
	host.trophySetVersion = ioRecord->titleSnapshot.summary.trophySetVersion;
	host.titleJournalState = ioRecord->titleSnapshot.journal.state;
	host.titleJournalFlags = ioRecord->titleSnapshot.journal.flags;
	host.titleJournalSeq = ioRecord->titleSnapshot.journal.sequence;
	host.progressRevision = ioRecord->titleSnapshot.progressRevision;
	host.lastUnlockedSecure = ioRecord->titleSnapshot.lastUnlockedTick.secureTick.tick;
	host.lastUnlockedLocal = ioRecord->titleSnapshot.lastUnlockedTick.localTick.tick;
	host.transJournalState = ioRecord->transJournal.state;
	host.transJournalFlags = ioRecord->transJournal.flags;
	host.transJournalSeq = ioRecord->transJournal.sequence;
	host.transPendingCount = ioRecord->transCounts.pendingCount;
	host.transDeferredCount = ioRecord->transCounts.deferredCount;

	TrophyUserIndexEntryDisk disk;
	packUserIndexEntry(&host, &disk);
	uint32_t newSlot = 0;
	ret = AppendRecord(handle, m_entriesSection, &disk, sizeof(disk), &newSlot);
	if (ret < 0)
		return ret;

	TrophyUserIndexSummary summary;
	sceClibMemset(&summary, 0, sizeof(summary));
	ret = ReadSummary(handle, &summary);
	if (ret < 0)
		return ret;

	summary.totalTitles++;
	if (ioRecord->HasPendingUpload())
		summary.pendingUploadTitles++;
	if (ioRecord->HasDeferredUploadOnly())
		summary.deferredUploadTitles++;
	if (hasTitleInstalledBit(ioRecord))
		summary.installedTitles++;

	ret = WriteSummary(handle, &summary);
	if (ret < 0)
		return ret;

	ioRecord->slotIndex = static_cast<int>(newSlot);
	return 0;
}

int TrophyUserIndexFile::RemoveTitle(TrophyHandle *handle, const TrophyCommId *commId,
				     int *outRemovedSlot)
{
	if (!InTransaction())
		return NP_TROPHY_ERR_TXN_NOT_OPEN;

	TrophyTitleRecord rec;
	rec.Clear();
	int slot = -1;
	int ret = FindTitle(handle, commId, &slot, &rec);
	if (ret < 0)
		return ret;
	if (slot == -1) {
		if (outRemovedSlot != 0)
			*outRemovedSlot = -1;
		return 0;
	}

	TrophyUserIndexSummary summary;
	sceClibMemset(&summary, 0, sizeof(summary));
	ret = ReadSummary(handle, &summary);
	if (ret < 0)
		return ret;

	summary.totalTitles--;
	if (rec.HasPendingUpload())
		summary.pendingUploadTitles--;
	if (rec.HasDeferredUploadOnly())
		summary.deferredUploadTitles--;
	if (hasTitleInstalledBit(&rec))
		summary.installedTitles--;

	TrophyUserIndexEntryDisk emptyHost;
	TrophyUserIndexEntryDisk emptyDisk;
	sceClibMemset(&emptyHost, 0, sizeof(emptyHost));
	emptyHost.inUse = 0;
	packUserIndexEntry(&emptyHost, &emptyDisk);

	ret = WriteRecord(handle, m_entriesSection, static_cast<uint32_t>(slot), 0,
			  &emptyDisk, sizeof(emptyDisk));
	if (ret < 0)
		return ret;

	ret = WriteSummary(handle, &summary);
	if (ret < 0)
		return ret;

	if (outRemovedSlot != 0)
		*outRemovedSlot = slot;
	return 0;
}

int TrophyUserIndexFile::FindOldestOrBrokenTitle(TrophyHandle *handle,
						 TrophyTitleRecord *outRecord)
{
	uint32_t idx = 0;
	int bestSlot = -1;
	uint64_t bestSec = 0;
	uint64_t bestLoc = 0;
	uint32_t foundIdx = 0;
	TrophyTitleRecord rec;

	for (;;) {
		int ret = FindNextTitle(handle, idx, &foundIdx, &rec);
		if (ret < 0)
			return ret;
		if (foundIdx == 0xFFFFFFFFu)
			break;
		if (rec.IsBroken())
			break;
		bool isOlder = false;
		if (bestSlot == -1) {
			isOlder = true;
		} else if (rec.titleSnapshot.lastUnlockedTick.secureTick.tick == bestSec) {
			if (rec.titleSnapshot.lastUnlockedTick.localTick.tick < bestLoc)
				isOlder = true;
		} else if (rec.titleSnapshot.lastUnlockedTick.secureTick.tick < bestSec) {
			isOlder = true;
		}
		if (isOlder) {
			bestSlot = static_cast<int>(foundIdx);
			bestSec = rec.titleSnapshot.lastUnlockedTick.secureTick.tick;
			bestLoc = rec.titleSnapshot.lastUnlockedTick.localTick.tick;
		}
		idx++;
	}

	if (foundIdx != 0xFFFFFFFFu) {
		return ReadTitleAt(handle, foundIdx, outRecord);
	}
	if (bestSlot != -1) {
		return ReadTitleAt(handle, static_cast<uint32_t>(bestSlot), outRecord);
	}
	outRecord->Clear();
	return 0;
}

void TrophyTitleRecord::ExportTitleInfo(void *outInfo) const
{
	struct TrophyExportedTitleInfo {
		uint8_t commId[12];		/* +0x00 */
		uint32_t isBroken;		/* +0x0C */
		uint32_t confSourceType;	/* +0x10 */
		uint32_t confVersion;		/* +0x14 */
		uint8_t confSha1[20];		/* +0x18 */
		uint32_t reserved;		/* +0x2C */
		uint64_t trophySetVersion;	/* +0x30 */
		uint64_t titleJournalSeq;	/* +0x38 */
		uint64_t progressRevision;	/* +0x40 */
		uint64_t transJournalSeq;	/* +0x48 */
		uint64_t lastUnlockedSecure;	/* +0x50 */
		uint64_t lastUnlockedLocal;	/* +0x58 */
		uint32_t titleFlags;		/* +0x60 */
	};
	TrophyExportedTitleInfo *dst = static_cast<TrophyExportedTitleInfo *>(outInfo);
	commId.CopyTo(dst->commId);
	bool dirty = titleSnapshot.journal.IsDirty() || transJournal.IsDirty();
	dst->isBroken = dirty ? 1u : 0u;
	dst->confSourceType = titleSnapshot.confMeta.sourceType;
	dst->confVersion = titleSnapshot.confMeta.confVersion;
	sceClibMemcpy_safe(dst->confSha1, titleSnapshot.confMeta.sha1.bytes, 0x14u);
	dst->trophySetVersion = titleSnapshot.summary.trophySetVersion;
	dst->titleJournalSeq = titleSnapshot.journal.sequence;
	dst->progressRevision = titleSnapshot.progressRevision;
	dst->transJournalSeq = transJournal.sequence;
	dst->lastUnlockedSecure = titleSnapshot.lastUnlockedTick.secureTick.tick;
	dst->lastUnlockedLocal = titleSnapshot.lastUnlockedTick.localTick.tick;
	dst->titleFlags = titleSnapshot.summary.titleFlags;
}

void TrophyTitleRecord::ExportSyncInfo(void *outInfo) const
{
	struct TrophyExportedSyncInfo {
		uint32_t pendingCount;
		uint32_t deferredCount;
	};
	TrophyExportedSyncInfo *dst = static_cast<TrophyExportedSyncInfo *>(outInfo);
	if (titleSnapshot.journal.IsDirty() || transJournal.IsDirty()) {
		dst->pendingCount = 0;
		dst->deferredCount = 0;
	} else {
		dst->pendingCount = transCounts.pendingCount;
		dst->deferredCount = transCounts.deferredCount;
	}
}

bool TrophyJournalState::Equals(const TrophyJournalState &other) const
{
	return state == other.state && flags == other.flags && sequence == other.sequence;
}

bool TrophyConfMeta::Equals(const TrophyConfMeta &other) const
{
	return sourceType == other.sourceType && confVersion == other.confVersion &&
	       sha1.Equals(other.sha1);
}

bool TrophyTitleDataSnapshot::Equals(const TrophyTitleDataSnapshot &other) const
{
	return journal.Equals(other.journal) &&
	       confMeta.Equals(other.confMeta) &&
	       summary.numTrophies == other.summary.numTrophies &&
	       summary.titleFlags == other.summary.titleFlags &&
	       summary.trophySetVersion == other.summary.trophySetVersion &&
	       lastUnlockedTick.secureTick.tick == other.lastUnlockedTick.secureTick.tick &&
	       lastUnlockedTick.localTick.tick == other.lastUnlockedTick.localTick.tick &&
	       progressRevision == other.progressRevision;
}

int TrophyTransDataFile::VerifyJournal(TrophyHandle *handle,
				       const TrophyJournalState *expected) const
{
	TrophyJournalState actual;
	int ret = const_cast<TrophyTransDataFile *>(this)->GetJournal(handle, &actual);
	if (ret < 0)
		return ret;
	if (!actual.Matches(*expected))
		return NP_TROPHY_ERR_JOURNAL_MISMATCH;
	return 0;
}

int TrophyTitleDataFile::VerifySnapshot(TrophyHandle *handle,
					const TrophyTitleDataSnapshot *expected)
{
	TrophyTitleDataSnapshot actual;
	int ret = ReadSnapshot(handle, &actual);
	if (ret < 0)
		return ret;
	if (!actual.Equals(*expected))
		return NP_TROPHY_ERR_JOURNAL_MISMATCH;
	return 0;
}

__attribute__((noinline)) int TrophyUserIndexFile::HasTitle(TrophyHandle *handle,
							    const TrophyCommId *commId,
							    bool *outExists,
							    TrophyTitleRecord *outRecord)
{
	int slot;
	int ret = FindTitle(handle, commId, &slot, outRecord);
	if (ret < 0)
		return ret;
	*outExists = (slot != -1);
	return 0;
}

int TrophyUserIndexFile::GetTitle(TrophyHandle *handle, const TrophyCommId *commId,
				  TrophyTitleRecord *outRecord)
{
	int slot = -1;
	int ret = FindTitle(handle, commId, &slot, outRecord);
	if (ret < 0)
		return ret;
	if (slot == -1)
		return NP_TROPHY_ERR_TITLE_NOT_FOUND;
	return 0;
}

int TrophyUserIndexFile::UpdateTitle(TrophyHandle *handle, const TrophyTitleRecord *record)
{
	if (!InTransaction())
		return NP_TROPHY_ERR_TXN_NOT_OPEN;
	if (record->slotIndex == -1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	TrophyUserIndexSummary summary;
	sceClibMemset(&summary, 0, sizeof(summary));
	int ret = ReadSummary(handle, &summary);
	if (ret < 0)
		return ret;

	TrophyTitleRecord existing;
	ret = ReadTitleAt(handle, static_cast<uint32_t>(record->slotIndex), &existing);
	if (ret < 0)
		return ret;
	if (!record->commId.Equals(existing.commId))
		return NP_TROPHY_ERR_COMM_ID_MISMATCH;

	if (existing.HasPendingUpload())
		summary.pendingUploadTitles--;
	if (existing.HasDeferredUploadOnly())
		summary.deferredUploadTitles--;
	if (hasTitleInstalledBit(&existing))
		summary.installedTitles--;

	if (record->HasPendingUpload())
		summary.pendingUploadTitles++;
	if (record->HasDeferredUploadOnly())
		summary.deferredUploadTitles++;
	if (hasTitleInstalledBit(record))
		summary.installedTitles++;

	TrophyUserIndexEntryDisk host;
	sceClibMemset(&host, 0, sizeof(host));
	ret = record->commId.FormatToString(host.commIdStr, sizeof(host.commIdStr));
	if (ret < 0)
		return ret;
	host.inUse = 1;
	host.confSourceType = record->titleSnapshot.confMeta.sourceType;
	ret = record->titleSnapshot.confMeta.sha1.CopyTo(host.confSha1, 20u);
	if (ret < 0)
		return ret;
	host.confVersion = record->titleSnapshot.confMeta.confVersion;
	host.titleNumTrophies = record->titleSnapshot.summary.numTrophies;
	host.titleFlags = record->titleSnapshot.summary.titleFlags;
	host.trophySetVersion = record->titleSnapshot.summary.trophySetVersion;
	host.titleJournalState = record->titleSnapshot.journal.state;
	host.titleJournalFlags = record->titleSnapshot.journal.flags;
	host.titleJournalSeq = record->titleSnapshot.journal.sequence;
	host.progressRevision = record->titleSnapshot.progressRevision;
	host.lastUnlockedSecure = record->titleSnapshot.lastUnlockedTick.secureTick.tick;
	host.lastUnlockedLocal = record->titleSnapshot.lastUnlockedTick.localTick.tick;
	host.transJournalState = record->transJournal.state;
	host.transJournalFlags = record->transJournal.flags;
	host.transJournalSeq = record->transJournal.sequence;
	host.transPendingCount = record->transCounts.pendingCount;
	host.transDeferredCount = record->transCounts.deferredCount;

	TrophyUserIndexEntryDisk disk;
	packUserIndexEntry(&host, &disk);
	ret = WriteRecord(handle, m_entriesSection, static_cast<uint32_t>(record->slotIndex),
			  0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	ret = WriteSummary(handle, &summary);
	if (ret < 0)
		return ret;
	return 0;
}

/* 0x812E0FE6 */
__attribute__((noinline)) int TrophyUserIndexFile::GetJournalState(TrophyJournalState *outState) const
{
	int ret = TrophyJournaledRecordFile::GetJournalState(outState);
	return (ret >= 0) ? 0 : ret;
}

/* On-disk 80-byte (0x50) TRPTITLE.DAT section 0x400 group static meta */
struct TrophyGroupMetaDisk {
	int32_t groupId;			/* +0x00 */
	uint8_t reserve[12];			/* +0x04 */
	uint8_t allMask[32];			/* +0x10 */
	uint8_t trailingReserve[32];		/* +0x30 */
};

/* On-disk 96-byte (0x60) TRPTITLE.DAT section 0x700 group progress */
struct TrophyGroupProgressDisk {
	int32_t groupId;			/* +0x00 */
	uint8_t reserve[20];			/* +0x04 */
	uint64_t lastUnlockedSecure;		/* +0x18 */
	uint64_t lastUnlockedLocal;		/* +0x20 */
	uint8_t unlockedMask[32];		/* +0x28 */
	uint8_t trailingReserve[24];		/* +0x48 */
};

/* On-disk 80-byte (0x50) TRPTITLE.DAT section 0x800 trophy unlock record */
struct TrophyUnlockRecordDisk {
	int32_t trophyId;			/* +0x00 */
	uint32_t unlocked;			/* +0x04 */
	uint32_t flags;				/* +0x08 */
	uint32_t reserve;			/* +0x0C */
	uint64_t unlockedSecureTick;		/* +0x10 */
	uint64_t unlockedLocalTick;		/* +0x18 */
	uint8_t trailingReserve[48];		/* +0x20 */
};

/* On-disk 96-byte (0x60) TRPTITLE.DAT section 0x500 trophy static meta */
struct TrophyEntryMetaDisk {
	int32_t trophyId;			/* +0x00 */
	int32_t grade;				/* +0x04 */
	uint32_t flags;				/* +0x08 */
	uint32_t reserve;			/* +0x0C */
	int32_t platinumLinkId;			/* +0x10 */
	int32_t groupId;			/* +0x14 */
	uint8_t platinumReqMask[32];		/* +0x18 */
	uint8_t trailingReserve[40];		/* +0x38 */
};

int TrophyTitleDataFile::ReadAllGradeMasks(TrophyHandle *handle,
					   NpTrophyFlagArray *outAllAndGrades)
{
	TrophyTitleMetaDisk disk;
	TrophyTitleMetaDisk host;
	int ret = ReadRecord(handle, m_titleMetaSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	host.trophySetVersion = sceNetNtohll(disk.trophySetVersion);
	host.versionReserve = sceNetNtohl(disk.versionReserve);
	host.numTrophies = sceNetNtohl(disk.numTrophies);
	host.titleFlags = sceNetNtohl(disk.titleFlags);
	sceClibMemcpy_safe(host.hiddenMask, disk.hiddenMask, sizeof(host.hiddenMask));
	sceClibMemcpy_safe(host.allMask, disk.allMask, sizeof(host.allMask));
	sceClibMemcpy_safe(host.platinumMask, disk.platinumMask, sizeof(host.platinumMask));
	sceClibMemcpy_safe(host.goldMask, disk.goldMask, sizeof(host.goldMask));
	sceClibMemcpy_safe(host.silverMask, disk.silverMask, sizeof(host.silverMask));
	sceClibMemcpy_safe(host.bronzeMask, disk.bronzeMask, sizeof(host.bronzeMask));
	sceClibMemcpy_safe(host.groupMask, disk.groupMask, sizeof(host.groupMask));

	unpackBitset128(host.allMask, &outAllAndGrades[0]);
	unpackBitset128(host.platinumMask, &outAllAndGrades[1]);
	unpackBitset128(host.goldMask, &outAllAndGrades[2]);
	unpackBitset128(host.silverMask, &outAllAndGrades[3]);
	unpackBitset128(host.bronzeMask, &outAllAndGrades[4]);
	return 0;
}

int TrophyTitleDataFile::ReadTrophyUnlockRecord(TrophyHandle *handle, int trophyId,
						TrophyUnlockRecord *outRecord)
{
	TrophyUnlockRecordDisk disk;
	TrophyUnlockRecordDisk host;
	int ret = ReadRecord(handle, m_trophyUnlockSection, static_cast<uint32_t>(trophyId),
			     0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	host.trophyId = static_cast<int32_t>(sceNetNtohl(static_cast<unsigned int>(disk.trophyId)));
	host.unlocked = sceNetNtohl(disk.unlocked);
	host.flags = sceNetNtohl(disk.flags);
	host.unlockedSecureTick = sceNetNtohll(disk.unlockedSecureTick);
	host.unlockedLocalTick = sceNetNtohll(disk.unlockedLocalTick);

	int expectedId = (trophyId >= 0) ? trophyId : -1;
	if (host.trophyId != expectedId)
		return NP_TROPHY_ERR_RECORD_TRUNCATED;

	sceClibMemset(outRecord, 0, sizeof(*outRecord));
	outRecord->unlocked = (host.unlocked != 0) ? 1 : 0;
	outRecord->syncedFlag = ((host.unlocked & 0x10u) != 0) ? 1 : 0;
	if ((host.flags & 0x1000u) != 0)
		outRecord->flags |= 0x1000u;
	if ((host.flags & 0x2000u) != 0)
		outRecord->flags |= 0x2000u;
	if ((host.flags & 0x4000u) != 0)
		outRecord->flags |= 0x4000u;
	if ((host.flags & 0x8000u) != 0)
		outRecord->flags |= 0x8000u;
	outRecord->unlockedSecureTick.tick = host.unlockedSecureTick;
	outRecord->unlockedLocalTick.tick = host.unlockedLocalTick;
	return 0;
}

int TrophyTitleDataFile::ReadTrophyStaticMeta(TrophyHandle *handle, int trophyId,
					      TrophyEntryStaticMeta *outMeta)
{
	NpTrophyFlagArray masks[5];
	int ret = ReadAllGradeMasks(handle, masks);
	if (ret < 0)
		return ret;

	if ((masks[0].flagBits[trophyId >> 5] & (1u << (trophyId & 31))) == 0)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;

	TrophyEntryMetaDisk disk;
	TrophyEntryMetaDisk host;
	ret = ReadRecord(handle, m_trophyMetaSection, static_cast<uint32_t>(trophyId),
			 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	host.trophyId = static_cast<int32_t>(sceNetNtohl(static_cast<unsigned int>(disk.trophyId)));
	host.grade = static_cast<int32_t>(sceNetNtohl(static_cast<unsigned int>(disk.grade)));
	host.flags = sceNetNtohl(disk.flags);
	host.platinumLinkId = static_cast<int32_t>(sceNetNtohl(static_cast<unsigned int>(disk.platinumLinkId)));
	host.groupId = static_cast<int32_t>(sceNetNtohl(static_cast<unsigned int>(disk.groupId)));
	sceClibMemcpy_safe(host.platinumReqMask, disk.platinumReqMask, sizeof(host.platinumReqMask));

	int expectedId = (trophyId >= 0) ? trophyId : -1;
	if (host.trophyId != expectedId)
		return NP_TROPHY_ERR_RECORD_TRUNCATED;

	outMeta->trophyId = trophyId;
	outMeta->grade = host.grade;
	outMeta->hidden = ((host.flags & 1u) != 0) ? 1 : 0;
	outMeta->platinumLinkId = host.platinumLinkId;
	unpackBitset128(host.platinumReqMask, &outMeta->platinumReqMask);

	uint32_t groupCount = 0;
	ret = m_recordFile.GetRecordCount(m_groupProgressSection, &groupCount);
	bool hasGroups = (ret >= 0 && groupCount != 0);
	outMeta->groupId = hasGroups ? host.groupId : -2;
	return 0;
}

int TrophyTitleDataFile::ReadGroupStaticMeta(TrophyHandle *handle, int groupId,
					     TrophyGroupStaticMeta *outMeta)
{
	TrophyTitleStaticMeta titleMeta;
	uint32_t groupCount = 0;
	int ret = m_recordFile.GetRecordCount(m_groupProgressSection, &groupCount);
	if (ret < 0)
		return ret;
	if (groupCount == 0)
		return NP_TROPHY_ERR_GROUP_UNSUPPORTED;

	ret = ReadTitleStaticMeta(handle, &titleMeta);
	if (ret < 0)
		return ret;

	if (groupId != -1 && (titleMeta.groupMask & (1u << (groupId & 31))) == 0)
		return NP_TROPHY_ERR_INVALID_GROUP_ID;

	uint32_t recIdx = (groupId >= 0) ? static_cast<uint32_t>(groupId + 1) : 0u;
	TrophyGroupMetaDisk disk;
	TrophyGroupMetaDisk host;
	ret = ReadRecord(handle, m_groupMetaSection, recIdx, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	host.groupId = static_cast<int32_t>(sceNetNtohl(static_cast<unsigned int>(disk.groupId)));
	sceClibMemcpy_safe(host.allMask, disk.allMask, sizeof(host.allMask));

	int expectedId = (groupId == -1) ? -1 : ((groupId >= 0) ? groupId : -2);
	if (host.groupId != expectedId)
		return NP_TROPHY_ERR_RECORD_TRUNCATED;

	sceClibMemset(outMeta, 0, sizeof(*outMeta));
	outMeta->groupId = groupId;
	unpackBitset128(host.allMask, &outMeta->allMask);
	npTrophyBitsetAnd(&outMeta->allMask, &titleMeta.platinumMask, &outMeta->gradeBits.platinum);
	npTrophyBitsetAnd(&outMeta->allMask, &titleMeta.goldMask, &outMeta->gradeBits.gold);
	npTrophyBitsetAnd(&outMeta->allMask, &titleMeta.silverMask, &outMeta->gradeBits.silver);
	npTrophyBitsetAnd(&outMeta->allMask, &titleMeta.bronzeMask, &outMeta->gradeBits.bronze);
	return 0;
}

int TrophyTitleDataFile::ReadGroupProgress(TrophyHandle *handle, int groupId,
					   TrophyGroupProgressSnapshot *outProgress)
{
	uint32_t groupCount = 0;
	int ret = m_recordFile.GetRecordCount(m_groupProgressSection, &groupCount);
	if (ret < 0)
		return ret;
	if (groupCount == 0)
		return NP_TROPHY_ERR_GROUP_UNSUPPORTED;

	uint32_t recIdx = (groupId >= 0) ? static_cast<uint32_t>(groupId + 1) : 0u;
	TrophyGroupProgressDisk disk;
	TrophyGroupProgressDisk host;
	ret = ReadRecord(handle, m_groupProgressSection, recIdx, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	host.groupId = static_cast<int32_t>(sceNetNtohl(static_cast<unsigned int>(disk.groupId)));
	host.lastUnlockedSecure = sceNetNtohll(disk.lastUnlockedSecure);
	host.lastUnlockedLocal = sceNetNtohll(disk.lastUnlockedLocal);
	sceClibMemcpy_safe(host.unlockedMask, disk.unlockedMask, sizeof(host.unlockedMask));

	int expectedId = (groupId == -1) ? -1 : ((groupId >= 0) ? groupId : -2);
	if (host.groupId != expectedId)
		return NP_TROPHY_ERR_RECORD_TRUNCATED;

	outProgress->lastUnlockedTick.secureTick.tick = host.lastUnlockedSecure;
	outProgress->lastUnlockedTick.localTick.tick = host.lastUnlockedLocal;
	outProgress->displayUpdatedTick.secureTick.tick = host.lastUnlockedSecure;
	outProgress->displayUpdatedTick.localTick.tick = host.lastUnlockedLocal;
	unpackBitset128(host.unlockedMask, &outProgress->unlockedMask);
	return 0;
}

int TrophyTitleDataFile::ReadTrophyUnlockState(TrophyHandle *handle, int trophyId,
					       TrophyUnlockStateInfo *outState)
{
	NpTrophyFlagArray masks[5];
	int ret = ReadAllGradeMasks(handle, masks);
	if (ret < 0)
		return ret;

	if ((masks[0].flagBits[trophyId >> 5] & (1u << (trophyId & 31))) == 0)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;

	TrophyUnlockRecord unlock;
	ret = ReadTrophyUnlockRecord(handle, trophyId, &unlock);
	if (ret < 0)
		return ret;

	sceClibMemset(outState, 0, sizeof(*outState));
	outState->trophyId = trophyId;
	outState->unlocked = unlock.unlocked;
	outState->unlockedOffline = ((unlock.flags & 0x4000u) != 0) ? 1 : 0;
	outState->unlockedDeferred = ((unlock.flags & 0x8000u) != 0) ? 1 : 0;
	outState->secureTick = unlock.unlockedSecureTick;
	outState->localTick = unlock.unlockedLocalTick;
	return 0;
}

int npTrophyComputeProgressFromBitsets(const TrophyGradeBitsets *gradeBits,
				       const TrophyGradeCounts *unlockedCounts)
{
	return npTrophyComputeProgressPercent(gradeBits, unlockedCounts);
}

void npTrophyExportTitleStaticInfo(const TrophyTitleStaticMeta *src, void *dst)
{
	struct TrophyExportedTitleStaticInfo {
		uint8_t commId[12];		/* +0x00 */
		uint32_t numTrophies;		/* +0x0C */
		uint32_t titleFlags;		/* +0x10 */
		uint32_t hasGroups;		/* +0x14 */
		uint32_t groupMask;		/* +0x18 */
		NpTrophyFlagArray hiddenMask;	/* +0x1C */
		NpTrophyFlagArray allMask;	/* +0x2C */
		NpTrophyFlagArray platinumMask;	/* +0x3C */
		NpTrophyFlagArray goldMask;	/* +0x4C */
		NpTrophyFlagArray silverMask;	/* +0x5C */
		NpTrophyFlagArray bronzeMask;	/* +0x6C */
	};
	TrophyExportedTitleStaticInfo *out = static_cast<TrophyExportedTitleStaticInfo *>(dst);
	sceClibMemset(out, 0, sizeof(*out));
	src->commId.CopyTo(out->commId);
	out->numTrophies = src->numTrophies;
	out->titleFlags = src->titleFlags;
	out->hasGroups = (src->hasGroups != 0) ? 1u : 0u;
	out->groupMask = src->groupMask;
	out->hiddenMask = src->hiddenMask;
	out->allMask = src->allMask;
	out->platinumMask = src->platinumMask;
	out->goldMask = src->goldMask;
	out->silverMask = src->silverMask;
	out->bronzeMask = src->bronzeMask;
}

void npTrophyExportGroupStaticInfo(const TrophyGroupStaticMeta *src, void *dst)
{
	struct TrophyExportedGroupStaticInfo {
		int groupId;			/* +0x00 */
		TrophyGradeBitsets gradeBits;	/* +0x04 */
	};
	TrophyExportedGroupStaticInfo *out = static_cast<TrophyExportedGroupStaticInfo *>(dst);
	sceClibMemset(out, 0, sizeof(*out));
	out->groupId = src->groupId;
	out->gradeBits = src->gradeBits;
}

void npTrophyExportTrophyStaticInfo(const TrophyEntryStaticMeta *src, void *dst)
{
	struct TrophyExportedTrophyStaticInfo {
		int trophyId;			/* +0x00 */
		int grade;			/* +0x04 */
		int platinumLinkId;		/* +0x08 */
		NpTrophyFlagArray platinumReq;	/* +0x0C */
		int groupId;			/* +0x1C */
		uint32_t hidden;		/* +0x20 */
	};
	TrophyExportedTrophyStaticInfo *out = static_cast<TrophyExportedTrophyStaticInfo *>(dst);
	sceClibMemset(out, 0, sizeof(*out));
	out->trophyId = src->trophyId;
	out->grade = src->grade;
	out->platinumLinkId = src->platinumLinkId;
	out->platinumReq = src->platinumReqMask;
	out->groupId = src->groupId;
	out->hidden = (src->hidden != 0) ? 1u : 0u;
}

/* =========================================================================
 * TRPTRANS.DAT creation, migration, and entry helpers (Wave 9)
 * ========================================================================= */

void TrophyTransRegisterEntry::Init()
{
	slotIndex = -1;
	transType = 1;
	deferred = 0;
	synced = 0;
	secureTick.tick = 0;
	localTick.tick = 0;
	flags = 0;
}

void TrophyTransRegisterEntry::ResetPayload()
{
	slotIndex = -1;
	deferred = 0;
	synced = 0;
	secureTick.tick = 0;
	localTick.tick = 0;
}

void TrophyTransUnlockEntry::Init()
{
	slotIndex = -1;
	transType = 2;
	deferred = 0;
	synced = 0;
	trophyId = -1;
	grade = 0;
	secureTick.tick = 0;
	localTick.tick = 0;
	flags = 0;
}

__attribute__((noinline)) void TrophyTransUnlockEntry::ResetPayload()
{
	slotIndex = -1;
	deferred = 0;
	synced = 0;
	secureTick.tick = 0;
	localTick.tick = 0;
	grade = 0;
	flags = 0;
}

struct TrophyTransSlotDisk {
	uint32_t slotIndex;		/* +0x00 */
	uint32_t transType;		/* +0x04 */
	uint32_t stateFlags;		/* +0x08 */
	uint8_t headerPad[20];		/* +0x0C */
	union {
		struct {
			uint64_t secureTick;	/* +0x20 */
			uint64_t localTick;	/* +0x28 */
			uint32_t flags;		/* +0x30 */
		} reg;
		struct {
			uint32_t trophyId;	/* +0x20 */
			uint32_t grade;		/* +0x24 */
			uint32_t flags;		/* +0x28 */
			uint32_t reserved;	/* +0x2C */
			uint64_t secureTick;	/* +0x30 */
			uint64_t localTick;	/* +0x38 */
		} unlock;
		uint8_t raw[0x80];
	} body;				/* +0x20..+0x9F */
};

static void packTransSlot(const TrophyTransSlotDisk *src, TrophyTransSlotDisk *dst)
{
	sceClibMemset(dst, 0, sizeof(*dst));
	sceClibMemset(dst, 0, 0x20u);
	dst->slotIndex = sceNetHtonl(src->slotIndex);
	dst->transType = sceNetHtonl(src->transType);
	dst->stateFlags = sceNetHtonl(src->stateFlags);
	if (src->transType == 1) {
		dst->body.reg.secureTick = sceNetHtonll(src->body.reg.secureTick);
		dst->body.reg.localTick = sceNetHtonll(src->body.reg.localTick);
		dst->body.reg.flags = sceNetHtonl(src->body.reg.flags);
	} else if (src->transType == 2) {
		dst->body.unlock.trophyId = sceNetHtonl(src->body.unlock.trophyId);
		dst->body.unlock.grade = sceNetHtonl(src->body.unlock.grade);
		dst->body.unlock.flags = sceNetHtonl(src->body.unlock.flags);
		dst->body.unlock.secureTick = sceNetHtonll(src->body.unlock.secureTick);
		dst->body.unlock.localTick = sceNetHtonll(src->body.unlock.localTick);
	}
}

static void unpackTransSlot(const TrophyTransSlotDisk *src, TrophyTransSlotDisk *dst)
{
	sceClibMemset(dst, 0, sizeof(*dst));
	sceClibMemset(dst, 0, 0x20u);
	dst->slotIndex = sceNetNtohl(src->slotIndex);
	dst->transType = sceNetNtohl(src->transType);
	dst->stateFlags = sceNetNtohl(src->stateFlags);
	if (dst->transType == 1) {
		dst->body.reg.secureTick = sceNetNtohll(src->body.reg.secureTick);
		dst->body.reg.localTick = sceNetNtohll(src->body.reg.localTick);
		dst->body.reg.flags = sceNetNtohl(src->body.reg.flags);
	} else if (dst->transType == 2) {
		dst->body.unlock.trophyId = sceNetNtohl(src->body.unlock.trophyId);
		dst->body.unlock.grade = sceNetNtohl(src->body.unlock.grade);
		dst->body.unlock.flags = sceNetNtohl(src->body.unlock.flags);
		dst->body.unlock.secureTick = sceNetNtohll(src->body.unlock.secureTick);
		dst->body.unlock.localTick = sceNetNtohll(src->body.unlock.localTick);
	}
}

struct TrophyTransSectionInitCtx {
	uint32_t formatFlags;
	const SceKernelOpenPsId *openPsId;
	TrophyAccountCache *accountCache;
	const TrophyCommId *commId;
	const void *serverTag;
	uint64_t initialSequence;
	uint32_t initialJournalState;
	uint32_t capacity;
};

int TrophyTransDataFile::InitHeaderSectionCallback(void *recordBuf, SceSize recordSize,
						   uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	(void)recordIndex;
	const TrophyTransSectionInitCtx *ctx =
		static_cast<const TrophyTransSectionInitCtx *>(userCtx);
	TrophyTransHeaderDisk host;
	sceClibMemset(&host, 0, sizeof(host));
	int ret = ctx->commId->FormatToString(host.commIdStr, sizeof(host.commIdStr));
	if (ret < 0)
		return ret;
	host.capacity = ctx->capacity;
	sceClibMemcpy_safe(host.serverTag, ctx->serverTag, 0xA0u);

	TrophyTransHeaderDisk *dst = static_cast<TrophyTransHeaderDisk *>(recordBuf);
	sceClibMemset(dst, 0, sizeof(*dst));
	sceClibMemcpy_safe(dst->commIdStr, host.commIdStr, sizeof(host.commIdStr));
	dst->capacity = sceNetHtonl(host.capacity);
	dst->totalCount = sceNetHtonl(host.totalCount);
	dst->syncedCount = sceNetHtonl(host.syncedCount);
	dst->deferredCount = sceNetHtonl(host.deferredCount);
	sceClibMemcpy_safe(dst->serverTag, host.serverTag, 0x100u);
	return 0;
}

int TrophyTransDataFile::InitSlotSectionCallback(void *recordBuf, SceSize recordSize,
						 uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	(void)userCtx;
	TrophyTransSlotDisk host;
	sceClibMemset(&host, 0, sizeof(host));
	host.slotIndex = recordIndex;
	host.transType = 0;
	packTransSlot(&host, static_cast<TrophyTransSlotDisk *>(recordBuf));
	return 0;
}

inline int TrophyTransDataFile::ReadHeaderCounts(TrophyHandle *handle, uint32_t *outHeaderFields)
{
	TrophyTransHeaderDisk disk;
	TrophyTransHeaderDisk host;
	int ret = ReadRecord(handle, m_headerSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	host.capacity = sceNetNtohl(disk.capacity);
	host.totalCount = sceNetNtohl(disk.totalCount);
	host.syncedCount = sceNetNtohl(disk.syncedCount);
	host.deferredCount = sceNetNtohl(disk.deferredCount);
	sceClibMemcpy_safe(host.serverTag, disk.serverTag, 0x100u);
	outHeaderFields[0] = host.capacity;
	outHeaderFields[1] = host.totalCount;
	outHeaderFields[2] = host.syncedCount;
	outHeaderFields[3] = host.deferredCount;
	return 0;
}

int TrophyTransDataFile::WriteHeaderCounts(TrophyHandle *handle, const uint32_t *headerFields)
{
	TrophyTransHeaderDisk disk;
	TrophyTransHeaderDisk host;
	int ret = ReadRecord(handle, m_headerSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	host.capacity = sceNetNtohl(disk.capacity);
	host.totalCount = sceNetNtohl(disk.totalCount);
	host.syncedCount = sceNetNtohl(disk.syncedCount);
	host.deferredCount = sceNetNtohl(disk.deferredCount);
	sceClibMemcpy_safe(host.serverTag, disk.serverTag, 0x100u);

	if (host.capacity == headerFields[0] && host.totalCount == headerFields[1] &&
	    host.syncedCount == headerFields[2] && host.deferredCount == headerFields[3])
		return 0;

	host.capacity = headerFields[0];
	host.totalCount = headerFields[1];
	host.syncedCount = headerFields[2];
	host.deferredCount = headerFields[3];

	sceClibMemset(&disk, 0, sizeof(disk));
	sceClibMemcpy_safe(disk.commIdStr, host.commIdStr, sizeof(host.commIdStr));
	disk.capacity = sceNetHtonl(host.capacity);
	disk.totalCount = sceNetHtonl(host.totalCount);
	disk.syncedCount = sceNetHtonl(host.syncedCount);
	disk.deferredCount = sceNetHtonl(host.deferredCount);
	sceClibMemcpy_safe(disk.serverTag, host.serverTag, 0x100u);
	return WriteRecord(handle, m_headerSection, 0, 0, &disk, sizeof(disk));
}

int TrophyTransDataFile::FindFreeSlot(TrophyHandle *handle, uint32_t *outStartIdx,
				      uint32_t *outFreeIdx, void *outSlotHost)
{
	TrophyTransHeaderDisk disk;
	TrophyTransHeaderDisk host;
	int ret = ReadRecord(handle, m_headerSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	host.capacity = sceNetNtohl(disk.capacity);
	host.totalCount = sceNetNtohl(disk.totalCount);
	host.syncedCount = sceNetNtohl(disk.syncedCount);
	host.deferredCount = sceNetNtohl(disk.deferredCount);
	sceClibMemcpy_safe(host.serverTag, disk.serverTag, 0x100u);

	uint32_t idx = host.totalCount;
	TrophyTransSlotDisk *slotHost = static_cast<TrophyTransSlotDisk *>(outSlotHost);
	while (idx < m_capacity) {
		uint32_t rawHdr[8];
		ret = ReadRecord(handle, m_slotsSection, idx, 0, rawHdr, sizeof(rawHdr));
		if (ret < 0)
			return ret;
		sceClibMemset(slotHost, 0, 0x20u);
		slotHost->slotIndex = sceNetNtohl(rawHdr[0]);
		slotHost->transType = sceNetNtohl(rawHdr[1]);
		slotHost->stateFlags = sceNetNtohl(rawHdr[2]);
		if (slotHost->slotIndex != idx)
			return -2141907316; /* 0x8055168C */
		if (slotHost->transType == 0)
			break;
		++idx;
	}
	if (idx == m_capacity)
		return -2141907307; /* 0x80551695 */

	*outStartIdx = host.totalCount;
	*outFreeIdx = idx;
	return 0;
}

int TrophyTransDataFile::ReadSlotHeader(TrophyHandle *handle, uint32_t slotIndex,
					TrophyTransSlotHeader *outHeader)
{
	uint32_t rawHdr[8];
	int ret = ReadRecord(handle, m_slotsSection, slotIndex, 0, rawHdr, sizeof(rawHdr));
	if (ret < 0)
		return ret;
	uint32_t idx = sceNetNtohl(rawHdr[0]);
	uint32_t type = sceNetNtohl(rawHdr[1]);
	uint32_t state = sceNetNtohl(rawHdr[2]);
	if (idx != slotIndex)
		return -2141907316; /* 0x8055168C */
	outHeader->slotIndex = static_cast<int>(idx);
	outHeader->synced = ((state & 1u) != 0) ? 1 : 0;
	outHeader->deferred = ((state & 2u) != 0) ? 1 : 0;
	if (type == 0)
		outHeader->transType = 0;
	else if (type == 1)
		outHeader->transType = 1;
	else if (type == 2)
		outHeader->transType = 2;
	else
		outHeader->transType = -1;
	return 0;
}

int TrophyTransDataFile::ReadRegisterEntry(TrophyHandle *handle, uint32_t slotIndex,
					   TrophyTransRegisterEntry *outEntry)
{
	TrophyTransSlotDisk disk;
	TrophyTransSlotDisk host;
	int ret = ReadRecord(handle, m_slotsSection, slotIndex, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	unpackTransSlot(&disk, &host);
	if (host.slotIndex != slotIndex)
		return -2141907316;
	if (host.transType != 1)
		return -2141907308;
	uint32_t ver = 0;
	uint32_t fmtFlags = 0;
	ret = GetFormatInfo(&ver, &fmtFlags);
	if (ret < 0)
		return ret;
	if (ver == TROPHY_FORMAT_VERSION_V1 && host.transType == 1)
		host.body.reg.flags &= 0x8000u;

	outEntry->Init();
	outEntry->ResetPayload();
	outEntry->slotIndex = static_cast<int>(host.slotIndex);
	outEntry->transType = 1;
	outEntry->synced = ((host.stateFlags & 1u) != 0) ? 1 : 0;
	outEntry->deferred = ((host.stateFlags & 2u) != 0) ? 1 : 0;
	outEntry->secureTick.tick = host.body.reg.secureTick;
	outEntry->localTick.tick = host.body.reg.localTick;
	outEntry->flags = ((host.body.reg.flags & 0x8000u) != 0) ? 0x8000u : 0u;
	return 0;
}

int TrophyTransDataFile::ReadUnlockEntry(TrophyHandle *handle, uint32_t slotIndex,
					 TrophyTransUnlockEntry *outEntry)
{
	TrophyTransSlotDisk disk;
	TrophyTransSlotDisk host;
	int ret = ReadRecord(handle, m_slotsSection, slotIndex, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	unpackTransSlot(&disk, &host);
	if (host.slotIndex != slotIndex)
		return -2141907316;
	if (host.transType != 2)
		return -2141907308;
	outEntry->Init();
	outEntry->ResetPayload();
	outEntry->slotIndex = static_cast<int>(host.slotIndex);
	outEntry->transType = 2;
	outEntry->synced = ((host.stateFlags & 1u) != 0) ? 1 : 0;
	outEntry->deferred = ((host.stateFlags & 2u) != 0) ? 1 : 0;
	outEntry->trophyId = static_cast<int>(host.body.unlock.trophyId);
	if (host.body.unlock.grade < 1 || host.body.unlock.grade > 4)
		return -2141907316;
	outEntry->grade = static_cast<int>(host.body.unlock.grade);
	outEntry->secureTick.tick = host.body.unlock.secureTick;
	outEntry->localTick.tick = host.body.unlock.localTick;
	uint32_t f = 0;
	if ((host.body.unlock.flags & 0x1000u) != 0)
		f |= 0x1000u;
	if ((host.body.unlock.flags & 0x2000u) != 0)
		f |= 0x2000u;
	if ((host.body.unlock.flags & 0x8000u) != 0)
		f |= 0x8000u;
	outEntry->flags = f;
	return 0;
}

int TrophyTransDataFile::WriteRegisterEntry(TrophyHandle *handle,
					    const TrophyTransRegisterEntry *entry)
{
	TrophyTransSlotDisk host;
	sceClibMemset(&host, 0, sizeof(host));
	uint32_t startIdx = 0;
	uint32_t freeIdx = 0;
	int ret = FindFreeSlot(handle, &startIdx, &freeIdx, &host);
	if (ret < 0)
		return ret;
	uint32_t counts[4];
	ret = ReadHeaderCounts(handle, counts);
	if (ret < 0)
		return ret;
	counts[1]++;
	host.transType = 1;
	host.stateFlags = 0;
	if (entry->deferred != 0) {
		host.stateFlags = 2;
		counts[3]++;
	} else if (entry->synced != 0) {
		host.stateFlags = 1;
		counts[2]++;
	}
	host.body.reg.secureTick = entry->secureTick.tick;
	host.body.reg.localTick = entry->localTick.tick;
	if ((entry->flags & 0x8000u) != 0)
		host.body.reg.flags |= 0x8000u;
	if (host.slotIndex != freeIdx)
		return -2141907452; /* 0x80551604 */
	TrophyTransSlotDisk disk;
	packTransSlot(&host, &disk);
	ret = WriteRecord(handle, m_slotsSection, freeIdx, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	return WriteHeaderCounts(handle, counts);
}

int TrophyTransDataFile::WriteUnlockEntry(TrophyHandle *handle,
					  const TrophyTransUnlockEntry *entry)
{
	TrophyTransSlotDisk host;
	sceClibMemset(&host, 0, sizeof(host));
	uint32_t startIdx = 0;
	uint32_t freeIdx = 0;
	int ret = FindFreeSlot(handle, &startIdx, &freeIdx, &host);
	if (ret < 0)
		return ret;
	uint32_t counts[4];
	ret = ReadHeaderCounts(handle, counts);
	if (ret < 0)
		return ret;
	counts[1]++;
	host.transType = 2;
	host.stateFlags = 0;
	if (entry->deferred != 0) {
		host.stateFlags = 2;
		counts[3]++;
	} else if (entry->synced != 0) {
		host.stateFlags = 1;
		counts[2]++;
	}
	host.body.unlock.trophyId = static_cast<uint32_t>(entry->trophyId);
	uint32_t f = 0;
	if ((entry->flags & 0x1000u) != 0)
		f |= 0x1000u;
	if ((entry->flags & 0x2000u) != 0)
		f |= 0x2000u;
	if ((entry->flags & 0x8000u) != 0)
		f |= 0x8000u;
	host.body.unlock.flags = f;
	if (entry->grade < 1 || entry->grade > 4)
		return -2141907452; /* 0x80551604 */
	host.body.unlock.grade = static_cast<uint32_t>(entry->grade);
	host.body.unlock.secureTick = entry->secureTick.tick;
	host.body.unlock.localTick = entry->localTick.tick;
	if (host.slotIndex != freeIdx)
		return -2141907452; /* 0x80551604 */
	TrophyTransSlotDisk disk;
	packTransSlot(&host, &disk);
	ret = WriteRecord(handle, m_slotsSection, freeIdx, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	return WriteHeaderCounts(handle, counts);
}

int TrophyTransDataFile::AddRegisterEntry(TrophyHandle *handle,
					  const TrophyTransRegisterInput *input)
{
	TrophyTransRegisterEntry entry;
	entry.Init();
	entry.ResetPayload();
	entry.secureTick = input->ticks->secureTick;
	entry.localTick = input->ticks->localTick;
	if (input->deferredFlag != 0) {
		entry.deferred = 1;
		entry.flags |= 0x8000u;
	}
	return WriteRegisterEntry(handle, &entry);
}

int TrophyTransDataFile::AddUnlockEntry(TrophyHandle *handle,
					const TrophyTransUnlockInput *input)
{
	bool hasAccount = false;
	int ret = input->accountCache->HasAccount(&hasAccount);
	if (ret < 0)
		return ret;
	TrophyTransUnlockEntry entry;
	entry.Init();
	entry.trophyId = input->trophyId;
	entry.grade = input->grade;
	entry.secureTick = input->ticks->secureTick;
	entry.localTick = input->ticks->localTick;
	uint32_t f = entry.flags | 0x1000u;
	if (hasAccount)
		f = entry.flags | 0x2000u;
	entry.flags = f;
	if (input->deferredFlag != 0) {
		entry.deferred = 1;
		entry.flags = f | 0x8000u;
	}
	ret = WriteUnlockEntry(handle, &entry);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTransDataFile::DeleteSlot(TrophyHandle *handle, uint32_t slotIndex,
				    uint32_t expectedType)
{
	uint32_t counts[4];
	int ret = ReadHeaderCounts(handle, counts);
	if (ret < 0)
		return ret;
	TrophyTransSlotDisk disk;
	TrophyTransSlotDisk host;
	ret = ReadRecord(handle, m_slotsSection, slotIndex, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	unpackTransSlot(&disk, &host);
	if (host.slotIndex != slotIndex)
		return -2141907316; /* 0x8055168C */
	if (host.transType != expectedType)
		return -2141907308; /* 0x80551694 */
	uint32_t ver = 0;
	uint32_t fmtFlags = 0;
	ret = GetFormatInfo(&ver, &fmtFlags);
	if (ret < 0)
		return ret;
	if (ver == TROPHY_FORMAT_VERSION_V1 && host.transType == 1)
		host.body.reg.flags &= 0x8000u;

	if (host.transType != 0) {
		counts[1]--;
		if ((host.stateFlags & 1u) != 0)
			counts[2]--;
		if ((host.stateFlags & 2u) != 0)
			counts[3]--;
	}
	host.transType = 0;
	host.stateFlags = 0;
	sceClibMemset(&host.body, 0, sizeof(host.body));
	if (host.slotIndex != slotIndex)
		return -2141907452; /* 0x80551604 */
	packTransSlot(&host, &disk);
	ret = WriteRecord(handle, m_slotsSection, slotIndex, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	ret = WriteHeaderCounts(handle, counts);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTransDataFile::FindUnlockSlotByTrophyId(TrophyHandle *handle, int trophyId,
						  int *outSlotIndex)
{
	int cur = -1;
	for (;;) {
		uint32_t next = (cur == -1) ? 0u : static_cast<uint32_t>(cur + 1);
		TrophyTransSlotHeader hdr;
		if (next >= m_capacity) {
			cur = -1;
			hdr.slotIndex = -1;
			hdr.transType = -1;
			hdr.synced = 0;
			hdr.deferred = 0;
		} else {
			int ret = ReadSlotHeader(handle, next, &hdr);
			if (ret < 0)
				return ret;
			cur = static_cast<int>(next);
		}
		if (cur != -1 && hdr.transType == 2) {
			TrophyTransUnlockEntry entry;
			entry.Init();
			int ret = ReadUnlockEntry(handle, static_cast<uint32_t>(cur), &entry);
			if (ret < 0)
				return ret;
			if (entry.trophyId == trophyId) {
				*outSlotIndex = cur;
				return 0;
			}
		}
		if (cur == -1) {
			*outSlotIndex = -1;
			return 0;
		}
	}
}

int TrophyTransDataFile::RemoveUnlockByTrophyId(TrophyHandle *handle, int trophyId)
{
	int slotIdx = -1;
	int ret = FindUnlockSlotByTrophyId(handle, trophyId, &slotIdx);
	if (ret < 0)
		return ret;
	if (slotIdx == -1)
		return 0;
	ret = DeleteSlot(handle, static_cast<uint32_t>(slotIdx), 2u);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTransDataFile::GetServerTag(TrophyHandle *handle, bool *outHasTag, void *outTagBuf)
{
	TrophyTransHeaderDisk disk;
	TrophyTransHeaderDisk host;
	int ret = ReadRecord(handle, m_headerSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	host.capacity = sceNetNtohl(disk.capacity);
	host.totalCount = sceNetNtohl(disk.totalCount);
	host.syncedCount = sceNetNtohl(disk.syncedCount);
	host.deferredCount = sceNetNtohl(disk.deferredCount);
	sceClibMemcpy_safe(host.serverTag, disk.serverTag, 0x100u);
	sceClibMemcpy_safe(outTagBuf, host.serverTag, 0xA0u);

	const uint8_t *bytes = static_cast<const uint8_t *>(outTagBuf);
	for (uint32_t i = 0; i < 0xA0u; i++) {
		if (bytes[i] != 0) {
			*outHasTag = true;
			return 0;
		}
	}
	*outHasTag = false;
	return 0;
}

int TrophyTransDataFile::PopulateUploadBatch(TrophyHandle *handle,
					     TrophySyncTitleRequestBase *outReq)
{
	TrophySyncTitleRequest *req = static_cast<TrophySyncTitleRequest *>(outReq);
	req->Reset();

	TrophyTransHeaderDisk disk;
	TrophyTransHeaderDisk host;
	int ret = ReadRecord(handle, m_headerSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	host.capacity = sceNetNtohl(disk.capacity);
	host.totalCount = sceNetNtohl(disk.totalCount);
	host.syncedCount = sceNetNtohl(disk.syncedCount);
	host.deferredCount = sceNetNtohl(disk.deferredCount);
	sceClibMemcpy_safe(host.serverTag, disk.serverTag, 0x100u);

	if (host.totalCount - host.syncedCount == host.deferredCount) {
		req->Reset();
		return 0;
	}

	bool hasTag = false;
	uint8_t tagBuf[0xA0];
	ret = GetServerTag(handle, &hasTag, tagBuf);
	if (ret >= 0) {
		if (!hasTag) {
			req->Reset();
			return 0;
		}
		ret = req->SetCommSign(tagBuf);
	}

	if (ret >= 0) {
		int curIdx = -1;
		for (;;) {
			uint32_t nextIdx = (curIdx == -1) ? 0u : static_cast<uint32_t>(curIdx + 1);
			TrophyTransSlotHeader hdr;
			if (nextIdx < m_capacity) {
				ret = ReadSlotHeader(handle, nextIdx, &hdr);
				if (ret >= 0)
					curIdx = static_cast<int>(nextIdx);
			} else {
				curIdx = -1;
				hdr.slotIndex = -1;
				hdr.transType = -1;
				hdr.synced = 0;
				hdr.deferred = 0;
				ret = 0;
			}
			if (ret < 0)
				break;

			if (curIdx != -1 && hdr.transType > 0) {
				if (hdr.transType == 1 && !hdr.synced && !hdr.deferred) {
					TrophyTransRegisterEntry reg;
					reg.Init();
					ret = ReadRegisterEntry(handle,
								static_cast<uint32_t>(curIdx),
								&reg);
					if (ret < 0)
						break;
					ret = req->AddRegisterTrans(&reg);
					if (ret < 0)
						break;
				} else if (hdr.transType == 2 && !hdr.synced && !hdr.deferred) {
					TrophyTransUnlockEntry unl;
					unl.Init();
					ret = ReadUnlockEntry(handle,
							      static_cast<uint32_t>(curIdx),
							      &unl);
					if (ret < 0)
						break;
					ret = req->AddUnlockTrans(&unl);
					if (ret < 0)
						break;
				}
			}

			if (curIdx == -1)
				return 0;
		}
	}

	req->Reset();
	return ret;
}

int TrophyTransDataFile::MarkSlotSynced(TrophyHandle *handle, uint32_t slotIndex,
					uint32_t expectedType, uint32_t *ioHeaderFields,
					bool *outMarked)
{
	TrophyTransSlotDisk disk;
	TrophyTransSlotDisk host;
	sceClibMemset(&host, 0, sizeof(host));
	*outMarked = false;

	int ret = ReadRecord(handle, m_slotsSection, slotIndex, 0, &disk, sizeof(disk));
	if (ret >= 0) {
		unpackTransSlot(&disk, &host);
		if (host.slotIndex != slotIndex) {
			ret = -2141907316; /* 0x8055168C */
		} else if (host.transType != expectedType) {
			ret = -2141907308; /* 0x80551694 */
		} else {
			uint32_t fmtFlags = 0;
			ret = GetFormatFlags(&fmtFlags);
			if (ret >= 0) {
				if (fmtFlags == 0x10000u && host.transType == 1u)
					host.body.reg.flags &= 0x8000u;
				ret = 0;
			}
		}
	}
	if (ret < 0)
		return ret;

	if ((host.stateFlags & 2u) != 0)
		return -2141907295; /* 0x805516A1 */

	if ((host.stateFlags & 1u) == 0) {
		host.stateFlags |= 1u;
		ioHeaderFields[2] += 1u;
		if (host.transType == 1u || host.transType == 2u)
			*outMarked = true;
	}

	if (host.slotIndex != slotIndex)
		return -2141907452; /* 0x80551604 */

	packTransSlot(&host, &disk);
	ret = WriteRecord(handle, m_slotsSection, slotIndex, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTransDataFile::ApplySyncResults(TrophyHandle *handle,
					  TrophySyncTitleResultBase *result,
					  TrophyTransCounts *outRemaining,
					  NpTrophyFlagArray *outSyncedTrophies)
{
	sceClibMemset(outSyncedTrophies, 0, sizeof(*outSyncedTrophies));
	uint32_t count = result->GetPairedTransCount();

	TrophyTransHeaderDisk disk;
	TrophyTransHeaderDisk host;
	int ret = ReadRecord(handle, m_headerSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;

	sceClibMemset(&host, 0, sizeof(host));
	sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
	uint32_t headerFields[4];
	headerFields[0] = sceNetNtohl(disk.capacity);
	headerFields[1] = sceNetNtohl(disk.totalCount);
	headerFields[2] = sceNetNtohl(disk.syncedCount);
	headerFields[3] = sceNetNtohl(disk.deferredCount);
	sceClibMemcpy_safe(host.serverTag, disk.serverTag, 0x100u);

	for (uint32_t i = 0; i < count; i++) {
		TrophyTransBatchEntry entry;
		bool accepted = false;
		bool marked = false;
		ret = result->GetPairedTransStatus(i, &entry, &accepted);
		if (ret < 0)
			return ret;

		if ((entry.transType == 1 || entry.transType == 2) && accepted) {
			ret = MarkSlotSynced(handle, static_cast<uint32_t>(entry.slotIndex),
					     static_cast<uint32_t>(entry.transType),
					     headerFields, &marked);
			if (ret < 0)
				return ret;
		}
		if (marked && entry.transType == 2) {
			outSyncedTrophies->flagBits[entry.trophyId >> 5] |=
				(1u << (entry.trophyId & 31));
		}
	}

	ret = WriteHeaderCounts(handle, headerFields);
	if (ret < 0)
		return ret;

	outRemaining->pendingCount = headerFields[1] - headerFields[2] - headerFields[3];
	outRemaining->deferredCount = headerFields[3];
	return 0;
}

int TrophyTransDataFile::CreateSimple(TrophyHandle *handle, const char *path, int flags,
				      SceMode mode, const TrophyTransCreateParams *params)
{
	static const TrophyRecordSectionSpec kTransSections[2] = {
		{ 0x100u, 0x140u, 1u, 1u, 0, TrophyTransDataFile::InitHeaderSectionCallback, NULL },
		{ 0x200u, 0x0A0u, 1u, 0u, 0, TrophyTransDataFile::InitSlotSectionCallback, NULL },
	};
	TrophyRecordSectionSpec specs[2];
	sceClibMemcpy_safe(specs, kTransSections, sizeof(specs));

	TrophyTransSectionInitCtx ctx;
	ctx.formatFlags = params->formatFlags;
	ctx.openPsId = params->openPsId;
	ctx.accountCache = params->accountCache;
	ctx.commId = params->commId;
	ctx.serverTag = params->serverTag;
	ctx.initialSequence = params->initialSequence;
	ctx.initialJournalState = params->initialJournalState;
	ctx.capacity = params->capacity;

	specs[0].initUserCtx = &ctx;
	specs[1].recordCount = ctx.capacity;
	specs[1].initUserCtx = &ctx;

	TrophyJournaledCreateParams jparams;
	jparams.initialSequence = ctx.initialSequence;
	jparams.formatVersion = TROPHY_FORMAT_VERSION_V1_1;
	jparams.formatFlags = ctx.formatFlags;
	jparams.openPsId = ctx.openPsId;
	jparams.accountCache = ctx.accountCache;
	jparams.initialJournalState = ctx.initialJournalState;

	int ret = TrophyJournaledRecordFile::Create(handle, path, flags, mode,
						    specs, 2, &jparams, 1024);
	if (ret < 0)
		return ret;
	ret = LoadSectionsAndVerifyCommId(handle, ctx.commId);
	if (ret >= 0)
		return 0;
	if (IsOpen())
		Close();
	return ret;
}

int TrophyTransDataFile::Create(TrophyHandle *handle, const char *path, int flags, SceMode mode,
				const TrophyTransCreateParams *params)
{
	if (params->serverTag == NULL)
		return -2141907452; /* 0x80551604 */
	TrophyTransCreateParams local = *params;
	local.initialJournalState = 1;
	return CreateSimple(handle, path, flags, mode, &local);
}

int TrophyTransDataFile::CreateMigrated(TrophyHandle *handle, const char *path, int flags,
					SceMode mode, TrophyTransDataFile *oldFile,
					const TrophyTransMigrateParams *params)
{
	TrophyJournalState journal;
	int ret = oldFile->GetJournal(handle, &journal);
	if (ret < 0)
		return ret;
	if (journal.state != 0)
		return -2141907452; /* 0x80551604 */
	if (params->serverTag == NULL)
		return -2141907452; /* 0x80551604 */

	TrophyTransCreateParams cparams;
	cparams.formatFlags = params->formatFlags;
	cparams.openPsId = params->openPsId;
	cparams.accountCache = params->accountCache;
	cparams.commId = params->commId;
	cparams.serverTag = params->serverTag;
	cparams.initialSequence = journal.sequence + 1;
	cparams.initialJournalState = 2;
	cparams.capacity = params->capacity;

	ret = CreateSimple(handle, path, flags, mode, &cparams);
	if (ret < 0)
		return ret;

	uint32_t slot = 0;
	while (slot < oldFile->m_capacity) {
		TrophyTransSlotHeader hdr;
		ret = oldFile->ReadSlotHeader(handle, slot, &hdr);
		if (ret < 0)
			break;
		if (hdr.transType == 1) {
			TrophyTransRegisterEntry reg;
			ret = oldFile->ReadRegisterEntry(handle, slot, &reg);
			if (ret < 0)
				break;
			ret = WriteRegisterEntry(handle, &reg);
			if (ret < 0)
				break;
		} else if (hdr.transType == 2) {
			TrophyTransUnlockEntry unl;
			ret = oldFile->ReadUnlockEntry(handle, slot, &unl);
			if (ret < 0)
				break;
			ret = WriteUnlockEntry(handle, &unl);
			if (ret < 0)
				break;
		}
		++slot;
	}
	if (ret >= 0)
		return 0;
	if (IsOpen())
		Close();
	return ret;
}

/* =========================================================================
 * TRPTITLE.DAT creation, migration, and dirty-cache helpers (Wave 9)
 * ========================================================================= */

__attribute__((noinline)) void npTrophyPackBitset128(uint8_t *packed,
						     const NpTrophyFlagArray *bits)
{
	sceClibMemset(packed, 0, 0x20u);
	for (int i = 0; i < 128; i++) {
		if ((bits->flagBits[i >> 5] & (1u << (i & 31))) != 0)
			packed[i / 8] |= static_cast<uint8_t>(1u << (i % 8));
	}
}

__attribute__((noinline)) void npTrophyPackBitset32(uint8_t *packed, uint32_t mask)
{
	sceClibMemset(packed, 0, 0x10u);
	for (int i = 0; i < 32; i++) {
		if ((mask & (1u << i)) != 0)
			packed[i / 8] |= static_cast<uint8_t>(1u << (i % 8));
	}
}

static inline void packBitset128(uint8_t *packed, const NpTrophyFlagArray *bits)
{
	npTrophyPackBitset128(packed, bits);
}

static inline void packBitset32(uint8_t *packed, uint32_t mask)
{
	npTrophyPackBitset32(packed, mask);
}

static void packTitleProgress(const TrophyTitleProgressDisk *src, TrophyTitleProgressDisk *dst)
{
	sceClibMemset(dst, 0, sizeof(*dst));
	dst->progressRevision = sceNetHtonll(src->progressRevision);
	dst->revisionReserve = sceNetHtonll(src->revisionReserve);
	dst->lastCommitSecure = sceNetHtonll(src->lastCommitSecure);
	dst->lastCommitLocal = sceNetHtonll(src->lastCommitLocal);
	dst->installedSecure = sceNetHtonll(src->installedSecure);
	dst->installedLocal = sceNetHtonll(src->installedLocal);
	dst->lastModifiedSecure = sceNetHtonll(src->lastModifiedSecure);
	dst->lastModifiedLocal = sceNetHtonll(src->lastModifiedLocal);
	dst->lastUnlockedSecure = sceNetHtonll(src->lastUnlockedSecure);
	dst->lastUnlockedLocal = sceNetHtonll(src->lastUnlockedLocal);
	dst->lastSyncedSecure = sceNetHtonll(src->lastSyncedSecure);
	dst->flags = sceNetHtonl(src->flags);
	sceClibMemcpy_safe(dst->unlockedMask, src->unlockedMask, sizeof(dst->unlockedMask));
}

static inline __attribute__((always_inline)) void unpackTitleProgress(const TrophyTitleProgressDisk *src, TrophyTitleProgressDisk *dst)
{
	sceClibMemset(dst, 0, sizeof(*dst));
	dst->progressRevision = sceNetNtohll(src->progressRevision);
	dst->revisionReserve = sceNetNtohll(src->revisionReserve);
	dst->lastCommitSecure = sceNetNtohll(src->lastCommitSecure);
	dst->lastCommitLocal = sceNetNtohll(src->lastCommitLocal);
	dst->installedSecure = sceNetNtohll(src->installedSecure);
	dst->installedLocal = sceNetNtohll(src->installedLocal);
	dst->lastModifiedSecure = sceNetNtohll(src->lastModifiedSecure);
	dst->lastModifiedLocal = sceNetNtohll(src->lastModifiedLocal);
	dst->lastUnlockedSecure = sceNetNtohll(src->lastUnlockedSecure);
	dst->lastUnlockedLocal = sceNetNtohll(src->lastUnlockedLocal);
	dst->lastSyncedSecure = sceNetNtohll(src->lastSyncedSecure);
	dst->flags = sceNetNtohl(src->flags);
	sceClibMemcpy_safe(dst->unlockedMask, src->unlockedMask, sizeof(dst->unlockedMask));
}

/* Note: TrophyGroupProgressDisk, TrophyGroupMetaDisk, TrophyEntryMetaDisk,
 * and TrophyUnlockRecordDisk are defined above near line 1877. */

struct TrophyTitleMetaWriteLayout {
	char commIdStr[16];		/* +0x00 */
	uint64_t trophySetVersion;	/* +0x10 */
	uint8_t reserve18[8];		/* +0x18 */
	uint32_t confVersion;		/* +0x20 */
	uint32_t trophySetVerU32;	/* +0x24 */
	uint32_t titleFlags;		/* +0x28 */
	uint32_t reserve2C;		/* +0x2C */
	uint8_t allMask[32];		/* +0x30 */
	uint8_t hiddenMask[32];		/* +0x50 */
	uint8_t platinumMask[32];	/* +0x70 */
	uint8_t goldMask[32];		/* +0x90 */
	uint8_t silverMask[32];		/* +0xB0 */
	uint8_t bronzeMask[32];		/* +0xD0 */
	uint8_t groupMask[16];		/* +0xF0 */
	uint8_t trailingReserve[32];	/* +0x100 */
};

struct TrophyTitleSectionInitCtx {
	uint32_t formatFlags;		/* +0x00 */
	const SceKernelOpenPsId *openPsId; /* +0x04 */
	TrophyAccountCache *accountCache;  /* +0x08 */
	const TrophyCommId *commId;	/* +0x0C */
	uint64_t initialSequence;	/* +0x10 */
	uint64_t progressRevision;	/* +0x18 */
	uint64_t trophySetVersion;	/* +0x20 */
	uint32_t initialJournalState;	/* +0x28 */
	const TrophyConfMeta *confMeta;	/* +0x2C */
	uint32_t titleFlags;		/* +0x30 */
	const TrophyConfData *confData;	/* +0x34 */
	const TrophyDualTick *installTick; /* +0x38 */
	const TrophyDualTick *modifiedTick; /* +0x3C */
};

static int initConfMetaCallback(void *recordBuf, SceSize recordSize,
				uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	(void)recordIndex;
	const TrophyTitleSectionInitCtx *ctx =
		static_cast<const TrophyTitleSectionInitCtx *>(userCtx);
	const TrophyConfMeta *meta = ctx->confMeta;
	if (meta->sourceType != 1 && meta->sourceType != 2)
		return NP_TROPHY_ERR_GENERIC;

	TrophyConfMetaDisk *dst = static_cast<TrophyConfMetaDisk *>(recordBuf);
	sceClibMemset(dst, 0, sizeof(*dst));
	dst->sourceType = sceNetHtonl(meta->sourceType);
	dst->formatReserve = sceNetHtonl(meta->sourceType);
	sceClibMemcpy_safe(dst->sha1, meta->sha1.bytes, 20);
	dst->confVersion = sceNetHtonl(meta->confVersion);
	return 0;
}

static int initTitleIdCallback(void *recordBuf, SceSize recordSize,
			       uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	(void)recordIndex;
	(void)userCtx;
	sceClibMemset(recordBuf, 0, 0x30u);
	return 0;
}

static int initTitleMetaCallback(void *recordBuf, SceSize recordSize,
				 uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	(void)recordIndex;
	const TrophyTitleSectionInitCtx *ctx =
		static_cast<const TrophyTitleSectionInitCtx *>(userCtx);
	const TrophyConfData *conf = ctx->confData;

	TrophyTitleMetaWriteLayout host;
	sceClibMemset(&host, 0, sizeof(host));
	int ret = formatCommIdField(host.commIdStr, ctx->commId);
	if (ret < 0)
		return ret;
	host.trophySetVersion = ctx->trophySetVersion;
	host.confVersion = conf->GetConfVersion();
	host.trophySetVerU32 = conf->GetTrophySetVersion();
	uint32_t tf = 0;
	if ((ctx->titleFlags & 1u) != 0)
		tf |= 1u;
	if ((ctx->titleFlags & 2u) != 0)
		tf |= 2u;
	if ((ctx->titleFlags & 0x10u) != 0)
		tf |= 0x10u;
	if ((ctx->titleFlags & 0x20u) != 0)
		tf |= 0x20u;
	if ((ctx->titleFlags & 0x100u) != 0)
		tf |= 0x100u;
	if ((ctx->titleFlags & 0x200u) != 0)
		tf |= 0x200u;
	host.titleFlags = tf;

	NpTrophyFlagArray bits;
	ret = conf->GetAllTrophyBitset(&bits, NULL);
	if (ret < 0)
		return ret;
	packBitset128(host.allMask, &bits);
	ret = conf->GetHiddenTrophyBitset(&bits, NULL);
	if (ret < 0)
		return ret;
	packBitset128(host.hiddenMask, &bits);
	ret = conf->GetGradeTrophyBitset(1, &bits, NULL);
	if (ret < 0)
		return ret;
	packBitset128(host.platinumMask, &bits);
	ret = conf->GetGradeTrophyBitset(2, &bits, NULL);
	if (ret < 0)
		return ret;
	packBitset128(host.goldMask, &bits);
	ret = conf->GetGradeTrophyBitset(3, &bits, NULL);
	if (ret < 0)
		return ret;
	packBitset128(host.silverMask, &bits);
	ret = conf->GetGradeTrophyBitset(4, &bits, NULL);
	if (ret < 0)
		return ret;
	packBitset128(host.bronzeMask, &bits);
	if (conf->SupportsGroups()) {
		uint32_t gmask = 0;
		ret = conf->GetGroupBitset(&gmask, NULL);
		if (ret < 0)
			return ret;
		packBitset32(host.groupMask, gmask);
	}

	TrophyTitleMetaWriteLayout *dst = static_cast<TrophyTitleMetaWriteLayout *>(recordBuf);
	sceClibMemset(dst, 0, sizeof(*dst));
	sceClibMemcpy_safe(dst->commIdStr, host.commIdStr, sizeof(host.commIdStr));
	dst->trophySetVersion = sceNetHtonll(host.trophySetVersion);
	dst->confVersion = sceNetHtonl(host.confVersion);
	dst->trophySetVerU32 = sceNetHtonl(host.trophySetVerU32);
	dst->titleFlags = sceNetHtonl(host.titleFlags);
	sceClibMemcpy_safe(dst->allMask, host.allMask, 0xD0u);
	return 0;
}

static int initGroupMetaCallback(void *recordBuf, SceSize recordSize,
				 uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	const TrophyTitleSectionInitCtx *ctx =
		static_cast<const TrophyTitleSectionInitCtx *>(userCtx);
	int groupId = (recordIndex == 0) ? -1 : static_cast<int>(recordIndex) - 1;
	NpTrophyFlagArray bits;
	int ret = ctx->confData->GetGroupTrophyBitset(groupId, &bits, NULL);
	if (ret < 0)
		return ret;
	TrophyGroupMetaDisk *dst = static_cast<TrophyGroupMetaDisk *>(recordBuf);
	sceClibMemset(dst, 0, sizeof(*dst));
	dst->groupId = sceNetHtonl(static_cast<uint32_t>(groupId));
	packBitset128(dst->allMask, &bits);
	return 0;
}

static int initTrophyMetaCallback(void *recordBuf, SceSize recordSize,
				  uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	const TrophyTitleSectionInitCtx *ctx =
		static_cast<const TrophyTitleSectionInitCtx *>(userCtx);
	const TrophyConfData *conf = ctx->confData;
	TrophyConfEntry *entry = NULL;
	int ret = conf->GetTrophy(recordIndex, &entry);
	if (ret < 0)
		return ret;

	TrophyEntryMetaDisk *dst = static_cast<TrophyEntryMetaDisk *>(recordBuf);
	sceClibMemset(dst, 0, sizeof(*dst));
	dst->trophyId = sceNetHtonl(recordIndex);
	dst->grade = sceNetHtonl(static_cast<uint32_t>(entry->GetGrade()));
	dst->flags = sceNetHtonl(entry->IsHidden() ? 1u : 0u);
	dst->platinumLinkId = sceNetHtonl(static_cast<uint32_t>(entry->GetPlatinumId()));
	uint32_t groupId = 0xFFFFFFFFu;
	if (conf->SupportsGroups())
		groupId = static_cast<uint32_t>(entry->GetGroupId());
	dst->groupId = sceNetHtonl(groupId);
	if (entry->GetGrade() == 1) {
		NpTrophyFlagArray req;
		ret = conf->GetPlatinumTargetBitset(recordIndex, &req, NULL);
		if (ret < 0)
			return ret;
		packBitset128(dst->platinumReqMask, &req);
	}
	return 0;
}

static int initTitleProgressCallback(void *recordBuf, SceSize recordSize,
				     uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	(void)recordIndex;
	const TrophyTitleSectionInitCtx *ctx =
		static_cast<const TrophyTitleSectionInitCtx *>(userCtx);
	TrophyTitleProgressDisk host;
	sceClibMemset(&host, 0, sizeof(host));
	host.progressRevision = ctx->progressRevision;
	host.installedSecure = ctx->installTick->secureTick.tick;
	host.installedLocal = ctx->installTick->localTick.tick;
	host.lastModifiedSecure = ctx->modifiedTick->secureTick.tick;
	host.lastModifiedLocal = ctx->modifiedTick->localTick.tick;
	packTitleProgress(&host, static_cast<TrophyTitleProgressDisk *>(recordBuf));
	return 0;
}

static int initGroupProgressCallback(void *recordBuf, SceSize recordSize,
				     uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	(void)userCtx;
	int groupId = (recordIndex == 0) ? -1 : static_cast<int>(recordIndex) - 1;
	TrophyGroupProgressDisk tmp;
	sceClibMemset(&tmp, 0, sizeof(tmp));
	if (groupId == -1)
		tmp.groupId = 0xFFFFFFFFu;
	else if (groupId < 0)
		tmp.groupId = 0xFFFFFFFEu;
	else
		tmp.groupId = static_cast<uint32_t>(groupId);
	TrophyGroupProgressDisk *dst = static_cast<TrophyGroupProgressDisk *>(recordBuf);
	sceClibMemset(dst, 0, sizeof(*dst));
	dst->groupId = sceNetHtonl(tmp.groupId);
	dst->lastUnlockedSecure = sceNetHtonll(tmp.lastUnlockedSecure);
	dst->lastUnlockedLocal = sceNetHtonll(tmp.lastUnlockedLocal);
	for (unsigned int i = 0; i < 32; i++)
		dst->unlockedMask[i] = tmp.unlockedMask[i];
	return 0;
}

static int initTrophyUnlockCallback(void *recordBuf, SceSize recordSize,
				    uint32_t recordIndex, void *userCtx)
{
	(void)recordSize;
	(void)userCtx;
	TrophyUnlockRecordDisk *dst = static_cast<TrophyUnlockRecordDisk *>(recordBuf);
	sceClibMemset(dst, 0, sizeof(*dst));
	dst->trophyId = sceNetHtonl(recordIndex);
	return 0;
}

void TrophyProgressDirtyCache::Init()
{
	dirty = 0;
	bumpRevision = 0;
	deferredCount = 0;
	unlockedMask.flagBits[0] = 0;
	unlockedMask.flagBits[1] = 0;
	unlockedMask.flagBits[2] = 0;
	unlockedMask.flagBits[3] = 0;
	lastUnlockedTick.Clear();
	lastSyncedTick.Clear();
	serverTimestamp = 0;
	for (int i = 0; i < 33; i++) {
		groups[i].groupId = -2;
		groups[i].unlockedMask.flagBits[0] = 0;
		groups[i].unlockedMask.flagBits[1] = 0;
		groups[i].unlockedMask.flagBits[2] = 0;
		groups[i].unlockedMask.flagBits[3] = 0;
		groups[i].lastUnlockedTick.Clear();
	}
}

int TrophyTitleDataFile::LoadDirtyCache(TrophyHandle *handle, const uint32_t *groupMask,
					TrophyProgressDirtyCache *outCache)
{
	TrophyTitleProgressDisk disk;
	TrophyTitleProgressDisk host;
	int ret = ReadRecord(handle, m_progressSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	unpackTitleProgress(&disk, &host);

	outCache->deferredCount = host.flags;
	outCache->lastUnlockedTick.secureTick.tick = host.lastUnlockedSecure;
	outCache->lastUnlockedTick.localTick.tick = host.lastUnlockedLocal;
	outCache->lastSyncedTick.secureTick.tick = host.lastSyncedSecure;
	outCache->serverTimestamp = 0;
	unpackBitset128(host.unlockedMask, &outCache->unlockedMask);

	for (int g = -1; g < 32; g++) {
		int idx = g + 1;
		if (g != -1 && (groupMask == NULL || (*groupMask & (1u << g)) == 0)) {
			outCache->groups[idx].groupId = -2;
			continue;
		}
		TrophyGroupProgressDisk gdisk;
		ret = ReadRecord(handle, m_groupProgressSection, static_cast<uint32_t>(idx),
				 0, &gdisk, sizeof(gdisk));
		if (ret < 0)
			return ret;
		if (sceNetNtohl(gdisk.groupId) != static_cast<uint32_t>(g))
			return -2141907316; /* 0x8055168C */
		outCache->groups[idx].groupId = g;
		outCache->groups[idx].lastUnlockedTick.secureTick.tick =
			sceNetNtohll(gdisk.lastUnlockedSecure);
		outCache->groups[idx].lastUnlockedTick.localTick.tick =
			sceNetNtohll(gdisk.lastUnlockedLocal);
		unpackBitset128(gdisk.unlockedMask, &outCache->groups[idx].unlockedMask);
	}
	return 0;
}

int TrophyTitleDataFile::FlushDirtyCache(TrophyHandle *handle,
					 const TrophyProgressDirtyCache *cache)
{
	if (cache->dirty == 0)
		return 0;
	for (int g = -1; g < 32; g++) {
		int idx = g + 1;
		if (cache->groups[idx].groupId == -2)
			continue;
		TrophyGroupProgressDisk gdisk;
		int ret = ReadRecord(handle, m_groupProgressSection, static_cast<uint32_t>(idx),
				     0, &gdisk, sizeof(gdisk));
		if (ret < 0)
			return ret;
		if (sceNetNtohl(gdisk.groupId) != static_cast<uint32_t>(g))
			return -2141907316; /* 0x8055168C */
		gdisk.lastUnlockedSecure =
			sceNetHtonll(cache->groups[idx].lastUnlockedTick.secureTick.tick);
		gdisk.lastUnlockedLocal =
			sceNetHtonll(cache->groups[idx].lastUnlockedTick.localTick.tick);
		packBitset128(gdisk.unlockedMask, &cache->groups[idx].unlockedMask);
		ret = WriteRecord(handle, m_groupProgressSection, static_cast<uint32_t>(idx),
				  0, &gdisk, sizeof(gdisk));
		if (ret < 0)
			return ret;
	}
	TrophyTitleProgressDisk disk;
	TrophyTitleProgressDisk host;
	int ret = ReadRecord(handle, m_progressSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	unpackTitleProgress(&disk, &host);
	if (cache->bumpRevision != 0)
		host.progressRevision++;
	host.flags = cache->deferredCount;
	host.lastUnlockedSecure = cache->lastUnlockedTick.secureTick.tick;
	host.lastUnlockedLocal = cache->lastUnlockedTick.localTick.tick;
	packBitset128(host.unlockedMask, &cache->unlockedMask);
	if (host.lastSyncedSecure != cache->lastSyncedTick.secureTick.tick)
		host.lastSyncedSecure = cache->lastSyncedTick.secureTick.tick;
	packTitleProgress(&host, &disk);
	return WriteRecord(handle, m_progressSection, 0, 0, &disk, sizeof(disk));
}

void TrophyProgressDirtyCache::ResetUnlocked()
{
	lastUnlockedTick.Clear();
	deferredCount = 0;
	unlockedMask.flagBits[0] = 0;
	unlockedMask.flagBits[1] = 0;
	unlockedMask.flagBits[2] = 0;
	unlockedMask.flagBits[3] = 0;
	lastSyncedTick.Clear();
	for (int i = 0; i < 33; i++) {
		groups[i].unlockedMask.flagBits[0] = 0;
		groups[i].unlockedMask.flagBits[1] = 0;
		groups[i].unlockedMask.flagBits[2] = 0;
		groups[i].unlockedMask.flagBits[3] = 0;
		groups[i].lastUnlockedTick.Clear();
	}
	bumpRevision = 1;
}

void TrophyProgressDirtyCache::ApplyTrophy(const TrophyEntryStaticMeta *meta,
					   const TrophyUnlockRecord *unlock)
{
	uint32_t wordIdx = static_cast<uint32_t>(meta->trophyId) >> 5;
	uint32_t bit = 1u << (static_cast<uint32_t>(meta->trophyId) & 31u);
	uint32_t cur = unlockedMask.flagBits[wordIdx];
	if (unlock->unlocked != 0) {
		if ((cur & bit) == 0)
			unlockedMask.flagBits[wordIdx] = cur | bit;
		bumpRevision = 1;
		bool newer;
		if (lastUnlockedTick.secureTick.tick == unlock->unlockedSecureTick.tick)
			newer = lastUnlockedTick.localTick.tick < unlock->unlockedLocalTick.tick;
		else
			newer = lastUnlockedTick.secureTick.tick < unlock->unlockedSecureTick.tick;
		if (newer) {
			lastUnlockedTick.secureTick = unlock->unlockedSecureTick;
			lastUnlockedTick.localTick = unlock->unlockedLocalTick;
		}
		if ((unlock->flags & 0x8000u) != 0)
			deferredCount++;
	} else if ((cur & bit) != 0) {
		bumpRevision = 1;
		unlockedMask.flagBits[wordIdx] = cur & ~bit;
	}

	if (meta->groupId != -2) {
		for (int i = 0; i < 33; i++) {
			if (groups[i].groupId != meta->groupId)
				continue;
			uint32_t gcur = groups[i].unlockedMask.flagBits[wordIdx];
			if (unlock->unlocked != 0) {
				if ((gcur & bit) == 0)
					groups[i].unlockedMask.flagBits[wordIdx] = gcur | bit;
				bool gnewer;
				if (groups[i].lastUnlockedTick.secureTick.tick ==
				    unlock->unlockedSecureTick.tick)
					gnewer = groups[i].lastUnlockedTick.localTick.tick <
						 unlock->unlockedLocalTick.tick;
				else
					gnewer = groups[i].lastUnlockedTick.secureTick.tick <
						 unlock->unlockedSecureTick.tick;
				if (gnewer) {
					groups[i].lastUnlockedTick.secureTick =
						unlock->unlockedSecureTick;
					groups[i].lastUnlockedTick.localTick =
						unlock->unlockedLocalTick;
				}
			} else if ((gcur & bit) != 0) {
				groups[i].unlockedMask.flagBits[wordIdx] = gcur & ~bit;
			}
			break;
		}
	}
	dirty = 1;
}

int TrophyTitleDataFile::WriteTrophyUnlock(TrophyHandle *handle,
					   const TrophyEntryStaticMeta *meta,
					   const TrophyUnlockRecord *unlock, uint32_t options,
					   TrophyProgressDirtyCache *cache)
{
	TrophyUnlockRecordDisk disk;
	sceClibMemset(&disk, 0, sizeof(disk));
	disk.trophyId = static_cast<uint32_t>(meta->trophyId);

	uint32_t state = 0;
	uint32_t flags = 0;
	uint64_t secTick = 0;
	uint64_t locTick = 0;

	if (unlock->unlocked != 0) {
		state = (unlock->syncedFlag != 0) ? 0x11u : 0x01u;
		if ((unlock->flags & ~0xF000u) != 0)
			return -2141907452; /* 0x80551604 */
		if ((unlock->flags & 0x1000u) != 0)
			flags |= 0x1000u;
		if ((unlock->flags & 0x2000u) != 0)
			flags |= 0x2000u;
		if ((unlock->flags & 0x4000u) != 0)
			flags |= 0x4000u;
		if ((unlock->flags & 0x8000u) != 0)
			flags |= 0x8000u;
		secTick = unlock->unlockedSecureTick.tick;
		locTick = unlock->unlockedLocalTick.tick;
		cache->ApplyTrophy(meta, unlock);
	} else {
		if (unlock->flags != 0 || unlock->unlockedSecureTick.tick != 0 ||
		    unlock->unlockedLocalTick.tick != 0)
			return -2141907452; /* 0x80551604 */
		NpTrophyFlagArray allMask;
		int ret = ReadAllGradeMasks(handle, &allMask);
		if (ret < 0)
			return ret;
		cache->ResetUnlocked();
		for (int i = 0; i < 128; i++) {
			if ((allMask.flagBits[i >> 5] & (1u << (i & 31))) == 0 ||
			    i == meta->trophyId)
				continue;
			TrophyEntryStaticMeta ometa;
			ret = ReadTrophyStaticMeta(handle, i, &ometa);
			if (ret < 0)
				return ret;
			TrophyUnlockRecord orec;
			ret = ReadTrophyUnlockRecord(handle, i, &orec);
			if (ret < 0)
				return ret;
			cache->ApplyTrophy(&ometa, &orec);
		}
	}

	if ((options & 1u) != 0)
		return 0;
	int expectedId = (meta->trophyId >= 0) ? meta->trophyId : -1;
	if (disk.trophyId != static_cast<uint32_t>(expectedId))
		return -2141907452; /* 0x80551604 */

	TrophyUnlockRecordDisk outDisk;
	sceClibMemset(&outDisk, 0, sizeof(outDisk));
	outDisk.trophyId = sceNetHtonl(disk.trophyId);
	outDisk.unlocked = sceNetHtonl(state);
	outDisk.flags = sceNetHtonl(flags);
	outDisk.unlockedSecureTick = sceNetHtonll(secTick);
	outDisk.unlockedLocalTick = sceNetHtonll(locTick);
	int ret = WriteRecord(handle, m_trophyUnlockSection,
			      static_cast<uint32_t>(meta->trophyId), 0, &outDisk,
			      sizeof(outDisk));
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyTitleDataFile::UnlockTrophyInternal(TrophyHandle *handle,
					      const TrophyUnlockRequest *req,
					      const TrophyEntryStaticMeta *meta, uint32_t options,
					      TrophyProgressDirtyCache *cache,
					      TrophyUnlockDelta *outDelta)
{
	TrophyUnlockRecord rec;
	sceClibMemset(&rec, 0, sizeof(rec));
	int ret = ReadTrophyUnlockRecord(handle, meta->trophyId, &rec);
	if (ret < 0)
		return ret;
	bool hasAccount = false;
	ret = req->accountCache->HasAccount(&hasAccount);
	if (ret < 0)
		return ret;
	if (rec.unlocked != 0)
		return -2141907441; /* 0x8055160F */

	rec.unlocked = 1;
	rec.flags = hasAccount ? (rec.flags | 0x2000u) : (rec.flags | 0x1000u);
	if (req->offlineFlag != 0)
		rec.flags |= 0x4000u;
	if (req->deferredFlag != 0)
		rec.flags |= 0x8000u;
	rec.unlockedSecureTick = req->ticks->secureTick;
	rec.unlockedLocalTick = req->ticks->localTick;
	ret = WriteTrophyUnlock(handle, meta, &rec, options, cache);
	if (ret < 0)
		return ret;

	if (outDelta != NULL) {
		sceClibMemset(outDelta, 0, sizeof(*outDelta));
		outDelta->trophyId = meta->trophyId;
		outDelta->unlocked = 1;
		outDelta->unlockedOffline = ((rec.flags & 0x4000u) != 0) ? 1 : 0;
		outDelta->unlockedDeferred = ((rec.flags & 0x8000u) != 0) ? 1 : 0;
		outDelta->secureTick = rec.unlockedSecureTick;
		outDelta->localTick = rec.unlockedLocalTick;
		outDelta->grade = meta->grade;
	}
	return 0;
}

int TrophyTitleDataFile::UnlockTrophy(TrophyHandle *handle, const TrophyUnlockRequest *req,
				      uint32_t options, TrophyUnlockDelta *outTrophyDelta,
				      TrophyUnlockDelta *outPlatinumDelta)
{
	TrophyProgressDirtyCache cache;
	cache.Init();
	TrophyEntryStaticMeta meta;
	int ret = ReadTrophyStaticMeta(handle, req->trophyId, &meta);
	if (ret < 0)
		return ret;
	if (meta.grade == 1)
		return -2141907440; /* 0x80551610 */

	if (meta.groupId == -2) {
		ret = LoadDirtyCache(handle, NULL, &cache);
	} else {
		uint32_t gmask = 0;
		if (meta.groupId != -1)
			gmask |= (1u << meta.groupId);
		ret = LoadDirtyCache(handle, &gmask, &cache);
	}
	if (ret < 0)
		return ret;

	ret = UnlockTrophyInternal(handle, req, &meta, options, &cache, outTrophyDelta);
	if (ret < 0)
		return ret;

	sceClibMemset(outPlatinumDelta, 0, sizeof(*outPlatinumDelta));
	outPlatinumDelta->trophyId = -1;
	if (meta.platinumLinkId != -1) {
		if ((options & 1u) != 0)
			return 0;
		TrophyEntryStaticMeta pmeta;
		ret = ReadTrophyStaticMeta(handle, meta.platinumLinkId, &pmeta);
		if (ret < 0)
			return ret;
		bool anyReq = false;
		bool allUnlocked = true;
		for (int i = 0; i < 128; i++) {
			uint32_t wordIdx = static_cast<uint32_t>(i) >> 5;
			uint32_t bit = 1u << (static_cast<uint32_t>(i) & 31u);
			if ((pmeta.platinumReqMask.flagBits[wordIdx] & bit) != 0) {
				anyReq = true;
				if ((cache.unlockedMask.flagBits[wordIdx] & bit) == 0) {
					allUnlocked = false;
					break;
				}
			}
		}
		uint32_t pw = static_cast<uint32_t>(meta.platinumLinkId) >> 5;
		uint32_t pb = 1u << (static_cast<uint32_t>(meta.platinumLinkId) & 31u);
		if (anyReq && allUnlocked && (cache.unlockedMask.flagBits[pw] & pb) == 0) {
			uint32_t orFlags = 0;
			for (int i = 0; i < 128; i++) {
				uint32_t wordIdx = static_cast<uint32_t>(i) >> 5;
				uint32_t bit = 1u << (static_cast<uint32_t>(i) & 31u);
				if ((pmeta.platinumReqMask.flagBits[wordIdx] & bit) == 0)
					continue;
				TrophyUnlockRecord orec;
				sceClibMemset(&orec, 0, sizeof(orec));
				ret = ReadTrophyUnlockRecord(handle, i, &orec);
				if (ret < 0)
					return ret;
				if (orec.unlocked == 0)
					return -2141907456; /* 0x80551600 */
				orFlags |= orec.flags;
			}
			TrophyUnlockRequest preq;
			preq.trophyId = meta.platinumLinkId;
			preq.accountCache = req->accountCache;
			preq.ticks = req->ticks;
			preq.offlineFlag = ((orFlags & 0x4000u) != 0) ? 1 : 0;
			preq.deferredFlag = ((orFlags & 0x8000u) != 0) ? 1 : 0;
			ret = UnlockTrophyInternal(handle, &preq, &pmeta, options, &cache,
						   outPlatinumDelta);
			if (ret < 0)
				return ret;
		}
	}
	if ((options & 1u) == 0) {
		ret = FlushDirtyCache(handle, &cache);
		if (ret < 0)
			return ret;
	}
	return 0;
}

int TrophyTitleDataFile::LockTrophyInternal(TrophyHandle *handle,
					    const TrophyEntryStaticMeta *meta, uint32_t options,
					    TrophyProgressDirtyCache *cache,
					    TrophyUnlockDelta *outDelta)
{
	TrophyUnlockRecord rec;
	sceClibMemset(&rec, 0, sizeof(rec));
	int ret = ReadTrophyUnlockRecord(handle, meta->trophyId, &rec);
	if (ret < 0)
		return ret;
	if (rec.unlocked == 0)
		return -2141907426; /* 0x8055161E */

	TrophyUnlockRecord cleared;
	sceClibMemset(&cleared, 0, sizeof(cleared));
	ret = WriteTrophyUnlock(handle, meta, &cleared, options, cache);
	if (ret < 0)
		return ret;

	if (outDelta != NULL) {
		sceClibMemset(outDelta, 0, sizeof(*outDelta));
		outDelta->trophyId = meta->trophyId;
		outDelta->unlocked = 0;
		outDelta->unlockedOffline = 0;
		outDelta->unlockedDeferred = 0;
		outDelta->secureTick.tick = 0;
		outDelta->localTick.tick = 0;
		outDelta->grade = meta->grade;
	}
	return 0;
}

int TrophyTitleDataFile::LockTrophy(TrophyHandle *handle, int trophyId, uint32_t options,
				    TrophyUnlockDelta *outTrophyDelta,
				    TrophyUnlockDelta *outPlatinumDelta)
{
	TrophyProgressDirtyCache cache;
	cache.Init();
	TrophyEntryStaticMeta meta;
	int ret = ReadTrophyStaticMeta(handle, trophyId, &meta);
	if (ret < 0)
		return ret;
	if (meta.grade == 1)
		return -2141907259; /* 0x805516C5 */

	if (meta.groupId == -2) {
		ret = LoadDirtyCache(handle, NULL, &cache);
	} else {
		uint32_t gmask = 0;
		if (meta.groupId != -1)
			gmask |= (1u << meta.groupId);
		ret = LoadDirtyCache(handle, &gmask, &cache);
	}
	if (ret < 0)
		return ret;

	ret = LockTrophyInternal(handle, &meta, options, &cache, outTrophyDelta);
	if (ret < 0)
		return ret;

	sceClibMemset(outPlatinumDelta, 0, sizeof(*outPlatinumDelta));
	outPlatinumDelta->trophyId = -1;
	if (meta.platinumLinkId != -1) {
		if ((options & 1u) != 0)
			return 0;
		uint32_t pw = static_cast<uint32_t>(meta.platinumLinkId) >> 5;
		uint32_t pb = 1u << (static_cast<uint32_t>(meta.platinumLinkId) & 31u);
		if ((cache.unlockedMask.flagBits[pw] & pb) != 0) {
			TrophyEntryStaticMeta pmeta;
			ret = ReadTrophyStaticMeta(handle, meta.platinumLinkId, &pmeta);
			if (ret < 0)
				return ret;
			ret = LockTrophyInternal(handle, &pmeta, options, &cache,
						 outPlatinumDelta);
			if (ret < 0)
				return ret;
		}
	}
	if ((options & 1u) == 0) {
		ret = FlushDirtyCache(handle, &cache);
		if (ret < 0)
			return ret;
	}
	return 0;
}

int TrophyTitleDataFile::Create(TrophyHandle *handle, const char *path, int flags, SceMode mode,
				const TrophyTitleCreateParams *params)
{
	static const TrophyRecordSectionSpec kTitleSections[8] = {
		{ 0x100u, 0x050u, 1u, 1u, 0, initConfMetaCallback, NULL },
		{ 0x200u, 0x030u, 1u, 16u, 0, initTitleIdCallback, NULL },
		{ 0x300u, 0x120u, 1u, 1u, 0, initTitleMetaCallback, NULL },
		{ 0x400u, 0x050u, 1u, 0u, 0, initGroupMetaCallback, NULL },
		{ 0x500u, 0x060u, 1u, 0u, 0, initTrophyMetaCallback, NULL },
		{ 0x600u, 0x0A0u, 1u, 1u, 0, initTitleProgressCallback, NULL },
		{ 0x700u, 0x060u, 1u, 0u, 0, initGroupProgressCallback, NULL },
		{ 0x800u, 0x050u, 1u, 0u, 0, initTrophyUnlockCallback, NULL },
	};

	const TrophyConfData *conf = params->confData;
	uint32_t trophyCount = 0;
	int ret = conf->GetAllTrophyBitset(NULL, &trophyCount);
	if (ret < 0)
		return ret;

	uint32_t groupSlots = 0;
	if (conf->SupportsGroups()) {
		uint32_t groupCount = 0;
		ret = conf->GetGroupBitset(NULL, &groupCount);
		if (ret < 0)
			return ret;
		groupSlots = groupCount + 1;
	} else {
		groupSlots = 1;
	}

	TrophyTitleSectionInitCtx ctx;
	sceClibMemset(&ctx, 0, sizeof(ctx));
	ctx.formatFlags = params->formatFlags;
	ctx.openPsId = params->openPsId;
	ctx.accountCache = params->accountCache;
	ctx.commId = params->commId;
	ctx.initialSequence = params->initialSequence;
	ctx.progressRevision = params->initialRevision;
	ctx.trophySetVersion = 0;
	ctx.initialJournalState = params->initialJournalState;
	ctx.confMeta = params->confMeta;
	ctx.titleFlags = params->titleFlags;
	ctx.confData = conf;
	ctx.installTick = params->installedTick;
	ctx.modifiedTick = params->modifiedTick;

	TrophyRecordSectionSpec specs[8];
	sceClibMemcpy_safe(specs, kTitleSections, sizeof(specs));
	for (int i = 0; i < 8; i++)
		specs[i].initUserCtx = &ctx;
	specs[3].recordCount = groupSlots;
	specs[4].recordCount = trophyCount;
	specs[6].recordCount = groupSlots;
	specs[7].recordCount = trophyCount;

	TrophyJournaledCreateParams jparams;
	jparams.initialSequence = ctx.initialSequence;
	jparams.formatVersion = TROPHY_FORMAT_VERSION_V1;
	jparams.formatFlags = ctx.formatFlags;
	jparams.openPsId = ctx.openPsId;
	jparams.accountCache = ctx.accountCache;
	jparams.initialJournalState = ctx.initialJournalState;

	ret = TrophyJournaledRecordFile::Create(handle, path, flags, mode,
						specs, 8, &jparams, 1024);
	if (ret < 0)
		return ret;

	ret = LoadSections(handle, ctx.commId, NULL);
	if (ret >= 0)
		return 0;
	if (IsOpen())
		Close();
	return ret;
}

int TrophyTitleDataFile::CreateFresh(TrophyHandle *handle, const char *path, int flags,
				     SceMode mode, const TrophyTitleMigrateParams *params)
{
	TrophyTitleCreateParams cp;
	sceClibMemset(&cp, 0, sizeof(cp));
	cp.formatFlags = params->formatFlags;
	cp.openPsId = params->openPsId;
	cp.accountCache = params->accountCache;
	cp.commId = params->commId;
	cp.confMeta = params->confMeta;
	cp.titleFlags = params->titleFlags;
	cp.confData = params->confData;
	cp.initialSequence = 0;
	cp.initialRevision = 0;
	cp.initialJournalState = 1;
	cp.installedTick = params->modifiedTick;
	cp.modifiedTick = params->modifiedTick;
	return Create(handle, path, flags, mode, &cp);
}

int TrophyTitleDataFile::CreateMigrated(TrophyHandle *handle, const char *path, int flags,
					SceMode mode, TrophyTitleDataFile *oldFile,
					const TrophyTitleMigrateParams *params)
{
	TrophyProgressDirtyCache cache;
	cache.Init();

	TrophyJournalState journal;
	int ret = oldFile->GetJournalState(&journal);
	if (ret < 0)
		return ret;
	if (journal.state != 0)
		return -2141907452; /* 0x80551604 */

	TrophyTitleProgressDisk disk;
	TrophyTitleProgressDisk host;
	ret = oldFile->ReadRecord(handle, oldFile->m_progressSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	unpackTitleProgress(&disk, &host);

	TrophyDualTick installTick;
	installTick.secureTick.tick = host.installedSecure;
	installTick.localTick.tick = host.installedLocal;

	TrophyTitleCreateParams cp;
	sceClibMemset(&cp, 0, sizeof(cp));
	cp.formatFlags = params->formatFlags;
	cp.openPsId = params->openPsId;
	cp.accountCache = params->accountCache;
	cp.commId = params->commId;
	cp.confMeta = params->confMeta;
	cp.titleFlags = params->titleFlags;
	cp.confData = params->confData;
	cp.initialSequence = journal.sequence + 1;
	cp.initialRevision = host.progressRevision + 1;
	cp.initialJournalState = 2;
	cp.installedTick = &installTick;
	cp.modifiedTick = params->modifiedTick;

	ret = Create(handle, path, flags, mode, &cp);
	if (ret < 0)
		return ret;

	uint32_t gmask = 0;
	if (params->confData->SupportsGroups()) {
		ret = params->confData->GetGroupBitset(&gmask, NULL);
		if (ret < 0)
			return ret;
		ret = LoadDirtyCache(handle, &gmask, &cache);
	} else {
		ret = LoadDirtyCache(handle, NULL, &cache);
	}
	if (ret < 0)
		return ret;

	TrophyTitleStaticMeta oldMeta;
	ret = oldFile->ReadTitleStaticMeta(handle, &oldMeta);
	if (ret < 0)
		return ret;

	for (int i = 0; i < 128; i++) {
		if ((oldMeta.allMask.flagBits[i >> 5] & (1u << (i & 31))) == 0)
			continue;
		TrophyUnlockRecord unlock;
		ret = oldFile->ReadTrophyUnlockRecord(handle, i, &unlock);
		if (ret < 0)
			return ret;
		TrophyEntryStaticMeta meta;
		ret = ReadTrophyStaticMeta(handle, i, &meta);
		if (ret < 0)
			return ret;
		if (unlock.unlocked != 0) {
			TrophyUnlockRecordDisk udisk;
			sceClibMemset(&udisk, 0, sizeof(udisk));
			udisk.trophyId = sceNetHtonl(static_cast<uint32_t>(i));
			udisk.unlocked = sceNetHtonl(1u);
			udisk.flags = sceNetHtonl(unlock.flags);
			udisk.unlockedSecureTick = sceNetHtonll(unlock.unlockedSecureTick.tick);
			udisk.unlockedLocalTick = sceNetHtonll(unlock.unlockedLocalTick.tick);
			ret = WriteRecord(handle, m_trophyUnlockSection,
					  static_cast<uint32_t>(i), 0, &udisk, sizeof(udisk));
			if (ret < 0)
				return ret;
			cache.dirty = 1;
			cache.unlockedMask.flagBits[i >> 5] |= (1u << (i & 31));
			if (unlock.unlockedSecureTick.tick > cache.lastUnlockedTick.secureTick.tick)
				cache.lastUnlockedTick.secureTick = unlock.unlockedSecureTick;
			if (unlock.unlockedLocalTick.tick > cache.lastUnlockedTick.localTick.tick)
				cache.lastUnlockedTick.localTick = unlock.unlockedLocalTick;
			int gidx = meta.groupId + 1;
			if (gidx >= 0 && gidx < 33 && cache.groups[gidx].groupId != -2) {
				cache.groups[gidx].unlockedMask.flagBits[i >> 5] |=
					(1u << (i & 31));
				if (unlock.unlockedSecureTick.tick >
				    cache.groups[gidx].lastUnlockedTick.secureTick.tick)
					cache.groups[gidx].lastUnlockedTick.secureTick =
						unlock.unlockedSecureTick;
			}
		}
	}

	ret = FlushDirtyCache(handle, &cache);
	if (ret >= 0)
		return 0;
	if (IsOpen())
		Close();
	return ret;
}

int TrophyTitleDataFile::ReconcilePlatinum(TrophyHandle *handle,
					   TrophyAccountCache *accountCache,
					   const TrophyDualTick *ticks, int platinumId,
					   uint32_t options, TrophyProgressDirtyCache *cache,
					   TrophyUnlockDelta *outDelta)
{
	sceClibMemset(outDelta, 0, sizeof(*outDelta));
	outDelta->trophyId = -1;

	TrophyEntryStaticMeta platMeta;
	int ret = ReadTrophyStaticMeta(handle, platinumId, &platMeta);
	if (ret < 0)
		return ret;

	bool platUnlocked =
		(cache->unlockedMask.flagBits[platinumId >> 5] & (1u << (platinumId & 31))) != 0;
	bool hasAnyTarget = false;
	for (int i = 0; i < 128; i++) {
		uint32_t bit = 1u << (i & 31);
		if ((platMeta.platinumReqMask.flagBits[i >> 5] & bit) != 0) {
			hasAnyTarget = true;
			if ((cache->unlockedMask.flagBits[i >> 5] & bit) == 0) {
				if (!platUnlocked)
					return 0;
				return LockTrophyInternal(handle, &platMeta, options,
							  cache, outDelta);
			}
		}
	}

	if (!hasAnyTarget) {
		if (!platUnlocked)
			return 0;
		return LockTrophyInternal(handle, &platMeta, options, cache, outDelta);
	}
	if (platUnlocked)
		return 0;

	uint32_t combinedFlags = 0;
	for (int i = 0; i < 128; i++) {
		if ((platMeta.platinumReqMask.flagBits[i >> 5] & (1u << (i & 31))) != 0) {
			TrophyUnlockRecord rec;
			sceClibMemset(&rec, 0, sizeof(rec));
			ret = ReadTrophyUnlockRecord(handle, i, &rec);
			if (ret < 0)
				return ret;
			if (!rec.unlocked)
				return -2141907456; /* 0x80551600 */
			combinedFlags |= rec.flags;
		}
	}

	TrophyUnlockRequest req;
	req.trophyId = platinumId;
	req.accountCache = accountCache;
	req.ticks = ticks;
	req.offlineFlag = (combinedFlags & 0x4000u) != 0 ? 1 : 0;
	req.deferredFlag = (combinedFlags & 0x8000u) != 0 ? 1 : 0;
	return UnlockTrophyInternal(handle, &req, &platMeta, options, cache, outDelta);
}

int TrophyTitleDataFile::MergeSyncResult(TrophyHandle *handle,
					 TrophyAccountCache *accountCache,
					 TrophySyncTitleResultBase *syncResult,
					 const TrophyDualTick *syncTicks,
					 uint32_t *outUnrecognizedTrophyCount,
					 TrophyUnlockDelta *outPlatinumDelta)
{
	TrophyProgressDirtyCache cache;
	cache.Init();
	*outUnrecognizedTrophyCount = 0;

	TrophyTitleStaticMeta titleMeta;
	int ret = ReadTitleStaticMeta(handle, &titleMeta);
	if (ret < 0)
		return ret;

	if (titleMeta.hasGroups) {
		ret = LoadDirtyCache(handle, &titleMeta.groupMask, &cache);
	} else {
		ret = LoadDirtyCache(handle, NULL, &cache);
	}
	if (ret < 0)
		return ret;

	NpTrophyFlagArray gradeMasks[4];
	ret = ReadAllGradeMasks(handle, gradeMasks);
	if (ret < 0)
		return ret;

	int platinumId = -1;
	for (int i = 0; i < 128; i++) {
		uint32_t bit = 1u << (i & 31);
		if ((gradeMasks[0].flagBits[i >> 5] & bit) != 0) {
			if (platinumId != -1)
				return -2141907428; /* 0x8055161C */
			platinumId = i;
		}

		uint64_t serverTick = 0;
		int serverUnlocked = 0;
		ret = syncResult->FindTrophyUnlock(i, &serverTick, &serverUnlocked);
		if (ret < 0)
			return ret;

		if (serverUnlocked == 0)
			continue;

		if ((titleMeta.allMask.flagBits[i >> 5] & bit) == 0) {
			++(*outUnrecognizedTrophyCount);
			continue;
		}

		TrophyUnlockRecord unlock;
		sceClibMemset(&unlock, 0, sizeof(unlock));
		ret = ReadTrophyUnlockRecord(handle, i, &unlock);
		if (ret < 0)
			return ret;

		if (unlock.unlocked == 0) {
			TrophyEntryStaticMeta meta;
			ret = ReadTrophyStaticMeta(handle, i, &meta);
			if (ret < 0)
				return ret;
			unlock.unlocked = 1;
			unlock.flags |= 0x2000u;
			unlock.unlockedSecureTick.tick = serverTick;
			unlock.unlockedLocalTick.tick = 0;
			ret = WriteTrophyUnlock(handle, &meta, &unlock, 0u, &cache);
			if (ret < 0)
				return ret;
		} else {
			bool serverOlder = false;
			if (unlock.unlockedSecureTick.tick == serverTick) {
				serverOlder = (unlock.unlockedLocalTick.tick != 0);
			} else {
				serverOlder = (unlock.unlockedSecureTick.tick > serverTick);
			}
			if (serverOlder) {
				TrophyEntryStaticMeta meta;
				ret = ReadTrophyStaticMeta(handle, i, &meta);
				if (ret < 0)
					return ret;
				unlock.unlockedSecureTick.tick = serverTick;
				unlock.unlockedLocalTick.tick = 0;
				ret = WriteTrophyUnlock(handle, &meta, &unlock, 0u, &cache);
				if (ret < 0)
					return ret;
			}
		}
	}

	uint64_t lastUpdated = 0;
	syncResult->GetLastUpdated(&lastUpdated);

	cache.lastSyncedTick = *syncTicks;
	cache.serverTimestamp = lastUpdated;
	cache.dirty = 1;

	if (platinumId != -1 && outPlatinumDelta != NULL) {
		TrophyDualTick platTicks;
		platTicks.Clear();
		ret = npTrophyGetDualTick(&platTicks);
		if (ret < 0)
			return ret;
		ret = ReconcilePlatinum(handle, accountCache, &platTicks, platinumId, 0u,
					&cache, outPlatinumDelta);
		if (ret < 0)
			return ret;
	}

	ret = FlushDirtyCache(handle, &cache);
	if (ret < 0)
		return ret;
	return 0;
}

__attribute__((noinline)) int TrophyTransDataFile::ClearDeferredUnlockForSlot(
	TrophyHandle *handle, uint32_t slotIndex, uint32_t *ioHeaderFields)
{
	TrophyTransSlotDisk disk;
	TrophyTransSlotDisk host;
	sceClibMemset(&host, 0, sizeof(host));
	int ret = ReadRecord(handle, m_slotsSection, slotIndex, 0, &disk, sizeof(disk));
	if (ret >= 0) {
		unpackTransSlot(&disk, &host);
		if (host.slotIndex != slotIndex) {
			ret = -2141907316; /* 0x8055168C */
		} else if (host.transType != 2u) {
			ret = NP_TROPHY_ERR_TRANS_TYPE_MISMATCH;
		} else {
			uint32_t ver = 0;
			ret = GetFormatInfo(&ver, NULL);
			if (ret >= 0) {
				if (ver == TROPHY_FORMAT_VERSION_V1 && host.transType == 1u)
					host.body.reg.flags &= 0x8000u;
				ret = 0;
			}
		}
	}
	if (ret < 0)
		return ret;
	if ((host.body.unlock.flags & 0x8000u) == 0)
		return 0;
	if ((host.stateFlags & 2u) == 0)
		return 0;
	if ((host.stateFlags & 1u) != 0)
		return NP_TROPHY_ERR_TRANS_DEFERRED_CONFLICT;
	host.stateFlags &= ~2u;
	if (host.slotIndex != slotIndex)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	TrophyTransSlotDisk outDisk;
	packTransSlot(&host, &outDisk);
	ret = WriteRecord(handle, m_slotsSection, slotIndex, 0, &outDisk, sizeof(outDisk));
	if (ret < 0)
		return ret;
	ioHeaderFields[3]--;
	return 0;
}

__attribute__((noinline)) int TrophyTransDataFile::ClearDeferredRegisterForSlot(
	TrophyHandle *handle, uint32_t slotIndex, uint32_t *ioHeaderFields)
{
	TrophyTransSlotDisk disk;
	TrophyTransSlotDisk host;
	sceClibMemset(&host, 0, sizeof(host));
	int ret = ReadRecord(handle, m_slotsSection, slotIndex, 0, &disk, sizeof(disk));
	if (ret >= 0) {
		unpackTransSlot(&disk, &host);
		if (host.slotIndex != slotIndex) {
			ret = -2141907316; /* 0x8055168C */
		} else if (host.transType != 1u) {
			ret = NP_TROPHY_ERR_TRANS_TYPE_MISMATCH;
		} else {
			uint32_t ver = 0;
			ret = GetFormatInfo(&ver, NULL);
			if (ret >= 0) {
				if (ver == TROPHY_FORMAT_VERSION_V1 && host.transType == 1u)
					host.body.reg.flags &= 0x8000u;
				ret = 0;
			}
		}
	}
	if (ret < 0)
		return ret;
	if ((host.body.reg.flags & 0x8000u) == 0)
		return 0;
	if ((host.stateFlags & 2u) == 0)
		return 0;
	if ((host.stateFlags & 1u) != 0)
		return NP_TROPHY_ERR_TRANS_DEFERRED_CONFLICT;
	host.stateFlags &= ~2u;
	if (host.slotIndex != slotIndex)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	TrophyTransSlotDisk outDisk;
	packTransSlot(&host, &outDisk);
	ret = WriteRecord(handle, m_slotsSection, slotIndex, 0, &outDisk, sizeof(outDisk));
	if (ret < 0)
		return ret;
	ioHeaderFields[3]--;
	return 0;
}

__attribute__((noinline)) int TrophyTransDataFile::ClearAllDeferred(TrophyHandle *handle)
{
	TrophyTransHeaderDisk disk;
	TrophyTransHeaderDisk host;
	uint32_t headerFields[4];
	int ret = ReadRecord(handle, m_headerSection, 0, 0, &disk, sizeof(disk));
	if (ret >= 0) {
		sceClibMemset(&host, 0, sizeof(host));
		sceClibMemcpy_safe(host.commIdStr, disk.commIdStr, sizeof(host.commIdStr));
		host.capacity = sceNetNtohl(disk.capacity);
		host.totalCount = sceNetNtohl(disk.totalCount);
		host.syncedCount = sceNetNtohl(disk.syncedCount);
		host.deferredCount = sceNetNtohl(disk.deferredCount);
		sceClibMemcpy_safe(host.serverTag, disk.serverTag, sizeof(host.serverTag));
		headerFields[0] = host.capacity;
		headerFields[1] = host.totalCount;
		headerFields[2] = host.syncedCount;
		headerFields[3] = host.deferredCount;
		ret = 0;
	}
	if (ret < 0)
		return ret;
	if (headerFields[3] == 0)
		return 0;

	int slot = -1;
	for (;;) {
		uint32_t nextIdx = (slot == -1) ? 0u : static_cast<uint32_t>(slot + 1);
		TrophyTransSlotHeader hdr;
		if (nextIdx < m_capacity) {
			ret = ReadSlotHeader(handle, nextIdx, &hdr);
			if (ret >= 0) {
				slot = static_cast<int>(nextIdx);
				ret = 0;
			}
		} else {
			slot = -1;
			hdr.slotIndex = -1;
			hdr.transType = -1;
			hdr.synced = 0;
			hdr.deferred = 0;
			ret = 0;
		}
		if (ret < 0)
			return ret;
		if (slot != -1 && hdr.transType > 0) {
			if (hdr.transType <= 1) {
				ret = ClearDeferredRegisterForSlot(handle,
								   static_cast<uint32_t>(slot),
								   headerFields);
				if (ret < 0)
					return ret;
			} else if (hdr.transType <= 2) {
				ret = ClearDeferredUnlockForSlot(handle,
								 static_cast<uint32_t>(slot),
								 headerFields);
				if (ret < 0)
					return ret;
			}
		}
		if (slot == -1) {
			ret = WriteHeaderCounts(handle, headerFields);
			if (ret < 0)
				return ret;
			return 0;
		}
	}
}

__attribute__((noinline)) int TrophyTitleDataFile::UpdateModifiedTicks(
	TrophyHandle *handle, const TrophyDualTick *ticks)
{
	TrophyTitleProgressDisk disk;
	TrophyTitleProgressDisk host;
	int ret = ReadRecord(handle, m_progressSection, 0, 0, &disk, sizeof(disk));
	if (ret < 0)
		return ret;
	sceClibMemset(&host, 0, sizeof(host));
	host.progressRevision = sceNetNtohll(disk.progressRevision);
	host.lastCommitSecure = sceNetNtohll(disk.lastCommitSecure);
	host.lastCommitLocal = sceNetNtohll(disk.lastCommitLocal);
	host.installedSecure = sceNetNtohll(disk.installedSecure);
	host.installedLocal = sceNetNtohll(disk.installedLocal);
	host.lastModifiedSecure = sceNetNtohll(disk.lastModifiedSecure);
	host.lastModifiedLocal = sceNetNtohll(disk.lastModifiedLocal);
	host.lastUnlockedSecure = sceNetNtohll(disk.lastUnlockedSecure);
	host.lastUnlockedLocal = sceNetNtohll(disk.lastUnlockedLocal);
	host.lastSyncedSecure = sceNetNtohll(disk.lastSyncedSecure);
	host.flags = sceNetNtohl(disk.flags);
	sceClibMemcpy_safe(host.unlockedMask, disk.unlockedMask, sizeof(host.unlockedMask));

	host.installedSecure = ticks->secureTick.tick;
	host.installedLocal = ticks->localTick.tick;

	TrophyTitleProgressDisk outDisk;
	packTitleProgress(&host, &outDisk);
	ret = WriteRecord(handle, m_progressSection, 0, 0, &outDisk, sizeof(outDisk));
	if (ret < 0)
		return ret;
	return 0;
}

__attribute__((noinline)) int TrophyTitleDataFile::RecordTitleId(TrophyHandle *handle,
								 const char *titleId)
{
	uint8_t zeroId[16];
	sceClibMemset(zeroId, 0, sizeof(zeroId));
	if (sceClibMemcmp(zeroId, titleId, 16u) == 0)
		return 0;

	int emptySlot = -1;
	uint8_t diskBuf[48];
	uint8_t hostBuf[48];
	for (uint32_t i = 0; i < 16u; i++) {
		int ret = ReadRecord(handle, m_titleIdSection, i, 0, diskBuf, sizeof(diskBuf));
		if (ret < 0)
			return ret;
		sceClibMemset(hostBuf, 0, sizeof(hostBuf));
		sceClibMemcpy_safe(hostBuf, diskBuf, 16u);
		if (sceClibMemcmp(titleId, hostBuf, 16u) == 0) {
			ret = MoveRecord(handle, m_titleIdSection, i, 0);
			if (ret < 0)
				return ret;
			return 0;
		}
		if (sceClibMemcmp(zeroId, hostBuf, 16u) == 0) {
			emptySlot = static_cast<int>(i);
			break;
		}
	}

	uint32_t targetSlot = (emptySlot == -1) ? 15u : static_cast<uint32_t>(emptySlot);
	sceClibMemcpy_safe(hostBuf, titleId, 16u);
	sceClibMemset(diskBuf, 0, sizeof(diskBuf));
	sceClibMemcpy_safe(diskBuf, hostBuf, 16u);
	int ret = WriteRecord(handle, m_titleIdSection, targetSlot, 0, diskBuf, sizeof(diskBuf));
	if (ret < 0)
		return ret;
	ret = MoveRecord(handle, m_titleIdSection, targetSlot, 0);
	if (ret < 0)
		return ret;
	return 0;
}

__attribute__((noinline)) int TrophyTitleDataFile::ClearAllDeferredFlags(TrophyHandle *handle)
{
	TrophyProgressDirtyCache cache;
	cache.Init();
	TrophyTitleStaticMeta meta;
	int ret = ReadTitleStaticMeta(handle, &meta);
	if (ret < 0)
		return ret;
	if (meta.hasGroups != 0)
		ret = LoadDirtyCache(handle, &meta.groupMask, &cache);
	else
		ret = LoadDirtyCache(handle, NULL, &cache);
	if (ret < 0)
		return ret;
	if (cache.deferredCount == 0)
		return 0;

	cache.ResetUnlocked();
	for (int i = 0; i < 128; i++) {
		if ((meta.allMask.flagBits[i >> 5] & (1u << (i & 31))) == 0)
			continue;
		TrophyUnlockRecord unlock;
		sceClibMemset(&unlock, 0, sizeof(unlock));
		ret = ReadTrophyUnlockRecord(handle, i, &unlock);
		if (ret < 0)
			return ret;
		TrophyEntryStaticMeta entryMeta;
		ret = ReadTrophyStaticMeta(handle, i, &entryMeta);
		if (ret < 0)
			return ret;
		if ((unlock.flags & 0x8000u) != 0)
			unlock.flags &= ~0x8000u;
		ret = WriteTrophyUnlock(handle, &entryMeta, &unlock, 0u, &cache);
		if (ret < 0)
			return ret;
	}
	ret = FlushDirtyCache(handle, &cache);
	if (ret < 0)
		return ret;
	return 0;
}
