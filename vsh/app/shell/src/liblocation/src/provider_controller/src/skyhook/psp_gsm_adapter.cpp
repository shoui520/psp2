#include "wps_spi.h"

#include <cstring>
#include <kernel/threadmgr.h>

struct PspBbmcCellEntry {
	uint32_t cellId;
	uint32_t timing;
	uint16_t lac;
	uint16_t mcc;
	uint16_t mnc;
	int16_t rssi;
	uint32_t psc;
};

struct PspBbmcCellLocationInfo {
	int32_t radioIf;
	uint8_t validFlag;
	uint8_t numCell;
	uint16_t pad;
	PspBbmcCellEntry cells[16];
};

extern "C" {
int sceLocationGetDeviceUniqueId(char *outBuf);
int scePosBbmcSubscribeFeatureId(SceUID cbId);
int scePosBbmcUnsubscribeFeature(int subId);
int scePosBbmcClearEvent(int subId, int mask);
int scePosBbmcResumeSubscriberCallback(int subId);
int scePosBbmcReqCellLocationInfo(int subId);
int scePosBbmcGetCellLocationInfo(PspBbmcCellLocationInfo *outInfo);
}

namespace WPS {
namespace SPI {

/* vtable 0x81080b3c, secondary vtable 0x81080b60 */
class PspGSMAdapter : public GSMAdapter, public CallbackTarget {
public:
	/* 0x8103ab74 */
	PspGSMAdapter()
		: _logger("WPS.SPI.PspGSMAdapter")
		, _cells()
		, _mutex(Mutex::newInstance())
		, _callbackId(-1)
		, _subscriberId(-1)
		, _waitingForCallback(false)
	{
		_cells.reserve(7);
	}

	/* 0x8103af68, 0x8103afb0, 0x8103afc4, 0x8103afd8 */
	virtual ~PspGSMAdapter()
	{
		close();
		delete _mutex;
	}

	/* 0x8103afe4 */
	virtual std::string description()
	{
		return std::string("PspGSMAdapter");
	}

	/* 0x8103b034 */
	virtual int open()
	{
		if (_subscriberId >= 0) {
			_logger.debug("already open");
			return 0;
		}
		std::string name = makeKernelObjectName(this, "Gsm");
		_callbackId = sceKernelCreateCallback(
			name.c_str(), 0, gsmCallback, (void *)(uintptr_t)registerCallback());
		if (_callbackId < 0) {
			_logger.error("sceKernelCreateCallback failed: %x", _callbackId);
			closeLocked();
			return -1;
		}

		for (int i = 0; i < 300; ++i) {
			_subscriberId = scePosBbmcSubscribeFeatureId(_callbackId);
			if (_subscriberId >= 0) {
				int reqRet = requestCellInfo();
				if (reqRet == 0 && _logger.isInfoEnabled())
					_logger.info("open successful: %x %x", _callbackId, _subscriberId);
				return reqRet;
			}
			if (_subscriberId != (int)0x8033000A) {
				_logger.error("scePosBbmcSubscribeFeatureId failed: %x %x", _subscriberId, _callbackId);
				closeLocked();
				return -1;
			}
			if (_logger.isWarnEnabled() && (i % 10) == 0)
				_logger.warn("scePosBbmcSubscribeFeatureId failed because suspended");
			sceKernelDelayThread(100000);
		}
		_logger.error("open failed");
		return -1;
	}

	/* 0x8103af14 */
	virtual void close()
	{
		MutexLock lock(_mutex);
		if (_subscriberId >= 0) {
			closeLocked();
			_logger.info("close done");
		} else {
			_logger.debug("already closed");
		}
	}

	/* 0x8103b1a0 */
	virtual int getScannedCellTowers(std::vector<CellTower> &outCells)
	{
		MutexLock lock(_mutex);
		outCells = _cells;
		if (_subscriberId < 0) {
			_logger.debug("getScannedCellTowers called when closed");
			return -1;
		}
		if (_logger.isDebugEnabled())
			_logger.debug("getting %zu scanned cells", _cells.size());
		if (_waitingForCallback) {
			_logger.debug("still waiting for callback");
			return 0;
		}
		return requestCellInfo();
	}

	/* 0x8103b258 */
	virtual int getDeviceUniqueId(std::string &outId)
	{
		char buf[36];
		int ret = sceLocationGetDeviceUniqueId(buf);
		if (ret < 0) {
			_logger.error("sceLocationGetDeviceUniqueId failed: %x", ret);
			return -1;
		}
		outId.assign(buf, buf[0] != '\0' ? std::strlen(buf) : 0);
		return 0;
	}

private:
	/* 0x8103ae3c */
	void unsubscribeFeature()
	{
		int subId = _subscriberId;
		if (subId < 0)
			return;
		_subscriberId = -1;
		for (int i = 0; i < 300; ++i) {
			int ret = scePosBbmcUnsubscribeFeature(subId);
			if (ret >= 0) {
				_logger.debug("scePosBbmcUnsubscribeFeature succeeded: %x", subId);
				return;
			}
			if (_logger.isWarnEnabled() && (i % 10) == 0)
				_logger.warn("scePosBbmcUnsubscribeFeature failed: %x", ret);
			sceKernelDelayThread(100000);
		}
		_logger.error("unsubscribe failed: %x", subId);
	}

	/* 0x8103aecc */
	void closeLocked()
	{
		_cells.clear();
		unsubscribeFeature();
		unregisterCallback(false);
		_waitingForCallback = false;
		if (_callbackId >= 0) {
			int ret = sceKernelDeleteCallback(_callbackId);
			if (ret < 0)
				_logger.warn("sceKernelDeleteCallback failed: %x %x", ret, _callbackId);
			_callbackId = -1;
		}
	}

	/* 0x8103aff4 */
	int requestCellInfo()
	{
		unregisterCallback(true);
		_waitingForCallback = true;
		int ret = scePosBbmcReqCellLocationInfo(_subscriberId);
		if (ret < 0) {
			_logger.error("closing since scePosBbmcReqCellLocationInfo failed: %x %x", ret, _subscriberId);
			closeLocked();
			return -1;
		}
		return 0;
	}

	/* 0x8103b2bc */
	void onCallback(int notifyArg)
	{
		bool debugEnabled = _logger.isDebugEnabled();
		unsigned long tickMs = getTickCountMs();
		_logger.debug("callback invoked with %x", notifyArg);
		int eventMask = notifyArg & 6;

		MutexLock lock(_mutex);
		_waitingForCallback = false;
		int clearRet = scePosBbmcClearEvent(_subscriberId, eventMask);
		if (clearRet < 0)
			_logger.warn("scePosBbmcClearEvent failed: %x %x", clearRet, _subscriberId);

		_cells.clear();

		if (eventMask == 2) {
			PspBbmcCellLocationInfo info;
			int getRet = scePosBbmcGetCellLocationInfo(&info);
			if (getRet >= 0) {
				_logger.debug(
					"received cell info: valid=%hu radioIF=%d numCells=%hu",
					(unsigned short)info.validFlag,
					info.radioIf,
					(unsigned short)info.numCell);

				bool isGsm = (info.radioIf == 1);
				if (info.validFlag == 0 || (info.radioIf != 1 && info.radioIf != 2)) {
					_logger.debug("ignoring invalid cell info");
					info.numCell = 0;
				}

				uint32_t invalidCellId = isGsm ? 0xFFFFFFFFu : 0xFFFFu;
				CellId (*makeId)(uint16_t, uint16_t, int, int) =
					isGsm ? CellId::makeGsm : CellId::makeUmts;

				for (int i = 0; i < (int)info.numCell; ++i) {
					const PspBbmcCellEntry &entry = info.cells[i];
					if (entry.cellId == invalidCellId) {
						_logger.debug("ignoring scan with invalid cell ID: %d", (int)entry.cellId);
					} else {
						CellId cellId = makeId(entry.mcc, entry.mnc, (int)entry.cellId, (int)entry.lac);
						if (cellId.type != CellId::TYPE_UNKNOWN) {
							CellTower tower(cellId, (int)entry.timing, entry.rssi, tickMs);
							if (debugEnabled)
								_logger.debug("scanned cell: %s,%d", tower.toString().c_str(), tower.timing);
							_cells.push_back(tower);
						} else {
							_logger.warn(
								"ignoring invalid cell: %03hu-%03hu-%u-%hu,%hd,%u",
								entry.mcc,
								entry.mnc,
								entry.cellId,
								entry.lac,
								entry.rssi,
								entry.timing);
						}
					}
				}
				if (debugEnabled)
					_logger.debug("received %zu scanned cells", _cells.size());
			} else {
				_logger.warn("scePosBbmcGetCellLocationInfo failed: %x", getRet);
			}
		}

		int resumeRet = scePosBbmcResumeSubscriberCallback(_subscriberId);
		if (resumeRet < 0) {
			_logger.error("closing since scePosBbmcResumeSubscriberCallback failed: %x %x",
				resumeRet, _subscriberId);
			closeLocked();
		}
	}

	/* 0x8103b510 */
	static int gsmCallback(int notifyId, int notifyCount, int notifyArg, void *common)
	{
		(void)notifyId;
		(void)notifyCount;
		CallbackTarget *target = CallbackTarget::lookup((uint32_t)(uintptr_t)common);
		if (target != NULL)
			static_cast<PspGSMAdapter *>(target)->onCallback(notifyArg);
		return 0;
	}

	Logger _logger;
	std::vector<CellTower> _cells;
	Mutex *_mutex;
	SceUID _callbackId;
	int _subscriberId;
	bool _waitingForCallback;
};

/* 0x8100f7a8 */
GSMAdapter *GSMAdapter::newInstance()
{
	return new PspGSMAdapter();
}

} /* namespace SPI */
} /* namespace WPS */
