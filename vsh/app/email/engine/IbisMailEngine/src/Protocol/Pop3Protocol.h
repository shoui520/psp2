#pragma once

#include "ProtocolBase.h"
#include "../Utility/OutputStream.h"

class Pop3Stat : public IbisObject {
public:
	int messageCount;
	SceInt64 totalSize;
};

class Pop3Protocol;

class Pop3UidlInputStream : public IbisInputStream {
public:
	Pop3UidlInputStream(Pop3Protocol *protocol, bool isList)
		: m_protocol(protocol)
		, m_isList(isList)
	{
	}

	virtual ~Pop3UidlInputStream();
	virtual void Close();

	int ReadUidl(int *outMsgNum, StringBase **outUid);

private:
	Pop3Protocol *m_protocol;
	bool m_isList;
};

class Pop3Protocol : public ProtocolBase {
public:
	Pop3Protocol(const char *host, int port, const char *user, const char *password);
	virtual ~Pop3Protocol();

	virtual int ReceiveGreeting();
	virtual int CheckStartTlsCapability();
	virtual int SendStartTls();
	virtual int Authenticate(int *outAuthResult);
	virtual int Quit();
	virtual int Noop(bool waitResponse);
	virtual void OnBeforeStartTls();
	virtual void ResetProtocolState() {}

	int Stat(Pop3Stat *outStat, bool useLock);
	int Uidl(Pop3UidlInputStream **outStream);
	int Uidl(int msgNum, Pop3UidlInputStream **outStream);
	int Top(int msgNum, int lines, IbisOutputStream *outStream, bool useLock);
	int Retr(int msgNum, ProtocolInputStream **outStream);
	int Dele(int msgNum, bool useLock);

private:
	StringBase *SendPop3Command(const char *command, const char **endTags);
	int AuthUserPass();
	int AuthApop(int *outAuthResult);
	int SendAuthChallenge(const char *mechanism, StringBase *outChallenge);
	int AuthDigestMd5(int *outAuthResult);
	int AuthCramMd5(int *outAuthResult);

	StringBase *m_apopTimestamp;
};
