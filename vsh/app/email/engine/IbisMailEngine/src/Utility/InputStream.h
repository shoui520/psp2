#pragma once

#include "Object.h"
#include "Mutex.h"

class IbisInputStream : public IbisObject {
public:
	IbisInputStream();
	virtual ~IbisInputStream() = 0;

	virtual int Read(char *buffer, int offset, int length);
	virtual int Read();
	virtual void Close();
	virtual int Skip(int count);
	virtual int GetPosition();
	virtual int ReadTail(void *buffer, int maxLen);

	static int FilterControlChars(char *dst, const char *src, unsigned int length);

protected:
	IbisMutex *m_mutex;
};

class IbisPushbackInputStream : public IbisInputStream {
public:
	virtual ~IbisPushbackInputStream() {}

	virtual int ReadFiltered(char *buffer, int offset, int length) = 0;
	virtual void Unread(int count) = 0;
};
