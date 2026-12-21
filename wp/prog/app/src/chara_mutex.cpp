#include <kernel.h>
#include <stdint.h>

extern "C" {
int SceLibKernel_A7819967(void *work, int count, unsigned int *timeout);
int SceLibKernel_499EA781(void *work, int count);
int sceKernelCreateSema_16XX(const char *name, SceUInt attr, int initVal, int maxVal,
			     const SceKernelSemaOptParam *option);
}

int wpCharaCreateLwMutex(const char *name, SceKernelLwMutexWork *work)
{
	if (work == 0)
		return 1;
	unsigned char *bytes = reinterpret_cast<unsigned char *>(work);
	for (unsigned int i = 0; i < 0x20; i++)
		bytes[i] = 0;
	const char *mutexName = name;
	if (mutexName == 0)
		mutexName = "JfConcurrent::LwMutex";
	if (sceKernelCreateLwMutex(work, mutexName, 0x2000, 0, 0) < 0)
		return 2;
	return 0;
}

int wpCharaDeleteLwMutex(SceKernelLwMutexWork *work)
{
	if (work == 0)
		return 1;
	if (sceKernelDeleteLwMutex(work) != 0)
		return 3;
	return 0;
}

int wpCharaLockMutexObject(unsigned int *mutex)
{
	if (mutex == 0)
		return 1;
	int result;
	if (SceLibKernel_A7819967(mutex, 1, 0) != 0)
		result = 4;
	else
		result = 0;
	return result;
}

int wpCharaUnlockMutexObject(unsigned int *mutex)
{
	if (mutex == 0)
		return 1;
	int result;
	if (SceLibKernel_499EA781(mutex, 1) < 0)
		result = 6;
	else
		result = 0;
	return result;
}

int wpCharaTextureAllocLock(unsigned int *lock)
{
	return wpCharaLockMutexObject(lock);
}

int wpCharaTextureAllocUnlock(unsigned int *lock)
{
	return wpCharaUnlockMutexObject(lock);
}

int wpCharaCreateSemaphore(SceUID *sema, const char *name, int initVal, int maxVal)
{
	if (sema == 0)
		return 1;
	const char *semaName = name ? name : "JfConcurrent::Semaphore";
	*sema = sceKernelCreateSema_16XX(semaName, 0x2000, initVal, maxVal, 0);
	if (*sema < 0)
		return 2;
	return 0;
}

int wpCharaDeleteSemaphore(SceUID *sema)
{
	if (sema == 0)
		return 1;
	int result = sceKernelDeleteSema(*sema);
	if (result != 0)
		return 3;
	return 0;
}

int wpCharaWaitSemaphore(SceUID *sema)
{
	if (sema == 0)
		return 1;
	int result = sceKernelWaitSema(*sema, 1, 0);
	if (result != 0)
		return 4;
	return 0;
}

int wpCharaSignalSemaphore(SceUID *sema, int signal)
{
	if (sema == 0)
		return 1;
	int result = sceKernelSignalSema(*sema, signal);
	if (result != 0)
		return 4;
	return 0;
}

namespace JfConcurrent {

int clearThreadVfpExceptions()
{
	SceUInt32 clear = 0x0800009Fu;
	return sceKernelChangeThreadVfpException(clear, 0);
}

int initWorkerThread()
{
	return clearThreadVfpExceptions();
}

class ThreadBase {
public:
	ThreadBase() {}
	~ThreadBase() {}
};

class LwMutex : public ThreadBase {
public:
	LwMutex(const char *name);
	~LwMutex();
};

LwMutex::LwMutex(const char *name)
{
	wpCharaCreateLwMutex(name, reinterpret_cast<SceKernelLwMutexWork *>(this));
}

LwMutex::~LwMutex()
{
	wpCharaDeleteLwMutex(reinterpret_cast<SceKernelLwMutexWork *>(this));
}

LwMutex g_charaTextureAllocLock("Jf::iroha::allocatorMutex");

class ThreadImpl {
public:
	ThreadImpl()
		: m_thid(0), m_entry(0), m_arg(0), m_name(0), m_running(false), m_exitStatus(0)
	{
	}

	~ThreadImpl()
	{
		if (m_thid >= 0) {
			if (m_entry != 0) {
				/* original keeps an empty branch before delete */
			}
			sceKernelDeleteThread(m_thid);
			m_thid = -1;
		}
	}

	void run()
	{
		m_entry(m_arg);
	}

	static int entry(SceSize args, void *argp)
	{
		(void)args;
		ThreadImpl *self = *reinterpret_cast<ThreadImpl **>(argp);
		self->m_exitStatus = initWorkerThread();
		self->run();
		self->m_exitStatus = sceKernelExitThread(0);
		return 0;
	}

	int start(const char *name, void (*entryFn)(void *), void *arg,
		  unsigned int affinity, int priority, SceSize stackSize)
	{
		int cpuAffinityMask = 0;
		if ((affinity & 1u) != 0)
			cpuAffinityMask |= 0x10000;
		if ((affinity & 2u) != 0)
			cpuAffinityMask |= 0x20000;
		if ((affinity & 4u) != 0)
			cpuAffinityMask |= 0x40000;
		m_entry = entryFn;
		m_arg = arg;
		m_name = name;
		m_running = true;
		m_exitStatus = 0;
		m_thid = sceKernelCreateThread(m_name, &ThreadImpl::entry, priority,
					       stackSize, 0, cpuAffinityMask, 0);
		ThreadImpl *self = this;
		return sceKernelStartThread(m_thid, sizeof(self), &self);
	}

	void join()
	{
		if (m_running) {
			sceKernelWaitThreadEnd(m_thid, 0, 0);
			m_running = false;
		}
	}

	SceUID m_thid;
	void (*m_entry)(void *);
	void *m_arg;
	const char *m_name;
	bool m_running;
	int m_exitStatus;
};

class Thread : public ThreadBase {
public:
	Thread();
	~Thread();
	int start(const char *name, void (*entryFn)(void *), void *arg,
		  unsigned int affinity, int priority, SceSize stackSize);
	void join();

	ThreadImpl *m_impl;
};

Thread::Thread() : m_impl(0)
{
	m_impl = new ThreadImpl();
}

Thread::~Thread()
{
	if (m_impl != 0) {
		delete m_impl;
		m_impl = 0;
	}
}

int Thread::start(const char *name, void (*entryFn)(void *), void *arg,
		  unsigned int affinity, int priority, SceSize stackSize)
{
	return m_impl->start(name, entryFn, arg, affinity, priority, stackSize);
}

void Thread::join()
{
	m_impl->join();
}

} // namespace JfConcurrent
