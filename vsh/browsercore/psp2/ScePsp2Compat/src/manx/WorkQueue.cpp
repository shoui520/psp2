#include <manx/WorkQueue.h>
#include <manx/TimerManager.h>
#include <kernel/threadmgr.h>
#include <pthread.h>
#include <rtc.h>

namespace Manx {

class WorkQueueImpl : public WorkQueue {
public:
	class Timer : public TimerManager::Timer {
	public:
		Timer(WorkQueue::Function *function);
		virtual ~Timer() { delete m_function; }
		void fire();

	private:
		WorkQueue::Function *m_function;
	};

	static WorkQueue *create(const char *name);

	WorkQueueImpl(const char *name);
	virtual ~WorkQueueImpl();

	bool init();
	virtual bool startThread();
	virtual void destroy();
	virtual void dispatchAfterDelay(Function *function, double delay);
	virtual void registerSocketEventHandler(Pipe::Handle socket, Function *function);
	virtual void unregisterSocketEventHandler(Pipe::Handle socket);

	void wakeUp();
	void quit();
	bool run();

	static void *workThread(void *arg);

private:
	pthread_t m_thread;
	pthread_mutex_t m_mutex;
	TimerManager m_timerManager;
	SceUID m_event;
	Pipe::Handle m_socket;
	WorkQueue::Function *m_socketHandler;
	bool m_quit;
};

bool WorkQueueImpl::init()
{
	if (pthread_mutex_init(&m_mutex, 0) != 0)
		return false;
	m_event = sceKernelCreateSimpleEvent("SceManxWorkQueue", 0x100, 0, 0);
	if (m_event < 0)
		return false;
	return true;
}

WorkQueueImpl::WorkQueueImpl(const char *name)
	: m_socket(-1)
	, m_socketHandler(0)
	, m_quit(false)
{
	(void)name;
}

WorkQueue *WorkQueueImpl::create(const char *name)
{
	WorkQueueImpl *impl = new WorkQueueImpl(name);
	if (!impl->init())
		return 0;
	return impl;
}

WorkQueue *WorkQueue::create(const char *name)
{
	return WorkQueueImpl::create(name);
}

WorkQueueImpl::~WorkQueueImpl()
{
	sceKernelDeleteSimpleEvent(m_event);
	pthread_mutex_destroy(&m_mutex);
	delete m_socketHandler;
}

bool WorkQueueImpl::startThread()
{
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	return pthread_create(&m_thread, &attr, workThread, this) == 0;
}

void WorkQueueImpl::wakeUp()
{
	sceKernelSetEvent(m_event, 0x1000000, 0);
}

void WorkQueueImpl::quit()
{
	pthread_mutex_lock(&m_mutex);
	m_quit = true;
	pthread_mutex_unlock(&m_mutex);
	wakeUp();
}

void WorkQueueImpl::destroy()
{
	quit();
}

WorkQueueImpl::Timer::Timer(WorkQueue::Function *function)
	: TimerManager::Timer()
	, m_function(function)
{
}

void WorkQueueImpl::dispatchAfterDelay(Function *function, double delay)
{
	pthread_mutex_lock(&m_mutex);
	Timer *timer = new Timer(function);
	m_timerManager.startOneShot(sceRtcGetAccumulativeTime(), timer, delay);
	pthread_mutex_unlock(&m_mutex);
	wakeUp();
}

void WorkQueueImpl::registerSocketEventHandler(Pipe::Handle socket, Function *function)
{
	pthread_mutex_lock(&m_mutex);
	m_socket = socket;
	if (m_socketHandler != function)
		delete m_socketHandler;
	m_socketHandler = function;
	pthread_mutex_unlock(&m_mutex);
	wakeUp();
}

void WorkQueueImpl::unregisterSocketEventHandler(Pipe::Handle socket)
{
	(void)socket;
	pthread_mutex_lock(&m_mutex);
	m_socket = -1;
	delete m_socketHandler;
	m_socketHandler = 0;
	pthread_mutex_unlock(&m_mutex);
	wakeUp();
}

void WorkQueueImpl::Timer::fire()
{
	m_function->call();
}

bool WorkQueueImpl::run()
{
	while (true) {
		SceKernelWaitEvent events[3];
		int count = 1;

		pthread_mutex_lock(&m_mutex);
		events[0].eventId = m_event;
		events[0].eventPattern = 0x1000000;
		if (m_socket != -1) {
			events[1].eventId = ScePsp2Compat_24A4D0BD(PipePool::get(), m_socket, true);
			events[1].eventPattern = 0x21a;
			events[2].eventId = ScePsp2Compat_24A4D0BD(PipePool::get(), m_socket, false);
			events[2].eventPattern = 0x219;
			count = 3;
		}
		double delay = m_timerManager.nextFireDelay(sceRtcGetAccumulativeTime());
		bool shouldQuit = m_quit;
		pthread_mutex_unlock(&m_mutex);

		if (shouldQuit)
			break;

		SceUInt32 timeout;
		SceUInt32 *timeoutPtr = 0;
		if (delay >= 0.0) {
			timeout = (SceUInt32)(delay * 1000.0 * 1000.0);
			timeoutPtr = &timeout;
		}

		SceKernelResultEvent results[3];
		int numResults = sceKernelWaitMultipleEvents(events, count, 1, results, timeoutPtr);

		WorkQueue::Function *socketHandler = 0;
		pthread_mutex_lock(&m_mutex);
		for (int i = 0; i < numResults; ++i) {
			if (results[i].eventId != m_event) {
				socketHandler = m_socketHandler;
				break;
			}
		}
		Timer *timer = static_cast<Timer *>(m_timerManager.firedTimer(sceRtcGetAccumulativeTime()));
		pthread_mutex_unlock(&m_mutex);

		if (socketHandler)
			socketHandler->call();
		if (timer) {
			timer->fire();
			delete timer;
		}
	}
	return true;
}

void *WorkQueueImpl::workThread(void *arg)
{
	WorkQueueImpl *impl = static_cast<WorkQueueImpl *>(arg);
	impl->run();
	delete impl;
	return 0;
}

} // namespace Manx
