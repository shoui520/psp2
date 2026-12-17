#include "ImapUtf7Decoder.h"
#include "../IbisMailEngine/PRXMain.h"

static const unsigned char kImapBase64Table[128] = {
	0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
	0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
	0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x3E, 0x3F, 0xFF, 0xFF, 0xFF,
	0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
	0xFF, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
	0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
	0xFF, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28,
	0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};

ImapUtf7Decoder::ImapUtf7Decoder(IbisInputStream *stream)
	: m_stream(stream)
{
}

void ImapUtf7Decoder::Reset()
{
}

ImapUtf7Decoder::~ImapUtf7Decoder()
{
}

ImapUtf7DecodeInputStream *ImapUtf7Decoder::GetInputStream()
{
	if (!m_stream)
		return NULL;
	return new ImapUtf7DecodeInputStream(m_stream);
}

__attribute__((noinline)) ImapUtf7DecodeInputStream::ImapUtf7DecodeInputStream(IbisInputStream *stream)
	: BufferedInputStream(stream, 5, false)
	, m_inBase64(false)
	, m_outBuf(NULL)
	, m_outCap(0)
	, m_outLen(0)
	, m_outPos(0)
	, m_totalOut(0)
	, m_inBuf(NULL)
	, m_inCap(0)
{
}

void ImapUtf7DecodeInputStream::Close()
{
}

ImapUtf7DecodeInputStream::~ImapUtf7DecodeInputStream()
{
	delete[] m_outBuf;
	delete[] m_inBuf;
}

void ImapUtf7DecodeInputStream::Flush()
{
}

static inline bool isImapBase64Char(char c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == ',';
}

__attribute__((noinline)) int ImapUtf7DecodeInputStream::DecodeBlock(const char *src, int srcLen, char *dst, int)
{
	int outPos = 0;
	int pos = 0;
	email_memset(dst, 0, m_outCap);
	while (pos < srcLen) {
		char pair[2];
		if (!m_inBase64) {
			int c = src[pos++];
			if (c < 0)
				return c;
			if ((c >= 0x20 && c <= 0x25) || (c >= 0x27 && c <= 0x7E)) {
				pair[0] = 0;
				pair[1] = static_cast<char>(c);
				email_memcpy(dst + outPos, pair, 2);
				outPos += 2;
				continue;
			}
			if (c == '&') {
				if (pos >= srcLen)
					break;
				int next = src[pos++];
				if (next < 0) {
					BufferedInputStream::Unread(1);
					return next;
				}
				if (next == '-') {
					pair[0] = 0;
					pair[1] = '&';
					email_memcpy(dst + outPos, pair, 2);
					outPos += 2;
					continue;
				}
				m_inBase64 = true;
				m_bitBuf = 0;
				m_bitCount = 0;
				if (isImapBase64Char(static_cast<char>(next))) {
					--pos;
				} else {
					pair[0] = 0;
					pair[1] = static_cast<char>(next);
					email_memcpy(dst + outPos, pair, 2);
					outPos += 2;
				}
			} else {
				pair[0] = 0;
				pair[1] = static_cast<char>(c);
				email_memcpy(dst + outPos, pair, 2);
				outPos += 2;
			}
		}
		for (int step = 0; step < 4; ++step) {
			if (m_bitCount >= 16) {
				unsigned int v = m_bitBuf;
				if (m_bitCount > 16)
					v >>= (m_bitCount - 16);
				pair[0] = static_cast<char>((v >> 8) & 0xFF);
				pair[1] = static_cast<char>(v & 0xFF);
				email_memcpy(dst + outPos, pair, 2);
				m_bitCount -= 16;
				outPos += 2;
			}
			if (pos >= srcLen)
				break;
			int c = src[pos++];
			if (c < 0)
				return c;
			if (c == '-') {
				m_inBase64 = false;
				break;
			}
			if (isImapBase64Char(static_cast<char>(c))) {
				m_bitBuf = (m_bitBuf << 6) | kImapBase64Table[c & 0x7F];
				m_bitCount += 6;
			} else {
				pair[0] = 0;
				pair[1] = static_cast<char>(c);
				email_memcpy(dst + outPos, pair, 2);
				outPos += 2;
			}
		}
	}
	return outPos;
}

int ImapUtf7DecodeInputStream::Read(char *buffer, int offset, int length)
{
	if (!buffer)
		return 0;
	if (!m_outBuf || !m_inBuf) {
		for (int i = 0; i < 5; ++i) {
			if (m_outBuf && m_inBuf)
				break;
			delete[] m_outBuf;
			delete[] m_inBuf;
			int inSize = 255 >> i;
			int outSize = inSize * 2;
			m_outBuf = new char[outSize + 1];
			m_inBuf = new char[inSize + 1];
			m_inCap = inSize;
			m_outCap = outSize;
		}
		if (!m_outBuf || !m_inBuf)
			return 0;
	}
	int total = 0;
	int rem = length;
	if (rem <= 0)
		return total;
	char *dst = buffer + offset;
	while (rem > 0) {
		if (m_outPos == m_outLen) {
			email_memset(m_inBuf, 0, m_inCap);
			int n = BufferedInputStream::Read(m_inBuf, 0, m_inCap);
			if (n == 0)
				return total;
			m_outLen = DecodeBlock(m_inBuf, n, m_outBuf, m_outCap);
			if (m_outLen < 0) {
				m_outLen = 0;
				return total;
			}
			m_outPos = 0;
		}
		int avail = m_outLen - m_outPos;
		int chunk = (rem < avail) ? rem : avail;
		email_memcpy(dst + total, m_outBuf + m_outPos, chunk);
		rem -= chunk;
		m_outPos += chunk;
		m_totalOut += chunk;
		total += chunk;
	}
	return total;
}

int ImapUtf7DecodeInputStream::Read()
{
	return 0;
}
