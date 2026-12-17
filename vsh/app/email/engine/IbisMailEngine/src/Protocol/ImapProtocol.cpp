#include "ImapProtocol.h"
#include "../IbisMailEngine/PRXMain.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Base64Decoder.h"
#include "../Utility/Base64Encoder.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/MessageDigest.h"
#include "../Utility/System.h"
extern "C" {
#include <libkernel/libkernel.h>
#include <libsfmt19937.h>
}

static const char *s_imapErrorTags[] = {
	"NO [ALERT] ",
	"BAD [ALERT] ",
	NULL,
};

ImapProtocol::ImapProtocol(const char *host, int port, const char *user, const char *password)
	: ProtocolBase(host, port, user, password)
{
	m_tagCounter = 0;
	m_selectedMailbox = new StringBase();
	m_pathPrefix = NULL;
}

ImapProtocol::ImapProtocol(const char *host, int port, const char *user, const char *password, const char *pathPrefix)
	: ProtocolBase(host, port, user, password)
{
	m_tagCounter = 0;
	m_selectedMailbox = new StringBase();
	m_pathPrefix = new StringBase(pathPrefix, -1);
}

__attribute__((noinline)) ImapProtocol::~ImapProtocol()
{
	if (m_selectedMailbox) {
		delete m_selectedMailbox;
		m_selectedMailbox = NULL;
	}
	if (m_pathPrefix) {
		delete m_pathPrefix;
		m_pathPrefix = NULL;
	}
}

StringBase *ImapProtocol::SendImapCommand(const char *command, StringBase **outTag)
{
	const char *endTags[5];
	endTags[0] = "+";
	endTags[1] = "* OK";
	endTags[2] = "* NO";
	endTags[3] = "* BAD";
	endTags[4] = NULL;
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return NULL;
	}

	if (command) {
		char tagBuf[8];
		m_tagCounter = (unsigned char)(m_tagCounter + 1);
		sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
		tagBuf[7] = '\0';
		*outTag = new StringBase(tagBuf, -1);

		StringBase *fullCmd = new StringBase(*outTag);
		fullCmd->Append(command, -1);
		int err = SendLine(fullCmd->GetString(), -1, false);
		if (err != 0) {
			m_lastError = err;
			if (fullCmd)
				delete fullCmd;
			return NULL;
		}
		endTags[1] = NULL;
		if (fullCmd)
			delete fullCmd;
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

		if (outTag && *outTag) {
			if (line->StartsWith((*outTag)->GetString(), 0)) {
				m_lastError = 0;
				if (line)
					delete line;
				return response;
			}
		}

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

int ImapProtocol::ReceiveGreeting()
{
	StringBase *tag = NULL;
	StringBase *response = SendImapCommand(NULL, &tag);
	if (!response) {
		int err = m_lastError;
		if (tag)
			delete tag;
		return err;
	}

	if (response->StartsWith("* OK", 0)) {
		delete response;
		if (tag)
			delete tag;
		return 0;
	}

	delete response;
	if (tag)
		delete tag;
	return (int)0x80106A11;
}

int ImapProtocol::AuthLogin(int *outAuthResult)
{
	StringBase *cmd = new StringBase("LOGIN ", -1);
	cmd->Append(m_user->GetString(), -1);
	cmd->Append(" ", -1);
	cmd->Append(m_password->GetString(), -1);

	StringBase *tag = NULL;
	StringBase *response = SendImapCommand(cmd->GetString(), &tag);
	if (!response) {
		int err = m_lastError;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (cmd)
			delete cmd;
		return err;
	}

	int pos = response->IndexOf(tag->GetString(), 0);
	if (pos < 0) {
		int alt = response->IndexOf("* OK", 0);
		if (alt >= 0)
			pos = alt;
	}
	if (pos < 0) {
		int alt = response->IndexOf("+ OK", 0);
		if (alt >= 0)
			pos = alt;
	}
	if (pos < 0) {
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (cmd)
			delete cmd;
		delete response;
		return (int)0x80106A13;
	}

	int okPos = pos + tag->GetLength();
	if (response->IndexOf("OK", okPos) == okPos) {
		*outAuthResult = 9;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (cmd)
			delete cmd;
		delete response;
		return 0;
	}

	SetServerMessage(tag->GetString(), s_imapErrorTags, response);
	if (tag) {
		delete tag;
		tag = NULL;
	}
	if (cmd)
		delete cmd;
	delete response;
	return (int)0x80106A18;
}

StringBase *ImapProtocol::FormatCurrentTag()
{
	char tagBuf[8];
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';
	return new StringBase(tagBuf, -1);
}

StringBase *ImapProtocol::SendRawCommand(const char *command)
{
	const char *endTags[5];
	endTags[0] = "+ ";
	endTags[1] = "* OK ";
	endTags[2] = "* NO";
	endTags[3] = "* BAD";
	endTags[4] = NULL;
	if (!m_socket) {
		m_lastError = (int)0x80106A10;
		return NULL;
	}

	StringBase *tag = NULL;
	if (command) {
		char tagBuf[8];
		sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
		tagBuf[7] = '\0';
		tag = new StringBase(tagBuf, -1);

		int err = SendLine(command, -1, false);
		if (err < 0) {
			m_lastError = err;
			if (tag)
				delete tag;
			return NULL;
		}
		endTags[1] = NULL;
	}

	int waitErr = WaitResponse();
	if (waitErr < 0) {
		m_lastError = waitErr;
		if (tag)
			delete tag;
		return NULL;
	}

	StringBase *response = new StringBase();
	if (!response) {
		m_lastError = (int)0x80106A04;
		if (tag)
			delete tag;
		return NULL;
	}

	char lineBuf[1024];
	while (true) {
		int lineLen = WaitLine();
		if (lineLen == 0) {
			m_lastError = (int)0x80106A14;
			delete response;
			if (tag)
				delete tag;
			return NULL;
		}
		if (lineLen > 1024) {
			m_lastError = (int)0x80106A13;
			delete response;
			if (tag)
				delete tag;
			return NULL;
		}

		int readLen = ReadResponse(lineBuf, lineLen);
		if (readLen == 0) {
			m_lastError = (int)0x80106A13;
			delete response;
			if (tag)
				delete tag;
			return NULL;
		}

		StringBase *line = new StringBase(lineBuf, readLen);
		response->Append(line->GetString(), -1);

		if (tag && line->StartsWith(tag->GetString(), 0)) {
			m_lastError = 0;
			if (line)
				delete line;
			delete tag;
			return response;
		}

		for (const char **t = endTags; *t != NULL; ++t) {
			if (line->StartsWith(*t, 0)) {
				m_lastError = 0;
				if (line)
					delete line;
				if (tag)
					delete tag;
				return response;
			}
		}

		if (line)
			delete line;
	}
}

int ImapProtocol::SendAuthChallenge(const char *mechanism, StringBase *outChallenge)
{
	StringBase *cmd = new StringBase("AUTHENTICATE ", -1);
	cmd->Append(mechanism, -1);

	StringBase *tag = NULL;
	StringBase *response = SendImapCommand(cmd->GetString(), &tag);
	if (!response) {
		int err = m_lastError;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (cmd)
			delete cmd;
		return err;
	}

	if (!response->StartsWith("+ ", 0)) {
		SetServerMessage(tag->GetString(), s_imapErrorTags, response);
		if (tag) {
			delete tag;
			tag = NULL;
		}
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
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (cmd)
			delete cmd;
		if (trimmed)
			delete trimmed;
		return (int)0x80106A04;
	}

	outChallenge->Clear();
	outChallenge->Append(decoded->GetString(), decoded->GetLength());
	delete decoded;
	if (tag) {
		delete tag;
		tag = NULL;
	}
	if (cmd)
		delete cmd;
	if (trimmed)
		delete trimmed;
	return 0;
}

int ImapProtocol::AuthDigestMd5(int *outAuthResult)
{
	IbisAutoPtr<StringBase> challenge(new StringBase());
	int ret = SendAuthChallenge("DIGEST-MD5", challenge);
	if (ret != 0)
		return ret;

	*outAuthResult = 1;
	IbisAutoPtr<StringBase> realm(new StringBase());
	IbisAutoPtr<StringBase> nonce(new StringBase());
	IbisAutoPtr<StringBase> algorithm(new StringBase());
	IbisAutoPtr<StringBase> qop(new StringBase());
	IbisAutoPtr<StringBase> charset(new StringBase());

	ret = ParseDigestChallenge(challenge, realm, nonce, algorithm, qop, charset);
	if (ret != 0)
		return ret;

	SceSfmt19937Context sfmtCtx;
	sceSfmt19937InitGenRand(&sfmtCtx, (SceUInt32)IbisSystem::CurrentTimeMillis());
	IbisAutoPtr<StringBase> randHex(IbisInteger::ToHexString((int)sceSfmt19937GenRand32(&sfmtCtx)));
	while (randHex->GetLength() < 8)
		randHex->Insert(0, "0", -1);

	IbisAutoPtr<StringBase> nc(new StringBase("00000001", -1));
	IbisAutoPtr<StringBase> digestUri(new StringBase("imap/", -1));
	digestUri->Append(m_host);

	IbisAutoPtr<StringBase> cnonce(Base64Encoder::EncodeToString(randHex->GetString(), randHex->GetLength()));
	IbisAutoPtr<StringBase> ha1(new StringBase());
	ret = ComputeDigestHa1(algorithm, m_user, realm, m_password, nonce, cnonce, ha1);
	if (ret != 0)
		return ret;

	IbisAutoPtr<StringBase> entityHash(new StringBase("00000000000000000000000000000000", -1));
	IbisAutoPtr<StringBase> ha2(new StringBase());
	ret = ComputeDigestHa2("AUTHENTICATE", digestUri, qop, entityHash, ha2);
	if (ret != 0)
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

	IbisAutoPtr<StringBase> response(SendRawCommand(cmd->GetString()));
	if (!response)
		return m_lastError;

	StringBase *tag = FormatCurrentTag();
	StringBase *okTag = new StringBase(tag);
	okTag->Append("OK", -1);
	if (response->StartsWith(okTag->GetString(), 0)) {
		*outAuthResult = 9;
		m_lastError = 0;
		if (okTag)
			delete okTag;
		if (tag)
			delete tag;
		return 0;
	}
	if (okTag)
		delete okTag;
	if (tag)
		delete tag;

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
			response.Reset(SendRawCommand(""));
			if (!response)
				return m_lastError;
			StringBase *tag2 = FormatCurrentTag();
			StringBase *okTag2 = new StringBase(tag2);
			okTag2->Append("OK", -1);
			if (response->StartsWith(okTag2->GetString(), 0)) {
				*outAuthResult = 9;
				m_lastError = 0;
				if (okTag2)
					delete okTag2;
				if (tag2)
					delete tag2;
				return 0;
			}
			SetServerMessage(tag2->GetString(), s_imapErrorTags, response);
			if (okTag2)
				delete okTag2;
			if (tag2)
				delete tag2;
			m_lastError = (int)0x80106A18;
			return (int)0x80106A18;
		}
	}

	SetServerMessage(NULL, s_imapErrorTags, response);
	m_lastError = (int)0x80106A18;
	return (int)0x80106A18;
}

int ImapProtocol::AuthCramMd5(int *outAuthResult)
{
	StringBase *challenge = new StringBase();
	int ret = SendAuthChallenge("CRAM-MD5", challenge);
	if (ret != 0) {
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
	StringBase *response = SendRawCommand(encoded->GetString());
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

	char tagBuf[8];
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';
	StringBase *tag = new StringBase(tagBuf, -1);
	StringBase *okTag = new StringBase(tag);
	okTag->Append("OK", -1);

	if (response->StartsWith(okTag->GetString(), 0)) {
		*outAuthResult = 9;
		if (okTag)
			delete okTag;
		if (tag)
			delete tag;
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

	SetServerMessage(NULL, s_imapErrorTags, response);
	if (okTag)
		delete okTag;
	if (tag)
		delete tag;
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

int ImapProtocol::AuthPlain(int *outAuthResult)
{
	int bufLen = m_user->GetLength() + m_password->GetLength() + 2;
	if (bufLen > 1026)
		return (int)0x80106A01;

	char buf[1027];
	email_memset(buf, 0, sizeof(buf));
	email_memcpy(buf + 1, m_user->GetString(), (SceSize)m_user->GetLength());
	email_memcpy(buf + 1 + m_user->GetLength() + 1, m_password->GetString(), (SceSize)m_password->GetLength());

	StringBase *tag = NULL;
	StringBase *encoded = Base64Encoder::EncodeToString(buf, bufLen);
	StringBase *cmd = new StringBase("AUTHENTICATE PLAIN ", -1);
	cmd->Append(encoded);

	StringBase *response = SendImapCommand(cmd->GetString(), &tag);
	if (!response) {
		int err = m_lastError;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (cmd)
			delete cmd;
		if (encoded)
			delete encoded;
		return err;
	}

	int pos = response->IndexOf(tag->GetString(), 0);
	if (pos < 0) {
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (cmd)
			delete cmd;
		delete response;
		if (encoded)
			delete encoded;
		return (int)0x80106A13;
	}

	int okPos = pos + tag->GetLength();
	if (response->IndexOf("OK", okPos) == okPos) {
		*outAuthResult = 9;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (cmd)
			delete cmd;
		delete response;
		if (encoded)
			delete encoded;
		return 0;
	}

	StringBase *plainCmd = new StringBase("AUTHENTICATE PLAIN", -1);
	if (cmd)
		delete cmd;
	StringBase *resp2 = SendImapCommand(plainCmd->GetString(), &tag);
	delete response;
	if (!resp2) {
		int err = m_lastError;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (plainCmd)
			delete plainCmd;
		if (encoded)
			delete encoded;
		return err;
	}

	if (!resp2->StartsWith("+", 0)) {
		SetServerMessage(tag->GetString(), s_imapErrorTags, resp2);
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (plainCmd)
			delete plainCmd;
		delete resp2;
		if (encoded)
			delete encoded;
		return (int)0x80106A11;
	}

	StringBase *resp3 = SendRawCommand(encoded->GetString());
	delete resp2;
	if (!resp3) {
		int err = m_lastError;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (plainCmd)
			delete plainCmd;
		if (encoded)
			delete encoded;
		return err;
	}

	char tagBuf[8];
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';
	StringBase *curTag = new StringBase(tagBuf, -1);
	int pos3 = resp3->IndexOf(curTag->GetString(), 0);
	if (pos3 < 0) {
		if (curTag)
			delete curTag;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (plainCmd)
			delete plainCmd;
		delete resp3;
		if (encoded)
			delete encoded;
		return (int)0x80106A13;
	}

	int okPos3 = pos3 + curTag->GetLength();
	if (resp3->IndexOf("OK", okPos3) == okPos3) {
		*outAuthResult = 9;
		if (curTag)
			delete curTag;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (plainCmd)
			delete plainCmd;
		delete resp3;
		if (encoded)
			delete encoded;
		return 0;
	}

	SetServerMessage(curTag->GetString(), s_imapErrorTags, resp3);
	if (curTag)
		delete curTag;
	if (tag) {
		delete tag;
		tag = NULL;
	}
	if (plainCmd)
		delete plainCmd;
	delete resp3;
	if (encoded)
		delete encoded;
	return (int)0x80106A18;
}

int ImapProtocol::SendId(IbisHashtable<StringBase, StringBase> *params)
{
	int err = 0;
	if (!params)
		return 0;

	IbisHashtable<StringBase, StringBase>::Iterator it(params);
	if (!it.HasNext())
		return 0;

	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	char tagBuf[8];
	m_tagCounter = (unsigned char)(m_tagCounter + 1);
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';

	StringBase *tag = new StringBase(tagBuf, -1);
	StringBase *cmd = new StringBase();
	cmd->Append(tag);
	cmd->Append("ID ", -1);
	cmd->Append("(", -1);

	while (it.HasNext()) {
		IbisHashtable<StringBase, StringBase>::Entry *entry = it.Next();
		cmd->Append("\"", -1);
		cmd->Append(entry->key->GetString(), -1);
		cmd->Append("\"", -1);
		cmd->Append(" ", -1);
		cmd->Append("\"", -1);
		cmd->Append(entry->value->GetString(), -1);
		cmd->Append("\"", -1);
		cmd->Append(" ", -1);
	}
	cmd->Append(")", -1);

	err = SendLine(cmd->GetString(), -1, false);
	if (err != 0) {
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return err;
	}

	err = WaitResponse();
	if (err < 0) {
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return err;
	}

	StringBase *line1 = ReadLine(&err);
	int readErr = err;
	if (readErr < 0) {
		if (line1)
			delete line1;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return readErr;
	}
	if (!line1) {
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return (int)0x80106A14;
	}
	if (!line1->StartsWith("*", 0)) {
		delete line1;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return (int)0x80106A11;
	}

	StringBase *line2 = ReadLine(&err);
	int readErr2 = err;
	if (readErr2 < 0) {
		if (line2)
			delete line2;
		delete line1;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return readErr2;
	}
	if (!line2) {
		delete line1;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return (int)0x80106A14;
	}
	if (!line2->StartsWith(tag->GetString(), 0)) {
		delete line2;
		delete line1;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return (int)0x80106A13;
	}
	if (!line2->StartsWith("OK", tag->GetLength())) {
		SetServerMessage(tag->GetString(), s_imapErrorTags, line2);
		delete line2;
		delete line1;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return (int)0x80106A11;
	}

	delete line2;
	delete line1;
	if (cmd)
		delete cmd;
	if (tag)
		delete tag;
	return 0;
}

int ImapProtocol::Authenticate(int *outAuthResult)
{
	int ret = (int)0x80106A03;
	if (email_memcmp(m_host->GetString(), "sonyplaysta.imap.mail.yahoo.com", email_strlen(m_host->GetString())) == 0 &&
	    m_port == 993 && m_user != NULL) {
		IbisHashtable<StringBase, StringBase> *idParams = new IbisHashtable<StringBase, StringBase>();
		IbisMessageDigest *md5 = IbisMessageDigest::GetInstance("MD5");

		SceKernelSystemSwVersion swVer;
		swVer.size = sizeof(swVer);
		sceKernelGetSystemSwVersion(&swVer);
		char verStr[8];
		unsigned int ver = swVer.version;
		sceClibSnprintf(verStr, 7, "%d.%02d",
				((ver >> 28) & 0xF) * 10 + ((ver >> 24) & 0xF),
				((ver >> 20) & 0xF) * 10 + ((ver >> 16) & 0xF));

		md5->Update(m_user->GetString(), 0, m_user->GetLength());
		int digestLen = md5->GetDigestLength();
		char digestBuf[digestLen];
		int err = md5->Digest(digestBuf, 0, digestLen);
		if (err < 0) {
			if (md5)
				delete md5;
			if (idParams)
				delete idParams;
			return err;
		}

		int hexLen = digestLen * 2;
		char hexBuf[hexLen + 1];
		err = IbisMessageDigest::ToHexString((const unsigned char *)digestBuf, digestLen, hexBuf, 0, hexLen + 1);
		if (err < 0) {
			if (md5)
				delete md5;
			if (idParams)
				delete idParams;
			return err;
		}
		hexBuf[hexLen] = '\0';

		idParams->Put(new StringBase("os", -1), new StringBase("PlayStation(R) Vita", -1));
		idParams->Put(new StringBase("os-version", -1), new StringBase(verStr, -1));
		idParams->Put(new StringBase("vendor", -1), new StringBase("Sony Computer Entertainment", -1));
		idParams->Put(new StringBase("device", -1), new StringBase("", -1));
		idParams->Put(new StringBase("AGUID", -1), new StringBase(hexBuf, -1));
		idParams->Put(new StringBase("ACLID", -1), new StringBase("SonyPlaystation", -1));

		ret = SendId(idParams);
		if (ret < 0) {
			if (md5)
				delete md5;
			if (idParams)
				delete idParams;
			return ret;
		}
		if (md5)
			delete md5;
		if (idParams)
			delete idParams;
	}

	switch (m_authType) {
	case 5:
		ret = AuthLogin(outAuthResult);
		break;
	case 3:
		ret = AuthDigestMd5(outAuthResult);
		break;
	case 2:
		ret = AuthCramMd5(outAuthResult);
		break;
	case 1:
		ret = AuthPlain(outAuthResult);
		break;
	default:
		break;
	}
	return ret;
}

int ImapProtocol::Quit()
{
	SendQuit("B0 LOGOUT", -1);
	OnBeforeStartTls();
	Stop();
	return Join();
}

void ImapProtocol::OnBeforeStartTls()
{
	if (m_socket) {
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		m_socket->Abort();
		ResetResponseBuffer();
	}
}

int ImapProtocol::CheckStartTlsCapability()
{
	StringBase *tag = NULL;
	StringBase *response = SendImapCommand("CAPABILITY", &tag);
	if (!response) {
		int err = m_lastError;
		if (tag)
			delete tag;
		return err;
	}

	int pos = response->IndexOf(tag->GetString(), 0);
	if (pos < 0) {
		delete response;
		if (tag)
			delete tag;
		return (int)0x80106A13;
	}

	int okPos = pos + tag->GetLength();
	if (response->IndexOf("OK", okPos) == okPos) {
		delete response;
		if (tag)
			delete tag;
		return 0;
	}

	SetServerMessage(tag->GetString(), s_imapErrorTags, response);
	delete response;
	if (tag)
		delete tag;
	return (int)0x80106A11;
}

int ImapProtocol::SendStartTls()
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	StringBase *tag = NULL;
	StringBase *response = SendImapCommand("STARTTLS", &tag);
	if (!response) {
		int err = m_lastError;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		return err;
	}

	int pos = response->IndexOf(tag->GetString(), 0);
	if (pos < 0) {
		delete response;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		return (int)0x80106A13;
	}

	int okPos = pos + tag->GetLength();
	if (response->IndexOf("OK", okPos) == okPos) {
		delete response;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		return 0;
	}

	SetServerMessage(tag->GetString(), s_imapErrorTags, response);
	delete response;
	if (tag) {
		delete tag;
		tag = NULL;
	}
	return (int)0x80106A11;
}

int ImapProtocol::Noop(bool)
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	StringBase *tag = NULL;
	StringBase *response = SendImapCommand("NOOP", &tag);
	if (!response) {
		int err = m_lastError;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		return err;
	}

	int pos = response->IndexOf(tag->GetString(), 0);
	if (pos < 0) {
		delete response;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		return (int)0x80106A13;
	}

	int okPos = pos + tag->GetLength();
	if (response->IndexOf("OK", okPos) == okPos) {
		delete response;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		return 0;
	}

	SetServerMessage(tag->GetString(), s_imapErrorTags, response);
	delete response;
	if (tag) {
		delete tag;
		tag = NULL;
	}
	return (int)0x80106A11;
}

void ImapProtocol::ResetProtocolState()
{
	if (m_selectedMailbox)
		m_selectedMailbox->Clear();
	else
		m_selectedMailbox = new StringBase();
}
