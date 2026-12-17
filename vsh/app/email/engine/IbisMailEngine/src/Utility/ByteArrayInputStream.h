#pragma once

#include "InputStream.h"

class ByteArrayInputStream : public IbisPushbackInputStream {
public:
	ByteArrayInputStream(const char *data, int offset, int end, bool copy);
	virtual ~ByteArrayInputStream();

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read();
	virtual void Close();
	virtual int GetPosition();
	virtual int ReadFiltered(char *buffer, int offset, int length);
	virtual void Unread(int count);

private:
	char *m_buffer;
	int m_length;
	int m_pos;
	bool m_ownBuffer;
};

class ByteArrayLineInputStream : public IbisPushbackInputStream {
public:
	ByteArrayLineInputStream(const char *data, int length);
	virtual ~ByteArrayLineInputStream();

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read();
	virtual void Close();
	virtual int GetPosition();
	virtual int ReadTail(void *buffer, int maxLen);
	virtual int ReadFiltered(char *buffer, int offset, int length);
	virtual void Unread(int count);

private:
	const char *m_buffer;
	int m_length;
	int m_pos;
	int m_tailLen;
	char m_tailBuf[16];
};
