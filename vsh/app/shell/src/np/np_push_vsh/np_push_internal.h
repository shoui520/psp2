/*
 * np_push_internal.h
 * Internal declarations for SceShell np_push_vsh subsystem.
 */
#ifndef NP_PUSH_INTERNAL_H
#define NP_PUSH_INTERNAL_H

#if defined(FW_TYPE_CEX)
#define NP_PUSH_BUILD_ID "J01509657"
#else
#define NP_PUSH_BUILD_ID "J01509658"
#endif

#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <np/np_npid.h>
#include <std/new>

#ifdef __cplusplus
extern "C" {
#endif

extern int sceNpCommonGetNpEnviroment(char *env);
extern void SceNpCommonPs4_F50BD96A(int ret);

/* Heap / Allocator helpers in SceNpCommonPs4 */
extern int SceNpCommonPs4_39CF37A2(void *heap, SceSize size, const char *name);
extern int SceNpCommonPs4_C52C787A(void *heap);
extern void SceNpCommonPs4_EDB4C46E(void *heap, void *allocator);
extern void SceNpCommonPs4_5A6F85BC(void *heap, SceInt32 errCode, void *allocator);
extern void *SceNpCommonPs4_EB6E37A8(void *heap, SceSize size);
extern void SceNpCommonPs4_1514F370(void *heap, void *ptr);
extern void *SceNpCommonPs4_0C922423(SceSize size, void *allocator);

/* Mutex / RefCount / Thread / Queue helpers in SceNpCommonPs4 */
extern void *SceNpCommonPs4_4266D870(void *mutex);
extern int SceNpCommonPs4_8AA7E995(void *mutex, const char *name, char recursive);
extern int SceNpCommonPs4_63EED478(void *mutex);
extern int SceNpCommonPs4_A2A8493B(void *mutex);
extern int SceNpCommonPs4_6BA5A164(void *mutex);
extern void *SceNpCommonPs4_64BAC888(void *obj);
extern void SceNpCommonPs4_93C97239(void *obj);
extern void SceNpCommonPs4_7A30E24E(void *obj);
extern int SceNpCommonPs4_DC7BB7F1(void *obj);
extern void SceNpCommonPs4_941B0290(void *obj);
extern void SceNpCommonPs4_6B428829(void *allocator, void *ptr);
extern void *SceNpCommonPs4_AA980113(void *allocator, SceSize size);
extern void SceNpCommonPs4_294F0B1A(void *obj);
extern void SceNpCommonPs4_BB5282C8(void *obj);
extern void *SceNpCommonPs4_D0787194(void *dst, const void *src);
extern void SceNpCommonPs4_1543D7EE(void *str);
extern int SceNpCommonPs4_741F88FE(void *refCount);
extern int SceNpCommonPs4_C78F5DF5(void *mutex);
extern int SceNpCommonPs4_ED3D9A81(void *callout, int timeoutMs, void *handler);

/* HTTP client in SceNpCommonPs4 */
extern void *SceNpCommonPs4_53D6E2C9(void *mem, void *allocator);
extern int SceNpCommonPs4_100E042E(void *client, int timeoutMs, int option);

/* Callout context in SceNpCommonPs4 / SceNpCommon */
extern void *SceNpCommonPs4_326EF8D2(void *mem);
extern int SceNpCommon_659ED07E(void);
extern int SceNpCommonPs4_70073BD1(void *ctx, int priority);

/* Event queue / Thread helpers */
extern void *SceNpCommonPs4_7E37A6BF(void *mem, void *allocator);
extern void SceNpCommonPs4_3311DD67(void *queue);
extern int SceNpCommonPs4_EDE54448(void *queue, const char *name, SceSize elemSize, int capacity);
extern int SceNpCommonPs4_3A4163FD(void *queue, void *cmd);
extern int SceNpCommonPs4_38E19C68(void *queue, void *cmd, SceSize elemSize, int timeout);
extern int SceNpCommonPs4_F634B111(void *queue, void *outCmd, SceSize elemSize, int timeout);
extern int SceNpCommonPs4_6C3B5D0F(void *queue, void *outCmd, SceSize elemSize);
extern int SceNpCommonPs4_04CBEB81(void *thread);
extern void SceNpCommonPs4_502309F4(void *thread);
extern int SceNpCommonPs4_C8F1844F(void *thread, const void *param);
extern int SceNpCommonPs4_1CC3A645(void *obj, void *calloutCtx);
extern int SceNpCommonPs4_2C0585AD(void *thread, int *outExit);
extern int SceNpCommonPs4_8CBDFDB7(void *thread);

#ifdef __cplusplus
}
#endif

#define NP_PUSH_ERROR_ALREADY_INITIALIZED ((int)0x8055A201u)
#define NP_PUSH_ERROR_NOT_INITIALIZED     ((int)0x8055A202u)
#define NP_PUSH_ERROR_OUT_OF_MEMORY       ((int)0x8055A204u)
#define NP_PUSH_ERROR_ALREADY_STARTED     ((int)0x8055A208u)
#define NP_PUSH_ERROR_NO_DATA             ((int)0x8055A218u)

#define NP_PUSH_ASSERT(fn, file, line, expr) \
	do { \
		if (!(expr)) { \
			SceNpCommonPs4_F50BD96A(sceClibPrintf( \
				"Assertion in %s(%s:%d): %s(%s)\n", \
				(fn), (file), (line), "ASSERT", #expr)); \
		} \
	} while (0)

namespace sce {
namespace Np {
namespace Push {

#define NP_PUSH_OPERATOR_DELETE \
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); } \
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }

struct ProtocolVersion {
	NP_PUSH_OPERATOR_DELETE
	virtual ~ProtocolVersion() {}
	SceUInt32 version;
	char str[8];

	ProtocolVersion();
	ProtocolVersion(SceUInt32 ver);
	bool operator==(const ProtocolVersion &rhs) const;
};

struct ProtocolConfig {
	const char *env;
	SceUInt32 serverAddrVer;
	bool serverAddrIsBeta;
	SceUInt32 pushVer;
	bool pushIsBeta;
};

/* Heap / Net / Callout helpers */
int InitHeap(SceSize size);
void TermHeap(void);
void *GetAllocator(void);
void *GetAllocatorWithError(void);
void *HeapAlloc(SceSize size);
void HeapFree(void *ptr);

int InitNet(void);
void TermNet(void);
void *GetNpHttpClient(void);

int InitCallout(void);
void TermCallout(void);
void *GetCalloutContext(void);

ProtocolVersion GetServerAddrProtocolVersion(bool *isBeta);
ProtocolVersion GetPushProtocolVersion(bool *isBeta);

int InitService(void);
int TermService(void);

class CalloutHandlerBase {
public:
	CalloutHandlerBase() {}
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual ~CalloutHandlerBase() {}
};

class CalloutHandler {
public:
	virtual ~CalloutHandler() {}
	virtual void OnCallout(void) = 0;
};

class Ctl;
class Dispatcher;

Ctl *GetCtlInstance(void);
int InitCtlInstance(void);
void TermCtlInstance(void);
bool CtlIsStarted(Ctl *ctl);
int CtlStart(Ctl *ctl);
void CtlStop(Ctl *ctl);

Dispatcher *GetDispatcherInstance(void);
int InitDispatcherInstance(void);
void TermDispatcherInstance(void);

struct PushListNode {
	PushListNode *prev;
	PushListNode *next;
	void *value;
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
};

struct PushRefList {
	PushListNode *sentinel;
	SceUInt32 count;
	void *allocator;

	void Init(void) {
		sentinel = 0;
		count = 0;
		allocator = GetAllocator();
	}

	bool EnsureSentinel(void) {
		if (sentinel != 0) {
			return true;
		}
		if (allocator == 0) {
			return false;
		}
		PushListNode *node = static_cast<PushListNode *>(SceNpCommonPs4_0C922423(sizeof(PushListNode), allocator));
		if (node == 0) {
			return false;
		}
		node->prev = node;
		node->next = node;
		node->value = 0;
		sentinel = node;
		return true;
	}

	template <int Tag, bool ReleaseObj>
	__attribute__((noinline)) PushListNode *EraseTyped(PushListNode *const *at) {
		PushListNode *node = *at;
		PushListNode *next = node->next;
		if (node == sentinel) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"erase",
				"../../../../../app/common/src/np/include/np_common_ps4/npext/list.h",
				364,
				"HALT_ASSERT",
				"at != end()"));
		}
		node->next->prev = node->prev;
		node->prev->next = node->next;
		if (allocator != 0) {
			if (ReleaseObj && node->value != 0) {
				SceNpCommonPs4_93C97239(node->value);
			}
			SceNpCommonPs4_6B428829(allocator, node);
		}
		count--;
		return next;
	}

	static __attribute__((noinline)) void PushBackPtr(PushListNode **outNode, PushRefList *list, void *const *valPtr) {
		if (list->sentinel == 0) {
			PushListNode *head = 0;
			if (list->allocator != 0) {
				void *raw = SceNpCommonPs4_AA980113(list->allocator, sizeof(PushListNode));
				if (raw != 0) {
					PushListNode *n = new (raw) PushListNode;
					if (n != 0) {
						n->value = 0;
						head = n;
					}
				}
			}
			list->sentinel = head;
			if (head == 0) {
				*outNode = 0;
				return;
			}
			head->prev = head;
			head->next = head;
		}
		void *val = *valPtr;
		PushListNode *node = 0;
		if (list->allocator != 0) {
			void *raw = SceNpCommonPs4_AA980113(list->allocator, sizeof(PushListNode));
			if (raw != 0) {
				PushListNode *n = new (raw) PushListNode;
				if (n != 0) {
					n->value = val;
					node = n;
				}
			}
		}
		if (node == 0) {
			*outNode = 0;
			return;
		}
		PushListNode *head = list->sentinel;
		node->prev = head->prev;
		node->next = head;
		head->prev->next = node;
		head->prev = node;
		list->count++;
		*outNode = node;
	}

	static __attribute__((noinline)) void PushBackRef(PushListNode **outNode, PushRefList *list, void *const *valPtr) {
		if (list->sentinel == 0) {
			PushListNode *head = 0;
			if (list->allocator != 0) {
				void *raw = SceNpCommonPs4_AA980113(list->allocator, sizeof(PushListNode));
				if (raw != 0) {
					PushListNode *n = new (raw) PushListNode;
					if (n != 0) {
						n->value = 0;
						head = n;
					}
				}
			}
			list->sentinel = head;
			if (head == 0) {
				*outNode = 0;
				return;
			}
			head->prev = head;
			head->next = head;
		}
		void *val = *valPtr;
		if (val != 0) {
			SceNpCommonPs4_64BAC888(val);
		}
		PushListNode *node = 0;
		if (list->allocator != 0) {
			void *raw = SceNpCommonPs4_AA980113(list->allocator, sizeof(PushListNode));
			if (raw != 0) {
				PushListNode *n = new (raw) PushListNode;
				if (n != 0) {
					n->value = val;
					if (val != 0) {
						SceNpCommonPs4_64BAC888(val);
					}
					node = n;
				}
			}
		}
		if (val != 0) {
			SceNpCommonPs4_93C97239(val);
		}
		if (node == 0) {
			*outNode = 0;
			return;
		}
		node->prev = list->sentinel->prev;
		node->next = list->sentinel;
		list->sentinel->prev->next = node;
		list->sentinel->prev = node;
		list->count++;
		*outNode = node;
	}

	PushListNode *PushBack(void *val) {
		PushListNode *out = 0;
		PushBackRef(&out, this, &val);
		return out;
	}

	void Erase(PushListNode *node, bool releaseValue) {
		if (node == 0 || sentinel == 0 || node == sentinel) {
			return;
		}
		node->prev->next = node->next;
		node->next->prev = node->prev;
		if (allocator != 0) {
			if (releaseValue && node->value != 0) {
				SceNpCommonPs4_93C97239(node->value);
			}
			SceNpCommonPs4_6B428829(allocator, node);
		}
		if (count != 0) {
			count--;
		}
	}

	__attribute__((noinline)) void Clear(void) {
		if (sentinel != 0) {
			PushListNode *cur = sentinel->next;
			while (cur != sentinel) {
				PushListNode *next = cur->next;
				if (allocator != 0) {
					if (cur->value != 0) {
						SceNpCommonPs4_93C97239(cur->value);
					}
					SceNpCommonPs4_6B428829(allocator, cur);
				}
				cur = next;
			}
			if (allocator != 0) {
				if (cur->value != 0) {
					SceNpCommonPs4_93C97239(cur->value);
				}
				SceNpCommonPs4_6B428829(allocator, cur);
			}
			sentinel = 0;
			count = 0;
		}
	}
};

struct SessionCmd;

struct SessionRefNode {
	SessionRefNode *prev;
	SessionRefNode *next;
	void *obj;
};

struct SessionRefList {
	SessionRefNode *head;
	SceUInt32 size;
	void *alloc;
};

class SessionHandler {
public:
	virtual void OnStateChanged(SceUInt32 sessionId, int state) = 0;
	virtual void OnNotification(SceUInt32 sessionId, void **pktRef) = 0;
	virtual void OnError(SceUInt32 sessionId, void **pktRef) = 0;
	virtual void OnEvent(SceUInt32 sessionId, void **pktRef) = 0;
};

class SessionRefBase {
public:
	virtual ~SessionRefBase() {}
	SceUInt32 m_refCount;
};

class Session : public SessionRefBase, public CalloutHandler {
public:
	enum State {
		STATE_INIT = 0,
		STATE_IDLE = 1,
		STATE_CONNECTING = 2,
		STATE_CONNECTED = 3,
		STATE_DISCONNECTING = 4,
		STATE_DISCONNECTED = 5,
		STATE_ERROR = 6
	};

	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
	Session();
	virtual ~Session();
	virtual void OnCallout(void);

	int Init(void);
	int RegisterHandler(SessionHandler *handler);
	int Start(void);
	void Stop(void);
	void CleanupConnection(void);
	void StopSessionThread(void);
	void Finalize(int errcode);
	void SetState(int newState, int errcode);
	int SendCmd(const SessionCmd *cmd, const SceUInt32 *allowedMask);
	int RunCmd(void);
	__attribute__((noinline)) int DisconnectCmd(void);
	int SendLogin(void *user, bool isGuest, bool isListen, int callback, SceUInt32 *outReqId);
	int SendLogout(void *user, int callback, SceUInt32 *outReqId);
	int SendChangeStatus(void *user, int sleepMode, int loginTime, int callback, SceUInt32 *outReqId);
	int MainLoop(void);
	int ReceiveMain(void);

	static __attribute__((noinline)) void PopFirstRequest(void **outRef, Session *self);
	void DrainCompletedRequests(void);
	static __attribute__((noinline)) void PopNextActiveRequest(void **outRef, Session *self);
	void ErrorRequestAll(int errcode);
	static __attribute__((noinline)) void FindRequestById(void **outRef, Session *self, SceUInt32 reqId);
	void HandleCmdCancel(const SessionCmd *cmd);
	__attribute__((noinline)) void FindRequestByTranId(void **outRef, const void *tranId);
	void HandleResponsePacket(void **pktRef);
	void HandleAckPacket(void **pktRef);
	__attribute__((noinline)) void HandleErrorPacket(void **pktRef);
	__attribute__((noinline)) void NotifyNotification(void **pktRef);
	__attribute__((noinline)) void NotifyEvent(void **pktRef);
	__attribute__((noinline)) void NotifyError(void **pktRef);
	int SendRequestPacket(SceUInt32 reqId);
	int DispatchReceivedPacket(void);
	int OpenConnection(void);

	int StateNoop(int *nextState);
	int StateIdle(int *nextState);
	int StateConnecting(int *nextState);
	int StateConnected(int *nextState);
	int StateDisconnecting(int *nextState);

	typedef int (Session::*StateFunc)(int *nextState);

	SceUInt8 m_mutex[12];          /* +0x0C */
	SceUInt32 m_id;                /* +0x18 */
	int m_state;                   /* +0x1C */
	void *m_cmdQueue;              /* +0x20 */
	SessionRefList m_activeReqs;   /* +0x24 */
	void *m_reqList[4];            /* +0x30 */
	SceUInt8 m_recvQueue[0x14];    /* +0x40 */
	void *m_sessionThread;         /* +0x54 */
	void *m_recvThread;            /* +0x58 */
	SceUInt8 m_netCtx[0x30];       /* +0x5C */
	SceUInt8 m_cancelCtx[0x30];    /* +0x8C */
	SceUInt8 m_serverAddr[8];      /* +0xBC */
	void *m_conn;                  /* +0xC4 */
	void *m_connBuf;               /* +0xC8 */
	SessionRefList m_handlers;     /* +0xCC */
	SceUInt32 m_lastError;         /* +0xD8 */
	SceUInt32 m_reservedFlags;     /* +0xDC */
	SceUInt8 m_timer[0x30];        /* +0xE0 */
};

class Ctl;
class UserContext;

class ContextBase0 {
public:
	virtual ~ContextBase0() {}
};

class Context : public ContextBase0, public CalloutHandler {
public:
	Context(Ctl *ctl);
	virtual ~Context();

	int Init(void);
	SceUInt32 GetSessionId(void);
	__attribute__((noinline)) void NotifyError(int err);
	int ConnectSession(void *connectArg);
	__attribute__((noinline)) SceUInt32 GetSessionError(void);
	void DisconnectSession(SceUInt32 *outError);
	int AddUserContext(const void *npIdStr, int retryInterval);
	UserContext *FindUserContext(const void *npIdStr, SceUInt32 *outIndex);
	int SyncAccounts(int retryInterval);
	__attribute__((noinline)) void RemoveUserContext(int index);
	int UpdateInitialSessionStatus(int retryInterval);
	int Update(int tickInterval, int retryInterval);
	int DispatchEvent(int event);
	int HandleRequest(void **reqRef, bool *outHandled);

	virtual void OnCallout(void);

private:
	SceUInt8 m_mutex[12];
	Ctl *m_ctl;
	SceUInt32 m_id;
	Session *m_session;
	bool m_updateInitialSessionStatus;
	SceUInt8 m_reservedAccount[7];
	SceUInt8 m_timer[0x30];
	UserContext *m_userContexts[32];
};

struct Connection : public CalloutHandlerBase {
	void *m_ws;
	void *m_recvBuf;
	SceSize m_recvBufSize;

	Connection();
	virtual ~Connection();

	int ParseHeaderList(const char *headerName, char *dst, int maxCount, int *outCount);
	int GetRetryInterval(int *outSeconds);
	int Connect(void *httpClient, const void *authCtx, const char *host, void *outActiveSleep, int *outRetrySec);
	int Disconnect(void *ctx);
	int SendPacket(void *ctx, void *const *pktPtr);
	int ReceivePacket(void *ctx, void **outPkt);
};

struct ReceiveQueue : public CalloutHandlerBase {
	void *m_mutex;
	PushListNode *m_sentinel;
	SceUInt32 m_count;
	void *m_allocator;

	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
	explicit ReceiveQueue(void *mutex);
	virtual ~ReceiveQueue();
	int Push(void *const *pktPtr);
	static void Pop(void **outPkt, ReceiveQueue *self);
	void Clear();
};

struct ReceiveThread {
	char m_base[0x38];
	void *m_session;

	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
	explicit ReceiveThread(void *session);
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual ~ReceiveThread();
	virtual int Run();
	int Start();
};

struct UserAccountInfo {
	SceNpId npId;
	SceUInt64 timestamp;
	SceUInt32 signedIn;
	SceUInt32 pad;
};

struct UserRequestListHeader {
	void *mutex;
};

struct SessionReply {
	SceUInt32 reqId;
	int errCode;
	SceUInt32 retrySec;
	int status;
};

class UserPresenceListener {
public:
	virtual void OnPresenceChanged(const void *npIdStr, int status) = 0;
};

class UserContext : public ContextBase0 {
public:
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	UserContext(const void *npIdStr, bool flag, UserPresenceListener *listener, UserRequestListHeader *reqList);
	virtual ~UserContext();

	void SetUserRequestResult(int errCode);
	__attribute__((noinline)) int UpdateAccount(const UserAccountInfo *info, bool isNew);
	int HandleSessionLost(void);
	void SetState(int newState);
	void SetInitialStatus(int status);
	SceUInt32 GetNextTimeout(const SceUInt32 *now);
	int ProcessRequest(Session **sessionRef, const SceUInt32 *now, int callback);
	__attribute__((noinline)) void TickNoSession(const SceUInt32 *now, bool *outRemove);
	int TickSessionReady(Session **sessionRef, const SceUInt32 *now, int callback, bool *outRemove);
	int HandleReply(const SessionReply *reply);
	void NotifyError(int errCode);
	int StartPresenceOnlineRequest(void **reqRef, bool *outHandled);

	void SetPendingRequest(SceUInt32 reqId, int reqType);

	SceUInt8 m_npIdStr[0x18];           /* +0x04 */
	bool m_flag;                        /* +0x1C */
	SceUInt8 m_reservedFlag[3];
	SceUInt64 m_onlineTime;             /* +0x20 */
	int m_accountState;                 /* +0x28 */
	int m_presenceState;                /* +0x2C */
	int m_pendingReqType;               /* +0x30 */
	SceUInt32 m_pendingReqId;           /* +0x34 */
	SceUInt64 m_disconnectTime;         /* +0x38 */
	SceUInt64 m_lastReqTime;            /* +0x40 */
	int m_retryCount;                   /* +0x48 */
	SceUInt32 m_retrySec;               /* +0x4C */
	UserPresenceListener *m_listener;   /* +0x50 */
	UserRequestListHeader *m_reqList;   /* +0x54 */
	void *m_runningReqHead;             /* +0x58 */
	SceUInt32 m_runningReqTail;         /* +0x5C */
};

struct RequestCallback {
	virtual void OnComplete(int reqId, int type, int err, void *const *resPkt, int userParamLo, int userParamHi) = 0;
};

struct Request;

struct SessionRequestLists {
	void *vptr;
	void *refData;
	void *owner;
	char mutex[0x18];
	PushListNode *pendingSentinel;
	SceUInt32 pendingCount;
	void *pendingAlloc;
	Request *runningHead;
	Request *runningTail;
	Request *finishedHead;
	Request *finishedTail;
};

struct Request : public SessionRefBase, public CalloutHandler {
	enum Type {
		TYPE_REQUEST_TRANSACTION = 0,
		TYPE_QUERY_REQUEST = 2,
	};

	enum State {
		STATE_IDLE = 0,
		STATE_RUNNING = 1,
		STATE_FINISHED = 2,
	};

	SessionRequestLists *m_session;
	int m_type;
	char m_onlineId[0x18];
	bool m_needAuth;
	int m_requestId;
	char m_transId[0x20];
	int m_state;
	Request *m_prev;
	Request *m_next;
	char m_callout[0x30];
	int m_resStatus;
	int m_resError;
	RequestCallback *m_cb;
	int m_transType;
	void *m_reqPkt;
	void *m_resPkt;
	int m_userParamLo;
	int m_userParamHi;

	Request(int type, const void *onlineId, bool needAuth);
	virtual ~Request();

	void UnlinkFromList();
	static void RemoveFromPending(void **outRef, Request *self);
	int Start(void *const *pktPtr, SessionRequestLists *session, int timeoutMs, RequestCallback *cb);
	void Cancel();
	void SetResultErrorImpl(int err);
	void SetResultReceivedReqTransResponse(void *const *pktPtr);
	void SetResultReceivedQueryResponse(void *const *pktPtr);
	void SetResultError(int err);
	void PopIfReady(void **outRef);
	void InvokeCallback();
	int PrepareSendPacket(void *httpClient, void **outPkt);
	virtual void OnCallout(void) { OnCalloutTimeout(); }
	void OnCalloutTimeout();
};

/* Cross-TU np_push_vsh helpers */
void *GetAllocator(void);
void *GetAllocatorWithError(void);
void *HeapAlloc(SceSize size);
void HeapFree(void *ptr);

/* np_push_packet.cpp */
bool PacketHasDataType(void *pkt);
bool PacketMatchServiceExact(void *pkt, const char *service);
bool PacketMatchServicePrefix(void *pkt, const char *prefix);
SceSize PacketBuildBufSize(void *pkt);
int PacketBuild(void *pkt, void *buf, SceSize bufSize, int *outSize);
void *PacketCreateInPlace(void *mem);
int PacketParse(void *pkt, const void *buf, SceSize size);
int PacketGetReturnCode(void *pkt, int *outCode);
bool PacketHasErrorSource(void *pkt);
int PacketGetErrorSource(void *pkt, int *outSrc);
int PacketSetAuthAccessToken(void *pkt, const void *token);
int PacketHasNpId(void *pkt);
int PacketHasTitleId(void *pkt);
int PacketGetTitleId(void *pkt, void *outComId);
void GenerateTranId(char *outBuf);

struct SessionCmd {
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
	virtual ~SessionCmd() {}
	int arg;
	int type;

	SessionCmd() : type(-1) {}
	explicit SessionCmd(int t) : type(t) {}
};

/* np_push_get_server_addr_trans.cpp */
struct ServerAddrBase {
	virtual ~ServerAddrBase() {}
};

struct ServerAddr : public ServerAddrBase {
	char *m_fqdn;

	ServerAddr();
	virtual ~ServerAddr();
	static inline void *operator new(size_t, void *ptr) {
		return ptr;
	}
	static void operator delete(void *ptr) {
		SceNpCommonPs4_BB5282C8(ptr);
	}
};

/* np_push_ipc2 boundary */
} /* namespace Push */
} /* namespace Np */
} /* namespace sce */

namespace IPMI { class Session; }
extern int npIpc2ServerSetEventFlag(IPMI::Session *session, SceUInt32 serviceId,
				    SceUInt32 evfIndex, SceUInt64 bitPattern);

namespace sce {
namespace Np {
namespace Push {

static inline int npServiceNotifyEvent(void *ipcClient, int eventId, int param, SceUInt64 flags)
{
	return npIpc2ServerSetEventFlag(
		static_cast<IPMI::Session *>(ipcClient),
		0, static_cast<SceUInt32>(eventId),
		static_cast<SceUInt64>(static_cast<SceUInt32>(param)) | (flags << 32));
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */

/* Public shell entry points */
int sceNpPushInit(void);
int sceNpPushTerm(void);
int sceNpPushStart(void);
int shellNpPushRegisterService(const char *servicePrefix, int matchMode, void *cb, void *arg, int *outHandle);
int shellNpPushRegisterTitle(const char *servicePrefix, int matchMode, void *cb, void *arg, int *outHandle);
int shellNpPushUnregister(int handle);

#endif /* NP_PUSH_INTERNAL_H */
