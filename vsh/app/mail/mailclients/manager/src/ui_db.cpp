/*
 * UiDb implementation (0x810377F4..0x8103A140).
 */
#include "vsh/cdlg/src/friendlist_dialog/fl_common.h"
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include "manager/include/account.h"
#include <scetypes.h>
#include <std/string.h>
#include <thread/thread.h>
#include "manager/include/ui_db.h"
#include "common/include/util.h"
#include "controller/include/mail_event.h"

extern "C" {
int32_t sceAppMgrGetUserDirPath(int32_t id, char *path, size_t len);
int32_t SceDbrecoveryUtility_4AB1DAA9(int32_t errCode, const char *dbPath, int32_t flags);
}

using namespace paf;
using namespace paf::common;

namespace mail {


UiDb::UiDb()
	: RefObj()
	, m_objectId(0)
	, m_conn(NULL)
	, m_isError(false)
{
}

UiDb::~UiDb()
{
	m_conn = NULL;
}

int32_t UiDb::Open(const string &path, int32_t flags)
{
	m_conn = new dbutil::Connection();
	if (m_conn == NULL)
		return MAIL_ERROR_GENERIC;

	string pathCopy(path.c_str());
	int32_t ret = m_conn->Open(pathCopy, flags);
	if (ret < 0)
		return MAIL_ERROR_GENERIC;

	m_conn->SetBusyTimeout(20000);
	dbutil::Connection::ErrorHandler handler;
	handler.callback = (void (*)(void *, int))OnDbError;
	handler.arg = this;
	if (m_conn->SetErrorHandler(&handler) < 0)
		return MAIL_ERROR_GENERIC;

	return 0;
}

int32_t UiDb::Close()
{
	if (m_isError)
		return MAIL_ERROR_GENERIC;
	if (m_conn != NULL)
		m_conn->Close();
	return 0;
}

int32_t UiDb::Begin()
{
	if (m_isError)
		return MAIL_ERROR_GENERIC;
	if (m_conn == NULL)
		return MAIL_ERROR_GENERIC;
	return m_conn->Begin(DBUTIL_TRANSACTION_IMMEDIATE);
}

int32_t UiDb::Prepare(const string &sql, dbutil::RefPtr<dbutil::Statement> *outStmt)
{
	if (m_isError)
		return MAIL_ERROR_GENERIC;
	if (m_conn == NULL)
		return MAIL_ERROR_GENERIC;
	return m_conn->Prepare(sql, outStmt);
}

int32_t UiDb::Execute(const string &sql, int32_t valueCount,
		      const dbutil::Value *values, dbutil::Result *result)
{
	if (m_isError)
		return MAIL_ERROR_GENERIC;
	if (m_conn == NULL)
		return MAIL_ERROR_GENERIC;

	int32_t ret;
	if (values != NULL && valueCount > 0)
		ret = m_conn->Execute(sql, valueCount, values, result, NULL, NULL);
	else if (result != NULL)
		ret = m_conn->Execute(sql, 0, NULL, result, NULL, NULL);
	else
		ret = m_conn->Execute(sql, 0, NULL, NULL, NULL, NULL);

	return (ret >= 0) ? 0 : MAIL_ERROR_GENERIC;
}

int32_t UiDb::Commit()
{
	if (m_isError)
		return MAIL_ERROR_GENERIC;
	if (m_conn == NULL)
		return MAIL_ERROR_GENERIC;
	if (m_conn->Commit() >= 0)
		return 0;
	m_conn->Rollback();
	return MAIL_ERROR_GENERIC;
}

int32_t UiDb::Rollback()
{
	if (m_isError)
		return MAIL_ERROR_GENERIC;
	if (m_conn == NULL)
		return MAIL_ERROR_GENERIC;
	m_conn->Rollback();
	return 0;
}

int32_t UiDb::SetIntValue(dbutil::Value *values, int32_t index, uint32_t val)
{
	if (values == NULL)
		return MAIL_ERROR_GENERIC;
	values[index].type = 1;
	values[index].data.integer = (SceInt64)val;
	return 0;
}

int32_t UiDb::SetTextValue(dbutil::Value *values, int32_t index, const char *str, int32_t len)
{
	if (values == NULL)
		return MAIL_ERROR_GENERIC;
	values[index].type = 3;
	values[index].data.text = (char *)str;
	values[index].size = len;
	return 0;
}

int32_t UiDb::SetBlobValue(dbutil::Value *values, int32_t index, const void *data, int32_t len)
{
	if (values == NULL)
		return MAIL_ERROR_GENERIC;
	values[index].type = 4;
	values[index].data.blob = (void *)data;
	values[index].size = len;
	return 0;
}

void UiDb::OnDbError(void *userData, int32_t errCode)
{
	string path = GetUiDbPath();
	UiDb *self = (UiDb *)userData;
	if (self != NULL && !self->m_isError) {
		SceDbrecoveryUtility_4AB1DAA9(errCode, path.c_str(), 1);
		self->m_isError = true;
	}
}

int32_t UiDb::InsertAvatarInfo(intrusive_ptr<Address> addr)
{
	string sql;
	sql = "INSERT INTO ";
	sql += "tbl_avatar_info";
	sql += " VALUES(?, ?, ?, ?, ?, ?, ?);";

	int32_t valueCount = 7;
	dbutil::Value values[valueCount];
	string onlineId(addr->m_onlineId);
	SceNpId npId = addr->m_npId;
	uint32_t bgColor = __builtin_rev(addr->m_color);

	string iconUrl(PsnMailPlugin::GetInstance()->GetAccount()->GetAvatarUrl(addr->m_avatarIconUrlId));
	string panelUrl(PsnMailPlugin::GetInstance()->GetAccount()->GetPanelUrl(addr->m_avatarPanelUrlId));
	string updateTime = FormatCurrentRFC3339();
	uint8_t isPlus = addr->m_isPlus;

	iconUrl = iconUrl.substr(0, 127);
	panelUrl = panelUrl.substr(0, 128);

	SetTextValue(values, 0, onlineId.c_str(), (int32_t)onlineId.size());
	SetTextValue(values, 1, updateTime.c_str(), (int32_t)updateTime.size());
	SetBlobValue(values, 2, &npId, sizeof(npId));
	SetIntValue(values, 3, bgColor);
	SetTextValue(values, 4, iconUrl.c_str(), (int32_t)iconUrl.size());
	SetTextValue(values, 5, panelUrl.c_str(), (int32_t)panelUrl.size());
	SetIntValue(values, 6, isPlus);

	return Execute(sql, valueCount, values, NULL);
}

int32_t UiDb::UpdateAvatarInfo(intrusive_ptr<Address> addr)
{
	string sql;
	sql = "UPDATE ";
	sql += "tbl_avatar_info";
	sql += " SET ";
	sql += "update_time";
	sql += " = ?, ";
	sql += "np_id";
	sql += " = ?, ";
	sql += "bg_color";
	sql += " = ?, ";
	sql += "avatar_icon_url";
	sql += " = ?, ";
	sql += "avatar_panel_url";
	sql += " = ?, ";
	sql += "plus";
	sql += " = ?";
	sql += " WHERE ";
	sql += "online_id";
	sql += " = ?;";

	int32_t valueCount = 7;
	dbutil::Value values[valueCount];
	string onlineId(addr->m_onlineId);
	SceNpId npId = addr->m_npId;
	uint32_t bgColor = __builtin_rev(addr->m_color);

	string iconUrl(PsnMailPlugin::GetInstance()->GetAccount()->GetAvatarUrl(addr->m_avatarIconUrlId));
	string panelUrl(PsnMailPlugin::GetInstance()->GetAccount()->GetPanelUrl(addr->m_avatarPanelUrlId));
	string updateTime = FormatCurrentRFC3339();
	uint8_t isPlus = addr->m_isPlus;

	iconUrl = iconUrl.substr(0, 127);
	panelUrl = panelUrl.substr(0, 128);

	SetTextValue(values, 0, updateTime.c_str(), (int32_t)updateTime.size());
	SetBlobValue(values, 1, &npId, sizeof(npId));
	SetIntValue(values, 2, bgColor);
	SetTextValue(values, 3, iconUrl.c_str(), (int32_t)iconUrl.size());
	SetTextValue(values, 4, panelUrl.c_str(), (int32_t)panelUrl.size());
	SetIntValue(values, 5, isPlus);
	SetTextValue(values, 6, onlineId.c_str(), (int32_t)onlineId.size());

	return Execute(sql, valueCount, values, NULL);
}

int32_t UiDb::DeleteOldAvatarInfo()
{
	string sql;
	sql = "DELETE FROM ";
	sql += "tbl_avatar_info";
	sql += " ORDER BY ";
	sql += "update_time";
	sql += " LIMIT 0, ";
	sql += "100";
	sql += ";";
	return Execute(sql, 0, NULL, NULL);
}

int32_t UiDb::PruneAvatarInfoIfNeeded()
{
	string sql;
	sql = "SELECT COUNT(*) FROM ";
	sql += "tbl_avatar_info";
	sql += ";";

	dbutil::RefPtr<dbutil::Statement> stmt;
	if (Prepare(sql, &stmt) < 0 || stmt.Get() == NULL)
		return MAIL_ERROR_GENERIC;

	if (stmt->Step(1) != 0)
		return MAIL_ERROR_GENERIC;

	dbutil::Value val;
	int32_t ret = stmt->GetValue(0, &val);
	if (ret < 0)
		return ret;

	if (val.data.integer >= 200) {
		if (DeleteOldAvatarInfo() != 0)
			return MAIL_ERROR_GENERIC;
	}
	return 0;
}

int32_t UiDb::QueryAvatarRowid(intrusive_ptr<Address> addr, dbutil::RowidResult *result)
{
	int32_t valueCount = 1;
	dbutil::Value values[valueCount];
	string onlineId(addr->m_onlineId);
	SetTextValue(values, 0, onlineId.c_str(), (int32_t)onlineId.size());

	string sql;
	sql = "SELECT ROWID FROM ";
	sql += "tbl_avatar_info";
	sql += " WHERE ";
	sql += "online_id";
	sql += " = ?;";

	return Execute(sql, valueCount, values, result);
}

int32_t UiDb::QueryFriendsPlayerRowid(intrusive_ptr<Address> addr, dbutil::RowidResult *result)
{
	int32_t retries = 0;
	while (!g_friendsDbReady) {
		if (retries > 20)
			return MAIL_ERROR_GENERIC;
		paf::thread::Sleep(200);
		++retries;
	}

	int32_t valueCount = 1;
	dbutil::Value values[valueCount];
	string onlineId(addr->m_onlineId);
	values[0].type = 3;
	values[0].data.text = (char *)onlineId.c_str();
	values[0].size = (int32_t)onlineId.size();

	dbutil::Connection *conn = NULL;
	if (fl_dlg::GetFriendsStorageDbConn(&conn) != 0 || conn == NULL)
		return MAIL_ERROR_GENERIC;

	string sql;
	sql = "SELECT ROWID FROM ";
	sql += "tbl_game_psn_players";
	sql += " WHERE ";
	sql += "online_id";
	sql += " = ?;";

	if (conn->Execute(sql, valueCount, values, result, NULL, NULL) != 0)
		return MAIL_ERROR_GENERIC;

	return 0;
}

int32_t UiDb::UpsertAvatarInfo(intrusive_ptr<Address> addr)
{
	dbutil::RowidResult result;
	if (QueryAvatarRowid(addr, &result) != 0)
		return MAIL_ERROR_GENERIC;

	int32_t ret;
	if (result.m_rowCount > 0)
		ret = UpdateAvatarInfo(addr);
	else
		ret = InsertAvatarInfo(addr);

	return (ret != 0) ? MAIL_ERROR_GENERIC : 0;
}

int32_t UiDb::ReadNpIdFromRecord(intrusive_ptr<Address> addr,
				 dbutil::RefPtr<dbutil::Record> record,
				 bool fromFriendsDb)
{
	if (record.Get() == NULL)
		return MAIL_ERROR_GENERIC;

	string col("");
	if (fromFriendsDb)
		col = "sce_np_id";
	else
		col = "np_id";

	if (!addr->IsOnlineIdEqualNpId()) {
		dbutil::Value val;
		if (record->GetValue(col, &val) != 0)
			return MAIL_ERROR_GENERIC;
		SceNpId npId;
		sce_paf_memcpy(&npId, val.data.blob, sizeof(npId));
		addr->SetNpId(&npId);
	}
	return 0;
}

int32_t UiDb::ReadBgColorFromRecord(intrusive_ptr<Address> addr,
				    dbutil::RefPtr<dbutil::Record> record,
				    bool *changed, bool fromFriendsDb)
{
	if (record.Get() == NULL)
		return MAIL_ERROR_GENERIC;

	string col("");
	if (fromFriendsDb)
		col = "color";
	else
		col = "bg_color";

	dbutil::Value val;
	if (record->GetValue(col, &val) != 0)
		return MAIL_ERROR_GENERIC;

	uint32_t color = __builtin_rev((uint32_t)val.data.integer);
	if (color != 0 && color != addr->m_color) {
		addr->SetColor(color);
		*changed = true;
	}
	return 0;
}

int32_t UiDb::ReadAvatarIconUrlFromRecord(intrusive_ptr<Address> addr,
					  dbutil::RefPtr<dbutil::Record> record,
					  bool *changed, bool fromFriendsDb)
{
	if (record.Get() == NULL)
		return MAIL_ERROR_GENERIC;

	string col("");
	if (fromFriendsDb)
		col = "avatar_url";
	else
		col = "avatar_icon_url";

	dbutil::Value val;
	if (record->GetValue(col, &val) != 0)
		return MAIL_ERROR_GENERIC;

	string url(val.data.text != NULL ? val.data.text : "");
	if (url.size() == 0)
		return MAIL_ERROR_GENERIC;

	int32_t urlId = -1;
	if (PsnMailPlugin::GetInstance()->GetAccount()->InternAvatarUrl(url, &urlId) == 0) {
		if (urlId != addr->m_avatarIconUrlId) {
			addr->m_avatarIconUrlId = urlId;
			*changed = true;
		}
	}
	return 0;
}

int32_t UiDb::ReadAvatarPanelUrlFromRecord(intrusive_ptr<Address> addr,
					   dbutil::RefPtr<dbutil::Record> record,
					   bool *changed, bool fromFriendsDb)
{
	if (record.Get() == NULL)
		return MAIL_ERROR_GENERIC;

	string col("");
	if (fromFriendsDb)
		col = "panel_url";
	else
		col = "avatar_panel_url";

	dbutil::Value val;
	if (record->GetValue(col, &val) != 0)
		return MAIL_ERROR_GENERIC;

	string url(val.data.text != NULL ? val.data.text : "");
	int32_t urlId = -1;
	if (PsnMailPlugin::GetInstance()->GetAccount()->InternPanelUrl(url, &urlId) == 0) {
		if (urlId != addr->m_avatarPanelUrlId) {
			addr->m_avatarPanelUrlId = urlId;
			*changed = true;
		}
	}
	return 0;
}

int32_t UiDb::ReadPlusFromRecord(intrusive_ptr<Address> addr,
				 dbutil::RefPtr<dbutil::Record> record,
				 bool *changed, bool fromFriendsDb)
{
	(void)changed;
	if (record.Get() == NULL)
		return MAIL_ERROR_GENERIC;

	string col("");
	if (fromFriendsDb)
		col = "plus";
	else
		col = "plus";

	dbutil::Value val;
	if (record->GetValue(col, &val) != 0)
		return MAIL_ERROR_GENERIC;

	addr->m_isPlus = ((SceInt32)val.data.integer != 0) ? 1 : 0;
	return 0;
}

string UiDb::GetUiDbPath()
{
	string path;
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	if (sceAppMgrGetUserDirPath(1, userDir, sizeof(userDir)) < 0)
		return string();
	path = userDir;
	path += "/grpmsg/database/grpmsgui.db";
	return path;
}

int32_t UiDb::CloseDefault(UiDb *uiDb)
{
	if (uiDb == NULL)
		return MAIL_ERROR_GENERIC;
	uiDb->Close();
	return 0;
}

int32_t UiDb::OpenDefault(UiDb *uiDb)
{
	if (uiDb == NULL)
		return MAIL_ERROR_GENERIC;
	uiDb->Close();
	string dbPath = GetUiDbPath();
	string pathCopy(dbPath.c_str());
	if (uiDb->Open(pathCopy, 0x10000006) != 0)
		return MAIL_ERROR_GENERIC;
	return 0;
}

int32_t UiDb::SaveAddressList(UiDb *uiDb, vector<intrusive_ptr<Address> > &addrs)
{
	if (uiDb == NULL)
		return MAIL_ERROR_GENERIC;
	if (addrs.size() == 0)
		return 0;
	if (uiDb->Begin() != 0)
		return MAIL_ERROR_GENERIC;
	if (uiDb->PruneAvatarInfoIfNeeded() != 0) {
		uiDb->Rollback();
		return MAIL_ERROR_GENERIC;
	}
	for (vector<intrusive_ptr<Address> >::iterator it = addrs.begin(); it != addrs.end(); ++it) {
		if (uiDb->UpsertAvatarInfo(*it) != 0) {
			uiDb->Rollback();
			return MAIL_ERROR_GENERIC;
		}
	}
	return uiDb->Commit();
}

int32_t UiDb::SaveAddress(UiDb *uiDb, intrusive_ptr<Address> addr)
{
	if (uiDb == NULL)
		return MAIL_ERROR_GENERIC;
	if (addr.get() == NULL)
		return 0;
	if (uiDb->Begin() != 0)
		return MAIL_ERROR_GENERIC;
	if (uiDb->PruneAvatarInfoIfNeeded() != 0) {
		uiDb->Rollback();
		return MAIL_ERROR_GENERIC;
	}
	if (uiDb->UpsertAvatarInfo(addr) != 0) {
		uiDb->Rollback();
		return MAIL_ERROR_GENERIC;
	}
	return uiDb->Commit();
}

int32_t UiDb::LoadAddressInfo(UiDb *uiDb, intrusive_ptr<Address> addr, bool *fromFriendsDb)
{
	*fromFriendsDb = false;
	dbutil::RowidResult result;
	if (QueryFriendsPlayerRowid(addr, &result) != 0)
		return MAIL_ERROR_GENERIC;

	if (result.m_rowCount > 0)
		*fromFriendsDb = true;

	if (!*fromFriendsDb) {
		if (uiDb->QueryAvatarRowid(addr, &result) != 0 || result.m_rowCount <= 0)
			return MAIL_ERROR_GENERIC;
	}

	dbutil::RefPtr<dbutil::Record> record;
	string cols("*");
	if (result.OpenRecord(0, cols, &record) != 0 || record.Get() == NULL)
		return MAIL_ERROR_GENERIC;

	bool changed = false;
	if (ReadNpIdFromRecord(addr, record, *fromFriendsDb) != 0)
		return MAIL_ERROR_GENERIC;
	if (ReadBgColorFromRecord(addr, record, &changed, *fromFriendsDb) != 0)
		return MAIL_ERROR_GENERIC;
	if (ReadAvatarPanelUrlFromRecord(addr, record, &changed, *fromFriendsDb) != 0)
		return MAIL_ERROR_GENERIC;
	if (ReadAvatarIconUrlFromRecord(addr, record, &changed, *fromFriendsDb) != 0)
		return MAIL_ERROR_GENERIC;
	if (ReadPlusFromRecord(addr, record, &changed, *fromFriendsDb) != 0)
		return MAIL_ERROR_GENERIC;

	addr->m_avatarState = 2;
	if (changed) {
		MailEventManager *evMgr = &PsnMailPlugin::GetInstance()->m_eventMgr;
		intrusive_ptr<RefObj> obj(addr.get());
		evMgr->PostMainEvent(0x35, 0, 0, obj);
	}
	return 0;
}

} /* namespace mail */
