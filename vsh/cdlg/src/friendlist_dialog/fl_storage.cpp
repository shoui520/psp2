/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * SceFriendStorage, StorageJobMgr, SubDbHelper, memory DB temp-table schema,
 * SqlQueryString, 4 SceFriendStorageJobBase subclasses, ContactEmail column
 * descriptor table, and SceFriendPresenceMgr (0x8102d6b8..0x810363c8).
 */
#include <stddef.h>
#include <stdarg.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/ref_obj.h>
#include <file/localfile.h>
#include <job/job.h>
#include <kernel/iofilemgr.h>
#include "fl_common.h"

extern "C" int SceDbrecoveryUtility_4AB1DAA9(SceInt32 errCode, const char *path, SceInt32 level);

namespace fl_dlg {

/* --- Non-static mutable SQL identifier pointer table (0x81068220..0x810682f8) --- */
const char *s_tblPlayers                  = "tbl_game_psn_players";
const char *s_tblPresence                 = "tbl_temp_psn_presence";
const char *s_tblTrophyData               = "tbl_temp_psn_trophy_data";
const char *s_tblOtherFriendsData         = "tbl_temp_psn_other_friends_data";
const char *s_tblOtherFriendId            = "tbl_temp_psn_other_friend_id";
const char *s_tblPresenceDetail           = "tbl_temp_psn_presence_detail";
const char *s_tblMultiPlatPresenceDetail  = "tbl_temp_psn_multi_platform_presence_detail";
const char *s_tblFriendReqMsg             = "tbl_temp_friend_req_msg";

const char *s_colPlayerType               = "player_type";
const char *s_colSceNpId                  = "sce_np_id";
const char *s_colFriendReqReceivedDate    = "friend_req_received_date";
const char *s_colEmailId                  = "email_id";
const char *s_colEmailType                = "tbl_contacts_email_types_email_type";
const char *s_colEmail                    = "email";
const char *s_colEmailPref                = "pref";

const char *s_colPresOnlineId             = "online_id";
const char *s_colPresOnlineStatus         = "online_status";
const char *s_colPresInGameType           = "in_game_presence_type";
const char *s_colPresPartyRoomName        = "system_party_room_name";
const char *s_colPresPartyRoomStatus      = "system_party_room_status";
const char *s_colPresPartyRoomType        = "system_party_room_type";
const char *s_colPresSortIndex            = "sort_index";

const char *s_colDetOnlineId              = "online_id";
const char *s_colDetPlatformType          = "platform_type";
const char *s_colDetGameTitle             = "current_game_title";
const char *s_colDetGameTitleId           = "current_game_title_id";
const char *s_colDetGameCommId            = "current_game_comm_id";
const char *s_colDetInGameType            = "in_game_presence_type";
const char *s_colDetInGameComment         = "in_game_status_comment";
const char *s_colDetInGameData            = "in_game_data";
const char *s_colDetInGameDataSize        = "in_game_data_size";
const char *s_colDetGameUpdateTime        = "current_game_updatetime";
const char *s_colDetGamePresStatus        = "game_presence_status";
const char *s_colDetContentId             = "content_id";

const char *s_colTrophyNpId               = "sce_np_id";
const char *s_colTrophyOnlineId           = "online_id";
const char *s_colTrophyLevel              = "level";
const char *s_colTrophyLevelProgress      = "levelprogress";
const char *s_colTrophyPlatinum           = "platinum";
const char *s_colTrophyGold               = "gold";
const char *s_colTrophySilver             = "silver";
const char *s_colTrophyBronze             = "bronze";
const char *s_colTrophyUpdateTime         = "updatetime";

const char *s_colOtherFriendsNpId         = "sce_np_id";
const char *s_colOtherFriendsOnlineId     = "otherfriend_online_id";
const char *s_colOtherFriendsAvatarUrl    = "otherfriend_avatarurl";
const char *s_colOtherFriendsColor        = "otherfriend_color";
const char *s_colOtherFriendsPlateUrl     = "otherfriend_plateurl";
const char *s_colOtherFriendsPlus         = "otherfriend_plus";
const char *s_colOtherFriendsIsCache      = "otherfriend_is_cache";

const char *s_colOtherFriendIdNpId        = "sce_np_id";
const char *s_colOtherFriendIdUpdateTime  = "updatetime";

const char *s_colReqMsgNpId               = "sce_np_id";
const char *s_colReqMsgMessage            = "message";
const char *s_colReqMsgRecvDate           = "recv_date";

/* --- Forward declarations of internal helpers --- */
struct StorageJobMgrParam {
	SceInt32 priority;
	SceSize stackSize;
	dbutil::Connection *conn;
	paf::thread::RMutex *mutex;
};

class StorageJobMgr;
class SubDbHelper;
class SqlQueryString;

__attribute__((noinline)) SceInt32 InitStorageJobMgr(const StorageJobMgrParam *param);
__attribute__((noinline)) SceInt32 TermStorageJobMgr();
void EnqueueOnlineStatusJob(const SceNpId *npId, SceInt32 status);
void EnqueuePartyPresenceJob(const SceNpId *npId, const PartyPresenceData *party);
void EnqueueGamePresenceJob(const SceNpId *npId, SceInt32 platformType,
			    const GamePresenceDetailData *detail);
void EnqueueFriendListEventJob(SceInt32 eventType, const SceNpId *npId);

__attribute__((noinline)) SceInt32 InitSubDbHelper(dbutil::Connection *conn);
__attribute__((noinline)) SceInt32 TermSubDbHelper();
SceInt32 DropTempTables();
SceInt32 CreateTempTables(dbutil::Connection *conn);
SceInt32 OpenMemoryDb(dbutil::Connection **outConn);
__attribute__((noinline)) SceInt32 InitMemoryDb(dbutil::Connection **outConn, void **outSchemaToken);
__attribute__((noinline)) SceInt32 TermMemoryDb();

void FormatSqlQuery(paf::intrusive_ptr<SqlQueryString> *outQuery, const char *fmt, ...);
__attribute__((noinline)) void BuildLatestFriendReqQuery(paf::intrusive_ptr<SqlQueryString> *outQuery);

/* --- SqlQueryString (28B, paf::common::RefObj subclass, 0x810315ec..0x8103175c) --- */
class SqlQueryString : public paf::common::RefObj {
public:
	explicit SqlQueryString(const char *str)
		: m_sql()
	{
		if (str != NULL)
			m_sql.assign(str, sce_paf_strlen(str));
	}

	virtual ~SqlQueryString()
	{
	}

	const char *c_str() const;
	const paf::string &str() const { return m_sql; }

private:
	paf::string m_sql;
};

/* 0x81031714 */
__attribute__((noinline)) const char *SqlQueryString::c_str() const
{
	return m_sql.c_str();
}

/* --- Helper to open RowidResult record by index (0x8104a314) --- */
SceInt32 OpenRowidRecordAll(dbutil::RowidResult &res, int index,
			    dbutil::RefPtr<dbutil::Record> *outRec)
{
	return res.OpenRecord(index, paf::string("*"), outRec);
}

static inline SceInt32 MapOnlineStatus(SceInt32 rawStatus)
{
	switch (rawStatus) {
	case 1:
		return 0;
	case 2:
		return 1;
	case 3:
		return 2;
	default:
		return -1;
	}
}

/* --- SceFriendStorage static singleton (0x8106820c) --- */
SceFriendStorage *SceFriendStorage::s_instance = NULL;

/* 0x8102d6b8 */
SceFriendStorage *SceFriendStorage::GetInstance()
{
	return s_instance;
}

/* 0x8102d6c4 */
paf::string GetDefaultFriendsDbPath()
{
	paf::string out((const char *)NULL, 0);
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	if (sceAppMgrGetUserDirPath(1, userDir, sizeof(userDir)) < 0)
		return paf::string((const char *)NULL, 0);
	out = userDir;
	out += "/psnfriend/database/friends.db";
	return out;
}

/* 0x8102d7dc */
__attribute__((noinline)) void ReportDbError(SceInt32 errCode, SceInt32 dbMode, bool force)
{
	paf::string path = GetDefaultFriendsDbPath();
	if (path.empty())
		return;

	SceInt32 level;
	if (dbMode == 1)
		level = 2;
	else if (dbMode == 2)
		level = 0;
	else
		level = 1;

	SceInt32 code = errCode;
	if (!force) {
		if ((static_cast<SceUInt32>(errCode) & 0x80103200u) != 0x80103200u)
			return;
		code = static_cast<SceInt32>(static_cast<SceUInt32>(errCode) & 0x7FEFCDFFu);
	}
	SceDbrecoveryUtility_4AB1DAA9(code, path.c_str(), level);
}

/* 0x8102d88a */
SceInt32 CopyFileToPath(const char *srcPath, const char *dstPath)
{
	SceInt32 srcErr = 0;
	SceInt32 dstErr = 0;
	paf::common::SharedPtr<paf::File> srcFile =
		paf::LocalFile::Open(srcPath, 1, 0, &srcErr);
	paf::common::SharedPtr<paf::File> dstFile =
		paf::LocalFile::Open(dstPath, 0x603, 6, &dstErr);

	if (srcFile.get() == NULL)
		return srcErr;
	if (dstFile.get() == NULL) {
		srcFile->Close();
		return dstErr;
	}

	void *buf = sce_paf_malloc(0x1000u);
	if (buf == NULL) {
		srcFile->Close();
		dstFile->Close();
		return kErrStorageAlloc;
	}

	SceInt32 ret = 0;
	for (;;) {
		sce_paf_memset(buf, 0, 4);
		SceInt32 nread = srcFile->Read(buf, 0x1000u);
		if (nread <= 0)
			break;
		if (dstFile->Write(buf, static_cast<size_t>(nread)) != nread) {
			ret = kErrStorageAlloc;
			break;
		}
	}

	srcFile->Close();
	dstFile->Close();
	sce_paf_free(buf);
	return ret;
}

/* 0x8102df78 / 0x8102dfb0 */
SceFriendStorage::~SceFriendStorage()
{
}

/* 0x8102db8a */
SceInt32 SceFriendStorage::Open(const paf::string &dbPath, dbutil::Connection **outConn,
				SceInt32 dbMode, SceInt32 busyTimeout)
{
	if (s_instance != NULL)
		return kErrStorageOpen;

	SceInt32 statRet;
	if (dbPath.c_str() != NULL) {
		SceIoStat st;
		sce_paf_memset(&st, 0, sizeof(st));
		SceInt32 r = sceIoGetstat(dbPath.c_str(), &st);
		statRet = (r < 0) ? r : 0;
	} else {
		statRet = kErrStorageNoPath;
	}

	if (statRet == static_cast<SceInt32>(0x80010002u)) {
		paf::string addrBookPath("ur0:contacts/database/addressbook.db");
		bool isAddrBook = (sce_paf_strcmp(dbPath.c_str(), addrBookPath.c_str()) == 0);
		SceInt32 copyRet;
		if (isAddrBook)
			copyRet = CopyFileToPath("vs0:vsh/common/mms/db_template/addressbook.db",
						 dbPath.c_str());
		else
			copyRet = CopyFileToPath("vs0:vsh/common/mms/db_template/friends.db",
						 dbPath.c_str());
		if (copyRet < 0)
			return copyRet;
	}

	void *schemaToken = NULL;
	SceInt32 ret = InitMemoryDb(outConn, &schemaToken);
	if (ret < 0) {
		ReportDbError(ret, dbMode, false);
		return ret;
	}

	ret = (*outConn)->SetBusyTimeout(busyTimeout);
	if (ret < 0) {
		ReportDbError(ret, dbMode, false);
		TermMemoryDb();
		return ret;
	}

	ret = (*outConn)->Attach(dbPath, paf::string("contacts_storage"));
	if (ret < 0) {
		ReportDbError(ret, dbMode, false);
		TermMemoryDb();
		return ret;
	}

	s_instance = new SceFriendStorage(dbPath, *outConn, dbMode, schemaToken);
	if (s_instance == NULL) {
		(*outConn)->Detach(dbPath);
		TermMemoryDb();
		return kErrStorageAlloc;
	}

	dbutil::Connection::ErrorHandler handler;
	handler.callback = &SceFriendStorage::OnDbErrorCallback;
	handler.arg = s_instance;
	ret = (*outConn)->SetErrorHandler(&handler);
	if (ret < 0) {
		ReportDbError(ret, dbMode, false);
		TermMemoryDb();
		return ret;
	}

	ret = InitSubDbHelper(*outConn);
	if (ret < 0) {
		delete s_instance;
		s_instance = NULL;
		(*outConn)->Detach(dbPath);
		TermMemoryDb();
		return ret;
	}

	return 0;
}

/* 0x8102dde4 */
SceInt32 SceFriendStorage::Close()
{
	if (s_instance == NULL)
		return kErrStorageBusy;

	SceInt32 ret = TermSubDbHelper();
	if (ret < 0)
		return ret;

	paf::string savedPath = s_instance->m_dbPath;
	dbutil::Connection *conn = s_instance->m_conn;

	delete s_instance;
	s_instance = NULL;

	ret = conn->Detach(paf::string("contacts_storage"));
	if (ret < 0)
		return ret;

	ret = TermMemoryDb();
	if (ret < 0)
		return ret;

	return 0;
}

/* 0x8102df0e */
SceInt32 SceFriendStorage::StartPresenceJobs()
{
	StorageJobMgrParam param;
	param.priority = paf::thread::GetPriority()->high;
	param.stackSize = 0x4000;
	param.conn = m_conn;
	param.mutex = &m_mutex;
	return InitStorageJobMgr(&param);
}

/* 0x8102df50 */
SceInt32 SceFriendStorage::StopPresenceJobs()
{
	return TermStorageJobMgr();
}

/* 0x8102df58 */
void StorageOnFriendOnlineStatus(const void *message, int status, void *arg)
{
	(void)arg;
	EnqueueOnlineStatusJob(static_cast<const SceNpId *>(message), status);
}

/* 0x8102df60 */
void StorageOnFriendPartyPresence(const void *message, const void *presence, void *arg)
{
	(void)arg;
	EnqueuePartyPresenceJob(static_cast<const SceNpId *>(message),
				static_cast<const PartyPresenceData *>(presence));
}

/* 0x8102df68 */
void StorageOnPlatformFriendGamePresence(const void *message, int platform,
					 const void *detail, void *arg)
{
	(void)arg;
	EnqueueGamePresenceJob(static_cast<const SceNpId *>(message), platform,
			       static_cast<const GamePresenceDetailData *>(detail));
}

/* 0x8102df70 */
void StorageOnFriendListEvent(int count, const void *entries, void *arg)
{
	(void)arg;
	EnqueueFriendListEventJob(count, static_cast<const SceNpId *>(entries));
}

/* 0x8102dfec */
SceInt32 SceFriendStorage::MarkFoFProfilesFailed(const FriendProfileDbRecord *records,
						 SceUInt32 count, SceInt32 isCache)
{
	m_mutex.Lock();

	SceInt32 ret = m_conn->Begin(DBUTIL_TRANSACTION_DEFERRED);
	if (ret >= 0) {
		paf::intrusive_ptr<SqlQueryString> query;
		FormatSqlQuery(&query,
			       "UPDATE %s SET %s = ?, %s = ? , %s = ? , %s = ? , %s = ? WHERE %s = ?;",
			       s_tblOtherFriendsData,
			       s_colOtherFriendsAvatarUrl,
			       s_colOtherFriendsColor,
			       s_colOtherFriendsPlateUrl,
			       s_colOtherFriendsPlus,
			       s_colOtherFriendsIsCache,
			       s_colOtherFriendsOnlineId);

		paf::string sql(query->c_str());
		for (SceUInt32 i = 0; i < count; ++i) {
			if (records[i].npId.handle.data[0] == '\0')
				continue;

			dbutil::Value vals[6];
			vals[0].type = SQLITE_TEXT;
			vals[0].data.text = records[i].avatarUrl.c_str();
			vals[0].size = static_cast<int>(sce_paf_strlen(vals[0].data.text));

			vals[1].type = SQLITE_INTEGER;
			vals[1].data.integer = static_cast<SceInt64>(records[i].panelColor);

			vals[2].type = SQLITE_TEXT;
			vals[2].data.text = records[i].panelUrl.c_str();
			vals[2].size = static_cast<int>(sce_paf_strlen(vals[2].data.text));

			vals[3].type = SQLITE_INTEGER;
			vals[3].data.integer = records[i].isPlus ? 1 : 0;

			vals[4].type = SQLITE_INTEGER;
			vals[4].data.integer = isCache;

			vals[5].type = SQLITE_TEXT;
			vals[5].data.text = records[i].npId.handle.data;
			vals[5].size = static_cast<int>(sce_paf_strlen(records[i].npId.handle.data));

			ret = m_conn->Execute(sql, 6, vals, NULL, NULL, NULL);
			if (ret < 0)
				break;
		}

		if (ret < 0)
			m_conn->Rollback();
		else
			ret = m_conn->Commit();
	}

	m_mutex.Unlock();
	return ret;
}

/* 0x8102e1fc */
SceInt32 SceFriendStorage::UpdateFoFProfiles(const FriendProfileDbRecord *records,
					     SceUInt32 count, SceInt32 isCache)
{
	m_mutex.Lock();

	SceInt32 ret = m_conn->Begin(DBUTIL_TRANSACTION_DEFERRED);
	if (ret >= 0) {
		paf::intrusive_ptr<SqlQueryString> query;
		FormatSqlQuery(&query,
			       "INSERT OR REPLACE INTO %s ( %s, %s ,%s ,%s ,%s ,%s ,%s )  VALUES ( ?, ? , ?, ?, ?, ?, ? );",
			       s_tblOtherFriendsData,
			       s_colOtherFriendsOnlineId,
			       s_colOtherFriendsNpId,
			       s_colOtherFriendsAvatarUrl,
			       s_colOtherFriendsColor,
			       s_colOtherFriendsPlateUrl,
			       s_colOtherFriendsPlus,
			       s_colOtherFriendsIsCache);

		paf::string sql(query->c_str());
		for (SceUInt32 i = 0; i < count; ++i) {
			if (records[i].npId.handle.data[0] == '\0')
				continue;

			dbutil::Value vals[7];
			vals[0].type = SQLITE_TEXT;
			vals[0].data.text = records[i].npId.handle.data;
			vals[0].size = static_cast<int>(sce_paf_strlen(records[i].npId.handle.data));

			vals[1].type = SQLITE_BLOB;
			vals[1].data.blob = &records[i].npId;
			vals[1].size = static_cast<int>(sizeof(SceNpId));

			vals[2].type = SQLITE_TEXT;
			vals[2].data.text = records[i].avatarUrl.c_str();
			vals[2].size = static_cast<int>(sce_paf_strlen(vals[2].data.text));

			vals[3].type = SQLITE_INTEGER;
			vals[3].data.integer = static_cast<SceInt64>(records[i].panelColor);

			vals[4].type = SQLITE_TEXT;
			vals[4].data.text = records[i].panelUrl.c_str();
			vals[4].size = static_cast<int>(sce_paf_strlen(vals[4].data.text));

			vals[5].type = SQLITE_INTEGER;
			vals[5].data.integer = records[i].isPlus ? 1 : 0;

			vals[6].type = SQLITE_INTEGER;
			vals[6].data.integer = isCache;

			ret = m_conn->Execute(sql, 7, vals, NULL, NULL, NULL);
			if (ret < 0)
				break;
		}

		if (ret < 0)
			m_conn->Rollback();
		else
			ret = m_conn->Commit();
	}

	m_mutex.Unlock();
	return ret;
}

/* 0x8102e42c */
SceInt32 SceFriendStorage::UpdateTrophyBatch(const MeTrophySummary *infos, SceUInt32 count)
{
	m_mutex.Lock();

	SceInt32 ret = m_conn->Begin(DBUTIL_TRANSACTION_DEFERRED);
	if (ret >= 0) {
		for (SceUInt32 i = 0; i < count; ++i) {
			paf::intrusive_ptr<SqlQueryString> query;
			FormatSqlQuery(&query,
				       "INSERT OR REPLACE INTO %s ( %s ,%s ,%s ,%s ,%s ,%s ,%s ,%s ,%s )  VALUES ( ? , ? ,? ,? ,? ,? ,? ,? , ?);",
				       s_tblTrophyData,
				       s_colTrophyNpId,
				       s_colTrophyOnlineId,
				       s_colTrophyLevel,
				       s_colTrophyLevelProgress,
				       s_colTrophyPlatinum,
				       s_colTrophyGold,
				       s_colTrophySilver,
				       s_colTrophyBronze,
				       s_colTrophyUpdateTime);

			paf::rtc::Tick tick;
			paf::rtc::GetCurrentTick(&tick);
			char ts[64];
			sce_paf_memset(ts, 0, sizeof(ts));
			ret = paf::rtc::FormatRFC3339(ts, &tick, 0);
			if (ret < 0) {
				m_conn->Rollback();
				m_mutex.Unlock();
				return ret;
			}

			dbutil::Value vals[9];
			vals[0].type = SQLITE_BLOB;
			vals[0].data.blob = &infos[i].npId;
			vals[0].size = static_cast<int>(sizeof(SceNpId));

			vals[1].type = SQLITE_TEXT;
			vals[1].data.text = infos[i].npId.handle.data;
			vals[1].size = static_cast<int>(sce_paf_strlen(infos[i].npId.handle.data));

			vals[2].type = SQLITE_INTEGER;
			vals[2].data.integer = static_cast<SceInt64>(infos[i].level);

			vals[3].type = SQLITE_INTEGER;
			vals[3].data.integer = static_cast<SceInt64>(infos[i].levelProgress);

			vals[4].type = SQLITE_INTEGER;
			vals[4].data.integer = static_cast<SceInt64>(infos[i].platinum);

			vals[5].type = SQLITE_INTEGER;
			vals[5].data.integer = static_cast<SceInt64>(infos[i].gold);

			vals[6].type = SQLITE_INTEGER;
			vals[6].data.integer = static_cast<SceInt64>(infos[i].silver);

			vals[7].type = SQLITE_INTEGER;
			vals[7].data.integer = static_cast<SceInt64>(infos[i].bronze);

			vals[8].type = SQLITE_TEXT;
			vals[8].data.text = ts;
			vals[8].size = static_cast<int>(sce_paf_strlen(ts));

			paf::string sql(query->c_str());
			ret = m_conn->Execute(sql, 9, vals, NULL, NULL, NULL);
			if (ret < 0)
				break;
		}

		if (ret < 0)
			m_conn->Rollback();
		else
			ret = m_conn->Commit();
	}

	m_mutex.Unlock();
	return ret;
}

/* 0x8102e690 */
SceInt32 SceFriendStorage::GetLatestFriendReqDate(paf::rtc::Tick *outTick)
{
	dbutil::RowidResult res;
	paf::intrusive_ptr<SqlQueryString> query;
	BuildLatestFriendReqQuery(&query);

	paf::string sql(query->c_str());
	SceInt32 ret = m_conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret < 0)
		return ret;

	if (res.m_rowCount == 1) {
		dbutil::RefPtr<dbutil::Record> rec;
		ret = OpenRowidRecordAll(res, 0, &rec);
		if (ret < 0)
			return ret;

		dbutil::Value val;
		ret = rec->GetValue(paf::string(s_colFriendReqReceivedDate), &val);
		if (ret < 0)
			return ret;

		if (val.data.text != NULL)
			return paf::rtc::ParseRFC3339(outTick, val.data.text);
		*outTick = 0;
		return 0;
	} else if (res.m_rowCount == 0) {
		*outTick = 0;
		return 0;
	}

	return kErrStorageInvalid;
}

/* 0x8102e82a */
void SceFriendStorage::OnDbErrorCallback(void *arg, int err)
{
	if (arg != NULL)
		ReportDbError(err, static_cast<SceFriendStorage *>(arg)->m_dbMode, true);
}

/* 0x8102e840 */
SceInt32 SceFriendStorage::UpdateFriendPresenceList(const paf::vector<FriendPresenceEntry> &list)
{
	m_mutex.Lock();

	SceInt32 ret = m_conn->Begin(DBUTIL_TRANSACTION_DEFERRED);
	if (ret >= 0) {
		paf::intrusive_ptr<SqlQueryString> delQuery;
		FormatSqlQuery(&delQuery, "DELETE FROM %s;", s_tblPresence);
		paf::string delSql(delQuery->c_str());
		ret = m_conn->Execute(delSql, 0, NULL, NULL, NULL, NULL);
		if (ret >= 0) {
			paf::intrusive_ptr<SqlQueryString> insQuery;
			FormatSqlQuery(&insQuery,
				       "INSERT INTO %s ( %s, %s, %s ) VALUES ( ?, ?, ?);",
				       s_tblPresence,
				       s_colPresOnlineStatus,
				       s_colPresSortIndex,
				       s_colPresOnlineId);
			paf::string insSql(insQuery->c_str());

			int count = static_cast<int>(list.size());
			for (int i = 0; i < count; ++i) {
				dbutil::Value vals[3];
				vals[0].type = SQLITE_INTEGER;
				vals[0].data.integer = MapOnlineStatus(list[i].presence);

				vals[1].type = SQLITE_INTEGER;
				vals[1].data.integer = list[i].presence;

				vals[2].type = SQLITE_TEXT;
				vals[2].data.text = list[i].npId.handle.data;
				vals[2].size = static_cast<int>(sce_paf_strlen(list[i].npId.handle.data));

				ret = m_conn->Execute(insSql, 3, vals, NULL, NULL, NULL);
				if (ret < 0)
					break;
			}
		}

		if (ret < 0)
			m_conn->Rollback();
		else
			ret = m_conn->Commit();
	}

	m_mutex.Unlock();
	return ret;
}

/* 0x8102eb28 */
SceInt32 SceFriendStorage::GetFriendPresenceList(paf::vector<FriendPresenceEntry> *outList)
{
	dbutil::RowidResult unusedRes;
	paf::intrusive_ptr<SqlQueryString> query;
	FormatSqlQuery(&query,
		       "SELECT %s FROM %s WHERE %s == %lld;",
		       s_colSceNpId,
		       s_tblPlayers,
		       s_colPlayerType,
		       static_cast<SceInt64>(4));

	dbutil::RefPtr<dbutil::Statement> stmt;
	paf::string sql(query->c_str());
	SceInt32 ret = m_conn->Prepare(sql, &stmt);
	if (ret < 0)
		return ret;

	while (stmt->Step(1) == 0) {
		dbutil::Value val;
		ret = stmt->GetValue(0, &val);
		if (ret < 0)
			return ret;

		FriendPresenceEntry entry;
		sce_paf_memset(&entry, 0, sizeof(entry));
		if (val.data.blob != NULL)
			sce_paf_memcpy(&entry.npId, val.data.blob, sizeof(SceNpId));
		entry.presence = 0;
		outList->push_back(entry);
	}

	return 0;
}

/* --- Concrete SceFriendStorageJobBase subclasses (forward decls for StorageJobMgr) --- */
class DeletePresenceJob : public SceFriendStorageJobBase {
public:
	__attribute__((noinline)) DeletePresenceJob(dbutil::Connection *conn, paf::thread::RMutex *mutex,
			  const SceNpId *npId, SceInt32 eventType);
	virtual ~DeletePresenceJob() {}

	virtual int32_t Run();
	virtual SceInt32 InsertRow() { return 0; }
	virtual SceInt32 UpdateRow() { return 0; }

private:
	SceInt32 m_eventType;
};

class GamePresenceJob : public SceFriendStorageJobBase {
public:
	__attribute__((noinline)) GamePresenceJob(dbutil::Connection *conn, paf::thread::RMutex *mutex,
			const SceNpId *npId, SceInt32 platformType,
			const GamePresenceDetailData *detail);
	virtual ~GamePresenceJob() {}

	virtual SceInt32 InsertRow();
	virtual SceInt32 UpdateRow();

private:
	SceInt32 m_platformType;
	GamePresenceDetailData m_detail;
};

class OnlineStatusJob : public SceFriendStorageJobBase {
public:
	OnlineStatusJob(dbutil::Connection *conn, paf::thread::RMutex *mutex,
			const SceNpId *npId, SceInt32 rawStatus);
	virtual ~OnlineStatusJob() {}

	virtual SceInt32 InsertRow();
	virtual SceInt32 UpdateRow();

private:
	SceInt32 m_status;
};

class PartyPresenceJob : public SceFriendStorageJobBase {
public:
	__attribute__((noinline)) PartyPresenceJob(dbutil::Connection *conn, paf::thread::RMutex *mutex,
			 const SceNpId *npId, const PartyPresenceData *party);
	virtual ~PartyPresenceJob() {}

	virtual SceInt32 InsertRow();
	virtual SceInt32 UpdateRow();

private:
	PartyPresenceData m_party;
};

/* --- StorageJobMgr (16B, 0x8102ece8..0x8102f25a, singleton 0x81068210) --- */
class StorageJobMgr {
public:
	StorageJobMgr()
		: m_conn(NULL), m_mutex(NULL), m_jobQueue(NULL), m_lowJobQueue(NULL) {}

	SceInt32 InitQueues(const StorageJobMgrParam *param);

	static StorageJobMgr *s_instance;

	dbutil::Connection *m_conn;
	paf::thread::RMutex *m_mutex;
	paf::job::JobQueue *m_jobQueue;
	paf::job::JobQueue *m_lowJobQueue;
};

StorageJobMgr *StorageJobMgr::s_instance = NULL;

/* 0x8102ece8 */
SceInt32 StorageJobMgr::InitQueues(const StorageJobMgrParam *param)
{
	m_conn = param->conn;
	m_mutex = param->mutex;

	paf::job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = param->priority;
	opt.stackSize = param->stackSize;

	m_jobQueue = new paf::job::JobQueue("SceFriendStorageJobQueue", &opt);
	if (m_jobQueue == NULL)
		return kErrStorageAlloc;

	opt.priority = param->priority + 10;
	m_lowJobQueue = new paf::job::JobQueue("SceFriendStorageJobQLower", &opt);
	if (m_lowJobQueue == NULL)
		return kErrStorageAlloc;

	return 0;
}

/* 0x8102ed7c */
SceInt32 InitStorageJobMgr(const StorageJobMgrParam *param)
{
	if (StorageJobMgr::s_instance != NULL)
		return kErrStorageOpen;

	StorageJobMgr::s_instance = new StorageJobMgr();
	if (StorageJobMgr::s_instance == NULL)
		return kErrStorageAlloc;

	SceInt32 ret = StorageJobMgr::s_instance->InitQueues(param);
	if (ret < 0) {
		delete StorageJobMgr::s_instance;
		StorageJobMgr::s_instance = NULL;
		return ret;
	}

	return 0;
}

/* 0x8102edec */
SceInt32 TermStorageJobMgr()
{
	if (StorageJobMgr::s_instance == NULL)
		return kErrStorageBusy;

	StorageJobMgr *mgr = StorageJobMgr::s_instance;
	if (mgr->m_jobQueue != NULL) {
		mgr->m_jobQueue->CancelAllItems();
		mgr->m_jobQueue->WaitEmpty();
		delete mgr->m_jobQueue;
		mgr->m_jobQueue = NULL;
	}
	if (mgr->m_lowJobQueue != NULL) {
		mgr->m_lowJobQueue->CancelAllItems();
		mgr->m_lowJobQueue->WaitEmpty();
		delete mgr->m_lowJobQueue;
		mgr->m_lowJobQueue = NULL;
	}

	delete mgr;
	StorageJobMgr::s_instance = NULL;
	return 0;
}

/* 0x8102ee50 */
void EnqueueOnlineStatusJob(const SceNpId *npId, SceInt32 status)
{
	StorageJobMgr *mgr = StorageJobMgr::s_instance;
	if (mgr == NULL || sce_paf_strlen(npId->handle.data) == 0)
		return;

	OnlineStatusJob *job = new OnlineStatusJob(mgr->m_conn, mgr->m_mutex, npId, status);
	if (job != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> item(job);
		mgr->m_jobQueue->Enqueue(item);
	}
}

/* 0x8102ef4e */
void EnqueuePartyPresenceJob(const SceNpId *npId, const PartyPresenceData *party)
{
	StorageJobMgr *mgr = StorageJobMgr::s_instance;
	if (mgr == NULL || sce_paf_strlen(npId->handle.data) == 0)
		return;

	PartyPresenceJob *job = new PartyPresenceJob(mgr->m_conn, mgr->m_mutex, npId, party);
	if (job != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> item(job);
		mgr->m_lowJobQueue->Enqueue(item);
	}
}

/* 0x8102f04e */
void EnqueueGamePresenceJob(const SceNpId *npId, SceInt32 platformType,
			    const GamePresenceDetailData *detail)
{
	StorageJobMgr *mgr = StorageJobMgr::s_instance;
	if (mgr == NULL || sce_paf_strlen(npId->handle.data) == 0)
		return;

	GamePresenceJob *job = new GamePresenceJob(mgr->m_conn, mgr->m_mutex, npId,
						   platformType, detail);
	if (job != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> item(
			static_cast<paf::job::JobItem *>(job));
		mgr->m_lowJobQueue->Enqueue(item);
	}
}

/* 0x8102f154 */
void EnqueueFriendListEventJob(SceInt32 eventType, const SceNpId *npId)
{
	StorageJobMgr *mgr = StorageJobMgr::s_instance;
	if (mgr == NULL || eventType != 4 || sce_paf_strlen(npId->handle.data) == 0)
		return;

	DeletePresenceJob *job = new DeletePresenceJob(mgr->m_conn, mgr->m_mutex, npId, 4);
	if (job != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> item(job);
		mgr->m_lowJobQueue->Enqueue(item);
	}
}

/* --- SubDbHelper (8B, vtable 0x81067190, 0x8102f25e..0x8102f2f8, singleton 0x81068214) --- */
class SubDbHelper {
public:
	explicit SubDbHelper(dbutil::Connection *conn)
		: m_conn(conn) {}
	virtual ~SubDbHelper();
	virtual void OnInit() {}

	static SubDbHelper *s_instance;

	dbutil::Connection *m_conn;
};

SubDbHelper *SubDbHelper::s_instance = NULL;

/* 0x8102f2d4 / 0x8102f2e4 */
SubDbHelper::~SubDbHelper()
{
}

/* 0x8102f25e */
SceInt32 InitSubDbHelper(dbutil::Connection *conn)
{
	if (SubDbHelper::s_instance != NULL)
		return kErrStorageOpen;

	SubDbHelper::s_instance = new SubDbHelper(conn);
	if (SubDbHelper::s_instance == NULL)
		return kErrStorageAlloc;

	return 0;
}

/* 0x8102f2a4 */
SceInt32 TermSubDbHelper()
{
	if (SubDbHelper::s_instance == NULL)
		return kErrStorageBusy;

	delete SubDbHelper::s_instance;
	SubDbHelper::s_instance = NULL;
	return 0;
}

/* --- Memory DB & Temp Schema (0x8102f2fc..0x810315ec) --- */
void *s_memDbToken = NULL;
dbutil::Connection *s_memDbConn = NULL;

/* 0x8102f2fc */
SceInt32 DropTempTables()
{
	paf::string sql;

	sql = "DROP TABLE ";
	sql += s_tblPresence;
	sql += ";";
	SceInt32 ret = s_memDbConn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	sql = "DROP TABLE ";
	sql += s_tblPresenceDetail;
	sql += ";";
	ret = s_memDbConn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	sql = "DROP TABLE ";
	sql += s_tblMultiPlatPresenceDetail;
	sql += ";";
	ret = s_memDbConn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	sql = "DROP TABLE ";
	sql += s_tblOtherFriendsData;
	sql += ";";
	ret = s_memDbConn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	sql = "DROP TABLE ";
	sql += s_tblOtherFriendId;
	sql += ";";
	ret = s_memDbConn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	sql = "DROP TABLE ";
	sql += s_tblTrophyData;
	sql += ";";
	ret = s_memDbConn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	sql = "DROP TABLE ";
	sql += s_tblFriendReqMsg;
	sql += ";";
	ret = s_memDbConn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	return ret;
}

/* 0x8102fa02 */
SceInt32 CreateTempTables(dbutil::Connection *conn)
{
	paf::string sql;
	SceInt32 ret;

	/* 1. tbl_temp_psn_presence */
	sql = "CREATE TABLE IF NOT EXISTS ";
	sql += s_tblPresence;
	sql += "(";
	sql += s_colPresOnlineId;        sql += " TEXT NOT NULL, ";
	sql += s_colPresOnlineStatus;    sql += " INTEGER NOT NULL, ";
	sql += s_colPresPartyRoomName;   sql += " TEXT NULL, ";
	sql += s_colPresPartyRoomStatus; sql += " TEXT NULL, ";
	sql += s_colPresPartyRoomType;   sql += " INTEGER NULL, ";
	sql += s_colPresSortIndex;       sql += " INTEGER NULL, ";
	sql += "PRIMARY KEY(online_id)";
	sql += ");";
	ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	/* 2. tbl_temp_psn_multi_platform_presence_detail */
	sql = "CREATE TABLE IF NOT EXISTS ";
	sql += s_tblMultiPlatPresenceDetail;
	sql += "(";
	sql += s_colDetOnlineId;         sql += " TEXT NOT NULL, ";
	sql += s_colDetPlatformType;     sql += " INT NOT NULL, ";
	sql += s_colDetGameTitle;        sql += " TEXT NULL, ";
	sql += s_colDetGameTitleId;      sql += " BLOB NULL, ";
	sql += s_colDetGameCommId;       sql += " BLOB NULL, ";
	sql += s_colDetInGameComment;    sql += " TEXT NULL, ";
	sql += s_colDetInGameType;       sql += " INTEGER NULL, ";
	sql += s_colDetInGameData;       sql += " BLOB NULL, ";
	sql += s_colDetInGameDataSize;   sql += " INTEGER NULL, ";
	sql += s_colDetContentId;        sql += " TEXT NULL, ";
	sql += s_colDetGameUpdateTime;   sql += " TEXT NULL ";
	sql += ");";
	ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	/* 3. tbl_temp_psn_presence_detail */
	sql = "CREATE TABLE IF NOT EXISTS ";
	sql += s_tblPresenceDetail;
	sql += "(";
	sql += s_colDetOnlineId;         sql += " TEXT NOT NULL, ";
	sql += s_colDetPlatformType;     sql += " INT NOT NULL, ";
	sql += s_colDetGameTitle;        sql += " TEXT NULL, ";
	sql += s_colDetGameTitleId;      sql += " BLOB NULL, ";
	sql += s_colDetGameCommId;       sql += " BLOB NULL, ";
	sql += s_colDetInGameComment;    sql += " TEXT NULL, ";
	sql += s_colDetInGameType;       sql += " INTEGER NULL, ";
	sql += s_colDetInGameData;       sql += " BLOB NULL, ";
	sql += s_colDetInGameDataSize;   sql += " INTEGER NULL, ";
	sql += s_colDetContentId;        sql += " TEXT NULL, ";
	sql += s_colDetGamePresStatus;   sql += " INTEGER NULL, ";
	sql += "PRIMARY KEY(online_id)";
	sql += ");";
	ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	/* 4. tbl_temp_psn_other_friends_data */
	sql = "CREATE TABLE IF NOT EXISTS ";
	sql += s_tblOtherFriendsData;
	sql += "(";
	sql += s_colOtherFriendsOnlineId;  sql += " TEXT NOT NULL, ";
	sql += s_colOtherFriendsNpId;      sql += " BLOB NOT NULL, ";
	sql += s_colOtherFriendsAvatarUrl; sql += " TEXT NULL, ";
	sql += s_colOtherFriendsColor;     sql += " INTEGER NULL, ";
	sql += s_colOtherFriendsPlateUrl;  sql += " TEXT NULL, ";
	sql += s_colOtherFriendsPlus;      sql += " INTEGER NULL, ";
	sql += s_colOtherFriendsIsCache;   sql += " INTEGER NULL, ";
	sql += "PRIMARY KEY(otherfriend_online_id)";
	sql += ");";
	ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	/* 5. tbl_temp_psn_other_friend_id */
	sql = "CREATE TABLE IF NOT EXISTS ";
	sql += s_tblOtherFriendId;
	sql += "(";
	sql += s_colOtherFriendIdNpId;       sql += " BLOB NOT NULL, ";
	sql += s_colOtherFriendIdUpdateTime; sql += " TEXT NOT NULL, ";
	sql += "PRIMARY KEY(sce_np_id)";
	sql += ");";
	ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	/* 6. tbl_temp_psn_trophy_data */
	sql = "CREATE TABLE IF NOT EXISTS ";
	sql += s_tblTrophyData;
	sql += "(";
	sql += s_colTrophyNpId;          sql += " BLOB NOT NULL, ";
	sql += s_colTrophyOnlineId;      sql += " TEXT NOT NULL, ";
	sql += s_colTrophyLevel;         sql += " INTEGER NULL, ";
	sql += s_colTrophyLevelProgress; sql += " INTEGER NULL, ";
	sql += s_colTrophyPlatinum;      sql += " INTEGER NULL, ";
	sql += s_colTrophyGold;          sql += " INTEGER NULL, ";
	sql += s_colTrophySilver;        sql += " INTEGER NULL, ";
	sql += s_colTrophyBronze;        sql += " INTEGER NULL, ";
	sql += s_colTrophyUpdateTime;    sql += " TEXT NOT NULL, ";
	sql += "PRIMARY KEY(sce_np_id)";
	sql += ");";
	ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	/* 7. tbl_temp_friend_req_msg */
	sql = "CREATE TABLE IF NOT EXISTS ";
	sql += s_tblFriendReqMsg;
	sql += "(";
	sql += s_colReqMsgNpId;     sql += " BLOB NOT NULL, ";
	sql += s_colReqMsgMessage;  sql += " TEXT NOT NULL, ";
	sql += s_colReqMsgRecvDate; sql += " TEXT NOT NULL, ";
	sql += "PRIMARY KEY(sce_np_id)";
	sql += ");";
	ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	return ret;
}

/* 0x8103146c */
SceInt32 OpenMemoryDb(dbutil::Connection **outConn)
{
	*outConn = NULL;
	if (s_memDbConn != NULL)
		return kErrStorageNotInit;

	dbutil::Connection *conn = new dbutil::Connection();
	if (conn == NULL)
		return kErrStorageAlloc;

	SceInt32 ret = conn->Open(paf::string(""), 0x10000006);
	if (ret >= 0) {
		s_memDbConn = conn;
		*outConn = conn;
		return 0;
	}

	delete conn;
	return ret;
}

/* 0x8103153a */
SceInt32 InitMemoryDb(dbutil::Connection **outConn, void **outSchemaToken)
{
	SceInt32 ret = OpenMemoryDb(outConn);
	if (ret < 0)
		return ret;

	ret = CreateTempTables(*outConn);
	if (ret < 0) {
		DropTempTables();
		s_memDbConn->Close();
		delete s_memDbConn;
		s_memDbConn = NULL;
		return ret;
	}

	SceUInt32 *token = new SceUInt32(0);
	s_memDbToken = token;
	if (outSchemaToken != NULL)
		*outSchemaToken = token;
	return 0;
}

/* 0x810315aa */
SceInt32 TermMemoryDb()
{
	if (s_memDbToken != NULL) {
		delete static_cast<SceUInt32 *>(s_memDbToken);
		s_memDbToken = NULL;
	}

	DropTempTables();
	if (s_memDbConn != NULL) {
		s_memDbConn->Close();
		delete s_memDbConn;
		s_memDbConn = NULL;
	}

	return 0;
}

/* 0x810315ec */
void FormatSqlQuery(paf::intrusive_ptr<SqlQueryString> *outQuery, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	char *formatted = sqlite3_vmprintf(fmt, ap);
	va_end(ap);

	SqlQueryString *q = new SqlQueryString(formatted);
	*outQuery = paf::intrusive_ptr<SqlQueryString>(q);
	sqlite3_free(formatted);
}

/* 0x81031718 */
void BuildLatestFriendReqQuery(paf::intrusive_ptr<SqlQueryString> *outQuery)
{
	FormatSqlQuery(outQuery,
		       "SELECT rowid FROM %s WHERE %s == %lld ORDER BY %s DESC LIMIT 1;",
		       s_tblPlayers,
		       s_colPlayerType,
		       static_cast<SceInt64>(3),
		       s_colFriendReqReceivedDate);
}

/* --- DeletePresenceJob (76B, 0x8103175c..0x810319b8) --- */
DeletePresenceJob::DeletePresenceJob(dbutil::Connection *conn, paf::thread::RMutex *mutex,
				     const SceNpId *npId, SceInt32 eventType)
	: SceFriendStorageJobBase(conn, mutex, npId),
	  m_eventType(eventType)
{
}

int32_t DeletePresenceJob::Run()
{
	m_mutex->Lock();
	SceInt32 ret = 0;
	paf::string sql;

	if (m_eventType == 4) {
		sql = "DELETE FROM ";
		sql += s_tblPresence;
		sql += " WHERE ";
		sql += s_colPresOnlineId;
		sql += " = ?;";

		dbutil::Value val;
		val.type = SQLITE_TEXT;
		val.data.text = m_npId.handle.data;
		val.size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

		ret = m_conn->Execute(sql, 1, &val, NULL, NULL, NULL);
	}

	m_mutex->Unlock();
	return ret;
}

/* --- GamePresenceJob (628B, 0x810319b8..0x81034e38) --- */
GamePresenceJob::GamePresenceJob(dbutil::Connection *conn, paf::thread::RMutex *mutex,
				 const SceNpId *npId, SceInt32 platformType,
				 const GamePresenceDetailData *detail)
	: SceFriendStorageJobBase(conn, mutex, npId),
	  m_platformType(platformType),
	  m_detail(*detail)
{
}

/* 0x810319f8 */
SceInt32 GamePresenceJob::InsertRow()
{
	char zeroTitleId[12];
	sce_paf_memset(zeroTitleId, 0, sizeof(zeroTitleId));
	if (sce_paf_memcmp(zeroTitleId, m_detail.titleId, sizeof(zeroTitleId)) == 0)
		return 0;

	paf::string sql;
	sql = "INSERT INTO ";
	sql += s_tblPresence;
	sql += " (";
	sql += s_colPresOnlineId;
	sql += ", ";
	sql += s_colPresOnlineStatus;
	sql += ") VALUES (?, ?);";

	dbutil::Value presVals[2];
	presVals[0].type = SQLITE_TEXT;
	presVals[0].data.text = m_npId.handle.data;
	presVals[0].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));
	presVals[1].type = SQLITE_INTEGER;
	presVals[1].data.integer = -1;

	SceInt32 ret = m_conn->Execute(sql, 2, presVals, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	sql = "INSERT INTO ";
	sql += s_tblMultiPlatPresenceDetail;
	sql += " (";
	sql += s_colDetOnlineId;       sql += ", ";
	sql += s_colDetPlatformType;   sql += ", ";
	sql += s_colDetGameTitle;      sql += ", ";
	sql += s_colDetGameTitleId;    sql += ", ";
	sql += s_colDetGameCommId;     sql += ", ";
	sql += s_colDetInGameType;     sql += ", ";
	sql += s_colDetInGameComment;  sql += ", ";
	sql += s_colDetInGameData;     sql += ", ";
	sql += s_colDetInGameDataSize; sql += ", ";
	sql += s_colDetContentId;      sql += ", ";
	sql += s_colDetGameUpdateTime;
	sql += ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, strftime('%Y-%m-%d %H:%M:%f', 'now'));";

	dbutil::Value mpVals[10];
	mpVals[0].type = SQLITE_TEXT;
	mpVals[0].data.text = m_npId.handle.data;
	mpVals[0].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	mpVals[1].type = SQLITE_INTEGER;
	mpVals[1].data.integer = m_platformType;

	mpVals[2].type = SQLITE_TEXT;
	mpVals[2].data.text = m_detail.title;
	mpVals[2].size = static_cast<int>(sce_paf_strlen(m_detail.title));

	mpVals[3].type = SQLITE_BLOB;
	mpVals[3].data.blob = m_detail.titleId;
	mpVals[3].size = 12;

	mpVals[4].type = SQLITE_BLOB;
	mpVals[4].data.blob = m_detail.commId;
	mpVals[4].size = 12;

	mpVals[5].type = SQLITE_INTEGER;
	mpVals[5].data.integer = m_detail.inGamePresenceType;

	mpVals[6].type = SQLITE_TEXT;
	mpVals[6].data.text = m_detail.statusComment;
	mpVals[6].size = static_cast<int>(sce_paf_strlen(m_detail.statusComment));

	mpVals[7].type = SQLITE_BLOB;
	mpVals[7].data.blob = m_detail.inGameData;
	mpVals[7].size = 128;

	mpVals[8].type = SQLITE_INTEGER;
	mpVals[8].data.integer = static_cast<SceInt64>(m_detail.inGameDataSize);

	mpVals[9].type = SQLITE_TEXT;
	mpVals[9].data.text = m_detail.contentId;
	mpVals[9].size = static_cast<int>(sce_paf_strlen(m_detail.contentId));

	ret = m_conn->Execute(sql, 10, mpVals, NULL, NULL, NULL);
	if (ret < 0)
		return ret;

	sql = "INSERT INTO ";
	sql += s_tblPresenceDetail;
	sql += " (";
	sql += s_colDetOnlineId;       sql += ", ";
	sql += s_colDetPlatformType;   sql += ", ";
	sql += s_colDetGameTitle;      sql += ", ";
	sql += s_colDetGameTitleId;    sql += ", ";
	sql += s_colDetGameCommId;     sql += ", ";
	sql += s_colDetInGameType;     sql += ", ";
	sql += s_colDetInGameComment;  sql += ", ";
	sql += s_colDetInGameData;     sql += ", ";
	sql += s_colDetInGameDataSize; sql += ", ";
	sql += s_colDetGamePresStatus; sql += ", ";
	sql += s_colDetContentId;
	sql += ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";

	dbutil::Value detVals[11];
	detVals[0].type = SQLITE_TEXT;
	detVals[0].data.text = m_npId.handle.data;
	detVals[0].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	detVals[1].type = SQLITE_INTEGER;
	detVals[1].data.integer = m_platformType;

	detVals[2].type = SQLITE_TEXT;
	detVals[2].data.text = m_detail.title;
	detVals[2].size = static_cast<int>(sce_paf_strlen(m_detail.title));

	detVals[3].type = SQLITE_BLOB;
	detVals[3].data.blob = m_detail.titleId;
	detVals[3].size = 12;

	detVals[4].type = SQLITE_BLOB;
	detVals[4].data.blob = m_detail.commId;
	detVals[4].size = 12;

	detVals[5].type = SQLITE_INTEGER;
	detVals[5].data.integer = m_detail.inGamePresenceType;

	detVals[6].type = SQLITE_TEXT;
	detVals[6].data.text = m_detail.statusComment;
	detVals[6].size = static_cast<int>(sce_paf_strlen(m_detail.statusComment));

	detVals[7].type = SQLITE_BLOB;
	detVals[7].data.blob = m_detail.inGameData;
	detVals[7].size = 128;

	detVals[8].type = SQLITE_INTEGER;
	detVals[8].data.integer = static_cast<SceInt64>(m_detail.inGameDataSize);

	detVals[9].type = SQLITE_INTEGER;
	detVals[9].data.integer = (m_detail.inGamePresenceType == 2 || m_detail.inGamePresenceType == 4) ? 1 : 0;

	detVals[10].type = SQLITE_TEXT;
	detVals[10].data.text = m_detail.contentId;
	detVals[10].size = static_cast<int>(sce_paf_strlen(m_detail.contentId));

	return m_conn->Execute(sql, 11, detVals, NULL, NULL, NULL);
}

/* 0x810331ea */
SceInt32 GamePresenceJob::UpdateRow()
{
	paf::string sql;
	dbutil::RowidResult mpRes;

	sql = "SELECT rowid FROM ";
	sql += s_tblMultiPlatPresenceDetail;
	sql += " WHERE ";
	sql += s_colDetOnlineId;
	sql += " = ? ";
	sql += "AND ";
	sql += s_colDetPlatformType;
	sql += " = ? ;";

	dbutil::Value keyVals[2];
	keyVals[0].type = SQLITE_TEXT;
	keyVals[0].data.text = m_npId.handle.data;
	keyVals[0].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));
	keyVals[1].type = SQLITE_INTEGER;
	keyVals[1].data.integer = m_platformType;

	SceInt32 ret = m_conn->Execute(sql, 2, keyVals, &mpRes, NULL, NULL);
	if (ret < 0)
		return ret;

	dbutil::Value mpVals[12];
	mpVals[0].type = SQLITE_TEXT;
	mpVals[0].data.text = m_npId.handle.data;
	mpVals[0].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	mpVals[1].type = SQLITE_INTEGER;
	mpVals[1].data.integer = m_platformType;

	mpVals[2].type = SQLITE_TEXT;
	mpVals[2].data.text = m_detail.title;
	mpVals[2].size = static_cast<int>(sce_paf_strlen(m_detail.title));

	mpVals[3].type = SQLITE_BLOB;
	mpVals[3].data.blob = m_detail.titleId;
	mpVals[3].size = 12;

	mpVals[4].type = SQLITE_BLOB;
	mpVals[4].data.blob = m_detail.commId;
	mpVals[4].size = 12;

	mpVals[5].type = SQLITE_INTEGER;
	mpVals[5].data.integer = m_detail.inGamePresenceType;

	mpVals[6].type = SQLITE_TEXT;
	mpVals[6].data.text = m_detail.statusComment;
	mpVals[6].size = static_cast<int>(sce_paf_strlen(m_detail.statusComment));

	mpVals[7].type = SQLITE_BLOB;
	mpVals[7].data.blob = m_detail.inGameData;
	mpVals[7].size = 128;

	mpVals[8].type = SQLITE_INTEGER;
	mpVals[8].data.integer = static_cast<SceInt64>(m_detail.inGameDataSize);

	mpVals[9].type = SQLITE_TEXT;
	mpVals[9].data.text = m_detail.contentId;
	mpVals[9].size = static_cast<int>(sce_paf_strlen(m_detail.contentId));

	mpVals[10].type = SQLITE_TEXT;
	mpVals[10].data.text = m_npId.handle.data;
	mpVals[10].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	mpVals[11].type = SQLITE_INTEGER;
	mpVals[11].data.integer = m_platformType;

	if (mpRes.m_rowCount == 1) {
		sql = "UPDATE ";
		sql += s_tblMultiPlatPresenceDetail;
		sql += " SET ";
		sql += s_colDetOnlineId;       sql += " = ?, ";
		sql += s_colDetPlatformType;   sql += " = ?, ";
		sql += s_colDetGameTitle;      sql += " = ?, ";
		sql += s_colDetGameTitleId;    sql += " = ?, ";
		sql += s_colDetGameCommId;     sql += " = ?, ";
		sql += s_colPresInGameType;    sql += " = ?, ";
		sql += s_colDetInGameComment;  sql += " = ?, ";
		sql += s_colDetInGameData;     sql += " = ?, ";
		sql += s_colDetInGameDataSize; sql += " = ?, ";
		sql += s_colDetContentId;      sql += " = ?, ";
		sql += s_colDetGameUpdateTime;
		sql += " = strftime('%Y-%m-%d %H:%M:%f', 'now') ";
		sql += " WHERE ";
		sql += s_colDetOnlineId;
		sql += " = ? ";
		sql += "AND ";
		sql += s_colDetPlatformType;
		sql += " = ? ;";

		ret = m_conn->Execute(sql, 12, mpVals, NULL, NULL, NULL);
		if (ret < 0)
			return ret;
	} else {
		if (mpRes.m_rowCount != 0)
			return kErrStorageInvalid;

		char zeroTitleId[12];
		sce_paf_memset(zeroTitleId, 0, sizeof(zeroTitleId));
		if (sce_paf_memcmp(zeroTitleId, m_detail.titleId, sizeof(zeroTitleId)) != 0) {
			sql = "INSERT INTO ";
			sql += s_tblMultiPlatPresenceDetail;
			sql += " (";
			sql += s_colDetOnlineId;       sql += ", ";
			sql += s_colDetPlatformType;   sql += ", ";
			sql += s_colDetGameTitle;      sql += ", ";
			sql += s_colDetGameTitleId;    sql += ", ";
			sql += s_colDetGameCommId;     sql += ", ";
			sql += s_colDetInGameType;     sql += ", ";
			sql += s_colDetInGameComment;  sql += ", ";
			sql += s_colDetInGameData;     sql += ", ";
			sql += s_colDetInGameDataSize; sql += ", ";
			sql += s_colDetContentId;      sql += ", ";
			sql += s_colDetGameUpdateTime;
			sql += ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, strftime('%Y-%m-%d %H:%M:%f', 'now'));";

			ret = m_conn->Execute(sql, 10, mpVals, NULL, NULL, NULL);
			if (ret < 0)
				return ret;
		}
	}

	dbutil::RowidResult latestRes;
	dbutil::RowidResult detRes;

	sql = "SELECT rowid FROM ";
	sql += s_tblPresenceDetail;
	sql += " WHERE ";
	sql += s_colDetOnlineId;
	sql += " like ? ";

	dbutil::Value idVal;
	idVal.type = SQLITE_TEXT;
	idVal.data.text = m_npId.handle.data;
	idVal.size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	ret = m_conn->Execute(sql, 1, &idVal, &detRes, NULL, NULL);
	if (ret < 0)
		return ret;

	if (detRes.m_rowCount == 0) {
		char zeroTitleId[12];
		sce_paf_memset(zeroTitleId, 0, sizeof(zeroTitleId));
		if (sce_paf_memcmp(zeroTitleId, m_detail.titleId, sizeof(zeroTitleId)) != 0) {
			sql = "INSERT INTO ";
			sql += s_tblPresenceDetail;
			sql += " (";
			sql += s_colDetOnlineId;       sql += ", ";
			sql += s_colDetPlatformType;   sql += ", ";
			sql += s_colDetGameTitle;      sql += ", ";
			sql += s_colDetGameTitleId;    sql += ", ";
			sql += s_colDetGameCommId;     sql += ", ";
			sql += s_colDetInGameType;     sql += ", ";
			sql += s_colDetInGameComment;  sql += ", ";
			sql += s_colDetInGameData;     sql += ", ";
			sql += s_colDetInGameDataSize; sql += ", ";
			sql += s_colDetContentId;      sql += ", ";
			sql += s_colDetGamePresStatus;
			sql += ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ? ,?);";

			dbutil::Value insVals[11];
			insVals[0].type = SQLITE_TEXT;
			insVals[0].data.text = m_npId.handle.data;
			insVals[0].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

			insVals[1].type = SQLITE_INTEGER;
			insVals[1].data.integer = m_platformType;

			insVals[2].type = SQLITE_TEXT;
			insVals[2].data.text = m_detail.title;
			insVals[2].size = static_cast<int>(sce_paf_strlen(m_detail.title));

			insVals[3].type = SQLITE_BLOB;
			insVals[3].data.blob = m_detail.titleId;
			insVals[3].size = 12;

			insVals[4].type = SQLITE_BLOB;
			insVals[4].data.blob = m_detail.commId;
			insVals[4].size = 12;

			insVals[5].type = SQLITE_INTEGER;
			insVals[5].data.integer = m_detail.inGamePresenceType;

			insVals[6].type = SQLITE_TEXT;
			insVals[6].data.text = m_detail.statusComment;
			insVals[6].size = static_cast<int>(sce_paf_strlen(m_detail.statusComment));

			insVals[7].type = SQLITE_BLOB;
			insVals[7].data.blob = m_detail.inGameData;
			insVals[7].size = 128;

			insVals[8].type = SQLITE_INTEGER;
			insVals[8].data.integer = static_cast<SceInt64>(m_detail.inGameDataSize);

			insVals[9].type = SQLITE_TEXT;
			insVals[9].data.text = m_detail.contentId;
			insVals[9].size = static_cast<int>(sce_paf_strlen(m_detail.contentId));

			insVals[10].type = SQLITE_INTEGER;
			insVals[10].data.integer = (m_detail.inGamePresenceType == 2 || m_detail.inGamePresenceType == 4) ? 1 : 0;

			ret = m_conn->Execute(sql, 11, insVals, NULL, NULL, NULL);
			if (ret < 0)
				return ret;
			sce_paf_printf_dummy();
		}
		return ret;
	}

	if (detRes.m_rowCount <= 0)
		return ret;

	dbutil::RowidResult allMpRes;
	sql = "SELECT rowid FROM ";
	sql += s_tblMultiPlatPresenceDetail;
	sql += " WHERE ";
	sql += s_colDetOnlineId;
	sql += " = ? ;";

	dbutil::Value eqIdVal;
	eqIdVal.type = SQLITE_TEXT;
	eqIdVal.data.text = m_npId.handle.data;
	eqIdVal.size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	ret = m_conn->Execute(sql, 1, &eqIdVal, &allMpRes, NULL, NULL);
	if (ret < 0)
		return ret;

	SceInt32 anyActive = 0;
	for (int i = 0; i < allMpRes.m_rowCount; ++i) {
		dbutil::RefPtr<dbutil::Record> rec;
		OpenRowidRecordAll(allMpRes, i, &rec);
		dbutil::Value typeVal;
		rec->GetValue(paf::string(s_colDetInGameType), &typeVal);
		if (typeVal.data.integer == 2 || typeVal.data.integer == 4)
			anyActive = 1;
	}

	sql = "SELECT rowid FROM ";
	sql += s_tblMultiPlatPresenceDetail;
	sql += " WHERE ";
	sql += s_colDetOnlineId;
	sql += " like ? AND ";
	sql += s_colDetGameTitle;
	sql += " != '' ORDER BY ";
	sql += s_colDetGameUpdateTime;
	sql += " DESC LIMIT 1; ";

	idVal.type = SQLITE_TEXT;
	idVal.data.text = m_npId.handle.data;
	idVal.size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	ret = m_conn->Execute(sql, 1, &idVal, &latestRes, NULL, NULL);
	if (ret < 0)
		return ret;

	if (latestRes.m_rowCount == 1) {
		dbutil::RefPtr<dbutil::Record> rec;
		ret = OpenRowidRecordAll(latestRes, 0, &rec);
		if (ret < 0)
			return ret;

		sql = "UPDATE ";
		sql += s_tblPresenceDetail;
		sql += " SET ";
		sql += s_colDetOnlineId;       sql += " = ?, ";
		sql += s_colDetPlatformType;   sql += " = ?, ";
		sql += s_colDetGameTitle;      sql += " = ?, ";
		sql += s_colDetGameTitleId;    sql += " = ?, ";
		sql += s_colDetGameCommId;     sql += " = ?, ";
		sql += s_colDetInGameType;     sql += " = ?, ";
		sql += s_colDetInGameComment;  sql += " = ?, ";
		sql += s_colDetInGameData;     sql += " = ?, ";
		sql += s_colDetInGameDataSize; sql += " = ?, ";
		sql += s_colDetContentId;      sql += " = ?, ";
		sql += s_colDetGamePresStatus; sql += " = ? ";
		sql += " WHERE ";
		sql += s_colDetOnlineId;
		sql += " = ? ;";

		dbutil::Value updVals[12];
		dbutil::Value colVal;
		char titleIdBuf[12];
		char commIdBuf[12];
		char inGameDataBuf[128];

		updVals[0].type = SQLITE_TEXT;
		updVals[0].data.text = m_npId.handle.data;
		updVals[0].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

		ret = rec->GetValue(paf::string(s_colDetPlatformType), &colVal);
		if (ret < 0)
			return ret;
		updVals[1].type = SQLITE_INTEGER;
		updVals[1].data.integer = colVal.data.integer;

		ret = rec->GetValue(paf::string(s_colDetGameTitle), &colVal);
		if (ret < 0)
			return ret;
		updVals[2].type = SQLITE_TEXT;
		updVals[2].data.text = (colVal.data.text != NULL) ? colVal.data.text : "";
		updVals[2].size = (colVal.data.text != NULL) ? static_cast<int>(sce_paf_strlen(colVal.data.text)) : 0;

		ret = rec->GetValue(paf::string(s_colDetGameTitleId), &colVal);
		if (ret < 0)
			return ret;
		sce_paf_memset(titleIdBuf, 0, sizeof(titleIdBuf));
		if (colVal.data.blob != NULL)
			sce_paf_memcpy(titleIdBuf, colVal.data.blob, sizeof(titleIdBuf));
		updVals[3].type = SQLITE_BLOB;
		updVals[3].data.blob = titleIdBuf;
		updVals[3].size = 12;

		ret = rec->GetValue(paf::string(s_colDetGameCommId), &colVal);
		if (ret < 0)
			return ret;
		sce_paf_memset(commIdBuf, 0, sizeof(commIdBuf));
		if (colVal.data.blob != NULL)
			sce_paf_memcpy(commIdBuf, colVal.data.blob, sizeof(commIdBuf));
		updVals[4].type = SQLITE_BLOB;
		updVals[4].data.blob = commIdBuf;
		updVals[4].size = 12;

		ret = rec->GetValue(paf::string(s_colDetInGameType), &colVal);
		if (ret < 0)
			return ret;
		updVals[5].type = SQLITE_INTEGER;
		updVals[5].data.integer = colVal.data.integer;

		ret = rec->GetValue(paf::string(s_colDetInGameComment), &colVal);
		if (ret < 0)
			return ret;
		updVals[6].type = SQLITE_TEXT;
		updVals[6].data.text = (colVal.data.text != NULL) ? colVal.data.text : "";
		updVals[6].size = (colVal.data.text != NULL) ? static_cast<int>(sce_paf_strlen(colVal.data.text)) : 0;

		ret = rec->GetValue(paf::string(s_colDetInGameData), &colVal);
		if (ret < 0)
			return ret;
		sce_paf_memset(inGameDataBuf, 0, sizeof(inGameDataBuf));
		if (colVal.data.blob != NULL)
			sce_paf_memcpy(inGameDataBuf, colVal.data.blob, sizeof(inGameDataBuf));
		updVals[7].type = SQLITE_BLOB;
		updVals[7].data.blob = inGameDataBuf;
		updVals[7].size = 128;

		ret = rec->GetValue(paf::string(s_colDetInGameDataSize), &colVal);
		if (ret < 0)
			return ret;
		updVals[8].type = SQLITE_INTEGER;
		updVals[8].data.integer = colVal.data.integer;

		ret = rec->GetValue(paf::string(s_colDetContentId), &colVal);
		if (ret < 0)
			return ret;
		updVals[9].type = SQLITE_TEXT;
		updVals[9].data.text = (colVal.data.text != NULL) ? colVal.data.text : "";
		updVals[9].size = (colVal.data.text != NULL) ? static_cast<int>(sce_paf_strlen(colVal.data.text)) : 0;

		updVals[10].type = SQLITE_INTEGER;
		updVals[10].data.integer = anyActive;

		updVals[11].type = SQLITE_TEXT;
		updVals[11].data.text = m_npId.handle.data;
		updVals[11].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

		ret = m_conn->Execute(sql, 12, updVals, NULL, NULL, NULL);
		return ret;
	} else if (latestRes.m_rowCount == 0) {
		sql = "UPDATE ";
		sql += s_tblPresenceDetail;
		sql += " SET ";
		sql += s_colDetPlatformType;   sql += " = -1, ";
		sql += s_colDetGameTitle;      sql += " = NULL, ";
		sql += s_colDetGameTitleId;    sql += " = NULL, ";
		sql += s_colDetGameCommId;     sql += " = NULL, ";
		sql += s_colDetInGameType;     sql += " = NULL, ";
		sql += s_colDetInGameComment;  sql += " = NULL, ";
		sql += s_colDetInGameData;     sql += " = NULL, ";
		sql += s_colDetInGameDataSize; sql += " = NULL, ";
		sql += s_colDetContentId;      sql += " = NULL, ";
		sql += s_colDetGamePresStatus; sql += " = 0 ";
		sql += " WHERE ";
		sql += s_colDetOnlineId;
		sql += " = ? ;";

		dbutil::Value clrVal;
		clrVal.type = SQLITE_TEXT;
		clrVal.data.text = m_npId.handle.data;
		clrVal.size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

		ret = m_conn->Execute(sql, 1, &clrVal, NULL, NULL, NULL);
	}

	return ret;
}

/* --- OnlineStatusJob (76B, 0x81034e38..0x8103548c) --- */
OnlineStatusJob::OnlineStatusJob(dbutil::Connection *conn, paf::thread::RMutex *mutex,
				 const SceNpId *npId, SceInt32 rawStatus)
	: SceFriendStorageJobBase(conn, mutex, npId),
	  m_status(MapOnlineStatus(rawStatus))
{
}

/* 0x81034e7e */
SceInt32 OnlineStatusJob::InsertRow()
{
	paf::string sql;
	sql = "INSERT INTO ";
	sql += s_tblPresence;
	sql += " (";
	sql += s_colPresOnlineId;
	sql += ", ";
	sql += s_colPresOnlineStatus;
	sql += ") VALUES (?, ?);";

	dbutil::Value vals[2];
	vals[0].type = SQLITE_TEXT;
	vals[0].data.text = m_npId.handle.data;
	vals[0].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	vals[1].type = SQLITE_INTEGER;
	vals[1].data.integer = m_status;

	return m_conn->Execute(sql, 2, vals, NULL, NULL, NULL);
}

/* 0x81035154 */
SceInt32 OnlineStatusJob::UpdateRow()
{
	paf::string sql;
	sql = "UPDATE ";
	sql += s_tblPresence;
	sql += " SET ";
	sql += s_colPresOnlineStatus;
	sql += " = ?";
	sql += " WHERE ";
	sql += s_colPresOnlineId;
	sql += " = ?;";

	dbutil::Value vals[2];
	vals[0].type = SQLITE_INTEGER;
	vals[0].data.integer = m_status;

	vals[1].type = SQLITE_TEXT;
	vals[1].data.text = m_npId.handle.data;
	vals[1].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	return m_conn->Execute(sql, 2, vals, NULL, NULL, NULL);
}

/* --- PartyPresenceJob (532B, 0x8103548c..0x81035ed6) --- */
PartyPresenceJob::PartyPresenceJob(dbutil::Connection *conn, paf::thread::RMutex *mutex,
				   const SceNpId *npId, const PartyPresenceData *party)
	: SceFriendStorageJobBase(conn, mutex, npId),
	  m_party(*party)
{
}

/* 0x810354c8 */
SceInt32 PartyPresenceJob::InsertRow()
{
	if (m_party.roomType == 0)
		return 0;

	paf::string sql;
	sql = "INSERT INTO ";
	sql += s_tblPresence;
	sql += " (";
	sql += s_colPresOnlineId;
	sql += ", ";
	sql += s_colPresOnlineStatus;
	sql += ", ";
	sql += s_colPresPartyRoomName;
	sql += ", ";
	sql += s_colPresPartyRoomStatus;
	sql += ", ";
	sql += s_colPresPartyRoomType;
	sql += ") VALUES (?, ?, ?, ?, ?);";

	dbutil::Value vals[5];
	vals[0].type = SQLITE_TEXT;
	vals[0].data.text = m_npId.handle.data;
	vals[0].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	vals[1].type = SQLITE_INTEGER;
	vals[1].data.integer = -1;

	vals[2].type = SQLITE_TEXT;
	vals[2].data.text = m_party.roomName;
	vals[2].size = static_cast<int>(sce_paf_strlen(m_party.roomName));

	vals[3].type = SQLITE_TEXT;
	vals[3].data.text = m_party.roomStatus;
	vals[3].size = static_cast<int>(sce_paf_strlen(m_party.roomStatus));

	vals[4].type = SQLITE_INTEGER;
	vals[4].data.integer = m_party.roomType;

	SceInt32 ret = m_conn->Execute(sql, 5, vals, NULL, NULL, NULL);
	sce_paf_printf_dummy();
	return ret;
}

/* 0x81035a02 */
SceInt32 PartyPresenceJob::UpdateRow()
{
	paf::string sql;
	sql = "UPDATE ";
	sql += s_tblPresence;
	sql += " SET ";
	sql += s_colPresPartyRoomName;
	sql += " = ?, ";
	sql += s_colPresPartyRoomStatus;
	sql += " = ?, ";
	sql += s_colPresPartyRoomType;
	sql += " = ?";
	sql += " WHERE ";
	sql += s_colPresOnlineId;
	sql += " = ?;";

	dbutil::Value vals[4];
	vals[0].type = SQLITE_TEXT;
	vals[0].data.text = m_party.roomName;
	vals[0].size = static_cast<int>(sce_paf_strlen(m_party.roomName));

	vals[1].type = SQLITE_TEXT;
	vals[1].data.text = m_party.roomStatus;
	vals[1].size = static_cast<int>(sce_paf_strlen(m_party.roomStatus));

	vals[2].type = SQLITE_INTEGER;
	vals[2].data.integer = m_party.roomType;

	vals[3].type = SQLITE_TEXT;
	vals[3].data.text = m_npId.handle.data;
	vals[3].size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	return m_conn->Execute(sql, 4, vals, NULL, NULL, NULL);
}

/* --- ContactEmail column-descriptor table (0x810682fc[4], __sti 0x81035ede) --- */
struct ContactEmailRecord {
	virtual ~ContactEmailRecord() {}

	void SetEmailId(SceInt64 id);
	void SetEmailType(const char *type);
	void SetPref(SceInt64 pref);
	void SetEmail(const char *email);

	SceInt64 m_emailId;
	paf::string m_emailType;
	SceInt64 m_pref;
	paf::string m_email;
};

/* 0x81035f1c */
void ContactEmailRecord::SetEmailId(SceInt64 id)
{
	m_emailId = id;
}

/* 0x8103624e */
void ContactEmailRecord::SetEmailType(const char *type)
{
	size_t len = (type != NULL) ? sce_paf_strlen(type) : 0;
	m_emailType.assign(type, len);
}

/* 0x8103626e */
void ContactEmailRecord::SetPref(SceInt64 pref)
{
	m_pref = pref;
}

/* 0x81036274 */
void ContactEmailRecord::SetEmail(const char *email)
{
	size_t len = (email != NULL) ? sce_paf_strlen(email) : 0;
	m_email.assign(email, len);
}

struct ContactEmailColDesc {
	const char *colName;
	SceInt32 colType;
	void (ContactEmailRecord::*setInt)(SceInt64);
	void (ContactEmailRecord::*setStr)(const char *);
	void *reserved[4];
};

static ContactEmailColDesc s_contactEmailCols[4] = {
	{ s_colEmailId,   1, &ContactEmailRecord::SetEmailId,   NULL, { 0, 0, 0, 0 } },
	{ s_colEmailType, 3, NULL, &ContactEmailRecord::SetEmailType, { 0, 0, 0, 0 } },
	{ s_colEmail,     3, NULL, &ContactEmailRecord::SetEmail,     { 0, 0, 0, 0 } },
	{ s_colEmailPref, 1, &ContactEmailRecord::SetPref,      NULL, { 0, 0, 0, 0 } },
};

/* --- SceFriendStorageJobBase (72B, 0x81035f24..0x8103624e) --- */
/* 0x81035f24 */
__attribute__((noinline)) SceFriendStorageJobBase::SceFriendStorageJobBase(dbutil::Connection *conn,
						 paf::thread::RMutex *mutex,
						 const SceNpId *npId)
	: paf::job::JobItem("SceFriendStorageJob", NULL),
	  m_conn(conn),
	  m_mutex(mutex),
	  m_npId(*npId)
{
}

SceFriendStorageJobBase::~SceFriendStorageJobBase()
{
}

/* 0x81035ed8 */
void SceFriendStorageJobBase::Finish(int32_t result)
{
	(void)result;
}

/* 0x81035f80 */
SceInt32 SceFriendStorageJobBase::CheckPresenceRowExists(bool *outExists)
{
	dbutil::RowidResult res;
	paf::string sql;
	sql = "SELECT rowid FROM ";
	sql += s_tblPresence;
	sql += " WHERE ";
	sql += s_colPresOnlineId;
	sql += " = ?;";

	dbutil::Value val;
	val.type = SQLITE_TEXT;
	val.data.text = m_npId.handle.data;
	val.size = static_cast<int>(sce_paf_strlen(m_npId.handle.data));

	SceInt32 ret = m_conn->Execute(sql, 1, &val, &res, NULL, NULL);
	if (ret < 0)
		return ret;

	if (res.m_rowCount == 1) {
		*outExists = true;
		return 0;
	} else if (res.m_rowCount == 0) {
		*outExists = false;
		return 0;
	} else if (res.m_rowCount > 1) {
		return kErrStorageNotFound;
	}

	return kErrStorageInvalid;
}

/* 0x810361ce */
int32_t SceFriendStorageJobBase::Run()
{
	bool exists = false;
	paf::thread::RMutex *mutex = m_mutex;
	mutex->Lock();

	SceInt32 ret = m_conn->Begin(DBUTIL_TRANSACTION_DEFERRED);
	if (ret >= 0) {
		if (CheckPresenceRowExists(&exists) >= 0) {
			if (exists) {
				UpdateRow();
			} else {
				InsertRow();
				SceFriendPresenceMgr::GetInstance()->AddNpId(&m_npId);
			}
		}
		ret = m_conn->Commit();
	}

	mutex->Unlock();
	return ret;
}

/* --- SceFriendPresenceMgr (56B, 0x81036294..0x810363c8) --- */
/* 0x81036294 */
__attribute__((noinline)) SceFriendPresenceMgr::SceFriendPresenceMgr()
	: m_mutex("SceFriendPresenceMgr", 0),
	  m_onlineIds()
{
}

SceFriendPresenceMgr::~SceFriendPresenceMgr()
{
}

/* 0x810362e2 */
__attribute__((noinline)) SceFriendPresenceMgr *SceFriendPresenceMgr::GetInstance()
{
	static SceFriendPresenceMgr s_mgr;
	return &s_mgr;
}

/* 0x8103633e */
__attribute__((noinline)) void SceFriendPresenceMgr::AddNpId(const SceNpId *npId)
{
	m_mutex.Lock();
	paf::string key(npId->handle.data);
	m_onlineIds.insert(key);
	m_mutex.Unlock();
}

} /* namespace fl_dlg */
