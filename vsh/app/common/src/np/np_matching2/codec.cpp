/*
 * SceNpMatching2: the codec of the requests to the server itself and their replies: connect, login,
 * keep-alive, the users' information and the worlds (file name ours).
 */

#include <skeleton.h>
#include <libaes.h>
#include <libkernel/libkernel.h>
#include <net/inet.h>
#include "np_matching2_internal.h"

static int decodeUserInfoList(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg);
static int decodeWorldInfoList(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg);

#define AES_BLOCK_BITS	128
#define AES_BLOCK_SIZE	16

int npMatching2DecryptServerData(const NpMatching2ServerData *key, const NpMatching2ServerData *src,
	NpMatching2ServerData *dst)
{
	SceAesContext ctx;
	SceUInt32 offset;
	int ret;

	sceClibMemset(&ctx, 0, sizeof(ctx));
	ret = sceAesScheduleKey(&ctx, AES_BLOCK_BITS, key->size * 8, key->data);
	if (ret >= 0) {
		for (offset = 0; offset < src->size; offset += AES_BLOCK_SIZE) {
			sceAesDecrypt(&ctx, src->data + offset, dst->data + offset);
			if (ret < 0)
				return ret;
		}
		dst->size = src->size;
	}
	return ret;
}

int npMatching2EncodeConnectRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	const SceNpCommunicationPassphrase *passPhrase, const SceNpCommunicationId *commId,
	SceNpMatching2ServerId serverId)
{
	SceUChar8 *p;
	SceUShort16 value;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeCommunicationId(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE, commId);
	if (ret < 0)
		return ret;
	p += ret;
	value = sceNetHtons(serverId);
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_SERVER_ID, sizeof(value), &value);
	if (ret < 0)
		return ret;
	p += ret;
	length = p - (SceUChar8 *)buf;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_CONNECT, 0, 0, requestId, NULL, length, passPhrase,
		NP_MATCHING2_SIGNATURE_KEY_SIZE);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_connectReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_CONNECT_RESULT, 1 },
};

/* where a Connect reply goes */
struct ConnectReplyTarget {
	SceNpMatching2ServerId *serverId;
	SceNpMatching2ServerStatus *status;
};

static int decodeConnectReplyElement(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct ConnectReplyTarget *target = (struct ConnectReplyTarget *)arg;
	const SceUChar8 *p = (const SceUChar8 *)data;

	if (spec->type == NP_MATCHING2_ELEMENT_CONNECT_RESULT) {
		sceClibMemcpy_safe(target->serverId, p, sizeof(*target->serverId));
		*target->serverId = sceNetNtohs(*target->serverId);
		sceClibMemcpy_safe(target->status, p + sizeof(*target->serverId),
			sizeof(*target->status));
	}
	return 0;
}

int npMatching2DecodeConnectReply(const void *data, SceSize size,
	SceNpMatching2ServerId *serverId, SceNpMatching2ServerStatus *status)
{
	struct ConnectReplyTarget target;

	sceClibMemset(&target, 0, sizeof(target));
	target.serverId = serverId;
	target.status = status;
	return npMatching2DecodeElements(data, size, s_connectReplySpec, 1, decodeConnectReplyElement,
		&target);
}

#define SIGNATURE_SIZE	16

int npMatching2EncodeLoginRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	const char *environment, const SceNpCommunicationId *commId, SceNpMatching2ServerId serverId,
	const SceNpId *npId, const SceNpCommunicationPassphrase *passPhrase, const void *ticket,
	SceSize ticketSize, const char *reserved)
{
	SceUChar8 *p;
	SceUShort16 value;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_ENVIRONMENT, sceClibStrnlen(environment, 0x7FFFFFFF), environment);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeCommunicationId(p, size - (p - (SceUChar8 *)buf), commId);
	if (ret < 0)
		return ret;
	p += ret;
	value = sceNetHtons(serverId);
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_SERVER_ID, sizeof(value), &value);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeNpId(p, size - (p - (SceUChar8 *)buf), npId);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_PASSPHRASE, sizeof(passPhrase->data), passPhrase->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf), NP_MATCHING2_ELEMENT_TICKET,
		ticketSize, ticket);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_SIGNATURE, SIGNATURE_SIZE, reserved);
	if (ret < 0)
		return ret;
	p += ret;
	length = p - (SceUChar8 *)buf;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_LOGIN, 0, 0, requestId, NULL, length, NULL, 0);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_loginReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_USER_ID, 1 },
	{ NP_MATCHING2_ELEMENT_SESSION_DATA, 1 },
	{ NP_MATCHING2_ELEMENT_SESSION_KEY, 1 },
	{ NP_MATCHING2_ELEMENT_KEEP_ALIVE_DATA, 1 },
	{ NP_MATCHING2_ELEMENT_KEEP_ALIVE_INTERVAL, 1 },
};

/* where a Login reply goes */
struct LoginReplyTarget {
	SceUInt32 *userId;
	NpMatching2ServerData *sessionData;
	NpMatching2ServerData *sessionKey;
	NpMatching2ServerData *keepAliveData;
	SceUShort16 *keepAliveInterval;
};

static int decodeLoginReplyElement(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct LoginReplyTarget *target = (struct LoginReplyTarget *)arg;
	SceSize dataSize = size;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_KEEP_ALIVE_INTERVAL:
		sceClibMemcpy_safe(target->keepAliveInterval, data, size);
		*target->keepAliveInterval = sceNetNtohs(*target->keepAliveInterval);
		break;
	case NP_MATCHING2_ELEMENT_KEEP_ALIVE_DATA:
		sceClibMemcpy_safe(target->keepAliveData->data, data, size);
		target->keepAliveData->size = dataSize;
		break;
	case NP_MATCHING2_ELEMENT_SESSION_DATA:
		sceClibMemcpy_safe(target->sessionData->data, data, size);
		target->sessionData->size = dataSize;
		break;
	case NP_MATCHING2_ELEMENT_SESSION_KEY:
		sceClibMemcpy_safe(target->sessionKey->data, data, size);
		target->sessionKey->size = dataSize;
		break;
	case NP_MATCHING2_ELEMENT_USER_ID:
		sceClibMemcpy_safe(target->userId, data, size);
		break;
	}
	return 0;
}

int npMatching2DecodeLoginReply(const void *data, SceSize size, SceUInt32 *userId,
	NpMatching2ServerData *sessionData, NpMatching2ServerData *sessionKey,
	NpMatching2ServerData *keepAliveData, SceUShort16 *keepAliveInterval)
{
	struct LoginReplyTarget target;

	sceClibMemset(&target, 0, sizeof(target));
	target.userId = userId;
	sessionData->size = 0;
	target.sessionData = sessionData;
	sessionKey->size = 0;
	target.sessionKey = sessionKey;
	target.keepAliveData = keepAliveData;
	keepAliveData->size = 0;
	target.keepAliveInterval = keepAliveInterval;
	return npMatching2DecodeElements(data, size, s_loginReplySpec, 5, decodeLoginReplyElement,
		&target);
}

int npMatching2EncodeKeepAliveRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const SceNpMatching2WorldNumber *worldNumber, SceUInt32 worldNum)
{
	union NpMatching2MessageUser user;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	length = NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (worldNumber != NULL && worldNum != 0) {
		ret = npMatching2EncodeWorldNumbers((SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE,
			size - NP_MATCHING2_REQUEST_HEADER_SIZE, worldNumber, worldNum);
		if (ret < 0)
			return ret;
		length = ret + NP_MATCHING2_REQUEST_HEADER_SIZE;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_KEEP_ALIVE, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_keepAliveReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_KEEP_ALIVE_DATA, 1 },
};

static int decodeKeepAliveReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	NpMatching2ServerData **keepAliveData = (NpMatching2ServerData **)arg;
	SceSize dataSize = size;

	if (spec->type == NP_MATCHING2_ELEMENT_KEEP_ALIVE_DATA) {
		sceClibMemcpy_safe((*keepAliveData)->data, data, size);
		(*keepAliveData)->size = dataSize;
	}
	return 0;
}

int npMatching2DecodeKeepAliveReply(const void *data, SceSize size,
	NpMatching2ServerData *keepAliveData)
{
	NpMatching2ServerData *target;

	sceClibMemset(&target, 0, sizeof(target));
	target = keepAliveData;
	keepAliveData->size = 0;
	return npMatching2DecodeElements(data, size, s_keepAliveReplySpec, 1,
		decodeKeepAliveReplyElement, &target);
}

int npMatching2EncodeSetUserInfoRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const SceNpMatching2BinAttr *userBinAttr)
{
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_USER_BIN_ATTR, userBinAttr->size, userBinAttr->ptr);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	user.userId = userId;
	length = p - (SceUChar8 *)buf;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_SET_USER_INFO, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

int npMatching2DecodeSetUserInfoReply(void)
{
	return 0;
}

int npMatching2EncodeGetUserInfoListRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId,
	const SceNpCommunicationPassphrase *passPhrase, const SceNpCommunicationId *commId,
	SceNpMatching2ServerId serverId, const SceNpOnlineId *onlineId, SceUInt32 onlineIdNum,
	const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum)
{
	union NpMatching2MessageUser user;
	SceNpMatching2AttributeId sessionAttrId;
	SceUShort16 value;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	sessionAttrId = NP_MATCHING2_ELEMENT_SESSION;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeCommunicationId(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE, commId);
	if (ret < 0)
		return ret;
	p += ret;
	value = sceNetHtons(serverId);
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_SERVER_ID, sizeof(value), &value);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeOnlineIds(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_ONLINE_ID, onlineId, onlineIdNum);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeAttributeIds(p, size - (p - (SceUChar8 *)buf), attrId, attrIdNum);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeAttributeIds(p, size - (p - (SceUChar8 *)buf), &sessionAttrId, 1);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_GET_USER_INFO_LIST, 0, 0, requestId, &user, length, passPhrase,
		NP_MATCHING2_SIGNATURE_KEY_SIZE);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_userInfoListReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_LIST, 1 },
};

static const struct NpMatching2ElementSpec s_userInfoSpec[] = {
	{ NP_MATCHING2_ELEMENT_NP_ID, 1 },
	{ 12, 0 },
	{ 13, 0 },
	{ NP_MATCHING2_ELEMENT_USER_BIN_ATTR, 0 },
	{ NP_MATCHING2_ELEMENT_LIST, 0 },
};

/* where a GetUserInfoList reply goes, and the user being decoded */
struct UserInfoListTarget {
	SceUShort16 *userNum;
	struct NpMatching2UserInfoElement **user;
	struct NpMatching2UserInfoElement *current;
};

int npMatching2DecodeGetUserInfoListReply(const void *data, SceSize size, SceUShort16 *userNum,
	struct NpMatching2UserInfoElement **user)
{
	struct UserInfoListTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.userNum = userNum;
	*userNum = 0;
	target.user = user;
	*user = NULL;
	ret = npMatching2DecodeElements(data, size, s_userInfoListReplySpec, 1,
		decodeUserInfoList, &target);
	if (ret >= 0)
		return 0;
	if (*user != NULL)
		npMatching2FreeUserInfoArray(*user, *userNum);
	*user = NULL;
	*userNum = 0;
	return ret;
}

void npMatching2FreeUserInfoArray(struct NpMatching2UserInfoElement *user, SceUShort16 userNum)
{
	SceUInt32 i;

	if (user == NULL)
		return;
	for (i = 0; i < userNum; i++) {
		if (user[i].userBinAttr.ptr != NULL)
			npMatching2Free(user[i].userBinAttr.ptr);
		user[i].userBinAttr.ptr = NULL;
		if (user[i].joinedSession != NULL)
			npMatching2Free(user[i].joinedSession);
		user[i].joinedSession = NULL;
	}
	npMatching2Free(user);
}

int npMatching2EncodeGetWorldInfoListRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey)
{
	union NpMatching2MessageUser user;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	sceClibMemset(&user, 0, sizeof(user));
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_GET_WORLD_INFO_LIST, 0, 0, requestId, &user,
		NP_MATCHING2_REQUEST_HEADER_SIZE, sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = NP_MATCHING2_REQUEST_HEADER_SIZE;
	return ret;
}

static const struct NpMatching2ElementSpec s_worldInfoListReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_LIST, 1 },
};

static const struct NpMatching2ElementSpec s_worldInfoSpec[] = {
	{ NP_MATCHING2_ELEMENT_ENTITLEMENT_ID, 0 },
};

/* where a GetWorldInfoList reply goes, and the world decoded last */
struct WorldInfoListTarget {
	SceUInt32 *worldNum;
	struct NpMatching2WorldInfo **world;
	struct NpMatching2WorldInfo *last;
	SceNpMatching2ServerId serverId;
};

int npMatching2DecodeGetWorldInfoListReply(const void *data, SceSize size, SceUInt32 *worldNum,
	struct NpMatching2WorldInfo **world, SceNpMatching2ServerId serverId)
{
	struct WorldInfoListTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.worldNum = worldNum;
	*worldNum = 0;
	target.world = world;
	*world = NULL;
	target.serverId = serverId;
	ret = npMatching2DecodeElements(data, size, s_worldInfoListReplySpec, 1, decodeWorldInfoList,
		&target);
	if (ret >= 0)
		return 0;
	if (*world != NULL)
		npMatching2Free(*world);
	*world = NULL;
	*worldNum = 0;
	return ret;
}

static int decodeUserInfoElement(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct UserInfoListTarget *target = (struct UserInfoListTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_USER_BIN_ATTR:
		if (target->current->userBinAttr.ptr == NULL)
			ret = npMatching2DecodeBinAttr(data, size, spec->type,
				&target->current->userBinAttr);
		break;
	case NP_MATCHING2_ELEMENT_NP_ID:
		ret = npMatching2DecodeNpId(data, size, &target->current->npId);
		break;
	case NP_MATCHING2_ELEMENT_LIST:
		ret = npMatching2DecodeJoinedSessions(data, size, &target->current->joinedSessionNum,
			&target->current->joinedSession);
		break;
	}
	return ret;
}

static int decodeUserInfo(SceUShort16 type, const void *data, SceUShort16 size, void *item,
	void *arg)
{
	struct UserInfoListTarget *target = (struct UserInfoListTarget *)arg;
	int ret;

	target->current = (struct NpMatching2UserInfoElement *)item;
	ret = npMatching2DecodeElements(data, size, s_userInfoSpec, 5, decodeUserInfoElement, target);
	if (ret >= 0)
		return sizeof(struct NpMatching2UserInfoElement);
	return ret;
}

static int decodeUserInfoList(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct UserInfoListTarget *target = (struct UserInfoListTarget *)arg;
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 header[2];
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_LIST) {
		sceClibMemcpy_safe(&header[0], p, sizeof(header[0]));
		header[0] = sceNetNtohs(header[0]) & NP_MATCHING2_ELEMENT_TYPE_MASK;
		sceClibMemcpy_safe(&header[1], p + sizeof(header[0]), sizeof(header[1]));
		header[1] = sceNetNtohs(header[1]);
		if (header[0] == NP_MATCHING2_ELEMENT_USER_INFO) {
			ret = npMatching2DecodeElementArray(NP_MATCHING2_ELEMENT_USER_INFO,
				p + NP_MATCHING2_ELEMENT_HEADER_SIZE, size - NP_MATCHING2_ELEMENT_HEADER_SIZE,
				header[1], (void **)target->user,
				header[1] * sizeof(struct NpMatching2UserInfoElement), decodeUserInfo, target);
			if (ret >= 0)
				*target->userNum = ret;
		}
	}
	return ret;
}

static int decodeWorldInfoElement(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct NpMatching2WorldInfo *world = (struct NpMatching2WorldInfo *)arg;

	if (spec->type == NP_MATCHING2_ELEMENT_ENTITLEMENT_ID) {
		sceClibMemcpy_safe(&world->entitlementId, data, size);
		world->withEntitlementId = 1;
	}
	return 0;
}

/* a world's numbers as they are on the wire */
#define WORLD_INFO_SIZE	18

static int decodeWorldInfo(SceUShort16 type, const void *data, SceUShort16 size, void *item,
	void *arg)
{
	struct WorldInfoListTarget *target = (struct WorldInfoListTarget *)arg;
	struct NpMatching2WorldInfo *world = (struct NpMatching2WorldInfo *)item;
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 value16 = 0;
	SceUShort16 net16;
	SceUInt32 net32;
	int ret;

	sceClibMemcpy_safe(&value16, p, sizeof(value16));
	value16 = sceNetNtohs(value16);
	world->worldNumber = value16;
	sceClibMemcpy_safe(&net16, p + 2, sizeof(net16));
	world->numOfLobby = sceNetNtohs(net16);
	sceClibMemcpy_safe(&net32, p + 4, sizeof(net32));
	world->maxNumOfTotalLobbyMember = sceNetNtohl(net32);
	sceClibMemcpy_safe(&net32, p + 8, sizeof(net32));
	world->curNumOfTotalLobbyMember = sceNetNtohl(net32);
	sceClibMemcpy_safe(&net16, p + 12, sizeof(net16));
	world->curNumOfRoom = sceNetNtohs(net16);
	sceClibMemcpy_safe(&net32, p + 14, sizeof(net32));
	world->curNumOfTotalRoomMember = sceNetNtohl(net32);
	ret = npMatching2DecodeElements(p + WORLD_INFO_SIZE, size - WORLD_INFO_SIZE, s_worldInfoSpec,
		1, decodeWorldInfoElement, world);
	if (ret >= 0) {
		if (target->last != NULL)
			target->last->next = world;
		ret = sizeof(*world);
		target->last = world;
	}
	return ret;
}

static int decodeWorldInfoList(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct WorldInfoListTarget *target = (struct WorldInfoListTarget *)arg;
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 header[2];
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_LIST) {
		sceClibMemcpy_safe(&header[0], p, sizeof(header[0]));
		header[0] = sceNetNtohs(header[0]) & NP_MATCHING2_ELEMENT_TYPE_MASK;
		sceClibMemcpy_safe(&header[1], p + sizeof(header[0]), sizeof(header[1]));
		header[1] = sceNetNtohs(header[1]);
		if (header[0] == NP_MATCHING2_ELEMENT_WORLD_INFO) {
			ret = npMatching2DecodeElementArray(NP_MATCHING2_ELEMENT_WORLD_INFO,
				p + NP_MATCHING2_ELEMENT_HEADER_SIZE, size - NP_MATCHING2_ELEMENT_HEADER_SIZE,
				header[1], (void **)target->world,
				header[1] * sizeof(struct NpMatching2WorldInfo), decodeWorldInfo, target);
			if (ret >= 0)
				*target->worldNum = ret;
		}
	}
	return ret;
}

/* the room member requests: a later file of Sony's, here until it is written */
STUB_FUNC(int, npMatching2EncodeGetRoomMemberDataExternalListRequest, (void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2RoomNumber roomNumber,
	const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum))
STUB_FUNC(int, npMatching2DecodeGetRoomMemberDataExternalListReply, (const void *data,
	SceSize size, SceUShort16 *memberNum, SceNpMatching2RoomMemberDataExternal **member))

void npMatching2FreeRoomMemberDataExternalArray(SceNpMatching2RoomMemberDataExternal *member,
	SceUShort16 memberNum)
{
	if (member != NULL)
		npMatching2Free(member);
}

