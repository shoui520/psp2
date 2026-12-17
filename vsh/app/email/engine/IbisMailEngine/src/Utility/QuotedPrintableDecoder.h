#pragma once

#include "Object.h"
#include "InputStream.h"
#include "StringBase.h"

class QuotedPrintableDecodeInputStream;

class QuotedPrintableDecoder : public IbisObject {
public:
	explicit QuotedPrintableDecoder(IbisPushbackInputStream *stream);
	virtual ~QuotedPrintableDecoder();

	void Reset();
	QuotedPrintableDecodeInputStream *GetInputStream(bool underscoreToSpace);

	static StringBase *DecodeToString(const char *src, int srcLen, bool underscoreToSpace);

private:
	IbisPushbackInputStream *m_stream;
};

class QuotedPrintableDecodeInputStream : public IbisInputStream {
public:
	QuotedPrintableDecodeInputStream(IbisPushbackInputStream *stream, bool underscoreToSpace);
	virtual ~QuotedPrintableDecodeInputStream();

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read();
	virtual void Close();
	virtual int GetPosition();
	virtual int ReadTail(void *buffer, int maxLen);

private:
	int DecodeBlock(char *dst, const char *src, int srcLen);

	IbisPushbackInputStream *m_stream;
	char *m_decBuf;
	int m_decBufCap;
	int m_decBufLen;
	int m_decBufPos;
	int m_totalOut;
	char *m_rawBuf;
	int m_rawBufCap;
	bool m_underscoreToSpace;
};
