#include "wps_spi.h"
#include <kernel/error.h>
#include <kernel/threadmgr.h>

namespace WPS {
namespace SPI {

static int s_timerThreadPriority = 0x1000010a;
static const SceSize s_timerThreadStackSize = 0x1000;

/* vtable 0x81081214 */
class PspPeriodicTimer : public PeriodicTimer {
public:
	explicit PspPeriodicTimer(PeriodicTimerListener *listener)
		: _listener(listener)
		, _periodMs(0)
		, _logger("WPS.SPI.PspPeriodicTimer")
		, _threadId(-1)
		, _event(Event::newInstance())
		, _mutex(Mutex::newInstance())
	{
	}

	/* 0x8103be34 / 0x8103be70 */
	virtual ~PspPeriodicTimer()
	{
		stop();
		delete _mutex;
		delete _event;
	}

	/* 0x8103be84 */
	virtual void start(unsigned long periodMs)
	{
		_logger.debug("start()");
		if (isRunning()) {
			_logger.debug("already started");
			return;
		}
		_periodMs = periodMs;
		deleteThread();
		_event->clear();
		{
			std::string name = makeKernelObjectName(this, "PeriodicTimer");
			_threadId = sceKernelCreateThread(
				name.c_str(),
				threadEntry,
				s_timerThreadPriority,
				s_timerThreadStackSize,
				0,
				0,
				NULL);
		}
		if (_threadId < 0) {
			_logger.error("sceKernelCreateThread failed: %x", _threadId);
			return;
		}
		PspPeriodicTimer *self = this;
		int ret = sceKernelStartThread(_threadId, sizeof(self), &self);
		if (ret < 0) {
			_logger.error("sceKernelStartThread failed: %x", ret);
			deleteThread();
		}
	}

	/* 0x8103bd88 */
	virtual void stop()
	{
		_logger.debug("stop()");
		if (!isRunning()) {
			_logger.debug("already stopped");
			deleteThread();
			return;
		}
		_event->signal();
		SceUInt timeout = 30000000;
		_logger.debug("waiting for thread to finish...");
		int ret = sceKernelWaitThreadEndCB(_threadId, NULL, &timeout);
		_logger.debug("done waiting");
		if (ret < 0)
			_logger.warn("sceKernelWaitThreadEndCB failed: %x", ret);
		deleteThread();
	}

	/* 0x8103bf70 */
	virtual bool isRunning()
	{
		if (_threadId < 0)
			return false;
		SceUInt timeout = 0;
		return sceKernelWaitThreadEndCB(_threadId, NULL, &timeout) == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT;
	}

	/* 0x8103bfb8 */
	virtual void setPeriod(unsigned long periodMs)
	{
		_mutex->lock();
		_periodMs = periodMs;
		_mutex->unlock();
	}

	/* 0x8103bfd4 */
	virtual unsigned long getPeriod()
	{
		_mutex->lock();
		unsigned long period = _periodMs;
		_mutex->unlock();
		return period;
	}

private:
	/* 0x8103bd48 */
	void deleteThread()
	{
		if (_threadId >= 0) {
			_logger.debug("deleting thread: %x", _threadId);
			int ret = sceKernelDeleteThread(_threadId);
			if (ret < 0)
				_logger.warn("sceKernelDeleteThread failed: %x", ret);
			_threadId = -1;
		}
	}

	/* 0x8103bff0 */
	void run()
	{
		_logger.debug("thread started");
		if (!_listener->onStarting()) {
			_logger.debug("onStarting returned stop");
			return;
		}
		while (_event->wait(getPeriod()) > 0) {
			if (!_listener->onTimerTick()) {
				_logger.debug("onTimerTick returned stop");
				break;
			}
		}
		_logger.debug("stopping...");
		_listener->onStopping();
	}

	/* 0x8103c070 */
	static int threadEntry(SceSize args, void *argp)
	{
		(void)args;
		PspPeriodicTimer *self = *(PspPeriodicTimer **)argp;
		self->run();
		return 0;
	}

	PeriodicTimerListener *_listener;
	unsigned long _periodMs;
	Logger _logger;
	SceUID _threadId;
	Event *_event;
	Mutex *_mutex;
};

/* 0x8100f888 */
PeriodicTimer *PeriodicTimer::newInstance(PeriodicTimerListener *listener)
{
	return new PspPeriodicTimer(listener);
}

} /* namespace SPI */
} /* namespace WPS */
