#ifndef WP_PROG_CONTROL_TOUCH_SYS_H
#define WP_PROG_CONTROL_TOUCH_SYS_H

#include "wp_sdk.h"
#include <stdint.h>

namespace wp {

struct TouchPoint {
	bool active;
	bool pressed;
	bool released;
	uint8_t id;
	uint8_t force;
	float x;
	float y;
	float prevX;
	float prevY;
	float deltaX;
	float deltaY;
	float startX;
	float startY;
	uint32_t holdFrames;
};

class TouchSys {
public:
	static const uint32_t kMaxPoints = 6U;
	static const uint32_t kHistorySize = 6U;

	TouchSys();
	~TouchSys();

	bool initialize();
	void finalize();
	void update();

	uint32_t activeCount(uint32_t port) const;
	const TouchPoint *point(uint32_t port, uint32_t index) const;
	bool isTapped(uint32_t port, float *outX, float *outY) const;
	bool isFlicked(uint32_t port, float *outDx, float *outDy) const;

	const WpCtrlData &ctrlData() const { return mCtrl; }
	uint32_t ctrlPressed() const { return mCtrl.buttons & ~mPrevCtrl.buttons; }
	const WpMotionState &motionState() const { return mMotion; }
	void resetMotion();

private:
	void updatePort(uint32_t port);

	WpTouchPanelInfo mPanelInfo[2];
	TouchPoint mPoints[2][kMaxPoints];
	WpTouchData mHistory[2][kHistorySize];
	uint32_t mHistoryHead[2];
	WpCtrlData mCtrl;
	WpCtrlData mPrevCtrl;
	WpMotionState mMotion;
	bool mMotionEnabled;
	bool mInitialized;
};

TouchSys &getTouchSys();

} /* namespace wp */

#endif
