/*
 * music_promote.cpp: MusicPromoteJob, MusicMetaGenHelper, and MusicPromoteService
 * for SceAvMediaService.
 */
#include "av_media_service.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/path.h>
#include <datetime/datetime.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <kernel/iofilemgr.h>
extern "C" {
#include <libsfmt19937.h>
#include <fsutil/fs_util.h>
}
#include <dbutil/statement.h>
#include <livespace_db/lsdb_keys.h>

#define MUSIC_CONTENTS_MAX		10000
#define MUSIC_PROMOTE_HEAP_SIZE		0x200000U
#define MUSIC_COPY_BUF_SIZE		0x180000U
#define MUSIC_CHUNK_STRIDE		0x4000U
#define MUSIC_IO_OPEN_FLAGS		0x00010203

#define METAGEN_ERR_CANCELED		((int)0x80103F20)
#define METAGEN_ERR_NO_MEMORY		((int)0x80103F17)

/* Metadata generator helper embedded inside MusicPromoteJob (16 bytes) */
class MusicMetaGenHelper {
public:
	MusicMetaGenHelper();
	virtual __attribute__((noinline)) ~MusicMetaGenHelper()
	{
	}

	int GenerateFile(paf::string filePath, const AvMediaMusicPromoteItem *item,
			 dbutil::Connection *conn, metagen::MDGenerator *metaGen,
			 metagen::Session *session, paf::memory::HeapAllocator *allocator);
	void SetCancel();

	static int CheckCancelCb(int32_t reqId);
	static void DoneCb(int32_t reqId, bool succeeded, void *errInfo);
	static void ProgressCb(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
			       void *errInfo);

	bool m_canceled;		/* +0x04 */
	SceInt64 m_mrid;		/* +0x08 */
};

MusicMetaGenHelper::MusicMetaGenHelper()
	: m_canceled(false), m_mrid(0)
{
}

void MusicMetaGenHelper::SetCancel()
{
	m_canceled = true;
}

/* Background job promoting music files (11008 bytes) */
class MusicPromoteJob : public paf::job::JobItem {
public:
	MusicPromoteJob(AvMediaSession *session, int count,
			const AvMediaMusicPromoteItem *items, int overwriteMode,
			dbutil::Connection *conn, metagen::MDGenerator *metaGen,
			AvMediaPromoteDoneCallback doneCb,
			paf::memory::HeapAllocator *allocator, int promoteType);
	virtual ~MusicPromoteJob();
	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

	int CopyFile(const char *srcPath, const char *dstPath,
		     paf::memory::HeapAllocator *allocator);
	int MoveMusicFile(const paf::string &srcPath, paf::string &dstPath,
			  paf::memory::HeapAllocator *allocator);
	int GetContentCount(SceInt64 *outCount);
	static int TxFlushDecideCb(void *userArg);

	AvMediaSession *m_sessionPtr;				/* +0x001C */
	int m_count;						/* +0x0020 */
	AvMediaMusicPromoteItem m_items[AV_MEDIA_MAX_ENTRIES];	/* +0x0024..+0x2ACB */
	int m_overwriteMode;					/* +0x2ACC */
	dbutil::Connection *m_conn;				/* +0x2AD0 */
	metagen::MDGenerator *m_metaGen;			/* +0x2AD4 */
	AvMediaPromoteDoneCallback m_doneCb;			/* +0x2AD8 */
	paf::memory::HeapAllocator *m_allocator;		/* +0x2ADC */
	MusicMetaGenHelper m_metaHelper;			/* +0x2AE0..+0x2AEF */
	AvMediaPromoteResultItem *m_results;			/* +0x2AF0 */
	int m_promoteType;					/* +0x2AF4 */
	AvMediaFileHelper m_fileHelper;				/* +0x2AF8 */
};

/* ---- MusicMetaGenHelper ---- */

int MusicMetaGenHelper::CheckCancelCb(int32_t reqId)
{
	MusicMetaGenHelper *self = reinterpret_cast<MusicMetaGenHelper *>(reqId);
	return (self != NULL) ? (int)self->m_canceled : 0;
}

void MusicMetaGenHelper::DoneCb(int32_t reqId, bool succeeded, void *errInfo)
{
	(void)reqId;
	(void)succeeded;
	(void)errInfo;
}

void MusicMetaGenHelper::ProgressCb(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
				    void *errInfo)
{
	(void)index;
	(void)errInfo;
	MusicMetaGenHelper *self = reinterpret_cast<MusicMetaGenHelper *>(reqId);
	if (self != NULL) {
		self->m_mrid = 0;
		if (rowids != NULL && rowids->size() != 0)
			self->m_mrid = (*rowids)[0];
	}
}

int MusicMetaGenHelper::GenerateFile(paf::string filePath, const AvMediaMusicPromoteItem *item,
				     dbutil::Connection *conn, metagen::MDGenerator *metaGen,
				     metagen::Session *session,
				     paf::memory::HeapAllocator *allocator)
{
	(void)conn;
	struct MusicUserData {
		const void *meta;
		int metaSize;
		void *extra;
		int extraCount;
	} userData;
	userData.meta = item->meta;
	userData.metaSize = sizeof(item->meta);
	userData.extra = NULL;
	userData.extraCount = 0;

	metagen::GenerateFileParam param;
	param.reqId = reinterpret_cast<int32_t>(this);
	param.mediaMask = 1;
	param.userData = &userData;
	param.cancelCb = MusicMetaGenHelper::CheckCancelCb;
	param.reserved = 0;
	param.doneCb = MusicMetaGenHelper::DoneCb;
	param.progressCb = MusicMetaGenHelper::ProgressCb;
	param.statusCb = NULL;
	param.extraFlags = reinterpret_cast<int32_t>(allocator);
	param.filePath = filePath.c_str();
	param.promoterGuid = 0;
	param.mrid = 0;

	return metaGen->GenerateFile(session, &param);
}

/* ---- MusicPromoteJob ---- */

MusicPromoteJob::MusicPromoteJob(AvMediaSession *session, int count,
				 const AvMediaMusicPromoteItem *items, int overwriteMode,
				 dbutil::Connection *conn, metagen::MDGenerator *metaGen,
				 AvMediaPromoteDoneCallback doneCb,
				 paf::memory::HeapAllocator *allocator, int promoteType)
	: paf::job::JobItem("SceMusicPromote", NULL),
	  m_sessionPtr(session),
	  m_count(count),
	  m_overwriteMode(overwriteMode),
	  m_conn(conn),
	  m_metaGen(metaGen),
	  m_doneCb(doneCb),
	  m_allocator(allocator),
	  m_metaHelper(),
	  m_results(NULL),
	  m_promoteType(promoteType),
	  m_fileHelper()
{
	sce_paf_memcpy(m_items, items, (size_t)count * sizeof(AvMediaMusicPromoteItem));
	if (!session->music[0].filePath.empty()) {
		sce_paf_strncpy(m_items[0].path, session->music[0].filePath.c_str(),
				sizeof(m_items[0].path));
	}
}

inline MusicPromoteJob::~MusicPromoteJob()
{
	if (m_results != NULL) {
		delete[] m_results;
		m_results = NULL;
	}
}

void MusicPromoteJob::Cancel()
{
	m_metaHelper.SetCancel();
	paf::job::JobItem::Cancel();
}

int MusicPromoteJob::TxFlushDecideCb(void *userArg)
{
	(void)userArg;
	return 1;
}

int MusicPromoteJob::CopyFile(const char *srcPath, const char *dstPath,
			      paf::memory::HeapAllocator *allocator)
{
	int err = 0;
	paf::common::SharedPtr<paf::File> src = paf::LocalFile::Open(srcPath, 1, 0, &err);
	if (err != 0 || src.get() == NULL)
		return err;

	paf::common::SharedPtr<paf::File> dst = paf::LocalFile::Open(dstPath, 0x202, 6, &err);
	if (err != 0 || dst.get() == NULL)
		return err;

	void *buf = (allocator != NULL) ? allocator->sce_paf_malloc(MUSIC_COPY_BUF_SIZE)
					: sce_paf_malloc(MUSIC_COPY_BUF_SIZE);
	if (buf == NULL) {
		err = AV_MEDIA_ERR_NO_MEMORY;
	} else {
		while (!src->IsEof()) {
			int32_t rd = src->Read(buf, MUSIC_COPY_BUF_SIZE);
			if (rd < 0) {
				err = rd;
				break;
			}
			if (rd == 0)
				break;
			int32_t wr = dst->Write(buf, (size_t)rd);
			if (wr < 0) {
				err = wr;
				break;
			}
			if (rd != wr) {
				err = AV_MEDIA_ERR_INTERNAL;
				break;
			}
		}
	}

	dst->Close();
	if (buf != NULL) {
		if (allocator != NULL)
			allocator->sce_paf_free(buf);
		else
			sce_paf_free(buf);
	}
	if (err != 0)
		paf::LocalFile::RemoveFile(dstPath);
	return err;
}

int MusicPromoteJob::MoveMusicFile(const paf::string &srcPath, paf::string &dstPath,
				   paf::memory::HeapAllocator *allocator)
{
	if (!paf::LocalFile::IsFile(srcPath.c_str()))
		return AV_MUSIC_ERR_FILE_NOT_FOUND;

	dstPath = m_fileHelper.GeneratePathSimple(AV_PATH_MUSIC, srcPath);
	if (dstPath.empty())
		return AV_MUSIC_ERR_INTERNAL;

	if (paf::LocalFile::IsFile(dstPath.c_str())) {
		int err = 0;
		if (m_overwriteMode == 0) {
			dstPath = m_fileHelper.GeneratePath(AV_PATH_MUSIC, srcPath, true);
			if (dstPath.empty())
				err = AV_MUSIC_ERR_FILE_EXISTS;
		} else if (m_overwriteMode == 1) {
			paf::LocalFile::RemoveFile(dstPath.c_str());
		} else if (m_overwriteMode == 2) {
			err = AV_MUSIC_ERR_FILE_EXISTS;
		} else {
			err = AV_MUSIC_ERR_INVALID_ARG;
		}
		if (err != 0)
			return err;
	}

	int cpErr = CopyFile(srcPath.c_str(), dstPath.c_str(), allocator);
	paf::LocalFile::RemoveFile(srcPath.c_str());
	if (cpErr != 0)
		return AV_MUSIC_ERR_IO;
	return 0;
}

int MusicPromoteJob::GetContentCount(SceInt64 *outCount)
{
	if (m_conn == NULL)
		return AV_MUSIC_ERR_INTERNAL;

	*outCount = 0;

	dbutil::RefPtr<dbutil::Statement> stmt;
	paf::string sql("SELECT count(*) FROM tbl_Music");
	int err = m_conn->Prepare(sql, &stmt);
	if (err == 0) {
		err = stmt->Step(1);
		if (err == 0) {
			dbutil::Value val;
			err = stmt->GetValue(0, &val);
			if (err == 0) {
				if (val.type != SQLITE_INTEGER)
					err = AV_MUSIC_ERR_INTERNAL;
				else
					*outCount = val.data.integer;
			}
		}
	}
	if (err != 0)
		err = AV_MUSIC_ERR_INTERNAL;
	stmt.Clear();
	return err;
}

int MusicPromoteJob::Run()
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_PHOTO_ERR_INTERNAL;
	if (m_count == 0)
		return AV_MUSIC_ERR_INTERNAL;

	SceInt64 existingCount = 0;
	if (GetContentCount(&existingCount) != 0) {
		m_count = 0;
		return AV_MUSIC_ERR_INTERNAL;
	}
	if (existingCount + m_count > MUSIC_CONTENTS_MAX) {
		m_count = 0;
		return AV_MUSIC_ERR_CONTENTS_MAX;
	}

	m_results = new AvMediaPromoteResultItem[m_count];
	if (m_results == NULL) {
		m_count = 0;
		return AV_MUSIC_ERR_INTERNAL;
	}

	for (int i = 0; i < m_count; ++i) {
		m_results[i].mrid = -1;
		sce_paf_memset(m_results[i].path, 0, sizeof(m_results[i].path));
	}

	if (svc->m_lastMediaKind != 0 && svc->m_lastMediaKind != 3)
		m_metaGen->UnloadPromoters();
	svc->m_lastMediaKind = 3;

	AvMediaMemBlock memBlk("SceMusicPromoteHeap");
	int err = memBlk.Alloc(MUSIC_PROMOTE_HEAP_SIZE);
	if (err != 0)
		return err;

	paf::memory::HeapAllocator *heap =
		new paf::memory::HeapAllocator(memBlk.GetBase(), memBlk.GetSize(),
					       "SceMusicPromoteHeap", NULL);
	svc->SetProgress(m_sessionPtr, 0);

	metagen::DbConnectionParam connParam;
	connParam.connection = m_conn;
	metagen::SessionConfig cfg;
	cfg.txMode = 2;
	cfg.batchLimit = 0;
	cfg.flushCb = MusicPromoteJob::TxFlushDecideCb;
	cfg.flushArg = this;

	metagen::Session *mgSession = NULL;
	if (m_metaGen->CreateSession(&connParam, &cfg, &mgSession, true) != 0 ||
	    m_metaGen->BeginTransaction(mgSession, 1) != 0) {
		m_count = 0;
		delete heap;
		memBlk.Free();
		return AV_MUSIC_ERR_INTERNAL;
	}

	for (int i = 0; i < m_count; ++i) {
		if (IsCanceled())
			break;

		paf::string targetPath;
		if (m_items[i].meta[0] == 1) {
			targetPath.assign(m_items[i].path, sce_paf_strlen(m_items[i].path));
		} else {
			paf::string srcPath(m_items[i].path);
			err = MoveMusicFile(srcPath, targetPath, heap);
			if (err != 0)
				break;
		}

		err = m_metaHelper.GenerateFile(targetPath, &m_items[i], m_conn, m_metaGen,
						mgSession, heap);
		if (err != 0 || m_results == NULL) {
			if (err == METAGEN_ERR_CANCELED)
				err = AV_MUSIC_ERR_CANCELED;
			else if (err == METAGEN_ERR_NO_MEMORY)
				err = AV_MUSIC_ERR_NO_MEMORY;
			else
				err = AV_MUSIC_ERR_INTERNAL;
			paf::LocalFile::RemoveFile(targetPath.c_str());
			break;
		}

		m_results[i].mrid = m_metaHelper.m_mrid;
		sce_paf_strncpy(m_results[i].path, targetPath.c_str(), sizeof(m_results[i].path));
		svc->IncrementProgress(m_sessionPtr);
	}

	if (err != 0)
		m_metaGen->RollbackTransaction(mgSession);
	else
		m_metaGen->CommitTransaction(mgSession);
	m_metaGen->DestroySession(mgSession, true);

	delete heap;
	memBlk.Free();
	return err;
}

void MusicPromoteJob::Finish(int result)
{
	if (m_doneCb != NULL)
		m_doneCb(m_sessionPtr, m_promoteType, result, &m_count, m_results);
	if (m_results != NULL) {
		delete[] m_results;
		m_results = NULL;
	}
}

/* ---- MusicPromoteService ---- */

MusicPromoteService::MusicPromoteService(metagen::MDGenerator *metaGen,
					 paf::memory::HeapAllocator *allocator)
	: m_metaGen(metaGen), m_db(), m_allocator(allocator), m_fileHelper(), m_fileStem()
{
	m_db.dbType = AV_DB_MUSIC;
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
}

int MusicPromoteService::Init()
{
	m_db.Create();
	return 0;
}

int MusicPromoteService::Term()
{
	return m_db.Destroy();
}

int MusicPromoteService::MountAndOpen()
{
	sceAppMgrAppDataMount(105, m_mountPoint);
	m_db.Open();
	return 0;
}

int MusicPromoteService::CloseAndUmount()
{
	m_db.Close();
	return sceAppMgrUmount(m_mountPoint);
}

void MusicPromoteService::OnJobComplete(AvMediaSession *session, int promoteType, int result,
					int *count, AvMediaPromoteResultItem *items)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return;

	if (promoteType == 0) {
		svc->NotifyMusicDone(session, result, count, items);
		return;
	}

	SceInt64 mrids[AV_MEDIA_MAX_ENTRIES];
	int n = 0;
	if (count != NULL && *count != 0) {
		n = *count;
		for (int i = 0; i < n; ++i)
			mrids[i] = items[i].mrid;
		svc->NotifyCommonDone(session, result, &n, mrids);
	} else {
		svc->NotifyCommonDone(session, result, &n, NULL);
	}
}

int MusicPromoteService::StartPromote(AvMediaSession *session, int count,
				      const AvMediaMusicPromoteItem *items, int overwriteMode)
{
	paf::common::SharedPtr<paf::job::JobItem> job(
		new MusicPromoteJob(session, count, items, overwriteMode, m_db.connection,
				    m_metaGen, MusicPromoteService::OnJobComplete, m_allocator, 0));
	if (job.get() == NULL) {
		int zero = 0;
		OnJobComplete(session, 0, AV_MUSIC_ERR_INTERNAL, &zero, NULL);
		return AV_MUSIC_ERR_INTERNAL;
	}

	session->activeJob = job;
	int err = paf::job::JobQueue::default_queue->Enqueue(job);
	if (err != 0) {
		int zero = 0;
		OnJobComplete(session, 0, AV_MUSIC_ERR_INTERNAL, &zero, NULL);
	}
	return err;
}

int MusicPromoteService::CancelPromote(AvMediaSession *session)
{
	if (session != NULL && session->activeJob.get() != NULL)
		session->activeJob->Cancel();
	return 0;
}

int MusicPromoteService::StartCommonPromote(AvMediaSession *session, int promoteType,
					    SceUInt32 count,
					    const AvMediaCommonPromoteItem *items)
{
	if (count == 0 || count > AV_MEDIA_MAX_ENTRIES || items == NULL) {
		int zero = 0;
		OnJobComplete(session, promoteType, AV_MUSIC_ERR_INTERNAL, &zero, NULL);
		return AV_MUSIC_ERR_INTERNAL;
	}

	AvMediaMusicPromoteItem *musicItems = new AvMediaMusicPromoteItem[count];
	if (musicItems == NULL) {
		int zero = 0;
		OnJobComplete(session, promoteType, AV_MUSIC_ERR_NO_MEMORY, &zero, NULL);
		return AV_MUSIC_ERR_NO_MEMORY;
	}

	for (SceUInt32 i = 0; i < count; ++i) {
		sce_paf_memcpy(musicItems[i].path, items[i].path, sizeof(musicItems[i].path));
		for (int j = 0; j < 17; ++j)
			musicItems[i].meta[j] = items[i].u.music.meta[j];
	}

	paf::common::SharedPtr<paf::job::JobItem> job(
		new MusicPromoteJob(session, (int)count, musicItems, 0, m_db.connection,
				    m_metaGen, MusicPromoteService::OnJobComplete,
				    m_allocator, promoteType));
	int err;
	if (job.get() == NULL) {
		int zero = 0;
		OnJobComplete(session, promoteType, AV_MUSIC_ERR_INTERNAL, &zero, NULL);
		err = AV_MUSIC_ERR_INTERNAL;
	} else {
		session->activeJob = job;
		err = paf::job::JobQueue::default_queue->Enqueue(job);
		if (err != 0) {
			int zero = 0;
			OnJobComplete(session, promoteType, AV_MUSIC_ERR_INTERNAL, &zero, NULL);
		}
	}

	delete[] musicItems;
	return err;
}

int MusicPromoteService::PrepareOutputPath(AvMediaMusicEntry *entry,
					   const AvMediaMusicSaveChunkParam *param)
{
	paf::string fullDir("music0:/");
	paf::string relDir("ux0:/music/");
	paf::string ext;
	paf::string outPath;

	entry->ext = param->ext;
	ext = entry->ext;

	char bucket[3];
	bucket[0] = '\0';
	bucket[1] = '\0';
	bucket[2] = '\0';

	paf::datetime::DateTime now = paf::datetime::DateTime::Now();
	SceSfmt19937Context rng;
	sceSfmt19937InitGenRand(&rng, now.m_microsecond);
	for (int i = 0; i < 2; ++i)
		bucket[i] = (char)('b' + (sceSfmt19937GenRand32(&rng) % 10U));
	bucket[2] = '\0';

	fullDir += bucket;
	fullDir += "/";
	relDir += bucket;
	relDir += "/";

	if (!paf::Dir::IsExist(fullDir.c_str()) && paf::Dir::Create(fullDir.c_str(), 6) != 0)
		return AV_MUSIC_ERR_INTERNAL;

	if (!param->fileName.empty()) {
		paf::string dirPart, filePart;
		paf::common::path::Split(param->fileName, dirPart, filePart);
		paf::common::path::SplitExt(filePart, m_fileStem, ext);
	}

	int relTotal = (int)relDir.size() + m_fileHelper.CountUtf8Chars(m_fileStem) + (int)ext.size();
	if (relTotal > 200)
		m_fileStem = m_fileHelper.TruncateUtf8(m_fileStem, relTotal - 200);

	outPath = fullDir + m_fileStem + ext;
	int err = 0;
	if (paf::LocalFile::IsFile(outPath.c_str())) {
		if (param->overwriteMode == 0) {
			err = AV_MUSIC_ERR_FILE_EXISTS;
			for (int n = 1; n < 99999; ++n) {
				char numBuf[64];
				sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)n);
				paf::string suffix = paf::string("_") + paf::string(numBuf);
				int curTotal = (int)relDir.size() +
					       m_fileHelper.CountUtf8Chars(m_fileStem) +
					       (int)suffix.size() + (int)ext.size();
				if (curTotal > 200)
					m_fileStem = m_fileHelper.TruncateUtf8(m_fileStem, curTotal - 200);
				outPath = fullDir + m_fileStem + suffix + ext;
				if (!paf::LocalFile::IsFile(outPath.c_str())) {
					err = 0;
					break;
				}
			}
		} else if (param->overwriteMode == 1) {
			paf::LocalFile::RemoveFile(outPath.c_str());
			err = 0;
		} else if (param->overwriteMode == 2) {
			err = AV_MUSIC_ERR_FILE_EXISTS;
		} else {
			err = AV_MUSIC_ERR_INVALID_ARG;
		}
	}

	if (err != 0) {
		entry->filePath.clear();
		return err;
	}

	entry->filePath = outPath;
	return 0;
}

int MusicPromoteService::SaveChunk(AvMediaSession *session,
				   const AvMediaMusicSaveChunkParam *param)
{
	if (session == NULL || param == NULL)
		return AV_MUSIC_ERR_INTERNAL;

	AvMediaMusicEntry &entry = session->music[session->entryCount];

	if (!paf::LocalFile::Exists("ux0:"))
		return AV_MUSIC_ERR_NO_MEDIA;
	if (!m_db.isOpen)
		return AV_MUSIC_ERR_DB_NOT_OPEN;

	if (param->totalSize == 0) {
		int err = PrepareOutputPath(&entry, param);
		if (err != 0)
			return err;
		if (entry.filePath.empty())
			return AV_MUSIC_ERR_IO;
		SceMode mode = (sce_paf_strncmp(entry.filePath.c_str(), "sd0:", 4) == 0) ? 262 : 6;
		SceUID fd = sceIoOpen(entry.filePath.c_str(), MUSIC_IO_OPEN_FLAGS, mode);
		if (fd < 0)
			return AV_MUSIC_ERR_IO;
		sceIoClose(fd);
		++session->entryCount;
		return 0;
	}

	if (param->dataSize != 0) {
		if (param->chunkIndex == 0) {
			int spaceErr = 0;
#if FW_TYPE_TOOL
			int fakeSpace = 0;
			if (sceRegMgrGetKeyInt("/CONFIG/GAME", "fake_free_space", &fakeSpace) == 0 &&
			    fakeSpace == 1) {
				spaceErr = AV_PHOTO_ERR_NO_SPACE;
			} else
#endif
			{
				SceUInt64 maxSize = 0, freeSize = 0;
				if (sceFsUtilGetDevInfo("ux0:", &maxSize, &freeSize) != 0) {
					spaceErr = AV_MUSIC_ERR_INTERNAL;
				} else if ((freeSize >> 32) == 0) {
					SceUInt32 blocks = (SceUInt32)(param->totalSize / 0x8000) + 13U;
					if ((SceUInt32)freeSize <= (blocks << 15))
						spaceErr = AV_MUSIC_ERR_NO_SPACE;
				}
			}
			if (spaceErr != 0)
				return spaceErr;

			if (entry.filePath.empty()) {
				if (entry.fd != -1) {
					sceIoClose(entry.fd);
					entry.fd = -1;
				}
				paf::LocalFile::RemoveFile(entry.filePath.c_str());
				entry.filePath.clear();
			}

			int err = PrepareOutputPath(&entry, param);
			if (err != 0)
				return err;
			if (entry.filePath.empty())
				return AV_MUSIC_ERR_IO;

			SceMode mode = (sce_paf_strncmp(entry.filePath.c_str(), "sd0:", 4) == 0)
					       ? 262
					       : 6;
			SceUID fd = sceIoOpen(entry.filePath.c_str(), MUSIC_IO_OPEN_FLAGS, mode);
			if (fd < 0)
				return AV_MUSIC_ERR_IO;
			entry.fd = fd;
		}

		if (entry.fd != -1) {
			SceOff off = (SceOff)param->chunkIndex * MUSIC_CHUNK_STRIDE;
			if (sceIoLseek(entry.fd, off, SCE_SEEK_SET) < 0) {
				sceIoClose(entry.fd);
				entry.fd = -1;
				return AV_MUSIC_ERR_IO;
			}
			if (sceIoWrite(entry.fd, param->data, param->dataSize) < 0) {
				sceIoClose(entry.fd);
				entry.fd = -1;
				return AV_MUSIC_ERR_IO;
			}
		}
	}

	if (param->isLast != 0) {
		sceIoClose(entry.fd);
		entry.fd = -1;
		++session->entryCount;
	}
	return 0;
}
