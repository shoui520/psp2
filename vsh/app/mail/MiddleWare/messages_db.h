/* The database of a user's messages. */
#ifndef MAIL_MIDDLEWARE_MESSAGES_DB_H
#define MAIL_MIDDLEWARE_MESSAGES_DB_H

#include <scetypes.h>
#include <std/string>
#include "message_data.h"
#include "mw_sqlite.h"
#include "mw_sync.h"
#include "mw_types.h"
#include "mw_util.h"
#include "send_param.h"
#include "server.h"
#include "sync_status.h"

namespace msgmw {

class UserSession;

class MessagesDb : public HeapObj {
public:
	explicit MessagesDb(UserSession *session);
	virtual ~MessagesDb();

	int Open();
	int Init();
	void Close();
	int Term();
	void Flush();

	enum StoreFlags {
		STORE_FLAG_UNSENT		= 1,	/* the message is not sent yet */
		STORE_FLAG_DELETE_UNSENT	= 2
	};

	/* the server's ID of the group */
	int GetServerGroupId(SceUInt64 groupId, paf::string *serverGroupId);
	/* the ID that the message had before the server gave it one */
	int GetFakeUid(SceUInt64 groupId, SceUInt64 uid, SceUInt64 *fakeUid);
	/* what the database has, for the next synchronization to compare */
	int LoadGroups(MessageGroupMap *groups, GroupIdMap *localIds);
	/* puts in the database what the new map has other than the old one */
	int StoreGroups(MessageGroupMap *oldGroups, MessageGroupMap *newGroups);
	/* a message that the user sent, or tried to */
	int StoreSentMessage(const paf::string &groupId, SceUInt32 type,
		const paf::string &onlineId, const SendParam *param, int flags,
		SceUInt64 *localId, const char *sentMessageId);
	/* forgets the message that could not be sent */
	int DeleteUnsent();
	/* after users were added, which may have made another group */
	int SetGroupMembers(const GroupMembersParam *param, const paf::string &groupId,
		SceUInt64 *localId);
	int DeleteGroup(SceUInt64 groupId);
	int SetGroupName(SceUInt64 groupId, const paf::string &name);
	/* isPending: the server is not told yet */
	int SetMessageFlags(const MessageFlagsParam *param, bool isPending);
	int SetMessagesFlags(const MessageListParam *param, bool isPending);
	int DeleteMessages(SceUInt64 groupId, const SceUInt64 *uids, SceUInt32 count);
	/* the server knows of the flags that were pending */
	int CommitFlags(MessageGroupMap *groups);
	int ListAttachments(AttachmentList *list);
	/* a new file, for the caller to write */
	int CreateAttachment(SceUInt64 groupId, SceUInt64 serialId, const char *serialName,
		const char *contentType, SceUInt32 size, IntrusivePtr<FileStream> *stream);
	/* after the file was written */
	int FinishAttachment(SceUInt64 groupId, SceUInt64 serialId, const char *serialName,
		SceUInt64 size);
	int CreateThumbnail(SceUInt64 groupId, SceUInt64 serialId, const char *extension,
		SceSize size, IntrusivePtr<FileStream> *stream);
	int CommitThumbnail(SceUInt64 groupId, SceUInt64 serialId);
	/* MSG_ERROR_NOT_FOUND for an unknown invitation */
	int FindInvitation(const paf::string &invitationId);
	int GetInvitationId(SceUInt64 rowId, paf::string *invitationId);
	int LoadInvitations(InvitationMap *invitations);
	int StoreInvitations(InvitationMap *oldInvitations, InvitationMap *newInvitations);
	int CommitFlags(InvitationMap *invitations);
	int LoadGameData(GameDataMap *items);
	int StoreGameData(GameDataMap *oldItems, GameDataMap *newItems);
	int CommitFlags(GameDataMap *items);
	int LoadSystemMessages(SystemMessageMap *messages);
	int StoreSystemMessages(SystemMessageMap *oldMessages, SystemMessageMap *newMessages);
	int CommitFlags(SystemMessageMap *messages);
	/* tells the listeners how many messages are unread */
	int UpdateUnreadCount();
	/* puts in the messages that clients left as files */
	int StoreLocalMessages(SyncStatus *status);
	int GetMessageByRowId(SceUInt64 rowId, SceUInt64 *groupId, SceUInt64 *uid);
	/* the group of the message's receivers, or that of an unsent message */
	int FindGroup(const SendParam *param, const paf::string &onlineId, SceUInt64 *localId);

private:
	int CreateGroup(const paf::string &groupId, SceUInt32 type, const SendParam *param,
		const paf::string &onlineId, int flags, SceUInt64 *localId);
	int DeleteUnsentRows();

public:
	UserSession *m_session;			/* +0x04 */
	IntrusivePtr<SqliteDb> m_db;		/* +0x08 */
	Mutex m_mutex;				/* +0x10 */
	bool m_opened;				/* +0x38: false after an error, too */
};

}

#endif
