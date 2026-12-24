/*
 * Implementation of msg_api::MsgApiDb: SQLite queries for groups, messages,
 * counts, attachments, thumbnails, and ID lookups.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include "msg_api_db.h"
#include "msg_api_core.h"
#include "msg_api_ipmi.h"
#include "msg_api_sync.h"
#include "msg_api_workers.h"

namespace msg_api {

/* Search filter flags */
enum SearchFilter {
	FILTER_NOT_EXPIRED   = 0x01,
	FILTER_NOT_USED      = 0x02,
	FILTER_VITA_ONLY     = 0x04,	/* messages; for groups: hide deleted offers */
	FILTER_NEWEST_FIRST  = 0x08,
	FILTER_NOT_DELETED   = 0x10,
	FILTER_NOT_BLOCKED   = 0x20
};

/* flags column */
enum MessageFlag {
	MESSAGE_FLAG_SEEN    = 0x1,
	MESSAGE_FLAG_USED    = 0x4,
	MESSAGE_FLAG_INVALID = 0x8
};

/* states column */
enum MessageState {
	MESSAGE_STATE_DELETED = 0x04,
	MESSAGE_STATE_BLOCKED = 0x80
};

struct PlatformEntry {
	const char *token;
	SceUInt32 flag;
};

struct AttachExtEntry {
	const char *ext;
	SceInt32 type;
};

struct VirtualGroupSpec {
	SceInt64 groupId;
	SceInt32 groupType;
	const char *sql;
	const wchar_t *name;
};

static PlatformEntry s_platformFlags[2] = {
	{ ",psvita,", PLATFORM_PSVITA },
	{ ",ps4,",    PLATFORM_PS4 }
};

static const char * s_thumbExts[6] = {
	"jpg", "gif", "png", "bmp", "tiff", "mpo"
};

static AttachExtEntry s_attachExts[11] = {
	{ "txt",  ATTACH_TYPE_TXT },
	{ "jpg",  ATTACH_TYPE_JPG },
	{ "gif",  ATTACH_TYPE_GIF },
	{ "png",  ATTACH_TYPE_PNG },
	{ "bmp",  ATTACH_TYPE_BMP },
	{ "tiff", ATTACH_TYPE_TIFF },
	{ "mpo",  ATTACH_TYPE_MPO },
	{ "3gpp", ATTACH_TYPE_3GPP },
	{ "ics",  ATTACH_TYPE_ICS },
	{ "json", ATTACH_TYPE_JSON },
	{ "bin",  ATTACH_TYPE_BIN }
};

/* Row selections; the columns are read by ReadMessageRow and the parser of the group kind */
#define SELECT_OFFER \
	"SELECT O.offer_id, %lld, online_id, %d, flags, recv_date, states, subject, " \
	"message, np_title_id, np_title_name, np_comm_id, content_id, expired_date, " \
	"available_platforms, O.sent_message_id FROM OfferInfo AS O LEFT JOIN " \
	"OfferExtInfo AS E ON (O.offer_id = E.offer_id)"

#define SELECT_INVITE \
	"SELECT I.ROWID, %lld, online_id, %d, flags, recv_date, states, '', message, " \
	"np_title_id, np_title_name, np_comm_id, content_id, expired_date, I.invite_id, " \
	"sender_platform, available_platforms FROM InviteInfo AS I LEFT JOIN " \
	"InviteExtInfo AS E ON (I.invite_id = E.invite_id)"

#define SELECT_LOCAL \
	"SELECT L.local_id, %lld, '', message_kind, flags, recv_date, 0, subject, " \
	"message, display_name, title_id, bg_color FROM LocalInfo AS L LEFT JOIN " \
	"LocalExtInfo AS E ON (L.local_id = E.local_id)"

#define SELECT_SENT \
	"SELECT M.ROWID, %lld, online_id, %d, flags, recv_date, states, subject, " \
	"message , np_title_id, np_title_name, np_comm_id, content_id, M.fake_uid, " \
	"M.sent_message_id, 0 FROM MessageInfo AS M LEFT OUTER JOIN MessageExtInfo AS E " \
	"ON (M.uid = E.uid AND M.local_group_id = E.local_group_id)"

#define SELECT_SMAPS \
	"SELECT S.smaps_id, %lld, '', message_kind, flags, recv_date, states, subject, " \
	"message , np_title_id, np_title_name, np_comm_id, content_id, expired_date, " \
	"display_name, avatar_url FROM SmapsInfo AS S LEFT OUTER JOIN SmapsExtInfo AS E " \
	"ON (S.smaps_id = E.smaps_id)"

#define SELECT_MESSAGE \
	"SELECT M.uid, M.local_group_id, online_id, message_kind, flags, recv_date, " \
	"states, subject, message , np_title_id, np_title_name, np_comm_id, content_id, " \
	"M.fake_uid, M.sent_message_id, E.voice_seconds FROM MessageInfo AS M " \
	"LEFT OUTER JOIN MessageExtInfo AS E ON (M.uid = E.uid AND M.local_group_id = E.local_group_id) "

inline MsgApiDb::QueryScope::~QueryScope()
{
	switch (m_db->GetErrCode()) {
	case 0:   /* SQLITE_OK */
	case 4:   /* SQLITE_ABORT */
	case 5:   /* SQLITE_BUSY */
	case 6:   /* SQLITE_LOCKED */
	case 7:   /* SQLITE_NOMEM */
	case 8:   /* SQLITE_READONLY */
	case 9:   /* SQLITE_INTERRUPT */
	case 100: /* SQLITE_ROW */
	case 101: /* SQLITE_DONE */
		break;
	default:
		m_owner->m_valid = false;
		m_core->m_ipmi->NotifyDbCorrupt();
		break;
	}
}

MsgApiDb::MsgApiDb(MsgApiCore *core)
	: m_core(core)
	, m_valid(true)
	, m_smapsGroupCount(0)
{
}

MsgApiDb::~MsgApiDb()
{
}

SceInt32 MsgApiDb::Open()
{
	m_db = new SqliteDb();

	paf::string path(m_core->m_paths->GetDbPath().c_str());
	if (FileExists(path + "-corrupt", NULL)) {
		m_valid = false;
		return MSG_API_ERROR_DB_CORRUPT;
	}
	if (m_db->Open(path.c_str(), SqliteDb::DB_OPEN_READONLY) != 0) {
		m_valid = false;
		m_core->m_ipmi->NotifyDbCorrupt();
		return MSG_API_ERROR_DB_CORRUPT;
	}
	m_valid = true;
	return 0;
}

SceInt32 MsgApiDb::Close()
{
	m_db = NULL;
	m_core = NULL;
	return 0;
}

SceInt32 MsgApiDb::GetGroups(SceInt32 limit, SceUInt64 filterFlags, MsgApiCallbackData *cbData)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT G.local_group_id, update_time, group_type, group_name, member_list, "
		"uid, recv_date, unseen_count FROM GroupInfo AS G LEFT JOIN ("
		"SELECT local_group_id, uid, MAX(recv_date) AS recv_date, "
		"SUM((flags & ?) = 0) AS unseen_count FROM MessageInfo GROUP BY local_group_id"
		") AS M ON (G.local_group_id = M.local_group_id) LIMIT ?;");
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	stmt->BindInt64(0, MESSAGE_FLAG_SEEN);
	stmt->BindInt64(1, static_cast<SceUInt32>(limit));

	{
		IntrusivePtr<SqliteResult> res = stmt->Execute();
		if (!res)
			return MSG_API_ERROR_DB_CORRUPT;

		MsgApiGroupInfo group;
		cbData->data = &group;
		cbData->dataSize = sizeof(group);
		while (!res->IsEnd()) {
			sce_paf_memset(&group, 0, sizeof(group));
			group.groupId = res->GetColumnInt64(0);
			group.updateTime = res->GetColumnInt64(1);
			switch (res->GetColumnInt(2)) {
			case 0:
				group.groupType = 0;
				break;
			case 1:
				group.groupType = 1;
				break;
			default:
				group.groupType = -1;
				break;
			}
			sce_paf_wcsncpy(group.groupName,
					Utf8ToUtf16(res->GetColumnText(3)).c_str(), 128);

			const char *memberList = res->GetColumnText(4);
			SceSize length = sce_paf_strlen(memberList) + 1;
			SceUInt16 start = 0;
			SceUInt16 member = 0;
			for (SceSize i = 0; i < length; ++i) {
				if (memberList[i] == ',' || memberList[i] == '\0') {
					SceUInt16 idLength = i - start;
					if (idLength != 0 && idLength <= 16) {
						sce_paf_strncpy(group.members[member],
								memberList + start, idLength);
						member++;
					}
					start = i + 1;
				}
			}

			sce_paf_snprintf(group.latestMessageId, 71, "%llu", res->GetColumnInt64(5));
			group.latestRecvDate = res->GetColumnInt64(6);
			group.unseenCount = res->GetColumnInt(7);

			cbData->count++;
			m_core->InvokeCallback(cbData);
			res->Next();
		}
	}

	/* invitations, game data and local messages are listed as one group each */
	const VirtualGroupSpec groups[3] = {
		{
			GROUP_ID_INVITE, 256,
			"SELECT COUNT(*), invite_id, MAX(recv_date), SUM((flags & ?) = 0) FROM InviteInfo",
			L"invitation messages"
		},
		{
			GROUP_ID_OFFER, 257,
			"SELECT COUNT(*), offer_id, MAX(recv_date), SUM((flags & ?) = 0) FROM OfferInfo",
			L"game attach"
		},
		{
			GROUP_ID_LOCAL, 258,
			"SELECT COUNT(*), local_id, MAX(recv_date), SUM((flags & ?) = 0) FROM LocalInfo",
			L"local message"
		}
	};
	for (int i = 0; i < 3; ++i) {
		SceInt64 groupId = groups[i].groupId;
		paf::string sql(groups[i].sql);
		if (filterFlags != 0) {
			paf::string where;
			if (filterFlags & FILTER_NOT_USED)
				where.append(FormatString(" WHERE ((flags & %d) == 0) ", MESSAGE_FLAG_USED));
			if (filterFlags & FILTER_NOT_EXPIRED) {
				SceUInt64 now = GetCurrentTick();
				switch (groupId & GROUP_ID_KIND_MASK) {
				case GROUP_ID_OFFER_MASK:
					where.append(FormatString(
						" %s (expired_date = 0 OR expired_date >= %llu) ",
						where.empty() ? "WHERE" : "AND", now));
					break;
				case GROUP_ID_INVITE_MASK:
					where.append(FormatString(
						" %s (expired_date = 0 OR expired_date >= %llu)"
						" AND (flags & %d) = 0 ",
						where.empty() ? "WHERE" : "AND", now,
						MESSAGE_FLAG_INVALID));
					break;
				default:
					break;
				}
			}
			if (filterFlags & FILTER_VITA_ONLY) {
				if ((groupId & GROUP_ID_KIND_MASK) == GROUP_ID_OFFER_MASK)
					sql.append(FormatString(" %s (states & %u) <> %u",
							    where.empty() ? "WHERE" : "AND",
							    MESSAGE_STATE_DELETED,
							    MESSAGE_STATE_DELETED));
			}
			sql.append(where);
		}

		IntrusivePtr<SqliteStmt> groupStmt = m_db->Prepare(sql.c_str());
		if (!groupStmt)
			continue;
		groupStmt->BindInt64(0, MESSAGE_FLAG_SEEN);
		IntrusivePtr<SqliteResult> res = groupStmt->Execute();
		if (res && !res->IsEnd() && res->GetColumnInt(0) > 0) {
			MsgApiGroupInfo group;
			cbData->data = &group;
			cbData->dataSize = sizeof(group);
			sce_paf_memset(&group, 0, sizeof(group));
			group.groupId = groupId;
			group.groupType = groups[i].groupType;
			switch (res->GetColumnType(1)) {
			case 1: /* SQLITE_INTEGER */
				sce_paf_snprintf(group.latestMessageId, 71, "%llu",
						 res->GetColumnInt64(1));
				break;
			case 3: /* SQLITE_TEXT */
				sce_paf_snprintf(group.latestMessageId, 71, "%s",
						 res->GetColumnText(1));
				break;
			default:
				break;
			}
			group.updateTime = res->GetColumnInt64(2);
			group.latestRecvDate = group.updateTime;
			group.unseenCount = res->GetColumnInt(3);
			sce_paf_wcsncpy(group.groupName, groups[i].name, 128);

			cbData->count++;
			m_core->InvokeCallback(cbData);
		}
	}

	/* one group per sender name of the system messages */
	{
		IntrusivePtr<SqliteStmt> smapsStmt = m_db->Prepare(
			"SELECT COUNT(*), smaps_id, MAX(recv_date), SUM((flags & ?) = 0), group_name "
			"FROM SmapsInfo GROUP BY group_name;");
		if (smapsStmt) {
			smapsStmt->BindInt64(0, MESSAGE_FLAG_SEEN);
			IntrusivePtr<SqliteResult> res = smapsStmt->Execute();
			if (res) {
				while (!res->IsEnd()) {
					if (res->GetColumnInt64(0) > 0) {
						MsgApiGroupInfo group;
						cbData->data = &group;
						cbData->dataSize = sizeof(group);
						sce_paf_memset(&group, 0, sizeof(group));
						group.groupType = 260;
						sce_paf_snprintf(group.latestMessageId, 71, "%llu",
								 res->GetColumnInt64(1));
						group.latestRecvDate = res->GetColumnInt64(2);
						group.updateTime = group.latestRecvDate;
						group.unseenCount = res->GetColumnInt(3);

						paf::string name(res->GetColumnText(4));
						paf::map<paf::string, SceInt64>::iterator it =
							m_smapsGroups.find(name);
						if (it == m_smapsGroups.end()) {
							m_smapsGroupCount++;
							group.groupId = GROUP_ID_SMAPS_MASK |
									m_smapsGroupCount;
							m_smapsGroups[name] = group.groupId;
						} else {
							group.groupId = it->second;
						}
						paf::wstring wideName = Utf8ToUtf16(name);
						sce_paf_wcsncpy(group.groupName, wideName.c_str(),
								wideName.length());

						cbData->count++;
						m_core->InvokeCallback(cbData);
					}
					res->Next();
				}
			}
		}
	}

	cbData->count = 0;
	cbData->data = NULL;
	cbData->dataSize = 0;
	return 0;
}

SceInt32 MsgApiDb::ToApiMessageKind(SceUInt32 dbKind)
{
	switch (dbKind) {
	case 0:    return 0;
	case 1:    return 1;
	case 3:    return 2;
	case 4:    return 11;
	case 7:    return 10;
	case 8:    return 3;
	case 100:  return 12;
	case 101:  return 13;
	case 102:  return 14;
	case 104:  return 15;
	case 105:  return 16;
	case 106:  return 17;
	case 107:  return 18;
	case 108:  return 19;
	case 300:  return 20;
	case 302:  return 21;
	case 308:  return 22;
	case 1007: return 10;
	case 1011: return 4;
	case 1012: return 5;
	case 2001: return 6;
	case 2002: return 7;
	case 2003: return 8;
	default:
		if (dbKind >= 2000 && dbKind < 3000)
			return 9;
		return 0;
	}
}

__attribute__((always_inline)) inline void MsgApiDb::ReadMessageRow(const IntrusivePtr<SqliteResult> &res,
				     MsgApiMessageInfo *info, ExtRowParser extParser)
{
	sce_paf_memset(info, 0, sizeof(*info));
	sce_paf_snprintf(info->messageId, 71, "%llu", res->GetColumnInt64(0));
	info->groupId = res->GetColumnInt64(1);
	sce_paf_strncpy(info->fromOnlineId.data, res->GetColumnText(2), 16);
	info->messageKind = ToApiMessageKind(res->GetColumnInt(3));
	info->flags = static_cast<SceInt64>(res->GetColumnInt(4));
	info->recvDate = res->GetColumnInt64(5);
	info->states = res->GetColumnInt64(6);
	sce_paf_wcsncpy(info->body, Utf8ToUtf16(res->GetColumnText(8)).c_str(), 512);
	sce_paf_wcsncpy(info->subject, Utf8ToUtf16(res->GetColumnText(7)).c_str(), 128);
	if (extParser != NULL)
		extParser(res, info);
}

SceInt32 MsgApiDb::ReadMessageRows(IntrusivePtr<SqliteStmt> stmt, MsgApiCallbackData *cbData,
				   ExtRowParser extParser)
{
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res)
		return MSG_API_ERROR_DB_CORRUPT;

	MsgApiMessageInfo info;
	cbData->data = &info;
	cbData->dataSize = sizeof(info);
	while (!res->IsEnd()) {
		ReadMessageRow(res, &info, extParser);
		cbData->count++;
		m_core->InvokeCallback(cbData);
		res->Next();
	}
	cbData->count = 0;
	cbData->data = NULL;
	cbData->dataSize = 0;
	return 0;
}

/* SQL conditions of a search; the texts to bind to them are added to bindTexts */
paf::string MsgApiDb::BuildFilterClause(SceInt64 groupId, SceUInt64 filterFlags, const char *npCommId,
				     paf::list<paf::string> *bindTexts)
{
	paf::string clause;
	if (filterFlags & FILTER_NOT_EXPIRED) {
		SceUInt64 now = GetCurrentTick();
		switch (groupId & GROUP_ID_KIND_MASK) {
		case GROUP_ID_OFFER_MASK:
			clause.append(FormatString(" AND (expired_date = 0 OR expired_date >= %llu)", now));
			break;
		case GROUP_ID_INVITE_MASK:
			clause.append(FormatString(" AND (expired_date = 0 OR expired_date >= %llu)"
					       " AND (flags & %d) = 0", now, MESSAGE_FLAG_INVALID));
			break;
		case GROUP_ID_SMAPS_MASK:
			break;
		default:
			npCommId = NULL;
			break;
		}
	}
	if (filterFlags & FILTER_NOT_USED)
		clause.append(FormatString(" AND (flags & %d) = 0", MESSAGE_FLAG_USED));
	if (bindTexts != NULL && npCommId != NULL && sce_paf_strlen(npCommId) != 0) {
		clause += " AND np_comm_id = ?";
		bindTexts->push_back(npCommId);
	}
	if (filterFlags & FILTER_VITA_ONLY) {
		switch (groupId & GROUP_ID_KIND_MASK) {
		case GROUP_ID_OFFER_MASK:
		case GROUP_ID_INVITE_MASK:
			clause += " AND available_platforms LIKE '%,psvita,%'";
			break;
		default:
			break;
		}
	}
	if (filterFlags & FILTER_NOT_DELETED) {
		if ((groupId & GROUP_ID_KIND_MASK) != GROUP_ID_LOCAL_MASK)
			clause.append(FormatString(" AND (states & %u) <> %u",
					       MESSAGE_STATE_DELETED, MESSAGE_STATE_DELETED));
	}
	if (filterFlags & FILTER_NOT_BLOCKED)
		clause.append(FormatString(" AND (states & %u) <> %u",
				       MESSAGE_STATE_BLOCKED, MESSAGE_STATE_BLOCKED));
	if (filterFlags & FILTER_NEWEST_FIRST)
		clause += " ORDER BY recv_date DESC";
	return clause;
}

SceInt32 MsgApiDb::GetMessagesRegular(SceInt64 groupId, SceUInt64 filterFlags,
				      const char *npCommId, SceInt32 limit, SceInt32 offset,
				      MsgApiCallbackData *cbData)
{
	(void)npCommId;
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	paf::string sql(SELECT_MESSAGE "WHERE M.local_group_id = ?");
	sql.append(BuildFilterClause(groupId, filterFlags, NULL, NULL));
	sql += " LIMIT ? OFFSET ?;";

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	stmt->BindInt64(0, groupId);
	stmt->BindInt64(1, static_cast<SceUInt32>(limit));
	stmt->BindInt64(2, static_cast<SceUInt32>(offset));
	return ReadMessageRows(stmt, cbData, ParseMessageExt);
}

SceInt32 MsgApiDb::GetMessageById(SceInt64 groupId, SceInt64 rowId, MsgApiMessageInfo *outInfo)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	paf::string sql;
	ExtRowParser extParser;
	switch (groupId & GROUP_ID_KIND_MASK) {
	case GROUP_ID_OFFER_MASK:
		sql = FormatString(SELECT_OFFER, groupId, 7) + " WHERE O.offer_id = ?";
		extParser = ParseOfferExt;
		break;
	case GROUP_ID_INVITE_MASK:
		sql = FormatString(SELECT_INVITE, groupId, 4) + " WHERE I.ROWID = ?";
		extParser = ParseInviteExt;
		break;
	case GROUP_ID_LOCAL_MASK:
		sql = FormatString(SELECT_LOCAL, groupId) + " WHERE L.local_id = ?";
		extParser = ParseLocalExt;
		break;
	case GROUP_ID_SENT_MASK:
		sql = FormatString(SELECT_SENT, groupId, 8) +
		      FormatString(" WHERE message_kind = %d AND M.ROWID = ?", 8);
		extParser = ParseSentExt;
		break;
	case GROUP_ID_SMAPS_MASK:
		sql = FormatString(SELECT_SMAPS, groupId) + " WHERE S.smaps_id = ?";
		extParser = ParseSmapsExt;
		break;
	default:
		AssignFormat(sql, SELECT_MESSAGE "WHERE M.local_group_id = %lld AND M.uid = ?", groupId);
		extParser = ParseMessageExt;
		break;
	}
	if (sql.empty())
		return MSG_API_ERROR_DB_CORRUPT;

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	stmt->BindInt64(0, rowId);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res)
		return MSG_API_ERROR_DB_CORRUPT;
	if (res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;
	ReadMessageRow(res, outInfo, extParser);
	return 0;
}

paf::string MsgApiDb::FindSmapsGroupName(SceInt64 groupId)
{
	for (paf::map<paf::string, SceInt64>::iterator it = m_smapsGroups.begin();
	     it != m_smapsGroups.end(); ++it) {
		if (it->second == groupId)
			return it->first;
	}
	return "";
}

SceInt32 MsgApiDb::GetMessageCount(SceInt64 groupId, SceUInt64 filterFlags, const char *npCommId,
				   SceInt32 *outTotal, SceInt32 *outUnseen)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	paf::string sql;
	paf::list<paf::string> bindTexts;
	switch (groupId & GROUP_ID_KIND_MASK) {
	case GROUP_ID_OFFER_MASK:
		sql = "SELECT COUNT(*), SUM((flags & ?) = 0) FROM OfferInfo WHERE ROWID > 0";
		break;
	case GROUP_ID_INVITE_MASK:
		sql = "SELECT COUNT(*), SUM((flags & ?) = 0) FROM InviteInfo WHERE ROWID > 0";
		break;
	case GROUP_ID_LOCAL_MASK:
		sql = "SELECT COUNT(*), SUM((flags & ?) = 0) FROM LocalInfo WHERE ROWID > 0";
		break;
	case GROUP_ID_SENT_MASK:
		AssignFormat(sql, "SELECT COUNT(*), SUM((flags & ?) = 0) FROM MessageInfo"
				  " WHERE message_kind = %d", 8);
		break;
	case GROUP_ID_SMAPS_MASK:
		AssignFormat(sql, "SELECT COUNT(*), SUM((flags & ?) = 0) FROM SmapsInfo"
				  " WHERE group_name = ?");
		bindTexts.push_back(FindSmapsGroupName(groupId));
		break;
	default:
		AssignFormat(sql, "SELECT COUNT(*), SUM((flags & ?) = 0) FROM MessageInfo"
				  " WHERE local_group_id = %llu", groupId);
		break;
	}
	sql.append(BuildFilterClause(groupId, filterFlags, npCommId, &bindTexts));

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	SceInt32 index = 0;
	stmt->BindInt64(index++, MESSAGE_FLAG_SEEN);
	for (paf::list<paf::string>::iterator it = bindTexts.begin(); it != bindTexts.end(); ++it) {
		paf::string text = *it;
		stmt->BindText(index++, text.c_str(), true);
	}
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res || res->IsEnd())
		return MSG_API_ERROR_DB_CORRUPT;
	*outTotal = res->GetColumnInt(0);
	*outUnseen = res->GetColumnInt(1);
	return 0;
}

SceInt32 MsgApiDb::OpenLocalExtBlob(SceInt64 localId, IntrusivePtr<IStream> &outStream,
				    const char *columnName)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT ROWID FROM LocalExtInfo WHERE local_id = ? LIMIT 1;");
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	stmt->BindInt64(0, localId);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res)
		return MSG_API_ERROR_DB_CORRUPT;
	if (res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;

	outStream = m_db->OpenBlob("main", "LocalExtInfo", columnName, res->GetColumnInt64(0), 0, NULL);
	if (!outStream)
		return MSG_API_ERROR_DB_CORRUPT;
	return 0;
}

SceInt32 MsgApiDb::OpenAttachment(SceInt64 groupId, SceInt64 msgId, const char *partName,
				  IntrusivePtr<IStream> &outStream, SceInt32 *outFileType)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	if ((groupId & GROUP_ID_KIND_MASK) == GROUP_ID_LOCAL_MASK) {
		SceInt32 ret = OpenLocalExtBlob(msgId, outStream, "Attachment");
		if (ret == 0) {
			if (outStream->GetSize() == 0)
				return MSG_API_ERROR_NOT_FOUND;

			/* the attachment is copied out of the database first */
			IntrusivePtr<FileStream> file(new FileStream());
			if (!file->Open(FormatString("%s/localtemp.bin",
						     m_core->m_paths->GetWorkDir().c_str()).c_str(),
					FileStream::OPEN_RDWR_NEW))
				return MSG_API_ERROR_FILE_IO;
			void *buf = sce_paf_malloc(0x8000);
			if (buf == NULL)
				return MSG_API_ERROR_OUT_OF_MEMORY;
			SceInt32 readSize;
			SceInt32 writeSize = 0;
			do {
				readSize = outStream->Read(buf, 0x8000);
				if (readSize <= 0)
					break;
				writeSize = file->Write(buf, readSize);
			} while (writeSize >= 0);
			sce_paf_free(buf);
			if (readSize < 0 || writeSize < 0)
				return MSG_API_ERROR_FILE_IO;
			file->Seek(0, 0);
			outStream = file;
		}
		return ret;
	}

	paf::string path;
	for (SceUInt32 i = 0; i < 11; ++i) {
		path = m_core->m_paths->GetAttachDir().c_str() +
		       FormatString("%016llX_%016llX_%s_attach.%s", groupId, msgId, partName,
				    s_attachExts[i].ext);
		if (FileExists(path, NULL)) {
			if (outFileType != NULL)
				*outFileType = s_attachExts[i].type;
			break;
		}
		path = "";
	}
	if (path.empty())
		return MSG_API_ERROR_NOT_FOUND;

	IntrusivePtr<FileStream> file(new FileStream());
	if (!file->Open(path.c_str(), FileStream::OPEN_READ))
		return MSG_API_ERROR_NOT_FOUND;
	outStream = file;
	return 0;
}

SceInt32 MsgApiDb::HasThumbnail(SceInt64 groupId, SceInt64 msgId)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	for (SceUInt32 i = 0; i < 6; ++i) {
		paf::string path = m_core->m_paths->GetThumbnailDir().c_str() +
				   FormatString("%016llX_%016llX_thumbnail.%s", groupId, msgId,
						s_thumbExts[i]);
		if (FileExists(path, NULL))
			return 0;
	}
	return MSG_API_ERROR_NOT_FOUND;
}

SceInt32 MsgApiDb::OpenThumbnail(SceInt64 groupId, SceInt64 msgId,
				 IntrusivePtr<IStream> &outStream, SceInt32 *outFileType)
{
	(void)outFileType;
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	for (SceUInt32 i = 0; i < 6; ++i) {
		paf::string path = m_core->m_paths->GetThumbnailDir().c_str() +
				   FormatString("%016llX_%016llX_thumbnail.%s", groupId, msgId,
						s_thumbExts[i]);
		if (FileExists(path, NULL)) {
			FileStream *file = new FileStream();
			if (!file->Open(path.c_str(), FileStream::OPEN_READ)) {
				delete file;
				return MSG_API_ERROR_FILE_IO;
			}
			outStream = file;
			return 0;
		}
	}
	return MSG_API_ERROR_NOT_FOUND;
}

SceInt32 MsgApiDb::GetMessagesSpecial(SceInt64 groupId, SceUInt64 filterFlags,
				      const char *npCommId, SceInt32 limit, SceInt32 offset,
				      MsgApiCallbackData *cbData)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	paf::string sql;
	paf::list<paf::string> bindTexts;
	SceInt64 kindGroupId = 0;
	ExtRowParser extParser = NULL;
	switch (groupId & GROUP_ID_KIND_MASK) {
	case GROUP_ID_OFFER_MASK:
		kindGroupId = GROUP_ID_OFFER;
		sql = FormatString(SELECT_OFFER, kindGroupId, 7) + " WHERE O.offer_id > 0";
		extParser = ParseOfferExt;
		break;
	case GROUP_ID_INVITE_MASK:
		kindGroupId = GROUP_ID_INVITE;
		sql = FormatString(SELECT_INVITE, kindGroupId, 4) + " WHERE I.ROWID > 0";
		extParser = ParseInviteExt;
		break;
	case GROUP_ID_LOCAL_MASK:
		kindGroupId = GROUP_ID_LOCAL;
		sql = FormatString(SELECT_LOCAL, kindGroupId) + " WHERE L.local_id > 0";
		extParser = ParseLocalExt;
		break;
	case GROUP_ID_SENT_MASK:
		kindGroupId = GROUP_ID_SENT;
		sql = FormatString(SELECT_SENT, kindGroupId, 8) +
		      FormatString(" WHERE message_kind = %d", 8);
		extParser = ParseSentExt;
		break;
	case GROUP_ID_SMAPS_MASK:
		kindGroupId = groupId;
		sql = FormatString(SELECT_SMAPS, kindGroupId) + FormatString(" WHERE S.group_name = ?");
		bindTexts.push_back(FindSmapsGroupName(kindGroupId));
		extParser = ParseSmapsExt;
		break;
	default:
		break;
	}
	sql.append(BuildFilterClause(kindGroupId, filterFlags, npCommId, &bindTexts));
	sql += " LIMIT ? OFFSET ?;";

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	SceInt32 index = 0;
	for (paf::list<paf::string>::iterator it = bindTexts.begin(); it != bindTexts.end(); ++it) {
		paf::string text = *it;
		stmt->BindText(index++, text.c_str(), true);
	}
	stmt->BindInt64(index, static_cast<SceUInt32>(limit));
	stmt->BindInt64(index + 1, static_cast<SceUInt32>(offset));
	return ReadMessageRows(stmt, cbData, extParser);
}

SceInt32 MsgApiDb::FindRowIdBySentMsgId(const char *sentMsgId, SceInt64 *outRowId)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT ROWID FROM MessageInfo WHERE sent_message_id = ? LIMIT 1;");
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	stmt->BindText(0, sentMsgId, false);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res || res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;
	*outRowId = res->GetColumnInt64(0);
	return 0;
}

SceInt32 MsgApiDb::FindGroupAndFakeUidBySentMsgId(const char *sentMsgId, SceInt64 *outGroupId,
						  SceInt64 *outFakeUid)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT local_group_id, fake_uid FROM MessageInfo WHERE sent_message_id = ? LIMIT 1;");
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	stmt->BindText(0, sentMsgId, false);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res)
		return MSG_API_ERROR_DB_CORRUPT;
	if (res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;
	*outGroupId = res->GetColumnInt64(0);
	*outFakeUid = res->GetColumnInt64(1);
	return 0;
}

SceInt32 MsgApiDb::FindFakeUidByGroupAndUid(SceInt64 groupId, SceInt64 uid, SceInt64 *outFakeUid)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT fake_uid FROM MessageInfo WHERE local_group_id = ? AND uid = ? LIMIT 1;");
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	stmt->BindInt64(0, groupId);
	stmt->BindInt64(1, uid);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res)
		return MSG_API_ERROR_DB_CORRUPT;
	if (res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;
	*outFakeUid = res->GetColumnInt64(0);
	return 0;
}

SceInt32 MsgApiDb::FindInviteRowId(const char *inviteId, SceInt64 *outRowId)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT ROWID FROM InviteInfo WHERE invite_id = ? LIMIT 1;");
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	stmt->BindText(0, inviteId, false);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res)
		return MSG_API_ERROR_DB_CORRUPT;
	if (res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;
	*outRowId = res->GetColumnInt64(0);
	return 0;
}

SceInt32 MsgApiDb::GenerateUniqueFakeUid(SceUInt64 *outFakeUid)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_CORRUPT;
	QueryScope scope(this, m_db, m_core);

	*outFakeUid = (GetCurrentTick() & 0x000FFFFFFFFFFFFFULL) + 0x4000000000000000ULL;
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT COUNT(*) FROM MessageInfo WHERE fake_uid = ?;");
	if (!stmt)
		return MSG_API_ERROR_DB_CORRUPT;
	for (;;) {
		stmt->BindInt64(0, *outFakeUid);
		IntrusivePtr<SqliteResult> res = stmt->Execute();
		if (!res)
			return MSG_API_ERROR_DB_CORRUPT;
		if (res->GetColumnInt(0) == 0)
			break;
		(*outFakeUid)--;
		stmt->Reset();
	}
	return 0;
}

void MsgApiDb::ParseMessageExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info)
{
	MsgApiOfferExt &ext = info->ext.offer;
	sce_paf_strncpy(ext.titleId, res->GetColumnText(9), 9);
	paf::wstring text = Utf8ToUtf16(res->GetColumnText(10));
	sce_paf_wcsncpy(ext.titleName, text.c_str(), 128);
	sce_paf_strncpy(ext.npCommId, res->GetColumnText(11), 13);
	sce_paf_strncpy(ext.contentId, res->GetColumnText(12), 48);
	sce_paf_snprintf(ext.offerId, 70, "%llu", res->GetColumnInt64(13));
	const char *dataName = res->GetColumnText(14);
	if (dataName != NULL)
		sce_paf_strncpy(ext.dataName, dataName, 100);
	ext.voiceSeconds = res->GetColumnInt(15);
}

/* libpaf exports its substring search as sce_paf_private_strtok; np_message, which does not use
   libpaf's, has its own sce_paf_strstr */
#ifdef PSM_PROXY_BUILD
#define PLATFORMS_STRSTR	sce_paf_private_strtok
#else
#define PLATFORMS_STRSTR	sce_paf_strstr
#endif
void MsgApiDb::ParseInviteExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info)
{
	MsgApiInviteExt &ext = info->ext.invite;
	sce_paf_strncpy(ext.titleId, res->GetColumnText(9), 9);
	paf::wstring text = Utf8ToUtf16(res->GetColumnText(10));
	sce_paf_wcsncpy(ext.titleName, text.c_str(), 128);
	sce_paf_strncpy(ext.npCommId, res->GetColumnText(11), 13);
	sce_paf_strncpy(ext.contentId, res->GetColumnText(12), 48);
	ext.expiredDate = res->GetColumnInt64(13);
	sce_paf_memset(info->messageId, 0, 71);
	sce_paf_strncpy(info->messageId, res->GetColumnText(14), 70);

	const char *platform = res->GetColumnText(15);
	SceInt32 fromPlatform;
	if (sce_paf_strcasecmp(platform, "PSVITA") == 0)
		fromPlatform = PLATFORM_PSVITA;
	else if (sce_paf_strcasecmp(platform, "PS4") == 0)
		fromPlatform = PLATFORM_PS4;
	else if (sce_paf_strcasecmp(platform, "PS3") == 0)
		fromPlatform = PLATFORM_PS3;
	else
		fromPlatform = PLATFORM_NONE;
	ext.fromPlatform = fromPlatform;

	const char *platforms = res->GetColumnText(16);
	if (platforms != NULL) {
		for (SceUInt32 i = 0; i < 2; ++i) {
			if (PLATFORMS_STRSTR(platforms, s_platformFlags[i].token) != NULL)
				ext.targetPlatformFlags |= s_platformFlags[i].flag;
		}
	}
}

void MsgApiDb::ParseOfferExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info)
{
	MsgApiSmapsExt &ext = info->ext.smaps;
	sce_paf_strncpy(ext.titleId, res->GetColumnText(9), 9);
	paf::wstring text = Utf8ToUtf16(res->GetColumnText(10));
	sce_paf_wcsncpy(ext.titleName, text.c_str(), 128);
	sce_paf_strncpy(ext.npCommId, res->GetColumnText(11), 13);
	sce_paf_strncpy(ext.contentId, res->GetColumnText(12), 48);
	ext.expiredDate = res->GetColumnInt64(13);
	const char *platforms = res->GetColumnText(14);
	for (SceUInt32 i = 0; i < 2; ++i) {
		if (PLATFORMS_STRSTR(platforms, s_platformFlags[i].token) != NULL)
			ext.targetPlatformFlags |= s_platformFlags[i].flag;
	}
	sce_paf_strncpy(ext.dataName, res->GetColumnText(15), 100);
}

void MsgApiDb::ParseLocalExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info)
{
	MsgApiSimpleExt &ext = info->ext.simple;
	paf::wstring text = Utf8ToUtf16(res->GetColumnText(9));
	sce_paf_wcsncpy(ext.titleName, text.c_str(), 128);
	sce_paf_strncpy(ext.titleId, res->GetColumnText(10), 9);
	ext.bgColor = res->GetColumnInt64(11);
}

void MsgApiDb::ParseSentExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info)
{
	ParseMessageExt(res, info);
	sce_paf_memset(info->messageId, 0, 71);
	sce_paf_strncpy(info->messageId, res->GetColumnText(14), 70);
}

void MsgApiDb::ParseSmapsExt(IntrusivePtr<SqliteResult> res, MsgApiMessageInfo *info)
{
	MsgApiLocalExt &ext = info->ext.local;
	sce_paf_strncpy(ext.titleId, res->GetColumnText(9), 9);
	paf::wstring text = Utf8ToUtf16(res->GetColumnText(10));
	sce_paf_wcsncpy(ext.titleName, text.c_str(), 128);
	sce_paf_strncpy(ext.npCommId, res->GetColumnText(11), 13);
	sce_paf_strncpy(ext.contentId, res->GetColumnText(12), 48);
	ext.expiredDate = res->GetColumnInt64(13);
	text = Utf8ToUtf16(res->GetColumnText(14));
	sce_paf_wcsncpy(ext.displayName, text.c_str(), 128);
	sce_paf_strncpy(ext.avatarUrl, res->GetColumnText(15), 1024);
}

} /* namespace msg_api */
