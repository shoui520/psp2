/* The requests to the message servers that one thread makes, one at a time. */
#ifndef MAIL_MIDDLEWARE_WEB_API_SESSION_H
#define MAIL_MIDDLEWARE_WEB_API_SESSION_H

#include <np/np_common.h>
#include <scetypes.h>
#include <std/string>
#include "message_data.h"
#include "mw_sync.h"
#include "mw_types.h"
#include "send_param.h"
#include "sync_status.h"

namespace msgmw {

class MessagesDb;
class WebApiRequest;

class WebApiSession : public HeapObj {
public:
	WebApiSession();
	virtual ~WebApiSession();

	void Term();
	int Init(const SceNpOnlineId *onlineId, int context);
	int Abort();

	/* the progress of a series of requests */
	void ResetProgress();
	void SetRequestCount(SceUInt16 count);
	SceUInt32 GetProgress(int isReceiving);

	/* gets the groups, and the latest message of each that has changed */
	int ListGroups(MessageGroupMap *oldGroups, MessageGroupMap *newGroups, GroupIdMap *localIds,
		       SceUInt64 *checkDate, SceUInt64 flags, const paf::string &onlineId);
	/* gets the new messages of the groups that have changed */
	int GetGroups(MessageGroupMap *oldGroups, MessageGroupMap *newGroups, GroupIdMap *localIds,
		      int *newCount, const paf::string &onlineId);
	int AddMembers(const GroupMembersParam *param, const paf::string &groupId, const paf::string &onlineId,
		       paf::string *newGroupId);
	int LeaveGroup(const void *param, const paf::string &groupId, const paf::string &onlineId);
	int SetGroupName(const GroupNameParam *param, const paf::string &groupId,
			 const paf::string &onlineId);
	/* a group that the server no longer has is no error */
	int SetMessagesFlags(const SceUInt64 *uids, SceUInt32 count, SceUInt32 flags,
			     const paf::string &groupId, const paf::string &onlineId);
	int DeleteMessages(const SceUInt64 *uids, SceUInt32 count, const paf::string &groupId,
			   const paf::string &onlineId);
	int SetMessageFlags(SceUInt64 uid, SceUInt32 flags, const paf::string &groupId,
			    const paf::string &onlineId);
	int SendMessage(const SendParam *param, paf::string *groupId, paf::string *sentMessageId,
			const paf::string &onlineId);
	int GetAttachment(SceUInt64 groupId, SceUInt64 uid, SceUInt64 serialId,
			  const paf::string &onlineId, const paf::string &serverGroupId,
			  const char *name, MessagesDb *db);
	int CheckUpdates(SceUInt64 groupDate, SceUInt64 gameDataDate, SceUInt64 systemDate,
			 SceUInt32 *targets, const paf::string &onlineId);
	int GetLastInvitation(paf::string *invitationId, const paf::string &onlineId);
	int ListInvitations(InvitationMap *invitations, SceUInt64 flags, const paf::string &onlineId);
	/* the Get functions get those that the old map does not have */
	int GetInvitations(InvitationMap *oldInvitations, InvitationMap *newInvitations,
			   SyncStatus *status, const paf::string &onlineId);
	int SetInvitationFlags(const paf::string &invitationId, SceUInt32 flags,
			       const paf::string &onlineId);
	int DeleteInvitation(const paf::string &invitationId, const paf::string &onlineId);
	int ListGameData(GameDataMap *items, SceUInt64 *checkDate, SceUInt64 flags,
			 const paf::string &onlineId);
	int GetGameData(GameDataMap *oldItems, GameDataMap *newItems, SyncStatus *status,
			const paf::string &onlineId);
	int SetGameDataFlags(SceUInt64 itemId, SceUInt32 flags, const paf::string &onlineId);
	int DeleteGameData(SceUInt64 itemId, const paf::string &onlineId);
	int ListSystemMessages(SystemMessageMap *messages, SceUInt64 *checkDate, SceUInt64 flags,
			       const paf::string &onlineId);
	int GetSystemMessages(SystemMessageMap *oldMessages, SystemMessageMap *newMessages,
			      SyncStatus *status, const paf::string &onlineId);
	int SetSystemMessageFlags(const paf::string &uids, SceUInt32 flags,
				  const paf::string &onlineId);
	int DeleteSystemMessages(const paf::string &uids, const paf::string &onlineId);

private:
	/* the code of the error that the server's answer tells of */
	int GetErrorCode();
	int Execute(WebApiRequest *request);

public:
	bool m_initialized;		/* +0x04 */
	int m_context;			/* +0x08 */
	Mutex m_mutex;			/* +0x10 */
	WebApiRequest *m_request;	/* +0x38: the current one */
	SceNpOnlineId m_onlineId;	/* +0x3C */
	SceUInt16 m_requestIndex;	/* +0x50 */
	SceUInt16 m_requestCount;	/* +0x52 */
};

}

#endif
