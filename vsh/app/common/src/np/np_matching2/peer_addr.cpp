/*
 * SceNpMatching2: the peer address queue, run for titles built with SDK 1.80 or later.
 */

#include <skeleton.h>
#include "np_matching2_internal.h"

STUB_FUNC(int, npMatching2PeerAddrInit, (void))
STUB_FUNC(int, npMatching2PeerAddrTerm, (void))
STUB_FUNC(void, npMatching2PeerAddrUpdate, (void))
STUB_FUNC(int, npMatching2PeerAddrRequestPingInfo, (SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RequestId requestId,
	const SceNpMatching2RequestOptParam *optParam))
