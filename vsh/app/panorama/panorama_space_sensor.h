/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): location & heading manager (SpaceSensorManager).
 */
#ifndef PANORAMA_SPACE_SENSOR_H
#define PANORAMA_SPACE_SENSOR_H

#include <stdint.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <thread/thread.h>

struct SpaceSensorLocationInfo {
	double latitude;
	double longitude;
	double altitude;
	float accuracy;
	float speed;
	float bearing;
	uint64_t timestamp;
};

struct SpaceSensorHeadingInfo {
	float heading;
	float qx;
	float qy;
	float qz;
	float qw;
};

typedef void (*SpaceSensorLocationCallback)(void *userdata, int result);

int SpaceSensorLocationInit(const wchar_t *confirmMsg, const wchar_t *confirmInfo);
int SpaceSensorLocationTerm();
int SpaceSensorLocationWaitIdle();
int SpaceSensorLocationGetDeviceStatus();

class SpaceSensorManager {
public:
	enum StartMode {
		START_MODE_LOCATION = 1,
		START_MODE_HEADING = 2
	};

	enum JobSlot {
		SLOT_REQUEST_OPEN = 0,
		SLOT_OPEN = 1,
		SLOT_CLOSE = 2,
		SLOT_GET_PERMISSION = 3,
		SLOT_START_LOCATION = 4,
		SLOT_START_HEADING = 5,
		SLOT_STOP_LOCATION = 6,
		SLOT_STOP_HEADING = 7,
		SLOT_CONFIRM_OPEN = 8,
		SLOT_CONFIRM_CLOSE = 9,
		SLOT_COUNT = 10
	};

	SpaceSensorManager();
	virtual ~SpaceSensorManager();

	int Open();
	int Close();
	int StartCallback(int mask);
	int StartHeading();
	int StopCallback(int mask);
	int StopHeading();
	int RequestPermission();
	int GetPermissionState();
	bool IsPermissionPending();
	bool IsConfirmDialogRunning();
	void Update();
	int RequestLocation(SpaceSensorLocationCallback cb, void *userdata, int timeoutMode);
	int CancelLocation(int reason);
	SpaceSensorLocationInfo GetLocation();
	float GetHeading(int flip);
	int StartConfirmDialog();
	int StopConfirmDialog();

	static bool IsValidCoordinates(double latitude, double longitude);
	static void JobRemovedCB(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item,
				 void *userdata);

private:
	void ResetLocationData();
	void ExpireStaleLocation();
	int CheckLocationValidity(int mode, uint64_t nowTick);
	void CancelLocationInternal(int reason);
	void OnLocationCallback(int result, const void *info);
	void OnHeadingCallback(int result, const void *info);
	void OnJobRemoved(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> item);
#if FW_TYPE_CEX
	static void LocationCB(int result, int handle, const void *info, void *userdata);
	static void HeadingCB(int result, int handle, const void *info, void *userdata);
#endif
	static int TranslateLocationError(int err);

	paf::thread::RMutex m_mutex;
	int m_permissionState;
	int m_locationHandle;
	SpaceSensorLocationInfo m_location;
	uint64_t m_locationTick;
	SpaceSensorHeadingInfo m_heading;
	paf::common::JobSlots m_jobSlots;
	bool m_permissionRequested;
	bool m_permissionPending;
	int m_state;
	int m_activeMask;
	SpaceSensorLocationCallback m_callback;
	void *m_userdata;
	uint64_t m_startTick;
	int m_timeoutMode;
	int m_requestState;
	int m_resultCode;
};

#endif /* PANORAMA_SPACE_SENSOR_H */
