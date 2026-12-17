#include "ProtocolBase.h"
#include "SslSocket.h"
#include "../IbisMailEngine/PRXMain.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/System.h"
#include "../Utility/File.h"
#include "../Utility/FileInputStream.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/Mac.h"
#include "../Utility/MessageDigest.h"

ProtocolBase::ProtocolBase(const char *host, int port, const char *user, const char *password)
	: IbisThread(g_env.m_receiveThread.name->GetString(),
		     g_env.m_receiveThread.stackSize,
		     g_env.m_receiveThread.priority,
		     g_env.m_receiveThread.cpuMask)
{
	m_socket = NULL;
	m_responseBuffer = g_env.m_responseBufferStream;
	m_serverMessage = NULL;
	m_responseMutex = new IbisMutex("SceEmailEngineResponse");
	m_host = new StringBase(host, -1);
	m_user = new StringBase(user, -1);
	m_password = new StringBase(password, -1);
	m_securityType = 0;
	m_port = port;
	m_authenticated = false;
	m_isPlainMode = false;
	m_lastSendTime = 0;
	m_lastRecvTime = 0;
	m_lastError = 0;
	m_recvStopped = false;
}

void ProtocolBase::Disconnect()
{
	IbisScopedLock lock(m_responseMutex);
	if (m_socket) {
		m_socket->Abort();
		Stop();
		Join();
		m_socket->Close();
		if (m_socket) {
			delete m_socket;
			m_socket = NULL;
		}
	}
}

ProtocolBase::~ProtocolBase()
{
	Disconnect();
	m_responseBuffer->Reset();
	if (m_socket) {
		delete m_socket;
		m_socket = NULL;
	}
	if (m_serverMessage) {
		delete m_serverMessage;
		m_serverMessage = NULL;
	}
	if (m_responseMutex) {
		delete m_responseMutex;
		m_responseMutex = NULL;
	}
	if (m_host) {
		delete m_host;
		m_host = NULL;
	}
	if (m_user) {
		delete m_user;
		m_user = NULL;
	}
	if (m_password) {
		delete m_password;
		m_password = NULL;
	}
}

void ProtocolBase::Cancel()
{
}

int ProtocolBase::ConnectStartTls(SocketEventListener *listener, int recvTimeout, int sendTimeout,
				  int resolverTimeout, int resolverRetry)
{
	m_socket = new IbisSslSocket(listener);
	if (!m_socket)
		return static_cast<int>(0x80106A04u);

	m_socket->SetRecvTimeout(recvTimeout);
	m_socket->SetSendTimeout(sendTimeout);
	m_socket->SetResolverTimeout(resolverTimeout, resolverRetry);

	int err = m_socket->Connect(m_host->GetString(), m_port);
	if (err == 0) {
		m_isPlainMode = true;
		if (m_stopped == 1) {
			if (listener)
				listener->OnSocketEvent(2);
			m_lastSendTime = IbisThread::GetProcessTimeWide();
			m_lastError = 0;
			Start();
			err = ReceiveGreeting();
			if (err < 0)
				goto fail;
		}

		err = CheckStartTlsCapability();
		if (err < 0) {
			Disconnect();
			goto fail;
		}

		err = SendStartTls();
		if (err != 0) {
			Disconnect();
			goto fail;
		}

		OnBeforeStartTls();
		Stop();
		Join();

		if (m_lastError == static_cast<int>(0x80410104u)) {
			m_lastError = 0;
			m_isPlainMode = false;
			err = static_cast<IbisSslSocket *>(m_socket)->StartTls();
			if (err == 0)
				return 0;
			Disconnect();
		}
	}

fail:
	if (m_socket) {
		m_socket->Close();
		if (m_socket) {
			delete m_socket;
			m_socket = NULL;
		}
	}
	return err;
}

int ProtocolBase::ConnectSsl(SocketEventListener *listener, int recvTimeout, int sendTimeout,
			     int resolverTimeout, int resolverRetry)
{
	m_socket = new IbisSslSocket(listener);
	if (!m_socket)
		return static_cast<int>(0x80106A04u);

	m_socket->SetRecvTimeout(recvTimeout);
	m_socket->SetSendTimeout(sendTimeout);
	m_socket->SetResolverTimeout(resolverTimeout, resolverRetry);

	int err = m_socket->Connect(m_host->GetString(), m_port);
	if (err == 0) {
		err = static_cast<IbisSslSocket *>(m_socket)->StartTls();
		if (err == 0)
			return 0;
		Disconnect();
	}

	if (m_socket) {
		m_socket->Close();
		if (m_socket) {
			delete m_socket;
			m_socket = NULL;
		}
	}
	return err;
}

int ProtocolBase::ConnectPlain(SocketEventListener *listener, int recvTimeout, int sendTimeout,
			       int resolverTimeout, int resolverRetry)
{
	m_socket = new IbisSocket(listener);
	if (!m_socket)
		return static_cast<int>(0x80106A04u);

	m_socket->SetRecvTimeout(recvTimeout);
	m_socket->SetSendTimeout(sendTimeout);
	m_socket->SetResolverTimeout(resolverTimeout, resolverRetry);

	int err = m_socket->Connect(m_host->GetString(), m_port);
	if (err == 0)
		return 0;

	if (m_socket) {
		m_socket->Close();
		if (m_socket) {
			delete m_socket;
			m_socket = NULL;
		}
	}
	return err;
}

void ProtocolBase::ResetResponseBuffer()
{
	IbisScopedLock lock(m_responseMutex);
	m_responseBuffer->Reset();
}

int ProtocolBase::Connect(SocketEventListener *listener, int recvTimeout, int sendTimeout,
			  int resolverTimeout, int resolverRetry)
{
	m_lastError = 0;
	if (m_socket)
		Disconnect();

	{
		IbisScopedLock lock(m_responseMutex);
		m_responseBuffer->Reset();
	}

	ResetProtocolState();
	m_authenticated = false;

	int err;
	if (m_securityType == 0) {
		err = ConnectPlain(listener, recvTimeout, sendTimeout, resolverTimeout, resolverRetry);
	} else if (m_securityType == 2) {
		err = ConnectSsl(listener, recvTimeout, sendTimeout, resolverTimeout, resolverRetry);
	} else if (m_securityType == 1) {
		err = ConnectStartTls(listener, recvTimeout, sendTimeout, resolverTimeout, resolverRetry);
	} else {
		return static_cast<int>(0x80106A03u);
	}

	if (err != 0)
		return err;

	if (m_securityType != 1 && m_stopped == 1) {
		if (listener)
			listener->OnSocketEvent(2);
		m_lastSendTime = IbisThread::GetProcessTimeWide();
		m_lastError = 0;
		Start();
		err = ReceiveGreeting();
		if (err < 0)
			return err;
	}
	return 0;
}

StringBase *ProtocolBase::GetServerMessage() const
{
	return m_serverMessage;
}

void ProtocolBase::SetServerMessage(const char *prefix, const char **tags, const StringBase *response)
{
	if (!response)
		return;

	int offset = 0;
	StringBase *copy = new StringBase(response);

	if (prefix) {
		int idx = copy->IndexOf(prefix, 0);
		if (idx < 0) {
			if (m_serverMessage) {
				delete m_serverMessage;
				m_serverMessage = NULL;
			}
			if (copy)
				delete copy;
			return;
		}
		offset = idx + static_cast<int>(email_strlen(prefix));
	}

	if (tags) {
		int i = 0;
		while (tags[i] != NULL) {
			if (copy->StartsWith(tags[i], offset)) {
				if (m_serverMessage) {
					delete m_serverMessage;
					m_serverMessage = NULL;
				}
				StringBase *sub = copy->Substring(offset + static_cast<int>(email_strlen(tags[i])));
				if (copy)
					delete copy;
				m_serverMessage = sub->Trim();
				m_serverMessage->Insert(0, "\n", -1);
				m_serverMessage->Insert(0, m_host);
				if (sub)
					delete sub;
				return;
			}
			i++;
		}
		if (m_serverMessage) {
			delete m_serverMessage;
			m_serverMessage = NULL;
		}
		if (copy)
			delete copy;
		return;
	}

	if (m_serverMessage) {
		delete m_serverMessage;
		m_serverMessage = NULL;
	}
	StringBase *sub = copy->Substring(offset);
	if (copy)
		delete copy;
	m_serverMessage = sub->Trim();
	m_serverMessage->Insert(0, "\n", -1);
	m_serverMessage->Insert(0, m_host);
	if (sub)
		delete sub;
}

int ProtocolBase::SendCommand(const char *command, bool appendCrLf, int length, bool keepBuffer)
{
	if (!m_socket)
		return static_cast<int>(0x80106A10u);

	m_socket->BeginSend();
	SocketOutputStream *out = m_socket->GetOutputStream();
	if (!out) {
		m_socket->EndSend();
		return static_cast<int>(0x80106A10u);
	}

	StringBase *msg = new StringBase(command, length);
	if (appendCrLf)
		msg->Append("\r\n", -1);

	if (!keepBuffer) {
		IbisScopedLock lock(m_responseMutex);
		m_responseBuffer->Reset();
	}

	m_lastSendTime = IbisThread::GetProcessTimeWide();
	int sent = 0;
	while (sent < msg->GetLength()) {
		if (m_socket->IsClosing()) {
			m_socket->EndSend();
			if (msg)
				delete msg;
			return 0;
		}
		int n = out->Write(msg->GetString(), sent, static_cast<unsigned int>(msg->GetLength() - sent), m_isPlainMode);
		if (!m_socket->IsClosing() && n < 0) {
			m_socket->EndSend();
			Disconnect();
			if (msg)
				delete msg;
			return n;
		}
		if (!m_socket->IsClosing() && n == 0) {
			m_socket->EndSend();
			Disconnect();
			if (msg)
				delete msg;
			return static_cast<int>(0x80106A11u);
		}
		sent += n;
	}

	m_lastError = 0;
	int err = Start();
	if (err < 0) {
		m_socket->EndSend();
		if (msg)
			delete msg;
		return err;
	}
	m_socket->EndSend();
	if (msg)
		delete msg;
	return 0;
}

int ProtocolBase::SendLine(const char *command, int length, bool keepBuffer)
{
	return SendCommand(command, true, length, keepBuffer);
}

int ProtocolBase::SendFile(const char *filePath)
{
	IbisFile *file = new IbisFile(filePath, false);
	if (!file || !file->Exists() || file->IsDirectory()) {
		if (file)
			delete file;
		return static_cast<int>(0x80106A41u);
	}
	if (!m_socket) {
		delete file;
		return static_cast<int>(0x80106A10u);
	}

	m_socket->BeginSend();
	BufferedInputStream *in = new BufferedInputStream(new FileInputStream(file, false), 0, true);
	if (!in) {
		m_socket->EndSend();
		delete file;
		return static_cast<int>(0x80106A04u);
	}

	SocketOutputStream *out = m_socket->GetOutputStream();
	if (!out) {
		m_socket->EndSend();
		delete in;
		delete file;
		return static_cast<int>(0x80106A10u);
	}

	{
		IbisScopedLock lock(m_responseMutex);
		m_responseBuffer->Reset();
	}

	m_lastSendTime = IbisThread::GetProcessTimeWide();

	char buf[2049];
	int readLen;
	while ((readLen = in->Read(buf, 0, 2048)) > 0) {
		int sent = 0;
		while (sent < readLen) {
			if (m_socket->IsClosing()) {
				m_socket->EndSend();
				delete in;
				if (file)
					delete file;
				return 0;
			}
			int n = out->Write(buf, sent, static_cast<unsigned int>(readLen - sent), m_isPlainMode);
			if (!m_socket->IsClosing() && n <= 0) {
				m_socket->EndSend();
				Disconnect();
				delete in;
				if (file)
					delete file;
				return n;
			}
			sent += n;
		}
	}

	int crlfWritten = out->Write("\r\n", 0, 2, m_isPlainMode);
	if (crlfWritten <= 0) {
		m_socket->EndSend();
		Disconnect();
		delete in;
		if (file)
			delete file;
		return crlfWritten;
	}

	m_lastError = 0;
	int err = Start();
	if (err < 0) {
		m_socket->EndSend();
		delete in;
		if (file)
			delete file;
		return err;
	}

	m_socket->EndSend();
	delete in;
	if (file)
		delete file;
	return 0;
}

int ProtocolBase::SendQuit(const char *command, int length)
{
	if (!m_socket)
		return 0;

	m_socket->BeginSend();
	SocketOutputStream *out = m_socket->GetOutputStream();
	if (!out) {
		m_socket->EndSend();
		return 0;
	}

	StringBase *msg = new StringBase();
	msg->Append(command, length);
	msg->Append("\r\n", -1);

	{
		IbisScopedLock lock(m_responseMutex);
		m_responseBuffer->Reset();
	}

	int sent = 0;
	while (sent < msg->GetLength()) {
		if (m_socket->IsClosing()) {
			m_socket->EndSend();
			if (msg)
				delete msg;
			return 0;
		}
		int n = out->Write(msg->GetString(), sent, static_cast<unsigned int>(msg->GetLength() - sent), m_isPlainMode);
		if (!m_socket->IsClosing() && n < 0) {
			if (n == static_cast<int>(0x804101A3u)) {
				m_socket->EndSend();
				Disconnect();
				if (msg)
					delete msg;
				return 0;
			}
			m_socket->EndSend();
			if (msg)
				delete msg;
			return n;
		}
		sent += n;
	}

	m_lastSendTime = IbisThread::GetProcessTimeWide();
	m_lastError = 0;
	int err = Start();
	if (err < 0) {
		m_socket->EndSend();
		if (msg)
			delete msg;
		return err;
	}

	m_socket->EndSend();
	if (msg)
		delete msg;
	return 0;
}

int ProtocolBase::WaitResponse()
{
	if (!m_responseBuffer)
		return static_cast<int>(0x80106A04u);

	SceInt64 start = static_cast<SceInt64>(IbisSystem::GetProcessTimeMillis());
	for (;;) {
		{
			IbisScopedLock lock(m_responseMutex);
			if (m_lastSendTime < m_lastRecvTime)
				return 0;
			if (m_lastError != 0) {
				Disconnect();
				int err = m_lastError;
				m_lastError = 0;
				return err;
			}
		}
		IbisThread::Sleep(10);
		if (static_cast<SceInt64>(IbisSystem::GetProcessTimeMillis()) - start >= 30000) {
			Disconnect();
			return static_cast<int>(0x80106A17u);
		}
	}
}

int ProtocolBase::WaitAvailable()
{
	SceInt64 start = static_cast<SceInt64>(IbisSystem::GetProcessTimeMillis());
	int avail;
	for (;;) {
		{
			IbisScopedLock lock(m_responseMutex);
			avail = m_responseBuffer->GetAvailable();
		}
		if (avail != 0)
			break;
		if (m_lastError != 0 ||
		    static_cast<SceInt64>(IbisSystem::GetProcessTimeMillis()) - start >= 30000) {
			Disconnect();
			break;
		}
		IbisThread::Sleep(10);
	}
	return avail;
}

int ProtocolBase::WaitLine()
{
	SceInt64 start = static_cast<SceInt64>(IbisSystem::GetProcessTimeMillis());
	int lineLen;
	for (;;) {
		{
			IbisScopedLock lock(m_responseMutex);
			lineLen = m_responseBuffer->GetLineLength();
		}
		if (lineLen != 0)
			break;
		if (m_lastError != 0 ||
		    static_cast<SceInt64>(IbisSystem::GetProcessTimeMillis()) - start >= 30000) {
			Disconnect();
			break;
		}
		IbisThread::Sleep(10);
	}
	return lineLen;
}

int ProtocolBase::ReadResponse(char *dst, int length)
{
	IbisScopedLock lock(m_responseMutex);
	return m_responseBuffer->Read(dst, length);
}

StringBase *ProtocolBase::ReadLine(int *outError)
{
	SceInt64 start = static_cast<SceInt64>(IbisSystem::GetProcessTimeMillis());
	int lineLen;
	for (;;) {
		{
			IbisScopedLock lock(m_responseMutex);
			lineLen = m_responseBuffer->GetLineLength();
		}
		if (lineLen != 0)
			break;
		if (m_lastError != 0 ||
		    static_cast<SceInt64>(IbisSystem::GetProcessTimeMillis()) - start >= 30000) {
			Disconnect();
			break;
		}
		IbisThread::Sleep(10);
	}

	int totalLen = lineLen;
	if (totalLen < 0) {
		*outError = totalLen;
		return NULL;
	}
	if (totalLen == 0) {
		*outError = 0;
		return NULL;
	}

	char buf[1024];
	email_memset(buf, 0, sizeof(buf));

	StringBase *line;
	if (static_cast<unsigned int>(totalLen) > sizeof(buf)) {
		line = new StringBase();
		int remaining = lineLen;
		while (remaining > 0) {
			email_memset(buf, 0, sizeof(buf));
			if (static_cast<unsigned int>(remaining) > sizeof(buf)) {
				int n;
				{
					IbisScopedLock lock(m_responseMutex);
					n = m_responseBuffer->Read(buf, sizeof(buf));
				}
				if (n == 0) {
					*outError = 0;
					return NULL;
				}
				remaining -= n;
				if (totalLen < 0x10000)
					line->Append(buf, n);
			} else {
				int n;
				{
					IbisScopedLock lock(m_responseMutex);
					n = m_responseBuffer->Read(buf, remaining);
				}
				if (n == 0) {
					*outError = 0;
					return NULL;
				}
				remaining -= n;
				if (totalLen < 0x10000)
					line->Append(buf, n - 2);
			}
		}
	} else {
		{
			IbisScopedLock lock(m_responseMutex);
			totalLen = m_responseBuffer->Read(buf, totalLen);
		}
		if (totalLen == 0) {
			*outError = 0;
			return NULL;
		}
		*outError = 0;
		line = new StringBase(buf, totalLen - 2);
	}

	if (totalLen > 0x10000) {
		*outError = static_cast<int>(0x80106A13u);
		return NULL;
	}
	return line;
}

int ProtocolBase::FindBytes(const char *haystack, int haystackLen, const void *needle, SceSize needleLen)
{
	int maxOffset = haystackLen - static_cast<int>(needleLen);
	for (int i = 0; i <= maxOffset; i++) {
		if (email_memcmp(haystack + i, needle, needleLen) == 0)
			return i;
	}
	return -1;
}

namespace {
template <typename T>
struct ScopedObject {
	T *ptr;
	explicit ScopedObject(T *p) : ptr(p) {}
	~ScopedObject() {
		if (ptr)
			delete ptr;
	}
};
}

StringBase *ProtocolBase::ComputeCramMd5(const StringBase *challenge)
{
	ScopedObject<SecretKeySpec> key(new SecretKeySpec(m_password->GetString(), 0, m_password->GetLength(), "HmacMD5"));
	ScopedObject<IbisMac> mac(IbisMac::GetInstance(key.ptr->GetAlgorithm()));
	mac.ptr->Init(key.ptr);
	mac.ptr->Update(challenge->GetString(), 0, challenge->GetLength());
	int macLen = mac.ptr->GetMacLength();
	char digest[macLen];
	if (mac.ptr->DoFinal(digest, 0, macLen) != 0)
		return NULL;
	return new StringBase(digest, macLen);
}

int ProtocolBase::ParseDigestChallenge(const StringBase *challenge, StringBase *realm, StringBase *nonce,
				       StringBase *algorithm, StringBase *qop, StringBase *charset)
{
	if (!challenge || !realm || !nonce || !algorithm || !qop || !charset)
		return static_cast<int>(0x80106A03u);

	char buf[challenge->GetLength() + 1];
	email_memcpy(buf, challenge->GetString(), challenge->GetLength());
	buf[challenge->GetLength()] = '\0';

	char *savePtr;
	char *key = email_strtok_r(buf, ",=", &savePtr);
	while (key != NULL) {
		char *val;
		if (savePtr && savePtr[0] == '"') {
			if (savePtr[1] == '"') {
				savePtr[1] = '\0';
				val = savePtr + 1;
				savePtr += 2;
			} else {
				val = email_strtok_r(NULL, "\"", &savePtr);
			}
		} else {
			val = email_strtok_r(NULL, ",", &savePtr);
		}
		if (val) {
			size_t valLen = email_strlen(val);
			if (email_strcasecmp(key, "realm") == 0) {
				realm->Clear();
				realm->Append(val, static_cast<int>(valLen));
			} else if (email_strcasecmp(key, "nonce") == 0) {
				nonce->Clear();
				nonce->Append(val, static_cast<int>(valLen));
			} else if (email_strcasecmp(key, "algorithm") == 0) {
				algorithm->Clear();
				algorithm->Append(val, static_cast<int>(valLen));
			} else if (email_strcasecmp(key, "qop") == 0) {
				qop->Clear();
				qop->Append(val, static_cast<int>(valLen));
			} else if (email_strcasecmp(key, "charset") == 0) {
				charset->Clear();
				charset->Append(val, static_cast<int>(valLen));
			}
		}
		key = email_strtok_r(NULL, ",=", &savePtr);
	}
	return 0;
}

int ProtocolBase::ComputeDigestHa1(const StringBase *algorithm, const StringBase *user, const StringBase *realm,
				   const StringBase *password, const StringBase *nonce, const StringBase *cnonce,
				   StringBase *outHa1)
{
	if (!algorithm || !user || !realm || !password || !outHa1)
		return static_cast<int>(0x80106A03u);

	ScopedObject<IbisMessageDigest> md(IbisMessageDigest::GetInstance("MD5"));
	if (!md.ptr)
		return static_cast<int>(0x80106A04u);

	md.ptr->Update(user);
	md.ptr->Update(":", 0, 1);
	md.ptr->Update(realm);
	md.ptr->Update(":", 0, 1);
	md.ptr->Update(password);

	int digestLen = md.ptr->GetDigestLength();
	char digest[digestLen];
	int err = md.ptr->Digest(digest, 0, digestLen);
	if (err != 0)
		return err;

	if (email_strcasecmp(algorithm->GetString(), "md5-sess") == 0) {
		if (!nonce || !cnonce)
			return static_cast<int>(0x80106A03u);
		IbisMessageDigest *md2 = IbisMessageDigest::GetInstance("MD5");
		delete md.ptr;
		md.ptr = md2;
		if (!md.ptr)
			return static_cast<int>(0x80106A04u);

		md.ptr->Update(digest, 0, digestLen);
		md.ptr->Update(":", 0, 1);
		md.ptr->Update(nonce);
		md.ptr->Update(":", 0, 1);
		md.ptr->Update(cnonce);
		err = md.ptr->Digest(digest, 0, digestLen);
		if (err != 0)
			return err;
	}

	int hexLen = digestLen * 2;
	char hex[hexLen];
	err = IbisMessageDigest::ToHexString(reinterpret_cast<const unsigned char *>(digest), digestLen, hex, 0, hexLen);
	if (err != 0)
		return err;

	outHa1->Clear();
	outHa1->Append(hex, hexLen);
	return 0;
}

int ProtocolBase::ComputeDigestHa2(const char *method, const StringBase *digestUri, const StringBase *qop,
				   const StringBase *entityHash, StringBase *outHa2)
{
	if (!method || !digestUri || !qop || !outHa2)
		return static_cast<int>(0x80106A03u);

	ScopedObject<IbisMessageDigest> md(IbisMessageDigest::GetInstance("MD5"));
	if (!md.ptr)
		return static_cast<int>(0x80106A04u);

	md.ptr->Update(method, 0, static_cast<int>(email_strlen(method)));
	md.ptr->Update(":", 0, 1);
	md.ptr->Update(digestUri);

	if (email_strcasecmp(qop->GetString(), "auth-int") == 0 ||
	    email_strcasecmp(qop->GetString(), "auth-conf") == 0) {
		md.ptr->Update(":", 0, 1);
		md.ptr->Update(entityHash);
	}

	int digestLen = md.ptr->GetDigestLength();
	char digest[digestLen];
	int err = md.ptr->Digest(digest, 0, digestLen);
	if (err != 0)
		return err;

	int hexLen = digestLen * 2;
	char hex[hexLen];
	err = IbisMessageDigest::ToHexString(reinterpret_cast<const unsigned char *>(digest), digestLen, hex, 0, hexLen);
	if (err != 0)
		return err;

	outHa2->Clear();
	outHa2->Append(hex, hexLen);
	return 0;
}

int ProtocolBase::ComputeDigestResponse(const StringBase *ha1, const StringBase *ha2, const StringBase *nonce,
					const StringBase *nc, const StringBase *cnonce, const StringBase *qop,
					StringBase *outResponse)
{
	if (!ha1 || !ha2 || !nonce || !nc || !cnonce || !qop || !outResponse)
		return static_cast<int>(0x80106A03u);

	ScopedObject<IbisMessageDigest> md(IbisMessageDigest::GetInstance("MD5"));
	if (!md.ptr)
		return static_cast<int>(0x80106A04u);

	md.ptr->Update(ha1);
	md.ptr->Update(":", 0, 1);
	md.ptr->Update(nonce);
	md.ptr->Update(":", 0, 1);
	md.ptr->Update(nc);
	md.ptr->Update(":", 0, 1);
	md.ptr->Update(cnonce);
	md.ptr->Update(":", 0, 1);
	md.ptr->Update(qop);
	md.ptr->Update(":", 0, 1);
	md.ptr->Update(ha2);

	int digestLen = md.ptr->GetDigestLength();
	char digest[digestLen];
	int err = md.ptr->Digest(digest, 0, digestLen);
	if (err != 0)
		return err;

	int hexLen = digestLen * 2;
	char hex[hexLen];
	err = IbisMessageDigest::ToHexString(reinterpret_cast<const unsigned char *>(digest), digestLen, hex, 0, hexLen);
	if (err != 0)
		return err;

	outResponse->Clear();
	outResponse->Append(hex, hexLen);
	return 0;
}

void ProtocolBase::Run()
{
	if (!m_socket) {
		m_lastError = static_cast<int>(0x80106A10u);
		return;
	}

	SocketInputStream *in = m_socket->GetInputStream();
	if (!in) {
		m_lastError = static_cast<int>(0x80106A06u);
		return;
	}

	m_lastError = 0;
	m_serverMessage = NULL;
	m_lastRecvTime = m_lastSendTime;

	char buf[2048];
	while (!m_isFinished) {
		if (m_responseBuffer->GetFreeSpace() >= static_cast<int>(sizeof(buf))) {
			int n = in->Read(buf, 0, sizeof(buf), m_isPlainMode);
			if (n <= 0) {
				if (n >= 0) {
					m_recvStopped = true;
					m_lastError = static_cast<int>(0x80106A10u);
				} else {
					m_lastError = n;
					m_recvStopped = true;
				}
				break;
			}
			m_lastRecvTime = IbisThread::GetProcessTimeWide();
			IbisScopedLock lock(m_responseMutex);
			m_responseBuffer->Write(buf, n);
		} else {
			IbisThread::Sleep(10);
		}
	}
}

ProtocolInputStream::ProtocolInputStream(ProtocolBase *protocol)
	: IbisInputStream()
{
	m_protocol = protocol;
}

void ProtocolInputStream::Close()
{
	if (!m_protocol)
		return;

	while (true) {
		ProtocolBase *proto = m_protocol;
		int avail;
		{
			IbisScopedLock lock(proto->m_responseMutex);
			avail = proto->m_responseBuffer->GetAvailable();
		}
		if (avail == 0)
			break;
		m_protocol->ResetResponseBuffer();
	}
	m_protocol = NULL;
}

ProtocolInputStream::~ProtocolInputStream()
{
	Close();
}

int ProtocolInputStream::Read(char *buffer, int offset, int length)
{
	ProtocolBase *proto = m_protocol;
	if (!proto || !buffer || length < 0)
		return static_cast<int>(0x80106A03u);

	SceInt64 start = static_cast<SceInt64>(IbisSystem::GetProcessTimeMillis());
	int avail;
	for (;;) {
		{
			IbisScopedLock lock(proto->m_responseMutex);
			avail = proto->m_responseBuffer->GetAvailable();
		}
		if (avail != 0)
			break;
		if (proto->m_lastError != 0 ||
		    static_cast<SceInt64>(IbisSystem::GetProcessTimeMillis()) - start >= 30000) {
			proto->Disconnect();
			break;
		}
		IbisThread::Sleep(10);
	}

	if (avail == 0)
		return 0;
	if (avail < 0)
		return avail;

	if (avail > length)
		avail = length;

	int n;
	{
		ProtocolBase *p = m_protocol;
		IbisScopedLock lock(p->m_responseMutex);
		n = p->m_responseBuffer->Read(buffer + offset, avail);
	}
	if (n == 0)
		return static_cast<int>(0x80106A01u);
	return n;
}
