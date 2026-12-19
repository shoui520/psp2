#include "ISO2022JPEncoder.h"
#include "../IbisMailEngine/PRXMain.h"

/* the libSceCes types of the conversion: UTF-8 in, the character set of the context out */
#define CES_TYPE_UTF8		8
#define CES_TYPE_OTHER		0x70

/* the longest ISO-2022-JP a character encodes to, escape sequences around it included */
#define ENCODE_BUFFER_SIZE	16

#define ESCAPE_SIZE		3

ISO2022JPEncoder::ISO2022JPEncoder() : m_kanjiMode(false)
{
}

ISO2022JPEncoder::~ISO2022JPEncoder()
{
}

void ISO2022JPEncoder::SetSourceCharset(int charsetId)
{
	m_sourceCharset = charsetId;
	InitIso2022Context();
}

int ISO2022JPEncoder::Encode(IbisInputStream *stream, char *outBuf, unsigned int outMax)
{
	const char kanjiIn[ESCAPE_SIZE] = {0x1b, '$', 'B'};
	const char asciiIn[ESCAPE_SIZE] = {0x1b, '(', 'B'};
	char ch;
	uint32_t utf8Len = 0;
	uint32_t jisLen = 0;
	char utf8[ENCODE_BUFFER_SIZE];
	char jis[ENCODE_BUFFER_SIZE];
	int count = 0;
	int ret;

	for (;;) {
		ret = stream->Read(&ch, 0, 1);
		if (ret < 0)
			return ret;
		if (ret == 0) {
			if (m_kanjiMode) {
				if (outMax < ESCAPE_SIZE)
					return SCE_CES_ERROR_DST_BUFFER_END;
				email_memcpy(outBuf, asciiIn, ESCAPE_SIZE);
				m_kanjiMode = false;
				return ESCAPE_SIZE;
			}
			return 0;
		}
		utf8[count++] = ch;
		utf8[count] = 0;
		utf8Len = 0;
		jisLen = 0;
		ret = sceCesUcsStrConvertEncoding((SceCesUcsContext *)m_activeIso2022Context,
						  CES_TYPE_UTF8, utf8, count, &utf8Len, CES_TYPE_OTHER,
						  jis, ENCODE_BUFFER_SIZE, &jisLen);
		if (ret == SCE_CES_OK) {
			uint32_t tailMin = ESCAPE_SIZE;
			uint32_t escapeLen = ESCAPE_SIZE;
			int start;
			int end;
			bool leaveKanji = false;
			int len;

			if (jisLen >= ESCAPE_SIZE) {
				if (email_memcmp(jis, kanjiIn, ESCAPE_SIZE) == 0) {
					start = 0;
					if (m_kanjiMode) {
						start = ESCAPE_SIZE;
						tailMin = ESCAPE_SIZE * 2;
					}
					m_kanjiMode = true;
				} else {
					if (m_kanjiMode)
						leaveKanji = true;
					start = 0;
					m_kanjiMode = false;
				}
			} else {
				if (m_kanjiMode)
					leaveKanji = true;
				start = 0;
				m_kanjiMode = false;
			}
			end = jisLen;
			if (jisLen >= tailMin &&
			    email_memcmp(&jis[jisLen - ESCAPE_SIZE], asciiIn, ESCAPE_SIZE) == 0)
				end -= ESCAPE_SIZE;
			if (end <= start)
				return SCE_CES_ERROR_SRC_BUFFER_END;
			len = end - start;
			if (outMax < len + (leaveKanji ? escapeLen : 0)) {
				((IbisPushbackInputStream *)stream)->Unread(count);
				return SCE_CES_ERROR_DST_BUFFER_END;
			}
			if (leaveKanji) {
				email_memcpy(outBuf, asciiIn, ESCAPE_SIZE);
				email_memcpy(outBuf + ESCAPE_SIZE, &jis[start], len);
				return len + ESCAPE_SIZE;
			}
			email_memcpy(outBuf, &jis[start], len);
			return len;
		}
		if (ret != SCE_CES_ERROR_SRC_BUFFER_END)
			return ret;
	}
}

int ISO2022JPEncoder::DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax)
{
	if (m_sourceCharset == 1)
		return Encode(stream, outBuf, outMax);
	return -1;
}
