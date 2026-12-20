#include "SmtpProtocol.h"
#include "SmtpPart.h"
#include "../IbisMailEngine/PRXMain.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Base64Decoder.h"
#include "../Utility/Base64Encoder.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/ByteArrayInputStream.h"
#include "../Utility/Date.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/FileInputStream.h"
#include "../Utility/Integer.h"
#include "../Utility/MessageDigest.h"
#include "../Utility/System.h"
extern "C" {
#include <libsfmt19937.h>
}

int emailIsDigit(int c);

SmtpProtocol::SmtpProtocol(const char *host, int port, const char *user, const char *password)
	: ProtocolBase(host, port, user, password)
{
	m_authPlain = false;
	m_authLogin = false;
	m_authDigestMd5 = false;
	m_authCramMd5 = false;
}

SmtpProtocol::~SmtpProtocol()
{
}

StringBase *SmtpProtocol::SendSmtpCommand(const char *command)
{
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return NULL;
	}

	int err = 0;
	if (command) {
		err = SendLine(command, -1, false);
		if (err != 0) {
			m_lastError = err;
			return NULL;
		}
	}

	int waitErr = WaitResponse();
	if (waitErr < 0) {
		m_lastError = waitErr;
		return NULL;
	}
	err = waitErr;

	StringBase *response = new StringBase();
	if (!response) {
		m_lastError = (int)0x80106A04;
		return NULL;
	}

	while (true) {
		StringBase *line = ReadLine(&err);
		if (err < 0) {
			m_lastError = err;
			if (line)
				delete line;
			delete response;
			return NULL;
		}
		if (!line && err == 0) {
			if (line)
				delete line;
			if (m_lastError >= 0)
				m_lastError = (int)0x80106A14;
			delete response;
			return NULL;
		}

		response->Append(line);
		const char *lineStr = line->GetString();
		if (line->GetLength() > 3 &&
		    emailIsDigit(lineStr[0]) &&
		    emailIsDigit(lineStr[1]) &&
		    emailIsDigit(lineStr[2])) {
			int lineLen = line->GetLength();
			if (lineLen == 5 && lineStr[3] == '\r' && lineStr[4] == '\n') {
				m_lastError = 0;
				if (line)
					delete line;
				return response;
			}
			if (lineLen > 4 && lineStr[3] == ' ') {
				m_lastError = 0;
				if (line)
					delete line;
				return response;
			}
		}

		response->Append("\r\n", -1);
		if (line)
			delete line;
	}
}

int SmtpProtocol::ReceiveGreeting()
{
	StringBase *response = SendSmtpCommand(NULL);
	if (!response)
		return m_lastError;

	if (response->GetLength() < 3) {
		m_lastError = (int)0x80106A16;
		delete response;
		return (int)0x80106A16;
	}

	int code = IbisInteger::ParseInt(response->GetString(), 3);
	if (code == 0) {
		m_lastError = (int)0x80106A11;
		delete response;
		return (int)0x80106A11;
	}

	if (code < 200 || code >= 400) {
		SetServerMessage(NULL, NULL, response);
		m_lastError = (int)0x80106A11;
		delete response;
		return (int)0x80106A11;
	}

	delete response;
	return 0;
}

int SmtpProtocol::SendHelo()
{
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return (int)0x80106A10;
	}

	int err = 0;
	err = SendLine("HELO 127.0.0.1", -1, false);
	if (err != 0) {
		m_lastError = err;
		return err;
	}

	err = WaitResponse();
	if (err < 0) {
		m_lastError = err;
		return err;
	}

	while (true) {
		StringBase *line = ReadLine(&err);
		int readErr = err;
		if (readErr < 0) {
			m_lastError = readErr;
			if (line)
				delete line;
			return readErr;
		}
		if (!line)
			return 0;

		if (line->GetLength() < 4) {
			delete line;
			continue;
		}

		int code = IbisInteger::ParseInt(line->GetString(), 3);
		if (code == 0) {
			m_lastError = (int)0x80106A11;
			delete line;
			return (int)0x80106A11;
		}
		if (code < 200 || code >= 400) {
			SetServerMessage(NULL, NULL, line);
			m_lastError = (int)0x80106A11;
			delete line;
			return (int)0x80106A11;
		}

		const char *lineStr = line->GetString();
		char sep = lineStr[3];
		if ((line->GetLength() == 5 && sep == '\r' && lineStr[4] == '\n') || sep == ' ') {
			delete line;
			return 0;
		}

		delete line;
	}
}

int SmtpProtocol::CheckStartTlsCapability()
{
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return (int)0x80106A10;
	}

	int err = 0;
	err = SendLine("EHLO 127.0.0.1", -1, false);
	if (err != 0) {
		m_lastError = err;
		return err;
	}

	err = WaitResponse();
	if (err < 0) {
		m_lastError = err;
		return err;
	}

	while (true) {
		StringBase *line = ReadLine(&err);
		int readErr = err;
		if (readErr < 0) {
			m_lastError = readErr;
			if (line)
				delete line;
			return readErr;
		}
		if (!line)
			return 0;

		if (line->GetLength() < 4) {
			delete line;
			continue;
		}

		int code = IbisInteger::ParseInt(line->GetString(), 3);
		if (code == 0) {
			m_lastError = (int)0x80106A11;
			delete line;
			return (int)0x80106A11;
		}
		if (code < 200 || code >= 400) {
			SetServerMessage(NULL, NULL, line);
			m_lastError = (int)0x80106A11;
			delete line;
			return (int)0x80106A11;
		}

		const char *lineStr = line->GetString();
		char sep = lineStr[3];
		if (line->GetLength() == 5 && sep == '\r' && lineStr[4] == '\n') {
			delete line;
			return 0;
		}

		bool isLast = (sep == ' ');
		StringBase *sub = line->Substring(4);
		delete line;
		StringBase *trimmed = sub->Trim();
		if (sub)
			delete sub;
		line = trimmed->ToUpperCase();
		if (trimmed)
			delete trimmed;

		if (line->StartsWith("AUTH", 0)) {
			if (line->IndexOf("CRAM-MD5", 0) >= 0)
				m_authCramMd5 = true;
			if (line->IndexOf("DIGEST-MD5", 0) >= 0)
				m_authDigestMd5 = true;
			if (line->IndexOf("LOGIN", 0) >= 0)
				m_authLogin = true;
			if (line->IndexOf("PLAIN", 0) >= 0)
				m_authPlain = true;
		}

		if (line->StartsWith("STARTTLS", 0))
			m_authenticated = true;

		if (isLast) {
			if (line)
				delete line;
			return 0;
		}
		if (line)
			delete line;
	}
}

int SmtpProtocol::SendStartTls()
{
	if (!m_socket)
		return (int)0x80106A10;

	m_isPlainMode = true;
	StringBase *response = SendSmtpCommand("STARTTLS");
	if (!response) {
		m_isPlainMode = false;
		return m_lastError;
	}

	m_isPlainMode = false;
	int code = IbisInteger::ParseInt(response->GetString(), 3);
	if (code == 0) {
		m_lastError = (int)0x80106A11;
		delete response;
		return (int)0x80106A11;
	}

	if (code < 200 || code >= 400) {
		SetServerMessage(NULL, NULL, response);
		m_lastError = (int)0x80106A11;
		delete response;
		return (int)0x80106A11;
	}

	delete response;
	return 0;
}

int SmtpProtocol::AuthLoginWithCredentials(int *outAuthResult)
{
	int userLen = m_user->GetLength();
	int bufLen = userLen * 2 + m_password->GetLength() + 2;
	char buf[bufLen];
	email_memset(buf, 0, bufLen);
	email_memcpy(buf, m_user->GetString(), userLen);
	email_memcpy(buf + userLen + 1, m_user->GetString(), userLen);
	email_memcpy(buf + userLen * 2 + 2, m_password->GetString(), m_password->GetLength());

	StringBase *encoded = Base64Encoder::EncodeToString(buf, bufLen);
	StringBase *cmd = new StringBase("AUTH LOGIN ", -1);
	cmd->Append(encoded->GetString(), -1);
	StringBase *response = SendSmtpCommand(cmd->GetString());
	if (!response) {
		int err = m_lastError;
		if (encoded)
			delete encoded;
		if (cmd)
			delete cmd;
		return err;
	}

	if (response->GetLength() < 3) {
		m_lastError = (int)0x80106A13;
		if (encoded)
			delete encoded;
		if (cmd)
			delete cmd;
		delete response;
		return (int)0x80106A13;
	}

	int code = IbisInteger::ParseInt(response->GetString(), 3);
	if (code >= 200 && code < 300) {
		*outAuthResult = 9;
		if (encoded)
			delete encoded;
		if (cmd)
			delete cmd;
		delete response;
		return 0;
	}

	if (code >= 300 && code < 400) {
		StringBase *sub = response->Substring(4);
		StringBase *trimmed = sub->Trim();
		if (sub)
			delete sub;
		StringBase *decoded = Base64Decoder::DecodeToString(trimmed->GetString(), trimmed->GetLength());
		if (trimmed)
			delete trimmed;

		StringBase *passEnc = Base64Encoder::EncodeToString(m_password->GetString(), m_password->GetLength());
		if (cmd)
			delete cmd;
		cmd = passEnc;

		StringBase *passResp = SendSmtpCommand(cmd->GetString());
		delete response;
		response = passResp;
		if (!response) {
			int err = m_lastError;
			if (decoded)
				delete decoded;
			if (encoded)
				delete encoded;
			if (cmd)
				delete cmd;
			return err;
		}

		if (response->StartsWith("2", 0)) {
			*outAuthResult = 9;
			if (decoded)
				delete decoded;
			if (encoded)
				delete encoded;
			if (cmd)
				delete cmd;
			delete response;
			return 0;
		}

		if (response->StartsWith("535", 0)) {
			SetServerMessage(NULL, NULL, response);
			m_lastError = (int)0x80106A18;
			if (decoded)
				delete decoded;
			if (encoded)
				delete encoded;
			if (cmd)
				delete cmd;
			delete response;
			return (int)0x80106A18;
		}

		if (decoded)
			delete decoded;
	}

	if (code != 0)
		SetServerMessage(NULL, NULL, response);
	m_lastError = (int)0x80106A11;
	if (encoded)
		delete encoded;
	if (cmd)
		delete cmd;
	delete response;
	return (int)0x80106A11;
}

int SmtpProtocol::AuthLogin(int *outAuthResult)
{
	StringBase *response = NULL;
	const char *steps[3] = {
		"AUTH LOGIN",
		m_user->GetString(),
		m_password->GetString(),
	};
	bool encodeStep[3] = { false, true, true };

	for (int i = 0; i < 3; ++i) {
		if (encodeStep[i]) {
			StringBase *enc = Base64Encoder::EncodeToString(steps[i], (int)email_strlen(steps[i]));
			StringBase *resp = SendSmtpCommand(enc->GetString());
			if (response)
				delete response;
			response = resp;
			if (enc)
				delete enc;
		} else {
			StringBase *resp = SendSmtpCommand(steps[i]);
			if (response)
				delete response;
			response = resp;
		}

		if (!response)
			return m_lastError;

		if (response->GetLength() < 3) {
			m_lastError = (int)0x80106A13;
			delete response;
			return (int)0x80106A13;
		}

		if (response->StartsWith("535", 0)) {
			SetServerMessage(NULL, NULL, response);
			m_lastError = (int)0x80106A18;
			delete response;
			return (int)0x80106A18;
		}

		int code = IbisInteger::ParseInt(response->GetString(), 3);
		if (code == 0) {
			m_lastError = (int)0x80106A11;
			delete response;
			return (int)0x80106A11;
		}
		if (code < 200 || code >= 400) {
			SetServerMessage(NULL, NULL, response);
			m_lastError = (int)0x80106A11;
			delete response;
			return (int)0x80106A11;
		}
	}

	*outAuthResult = 9;
	delete response;
	return 0;
}

int SmtpProtocol::SendAuthChallenge(const char *mechanism, StringBase *outChallenge)
{
	StringBase *cmd = new StringBase("AUTH ", -1);
	cmd->Append(mechanism, -1);
	StringBase *response = SendSmtpCommand(cmd->GetString());
	if (!response) {
		int err = m_lastError;
		if (cmd)
			delete cmd;
		return err;
	}

	if (!response->StartsWith("3", 0)) {
		SetServerMessage(NULL, NULL, response);
		m_lastError = (int)0x80106A11;
		if (cmd)
			delete cmd;
		delete response;
		return (int)0x80106A11;
	}

	StringBase *sub = response->Substring(3);
	delete response;
	StringBase *trimmed = sub->Trim();
	if (sub)
		delete sub;

	StringBase *decoded = Base64Decoder::DecodeToString(trimmed->GetString(), trimmed->GetLength());
	if (!decoded) {
		if (cmd)
			delete cmd;
		if (trimmed)
			delete trimmed;
		return (int)0x80106A04;
	}

	outChallenge->Clear();
	outChallenge->Append(decoded->GetString(), decoded->GetLength());
	delete decoded;
	if (cmd)
		delete cmd;
	if (trimmed)
		delete trimmed;
	return 0;
}

int SmtpProtocol::AuthDigestMd5(int *outAuthResult)
{
	IbisAutoPtr<StringBase> challenge(new StringBase());
	int ret = SendAuthChallenge("DIGEST-MD5", challenge);
	if (ret < 0)
		return ret;

	*outAuthResult = 1;
	IbisAutoPtr<StringBase> realm(new StringBase());
	IbisAutoPtr<StringBase> nonce(new StringBase());
	IbisAutoPtr<StringBase> algorithm(new StringBase());
	IbisAutoPtr<StringBase> qop(new StringBase());
	IbisAutoPtr<StringBase> charset(new StringBase());

	ret = ParseDigestChallenge(challenge, realm, nonce, algorithm, qop, charset);
	if (ret < 0)
		return ret;

	SceSfmt19937Context sfmtCtx;
	sceSfmt19937InitGenRand(&sfmtCtx, (SceUInt32)IbisSystem::CurrentTimeMillis());
	IbisAutoPtr<StringBase> randHex(IbisInteger::ToHexString((int)sceSfmt19937GenRand32(&sfmtCtx)));
	while (randHex->GetLength() < 8)
		randHex->Insert(0, "0", -1);

	IbisAutoPtr<StringBase> nc(new StringBase("00000001", -1));
	IbisAutoPtr<StringBase> digestUri(new StringBase("smtp/", -1));
	digestUri->Append(m_host);

	IbisAutoPtr<StringBase> cnonce(Base64Encoder::EncodeToString(randHex->GetString(), randHex->GetLength()));
	IbisAutoPtr<StringBase> ha1(new StringBase());
	ret = ComputeDigestHa1(algorithm, m_user, realm, m_password, nonce, cnonce, ha1);
	if (ret < 0)
		return ret;

	IbisAutoPtr<StringBase> entityHash(new StringBase("00000000000000000000000000000000", -1));
	IbisAutoPtr<StringBase> ha2(new StringBase());
	ret = ComputeDigestHa2("AUTHENTICATE", digestUri, qop, entityHash, ha2);
	if (ret < 0)
		return ret;

	IbisAutoPtr<StringBase> digestResp(new StringBase());
	ret = ComputeDigestResponse(ha1, ha2, nonce, nc, cnonce, qop, digestResp);
	if (ret != 0)
		return ret;

	IbisAutoPtr<StringBase> authStr(new StringBase());
	authStr->Append("charset=", -1);
	authStr->Append(charset);
	authStr->Append(",username=\"", -1);
	authStr->Append(m_user);
	authStr->Append("\",realm=\"", -1);
	authStr->Append(realm);
	authStr->Append("\",nonce=\"", -1);
	authStr->Append(nonce);
	authStr->Append("\",nc=", -1);
	authStr->Append(nc);
	authStr->Append(",cnonce=\"", -1);
	authStr->Append(cnonce);
	authStr->Append("\",digest-uri=\"", -1);
	authStr->Append(digestUri);
	authStr->Append("\",response=", -1);
	authStr->Append(digestResp);
	authStr->Append(",qop=", -1);
	authStr->Append(qop);

	IbisAutoPtr<StringBase> encodedAuth(Base64Encoder::EncodeToString(authStr->GetString(), authStr->GetLength()));
	IbisAutoPtr<StringBase> cmd(new StringBase());
	cmd->Append(encodedAuth);

	IbisAutoPtr<StringBase> response(SendSmtpCommand(cmd->GetString()));
	if (!response)
		return m_lastError;

	if (response->GetLength() < 3) {
		m_lastError = (int)0x80106A13;
		return (int)0x80106A13;
	}

	if (response->StartsWith("535", 0)) {
		SetServerMessage(NULL, NULL, response);
		m_lastError = (int)0x80106A18;
		return (int)0x80106A18;
	}

	int code = IbisInteger::ParseInt(response->GetString(), 3);
	if (code >= 200 && code < 300) {
		*outAuthResult = 9;
		return 0;
	}

	if (code == 0) {
		m_lastError = (int)0x80106A11;
		return (int)0x80106A11;
	}

	if (code < 200 || code >= 400) {
		SetServerMessage(NULL, NULL, response);
		m_lastError = (int)0x80106A11;
		return (int)0x80106A11;
	}

	response.Reset(response->Substring(3));
	response.Reset(response->Trim());
	challenge.Reset(Base64Decoder::DecodeToString(response->GetString(), response->GetLength()));
	if (!challenge)
		return (int)0x80106A04;

	challenge.Reset(challenge->Trim());
	if (challenge->IndexOf("rspauth", 0) < 0) {
		SetServerMessage(NULL, NULL, response);
		m_lastError = (int)0x80106A11;
		return (int)0x80106A11;
	}

	response.Reset(SendSmtpCommand(""));
	if (!response)
		return m_lastError;

	if (response->GetLength() < 3) {
		m_lastError = (int)0x80106A13;
		return (int)0x80106A13;
	}

	code = IbisInteger::ParseInt(response->GetString(), 3);
	if (code >= 200 && code < 300) {
		*outAuthResult = 9;
		return 0;
	}

	if (code != 0)
		SetServerMessage(NULL, NULL, response);
	m_lastError = (int)0x80106A11;
	return (int)0x80106A11;
}

int SmtpProtocol::AuthCramMd5(int *outAuthResult)
{
	StringBase *challenge = new StringBase();
	int ret = SendAuthChallenge("CRAM-MD5", challenge);
	if (ret < 0) {
		if (challenge)
			delete challenge;
		return ret;
	}

	*outAuthResult = 1;
	StringBase *digest = ComputeCramMd5(challenge);
	if (!digest) {
		if (challenge)
			delete challenge;
		return (int)0x80106A04;
	}

	StringBase *cred = new StringBase();
	cred->Append(m_user->GetString(), -1);
	cred->Append(" ", -1);
	cred->Append(digest->GetString(), -1);

	StringBase *encoded = Base64Encoder::EncodeToString(cred->GetString(), cred->GetLength());
	StringBase *response = SendSmtpCommand(encoded->GetString());
	if (!response) {
		int err = m_lastError;
		if (encoded)
			delete encoded;
		if (cred)
			delete cred;
		delete digest;
		if (challenge)
			delete challenge;
		return err;
	}

	if (response->GetLength() < 3) {
		m_lastError = (int)0x80106A13;
		delete response;
		if (encoded)
			delete encoded;
		if (cred)
			delete cred;
		delete digest;
		if (challenge)
			delete challenge;
		return (int)0x80106A13;
	}

	if (response->StartsWith("535", 0)) {
		SetServerMessage(NULL, NULL, response);
		m_lastError = (int)0x80106A18;
		delete response;
		if (encoded)
			delete encoded;
		if (cred)
			delete cred;
		delete digest;
		if (challenge)
			delete challenge;
		return (int)0x80106A18;
	}

	int code = IbisInteger::ParseInt(response->GetString(), 3);
	if (code == 0) {
		m_lastError = (int)0x80106A11;
		delete response;
		if (encoded)
			delete encoded;
		if (cred)
			delete cred;
		delete digest;
		if (challenge)
			delete challenge;
		return (int)0x80106A11;
	}

	if (code >= 200 && code < 400) {
		*outAuthResult = 9;
		delete response;
		if (encoded)
			delete encoded;
		if (cred)
			delete cred;
		delete digest;
		if (challenge)
			delete challenge;
		return 0;
	}

	SetServerMessage(NULL, NULL, response);
	m_lastError = (int)0x80106A11;
	delete response;
	if (encoded)
		delete encoded;
	if (cred)
		delete cred;
	delete digest;
	if (challenge)
		delete challenge;
	return (int)0x80106A11;
}

int SmtpProtocol::AuthPlain(int *outAuthResult)
{
	int bufLen = m_password->GetLength() + m_user->GetLength() * 2 + 2;
	if (bufLen > 1026)
		return (int)0x80106A01;

	char buf[1027];
	email_memset(buf, 0, sizeof(buf));
	email_memcpy(buf, m_user->GetString(), m_user->GetLength());
	email_memcpy(buf + m_user->GetLength() + 1, m_user->GetString(), m_user->GetLength());
	email_memcpy(buf + m_user->GetLength() * 2 + 2, m_password->GetString(), m_password->GetLength());

	StringBase *encoded = Base64Encoder::EncodeToString(buf, bufLen);
	StringBase *cmd = new StringBase("AUTH PLAIN ", -1);
	cmd->Append(encoded->GetString(), -1);
	StringBase *response = SendSmtpCommand(cmd->GetString());
	if (!response) {
		int err = m_lastError;
		if (encoded)
			delete encoded;
		if (cmd)
			delete cmd;
		return err;
	}

	if (response->GetLength() < 3) {
		m_lastError = (int)0x80106A13;
		if (encoded)
			delete encoded;
		if (cmd)
			delete cmd;
		delete response;
		return (int)0x80106A13;
	}

	int code = IbisInteger::ParseInt(response->GetString(), 3);
	if (code >= 200 && code < 300) {
		*outAuthResult = 9;
		if (encoded)
			delete encoded;
		if (cmd)
			delete cmd;
		delete response;
		return 0;
	}

	if (code >= 300 && code < 400) {
		StringBase *sub = response->Substring(4);
		StringBase *trimmed = sub->Trim();
		if (sub)
			delete sub;
		StringBase *decoded = Base64Decoder::DecodeToString(trimmed->GetString(), trimmed->GetLength());
		if (trimmed)
			delete trimmed;

		StringBase *passEnc = Base64Encoder::EncodeToString(m_password->GetString(), m_password->GetLength());
		if (cmd)
			delete cmd;
		cmd = passEnc;

		StringBase *passResp = SendSmtpCommand(cmd->GetString());
		delete response;
		response = passResp;
		if (!response) {
			int err = m_lastError;
			if (decoded)
				delete decoded;
			if (encoded)
				delete encoded;
			if (cmd)
				delete cmd;
			return err;
		}

		if (response->StartsWith("2", 0)) {
			*outAuthResult = 9;
			if (decoded)
				delete decoded;
			if (encoded)
				delete encoded;
			if (cmd)
				delete cmd;
			delete response;
			return 0;
		}

		if (decoded)
			delete decoded;
	}

	if (code != 0)
		SetServerMessage(NULL, NULL, response);
	m_lastError = (int)0x80106A11;
	if (encoded)
		delete encoded;
	if (cmd)
		delete cmd;
	delete response;
	return (int)0x80106A11;
}

int SmtpProtocol::Authenticate(int *outAuthResult)
{
	if (m_authType == 0) {
		int ret = SendHelo();
		if (ret >= 0)
			return 0;
		return ret;
	}

	int ret = CheckStartTlsCapability();
	if (ret < 0)
		return ret;

	if (m_authType == 1) {
		if (m_authPlain) {
			*outAuthResult = 0;
			ret = AuthPlain(outAuthResult);
			if (ret >= 0)
				return 0;
			return ret;
		}
	} else if (m_authType == 2) {
		if (m_authCramMd5) {
			*outAuthResult = 0;
			ret = AuthCramMd5(outAuthResult);
			if (ret >= 0)
				return 0;
			return ret;
		}
	} else if (m_authType == 3) {
		if (m_authDigestMd5) {
			*outAuthResult = 0;
			ret = AuthDigestMd5(outAuthResult);
			if (ret >= 0)
				return 0;
			return ret;
		}
	} else if (m_authType == 5) {
		if (m_authLogin) {
			*outAuthResult = 0;
			if (AuthLogin(outAuthResult) >= 0)
				return 0;
			*outAuthResult = 0;
			ret = AuthLoginWithCredentials(outAuthResult);
			if (ret >= 0)
				return 0;
			return ret;
		}
	}

	m_lastError = (int)0x80106A11;
	return (int)0x80106A11;
}

int SmtpProtocol::Quit()
{
	SendQuit("QUIT", -1);
	OnBeforeStartTls();
	Stop();
	return Join();
}

int SmtpProtocol::Noop(bool)
{
	return 0;
}

void SmtpProtocol::SendDotStuffed(IbisInputStream *stream)
{
	if (!stream)
		return;

	char buf[256];
	int readLen;
	int col = 0;

	while (true) {
		int start = 0;
		int i = 0;
		readLen = stream->Read(buf, 0, sizeof(buf));
		if (readLen <= 0)
			break;

		do {
			char ch = buf[i];
			if (col == 0 && ch == '.') {
				if (i > start)
					SendCommand(buf + start, false, i - start, false);
				if (i <= 0) {
					SendCommand("..", false, 2, false);
					start = i + 1;
				} else {
					buf[i - 1] = '.';
					start = i - 1;
				}
				col = 1;
			} else if (ch == '\r' || ch == '\n') {
				col = 0;
			} else {
				++col;
			}
			++i;
		} while (i < readLen);

		if (i > start && readLen > start && i <= readLen)
			SendCommand(buf + start, false, i - start, false);
	}
}

int SmtpProtocol::SendMail(const char *from, IbisVector *toList, IbisVector *ccList, IbisVector *bccList,
			   const char *header, IbisVector *parts, StringBase *outBoundary)
{
	IbisAutoPtr<StringBase> cmd;
	IbisAutoPtr<StringBase> response;

	if (!from || !toList || !header || !parts)
		return 1;

	IbisScopedLock lock(g_env.m_receiveProtocolMutex);

	cmd.Reset(new StringBase("MAIL FROM: ", -1));
	cmd->Append(from, -1);
	response.Reset(SendSmtpCommand(cmd->GetString()));
	if (!response)
		return m_lastError;
	if (response->GetLength() < 3) {
		m_lastError = (int)0x80106A13;
		return (int)0x80106A13;
	}
	int code = IbisInteger::ParseInt(response->GetString(), 3);
	if (code == 0) {
		m_lastError = (int)0x80106A11;
		return (int)0x80106A11;
	}
	if (code < 200 || code >= 300) {
		SetServerMessage(NULL, NULL, response);
		m_lastError = (int)0x80106A11;
		return (int)0x80106A11;
	}

	for (int i = 0; i < toList->GetCount(); ++i) {
		cmd.Reset(new StringBase("RCPT TO: ", -1));
		StringBase *addr = (StringBase *)toList->GetAt(i);
		cmd->Append(addr->GetString(), -1);
		response.Reset(SendSmtpCommand(cmd->GetString()));
		if (!response)
			return m_lastError;
		if (response->GetLength() < 3) {
			m_lastError = (int)0x80106A13;
			return (int)0x80106A13;
		}
		code = IbisInteger::ParseInt(response->GetString(), 3);
		if (code == 0) {
			m_lastError = (int)0x80106A11;
			return (int)0x80106A11;
		}
		if (code < 200 || code >= 300) {
			SetServerMessage(NULL, NULL, response);
			m_lastError = (int)0x80106A11;
			return (int)0x80106A11;
		}
	}

	if (ccList) {
		for (int i = 0; i < ccList->GetCount(); ++i) {
			cmd.Reset(new StringBase("RCPT TO: ", -1));
			StringBase *addr = (StringBase *)ccList->GetAt(i);
			cmd->Append(addr->GetString(), -1);
			response.Reset(SendSmtpCommand(cmd->GetString()));
			if (!response)
				return m_lastError;
			if (response->GetLength() < 3) {
				m_lastError = (int)0x80106A13;
				return (int)0x80106A13;
			}
			code = IbisInteger::ParseInt(response->GetString(), 3);
			if (code == 0) {
				m_lastError = (int)0x80106A11;
				return (int)0x80106A11;
			}
			if (code < 200 || code >= 300) {
				SetServerMessage(NULL, NULL, response);
				m_lastError = (int)0x80106A11;
				return (int)0x80106A11;
			}
		}
	}

	if (bccList) {
		for (int i = 0; i < bccList->GetCount(); ++i) {
			cmd.Reset(new StringBase("RCPT TO: ", -1));
			StringBase *addr = (StringBase *)bccList->GetAt(i);
			cmd->Append(addr->GetString(), -1);
			response.Reset(SendSmtpCommand(cmd->GetString()));
			if (!response)
				return m_lastError;
			if (response->GetLength() < 3) {
				m_lastError = (int)0x80106A13;
				return (int)0x80106A13;
			}
			code = IbisInteger::ParseInt(response->GetString(), 3);
			if (code == 0) {
				m_lastError = (int)0x80106A11;
				return (int)0x80106A11;
			}
			if (code < 200 || code >= 300) {
				SetServerMessage(NULL, NULL, response);
				m_lastError = (int)0x80106A11;
				return (int)0x80106A11;
			}
		}
	}

	response.Reset(SendSmtpCommand("DATA"));
	if (!response)
		return m_lastError;
	if (response->GetLength() < 3) {
		m_lastError = (int)0x80106A13;
		return (int)0x80106A13;
	}
	code = IbisInteger::ParseInt(response->GetString(), 3);
	if (code == 0) {
		m_lastError = (int)0x80106A11;
		return (int)0x80106A11;
	}
	if (code < 200 || code >= 400) {
		SetServerMessage(NULL, NULL, response);
		m_lastError = (int)0x80106A11;
		return (int)0x80106A11;
	}

	ByteArrayInputStream *headerStream = new ByteArrayInputStream(header, 0, (int)email_strlen(header), false);
	char headerBuf[256];
	while (true) {
		int readLen = headerStream->Read(headerBuf, 0, sizeof(headerBuf));
		if (readLen <= 0)
			break;
		SendCommand(headerBuf, false, readLen, false);
	}
	headerStream->Close();
	if (headerStream)
		delete headerStream;

	StringBase *boundary = new StringBase("", -1);
	for (int i = 0; i < parts->GetCount(); ++i) {
		SmtpPart *part = (SmtpPart *)parts->GetAt(i);
		StringBase *partHeader = new StringBase(part->header ? part->header->GetString() : NULL, -1);

		if (parts->GetCount() > 1 && i == 0) {
			IbisDate *date = new IbisDate();
			IbisMessageDigest *md5 = IbisMessageDigest::GetInstance("MD5");
			if (!md5) {
				if (date)
					delete date;
				if (partHeader)
					delete partHeader;
				if (boundary)
					delete boundary;
				return (int)0x80106A04;
			}

			StringBase *utcStr = date->ToUtcString();
			md5->Update(utcStr);
			int digestLen = md5->GetDigestLength();
			char digestBuf[digestLen];
			int digestErr = md5->Digest(digestBuf, 0, digestLen);
			if (digestErr != 0) {
				if (utcStr)
					delete utcStr;
				delete md5;
				if (date)
					delete date;
				if (partHeader)
					delete partHeader;
				if (boundary)
					delete boundary;
				return digestErr;
			}

			StringBase *encodedDigest = Base64Encoder::EncodeToString(digestBuf, digestLen);
			boundary->Append("------------", -1);
			boundary->Append(encodedDigest->GetString(), -1);
			StringBase *boundaryCopy = new StringBase(boundary->GetString(), -1);
			outBoundary->Append(boundaryCopy);

			StringBase *ctHeader = new StringBase("Content-Type: multipart/mixed;", -1);
			ctHeader->Append("boundary=\"", -1);
			ctHeader->Append(boundary->GetString(), -1);
			ctHeader->Append("\"\r\n", -1);
			ctHeader->Append("\r\n", -1);
			SendCommand(ctHeader->GetString(), false, (int)email_strlen(ctHeader->GetString()), false);

			if (ctHeader)
				delete ctHeader;
			if (boundaryCopy)
				delete boundaryCopy;
			if (encodedDigest)
				delete encodedDigest;
			if (utcStr)
				delete utcStr;
			delete md5;
			if (date)
				delete date;
		}

		if (parts->GetCount() > 1) {
			StringBase *sep = new StringBase("\r\n--", -1);
			sep->Append(boundary->GetString(), -1);
			sep->Append("\r\n", -1);
			SendCommand(sep->GetString(), false, (int)email_strlen(sep->GetString()), false);
			if (sep)
				delete sep;
		}

		ByteArrayInputStream *partHeaderStream = new ByteArrayInputStream(
			partHeader->GetString(), 0, (int)email_strlen(partHeader->GetString()), false);
		char partHeaderBuf[256];
		while (true) {
			int readLen = partHeaderStream->Read(partHeaderBuf, 0, sizeof(partHeaderBuf));
			if (readLen <= 0)
				break;
			SendCommand(partHeaderBuf, false, readLen, false);
		}
		partHeaderStream->Close();

		StringBase *contentType = new StringBase(part->contentType ? part->contentType->GetString() : NULL, -1);
		StringBase *charset = new StringBase(part->charset ? part->charset->GetString() : NULL, -1);
		StringBase *charsetUpper = charset->ToUpperCase();

		if ((part->partType <= 1 && charsetUpper->Equals("UTF-8", -1)) || part->partType >= 2) {
			StringBase *filePath = new StringBase(part->filePath ? part->filePath->GetString() : NULL, -1);
			IbisFile *file = new IbisFile(filePath->GetString(), false);
			if (!file->Exists() || file->IsDirectory()) {
				if (file)
					delete file;
				if (filePath)
					delete filePath;
				if (charsetUpper)
					delete charsetUpper;
				if (charset)
					delete charset;
				if (contentType)
					delete contentType;
				if (partHeaderStream)
					delete partHeaderStream;
				if (partHeader)
					delete partHeader;
				if (boundary)
					delete boundary;
				return 2;
			}

			BufferedInputStream *bufStream = new BufferedInputStream(new FileInputStream(file, false), 0, true);
			Base64Encoder *encoder = new Base64Encoder(bufStream);
			Base64EncodeInputStream *encStream = encoder->GetInputStream();
			char encBuf[256];
			while (true) {
				int readLen = encStream->ReadEncoded(encBuf, 0, sizeof(encBuf), true);
				if (readLen <= 0)
					break;
				while (SendCommand(encBuf, false, readLen, false) == (int)0x80410123)
					;
			}
			encStream->Close();
			if (encStream)
				delete encStream;
			if (encoder)
				delete encoder;
			if (bufStream)
				delete bufStream;
			if (file)
				delete file;
			if (filePath)
				delete filePath;
		} else {
			StringBase *filePath = new StringBase(part->filePath ? part->filePath->GetString() : NULL, -1);
			IbisFile *file = new IbisFile(filePath->GetString(), false);
			if (!file->Exists() || file->IsDirectory()) {
				if (file)
					delete file;
				if (filePath)
					delete filePath;
				if (charsetUpper)
					delete charsetUpper;
				if (charset)
					delete charset;
				if (contentType)
					delete contentType;
				if (partHeaderStream)
					delete partHeaderStream;
				if (partHeader)
					delete partHeader;
				if (boundary)
					delete boundary;
				return 2;
			}

			BufferedInputStream *bufStream = new BufferedInputStream(new FileInputStream(file, false), 0, true);
			SendDotStuffed(bufStream);
			bufStream->Close();
			if (bufStream)
				delete bufStream;
			if (file)
				delete file;
			if (filePath)
				delete filePath;
		}

		if (charsetUpper)
			delete charsetUpper;
		if (charset)
			delete charset;
		if (contentType)
			delete contentType;
		if (partHeaderStream)
			delete partHeaderStream;
		if (partHeader)
			delete partHeader;
	}

	if (parts->GetCount() > 1) {
		StringBase *endBoundary = new StringBase("", -1);
		endBoundary->Append("\r\n--", -1);
		endBoundary->Append(boundary->GetString(), -1);
		endBoundary->Append("--", -1);
		SendCommand(endBoundary->GetString(), false, (int)email_strlen(endBoundary->GetString()), false);
		if (endBoundary)
			delete endBoundary;
	}

	StringBase *endData = new StringBase("\r\n.", -1);
	response.Reset(SendSmtpCommand(endData->GetString()));
	if (!response) {
		int err = m_lastError;
		if (endData)
			delete endData;
		if (boundary)
			delete boundary;
		return err;
	}

	if (response->GetLength() < 3) {
		m_lastError = (int)0x80106A13;
		if (endData)
			delete endData;
		if (boundary)
			delete boundary;
		return (int)0x80106A13;
	}

	int lastCrLf = response->LastIndexOf("\r\n", -1);
	if (lastCrLf >= 0) {
		StringBase *lastLine = response->Substring(lastCrLf + 2);
		if (!lastLine) {
			m_lastError = (int)0x80106A04;
			if (endData)
				delete endData;
			if (boundary)
				delete boundary;
			return (int)0x80106A04;
		}
		code = IbisInteger::ParseInt(lastLine->GetString(), 3);
		delete lastLine;
	} else {
		code = IbisInteger::ParseInt(response->GetString(), 3);
	}

	if (code == 0) {
		m_lastError = (int)0x80106A11;
		if (endData)
			delete endData;
		if (boundary)
			delete boundary;
		return (int)0x80106A11;
	}

	if (code >= 200 && code < 300) {
		if (endData)
			delete endData;
		if (boundary)
			delete boundary;
		return 0;
	}

	SetServerMessage(NULL, NULL, response);
	m_lastError = (int)0x80106A11;
	if (endData)
		delete endData;
	if (boundary)
		delete boundary;
	return (int)0x80106A11;
}

void SmtpProtocol::OnBeforeStartTls()
{
	if (m_socket) {
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		m_socket->Abort();
		ResetResponseBuffer();
	}
}
