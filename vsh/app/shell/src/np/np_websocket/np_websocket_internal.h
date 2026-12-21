/*
 * np_websocket_internal.h: internal types and interfaces for SceNpWebSocket
 * (3.650.011-CEX: 0x813FA7F8..0x81402D34, compiled at -O0).
 */
#ifndef NP_WEBSOCKET_INTERNAL_H
#define NP_WEBSOCKET_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <std/new>

#define NP_WS_ERROR_NOT_INITIALIZED		(-2141871872)	/* 0x8055A100 */
#define NP_WS_ERROR_INVALID_ARGUMENT		(-2141871869)	/* 0x8055A103 */
#define NP_WS_ERROR_OUT_OF_MEMORY		(-2141871868)	/* 0x8055A104 */
#define NP_WS_ERROR_INVALID_STATE		(-2141871867)	/* 0x8055A105 */
#define NP_WS_ERROR_ABORTED			(-2141871866)	/* 0x8055A106 */
#define NP_WS_ERROR_HTTP_FAILED			(-2141871864)	/* 0x8055A108 */
#define NP_WS_ERROR_PROTOCOL			(-2141871863)	/* 0x8055A109 */
#define NP_WS_ERROR_CONNECTION_CLOSED		(-2141871862)	/* 0x8055A10A */
#define NP_WS_ERROR_TIMEOUT			(-2141871861)	/* 0x8055A10B */
#define NP_WS_ERROR_HEADER_LIMIT		(-2141871860)	/* 0x8055A10C */
#define NP_WS_ERROR_SSL_ALREADY_INIT		(-2141871643)	/* 0x8055A1E5 */
#define NP_WS_ERROR_SSL_HANDSHAKE		(-2141871646)	/* 0x8055A1E2 */
#define NP_WS_ERROR_SSL_WRITE			(-2141871645)	/* 0x8055A1E3 */
#define NP_WS_ERROR_SSL_READ			(-2141871644)	/* 0x8055A1E4 */

#define NP_WS_MAX_HEADERS			32
#define NP_WS_HOST_LEN				0x80
#define NP_WS_PATH_LEN				0x100
#define NP_WS_ORIGIN_LEN			0x100
#define NP_WS_PROTOCOL_LEN			0x40
#define NP_WS_TEMP_BUF_SIZE			1024

struct NpWsAllocator {
	void *(*alloc)(SceSize size, void *user);
	void (*free)(void *ptr, void *user);
	void *(*realloc)(void *ptr, SceSize size, void *user);
	void *user;
};

extern "C" void SceNpCommonPs4_BB5282C8(void *ptr);
extern "C" void SceNpCommonPs4_A2A8493B(void *mutex);
extern "C" void SceNpCommonPs4_6BA5A164(void *mutex);

struct NpWsMutex {
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }

	void *m_vptr;
	int m_reserved[2];
};

class NpWsLockGuard {
public:
	explicit NpWsLockGuard(NpWsMutex *mutex);
	virtual ~NpWsLockGuard();
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }

private:
	NpWsMutex *m_mutex;
};

/* Public creation parameter block (52B = 0x34) */
struct NpWebSocketCreateParam {
	NpWsAllocator allocator;		/* +0x00 (16B) */
	int flags;				/* +0x10 */
	const char *host;			/* +0x14 */
	int scheme;				/* +0x18 */
	const char *path;			/* +0x1C */
	int port;				/* +0x20 */
	void *netPool;				/* +0x24 */
	const char *protocol;			/* +0x28 */
	const char *origin;			/* +0x2C */
	int keepaliveUsec;			/* +0x30 */
};

struct NpWebSocketConnection;

/* Forward declarations of internal classes */
class WsState;
class WsEventBase;
class WsCore;
class WsNetImplBase;
class WsNet;
class WsHttpHandshake;
class WsRecvStream;
class WsMessageBase;
class WsTextMessage;
class WsCloseMessage;

struct NpWsNetEpollEvent {
	unsigned int events;
	unsigned int reserved[7];
};

struct NpWsSockaddr {
	unsigned char len;
	unsigned char family;
	unsigned short port;
	unsigned int addr;
	unsigned char zero[8];
};

/* Base mutex/alloc helpers imported from libSceNpCommonPs4 */
extern "C" {
extern void *SceNpCommonPs4_AA980113(NpWsAllocator *allocator, SceSize size);
extern void *SceNpCommonPs4_67BBE5F9(NpWsAllocator *allocator, void *ptr, SceSize size);
extern int SceNpCommonPs4_6B428829(NpWsAllocator *allocator, void *ptr);
extern void *SceNpCommonPs4_0C922423(SceSize size, NpWsAllocator *allocator);
extern "C" void SceNpCommonPs4_BB5282C8(void *ptr);
extern NpWsMutex *SceNpCommonPs4_4266D870(NpWsMutex *mutex);
extern void SceNpCommonPs4_294F0B1A(NpWsMutex *mutex);
extern int SceNpCommonPs4_8AA7E995(NpWsMutex *mutex, const char *name, char recursive);
extern int SceNpCommonPs4_C78F5DF5(NpWsMutex *mutex);
extern int SceNpCommonPs4_63EED478(NpWsMutex *mutex);
extern int SceNpCommonPs4_F56B0EAB(unsigned long long *outUsec);
extern void SceNpCommonPs4_F50BD96A(int ret);
}

/* Forward declarations for internal filter/message classes */
class WsFilterBase;
class WsMessageBase;
class WsPingMessage;
class WsPongMessage;
class WsCloseMessage;
class WsTextMessage;
class WsOpenMessage;
class WsFrameEncoder;

/* Connection reference & lifecycle helpers (np_websocket_api.cpp) */
int npWsCreateConnection(const NpWebSocketCreateParam *param, NpWebSocketConnection **outConn);
int npWsDestroyConnection(NpWebSocketConnection *conn);
int npWsAcquireConnection(NpWebSocketConnection *conn, NpWebSocketConnection **outConn);
void npWsReleaseConnection(NpWebSocketConnection *conn);

/* Header & teardown helpers (np_websocket_core.cpp) */
int npWsClearHeaders(NpWebSocketConnection *conn);
int npWsAddHeader(NpWebSocketConnection *conn, const char *name, SceSize nameLen,
		  const char *value, SceSize valueLen);
int npWsRemoveHeader(NpWebSocketConnection *conn, const char *name, SceSize nameLen);
int npWsResetHeaders(NpWebSocketConnection *conn);
void npWsFreeConnection(NpWebSocketConnection *conn);
int npWsCloseConnection(NpWebSocketConnection *conn, int reason);

/* Common virtual base for WebSocket objects (vtable 0x81540334, D2 0x81456850) */
class WsObjectBase {
public:
	WsObjectBase() {}
	virtual ~WsObjectBase() {}
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
};

/* Core state machine (np_websocket_core.cpp, 84B) */
class WsCore : public WsObjectBase {
public:
	explicit WsCore(NpWsAllocator *allocator);
	virtual ~WsCore();
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }

	int Init(NpWebSocketConnection *conn);
	void Term();
	int Open(NpWebSocketConnection *conn, int flags, int timeout, int option);
	int Close();
	int Send(WsMessageBase *msg);
	int SendClose(WsMessageBase *msg);
	int Receive(int opcode, void *buf, SceSize bufSize, SceSize *outLen);
	int SetState(unsigned int stateIdx);
	int DispatchReceive(WsFilterBase *filter);
	int DispatchSend(WsFilterBase *filter, WsMessageBase *msg);
	int DispatchPong(const void *data, SceSize len);
	int DispatchClose(const void *data, SceSize len);
	int AddMessage(WsMessageBase *msg);
	int RemoveMessage(WsMessageBase *msg);
	int ClearMessages();

	NpWsAllocator *m_allocator;		/* +0x04 */
	NpWsMutex m_stateMutex;			/* +0x08 (12B) */
	int m_stateIndex;			/* +0x14 */
	WsState *m_states[5];			/* +0x18 */
	NpWebSocketConnection *m_conn;		/* +0x2C */
	WsEventBase *m_dispatcher;		/* +0x30 */
	int m_queueSentinel[6];			/* +0x34..+0x4B */
	WsMessageBase *m_queueHead;		/* +0x4C */
	WsMessageBase *m_queuePrev;		/* +0x50 */
};

/* Base state interface (16 virtual slots, vtables 0x81541A7C / 0x81541AC4) */
class WsState {
public:
	virtual ~WsState();						/* +0x00, +0x04 */
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual int Init(WsCore *core);					/* +0x08 */
	virtual int Term();						/* +0x0C */
	virtual int GetStateId() const;					/* +0x10 */
	virtual int OnReset();						/* +0x14 */
	virtual int OnConnect();					/* +0x18 */
	virtual int Open(NpWebSocketConnection *conn, int flags, int timeout, int option); /* +0x1C */
	virtual int OnClose();						/* +0x20 */
	virtual int OnError(WsCore *core);				/* +0x24 */
	virtual int OnReadable(NpWebSocketConnection *conn);		/* +0x28 */
	virtual int Close();						/* +0x2C */
	virtual int Send(WsCore *core, WsMessageBase *msg);		/* +0x30 */
	virtual int SendClose(WsCore *core, WsMessageBase *msg);	/* +0x34 */
	virtual int OnWritable(WsCore *core);				/* +0x38 */
	virtual int Receive(WsCore *core, int opcode, void *buf, SceSize bufSize, SceSize *outLen); /* +0x3C */
};

/* Network transport interface base (vtable 0x81541DF4, 38 slots) */
class WsNetInterface {
public:
	WsNetInterface() {}
	virtual ~WsNetInterface() {}
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual int Init() { return 0; }
	virtual int Term() { return 0; }
	virtual int ResolverCreate(const char *name) { (void)name; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int ResolverStartNtoa(int rid, const char *hostname, void *addr,
				      int timeout, int retry, int flags) {
		(void)rid; (void)hostname; (void)addr; (void)timeout; (void)retry; (void)flags;
		return NP_WS_ERROR_NOT_INITIALIZED;
	}
	virtual int ResolverDestroy(int rid) { (void)rid; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int ResolverAbort(int rid, int flags) { (void)rid; (void)flags; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual const char *InetNtop(int af, const void *src, char *dst, unsigned int size) {
		(void)af; (void)src; (void)dst; (void)size; return NULL;
	}
	virtual int InetPton(int af, const char *src, void *dst) {
		(void)af; (void)src; (void)dst; return NP_WS_ERROR_NOT_INITIALIZED;
	}
	virtual int SocketCreate(const char *name) { (void)name; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SocketShutdown(int sock, int how) { (void)sock; (void)how; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SocketClose(int sock) { (void)sock; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SocketAbort(int sock, int flags) { (void)sock; (void)flags; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SetSockOpt(int sock, int level, int optname,
			       const void *optval, unsigned int optlen) {
		(void)sock; (void)level; (void)optname; (void)optval; (void)optlen;
		return NP_WS_ERROR_NOT_INITIALIZED;
	}
	virtual int GetSockOpt(int sock, int level, int optname,
			       void *optval, unsigned int *optlen) {
		(void)sock; (void)level; (void)optname; (void)optval; (void)optlen;
		return NP_WS_ERROR_NOT_INITIALIZED;
	}
	virtual int Connect(int sock, const void *name, unsigned int namelen) {
		(void)sock; (void)name; (void)namelen; return NP_WS_ERROR_NOT_INITIALIZED;
	}
	virtual int Recv(int sock, void *buf, unsigned int len, int flags) {
		(void)sock; (void)buf; (void)len; (void)flags; return NP_WS_ERROR_NOT_INITIALIZED;
	}
	virtual int Send(int sock, const void *msg, unsigned int len, int flags) {
		(void)sock; (void)msg; (void)len; (void)flags; return NP_WS_ERROR_NOT_INITIALIZED;
	}
	virtual int SslInit(int poolId, int reserved) { (void)poolId; (void)reserved; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SslTerm(int ctxId) { (void)ctxId; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SslConnect(int ctxId) { (void)ctxId; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SslRead(int ctxId, void *buf, int len) { (void)ctxId; (void)buf; (void)len; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SslHasPending(int ctxId, bool *outHasPending) { (void)ctxId; (void)outHasPending; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SslWrite(int ctxId, const void *buf, int len) { (void)ctxId; (void)buf; (void)len; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SslClose(int ctxId) { (void)ctxId; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int SslSetOption(int ctxId, int option) { (void)ctxId; (void)option; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int EpollCreate(const char *name) { (void)name; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int EpollDestroy(int eid) { (void)eid; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int EpollAbort(int eid, int flags) { (void)eid; (void)flags; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int EpollControl(int eid, int op, int id, NpWsNetEpollEvent *event) {
		(void)eid; (void)op; (void)id; (void)event; return NP_WS_ERROR_NOT_INITIALIZED;
	}
	virtual int EpollWait(int eid, NpWsNetEpollEvent *events, int maxevents, int timeout) {
		(void)eid; (void)events; (void)maxevents; (void)timeout; return NP_WS_ERROR_NOT_INITIALIZED;
	}
	virtual unsigned long long Htonll(unsigned long long value) { (void)value; return 0ULL; }
	virtual unsigned int Htonl(unsigned int value) { (void)value; return 0u; }
	virtual unsigned short Htons(unsigned short value) { (void)value; return 0; }
	virtual unsigned long long Ntohll(unsigned long long value) { (void)value; return 0ULL; }
	virtual unsigned int Ntohl(unsigned int value) { (void)value; return 0u; }
	virtual unsigned short Ntohs(unsigned short value) { (void)value; return 0; }
};

/* Network transport base interface (vtable 0x81541E94, 38 slots) */
class WsNetImplBase : public WsNetInterface {
public:
	explicit WsNetImplBase(NpWsAllocator *allocator);
	virtual ~WsNetImplBase();
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual int Init();
	virtual int Term();
	int IsInitialized() const;
	virtual int ResolverCreate(const char *name);
	virtual int ResolverStartNtoa(int rid, const char *hostname, void *addr,
				      int timeout, int retry, int flags);
	virtual int ResolverDestroy(int rid);
	virtual int ResolverAbort(int rid, int flags);
	virtual const char *InetNtop(int af, const void *src, char *dst, unsigned int size);
	virtual int InetPton(int af, const char *src, void *dst);
	virtual int SocketCreate(const char *name);
	virtual int SocketShutdown(int sock, int how);
	virtual int SocketClose(int sock);
	virtual int SocketAbort(int sock, int flags);
	virtual int SetSockOpt(int sock, int level, int optname,
			       const void *optval, unsigned int optlen);
	virtual int GetSockOpt(int sock, int level, int optname,
			       void *optval, unsigned int *optlen);
	virtual int Connect(int sock, const void *name, unsigned int namelen);
	virtual int Recv(int sock, void *buf, unsigned int len, int flags);
	virtual int Send(int sock, const void *msg, unsigned int len, int flags);
	virtual int SslInit(int poolId, int reserved);
	virtual int SslTerm(int ctxId);
	virtual int SslConnect(int ctxId);
	virtual int SslRead(int ctxId, void *buf, int len);
	virtual int SslHasPending(int ctxId, bool *outHasPending);
	virtual int SslWrite(int ctxId, const void *buf, int len);
	virtual int SslClose(int ctxId);
	virtual int SslSetOption(int ctxId, int option);
	virtual int EpollCreate(const char *name);
	virtual int EpollDestroy(int eid);
	virtual int EpollAbort(int eid, int flags);
	virtual int EpollControl(int eid, int op, int id, NpWsNetEpollEvent *event);
	virtual int EpollWait(int eid, NpWsNetEpollEvent *events, int maxevents, int timeout);
	virtual unsigned long long Htonll(unsigned long long value);
	virtual unsigned int Htonl(unsigned int value);
	virtual unsigned short Htons(unsigned short value);
	virtual unsigned long long Ntohll(unsigned long long value);
	virtual unsigned int Ntohl(unsigned int value);
	virtual unsigned short Ntohs(unsigned short value);

	NpWsMutex m_mutex;			/* +0x04 (12B) */
	bool m_initialized;			/* +0x10 */
};

/* Network wrapper (76B, vtable 0x81541D7C, 28 slots) */
class WsNet {
public:
	explicit WsNet(WsNetImplBase *impl);
	virtual ~WsNet();
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }

	int Init(int poolId, int sslPoolId);
	int Term();

	virtual int SetNonBlocking(int nonBlocking);
	virtual int GetLastError();
	virtual int CancelAll();
	virtual int ResetCancel();
	virtual int CreateResolver();
	virtual int Connect(const char *host, int timeout, int retry);
	virtual int DestroyResolver();
	virtual int CreateSocket();
	virtual int OpenConnection(const char *host, unsigned short port, int scheme, int sslCtx);
	virtual int ShutdownSocket();
	virtual int CloseSocket();
	virtual int Recv(void *buf, SceSize len);
	virtual int HasPendingData(bool *outHasPending);
	virtual int Send(const void *buf, SceSize len);
	virtual int CreateEpoll(const char *name);
	virtual int DestroyEpoll(int eid);
	virtual int AddRecvEpollEvent(int eid, NpWsNetEpollEvent *event, int op);
	virtual int AddSendEpollEvent(int eid, NpWsNetEpollEvent *event, int op);
	virtual int WaitEpoll(int eid, NpWsNetEpollEvent *events, int maxevents, int timeout);
	virtual int AbortEpoll(int eid);
	virtual unsigned long long Htonll(unsigned long long value);
	virtual unsigned int Htonl(unsigned int value);
	virtual unsigned short Htons(unsigned short value);
	virtual unsigned long long Ntohll(unsigned long long value);
	virtual unsigned int Ntohl(unsigned int value);
	virtual unsigned short Ntohs(unsigned short value);

	WsNetImplBase *m_impl;			/* +0x04 */
	int m_cancelled;			/* +0x08 */
	int m_nonBlocking;			/* +0x0C */
	int m_resolverId;			/* +0x10 */
	int m_socketId;				/* +0x14 */
	int m_sslCtxId;				/* +0x18 */
	NpWsMutex m_mutex;			/* +0x1C (12B) */
	int m_netPoolId;			/* +0x28 */
	int m_sslPoolId;			/* +0x2C */
	int m_scheme;				/* +0x30 */
	int m_useSsl;				/* +0x34 */
	int m_sslOpt;				/* +0x38 */
	NpWsSockaddr m_addr;			/* +0x3C (16B) */

private:
	int CheckCancelled();
};

/* HTTP upgrade handshake (2192B) */
class WsHttpHandshake {
public:
	WsHttpHandshake();
	virtual ~WsHttpHandshake();
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }

	int m_reserved[547];			/* +0x04 */
};

struct WsParsedFrame {
	int opcode;				/* +0x00 */
	int fin;				/* +0x04 */
	int masked;				/* +0x08 */
	unsigned int maskKey;			/* +0x0C */
	SceSize payloadLen;			/* +0x10 */
	const unsigned char *start;		/* +0x14 */
	const unsigned char *payload;		/* +0x18 */
	const unsigned char *end;		/* +0x1C */
};

struct WsCtrlFrame {
	int opcode;				/* +0x00 */
	SceSize len;				/* +0x04 */
	unsigned char body[125];		/* +0x08 */
};

/* Receive stream (160B) */
class WsRecvStream {
public:
	WsRecvStream(NpWsAllocator *allocator, void *netPool, WsNet *net);
	virtual ~WsRecvStream();
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }

	int Init();
	void Term();

	int Append(const void *src, SceSize len);
	int HasData() const;
	int GetMessage(SceSize outBufCap, unsigned char *outBuf,
		       int *outOpcode, SceSize *outLen, int *outIsCtrl,
		       WsCtrlFrame *outCtrlFrame);
	static int UnmaskCopy(unsigned char *dst, const unsigned char *src,
			      SceSize len, unsigned int maskKey);

	WsNet *m_net;				/* +0x04 */
	NpWsAllocator *m_allocator;		/* +0x08 */
	SceSize m_bufSize;			/* +0x0C */
	unsigned char *m_buf;			/* +0x10 */
	SceSize m_writeIndex;			/* +0x14 */
	SceSize m_readIndex;			/* +0x18 */
	unsigned char m_ctrlScratch[0x80];	/* +0x1C */
	int m_hasData;				/* +0x9C */

private:
	void CompactBuffer();
	void RemoveFrame(const WsParsedFrame *frame);
	int ParseFrame(int frameIndex, const unsigned char *buf,
		       SceSize totalLen, WsParsedFrame *outFrame);
	int IsControlOpcode(int opcode);
	int SeekFrameIndex(int frameIndex, const unsigned char *buf,
			   SceSize totalLen, SceSize *outOffset);
	int SkipOneFrame(SceSize offset, SceSize *outNextOffset,
			 const unsigned char *buf, SceSize totalLen);
	int ParseFin(const unsigned char *buf, SceSize totalLen,
		     SceSize offset, int *outFin);
	int ParseRsv(const unsigned char *buf, SceSize totalLen,
		     SceSize offset, unsigned char *outRsv1,
		     unsigned char *outRsv2, unsigned char *outRsv3);
	int ParseOpcode(const unsigned char *buf, SceSize totalLen,
			SceSize offset, int *outOpcode);
	int ParseMaskFlag(const unsigned char *buf, SceSize totalLen,
			  SceSize offset, int *outMasked);
	int ParsePayloadLen(const unsigned char *buf, SceSize totalLen,
			    SceSize offset, unsigned long long *outPayloadLen,
			    int *outLenCode);
	int ParseMaskKey(const unsigned char *buf, SceSize totalLen,
			 SceSize offset, unsigned long long payloadLen,
			 int lenCode, unsigned int *outMaskKey);
};

/* 0x813FE2A8..0x813FE764 - Outgoing/incoming frame messages live in np_websocket_filters.cpp */

/* Full WebSocket connection object (1144B = 0x478) */
struct NpWebSocketConnection {
	int refCount;				/* +0x000 */
	int destroyed;				/* +0x004 */
	int closing;				/* +0x008 */
	int aborted;				/* +0x00C */
	int stateFlags;				/* +0x010 */
	NpWebSocketCreateParam param;		/* +0x014 (0x34) */
	char host[NP_WS_HOST_LEN + 1];		/* +0x048 */
	char path[NP_WS_PATH_LEN + 1];		/* +0x0C9 */
	char origin[NP_WS_ORIGIN_LEN + 1];	/* +0x1CA */
	char protocol[NP_WS_PROTOCOL_LEN + 1];	/* +0x2CB */
	NpWsMutex *mutex;			/* +0x30C */
	int sockA;				/* +0x310 */
	int sockB;				/* +0x314 */
	NpWsAllocator allocator;		/* +0x318 (16B) */
	int resolveRetry;			/* +0x328 */
	int resolveTimeout;			/* +0x32C */
	int recvTimeoutMs;			/* +0x330 */
	int sendTimeoutMs;			/* +0x334 */
	int headerCount;			/* +0x338 */
	char *headerNames[NP_WS_MAX_HEADERS];	/* +0x33C */
	char *headerValues[NP_WS_MAX_HEADERS];	/* +0x3BC */
	WsCore *core;				/* +0x43C */
	WsNet *net;				/* +0x440 */
	WsHttpHandshake *http;			/* +0x444 */
	WsRecvStream *recvStream;		/* +0x448 */
	void *tempBuf;				/* +0x44C */
	SceSize tempBufSize;			/* +0x450 */
	SceSize tempDataLen;			/* +0x454 */
	unsigned long long lastClockUsec;	/* +0x458 */
	void *recvBuf;				/* +0x460 */
	SceSize recvBufSize;			/* +0x464 */
	SceSize *recvOutLen;			/* +0x468 */
	int *recvOpcodePtr;			/* +0x46C */
	int recvDone;				/* +0x470 */
	int recvStatus;				/* +0x474 */
};

/* Public C-style API (0x813FA7F8..0x813FACF0) */
int npWebSocketCreate(const NpWebSocketCreateParam *param, NpWebSocketConnection **outConn);
int npWebSocketDestroy(NpWebSocketConnection *conn);
int npWebSocketAddHeader(NpWebSocketConnection *conn, const char *name, SceSize nameLen,
			 const char *value, SceSize valueLen);
int npWebSocketResetHeaders(NpWebSocketConnection *conn);
int npWebSocketGetResponseHeader(NpWebSocketConnection *conn, const char *name,
				 const char **outValue, SceSize *outValueLen);
int npWebSocketOpen(NpWebSocketConnection *conn);
int npWebSocketSend(NpWebSocketConnection *conn, const void *data, SceSize size);
int npWebSocketSendClose(NpWebSocketConnection *conn);
int npWebSocketReceive(NpWebSocketConnection *conn, int *outOpcode, void *buf,
		       SceSize bufSize, SceSize *outLen);

/* Filter pipeline builder & HTTP handshake filter (np_websocket_filters.cpp) */
class WsFilterPipelineBase {
public:
	explicit WsFilterPipelineBase(NpWsAllocator *allocator);
	virtual ~WsFilterPipelineBase();
	virtual int Init(NpWebSocketConnection *conn) = 0;
	virtual void Term();
	virtual int Execute(WsMessageBase *msg);

	int m_reserved;				/* +0x04 */
	WsFilterBase *m_head;			/* +0x08 */
	NpWsAllocator *m_allocator;		/* +0x0C */
};

class WsFilterInterface {
public:
	WsFilterInterface() {}
	virtual ~WsFilterInterface() {}
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual int VisitPing(WsPingMessage *msg, int status) { (void)msg; (void)status; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int VisitPong(WsPongMessage *msg, int status) { (void)msg; (void)status; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int VisitClose(WsCloseMessage *msg, int status) { (void)msg; (void)status; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int VisitText(WsTextMessage *msg, int status) { (void)msg; (void)status; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int VisitOpen(WsOpenMessage *msg, int status) { (void)msg; (void)status; return NP_WS_ERROR_NOT_INITIALIZED; }
	virtual int Forward(WsMessageBase *msg, int status) { (void)msg; (void)status; return NP_WS_ERROR_NOT_INITIALIZED; }
};

class WsFilterBase : public WsFilterInterface {
public:
	WsFilterBase();
	virtual ~WsFilterBase();
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual int VisitPing(WsPingMessage *msg, int status);
	virtual int VisitPong(WsPongMessage *msg, int status);
	virtual int VisitClose(WsCloseMessage *msg, int status);
	virtual int VisitText(WsTextMessage *msg, int status);
	virtual int VisitOpen(WsOpenMessage *msg, int status);
	virtual int Forward(WsMessageBase *msg, int status);
	virtual int OnAttach();
	virtual void OnInit();
	virtual void OnDetach();

	void SetNext(WsFilterBase *next) { m_next = next; }
	void SetCore(WsCore *core) { m_conn = (core != NULL) ? core->m_conn : NULL; }
	int AttachChain(WsCore *core) {
		int ret = 0;
		int r = OnAttach();
		if (r < 0)
			ret = r;
		SetCore(core);
		if (m_next != NULL) {
			r = m_next->AttachChain(core);
			if (r < 0)
				ret = r;
		}
		return ret;
	}
	void InitChain() {
		OnInit();
		if (m_next != NULL)
			m_next->InitChain();
	}
	void DetachChain() {
		OnDetach();
		if (m_next != NULL)
			m_next->DetachChain();
	}

	WsFilterBase *m_next;			/* +0x04 */
	NpWebSocketConnection *m_conn;		/* +0x08 */
	int m_reserved;				/* +0x0C */
};

class WsEventBase {
public:
	WsEventBase() {}
	virtual ~WsEventBase() {}
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual int Accept(WsFilterBase *filter) { (void)filter; return 0; }
};

class WsMessageBase : public WsEventBase {
public:
	explicit WsMessageBase(NpWebSocketConnection *conn);
	virtual ~WsMessageBase();
	virtual int GetEncodedBuffer(void **outBuf, SceSize *outSize);
	virtual int GetPayload(const void **outBuf, SceSize *outSize);
	NpWebSocketConnection *GetConnection() const;
	void *GetEncodedBuf() const { return m_encodedBuf; }
	SceSize GetEncodedLen() const { return m_encodedLen; }
	void SetEncodedLen(SceSize len) { m_encodedLen = len; }

	NpWebSocketConnection *m_conn;		/* +0x04 */
	NpWsAllocator *m_allocator;		/* +0x08 */
	void *m_encodedBuf;			/* +0x0C */
	SceSize m_encodedBufSize;		/* +0x10 */
	SceSize m_encodedLen;			/* +0x14 */
	WsMessageBase *m_next;			/* +0x18 */
	WsMessageBase *m_prev;			/* +0x1C */
};

class WsPingMessage : public WsMessageBase {
public:
	explicit WsPingMessage(NpWebSocketConnection *conn);
	virtual ~WsPingMessage();
	virtual int Accept(WsFilterBase *filter);
	virtual int GetPayload(const void **outBuf, SceSize *outSize);
	int SetData(const void *data, SceSize size);

	unsigned char m_payload[128];		/* +0x20 */
	SceSize m_payloadLen;			/* +0xA0 */
};

class WsPongMessage : public WsMessageBase {
public:
	explicit WsPongMessage(NpWebSocketConnection *conn);
	virtual ~WsPongMessage();
	virtual int Accept(WsFilterBase *filter);
	virtual int GetPayload(const void **outBuf, SceSize *outSize);
	int SetData(const void *data, SceSize size);

	unsigned char m_payload[128];		/* +0x20 */
	SceSize m_payloadLen;			/* +0xA0 */
};

class WsCloseMessage : public WsMessageBase {
public:
	explicit WsCloseMessage(NpWebSocketConnection *conn);
	virtual ~WsCloseMessage();
	virtual int Accept(WsFilterBase *filter);
	virtual int GetPayload(const void **outBuf, SceSize *outSize);
	int SetData(const void *data, SceSize size);

	unsigned char m_payload[128];		/* +0x20 */
	SceSize m_payloadLen;			/* +0xA0 */
};

class WsTextMessage : public WsMessageBase {
public:
	explicit WsTextMessage(NpWebSocketConnection *conn);
	virtual ~WsTextMessage();
	virtual int Accept(WsFilterBase *filter);
	virtual int GetPayload(const void **outBuf, SceSize *outSize);

	int SetText(const char *text, SceSize maxLen);

	const char *m_text;			/* +0x20 */
	SceSize m_textLen;			/* +0x24 */
};

class WsOpenMessage : public WsEventBase {
public:
	explicit WsOpenMessage(NpWebSocketConnection *conn);
	virtual ~WsOpenMessage();
	virtual int Accept(WsFilterBase *filter);

	NpWebSocketConnection *m_conn;		/* +0x04 */
};

class WsFrameEncoder {
public:
	WsFrameEncoder();
	virtual ~WsFrameEncoder();

	SceSize CalcFrameSize(SceSize payloadLen);
	int Encode(WsNet *net, unsigned char *dst, SceSize dstCap,
		   unsigned char opcode, const void *payload,
		   SceSize payloadLen, SceSize *outWritten);
};

/* HTTP handshake helper methods (np_websocket_http.cpp) */
struct WsHttpHandshakeData;
int wsHttpBuildRequest(WsHttpHandshakeData *http, const char *host, const char *path,
		       const char *origin, const char *protocol,
		       char *dst, SceSize dstSize);
int wsHttpFinalizeRequest(WsHttpHandshakeData *http, char *dst, SceSize dstSize);
int wsHttpFindHeaderEnd(WsHttpHandshakeData *http);
int wsHttpParseStatusCode(WsHttpHandshakeData *http);
int wsHttpFindResponseHeader(WsHttpHandshakeData *http, const char *name,
			     const char **outValue, SceSize *outLen);
int wsHttpVerifyResponse(WsHttpHandshakeData *http);
int npWsHttpReset(WsHttpHandshake *http);
int npWsHttpAppendHeader(WsHttpHandshake *http, const char *name, const char *value,
			 char *dst, SceSize dstSize);
int npWsHttpPrepareRecv(WsHttpHandshake *http);
int npWsHttpGetRecvBuffer(WsHttpHandshake *http, void **outBuf, SceSize *outSize);
int npWsHttpFinishRecv(WsHttpHandshake *http);
int npWsHttpCheckUpgrade(WsHttpHandshake *http);
int npWsHttpReadStatus(WsHttpHandshake *http, int *outCode, int *outA, int *outB);

class WsFilterBase;

class WsConcreteState : public WsState {
public:
	WsConcreteState(NpWsAllocator *alloc, int stateId);
	virtual ~WsConcreteState();
	virtual int Term();
	virtual int GetStateId() const;
	virtual int OnConnect();
	virtual int Open(NpWebSocketConnection *conn, int flags, int timeout, int option);
	virtual int OnClose();
	virtual int OnReadable(NpWebSocketConnection *conn);

	int ClearFilters();
	void SetAllocator(NpWsAllocator *alloc) { m_allocator = alloc; }

protected:
	NpWsAllocator *m_allocator;
	WsCore *m_core;
	WsFilterBase *m_head;
	int m_stateId;
};

class WsStateIdle : public WsConcreteState {
public:
	explicit WsStateIdle(NpWsAllocator *alloc);
	virtual int Init(WsCore *core);
};

class WsStateResolving : public WsConcreteState {
public:
	explicit WsStateResolving(NpWsAllocator *alloc);
	virtual int Init(WsCore *core);
	virtual int OnClose();
	virtual int OnWritable(WsCore *core);
};

class WsStateHandshaking : public WsConcreteState {
public:
	explicit WsStateHandshaking(NpWsAllocator *alloc);
	virtual int Init(WsCore *core);
};

class WsStateConnected : public WsConcreteState {
public:
	explicit WsStateConnected(NpWsAllocator *alloc);
	virtual int Init(WsCore *core);
	virtual int OnError(WsCore *core);
	virtual int Send(WsCore *core, WsMessageBase *msg);
	virtual int OnWritable(WsCore *core);
};

class WsStateClosing : public WsConcreteState {
public:
	explicit WsStateClosing(NpWsAllocator *alloc);
	virtual int Init(WsCore *core);
	virtual int Send(WsCore *core, WsMessageBase *msg);
	virtual int OnWritable(WsCore *core);
};

#endif /* NP_WEBSOCKET_INTERNAL_H */
