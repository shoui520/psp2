/* Puts the groups that a synchronization brought in the database of a user's messages. */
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

int MessagesDb::StoreGroups(MessageGroupMap *oldGroups, MessageGroupMap *newGroups)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	PowerLock powerLock;
	SqliteTransaction transaction(m_db, SqliteTransaction::JOURNAL_MEMORY);
	MessageMap none;
	IntrusivePtr<SqliteStmt> groupStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO GroupInfo (local_group_id, group_id, "
		"update_time, group_type, group_name, member_list) VALUES (?, ?, ?, ?, "
		"?, ?);");
	IntrusivePtr<SqliteStmt> flagsStmt = m_db->Prepare(
		"UPDATE MessageInfo SET flags = ? WHERE local_group_id = ? AND uid = ?;");
	IntrusivePtr<SqliteStmt> messageStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO MessageInfo (uid, local_group_id, fake_uid, "
		"online_id, message_kind, flags, recv_date, states, np_comm_id, "
		"sent_message_id) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
	IntrusivePtr<SqliteStmt> messageExtStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO MessageExtInfo (uid, local_group_id, fake_uid, "
		"voice_seconds, subject, message, sent_message_id, np_title_id, "
		"np_title_name, content_id) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
	IntrusivePtr<SqliteStmt> attachmentStmt = m_db->Prepare(
		"INSERT OR IGNORE INTO AttachmentStatus (local_group_id, serial_id, "
		"serial_name) VALUES (?, ?, ?);");

	if (groupStmt.Get() != NULL && flagsStmt.Get() != NULL && messageStmt.Get() != NULL &&
	    messageExtStmt.Get() != NULL && attachmentStmt.Get() != NULL) {
		for (MessageGroupMap::iterator it = newGroups->begin(); it != newGroups->end(); ++it) {
			MessageGroupMap::iterator old = oldGroups->find(it->first);

			if (old == oldGroups->end() || old->second.m_updateDate < it->second.m_updateDate) {
				/* a group that is new here gets its ID from the table */
				if ((it->first & ~0xFFFFULL) != LOCAL_GROUP_NEW)
					groupStmt->BindInt64(0, it->first);
				else
					groupStmt->BindNull(0);
				groupStmt->BindString(1, it->second.m_groupId);
				groupStmt->BindInt64(2, it->second.m_updateDate);
				groupStmt->BindInt64(3, it->second.m_type);
				groupStmt->BindString(4, it->second.m_name);
				groupStmt->BindString(5, it->second.m_members);
				if (groupStmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
				it->second.m_localId = m_db->GetLastInsertRowId();
				groupStmt->Reset();
			}
			if (old == oldGroups->end() || HasOtherMessages(it->second, old->second)) {
				MessageMap *known = old == oldGroups->end() ? &none : &old->second.m_messages;

				for (MessageMap::iterator message = it->second.m_messages.begin();
				     message != it->second.m_messages.end(); ++message) {
					MessageMap::iterator found = known->find(message->first);

					if (found == known->end()) {
						messageStmt->BindInt64(0, message->first);
						messageStmt->BindInt64(1, it->second.m_localId);
						messageStmt->BindInt64(2, message->second.m_fakeUid);
						messageStmt->BindString(3, message->second.m_onlineId);
						messageStmt->BindInt64(4, message->second.m_kind);
						messageStmt->BindInt64(5, message->second.m_flags);
						messageStmt->BindInt64(6, message->second.m_date);
						messageStmt->BindInt64(7, message->second.m_states);
						messageStmt->BindString(8, message->second.m_npCommId);
						messageStmt->BindString(9, message->second.m_sentMessageId);
						if (messageStmt->Execute().Get() == NULL) {
							transaction.SetRollback();
							return MSG_ERROR_DB;
						}
						messageStmt->Reset();
						messageExtStmt->BindInt64(0, message->first);
						messageExtStmt->BindInt64(1, it->second.m_localId);
						messageExtStmt->BindInt64(2, message->second.m_fakeUid);
						messageExtStmt->BindInt64(3, message->second.m_voiceSeconds);
						messageExtStmt->BindString(4, Utf16ToUtf8(message->second.m_subject));
						messageExtStmt->BindString(5, Utf16ToUtf8(message->second.m_body));
						messageExtStmt->BindString(6, message->second.m_sentMessageId);
						messageExtStmt->BindString(7, message->second.m_npTitleId);
						messageExtStmt->BindString(8, message->second.m_npTitleName);
						messageExtStmt->BindString(9, message->second.m_contentId);
						if (messageExtStmt->Execute().Get() == NULL) {
							transaction.SetRollback();
							return MSG_ERROR_DB;
						}
						messageExtStmt->Reset();

						paf::vector<paf::string> &keys = message->second.m_contentKeys;

						for (paf::vector<paf::string>::iterator key = keys.begin();
						     key != keys.end(); ++key) {
							if (sce_paf_strncmp(key->c_str(), "message",
									    sce_paf_strlen("message")) != 0) {
								attachmentStmt->BindInt64(0, it->second.m_localId);
								attachmentStmt->BindInt64(1, message->second.m_fakeUid);
								attachmentStmt->BindString(2, *key);
								if (attachmentStmt->Execute().Get() == NULL) {
									transaction.SetRollback();
									return MSG_ERROR_DB;
								}
								attachmentStmt->Reset();
							}
						}
					} else if (found->second.m_flags != message->second.m_flags) {
						flagsStmt->BindInt64(0, message->second.m_flags);
						flagsStmt->BindInt64(1, it->second.m_localId);
						flagsStmt->BindInt64(2, message->first);
						if (flagsStmt->Execute().Get() == NULL) {
							transaction.SetRollback();
							return MSG_ERROR_DB;
						}
						flagsStmt->Reset();
					}
				}
			}
		}

		/* the rows to delete by group; none for the whole group */
		paf::map<SceUInt64, paf::list<SceUInt64> > deleted;

		for (MessageGroupMap::iterator it = oldGroups->begin(); it != oldGroups->end(); ++it) {
			MessageGroupMap::iterator found = newGroups->find(it->second.m_localId);

			if (found == newGroups->end()) {
				deleted[it->second.m_localId] = paf::list<SceUInt64>();
			} else if (HasOtherMessages(it->second, found->second)) {
				for (MessageMap::iterator message = it->second.m_messages.begin();
				     message != it->second.m_messages.end(); ++message) {
					if (found->second.m_messages.find(message->first) ==
					    found->second.m_messages.end())
						deleted[it->second.m_localId].push_back(message->second.m_rowId);
				}
			}
		}
		if (deleted.size() != 0) {
			paf::string groupIds;
			paf::string rowIds;

			for (paf::map<SceUInt64, paf::list<SceUInt64> >::iterator it = deleted.begin();
			     it != deleted.end(); ++it) {
				if (it->second.size() == 0) {
					groupIds.append(FormatString(groupIds.length() == 0 ?
						"(local_group_id IN (%llu" : ", %llu", it->first));
				} else {
					for (paf::list<SceUInt64>::iterator row = it->second.begin();
					     row != it->second.end(); ++row)
						rowIds.append(FormatString(rowIds.length() == 0 ?
							"(ROWID IN (%llu" : ", %llu", *row));
				}
			}
			if (groupIds.length() != 0)
				groupIds.append("))");
			if (rowIds.length() != 0)
				rowIds.append("))");

			paf::string where("WHERE ");

			if (groupIds.length() != 0)
				where.append(groupIds);
			if (rowIds.length() != 0) {
				if (groupIds.length() != 0)
					where.append(" OR ");
				where.append(rowIds);
			}
			{
				paf::string sql;

				if (groupIds.length() != 0) {
					sql = "DELETE FROM GroupInfo WHERE " + groupIds;
					m_db->Execute(sql.c_str());
				}
				sql = "DELETE FROM MessageInfo " + where;
				m_db->Execute(sql.c_str());
			}
			{
				IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
					"DELETE FROM MessageInfo WHERE (states & ?) = ? AND local_group_id "
					"NOT IN (SELECT local_group_id FROM GroupInfo);");

				if (stmt.Get() != NULL) {
					stmt->BindInt64(0, MESSAGE_STATE_SENDING);
					stmt->BindInt64(1, MESSAGE_STATE_SENDING);
					stmt->Execute();
				}
			}
			m_db->Execute("DELETE FROM MessageExtInfo WHERE sent_message_id NOT IN "
				      "(SELECT sent_message_id FROM MessageInfo);");
			if (m_db->Execute("DELETE FROM AttachmentStatus WHERE local_group_id > 0 AND "
					  "local_group_id || ':' || serial_id NOT IN "
					  "(SELECT local_group_id || ':' || fake_uid FROM MessageInfo);").Get() == NULL)
				return MSG_ERROR_DB;
		}
	} else {
		transaction.SetRollback();
		return MSG_ERROR_DB;
	}
	return 0;
}

}
