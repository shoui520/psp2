/*
 * np_ipc2_service_api.cpp
 * Top-level SceNpService initialization and IPC2 server entry points.
 *
 * Addresses (3.650.011-CEX):
 *   npServiceInit            0x813b6928
 *   npIpc2ServerStart        0x813b69d4
 *   npServiceFinishRequest   0x813b69e2
 *   npServiceNotifyEvent     0x813b69f8
 */
#include "np_ipc2_internal.h"

namespace sce {
namespace Np {
namespace Ipc2 {

class ServerRegistry {
public:
	__attribute__((noinline)) ServerRegistry() : m_head(NULL), m_tail(NULL) {}
	__attribute__((noinline)) ~ServerRegistry() {}

	__attribute__((noinline)) void Register(IpmiServer *server)
	{
		server->m_nextServer = NULL;
		IpmiServer *prev = m_tail;
		server->m_prevServer = prev;
		if (prev != NULL) {
			m_tail->m_nextServer = server;
		}
		if (m_head == NULL) {
			m_head = server;
		}
		m_tail = server;
	}

	__attribute__((noinline)) int StartAll(void)
	{
		for (IpmiServer *cur = m_head; cur != NULL; cur = cur->m_nextServer) {
			int ret = cur->StartDispatch();
			if (ret < 0) {
				for (IpmiServer *rev = m_tail; rev != NULL; rev = rev->m_prevServer) {
					if (rev->IsDispatching()) {
						rev->StopDispatch();
					}
				}
				return ret;
			}
		}
		return 0;
	}

	__attribute__((noinline)) int Init(void) { return 0; }

	__attribute__((noinline)) void StopAll(void) {}

private:
	IpmiServer *m_head;
	IpmiServer *m_tail;
};

static bool s_initialized = false;
static ServerRegistry s_registry;
static ServiceServer s_serviceServer;

static __attribute__((noinline)) int InitServerCore(void)
{
	if (s_initialized) {
		return SCE_NP_IPC2_ERROR_ALREADY_INITIALIZED;
	}
	int ret = InitHeap(0x40000);
	if (ret < 0) {
		return ret;
	}
	ret = s_registry.Init();
	if (ret < 0) {
		TermHeap();
		return ret;
	}
	s_initialized = true;
	return 0;
}

static __attribute__((noinline)) int TermServerCore(void)
{
	if (!s_initialized) {
		return SCE_NP_IPC2_ERROR_NOT_INITIALIZED;
	}
	s_registry.StopAll();
	TermHeap();
	s_initialized = false;
	return 0;
}

static __attribute__((noinline)) int StartServerCore(void)
{
	int ret = s_registry.StartAll();
	return (ret >= 0) ? 0 : ret;
}

static const ServiceDescriptor s_services[] = {
	{
		0x00010000u, 0x0001FFFFu, 0, "SceNpPush",
		npPushIpcOnClientOpen, npPushIpcOnClientClose,
		NULL, NULL,
		npPushIpcOnSyncMethod, npPushIpcOnAsyncMethod,
		1, 0, 0, 0,
		NULL, NULL, NULL, 0
	},
	{
		0x00020000u, 0x0002FFFFu, 1, "SceNpGamePres",
		NULL, NULL,
		NULL, NULL,
		npGamePresenceIpcOnSyncMethod, npGamePresenceIpcOnAsyncMethod,
		0, 0, 0, 4,
		npGamePresenceIpcCreateRequest, npGamePresenceIpcDestroyRequest, NULL, 0
	},
	{
		0x00030000u, 0x0003FFFFu, 2, "SceNpAsmClient",
		NULL, NULL,
		NULL, NULL,
		npAsmVshIpcOnSyncMethod, npAsmVshIpcOnAsyncMethod,
		1, 0, 0, 0,
		NULL, NULL, NULL, 0
	},
	{
		0xFFFFFFFFu, 0xFFFFFFFFu, -1, "",
		NULL, NULL, NULL, NULL, NULL, NULL,
		0, 0, 0, 0, NULL, NULL, NULL, 0
	}
};

} /* namespace Ipc2 */
} /* namespace Np */
} /* namespace sce */

int npServiceInit(void)
{
	using namespace sce::Np::Ipc2;
	int ret = InitServerCore();
	if (ret < 0) {
		return ret;
	}

	IpmiServerConfig cfg;
	sceClibStrlcpy(cfg.serverName, "SceNpService", sizeof(cfg.serverName));
	cfg.maxClients = 8;
	cfg.maxSyncRequestSize = 0x4000;
	cfg.maxSyncResponseSize = 0x4000;
	cfg.maxAsyncRequestSize = 8;
	cfg.maxAsyncResponseSize = 0x4000;
	cfg.maxEventDataSize = 0x4000;
	cfg.maxBlockingRequests = 4;

	ret = s_serviceServer.Init(&cfg);
	if (ret >= 0) {
		ret = s_serviceServer.RegisterServices(s_services);
		if (ret >= 0) {
			s_registry.Register(&s_serviceServer);
			return 0;
		}
		s_serviceServer.Destroy();
	}
	TermServerCore();
	return ret;
}

int npIpc2ServerStart(void)
{
	int ret = sce::Np::Ipc2::StartServerCore();
	return (ret >= 0) ? 0 : ret;
}

int npIpc2ServerFinishRequest(IPMI::Session *session, SceInt32 serviceType, int requestId)
{
	return sce::Np::Ipc2::s_serviceServer.FinishRequest(session, serviceType, requestId);
}

int npIpc2ServerSetEventFlag(IPMI::Session *session, SceUInt32 serviceId,
			     SceUInt32 evfIndex, SceUInt64 bitPattern)
{
	return sce::Np::Ipc2::s_serviceServer.SetEventFlag(
		session, static_cast<SceInt32>(serviceId), evfIndex, bitPattern);
}
