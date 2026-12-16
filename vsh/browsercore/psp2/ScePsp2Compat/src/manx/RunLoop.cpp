#include <manx/RunLoop.h>
#include <manx/TimerManager.h>

#include <pthread.h>
#include <rtc.h>
#include <string.h>

extern "C" SceUInt64 sceRtcGetAccumulativeTime(void);

namespace Manx {

class RunLoopImpl : public RunLoop {
public:
	class Timer : public RunLoop::Timer, public TimerManager::Timer {
	public:
		Timer(RunLoopImpl *runLoop, RunLoop::Function *function);
		virtual ~Timer();

		virtual void startOneShot(double interval);
		virtual void startRepeating(double interval);
		virtual void stop();
		virtual bool isActive();

		void fire();

	private:
		RunLoop::Function *m_function;
		RunLoopImpl *m_runLoop;
	};

	RunLoopImpl();
	virtual ~RunLoopImpl();

	bool init();
	virtual RunLoop::Timer *createTimer(RunLoop::Function *function);
	virtual void quit();

	static bool initStatic();
	static RunLoopImpl *current();
	static void poll();
	static void run();

	static pthread_key_t s_key;

private:
	pthread_mutex_t m_mutex;
	pthread_cond_t m_cond;
	TimerManager m_timerManager;
	bool m_quit;
};

pthread_key_t RunLoopImpl::s_key = 0x40;

static void destroyRunLoop(void *ptr)
{
	delete static_cast<RunLoopImpl *>(ptr);
}

bool RunLoopImpl::initStatic()
{
	return pthread_key_create(&s_key, destroyRunLoop) == 0;
}

bool RunLoop::init()
{
	return RunLoopImpl::initStatic();
}

bool RunLoopImpl::init()
{
	pthread_mutexattr_t attr;
	if (pthread_mutexattr_init(&attr) != 0)
		return false;
	int err = pthread_mutex_init(&m_mutex, &attr);
	pthread_mutexattr_destroy(&attr);
	if (err != 0)
		return false;
	if (pthread_cond_init_sce(&m_cond, &m_mutex, 0) != 0) {
		pthread_mutex_destroy(&m_mutex);
		return false;
	}
	return true;
}

RunLoopImpl::RunLoopImpl()
	: m_quit(false)
{
}

RunLoopImpl *RunLoopImpl::current()
{
	RunLoopImpl *loop = static_cast<RunLoopImpl *>(pthread_getspecific(s_key));
	if (!loop) {
		loop = new RunLoopImpl();
		if (loop->init())
			pthread_setspecific(s_key, loop);
	}
	return loop;
}

RunLoop *RunLoop::current()
{
	return RunLoopImpl::current();
}

void RunLoopImpl::Timer::fire()
{
	m_function->call();
}

void RunLoopImpl::poll()
{
	RunLoopImpl *loop = current();
	if (!loop)
		return;
	pthread_mutex_lock(&loop->m_mutex);
	Timer *timer = static_cast<Timer *>(loop->m_timerManager.firedTimer(sceRtcGetAccumulativeTime()));
	pthread_mutex_unlock(&loop->m_mutex);
	if (timer)
		timer->fire();
}

void RunLoopImpl::run()
{
	RunLoopImpl *loop = current();
	if (!loop)
		return;
	while (true) {
		pthread_mutex_lock(&loop->m_mutex);
		if (loop->m_quit) {
			loop->m_quit = false;
			pthread_mutex_unlock(&loop->m_mutex);
			return;
		}
		double delay = loop->m_timerManager.nextFireDelay(sceRtcGetAccumulativeTime());
		if (delay < 0.0) {
			pthread_cond_wait(&loop->m_cond, &loop->m_mutex);
		} else if (delay > 0.0 && delay < 2000.0) {
			pthread_cond_timedwait_relative_sce(&loop->m_cond, &loop->m_mutex,
				static_cast<unsigned int>(delay * 1000.0 * 1000.0));
		} else if (delay > 0.0) {
			SceDateTime epoch;
			epoch.year = 1970;
			epoch.month = 1;
			epoch.day = 1;
			epoch.hour = 0;
			epoch.minute = 0;
			epoch.second = 0;
			epoch.microsecond = 0;
			SceRtcTick nowTick;
			SceRtcTick epochTick;
			sceRtcGetCurrentTick(&nowTick);
			sceRtcGetTick(&epoch, &epochTick);
			uint64_t diff = nowTick.tick - epochTick.tick;
			uint32_t sec = static_cast<uint32_t>(diff / 1000000ULL);
			uint32_t usec = static_cast<uint32_t>(diff) - sec * 1000000U;
			struct timespec ts;
			ts.tv_sec = static_cast<long>(sec) + static_cast<int>(delay);
			ts.tv_nsec = static_cast<long>(static_cast<uint64_t>(usec) * 1000ULL)
				+ static_cast<int>((delay - static_cast<double>(static_cast<int>(delay))) * 1000000000.0);
			if (ts.tv_nsec >= 1000000000) {
				ts.tv_sec += 1;
				ts.tv_nsec -= 1000000000;
			}
			pthread_cond_timedwait(&loop->m_cond, &loop->m_mutex, &ts);
		}
		pthread_mutex_unlock(&loop->m_mutex);
		poll();
	}
}

void RunLoop::run()
{
	RunLoopImpl::run();
}

void RunLoop::poll()
{
	RunLoopImpl::poll();
}

RunLoopImpl::~RunLoopImpl()
{
	pthread_mutex_destroy(&m_mutex);
	pthread_cond_destroy(&m_cond);
}

RunLoopImpl::Timer::Timer(RunLoopImpl *runLoop, RunLoop::Function *function)
	: m_function(function)
	, m_runLoop(runLoop)
{
}

RunLoop::Timer *RunLoopImpl::createTimer(RunLoop::Function *function)
{
	return new Timer(this, function);
}

void RunLoopImpl::quit()
{
	pthread_mutex_lock(&m_mutex);
	m_quit = true;
	pthread_cond_broadcast(&m_cond);
	pthread_mutex_unlock(&m_mutex);
}

void RunLoopImpl::Timer::stop()
{
	pthread_mutex_lock(&m_runLoop->m_mutex);
	m_runLoop->m_timerManager.stopTimer(this);
	pthread_mutex_unlock(&m_runLoop->m_mutex);
}

RunLoopImpl::Timer::~Timer()
{
	stop();
	delete m_function;
}

void RunLoopImpl::Timer::startOneShot(double interval)
{
	pthread_mutex_lock(&m_runLoop->m_mutex);
	m_runLoop->m_timerManager.startOneShot(sceRtcGetAccumulativeTime(), this, interval);
	pthread_cond_broadcast(&m_runLoop->m_cond);
	pthread_mutex_unlock(&m_runLoop->m_mutex);
}

void RunLoopImpl::Timer::startRepeating(double interval)
{
	pthread_mutex_lock(&m_runLoop->m_mutex);
	m_runLoop->m_timerManager.startRepeating(sceRtcGetAccumulativeTime(), this, interval);
	pthread_cond_broadcast(&m_runLoop->m_cond);
	pthread_mutex_unlock(&m_runLoop->m_mutex);
}

bool RunLoopImpl::Timer::isActive()
{
	pthread_mutex_lock(&m_runLoop->m_mutex);
	bool active = m_runLoop->m_timerManager.isActive(this);
	pthread_mutex_unlock(&m_runLoop->m_mutex);
	return active;
}

} // namespace Manx
