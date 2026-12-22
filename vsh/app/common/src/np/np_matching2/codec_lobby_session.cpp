/*
 * SceNpMatching2: the codec of the requests on a lobby's own connection to the lobby server and
 * of the notifications the lobby server sends on it: entering and leaving the lobby, its chat
 * messages, and its members coming, going and the lobby closing (file name ours).
 */

#include <libkernel/libkernel.h>
#include <net/inet.h>
#include "np_matching2_internal.h"

static int decodeLobbyDataInternal(const void *data, SceUShort16 size,
	struct NpMatching2LobbyDataInternalElement *lobby, int required);
static int decodeLobbyMemberDataInternal(const void *data, SceUShort16 size,
	SceNpMatching2LobbyMemberId memberId, struct NpMatching2LobbyMemberDataInternalElement *member,
	int required);
static int decodeEnterLobbyReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeReenterLobbyReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeLeaveLobbyReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeSendLobbyChatMessageReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeLobbyChatMessageNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeLobbyMemberJoinedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeLobbyMemberLeftNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeLobbyLeftNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeLobbyDestroyedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);

int npMatching2EncodeEnterLobbyRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *sessionData, const NpMatching2ServerData *keepAliveData,
	const NpMatching2ServerData *targetKey, SceNpMatching2FlagAttr flagAttr, int withFlagAttr,
	SceNpMatching2LobbyMemberId memberId, const SceNpMatching2BinAttr *memberBinAttr,
	SceUInt32 memberBinAttrNum, const SceNpMatching2BinAttr *binAttr,
	const struct NpMatching2JoinedSessionElement *joinedSession)
{
	union NpMatching2MessageUser user;
	SceUShort16 value;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_SESSION_DATA, sessionData->size, sessionData->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_KEEP_ALIVE_DATA, keepAliveData->size, keepAliveData->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_TARGET_KEY, targetKey->size, targetKey->data);
	if (ret < 0)
		return ret;
	p += ret;
	length = p - (SceUChar8 *)buf;
	if (withFlagAttr == 1) {
		ret = npMatching2EncodeUInt32(p, size - length,
			NP_MATCHING2_ELEMENT_LOBBY_MEMBER_FLAG_ATTR, flagAttr);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (memberId != 0) {
		value = sceNetHtons(memberId);
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_LOBBY_MEMBER_ID,
			sizeof(value), &value);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (memberBinAttr != NULL && memberBinAttrNum != 0) {
		ret = npMatching2EncodeMemberBinAttrsInternal(p, size - length, memberBinAttr,
			memberBinAttrNum);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (binAttr != NULL) {
		ret = npMatching2EncodeBinAttrInternal(p, size - length, binAttr);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (joinedSession != NULL) {
		ret = npMatching2EncodeJoinedSession(p, size - length, joinedSession);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_ENTER_LOBBY, 0, NP_MATCHING2_MESSAGE_FLAG_SESSION, requestId, &user,
		length, sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_enterLobbyReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_TARGET_SESSION_KEY, 1 },
	{ NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET, 1 },
	{ NP_MATCHING2_ELEMENT_TARGET_DATA, 1 },
	{ NP_MATCHING2_ELEMENT_LOBBY_DATA_INTERNAL, 1 },
	{ NP_MATCHING2_ELEMENT_LOBBY_MEMBER_DATA_INTERNAL, 1 },
};

static const struct NpMatching2ElementSpec s_lobbyBinAttrInternalSpec[] = {
	{ SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_1_ID, 0 },
	{ SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_2_ID, 0 },
};

static const struct NpMatching2ElementSpec s_lobbyBinAttrInternalRequiredSpec[] = {
	{ SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_1_ID, 1 },
	{ SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_2_ID, 1 },
};

static const struct NpMatching2ElementSpec s_lobbyMemberDataInternalSpec[] = {
	{ NP_MATCHING2_ELEMENT_NP_ID, 1 },
	{ NP_MATCHING2_ELEMENT_ONLINE_NAME, 0 },
	{ NP_MATCHING2_ELEMENT_AVATAR_URL, 0 },
	{ SCE_NP_MATCHING2_LOBBYMEMBER_BIN_ATTR_INTERNAL_1_ID, 0 },
	{ NP_MATCHING2_ELEMENT_JOINED_SESSION, 0 },
};

static const struct NpMatching2ElementSpec s_lobbyMemberDataInternalRequiredSpec[] = {
	{ NP_MATCHING2_ELEMENT_NP_ID, 1 },
	{ NP_MATCHING2_ELEMENT_ONLINE_NAME, 1 },
	{ NP_MATCHING2_ELEMENT_AVATAR_URL, 1 },
	{ SCE_NP_MATCHING2_LOBBYMEMBER_BIN_ATTR_INTERNAL_1_ID, 1 },
	{ NP_MATCHING2_ELEMENT_JOINED_SESSION, 1 },
};

/* where an EnterLobby reply goes */
struct EnterLobbyTarget {
	SceNpMatching2LobbyMemberId memberId;
	NpMatching2ServerData *targetSessionKey;
	NpMatching2ServerData *ticket;
	NpMatching2ServerData *targetData;
	struct NpMatching2LobbyDataInternalElement *lobby;
	struct NpMatching2LobbyMemberDataInternalElement *member;
};

int npMatching2DecodeEnterLobbyReply(const void *data, SceSize size,
	SceNpMatching2LobbyMemberId memberId, NpMatching2ServerData *targetSessionKey,
	NpMatching2ServerData *ticket, NpMatching2ServerData *targetData,
	struct NpMatching2LobbyDataInternalElement *lobby,
	struct NpMatching2LobbyMemberDataInternalElement *member)
{
	struct EnterLobbyTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberId = memberId;
	targetSessionKey->size = 0;
	target.targetSessionKey = targetSessionKey;
	ticket->size = 0;
	target.ticket = ticket;
	target.targetData = targetData;
	targetData->size = 0;
	target.lobby = lobby;
	sceClibMemset(lobby, 0, sizeof(*lobby));
	target.member = member;
	sceClibMemset(member, 0, sizeof(*member));
	ret = npMatching2DecodeElements(data, size, s_enterLobbyReplySpec, 5,
		decodeEnterLobbyReplyElement, &target);
	if (ret >= 0)
		return 0;
	npMatching2FreeLobbyDataInternal(lobby);
	npMatching2FreeLobbyMemberDataInternal(member);
	return ret;
}

void npMatching2FreeLobbyBinAttrInternalArray(SceNpMatching2LobbyBinAttrInternal *attr,
	SceUShort16 attrNum)
{
	SceUInt32 i;

	for (i = 0; i < attrNum; i++) {
		if (attr->data.ptr != NULL)
			npMatching2Free((void *)attr->data.ptr);
		attr->data.ptr = NULL;
		attr->data.size = 0;
		attr->updateMemberId = 0;
		attr->updateDate.tick = 0;
		attr++;
	}
}

void npMatching2FreeLobbyDataInternal(struct NpMatching2LobbyDataInternalElement *lobby)
{
	npMatching2FreeLobbyBinAttrInternalArray(lobby->binAttr, SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_NUM);
}

int npMatching2EncodeReenterLobbyRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType,
	const NpMatching2ServerData *sessionKey, const NpMatching2ServerData *sessionData,
	const NpMatching2ServerData *keepAliveData, const NpMatching2ServerData *targetData,
	const SceNpMatching2BinAttr *binAttr, const struct NpMatching2JoinedSessionElement *joinedSession,
	const NpMatching2ServerData *targetKey, const SceNpMatching2PresenceOptionData *optData)
{
	union NpMatching2MessageUser user;
	SceUShort16 value;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	value = notifyType;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_SESSION_DATA, sessionData->size, sessionData->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_KEEP_ALIVE_DATA, keepAliveData->size, keepAliveData->data);
	if (ret < 0)
		return ret;
	p += ret;
	if (targetData != NULL) {
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
			NP_MATCHING2_ELEMENT_TARGET_DATA, targetData->size, targetData->data);
		if (ret < 0)
			return ret;
		p += ret;
	}
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_NOTIFY_TYPE, sizeof(value), &value);
	if (ret < 0)
		return ret;
	p += ret;
	if (binAttr != NULL) {
		ret = npMatching2EncodeBinAttrInternal(p, size - (p - (SceUChar8 *)buf), binAttr);
		if (ret < 0)
			return ret;
		p += ret;
	}
	if (joinedSession != NULL) {
		ret = npMatching2EncodeJoinedSession(p, size - (p - (SceUChar8 *)buf), joinedSession);
		if (ret < 0)
			return ret;
		p += ret;
	}
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_TARGET_KEY, targetKey->size, targetKey->data);
	if (ret < 0)
		return ret;
	p += ret;
	length = p - (SceUChar8 *)buf;
	if (optData != NULL) {
		ret = npMatching2EncodeElement(p, size - length,
			NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA, optData->len, optData->data);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = value;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_REENTER_LOBBY, 0, NP_MATCHING2_MESSAGE_FLAG_SESSION, requestId,
		&user, length, sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_reenterLobbyReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_TARGET_SESSION_KEY, 1 },
	{ NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET, 1 },
	{ NP_MATCHING2_ELEMENT_TARGET_DATA, 1 },
	{ NP_MATCHING2_ELEMENT_LOBBY_DATA_INTERNAL, 1 },
	{ NP_MATCHING2_ELEMENT_LOBBY_MEMBER_DATA_INTERNAL, 1 },
};

/* where a ReenterLobby reply goes */
struct ReenterLobbyTarget {
	SceNpMatching2LobbyMemberId memberId;
	SceNpMatching2LobbyMemberId *memberIdOut;
	NpMatching2ServerData *targetSessionKey;
	NpMatching2ServerData *ticket;
	NpMatching2ServerData *targetData;
	struct NpMatching2LobbyDataInternalElement *lobby;
	struct NpMatching2LobbyMemberDataInternalElement *member;
};

int npMatching2DecodeReenterLobbyReply(const void *data, SceSize size,
	SceNpMatching2LobbyMemberId *memberId, NpMatching2ServerData *targetSessionKey,
	NpMatching2ServerData *ticket, NpMatching2ServerData *targetData,
	struct NpMatching2LobbyDataInternalElement *lobby,
	struct NpMatching2LobbyMemberDataInternalElement *member)
{
	struct ReenterLobbyTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberIdOut = memberId;
	targetSessionKey->size = 0;
	target.targetSessionKey = targetSessionKey;
	ticket->size = 0;
	target.ticket = ticket;
	target.targetData = targetData;
	targetData->size = 0;
	target.lobby = lobby;
	sceClibMemset(lobby, 0, sizeof(*lobby));
	target.member = member;
	sceClibMemset(member, 0, sizeof(*member));
	ret = npMatching2DecodeElements(data, size, s_reenterLobbyReplySpec, 5,
		decodeReenterLobbyReplyElement, &target);
	if (ret >= 0)
		return 0;
	npMatching2FreeLobbyDataInternal(lobby);
	npMatching2FreeLobbyMemberDataInternal(member);
	return ret;
}

int _sceNpMatching2CreateLeaveLobby(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUShort16 notifyType, SceUShort16 requestType, const NpMatching2ServerData *sessionKey,
	const SceNpMatching2PresenceOptionData *optData)
{
	union NpMatching2MessageUser user;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	length = NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (optData != NULL) {
		ret = npMatching2EncodeElement((SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE,
			size - NP_MATCHING2_REQUEST_HEADER_SIZE, NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA,
			optData->len, optData->data);
		if (ret < 0)
			return ret;
		length = ret + NP_MATCHING2_REQUEST_HEADER_SIZE;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = notifyType;
	user.half[1] = requestType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_LEAVE_LOBBY, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_leaveLobbyReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET, 0 },
};

/* where a LeaveLobby reply goes */
struct LeaveLobbyTarget {
	NpMatching2ServerData *ticket;
};

int _sceNpMatching2ParseLeaveLobby(const void *data, SceSize size,
	NpMatching2ServerData *ticket)
{
	struct LeaveLobbyTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.ticket = ticket;
	ticket->size = 0;
	ret = npMatching2DecodeElements(data, size, s_leaveLobbyReplySpec, 1,
		decodeLeaveLobbyReplyElement, &target);
	if (ret >= 0)
		ret = 0;
	return ret;
}

void npMatching2FreeLobbyMemberDataInternal(struct NpMatching2LobbyMemberDataInternalElement *member)
{
	npMatching2FreeLobbyMemberBinAttrInternalArray(&member->binAttr, 1);
}

int _sceNpMatching2CreateSendLobbyChatMessage(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, const void *destination, const void *msg,
	SceSize msgLen, const struct NpMatching2OptionElement *option)
{
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	SceSize rest;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	rest = size - NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (destination != NULL) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_MESSAGE_DESTINATION,
			NP_MATCHING2_MESSAGE_DESTINATION_SIZE, destination);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_MESSAGE, msgLen, msg);
	if (ret < 0)
		return ret;
	p += ret;
	length = p - (SceUChar8 *)buf;
	if (option != NULL) {
		ret = npMatching2EncodeOption(p, size - length, option);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = notifyType;
	user.half[1] = requestType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_SEND_LOBBY_CHAT_MESSAGE, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_sendLobbyChatMessageReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_MESSAGE_DESTINATION, 1 },
	{ NP_MATCHING2_ELEMENT_MESSAGE_FILTERED, 1 },
};

/* where a SendLobbyChatMessage reply goes */
struct SendLobbyChatMessageTarget {
	void *destination;
	SceUChar8 *filtered;
};

int _sceNpMatching2ParseSendLobbyChatMessage(const void *data, SceSize size, void *destination,
	SceUChar8 *filtered)
{
	struct SendLobbyChatMessageTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.destination = destination;
	target.filtered = filtered;
	ret = npMatching2DecodeElements(data, size, s_sendLobbyChatMessageReplySpec, 2,
		decodeSendLobbyChatMessageReplyElement, &target);
	if (ret >= 0)
		ret = 0;
	return ret;
}

static const struct NpMatching2ElementSpec s_lobbyChatMessageNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_NP_ID, 1 },
	{ NP_MATCHING2_ELEMENT_MEMBER_ID, 1 },
	{ NP_MATCHING2_ELEMENT_MESSAGE_DESTINATION, 0 },
	{ NP_MATCHING2_ELEMENT_MESSAGE, 1 },
	{ NP_MATCHING2_ELEMENT_OPTION, 0 },
	{ NP_MATCHING2_ELEMENT_MESSAGE_FILTERED, 1 },
};

/* where a lobby chat message goes */
struct LobbyChatMessageTarget {
	SceNpId *npId;
	SceNpMatching2LobbyMemberId *memberId;
	void *destination;
	int *withDestination;
	void **msg;
	SceSize *msgLen;
	struct NpMatching2OptionElement *option;
	SceUChar8 *filtered;
};

int _sceNpMatching2ParsePushLobbyChatMessage(const void *data, SceSize size, SceNpId *npId,
	SceNpMatching2LobbyMemberId *memberId, void *destination, int *withDestination, void **msg,
	SceSize *msgLen, struct NpMatching2OptionElement *option, SceUChar8 *filtered)
{
	struct LobbyChatMessageTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.npId = npId;
	target.memberId = memberId;
	target.destination = destination;
	target.withDestination = withDestination;
	*withDestination = 0;
	target.msg = msg;
	*msg = NULL;
	target.msgLen = msgLen;
	*msgLen = 0;
	target.option = option;
	sceClibMemset(option, 0, sizeof(*option));
	target.filtered = filtered;
	ret = npMatching2DecodeElements(data, size, s_lobbyChatMessageNotifySpec, 6,
		decodeLobbyChatMessageNotifyElement, &target);
	if (ret >= 0)
		return 0;
	/* Sony's: frees where the message is kept, not the message */
	if (*msg != NULL)
		npMatching2Free(msg);
	*msg = NULL;
	*msgLen = 0;
	return ret;
}

static const struct NpMatching2ElementSpec s_lobbyMemberJoinedNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_LOBBY_MEMBER_DATA_INTERNAL, 1 },
	{ NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET, 0 },
	{ NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA, 0 },
};

/* where a member joined notification goes */
struct LobbyMemberJoinedTarget {
	SceNpMatching2LobbyMemberId memberId;
	struct NpMatching2LobbyMemberDataInternalElement *member;
	NpMatching2ServerData *ticket;
	SceNpMatching2PresenceOptionData *optData;
};

int _sceNpMatching2ParsePushLobbyMemberJoinPresence(const void *data, SceSize size,
	SceNpMatching2LobbyMemberId memberId, struct NpMatching2LobbyMemberDataInternalElement *member,
	NpMatching2ServerData *ticket, SceNpMatching2PresenceOptionData *optData)
{
	struct LobbyMemberJoinedTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberId = memberId;
	target.member = member;
	sceClibMemset(member, 0, sizeof(*member));
	target.ticket = ticket;
	ticket->size = 0;
	target.optData = optData;
	sceClibMemset(optData, 0, sizeof(*optData));
	ret = npMatching2DecodeElements(data, size, s_lobbyMemberJoinedNotifySpec, 3,
		decodeLobbyMemberJoinedNotifyElement, &target);
	if (ret >= 0)
		return 0;
	npMatching2FreeLobbyMemberDataInternal(member);
	return ret;
}

void npMatching2FreeLobbyMemberBinAttrInternalArray(SceNpMatching2LobbyMemberBinAttrInternal *attr,
	SceUInt32 attrNum)
{
	SceUInt32 i;

	if (attr == NULL)
		return;
	for (i = 0; i < attrNum; i++) {
		if (attr->data.ptr != NULL)
			npMatching2Free((void *)attr->data.ptr);
		attr->data.ptr = NULL;
		attr->data.size = 0;
		attr->updateDate.tick = 0;
		attr++;
	}
}

static const struct NpMatching2ElementSpec s_lobbyMemberLeftNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_LOBBY_MEMBER_DATA_INTERNAL, 1 },
	{ NP_MATCHING2_ELEMENT_EVENT_CAUSE, 1 },
	{ NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET, 0 },
	{ NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA, 0 },
};

/* where a member left notification goes */
struct LobbyMemberLeftTarget {
	SceNpMatching2LobbyMemberId memberId;
	struct NpMatching2LobbyMemberDataInternalElement *member;
	SceNpMatching2EventCause *cause;
	NpMatching2ServerData *ticket;
	SceNpMatching2PresenceOptionData *optData;
};

int _sceNpMatching2ParsePushLobbyMemberLeavePresence(const void *data, SceSize size,
	SceNpMatching2LobbyMemberId memberId, struct NpMatching2LobbyMemberDataInternalElement *member,
	SceNpMatching2EventCause *cause, NpMatching2ServerData *ticket,
	SceNpMatching2PresenceOptionData *optData)
{
	struct LobbyMemberLeftTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberId = memberId;
	target.member = member;
	sceClibMemset(member, 0, sizeof(*member));
	target.cause = cause;
	target.ticket = ticket;
	ticket->size = 0;
	target.optData = optData;
	sceClibMemset(optData, 0, sizeof(*optData));
	ret = npMatching2DecodeElements(data, size, s_lobbyMemberLeftNotifySpec, 4,
		decodeLobbyMemberLeftNotifyElement, &target);
	if (ret >= 0)
		ret = 0;
	return ret;
}

static const struct NpMatching2ElementSpec s_lobbyLeftNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_MEMBER_ID, 1 },
	{ NP_MATCHING2_ELEMENT_NP_ID, 1 },
	{ NP_MATCHING2_ELEMENT_EVENT_CAUSE, 1 },
	{ NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET, 0 },
	{ NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA, 0 },
};

/* where the notification that the console is out of the lobby goes */
struct LobbyLeftTarget {
	SceNpMatching2LobbyMemberId *memberId;
	SceNpId *npId;
	SceNpMatching2EventCause *cause;
	NpMatching2ServerData *ticket;
	SceNpMatching2PresenceOptionData *optData;
};

int npMatching2DecodeLobbyLeftNotify(const void *data, SceSize size,
	SceNpMatching2LobbyMemberId *memberId, SceNpId *npId, SceNpMatching2EventCause *cause,
	NpMatching2ServerData *ticket, SceNpMatching2PresenceOptionData *optData)
{
	struct LobbyLeftTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberId = memberId;
	target.npId = npId;
	target.cause = cause;
	target.ticket = ticket;
	ticket->size = 0;
	target.optData = optData;
	sceClibMemset(optData, 0, sizeof(*optData));
	ret = npMatching2DecodeElements(data, size, s_lobbyLeftNotifySpec, 5,
		decodeLobbyLeftNotifyElement, &target);
	if (ret >= 0)
		ret = 0;
	return ret;
}

static const struct NpMatching2ElementSpec s_lobbyDestroyedNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_EVENT_CAUSE, 1 },
	{ NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET, 0 },
	{ NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA, 0 },
};

/* where a lobby destroyed notification goes */
struct LobbyDestroyedTarget {
	SceNpMatching2EventCause *cause;
	NpMatching2ServerData *ticket;
	SceNpMatching2PresenceOptionData *optData;
};

int _sceNpMatching2ParsePushLobbyDeletePresence(const void *data, SceSize size,
	SceNpMatching2EventCause *cause, NpMatching2ServerData *ticket,
	SceNpMatching2PresenceOptionData *optData)
{
	struct LobbyDestroyedTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.cause = cause;
	target.ticket = ticket;
	ticket->size = 0;
	target.optData = optData;
	sceClibMemset(optData, 0, sizeof(*optData));
	ret = npMatching2DecodeElements(data, size, s_lobbyDestroyedNotifySpec, 3,
		decodeLobbyDestroyedNotifyElement, &target);
	if (ret >= 0)
		ret = 0;
	return ret;
}

/* an attribute into the first free one of attr: the member who set it, its date and its data */
static int decodeLobbyBinAttrInternal(SceUShort16 id, const void *data, SceUShort16 size,
	SceUShort16 attrNum, SceNpMatching2LobbyBinAttrInternal *attr)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceNpMatching2LobbyBinAttrInternal *slot;
	SceUInt32 i;
	int ret = 0;

	for (i = 0; i < attrNum; i++) {
		if (attr[i].data.id == 0)
			break;
	}
	if (i == attrNum)
		return ret;
	slot = &attr[i];
	slot->data.id = id;
	sceClibMemcpy_safe(&slot->updateMemberId, p, sizeof(slot->updateMemberId));
	slot->updateMemberId = sceNetNtohs(slot->updateMemberId);
	p += sizeof(slot->updateMemberId);
	ret = npMatching2DecodeDate(p, size - sizeof(slot->updateMemberId), &slot->updateDate);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2DecodeBlob(p, size - (p - (const SceUChar8 *)data), (void **)&slot->data.ptr,
		&slot->data.size);
	if (ret < 0)
		return ret;
	return p + ret - (const SceUChar8 *)data;
}

static int decodeLobbyDataInternalElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct NpMatching2LobbyDataInternalElement *lobby =
		(struct NpMatching2LobbyDataInternalElement *)arg;

	if (spec->type >= SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_1_ID &&
		spec->type <= SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_2_ID)
		return decodeLobbyBinAttrInternal(spec->type, data, size,
			SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_NUM, lobby->binAttr);
	return 0;
}

/* a lobby's data as it is on the wire, before its attributes */
#define LOBBY_DATA_INTERNAL_SIZE	72

static int decodeLobbyDataInternal(const void *data, SceUShort16 size,
	struct NpMatching2LobbyDataInternalElement *lobby, int required)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	const struct NpMatching2ElementSpec *spec;
	int ret;

	sceClibMemcpy_safe(&lobby->notifyType, p, sizeof(lobby->notifyType));
	sceClibMemcpy_safe(&lobby->flagAttr, p + 2, sizeof(lobby->flagAttr));
	lobby->flagAttr = sceNetNtohl(lobby->flagAttr);
	sceClibMemcpy_safe(&lobby->maxSlot, p + 6, sizeof(lobby->maxSlot));
	lobby->maxSlot = sceNetNtohs(lobby->maxSlot);
	sceClibMemcpy_safe(lobby->memberSlot, p + 8, sizeof(lobby->memberSlot));
	spec = s_lobbyBinAttrInternalSpec;
	if (required == 1)
		spec = s_lobbyBinAttrInternalRequiredSpec;
	ret = npMatching2DecodeElements(p + LOBBY_DATA_INTERNAL_SIZE,
		size - LOBBY_DATA_INTERNAL_SIZE, spec, 2, decodeLobbyDataInternalElement, lobby);
	if (ret >= 0)
		ret += LOBBY_DATA_INTERNAL_SIZE;
	return ret;
}

static int decodeLobbyMemberBinAttrInternal(const void *data, SceUShort16 size,
	const SceUChar8 *p, SceUShort16 id, SceNpMatching2LobbyMemberBinAttrInternal *attr)
{
	int ret = 0;

	if (attr->data.ptr != NULL)
		return ret;
	attr->data.id = id;
	ret = npMatching2DecodeDate(p, size - (p - (const SceUChar8 *)data), &attr->updateDate);
	if (ret < 0)
		return ret;
	p += ret;
	return npMatching2DecodeBlob(p, size - (p - (const SceUChar8 *)data), (void **)&attr->data.ptr,
		&attr->data.size);
}

/* where a member's elements go */
struct LobbyMemberDataInternalTarget {
	SceNpMatching2LobbyMemberId memberId;
	struct NpMatching2LobbyMemberDataInternalElement *member;
};

static int decodeLobbyMemberDataInternalElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct LobbyMemberDataInternalTarget *target = (struct LobbyMemberDataInternalTarget *)arg;
	struct NpMatching2LobbyMemberDataInternalElement *member = target->member;
	struct NpMatching2JoinedSessionElement *joinedSession;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_JOINED_SESSION:
		joinedSession = (struct NpMatching2JoinedSessionElement *)npMatching2Malloc(
			sizeof(*joinedSession));
		member->joinedSession = joinedSession;
		if (joinedSession == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		return npMatching2DecodeJoinedSession(data, size, joinedSession);
	case SCE_NP_MATCHING2_LOBBYMEMBER_BIN_ATTR_INTERNAL_1_ID:
		return decodeLobbyMemberBinAttrInternal(data, size, (const SceUChar8 *)data,
			SCE_NP_MATCHING2_LOBBYMEMBER_BIN_ATTR_INTERNAL_1_ID, &member->binAttr);
	case NP_MATCHING2_ELEMENT_NP_ID:
		return npMatching2DecodeNpId(data, size, &member->npId);
	}
	return 0;
}

static int decodeLobbyMemberDataInternal(const void *data, SceUShort16 size,
	SceNpMatching2LobbyMemberId memberId, struct NpMatching2LobbyMemberDataInternalElement *member,
	int required)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	struct LobbyMemberDataInternalTarget target;
	const struct NpMatching2ElementSpec *spec;
	int ret;

	sceClibMemcpy_safe(&member->memberId, p, sizeof(member->memberId));
	member->memberId = sceNetNtohs(member->memberId);
	p += sizeof(member->memberId);
	ret = npMatching2DecodeDate(p, size - sizeof(member->memberId), &member->joinDate);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemcpy_safe(&member->flagAttr, p, sizeof(member->flagAttr));
	member->flagAttr = sceNetNtohl(member->flagAttr);
	p += sizeof(member->flagAttr);
	target.memberId = memberId;
	target.member = member;
	spec = s_lobbyMemberDataInternalSpec;
	if (required == 1)
		spec = s_lobbyMemberDataInternalRequiredSpec;
	ret = npMatching2DecodeElements(p, size - (p - (const SceUChar8 *)data), spec, 5,
		decodeLobbyMemberDataInternalElement, &target);
	if (ret >= 0)
		ret = p + ret - (const SceUChar8 *)data;
	return ret;
}

static int decodeEnterLobbyReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct EnterLobbyTarget *target = (struct EnterLobbyTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_TARGET_SESSION_KEY:
		sceClibMemcpy_safe(target->targetSessionKey->data, data, size);
		target->targetSessionKey->size = size;
		break;
	case NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_TARGET_DATA:
		sceClibMemcpy_safe(target->targetData->data, data, size);
		target->targetData->size = size;
		break;
	case NP_MATCHING2_ELEMENT_LOBBY_DATA_INTERNAL:
		ret = decodeLobbyDataInternal(data, size, target->lobby, 1);
		break;
	case NP_MATCHING2_ELEMENT_LOBBY_MEMBER_DATA_INTERNAL:
		ret = decodeLobbyMemberDataInternal(data, size, target->memberId, target->member, 1);
		break;
	}
	return ret;
}

static int decodeReenterLobbyReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct ReenterLobbyTarget *target = (struct ReenterLobbyTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_MEMBER_ID:
		sceClibMemcpy_safe(target->memberIdOut, data, size);
		*target->memberIdOut = sceNetNtohs(*target->memberIdOut);
		break;
	case NP_MATCHING2_ELEMENT_TARGET_SESSION_KEY:
		sceClibMemcpy_safe(target->targetSessionKey->data, data, size);
		target->targetSessionKey->size = size;
		break;
	case NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_TARGET_DATA:
		sceClibMemcpy_safe(target->targetData->data, data, size);
		target->targetData->size = size;
		break;
	case NP_MATCHING2_ELEMENT_LOBBY_DATA_INTERNAL:
		ret = decodeLobbyDataInternal(data, size, target->lobby, 1);
		break;
	case NP_MATCHING2_ELEMENT_LOBBY_MEMBER_DATA_INTERNAL:
		ret = decodeLobbyMemberDataInternal(data, size, target->memberId, target->member, 1);
		break;
	}
	return ret;
}

static int decodeLeaveLobbyReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct LeaveLobbyTarget *target = (struct LeaveLobbyTarget *)arg;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	}
	return 0;
}

static int decodeSendLobbyChatMessageReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct SendLobbyChatMessageTarget *target = (struct SendLobbyChatMessageTarget *)arg;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_MESSAGE_DESTINATION:
		sceClibMemcpy_safe(target->destination, data, size);
		break;
	case NP_MATCHING2_ELEMENT_MESSAGE_FILTERED:
		sceClibMemcpy_safe(target->filtered, data, size);
		break;
	}
	return 0;
}

static int decodeLobbyChatMessageNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct LobbyChatMessageTarget *target = (struct LobbyChatMessageTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_MESSAGE_FILTERED:
		sceClibMemcpy_safe(target->filtered, data, size);
		break;
	case NP_MATCHING2_ELEMENT_OPTION:
		return npMatching2DecodeOption(data, size, target->option);
	case NP_MATCHING2_ELEMENT_MESSAGE_DESTINATION:
		sceClibMemcpy_safe(target->destination, data, size);
		*target->withDestination = 1;
		break;
	case NP_MATCHING2_ELEMENT_MESSAGE:
		if (size == 0) {
			*target->msg = NULL;
			*target->msgLen = 0;
			break;
		}
		*target->msg = npMatching2Malloc(size);
		if (*target->msg == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		sceClibMemcpy_safe(*target->msg, data, size);
		*target->msgLen = size;
		break;
	case NP_MATCHING2_ELEMENT_MEMBER_ID:
		sceClibMemcpy_safe(target->memberId, data, size);
		*target->memberId = sceNetNtohs(*target->memberId);
		break;
	case NP_MATCHING2_ELEMENT_NP_ID:
		return npMatching2DecodeNpId(data, size, target->npId);
	}
	return ret;
}

static int decodeLobbyMemberJoinedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct LobbyMemberJoinedTarget *target = (struct LobbyMemberJoinedTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_LOBBY_MEMBER_DATA_INTERNAL:
		sceClibMemset(target->member, 0, sizeof(*target->member));
		return decodeLobbyMemberDataInternal(data, size, target->memberId, target->member, 1);
	case NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA:
		sceClibMemcpy_safe(target->optData->data, data, size);
		target->optData->len = size;
		break;
	}
	return ret;
}

static int decodeLobbyMemberLeftNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct LobbyMemberLeftTarget *target = (struct LobbyMemberLeftTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_EVENT_CAUSE:
		sceClibMemcpy_safe(target->cause, data, size);
		break;
	case NP_MATCHING2_ELEMENT_LOBBY_MEMBER_DATA_INTERNAL:
		sceClibMemset(target->member, 0, sizeof(*target->member));
		return decodeLobbyMemberDataInternal(data, size, target->memberId, target->member, 1);
	case NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA:
		sceClibMemcpy_safe(target->optData->data, data, size);
		target->optData->len = size;
		break;
	}
	return ret;
}

static int decodeLobbyLeftNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct LobbyLeftTarget *target = (struct LobbyLeftTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_EVENT_CAUSE:
		sceClibMemcpy_safe(target->cause, data, size);
		break;
	case NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA:
		sceClibMemcpy_safe(target->optData->data, data, size);
		target->optData->len = size;
		break;
	case NP_MATCHING2_ELEMENT_MEMBER_ID:
		sceClibMemcpy_safe(target->memberId, data, size);
		*target->memberId = sceNetNtohs(*target->memberId);
		break;
	case NP_MATCHING2_ELEMENT_NP_ID:
		return npMatching2DecodeNpId(data, size, target->npId);
	}
	return ret;
}

static int decodeLobbyDestroyedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct LobbyDestroyedTarget *target = (struct LobbyDestroyedTarget *)arg;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_EVENT_CAUSE:
		sceClibMemcpy_safe(target->cause, data, size);
		break;
	case NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA:
		sceClibMemcpy_safe(target->optData->data, data, size);
		target->optData->len = size;
		break;
	}
	return 0;
}
