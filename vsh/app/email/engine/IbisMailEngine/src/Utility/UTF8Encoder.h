#pragma once

#include "CharsetCodecBase.h"

extern "C" {
#include <UCS/ces_ucs.h>
}

/* any source character set to UTF-8, a character at a time through libSceCes */
class UTF8Encoder : public CharsetCodecBase {
public:
	UTF8Encoder();
	virtual ~UTF8Encoder();

	virtual void SetSourceCharset(int charsetId);
	virtual int GetMaxCharBytes() { return 6; }
	virtual int DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax);
	virtual int Skip(IbisInputStream *stream, int count);

private:
	int DecodeGb18030(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeBig5(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeEucCn(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeEucKr(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeEucJp(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeShiftJis(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeIso2022Jp(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeUtf16(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeUtf16be(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeUtf16le(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeShiftJisInPlace(IbisInputStream *stream, char *outBuf, unsigned int outMax);
	int DecodeSbcs(const SceCesSbcsUcsProfile *profile, IbisInputStream *stream, char *outBuf,
		       unsigned int outMax);
	int SkipIso2022Jp(IbisInputStream *stream, int count);

	/* the ISO-2022-JP escape sequences */
	static const int ESCAPE_CONVERT = -1;
	static const int ESC = 0x1b;
	static const int ESC_SINGLE = '(';
	static const int ESC_DOUBLE = '$';
	static const unsigned char s_escAscii[4];
	static const unsigned char s_escJisRoman[4];
	static const unsigned char s_escJisKana[4];
	static const unsigned char s_escJisC6226[4];
	static const unsigned char s_escJisX0208[4];
	static const unsigned char s_escJisX0212[4];

	uint16_t m_byteOrderMark;
	int m_iso2022Charset;
};
