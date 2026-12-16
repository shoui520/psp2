#define PROVIDER_EMIT_LSDB_KEYS_INIT
#include "xps_controller.h"

#include "skyhook/xps_api.h"

#include <std/stdio.h>
#include <std/string.h>

extern "C" SceUInt64 sceRtcGetAccumulativeTime(void);

namespace {

const char *const kOfflineTokenKey = "$pSviTalOcatIoN@";

enum XpsQueryState {
	QUERY_STATE_NONE = 0,
	QUERY_STATE_RUNNING = 1,
	QUERY_STATE_QUEUED = 2,
	QUERY_STATE_WAITING = 3,
	QUERY_STATE_CANCEL = 4
};

static inline int mapHistoryError(int err)
{
	switch (err) {
	case 0:
		return 0;
	case 1:
		return static_cast<int>(0x80101207);
	case 2:
		return static_cast<int>(0x80101206);
	case 3:
	case 4:
	case 5:
		return static_cast<int>(0x801012FF);
	case 6:
		return static_cast<int>(0x80101285);
	default:
		return err;
	}
}

static inline void swapQueryItems(XpsQueryItem &a, XpsQueryItem &b)
{
	unsigned char *tmpData = b.data;
	int tmpSize = b.size;
	SceLocationHandle tmpHandle = b.handle;
	SceRtcTick tmpKey = b.key;
	int tmpState = b.state;
	unsigned char tmpOpt = b.option;

	b.data = a.data;
	b.size = a.size;
	b.handle = a.handle;
	b.key = a.key;
	b.state = a.state;
	b.option = a.option;

	a.data = tmpData;
	a.size = tmpSize;
	a.handle = tmpHandle;
	a.key = tmpKey;
	a.state = tmpState;
	a.option = tmpOpt;
}

} /* namespace */

/* 0x81007670 */
int XpsQueryQueue::Enqueue(XpsQueryItem *item)
{
	if (m_count == 2)
		return -1;

	swapQueryItems(m_items[m_tail], *item);
	m_tail = (m_tail + 1) % 2;
	m_count++;
	return 0;
}

/* 0x810076f0 */
int XpsQueryQueue::Dequeue(XpsQueryItem *outItem)
{
	if (m_count == 0)
		return -2;

	XpsQueryItem &slot = m_items[m_head];
	unsigned char *slotData = slot.data;
	int slotSize = slot.size;
	SceLocationHandle slotHandle = slot.handle;
	SceRtcTick slotKey = slot.key;
	int slotState = slot.state;
	unsigned char slotOpt = slot.option;

	slot.data = NULL;
	slot.size = 0;
	slot.handle = 0;
	slot.key.tick = 0;
	slot.state = 0;
	slot.option = 0;

	unsigned char *oldData = outItem->data;
	outItem->data = slotData;
	outItem->size = slotSize;
	outItem->handle = slotHandle;
	outItem->key = slotKey;
	outItem->state = slotState;
	outItem->option = slotOpt;

	m_head = (m_head + 1) % 2;
	m_count--;

	if (oldData != NULL)
		delete[] oldData;
	return 0;
}

/* 0x81007768 */
int XpsQueryQueue::Remove(XpsQueryQueue *queue, int index)
{
	XpsQueryItem *target = &queue->m_items[index];
	int found = 0;
	int skipped = 0;
	int cur = m_head;
	unsigned char removedHead = 0;

	for (int i = 0; !found; ++i) {
		if (i >= m_count)
			return static_cast<int>(0x801012FF);

		if (&m_items[cur] == target) {
			unsigned char *oldData = m_items[cur].data;
			m_items[cur].data = NULL;
			m_items[cur].size = 0;
			m_items[cur].handle = 0;
			m_items[cur].key.tick = 0;
			m_items[cur].state = 0;
			m_items[cur].option = 0;
			found = 1;
			if (cur == m_head)
				removedHead = 1;
			if (oldData != NULL)
				delete[] oldData;
		} else {
			skipped++;
			cur = (cur + 1) % 2;
		}
	}

	int shiftIdx = cur;
	for (int i = 0; i < m_count - skipped; ++i) {
		int nextIdx = (shiftIdx + 1) % 2;
		swapQueryItems(m_items[shiftIdx], m_items[nextIdx]);
		shiftIdx = nextIdx;
	}

	m_count--;
	if (removedHead == 1)
		m_head = (m_head + 1) % 2;
	else
		m_tail = (m_tail + 1) % 2;
	return 0;
}

/* 0x810078ee */
void XpsController::OnTimer()
{
	if (sceKernelLockLwMutex(&m_queueMutex, 1, NULL) != 0)
		return;

	if (m_queryQueue.m_count != 0) {
		XpsQueryItem *item = &m_queryQueue.m_items[m_queryQueue.m_head];
		switch (item->state) {
		case QUERY_STATE_QUEUED:
			item->state = QUERY_STATE_RUNNING;
			ProviderController::FillUndetermined(&m_offlineInfo);
			m_offlineResult = static_cast<int>(0x80101200);
			m_offlineKey = item->key;
			m_offlineDone = 0;
			if (g_locationLogger != NULL) {
				g_locationLogger->Log(8,
					"XpsController::OnTimer() Skyhook_offlineLocation(pToken = 0x%x, tokenSize = %u)\n",
					item->data, item->size);
			}
			WPS::XPS_get_offline_location(
				reinterpret_cast<const unsigned char *>(kOfflineTokenKey),
				sce_paf_strlen(kOfflineTokenKey),
				item->data,
				static_cast<size_t>(item->size),
				reinterpret_cast<WPS::XPS_LocationCallback>(_skyhookOfflineLocationCallback),
				this);
			break;

		case QUERY_STATE_RUNNING:
			if (m_offlineDone != 0) {
				m_offlineInfo.timestamp = m_offlineKey;
				if (g_locationLogger != NULL) {
					g_locationLogger->Log(8,
						"XpsController::OnTimer() NotifyLocationCallback() result=0x%08x, key=0x%016llx\n",
						m_offlineResult, m_offlineKey.tick);
				}
				NotifyCallback(&m_offlineInfo, m_offlineResult, 0, &m_offlineKey);
				XpsQueryItem discarded;
				m_queryQueue.Dequeue(&discarded);
			} else {
				m_offlineInfo.timestamp = m_offlineKey;
				NotifyCallback(&m_offlineInfo, m_offlineResult, 0, &m_offlineKey);
			}
			break;

		case QUERY_STATE_WAITING:
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8, "XpsController::OnTimer() item->state=Waiting.\n");
			WPS::XPS_cancel_offline_location();
			m_offlineKey.tick = 0;
			m_offlineResult = static_cast<int>(0x80101200);
			m_offlineDone = 0;
			ProviderController::FillUndetermined(&m_offlineInfo);
			{
				XpsQueryItem requeued;
				m_queryQueue.Dequeue(&requeued);
				requeued.state = QUERY_STATE_QUEUED;
				m_queryQueue.Enqueue(&requeued);
			}
			break;

		case QUERY_STATE_CANCEL:
			if (g_locationLogger != NULL)
				g_locationLogger->Log(8, "XpsController::OnTimer() item->state=Cancel.\n");
			m_offlineKey.tick = 0;
			m_offlineResult = static_cast<int>(0x80101200);
			m_offlineDone = 0;
			ProviderController::FillUndetermined(&m_offlineInfo);
			{
				XpsQueryItem cancelled;
				m_queryQueue.Dequeue(&cancelled);
			}
			break;

		default:
			break;
		}
	}

	sceKernelUnlockLwMutex(&m_queueMutex, 1);
}

/* 0x81007b72 */
int XpsController::QueryTimerTask::OnNotify()
{
	if (m_controller != NULL)
		m_controller->OnTimer();
	return 1;
}

/* 0x81007b80 */
int XpsController::SetInterval(int intervalMs)
{
	int ret = static_cast<int>(0x801012FF);

	if (!IsRunning() || IsSuspended()) {
		m_intervalMs = intervalMs;
		return 0;
	}
	if (m_intervalMs == intervalMs)
		return 0;

	m_intervalMs = intervalMs;
	m_xpsHandle = WPS::XPS_location(
		static_cast<unsigned long>(intervalMs),
		reinterpret_cast<WPS::XPS_LocationCallback>(_skyhookLocationCallback),
		this);
	if (m_xpsHandle != NULL)
		ret = 0;
	return ret;
}

/* 0x81007bdc */
int XpsController::Term()
{
	int ret = 0;

	g_locationManager->UnregisterTask(&m_queryTask);
	if (m_engineState == 2) {
		unsigned int outBits;
		sceKernelWaitEventFlag(m_cancelEventFlag, 1, 2, &outBits, NULL);
		m_engineState = 0;
	}
	if (IsRunning())
		ret = StopEngine();
	WPS::XPS_unload();

	if (m_cacheMutexResult == 0) {
		sceKernelDeleteLwMutex(&m_cacheMutex);
		m_cacheMutexResult = -1;
	}
	if (m_queueMutexResult >= 0) {
		sceKernelDeleteLwMutex(&m_queueMutex);
		m_queueMutexResult = -1;
	}
	if (m_cancelEventFlag >= 0)
		ret = sceKernelDeleteEventFlag(m_cancelEventFlag);

	m_initialized = 0;
	return ret;
}

/* 0x81007c8e */
int XpsController::StartWifiHistory()
{
	int err = HistoryScanManager::GetInstance()->SetMode(2);
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "SetMode(HistoryScanManager::SAVE_HISTORY_MODE) returns 0x%x\n", err);
	return mapHistoryError(err);
}

/* 0x81007d02 */
int XpsController::StopWifiHistory()
{
	int err = HistoryScanManager::GetInstance()->SetMode(1);
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "SetMode(HistoryScanManager::INIT_MODE) returns 0x%x\n", err);
	return mapHistoryError(err);
}

/* 0x81007d76 */
int XpsController::SaveHistory(const char *titleId, SceRtcTick *timestampOut, int option)
{
	int err = HistoryScanManager::GetInstance()->SaveHistory(
		titleId, *timestampOut, static_cast<unsigned char>(option));
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "SaveHistory(%lld) returns 0x%x\n", timestampOut->tick, err);
	return mapHistoryError(err);
}

/* 0x81007e28 */
int XpsController::QueryLocation(SceLocationHandle handle, const char *titleId,
				 SceRtcTick *timestamp, int option)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "XpsController::QueryLocation(%lld) called\n", timestamp->tick);

	XpsQueryItem item;
	int err = HistoryScanManager::GetInstance()->LoadHistoryData(
		titleId, timestamp, &item, static_cast<unsigned char>(option));
	int ret = mapHistoryError(err);
	if (ret == 0) {
		ret = sceKernelLockLwMutex(&m_queueMutex, 1, NULL);
		if (ret == 0) {
			item.handle = handle;
			item.state = QUERY_STATE_QUEUED;
			item.key = *timestamp;
			item.option = static_cast<unsigned char>(option);
			if (m_queryQueue.m_count != 0) {
				XpsQueryItem *front = &m_queryQueue.m_items[m_queryQueue.m_head];
				if (front->option == 1 && static_cast<unsigned char>(option) == 0) {
					if (g_locationLogger != NULL) {
						g_locationLogger->Log(8,
							"higher priority query. lower priority query state changed Waiting.\n");
					}
					front->state = QUERY_STATE_WAITING;
				}
			}
			if (m_queryQueue.m_count == 2)
				ret = static_cast<int>(0x80101285);
			else
				m_queryQueue.Enqueue(&item);
			sceKernelUnlockLwMutex(&m_queueMutex, 1);
		}
	}
	return ret;
}

/* 0x81007f84 */
int XpsController::CancelQueryLocation(SceLocationHandle handle)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "XpsController::CancelQueryLocation() called\n");

	int ret = sceKernelLockLwMutex(&m_queueMutex, 1, NULL);
	if (ret == 0) {
		int head = m_queryQueue.m_head;
		int cur = head;

		if (head != -1 && m_queryQueue.m_items[head].handle == handle) {
			ret = static_cast<int>(0x801012FF);
			if (WPS::XPS_cancel_offline_location() != 0)
				ret = 0;
			m_offlineKey.tick = 0;
			m_offlineResult = static_cast<int>(0x80101200);
			m_offlineDone = 0;
			ProviderController::FillUndetermined(&m_offlineInfo);
			head = m_queryQueue.m_head;
		}

		if (cur != -1) {
			while (cur != -1) {
				if (m_queryQueue.m_items[cur].handle == handle) {
					if (g_locationLogger != NULL)
						g_locationLogger->Log(8, "found handle=0x%08x.\n", handle);
					m_queryQueue.m_items[cur].state = QUERY_STATE_CANCEL;
					m_queryQueue.Remove(&m_queryQueue, cur);
					break;
				}
				cur = (cur == head) ? -1 : ((cur + 1) % 2);
			}
		}

		sceKernelUnlockLwMutex(&m_queueMutex, 1);
	}
	return ret;
}

/* 0x81008080 */
XpsController::XpsController(LocationProviderEventCallback callback)
	: ProviderController(callback)
	, m_offlineResult(static_cast<int>(0x80101200))
	, m_offlineDone(0)
	, m_queryQueue()
	, m_queryTask(this)
{
	m_offlineKey.tick = 0;
	sce_paf_memset(&m_cache, 0, sizeof(m_cache));
	m_intervalMs = 0;
	m_initialized = 0;
	m_xpsHandle = NULL;
	m_cancelEventFlag = -1;
	m_cacheMutexResult = -1;
	m_engineState = 0;
	m_queueMutexResult = -1;
	m_lastCallbackTime = 0;
	m_startTimeUs = 0;
}

/* 0x81008152, 0x8100819e */
XpsController::~XpsController()
{
	if (m_initialized != 0)
		Term();
}

/* 0x810081ee */
void XpsController::_skyhookLocationCallback(void *arg, int code,
					     const void *location, const void *ipLocation)
{
	(void)ipLocation;
	XpsController *self = static_cast<XpsController *>(arg);
	const WPS::XPS_Location *loc = static_cast<const WPS::XPS_Location *>(location);
	bool valid = false;

	if (loc != NULL &&
		loc->latitude >= -90.0 && loc->latitude <= 90.0 &&
		loc->longitude >= -180.0 && loc->longitude <= 180.0) {
		valid = true;
	}

	XpsLocationCache entry;
	int result = 0;
	unsigned long age = 0;

	if (code != 0 || !valid) {
		if (HistoryScanManager::GetInstance()->GetMode() == 2) {
			WPS::XPS_get_offline_token(
				reinterpret_cast<const unsigned char *>(kOfflineTokenKey),
				sce_paf_strlen(kOfflineTokenKey),
				_skyhookGetTokenCallback,
				self);
		}
		ProviderController::FillUndetermined(&entry.info);
		result = static_cast<int>(0x80101200);
	} else {
		entry.info.latitude = loc->latitude;
		entry.info.longitude = loc->longitude;
		entry.info.altitude = loc->altitude;
		entry.info.accuracy = static_cast<float>(loc->hpe);
		entry.info.reserve = -9999.0f;
		entry.info.direction = static_cast<float>((loc->bearing < 0.0) ? -9999.0 : loc->bearing);
		entry.info.speed = static_cast<float>((loc->speed < 0.0) ? -9999.0 : loc->speed);
		age = loc->age;
	}

	entry.age = age;
	entry.result = result;
	locationGetCurrentTick(&entry.info.timestamp);

	if (sceKernelLockLwMutex(&self->m_cacheMutex, 1, NULL) == 0) {
		sce_paf_memcpy(&self->m_cache, &entry, 68);
		self->m_cache.accumTime = sceRtcGetAccumulativeTime();
		sceKernelUnlockLwMutex(&self->m_cacheMutex, 1);
	}

	if (entry.info.latitude != -9999.0 && entry.info.longitude != -9999.0) {
		double latLon[2];
		latLon[0] = entry.info.latitude;
		latLon[1] = entry.info.longitude;
		self->NotifyObserversLocation(latLon);
	}
}

/* 0x81008404 */
void XpsController::_skyhookCancelCallback(void *arg)
{
	XpsController *self = static_cast<XpsController *>(arg);
	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->Log(2, "[XPS] Skyhook_cancel callback is invoked\n");
		providerStatsFlushTtff(
			reinterpret_cast<LocationStatsBlock *>(&logger->m_timeoutTask.m_startTime));
		providerStatsReportTileNum();
	}
	sceKernelSetEventFlag(self->m_cancelEventFlag, 1);
}

/* 0x8100843e */
void XpsController::_skyhookOfflineLocationCallback(void *arg, int code,
						    const void *location, const void *ipLocation)
{
	(void)ipLocation;
	XpsController *self = static_cast<XpsController *>(arg);
	const WPS::XPS_Location *loc = static_cast<const WPS::XPS_Location *>(location);

	if (g_locationLogger != NULL) {
		g_locationLogger->Log(8,
			"_skyhookOfflineLocationCallback called. pSkyhookLocation = 0x%x, code = %d\n",
			loc, code);
	}

	SceLocationLocationInfo info;
	int result;

	if (code != 0) {
		ProviderController::FillUndetermined(&info);
		result = (code == 5)
			? static_cast<int>(0x80101208)
			: static_cast<int>(0x80101209);
	} else {
		info.latitude = loc->latitude;
		info.longitude = loc->longitude;
		info.altitude = loc->altitude;
		info.accuracy = static_cast<float>(loc->hpe);
		info.reserve = -9999.0f;
		info.direction = static_cast<float>((loc->bearing < 0.0) ? -9999.0 : loc->bearing);
		info.speed = static_cast<float>((loc->speed < 0.0) ? -9999.0 : loc->speed);
		result = 0;
	}

	self->m_offlineInfo = info;
	self->m_offlineResult = result;
	self->m_offlineDone = 1;
}

/* 0x81008592 */
void XpsController::_skyhookGetTokenCallback(void *arg,
					     const unsigned char *token, size_t tokenLen)
{
	(void)arg;
	if (g_locationLogger != NULL)
		g_locationLogger->Log(8, "_skyhookGetTokenCallback() invoked. token_size[%d]\n", tokenLen);
	HistoryScanManager::GetInstance()->SetToken(token, static_cast<SceSize>(tokenLen));
}

/* 0x810085c4 */
int XpsController::OnInit()
{
	int ret = static_cast<int>(0x801012FF);

	m_cacheMutexResult = sceKernelCreateLwMutex(
		&m_cacheMutex, "SceLocationXpsLocationCache", 2, 0, NULL);
	if (m_cacheMutexResult != 0)
		return ret;

	m_queueMutexResult = sceKernelCreateLwMutex(
		&m_queueMutex, "SceLocationQueryQueue", 2, 0, NULL);
	if (m_queueMutexResult != 0) {
		sceKernelDeleteLwMutex(&m_cacheMutex);
		m_cacheMutexResult = -1;
		return ret;
	}

	m_cancelEventFlag = sceKernelCreateEventFlag("SceLocationXpsCancelComplete", 0, 0, NULL);
	if (m_cancelEventFlag < 0) {
		sceKernelDeleteLwMutex(&m_cacheMutex);
		m_cacheMutexResult = -1;
		sceKernelDeleteLwMutex(&m_queueMutex);
		ret = m_cancelEventFlag;
		m_queueMutexResult = -1;
		return ret;
	}

	if (WPS::XPS_load() != 0) {
		m_initialized = 1;
		ret = g_locationManager->RegisterTask(&m_queryTask);
		if (ret != 0)
			ScePafStdc_D608246A();
		m_queryTask.Schedule(100);
	} else {
		sceKernelDeleteEventFlag(m_cancelEventFlag);
		sceKernelDeleteLwMutex(&m_cacheMutex);
		m_cacheMutexResult = -1;
		sceKernelDeleteLwMutex(&m_queueMutex);
		m_queueMutexResult = -1;
	}
	return ret;
}

/* 0x810086b8 */
int XpsController::OnGetLocation(SceLocationLocationInfo *info)
{
	int ret = static_cast<int>(0x80101287);

	if (sceKernelLockLwMutex(&m_cacheMutex, 1, NULL) == 0) {
		int valid = 0;
		if (m_cache.info.timestamp.tick != 0 && m_cache.result == 0) {
			SceUInt64 now = sceRtcGetAccumulativeTime();
			unsigned int ticksPerMs = sceRtcGetTickResolution() / 1000;
			if (ticksPerMs != 0 &&
				((now - m_cache.accumTime) / ticksPerMs) < 5000) {
				valid = 1;
			} else {
				OnBeforeStart();
			}
		}
		sceKernelUnlockLwMutex(&m_cacheMutex, 1);
		if (valid != 0)
			ret = OnGetLocationCache(info);
	}
	return ret;
}

/* 0x81008780 */
int XpsController::OnGetLocationCache(SceLocationLocationInfo *info)
{
	int ret = sceKernelLockLwMutex(&m_cacheMutex, 1, NULL);
	if (ret == 0) {
		*info = m_cache.info;
		ret = m_cache.result;
		sceKernelUnlockLwMutex(&m_cacheMutex, 1);
	}
	return ret;
}

/* 0x810087dc */
int XpsController::OnStartPeriodicLocation()
{
	int ret = static_cast<int>(0x801012FF);

	OnBeforeStart();
	m_cache.info.timestamp.tick = 0;
	m_startTimeUs = sceRtcGetAccumulativeTime();
	if (m_engineState == 2) {
		unsigned int outBits;
		sceKernelWaitEventFlag(m_cancelEventFlag, 1, 2, &outBits, NULL);
		m_engineState = 0;
	}

	m_xpsHandle = WPS::XPS_location(
		static_cast<unsigned long>(m_intervalMs),
		reinterpret_cast<WPS::XPS_LocationCallback>(_skyhookLocationCallback),
		this);
	if (m_xpsHandle != NULL) {
		LocationLogger *logger = g_locationLogger;
		if (logger != NULL && g_locationConfig->IsWlanOrGpsAvailable() != 0)
			providerStatsCountXpsStart(&logger->m_timeoutExpired);
		m_engineState = 1;
		NotifyObserversState();
		ret = 0;
	}
	return ret;
}

/* 0x81008896 */
int XpsController::OnStopPeriodicLocation()
{
	sceKernelClearEventFlag(m_cancelEventFlag, ~1u);
	if (WPS::XPS_cancel(m_xpsHandle, _skyhookCancelCallback, this) != NULL) {
		m_engineState = 2;
		NotifyObserversState();
	}
	return 0;
}

/* 0x810088cc */
int XpsController::OnStopEngine()
{
	if (WPS::XPS_cancel(m_xpsHandle, _skyhookCancelCallback, this) != NULL) {
		unsigned int outBits;
		sceKernelWaitEventFlag(m_cancelEventFlag, 1, 2, &outBits, NULL);
	}
	return 0;
}

/* 0x8100891a */
void XpsController::OnBeforeStart()
{
	if (sceKernelLockLwMutex(&m_cacheMutex, 1, NULL) == 0) {
		ProviderController::FillUndetermined(&m_cache.info);
		m_cache.result = static_cast<int>(0x80101200);
		sceKernelUnlockLwMutex(&m_cacheMutex, 1);
	}
}

/* 0x8100894e */
int XpsController::OnPollLocation(SceLocationLocationInfo *info, int *result)
{
	int ret = sceKernelLockLwMutex(&m_cacheMutex, 1, NULL);
	if (ret == 0) {
		if (IsSuspended() || m_cache.result == static_cast<int>(0x80101200)) {
			SceRtcTick now;
			locationGetCurrentTick(&now);
			m_cache.info.timestamp = now;
		}
		*info = m_cache.info;
		*result = m_cache.result;
		ret = sceKernelUnlockLwMutex(&m_cacheMutex, 1);
	}
	return ret;
}
