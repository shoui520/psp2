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
	ServerRegistry();
	~ServerRegistry();
	void Register(IpmiServer *server);
	int StartAll(void);
	int Init(void);
	void StopAll(void);
private:
	IpmiServer *m_head;
	IpmiServer *m_tail;
};

extern ServerRegistry g_serverRegistry;
int InitServerCore(void);
int TermServerCore(void);
int StartServerCore(void);

static ServiceServer s_serviceServer;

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
			g_serverRegistry.Register(&s_serviceServer);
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
