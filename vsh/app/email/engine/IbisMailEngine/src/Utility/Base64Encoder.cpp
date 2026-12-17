#include "Base64Encoder.h"
#include "BufferedInputStream.h"
#include "../IbisMailEngine/PRXMain.h"
#include <libbase64.h>

static int s_b64EncodeDebugCount;

Base64Encoder::Base64Encoder(IbisInputStream *stream)
	: m_stream(stream)
{
}

void Base64Encoder::Reset()
{
}

Base64Encoder::~Base64Encoder()
{
}

int Base64Encoder::EncodeBlock(const char *src, int srcLen, char *dst, int dstLen)
{
	if (!src || !dst)
		return 0;
	int needed = 0;
	if (srcLen >= 0)
		needed = ((srcLen + 2) / 3) * 4;
	if (dstLen < needed + 1)
		return 0;
	int n = sceBase64Encoder(dst, src, srcLen);
	if (n < 0)
		return 0;
	return n;
}

Base64EncodeInputStream *Base64Encoder::GetInputStream()
{
	if (!m_stream)
		return NULL;
	return new Base64EncodeInputStream(m_stream, this);
}

StringBase *Base64Encoder::EncodeToString(const char *src, int srcLen)
{
	if (!src || srcLen < 0)
		return NULL;
	if (srcLen == 0)
		return new StringBase("");
	Base64Encoder encoder(NULL);
	int encCap = 0;
	if (srcLen >= 0)
		encCap = ((srcLen + 2) / 3) * 4;
	char buf[encCap + 1];
	int len = encoder.EncodeBlock(src, srcLen, buf, encCap + 1);
	return new StringBase(buf, len);
}

__attribute__((noinline)) Base64EncodeInputStream::Base64EncodeInputStream(IbisInputStream *stream, Base64Encoder *encoder)
{
	m_buffered = new BufferedInputStream(stream, 2, false);
	m_encoder = encoder;
	m_encBufCap = 0;
	m_encBuf = NULL;
	m_encBufLen = 0;
	m_encBufPos = 0;
	m_totalOut = 0;
	m_rawBufCap = 0;
	m_rawBuf = NULL;
	m_eof = false;
	s_b64EncodeDebugCount = 0;
}

Base64EncodeInputStream::~Base64EncodeInputStream()
{
	if (m_buffered) {
		delete m_buffered;
		m_buffered = NULL;
	}
	delete[] m_encBuf;
	delete[] m_rawBuf;
}

__attribute__((noinline)) int Base64EncodeInputStream::ReadEncoded(char *buffer, int offset, int length, bool wrapLines)
{
	if (!buffer)
		return 0;
	if (!m_buffered || !m_encoder || m_eof)
		return 0;
	if (!m_encBuf || !m_rawBuf) {
		for (int i = 0; i < 5; ++i) {
			if (m_encBuf && m_rawBuf)
				break;
			delete[] m_encBuf;
			delete[] m_rawBuf;
			int rawSize = 3072 >> i;
			int encSize = (rawSize * 4) / 3 + 1;
			m_encBuf = new char[encSize];
			m_rawBuf = new char[rawSize + 1];
			m_rawBufCap = rawSize;
			m_encBufCap = encSize;
		}
	}
	if (!m_encBuf || !m_rawBuf)
		return 0;
	int total = 0;
	int rem = length;
	if (rem <= 0)
		return total;
	char *dst = buffer + offset;
	while (rem > 0) {
		if (m_encBufPos == m_encBufLen) {
			int n = m_buffered->Read(m_rawBuf, 0, m_rawBufCap);
			if (n <= 0) {
				if (!m_eof)
					m_eof = true;
				return total;
			}
			int mod = n % 3;
			if (mod > 0 && !m_buffered->IsEof()) {
				m_buffered->Unread(mod);
				n -= mod;
			}
			m_encBufLen = m_encoder->EncodeBlock(m_rawBuf, n, m_encBuf, m_encBufCap);
			if (m_encBufLen < 0)
				return total;
			m_encBufPos = 0;
		}
		int avail = m_encBufLen - m_encBufPos;
		int chunk = (rem < avail) ? rem : avail;
		if (wrapLines) {
			int lineCol = (m_totalOut % 78) % 76;
			if (lineCol == 0 && m_totalOut > 0) {
				if (rem <= 2)
					return total;
				email_memcpy(dst + total, "\r\n", 2);
				total += 2;
				m_totalOut += 2;
				chunk -= 2;
				rem -= 2;
			}
			int lineRem = 76 - lineCol;
			if (lineRem <= chunk)
				chunk = lineRem;
			if (rem < chunk)
				chunk = rem;
		}
		email_memcpy(dst + total, m_encBuf + m_encBufPos, chunk);
		m_encBufPos += chunk;
		m_totalOut += chunk;
		total += chunk;
		if (m_eof)
			return total;
		rem -= chunk;
	}
	return total;
}

int Base64EncodeInputStream::Read(char *buffer, int offset, int length)
{
	return ReadEncoded(buffer, offset, length, false);
}

void Base64EncodeInputStream::Close()
{
	if (m_buffered)
		m_buffered->Close();
	m_encoder = NULL;
}

int Base64EncodeInputStream::GetPosition()
{
	return m_buffered->GetPosition();
}
