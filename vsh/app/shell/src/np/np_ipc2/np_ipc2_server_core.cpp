/*
 * np_ipc2_server_core.cpp
 * ServerRegistry and core heap/registry lifecycle for SceShell np_ipc2
 * (3.650.011-CEX: 0x813B6A46..0x813B6B5F).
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

__attribute__((noinline)) ServerRegistry::ServerRegistry() : m_head(NULL), m_tail(NULL) {}
__attribute__((noinline)) ServerRegistry::~ServerRegistry() {}

__attribute__((noinline)) void ServerRegistry::Register(IpmiServer *server)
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

__attribute__((noinline)) int ServerRegistry::StartAll(void)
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

__attribute__((noinline)) int ServerRegistry::Init(void) { return 0; }
__attribute__((noinline)) void ServerRegistry::StopAll(void) {}

static bool s_initialized = false;
ServerRegistry g_serverRegistry;

int InitServerCore(void)
{
	if (s_initialized) {
		return SCE_NP_IPC2_ERROR_ALREADY_INITIALIZED;
	}
	int ret = InitHeap(0x40000);
	if (ret < 0) {
		return ret;
	}
	ret = g_serverRegistry.Init();
	if (ret < 0) {
		TermHeap();
		return ret;
	}
	s_initialized = true;
	return 0;
}

int TermServerCore(void)
{
	if (!s_initialized) {
		return SCE_NP_IPC2_ERROR_NOT_INITIALIZED;
	}
	g_serverRegistry.StopAll();
	TermHeap();
	s_initialized = false;
	return 0;
}

int StartServerCore(void)
{
	int ret = g_serverRegistry.StartAll();
	return (ret >= 0) ? 0 : ret;
}

} /* namespace Ipc2 */
} /* namespace Np */
} /* namespace sce */
