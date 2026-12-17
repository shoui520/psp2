#pragma once

#include "Object.h"
#include "InputStream.h"
#include "StringBase.h"

class Base64DecodeInputStream;

class Base64Decoder : public IbisObject {
public:
	explicit Base64Decoder(IbisPushbackInputStream *stream);
	virtual ~Base64Decoder();

	void Reset();
	Base64DecodeInputStream *GetInputStream();

	static int DecodeBlock(const char *src, int srcLen, char *dst, int dstLen);
	static StringBase *DecodeToString(const char *src, int srcLen);

private:
	IbisPushbackInputStream *m_stream;
};

class Base64DecodeInputStream : public IbisInputStream {
public:
	explicit Base64DecodeInputStream(IbisPushbackInputStream *stream);
	virtual ~Base64DecodeInputStream();

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read();
	virtual void Close();
	virtual int GetPosition();
	virtual int ReadTail(void *buffer, int maxLen);

private:
	IbisPushbackInputStream *m_stream;
	char *m_decBuf;
	int m_decBufCap;
	int m_decBufLen;
	int m_decBufPos;
	int m_totalOut;
	char *m_rawBuf;
	int m_rawBufCap;
};
