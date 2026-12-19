#pragma once

#include "../Utility/Thread.h"
#include "RequestBase.h"

class WorkerThread;

class TaskThread : public IbisThread, public RequestBase {
public:
	explicit TaskThread(WorkerThread *worker);
	virtual ~TaskThread();
	virtual void Run();
	virtual bool IsCanceled(bool ignoreLock);

	void SetSequenceId(int sequenceId) { m_sequenceId = sequenceId; }

private:
	WorkerThread *m_worker;
	int m_sequenceId;
};
