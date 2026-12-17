#pragma once

#include "ProtocolBase.h"
#include "../Utility/Hashtable.h"

class ImapProtocol : public ProtocolBase {
public:
	ImapProtocol(const char *host, int port, const char *user, const char *password);
	ImapProtocol(const char *host, int port, const char *user, const char *password, const char *pathPrefix);
	virtual ~ImapProtocol();

	virtual int ReceiveGreeting();
	virtual int CheckStartTlsCapability();
	virtual int SendStartTls();
	virtual int Authenticate(int *outAuthResult);
	virtual int Quit();
	virtual int Noop(bool waitResponse);
	virtual void OnBeforeStartTls();
	virtual void ResetProtocolState();

private:
	StringBase *SendImapCommand(const char *command, StringBase **outTag);
	StringBase *FormatCurrentTag();
	StringBase *SendRawCommand(const char *command);
	int SendAuthChallenge(const char *mechanism, StringBase *outChallenge);
	int AuthLogin(int *outAuthResult);
	int AuthDigestMd5(int *outAuthResult);
	int AuthCramMd5(int *outAuthResult);
	int AuthPlain(int *outAuthResult);
	int SendId(IbisHashtable<StringBase, StringBase> *params);

	int m_tagCounter;
	StringBase *m_selectedMailbox;
	StringBase *m_pathPrefix;
};
