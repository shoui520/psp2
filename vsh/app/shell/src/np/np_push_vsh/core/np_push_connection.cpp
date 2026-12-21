/*
 * np_push_connection.cpp
 * Reimplementation of SceShell np_push_vsh WebSocket connection, receive queue, and thread.
 */
#include "../np_push_internal.h"
#include <libkernel/libkernel.h>

extern "C" {

extern int SceNpCommonPs4_3AE5ABF3(const char *str, int *outVal, int base, char **endPtr);
extern void SceNpCommonPs4_988DFD87(void *reqAuth);
extern void SceNpCommonPs4_78CC9FCD(void *reqAuth);
extern void SceNpCommonPs4_DC4787E9(void *titleToken);
extern void SceNpCommonPs4_FD80FE40(void *titleToken);
extern int SceNpCommonPs4_191AEA9E(void *httpClient, const void *userId, void *reqAuth);
extern int SceNpCommonPs4_D95658C6(void *reqAuth, char *outBuf, SceSize bufSize);
extern int SceNpCommonPs4_9BC491E3(void *httpClient, const void *titleId, void *titleToken);
extern const char *SceNpCommonPs4_80D16974(void *titleToken);

extern void SceNpCommonPs4_5BBB1ABA(void *trans);
extern void SceNpCommonPs4_101259AD(void *trans);
extern int SceNpCommonPs4_DDFD56E9(void *trans, void *ctx, int flags, int option, int reserved);
extern int SceNpCommonPs4_3D0FA7C9(void *trans, int reqId, int flags, int option, int reserved);

} /* extern "C" */

struct NpWebSocketCreateParam;
struct NpWebSocketConnection;
int npWebSocketCreate(const NpWebSocketCreateParam *param, NpWebSocketConnection **outConn);
int npWebSocketDestroy(NpWebSocketConnection *conn);
int npWebSocketAddHeader(NpWebSocketConnection *conn, const char *name, SceSize nameLen, const char *val, SceSize valLen);
int npWebSocketGetResponseHeader(NpWebSocketConnection *conn, const char *name, const char **outValue, SceSize *outValueLen);
int npWebSocketOpen(NpWebSocketConnection *conn);
int npWebSocketSend(NpWebSocketConnection *conn, const void *data, SceSize size);
int npWebSocketSendClose(NpWebSocketConnection *conn);
int npWebSocketReceive(NpWebSocketConnection *conn, int *outOpcode, void *buf, SceSize bufSize, SceSize *outLen);

namespace sce {
namespace Np {
namespace Push {

class Packet {
public:
	Packet();
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
};

/* Session::ReceiveMain declared in np_push_internal.h */

struct WsThreadParam {
	const char *name;
	SceSize stackSize;
	int priority;
	int cpuAffinity;
};

/* Connection declared in np_push_internal.h */

Connection::Connection()
	: m_ws(0)
	, m_recvBuf(0)
	, m_recvBufSize(0)
{
}

Connection::~Connection() {
	if (m_recvBuf != 0) {
		HeapFree(m_recvBuf);
	}
	if (m_ws != 0) {
		npWebSocketDestroy(static_cast<NpWebSocketConnection *>(m_ws));
	}
}

int Connection::ParseHeaderList(const char *headerName, char *dst, int maxCount, int *outCount) {
	sceClibMemset(dst, 0, static_cast<SceSize>(20 * maxCount));
	const char *val;
	SceSize len;
	int ret = npWebSocketGetResponseHeader(
		static_cast<NpWebSocketConnection *>(m_ws),
		headerName,
		&val,
		&len);
	if (ret == (int)0x80432025u || ret < 0) {
		*outCount = 0;
		return 0;
	}

	const char *cur = val;
	const char *end = val + len;
	char *out = dst;
	int count = 0;
	while (cur < end) {
		while (cur < end && *cur == ' ') {
			cur++;
		}
		const char *start = cur;
		while (cur < end && *cur != ',') {
			cur++;
		}
		SceSize tokLen = static_cast<SceSize>(cur - start);
		if (tokLen != 0 && count < 20 && tokLen <= 16) {
			sceClibStrncpy(out, start, tokLen);
			count++;
			out += 20;
		}
		cur++;
	}
	*outCount = count;
	return 0;
}

__attribute__((noinline)) int Connection::GetRetryInterval(int *outSeconds) {
	const char *val;
	SceSize len;
	int ret = npWebSocketGetResponseHeader(
		static_cast<NpWebSocketConnection *>(m_ws),
		"X-NP-RETRY-INTERVAL",
		&val,
		&len);
	if (ret == (int)0x80432025u) {
		*outSeconds = 60;
		return 0;
	}
	if (ret < 0) {
		return ret;
	}
	int parsed = 60;
	if (SceNpCommonPs4_3AE5ABF3(val, &parsed, 10, 0) < 0 || parsed < 0) {
		*outSeconds = 60;
	} else {
		*outSeconds = parsed;
	}
	return 0;
}

struct WsConnectParam {
	SceUInt32 alloc[4];
	int scheme;
	const char *host;
	int port;
	const char *path;
	int useTls;
	SceSize recvBufSize;
	const char *subProtocol;
	int reserved;
	int timeoutUs;
};

struct ActiveSleepInfo {
	int activeCount;
	int sleepCount;
	char active[20][20];
	char sleep[20][20];
};

struct WsTransGuard {
	char raw[0x28];
	void *ws;

	WsTransGuard(void *w) : ws(w) {
		SceNpCommonPs4_5BBB1ABA(raw);
	}
	virtual ~WsTransGuard() {
		SceNpCommonPs4_101259AD(raw);
	}
	virtual int OnCancel() {
		return npWebSocketSendClose(static_cast<NpWebSocketConnection *>(ws));
	}
};

static int AddWsHeader(void *ws, const char *name, const char *value) {
	SceSize nameLen = sceClibStrnlen(name, 0xFFFFFFFFu);
	SceSize valLen = sceClibStrnlen(value, 0xFFFFFFFFu);
	int ret = npWebSocketAddHeader(static_cast<NpWebSocketConnection *>(ws), name, nameLen, value, valLen);
	return (ret >= 0) ? 0 : ret;
}

int Connection::Connect(void *httpClient, const void *authCtx, const char *host, void *outActiveSleep, int *outRetrySec) {
	ActiveSleepInfo *info = static_cast<ActiveSleepInfo *>(outActiveSleep);
	char reqAuth[0x110];
	char authHeader[0x118];
	char titleToken[0x418];
	bool hasTitleToken = false;

	SceNpCommonPs4_988DFD87(reqAuth);
	SceNpCommonPs4_DC4787E9(titleToken);
	ProtocolVersion verInfo = GetPushProtocolVersion(&hasTitleToken);

	int ret = SceNpCommonPs4_191AEA9E(httpClient, authCtx, reqAuth);
	if (ret >= 0) {
		ret = SceNpCommonPs4_D95658C6(reqAuth, authHeader, 271);
		if (ret >= 0 && hasTitleToken) {
			ret = SceNpCommonPs4_9BC491E3(httpClient, static_cast<const char *>(authCtx) + 4, titleToken);
		}
	}
	if (ret < 0) {
		SceNpCommonPs4_FD80FE40(titleToken);
		SceNpCommonPs4_78CC9FCD(reqAuth);
		return ret;
	}

	WsConnectParam param;
	sceClibMemset(&param, 0, sizeof(param));
	const SceUInt32 *alloc = static_cast<const SceUInt32 *>(GetAllocator());
	param.alloc[0] = alloc[0];
	param.alloc[1] = alloc[1];
	param.alloc[2] = alloc[2];
	param.alloc[3] = alloc[3];
	param.scheme = 2;
	param.host = host;
	param.port = 443;
	param.path = "/np/pushNotification";
	param.useTls = 1;
	param.recvBufSize = 0x4000;
	param.subProtocol = "np-pushpacket";
	param.timeoutUs = 30000000;

	NpWebSocketConnection *wsOut = 0;
	ret = npWebSocketCreate(reinterpret_cast<const NpWebSocketCreateParam *>(&param), &wsOut);
	m_ws = wsOut;
	if (ret >= 0) {
		ret = AddWsHeader(m_ws, "Authorization", authHeader);
		if (ret >= 0) {
			ret = AddWsHeader(m_ws, "X-NP-PROTOCOL-VERSION", verInfo.str);
		}
		if (ret >= 0) {
			ret = AddWsHeader(m_ws, "X-NP-RECONNECTION", "true");
		}
		if (ret >= 0 && hasTitleToken) {
			ret = AddWsHeader(m_ws, "X-NP-TITLE-TOKEN", SceNpCommonPs4_80D16974(titleToken));
		}
		if (ret >= 0) {
			WsTransGuard guard(m_ws);
			ret = SceNpCommonPs4_DDFD56E9(&guard, httpClient, 0, 0, 0);
			if (ret >= 0) {
				int reqId = npWebSocketOpen(static_cast<NpWebSocketConnection *>(m_ws));
				ret = SceNpCommonPs4_3D0FA7C9(&guard, reqId, 0, 0, 0);
				if (ret < 0) {
					GetRetryInterval(outRetrySec);
				}
			}
		}
		if (ret >= 0) {
			ret = ParseHeaderList("X-NP-ACTIVE", info->active[0], 20, &info->activeCount);
		}
		if (ret >= 0) {
			ret = ParseHeaderList("X-NP-SLEEP", info->sleep[0], 20, &info->sleepCount);
		}
		if (ret >= 0) {
			m_recvBuf = HeapAlloc(0x4000);
			if (m_recvBuf != 0) {
				m_recvBufSize = 0x4000;
				SceNpCommonPs4_FD80FE40(titleToken);
				SceNpCommonPs4_78CC9FCD(reqAuth);
				return 0;
			}
			ret = NP_PUSH_ERROR_OUT_OF_MEMORY;
		}
	}

	if (m_recvBuf != 0) {
		HeapFree(m_recvBuf);
		m_recvBuf = 0;
	}
	if (m_ws != 0) {
		npWebSocketDestroy(static_cast<NpWebSocketConnection *>(m_ws));
		m_ws = 0;
	}
	SceNpCommonPs4_FD80FE40(titleToken);
	SceNpCommonPs4_78CC9FCD(reqAuth);
	return ret;
}

int Connection::Disconnect(void *ctx) {
	WsTransGuard guard(m_ws);
	int ret = SceNpCommonPs4_DDFD56E9(&guard, ctx, 0, 0, 0);
	if (ret < 0) {
		return ret;
	}
	int reqId = npWebSocketSendClose(static_cast<NpWebSocketConnection *>(m_ws));
	ret = SceNpCommonPs4_3D0FA7C9(&guard, reqId, 0, 0, 0);
	return (ret >= 0) ? 0 : ret;
}

int Connection::SendPacket(void *ctx, void *const *pktPtr) {
	SceSize bufSize = PacketBuildBufSize(*pktPtr);
	void *buf = HeapAlloc(bufSize);
	int ret;
	if (buf == 0) {
		ret = NP_PUSH_ERROR_OUT_OF_MEMORY;
	} else {
		int writeSize = 0;
		ret = PacketBuild(*pktPtr, buf, bufSize, &writeSize);
		if (ret >= 0) {
			if (writeSize == 0) {
				SceNpCommonPs4_F50BD96A(sceClibPrintf(
					"Assertion in %s(%s:%d): %s(%s)\n",
					"SendPacket",
					"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_connection.cpp",
					472,
					"ASSERT",
					"wsize > 0"));
			}
			WsTransGuard guard(m_ws);
			ret = SceNpCommonPs4_DDFD56E9(&guard, ctx, 0, 0, 0);
			if (ret >= 0) {
				int reqId = npWebSocketSend(static_cast<NpWebSocketConnection *>(m_ws), buf, static_cast<SceSize>(writeSize - 1));
				ret = SceNpCommonPs4_3D0FA7C9(&guard, reqId, 0, 0, 0);
				if (ret >= 0) {
					ret = 0;
				}
			}
		}
	}
	HeapFree(buf);
	return ret;
}

int Connection::ReceivePacket(void *ctx, void **outPkt) {
	void *pkt = 0;
	for (;;) {
		int opcode = 0;
		SceSize recvLen = 0;
		WsTransGuard guard(m_ws);
		int ret = SceNpCommonPs4_DDFD56E9(&guard, ctx, 0, 0, 0);
		if (ret < 0) {
			if (pkt != 0) {
				SceNpCommonPs4_93C97239(pkt);
			}
			return ret;
		}
		int reqId = npWebSocketReceive(
			static_cast<NpWebSocketConnection *>(m_ws),
			&opcode,
			m_recvBuf,
			m_recvBufSize - 1,
			&recvLen);
		ret = SceNpCommonPs4_3D0FA7C9(&guard, reqId, 0, 0, 0);
		if (ret < 0) {
			if (pkt != 0) {
				SceNpCommonPs4_93C97239(pkt);
			}
			return ret;
		}
		if (opcode != 1 && opcode != 2) {
			if (pkt != 0) {
				SceNpCommonPs4_93C97239(pkt);
			}
			return (int)0x8055A229u;
		}
		static_cast<char *>(m_recvBuf)[recvLen] = 0;
		if (recvLen == 0) {
			continue;
		}

		void *raw = SceNpCommonPs4_0C922423(0x14, GetAllocator());
		void *newPkt = (raw != 0) ? static_cast<void *>(new (raw) Packet()) : 0;
		if (newPkt != pkt) {
			if (pkt != 0) {
				SceNpCommonPs4_93C97239(pkt);
			}
			pkt = newPkt;
			if (pkt != 0) {
				SceNpCommonPs4_64BAC888(pkt);
			}
		}
		if (pkt != 0 && PacketParse(pkt, m_recvBuf, recvLen) >= 0) {
			break;
		}
		if (pkt != 0) {
			SceNpCommonPs4_93C97239(pkt);
			pkt = 0;
		}
	}

	if (pkt != *outPkt) {
		if (*outPkt != 0) {
			SceNpCommonPs4_93C97239(*outPkt);
		}
		*outPkt = pkt;
		SceNpCommonPs4_64BAC888(pkt);
	}
	SceNpCommonPs4_93C97239(pkt);
	return 0;
}

struct ServiceEntry {
	char m_name[0x41];

	ServiceEntry();
	virtual ~ServiceEntry() {}
	int SetName(const char *name);
	bool Matches(const ServiceEntry *rhs) const;
};

ServiceEntry::ServiceEntry() {
	sceClibMemset(m_name, 0, sizeof(m_name));
}

int ServiceEntry::SetName(const char *name) {
	if (sceClibStrnlen(name, 0xFFFFFFFFu) >= sizeof(m_name)) {
		return (int)0x8055A203u;
	}
	sceClibStrlcpy(m_name, name, sizeof(m_name));
	return 0;
}

bool ServiceEntry::Matches(const ServiceEntry *rhs) const {
	return sceClibStrncmp(m_name, rhs->m_name, 0x40) == 0;
}

typedef PushListNode ListNode;

/* ReceiveQueue declared in np_push_internal.h */

ReceiveQueue::ReceiveQueue(void *mutex)
	: m_mutex(mutex)
	, m_sentinel(0)
	, m_count(0)
	, m_allocator(GetAllocator())
{
}

ReceiveQueue::~ReceiveQueue() {
	if (m_sentinel != 0) {
		ListNode *cur = m_sentinel->next;
		while (cur != m_sentinel) {
			ListNode *next = cur->next;
			if (m_allocator != 0) {
				if (cur->value != 0) {
					SceNpCommonPs4_93C97239(cur->value);
				}
				SceNpCommonPs4_6B428829(m_allocator, cur);
			}
			cur = next;
		}
		if (m_allocator != 0) {
			if (cur->value != 0) {
				SceNpCommonPs4_93C97239(cur->value);
			}
			SceNpCommonPs4_6B428829(m_allocator, cur);
		}
	}
}

int ReceiveQueue::Push(void *const *pktPtr) {
	void *mutex = m_mutex;
	SceNpCommonPs4_A2A8493B(mutex);
	PushRefList *list = reinterpret_cast<PushRefList *>(&m_sentinel);
	PushListNode *out[1];
	PushRefList::PushBackRef(out, list, pktPtr);
	if (out[0] == 0) {
		SceNpCommonPs4_6BA5A164(mutex);
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}
	SceNpCommonPs4_6BA5A164(mutex);
	return 0;
}

void ReceiveQueue::Pop(void **outPkt, ReceiveQueue *self) {
	void *mutex = self->m_mutex;
	SceNpCommonPs4_A2A8493B(mutex);
	void *pkt = 0;
	if (self->m_count != 0) {
		ListNode *first = (self->m_sentinel != 0) ? self->m_sentinel->next : 0;
		void *val = first->value;
		if (val != 0) {
			pkt = val;
			SceNpCommonPs4_64BAC888(pkt);
		}
		if (self->m_count != 0) {
			ListNode *node = self->m_sentinel->next;
			node->next->prev = node->prev;
			node->prev->next = node->next;
			if (self->m_allocator != 0) {
				if (node->value != 0) {
					SceNpCommonPs4_93C97239(node->value);
				}
				SceNpCommonPs4_6B428829(self->m_allocator, node);
			}
			self->m_count--;
		}
		*outPkt = pkt;
		if (pkt != 0) {
			SceNpCommonPs4_64BAC888(pkt);
			SceNpCommonPs4_93C97239(pkt);
		}
	} else {
		*outPkt = 0;
	}
	SceNpCommonPs4_6BA5A164(mutex);
}

void ReceiveQueue::Clear() {
	void *mutex = m_mutex;
	SceNpCommonPs4_A2A8493B(mutex);
	PushRefList *list = reinterpret_cast<PushRefList *>(&m_sentinel);
	list->Clear();
	SceNpCommonPs4_6BA5A164(mutex);
}

/* ReceiveThread declared in np_push_internal.h */

ReceiveThread::ReceiveThread(void *session) {
	SceNpCommonPs4_04CBEB81(this);
	m_session = session;
}

ReceiveThread::~ReceiveThread() {
	SceNpCommonPs4_502309F4(this);
}

int ReceiveThread::Start() {
	WsThreadParam param;
	param.name = "SceNpPushReceive";
	param.stackSize = 0x2000;
	param.priority = 0x10000100;
	param.cpuAffinity = 0;
	return SceNpCommonPs4_C8F1844F(this, &param);
}

int ReceiveThread::Run() {
	static_cast<Session *>(m_session)->ReceiveMain();
	return 0;
}

void *ConnectionCreate(void) {
	void *raw = SceNpCommonPs4_0C922423(sizeof(Connection), GetAllocator());
	return (raw != 0) ? new (raw) Connection() : 0;
}

int ConnectionShutdown(void *conn, void *ctx, int reserved) {
	(void)reserved;
	return static_cast<Connection *>(conn)->Disconnect(ctx);
}

void RecvQueueInit(void *queue, void *mutex) {
	new (queue) ReceiveQueue(mutex);
}

void *ReceiveThreadCreate(void *mem, void *session) {
	return new (mem) ReceiveThread(session);
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
