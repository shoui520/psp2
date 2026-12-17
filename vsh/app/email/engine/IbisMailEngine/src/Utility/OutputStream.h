#pragma once

#include "Object.h"
#include "Mutex.h"

class IbisOutputStream : public IbisObject {
public:
	IbisOutputStream();
	virtual ~IbisOutputStream();

	virtual int Write(const char *buffer, int offset, int length);
	virtual void Close();
	void Flush();

protected:
	IbisMutex *m_mutex;
};
