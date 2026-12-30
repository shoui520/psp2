/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): location & heading manager (SpaceSensorManager).
 */
#include <stddef.h>
#include <stdint.h>
#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <rtc/rtc.h>
#include <std/math.h>
#include <std/string.h>
#include "panorama_job_queue.h"
#include "panorama_screen_orientation.h"
#include "panorama_space_sensor.h"

using namespace paf;

#define SPACE_SENSOR_INVALID_DOUBLE		(-9999.0)
#define SPACE_SENSOR_INVALID_FLOAT		(-9999.0f)
#define SPACE_SENSOR_VALID_THRESHOLD		(-9998.0f)
#define SPACE_SENSOR_STALE_TICK_LIMIT		0x23C34600ULL
#define SPACE_SENSOR_MIN_WAIT_TICK		0xF4240ULL
#define SPACE_SENSOR_RAD_TO_DEG_NEG		(-57.2957763671875f)

#define SCE_LOCATION_ERROR_INVALID_ARG		((int)0x80101200)
#define SCE_LOCATION_ERROR_BUSY			((int)0x80101201)
#define SCE_LOCATION_ERROR_NO_DEVICE		((int)0x80101202)
#define SCE_LOCATION_ERROR_NO_PERMISSION	((int)0x80101203)
#define SCE_LOCATION_ERROR_UNKNOWN_204		((int)0x80101204)
#define SCE_LOCATION_ERROR_UNKNOWN_205		((int)0x80101205)
#define SCE_LOCATION_ERROR_DIALOG_RESULT_NONE	((int)0x80101248)
#define SCE_LOCATION_ERROR_DISABLE_APPLICATION	((int)0x80101249)

enum SceLocationDialogStatus {
	SCE_LOCATION_DIALOG_STATUS_IDLE = 0,
	SCE_LOCATION_DIALOG_STATUS_RUNNING = 1,
	SCE_LOCATION_DIALOG_STATUS_FINISHED = 2
};

struct SceLocationPermissionInfoRaw {
	uint32_t data[5];
};

struct SceLocationInfoRaw {
	double latitude;
	double longitude;
	double altitude;
	float accuracy;
	float reserved;
	uint32_t dataMode;
	uint32_t padding;
	uint64_t timestamp;
};

struct SceHeadingInfoRaw {
	float trueHeading;
	float qx;
	float qy;
	float qz;
	float qw;
	int status;
};

#if FW_TYPE_CEX
extern "C" {
int SceLibLocationInternal_3500A98C(SceUInt32 open, SceUInt32 mode);
int sceLocationGetDeviceStatus(uint32_t *status);
int sceLocationTerm(void);
int sceLocationOpen(int *handle, int locationMethod, int headingMethod);
int sceLocationClose(int handle);
int sceLocationGetPermission(int handle, void *info);
int sceLocationStartLocationCallback(int handle, int interval, void *cb, void *userdata);
int sceLocationStartHeadingCallback(int handle, float diff, void *cb, void *userdata);
int sceLocationStopLocationCallback(int handle);
int sceLocationStopHeadingCallback(int handle);
int sceLocationConfirmGetStatus(int handle, int *status);
int sceLocationConfirmSetMessage(int handle, const wchar_t *msg, const wchar_t *info, int reserved);
int sceLocationConfirm(int handle);
int sceLocationConfirmAbort(int handle);
}
#endif

static bool s_locationInitialized = false;
static int s_locationDeviceStatus = 0;
static const wchar_t *s_confirmMessage = NULL;
static const wchar_t *s_confirmInfo = NULL;

static const uint64_t s_timeoutTicks[2] = {
	0x01312D00ULL,
	0x23C34600ULL
};

extern int GetMotionOrientation();
extern int GetMotionFullOrientation();

namespace {

class LocationJobBase : public common::SlotJobItem {
public:
	LocationJobBase(int *handlePtr)
		: common::SlotJobItem("ScePanoramaCallLiblocationJob", NULL),
		  m_handlePtr(handlePtr),
		  m_result(0)
	{
	}

	virtual ~LocationJobBase()
	{
	}

	virtual void Finish(int result)
	{
		common::SlotJobItem::Finish(result);
	}

	int *m_handlePtr;
	int m_result;
};

class RequestLocationJob : public common::SlotJobItem {
public:
	RequestLocationJob()
		: common::SlotJobItem("ScePanoramaCallLiblocationJob", NULL),
		  m_result(0)
	{
	}

	virtual ~RequestLocationJob()
	{
	}

	virtual void Finish(int result)
	{
		common::SlotJobItem::Finish(result);
	}

	virtual int Run()
	{
#if FW_TYPE_CEX
		uint32_t status = 0;

		if (sceLocationGetDeviceStatus(&status) >= 0) {
			if ((status & 4) != 0 || (status & 2) != 0)
				m_result = 1;
			else
				m_result = 2;
		}
#endif
		return 0;
	}

	int m_result;
};

class LocationGetPermissionJob : public LocationJobBase {
public:
	LocationGetPermissionJob(int *handlePtr)
		: LocationJobBase(handlePtr)
	{
		sce_paf_memset(&m_info, 0, sizeof(m_info));
	}

	virtual int Run()
	{
#if FW_TYPE_CEX
		m_result = sceLocationGetPermission(*m_handlePtr, &m_info);
#endif
		return 0;
	}

	SceLocationPermissionInfoRaw m_info;
};

#if FW_TYPE_CEX

class LocationOpenJob : public LocationJobBase {
public:
	LocationOpenJob(int *handlePtr, int locMethod, int headMethod,
			const wchar_t *msg, const wchar_t *info)
		: LocationJobBase(handlePtr),
		  m_locationMethod(locMethod),
		  m_headingMethod(headMethod),
		  m_msg(msg),
		  m_info(info)
	{
	}

	virtual int Run()
	{
		m_result = sceLocationOpen(m_handlePtr, m_locationMethod, m_headingMethod);
		if (m_result == 0 && m_msg != NULL && m_msg[0] != 0 &&
		    m_info != NULL && m_info[0] != 0) {
			m_result = sceLocationConfirmSetMessage(*m_handlePtr, m_msg, m_info, 0);
		}
		return 0;
	}

	int m_locationMethod;
	int m_headingMethod;
	const wchar_t *m_msg;
	const wchar_t *m_info;
};

class LocationCloseJob : public LocationJobBase {
public:
	LocationCloseJob(int *handlePtr)
		: LocationJobBase(handlePtr)
	{
	}

	virtual int Run()
	{
		m_result = sceLocationClose(*m_handlePtr);
		*m_handlePtr = 0;
		return 0;
	}
};

class LocationStartCallbackJob : public LocationJobBase {
public:
	LocationStartCallbackJob(int *handlePtr, int interval, void *cb, void *userdata)
		: LocationJobBase(handlePtr),
		  m_interval(interval),
		  m_cb(cb),
		  m_userdata(userdata)
	{
	}

	virtual int Run()
	{
		m_result = sceLocationStartLocationCallback(*m_handlePtr, m_interval, m_cb, m_userdata);
		return 0;
	}

	int m_interval;
	void *m_cb;
	void *m_userdata;
};

class HeadingStartCallbackJob : public LocationJobBase {
public:
	HeadingStartCallbackJob(int *handlePtr, int diff, void *cb, void *userdata)
		: LocationJobBase(handlePtr),
		  m_diff(diff),
		  m_cb(cb),
		  m_userdata(userdata)
	{
	}

	virtual int Run()
	{
		m_result = sceLocationStartHeadingCallback(*m_handlePtr, (float)m_diff, m_cb, m_userdata);
		return 0;
	}

	int m_diff;
	void *m_cb;
	void *m_userdata;
};

class LocationStopCallbackJob : public LocationJobBase {
public:
	LocationStopCallbackJob(int *handlePtr)
		: LocationJobBase(handlePtr)
	{
	}

	virtual int Run()
	{
		m_result = sceLocationStopLocationCallback(*m_handlePtr);
		return 0;
	}
};

class HeadingStopCallbackJob : public LocationJobBase {
public:
	HeadingStopCallbackJob(int *handlePtr)
		: LocationJobBase(handlePtr)
	{
	}

	virtual int Run()
	{
		m_result = sceLocationStopHeadingCallback(*m_handlePtr);
		return 0;
	}
};

class LocationConfirmJob : public LocationJobBase {
public:
	LocationConfirmJob(int *handlePtr)
		: LocationJobBase(handlePtr)
	{
	}

	virtual int Run()
	{
		m_result = sceLocationConfirm(*m_handlePtr);
		return 0;
	}
};

class LocationConfirmAbortJob : public LocationJobBase {
public:
	LocationConfirmAbortJob(int *handlePtr)
		: LocationJobBase(handlePtr)
	{
	}

	virtual int Run()
	{
		m_result = sceLocationConfirmAbort(*m_handlePtr);
		return 0;
	}
};

#endif /* FW_TYPE_CEX */
} /* namespace */

int SpaceSensorLocationInit(const wchar_t *confirmMsg, const wchar_t *confirmInfo)
{
	if (s_locationInitialized)
		return -2;
#if FW_TYPE_CEX
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_LOCATION_EXTENSION) < 0)
		return -1;
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_LOCATION_INTERNAL) < 0)
		return -1;
	s_locationInitialized = true;
	if (SceLibLocationInternal_3500A98C(1, 0x10000) < 0)
		return -1;
	uint32_t status = 0;

	if (sceLocationGetDeviceStatus(&status) < 0)
		return -1;
	s_locationDeviceStatus = (status & 4) ? 2 : 1;
#else
	s_locationInitialized = true;
#endif
	s_confirmMessage = confirmMsg;
	s_confirmInfo = confirmInfo;
	return 0;
}

int SpaceSensorLocationTerm()
{
#if FW_TYPE_CEX
	if (s_locationInitialized) {
		sceLocationTerm();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_LOCATION_INTERNAL);
		sceSysmoduleUnloadModule(SCE_SYSMODULE_LOCATION_EXTENSION);
	}
#endif
	s_confirmMessage = NULL;
	s_locationInitialized = false;
	s_confirmInfo = NULL;
	return 0;
}

int SpaceSensorLocationWaitIdle()
{
	job::JobQueue *queue = PanoramaJobQueueGet(2);

	if (queue != NULL)
		queue->WaitEmpty();
	return 0;
}

int SpaceSensorLocationGetDeviceStatus()
{
	return s_locationDeviceStatus;
}

bool SpaceSensorManager::IsValidCoordinates(double latitude, double longitude)
{
	return (latitude >= -90.0 && latitude <= 90.0 &&
		longitude >= -180.0 && longitude <= 180.0);
}

int SpaceSensorManager::TranslateLocationError(int err)
{
	if (err > SCE_LOCATION_ERROR_DIALOG_RESULT_NONE) {
		if (err >= 0) {
			if (err <= 0)
				return 1;
		} else if (err <= SCE_LOCATION_ERROR_DISABLE_APPLICATION) {
			return 2;
		}
	} else if (err > SCE_LOCATION_ERROR_INVALID_ARG - 1 && err <= SCE_LOCATION_ERROR_UNKNOWN_205) {
		switch (err) {
		case SCE_LOCATION_ERROR_INVALID_ARG:
		case SCE_LOCATION_ERROR_BUSY:
		case SCE_LOCATION_ERROR_UNKNOWN_205:
			return 1;
		case SCE_LOCATION_ERROR_NO_DEVICE:
		case SCE_LOCATION_ERROR_UNKNOWN_204:
			return 0;
		case SCE_LOCATION_ERROR_NO_PERMISSION:
			return 2;
		}
	}
	return 0;
}

SpaceSensorManager::SpaceSensorManager()
	: m_mutex("SceCameraCoreSpaceSensorManagerLocationMutex", 0),
	  m_permissionState(0),
	  m_locationHandle(0),
	  m_locationTick(0),
	  m_permissionRequested(false),
	  m_permissionPending(false),
	  m_state(0),
	  m_activeMask(0),
	  m_callback(NULL),
	  m_userdata(NULL),
	  m_startTick(0),
	  m_timeoutMode(0),
	  m_requestState(0),
	  m_resultCode(0)
{
	m_location.latitude = SPACE_SENSOR_INVALID_DOUBLE;
	m_location.longitude = SPACE_SENSOR_INVALID_DOUBLE;
	m_location.altitude = SPACE_SENSOR_INVALID_DOUBLE;
	m_location.accuracy = SPACE_SENSOR_INVALID_FLOAT;
	m_location.speed = SPACE_SENSOR_INVALID_FLOAT;
	m_location.bearing = SPACE_SENSOR_INVALID_FLOAT;
	m_location.timestamp = 0;

	m_heading.heading = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qx = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qy = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qz = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qw = SPACE_SENSOR_INVALID_FLOAT;

	m_jobSlots.Grow(SLOT_COUNT);
	m_jobSlots.SetRemovedFunction(JobRemovedCB, this);
}

SpaceSensorManager::~SpaceSensorManager()
{
}

void SpaceSensorManager::ResetLocationData()
{
	m_location.latitude = SPACE_SENSOR_INVALID_DOUBLE;
	m_location.longitude = SPACE_SENSOR_INVALID_DOUBLE;
	m_location.altitude = SPACE_SENSOR_INVALID_DOUBLE;
	m_location.accuracy = SPACE_SENSOR_INVALID_FLOAT;
	m_location.speed = SPACE_SENSOR_INVALID_FLOAT;
	m_location.bearing = SPACE_SENSOR_INVALID_FLOAT;
	m_location.timestamp = 0;
	m_locationTick = 0;
}

#if FW_TYPE_CEX
__attribute__((noinline))
#else
inline
#endif
void SpaceSensorManager::ExpireStaleLocation()
{
	uint64_t nowTick = 0;

	if (rtc::GetCurrentTick(&nowTick) != 0)
		nowTick = 0;
	m_mutex.Lock();
#if FW_TYPE_CEX
	if (m_locationTick == 0 || nowTick < m_locationTick ||
	    nowTick - m_locationTick > SPACE_SENSOR_STALE_TICK_LIMIT) {
		ResetLocationData();
	}
#endif
	m_mutex.Unlock();
}

int SpaceSensorManager::RequestPermission()
{
	m_mutex.Lock();
	if (!s_locationInitialized || m_state <= 0) {
		m_mutex.Unlock();
		return -2;
	}
	int ret = -1;

#if FW_TYPE_CEX
	m_jobSlots.Cancel(SLOT_GET_PERMISSION);
	job::JobQueue *queue = PanoramaJobQueueGet(2);

	if (queue != NULL) {
		common::SharedPtr<job::JobItem> item(new LocationGetPermissionJob(&m_locationHandle));

		if (item.get() != NULL)
			ret = m_jobSlots.Enqueue(SLOT_GET_PERMISSION, queue, item);
	}
#endif
	m_permissionState = 0;
	if (ret == 0)
		m_permissionPending = true;
	m_mutex.Unlock();
	return ret;
}

int SpaceSensorManager::Open()
{
	m_mutex.Lock();
	if (!s_locationInitialized || m_state != 0) {
		m_mutex.Unlock();
		return -2;
	}
	m_state = 1;
	m_activeMask = 0;
	m_permissionState = 0;
	uint64_t nowTick = 0;

	if (rtc::GetCurrentTick(&nowTick) != 0)
		nowTick = 0;
	ExpireStaleLocation();
	m_permissionRequested = false;
	m_heading.heading = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qx = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qy = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qz = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qw = SPACE_SENSOR_INVALID_FLOAT;
	m_permissionPending = false;
	m_callback = NULL;
	m_userdata = NULL;
	m_startTick = 0;
	m_timeoutMode = 0;
	m_requestState = 0;
	m_resultCode = 0;

	int ret = 0;
#if FW_TYPE_CEX
	m_jobSlots.Cancel(SLOT_OPEN);
	ret = -1;
	job::JobQueue *queue = PanoramaJobQueueGet(2);

	if (queue != NULL) {
		common::SharedPtr<job::JobItem> item(
			new LocationOpenJob(&m_locationHandle, 1, 36, s_confirmMessage, s_confirmInfo));

		if (item.get() != NULL)
			ret = m_jobSlots.Enqueue(SLOT_OPEN, queue, item);
	}
	RequestPermission();
#endif
	m_mutex.Unlock();
	return ret;
}

int SpaceSensorManager::Close()
{
	m_mutex.Lock();
	if (!s_locationInitialized || m_state > 1) {
		m_mutex.Unlock();
		return -2;
	}
	if (m_state <= 0) {
		m_mutex.Unlock();
		return 0;
	}
	m_state = 0;
	m_permissionState = 0;
	m_heading.heading = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qx = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qy = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qz = SPACE_SENSOR_INVALID_FLOAT;
	m_heading.qw = SPACE_SENSOR_INVALID_FLOAT;
	m_permissionRequested = false;
	m_permissionPending = false;
	m_callback = NULL;
	m_userdata = NULL;
	m_startTick = 0;
	m_timeoutMode = 0;
	m_requestState = 0;
	m_resultCode = 0;

	int ret = 0;
#if FW_TYPE_CEX
	m_jobSlots.Cancel(SLOT_OPEN);
	m_jobSlots.Cancel(SLOT_CLOSE);
	ret = -1;
	job::JobQueue *queue = PanoramaJobQueueGet(2);

	if (queue != NULL) {
		common::SharedPtr<job::JobItem> item(new LocationCloseJob(&m_locationHandle));

		if (item.get() != NULL)
			ret = m_jobSlots.Enqueue(SLOT_CLOSE, queue, item);
	}
#endif
	m_mutex.Unlock();
	return ret;
}

int SpaceSensorManager::StartCallback(int mask)
{
	m_mutex.Lock();
	if (!s_locationInitialized || m_state <= 0 || mask == 0 || (mask & m_activeMask) != 0) {
		m_mutex.Unlock();
		return -2;
	}
	m_activeMask |= mask;
	m_state = 2;

	int ret = 0;
#if FW_TYPE_CEX
	bool wantLoc = (mask & START_MODE_LOCATION) != 0;
	bool wantHead = (mask & START_MODE_HEADING) != 0;

	if (wantLoc)
		m_jobSlots.Cancel(SLOT_START_LOCATION);
	if (wantHead)
		m_jobSlots.Cancel(SLOT_START_HEADING);

	bool okLoc = false;
	bool okHead = false;
	job::JobQueue *queue = PanoramaJobQueueGet(2);

	if (queue != NULL) {
		if (!wantLoc) {
			okLoc = true;
		} else {
			common::SharedPtr<job::JobItem> item(
				new LocationStartCallbackJob(&m_locationHandle, 0,
							     (void *)LocationCB, this));

			if (item.get() != NULL) {
				ret = m_jobSlots.Enqueue(SLOT_START_LOCATION, queue, item);
				if (ret == 0)
					okLoc = true;
			}
		}
		if (!wantHead) {
			okHead = true;
		} else {
			common::SharedPtr<job::JobItem> item(
				new HeadingStartCallbackJob(&m_locationHandle, 0,
							    (void *)HeadingCB, this));

			if (item.get() != NULL) {
				ret = m_jobSlots.Enqueue(SLOT_START_HEADING, queue, item);
				if (ret == 0)
					okHead = true;
			}
		}
	}
	if (!okLoc || !okHead)
		ret = -1;
#endif
	m_mutex.Unlock();
	return ret;
}

int SpaceSensorManager::StopCallback(int mask)
{
	m_mutex.Lock();
	if (!s_locationInitialized) {
		m_mutex.Unlock();
		return -2;
	}
	if (m_state < 2) {
		m_mutex.Unlock();
		return 0;
	}
	if (mask == 0) {
		m_mutex.Unlock();
		return -2;
	}
	m_activeMask &= ~mask;
	if (m_activeMask == 0)
		m_state = 1;

	int ret = 0;
#if FW_TYPE_CEX
	bool stopLoc = (mask & START_MODE_LOCATION) != 0;
	bool stopHead = (mask & START_MODE_HEADING) != 0;

	if (stopLoc) {
		m_jobSlots.Cancel(SLOT_START_LOCATION);
		m_jobSlots.Cancel(SLOT_STOP_LOCATION);
	}
	if (stopHead) {
		m_jobSlots.Cancel(SLOT_START_HEADING);
		m_jobSlots.Cancel(SLOT_STOP_HEADING);
	}

	bool okLoc = false;
	bool okHead = false;
	job::JobQueue *queue = PanoramaJobQueueGet(2);

	if (queue != NULL) {
		if (!stopLoc) {
			okLoc = true;
		} else {
			common::SharedPtr<job::JobItem> item(
				new LocationStopCallbackJob(&m_locationHandle));

			if (item.get() != NULL) {
				ret = m_jobSlots.Enqueue(SLOT_STOP_LOCATION, queue, item);
				if (ret == 0)
					okLoc = true;
			}
		}
		if (!stopHead) {
			okHead = true;
		} else {
			common::SharedPtr<job::JobItem> item(
				new HeadingStopCallbackJob(&m_locationHandle));

			if (item.get() != NULL) {
				ret = m_jobSlots.Enqueue(SLOT_STOP_HEADING, queue, item);
				if (ret == 0)
					okHead = true;
			}
		}
	}
	if (!okLoc || !okHead)
		ret = -1;
#endif
	m_mutex.Unlock();
	return ret;
}

int SpaceSensorManager::StopHeading()
{
	return StopCallback(START_MODE_HEADING);
}

int SpaceSensorManager::StartHeading()
{
	return StartCallback(START_MODE_HEADING);
}

int SpaceSensorManager::CheckLocationValidity(int mode, uint64_t nowTick)
{
	(void)mode;
	m_mutex.Lock();
	if (nowTick < m_startTick) {
		m_mutex.Unlock();
		return 2;
	}
	if (nowTick - m_startTick > s_timeoutTicks[m_timeoutMode] ||
	    (IsValidCoordinates(m_location.latitude, m_location.longitude) &&
	     (m_timeoutMode != 0 ||
	      (m_location.accuracy > SPACE_SENSOR_VALID_THRESHOLD &&
	       m_location.accuracy <= 250.0f)))) {
		m_mutex.Unlock();
		return 0;
	}
	m_mutex.Unlock();
	return 1;
}

bool SpaceSensorManager::IsConfirmDialogRunning()
{
	m_mutex.Lock();
	if (!s_locationInitialized || m_state <= 0 ||
	    m_jobSlots.Contains(SLOT_OPEN) || m_jobSlots.Contains(SLOT_CLOSE)) {
		m_mutex.Unlock();
		return false;
	}
	bool running = false;
#if FW_TYPE_CEX
	int status = SCE_LOCATION_DIALOG_STATUS_FINISHED;

	if (sceLocationConfirmGetStatus(m_locationHandle, &status) == 0) {
		if (status > SCE_LOCATION_DIALOG_STATUS_IDLE) {
			if (status <= SCE_LOCATION_DIALOG_STATUS_RUNNING) {
				running = true;
			} else if (status <= SCE_LOCATION_DIALOG_STATUS_FINISHED &&
				   m_permissionRequested) {
				m_permissionRequested = false;
				RequestPermission();
			}
		} else if (status == SCE_LOCATION_DIALOG_STATUS_IDLE && m_permissionRequested) {
			m_permissionRequested = false;
			RequestPermission();
		}
	}
#endif
	m_mutex.Unlock();
	return running;
}

void SpaceSensorManager::CancelLocationInternal(int reason)
{
	m_mutex.Lock();
	if (m_requestState != 0 && m_resultCode == 0)
		m_resultCode = reason;
	if (m_requestState == 1) {
		m_jobSlots.Cancel(SLOT_REQUEST_OPEN);
		m_requestState = 4;
	} else if (m_requestState == 2) {
		m_requestState = (StopCallback(START_MODE_LOCATION) == 0) ? 3 : 4;
	}
	m_mutex.Unlock();
}

void SpaceSensorManager::Update()
{
	m_mutex.Lock();
	if (!s_locationInitialized || m_state <= 0) {
		m_mutex.Unlock();
		return;
	}
	IsConfirmDialogRunning();
	uint64_t nowTick = 0;

	if (rtc::GetCurrentTick(&nowTick) != 0)
		nowTick = 0;
	ExpireStaleLocation();

	if (m_requestState == 2) {
		int validity = CheckLocationValidity(2, nowTick);

		if (validity == 0) {
			int code = IsValidCoordinates(m_location.latitude, m_location.longitude) ? 1 : 2;

			CancelLocationInternal(code);
		} else if (validity == 2) {
			CancelLocationInternal(3);
		}
	} else if (m_requestState == 4) {
		int notifyCode = 0;
		bool immediate = false;

		switch (m_resultCode) {
		case 1:
			notifyCode = 1;
			break;
		case 2:
			ResetLocationData();
			notifyCode = 2;
			break;
		case 4:
			ResetLocationData();
			notifyCode = 4;
			immediate = true;
			break;
		case 5:
			ResetLocationData();
			notifyCode = 5;
			immediate = true;
			break;
		case 6:
			ResetLocationData();
			notifyCode = 6;
			immediate = true;
			break;
		default:
			ResetLocationData();
			notifyCode = 3;
			break;
		}
		if (immediate ||
		    (nowTick != 0 && nowTick >= m_startTick &&
		     nowTick - m_startTick >= SPACE_SENSOR_MIN_WAIT_TICK)) {
			if (m_callback != NULL)
				m_callback(m_userdata, notifyCode);
			m_callback = NULL;
			m_userdata = NULL;
			m_startTick = 0;
			m_timeoutMode = 0;
			m_requestState = 0;
			m_resultCode = 0;
		}
	}
	m_mutex.Unlock();
}

int SpaceSensorManager::RequestLocation(SpaceSensorLocationCallback cb, void *userdata,
					int timeoutMode)
{
	m_mutex.Lock();
	m_mutex.Lock();
	bool busy = (m_requestState != 0);

	m_mutex.Unlock();
	if (busy) {
		m_mutex.Unlock();
		return 0;
	}
#if FW_TYPE_CEX
	if (timeoutMode == 0 || timeoutMode == 1) {
		job::JobQueue *queue = PanoramaJobQueueGet(2);

		if (queue != NULL) {
			common::SharedPtr<job::JobItem> item(new RequestLocationJob());

			if (item.get() != NULL &&
			    m_jobSlots.Enqueue(SLOT_REQUEST_OPEN, queue, item) == 0) {
				m_callback = cb;
				m_userdata = userdata;
				m_startTick = 0;
				m_timeoutMode = timeoutMode;
				m_requestState = 1;
				m_resultCode = 0;
				ResetLocationData();
				m_mutex.Unlock();
				return 0;
			}
		}
	}
#else
	(void)cb;
	(void)userdata;
	(void)timeoutMode;
#endif
	m_callback = NULL;
	m_userdata = NULL;
	m_startTick = 0;
	m_timeoutMode = 0;
	m_requestState = 0;
	m_resultCode = 0;
	ResetLocationData();
	m_mutex.Unlock();
	return -1;
}

int SpaceSensorManager::CancelLocation(int reason)
{
	m_mutex.Lock();
	m_mutex.Lock();
	bool busy = (m_requestState != 0);

	m_mutex.Unlock();
	if (busy) {
		int code = (reason == 3) ? 5 : 6;

		CancelLocationInternal(code);
	}
	m_mutex.Unlock();
	return 0;
}

int SpaceSensorManager::GetPermissionState()
{
	m_mutex.Lock();
	int state = 0;

	if (m_permissionState == 1) {
		state = IsValidCoordinates(m_location.latitude, m_location.longitude) ? 3 : 2;
	} else if (m_permissionState == 2) {
		state = 1;
	}
	m_mutex.Unlock();
	return state;
}

bool SpaceSensorManager::IsPermissionPending()
{
	m_mutex.Lock();
	bool pending = m_permissionPending;

	m_mutex.Unlock();
	return pending;
}

SpaceSensorLocationInfo SpaceSensorManager::GetLocation()
{
	SpaceSensorLocationInfo info;

	m_mutex.Lock();
	if (m_permissionState == 1) {
		info = m_location;
		m_mutex.Unlock();
		return info;
	}
	m_mutex.Unlock();
	info.latitude = SPACE_SENSOR_INVALID_DOUBLE;
	info.longitude = SPACE_SENSOR_INVALID_DOUBLE;
	info.altitude = SPACE_SENSOR_INVALID_DOUBLE;
	info.accuracy = SPACE_SENSOR_INVALID_FLOAT;
	info.speed = SPACE_SENSOR_INVALID_FLOAT;
	info.bearing = SPACE_SENSOR_INVALID_FLOAT;
	info.timestamp = 0;
	return info;
}

float SpaceSensorManager::GetHeading(int flip)
{
	float result = SPACE_SENSOR_INVALID_FLOAT;

	m_mutex.Lock();
	int screenOri = GetScreenOrientation();
	int motionOri = GetMotionFullOrientation();

	if (screenOri == motionOri) {
		if (m_heading.heading > SPACE_SENSOR_VALID_THRESHOLD) {
			result = m_heading.heading;
			if (flip == 1)
				result += 180.0f;
		}
	} else if (m_heading.qx > SPACE_SENSOR_VALID_THRESHOLD &&
		   m_heading.qy > SPACE_SENSOR_VALID_THRESHOLD &&
		   m_heading.qz > SPACE_SENSOR_VALID_THRESHOLD &&
		   m_heading.qw > SPACE_SENSOR_VALID_THRESHOLD) {
		float qx = m_heading.qx;
		float qy = m_heading.qy;
		float qz = m_heading.qz;
		float qw = m_heading.qw;
		float angle = sce_paf_atan2f(1.0f - 2.0f * (qw * qw + qz * qz),
					     2.0f * (qy * qz - qx * qw));

		result = angle * SPACE_SENSOR_RAD_TO_DEG_NEG;
		switch (screenOri) {
		case 2:
			result += 180.0f;
			break;
		case 3:
			result += 270.0f;
			break;
		case 4:
			result += 90.0f;
			break;
		default:
			break;
		}
	}
	if (result > SPACE_SENSOR_VALID_THRESHOLD) {
		int turns = (int)(result / 360.0f);

		result -= (float)turns * 360.0f;
		if (result < 0.0f)
			result += 360.0f;
	}
	m_mutex.Unlock();
	return result;
}

int SpaceSensorManager::StartConfirmDialog()
{
	m_mutex.Lock();
	if (!s_locationInitialized || m_state <= 0) {
		m_mutex.Unlock();
		return -2;
	}
	int ret = -1;

#if FW_TYPE_CEX
	m_jobSlots.Cancel(SLOT_CONFIRM_CLOSE);
	m_jobSlots.Cancel(SLOT_CONFIRM_OPEN);
	job::JobQueue *queue = PanoramaJobQueueGet(2);

	if (queue != NULL) {
		common::SharedPtr<job::JobItem> item(new LocationConfirmJob(&m_locationHandle));

		if (item.get() != NULL)
			ret = m_jobSlots.Enqueue(SLOT_CONFIRM_OPEN, queue, item);
	}
#endif
	m_mutex.Unlock();
	return ret;
}

int SpaceSensorManager::StopConfirmDialog()
{
	m_mutex.Lock();
	if (!s_locationInitialized || m_state <= 0) {
		m_mutex.Unlock();
		return -2;
	}
	int ret = -1;

#if FW_TYPE_CEX
	m_jobSlots.Cancel(SLOT_CONFIRM_OPEN);
	m_jobSlots.Cancel(SLOT_CONFIRM_CLOSE);
	job::JobQueue *queue = PanoramaJobQueueGet(2);

	if (queue != NULL) {
		common::SharedPtr<job::JobItem> item(new LocationConfirmAbortJob(&m_locationHandle));

		if (item.get() != NULL)
			ret = m_jobSlots.Enqueue(SLOT_CONFIRM_CLOSE, queue, item);
	}
#endif
	m_permissionRequested = false;
	m_mutex.Unlock();
	return ret;
}

void SpaceSensorManager::OnLocationCallback(int result, const void *info)
{
	const SceLocationInfoRaw *loc = (const SceLocationInfoRaw *)info;

	m_mutex.Lock();
	if (m_requestState == 2) {
		if (result != 0 || loc == NULL ||
		    !IsValidCoordinates(loc->latitude, loc->longitude)) {
			ResetLocationData();
		} else {
			if (rtc::GetCurrentTick(&m_locationTick) != 0)
				m_locationTick = 0;
			m_location.latitude = loc->latitude;
			m_location.longitude = loc->longitude;
			m_location.altitude = SPACE_SENSOR_INVALID_DOUBLE;
			m_location.accuracy = (loc->accuracy >= 0.0f) ? loc->accuracy
								      : SPACE_SENSOR_INVALID_FLOAT;
			m_location.speed = SPACE_SENSOR_INVALID_FLOAT;
			m_location.bearing = SPACE_SENSOR_INVALID_FLOAT;
			m_location.timestamp = loc->timestamp;
		}
	}
	m_mutex.Unlock();
}

void SpaceSensorManager::OnHeadingCallback(int result, const void *info)
{
	const SceHeadingInfoRaw *hd = (const SceHeadingInfoRaw *)info;

	m_mutex.Lock();
	if (result == 0 && hd != NULL && hd->status == 2 &&
	    hd->trueHeading <= 360.0f && hd->trueHeading >= 0.0f &&
	    hd->qw > SPACE_SENSOR_VALID_THRESHOLD &&
	    hd->qx > SPACE_SENSOR_VALID_THRESHOLD &&
	    hd->qy > SPACE_SENSOR_VALID_THRESHOLD &&
	    hd->qz > SPACE_SENSOR_VALID_THRESHOLD) {
		m_heading.heading = hd->trueHeading;
		m_heading.qx = hd->qx;
		m_heading.qy = hd->qy;
		m_heading.qz = hd->qz;
		m_heading.qw = hd->qw;
	} else {
		m_heading.heading = SPACE_SENSOR_INVALID_FLOAT;
		m_heading.qx = SPACE_SENSOR_INVALID_FLOAT;
		m_heading.qy = SPACE_SENSOR_INVALID_FLOAT;
		m_heading.qz = SPACE_SENSOR_INVALID_FLOAT;
		m_heading.qw = SPACE_SENSOR_INVALID_FLOAT;
	}
	m_mutex.Unlock();
}

#if FW_TYPE_CEX
void SpaceSensorManager::LocationCB(int result, int handle, const void *info, void *userdata)
{
	((SpaceSensorManager *)userdata)->OnLocationCallback(result, info);
	(void)handle;
}

void SpaceSensorManager::HeadingCB(int result, int handle, const void *info, void *userdata)
{
	((SpaceSensorManager *)userdata)->OnHeadingCallback(result, info);
	(void)handle;
}
#endif

void SpaceSensorManager::OnJobRemoved(uint32_t slot, common::SharedPtr<job::JobItem> item)
{
	switch (slot) {
	case SLOT_REQUEST_OPEN: {
		RequestLocationJob *job = (RequestLocationJob *)item.get();

		m_mutex.Lock();
		if (m_requestState == 1) {
			if (job == NULL) {
				CancelLocationInternal(3);
			} else if (job->m_result == 1) {
				int err = rtc::GetCurrentTick(&m_startTick);

				if (err == 0) {
					err = StartCallback(START_MODE_LOCATION);
					if (err == 0) {
						if (m_callback != NULL)
							m_callback(m_userdata, 0);
						m_requestState = 2;
					}
				}
				if (err != 0)
					CancelLocationInternal(3);
			} else if (job->m_result == 2) {
				CancelLocationInternal(4);
			} else {
				CancelLocationInternal(3);
			}
		}
		m_mutex.Unlock();
		break;
	}
	case SLOT_GET_PERMISSION: {
		LocationGetPermissionJob *job = (LocationGetPermissionJob *)item.get();

		m_mutex.Lock();
		m_permissionPending = false;
		if (job != NULL) {
			if (job->m_result == SCE_LOCATION_ERROR_NO_PERMISSION) {
				m_permissionState = 2;
				if (job->m_info.data[2] == 1)
					StartConfirmDialog();
				else
					ResetLocationData();
			} else {
				m_permissionState = TranslateLocationError(job->m_result);
				if (m_permissionState != 1)
					ResetLocationData();
			}
		} else {
			m_permissionState = 0;
			ResetLocationData();
		}
		m_mutex.Unlock();
		break;
	}
	case SLOT_START_LOCATION: {
		LocationJobBase *job = (LocationJobBase *)item.get();

		m_mutex.Lock();
		if (m_requestState == 2 && (job == NULL || job->m_result != 0))
			CancelLocationInternal(3);
		m_mutex.Unlock();
		break;
	}
	case SLOT_STOP_LOCATION:
		m_mutex.Lock();
		if (m_requestState == 3)
			m_requestState = 4;
		m_mutex.Unlock();
		break;
	case SLOT_CONFIRM_OPEN:
		m_permissionRequested = true;
		break;
	default:
		break;
	}
}

void SpaceSensorManager::JobRemovedCB(uint32_t slot, common::SharedPtr<job::JobItem> item,
				      void *userdata)
{
	if (userdata != NULL)
		((SpaceSensorManager *)userdata)->OnJobRemoved(slot, item);
}
