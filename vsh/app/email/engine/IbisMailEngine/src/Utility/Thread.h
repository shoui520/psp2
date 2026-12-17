#pragma once

#include "Object.h"
#include "Mutex.h"
#include <kernel/threadmgr.h>

class IbisThread : public IbisObject {
public:
	IbisThread(const char *name, SceSize stackSize, int priority, int cpuAffinityMask);
	virtual ~IbisThread();

	virtual void Run() = 0;

	int Start();
	void Stop();
	int Join();

	static SceUInt64 GetProcessTimeWide();
	static int Sleep(int millis);

protected:
	static int ThreadEntry(SceSize args, void *argp);

	SceUID m_threadId;
	int m_stopped;
	bool m_isFinished;
	IbisThread *m_selfPtr;
	IbisMutex m_mutex;
};
