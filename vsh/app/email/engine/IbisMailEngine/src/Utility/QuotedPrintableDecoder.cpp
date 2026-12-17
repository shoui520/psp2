#include "QuotedPrintableDecoder.h"
#include "BufferedInputStream.h"
#include "ByteArrayInputStream.h"
#include "../IbisMailEngine/PRXMain.h"

QuotedPrintableDecoder::QuotedPrintableDecoder(IbisPushbackInputStream *stream)
	: m_stream(stream)
{
}

void QuotedPrintableDecoder::Reset()
{
}

QuotedPrintableDecoder::~QuotedPrintableDecoder()
{
}

QuotedPrintableDecodeInputStream *QuotedPrintableDecoder::GetInputStream(bool underscoreToSpace)
{
	if (!m_stream)
		return NULL;
	return new QuotedPrintableDecodeInputStream(m_stream, underscoreToSpace);
}

StringBase *QuotedPrintableDecoder::DecodeToString(const char *src, int srcLen, bool underscoreToSpace)
{
	if (!src || srcLen <= 0)
		return NULL;
	BufferedInputStream *buffered = new BufferedInputStream(
		new ByteArrayInputStream(src, 0, srcLen, false), 2, true);
	QuotedPrintableDecoder *decoder = new QuotedPrintableDecoder(buffered);
	StringBase *out = new StringBase();
	QuotedPrintableDecodeInputStream *in = decoder->GetInputStream(underscoreToSpace);
	char buf[1024];
	while (true) {
		int n = in->Read(buf, 0, sizeof(buf));
		if (n <= 0)
			break;
		out->Append(buf, n);
	}
	if (in)
		delete in;
	if (decoder)
		delete decoder;
	if (buffered)
		delete buffered;
	return out;
}

__attribute__((noinline)) QuotedPrintableDecodeInputStream::QuotedPrintableDecodeInputStream(
	IbisPushbackInputStream *stream, bool underscoreToSpace)
	: m_stream(stream)
	, m_decBuf(NULL)
	, m_decBufCap(0)
	, m_decBufLen(0)
	, m_decBufPos(0)
	, m_totalOut(0)
	, m_rawBuf(NULL)
	, m_rawBufCap(0)
	, m_underscoreToSpace(underscoreToSpace)
{
}

QuotedPrintableDecodeInputStream::~QuotedPrintableDecodeInputStream()
{
	delete[] m_decBuf;
	delete[] m_rawBuf;
}

static inline int qpHexDigit(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'A' && c <= 'Z')
		return c - 'A' + 10;
	if (c >= 'a' && c <= 'z')
		return c - 'a' + 10;
	return -1;
}

__attribute__((noinline)) int QuotedPrintableDecodeInputStream::DecodeBlock(char *dst, const char *src, int srcLen)
{
	int outLen = 0;
	int i = 0;
	while (i < srcLen) {
		char c = *src;
		const char *nextSrc = src + 1;
		int nextIdx = i + 1;
		if (c == '_') {
			*dst++ = m_underscoreToSpace ? ' ' : '_';
			++outLen;
		} else if (c == '=') {
			char hiChar = src[1];
			char loChar = src[2];
			if (hiChar == '\r' && loChar == '\n') {
				nextSrc = src + 3;
				nextIdx = i + 3;
			} else {
				int hiNibble = qpHexDigit(hiChar);
				int loNibble = qpHexDigit(loChar);
				if ((hiNibble | loNibble) < 0) {
					*dst++ = '=';
				} else {
					*dst++ = static_cast<char>((hiNibble << 4) | loNibble);
					nextSrc = src + 3;
					nextIdx = i + 3;
				}
				++outLen;
			}
		} else {
			*dst++ = c;
			++outLen;
		}
		src = nextSrc;
		i = nextIdx;
	}
	return outLen;
}

int QuotedPrintableDecodeInputStream::Read(char *buffer, int offset, int length)
{
	if (!buffer || !m_stream)
		return 0;
	if (!m_decBuf || !m_rawBuf) {
		for (int i = 0; i < 5; ++i) {
			if (m_decBuf && m_rawBuf)
				break;
			delete[] m_decBuf;
			delete[] m_rawBuf;
			int size = 3072 >> i;
			m_decBuf = new char[size];
			m_rawBuf = new char[size];
			m_rawBufCap = size;
			m_decBufCap = size;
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
			int n = m_stream->Read(m_rawBuf, 0, m_rawBufCap);
			if (n > 0 && m_rawBuf[n - 1] == '=') {
				m_stream->Unread(1);
				--n;
			} else if (n > 1 && m_rawBuf[n - 2] == '=') {
				m_stream->Unread(2);
				n -= 2;
			}
			if (n <= 0)
				return total;
			m_decBufLen = DecodeBlock(m_decBuf, m_rawBuf, n);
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

int QuotedPrintableDecodeInputStream::Read()
{
	char c;
	Read(&c, 0, 1);
	return c;
}

int QuotedPrintableDecodeInputStream::GetPosition()
{
	return m_stream->GetPosition();
}

void QuotedPrintableDecodeInputStream::Close()
{
	if (m_stream)
		m_stream->Close();
}

int QuotedPrintableDecodeInputStream::ReadTail(void *buffer, int maxLen)
{
	return m_stream->ReadTail(buffer, maxLen);
}
