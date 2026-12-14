/*
 * np_signaling_imps.c: signaling IMPS message envelope framing and raw message wrappers.
 */
#include "np_signaling_internal.h"

typedef struct NpSigRawReqPacket {
	SceInt32 kind;				/* +0x00: 1 or 2 */
	SceInt32 reserved;			/* +0x04: zero, as in the response and error packets */
	SceInt32 seqId;				/* +0x08 */
	SceInt32 errorCode;			/* +0x0C: zero; the error packet's slot */
	SceNpId toNpId;				/* +0x10..+0x33 */
	SceNpId fromNpId;			/* +0x34..+0x57 */
	SceSize payloadTotal;			/* +0x58: bodySize + 8 */
	SceInt32 msgType;			/* +0x5C */
	SceSize bodySize;			/* +0x60 */
	SceUInt8 body[408];			/* +0x64..+0x1FB */
	SceUInt8 pad[4];			/* +0x1FC..+0x1FF */
} NpSigRawReqPacket;

typedef struct NpSigRawRespPacket {
	SceInt32 kind;				/* +0x00: 3 */
	SceInt32 reserved;			/* +0x04 */
	SceInt32 seqId;				/* +0x08 */
	SceNpId toNpId;				/* +0x0C..+0x2F */
	SceNpId fromNpId;			/* +0x30..+0x53 */
	SceSize payloadTotal;			/* +0x54: bodySize + 8 */
	SceInt32 msgType;			/* +0x58 */
	SceSize bodySize;			/* +0x5C */
	SceUInt8 body[416];			/* +0x60..+0x1FF */
} NpSigRawRespPacket;

typedef struct NpSigRawErrPacket {
	SceInt32 kind;				/* +0x00: 4 */
	SceInt32 reserved;			/* +0x04 */
	SceInt32 seqId;				/* +0x08 */
	SceInt32 errorCode;			/* +0x0C */
	SceNpId toNpId;				/* +0x10..+0x33 */
	SceNpId fromNpId;			/* +0x34..+0x57 */
	SceUInt8 reservedTail[424];		/* +0x58..+0x1FF */
} NpSigRawErrPacket;

typedef struct NpSigRawRecvPacket {
	SceInt32 kind;				/* +0x00: 1/2=req, 3=resp, 4=err */
	SceInt32 seqId;				/* +0x04 */
	SceNpId toNpId;				/* +0x08..+0x2B (also errorCode at +0x08 for kind==4) */
	SceNpId fromNpId;			/* +0x2C..+0x4F */
	SceSize payloadTotal;			/* +0x50 */
	SceInt32 msgType;			/* +0x54 */
	SceSize bodySize;			/* +0x58 */
	SceUInt8 body[420];			/* +0x5C..+0x1FF */
} NpSigRawRecvPacket;

typedef void (*NpSigRawMsgHandler)(const NpSigRawRecvPacket *pkt);

static NpSigImpsCallback s_impsCallback;
static NpSigRawMsgHandler s_rawMsgCallback;

static void sigImpsDispatchRawMsg(const NpSigRawRecvPacket *pkt);
static int sigRawMsgStart(int type, SceSize maxSize, int queueCount, NpSigRawMsgHandler cb);
static int sigRawMsgStop(void);
static int sigRawMsgSendReq(const void *msg, SceSize size);
static int sigRawMsgSendResp(const NpSigRawRespPacket *msg, SceSize size);
static int sigRawMsgSendErr(const NpSigRawErrPacket *msg, SceSize size);
static int sigRawMsgReceive(void *buf, SceSize size, int *receivedOut);

int sigImpsInit(NpSigImpsCallback cb)
{
	int ret;

	if (cb == NULL)
		return NP_SIG_ERR_IMPS_INVALID_ARG;

	ret = sigRawMsgStart(1, 512, 32, sigImpsDispatchRawMsg);
	if (ret >= 0) {
		s_impsCallback = cb;
		return 0;
	}
	return ret;
}

int sigImpsTerm(void)
{
	s_impsCallback = NULL;
	return sigRawMsgStop();
}

int sigImpsSendRequest(const SceNpId *fromId, const SceNpId *toId, int msgType, const void *body,
		       SceSize bodySize, int *seqIdOut)
{
	NpSigRawReqPacket pkt;
	int kind;
	int ret;

	if (bodySize + 104u > sizeof(pkt))
		return NP_SIG_ERR_IMPS_MSG_TOO_LARGE;

	sceClibMemset(&pkt, 0, sizeof(pkt));
	switch (msgType) {
	case 1:
	case 2:
	case 3:
	case 7:
	case 8:
	case 9:
		kind = 2;
		break;
	case 5:
		kind = 1;
		break;
	default:
		return NP_SIG_ERR_IMPS_INVALID_TYPE;
	}

	pkt.kind = kind;
	sceClibMemcpy_safe(&pkt.fromNpId, fromId, sizeof(SceNpId));
	sceClibMemcpy_safe(&pkt.toNpId, toId, sizeof(SceNpId));
	pkt.msgType = msgType;
	pkt.bodySize = bodySize;
	pkt.payloadTotal = bodySize + 8u;
	if (body != NULL)
		sceClibMemcpy_safe(pkt.body, body, bodySize);

	ret = sigRawMsgSendReq(&pkt, bodySize + 104u);
	if (ret >= 0) {
		*seqIdOut = ret;
		ret = 0;
	}
	return ret;
}

int sigImpsSendResponse(int seqId, const SceNpId *fromId, const SceNpId *toId, int msgType,
			const void *body, SceSize bodySize)
{
	NpSigRawRespPacket pkt;
	int ret;

	if (bodySize + 104u > sizeof(pkt))
		return NP_SIG_ERR_IMPS_MSG_TOO_LARGE;

	sceClibMemset(&pkt, 0, sizeof(pkt));
	switch (msgType) {
	case 4:
	case 6:
		break;
	default:
		return NP_SIG_ERR_IMPS_INVALID_TYPE;
	}

	pkt.seqId = seqId;
	pkt.kind = 3;
	sceClibMemcpy_safe(&pkt.fromNpId, fromId, sizeof(SceNpId));
	sceClibMemcpy_safe(&pkt.toNpId, toId, sizeof(SceNpId));
	pkt.msgType = msgType;
	pkt.bodySize = bodySize;
	pkt.payloadTotal = bodySize + 8u;
	if (body != NULL)
		sceClibMemcpy_safe(pkt.body, body, bodySize);

	ret = sigRawMsgSendResp(&pkt, bodySize + 104u);
	if (ret >= 0)
		ret = 0;
	return ret;
}

int sigImpsSendError(int seqId, const SceNpId *fromId, const SceNpId *toId, int errorCode)
{
	NpSigRawErrPacket pkt;
	int ret;

	sceClibMemset(&pkt, 0, sizeof(pkt));
	pkt.seqId = seqId;
	pkt.errorCode = errorCode;
	pkt.kind = 4;
	sceClibMemcpy_safe(&pkt.fromNpId, fromId, sizeof(SceNpId));
	sceClibMemcpy_safe(&pkt.toNpId, toId, sizeof(SceNpId));

	ret = sigRawMsgSendErr(&pkt, 96u);
	if (ret >= 0)
		ret = 0;
	return ret;
}

int sigImpsPoll(void)
{
	NpSigRawRecvPacket pkt;
	NpSigImpsEvent ev;
	int received = 0;
	int ret;

	sceClibMemset(&pkt, 0, sizeof(pkt));
	ret = sigRawMsgReceive(&pkt, sizeof(pkt), &received);
	if (ret < 0)
		return ret;

	if (received != 0) {
		switch (pkt.kind) {
		case 1:
		case 2:
			ev.kind = 1;
			ev.data.seqId = pkt.seqId;
			ev.data.from = &pkt.fromNpId;
			ev.data.to = &pkt.toNpId;
			ev.data.msgType = pkt.msgType;
			ev.data.body = pkt.body;
			ev.data.bodySize = pkt.bodySize;
			s_impsCallback(&ev);
			break;
		case 3:
			ev.kind = 2;
			ev.data.seqId = pkt.seqId;
			ev.data.from = &pkt.fromNpId;
			ev.data.to = &pkt.toNpId;
			ev.data.msgType = pkt.msgType;
			ev.data.body = pkt.body;
			ev.data.bodySize = pkt.bodySize;
			s_impsCallback(&ev);
			break;
		case 4:
			ev.kind = 3;
			ev.data.seqId = pkt.seqId;
			ev.data.from = (void *)(SceUIntPtr)(*(const SceInt32 *)&pkt.toNpId);
			s_impsCallback(&ev);
			break;
		default:
			break;
		}
	}
	return 0;
}

static void sigImpsDispatchRawMsg(const NpSigRawRecvPacket *pkt)
{
	NpSigImpsEvent ev;

	switch (pkt->kind) {
	case 1:
	case 2:
		ev.kind = 1;
		ev.data.seqId = pkt->seqId;
		ev.data.from = (void *)&pkt->fromNpId;
		ev.data.to = (void *)&pkt->toNpId;
		ev.data.msgType = pkt->msgType;
		ev.data.body = (void *)pkt->body;
		ev.data.bodySize = pkt->bodySize;
		s_impsCallback(&ev);
		break;
	case 3:
		ev.kind = 2;
		ev.data.seqId = pkt->seqId;
		ev.data.from = (void *)&pkt->fromNpId;
		ev.data.to = (void *)&pkt->toNpId;
		ev.data.msgType = pkt->msgType;
		ev.data.body = (void *)pkt->body;
		ev.data.bodySize = pkt->bodySize;
		s_impsCallback(&ev);
		break;
	case 4:
		ev.kind = 3;
		ev.data.seqId = pkt->seqId;
		ev.data.from = (void *)(SceUIntPtr)(*(const SceInt32 *)&pkt->toNpId);
		s_impsCallback(&ev);
		break;
	default:
		break;
	}
}

static int sigRawMsgStart(int type, SceSize maxSize, int queueCount, NpSigRawMsgHandler cb)
{
	int ret;

	if (cb == NULL)
		return NP_IMPS_RAW_ERR_INVALID_ARG;
	ret = sigRawMsgClientCreate(type, maxSize, queueCount);
	if (ret < 0)
		return ret;
	s_rawMsgCallback = cb;
	return 0;
}

static int sigRawMsgStop(void)
{
	s_rawMsgCallback = NULL;
	return sigRawMsgClientDestroy();
}

static int sigRawMsgSendReq(const void *msg, SceSize size)
{
	if (msg == NULL)
		return NP_IMPS_RAW_ERR_INVALID_ARG;
	int kind = *(const SceInt32 *)msg;
	if (kind != 2 && kind != 1)
		return NP_IMPS_RAW_ERR_INVALID_MSG;
	return sigRawMsgClientSend(sigRawMsgClientGet(), msg, size);
}

static int sigRawMsgSendResp(const NpSigRawRespPacket *msg, SceSize size)
{
	if (msg == NULL)
		return NP_IMPS_RAW_ERR_INVALID_ARG;
	if (msg->kind != 3)
		return NP_IMPS_RAW_ERR_INVALID_MSG;
	if (msg->seqId == 0)
		return NP_IMPS_RAW_ERR_NO_SEQ;
	return sigRawMsgClientSend(sigRawMsgClientGet(), msg, size);
}

static int sigRawMsgSendErr(const NpSigRawErrPacket *msg, SceSize size)
{
	if (msg == NULL)
		return NP_IMPS_RAW_ERR_INVALID_ARG;
	if (msg->kind != 4)
		return NP_IMPS_RAW_ERR_INVALID_MSG;
	if (msg->seqId == 0)
		return NP_IMPS_RAW_ERR_NO_SEQ;
	return sigRawMsgClientSend(sigRawMsgClientGet(), msg, size);
}

static int sigRawMsgReceive(void *buf, SceSize size, int *receivedOut)
{
	int ret = sigRawMsgClientReceive(sigRawMsgClientGet(), buf, size, receivedOut);
	if (ret >= 0 || ret == NP_IPMI_ERR_NO_MSG)
		return 0;
	return ret;
}
