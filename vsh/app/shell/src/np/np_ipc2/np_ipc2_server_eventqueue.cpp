/*
 * np_ipc2_server_eventqueue.cpp
 * EventQueueServer and EventQueueSession for SceShell np_ipc2 server.
 */
#include "np_ipc2_internal.h"
#include <std/new>

namespace sce {
namespace Np {
namespace Ipc2 {

static const char *const kEventQueueSrcFile =
	"W:\\Build\\" NP_IPC2_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_ipc_ps4\\np_ipc2\\server\\np_ipc2_server_eventqueue.cpp";

EventQueueServer::EventQueueServer()
	: m_server(NULL)
{
}

int EventQueueServer::Init(ServiceServer *server)
{
	m_server = server;
	return 0;
}

EventQueueSession::EventQueueSession(EventQueueServer *server)
	: m_server(server)
	, m_numQueues(0)
	, m_channelPool(NULL)
	, m_channels(NULL)
{
	SceNpCommonPs4_945AC0FC(&m_eventFlag);
	SceNpCommonPs4_4266D870(&m_mutex);
}

EventQueueSession::~EventQueueSession()
{
	if (m_channels != NULL) {
		SceNpCommonPs4_E7D29E99(&m_eventFlag);
		for (SceUInt32 i = 0; i < m_numQueues; i++) {
			SceNpCommonPs4_A264C490(&m_channels[i]->ringBuf);
		}
		Free(m_channels);
		m_channels = NULL;
		Free(m_channelPool);
		m_channelPool = NULL;
		SceNpCommonPs4_63EED478(&m_mutex);
	}
	SceNpCommonPs4_294F0B1A(&m_mutex);
	SceNpCommonPs4_4C3E58CA(&m_eventFlag);
}

int EventQueueSession::Init(const char *serviceName, ServiceSession *session,
			    const EventQueueSessionConfig *config)
{
	if (m_channels != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kEventQueueSrcFile, 141,
			"ASSERT", "!IsInit()"));
	}
	if (config->numQueues > NP_IPC2_MAX_EVENT_QUEUES) {
		return SCE_NP_IPC2_ERROR_INVALID_CONFIG;
	}

	int ret = SceNpCommonPs4_8AA7E995(&m_mutex, "SceNpIpc2ServerEventQueue", 0);
	if (ret < 0) {
		return ret;
	}

	m_channelPool = static_cast<EventQueueChannel *>(
		Alloc(sizeof(EventQueueChannel) * config->numQueues));
	if (m_channelPool == NULL) {
		SceNpCommonPs4_63EED478(&m_mutex);
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}

	m_channels = static_cast<EventQueueChannel **>(
		Alloc(sizeof(EventQueueChannel *) * config->numQueues));
	if (m_channels == NULL) {
		Free(m_channelPool);
		m_channelPool = NULL;
		SceNpCommonPs4_63EED478(&m_mutex);
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}

	for (SceUInt32 i = 0; i < config->numQueues; i++) {
		EventQueueChannel *ch = new (&m_channelPool[i]) EventQueueChannel;
		if (ch != NULL) {
			SceNpCommonPs4_3245630F(&ch->ringBuf, GetAllocatorWithError());
			sceClibMemset(&ch->maxItems, 0, sizeof(SceUInt32) * 2);
		}
		m_channels[i] = ch;
	}
	m_numQueues = config->numQueues;

	for (SceUInt32 i = 0; i < m_numQueues; i++) {
		EventQueueChannel *ch = m_channels[i];
		if (config->queues[i].itemSize > 0x400) {
			ret = SCE_NP_IPC2_ERROR_INVALID_CONFIG;
			break;
		}
		ret = SceNpCommonPs4_530564F5(&ch->ringBuf,
					      config->queues[i].itemCount * config->queues[i].itemSize);
		if (ret < 0) {
			break;
		}
		ch->maxItems = config->queues[i].itemCount;
		ch->itemSize = config->queues[i].itemSize;
	}

	if (ret >= 0) {
		char evfName[32];
		sceClibSnprintf(evfName, sizeof(evfName), "%sEqEvf%08x",
				serviceName, session->GetIpmiSession()->getProcessId());
		ret = SceNpCommonPs4_909FBD24(&m_eventFlag, evfName);
		if (ret >= 0) {
			return 0;
		}
	}

	SceNpCommonPs4_E7D29E99(&m_eventFlag);
	if (m_channels != NULL) {
		for (SceUInt32 i = 0; i < m_numQueues; i++) {
			SceNpCommonPs4_A264C490(&m_channels[i]->ringBuf);
		}
		Free(m_channels);
		m_channels = NULL;
	}
	if (m_channelPool != NULL) {
		Free(m_channelPool);
		m_channelPool = NULL;
	}
	SceNpCommonPs4_63EED478(&m_mutex);
	return ret;
}

int EventQueueSession::Dequeue(SceUInt32 queueIndex, void *outBuf, SceSize size)
{
	if (m_channels == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Dequeue", kEventQueueSrcFile, 268,
			"ASSERT", "IsInit()"));
	}
	if (queueIndex >= m_numQueues) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Dequeue", kEventQueueSrcFile, 269,
			"ASSERT", "queueIndex < m_numEventQueue"));
	}

	EventQueueChannel *ch = m_channels[queueIndex];
	if (size != ch->itemSize) {
		return SCE_NP_IPC2_ERROR_INVALID_ARGUMENT;
	}
	if (SceNpCommonPs4_B599A560(&ch->ringBuf) != 0) {
		return SCE_NP_IPC2_ERROR_EVENT_QUEUE_EMPTY;
	}
	int ret = SceNpCommonPs4_DC5607D0(&ch->ringBuf, outBuf, size);
	return (ret >= 0) ? 0 : ret;
}

} /* namespace Ipc2 */
} /* namespace Np */
} /* namespace sce */
