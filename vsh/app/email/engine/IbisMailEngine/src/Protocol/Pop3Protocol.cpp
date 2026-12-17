#include "Pop3Protocol.h"
#include "../IbisMailEngine/PRXMain.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Base64Decoder.h"
#include "../Utility/Base64Encoder.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/MessageDigest.h"
#include "../Utility/System.h"
extern "C" {
#include <libsfmt19937.h>
}

static const char *s_pop3ErrorTags[] = {
	"-ERR ",
	NULL,
};

Pop3Protocol::Pop3Protocol(const char *host, int port, const char *user, const char *password)
	: ProtocolBase(host, port, user, password)
{
	m_apopTimestamp = NULL;
}

Pop3Protocol::~Pop3Protocol()
{
	if (m_apopTimestamp) {
		delete m_apopTimestamp;
		m_apopTimestamp = NULL;
	}
}

StringBase *Pop3Protocol::SendPop3Command(const char *command, const char **endTags)
{
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return NULL;
	}

	if (command) {
		int err = SendLine(command, -1, false);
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

	StringBase *response = new StringBase();
	if (!response) {
		m_lastError = (int)0x80106A04;
		return NULL;
	}

	char lineBuf[1024];
	while (true) {
		int lineLen = WaitLine();
		if (lineLen == 0) {
			m_lastError = (int)0x80106A14;
			delete response;
			return NULL;
		}
		if (lineLen > 1024) {
			m_lastError = (int)0x80106A13;
			delete response;
			return NULL;
		}

		int readLen = ReadResponse(lineBuf, lineLen);
		if (readLen == 0) {
			m_lastError = (int)0x80106A13;
			delete response;
			return NULL;
		}

		StringBase *line = new StringBase(lineBuf, readLen);
		response->Append(line->GetString(), -1);

		for (const char **tag = endTags; *tag != NULL; ++tag) {
			if (line->StartsWith(*tag, 0)) {
				m_lastError = 0;
				if (line)
					delete line;
				return response;
			}
		}

		if (line)
			delete line;
	}
}

int Pop3Protocol::ReceiveGreeting()
{
	const char *tags[3] = { "+OK", "-ERR", NULL };
	StringBase *response = SendPop3Command(NULL, tags);
	if (!response)
		return m_lastError;

	if (!response->StartsWith("+OK", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, response);
		delete response;
		return (int)0x80106A11;
	}

	if (m_authType == 4) {
		int start = response->IndexOf("<", 0);
		if (start >= 0) {
			int end = response->IndexOf(">", start + 1);
			if (end >= 0) {
				StringBase *ts = response->Substring(start, end + 1);
				if (ts)
					m_apopTimestamp = ts;
			}
		}
	}

	delete response;
	return 0;
}

int Pop3Protocol::CheckStartTlsCapability()
{
	return 0;
}

int Pop3Protocol::SendStartTls()
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	const char *tags[3] = { "+OK", "-ERR", NULL };

	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return (int)0x80106A10;
	}

	StringBase *response = SendPop3Command("STLS", tags);
	if (!response)
		return m_lastError;

	if (!response->StartsWith("+OK", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, response);
		m_lastError = (int)0x80106A11;
		delete response;
		return (int)0x80106A11;
	}

	m_lastError = 0;
	delete response;
	return 0;
}

int Pop3Protocol::AuthUserPass()
{
	const char *tags[3] = { "+OK", "-ERR", NULL };
	StringBase *userCmd = new StringBase("USER ", -1);
	userCmd->Append(m_user->GetString(), -1);
	StringBase *userResp = SendPop3Command(userCmd->GetString(), tags);
	if (!userResp) {
		int err = m_lastError;
		if (userCmd)
			delete userCmd;
		return err;
	}

	if (!userResp->StartsWith("+OK", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, userResp);
		m_lastError = (int)0x80106A11;
		delete userResp;
		if (userCmd)
			delete userCmd;
		return (int)0x80106A11;
	}

	StringBase *passCmd = new StringBase("PASS ", -1);
	passCmd->Append(m_password->GetString(), -1);
	StringBase *passResp = SendPop3Command(passCmd->GetString(), tags);
	if (!passResp) {
		int err = m_lastError;
		if (passCmd)
			delete passCmd;
		delete userResp;
		if (userCmd)
			delete userCmd;
		return err;
	}

	if (!passResp->StartsWith("+OK", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, passResp);
		m_lastError = (int)0x80106A18;
		delete passResp;
		if (passCmd)
			delete passCmd;
		delete userResp;
		if (userCmd)
			delete userCmd;
		return (int)0x80106A18;
	}

	delete passResp;
	if (passCmd)
		delete passCmd;
	delete userResp;
	if (userCmd)
		delete userCmd;
	return 0;
}

int Pop3Protocol::AuthApop(int *outAuthResult)
{
	const char *tags[3] = { "+OK", "-ERR", NULL };
	IbisMessageDigest *md5 = IbisMessageDigest::GetInstance("MD5");

	if (!m_apopTimestamp) {
		m_apopTimestamp = new StringBase();
		if (!m_apopTimestamp)
			m_apopTimestamp = new StringBase();
	}
	md5->Update(m_apopTimestamp->GetString(), 0, m_apopTimestamp->GetLength());

	if (!m_password)
		m_password = new StringBase();
	md5->Update(m_password->GetString(), 0, m_password->GetLength());

	int digestLen = md5->GetDigestLength();
	char digestBuf[digestLen];
	int err = md5->Digest(digestBuf, 0, digestLen);
	if (err != 0) {
		m_lastError = err;
		if (md5)
			delete md5;
		return err;
	}

	int hexLen = digestLen * 2;
	char hexBuf[hexLen + 1];
	err = IbisMessageDigest::ToHexString((const unsigned char *)digestBuf, digestLen, hexBuf, 0, hexLen + 1);
	if (err != 0) {
		m_lastError = err;
		if (md5)
			delete md5;
		return err;
	}
	hexBuf[hexLen] = '\0';

	StringBase *cmd = new StringBase("APOP ", -1);
	cmd->Append(m_user->GetString(), -1);
	cmd->Append(" ", -1);
	cmd->Append(hexBuf, -1);

	StringBase *response = SendPop3Command(cmd->GetString(), tags);
	if (!response) {
		int lastErr = m_lastError;
		if (md5)
			delete md5;
		if (cmd)
			delete cmd;
		return lastErr;
	}

	if (!response->StartsWith("+OK", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, response);
		m_lastError = (int)0x80106A18;
		if (md5)
			delete md5;
		if (cmd)
			delete cmd;
		delete response;
		return (int)0x80106A18;
	}

	*outAuthResult = 9;
	if (md5)
		delete md5;
	if (cmd)
		delete cmd;
	delete response;
	return 0;
}

int Pop3Protocol::SendAuthChallenge(const char *mechanism, StringBase *outChallenge)
{
	const char *tags[3] = { "+", "-ERR", NULL };
	StringBase *cmd = new StringBase("AUTH ", -1);
	cmd->Append(mechanism, -1);
	StringBase *response = SendPop3Command(cmd->GetString(), tags);
	if (!response) {
		int err = m_lastError;
		if (cmd)
			delete cmd;
		return err;
	}

	if (!response->StartsWith("+ ", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, response);
		m_lastError = (int)0x80106A11;
		if (cmd)
			delete cmd;
		delete response;
		return (int)0x80106A11;
	}

	StringBase *sub = response->Substring(1);
	delete response;
	StringBase *trimmed = sub->Trim();
	if (sub)
		delete sub;

	StringBase *decoded = Base64Decoder::DecodeToString(trimmed->GetString(), trimmed->GetLength());
	if (!decoded) {
		m_lastError = (int)0x80106A04;
		if (cmd)
			delete cmd;
		if (trimmed)
			delete trimmed;
		return (int)0x80106A04;
	}

	outChallenge->Clear();
	outChallenge->Append(decoded->GetString(), decoded->GetLength());
	m_lastError = 0;
	delete decoded;
	if (cmd)
		delete cmd;
	if (trimmed)
		delete trimmed;
	return 0;
}

int Pop3Protocol::AuthDigestMd5(int *outAuthResult)
{
	IbisAutoPtr<StringBase> challenge(new StringBase());
	int ret = SendAuthChallenge("DIGEST-MD5", challenge);
	if (ret != 0) {
		m_lastError = ret;
		return ret;
	}

	*outAuthResult = 1;
	IbisAutoPtr<StringBase> realm(new StringBase());
	IbisAutoPtr<StringBase> nonce(new StringBase());
	IbisAutoPtr<StringBase> algorithm(new StringBase());
	IbisAutoPtr<StringBase> qop(new StringBase());
	IbisAutoPtr<StringBase> charset(new StringBase());

	ret = ParseDigestChallenge(challenge, realm, nonce, algorithm, qop, charset);
	if (ret != 0) {
		m_lastError = ret;
		return ret;
	}

	SceSfmt19937Context sfmtCtx;
	sceSfmt19937InitGenRand(&sfmtCtx, (SceUInt32)IbisSystem::CurrentTimeMillis());
	IbisAutoPtr<StringBase> randHex(IbisInteger::ToHexString((int)sceSfmt19937GenRand32(&sfmtCtx)));
	while (randHex->GetLength() < 8)
		randHex->Insert(0, "0", -1);

	IbisAutoPtr<StringBase> nc(new StringBase("00000001", -1));
	IbisAutoPtr<StringBase> digestUri(new StringBase("pop/", -1));
	digestUri->Append(m_host);

	IbisAutoPtr<StringBase> cnonce(Base64Encoder::EncodeToString(randHex->GetString(), randHex->GetLength()));
	IbisAutoPtr<StringBase> ha1(new StringBase());
	ret = ComputeDigestHa1(algorithm, m_user, realm, m_password, nonce, cnonce, ha1);
	if (ret != 0) {
		m_lastError = ret;
		return ret;
	}

	IbisAutoPtr<StringBase> entityHash(new StringBase("00000000000000000000000000000000", -1));
	IbisAutoPtr<StringBase> ha2(new StringBase());
	ret = ComputeDigestHa2("AUTHENTICATE", digestUri, qop, entityHash, ha2);
	if (ret != 0) {
		m_lastError = ret;
		return ret;
	}

	IbisAutoPtr<StringBase> digestResp(new StringBase());
	ret = ComputeDigestResponse(ha1, ha2, nonce, nc, cnonce, qop, digestResp);
	if (ret != 0) {
		m_lastError = ret;
		return ret;
	}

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
	const char *tags[3] = { "+", "-ERR", NULL };
	IbisAutoPtr<StringBase> cmd(new StringBase());
	cmd->Append(encodedAuth);

	IbisAutoPtr<StringBase> response(SendPop3Command(cmd->GetString(), tags));
	if (!response)
		return m_lastError;

	if (response->StartsWith("+OK", 0)) {
		*outAuthResult = 9;
		m_lastError = 0;
		return 0;
	}

	if (response->StartsWith("+", 0)) {
		response.Reset(response->Substring(1));
		response.Reset(response->Trim());
		challenge.Reset(Base64Decoder::DecodeToString(response->GetString(), response->GetLength()));
		if (!challenge) {
			m_lastError = (int)0x80106A04;
			return (int)0x80106A04;
		}
		challenge.Reset(challenge->Trim());
		if (challenge->IndexOf("rspauth", 0) >= 0) {
			response.Reset(SendPop3Command("", tags));
			if (!response)
				return m_lastError;
			if (response->StartsWith("+OK", 0)) {
				*outAuthResult = 9;
				m_lastError = 0;
				return 0;
			}
			if (response->StartsWith("-ERR", 0)) {
				SetServerMessage(NULL, s_pop3ErrorTags, response);
				m_lastError = (int)0x80106A18;
				return (int)0x80106A18;
			}
			SetServerMessage(NULL, s_pop3ErrorTags, response);
			m_lastError = (int)0x80106A11;
			return (int)0x80106A11;
		}
		SetServerMessage(NULL, s_pop3ErrorTags, response);
		m_lastError = (int)0x80106A11;
		return (int)0x80106A11;
	}

	if (response->StartsWith("-ERR", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, response);
		m_lastError = (int)0x80106A18;
		return (int)0x80106A18;
	}

	SetServerMessage(NULL, s_pop3ErrorTags, response);
	m_lastError = (int)0x80106A11;
	return (int)0x80106A11;
}

int Pop3Protocol::AuthCramMd5(int *outAuthResult)
{
	StringBase *challenge = new StringBase();
	int ret = SendAuthChallenge("CRAM-MD5", challenge);
	if (ret != 0) {
		m_lastError = ret;
		if (challenge)
			delete challenge;
		return ret;
	}

	*outAuthResult = 1;
	StringBase *digest = ComputeCramMd5(challenge);
	if (!digest) {
		m_lastError = (int)0x80106A04;
		if (challenge)
			delete challenge;
		return (int)0x80106A04;
	}

	StringBase *cred = new StringBase();
	cred->Append(m_user->GetString(), -1);
	cred->Append(" ", -1);
	cred->Append(digest->GetString(), -1);

	const char *tags[3] = { "+OK", "-ERR", NULL };
	StringBase *encoded = Base64Encoder::EncodeToString(cred->GetString(), cred->GetLength());
	StringBase *response = SendPop3Command(encoded->GetString(), tags);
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

	if (!response->StartsWith("+OK", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, response);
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

int Pop3Protocol::Authenticate(int *outAuthResult)
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	int ret = (int)0x80106A03;
	switch (m_authType) {
	case 6:
		ret = AuthUserPass();
		break;
	case 4:
		ret = AuthApop(outAuthResult);
		break;
	case 3:
		ret = AuthDigestMd5(outAuthResult);
		break;
	case 2:
		ret = AuthCramMd5(outAuthResult);
		break;
	default:
		break;
	}
	return ret;
}

int Pop3Protocol::Quit()
{
	SendQuit("QUIT", -1);
	OnBeforeStartTls();
	Stop();
	return Join();
}

void Pop3Protocol::OnBeforeStartTls()
{
	if (m_socket) {
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		m_socket->Abort();
		ResetResponseBuffer();
	}
}

int Pop3Protocol::Noop(bool waitResponse)
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	const char *tags[3] = { "+OK", "-ERR", NULL };

	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return (int)0x80106A10;
	}

	if (!waitResponse) {
		int err = SendLine("NOOP", -1, false);
		if (err != 0) {
			m_lastError = err;
			return err;
		}
	} else {
		StringBase *response = SendPop3Command("NOOP", tags);
		if (!response)
			return m_lastError;
		delete response;
	}

	m_lastError = 0;
	return 0;
}

int Pop3Protocol::Stat(Pop3Stat *outStat, bool useLock)
{
	IbisScopedLock lock(NULL);
	if (useLock)
		lock = IbisScopedLock(g_env.m_receiveProtocolMutex);

	const char *tags[3] = { "+OK", "-ERR", NULL };
	if (!outStat) {
		m_lastError = (int)0x80106A03;
		return (int)0x80106A03;
	}
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return (int)0x80106A10;
	}

	StringBase *response = SendPop3Command("STAT", tags);
	if (!response)
		return m_lastError;

	if (!response->StartsWith("+OK", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, response);
		m_lastError = (int)0x80106A11;
		delete response;
		return (int)0x80106A11;
	}

	IbisVector *parts = response->Split(" ");
	if (parts->GetCount() < 3) {
		m_lastError = (int)0x80106A13;
		if (parts)
			delete parts;
		delete response;
		return (int)0x80106A13;
	}

	StringBase *countStr = (StringBase *)parts->GetAt(1);
	outStat->messageCount = IbisInteger::ParseInt(countStr->GetString(), -1);
	StringBase *sizeStr = (StringBase *)parts->GetAt(2);
	outStat->totalSize = IbisLong::ParseLong(sizeStr->GetString(), -1);

	m_lastError = 0;
	if (parts)
		delete parts;
	delete response;
	return 0;
}

int Pop3Protocol::Uidl(Pop3UidlInputStream **outStream)
{
	if (!outStream) {
		m_lastError = (int)0x80106A03;
		return (int)0x80106A03;
	}
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return (int)0x80106A10;
	}

	int ret = SendLine("UIDL", -1, false);
	if (ret < 0) {
		m_lastError = ret;
		return ret;
	}

	ret = WaitResponse();
	if (ret < 0) {
		m_lastError = ret;
		return ret;
	}

	*outStream = new Pop3UidlInputStream(this, true);
	m_lastError = 0;
	return 0;
}

int Pop3Protocol::Uidl(int msgNum, Pop3UidlInputStream **outStream)
{
	if (!outStream || msgNum <= 0) {
		m_lastError = (int)0x80106A03;
		return (int)0x80106A03;
	}
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return (int)0x80106A10;
	}

	StringBase *cmd = new StringBase("UIDL ", -1);
	StringBase *numStr = StringBase::ValueOf(msgNum);
	cmd->Append(numStr);

	int ret = SendLine(cmd->GetString(), -1, false);
	if (ret < 0) {
		m_lastError = ret;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return ret;
	}

	ret = WaitResponse();
	if (ret < 0) {
		m_lastError = ret;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return ret;
	}

	*outStream = new Pop3UidlInputStream(this, false);
	m_lastError = 0;
	if (numStr)
		delete numStr;
	if (cmd)
		delete cmd;
	return 0;
}

int Pop3Protocol::Top(int msgNum, int lines, IbisOutputStream *outStream, bool useLock)
{
	IbisScopedLock lock(NULL);
	if (useLock)
		lock = IbisScopedLock(g_env.m_receiveProtocolMutex);

	const char endMarker[5] = { '\r', '\n', '.', '\r', '\n' };
	if (!outStream) {
		outStream->Close();
		m_lastError = (int)0x80106A03;
		return (int)0x80106A03;
	}
	if (!m_socket) {
		outStream->Close();
		m_lastError = (int)0x80106A10;
		return (int)0x80106A10;
	}

	StringBase *cmd = new StringBase();
	StringBase *numStr = StringBase::ValueOf(msgNum);
	StringBase *linesStr = StringBase::ValueOf(lines);
	cmd->Append("TOP ", -1);
	cmd->Append(numStr->GetString(), -1);
	cmd->Append(" ", -1);
	cmd->Append(linesStr->GetString(), -1);

	int ret = SendLine(cmd->GetString(), -1, false);
	if (ret < 0) {
		outStream->Close();
		m_lastError = ret;
		if (linesStr)
			delete linesStr;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return ret;
	}

	ret = WaitResponse();
	if (ret < 0) {
		outStream->Close();
		m_lastError = ret;
		if (linesStr)
			delete linesStr;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return ret;
	}

	int lineLen = WaitLine();
	if (lineLen == 0) {
		outStream->Close();
		m_lastError = (int)0x80106A14;
		if (linesStr)
			delete linesStr;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return (int)0x80106A14;
	}
	if (lineLen > 1024) {
		outStream->Close();
		m_lastError = (int)0x80106A13;
		if (linesStr)
			delete linesStr;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return (int)0x80106A13;
	}

	char statusBuf[1024];
	int statusLen = ReadResponse(statusBuf, lineLen);
	if (statusLen == 0) {
		outStream->Close();
		m_lastError = (int)0x80106A13;
		if (linesStr)
			delete linesStr;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return (int)0x80106A13;
	}

	StringBase *statusLine = new StringBase(statusBuf, statusLen);
	if (statusLine->StartsWith("-ERR", 0)) {
		outStream->Close();
		SetServerMessage(NULL, s_pop3ErrorTags, statusLine);
		m_lastError = (int)0x80106A11;
		if (statusLine)
			delete statusLine;
		if (linesStr)
			delete linesStr;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return (int)0x80106A11;
	}

	char tailBuf[8];
	char readBuf[260];
	int buffered = 0;

	while (true) {
		while (true) {
			int avail = WaitAvailable();
			if (avail == 0) {
				outStream->Close();
				m_lastError = (int)0x80106A14;
				if (statusLine)
					delete statusLine;
				if (linesStr)
					delete linesStr;
				if (numStr)
					delete numStr;
				if (cmd)
					delete cmd;
				return (int)0x80106A14;
			}
			int toRead = avail;
			if (toRead > 251)
				toRead = 251;
			if (buffered > 0)
				email_memcpy(readBuf, tailBuf, (SceSize)buffered);
			int got = ReadResponse(readBuf + buffered, toRead);
			if (got == 0) {
				outStream->Close();
				m_lastError = (int)0x80106A14;
				if (statusLine)
					delete statusLine;
				if (linesStr)
					delete linesStr;
				if (numStr)
					delete numStr;
				if (cmd)
					delete cmd;
				return (int)0x80106A14;
			}
			buffered += got;
			if (buffered >= 5)
				break;
			email_memcpy(tailBuf + buffered - got, readBuf, (SceSize)got);
		}

		if (email_memcmp(endMarker, readBuf + buffered - 5, 5) == 0) {
			int written = 0;
			while (written < buffered - 5) {
				int w = outStream->Write(readBuf, written, buffered - 5 - written);
				if (w < 0) {
					if (statusLine)
						delete statusLine;
					if (linesStr)
						delete linesStr;
					if (numStr)
						delete numStr;
					if (cmd)
						delete cmd;
					return w;
				}
				written += w;
			}
			outStream->Close();
			m_lastError = 0;
			if (statusLine)
				delete statusLine;
			if (linesStr)
				delete linesStr;
			if (numStr)
				delete numStr;
			if (cmd)
				delete cmd;
			return 0;
		}

		int written = 0;
		while (written < buffered - 5) {
			int w = outStream->Write(readBuf, written, buffered - 5 - written);
			if (w < 0) {
				if (statusLine)
					delete statusLine;
				if (linesStr)
					delete linesStr;
				if (numStr)
					delete numStr;
				if (cmd)
					delete cmd;
				return w;
			}
			written += w;
		}
		email_memcpy(tailBuf, readBuf + buffered - 5, 5);
		buffered = 5;
	}
}

int Pop3Protocol::Retr(int msgNum, ProtocolInputStream **outStream)
{
	if (!outStream) {
		m_lastError = (int)0x80106A03;
		return (int)0x80106A03;
	}
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return (int)0x80106A10;
	}

	StringBase *cmd = new StringBase();
	StringBase *numStr = StringBase::ValueOf(msgNum);
	cmd->Append("RETR ", -1);
	cmd->Append(numStr->GetString(), -1);

	int ret = SendLine(cmd->GetString(), -1, false);
	if (ret < 0) {
		m_lastError = ret;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return ret;
	}

	ret = WaitResponse();
	if (ret < 0) {
		m_lastError = ret;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return ret;
	}

	int lineLen = WaitLine();
	if (lineLen == 0) {
		m_lastError = (int)0x80106A14;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return (int)0x80106A14;
	}
	if (lineLen > 1024) {
		m_lastError = (int)0x80106A13;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return (int)0x80106A13;
	}

	char statusBuf[1024];
	int statusLen = ReadResponse(statusBuf, lineLen);
	if (statusLen == 0) {
		m_lastError = (int)0x80106A13;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return (int)0x80106A13;
	}

	StringBase *statusLine = new StringBase(statusBuf, statusLen);
	if (statusLine->StartsWith("-ERR", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, statusLine);
		if (statusLine)
			delete statusLine;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return (int)0x80106A11;
	}

	*outStream = new ProtocolInputStream(this);
	m_lastError = 0;
	if (statusLine)
		delete statusLine;
	if (numStr)
		delete numStr;
	if (cmd)
		delete cmd;
	return 0;
}

int Pop3Protocol::Dele(int msgNum, bool useLock)
{
	IbisScopedLock lock(NULL);
	if (useLock)
		lock = IbisScopedLock(g_env.m_receiveProtocolMutex);

	const char *tags[3] = { "+OK", "-ERR", NULL };
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return (int)0x80106A10;
	}

	StringBase *cmd = new StringBase();
	StringBase *numStr = StringBase::ValueOf(msgNum);
	cmd->Append("DELE ", -1);
	cmd->Append(numStr->GetString(), -1);

	StringBase *response = SendPop3Command(cmd->GetString(), tags);
	if (!response) {
		int err = m_lastError;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return err;
	}

	if (!response->StartsWith("+OK", 0)) {
		SetServerMessage(NULL, s_pop3ErrorTags, response);
		m_lastError = (int)0x80106A11;
		delete response;
		if (numStr)
			delete numStr;
		if (cmd)
			delete cmd;
		return (int)0x80106A11;
	}

	delete response;
	if (numStr)
		delete numStr;
	if (cmd)
		delete cmd;
	return 0;
}

void Pop3UidlInputStream::Close()
{
	if (m_protocol) {
		m_protocol->ResetResponseBuffer();
		m_protocol = NULL;
	}
}

Pop3UidlInputStream::~Pop3UidlInputStream()
{
	Close();
}

int Pop3UidlInputStream::ReadUidl(int *outMsgNum, StringBase **outUid)
{
	if (!m_protocol || !outMsgNum || !outUid)
		return (int)0x80106A03;

	int lineLen = m_protocol->WaitLine();
	if (lineLen == 0)
		return (int)0x80106A14;
	if (lineLen > 1024)
		return (int)0x80106A13;

	char lineBuf[1024];
	int readLen = m_protocol->ReadResponse(lineBuf, lineLen);
	if (readLen == 0)
		return (int)0x80106A13;

	StringBase *line = new StringBase(lineBuf, readLen);
	if (line->StartsWith("-ERR", 0)) {
		m_protocol->SetServerMessage(NULL, s_pop3ErrorTags, line);
		if (line)
			delete line;
		return (int)0x80106A11;
	}

	if (line->StartsWith("+OK", 0)) {
		if (!m_isList) {
			StringBase *sub = line->Substring(3);
			if (line)
				delete line;
			StringBase *trimmed = sub->Trim();
			if (sub)
				delete sub;
			IbisVector *parts = trimmed->Split(" ");
			if (parts->GetCount() != 2) {
				if (parts)
					delete parts;
				if (trimmed)
					delete trimmed;
				return (int)0x80106A13;
			}
			StringBase *numStr = (StringBase *)parts->GetAt(0);
			*outMsgNum = IbisInteger::ParseInt(numStr->GetString(), -1);
			*outUid = new StringBase((StringBase *)parts->GetAt(1));
			if (parts)
				delete parts;
			if (trimmed)
				delete trimmed;
			return 0;
		}

		int ret = ReadUidl(outMsgNum, outUid);
		if (line)
			delete line;
		return ret;
	}

	if (m_isList) {
		if (line->StartsWith(".\r\n", 0)) {
			if (line)
				delete line;
			return 1;
		}
		StringBase *trimmed = line->Trim();
		if (line)
			delete line;
		IbisVector *parts = trimmed->Split(" ");
		if (parts->GetCount() != 2) {
			if (parts)
				delete parts;
			if (trimmed)
				delete trimmed;
			return (int)0x80106A13;
		}
		StringBase *numStr = (StringBase *)parts->GetAt(0);
		*outMsgNum = IbisInteger::ParseInt(numStr->GetString(), -1);
		*outUid = new StringBase((StringBase *)parts->GetAt(1));
		if (parts)
			delete parts;
		if (trimmed)
			delete trimmed;
		return 0;
	}

	if (line)
		delete line;
	return 1;
}
