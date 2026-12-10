/*
 * SceNpMatching2: the codec of the lobby requests to the server and their replies: the lobby list,
 * joining a lobby, its connection and what the client reports back about it (file name ours).
 */

#include <libkernel/libkernel.h>
#include <net/inet.h>
#include "np_matching2_internal.h"

static int decodeLobbyInfoList(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg);
static int decodeConnectLobbyReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeJoinLobbyReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);

int npMatching2EncodeGetLobbyInfoListRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, const struct NpMatching2ListRange *range,
	const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum)
{
	union NpMatching2MessageUser user;
	SceUShort16 value;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	value = sceNetHtons(worldNumber);
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_WORLD_NUMBER, sizeof(value), &value);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeRangeFilter(p, size - (p - (SceUChar8 *)buf), range);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeAttributeIds(p, size - (p - (SceUChar8 *)buf), attrId, attrIdNum);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_GET_LOBBY_INFO_LIST, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_lobbyInfoListReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_RANGE_LIST, 1 },
	{ NP_MATCHING2_ELEMENT_ENTITLEMENT_ID, 0 },
};

static const struct NpMatching2ElementSpec s_lobbyInfoSpec[] = {
	{ NP_MATCHING2_ELEMENT_LOBBY_DATA, 0 },
};

/* where a GetLobbyInfoList reply goes */
struct LobbyInfoListTarget {
	SceUInt32 *lobbyNum;
	SceUInt32 *startIndex;
	SceUInt32 *total;
	struct NpMatching2LobbyInfoElement **lobby;
	SceNpEntitlementId *entitlementId;
	int *withEntitlementId;
	SceNpMatching2ServerId serverId;
	void *reserved;
};

int npMatching2DecodeGetLobbyInfoListReply(const void *data, SceSize size, SceUInt32 *startIndex,
	SceUInt32 *total, SceUInt32 *lobbyNum, struct NpMatching2LobbyInfoElement **lobby,
	SceNpEntitlementId *entitlementId, int *withEntitlementId, SceNpMatching2ServerId serverId,
	void *reserved)
{
	struct LobbyInfoListTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.startIndex = startIndex;
	target.total = total;
	target.lobbyNum = lobbyNum;
	*lobbyNum = 0;
	target.lobby = lobby;
	*lobby = NULL;
	target.entitlementId = entitlementId;
	target.withEntitlementId = withEntitlementId;
	*withEntitlementId = 0;
	target.serverId = serverId;
	target.reserved = reserved;
	ret = npMatching2DecodeElements(data, size, s_lobbyInfoListReplySpec, 2, decodeLobbyInfoList,
		&target);
	if (ret >= 0)
		return 0;
	if (*lobby != NULL)
		npMatching2FreeLobbyInfoArray(*lobby, *lobbyNum);
	*lobby = NULL;
	*lobbyNum = 0;
	return ret;
}

void npMatching2FreeLobbyInfoArray(struct NpMatching2LobbyInfoElement *lobby,
	SceUShort16 lobbyNum)
{
	SceUInt32 i;

	if (lobby == NULL)
		return;
	for (i = 0; i < lobbyNum; i++) {
		if (lobby[i].data != NULL)
			npMatching2Free(lobby[i].data);
		lobby[i].data = NULL;
	}
	npMatching2Free(lobby);
}

int npMatching2EncodeConnectLobbyRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket, const void *data, SceSize dataSize)
{
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET, ticket->size, ticket->data);
	if (ret < 0)
		return ret;
	p += ret;
	if (data != NULL && dataSize != 0) {
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
			NP_MATCHING2_ELEMENT_LOBBY_DATA, dataSize, data);
		if (ret < 0)
			return ret;
		p += ret;
	}
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_CONNECT_LOBBY, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_connectLobbyReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_ADDRESS, 0 },
};

/* where a ConnectLobby reply goes */
struct ConnectLobbyTarget {
	struct NpMatching2AddressElement *address;
	int *withAddress;
};

int npMatching2DecodeConnectLobbyReply(const void *data, SceSize size,
	struct NpMatching2AddressElement *address, int *withAddress)
{
	struct ConnectLobbyTarget target;

	sceClibMemset(&target, 0, sizeof(target));
	target.address = address;
	target.withAddress = withAddress;
	*withAddress = 0;
	return npMatching2DecodeElements(data, size, s_connectLobbyReplySpec, 1,
		decodeConnectLobbyReplyElement, &target);
}

/* a request of nothing but the ticket the lobby server handed out */
static inline int encodeTicketRequest(void *buf, SceSize size, SceUShort16 command,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket)
{
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET, ticket->size, ticket->data);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE, command, 0, 0,
		requestId, &user, length, sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

int npMatching2EncodeLobbyJoinedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket)
{
	return encodeTicketRequest(buf, size, NP_MATCHING2_COMMAND_LOBBY_JOINED, requestId, userId,
		sessionKey, ticket);
}

int npMatching2DecodeLobbyJoinedReply(void)
{
	return 0;
}

int npMatching2EncodeLobbyLeftRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket)
{
	return encodeTicketRequest(buf, size, NP_MATCHING2_COMMAND_LOBBY_LEFT, requestId, userId,
		sessionKey, ticket);
}

int npMatching2DecodeLobbyLeftReply(void)
{
	return 0;
}

int npMatching2EncodeLobbyClosedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket)
{
	return encodeTicketRequest(buf, size, NP_MATCHING2_COMMAND_LOBBY_CLOSED, requestId, userId,
		sessionKey, ticket);
}

int npMatching2DecodeLobbyClosedReply(void)
{
	return 0;
}

int npMatching2EncodeJoinLobbyRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber)
{
	union NpMatching2MessageUser user;
	SceUShort16 world;
	SceUShort16 lobby;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	lobby = lobbyNumber;
	world = sceNetHtons(worldNumber);
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_WORLD_NUMBER, sizeof(world), &world);
	if (ret < 0)
		return ret;
	p += ret;
	if (lobby != 0) {
		lobby = sceNetHtons(lobby);
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
			NP_MATCHING2_ELEMENT_LOBBY_NUMBER, sizeof(lobby), &lobby);
		if (ret < 0)
			return ret;
		p += ret;
	}
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_JOIN_LOBBY, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_joinLobbyReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_LOBBY_NUMBER, 0 },
	{ NP_MATCHING2_ELEMENT_ADDRESS, 0 },
	{ NP_MATCHING2_ELEMENT_TARGET_KEY, 1 },
	{ NP_MATCHING2_ELEMENT_LIST, 0 },
	{ NP_MATCHING2_ELEMENT_ENTITLEMENT_ID, 0 },
};

/* where a JoinLobby reply goes */
struct JoinLobbyTarget {
	SceNpMatching2LobbyNumber *lobbyNumber;
	struct NpMatching2AddressElement *address;
	NpMatching2ServerData *sessionKey;
	struct NpMatching2NamedIdList *namedId;
	SceNpEntitlementId *entitlementId;
	int *withEntitlementId;
};

int npMatching2DecodeJoinLobbyReply(const void *data, SceSize size,
	SceNpMatching2LobbyNumber *lobbyNumber, struct NpMatching2AddressElement *address,
	NpMatching2ServerData *sessionKey, struct NpMatching2NamedIdList *namedId,
	SceNpEntitlementId *entitlementId, int *withEntitlementId)
{
	struct JoinLobbyTarget target;
	int ret;

	sceClibMemset(lobbyNumber, 0, sizeof(*lobbyNumber));
	sceClibMemset(&target, 0, sizeof(target));
	target.lobbyNumber = lobbyNumber;
	if (lobbyNumber != NULL)
		*lobbyNumber = 0;
	target.address = address;
	target.sessionKey = sessionKey;
	sessionKey->size = 0;
	target.namedId = namedId;
	sceClibMemset(namedId, 0, sizeof(*namedId));
	target.entitlementId = entitlementId;
	target.withEntitlementId = withEntitlementId;
	*withEntitlementId = 0;
	ret = npMatching2DecodeElements(data, size, s_joinLobbyReplySpec, 5,
		decodeJoinLobbyReplyElement, &target);
	if (ret >= 0)
		return 0;
	if (target.namedId->array != NULL)
		npMatching2Free(target.namedId->array);
	target.namedId->array = NULL;
	return ret;
}

int npMatching2EncodeLobbyUpdatedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket)
{
	return encodeTicketRequest(buf, size, NP_MATCHING2_COMMAND_LOBBY_UPDATED, requestId, userId,
		sessionKey, ticket);
}

int npMatching2DecodeLobbyUpdatedReply(void)
{
	return 0;
}

int npMatching2EncodeUpdateLobbySessionRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber)
{
	union NpMatching2MessageUser user;
	SceUShort16 world;
	SceUShort16 lobby;
	SceUChar8 *p;
	int length;
	int ret;

	world = worldNumber;
	lobby = lobbyNumber;
	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	length = NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (world != 0) {
		world = sceNetHtons(world);
		ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
			NP_MATCHING2_ELEMENT_WORLD_NUMBER, sizeof(world), &world);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (lobby != 0) {
		lobby = sceNetHtons(lobby);
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_LOBBY_NUMBER,
			sizeof(lobby), &lobby);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_UPDATE_LOBBY_SESSION, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

int npMatching2DecodeUpdateLobbySessionReply(void)
{
	return 0;
}

static int decodeLobbyInfoElement(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct NpMatching2LobbyInfoElement *lobby = (struct NpMatching2LobbyInfoElement *)arg;
	SceSize dataSize = size;

	if (spec->type == NP_MATCHING2_ELEMENT_LOBBY_DATA) {
		if (dataSize != 0) {
			lobby->data = npMatching2Malloc(dataSize);
			if (lobby->data == NULL)
				return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			sceClibMemcpy_safe(lobby->data, data, dataSize);
			lobby->dataSize = dataSize;
		} else {
			lobby->data = NULL;
			lobby->dataSize = 0;
		}
	}
	return 0;
}

/* a lobby's numbers as they are on the wire */
#define LOBBY_INFO_SIZE	74

static int decodeLobbyInfo(SceUShort16 type, const void *data, SceUShort16 size, void *item,
	void *arg)
{
	struct NpMatching2LobbyInfoElement *lobby = (struct NpMatching2LobbyInfoElement *)item;
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 worldNumber = 0;
	SceUShort16 lobbyNumber = 0;
	int ret;

	sceClibMemcpy_safe(&worldNumber, p, sizeof(worldNumber));
	lobby->worldNumber = sceNetNtohs(worldNumber);
	sceClibMemcpy_safe(&lobbyNumber, p + 2, sizeof(lobbyNumber));
	lobby->lobbyNumber = sceNetNtohs(lobbyNumber);
	sceClibMemcpy_safe(&lobby->flagAttr, p + 4, sizeof(lobby->flagAttr));
	lobby->flagAttr = sceNetNtohl(lobby->flagAttr);
	sceClibMemcpy_safe(&lobby->maxSlot, p + 8, sizeof(lobby->maxSlot));
	lobby->maxSlot = sceNetNtohs(lobby->maxSlot);
	sceClibMemcpy_safe(lobby->slot, p + 10, sizeof(lobby->slot));
	ret = npMatching2DecodeElements(p + LOBBY_INFO_SIZE, size - LOBBY_INFO_SIZE, s_lobbyInfoSpec,
		1, decodeLobbyInfoElement, lobby);
	if (ret >= 0)
		ret = sizeof(*lobby);
	return ret;
}

/* the 16-bit start index and total that come after a range list's header */
#define RANGE_LIST_HEADER_SIZE	8

static int decodeLobbyInfoList(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct LobbyInfoListTarget *target = (struct LobbyInfoListTarget *)arg;
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 type;
	SceUShort16 num;
	SceUShort16 value;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_RANGE_LIST:
		sceClibMemcpy_safe(&type, p, sizeof(type));
		type = sceNetNtohs(type) & NP_MATCHING2_ELEMENT_TYPE_MASK;
		sceClibMemcpy_safe(&num, p + sizeof(type), sizeof(num));
		num = sceNetNtohs(num);
		if (type == NP_MATCHING2_ELEMENT_LOBBY_INFO) {
			sceClibMemcpy_safe(&value, p + 4, sizeof(value));
			*target->startIndex = sceNetNtohs(value);
			sceClibMemcpy_safe(&value, p + 6, sizeof(value));
			*target->total = sceNetNtohs(value);
			ret = npMatching2DecodeElementArray(NP_MATCHING2_ELEMENT_LOBBY_INFO,
				p + RANGE_LIST_HEADER_SIZE, size - RANGE_LIST_HEADER_SIZE, num,
				(void **)target->lobby, num * sizeof(struct NpMatching2LobbyInfoElement),
				decodeLobbyInfo, &target->serverId);
			if (ret >= 0)
				*target->lobbyNum = ret;
		}
		break;
	case NP_MATCHING2_ELEMENT_ENTITLEMENT_ID:
		sceClibMemcpy_safe(target->entitlementId, data, size);
		*target->withEntitlementId = 1;
		break;
	}
	return ret;
}

static int decodeConnectLobbyReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct ConnectLobbyTarget *target = (struct ConnectLobbyTarget *)arg;
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_ADDRESS) {
		ret = npMatching2DecodeAddress(data, size, target->address);
		if (ret >= 0)
			*target->withAddress = 1;
	}
	return ret;
}

static int decodeJoinLobbyReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct JoinLobbyTarget *target = (struct JoinLobbyTarget *)arg;
	SceSize dataSize = size;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_LOBBY_NUMBER:
		if (target->lobbyNumber != NULL) {
			sceClibMemcpy_safe(target->lobbyNumber, data, dataSize);
			*target->lobbyNumber = sceNetNtohs(*target->lobbyNumber);
		}
		break;
	case NP_MATCHING2_ELEMENT_ADDRESS:
		if (target->address != NULL)
			ret = npMatching2DecodeAddress(data, dataSize, target->address);
		break;
	case NP_MATCHING2_ELEMENT_TARGET_KEY:
		sceClibMemcpy_safe(target->sessionKey->data, data, dataSize);
		target->sessionKey->size = dataSize;
		break;
	case NP_MATCHING2_ELEMENT_LIST:
		if (target->namedId != NULL)
			ret = npMatching2DecodeNamedIds(data, dataSize, &target->namedId->num,
				&target->namedId->array);
		break;
	case NP_MATCHING2_ELEMENT_ENTITLEMENT_ID:
		sceClibMemcpy_safe(target->entitlementId, data, dataSize);
		*target->withEntitlementId = 1;
		break;
	}
	return ret;
}
