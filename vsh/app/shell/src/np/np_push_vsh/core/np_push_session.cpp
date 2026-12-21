/*
 * np_push_session.cpp
 * Push notification session state machine for SceShell np_push_vsh.
 *
 * Original path: vsh/app/common/src/np/np_push_vsh/core/np_push_session.cpp
 */
#include "../np_push_internal.h"

extern "C" {
extern void SceNpCommonPs4_108738F2(void *obj);
extern void SceNpCommonPs4_BA23AD76(void *obj);
extern int SceNpCommonPs4_2E2B2655(void *obj);
extern void SceNpCommonPs4_62214062(void *obj);
extern int SceNpCommonPs4_D86527FB(void *obj);
extern int SceNpCommonPs4_FC2480E5(void *obj);
extern void SceNpCommonPs4_6B8D9291(void *obj);
extern int SceNpCommonPs4_A6C7D48D(void *obj, int err, int arg);
extern int SceNpCommonPs4_DEAEDDB3(void *obj);
extern void *SceNpCommonPs4_FDA863C0(void *dst, const void *arg);
extern void SceNpCommonPs4_483168C0(void *obj);
extern int SceNpCommonPs4_2CE76BE5(void *obj);
extern void SceNpCommonPs4_B0BAB9BE(void *str);
}
extern int npAccountGetCachedNpId(SceNpId *outNpId);
struct NpPushHandle;
struct NpPushHttpContext;
struct NpPushStringHolder;
extern int npAsmGetServiceBaseUrl(NpPushHandle *handle, NpPushHttpContext *httpContext,
				  const char *onlineId, const char *serviceName,
				  NpPushStringHolder *outUrl);
extern "C" {
}

namespace sce {
namespace Np {
namespace Push {

static const char *const kSessionSrcFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_session.cpp";

static SceUInt32 s_nextSessionId = 0;

/* External helpers in companion TUs */
extern void *GetAllocator(void);
extern void *GetAllocatorWithError(void);
extern void *HeapAlloc(SceSize size);
extern void HeapFree(void *ptr);
extern int GetPushProtocolType(void);

extern void *SessionCmdInit(void *cmd);
extern void *SessionCmdInitType(void *cmd, int type);
static inline __attribute__((always_inline)) void SessionCmdTerm(void *cmd) { static_cast<SessionCmd *>(cmd)->~SessionCmd(); }
extern void *SessionCmdQueueCreate(void *mem);
extern int SessionCmdQueueInit(void *queue);
extern int SessionCmdQueuePush(void *queue, void *cmd, int timeout);
extern int SessionCmdQueuePop(void *queue, void *outCmd, int timeout);
extern void SessionCmdQueueAbort(void *queue);

extern void *SessionThreadCreate(void *mem, void *session);
extern int SessionThreadInit(void *thread);
extern void *ReceiveThreadCreate(void *mem, void *session);

extern void RecvQueueInit(void *queue, void *mutex);


extern int ResolveServerAddr(void *netCtx, int httpTmplId, void *str, void *serverAddr, void *outFlag);

extern void *ConnectionCreate(void);
extern int ConnectionShutdown(void *conn, void *netCtx, int arg);

/* Request methods declared in np_push_internal.h */
extern void RequestCancel(void *req);
extern void RequestSetError(void *req, int err);
extern void RequestGetNext(void **outReqRef, void *req);

struct PacketUser;
class Packet {
public:
	int GetTranId(char *outTranId);
	int GetQueryType(int *outType);
	bool IsQueryWithoutTypeOrCode(void);
};
extern int CreateLoginRequest(Packet **outPkt, const void *user, unsigned char flags);
extern int CreateLogoutRequest(Packet **outPkt, const void *user);
extern int CreateChangeStatusRequest(Packet **outPkt, const void *user, int sleepMode, const SceUInt64 *loginTime);
static inline int PacketCreateLogin(void **outPktRef, void *user, int flags) { return CreateLoginRequest(reinterpret_cast<Packet **>(outPktRef), user, static_cast<unsigned char>(flags)); }
static inline int PacketCreateLogout(void **outPktRef, void *user) { return CreateLogoutRequest(reinterpret_cast<Packet **>(outPktRef), user); }
static inline int PacketCreateChangeStatus(void **outPktRef, void *user, int sleepMode, int loginTime) { return CreateChangeStatusRequest(reinterpret_cast<Packet **>(outPktRef), user, sleepMode, reinterpret_cast<const SceUInt64 *>(static_cast<uintptr_t>(loginTime))); }
extern int PacketIsResponse(void *pkt);
extern int PacketIsNotification(void *pkt);
extern int PacketIsAck(void *pkt);
static inline int PacketIsError(void *pkt) { return static_cast<Packet *>(pkt)->IsQueryWithoutTypeOrCode() ? 1 : 0; }
extern int PacketIsKickout(void *pkt);
static inline int PacketGetTranId(void *pkt, void *outId) { return static_cast<Packet *>(pkt)->GetTranId(static_cast<char *>(outId)); }
static inline int PacketGetEventType(void *pkt, int *outType) { return static_cast<Packet *>(pkt)->GetQueryType(outType); }
extern int PacketHasStatus(void *pkt);
static inline int PacketGetStatusCode(void *pkt, int *outCode) { return static_cast<Packet *>(pkt)->GetQueryType(outCode); }
extern bool MatchTranId(const void *a, const void *b);

typedef SessionRefNode RefNode;
typedef SessionRefList RefList;

static const Session::StateFunc s_sessionStateHandlers[7] = {
	&Session::StateNoop,
	&Session::StateIdle,
	&Session::StateConnecting,
	&Session::StateConnected,
	&Session::StateDisconnecting,
	&Session::StateNoop,
	&Session::StateNoop
};

Session::Session()
{
	SceNpCommonPs4_108738F2(this);
	SceNpCommonPs4_4266D870(m_mutex);
	m_state = -1;
	m_cmdQueue = NULL;
	m_activeReqs.head = NULL;
	m_activeReqs.size = 0;
	m_activeReqs.alloc = GetAllocator();
	RecvQueueInit(m_recvQueue, m_mutex);
	m_sessionThread = NULL;
	m_recvThread = NULL;
	SceNpCommonPs4_2E2B2655(m_netCtx);
	SceNpCommonPs4_2E2B2655(m_cancelCtx);
	new (m_serverAddr) ServerAddr();
	m_conn = NULL;
	m_connBuf = NULL;
	m_handlers.head = NULL;
	m_handlers.size = 0;
	m_handlers.alloc = GetAllocator();
	m_lastError = 0;
	SceNpCommonPs4_1CC3A645(m_timer, GetCalloutContext());
	SceUInt32 id = (SceUInt32)SceNpCommonPs4_741F88FE(&s_nextSessionId) + 1;
	if (id == 0) {
		id = (SceUInt32)SceNpCommonPs4_741F88FE(&s_nextSessionId) + 1;
	}
	m_id = id;
	m_reqList[0] = NULL;
	m_reqList[1] = NULL;
	m_reqList[2] = NULL;
	m_reqList[3] = NULL;
}

void Session::CleanupConnection(void)
{
	if (m_conn != NULL) {
		SceNpCommonPs4_7A30E24E(m_timer);
		SceNpCommonPs4_A6C7D48D(m_cancelCtx + 4, (int)0x8055A210u, 0);
		SceNpCommonPs4_2C0585AD(m_recvThread, 0);
		if (m_recvThread != NULL) {
			delete static_cast<CalloutHandlerBase *>(m_recvThread);
			m_recvThread = NULL;
		}
		reinterpret_cast<ReceiveQueue *>(m_recvQueue)->Clear();
		HeapFree(m_connBuf);
		m_connBuf = NULL;
		if (m_conn != NULL) {
			delete static_cast<CalloutHandlerBase *>(m_conn);
			m_conn = NULL;
		}
	}
}

void Session::StopSessionThread(void)
{
	if (m_sessionThread != NULL) {
		SceNpCommonPs4_A6C7D48D(m_netCtx + 4, (int)0x8055A210u, 0);
		SessionCmdQueueAbort(m_cmdQueue);
		SceNpCommonPs4_2C0585AD(m_sessionThread, 0);
		if (m_sessionThread != NULL) {
			delete static_cast<CalloutHandlerBase *>(m_sessionThread);
			m_sessionThread = NULL;
		}
	}
}

Session::~Session()
{
	StopSessionThread();
	CleanupConnection();
	if (m_activeReqs.size != 0) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"~Session", kSessionSrcFile, 127,
			"ASSERT", "m_reqlist.registered.size() == 0"));
	}
	if (m_cmdQueue != NULL) {
		delete static_cast<CalloutHandlerBase *>(m_cmdQueue);
	}
	SceNpCommonPs4_941B0290(m_timer);
	if (m_handlers.head != NULL) {
		RefNode *cur = m_handlers.head->next;
		while (cur != m_handlers.head) {
			RefNode *next = cur->next;
			if (m_handlers.alloc != NULL) {
				SceNpCommonPs4_6B428829(m_handlers.alloc, cur);
			}
			cur = next;
		}
		if (m_handlers.alloc != NULL) {
			SceNpCommonPs4_6B428829(m_handlers.alloc, cur);
		}
	}
	reinterpret_cast<ServerAddr *>(m_serverAddr)->~ServerAddr();
	SceNpCommonPs4_62214062(m_cancelCtx);
	SceNpCommonPs4_62214062(m_netCtx);
	reinterpret_cast<ReceiveQueue *>(m_recvQueue)->~ReceiveQueue();
	if (m_activeReqs.head != NULL) {
		RefNode *cur = m_activeReqs.head->next;
		while (cur != m_activeReqs.head) {
			RefNode *next = cur->next;
			if (m_activeReqs.alloc != NULL) {
				if (cur->obj != NULL) {
					SceNpCommonPs4_93C97239(cur->obj);
				}
				SceNpCommonPs4_6B428829(m_activeReqs.alloc, cur);
			}
			cur = next;
		}
		if (m_activeReqs.alloc != NULL) {
			if (cur->obj != NULL) {
				SceNpCommonPs4_93C97239(cur->obj);
			}
			SceNpCommonPs4_6B428829(m_activeReqs.alloc, cur);
		}
	}
	SceNpCommonPs4_294F0B1A(m_mutex);
	SceNpCommonPs4_BA23AD76(this);
}

int Session::Init(void)
{
	int ret = SceNpCommonPs4_8AA7E995(m_mutex, "SceNpPushSession", 1);
	if (ret < 0) {
		return ret;
	}
	ret = SceNpCommonPs4_D86527FB(m_netCtx);
	if (ret < 0) {
		return ret;
	}
	ret = SceNpCommonPs4_D86527FB(m_cancelCtx);
	if (ret < 0) {
		return ret;
	}
	void *mem = SceNpCommonPs4_0C922423(0x50, GetAllocator());
	void *q = (mem != NULL) ? SessionCmdQueueCreate(mem) : NULL;
	m_cmdQueue = q;
	if (q == NULL) {
		ret = NP_PUSH_ERROR_OUT_OF_MEMORY;
	} else {
		ret = SessionCmdQueueInit(q);
		if (ret >= 0) {
			m_state = STATE_INIT;
			return 0;
		}
	}
	if (m_cmdQueue != NULL) {
		delete static_cast<CalloutHandlerBase *>(m_cmdQueue);
		m_cmdQueue = NULL;
	}
	if (SceNpCommonPs4_FC2480E5(m_netCtx) != 0) {
		SceNpCommonPs4_6B8D9291(m_netCtx);
	}
	if (SceNpCommonPs4_FC2480E5(m_cancelCtx) != 0) {
		SceNpCommonPs4_6B8D9291(m_cancelCtx);
	}
	if (SceNpCommonPs4_C78F5DF5(m_mutex) != 0) {
		SceNpCommonPs4_63EED478(m_mutex);
	}
	return ret;
}

int Session::RegisterHandler(SessionHandler *handler)
{
	if (m_sessionThread) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"RegisterHandler", kSessionSrcFile, 302,
			"ASSERT", "!IsStarted()"));
	}
	PushRefList *list = reinterpret_cast<PushRefList *>(&m_handlers);
	PushListNode *node = list->PushBack(handler);
	return (node != NULL) ? 0 : NP_PUSH_ERROR_OUT_OF_MEMORY;
}

void Session::PopFirstRequest(void **outRef, Session *self)
{
	SceNpCommonPs4_A2A8493B(self->m_mutex);
	if (self->m_reqList[2] != NULL) {
		RequestGetNext(outRef, self->m_reqList[2]);
	} else {
		*outRef = NULL;
	}
	SceNpCommonPs4_6BA5A164(self->m_mutex);
}

__attribute__((noinline)) void Session::DrainCompletedRequests(void)
{
	void *req = NULL;
	for (;;) {
		void *tmp;
		PopFirstRequest(&tmp, this);
		if (tmp != req) {
			if (req != NULL) {
				SceNpCommonPs4_93C97239(req);
			}
			req = tmp;
			if (tmp != NULL) {
				SceNpCommonPs4_64BAC888(tmp);
			}
		}
		if (tmp != NULL) {
			SceNpCommonPs4_93C97239(tmp);
		}
		if (req == NULL) {
			break;
		}
		int st = *((int *)req + 4);
		if (st == 0 || st == 2) {
			static_cast<Request *>(req)->InvokeCallback();
		}
	}
}

void Session::PopNextActiveRequest(void **outRef, Session *self)
{
	SceNpCommonPs4_A2A8493B(self->m_mutex);
	void *head = self->m_reqList[0];
	if (head != NULL) {
		SceNpCommonPs4_64BAC888(head);
		*outRef = head;
		SceNpCommonPs4_64BAC888(head);
		SceNpCommonPs4_93C97239(head);
	} else {
		*outRef = NULL;
	}
	SceNpCommonPs4_6BA5A164(self->m_mutex);
}

void Session::ErrorRequestAll(int errcode)
{
	NP_PUSH_ASSERT("ErrorRequestAll", kSessionSrcFile, 396, errcode < 0);
	void *req = NULL;
	for (;;) {
		bool hasReq = false;
		void *tmp;
		PopNextActiveRequest(&tmp, this);
		if (tmp != req) {
			if (req != NULL) {
				SceNpCommonPs4_93C97239(req);
			}
			req = tmp;
			if (tmp != NULL) {
				SceNpCommonPs4_64BAC888(tmp);
			}
		}
		if (req != NULL) {
			hasReq = true;
		}
		if (tmp != NULL) {
			SceNpCommonPs4_93C97239(tmp);
		}
		if (!hasReq) {
			break;
		}
		int st = *((int *)req + 4);
		if (st == 0 || st == 2) {
			RequestSetError(req, errcode);
		} else if (st == 1 || st == 3) {
			void *next = NULL;
			RequestGetNext(&next, req);
			if (next != NULL) {
				SceNpCommonPs4_93C97239(next);
			}
		}
	}
	if (req != NULL) {
		SceNpCommonPs4_93C97239(req);
	}
}

void Session::FindRequestById(void **outRef, Session *self, SceUInt32 reqId)
{
	SceNpCommonPs4_A2A8493B(self->m_mutex);
	void *cur = self->m_reqList[0];
	while (cur != NULL) {
		if (*((SceUInt32 *)cur + 12) == reqId) {
			SceNpCommonPs4_64BAC888(cur);
			*outRef = cur;
			SceNpCommonPs4_64BAC888(cur);
			SceNpCommonPs4_93C97239(cur);
			SceNpCommonPs4_6BA5A164(self->m_mutex);
			return;
		}
		cur = *((void **)cur + 22);
	}
	*outRef = NULL;
	SceNpCommonPs4_6BA5A164(self->m_mutex);
}

__attribute__((noinline)) void Session::HandleCmdCancel(const SessionCmd *cmd)
{
	if (cmd->type != 3) {
		return;
	}
	void *req = NULL;
	void *found;
	FindRequestById(&found, this, (SceUInt32)cmd->arg);
	if (found != NULL) {
		req = found;
		SceNpCommonPs4_64BAC888(req);
	}
	if (found != NULL) {
		SceNpCommonPs4_93C97239(found);
	}
	if (req != NULL) {
		int st = *((int *)req + 4);
		if (st == 0 || st == 2) {
			RequestSetError(req, (int)0x8055A20Cu);
		} else if (st == 1 || st == 3) {
			void *next = NULL;
			RequestGetNext(&next, req);
			if (next != NULL) {
				SceNpCommonPs4_93C97239(next);
			}
		}
		SceNpCommonPs4_93C97239(req);
	}
}

static inline bool IsDisconnectedState(int state)
{
	return state == Session::STATE_ERROR || state == Session::STATE_DISCONNECTED;
}

void Session::Finalize(int errcode)
{
	NP_PUSH_ASSERT("Finalize", kSessionSrcFile, 137, errcode < 0);
	NP_PUSH_ASSERT("Finalize", kSessionSrcFile, 138, IsDisconnectedState(m_state));

	CleanupConnection();
	while (SceNpCommonPs4_DC7BB7F1(m_cmdQueue) == 0) {
		SessionCmd cmd;
		SessionCmdInit(&cmd);
		if (SessionCmdQueuePop(m_cmdQueue, &cmd, 0) == 0) {
			HandleCmdCancel(&cmd);
		}
		SessionCmdTerm(&cmd);
	}
	ErrorRequestAll(errcode);
	DrainCompletedRequests();
}

void Session::SetState(int newState, int errcode)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	int oldState = m_state;
	m_state = newState;
	SceNpCommonPs4_6BA5A164(m_mutex);

	if (newState == STATE_ERROR || newState == STATE_DISCONNECTED) {
		if (errcode == 0) {
			errcode = (m_state == STATE_DISCONNECTED) ? (int)0x8055A211u : (int)0x8055A200u;
		}
		Finalize(errcode);
	}

	int notifyCode;
	switch (newState) {
	case STATE_CONNECTING:
		notifyCode = 0;
		break;
	case STATE_CONNECTED:
		notifyCode = 1;
		break;
	case STATE_DISCONNECTING:
		notifyCode = 2;
		break;
	case STATE_DISCONNECTED:
	case STATE_ERROR:
		if (oldState != STATE_CONNECTING && oldState != STATE_CONNECTED && oldState != STATE_DISCONNECTING) {
			return;
		}
		notifyCode = 3;
		break;
	default:
		return;
	}

	RefNode *cur = (m_handlers.head != NULL) ? m_handlers.head->next : NULL;
	while (cur != m_handlers.head) {
		static_cast<SessionHandler *>(cur->obj)->OnStateChanged(m_id, notifyCode);
		cur = cur->next;
	}
}

int Session::Start(void)
{
	NP_PUSH_ASSERT("Start", kSessionSrcFile, 591, m_state == STATE_INIT);

	void *mem = SceNpCommonPs4_0C922423(0x40, GetAllocator());
	void *th = (mem != NULL) ? SessionThreadCreate(mem, this) : NULL;
	m_sessionThread = th;
	if (th == NULL) {
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}

	int ret = SessionThreadInit(th);
	if (ret >= 0) {
		SetState(STATE_IDLE, 0);
		ret = SceNpCommonPs4_8CBDFDB7(m_sessionThread);
		if (ret >= 0) {
			return 0;
		}
	}

	if (m_sessionThread != NULL) {
		delete static_cast<CalloutHandlerBase *>(m_sessionThread);
		m_sessionThread = NULL;
	}
	SetState(STATE_INIT, 0);
	return ret;
}

int Session::SendCmd(const SessionCmd *cmd, const SceUInt32 *allowedMask)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	int st = m_state;
	if (st == STATE_ERROR || st == STATE_DISCONNECTED || (allowedMask != NULL && ((1u << st) & *allowedMask) == 0)) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A20Cu;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	int ret = SessionCmdQueuePush(m_cmdQueue, const_cast<SessionCmd *>(cmd), 30000000);
	return (ret >= 0) ? 0 : ret;
}

int Session::RunCmd(void)
{
	SessionCmd cmd;
	SessionCmdInitType(&cmd, 1);
	SceUInt32 mask = 2;
	int ret = SendCmd(&cmd, &mask);
	SessionCmdTerm(&cmd);
	return (ret >= 0) ? 0 : ret;
}

int Session::DisconnectCmd(void)
{
	SessionCmd cmd;
	SessionCmdInitType(&cmd, 0);
	SceUInt32 mask = 0xE;
	int ret = SendCmd(&cmd, &mask);
	SessionCmdTerm(&cmd);
	return (ret >= 0) ? 0 : ret;
}

int Session::SendLogin(void *user, bool isGuest, bool isListen, int callback, SceUInt32 *outReqId)
{
	void *pkt = NULL;
	void *mem = SceNpCommonPs4_0C922423(0xB0, GetAllocator());
	void *req = (mem != NULL) ? new (mem) Request(0, user, true) : NULL;
	if (req == NULL) {
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}
	SceNpCommonPs4_64BAC888(req);

	int flags = 0;
	if (isGuest) {
		flags = 1;
	}
	if (isListen) {
		flags |= 2;
	}
	int ret = PacketCreateLogin(&pkt, user, flags);
	if (ret >= 0) {
		void *pktRef = pkt;
		if (pktRef != NULL) {
			SceNpCommonPs4_64BAC888(pktRef);
		}
		ret = static_cast<Request *>(req)->Start(&pktRef, reinterpret_cast<SessionRequestLists *>(this), 60000000, reinterpret_cast<RequestCallback *>(static_cast<uintptr_t>(callback)));
		if (pktRef != NULL) {
			SceNpCommonPs4_93C97239(pktRef);
		}
	}

	if (ret >= 0) {
		SceNpCommonPs4_64BAC888(req);
		SessionCmd cmd;
		SessionCmdInitType(&cmd, 3);
		cmd.arg = *((int *)req + 12);
		SceUInt32 mask = 8;
		ret = SendCmd(&cmd, &mask);
		SessionCmdTerm(&cmd);
		SceNpCommonPs4_93C97239(req);

		if (ret < 0) {
			RequestCancel(req);
		} else {
			*outReqId = *((SceUInt32 *)req + 12);
			ret = 0;
		}
	}

	if (pkt != NULL) {
		SceNpCommonPs4_93C97239(pkt);
	}
	SceNpCommonPs4_93C97239(req);
	return ret;
}

int Session::SendLogout(void *user, int callback, SceUInt32 *outReqId)
{
	void *pkt = NULL;
	void *mem = SceNpCommonPs4_0C922423(0xB0, GetAllocator());
	void *req = (mem != NULL) ? new (mem) Request(0, user, false) : NULL;
	if (req == NULL) {
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}
	SceNpCommonPs4_64BAC888(req);

	int ret = PacketCreateLogout(&pkt, user);
	if (ret >= 0) {
		void *pktRef = pkt;
		if (pktRef != NULL) {
			SceNpCommonPs4_64BAC888(pktRef);
		}
		ret = static_cast<Request *>(req)->Start(&pktRef, reinterpret_cast<SessionRequestLists *>(this), 60000000, reinterpret_cast<RequestCallback *>(static_cast<uintptr_t>(callback)));
		if (pktRef != NULL) {
			SceNpCommonPs4_93C97239(pktRef);
		}
	}

	if (ret >= 0) {
		SceNpCommonPs4_64BAC888(req);
		SessionCmd cmd;
		SessionCmdInitType(&cmd, 3);
		cmd.arg = *((int *)req + 12);
		SceUInt32 mask = 8;
		ret = SendCmd(&cmd, &mask);
		SessionCmdTerm(&cmd);
		SceNpCommonPs4_93C97239(req);

		if (ret < 0) {
			RequestCancel(req);
		} else {
			*outReqId = *((SceUInt32 *)req + 12);
			ret = 0;
		}
	}

	if (pkt != NULL) {
		SceNpCommonPs4_93C97239(pkt);
	}
	SceNpCommonPs4_93C97239(req);
	return ret;
}

int Session::SendChangeStatus(void *user, int sleepMode, int loginTime, int callback, SceUInt32 *outReqId)
{
	void *pkt = NULL;
	void *mem = SceNpCommonPs4_0C922423(0xB0, GetAllocator());
	void *req = (mem != NULL) ? new (mem) Request(0, user, true) : NULL;
	if (req == NULL) {
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}
	SceNpCommonPs4_64BAC888(req);

	int ret = PacketCreateChangeStatus(&pkt, user, sleepMode, loginTime);
	if (ret >= 0) {
		void *pktRef = pkt;
		if (pktRef != NULL) {
			SceNpCommonPs4_64BAC888(pktRef);
		}
		ret = static_cast<Request *>(req)->Start(&pktRef, reinterpret_cast<SessionRequestLists *>(this), 60000000, reinterpret_cast<RequestCallback *>(static_cast<uintptr_t>(callback)));
		if (pktRef != NULL) {
			SceNpCommonPs4_93C97239(pktRef);
		}
	}

	if (ret >= 0) {
		SceNpCommonPs4_64BAC888(req);
		SessionCmd cmd;
		SessionCmdInitType(&cmd, 3);
		cmd.arg = *((int *)req + 12);
		SceUInt32 mask = 8;
		ret = SendCmd(&cmd, &mask);
		SessionCmdTerm(&cmd);
		SceNpCommonPs4_93C97239(req);

		if (ret < 0) {
			RequestCancel(req);
		} else {
			*outReqId = *((SceUInt32 *)req + 12);
			ret = 0;
		}
	}

	if (pkt != NULL) {
		SceNpCommonPs4_93C97239(pkt);
	}
	SceNpCommonPs4_93C97239(req);
	return ret;
}

int Session::MainLoop(void)
{
	for (;;) {
		SceNpCommonPs4_A2A8493B(m_mutex);
		int st = m_state;
		SceNpCommonPs4_6BA5A164(m_mutex);
		if (st == STATE_DISCONNECTED) {
			return 0;
		}
		int ret;
		if (SceNpCommonPs4_DEAEDDB3(m_netCtx + 4) != 0) {
			ret = (int)0x8055A210u;
		} else {
			int nextState = m_state;
			ret = (this->*s_sessionStateHandlers[nextState])(&nextState);
			if (ret >= 0) {
				if (m_state != nextState) {
					SetState(nextState, 0);
				}
				continue;
			}
		}
		SetState(STATE_ERROR, ret);
		return ret;
	}
}

int Session::ReceiveMain(void)
{
	NP_PUSH_ASSERT("ReceiveMain", kSessionSrcFile, 1849, m_conn != 0);
	int ret;
	for (;;) {
		void *pkt = NULL;
		ret = static_cast<Connection *>(m_conn)->ReceivePacket(m_cancelCtx, &pkt);
		if (ret < 0) {
			if (pkt != NULL) {
				SceNpCommonPs4_93C97239(pkt);
			}
			break;
		}
		void *pktRef = pkt;
		if (pktRef != NULL) {
			SceNpCommonPs4_64BAC888(pktRef);
		}
		ret = reinterpret_cast<ReceiveQueue *>(m_recvQueue)->Push(&pktRef);
		if (pktRef != NULL) {
			SceNpCommonPs4_93C97239(pktRef);
		}
		if (ret < 0) {
			if (pkt != NULL) {
				SceNpCommonPs4_93C97239(pkt);
			}
			break;
		}
		SessionCmd cmd;
		SessionCmdInitType(&cmd, 4);
		SessionCmdQueuePush(m_cmdQueue, &cmd, 0);
		SessionCmdTerm(&cmd);
		if (pkt != NULL) {
			SceNpCommonPs4_93C97239(pkt);
		}
	}

	SessionCmd cmd;
	SessionCmdInitType(&cmd, 5);
	cmd.arg = ret;
	int pushRet = SessionCmdQueuePush(m_cmdQueue, &cmd, 0);
	SessionCmdTerm(&cmd);
	return pushRet;
}

void Session::OnCallout(void)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	if (m_state == STATE_CONNECTING) {
		SceNpCommonPs4_A6C7D48D(m_netCtx + 4, (int)0x8055A239u, 0);
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
}

void Session::FindRequestByTranId(void **outRef, const void *tranId)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	void *cur = m_reqList[0];
	while (cur != NULL) {
		if (MatchTranId((const SceUInt8 *)cur + 0x34, tranId)) {
			SceNpCommonPs4_64BAC888(cur);
			*outRef = cur;
			SceNpCommonPs4_64BAC888(cur);
			SceNpCommonPs4_93C97239(cur);
			SceNpCommonPs4_6BA5A164(m_mutex);
			return;
		}
		cur = *((void **)cur + 22);
	}
	*outRef = NULL;
	SceNpCommonPs4_6BA5A164(m_mutex);
}

void Session::HandleErrorPacket(void **pktRef)
{
	int status = -1;
	int type = 0;
	if (PacketHasStatus(*pktRef) != 0 && PacketGetStatusCode(*pktRef, &type) == 0 && type == 2) {
		PacketGetEventType(*pktRef, &status);
	}
}

void Session::HandleResponsePacket(void **pktRef)
{
	SceUInt8 tranId[32];
	if (PacketGetTranId(*pktRef, tranId) < 0) {
		return;
	}
	void *req = NULL;
	void *found = NULL;
	FindRequestByTranId(&found, tranId);
	if (found != NULL) {
		req = found;
		SceNpCommonPs4_64BAC888(req);
	}
	if (found != NULL) {
		SceNpCommonPs4_93C97239(found);
	}
	if (req != NULL) {
		if (*((int *)req + 4) == 0) {
			void *ref = *pktRef;
			if (ref != NULL) {
				SceNpCommonPs4_64BAC888(ref);
			}
			static_cast<Request *>(req)->SetResultReceivedReqTransResponse(&ref);
			if (ref != NULL) {
				SceNpCommonPs4_93C97239(ref);
			}
		}
		SceNpCommonPs4_93C97239(req);
	}
	void *errRef = *pktRef;
	if (errRef != NULL) {
		SceNpCommonPs4_64BAC888(errRef);
	}
	HandleErrorPacket(&errRef);
	if (errRef != NULL) {
		SceNpCommonPs4_93C97239(errRef);
	}
}

__attribute__((noinline)) void Session::HandleAckPacket(void **pktRef)
{
	SceUInt8 tranId[32];
	if (PacketGetTranId(*pktRef, tranId) < 0) {
		return;
	}
	void *req = NULL;
	void *found = NULL;
	FindRequestByTranId(&found, tranId);
	if (found != NULL) {
		req = found;
		SceNpCommonPs4_64BAC888(req);
	}
	if (found != NULL) {
		SceNpCommonPs4_93C97239(found);
	}
	if (req != NULL) {
		if (*((int *)req + 4) == 2) {
			void *ref = *pktRef;
			if (ref != NULL) {
				SceNpCommonPs4_64BAC888(ref);
			}
			static_cast<Request *>(req)->SetResultReceivedQueryResponse(&ref);
			if (ref != NULL) {
				SceNpCommonPs4_93C97239(ref);
			}
		}
		SceNpCommonPs4_93C97239(req);
	}
}

int Session::OpenConnection(void)
{
	NP_PUSH_ASSERT("OpenConnection", kSessionSrcFile, 1234, m_conn == 0);

	SceUInt8 httpCtx[12];
	SceNpCommonPs4_FDA863C0(httpCtx, GetAllocatorWithError());
	SceUInt8 urlStr[24];
	SceNpCommonPs4_B0BAB9BE(urlStr);

	void *workBuf = NULL;
	int ret = SceNpCommonPs4_ED3D9A81(m_timer, 60000000, static_cast<CalloutHandler *>(this));
	if (ret >= 0) {
		workBuf = HeapAlloc(0x700);
		if (workBuf == NULL) {
			ret = NP_PUSH_ERROR_OUT_OF_MEMORY;
		}
	}

	if (ret >= 0) {
		SceNpId npId;
		ret = npAccountGetCachedNpId(&npId);
		if (ret >= 0) {
			SceUInt8 keyBuf[24];
			const SceUInt8 *src = (const SceUInt8 *)SceNpCommonPs4_D0787194(keyBuf, &npId) + 4;
			char idCopy[20];
			for (int i = 0; i < 20; ++i) {
				idCopy[i] = (char)src[i];
			}
			SceNpCommonPs4_1543D7EE(keyBuf);

			ret = npAsmGetServiceBaseUrl(
				reinterpret_cast<NpPushHandle *>(m_netCtx),
				reinterpret_cast<NpPushHttpContext *>(static_cast<uintptr_t>(GetPushProtocolType())),
				reinterpret_cast<const char *>(urlStr),
				"pushNotification",
				reinterpret_cast<NpPushStringHolder *>(httpCtx));
			if (ret < 0 && ret == (int)0x80559E2Eu) {
				ret = (int)0x8055A225u;
			}
		}
	}

	if (ret >= 0) {
		ret = ResolveServerAddr(m_netCtx, SceNpCommonPs4_2CE76BE5(httpCtx), urlStr, m_serverAddr, &m_lastError);
	}

	if (ret >= 0) {
		void *mem = SceNpCommonPs4_0C922423(0x10, GetAllocator());
		m_conn = (mem != NULL) ? ConnectionCreate() : NULL;
		if (m_conn == NULL) {
			ret = NP_PUSH_ERROR_OUT_OF_MEMORY;
		} else {
			m_connBuf = HeapAlloc(0x328);
			if (m_connBuf == NULL) {
				ret = NP_PUSH_ERROR_OUT_OF_MEMORY;
			} else {
				sceClibMemset(m_connBuf, 0, 0x328);
				ret = static_cast<Connection *>(m_conn)->Connect(m_netCtx, urlStr, reinterpret_cast<const char *>(static_cast<uintptr_t>(*((SceUInt32 *)m_serverAddr + 1))), m_connBuf, reinterpret_cast<int *>(&m_lastError));
			}
		}
	}

	if (ret >= 0) {
		void *mem = SceNpCommonPs4_0C922423(0x40, GetAllocator());
		m_recvThread = (mem != NULL) ? ReceiveThreadCreate(mem, this) : NULL;
		ret = static_cast<ReceiveThread *>(m_recvThread)->Start();
		if (ret >= 0) {
			ret = SceNpCommonPs4_8CBDFDB7(m_recvThread);
		}
	}

	if (ret < 0) {
		if (m_recvThread != NULL) {
			delete static_cast<CalloutHandlerBase *>(m_recvThread);
			m_recvThread = NULL;
		}
		if (m_connBuf != NULL) {
			HeapFree(m_connBuf);
			m_connBuf = NULL;
		}
		if (m_conn != NULL) {
			delete static_cast<CalloutHandlerBase *>(m_conn);
			m_conn = NULL;
		}
	} else {
		ret = 0;
	}

	if (workBuf != NULL) {
		HeapFree(workBuf);
	}
	SceNpCommonPs4_7A30E24E(m_timer);
	SceNpCommonPs4_1543D7EE(urlStr);
	SceNpCommonPs4_483168C0(httpCtx);
	return ret;
}

void Session::NotifyNotification(void **pktRef)
{
	RefNode *cur = (m_handlers.head != NULL) ? m_handlers.head->next : NULL;
	while (cur != m_handlers.head) {
		void *ref = *pktRef;
		if (ref != NULL) {
			SceNpCommonPs4_64BAC888(ref);
		}
		static_cast<SessionHandler *>(cur->obj)->OnNotification(m_id, &ref);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
		cur = cur->next;
	}
}

void Session::NotifyEvent(void **pktRef)
{
	RefNode *cur = (m_handlers.head != NULL) ? m_handlers.head->next : NULL;
	while (cur != m_handlers.head) {
		void *ref = *pktRef;
		if (ref != NULL) {
			SceNpCommonPs4_64BAC888(ref);
		}
		static_cast<SessionHandler *>(cur->obj)->OnEvent(m_id, &ref);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
		cur = cur->next;
	}
}

void Session::NotifyError(void **pktRef)
{
	RefNode *cur = (m_handlers.head != NULL) ? m_handlers.head->next : NULL;
	while (cur != m_handlers.head) {
		void *ref = *pktRef;
		if (ref != NULL) {
			SceNpCommonPs4_64BAC888(ref);
		}
		static_cast<SessionHandler *>(cur->obj)->OnError(m_id, &ref);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
		cur = cur->next;
	}
}

int Session::SendRequestPacket(SceUInt32 reqId)
{
	void *req = NULL;
	void *found;
	FindRequestById(&found, this, reqId);
	if (found != NULL) {
		req = found;
		SceNpCommonPs4_64BAC888(req);
	}
	if (found != NULL) {
		SceNpCommonPs4_93C97239(found);
	}
	if (req == NULL) {
		return 0;
	}

	void *pkt = NULL;
	int ret = static_cast<Request *>(req)->PrepareSendPacket(m_netCtx, &pkt);
	if (ret >= 0) {
		void *ref = pkt;
		if (ref != NULL) {
			SceNpCommonPs4_64BAC888(ref);
		}
		ret = static_cast<Connection *>(m_conn)->SendPacket(m_netCtx, &ref);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
	}

	if (ret < 0) {
		int st = *((int *)req + 4);
		if (st == 0 || st == 2) {
			RequestSetError(req, ret);
		} else if (st == 1 || st == 3) {
			void *next = NULL;
			RequestGetNext(&next, req);
			if (next != NULL) {
				SceNpCommonPs4_93C97239(next);
			}
		}
		if (pkt != NULL) {
			SceNpCommonPs4_93C97239(pkt);
		}
		SceNpCommonPs4_93C97239(req);
		return ret;
	}

	int st = *((int *)req + 4);
	if (st == 1 || st == 3) {
		void *next = NULL;
		RequestGetNext(&next, req);
		if (next != NULL) {
			SceNpCommonPs4_93C97239(next);
		}
	}
	if (pkt != NULL) {
		SceNpCommonPs4_93C97239(pkt);
	}
	SceNpCommonPs4_93C97239(req);
	return 0;
}

int Session::DispatchReceivedPacket(void)
{
	void *pkt = NULL;
	void *popped = NULL;
	ReceiveQueue::Pop(&popped, reinterpret_cast<ReceiveQueue *>(m_recvQueue));
	if (popped != NULL) {
		pkt = popped;
		SceNpCommonPs4_64BAC888(pkt);
	}
	if (popped != NULL) {
		SceNpCommonPs4_93C97239(popped);
	}
	if (pkt == NULL) {
		return 0;
	}

	if (PacketIsResponse(pkt) != 0) {
		void *ref = pkt;
		SceNpCommonPs4_64BAC888(ref);
		HandleResponsePacket(&ref);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
	} else if (PacketIsNotification(pkt) != 0) {
		if (PacketMatchServiceExact(pkt, "np:service:pushnotification:kickout") == 0 &&
		    PacketMatchServiceExact(pkt, "np:service:pushnotification:signout") == 0 &&
		    PacketMatchServicePrefix(pkt, "np:service:pushnotification") == 0) {
			void *ref = pkt;
			SceNpCommonPs4_64BAC888(ref);
			NotifyNotification(&ref);
			if (ref != NULL) {
				SceNpCommonPs4_93C97239(ref);
			}
		}
	} else if (PacketIsError(pkt) != 0) {
		void *ref = pkt;
		SceNpCommonPs4_64BAC888(ref);
		NotifyError(&ref);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
	} else if (PacketIsAck(pkt) != 0) {
		void *ref = pkt;
		SceNpCommonPs4_64BAC888(ref);
		HandleAckPacket(&ref);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
	} else if (PacketIsKickout(pkt) != 0) {
		void *ref = pkt;
		SceNpCommonPs4_64BAC888(ref);
		NotifyEvent(&ref);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
	}
	SceNpCommonPs4_93C97239(pkt);
	return 0;
}

int Session::StateNoop(int *nextState)
{
	(void)nextState;
	return (int)0x8055A20Cu;
}

int Session::StateIdle(int *nextState)
{
	SessionCmd cmd;
	SessionCmdInit(&cmd);
	int ret = SessionCmdQueuePop(m_cmdQueue, &cmd, 0);
	if (ret < 0) {
		SessionCmdTerm(&cmd);
		return ret;
	}
	if (cmd.type == 1) {
		*nextState = STATE_CONNECTING;
	} else {
		HandleCmdCancel(&cmd);
	}
	SessionCmdTerm(&cmd);
	return 0;
}

int Session::StateConnecting(int *nextState)
{
	NP_PUSH_ASSERT("StateConnecting", kSessionSrcFile, 846, m_conn == 0);
	int ret = OpenConnection();
	if (ret >= 0) {
		*nextState = STATE_CONNECTED;
		return 0;
	}
	return ret;
}

int Session::StateConnected(int *nextState)
{
	SessionCmd cmd;
	SessionCmdInit(&cmd);
	int ret = SessionCmdQueuePop(m_cmdQueue, &cmd, 0);
	if (ret < 0) {
		SessionCmdTerm(&cmd);
		return ret;
	}

	int type = cmd.type;
	int arg = cmd.arg;
	if (type <= 3) {
		if (type > 1) {
			if (type == 2) {
				NP_PUSH_ASSERT("ShutdownConnection", kSessionSrcFile, 1414, m_conn != 0);
				ret = ConnectionShutdown(m_conn, m_netCtx, type);
				if (ret < 0) {
					SessionCmdTerm(&cmd);
					return ret;
				}
				*nextState = STATE_DISCONNECTING;
			} else {
				ret = SendRequestPacket((SceUInt32)arg);
				if (ret < 0) {
					SessionCmdTerm(&cmd);
					return ret;
				}
			}
			DrainCompletedRequests();
			SessionCmdTerm(&cmd);
			return 0;
		}
		HandleCmdCancel(&cmd);
		DrainCompletedRequests();
		SessionCmdTerm(&cmd);
		return 0;
	}
	if (type == 4) {
		ret = DispatchReceivedPacket();
		if (ret < 0) {
			SessionCmdTerm(&cmd);
			return ret;
		}
		DrainCompletedRequests();
		SessionCmdTerm(&cmd);
		return 0;
	}
	if (type > 5) {
		HandleCmdCancel(&cmd);
		DrainCompletedRequests();
		SessionCmdTerm(&cmd);
		return 0;
	}
	SessionCmdTerm(&cmd);
	if (arg < 0) {
		return arg;
	}
	return (int)0x8055A211u;
}

int Session::StateDisconnecting(int *nextState)
{
	SessionCmd cmd;
	SessionCmdInit(&cmd);
	int ret = SessionCmdQueuePop(m_cmdQueue, &cmd, 0);
	if (ret < 0) {
		SessionCmdTerm(&cmd);
		return ret;
	}
	if (cmd.type == 5) {
		*nextState = STATE_DISCONNECTED;
	} else {
		HandleCmdCancel(&cmd);
	}
	DrainCompletedRequests();
	SessionCmdTerm(&cmd);
	return 0;
}

void Session::Stop(void)
{
	StopSessionThread();
	CleanupConnection();
}

void SessionStop(Session *session)
{
	session->Stop();
}

int SessionRun(Session *session)
{
	return session->RunCmd();
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
