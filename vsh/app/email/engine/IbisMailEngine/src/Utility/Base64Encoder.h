#pragma once

#include "Object.h"
#include "InputStream.h"
#include "StringBase.h"

class BufferedInputStream;
class Base64EncodeInputStream;

class Base64Encoder : public IbisObject {
public:
	explicit Base64Encoder(IbisInputStream *stream);
	virtual ~Base64Encoder();

	void Reset();
	int EncodeBlock(const char *src, int srcLen, char *dst, int dstLen);
	Base64EncodeInputStream *GetInputStream();

	static StringBase *EncodeToString(const char *src, int srcLen);

private:
	IbisInputStream *m_stream;
};

class Base64EncodeInputStream : public IbisInputStream {
public:
	Base64EncodeInputStream(IbisInputStream *stream, Base64Encoder *encoder);
	virtual ~Base64EncodeInputStream();

	int ReadEncoded(char *buffer, int offset, int length, bool wrapLines);

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read() { return -1; }
	virtual void Close();
	virtual int GetPosition();

private:
	BufferedInputStream *m_buffered;
	Base64Encoder *m_encoder;
	char *m_encBuf;
	int m_encBufCap;
	int m_encBufLen;
	int m_encBufPos;
	int m_totalOut;
	char *m_rawBuf;
	int m_rawBufCap;
	bool m_eof;
};
