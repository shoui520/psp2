/*
 * np_ipc2_server_blocking.cpp
 * BlockingServer and BlockingSession for SceShell np_ipc2 server.
 */
#include "np_ipc2_internal.h"
#include <std/new>

namespace sce {
namespace Np {
namespace Ipc2 {

static const char *const kBlockingSrcFile =
	"W:\\Build\\" NP_IPC2_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_ipc_ps4\\np_ipc2\\server\\np_ipc2_server_blocking.cpp";

BlockingServer::BlockingServer()
	: m_server(NULL)
	, m_maxOutstanding(0)
{
	SceNpCommonPs4_4266D870(&m_mutex);
}

BlockingServer::~BlockingServer()
{
	SceNpCommonPs4_294F0B1A(&m_mutex);
}

int BlockingServer::Init(ServiceServer *server, ServiceSession *session,
			 const BlockingServerConfig *config)
{
	if (m_server != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kBlockingSrcFile, 675,
			"ASSERT", "!IsInit()"));
	}
	if (config->maxOutstanding == 0) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kBlockingSrcFile, 676,
			"ASSERT", "config->maxOutstanding > 0"));
	}

	int ret = SceNpCommonPs4_8AA7E995(&m_mutex, "SceNpIpc2ServerBlockingCall", 0);
	if (ret < 0) {
		return ret;
	}

	SceUInt32 maxOut = config->maxOutstanding;
	if ((maxOut >> 6) + 1 >= 100) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kBlockingSrcFile, 686,
			"HALT_ASSERT", "EVENTFLAG_NUM(config->maxOutstanding) < 100"));
		maxOut = config->maxOutstanding;
	}

	m_serviceSession = session;
	m_maxOutstanding = maxOut;
	m_server = server;
	return 0;
}

BlockingSession::BlockingSession(BlockingServer *server, ServiceEntry *serviceEntry)
	: m_blockingServer(server)
	, m_serviceEntry(serviceEntry)
	, m_maxRequests(0)
	, m_requestPool(NULL)
	, m_requests(NULL)
{
}

BlockingSession::~BlockingSession()
{
	if (m_requests != NULL) {
		Free(m_requests);
		m_requests = NULL;
		Free(m_requestPool);
		m_requestPool = NULL;
	}
}

void BlockingRequest::ChangeState(BlockingRequestState newState)
{
	if (state == BLOCKING_REQ_FINISHED) {
		if (newState != BLOCKING_REQ_DORMANT && newState != BLOCKING_REQ_FINISHED) {
			ServiceEntry *entry = owner->GetServiceEntry();
			sceClibPrintf(
				"[NpIpc2Server:%s(%d:%s)] Request(%d):<%d>: assertion failed. should not change state from FINISHED to another state<%d>\n",
				entry->GetServer()->GetServerName(),
				entry->GetServiceType(),
				entry->GetServiceName(),
				requestId, state, newState);
		}
		if (newState != BLOCKING_REQ_FINISHED && newState != BLOCKING_REQ_DORMANT) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"ChangeState", kBlockingSrcFile, 124,
				"ASSERT", "state == Request::STATE_FINISHED || state == Request::STATE_DORMANT"));
		}
	}
	if (state != newState) {
		state = newState;
		if (newState == BLOCKING_REQ_DORMANT) {
			requestId = -1;
			bitIndex = -1;
		}
	}
}

int BlockingSession::Init(const BlockingSessionConfig *config)
{
	if (m_requests != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kBlockingSrcFile, 163,
			"ASSERT", "!IsInit()"));
	}

	m_requestPool = static_cast<BlockingRequest *>(
		Alloc(sizeof(BlockingRequest) * config->maxRequests));
	if (m_requestPool == NULL) {
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}

	m_requests = static_cast<BlockingRequest **>(
		Alloc(sizeof(BlockingRequest *) * config->maxRequests));
	if (m_requests == NULL) {
		Free(m_requestPool);
		m_requestPool = NULL;
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}

	for (SceUInt32 i = 0; i < config->maxRequests; i++) {
		BlockingRequest *req = new (&m_requestPool[i]) BlockingRequest;
		if (req != NULL) {
			req->owner = this;
		}
		m_requests[i] = req;
		req->state = BLOCKING_REQ_DORMANT;
		req->requestId = -1;
		req->bitIndex = -1;
	}

	m_maxRequests = config->maxRequests;
	m_handler = config->handler;
	return 0;
}

int BlockingSession::CreateRequest(IPMI::Session *session, int *outRequestId,
				   const void *optionBuf, SceSize optionSize, char flags)
{
	int newReqId = -1;
	if ((flags & 1) != 0) {
		int ret = m_handler->CreateRequest(session, optionBuf, optionSize, &newReqId);
		if (ret < 0) {
			return ret;
		}
		*outRequestId = newReqId;
		return 0;
	}

	BlockingRequest *slot = NULL;
	for (SceUInt32 i = 0; i < m_maxRequests; i++) {
		if (m_requests[i]->state == BLOCKING_REQ_DORMANT) {
			slot = m_requests[i];
			break;
		}
	}
	if (slot == NULL) {
		return SCE_NP_IPC2_ERROR_REQUEST_MAX;
	}

	int ret = m_handler->CreateRequest(session, optionBuf, optionSize, &newReqId);
	if (ret < 0) {
		return ret;
	}
	if (newReqId == -1) {
		return SCE_NP_IPC2_ERROR_INVALID_ARGUMENT;
	}
	for (SceUInt32 i = 0; i < m_maxRequests; i++) {
		if (m_requests[i]->state != BLOCKING_REQ_DORMANT &&
		    m_requests[i]->requestId == newReqId) {
			return SCE_NP_IPC2_ERROR_INVALID_ARGUMENT;
		}
	}

	slot->requestId = newReqId;
	slot->ChangeState(BLOCKING_REQ_CREATED);
	*outRequestId = newReqId;
	return 0;
}

int BlockingSession::DestroyRequest(IPMI::Session *session, int requestId, int flags)
{
	if ((flags & 1) != 0) {
		int ret = m_handler->DestroyRequest(session, requestId);
		return (ret >= 0) ? 0 : ret;
	}

	BlockingRequest *slot = NULL;
	for (SceUInt32 i = 0; i < m_maxRequests; i++) {
		if (m_requests[i]->state != BLOCKING_REQ_DORMANT &&
		    m_requests[i]->requestId == requestId) {
			slot = m_requests[i];
			break;
		}
	}
	if (slot == NULL) {
		return SCE_NP_IPC2_ERROR_REQUEST_NOT_FOUND;
	}

	int ret = m_handler->DestroyRequest(session, slot->requestId);
	if (ret >= 0) {
		slot->ChangeState(BLOCKING_REQ_DORMANT);
		ret = 0;
	}
	return (ret >= 0) ? 0 : ret;
}

int BlockingSession::AbortRequest(IPMI::Session *session, int requestId, int flags)
{
	if ((flags & 1) != 0) {
		int ret = m_handler->AbortRequest(session, requestId);
		return (ret >= 0) ? 0 : ret;
	}

	BlockingRequest *slot = NULL;
	for (SceUInt32 i = 0; i < m_maxRequests; i++) {
		if (m_requests[i]->state != BLOCKING_REQ_DORMANT &&
		    m_requests[i]->requestId == requestId) {
			slot = m_requests[i];
			break;
		}
	}
	if (slot == NULL) {
		return SCE_NP_IPC2_ERROR_REQUEST_NOT_FOUND;
	}

	int ret = 0;
	switch (slot->state) {
	case BLOCKING_REQ_CREATED:
		ret = SCE_NP_IPC2_ERROR_INVALID_ARGUMENT;
		break;
	case BLOCKING_REQ_ABORTING:
	case BLOCKING_REQ_FINISHED:
		ret = 0;
		break;
	default:
		slot->ChangeState(BLOCKING_REQ_ABORTING);
		ret = m_handler->AbortRequest(session, slot->requestId);
		if (ret >= 0) {
			ret = 0;
		}
		break;
	}
	return (ret >= 0) ? 0 : ret;
}

int BlockingSession::StartRequest(IPMI::Session *session, int requestId, int bitIndex)
{
	(void)session;
	BlockingRequest *slot = NULL;
	for (SceUInt32 i = 0; i < m_maxRequests; i++) {
		if (m_requests[i]->state != BLOCKING_REQ_DORMANT &&
		    m_requests[i]->requestId == requestId) {
			slot = m_requests[i];
			break;
		}
	}
	if (slot == NULL) {
		return SCE_NP_IPC2_ERROR_REQUEST_NOT_FOUND;
	}
	if (slot->state != BLOCKING_REQ_CREATED) {
		return SCE_NP_IPC2_ERROR_INVALID_ARGUMENT;
	}
	slot->ChangeState(BLOCKING_REQ_STARTED);
	slot->bitIndex = bitIndex;
	return 0;
}

int BlockingSession::FinishRequest(int requestId)
{
	BlockingRequest *slot = NULL;
	for (SceUInt32 i = 0; i < m_maxRequests; i++) {
		if (m_requests[i]->state != BLOCKING_REQ_DORMANT &&
		    m_requests[i]->requestId == requestId) {
			slot = m_requests[i];
			break;
		}
	}
	if (slot == NULL) {
		return SCE_NP_IPC2_ERROR_REQUEST_NOT_FOUND;
	}
	if (slot->state != BLOCKING_REQ_STARTED && slot->state != BLOCKING_REQ_ABORTING) {
		return SCE_NP_IPC2_ERROR_INVALID_ARGUMENT;
	}
	slot->ChangeState(BLOCKING_REQ_FINISHED);
	IPMI::Session *ipmi = m_blockingServer->GetServiceSession()->GetIpmiSession();
	int ret = ipmi->setEventFlag(
		static_cast<SceUInt32>(slot->bitIndex / 32),
		static_cast<SceUInt32>(1 << (slot->bitIndex % 32)));
	return (ret >= 0) ? 0 : ret;
}

void BlockingSession::AutoAbortAll(IPMI::Session *session)
{
	for (SceUInt32 i = 0; i < m_maxRequests; i++) {
		BlockingRequest *slot = m_requests[i];
		if (slot->state != BLOCKING_REQ_DORMANT && slot->state != BLOCKING_REQ_ABORTING) {
			switch (slot->state) {
			case BLOCKING_REQ_DORMANT:
			case BLOCKING_REQ_CREATED:
			case BLOCKING_REQ_FINISHED:
				break;
			default:
				slot->ChangeState(BLOCKING_REQ_ABORTING);
				m_handler->AbortRequest(session, slot->requestId);
				break;
			}
		}
	}
}

void BlockingSession::AutoDeleteAll(IPMI::Session *session)
{
	for (SceUInt32 i = 0; i < m_maxRequests; i++) {
		BlockingRequest *slot = m_requests[i];
		if (slot->state != BLOCKING_REQ_DORMANT) {
			if (m_handler->DestroyRequest(session, slot->requestId) >= 0) {
				slot->ChangeState(BLOCKING_REQ_DORMANT);
			}
		}
	}
}

} /* namespace Ipc2 */
} /* namespace Np */
} /* namespace sce */
