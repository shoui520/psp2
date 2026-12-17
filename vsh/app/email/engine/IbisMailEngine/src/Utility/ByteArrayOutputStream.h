#pragma once

#include "OutputStream.h"

class ByteArrayOutputStream : public IbisOutputStream {
public:
	ByteArrayOutputStream();
	virtual ~ByteArrayOutputStream();

	virtual int Write(const char *buffer, int offset, int length);
	virtual void Close();

	char *GetBuffer();
	int GetLength();
	void Reset();

private:
	char *m_buffer;
	int m_capacity;
	int m_length;
	int m_offset;
};
