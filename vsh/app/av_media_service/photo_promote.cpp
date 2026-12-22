/*
 * photo_promote.cpp: PhotoPromoteJob, PhotoMetaGenHelper, and PhotoPromoteService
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
#include <image/image.h>
#include <kernel/iofilemgr.h>
extern "C" {
#include <libsfmt19937.h>
#include <ces/libces_ucs.h>
#include <fsutil/fs_util.h>
}
#include <dbutil/statement.h>
#include <dbutil/result.h>
#include <dbsetup/dbsetup.h>
#include <mpo/mpo.h>
#include <dbutil/rowid_result.h>
#include <livespace_db/lsdb_keys.h>

#define PHOTO_CONTENTS_MAX		10000
#define PHOTO_PROMOTE_HEAP_SIZE		0x3F8000U
#define PHOTO_VIDEO_HEAP_SIZE		0x300000U
#define PHOTO_SERVICE_HEAP_SIZE		0x3F8000U
#define PHOTO_CHUNK_STRIDE		0x4000U
#define PHOTO_IO_OPEN_FLAGS		0x00010203	/* SCE_O_RDWR | SCE_O_CREAT | 0x10000 */
#define JPEG_MARKER_APP2		0xFFE2

#define METAGEN_ERR_CANCELED		((int)0x80103F20)
#define METAGEN_ERR_NO_MEMORY		((int)0x80103F17)
#define PHOTO_METAGEN_ERR_CORRUPT	((int)0x80101AF0)
#define PHOTO_METAGEN_ERR_DB		((int)0x80101AF1)

static char s_photoDateBuf[256];

/* Metadata generator helper embedded inside PhotoPromoteJob (16 bytes) */
class PhotoMetaGenHelper {
public:
	PhotoMetaGenHelper();
	virtual ~PhotoMetaGenHelper()
	{
	}

	int Generate(paf::string filePath, const AvMediaPhotoMetaData *meta,
		     dbutil::Connection *conn, metagen::MDGenerator *metaGen,
		     metagen::Session *session, SceInt64 mrid,
		     paf::memory::HeapAllocator *allocator, int promoteType);
	void SetCancel();

	static int CheckCancelCb(int32_t reqId);
	static void DoneCb(int32_t reqId, bool succeeded, void *errInfo);
	static void ProgressCb(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
			       void *errInfo);

	bool m_canceled;		/* +0x04 */
	SceInt64 m_mrid;		/* +0x08 */
};

PhotoMetaGenHelper::PhotoMetaGenHelper()
	: m_canceled(false), m_mrid(0)
{
}

void PhotoMetaGenHelper::SetCancel()
{
	m_canceled = true;
}

/* Background job promoting staged photo/video entries (1400 bytes) */
class PhotoPromoteJob : public paf::job::JobItem {
public:
	PhotoPromoteJob(AvMediaSession *session, dbutil::Connection *conn,
			metagen::MDGenerator *metaGen, AvMediaPromoteDoneCallback doneCb,
			paf::memory::HeapAllocator *allocator, int promoteType);
	virtual ~PhotoPromoteJob();
	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

	int MoveFile(const paf::string &srcPath, paf::string &dstPath, int targetFolder);
	int GetContentCount(SceInt64 *outCount);
	static int TxFlushDecideCb(void *userArg);

	PhotoMetaGenHelper m_metaHelper;		/* +0x20..+0x2F */
	AvMediaSession m_sessionCopy;			/* +0x30..+0x54F */
	AvMediaSession *m_sessionPtr;			/* +0x550 */
	AvMediaPromoteDoneCallback m_doneCb;		/* +0x554 */
	dbutil::Connection *m_conn;			/* +0x558 */
	metagen::MDGenerator *m_metaGen;		/* +0x55C */
	paf::memory::HeapAllocator *m_allocator;	/* +0x560 */
	AvMediaPromoteResultItem *m_results;		/* +0x564 */
	int m_promoteType;				/* +0x568 */
	int m_count;					/* +0x56C */
	AvMediaFileHelper m_fileHelper;			/* +0x570 */
};

/* ---- PhotoMetaGenHelper ---- */

int PhotoMetaGenHelper::CheckCancelCb(int32_t reqId)
{
	PhotoMetaGenHelper *self = reinterpret_cast<PhotoMetaGenHelper *>(reqId);
	return (self != NULL) ? (int)self->m_canceled : 0;
}

void PhotoMetaGenHelper::DoneCb(int32_t reqId, bool succeeded, void *errInfo)
{
	(void)reqId;
	(void)succeeded;
	(void)errInfo;
}

void PhotoMetaGenHelper::ProgressCb(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
				    void *errInfo)
{
	(void)index;
	(void)errInfo;
	PhotoMetaGenHelper *self = reinterpret_cast<PhotoMetaGenHelper *>(reqId);
	if (self != NULL) {
		self->m_mrid = 0;
		if (rowids != NULL && rowids->size() != 0)
			self->m_mrid = (*rowids)[0];
	}
}

int PhotoMetaGenHelper::Generate(paf::string filePath, const AvMediaPhotoMetaData *meta,
				 dbutil::Connection *conn, metagen::MDGenerator *metaGen,
				 metagen::Session *session, SceInt64 mrid,
				 paf::memory::HeapAllocator *allocator, int promoteType)
{
	(void)conn;
	struct UserDataBlock {
		const void *payload;
		int payloadSize;
		const void *extra;
		int extraCount;
	} userData;
	int videoFlag = 3;
	int videoExtra = 3;

	userData.extra = NULL;
	userData.extraCount = 0;

	metagen::GenerateFileParam param;
	param.reqId = reinterpret_cast<int32_t>(this);
	param.cancelCb = PhotoMetaGenHelper::CheckCancelCb;
	param.reserved = 0;
	param.doneCb = PhotoMetaGenHelper::DoneCb;
	param.progressCb = PhotoMetaGenHelper::ProgressCb;
	param.statusCb = NULL;
	param.extraFlags = reinterpret_cast<int32_t>(allocator);
	param.filePath = filePath.c_str();
	param.promoterGuid = 0;
	param.mrid = mrid;

	if (promoteType == 4 || promoteType == 5) {
		userData.payload = &videoFlag;
		userData.payloadSize = 4;
		userData.extra = &videoExtra;
		userData.extraCount = 1;
		param.mediaMask = 0x100;
	} else {
		userData.payload = meta;
		userData.payloadSize = 1;
		param.mediaMask = 0x10;
	}
	param.userData = &userData;

	return metaGen->GenerateFile(session, &param);
}

/* ---- PhotoPromoteJob ---- */

PhotoPromoteJob::PhotoPromoteJob(AvMediaSession *session, dbutil::Connection *conn,
				 metagen::MDGenerator *metaGen, AvMediaPromoteDoneCallback doneCb,
				 paf::memory::HeapAllocator *allocator, int promoteType)
	: paf::job::JobItem("ScePhotoPromote", NULL),
	  m_metaHelper(),
	  m_sessionCopy(*session),
	  m_sessionPtr(session),
	  m_doneCb(doneCb),
	  m_conn(conn),
	  m_metaGen(metaGen),
	  m_allocator(allocator),
	  m_results(NULL),
	  m_promoteType(promoteType),
	  m_count(0),
	  m_fileHelper()
{
}

PhotoPromoteJob::~PhotoPromoteJob()
{
	if (m_results != NULL) {
		delete[] m_results;
		m_results = NULL;
	}
}

void PhotoPromoteJob::Cancel()
{
	m_metaHelper.SetCancel();
	paf::job::JobItem::Cancel();
}

int PhotoPromoteJob::TxFlushDecideCb(void *userArg)
{
	(void)userArg;
	return 1;
}

int PhotoPromoteJob::MoveFile(const paf::string &srcPath, paf::string &dstPath, int targetFolder)
{
	int category;
	switch (targetFolder) {
	case 0:
		category = AV_PATH_PHOTO_ALL;
		break;
	case 1:
		category = AV_PATH_PHOTO_CAMERA;
		break;
	case 2:
		category = AV_PATH_PHOTO_SCREENSHOT;
		break;
	default:
		return AV_PHOTO_ERR_INVALID_ARG;
	}

	dstPath = m_fileHelper.GeneratePathSimple(category, srcPath);
	if (dstPath.empty())
		return AV_PHOTO_ERR_INTERNAL;

	if (paf::LocalFile::IsFile(dstPath.c_str())) {
		dstPath = m_fileHelper.GeneratePath(category, srcPath, true);
		if (dstPath.empty())
			return AV_PHOTO_ERR_FILE_EXISTS;
	}

	if (paf::LocalFile::RenameFile(srcPath.c_str(), dstPath.c_str()) != 0)
		return AV_PHOTO_ERR_IO;
	return 0;
}

int PhotoPromoteJob::GetContentCount(SceInt64 *outCount)
{
	if (m_conn == NULL)
		return AV_PHOTO_ERR_INTERNAL;

	*outCount = 0;

#if FW_TYPE_TOOL
	int fakeMax = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/GAME", "fake_contents_max", &fakeMax) == 0 && fakeMax == 1) {
		*outCount = PHOTO_CONTENTS_MAX;
		return 0;
	}
#endif

	dbutil::RefPtr<dbutil::Statement> stmt;
	paf::string sql("SELECT count(*) FROM tbl_VPContent");
	int err = m_conn->Prepare(sql, &stmt);
	if (err == 0) {
		err = stmt->Step(1);
		if (err == 0) {
			dbutil::Value val;
			err = stmt->GetValue(0, &val);
			if (err == 0) {
				if (val.type != SQLITE_INTEGER)
					err = AV_PHOTO_ERR_INTERNAL;
				else
					*outCount = val.data.integer;
			}
		}
	}
	if (err != 0)
		err = AV_PHOTO_ERR_INTERNAL;
	stmt.Clear();
	return err;
}

int PhotoPromoteJob::Run()
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_PHOTO_ERR_INTERNAL;

	if (m_sessionCopy.entryCount == 0)
		return AV_PHOTO_ERR_INTERNAL;

	m_count = m_sessionCopy.entryCount;
	SceInt64 existingCount = 0;
	if (GetContentCount(&existingCount) != 0) {
		for (int i = 0; i < m_count; ++i) {
			paf::LocalFile::RemoveFile(m_sessionCopy.photos[i].filePath.c_str());
			svc->SetEntryDone(m_sessionPtr, i, true);
		}
		m_count = 0;
		return AV_PHOTO_ERR_INTERNAL;
	}

	if (existingCount + m_count > PHOTO_CONTENTS_MAX) {
		for (int i = 0; i < m_count; ++i) {
			paf::LocalFile::RemoveFile(m_sessionCopy.photos[i].filePath.c_str());
			svc->SetEntryDone(m_sessionPtr, i, true);
		}
		m_count = 0;
		return AV_PHOTO_ERR_CONTENTS_MAX;
	}

	m_results = new AvMediaPromoteResultItem[m_count];
	if (m_results == NULL) {
		m_count = 0;
		return AV_PHOTO_ERR_INTERNAL;
	}

	for (int i = 0; i < m_count; ++i) {
		m_results[i].mrid = -1;
		sce_paf_memset(m_results[i].path, 0, sizeof(m_results[i].path));
	}

	svc->SetProgress(m_sessionPtr, 0);

	if (m_count == 1) {
		dbutil::RowidResult res;
		paf::string pragma("pragma journal_mode=MEMORY;");
		m_conn->Execute(pragma, 0, NULL, &res, NULL, NULL);
	} else {
		dbutil::RowidResult res;
		paf::string pragma("pragma journal_mode=DELETE;");
		m_conn->Execute(pragma, 0, NULL, &res, NULL, NULL);
	}

	metagen::DbConnectionParam connParam;
	connParam.connection = m_conn;
	metagen::SessionConfig cfg;
	cfg.txMode = 2;
	cfg.batchLimit = 0;
	cfg.flushCb = PhotoPromoteJob::TxFlushDecideCb;
	cfg.flushArg = this;

	metagen::Session *mgSession = NULL;
	int err = 0;
	if (m_metaGen->CreateSession(&connParam, &cfg, &mgSession, true) != 0) {
		err = AV_PHOTO_ERR_INTERNAL;
	} else if (m_metaGen->BeginTransaction(mgSession, 1) != 0 &&
		   m_metaGen->BeginTransaction(mgSession, 1) != 0) {
		err = AV_PHOTO_ERR_INTERNAL;
	}

	if (err == 0) {
		for (int i = 0; i < m_count; ++i) {
			if (IsCanceled())
				break;

			AvMediaPhotoEntry &entry = m_sessionCopy.photos[i];
			bool isMp4 = (sce_paf_strncasecmp(entry.ext.c_str(), ".mp4", 4) == 0);
			int mediaKind = isMp4 ? 2 : 1;
			if (svc->m_lastMediaKind != 0 && svc->m_lastMediaKind != mediaKind)
				m_metaGen->UnloadPromoters();
			svc->m_lastMediaKind = 1;

			AvMediaMemBlock memBlk("ScePhotoPromoteHeap");
			SceSize heapSize = isMp4 ? PHOTO_VIDEO_HEAP_SIZE : PHOTO_PROMOTE_HEAP_SIZE;
			err = memBlk.Alloc(heapSize);
			if (err != 0)
				break;

			paf::memory::HeapAllocator *heap =
				new paf::memory::HeapAllocator(memBlk.GetBase(), memBlk.GetSize(),
							       "ScePhotoPromoteHeap", NULL);

			paf::string targetPath;
			if (!isMp4) {
				AvMediaPhotoMetaData meta;
				meta.title = entry.title;
				meta.album = entry.album;
				meta.comment = entry.comment;
				meta.metadataPath = entry.metadataPath;
				meta.reserved = 0;
				targetPath = entry.filePath;
				err = m_metaHelper.Generate(targetPath, &meta, m_conn, m_metaGen,
							    mgSession, entry.mrid, heap, 0);
			} else {
				if (m_promoteType == 4) {
					paf::string srcStr(entry.filePath.c_str());
					MoveFile(srcStr, targetPath, entry.targetFolder);
				} else {
					targetPath = entry.filePath;
				}
				err = m_metaHelper.Generate(targetPath, NULL, m_conn, m_metaGen,
							    mgSession, entry.mrid, heap,
							    m_promoteType);
			}

			delete heap;
			memBlk.Free();

			if (err != 0) {
				switch (err) {
				case METAGEN_ERR_CANCELED:
					err = AV_PHOTO_ERR_CANCELED;
					break;
				case METAGEN_ERR_NO_MEMORY:
					err = AV_PHOTO_ERR_NO_MEMORY;
					break;
				case PHOTO_METAGEN_ERR_DB:
					err = AV_PHOTO_ERR_DB_NOT_OPEN;
					break;
				case PHOTO_METAGEN_ERR_CORRUPT:
					err = AV_PHOTO_ERR_CORRUPT_DATA;
					break;
				default:
					err = AV_PHOTO_ERR_INTERNAL;
					break;
				}
				break;
			}

			m_results[i].mrid = m_metaHelper.m_mrid;
			sce_paf_strncpy(m_results[i].path, targetPath.c_str(),
					sizeof(m_results[i].path));
			svc->IncrementProgress(m_sessionPtr);
			svc->SetEntryDone(m_sessionPtr, i, true);
		}

		if (err != 0)
			m_metaGen->RollbackTransaction(mgSession);
		else
			m_metaGen->CommitTransaction(mgSession);
		m_metaGen->DestroySession(mgSession, true);
	}

	if (err != 0) {
		for (int i = 0; i < m_count; ++i) {
			if (m_promoteType != 4)
				paf::LocalFile::RemoveFile(m_sessionCopy.photos[i].filePath.c_str());
			svc->SetEntryDone(m_sessionPtr, i, true);
			m_results[i].mrid = -1;
			sce_paf_memset(m_results[i].path, 0, sizeof(m_results[i].path));
		}
	}

	return err;
}

void PhotoPromoteJob::Finish(int result)
{
	if (m_doneCb != NULL)
		m_doneCb(m_sessionPtr, m_promoteType, result, &m_count, m_results);
	if (m_results != NULL) {
		delete[] m_results;
		m_results = NULL;
	}
}

/* ---- PhotoPromoteService ---- */

static void *mpoHeapAlloc(size_t size, void *arg)
{
	paf::memory::HeapAllocator *heap = static_cast<paf::memory::HeapAllocator *>(arg);
	if (heap != NULL)
		return heap->sce_paf_malloc(size);
	return sce_paf_malloc(size);
}

static int mpoHeapFree(void *ptr, void *arg)
{
	paf::memory::HeapAllocator *heap = static_cast<paf::memory::HeapAllocator *>(arg);
	if (heap != NULL)
		heap->sce_paf_free(ptr);
	else
		sce_paf_free(ptr);
	return 0;
}

PhotoPromoteService::PhotoPromoteService(metagen::MDGenerator *metaGen,
					 paf::memory::HeapAllocator *allocator)
	: m_db(), m_metaGen(metaGen), m_allocator(allocator), m_fileStem(), m_fileHelper()
{
	m_db.dbType = AV_DB_PHOTO;
}

int PhotoPromoteService::Init()
{
	char mountPoint[16];
	int ret = sceAppMgrMmsMount(400, mountPoint);
	if (ret == 0) {
		m_db.Create();
		return 0;
	}
	return ret;
}

int PhotoPromoteService::Term()
{
	return m_db.Destroy();
}

int PhotoPromoteService::MountAndOpen()
{
	sceAppUtilPhotoMount();

	static const char *const kPhotoDirs[3] = {
		"photo0:/CAMERA/",
		"photo0:/ALL/",
		"photo0:/SCREENSHOT/"
	};
	for (int i = 0; i < 3; ++i) {
		if (!paf::Dir::IsExist(kPhotoDirs[i])) {
			int mode = 6;
			if (sce_paf_strncmp(kPhotoDirs[i], "sd0:", sce_paf_strlen("sd0:")) == 0)
				mode = 262;
			paf::Dir::Create(kPhotoDirs[i], mode);
		}
	}

	DbSetupParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.id = 2;
	param.copyFlags = 6;
	param.dirMode = 262;
	DbSetupResult result;
	int err = SceDbSetup_C148251E(&param, &result);
	if (err != 0) {
		int action = 0;
		dbSetupHandleRecoveryError(err, "ux0:/mms/photo/AVContent.db", &action);
		m_db.isOpen = false;
	}
	m_db.Open();
	return 0;
}

int PhotoPromoteService::CloseAndUmount()
{
	m_db.Close();
	return sceAppUtilPhotoUmount();
}

bool PhotoPromoteService::SanitizeFileName(paf::string &name, bool replaceInvalid)
{
	size_t len = name.size();
	size_t pos = 0;
	size_t rem = len;

	while (pos < len) {
		uint32_t charBytes = 0;
		if (sceCesUtf8CheckCode((const uint8_t *)(name.c_str() + pos),
					(uint32_t)rem, &charBytes) != 0) {
			if (pos + 4 <= len)
				return false;
			name.erase(pos, paf::string::npos);
			return true;
		}
		if (charBytes == 1 && replaceInvalid) {
			char c = name[pos];
			if (c > 0 && c <= 31)
				return false;
			if (c == '"' || c == ':' || c == '<' || c == '>' || c == '|' ||
			    c == '*' || c == '?' || c == '/' || c == '\\') {
				name.replace(pos, 1, "_");
			}
		}
		pos += charBytes;
		rem -= charBytes;
	}
	return true;
}

int PhotoPromoteService::PrepareOutputPath(AvMediaPhotoEntry *entry,
					   const AvMediaPhotoSaveChunkParam *param)
{
	paf::string fullDir;
	paf::string relDir;
	paf::string ext;
	paf::string outPath;

	entry->ext = param->ext;
	if (!entry->ext.empty()) {
		ext = entry->ext;
	} else {
		paf::image::ImageFormat fmt =
			paf::image::Image::DetectFormat(const_cast<void *>(param->data),
							param->dataSize);
		entry->imageFormat = (int)fmt;
		switch ((int)fmt) {
		case 1:
			ext = ".png";
			break;
		case 2:
			ext = ".jpg";
			break;
		case 3:
			ext = ".tif";
			break;
		case 4:
			ext = ".gif";
			break;
		case 5:
			ext = ".bmp";
			break;
		default:
			entry->filePath.clear();
			return AV_PHOTO_ERR_UNSUPPORTED_FMT;
		}
	}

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

	if (entry->targetFolder == 1) {
		fullDir = "photo0:/CAMERA/";
		relDir = "/CAMERA/";
	} else if (entry->targetFolder == 2) {
		fullDir = "photo0:/SCREENSHOT/";
		relDir = "/SCREENSHOT/";
	} else {
		fullDir = "photo0:/ALL/";
		relDir = "/ALL/";
	}

	fullDir += bucket;
	fullDir += "/";
	relDir += bucket;
	relDir += "/";

	if (!paf::Dir::IsExist(fullDir.c_str()) && paf::Dir::Create(fullDir.c_str(), 6) != 0)
		return AV_PHOTO_ERR_INTERNAL;

	if (!entry->title.empty()) {
		m_fileStem = entry->title;
		if (!SanitizeFileName(m_fileStem, true))
			return AV_PHOTO_ERR_INVALID_ARG;
		int chars = m_fileHelper.CountUtf8Chars(m_fileStem);
		if (chars == -1)
			return AV_PHOTO_ERR_INVALID_ARG;
		if (chars > 64)
			m_fileStem = m_fileHelper.TruncateUtf8(m_fileStem, chars - 64);
		int charsWithExt = m_fileHelper.CountUtf8Chars(m_fileStem) + (int)ext.size();
		if ((unsigned int)charsWithExt > 255)
			m_fileStem = m_fileHelper.TruncateUtf8(m_fileStem, charsWithExt - 255);
	} else if (!param->fileName.empty()) {
		paf::string dirPart, filePart;
		paf::common::path::Split(param->fileName, dirPart, filePart);
		paf::common::path::SplitExt(filePart, m_fileStem, ext);
	} else {
		paf::datetime::DateTime dt = paf::datetime::DateTime::Now();
		sce_paf_snprintf(s_photoDateBuf, 0xFF, "%04d-%02d-%02d-%02d%02d%02d",
				 dt.m_year, dt.m_month, dt.m_day,
				 dt.m_hour, dt.m_minute, dt.m_second);
		m_fileStem = s_photoDateBuf;
	}

	int relTotal = (int)relDir.size() + m_fileHelper.CountUtf8Chars(m_fileStem) + (int)ext.size();
	if (relTotal > 200)
		m_fileStem = m_fileHelper.TruncateUtf8(m_fileStem, relTotal - 200);

	outPath = fullDir + m_fileStem + ext;
	int err = 0;
	if (paf::LocalFile::IsFile(outPath.c_str())) {
		if (param->overwriteMode == 0) {
			err = AV_PHOTO_ERR_FILE_EXISTS;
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
			err = AV_PHOTO_ERR_FILE_EXISTS;
		} else {
			err = AV_PHOTO_ERR_INVALID_ARG;
		}
	}

	if (err != 0) {
		entry->filePath.clear();
		return err;
	}

	entry->filePath = outPath;
	return 0;
}

bool PhotoPromoteService::IsMpoFile(const paf::string &path)
{
	bool isMpo = false;
	AvMediaMemBlock memBlk("ScePhotoServiceHeap");
	if (memBlk.Alloc(PHOTO_SERVICE_HEAP_SIZE) == 0) {
		paf::memory::HeapAllocator *heap =
			new paf::memory::HeapAllocator(memBlk.GetBase(), memBlk.GetSize(),
						       "ScePhotoServiceHeap", NULL);
		MpoCallbacks cbs;
		cbs.alloc = mpoHeapAlloc;
		cbs.allocArg = heap;
		cbs.free = mpoHeapFree;
		cbs.freeArg = heap;
		cbs.reader = NULL;
		cbs.readerArg = NULL;

		MpoHandle *mpo = NULL;
		if (MpoOpen(&mpo, &cbs, path.c_str()) == 0) {
			if (MpoSelectImage(mpo, 0) == 0 &&
			    MpoSelectSegment(mpo, JPEG_MARKER_APP2) >= 0 &&
			    MpoIsMpfSegment(mpo) != 0) {
				isMpo = true;
			}
			MpoClose(mpo);
		}
		delete heap;
		memBlk.Free();
	}
	return isMpo;
}

int PhotoPromoteService::ValidateMetadataLengths(const AvMediaPhotoEntry *entry)
{
	if (entry->targetFolder == 2) {
		if ((int)entry->title.size() >= 256 ||
		    (int)entry->album.size() >= 256 ||
		    m_fileHelper.CountUtf8Chars(entry->comment) >= 128) {
			return AV_PHOTO_ERR_INVALID_ARG;
		}
		return 0;
	}
	if (m_fileHelper.CountUtf8Chars(entry->title) < 64 &&
	    m_fileHelper.CountUtf8Chars(entry->album) < 64 &&
	    m_fileHelper.CountUtf8Chars(entry->comment) < 128) {
		return 0;
	}
	return AV_PHOTO_ERR_INVALID_ARG;
}

int PhotoPromoteService::SaveChunk(AvMediaSession *session,
				   const AvMediaPhotoSaveChunkParam *param)
{
	if (session == NULL || param == NULL)
		return AV_PHOTO_ERR_INTERNAL;

	AvMediaPhotoEntry &entry = session->photos[session->entryCount];
	entry.targetFolder = param->targetFolder;
	entry.title = param->title;
	entry.album = param->album;
	entry.comment = param->comment;

	if (param->chunkIndex == 0) {
		int err = ValidateMetadataLengths(&entry);
		if (err != 0)
			return err;
	}

#if FW_TYPE_TOOL
	int fakeNoCard = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/GAME", "fake_no_memory_card", &fakeNoCard) == 0 &&
	    (fakeNoCard == 1 || fakeNoCard == 2)) {
		return AV_PHOTO_ERR_NO_MEDIA;
	}
#endif
	if (!paf::LocalFile::Exists("ux0:"))
		return AV_PHOTO_ERR_NO_MEDIA;
	if (!m_db.isOpen)
		return AV_PHOTO_ERR_DB_NOT_OPEN;

	if (param->totalSize == 0) {
		int err = PrepareOutputPath(&entry, param);
		if (err != 0)
			return err;
		if (entry.filePath.empty())
			return AV_PHOTO_ERR_IO;
		SceMode mode = (sce_paf_strncmp(entry.filePath.c_str(), "sd0:", 4) == 0) ? 262 : 6;
		SceUID fd = sceIoOpen(entry.filePath.c_str(), PHOTO_IO_OPEN_FLAGS, mode);
		if (fd < 0)
			return AV_PHOTO_ERR_IO;
		sceIoClose(fd);
		++session->entryCount;
		return 0;
	}

	if (param->dataSize != 0) {
		if (param->chunkIndex == 0) {
			SceUInt32 blocks = (SceUInt32)(param->totalSize / 0x8000) + 13U;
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
				if (sceFsUtilGetDevInfo("ux0:", &maxSize, &freeSize) != 0)
					spaceErr = AV_PHOTO_ERR_INTERNAL;
				else if ((freeSize >> 32) == 0 &&
					 (SceUInt32)freeSize <= (blocks << 15))
					spaceErr = AV_PHOTO_ERR_NO_SPACE;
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
				return AV_PHOTO_ERR_IO;

			SceMode mode = (sce_paf_strncmp(entry.filePath.c_str(), "sd0:", 4) == 0)
					       ? 262
					       : 6;
			SceUID fd = sceIoOpen(entry.filePath.c_str(), PHOTO_IO_OPEN_FLAGS, mode);
			if (fd < 0)
				return AV_PHOTO_ERR_IO;
			entry.fd = fd;
		}

		if (entry.fd != -1) {
			SceOff off = (SceOff)param->chunkIndex * PHOTO_CHUNK_STRIDE;
			if (sceIoLseek(entry.fd, off, SCE_SEEK_SET) < 0) {
				sceIoClose(entry.fd);
				entry.fd = -1;
				return AV_PHOTO_ERR_IO;
			}
			if (sceIoWrite(entry.fd, param->data, param->dataSize) < 0) {
				sceIoClose(entry.fd);
				entry.fd = -1;
				return AV_PHOTO_ERR_IO;
			}
		}
	}

	if (param->isLast != 0) {
		sceIoClose(entry.fd);
		entry.fd = -1;
		if (entry.ext.empty() && entry.imageFormat == 2) {
			paf::string curPath(entry.filePath.c_str());
			if (IsMpoFile(curPath)) {
				paf::string oldPath = entry.filePath;
				AvMediaPhotoSaveChunkParam mpoParam(*param);
				mpoParam.ext = ".mpo";
				int err = PrepareOutputPath(&entry, &mpoParam);
				if (err != 0) {
					sceIoRemove(oldPath.c_str());
					return err;
				}
				if (entry.filePath.empty())
					return AV_PHOTO_ERR_IO;
				if (sceIoRename(oldPath.c_str(), entry.filePath.c_str()) != 0) {
					sceIoRemove(oldPath.c_str());
					return AV_PHOTO_ERR_IO;
				}
			}
		}
		++session->entryCount;
	}
	return 0;
}

void PhotoPromoteService::OnJobComplete(AvMediaSession *session, int promoteType, int result,
					int *count, AvMediaPromoteResultItem *items)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return;

	if (promoteType == 0 || promoteType == 5) {
		svc->NotifyPhotoDone(session, result, count, items);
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

int PhotoPromoteService::StartPromote(AvMediaSession *session, SceUInt32 count,
				      const AvMediaPhotoPromoteItem *items)
{
	if (count > AV_MEDIA_MAX_ENTRIES || items == NULL) {
		int zero = 0;
		OnJobComplete(session, 0, AV_PHOTO_ERR_INTERNAL, &zero, NULL);
		return AV_PHOTO_ERR_INTERNAL;
	}

	int promoteType = 0;
	if (count != 0) {
		bool hasMp4 = false;
		for (SceUInt32 i = 0; i < count; ++i) {
			AvMediaPhotoEntry &entry = session->photos[i];
			entry.filePath.assign(items[i].path, sce_paf_strlen(items[i].path));
			entry.targetFolder = items[i].targetFolder;
			entry.title.assign(items[i].title, sce_paf_strlen(items[i].title));
			entry.album.assign(items[i].album, sce_paf_strlen(items[i].album));
			entry.comment.assign(items[i].comment, sce_paf_strlen(items[i].comment));
			entry.mrid = items[i].mrid;

			if (ValidateMetadataLengths(&entry) != 0) {
				int zero = 0;
				OnJobComplete(session, 0, AV_PHOTO_ERR_INVALID_ARG, &zero, NULL);
				for (SceUInt32 j = 0; j < count; ++j)
					session->photos[j].promoted = true;
				return AV_PHOTO_ERR_INVALID_ARG;
			}

			paf::string stem, ext;
			paf::common::path::SplitExt(entry.filePath, stem, ext);
			if (sce_paf_strncasecmp(ext.c_str(), ".mp4", 4) == 0)
				hasMp4 = true;
			if (entry.ext.empty())
				entry.ext = ext;
			++session->entryCount;
		}
		if (hasMp4)
			promoteType = 5;
	}

	paf::common::SharedPtr<paf::job::JobItem> job(
		new PhotoPromoteJob(session, m_db.connection, m_metaGen,
				    PhotoPromoteService::OnJobComplete, m_allocator, promoteType));
	if (job.get() == NULL) {
		int zero = 0;
		OnJobComplete(session, 0, AV_PHOTO_ERR_INTERNAL, &zero, NULL);
		return AV_PHOTO_ERR_INTERNAL;
	}

	session->activeJob = job;
	int err = paf::job::JobQueue::default_queue->Enqueue(job);
	if (err != 0) {
		int zero = 0;
		OnJobComplete(session, 0, AV_PHOTO_ERR_INTERNAL, &zero, NULL);
	}
	return err;
}

int PhotoPromoteService::CancelPromote(AvMediaSession *session)
{
	if (session != NULL && session->activeJob.get() != NULL)
		session->activeJob->Cancel();
	return 0;
}

int PhotoPromoteService::StartCommonPromote(AvMediaSession *session, int promoteType,
					    SceUInt32 count,
					    const AvMediaCommonPromoteItem *items)
{
	if (count > AV_MEDIA_MAX_ENTRIES || items == NULL) {
		int zero = 0;
		OnJobComplete(session, promoteType, AV_PHOTO_ERR_INTERNAL, &zero, NULL);
		return AV_PHOTO_ERR_INTERNAL;
	}

	for (SceUInt32 i = 0; i < count; ++i) {
		AvMediaPhotoEntry &entry = session->photos[i];
		entry.filePath.assign(items[i].path, sce_paf_strlen(items[i].path));
		entry.targetFolder = items[i].u.photo.targetFolder;
		entry.title.assign(items[i].u.photo.title, sce_paf_strlen(items[i].u.photo.title));
		entry.album.assign(items[i].u.photo.album, sce_paf_strlen(items[i].u.photo.album));
		entry.comment.assign(items[i].u.photo.comment,
				     sce_paf_strlen(items[i].u.photo.comment));
		++session->entryCount;

		if (entry.ext.empty()) {
			paf::string stem, ext;
			paf::common::path::SplitExt(entry.filePath, stem, ext);
			entry.ext = ext;
		}
	}

	paf::common::SharedPtr<paf::job::JobItem> job(
		new PhotoPromoteJob(session, m_db.connection, m_metaGen,
				    PhotoPromoteService::OnJobComplete, m_allocator, promoteType));
	if (job.get() == NULL) {
		int zero = 0;
		OnJobComplete(session, promoteType, AV_PHOTO_ERR_INTERNAL, &zero, NULL);
		return AV_PHOTO_ERR_INTERNAL;
	}

	session->activeJob = job;
	int err = paf::job::JobQueue::default_queue->Enqueue(job);
	if (err != 0) {
		int zero = 0;
		OnJobComplete(session, promoteType, AV_PHOTO_ERR_INTERNAL, &zero, NULL);
	}
	return err;
}

int PhotoPromoteService::SetMetadataPath(AvMediaSession *session, SceUInt32 index,
					 const char *path)
{
	if (index > AV_MEDIA_MAX_ENTRIES || path == NULL)
		return AV_PHOTO_ERR_INVALID_ARG;
	session->photos[index].metadataPath.assign(path, sce_paf_strlen(path));
	return 0;
}
