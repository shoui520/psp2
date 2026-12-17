#pragma once

#include "Object.h"
#include "Mutex.h"

class ResponseBufferStream : public IbisObject {
public:
	ResponseBufferStream();
	virtual ~ResponseBufferStream();

	int Init();
	int Write(const char *data, int length);
	int Read(char *dst, int length);
	int GetFreeSpace() const;
	int GetAvailable() const;
	int GetLineLength() const;
	void Reset();

private:
	int WriteInternal(const char *data, int length);
	int ReadInternal(char *dst, int length);

	IbisMutex *m_mutex;
	char *m_buffer;
	int m_size;
	int m_writePos;
	int m_readPos;
};
