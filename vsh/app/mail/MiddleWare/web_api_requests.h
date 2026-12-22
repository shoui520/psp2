/* The requests to the message servers. */
#ifndef MAIL_MIDDLEWARE_WEB_API_REQUESTS_H
#define MAIL_MIDDLEWARE_WEB_API_REQUESTS_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include "json_sax_parser.h"
#include "message_data.h"
#include "mw_types.h"
#include "mw_util.h"
#include "send_param.h"
#include "sync_status.h"
#include "web_api_request.h"

namespace msgmw {

class MessagesDb;

/* the flags of the requests for what is new */
enum {
	WEB_API_FLAG_USE_CACHE = 2		/* the server may answer from its cache */
};

/* puts users into a group, or into a new one */
class AddMembersRequest : public WebApiRequest, public JsonSaxParser {
public:
	AddMembersRequest(const GroupMembersParam *param, const paf::string &groupId, const paf::string &onlineId,
			  paf::string *newGroupId);
	virtual ~AddMembersRequest();

	virtual int GetMethod() const { return METHOD_POST; }
	virtual SceSize GetContentLength();
	virtual const char *GetContentType() const;
	virtual int Send();
	virtual int Receive();
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE,
		STATE_GROUP_ID,
		STATE_UPDATE_DATE
	};

	SceUInt32 m_state;			/* +0xAC */
	paf::string m_body;			/* +0xB0 */
	paf::string *m_newGroupId;		/* +0xBC */
};

class SetGroupNameRequest : public WebApiRequest {
public:
	SetGroupNameRequest(const GroupNameParam *param, const paf::string &groupId,
			    const paf::string &onlineId);
	virtual ~SetGroupNameRequest();

	virtual int GetMethod() const { return METHOD_PUT; }
	virtual SceSize GetContentLength();
	virtual const char *GetContentType() const;
	virtual int Send();
	virtual int Receive();

private:
	paf::string m_body;			/* +0x90 */
};

class LeaveGroupRequest : public WebApiRequest {
public:
	LeaveGroupRequest(const void *param, const paf::string &groupId,
			  const paf::string &onlineId);
	virtual ~LeaveGroupRequest();

	virtual int GetMethod() const { return METHOD_DELETE; }
};

class DeleteMessagesRequest : public WebApiRequest {
public:
	DeleteMessagesRequest(const SceUInt64 *uids, SceUInt32 count, const paf::string &groupId,
			      const paf::string &onlineId);
	virtual ~DeleteMessagesRequest();

	virtual int GetMethod() const { return METHOD_DELETE; }
};

/* gets messages of one group */
class GetMessagesRequest : public WebApiRequest, public JsonSaxParser {
public:
	enum Fields {
		FIELDS_BODY		= 0,
		FIELDS_BODY_AND_GROUP	= 1,
		FIELDS_DEFAULT		= 2
	};

	/* gets the messages that wanted has, or the latest one when it has none */
	GetMessagesRequest(MessageMap *known, MessageGroup &wanted,
			   MessageGroup *group, int *newCount, int fields,
			   const paf::string &onlineId);
	virtual ~GetMessagesRequest();

	virtual int Receive();
	virtual bool NeedsLanguage() const { return true; }
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_GROUP		= 1,
		STATE_GROUP_ID		= 2,
		STATE_UPDATE_DATE	= 3,
		STATE_GROUP_DETAIL	= 4,
		STATE_GROUP_TYPE	= 5,
		STATE_GROUP_NAME	= 6,
		STATE_MEMBER_COUNT	= 7,
		STATE_MEMBERS		= 8,
		STATE_MEMBER_ID		= 9,
		STATE_UNSEEN_COUNT	= 10,
		STATE_USED_COUNT	= 11,
		STATE_MESSAGE_COUNT	= 12,
		STATE_MESSAGES		= 13,
		STATE_MESSAGE_UID	= 14,
		STATE_FAKE_UID		= 15,
		STATE_SEEN		= 16,
		STATE_USED		= 17,
		STATE_KIND		= 18,
		STATE_SENDER		= 19,
		STATE_SENT_MESSAGE_ID	= 20,
		STATE_SUBJECT		= 21,
		STATE_DATE		= 22,
		STATE_FROM_PS3		= 23,
		STATE_EXPIRED_DATE	= 24,
		STATE_CONTENT_KEYS	= 25,
		STATE_TITLE		= 26,
		STATE_TITLE_ID		= 27,
		STATE_TITLE_NAME	= 28,
		STATE_COMM_ID		= 29,
		STATE_CONTENT_ID	= 30,
		STATE_VOICE_SECONDS	= 31,
		STATE_BODY		= 32
	};

	SceUInt32 m_state;			/* +0xAC */
	MessageMap *m_known;		/* +0xB0 */
	MessageGroup *m_group;			/* +0xB4 */
	int *m_newCount;			/* +0xB8 */
	paf::string m_onlineId;			/* +0xBC: the user's */
	SceUInt64 m_messageUid;			/* +0xC8 */
	SceUInt64 m_fakeUid;			/* +0xD0 */
	Message m_message;			/* +0xD8 */
};

/* gets the user's groups */
class ListGroupsRequest : public WebApiRequest, public JsonSaxParser {
public:
	ListGroupsRequest(MessageGroupMap *groups, GroupIdMap *localIds, SceUInt64 *checkDate,
			  SceUInt64 flags, const paf::string &onlineId);
	virtual ~ListGroupsRequest();

	virtual int Receive();
	virtual bool NeedsLanguage() const { return true; }
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_GROUPS		= 1,
		STATE_GROUP_ID		= 2,
		STATE_UPDATE_DATE	= 3,
		STATE_UNSEEN_COUNT	= 4,
		STATE_USED_COUNT	= 5,
		STATE_MESSAGE_COUNT	= 6,
		STATE_LATEST		= 7,
		STATE_LATEST_UID	= 8,
		STATE_CHECK_DATE	= 9
	};

	SceUInt32 m_state;			/* +0xAC */
	MessageGroupMap *m_groups;		/* +0xB0 */
	GroupIdMap *m_localIds;			/* +0xB4 */
	SceUInt64 *m_checkDate;			/* +0xB8 */
	MessageGroup m_group;			/* +0xC0 */
	SceUInt64 m_nextLocalId;		/* +0x120: for a group that the database lacks */
};

class GetLastInvitationRequest : public WebApiRequest, public JsonSaxParser {
public:
	GetLastInvitationRequest(const paf::string &onlineId, paf::string *invitationId);
	virtual ~GetLastInvitationRequest();

	virtual int GetApiGroup() const { return API_GROUP_SESSION_INVITATION; }
	virtual int Receive();
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_INVITATION_ID	= 1
	};

	SceUInt32 m_state;			/* +0xAC */
	paf::string *m_invitationId;		/* +0xB0 */
};

class DeleteInvitationRequest : public WebApiRequest {
public:
	DeleteInvitationRequest(const paf::string &invitationId, const paf::string &onlineId);
	virtual ~DeleteInvitationRequest();

	virtual int GetMethod() const { return METHOD_DELETE; }
	virtual int GetApiGroup() const { return API_GROUP_SESSION_INVITATION; }
};

/* gets the IDs and the flags of the user's invitations */
class ListInvitationsRequest : public WebApiRequest, public JsonSaxParser {
public:
	ListInvitationsRequest(InvitationMap *invitations, const paf::string &onlineId);
	virtual ~ListInvitationsRequest();

	virtual int GetApiGroup() const { return API_GROUP_SESSION_INVITATION; }
	virtual int Receive();
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_INVITATIONS	= 1,
		STATE_INVITATION_ID	= 2,
		STATE_SESSION_ID	= 3,
		STATE_SEEN		= 4,
		STATE_USED		= 5,
		STATE_EXPIRED		= 6
	};

	SceUInt32 m_state;			/* +0xAC */
	InvitationMap *m_invitations;		/* +0xB0 */
	paf::string m_invitationId;		/* +0xB4 */
	Invitation m_invitation;		/* +0xC0 */
};

/* gets invitations with all they have */
class GetInvitationsRequest : public WebApiRequest, public JsonSaxParser {
public:
	GetInvitationsRequest(InvitationMap *invitations, SyncStatus *status,
			      paf::vector<paf::string> &invitationIds,
			      const paf::string &onlineId);
	virtual ~GetInvitationsRequest();

	virtual int GetApiGroup() const { return API_GROUP_SESSION_INVITATION; }
	virtual int Receive();
	virtual bool NeedsLanguage() const { return true; }
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_INVITATIONS	= 1,
		STATE_INVITATION_ID	= 2,
		STATE_DATE		= 3,
		STATE_SEEN		= 4,
		STATE_USED		= 5,
		STATE_EXPIRED		= 6,
		STATE_MESSAGE		= 7,
		STATE_PLATFORMS		= 8,
		STATE_FROM_USER		= 9,
		STATE_ONLINE_ID		= 10,
		STATE_FROM_PS3		= 11,
		STATE_INDEX_ICON	= 12,
		STATE_EXPIRED_DATE	= 13,
		STATE_TITLE		= 14,
		STATE_TITLE_ID		= 15,
		STATE_TITLE_NAME	= 16,
		STATE_COMM_ID		= 17,
		STATE_CONTENT_ID	= 18,
		STATE_POST_TYPE		= 19
	};

	SceUInt32 m_state;			/* +0xAC */
	paf::vector<paf::string> &m_ids;	/* +0xB0 */
	InvitationMap *m_invitations;		/* +0xB4 */
	SyncStatus *m_status;			/* +0xB8 */
	paf::string m_invitationId;		/* +0xBC */
	Invitation m_invitation;		/* +0xC8 */
};

class SetInvitationFlagsRequest : public WebApiRequest {
public:
	SetInvitationFlagsRequest(paf::string invitationId, SceUInt32 flags,
				  const paf::string &onlineId);
	virtual ~SetInvitationFlagsRequest();

	virtual int GetMethod() const { return METHOD_PUT; }
	virtual int GetApiGroup() const { return API_GROUP_SESSION_INVITATION; }
	virtual SceSize GetContentLength();
	virtual const char *GetContentType() const;
	virtual int Send();

private:
	paf::string m_body;			/* +0x90 */
	bool m_enabled;				/* +0x9C */
};

class DeleteGameDataRequest : public WebApiRequest {
public:
	DeleteGameDataRequest(SceUInt64 itemId, const paf::string &onlineId);
	virtual ~DeleteGameDataRequest();

	virtual int GetMethod() const { return METHOD_DELETE; }
	virtual int GetApiGroup() const { return API_GROUP_GAME_CUSTOM_DATA; }
};

/* gets the IDs and the flags of the user's game data */
class ListGameDataRequest : public WebApiRequest, public JsonSaxParser {
public:
	ListGameDataRequest(GameDataMap *items, SceUInt64 *checkDate, SceUInt64 flags,
			    const paf::string &onlineId);
	virtual ~ListGameDataRequest();

	virtual int GetApiGroup() const { return API_GROUP_GAME_CUSTOM_DATA; }
	virtual int Receive();
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_ITEMS		= 1,
		STATE_ITEM_ID		= 2,
		STATE_SEEN		= 3,
		STATE_USED		= 4,
		STATE_CHECK_DATE	= 5
	};

	SceUInt32 m_state;			/* +0xAC */
	GameDataMap *m_items;			/* +0xB0 */
	SceUInt64 *m_checkDate;			/* +0xB4 */
	SceUInt64 m_itemId;			/* +0xB8 */
	GameData m_item;			/* +0xC0 */
};

/* gets a game datum with all it has */
class GetGameDataRequest : public WebApiRequest, public JsonSaxParser {
public:
	GetGameDataRequest(GameDataMap *items, SyncStatus *status, SceUInt64 itemId,
			   const paf::string &onlineId);
	virtual ~GetGameDataRequest();

	virtual int GetApiGroup() const { return API_GROUP_GAME_CUSTOM_DATA; }
	virtual int Receive();
	virtual bool NeedsLanguage() const { return true; }
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_ITEM		= 1,
		STATE_ITEM_ID		= 2,
		STATE_FROM_USER		= 3,
		STATE_ONLINE_ID		= 4,
		STATE_FROM_PS3		= 5,
		STATE_TO_ONLINE_IDS	= 6,
		STATE_SEEN		= 7,
		STATE_USED		= 8,
		STATE_SUBJECT		= 9,
		STATE_DATE		= 10,
		STATE_CONTENT_KEYS	= 11,
		STATE_MESSAGE		= 12,
		STATE_GAME_DATA		= 13,
		STATE_EXPIRED_DATE	= 14,
		STATE_PLATFORMS		= 15,
		STATE_TITLE		= 16,
		STATE_TITLE_ID		= 17,
		STATE_TITLE_NAME	= 18,
		STATE_COMM_ID		= 19,
		STATE_CONTENT_ID	= 20,
		STATE_SENT_MESSAGE_ID	= 21,
		STATE_ATTACHMENT	= 22,
		STATE_ATTACHMENT_TYPE	= 23,
		STATE_ATTACHMENT_VALUE	= 24,
		STATE_POST_TYPE		= 25
	};

	SceUInt32 m_state;			/* +0xAC */
	SceUInt64 m_itemId;			/* +0xB0 */
	GameDataMap *m_items;			/* +0xB8 */
	SyncStatus *m_status;			/* +0xBC */
	paf::string m_onlineId;			/* +0xC0: the user's */
	paf::vector<paf::string> m_toOnlineIds;	/* +0xCC */
	GameData m_item;			/* +0xE0 */
};

class SetGameDataFlagsRequest : public WebApiRequest {
public:
	SetGameDataFlagsRequest(SceUInt64 itemId, SceUInt32 flags, const paf::string &onlineId);
	virtual ~SetGameDataFlagsRequest();

	virtual int GetMethod() const { return METHOD_PUT; }
	virtual int GetApiGroup() const { return API_GROUP_GAME_CUSTOM_DATA; }
	virtual SceSize GetContentLength();
	virtual const char *GetContentType() const;
	virtual int Send();

private:
	paf::string m_body;			/* +0x90 */
};

/* sets the flags of messages of one group */
class SetMessagesFlagsRequest : public WebApiRequest {
public:
	SetMessagesFlagsRequest(const SceUInt64 *uids, SceUInt32 count, SceUInt32 flags,
				const paf::string &groupId, const paf::string &onlineId);
	virtual ~SetMessagesFlagsRequest();

	virtual int GetMethod() const { return METHOD_PUT; }
	virtual SceSize GetContentLength();
	virtual const char *GetContentType() const;
	virtual int Send();
	virtual bool IsNeeded() const { return m_needed; }

private:
	bool m_needed;				/* +0x90 */
	paf::string m_body;			/* +0x94 */
};

/* takes out of targets what has nothing new since those dates */
class CheckUpdatesRequest : public WebApiRequest, public JsonSaxParser {
public:
	CheckUpdatesRequest(SceUInt64 groupDate, SceUInt64 gameDataDate, SceUInt64 systemDate,
			    SceUInt32 *targets, const paf::string &onlineId);
	virtual ~CheckUpdatesRequest();

	virtual int Receive();
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_SERVICE		= 1,
		STATE_GROUPS		= 2,
		STATE_GAME_DATA		= 3,
		STATE_SYSTEM		= 4
	};

	SceUInt32 m_state;			/* +0xAC */
	SceUInt32 *m_targets;			/* +0xB0 */
};

/* gets a message's attachment into the database's files */
class GetAttachmentRequest : public WebApiRequest, public JsonSaxParser {
public:
	GetAttachmentRequest(SceUInt64 groupId, SceUInt64 uid, SceUInt64 serialId,
			     const paf::string &onlineId, const paf::string &serverGroupId,
			     const char *name, MessagesDb *db);
	virtual ~GetAttachmentRequest();

	virtual int GetApiGroup() const { return m_apiGroup; }
	virtual int Receive();
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_MESSAGE		= 1,
		STATE_URL		= 2,
		STATE_BODY		= 3
	};

	int ReceiveText(IntrusivePtr<FileStream> &stream);
	int ReceiveFile(IntrusivePtr<FileStream> &stream);

	SceUInt64 m_groupId;			/* +0xB0 */
	SceUInt64 m_serialId;			/* +0xB8 */
	paf::string m_name;			/* +0xC0 */
	MessagesDb *m_db;			/* +0xCC */
	int m_apiGroup;				/* +0xD0 */
	SceUInt32 m_state;			/* +0xD4 */
	bool m_isText;				/* +0xD8: a text in a JSON object */
	paf::string m_text;			/* +0xDC */
};

class SendMessageRequest : public WebApiRequest, public JsonSaxParser {
public:
	SendMessageRequest(const SendParam *param, paf::string *groupId,
			   paf::string *sentMessageId, const paf::string &onlineId);
	virtual ~SendMessageRequest();

	virtual int GetMethod() const { return METHOD_POST; }
	virtual SceSize GetContentLength();
	virtual const char *GetContentType() const;
	virtual int Send();
	virtual int Receive();
	virtual bool IsNeeded() const { return m_needed; }
	virtual int GetApiGroup() const { return m_apiGroup; }
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_GROUP_ID		= 1,
		STATE_UPDATE_DATE	= 2,
		STATE_SENT_MESSAGE_ID	= 3
	};

	SceUInt32 m_state;			/* +0xAC */
	bool m_needed;				/* +0xB0 */
	paf::string *m_groupId;			/* +0xB4 */
	paf::string *m_sentMessageId;		/* +0xB8 */
	const SendParam *m_param;		/* +0xBC */
	paf::string m_onlineId;			/* +0xC0 */
	int m_apiGroup;				/* +0xCC */
	paf::string m_contentType;		/* +0xD0 */
};

class SetMessageFlagsRequest : public WebApiRequest {
public:
	SetMessageFlagsRequest(SceUInt64 uid, SceUInt32 flags, const paf::string &groupId,
			       const paf::string &onlineId);
	virtual ~SetMessageFlagsRequest();

	virtual int GetMethod() const { return METHOD_PUT; }
	virtual SceSize GetContentLength();
	virtual const char *GetContentType() const;
	virtual int Send();

private:
	paf::string m_body;			/* +0x90 */
};

/* deletes the messages of those IDs, which have commas between them */
class DeleteSystemMessagesRequest : public WebApiRequest {
public:
	DeleteSystemMessagesRequest(const paf::string &uids, const paf::string &onlineId);
	virtual ~DeleteSystemMessagesRequest();

	virtual int GetMethod() const { return METHOD_DELETE; }
};

/* gets the IDs and the flags of the system's messages */
class ListSystemMessagesRequest : public WebApiRequest, public JsonSaxParser {
public:
	ListSystemMessagesRequest(SystemMessageMap *messages, SceUInt64 *checkDate,
				  SceUInt64 flags, const paf::string &onlineId);
	virtual ~ListSystemMessagesRequest();

	virtual int Receive();
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_MESSAGES		= 1,
		STATE_MESSAGE_UID	= 2,
		STATE_SEEN		= 3,
		STATE_OPENED		= 4,
		STATE_CHECK_DATE	= 5
	};

	SceUInt32 m_state;			/* +0xAC */
	SystemMessageMap *m_messages;		/* +0xB0 */
	SceUInt64 *m_checkDate;			/* +0xB4 */
	SceUInt64 m_messageUid;			/* +0xB8 */
	SystemMessage m_message;		/* +0xC0 */
};

/* gets messages of the system with all they have */
class GetSystemMessagesRequest : public WebApiRequest, public JsonSaxParser {
public:
	GetSystemMessagesRequest(SystemMessageMap *messages, SyncStatus *status,
				 const paf::string &uids, const paf::string &onlineId);
	virtual ~GetSystemMessagesRequest();

	virtual int Receive();
	virtual void OnEvent(const Event &event);

private:
	enum State {
		STATE_NONE		= 0,
		STATE_MESSAGES		= 1,
		STATE_MESSAGE_UID	= 2,
		STATE_FROM_USER		= 3,
		STATE_DISPLAY_NAME	= 4,
		STATE_SEEN		= 5,
		STATE_OPENED		= 6,
		STATE_KIND		= 7,
		STATE_DATE		= 8,
		STATE_SUBJECT		= 9,
		STATE_SENT_MESSAGE_ID	= 10,
		STATE_GROUP_NAME	= 11,
		STATE_CONTENT_KEYS	= 12,
		STATE_EXPIRED_DATE	= 13,
		STATE_TITLE		= 14,
		STATE_TITLE_ID		= 15,
		STATE_TITLE_NAME	= 16,
		STATE_COMM_ID		= 17,
		STATE_CONTENT_ID	= 18,
		STATE_AVATAR_URL	= 19,
		STATE_BODY		= 21
	};

	SceUInt32 m_state;			/* +0xAC */
	SystemMessageMap *m_messages;		/* +0xB0 */
	SyncStatus *m_status;			/* +0xB4 */
	SceUInt64 m_messageUid;			/* +0xB8 */
	SystemMessage m_message;		/* +0xC0 */
};

/* sets one flag of the messages of those IDs, which have commas between them */
class SetSystemMessageFlagsRequest : public WebApiRequest {
public:
	SetSystemMessageFlagsRequest(const paf::string &uids, SceUInt32 flags,
				     const paf::string &onlineId);
	virtual ~SetSystemMessageFlagsRequest();

	virtual int GetMethod() const { return METHOD_PUT; }
	virtual SceSize GetContentLength();
	virtual const char *GetContentType() const;
	virtual int Send();

private:
	paf::string m_body;			/* +0x90 */
};

}

#endif
