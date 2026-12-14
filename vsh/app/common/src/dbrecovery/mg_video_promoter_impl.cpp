/*
 * The promoter of the MagicGate videos.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <sqlite3.h>
#include <file/localfile.h>
#include <module/module.h>
#include <appmgr/appmgr.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <db_check.h>
#include <content_operation/content_operation.h>
#include "mg_video_promoter.h"

extern "C" {
int SceMgVideo_C62CA5A7(int type, int flags, int options);
int SceMgVideo_18D553EB(int handle, void *output, int size);
int SceMgVideo_D6EE7B53(int handle);
}

#define SCE_DBUTIL_OPEN_READWRITE	0x10000002

MgVideoPromoterImpl::MgVideoPromoterImpl()
	: m_dbPath(), m_templatePath(), m_rootPath(), m_unusedStr(), m_dirModeFlag(NULL),
	  m_userData(NULL), m_ownsConn(false), m_ownsMetaGen(false), m_ownsSession(false),
	  m_totalCount(0), m_mounted(false), m_pad(false)
{
}

int MgVideoPromoterImpl::Init(MgVideoPromoterParam param)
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
		int hi = (groups[0].id[i] >> 4) & 0xF;
		int lo = groups[0].id[i] & 0xF;

		if (hi > 9)
			hexId[i * 2] = hi + 'A' - 10;
		else
			hexId[i * 2] = hi + '0';
		if (lo > 9)
			hexId[i * 2 + 1] = lo + 'A' - 10;
		else
			hexId[i * 2 + 1] = lo + '0';
	}
	SceMgVideo_D6EE7B53(handle);

	sce_paf_memset(&m_mountPoint, 0, sizeof(m_mountPoint));
	char unusedBuf[16];
	sce_paf_memset(unusedBuf, 0, sizeof(unusedBuf));

	if (sceAppMgrLoopBackMount(600, hexId, &m_mountPoint) == 0) {
		m_mounted = true;
	} else {
		sce_paf_snprintf(m_mountPoint.drive_id, sizeof(m_mountPoint), "xx0:");
		m_mounted = false;
	}

	char rootBuf[128];
	sce_paf_snprintf(rootBuf, sizeof(rootBuf), "%s/MPE_ROOT", m_mountPoint.drive_id);
	m_rootPath.assign(rootBuf, sce_paf_strlen(rootBuf));
	m_dbPath = "ux0:/mms/video/AVContent.db";

	m_cancelCb = param.cancelCb;
	m_progressCb = param.progressCb;
	m_flushCb = param.flushCb;
	m_doneCb = param.doneCb;
	m_allocator = param.allocator;
	m_conn = param.conn;
	m_metaGen = param.metaGen;
	m_session = param.session;
	m_reqCtx = param.reqCtx;

	param.metaGen->CountFiles(param.session, m_rootPath.c_str(), 0, &m_totalCount, (uint32_t)-1);
	return 0;
}

int MgVideoPromoterImpl::GetTotalCount(uint32_t *outCount)
{
	*outCount = m_totalCount;
	return 0;
}

void MgVideoPromoterImpl::RunGenerateDir(metagen::Session *session, metagen::MDGenerator *metaGen)
{
	metagen::GenerateDirParam *param = new metagen::GenerateDirParam();

	if (param == NULL)
		return;

	m_dirModeFlag = new int;
	*m_dirModeFlag = 2;
	m_userData = new MgDirUserData();
	m_userData->modeFlag = m_dirModeFlag;
	m_userData->modeSize = sizeof(int);
	m_userData->extra = new int(3);

	MgDirUserData *userData = m_userData;

	param->userData = userData;
	param->dirPath = m_rootPath.c_str();
	param->cancelCb = m_cancelCb;
	param->progressCb = m_progressCb;
	param->doneCb = m_doneCb;
	userData->extraCount = 1;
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
		if (m_userData->extra != NULL) {
			delete m_userData->extra;
			m_userData->extra = NULL;
		}
		if (m_userData != NULL) {
			delete m_userData;
			m_userData = NULL;
		}
	}
	delete param;
}

void MgVideoPromoterImpl::RewriteMountPath(paf::string &outPath, paf::string srcPath)
{
	paf::string rest;

	rest = srcPath.substr(srcPath.find(":") + 1, paf::string::npos);
	outPath = paf::string() + m_mountPoint.drive_id + rest;
}

struct MgvRow {
	paf::string path;
	SceInt64 mrid;
};

PAF_VECTOR_INLINE_DTOR(MgvRow)
PAF_VECTOR_INLINE_DTOR(SceInt64)
PAF_VECTOR_NOINLINE_PUSH_BACK(MgvRow, allocator<MgvRow>)

void MgVideoPromoterImpl::CleanMissingMgvEntries(dbutil::Connection *conn)
{
	paf::string sql;
	dbutil::RefPtr<dbutil::Statement> stmt;
	paf::vector<MgvRow> rows;
	paf::vector<SceInt64> missingIds;
	dbutil::Value val;
	MgvRow row;
	dbutil::Value bindVal;
	char extTag[4] = "MGV";

	row.path.clear();
	row.mrid = 0;
	sql = paf::string() + " SELECT content_path, mrid FROM " + " tbl_vpcontent WHERE " +
	      "  content_path_ext like ? ;";

	if (conn->Prepare(sql, &stmt) == 0) {
		bindVal.type = SQLITE_TEXT;
		bindVal.data.text = extTag;
		bindVal.size = sce_paf_strlen(extTag);
		if (stmt->Bind(1, &bindVal, true) == 0) {
			uint32_t colCount = stmt->m_columnCount;
			bool readFailed = false;

			while (!readFailed && stmt->Step(1) == 0) {
				for (uint32_t col = 0; col < colCount; ++col) {
					if (stmt->GetValue(col, &val) != 0) {
						readFailed = true;
						break;
					}
					if (val.type == SQLITE_INTEGER)
						row.mrid = val.data.integer;
					if (val.type == SQLITE_TEXT)
						row.path = paf::string() + val.data.text;
					if (row.path.size() != 0 && row.mrid != 0) {
						rows.push_back(row);
						row.path.clear();
						row.mrid = 0;
					}
				}
			}

			if (!readFailed) {
				for (paf::vector<MgvRow>::iterator it = rows.begin(); it != rows.end();
				     ++it) {
					paf::string localPath;

					RewriteMountPath(localPath, it->path);
					if (paf::LocalFile::Exists(localPath.c_str()))
						continue;
					missingIds.push_back(it->mrid);
				}

				if (missingIds.size() != 0) {
					paf::Module::ExtraOption opt;

					sce_paf_memset(&opt, 0, sizeof(opt));

					paf::Module *mod = new paf::Module(
						"vs0:vsh/common/content_operation.suprx", NULL, 1, &opt);

					if (mod != NULL) {
						ContentOperation op;
						ContentOperationOption delOpt;

						SceContentOperation_668CB1E5(&op);

						paf::memory::HeapAllocator *allocator = m_allocator;

						delOpt.modulesLoaded = false;
						delOpt.transaction = true;
						SceContentOperation_1A67467D(&op, conn, allocator);
						SceContentOperation_70B406BD(&op, &missingIds,
									     paf::string("main"),
									     CONTENT_OPERATION_TYPE_VIDEO,
									     &delOpt);
						delete mod;
						SceContentOperation_AF89DF37(&op);
					}
				}
			}
		}
	}
}

int MgVideoPromoterImpl::Execute()
{
	dbutil::Connection *conn = m_conn;
	metagen::MDGenerator *metaGen = m_metaGen;
	metagen::Session *session = m_session;
	int err = 0;

	/* one pass; a failed step leaves for the teardown below */
	do {
		if (conn == NULL) {
			DbCheckParam param;
			DbCheckResult res;

			param.id = 0;
			param.copyFlags = 6;
			param.dirMode = 262;
			param.optionalParam = 0;
			param.optionalFlags = 0;
			param.path = m_dbPath.c_str();
			param.initialPath = m_templatePath.c_str();
			param.option = 4;
			if ((DbCheckOpen(&param, &res) != 0 &&
			     (param.option = 4, DbCheckOpen(&param, &res)) != 0) ||
			    conn->Open(m_dbPath, SCE_DBUTIL_OPEN_READWRITE) != 0) {
				err = 3;
				break;
			}
			m_ownsConn = true;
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
		sceAppMgrUmount(m_mountPoint.drive_id);
	return 0;
}
