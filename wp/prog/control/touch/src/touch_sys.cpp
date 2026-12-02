/*
 * Welcome Park front/rear touch, controller, and motion input manager
 * (wp/prog/control/touch/src/touch_sys.cpp).
 */
#include "touch_sys.h"

#include <cmath>
#include <cstring>

namespace wp {

static TouchSys sTouchSys;

TouchSys::TouchSys()
	: mMotionEnabled(false), mInitialized(false)
{
	std::memset(mPanelInfo, 0, sizeof(mPanelInfo));
	std::memset(mPoints, 0, sizeof(mPoints));
	std::memset(mHistory, 0, sizeof(mHistory));
	mHistoryHead[0] = 0U;
	mHistoryHead[1] = 0U;
	std::memset(&mCtrl, 0, sizeof(mCtrl));
	std::memset(&mPrevCtrl, 0, sizeof(mPrevCtrl));
	std::memset(&mMotion, 0, sizeof(mMotion));
}

TouchSys::~TouchSys()
{
	finalize();
}

bool TouchSys::initialize()
{
	if (mInitialized)
		return true;

	for (uint32_t port = 0U; port < 2U; ++port) {
		sceTouchGetPanelInfo(port, &mPanelInfo[port]);
		sceTouchSetSamplingState(port, 1U); /* SCE_TOUCH_SAMPLING_STATE_START */
		sceTouchEnableTouchForce(port);
	}

	if (sceMotionStartSampling() >= 0) {
		sceMotionSetDeadband(1);
		sceMotionSetTiltCorrection(1);
		mMotionEnabled = true;
	}

	mInitialized = true;
	return true;
}

void TouchSys::finalize()
{
	if (!mInitialized)
		return;
	for (uint32_t port = 0U; port < 2U; ++port)
		sceTouchSetSamplingState(port, 0U);
	if (mMotionEnabled) {
		sceMotionStopSampling();
		mMotionEnabled = false;
	}
	mInitialized = false;
}

void TouchSys::updatePort(uint32_t port)
{
	WpTouchData raw;
	std::memset(&raw, 0, sizeof(raw));
	int32_t cnt = sceTouchPeek(port, &raw, 1U);
	if (cnt <= 0)
		return;

	mHistory[port][mHistoryHead[port]] = raw;
	mHistoryHead[port] = (mHistoryHead[port] + 1U) % kHistorySize;

	bool seen[kMaxPoints];
	std::memset(seen, 0, sizeof(seen));

	/* Scale hardware coordinates into 960x544 display space */
	float spanX = (float)(mPanelInfo[port].maxDispX - mPanelInfo[port].minDispX);
	float spanY = (float)(mPanelInfo[port].maxDispY - mPanelInfo[port].minDispY);
	if (spanX < 1.0f) spanX = 1919.0f;
	if (spanY < 1.0f) spanY = 1087.0f;

	uint32_t nRep = raw.reportNum < kMaxPoints ? raw.reportNum : kMaxPoints;
	for (uint32_t r = 0U; r < nRep; ++r) {
		const WpTouchReport &rep = raw.report[r];
		float sx = ((float)(rep.x - mPanelInfo[port].minDispX) / spanX) * 960.0f;
		float sy = ((float)(rep.y - mPanelInfo[port].minDispY) / spanY) * 544.0f;

		int slot = -1;
		for (uint32_t i = 0U; i < kMaxPoints; ++i) {
			if (mPoints[port][i].active && mPoints[port][i].id == rep.id) {
				slot = (int)i;
				break;
			}
		}
		if (slot < 0) {
			for (uint32_t i = 0U; i < kMaxPoints; ++i) {
				if (!mPoints[port][i].active && !seen[i]) {
					slot = (int)i;
					break;
				}
			}
		}
		if (slot < 0)
			continue;

		TouchPoint &pt = mPoints[port][slot];
		seen[slot] = true;
		if (!pt.active) {
			pt.active = true;
			pt.pressed = true;
			pt.released = false;
			pt.id = rep.id;
			pt.startX = sx;
			pt.startY = sy;
			pt.prevX = sx;
			pt.prevY = sy;
			pt.x = sx;
			pt.y = sy;
			pt.deltaX = 0.0f;
			pt.deltaY = 0.0f;
			pt.holdFrames = 1U;
		} else {
			pt.pressed = false;
			pt.released = false;
			pt.prevX = pt.x;
			pt.prevY = pt.y;
			pt.x = sx;
			pt.y = sy;
			pt.deltaX = sx - pt.prevX;
			pt.deltaY = sy - pt.prevY;
			pt.holdFrames++;
		}
		pt.force = rep.force;
	}

	for (uint32_t i = 0U; i < kMaxPoints; ++i) {
		TouchPoint &pt = mPoints[port][i];
		if (!seen[i]) {
			if (pt.active) {
				pt.active = false;
				pt.pressed = false;
				pt.released = true;
			} else {
				pt.released = false;
			}
		}
	}
}

void TouchSys::update()
{
	if (!mInitialized)
		return;
	updatePort(WP_TOUCH_PORT_FRONT);
	updatePort(WP_TOUCH_PORT_BACK);

	mPrevCtrl = mCtrl;
	sceCtrlReadBufferPositive(0, &mCtrl, 1);

	if (mMotionEnabled)
		sceMotionGetState(&mMotion);
}

uint32_t TouchSys::activeCount(uint32_t port) const
{
	if (port >= 2U) return 0U;
	uint32_t count = 0U;
	for (uint32_t i = 0U; i < kMaxPoints; ++i) {
		if (mPoints[port][i].active)
			count++;
	}
	return count;
}

const TouchPoint *TouchSys::point(uint32_t port, uint32_t index) const
{
	if (port >= 2U || index >= kMaxPoints)
		return NULL;
	return &mPoints[port][index];
}

bool TouchSys::isTapped(uint32_t port, float *outX, float *outY) const
{
	if (port >= 2U)
		return false;
	for (uint32_t i = 0U; i < kMaxPoints; ++i) {
		const TouchPoint &pt = mPoints[port][i];
		if (pt.released && pt.holdFrames <= 20U) {
			float dx = pt.x - pt.startX;
			float dy = pt.y - pt.startY;
			if (dx * dx + dy * dy <= 36.0f * 36.0f) {
				if (outX) *outX = pt.x;
				if (outY) *outY = pt.y;
				return true;
			}
		}
	}
	return false;
}

bool TouchSys::isFlicked(uint32_t port, float *outDx, float *outDy) const
{
	if (port >= 2U)
		return false;
	for (uint32_t i = 0U; i < kMaxPoints; ++i) {
		const TouchPoint &pt = mPoints[port][i];
		if (pt.released && pt.holdFrames <= 24U) {
			float dx = pt.x - pt.startX;
			float dy = pt.y - pt.startY;
			if (dx * dx + dy * dy >= 60.0f * 60.0f) {
				if (outDx) *outDx = dx;
				if (outDy) *outDy = dy;
				return true;
			}
		}
	}
	return false;
}

void TouchSys::resetMotion()
{
	if (mMotionEnabled)
		sceMotionReset();
}

TouchSys &getTouchSys()
{
	return sTouchSys;
}

} /* namespace wp */
