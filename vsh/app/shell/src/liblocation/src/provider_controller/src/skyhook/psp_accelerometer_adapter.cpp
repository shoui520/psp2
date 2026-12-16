#include "wps_spi.h"
#include <algorithm>
#include <memory>

namespace std {
template <>
inline __attribute__((noinline)) void
swap<WPS::SPI::AccelerationSample>(WPS::SPI::AccelerationSample &left, WPS::SPI::AccelerationSample &right)
{
	WPS::SPI::AccelerationSample tmp = left;
	left = right;
	right = tmp;
}

template <>
inline __attribute__((noinline))
vector<WPS::SPI::AccelerationSample>::vector()
	: _Mybase()
{
}
} /* namespace std */

extern "C" {
struct ScePosMotionState {
	unsigned int counter;
	float accX;
	float accY;
	float accZ;
	unsigned char reserved[0xc0];
};
int scePosMotionGetState(ScePosMotionState *outState);
}

namespace WPS {
namespace SPI {

/* primary vtable 0x81080228, secondary vtable 0x81080254 */
class PspAccelerometerAdapter : public AccelerometerAdapter, public PeriodicTimerListener {
public:
	/* 0x81039014 */
	PspAccelerometerAdapter()
		: _logger("WPS.SPI.PspAccelerometerAdapter")
		, _samples()
		, _isOpen(false)
		, _mutex(Mutex::newInstance())
		, _timer(PeriodicTimer::newInstance(this))
		, _lastCounter(-1)
	{
		_samples.reserve(40);
	}

	/* 0x810395ec / 0x81039640 */
	__attribute__((noinline))
	virtual ~PspAccelerometerAdapter()
	{
		close();
		delete _mutex;
	}

	/* 0x81039674 */
	virtual std::string description()
	{
		return std::string("PspAccelerometerAdapter");
	}

	/* 0x810396b4 */
	virtual int open()
	{
		if (_isOpen) {
			_logger.debug("already open");
			return 0;
		}
		_timer->start(100);
		if (!_timer->isRunning()) {
			_logger.warn("periodic timer start failed");
			return -1;
		}
		_logger.info("opened");
		_isOpen = true;
		return 0;
	}

	/* 0x810395ac */
	virtual void close()
	{
		if (!_isOpen) {
			_logger.debug("already closed");
			return;
		}
		_timer->stop();
		_logger.info("closed");
		_samples.clear();
		_isOpen = false;
	}

	/* 0x81039718 */
	virtual int getSamples(std::vector<AccelerationSample> &outSamples)
	{
		MutexLock lock(_mutex);
		bool empty = _samples.empty();
		outSamples.insert(outSamples.end(), _samples.begin(), _samples.end());
		_samples.clear();
		if (!_timer->isRunning())
			return -1;
		return empty ? 8 : 0;
	}

	/* 0x81039794 */
	virtual bool onStarting()
	{
		return true;
	}

	/* 0x8103979c */
	virtual void onStopping()
	{
	}

	/* 0x810397a4 */
	virtual bool onTimerTick()
	{
		ScePosMotionState state;
		int ret = scePosMotionGetState(&state);
		if (ret < 0) {
			_logger.warn("scePosMotionGetState failed: %x", ret);
			return false;
		}
		MutexLock lock(_mutex);
		if ((int)state.counter == _lastCounter) {
			_logger.debug("ignoring repeated value: %u", _lastCounter);
			return true;
		}
		_lastCounter = (int)state.counter;
		while (_samples.size() >= 40)
			_samples.erase(_samples.begin());
		static const float kGravity = 9.80665f;
		float ax = state.accX * kGravity;
		float ay = state.accY * kGravity;
		float az = state.accZ * kGravity;
		unsigned long ts = getTickCountMs();
		_samples.push_back(AccelerationSample(ax, ay, az, ts));
		return true;
	}

private:
	Logger _logger;
	std::vector<AccelerationSample> _samples;
	bool _isOpen;
	Mutex *_mutex;
	std::auto_ptr<PeriodicTimer> _timer;
	int _lastCounter;
};

/* 0x8100f6fc */
AccelerometerAdapter *AccelerometerAdapter::newInstance()
{
	return new PspAccelerometerAdapter();
}

} /* namespace SPI */
} /* namespace WPS */
