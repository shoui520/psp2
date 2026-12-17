#pragma once

#include "OutputStream.h"

class BufferedOutputStream : public IbisOutputStream {
public:
	BufferedOutputStream(IbisOutputStream *stream, bool autoFlush);
	virtual ~BufferedOutputStream();

	virtual int Write(const char *buffer, int offset, int length);
	virtual void Close();

private:
	int FlushBuffer();

	IbisOutputStream *m_stream;
	char *m_buffer;
	int m_bufSize;
	int m_bufMask;
	int m_readPos;
	int m_writePos;
	bool m_autoFlush;
};
