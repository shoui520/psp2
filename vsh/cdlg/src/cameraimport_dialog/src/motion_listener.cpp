/*
 * SceCamImportDialogPlugin: Motion/orientation listener for camera UI rotation.
 */
#include <stddef.h>
#include <stdint.h>
#include <common/shared_ptr.h>
#include <inputdevice/inputdevice.h>
#include <inputdevice/motionsensor.h>
#include "motion_listener.h"

using namespace paf;
using namespace paf::common;
using namespace paf::inputdevice;

static MotionInputListener *s_motionListener = NULL;
static SharedPtr<InputListener> s_motionListenerRef;

MotionHandler::~MotionHandler()
{
}

void MotionHandler::OnMotionSensorError(int error)
{
	(void)error;
}

void MotionInputListener::OnUpdate(const Data *data)
{
	if (data == NULL || data->m_motion_data == NULL)
		return;
	const motionsensor::Data *motion = data->m_motion_data;
	int sensorErr = ((motion->data_info & 1) != 0) ? 1 : 0;

	if (m_disabled == 0 && m_sensorError != sensorErr) {
		m_sensorError = sensorErr;
		for (list<Entry>::iterator it = m_handlers.begin(); it != m_handlers.end(); ++it) {
			if (it->enabled)
				it->handler->OnMotionSensorError(sensorErr);
		}
		motion = data->m_motion_data;
	}

	int orient = 0;
	if (motion != NULL) {
		float bx = motion->basic_orientation.extract_x();
		float by = motion->basic_orientation.extract_y();
		float bz = motion->basic_orientation.extract_z();
		if (static_cast<int>(bx * bx + by * by + bz * bz) == 1) {
			if (bx > 0.0f)
				orient = 4;
			else if (bx < 0.0f)
				orient = 3;
			else if (by > 0.0f)
				orient = 1;
			else if (by < 0.0f)
				orient = 2;
			else if (bz > 0.0f)
				orient = 5;
			else if (bz < 0.0f)
				orient = 6;
		}
	}

	if (m_pendingOrientation == orient) {
		if (static_cast<uint32_t>(m_stableCount) < 24) {
			++m_stableCount;
		} else if (m_disabled == 0) {
			if (m_fullOrientation != orient) {
				m_fullOrientation = orient;
				for (list<Entry>::iterator it = m_handlers.begin();
				     it != m_handlers.end(); ++it) {
					if (it->enabled && it->mode == 0)
						it->handler->OnOrientationChanged(orient);
				}
			}
			if (orient > 0 && orient <= 4 && m_orientation != orient) {
				m_orientation = orient;
				for (list<Entry>::iterator it = m_handlers.begin();
				     it != m_handlers.end(); ++it) {
					if (it->enabled && it->mode == 1)
						it->handler->OnOrientationChanged(orient);
				}
			}
		}
	} else {
		m_stableCount = 0;
	}
	m_pendingOrientation = orient;
#ifdef CAMERAIMPORT_MOTION_ROTATION_MATRIX
	m_rotationMatrix = data->m_motion_data->rotation_matrix;
#endif
}

void AddMotionHandler(MotionHandler *handler, int flags)
{
	if (s_motionListener == NULL)
		return;
	MotionInputListener::Entry entry;

	entry.handler = handler;
	entry.enabled = false;
	entry.mode = flags;
	s_motionListener->m_handlers.push_back(entry);
}

void RemoveMotionHandler(MotionHandler *handler)
{
	if (s_motionListener == NULL)
		return;
	for (list<MotionInputListener::Entry>::iterator it = s_motionListener->m_handlers.begin();
	     it != s_motionListener->m_handlers.end(); ++it) {
		if (it->handler == handler) {
			s_motionListener->m_handlers.erase(it);
			return;
		}
	}
}

void EnableMotionHandler(MotionHandler *handler)
{
	if (s_motionListener == NULL)
		return;
	for (list<MotionInputListener::Entry>::iterator it = s_motionListener->m_handlers.begin();
	     it != s_motionListener->m_handlers.end(); ++it) {
		if (it->handler == handler) {
			it->enabled = true;
			return;
		}
	}
}

void DisableMotionHandler(MotionHandler *handler)
{
	if (s_motionListener == NULL)
		return;
	for (list<MotionInputListener::Entry>::iterator it = s_motionListener->m_handlers.begin();
	     it != s_motionListener->m_handlers.end(); ++it) {
		if (it->handler == handler) {
			it->enabled = false;
			return;
		}
	}
}

__attribute__((noinline)) int GetMotionOrientation(void)
{
	return (s_motionListener != NULL) ? s_motionListener->m_orientation
					  : CAMERA_ORIENTATION_NORMAL;
}

#ifdef CAMERAIMPORT_MOTION_FULL_ORIENT
__attribute__((noinline)) int GetMotionFullOrientation(void)
{
	return (s_motionListener != NULL) ? s_motionListener->m_fullOrientation : 0;
}
#endif

__attribute__((noinline)) int GetMotionSensorError(void)
{
	return (s_motionListener != NULL) ? s_motionListener->m_sensorError : 0;
}

void CreateMotionListener(void)
{
	SceFVector3 thresholds = { 20.0f, 10.0f, 25.0f };

	ScePafMisc_DC13D542(&thresholds);
	s_motionListener = new MotionInputListener();
	s_motionListenerRef = SharedPtr<InputListener>(s_motionListener);
}

void DestroyMotionListener(void)
{
	s_motionListener = NULL;
	s_motionListenerRef.reset();
}

void StartMotionListener(void)
{
	AddInputListener(s_motionListenerRef);
}

void StopMotionListener(void)
{
	if (s_motionListenerRef.get() != NULL)
		DelInputListener(s_motionListenerRef);
}
