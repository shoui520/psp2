/*
 * np_websocket_api.cpp: SceNpWebSocket public entry points and connection lifecycle
 * (3.650.011-CEX: 0x813FA7F8..0x813FB316, compiled at -O0).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include "np_websocket_internal.h"

/* 0x813FA7F8 */
int npWebSocketCreate(const NpWebSocketCreateParam *param, NpWebSocketConnection **outConn)
{
	int ret = 0;
	ret = npWsCreateConnection(param, outConn);
	if (ret < 0)
		return ret;
	return ret;
}

/* 0x813FA820 */
int npWebSocketDestroy(NpWebSocketConnection *conn)
{
	int ret = 0;
	ret = npWsDestroyConnection(conn);
	if (ret < 0)
		return ret;
	return ret;
}

/* 0x813FA844 */
int npWebSocketAddHeader(NpWebSocketConnection *conn, const char *name, SceSize nameLen,
			 const char *value, SceSize valueLen)
{
	int ret = 0;
	NpWebSocketConnection *acquired = NULL;

	ret = npWsAcquireConnection(conn, &acquired);
	if (ret >= 0) {
		if (name != NULL && value != NULL && nameLen != 0 && valueLen != 0)
			ret = npWsAddHeader(acquired, name, nameLen, value, valueLen);
		else
			ret = NP_WS_ERROR_INVALID_ARGUMENT;
	}
	if (acquired != NULL) {
		npWsReleaseConnection(acquired);
		acquired = NULL;
	}
	return ret;
}

/* 0x813FA8EA */
int npWebSocketResetHeaders(NpWebSocketConnection *conn)
{
	int ret = 0;
	ret = npWsResetHeaders(conn);
	return ret;
}

/* 0x813FA906 */
int npWebSocketGetResponseHeader(NpWebSocketConnection *conn, const char *name,
				 const char **outValue, SceSize *outValueLen)
{
	int ret = 0;
	NpWebSocketConnection *acquired = NULL;

	ret = npWsAcquireConnection(conn, &acquired);
	if (ret >= 0) {
		if (acquired->core != NULL)
			ret = acquired->core->Open(conn,
						   static_cast<int>(reinterpret_cast<uintptr_t>(name)),
						   static_cast<int>(reinterpret_cast<uintptr_t>(outValue)),
						   static_cast<int>(reinterpret_cast<uintptr_t>(outValueLen)));
		else
			ret = NP_WS_ERROR_NOT_INITIALIZED;
	}
	if (acquired != NULL) {
		npWsReleaseConnection(acquired);
		acquired = NULL;
	}
	return ret;
}

/* 0x813FA99C */
int npWebSocketOpen(NpWebSocketConnection *conn)
{
	int ret = 0;
	NpWebSocketConnection *acquired = NULL;

	ret = npWsAcquireConnection(conn, &acquired);
	if (ret >= 0) {
		if (acquired->core != NULL)
			ret = acquired->core->Close();
		else
			ret = NP_WS_ERROR_NOT_INITIALIZED;
	}
	if (acquired != NULL) {
		npWsReleaseConnection(acquired);
		acquired = NULL;
	}
	return ret;
}

/* 0x813FAA1C */
int npWebSocketSend(NpWebSocketConnection *conn, const void *data, SceSize size)
{
	int ret = 0;
	NpWebSocketConnection *acquired = NULL;
	WsTextMessage *frame = NULL;

	ret = npWsAcquireConnection(conn, &acquired);
	if (ret >= 0) {
		if (acquired->core != NULL) {
			WsTextMessage *created = NULL;
			void *raw = SceNpCommonPs4_0C922423(sizeof(WsTextMessage),
							    &acquired->allocator);
			if (raw != NULL)
				created = new (raw) WsTextMessage(conn);
			frame = created;
			if (frame != NULL) {
				ret = frame->SetText(static_cast<const char *>(data), size);
				if (ret >= 0)
					ret = acquired->core->Send(frame);
			} else {
				ret = NP_WS_ERROR_OUT_OF_MEMORY;
			}
		} else {
			ret = NP_WS_ERROR_NOT_INITIALIZED;
		}
	}
	if (frame != NULL)
		delete frame;
	if (acquired != NULL) {
		npWsReleaseConnection(acquired);
		acquired = NULL;
	}
	return ret;
}

/* 0x813FAB0A */
int npWebSocketSendClose(NpWebSocketConnection *conn)
{
	int ret = 0;
	NpWebSocketConnection *acquired = NULL;
	WsPingMessage *frame = NULL;

	ret = npWsAcquireConnection(conn, &acquired);
	if (ret >= 0) {
		if (acquired->core != NULL) {
			WsPingMessage *created = NULL;
			void *raw = SceNpCommonPs4_0C922423(sizeof(WsPingMessage),
							    &acquired->allocator);
			if (raw != NULL)
				created = new (raw) WsPingMessage(conn);
			frame = created;
			if (frame != NULL) {
				ret = frame->SetData(NULL, 0);
				if (ret >= 0)
					ret = acquired->core->SendClose(frame);
			} else {
				ret = NP_WS_ERROR_OUT_OF_MEMORY;
			}
		} else {
			ret = NP_WS_ERROR_NOT_INITIALIZED;
		}
	}
	if (frame != NULL)
		delete frame;
	if (acquired != NULL) {
		npWsReleaseConnection(acquired);
		acquired = NULL;
	}
	return ret;
}

/* 0x813FABF8 */
int npWebSocketReceive(NpWebSocketConnection *conn, int *outOpcode, void *buf,
		       SceSize bufSize, SceSize *outLen)
{
	int ret = 0;
	NpWebSocketConnection *acquired = NULL;

	ret = npWsAcquireConnection(conn, &acquired);
	if (ret >= 0) {
		if (acquired->core != NULL) {
			if (outOpcode != NULL && buf != NULL && bufSize != 0 && outLen != NULL) {
				*outLen = 0;
				acquired->recvDone = 0;
				acquired->recvBuf = buf;
				acquired->recvBufSize = bufSize;
				acquired->recvOutLen = outLen;
				acquired->recvOpcodePtr = outOpcode;
				ret = acquired->core->Receive(*outOpcode, buf, bufSize, outLen);
			} else {
				ret = NP_WS_ERROR_INVALID_ARGUMENT;
			}
		} else {
			ret = NP_WS_ERROR_NOT_INITIALIZED;
		}
	}
	if (acquired != NULL) {
		npWsReleaseConnection(acquired);
		acquired = NULL;
	}
	return ret;
}

/* 0x813FACF0 */
int npWsCreateConnection(const NpWebSocketCreateParam *param, NpWebSocketConnection **outConn)
{
	int ret = 0;
	NpWebSocketConnection *conn = NULL;
	WsNetImplBase *netImpl = NULL;

	if (param == NULL || outConn == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	*outConn = NULL;
	if (param->allocator.alloc == NULL || param->allocator.free == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	if (param->host == NULL || param->path == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;

	NpWsAllocator *alloc = const_cast<NpWsAllocator *>(&param->allocator);
	conn = static_cast<NpWebSocketConnection *>(
		SceNpCommonPs4_AA980113(alloc, sizeof(NpWebSocketConnection)));
	if (conn == NULL)
		return NP_WS_ERROR_OUT_OF_MEMORY;

	sceClibMemset(conn, 0, sizeof(NpWebSocketConnection));
	sceClibMemcpy_safe(&conn->param, param, sizeof(NpWebSocketCreateParam));
	sceClibStrncpy(conn->host, param->host, NP_WS_HOST_LEN);
	sceClibStrncpy(conn->path, param->path, NP_WS_PATH_LEN);
	if (param->origin != NULL)
		sceClibStrncpy(conn->origin, param->origin, NP_WS_ORIGIN_LEN);
	if (param->protocol != NULL)
		sceClibStrncpy(conn->protocol, param->protocol, NP_WS_PROTOCOL_LEN);

	conn->allocator = param->allocator;

	do {
		void *rawMutex = SceNpCommonPs4_0C922423(sizeof(NpWsMutex), &conn->allocator);
		NpWsMutex *mutex = NULL;
		if (rawMutex != NULL)
			mutex = SceNpCommonPs4_4266D870(static_cast<NpWsMutex *>(rawMutex));
		conn->mutex = mutex;
		if (conn->mutex == NULL) {
			ret = NP_WS_ERROR_OUT_OF_MEMORY;
			break;
		}

		ret = SceNpCommonPs4_8AA7E995(conn->mutex, "SceNpWebSocketConnection", 0);
		if (ret < 0)
			break;

		{
			void *rawCore = SceNpCommonPs4_0C922423(sizeof(WsCore), &conn->allocator);
			WsCore *core = NULL;
			if (rawCore != NULL)
				core = new (rawCore) WsCore(&conn->allocator);
			conn->core = core;
			if (conn->core == NULL) {
				ret = NP_WS_ERROR_OUT_OF_MEMORY;
				break;
			}
		}

		ret = conn->core->Init(conn);
		if (ret < 0)
			break;

		{
			void *rawImpl = SceNpCommonPs4_0C922423(sizeof(WsNetImplBase), &conn->allocator);
			WsNetImplBase *impl = NULL;
			if (rawImpl != NULL)
				impl = new (rawImpl) WsNetImplBase(&conn->allocator);
			netImpl = impl;
			if (netImpl == NULL) {
				ret = NP_WS_ERROR_OUT_OF_MEMORY;
				break;
			}
		}

		ret = netImpl->Init();
		if (ret < 0)
			break;

		{
			void *rawNet = SceNpCommonPs4_0C922423(sizeof(WsNet), &conn->allocator);
			WsNet *net = NULL;
			if (rawNet != NULL)
				net = new (rawNet) WsNet(netImpl);
			conn->net = net;
			if (conn->net == NULL) {
				ret = NP_WS_ERROR_OUT_OF_MEMORY;
				break;
			}
		}

		ret = conn->net->Init(0, 0);
		if (ret < 0)
			break;

		{
			void *rawHttp = SceNpCommonPs4_0C922423(sizeof(WsHttpHandshake), &conn->allocator);
			WsHttpHandshake *http = NULL;
			if (rawHttp != NULL)
				http = new (rawHttp) WsHttpHandshake();
			conn->http = http;
			if (conn->http == NULL) {
				ret = NP_WS_ERROR_OUT_OF_MEMORY;
				break;
			}
		}

		{
			void *rawStream = SceNpCommonPs4_0C922423(sizeof(WsRecvStream), &conn->allocator);
			WsRecvStream *stream = NULL;
			if (rawStream != NULL)
				stream = new (rawStream) WsRecvStream(&conn->allocator,
								      param->netPool, conn->net);
			conn->recvStream = stream;
			if (conn->recvStream == NULL) {
				ret = NP_WS_ERROR_OUT_OF_MEMORY;
				break;
			}
		}

		ret = conn->recvStream->Init();
		if (ret < 0)
			break;

		conn->tempBufSize = NP_WS_TEMP_BUF_SIZE;
		conn->tempBuf = SceNpCommonPs4_AA980113(alloc, conn->tempBufSize);
		if (conn->tempBuf == NULL) {
			ret = NP_WS_ERROR_OUT_OF_MEMORY;
			break;
		}

		*outConn = conn;
		return ret;
	} while (0);

	if (netImpl != NULL) {
		if (netImpl->IsInitialized())
			netImpl->Term();
		delete netImpl;
	}
	if (conn->tempBuf != NULL) {
		SceNpCommonPs4_6B428829(alloc, conn->tempBuf);
		conn->tempBuf = NULL;
	}
	if (conn->recvStream != NULL) {
		conn->recvStream->Term();
		delete conn->recvStream;
		conn->recvStream = NULL;
	}
	if (conn->http != NULL) {
		delete conn->http;
		conn->http = NULL;
	}
	if (conn->net != NULL) {
		conn->net->Term();
		delete conn->net;
		conn->net = NULL;
	}
	if (conn->core != NULL) {
		conn->core->Term();
		delete conn->core;
		conn->core = NULL;
	}
	if (conn->mutex != NULL) {
		delete conn->mutex;
		conn->mutex = NULL;
	}
	SceNpCommonPs4_6B428829(alloc, conn);
	return ret;
}

/* 0x813FB190 */
int npWsDestroyConnection(NpWebSocketConnection *conn)
{
	int ret = 0;
	NpWebSocketConnection *acquired = NULL;

	ret = npWsAcquireConnection(conn, &acquired);
	if (ret >= 0) {
		npWsResetHeaders(conn);
		NpWsLockGuard lock(acquired->mutex);
		acquired->destroyed = 1;
	}
	if (acquired != NULL)
		npWsReleaseConnection(acquired);
	return ret;
}

/* 0x813FB214 */
int npWsAcquireConnection(NpWebSocketConnection *conn, NpWebSocketConnection **outConn)
{
	if (outConn == NULL || conn == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	*outConn = NULL;
	NpWsLockGuard lock(conn->mutex);
	++conn->refCount;
	*outConn = conn;
	return 0;
}

/* 0x813FB292 */
void npWsReleaseConnection(NpWebSocketConnection *conn)
{
	int shouldFree = 0;
	if (conn != NULL) {
		NpWsLockGuard lock(conn->mutex);
		if (conn->refCount != 0)
			--conn->refCount;
		if (conn->destroyed == 1 && conn->refCount == 0)
			shouldFree = 1;
	}
	if (shouldFree != 0)
		npWsFreeConnection(conn);
}
