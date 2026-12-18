#include "RequestBase.h"
#include "EventRequest.h"
#include "../Protocol/MailReceiveManager.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Mutex.h"
#include <stddef.h>

#define REQUEST_BASE_FILE EMAIL_ENGINE_SOURCE("RequestBase.cpp")

static int s_connectedAccountId = -1;
static int s_connectionCount;

RequestBase::RequestBase()
{
	m_active = true;
	m_connected = false;
}

RequestBase::~RequestBase()
{
}

void RequestBase::ReleaseReceiveConnection()
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (m_connected) {
		if (--s_connectionCount == 0) {
			if (g_env.m_receiveManager && g_env.m_receiveManager->GetProtocolType() == 1)
				g_env.m_receiveManager->Disconnect();
			s_connectedAccountId = -1;
		}
		m_connected = false;
	}
}

int RequestBase::ConnectReceiveServer(int accountId, int protocol, const char *host, int port,
				      const char *user, const char *password,
				      const char *pathPrefix, int useSsl, int authType, int eventId,
				      EventListener *listener, SocketEventListener *socketListener)
{
	if (g_env.m_receiveManager == NULL) {
		MailReceiveManager *manager = new MailReceiveManager();
		if (manager == NULL) {
			if (listener)
				listener->OnError(m_eventRequest, eventId, 0x80106A04, 0, NULL,
						  REQUEST_BASE_FILE, 153);
			return 0x80106A04;
		}
		if (g_env.m_receiveManager)
			delete g_env.m_receiveManager;
		g_env.m_receiveManager = manager;
	} else {
		g_env.m_receiveManager->Disconnect();
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, eventId);
		return 0x80106A02;
	}
	int ret = g_env.m_receiveManager->Connect(accountId, host, protocol, port, user, password,
						  pathPrefix, useSsl, 0, authType, socketListener);
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, eventId);
		return 0x80106A02;
	}
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, eventId, ret, 0,
					  g_env.m_receiveManager->GetServerMessage(), REQUEST_BASE_FILE,
					  188);
		return ret;
	}
	return 0;
}
