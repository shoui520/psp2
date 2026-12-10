/*
 * np/np_matching2.h: NP Matching 2 library, under Sony's names and with Sony's definitions
 * (SDK Release 03.570.011, target/include/np/np_matching2.h).
 */
#ifndef _SCE_NP_MATCHING2_H_
#define _SCE_NP_MATCHING2_H_

#include <stdbool.h>
#include <scetypes.h>
#include <rtc.h>
#include <net/in.h>
#include <np/np_auth.h>
#include <np/np_common.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_MAX_SIZE	64
#define SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_MAX_SIZE		256
#define SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_MAX_SIZE		256
#define SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_MAX_SIZE		64
#define SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_MAX_SIZE		256
#define SCE_NP_MATCHING2_LOBBYMEMBER_BIN_ATTR_INTERNAL_MAX_SIZE		64
#define SCE_NP_MATCHING2_USER_BIN_ATTR_MAX_SIZE				128
#define SCE_NP_MATCHING2_CHAT_MSG_MAX_SIZE				1024
#define SCE_NP_MATCHING2_BIN_MSG_MAX_SIZE				1024
#define SCE_NP_MATCHING2_PRESENCE_OPTION_DATA_MAX_SIZE			16

typedef struct SceNpMatching2MemoryInfo {
	SceSize totalMemSize;
	SceSize curMemUsage;
	SceSize maxMemUsage;
	SceUChar8 reserved[12];
} SceNpMatching2MemoryInfo;

#define SCE_NP_MATCHING2_INVALID_SERVER_ID		(0)
typedef SceUShort16 SceNpMatching2ServerId;

#define SCE_NP_MATCHING2_INVALID_WORLD_ID		(0)
typedef SceUInt32 SceNpMatching2WorldId;
typedef SceUShort16 SceNpMatching2WorldNumber;

#define SCE_NP_MATCHING2_INVALID_LOBBY_ID		(0)
typedef SceUInt64 SceNpMatching2LobbyId;
typedef SceUShort16 SceNpMatching2LobbyNumber;

#define SCE_NP_MATCHING2_INVALID_ROOM_ID		(0)
typedef SceUInt64 SceNpMatching2RoomId;
typedef SceUShort16 SceNpMatching2RoomNumber;

#define SCE_NP_MATCHING2_INVALID_CONTEXT_ID		(0)
typedef SceUShort16 SceNpMatching2ContextId;

#define SCE_NP_MATCHING2_INVALID_REQUEST_ID		(0)
typedef SceUInt32 SceNpMatching2RequestId;
typedef SceUInt32 SceNpMatching2SignalingRequestId;

typedef SceUChar8 SceNpMatching2NatType;

#define SCE_NP_MATCHING2_OPERATOR_EQ			1
#define SCE_NP_MATCHING2_OPERATOR_NE			2
#define SCE_NP_MATCHING2_OPERATOR_LT			3
#define SCE_NP_MATCHING2_OPERATOR_LE			4
#define SCE_NP_MATCHING2_OPERATOR_GT			5
#define SCE_NP_MATCHING2_OPERATOR_GE			6
typedef SceUChar8 SceNpMatching2Operator;

#define SCE_NP_MATCHING2_CASTTYPE_BROADCAST		1
#define SCE_NP_MATCHING2_CASTTYPE_UNICAST		2
#define SCE_NP_MATCHING2_CASTTYPE_MULTICAST		3
#define SCE_NP_MATCHING2_CASTTYPE_MULTICAST_TEAM	4
typedef SceUChar8 SceNpMatching2CastType;

#define SCE_NP_MATCHING2_SESSION_PASSWORD_SIZE		8
typedef struct SceNpMatching2SessionPassword {
	SceUChar8 data[SCE_NP_MATCHING2_SESSION_PASSWORD_SIZE];
} SceNpMatching2SessionPassword;

#define SCE_NP_MATCHING2_SESSION_TYPE_LOBBY		1
#define SCE_NP_MATCHING2_SESSION_TYPE_ROOM		2
typedef SceUChar8 SceNpMatching2SessionType;

#define SCE_NP_MATCHING2_EVENT_CAUSE_LEAVE_ACTION		1
#define SCE_NP_MATCHING2_EVENT_CAUSE_KICKOUT_ACTION		2
#define SCE_NP_MATCHING2_EVENT_CAUSE_GRANT_OWNER_ACTION		3
#define SCE_NP_MATCHING2_EVENT_CAUSE_SERVER_OPERATION		4
#define SCE_NP_MATCHING2_EVENT_CAUSE_MEMBER_DISAPPEARED		5
#define SCE_NP_MATCHING2_EVENT_CAUSE_SERVER_INTERNAL		6
#define SCE_NP_MATCHING2_EVENT_CAUSE_CONNECTION_ERROR		7
#define SCE_NP_MATCHING2_EVENT_CAUSE_NP_SIGNED_OUT		8
#define SCE_NP_MATCHING2_EVENT_CAUSE_SYSTEM_ERROR		9
#define SCE_NP_MATCHING2_EVENT_CAUSE_CONTEXT_ERROR		10
#define SCE_NP_MATCHING2_EVENT_CAUSE_CONTEXT_ACTION		11
typedef SceUChar8 SceNpMatching2EventCause;

#define SCE_NP_MATCHING2_PRESENCE_OPTION_DATA_SIZE	16
typedef struct SceNpMatching2PresenceOptionData {
	SceUChar8 data[SCE_NP_MATCHING2_PRESENCE_OPTION_DATA_SIZE];
	SceSize len;
} SceNpMatching2PresenceOptionData;

typedef SceUShort16 SceNpMatching2AttributeId;

#define SCE_NP_MATCHING2_LOBBY_FLAG_ATTR_MEMBER_NOTIFICATION		0x20000000
#define SCE_NP_MATCHING2_ROOM_FLAG_ATTR_OWNER_AUTO_GRANT		0x80000000
#define SCE_NP_MATCHING2_ROOM_FLAG_ATTR_CLOSED				0x40000000
#define SCE_NP_MATCHING2_ROOM_FLAG_ATTR_FULL				0x20000000
#define SCE_NP_MATCHING2_ROOM_FLAG_ATTR_HIDDEN				0x10000000
#define SCE_NP_MATCHING2_ROOM_FLAG_ATTR_GLOBAL_SEARCH_AVAILABLE		0x08000000
#define SCE_NP_MATCHING2_ROOM_FLAG_ATTR_NAT_TYPE_RESTRICTION		0x04000000
#define SCE_NP_MATCHING2_ROOM_FLAG_ATTR_PROHIBITIVE_MODE		0x02000000
#define SCE_NP_MATCHING2_LOBBYMEMBER_FLAG_ATTR_OWNER			0x80000000
#define SCE_NP_MATCHING2_ROOMMEMBER_FLAG_ATTR_OWNER			0x80000000
typedef SceUInt32 SceNpMatching2FlagAttr;

#define SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_NUM		8
#define SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID		0x004c
#define SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_8_ID		0x0053

typedef struct SceNpMatching2IntAttr {
	SceNpMatching2AttributeId id;
	SceUChar8 padding[2];
	SceUInt32 num;
} SceNpMatching2IntAttr;

#define SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_NUM			2
#define SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_1_ID			0x0037
#define SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_2_ID			0x0038
#define SCE_NP_MATCHING2_LOBBYMEMBER_BIN_ATTR_INTERNAL_NUM		1
#define SCE_NP_MATCHING2_LOBBYMEMBER_BIN_ATTR_INTERNAL_1_ID		0x0039
#define SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_NUM			2
#define SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_1_ID			0x0057
#define SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_2_ID			0x0058
#define SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_NUM		1
#define SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID		0x0059
#define SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_NUM		1
#define SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID		0x0054
#define SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_NUM			2
#define SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_1_ID			0x0055
#define SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_2_ID			0x0056
#define SCE_NP_MATCHING2_USER_BIN_ATTR_NUM				1
#define SCE_NP_MATCHING2_USER_BIN_ATTR_1_ID				0x005f

typedef struct SceNpMatching2BinAttr {
	SceNpMatching2AttributeId id;
	SceUChar8 padding[2];
	const void *ptr;
	SceSize size;
} SceNpMatching2BinAttr;

typedef struct SceNpMatching2RangeFilter {
	SceUInt32 startIndex;
	SceUInt32 max;
} SceNpMatching2RangeFilter;
#define SCE_NP_MATCHING2_RANGE_FILTER_START_INDEX_MIN	1
#define SCE_NP_MATCHING2_RANGE_FILTER_MAX		20

typedef struct SceNpMatching2IntSearchFilter {
	SceNpMatching2Operator searchOperator;
	SceUChar8 padding[3];
	SceNpMatching2IntAttr attr;
} SceNpMatching2IntSearchFilter;

typedef struct SceNpMatching2BinSearchFilter {
	SceNpMatching2Operator searchOperator;
	SceUChar8 padding[3];
	SceNpMatching2BinAttr attr;
} SceNpMatching2BinSearchFilter;

typedef struct SceNpMatching2Range {
	SceUInt32 startIndex;
	SceUInt32 total;
	SceUInt32 resultCount;
} SceNpMatching2Range;

typedef struct SceNpMatching2JoinedSessionInfo {
	SceNpMatching2SessionType sessionType;
	SceUChar8 padding[1];
	SceNpMatching2ServerId serverId;
	SceNpMatching2WorldId worldId;
	SceNpMatching2LobbyId lobbyId;
	SceNpMatching2RoomId roomId;
	SceRtcTick joinDate;
} SceNpMatching2JoinedSessionInfo;

typedef struct SceNpMatching2UserInfo {
	struct SceNpMatching2UserInfo *next;
	SceNpId npId;
	SceNpMatching2BinAttr *userBinAttr;
	SceUInt32 userBinAttrNum;
	SceNpMatching2JoinedSessionInfo *joinedSessionInfo;
	SceUInt32 joinedSessionInfoNum;
} SceNpMatching2UserInfo;

#define SCE_NP_MATCHING2_SERVER_STATUS_NONE		0
#define SCE_NP_MATCHING2_SERVER_STATUS_AVAILABLE	1
#define SCE_NP_MATCHING2_SERVER_STATUS_UNAVAILABLE	2
#define SCE_NP_MATCHING2_SERVER_STATUS_BUSY		3
#define SCE_NP_MATCHING2_SERVER_STATUS_MAINTENANCE	4
typedef SceUChar8 SceNpMatching2ServerStatus;

typedef struct SceNpMatching2Server {
	SceNpMatching2ServerId serverId;
	SceNpMatching2ServerStatus status;
	SceUChar8 padding[1];
} SceNpMatching2Server;

typedef struct SceNpMatching2World {
	struct SceNpMatching2World *next;
	SceNpMatching2WorldId worldId;
	SceUInt32 numOfLobby;
	SceUInt32 maxNumOfTotalLobbyMember;
	SceUInt32 curNumOfTotalLobbyMember;
	SceUInt32 curNumOfRoom;
	SceUInt32 curNumOfTotalRoomMember;
	bool withEntitlementId;
	SceNpEntitlementId entitlementId;
	SceUChar8 padding[3];
} SceNpMatching2World;

#define SCE_NP_MATCHING2_LOBBY_MAX_SLOT			256
#define SCE_NP_MATCHING2_INVALID_LOBBY_MEMBER_ID	(0)
typedef SceUShort16 SceNpMatching2LobbyMemberId;

typedef struct SceNpMatching2LobbyMemberBinAttrInternal {
	SceRtcTick updateDate;
	SceNpMatching2BinAttr data;
	SceUChar8 padding[4];
} SceNpMatching2LobbyMemberBinAttrInternal;

typedef struct SceNpMatching2LobbyMemberDataInternal {
	struct SceNpMatching2LobbyMemberDataInternal *next;
	SceNpId npId;
	SceRtcTick joinDate;
	SceNpMatching2LobbyMemberId memberId;
	SceUChar8 padding[2];
	SceNpMatching2FlagAttr flagAttr;
	SceNpMatching2JoinedSessionInfo *joinedSessionInfo;
	SceUInt32 joinedSessionInfoNum;
	SceNpMatching2LobbyMemberBinAttrInternal *lobbyMemberBinAttrInternal;
	SceUInt32 lobbyMemberBinAttrInternalNum;
} SceNpMatching2LobbyMemberDataInternal;

typedef struct SceNpMatching2LobbyMemberIdList {
	SceNpMatching2LobbyMemberId *memberId;
	SceUInt32 memberIdNum;
	SceNpMatching2LobbyMemberId me;
	SceUChar8 padding[6];
} SceNpMatching2LobbyMemberIdList;

typedef struct SceNpMatching2LobbyBinAttrInternal {
	SceRtcTick updateDate;
	SceNpMatching2LobbyMemberId updateMemberId;
	SceUChar8 padding[2];
	SceNpMatching2BinAttr data;
} SceNpMatching2LobbyBinAttrInternal;

typedef struct SceNpMatching2LobbyDataExternal {
	struct SceNpMatching2LobbyDataExternal *next;
	SceNpMatching2ServerId serverId;
	SceUChar8 serverIdPadding[2];
	SceNpMatching2WorldId worldId;
	SceUChar8 worldIdPadding[4];
	SceNpMatching2LobbyId lobbyId;
	SceUInt32 maxSlot;
	SceUInt32 curMemberNum;
	SceNpMatching2FlagAttr flagAttr;
	SceNpMatching2IntAttr *lobbySearchableIntAttrExternal;
	SceUInt32 lobbySearchableIntAttrExternalNum;
	SceNpMatching2BinAttr *lobbySearchableBinAttrExternal;
	SceUInt32 lobbySearchableBinAttrExternalNum;
	SceNpMatching2BinAttr *lobbyBinAttrExternal;
	SceUInt32 lobbyBinAttrExternalNum;
	SceUChar8 padding[4];
} SceNpMatching2LobbyDataExternal;

typedef struct SceNpMatching2LobbyDataInternal {
	SceNpMatching2ServerId serverId;
	SceUChar8 padding[2];
	SceNpMatching2WorldId worldId;
	SceNpMatching2LobbyId lobbyId;
	SceUInt32 maxSlot;
	SceNpMatching2LobbyMemberIdList memberIdList;
	SceNpMatching2FlagAttr flagAttr;
	SceNpMatching2LobbyBinAttrInternal *lobbyBinAttrInternal;
	SceUInt32 lobbyBinAttrInternalNum;
} SceNpMatching2LobbyDataInternal;

typedef union SceNpMatching2LobbyMessageDestination {
	SceNpMatching2LobbyMemberId unicastTarget;
	struct {
		const SceNpMatching2LobbyMemberId *memberId;
		SceUInt32 memberIdNum;
	} multicastTarget;
} SceNpMatching2LobbyMessageDestination;

#define SCE_NP_MATCHING2_ROOM_MAX_SLOT			64
#define SCE_NP_MATCHING2_ROOM_GROUP_ID_MAX		15
typedef SceUChar8 SceNpMatching2RoomGroupId;
#define SCE_NP_MATCHING2_INVALID_ROOM_MEMBER_ID		(0)
typedef SceUShort16 SceNpMatching2RoomMemberId;
#define SCE_NP_MATCHING2_INVALID_TEAM_ID		(0)
typedef SceUChar8 SceNpMatching2TeamId;
#define SCE_NP_MATCHING2_ROLE_MEMBER			1
#define SCE_NP_MATCHING2_ROLE_OWNER			2
typedef SceUChar8 SceNpMatching2Role;
#define SCE_NP_MATCHING2_BLOCKKICKFLAG_OK		0
#define SCE_NP_MATCHING2_BLOCKKICKFLAG_NG		1
typedef SceUChar8 SceNpMatching2BlockKickFlag;

#define SCE_NP_MATCHING2_GROUP_LABEL_SIZE		8
typedef struct SceNpMatching2GroupLabel {
	SceUChar8 data[SCE_NP_MATCHING2_GROUP_LABEL_SIZE];
} SceNpMatching2GroupLabel;

typedef SceUInt64 SceNpMatching2RoomPasswordSlotMask;
typedef SceUInt64 SceNpMatching2RoomJoinedSlotMask;

typedef struct SceNpMatching2RoomGroupConfig {
	SceUInt32 slotNum;
	bool withLabel;
	SceNpMatching2GroupLabel label;
	bool withPassword;
	SceUChar8 padding[2];
} SceNpMatching2RoomGroupConfig;

typedef struct SceNpMatching2RoomGroupPasswordConfig {
	SceNpMatching2RoomGroupId groupId;
	bool withPassword;
	SceUChar8 padding[1];
} SceNpMatching2RoomGroupPasswordConfig;

typedef struct SceNpMatching2RoomMemberBinAttrInternal {
	SceRtcTick updateDate;
	SceNpMatching2BinAttr data;
	SceUChar8 padding[4];
} SceNpMatching2RoomMemberBinAttrInternal;

typedef struct SceNpMatching2RoomGroup {
	SceNpMatching2RoomGroupId groupId;
	bool withPassword;
	bool withLabel;
	SceUChar8 padding[1];
	SceNpMatching2GroupLabel label;
	SceUInt32 slotNum;
	SceUInt32 curGroupMemberNum;
} SceNpMatching2RoomGroup;

typedef struct SceNpMatching2RoomMemberDataExternal {
	struct SceNpMatching2RoomMemberDataExternal *next;
	SceNpId npId;
	SceRtcTick joinDate;
	SceNpMatching2Role role;
	SceUChar8 padding[7];
} SceNpMatching2RoomMemberDataExternal;

typedef struct SceNpMatching2RoomMemberDataInternal {
	struct SceNpMatching2RoomMemberDataInternal *next;
	SceNpId npId;
	SceRtcTick joinDate;
	SceNpMatching2RoomMemberId memberId;
	SceNpMatching2TeamId teamId;
	SceUChar8 teamIdPadding[1];
	SceNpMatching2RoomGroup *roomGroup;
	SceNpMatching2NatType natType;
	SceUChar8 padding[3];
	SceNpMatching2FlagAttr flagAttr;
	SceNpMatching2RoomMemberBinAttrInternal *roomMemberBinAttrInternal;
	SceUInt32 roomMemberBinAttrInternalNum;
} SceNpMatching2RoomMemberDataInternal;

typedef struct SceNpMatching2RoomMemberDataInternalList {
	SceNpMatching2RoomMemberDataInternal *members;
	SceUInt32 membersNum;
	SceNpMatching2RoomMemberDataInternal *me;
	SceNpMatching2RoomMemberDataInternal *owner;
} SceNpMatching2RoomMemberDataInternalList;

#define SCE_NP_MATCHING2_SORT_METHOD_JOIN_DATE		(0)
#define SCE_NP_MATCHING2_SORT_METHOD_SLOT_NUMBER	(1)

typedef struct SceNpMatching2RoomBinAttrInternal {
	SceRtcTick updateDate;
	SceNpMatching2RoomMemberId updateMemberId;
	SceUChar8 padding[2];
	SceNpMatching2BinAttr data;
} SceNpMatching2RoomBinAttrInternal;

typedef struct SceNpMatching2RoomDataExternal {
	struct SceNpMatching2RoomDataExternal *next;
	SceUShort16 maxSlot;
	SceUShort16 curMemberNum;
	SceNpMatching2ServerId serverId;
	SceUChar8 padding[2];
	SceNpMatching2WorldId worldId;
	SceNpMatching2LobbyId lobbyId;
	SceNpMatching2RoomId roomId;
	SceNpMatching2RoomPasswordSlotMask passwordSlotMask;
	SceNpMatching2RoomJoinedSlotMask joinedSlotMask;
	SceUShort16 publicSlotNum;
	SceUShort16 privateSlotNum;
	SceUShort16 openPublicSlotNum;
	SceUShort16 openPrivateSlotNum;
	SceNpId *owner;
	SceNpMatching2FlagAttr flagAttr;
	SceNpMatching2RoomGroup *roomGroup;
	SceUInt32 roomGroupNum;
	SceNpMatching2IntAttr *roomSearchableIntAttrExternal;
	SceUInt32 roomSearchableIntAttrExternalNum;
	SceNpMatching2BinAttr *roomSearchableBinAttrExternal;
	SceUInt32 roomSearchableBinAttrExternalNum;
	SceNpMatching2BinAttr *roomBinAttrExternal;
	SceUInt32 roomBinAttrExternalNum;
} SceNpMatching2RoomDataExternal;

typedef struct SceNpMatching2RoomDataInternal {
	SceUShort16 maxSlot;
	SceNpMatching2ServerId serverId;
	SceNpMatching2WorldId worldId;
	SceNpMatching2LobbyId lobbyId;
	SceNpMatching2RoomId roomId;
	SceNpMatching2RoomPasswordSlotMask passwordSlotMask;
	SceNpMatching2RoomJoinedSlotMask joinedSlotMask;
	SceUShort16 publicSlotNum;
	SceUShort16 privateSlotNum;
	SceUShort16 openPublicSlotNum;
	SceUShort16 openPrivateSlotNum;
	SceNpMatching2RoomMemberDataInternalList memberList;
	SceNpMatching2RoomGroup *roomGroup;
	SceUInt32 roomGroupNum;
	SceNpMatching2FlagAttr flagAttr;
	SceUChar8 padding[4];
	SceNpMatching2RoomBinAttrInternal *roomBinAttrInternal;
	SceUInt32 roomBinAttrInternalNum;
} SceNpMatching2RoomDataInternal;

typedef union SceNpMatching2RoomMessageDestination {
	SceNpMatching2RoomMemberId unicastTarget;
	struct {
		const SceNpMatching2RoomMemberId *memberId;
		SceUInt32 memberIdNum;
	} multicastTarget;
	SceNpMatching2TeamId multicastTargetTeamId;
} SceNpMatching2RoomMessageDestination;

#define SCE_NP_MATCHING2_SEARCH_ROOM_OPTION_WITH_NPID		(0x01)
#define SCE_NP_MATCHING2_SEARCH_ROOM_OPTION_NAT_TYPE_FILTER	(0x08)
#define SCE_NP_MATCHING2_SEARCH_ROOM_OPTION_RANDOM		(0x10)

#define SCE_NP_MATCHING2_SEND_MSG_OPTION_WITH_NPID		(0x01)

#define SCE_NP_MATCHING2_ROOM_ALLOWED_USER_MAX			100
#define SCE_NP_MATCHING2_ROOM_BLOCKED_USER_MAX			100

typedef SceUShort16 SceNpMatching2Event;
#define SCE_NP_MATCHING2_REQUEST_EVENT_GET_WORLD_INFO_LIST			(0x0002)
#define SCE_NP_MATCHING2_REQUEST_EVENT_GET_ROOM_MEMBER_DATA_EXTERNAL_LIST	(0x0003)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SET_ROOM_DATA_EXTERNAL			(0x0004)
#define SCE_NP_MATCHING2_REQUEST_EVENT_GET_ROOM_DATA_EXTERNAL_LIST		(0x0005)
#define SCE_NP_MATCHING2_REQUEST_EVENT_GET_LOBBY_INFO_LIST			(0x0006)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SET_USER_INFO				(0x0007)
#define SCE_NP_MATCHING2_REQUEST_EVENT_GET_USER_INFO_LIST			(0x0008)
#define SCE_NP_MATCHING2_REQUEST_EVENT_CREATE_JOIN_ROOM				(0x0101)
#define SCE_NP_MATCHING2_REQUEST_EVENT_JOIN_ROOM				(0x0102)
#define SCE_NP_MATCHING2_REQUEST_EVENT_LEAVE_ROOM				(0x0103)
#define SCE_NP_MATCHING2_REQUEST_EVENT_GRANT_ROOM_OWNER				(0x0104)
#define SCE_NP_MATCHING2_REQUEST_EVENT_KICKOUT_ROOM_MEMBER			(0x0105)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SEARCH_ROOM				(0x0106)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SEND_ROOM_CHAT_MESSAGE			(0x0107)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SEND_ROOM_MESSAGE			(0x0108)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SET_ROOM_DATA_INTERNAL			(0x0109)
#define SCE_NP_MATCHING2_REQUEST_EVENT_GET_ROOM_DATA_INTERNAL			(0x010a)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SET_ROOM_MEMBER_DATA_INTERNAL		(0x010b)
#define SCE_NP_MATCHING2_REQUEST_EVENT_GET_ROOM_MEMBER_DATA_INTERNAL		(0x010c)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SET_SIGNALING_OPT_PARAM			(0x010d)
#define SCE_NP_MATCHING2_REQUEST_EVENT_JOIN_LOBBY				(0x0201)
#define SCE_NP_MATCHING2_REQUEST_EVENT_LEAVE_LOBBY				(0x0202)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SEND_LOBBY_CHAT_MESSAGE			(0x0203)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SET_LOBBY_MEMBER_DATA_INTERNAL		(0x0205)
#define SCE_NP_MATCHING2_REQUEST_EVENT_GET_LOBBY_MEMBER_DATA_INTERNAL		(0x0206)
#define SCE_NP_MATCHING2_REQUEST_EVENT_GET_LOBBY_MEMBER_DATA_INTERNAL_LIST	(0x0207)
#define SCE_NP_MATCHING2_REQUEST_EVENT_SIGNALING_GET_PING_INFO			(0x0e01)
#define SCE_NP_MATCHING2_ROOM_EVENT_MEMBER_JOINED				(0x1101)
#define SCE_NP_MATCHING2_ROOM_EVENT_MEMBER_LEFT					(0x1102)
#define SCE_NP_MATCHING2_ROOM_EVENT_KICKEDOUT					(0x1103)
#define SCE_NP_MATCHING2_ROOM_EVENT_ROOM_DESTROYED				(0x1104)
#define SCE_NP_MATCHING2_ROOM_EVENT_ROOM_OWNER_CHANGED				(0x1105)
#define SCE_NP_MATCHING2_ROOM_EVENT_UPDATED_ROOM_DATA_INTERNAL			(0x1106)
#define SCE_NP_MATCHING2_ROOM_EVENT_UPDATED_ROOM_MEMBER_DATA_INTERNAL		(0x1107)
#define SCE_NP_MATCHING2_ROOM_EVENT_UPDATED_SIGNALING_OPT_PARAM			(0x1108)
#define SCE_NP_MATCHING2_ROOM_MSG_EVENT_CHAT_MESSAGE				(0x2101)
#define SCE_NP_MATCHING2_ROOM_MSG_EVENT_MESSAGE					(0x2102)
#define SCE_NP_MATCHING2_LOBBY_EVENT_MEMBER_JOINED				(0x3201)
#define SCE_NP_MATCHING2_LOBBY_EVENT_MEMBER_LEFT				(0x3202)
#define SCE_NP_MATCHING2_LOBBY_EVENT_LOBBY_DESTROYED				(0x3203)
#define SCE_NP_MATCHING2_LOBBY_EVENT_UPDATED_LOBBY_MEMBER_DATA_INTERNAL		(0x3204)
#define SCE_NP_MATCHING2_LOBBY_MSG_EVENT_CHAT_MESSAGE				(0x4201)
#define SCE_NP_MATCHING2_SIGNALING_EVENT_DEAD					(0x5101)
#define SCE_NP_MATCHING2_SIGNALING_EVENT_ESTABLISHED				(0x5102)
#define SCE_NP_MATCHING2_SIGNALING_EVENT_NETINFO_RESULT				(0x5103)
#define SCE_NP_MATCHING2_CONTEXT_EVENT_START_OVER				(0x6f01)
#define SCE_NP_MATCHING2_CONTEXT_EVENT_STARTED					(0x6f02)
#define SCE_NP_MATCHING2_CONTEXT_EVENT_STOPPED					(0x6f03)

typedef void (*SceNpMatching2RequestCallback)(SceNpMatching2ContextId ctxId,
	SceNpMatching2RequestId reqId, SceNpMatching2Event event, int errorCode, const void *data,
	void *arg);
typedef void (*SceNpMatching2LobbyEventCallback)(SceNpMatching2ContextId ctxId,
	SceNpMatching2LobbyId lobbyId, SceNpMatching2Event event, const void *data, void *arg);
typedef void (*SceNpMatching2RoomEventCallback)(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2Event event, const void *data, void *arg);
typedef void (*SceNpMatching2LobbyMessageCallback)(SceNpMatching2ContextId ctxId,
	SceNpMatching2LobbyId lobbyId, SceNpMatching2LobbyMemberId srcMemberId,
	SceNpMatching2Event event, const void *data, void *arg);
typedef void (*SceNpMatching2RoomMessageCallback)(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId srcMemberId,
	SceNpMatching2Event event, const void *data, void *arg);
typedef void (*SceNpMatching2SignalingCallback)(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId peerMemberId,
	SceNpMatching2Event event, int errorCode, void *arg);
typedef void (*SceNpMatching2ContextCallback)(SceNpMatching2ContextId ctxId,
	SceNpMatching2Event event, SceNpMatching2EventCause eventCause, int errorCode, void *arg);

#define SCE_NP_MATCHING2_REQUEST_TIMEOUT_DEFAULT	(10*1000000)
#define SCE_NP_MATCHING2_REQUEST_TIMEOUT_MIN		(3*1000000)

typedef struct SceNpMatching2RequestOptParam {
	SceNpMatching2RequestCallback cbFunc;
	void *cbFuncArg;
	SceUInt32 timeout;
	SceUShort16 appReqId;
	SceUChar8 padding[2];
} SceNpMatching2RequestOptParam;

typedef struct SceNpMatching2GetWorldInfoListRequest {
	SceNpMatching2ServerId serverId;
} SceNpMatching2GetWorldInfoListRequest;

typedef struct SceNpMatching2GetWorldInfoListResponse {
	SceNpMatching2World *world;
	SceUInt32 worldNum;
} SceNpMatching2GetWorldInfoListResponse;

typedef struct SceNpMatching2SetUserInfoRequest {
	SceNpMatching2ServerId serverId;
	SceUChar8 padding[2];
	const SceNpMatching2BinAttr *userBinAttr;
	SceUInt32 userBinAttrNum;
} SceNpMatching2SetUserInfoRequest;

#define SCE_NP_MATCHING2_GET_USER_INFO_LIST_NPID_NUM_MAX	25
typedef struct SceNpMatching2GetUserInfoListRequest {
	SceNpMatching2ServerId serverId;
	SceUChar8 padding[2];
	const SceNpId *npId;
	SceUInt32 npIdNum;
	const SceNpMatching2AttributeId *attrId;
	SceUInt32 attrIdNum;
	int option;
} SceNpMatching2GetUserInfoListRequest;

typedef struct SceNpMatching2GetUserInfoListResponse {
	SceNpMatching2UserInfo *userInfo;
	SceUInt32 userInfoNum;
} SceNpMatching2GetUserInfoListResponse;

typedef struct SceNpMatching2GetRoomMemberDataExternalListRequest {
	SceNpMatching2RoomId roomId;
} SceNpMatching2GetRoomMemberDataExternalListRequest;

typedef struct SceNpMatching2GetRoomMemberDataExternalListResponse {
	SceNpMatching2RoomMemberDataExternal *roomMemberDataExternal;
	SceUInt32 roomMemberDataExternalNum;
} SceNpMatching2GetRoomMemberDataExternalListResponse;

typedef struct SceNpMatching2SetRoomDataExternalRequest {
	SceNpMatching2RoomId roomId;
	const SceNpMatching2IntAttr *roomSearchableIntAttrExternal;
	SceUInt32 roomSearchableIntAttrExternalNum;
	const SceNpMatching2BinAttr *roomSearchableBinAttrExternal;
	SceUInt32 roomSearchableBinAttrExternalNum;
	const SceNpMatching2BinAttr *roomBinAttrExternal;
	SceUInt32 roomBinAttrExternalNum;
} SceNpMatching2SetRoomDataExternalRequest;

#define SCE_NP_MATCHING2_GET_ROOM_DATA_EXTERNAL_LIST_ROOM_NUM_MAX	20
typedef struct SceNpMatching2GetRoomDataExternalListRequest {
	const SceNpMatching2RoomId *roomId;
	SceUInt32 roomIdNum;
	const SceNpMatching2AttributeId *attrId;
	SceUInt32 attrIdNum;
} SceNpMatching2GetRoomDataExternalListRequest;

typedef struct SceNpMatching2GetRoomDataExternalListResponse {
	SceNpMatching2RoomDataExternal *roomDataExternal;
	SceUInt32 roomDataExternalNum;
} SceNpMatching2GetRoomDataExternalListResponse;

typedef SceUChar8 SceNpMatching2SignalingType;
#define SCE_NP_MATCHING2_SIGNALING_TYPE_NONE		0
#define SCE_NP_MATCHING2_SIGNALING_TYPE_MESH		1
#define SCE_NP_MATCHING2_SIGNALING_TYPE_STAR		2
typedef SceUChar8 SceNpMatching2SignalingFlag;
#define SCE_NP_MATCHING2_SIGNALING_FLAG_MANUAL_MODE	0x01
typedef struct SceNpMatching2SignalingOptParam {
	SceNpMatching2SignalingType type;
	SceNpMatching2SignalingFlag flag;
	SceNpMatching2RoomMemberId hubMemberId;
	SceUChar8 reserved[4];
} SceNpMatching2SignalingOptParam;

typedef struct SceNpMatching2CreateJoinRoomRequest {
	SceNpMatching2WorldId worldId;
	SceUChar8 worldIdPadding[4];
	SceNpMatching2LobbyId lobbyId;
	SceUInt32 maxSlot;
	SceNpMatching2FlagAttr flagAttr;
	const SceNpMatching2BinAttr *roomBinAttrInternal;
	SceUInt32 roomBinAttrInternalNum;
	const SceNpMatching2IntAttr *roomSearchableIntAttrExternal;
	SceUInt32 roomSearchableIntAttrExternalNum;
	const SceNpMatching2BinAttr *roomSearchableBinAttrExternal;
	SceUInt32 roomSearchableBinAttrExternalNum;
	const SceNpMatching2BinAttr *roomBinAttrExternal;
	SceUInt32 roomBinAttrExternalNum;
	const SceNpMatching2SessionPassword *roomPassword;
	const SceNpMatching2RoomGroupConfig *groupConfig;
	SceUInt32 groupConfigNum;
	const SceNpMatching2RoomPasswordSlotMask *passwordSlotMask;
	const SceNpId *allowedUser;
	SceUInt32 allowedUserNum;
	const SceNpId *blockedUser;
	SceUInt32 blockedUserNum;
	const SceNpMatching2GroupLabel *joinRoomGroupLabel;
	const SceNpMatching2BinAttr *roomMemberBinAttrInternal;
	SceUInt32 roomMemberBinAttrInternalNum;
	SceNpMatching2TeamId teamId;
	SceUChar8 teamIdPadding[3];
	const SceNpMatching2SignalingOptParam *sigOptParam;
	SceUChar8 padding[4];
} SceNpMatching2CreateJoinRoomRequest;

typedef struct SceNpMatching2CreateJoinRoomResponse {
	SceNpMatching2RoomDataInternal *roomDataInternal;
} SceNpMatching2CreateJoinRoomResponse;

typedef struct SceNpMatching2JoinRoomRequest {
	SceNpMatching2RoomId roomId;
	const SceNpMatching2SessionPassword *roomPassword;
	const SceNpMatching2GroupLabel *joinRoomGroupLabel;
	const SceNpMatching2BinAttr *roomMemberBinAttrInternal;
	SceUInt32 roomMemberBinAttrInternalNum;
	SceNpMatching2PresenceOptionData optData;
	SceNpMatching2TeamId teamId;
	SceUChar8 padding[3];
	const SceNpId *blockedUser;
	SceUInt32 blockedUserNum;
} SceNpMatching2JoinRoomRequest;

typedef struct SceNpMatching2JoinRoomResponse {
	SceNpMatching2RoomDataInternal *roomDataInternal;
} SceNpMatching2JoinRoomResponse;

typedef struct SceNpMatching2LeaveRoomRequest {
	SceNpMatching2RoomId roomId;
	SceNpMatching2PresenceOptionData optData;
	SceUChar8 padding[4];
} SceNpMatching2LeaveRoomRequest;

typedef struct SceNpMatching2LeaveRoomResponse {
	SceNpMatching2RoomId roomId;
} SceNpMatching2LeaveRoomResponse;

typedef struct SceNpMatching2GrantRoomOwnerRequest {
	SceNpMatching2RoomId roomId;
	SceNpMatching2RoomMemberId newOwner;
	SceUChar8 padding[2];
	SceNpMatching2PresenceOptionData optData;
} SceNpMatching2GrantRoomOwnerRequest;

typedef struct SceNpMatching2KickoutRoomMemberRequest {
	SceNpMatching2RoomId roomId;
	SceNpMatching2RoomMemberId target;
	SceNpMatching2BlockKickFlag blockKickFlag;
	SceUChar8 padding[1];
	SceNpMatching2PresenceOptionData optData;
} SceNpMatching2KickoutRoomMemberRequest;

typedef struct SceNpMatching2SearchRoomRequest {
	int option;
	SceNpMatching2WorldId worldId;
	SceNpMatching2LobbyId lobbyId;
	SceNpMatching2RangeFilter rangeFilter;
	SceNpMatching2FlagAttr flagFilter;
	SceNpMatching2FlagAttr flagAttr;
	const SceNpMatching2IntSearchFilter *intFilter;
	SceUInt32 intFilterNum;
	const SceNpMatching2BinSearchFilter *binFilter;
	SceUInt32 binFilterNum;
	const SceNpMatching2AttributeId *attrId;
	SceUInt32 attrIdNum;
} SceNpMatching2SearchRoomRequest;

typedef struct SceNpMatching2SearchRoomResponse {
	SceNpMatching2Range range;
	SceNpMatching2RoomDataExternal *roomDataExternal;
} SceNpMatching2SearchRoomResponse;

typedef struct SceNpMatching2SendRoomMessageRequest {
	SceNpMatching2RoomId roomId;
	SceNpMatching2CastType castType;
	SceUChar8 padding[3];
	SceNpMatching2RoomMessageDestination dst;
	const void *msg;
	SceSize msgLen;
	int option;
} SceNpMatching2SendRoomMessageRequest;

typedef struct SceNpMatching2SendRoomChatMessageRequest {
	SceNpMatching2RoomId roomId;
	SceNpMatching2CastType castType;
	SceUChar8 padding[3];
	SceNpMatching2RoomMessageDestination dst;
	const void *msg;
	SceSize msgLen;
	int option;
} SceNpMatching2SendRoomChatMessageRequest;

typedef struct SceNpMatching2SendRoomChatMessageResponse {
	bool filtered;
} SceNpMatching2SendRoomChatMessageResponse;

typedef struct SceNpMatching2SetRoomDataInternalRequest {
	SceNpMatching2RoomId roomId;
	SceNpMatching2FlagAttr flagFilter;
	SceNpMatching2FlagAttr flagAttr;
	const SceNpMatching2BinAttr *roomBinAttrInternal;
	SceUInt32 roomBinAttrInternalNum;
	const SceNpMatching2RoomGroupPasswordConfig *passwordConfig;
	SceUInt32 passwordConfigNum;
	const SceNpMatching2RoomPasswordSlotMask *passwordSlotMask;
	const SceNpMatching2RoomMemberId *ownerPrivilegeRank;
	SceUInt32 ownerPrivilegeRankNum;
	SceUChar8 padding[4];
} SceNpMatching2SetRoomDataInternalRequest;

typedef struct SceNpMatching2GetRoomDataInternalRequest {
	SceNpMatching2RoomId roomId;
	const SceNpMatching2AttributeId *attrId;
	SceUInt32 attrIdNum;
} SceNpMatching2GetRoomDataInternalRequest;

typedef struct SceNpMatching2GetRoomDataInternalResponse {
	SceNpMatching2RoomDataInternal *roomDataInternal;
} SceNpMatching2GetRoomDataInternalResponse;

typedef struct SceNpMatching2SetRoomMemberDataInternalRequest {
	SceNpMatching2RoomId roomId;
	SceNpMatching2RoomMemberId memberId;
	SceNpMatching2TeamId teamId;
	SceUChar8 padding[5];
	SceNpMatching2FlagAttr flagFilter;
	SceNpMatching2FlagAttr flagAttr;
	const SceNpMatching2BinAttr *roomMemberBinAttrInternal;
	SceUInt32 roomMemberBinAttrInternalNum;
} SceNpMatching2SetRoomMemberDataInternalRequest;

typedef struct SceNpMatching2GetRoomMemberDataInternalRequest {
	SceNpMatching2RoomId roomId;
	SceNpMatching2RoomMemberId memberId;
	SceUChar8 padding[6];
	const SceNpMatching2AttributeId *attrId;
	SceUInt32 attrIdNum;
} SceNpMatching2GetRoomMemberDataInternalRequest;

typedef struct SceNpMatching2GetRoomMemberDataInternalResponse {
	SceNpMatching2RoomMemberDataInternal *roomMemberDataInternal;
} SceNpMatching2GetRoomMemberDataInternalResponse;

typedef struct SceNpMatching2SetSignalingOptParamRequest {
	SceNpMatching2RoomId roomId;
	SceNpMatching2SignalingOptParam sigOptParam;
} SceNpMatching2SetSignalingOptParamRequest;

typedef struct SceNpMatching2GetLobbyInfoListRequest {
	SceNpMatching2WorldId worldId;
	SceNpMatching2RangeFilter rangeFilter;
	const SceNpMatching2AttributeId *attrId;
	SceUInt32 attrIdNum;
} SceNpMatching2GetLobbyInfoListRequest;

typedef struct SceNpMatching2GetLobbyInfoListResponse {
	SceNpMatching2Range range;
	SceNpMatching2LobbyDataExternal *lobbyDataExternal;
} SceNpMatching2GetLobbyInfoListResponse;

typedef struct SceNpMatching2JoinLobbyRequest {
	SceNpMatching2LobbyId lobbyId;
	const SceNpMatching2JoinedSessionInfo *joinedSessionInfo;
	SceUInt32 joinedSessionInfoNum;
	const SceNpMatching2BinAttr *lobbyMemberBinAttrInternal;
	SceUInt32 lobbyMemberBinAttrInternalNum;
	SceNpMatching2PresenceOptionData optData;
	SceUChar8 padding[4];
} SceNpMatching2JoinLobbyRequest;

typedef struct SceNpMatching2JoinLobbyResponse {
	SceNpMatching2LobbyDataInternal *lobbyDataInternal;
} SceNpMatching2JoinLobbyResponse;

typedef struct SceNpMatching2LeaveLobbyRequest {
	SceNpMatching2LobbyId lobbyId;
	SceNpMatching2PresenceOptionData optData;
	SceUChar8 padding[4];
} SceNpMatching2LeaveLobbyRequest;

typedef struct SceNpMatching2SetLobbyMemberDataInternalRequest {
	SceNpMatching2LobbyId lobbyId;
	SceNpMatching2LobbyMemberId memberId;
	SceUChar8 memberIdPadding[2];
	SceNpMatching2FlagAttr flagFilter;
	SceNpMatching2FlagAttr flagAttr;
	const SceNpMatching2JoinedSessionInfo *joinedSessionInfo;
	SceUInt32 joinedSessionInfoNum;
	const SceNpMatching2BinAttr *lobbyMemberBinAttrInternal;
	SceUInt32 lobbyMemberBinAttrInternalNum;
	SceUChar8 padding[4];
} SceNpMatching2SetLobbyMemberDataInternalRequest;

typedef struct SceNpMatching2GetLobbyMemberDataInternalRequest {
	SceNpMatching2LobbyId lobbyId;
	SceNpMatching2LobbyMemberId memberId;
	SceUChar8 padding[6];
	const SceNpMatching2AttributeId *attrId;
	SceUInt32 attrIdNum;
} SceNpMatching2GetLobbyMemberDataInternalRequest;

typedef struct SceNpMatching2GetLobbyMemberDataInternalResponse {
	SceNpMatching2LobbyMemberDataInternal *lobbyMemberDataInternal;
} SceNpMatching2GetLobbyMemberDataInternalResponse;

#define SCE_NP_MATCHING2_LOBBY_MEMBER_DATA_INTERNAL_LIST_MAX		256
#define SCE_NP_MATCHING2_LOBBY_MEMBER_DATA_INTERNAL_EXTENDED_DATA_LIST_MAX	64

typedef struct SceNpMatching2GetLobbyMemberDataInternalListRequest {
	SceNpMatching2LobbyId lobbyId;
	const SceNpMatching2LobbyMemberId *memberId;
	SceUInt32 memberIdNum;
	const SceNpMatching2AttributeId *attrId;
	SceUInt32 attrIdNum;
	bool extendedData;
	SceUChar8 padding[7];
} SceNpMatching2GetLobbyMemberDataInternalListRequest;

typedef struct SceNpMatching2GetLobbyMemberDataInternalListResponse {
	SceNpMatching2LobbyMemberDataInternal *lobbyMemberDataInternal;
	SceUInt32 lobbyMemberDataInternalNum;
} SceNpMatching2GetLobbyMemberDataInternalListResponse;

typedef struct SceNpMatching2SendLobbyChatMessageRequest {
	SceNpMatching2LobbyId lobbyId;
	SceNpMatching2CastType castType;
	SceUChar8 padding[3];
	SceNpMatching2LobbyMessageDestination dst;
	const void *msg;
	SceSize msgLen;
	int option;
} SceNpMatching2SendLobbyChatMessageRequest;

typedef struct SceNpMatching2SendLobbyChatMessageResponse {
	bool filtered;
} SceNpMatching2SendLobbyChatMessageResponse;

typedef struct SceNpMatching2SignalingGetPingInfoRequest {
	SceNpMatching2RoomId roomId;
	SceUChar8 reserved[16];
} SceNpMatching2SignalingGetPingInfoRequest;

typedef struct SceNpMatching2SignalingGetPingInfoResponse {
	SceNpMatching2ServerId serverId;
	SceUChar8 padding[2];
	SceNpMatching2WorldId worldId;
	SceNpMatching2RoomId roomId;
	SceUInt32 rtt;
	SceUChar8 reserved[20];
} SceNpMatching2SignalingGetPingInfoResponse;

typedef struct SceNpMatching2RoomMemberUpdateInfo {
	const SceNpMatching2RoomMemberDataInternal *roomMemberDataInternal;
	SceNpMatching2EventCause eventCause;
	SceUChar8 padding[3];
	SceNpMatching2PresenceOptionData optData;
} SceNpMatching2RoomMemberUpdateInfo;

typedef struct SceNpMatching2RoomOwnerUpdateInfo {
	SceNpMatching2RoomMemberId prevOwner;
	SceNpMatching2RoomMemberId newOwner;
	SceNpMatching2EventCause eventCause;
	SceUChar8 padding[3];
	const SceNpMatching2SessionPassword *roomPassword;
	SceNpMatching2PresenceOptionData optData;
} SceNpMatching2RoomOwnerUpdateInfo;

typedef struct SceNpMatching2RoomUpdateInfo {
	SceNpMatching2EventCause eventCause;
	SceUChar8 padding[3];
	int errorCode;
	SceNpMatching2PresenceOptionData optData;
} SceNpMatching2RoomUpdateInfo;

typedef struct SceNpMatching2RoomDataInternalUpdateInfo {
	const SceNpMatching2RoomDataInternal *newRoomDataInternal;
	const SceNpMatching2FlagAttr *newFlagAttr;
	const SceNpMatching2FlagAttr *prevFlagAttr;
	const SceNpMatching2RoomPasswordSlotMask *newRoomPasswordSlotMask;
	const SceNpMatching2RoomPasswordSlotMask *prevRoomPasswordSlotMask;
	const SceNpMatching2RoomGroup **newRoomGroup;
	SceUInt32 newRoomGroupNum;
	const SceNpMatching2RoomBinAttrInternal **newRoomBinAttrInternal;
	SceUInt32 newRoomBinAttrInternalNum;
} SceNpMatching2RoomDataInternalUpdateInfo;

typedef struct SceNpMatching2RoomMemberDataInternalUpdateInfo {
	const SceNpMatching2RoomMemberDataInternal *newRoomMemberDataInternal;
	const SceNpMatching2FlagAttr *newFlagAttr;
	const SceNpMatching2FlagAttr *prevFlagAttr;
	const SceNpMatching2TeamId *newTeamId;
	const SceNpMatching2RoomMemberBinAttrInternal **newRoomMemberBinAttrInternal;
	SceUInt32 newRoomMemberBinAttrInternalNum;
} SceNpMatching2RoomMemberDataInternalUpdateInfo;

typedef struct SceNpMatching2SignalingOptParamUpdateInfo {
	SceNpMatching2SignalingOptParam newSignalingOptParam;
} SceNpMatching2SignalingOptParamUpdateInfo;

typedef struct SceNpMatching2RoomMessageInfo {
	bool filtered;
	SceNpMatching2CastType castType;
	SceUChar8 padding[2];
	const SceNpMatching2RoomMessageDestination *dst;
	const SceNpId *srcMember;
	const void *msg;
	SceSize msgLen;
} SceNpMatching2RoomMessageInfo;

typedef struct SceNpMatching2LobbyMemberUpdateInfo {
	const SceNpMatching2LobbyMemberDataInternal *lobbyMemberDataInternal;
	SceNpMatching2EventCause eventCause;
	SceUChar8 padding[3];
	SceNpMatching2PresenceOptionData optData;
} SceNpMatching2LobbyMemberUpdateInfo;

typedef struct SceNpMatching2LobbyUpdateInfo {
	SceNpMatching2EventCause eventCause;
	SceUChar8 padding[3];
	int errorCode;
} SceNpMatching2LobbyUpdateInfo;

typedef struct SceNpMatching2LobbyMemberDataInternalUpdateInfo {
	SceNpMatching2LobbyMemberId memberId;
	SceUChar8 padding[2];
	SceNpId npId;
	SceNpMatching2FlagAttr flagFilter;
	SceNpMatching2FlagAttr newFlagAttr;
	const SceNpMatching2JoinedSessionInfo *newJoinedSessionInfo;
	SceUInt32 newJoinedSessionInfoNum;
	const SceNpMatching2LobbyMemberBinAttrInternal *newLobbyMemberBinAttrInternal;
	SceUInt32 newLobbyMemberBinAttrInternalNum;
} SceNpMatching2LobbyMemberDataInternalUpdateInfo;

typedef struct SceNpMatching2LobbyMessageInfo {
	bool filtered;
	SceNpMatching2CastType castType;
	SceUChar8 padding[2];
	const SceNpMatching2LobbyMessageDestination *dst;
	const SceNpId *srcMember;
	const void *msg;
	SceSize msgLen;
} SceNpMatching2LobbyMessageInfo;

#define SCE_NP_MATCHING2_LEAST_HTTP_POOL_SIZE		(16*1024)
#define SCE_NP_MATCHING2_LEAST_SSL_POOL_SIZE		(96*1024)
#define SCE_NP_MATCHING2_POOLSIZE_DEFAULT		(128 * 1024)
#define SCE_NP_MATCHING2_THREAD_STACK_SIZE_DEFAULT	(16 * 1024)

#define SCE_NP_MATCHING2_CONTEXT_START_TIMEOUT_DEFAULT	(20*1000000)
#define SCE_NP_MATCHING2_CONTEXT_START_TIMEOUT_MIN	(5*1000000)

#define SCE_NP_MATCHING2_SIGNALING_CONN_STATUS_INACTIVE		0
#define SCE_NP_MATCHING2_SIGNALING_CONN_STATUS_PENDING		1
#define SCE_NP_MATCHING2_SIGNALING_CONN_STATUS_ACTIVE		2

#define SCE_NP_MATCHING2_SIGNALING_CONN_INFO_RTT		1
#define SCE_NP_MATCHING2_SIGNALING_CONN_INFO_BANDWIDTH		2
#define SCE_NP_MATCHING2_SIGNALING_CONN_INFO_PEER_NP_ID		3
#define SCE_NP_MATCHING2_SIGNALING_CONN_INFO_PEER_ADDRESS	4
#define SCE_NP_MATCHING2_SIGNALING_CONN_INFO_MAPPED_ADDRESS	5
#define SCE_NP_MATCHING2_SIGNALING_CONN_INFO_PACKET_LOSS	6

typedef union SceNpMatching2SignalingConnectionInfo {
	SceUInt32 rtt;
	SceUInt32 bandwidth;
	SceNpId npId;
	struct {
		SceNetInAddr addr;
		SceUShort16 port;
		SceUChar8 padding[2];
	} address;
	SceUInt32 packetLoss;
} SceNpMatching2SignalingConnectionInfo;

#define SCE_NP_MATCHING2_SIGNALING_NETINFO_NAT_STATUS_UNKNOWN	0
#define SCE_NP_MATCHING2_SIGNALING_NETINFO_NAT_STATUS_TYPE	1
#define SCE_NP_MATCHING2_SIGNALING_NETINFO_NAT_STATUS_TYPE2	2
#define SCE_NP_MATCHING2_SIGNALING_NETINFO_NAT_STATUS_TYPE3	3

typedef struct SceNpMatching2SignalingNetInfo {
	SceSize size;
	SceNetInAddr localAddr;
	SceNetInAddr mappedAddr;
	int natStatus;
} SceNpMatching2SignalingNetInfo;

int sceNpMatching2Init(SceSize poolSize, SceInt32 threadPriority, SceInt32 cpuAffinityMask,
	SceSize threadStackSize);
int sceNpMatching2Term(void);
int sceNpMatching2CreateContext(const SceNpId *npId, const SceNpCommunicationId *commId,
	const SceNpCommunicationPassphrase *passPhrase, SceNpMatching2ContextId *ctxId);
int sceNpMatching2DestroyContext(SceNpMatching2ContextId ctxId);
int sceNpMatching2ContextStart(SceNpMatching2ContextId ctxId, SceUInt64 timeout);
int sceNpMatching2AbortContextStart(SceNpMatching2ContextId ctxId);
int sceNpMatching2ContextStop(SceNpMatching2ContextId ctxId);
int sceNpMatching2SetDefaultRequestOptParam(SceNpMatching2ContextId ctxId,
	const SceNpMatching2RequestOptParam *optParam);
int sceNpMatching2RegisterRoomEventCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomEventCallback cbFunc, void *cbFuncArg);
int sceNpMatching2RegisterRoomMessageCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomMessageCallback cbFunc, void *cbFuncArg);
int sceNpMatching2RegisterLobbyEventCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2LobbyEventCallback cbFunc, void *cbFuncArg);
int sceNpMatching2RegisterLobbyMessageCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2LobbyMessageCallback cbFunc, void *cbFuncArg);
int sceNpMatching2RegisterSignalingCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingCallback cbFunc, void *cbFuncArg);
int sceNpMatching2RegisterContextCallback(SceNpMatching2ContextCallback cbFunc, void *cbFuncArg);
int sceNpMatching2GetMemoryInfo(SceNpMatching2MemoryInfo *memInfo);
int sceNpMatching2GetServerLocal(SceNpMatching2ContextId ctxId, SceNpMatching2Server *server);
int sceNpMatching2GetWorldInfoList(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetWorldInfoListRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SetUserInfo(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SetUserInfoRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2GetUserInfoList(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetUserInfoListRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2CreateJoinRoom(SceNpMatching2ContextId ctxId,
	const SceNpMatching2CreateJoinRoomRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SearchRoom(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SearchRoomRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2JoinRoom(SceNpMatching2ContextId ctxId,
	const SceNpMatching2JoinRoomRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2LeaveRoom(SceNpMatching2ContextId ctxId,
	const SceNpMatching2LeaveRoomRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2GetRoomDataInternal(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetRoomDataInternalRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SetRoomDataInternal(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SetRoomDataInternalRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SetSignalingOptParam(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SetSignalingOptParamRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2GetRoomPasswordLocal(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	bool *withPassword, SceNpMatching2SessionPassword *roomPassword);
int sceNpMatching2GetSignalingOptParamLocal(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2SignalingOptParam *signalingOptParam);
int sceNpMatching2GetRoomDataExternalList(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetRoomDataExternalListRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SetRoomDataExternal(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SetRoomDataExternalRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2GetRoomMemberDataInternal(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetRoomMemberDataInternalRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SetRoomMemberDataInternal(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SetRoomMemberDataInternalRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2GetRoomMemberIdListLocal(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, int sortMethod, SceNpMatching2RoomMemberId *memberId,
	SceUInt32 memberIdNum);
int sceNpMatching2GetRoomMemberDataExternalList(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetRoomMemberDataExternalListRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2KickoutRoomMember(SceNpMatching2ContextId ctxId,
	const SceNpMatching2KickoutRoomMemberRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2GrantRoomOwner(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GrantRoomOwnerRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SendRoomChatMessage(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SendRoomChatMessageRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SendRoomMessage(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SendRoomMessageRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2GetLobbyInfoList(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetLobbyInfoListRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2JoinLobby(SceNpMatching2ContextId ctxId,
	const SceNpMatching2JoinLobbyRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2LeaveLobby(SceNpMatching2ContextId ctxId,
	const SceNpMatching2LeaveLobbyRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SendLobbyChatMessage(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SendLobbyChatMessageRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SignalingGetPingInfo(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SignalingGetPingInfoRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);
int sceNpMatching2SignalingGetConnectionStatus(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId, int *connStatus,
	SceNetInAddr *peerAddr, SceUShort16 *peerPort);
int sceNpMatching2SignalingGetConnectionInfo(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId, int code,
	SceNpMatching2SignalingConnectionInfo *info);
int sceNpMatching2SignalingGetLocalNetInfo(SceNpMatching2SignalingNetInfo *netinfo);
int sceNpMatching2SignalingGetPeerNetInfo(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId,
	SceNpMatching2SignalingRequestId *reqId);
int sceNpMatching2SignalingCancelPeerNetInfo(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId);
int sceNpMatching2SignalingGetPeerNetInfoResult(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId, SceNpMatching2SignalingNetInfo *netinfo);

#ifdef __cplusplus
}
#endif

#endif /* _SCE_NP_MATCHING2_H_ */
