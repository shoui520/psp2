#include "wps_spi.h"

#include <algorithm>
#include <memory>
#include <kernel/threadmgr.h>
#ifdef __cplusplus
#define _Static_assert(cond, msg)
#endif
#include <driver/gps.h>
#ifdef __cplusplus
#undef _Static_assert
#endif

extern "C" {
int scePosGpsOpen(SceUID cbId);
int scePosGpsStart(int mode);
int scePosGpsStop(void);
int scePosGpsClose(void);
int scePosGpsGetState(int *outState);
int scePosGpsGetData(GpsLocation *outData, GpsSatellites *outSats);
}

namespace WPS {
namespace SPI {

/* vtable 0x810803a0, secondary vtable 0x810803c0 */
class PspGPSAdapter : public GPSAdapter, public CallbackTarget {
public:
	/* 0x81039a24 */
	PspGPSAdapter()
		: _logger("WPS.SPI.PspGPSAdapter")
		, _startEvent(Event::newInstance())
		, _stopEvent(Event::newInstance())
		, _abortEvent(Event::newInstance())
		, _callbackId(-1)
		, _lastData()
		, _isOpen(false)
	{
	}

	/* 0x8103a158, 0x8103a1b4, 0x8103a1c8, 0x8103a1dc */
	virtual ~PspGPSAdapter()
	{
		close();
		deinit();
	}

	/* 0x8103a1e8 */
	virtual std::string description()
	{
		return std::string("PspGPSAdapter");
	}

	/* 0x8103a4b8 */
	virtual int open()
	{
		if (_isOpen) {
			_logger.debug("already open");
			return 0;
		}
		_isOpen = init() && resetGps(false) && openGps() && startGps();
		return _isOpen ? 0 : -1;
	}

	/* 0x8103a12c */
	virtual void close()
	{
		if (!_isOpen) {
			_logger.debug("already closed");
			return;
		}
		resetGps(true);
		_isOpen = false;
	}

	/* 0x8103a5c0 */
	virtual int getData(GPSData &outData);

private:
	/* 0x8103a3fc */
	bool init();
	/* 0x81039b5c */
	void deinit();
	/* 0x81039bb8 */
	int getGpsState();
	/* 0x81039c00 */
	static std::string stateToString(int state);
	/* 0x8103a1f8 */
	static bool isActiveState(int state);
	/* 0x81039e0c */
	void waitForStartComplete();
	/* 0x81039e98 */
	void stopGps();
	/* 0x81039cb0 */
	void closeGps();
	/* 0x8103a0a4 */
	bool resetGps(bool forceStop);
	/* 0x8103a354 */
	bool openGps();
	/* 0x8103a210 */
	bool startGps();
	/* 0x8103a9a0 */
	void onCallback(int notifyArg);
	/* 0x8103ab20 */
	static int gpsCallback(int notifyId, int notifyCount, int notifyArg, void *common);

	Logger _logger;
	std::auto_ptr<Event> _startEvent;
	std::auto_ptr<Event> _stopEvent;
	std::auto_ptr<Event> _abortEvent;
	SceUID _callbackId;
	GPSData _lastData;
	bool _isOpen;
};

int PspGPSAdapter::getGpsState()
{
	int state;
	int ret = scePosGpsGetState(&state);
	if (ret < 0) {
		_logger.error("scePosGpsGetState failed: %x", ret);
		return 1;
	}
	return state;
}

std::string PspGPSAdapter::stateToString(int state)
{
	switch (state) {
	case 0: return "STATE_NOT_INITIALIZED";
	case 1: return "STATE_NO_DEVICE";
	case 2: return "STATE_WAIT_OPEN";
	case 3: return "STATE_WAIT_START";
	case 4: return "STATE_REQ_START";
	case 5: return "STATE_BUSY";
	case 6: return "STATE_DATA_RECEIVED";
	case 7: return "STATE_ALREADY_RECEIVED";
	case 8: return "STATE_REQ_STOP";
	case 9: return "STATE_MAX";
	default: return "<STATE UNKNOWN>";
	}
}

bool PspGPSAdapter::isActiveState(int state)
{
	return state == 6 || state == 7 || state == 5 || state == 4;
}

bool PspGPSAdapter::init()
{
	if (_callbackId >= 0) {
		_logger.debug("already initialized");
		return true;
	}
	std::string name = makeKernelObjectName(this, "Gps");
	_callbackId = sceKernelCreateCallback(
		name.c_str(), 0, gpsCallback, (void *)(uintptr_t)registerCallback());
	if (_callbackId < 0) {
		_logger.error("sceKernelCreateCallback failed: %x", _callbackId);
		deinit();
		return false;
	}
	_logger.debug("init successful: %x", _callbackId);
	return true;
}

void PspGPSAdapter::deinit()
{
	unregisterCallback(false);
	SceUID cbId = _callbackId;
	if (cbId < 0) {
		_logger.debug("already deinitialized");
		return;
	}
	_callbackId = -1;
	int ret = sceKernelDeleteCallback(cbId);
	if (ret < 0)
		_logger.warn("sceKernelDeleteCallback failed: %x %x", ret, cbId);
	else
		_logger.debug("deinit successful: %x", cbId);
}

void PspGPSAdapter::waitForStartComplete()
{
	int state;
	int ret = scePosGpsGetState(&state);
	if (ret < 0) {
		_logger.error("scePosGpsGetState failed: %x", ret);
	} else if (state == 4) {
		_logger.debug("waiting for start to complete...");
		int waitRet = _startEvent->wait(30000);
		_logger.debug("done waiting");
		if (waitRet != 0)
			_logger.error("problem or timeout when waiting: %d", waitRet);
	}
}

void PspGPSAdapter::stopGps()
{
	if (_logger.isDebugEnabled())
		_logger.debug("stopGps called: %s", stateToString(getGpsState()).c_str());

	waitForStartComplete();

	for (int i = 0; i < 300; ++i) {
		_stopEvent->clear();
		int ret = scePosGpsStop();
		if (_logger.isWarnEnabled() && ret < 0 && (i % 10) == 0)
			_logger.warn("scePosGpsStop failed: %x", ret);

		if (ret == (int)0x80390002) {
			if (_logger.isInfoEnabled()) {
				_logger.info(
					"stop successful (gps module is powered off by suspend - no SIM): %s",
					stateToString(getGpsState()).c_str());
			}
			return;
		}

		if (getGpsState() == 8 || ret >= 0) {
			_logger.debug("waiting for stop to complete...");
			int waitRet = _stopEvent->wait(30000);
			_logger.debug("done waiting");
			if (waitRet > 0) {
				_logger.warn("wait timed out");
				return;
			}
			if (waitRet < 0)
				_logger.error("problem when waiting");
		}

		int state = getGpsState();
		if (state == 3 || state == 2) {
			if (_logger.isInfoEnabled())
				_logger.info("stop successful: %s", stateToString(getGpsState()).c_str());
			return;
		}
		sceKernelDelayThread(100000);
	}

	if (_logger.isErrorEnabled())
		_logger.error("stop failed: %s", stateToString(getGpsState()).c_str());
}

void PspGPSAdapter::closeGps()
{
	if (_logger.isDebugEnabled())
		_logger.debug("closeGps called: %s", stateToString(getGpsState()).c_str());

	for (int i = 0; i < 300; ++i) {
		int ret = scePosGpsClose();
		if (_logger.isWarnEnabled() && ret < 0 && (i % 10) == 0)
			_logger.warn("scePosGpsClose failed: %x", ret);

		if (getGpsState() == 2 || ret >= 0 || ret == (int)0x80390002) {
			if (_logger.isInfoEnabled())
				_logger.info("close successful: %s %x", stateToString(getGpsState()).c_str(), ret);
			return;
		}
		sceKernelDelayThread(100000);
	}

	if (_logger.isErrorEnabled())
		_logger.error("close failed: %s", stateToString(getGpsState()).c_str());
}

bool PspGPSAdapter::resetGps(bool forceStop)
{
	int state = getGpsState();
	if (forceStop || (state != 2 && state != 1)) {
		stopGps();
		closeGps();
	}
	_abortEvent->clear();
	_lastData = GPSData();
	return true;
}

bool PspGPSAdapter::openGps()
{
	if (_logger.isDebugEnabled())
		_logger.debug("openGps called: %s", stateToString(getGpsState()).c_str());

	int ret = scePosGpsOpen(_callbackId);
	if (ret < 0) {
		_logger.error("scePosGpsOpen failed: %x", ret);
		return false;
	}
	_logger.info("open successful");
	return true;
}

bool PspGPSAdapter::startGps()
{
	if (_logger.isDebugEnabled())
		_logger.debug("startGps called: %s", stateToString(getGpsState()).c_str());

	_startEvent->clear();
	int ret = scePosGpsStart(0);
	if (ret < 0) {
		_logger.error("scePosGpsStart failed: %x", ret);
		_startEvent->signal();
		resetGps(true);
		return false;
	}

	_logger.debug("scePosGpsStart succeeded");
	int state = getGpsState();
	if (!isActiveState(state)) {
		if (_logger.isErrorEnabled())
			_logger.error("invalid state after call to scePosGpsStart: %s", stateToString(state).c_str());
		_startEvent->signal();
		resetGps(true);
		return false;
	}

	if (_logger.isDebugEnabled())
		_logger.debug("state is valid after call to scePosGpsStart: %s", stateToString(state).c_str());
	return true;
}

int PspGPSAdapter::getData(GPSData &outData)
{
	if (!_isOpen) {
		_logger.debug("getData was called when not open");
		outData = _lastData = GPSData();
		return -1;
	}

	if (_abortEvent->wait(0) <= 0) {
		_logger.debug("needs to close because abort was received");
		outData = _lastData = GPSData();
		return -1;
	}

	int state = getGpsState();
	if (!isActiveState(state)) {
		if (_logger.isErrorEnabled())
			_logger.error("when getData was called, the state was invalid: %s", stateToString(state).c_str());
		outData = _lastData = GPSData();
		return -1;
	}

	if (state != 6 && state != 7) {
		if (_logger.isDebugEnabled())
			_logger.debug("data is not valid: %s", stateToString(state).c_str());
		outData = _lastData = GPSData();
		return 0;
	}

	if (state == 7) {
		_logger.debug("data has already been received");
		outData = _lastData;
		return 0;
	}

	GpsLocation loc;
	GpsSatellites sats;
	int ret = scePosGpsGetData(&loc, &sats);
	if (ret < 0) {
		_logger.warn("scePosGpsGetData failed: %x", ret);
		outData = _lastData = GPSData();
		return -1;
	}

	if (loc.noClock != 0) {
		_logger.debug("received an unsuccessful status in GPS data: %x", loc.noClock);
		outData = _lastData = GPSData();
		return 0;
	}

	if (loc.fixQuality == 0) {
		_logger.debug("ignoring fix with a quality value of not available");
		outData = _lastData = GPSData();
		return 0;
	}

	GPSFix fix;
	if (!convertDateTimeToMs(&loc.time, &fix.timestampMs)) {
		_logger.error("failed to convert time");
		outData = _lastData = GPSData();
		return -1;
	}

	uint8_t usedCount = 0;
	const unsigned int maxSats = 12;
	for (unsigned int i = 0; i < std::min((unsigned int)sats.count, maxSats); ++i) {
		if (sats.satellite[i].used != 0) {
			fix.satelliteIds[usedCount] = sats.satellite[i].prn;
			++usedCount;
		}
	}

	fix.quality = loc.fixQuality;
	fix.hdop = loc.hdop;
	fix.bearing = (double)loc.course;
	fix.latitude = (double)loc.latitude;
	fix.longitude = (double)loc.longitude;
	fix.speed = (double)((loc.speed * 1000.0f) / 3600.0f);
	fix.timestampSec = (uint32_t)(fix.timestampMs / 1000ULL);
	fix.numSatellites = usedCount;
	if (loc.fixType == 2) {
		fix.altitude = (double)loc.altitude;
		fix.height = (double)loc.geoidSeparation;
	} else {
		_logger.debug("not setting altitude and height for 2D fix");
	}

	outData = _lastData = GPSData(fix);

	if (_logger.isDebugEnabled()) {
		_logger.debug(
			"GPS fix: %u %f,%f,%g +/-%f,%f %fkm/h %f* %d",
			fix.timestampSec,
			fix.latitude,
			fix.longitude,
			fix.altitude,
			(double)fix.hdop,
			(double)fix.vdop,
			fix.speed,
			fix.bearing,
			fix.numSatellites);
	}
	return 0;
}

void PspGPSAdapter::onCallback(int notifyArg)
{
	unregisterCallback(true);
	if (_logger.isDebugEnabled())
		_logger.debug("callback invoked: %s arg=%x", stateToString(getGpsState()).c_str(), notifyArg);

	int err = (int)(uint8_t)notifyArg;
	if (err != 0)
		err |= (int)0x80390000;
	if (err < 0)
		_logger.error("error passed to callback: %x", err);

	switch ((uint32_t)notifyArg & 0xFFFF0000u) {
	case 0x14000000u:
		_logger.debug("received SCE_POS_BBMC_GPS_NOTIFY_DEV_QUALCOMM_RESTART notification");
		_abortEvent->signal();
		break;
	case 0x00070000u:
		_logger.debug("received SCE_POS_GPS_NOTIFY_ABORT notification");
		_abortEvent->signal();
		break;
	case 0x00020000u:
		_logger.debug("received SCE_POS_GPS_NOTIFY_STOP notification");
		if (err == (int)0x80390031 || err == (int)0x8039000C)
			_logger.error("problem stopping GPS");
		_stopEvent->signal();
		break;
	case 0x00010000u:
		_logger.debug("received SCE_POS_GPS_NOTIFY_START notification");
		if (err < 0) {
			if (err == (int)0x80390030 || err == (int)0x80390090) {
				_logger.error("problem starting GPS");
				_abortEvent->signal();
			}
		} else {
			_logger.info("start successful");
		}
		_startEvent->signal();
		break;
	default:
		break;
	}
}

int PspGPSAdapter::gpsCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	CallbackTarget *target = CallbackTarget::lookup((uint32_t)(uintptr_t)common);
	if (target != NULL)
		static_cast<PspGPSAdapter *>(target)->onCallback(notifyArg);
	return 0;
}

/* 0x8100f78c */
GPSAdapter *GPSAdapter::newInstance()
{
	return new PspGPSAdapter();
}

} /* namespace SPI */
} /* namespace WPS */
