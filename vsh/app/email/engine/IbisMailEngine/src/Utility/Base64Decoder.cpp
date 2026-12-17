#include "Base64Decoder.h"
#include "../IbisMailEngine/PRXMain.h"
#include <libbase64.h>

Base64Decoder::Base64Decoder(IbisPushbackInputStream *stream)
	: m_stream(stream)
{
}

void Base64Decoder::Reset()
{
}

Base64Decoder::~Base64Decoder()
{
}

__attribute__((noinline)) int Base64Decoder::DecodeBlock(const char *src, int srcLen, char *dst, int dstLen)
{
	if (!src || !dst)
		return static_cast<int>(0x80106A03u);
	int needed = (srcLen / 4) * 3 + 1;
	if (dstLen < needed)
		return static_cast<int>(0x80106A03u);
	return sceBase64Decoder(dst, src, srcLen);
}

Base64DecodeInputStream *Base64Decoder::GetInputStream()
{
	if (!m_stream)
		return NULL;
	return new Base64DecodeInputStream(m_stream);
}

StringBase *Base64Decoder::DecodeToString(const char *src, int srcLen)
{
	if (!src || srcLen <= 0)
		return NULL;
	Base64Decoder decoder(NULL);
	int outCap = (srcLen / 4) * 3 + 1;
	char *buf = static_cast<char *>(emailMalloc(outCap));
	if (!buf)
		return NULL;
	int decoded = sceBase64Decoder(buf, src, srcLen);
	if (decoded < 0) {
		delete buf;
		return NULL;
	}
	StringBase *str = new StringBase(buf, decoded);
	if (!str) {
		delete buf;
		return NULL;
	}
	delete buf;
	return str;
}

__attribute__((noinline)) Base64DecodeInputStream::Base64DecodeInputStream(IbisPushbackInputStream *stream)
	: m_stream(stream)
	, m_decBuf(NULL)
	, m_decBufCap(0)
	, m_decBufLen(0)
	, m_decBufPos(0)
	, m_totalOut(0)
	, m_rawBuf(NULL)
	, m_rawBufCap(0)
{
}

Base64DecodeInputStream::~Base64DecodeInputStream()
{
	delete[] m_decBuf;
	delete[] m_rawBuf;
}

int Base64DecodeInputStream::Read(char *buffer, int offset, int length)
{
	if (!buffer || !m_stream)
		return 0;
	if (!m_decBuf || !m_rawBuf) {
		for (int i = 0; i < 5; ++i) {
			if (m_decBuf && m_rawBuf)
				break;
			delete[] m_decBuf;
			delete[] m_rawBuf;
			int decSize = 3072 >> i;
			m_decBuf = new char[decSize + 1];
			int rawSize = (decSize * 4) / 3;
			m_rawBuf = new char[rawSize + 1];
			m_rawBufCap = rawSize;
			m_decBufCap = decSize;
		}
	}
	if (!m_decBuf || !m_rawBuf)
		return 0;
	int total = 0;
	int rem = length;
	if (rem <= 0)
		return total;
	char *dst = buffer + offset;
	while (rem > 0) {
		if (m_decBufPos == m_decBufLen) {
			int n = m_stream->ReadFiltered(m_rawBuf, 0, m_rawBufCap);
			int mod = n & 3;
			if (mod > 0) {
				m_stream->Unread(mod);
				n -= mod;
			}
			if (n <= 0)
				return total;
			m_decBufLen = Base64Decoder::DecodeBlock(m_rawBuf, n, m_decBuf, m_decBufCap);
			if (m_decBufLen < 0)
				return total;
			m_decBufPos = 0;
		}
		int avail = m_decBufLen - m_decBufPos;
		int chunk = (rem < avail) ? rem : avail;
		email_memcpy(dst + total, m_decBuf + m_decBufPos, chunk);
		rem -= chunk;
		m_decBufPos += chunk;
		total += chunk;
		m_totalOut += chunk;
	}
	return total;
}

int Base64DecodeInputStream::Read()
{
	return -1;
}

int Base64DecodeInputStream::GetPosition()
{
	return m_stream->GetPosition();
}

void Base64DecodeInputStream::Close()
{
	if (m_stream)
		m_stream->Close();
}

int Base64DecodeInputStream::ReadTail(void *buffer, int maxLen)
{
	return m_stream->ReadTail(buffer, maxLen);
}
