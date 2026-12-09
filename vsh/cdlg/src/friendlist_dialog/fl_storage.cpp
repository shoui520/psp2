/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * SceFriendStorage: contacts_storage SQLite/dbutil database schema, CRUD queries,
 * RowidResult/Record readers, and 4 concrete SceFriendStorageJobBase subclasses
 * (0x8102d6c4..0x81036658).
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

static void StorageDbErrorCallback(void *arg, int sqliteError)
{
	const char *path = static_cast<const char *>(arg);
	if (sqliteError == SQLITE_CORRUPT || sqliteError == SQLITE_NOTADB) {
		if (path != NULL && path[0] != '\0')
			SceDbrecoveryUtility_4AB1DAA9(path);
	}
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

/* --- 4 Concrete Sony SceFriendStorageJob subclasses (0x810671a8..0x81067238) --- */

/* 1. Delete presence row job (vtable 0x810671a8, Run=0x8103177c) */
class SceFriendStorageDeletePresenceJob : public SceFriendStorageJobBase {
public:
	SceFriendStorageDeletePresenceJob(SceFriendStorage *storage, const char *onlineId)
		: SceFriendStorageJobBase(storage, "SceFriendStorageJob"),
		  m_onlineId(onlineId != NULL ? onlineId : "")
	{
	}

	virtual ~SceFriendStorageDeletePresenceJob() {}

	virtual int32_t Run()
	{
		if (m_storage == NULL || !m_storage->IsOpened())
			return kErrStorageNotInit;
		dbutil::Connection *conn = m_storage->GetConnection();
		if (conn == NULL)
			return kErrStorageNotInit;

		paf::string sql;
		sql.append("DELETE FROM ");
		sql.append(kTblPresence);
		sql.append(" WHERE ");
		sql.append("online_id");
		sql.append(" = ?;");
		dbutil::Value val = MakeTextVal(m_onlineId.c_str());
		return conn->Execute(sql, 1, &val, NULL, NULL, NULL);
	}

	virtual SceInt32 InsertRow(dbutil::Connection *conn) { (void)conn; return SCE_OK; }
	virtual SceInt32 UpdateRow(dbutil::Connection *conn) { (void)conn; return SCE_OK; }

private:
	paf::string m_onlineId;
};

/* 2. Presence + Multi-Platform Presence Detail sync job (vtable 0x810671cc: 0x810319f8 / 0x810331ea) */
class SceFriendStoragePresenceDetailJob : public SceFriendStorageJobBase {
public:
	SceFriendStoragePresenceDetailJob(SceFriendStorage *storage, const FriendRecord &rec,
					  bool isUpdate)
		: SceFriendStorageJobBase(storage, "SceFriendStorageJob"),
		  m_rec(rec)
	{
		m_isUpdate = isUpdate;
	}

	virtual ~SceFriendStoragePresenceDetailJob() {}

	virtual SceInt32 InsertRow(dbutil::Connection *conn)
	{
		if (conn == NULL)
			return kErrStorageInvalid;

		paf::string sqlBase;
		sqlBase.append("INSERT INTO ");
		sqlBase.append(kTblPresence);
		sqlBase.append(" (");
		sqlBase.append("online_id");
		sqlBase.append(", ");
		sqlBase.append("online_status");
		sqlBase.append(") VALUES (?, ?);");
		dbutil::Value bvals[2];
		bvals[0] = MakeTextVal(m_rec.onlineId.c_str());
		bvals[1] = MakeIntVal(m_rec.onlineStatus);
		conn->Execute(sqlBase, 2, bvals, NULL, NULL, NULL);

		paf::string sqlDetail;
		sqlDetail.append("INSERT INTO ");
		sqlDetail.append(kTblPresenceDetail);
		sqlDetail.append(" (");
		sqlDetail.append("online_id, sce_np_id, current_game_title, current_game_title_id, "
				 "current_game_comm_id, game_presence_status, in_game_status_comment, "
				 "in_game_presence_type, in_game_data, in_game_data_size, "
				 "current_game_updatetime");
		sqlDetail.append(") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
				 "strftime('%Y-%m-%d %H:%M:%f', 'now'));");
		dbutil::Value dvals[10];
		dvals[0] = MakeTextVal(m_rec.onlineId.c_str());
		dvals[1] = MakeBlobVal(&m_rec.npId, sizeof(m_rec.npId));
		dvals[2] = MakeTextVal(m_rec.currentGameTitle.c_str());
		dvals[3] = MakeTextVal(m_rec.currentGameTitleId.c_str());
		dvals[4] = MakeTextVal(m_rec.currentGameCommId.c_str());
		dvals[5] = MakeTextVal(m_rec.gamePresenceStatus.c_str());
		dvals[6] = MakeTextVal(m_rec.inGameStatusComment.c_str());
		dvals[7] = MakeIntVal(m_rec.platformType);
		dvals[8] = MakeTextVal("");
		dvals[9] = MakeIntVal(0);
		conn->Execute(sqlDetail, 10, dvals, NULL, NULL, NULL);

		paf::string sqlMulti;
		sqlMulti.append("INSERT INTO ");
		sqlMulti.append(kTblMultiPlatPresence);
		sqlMulti.append(" (online_id, sce_np_id, platform_type, current_game_title, "
				"current_game_title_id, current_game_comm_id, game_presence_status, "
				"in_game_status_comment, in_game_presence_type, in_game_data, "
				"in_game_data_size");
		sqlMulti.append(") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
		dbutil::Value mvals[11];
		mvals[0] = MakeTextVal(m_rec.onlineId.c_str());
		mvals[1] = MakeBlobVal(&m_rec.npId, sizeof(m_rec.npId));
		mvals[2] = MakeIntVal(m_rec.platformType);
		mvals[3] = MakeTextVal(m_rec.currentGameTitle.c_str());
		mvals[4] = MakeTextVal(m_rec.currentGameTitleId.c_str());
		mvals[5] = MakeTextVal(m_rec.currentGameCommId.c_str());
		mvals[6] = MakeTextVal(m_rec.gamePresenceStatus.c_str());
		mvals[7] = MakeTextVal(m_rec.inGameStatusComment.c_str());
		mvals[8] = MakeIntVal(0);
		mvals[9] = MakeTextVal("");
		mvals[10] = MakeIntVal(0);
		return conn->Execute(sqlMulti, 11, mvals, NULL, NULL, NULL);
	}

	virtual SceInt32 UpdateRow(dbutil::Connection *conn)
	{
		if (conn == NULL)
			return kErrStorageInvalid;

		/* Query existing rowid in multi-platform table via RowidResult */
		paf::string selSql;
		selSql.append("SELECT rowid FROM ");
		selSql.append(kTblMultiPlatPresence);
		selSql.append(" WHERE ");
		selSql.append("online_id");
		selSql.append(" like ? AND ");
		selSql.append("platform_type");
		selSql.append(" = 0 ");
		selSql.append("AND ");
		selSql.append("current_game_title");
		selSql.append(" != '' ORDER BY ");
		selSql.append("current_game_updatetime");
		selSql.append(" DESC LIMIT 1; ");

		dbutil::RowidResult res;
		dbutil::Value keyVal = MakeTextVal(m_rec.onlineId.c_str());
		SceInt32 qret = conn->Execute(selSql, 1, &keyVal, &res, NULL, NULL);
		if (qret == SCE_OK && !res.m_rowids.empty()) {
			dbutil::RefPtr<dbutil::Record> rec;
			paf::string cols("online_id");
			if (res.OpenRecord(0, cols, &rec) == SCE_OK && rec.Get() != NULL) {
				dbutil::Value outV;
				rec->GetValue(cols, &outV);
			}
		}

		paf::string updSql;
		updSql.append("UPDATE ");
		updSql.append(kTblPresenceDetail);
		updSql.append(" SET ");
		updSql.append("platform_type");
		updSql.append(" = -1, ");
		updSql.append("current_game_title");
		updSql.append(" = NULL, ");
		updSql.append("current_game_updatetime");
		updSql.append(" = strftime('%Y-%m-%d %H:%M:%f', 'now') ");
		updSql.append(" WHERE ");
		updSql.append("online_id");
		updSql.append(" like ? ");
		conn->Execute(updSql, 1, &keyVal, NULL, NULL, NULL);

		paf::string insSql;
		insSql.append("INSERT INTO ");
		insSql.append(kTblMultiPlatPresence);
		insSql.append(" (online_id, sce_np_id, platform_type, current_game_title, "
			      "current_game_title_id, current_game_comm_id, game_presence_status, "
			      "in_game_status_comment, in_game_presence_type, in_game_data, "
			      "in_game_data_size");
		insSql.append(") VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ? ,?);");
		dbutil::Value mvals[11];
		mvals[0] = MakeTextVal(m_rec.onlineId.c_str());
		mvals[1] = MakeBlobVal(&m_rec.npId, sizeof(m_rec.npId));
		mvals[2] = MakeIntVal(m_rec.platformType);
		mvals[3] = MakeTextVal(m_rec.currentGameTitle.c_str());
		mvals[4] = MakeTextVal(m_rec.currentGameTitleId.c_str());
		mvals[5] = MakeTextVal(m_rec.currentGameCommId.c_str());
		mvals[6] = MakeTextVal(m_rec.gamePresenceStatus.c_str());
		mvals[7] = MakeTextVal(m_rec.inGameStatusComment.c_str());
		mvals[8] = MakeIntVal(0);
		mvals[9] = MakeTextVal("");
		mvals[10] = MakeIntVal(0);
		return conn->Execute(insSql, 11, mvals, NULL, NULL, NULL);
	}

private:
	FriendRecord m_rec;
};

/* 3. Online status presence job (vtable 0x810671f0: 0x81034e7e / 0x81035154) */
class SceFriendStorageOnlineStatusJob : public SceFriendStorageJobBase {
public:
	SceFriendStorageOnlineStatusJob(SceFriendStorage *storage, const FriendRecord &rec,
					bool isUpdate)
		: SceFriendStorageJobBase(storage, "SceFriendStorageJob"),
		  m_rec(rec)
	{
		m_isUpdate = isUpdate;
	}

	virtual ~SceFriendStorageOnlineStatusJob() {}

	virtual SceInt32 InsertRow(dbutil::Connection *conn)
	{
		if (conn == NULL)
			return kErrStorageInvalid;
		paf::string sql;
		sql.append("INSERT INTO ");
		sql.append(kTblPresence);
		sql.append(" (");
		sql.append("online_id");
		sql.append(", ");
		sql.append("online_status");
		sql.append(") VALUES (?, ?);");
		dbutil::Value vals[2];
		vals[0] = MakeTextVal(m_rec.onlineId.c_str());
		vals[1] = MakeIntVal(m_rec.onlineStatus);
		return conn->Execute(sql, 2, vals, NULL, NULL, NULL);
	}

	virtual SceInt32 UpdateRow(dbutil::Connection *conn)
	{
		if (conn == NULL)
			return kErrStorageInvalid;
		paf::string sql;
		sql.append("UPDATE ");
		sql.append(kTblPresence);
		sql.append(" SET ");
		sql.append("online_status = ?");
		sql.append(" WHERE ");
		sql.append("online_id = ?;");
		dbutil::Value vals[2];
		vals[0] = MakeIntVal(m_rec.onlineStatus);
		vals[1] = MakeTextVal(m_rec.onlineId.c_str());
		return conn->Execute(sql, 2, vals, NULL, NULL, NULL);
	}

private:
	FriendRecord m_rec;
};

/* 4. Party presence job (vtable 0x81067214: 0x810354c8 / 0x81035a02) */
class SceFriendStoragePartyJob : public SceFriendStorageJobBase {
public:
	SceFriendStoragePartyJob(SceFriendStorage *storage, const FriendRecord &rec, bool isUpdate)
		: SceFriendStorageJobBase(storage, "SceFriendStorageJob"),
		  m_rec(rec)
	{
		m_isUpdate = isUpdate;
	}

	virtual ~SceFriendStoragePartyJob() {}

	virtual SceInt32 InsertRow(dbutil::Connection *conn)
	{
		if (conn == NULL)
			return kErrStorageInvalid;
		paf::string sql;
		sql.append("INSERT INTO ");
		sql.append(kTblPresence);
		sql.append(" (");
		sql.append("online_id, online_status, system_party_room_name, "
			   "system_party_room_status, system_party_room_type");
		sql.append(") VALUES (?, ?, ?, ?, ?);");
		dbutil::Value vals[5];
		vals[0] = MakeTextVal(m_rec.onlineId.c_str());
		vals[1] = MakeIntVal(m_rec.onlineStatus);
		vals[2] = MakeTextVal(m_rec.systemPartyRoomName.c_str());
		vals[3] = MakeIntVal(m_rec.systemPartyRoomStatus);
		vals[4] = MakeIntVal(m_rec.systemPartyRoomType);
		return conn->Execute(sql, 5, vals, NULL, NULL, NULL);
	}

	virtual SceInt32 UpdateRow(dbutil::Connection *conn)
	{
		if (conn == NULL)
			return kErrStorageInvalid;
		paf::string sql;
		sql.append("UPDATE ");
		sql.append(kTblPresence);
		sql.append(" SET ");
		sql.append("system_party_room_name = ?, system_party_room_status = ?, "
			   "system_party_room_type = ?");
		sql.append(" WHERE ");
		sql.append("online_id = ?;");
		dbutil::Value vals[4];
		vals[0] = MakeTextVal(m_rec.systemPartyRoomName.c_str());
		vals[1] = MakeIntVal(m_rec.systemPartyRoomStatus);
		vals[2] = MakeIntVal(m_rec.systemPartyRoomType);
		vals[3] = MakeTextVal(m_rec.onlineId.c_str());
		return conn->Execute(sql, 4, vals, NULL, NULL, NULL);
	}

private:
	FriendRecord m_rec;
};

} /* namespace */

/* --- SceFriendStorageJobBase (0x81067238) --- */

SceFriendStorageJobBase::SceFriendStorageJobBase(SceFriendStorage *storage, const char *jobName)
	: paf::job::JobItem(jobName, NULL),
	  m_storage(storage),
	  m_isUpdate(false)
{
}

SceFriendStorageJobBase::~SceFriendStorageJobBase()
{
}

int32_t SceFriendStorageJobBase::Run()
{
	if (m_storage == NULL || !m_storage->IsOpened())
		return kErrStorageNotInit;
	dbutil::Connection *conn = m_storage->GetConnection();
	if (conn == NULL)
		return kErrStorageNotInit;
	if (m_isUpdate)
		return UpdateRow(conn);
	return InsertRow(conn);
}

void SceFriendStorageJobBase::Finish(int32_t result)
{
	(void)result;
}

/* --- SceFriendStorage --- */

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

paf::string SceFriendStorage::GetDefaultFriendsDbPath()
{
	paf::string out;
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	if (sceAppMgrGetUserDirPath(1, userDir, sizeof(userDir)) < 0)
		return out;
	out.assign(userDir);
	out.append(kFriendsDbSubPath);
	return out;
}

SceInt32 SceFriendStorage::Open(const char *dbPath)
{
	m_mutex.Lock();
	if (m_opened) {
		m_mutex.Unlock();
		return kErrStorageBusy;
	}

	paf::string resolvedPath;
	if (dbPath != NULL && dbPath[0] != '\0')
		resolvedPath = dbPath;
	else
		resolvedPath = GetDefaultFriendsDbPath();

	if (resolvedPath.empty()) {
		m_mutex.Unlock();
		return kErrStorageNoPath;
	}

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

	m_dbPath = resolvedPath;
	dbutil::Connection::ErrorHandler errHandler;
	errHandler.callback = StorageDbErrorCallback;
	errHandler.arg = const_cast<char *>(m_dbPath.c_str());
	m_conn->SetErrorHandler(&errHandler);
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

SceInt32 SceFriendStorage::InsertFriendReqMsg(const char *onlineId, const char *msg,
					      const char *recvDate)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;
	if (onlineId == NULL || onlineId[0] == '\0')
		return kErrStorageInvalid;

	m_mutex.Lock();
	char sqlBuf[256];
	sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
			 "INSERT INTO %s ( %s, %s, %s ) VALUES ( ?, ?, ?);",
			 kTblFriendReqMsg, "online_id", "message", "recv_date");
	dbutil::Value vals[3];
	vals[0] = MakeTextVal(onlineId);
	vals[1] = MakeTextVal(msg);
	vals[2] = MakeTextVal(recvDate);
	paf::string sql(sqlBuf);
	SceInt32 ret = m_conn->Execute(sql, 3, vals, NULL, NULL, NULL);
	m_mutex.Unlock();
	return ret;
}

SceInt32 SceFriendStorage::QuerySingleColumn(const char *tableName, const char *colName,
					     const char *keyCol, SceInt64 keyId,
					     paf::string &outVal)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;
	if (tableName == NULL || colName == NULL || keyCol == NULL)
		return kErrStorageInvalid;

	m_mutex.Lock();
	char sqlBuf[256];
	sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
			 "SELECT %s FROM %s WHERE %s == %lld;",
			 colName, tableName, keyCol, static_cast<long long>(keyId));
	paf::string sql(sqlBuf);
	dbutil::RowidResult res;
	SceInt32 ret = m_conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == SCE_OK && !res.m_rowids.empty()) {
		dbutil::RefPtr<dbutil::Record> rec;
		paf::string cols(colName);
		if (res.OpenRecord(0, cols, &rec) == SCE_OK && rec.Get() != NULL) {
			dbutil::Value v;
			if (rec->GetValue(cols, &v) == SCE_OK && v.type == SQLITE_TEXT &&
			    v.data.text != NULL) {
				outVal = v.data.text;
			}
		}
	}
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
	SceInt32 ret = m_conn->Execute(updSql, 6, uvals, NULL, NULL, NULL);
	m_mutex.Unlock();

	FriendRecord rec;
	rec.onlineId = onlineId;
	rec.onlineStatus = status;
	if (gameTitle != NULL)
		rec.currentGameTitle = gameTitle;
	if (gameTitleId != NULL)
		rec.currentGameTitleId = gameTitleId;
	EnqueuePresenceSync(rec, false);
	return ret;
}

SceInt32 SceFriendStorage::UpdatePartyPresence(const char *onlineId, SceInt32 status,
					       const char *roomName, SceInt32 roomStatus,
					       SceInt32 roomType)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;
	if (onlineId == NULL || onlineId[0] == '\0')
		return kErrStorageInvalid;

	FriendRecord rec;
	rec.onlineId = onlineId;
	rec.onlineStatus = status;
	if (roomName != NULL)
		rec.systemPartyRoomName = roomName;
	rec.systemPartyRoomStatus = roomStatus;
	rec.systemPartyRoomType = roomType;
	return EnqueuePartySync(rec, false);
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

	dbutil::RowidResult res;
	dbutil::Value val = MakeTextVal(keyVal);
	SceInt32 ret = m_conn->Execute(sql, 1, &val, &res, NULL, NULL);
	if (ret == SCE_OK && !res.m_rowids.empty()) {
		*outRowId = res.GetRowid(0);
		m_mutex.Unlock();
		return SCE_OK;
	}

	m_mutex.Unlock();
	return kErrStorageNotFound;
}

SceInt32 SceFriendStorage::FindLatestRowIdById(const char *tableName, const char *keyCol,
					       SceInt64 keyId, const char *orderCol,
					       SceInt64 *outRowId)
{
	if (!m_opened || m_conn == NULL)
		return kErrStorageNotInit;
	if (tableName == NULL || keyCol == NULL || orderCol == NULL || outRowId == NULL)
		return kErrStorageInvalid;

	m_mutex.Lock();
	char sqlBuf[256];
	sce_paf_snprintf(sqlBuf, sizeof(sqlBuf),
			 "SELECT rowid FROM %s WHERE %s == %lld ORDER BY %s DESC LIMIT 1;",
			 tableName, keyCol, static_cast<long long>(keyId), orderCol);
	paf::string sql(sqlBuf);
	dbutil::RowidResult res;
	SceInt32 ret = m_conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == SCE_OK && !res.m_rowids.empty()) {
		*outRowId = res.GetRowid(0);
		m_mutex.Unlock();
		return SCE_OK;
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
	sql.append(".");
	sql.append("online_id");
	sql.append(" = ");
	sql.append(kTblPresence);
	sql.append(".");
	sql.append("online_id");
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
	sql.append(" ORDER BY ");
	sql.append("date");
	sql.append(" DESC;");

	dbutil::RefPtr<dbutil::Statement> stmt;
	SceInt32 ret = m_conn->Prepare(sql, &stmt);
	if (ret == SCE_OK && stmt.Get() != NULL) {
		while (stmt->Step(1) == SCE_OK) {
			HistoryLogRecord rec;
			dbutil::Value v;
			if (stmt->GetValue(0, &v) == SCE_OK)
				rec.logId = v.data.integer;
			if (stmt->GetValue(1, &v) == SCE_OK && v.type == SQLITE_TEXT &&
			    v.data.text != NULL) {
				rec.onlineId = v.data.text;
			}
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

	paf::job::JobQueue *targetQueue = lowPriority ? m_jobQueueLower : m_jobQueue;
	if (targetQueue == NULL)
		return kErrStorageAlloc;

	paf::common::SharedPtr<paf::job::JobItem> item(job);
	return targetQueue->Enqueue(item);
}

SceInt32 SceFriendStorage::EnqueuePlayersSync(const FriendRecord &rec, bool isUpdate)
{
	return EnqueueStorageJob(new SceFriendStoragePresenceDetailJob(this, rec, isUpdate), false);
}

SceInt32 SceFriendStorage::EnqueuePresenceSync(const FriendRecord &rec, bool isUpdate)
{
	return EnqueueStorageJob(new SceFriendStorageOnlineStatusJob(this, rec, isUpdate), false);
}

SceInt32 SceFriendStorage::EnqueuePartySync(const FriendRecord &rec, bool isUpdate)
{
	return EnqueueStorageJob(new SceFriendStoragePartyJob(this, rec, isUpdate), true);
}

SceInt32 SceFriendStorage::EnqueueDeletePresence(const char *onlineId)
{
	return EnqueueStorageJob(new SceFriendStorageDeletePresenceJob(this, onlineId), true);
}

/* 0x8102e1fc */
SceInt32 SceFriendStorage::UpdateFoFProfiles(const FriendProfileDbRecord *records, SceUInt32 count,
					     SceInt32 mode)
{
	(void)mode;
	if (records == NULL || count == 0)
		return SCE_OK;
	for (SceUInt32 i = 0; i < count; ++i) {
		FriendRecord rec;
		rec.npId = records[i].npId;
		rec.onlineId = records[i].npId.handle.data;
		rec.avatarUrl = records[i].avatarUrl;
		rec.panelUrl = records[i].panelUrl;
		rec.plusFlag = records[i].isPlus ? 1 : 0;
		rec.panelColor = static_cast<SceUInt32>(records[i].panelColor);
		UpsertPlayer(rec);
	}
	return SCE_OK;
}

/* 0x8102dfec */
SceInt32 SceFriendStorage::MarkFoFProfilesFailed(const FriendProfileDbRecord *records,
						 SceUInt32 count, SceInt32 mode)
{
	(void)records;
	(void)count;
	(void)mode;
	return SCE_OK;
}

} /* namespace fl_dlg */
