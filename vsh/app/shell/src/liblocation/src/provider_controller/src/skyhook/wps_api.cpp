#include "wps_api.h"

#include "config.h"
#include "geofencing.h"
#include "location_determination_local.h"
#include "offline_token.h"
#include "periodic_remote_location.h"
#include "registration.h"
#include "rest_client.h"
#include "rest_requests.h"
#include "tiling.h"
#include "wps_spi.h"
#include "xps_switching_algorithm.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace WPS {

namespace SPI {

/* 0x81085e00 */
std::list<Module *> *Module::s_modules = NULL;

} /* namespace SPI */

namespace {

class PeriodicCallback;
class TilingCallbackTarget;
class RegisterUserCallback;

/* 0x81085864..0x810858a4 */
LocationDeterminationLocal *s_local = NULL;
ScanCache *s_scanCache = NULL;
LocationDeterminationRemote *s_remote = NULL;
Registration *s_registration = NULL;
ScanData *s_lastScan = NULL;
PeriodicRemoteLocation *s_periodicRemote = NULL;
OfflineToken *s_offlineToken = NULL;
PowerPolicy *s_powerPolicy = NULL;
GeoFencing *s_geoFencing = NULL;
PeriodicCallback *s_periodicCallback = NULL;
TilingCallbackTarget *s_tilingCallback = NULL;
RegisterUserCallback *s_registerUserCallback = NULL;
HttpRequest *s_offlineRequest = NULL;
SPI::Event *s_event = NULL;
SPI::Mutex *s_mutex = NULL;
bool s_abortingOffline = false;
bool s_abortingRegister = false;

/* 0x8100d760 */
void setLastScan(const ScanData &scan)
{
	delete s_lastScan;
	s_lastScan = new ScanData(scan);
}

/* 0x8100d798 */
void createOfflineToken(const ScanData &scan)
{
	delete s_offlineToken;
	uint64_t utcMs;
	SPI::getCurrentUtcTimeMs(&utcMs);
	s_offlineToken = OfflineToken::create(scan, utcMs);
}

/* 0x8100d7f0 */
void filterApRssi(std::vector<AP> &aps)
{
	for (std::vector<AP>::iterator it = aps.begin(); it != aps.end(); ++it) {
		if (it->rssi > Config::instance->maxApRssi)
			*it = AP(it->mac, static_cast<int16_t>(Config::instance->minApRssi), it->timestamp);
	}
}

struct APMacEqual : std::binary_function<AP, AP, bool> {
	/* 0x810357cc */
	__attribute__((noinline)) bool operator()(const AP &a, const AP &b) const
	{
		return a.mac.compare(b.mac) == 0;
	}
};

struct APTimeLess {
	bool operator()(const AP &a, const AP &b) const
	{
		return static_cast<long>(a.timestamp - b.timestamp) < 0;
	}
};

struct APMatchMac {
	MAC mac;
	explicit APMatchMac(const MAC &m) : mac(m) {}
	bool operator()(const AP &ap) const { return ap.mac == mac; }
};

struct APSetTimestamp : std::binary_function<AP, unsigned long, AP> {
	AP operator()(const AP &ap, unsigned long ts) const { return AP(ap.mac, ap.rssi, ts); }
};

} /* namespace */
} /* namespace WPS */

namespace std {
template <>
inline __attribute__((noinline))
back_insert_iterator<vector<WPS::AP> >
_Copy_impl<const WPS::AP *, back_insert_iterator<vector<WPS::AP> > >(
	const WPS::AP *first, const WPS::AP *last, back_insert_iterator<vector<WPS::AP> > dest)
{
	for (; first != last; ++dest, ++first)
		*dest = *first;
	return dest;
}

template <>
inline __attribute__((noinline))
back_insert_iterator<vector<WPS::SPI::CellTower> >
_Copy_impl<const WPS::SPI::CellTower *, back_insert_iterator<vector<WPS::SPI::CellTower> > >(
	const WPS::SPI::CellTower *first, const WPS::SPI::CellTower *last,
	back_insert_iterator<vector<WPS::SPI::CellTower> > dest)
{
	for (; first != last; ++dest, ++first)
		*dest = *first;
	return dest;
}

template <>
inline __attribute__((noinline)) vector<WPS::AP>::iterator
_Transform<WPS::AP *, vector<WPS::AP>::iterator, binder2nd<WPS::APSetTimestamp> >(
	WPS::AP *first, WPS::AP *last, vector<WPS::AP>::iterator dest, binder2nd<WPS::APSetTimestamp> fn)
{
	for (; first != last; ++first, ++dest)
		*dest = fn(*first);
	return dest;
}
} /* namespace std */

namespace WPS {
namespace {

struct CellIdEqual : std::binary_function<SPI::CellTower, SPI::CellTower, bool> {
	bool operator()(const SPI::CellTower &a, const SPI::CellTower &b) const
	{
		return a.id.compare(b.id) == 0;
	}
};

/* 0x810358b4 */
template <typename T, typename Less, typename Equal>
void sortAndUnique(std::vector<T> &vec, Less less, Equal eq)
{
	std::stable_sort(vec.begin(), vec.end(), less);
	vec.erase(std::unique(vec.begin(), vec.end(), eq), vec.end());
}

/* 0x810367fc, 0x81036c84 */
template <typename T, typename Equal>
__attribute__((noinline)) void removeOlderDuplicates(std::vector<T> &dst,
	const std::vector<T> &src, Equal eq)
{
	std::vector<T> kept;
	for (typename std::vector<T>::const_iterator it = dst.begin(); it != dst.end(); ++it) {
		typename std::vector<T>::const_iterator found =
			std::find_if(src.begin(), src.end(), std::bind2nd(eq, *it));
		if (found == src.end() || static_cast<long>(found->timestamp - it->timestamp) < 0)
			kept.push_back(*it);
	}
	dst.swap(kept);
}

/* 0x81036984, 0x81036e0c */
template <typename T, typename Less>
__attribute__((noinline)) void setUnionInto(
	std::vector<T> &dst, const std::vector<T> &src, Less less)
{
	std::vector<T> copy(dst);
	dst.clear();
	std::set_union(src.begin(), src.end(), copy.begin(), copy.end(),
		std::back_inserter(dst), less);
}

/* 0x810369e4, 0x81036e6c */
template <typename T, typename Less, typename Equal>
__attribute__((noinline)) void mergeVectors(
	std::vector<T> &dst, const std::vector<T> &src, Less less, Equal eq)
{
	removeOlderDuplicates(dst, src, eq);
	setUnionInto(dst, src, less);
}

/* 0x810363c0, 0x81037504 */
template <typename T>
void removeExpired(std::vector<T> &vec, unsigned long maxAge, const unsigned long &now)
{
	std::vector<T> kept;
	for (typename std::vector<T>::const_iterator it = vec.begin(); it != vec.end(); ++it) {
		if (now - it->timestamp <= maxAge)
			kept.push_back(*it);
	}
	vec.swap(kept);
}

/* 0x810364ac */
void updateApTimestamps(std::vector<AP> &aps, const unsigned long &now)
{
	std::transform(aps.begin(), aps.end(), aps.begin(), std::bind2nd(APSetTimestamp(), now));
}

/* 0x810371fc */
void mergeScanData(ScanData &dst, const ScanData &src)
{
	if (!src.aps.empty())
		mergeVectors(dst.aps, src.aps, APMacLess(), APMacEqual());
	if (!src.cells.empty())
		mergeVectors(dst.cells, src.cells, CellIdLess(), CellIdEqual());
	dst.gpsData = src.gpsData;
	dst.organicGps.filter(dst);
	dst.accelSamples = src.accelSamples;
	dst.hasWifi = src.hasWifi;
	dst.hasCell = src.hasCell;
	dst.wifiScanCompleted = src.wifiScanCompleted;
	dst.cellScanCompleted = src.cellScanCompleted;
	dst.gpsScanCompleted = src.gpsScanCompleted;
	dst.timestamp = src.timestamp;
}

/* 0x81037578 */
void expireScanData(ScanData &scan)
{
	unsigned long now = SPI::getTickCountMs();
	removeExpired(scan.aps, Config::instance->wifiSlidingWindow, now);
	removeExpired(scan.cells, Config::instance->cellSlidingWindow, now);
}

/* 0x810375cc */
__attribute__((noinline)) void deduplicateScanData(ScanData &scan)
{
	sortAndUnique(scan.aps, APLess(), APMacEqual());
	sortAndUnique(scan.cells, CellLess(), CellIdEqual());
}

template <typename T>
class AdapterWrapper {
public:
	AdapterWrapper(const char *loggerName, const char *adapterName)
		: _logger(loggerName)
		, _name(adapterName)
		, _adapter(NULL)
	{
	}

	~AdapterWrapper()
	{
		close();
	}

	bool isOpen() const { return _adapter != NULL; }

	/* 0x81031770, 0x81033eb0, 0x810340f8, 0x81034240 */
	void open()
	{
		if (_adapter != NULL)
			return;
		_adapter = T::newInstance();
		if (_adapter == NULL) {
			_logger.warn("couldn't find any %s adapter", _name.c_str());
			return;
		}
		int err = _adapter->open();
		if (err != 0) {
			_logger.error("couldn't open %s adapter %s: %d",
				_name.c_str(), _adapter->description().c_str(), err);
			delete _adapter;
			_adapter = NULL;
		} else if (_logger.isInfoEnabled()) {
			_logger.info("opened %s adapter %s",
				_name.c_str(), _adapter->description().c_str());
		}
	}

	/* 0x81031570, 0x810315c4, 0x81031618, 0x8103434c */
	void close()
	{
		if (_adapter != NULL) {
			_logger.debug("closing %s adapter", _name.c_str());
			_adapter->close();
			delete _adapter;
			_adapter = NULL;
		}
	}

	/* 0x81031878, 0x810343d4, 0x81035e34, 0x81036020 */
	void reset()
	{
		if (_adapter == NULL)
			return;
		if (_logger.isDebugEnabled())
			_logger.debug("resetting %s adapter", _name.c_str());
		_adapter->close();
		int err = _adapter->open();
		if (err != 0) {
			if (_logger.isErrorEnabled())
				_logger.error("couldn't re-open %s adapter: %d", _name.c_str(), err);
			delete _adapter;
			_adapter = NULL;
		}
	}

protected:
	Logger _logger;
	std::string _name;
	T *_adapter;
};

/* size 0x54 */
class WifiAdapterWrapper : public AdapterWrapper<SPI::WifiAdapter> {
public:
	class Listener {
	public:
		virtual ~Listener() {}
		virtual void onScanComplete(int status) = 0;
	};

	/* 0x81033c18 */
	WifiAdapterWrapper()
		: AdapterWrapper<SPI::WifiAdapter>("WPS.API.WifiAdapterWrapper", "Wi-Fi")
		, _scanComplete(false)
		, _connected(false)
		, _healthy(true)
		, _active(true)
		, _openTick(SPI::getTickCountMs())
		, _aps()
		, _activeScan(false)
		, _lastScanTick(SPI::getTickCountMs())
		, _scanStartTick(SPI::getTickCountMs())
		, _mutex(SPI::Mutex::newInstance())
		, _listener(NULL)
	{
		resetState();
	}

	/* 0x81034388 */
	~WifiAdapterWrapper()
	{
		close();
		delete _mutex;
	}

	/* 0x81033bf0 */
	void resetState()
	{
		_connected = false;
		_active = true;
		_healthy = true;
		_openTick = kInvalidTimestamp;
		_lastScanTick = kInvalidTimestamp;
		_scanStartTick = kInvalidTimestamp;
		_activeScan = false;
	}

	/* 0x81033fa0 */
	void open()
	{
		AdapterWrapper<SPI::WifiAdapter>::open();
		if (_adapter != NULL)
			_adapter->setListener(&WifiAdapterWrapper::scanCallback, this);
		_openTick = SPI::getTickCountMs();
	}

	/* 0x81033fc4 */
	void activate()
	{
		if (!_active) {
			_mutex->lock();
			_adapter->setPowerSavingMode(false);
			if (_openTick == kInvalidTimestamp)
				_openTick = SPI::getTickCountMs();
			_active = true;
			_mutex->unlock();
		}
	}

	/* 0x81034008 */
	void deactivate()
	{
		if (_active) {
			_mutex->lock();
			_adapter->setPowerSavingMode(true);
			_openTick = kInvalidTimestamp;
			_active = false;
			_mutex->unlock();
		}
	}

	void close()
	{
		AdapterWrapper<SPI::WifiAdapter>::close();
		resetState();
	}

	bool isConnected() const { return _connected; }

	/* 0x81035980 */
	bool isScanInProgress() const
	{
		_mutex->lock();
		bool inProgress = (_scanStartTick != kInvalidTimestamp);
		_mutex->unlock();
		return inProgress;
	}

	/* 0x81035b54 */
	bool isEnabling(const unsigned long &now) const
	{
		_mutex->lock();
		bool enabling = false;
		if (_openTick != kInvalidTimestamp)
			enabling = (now - _openTick) < static_cast<unsigned long>(Config::instance->maxWifiEnablingTime);
		_mutex->unlock();
		return enabling;
	}

	/* 0x81035b9c */
	bool needsReset() const
	{
		_mutex->lock();
		bool broken = !_healthy;
		_mutex->unlock();
		return broken;
	}

	/* 0x810360f0 */
	bool cachedScanContains(const MAC &mac) const
	{
		return std::find_if(_aps.begin(), _aps.end(), APMatchMac(mac)) != _aps.end();
	}

	/* 0x81036144 */
	bool shouldScanWhenConnected(const MAC &mac) const
	{
		if (SPI::getTickCountMs() - _lastScanTick >= static_cast<unsigned long>(Config::instance->activeScanTimeout)) {
			_logger.debug("timeout has been reached, proceeding with a scan");
			return true;
		}
		if (!cachedScanContains(mac)) {
			_logger.debug("the cached scan doesn't contain the connected MAC, proceeding with a scan");
			return true;
		}
		if (!_activeScan && _aps.size() == 1) {
			_logger.debug("the cached scan is a 1-AP background scan (could be a direct probe), proceeding with a scan");
			return true;
		}
		return false;
	}

	/* 0x810364e4 */
	bool startScan()
	{
		SPI::MutexLock lock(_mutex);
		if (!_healthy) {
			_mutex->unlock();
			reset();
			if (_adapter == NULL)
				return false;
			_mutex->lock();
			_healthy = true;
		}
		if (isScanInProgress()) {
			_logger.debug("scan is already in progress");
			return true;
		}
		unsigned long now = SPI::getTickCountMs();
		MAC connectedMac;
		int err = _adapter->getConnectedAP(connectedMac);
		if (err == 8) {
			_logger.debug("adapter is not connected, proceeding with a scan");
			_connected = false;
		} else if (err != 0) {
			_logger.warn("couldn't get connected MAC, proceeding with a scan");
			_connected = false;
		} else {
			_logger.debug("adapter is connected to a Wi-Fi network");
			_connected = true;
			if (!shouldScanWhenConnected(connectedMac)) {
				_logger.debug("the cached scan contains the connected MAC, not scanning");
				_logger.info("spoofing cached scan as new");
				AP newest = getNewestAP(_aps);
				removeExpired(_aps, Config::instance->wifiSlidingWindow, newest.timestamp);
				updateApTimestamps(_aps, now);
				_scanComplete = true;
				return true;
			}
		}
		_scanStartTick = now;
		_adapter->startScan();
		return true;
	}

	/* 0x810359b0 */
	bool getScanResults(std::vector<AP> &outAps)
	{
		bool debugEnabled = _logger.isDebugEnabled();
		bool infoEnabled = _logger.isInfoEnabled();
		SPI::MutexLock lock(_mutex);

		outAps = _aps;
		if (debugEnabled) {
			_logger.debug("total APs scanned %zu: %s",
				outAps.size(), joinToString(outAps).c_str());
		}

		sortAndUnique(outAps, APLess(), APMacEqual());
		if (infoEnabled) {
			_logger.info("unique APs scanned %zu: %s",
				outAps.size(), joinToString(outAps).c_str());
		}

		filterApRssi(outAps);
		if (debugEnabled) {
			_logger.debug("valid APs scanned %zu: %s",
				outAps.size(), joinToString(outAps).c_str());
		}

		if (isScanInProgress()) {
			unsigned long elapsed = SPI::getTickCountMs() - _scanStartTick;
			if (elapsed > static_cast<unsigned long>(Config::instance->wifiMaxScanLength)) {
				if (debugEnabled)
					_logger.debug("scan timed out (%lums)", elapsed);
				_scanComplete = true;
				_scanStartTick = kInvalidTimestamp;
			}
		}

		bool completed = _scanComplete;
		_scanComplete = false;
		return completed;
	}

private:
	/* 0x81037f34 */
	void onScanResult(int status, const std::vector<AP> &aps)
	{
		if (status == 8) {
			_logger.warn("Wi-Fi scanning failed (adapter is not ready)");
			_aps.clear();
		} else if (status != 0) {
			_logger.error("Wi-Fi scanning failed (%d)", status);
			_aps.clear();
			_healthy = false;
			_openTick = kInvalidTimestamp;
		} else {
			bool active = isScanInProgress();
			_activeScan = active;
			_logger.debug("Wi-Fi scan complete (%s)",
				active ? "active" : "background or timed out");
			_aps = aps;
			_lastScanTick = SPI::getTickCountMs();
			_openTick = kInvalidTimestamp;
		}
		_scanStartTick = kInvalidTimestamp;
		_scanComplete = true;
	}

	/* 0x81037fe0 */
	static void scanCallback(int status, const std::vector<AP> &aps, void *arg)
	{
		WifiAdapterWrapper *self = static_cast<WifiAdapterWrapper *>(arg);
		self->_mutex->lock();
		self->onScanResult(status, aps);
		Listener *listener = self->_listener;
		self->_mutex->unlock();
		if (listener != NULL)
			listener->onScanComplete(status);
	}

	bool _scanComplete;
	bool _connected;
	bool _healthy;
	bool _active;
	unsigned long _openTick;
	std::vector<AP> _aps;
	bool _activeScan;
	unsigned long _lastScanTick;
	unsigned long _scanStartTick;
	SPI::Mutex *_mutex;
	Listener *_listener;
};

/* size 0x28 */
class CellAdapterWrapper : public AdapterWrapper<SPI::GSMAdapter> {
public:
	/* 0x81031734 */
	CellAdapterWrapper()
		: AdapterWrapper<SPI::GSMAdapter>("WPS.API.CellAdapterWrapper", "GSM")
	{
	}

	/* 0x81032bcc */
	void scan(std::vector<SPI::CellTower> &outCells)
	{
		if (_adapter->getScannedCellTowers(outCells) != 0) {
			_logger.error("couldn't get scanned cell tower list");
			outCells.clear();
			reset();
		} else {
			if (_logger.isDebugEnabled()) {
				_logger.debug("new cells %zu: %s",
					outCells.size(), joinToString(outCells).c_str());
			}
			sortAndUnique(outCells, CellLess(), CellIdEqual());
			if (_logger.isInfoEnabled()) {
				_logger.info("new (unique) cells %zu: %s",
					outCells.size(), joinToString(outCells).c_str());
			}
		}
	}
};

/* size 0x28 */
class GPSAdapterWrapper : public AdapterWrapper<SPI::GPSAdapter> {
public:
	/* 0x81033c70 */
	GPSAdapterWrapper()
		: AdapterWrapper<SPI::GPSAdapter>("WPS.API.GPSAdapterWrapper", "GPS")
	{
	}

	/* 0x81034554 */
	int scan(SPI::GPSData &outData)
	{
		int err = _adapter->getData(outData);
		if (err != 0) {
			if (err == 8) {
				_logger.debug("adapter is not ready");
			} else {
				_logger.error("couldn't get GPS data");
				reset();
			}
			return err;
		}
		SPI::GPSFix *fix = outData.fix.get();
		if (fix != NULL) {
			if (fix->vdop == 0.0f) {
				float factor = static_cast<float>(Config::instance->hdopToHpe);
				fix->vdop = fix->hdop * factor;
			}
			if (fix->latitude < -90.0 || fix->latitude >= 90.0 ||
				fix->longitude < -180.0 || fix->longitude >= 180.0) {
				outData.fix.reset(NULL);
				fix = NULL;
			}
		}
		if (_logger.isInfoEnabled()) {
			if (fix != NULL && fix->quality != 0) {
				_logger.info("new GPS fix: %s", fix->toString().c_str());
			}
			_logger.info("new GPS satellites (%zu): %s",
				outData.satellites.size(), joinToString(outData.satellites).c_str());
		}
		return 0;
	}
};

/* size 0x2c */
class AccelerometerAdapterWrapper : public AdapterWrapper<SPI::AccelerometerAdapter> {
public:
	/* 0x81033c9c */
	AccelerometerAdapterWrapper()
		: AdapterWrapper<SPI::AccelerometerAdapter>("WPS.API.AccelerometerAdapterWrapper", "accelerometer")
		, _failed(false)
	{
	}

	/* 0x81034330 */
	void open()
	{
		if (!_failed) {
			AdapterWrapper<SPI::AccelerometerAdapter>::open();
			if (!isOpen())
				_failed = true;
		}
	}

	/* 0x81035eb8 */
	void scan(std::vector<SPI::AccelerationSample> &outSamples)
	{
		int err = _adapter->getSamples(outSamples);
		if (err == 8) {
			_logger.warn("accelerometer is not ready");
		} else if (err != 0) {
			_logger.error("couldn't get accelerometer data");
			reset();
		} else if (_logger.isInfoEnabled()) {
			_logger.info("last acceleration sample (%zu samples total): %f, %f, %f",
				outSamples.size(),
				static_cast<double>(outSamples.back().x),
				static_cast<double>(outSamples.back().y),
				static_cast<double>(outSamples.back().z));
		}
	}

private:
	bool _failed;
};

/* size 0x7c */
class PeriodicCallbackTracker {
public:
	/* 0x81032cf8 */
	PeriodicCallbackTracker()
		: _logger("WPS.API.PeriodicCallbackTracker")
		, _mutex(SPI::Mutex::newInstance())
		, _callback(NULL)
		, _callbackArg(NULL)
		, _lastLocation()
		, _lastCallbackTick(SPI::getTickCountMs())
		, _lastLocationTick(kInvalidTimestamp)
		, _lastStreetAddressTick(kInvalidTimestamp)
		, _lastIteration(-1)
		, _lastCellIteration(-1)
	{
	}

	/* 0x81032cd8 */
	~PeriodicCallbackTracker()
	{
		delete _mutex;
	}

	void setCallback(WPS_LocationCallback cb, void *arg)
	{
		_mutex->lock();
		_callback = cb;
		_callbackArg = arg;
		_mutex->unlock();
	}

	unsigned long lastCallbackTick() const { return _lastCallbackTick; }
	unsigned long lastLocationTick() const { return _lastLocationTick; }
	unsigned long lastStreetAddressTick() const { return _lastStreetAddressTick; }

	/* 0x81032e48 */
	bool shouldReport(int iteration, const Location &loc) const
	{
		_logger.debug(
			"checking location iteration [%d] against last reported iteration [%d] and last reported cell-only iteration [%d]",
			iteration, _lastIteration, _lastCellIteration);
		if (loc.isNull())
			return iteration > _lastIteration && iteration > _lastCellIteration;
		if (loc.isCellOrLacOnly())
			return iteration >= _lastCellIteration && iteration > _lastIteration;
		return iteration >= _lastIteration;
	}

	/* 0x8103390c */
	int invoke(int errorCode, const Location &loc, const ScanData &scan,
		const std::vector<MAC> &blackListed, int iteration)
	{
		(void)scan;
		(void)blackListed;
		unsigned long now = SPI::getTickCountMs();
		WPS_Location *cLoc = NULL;
		if (errorCode == 0) {
			if (loc.isCellOrLacOnly())
				_lastCellIteration = iteration;
			else
				_lastIteration = iteration;
			_lastLocationTick = now;
			if (loc.streetAddress.get() != NULL)
				_lastStreetAddressTick = now;
			cLoc = createC_Location(loc);
		}
		_lastLocation = loc;
		_lastCallbackTick = now;

		_mutex->lock();
		WPS_LocationCallback cb = _callback;
		void *arg = _callbackArg;
		_mutex->unlock();

		int ret = cb(arg, errorCode, cLoc, NULL);
		freeC_Location(cLoc);
		return ret;
	}

private:
	Logger _logger;
	SPI::Mutex *_mutex;
	WPS_LocationCallback _callback;
	void *_callbackArg;
	Location _lastLocation;
	unsigned long _lastCallbackTick;
	unsigned long _lastLocationTick;
	unsigned long _lastStreetAddressTick;
	int _lastIteration;
	int _lastCellIteration;
};

/* vtable 0x8107f3d0, size 0x48 */
class PeriodicCallback {
public:
	inline __attribute__((always_inline)) PeriodicCallback()
		: _auth(NULL)
		, _streetAddressLookup(LOOKUP_NONE)
		, _period(0)
		, _iterations(0)
	{
		s_powerPolicy->reset(true);
	}

	/* 0x810373a4, 0x81037c14, 0x81033ae4 */
	virtual ~PeriodicCallback() {}

	/* 0x81037c44 */
	virtual int reset(const Auth &auth, StreetAddressLookup lookup,
		unsigned long period, unsigned long iterations)
	{
		if (period <= _period)
			s_powerPolicy->align();
		_auth = auth;
		_streetAddressLookup = lookup;
		_period = period;
		_iterations = iterations;
		unsigned long now = SPI::getTickCountMs();
		updatePowerPolicy(now);
		s_event->signal();
		return WPS_OK;
	}

	virtual void onStart() = 0;
	virtual int onScan(const unsigned long &startTime, int errorCode, const ScanData &scan) = 0;

	/* 0x81037cc0 */
	virtual void onPowerStatus(SPI::PowerStatus::State state)
	{
		s_powerPolicy->setPowerStatus(state);
	}

	/* 0x81037cd4 */
	virtual void onWifiConnected(bool connected)
	{
		s_powerPolicy->setWifiConnected(connected);
	}

	/* 0x81037ce8 */
	virtual void updatePowerPolicy(const unsigned long &now)
	{
		if (_period != 0) {
			s_powerPolicy->setUserPeriod(_period);
			s_geoFencing->setUserPeriod(_period);
			s_powerPolicy->setExternalTimeBetweenSearches(s_geoFencing->getNextPeriod(now));
			s_powerPolicy->setExternalTimeUntilLocationNeeded(
				s_geoFencing->timeUntilTriggerable(now), now);
		}
	}

	unsigned long period() const { return _period; }
	unsigned long iterations() const { return _iterations; }
	const Auth &auth() const { return _auth; }
	StreetAddressLookup streetAddressLookup() const { return _streetAddressLookup; }

protected:
	Auth _auth;
	StreetAddressLookup _streetAddressLookup;
	unsigned long _period;
	unsigned long _iterations;
};

/* vtable 0x8107f9a0, size 0x150 */
class PeriodicLocationCallback : public PeriodicCallback {
public:
	/* 0x81032d40 */
	PeriodicLocationCallback()
		: PeriodicCallback()
		, _logger("WPS.API.PeriodicLocationCallback")
		, _tracker()
		, _iteration(0)
		, _wifiScansCompleted(s_periodicRemote->getCompletedScansCount())
		, _oneShotStartScans(_wifiScansCompleted)
		, _accumulatedScan()
		, _hasNewWifiScan(false)
		, _oneShotStartTick(kInvalidTimestamp)
		, _bestResult()
	{
	}

	/* 0x81033b10, 0x8103801c */
	virtual ~PeriodicLocationCallback()
	{
		s_periodicRemote->abortPendingRequests();
		s_local->postTilingRQ();
		s_local->stop();
		if (_bestResult.get() != NULL && _bestResult->returnCode == WPS_OK) {
			std::auto_ptr<LocationResult> best(_bestResult);
			unsigned long now = SPI::getTickCountMs();
			reportResult(best, now);
			if (s_periodicRemote->getCompletedRequestsCount() != 0 ||
				_tracker.lastLocationTick() != kInvalidTimestamp) {
				s_local->postTilingRQ();
			}
		}
	}

	/* 0x81032dd8 */
	int resetWithCallback(const Auth &auth, StreetAddressLookup lookup,
		unsigned long period, unsigned long iterations,
		WPS_LocationCallback callback, void *arg)
	{
		_tracker.setCallback(callback, arg);
		return reset(auth, lookup, period, iterations);
	}

	/* 0x81038030 */
	virtual int reset(const Auth &auth, StreetAddressLookup lookup,
		unsigned long period, unsigned long iterations)
	{
		s_periodicRemote->clearUnauthorizedTimer();
		s_local->resetDisabledTiling();
		int err = s_local->init(auth);
		if (err != WPS_OK)
			return err;
		return PeriodicCallback::reset(auth, lookup, period, iterations);
	}

	/* 0x810380e4 */
	virtual void onStart()
	{
		s_local->scheduleTilingResume();
	}

	/* 0x810380f8 */
	virtual void onPowerStatus(SPI::PowerStatus::State state)
	{
		PeriodicCallback::onPowerStatus(state);
		s_local->setPowerStatus(state);
	}

	/* 0x8103811c */
	virtual void onWifiConnected(bool connected)
	{
		PeriodicCallback::onWifiConnected(connected);
		s_local->setWifiConnected(connected);
	}

	/* 0x8103866c */
	virtual int onScan(const unsigned long &startTime, int errorCode, const ScanData &scan)
	{
		(void)startTime;
		if (errorCode != WPS_OK) {
			std::auto_ptr<LocationResult> errRes = createErrorLocationResult(errorCode, scan, _iteration);
			unsigned long now = SPI::getTickCountMs();
			return finishReport(errRes, now);
		}

		unsigned long now = SPI::getTickCountMs();
		if (_oneShotStartTick == kInvalidTimestamp)
			_oneShotStartScans = s_periodicRemote->getCompletedScansCount();

		if (scan.wifiScanCompleted) {
			_hasNewWifiScan = true;
			++_wifiScansCompleted;
		}

		mergeScanData(_accumulatedScan, scan);
		if (scan.cells.empty())
			_accumulatedScan.cells.clear();
		expireScanData(_accumulatedScan);
		deduplicateScanData(_accumulatedScan);
		++_iteration;

		if (_logger.isDebugEnabled()) {
			_logger.debug("scan iteration: %d", _iteration);
			_logger.debug("number of successful Wi-Fi scans that completed: %zu", _wifiScansCompleted);
			_logger.debug("accumulated APs %zu: %s",
				_accumulatedScan.aps.size(), joinToString(_accumulatedScan.aps).c_str());
			_logger.debug("accumulated cells %zu: %s",
				_accumulatedScan.cells.size(), joinToString(_accumulatedScan.cells).c_str());
		}

		if (_oneShotStartTick == kInvalidTimestamp) {
			unsigned long lastLoc = _tracker.lastLocationTick();
			if (lastLoc == kInvalidTimestamp || (now - lastLoc) > static_cast<unsigned long>(Config::instance->trackingResetTime)) {
				_logger.debug("entering one shot mode");
				_oneShotStartTick = now;
			}
		}

		std::auto_ptr<LocationResult> remoteRes = s_periodicRemote->determineLocation(
			_accumulatedScan, _iteration, _wifiScansCompleted);
		if (remoteRes->returnCode == WPS_OK)
			s_local->injectLocation(remoteRes->location);

		std::auto_ptr<LocationResult> localRes = determineLocal(_accumulatedScan, _iteration);
		scheduleOrDiscardRemote(*localRes, now);

		std::auto_ptr<LocationResult> chosen = chooseResult(localRes, remoteRes);
		updateBestResult(chosen);

		if (shouldDeliverResult(*_bestResult, now)) {
			if (_oneShotStartTick != kInvalidTimestamp) {
				_logger.debug("leaving one shot mode");
				_oneShotStartTick = kInvalidTimestamp;
				s_local->injectLocation(_bestResult->location);
			}
			std::auto_ptr<LocationResult> toReport(_bestResult);
			unsigned long reportNow = SPI::getTickCountMs();
			return finishReport(toReport, reportNow);
		} else {
			std::auto_ptr<LocationResult> errRes = createErrorLocationResult(
				WPS_ERROR_LOCATION_CANNOT_BE_DETERMINED, _accumulatedScan, _iteration);
			unsigned long reportNow = SPI::getTickCountMs();
			return finishReport(errRes, reportNow);
		}
	}

private:
	/* 0x81038510 */
	std::auto_ptr<LocationResult> determineLocal(const ScanData &scan, int iteration)
	{
		_logger.debug("trying to determine location locally...");
		Location loc;
		std::vector<MAC> blackListed;
		int err = s_local->determineLocation(scan, false,
			_oneShotStartTick == kInvalidTimestamp, loc, &blackListed);
		if (err != WPS_OK) {
			_logger.debug("location request failed locally: %d", err);
			return createErrorLocationResult(err, scan, iteration);
		}
		if (_logger.isDebugEnabled()) {
			_logger.debug("location request succeeded locally: extrapolating=%d",
				loc.isExtrapolated() ? 1 : 0);
		}
		Location copy;
		copy = loc;
		return createLocationResult(WPS_OK, scan, copy, iteration, blackListed);
	}

	/* 0x81038404 */
	bool isRemoteNeeded(const LocationResult &localRes, const unsigned long &now) const
	{
		bool needStreet = false;
		if (_streetAddressLookup != LOOKUP_NONE &&
			s_powerPolicy->trackingPeriod > static_cast<unsigned long>(Config::instance->maxTrackingPeriod)) {
			needStreet = true;
			unsigned long lastStreet = _tracker.lastStreetAddressTick();
			if (lastStreet == kInvalidTimestamp || (now - lastStreet) >= _period) {
				_logger.debug("remote is needed because a period has elapsed since last street address");
				return true;
			}
		}
		if (!s_powerPolicy->allowNetworkRequests(now)) {
			_logger.debug("remote request is not allowed");
			return false;
		}
		if (needStreet) {
			_logger.debug("remote is needed for street address");
			return true;
		}
		if (localRes.returnCode != WPS_OK) {
			_logger.debug("remote is needed because local failed");
			return true;
		}
		if (localRes.location.isCellOnly()) {
			_logger.debug("remote is needed because local is cell-only");
			return true;
		}
		_logger.debug("remote is not needed");
		return false;
	}

	/* 0x810384e8 */
	void scheduleOrDiscardRemote(const LocationResult &localRes, const unsigned long &now)
	{
		if (isRemoteNeeded(localRes, now))
			s_periodicRemote->startScheduledRequest(_auth, _streetAddressLookup);
		else
			s_periodicRemote->discardScheduledRequest();
	}

	/* 0x810382c0 */
	std::auto_ptr<LocationResult> chooseResult(std::auto_ptr<LocationResult> &localRes,
		std::auto_ptr<LocationResult> &remoteRes)
	{
		if (remoteRes->returnCode != WPS_OK)
			return localRes;
		if (localRes->returnCode != WPS_OK)
			return remoteRes;
		if (_streetAddressLookup != LOOKUP_NONE &&
			remoteRes->location.streetAddress.get() != NULL) {
			_logger.debug("using location from remote because street address is needed");
			return remoteRes;
		}
		if (localRes->location.isCellOnly()) {
			if (remoteRes->location.nap > 0) {
				_logger.debug("using location from remote");
				return remoteRes;
			}
			if (localRes->location.hpe < remoteRes->location.hpe) {
				_logger.debug("using cell-based location from local");
				return localRes;
			}
			_logger.debug("using cell-based location from remote");
			return remoteRes;
		}
		_logger.debug("using location from local");
		return localRes;
	}

	/* 0x810383b8 */
	void updateBestResult(std::auto_ptr<LocationResult> &candidate)
	{
		if (candidate->returnCode == WPS_OK ||
			_bestResult.get() == NULL ||
			_bestResult->returnCode != WPS_OK) {
			_bestResult = candidate;
		}
	}

	/* 0x81038144 */
	bool shouldDeliverResult(const LocationResult &res, const unsigned long &now)
	{
		(void)now;
		if (_oneShotStartTick == kInvalidTimestamp) {
			_logger.debug("in tracking mode");
			if (res.returnCode != WPS_OK)
				return true;
			if (!res.location.isCellOrLacOnly() &&
				res.location.hpe <= Config::instance->maxHPE) {
				_hasNewWifiScan = false;
				return true;
			}
			if (_hasNewWifiScan)
				return true;
			_logger.debug("not reporting cell location before a new wifi scan completed");
			return false;
		}

		unsigned long elapsed = SPI::getTickCountMs() - _oneShotStartTick;
		size_t scans = s_periodicRemote->getCompletedScansCount() - _oneShotStartScans;
		if (_logger.isDebugEnabled()) {
			_logger.debug("%lu ms elapsed, %zu scans completed in one shot mode", elapsed, scans);
			_logger.debug("latest result: code = %d, location = %s",
				res.returnCode, res.location.toString(NULL).c_str());
		}
		if (res.returnCode != WPS_OK)
			return false;
		if (res.location.isHighQualityForOneShot()) {
			if (_streetAddressLookup == LOOKUP_NONE)
				return true;
			if (res.location.streetAddress.get() != NULL)
				return true;
		}
		if (s_powerPolicy->trackingPeriod > static_cast<unsigned long>(Config::instance->maxTrackingPeriod))
			return true;
		return scans >= 2 || elapsed >= static_cast<unsigned long>(Config::instance->oneShotTimeout);
	}

	/* 0x81033990 */
	int reportResult(std::auto_ptr<LocationResult> res, const unsigned long &now)
	{
		updatePowerPolicy(now);
		if (!_tracker.shouldReport(res->iteration, res->location)) {
			_logger.debug("skipping call to user because the location is from an earlier iteration");
			return WPS_CONTINUE;
		}
		if (res->returnCode != WPS_OK) {
			_logger.debug("couldn't determine location: %d", res->returnCode);
			unsigned long elapsed = SPI::getTickCountMs() - _tracker.lastCallbackTick();
			_logger.debug("elapsed since last callback: %lu", elapsed);
			if (elapsed < _period) {
				_logger.debug("not passing error to user before a period elapsed");
				return WPS_CONTINUE;
			}
		} else {
			if (_logger.isInfoEnabled()) {
				_logger.info("location: %s", res->location.toString(NULL).c_str());
			}
			s_powerPolicy->onLocation(res->location, now);
			s_geoFencing->onLocationUpdated(res->location);
		}

		setLastScan(res->scanData);
		createOfflineToken(res->scanData);
		int ret = _tracker.invoke(res->returnCode, res->location,
			res->scanData, res->blackListedMACs, res->iteration);
		if (ret == WPS_STOP)
			_logger.info("user location callback returned WPS_STOP");
		return ret;
	}

	/* 0x810373e8 */
	int finishReport(std::auto_ptr<LocationResult> res, const unsigned long &now)
	{
		int ret = reportResult(res, now);
		if (s_periodicRemote->getCompletedRequestsCount() != 0 ||
			_tracker.lastLocationTick() != kInvalidTimestamp) {
			s_local->postTilingRQ();
		}
		return ret;
	}

	Logger _logger;
	PeriodicCallbackTracker _tracker;
	int _iteration;
	size_t _wifiScansCompleted;
	size_t _oneShotStartScans;
	ScanData _accumulatedScan;
	bool _hasNewWifiScan;
	unsigned long _oneShotStartTick;
	std::auto_ptr<LocationResult> _bestResult;
};

/* vtable 0x8107f400, size 0x20 */
class TilingCallbackTarget : public SPI::CallbackTarget {
public:
	/* 0x810366b0 */
	TilingCallbackTarget(WPS_TilingCallback cb, void *arg)
		: SPI::CallbackTarget()
		, _logger("WPS.API.TilingCallback")
		, _callback(cb)
		, _callbackArg(arg)
	{
	}

	/* 0x81037d60, 0x81037d84 */
	virtual ~TilingCallbackTarget()
	{
		unregisterCallback(false);
	}

	/* 0x81037e28 */
	static int trampoline(void *handlePtr, unsigned int done, unsigned int total)
	{
		TilingCallbackTarget *self = static_cast<TilingCallbackTarget *>(
			SPI::CallbackTarget::lookup(reinterpret_cast<uint32_t>(handlePtr)));
		if (self == NULL)
			return WPS_STOP;
		self->unregisterCallback(true);
		return self->invoke(done, total);
	}

private:
	/* 0x81037dac */
	int invoke(unsigned int done, unsigned int total)
	{
		if (_logger.isDebugEnabled()) {
			if (done == total)
				_logger.debug("downloaded %u tiles", total);
			else
				_logger.debug("downloading tile #%u of %u", done + 1, total);
		}
		if (done == 1) {
			_logger.debug("signaling periodic scan after main tile downloaded");
			s_event->signal();
		}
		if (done == total)
			return WPS_STOP;
		if (_callback != NULL)
			return _callback(_callbackArg, done, total);
		return WPS_CONTINUE;
	}

	Logger _logger;
	WPS_TilingCallback _callback;
	void *_callbackArg;
};

/* vtable 0x8107f48c, size 0x20 */
class RegisterUserCallback : public SPI::CallbackTarget {
public:
	/* 0x81036704 */
	RegisterUserCallback(WPS_RegisterUserCallback cb, void *arg)
		: SPI::CallbackTarget()
		, _logger("WPS.API.RegisterUserCallback")
		, _callback(cb)
		, _callbackArg(arg)
	{
	}

	/* 0x81037378, 0x81037f14 */
	virtual ~RegisterUserCallback() {}

	/* 0x81037f00 */
	static void trampoline(void *handlePtr, int errorCode)
	{
		RegisterUserCallback *self = static_cast<RegisterUserCallback *>(
			SPI::CallbackTarget::lookup(reinterpret_cast<uint32_t>(handlePtr)));
		if (self != NULL)
			self->invoke(errorCode);
	}

private:
	/* 0x81037e50 */
	void invoke(int errorCode)
	{
		if (errorCode != WPS_OK) {
			_logger.debug("registration failed (%d)", errorCode);
		} else {
			_logger.debug("registration succeeded");
			SPI::MutexLock lock(s_mutex);
			if (s_periodicCallback != NULL) {
				_logger.debug("resetting periodic scan");
				s_periodicCallback->reset(
					s_periodicCallback->auth(),
					s_periodicCallback->streetAddressLookup(),
					s_periodicCallback->period(),
					s_periodicCallback->iterations());
			}
		}
		if (_callback != NULL)
			_callback(_callbackArg, errorCode);
	}

	Logger _logger;
	WPS_RegisterUserCallback _callback;
	void *_callbackArg;
};

/* 0x81033cd8 */
SPI::PowerStatus::State readPowerStatus(std::auto_ptr<SPI::PowerStatus> &powerStatus)
{
	if (powerStatus.get() != NULL)
		return powerStatus->getPowerStatus();
	return SPI::PowerStatus::POWER_UNKNOWN;
}

/* 0x8100d866 */
int WPS_periodic_scan()
{
	Logger logger("WPS_periodic_scan");
	s_event->clear();
	unsigned long now = SPI::getTickCountMs();
	unsigned long startTime = now;
	unsigned long sampleBase = now;

	WifiAdapterWrapper wifi;
	CellAdapterWrapper cell;
	GPSAdapterWrapper gps;
	AccelerometerAdapterWrapper accel;
	std::auto_ptr<SPI::PowerStatus> powerStatus(SPI::PowerStatus::newInstance());

	unsigned long period = s_periodicCallback->period();
	unsigned long maxSamplePeriod = std::min<unsigned long>(1000, period);
	unsigned long iterations = s_periodicCallback->iterations();
	unsigned long duration = iterations * period;
	long samplePeriod = 40;

	logger.debug("period = %lu, iterations = %lu", period, iterations);

	ScanData scan;
	s_periodicCallback->onStart();

	if (period != 0) {
		bool receivedAps = false;
		do {
			bool debugEnabled = logger.isDebugEnabled();
			scan.clear();
			s_periodicCallback->onPowerStatus(readPowerStatus(powerStatus));
			s_periodicCallback->updatePowerPolicy(now);

			std::pair<int, long> wifiState = s_powerPolicy->wifiPowerAction(now);
			if (wifiState.first > 0) {
				if (!wifi.isOpen())
					wifi.open();
				if (wifi.isOpen())
					wifi.activate();
				if (!cell.isOpen())
					cell.open();
			} else if (wifiState.first == 0) {
				if (cell.isOpen())
					cell.close();
				if (wifi.isOpen())
					wifi.deactivate();
			}

			std::pair<int, long> gpsState = s_powerPolicy->gpsPowerAction(now);
			if (gpsState.first > 0) {
				if (!gps.isOpen())
					gps.open();
			} else if (gpsState.first == 0 && gps.isOpen()) {
				gps.close();
			}

			if (s_powerPolicy->trackingPeriod <= static_cast<unsigned long>(Config::instance->maxTrackingPeriod) &&
				!wifi.isOpen() && !gps.isOpen()) {
				logger.debug("enabling gps because wifi is not open");
				gps.open();
			}

			if (s_powerPolicy->shouldEnableAccelerometer(now)) {
				if (!accel.isOpen())
					accel.open();
			} else if (accel.isOpen()) {
				accel.close();
			}

			scan.cellScanCompleted = cell.isOpen();
			scan.gpsScanCompleted = gps.isOpen();
			scan.hasWifi = wifi.isOpen();

			if (!wifi.isOpen() && !gps.isOpen() && !cell.isOpen()) {
				logger.debug("no radios available");
				if (s_periodicCallback->onScan(startTime, WPS_ERROR_NO_RADIO_AVAILABLE, scan) == WPS_STOP) {
					logger.debug("stopping (WPS_ERROR_NO_RADIO_AVAILABLE)");
					return WPS_ERROR_NO_RADIO_AVAILABLE;
				}
			}

			if (gps.isOpen())
				scan.timestamp = static_cast<unsigned long>(gps.scan(scan.gpsData));
			if (cell.isOpen())
				cell.scan(scan.cells);
			if (wifi.isOpen()) {
				bool completed = wifi.getScanResults(scan.aps);
				scan.wifiScanCompleted = completed;
				if (!receivedAps)
					receivedAps = !scan.aps.empty();
				if (completed) {
					bool enabling = wifi.isEnabling(now);
					bool failed = wifi.needsReset() || enabling;
					s_powerPolicy->onWifiScanComplete(failed ? NULL : &scan.aps, now);
					if (enabling) {
						logger.debug("marking scan incomplete because wifi is enabling");
						scan.wifiScanCompleted = false;
					}
				}
				scan.hasCell = wifi.isConnected();
				s_periodicCallback->onWifiConnected(wifi.isConnected());
			} else {
				receivedAps = false;
				scan.wifiScanCompleted = true;
			}

			if (accel.isOpen())
				accel.scan(scan.accelSamples);

			scan.organicGps.filter(scan);
			now = SPI::getTickCountMs();
			unsigned long elapsed = now - startTime;
			if (debugEnabled) {
				if (iterations != 0)
					logger.debug("elapsed = %lu, duration = %lu", elapsed, duration);
				else
					logger.debug("elapsed = %lu, duration = unbounded", elapsed);
				elapsed = now - startTime;
			}

			if (elapsed >= std::min<unsigned long>(period, 5000) || !scan.empty()) {
				if (s_periodicCallback->onScan(startTime, WPS_OK, scan) == WPS_STOP) {
					logger.debug("stopping (WPS_STOP)");
					return WPS_OK;
				}
				now = SPI::getTickCountMs();
			}

			int waitErr = s_event->wait(0);
			if (waitErr < 0) {
				logger.error("Event::wait() failed: %d", waitErr);
				return WPS_ERROR;
			}
			if (waitErr == 0) {
				logger.debug("reloading parameters");
				s_event->clear();
				unsigned long prevPeriod = period;
				period = s_periodicCallback->period();
				maxSamplePeriod = std::min<unsigned long>(1000, period);
				iterations = s_periodicCallback->iterations();
				duration = iterations * period;
				logger.debug("period = %lu, iterations = %lu", period, iterations);
				if (period < prevPeriod) {
					logger.debug("continuing to top to sample because user period was made shorter");
					continue;
				}
			}

			if (period == 0 || (iterations != 0 && (now - startTime) > duration)) {
				logger.debug("breaking out because we are done");
				break;
			}

			long initialElapsed = static_cast<long>(now - sampleBase) - samplePeriod;
			if (initialElapsed >= samplePeriod)
				initialElapsed %= samplePeriod;
			if (debugEnabled) {
				logger.debug("starting sample timer with initial elapsed of %ld (elapsed was %lu)",
					initialElapsed, now - sampleBase);
			}
			sampleBase = now - static_cast<unsigned long>(initialElapsed);
			s_periodicCallback->updatePowerPolicy(now);

			for (;;) {
				if (wifi.isOpen() && !wifi.isScanInProgress() && s_powerPolicy->shouldStartWifiScan(now)) {
					if (!wifi.startScan()) {
						s_powerPolicy->onWifiScanComplete(NULL, now);
						logger.debug("couldn't start scanning");
					}
					now = SPI::getTickCountMs();
					if (!receivedAps && (now - startTime) < 10000)
						samplePeriod = 40;
				}

				if (!wifi.isOpen() || receivedAps)
					samplePeriod = static_cast<long>(maxSamplePeriod);
				else
					samplePeriod = std::min<long>(2 * samplePeriod, static_cast<long>(maxSamplePeriod));

				long sleepMs = samplePeriod - static_cast<long>(now - sampleBase);
				if (sleepMs <= Config::instance->sleepFudge) {
					logger.debug("it is time to sample");
					break;
				}

				if (wifi.isOpen() && !wifi.isScanInProgress()) {
					long nextScanMs = s_powerPolicy->timeToNextWifiScan(now);
					if (sleepMs > nextScanMs && nextScanMs > Config::instance->sleepFudge) {
						logger.debug("next scan time is sooner than sample point");
						sleepMs = nextScanMs;
					}
				}

				s_mutex->unlock();
				logger.debug("sleeping for %lu ms...", static_cast<unsigned long>(sleepMs));
				int sleepRes = s_event->wait(static_cast<unsigned long>(sleepMs));
				s_mutex->lock();
				now = SPI::getTickCountMs();

				if (sleepRes < 0) {
					logger.error("Event::wait() failed: %d", sleepRes);
					return WPS_ERROR;
				}
				if (sleepRes == 0) {
					logger.debug("activeWait has been signaled, parameters have changed");
					s_event->clear();
				} else {
					logger.debug("timeout expired");
				}

				unsigned long prevPeriod = period;
				period = s_periodicCallback->period();
				maxSamplePeriod = std::min<unsigned long>(1000, period);
				iterations = s_periodicCallback->iterations();
				duration = iterations * period;
				logger.debug("period = %lu, iterations = %lu", period, iterations);

				if (period == 0 || (iterations != 0 && (now - startTime) > duration)) {
					logger.debug("breaking out because we are done");
					break;
				}
				if (period < prevPeriod) {
					logger.debug("breaking out to sample since user period was made shorter");
					break;
				}
				if (samplePeriod - static_cast<long>(now - sampleBase) <= Config::instance->sleepFudge) {
					logger.debug("it is time to sample");
					break;
				}
				s_periodicCallback->updatePowerPolicy(now);
			}

			SPI::CallbackTarget::lookup(0);
			if (iterations != 0 && (now - startTime) > duration) {
				if (debugEnabled)
					logger.debug("elapsed = %lu > duration = %lu", now - startTime, duration);
				break;
			}
		} while (period != 0);
	}

	logger.debug("stopping");
	return WPS_OK;
}

/* 0x81037c08, 0x8100e91a */
struct WpsCleanupGuard {
	~WpsCleanupGuard()
	{
		WPS_unload();
	}
};

WpsCleanupGuard s_cleanupGuard;

} /* namespace */

extern "C" {

/* 0x8100d410 */
int WPS_load()
{
	if (s_mutex != NULL)
		return WPS_OK;

	SPI::Module::initAll();
	SPI::CallbackTarget::init();
	Config::init();
	RESTClient::init();

	s_mutex = SPI::Mutex::newInstance();
	s_event = SPI::Event::newInstance();
	s_powerPolicy = new PowerPolicy();
	s_geoFencing = new GeoFencing();
	s_local = new LocationDeterminationLocal(s_powerPolicy);
	s_remote = new LocationDeterminationRemote();
	s_registration = new Registration();
	s_periodicRemote = new PeriodicRemoteLocation(s_remote);
	s_scanCache = new ScanCache(64000);

	s_local->setScanCache(s_scanCache);
	s_remote->setScanCache(s_scanCache);
	return WPS_OK;
}

/* 0x8100d55c */
void WPS_unload()
{
	delete s_offlineToken;
	s_offlineToken = NULL;
	delete s_offlineRequest;
	s_offlineRequest = NULL;
	delete s_lastScan;
	s_lastScan = NULL;
	delete s_registration;
	s_registration = NULL;
	delete s_registerUserCallback;
	s_registerUserCallback = NULL;
	delete s_remote;
	s_remote = NULL;
	delete s_periodicRemote;
	s_periodicRemote = NULL;
	delete s_local;
	s_local = NULL;
	delete s_scanCache;
	s_scanCache = NULL;
	delete s_tilingCallback;
	s_tilingCallback = NULL;
	delete s_geoFencing;
	s_geoFencing = NULL;
	delete s_powerPolicy;
	s_powerPolicy = NULL;
	delete s_event;
	s_event = NULL;
	delete s_mutex;
	s_mutex = NULL;

	RESTClient::term();
	if (Config::instance != NULL) {
		delete Config::instance;
		Config::instance = NULL;
	}
	SPI::CallbackTarget::term();
	SPI::Module::deinitAll();
}

/* 0x8100e0d4 */
int WPS_periodic_location(const WPS_SimpleAuthentication *auth,
	StreetAddressLookup streetAddressLookup,
	unsigned long period,
	unsigned long iterations,
	WPS_LocationCallback callback,
	void *arg)
{
	int err = WPS_load();
	if (err != WPS_OK)
		return err;

	SPI::MutexLock lock(s_mutex);
	if (s_periodicCallback != NULL)
		return WPS_ERROR;

	if (period < 500) {
		Logger logger("WPS_periodic_location");
		logger.warn("requested period %lums < 500ms, increasing to 500ms", period);
		period = 500;
	}

	PeriodicLocationCallback periodicCb;
	Auth resolved = s_registration->resolveAuth(Auth(auth));
	err = periodicCb.resetWithCallback(resolved, streetAddressLookup, period, iterations, callback, arg);
	if (err != WPS_OK)
		return err;

	s_periodicCallback = &periodicCb;
	int ret = WPS_periodic_scan();
	s_periodicCallback = NULL;
	return ret;
}

/* 0x8100e1fc */
int WPS_reset_periodic_location(const WPS_SimpleAuthentication *auth,
	StreetAddressLookup streetAddressLookup,
	unsigned long period,
	unsigned long iterations,
	WPS_LocationCallback callback,
	void *arg)
{
	if (s_mutex == NULL)
		return WPS_ERROR;

	SPI::MutexLock lock(s_mutex);
	if (s_periodicCallback == NULL)
		return WPS_ERROR;

	if (period != 0 && period < 500) {
		Logger logger("WPS_reset_periodic_location");
		logger.warn("requested period %lums < 500ms, increasing to 500ms", period);
		period = 500;
	}

	PeriodicLocationCallback *periodicCb = static_cast<PeriodicLocationCallback *>(s_periodicCallback);
	Auth resolved = s_registration->resolveAuth(Auth(auth));
	return periodicCb->resetWithCallback(resolved, streetAddressLookup, period, iterations, callback, arg);
}

/* 0x8100e2ee */
int WPS_get_offline_token(const WPS_SimpleAuthentication *auth,
	const unsigned char *key,
	size_t keyLen,
	unsigned char **outToken,
	size_t *outTokenLen)
{
	int err = WPS_load();
	if (err != WPS_OK)
		return err;

	SPI::MutexLock lock(s_mutex);
	if (s_offlineToken == NULL)
		return WPS_ERROR_LOCATION_CANNOT_BE_DETERMINED;

	Auth resolved = s_registration->resolveAuth(Auth(auth));
	unsigned long tokenLen = 0;
	bool ok = s_offlineToken->save(resolved, key, keyLen, outToken, &tokenLen);
	if (outTokenLen != NULL)
		*outTokenLen = static_cast<size_t>(tokenLen);
	return ok ? WPS_OK : WPS_ERROR;
}

/* 0x8100e3c6 */
int WPS_abort_offline_location()
{
	int err = WPS_load();
	if (err != WPS_OK)
		return err;

	SPI::MutexLock lock(s_mutex);
	if (s_abortingOffline)
		return WPS_ERROR;

	if (s_offlineRequest == NULL)
		return WPS_OK;

	s_abortingOffline = true;
	s_mutex->unlock();
	s_offlineRequest->abort();
	s_mutex->lock();
	s_abortingOffline = false;
	delete s_offlineRequest;
	s_offlineRequest = NULL;
	return WPS_OK;
}

/* 0x8100e484 */
void WPS_get_offline_location(const WPS_SimpleAuthentication *auth,
	const unsigned char *key,
	size_t keyLen,
	const unsigned char *token,
	size_t tokenLen,
	WPS_LocationCallback callback,
	void *arg)
{
	if (WPS_load() != WPS_OK)
		return;

	if (!RESTClient::isServerConfigured()) {
		if (callback != NULL)
			callback(arg, WPS_ERROR_SERVER_UNAVAILABLE, NULL, NULL);
		return;
	}

	int err = WPS_abort_offline_location();
	if (err != WPS_OK) {
		if (callback != NULL)
			callback(arg, err, NULL, NULL);
		return;
	}

	std::string rawXml;
	Auth resolved = s_registration->resolveAuth(Auth(auth));
	bool restored = OfflineToken::restore(resolved, key, keyLen, token, tokenLen, rawXml);
	if (!restored) {
		if (callback != NULL)
			callback(arg, WPS_ERROR, NULL, NULL);
		return;
	}

	SPI::MutexLock lock(s_mutex);
	if (s_offlineRequest != NULL) {
		if (callback != NULL) {
			s_mutex->unlock();
			callback(arg, WPS_ERROR, NULL, NULL);
			s_mutex->lock();
		}
		return;
	}

	s_offlineRequest = s_remote->sendRawLocationRQ(rawXml, callback, arg);
}

/* 0x8100e5f4 */
void WPS_free_offline_token(unsigned char *token)
{
	OfflineToken::freeToken(token);
}

/* 0x8100e5fc */
int WPS_tiling(const WPS_SimpleAuthentication *auth,
	const char *dirPath,
	unsigned int maxDataSizePerSession,
	unsigned int maxDataSizeTotal,
	WPS_TilingCallback callback,
	void *arg)
{
	if (maxDataSizePerSession > maxDataSizeTotal) {
		Logger logger("WPS_tiling");
		logger.warn("maxDataSizePerSession %u > maxDataSizeTotal %u, maxDataSizePerSession reduced",
			maxDataSizePerSession, maxDataSizeTotal);
		maxDataSizePerSession = maxDataSizeTotal;
	}

	int err = WPS_load();
	if (err != WPS_OK)
		return err;

	s_local->abortTiling();

	SPI::MutexLock lock(s_mutex);
	if (s_local->isTilingBusy())
		return WPS_ERROR;

	delete s_tilingCallback;
	TilingConfig cfg;
	if (dirPath != NULL && dirPath[0] != '\0') {
		s_tilingCallback = new TilingCallbackTarget(callback, arg);
		cfg.dir = dirPath;
		cfg.maxSessionSize = maxDataSizePerSession;
		cfg.maxTotalSize = maxDataSizeTotal;
		cfg.callback = &TilingCallbackTarget::trampoline;
		cfg.callbackArg = reinterpret_cast<void *>(s_tilingCallback->registerCallback());
	} else {
		s_tilingCallback = NULL;
	}

	err = s_local->setTilingConfig(cfg);
	if (err == WPS_OK && auth != NULL) {
		Auth resolved = s_registration->resolveAuth(Auth(auth));
		err = s_local->init(resolved);
	}
	return err;
}

/* 0x8100e78e */
int WPS_abort_register_user()
{
	if (s_registration == NULL)
		return WPS_OK;

	SPI::MutexLock lock(s_mutex);
	if (s_abortingRegister)
		return WPS_ERROR;

	s_abortingRegister = true;
	s_mutex->unlock();
	s_registration->abort();
	s_mutex->lock();
	s_abortingRegister = false;
	return WPS_OK;
}

/* 0x8100e80c */
void WPS_register_user(const WPS_SimpleAuthentication *auth,
	const WPS_SimpleAuthentication *user,
	WPS_RegisterUserCallback callback,
	void *arg)
{
	if (WPS_load() != WPS_OK)
		return;

	SPI::MutexLock lock(s_mutex);
	int err = WPS_abort_register_user();
	if (err != WPS_OK) {
		if (callback != NULL)
			callback(arg, err);
		return;
	}

	if (!RESTClient::isServerConfigured()) {
		if (callback != NULL)
			callback(arg, WPS_ERROR_SERVER_UNAVAILABLE);
		return;
	}

	delete s_registerUserCallback;
	s_registerUserCallback = new RegisterUserCallback(callback, arg);
	Auth authObj(auth);
	Auth userObj(user);
	s_registration->registerUser(authObj, userObj,
		&RegisterUserCallback::trampoline,
		reinterpret_cast<void *>(s_registerUserCallback->registerCallback()));
}

/* 0x8100e914 */
int WPS_start_background_scanning()
{
	return WPS_ERROR;
}

/* 0x8100e918 */
void WPS_stop_background_scanning()
{
}

} /* extern "C" */

} /* namespace WPS */
