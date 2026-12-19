#pragma once

#include "Object.h"

class CharsetCodecBase;
class IbisInputStream;
class StringBase;

class CharsetConverter : public IbisObject {
public:
	CharsetConverter(IbisInputStream *stream, int sourceCharset);
	virtual ~CharsetConverter();
	void ReleaseCodec();
	IbisInputStream *GetInputStream(int targetCharset);

	static StringBase *DecodeImapUtf7(const char *text, int length);

	static const char *GetCharsetName(int charset);
	static int GetCharsetId(const char *name);
	static int GetCharsetId(const StringBase *name);

private:
	CharsetCodecBase *CreateCodec(int targetCharset);

	int m_sourceCharset;
	int m_targetCharset;
	IbisInputStream *m_stream;
	CharsetCodecBase *m_codec;
};
