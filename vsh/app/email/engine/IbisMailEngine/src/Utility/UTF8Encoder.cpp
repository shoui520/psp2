#include "UTF8Encoder.h"
#include "../IbisMailEngine/PRXMain.h"

/* the source character sets */
#define CHARSET_UTF8		1
#define CHARSET_UTF16		2
#define CHARSET_UTF16BE		3
#define CHARSET_UTF16LE		4
#define CHARSET_ISO2022JP	5
#define CHARSET_SHIFT_JIS	6
#define CHARSET_SHIFT_JIS_EXT	7
#define CHARSET_EUC_JP		8
#define CHARSET_EUC_KR		9
#define CHARSET_EUC_CN		10
#define CHARSET_BIG5		11
#define CHARSET_US_ASCII	12
#define CHARSET_ISO8859_1	13
#define CHARSET_ISO8859_2	14
#define CHARSET_ISO8859_3	15
#define CHARSET_ISO8859_4	16
#define CHARSET_ISO8859_5	17
#define CHARSET_ISO8859_6	18
#define CHARSET_ISO8859_7	19
#define CHARSET_ISO8859_8	20
#define CHARSET_ISO8859_9	21
#define CHARSET_ISO8859_10	22
#define CHARSET_ISO8859_13	23
#define CHARSET_ISO8859_14	24
#define CHARSET_ISO8859_15	25
#define CHARSET_ISO8859_16	26
#define CHARSET_CP1250		27
#define CHARSET_CP1251		28
#define CHARSET_CP1252		29
#define CHARSET_CP1253		30
#define CHARSET_CP1254		31
#define CHARSET_CP1255		32
#define CHARSET_CP1256		33
#define CHARSET_KOI8_R		34
#define CHARSET_GB18030		35

/* the character sets an ISO-2022-JP escape sequence designates */
#define ISO2022_ASCII		1
#define ISO2022_JIS_ROMAN	2
#define ISO2022_JIS_KANA	3
#define ISO2022_JIS_C6226	4
#define ISO2022_JIS_X0208	5
#define ISO2022_JIS_X0212	6

/* the libSceCes types of the ISO-2022-JP conversion */
#define CES_TYPE_UTF8		8
#define CES_TYPE_OTHER		0x70

/* where the decoding of an ISO-2022-JP escape sequence stands */
#define ESCAPE_NONE		0
#define ESCAPE_ESC		1
#define ESCAPE_SINGLE		2
#define ESCAPE_DOUBLE		3
#define ESCAPE_TEXT		4

#define ESCAPE_SIZE		3

#define BAD_CHARACTER		'_'

const int UTF8Encoder::ESCAPE_CONVERT;
const int UTF8Encoder::ESC;
const int UTF8Encoder::ESC_SINGLE;
const int UTF8Encoder::ESC_DOUBLE;
const unsigned char UTF8Encoder::s_escAscii[] = "\x1b(B";
const unsigned char UTF8Encoder::s_escJisRoman[] = "\x1b(J";
const unsigned char UTF8Encoder::s_escJisKana[] = "\x1b(I";
const unsigned char UTF8Encoder::s_escJisC6226[] = "\x1b$@";
const unsigned char UTF8Encoder::s_escJisX0208[] = "\x1b$B";
const unsigned char UTF8Encoder::s_escJisX0212[] = "\x1b$D";

UTF8Encoder::UTF8Encoder() : m_byteOrderMark(0), m_iso2022Charset(ISO2022_ASCII)
{
}

UTF8Encoder::~UTF8Encoder()
{
}

void UTF8Encoder::SetSourceCharset(int charsetId)
{
	m_sourceCharset = charsetId;
	m_iso2022Charset = ISO2022_ASCII;
	if (charsetId == CHARSET_ISO2022JP)
		InitIso2022Context();
}

int UTF8Encoder::DecodeGb18030(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	uint32_t srcLen;
	uint32_t utf8Len;
	char utf8[4];
	char src[4];
	int readLen;
	int ret;

	readLen = stream->Read(src, 0, sizeof(src));
	if (readLen <= 0)
		return readLen;
	ret = sceCesGbToUtf8(s_gb18030ProfilePtr, (const uint8_t *)src, readLen, &srcLen,
			     (uint8_t *)utf8, sizeof(utf8), &utf8Len);
	if (ret != SCE_CES_OK) {
		if (ret == SCE_CES_ERROR_DST_BUFFER_END) {
			((IbisPushbackInputStream *)stream)->Unread(readLen);
			return ret;
		}
		utf8[0] = BAD_CHARACTER;
		srcLen = 1;
		utf8Len = 1;
	}
	((IbisPushbackInputStream *)stream)->Unread(readLen - srcLen);
	if (utf8Len != 0 && outMax >= utf8Len)
		email_memcpy(outBuf, utf8, utf8Len);
	return utf8Len;
}

int UTF8Encoder::DecodeBig5(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	uint32_t srcLen;
	uint32_t utf8Len;
	char utf8[4];
	char src[4];
	int readLen;
	int ret;

	readLen = stream->Read(src, 0, sizeof(src));
	if (readLen <= 0)
		return readLen;
	ret = sceCesBig5ToUtf8(s_big5ProfilePtr, (const uint8_t *)src, readLen, &srcLen,
			       (uint8_t *)utf8, sizeof(utf8), &utf8Len);
	if (ret != SCE_CES_OK) {
		if (ret == SCE_CES_ERROR_DST_BUFFER_END) {
			((IbisPushbackInputStream *)stream)->Unread(readLen);
			return ret;
		}
		utf8[0] = BAD_CHARACTER;
		srcLen = 1;
		utf8Len = 1;
	}
	((IbisPushbackInputStream *)stream)->Unread(readLen - srcLen);
	if (utf8Len != 0 && outMax >= utf8Len)
		email_memcpy(outBuf, utf8, utf8Len);
	return utf8Len;
}

int UTF8Encoder::DecodeEucCn(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	uint32_t srcLen;
	uint32_t utf8Len;
	char utf8[4];
	char src[4];
	int readLen;
	int ret;

	readLen = stream->Read(src, 0, sizeof(src));
	if (readLen <= 0)
		return readLen;
	ret = sceCesEucCnToUtf8(s_eucCnProfilePtr, (const uint8_t *)src, readLen, &srcLen,
				(uint8_t *)utf8, sizeof(utf8), &utf8Len);
	if (ret != SCE_CES_OK) {
		if (ret == SCE_CES_ERROR_DST_BUFFER_END) {
			((IbisPushbackInputStream *)stream)->Unread(readLen);
			return ret;
		}
		utf8[0] = BAD_CHARACTER;
		srcLen = 1;
		utf8Len = 1;
	}
	((IbisPushbackInputStream *)stream)->Unread(readLen - srcLen);
	if (utf8Len != 0 && outMax >= utf8Len)
		email_memcpy(outBuf, utf8, utf8Len);
	return utf8Len;
}

int UTF8Encoder::DecodeEucKr(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	uint32_t srcLen;
	uint32_t utf8Len;
	char utf8[4];
	char src[4];
	int readLen;
	int ret;

	readLen = stream->Read(src, 0, sizeof(src));
	if (readLen <= 0)
		return readLen;
	ret = sceCesEucKrToUtf8(s_eucKrProfilePtr, (const uint8_t *)src, readLen, &srcLen,
				(uint8_t *)utf8, sizeof(utf8), &utf8Len);
	if (ret != SCE_CES_OK) {
		if (ret == SCE_CES_ERROR_DST_BUFFER_END) {
			((IbisPushbackInputStream *)stream)->Unread(readLen);
			return ret;
		}
		utf8[0] = BAD_CHARACTER;
		srcLen = 1;
		utf8Len = 1;
	}
	((IbisPushbackInputStream *)stream)->Unread(readLen - srcLen);
	if (utf8Len != 0 && outMax >= utf8Len)
		email_memcpy(outBuf, utf8, utf8Len);
	return utf8Len;
}

int UTF8Encoder::DecodeEucJp(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	uint32_t srcLen;
	uint32_t utf8Len;
	char utf8[4];
	char src[4];
	int readLen;
	int ret;

	readLen = stream->Read(src, 0, sizeof(src));
	if (readLen <= 0)
		return readLen;
	ret = sceCesEucJpToUtf8(s_eucJpProfilePtr, (const uint8_t *)src, readLen, &srcLen,
				(uint8_t *)utf8, sizeof(utf8), &utf8Len);
	if (ret != SCE_CES_OK) {
		if (ret == SCE_CES_ERROR_DST_BUFFER_END) {
			((IbisPushbackInputStream *)stream)->Unread(readLen);
			return ret;
		}
		utf8[0] = BAD_CHARACTER;
		srcLen = 1;
		utf8Len = 1;
	}
	((IbisPushbackInputStream *)stream)->Unread(readLen - srcLen);
	if (utf8Len != 0 && outMax >= utf8Len)
		email_memcpy(outBuf, utf8, utf8Len);
	return utf8Len;
}

int UTF8Encoder::DecodeShiftJis(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	uint32_t srcLen;
	uint32_t utf8Len;
	char utf8[4];
	char src[4];
	int readLen;
	int ret;

	readLen = stream->Read(src, 0, sizeof(src));
	if (readLen <= 0)
		return readLen;
	ret = sceCesSJisToUtf8(s_sjisProfilePtr, (const uint8_t *)src, readLen, &srcLen,
			       (uint8_t *)utf8, sizeof(utf8), &utf8Len);
	if (ret != SCE_CES_OK) {
		if (ret == SCE_CES_ERROR_DST_BUFFER_END) {
			((IbisPushbackInputStream *)stream)->Unread(readLen);
			return ret;
		}
		utf8[0] = BAD_CHARACTER;
		srcLen = 1;
		utf8Len = 1;
	}
	((IbisPushbackInputStream *)stream)->Unread(readLen - srcLen);
	if (utf8Len != 0 && outMax >= utf8Len)
		email_memcpy(outBuf, utf8, utf8Len);
	return utf8Len;
}

int UTF8Encoder::DecodeIso2022Jp(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	uint32_t srcLen = 0;
	uint32_t utf8Len = 0;
	unsigned char ch;
	char sequence[16];
	int len = 0;
	int state = ESCAPE_NONE;
	int ret;

	email_memset(sequence, 0, sizeof(sequence));
	if (m_iso2022Charset == ISO2022_ASCII) {
		email_memcpy(sequence, s_escAscii, ESCAPE_SIZE);
		sequence[ESCAPE_SIZE] = 0;
		len = ESCAPE_SIZE;
	} else if (m_iso2022Charset == ISO2022_JIS_ROMAN) {
		email_memcpy(sequence, s_escJisRoman, ESCAPE_SIZE);
		sequence[ESCAPE_SIZE] = 0;
		len = ESCAPE_SIZE;
	} else if (m_iso2022Charset == ISO2022_JIS_KANA) {
		email_memcpy(sequence, s_escJisKana, ESCAPE_SIZE);
		sequence[ESCAPE_SIZE] = 0;
		len = ESCAPE_SIZE;
	} else if (m_iso2022Charset == ISO2022_JIS_C6226) {
		email_memcpy(sequence, s_escJisC6226, ESCAPE_SIZE);
		sequence[ESCAPE_SIZE] = 0;
		len = ESCAPE_SIZE;
	} else if (m_iso2022Charset == ISO2022_JIS_X0208) {
		email_memcpy(sequence, s_escJisX0208, ESCAPE_SIZE);
		sequence[ESCAPE_SIZE] = 0;
		len = ESCAPE_SIZE;
	} else if (m_iso2022Charset == ISO2022_JIS_X0212) {
		email_memcpy(sequence, s_escJisX0212, ESCAPE_SIZE);
		sequence[ESCAPE_SIZE] = 0;
		len = ESCAPE_SIZE;
	}

	for (;;) {
		ret = stream->Read((char *)&ch, 0, 1);
		if (ret <= 0)
			return ret;

		if (state == ESCAPE_NONE) {
			if (ch == ESC) {
				sequence[len++] = ch;
				sequence[len] = 0;
				state = ESCAPE_ESC;
			} else {
				sequence[len++] = ch;
				sequence[len] = 0;
				state = ESCAPE_CONVERT;
			}
		} else if (state == ESCAPE_ESC) {
			if (ch == ESC_SINGLE) {
				sequence[len++] = ch;
				sequence[len] = 0;
				state = ESCAPE_SINGLE;
			} else if (ch == ESC_DOUBLE) {
				sequence[len++] = ch;
				sequence[len] = 0;
				state = ESCAPE_DOUBLE;
			} else {
				((IbisPushbackInputStream *)stream)->Unread(1);
				sequence[--len] = 0;
				state = ESCAPE_CONVERT;
			}
		} else if (state == ESCAPE_SINGLE) {
			if (ch == s_escAscii[2]) {
				m_iso2022Charset = ISO2022_ASCII;
				sequence[len++] = ch;
				sequence[len] = 0;
				state = ESCAPE_TEXT;
			} else if (ch == s_escJisRoman[2]) {
				sequence[len++] = ch;
				sequence[len] = 0;
				m_iso2022Charset = ISO2022_JIS_ROMAN;
				state = ESCAPE_TEXT;
			} else if (ch == s_escJisKana[2]) {
				sequence[len++] = ch;
				sequence[len] = 0;
				m_iso2022Charset = ISO2022_JIS_KANA;
				state = ESCAPE_TEXT;
			} else {
				((IbisPushbackInputStream *)stream)->Unread(2);
				len -= 2;
				sequence[len] = 0;
				state = ESCAPE_CONVERT;
			}
		} else if (state == ESCAPE_DOUBLE) {
			if (ch == s_escJisC6226[2]) {
				sequence[len++] = ch;
				sequence[len] = 0;
				m_iso2022Charset = ISO2022_JIS_C6226;
				state = ESCAPE_TEXT;
			} else if (ch == s_escJisX0208[2]) {
				sequence[len++] = ch;
				sequence[len] = 0;
				m_iso2022Charset = ISO2022_JIS_X0208;
				state = ESCAPE_TEXT;
			} else if (ch == s_escJisX0212[2]) {
				sequence[len++] = ch;
				sequence[len] = 0;
				m_iso2022Charset = ISO2022_JIS_X0212;
				state = ESCAPE_TEXT;
			} else {
				((IbisPushbackInputStream *)stream)->Unread(2);
				len -= 2;
				sequence[len] = 0;
				state = ESCAPE_CONVERT;
			}
		} else if (state == ESCAPE_TEXT) {
			if (ch == ESC) {
				sequence[len++] = ch;
				sequence[len] = 0;
				state = ESCAPE_ESC;
			} else {
				sequence[len++] = ch;
				sequence[len] = 0;
				state = ESCAPE_CONVERT;
			}
		}

		if (len + 1 == sizeof(sequence)) {
			/* the sequence is full: start it again from the designation in force */
			if (m_iso2022Charset == ISO2022_ASCII) {
				email_memcpy(sequence, s_escAscii, ESCAPE_SIZE);
				sequence[ESCAPE_SIZE] = 0;
				len = ESCAPE_SIZE;
			} else if (m_iso2022Charset == ISO2022_JIS_ROMAN) {
				email_memcpy(sequence, s_escJisRoman, ESCAPE_SIZE);
				sequence[ESCAPE_SIZE] = 0;
				len = ESCAPE_SIZE;
			} else if (m_iso2022Charset == ISO2022_JIS_KANA) {
				email_memcpy(sequence, s_escJisKana, ESCAPE_SIZE);
				sequence[ESCAPE_SIZE] = 0;
				len = ESCAPE_SIZE;
			} else if (m_iso2022Charset == ISO2022_JIS_C6226) {
				email_memcpy(sequence, s_escJisC6226, ESCAPE_SIZE);
				sequence[ESCAPE_SIZE] = 0;
				len = ESCAPE_SIZE;
			} else if (m_iso2022Charset == ISO2022_JIS_X0208) {
				email_memcpy(sequence, s_escJisX0208, ESCAPE_SIZE);
				sequence[ESCAPE_SIZE] = 0;
				len = ESCAPE_SIZE;
			} else if (m_iso2022Charset == ISO2022_JIS_X0212) {
				email_memcpy(sequence, s_escJisX0212, ESCAPE_SIZE);
				sequence[ESCAPE_SIZE] = 0;
				len = ESCAPE_SIZE;
			}
		} else if (state == ESCAPE_CONVERT) {
			srcLen = 0;
			utf8Len = 0;
			ret = sceCesUcsStrConvertEncoding((SceCesUcsContext *)m_activeIso2022Context,
							  CES_TYPE_OTHER, sequence, len, &srcLen,
							  CES_TYPE_UTF8, outBuf, outMax, &utf8Len);
			if (ret == SCE_CES_OK)
				return utf8Len;
			if (ret == SCE_CES_ERROR_SRC_BUFFER_END) {
				state = ESCAPE_TEXT;
			} else if (ret == SCE_CES_ERROR_INVALID_PARAMETER) {
				*outBuf = BAD_CHARACTER;
				return 1;
			} else if (ret == SCE_CES_ERROR_INVALID_SRC_BUFFER) {
				*outBuf = BAD_CHARACTER;
				return 1;
			} else if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
				*outBuf = BAD_CHARACTER;
				return 1;
			} else if (ret == SCE_CES_ERROR_OUT_OF_CODE_RANGE) {
				*outBuf = BAD_CHARACTER;
				return 1;
			} else if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
				*outBuf = BAD_CHARACTER;
				return 1;
			} else {
				*outBuf = BAD_CHARACTER;
				return 1;
			}
		}
	}
}

int UTF8Encoder::DecodeUtf16(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	uint32_t utf16Len;
	uint16_t utf16;
	uint32_t utf8Len;
	char utf8[4];
	int ret;

	for (;;) {
		ret = stream->Read((char *)&utf16, 0, sizeof(utf16));
		if (ret <= 0 || ret == 1)
			return ret;
		if (utf16 != 0xfeff && utf16 != 0xfffe)
			break;
		m_byteOrderMark = utf16;
	}

	if (m_byteOrderMark == 0xfeff)
		ret = sceCesUtf16leToUtf8(&utf16, 1, &utf16Len, (uint8_t *)utf8, sizeof(utf8),
					  &utf8Len);
	else
		ret = sceCesUtf16beToUtf8(&utf16, 1, &utf16Len, (uint8_t *)utf8, sizeof(utf8),
					  &utf8Len);
	if (ret != SCE_CES_OK) {
		utf8Len = 1;
		utf8[0] = BAD_CHARACTER;
	}
	if (utf8Len != 0 && outMax >= utf8Len)
		email_memcpy(outBuf, utf8, utf8Len);
	return utf8Len;
}

inline int UTF8Encoder::DecodeUtf16be(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	uint32_t utf16Len;
	uint32_t utf8Len;
	uint16_t utf16;
	char utf8[4];
	int ret;

	ret = stream->Read((char *)&utf16, 0, sizeof(utf16));
	if (ret <= 0 || ret == 1)
		return ret;
	ret = sceCesUtf16beToUtf8(&utf16, 1, &utf16Len, (uint8_t *)utf8, sizeof(utf8), &utf8Len);
	if (ret != SCE_CES_OK) {
		utf8Len = 1;
		utf8[0] = BAD_CHARACTER;
	}
	if (utf8Len != 0 && outMax >= utf8Len)
		email_memcpy(outBuf, utf8, utf8Len);
	return utf8Len;
}

inline int UTF8Encoder::DecodeUtf16le(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	uint32_t utf16Len;
	uint32_t utf8Len;
	uint16_t utf16;
	char utf8[4];
	int ret;

	ret = stream->Read((char *)&utf16, 0, sizeof(utf16));
	if (ret <= 0)
		return ret;
	ret = sceCesUtf16leToUtf8(&utf16, 1, &utf16Len, (uint8_t *)utf8, sizeof(utf8), &utf8Len);
	if (ret != SCE_CES_OK) {
		utf8Len = 1;
		utf8[0] = BAD_CHARACTER;
	}
	if (utf8Len != 0 && outMax >= utf8Len)
		email_memcpy(outBuf, utf8, utf8Len);
	return utf8Len;
}

inline int UTF8Encoder::DecodeShiftJisInPlace(IbisInputStream *stream, char *outBuf,
					      unsigned int outMax)
{
	uint32_t srcLen;
	uint32_t utf8Len;
	char src[4];
	int readLen;
	int ret;

	readLen = stream->Read(src, 0, sizeof(src));
	if (readLen <= 0)
		return readLen;
	ret = sceCesSJisToUtf8(s_sjisProfilePtr, (const uint8_t *)src, readLen, &srcLen,
			       (uint8_t *)outBuf, outMax, &utf8Len);
	if (ret != SCE_CES_OK) {
		if (ret == SCE_CES_ERROR_DST_BUFFER_END) {
			((IbisPushbackInputStream *)stream)->Unread(readLen);
			return ret;
		}
		*outBuf = BAD_CHARACTER;
		srcLen = 1;
		utf8Len = 1;
	}
	((IbisPushbackInputStream *)stream)->Unread(readLen - srcLen);
	return utf8Len;
}

inline int UTF8Encoder::DecodeSbcs(const SceCesSbcsUcsProfile *profile, IbisInputStream *stream,
				   char *outBuf, unsigned int outMax)
{
	uint32_t utf8Len;
	char utf8[8];
	unsigned char sbc[1];
	int ret;

	ret = stream->Read((char *)sbc, 0, sizeof(sbc));
	if (ret <= 0)
		return ret;
	ret = sceCesSbcToUtf8(profile, sbc[0], (uint8_t *)utf8, sizeof(utf8), &utf8Len);
	if (ret != SCE_CES_OK) {
		utf8[0] = BAD_CHARACTER;
		utf8Len = 1;
	}
	if (utf8Len != 0 && outMax >= utf8Len)
		email_memcpy(outBuf, utf8, utf8Len);
	return utf8Len;
}

int UTF8Encoder::DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax)
{
	switch (m_sourceCharset) {
	case CHARSET_UTF8:
		return stream->Read(outBuf, 0, 1);
	case CHARSET_UTF16:
		return DecodeUtf16(stream, outBuf, outMax);
	case CHARSET_UTF16BE:
		return DecodeUtf16be(stream, outBuf, outMax);
	case CHARSET_UTF16LE:
		return DecodeUtf16le(stream, outBuf, outMax);
	case CHARSET_ISO2022JP:
		return DecodeIso2022Jp(stream, outBuf, outMax);
	case CHARSET_SHIFT_JIS:
		return DecodeShiftJisInPlace(stream, outBuf, outMax);
	case CHARSET_SHIFT_JIS_EXT:
		return DecodeShiftJis(stream, outBuf, outMax);
	case CHARSET_EUC_JP:
		return DecodeEucJp(stream, outBuf, outMax);
	case CHARSET_EUC_KR:
		return DecodeEucKr(stream, outBuf, outMax);
	case CHARSET_EUC_CN:
		return DecodeEucCn(stream, outBuf, outMax);
	case CHARSET_BIG5:
		return DecodeBig5(stream, outBuf, outMax);
	case CHARSET_US_ASCII:
		return DecodeSbcs(s_asciiProfile, stream, outBuf, outMax);
	case CHARSET_ISO8859_1:
		return DecodeSbcs(s_iso8859_1Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_2:
		return DecodeSbcs(s_iso8859_2Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_3:
		return DecodeSbcs(s_iso8859_3Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_4:
		return DecodeSbcs(s_iso8859_4Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_5:
		return DecodeSbcs(s_iso8859_5Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_6:
		return DecodeSbcs(s_iso8859_6Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_7:
		return DecodeSbcs(s_iso8859_7Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_8:
		return DecodeSbcs(s_iso8859_8Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_9:
		return DecodeSbcs(s_iso8859_9Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_10:
		return DecodeSbcs(s_iso8859_10Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_13:
		return DecodeSbcs(s_iso8859_13Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_14:
		return DecodeSbcs(s_iso8859_14Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_15:
		return DecodeSbcs(s_iso8859_15Profile, stream, outBuf, outMax);
	case CHARSET_ISO8859_16:
		return DecodeSbcs(s_iso8859_16Profile, stream, outBuf, outMax);
	case CHARSET_CP1250:
		return DecodeSbcs(s_cp1250Profile, stream, outBuf, outMax);
	case CHARSET_CP1251:
		return DecodeSbcs(s_cp1251Profile, stream, outBuf, outMax);
	case CHARSET_CP1252:
		return DecodeSbcs(s_cp1252Profile, stream, outBuf, outMax);
	case CHARSET_CP1253:
		return DecodeSbcs(s_cp1253Profile, stream, outBuf, outMax);
	case CHARSET_CP1254:
		return DecodeSbcs(s_cp1254Profile, stream, outBuf, outMax);
	case CHARSET_CP1255:
		return DecodeSbcs(s_cp1255Profile, stream, outBuf, outMax);
	case CHARSET_CP1256:
		return DecodeSbcs(s_cp1256Profile, stream, outBuf, outMax);
	case CHARSET_KOI8_R:
		return DecodeSbcs(s_koi8RProfile, stream, outBuf, outMax);
	case CHARSET_GB18030:
		return DecodeGb18030(stream, outBuf, outMax);
	default:
		return -1;
	}
}

int UTF8Encoder::SkipIso2022Jp(IbisInputStream *stream, int count)
{
	unsigned char buf[1024];
	int skipped = 0;
	int target = count + ESCAPE_SIZE;
	int designated = 0;

	for (;;) {
		int remaining;
		int size;
		int readLen;
		int keep;
		int i;

		if (skipped >= target) {
			((IbisPushbackInputStream *)stream)->Unread(ESCAPE_SIZE);
			return skipped - ESCAPE_SIZE;
		}
		remaining = target - skipped;
		size = sizeof(buf);
		if (remaining < ESCAPE_SIZE) {
			((IbisPushbackInputStream *)stream)->Unread(ESCAPE_SIZE - remaining);
			size = ESCAPE_SIZE;
		} else if (remaining < (int)sizeof(buf)) {
			size = remaining;
		}
		readLen = stream->Read((char *)buf, 0, size);
		if (readLen <= 0)
			return skipped;
		if (readLen < ESCAPE_SIZE) {
			((IbisPushbackInputStream *)stream)->Unread(readLen);
			return skipped;
		}

		/* keep the last escape sequence's designation, and an escape cut in two */
		keep = ESCAPE_SIZE - 1;
		for (i = readLen - 1; i - (ESCAPE_SIZE - 1) >= 0; i--) {
			if (buf[i - 2] != ESC)
				continue;
			if (buf[i - 1] == s_escAscii[1] && buf[i] == s_escAscii[2]) {
				m_iso2022Charset = ISO2022_ASCII;
				keep = designated;
				break;
			}
			if (buf[i - 1] == s_escJisRoman[1] && buf[i] == s_escJisRoman[2]) {
				m_iso2022Charset = ISO2022_JIS_ROMAN;
				keep = designated;
				break;
			}
			if (buf[i - 1] == s_escJisKana[1] && buf[i] == s_escJisKana[2]) {
				m_iso2022Charset = ISO2022_JIS_KANA;
				keep = designated;
				break;
			}
			if (buf[i - 1] == s_escJisC6226[1] && buf[i] == s_escJisC6226[2]) {
				m_iso2022Charset = ISO2022_JIS_C6226;
				keep = designated;
				break;
			}
			if (buf[i - 1] == s_escJisX0208[1] && buf[i] == s_escJisX0208[2]) {
				m_iso2022Charset = ISO2022_JIS_X0208;
				keep = designated;
				break;
			}
			if (buf[i - 1] == s_escJisX0212[1] && buf[i] == s_escJisX0212[2]) {
				m_iso2022Charset = ISO2022_JIS_X0212;
				keep = designated;
				break;
			}
		}
		((IbisPushbackInputStream *)stream)->Unread(keep);
		skipped += readLen - keep;
	}
}

int UTF8Encoder::Skip(IbisInputStream *stream, int count)
{
	char buf[1024];
	int skipped;
	int remaining;
	int size;
	int ret;

	switch (m_sourceCharset) {
	case CHARSET_UTF8:
	case CHARSET_UTF16:
	case CHARSET_UTF16BE:
	case CHARSET_UTF16LE:
	case CHARSET_SHIFT_JIS:
	case CHARSET_SHIFT_JIS_EXT:
	case CHARSET_EUC_JP:
	case CHARSET_EUC_KR:
	case CHARSET_EUC_CN:
	case CHARSET_BIG5:
	case CHARSET_US_ASCII:
	case CHARSET_ISO8859_1:
	case CHARSET_ISO8859_2:
	case CHARSET_ISO8859_3:
	case CHARSET_ISO8859_4:
	case CHARSET_ISO8859_5:
	case CHARSET_ISO8859_6:
	case CHARSET_ISO8859_7:
	case CHARSET_ISO8859_8:
	case CHARSET_ISO8859_9:
	case CHARSET_ISO8859_10:
	case CHARSET_ISO8859_13:
	case CHARSET_ISO8859_14:
	case CHARSET_ISO8859_15:
	case CHARSET_ISO8859_16:
	case CHARSET_CP1250:
	case CHARSET_CP1251:
	case CHARSET_CP1252:
	case CHARSET_CP1253:
	case CHARSET_CP1254:
	case CHARSET_CP1255:
	case CHARSET_CP1256:
	case CHARSET_KOI8_R:
	case CHARSET_GB18030:
		skipped = 0;
		remaining = count;
		for (;;) {
			size = remaining > sizeof(buf) ? sizeof(buf) : remaining;
			if (size <= 0)
				break;
			ret = stream->Read(buf, 0, size);
			if (ret <= 0)
				return ret;
			skipped += ret;
			remaining -= ret;
		}
		return skipped;
	case CHARSET_ISO2022JP:
		return SkipIso2022Jp(stream, count);
	default:
		return -1;
	}
}
