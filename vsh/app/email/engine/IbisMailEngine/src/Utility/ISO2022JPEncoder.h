#pragma once

#include "CharsetCodecBase.h"

/* UTF-8 to ISO-2022-JP, a character at a time through libSceCes's ISO-2022 context */
class ISO2022JPEncoder : public CharsetCodecBase {
public:
	ISO2022JPEncoder();
	virtual ~ISO2022JPEncoder();

	virtual void SetSourceCharset(int charsetId);
	virtual int GetMaxCharBytes() { return 7; }
	virtual int DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax);

private:
	int Encode(IbisInputStream *stream, char *outBuf, unsigned int outMax);

	bool m_kanjiMode;
};
