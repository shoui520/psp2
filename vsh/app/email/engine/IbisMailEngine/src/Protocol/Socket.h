#pragma once

#include "../Utility/Object.h"
#include "../Utility/Mutex.h"
#include "../Utility/StringBase.h"
#include "../Utility/InputStream.h"
#include "../Utility/OutputStream.h"
#include <net/in.h>

class SocketEventListener {
public:
	virtual ~SocketEventListener() {}
	virtual void OnSocketEvent(int event) = 0;
};

class IbisSocket;

class SocketInputStream : public IbisInputStream {
public:
	explicit SocketInputStream(IbisSocket *socket);
	virtual ~SocketInputStream();

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read() { return -1; }
	virtual void Close();

	int Read(char *buffer, int offset, unsigned int length, bool plain);

private:
	IbisSocket *m_socket;
};

class SocketOutputStream : public IbisOutputStream {
public:
	explicit SocketOutputStream(IbisSocket *socket);
	virtual ~SocketOutputStream();

	virtual int Write(const char *buffer, int offset, int length);
	virtual void Close();

	int Write(const char *buffer, int offset, unsigned int length, bool plain);

private:
	IbisSocket *m_socket;
};

class IbisSocket : public IbisObject {
public:
	explicit IbisSocket(SocketEventListener *listener);
	virtual ~IbisSocket();

	virtual int Connect(const char *host, int port);
	virtual int Close();
	virtual int Abort();
	virtual int Recv(char *buffer, int offset, unsigned int length);
	virtual int Send(const char *buffer, int offset, unsigned int length);

	int CloseInternal();
	int ResolveAddress(SceNetSockaddrIn *addr, const char *host, int port, int vport);
	int CreateSocket();

	SocketInputStream *GetInputStream();
	SocketOutputStream *GetOutputStream();
	void BeginSend();
	void EndSend();
	bool IsClosing() const;
	void SetRecvTimeout(int timeout);
	void SetSendTimeout(int timeout);
	void SetResolverTimeout(int timeout, int retry);
	int RecvPlain(char *buffer, int offset, unsigned int length);
	int SendPlain(const char *buffer, int offset, unsigned int length);

protected:
	SocketEventListener *m_listener;
	int m_socket;
	int m_resolver;
	bool m_aborted;
	int m_recvTimeout;
	int m_sendTimeout;
	int m_resolverTimeout;
	int m_resolverRetry;
	StringBase *m_host;
	int m_port;
	bool m_lastWasSend;
	SocketInputStream *m_inputStream;
	SocketOutputStream *m_outputStream;
	IbisMutex *m_mutex;
	int m_sendCount;
	bool m_closing;
};
