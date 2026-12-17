#pragma once

#include "CharsetCodecBase.h"

class Iso8859_1Codec : public CharsetCodecBase {
public:
	Iso8859_1Codec();
	virtual ~Iso8859_1Codec();

	virtual void SetSourceCharset(int charsetId);
	virtual int GetMaxCharBytes() { return 2; }
	virtual int DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax);
};

class ShiftJisCodec : public CharsetCodecBase {
public:
	ShiftJisCodec();
	virtual ~ShiftJisCodec();

	virtual void SetSourceCharset(int charsetId);
	virtual int GetMaxCharBytes() { return 2; }
	virtual int DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax);
};

class Utf16Codec : public CharsetCodecBase {
public:
	Utf16Codec();
	virtual ~Utf16Codec();

	virtual void SetSourceCharset(int charsetId);
	virtual int GetMaxCharBytes() { return 4; }
	virtual int DecodeChunk(IbisInputStream *stream, char *outBuf, int outMax);
};
