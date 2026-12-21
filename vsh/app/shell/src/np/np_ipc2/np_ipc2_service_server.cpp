/*
 * np_ipc2_service_server.cpp
 * ServiceEntry, ServiceBinding, ServiceSession, and ServiceServer for SceShell np_ipc2.
 */
#include "np_ipc2_internal.h"
#include <std/new>

namespace sce {
namespace Np {
namespace Ipc2 {

static const char *const kServiceServerSrcFile =
	"W:\\Build\\" NP_IPC2_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_ipc_ps4\\np_ipc2\\server\\np_ipc2_service_server.cpp";

/* ============================================================================
 * ServiceEntry (11-slot vtable @ 0x815406a0)
 * ============================================================================ */

ServiceEntry::ServiceEntry()
	: m_server(NULL)
{
}

ServiceEntry::~ServiceEntry()
{
}

int ServiceEntry::Init(ServiceServer *server, const ServiceDescriptor *desc)
{
	m_server = server;
	m_desc = *desc;
	if (m_server == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kServiceServerSrcFile, 59,
			"ASSERT", "IsInit()"));
	}
	return 0;
}

SceInt32 ServiceEntry::GetServiceType(void) const
{
	if (m_server == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"GetServiceType", kServiceServerSrcFile, 74,
			"ASSERT", "IsInit()"));
	}
	return m_desc.serviceType;
}

const char *ServiceEntry::GetServiceName(void) const
{
	if (m_server == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"GetServiceName", kServiceServerSrcFile, 96,
			"ASSERT", "IsInit()"));
	}
	return m_desc.serviceName;
}

bool ServiceEntry::IsServiceIdRange(SceUInt32 methodId) const
{
	if (m_server == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"IsServiceIdRange", kServiceServerSrcFile, 82,
			"ASSERT", "IsInit()"));
	}
	return (methodId >= m_desc.minMethodId && methodId <= m_desc.maxMethodId);
}

bool ServiceEntry::AutoAbortRequest(void) const
{
	if (m_server == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"AutoAbortRequest", kServiceServerSrcFile, 112,
			"ASSERT", "IsInit()"));
	}
	return (m_desc.cleanupFlags & 1) != 0;
}

bool ServiceEntry::AutoDeleteRequest(void) const
{
	if (m_server == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"AutoDeleteRequest", kServiceServerSrcFile, 104,
			"ASSERT", "IsInit()"));
	}
	return (m_desc.cleanupFlags & 2) != 0;
}

void ServiceEntry::OnClientConnect(IPMI::Session *session)
{
	if (m_desc.onClientConnect != NULL) {
		m_desc.onClientConnect(session);
	}
}

void ServiceEntry::OnClientDisconnect(IPMI::Session *session)
{
	if (m_desc.onClientDisconnect != NULL) {
		m_desc.onClientDisconnect(session);
	}
}

void ServiceEntry::OnServiceOpen(IPMI::Session *session)
{
	if (m_desc.onServiceOpen != NULL) {
		m_desc.onServiceOpen(session);
	}
}

void ServiceEntry::OnServiceClose(IPMI::Session *session)
{
	if (m_desc.onServiceClose != NULL) {
		m_desc.onServiceClose(session);
	}
}

int ServiceEntry::OnSyncMethod(IPMI::Session *session, SceUInt32 methodId,
			       const IPMI::DataInfo *inList, SceUInt32 inCount,
			       IPMI::BufferInfo *outList, SceUInt32 outCount)
{
	if (m_desc.onSyncMethod != NULL) {
		return m_desc.onSyncMethod(session, methodId, inList, inCount, outList, outCount);
	}
	return SCE_NP_IPC2_ERROR_NOT_SUPPORTED;
}

int ServiceEntry::OnAsyncMethod(IPMI::Session *session, SceUInt32 requestId,
				SceUInt32 methodId, const IPMI::DataInfo *inList,
				SceUInt32 inCount)
{
	if (m_desc.onAsyncMethod != NULL) {
		return m_desc.onAsyncMethod(session, requestId, methodId, inList, inCount);
	}
	return SCE_NP_IPC2_ERROR_NOT_SUPPORTED;
}

int ServiceEntry::CreateRequest(IPMI::Session *session, const void *optionBuf,
				SceSize optionSize, int *outRequestId)
{
	if (m_desc.onCreateRequest != NULL) {
		typedef int (*CreateReqRawFn)(IPMI::Session *, SceSize, const void *, int *);
		CreateReqRawFn fn = reinterpret_cast<CreateReqRawFn>(m_desc.onCreateRequest);
		return fn(session, optionSize, optionBuf, outRequestId);
	}
	return SCE_NP_IPC2_ERROR_NOT_SUPPORTED;
}

int ServiceEntry::DestroyRequest(IPMI::Session *session, int requestId)
{
	if (m_desc.onDestroyRequest != NULL) {
		return m_desc.onDestroyRequest(session, requestId);
	}
	return SCE_NP_IPC2_ERROR_NOT_SUPPORTED;
}

int ServiceEntry::AbortRequest(IPMI::Session *session, int requestId)
{
	if (m_desc.onAbortRequest != NULL) {
		return m_desc.onAbortRequest(session, requestId);
	}
	return SCE_NP_IPC2_ERROR_NOT_SUPPORTED;
}

/* ============================================================================
 * ServiceBinding
 * ============================================================================ */

ServiceBinding::ServiceBinding()
	: m_entry(NULL)
	, m_blSvr(NULL)
	, m_eqSvr(NULL)
	, m_efSvr(NULL)
{
}

ServiceBinding::~ServiceBinding()
{
	Term();
}

void ServiceBinding::Term(void)
{
	if (m_blSvr != NULL) {
		delete m_blSvr;
	}
	if (m_eqSvr != NULL) {
		delete m_eqSvr;
	}
	if (m_efSvr != NULL) {
		delete m_efSvr;
	}
}

int ServiceBinding::Init(ServiceEntry *entry, ServiceSession *session)
{
	m_entry = entry;
	const ServiceDescriptor &desc = entry->GetDescriptor();
	int ret = 0;

	if (desc.maxBlockingRequests > 0) {
		void *mem = SceNpCommonPs4_0C922423(sizeof(BlockingSession), GetAllocator());
		m_blSvr = (mem != NULL) ? new (mem) BlockingSession(session->GetBlockingServer(), entry) : NULL;
		if (m_blSvr == NULL) {
			return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
		}
		BlockingSessionConfig cfg;
		cfg.maxRequests = desc.maxBlockingRequests;
		cfg.handler = static_cast<BlockingHandler *>(entry);
		ret = m_blSvr->Init(&cfg);
		if (ret < 0) {
			return ret;
		}
	}

	if (desc.eventQueueItemCount > 0) {
		void *mem = SceNpCommonPs4_0C922423(sizeof(EventQueueSession), GetAllocator());
		m_eqSvr = (mem != NULL) ? new (mem) EventQueueSession(session->GetEventQueueServer()) : NULL;
		if (m_eqSvr == NULL) {
			return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
		}
		EventQueueSessionConfig cfg;
		cfg.numQueues = 1;
		cfg.queues[0].itemCount = desc.eventQueueItemCount;
		cfg.queues[0].itemSize = desc.eventQueueItemSize;
		ret = m_eqSvr->Init(entry->GetServiceName(), session, &cfg);
		if (ret < 0) {
			return ret;
		}
	}

	if (desc.numEventFlags > 0) {
		void *mem = SceNpCommonPs4_0C922423(sizeof(EventFlagSession), GetAllocator());
		m_efSvr = (mem != NULL) ? new (mem) EventFlagSession(session->GetEventFlagServer()) : NULL;
		if (m_efSvr == NULL) {
			return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
		}
		EventFlagSessionConfig cfg;
		cfg.numEventFlags = desc.numEventFlags;
		ret = m_efSvr->Init(entry->GetServiceName(), session, &cfg);
		if (ret < 0) {
			return ret;
		}
	}

	return 0;
}

/* ============================================================================
 * ServiceSession
 * ============================================================================ */

ServiceSession::ServiceSession()
	: m_serviceServer(NULL)
	, m_blockingServer(NULL)
	, m_eventQueueServer(NULL)
	, m_eventFlagServer(NULL)
{
	sceClibMemset(m_bindings, 0, sizeof(m_bindings));
}

ServiceSession::~ServiceSession()
{
	Term();
}

void ServiceSession::Term(void)
{
	for (SceUInt32 i = 0; i < NP_IPC2_MAX_SERVICES; i++) {
		if (m_bindings[i] != NULL) {
			delete m_bindings[i];
		}
	}
	if (m_blockingServer != NULL) {
		delete m_blockingServer;
	}
	if (m_eventQueueServer != NULL) {
		delete m_eventQueueServer;
	}
	if (m_eventFlagServer != NULL) {
		delete m_eventFlagServer;
	}
}

int ServiceSession::Init(ServiceServer *server, const IPMI::Session::Config *sessionConfig,
			 const BlockingServerConfig *blockingConfig)
{
	int ret = IpmiSession::Init(server, sessionConfig);
	if (ret < 0) {
		return ret;
	}

	void *blMem = SceNpCommonPs4_0C922423(sizeof(BlockingServer), GetAllocator());
	m_blockingServer = (blMem != NULL) ? new (blMem) BlockingServer() : NULL;
	if (m_blockingServer == NULL) {
		ret = SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	} else {
		ret = m_blockingServer->Init(server, this, blockingConfig);
	}
	if (ret >= 0) {
		void *eqMem = SceNpCommonPs4_0C922423(sizeof(EventQueueServer), GetAllocator());
		m_eventQueueServer = (eqMem != NULL) ? new (eqMem) EventQueueServer() : NULL;
		if (m_eventQueueServer == NULL) {
			ret = SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
		} else {
			ret = m_eventQueueServer->Init(server);
		}
	}
	if (ret >= 0) {
		void *efMem = SceNpCommonPs4_0C922423(sizeof(EventFlagServer), GetAllocator());
		m_eventFlagServer = (efMem != NULL) ? new (efMem) EventFlagServer() : NULL;
		if (m_eventFlagServer == NULL) {
			ret = SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
		} else {
			ret = m_eventFlagServer->Init(server);
		}
	}
	if (ret < 0) {
		for (SceUInt32 i = 0; i < NP_IPC2_MAX_SERVICES; i++) {
			if (m_bindings[i] != NULL) {
				delete m_bindings[i];
				m_bindings[i] = NULL;
			}
		}
		if (m_blockingServer != NULL) {
			delete m_blockingServer;
			m_blockingServer = NULL;
		}
		if (m_eventQueueServer != NULL) {
			delete m_eventQueueServer;
			m_eventQueueServer = NULL;
		}
		if (m_eventFlagServer != NULL) {
			delete m_eventFlagServer;
			m_eventFlagServer = NULL;
		}
		if (IpmiSession::IsInit()) {
			IpmiSession::Finalize();
		}
		m_serviceServer = NULL;
		return ret;
	}

	m_serviceServer = server;
	return 0;
}

ServiceBinding *ServiceSession::FindService(SceInt32 serviceType) const
{
	for (SceUInt32 i = 0; i < NP_IPC2_MAX_SERVICES; i++) {
		ServiceBinding *b = m_bindings[i];
		if (b != NULL) {
			if (b->GetEntry() == NULL) {
				SceNpCommonPs4_F50BD96A(sceClibPrintf(
					"Assertion in %s(%s:%d): %s(%s)\n",
					"GetServiceType", kServiceServerSrcFile, 447,
					"ASSERT", "IsInit()"));
			}
			if (b->GetEntry()->GetServiceType() == serviceType) {
				return m_bindings[i];
			}
		}
	}
	return NULL;
}

ServiceBinding *ServiceSession::RemoveService(SceInt32 serviceType)
{
	for (SceUInt32 i = 0; i < NP_IPC2_MAX_SERVICES; i++) {
		ServiceBinding *b = m_bindings[i];
		if (b != NULL) {
			if (b->GetEntry() == NULL) {
				SceNpCommonPs4_F50BD96A(sceClibPrintf(
					"Assertion in %s(%s:%d): %s(%s)\n",
					"GetServiceType", kServiceServerSrcFile, 447,
					"ASSERT", "IsInit()"));
			}
			if (b->GetEntry()->GetServiceType() == serviceType) {
				m_bindings[i] = NULL;
				return b;
			}
		}
	}
	return NULL;
}

ServiceBinding *ServiceSession::FindServiceByMethodId(SceUInt32 methodId) const
{
	for (SceUInt32 i = 0; i < NP_IPC2_MAX_SERVICES; i++) {
		ServiceBinding *b = m_bindings[i];
		if (b != NULL) {
			if (b->GetEntry() == NULL) {
				SceNpCommonPs4_F50BD96A(sceClibPrintf(
					"Assertion in %s(%s:%d): %s(%s)\n",
					"IsServiceIdRange", kServiceServerSrcFile, 471,
					"ASSERT", "IsInit()"));
			}
			if (b->GetEntry()->IsServiceIdRange(methodId)) {
				return m_bindings[i];
			}
		}
	}
	return NULL;
}

int ServiceSession::OpenService(SceInt32 serviceType, IPMI::Session *session)
{
	if (FindService(serviceType) != NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_ALREADY_OPEN;
	}
	ServiceEntry *entry = m_serviceServer->FindRegisteredService(serviceType);
	if (entry == NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_NOT_AVAILABLE;
	}

	void *mem = SceNpCommonPs4_0C922423(sizeof(ServiceBinding), GetAllocator());
	ServiceBinding *binding = (mem != NULL) ? new (mem) ServiceBinding() : NULL;
	if (binding == NULL) {
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}
	int ret = binding->Init(entry, this);
	if (ret < 0) {
		delete binding;
		return ret;
	}

	for (SceUInt32 i = 0; i < NP_IPC2_MAX_SERVICES; i++) {
		if (m_bindings[i] == NULL) {
			m_bindings[i] = binding;
			entry->OnServiceOpen(session);
			return 0;
		}
	}
	delete binding;
	return SCE_NP_IPC2_ERROR_SERVICE_MAX;
}

void ServiceSession::CloseServiceBinding(ServiceBinding *binding, IPMI::Session *session)
{
	NpIpc2Mutex *mtx = binding->GetEntry()->GetServer()->GetLock();
	SceNpCommonPs4_A2A8493B(mtx);
	if (binding->GetBlockingSession() != NULL) {
		if (binding->GetEntry()->AutoAbortRequest()) {
			binding->GetBlockingSession()->AutoAbortAll(session);
		}
		if (binding->GetEntry()->AutoDeleteRequest()) {
			binding->GetBlockingSession()->AutoDeleteAll(session);
		}
	}
	binding->GetEntry()->OnServiceClose(session);
	SceNpCommonPs4_6BA5A164(mtx);
}

void ServiceSession::CloseAllServices(IPMI::Session *session)
{
	for (SceUInt32 i = 0; i < NP_IPC2_MAX_SERVICES; i++) {
		if (m_bindings[i] != NULL) {
			CloseServiceBinding(m_bindings[i], session);
			delete m_bindings[i];
			m_bindings[i] = NULL;
		}
	}
}

int ServiceSession::CreateRequest(SceInt32 serviceType, const void *optionBuf,
				  SceSize optionSize, char flags, int *outRequestId)
{
	ServiceBinding *binding = FindService(serviceType);
	if (binding == NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_NOT_OPEN;
	}
	if (binding->GetBlockingSession() == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"CreateRequest", kServiceServerSrcFile, 549,
			"ASSERT", "m_blSvr"));
	}
	int ret = binding->GetBlockingSession()->CreateRequest(m_ipmiSession, outRequestId, optionBuf, optionSize, flags);
	return (ret >= 0) ? 0 : ret;
}

int ServiceSession::DestroyRequest(SceInt32 serviceType, IPMI::Session *session,
				   int requestId, int flags)
{
	ServiceBinding *binding = FindService(serviceType);
	if (binding == NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_NOT_OPEN;
	}
	NpIpc2Mutex *mtx = binding->GetEntry()->GetServer()->GetLock();
	SceNpCommonPs4_A2A8493B(mtx);
	if (binding->GetBlockingSession() == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"DestroyRequest", kServiceServerSrcFile, 562,
			"ASSERT", "m_blSvr"));
	}
	int ret = binding->GetBlockingSession()->DestroyRequest(session, requestId, flags);
	SceNpCommonPs4_6BA5A164(mtx);
	return (ret >= 0) ? 0 : ret;
}

int ServiceSession::AbortRequest(SceInt32 serviceType, IPMI::Session *session,
				 int requestId, int flags)
{
	ServiceBinding *binding = FindService(serviceType);
	if (binding == NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_NOT_OPEN;
	}
	NpIpc2Mutex *mtx = binding->GetEntry()->GetServer()->GetLock();
	SceNpCommonPs4_A2A8493B(mtx);
	if (binding->GetBlockingSession() == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"AbortRequest", kServiceServerSrcFile, 575,
			"ASSERT", "m_blSvr"));
	}
	int ret = binding->GetBlockingSession()->AbortRequest(session, requestId, flags);
	SceNpCommonPs4_6BA5A164(mtx);
	return (ret >= 0) ? 0 : ret;
}

int ServiceSession::StartRequest(SceInt32 serviceType, int requestId, int bitIndex)
{
	ServiceBinding *binding = FindService(serviceType);
	if (binding == NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_NOT_OPEN;
	}
	NpIpc2Mutex *mtx = binding->GetEntry()->GetServer()->GetLock();
	SceNpCommonPs4_A2A8493B(mtx);
	if (binding->GetBlockingSession() == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StartRequest", kServiceServerSrcFile, 588,
			"ASSERT", "m_blSvr"));
	}
	int ret = binding->GetBlockingSession()->StartRequest(m_ipmiSession, requestId, bitIndex);
	SceNpCommonPs4_6BA5A164(mtx);
	return (ret >= 0) ? 0 : ret;
}

int ServiceBinding::FinishRequest(int requestId)
{
	NpIpc2Mutex *mtx = m_entry->GetServer()->GetLock();
	SceNpCommonPs4_A2A8493B(mtx);
	if (m_blSvr == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"FinishRequest", kServiceServerSrcFile, 598,
			"ASSERT", "m_blSvr"));
	}
	int ret = m_blSvr->FinishRequest(requestId);
	SceNpCommonPs4_6BA5A164(mtx);
	return (ret >= 0) ? 0 : ret;
}

int ServiceSession::FinishRequest(ServiceBinding *binding, int requestId)
{
	return binding->FinishRequest(requestId);
}

int ServiceSession::DequeueEvent(SceInt32 serviceType, void *outBuf, SceSize size)
{
	ServiceBinding *binding = FindService(serviceType);
	if (binding == NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_NOT_OPEN;
	}
	if (binding->GetEventQueueSession() == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"DequeueEvent", kServiceServerSrcFile, 616,
			"ASSERT", "m_eqSvr"));
	}
	int ret = binding->GetEventQueueSession()->Dequeue(0, outBuf, size);
	return (ret >= 0) ? 0 : ret;
}

int ServiceSession::SetEventFlag(SceInt32 serviceType, SceUInt32 evfIndex, SceUInt64 bitPattern)
{
	ServiceBinding *binding = FindService(serviceType);
	if (binding == NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_NOT_OPEN;
	}
	if (binding->GetEventFlagSession() == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"SetEventFlag", kServiceServerSrcFile, 649,
			"ASSERT", "m_efSvr"));
	}
	return binding->GetEventFlagSession()->SetEventFlag(evfIndex, bitPattern);
}

void ServiceSession::OnDisconnect(IPMI::Session *session)
{
	CloseAllServices(session);
}

/* ============================================================================
 * ServiceServer
 * ============================================================================ */

ServiceServer::ServiceServer()
	: m_serviceCount(0)
	, m_maxBlockingRequests(0)
{
	sceClibMemset(m_services, 0, sizeof(m_services));
}

ServiceServer::~ServiceServer()
{
	ClearServices();
}

void ServiceServer::ClearServices(void)
{
	for (SceUInt32 i = 0; i < m_serviceCount; i++) {
		if (m_services[i] != NULL) {
			delete m_services[i];
		}
		m_services[i] = NULL;
	}
	m_serviceCount = 0;
}

void ServiceServer::Destroy(void)
{
	ClearServices();
	IpmiServer::Destroy();
	sceClibMemset(m_services, 0, sizeof(m_services));
	if (IsInit()) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Destroy", kServiceServerSrcFile, 1311,
			"ASSERT", "!IsInit()"));
	}
}

int ServiceServer::Init(const IpmiServerConfig *config)
{
	if (m_ipmiServer != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kServiceServerSrcFile, 1277,
			"ASSERT", "!IsInit()"));
	}

	IpmiServerConfig ipmiCfg;
	ipmiCfg.serverName[0] = '\0';
	ipmiCfg.maxClients = 1;
	ipmiCfg.maxSyncRequestSize = 0x1400;
	ipmiCfg.maxSyncResponseSize = 0x1400;
	ipmiCfg.maxAsyncRequestSize = 1;
	ipmiCfg.maxAsyncResponseSize = 0x1400;
	ipmiCfg.maxEventDataSize = 0x1400;
	ipmiCfg.maxBlockingRequests = 0;
	sceClibStrlcpy(ipmiCfg.serverName, config->serverName, sizeof(ipmiCfg.serverName));
	ipmiCfg.maxClients = config->maxClients + config->maxBlockingRequests;
	ipmiCfg.maxSyncRequestSize = config->maxSyncRequestSize;
	ipmiCfg.maxSyncResponseSize = config->maxSyncResponseSize;
	ipmiCfg.maxAsyncRequestSize = config->maxAsyncRequestSize;
	ipmiCfg.maxAsyncResponseSize = config->maxAsyncResponseSize;
	ipmiCfg.maxEventDataSize = config->maxEventDataSize;

	int ret = IpmiServer::Init(&ipmiCfg);
	if (ret < 0) {
		return ret;
	}

	m_maxBlockingRequests = config->maxBlockingRequests;
	sceClibMemset(m_services, 0, sizeof(m_services));
	m_serviceCount = 0;
	if (m_ipmiServer == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kServiceServerSrcFile, 1300,
			"ASSERT", "IsInit()"));
	}
	return 0;
}

ServiceEntry *ServiceServer::FindRegisteredService(SceInt32 serviceType) const
{
	for (SceUInt32 i = 0; i < m_serviceCount; i++) {
		if (m_services[i] != NULL && m_services[i]->GetServiceType() == serviceType) {
			return m_services[i];
		}
	}
	return NULL;
}

int ServiceServer::RegisterService(const ServiceDescriptor *desc)
{
	if (FindRegisteredService(desc->serviceType) != NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_ALREADY_REGISTERED;
	}
	if (m_serviceCount >= NP_IPC2_MAX_SERVICES) {
		return SCE_NP_IPC2_ERROR_SERVICE_MAX;
	}

	void *mem = SceNpCommonPs4_0C922423(sizeof(ServiceEntry), GetAllocator());
	ServiceEntry *entry = (mem != NULL) ? new (mem) ServiceEntry() : NULL;
	if (entry == NULL) {
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}
	entry->Init(this, desc);
	m_services[m_serviceCount] = entry;
	m_serviceCount++;
	return 0;
}

int ServiceServer::UnregisterService(SceInt32 serviceType)
{
	for (SceUInt32 i = 0; i < m_serviceCount; i++) {
		if (m_services[i] != NULL && m_services[i]->GetServiceType() == serviceType) {
			delete m_services[i];
			for (SceUInt32 j = i; j + 1 < m_serviceCount; j++) {
				m_services[j] = m_services[j + 1];
			}
			m_serviceCount--;
			m_services[m_serviceCount] = NULL;
			return 0;
		}
	}
	return SCE_NP_IPC2_ERROR_SERVICE_NOT_REGISTERED;
}

int ServiceServer::RegisterServices(const ServiceDescriptor *descTable)
{
	int count = 0;
	while (descTable[count].serviceType != -1) {
		int ret = RegisterService(&descTable[count]);
		if (ret < 0) {
			for (int i = 0; i < count; i++) {
				UnregisterService(descTable[i].serviceType);
			}
			return ret;
		}
		count++;
	}
	return 0;
}

int ServiceServer::FinishRequest(IPMI::Session *session, SceInt32 serviceType, int requestId)
{
	ServiceSession *ctx = static_cast<ServiceSession *>(FindClient(session));
	if (ctx == NULL) {
		return SCE_NP_IPC2_ERROR_CLIENT_NOT_FOUND;
	}
	ServiceBinding *binding = ctx->FindService(serviceType);
	if (binding == NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_NOT_OPEN;
	}
	int ret = binding->FinishRequest(requestId);
	return (ret >= 0) ? 0 : ret;
}

int ServiceServer::SetEventFlag(IPMI::Session *session, SceInt32 serviceType,
				SceUInt32 evfIndex, SceUInt64 bitPattern)
{
	ServiceSession *ctx = static_cast<ServiceSession *>(FindClient(session));
	if (ctx == NULL) {
		return SCE_NP_IPC2_ERROR_CLIENT_NOT_FOUND;
	}
	ServiceBinding *binding = ctx->FindService(serviceType);
	if (binding == NULL) {
		return SCE_NP_IPC2_ERROR_SERVICE_NOT_OPEN;
	}
	EventFlagSession *ef = binding->GetEventFlagSession();
	if (ef == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"SetEventFlag", kServiceServerSrcFile, 649,
			"ASSERT", "m_efSvr"));
	}
	int ret = ef->SetEventFlag(evfIndex, bitPattern);
	return (ret >= 0) ? 0 : ret;
}

int ServiceServer::onNewClient(IPMI::Server *pServer, const IPMI::Session::Config *pConfig,
			       const void *pParam, SceSize paramSize)
{
	(void)pParam;
	(void)paramSize;
	if (m_ipmiServer != pServer) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"onNewClient", kServiceServerSrcFile, 1442,
			"ASSERT", "m_ipmiServer == server"));
	}

	void *mem = SceNpCommonPs4_0C922423(sizeof(ServiceSession), GetAllocator());
	ServiceSession *ctx = (mem != NULL) ? new (mem) ServiceSession() : NULL;
	if (ctx == NULL) {
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}
	BlockingServerConfig blCfg;
	blCfg.maxOutstanding = 64;
	int ret = ctx->Init(this, pConfig, &blCfg);
	if (ret < 0) {
		delete ctx;
		return ret;
	}
	ret = AddClient(ctx);
	if (ret < 0) {
		delete ctx;
		return ret;
	}
	for (SceUInt32 i = 0; i < m_serviceCount; i++) {
		m_services[i]->OnClientConnect(ctx->GetIpmiSession());
	}
	return 0;
}

void ServiceServer::onSessionClosedByClient(IPMI::Session *pSession)
{
	ServiceSession *ctx = static_cast<ServiceSession *>(RemoveClient(pSession));
	if (ctx != NULL) {
		ctx->OnDisconnect(pSession);
		for (SceUInt32 i = 0; i < m_serviceCount; i++) {
			m_services[i]->OnClientDisconnect(pSession);
		}
		delete ctx;
	}
}

void ServiceServer::onSyncMethodDispatch(IPMI::Session *pSession, SceUInt32 methodId,
					 void *pIn, SceSize inSize, SceUInt32 outCount,
					 void *pOut, SceSize outSize)
{
	(void)outCount;
	(void)pOut;
	(void)outSize;
	ServiceSession *ctx = static_cast<ServiceSession *>(FindClient(pSession));
	if (ctx == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"onSyncMethodDispatch", kServiceServerSrcFile, 1540,
			"ASSERT", "context != 0"));
	}
	if (pIn == NULL) {
		pSession->respondToSyncMethodRequest(SCE_NP_IPC2_ERROR_INVALID_ARGUMENT, static_cast<const void *>(NULL), 0);
		return;
	}
	const SceUInt32 *args = static_cast<const SceUInt32 *>(pIn);
	switch (methodId) {
	case 0:
		if (inSize < 4) {
			pSession->respondToSyncMethodRequest(SCE_NP_IPC2_ERROR_INVALID_ARGUMENT, static_cast<const void *>(NULL), 0);
			return;
		}
		pSession->respondToSyncMethodRequest(ctx->OpenService(static_cast<SceInt32>(args[0]), pSession), static_cast<const void *>(NULL), 0);
		break;
	case 1: {
		if (inSize < 4) {
			pSession->respondToSyncMethodRequest(SCE_NP_IPC2_ERROR_INVALID_ARGUMENT, static_cast<const void *>(NULL), 0);
			return;
		}
		ServiceBinding *binding = ctx->RemoveService(static_cast<SceInt32>(args[0]));
		if (binding != NULL) {
			ctx->CloseServiceBinding(binding, pSession);
			delete binding;
			pSession->respondToSyncMethodRequest(0, static_cast<const void *>(NULL), 0);
		} else {
			pSession->respondToSyncMethodRequest(SCE_NP_IPC2_ERROR_SERVICE_NOT_OPEN, static_cast<const void *>(NULL), 0);
		}
		break;
	}
	case 2: {
		if (inSize < 0x8C) {
			pSession->respondToSyncMethodRequest(SCE_NP_IPC2_ERROR_INVALID_ARGUMENT, static_cast<const void *>(NULL), 0);
			return;
		}
		int reqId = 0;
		int ret = ctx->CreateRequest(static_cast<SceInt32>(args[0]), &args[2], args[34],
					     static_cast<char>(args[1]), &reqId);
		pSession->respondToSyncMethodRequest((ret == 0) ? reqId : ret, static_cast<const void *>(NULL), 0);
		break;
	}
	case 3:
		if (inSize < 0xC) {
			pSession->respondToSyncMethodRequest(SCE_NP_IPC2_ERROR_INVALID_ARGUMENT, static_cast<const void *>(NULL), 0);
			return;
		}
		pSession->respondToSyncMethodRequest(
			ctx->StartRequest(static_cast<SceInt32>(args[0]), args[1], args[2]), static_cast<const void *>(NULL), 0);
		break;
	case 4:
		if (inSize < 0xC) {
			pSession->respondToSyncMethodRequest(SCE_NP_IPC2_ERROR_INVALID_ARGUMENT, static_cast<const void *>(NULL), 0);
			return;
		}
		pSession->respondToSyncMethodRequest(
			ctx->DestroyRequest(static_cast<SceInt32>(args[0]), pSession, args[2],
					    static_cast<char>(args[1])),
			static_cast<const void *>(NULL), 0);
		break;
	case 5:
		if (inSize < 0xC) {
			pSession->respondToSyncMethodRequest(SCE_NP_IPC2_ERROR_INVALID_ARGUMENT, static_cast<const void *>(NULL), 0);
			return;
		}
		pSession->respondToSyncMethodRequest(
			ctx->AbortRequest(static_cast<SceInt32>(args[0]), pSession, args[2],
					  static_cast<char>(args[1])),
			static_cast<const void *>(NULL), 0);
		break;
	case 6: {
		if (inSize < 8) {
			pSession->respondToSyncMethodRequest(SCE_NP_IPC2_ERROR_INVALID_ARGUMENT, static_cast<const void *>(NULL), 0);
			return;
		}
		SceUInt32 size = args[1];
		SceUInt8 buf[1024];
		int ret = SCE_NP_IPC2_ERROR_INVALID_ARGUMENT;
		if (size < 0x400) {
			ret = ctx->DequeueEvent(static_cast<SceInt32>(args[0]), buf, size);
		}
		pSession->respondToSyncMethodRequest(ret, buf, size);
		break;
	}
	default:
		break;
	}
}

void ServiceServer::onSyncMethodDispatch(IPMI::Session *pSession, SceUInt32 methodId,
					 const IPMI::DataInfo *pInList, SceUInt32 inCount,
					 IPMI::BufferInfo *pOutList, SceUInt32 outCount)
{
	ServiceSession *ctx = static_cast<ServiceSession *>(FindClient(pSession));
	if (ctx == NULL) {
		return;
	}
	ServiceBinding *binding = ctx->FindServiceByMethodId(methodId);
	if (binding != NULL) {
		binding->GetEntry()->OnSyncMethod(ctx->GetIpmiSession(), methodId, pInList, inCount, pOutList, outCount);
	}
}

void ServiceServer::onAsyncMethodDispatch(IPMI::Session *pSession, SceUInt32 requestId,
					  SceUInt32 methodId, const IPMI::DataInfo *pInList,
					  SceUInt32 inCount)
{
	ServiceSession *ctx = static_cast<ServiceSession *>(FindClient(pSession));
	if (ctx == NULL) {
		return;
	}
	ServiceBinding *binding = ctx->FindServiceByMethodId(methodId);
	if (binding != NULL) {
		binding->GetEntry()->OnAsyncMethod(ctx->GetIpmiSession(), requestId, methodId, pInList, inCount);
	}
}

} /* namespace Ipc2 */
} /* namespace Np */
} /* namespace sce */
