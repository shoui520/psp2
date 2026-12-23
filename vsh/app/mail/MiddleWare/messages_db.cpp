/* The database of a user's messages. */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_common.h>
#include <kernel/processmgr.h>
#include <sqlite3.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include "directory_util.h"
#include "event_manager.h"
#include "messages_db.h"
#include "messages_db_guard.h"
#include "mw_util.h"
#include "received_attachment.h"
#include "user_session.h"
#include "user_storage.h"

namespace msgmw {

/* the users of a group by their online IDs in lower case */
typedef paf::map<paf::string, paf::string> MemberMap;

MessagesDb::MessagesDb(UserSession *session) : m_session(session), m_opened(false)
{
	m_mutex.Create("SceMsgMwMessagesDB");
}

MessagesDb::~MessagesDb()
{
}

int MessagesDb::Open()
{
	m_db = new SqliteDb();

	paf::string path = m_session->m_storage->GetDbPath();

	/* the file that marks a corrupt database */
	if (FileExists(path + "-corrupt", NULL))
		return MSG_ERROR_DB;
	if (m_db->Open(path.c_str(), 1) != 0)
		return MSG_ERROR_DB;
	return 0;
}

int MessagesDb::Init()
{
	m_opened = Open() == 0;
	return 0;
}

void MessagesDb::Close()
{
	m_db.Reset();
}

int MessagesDb::Term()
{
	Close();
	return 0;
}

void MessagesDb::Flush()
{
}

int MessagesDb::GetServerGroupId(SceUInt64 groupId, paf::string *serverGroupId)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT group_id FROM GroupInfo WHERE local_group_id = ? LIMIT 1;");
	if (stmt.Get() != NULL) {
		stmt->BindInt64(0, groupId);

		IntrusivePtr<SqliteResult> result = stmt->Execute();

		if (result.Get() != NULL && !result->IsEnd())
			*serverGroupId = result->GetText(0);
		else
			return MSG_ERROR_NOT_FOUND;
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::GetFakeUid(SceUInt64 groupId, SceUInt64 uid, SceUInt64 *fakeUid)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT fake_uid FROM MessageInfo WHERE local_group_id = ? AND uid = ? "
		"LIMIT 1;");
	if (stmt.Get() != NULL) {
		stmt->BindInt64(0, groupId);
		stmt->BindInt64(1, uid);

		IntrusivePtr<SqliteResult> result = stmt->Execute();

		if (result.Get() != NULL) {
			if (result->IsEnd())
				return MSG_ERROR_NOT_FOUND;
			*fakeUid = result->GetInt64(0);
		} else {
			return MSG_ERROR_DB;
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::LoadGroups(MessageGroupMap *groups, GroupIdMap *localIds)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	IntrusivePtr<SqliteResult> result = m_db->Execute(
		"SELECT local_group_id, group_id, update_time, group_type FROM GroupInfo;");

	if (result.Get() != NULL) {
		while (!result->IsEnd()) {
			SceUInt64 localId = result->GetInt64(0);
			const char *groupId = result->GetText(1);
			MessageGroup &group = (*groups)[localId];

			group.m_groupId = groupId;
			group.m_localId = localId;
			group.m_updateDate = result->GetInt64(2);
			group.m_type = result->GetInt(3);
			(*localIds)[groupId] = localId;
			result->Next();
		}

		IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
			"SELECT local_group_id, uid, fake_uid, ROWID, flags, recv_date, states, "
			"sent_message_id FROM MessageInfo WHERE (states & ?) = 0;");

		if (stmt.Get() != NULL) {
			stmt->BindInt64(0, MESSAGE_STATE_SENDING);
			result = stmt->Execute();
			if (result.Get() != NULL) {
				while (!result->IsEnd()) {
					MessageGroupMap::iterator it = groups->find(result->GetInt64(0));

					if (it != groups->end()) {
						MessageGroup &group = it->second;
						SceUInt64 uid = result->GetInt64(1);
						Message &message = group.m_messages[uid];

						message.m_fakeUid = result->GetInt64(2);
						message.m_rowId = result->GetInt64(3);
						message.m_flags = result->GetInt(4);
						message.m_date = result->GetInt(5);
						message.m_states = result->GetInt64(6);
						message.m_sentMessageId = result->GetText(7);
						if (group.m_latestUid < uid)
							group.m_latestUid = uid;
						++group.m_messageCount;
						if ((message.m_flags & MESSAGE_FLAG_SEEN) == 0)
							++group.m_unseenCount;
						if ((message.m_flags & MESSAGE_FLAG_USED) != 0)
							++group.m_usedCount;
						result->Next();
					} else {
						return MSG_ERROR_DB;
					}
				}
			} else {
				return MSG_ERROR_DB;
			}
		} else {
			return MSG_ERROR_DB;
		}
	}
	return 0;
}

int MessagesDb::CreateGroup(const paf::string &groupId, SceUInt32 type, const SendParam *param,
			    const paf::string &onlineId, int flags, SceUInt64 *localId)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"INSERT OR IGNORE INTO GroupInfo (local_group_id, group_id, "
		"update_time, group_type, group_name, member_list) VALUES (?, ?, 0, ?, "
		"?, ?);");
	if (stmt.Get() != NULL) {
		if (param->groupId > 100)
			return MSG_ERROR_INVALID_TEXT;

		paf::string members;

		{
			MemberMap names;

			for (SceUInt32 i = 0; i < param->groupId; ++i)
				names[ToLower(param->users[i])] = param->users[i];
			names[ToLower(onlineId)] = onlineId;
			for (MemberMap::iterator it = names.begin(); it != names.end(); ++it) {
				if (members.length() != 0)
					members.append(",");
				members.append(it->second);
			}
		}
		if ((flags & STORE_FLAG_UNSENT) != 0)
			stmt->BindInt64(0, *localId);
		else
			stmt->BindNull(0);
		stmt->BindString(1, groupId);
		stmt->BindInt64(2, type);
		stmt->BindString(3, Utf16ToUtf8(param->groupName));
		stmt->BindString(4, members);
		if (stmt->Execute().Get() == NULL)
			return MSG_ERROR_DB;
		if ((flags & STORE_FLAG_UNSENT) == 0) {
			IntrusivePtr<SqliteStmt> select = m_db->Prepare(
				"SELECT local_group_id FROM GroupInfo WHERE group_id = ? LIMIT 1;");

			if (select.Get() != NULL) {
				select->BindString(0, groupId);

				IntrusivePtr<SqliteResult> result = select->Execute();

				if (result.Get() != NULL && !result->IsEnd())
					*localId = result->GetInt64(0);
				else
					return MSG_ERROR_DB;
			} else {
				return MSG_ERROR_DB;
			}
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::DeleteUnsentRows()
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> messageStmt = m_db->Prepare(
		"DELETE FROM MessageInfo WHERE states & ? = ?;");
	IntrusivePtr<SqliteStmt> groupStmt = m_db->Prepare(
		"DELETE FROM GroupInfo WHERE local_group_id = ?;");

	if (messageStmt.Get() != NULL && groupStmt.Get() != NULL) {
		messageStmt->BindInt64(0, MESSAGE_STATE_SENDING);
		messageStmt->BindInt64(1, MESSAGE_STATE_SENDING);
		if (messageStmt->Execute().Get() == NULL)
			return MSG_ERROR_DB;
		groupStmt->BindInt64(0, LOCAL_GROUP_SENDING + 1);
		if (groupStmt->Execute().Get() == NULL)
			return MSG_ERROR_DB;
		if (m_db->Execute("DELETE FROM MessageExtInfo WHERE sent_message_id NOT IN "
				  "(SELECT sent_message_id FROM MessageInfo);").Get() == NULL)
			return MSG_ERROR_DB;
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::DeleteUnsent()
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	SqliteTransaction transaction(m_db, 0);
	int err = DeleteUnsentRows();

	if (err != 0)
		transaction.SetRollback();
	return err;
}

int MessagesDb::DeleteGroup(SceUInt64 groupId)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	SqliteTransaction transaction(m_db, 0);
	IntrusivePtr<SqliteStmt> groupStmt = m_db->Prepare(
		"DELETE FROM GroupInfo WHERE local_group_id = ?;");
	IntrusivePtr<SqliteStmt> messageStmt = m_db->Prepare(
		"DELETE FROM MessageInfo WHERE local_group_id = ?;");

	if (groupStmt.Get() != NULL && messageStmt.Get() != NULL) {
		groupStmt->BindInt64(0, groupId);
		if (groupStmt->Execute().Get() == NULL) {
			transaction.SetRollback();
			return MSG_ERROR_DB;
		}
		messageStmt->BindInt64(0, groupId);
		if (messageStmt->Execute().Get() == NULL) {
			transaction.SetRollback();
			return MSG_ERROR_DB;
		}
		if (m_db->Execute("DELETE FROM MessageExtInfo WHERE sent_message_id NOT IN "
				  "(SELECT sent_message_id FROM MessageInfo);").Get() == NULL) {
			transaction.SetRollback();
			return MSG_ERROR_DB;
		}
	} else {
		transaction.SetRollback();
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::SetGroupName(SceUInt64 groupId, const paf::string &name)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"UPDATE GroupInfo SET update_time = 0, group_name = ? WHERE "
		"local_group_id = ?;");
	if (stmt.Get() != NULL) {
		stmt->BindText(0, name.c_str(), false);
		stmt->BindInt64(1, groupId);
		if (stmt->Execute().Get() == NULL)
			return MSG_ERROR_DB;
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::SetMessageFlags(const MessageFlagsParam *param, bool isPending)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	const char *table = NULL;
	const char *column = NULL;

	switch (param->groupId & ~0xFFFFULL) {
	case LOCAL_GROUP_GAME_DATA:
		table = "OfferInfo";
		column = "offer_id";
		break;
	case LOCAL_GROUP_INVITATIONS:
		table = "InviteInfo";
		column = "ROWID";
		break;
	case LOCAL_GROUP_LOCAL:
		table = "LocalInfo";
		column = "local_id";
		break;
	case LOCAL_GROUP_ROW_IDS:
		table = "MessageInfo";
		column = "ROWID";
		break;
	case LOCAL_GROUP_SYSTEM:
		table = "SmapsInfo";
		column = "smaps_id";
		break;
	default:
		table = "MessageInfo";
		column = "uid";
		break;
	}
	if (table == NULL)
		return MSG_ERROR_INVALID_TEXT;

	paf::string sql;
	SqliteTransaction transaction(m_db, 0);

	AssignFormat(&sql, "UPDATE %s SET flags = (flags | ?) WHERE %s = ?;", table, column);
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (stmt.Get() != NULL) {

		SceUInt32 flags = param->flags + (isPending ? param->flags << 16 : 0);

		stmt->BindInt64(0, flags);
		stmt->BindInt64(1, param->uid);
		if (stmt->Execute().Get() == NULL)
			return MSG_ERROR_DB;
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::SetMessagesFlags(const MessageListParam *param, bool isPending)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	const char *table = NULL;
	const char *column = NULL;
	bool hasGroup = false;

	switch (param->groupId & ~0xFFFFULL) {
	case LOCAL_GROUP_GAME_DATA:
		table = "OfferInfo";
		column = "offer_id";
		break;
	case LOCAL_GROUP_INVITATIONS:
		table = "InviteInfo";
		column = "ROWID";
		break;
	case LOCAL_GROUP_LOCAL:
		table = "LocalInfo";
		column = "local_id";
		break;
	case LOCAL_GROUP_ROW_IDS:
		table = "MessageInfo";
		column = "ROWID";
		break;
	case LOCAL_GROUP_SYSTEM:
		table = "SmapsInfo";
		column = "smaps_id";
		break;
	default:
		table = "MessageInfo";
		column = "uid";
		hasGroup = true;
		break;
	}
	if (table == NULL)
		return MSG_ERROR_INVALID_TEXT;

	paf::string list;

	for (SceUInt32 i = 0; i < param->count; ++i)
		list.append(FormatString(list.length() == 0 ? "%llu" : ",%llu", param->uids[i]));

	paf::string sql;
	SqliteTransaction transaction(m_db, 0);

	AssignFormat(&sql, "UPDATE %s SET flags = (flags | ?) WHERE %s IN (%s) AND (flags & ?) == 0%s;",
		     table, column, list.c_str(), hasGroup ? " AND local_group_id = ?" : "");
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (stmt.Get() != NULL) {

		SceUInt32 flags = param->flags + (isPending ? param->flags << 16 : 0);

		stmt->BindInt64(0, flags);
		stmt->BindInt64(1, flags);
		if (hasGroup)
			stmt->BindInt64(2, param->groupId);
		if (stmt->Execute().Get() == NULL)
			return MSG_ERROR_DB;
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::DeleteMessages(SceUInt64 groupId, const SceUInt64 *uids, SceUInt32 count)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	const char *table = NULL;
	const char *column = NULL;
	bool hasGroup = false;

	switch (groupId & ~0xFFFFULL) {
	case LOCAL_GROUP_GAME_DATA:
		table = "OfferInfo";
		column = "offer_id";
		break;
	case LOCAL_GROUP_INVITATIONS:
		table = "InviteInfo";
		column = "ROWID";
		break;
	case LOCAL_GROUP_LOCAL:
		table = "LocalInfo";
		column = "local_id";
		break;
	case LOCAL_GROUP_ROW_IDS:
		table = "MessageInfo";
		column = "ROWID";
		break;
	default:
		table = "MessageInfo";
		column = "uid";
		hasGroup = true;
		break;
	}
	if (table == NULL)
		return MSG_ERROR_INVALID_TEXT;

	paf::string list;

	for (SceUInt32 i = 0; i < count; ++i)
		list.append(FormatString(list.length() == 0 ? "%llu" : ",%llu", uids[i]));

	paf::string sql;
	SqliteTransaction transaction(m_db, 0);

	AssignFormat(&sql, "DELETE FROM %s WHERE %s IN (%s) %s;", table, column, list.c_str(),
		     hasGroup ? " AND local_group_id = ?" : "");
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());
	if (stmt.Get() != NULL) {
		if (hasGroup)
			stmt->BindInt64(0, groupId);

		IntrusivePtr<SqliteResult> result = stmt->Execute();

		if (result.Get() == NULL)
			return MSG_ERROR_DB;
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::CommitFlags(MessageGroupMap *groups)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	const SceUInt32 masks[] = { MESSAGE_FLAG_SEEN_PENDING, MESSAGE_FLAG_USED_PENDING };

	for (SceUInt32 i = 0; i < 2; ++i) {
		SceUInt32 mask = masks[i];
		paf::string rowIds("");

		for (MessageGroupMap::iterator it = groups->begin(); it != groups->end(); ++it) {
			for (MessageMap::iterator message = it->second.m_messages.begin();
			     message != it->second.m_messages.end(); ++message) {
				if ((message->second.m_flags & mask) == mask) {
					rowIds.append(FormatString(rowIds.length() == 0 ?
						"%llu" : ",%llu", message->second.m_rowId));
					message->second.m_flags -= message->second.m_flags & mask;
				}
			}
		}
		if (rowIds.length() != 0) {
			paf::string sql = "UPDATE MessageInfo SET flags = flags - (flags & ?) "
				"WHERE ROWID IN (" + rowIds + ");";
			SqliteTransaction transaction(m_db, 0);
			IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());

			if (stmt.Get() != NULL) {
				stmt->BindInt64(0, mask);
				if (stmt->Execute().Get() == NULL)
					return MSG_ERROR_DB;
			} else {
				return MSG_ERROR_DB;
			}
		}
	}
	return 0;
}

int MessagesDb::ListAttachments(AttachmentList *list)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	AttachmentList files;
	int err = m_session->ListAttachments(&files);

	if (err != 0)
		return err;

	IntrusivePtr<SqliteResult> result = m_db->Execute(
		"SELECT local_group_id, serial_id, serial_name, ROWID, status, size "
		"FROM AttachmentStatus;");

	if (result.Get() != NULL) {
		while (!result->IsEnd()) {
			IntrusivePtr<AttachmentInfo> info(new AttachmentInfo());
			SceUInt64 groupId = result->GetInt64(0);
			SceUInt64 serialId = result->GetInt64(1);
			paf::string serialName(result->GetText(2));
			SceUInt64 size = result->GetInt64(5);

			for (AttachmentList::iterator it = files.begin(); it != files.end(); ++it) {
				AttachmentInfo *file = it->Get();

				if (file->m_groupId == groupId && file->m_serialId == serialId &&
				    file->m_serialName == serialName) {
					file->m_rowId = result->GetInt64(3);
					file->m_status = result->GetInt64(4);
					if (file->m_size == size) {
						list->push_back(file);
						info.Reset();
					}
					break;
				}
			}
			/* there is no file, or only a part of it */
			if (info.Get() != NULL) {
				info->m_groupId = groupId;
				info->m_serialId = serialId;
				info->m_serialName = serialName;
				info->m_rowId = result->GetInt64(3);
				info->m_status = 0;
				info->m_size = size;
				list->push_back(info);
			}
			result->Next();
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::CreateAttachment(SceUInt64 groupId, SceUInt64 serialId, const char *serialName,
				 const char *contentType, SceUInt32 size,
				 IntrusivePtr<FileStream> *stream)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"UPDATE AttachmentStatus SET status = ? WHERE local_group_id = ? AND "
		"serial_id = ? AND serial_name = ?;");
	if (stmt.Get() != NULL) {
		stmt->BindInt64(0, ATTACHMENT_STATUS_RECEIVING);
		if (stmt->Execute().Get() == NULL)
			return MSG_ERROR_DB;
	} else {
		return MSG_ERROR_DB;
	}
	return m_session->CreateAttachment(groupId, serialId, serialName, contentType, size, stream);
}

int MessagesDb::FinishAttachment(SceUInt64 groupId, SceUInt64 serialId, const char *serialName,
				 SceUInt64 size)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"UPDATE AttachmentStatus SET status = ?, size = ? WHERE local_group_id "
		"= ? AND serial_id = ? AND serial_name = ?;");
	if (stmt.Get() != NULL) {
		stmt->BindInt64(0, ATTACHMENT_STATUS_RECEIVED);
		stmt->BindInt64(1, size);
		stmt->BindInt64(2, groupId);
		stmt->BindInt64(3, serialId);
		stmt->BindText(4, serialName, false);
		if (stmt->Execute().Get() == NULL)
			return MSG_ERROR_DB;
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::CreateThumbnail(SceUInt64 groupId, SceUInt64 serialId, const char *extension,
				SceSize size, IntrusivePtr<FileStream> *stream)
{
	return m_session->CreateThumbnail(groupId, serialId, extension, size, stream);
}

int MessagesDb::CommitThumbnail(SceUInt64 groupId, SceUInt64 serialId)
{
	return m_session->CommitThumbnail(groupId, serialId);
}

int MessagesDb::FindInvitation(const paf::string &invitationId)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT COUNT(*) FROM InviteInfo WHERE invite_id = ?;");
	if (stmt.Get() != NULL) {
		stmt->BindString(0, invitationId);

		IntrusivePtr<SqliteResult> result = stmt->Execute();

		if (result.Get() != NULL) {
			if (result->IsEnd() || result->GetInt(0) == 0)
				return MSG_ERROR_NOT_FOUND;
		} else {
			return MSG_ERROR_DB;
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::GetInvitationId(SceUInt64 rowId, paf::string *invitationId)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT invite_id FROM InviteInfo WHERE ROWID = ?;");
	if (stmt.Get() != NULL) {
		stmt->BindInt64(0, rowId);

		IntrusivePtr<SqliteResult> result = stmt->Execute();

		if (result.Get() != NULL) {
			if (result->IsEnd())
				return MSG_ERROR_NOT_FOUND;
			*invitationId = result->GetText(0);
		} else {
			return MSG_ERROR_DB;
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::LoadInvitations(InvitationMap *invitations)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	IntrusivePtr<SqliteResult> result = m_db->Execute(
		"SELECT invite_id, flags, ROWID FROM InviteInfo;");

	if (result.Get() != NULL) {
		while (!result->IsEnd()) {
			Invitation &row = (*invitations)[result->GetText(0)];

			row.m_flags = result->GetInt(1);
			row.m_rowId = result->GetInt(2);
			result->Next();
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::CommitFlags(InvitationMap *invitations)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	paf::string rowIds("");

	for (InvitationMap::iterator it = invitations->begin(); it != invitations->end(); ++it) {
		if ((it->second.m_flags & (MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_USED_PENDING)) != 0) {
			rowIds.append(FormatString(rowIds.length() == 0 ? "%llu" : ",%llu",
						   it->second.m_rowId));
			it->second.m_flags -= it->second.m_flags & (MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_USED_PENDING);
		}
	}
	if (rowIds.length() != 0) {
		paf::string sql = "UPDATE InviteInfo SET flags = flags - (flags & ?) WHERE ROWID IN (" +
			rowIds + ");";
		SqliteTransaction transaction(m_db, 0);
		IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());

		if (stmt.Get() != NULL) {
			stmt->BindInt64(0, MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_USED_PENDING);
			if (stmt->Execute().Get() == NULL)
				return MSG_ERROR_DB;
		} else {
			return MSG_ERROR_DB;
		}
	}
	return 0;
}

int MessagesDb::LoadGameData(GameDataMap *items)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	IntrusivePtr<SqliteResult> result = m_db->Execute(
		"SELECT offer_id, flags, ROWID FROM OfferInfo;");

	if (result.Get() != NULL) {
		while (!result->IsEnd()) {
			GameData &row = (*items)[result->GetInt64(0)];

			row.m_flags = result->GetInt(1);
			row.m_rowId = result->GetInt(2);
			result->Next();
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::CommitFlags(GameDataMap *items)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	paf::string rowIds("");

	for (GameDataMap::iterator it = items->begin(); it != items->end(); ++it) {
		if ((it->second.m_flags & (MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_USED_PENDING)) != 0) {
			rowIds.append(FormatString(rowIds.length() == 0 ? "%llu" : ",%llu",
						   it->second.m_rowId));
			it->second.m_flags -= it->second.m_flags & (MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_USED_PENDING);
		}
	}
	if (rowIds.length() != 0) {
		paf::string sql = "UPDATE OfferInfo SET flags = flags - (flags & ?) WHERE ROWID IN (" +
			rowIds + ");";
		SqliteTransaction transaction(m_db, 0);
		IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());

		if (stmt.Get() != NULL) {
			stmt->BindInt64(0, MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_USED_PENDING);
			if (stmt->Execute().Get() == NULL)
				return MSG_ERROR_DB;
		} else {
			return MSG_ERROR_DB;
		}
	}
	return 0;
}

int MessagesDb::LoadSystemMessages(SystemMessageMap *messages)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	IntrusivePtr<SqliteResult> result = m_db->Execute(
		"SELECT smaps_id, flags, ROWID FROM SmapsInfo;");

	if (result.Get() != NULL) {
		while (!result->IsEnd()) {
			SystemMessage &row = (*messages)[result->GetInt64(0)];

			row.m_flags = result->GetInt(1);
			row.m_rowId = result->GetInt(2);
			result->Next();
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::CommitFlags(SystemMessageMap *messages)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	paf::string rowIds("");

	for (SystemMessageMap::iterator it = messages->begin(); it != messages->end(); ++it) {
		if ((it->second.m_flags & (MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_OPENED_PENDING)) != 0) {
			rowIds.append(FormatString(rowIds.length() == 0 ? "%llu" : ",%llu",
						   it->second.m_rowId));
			it->second.m_flags -= it->second.m_flags & (MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_OPENED_PENDING);
		}
	}
	if (rowIds.length() != 0) {
		paf::string sql = "UPDATE SmapsInfo SET flags = flags - (flags & ?) WHERE ROWID IN (" +
			rowIds + ");";
		SqliteTransaction transaction(m_db, 0);
		IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());

		if (stmt.Get() != NULL) {
			stmt->BindInt64(0, MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_OPENED_PENDING);
			if (stmt->Execute().Get() == NULL)
				return MSG_ERROR_DB;
		} else {
			return MSG_ERROR_DB;
		}
	}
	return 0;
}

int MessagesDb::UpdateUnreadCount()
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	const char *const tables[] = {
		"MessageInfo", "InviteInfo", "OfferInfo", "SmapsInfo", "LocalInfo"
	};
	SceUInt32 unreadCount = 0;

	for (SceUInt32 i = 0; i < 5; ++i) {
		paf::string sql;

		AssignFormat(&sql, "SELECT IFNULL(COUNT(*), 0) FROM %s WHERE (flags & ?) <> ? AND "
			     "(flags & ?) <> ?;", tables[i]);

		IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(sql.c_str());

		if (stmt.Get() != NULL) {
			stmt->BindInt64(0, MESSAGE_FLAG_SEEN);
			stmt->BindInt64(1, MESSAGE_FLAG_SEEN);
			stmt->BindInt64(2, MESSAGE_FLAG_USED);
			stmt->BindInt64(3, MESSAGE_FLAG_USED);

			IntrusivePtr<SqliteResult> result = stmt->Execute();

			if (result.Get() != NULL) {
				if (!result->IsEnd())
					unreadCount += result->GetInt(0);
			} else {
				return MSG_ERROR_DB;
			}
		} else {
			return MSG_ERROR_DB;
		}
	}
	m_session->m_eventManager->Enqueue(new Event(Event::TYPE_UNREAD_COUNT, unreadCount, 0,
						     IntrusivePtr<RefObj>()));
	return 0;
}

int MessagesDb::StoreLocalMessages(SyncStatus *status)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	ReceivedAttachment message(status);
	IntrusivePtr<SqliteStmt> infoStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO LocalInfo (recv_date, message_kind) VALUES (?, "
		"?);");
	IntrusivePtr<SqliteStmt> extStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO LocalExtInfo (local_id, display_name, subject, "
		"message, title_id, bg_color, avatar_icon, avatar_panel, attachment) "
		"VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);");
	SqliteTransaction transaction(m_db, 0);

	if (infoStmt.Get() != NULL && extStmt.Get() != NULL) {
		while (!message.IsEnd()) {
			infoStmt->BindInt64(0, message.GetDate());
			infoStmt->BindInt64(1, message.GetKind());
			if (infoStmt->Execute().Get() == NULL) {
				transaction.SetRollback();
				return MSG_ERROR_DB;
			}

			SceUInt64 localId = m_db->GetLastInsertRowId();

			infoStmt->Reset();
			extStmt->BindInt64(0, localId);
			extStmt->BindText(1, message.GetDisplayName(), false);
			extStmt->BindText(2, message.GetSubject(), false);
			extStmt->BindText(3, message.GetText(), false);
			extStmt->BindText(4, message.GetTitleId(), false);
			extStmt->BindInt64(5, message.GetPanelColor());

			SceSize size = 0;
			const void *data = message.GetAvatar(&size);

			extStmt->BindBlob(6, data, size, false);
			data = message.GetPanel(&size);
			extStmt->BindBlob(7, data, size, false);
			data = message.GetAttachment(&size);
			extStmt->BindBlob(8, data, size, false);
			if (extStmt->Execute().Get() == NULL) {
				transaction.SetRollback();
				return MSG_ERROR_DB;
			}
			extStmt->Reset();
			message.Next();
		}
		IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
			"DELETE FROM LocalInfo ORDER BY ROWID DESC LIMIT ? OFFSET ?;");

		if (stmt.Get() != NULL) {
			stmt->BindInt64(0, 100);
			stmt->BindInt64(1, 30);
			if (stmt->Execute().Get() == NULL) {
				transaction.SetRollback();
				return MSG_ERROR_DB;
			}
		} else {
			transaction.SetRollback();
			return MSG_ERROR_DB;
		}
		if (m_db->Execute("DELETE FROM LocalExtInfo WHERE local_id NOT IN "
				  "(SELECT local_id FROM LocalInfo);").Get() == NULL) {
			transaction.SetRollback();
			return MSG_ERROR_DB;
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::GetMessageByRowId(SceUInt64 rowId, SceUInt64 *groupId, SceUInt64 *uid)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
		"SELECT local_group_id, uid FROM MessageInfo WHERE ROWID = ? LIMIT 1;");
	if (stmt.Get() != NULL) {
		stmt->BindInt64(0, rowId);

		IntrusivePtr<SqliteResult> result = stmt->Execute();

		if (result.Get() != NULL && !result->IsEnd()) {
			*groupId = result->GetInt64(0);
			*uid = result->GetInt64(1);
		} else {
			return MSG_ERROR_NOT_FOUND;
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::FindGroup(const SendParam *param, const paf::string &onlineId, SceUInt64 *localId)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);

	*localId = LOCAL_GROUP_SENDING + 1;

	/* the other user of a group of two */
	paf::string other;

	switch (param->groupId) {
	case 1:
		other = param->users[0];
		break;
	case 2:
		if (sce_paf_strcasecmp(param->users[0], onlineId.c_str()) == 0)
			other = param->users[1];
		else if (sce_paf_strcasecmp(param->users[1], onlineId.c_str()) == 0)
			other = param->users[0];
		else
			return 0;
		break;
	default:
		return 0;
	}
	if (other.length() != 0) {
		IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
			"SELECT local_group_id FROM GroupInfo WHERE group_type = ? AND "
			"(member_list LIKE ? || ',' || ? OR member_list LIKE ? || ',' || ?) LIMIT 1;");

		if (stmt.Get() != NULL) {
			stmt->BindInt64(0, 0);
			stmt->BindString(1, other);
			stmt->BindString(2, onlineId);
			stmt->BindString(3, onlineId);
			stmt->BindString(4, other);

			IntrusivePtr<SqliteResult> result = stmt->Execute();

			if (result.Get() != NULL && !result->IsEnd())
				*localId = result->GetInt64(0);
			else
				return 0;
		} else {
			return MSG_ERROR_DB;
		}
	}
	return 0;
}

}
