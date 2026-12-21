/*
 * np_websocket_filters.cpp: SceNpWebSocket messages, filters, frame encoder,
 * and HTTP upgrade handshake filter
 * (3.650.011-CEX: 0x813FE2A8..0x813FFE68, 0x8140211C..0x81402D34, compiled at -O0).
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include "np_websocket_internal.h"

extern "C" {
SceUInt32 sceKernelGetProcessTimeLow(void);
int sceSfmt19937InitGenRand(void *ctx, unsigned int seed);
unsigned int sceSfmt19937GenRand32(void *ctx);
}

/* 0x813FE2A8 */
WsMessageBase::WsMessageBase(NpWebSocketConnection *conn)
	: m_conn(conn),
	  m_allocator(NULL),
	  m_encodedBuf(NULL),
	  m_encodedBufSize(0),
	  m_encodedLen(0)
{
}

/* 0x813FE306 */
WsMessageBase::~WsMessageBase()
{
	if (m_encodedBuf != NULL && m_allocator != NULL) {
		SceNpCommonPs4_6B428829(m_allocator, m_encodedBuf);
		m_encodedBuf = NULL;
		m_encodedBufSize = 0;
	}
}

/* 0x814567E8 */
NpWebSocketConnection *WsMessageBase::GetConnection() const
{
	return m_conn;
}

/* 0x81456A6C */
int WsMessageBase::GetEncodedBuffer(void **outBuf, SceSize *outSize)
{
	*outBuf = m_encodedBuf;
	*outSize = m_encodedBufSize;
	return 0;
}

/* 0x81456A88 */
int WsMessageBase::GetPayload(const void **outBuf, SceSize *outSize)
{
	(void)outBuf;
	(void)outSize;
	return NP_WS_ERROR_NOT_INITIALIZED;
}

/* 0x813FE376 */
static int wsAllocMessageBuffer(WsMessageBase *msg, NpWsAllocator *alloc, SceSize size)
{
	if (msg->m_encodedBuf != NULL)
		return NP_WS_ERROR_INVALID_STATE;
	msg->m_encodedBuf = SceNpCommonPs4_AA980113(alloc, size);
	if (msg->m_encodedBuf == NULL)
		return NP_WS_ERROR_OUT_OF_MEMORY;
	msg->m_allocator = alloc;
	msg->m_encodedBufSize = size;
	return 0;
}

/* 0x813FE3C4 */
static int wsFreeMessageBuffer(WsMessageBase *msg, NpWsAllocator *alloc)
{
	if (msg->m_encodedBuf != NULL) {
		SceNpCommonPs4_6B428829(alloc, msg->m_encodedBuf);
		msg->m_encodedBuf = NULL;
		msg->m_encodedBufSize = 0;
	}
	msg->m_allocator = NULL;
	return 0;
}

/* 0x813FE400 */
WsPingMessage::WsPingMessage(NpWebSocketConnection *conn)
	: WsMessageBase(conn),
	  m_payloadLen(0)
{
}

/* 0x813FE430 */
WsPingMessage::~WsPingMessage()
{
}

/* 0x81456A9C */
int WsPingMessage::GetPayload(const void **outBuf, SceSize *outSize)
{
	*outBuf = m_payload;
	*outSize = m_payloadLen;
	return 0;
}

/* 0x813FE468 */
int WsPingMessage::SetData(const void *data, SceSize size)
{
	if (size > 0x7D)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	m_payloadLen = size;
	sceClibMemcpy_safe(m_payload, data, m_payloadLen);
	return 0;
}

/* 0x813FE4A8 */
int WsPingMessage::Accept(WsFilterBase *filter)
{
	return filter->VisitClose(reinterpret_cast<WsCloseMessage *>(this), 0);
}

/* 0x813FE4D8 */
WsPongMessage::WsPongMessage(NpWebSocketConnection *conn)
	: WsMessageBase(conn),
	  m_payloadLen(0)
{
}

/* 0x813FE508 */
WsPongMessage::~WsPongMessage()
{
}

int WsPongMessage::GetPayload(const void **outBuf, SceSize *outSize)
{
	*outBuf = m_payload;
	*outSize = m_payloadLen;
	return 0;
}

int WsPongMessage::SetData(const void *data, SceSize size)
{
	if (size > 0x7D)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	m_payloadLen = size;
	sceClibMemcpy_safe(m_payload, data, m_payloadLen);
	return 0;
}

/* 0x813FE540 */
int WsPongMessage::Accept(WsFilterBase *filter)
{
	return filter->VisitPing(reinterpret_cast<WsPingMessage *>(this), 0);
}

/* 0x813FE570 */
WsCloseMessage::WsCloseMessage(NpWebSocketConnection *conn)
	: WsMessageBase(conn),
	  m_payloadLen(0)
{
}

/* 0x813FE5A0 */
WsCloseMessage::~WsCloseMessage()
{
}

int WsCloseMessage::GetPayload(const void **outBuf, SceSize *outSize)
{
	*outBuf = m_payload;
	*outSize = m_payloadLen;
	return 0;
}

int WsCloseMessage::SetData(const void *data, SceSize size)
{
	if (size > 0x7D)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	m_payloadLen = size;
	sceClibMemcpy_safe(m_payload, data, m_payloadLen);
	return 0;
}

/* 0x813FE5D8 */
int WsCloseMessage::Accept(WsFilterBase *filter)
{
	return filter->VisitPong(reinterpret_cast<WsPongMessage *>(this), 0);
}

/* 0x813FE608 */
WsTextMessage::WsTextMessage(NpWebSocketConnection *conn)
	: WsMessageBase(conn),
	  m_text(NULL),
	  m_textLen(0)
{
}

/* 0x813FE636 */
WsTextMessage::~WsTextMessage()
{
}

/* 0x813FE66E */
int WsTextMessage::SetText(const char *text, SceSize maxLen)
{
	if (text == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	m_text = text;
	m_textLen = sceClibStrnlen(text, maxLen);
	return 0;
}

/* 0x813FE6A4 */
int WsTextMessage::Accept(WsFilterBase *filter)
{
	return filter->VisitOpen(reinterpret_cast<WsOpenMessage *>(this), 0);
}

/* 0x81456AC0 */
int WsTextMessage::GetPayload(const void **outBuf, SceSize *outSize)
{
	*outBuf = m_text;
	*outSize = m_textLen;
	return 0;
}

/* 0x813FE6D4 */
WsOpenMessage::WsOpenMessage(NpWebSocketConnection *conn)
	: m_conn(conn)
{
}

/* 0x813FE6FE */
WsOpenMessage::~WsOpenMessage()
{
}

/* 0x813FE736 */
int WsOpenMessage::Accept(WsFilterBase *filter)
{
	return filter->Forward(reinterpret_cast<WsMessageBase *>(this), 0);
}

/* 0x81456B14 */
WsFilterBase::WsFilterBase()
	: m_next(NULL),
	  m_conn(NULL)
{
}

/* 0x81456B84 */
WsFilterBase::~WsFilterBase()
{
}

/* 0x81456BE8 */
int WsFilterBase::VisitPing(WsPingMessage *msg, int status)
{
	if (m_next != NULL)
		return m_next->VisitPing(msg, status);
	return status;
}

/* 0x81456C14 */
int WsFilterBase::VisitPong(WsPongMessage *msg, int status)
{
	if (m_next != NULL)
		return m_next->VisitPong(msg, status);
	return status;
}

/* 0x81456C40 */
int WsFilterBase::VisitClose(WsCloseMessage *msg, int status)
{
	if (m_next != NULL)
		return m_next->VisitClose(msg, status);
	return status;
}

/* 0x81456C6C */
int WsFilterBase::VisitText(WsTextMessage *msg, int status)
{
	if (m_next != NULL)
		return m_next->VisitText(msg, status);
	return status;
}

/* 0x81456C98 */
int WsFilterBase::VisitOpen(WsOpenMessage *msg, int status)
{
	if (m_next != NULL)
		return m_next->VisitOpen(msg, status);
	return status;
}

/* 0x81456CC4 */
int WsFilterBase::Forward(WsMessageBase *msg, int status)
{
	if (m_next != NULL)
		return m_next->Forward(msg, status);
	return status;
}

/* 0x81456CF0 */
int WsFilterBase::OnAttach()
{
	return 0;
}

/* 0x81456CFC */
void WsFilterBase::OnInit()
{
}

void WsFilterBase::OnDetach()
{
}

/* 0x814026D8 */
WsFrameEncoder::WsFrameEncoder()
{
}

/* 0x814026FA */
WsFrameEncoder::~WsFrameEncoder()
{
}

/* 0x81402732 */
SceSize WsFrameEncoder::CalcFrameSize(SceSize payloadLen)
{
	return payloadLen + 0x40;
}

/* 0x8140274C */
int WsFrameEncoder::Encode(WsNet *net, unsigned char *dst, SceSize dstCap,
			   unsigned char opcode, const void *payload,
			   SceSize payloadLen, SceSize *outWritten)
{
	int ret = 0;
	unsigned char *cur = dst;
	SceSize remaining = dstCap;
	unsigned int maskKey = 0;
	unsigned long long clockUsec = 0;
	unsigned char sfmtCtx[2500];

	SceNpCommonPs4_F56B0EAB(&clockUsec);
	unsigned int seed = sceKernelGetProcessTimeLow() * static_cast<unsigned int>(clockUsec);

	int masked = 1;
	(void)(payloadLen != 0);

	*cur = static_cast<unsigned char>((opcode & 0x0F) | 0x80);
	cur++;
	remaining--;

	int lenCode = 0;
	if (payloadLen <= 0x7D)
		lenCode = static_cast<int>(payloadLen);
	else if (payloadLen <= 0x7FFF)
		lenCode = 126;
	else
		lenCode = 127;

	if (masked)
		*cur = static_cast<unsigned char>((lenCode & 0x7F) | 0x80);
	else
		*cur = static_cast<unsigned char>(lenCode & 0x7F);
	cur++;
	remaining--;

	if (lenCode == 126) {
		unsigned short len16 = net->Htons(static_cast<unsigned short>(payloadLen));
		sceClibMemcpy_safe(cur, &len16, 2);
		cur += 2;
		remaining -= 2;
	} else if (lenCode == 126) {
		/* Preserves original firmware comparison at 0x814028BA. */
		unsigned long long len64 = net->Htonll(payloadLen);
		sceClibMemcpy_safe(cur, &len64, 8);
		cur += 8;
		remaining -= 8;
	}

	if (masked) {
		ret = sceSfmt19937InitGenRand(sfmtCtx, seed);
		if (ret < 0)
			return ret;
		unsigned int rawKey = sceSfmt19937GenRand32(sfmtCtx);
		maskKey = net->Htonl(rawKey);
		sceClibMemcpy_safe(cur, &maskKey, 4);
		cur += 4;
		remaining -= 4;
	}

	if (payloadLen != 0) {
		WsRecvStream::UnmaskCopy(cur, static_cast<const unsigned char *>(payload),
					 payloadLen, maskKey);
		cur += payloadLen;
		remaining -= payloadLen;
	}

	*outWritten = dstCap - remaining;
	return ret;
}

/* 0x813FE764 - WsOpenFilter */
class WsOpenFilter : public WsFilterBase {
public:
	WsOpenFilter() {}
	virtual ~WsOpenFilter() {}

	/* 0x813FE7BE */
	virtual int Forward(WsMessageBase *msg, int status)
	{
		(void)status;
		NpWebSocketConnection *conn = NULL;
		int ret = npWsAcquireConnection(msg->GetConnection(), &conn);
		if (ret >= 0) {
			conn->net->SetNonBlocking(0);
			ret = conn->net->CreateSocket();
			if (ret >= 0) {
				ret = conn->net->OpenConnection(conn->host,
								static_cast<unsigned short>(conn->param.port),
								conn->param.scheme,
								conn->param.keepaliveUsec);
				if (ret >= 0) {
					if (m_next != NULL)
						ret = m_next->Forward(msg, ret);
					else
						ret = NP_WS_ERROR_INVALID_STATE;
					if (conn != NULL)
						npWsReleaseConnection(conn);
					return ret;
				}
			}
		}
		if (conn != NULL) {
			conn->net->CloseSocket();
			npWsReleaseConnection(conn);
			conn = NULL;
		}
		return ret;
	}
};

/* 0x813FE8E0 - WsFrameEncodeFilter */
class WsFrameEncodeFilter : public WsFilterBase {
public:
	WsFrameEncodeFilter() {}
	virtual ~WsFrameEncodeFilter() {}

	/* 0x813FE94E */
	virtual int VisitPing(WsPingMessage *msg, int status)
	{
		NpWebSocketConnection *conn = NULL;
		int ret = npWsAcquireConnection(msg->GetConnection(), &conn);
		if (ret >= 0) {
			ret = EncodeFrame(msg, status, conn, 9);
			if (ret >= 0) {
				if (m_next != NULL)
					ret = m_next->VisitPing(msg, ret);
				if (ret >= 0)
					ret = 0;
			}
		}
		if (conn != NULL) {
			wsFreeMessageBuffer(msg, &conn->allocator);
			npWsReleaseConnection(conn);
			conn = NULL;
		}
		return ret;
	}

	/* 0x813FEA02 */
	virtual int VisitPong(WsPongMessage *msg, int status)
	{
		NpWebSocketConnection *conn = NULL;
		int ret = npWsAcquireConnection(msg->GetConnection(), &conn);
		if (ret >= 0) {
			ret = EncodeFrame(msg, status, conn, 10);
			if (ret >= 0) {
				if (m_next != NULL)
					ret = m_next->VisitPong(msg, ret);
				if (ret >= 0)
					ret = 0;
			}
		}
		if (conn != NULL) {
			wsFreeMessageBuffer(msg, &conn->allocator);
			npWsReleaseConnection(conn);
			conn = NULL;
		}
		return ret;
	}

	/* 0x813FEAB6 */
	virtual int VisitClose(WsCloseMessage *msg, int status)
	{
		NpWebSocketConnection *conn = NULL;
		int ret = npWsAcquireConnection(msg->GetConnection(), &conn);
		if (ret >= 0) {
			ret = EncodeFrame(msg, status, conn, 8);
			if (ret >= 0) {
				if (m_next != NULL)
					ret = m_next->VisitClose(msg, ret);
				if (ret >= 0)
					ret = 0;
			}
		}
		if (conn != NULL) {
			wsFreeMessageBuffer(msg, &conn->allocator);
			npWsReleaseConnection(conn);
			conn = NULL;
		}
		return ret;
	}

	/* 0x813FEB6A */
	virtual int Forward(WsMessageBase *msg, int status)
	{
		if (m_next != NULL)
			return m_next->Forward(msg, status);
		return status;
	}

	/* 0x813FEBA0 */
	int EncodeFrame(WsMessageBase *msg, int status,
			NpWebSocketConnection *conn, int opcode)
	{
		(void)status;
		const void *payload = NULL;
		SceSize payloadLen = 0;
		void *encodedBuf = NULL;
		SceSize encodedCap = 0;
		SceSize written = 0;

		int ret = msg->GetPayload(&payload, &payloadLen);
		if (ret >= 0) {
			encodedCap = m_encoder.CalcFrameSize(payloadLen);
			ret = wsAllocMessageBuffer(msg, &conn->allocator, encodedCap);
			if (ret >= 0) {
				msg->GetEncodedBuffer(&encodedBuf, &encodedCap);
				if (encodedBuf != NULL) {
					ret = m_encoder.Encode(conn->net,
							       static_cast<unsigned char *>(encodedBuf),
							       encodedCap,
							       static_cast<unsigned char>(opcode),
							       payload, payloadLen, &written);
					if (ret >= 0)
						msg->SetEncodedLen(written);
				} else {
					return NP_WS_ERROR_OUT_OF_MEMORY;
				}
			}
		}
		return ret;
	}

private:
	WsFrameEncoder m_encoder;		/* +0x0C */
};

/* 0x813FEC9C - WsFrameDecodeFilter */
class WsFrameDecodeFilter : public WsFilterBase {
public:
	WsFrameDecodeFilter() {}
	virtual ~WsFrameDecodeFilter() {}

	/* 0x813FECF6 */
	virtual int Forward(WsMessageBase *msg, int status)
	{
		(void)status;
		int ret = 1;
		NpWebSocketConnection *conn = NULL;
		int isCtrl = 0;
		int ctrlOpcode = 0;
		WsCtrlFrame ctrlFrame;
		bool doDispatch = false;

		do {
			ret = npWsAcquireConnection(msg->GetConnection(), &conn);
			if (ret < 0)
				break;

			{
				int hasData = conn->recvStream->HasData();
				if (hasData == 0 && conn->tempDataLen == 0) {
					ret = 1;
					doDispatch = true;
					break;
				}
				if (hasData == 0) {
					ret = conn->recvStream->Append(conn->tempBuf, conn->tempDataLen);
					if (ret < 0)
						break;
				}
			}

			ret = conn->recvStream->GetMessage(conn->recvBufSize,
							   static_cast<unsigned char *>(conn->recvBuf),
							   conn->recvOpcodePtr, conn->recvOutLen,
							   &isCtrl, &ctrlFrame);
			if (ret < 0)
				break;
			if (ret == 1) {
				doDispatch = true;
				break;
			}

			if (isCtrl != 0) {
				ctrlOpcode = ctrlFrame.opcode;
				if (ctrlOpcode <= 8) {
					if (ctrlOpcode <= 7) {
						ret = NP_WS_ERROR_PROTOCOL;
						break;
					}
					if (conn->recvBufSize < ctrlFrame.len) {
						ret = NP_WS_ERROR_OUT_OF_MEMORY;
						break;
					}
					sceClibMemcpy_safe(conn->recvBuf, ctrlFrame.body, ctrlFrame.len);
					*conn->recvOpcodePtr = 3;
					*conn->recvOutLen = ctrlFrame.len;
					conn->recvDone = 1;
					ret = 0;
				} else if (ctrlOpcode <= 9) {
					ret = conn->core->DispatchPong(ctrlFrame.body, ctrlFrame.len);
					if (ret < 0)
						break;
					ret = 1;
				} else if (ctrlOpcode <= 10) {
					ret = 1;
				} else {
					ret = NP_WS_ERROR_PROTOCOL;
					break;
				}
			} else {
				conn->recvDone = 1;
				ret = 0;
			}
			doDispatch = true;
		} while (0);

		if (doDispatch) {
			if (m_next != NULL)
				ret = m_next->Forward(msg, ret);
			else
				ret = NP_WS_ERROR_INVALID_STATE;
			if (conn->recvDone != 0)
				ret = 0;
		}

		if (conn != NULL) {
			npWsReleaseConnection(conn);
			conn = NULL;
		}
		return ret;
	}
};

/* 0x813FEED8 - WsHdrRecvFilter */
class WsHdrRecvFilter : public WsFilterBase {
public:
	WsHdrRecvFilter() {}
	virtual ~WsHdrRecvFilter() {}

	/* 0x813FEF32 */
	virtual int Forward(WsMessageBase *msg, int status)
	{
		(void)status;
		int ret = 0;
		NpWebSocketConnection *conn = NULL;
		int timeoutMs = -1;
		unsigned long long nowUsec = 0;
		bool hasPending = false;
		bool doDispatch = false;

		do {
			ret = npWsAcquireConnection(msg->GetConnection(), &conn);
			if (ret < 0)
				break;

			conn->tempDataLen = 0;
			if (conn->tempBuf == NULL || conn->tempBufSize == 0) {
				ret = NP_WS_ERROR_OUT_OF_MEMORY;
				break;
			}

			if (conn->recvStream != NULL && conn->recvStream->HasData() != 0) {
				doDispatch = true;
				break;
			}

			if (conn->param.keepaliveUsec > 0) {
				if (conn->lastClockUsec == 0) {
					int clkRet = SceNpCommonPs4_F56B0EAB(&conn->lastClockUsec);
					if (clkRet < 0) {
						sceClibPrintf("[%s\t] %s() ", "NpWsHdrRecv", "Visit");
						sceClibPrintf("sceNpGetSystemClockUsec failed. ret = 0x%08x\n",
							      clkRet);
					}
				}
				int clkRet = SceNpCommonPs4_F56B0EAB(&nowUsec);
				if (clkRet < 0) {
					sceClibPrintf("[%s\t] %s() ", "NpWsHdrRecv", "Visit");
					sceClibPrintf("sceNpGetSystemClockUsec failed. ret = 0x%08x\n",
						      clkRet);
				}
				long long elapsed = static_cast<long long>(nowUsec - conn->lastClockUsec);
				if (elapsed > 0 && elapsed <= conn->param.keepaliveUsec)
					timeoutMs = static_cast<int>(conn->param.keepaliveUsec - elapsed);
				else
					timeoutMs = 1;
			}

			ret = conn->net->HasPendingData(&hasPending);
			if (ret < 0)
				break;

			if (!hasPending) {
				ret = conn->net->WaitEpoll(conn->sockA, &m_epollEvent, 1, timeoutMs);
				if (ret < 0)
					break;
				if (ret == 1) {
					if ((m_epollEvent.events & 0x10018) != 0) {
						ret = conn->net->GetLastError();
						if (ret >= 0)
							ret = NP_WS_ERROR_CONNECTION_CLOSED;
						break;
					}
					if ((m_epollEvent.events & 1) == 0) {
						ret = NP_WS_ERROR_NOT_INITIALIZED;
						break;
					}
				} else if (ret == 0 && timeoutMs != -1) {
					unsigned char pingByte = 0x61;
					ret = conn->core->DispatchClose(&pingByte, 1);
					if (ret < 0)
						break;
					int clkRet = SceNpCommonPs4_F56B0EAB(&conn->lastClockUsec);
					if (clkRet < 0) {
						sceClibPrintf("[%s\t] %s() ", "NpWsHdrRecv", "Visit");
						sceClibPrintf("sceNpGetSystemClockUsec failed. ret = 0x%08x\n",
							      clkRet);
					}
					doDispatch = true;
					break;
				} else {
					ret = NP_WS_ERROR_NOT_INITIALIZED;
					break;
				}
			}

			ret = conn->net->Recv(conn->tempBuf, conn->tempBufSize);
			if (ret < 0)
				break;
			conn->tempDataLen = static_cast<SceSize>(ret);
			if (conn->tempDataLen == 0) {
				ret = conn->net->GetLastError();
				if (ret >= 0)
					ret = NP_WS_ERROR_CONNECTION_CLOSED;
				break;
			}
			doDispatch = true;
		} while (0);

		if (doDispatch) {
			if (m_next != NULL)
				ret = m_next->Forward(msg, ret);
			else
				ret = NP_WS_ERROR_INVALID_STATE;
		}

		if (conn != NULL) {
			npWsReleaseConnection(conn);
			conn = NULL;
		}
		return ret;
	}

	/* 0x813FF2B6 */
	virtual void OnInit()
	{
		NpWebSocketConnection *conn = NULL;
		if (npWsAcquireConnection(m_conn, &conn) >= 0) {
			conn->net->SetNonBlocking(1);
			int eid = conn->net->CreateEpoll("SceNpWsReceive");
			if (eid >= 0) {
				conn->sockA = eid;
				sceClibMemset(&m_epollEvent, 0, sizeof(m_epollEvent));
				m_epollEvent.events = 0x10019;
				if (conn->net->AddRecvEpollEvent(conn->sockA, &m_epollEvent, 1) >= 0) {
					npWsReleaseConnection(conn);
					return;
				}
			}
		}
		if (conn != NULL) {
			if (conn->sockA > 0) {
				conn->net->DestroyEpoll(conn->sockA);
				conn->sockA = 0;
			}
			npWsReleaseConnection(conn);
		}
	}

	/* 0x813FF3E0 */
	virtual void OnDetach()
	{
		NpWebSocketConnection *conn = NULL;
		if (npWsAcquireConnection(m_conn, &conn) >= 0 && conn->sockA > 0) {
			conn->net->DestroyEpoll(conn->sockA);
			conn->sockA = 0;
		}
		if (conn != NULL)
			npWsReleaseConnection(conn);
	}

private:
	NpWsNetEpollEvent m_epollEvent;		/* +0x10 */
};

/* 0x813FF46C - WsNetSendFilter */
class WsNetSendFilter : public WsFilterBase {
public:
	WsNetSendFilter() {}
	virtual ~WsNetSendFilter() {}

	/* 0x813FF4C6 */
	virtual int Forward(WsMessageBase *msg, int status)
	{
		(void)status;
		NpWebSocketConnection *conn = NULL;
		int ret = npWsAcquireConnection(msg->GetConnection(), &conn);
		if (ret >= 0) {
			ret = conn->net->CreateResolver();
			if (ret >= 0) {
				ret = conn->net->Connect(conn->host,
							 conn->resolveTimeout,
							 conn->resolveRetry);
				if (ret >= 0)
					ret = 1;
			}
		}
		if (conn != NULL) {
			conn->net->DestroyResolver();
			npWsReleaseConnection(conn);
		}
		return ret;
	}
};

/* 0x813FF59C - WsHdrSendFilter */
class WsHdrSendFilter : public WsFilterBase {
public:
	WsHdrSendFilter()
	{
		SceNpCommonPs4_4266D870(&m_sendMutex);
	}

	/* 0x813FF5D2 */
	virtual ~WsHdrSendFilter()
	{
		if (SceNpCommonPs4_C78F5DF5(&m_sendMutex) != 0)
			SceNpCommonPs4_63EED478(&m_sendMutex);
		SceNpCommonPs4_294F0B1A(&m_sendMutex);
	}

	/* 0x813FF636 */
	virtual int VisitPing(WsPingMessage *msg, int status)
	{
		NpWebSocketConnection *conn = NULL;
		int ret = npWsAcquireConnection(msg->GetConnection(), &conn);
		if (ret >= 0) {
			ret = SendEncoded(msg, status, conn);
			if (ret >= 0 && m_next != NULL)
				ret = m_next->VisitPing(msg, ret);
		}
		if (conn != NULL)
			npWsReleaseConnection(conn);
		return ret;
	}

	/* 0x813FF6D2 */
	virtual int VisitPong(WsPongMessage *msg, int status)
	{
		NpWebSocketConnection *conn = NULL;
		int ret = npWsAcquireConnection(msg->GetConnection(), &conn);
		if (ret >= 0) {
			ret = SendEncoded(msg, status, conn);
			if (ret >= 0 && m_next != NULL)
				ret = m_next->VisitPong(msg, ret);
		}
		if (conn != NULL)
			npWsReleaseConnection(conn);
		return ret;
	}

	/* 0x813FF76E */
	virtual int VisitClose(WsCloseMessage *msg, int status)
	{
		NpWebSocketConnection *conn = NULL;
		int ret = npWsAcquireConnection(msg->GetConnection(), &conn);
		if (ret >= 0) {
			ret = SendEncoded(msg, status, conn);
			if (ret >= 0 && m_next != NULL)
				ret = m_next->VisitClose(msg, ret);
		}
		if (conn != NULL)
			npWsReleaseConnection(conn);
		return ret;
	}

	/* 0x813FF80A */
	virtual int VisitText(WsTextMessage *msg, int status)
	{
		NpWebSocketConnection *conn = NULL;
		int ret = npWsAcquireConnection(msg->GetConnection(), &conn);
		if (ret >= 0) {
			ret = EncodeFrame(msg, status, conn, 2);
			if (ret >= 0) {
				ret = SendEncoded(msg, status, conn);
				if (ret >= 0 && m_next != NULL)
					ret = m_next->VisitText(msg, ret);
			}
		}
		if (conn != NULL) {
			wsFreeMessageBuffer(msg, &conn->allocator);
			npWsReleaseConnection(conn);
		}
		return ret;
	}

	/* 0x813FF8D8 */
	virtual int VisitOpen(WsOpenMessage *msg, int status)
	{
		WsMessageBase *baseMsg = reinterpret_cast<WsMessageBase *>(msg);
		NpWebSocketConnection *conn = NULL;
		int ret = npWsAcquireConnection(baseMsg->GetConnection(), &conn);
		if (ret >= 0) {
			ret = EncodeFrame(baseMsg, status, conn, 1);
			if (ret >= 0) {
				ret = SendEncoded(baseMsg, status, conn);
				if (ret >= 0 && m_next != NULL)
					ret = m_next->VisitOpen(msg, ret);
			}
		}
		if (conn != NULL) {
			wsFreeMessageBuffer(baseMsg, &conn->allocator);
			npWsReleaseConnection(conn);
		}
		return ret;
	}

	/* 0x813FEB6A */
	virtual int Forward(WsMessageBase *msg, int status)
	{
		if (m_next != NULL)
			return m_next->Forward(msg, status);
		return status;
	}

	/* 0x813FF9A8 */
	virtual int OnAttach()
	{
		int ret = SceNpCommonPs4_8AA7E995(&m_sendMutex, "SceNpWsSend", 0);
		if (ret >= 0)
			return ret;
		if (SceNpCommonPs4_C78F5DF5(&m_sendMutex) != 0)
			SceNpCommonPs4_63EED478(&m_sendMutex);
		return ret;
	}

	/* 0x813FF9F6 */
	virtual void OnInit()
	{
		NpWebSocketConnection *conn = NULL;
		if (npWsAcquireConnection(m_conn, &conn) >= 0) {
			conn->net->SetNonBlocking(1);
			NpWsLockGuard lock(&m_sendMutex);
			int eid = conn->net->CreateEpoll("SceNpWsSend");
			if (eid >= 0) {
				conn->sockB = eid;
				sceClibMemset(&m_epollEvent, 0, sizeof(m_epollEvent));
				m_epollEvent.events = 0x1001A;
				if (conn->net->AddSendEpollEvent(conn->sockB, &m_epollEvent, 1) >= 0) {
					npWsReleaseConnection(conn);
					return;
				}
			}
		}
		if (conn != NULL) {
			if (conn->sockB > 0) {
				conn->net->DestroyEpoll(conn->sockB);
				conn->sockB = 0;
			}
			npWsReleaseConnection(conn);
		}
	}

	/* 0x813FFB3E */
	virtual void OnDetach()
	{
		NpWebSocketConnection *conn = NULL;
		if (npWsAcquireConnection(m_conn, &conn) >= 0) {
			NpWsLockGuard lock(&m_sendMutex);
			if (conn->sockB > 0) {
				conn->net->DestroyEpoll(conn->sockB);
				conn->sockB = 0;
			}
		}
		if (conn != NULL)
			npWsReleaseConnection(conn);
	}

	/* 0x813FFBDC */
	virtual int SendEncoded(WsMessageBase *msg, int status, NpWebSocketConnection *conn)
	{
		(void)status;
		int timeoutMs = -1;
		void *buf = msg->GetEncodedBuf();
		SceSize len = msg->GetEncodedLen();
		if (buf == NULL || len == 0)
			return NP_WS_ERROR_NOT_INITIALIZED;
		if (conn->sendTimeoutMs != 0)
			timeoutMs = conn->sendTimeoutMs;

		NpWsLockGuard lock(&m_sendMutex);
		int ret = conn->net->WaitEpoll(conn->sockB, &m_epollEvent, 1, timeoutMs);
		if (ret < 0)
			return ret;
		if (ret == 1) {
			if ((m_epollEvent.events & 0x10018) != 0) {
				ret = conn->net->GetLastError();
				if (ret >= 0)
					ret = NP_WS_ERROR_CONNECTION_CLOSED;
				return ret;
			}
			if ((m_epollEvent.events & 2) != 0)
				return conn->net->Send(buf, len);
		} else if (ret == 0 && timeoutMs != -1) {
			return NP_WS_ERROR_TIMEOUT;
		}
		return NP_WS_ERROR_NOT_INITIALIZED;
	}

	/* 0x813FFD6A */
	virtual int EncodeFrame(WsMessageBase *msg, int status,
				NpWebSocketConnection *conn, int opcode)
	{
		(void)status;
		const void *payload = NULL;
		SceSize payloadLen = 0;
		void *encodedBuf = NULL;
		SceSize encodedCap = 0;
		SceSize written = 0;

		int ret = msg->GetPayload(&payload, &payloadLen);
		if (ret >= 0) {
			encodedCap = m_encoder.CalcFrameSize(payloadLen);
			ret = wsAllocMessageBuffer(msg, &conn->allocator, encodedCap);
			if (ret >= 0) {
				msg->GetEncodedBuffer(&encodedBuf, &encodedCap);
				if (encodedBuf != NULL) {
					ret = m_encoder.Encode(conn->net,
							       static_cast<unsigned char *>(encodedBuf),
							       encodedCap,
							       static_cast<unsigned char>(opcode),
							       payload, payloadLen, &written);
					if (ret >= 0)
						msg->SetEncodedLen(written);
				} else {
					return NP_WS_ERROR_OUT_OF_MEMORY;
				}
			}
		}
		return ret;
	}

private:
	NpWsNetEpollEvent m_epollEvent;		/* +0x10 */
	WsFrameEncoder m_encoder;		/* +0x30 */
	NpWsMutex m_sendMutex;			/* +0x34 */
};

/* 0x81402A12 */
static int wsReadHttpResponse(WsNet *net, WsHttpHandshake *http,
			      SceSize *outTotal, int *outHeaderEnd)
{
	void *bufPtr = NULL;
	SceSize bufSize = 0;
	npWsHttpPrepareRecv(http);
	npWsHttpGetRecvBuffer(http, &bufPtr, &bufSize);

	unsigned char *cur = static_cast<unsigned char *>(bufPtr);
	SceSize remaining = bufSize;
	if (remaining == 0)
		return NP_WS_ERROR_HTTP_FAILED;

	for (;;) {
		int recvd = net->Recv(cur, remaining);
		if (recvd < 0)
			return recvd;
		if (recvd == 0)
			return NP_WS_ERROR_HTTP_FAILED;
		cur += recvd;
		remaining -= static_cast<SceSize>(recvd);
		WsHttpHandshakeData *httpData = reinterpret_cast<WsHttpHandshakeData *>(http);
		int headerEnd = wsHttpFindHeaderEnd(httpData);
		if (headerEnd >= 0) {
			int parseRet = wsHttpParseStatusCode(httpData);
			if (parseRet >= 0)
				parseRet = wsHttpVerifyResponse(httpData);
			if (parseRet >= 0) {
				*outTotal = bufSize - remaining;
				*outHeaderEnd = headerEnd;
				npWsHttpFinishRecv(http);
				return 0;
			}
			headerEnd = parseRet;
		}
		if (headerEnd >= 0) {
			*outTotal = bufSize - remaining;
			*outHeaderEnd = headerEnd;
			npWsHttpFinishRecv(http);
			return 0;
		}
		if (remaining == 0)
			return NP_WS_ERROR_HTTP_FAILED;
	}
}

/* 0x814029B8 - WsHttpHandshakeFilter */
class WsHttpHandshakeFilter : public WsFilterBase {
public:
	WsHttpHandshakeFilter() {}
	virtual ~WsHttpHandshakeFilter() {}

	/* 0x81402ADE */
	virtual int Forward(WsMessageBase *msg, int status)
	{
		(void)status;
		NpWebSocketConnection *conn = NULL;
		SceSize totalRead = 0;
		int headerEnd = 0;
		char reqBuf[2048];

		int ret = npWsAcquireConnection(msg->GetConnection(), &conn);
		if (ret >= 0) {
			sceClibMemset(reqBuf, 0, sizeof(reqBuf));
			npWsHttpReset(conn->http);
			const char *origin = (conn->origin[0] != '\0') ? conn->origin : NULL;
			const char *proto = (conn->protocol[0] != '\0') ? conn->protocol : NULL;
			WsHttpHandshakeData *httpData = reinterpret_cast<WsHttpHandshakeData *>(conn->http);
			ret = wsHttpBuildRequest(httpData, conn->host, conn->path,
						 origin, proto, reqBuf, sizeof(reqBuf));
			if (ret >= 0) {
				bool hdrOk = true;
				for (int i = 0; i < conn->headerCount; ++i) {
					ret = npWsHttpAppendHeader(conn->http,
								   conn->headerNames[i],
								   conn->headerValues[i],
								   reqBuf, sizeof(reqBuf));
					if (ret < 0) {
						hdrOk = false;
						break;
					}
				}
				if (hdrOk) {
					ret = wsHttpFinalizeRequest(httpData, reqBuf, sizeof(reqBuf));
					if (ret >= 0) {
						SceSize reqLen = sceClibStrnlen(reqBuf, sizeof(reqBuf));
						ret = conn->net->Send(reqBuf, reqLen);
						if (ret >= 0) {
							ret = wsReadHttpResponse(conn->net, conn->http,
										 &totalRead, &headerEnd);
							if (ret >= 0) {
								ret = wsHttpVerifyResponse(httpData);
								if (ret >= 0) {
									if (static_cast<SceSize>(headerEnd) < totalRead) {
										void *base = NULL;
										SceSize cap = 0;
										npWsHttpGetRecvBuffer(conn->http, &base, &cap);
										SceSize extra = totalRead - static_cast<SceSize>(headerEnd);
										const unsigned char *ptr =
											static_cast<const unsigned char *>(base) + headerEnd;
										conn->recvStream->Append(ptr, extra);
									}
									ret = 0;
								}
							}
						}
					}
				}
			}
		}

		if (conn != NULL) {
			npWsReleaseConnection(conn);
			conn = NULL;
		}
		return ret;
	}
};

/* 0x81402188 */
void WsFilterPipelineBase::Term()
{
	if (m_head == NULL)
		return;
	while (m_head->m_next != NULL) {
		WsFilterBase *prev = m_head;
		WsFilterBase *cur = prev->m_next;
		while (cur->m_next != NULL) {
			prev = cur;
			cur = cur->m_next;
		}
		prev->SetNext(NULL);
		delete cur;
	}
	if (m_head != NULL) {
		delete m_head;
		m_head = NULL;
	}
}

/* 0x81402134 */
WsFilterPipelineBase::WsFilterPipelineBase(NpWsAllocator *allocator)
	: m_reserved(0),
	  m_head(NULL),
	  m_allocator(allocator)
{
}

WsFilterPipelineBase::~WsFilterPipelineBase()
{
	Term();
}

int WsFilterPipelineBase::Execute(WsMessageBase *msg)
{
	(void)msg;
	return 0;
}

/* 0x814022FE - builds Open -> HdrSend -> HdrRecv -> Decode pipeline */
int npWsBuildDataPipeline(WsFilterPipelineBase *pipeline, NpWebSocketConnection *conn)
{
	void *rawOpen = SceNpCommonPs4_0C922423(sizeof(WsOpenFilter), pipeline->m_allocator);
	WsOpenFilter *openFilter = rawOpen ? new (rawOpen) WsOpenFilter() : NULL;
	pipeline->m_head = openFilter;
	if (openFilter == NULL) {
		pipeline->Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}

	void *rawSend = SceNpCommonPs4_0C922423(sizeof(WsHdrSendFilter), pipeline->m_allocator);
	WsHdrSendFilter *sendFilter = rawSend ? new (rawSend) WsHdrSendFilter() : NULL;
	if (sendFilter == NULL) {
		pipeline->Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	openFilter->SetNext(sendFilter);

	void *rawRecv = SceNpCommonPs4_0C922423(sizeof(WsHdrRecvFilter), pipeline->m_allocator);
	WsHdrRecvFilter *recvFilter = rawRecv ? new (rawRecv) WsHdrRecvFilter() : NULL;
	if (recvFilter == NULL) {
		pipeline->Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	sendFilter->SetNext(recvFilter);

	void *rawDec = SceNpCommonPs4_0C922423(sizeof(WsFrameDecodeFilter), pipeline->m_allocator);
	WsFrameDecodeFilter *decFilter = rawDec ? new (rawDec) WsFrameDecodeFilter() : NULL;
	if (decFilter == NULL) {
		pipeline->Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	recvFilter->SetNext(decFilter);

	int ret = openFilter->OnAttach();
	if (ret < 0)
		pipeline->Term();
	(void)conn;
	return ret;
}

/* 0x814024D2 - builds Open -> HttpHandshake pipeline */
int npWsBuildHandshakePipeline(WsFilterPipelineBase *pipeline, NpWebSocketConnection *conn)
{
	void *rawOpen = SceNpCommonPs4_0C922423(sizeof(WsOpenFilter), pipeline->m_allocator);
	WsOpenFilter *openFilter = rawOpen ? new (rawOpen) WsOpenFilter() : NULL;
	pipeline->m_head = openFilter;
	if (openFilter == NULL) {
		pipeline->Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}

	void *rawHttp = SceNpCommonPs4_0C922423(sizeof(WsHttpHandshakeFilter), pipeline->m_allocator);
	WsHttpHandshakeFilter *httpFilter = rawHttp ? new (rawHttp) WsHttpHandshakeFilter() : NULL;
	if (httpFilter == NULL) {
		pipeline->Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	openFilter->SetNext(httpFilter);

	int ret = openFilter->OnAttach();
	if (ret < 0)
		pipeline->Term();
	(void)conn;
	return ret;
}

/* 0x814025C4 */
int WsConcreteState::OnReadable(NpWebSocketConnection *conn)
{
	NpWebSocketConnection *acquired = NULL;
	int ret = npWsAcquireConnection(conn, &acquired);
	if (ret >= 0) {
		if (acquired->http != NULL)
			ret = wsHttpParseStatusCode(
				reinterpret_cast<WsHttpHandshakeData *>(acquired->http));
		else
			ret = NP_WS_ERROR_NOT_INITIALIZED;
	}
	if (acquired != NULL) {
		npWsReleaseConnection(acquired);
		acquired = NULL;
	}
	return ret;
}

/* 0x81402644 */
int WsConcreteState::Open(NpWebSocketConnection *conn, int flags, int timeout, int option)
{
	NpWebSocketConnection *acquired = NULL;
	int ret = npWsAcquireConnection(conn, &acquired);
	if (ret >= 0) {
		if (acquired->http != NULL)
			ret = wsHttpFindResponseHeader(
				reinterpret_cast<WsHttpHandshakeData *>(acquired->http),
				reinterpret_cast<const char *>(flags),
				reinterpret_cast<const char **>(timeout),
				reinterpret_cast<SceSize *>(option));
		else
			ret = NP_WS_ERROR_NOT_INITIALIZED;
	}
	if (acquired != NULL) {
		npWsReleaseConnection(acquired);
		acquired = NULL;
	}
	return ret;
}

/* ============================================================================
 * Concrete WsState subclasses (states 0..4) wired into WsCore::Init
 * ============================================================================ */

WsConcreteState::WsConcreteState(NpWsAllocator *alloc, int stateId)
	: m_allocator(alloc),
	  m_core(NULL),
	  m_head(NULL),
	  m_stateId(stateId)
{
}

WsConcreteState::~WsConcreteState()
{
	Term();
}

int WsConcreteState::Term()
{
	return ClearFilters();
}

/* 0x81402188 */
int WsConcreteState::ClearFilters()
{
	if (m_head == NULL)
		return 0;
	while (m_head->m_next != NULL) {
		WsFilterBase *prev = m_head;
		WsFilterBase *cur = prev->m_next;
		while (cur->m_next != NULL) {
			prev = cur;
			cur = cur->m_next;
		}
		prev->SetNext(NULL);
		delete cur;
	}
	delete m_head;
	m_head = NULL;
	return 0;
}

int WsConcreteState::GetStateId() const
{
	return m_stateId;
}

int WsConcreteState::OnConnect()
{
	if (m_head != NULL)
		m_head->InitChain();
	return 0;
}

int WsConcreteState::OnClose()
{
	if (m_head != NULL)
		m_head->DetachChain();
	return 0;
}

/* State 0: Idle (0x81402218, vtable 0x81541F7C) */
WsStateIdle::WsStateIdle(NpWsAllocator *alloc) : WsConcreteState(alloc, 0) {}
int WsStateIdle::Init(WsCore *core) { m_core = core; return 0; }

/* State 1: Resolving (0x813FC6F4, vtable 0x81541AC4) */
WsStateResolving::WsStateResolving(NpWsAllocator *alloc) : WsConcreteState(alloc, 1) {}
int WsStateResolving::Init(WsCore *core)
{
	m_core = core;
	void *rawSend = SceNpCommonPs4_0C922423(sizeof(WsNetSendFilter), m_allocator);
	WsNetSendFilter *sendFilter = rawSend ? new (rawSend) WsNetSendFilter() : NULL;
	m_head = sendFilter;
	if (sendFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	void *rawOpen = SceNpCommonPs4_0C922423(sizeof(WsOpenFilter), m_allocator);
	WsOpenFilter *openFilter = rawOpen ? new (rawOpen) WsOpenFilter() : NULL;
	if (openFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	sendFilter->SetNext(openFilter);
	int ret = sendFilter->AttachChain(core);
	if (ret < 0)
		Term();
	return ret;
}

/* 0x813FC812 */
int WsStateResolving::OnClose()
{
	return 0;
}

/* 0x813FC824 */
int WsStateResolving::OnWritable(WsCore *core)
{
	int ret = core->DispatchReceive(m_head);
	if (ret >= 0)
		core->SetState(2u);
	return ret;
}

/* State 2: Handshaking (0x81402474, vtable 0x8154200C) */
WsStateHandshaking::WsStateHandshaking(NpWsAllocator *alloc) : WsConcreteState(alloc, 2) {}
int WsStateHandshaking::Init(WsCore *core)
{
	m_core = core;
	void *rawOpen = SceNpCommonPs4_0C922423(sizeof(WsOpenFilter), m_allocator);
	WsOpenFilter *openFilter = rawOpen ? new (rawOpen) WsOpenFilter() : NULL;
	m_head = openFilter;
	if (openFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	void *rawHttp = SceNpCommonPs4_0C922423(sizeof(WsHttpHandshakeFilter), m_allocator);
	WsHttpHandshakeFilter *httpFilter = rawHttp ? new (rawHttp) WsHttpHandshakeFilter() : NULL;
	if (httpFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	openFilter->SetNext(httpFilter);
	int ret = openFilter->OnAttach();
	if (ret < 0)
		Term();
	return ret;
}

/* State 3: Connected (0x813FC4C8, vtable 0x81541A7C) */
WsStateConnected::WsStateConnected(NpWsAllocator *alloc) : WsConcreteState(alloc, 3) {}
int WsStateConnected::Init(WsCore *core)
{
	m_core = core;
	void *rawRecv = SceNpCommonPs4_0C922423(sizeof(WsHdrRecvFilter), m_allocator);
	WsHdrRecvFilter *recvFilter = rawRecv ? new (rawRecv) WsHdrRecvFilter() : NULL;
	m_head = recvFilter;
	if (recvFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	void *rawDec = SceNpCommonPs4_0C922423(sizeof(WsFrameDecodeFilter), m_allocator);
	WsFrameDecodeFilter *decFilter = rawDec ? new (rawDec) WsFrameDecodeFilter() : NULL;
	if (decFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	recvFilter->SetNext(decFilter);
	void *rawEnc = SceNpCommonPs4_0C922423(sizeof(WsFrameEncodeFilter), m_allocator);
	WsFrameEncodeFilter *encFilter = rawEnc ? new (rawEnc) WsFrameEncodeFilter() : NULL;
	if (encFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	decFilter->SetNext(encFilter);
	void *rawSend = SceNpCommonPs4_0C922423(sizeof(WsHdrSendFilter), m_allocator);
	WsHdrSendFilter *sendFilter = rawSend ? new (rawSend) WsHdrSendFilter() : NULL;
	if (sendFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	encFilter->SetNext(sendFilter);
	int ret = recvFilter->AttachChain(core);
	if (ret < 0)
		Term();
	return ret;
}

/* 0x813FC68E */
int WsStateConnected::OnError(WsCore *core)
{
	return core->SetState(4u);
}

/* 0x813FC668 */
int WsStateConnected::Send(WsCore *core, WsMessageBase *msg)
{
	return core->DispatchSend(m_head, msg);
}

/* 0x813FC6B8 */
int WsStateConnected::OnWritable(WsCore *core)
{
	int ret;
	do {
		ret = core->DispatchReceive(m_head);
	} while (ret == 1);
	return ret;
}

/* State 4: Closing (0x814022A0, vtable 0x81541FC4) */
WsStateClosing::WsStateClosing(NpWsAllocator *alloc) : WsConcreteState(alloc, 4) {}
int WsStateClosing::Init(WsCore *core)
{
	m_core = core;
	void *rawOpen = SceNpCommonPs4_0C922423(sizeof(WsOpenFilter), m_allocator);
	WsOpenFilter *openFilter = rawOpen ? new (rawOpen) WsOpenFilter() : NULL;
	m_head = openFilter;
	if (openFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	void *rawSend = SceNpCommonPs4_0C922423(sizeof(WsHdrSendFilter), m_allocator);
	WsHdrSendFilter *sendFilter = rawSend ? new (rawSend) WsHdrSendFilter() : NULL;
	if (sendFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	openFilter->SetNext(sendFilter);
	void *rawRecv = SceNpCommonPs4_0C922423(sizeof(WsHdrRecvFilter), m_allocator);
	WsHdrRecvFilter *recvFilter = rawRecv ? new (rawRecv) WsHdrRecvFilter() : NULL;
	if (recvFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	sendFilter->SetNext(recvFilter);
	void *rawDec = SceNpCommonPs4_0C922423(sizeof(WsFrameDecodeFilter), m_allocator);
	WsFrameDecodeFilter *decFilter = rawDec ? new (rawDec) WsFrameDecodeFilter() : NULL;
	if (decFilter == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	recvFilter->SetNext(decFilter);
	int ret = openFilter->OnAttach();
	if (ret < 0)
		Term();
	return ret;
}

/* 0x8140243E */
int WsStateClosing::Send(WsCore *core, WsMessageBase *msg)
{
	int ret = core->DispatchSend(m_head, msg);
	if (ret >= 0)
		core->SetState(3u);
	return ret;
}

/* 0x81402592 */
int WsStateClosing::OnWritable(WsCore *core)
{
	int ret = core->DispatchReceive(m_head);
	if (ret >= 0)
		core->SetState(3u);
	return ret;
}

