#pragma once

#include "../Utility/Object.h"

#if defined(FW_TYPE_CEX)
#define EMAIL_ENGINE_BUILD "J01509657"
#else
#define EMAIL_ENGINE_BUILD "J01509658"
#endif
#define EMAIL_ENGINE_SOURCE(name) \
	"W:\\Build\\" EMAIL_ENGINE_BUILD "\\vsh\\app\\email\\engine\\IbisMailEngine\\src\\IbisMailEngine\\" name

class EventListener;
class EventRequest;
class SocketEventListener;

class RequestBase : public IbisObject {
public:
	RequestBase();
	virtual ~RequestBase();
	virtual bool IsCanceled(bool ignoreLock) = 0;

	void ReleaseReceiveConnection();
	int ConnectReceiveServer(int accountId, int protocol, const char *host, int port,
				 const char *user, const char *password, const char *pathPrefix,
				 int useSsl, int authType, int eventId, EventListener *listener,
				 SocketEventListener *socketListener);

protected:
	EventRequest *m_eventRequest;
	bool m_active;
	bool m_connected;
};
