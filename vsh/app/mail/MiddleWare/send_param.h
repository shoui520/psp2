/* What the clients pass to have a message sent or a group changed. */
#ifndef MAIL_MIDDLEWARE_SEND_PARAM_H
#define MAIL_MIDDLEWARE_SEND_PARAM_H

#include <scetypes.h>

namespace msgmw {

/* the kinds of messages */
enum {
	MESSAGE_KIND_TEXT		= 1,
	MESSAGE_KIND_IMAGE		= 3,
	MESSAGE_KIND_INVITATION		= 4,
	MESSAGE_KIND_GAME_DATA		= 7,
	MESSAGE_KIND_8			= 8,
	MESSAGE_KIND_9			= 9,
	MESSAGE_KIND_VOICE		= 1011,
	MESSAGE_KIND_CALENDAR		= 1012,
	MESSAGE_KIND_PARTY		= 2002
};

/* a message to send */
struct SendParam {
	enum {
		TARGET_GROUP		= 1,	/* the group with that ID */
		TARGET_ONLINE_IDS	= 2,	/* users by their online IDs */
		TARGET_NP_IDS		= 3	/* users by their NP IDs */
	};

	enum {
		FLAG_RESPOND_NOW	= 1	/* without the result */
	};

	int id;				/* +0x000: the client's number of the request */
	int target;			/* +0x004 */
	SceUInt64 groupId;		/* +0x008: or the number of users */
	SceUInt32 kind;			/* +0x010 */
	SceUInt64 fakeUid;		/* +0x018 */
	char boundary[49];		/* +0x020: of the parts of the request */
	union {
		char users[99][17];	/* +0x051 */
		char npIds[46][36];	/* +0x051 */
	};
	char path[256];			/* +0x6E4: the request's text */
	wchar_t groupName[129];		/* +0x7E4 */
	wchar_t body[513];		/* +0x8E6 */
	int dataOffset;			/* +0xCE8: the attachment's place in the request */
	SceUInt32 dataSize;		/* +0xCEC */
	char dataName[33];		/* +0xCF0 */
	char dataType[33];		/* +0xD11 */
	SceUInt64 flags;		/* +0xD38 */
	SceUInt32 voiceSeconds;		/* +0xD40 */
	char reserved[252];
	int checksum;			/* +0xE40 */
};

/* what a client gets for it */
struct SendResult {
	int id;				/* +0x00 */
	SceUInt64 groupId;		/* +0x08 */
	char sentMessageId[100];	/* +0x10 */
};

/* the flags to set of one message */
struct MessageFlagsParam {
	int id;				/* +0x00 */
	SceUInt64 groupId;		/* +0x08 */
	SceUInt64 uid;			/* +0x10 */
	SceUInt32 flags;		/* +0x18 */
};

/* messages of one group, and the flags to set of them */
struct MessageListParam {
	int id;				/* +0x000 */
	SceUInt64 groupId;		/* +0x008 */
	SceUInt64 uids[200];		/* +0x010 */
	SceUInt8 count;			/* +0x650 */
	SceUInt32 flags;		/* +0x654 */
};

/* the name to give to a group */
struct GroupNameParam {
	int id;				/* +0x00 */
	SceUInt64 groupId;		/* +0x08 */
	wchar_t name[129];		/* +0x10 */
};

struct GroupParam {
	int id;				/* +0x00 */
	SceUInt64 groupId;		/* +0x08 */
};

/* the message whose attachments to get */
struct AttachmentParam {
	int id;				/* +0x00 */
	SceUInt64 groupId;		/* +0x08 */
	SceUInt64 uid;			/* +0x10 */
};

/* an attachment's thumbnail that the client made */
struct ThumbnailParam {
	int id;				/* +0x000 */
	SceUInt64 groupId;		/* +0x008 */
	SceUInt64 serialId;		/* +0x010 */
	char path[256];			/* +0x018 */
};

/* the users to put into a group */
struct GroupMembersParam {
	int id;				/* +0x000 */
	SceUInt64 groupId;		/* +0x008 */
	char users[99][17];		/* +0x010 */
	SceUInt8 count;			/* +0x6A3 */
};

}

#endif
