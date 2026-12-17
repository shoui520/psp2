#pragma once

#include "InputStream.h"

class BufferedInputStream : public IbisPushbackInputStream {
public:
	BufferedInputStream(IbisInputStream *stream, int keepSize, bool ownStream);
	virtual ~BufferedInputStream();

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read();
	virtual void Close();
	virtual int Skip(int count);
	virtual int GetPosition();
	virtual int ReadFiltered(char *buffer, int offset, int length);
	virtual void Unread(int count);
	virtual bool IsEof();

protected:
	void FillBuffer();

	IbisInputStream *m_stream;
	bool m_ownStream;
	char *m_buffer;
	int m_bufSize;
	int m_bufMask;
	int m_readPos;
	int m_writePos;
	int m_keepSize;
};
