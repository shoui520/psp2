/*
 * np_websocket_core.cpp: SceNpWebSocket header list, teardown, WsCore, and WsState base
 * (3.650.011-CEX: 0x813FB316..0x813FC8EE, compiled at -O0).
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include "np_websocket_internal.h"

#define NP_WS_NET_ERR_ALREADY_CLOSED		(-2143223537)	/* 0x8041010F */
#define NP_WS_ERROR_HEADER_NOT_FOUND		(-2141871859)	/* 0x8055A10D */

/* Additional NpCommonPs4 mutex/event helpers */
extern int SceNpCommonPs4_C78F5DF5(NpWsMutex *mutex);
extern int SceNpCommonPs4_63EED478(NpWsMutex *mutex);

/* Forward-declared state subclasses & filters constructed by WsCore::Init */

/* 0x813FB316 */
int npWsClearHeaders(NpWebSocketConnection *conn)
{
	if (conn == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;

	for (int i = 0; i < conn->headerCount; ++i) {
		if (conn->headerNames[i] != NULL) {
			SceNpCommonPs4_6B428829(&conn->allocator, conn->headerNames[i]);
			conn->headerNames[i] = NULL;
		}
		if (conn->headerValues[i] != NULL) {
			SceNpCommonPs4_6B428829(&conn->allocator, conn->headerValues[i]);
			conn->headerValues[i] = NULL;
		}
	}
	conn->headerCount = 0;
	return 0;
}

/* 0x813FB3D6 */
int npWsAddHeader(NpWebSocketConnection *conn, const char *name, SceSize nameLen,
		  const char *value, SceSize valueLen)
{
	int ret = 0;
	int idx = 0;
	char *dstName = NULL;
	char *dstVal = NULL;
	SceSize len = 0;

	if (conn == NULL || name == NULL || value == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	if (conn->headerCount + 1 >= NP_WS_MAX_HEADERS) {
		npWsRemoveHeader(conn, name, nameLen);
		return NP_WS_ERROR_HEADER_LIMIT;
	}

	idx = conn->headerCount;
	len = sceClibStrnlen(name, nameLen);
	if (len == 0) {
		npWsRemoveHeader(conn, name, nameLen);
		return NP_WS_ERROR_INVALID_ARGUMENT;
	}
	conn->headerNames[idx] = static_cast<char *>(
		SceNpCommonPs4_AA980113(&conn->allocator, len + 1));
	if (conn->headerNames[idx] == NULL) {
		npWsRemoveHeader(conn, name, nameLen);
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	dstName = conn->headerNames[idx];
	sceClibStrncpy(dstName, name, len);
	dstName[len] = '\0';

	len = sceClibStrnlen(value, valueLen);
	if (len == 0) {
		npWsRemoveHeader(conn, name, nameLen);
		return NP_WS_ERROR_INVALID_ARGUMENT;
	}
	conn->headerValues[idx] = static_cast<char *>(
		SceNpCommonPs4_AA980113(&conn->allocator, len + 1));
	if (conn->headerValues[idx] == NULL) {
		npWsRemoveHeader(conn, name, nameLen);
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	dstVal = conn->headerValues[idx];
	sceClibStrncpy(dstVal, value, len);
	dstVal[len] = '\0';

	++conn->headerCount;
	return ret;
}

/* 0x813FB558 */
int npWsRemoveHeader(NpWebSocketConnection *conn, const char *name, SceSize nameLen)
{
	int found = 0;
	int matchIdx = 0;

	if (conn == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;

	for (int i = 0; i < conn->headerCount; ++i) {
		if (conn->headerNames[i] != NULL &&
		    sceClibStrncmp(conn->headerNames[i], name, nameLen) == 0) {
			found = 1;
			matchIdx = i;
			break;
		}
	}
	if (!found)
		return NP_WS_ERROR_HEADER_NOT_FOUND;

	if (conn->headerNames[matchIdx] != NULL) {
		SceNpCommonPs4_6B428829(&conn->allocator, conn->headerNames[matchIdx]);
		conn->headerNames[matchIdx] = NULL;
	}
	if (conn->headerValues[matchIdx] != NULL) {
		SceNpCommonPs4_6B428829(&conn->allocator, conn->headerValues[matchIdx]);
		conn->headerValues[matchIdx] = NULL;
	}
	for (int i = matchIdx + 1; i < conn->headerCount; ++i) {
		conn->headerNames[i - 1] = conn->headerNames[i];
		conn->headerValues[i - 1] = conn->headerValues[i];
	}
	--conn->headerCount;
	return 0;
}

/* 0x813FB6D6 */
int npWsResetHeaders(NpWebSocketConnection *conn)
{
	return npWsCloseConnection(conn, 0);
}

/* 0x813FB6EA */
void npWsFreeConnection(NpWebSocketConnection *conn)
{
	npWsClearHeaders(conn);
	if (conn->tempBuf != NULL) {
		SceNpCommonPs4_6B428829(&conn->allocator, conn->tempBuf);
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
		if (conn->sockA > 0) {
			conn->sockA = 0;
		}
		if (conn->sockB > 0) {
			conn->sockB = 0;
		}
		conn->net->Term();
		WsNetImplBase *impl = conn->net->m_impl;
		if (impl != NULL) {
			impl->Term();
			delete impl;
		}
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
	SceNpCommonPs4_6B428829(&conn->allocator, conn);
}

/* 0x813FB8E8 */
int npWsCloseConnection(NpWebSocketConnection *conn, int abortFlag)
{
	int ret = 0;
	NpWebSocketConnection *acquired = NULL;

	if (conn == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	ret = npWsAcquireConnection(conn, &acquired);
	if (ret < 0)
		return ret;

	{
		NpWsLockGuard lock(acquired->mutex);
		acquired->closing = 1;
		if (abortFlag != 0)
			acquired->aborted = 1;
		acquired->net->Term();
		if (acquired->sockA > 0) {
			/* vtbl+0x54 cancel/abort socket A; ignore NP_WS_NET_ERR_ALREADY_CLOSED */
		}
		if (acquired->sockB > 0) {
			/* vtbl+0x54 cancel/abort socket B; ignore NP_WS_NET_ERR_ALREADY_CLOSED */
		}
	}

	if (acquired != NULL) {
		npWsReleaseConnection(acquired);
		acquired = NULL;
	}
	return ret;
}

/* 0x813FBA04 */
WsCore::WsCore(NpWsAllocator *allocator)
	: m_allocator(allocator),
	  m_stateIndex(6),
	  m_conn(NULL),
	  m_dispatcher(NULL),
	  m_queueHead(NULL),
	  m_queuePrev(NULL)
{
	SceNpCommonPs4_4266D870(&m_stateMutex);
	for (int i = 0; i < 5; ++i)
		m_states[i] = NULL;
	for (int i = 0; i < 6; ++i)
		m_queueSentinel[i] = 0;
}

/* 0x813FBA90 */
WsCore::~WsCore()
{
	ClearMessages();
	Term();
}

/* 0x813FBAE8 */
int WsCore::Init(NpWebSocketConnection *conn)
{
	int ret = 0;

	if (m_allocator == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;

	ret = SceNpCommonPs4_8AA7E995(&m_stateMutex, "SceNpWsStateCtx", 0);
	if (ret < 0) {
		Term();
		return ret;
	}

	{
		void *raw = SceNpCommonPs4_0C922423(sizeof(WsStateIdle), m_allocator);
		m_states[0] = raw ? new (raw) WsStateIdle(m_allocator) : NULL;
	}
	{
		void *raw = SceNpCommonPs4_0C922423(sizeof(WsStateResolving), m_allocator);
		m_states[1] = raw ? new (raw) WsStateResolving(m_allocator) : NULL;
	}
	{
		void *raw = SceNpCommonPs4_0C922423(sizeof(WsStateHandshaking), m_allocator);
		m_states[2] = raw ? new (raw) WsStateHandshaking(m_allocator) : NULL;
	}
	{
		void *raw = SceNpCommonPs4_0C922423(sizeof(WsStateConnected), m_allocator);
		m_states[3] = raw ? new (raw) WsStateConnected(m_allocator) : NULL;
	}
	{
		void *raw = SceNpCommonPs4_0C922423(sizeof(WsStateClosing), m_allocator);
		m_states[4] = raw ? new (raw) WsStateClosing(m_allocator) : NULL;
	}

	for (int i = 0; i < 5; ++i) {
		if (m_states[i] == NULL) {
			Term();
			return NP_WS_ERROR_OUT_OF_MEMORY;
		}
		static_cast<WsConcreteState *>(m_states[i])->SetAllocator(m_allocator);
		ret = m_states[i]->Init(this);
		if (ret < 0) {
			Term();
			return ret;
		}
	}

	m_conn = conn;
	{
		void *raw = SceNpCommonPs4_0C922423(sizeof(WsOpenMessage), m_allocator);
		m_dispatcher = raw ? new (raw) WsOpenMessage(conn) : NULL;
	}
	if (m_dispatcher == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	SetState(0u);
	return 0;
}

/* 0x813FBD28 */
void WsCore::Term()
{
	if (m_dispatcher != NULL) {
		delete m_dispatcher;
		m_dispatcher = NULL;
	}
	for (int i = 0; i < 5; ++i) {
		if (m_states[i] != NULL) {
			m_states[i]->Term();
			delete m_states[i];
			m_states[i] = NULL;
		}
	}
	if (SceNpCommonPs4_C78F5DF5(&m_stateMutex) != 0)
		SceNpCommonPs4_63EED478(&m_stateMutex);
	m_allocator = NULL;
}

/* 0x813FBE0C */
int WsCore::Open(NpWebSocketConnection *conn, int flags, int timeout, int option)
{
	int ret = 0;
	if (m_states[m_stateIndex] == NULL)
		return NP_WS_ERROR_NOT_INITIALIZED;
	ret = m_states[m_stateIndex]->Open(conn, flags, timeout, option);
	if (ret < 0)
		return ret;
	return ret;
}

/* 0x813FBE86 */
int WsCore::Close()
{
	int ret = 0;
	if (m_states[m_stateIndex] == NULL)
		return NP_WS_ERROR_NOT_INITIALIZED;
	ret = m_states[m_stateIndex]->OnClose();
	if (ret < 0)
		return ret;
	ret = m_states[m_stateIndex]->OnError(this);
	if (ret < 0)
		return ret;
	return m_states[m_stateIndex]->OnReadable(m_conn);
}

/* 0x813FBF42 */
int WsCore::Send(WsMessageBase *msg)
{
	int ret = 0;
	if (m_states[m_stateIndex] == NULL)
		return NP_WS_ERROR_NOT_INITIALIZED;
	ret = m_states[m_stateIndex]->Send(this, msg);
	if (ret < 0)
		return ret;
	return ret;
}

/* 0x813FBFA2 */
int WsCore::SendClose(WsMessageBase *msg)
{
	int ret = 0;
	if (m_states[m_stateIndex] == NULL)
		return NP_WS_ERROR_NOT_INITIALIZED;
	ret = m_states[m_stateIndex]->SendClose(this, msg);
	if (ret < 0)
		return ret;
	return m_states[m_stateIndex]->OnWritable(this);
}

/* 0x813FC032 */
int WsCore::Receive(int opcode, void *buf, SceSize bufSize, SceSize *outLen)
{
	int ret = 0;
	if (m_states[m_stateIndex] == NULL)
		return NP_WS_ERROR_NOT_INITIALIZED;
	ret = m_states[m_stateIndex]->Receive(this, opcode, buf, bufSize, outLen);
	if (ret < 0)
		return ret;
	return ret;
}

/* 0x813FC0AC */
int WsCore::SetState(unsigned int stateIdx)
{
	if (stateIdx > 4u)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	NpWsLockGuard lock(&m_stateMutex);
	if (m_stateIndex < 5 && m_states[m_stateIndex] != NULL)
		m_states[m_stateIndex]->OnReset();
	m_stateIndex = static_cast<int>(stateIdx);
	if (m_stateIndex < 5 && m_states[m_stateIndex] != NULL)
		m_states[m_stateIndex]->GetStateId();
	return 0;
}

/* 0x813FC184 */
int WsCore::DispatchReceive(WsFilterBase *filter)
{
	{
		NpWsLockGuard lock(&m_stateMutex);
		for (WsMessageBase *cur = m_queueHead; cur != NULL; cur = cur->m_next) {
			if (cur->Accept(filter) != 1)
				RemoveMessage(cur);
		}
	}
	return m_dispatcher->Accept(filter);
}

/* 0x813FC224 */
int WsCore::DispatchSend(WsFilterBase *filter, WsMessageBase *msg)
{
	return msg->Accept(filter);
}

/* 0x813FC24A */
int WsCore::DispatchClose(const void *data, SceSize len)
{
	void *raw = SceNpCommonPs4_0C922423(sizeof(WsPongMessage), m_allocator);
	WsPongMessage *msg = raw ? new (raw) WsPongMessage(m_conn) : NULL;
	if (msg == NULL)
		return NP_WS_ERROR_OUT_OF_MEMORY;
	int ret = msg->SetData(data, len);
	if (ret >= 0) {
		ret = AddMessage(msg);
		if (ret >= 0)
			return ret;
	}
	delete msg;
	return ret;
}

/* 0x813FC2E0 */
int WsCore::DispatchPong(const void *data, SceSize len)
{
	void *raw = SceNpCommonPs4_0C922423(sizeof(WsCloseMessage), m_allocator);
	WsCloseMessage *msg = raw ? new (raw) WsCloseMessage(m_conn) : NULL;
	if (msg == NULL)
		return NP_WS_ERROR_OUT_OF_MEMORY;
	int ret = msg->SetData(data, len);
	if (ret >= 0) {
		ret = AddMessage(msg);
		if (ret >= 0)
			return ret;
	}
	delete msg;
	return ret;
}

/* 0x813FC378 */
int WsCore::AddMessage(WsMessageBase *msg)
{
	NpWsLockGuard lock(&m_stateMutex);
	WsMessageBase *tail = reinterpret_cast<WsMessageBase *>(&m_queueSentinel[0]);
	if (m_queueHead != NULL) {
		do {
			tail = tail->m_next;
		} while (tail->m_next != NULL);
	}
	tail->m_next = msg;
	msg->m_prev = tail;
	msg->m_next = NULL;
	return 0;
}

/* 0x813FC3F6 */
int WsCore::RemoveMessage(WsMessageBase *msg)
{
	int found = 0;
	for (WsMessageBase *cur = m_queueHead; cur != NULL; cur = cur->m_next) {
		if (cur == msg) {
			found = 1;
			if (cur->m_prev != NULL)
				cur->m_prev->m_next = cur->m_next;
			if (cur->m_next != NULL)
				cur->m_next->m_prev = cur->m_prev;
			break;
		}
	}
	if (found == 0)
		return NP_WS_ERROR_INVALID_ARGUMENT;
	if (msg != NULL)
		delete msg;
	return 0;
}

/* 0x813FC486 */
int WsCore::ClearMessages()
{
	WsMessageBase *cur = m_queueHead;
	while (cur != NULL) {
		WsMessageBase *next = cur->m_next;
		delete cur;
		cur = next;
	}
	m_queueHead = NULL;
	return 0;
}

/* 0x813FD470 - WsHttpHandshake ctor/dtor stubs matching header size */
WsHttpHandshake::WsHttpHandshake()
{
	sceClibMemset(m_reserved, 0, sizeof(m_reserved));
}

WsHttpHandshake::~WsHttpHandshake()
{
}

WsState::~WsState() {}
int WsState::Init(WsCore *core) { (void)core; return 0; }
int WsState::Term() { return 0; }
int WsState::GetStateId() const { return 0; }
int WsState::OnReset() { return 0; }
int WsState::Open(NpWebSocketConnection *conn, int flags, int timeout, int option) { (void)conn; (void)flags; (void)timeout; (void)option; return NP_WS_ERROR_INVALID_STATE; }
int WsState::Close() { return NP_WS_ERROR_INVALID_STATE; }
int WsState::Send(WsCore *core, WsMessageBase *msg) { (void)core; (void)msg; return NP_WS_ERROR_INVALID_STATE; }
int WsState::SendClose(WsCore *core, WsMessageBase *msg) { (void)core; (void)msg; return NP_WS_ERROR_INVALID_STATE; }
int WsState::Receive(WsCore *core, int opcode, void *buf, SceSize bufSize, SceSize *outLen) { (void)core; (void)opcode; (void)buf; (void)bufSize; (void)outLen; return NP_WS_ERROR_INVALID_STATE; }
int WsState::OnConnect() { return NP_WS_ERROR_INVALID_STATE; }
int WsState::OnClose() { return NP_WS_ERROR_INVALID_STATE; }
int WsState::OnError(WsCore *core) { (void)core; return NP_WS_ERROR_INVALID_STATE; }
int WsState::OnReadable(NpWebSocketConnection *conn) { (void)conn; return NP_WS_ERROR_INVALID_STATE; }
int WsState::OnWritable(WsCore *core) { (void)core; return NP_WS_ERROR_INVALID_STATE; }

NpWsLockGuard::NpWsLockGuard(NpWsMutex *mutex) : m_mutex(mutex) { SceNpCommonPs4_A2A8493B(m_mutex); }
NpWsLockGuard::~NpWsLockGuard() { SceNpCommonPs4_6BA5A164(m_mutex); }

