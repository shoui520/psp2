#include "ImapProtocol.h"
#include "SmtpPart.h"
#include "../Data/Folder.h"
#include "../IbisMailEngine/PRXMain.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Base64Decoder.h"
#include "../Utility/Base64Encoder.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/BufferedOutputStream.h"
#include "../Utility/ByteArrayInputStream.h"
#include "../Utility/ByteArrayOutputStream.h"
#include "../Utility/Date.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/FileInputStream.h"
#include "../Utility/FileOutputStream.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/MessageDigest.h"
#include "../Utility/QuotedPrintableDecoder.h"
#include "../Utility/System.h"
extern "C" {
#include <libkernel/libkernel.h>
#include <libsfmt19937.h>
}

template <>
__attribute__((noinline)) IbisInteger *IbisHashtable<StringBase, IbisInteger>::Get(StringBase *key)
{
	IbisScopedLock lock(m_mutex);
	Entry *entry = FindEntry(key);
	if (entry)
		return entry->value;
	return NULL;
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

ImapListInputStream *ImapProtocol::List(const char *reference, int *outError)
{
	char tagBuf[8];
	m_tagCounter = (unsigned char)(m_tagCounter + 1);
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';

	StringBase *tag = new StringBase(tagBuf, -1);
	StringBase *cmd = new StringBase();
	cmd->Append(tag);
	cmd->Append("LIST \"", -1);
	if (reference)
		cmd->Append(reference, -1);
	else
		cmd->Append("", -1);
	cmd->Append("\" *", -1);

	int err = SendLine(cmd->GetString(), -1, false);
	if (err != 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	err = WaitResponse();
	if (err < 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	*outError = 0;
	ImapListInputStream *stream = new ImapListInputStream(this, tag->GetString());
	if (cmd)
		delete cmd;
	if (tag)
		delete tag;
	return stream;
}

ImapStatusResult::ImapStatusResult()
	: uidValidity(NULL)
{
}

ImapStatusResult::ImapStatusResult(const StringBase *line, int literalLen)
	: uidValidity(NULL)
{
	const char *str = line->GetString();
	int len = line->GetLength();
	IbisPointerVector<StringBase> *tokens = new IbisPointerVector<StringBase>(false, true);

	int start = (literalLen > 0) ? 0 : 9;
	int state = 0;
	int tokenStart = 0;
	for (int i = start; i < len; ++i) {
		char ch = str[i];
		switch (state) {
		case 0:
			if (ch != ' ') {
				if (ch == '"') {
					tokenStart = i + 1;
					state = 2;
				} else if (ch == '(') {
					tokenStart = i + 1;
					state = 3;
				} else {
					state = 1;
					tokenStart = i;
				}
			}
			break;
		case 1:
			if (ch == '"' || ch == '(') {
				if (literalLen > 0) {
					if (i - tokenStart - 1 >= literalLen) {
						tokens->Add(new StringBase(str + tokenStart, literalLen));
						--i;
						state = 0;
					}
				} else {
					tokens->Add(new StringBase(str + tokenStart, i - tokenStart - 1));
					--i;
					state = 0;
				}
			}
			break;
		case 2:
			if (ch == '"') {
				tokens->Add(new StringBase(str + tokenStart, i - tokenStart));
				state = 4;
			}
			break;
		case 3:
			if (ch == ')') {
				tokens->Add(new StringBase(str + tokenStart, i - tokenStart));
				state = 4;
			}
			break;
		default:
			if (ch == ' ')
				state = 0;
			break;
		}
	}

	if (tokens->GetCount() > 1) {
		IbisVector *fields = tokens->GetAt(1)->Split(" ");
		for (int n = 0; n < fields->GetCount(); ++n) {
			StringBase *key = (StringBase *)fields->GetAt(n);
			if (email_strcasecmp(key->GetString(), "UIDVALIDITY") == 0)
				uidValidity = new StringBase((StringBase *)fields->GetAt(n + 1));
			key = (StringBase *)fields->GetAt(n);
			if (email_strcasecmp(key->GetString(), "UNSEEN") == 0) {
				StringBase *val = (StringBase *)fields->GetAt(n + 1);
				unseen = IbisInteger::ParseInt(val->GetString(), -1);
			}
		}
		if (fields)
			delete fields;
	}

	if (tokens)
		delete tokens;
}

ImapStatusResult *ImapProtocol::Status(const char *mailbox, const char *items, int *outError, bool useLock)
{
	IbisScopedLock lock(NULL);
	if (useLock)
		lock = IbisScopedLock(g_env.m_receiveProtocolMutex);

	char tagBuf[8];
	m_tagCounter = (unsigned char)(m_tagCounter + 1);
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';

	StringBase *tag = new StringBase(tagBuf, -1);
	SceSize tagLen = email_strlen(tag->GetString());
	StringBase *cmd = new StringBase();
	cmd->Append(tag);
	cmd->Append("STATUS \"", -1);
	cmd->Append(mailbox, -1);
	cmd->Append("\" (", -1);
	cmd->Append(items, -1);
	cmd->Append(")", -1);

	int err = SendLine(cmd->GetString(), -1, false);
	if (err != 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	err = WaitResponse();
	if (err < 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	int lineLen = WaitLine();
	if (lineLen == 0) {
		*outError = (int)0x80106A14;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}
	if (lineLen > 1024) {
		*outError = (int)0x80106A13;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	char statusBuf[1024];
	SceSize statusRead = ReadResponse(statusBuf, (SceSize)lineLen);
	if (statusRead == 0) {
		*outError = (int)0x80106A13;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	StringBase *line = new StringBase(statusBuf, (int)statusRead);
	IbisVector *parts = line->Split(" ");
	int literalLen = 0;

	if (line->StartsWith("*", 0) && parts->GetCount() >= 3) {
		StringBase *tok1 = (StringBase *)parts->GetAt(1);
		if (tok1->Equals("STATUS", -1)) {
			StringBase *tok2 = (StringBase *)parts->GetAt(2);
			StringBase *trimmed = tok2->Trim();
			if (trimmed->StartsWith("{", 0) && trimmed->EndsWith("}")) {
				StringBase *numStr = trimmed->Substring(1, trimmed->GetLength() - 1);
				literalLen = IbisInteger::ParseInt(numStr->GetString(), -1);
				if (literalLen > 0) {
					int litLineLen = WaitLine();
					if (litLineLen == 0) {
						*outError = (int)0x80106A14;
						if (trimmed)
							delete trimmed;
						if (parts)
							delete parts;
						if (line)
							delete line;
						if (cmd)
							delete cmd;
						if (tag)
							delete tag;
						return NULL;
					}
					if (litLineLen > 1024) {
						*outError = (int)0x80106A13;
						if (trimmed)
							delete trimmed;
						if (parts)
							delete parts;
						if (line)
							delete line;
						if (cmd)
							delete cmd;
						if (tag)
							delete tag;
						return NULL;
					}
					char literalBuf[1024];
					SceSize literalRead = ReadResponse(literalBuf, (SceSize)litLineLen);
					if (literalRead == 0) {
						*outError = (int)0x80106A13;
						if (trimmed)
							delete trimmed;
						if (parts)
							delete parts;
						if (line)
							delete line;
						if (cmd)
							delete cmd;
						if (tag)
							delete tag;
						return NULL;
					}
					StringBase *litLine = new StringBase(literalBuf, (int)literalRead);
					if (line)
						delete line;
					line = litLine;
				}
			}
			if (trimmed)
				delete trimmed;

			ImapStatusResult *res = new ImapStatusResult(line, literalLen);
			if (!res) {
				*outError = (int)0x80106A11;
				if (parts)
					delete parts;
				if (line)
					delete line;
				if (cmd)
					delete cmd;
				if (tag)
					delete tag;
				return NULL;
			}

			int okLineLen = WaitLine();
			if (okLineLen == 0) {
				*outError = (int)0x80106A14;
				delete res;
				if (parts)
					delete parts;
				if (line)
					delete line;
				if (cmd)
					delete cmd;
				if (tag)
					delete tag;
				return NULL;
			}
			if (okLineLen > 1024) {
				*outError = (int)0x80106A13;
				delete res;
				if (parts)
					delete parts;
				if (line)
					delete line;
				if (cmd)
					delete cmd;
				if (tag)
					delete tag;
				return NULL;
			}

			char taggedBuf[1024];
			SceSize taggedRead = ReadResponse(taggedBuf, (SceSize)okLineLen);
			if (taggedRead == 0) {
				*outError = (int)0x80106A13;
				delete res;
				if (parts)
					delete parts;
				if (line)
					delete line;
				if (cmd)
					delete cmd;
				if (tag)
					delete tag;
				return NULL;
			}

			StringBase *okLine = new StringBase(taggedBuf, (int)taggedRead);
			if (line)
				delete line;

			if (okLine->StartsWith(tag->GetString(), 0)) {
				if (okLine->IndexOf("OK", 0) == (int)tagLen) {
					*outError = 0;
					if (parts)
						delete parts;
					if (okLine)
						delete okLine;
					if (cmd)
						delete cmd;
					if (tag)
						delete tag;
					return res;
				}
				if (okLine->IndexOf("NO", 0) == (int)tagLen) {
					SetServerMessage(tag->GetString(), s_imapErrorTags, okLine);
					*outError = (int)0x80106AAB;
					delete res;
					if (parts)
						delete parts;
					if (okLine)
						delete okLine;
					if (cmd)
						delete cmd;
					if (tag)
						delete tag;
					return NULL;
				}
				if (okLine->IndexOf("BAD", 0) == (int)tagLen) {
					SetServerMessage(tag->GetString(), s_imapErrorTags, okLine);
					*outError = (int)0x80106A11;
					delete res;
					if (parts)
						delete parts;
					if (okLine)
						delete okLine;
					if (cmd)
						delete cmd;
					if (tag)
						delete tag;
					return NULL;
				}
			}

			SetServerMessage(tag->GetString(), s_imapErrorTags, okLine);
			*outError = (int)0x80106A11;
			delete res;
			if (parts)
				delete parts;
			if (okLine)
				delete okLine;
			if (cmd)
				delete cmd;
			if (tag)
				delete tag;
			return NULL;
		}
	}

	if (line->StartsWith(tag->GetString(), 0)) {
		if (line->IndexOf("NO", 0) == (int)tagLen) {
			SetServerMessage(tag->GetString(), s_imapErrorTags, line);
			*outError = (int)0x80106AAB;
			if (parts)
				delete parts;
			if (line)
				delete line;
			if (cmd)
				delete cmd;
			if (tag)
				delete tag;
			return NULL;
		}
		if (line->IndexOf("BAD", 0) == (int)tagLen) {
			SetServerMessage(tag->GetString(), s_imapErrorTags, line);
			*outError = (int)0x80106A11;
			if (parts)
				delete parts;
			if (line)
				delete line;
			if (cmd)
				delete cmd;
			if (tag)
				delete tag;
			return NULL;
		}
	}

	SetServerMessage(tag->GetString(), s_imapErrorTags, line);
	*outError = (int)0x80106A11;
	if (parts)
		delete parts;
	if (line)
		delete line;
	if (cmd)
		delete cmd;
	if (tag)
		delete tag;
	return NULL;
}

void ImapProtocol::Status(IbisPointerVector<EmailFolder> *folders, const char *items, int *outError, bool useLock)
{
	IbisMutex *mutex = NULL;
	if (useLock && g_env.m_receiveProtocolMutex != NULL) {
		mutex = g_env.m_receiveProtocolMutex;
		mutex->Lock();
		mutex->Unlock();
	}

	IbisAutoPtr<StringBase> cmd(new StringBase());
	IbisAutoPtr<IbisHashtable<StringBase, IbisInteger> > folderMap(
		new IbisHashtable<StringBase, IbisInteger>());
	int folderCount = folders->GetCount();
	int pendingCount = folderCount;
	IbisAutoPtr<ByteArrayOutputStream> scratch(new ByteArrayOutputStream());

	int sendErr = 0;
	bool firstSend = true;
	for (int i = 0; i < folderCount; ++i) {
		EmailFolder *folder = folders->GetAt(i);
		if (folder->folderPath == NULL || folder->folderPath->IsEmpty() ||
		    (folder->flags & 1) != 0) {
			--pendingCount;
			continue;
		}

		m_tagCounter = (unsigned char)(m_tagCounter + 1);
		char tagBuf[12];
		sceClibSnprintf(tagBuf, 8, "IBIS%02X ", m_tagCounter);
		tagBuf[7] = '\0';
		IbisAutoPtr<StringBase> tag(new StringBase(tagBuf, -1));

		const char *pathStr = folder->folderPath ? folder->folderPath->GetString() : NULL;
		folderMap->Put(new StringBase(pathStr, -1), new IbisInteger(i));

		cmd->Append(tag->GetString(), -1);
		cmd->Append("STATUS \"", -1);
		cmd->Append(pathStr, -1);
		cmd->Append("\" (", -1);
		cmd->Append(items, -1);
		cmd->Append(")", -1);

		sendErr = SendLine(cmd->GetString(), -1, !firstSend);
		cmd->Clear();
		if (sendErr != 0)
			break;
		firstSend = false;
	}

	if (sendErr != 0) {
		*outError = sendErr;
		if (mutex != NULL)
			mutex->Unlock();
		return;
	}

	int waitErr = WaitResponse();
	if (waitErr < 0) {
		*outError = waitErr;
		if (mutex != NULL)
			mutex->Unlock();
		return;
	}

	int uidValiditySkip = (int)email_strlen("UIDVALIDITY") + 1;
	int unseenSkip = (int)email_strlen("UNSEEN") + 1;
	int statusCount = 0;
	int taggedCount = 0;

	for (int received = 0; received < pendingCount; ) {
		SceSize lineLen = WaitLine();
		if (lineLen == 0) {
			*outError = (int)0x80106A14;
			if (mutex != NULL)
				mutex->Unlock();
			return;
		}
		if (lineLen > 1024) {
			*outError = (int)0x80106A13;
			if (mutex != NULL)
				mutex->Unlock();
			return;
		}
		char lineBuf[1024];
		SceSize readLen = ReadResponse(lineBuf, lineLen);
		if (readLen == 0) {
			*outError = (int)0x80106A13;
			if (mutex != NULL)
				mutex->Unlock();
			return;
		}
		IbisAutoPtr<StringBase> line(new StringBase(lineBuf, (int)readLen));
		if (!line->StartsWith("*", 0)) {
			++taggedCount;
			int sp = line->IndexOf(" ", 0);
			if (sp == -1) {
				SetServerMessage(NULL, NULL, line.Get());
				*outError = (int)0x80106A11;
				if (mutex != NULL)
					mutex->Unlock();
				return;
			}
			if (line->IndexOf("OK", sp + 1) >= 0)
				continue;
			IbisAutoPtr<StringBase> msg(line->Substring(sp + 1));
			SetServerMessage(NULL, s_imapErrorTags, msg.Get());
			*outError = (int)0x80106A11;
			if (mutex != NULL)
				mutex->Unlock();
			return;
		}

		IbisAutoPtr<IbisVector> parts(line->Split(" "));
		int nameLen = 0;
		if (parts->GetCount() >= 3 &&
		    static_cast<StringBase *>(parts->GetAt(1))->Equals("STATUS", -1)) {
			++statusCount;
			IbisAutoPtr<StringBase> trimmed(
				static_cast<StringBase *>(parts->GetAt(2))->Trim());
			if (trimmed->StartsWith("{", 0) && trimmed->EndsWith("}")) {
				IbisAutoPtr<StringBase> litLenStr(
					trimmed->Substring(1, trimmed->GetLength() - 1));
				nameLen = IbisInteger::ParseInt(litLenStr->GetString(), -1);
				if (nameLen > 0) {
					SceSize litLineLen = WaitLine();
					if (litLineLen == 0) {
						*outError = (int)0x80106A14;
						if (mutex != NULL)
							mutex->Unlock();
						return;
					}
					if (litLineLen > 1024) {
						*outError = (int)0x80106A13;
						if (mutex != NULL)
							mutex->Unlock();
						return;
					}
					char litBuf[1024];
					SceSize litRead = ReadResponse(litBuf, litLineLen);
					if (litRead == 0) {
						*outError = (int)0x80106A13;
						if (mutex != NULL)
							mutex->Unlock();
						return;
					}
					line.Reset(new StringBase(litBuf, (int)litRead));
				}
			} else {
				int state = 0;
				int pos = 9;
				int count = 0;
				while (pos < line->GetLength()) {
					if (state == 0) {
						if (line->CharAt(pos++) == '"') {
							state = 1;
						} else {
							state = 2;
							++count;
						}
					} else if (state == 1) {
						if (line->CharAt(pos) == '"') {
							nameLen = count;
							line.Reset(line->Substring(10));
							break;
						}
						if (line->CharAt(pos++) == '\\')
							state = 3;
						++count;
					} else if (state == 2) {
						char ch = line->CharAt(pos);
						if (ch == '"' || ch == '(') {
							nameLen = count - 1;
							line.Reset(line->Substring(9));
							break;
						}
						++count;
						++pos;
					} else {
						++pos;
						if (state == 3) {
							state = 1;
							++count;
						}
					}
				}
			}
		}

		++received;
		int uvStart = line->IndexOf("UIDVALIDITY", 0) + uidValiditySkip;
		IbisAutoPtr<StringBase> uvStr(new StringBase());
		int uvEnd = line->IndexOf(" ", uvStart);
		if (uvEnd != -1) {
			uvStr.Reset(line->Substring(uvStart, uvEnd));
		} else {
			uvEnd = line->IndexOf(")", uvStart);
			if (uvEnd != -1)
				uvStr.Reset(line->Substring(uvStart, uvEnd));
		}

		int unseenStart = line->IndexOf("UNSEEN", 0) + unseenSkip;
		IbisAutoPtr<StringBase> unseenStr(new StringBase());
		int unseenVal = 0;
		int unseenEnd = line->IndexOf(" ", unseenStart);
		if (unseenEnd != -1) {
			unseenStr.Reset(line->Substring(unseenStart, unseenEnd));
			unseenVal = IbisInteger::ParseInt(unseenStr->GetString(), -1);
		} else {
			unseenEnd = line->IndexOf(")", uvStart);
			if (unseenEnd != -1) {
				unseenStr.Reset(line->Substring(unseenStart, unseenEnd));
				unseenVal = IbisInteger::ParseInt(unseenStr->GetString(), -1);
			}
		}

		IbisAutoPtr<StringBase> mailboxKey(line->Substring(0, nameLen));
		IbisInteger *idxObj = folderMap->Get(mailboxKey.Get());
		if (idxObj != NULL) {
			EmailFolder *folder = folders->GetAt(idxObj->value);
			folder->SetFolderUid(uvStr->GetString(), -1);
			folders->GetAt(idxObj->value)->unreadCount = unseenVal;
		}
		*outError = 0;
	}

	if (statusCount > taggedCount) {
		SceSize finalLen = WaitLine();
		if (finalLen == 0) {
			*outError = (int)0x80106A14;
			if (mutex != NULL)
				mutex->Unlock();
			return;
		}
		if (finalLen > 1024) {
			*outError = (int)0x80106A13;
			if (mutex != NULL)
				mutex->Unlock();
			return;
		}
		char finalBuf[1024];
		SceSize finalRead = ReadResponse(finalBuf, finalLen);
		if (finalRead == 0) {
			*outError = (int)0x80106A13;
			if (mutex != NULL)
				mutex->Unlock();
			return;
		}
		IbisAutoPtr<StringBase> finalLine(new StringBase(finalBuf, (int)finalRead));
		int sp = finalLine->IndexOf(" ", 0);
		if (sp == -1 || finalLine->IndexOf("OK", sp + 1) < 0) {
			IbisAutoPtr<StringBase> msg(finalLine->Substring(sp + 1));
			SetServerMessage(NULL, s_imapErrorTags, msg.Get());
			*outError = (int)0x80106A11;
			if (mutex != NULL)
				mutex->Unlock();
			return;
		}
	}

	if (mutex != NULL)
		mutex->Unlock();
}

bool ImapProtocol::IsUntaggedLine(const StringBase *line)
{
	if (!line)
		return false;
	const char *str = line->GetString();
	if (!str || line->GetLength() < 2)
		return false;
	return str[0] == '*' && str[1] == ' ';
}

ImapSelectResult *ImapProtocol::SelectMailbox(const char *mailbox, int *outError)
{
	int err = 0;
	char tagBuf[8];
	m_tagCounter = (unsigned char)(m_tagCounter + 1);
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';

	StringBase *tag = new StringBase(tagBuf, -1);
	StringBase *cmd = new StringBase();
	cmd->Append(tag);
	cmd->Append("SELECT \"", -1);
	cmd->Append(mailbox, -1);
	cmd->Append("\"", -1);

	err = SendLine(cmd->GetString(), -1, false);
	if (err != 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	err = WaitResponse();
	if (err < 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	ImapSelectResult *res = new ImapSelectResult();
	if (res) {
		res->exists = 0;
		res->recent = 0;
	}

	while (true) {
		StringBase *line = ReadLine(&err);
		int readErr = err;
		if (readErr < 0) {
			*outError = readErr;
			if (line)
				delete line;
			if (res)
				delete res;
			if (cmd)
				delete cmd;
			if (tag)
				delete tag;
			return NULL;
		}
		if (!line)
			break;

		if (line->StartsWith(tag->GetString(), 0)) {
			if (line->StartsWith("OK", tag->GetLength())) {
				*outError = 0;
				delete line;
				break;
			}
			SetServerMessage(tag->GetString(), s_imapErrorTags, line);
			*outError = (int)0x80106A11;
			delete line;
			if (res)
				delete res;
			if (cmd)
				delete cmd;
			if (tag)
				delete tag;
			return NULL;
		}

		if (IsUntaggedLine(line)) {
			StringBase *sub = line->Substring(2);
			delete line;
			StringBase *trimmed = sub->Trim();
			if (sub)
				delete sub;
			line = trimmed->ToUpperCase();
			if (trimmed)
				delete trimmed;

			int existsPos = line->IndexOf("EXISTS", 0);
			if (existsPos > 0) {
				res->exists = IbisInteger::ParseInt(line->GetString(), existsPos - 1);
			} else {
				int recentPos = line->IndexOf("RECENT", 0);
				if (recentPos > 0)
					res->recent = IbisInteger::ParseInt(line->GetString(), recentPos - 1);
			}
		}

		if (line)
			delete line;
	}

	m_selectedMailbox->Clear();
	m_selectedMailbox->Append(mailbox, -1);
	if (cmd)
		delete cmd;
	if (tag)
		delete tag;
	return res;
}

ImapSelectResult *ImapProtocol::Select(const char *mailbox, int *outError, bool useLock)
{
	IbisScopedLock lock(NULL);
	if (useLock)
		lock = IbisScopedLock(g_env.m_receiveProtocolMutex);
	return SelectMailbox(mailbox, outError);
}

bool ImapProtocol::CloseMailbox(int *outError, bool useLock)
{
	IbisScopedLock lock(NULL);
	if (useLock)
		lock = IbisScopedLock(g_env.m_receiveProtocolMutex);

	int err = 0;
	m_selectedMailbox->Clear();

	char tagBuf[8];
	m_tagCounter = (unsigned char)(m_tagCounter + 1);
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';

	StringBase *tag = new StringBase(tagBuf, -1);
	StringBase *cmd = new StringBase();
	cmd->Append(tag);
	cmd->Append("CLOSE", -1);

	err = SendLine(cmd->GetString(), -1, false);
	if (err != 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return false;
	}

	err = WaitResponse();
	if (err < 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return false;
	}

	StringBase *line = ReadLine(&err);
	int readErr = err;
	if (readErr < 0) {
		*outError = readErr;
		if (line)
			delete line;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return false;
	}
	if (!line) {
		*outError = (int)0x80106A14;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return false;
	}

	if (!line->StartsWith(tag->GetString(), 0)) {
		*outError = (int)0x80106A13;
		delete line;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return false;
	}

	if (!line->StartsWith("OK", tag->GetLength())) {
		SetServerMessage(tag->GetString(), s_imapErrorTags, line);
		*outError = (int)0x80106A11;
		delete line;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return false;
	}

	*outError = 0;
	delete line;
	if (cmd)
		delete cmd;
	if (tag)
		delete tag;
	return true;
}

ImapUidList *ImapProtocol::UidSearch(const char *mailbox, const char *criteria, int *outError, bool useLock)
{
	IbisScopedLock lock(NULL);
	if (useLock)
		lock = IbisScopedLock(g_env.m_receiveProtocolMutex);

	int err = 0;
	if (!mailbox || email_strlen(mailbox) == 0) {
		*outError = (int)0x80106A92;
		return NULL;
	}

	if (!m_selectedMailbox->GetString() || m_selectedMailbox->GetLength() == 0 ||
	    email_strcasecmp(m_selectedMailbox->GetString(), mailbox) != 0) {
		ImapSelectResult *sel = SelectMailbox(mailbox, &err);
		if (err < 0) {
			*outError = err;
			if (sel)
				delete sel;
			return NULL;
		}
		if (sel)
			delete sel;
	}

	char tagBuf[8];
	m_tagCounter = (unsigned char)(m_tagCounter + 1);
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';

	StringBase *tag = new StringBase(tagBuf, -1);
	StringBase *cmd = new StringBase();
	cmd->Append(tag);
	cmd->Append("UID SEARCH ", -1);
	cmd->Append(criteria, -1);

	err = SendLine(cmd->GetString(), -1, false);
	if (err != 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	err = WaitResponse();
	if (err < 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	IbisPointerVector<IbisInteger> *uidVec = new IbisPointerVector<IbisInteger>(false, true);

	while (true) {
		StringBase *line = ReadLine(&err);
		if (err < 0) {
			*outError = err;
			if (line)
				delete line;
			if (uidVec)
				delete uidVec;
			if (cmd)
				delete cmd;
			if (tag)
				delete tag;
			return NULL;
		}
		if (!line)
			break;

		if (line->StartsWith(tag->GetString(), 0)) {
			if (line->StartsWith("OK", tag->GetLength())) {
				*outError = 0;
				delete line;
				break;
			}
			SetServerMessage(tag->GetString(), s_imapErrorTags, line);
			*outError = (int)0x80106A11;
			delete line;
			if (uidVec)
				delete uidVec;
			if (cmd)
				delete cmd;
			if (tag)
				delete tag;
			return NULL;
		}

		if (IsUntaggedLine(line)) {
			StringBase *sub = line->Substring(2);
			delete line;
			StringBase *trimmed = sub->Trim();
			if (sub)
				delete sub;
			StringBase *upper = trimmed->ToUpperCase();
			if (trimmed)
				delete trimmed;

			if (upper->StartsWith("SEARCH ", 0)) {
				line = upper->Substring(7);
				if (upper)
					delete upper;
				const char *str = line->GetString();
				int pos = 0;
				while (true) {
					int sp = line->IndexOf(" ", pos);
					if (sp < 0)
						sp = line->GetLength();
					if (sp <= pos)
						break;
					int uid = IbisInteger::ParseInt(str + pos, sp - pos);
					if (uid != 0)
						uidVec->Add(new IbisInteger(uid));
					pos = sp + 1;
				}
			} else {
				if (upper)
					delete upper;
				continue;
			}
		}

		if (line)
			delete line;
	}

	ImapUidList *result = new ImapUidList();
	result->count = uidVec->GetCount();
	result->uids = new int[result->count];
	if (!result->uids) {
		*outError = (int)0x80106A04;
		delete result;
		if (uidVec)
			delete uidVec;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	email_memset(result->uids, 0, (SceSize)(result->count * sizeof(int)));
	for (int i = 0; i < result->count; ++i) {
		if (uidVec->GetAt(i))
			result->uids[i] = uidVec->GetAt(i)->value;
	}

	if (uidVec)
		delete uidVec;
	if (cmd)
		delete cmd;
	if (tag)
		delete tag;
	return result;
}

ImapFetchInputStream *ImapProtocol::Fetch(const char *mailbox, const char *seqSet, const char *items, int *outError)
{
	if (!mailbox || email_strlen(mailbox) == 0) {
		*outError = (int)0x80106A92;
		return NULL;
	}

	if (!m_selectedMailbox->GetString() || m_selectedMailbox->GetLength() == 0 ||
	    email_strcasecmp(m_selectedMailbox->GetString(), mailbox) != 0) {
		int selErr = 0;
		ImapSelectResult *sel = SelectMailbox(mailbox, &selErr);
		if (selErr < 0) {
			*outError = selErr;
			if (sel)
				delete sel;
			return NULL;
		}
		if (sel)
			delete sel;
	}

	char tagBuf[8];
	m_tagCounter = (unsigned char)(m_tagCounter + 1);
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';

	StringBase *tag = new StringBase(tagBuf, -1);
	StringBase *cmd = new StringBase();
	cmd->Append(tag);
	cmd->Append("FETCH ", -1);
	cmd->Append(seqSet, -1);
	cmd->Append(" (", -1);
	cmd->Append(items, -1);
	cmd->Append(")", -1);

	int err = SendLine(cmd->GetString(), -1, false);
	if (err != 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	err = WaitResponse();
	if (err < 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	ImapFetchInputStream *stream = new ImapFetchInputStream(this, tag->GetString());
	if (cmd)
		delete cmd;
	if (tag)
		delete tag;
	return stream;
}

ImapFetchInputStream *ImapProtocol::UidFetch(const char *mailbox, const char *uidSet, const char *items, int *outError)
{
	if (!mailbox || email_strlen(mailbox) == 0) {
		*outError = (int)0x80106A92;
		return NULL;
	}

	if (!m_selectedMailbox->GetString() || m_selectedMailbox->GetLength() == 0 ||
	    email_strcasecmp(m_selectedMailbox->GetString(), mailbox) != 0) {
		int selErr = 0;
		ImapSelectResult *sel = SelectMailbox(mailbox, &selErr);
		if (selErr < 0) {
			*outError = selErr;
			if (sel)
				delete sel;
			return NULL;
		}
		if (sel)
			delete sel;
	}

	char tagBuf[8];
	m_tagCounter = (unsigned char)(m_tagCounter + 1);
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';

	StringBase *tag = new StringBase(tagBuf, -1);
	StringBase *cmd = new StringBase();
	cmd->Append(tag);
	cmd->Append("UID FETCH ", -1);
	cmd->Append(uidSet, -1);
	cmd->Append(" (", -1);
	cmd->Append(items, -1);
	cmd->Append(")", -1);

	int err = SendLine(cmd->GetString(), -1, false);
	if (err != 0) {
		*outError = err;
		if (cmd)
			delete cmd;
		if (tag)
			delete tag;
		return NULL;
	}

	ImapFetchInputStream *stream = new ImapFetchInputStream(this, tag->GetString());
	if (cmd)
		delete cmd;
	if (tag)
		delete tag;
	return stream;
}

int ImapProtocol::UidStore(const char *mailbox, const char *uidSet, int flagOp, int *outError, bool useLock)
{
	IbisScopedLock lock(NULL);
	if (useLock)
		lock = IbisScopedLock(g_env.m_receiveProtocolMutex);

	if (!mailbox || email_strlen(mailbox) == 0) {
		*outError = (int)0x80106A92;
		return 0;
	}

	if (!m_selectedMailbox->GetString() || m_selectedMailbox->GetLength() == 0 ||
	    email_strcasecmp(m_selectedMailbox->GetString(), mailbox) != 0) {
		int selErr = 0;
		ImapSelectResult *sel = SelectMailbox(mailbox, &selErr);
		if (selErr < 0) {
			*outError = selErr;
			if (sel)
				delete sel;
			return 0;
		}
		if (sel)
			delete sel;
	}

	StringBase *cmd = new StringBase();
	cmd->Append("UID STORE ", -1);
	cmd->Append(uidSet, -1);
	if (flagOp == 0)
		cmd->Append(" -", -1);
	else if (flagOp == 1)
		cmd->Append(" +", -1);
	else if (flagOp == 2)
		cmd->Append(" +", -1);
	else if (flagOp == 3)
		cmd->Append(" -", -1);
	else if (flagOp == 4)
		cmd->Append(" +", -1);

	cmd->Append("FLAGS.SILENT (", -1);
	if (flagOp == 0)
		cmd->Append("\\Seen", -1);
	else if (flagOp == 1)
		cmd->Append("\\Seen", -1);
	else if (flagOp == 2)
		cmd->Append("\\Deleted", -1);
	else if (flagOp == 3)
		cmd->Append("\\Answered", -1);
	else if (flagOp == 4)
		cmd->Append("\\Answered", -1);
	cmd->Append(")", -1);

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
		delete response;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (cmd)
			delete cmd;
		return (int)0x80106A13;
	}

	int okPos = pos + tag->GetLength();
	if (response->IndexOf("OK", okPos) == okPos) {
		delete response;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (cmd)
			delete cmd;
		return 0;
	}

	SetServerMessage(tag->GetString(), s_imapErrorTags, response);
	delete response;
	if (tag) {
		delete tag;
		tag = NULL;
	}
	if (cmd)
		delete cmd;
	return (int)0x80106A11;
}

IbisInteger *ImapProtocol::ParseAppendUid(const StringBase *line)
{
	int start = line->IndexOf("[APPENDUID ", 0);
	if (start < 0)
		return NULL;
	int end = line->IndexOf("]", start);
	if (end < 0)
		return NULL;

	StringBase *sub = line->Substring(start + 11, end);
	if (!sub)
		return NULL;

	IbisVector *parts = sub->Split(" ");
	if (!parts) {
		delete sub;
		return NULL;
	}

	if (parts->GetCount() != 2) {
		delete parts;
		delete sub;
		return NULL;
	}

	StringBase *uidStr = (StringBase *)parts->GetAt(1);
	int uid = IbisInteger::ParseInt(uidStr->GetString(), -1);
	IbisInteger *res = new IbisInteger(uid);
	delete parts;
	delete sub;
	return res;
}

int ImapProtocol::BuildAppendMessageFile(const char *headers, IbisPointerVector<IbisObject> *parts, StringBase *boundary,
                                         SceInt64 *outSize, int doWrite, const char *filePath)
{
	BufferedOutputStream *bos = NULL;
	FileOutputStream *fos = NULL;
	if (filePath) {
		IbisFile *outFile = new IbisFile(filePath, false);
		if (!outFile)
			return 0;
		fos = new FileOutputStream(outFile);
		if (!fos)
			return 0;
		bos = new BufferedOutputStream(fos, 0);
		if (!bos)
			return 0;
	}

	SceInt64 totalBytes = 0;
	ByteArrayInputStream *hdrStream = new ByteArrayInputStream(headers, 0, (int)email_strlen(headers), false);
	int err = 0;
	char hdrChunk[256];
	while (true) {
		int n = hdrStream->Read(hdrChunk, 0, 256);
		if (n <= 0)
			break;
		if (doWrite) {
			if (filePath) {
				int written = 0;
				while (written < n) {
					int w = bos->Write(hdrChunk, written, n - written);
					err = w;
					if (w < 0)
						break;
					written += w;
				}
				if (err < 0)
					break;
			} else {
				err = SendCommand(hdrChunk, 0, n, false);
				if (err < 0)
					break;
			}
		} else {
			totalBytes += n;
		}
	}
	hdrStream->Close();
	if (err < 0) {
		if (hdrStream)
			delete hdrStream;
		if (bos)
			delete bos;
		return err;
	}
	if (hdrStream)
		delete hdrStream;

	StringBase *genBoundary = new StringBase("", -1);
	for (int idx = 0; idx < parts->GetCount(); ++idx) {
		SmtpPart *part = (SmtpPart *)parts->GetAt(idx);
		StringBase *partHeader = new StringBase(part->header ? part->header->GetString() : NULL, -1);

		if (parts->GetCount() > 1 && idx == 0) {
			if (!boundary || boundary->GetLength() == 0) {
				IbisDate *now = new IbisDate();
				IbisMessageDigest *md5 = IbisMessageDigest::GetInstance("MD5");
				if (!md5) {
					if (now)
						delete now;
					if (partHeader)
						delete partHeader;
					if (genBoundary)
						delete genBoundary;
					if (bos)
						delete bos;
					return (int)0x80106A04;
				}
				StringBase *utc = now->ToUtcString();
				md5->Update(utc);
				int digestLen = md5->GetDigestLength();
				int mdErr = md5->Digest(hdrChunk, 0, digestLen);
				if (mdErr != 0) {
					if (utc)
						delete utc;
					delete md5;
					if (now)
						delete now;
					if (partHeader)
						delete partHeader;
					if (genBoundary)
						delete genBoundary;
					if (bos)
						delete bos;
					return mdErr;
				}
				StringBase *encodedBoundary = Base64Encoder::EncodeToString(hdrChunk, digestLen);
				genBoundary->Append("------------", -1);
				genBoundary->Append(encodedBoundary->GetString(), -1);
				boundary->Append(genBoundary->GetString(), -1);
				if (encodedBoundary)
					delete encodedBoundary;
				if (utc)
					delete utc;
				delete md5;
				if (now)
					delete now;
			}

			StringBase *mpHdr = new StringBase("Content-Type: multipart/mixed;", -1);
			mpHdr->Append("boundary=\"", -1);
			mpHdr->Append(boundary->GetString(), -1);
			mpHdr->Append("\"\r\n", -1);
			mpHdr->Append("\r\n", -1);
			if (doWrite) {
				if (filePath) {
					const char *mpStr = mpHdr->GetString();
					int mpLen = mpHdr->GetLength();
					int written = 0;
					while (written < mpLen) {
						int w = bos->Write(mpStr, written, mpLen - written);
						err = w;
						if (w < 0)
							break;
						written += w;
					}
					if (err < 0) {
						if (mpHdr)
							delete mpHdr;
						if (partHeader)
							delete partHeader;
						break;
					}
				} else {
					err = SendCommand(mpHdr->GetString(), 0, (int)email_strlen(mpHdr->GetString()), false);
					if (err < 0) {
						if (mpHdr)
							delete mpHdr;
						if (partHeader)
							delete partHeader;
						break;
					}
				}
			} else {
				totalBytes += (SceInt64)email_strlen(mpHdr->GetString());
			}
			if (mpHdr)
				delete mpHdr;
		}

		if (parts->GetCount() > 1) {
			StringBase *sep = new StringBase("\r\n--", -1);
			sep->Append(boundary->GetString(), -1);
			sep->Append("\r\n", -1);
			if (doWrite) {
				if (filePath) {
					const char *sepStr = sep->GetString();
					int sepLen = sep->GetLength();
					int written = 0;
					while (written < sepLen) {
						int w = bos->Write(sepStr, written, sepLen - written);
						err = w;
						if (w < 0)
							break;
						written += w;
					}
					if (err < 0) {
						if (sep)
							delete sep;
						if (partHeader)
							delete partHeader;
						break;
					}
				} else {
					err = SendCommand(sep->GetString(), 0, (int)email_strlen(sep->GetString()), false);
					if (err < 0) {
						if (sep)
							delete sep;
						if (partHeader)
							delete partHeader;
						break;
					}
				}
			} else {
				totalBytes += (SceInt64)email_strlen(sep->GetString());
			}
			if (sep)
				delete sep;
		}

		ByteArrayInputStream *partHdrStream =
			new ByteArrayInputStream(partHeader->GetString(), 0, (int)email_strlen(partHeader->GetString()), false);
		char partHdrChunk[256];
		while (true) {
			int n = partHdrStream->Read(partHdrChunk, 0, 256);
			if (n <= 0)
				break;
			if (doWrite) {
				if (filePath) {
					int written = 0;
					while (written < n) {
						int w = bos->Write(partHdrChunk, written, n - written);
						err = w;
						if (w < 0)
							break;
						written += w;
					}
					if (err < 0)
						break;
				} else {
					err = SendCommand(partHdrChunk, 0, n, false);
					if (err < 0)
						break;
				}
			} else {
				totalBytes += n;
			}
		}
		partHdrStream->Close();
		if (err < 0) {
			if (partHdrStream)
				delete partHdrStream;
			if (partHeader)
				delete partHeader;
			if (genBoundary)
				delete genBoundary;
			if (bos)
				delete bos;
			return err;
		}

		StringBase *contentType = new StringBase(part->contentType ? part->contentType->GetString() : NULL, -1);
		StringBase *charset = new StringBase(part->charset ? part->charset->GetString() : NULL, -1);
		StringBase *upperCharset = charset->ToUpperCase();

		if ((part->partType <= 1 && upperCharset->Equals("UTF-8", -1)) || part->partType >= 2) {
			StringBase *partPath = new StringBase(part->filePath ? part->filePath->GetString() : NULL, -1);
			IbisFile *partFile = new IbisFile(partPath->GetString(), false);
			if (!partFile->Exists() || partFile->IsDirectory()) {
				if (partFile)
					delete partFile;
				if (partPath)
					delete partPath;
				if (upperCharset)
					delete upperCharset;
				if (charset)
					delete charset;
				if (contentType)
					delete contentType;
				if (partHdrStream)
					delete partHdrStream;
				if (partHeader)
					delete partHeader;
				if (genBoundary)
					delete genBoundary;
				if (bos)
					delete bos;
				return (int)0x80106A11;
			}

			BufferedInputStream *bis = new BufferedInputStream(new FileInputStream(partFile, false), 0, true);
			Base64Encoder *b64Enc = new Base64Encoder(bis);
			Base64EncodeInputStream *encStream = b64Enc->GetInputStream();
			char b64Chunk[260];
			while (true) {
				int n = encStream->ReadEncoded(b64Chunk, 0, 256, true);
				if (n <= 0)
					break;
				if (doWrite) {
					if (partPath) {
						int written = 0;
						while (written < n) {
							int w = bos->Write(b64Chunk, written, n - written);
							err = w;
							if (w < 0)
								break;
							written += w;
						}
						if (err < 0)
							break;
					} else {
						do {
							err = SendCommand(b64Chunk, 0, n, false);
						} while (err == (int)0x80410123);
						if (err < 0)
							break;
					}
				} else {
					totalBytes += n;
				}
			}
			encStream->Close();
			if (err < 0) {
				if (encStream)
					delete encStream;
				if (b64Enc)
					delete b64Enc;
				if (bis)
					delete bis;
				if (partFile)
					delete partFile;
				if (partPath)
					delete partPath;
				if (upperCharset)
					delete upperCharset;
				if (charset)
					delete charset;
				if (contentType)
					delete contentType;
				if (partHdrStream)
					delete partHdrStream;
				if (partHeader)
					delete partHeader;
				if (genBoundary)
					delete genBoundary;
				if (bos)
					delete bos;
				return err;
			}
			if (encStream)
				delete encStream;
			if (b64Enc)
				delete b64Enc;
			if (bis)
				delete bis;
			if (partFile)
				delete partFile;
			if (partPath)
				delete partPath;
		} else {
			StringBase *partPath = new StringBase(part->filePath ? part->filePath->GetString() : NULL, -1);
			IbisFile *partFile = new IbisFile(partPath->GetString(), false);
			if (!partFile->Exists() || partFile->IsDirectory()) {
				if (partFile)
					delete partFile;
				if (upperCharset)
					delete upperCharset;
				if (charset)
					delete charset;
				if (contentType)
					delete contentType;
				if (partHdrStream)
					delete partHdrStream;
				if (partHeader)
					delete partHeader;
				if (genBoundary)
					delete genBoundary;
				if (bos)
					delete bos;
				return (int)0x80106A11;
			}

			BufferedInputStream *bis = new BufferedInputStream(new FileInputStream(partFile, false), 0, true);
			char rawChunk[256];
			while (true) {
				int n = bis->Read(rawChunk, 0, 256);
				if (n <= 0)
					break;
				if (doWrite) {
					if (partPath) {
						int written = 0;
						while (written < n) {
							int w = bos->Write(rawChunk, written, n - written);
							err = w;
							if (w < 0)
								break;
							written += w;
						}
						if (err < 0)
							break;
					} else {
						err = SendCommand(rawChunk, 0, n, false);
						if (err < 0)
							break;
					}
				} else {
					totalBytes += n;
				}
			}
			bis->Close();
			if (err < 0) {
				if (bis)
					delete bis;
				if (partFile)
					delete partFile;
				if (upperCharset)
					delete upperCharset;
				if (charset)
					delete charset;
				if (contentType)
					delete contentType;
				if (partHdrStream)
					delete partHdrStream;
				if (partHeader)
					delete partHeader;
				if (genBoundary)
					delete genBoundary;
				if (bos)
					delete bos;
				return err;
			}
			if (bis)
				delete bis;
			if (partFile)
				delete partFile;
		}

		if (upperCharset)
			delete upperCharset;
		if (charset)
			delete charset;
		if (contentType)
			delete contentType;
		if (partHdrStream)
			delete partHdrStream;
		if (partHeader)
			delete partHeader;
	}

	if (parts->GetCount() > 1) {
		StringBase *endBoundary = new StringBase("", -1);
		endBoundary->Append("\r\n--", -1);
		endBoundary->Append(genBoundary->GetString(), -1);
		endBoundary->Append("--", -1);
		if (doWrite) {
			if (filePath) {
				const char *endStr = endBoundary->GetString();
				int endLen = endBoundary->GetLength();
				int written = 0;
				while (written < endLen) {
					int w = bos->Write(endStr, written, endLen - written);
					if (w < 0) {
						if (endBoundary)
							delete endBoundary;
						if (genBoundary)
							delete genBoundary;
						if (bos)
							delete bos;
						return w;
					}
					written += w;
				}
				bos->Close();
				int fosErr = fos->GetError();
				if (fosErr < 0) {
					if (endBoundary)
						delete endBoundary;
					if (genBoundary)
						delete genBoundary;
					if (bos)
						delete bos;
					return fosErr;
				}
			} else {
				int sendErr = SendCommand(endBoundary->GetString(), 0, (int)email_strlen(endBoundary->GetString()), false);
				if (sendErr < 0) {
					if (endBoundary)
						delete endBoundary;
					if (genBoundary)
						delete genBoundary;
					if (bos)
						delete bos;
					return sendErr;
				}
			}
		} else {
			totalBytes += (SceInt64)email_strlen(endBoundary->GetString());
		}
		if (endBoundary)
			delete endBoundary;
	}

	if (!doWrite)
		*outSize = totalBytes;
	if (genBoundary)
		delete genBoundary;
	if (bos)
		delete bos;
	return 0;
}

int ImapProtocol::Append(const char *mailbox, const char *flags, const char *headers, IbisPointerVector<IbisObject> *parts,
                         StringBase *boundary, StringBase *outAppendUid, bool useLock)
{
	IbisScopedLock lock(NULL);
	if (useLock)
		lock = IbisScopedLock(g_env.m_receiveProtocolMutex);

	if (!mailbox || !headers || !parts)
		return 1;

	SceInt64 dummySize = 0;
	StringBase *tmpPath = new StringBase(g_env.m_workDir->GetString(), -1);
	tmpPath->Append("message/TemporaryAppendMessageFile.dat", -1);

	IbisFile *tmpFile = new IbisFile(tmpPath->GetString(), false);
	tmpFile->Delete();

	int err = BuildAppendMessageFile(headers, parts, boundary, &dummySize, 1, tmpPath->GetString());
	if (err < 0) {
		tmpFile->Delete();
		if (tmpFile)
			delete tmpFile;
		if (tmpPath)
			delete tmpPath;
		return err;
	}

	StringBase *cmd = new StringBase();
	cmd->Append("APPEND \"", -1);
	cmd->Append(mailbox, -1);
	cmd->Append("\" ", -1);
	if (flags) {
		cmd->Append("(", -1);
		cmd->Append(flags, -1);
		cmd->Append(") ", -1);
	}
	cmd->Append("{", -1);
	StringBase *lenStr = StringBase::ValueOf((int)tmpFile->Length());
	cmd->Append(lenStr->GetString(), -1);
	cmd->Append("}", -1);

	StringBase *tag = NULL;
	StringBase *resp = SendImapCommand(cmd->GetString(), &tag);
	if (!resp) {
		if (tmpFile->Exists())
			tmpFile->Delete();
		int lastErr = m_lastError;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (lenStr)
			delete lenStr;
		if (cmd)
			delete cmd;
		if (tmpFile)
			delete tmpFile;
		if (tmpPath)
			delete tmpPath;
		return lastErr;
	}

	if (!resp->StartsWith("+", 0)) {
		SetServerMessage(NULL, s_imapErrorTags, resp);
		m_lastError = (int)0x80106A13;
		if (tmpFile->Exists())
			tmpFile->Delete();
		int lastErr = m_lastError;
		delete resp;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (lenStr)
			delete lenStr;
		if (cmd)
			delete cmd;
		if (tmpFile)
			delete tmpFile;
		if (tmpPath)
			delete tmpPath;
		return lastErr;
	}

	err = SendFile(tmpPath->GetString());
	if (tmpFile->Exists())
		tmpFile->Delete();
	if (err != 0) {
		m_lastError = err;
		delete resp;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (lenStr)
			delete lenStr;
		if (cmd)
			delete cmd;
		if (tmpFile)
			delete tmpFile;
		if (tmpPath)
			delete tmpPath;
		return err;
	}

	err = WaitResponse();
	if (err < 0) {
		m_lastError = err;
		delete resp;
		if (tag) {
			delete tag;
			tag = NULL;
		}
		if (lenStr)
			delete lenStr;
		if (cmd)
			delete cmd;
		if (tmpFile)
			delete tmpFile;
		if (tmpPath)
			delete tmpPath;
		return err;
	}

	while (true) {
		StringBase *line = ReadLine(&err);
		if (err < 0) {
			m_lastError = err;
			if (line)
				delete line;
			delete resp;
			if (tag) {
				delete tag;
				tag = NULL;
			}
			if (lenStr)
				delete lenStr;
			if (cmd)
				delete cmd;
			if (tmpFile)
				delete tmpFile;
			if (tmpPath)
				delete tmpPath;
			return err;
		}
		if (!line)
			break;

		if (line->StartsWith(tag->GetString(), 0)) {
			if (line->StartsWith("OK", tag->GetLength())) {
				IbisInteger *uid = ParseAppendUid(line);
				if (uid) {
					StringBase *uidStr = StringBase::ValueOf(uid->value);
					if (outAppendUid) {
						outAppendUid->Clear();
						outAppendUid->Append(uidStr->GetString(), -1);
					}
					if (uidStr)
						delete uidStr;
				}
				m_lastError = 0;
				if (uid)
					delete uid;
				delete line;
				delete resp;
				if (tag) {
					delete tag;
					tag = NULL;
				}
				if (lenStr)
					delete lenStr;
				if (cmd)
					delete cmd;
				if (tmpFile)
					delete tmpFile;
				if (tmpPath)
					delete tmpPath;
				return 0;
			}
			SetServerMessage(tag->GetString(), s_imapErrorTags, line);
			m_lastError = (int)0x80106A11;
			delete line;
			delete resp;
			if (tag) {
				delete tag;
				tag = NULL;
			}
			if (lenStr)
				delete lenStr;
			if (cmd)
				delete cmd;
			if (tmpFile)
				delete tmpFile;
			if (tmpPath)
				delete tmpPath;
			return (int)0x80106A11;
		}
		delete line;
	}

	delete resp;
	if (tag) {
		delete tag;
		tag = NULL;
	}
	if (lenStr)
		delete lenStr;
	if (cmd)
		delete cmd;
	if (tmpFile)
		delete tmpFile;
	if (tmpPath)
		delete tmpPath;
	return (int)0x80106A13;
}

IbisHashtable<IbisInteger, IbisInteger> *ImapProtocol::ParseCopyUid(const char *destMailbox, const StringBase *line)
{
	(void)destMailbox;
	int start = line->IndexOf("[COPYUID ", 0);
	if (start < 0)
		return NULL;
	int end = line->IndexOf("]", start);
	if (end < 0)
		return NULL;

	StringBase *sub = line->Substring(start + 9, end);
	if (!sub)
		return NULL;

	IbisVector *parts = sub->Split(" ");
	if (!parts) {
		delete sub;
		return NULL;
	}

	if (parts->GetCount() != 3) {
		delete parts;
		delete sub;
		return NULL;
	}

	IbisPointerVector<IbisInteger> *srcUids = new IbisPointerVector<IbisInteger>(false, true);
	StringBase *srcSetStr = (StringBase *)parts->GetAt(1);
	IbisVector *srcTokens = srcSetStr->Split(",");
	if (!srcTokens) {
		if (srcUids)
			delete srcUids;
		delete parts;
		delete sub;
		return NULL;
	}

	for (int i = 0; i < srcTokens->GetCount(); ++i) {
		StringBase *tok = (StringBase *)srcTokens->GetAt(i);
		if (!tok || tok->GetLength() == 0)
			continue;
		if (tok->IndexOf(":", 0) >= 0) {
			IbisVector *range = tok->Split(":");
			if (!range) {
				delete srcTokens;
				if (srcUids)
					delete srcUids;
				delete parts;
				delete sub;
				return NULL;
			}
			if (range->GetCount() != 2) {
				delete range;
				delete srcTokens;
				if (srcUids)
					delete srcUids;
				delete parts;
				delete sub;
				return NULL;
			}
			StringBase *fromStr = (StringBase *)range->GetAt(0);
			StringBase *toStr = (StringBase *)range->GetAt(1);
			int fromVal = fromStr ? IbisInteger::ParseInt(fromStr->GetString(), -1) : 0;
			int toVal = toStr ? IbisInteger::ParseInt(toStr->GetString(), -1) : fromVal;
			for (int u = fromVal; u <= toVal; ++u)
				srcUids->Add(new IbisInteger(u));
			delete range;
		} else {
			int u = IbisInteger::ParseInt(tok->GetString(), -1);
			srcUids->Add(new IbisInteger(u));
		}
	}

	IbisHashtable<IbisInteger, IbisInteger> *uidMap = new IbisHashtable<IbisInteger, IbisInteger>();
	StringBase *dstSetStr = (StringBase *)parts->GetAt(2);
	IbisVector *dstTokens = dstSetStr->Split(",");
	delete srcTokens;
	if (!dstTokens) {
		if (uidMap)
			delete uidMap;
		if (srcUids)
			delete srcUids;
		delete parts;
		delete sub;
		return NULL;
	}

	int srcIdx = 0;
	for (int i = 0; i < dstTokens->GetCount(); ++i) {
		StringBase *tok = (StringBase *)dstTokens->GetAt(i);
		if (!tok || tok->GetLength() == 0)
			continue;
		if (tok->IndexOf(":", 0) >= 0) {
			IbisVector *range = tok->Split(":");
			if (!range) {
				if (uidMap)
					delete uidMap;
				delete dstTokens;
				if (srcUids)
					delete srcUids;
				delete parts;
				delete sub;
				return NULL;
			}
			if (range->GetCount() != 2) {
				delete range;
				if (uidMap)
					delete uidMap;
				delete dstTokens;
				if (srcUids)
					delete srcUids;
				delete parts;
				delete sub;
				return NULL;
			}
			StringBase *fromStr = (StringBase *)range->GetAt(0);
			StringBase *toStr = (StringBase *)range->GetAt(1);
			int fromVal = IbisInteger::ParseInt(fromStr->GetString(), -1);
			int toVal = IbisInteger::ParseInt(toStr->GetString(), -1);
			for (int u = fromVal; u <= toVal; ++u) {
				IbisInteger *key = new IbisInteger(srcUids->GetAt(srcIdx)->value);
				IbisInteger *val = new IbisInteger(u);
				uidMap->Put(key, val);
				++srcIdx;
			}
			delete range;
		} else {
			IbisInteger *key = new IbisInteger(srcUids->GetAt(srcIdx)->value);
			IbisInteger *val = new IbisInteger(IbisInteger::ParseInt(tok->GetString(), -1));
			uidMap->Put(key, val);
			++srcIdx;
		}
	}

	delete dstTokens;
	if (srcUids)
		delete srcUids;
	delete parts;
	delete sub;
	return uidMap;
}

int ImapProtocol::UidCopy(const char *mailbox, const char *uidSet, const char *destMailbox,
                          IbisHashtable<IbisInteger, IbisInteger> **outUidMap, bool useLock)
{
	IbisScopedLock lock(NULL);
	if (useLock)
		lock = IbisScopedLock(g_env.m_receiveProtocolMutex);

	if (!uidSet || !destMailbox)
		return 1;
	if (!mailbox || email_strlen(mailbox) == 0)
		return (int)0x80106A92;

	if (!m_selectedMailbox->GetString() || m_selectedMailbox->GetLength() == 0 ||
	    email_strcasecmp(m_selectedMailbox->GetString(), mailbox) != 0) {
		int selErr = 0;
		ImapSelectResult *sel = SelectMailbox(mailbox, &selErr);
		if (selErr < 0) {
			if (sel)
				delete sel;
			return selErr;
		}
		if (sel)
			delete sel;
	}

	StringBase *cmd = new StringBase();
	char tagBuf[8];
	m_tagCounter = (unsigned char)(m_tagCounter + 1);
	sceClibSnprintf(tagBuf, sizeof(tagBuf), "IBIS%02X ", m_tagCounter);
	tagBuf[7] = '\0';

	StringBase *tag = new StringBase(tagBuf, -1);
	cmd->Append(tag);
	cmd->Append("UID COPY ", -1);
	cmd->Append(uidSet, -1);
	cmd->Append(" \"", -1);
	cmd->Append(destMailbox, -1);
	cmd->Append("\"", -1);

	int err = SendLine(cmd->GetString(), -1, false);
	if (err != 0) {
		m_lastError = err;
		if (tag)
			delete tag;
		if (cmd)
			delete cmd;
		return 0;
	}

	err = WaitResponse();
	if (err < 0) {
		m_lastError = err;
		if (tag)
			delete tag;
		if (cmd)
			delete cmd;
		return 0;
	}

	IbisPointerVector<StringBase> *lines = new IbisPointerVector<StringBase>(false, true);

	while (true) {
		int readErr = 0;
		StringBase *line = ReadLine(&readErr);
		if (readErr < 0) {
			m_lastError = readErr;
			if (line)
				delete line;
			if (lines)
				delete lines;
			if (tag)
				delete tag;
			if (cmd)
				delete cmd;
			return 0;
		}
		if (!line)
			break;

		if (line->StartsWith(tag->GetString(), 0)) {
			if (line->StartsWith("OK", tag->GetLength())) {
				IbisHashtable<IbisInteger, IbisInteger> *uidMap = ParseCopyUid(destMailbox, line);
				if (uidMap)
					*outUidMap = uidMap;
				m_lastError = 0;
				delete line;
				if (lines)
					delete lines;
				if (tag)
					delete tag;
				if (cmd)
					delete cmd;
				return 0;
			}
			SetServerMessage(tag->GetString(), s_imapErrorTags, line);
			m_lastError = (int)0x80106A11;
			delete line;
			if (lines)
				delete lines;
			if (tag)
				delete tag;
			if (cmd)
				delete cmd;
			return (int)0x80106A11;
		}
		delete line;
	}

	if (lines)
		delete lines;
	if (tag)
		delete tag;
	if (cmd)
		delete cmd;
	return (int)0x80106A13;
}

void ImapListInputStream::Close()
{
	if (m_protocol) {
		m_protocol->ResetResponseBuffer();
		m_protocol = NULL;
	}
}

ImapListInputStream::~ImapListInputStream()
{
	Close();
	if (m_tag) {
		delete m_tag;
		m_tag = NULL;
	}
}

void ImapListInputStream::ParseListLine(const StringBase *line, ImapListEntry *outEntry)
{
	const char *str = line->GetString();
	int len = line->GetLength();
	IbisPointerVector<StringBase> *tokens = new IbisPointerVector<StringBase>(false, true);

	int state = 0;
	int tokenStart = 0;
	for (int i = 0; i < len; ++i) {
		char ch = str[i];
		if (state == 0) {
			if (ch != ' ') {
				if (ch == '"') {
					state = 2;
					tokenStart = i + 1;
				} else if (ch == '(') {
					state = 3;
					tokenStart = i + 1;
				} else {
					state = 1;
					tokenStart = i;
				}
			}
		} else if (state == 1) {
			if (ch == ' ' || ch == '\r') {
				tokens->Add(new StringBase(str + tokenStart, i - tokenStart));
				state = 0;
			}
		} else if (state == 2) {
			if (ch == '\\') {
				++i;
			} else if (ch == '"') {
				tokens->Add(new StringBase(str + tokenStart, i - tokenStart));
				state = 4;
			}
		} else if (state == 3) {
			if (ch == ')') {
				tokens->Add(new StringBase(str + tokenStart, i - tokenStart));
				state = 4;
			}
		} else {
			if (ch == ' ')
				state = 0;
		}
	}

	outEntry->attributes = new StringBase(tokens->GetAt(2));
	outEntry->delimiter = new StringBase(tokens->GetAt(3));
	outEntry->name = new StringBase(tokens->GetAt(4));

	if (tokens)
		delete tokens;
}

ImapListEntry *ImapListInputStream::ReadListEntry(int *outError)
{
	if (!m_protocol || !m_tag || m_tag->GetLength() == 0)
		return NULL;

	int lineLen = m_protocol->WaitLine();
	if (lineLen == 0) {
		*outError = (int)0x80106A14;
		return NULL;
	}
	if (lineLen > 1024) {
		*outError = (int)0x80106A13;
		return NULL;
	}

	char buf[1024];
	SceSize n = m_protocol->ReadResponse(buf, (SceSize)lineLen);
	if (n == 0) {
		*outError = (int)0x80106A13;
		return NULL;
	}

	StringBase *line = new StringBase(buf, (int)n);
	if (line->StartsWith(m_tag->GetString(), 0)) {
		if (line->IndexOf("OK", m_tag->GetLength()) >= 0) {
			*outError = 0;
			if (line)
				delete line;
			return NULL;
		}
		m_protocol->SetServerMessage(m_tag->GetString(), s_imapErrorTags, line);
		*outError = (int)0x80106A11;
		if (line)
			delete line;
		return NULL;
	}

	ImapListEntry *entry = new ImapListEntry();
	ParseListLine(line, entry);
	if ((SceUInt32)entry->name->GetLength() <= g_env.m_maxFolderPathLength) {
		if (line)
			delete line;
		return entry;
	}

	*outError = (int)0x80106ABC;
	if (entry)
		delete entry;
	if (line)
		delete line;
	return NULL;
}

void ImapFetchInputStream::Close()
{
	if (m_protocol) {
		m_protocol->ResetResponseBuffer();
		m_protocol = NULL;
	}
}

__attribute__((noinline)) ImapFetchInputStream::~ImapFetchInputStream()
{
	Close();
	if (m_tag) {
		delete m_tag;
		m_tag = NULL;
	}
	if (m_preview) {
		delete m_preview;
		m_preview = NULL;
	}
}

StringBase *ImapFetchInputStream::ReadLiteralString(int length, int *outError)
{
	StringBase *res = new StringBase();
	int toRead = length;
	if (toRead > 256)
		toRead = 256;

	int avail = m_protocol->WaitAvailable();
	if (avail == 0) {
		*outError = (int)0x80106A14;
		if (res)
			delete res;
		return NULL;
	}
	if (toRead > avail)
		toRead = avail;

	char chunk[256];
	while (res->GetLength() < length) {
		int n = (int)m_protocol->ReadResponse(chunk, (SceSize)toRead);
		if (n > 0)
			res->Append(chunk, n);

		toRead = length - res->GetLength();
		if (toRead > 256)
			toRead = 256;

		avail = m_protocol->WaitAvailable();
		if (avail == 0) {
			*outError = (int)0x80106A14;
			if (res)
				delete res;
			return NULL;
		}
		if (toRead > avail)
			toRead = avail;
	}

	return res;
}

__attribute__((noinline)) ImapLiteralInputStream::ImapLiteralInputStream(ImapProtocol *protocol, int length)
	: m_protocol(protocol)
	, m_length(length)
	, m_readBytes(0)
{
}

void ImapLiteralInputStream::Close()
{
	if (m_protocol)
		m_protocol = NULL;
}

ImapLiteralInputStream::~ImapLiteralInputStream()
{
	Close();
}

int ImapLiteralInputStream::Read(char *buffer, int offset, int length)
{
	if (!buffer)
		return 0;
	if (m_readBytes >= m_length)
		return 0;

	int avail = m_protocol->WaitAvailable();
	if (avail <= 0)
		return avail;

	int toRead = (length < avail) ? length : avail;
	int remaining = m_length - m_readBytes;
	if (toRead > remaining)
		toRead = remaining;

	int n = (int)m_protocol->ReadResponse(buffer + offset, (SceSize)toRead);
	m_readBytes += n;
	return n;
}

int ImapLiteralInputStream::Read()
{
	if (m_readBytes >= m_length)
		return -1;

	int avail = m_protocol->WaitAvailable();
	if (avail < 0)
		return avail;

	char ch;
	int n = (int)m_protocol->ReadResponse(&ch, 1);
	if (n == 0)
		return -1;
	if (n < 0)
		return n;

	++m_readBytes;
	return (unsigned char)ch;
}

ImapBodyStructureTokenizer::ImapBodyStructureTokenizer(IbisPushbackInputStream *stream)
	: m_stream(stream)
	, m_buf(NULL)
	, m_bufCap(0)
	, m_bufPos(0)
	, m_bufLen(0)
{
}

ImapBodyStructureTokenizer::~ImapBodyStructureTokenizer()
{
	m_stream = NULL;
	delete[] m_buf;
}

StringBase *ImapBodyStructureTokenizer::NextToken()
{
	StringBase *token = new StringBase("", -1);
	if (!m_stream)
		return NULL;

	char *buffer = m_buf;
	if (buffer == NULL) {
		for (int attempt = 0; attempt < 5 && buffer == NULL; ++attempt) {
			delete[] buffer;
			int size = 78 >> attempt;
			buffer = new char[size];
			m_bufCap = size;
			m_buf = buffer;
		}
		if (buffer == NULL)
			return NULL;
	}

	bool inQuote = false;
	for (;;) {
		int position = m_bufPos;
		if (position == m_bufLen) {
			int count = m_stream->Read(buffer, 0, m_bufCap);
			if (count <= 0)
				return token;
			m_bufPos = 0;
			position = 0;
			m_bufLen = count;
			buffer = m_buf;
		}
		char ch = buffer[position];
		if (ch < 0)
			return token;
		const int nextPosition = position + 1;
		m_bufPos = nextPosition;
		if (ch < 32 || ch > 126)
			continue;

		if (ch == '"') {
			if (inQuote)
				return token;
			inQuote = true;
		} else if (inQuote) {
			token->Append(ch);
			buffer = m_buf;
		} else if (ch == '(' || ch == ')') {
			if (token->GetLength() == 0) {
				token->Append(ch);
			} else if (nextPosition > 0) {
				m_bufPos = position;
			} else {
				m_stream->Unread(1);
			}
			return token;
		} else if (ch == ' ') {
			if (token->GetLength() != 0)
				return token;
		} else {
			token->Append(ch);
			buffer = m_buf;
		}
	}
}

StringBase *ImapFetchInputStream::ReadToken(StringBase **line, int *position, bool splitLists,
					    int *error)
{
	*error = 0;
	if (*line == NULL || *position < 0 || *position >= (*line)->GetLength())
		return NULL;

	const char *text = (*line)->GetString();
	int length = (*line)->GetLength();
	int cursor = *position;
	IbisAutoPtr<StringBase> token(new StringBase());
	int depth = 0;
	int literalStart = -1;
	bool quoted = false;
	bool started = false;

	while (cursor < length) {
		char ch = text[cursor];
		if (literalStart >= 0) {
			if (ch == '}' && cursor == length - 1 && literalStart + 1 < cursor) {
				int size = IbisInteger::ParseInt(text + literalStart, cursor - literalStart);
				if (size > 102400) {
					*error = 0;
					return NULL;
				}
				IbisAutoPtr<StringBase> literal(ReadLiteralString(size, error));
				if (*error < 0)
					return NULL;
				if (depth && !literal->StartsWith("\""))
					token->Append("\"", -1);
				token->Append(literal.Get());
				if (depth && !literal->EndsWith("\""))
					token->Append("\"", -1);
				*position = 0;
				(*line)->Clear();
				IbisAutoPtr<StringBase> next(m_protocol->ReadLine(error));
				if (*error < 0 || next.Get() == NULL)
					return NULL;
				(*line)->Append(next->GetString(), -1);
				if (!depth)
					return token.Release();
				length = (*line)->GetLength();
				if (length <= 0)
					return NULL;
				text = (*line)->GetString();
				literalStart = -1;
				cursor = 0;
				continue;
			}
			if (ch < '0' || ch > '9') {
				for (int i = literalStart - 1; i <= cursor; i++)
					token->Append(text[i]);
				literalStart = -1;
			}
		} else if (!started) {
			if (ch != ' ') {
				started = true;
				if (ch == '{') {
					literalStart = cursor + 1;
				} else {
					token->Append(ch);
					if (ch == '(' && !splitLists)
						depth++;
					else if (ch == '(' || ch == ')') {
						*position = cursor + 1;
						return token.Release();
					}
					quoted = ch == '"';
				}
			}
		} else if (quoted) {
			token->Append(ch);
			if (ch == '"')
				quoted = false;
		} else if (depth) {
			if (ch == '{') {
				literalStart = cursor + 1;
			} else {
				token->Append(ch);
				if (ch == '(')
					depth++;
				else if (ch == ')' && --depth == 0) {
					*position = cursor + 1;
					return token.Release();
				}
				quoted = ch == '"';
			}
		} else if (ch == ' ' || ch == '(' || ch == ')' || ch == '{') {
			*position = cursor + (ch == ' ');
			return token.Release();
		} else {
			token->Append(ch);
			quoted = ch == '"';
		}
		cursor++;
	}
	*position = length;
	return token.Release();
}

__attribute__((noinline)) ImapFetchResponse::ImapFetchResponse()
	: seqNum(0)
	, uid(NULL)
	, flags(NULL)
	, header(NULL)
	, body(NULL)
{
}

template <>
__attribute__((noinline)) IbisAutoPtr<ImapFetchResponse>::~IbisAutoPtr()
{
	if (m_ptr) {
		delete m_ptr;
		m_ptr = NULL;
	}
}

ImapFetchResponse *ImapFetchInputStream::ReadFetchResponse(int *outError)
{
	if (!m_protocol || !m_tag || m_tag->GetLength() == 0)
		return NULL;

	int status = 0;
	for (;;) {
		IbisAutoPtr<StringBase> line(m_protocol->ReadLine(&status));
		if (status < 0) {
			*outError = status;
			return NULL;
		}
		if (!line) {
			*outError = 0;
			return NULL;
		}
		if (line->StartsWith(m_tag->GetString(), 0)) {
			if (line->IndexOf("OK", m_tag->GetLength()) >= 0) {
				*outError = 0;
				return NULL;
			}
			m_protocol->SetServerMessage(m_tag->GetString(), s_imapErrorTags, line);
			*outError = static_cast<int>(0x80106A11u);
			return NULL;
		}
		if (!m_protocol->IsUntaggedLine(line))
			continue;

		int position = 0;
		IbisAutoPtr<StringBase> marker(ReadToken(line.GetAddress(), &position, false, &status));
		if (status < 0 || !marker || !marker->Equals("*", -1)) {
			*outError = static_cast<int>(0x80106A13u);
			return NULL;
		}
		IbisAutoPtr<StringBase> sequence(ReadToken(line.GetAddress(), &position, false, &status));
		if (status < 0) {
			*outError = static_cast<int>(0x80106A13u);
			return NULL;
		}
		if (!sequence || !sequence->IsNumeric())
			continue;

		IbisAutoPtr<StringBase> command(ReadToken(line.GetAddress(), &position, false, &status));
		if (status < 0) {
			*outError = static_cast<int>(0x80106A13u);
			return NULL;
		}
		if (!command || !command->EqualsIgnoreCase("FETCH", -1))
			continue;

		IbisAutoPtr<ImapFetchResponse> response(new ImapFetchResponse());
		response->seqNum = IbisInteger::ParseInt(sequence->GetString(), -1);
		IbisAutoPtr<StringBase> key(new StringBase());
		int state = 0;
		bool splitLists = true;
		for (;;) {
			IbisAutoPtr<StringBase> tok(ReadToken(line.GetAddress(), &position, splitLists, &status));
			if (status < 0) {
				*outError = status;
				return NULL;
			}
			if (!tok) {
				*outError = 0;
				return response.Release();
			}
			switch (state) {
			case 0:
				if (!tok->Equals("(", -1))
					return response.Release();
				state = 1;
				splitLists = false;
				break;
			case 1:
				if (tok->Equals(")", -1))
					return response.Release();
				key->Clear();
				key->Append(tok->GetString(), -1);
				state = 2;
				break;
			case 2:
				if (command->Equals(")", -1))
					return response.Release();
				if (key->Equals("UID", -1)) {
					delete response->uid;
					response->uid = tok.Release();
				} else if (key->Equals("FLAGS", -1)) {
					delete response->flags;
					response->flags = tok.Release();
				} else if (key->Equals("RFC822.HEADER", -1)) {
					delete response->header;
					response->header = tok.Release();
				} else if (key->Equals("BODY", -1)) {
					delete response->body;
					response->body = tok.Release();
				} else if (key->Equals("BODYSTRUCTURE", -1)) {
					delete response->body;
					response->body = tok.Release();
				}
				state = 1;
				break;
			default:
				break;
			}
		}
	}
}

StringBase *ImapFetchInputStream::WriteFetchBody(const char *path, const char *encoding,
						 int *downloadState, RequestBase *, int,
						 SceUInt32, bool capturePreview, int *error)
{
	if (!m_protocol || !m_tag || m_tag->GetLength() == 0)
		return NULL;

	enum {
		kChunkSize = 0x8000,
		kPreviewSize = 0x2000
	};
	IbisAutoPtr<StringBase> result(new StringBase());
	int status = 0;
	for (;;) {
		IbisAutoPtr<StringBase> line(m_protocol->ReadLine(&status));
		if (status < 0 || !line) {
			*error = status < 0 ? status : 0;
			return NULL;
		}
		if (line->StartsWith(m_tag->GetString(), 0)) {
			if (line->IndexOf("OK", m_tag->GetLength()) >= 0) {
				*error = 0;
				return result.Release();
			}
			m_protocol->SetServerMessage(m_tag->GetString(), s_imapErrorTags, line);
			*error = static_cast<int>(0x80106A11u);
			return NULL;
		}
		if (!m_protocol->IsUntaggedLine(line))
			continue;

		int position = 0;
		IbisAutoPtr<StringBase> marker(ReadToken(line.GetAddress(), &position, false, &status));
		if (status < 0 || !marker || !marker->Equals("*", -1)) {
			*error = static_cast<int>(0x80106A13u);
			return NULL;
		}
		IbisAutoPtr<StringBase> sequence(ReadToken(line.GetAddress(), &position, false, &status));
		if (status < 0) {
			*error = static_cast<int>(0x80106A13u);
			return NULL;
		}
		if (!sequence || !sequence->IsNumeric())
			continue;

		IbisAutoPtr<StringBase> command(ReadToken(line.GetAddress(), &position, false, &status));
		if (status < 0) {
			*error = static_cast<int>(0x80106A13u);
			return NULL;
		}
		if (!command || !command->EqualsIgnoreCase("FETCH", -1))
			continue;

		IbisAutoPtr<StringBase> bodyPrefix(new StringBase("BODY", -1));
		IbisAutoPtr<StringBase> opening(ReadToken(line.GetAddress(), &position, true, &status));
		if (status < 0 || !opening) {
			*error = status < 0 ? status : static_cast<int>(0x80106A14u);
			return NULL;
		}
		if (!opening->Equals("(", -1)) {
			*error = 0;
			return NULL;
		}
		opening.Reset(NULL);

		bool skipValue = false;
		bool wroteBody = false;
		for (;;) {
			IbisAutoPtr<StringBase> name(ReadToken(line.GetAddress(), &position, false, &status));
			if (status < 0 || !name) {
				*error = status < 0 ? status : static_cast<int>(0x80106A14u);
				return NULL;
			}
			if (name->Equals(")", -1)) {
				*error = 0;
				if (!wroteBody)
					return NULL;
				break;
			}
			if (skipValue) {
				skipValue = false;
				continue;
			}

			IbisAutoPtr<StringBase> bodyName(name->ToUpperCase());
			if (!bodyName->StartsWith(bodyPrefix->GetString(), 0)) {
				skipValue = true;
				continue;
			}

			IbisFile *file = new IbisFile(path, false);
			IbisAutoPtr<BufferedOutputStream> output(
				new BufferedOutputStream(new FileOutputStream(file, true), true));
			const SceUInt32 existingSize = static_cast<SceUInt32>(file->GetTotalSize());
			const int end = line->GetLength() - 1;
			IbisAutoPtr<StringBase> literalSize;
			if (position < end - 1 && line->CharAt(position) == '{' && line->CharAt(end) == '}')
				literalSize.Reset(line->Substring(position + 1, end));

			const bool literal = literalSize && literalSize->IsNumeric();
			int literalLength = 0;
			IbisAutoPtr<StringBase> value;
			if (literal) {
				literalLength = IbisInteger::ParseInt(literalSize->GetString(), -1);
			} else {
				literalSize.Reset(NULL);
				value.Reset(ReadToken(line.GetAddress(), &position, false, &status));
				if (value && value->GetLength() > 1 && value->CharAt(0) == '"' &&
				    value->CharAt(value->GetLength() - 1) == '"')
					value->Clear();
				if (status < 0 || !value) {
					output->Close();
					*error = status < 0 ? status : 0;
					return NULL;
				}
			}

			const bool base64 = email_strcasecmp(encoding, "BASE64") == 0;
			const bool quotedPrintable = !base64 &&
				email_strcasecmp(encoding, "QUOTED-PRINTABLE") == 0;
			IbisAutoPtr<IbisPushbackInputStream> encoded;
			IbisAutoPtr<IbisInputStream> input;
			if (literal) {
				if (base64 || quotedPrintable) {
					encoded.Reset(new BufferedInputStream(
						new ImapLiteralInputStream(m_protocol, literalLength),
						base64 ? 5 : 2, true));
				} else {
					input.Reset(new ImapLiteralInputStream(m_protocol, literalLength));
				}
			} else {
				encoded.Reset(new ByteArrayInputStream(value->GetString(), 0,
								       value->GetLength(), false));
			}

			if (base64) {
				IbisAutoPtr<Base64Decoder> decoder(new Base64Decoder(encoded));
				input.Reset(decoder->GetInputStream());
			} else if (quotedPrintable) {
				IbisAutoPtr<QuotedPrintableDecoder> decoder(new QuotedPrintableDecoder(encoded));
				input.Reset(decoder->GetInputStream(false));
			} else if (!literal) {
				input.Reset(encoded.Release());
			}

			char *chunk = static_cast<char *>(emailMalloc(kChunkSize));
			char *preview = NULL;
			if (literal && capturePreview) {
				preview = new char[kPreviewSize];
				email_memset(preview, 0, kPreviewSize);
			}
			int previewLength = 0;
			int totalWritten = 0;
			int writeError = 0;
			bool truncated = false;
			for (;;) {
				int count = input->Read(chunk, 0, kChunkSize);
				if (count <= 0 || (literal && totalWritten >= literalLength))
					break;
				if (truncated)
					continue;
				if (literal && count > literalLength - totalWritten)
					count = literalLength - totalWritten;
				const int available = static_cast<int>(g_env.m_maxCacheSize -
					static_cast<SceUInt32>(totalWritten) - (literal ? existingSize : 0));
				if (count > available) {
					truncated = true;
					count = available;
				}
				if (count <= 0)
					continue;

				int written = 0;
				while (written < count) {
					const int bytes = output->Write(chunk, written, count - written);
					if (bytes < 0) {
						writeError = bytes;
						break;
					}
					written += bytes;
					totalWritten += bytes;
				}
				if (writeError < 0)
					break;
				if (preview && previewLength < kPreviewSize) {
					if (count > kPreviewSize - previewLength)
						count = kPreviewSize - previewLength;
					email_memcpy(&preview[previewLength], chunk, count);
					previewLength += count;
				}
			}
			emailFree(chunk);
			output->Close();
			if (writeError < 0) {
				delete[] preview;
				*error = writeError;
				return NULL;
			}

			*downloadState = truncated ? -1 : 1;
			if (capturePreview) {
				if (literal) {
					delete m_preview;
					m_preview = new StringBase(preview, previewLength);
					delete[] preview;
				} else if (value->GetLength() > kPreviewSize) {
					m_preview = value->Substring(0, kPreviewSize);
				} else {
					m_preview = new StringBase(value->GetString(), -1);
				}
			}
			result->Clear();
			result->Append(bodyName->GetString(), -1);
			if (literal) {
				line.Reset(m_protocol->ReadLine(&status));
				position = 0;
			}
			wroteBody = true;
		}
	}
}

ImapBodyStructurePart::ImapBodyStructurePart()
	: mediaType(Other)
	, subtype(OtherSubtype)
	, mimeType(NULL)
	, parameters(NULL)
	, contentId(NULL)
	, description(NULL)
	, encoding(NULL)
	, octets(0)
	, lines(0)
	, flags(0)
	, section(NULL)
	, partType(0)
	, fileName(NULL)
	, filePath(NULL)
{
}

ImapBodyStructurePart::~ImapBodyStructurePart()
{
	if (mimeType) {
		delete mimeType;
		mimeType = NULL;
	}
	if (parameters) {
		delete parameters;
		parameters = NULL;
	}
	if (contentId) {
		delete contentId;
		contentId = NULL;
	}
	if (description) {
		delete description;
		description = NULL;
	}
	if (encoding) {
		delete encoding;
		encoding = NULL;
	}
	if (section) {
		delete section;
		section = NULL;
	}
	if (fileName) {
		delete fileName;
		fileName = NULL;
	}
	if (filePath) {
		delete filePath;
		filePath = NULL;
	}
}

ImapBodyStructurePart *ImapBodyStructureTokenizer::ReadPart(const StringBase *media)
{
	enum ParseState {
		Subtype = 101,
		Parameters,
		ContentId,
		Description,
		Encoding,
		Octets,
		Lines,
		Envelope,
		Md5,
		Disposition,
		Language,
		Location,
		Extensions,
		ParameterName = 1021,
		ParameterValue,
	};
	ImapBodyStructurePart *part = new ImapBodyStructurePart();
	part->parameters = new IbisHashtable<StringBase, StringBase>();
	if (media->EqualsIgnoreCase("TEXT") || media->EqualsIgnoreCase("NIL"))
		part->mediaType = ImapBodyStructurePart::Text;
	else if (media->EqualsIgnoreCase("IMAGE"))
		part->mediaType = ImapBodyStructurePart::Image;
	else if (media->EqualsIgnoreCase("MESSAGE"))
		part->mediaType = ImapBodyStructurePart::Message;
	else
		part->mediaType = ImapBodyStructurePart::Other;
	part->mimeType = media ? media->ToUpperCase() : new StringBase();

	IbisAutoPtr<StringBase> parameterName(new StringBase());
	ParseState state = Subtype;
	for (;;) {
		IbisAutoPtr<StringBase> token(NextToken());
		if (!token || token->GetLength() <= 0)
			break;
		switch (state) {
		case Subtype: {
			if (token->EqualsIgnoreCase("PLAIN") || token->EqualsIgnoreCase("NIL"))
				part->subtype = ImapBodyStructurePart::Plain;
			else if (token->EqualsIgnoreCase("HTML"))
				part->subtype = ImapBodyStructurePart::Html;
			else if (token->EqualsIgnoreCase("RFC822"))
				part->subtype = ImapBodyStructurePart::Rfc822;
			else if (token->EqualsIgnoreCase("GIF"))
				part->subtype = ImapBodyStructurePart::Gif;
			else if (token->EqualsIgnoreCase("JPEG") || token->EqualsIgnoreCase("JPG"))
				part->subtype = ImapBodyStructurePart::Jpeg;
			else
				part->subtype = token->EqualsIgnoreCase("PNG") ?
					ImapBodyStructurePart::Png : ImapBodyStructurePart::OtherSubtype;
			part->mimeType->Append("/", -1);
			IbisAutoPtr<StringBase> uppercase(token->ToUpperCase());
			part->mimeType->Append(uppercase->GetString(), -1);
			state = Parameters;
			break;
		}
		case Parameters:
			state = token->Equals("(") ? ParameterName : ContentId;
			break;
		case ParameterName:
			if (token->Equals(")")) {
				state = ContentId;
			} else {
				parameterName->Clear();
				IbisAutoPtr<StringBase> uppercase(token->ToUpperCase());
				parameterName->Append(uppercase->GetString(), -1);
				state = ParameterValue;
			}
			break;
		case ParameterValue:
			part->parameters->Put(parameterName->Trim(), token.Release());
			state = ParameterName;
			break;
		case ContentId:
			if (!token->EqualsIgnoreCase("NIL"))
				part->contentId = token.Release();
			state = Description;
			break;
		case Description:
			if (!token->EqualsIgnoreCase("NIL"))
				part->description = token.Release();
			state = Encoding;
			break;
		case Encoding:
			part->encoding = token->EqualsIgnoreCase("NIL") ? new StringBase("7BIT", -1) :
									  token->ToUpperCase();
			state = Octets;
			break;
		case Octets:
			part->octets = token->EqualsIgnoreCase("NIL") ? 0 : IbisInteger::ParseInt(token->GetString());
			if (part->mediaType == ImapBodyStructurePart::Text)
				state = Lines;
			else if (part->mediaType == ImapBodyStructurePart::Message &&
				 part->subtype == ImapBodyStructurePart::Rfc822)
				state = Envelope;
			else
				state = Md5;
			break;
		case Lines:
			part->lines = token->EqualsIgnoreCase("NIL") ? 0 : IbisInteger::ParseInt(token->GetString());
			state = Md5;
			break;
		case Envelope: {
			if (token->Equals(")"))
				return part;
			int depth = 1;
			do {
				IbisAutoPtr<StringBase> entry(NextToken());
				if (!entry || entry->GetLength() <= 0)
					return part;
				if (entry->Equals("("))
					++depth;
				else if (entry->Equals(")"))
					--depth;
			} while (depth > 0);
			IbisAutoPtr<StringBase> next(NextToken());
			state = next->Equals("(") ? Envelope : Md5;
			break;
		}
		case Md5:
			if (token->Equals(")"))
				return part;
			state = Disposition;
			break;
		case Disposition:
			if (token->Equals(")"))
				return part;
			if (token->Equals("(")) {
				int depth = 1;
				bool readValue = false;
				do {
					IbisAutoPtr<StringBase> entry(NextToken());
					if (!entry || entry->GetLength() <= 0)
						return part;
					if (entry->Equals("(")) {
						++depth;
						readValue = false;
					} else if (entry->Equals(")")) {
						--depth;
						readValue = false;
					} else if (readValue) {
						part->parameters->Put(parameterName->Trim(), entry.Release());
						readValue = false;
					} else {
						parameterName->Clear();
						IbisAutoPtr<StringBase> uppercase(entry->ToUpperCase());
						parameterName->Append(uppercase->GetString(), -1);
						readValue = true;
					}
				} while (depth > 0);
			} else {
				token->EqualsIgnoreCase("NIL");
			}
			state = Language;
			break;
		case Language:
		case Location:
		case Extensions:
			if (token->Equals(")"))
				return part;
			if (state == Language)
				state = Location;
			else
				state = Extensions;
			break;
		}
	}
	return part;
}

int ImapBodyStructureTokenizer::ReadParts(IbisPointerVector<ImapBodyStructurePart> *parts,
					  const StringBase *section, int *plainIndex, int *htmlIndex)
{
	int alternativeStart = -1;
	int childNumber = 1;
	bool multipart = false;
	for (;;) {
		IbisAutoPtr<StringBase> token(NextToken());
		if (!token || token->GetLength() <= 0)
			return 0;
		IbisAutoPtr<StringBase> type(token->ToUpperCase());
		token.Reset(NULL);
		if (type->Equals(")"))
			return 0;

		if (type->Equals("(")) {
			if (!multipart) {
				multipart = true;
				alternativeStart = parts->GetCount();
			}
			IbisAutoPtr<StringBase> childSection(new StringBase());
			IbisAutoPtr<StringBase> child(StringBase::ValueOf(childNumber));
			if (section && section->GetLength() > 0) {
				childSection->Append(section->GetString(), -1);
				childSection->Append(".", -1);
			}
			childSection->Append(child.Get());
			int ret = ReadParts(parts, childSection.Get(), plainIndex, htmlIndex);
			if (ret < 0)
				return ret;
			++childNumber;
			continue;
		}

		if (!multipart) {
			ImapBodyStructurePart *part = ReadPart(type.Get());
			if (!part)
				return 0;
			if (*plainIndex == -1 && *htmlIndex == -1 &&
			    part->mediaType == ImapBodyStructurePart::Text) {
				if (part->subtype == ImapBodyStructurePart::Plain)
					*plainIndex = parts->GetCount();
				else if (part->subtype == ImapBodyStructurePart::Html)
					*htmlIndex = parts->GetCount();
			}
			part->section = new StringBase();
			if (section && section->GetLength() > 0) {
				part->section->Append(section->GetString(), -1);
			} else {
				IbisAutoPtr<StringBase> index(StringBase::ValueOf(childNumber));
				part->section->Append(index.Get());
			}
			parts->InsertAt(parts->GetCount(), part);
			return 0;
		}

		if (type->EqualsIgnoreCase("ALTERNATIVE")) {
			if (alternativeStart > *htmlIndex) {
				if (alternativeStart <= *plainIndex) {
					for (int i = alternativeStart; i < parts->GetCount(); ++i) {
						if (parts->GetAt(i)->mediaType == ImapBodyStructurePart::Text &&
						    parts->GetAt(i)->subtype == ImapBodyStructurePart::Html)
							*htmlIndex = i;
						parts->GetAt(i)->flags |= 1u;
					}
				}
			} else {
				for (int i = alternativeStart; i < parts->GetCount(); ++i) {
					if (parts->GetAt(i)->mediaType == ImapBodyStructurePart::Text &&
					    parts->GetAt(i)->subtype == ImapBodyStructurePart::Plain)
						*plainIndex = i;
					parts->GetAt(i)->flags |= 1u;
				}
			}
		}

		bool firstExtension = true;
		for (;;) {
			IbisAutoPtr<StringBase> extension(NextToken());
			if (!extension || extension->GetLength() <= 0 || extension->Equals(")"))
				return 0;
			if (firstExtension && extension->Equals("(")) {
				int depth = 1;
				do {
					IbisAutoPtr<StringBase> entry(NextToken());
					if (!entry || entry->GetLength() <= 0)
						return -1;
					if (entry->Equals("("))
						++depth;
					else if (entry->Equals(")"))
						--depth;
				} while (depth > 0);
			}
			firstExtension = false;
		}
	}
}

IbisPointerVector<ImapBodyStructurePart> *ImapBodyStructureTokenizer::ReadRootParts(
	int *plainIndex, int *htmlIndex)
{
	IbisAutoPtr<IbisPointerVector<ImapBodyStructurePart> > parts(
		new IbisPointerVector<ImapBodyStructurePart>(false, true));
	IbisAutoPtr<StringBase> opening(NextToken());
	if (!opening->Equals("("))
		return NULL;
	if (ReadParts(parts.Get(), NULL, plainIndex, htmlIndex) < 0)
		return NULL;
	return parts.Release();
}

IbisPointerVector<ImapBodyStructurePart> *ImapBodyStructureTokenizer::ReadBodyStructure(
	int *plainIndex, int *htmlIndex)
{
	return ReadRootParts(plainIndex, htmlIndex);
}
