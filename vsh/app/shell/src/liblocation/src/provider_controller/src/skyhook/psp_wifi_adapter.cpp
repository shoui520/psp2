#include "wps_spi.h"

#include <algorithm>
#include <cstring>
#include <libnetctl.h>

struct PspWifiScanParam {
	uint32_t flags;
	unsigned char reserved[60];
};

struct PspWifiScanInfo {
	uint32_t status;
	int64_t scannedTime;
	unsigned char bssid[6];
	unsigned char reserved[2];
	char ssid[36];
	int ssidLen;
	int wifiSecurity;
	int rssiDbm;
	int rssiPercentage;
	int channel;
	uint64_t scannedAccumulativeTime;
};

extern "C" {
int sceLocationGetNetworkType(int *outType);
uint64_t sceLocationGetAccumulativeTime(void);
int scePosNetCtlInetRegisterCallback(SceNetCtlCallback func, void *arg, int *cid);
int scePosNetCtlInetUnregisterCallback(int cid);
int scePosNetCtlInetGetResult(int eventType, int *errorCode);
int scePosNetCtlInetScan(const void *param, int count);
int scePosNetCtlInetGetScanInfoNum(void);
int scePosNetCtlInetGetScanInfo(int idx, PspWifiScanInfo *outInfo);
}

namespace WPS {
namespace SPI {

/* 0x8108641c */
unsigned long g_invalidWifiScanTick = 0xFFFFFFFFUL;

/* 0x8103e09c */
__attribute__((noinline))
static unsigned char *reverseMacBytes(unsigned char *dst, const unsigned char *src)
{
	const unsigned char *p = src + 6;
	while (p != src)
		*dst++ = *--p;
	return dst;
}

struct WifiScanCallback {
	WifiAdapter::ScanCallback fn;
	void *arg;
};

struct WifiScanTask {
	WifiScanCallback callback;
	int status;
	std::vector<AP> aps;

	/* 0x8103d468 */
	WifiScanTask(const WifiScanCallback &cb, int st, const std::vector<AP> &apList)
		: callback(cb)
		, status(st)
		, aps(apList)
	{
	}

	bool operator==(const WifiScanTask &other) const
	{
		return callback.fn == other.callback.fn &&
			callback.arg == other.callback.arg &&
			status == other.status;
	}

	void operator()() const
	{
		callback.fn(status, aps, callback.arg);
	}
};

} /* namespace SPI */
} /* namespace WPS */
SKYHOOK_INLINE_ALLOC(WPS::SPI::WifiScanTask)
namespace WPS {
namespace SPI {

/* vtable 0x81081658, secondary vtable 0x8108168c */
class PspWifiAdapter : public WifiAdapter, public CallbackTarget {
public:
	/* 0x8103d4e0 */
	PspWifiAdapter()
		: _logger("WPS.SPI.PspWifiAdapter")
		, _mutex(Mutex::newInstance())
		, _callbackId(-1)
		, _reservedFlag(false)
		, _scanStartTick(g_invalidWifiScanTick)
		, _callback()
		, _runQueue(1, 1, WifiScanTask(makeEmptyCallback(), -1, std::vector<AP>()))
	{
	}

	/* 0x8103dd98, 0x8103dde0, 0x8103ddf4, 0x8103de08 */
	virtual ~PspWifiAdapter()
	{
		close();
		delete _mutex;
	}

	/* 0x8103dec4 */
	virtual void setListener(ScanCallback cb, void *arg)
	{
		_mutex->lock();
		_callback.fn = cb;
		_callback.arg = arg;
		_mutex->unlock();
	}

	/* 0x8103de14 */
	virtual std::string description()
	{
		return "PspWifiAdapter";
	}

	/* 0x8103de24 */
	virtual int open()
	{
		if (_callbackId >= 0) {
			_logger.debug("already opened");
			return 0;
		}

		_runQueue.start();
		if (!_runQueue.isRunning()) {
			_logger.error("run queue failed to start");
			return -1;
		}

		uint32_t handle = registerCallback();
		int ret = scePosNetCtlInetRegisterCallback(
			&PspWifiAdapter::scanEventTrampoline,
			reinterpret_cast<void *>(handle),
			&_callbackId);
		if (ret < 0) {
			_logger.error("scePosNetCtlInetRegisterCallback failed: %x", ret);
			_runQueue.stop();
			_callbackId = -1;
			return -1;
		}

		_logger.info("opened: %d", _callbackId);
		return 0;
	}

	/* 0x8103dd40 */
	virtual void close()
	{
		if (_callbackId < 0)
			return;

		int ret = scePosNetCtlInetUnregisterCallback(_callbackId);
		if (ret < 0)
			_logger.warn("scePosNetCtlInetUnregisterCallback failed: %x", ret);

		unregisterCallback(false);
		_runQueue.stop();
		_logger.info("closed: %d", _callbackId);
		_callbackId = -1;
		clearScanInProgress();
	}

	/* 0x8103dffc */
	virtual void startScan()
	{
		if (!beginScan())
			return;

		PspWifiScanParam param;
		param.flags = 0;
		std::memset(param.reserved, 0, sizeof(param.reserved));

		int ret = scePosNetCtlInetScan(&param, 0);
		if (ret >= 0) {
			_logger.debug("scan started");
			return;
		}

		clearScanInProgress();
		if (ret == (int)0x80412187) {
			_logger.warn("scePosNetCtlInetScan returned BUSY");
			notifyError(8);
		} else {
			_logger.error("scePosNetCtlInetScan failed: %x", ret);
			notifyError(-1);
		}
	}

	/* 0x8103e0b4 */
	virtual int getConnectedAP(MAC &outMac)
	{
		int netType;
		int ret = sceLocationGetNetworkType(&netType);
		if (ret < 0) {
			_logger.warn("sceLocationGetNetworkType failed: %x", ret);
			return -1;
		}

		if (netType != 1) {
			_logger.debug("not connected over Wi-Fi: %d", netType);
			return 8;
		}

		SceNetCtlInfo info;
		ret = sceNetCtlInetGetInfo(SCE_NET_CTL_INFO_BSSID, &info);
		if (ret < 0) {
			_logger.warn("sceNetCtlInetGetInfo failed: %x", ret);
			return -1;
		}

		unsigned char reversed[6];
		reverseMacBytes(reversed, info.bssid.data);
		outMac = MAC(reversed);
		return 0;
	}

	/* 0x8103e14c */
	virtual int getMacAddress(MAC &outMac)
	{
		SceNetCtlInfo info;
		int ret = sceNetCtlInetGetInfo(SCE_NET_CTL_INFO_ETHER_ADDR, &info);
		if (ret < 0) {
			_logger.warn("sceNetCtlInetGetInfo(SCE_NET_CTL_INFO_ETHER_ADDR) failed: %x", ret);
			return -1;
		}

		unsigned char reversed[6];
		reverseMacBytes(reversed, info.ether_addr.data);
		outMac = MAC(reversed);
		return 0;
	}

	/* 0x8103e1ac */
	virtual int setPowerSavingMode(bool enable)
	{
		(void)enable;
		return 0;
	}

	/* 0x8103e23c */
	virtual void onScanEvent(int eventType)
	{
		unregisterCallback(true);

		if (eventType != 4) {
			_logger.debug("ignoring scan callback since it is not for a completed scan");
			return;
		}

		bool debugEnabled = _logger.isDebugEnabled();
		int64_t accumNow = static_cast<int64_t>(sceLocationGetAccumulativeTime());
		unsigned long nowTick = getTickCountMs();
		unsigned long apTick = getTickCountMs();

		if (!clearScanInProgress())
			_logger.debug("received results for a scan that we didn't initiate");

		int scanResult = -1;
		int ret = scePosNetCtlInetGetResult(eventType, &scanResult);
		if (ret < 0) {
			_logger.error("scePosNetCtlInetGetResult failed: %x", ret);
			notifyError(-1);
			return;
		}

		if (scanResult < 0) {
			_logger.error("error passed back from scePosNetCtlInetGetResult: %x", scanResult);
			notifyError(-1);
			return;
		}

		int count = scePosNetCtlInetGetScanInfoNum();
		_logger.debug("scan results returned: %d", count);

		std::vector<AP> aps;
		aps.reserve(static_cast<size_t>(count));

		for (int i = 0; i < count; ++i) {
			PspWifiScanInfo info;
			int infoRet = scePosNetCtlInetGetScanInfo(i, &info);
			if (infoRet < 0) {
				_logger.warn("ignoring error returned from scePosNetCtlInetGetScanInfo: %x", infoRet);
				continue;
			}

			unsigned char reversed[6];
			reverseMacBytes(reversed, info.bssid);

			int64_t ageMs = (accumNow - static_cast<int64_t>(info.scannedAccumulativeTime)) / 1000LL;
			int64_t zero = 0;
			apTick = nowTick - static_cast<unsigned long>(std::max(ageMs, zero));

			MAC mac(reversed);
			AP ap(mac, static_cast<int16_t>(-info.rssiDbm), apTick);
			aps.push_back(ap);

			if (debugEnabled) {
				_logger.debug("scan AP: %s %hd %lu",
					ap.mac.toString().c_str(),
					ap.rssi,
					nowTick - ap.timestamp);
			}
		}

		if (debugEnabled)
			_logger.debug("scan completed with %zu APs", aps.size());

		notifyResults(aps);
	}

private:
	static WifiScanCallback makeEmptyCallback()
	{
		WifiScanCallback cb = { NULL, NULL };
		return cb;
	}

	/* 0x8103e1b0 */
	static void scanEventTrampoline(int eventType, void *arg)
	{
		CallbackTarget *target = CallbackTarget::lookup(reinterpret_cast<uint32_t>(arg));
		if (target != NULL)
			static_cast<PspWifiAdapter *>(target)->onScanEvent(eventType);
	}

	/* 0x8103dee8 */
	WifiScanCallback getCallback() const
	{
		_mutex->lock();
		WifiScanCallback cb = _callback;
		_mutex->unlock();
		return cb;
	}

	/* 0x8103df10 */
	void notifyError(int status)
	{
		std::vector<AP> empty;
		WifiScanCallback cb = getCallback();
		if (cb.fn != NULL)
			_runQueue.push(WifiScanTask(cb, status, empty));
	}

	/* 0x8103e1cc */
	void notifyResults(const std::vector<AP> &aps)
	{
		WifiScanCallback cb = getCallback();
		if (cb.fn != NULL)
			_runQueue.push(WifiScanTask(cb, 0, aps));
	}

	/* 0x8103df74 */
	bool beginScan()
	{
		MutexLock lock(_mutex);
		if (_scanStartTick != g_invalidWifiScanTick) {
			unsigned long elapsed = getTickCountMs() - _scanStartTick;
			if (elapsed < 15000UL) {
				_logger.debug("scan already in progress (%ums)", elapsed);
				return false;
			}
			_logger.warn("previous scan timeout (%ums)", elapsed);
		}
		_scanStartTick = getTickCountMs();
		return true;
	}

	/* 0x8103dd08 */
	bool clearScanInProgress()
	{
		_mutex->lock();
		if (_scanStartTick == g_invalidWifiScanTick) {
			_mutex->unlock();
			return false;
		}
		_scanStartTick = g_invalidWifiScanTick;
		_mutex->unlock();
		return true;
	}

	Logger _logger;
	Mutex *_mutex;
	int _callbackId;
	bool _reservedFlag;
	unsigned long _scanStartTick;
	WifiScanCallback _callback;
	RunQueue<WifiScanTask> _runQueue;
};

/* 0x8100fa14 */
WifiAdapter *WifiAdapter::newInstance()
{
	return new PspWifiAdapter();
}

} /* namespace SPI */
} /* namespace WPS */
