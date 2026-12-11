/*
 * SceNpMatching2: the callbacks signaling hooks into the library (file name ours). Signaling
 * sets them when it starts and clears them when it stops; the library calls them for the
 * requests signaling makes and the room events and messages it sees.
 */

#include <libkernel/libkernel.h>
#include "signaling.h"

static struct NpMatching2SignalingHandlers s_signalingHandlers;

int npMatching2SignalingSendRoomMessage(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SendRoomMessageRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	SceNpMatching2RequestOptParam param;

	if (s_signalingHandlers.requestCallback == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;

	/* what the caller leaves out, signaling's request callback fills in */
	sceClibMemset(&param, 0, sizeof(param));
	if (optParam != NULL) {
		sceClibMemcpy_safe(&param, optParam, sizeof(param));
		if (optParam->cbFunc == NULL)
			param.cbFunc = s_signalingHandlers.requestCallback;
		if (optParam->cbFuncArg == NULL)
			param.cbFuncArg = s_signalingHandlers.requestCallbackArg;
	} else {
		param.cbFunc = s_signalingHandlers.requestCallback;
		param.cbFuncArg = s_signalingHandlers.requestCallbackArg;
	}
	return npMatching2SendRoomMessage(ctxId, reqParam, &param, assignedReqId,
		NP_MATCHING2_REQUEST_SOURCE_SIGNALING);
}

int npMatching2SetSignalingHandlers(const struct NpMatching2SignalingHandlers *handlers)
{
	sceClibMemcpy_safe(&s_signalingHandlers, handlers, sizeof(s_signalingHandlers));
	return 0;
}

int npMatching2ClearSignalingHandlers(void)
{
	sceClibMemset(&s_signalingHandlers, 0, sizeof(s_signalingHandlers));
	return 0;
}

void npMatching2SignalingNotifyRoomEvent(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2Event event, const void *data)
{
	if (s_signalingHandlers.roomEventCallback != NULL)
		s_signalingHandlers.roomEventCallback(ctxId, roomId, event, data,
			s_signalingHandlers.roomEventCallbackArg);
}

void npMatching2SignalingNotifyRoomMessage(SceUInt32 source, SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId srcMemberId,
	SceNpMatching2Event event, const void *data)
{
	/* only the messages signaling and the library send are signaling's */
	if ((source & NP_MATCHING2_REQUEST_SOURCE_SIGNALING) != 0 &&
	    s_signalingHandlers.roomMessageCallback != NULL)
		s_signalingHandlers.roomMessageCallback(ctxId, roomId, srcMemberId, event, data,
			s_signalingHandlers.roomMessageCallbackArg);
}

/* hands signaling a request the library completed, with the argument it traces requests with */
void npMatching2TraceRequest(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId requestId,
	SceUShort16 event, int errorCode, const void *data)
{
	if (s_signalingHandlers.requestCallback != NULL)
		s_signalingHandlers.requestCallback(ctxId, requestId, event, errorCode, data,
			s_signalingHandlers.traceArg);
}

void npMatching2PostSignalingEvent(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId memberId, SceNpMatching2Event event, int errorCode)
{
	CtxMgr::getInstance()->postSignalingEvent(ctxId, roomId, memberId, event, errorCode);
}
