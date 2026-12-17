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
	virtual int Available();
	virtual int GetPosition();
	virtual int Skip(int count);

	static int FilterControlChars(char *dst, const char *src, unsigned int length);

protected:
	IbisMutex *m_mutex;
};
