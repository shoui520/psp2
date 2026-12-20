#pragma once

#include "../Utility/Thread.h"
#include "../Utility/StringBase.h"
#include "../Utility/ResponseBufferStream.h"
#include "../Utility/InputStream.h"
#include "Socket.h"

class ProtocolBase : public IbisThread {
public:
	ProtocolBase(const char *host, int port, const char *user, const char *password);
	virtual ~ProtocolBase();

	virtual void Run();
	virtual int ReceiveGreeting() = 0;
	virtual int CheckStartTlsCapability() = 0;
	virtual int SendStartTls() = 0;
	virtual int Authenticate(int *outAuthResult) = 0;
	virtual int Quit() = 0;
	virtual int Noop(bool waitResponse) = 0;
	virtual void OnBeforeStartTls() = 0;
	virtual void ResetProtocolState() = 0;

	void Disconnect();
	void Cancel();
	int Connect(SocketEventListener *listener, int recvTimeout, int sendTimeout,
		    int resolverTimeout, int resolverRetry);
	void ResetResponseBuffer();
	StringBase *GetServerMessage() const;
	StringBase *GetHost() const { return m_host; }
	void SetServerMessage(const char *prefix, const char **tags, const StringBase *response);

	int SendCommand(const char *command, bool appendCrLf, int length, bool keepBuffer);
	int SendLine(const char *command, int length, bool keepBuffer);
	int SendFile(const char *filePath);
	int SendQuit(const char *command, int length);

	int WaitResponse();
	int WaitAvailable();
	int WaitLine();
	int ReadResponse(char *dst, int length);
	StringBase *ReadLine(int *outError);

	static int FindBytes(const char *haystack, int haystackLen, const void *needle, SceSize needleLen);

	StringBase *ComputeCramMd5(const StringBase *challenge);
	int ParseDigestChallenge(const StringBase *challenge, StringBase *realm, StringBase *nonce,
				 StringBase *algorithm, StringBase *qop, StringBase *charset);
	int ComputeDigestHa1(const StringBase *algorithm, const StringBase *user, const StringBase *realm,
			     const StringBase *password, const StringBase *nonce, const StringBase *cnonce,
			     StringBase *outHa1);
	int ComputeDigestHa2(const char *method, const StringBase *digestUri, const StringBase *qop,
			     const StringBase *entityHash, StringBase *outHa2);
	int ComputeDigestResponse(const StringBase *ha1, const StringBase *ha2, const StringBase *nonce,
				  const StringBase *nc, const StringBase *cnonce, const StringBase *qop,
				  StringBase *outResponse);

protected:
	friend class ProtocolInputStream;
	friend class MailReceiveManager;
	friend class RequestCheckIncomingServer;
	friend class RequestCheckOutgoingServer;
	friend class RequestFindIncomingServer;
	friend class RequestFindOutgoingServer;
	friend class RequestMessageSend;

	int ConnectStartTls(SocketEventListener *listener, int recvTimeout, int sendTimeout,
			    int resolverTimeout, int resolverRetry);
	int ConnectSsl(SocketEventListener *listener, int recvTimeout, int sendTimeout,
		       int resolverTimeout, int resolverRetry);
	int ConnectPlain(SocketEventListener *listener, int recvTimeout, int sendTimeout,
			 int resolverTimeout, int resolverRetry);

	IbisSocket *m_socket;
	ResponseBufferStream *m_responseBuffer;
	StringBase *m_host;
	int m_port;
	StringBase *m_user;
	StringBase *m_password;
	int m_securityType;
	int m_authType;
	int m_lastError;
	bool m_recvStopped;
	bool m_authenticated;
	StringBase *m_serverMessage;
	bool m_isPlainMode;
	IbisMutex *m_responseMutex;
	SceUInt64 m_lastRecvTime;
	SceUInt64 m_lastSendTime;
};

class ProtocolInputStream : public IbisInputStream {
public:
	explicit ProtocolInputStream(ProtocolBase *protocol);
	virtual ~ProtocolInputStream();

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read() { return -1; }
	virtual void Close();

private:
	ProtocolBase *m_protocol;
};
