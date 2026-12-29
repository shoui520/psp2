/*
 * Core base operations, XML/HTTP transport, static server status fetch, and
 * HMAC-SHA1 response verification for SceNearAutoCheckin / SceNear.
 * Reimplemented from NPXS10025 0x81022c96..0x81022ff6, 0x8102dafc..0x8102db4a,
 * 0x8103003e..0x81030118, and 0x8103054c..0x81031a00.
 */
#include "near_core_internal.h"
#include "near_lists_mgr.h"
#include "near_server_api.h"

#include <common/string_util.h>
#include <libhttp.h>
#include <url/url.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <vsh/app/common/include/ini_file_processor/ini_file_processor.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_db_manager.h"
#include "../near_common/near_debug_flags.h"

extern "C" {
int vshSblQafMgrIsAllowNearTest(void);
int sceNpCommonGetNpEnviroment(char *env);
int sceRtcFormatRFC3339(char *dst, const SceRtcTick *tick, int tzMinutes);
int sceHttpsEnableOptionPrivate(int tmplId, SceUInt32 option);
int sceHttpsDisableOptionPrivate(int tmplId, SceUInt32 option);
int sceClibMemcmpConstTime(const void *a, const void *b, SceSize size);
int sceHmacSha1Digest(const void *key, SceSize keyLen, const void *data, SceSize dataLen, void *digest);
}

using namespace near_common;

static const SceUInt32 kOpLockTimeoutUs = 10000000u;
static const SceSize kHttpReadChunkSize = 0x10000u;
static const SceUInt32 kHttpConnectTimeoutUs = 30000000u;
static const SceUInt32 kHttpSendRecvTimeoutUs = 60000000u;
static const int kBxceRetryResult = 0x00851001;
static const int kBxceParseError = (int)0x80851011;
static const int kHttpAbortedErr = (int)0x80431080;
static const int kNetEintrErr = (int)0x80410104;

static const SceUInt8 s_hmacKeyMasked[20] = {
	0x17, 0x65, 0x4b, 0x83, 0x81, 0x18, 0x10, 0xb8, 0xab, 0xda,
	0x71, 0x3d, 0xf0, 0x3a, 0x7a, 0xa2, 0x9f, 0x1b, 0x8a, 0xec
};

static const SceUInt8 s_httpAuthPassMasked[32] = {
	0x50, 0x23, 0x4a, 0x4f, 0x11, 0x10, 0x0b, 0x18, 0x11, 0x11, 0x16, 0x16, 0x46, 0x05, 0x2e, 0x0a,
	0x50, 0x5e, 0x44, 0x24, 0x05, 0x04, 0x49, 0x15, 0x09, 0x32, 0x04, 0x49, 0x38, 0x28, 0x18, 0x2e
};

static paf::thread::RMutex s_fqdnMutex("SceNearCoreServerFqdnManagerMutex", 0);
static NearServerStatusInfo s_cachedServerStatus;
static SceRtcTick s_lastServerCheckTick = { 0 };
static int s_infoExtraHeaderLen = 0;

class NearBxceAllocator : public bXCe::MemAllocator {
public:
	virtual ~NearBxceAllocator() {}
	virtual void *allocate(size_t size, void *userData)
	{
		(void)userData;
		return sce_paf_malloc(size);
	}
	virtual void deallocate(void *ptr, void *userData)
	{
		(void)userData;
		sce_paf_free(ptr);
	}
};

static int httpAuthInfoCallback(int retryCount, int id, SceHttpAuthType authType,
				const char *realm, char *userName, char *password,
				int needEntity, SceUChar8 **entityBody, SceSize *entitySize,
				int *save, void *userArg)
{
	(void)retryCount;
	(void)realm;
	(void)userArg;

	if (id == 0 || userName == NULL || password == NULL || save == NULL)
		return -1;
	if (authType <= 0 || authType > 1)
		return -1;

	SceUInt8 decodedPass[32];
	sce_paf_memcpy(decodedPass, s_httpAuthPassMasked, sizeof(decodedPass));
	for (SceSize i = 0; i < sizeof(decodedPass); ++i)
		decodedPass[i] ^= 0x7Fu;

	const char *user = "c7y-near01";
	SceSize userLen = sce_paf_strlen(user);
	sce_paf_memcpy(userName, user, userLen);
	userName[userLen] = '\0';

	sce_paf_memcpy(password, decodedPass, sizeof(decodedPass));
	password[sizeof(decodedPass)] = '\0';
	*save = 0;

	if (needEntity == 1) {
		if (entityBody == NULL || entitySize == NULL)
			return -1;
		*entityBody = NULL;
		*entitySize = 0;
	}
	return 0;
}

/* 0x8102dafc..0x8102db4a */
NearOpBase::NearOpBase()
	: m_canceled(false)
{
}

NearOpBase::~NearOpBase()
{
}

int NearOpBase::Cancel()
{
	m_canceled = true;
	return 0;
}

bool NearOpBase::IsCanceled() const
{
	return m_canceled;
}

int NearOpBase::Lock()
{
	SceUInt32 timeout = kOpLockTimeoutUs;
	return sceKernelLockLwMutex(&m_lwMutex, 1, &timeout);
}

int NearOpBase::Unlock()
{
	return sceKernelUnlockLwMutex(&m_lwMutex, 1);
}

/* --- Friend / title / play_log DB sync helpers (0x8102db9c..0x8102ff7e) --- */

static const int kHttpTitleNotFoundErr = (int)0x80436003;
static const int kPlaylogNoDataErr = (int)0x80102E02;

/* 0x8102de36 */
static bool containsUserId(const paf::string &target, paf::list<paf::string> *list)
{
	for (paf::list<paf::string>::iterator it = list->begin(); it != list->end(); ++it) {
		if (*it == target)
			return true;
	}
	return false;
}

/* 0x8102db9c */
static int insertFriend(int type, const char *userId)
{
	paf::string now;
	paf::string sql;
	paf::vector<dbutil::Value> params;

	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	getCurrentNetworkTimeString(&now, 0, 0);
	NearTableCapRequest cap;
	sce_paf_memset(&cap, 0, sizeof(cap));

	if (type != 2)
		return NEAR_CORE_ERR_UNSUPPORTED;

	if (now.size() != 0)
		sql = "INSERT INTO tbl_friend (user_id, update_time) VALUES (?, ?);";
	else
		sql = "INSERT INTO tbl_friend (user_id) VALUES (?);";

	appendStringParam(params, userId);
	if (now.size() != 0)
		appendStringParam(params, now);

	dbutil::Connection *conn = dbMgr->GetConnection(8);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	cap.tableId = 8;
	cap.insertCount = 1;
	ret = dbMgr->EnsureTableCapacity(&cap);
	if (ret == 0)
		ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);

	int txRet = endDbTransaction(conn, ret);
	return (txRet != 0) ? txRet : ret;
}

/* 0x8102de7e */
static int deleteFriend(int type, const char *userId)
{
	paf::string sql;
	paf::vector<dbutil::Value> params;

	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	if (type != 2)
		return NEAR_CORE_ERR_UNSUPPORTED;

	sql = "DELETE FROM tbl_friend WHERE user_id=?;";
	dbutil::Connection *conn = dbMgr->GetConnection(8);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	appendStringParam(params, userId);
	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	int txRet = endDbTransaction(conn, ret);
	return (txRet != 0) ? txRet : ret;
}

/* 0x8102e028 */
int nearSyncFriendList(int type, paf::list<paf::string> *newList,
		       paf::list<paf::string> *curList)
{
	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	dbutil::Connection *conn = dbMgr->GetConnection(8);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;
	if (nearGetTableName(8) == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	for (paf::list<paf::string>::iterator it = curList->begin();
	     it != curList->end(); ++it) {
		if (!containsUserId(*it, newList)) {
			ret = deleteFriend(type, it->c_str());
			if (ret != 0)
				break;
		}
	}

	if (ret == 0) {
		for (paf::list<paf::string>::iterator it = newList->begin();
		     it != newList->end(); ++it) {
			if (!containsUserId(*it, curList)) {
				ret = insertFriend(type, it->c_str());
				if (ret != 0)
					break;
			}
		}
	}

	int txRet = endDbTransaction(conn, ret);
	return (txRet != 0) ? txRet : ret;
}

/* 0x8102e122 */
static int updateFriendGiftOwner(int type, const char *userId, bool hasInfo)
{
	paf::string sql;
	paf::vector<dbutil::Value> params;
	paf::string now;

	if (getCurrentNetworkTimeString(&now, 0, 0) != 0)
		return 0;

	if (type != 2)
		return NEAR_CORE_ERR_UNSUPPORTED;

	sql = "UPDATE tbl_friend SET update_time=?, gift_owner_flag=? WHERE user_id=?;";
	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	dbutil::Connection *conn = dbMgr->GetConnection(8);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	appendStringParam(params, now);
	appendBoolParam(params, hasInfo);
	appendStringParam(params, userId);

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	int txRet = endDbTransaction(conn, ret);
	return (txRet != 0) ? txRet : ret;
}

/* 0x8102e3d0 */
static int loadTitleInfo(const char *titleId, NearTmdbTitleInfoRaw *outInfo,
			 NearTitleBrowseInfo *outBrowse)
{
	if (titleId == NULL || outInfo == NULL || outBrowse == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	sce_paf_memset(outInfo, 0, sizeof(*outInfo));
	SceSize idLen = sce_paf_strlen(titleId);
	sce_paf_memcpy(outInfo->titleId, titleId, idLen);

	paf::string sql("SELECT ROWID FROM tbl_title WHERE id=?;");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, titleId);
	dbutil::RowidResult res;

	dbutil::Connection *conn = NearDbManager::GetInstance()->GetConnection(11);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
	if (ret == 0) {
		if (res.m_rowCount != 0) {
			dbutil::RefPtr<dbutil::Record> rec;
			paf::string cols("name, thumbnail_path, rating, content_id, browse_time, encounter_time, status, new_flag");
			ret = res.OpenRecord(0, cols, &rec);
			if (ret == 0) {
				paf::string str;
				int intVal = 0;
				ret = getRecordString(rec, "name", &str);
				if (ret == 0) {
					if (str.size() != 0 && str.size() < 0x81)
						sce_paf_memcpy(outInfo->name, str.c_str(), str.size());
					str.clear();
					ret = getRecordString(rec, "thumbnail_path", &str);
				}
				if (ret == 0) {
					if (str.size() != 0 && str.size() < 0x100)
						sce_paf_memcpy(outInfo->iconUrl, str.c_str(), str.size());
					ret = getRecordInt(rec, "rating", &intVal);
				}
				if (ret == 0) {
					outInfo->parentalLevel = intVal;
					str.clear();
					ret = getRecordString(rec, "content_id", &str);
				}
				if (ret == 0) {
					if (str.size() != 0 && str.size() < 0x41)
						sce_paf_memcpy(outInfo->contentId, str.c_str(), str.size());
					sce_paf_memset(outInfo->npCommId, 0, sizeof(outInfo->npCommId));
					sce_paf_memset(outBrowse, 0, sizeof(*outBrowse));
					str.clear();
					ret = getRecordString(rec, "browse_time", &str);
				}
				if (ret == 0) {
					if (str.size() != 0 && str.size() < 0x81)
						sce_paf_memcpy(outBrowse->browseTime, str.c_str(), str.size());
					str.clear();
					ret = getRecordString(rec, "encounter_time", &str);
				}
				if (ret == 0) {
					if (str.size() != 0 && str.size() < 0x81)
						sce_paf_memcpy(outBrowse->encounterTime, str.c_str(), str.size());
					ret = getRecordInt(rec, "status", &intVal);
				}
				if (ret == 0) {
					outBrowse->status = intVal;
					ret = getRecordInt(rec, "new_flag", &intVal);
				}
				if (ret == 0)
					outBrowse->isNew = (intVal == 1);
			}
		} else {
			ret = NEAR_CORE_ERR_INVALID_ARG;
		}
	}

	int txRet = endDbTransaction(conn, ret);
	return (txRet != 0) ? txRet : ret;
}

/* 0x8102e8c0 */
static int updateTitleInfo(const char *titleId, const NearTmdbTitleInfoRaw *info)
{
	if (titleId == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	dbutil::Connection *conn = NearDbManager::GetInstance()->GetConnection(11);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("UPDATE tbl_title SET name=?, thumbnail_path=?, rating=?, status=?, content_id=? WHERE id=?;");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, info->name);
	appendStringParam(params, info->iconUrl);
	appendIntParam(params, info->parentalLevel);
	appendIntParam(params, 1);
	appendStringParam(params, info->contentId);
	appendStringParam(params, titleId);

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	int txRet = endDbTransaction(conn, ret);
	return (txRet != 0) ? txRet : ret;
}

/* 0x8102ea1c */
static int insertPendingTitleRecord(const char *titleId)
{
	NearDbManager *dbMgr = NearDbManager::GetInstance();
	dbutil::Connection *conn = dbMgr->GetConnection(11);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	NearTableCapRequest cap;
	sce_paf_memset(&cap, 0, sizeof(cap));
	cap.tableId = 11;
	cap.insertCount = 1;
	(void)NearTitleIdList::GetInstance();
	cap.onTitleDelete = nearOnTitleDelete;

	int ret = dbMgr->EnsureTableCapacity(&cap);
	if (ret != 0)
		return ret;

	paf::string now;
	getCurrentNetworkTimeString(&now, 0, 0);
	paf::string sql("INSERT INTO tbl_title (id, status, encounter_time) VALUES (?, 0, ?);");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, titleId);
	appendStringParam(params, now);

	ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	int txRet = endDbTransaction(conn, ret);
	return (txRet != 0) ? txRet : ret;
}

/* 0x8102ebdc */
static bool getTitleStatus(const char *titleId, int tableId, int *outStatus)
{
	if (titleId == NULL || outStatus == NULL)
		return false;

	paf::string sql;
	if (tableId == 11)
		sql = "SELECT ROWID FROM tbl_title WHERE id = ?;";
	else if (tableId == 13)
		sql = "SELECT ROWID FROM tbl_title_mine WHERE id = ?;";

	dbutil::Connection *conn = NearDbManager::GetInstance()->GetConnection(tableId);
	if (conn == NULL)
		return false;

	paf::vector<dbutil::Value> params;
	appendStringParam(params, titleId);
	dbutil::RowidResult res;

	if (beginDbTransaction(conn, 1) != 0)
		return false;

	int ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
	if (ret == 0) {
		if (res.m_rowCount != 0) {
			dbutil::RefPtr<dbutil::Record> rec;
			ret = res.OpenRecord(0, paf::string("status"), &rec);
			if (ret == 0)
				ret = getRecordInt(rec, "status", outStatus);
		} else {
			*outStatus = 0;
			ret = NEAR_CORE_ERR_INVALID_ARG;
		}
	}
	if (endDbTransaction(conn, ret) != 0)
		return false;
	return (ret == 0);
}

/* 0x8102ee26 */
int NearTitleSyncSession::FetchAndCacheTitleInfo(const char *titleId,
						 NearTmdbTitleInfoRaw *outInfo,
						 NearTitleBrowseInfo *outBrowse,
						 int mode,
						 int unused,
						 int *outHttpStatus)
{
	if (titleId == NULL || outInfo == NULL || outBrowse == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int status = 0;
	NearTitleIdList *titleList = NearTitleIdList::GetInstance();
	if (titleList == NULL)
		return NEAR_CORE_ERR_FAILED;

	bool exists = getTitleStatus(titleId, 11, &status);
	outBrowse->status = status;

	int ret = 0;
	if (!(exists && status == 1)) {
		if (!exists)
			ret = insertPendingTitleRecord(titleId);
		if (ret == 0)
			ret = titleList->OpenSession(&m_titleSession);

		NearTmdbTitleInfoRaw fetched;
		if (ret == 0)
			ret = titleList->GetTitleInfo(m_titleSession, titleId, &fetched,
						      mode, outHttpStatus, unused);
		if (ret == 0)
			ret = titleList->CloseSession(m_titleSession);
		if (ret == 0) {
			m_titleSession = NULL;
			sce_paf_memcpy(outInfo, &fetched, sizeof(*outInfo));
			ret = updateTitleInfo(titleId, &fetched);
		}
	}
	if (ret == 0)
		ret = loadTitleInfo(titleId, outInfo, outBrowse);

	if (m_titleSession != NULL) {
		titleList->CloseSession(m_titleSession);
		m_titleSession = NULL;
	}
	return ret;
}

/* 0x8102ef3e */
int NearTitleSyncSession::InsertPlayLog(const NearNeighborInfo *neighbor,
					const NearEmotEntry *entry,
					int *inOutMode)
{
	if (m_owner == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	dbutil::Connection *conn = dbMgr->GetConnection(6);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	int httpStatus = 0;
	NearTmdbTitleInfoRaw info;
	NearTitleBrowseInfo browse;
	NearTitleSyncSession sub(m_owner);
	if (sub.FetchAndCacheTitleInfo(entry->id.c_str(), &info, &browse,
				       *inOutMode, 0, &httpStatus) == kHttpTitleNotFoundErr) {
		*inOutMode = 1;
	}

	paf::string sql(
		"INSERT INTO tbl_play_log (title_id, title_name, user_id, last_play_time, "
		"level, emoticon_01, emoticon_02, emoticon_03) VALUES (?, ?, ?, ?, ?, ?, ?, ?);");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, entry->id.c_str());
	appendStringParam(params, info.name);
	appendStringParam(params, neighbor->jid.c_str());
	appendStringParam(params, neighbor->date);
	appendDoubleParam(params, (double)(SceInt8)entry->level);
	appendInt8Param(params, (SceInt8)entry->emot[0]);
	appendInt8Param(params, (SceInt8)entry->emot[1]);
	appendInt8Param(params, (SceInt8)entry->emot[2]);

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	int txRet = endDbTransaction(conn, ret);
	return (txRet != 0) ? txRet : ret;
}

/* 0x8102f150 */
int NearTitleSyncSession::ReplaceUserPlayLog(int type, const NearNeighborInfo *neighbor,
					     int *inOutMode)
{
	if (m_owner == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearDbManager *dbMgr = NearDbManager::GetInstance();
	if (dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	dbutil::Connection *conn = dbMgr->GetConnection(6);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("DELETE FROM tbl_play_log WHERE user_id=?;");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, neighbor->jid);

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	int count = (neighbor->contents.size() <= 5u) ? (int)neighbor->contents.size() : 5;
	NearTableCapRequest cap;
	cap.tableId = 6;
	cap.insertCount = count;
	cap.type = 0;
	cap.onTitleDelete = NULL;
	cap.onTitleMineDelete = NULL;

	ret = dbMgr->EnsureTableCapacity(&cap);
	if (ret == 0)
		ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);

	int txRet = endDbTransaction(conn, ret);
	if (txRet != 0)
		return txRet;
	if (ret != 0)
		return ret;

	paf::list<NearEmotEntry> &contents =
		const_cast<NearNeighborInfo *>(neighbor)->contents;
	for (paf::list<NearEmotEntry>::iterator it = contents.begin();
	     it != contents.end(); ++it) {
		InsertPlayLog(neighbor, &(*it), inOutMode);
	}
	return updateFriendGiftOwner(type, neighbor->jid.c_str(), neighbor->hasInfo);
}

/* 0x8102f39e */
static int loadUserIdList(int type, paf::list<paf::string> *outIds)
{
	if (outIds == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string sql;
	int tableId = 0;
	if (type == 1) {
		tableId = 7;
		sql = "SELECT ROWID FROM tbl_user;";
	} else if (type == 2) {
		tableId = 8;
		sql = "SELECT ROWID FROM tbl_friend;";
	} else {
		return NEAR_CORE_ERR_UNSUPPORTED;
	}

	dbutil::Connection *conn = NearDbManager::GetInstance()->GetConnection(tableId);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		for (int i = 0; i < res.m_rowCount; ++i) {
			dbutil::RefPtr<dbutil::Record> rec;
			paf::string userId;
			ret = res.OpenRecord(i, paf::string("user_id"), &rec);
			if (ret != 0)
				break;
			ret = getRecordString(rec, "user_id", &userId);
			if (ret != 0)
				break;
			outIds->push_back(userId);
		}
	}

	int txRet = endDbTransaction(conn, ret);
	return (txRet != 0) ? txRet : ret;
}

/* 0x8102f5aa */
int nearSyncFriendsPlayLogs(int type, NearXmlHttpRequest *http, int mode,
			    paf::list<paf::string> *userIds)
{
	if (http == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (userIds->size() == 0)
		return 0;

	paf::list<NearNeighborInfo> neighbors;
	paf::list<paf::string> existingFriends;
	int syncMode = 0;

	NearServerApi *api = static_cast<NearServerApi *>(
		nearGetServerApi(debugFlagsGetDummyServer()));
	if (api == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = api->GetUserLocation(http, userIds, &neighbors);
	if (ret != 0) {
		neighbors.clear();
		ret = 0;
	} else {
		int missing = (int)userIds->size() - (int)neighbors.size();
		if (missing < 0)
			missing = 0;
		if (mode == 2 && missing != 0) {
			for (paf::list<paf::string>::iterator it = userIds->begin();
			     it != userIds->end() && missing != 0; ++it) {
				bool found = false;
				for (paf::list<NearNeighborInfo>::iterator nit = neighbors.begin();
				     nit != neighbors.end(); ++nit) {
					if (nit->jid == *it) {
						found = true;
						break;
					}
				}
				if (!found) {
					NearNeighborInfo empty;
					empty.jid = *it;
					neighbors.push_back(empty);
					--missing;
				}
			}
		}
	}

	existingFriends.clear();
	if (mode != 2) {
		ret = loadUserIdList(2, &existingFriends);
		if (ret != 0)
			return ret;
	}

	NearTitleSyncSession session(http);
	for (paf::list<NearNeighborInfo>::iterator nit = neighbors.begin();
	     nit != neighbors.end(); ++nit) {
		if (mode == 2 || !containsUserId(nit->jid, &existingFriends))
			ret = session.ReplaceUserPlayLog(mode, &(*nit), &syncMode);
	}
	return ret;
}

/* 0x8102f884 */
static int insertTitleMineInfo(dbutil::Connection *conn, const char *titleId,
			       const NearTmdbTitleInfoRaw *info, SceRtcTick *outTick)
{
	(void)titleId;
	NearTableCapRequest cap;
	sce_paf_memset(&cap, 0, sizeof(cap));
	cap.tableId = 13;
	cap.insertCount = 1;
	(void)NearTitleIdList::GetInstance();
	cap.onTitleMineDelete = nearOnTitleMineDelete;

	int ret = NearDbManager::GetInstance()->EnsureTableCapacity(&cap);
	if (ret != 0)
		return ret;

	paf::string now;
	getCurrentNetworkTimeString(&now, 0, 0);
	paf::string sql(
		"INSERT INTO tbl_title_mine (id, name, thumbnail_path, rating, status, "
		"content_id, last_play_time, reserved_text_01) VALUES (?, ?, ?, ?, 1, ?, ?, ?);");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, info->titleId);
	appendStringParam(params, info->name);
	appendStringParam(params, info->iconUrl);
	appendIntParam(params, info->parentalLevel);
	appendStringParam(params, info->contentId);
	appendStringParam(params, now);
	appendStringParam(params, now);

	ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	if (ret != 0)
		return ret;
	return sceRtcParseRFC3339(outTick, now.c_str());
}

/* 0x8102fa50 */
static int updateTitleMineInfo(dbutil::Connection *conn, const char *titleId,
			       const NearTmdbTitleInfoRaw *info, SceRtcTick *outTick)
{
	(void)titleId;
	if (conn == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string now;
	getCurrentNetworkTimeString(&now, 0, 0);
	paf::string sql(
		"UPDATE tbl_title_mine SET name=?, thumbnail_path=?, rating=?, status=?, "
		"last_play_time=?, content_id=? WHERE id=?;");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, info->name);
	appendStringParam(params, info->iconUrl);
	appendIntParam(params, info->parentalLevel);
	appendIntParam(params, 1);
	appendStringParam(params, now);
	appendStringParam(params, info->contentId);
	appendStringParam(params, info->titleId);

	int ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	if (ret != 0)
		return ret;
	return sceRtcParseRFC3339(outTick, now.c_str());
}

/* 0x8102fbf6 */
static int updateTitleMineLastPlayTime(dbutil::Connection *conn, const char *titleId,
				       SceRtcTick *outTick)
{
	if (conn == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string now;
	getCurrentNetworkTimeString(&now, 0, 0);
	paf::string sql("UPDATE tbl_title_mine SET last_play_time=? WHERE id=?;");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, now);
	appendStringParam(params, titleId);

	int ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	if (ret != 0)
		return ret;
	return sceRtcParseRFC3339(outTick, now.c_str());
}

/* 0x8102fd78 */
int NearTitleSyncSession::SyncTitleMineBatch(paf::list<NearTitleMineTickEntry> *entries)
{
	int status = 0;
	NearTitleIdList *titleList = NearTitleIdList::GetInstance();
	if (titleList == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = titleList->OpenSession(&m_titleSession);
	if (ret != 0)
		return ret;

	dbutil::Connection *conn = NearDbManager::GetInstance()->GetConnection(13);
	if (conn == NULL)
		ret = NEAR_CORE_ERR_FAILED;
	else
		ret = beginDbTransaction(conn, 1);

	if (ret == 0) {
		int httpStatus = 0;
		for (paf::list<NearTitleMineTickEntry>::iterator it = entries->begin();
		     it != entries->end(); ++it) {
			const char *titleId = it->titleId.c_str();
			bool exists = getTitleStatus(titleId, 13, &status);
			if (exists && status == 1) {
				ret = updateTitleMineLastPlayTime(conn, titleId, &it->lastPlayTick);
				if (ret != 0)
					break;
			} else {
				NearTmdbTitleInfoRaw info;
				ret = titleList->GetTitleInfo(m_titleSession, titleId, &info,
							      0, &httpStatus, 0);
				if (ret != 0)
					break;
				if (exists)
					ret = updateTitleMineInfo(conn, titleId, &info, &it->lastPlayTick);
				else
					ret = insertTitleMineInfo(conn, titleId, &info, &it->lastPlayTick);
				if (ret != 0)
					break;
			}
		}

		if (m_titleSession != NULL) {
			titleList->CloseSession(m_titleSession);
			m_titleSession = NULL;
		}
		if (conn != NULL)
			ret = endDbTransaction(conn, 0);
	}
	return ret;
}

/* 0x8102fec6 */
bool nearHasTitleId(const char *titleId, bool *refreshed)
{
	if (titleId == NULL)
		return false;
	return NearTitleIdList::GetInstance()->HasTitleId(titleId, refreshed);
}

/* 0x8102fee2 */
int nearGetSelfPlayLevel(const char *titleId, float *outLevel)
{
	if (titleId == NULL || outLevel == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	*outLevel = 0.0f;
	SceSize len = sce_paf_strlen(titleId);
	if (len > 16)
		return NEAR_CORE_ERR_INVALID_ARG;

	char buf[17];
	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_memcpy(buf, titleId, len);

	PlaylogStats stats;
	int ret = getPlayStats(buf, 10, &stats);
	if (ret != 0)
		return (ret == kPlaylogNoDataErr) ? 0 : ret;

	*outLevel = calcPlayLevelFloat(&stats, 10);
	return 0;
}

/* 0x8103003e..0x81030118 */
NearQueryOpBase::NearQueryOpBase()
	: m_count(0)
	, m_tableType(17)
	, m_isRunning(0)
	, m_rowidResult(NULL)
{
}

NearQueryOpBase::~NearQueryOpBase()
{
	if (m_rowidResult != NULL) {
		delete m_rowidResult;
		m_rowidResult = NULL;
	}
}

int NearQueryOpBase::GetCount() const
{
	return m_count;
}

int NearQueryOpBase::GetEntry(unsigned int index, SceUInt64 *outEntry)
{
	if (outEntry == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	sce_paf_memset(outEntry, 0, sizeof(*outEntry));

	SceInt64 rowid = 0;
	if (m_rowidResult != NULL) {
		rowid = m_rowidResult->GetRowid((int)index);
	} else {
		if (index >= m_entries.size())
			return NEAR_CORE_ERR_INVALID_ARG;
		rowid = (SceInt64)m_entries[index];
	}
	*outEntry = nearMakeEntryKey(NULL, m_tableType, rowid);
	return 0;
}

int NearQueryOpBase::StartQuery(void *query)
{
	(void)query;
	int ret = Lock();
	if (ret != 0)
		return ret;
	if (m_isRunning == 1)
		m_canceled = true;
	else
		ret = NEAR_CORE_ERR_NOT_READY;
	Unlock();
	return ret;
}

/* 0x81030c02..0x81030cae */
NearStatusOpBase::NearStatusOpBase()
	: m_readyState(0)
	, m_errorCode(0)
{
}

NearStatusOpBase::~NearStatusOpBase()
{
}

int NearStatusOpBase::CheckReady()
{
	int ret = Lock();
	if (ret != 0)
		return ret;
	if (m_readyState == 1)
		m_canceled = true;
	else
		ret = NEAR_CORE_ERR_NOT_READY;
	Unlock();
	return ret;
}

/* 0x81030d08..0x81031658 */
NearXmlHttpRequest::NearXmlHttpRequest()
	: m_mutex("SceNearCoreXMLHttpRequestMutex", 0)
	, m_parser(NULL)
	, m_templateId(0)
	, m_connId(0)
	, m_reqId(0)
	, m_recvBytes(0)
	, m_totalBytes(0)
	, m_httpStatus(200)
	, m_aborted(false)
	, m_url()
{
}

NearXmlHttpRequest::~NearXmlHttpRequest()
{
	m_mutex.Lock();
	FinalizeUnlocked();
	m_mutex.Unlock();
}

int NearXmlHttpRequest::FinalizeUnlocked()
{
	if (m_parser != NULL) {
		delete m_parser;
		m_parser = NULL;
	}
	if (m_reqId > 0) {
		int ret = sceHttpDeleteRequest(m_reqId);
		m_reqId = 0;
		if (ret < 0)
			return ret;
	}
	if (m_connId > 0) {
		int ret = sceHttpDeleteConnection(m_connId);
		m_connId = 0;
		if (ret < 0)
			return ret;
	}
	if (m_templateId > 0) {
		int ret = sceHttpDeleteTemplate(m_templateId);
		m_templateId = 0;
		if (ret < 0)
			return ret;
	}
	m_aborted = false;
	return 0;
}

int NearXmlHttpRequest::Finalize()
{
	m_mutex.Lock();
	int ret = FinalizeUnlocked();
	m_mutex.Unlock();
	return ret;
}

int NearXmlHttpRequest::Initialize()
{
	static NearBxceAllocator s_bxceAlloc;
	m_mutex.Lock();
	ScebXCe_EB4E6C8D(&s_bxceAlloc, NULL);
	FinalizeUnlocked();

	m_parser = new bXCe::Sax::Parser();
	if (m_parser == NULL) {
		m_mutex.Unlock();
		return NEAR_CORE_ERR_OUT_OF_MEMORY;
	}

	int ret = m_parser->initialize(NULL);
	if (ret == 0) {
		ret = sceHttpCreateTemplate("near/0995", SCE_HTTP_VERSION_1_1, SCE_TRUE);
		if (ret >= 0) {
			m_templateId = ret;
			ret = sceHttpSetConnectTimeOut(m_templateId, kHttpConnectTimeoutUs);
		}
		if (ret == 0)
			ret = sceHttpSetSendTimeOut(m_templateId, kHttpSendRecvTimeoutUs);
		if (ret == 0)
			ret = sceHttpSetRecvTimeOut(m_templateId, kHttpSendRecvTimeoutUs);
		if (ret == 0)
			ret = sceHttpSetAuthInfoCallback(
				m_templateId,
				(SceHttpAuthInfoCallback)httpAuthInfoCallback, NULL);
		if (ret >= 0) {
			ret = sceHttpsEnableOptionPrivate(m_templateId, 357) |
			      sceHttpsDisableOptionPrivate(m_templateId, 24);
		}
	}

	if (ret < 0) {
		FinalizeUnlocked();
		m_mutex.Unlock();
		return ret;
	}

	m_connId = 0;
	m_reqId = 0;
	m_recvBytes = 0;
	m_totalBytes = 0;
	m_httpStatus = 200;
	m_aborted = false;
	m_mutex.Unlock();
	return 0;
}

int NearXmlHttpRequest::CreateConnection(const char *url)
{
	m_mutex.Lock();
	if (url == NULL) {
		m_mutex.Unlock();
		return NEAR_CORE_ERR_INVALID_ARG;
	}
	int conn = sceHttpCreateConnectionWithURL(m_templateId, url, SCE_TRUE);
	if (conn < 0) {
		m_mutex.Unlock();
		return conn;
	}
	m_connId = conn;
	m_url = url;
	m_mutex.Unlock();
	return 0;
}

int NearXmlHttpRequest::DeleteConnection()
{
	m_mutex.Lock();
	if (m_connId > 0) {
		int ret = sceHttpDeleteConnection(m_connId);
		m_connId = 0;
		if (ret < 0) {
			m_mutex.Unlock();
			return ret;
		}
	}
	m_mutex.Unlock();
	return 0;
}

void NearXmlHttpRequest::SetSaxHandler(bXCe::Sax::DocumentHandler *handler, void *userData)
{
	m_mutex.Lock();
	m_parser->setResolveEntity(true);
	if (handler != NULL)
		m_parser->setDocumentHandler(handler);
	m_parser->setUserData(userData);
	m_mutex.Unlock();
}

int NearXmlHttpRequest::AddHeader(const char *name, const char *value, unsigned int mode)
{
	m_mutex.Lock();
	if (name == NULL || value == NULL) {
		m_mutex.Unlock();
		return NEAR_CORE_ERR_INVALID_ARG;
	}
	int ret = sceHttpAddRequestHeader(m_connId, name, value, mode);
	m_mutex.Unlock();
	return (ret < 0) ? ret : 0;
}

int NearXmlHttpRequest::DisableSslVerify()
{
	m_mutex.Lock();
	int ret = sceHttpsDisableOptionPrivate(m_templateId, 63);
	m_mutex.Unlock();
	return ret;
}

int NearXmlHttpRequest::SendRequest(int method, const char *path, const void *body,
				    SceSize bodySize, paf::vector<SceUInt8> *outBinary,
				    paf::string *outXml, bool trackProgress)
{
	if (path == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	m_mutex.Lock();
	m_aborted = false;
	m_recvBytes = 0;
	m_totalBytes = 0;
	m_httpStatus = 200;
	m_mutex.Unlock();

	int ret = sceHttpCreateRequest(m_connId, method, path, bodySize);
	if (ret >= 0) {
		m_mutex.Lock();
		m_reqId = ret;
		m_mutex.Unlock();
		ret = sceHttpSendRequest(m_reqId, body, bodySize);
	}

	int statusCode = 0;
	if (ret >= 0) {
		ret = sceHttpGetStatusCode(m_reqId, &statusCode);
		if (ret >= 0 && statusCode != 200) {
			m_httpStatus = statusCode;
			ret = NEAR_CORE_ERR_HTTP_STATUS;
		}
	}

	char *headers = NULL;
	SceSize headerSize = 0;
	SceUInt64 contentLength = 0;
	if (ret >= 0)
		ret = sceHttpGetAllResponseHeaders(m_reqId, &headers, &headerSize);
	if (ret >= 0)
		ret = sceHttpGetResponseContentLength(m_reqId, &contentLength);

	if (ret >= 0) {
		int xmlLength = (int)contentLength;
		int totalLength = (int)contentLength;
		const char *infoLenStr = NULL;
		SceSize infoLenSize = 0;
		if (sceHttpParseResponseHeader(headers, headerSize, "Sce-Np-Info-Length",
					       &infoLenStr, &infoLenSize) > 0) {
			paf::string lenText;
			lenText.assign(infoLenStr, infoLenSize);
			xmlLength = sce_paf_atoi(lenText.c_str());
		}

		int binOffset = 0;
		int binLength = 0;
		if (outBinary != NULL) {
			if ((int)contentLength != xmlLength) {
				binOffset = xmlLength + s_infoExtraHeaderLen;
				binLength = (int)contentLength - binOffset;
				if (binLength < 0)
					ret = NEAR_CORE_ERR_NOT_READY;
			}
			if (ret >= 0) {
				outBinary->clear();
				if ((SceSize)binLength > outBinary->capacity())
					outBinary->reserve((SceSize)binLength);
			}
		}

		if (ret >= 0)
			ret = m_parser->reset();

		if (ret >= 0) {
			SceUInt8 *buf = new SceUInt8[kHttpReadChunkSize];
			sce_paf_memset(buf, 0, kHttpReadChunkSize);
			int offset = 0;
			int binEnd = binOffset + binLength;

			for (;;) {
				m_mutex.Lock();
				bool aborted = m_aborted;
				m_mutex.Unlock();
				if (aborted) {
					ret = NEAR_CORE_ERR_CANCELED;
					break;
				}

				int readBytes = sceHttpReadData(m_reqId, buf, kHttpReadChunkSize);
				if (readBytes < 0) {
					ret = readBytes;
					break;
				}

				int xmlStart = (-offset < 0) ? 0 : (-offset < (int)kHttpReadChunkSize ? -offset : (int)kHttpReadChunkSize);
				int xmlEnd = (xmlLength - offset < 0) ? 0 : ((xmlLength - offset < (int)kHttpReadChunkSize) ? (xmlLength - offset) : (int)kHttpReadChunkSize);
				int xmlChunk = xmlEnd - xmlStart;
				if (xmlChunk > 0) {
					bool isFinal = (SceSize)xmlChunk < kHttpReadChunkSize;
					int parseRet = m_parser->parse((const char *)(buf + xmlStart), xmlChunk, isFinal);
					bool parseOk = isFinal ? (parseRet == 0) : (parseRet == kBxceRetryResult);
					if (!parseOk) {
						ret = parseRet;
						break;
					}
					if (outXml != NULL)
						outXml->append((const char *)(buf + xmlStart), (SceSize)xmlChunk);
				}

				int bStart = (binOffset - offset < 0) ? 0 : ((binOffset - offset < (int)kHttpReadChunkSize) ? (binOffset - offset) : (int)kHttpReadChunkSize);
				int bEnd = (binEnd - offset < 0) ? 0 : ((binEnd - offset < (int)kHttpReadChunkSize) ? (binEnd - offset) : (int)kHttpReadChunkSize);
				int bChunk = bEnd - bStart;
				if (outBinary != NULL && bChunk > 0) {
					for (int i = 0; i < bChunk; ++i)
						outBinary->push_back(buf[bStart + i]);
				}

				offset += readBytes;
				if (trackProgress) {
					m_mutex.Lock();
					m_recvBytes = (SceUInt32)offset;
					m_totalBytes = (SceUInt32)totalLength;
					m_mutex.Unlock();
				}
				if ((SceSize)readBytes < kHttpReadChunkSize) {
					ret = 0;
					break;
				}
			}
			delete[] buf;
		}
	}

	m_mutex.Lock();
	if (m_reqId > 0) {
		int delRet = sceHttpDeleteRequest(m_reqId);
		m_reqId = 0;
		if (delRet < 0) {
			m_mutex.Unlock();
			return delRet;
		}
	}
	if (ret == kHttpAbortedErr || ret == kNetEintrErr)
		ret = NEAR_CORE_ERR_CANCELED;
	m_mutex.Unlock();
	return ret;
}

int NearXmlHttpRequest::GetProgress(SceUInt32 *outBytes, SceUInt32 *outTotal)
{
	m_mutex.Lock();
	if (outBytes != NULL)
		*outBytes = m_recvBytes;
	if (outTotal != NULL)
		*outTotal = m_totalBytes;
	m_mutex.Unlock();
	return 0;
}

int NearXmlHttpRequest::GetStatusCode(int *outStatus)
{
	m_mutex.Lock();
	if (outStatus == NULL) {
		m_mutex.Unlock();
		return NEAR_CORE_ERR_INVALID_ARG;
	}
	*outStatus = m_httpStatus;
	m_mutex.Unlock();
	return 0;
}

int NearXmlHttpRequest::Abort()
{
	m_mutex.Lock();
	m_aborted = true;
	int ret = 0;
	if (m_reqId > 0) {
		ret = sceHttpAbortRequest(m_reqId);
		if (ret > 0)
			ret = 0;
	}
	m_mutex.Unlock();
	return ret;
}

/* SAX handler for /np/resource/near/near.xml (0x81022ff6..0x8102342a). */
class NearServerStatusSaxHandler : public bXCe::Sax::DocumentHandler {
public:
	NearServerStatusSaxHandler()
		: m_state(0)
	{
	}

	virtual ~NearServerStatusSaxHandler() {}

	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList)
	{
		NearServerStatusInfo *info = static_cast<NearServerStatusInfo *>(userData);
		paf::string tag;
		tag.assign(name, (SceSize)length);

		if (m_state == 1) {
			if (sce_paf_strcmp(tag.c_str(), "near") != 0)
				return -1;
			int count = attrList->getLength();
			for (int i = 0; i < count; ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute((unsigned int)i));
				if (attr == NULL)
					continue;
				paf::string attrName;
				attrName.assign(attr->getName(), (SceSize)attr->getNameLength());
				paf::string attrVal;
				attrVal.assign(attr->getValue(), (SceSize)attr->getValueLength());
				if (sce_paf_strcmp(attrName.c_str(), "status") != 0 || info == NULL)
					return -1;
				info->status = attrVal;
			}
			m_state = 2;
			return 0;
		}
		if (m_state == 2) {
			if (sce_paf_strcmp(tag.c_str(), "near-fqdn") == 0 ||
			    sce_paf_strcmp(tag.c_str(), "gift-fqdn") == 0) {
				m_state = 3;
				return 0;
			}
		}
		return -1;
	}

	virtual int endElement(void *userData, const char *name, int length)
	{
		NearServerStatusInfo *info = static_cast<NearServerStatusInfo *>(userData);
		paf::string tag;
		tag.assign(name, (SceSize)length);

		if (m_state == 2) {
			if (sce_paf_strcmp(tag.c_str(), "near") == 0) {
				m_state = 1;
				return 0;
			}
			return -1;
		}
		if (m_state == 3) {
			if (sce_paf_strcmp(tag.c_str(), "near-fqdn") == 0) {
				if (info == NULL)
					return -1;
				info->nearFqdn = m_currentText;
				m_currentText.clear();
				m_state = 2;
				return 0;
			}
			if (sce_paf_strcmp(tag.c_str(), "gift-fqdn") == 0) {
				if (info == NULL)
					return -1;
				info->giftFqdn = m_currentText;
				m_currentText.clear();
				m_state = 2;
				return 0;
			}
		}
		return -1;
	}

	virtual int characters(void *userData, const char *ch, int length)
	{
		(void)userData;
		if (m_state != 3)
			return -1;
		m_currentText.append(ch, (SceSize)length);
		m_state = 3;
		return 0;
	}

	virtual int startDocument(void *userData)
	{
		(void)userData;
		if (m_state != 0)
			return -1;
		m_state = 1;
		return 0;
	}

	virtual int endDocument(void *userData)
	{
		(void)userData;
		if (m_state != 1)
			return -1;
		m_state = 0;
		return 0;
	}

	/* 0x8102343e */
	virtual int skippedText(void *userData, int tokenType, const char *text, int length)
	{
		NearServerStatusInfo *info = static_cast<NearServerStatusInfo *>(userData);
		if (m_state != 1)
			return -1;
		switch (tokenType) {
		case 10:
			m_currentText.append(text, (SceSize)length);
			m_state = 1;
			break;
		case 11: {
			m_currentText.append(text, (SceSize)length);
			const char *sigPrefix = "Sce-Np-Signature: ";
			SceSize pos = m_currentText.find(sigPrefix);
			if (pos != paf::string::npos) {
				if (info == NULL)
					return -1;
				info->signature = m_currentText.substr(pos + sce_paf_strlen(sigPrefix), 40);
			}
			m_currentText.clear();
			m_state = 1;
			break;
		}
		case 6:
		case 7:
			m_state = 1;
			break;
		default:
			break;
		}
		return 0;
	}

	paf::string m_currentText;
	paf::string m_currentTag;
	int m_state;
};

/* 0x81031658 */
bool nearVerifyServerSignature(const NearServerStatusInfo *info, const paf::string &rawXml)
{
	if (info == NULL)
		return false;

	SceUInt8 key[20];
	sce_paf_memcpy(key, s_hmacKeyMasked, sizeof(key));
	for (SceSize i = 0; i < sizeof(key); ++i)
		key[i] ^= 0x7Fu;

	const char *newline = sce_paf_strchr(rawXml.c_str(), '\n');
	if (newline == NULL)
		return false;
	SceSize bodyOffset = (SceSize)(newline - rawXml.c_str()) + 1;
	paf::string body = rawXml.substr(bodyOffset, (SceSize)-1);

	SceSize paddedLen = 0;
	while (paddedLen < body.size())
		paddedLen += 64;
	if (paddedLen == 0)
		return false;

	char *padded = new char[paddedLen];
	sce_paf_memset(padded, 0, paddedLen);
	sce_paf_snprintf(padded, paddedLen, "%s", body.c_str());

	SceUInt8 digest[20];
	sce_paf_memset(digest, 0, sizeof(digest));
	int ret = sceHmacSha1Digest(key, sizeof(key), padded, paddedLen, digest);
	delete[] padded;
	if (ret != 0)
		return false;

	paf::string hexStr = paf::common::string_util::ToString(digest, sizeof(digest));
	for (SceSize i = 0; i < hexStr.size(); ++i) {
		char c = hexStr[i];
		if (c >= 'A' && c <= 'Z')
			hexStr[i] = (char)(c + 32);
	}

	return (hexStr.size() == info->signature.size() &&
		sceClibMemcmpConstTime(hexStr.c_str(), info->signature.c_str(), hexStr.size()) == 0);
}

/* 0x8103054c */
int nearGetStaticServerUrl(paf::string *outBaseUrl, paf::string *outPath)
{
	if (outBaseUrl == NULL || outPath == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	if (vshSblQafMgrIsAllowNearTest() > 0) {
		IniFileProcessor ini;
		IniConfig initParam;
		char *urlBuf = new char[256];
		sce_paf_memset(urlBuf, 0, 256);

		int ret = ini.initialize(&initParam);
		if (ret == 0) {
			ret = ini.open("ux0:data/debug_config.ini", "r", 0);
			if (ret == 0)
				ret = ini.get("STATIC_SERVER_URL", urlBuf, 256, 0);
		}
		ini.close();
		ini.terminate();

		if (ret == 0) {
			paf::string urlStr(urlBuf);
			paf::Url parsedUrl(urlStr);
			*outBaseUrl = parsedUrl.GetBaseUrlString();
			*outPath = parsedUrl.GetPathString();
			delete[] urlBuf;
			return 0;
		}
		delete[] urlBuf;
	}

	char env[16];
	int ret = sceNpCommonGetNpEnviroment(env);
	if (ret < 0)
		return ret;

	char url[128];
	sce_paf_snprintf(url, sizeof(url), "http://static-resource.%s.community.playstation.net", env);
	*outBaseUrl = url;
	*outPath = "/np/resource/near/near.xml";
	return ret;
}

/* 0x8103075a */
int nearFetchStaticServerStatus(NearXmlHttpRequest *http, NearServerStatusInfo *outInfo)
{
	if (http == NULL || outInfo == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceRtcTick now;
	SceRtcTick yesterday;
	int ret = getCurrentTick(&now);
	if (ret != 0)
		return ret;
	ret = sceRtcTickAddDays(&yesterday, &now, -1);
	if (ret != 0)
		return ret;

	s_fqdnMutex.Lock();
	if (yesterday.tick <= s_lastServerCheckTick.tick) {
		outInfo->signature = s_cachedServerStatus.signature;
		outInfo->status = s_cachedServerStatus.status;
		outInfo->nearFqdn = s_cachedServerStatus.nearFqdn;
		outInfo->giftFqdn = s_cachedServerStatus.giftFqdn;
		s_fqdnMutex.Unlock();
		return 0;
	}
	s_fqdnMutex.Unlock();

	paf::string baseUrl;
	paf::string path;
	ret = nearGetStaticServerUrl(&baseUrl, &path);
	if (ret != 0)
		return ret;

	NearServerStatusSaxHandler handler;
	http->SetSaxHandler(&handler, outInfo);
	paf::string rawXml;

	ret = http->CreateConnection(baseUrl.c_str());
	if (ret >= 0) {
		int reqRet = http->SendRequest(SCE_HTTP_METHOD_GET, path.c_str(),
					       NULL, 0, NULL, &rawXml, false);
		if (reqRet == NEAR_CORE_ERR_HTTP_STATUS)
			ret = NEAR_CORE_ERR_SRV_HTTP_ERROR;
		else if (reqRet == kBxceParseError)
			ret = NEAR_CORE_ERR_SRV_PARSE_ERROR;
		else
			ret = reqRet;
		if (ret >= 0)
			ret = http->DeleteConnection();
	}
	if (ret != 0) {
		http->DeleteConnection();
		return ret;
	}

	if (!nearVerifyServerSignature(outInfo, rawXml))
		return NEAR_CORE_ERR_SRV_BAD_SIGNATURE;

	if (sce_paf_strcmp(outInfo->status.c_str(), "alive") == 0) {
		s_fqdnMutex.Lock();
		s_cachedServerStatus.signature = outInfo->signature;
		s_cachedServerStatus.status = outInfo->status;
		s_cachedServerStatus.nearFqdn = outInfo->nearFqdn;
		s_cachedServerStatus.giftFqdn = outInfo->giftFqdn;
		s_lastServerCheckTick = now;
		s_fqdnMutex.Unlock();
		return 0;
	}
	if (sce_paf_strcmp(outInfo->status.c_str(), "maintenance") == 0)
		return NEAR_CORE_ERR_SRV_MAINTENANCE;
	if (sce_paf_strcmp(outInfo->status.c_str(), "before") == 0)
		return NEAR_CORE_ERR_SRV_BEFORE;
	if (sce_paf_strcmp(outInfo->status.c_str(), "end") == 0)
		return NEAR_CORE_ERR_SRV_END;
	return NEAR_CORE_ERR_SRV_PARSE_ERROR;
}

/* 0x8104fb96 */
int nearGetGiftDataDbPath(paf::string *outPath)
{
	if (outPath == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	DebugFlags flags;
	debugFlagsCopy(DebugFlags::GetInstance(), &flags);

	*outPath = flags.useUx0Dummy ? "ux0:data/near/gift" : "host0:near/gift";
	outPath->append("/");
	outPath->append("giftdata.db");
	return 0;
}

static const char *const kNearTableNames[17] = {
	"tbl_privacy_area",
	"tbl_location",
	"tbl_spot",
	"tbl_rank",
	"tbl_rank_item",
	"tbl_radar_item",
	"tbl_play_log",
	"tbl_user",
	"tbl_friend",
	"tbl_players_met",
	"tbl_play_log",
	"tbl_title",
	"tbl_title_profile",
	"tbl_title_mine",
	"tbl_gift",
	"tbl_status",
	"tbl_send_gift"
};

/* 0x8101d800 */
const char *nearGetTableName(int tableId)
{
	if (tableId < 0 || tableId >= 17)
		return NULL;
	return kNearTableNames[tableId];
}

/* 0x8101d84a */
SceUInt64 nearMakeEntryKey(NearDbManager *dbMgr, int tableId, SceInt64 rowid)
{
	(void)dbMgr;
	SceUInt32 lo = (SceUInt32)((SceUInt64)rowid & 0xFFFFFFFFu);
	SceUInt32 hi = ((SceUInt32)((SceUInt64)rowid >> 32) & 0xFFFFu) |
		       (((SceUInt32)tableId & 0x7Fu) << 24);
	return ((SceUInt64)hi << 32) | (SceUInt64)lo;
}

/* 0x8103019e */
NearStatusFlags *NearStatusFlags::GetInstance()
{
	static NearStatusFlags s_instance;
	return &s_instance;
}

/* 0x810301fa */
int NearStatusFlags::Initialize(NearDbManager *dbMgr)
{
	m_dbMgr = dbMgr;
	return 0;
}

/* 0x81030200 */
int NearStatusFlags::Finalize()
{
	m_dbMgr = NULL;
	return 0;
}

/* 0x81030208 */
int NearStatusFlags::GetFlags(bool *outHasPostedLocation, bool *outHasPostedEmot)
{
	dbutil::Connection *conn = m_dbMgr->GetConnection(15);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	beginDbTransaction(conn, 1);

	paf::string sql("SELECT rowid,reserved_int_01, reserved_int_02 FROM tbl_status;");
	dbutil::RowidResult res;
	int ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		if (res.m_rowCount == 1) {
			dbutil::RefPtr<dbutil::Record> rec;
			paf::string cols("reserved_int_01, reserved_int_02");
			ret = res.OpenRecord(0, cols, &rec);
			if (ret == 0) {
				ret = getRecordBool(rec, "reserved_int_01", outHasPostedLocation);
				if (ret == 0)
					ret = getRecordBool(rec, "reserved_int_02", outHasPostedEmot);
			}
		} else {
			ret = NEAR_CORE_ERR_NOT_READY;
		}
	}

	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x81030424 */
int NearStatusFlags::SetFlags(bool hasPostedLocation, bool hasPostedEmot)
{
	dbutil::Connection *conn = m_dbMgr->GetConnection(15);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::string sql("UPDATE tbl_status SET reserved_int_01=?, reserved_int_02=? ;");
	paf::vector<dbutil::Value> params;
	appendBoolParam(params, hasPostedLocation);
	appendBoolParam(params, hasPostedEmot);

	dbutil::RowidResult res;
	ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);

	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}
