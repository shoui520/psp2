#include "CharsetCodecs.h"
#include "../IbisMailEngine/PRXMain.h"

Iso8859_1Codec::Iso8859_1Codec()
{
}

Iso8859_1Codec::~Iso8859_1Codec()
{
}

void Iso8859_1Codec::SetSourceCharset(int charsetId)
{
	m_sourceCharset = charsetId;
}

int Iso8859_1Codec::DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax)
{
	(void)outMax;
	if (m_sourceCharset != 1)
		return -1;

	char inBuf[4];
	int readLen = stream->Read(inBuf, 0, 4);
	if (readLen <= 0)
		return readLen;

	uint32_t consumed = 0;
	int ret = sceCesUtf8ToSbc((const uint8_t *)inBuf, (uint32_t)readLen, &consumed,
				  s_iso8859_1Profile, (uint8_t *)outBuf);
	((IbisPushbackInputStream *)stream)->Unread(readLen - (int)consumed);
	return (ret == 0) ? 1 : ret;
}

ShiftJisCodec::ShiftJisCodec()
{
}

ShiftJisCodec::~ShiftJisCodec()
{
}

void ShiftJisCodec::SetSourceCharset(int charsetId)
{
	m_sourceCharset = charsetId;
}

int ShiftJisCodec::DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax)
{
	switch (m_sourceCharset) {
	case 1: {
		char inBuf[4];
		int readLen = stream->Read(inBuf, 0, 4);
		if (readLen <= 0)
			return readLen;

		uint32_t consumed = 0;
		uint32_t written = 0;
		uint8_t sjisBuf[4];
		int ret = sceCesUtf8ToSJis((const uint8_t *)inBuf, (uint32_t)readLen, &consumed,
					   s_sjisProfilePtr, sjisBuf, 4, &written);
		((IbisPushbackInputStream *)stream)->Unread(readLen - (int)consumed);
		if (ret != 0)
			return ret;
		if (written != 0 && (uint32_t)outMax >= written)
			email_memcpy(outBuf, sjisBuf, written);
		return (int)written;
	}
	case 4: {
		uint16_t inBuf[2];
		int readLen = stream->Read((char *)inBuf, 0, 2);
		if (readLen <= 0)
			return readLen;

		uint32_t consumed = 0;
		uint32_t written = 0;
		uint8_t sjisBuf[4];
		int ret = sceCesUtf16ToSJis(inBuf, 1, &consumed, s_sjisProfilePtr, sjisBuf, 4, &written);
		if (ret != 0)
			return ret;
		if (written != 0 && (uint32_t)outMax >= written)
			email_memcpy(outBuf, sjisBuf, written);
		return (int)written;
	}
	default:
		return -1;
	}
}

Utf16Codec::Utf16Codec()
{
}

Utf16Codec::~Utf16Codec()
{
}

void Utf16Codec::SetSourceCharset(int charsetId)
{
	m_sourceCharset = charsetId;
}

int Utf16Codec::DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax)
{
	if (m_sourceCharset != 6)
		return -1;

	char inBuf[4];
	int readLen = stream->Read(inBuf, 0, 4);
	if (readLen <= 0)
		return readLen;

	uint32_t consumed = 0;
	uint32_t written = 0;
	uint16_t utf16Buf[4];
	int ret = sceCesSJisToUtf16(s_sjisProfilePtr, (const uint8_t *)inBuf, (uint32_t)readLen,
				    &consumed, utf16Buf, 8, &written);
	((IbisPushbackInputStream *)stream)->Unread(readLen - (int)consumed);
	if (ret != 0)
		return ret;
	if (written != 0 && (uint32_t)outMax >= written)
		email_memcpy(outBuf, utf16Buf, written);
	return (int)written;
}
