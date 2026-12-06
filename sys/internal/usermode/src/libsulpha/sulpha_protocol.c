/*
 * SceSulpha protocol: the send/receive state machine over the DECI4P socket, and the messages
 * the server writes to the host.
 */

#include "sulpha_internal.h"

static const SulphaProtoStep g_stepSendResp = {
	sulphaProtoSendBuf,
	sulphaProtoResetRecvHeader,
};

static const SulphaProtoStep g_stepDrainQueue = {
	sulphaProtoDrainQueue,
	sulphaProtoCheckTxReady,
};

static const SulphaProtoStep g_stepRecvHeader = {
	sulphaProtoRecvBuf,
	sulphaProtoParseHeader,
};

static const SulphaProtoStep g_stepFlushTx = {
	sulphaProtoFlushTx,
	sulphaProtoFinishTx,
};

static const SulphaProtoStep g_stepRecvBody = {
	sulphaProtoRecvBuf,
	sulphaProtoHandleMessage,
};

const SulphaProtoStep *sulphaProtoCheckTxReady(SulphaProtocol *proto)
{
	if (proto->txBuf == NULL)
		return NULL;
	if (proto->txRemaining != 0)
		return &g_stepFlushTx;
	return NULL;
}

const SulphaProtoStep *sulphaProtoFinishTx(SulphaProtocol *proto)
{
	if (proto->txBuf != NULL) {
		proto->txBuf = NULL;
		proto->txOffset = 0;
	}
	return (proto->state == SULPHA_PROTO_ERROR) ? NULL : &g_stepDrainQueue;
}

const SulphaProtoStep *sulphaProtoResetRecvHeader(SulphaProtocol *proto)
{
	proto->rxOffset = 0;
	proto->rxRemaining = 4;
	sulphaBerResetStream(&proto->rxStream);
	return (proto->state == SULPHA_PROTO_ERROR) ? NULL : &g_stepRecvHeader;
}

inline SceUInt32 sulphaProtoSetState(SulphaProtocol *proto, SceUInt32 newState)
{
	SceUInt32 cur = proto->state;

	if (cur == newState)
		return cur;

	switch (cur) {
	case SULPHA_PROTO_STOPPING:
		if (newState != 0 && newState != SULPHA_PROTO_STOPPED)
			return cur;
		break;
	case SULPHA_PROTO_STOPPED:
		if (newState > SULPHA_PROTO_IDLE)
			return cur;
		break;
	default:
		break;
	}

	proto->state = newState;
	return newState;
}

SulphaQueueNode *sulphaQueuePopA(SulphaQueue *queue)
{
	return sulphaQueuePopInternal(queue, sulphaQueuePopA);
}

SulphaQueueNode *sulphaQueuePopB(SulphaQueue *queue)
{
	return sulphaQueuePopInternal(queue, sulphaQueuePopB);
}

const SulphaProtoStep *sulphaProtoParseHeader(SulphaProtocol *proto)
{
	SceUInt16 len = sulphaBerGetPayloadLength(&proto->rxStream);
	proto->rxRemaining = len;

	if ((SceUInt32)(len - 1U) > 0xFFFDU)
		sulphaProtoSetState(proto, SULPHA_PROTO_ERROR);

	switch (proto->state) {
	case SULPHA_PROTO_CONNECTED:
	case SULPHA_PROTO_HELLO:
	case SULPHA_PROTO_STREAMING:
	case SULPHA_PROTO_STOPPING:
		return (len != 0) ? &g_stepRecvBody : NULL;
	default:
		return NULL;
	}
}

bool sulphaProtoFlushTx(SulphaProtocol *proto)
{
	SceInt32 res = 0;

	if (proto->fileCapture != NULL) {
		res = sulphaFileCaptureWrite(proto->fileCapture, proto->txBuf + proto->txOffset, proto->txRemaining);
		proto->txOffset = 0;
		proto->txRemaining = 0;
	} else {
		SceInt32 sent = 0;
		if (proto->txRemaining != 0) {
			if (sulphaSocketIsOpen(&proto->socket)) {
				sent = sulphaSocketSend(&proto->socket, proto->txBuf + proto->txOffset, proto->txRemaining);
				if (sent <= 0) {
					if (sent == 0) {
						sulphaProtoSetState(proto, SULPHA_PROTO_CLOSING);
						res = SULPHA_ERROR_IO;
					} else {
						SceInt32 err = sulphaSocketGetError(&proto->socket);
						if (err == 1 || (err == 0 && sent == -1)) {
							sent = 0;
							res = 0;
						} else {
							sent = 0;
							sulphaProtoSetState(proto, SULPHA_PROTO_ERROR);
							res = SULPHA_ERROR_TRANSPORT;
						}
					}
				}
			} else {
				sulphaProtoSetState(proto, SULPHA_PROTO_CLOSING);
				res = SCE_SULPHA_ERROR_INVALID_POINTER;
			}
		}
		proto->txOffset += (SceUInt32)sent;
		proto->txRemaining -= (SceUInt32)sent;
	}

	return res < 0 || proto->state == SULPHA_PROTO_ERROR || proto->txRemaining == 0;
}

bool sulphaProtoSendBuf(SulphaProtocol *proto)
{
	SceUInt8 *buf = sulphaBerGetBuffer(&proto->rxStream);

	if (proto->rxRemaining != 0) {
		if (!sulphaSocketIsOpen(&proto->socket)) {
			sulphaProtoSetState(proto, SULPHA_PROTO_CLOSING);
			return true;
		}

		SceInt32 sent = sulphaSocketSend(&proto->socket, buf + proto->rxOffset, proto->rxRemaining);
		if (sent <= 0) {
			if (sent == 0) {
				sulphaProtoSetState(proto, SULPHA_PROTO_CLOSING);
				return true;
			}
			SceInt32 err = sulphaSocketGetError(&proto->socket);
			if (err != 1 && !(err == 0 && sent == -1)) {
				sulphaProtoSetState(proto, SULPHA_PROTO_ERROR);
				return true;
			}
			sent = 0;
		}
		proto->rxOffset += (SceUInt32)sent;
		proto->rxRemaining -= (SceUInt32)sent;
	}

	return proto->state == SULPHA_PROTO_ERROR || proto->rxRemaining == 0;
}

bool sulphaProtoRecvBuf(SulphaProtocol *proto)
{
	SceUInt8 *buf = sulphaBerGetBuffer(&proto->rxStream);
	SceInt32 recvd = 0;

	if (proto->rxRemaining != 0) {
		if (!sulphaSocketIsOpen(&proto->socket)) {
			sulphaProtoSetState(proto, SULPHA_PROTO_CLOSING);
			return true;
		}

		recvd = sulphaSocketRecv(&proto->socket, buf + proto->rxOffset, (SceInt32)proto->rxRemaining);
		if (recvd <= 0) {
			if (recvd == 0) {
				sulphaProtoSetState(proto, SULPHA_PROTO_CLOSING);
				return true;
			}
			SceInt32 err = sulphaSocketGetError(&proto->socket);
			if (err != 1 && !(err == 0 && recvd == -1)) {
				sulphaProtoSetState(proto, SULPHA_PROTO_ERROR);
				return true;
			}
			recvd = 0;
		}
	}

	proto->rxOffset += (SceUInt32)recvd;
	proto->rxRemaining -= (SceUInt32)recvd;
	return proto->state == SULPHA_PROTO_ERROR || proto->rxRemaining == 0;
}

bool sulphaProtoDrainQueue(SulphaProtocol *proto)
{
	SulphaServer *server = proto->server;
	SceUInt32 total = proto->txOffset;
	SceUInt8 *dst = sulphaBerGetBuffer(&proto->txStream) + total;
	SulphaEvent *ev = proto->pendingEvent;

	if (ev == NULL) {
		ev = (SulphaEvent *)sulphaQueuePopA(&server->eventQueue);
		proto->pendingEvent = ev;
	}

	while (ev != NULL && total + ev->dataSize <= SULPHA_STREAM_BUF_SIZE) {
		sulphaMemcpy(dst, ev->payload, ev->dataSize);
		dst += ev->dataSize;
		total += ev->dataSize;

		if (ev->agent != NULL)
			sulphaAgentEventDelete(ev->agent, ev, true);
		else
			sulphaServerFreeBookmark(server, ev);

		ev = (SulphaEvent *)sulphaQueuePopA(&server->eventQueue);
		proto->pendingEvent = ev;
	}

	if (proto->txMaxBatch < total)
		proto->txMaxBatch = total;

	proto->txBuf = sulphaBerGetBuffer(&proto->txStream);
	proto->txOffset = 0;
	proto->txRemaining = total;

	if (proto->state == SULPHA_PROTO_ERROR)
		return false;
	return proto->txBuf != NULL && total != 0;
}

void sulphaProtoInit(SulphaProtocol *proto, SulphaServer *server, SulphaAllocator *alloc)
{
	proto->state = SULPHA_PROTO_IDLE;
	proto->server = server;
	proto->rxStep = NULL;
	proto->txStep = NULL;
	proto->pendingEvent = NULL;
	proto->txOffset = 0;
	proto->txRemaining = 0;
	proto->txBuf = NULL;
	proto->txMaxBatch = 0;
	proto->fileCapture = NULL;

	sulphaSocketInit(&proto->socket);
	sulphaBerAllocStream(&proto->rxStream, alloc, SULPHA_STREAM_BUF_SIZE);
	sulphaBerAllocStream(&proto->txStream, alloc, SULPHA_STREAM_BUF_SIZE);
}

void sulphaProtoCloseSocket(SulphaProtocol *proto)
{
	sulphaSocketShutdown(&proto->socket);
	sulphaProtoSetState(proto, SULPHA_PROTO_CLOSING);
}

void sulphaProtoReset(SulphaProtocol *proto, SceBool flush)
{
	if (flush && proto->state == SULPHA_PROTO_STREAMING) {
		const SulphaProtoStep *step = proto->txStep;
		proto->state = SULPHA_PROTO_CLOSING;
		while (step != NULL) {
			if (!step->run(proto))
				break;
			step = proto->txStep->next(proto);
			proto->txStep = step;
		}
	}

	proto->rxStep = NULL;
	proto->txStep = NULL;
	proto->txOffset = 0;
	proto->txRemaining = 0;
	proto->txBuf = NULL;
	proto->txMaxBatch = 0;

	if (proto->state != SULPHA_PROTO_IDLE && proto->state != SULPHA_PROTO_STOPPING)
		proto->state = SULPHA_PROTO_IDLE;
}

SceInt32 sulphaProtoUpdate(SulphaProtocol *proto)
{
	const SulphaProtoStep *step = proto->rxStep;
	SceBool progress = true;

	while (step != NULL && progress) {
		progress = step->run(proto);
		step = proto->rxStep;
		if (progress) {
			step = step->next(proto);
			proto->rxStep = step;
		}
	}

	if (proto->state == SULPHA_PROTO_STREAMING) {
		step = proto->txStep;
		progress = true;
		while (step != NULL && progress) {
			progress = step->run(proto);
			step = proto->txStep;
			if (progress) {
				step = step->next(proto);
				proto->txStep = step;
			}
		}
	}

	if (proto->state <= SULPHA_PROTO_STREAMING)
		return 0;

	proto->rxStep = NULL;
	proto->txStep = NULL;
	return SCE_SULPHA_ERROR_CONNECTION;
}

SceInt32 sulphaProtoAccept(SulphaProtocol *proto, SulphaListener *listener)
{
	SceInt32 res = sulphaListenerAccept(listener, &proto->socket);
	if (res < 0)
		return res;

	sulphaSocketSetNonBlocking(&proto->socket, 0);
	sulphaProtoSetState(proto, SULPHA_PROTO_CONNECTED);
	proto->txStep = &g_stepDrainQueue;
	proto->rxStep = &g_stepSendResp;
	proto->rxOffset = 0;
	proto->rxRemaining = 4;
	sulphaBerResetStream(&proto->rxStream);
	proto->rxStep = (proto->state == SULPHA_PROTO_ERROR) ? NULL : &g_stepRecvHeader;
	return sulphaProtoUpdate(proto);
}

SceInt32 sulphaProtoStartFileCapture(SulphaProtocol *proto, SulphaFileCapture *fc,
				     const SceUInt8 *agentIds, SceUInt8 agentCount)
{
	SulphaBerStream *tx = &proto->txStream;
	SulphaBerStream *writer = NULL;
	SulphaBerMarker marker;
	SceUInt8 msgType;

	for (SceUInt32 i = 0; i < agentCount; i++) {
		sulphaBerResetStream(tx);
		sulphaBerGetWriter(tx, &writer);
		sulphaBerSetHeader(tx, 2, agentIds[i]);
		sulphaBerBeginContainer(writer, 3, 64, &marker);
		sulphaBerWriteTaggedUInt8(writer, 2, 0);
		sulphaBerWriteTaggedUInt8(writer, 3, 1);
		sulphaBerEndContainer(writer, &marker);
		sulphaBerFinalize(tx);
		sulphaBerBeginRead(tx, &msgType);
		sulphaServerDispatchMessage(proto->server, tx, msgType);
		sulphaBerFinalize(tx);
		sulphaFileCaptureWrite(fc, sulphaBerGetBuffer(tx), (SceUInt32)sulphaBerGetPayloadLength(tx) + 4U);
	}

	sulphaProtoSetState(proto, SULPHA_PROTO_STREAMING);

	for (SceUInt32 i = 0; i < agentCount; i++) {
		sulphaBerSetAgentId(tx, agentIds[i]);
		sulphaServerDispatchMessage(proto->server, tx, 11);
		sulphaBerFinalize(tx);
		sulphaFileCaptureWrite(fc, sulphaBerGetBuffer(tx), (SceUInt32)sulphaBerGetPayloadLength(tx) + 4U);
	}

	proto->fileCapture = fc;
	proto->txStep = &g_stepDrainQueue;
	return sulphaProtoUpdate(proto);
}

bool sulphaWriteMsgHeader(SulphaBerStream *stream, SulphaServer *server,
			     SceUInt32 errCode, const char *errMsg, SceUInt64 *outTimestamp)
{
	SulphaBerMarker marker;
	const char *msg = errMsg;
	SceSize msgLen = 0;

	if (msg == NULL)
		msg = sulphaProtocolErrorString(errCode);
	if (msg != NULL)
		msgLen = sulphaStrlen(msg);

	if (!sulphaBerBeginContainer(stream, 0, 64, &marker))
		return false;

	SceUInt64 ts = sulphaTimerGetTimestamp(&server->timer);
	bool ok = sulphaBerWriteTaggedUInt64(stream, 0, ts);
	if (ok && errCode != 0)
		ok = sulphaBerWriteTaggedInt32(stream, 1, (SceInt32)errCode);
	if (!ok)
		return false;

	if (msgLen != 0 && errMsg != NULL) {
		if (!sulphaBerWriteRaw(stream, 12, msg, msgLen))
			return false;
	}

	ok = sulphaBerEndContainer(stream, &marker);
	if (ok && outTimestamp != NULL)
		*outTimestamp = ts;
	return ok;
}

bool sulphaWriteSimpleResponse(SulphaBerStream *stream, SulphaServer *server,
				  SceUInt32 errCode, SceUInt8 respTag)
{
	SulphaBerMarker marker;
	const char *errStr = sulphaProtocolErrorString(errCode);
	if (errStr != NULL)
		sulphaStrlen(errStr);

	if (!sulphaBerBeginContainer(stream, 0, 64, &marker))
		return false;

	SceUInt64 ts = sulphaTimerGetTimestamp(&server->timer);
	SceBool ok = sulphaBerWriteTaggedUInt64(stream, 0, ts);
	if (ok && errCode != 0)
		ok = sulphaBerWriteTaggedInt32(stream, 1, (SceInt32)errCode);
	if (!ok)
		return false;

	if (!sulphaBerEndContainer(stream, &marker))
		return false;
	if (!sulphaBerBeginContainer(stream, respTag, 64, &marker))
		return false;
	if (!sulphaBerEndContainer(stream, &marker))
		return false;

	return stream->state != SULPHA_BER_OVERFLOW && stream->state != SULPHA_BER_ERROR;
}

const SulphaProtoStep *sulphaProtoHandleMessage(SulphaProtocol *proto)
{
	SulphaBerStream *rx = &proto->rxStream;
	SceUInt8 msgType = 0;
	SceUInt8 agentId = sulphaBerGetAgentId(rx);
	SceInt32 dispatchRes = SULPHA_ERROR_INTERNAL;

	sulphaBerBeginRead(rx, &msgType);
	if (agentId != 0)
		dispatchRes = sulphaServerDispatchMessage(proto->server, rx, msgType);

	switch (msgType) {
	case 1: {
		if (proto->state != SULPHA_PROTO_CONNECTED)
			break;

		proto->state = SULPHA_PROTO_HELLO;
		const SceUInt8 *magicPtr = NULL;
		SceUInt32 magicLen = 0;
		SceUInt8 seqNum = 0;
		SceUInt8 protoVer = 1;
		SulphaBerReader *reader = NULL;
		SulphaBerStream *writer = NULL;
		SulphaBerMarker respMarker, verMarker;
		SceUInt8 agentIds[SULPHA_MAX_AGENTS];

		sulphaBerGetReader(rx, &reader);
		for (;;) {
			SceBool gotMagic = sulphaBerReadBytes(reader, 1, &magicPtr, &magicLen);
			SceBool gotSeq = sulphaBerReadUInt8(reader, 2, &seqNum);
			SceBool gotVer = sulphaBerReadUInt8(reader, 3, &protoVer);
			if (!gotMagic && !gotSeq && !gotVer)
				break;
			if (reader->state == SULPHA_BER_EOF ||
			    reader->pos >= reader->end ||
			    reader->state == SULPHA_BER_ERROR)
				break;
		}

		if (magicPtr == NULL || magicLen != 4 ||
		    magicPtr[0] != 'H' || magicPtr[1] != 'E' ||
		    magicPtr[2] != 'L' || magicPtr[3] != 'O' ||
		    protoVer != 1)
			return NULL;

		sulphaBerResetStream(rx);
		sulphaBerGetWriter(rx, &writer);
		if (!sulphaWriteMsgHeader(writer, proto->server, 0, NULL, NULL) ||
		    !sulphaBerBeginContainer(writer, 2, 64, &respMarker))
			return NULL;

		SceUInt32 count = sulphaServerGetActiveAgentIds(proto->server, agentIds, sizeof(agentIds));
		sulphaBerWriteTaggedUInt8(writer, 2, seqNum);
		sulphaBerWriteTaggedUInt8(writer, 3, 1);
		if (sulphaBerBeginContainer(writer, 4, 128, &verMarker)) {
			sulphaBerWriteUInt16(writer, 1);
			sulphaBerWriteUInt16(writer, 0);
			sulphaBerWriteUInt32(writer, 1);
			sulphaBerEndContainer(writer, &verMarker);
		}
		sulphaBerWriteRaw(writer, 4, agentIds, count);
		sulphaBerEndContainer(writer, &respMarker);
		dispatchRes = 0;
		break;
	}

	case 7: {
		if (proto->state != SULPHA_PROTO_HELLO)
			break;

		proto->state = SULPHA_PROTO_STREAMING;
		sulphaBerResetBuffer(rx, rx->buffer, rx->capacity);
		sulphaWriteSimpleResponse(rx, proto->server, 0, 8);
		if (proto->server->notifyCallback != NULL)
			proto->server->notifyCallback(NULL);
		dispatchRes = 0;
		break;
	}

	case 15:
		if (proto->state != SULPHA_PROTO_STOPPING)
			sulphaProtoSetState(proto, SULPHA_PROTO_STOPPING);
		break;

	case 19:
		proto->state = SULPHA_PROTO_STOPPED;
		break;

	default:
		break;
	}

	if (dispatchRes < 0)
		return NULL;

	proto->rxOffset = 0;
	proto->rxRemaining = sulphaBerFinalize(rx);
	return (proto->state == SULPHA_PROTO_ERROR) ? NULL : &g_stepSendResp;
}

bool sulphaWriteBookmarkMsg(SulphaBerStream *stream, SulphaServer *server,
			       const SceSulphaUTF8 *name, SceInt32 id)
{
	SulphaBerMarker marker;
	SceSize nameLen = 0;

	if (name != NULL)
		nameLen = (sulphaStrlen((const char *)name) > 100) ? 100 : sulphaStrlen((const char *)name);

	const char *errStr = sulphaProtocolErrorString(0);
	if (errStr != NULL)
		sulphaStrlen(errStr);

	if (!sulphaBerBeginContainer(stream, 0, 64, &marker))
		return false;
	if (!sulphaBerWriteTaggedUInt64(stream, 0, sulphaTimerGetTimestamp(&server->timer)) ||
	    !sulphaBerEndContainer(stream, &marker))
		return false;

	bool ok = sulphaBerBeginContainer(stream, 26, 64, &marker);
	if (ok && nameLen != 0)
		ok = sulphaBerWriteRaw(stream, 12, name, nameLen);
	if (ok && id >= 0)
		ok = sulphaBerWriteTaggedInt32(stream, 10, id);
	if (!ok || !sulphaBerEndContainer(stream, &marker))
		return false;

	return stream->state != SULPHA_BER_OVERFLOW && stream->state != SULPHA_BER_ERROR;
}
