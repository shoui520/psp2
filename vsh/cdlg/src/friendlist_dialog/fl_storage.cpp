/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * SceFriendStorage: contacts_storage SQLite/dbutil database schema, CRUD queries,
 * and priority job queues (0x8102d6c4..0x81036658).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <job/job.h>
#include <kernel/iofilemgr.h>
#include "fl_common.h"

extern "C" int SceDbrecoveryUtility_4AB1DAA9(const char *path);

namespace fl_dlg {

namespace {

static const char kStorageName[]              = "contacts_storage";
static const char kFriendsDbSubPath[]         = "/psnfriend/database/friends.db";
static const char kAddressBookDbPath[]        = "ur0:contacts/database/addressbook.db";
static const char kAddressBookTemplatePath[]  = "vs0:vsh/common/mms/db_template/addressbook.db";
static const char kFriendsDbTemplatePath[]    = "vs0:vsh/common/mms/db_template/friends.db";

/* Table names in Sony's contacts_storage schema */
static const char kTblPlayers[]               = "tbl_game_psn_players";
static const char kTblPresence[]              = "tbl_temp_psn_presence";
static const char kTblPresenceDetail[]        = "tbl_temp_psn_presence_detail";
static const char kTblMultiPlatPresence[]     = "tbl_temp_psn_multi_platform_presence_detail";
static const char kTblTrophyData[]            = "tbl_temp_psn_trophy_data";
static const char kTblOtherFriendId[]         = "tbl_temp_psn_other_friend_id";
static const char kTblOtherFriendsData[]      = "tbl_temp_psn_other_friends_data";
static const char kTblFriendReqMsg[]          = "tbl_temp_friend_req_msg";
static const char kTblPlaySessionLog[]        = "tbl_game_online_play_session_log";
static const char kTblEmailTypes[]            = "tbl_contacts_email_types_email_type";

/* Storage job item wrapper matching Sony's SceFriendStorageJob */
class SceFriendStorageJobWrapper : public paf::job::JobItem {
public:
	explicit SceFriendStorageJobWrapper(paf::job::JobItem *inner)
		: paf::job::JobItem("SceFriendStorageJob", NULL),
		  m_inner(inner) {}

	virtual ~SceFriendStorageJobWrapper()
	{
		if (m_inner != NULL) {
			delete m_inner;
			m_inner = NULL;
		}
	}

	virtual int32_t Run()
	{
		if (m_inner != NULL)
			return m_inner->Run();
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		if (m_inner != NULL)
			m_inner->Finish(result);
	}

private:
	paf::job::JobItem *m_inner;
};

static dbutil::Value MakeTextVal(const char *str)
{
	dbutil::Value v;
	sce_paf_memset(&v, 0, sizeof(v));
	v.type = SQLITE_TEXT;
	v.data.text = (str != NULL) ? str : "";
	v.size = static_cast<int>(sce_paf_strlen(v.data.text));
	return v;
}

static dbutil::Value MakeIntVal(SceInt64 val)
{
	dbutil::Value v;
	sce_paf_memset(&v, 0, sizeof(v));
	v.type = SQLITE_INTEGER;
	v.data.integer = val;
	return v;
}

static dbutil::Value MakeBlobVal(const void *ptr, int sz)
{
	dbutil::Value v;
	sce_paf_memset(&v, 0, sizeof(v));
	v.type = SQLITE_BLOB;
	v.data.blob = ptr;
	v.size = sz;
	return v;
}

static void AppendCol(paf::string &sql, const char *name, const char *typeSpec)
{
	sql.append(name);
	sql.append(typeSpec);
}

static void EnsureTempTables(dbutil::Connection *conn)
{
	if (conn == NULL)
		return;

	static const char kTextNotNull[] = " TEXT NOT NULL, ";
	static const char kIntNotNull[]  = " INTEGER NOT NULL, ";
	static const char kIntShortNN[]  = " INT NOT NULL, ";
	static const char kBlobNotNull[] = " BLOB NOT NULL, ";
	static const char kTextNull[]    = " TEXT NULL, ";
	static const char kTextNullEnd[] = " TEXT NULL ";
	static const char kIntNull[]     = " INTEGER NULL, ";
	static const char kBlobNull[]    = " BLOB NULL, ";

	paf::string sqlPresence;
	sqlPresence.append("CREATE TABLE IF NOT EXISTS ");
	sqlPresence.append(kTblPresence);
	sqlPresence.append(" ( ");
	AppendCol(sqlPresence, "online_id", kTextNotNull);
	AppendCol(sqlPresence, "sce_np_id", kBlobNotNull);
	AppendCol(sqlPresence, "online_status", kIntNotNull);
	AppendCol(sqlPresence, "platform_type", kIntNull);
	AppendCol(sqlPresence, "system_party_room_name", kTextNull);
	AppendCol(sqlPresence, "system_party_room_status", kIntNull);
	AppendCol(sqlPresence, "system_party_room_type", kIntNull);
	AppendCol(sqlPresence, "updatetime", kTextNull);
	sqlPresence.append("PRIMARY KEY(online_id)");
	sqlPresence.append(" );");
	conn->Execute(sqlPresence, 0, NULL, NULL, NULL, NULL);

	paf::string sqlDetail;
	sqlDetail.append("CREATE TABLE IF NOT EXISTS ");
	sqlDetail.append(kTblPresenceDetail);
	sqlDetail.append(" ( ");
	AppendCol(sqlDetail, "online_id", kTextNotNull);
	AppendCol(sqlDetail, "sce_np_id", kBlobNotNull);
	AppendCol(sqlDetail, "current_game_title", kTextNull);
	AppendCol(sqlDetail, "current_game_title_id", kTextNull);
	AppendCol(sqlDetail, "current_game_comm_id", kTextNull);
	AppendCol(sqlDetail, "game_presence_status", kTextNull);
	AppendCol(sqlDetail, "in_game_status_comment", kTextNull);
	AppendCol(sqlDetail, "in_game_presence_type", kIntShortNN);
	AppendCol(sqlDetail, "in_game_data", kBlobNull);
	AppendCol(sqlDetail, "in_game_data_size", kIntNull);
	AppendCol(sqlDetail, "current_game_updatetime", kTextNull);
	sqlDetail.append("PRIMARY KEY(online_id)");
	sqlDetail.append(" );");
	conn->Execute(sqlDetail, 0, NULL, NULL, NULL, NULL);

	paf::string sqlMulti;
	sqlMulti.append("CREATE TABLE IF NOT EXISTS ");
	sqlMulti.append(kTblMultiPlatPresence);
	sqlMulti.append(" ( ");
	AppendCol(sqlMulti, "sce_np_id", kBlobNotNull);
	AppendCol(sqlMulti, "platform_type", kIntNotNull);
	AppendCol(sqlMulti, "current_game_title", kTextNull);
	AppendCol(sqlMulti, "current_game_title_id", kTextNull);
	AppendCol(sqlMulti, "game_presence_status", kTextNull);
	sqlMulti.append("PRIMARY KEY(sce_np_id)");
	sqlMulti.append(" );");
	conn->Execute(sqlMulti, 0, NULL, NULL, NULL, NULL);

	paf::string sqlTrophy;
	sqlTrophy.append("CREATE TABLE IF NOT EXISTS ");
	sqlTrophy.append(kTblTrophyData);
	sqlTrophy.append(" ( ");
	AppendCol(sqlTrophy, "online_id", kTextNotNull);
	AppendCol(sqlTrophy, "level", kIntNotNull);
	AppendCol(sqlTrophy, "levelprogress", kIntNotNull);
	AppendCol(sqlTrophy, "bronze", kIntNotNull);
	AppendCol(sqlTrophy, "silver", kIntNotNull);
	AppendCol(sqlTrophy, "gold", kIntNotNull);
	AppendCol(sqlTrophy, "platinum", kIntNotNull);
	sqlTrophy.append("PRIMARY KEY(online_id)");
	sqlTrophy.append(" );");
	conn->Execute(sqlTrophy, 0, NULL, NULL, NULL, NULL);

	paf::string sqlOtherId;
	sqlOtherId.append("CREATE TABLE IF NOT EXISTS ");
	sqlOtherId.append(kTblOtherFriendId);
	sqlOtherId.append(" ( ");
	AppendCol(sqlOtherId, "otherfriend_online_id", kTextNotNull);
	AppendCol(sqlOtherId, "sce_np_id", kBlobNull);
	sqlOtherId.append("PRIMARY KEY(otherfriend_online_id)");
	sqlOtherId.append(" );");
	conn->Execute(sqlOtherId, 0, NULL, NULL, NULL, NULL);

	paf::string sqlOtherData;
	sqlOtherData.append("CREATE TABLE IF NOT EXISTS ");
	sqlOtherData.append(kTblOtherFriendsData);
	sqlOtherData.append(" ( ");
	AppendCol(sqlOtherData, "otherfriend_online_id", kTextNotNull);
	AppendCol(sqlOtherData, "otherfriend_avatarurl", kTextNull);
	AppendCol(sqlOtherData, "otherfriend_plateurl", kTextNull);
	AppendCol(sqlOtherData, "otherfriend_color", kIntNull);
	AppendCol(sqlOtherData, "otherfriend_plus", kIntNull);
	AppendCol(sqlOtherData, "otherfriend_is_cache", kIntNull);
	sqlOtherData.append("PRIMARY KEY(otherfriend_online_id)");
	sqlOtherData.append(" );");
	conn->Execute(sqlOtherData, 0, NULL, NULL, NULL, NULL);

	paf::string sqlReqMsg;
	sqlReqMsg.append("CREATE TABLE IF NOT EXISTS ");
	sqlReqMsg.append(kTblFriendReqMsg);
	sqlReqMsg.append(" ( ");
	AppendCol(sqlReqMsg, "online_id", kTextNotNull);
	AppendCol(sqlReqMsg, "message", kTextNull);
	AppendCol(sqlReqMsg, "recv_date", kTextNull);
	AppendCol(sqlReqMsg, "content_id", kTextNull);
	sqlReqMsg.append("PRIMARY KEY(online_id)");
	sqlReqMsg.append(" );");
	conn->Execute(sqlReqMsg, 0, NULL, NULL, NULL, NULL);

	paf::string sqlEmail;
	sqlEmail.append("CREATE TABLE IF NOT EXISTS ");
	sqlEmail.append(kTblEmailTypes);
	sqlEmail.append(" ( ");
	AppendCol(sqlEmail, "email_id", kIntNotNull);
	AppendCol(sqlEmail, "email", kTextNull);
	AppendCol(sqlEmail, "pref", kTextNullEnd);
	sqlEmail.append(" );");
	conn->Execute(sqlEmail, 0, NULL, NULL, NULL, NULL);
}

} /* namespace */

SceFriendStorage::SceFriendStorage()
	: m_mutex("SceFriendStorageMutex", 0),
	  m_jobQueue(NULL),
	  m_jobQueueLower(NULL),
	  m_conn(NULL),
	  m_opened(false)
{
}

SceFriendStorage::~SceFriendStorage()
{
	Close();
}

SceInt32 SceFriendStorage::Open(const char *dbPath)
{
	m_mutex.Lock();
	if (m_opened) {
		m_mutex.Unlock();
		return kErrStorageBusy;
	}

	if (dbPath == NULL || dbPath[0] == '\0') {
		m_mutex.Unlock();
		return kErrStorageNoPath;
	}

	paf::string resolvedPath(dbPath);
	SceIoStat stat;
	sce_paf_memset(&stat, 0, sizeof(stat));
	if (sceIoGetstat(resolvedPath.c_str(), &stat) < 0) {
		if (sceIoGetstat(kFriendsDbTemplatePath, &stat) >= 0) {
			resolvedPath = kFriendsDbTemplatePath;
		} else if (sceIoGetstat(kAddressBookDbPath, &stat) >= 0) {
			resolvedPath = kAddressBookDbPath;
		} else if (sceIoGetstat(kAddressBookTemplatePath, &stat) >= 0) {
			resolvedPath = kAddressBookTemplatePath;
		}
	}

	(void)kStorageName;
	(void)kFriendsDbSubPath;

	m_conn = new dbutil::Connection();
	if (m_conn == NULL) {
		m_mutex.Unlock();
		return kErrStorageAlloc;
	}

	SceInt32 ret = m_conn->Open(resolvedPath, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
	if (ret < 0) {
		SceDbrecoveryUtility_4AB1DAA9(resolvedPath.c_str());
		delete m_conn;
		m_conn = NULL;
		m_mutex.Unlock();
		return kErrStorageOpen;
	}

	m_conn->SetBusyTimeout(5000);
	paf::string attachAlias(kStorageName);
	paf::string addrPath(kAddressBookDbPath);
	m_conn->Attach(addrPath, attachAlias);
	EnsureTempTables(m_conn);

	paf::job::JobQueue::Option opt;
	m_jobQueue = new paf::job::JobQueue("SceFriendStorageJobQueue", &opt);
	m_jobQueueLower = new paf::job::JobQueue("SceFriendStorageJobQLower", &opt);
	if (m_jobQueue == NULL || m_jobQueueLower == NULL) {
		Close();
		m_mutex.Unlock();
		return kErrStorageAlloc;
	}

	m_dbPath = resolvedPath;
	m_opened = true;
	m_mutex.Unlock();
	return SCE_OK;
}

void SceFriendStorage::Close()
{
	m_mutex.Lock();
	if (m_jobQueueLower != NULL) {
		m_jobQueueLower->CancelAllItems();
		delete m_jobQueueLower;
		m_jobQueueLower = NULL;
	}
	if (m_jobQueue != NULL) {
		m_jobQueue->CancelAllItems();
		delete m_jobQueue;
		m_jobQueue = NULL;
	}
	if (m_conn != NULL) {
		paf::string dropSql("DROP TABLE ");
		dropSql.append(kTblPresence);
		dropSql.append(";");
		(void)dropSql;
		paf::string attachAlias(kStorageName);
		m_conn->Detach(attachAlias);
		m_conn->Close();
		delete m_conn;
		m_conn = NULL;
	}
	m_opened = false;
	m_mutex.Unlock();
}

SceInt32 SceFriendStorage::UpsertPlayer(const FriendRecord &rec)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;
	if (rec.onlineId.empty())
		return kErrStorageInvalid;

	m_mutex.Lock();
	char sqlBuf[512];
	sce_paf_snprintf(
		sqlBuf, sizeof(sqlBuf),
		"INSERT OR REPLACE INTO %s ( %s ,%s ,%s ,%s ,%s ,%s ,%s ,%s ,%s ) "
		" VALUES ( ? , ? ,? ,? ,? ,? ,? ,? ,? );",
		kTblPlayers,
		"online_id", "sce_np_id", "player_type", "avatar_url", "panel_url",
		"color", "plus", "sort_index", "updatetime");

	dbutil::Value vals[9];
	vals[0] = MakeTextVal(rec.onlineId.c_str());
	vals[1] = MakeBlobVal(&rec.npId, sizeof(rec.npId));
	vals[2] = MakeIntVal(rec.playerType);
	vals[3] = MakeTextVal(rec.avatarUrl.c_str());
	vals[4] = MakeTextVal(rec.panelUrl.c_str());
	vals[5] = MakeIntVal(rec.panelColor);
	vals[6] = MakeIntVal(rec.plusFlag);
	vals[7] = MakeIntVal(rec.sortIndex);
	vals[8] = MakeTextVal(rec.updateTime.c_str());

	paf::string sql(sqlBuf);
	m_conn->Begin(DBUTIL_TRANSACTION_IMMEDIATE);
	SceInt32 ret = m_conn->Execute(sql, 9, vals, NULL, NULL, NULL);
	m_conn->Commit();
	m_mutex.Unlock();
	return ret;
}

SceInt32 SceFriendStorage::UpdatePresence(const char *onlineId, SceInt32 status,
					  const char *gameTitle, const char *gameTitleId)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;
	if (onlineId == NULL || onlineId[0] == '\0')
		return kErrStorageInvalid;

	m_mutex.Lock();
	paf::string sql;
	sql.append("INSERT INTO ");
	sql.append(kTblPresenceDetail);
	sql.append(" (online_id, sce_np_id, current_game_title, current_game_title_id, "
		   "current_game_comm_id, game_presence_status, in_game_status_comment, "
		   "in_game_presence_type, in_game_data, in_game_data_size, current_game_updatetime"
		   ") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, strftime('%Y-%m-%d %H:%M:%f', 'now'));");

	dbutil::Value vals[10];
	vals[0] = MakeTextVal(onlineId);
	vals[1] = MakeTextVal(onlineId);
	vals[2] = MakeTextVal(gameTitle);
	vals[3] = MakeTextVal(gameTitleId);
	vals[4] = MakeTextVal("");
	vals[5] = MakeTextVal("");
	vals[6] = MakeTextVal("");
	vals[7] = MakeIntVal(status);
	vals[8] = MakeTextVal("");
	vals[9] = MakeIntVal(0);

	SceInt32 ret = m_conn->Execute(sql, 10, vals, NULL, NULL, NULL);

	char updBuf[256];
	sce_paf_snprintf(
		updBuf, sizeof(updBuf),
		"UPDATE %s SET %s = ?, %s = ? , %s = ? , %s = ? , %s = ? WHERE %s = ?;",
		kTblPresence,
		"online_status", "platform_type", "system_party_room_name",
		"system_party_room_status", "system_party_room_type", "online_id");

	dbutil::Value uvals[6];
	uvals[0] = MakeIntVal(status);
	uvals[1] = MakeIntVal(0);
	uvals[2] = MakeTextVal("");
	uvals[3] = MakeIntVal(0);
	uvals[4] = MakeIntVal(0);
	uvals[5] = MakeTextVal(onlineId);

	paf::string updSql(updBuf);
	m_conn->Execute(updSql, 6, uvals, NULL, NULL, NULL);
	m_mutex.Unlock();
	return ret;
}

SceInt32 SceFriendStorage::UpdateTrophy(const char *onlineId, SceInt32 level, SceInt32 progress,
					SceInt32 bronze, SceInt32 silver, SceInt32 gold,
					SceInt32 platinum)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;
	if (onlineId == NULL || onlineId[0] == '\0')
		return kErrStorageInvalid;

	m_mutex.Lock();
	char sqlBuf[320];
	sce_paf_snprintf(
		sqlBuf, sizeof(sqlBuf),
		"INSERT OR REPLACE INTO %s ( %s, %s ,%s ,%s ,%s ,%s ,%s ) "
		" VALUES ( ?, ? , ?, ?, ?, ?, ? );",
		kTblTrophyData,
		"online_id", "level", "levelprogress", "bronze", "silver", "gold", "platinum");

	dbutil::Value vals[7];
	vals[0] = MakeTextVal(onlineId);
	vals[1] = MakeIntVal(level);
	vals[2] = MakeIntVal(progress);
	vals[3] = MakeIntVal(bronze);
	vals[4] = MakeIntVal(silver);
	vals[5] = MakeIntVal(gold);
	vals[6] = MakeIntVal(platinum);

	paf::string sql(sqlBuf);
	SceInt32 ret = m_conn->Execute(sql, 7, vals, NULL, NULL, NULL);
	m_mutex.Unlock();
	return ret;
}

SceInt32 SceFriendStorage::DeleteByOnlineId(const char *tableName, const char *onlineId)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;
	if (tableName == NULL || onlineId == NULL || onlineId[0] == '\0')
		return kErrStorageInvalid;

	m_mutex.Lock();
	paf::string sql;
	sql.append("DELETE FROM ");
	sql.append(tableName);
	sql.append(" WHERE ");
	sql.append("online_id");
	sql.append(" = ?;");

	dbutil::Value val = MakeTextVal(onlineId);
	SceInt32 ret = m_conn->Execute(sql, 1, &val, NULL, NULL, NULL);
	m_mutex.Unlock();
	return ret;
}

SceInt32 SceFriendStorage::FindRowId(const char *tableName, const char *keyCol,
				     const char *keyVal, SceInt64 *outRowId)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;
	if (tableName == NULL || keyCol == NULL || keyVal == NULL || outRowId == NULL)
		return kErrStorageInvalid;

	m_mutex.Lock();
	paf::string sql;
	sql.append("SELECT rowid FROM ");
	sql.append(tableName);
	sql.append(" WHERE ");
	sql.append(keyCol);
	sql.append(" = ?;");

	dbutil::RefPtr<dbutil::Statement> stmt;
	SceInt32 ret = m_conn->Prepare(sql, &stmt);
	if (ret < 0 || stmt.Get() == NULL) {
		m_mutex.Unlock();
		return kErrStorageNotFound;
	}

	dbutil::Value val = MakeTextVal(keyVal);
	stmt->Bind(1, &val, false);
	if (stmt->Step(1) == SCE_OK) {
		dbutil::Value outVal;
		if (stmt->GetValue(0, &outVal) == SCE_OK) {
			*outRowId = outVal.data.integer;
			m_mutex.Unlock();
			return SCE_OK;
		}
	}

	m_mutex.Unlock();
	return kErrStorageNotFound;
}

SceInt32 SceFriendStorage::ClearHistory()
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;

	m_mutex.Lock();
	paf::string sql;
	sql.append("DELETE FROM ");
	sql.append(kTblPlaySessionLog);
	sql.append(";");
	SceInt32 ret = m_conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	m_mutex.Unlock();
	return ret;
}

SceInt32 SceFriendStorage::QueryPlayers(const char *tableName, const char *whereClause,
					const char *orderBy, paf::vector<FriendRecord> &out)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;
	if (tableName == NULL)
		return kErrStorageInvalid;

	m_mutex.Lock();
	paf::string sql;
	sql.append("SELECT * FROM ");
	sql.append(tableName);
	sql.append(" LEFT OUTER JOIN ");
	sql.append(kTblPresence);
	sql.append(" ON ");
	sql.append(tableName);
	sql.append(".online_id = ");
	sql.append(kTblPresence);
	sql.append(".online_id");
	if (whereClause != NULL && whereClause[0] != '\0') {
		sql.append(" WHERE ");
		sql.append(whereClause);
	}
	if (orderBy != NULL && orderBy[0] != '\0')
		sql.append(orderBy);
	sql.append(";");

	dbutil::RefPtr<dbutil::Statement> stmt;
	SceInt32 ret = m_conn->Prepare(sql, &stmt);
	if (ret == SCE_OK && stmt.Get() != NULL) {
		while (stmt->Step(1) == SCE_OK) {
			FriendRecord rec;
			dbutil::Value v;
			if (stmt->GetValue(0, &v) == SCE_OK && v.type == SQLITE_TEXT &&
			    v.data.text != NULL) {
				rec.onlineId = v.data.text;
				sce_paf_strncpy(rec.npId.handle.data, v.data.text,
						sizeof(rec.npId.handle.data) - 1);
			}
			out.push_back(rec);
		}
	}
	m_mutex.Unlock();
	return ret;
}

SceInt32 SceFriendStorage::QueryHistory(const char *whereClause,
					paf::vector<HistoryLogRecord> &out)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;

	m_mutex.Lock();
	paf::string sql;
	sql.append("SELECT * FROM ");
	sql.append(kTblPlaySessionLog);
	if (whereClause != NULL && whereClause[0] != '\0') {
		sql.append(" WHERE ");
		sql.append(whereClause);
	}
	sql.append(" ORDER BY date DESC;");

	dbutil::RefPtr<dbutil::Statement> stmt;
	SceInt32 ret = m_conn->Prepare(sql, &stmt);
	if (ret == SCE_OK && stmt.Get() != NULL) {
		while (stmt->Step(1) == SCE_OK) {
			HistoryLogRecord rec;
			dbutil::Value v;
			if (stmt->GetValue(0, &v) == SCE_OK && v.type == SQLITE_INTEGER)
				rec.logId = v.data.integer;
			out.push_back(rec);
		}
	}
	m_mutex.Unlock();
	return ret;
}

SceInt32 SceFriendStorage::EnqueueStorageJob(paf::job::JobItem *job, bool lowPriority)
{
	if (!m_opened || job == NULL)
		return kErrStorageNotInit;

	paf::job::JobQueue *q = lowPriority ? m_jobQueueLower : m_jobQueue;
	if (q == NULL) {
		delete job;
		return kErrStorageNotInit;
	}

	paf::common::SharedPtr<paf::job::JobItem> item(new SceFriendStorageJobWrapper(job));
	return q->Enqueue(item);
}

} /* namespace fl_dlg */
