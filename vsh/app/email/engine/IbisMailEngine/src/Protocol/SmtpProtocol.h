#pragma once

#include "ProtocolBase.h"
#include "../Utility/List.h"

class SmtpProtocol : public ProtocolBase {
public:
	SmtpProtocol(const char *host, int port, const char *user, const char *password);
	virtual ~SmtpProtocol();

	virtual int ReceiveGreeting();
	virtual int CheckStartTlsCapability();
	virtual int SendStartTls();
	virtual int Authenticate(int *outAuthResult);
	virtual int Quit();
	virtual int Noop(bool waitResponse);
	virtual void OnBeforeStartTls();
	virtual void ResetProtocolState() {}

	int SendMail(const char *from, IbisVector *toList, IbisVector *ccList, IbisVector *bccList,
		     const char *header, IbisVector *parts, StringBase *outBoundary);

private:
	StringBase *SendSmtpCommand(const char *command);
	int SendHelo();
	int SendAuthChallenge(const char *mechanism, StringBase *outChallenge);
	int AuthLoginWithCredentials(int *outAuthResult);
	int AuthLogin(int *outAuthResult);
	int AuthDigestMd5(int *outAuthResult);
	int AuthCramMd5(int *outAuthResult);
	int AuthPlain(int *outAuthResult);
	void SendDotStuffed(IbisInputStream *stream);

	bool m_authCramMd5;
	bool m_authDigestMd5;
	bool m_authLogin;
	bool m_authPlain;
};
