/* The groups and messages as the servers and the database give them. */
#ifndef MAIL_MIDDLEWARE_MESSAGE_DATA_H
#define MAIL_MIDDLEWARE_MESSAGE_DATA_H

#include <scetypes.h>
#include <std/map>
#include <std/string>
#include <std/vector>
#include "mw_types.h"

namespace msgmw {

/* m_flags; what the user did that the server does not know yet has the flag 16 bits higher, too */
enum {
	MESSAGE_FLAG_SEEN		= 0x00000001,
	MESSAGE_FLAG_USED		= 0x00000004,
	MESSAGE_FLAG_EXPIRED		= 0x00000008,
	MESSAGE_FLAG_OPENED		= 0x00000010,
	MESSAGE_FLAG_SEEN_PENDING	= 0x00010000,
	MESSAGE_FLAG_USED_PENDING	= 0x00040000,
	MESSAGE_FLAG_OPENED_PENDING	= 0x00100000
};

/* m_states */
enum {
	MESSAGE_STATE_INDEX_ICON	= 0x0002,	/* has an image */
	MESSAGE_STATE_SENT		= 0x0004,	/* is the user's own */
	MESSAGE_STATE_STORED		= 0x0008,	/* was put in when it was sent */
	MESSAGE_STATE_SENDING		= 0x0010,	/* is not sent yet */
	MESSAGE_STATE_FROM_PS3		= 0x0020,
	MESSAGE_STATE_NO_LAUNCH		= 0x0080,	/* the application is not told */
	MESSAGE_STATE_URL		= 0x0100	/* the attachment is a URL */
};

/* the IDs from which the database's own groups start, one after another */
static const SceUInt64 LOCAL_GROUP_NEW		= 0xFFFFFFFFFFFF0000ULL;	/* no ID yet */
static const SceUInt64 LOCAL_GROUP_GAME_DATA	= 0xFFFFFFFFFFFE0000ULL;
static const SceUInt64 LOCAL_GROUP_INVITATIONS	= 0xFFFFFFFFFFFD0000ULL;
static const SceUInt64 LOCAL_GROUP_LOCAL	= 0xFFFFFFFFFFFC0000ULL;
static const SceUInt64 LOCAL_GROUP_ROW_IDS	= 0xFFFFFFFFFFFB0000ULL;
static const SceUInt64 LOCAL_GROUP_SENDING	= 0xFFFFFFFFFFFA0000ULL;
static const SceUInt64 LOCAL_GROUP_SYSTEM	= 0xFFFFFFFFFFF90000ULL;

/* the event that tells an application of what came for it */
enum {
	SYSTEM_EVENT_NEW_MESSAGE	= 0x10000005
};

extern "C" int sceAppMgrSendSystemEvent2(const char *appName, const char *npCommId, int event);

/* a message of a group */
class Message : public HeapObj {
public:
	Message() : m_fakeUid(0), m_date(0), m_flags(0), m_states(0), m_expiredDate(0), m_kind(1),
		m_voiceSeconds(0)
	{
	}
	virtual ~Message() {}

	SceUInt64 m_rowId;			/* +0x08 */
	SceUInt64 m_fakeUid;			/* +0x10 */
	SceUInt64 m_date;			/* +0x18 */
	SceUInt32 m_flags;			/* +0x20 */
	SceUInt64 m_states;			/* +0x28 */
	SceUInt64 m_expiredDate;		/* +0x30 */
	paf::string m_onlineId;			/* +0x38: the sender's */
	paf::wstring m_subject;			/* +0x44 */
	paf::wstring m_body;			/* +0x50 */
	SceUInt32 m_kind;			/* +0x5C */
	SceUInt32 m_voiceSeconds;			/* +0x60 */
	paf::string m_sentMessageId;		/* +0x64 */
	paf::vector<paf::string> m_contentKeys;	/* +0x70 */
	paf::string m_npTitleId;		/* +0x80 */
	paf::string m_npTitleName;		/* +0x8C */
	paf::string m_npCommId;			/* +0x98 */
	paf::string m_contentId;		/* +0xA4 */
};

/* an invitation to a session */
class Invitation : public HeapObj {
public:
	Invitation() : m_states(0), m_rowId(0), m_flags(0), m_date(0), m_expiredDate(0) {}
	virtual ~Invitation() {}

	SceUInt32 m_states;			/* +0x04 */
	SceUInt64 m_rowId;			/* +0x08 */
	SceUInt32 m_flags;			/* +0x10 */
	SceUInt64 m_date;			/* +0x18 */
	SceUInt64 m_expiredDate;		/* +0x20 */
	paf::string m_onlineId;			/* +0x28 */
	paf::string m_subject;			/* +0x34 */
	paf::string m_message;			/* +0x40 */
	paf::string m_npTitleId;		/* +0x4C */
	paf::string m_npTitleName;		/* +0x58 */
	paf::string m_npCommId;			/* +0x64 */
	paf::string m_contentId;		/* +0x70 */
	paf::string m_platforms;		/* +0x7C: ",psvita," */
	paf::string m_sessionId;		/* +0x88 */
};

/* data of a game that another user sent */
class GameData : public HeapObj {
public:
	GameData() : m_states(0), m_rowId(0), m_flags(0), m_date(0), m_expiredDate(0) {}
	virtual ~GameData() {}

	SceUInt32 m_states;			/* +0x04 */
	SceUInt64 m_rowId;			/* +0x08 */
	SceUInt32 m_flags;			/* +0x10 */
	SceUInt64 m_date;			/* +0x18 */
	SceUInt64 m_expiredDate;		/* +0x20 */
	paf::string m_onlineId;			/* +0x28 */
	paf::string m_subject;			/* +0x34 */
	paf::string m_message;			/* +0x40 */
	paf::string m_npTitleId;		/* +0x4C */
	paf::string m_npTitleName;		/* +0x58 */
	paf::string m_npCommId;			/* +0x64 */
	paf::string m_contentId;		/* +0x70 */
	paf::string m_platforms;		/* +0x7C */
	paf::string m_sentMessageId;		/* +0x88 */
};

/* a message of the system */
class SystemMessage : public HeapObj {
public:
	SystemMessage() : m_states(0), m_flags(0), m_kind(1), m_date(0), m_expiredDate(0) {}
	virtual ~SystemMessage() {}

	SceUInt32 m_states;			/* +0x04 */
	SceUInt64 m_rowId;			/* +0x08 */
	SceUInt32 m_flags;			/* +0x10 */
	SceUInt32 m_kind;			/* +0x14 */
	SceUInt64 m_date;			/* +0x18 */
	SceUInt64 m_expiredDate;		/* +0x20 */
	paf::string m_subject;			/* +0x28 */
	paf::string m_body;			/* +0x34 */
	paf::string m_groupName;		/* +0x40 */
	paf::string m_displayName;		/* +0x4C: the sender's */
	paf::string m_avatarUrl;		/* +0x58 */
	paf::string m_npTitleId;		/* +0x64 */
	paf::string m_npTitleName;		/* +0x70 */
	paf::string m_npCommId;			/* +0x7C */
	paf::string m_contentId;		/* +0x88 */
	paf::string m_sentMessageId;		/* +0x94 */
	paf::vector<paf::string> m_contentKeys;	/* +0xA0 */
};

typedef paf::map<SceUInt64, Message> MessageMap;
typedef paf::map<paf::string, Invitation> InvitationMap;
typedef paf::map<SceUInt64, GameData> GameDataMap;
typedef paf::map<SceUInt64, SystemMessage> SystemMessageMap;

/* a group of users and its messages */
class MessageGroup : public HeapObj {
public:
	MessageGroup() : m_updateDate(0), m_localId(0), m_type(0), m_latestUid(0),
		m_messageCount(0), m_unseenCount(0), m_usedCount(0)
	{
	}
	virtual ~MessageGroup() {}

	SceUInt64 m_updateDate;			/* +0x08 */
	SceUInt64 m_localId;			/* +0x10 */
	paf::string m_groupId;			/* +0x18 */
	paf::string m_name;			/* +0x24 */
	paf::string m_members;			/* +0x30: with a comma between two */
	SceUInt32 m_type;			/* +0x3C */
	SceUInt64 m_latestUid;			/* +0x40 */
	int m_messageCount;			/* +0x48 */
	int m_unseenCount;			/* +0x4C */
	int m_usedCount;			/* +0x50 */
	MessageMap m_messages;			/* +0x54 */
};

/* whether one has messages, or flags of them, that the other does not have */
inline bool HasOtherMessages(const MessageGroup &group, const MessageGroup &other)
{
	return group.m_latestUid != other.m_latestUid ||
		group.m_messageCount != other.m_messageCount ||
		group.m_unseenCount != other.m_unseenCount ||
		group.m_usedCount != other.m_usedCount;
}

typedef paf::map<SceUInt64, MessageGroup> MessageGroupMap;
/* the database's IDs of the server's groups */
typedef paf::map<paf::string, SceUInt64> GroupIdMap;

}

#endif
