/*
 * np_push_ctl.cpp
 * Push control state machine, IMPS callback bridge, and handler dispatch.
 */
#include "../np_push_internal.h"
#include "../../imps/np_imps_core.h"

namespace sce {
namespace Np {
namespace Push {

static const char *const kNpPushCtlFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_ctl.cpp";

static Ctl *s_instance = NULL;

enum CtlState {
	STATE_INVALID     = 0,
	STATE_IDLE        = 1,
	STATE_RUNNING     = 2,
	STATE_CONNECTING  = 3,
	STATE_ESTABLISHED = 4,
	STATE_CLOSING     = 5,
	STATE_ERROR       = 6,
	STATE_STOPPING    = 7
};

enum CtlCmdType {
	CMD_NONE          = -1,
	CMD_SESSION_EVENT = 1,
	CMD_TIMEOUT       = 2,
	CMD_RECONNECT     = 3,
	CMD_USER_REQUEST  = 4
};

struct CtlCmd {
	virtual ~CtlCmd();
	int eventId;
	int code;
	int retrySec;
	int status;
	int type;

	CtlCmd();
	explicit CtlCmd(int cmdType);
};

class CtlCmdQueueImpl;
class CtlThread;
class Context;

struct UserRequestBase {
	virtual ~UserRequestBase() {}
	int refCount;
	int state;
	int type;
};

struct UserRequestList {
	unsigned char storage[0x20];
	UserRequestList() {}
};

/* Base interfaces matching Sony's 5-base Ctl layout @ 0x81540360 */
class SessionHandlerBase {
public:
	virtual void OnSessionEvent(int eventId, int param) = 0;
	virtual void OnSessionPacket1(int sessionId, void **pktRef) = 0;
	virtual void OnSessionPacket2(int sessionId, void **pktRef) = 0;
	virtual void OnSessionPacket3(int sessionId, void **pktRef) = 0;
};

class ContextHandlerBase {
public:
	virtual void OnContextEvent(int sessionId, int eventType, int statusCode, void **pktRef, int userLo, int userHi) = 0;
};

class PresenceHandlerBase {
public:
	virtual void OnPresenceEvent(int userCtx, int state) = 0;
};

class CalloutHandlerBaseEx : public CalloutHandlerBase {
public:
	virtual void OnCalloutTimeout(void) = 0;
};

/* Forward helpers from sibling np_push TUs */
UserRequestList *UserRequestListInit(UserRequestList *list, void *mutex);
void UserRequestListTerm(UserRequestList *list);
void UserRequestListFind(void **outRef, UserRequestList *list, int reqId);
void UserRequestListSetResult(UserRequestBase *req, int errCode);
void UserRequestListFailAll(UserRequestList *list, int errCode);
void UserRequestListCleanup(UserRequestList *list);

CtlCmdQueueImpl *CtlCmdQueueCreate(void *raw);
void CtlCmdQueueDestroy(CtlCmdQueueImpl *queue);
int CtlCmdQueueInit(CtlCmdQueueImpl *queue);
int CtlCmdQueueWakeup(CtlCmdQueueImpl *queue);
int CtlCmdQueuePush(CtlCmdQueueImpl *queue, const CtlCmd *cmd, int timeout);
int CtlCmdQueuePop(CtlCmdQueueImpl *queue, CtlCmd *outCmd, int timeout);
int CtlCmdQueueDrain(CtlCmdQueueImpl *queue, CtlCmd *outCmd);

CtlThread *CtlThreadCreate(void *raw, Ctl *ctl);
void CtlThreadDestroy(CtlThread *thread);
int CtlThreadInit(CtlThread *thread);
void CtlThreadJoin(CtlThread *thread);

Context *ContextCreate(Ctl *ctl);
void ContextDestroy(Context *ctx);
int ContextInit(Context *ctx);
/* Context methods declared in np_push_internal.h */

int PacketHasRetryInterval(void *pkt);
int PacketGetRetryInterval(void *pkt, int *outSec);
int PacketHasStatus(void *pkt);
int PacketGetStatusObject(void *pkt);
int PacketGetStatus(void *pkt, int *outStatus);

void CtlImpsCallback(const NpImpsSessionIdentity *session, int sessionState, int errorCode);

struct ListNode {
	ListNode *prev;
	ListNode *next;
	void *value;
	void *userdata;
};

struct HandlerList {
	ListNode *head;
	int count;
	void *allocator;
};

extern "C" {
extern void _Z27npImpsCoreRegisterCallbacksPK19NpImpsCoreCallbacksPi(const void *cb, int *outHandle);
}

class Ctl
	: public CalloutHandlerBase
	, public SessionHandlerBase
	, public ContextHandlerBase
	, public PresenceHandlerBase
	, public CalloutHandlerBaseEx
{
public:
	typedef int (Ctl::*StateFn)(CtlState *nextState);

	Ctl();
	virtual ~Ctl();

	virtual void OnSessionEvent(int eventId, int param);
	virtual void OnSessionPacket1(int sessionId, void **pktRef);
	virtual void OnSessionPacket2(int sessionId, void **pktRef);
	virtual void OnSessionPacket3(int sessionId, void **pktRef);
	virtual void OnContextEvent(int sessionId, int eventType, int statusCode, void **pktRef, int userLo, int userHi);
	virtual void OnPresenceEvent(int userCtx, int state);
	virtual void OnCalloutTimeout(void);

	int Init(void);
	inline __attribute__((always_inline)) int Start(void);
	void Stop(void);
	bool IsStarted(void) const { return m_ctlThread != NULL; }
	inline __attribute__((always_inline)) int RegisterHandler(void *handler);
	int RunLoop(void) __attribute__((always_inline));

	__attribute__((noinline)) int PostCmd(const CtlCmd *cmd, const SceUInt32 *allowedMask);
	void PostReconnect(void);
	inline __attribute__((always_inline)) void SetImpsOnline(bool online);
	inline __attribute__((always_inline)) bool IsImpsOnline(void) {
		SceNpCommonPs4_A2A8493B(m_mutex);
		bool online = m_impsOnline;
		SceNpCommonPs4_6BA5A164(m_mutex);
		return online;
	}

private:
	int EnsureContext(void);
	__attribute__((noinline)) void DestroyContext(int result, int *outRetrySec);
	__attribute__((noinline)) void NotifySessionPacket1(int sessionId, void **pktRef);
	__attribute__((noinline)) void NotifySessionPacket2(int sessionId, void **pktRef);
	__attribute__((noinline)) void NotifySessionPacket3(int sessionId, void **pktRef);
	__attribute__((noinline)) void NotifyContextEvent(int sessionId, int userLo, int userHi, int statusCode, void **pktRef);
	__attribute__((noinline)) void CompleteUserRequestCmd(const CtlCmd *cmd, int errCode);
	void Finalize(void);
	int SetReconnectTimer(bool retryMode, int retrySec);
	int ConnectSession(bool *outConnected, int *outErr);

	int ProcessUserRequestStartPresenceOnline(void **reqRef, bool *outConnect);
	int StateIdle_ProcessUserRequestSetPresenceOnline(int reqId, CtlState *nextState);
	int StateRunning_ProcessUserRequestSetPresenceOnline(int reqId, CtlState *nextState);
	__attribute__((noinline)) int StateConnecting_ProcessUserRequestSetPresenceOnline(int reqId);
	__attribute__((noinline)) int StateEstablished_ProcessUserRequestSetPresenceOnline(int reqId);

	int StateInvalid(CtlState *nextState);
	int StateIdle(CtlState *nextState);
	int StateRunning(CtlState *nextState);
	int StateConnecting(CtlState *nextState);
	int StateEstablished(CtlState *nextState);
	int StateClosing(CtlState *nextState);
	__attribute__((noinline)) int StateError(CtlState *nextState);

	unsigned char m_mutex[0x0C];   /* +0x14 */
	int m_state;                   /* +0x20 */
	CtlCmdQueueImpl *m_queue;      /* +0x24 */
	CtlThread *m_ctlThread;        /* +0x28 */
	Context *m_context;            /* +0x2C */
	int m_lastError;               /* +0x30 */
	int m_impsHandle;              /* +0x34 */
	HandlerList m_handlers;        /* +0x38 */
	HandlerList m_presenceCbs;     /* +0x44 */
	UserRequestList m_userReqList; /* +0x50 */
	bool m_stopFlag;               /* +0x70 */
	int m_retrySec;                /* +0x74 */
	SceUInt64 m_retryCount;        /* +0x78 */
	unsigned char m_callout[0x30]; /* +0x80 */
	bool m_impsOnline;             /* +0xB0 */

	static const StateFn s_stateHandlers[8];
};

const Ctl::StateFn Ctl::s_stateHandlers[8] = {
	&Ctl::StateInvalid,
	&Ctl::StateIdle,
	&Ctl::StateRunning,
	&Ctl::StateConnecting,
	&Ctl::StateEstablished,
	&Ctl::StateClosing,
	&Ctl::StateError,
	&Ctl::StateInvalid
};

Ctl::Ctl()
{
	SceNpCommonPs4_4266D870(m_mutex);
	m_state = STATE_INVALID;
	m_queue = NULL;
	m_ctlThread = NULL;
	m_context = NULL;
	m_impsHandle = 0;
	m_handlers.head = NULL;
	m_handlers.count = 0;
	m_handlers.allocator = GetAllocator();
	m_presenceCbs.head = NULL;
	m_presenceCbs.count = 0;
	m_presenceCbs.allocator = GetAllocator();
	UserRequestListInit(&m_userReqList, m_mutex);
	m_stopFlag = false;
	m_retrySec = 0;
	m_retryCount = 0;
	SceNpCommonPs4_1CC3A645(m_callout, GetCalloutContext());
	m_impsOnline = false;
}

Ctl::~Ctl()
{
	if (m_ctlThread != NULL) {
		m_stopFlag = true;
		CtlCmdQueueWakeup(m_queue);
		SceNpCommonPs4_2C0585AD(m_ctlThread, 0);
		CtlThreadDestroy(m_ctlThread);
		m_ctlThread = NULL;
	}
	DestroyContext((int)0x8055A215u, NULL);
	if (m_queue != NULL)
		CtlCmdQueueDestroy(m_queue);
	if (m_impsHandle != 0)
		npImpsCoreUnregisterCallbacks(m_impsHandle);
	SceNpCommonPs4_941B0290(m_callout);
	UserRequestListTerm(&m_userReqList);

	if (m_presenceCbs.head != NULL) {
		ListNode *n = m_presenceCbs.head->next;
		while (n != m_presenceCbs.head) {
			ListNode *next = n->next;
			if (m_presenceCbs.allocator != NULL)
				SceNpCommonPs4_6B428829(m_presenceCbs.allocator, n);
			n = next;
		}
		if (m_presenceCbs.allocator != NULL)
			SceNpCommonPs4_6B428829(m_presenceCbs.allocator, m_presenceCbs.head);
	}
	if (m_handlers.head != NULL) {
		ListNode *n = m_handlers.head->next;
		while (n != m_handlers.head) {
			ListNode *next = n->next;
			if (m_handlers.allocator != NULL)
				SceNpCommonPs4_6B428829(m_handlers.allocator, n);
			n = next;
		}
		if (m_handlers.allocator != NULL)
			SceNpCommonPs4_6B428829(m_handlers.allocator, m_handlers.head);
	}
	SceNpCommonPs4_294F0B1A(m_mutex);
}

int Ctl::Init(void)
{
	if (m_queue != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kNpPushCtlFile, 213,
			"ASSERT", "m_queue == 0"));
	}

	int ret = SceNpCommonPs4_8AA7E995(m_mutex, "SceNpPushCtl", 1);
	if (ret < 0)
		return ret;

	void *qraw = SceNpCommonPs4_0C922423(0x50, GetAllocator());
	m_queue = (qraw != NULL) ? CtlCmdQueueCreate(qraw) : NULL;
	if (m_queue == NULL) {
		ret = NP_PUSH_ERROR_OUT_OF_MEMORY;
	} else {
		ret = CtlCmdQueueInit(m_queue);
	}
	if (ret >= 0) {
		NpImpsCoreCallbacks callbacks;
		sceClibMemset(&callbacks, 0, sizeof(callbacks));
		callbacks.onSessionState = CtlImpsCallback;
		ret = npImpsCoreRegisterCallbacks(&callbacks, &m_impsHandle);
	}

	if (ret >= 0) {
		SceNpCommonPs4_A2A8493B(m_mutex);
		m_state = STATE_INVALID;
		SceNpCommonPs4_6BA5A164(m_mutex);
		SceNpCommonPs4_7A30E24E(m_callout);
		return 0;
	}

	if (m_impsHandle != 0) {
		npImpsCoreUnregisterCallbacks(m_impsHandle);
		m_impsHandle = 0;
	}
	if (m_queue != NULL) {
		CtlCmdQueueDestroy(m_queue);
		m_queue = NULL;
	}
	SceNpCommonPs4_63EED478(m_mutex);
	return ret;
}

inline __attribute__((always_inline)) int Ctl::Start(void)
{
	if (m_ctlThread != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Start", kNpPushCtlFile, 497,
			"ASSERT", "m_ctlThread == 0"));
	}

	void *traw = SceNpCommonPs4_0C922423(0x40, GetAllocator());
	m_ctlThread = (traw != NULL) ? CtlThreadCreate(traw, this) : NULL;
	if (m_ctlThread == NULL)
		return NP_PUSH_ERROR_OUT_OF_MEMORY;

	int ret = CtlThreadInit(m_ctlThread);
	if (ret >= 0) {
		SceNpCommonPs4_A2A8493B(m_mutex);
		m_state = STATE_RUNNING;
		SceNpCommonPs4_6BA5A164(m_mutex);
		m_stopFlag = false;
		ret = SceNpCommonPs4_8CBDFDB7(m_ctlThread);
		if (ret >= 0)
			return 0;
	}

	if (m_ctlThread != NULL) {
		CtlThreadDestroy(m_ctlThread);
		m_ctlThread = NULL;
	}
	SceNpCommonPs4_A2A8493B(m_mutex);
	m_state = STATE_INVALID;
	SceNpCommonPs4_6BA5A164(m_mutex);
	SceNpCommonPs4_7A30E24E(m_callout);
	return ret;
}

void Ctl::Stop(void)
{
	if (m_ctlThread != NULL) {
		m_stopFlag = true;
		CtlCmdQueueWakeup(m_queue);
		CtlThreadJoin(m_ctlThread);
		CtlThreadDestroy(m_ctlThread);
		m_ctlThread = NULL;
	}
}

void Ctl::DestroyContext(int result, int *outRetrySec)
{
	if (result == 0) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"DestroyContext", kNpPushCtlFile, 748,
			"ASSERT", "result != 0"));
	}

	SceNpCommonPs4_A2A8493B(m_mutex);
	if (m_context != NULL) {
		if (outRetrySec != NULL)
			*outRetrySec = static_cast<int>(m_context->GetSessionError());
		m_context->NotifyError(result);
		ContextDestroy(m_context);
		m_context = NULL;
	} else if (outRetrySec != NULL) {
		*outRetrySec = 0;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
}

void Ctl::CompleteUserRequestCmd(const CtlCmd *cmd, int errCode)
{
	if (cmd->type != CMD_USER_REQUEST)
		return;
	void *ref = NULL;
	UserRequestListFind(&ref, &m_userReqList, cmd->eventId);
	if (ref != NULL) {
		UserRequestListSetResult((UserRequestBase *)ref, errCode);
		SceNpCommonPs4_93C97239(ref);
	}
}

void Ctl::Finalize(void)
{
	if (m_state != STATE_STOPPING) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Finalize", kNpPushCtlFile, 148,
			"ASSERT", "m_state == STATE_STOPPING"));
	}

	SceNpCommonPs4_7A30E24E(m_callout);
	while (SceNpCommonPs4_DC7BB7F1(m_queue) == 0) {
		CtlCmd cmd;
		if (CtlCmdQueueDrain(m_queue, &cmd) == 0)
			CompleteUserRequestCmd(&cmd, (int)0x8055A215u);
	}
	DestroyContext((int)0x8055A215u, NULL);
	UserRequestListFailAll(&m_userReqList, (int)0x8055A215u);
	UserRequestListCleanup(&m_userReqList);
}

int Ctl::PostCmd(const CtlCmd *cmd, const SceUInt32 *allowedMask)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	if (m_state == STATE_STOPPING ||
	    (allowedMask != NULL && (((1u << m_state) & *allowedMask) == 0))) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A20Bu;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	int ret = CtlCmdQueuePush(m_queue, cmd, 30000000);
	return (ret >= 0) ? 0 : ret;
}

void Ctl::PostReconnect(void)
{
	CtlCmd cmd(CMD_RECONNECT);
	SceUInt32 mask = 0x7Fu;
	PostCmd(&cmd, &mask);
}

inline __attribute__((always_inline)) void Ctl::SetImpsOnline(bool online)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	m_impsOnline = online;
	SceNpCommonPs4_6BA5A164(m_mutex);
	CtlCmd cmd(CMD_RECONNECT);
	SceUInt32 mask = 0x7Fu;
	PostCmd(&cmd, &mask);
}

void Ctl::OnCalloutTimeout(void)
{
	PostReconnect();
}

void Ctl::OnSessionEvent(int eventId, int param)
{
	if (m_handlers.head != NULL) {
		for (ListNode *n = m_handlers.head->next; n != m_handlers.head; n = n->next) {
			SessionHandlerBase *h = (SessionHandlerBase *)n->value;
			h->OnSessionEvent(eventId, param);
		}
	}
	CtlCmd cmd(CMD_SESSION_EVENT);
	cmd.eventId = eventId;
	cmd.code = param;
	CtlCmdQueuePush(m_queue, &cmd, 0);
}

void Ctl::NotifySessionPacket1(int sessionId, void **pktRef)
{
	if (m_handlers.head != NULL) {
		for (ListNode *n = m_handlers.head->next; n != m_handlers.head; n = n->next) {
			SessionHandlerBase *h = (SessionHandlerBase *)n->value;
			void *ref = *pktRef;
			if (ref != NULL)
				SceNpCommonPs4_64BAC888(ref);
			h->OnSessionPacket1(sessionId, &ref);
			if (ref != NULL)
				SceNpCommonPs4_93C97239(ref);
		}
	}
}

void Ctl::NotifySessionPacket2(int sessionId, void **pktRef)
{
	if (m_handlers.head != NULL) {
		for (ListNode *n = m_handlers.head->next; n != m_handlers.head; n = n->next) {
			SessionHandlerBase *h = (SessionHandlerBase *)n->value;
			void *ref = *pktRef;
			if (ref != NULL)
				SceNpCommonPs4_64BAC888(ref);
			h->OnSessionPacket2(sessionId, &ref);
			if (ref != NULL)
				SceNpCommonPs4_93C97239(ref);
		}
	}
}

void Ctl::NotifySessionPacket3(int sessionId, void **pktRef)
{
	if (m_handlers.head != NULL) {
		for (ListNode *n = m_handlers.head->next; n != m_handlers.head; n = n->next) {
			SessionHandlerBase *h = (SessionHandlerBase *)n->value;
			void *ref = *pktRef;
			if (ref != NULL)
				SceNpCommonPs4_64BAC888(ref);
			h->OnSessionPacket3(sessionId, &ref);
			if (ref != NULL)
				SceNpCommonPs4_93C97239(ref);
		}
	}
}

void Ctl::NotifyContextEvent(int sessionId, int userLo, int userHi, int statusCode, void **pktRef)
{
	if (m_handlers.head != NULL) {
		for (ListNode *n = m_handlers.head->next; n != m_handlers.head; n = n->next) {
			ContextHandlerBase *h = (ContextHandlerBase *)n->value;
			void *ref = *pktRef;
			if (ref != NULL)
				SceNpCommonPs4_64BAC888(ref);
			h->OnContextEvent(sessionId, userLo, userHi, &ref, statusCode, 0);
			if (ref != NULL)
				SceNpCommonPs4_93C97239(ref);
		}
	}
}

void Ctl::OnSessionPacket1(int sessionId, void **pktRef)
{
	NotifySessionPacket1(sessionId, pktRef);
}

void Ctl::OnSessionPacket2(int sessionId, void **pktRef)
{
	NotifySessionPacket2(sessionId, pktRef);
}

void Ctl::OnSessionPacket3(int sessionId, void **pktRef)
{
	NotifySessionPacket3(sessionId, pktRef);
}

void Ctl::OnContextEvent(int sessionId, int eventType, int statusCode, void **pktRef, int userLo, int userHi)
{
	if (eventType == 0) {
		int retrySec = 0;
		int status = -1;
		if (*pktRef != NULL && PacketHasRetryInterval(*pktRef)) {
			if (PacketGetRetryInterval(*pktRef, &retrySec) < 0)
				retrySec = 0;
		}
		if (*pktRef != NULL && PacketHasStatus(*pktRef) && PacketGetStatusObject(*pktRef)) {
			if (PacketGetStatus(*pktRef, &status) < 0)
				status = -1;
		}
		CtlCmd cmd(CMD_TIMEOUT);
		cmd.eventId = sessionId;
		cmd.code = statusCode;
		cmd.retrySec = retrySec;
		cmd.status = status;
		CtlCmdQueuePush(m_queue, &cmd, 0);
	} else if (eventType == 2) {
		NotifyContextEvent(sessionId, userLo, userHi, statusCode, pktRef);
	}
}

void Ctl::OnPresenceEvent(int userCtx, int state)
{
	typedef void (*PresFn)(int, int, void *);
	if (m_presenceCbs.head != NULL) {
		for (ListNode *n = m_presenceCbs.head->next; n != m_presenceCbs.head; n = n->next) {
			((PresFn)n->value)(userCtx + 4, state, n->userdata);
		}
	}
}

int Ctl::EnsureContext(void)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	if (m_context != NULL) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return 0;
	}
	m_context = ContextCreate(this);
	if (m_context == NULL) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}
	int ret = ContextInit(m_context);
	if (ret < 0) {
		ContextDestroy(m_context);
		m_context = NULL;
		SceNpCommonPs4_6BA5A164(m_mutex);
		return ret;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return 0;
}

int Ctl::SetReconnectTimer(bool retryMode, int retrySec)
{
	if (retrySec != 0)
		m_retrySec = retrySec;
	int usec;
	if (retryMode) {
		if (m_retryCount == 0) {
			usec = 1000000;
		} else {
			usec = (m_retrySec != 0) ? (1000000 * m_retrySec) : 60000000;
		}
		int ret = SceNpCommonPs4_ED3D9A81(m_callout, usec, (void *)(CalloutHandlerBaseEx *)this);
		if (ret < 0)
			return ret;
		m_retryCount++;
		return 0;
	} else {
		usec = (m_retrySec != 0) ? (1000000 * m_retrySec) : 60000000;
		int ret = SceNpCommonPs4_ED3D9A81(m_callout, usec, (void *)(CalloutHandlerBaseEx *)this);
		if (ret < 0)
			return ret;
		m_retryCount = 0;
		return 0;
	}
}

int Ctl::ConnectSession(bool *outConnected, int *outErr)
{
	if (m_context == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"ConnectSession", kNpPushCtlFile, 1062,
			"ASSERT", "m_context != 0"));
	}
	if (m_state != STATE_IDLE && m_state != STATE_RUNNING) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"ConnectSession", kNpPushCtlFile, 1063,
			"ASSERT", "m_state == STATE_IDLE || m_state == STATE_RUNNING"));
	}

	*outConnected = false;
	if (outErr != NULL)
		*outErr = 0;
	SceNpCommonPs4_7A30E24E(m_callout);

	SceNpCommonPs4_A2A8493B(m_mutex);
	bool online = m_impsOnline;
	SceNpCommonPs4_6BA5A164(m_mutex);

	if (online) {
		int ret = m_context->ConnectSession(this);
		if (ret < 0)
			return ret;
		*outConnected = true;
	} else {
		int ret = SetReconnectTimer(false, 0);
		if (ret < 0)
			return ret;
		if (outErr != NULL)
			*outErr = (int)0x8055A22Au;
		*outConnected = false;
	}
	return 0;
}

int Ctl::ProcessUserRequestStartPresenceOnline(void **reqRef, bool *outConnect)
{
	UserRequestBase *req = (UserRequestBase *)(*reqRef);
	if (req->type != 0) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"ProcessUserRequestStartPresenceOnline", kNpPushCtlFile, 1626,
			"ASSERT", "req->GetType() == UserRequest::TYPE_SET_PRESENCE_ONLINE"));
	}

	bool connect = false;
	SceNpCommonPs4_A2A8493B(m_mutex);
	int ret = EnsureContext();
	if (ret >= 0) {
		ret = m_context->SyncAccounts(static_cast<int>(reinterpret_cast<uintptr_t>(this)));
		if (ret >= 0) {
			void *ref = *reqRef;
			if (ref != NULL)
				SceNpCommonPs4_64BAC888(ref);
			ret = m_context->HandleRequest(&ref, &connect);
			if (ref != NULL)
				SceNpCommonPs4_93C97239(ref);
		}
	}
	if (ret >= 0) {
		if (outConnect != NULL)
			*outConnect = connect;
		SceNpCommonPs4_6BA5A164(m_mutex);
		return 0;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return ret;
}

int Ctl::StateIdle_ProcessUserRequestSetPresenceOnline(int reqId, CtlState *nextState)
{
	if (m_state != STATE_IDLE) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StateIdle_ProcessUserRequestSetPresenceOnline", kNpPushCtlFile, 1673,
			"ASSERT", "m_state == STATE_IDLE"));
	}
	int err = 0;
	void *ref = NULL;
	UserRequestListFind(&ref, &m_userReqList, reqId);
	if (ref == NULL)
		return 0;

	bool needConnect = false;
	void *refCopy = ref;
	SceNpCommonPs4_64BAC888(refCopy);
	int ret = ProcessUserRequestStartPresenceOnline(&refCopy, &needConnect);
	if (refCopy != NULL)
		SceNpCommonPs4_93C97239(refCopy);

	if (ret >= 0 && needConnect) {
		bool connected = false;
		ret = ConnectSession(&connected, &err);
		if (ret >= 0 && err >= 0 && connected)
			*nextState = STATE_CONNECTING;
	}
	if (ret < 0 || err < 0) {
		if (err == 0 && ret < 0)
			err = ret;
		if (err < 0)
			UserRequestListSetResult((UserRequestBase *)ref, err);
		SceNpCommonPs4_93C97239(ref);
		return ret;
	}
	SceNpCommonPs4_93C97239(ref);
	return 0;
}

int Ctl::StateRunning_ProcessUserRequestSetPresenceOnline(int reqId, CtlState *nextState)
{
	if (m_state != STATE_RUNNING) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StateRunning_ProcessUserRequestSetPresenceOnline", kNpPushCtlFile, 1726,
			"ASSERT", "m_state == STATE_RUNNING"));
	}
	int err = 0;
	void *ref = NULL;
	UserRequestListFind(&ref, &m_userReqList, reqId);
	if (ref == NULL)
		return 0;

	bool needConnect = false;
	void *refCopy = ref;
	SceNpCommonPs4_64BAC888(refCopy);
	int ret = ProcessUserRequestStartPresenceOnline(&refCopy, &needConnect);
	if (refCopy != NULL)
		SceNpCommonPs4_93C97239(refCopy);

	if (ret >= 0 && needConnect) {
		bool connected = false;
		ret = ConnectSession(&connected, &err);
		if (ret >= 0 && err >= 0 && connected)
			*nextState = STATE_CONNECTING;
	}
	if (ret < 0 || err < 0) {
		if (err == 0 && ret < 0)
			err = ret;
		if (err < 0)
			UserRequestListSetResult((UserRequestBase *)ref, err);
		SceNpCommonPs4_93C97239(ref);
		return ret;
	}
	SceNpCommonPs4_93C97239(ref);
	return 0;
}

int Ctl::StateConnecting_ProcessUserRequestSetPresenceOnline(int reqId)
{
	if (m_state != STATE_CONNECTING) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StateConnecting_ProcessUserRequestSetPresenceOnline", kNpPushCtlFile, 1779,
			"ASSERT", "m_state == STATE_CONNECTING"));
	}
	void *ref = NULL;
	UserRequestListFind(&ref, &m_userReqList, reqId);
	if (ref == NULL)
		return 0;

	void *refCopy = ref;
	SceNpCommonPs4_64BAC888(refCopy);
	int ret = ProcessUserRequestStartPresenceOnline(&refCopy, NULL);
	if (refCopy != NULL)
		SceNpCommonPs4_93C97239(refCopy);

	if (ret < 0) {
		UserRequestListSetResult((UserRequestBase *)ref, ret);
		SceNpCommonPs4_93C97239(ref);
		return ret;
	}
	SceNpCommonPs4_93C97239(ref);
	return 0;
}

int Ctl::StateEstablished_ProcessUserRequestSetPresenceOnline(int reqId)
{
	if (m_state != STATE_ESTABLISHED) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StateEstablished_ProcessUserRequestSetPresenceOnline", kNpPushCtlFile, 1810,
			"ASSERT", "m_state == STATE_ESTABLISHED"));
	}
	void *ref = NULL;
	UserRequestListFind(&ref, &m_userReqList, reqId);
	if (ref == NULL)
		return 0;

	void *refCopy = ref;
	SceNpCommonPs4_64BAC888(refCopy);
	int ret = ProcessUserRequestStartPresenceOnline(&refCopy, NULL);
	if (refCopy != NULL)
		SceNpCommonPs4_93C97239(refCopy);

	if (ret >= 0)
		ret = m_context->Update(static_cast<int>(reinterpret_cast<uintptr_t>(this)), static_cast<int>(reinterpret_cast<uintptr_t>(this)));
	if (ret < 0) {
		UserRequestListSetResult((UserRequestBase *)ref, ret);
		SceNpCommonPs4_93C97239(ref);
		return ret;
	}
	SceNpCommonPs4_93C97239(ref);
	return 0;
}

int Ctl::StateInvalid(CtlState *nextState)
{
	(void)nextState;
	return (int)0x8055A20Bu;
}

int Ctl::StateIdle(CtlState *nextState)
{
	CtlCmd cmd;
	int ret;
	for (;;) {
		ret = CtlCmdQueuePop(m_queue, &cmd, 0);
		if (ret < 0)
			return ret;
		if (cmd.type != CMD_SESSION_EVENT ||
		    (m_context != NULL && static_cast<int>(m_context->GetSessionId()) == cmd.eventId))
			break;
		CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
	}

	SceNpCommonPs4_A2A8493B(m_mutex);
	bool online = m_impsOnline;
	SceNpCommonPs4_6BA5A164(m_mutex);
	if (!online) {
		CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
		*nextState = STATE_IDLE;
		return 0;
	}

	if (cmd.type == CMD_RECONNECT) {
		ret = EnsureContext();
		if (ret < 0)
			return ret;
		bool connected = false;
		ret = ConnectSession(&connected, NULL);
		if (ret < 0)
			return ret;
		ret = m_context->Update(static_cast<int>(reinterpret_cast<uintptr_t>(this)), static_cast<int>(reinterpret_cast<uintptr_t>(this)));
		if (ret < 0)
			return ret;
		if (connected)
			*nextState = STATE_CONNECTING;
	} else if (cmd.type == CMD_USER_REQUEST) {
		if (cmd.code != 0) {
			CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
		} else {
			ret = StateIdle_ProcessUserRequestSetPresenceOnline(cmd.eventId, nextState);
			if (ret < 0)
				return ret;
		}
	} else {
		CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
	}
	return 0;
}

int Ctl::StateRunning(CtlState *nextState)
{
	CtlCmd cmd;
	int ret;
	for (;;) {
		ret = CtlCmdQueuePop(m_queue, &cmd, 0);
		if (ret < 0)
			return ret;
		if (cmd.type != CMD_SESSION_EVENT ||
		    (m_context != NULL && static_cast<int>(m_context->GetSessionId()) == cmd.eventId))
			break;
		CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
	}

	SceNpCommonPs4_A2A8493B(m_mutex);
	bool online = m_impsOnline;
	SceNpCommonPs4_6BA5A164(m_mutex);
	if (!online) {
		CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
		*nextState = STATE_IDLE;
		return 0;
	}

	if (cmd.type == CMD_RECONNECT) {
		ret = EnsureContext();
		if (ret < 0)
			return ret;
		bool connected = false;
		ret = ConnectSession(&connected, NULL);
		if (ret < 0)
			return ret;
		ret = m_context->Update(static_cast<int>(reinterpret_cast<uintptr_t>(this)), static_cast<int>(reinterpret_cast<uintptr_t>(this)));
		if (ret < 0)
			return ret;
		if (connected)
			*nextState = STATE_CONNECTING;
	} else if (cmd.type == CMD_USER_REQUEST) {
		if (cmd.code != 0) {
			CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
		} else {
			ret = StateRunning_ProcessUserRequestSetPresenceOnline(cmd.eventId, nextState);
			if (ret < 0)
				return ret;
		}
	} else {
		CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
	}
	return 0;
}

int Ctl::StateConnecting(CtlState *nextState)
{
	if (m_context == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StateConnecting", kNpPushCtlFile, 1373,
			"ASSERT", "m_context != 0"));
	}

	CtlCmd cmd;
	int ret;
	for (;;) {
		ret = CtlCmdQueuePop(m_queue, &cmd, 0);
		if (ret < 0)
			return ret;
		if (cmd.type != CMD_SESSION_EVENT ||
		    (m_context != NULL && static_cast<int>(m_context->GetSessionId()) == cmd.eventId))
			break;
		CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
	}

	if (cmd.type == CMD_SESSION_EVENT) {
		if (cmd.code == 1) {
			ret = m_context->SyncAccounts(static_cast<int>(reinterpret_cast<uintptr_t>(this)));
			if (ret < 0)
				return ret;
			ret = m_context->Update(static_cast<int>(reinterpret_cast<uintptr_t>(this)), static_cast<int>(reinterpret_cast<uintptr_t>(this)));
			if (ret < 0)
				return ret;
			m_retryCount = 0;
			m_retrySec = 0;
			*nextState = STATE_ESTABLISHED;
		} else if (cmd.code == 3) {
			*nextState = STATE_CLOSING;
		} else {
			CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
		}
	} else if (cmd.type == CMD_RECONNECT) {
		ret = m_context->Update(static_cast<int>(reinterpret_cast<uintptr_t>(this)), static_cast<int>(reinterpret_cast<uintptr_t>(this)));
		if (ret < 0)
			return ret;
		*nextState = STATE_CONNECTING;
	} else if (cmd.type == CMD_USER_REQUEST) {
		if (cmd.code == 0) {
			ret = StateConnecting_ProcessUserRequestSetPresenceOnline(cmd.eventId);
			if (ret < 0)
				return ret;
		} else {
			CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
		}
	} else {
		CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
	}
	return 0;
}

int Ctl::StateEstablished(CtlState *nextState)
{
	if (m_context == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StateEstablished", kNpPushCtlFile, 1449,
			"ASSERT", "m_context"));
	}

	CtlCmd cmd;
	int ret;
	for (;;) {
		ret = CtlCmdQueuePop(m_queue, &cmd, 0);
		if (ret < 0)
			return ret;
		if (cmd.type != CMD_SESSION_EVENT ||
		    (m_context != NULL && static_cast<int>(m_context->GetSessionId()) == cmd.eventId))
			break;
		CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
	}

	if (cmd.type == CMD_SESSION_EVENT) {
		if (cmd.code == 3) {
			*nextState = STATE_CLOSING;
		} else {
			CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
		}
	} else if (cmd.type == CMD_TIMEOUT) {
		ret = m_context->DispatchEvent(cmd.eventId);
		if (ret < 0)
			return ret;
		ret = m_context->Update(static_cast<int>(reinterpret_cast<uintptr_t>(this)), static_cast<int>(reinterpret_cast<uintptr_t>(this)));
		if (ret < 0)
			return ret;
	} else if (cmd.type == CMD_RECONNECT) {
		ret = m_context->SyncAccounts(static_cast<int>(reinterpret_cast<uintptr_t>(this)));
		if (ret < 0)
			return ret;
		ret = m_context->Update(static_cast<int>(reinterpret_cast<uintptr_t>(this)), static_cast<int>(reinterpret_cast<uintptr_t>(this)));
		if (ret < 0)
			return ret;
		*nextState = STATE_ESTABLISHED;
	} else if (cmd.type == CMD_USER_REQUEST) {
		if (cmd.code == 0) {
			ret = StateEstablished_ProcessUserRequestSetPresenceOnline(cmd.eventId);
			if (ret < 0)
				return ret;
		} else {
			CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
		}
	} else {
		CompleteUserRequestCmd(&cmd, (int)0x8055A20Bu);
	}
	return 0;
}

int Ctl::StateClosing(CtlState *nextState)
{
	int retrySec = 0;
	m_context->DisconnectSession(reinterpret_cast<SceUInt32 *>(&retrySec));

	SceNpCommonPs4_A2A8493B(m_mutex);
	bool online = m_impsOnline;
	SceNpCommonPs4_6BA5A164(m_mutex);

	if (online) {
		int ret = SetReconnectTimer(true, retrySec);
		if (ret < 0)
			return ret;
		*nextState = STATE_RUNNING;
	} else {
		*nextState = STATE_IDLE;
	}
	return 0;
}

int Ctl::StateError(CtlState *nextState)
{
	int retrySec = 0;
	DestroyContext(m_lastError, &retrySec);

	SceNpCommonPs4_A2A8493B(m_mutex);
	bool online = m_impsOnline;
	SceNpCommonPs4_6BA5A164(m_mutex);

	if (online) {
		int ret = SetReconnectTimer(false, retrySec);
		if (ret < 0)
			return ret;
		*nextState = STATE_RUNNING;
	} else {
		*nextState = STATE_IDLE;
	}
	return 0;
}

int Ctl::RunLoop(void)
{
	while (!m_stopFlag) {
		CtlState next = (CtlState)m_state;
		int ret = (this->*s_stateHandlers[next])(&next);
		if (!m_stopFlag) {
			if (ret < 0) {
				m_lastError = ret;
				SceNpCommonPs4_A2A8493B(m_mutex);
				m_state = STATE_ERROR;
				SceNpCommonPs4_6BA5A164(m_mutex);
				SceNpCommonPs4_7A30E24E(m_callout);
			} else if (m_state != (int)next) {
				SceNpCommonPs4_A2A8493B(m_mutex);
				m_state = (int)next;
				SceNpCommonPs4_6BA5A164(m_mutex);
				if (next != STATE_RUNNING)
					SceNpCommonPs4_7A30E24E(m_callout);
				if (next == STATE_STOPPING)
					Finalize();
			}
			UserRequestListCleanup(&m_userReqList);
		}
	}
	SceNpCommonPs4_A2A8493B(m_mutex);
	m_state = STATE_STOPPING;
	SceNpCommonPs4_6BA5A164(m_mutex);
	SceNpCommonPs4_7A30E24E(m_callout);
	Finalize();
	return 0;
}

void CtlImpsCallback(const NpImpsSessionIdentity *session, int sessionState, int errorCode)
{
	(void)session;
	(void)errorCode;
	Ctl *ctl = s_instance;
	if (sessionState == 6) {
		if (ctl != NULL)
			ctl->SetImpsOnline(true);
	} else {
		if (ctl != NULL)
			ctl->SetImpsOnline(false);
	}
}

int CtlRunLoop(Ctl *ctl)
{
	return ctl->RunLoop();
}

int InitCtlInstance(void)
{
	if (s_instance != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"InitInstance", kNpPushCtlFile, 2099,
			"ASSERT", "s_instance == 0"));
	}
	Ctl *inst = NULL;
	void *mem = SceNpCommonPs4_0C922423(sizeof(Ctl), GetAllocator());
	if (mem != NULL)
		inst = new (mem) Ctl();
	s_instance = inst;
	if (inst == NULL)
		return NP_PUSH_ERROR_OUT_OF_MEMORY;

	int ret = inst->Init();
	if (ret < 0) {
		delete s_instance;
		s_instance = NULL;
		return ret;
	}
	return 0;
}

void TermCtlInstance(void)
{
	if (s_instance != NULL)
		delete s_instance;
	s_instance = NULL;
}

Ctl *GetCtlInstance(void)
{
	return s_instance;
}

bool CtlIsStarted(Ctl *ctl)
{
	return ctl->IsStarted();
}

int CtlStart(Ctl *ctl)
{
	return ctl->Start();
}

void CtlStop(Ctl *ctl)
{
	ctl->Stop();
}

void CtlOnContextTimeout(Ctl *ctl)
{
	ctl->OnCalloutTimeout();
}

inline __attribute__((always_inline)) int Ctl::RegisterHandler(void *handler)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	PushRefList *list = reinterpret_cast<PushRefList *>(&m_handlers);
	PushListNode *node = NULL;
	PushRefList::PushBackPtr(&node, list, &handler);
	SceNpCommonPs4_6BA5A164(m_mutex);
	return (node != NULL) ? 0 : NP_PUSH_ERROR_OUT_OF_MEMORY;
}

int CtlRegisterHandler(Ctl *ctl, void *handler)
{
	return ctl->RegisterHandler(handler);
}

bool CtlIsRunning(Ctl *ctl)
{
	return ctl->IsImpsOnline();
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
