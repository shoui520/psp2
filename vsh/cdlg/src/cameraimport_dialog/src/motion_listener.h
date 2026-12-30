/*
 * SceCamImportDialogPlugin: Motion/orientation listener for camera UI rotation.
 */
#ifndef CAMERAIMPORT_DIALOG_MOTION_LISTENER_H
#define CAMERAIMPORT_DIALOG_MOTION_LISTENER_H

#include <stdint.h>
#include <std/list>
#include <inputdevice/inputdevice.h>
#include <inputdevice/inputlistener.h>
#ifdef CAMERAIMPORT_MOTION_ROTATION_MATRIX
#include <math/using_vectormath/matrix.h>
#endif

/* Device orientation states */
enum {
	CAMERA_ORIENTATION_NORMAL = 1,
	CAMERA_ORIENTATION_180 = 2,
	CAMERA_ORIENTATION_90 = 3,
	CAMERA_ORIENTATION_270 = 4
};

class MotionHandler {
public:
	virtual ~MotionHandler();
	virtual void OnOrientationChanged(int orientation) = 0;
	virtual void OnMotionSensorError(int error);
};

class MotionInputListener : public paf::inputdevice::InputGestureListener {
public:
	struct Entry {
		MotionHandler *handler;
		bool enabled;
		int mode;
	};

	inline __attribute__((always_inline)) MotionInputListener()
		: m_orientation(CAMERA_ORIENTATION_NORMAL), m_fullOrientation(0), m_disabled(0),
		  m_pendingOrientation(0), m_stableCount(0), m_sensorError(0)
	{
		m_type = 5;
	}
	virtual ~MotionInputListener() {}
	virtual void OnUpdate(const paf::inputdevice::Data *data);

	paf::list<Entry> m_handlers;
	int m_orientation;
	int m_fullOrientation;
	int m_disabled;
	int m_pendingOrientation;
#ifdef CAMERAIMPORT_MOTION_ROTATION_MATRIX
	paf::math::matrix m_rotationMatrix;
#endif
	int m_stableCount;
	int m_sensorError;
};

void AddMotionHandler(MotionHandler *handler, int flags);
void RemoveMotionHandler(MotionHandler *handler);
void EnableMotionHandler(MotionHandler *handler);
void DisableMotionHandler(MotionHandler *handler);
int GetMotionOrientation(void);
#ifdef CAMERAIMPORT_MOTION_FULL_ORIENT
int GetMotionFullOrientation(void);
#endif
int GetMotionSensorError(void);
void CreateMotionListener(void);
void DestroyMotionListener(void);
void StartMotionListener(void);
void StopMotionListener(void);

#endif /* CAMERAIMPORT_DIALOG_MOTION_LISTENER_H */
