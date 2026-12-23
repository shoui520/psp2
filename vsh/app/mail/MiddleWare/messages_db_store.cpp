/* The long transactions of the database of a user's messages. */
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

int MessagesDb::StoreSentMessage(const paf::string &groupId, SceUInt32 type,
				 const paf::string &onlineId, const SendParam *param, int flags,
				 SceUInt64 *localId, const char *sentMessageId)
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
		"INSERT OR IGNORE INTO MessageInfo (uid, local_group_id, fake_uid, "
		"online_id, message_kind, flags, recv_date, states, sent_message_id) "
		"VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);");
	IntrusivePtr<SqliteStmt> messageExtStmt = m_db->Prepare(
		"INSERT OR IGNORE INTO MessageExtInfo (uid, local_group_id, fake_uid, "
		"voice_seconds, subject, message, sent_message_id) VALUES (?, ?, ?, ?, "
		"?, ?, ?);");
	IntrusivePtr<SqliteStmt> attachmentStmt = m_db->Prepare(
		"INSERT OR IGNORE INTO AttachmentStatus (local_group_id, serial_id, "
		"serial_name) VALUES (?, ?, ?);");

	if (messageStmt.Get() != NULL && messageExtStmt.Get() != NULL &&
	    attachmentStmt.Get() != NULL) {

		SqliteTransaction transaction(m_db, 0);
		SceUInt32 states;

		if ((flags & STORE_FLAG_DELETE_UNSENT) != 0 && DeleteUnsentRows() != 0) {
			transaction.SetRollback();
			return MSG_ERROR_DB;
		}
		if ((flags & STORE_FLAG_UNSENT) != 0) {
			states = MESSAGE_STATE_SENT | MESSAGE_STATE_SENDING;
			if (*localId == LOCAL_GROUP_SENDING + 1 &&
			    CreateGroup(groupId, type, param, onlineId, flags, localId) != 0) {
				transaction.SetRollback();
				return MSG_ERROR_DB;
			}
		} else {
			states = MESSAGE_STATE_SENT | MESSAGE_STATE_STORED;
			switch (param->target) {
			case SendParam::TARGET_GROUP:
				*localId = param->groupId;
				break;
			case SendParam::TARGET_ONLINE_IDS:
				if (CreateGroup(groupId, type, param, onlineId, flags, localId) != 0) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
				break;
			case SendParam::TARGET_NP_IDS:
				return MSG_ERROR_INVALID_TEXT;
			default:
				return MSG_ERROR_INIT_FAILED;
			}
		}
		messageStmt->BindInt64(0, param->fakeUid);
		messageStmt->BindInt64(1, *localId);
		messageStmt->BindInt64(2, param->fakeUid);
		messageStmt->BindString(3, onlineId);
		messageStmt->BindInt64(4, param->kind);
		messageStmt->BindInt64(5, MESSAGE_FLAG_SEEN);
		messageStmt->BindInt64(6, GetCurrentTick());
		messageStmt->BindInt64(7, states);
		if (sentMessageId != NULL)
			messageStmt->BindText(8, sentMessageId, false);
		if (messageStmt->Execute().Get() == NULL) {
			transaction.SetRollback();
			return MSG_ERROR_DB;
		}
		messageExtStmt->BindInt64(0, param->fakeUid);
		messageExtStmt->BindInt64(1, *localId);
		messageExtStmt->BindInt64(2, param->fakeUid);
		messageExtStmt->BindInt64(3, param->voiceSeconds);
		messageExtStmt->BindText(4, "", false);
		messageExtStmt->BindString(5, Utf16ToUtf8(param->body));
		if (sentMessageId != NULL)
			messageExtStmt->BindText(6, sentMessageId, false);
		if (messageExtStmt->Execute().Get() == NULL) {
			transaction.SetRollback();
			return MSG_ERROR_DB;
		}
		if (sce_paf_strlen(param->dataName) != 0) {
			attachmentStmt->BindInt64(0, *localId);
			attachmentStmt->BindInt64(1, param->fakeUid);
			attachmentStmt->BindText(2, param->dataName, false);
			if (attachmentStmt->Execute().Get() == NULL) {
				transaction.SetRollback();
				return MSG_ERROR_DB;
			}
		}
		if ((flags & STORE_FLAG_UNSENT) == 0) {
			/* what the server does not give is kept for the last ten messages */
			IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
				"DELETE FROM MessageInfo WHERE (states & ?) = ? AND ROWID NOT IN "
				"(SELECT ROWID FROM MessageInfo WHERE (states & ?) = ? "
				"ORDER BY ROWID DESC LIMIT 10);");

			if (stmt.Get() != NULL) {
				stmt->BindInt64(0, MESSAGE_STATE_STORED);
				stmt->BindInt64(1, MESSAGE_STATE_STORED);
				stmt->BindInt64(2, MESSAGE_STATE_STORED);
				stmt->BindInt64(3, MESSAGE_STATE_STORED);
				if (stmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
			} else {
				transaction.SetRollback();
				return MSG_ERROR_DB;
			}
			if (m_db->Execute("DELETE FROM MessageExtInfo WHERE sent_message_id NOT IN "
					  "(SELECT sent_message_id FROM MessageInfo);").Get() == NULL) {
				transaction.SetRollback();
				return MSG_ERROR_DB;
			}
			if (m_db->Execute("DELETE FROM GroupInfo WHERE local_group_id IN "
					  "(SELECT local_group_id FROM GroupInfo WHERE local_group_id NOT IN "
					  "(SELECT local_group_id FROM MessageInfo GROUP BY local_group_id) "
					  "ORDER BY local_group_id DESC LIMIT 200 OFFSET 10);").Get() == NULL) {
				transaction.SetRollback();
				return MSG_ERROR_DB;
			}
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::SetGroupMembers(const GroupMembersParam *param, const paf::string &groupId,
				SceUInt64 *localId)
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
		"SELECT group_id, member_list FROM GroupInfo WHERE local_group_id = ? "
		"LIMIT 1;");
	if (stmt.Get() != NULL) {
		stmt->BindInt64(0, param->groupId);

		IntrusivePtr<SqliteResult> result = stmt->Execute();

		if (result.Get() != NULL) {
			paf::string oldGroupId(result->GetText(0));
			paf::string oldMembers(result->GetText(1));
			paf::string members;

			{
				const char *name = oldMembers.c_str();
				MemberMap names;

				if (name != NULL) {
					const char *end;

					do {
						end = sce_paf_strchr(name, ',');
						if (end != NULL) {
							paf::string member(name, end - name);

							names[ToLower(member)] = member;
							name = end + 1;
						} else {
							names[ToLower(name)] = name;
						}
					} while (end != NULL);
				}
				for (SceUInt32 i = 0; i < param->count; ++i)
					names[ToLower(param->users[i])] = param->users[i];
				for (MemberMap::iterator it = names.begin(); it != names.end(); ++it) {
					if (it != names.begin())
						members.append(",");
					members.append(it->second);
				}
			}

			SqliteTransaction transaction(m_db, 0);

			if (oldGroupId == groupId) {
				stmt = m_db->Prepare("UPDATE GroupInfo SET member_list = ? WHERE local_group_id = ?");
				if (stmt.Get() != NULL) {
					stmt->BindString(0, members);
					stmt->BindInt64(1, param->groupId);
					if (stmt->Execute().Get() == NULL) {
						transaction.SetRollback();
						return MSG_ERROR_DB;
					}
					*localId = param->groupId;
				} else {
					return MSG_ERROR_DB;
				}
			} else {
				stmt = m_db->Prepare("INSERT OR REPLACE INTO GroupInfo (group_id, update_time, "
						     "group_type, member_list) VALUES (?, 0, 1, ?);");
				bool isDeleted;

				if (stmt.Get() != NULL) {
					stmt->BindString(0, groupId);
					stmt->BindString(1, members);
					if (stmt->Execute().Get() == NULL) {
						transaction.SetRollback();
						return MSG_ERROR_DB;
					}
					*localId = m_db->GetLastInsertRowId();
					isDeleted = m_db->Execute("DELETE FROM GroupInfo WHERE local_group_id IN "
								  "(SELECT local_group_id FROM GroupInfo WHERE local_group_id NOT IN "
								  "(SELECT local_group_id FROM MessageInfo GROUP BY local_group_id) "
								  "ORDER BY local_group_id DESC LIMIT 200 OFFSET 10);").Get() != NULL;
				} else {
					return MSG_ERROR_DB;
				}
				if (!isDeleted) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
			}
		} else {
			return MSG_ERROR_DB;
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::StoreInvitations(InvitationMap *oldInvitations, InvitationMap *newInvitations)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> infoStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO InviteInfo (invite_id, online_id, flags, "
		"recv_date, expired_date, states, np_comm_id, sender_platform, "
		"available_platforms) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);");
	IntrusivePtr<SqliteStmt> extStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO InviteExtInfo (invite_id, subject, message, "
		"np_title_id, np_title_name, content_id) VALUES (?, ?, ?, ?, ?, ?);");
	IntrusivePtr<SqliteStmt> flagsStmt = m_db->Prepare(
		"UPDATE InviteInfo SET flags = ? WHERE invite_id = ?;");
	IntrusivePtr<SqliteStmt> attachmentStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO AttachmentStatus (local_group_id, serial_id, "
		"serial_name) VALUES (?, ?, ?);");
	PowerLock powerLock;
	SqliteTransaction transaction(m_db, SqliteTransaction::JOURNAL_MEMORY);

	if (infoStmt.Get() != NULL && extStmt.Get() != NULL && flagsStmt.Get() != NULL &&
	    attachmentStmt.Get() != NULL) {
		for (InvitationMap::iterator it = newInvitations->begin(); it != newInvitations->end(); ++it) {
			InvitationMap::iterator old = oldInvitations->find(it->first);

			if (old == oldInvitations->end()) {
				infoStmt->BindString(0, it->first);
				infoStmt->BindString(1, it->second.m_onlineId);
				infoStmt->BindInt64(2, it->second.m_flags);
				infoStmt->BindInt64(3, it->second.m_date);
				infoStmt->BindInt64(4, it->second.m_expiredDate);
				infoStmt->BindInt64(5, it->second.m_states);
				infoStmt->BindString(6, it->second.m_npCommId);
				infoStmt->BindText(7, "", false);
				infoStmt->BindString(8, it->second.m_platforms);
				if (infoStmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}

				SceUInt64 rowId = m_db->GetLastInsertRowId();

				infoStmt->Reset();
				extStmt->BindString(0, it->first);
				extStmt->BindString(1, it->second.m_subject);
				extStmt->BindString(2, it->second.m_message);
				extStmt->BindString(3, it->second.m_npTitleId);
				extStmt->BindString(4, it->second.m_npTitleName);
				extStmt->BindString(5, it->second.m_contentId);
				if (extStmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
				extStmt->Reset();

				const char *const names[] = { "invitationData", "indexIcon" };
				SceUInt32 count = (it->second.m_states & MESSAGE_STATE_INDEX_ICON) != 0 ? 2 : 1;

				for (SceUInt32 i = 0; i < count; ++i) {
					attachmentStmt->BindInt64(0, LOCAL_GROUP_INVITATIONS + 1);
					attachmentStmt->BindInt64(1, rowId);
					attachmentStmt->BindText(2, names[i], false);
					if (attachmentStmt->Execute().Get() == NULL) {
						transaction.SetRollback();
						return MSG_ERROR_DB;
					}
					attachmentStmt->Reset();
				}
			} else if (old->second.m_flags != it->second.m_flags) {
				flagsStmt->BindInt64(0, it->second.m_flags);
				flagsStmt->BindString(1, it->first);
				if (flagsStmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
				flagsStmt->Reset();
			}
		}

		paf::string ids;

		for (InvitationMap::iterator it = oldInvitations->begin(); it != oldInvitations->end(); ++it) {
			if (newInvitations->find(it->first) == newInvitations->end())
				ids.append(FormatString(ids.length() == 0 ? "\"%s\"" : ", \"%s\"", it->first.c_str()));
		}
		if (ids.length() != 0) {
			paf::string sql = "DELETE FROM InviteInfo WHERE invite_id IN (" + ids + ");";

			m_db->Execute(sql.c_str());
			sql = "DELETE FROM InviteExtInfo WHERE invite_id NOT IN (SELECT invite_id FROM InviteInfo);";
			m_db->Execute(sql.c_str());
		}

		IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
			"DELETE FROM AttachmentStatus WHERE local_group_id = ? AND "
			"local_group_id || ':' || serial_id NOT IN (SELECT ? || ':' || ROWID "
			"FROM InviteInfo);");
		if (stmt.Get() != NULL) {
			stmt->BindInt64(0, LOCAL_GROUP_INVITATIONS + 1);
			stmt->BindInt64(1, LOCAL_GROUP_INVITATIONS + 1);
			if (stmt->Execute().Get() == NULL)
				return MSG_ERROR_DB;
		} else {
			return MSG_ERROR_DB;
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::StoreGameData(GameDataMap *oldItems, GameDataMap *newItems)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> infoStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO OfferInfo (offer_id, online_id, flags, "
		"recv_date, expired_date, states, np_comm_id, available_platforms, "
		"sent_message_id) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);");
	IntrusivePtr<SqliteStmt> extStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO OfferExtInfo (offer_id, subject, message, "
		"np_title_id, np_title_name, content_id, sent_message_id) VALUES (?, "
		"?, ?, ?, ?, ?, ?);");
	IntrusivePtr<SqliteStmt> flagsStmt = m_db->Prepare(
		"UPDATE OfferInfo SET flags = ? WHERE offer_id = ?;");
	IntrusivePtr<SqliteStmt> attachmentStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO AttachmentStatus (local_group_id, serial_id, "
		"serial_name) VALUES (?, ?, ?);");
	PowerLock powerLock;
	SqliteTransaction transaction(m_db, SqliteTransaction::JOURNAL_MEMORY);

	if (infoStmt.Get() != NULL && extStmt.Get() != NULL && flagsStmt.Get() != NULL &&
	    attachmentStmt.Get() != NULL) {
		for (GameDataMap::iterator it = newItems->begin(); it != newItems->end(); ++it) {
			GameDataMap::iterator old = oldItems->find(it->first);

			if (old == oldItems->end()) {
				infoStmt->BindInt64(0, it->first);
				infoStmt->BindString(1, it->second.m_onlineId);
				infoStmt->BindInt64(2, it->second.m_flags);
				infoStmt->BindInt64(3, it->second.m_date);
				infoStmt->BindInt64(4, it->second.m_expiredDate);
				infoStmt->BindInt64(5, it->second.m_states);
				infoStmt->BindString(6, it->second.m_npCommId);
				infoStmt->BindString(7, it->second.m_platforms);
				infoStmt->BindString(8, it->second.m_sentMessageId);
				if (infoStmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
				infoStmt->Reset();
				extStmt->BindInt64(0, it->first);
				extStmt->BindString(1, it->second.m_subject);
				extStmt->BindString(2, it->second.m_message);
				extStmt->BindString(3, it->second.m_npTitleId);
				extStmt->BindString(4, it->second.m_npTitleName);
				extStmt->BindString(5, it->second.m_contentId);
				extStmt->BindString(6, it->second.m_sentMessageId);
				if (extStmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
				extStmt->Reset();

				const char *const names[] = { "gameData", "indexIcon" };
				SceUInt32 count = (it->second.m_states & MESSAGE_STATE_INDEX_ICON) != 0 ? 2 : 1;

				for (SceUInt32 i = 0; i < count; ++i) {
					attachmentStmt->BindInt64(0, LOCAL_GROUP_GAME_DATA + 1);
					attachmentStmt->BindInt64(1, it->first);
					attachmentStmt->BindText(2, names[i], false);
					if (attachmentStmt->Execute().Get() == NULL) {
						transaction.SetRollback();
						return MSG_ERROR_DB;
					}
					attachmentStmt->Reset();
				}
			} else if (old->second.m_flags != it->second.m_flags) {
				flagsStmt->BindInt64(0, it->second.m_flags);
				flagsStmt->BindInt64(1, it->first);
				if (flagsStmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
				flagsStmt->Reset();
			}
		}

		paf::string ids;

		for (GameDataMap::iterator it = oldItems->begin(); it != oldItems->end(); ++it) {
			if (newItems->find(it->first) == newItems->end())
				ids.append(FormatString(ids.length() == 0 ? "%llu" : ", %llu", it->first));
		}
		if (ids.length() != 0) {
			paf::string sql = "DELETE FROM OfferInfo WHERE offer_id IN (" + ids + ");";

			m_db->Execute(sql.c_str());
			sql = "DELETE FROM OfferExtInfo WHERE offer_id NOT IN (SELECT offer_id FROM OfferInfo);";
			m_db->Execute(sql.c_str());
		}

		IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
			"DELETE FROM AttachmentStatus WHERE local_group_id = ? AND "
			"local_group_id || ':' || serial_id NOT IN (SELECT ? || ':' || "
			"offer_id FROM OfferInfo);");
		if (stmt.Get() != NULL) {
			stmt->BindInt64(0, LOCAL_GROUP_GAME_DATA + 1);
			stmt->BindInt64(1, LOCAL_GROUP_GAME_DATA + 1);
			if (stmt->Execute().Get() == NULL)
				return MSG_ERROR_DB;
		} else {
			return MSG_ERROR_DB;
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

int MessagesDb::StoreSystemMessages(SystemMessageMap *oldMessages, SystemMessageMap *newMessages)
{
	if (!m_opened)
		return MSG_ERROR_DB;
	if (m_db.Get() == NULL) {
		MarkCorrupt(m_session);
		return MSG_ERROR_DB;
	}

	ScopedLock lock(&m_mutex);
	DbErrorGuard guard(m_db, &m_opened, m_session);
	IntrusivePtr<SqliteStmt> infoStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO SmapsInfo (smaps_id, flags, message_kind, "
		"recv_date, expired_date, states, np_comm_id, group_name) VALUES (?, "
		"?, ?, ?, ?, ?, ?, ?);");
	IntrusivePtr<SqliteStmt> extStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO SmapsExtInfo (smaps_id, subject, message, "
		"np_title_id, np_title_name, content_id, display_name, avatar_url) "
		"VALUES (?, ?, ?, ?, ?, ?, ?, ?);");
	IntrusivePtr<SqliteStmt> flagsStmt = m_db->Prepare(
		"UPDATE SmapsInfo SET flags = ? WHERE smaps_id = ?;");
	IntrusivePtr<SqliteStmt> attachmentStmt = m_db->Prepare(
		"INSERT OR REPLACE INTO AttachmentStatus (local_group_id, serial_id, "
		"serial_name) VALUES (?, ?, ?);");
	PowerLock powerLock;
	SqliteTransaction transaction(m_db, SqliteTransaction::JOURNAL_MEMORY);

	if (infoStmt.Get() != NULL && extStmt.Get() != NULL && flagsStmt.Get() != NULL &&
	    attachmentStmt.Get() != NULL) {
		for (SystemMessageMap::iterator it = newMessages->begin(); it != newMessages->end(); ++it) {
			SystemMessageMap::iterator old = oldMessages->find(it->first);

			if (old == oldMessages->end()) {
				infoStmt->BindInt64(0, it->first);
				infoStmt->BindInt64(1, it->second.m_flags);
				infoStmt->BindInt64(2, it->second.m_kind);
				infoStmt->BindInt64(3, it->second.m_date);
				infoStmt->BindInt64(4, it->second.m_expiredDate);
				infoStmt->BindInt64(5, it->second.m_states);
				infoStmt->BindString(6, it->second.m_npCommId);
				infoStmt->BindString(7, it->second.m_groupName);
				if (infoStmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
				infoStmt->Reset();
				extStmt->BindInt64(0, it->first);
				extStmt->BindString(1, it->second.m_subject);
				extStmt->BindString(2, it->second.m_body);
				extStmt->BindString(3, it->second.m_npTitleId);
				extStmt->BindString(4, it->second.m_npTitleName);
				extStmt->BindString(5, it->second.m_contentId);
				extStmt->BindString(6, it->second.m_displayName);
				extStmt->BindString(7, it->second.m_avatarUrl);
				if (extStmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
				extStmt->Reset();

				paf::vector<paf::string> &keys = it->second.m_contentKeys;

				for (paf::vector<paf::string>::iterator key = keys.begin(); key != keys.end();
				     ++key) {
					attachmentStmt->BindInt64(0, LOCAL_GROUP_SYSTEM + 1);
					attachmentStmt->BindInt64(1, it->first);
					attachmentStmt->BindString(2, *key);
					if (attachmentStmt->Execute().Get() == NULL) {
						transaction.SetRollback();
						return MSG_ERROR_DB;
					}
					attachmentStmt->Reset();
				}
			} else if (old->second.m_flags != it->second.m_flags) {
				flagsStmt->BindInt64(0, it->second.m_flags);
				flagsStmt->BindInt64(1, it->first);
				if (flagsStmt->Execute().Get() == NULL) {
					transaction.SetRollback();
					return MSG_ERROR_DB;
				}
				flagsStmt->Reset();
			}
		}

		paf::string ids;

		for (SystemMessageMap::iterator it = oldMessages->begin(); it != oldMessages->end(); ++it) {
			if (newMessages->find(it->first) == newMessages->end())
				ids.append(FormatString(ids.length() == 0 ? "%llu" : ", %llu", it->first));
		}
		if (ids.length() != 0) {
			paf::string sql = "DELETE FROM SmapsInfo WHERE smaps_id IN (" + ids + ");";

			m_db->Execute(sql.c_str());
			sql = "DELETE FROM SmapsExtInfo WHERE smaps_id NOT IN (SELECT smaps_id FROM SmapsInfo);";
			m_db->Execute(sql.c_str());
		}

		IntrusivePtr<SqliteStmt> stmt = m_db->Prepare(
			"DELETE FROM AttachmentStatus WHERE local_group_id = ? AND "
			"local_group_id || ':' || serial_id NOT IN (SELECT ? || ':' || "
			"smaps_id FROM SmapsInfo);");
		if (stmt.Get() != NULL) {
			stmt->BindInt64(0, LOCAL_GROUP_SYSTEM + 1);
			stmt->BindInt64(1, LOCAL_GROUP_SYSTEM + 1);
			if (stmt->Execute().Get() == NULL)
				return MSG_ERROR_DB;
		} else {
			return MSG_ERROR_DB;
		}
	} else {
		return MSG_ERROR_DB;
	}
	return 0;
}

}
