/*
 * npp2_jga_reqsys.cpp: SceNpJgaReqSysLwMutex Join-Game-Ack request manager
 * (0x81022b6c..0x8102326c, 0x810232b8, 0x810235d8).
 */
#include "npp2_common.h"

#include <np/npbasic/npbasic.h>
#include <np/impsutility/raw_message_client.h>

namespace npp2 {

namespace {

enum {
	kJgaTimeoutSeconds     = 30,
	kJgaResponsePacketSize = 132,
	kErrJgaIpcInvalidArg   = (int)0x80559A01,
	kErrJgaIpcTooLarge     = (int)0x80559A04,
	kErrJgaIpcInvalidType  = (int)0x80559A07,
	kErrJgaIpcBadRespType  = (int)0x80559A09,
	kErrJgaNpNotFound      = (int)0x80551142,
	kErrJgaNpCanceled      = (int)0x80551214
};

/* 0x810235d8: Validate raw message header type (1 or 2) and forward to IMPS client */
__attribute__((noinline))
static int NpImpsRawMsgSendRequest(void *msg, SceSize size)
{
	if (msg == NULL)
		return kErrJgaIpcInvalidArg;
	int msgType = *reinterpret_cast<const int *>(msg);
	if (msgType != 2 && msgType != 1)
		return kErrJgaIpcInvalidType;
	NpImpsRawMsgClient *client = npImpsRawMsgClientGet();
	return npImpsRawMsgClientSend(client, msg, size);
}

struct NpBasicJgaReqPacket {
	int type;
	int requestId;
	uint32_t timeoutUsec;
	uint32_t timeoutHigh;
	SceNpId peer;
	SceNpId self;
	SceSize dataSize;
	uint8_t data[164];
};
typedef char NpBasicJgaReqPacketSize[sizeof(NpBasicJgaReqPacket) == 256 ? 1 : -1];

/* 0x810232b8: Pack and send a type-1 JGA request/cancel packet via IMPS raw message */
__attribute__((noinline))
static int NpBasicJgaSendRequest(const SceNpId *self, const SceNpId *peer,
				 const void *data, SceSize dataSize,
				 int *outReqId, int timeoutSec)
{
	SceSize totalSize = dataSize + 96u;
	if (totalSize > sizeof(NpBasicJgaReqPacket))
		return kErrJgaIpcTooLarge;

	NpBasicJgaReqPacket pkt;
	sceClibMemset(&pkt, 0, sizeof(pkt));
	pkt.type = 1;
	sceClibMemcpy_safe(&pkt.self, self, sizeof(SceNpId));
	sceClibMemcpy_safe(&pkt.peer, peer, sizeof(SceNpId));
	pkt.dataSize = dataSize;
	if (data != NULL)
		sceClibMemcpy_safe(pkt.data, data, dataSize);
	pkt.timeoutUsec = static_cast<uint32_t>(1000000 * timeoutSec);
	pkt.timeoutHigh = 0;

	int ret = NpImpsRawMsgSendRequest(&pkt, totalSize);
	if (ret >= 0) {
		*outReqId = ret;
		ret = SCE_OK;
	}
	return ret;
}

/* 112B: Global Join-Game-Ack request manager state (0x810906D0) */
struct JgaReqSysContext {
	/* 0x81023198 */
	__attribute__((noinline)) JgaReqSysContext()
	{
		initialized = false;
		reservedA = 0;
		reservedB = 0;
		reservedC = 0;
		activeReqId = 0;
		callback = NULL;
		callbackArg = NULL;
		sceClibMemset(&lwMutex, 0, sizeof(lwMutex));
		sceClibMemset(&expireTick, 0, sizeof(expireTick));
		sceClibMemset(&targetNpId, 0, sizeof(targetNpId));
	}

	/* 0x810231d4 */
	__attribute__((noinline)) void ResetForInit()
	{
		initialized = false;
		reservedA = 0;
		reservedB = 0;
		reservedC = 0;
		activeReqId = 0;
		sceClibMemset(&expireTick, 0, sizeof(expireTick));
		callback = NULL;
		callbackArg = NULL;
		sceClibMemset(&lwMutex, 0, sizeof(lwMutex));
	}

	/* 0x81023202 */
	__attribute__((noinline)) int Clear()
	{
		sceClibMemset(&lwMutex, 0, sizeof(lwMutex));
		sceClibMemset(&expireTick, 0, sizeof(expireTick));
		initialized = false;
		reservedC = 0;
		activeReqId = 0;
		reservedA = 0;
		reservedB = 0;
		callback = NULL;
		callbackArg = NULL;
		return SCE_OK;
	}

	/* 0x81023230 */
	__attribute__((noinline)) int CreateMutex()
	{
		return sceKernelCreateLwMutex(&lwMutex, "SceNpJgaReqSysLwMutex",
					      0x2000u, 0, NULL);
	}

	/* 0x81023250 */
	__attribute__((noinline)) int DeleteMutex()
	{
		return sceKernelDeleteLwMutex(&lwMutex);
	}

	bool initialized;            /* +0 */
	int reservedA;               /* +4 */
	int reservedB;               /* +8 */
	int reservedC;               /* +12 */
	int activeReqId;             /* +16 */
	SceRtcTick expireTick;       /* +24 */
	SceNpId targetNpId;          /* +32 */
	uint32_t paddingAfterNpId;   /* +68 */
	SceKernelLwMutexWork lwMutex;/* +72 (32B) */
	JgaEventCallback callback;   /* +104 */
	void *callbackArg;           /* +108 */
};

typedef char JgaReqSysContextSize[sizeof(JgaReqSysContext) == 112 ? 1 : -1];

static JgaReqSysContext s_jgaCtx;

/* 0x81022f50: Raw IPC callback for incoming JGA response / error events */
static void OnJgaIpcEvent(const NpBasicJgaEvent *event)
{
	if (event == NULL)
		return;
	if (event->type == 2) {
		int reqId = event->requestId;
		const SceNpId *sender = static_cast<const SceNpId *>(event->peer);
		const void *data = event->data;
		SceSize dataSize = static_cast<SceSize>(event->dataSize);
		if (s_jgaCtx.activeReqId == reqId && data != NULL &&
		    dataSize == kJgaResponsePacketSize) {
			uint8_t localCopy[kJgaResponsePacketSize];
			sceClibMemset(localCopy, 0, sizeof(localCopy));
			sceClibMemcpy_safe(localCopy, data, sizeof(localCopy));

			int respType = 0;
			sceClibMemcpy_safe(&respType, localCopy, sizeof(respType));
			JgaEventCallback cb = s_jgaCtx.callback;
			void *cbArg = s_jgaCtx.callbackArg;
			if (respType >= 1 && respType <= 4) {
				const char *payload = (respType == 4)
					? reinterpret_cast<const char *>(localCopy + 4)
					: NULL;
				SceNpId senderCopy = *sender;
				cb(reqId, senderCopy, respType, payload, cbArg);
				s_jgaCtx.activeReqId = 0;
				sceClibMemset(&s_jgaCtx.expireTick, 0, sizeof(s_jgaCtx.expireTick));
				sceClibMemset(&s_jgaCtx.targetNpId, 0, sizeof(s_jgaCtx.targetNpId));
			}
		}
	} else if (event->type == 3) {
		int errCode = static_cast<int>(reinterpret_cast<intptr_t>(event->peer));
		if (errCode != kErrJgaNpCanceled) {
			int reqId = event->requestId;
			if (s_jgaCtx.activeReqId == reqId) {
				JgaEventCallback cb = s_jgaCtx.callback;
				void *cbArg = s_jgaCtx.callbackArg;
				int eventKind;
				const char *payload = NULL;
				if (errCode == kErrJgaNpNotFound || errCode == kErrJgaIpcBadRespType) {
					eventKind = 7;
				} else {
					eventKind = 6;
					payload = reinterpret_cast<const char *>(&errCode);
				}
				SceNpId targetCopy = s_jgaCtx.targetNpId;
				cb(reqId, targetCopy, eventKind, payload, cbArg);
				s_jgaCtx.activeReqId = 0;
				sceClibMemset(&s_jgaCtx.expireTick, 0, sizeof(s_jgaCtx.expireTick));
				sceClibMemset(&s_jgaCtx.targetNpId, 0, sizeof(s_jgaCtx.targetNpId));
			}
		}
	}
}

} /* anonymous namespace */

/* 0x81022b6c */
__attribute__((noinline))
int JgaSysPoll()
{
	if (!s_jgaCtx.initialized)
		return kErrJgaReqNotInit;
	npBasicJgaPoll();
	if (s_jgaCtx.activeReqId == 0)
		return SCE_OK;

	SceRtcTick now;
	int ret = sceRtcGetCurrentNetworkTick(&now);
	if (ret < 0)
		return ret;

	if (now.tick > s_jgaCtx.expireTick.tick) {
		int reqId = s_jgaCtx.activeReqId;
		SceNpId target = s_jgaCtx.targetNpId;
		s_jgaCtx.activeReqId = 0;
		sceClibMemset(&s_jgaCtx.expireTick, 0, sizeof(s_jgaCtx.expireTick));
		sceClibMemset(&s_jgaCtx.targetNpId, 0, sizeof(s_jgaCtx.targetNpId));
		if (s_jgaCtx.callback != NULL)
			s_jgaCtx.callback(reqId, target, 5, NULL, s_jgaCtx.callbackArg);
	}
	return SCE_OK;
}

/* 0x81022c9c */
__attribute__((noinline))
int JgaSysInit(JgaEventCallback callback, void *arg)
{
	if (s_jgaCtx.initialized)
		return kErrJgaReqAlreadyInit;
	if (callback == NULL)
		return kErrJgaReqBadParam;

	s_jgaCtx.ResetForInit();
	int ret = s_jgaCtx.CreateMutex();
	if (ret >= 0) {
		ret = npBasicJgaStart(OnJgaIpcEvent);
		if (ret >= 0) {
			s_jgaCtx.callback = callback;
			s_jgaCtx.callbackArg = arg;
			s_jgaCtx.initialized = true;
			return SCE_OK;
		}
		s_jgaCtx.DeleteMutex();
	}
	s_jgaCtx.Clear();
	return ret;
}

/* 0x81022d18 */
__attribute__((noinline))
int JgaSysSendRequest(int32_t *outReqId, SceNpId targetNpId)
{
	if (!s_jgaCtx.initialized)
		return kErrJgaReqNotInit;
	if (s_jgaCtx.activeReqId != 0)
		return kErrJgaReqBusy;
	if (outReqId == NULL)
		return kErrJgaReqBadParam;

	SceRtcTick tick;
	int ret = sceRtcGetCurrentNetworkTick(&tick);
	if (ret < 0)
		return ret;
	ret = sceRtcTickAddSeconds(&tick, &tick, kJgaTimeoutSeconds);
	if (ret < 0)
		return ret;

	SceNpId selfId;
	sceClibMemset(&selfId, 0, sizeof(selfId));
	ret = sceNpManagerGetNpId(&selfId);
	if (ret < 0)
		return ret;

	uint32_t reqPayload[4];
	sceClibMemset(reqPayload, 0, sizeof(reqPayload));
	sceClibMemcpy_safe(&reqPayload[2], &tick.tick, sizeof(tick.tick));

	int sentReqId = 0;
	ret = NpBasicJgaSendRequest(&selfId, &targetNpId, reqPayload,
				    sizeof(reqPayload), &sentReqId, kJgaTimeoutSeconds);
	if (ret < 0)
		return ret;

	s_jgaCtx.activeReqId = sentReqId;
	*outReqId = sentReqId;
	sceClibMemcpy_safe(&s_jgaCtx.targetNpId, &targetNpId, sizeof(s_jgaCtx.targetNpId));
	s_jgaCtx.expireTick = tick;
	return SCE_OK;
}

/* 0x81022e26 */
__attribute__((noinline))
int JgaSysAbortRequest(int32_t reqId)
{
	int cancelReqId = 0;
	if (!s_jgaCtx.initialized)
		return kErrJgaReqNotInit;
	if (reqId == 0 || reqId != s_jgaCtx.activeReqId)
		return kErrJgaReqBadParam;

	uint32_t cancelPayload[4];
	uint32_t packetBody[4];
	sceClibMemset(cancelPayload, 0, sizeof(cancelPayload));
	packetBody[2] = cancelPayload[2];
	packetBody[3] = cancelPayload[3];
	cancelPayload[0] = 1;
	packetBody[0] = 1;
	packetBody[1] = 0;

	SceNpId selfId;
	sceClibMemset(&selfId, 0, sizeof(selfId));
	int ret = sceNpManagerGetNpId(&selfId);
	if (ret >= 0) {
		ret = NpBasicJgaSendRequest(&selfId, &s_jgaCtx.targetNpId, packetBody,
					    sizeof(packetBody), &cancelReqId, 0);
		if (ret >= 0 && cancelReqId == 0)
			ret = kErrJgaReqInvalid;
	}
	s_jgaCtx.activeReqId = 0;
	sceClibMemset(&s_jgaCtx.expireTick, 0, sizeof(s_jgaCtx.expireTick));
	sceClibMemset(&s_jgaCtx.targetNpId, 0, sizeof(s_jgaCtx.targetNpId));
	return ret;
}

/* 0x81022f08 */
__attribute__((noinline))
int JgaSysTerm()
{
	if (!s_jgaCtx.initialized)
		return kErrJgaReqNotInit;
	npBasicJgaStop();
	s_jgaCtx.DeleteMutex();
	s_jgaCtx.Clear();
	return SCE_OK;
}

} /* namespace npp2 */
