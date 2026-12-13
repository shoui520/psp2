/*
 * video_promote.cpp: MgVideoPromoter, VideoPromoteJob, VideoMetaGenHelper,
 * and VideoPromoteService for SceAvMediaService.
 */
#include "av_media_service.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/path.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <module/module.h>
#include <dbutil/statement.h>
#include <dbsetup/dbsetup.h>
#include <content_operation/content_operation.h>
#include <livespace_db/lsdb_keys.h>

extern "C" {
int SceMgVideo_C62CA5A7(int type, int flags, int options);
int SceMgVideo_18D553EB(int handle, void *output, int size);
int SceMgVideo_D6EE7B53(int handle);
}

#define VIDEO_CONTENTS_MAX		1000
#define VIDEO_PROMOTE_HEAP_SIZE		0x300000U
#define SCE_DBUTIL_OPEN_READWRITE	0x10000002

#define METAGEN_ERR_CANCELED		((int)0x80103F20)
#define METAGEN_ERR_NO_MEMORY		((int)0x80103F17)
#define METAGEN_ERR_MGV_FAILED		((int)0x80103F02)

/* Internal MagicGate (MGV) directory promoter (120 bytes) */
class MgVideoPromoterImpl {
public:
	MgVideoPromoterImpl();

	int Init(metagen::CancelCallback cancelCb, metagen::ProgressCallback progressCb,
		 metagen::TxFlushDecideCallback flushCb, metagen::DoneCallback doneCb,
		 paf::memory::HeapAllocator *allocator, dbutil::Connection *conn,
		 metagen::MDGenerator *metaGen, metagen::Session *session, void *reqCtx);
	int GetTotalCount(uint32_t *outCount);
	void RunGenerateDir(metagen::Session *session, metagen::MDGenerator *metaGen);
	void RewriteMountPath(paf::string &outPath, const paf::string &srcPath);
	void CleanMissingMgvEntries(dbutil::Connection *conn);
	int Execute();
	int Unmount();

	metagen::CancelCallback m_cancelCb;		/* +0x00 */
	metagen::ProgressCallback m_progressCb;		/* +0x04 */
	metagen::TxFlushDecideCallback m_flushCb;	/* +0x08 */
	metagen::DoneCallback m_doneCb;			/* +0x0C */
	paf::memory::HeapAllocator *m_allocator;	/* +0x10 */
	dbutil::Connection *m_conn;			/* +0x14 */
	metagen::MDGenerator *m_metaGen;		/* +0x18 */
	metagen::Session *m_session;			/* +0x1C */
	void *m_reqCtx;					/* +0x20 */
	paf::string m_dbPath;				/* +0x24 */
	paf::string m_templatePath;			/* +0x30 */
	paf::string m_rootPath;				/* +0x3C */
	paf::string m_unusedStr;			/* +0x48 */
	int *m_dirModeFlag;				/* +0x54 */
	void *m_userData;				/* +0x58 */
	bool m_ownsConn;				/* +0x5C */
	bool m_ownsMetaGen;				/* +0x5D */
	bool m_ownsSession;				/* +0x5E */
	uint32_t m_totalCount;				/* +0x60 */
	char m_mountPoint[16];				/* +0x64 */
	bool m_mounted;					/* +0x74 */
	bool m_pad;					/* +0x75 */
};

/* Handle wrapper around MgVideoPromoterImpl (4 bytes) */
class MgVideoPromoter {
public:
	MgVideoPromoter();
	~MgVideoPromoter();

	int Init(metagen::CancelCallback cancelCb, metagen::ProgressCallback progressCb,
		 metagen::TxFlushDecideCallback flushCb, metagen::DoneCallback doneCb,
		 paf::memory::HeapAllocator *allocator, dbutil::Connection *conn,
		 metagen::MDGenerator *metaGen, metagen::Session *session, void *reqCtx);
	int Execute();
	int GetTotalCount(uint32_t *outCount);

	MgVideoPromoterImpl *m_impl;
};

/* Metadata generator helper embedded inside VideoPromoteJob (40 bytes) */
class VideoMetaGenHelper {
public:
	VideoMetaGenHelper();
	virtual ~VideoMetaGenHelper();

	int GenerateFile(paf::string filePath, const char *origPath, dbutil::Connection *conn,
			 metagen::MDGenerator *metaGen, metagen::Session *session,
			 paf::memory::HeapAllocator *allocator);
	int GenerateMgv(AvMediaSession *avSession, const char *srcPath, dbutil::Connection *conn,
			metagen::MDGenerator *metaGen, metagen::Session *session,
			paf::memory::HeapAllocator *allocator);
	void SetCancel();

	static int CheckCancelCb(int32_t reqId);
	static void DoneCb(int32_t reqId, bool succeeded, void *errInfo);
	static void ProgressCb(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
			       void *errInfo);
	static void MgvProgressCb(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
				  void *errInfo);

	AvMediaSession *m_session;		/* +0x04 */
	bool m_canceled;			/* +0x08 */
	SceInt64 m_mrid;			/* +0x10 */
	MgVideoPromoter *m_mgvPromoter;		/* +0x18 */
	paf::Module *m_contentOpMod;		/* +0x1C */
	uint32_t m_mgvTotal;			/* +0x20 */
};

/* its deleting destructor holds this body in full */
#pragma control %push autoinlinesize=50
VideoMetaGenHelper::~VideoMetaGenHelper()
{
	if (m_mgvPromoter != NULL)
		delete m_mgvPromoter;
	if (m_contentOpMod == NULL)
		m_contentOpMod = NULL;
}
#pragma control %pop autoinlinesize

VideoMetaGenHelper::VideoMetaGenHelper()
	: m_session(NULL), m_canceled(false), m_mrid(0),
	  m_mgvPromoter(NULL), m_contentOpMod(NULL), m_mgvTotal(0)
{
}

void VideoMetaGenHelper::SetCancel()
{
	m_canceled = true;
}

/* Background job promoting video files (10992 bytes) */
class VideoPromoteJob : public paf::job::JobItem {
public:
	VideoPromoteJob(AvMediaSession *session, int count,
			const AvMediaVideoPromoteItem *items, int overwriteMode,
			dbutil::Connection *conn, metagen::MDGenerator *metaGen,
			AvMediaPromoteDoneCallback doneCb,
			paf::memory::HeapAllocator *allocator, int promoteType);
	virtual ~VideoPromoteJob();
	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

	int MoveVideoFile(const paf::string &srcPath, paf::string &dstPath, int isMarlin);
	static int TxFlushDecideCb(void *userArg);

	AvMediaSession *m_sessionPtr;				/* +0x001C */
	int m_count;						/* +0x0020 */
	AvMediaVideoPromoteItem m_items[AV_MEDIA_MAX_ENTRIES];	/* +0x0024..+0x2AA3 */
	int m_overwriteMode;					/* +0x2AA4 */
	dbutil::Connection *m_conn;				/* +0x2AA8 */
	metagen::MDGenerator *m_metaGen;			/* +0x2AAC */
	AvMediaPromoteDoneCallback m_doneCb;			/* +0x2AB0 */
	paf::memory::HeapAllocator *m_allocator;		/* +0x2AB4 */
	VideoMetaGenHelper m_metaHelper;			/* +0x2AB8..+0x2ADF */
	AvMediaPromoteResultItem *m_results;			/* +0x2AE0 */
	int m_promoteType;					/* +0x2AE4 */
	AvMediaFileHelper m_fileHelper;				/* +0x2AE8 */
};

/* ---- MgVideoPromoter ---- */

MgVideoPromoter::MgVideoPromoter() : m_impl(NULL)
{
}

MgVideoPromoter::~MgVideoPromoter()
{
	delete m_impl;
}

int MgVideoPromoter::Init(metagen::CancelCallback cancelCb, metagen::ProgressCallback progressCb,
			  metagen::TxFlushDecideCallback flushCb, metagen::DoneCallback doneCb,
			  paf::memory::HeapAllocator *allocator, dbutil::Connection *conn,
			  metagen::MDGenerator *metaGen, metagen::Session *session, void *reqCtx)
{
	m_impl = new MgVideoPromoterImpl();
	if (m_impl == NULL)
		return 2;
	return m_impl->Init(cancelCb, progressCb, flushCb, doneCb,
			    allocator, conn, metaGen, session, reqCtx);
}

int MgVideoPromoter::Execute()
{
	if (m_impl == NULL)
		return 4;
	int err = m_impl->Execute();
	if (err == 0) {
		m_impl->Unmount();
		return 0;
	}
	return err;
}

int MgVideoPromoter::GetTotalCount(uint32_t *outCount)
{
	return m_impl->GetTotalCount(outCount);
}

/* ---- MgVideoPromoterImpl ---- */

MgVideoPromoterImpl::MgVideoPromoterImpl()
	: m_dbPath(), m_templatePath(), m_rootPath(), m_unusedStr(),
	  m_dirModeFlag(NULL), m_userData(NULL), m_ownsConn(false),
	  m_ownsMetaGen(false), m_ownsSession(false), m_totalCount(0),
	  m_mounted(false), m_pad(false)
{
}

int MgVideoPromoterImpl::Init(metagen::CancelCallback cancelCb,
			      metagen::ProgressCallback progressCb,
			      metagen::TxFlushDecideCallback flushCb,
			      metagen::DoneCallback doneCb,
			      paf::memory::HeapAllocator *allocator,
			      dbutil::Connection *conn,
			      metagen::MDGenerator *metaGen,
			      metagen::Session *session,
			      void *reqCtx)
{
	struct MgGroupEntry {
		uint8_t id[16];
		uint8_t extra[32];
	} groups[4];

	for (int i = 0; i < 4; ++i)
		sce_paf_memset(groups[i].id, 0, 16);

	int handle = SceMgVideo_C62CA5A7(0, 0, 0);
	if (SceMgVideo_18D553EB(handle, groups, sizeof(groups)) < 0)
		return 4;

	char hexId[36];
	sce_paf_memset(hexId, 0, 33);
	for (int i = 0; i < 16; ++i) {
		uint8_t b = groups[0].id[i];
		unsigned int hi = b >> 4;
		unsigned int lo = b & 0xFU;
		hexId[i * 2] = (char)((hi <= 9) ? (hi + '0') : (hi + 'A' - 10));
		hexId[i * 2 + 1] = (char)((lo <= 9) ? (lo + '0') : (lo + 'A' - 10));
	}
	SceMgVideo_D6EE7B53(handle);

	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
	char unusedBuf[16];
	sce_paf_memset(unusedBuf, 0, sizeof(unusedBuf));

	if (sceAppMgrLoopBackMount(600, hexId, m_mountPoint) != 0) {
		sce_paf_snprintf(m_mountPoint, sizeof(m_mountPoint), "xx0:");
		m_mounted = false;
	} else {
		m_mounted = true;
	}

	char rootBuf[128];
	sce_paf_snprintf(rootBuf, sizeof(rootBuf), "%s/MPE_ROOT", m_mountPoint);
	m_rootPath.assign(rootBuf, sce_paf_strlen(rootBuf));
	m_dbPath = "ux0:/mms/video/AVContent.db";

	m_cancelCb = cancelCb;
	m_progressCb = progressCb;
	m_flushCb = flushCb;
	m_doneCb = doneCb;
	m_allocator = allocator;
	m_conn = conn;
	m_metaGen = metaGen;
	m_session = session;
	m_reqCtx = reqCtx;

	m_metaGen->CountFiles(m_session, m_rootPath.c_str(), 0, &m_totalCount, (uint32_t)-1);
	return 0;
}

int MgVideoPromoterImpl::GetTotalCount(uint32_t *outCount)
{
	*outCount = m_totalCount;
	return 0;
}

void MgVideoPromoterImpl::RunGenerateDir(metagen::Session *session, metagen::MDGenerator *metaGen)
{
	struct MgDirUserData {
		int *modeFlag;
		int modeSize;
		int *extra;
		int extraCount;
	};

	metagen::GenerateDirParam *param = new metagen::GenerateDirParam();
	if (param == NULL)
		return;

	m_dirModeFlag = new int(2);
	MgDirUserData *ud = new MgDirUserData();
	if (ud != NULL) {
		ud->modeFlag = NULL;
		ud->modeSize = 0;
		ud->extra = NULL;
		ud->extraCount = 0;
	}
	m_userData = ud;
	ud->modeFlag = m_dirModeFlag;
	ud->modeSize = 4;
	ud->extra = new int(3);
	ud->extraCount = 1;

	param->userData = ud;
	param->dirPath = m_rootPath.c_str();
	param->cancelCb = m_cancelCb;
	param->progressCb = m_progressCb;
	param->doneCb = m_doneCb;
	param->maxDepth = 0;
	param->reqId = reinterpret_cast<int32_t>(m_reqCtx);
	param->mediaMask = 0x100;
	param->extraFlags = reinterpret_cast<int32_t>(m_allocator);

	metaGen->GenerateDir(session, param);

	if (m_dirModeFlag != NULL) {
		delete m_dirModeFlag;
		m_dirModeFlag = NULL;
	}
	if (m_userData != NULL) {
		MgDirUserData *u = static_cast<MgDirUserData *>(m_userData);
		if (u->extra != NULL) {
			delete u->extra;
			u->extra = NULL;
		}
		delete u;
		m_userData = NULL;
	}
	delete param;
}

void MgVideoPromoterImpl::RewriteMountPath(paf::string &outPath, const paf::string &srcPath)
{
	size_t colonPos = srcPath.find(":");
	paf::string rest = srcPath.substr(colonPos + 1, paf::string::npos);
	outPath = paf::string("") + m_mountPoint + rest;
}

struct MgvRow {
	paf::string path;
	SceInt64 mrid;
};

/* Sony keeps push_back for the row list out of line and inlines both destructors */
PAF_VECTOR_NOINLINE_PUSH_BACK(MgvRow, paf::allocator<MgvRow>)
PAF_VECTOR_INLINE_DTOR(MgvRow)
PAF_VECTOR_INLINE_DTOR(SceInt64)

void MgVideoPromoterImpl::CleanMissingMgvEntries(dbutil::Connection *conn)
{
	paf::vector<MgvRow> rows;
	paf::vector<SceInt64> missingIds;

	paf::string sql = paf::string("") + " SELECT content_path, mrid FROM "
			  + " tbl_vpcontent WHERE " + "  content_path_ext like ? ;";

	dbutil::RefPtr<dbutil::Statement> stmt;
	if (conn->Prepare(sql, &stmt) == 0) {
		char extTag[4] = "MGV";
		dbutil::Value bindVal;
		bindVal.type = SQLITE_TEXT;
		bindVal.size = sce_paf_strlen(extTag);
		bindVal.data.text = extTag;

		if (stmt->Bind(1, &bindVal, true) == 0) {
			uint32_t colCount = stmt->m_columnCount;
			while (stmt->Step(1) == 0) {
				if (colCount == 0)
					continue;
				paf::string curPath;
				SceInt64 curId = 0;
				for (uint32_t c = 0; c < colCount; ++c) {
					dbutil::Value val;
					if (stmt->GetValue((int)c, &val) != 0)
						break;
					if (val.type == SQLITE_INTEGER)
						curId = val.data.integer;
					if (val.type == SQLITE_TEXT)
						curPath = paf::string("") + val.data.text;
					if (!curPath.empty() && curId != 0) {
						MgvRow row;
						row.path = curPath;
						row.mrid = curId;
						rows.push_back(row);
						curPath.clear();
						curId = 0;
					}
				}
			}

			for (size_t i = 0; i < rows.size(); ++i) {
				paf::string localPath;
				RewriteMountPath(localPath, rows[i].path);
				if (!paf::LocalFile::Exists(localPath.c_str()))
					missingIds.push_back(rows[i].mrid);
			}

			if (!missingIds.empty()) {
				paf::Module::ExtraOption opt;
				sce_paf_memset(&opt, 0, sizeof(opt));
				paf::Module *mod = new paf::Module("vs0:vsh/common/content_operation.suprx",
								   NULL, 1, &opt);
				if (mod != NULL) {
					ContentOperation op;
					SceContentOperation_668CB1E5(&op);
					ContentOperationOption delOpt;
					delOpt.transaction = true;
					delOpt.modulesLoaded = false;
					SceContentOperation_1A67467D(&op, conn, m_allocator);
					paf::string dbName("main");
					SceContentOperation_70B406BD(&op, &missingIds, dbName,
								     CONTENT_OPERATION_TYPE_VIDEO,
								     &delOpt);
					delete mod;
					SceContentOperation_AF89DF37(&op);
				}
			}
		}
	}

	stmt.Clear();
}

int MgVideoPromoterImpl::Execute()
{
	dbutil::Connection *conn = m_conn;
	metagen::MDGenerator *metaGen = m_metaGen;
	metagen::Session *session = m_session;
	int err = 0;

	do {
		if (conn == NULL) {
			DbSetupResult res;
			DbSetupParam param;

			param.id = 0;
			param.copyFlags = 6;
			param.dirMode = 262;
			param.optionalParam = 0;
			param.optionalFlags = 0;
			param.path = m_dbPath.c_str();
			param.initialPath = m_templatePath.c_str();
			param.option = 4;
			int ret = SceDbSetup_C148251E(&param, &res);
			if (ret != 0) {
				/* one retry */
				param.option = 4;
				ret = SceDbSetup_C148251E(&param, &res);
			}
			if (ret == 0 && conn->Open(m_dbPath, SCE_DBUTIL_OPEN_READWRITE) == 0) {
				m_ownsConn = true;
			} else {
				err = 3;
				break;
			}
		}

		if (metaGen == NULL) {
			metaGen = new metagen::MDGenerator(2);
			if (metaGen == NULL) {
				err = 3;
				break;
			}
			m_ownsMetaGen = true;
		}

		if (session == NULL) {
			metagen::DbConnectionParam connParam;
			connParam.connection = conn;
			metagen::SessionConfig cfg;
			cfg.txMode = 1;
			cfg.batchLimit = 20;
			cfg.flushCb = m_flushCb;
			cfg.flushArg = NULL;
			if (metaGen->CreateSession(&connParam, &cfg, &session, true) != 0) {
				err = 3;
				break;
			}
			m_ownsSession = true;
		}

		conn->Commit();
		CleanMissingMgvEntries(conn);
		conn->Begin(1);
		RunGenerateDir(session, metaGen);
	} while (0);

	if (m_ownsSession == true)
		metaGen->DestroySession(session, false);
	if (m_ownsMetaGen == true && metaGen != NULL)
		delete metaGen;
	if (m_ownsConn == true)
		conn->Close();
	return err;
}

int MgVideoPromoterImpl::Unmount()
{
	if (m_mounted == true)
		sceAppMgrUmount(m_mountPoint);
	return 0;
}

/* ---- VideoMetaGenHelper ---- */

int VideoMetaGenHelper::CheckCancelCb(int32_t reqId)
{
	VideoMetaGenHelper *self = reinterpret_cast<VideoMetaGenHelper *>(reqId);
	return (self != NULL) ? (int)self->m_canceled : 0;
}

void VideoMetaGenHelper::DoneCb(int32_t reqId, bool succeeded, void *errInfo)
{
	(void)reqId;
	(void)succeeded;
	(void)errInfo;
}

void VideoMetaGenHelper::ProgressCb(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
				    void *errInfo)
{
	(void)index;
	(void)errInfo;
	VideoMetaGenHelper *self = reinterpret_cast<VideoMetaGenHelper *>(reqId);
	if (self != NULL) {
		self->m_mrid = 0;
		if (rowids != NULL && rowids->size() != 0)
			self->m_mrid = (*rowids)[0];
	}
}

void VideoMetaGenHelper::MgvProgressCb(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
				       void *errInfo)
{
	(void)rowids;
	(void)errInfo;
	VideoMetaGenHelper *self = reinterpret_cast<VideoMetaGenHelper *>(reqId);
	if (self != NULL) {
		AvMediaService *svc = AvMediaService::GetInstance();
		if (svc != NULL) {
			int pct = (int)(((float)index * 100.0f) / (float)(int)self->m_mgvTotal);
			svc->SetProgress(self->m_session, pct);
		}
	}
}

int VideoMetaGenHelper::GenerateFile(paf::string filePath, const char *origPath,
				     dbutil::Connection *conn, metagen::MDGenerator *metaGen,
				     metagen::Session *session,
				     paf::memory::HeapAllocator *allocator)
{
	(void)origPath;
	(void)conn;
	uint32_t userData[4];
	sce_paf_memset(userData, 0, sizeof(userData));

	metagen::GenerateFileParam param;
	param.reqId = reinterpret_cast<int32_t>(this);
	param.mediaMask = 0x100;
	param.userData = userData;
	param.cancelCb = VideoMetaGenHelper::CheckCancelCb;
	param.reserved = 0;
	param.doneCb = VideoMetaGenHelper::DoneCb;
	param.progressCb = VideoMetaGenHelper::ProgressCb;
	param.statusCb = NULL;
	param.extraFlags = reinterpret_cast<int32_t>(allocator);
	param.filePath = filePath.c_str();
	param.promoterGuid = 0;
	param.mrid = 0;

	return metaGen->GenerateFile(session, &param);
}

int VideoMetaGenHelper::GenerateMgv(AvMediaSession *avSession, const char *srcPath,
				    dbutil::Connection *conn, metagen::MDGenerator *metaGen,
				    metagen::Session *session,
				    paf::memory::HeapAllocator *allocator)
{
	(void)srcPath;
	paf::Module::ExtraOption opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	m_contentOpMod = new paf::Module("vs0:vsh/common/content_operation.suprx", NULL, 1, &opt);
	if (m_contentOpMod == NULL)
		return METAGEN_ERR_MGV_FAILED;

	m_mgvPromoter = new MgVideoPromoter();
	if (m_mgvPromoter == NULL)
		return METAGEN_ERR_NO_MEMORY;

	m_session = avSession;
	if (m_mgvPromoter->Init(VideoMetaGenHelper::CheckCancelCb,
				VideoMetaGenHelper::MgvProgressCb,
				NULL,
				VideoMetaGenHelper::DoneCb,
				allocator, conn, metaGen, session, this) != 0) {
		return METAGEN_ERR_MGV_FAILED;
	}
	if (m_mgvPromoter->GetTotalCount(&m_mgvTotal) != 0)
		return METAGEN_ERR_MGV_FAILED;
	if (m_mgvPromoter->Execute() != 0)
		return METAGEN_ERR_MGV_FAILED;
	return 0;
}

/* ---- VideoPromoteJob ---- */

VideoPromoteJob::VideoPromoteJob(AvMediaSession *session, int count,
				 const AvMediaVideoPromoteItem *items, int overwriteMode,
				 dbutil::Connection *conn, metagen::MDGenerator *metaGen,
				 AvMediaPromoteDoneCallback doneCb,
				 paf::memory::HeapAllocator *allocator, int promoteType)
	: paf::job::JobItem("SceVideoPromote", NULL),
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
	for (int i = 0; i < count; ++i) {
		paf::string recPrefix("rec0:");
		paf::string srcPath(items[i].path);
		size_t pos = srcPath.find(recPrefix);
		if (pos == paf::string::npos) {
			sce_paf_memcpy(&m_items[i], &items[i], sizeof(AvMediaVideoPromoteItem));
		} else {
			paf::string slash("/");
			size_t slashPos = srcPath.find(slash);
			paf::string appId = srcPath.substr(pos + recPrefix.size(),
							   slashPos - (pos + recPrefix.size()));
			paf::string rest = srcPath.substr(slashPos, srcPath.size() - slashPos);
			paf::string rewritten = paf::string("") + "ux0:temp/app_work/" + appId + "/rec" + rest;
			AvMediaVideoPromoteItem tmp;
			sce_paf_memset(&tmp, 0, sizeof(tmp));
			sce_paf_strncpy(tmp.path, rewritten.c_str(), rewritten.size());
			sce_paf_memcpy(&m_items[i], &tmp, sizeof(AvMediaVideoPromoteItem));
		}
	}
}

inline VideoPromoteJob::~VideoPromoteJob()
{
	if (m_results != NULL) {
		delete[] m_results;
		m_results = NULL;
	}
}

void VideoPromoteJob::Cancel()
{
	m_metaHelper.SetCancel();
	paf::job::JobItem::Cancel();
}

int VideoPromoteJob::TxFlushDecideCb(void *userArg)
{
	(void)userArg;
	return 1;
}

int VideoPromoteJob::MoveVideoFile(const paf::string &srcPath, paf::string &dstPath, int isMarlin)
{
	if (!paf::LocalFile::IsFile(srcPath.c_str()))
		return AV_VIDEO_ERR_FILE_NOT_FOUND;

	paf::string existingMarlin;
	if (isMarlin != 0)
		existingMarlin = m_fileHelper.FindMarlinVideoPath(AV_PATH_VIDEO, srcPath, m_conn);
	else
		existingMarlin.clear();

	if (!existingMarlin.empty()) {
		paf::LocalFile::RemoveFile(existingMarlin.c_str());
		dstPath = existingMarlin;
	} else {
		dstPath = m_fileHelper.GeneratePathSimple(AV_PATH_VIDEO, srcPath);
		if (dstPath.empty())
			return AV_VIDEO_ERR_INTERNAL;

		if (paf::LocalFile::IsFile(dstPath.c_str())) {
			int err = 0;
			if (m_overwriteMode == 0) {
				dstPath = m_fileHelper.GeneratePath(AV_PATH_VIDEO, srcPath, true);
				if (dstPath.empty())
					err = AV_PHOTO_ERR_FILE_EXISTS;
			} else if (m_overwriteMode == 1) {
				paf::LocalFile::RemoveFile(dstPath.c_str());
			} else if (m_overwriteMode == 2) {
				err = AV_VIDEO_ERR_FILE_EXISTS;
			} else {
				err = AV_VIDEO_ERR_INVALID_ARG;
			}
			if (err != 0)
				return err;
		}
	}

	if (paf::LocalFile::RenameFile(srcPath.c_str(), dstPath.c_str()) != 0)
		return AV_VIDEO_ERR_IO;

	if (isMarlin != 0) {
		paf::string srcStem, dstStem, ext;
		paf::common::path::SplitExt(srcPath, srcStem, ext);
		paf::common::path::SplitExt(dstPath, dstStem, ext);
		srcStem += ".M4T";
		dstStem += ".M4T";
		if (paf::LocalFile::IsFile(srcStem.c_str()) &&
		    paf::LocalFile::RenameFile(srcStem.c_str(), dstStem.c_str()) != 0) {
			return AV_VIDEO_ERR_IO;
		}
	}
	return 0;
}

int VideoPromoteJob::Run()
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_PHOTO_ERR_INTERNAL;
	if (m_count == 0)
		return AV_VIDEO_ERR_INTERNAL;

	m_results = new AvMediaPromoteResultItem[m_count];
	if (m_results == NULL) {
		m_count = 0;
		return AV_VIDEO_ERR_INTERNAL;
	}

	for (int i = 0; i < m_count; ++i) {
		m_results[i].mrid = -1;
		sce_paf_memset(m_results[i].path, 0, sizeof(m_results[i].path));
	}

	if (svc->m_lastMediaKind != 0 && svc->m_lastMediaKind != 2)
		m_metaGen->UnloadPromoters();
	svc->m_lastMediaKind = 2;

	AvMediaMemBlock memBlk("SceVideoPromoteHeap");
	int err = memBlk.Alloc(VIDEO_PROMOTE_HEAP_SIZE);
	if (err != 0)
		return err;

	paf::memory::HeapAllocator *heap =
		new paf::memory::HeapAllocator(memBlk.GetBase(), memBlk.GetSize(),
					       "SceVideoPromoteHeap", NULL);
	svc->SetProgress(m_sessionPtr, 0);

	metagen::DbConnectionParam connParam;
	connParam.connection = m_conn;
	metagen::SessionConfig cfg;
	cfg.txMode = 2;
	cfg.batchLimit = 0;
	cfg.flushCb = VideoPromoteJob::TxFlushDecideCb;
	cfg.flushArg = this;

	metagen::Session *mgSession = NULL;
	if (m_metaGen->CreateSession(&connParam, &cfg, &mgSession, true) != 0) {
		err = AV_VIDEO_ERR_INTERNAL;
	} else if (m_metaGen->BeginTransaction(mgSession, 1) != 0 &&
		   m_metaGen->BeginTransaction(mgSession, 1) != 0) {
		err = AV_VIDEO_ERR_INTERNAL;
	}

	if (err != 0) {
		m_count = 0;
		delete heap;
		memBlk.Free();
		return AV_VIDEO_ERR_INTERNAL;
	}

	if (sce_paf_strncmp(m_items[0].path, "empr0:", sce_paf_strlen("empr0:")) == 0) {
		int isCex = vshSblAimgrIsCEX();
		int isDex = vshSblAimgrIsDEX();
		int allowMg = vshSblQafMgrIsAllowLoadMagicGate();
		if (isCex == 1 || isDex == 1 || allowMg == 1) {
			err = m_metaHelper.GenerateMgv(m_sessionPtr, m_items[0].path,
						       m_conn, m_metaGen, mgSession, heap);
			m_results[0].mrid = 0;
			sce_paf_strncpy(m_results[0].path, m_items[0].path,
					sizeof(m_results[0].path));
			if (err != 0)
				m_metaGen->RollbackTransaction(mgSession);
			else
				m_metaGen->CommitTransaction(mgSession);
			m_metaGen->DestroySession(mgSession, true);
		} else {
			m_count = 0;
			err = AV_VIDEO_ERR_INTERNAL;
			sce_paf_printf_dummy();
		}
		delete heap;
		memBlk.Free();
		return err;
	}

	for (int i = 0; i < m_count; ++i) {
		if (IsCanceled())
			break;

		paf::string srcPath(m_items[i].path);
		paf::string dstPath;
		err = MoveVideoFile(srcPath, dstPath, (int)m_items[i].meta[9]);
		if (err != 0)
			break;

		err = m_metaHelper.GenerateFile(dstPath, m_items[i].path, m_conn, m_metaGen,
						mgSession, heap);
		if (err != 0) {
			if (err == METAGEN_ERR_CANCELED)
				err = AV_VIDEO_ERR_CANCELED;
			else if (err == METAGEN_ERR_NO_MEMORY)
				err = AV_VIDEO_ERR_NO_MEMORY;
			else
				err = AV_VIDEO_ERR_INTERNAL;
			paf::LocalFile::RenameFile(dstPath.c_str(), m_items[i].path);
			break;
		}

		m_results[i].mrid = m_metaHelper.m_mrid;
		sce_paf_strncpy(m_results[i].path, dstPath.c_str(), sizeof(m_results[i].path));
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

void VideoPromoteJob::Finish(int result)
{
	if (m_doneCb != NULL)
		m_doneCb(m_sessionPtr, m_promoteType, result, &m_count, m_results);
	if (m_results != NULL) {
		delete[] m_results;
		m_results = NULL;
	}
}

/* ---- VideoPromoteService ---- */

VideoPromoteService::VideoPromoteService(metagen::MDGenerator *metaGen,
					 paf::memory::HeapAllocator *allocator)
	: m_metaGen(metaGen), m_db(), m_allocator(allocator)
{
	m_db.dbType = AV_DB_VIDEO;
}

int VideoPromoteService::Init()
{
	char mountPoint[16];
	int ret = sceAppMgrMmsMount(402, mountPoint);
	if (ret == 0) {
		m_db.Create();
		return 0;
	}
	return ret;
}

int VideoPromoteService::Term()
{
	return m_db.Destroy();
}

int VideoPromoteService::MountAndOpen()
{
	static const char *const kVideoDirs[1] = {
		"ux0:/video/"
	};
	for (int i = 0; i < 1; ++i) {
		if (!paf::Dir::IsExist(kVideoDirs[i]))
			paf::Dir::Create(kVideoDirs[i], 6);
	}
	m_db.Open();
	return 0;
}

int VideoPromoteService::CloseAndUmount()
{
	return m_db.Close();
}

void VideoPromoteService::OnJobComplete(AvMediaSession *session, int promoteType, int result,
					int *count, AvMediaPromoteResultItem *items)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return;

	if (promoteType == 0) {
		svc->NotifyVideoDone(session, result, count, items);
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

int VideoPromoteService::GetContentCount(SceUInt32 *outCount)
{
	paf::string sql = paf::string("") + "SELECT count ( * ) FROM tbl_vpcontent";
	*outCount = 0;

	dbutil::RefPtr<dbutil::Statement> stmt;
	if (m_db.connection->Prepare(sql, &stmt) != 0) {
		stmt.Clear();
		return AV_VIDEO_ERR_INTERNAL;
	}

	SceUInt32 count = 0;
	if (stmt->Step(1) == 0) {
		dbutil::Value val;
		if (stmt->GetValue(0, &val) == 0 && val.type == SQLITE_INTEGER)
			count = (SceUInt32)val.data.integer;
	}
	*outCount = count;

	stmt.Clear();
	return 0;
}

int VideoPromoteService::StartPromote(AvMediaSession *session, int count,
				      const AvMediaVideoPromoteItem *items, int overwriteMode)
{
	SceUInt32 curCount = 0;
	GetContentCount(&curCount);
	if (curCount >= VIDEO_CONTENTS_MAX) {
		int zero = 0;
		OnJobComplete(session, 0, AV_VIDEO_ERR_CONTENTS_MAX, &zero, NULL);
		return AV_VIDEO_ERR_CONTENTS_MAX;
	}

	for (int i = 0; i < count; ++i) {
		if (sce_paf_strlen(items[i].path) == 0) {
			int zero = 0;
			OnJobComplete(session, 0, AV_VIDEO_ERR_INVALID_ARG, &zero, NULL);
			return AV_VIDEO_ERR_INVALID_ARG;
		}
	}

	paf::common::SharedPtr<paf::job::JobItem> job(
		new VideoPromoteJob(session, count, items, overwriteMode, m_db.connection,
				    m_metaGen, VideoPromoteService::OnJobComplete, m_allocator, 0));
	if (job.get() == NULL) {
		int zero = 0;
		OnJobComplete(session, 0, AV_VIDEO_ERR_INTERNAL, &zero, NULL);
		return AV_VIDEO_ERR_INTERNAL;
	}

	session->activeJob = job;
	int err = paf::job::JobQueue::default_queue->Enqueue(job);
	if (err != 0) {
		int zero = 0;
		OnJobComplete(session, 0, AV_VIDEO_ERR_INTERNAL, &zero, NULL);
	}
	return err;
}

int VideoPromoteService::CancelPromote(AvMediaSession *session)
{
	if (session != NULL && session->activeJob.get() != NULL)
		session->activeJob->Cancel();
	return 0;
}

int VideoPromoteService::StartCommonPromote(AvMediaSession *session, int promoteType,
					    SceUInt32 count,
					    const AvMediaCommonPromoteItem *items)
{
	if (count == 0 || count > AV_MEDIA_MAX_ENTRIES || items == NULL) {
		int zero = 0;
		OnJobComplete(session, promoteType, AV_VIDEO_ERR_INTERNAL, &zero, NULL);
		return AV_VIDEO_ERR_INTERNAL;
	}

	AvMediaVideoPromoteItem *videoItems = new AvMediaVideoPromoteItem[count];
	if (videoItems == NULL) {
		int zero = 0;
		OnJobComplete(session, promoteType, AV_VIDEO_ERR_NO_MEMORY, &zero, NULL);
		return AV_VIDEO_ERR_NO_MEMORY;
	}

	for (SceUInt32 i = 0; i < count; ++i) {
		sce_paf_memcpy(videoItems[i].path, items[i].path, sizeof(videoItems[i].path));
		for (int j = 0; j < 16; ++j)
			videoItems[i].meta[j] = items[i].u.video.meta[j];
	}

	paf::common::SharedPtr<paf::job::JobItem> job(
		new VideoPromoteJob(session, (int)count, videoItems, 0, m_db.connection,
				    m_metaGen, VideoPromoteService::OnJobComplete,
				    m_allocator, promoteType));
	int err;
	if (job.get() == NULL) {
		int zero = 0;
		OnJobComplete(session, promoteType, AV_VIDEO_ERR_INTERNAL, &zero, NULL);
		err = AV_VIDEO_ERR_INTERNAL;
	} else {
		session->activeJob = job;
		err = paf::job::JobQueue::default_queue->Enqueue(job);
		if (err != 0) {
			int zero = 0;
			OnJobComplete(session, promoteType, AV_VIDEO_ERR_INTERNAL, &zero, NULL);
		}
	}

	delete[] videoItems;
	return err;
}
