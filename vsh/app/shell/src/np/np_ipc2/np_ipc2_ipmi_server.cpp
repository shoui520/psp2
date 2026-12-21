/*
 * np_ipc2_ipmi_server.cpp
 * IpmiSession and IpmiServer wrappers for SceShell np_ipc2 server.
 */
#include "np_ipc2_internal.h"
#include <std/new>

namespace sce {
namespace Np {
namespace Ipc2 {

static const char *const kIpmiServerSrcFile =
	"W:\\Build\\" NP_IPC2_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_ipc_ps4\\np_ipc2\\server\\np_ipc2_ipmi_server.cpp";

class IpmiDispatchThread {
public:
	explicit IpmiDispatchThread(IpmiServer *server)
		: m_server(server)
	{
		SceNpCommonPs4_04CBEB81(reinterpret_cast<NpIpc2ThreadBase *>(this));
	}
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
	virtual ~IpmiDispatchThread()
	{
		SceNpCommonPs4_502309F4(reinterpret_cast<NpIpc2ThreadBase *>(this));
	}
	virtual int Run(void)
	{
		int ret = m_server->DispatchLoop();
		return (ret >= 0) ? 0 : ret;
	}

private:
	unsigned char m_base[0x38];
	IpmiServer *m_server;
};

IpmiSession::IpmiSession()
	: m_ipmiSession(NULL)
	, m_ipmiServer(NULL)
	, m_sessionWorkBuf(NULL)
{
}

IpmiSession::~IpmiSession()
{
	if (m_ipmiSession != NULL) {
		int ret = m_ipmiSession->destroy();
		if (ret != 0) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"dtor", kIpmiServerSrcFile, 49,
				"ASSERT", "ret==0"));
		}
	}
	if (m_sessionWorkBuf != NULL) {
		Free(m_sessionWorkBuf);
	}
}

__attribute__((noinline)) void IpmiSession::Finalize(void)
{
	if (m_ipmiSession != NULL) {
		int ret = m_ipmiSession->destroy();
		if (ret != 0) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"dtor", kIpmiServerSrcFile, 49,
				"ASSERT", "ret==0"));
		}
	}
	if (m_sessionWorkBuf != NULL) {
		Free(m_sessionWorkBuf);
	}
	m_sessionWorkBuf = NULL;
	m_ipmiSession = NULL;
}

int IpmiSession::Init(IpmiServer *server, const IPMI::Session::Config *sessionConfig)
{
	if (m_ipmiSession != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kIpmiServerSrcFile, 66,
			"ASSERT", "!IsInit()"));
	}

	m_sessionWorkBuf = Alloc(sessionConfig->bufferSize);
	if (m_sessionWorkBuf == NULL) {
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}

	int ret = server->GetIpmiServer()->createSession(
		&m_ipmiSession, NULL, m_sessionWorkBuf);
	if (ret < 0) {
		return ret;
	}

	m_ipmiServer = server;
	if (m_ipmiSession == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kIpmiServerSrcFile, 88,
			"ASSERT", "IsInit()"));
	}
	return 0;
}

IpmiServer::IpmiServer()
	: m_ipmiServer(NULL)
	, m_serverObjBuf(NULL)
	, m_workBufSize(0)
	, m_workBuf(NULL)
	, m_mutex(NULL)
	, m_dispatchThread(NULL)
	, m_clients(NULL)
{
}

IpmiServer::~IpmiServer()
{
	Cleanup();
}

__attribute__((noinline)) void IpmiServer::Cleanup(void)
{
	if (m_dispatchThread != NULL) {
		StopDispatch();
	}
	if (m_ipmiServer != NULL) {
		m_ipmiServer->destroy();
	}
	if (m_clients != NULL) {
		for (SceUInt32 i = 0; i < m_maxClients; i++) {
			if (m_clients[i] != NULL) {
				delete m_clients[i];
			}
		}
		Free(m_clients);
	}
	if (m_workBuf != NULL) {
		Free(m_workBuf);
	}
	if (m_serverObjBuf != NULL) {
		Free(m_serverObjBuf);
	}
	if (m_mutex != NULL) {
		delete m_mutex;
	}
}

void IpmiServer::Destroy(void)
{
	Cleanup();
	m_ipmiServer = NULL;
	m_serverObjBuf = NULL;
	m_workBufSize = 0;
	m_workBuf = NULL;
	m_dispatchThread = NULL;
	m_clients = NULL;
}

int IpmiServer::Init(const IpmiServerConfig *config)
{
	if (m_ipmiServer != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kIpmiServerSrcFile, 207,
			"ASSERT", "!IsInit()"));
	}

	IPMI::Server::Config ipmiCfg;
	ipmiCfg.maxRequestSize = 0xF00;
	ipmiCfg.maxMessageSize = 0xF00;
	ipmiCfg.pEventHandler = this;
	ipmiCfg.reserved = 0;
	ipmiCfg.budget = 0;
	ipmiCfg.openLimit = -1;
	ipmiCfg.serviceName[0] = '\0';
	sceClibStrlcpy(ipmiCfg.serviceName, config->serverName, 17);

	SceSize asyncTotal = config->maxAsyncResponseSize + config->maxEventDataSize;
	if (asyncTotal > config->maxBlockingRequests) {
		ipmiCfg.budget = asyncTotal;
	} else {
		ipmiCfg.budget = config->maxBlockingRequests;
	}

	int ret;
	m_serverObjBuf = Alloc(0x100);
	if (m_serverObjBuf == NULL) {
		Destroy();
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}

	m_workBufSize = IPMI::Server::getWorkBufferSize(&ipmiCfg);
	m_workBuf = Alloc(m_workBufSize);
	if (m_workBuf == NULL) {
		Destroy();
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}

	m_clients = static_cast<IpmiSession **>(
		Alloc(sizeof(IpmiSession *) * config->maxClients));
	if (m_clients == NULL) {
		Destroy();
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}
	sceClibMemset(m_clients, 0, sizeof(IpmiSession *) * config->maxClients);

	{
		void *mtxMem = SceNpCommonPs4_0C922423(12, GetAllocator());
		m_mutex = (mtxMem != NULL) ? static_cast<NpIpc2Mutex *>(SceNpCommonPs4_4266D870(static_cast<NpIpc2Mutex *>(mtxMem))) : NULL;
	}
	if (m_mutex == NULL) {
		Destroy();
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}

	ret = SceNpCommonPs4_8AA7E995(m_mutex, "SceNpIpc2IpmiServer", 1);
	if (ret < 0) {
		Destroy();
		return ret;
	}

	m_clientCount = 0;
	m_maxClients = config->maxClients;
	ret = IPMI::Server::create(&m_ipmiServer, &ipmiCfg, NULL, m_serverObjBuf);
	if (ret < 0) {
		Destroy();
		return ret;
	}

	sceClibStrlcpy(m_serverName, config->serverName, sizeof(m_serverName));
	if (m_ipmiServer == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Init", kIpmiServerSrcFile, 268,
			"ASSERT", "IsInit()"));
	}
	return 0;
}

int IpmiServer::StartDispatch(void)
{
	if (m_ipmiServer == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StartDispatch", kIpmiServerSrcFile, 316,
			"ASSERT", "IsInit()"));
	}
	if (m_dispatchThread != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StartDispatch", kIpmiServerSrcFile, 317,
			"ASSERT", "m_thread == 0"));
	}

	void *mem = SceNpCommonPs4_0C922423(sizeof(IpmiDispatchThread), GetAllocator());
	IpmiDispatchThread *thr = (mem != NULL) ? new (mem) IpmiDispatchThread(this) : NULL;
	m_dispatchThread = reinterpret_cast<NpIpc2ThreadBase *>(thr);
	if (thr == NULL) {
		return SCE_NP_IPC2_ERROR_OUT_OF_MEMORY;
	}

	char threadName[32];
	sceClibSnprintf(threadName, sizeof(threadName), "%sIpcServer", m_serverName);
	int ret = SceNpCommonPs4_D699FE34(m_dispatchThread, threadName, 0x10000100u, 0x1000, 0);
	if (ret >= 0) {
		ret = SceNpCommonPs4_8CBDFDB7(m_dispatchThread);
		if (ret >= 0) {
			return 0;
		}
	}

	if (m_dispatchThread != NULL) {
		delete reinterpret_cast<IpmiDispatchThread *>(m_dispatchThread);
		m_dispatchThread = NULL;
	}
	return ret;
}

int IpmiServer::StopDispatch(void)
{
	if (m_ipmiServer == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StopDispatch", kIpmiServerSrcFile, 367,
			"ASSERT", "IsInit()"));
	}
	if (m_dispatchThread == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"StopDispatch", kIpmiServerSrcFile, 368,
			"ASSERT", "m_thread != 0"));
	}

	m_ipmiServer->shutdownDispatcher();
	SceNpCommonPs4_2C0585AD(m_dispatchThread, NULL);
	if (m_dispatchThread != NULL) {
		delete reinterpret_cast<IpmiDispatchThread *>(m_dispatchThread);
	}
	m_dispatchThread = NULL;
	return 0;
}

int IpmiServer::DispatchLoop(void)
{
	return m_ipmiServer->runDispatcher(m_workBuf, m_workBufSize);
}

IpmiSession *IpmiServer::FindClient(IPMI::Session *session) const
{
	for (SceUInt32 i = 0; i < m_maxClients; i++) {
		if (m_clients[i] != NULL && m_clients[i]->GetIpmiSession() == session) {
			return m_clients[i];
		}
	}
	return NULL;
}

int IpmiServer::AddClient(IpmiSession *client)
{
	for (SceUInt32 i = 0; i < m_maxClients; i++) {
		if (m_clients[i] == NULL) {
			m_clients[i] = client;
			return 0;
		}
	}
	return SCE_NP_IPC2_ERROR_CLIENT_MAX;
}

IpmiSession *IpmiServer::RemoveClient(IPMI::Session *session)
{
	for (SceUInt32 i = 0; i < m_maxClients; i++) {
		if (m_clients[i] != NULL && m_clients[i]->GetIpmiSession() == session) {
			IpmiSession *found = m_clients[i];
			m_clients[i] = NULL;
			return found;
		}
	}
	return NULL;
}

} /* namespace Ipc2 */
} /* namespace Np */
} /* namespace sce */
