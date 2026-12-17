#pragma once

#include "Object.h"
#include "BufferedInputStream.h"

class ImapUtf7DecodeInputStream;

class ImapUtf7Decoder : public IbisObject {
public:
	explicit ImapUtf7Decoder(IbisInputStream *stream);
	virtual ~ImapUtf7Decoder();

	void Reset();
	ImapUtf7DecodeInputStream *GetInputStream();

private:
	IbisInputStream *m_stream;
};

class ImapUtf7DecodeInputStream : public BufferedInputStream {
public:
	explicit ImapUtf7DecodeInputStream(IbisInputStream *stream);
	virtual ~ImapUtf7DecodeInputStream();

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read();
	virtual void Close();

	void Flush();

private:
	int DecodeBlock(const char *src, int srcLen, char *dst, int dstCap);

	bool m_inBase64;
	unsigned int m_bitBuf;
	int m_bitCount;
	char *m_outBuf;
	int m_outCap;
	int m_outLen;
	int m_outPos;
	int m_totalOut;
	char *m_inBuf;
	int m_inCap;
	bool m_eof;
};
