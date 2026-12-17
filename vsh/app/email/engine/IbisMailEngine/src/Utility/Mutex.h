#pragma once

#include "Object.h"
#include <kernel/threadmgr.h>
#include <stddef.h>

class IbisMutex : public IbisObject {
public:
	explicit IbisMutex(const char *name);
	virtual ~IbisMutex();
	virtual int Lock();
	virtual int Unlock();

private:
	SceKernelLwMutexWork m_work;
};

class IbisScopedLock {
public:
	explicit IbisScopedLock(IbisMutex *mutex) : m_mutex(NULL)
	{
		if (mutex) {
			m_mutex = mutex;
			m_mutex->Lock();
		}
	}

	~IbisScopedLock()
	{
		if (m_mutex)
			m_mutex->Unlock();
	}

private:
	IbisMutex *m_mutex;
};
