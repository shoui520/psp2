/*
 * SceNpMatching2: the codec of the protocol's request and reply messages, one encoder and one
 * decoder for each request (file name ours). Not written yet: these are placeholders for the
 * reply handlers that call them.
 */

#include <skeleton.h>
#include "np_matching2_internal.h"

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

STUB_FUNC(int, npMatching2EncodeGetWorldInfoListRequest, (void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey))
STUB_FUNC(int, npMatching2DecodeGetWorldInfoListReply, (const void *data, SceSize size,
	SceUInt32 *worldNum, struct NpMatching2WorldInfo **world, SceNpMatching2ServerId serverId))

STUB_FUNC(int, npMatching2EncodeKeepAliveRequest, (void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const SceNpMatching2WorldNumber *worldNumber, SceUShort16 worldNum))
STUB_FUNC(int, npMatching2DecodeKeepAliveReply, (const void *data, SceSize size,
	NpMatching2ServerData *keepAliveData))

STUB_FUNC(int, npMatching2EncodeConnectRequest, (void *buf, SceSize size,
	SceNpMatching2RequestId requestId, const SceNpCommunicationPassphrase *passPhrase,
	const SceNpCommunicationId *commId, SceNpMatching2ServerId serverId))
STUB_FUNC(int, npMatching2DecodeConnectReply, (const void *data, SceSize size,
	SceNpMatching2ServerId *serverId, SceNpMatching2ServerStatus *status))
STUB_FUNC(int, npMatching2EncodeLoginRequest, (void *buf, SceSize size,
	SceNpMatching2RequestId requestId, const char *environment,
	const SceNpCommunicationId *commId, SceNpMatching2ServerId serverId, const SceNpId *npId,
	const SceNpCommunicationPassphrase *passPhrase, const void *ticket, SceSize ticketSize,
	const char *reserved))
STUB_FUNC(int, npMatching2DecodeLoginReply, (const void *data, SceSize size, SceUInt32 *userId,
	NpMatching2ServerData *sessionData, NpMatching2ServerData *sessionKey,
	NpMatching2ServerData *keepAliveData, SceUShort16 *keepAliveInterval))
