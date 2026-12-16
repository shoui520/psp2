#ifndef PROVIDER_XPS_CONTROLLER_H
#define PROVIDER_XPS_CONTROLLER_H

#include "provider_internal.h"
#include "history_scan_manager.h"

struct XpsLocationCache {
	SceLocationLocationInfo info;	/* +0x00 (48 bytes) */
	int result;			/* +0x30 */
	int reserved;			/* +0x34 */
	SceUInt64 accumTime;		/* +0x38 */
	unsigned long age;		/* +0x40 */
	int padding;			/* +0x44 */
};

struct XpsQueryItem : public History4gToken {
	SceLocationHandle handle;	/* +0x08 */
	int padding;			/* +0x0c */
	SceRtcTick key;			/* +0x10 */
	int state;			/* +0x18 */
	unsigned char option;		/* +0x1c */

	XpsQueryItem()
	{
		data = NULL;
		size = 0;
		handle = 0;
		key.tick = 0;
		state = 0;
		option = 0;
	}

	~XpsQueryItem()
	{
		if (data != NULL)
			delete[] data;
	}
};

struct XpsQueryQueue {
	int m_tail;			/* +0x00 */
	int m_head;			/* +0x04 */
	int m_count;			/* +0x08 */
	int m_mutexResult;		/* +0x0c */
	SceKernelLwMutexWork m_mutex;	/* +0x10 */
	XpsQueryItem m_items[2];	/* +0x30 */

	XpsQueryQueue()
		: m_tail(0)
		, m_head(0)
		, m_count(0)
		, m_mutexResult(-1)
	{
	}

	/* 0x81007670 */
	int Enqueue(XpsQueryItem *item);
	/* 0x810076f0 */
	int Dequeue(XpsQueryItem *outItem);
	/* 0x81007768 */
	int Remove(XpsQueryQueue *queue, int index);
};

/* size 0x298, vtable 0x8107e72c */
class XpsController : public ProviderController {
public:
	/* size 0x10, vtable 0x8107e718 */
	class QueryTimerTask : public LocationTask {
	public:
		QueryTimerTask(XpsController *controller) : m_controller(controller)
		{
			m_mgr = NULL;
			m_slotIndex = 0;
		}
		/* 0x8102fbb8, 0x8102fbc8 */
		virtual ~QueryTimerTask() {}
		/* 0x81007b72 */
		virtual int OnNotify();

		XpsController *m_controller;
	};

	/* 0x81008080 */
	XpsController(LocationProviderEventCallback callback);
	/* 0x81008152, 0x8100819e */
	virtual ~XpsController();

	/* 0x81007b80 */
	virtual int SetInterval(int intervalMs);
	/* 0x8102fbdc */
	virtual int NeedsHeading() { return m_engineState == 1; }
	/* 0x81007c8e */
	virtual int StartWifiHistory();
	/* 0x81007d02 */
	virtual int StopWifiHistory();
	/* 0x81007d76 */
	virtual int SaveHistory(const char *titleId, SceRtcTick *timestampOut, int option);
	/* 0x81007e28 */
	virtual int QueryLocation(SceLocationHandle handle, const char *titleId,
				  SceRtcTick *timestamp, int option);
	/* 0x81007f84 */
	virtual int CancelQueryLocation(SceLocationHandle handle);

	/* 0x810085c4 */
	virtual int OnInit();
	/* 0x810086b8 */
	virtual int OnGetLocation(SceLocationLocationInfo *info);
	/* 0x81008780 */
	virtual int OnGetLocationCache(SceLocationLocationInfo *info);
	/* 0x810087dc */
	virtual int OnStartPeriodicLocation();
	/* 0x81008896 */
	virtual int OnStopPeriodicLocation();
	/* 0x810088cc */
	virtual int OnStopEngine();
	/* 0x8100891a */
	virtual void OnBeforeStart();
	/* 0x8100894e */
	virtual int OnPollLocation(SceLocationLocationInfo *info, int *result);

	/* 0x810078ee */
	void OnTimer();
	/* 0x81007bdc */
	int Term();

private:
	/* 0x810081ee */
	static void _skyhookLocationCallback(void *arg, int code,
					     const void *location, const void *ipLocation);
	/* 0x81008404 */
	static void _skyhookCancelCallback(void *arg);
	/* 0x8100843e */
	static void _skyhookOfflineLocationCallback(void *arg, int code,
						    const void *location, const void *ipLocation);
	/* 0x81008592 */
	static void _skyhookGetTokenCallback(void *arg,
					     const unsigned char *token, size_t tokenLen);

	int m_intervalMs;			/* +0x120 */
	SceUInt64 m_startTimeUs;		/* +0x128 */
	void *m_xpsHandle;			/* +0x130 */
	SceUID m_cancelEventFlag;		/* +0x134 */
	XpsLocationCache m_cache;		/* +0x138 (size 0x48) */
	unsigned char m_initialized;		/* +0x180 */
	int m_cacheMutexResult;			/* +0x184 */
	SceKernelLwMutexWork m_cacheMutex;	/* +0x188 (size 0x20) */
	int m_engineState;			/* +0x1a8 */
	SceRtcTick m_offlineKey;		/* +0x1b0 */
	SceLocationLocationInfo m_offlineInfo;	/* +0x1b8 (size 0x30) */
	int m_offlineResult;			/* +0x1e8 */
	unsigned char m_offlineDone;		/* +0x1ec */
	XpsQueryQueue m_queryQueue;		/* +0x1f0 (size 0x70) */
	int m_queueMutexResult;			/* +0x260 */
	SceKernelLwMutexWork m_queueMutex;	/* +0x268 (size 0x20) */
	QueryTimerTask m_queryTask;		/* +0x288 (size 0x10) */
};

#endif /* PROVIDER_XPS_CONTROLLER_H */
