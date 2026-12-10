/*
 * SceNpMatching2: signaling between the members of a room.
 */

#include <skeleton.h>
#include "np_matching2_internal.h"

STUB_FUNC(int, SceNpMatching2_B096B7A9, (SceUShort16 port))
STUB_FUNC(int, npMatching2SignalingInit, (SceInt32 threadPriority, SceInt32 cpuAffinityMask))
STUB_FUNC(int, npMatching2SignalingTerm, (void))
STUB_FUNC(int, npMatching2SignalingCreateContext, (const SceNpId *npId,
	SceNpMatching2ContextId ctxId))
STUB_FUNC(int, npMatching2SignalingDestroyContext, (SceNpMatching2ContextId ctxId))
STUB_FUNC(int, npMatching2SignalingSetOption, (int option))
STUB_FUNC(int, npMatching2SignalingPing, (SceNpMatching2ContextId ctxId, SceNetInAddr addr,
	SceNetInPort_t port, SceNetInAddr mappedAddr, SceNetInPort_t mappedPort, void *arg,
	SceUInt32 *rtt))
STUB_FUNC(int, SceNpMatching2_40585786, (SceUShort16 *port))
STUB_FUNC(int, sceNpMatching2SignalingGetConnectionStatus, (SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId, int *connStatus,
	SceNetInAddr *peerAddr, SceUShort16 *peerPort))
STUB_FUNC(int, sceNpMatching2SignalingGetConnectionInfo, (SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId, int code,
	SceNpMatching2SignalingConnectionInfo *info))
STUB_FUNC(int, sceNpMatching2SignalingGetLocalNetInfo, (SceNpMatching2SignalingNetInfo *netinfo))
STUB_FUNC(int, sceNpMatching2SignalingGetPeerNetInfo, (SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId memberId,
	SceNpMatching2SignalingRequestId *reqId))
STUB_FUNC(int, sceNpMatching2SignalingCancelPeerNetInfo, (SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId))
STUB_FUNC(int, sceNpMatching2SignalingGetPeerNetInfoResult, (SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingRequestId reqId, SceNpMatching2SignalingNetInfo *netinfo))


static NpMatching2PingCallback s_pingCallback = NULL;

void npMatching2SignalingSetPingCallback(NpMatching2PingCallback callback)
{
	s_pingCallback = callback;
}
