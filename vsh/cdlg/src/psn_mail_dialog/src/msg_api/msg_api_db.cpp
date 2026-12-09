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

static const PlatformEntry s_platformFlags[2] = {
	{ ",psvita,", PLATFORM_PSVITA },
	{ ",ps4,",    PLATFORM_PS4 }
};

static const char *const s_thumbExts[6] = {
	"jpg", "gif", "png", "bmp", "tiff", "mpo"
};

static const AttachExtEntry s_attachExts[11] = {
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

static const VirtualGroupSpec s_virtualGroups[3] = {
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

static bool isNonCorruptSqliteErr(SceInt32 err)
{
	return err == 0 || (err >= 4 && err <= 9) || err == 100 || err == 101;
}

inline MsgApiDb::DbErrorGuard::~DbErrorGuard()
{
	if (!m_db)
		return;
	SceInt32 err = m_db->GetErrCode();
	if (!isNonCorruptSqliteErr(err) && m_owner != NULL) {
		m_owner->m_valid = false;
		if (m_owner->m_core != NULL && m_owner->m_core->m_ipmi != NULL)
			m_owner->m_core->m_ipmi->NotifyDbCorrupt();
	}
}

MsgApiDb::MsgApiDb()
	: m_core(NULL)
	, m_valid(false)
	, m_nextSmapsSeq(1)
{
}

MsgApiDb::~MsgApiDb()
{
	Close();
}

SceInt32 MsgApiDb::Open(MsgApiCore *core)
{
	m_core = core;
	if (!m_db)
		m_db.Reset(new SqliteDb());
	if (!m_db)
		return (SceInt32)0x8068620Fu;

	paf::string dbPath = m_core->m_paths->GetDbPath();
	paf::string corruptPath = dbPath + "-corrupt";
	if (FileExists(corruptPath, NULL))
		return MSG_API_ERROR_DB_NOT_OPEN;

	if (m_db->Open(dbPath.c_str(), SqliteDb::DB_OPEN_READONLY) != 0) {
		m_valid = false;
		if (m_core->m_ipmi != NULL)
			m_core->m_ipmi->NotifyDbCorrupt();
		return MSG_API_ERROR_DB_NOT_OPEN;
	}

	m_valid = true;
	return 0;
}

void MsgApiDb::Close()
{
	m_valid = false;
	m_db.Reset(NULL);
}

SceInt32 MsgApiDb::MapDbMessageKind(SceUInt32 dbKind)
{
	switch (dbKind) {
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
		if (dbKind >= 2000 && dbKind <= 2999)
			return 9;
		return 0;
	}
}

bool MsgApiDb::FindSmapsGroupName(SceInt64 groupId, paf::string &outName)
{
	for (paf::map<paf::string, SceInt64>::iterator it = m_smapsGroups.begin();
	     it != m_smapsGroups.end(); ++it) {
		if (it->second == groupId) {
			outName = it->first;
			return true;
		}
	}
	return false;
}

SceInt32 MsgApiDb::GetGroups(SceInt32 limit, SceUInt64 filterFlags, MsgApiCallbackData *cbData)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT G.local_group_id, update_time, group_type, group_name, member_list, "
		"uid, recv_date, unseen_count FROM GroupInfo AS G LEFT JOIN ("
		"SELECT local_group_id, uid, MAX(recv_date) AS recv_date, "
		"SUM((flags & ?) = 0) AS unseen_count FROM MessageInfo GROUP BY local_group_id"
		") AS M ON (G.local_group_id = M.local_group_id) LIMIT ?;");
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	stmt->BindInt64(0, 1);
	stmt->BindInt64(1, limit);

	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res)
		return MSG_API_ERROR_DB_NOT_OPEN;

	MsgApiGroupInfo group;
	cbData->data = &group;
	cbData->dataSize = sizeof(group);

	while (!res->IsEnd()) {
		if (res->GetColumnType(0) == 5) {
			res->Next();
			continue;
		}
		sce_paf_memset(&group, 0, sizeof(group));
		group.groupId = res->GetColumnInt64(0);
		group.updateTime = static_cast<SceUInt64>(res->GetColumnInt64(1));
		SceInt32 gt = res->GetColumnInt(2);
		if (gt == 0 || gt == 1)
			group.groupType = gt;
		else
			group.groupType = -1;

		const char *gname = res->GetColumnText(3);
		paf::string gnameUtf8(gname != NULL ? gname : "");
		paf::wstring gnameUtf16 = Utf8ToUtf16(gnameUtf8);
		sce_paf_wcsncpy(group.groupName, gnameUtf16.c_str(), 128);

		const char *memberStr = res->GetColumnText(4);
		if (memberStr != NULL) {
			size_t len = sce_paf_strlen(memberStr);
			size_t start = 0;
			SceUInt16 idx = 0;
			for (size_t i = 0; i <= len; ++i) {
				if (memberStr[i] == ',' || memberStr[i] == '\0') {
					size_t segLen = i - start;
					if (segLen > 0 && segLen <= 16 && idx < 100) {
						sce_paf_strncpy(group.members[idx], memberStr + start, segLen);
						idx++;
					}
					start = i + 1;
				}
			}
		}

		SceUInt64 latestUid = static_cast<SceUInt64>(res->GetColumnInt64(5));
		sce_paf_snprintf(group.latestMessageId, 71, "%llu", latestUid);
		group.latestRecvDate = static_cast<SceUInt64>(res->GetColumnInt64(6));
		group.unseenCount = res->GetColumnInt(7);

		cbData->count++;
		m_core->InvokeCallback(cbData);
		res->Next();
	}

	/* Virtual groups: Invite, Offer, Local */
	for (int i = 0; i < 3; ++i) {
		const VirtualGroupSpec &spec = s_virtualGroups[i];
		paf::string sql(spec.sql);
		if (filterFlags != 0) {
			bool hasWhere = false;
			if (filterFlags & 2) {
				sql += FormatString(" WHERE ((flags & %d) == 0) ", 4).c_str();
				hasWhere = true;
			}
			if (filterFlags & 1) {
				SceUInt64 now = GetCurrentTick();
				const char *kw = hasWhere ? "AND" : "WHERE";
				if (spec.groupId == GROUP_ID_OFFER) {
					sql += FormatString(" %s (expired_date = 0 OR expired_date >= %llu) ", kw, now).c_str();
					hasWhere = true;
				} else if (spec.groupId == GROUP_ID_INVITE) {
					sql += FormatString(" %s (expired_date = 0 OR expired_date >= %llu) AND (flags & %d) = 0 ",
							    kw, now, 8).c_str();
					hasWhere = true;
				}
			}
			if (filterFlags & 4) {
				const char *kw = hasWhere ? "AND" : "WHERE";
				sql += FormatString(" %s (states & %u) <> %u", kw, 0xFFFFu, 0u).c_str();
			}
		}

		IntrusivePtr<SqliteStmt> vstmt = m_db->Prepare(sql.c_str());
		if (!vstmt)
			continue;
		vstmt->BindInt64(0, 1);
		IntrusivePtr<SqliteResult> vres = vstmt->Execute();
		if (!vres || vres->IsEnd())
			continue;

		SceInt32 rowCount = vres->GetColumnInt(0);
		if (rowCount > 0) {
			MsgApiGroupInfo vgroup;
			sce_paf_memset(&vgroup, 0, sizeof(vgroup));
			vgroup.groupId = spec.groupId;
			vgroup.groupType = spec.groupType;
			sce_paf_wcsncpy(vgroup.groupName, spec.name, 128);
			if (spec.groupId == GROUP_ID_INVITE) {
				const char *invId = vres->GetColumnText(1);
				sce_paf_snprintf(vgroup.latestMessageId, 71, "%s",
						 invId != NULL ? invId : "");
			} else {
				SceUInt64 latestId = static_cast<SceUInt64>(vres->GetColumnInt64(1));
				sce_paf_snprintf(vgroup.latestMessageId, 71, "%llu", latestId);
			}
			vgroup.latestRecvDate = static_cast<SceUInt64>(vres->GetColumnInt64(2));
			vgroup.updateTime = vgroup.latestRecvDate;
			vgroup.unseenCount = vres->GetColumnInt(3);

			cbData->data = &vgroup;
			cbData->dataSize = sizeof(vgroup);
			cbData->count++;
			m_core->InvokeCallback(cbData);
		}
	}

	/* SmapsInfo dynamic virtual groups */
	IntrusivePtr<SqliteStmt> sstmt = m_db->Prepare(
		"SELECT COUNT(*), smaps_id, MAX(recv_date), SUM((flags & ?) = 0), group_name "
		"FROM SmapsInfo GROUP BY group_name;");
	if (sstmt) {
		sstmt->BindInt64(0, 1);
		IntrusivePtr<SqliteResult> sres = sstmt->Execute();
		while (sres && !sres->IsEnd()) {
			SceInt32 cnt = sres->GetColumnInt(0);
			if (cnt > 0) {
				const char *gname = sres->GetColumnText(4);
				paf::string key(gname != NULL ? gname : "");
				SceInt64 gid;
				paf::map<paf::string, SceInt64>::iterator it = m_smapsGroups.find(key);
				if (it != m_smapsGroups.end()) {
					gid = it->second;
				} else {
					gid = GROUP_ID_SMAPS_MASK | m_nextSmapsSeq++;
					m_smapsGroups[key] = gid;
				}

				MsgApiGroupInfo sgroup;
				sce_paf_memset(&sgroup, 0, sizeof(sgroup));
				sgroup.groupId = gid;
				sgroup.groupType = 259;
				paf::wstring wname = Utf8ToUtf16(key);
				sce_paf_wcsncpy(sgroup.groupName, wname.c_str(), 128);
				SceUInt64 sid = static_cast<SceUInt64>(sres->GetColumnInt64(1));
				sce_paf_snprintf(sgroup.latestMessageId, 71, "%llu", sid);
				sgroup.latestRecvDate = static_cast<SceUInt64>(sres->GetColumnInt64(2));
				sgroup.updateTime = sgroup.latestRecvDate;
				sgroup.unseenCount = sres->GetColumnInt(3);

				cbData->data = &sgroup;
				cbData->dataSize = sizeof(sgroup);
				cbData->count++;
				m_core->InvokeCallback(cbData);
			}
			sres->Next();
		}
	}

	return 0;
}

SceInt32 MsgApiDb::ReadMessageRows(IntrusivePtr<SqliteStmt> &stmt, MsgApiCallbackData *cbData,
				   ExtRowParser extParser)
{
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res)
		return MSG_API_ERROR_DB_NOT_OPEN;

	MsgApiMessageInfo msg;
	cbData->data = &msg;
	cbData->dataSize = sizeof(msg);

	while (!res->IsEnd()) {
		sce_paf_memset(&msg, 0, sizeof(msg));
		SceUInt64 uid = static_cast<SceUInt64>(res->GetColumnInt64(0));
		sce_paf_snprintf(msg.messageId, 71, "%llu", uid);
		msg.groupId = res->GetColumnInt64(1);

		const char *onlineId = res->GetColumnText(2);
		if (onlineId != NULL)
			sce_paf_strncpy(reinterpret_cast<char *>(msg.fromOnlineId.data), onlineId, 16);

		msg.messageKind = MapDbMessageKind(static_cast<SceUInt32>(res->GetColumnInt(3)));
		msg.flags = static_cast<SceUInt64>(res->GetColumnInt(4));
		msg.recvDate = static_cast<SceUInt64>(res->GetColumnInt64(5));
		msg.states = res->GetColumnInt64(6);

		const char *bodyStr = res->GetColumnText(8);
		paf::string bodyUtf8(bodyStr != NULL ? bodyStr : "");
		paf::wstring bodyUtf16 = Utf8ToUtf16(bodyUtf8);
		sce_paf_wcsncpy(msg.body, bodyUtf16.c_str(), 512);

		const char *subjStr = res->GetColumnText(7);
		paf::string subjUtf8(subjStr != NULL ? subjStr : "");
		paf::wstring subjUtf16 = Utf8ToUtf16(subjUtf8);
		sce_paf_wcsncpy(msg.subject, subjUtf16.c_str(), 128);

		if (extParser != NULL)
			extParser(res, &msg);

		cbData->count++;
		m_core->InvokeCallback(cbData);
		res->Next();
	}

	return 0;
}

paf::string MsgApiDb::BuildFilterWhereClause(SceInt64 groupId, SceInt32 filterFlags,
					     SceUInt32 stateMask, const char *npCommId,
					     paf::string *outBindCommId)
{
	paf::list<paf::string> clauses;
	SceInt64 kindMask = groupId & GROUP_ID_KIND_MASK;

	if (filterFlags & 1) {
		SceUInt64 now = GetCurrentTick();
		if (kindMask == GROUP_ID_OFFER_MASK) {
			clauses.push_back(FormatString(" AND (expired_date = 0 OR expired_date >= %llu)", now));
		} else if (kindMask == GROUP_ID_INVITE_MASK) {
			clauses.push_back(FormatString(
				" AND (expired_date = 0 OR expired_date >= %llu) AND (flags & %d) = 0",
				now, 8));
		} else if (kindMask != GROUP_ID_SMAPS_MASK) {
			npCommId = NULL;
		}
	}

	if (filterFlags & 2) {
		clauses.push_back(FormatString(" AND (flags & %d) = 0", 4));
	}

	if (outBindCommId != NULL && npCommId != NULL && sce_paf_strlen(npCommId) != 0) {
		clauses.push_back(paf::string(" AND np_comm_id = ?"));
		*outBindCommId = npCommId;
	}

	if (filterFlags & 8) {
		clauses.push_back(paf::string(" AND available_platforms LIKE '%,psvita,%'"));
	}

	if (filterFlags & 4) {
		clauses.push_back(FormatString(" AND (states & %u) <> %u", stateMask, 0u));
	}

	paf::string clause;
	for (paf::list<paf::string>::iterator it = clauses.begin(); it != clauses.end(); ++it)
		clause += it->c_str();
	clause += " ORDER BY recv_date DESC";
	return clause;
}

SceInt32 MsgApiDb::GetMessagesRegular(SceInt64 groupId, SceInt32 offset, SceInt32 limit,
				      SceInt32 filterFlags, SceUInt32 stateMask,
				      MsgApiCallbackData *cbData)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	paf::string sql(
		"SELECT M.uid, M.local_group_id, online_id, message_kind, flags, recv_date, "
		"states, subject, message , np_title_id, np_title_name, np_comm_id, content_id, "
		"M.fake_uid, M.sent_message_id, E.voice_seconds FROM MessageInfo AS M "
		"LEFT OUTER JOIN MessageExtInfo AS E ON (M.uid = E.uid AND M.local_group_id = E.local_group_id) "
		"WHERE M.local_group_id = ?");
	sql += BuildFilterWhereClause(groupId, filterFlags, stateMask, NULL, NULL).c_str();
	sql += " LIMIT ? OFFSET ?;";

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	stmt->BindInt64(0, groupId);
	stmt->BindInt64(1, limit);
	stmt->BindInt64(2, offset);

	return ReadMessageRows(stmt, cbData, ParseOfferExt);
}

SceInt32 MsgApiDb::GetMessagesSpecial(SceInt64 groupId, SceInt32 offset, SceInt32 limit,
				      SceInt32 filterFlags, SceUInt32 stateMask,
				      const char *npCommId, MsgApiCallbackData *cbData)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	paf::string sql;
	paf::string smapsName;
	ExtRowParser extParser = ParseOfferExt;
	SceInt64 kindMask = groupId & GROUP_ID_KIND_MASK;

	if (kindMask == GROUP_ID_OFFER_MASK) {
		sql = FormatString(
			"SELECT O.offer_id, %lld, online_id, %d, flags, recv_date, states, subject, "
			"message, np_title_id, np_title_name, np_comm_id, content_id, expired_date, "
			"available_platforms, O.sent_message_id FROM OfferInfo AS O LEFT JOIN "
			"OfferExtInfo AS E ON (O.offer_id = E.offer_id)",
			groupId, 7);
		sql += " WHERE O.offer_id > 0";
		extParser = ParseSmapsExt;
	} else if (kindMask == GROUP_ID_INVITE_MASK) {
		sql = FormatString(
			"SELECT I.ROWID, %lld, online_id, %d, flags, recv_date, states, '', message, "
			"np_title_id, np_title_name, np_comm_id, content_id, expired_date, I.invite_id, "
			"sender_platform, available_platforms FROM InviteInfo AS I LEFT JOIN "
			"InviteExtInfo AS E ON (I.invite_id = E.invite_id)",
			groupId, 4);
		sql += " WHERE I.ROWID > 0";
		extParser = ParseInviteExt;
	} else if (kindMask == GROUP_ID_LOCAL_MASK) {
		sql = FormatString(
			"SELECT L.local_id, %lld, '', message_kind, flags, recv_date, 0, subject, "
			"message, display_name, title_id, bg_color FROM LocalInfo AS L LEFT JOIN "
			"LocalExtInfo AS E ON (L.local_id = E.local_id)",
			groupId);
		sql += " WHERE L.local_id > 0";
		extParser = ParseSimpleExt;
	} else if (kindMask == GROUP_ID_SENT_MASK) {
		sql = FormatString(
			"SELECT M.ROWID, %lld, online_id, %d, flags, recv_date, states, subject, "
			"message , np_title_id, np_title_name, np_comm_id, content_id, M.fake_uid, "
			"M.sent_message_id, 0 FROM MessageInfo AS M LEFT OUTER JOIN MessageExtInfo AS E "
			"ON (M.uid = E.uid AND M.local_group_id = E.local_group_id)",
			groupId, 8);
		sql += FormatString(" WHERE message_kind = %d", 8).c_str();
		extParser = ParseSentExt;
	} else if (kindMask == GROUP_ID_SMAPS_MASK) {
		if (!FindSmapsGroupName(groupId, smapsName))
			return MSG_API_ERROR_NOT_FOUND;
		sql = FormatString(
			"SELECT S.smaps_id, %lld, '', message_kind, flags, recv_date, states, subject, "
			"message , np_title_id, np_title_name, np_comm_id, content_id, expired_date, "
			"display_name, avatar_url FROM SmapsInfo AS S LEFT OUTER JOIN SmapsExtInfo AS E "
			"ON (S.smaps_id = E.smaps_id)",
			groupId);
		sql += " WHERE S.group_name = ?";
		extParser = ParseLocalExt;
	} else {
		return GetMessagesRegular(groupId, offset, limit, filterFlags, stateMask, cbData);
	}

	paf::string bindCommId;
	sql += BuildFilterWhereClause(groupId, filterFlags, stateMask, npCommId, &bindCommId).c_str();
	sql += " LIMIT ? OFFSET ?;";

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	SceInt32 bindIdx = 0;
	if (!smapsName.empty())
		stmt->BindText(bindIdx++, smapsName.c_str(), true);
	if (!bindCommId.empty())
		stmt->BindText(bindIdx++, bindCommId.c_str(), true);
	stmt->BindInt64(bindIdx++, limit);
	stmt->BindInt64(bindIdx++, offset);

	return ReadMessageRows(stmt, cbData, extParser);
}

SceInt32 MsgApiDb::GetMessageById(SceInt64 groupId, SceInt64 msgId, MsgApiMessageInfo *outInfo)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;
	if (outInfo == NULL)
		return MSG_API_ERROR_INVALID_ARGUMENT;

	DbErrorGuard guard(this, m_db);

	paf::string sql;
	ExtRowParser extParser = ParseOfferExt;
	SceInt64 kindMask = groupId & GROUP_ID_KIND_MASK;

	if (kindMask == GROUP_ID_OFFER_MASK) {
		sql = FormatString(
			"SELECT O.offer_id, %lld, online_id, %d, flags, recv_date, states, subject, "
			"message, np_title_id, np_title_name, np_comm_id, content_id, expired_date, "
			"available_platforms, O.sent_message_id FROM OfferInfo AS O LEFT JOIN "
			"OfferExtInfo AS E ON (O.offer_id = E.offer_id)",
			groupId, 7);
		sql += " WHERE O.offer_id = ?";
		extParser = ParseSmapsExt;
	} else if (kindMask == GROUP_ID_INVITE_MASK) {
		sql = FormatString(
			"SELECT I.ROWID, %lld, online_id, %d, flags, recv_date, states, '', message, "
			"np_title_id, np_title_name, np_comm_id, content_id, expired_date, I.invite_id, "
			"sender_platform, available_platforms FROM InviteInfo AS I LEFT JOIN "
			"InviteExtInfo AS E ON (I.invite_id = E.invite_id)",
			groupId, 4);
		sql += " WHERE I.ROWID = ?";
		extParser = ParseInviteExt;
	} else if (kindMask == GROUP_ID_LOCAL_MASK) {
		sql = FormatString(
			"SELECT L.local_id, %lld, '', message_kind, flags, recv_date, 0, subject, "
			"message, display_name, title_id, bg_color FROM LocalInfo AS L LEFT JOIN "
			"LocalExtInfo AS E ON (L.local_id = E.local_id)",
			groupId);
		sql += " WHERE L.local_id = ?";
		extParser = ParseSimpleExt;
	} else if (kindMask == GROUP_ID_SENT_MASK) {
		sql = FormatString(
			"SELECT M.ROWID, %lld, online_id, %d, flags, recv_date, states, subject, "
			"message , np_title_id, np_title_name, np_comm_id, content_id, M.fake_uid, "
			"M.sent_message_id, 0 FROM MessageInfo AS M LEFT OUTER JOIN MessageExtInfo AS E "
			"ON (M.uid = E.uid AND M.local_group_id = E.local_group_id)",
			groupId, 8);
		sql += FormatString(" WHERE message_kind = %d AND M.ROWID = ?", 8).c_str();
		extParser = ParseSentExt;
	} else if (kindMask == GROUP_ID_SMAPS_MASK) {
		sql = FormatString(
			"SELECT S.smaps_id, %lld, '', message_kind, flags, recv_date, states, subject, "
			"message , np_title_id, np_title_name, np_comm_id, content_id, expired_date, "
			"display_name, avatar_url FROM SmapsInfo AS S LEFT OUTER JOIN SmapsExtInfo AS E "
			"ON (S.smaps_id = E.smaps_id)",
			groupId);
		sql += " WHERE S.smaps_id = ?";
		extParser = ParseLocalExt;
	} else {
		sql = FormatString(
			"SELECT M.uid, M.local_group_id, online_id, message_kind, flags, recv_date, "
			"states, subject, message , np_title_id, np_title_name, np_comm_id, content_id, "
			"M.fake_uid, M.sent_message_id, E.voice_seconds FROM MessageInfo AS M "
			"LEFT OUTER JOIN MessageExtInfo AS E ON (M.uid = E.uid AND M.local_group_id = E.local_group_id) "
			"WHERE M.local_group_id = %lld AND M.uid = ?",
			groupId);
		extParser = ParseOfferExt;
	}

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	stmt->BindInt64(0, msgId);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res)
		return MSG_API_ERROR_DB_NOT_OPEN;
	if (res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;

	sce_paf_memset(outInfo, 0, sizeof(*outInfo));
	SceUInt64 uid = static_cast<SceUInt64>(res->GetColumnInt64(0));
	sce_paf_snprintf(outInfo->messageId, 71, "%llu", uid);
	outInfo->groupId = res->GetColumnInt64(1);

	const char *onlineId = res->GetColumnText(2);
	if (onlineId != NULL)
		sce_paf_strncpy(reinterpret_cast<char *>(outInfo->fromOnlineId.data), onlineId, 16);

	outInfo->messageKind = MapDbMessageKind(static_cast<SceUInt32>(res->GetColumnInt(3)));
	outInfo->flags = static_cast<SceUInt64>(res->GetColumnInt(4));
	outInfo->recvDate = static_cast<SceUInt64>(res->GetColumnInt64(5));
	outInfo->states = res->GetColumnInt64(6);

	const char *bodyStr = res->GetColumnText(8);
	paf::string bodyUtf8(bodyStr != NULL ? bodyStr : "");
	paf::wstring bodyUtf16 = Utf8ToUtf16(bodyUtf8);
	sce_paf_wcsncpy(outInfo->body, bodyUtf16.c_str(), 512);

	const char *subjStr = res->GetColumnText(7);
	paf::string subjUtf8(subjStr != NULL ? subjStr : "");
	paf::wstring subjUtf16 = Utf8ToUtf16(subjUtf8);
	sce_paf_wcsncpy(outInfo->subject, subjUtf16.c_str(), 128);

	if (extParser != NULL)
		extParser(res, outInfo);

	return 0;
}

SceInt32 MsgApiDb::GetMessageCount(SceInt64 groupId, SceInt32 filterFlags, SceUInt32 stateMask,
				   const char *npCommId, SceInt32 *outTotal, SceInt32 *outUnseen)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	paf::string sql;
	paf::string smapsName;
	SceInt64 kindMask = groupId & GROUP_ID_KIND_MASK;

	if (kindMask == GROUP_ID_OFFER_MASK) {
		sql = "SELECT COUNT(*), SUM((flags & ?) = 0) FROM OfferInfo WHERE ROWID > 0";
	} else if (kindMask == GROUP_ID_INVITE_MASK) {
		sql = "SELECT COUNT(*), SUM((flags & ?) = 0) FROM InviteInfo WHERE ROWID > 0";
	} else if (kindMask == GROUP_ID_LOCAL_MASK) {
		sql = "SELECT COUNT(*), SUM((flags & ?) = 0) FROM LocalInfo WHERE ROWID > 0";
	} else if (kindMask == GROUP_ID_SENT_MASK) {
		sql = FormatString("SELECT COUNT(*), SUM((flags & ?) = 0) FROM MessageInfo WHERE message_kind = %d", 8);
	} else if (kindMask == GROUP_ID_SMAPS_MASK) {
		if (!FindSmapsGroupName(groupId, smapsName))
			return MSG_API_ERROR_NOT_FOUND;
		sql = "SELECT COUNT(*), SUM((flags & ?) = 0) FROM SmapsInfo WHERE group_name = ?";
	} else {
		sql = FormatString("SELECT COUNT(*), SUM((flags & ?) = 0) FROM MessageInfo WHERE local_group_id = %llu",
				   static_cast<SceUInt64>(groupId));
	}

	paf::string bindCommId;
	sql += BuildFilterWhereClause(groupId, filterFlags, stateMask, npCommId, &bindCommId).c_str();

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	SceInt32 bindIdx = 0;
	stmt->BindInt64(bindIdx++, 1);
	if (!smapsName.empty())
		stmt->BindText(bindIdx++, smapsName.c_str(), true);
	if (!bindCommId.empty())
		stmt->BindText(bindIdx++, bindCommId.c_str(), true);

	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res || res->IsEnd())
		return MSG_API_ERROR_DB_NOT_OPEN;

	if (outTotal != NULL)
		*outTotal = res->GetColumnInt(0);
	if (outUnseen != NULL)
		*outUnseen = res->GetColumnInt(1);
	return 0;
}

SceInt32 MsgApiDb::OpenLocalExtBlob(SceInt64 localId, IntrusivePtr<IStream> &outStream)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT ROWID FROM LocalExtInfo WHERE local_id = ? LIMIT 1;");
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	stmt->BindInt64(0, localId);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res || res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;

	SceInt64 rowId = res->GetColumnInt64(0);
	IntrusivePtr<SqliteBlobStream> blob = m_db->OpenBlob("main", "LocalExtInfo", "Attachment",
							     rowId, 0, NULL);
	if (!blob)
		return MSG_API_ERROR_NOT_FOUND;

	paf::string tempPath = FormatString("%s/localtemp.bin",
					    m_core->m_paths->GetWorkDir().c_str());
	IntrusivePtr<FileStream> fstream(new FileStream());
	if (!fstream || !fstream->Open(tempPath.c_str(), FileStream::OPEN_RDWR_NEW))
		return (SceInt32)0x8068620Du;

	SceInt32 blobSize = blob->GetSize();
	if (blobSize > 0) {
		void *buf = Alloc(static_cast<SceSize>(blobSize));
		if (buf == NULL)
			return (SceInt32)0x8068620Fu;
		SceInt32 nread = blob->Read(buf, static_cast<SceSize>(blobSize));
		if (nread > 0)
			fstream->Write(buf, static_cast<SceSize>(nread));
		Free(buf);
	}
	fstream->Seek(0, 0);
	outStream = fstream;
	return 0;
}

SceInt32 MsgApiDb::OpenAttachment(SceInt64 groupId, SceInt64 msgId, const char *partName,
				  IntrusivePtr<IStream> &outStream, SceInt32 *outAttachType)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	if ((groupId & GROUP_ID_KIND_MASK) == GROUP_ID_LOCAL_MASK)
		return OpenLocalExtBlob(msgId, outStream);

	paf::string attachDir = m_core->m_paths->GetAttachDir();
	for (int i = 0; i < 11; ++i) {
		paf::string filePath = attachDir + FormatString(
			"%016llX_%016llX_%s_attach.%s",
			static_cast<SceUInt64>(groupId),
			static_cast<SceUInt64>(msgId),
			partName != NULL ? partName : "",
			s_attachExts[i].ext);
		if (FileExists(filePath, NULL)) {
			IntrusivePtr<FileStream> fs(new FileStream());
			if (!fs || !fs->Open(filePath.c_str(), FileStream::OPEN_READ))
				return (SceInt32)0x8068620Du;
			outStream = fs;
			if (outAttachType != NULL)
				*outAttachType = s_attachExts[i].type;
			return 0;
		}
	}

	return MSG_API_ERROR_NOT_FOUND;
}

bool MsgApiDb::HasThumbnail(SceInt64 groupId, SceInt64 msgId)
{
	if (!m_valid || !m_db)
		return false;

	DbErrorGuard guard(this, m_db);

	paf::string thumbDir = m_core->m_paths->GetThumbnailDir();
	for (int i = 0; i < 6; ++i) {
		paf::string filePath = thumbDir + FormatString(
			"%016llX_%016llX_thumbnail.%s",
			static_cast<SceUInt64>(groupId),
			static_cast<SceUInt64>(msgId),
			s_thumbExts[i]);
		if (FileExists(filePath, NULL))
			return true;
	}
	return false;
}

SceInt32 MsgApiDb::OpenThumbnail(SceInt64 groupId, SceInt64 msgId,
				 IntrusivePtr<IStream> &outStream)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	paf::string thumbDir = m_core->m_paths->GetThumbnailDir();
	for (int i = 0; i < 6; ++i) {
		paf::string filePath = thumbDir + FormatString(
			"%016llX_%016llX_thumbnail.%s",
			static_cast<SceUInt64>(groupId),
			static_cast<SceUInt64>(msgId),
			s_thumbExts[i]);
		if (FileExists(filePath, NULL)) {
			IntrusivePtr<FileStream> fs(new FileStream());
			if (!fs || !fs->Open(filePath.c_str(), FileStream::OPEN_READ))
				return (SceInt32)0x8068620Du;
			outStream = fs;
			return 0;
		}
	}
	return MSG_API_ERROR_NOT_FOUND;
}

SceInt32 MsgApiDb::FindRowIdBySentMsgId(const char *sentMsgId, SceInt64 *outRowId)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT ROWID FROM MessageInfo WHERE sent_message_id = ? LIMIT 1;");
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	stmt->BindText(0, sentMsgId, false);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res || res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;

	if (outRowId != NULL)
		*outRowId = res->GetColumnInt64(0);
	return 0;
}

SceInt32 MsgApiDb::FindGroupAndFakeUidBySentMsgId(const char *sentMsgId, SceInt64 *outGroupId,
						  SceInt64 *outFakeUid)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT local_group_id, fake_uid FROM MessageInfo WHERE sent_message_id = ? LIMIT 1;");
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	stmt->BindText(0, sentMsgId, false);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res || res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;

	if (outGroupId != NULL)
		*outGroupId = res->GetColumnInt64(0);
	if (outFakeUid != NULL)
		*outFakeUid = res->GetColumnInt64(1);
	return 0;
}

SceInt32 MsgApiDb::FindFakeUidByGroupAndUid(SceInt64 groupId, SceInt64 uid, SceInt64 *outFakeUid)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT fake_uid FROM MessageInfo WHERE local_group_id = ? AND uid = ? LIMIT 1;");
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	stmt->BindInt64(0, groupId);
	stmt->BindInt64(1, uid);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res || res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;

	if (outFakeUid != NULL)
		*outFakeUid = res->GetColumnInt64(0);
	return 0;
}

SceInt32 MsgApiDb::FindInviteRowId(const char *inviteId, SceInt64 *outRowId)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT ROWID FROM InviteInfo WHERE invite_id = ? LIMIT 1;");
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	stmt->BindText(0, inviteId, false);
	IntrusivePtr<SqliteResult> res = stmt->Execute();
	if (!res || res->IsEnd())
		return MSG_API_ERROR_NOT_FOUND;

	if (outRowId != NULL)
		*outRowId = res->GetColumnInt64(0);
	return 0;
}

SceInt32 MsgApiDb::GenerateUniqueFakeUid(SceInt64 *ioFakeUid)
{
	if (!m_valid || !m_db)
		return MSG_API_ERROR_DB_NOT_OPEN;

	DbErrorGuard guard(this, m_db);

	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT COUNT(*) FROM MessageInfo WHERE fake_uid = ?;");
	if (!stmt)
		return MSG_API_ERROR_DB_NOT_OPEN;

	for (;;) {
		stmt->Reset();
		stmt->BindInt64(0, *ioFakeUid);
		IntrusivePtr<SqliteResult> res = stmt->Execute();
		if (!res || res->IsEnd())
			break;
		if (res->GetColumnInt(0) == 0)
			return 0;
		(*ioFakeUid)++;
	}
	return 0;
}

void MsgApiDb::ParseOfferExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info)
{
	const char *titleId = res->GetColumnText(9);
	if (titleId != NULL)
		sce_paf_strncpy(info->ext.offer.titleId, titleId, 9);

	const char *titleName = res->GetColumnText(10);
	paf::string tnUtf8(titleName != NULL ? titleName : "");
	paf::wstring tnUtf16 = Utf8ToUtf16(tnUtf8);
	sce_paf_wcsncpy(info->ext.offer.titleName, tnUtf16.c_str(), 128);

	const char *commId = res->GetColumnText(11);
	if (commId != NULL)
		sce_paf_strncpy(info->ext.offer.npCommId, commId, 13);

	const char *contentId = res->GetColumnText(12);
	if (contentId != NULL)
		sce_paf_strncpy(info->ext.offer.contentId, contentId, 48);

	SceUInt64 fakeUid = static_cast<SceUInt64>(res->GetColumnInt64(13));
	sce_paf_snprintf(info->ext.offer.offerId, 70, "%llu", fakeUid);

	const char *sentId = res->GetColumnText(14);
	if (sentId != NULL)
		sce_paf_strncpy(info->ext.offer.dataName, sentId, 100);

	info->ext.offer.gameDataType = res->GetColumnInt(15);
}

#ifdef PSM_PROXY_BUILD
static bool ContainsSubstring(const char *haystack, const char *needle)
{
	SceSize needleLen = sce_paf_strlen(needle);
	if (needleLen == 0)
		return true;
	for (const char *p = haystack; *p != '\0'; ++p) {
		if (*p == *needle && sce_paf_strncmp(p, needle, needleLen) == 0)
			return true;
	}
	return false;
}
#endif

void MsgApiDb::ParseInviteExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info)
{
	const char *titleId = res->GetColumnText(9);
	if (titleId != NULL)
		sce_paf_strncpy(info->ext.invite.titleId, titleId, 9);

	const char *titleName = res->GetColumnText(10);
	paf::string tnUtf8(titleName != NULL ? titleName : "");
	paf::wstring tnUtf16 = Utf8ToUtf16(tnUtf8);
	sce_paf_wcsncpy(info->ext.invite.titleName, tnUtf16.c_str(), 128);

	const char *commId = res->GetColumnText(11);
	if (commId != NULL)
		sce_paf_strncpy(info->ext.invite.npCommId, commId, 13);

	const char *contentId = res->GetColumnText(12);
	if (contentId != NULL)
		sce_paf_strncpy(info->ext.invite.contentId, contentId, 48);

	info->ext.invite.expiredDate = static_cast<SceUInt64>(res->GetColumnInt64(13));

	sce_paf_memset(info->messageId, 0, 71);
	const char *inviteId = res->GetColumnText(14);
	if (inviteId != NULL)
		sce_paf_strncpy(info->messageId, inviteId, 70);

	const char *senderPlat = res->GetColumnText(15);
	SceInt32 platFlag = PLATFORM_NONE;
	if (senderPlat != NULL) {
		if (sce_paf_strcasecmp(senderPlat, "PSVITA") == 0)
			platFlag = PLATFORM_PSVITA;
		else if (sce_paf_strcasecmp(senderPlat, "PS4") == 0)
			platFlag = PLATFORM_PS4;
		else if (sce_paf_strcasecmp(senderPlat, "PS3") == 0)
			platFlag = PLATFORM_PS3;
	}
	info->ext.invite.fromPlatform = platFlag;

	const char *availPlats = res->GetColumnText(16);
	if (availPlats != NULL) {
		for (int i = 0; i < 2; ++i) {
#ifdef PSM_PROXY_BUILD
			if (ContainsSubstring(availPlats, s_platformFlags[i].token))
#else
			if (sce_paf_strstr(availPlats, s_platformFlags[i].token) != NULL)
#endif
				info->ext.invite.targetPlatformFlags |= s_platformFlags[i].flag;
		}
	}
}

void MsgApiDb::ParseSmapsExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info)
{
	const char *titleId = res->GetColumnText(9);
	if (titleId != NULL)
		sce_paf_strncpy(info->ext.smaps.titleId, titleId, 9);

	const char *titleName = res->GetColumnText(10);
	paf::string tnUtf8(titleName != NULL ? titleName : "");
	paf::wstring tnUtf16 = Utf8ToUtf16(tnUtf8);
	sce_paf_wcsncpy(info->ext.smaps.titleName, tnUtf16.c_str(), 128);

	const char *commId = res->GetColumnText(11);
	if (commId != NULL)
		sce_paf_strncpy(info->ext.smaps.npCommId, commId, 13);

	const char *contentId = res->GetColumnText(12);
	if (contentId != NULL)
		sce_paf_strncpy(info->ext.smaps.contentId, contentId, 48);

	info->ext.smaps.expiredDate = static_cast<SceUInt64>(res->GetColumnInt64(13));

	const char *availPlats = res->GetColumnText(14);
	if (availPlats != NULL) {
		for (int i = 0; i < 2; ++i) {
#ifdef PSM_PROXY_BUILD
			if (ContainsSubstring(availPlats, s_platformFlags[i].token))
#else
			if (sce_paf_strstr(availPlats, s_platformFlags[i].token) != NULL)
#endif
				info->ext.smaps.targetPlatformFlags |= s_platformFlags[i].flag;
		}
	}

	const char *sentId = res->GetColumnText(15);
	if (sentId != NULL)
		sce_paf_strncpy(info->ext.smaps.dataName, sentId, 100);
}

void MsgApiDb::ParseSimpleExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info)
{
	const char *displayName = res->GetColumnText(9);
	paf::string dnUtf8(displayName != NULL ? displayName : "");
	paf::wstring dnUtf16 = Utf8ToUtf16(dnUtf8);
	sce_paf_wcsncpy(info->ext.simple.titleName, dnUtf16.c_str(), 128);

	const char *titleId = res->GetColumnText(10);
	if (titleId != NULL)
		sce_paf_strncpy(info->ext.simple.titleId, titleId, 9);

	info->ext.simple.extraValue = static_cast<SceUInt64>(res->GetColumnInt64(11));
}

void MsgApiDb::ParseSentExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info)
{
	IntrusivePtr<SqliteResult> resCopy(res);
	ParseOfferExt(resCopy, info);
	sce_paf_memset(info->messageId, 0, 71);
	const char *sentId = res->GetColumnText(14);
	if (sentId != NULL)
		sce_paf_strncpy(info->messageId, sentId, 70);
}

void MsgApiDb::ParseLocalExt(IntrusivePtr<SqliteResult> &res, MsgApiMessageInfo *info)
{
	const char *titleId = res->GetColumnText(9);
	if (titleId != NULL)
		sce_paf_strncpy(info->ext.local.titleId, titleId, 9);

	const char *titleName = res->GetColumnText(10);
	paf::string tnUtf8(titleName != NULL ? titleName : "");
	paf::wstring tnUtf16;
	tnUtf16 = Utf8ToUtf16(tnUtf8);
	sce_paf_wcsncpy(info->ext.local.titleName, tnUtf16.c_str(), 128);

	const char *commId = res->GetColumnText(11);
	if (commId != NULL)
		sce_paf_strncpy(info->ext.local.npCommId, commId, 13);

	const char *contentId = res->GetColumnText(12);
	if (contentId != NULL)
		sce_paf_strncpy(info->ext.local.contentId, contentId, 48);

	info->ext.local.expiredDate = static_cast<SceUInt64>(res->GetColumnInt64(13));

	const char *displayName = res->GetColumnText(14);
	paf::string dnUtf8(displayName != NULL ? displayName : "");
	paf::wstring dnUtf16 = Utf8ToUtf16(dnUtf8);
	sce_paf_wcsncpy(info->ext.local.urlTitle, dnUtf16.c_str(), 128);

	const char *avatarUrl = res->GetColumnText(15);
	if (avatarUrl != NULL)
		sce_paf_strncpy(info->ext.local.url, avatarUrl, 1024);
}

} /* namespace msg_api */
