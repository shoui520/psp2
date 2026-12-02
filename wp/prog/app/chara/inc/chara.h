#ifndef WP_PROG_APP_CHARA_H
#define WP_PROG_APP_CHARA_H

#include "motctrl.h"
#include "graphics_sys.h"
#include <stdint.h>

namespace wp {

class Chara {
public:
	Chara();
	~Chara();

	bool initialize(const char *name, float x, float y, uint32_t colorAbgr);
	void finalize();

	void setPosition(float x, float y);
	void setVelocity(float vx, float vy);
	void triggerJump(float impulse);
	void triggerWave();
	void update(float dtSec);
	void draw(RenderSystem &render) const;

	float x() const { return mX; }
	float y() const { return mY; }
	bool hitTest(float px, float py, float radius = 34.0f) const;

private:
	CMotCtrl mMotCtrl;
	int32_t mRenderHandle;
	float mX;
	float mY;
	float mVx;
	float mVy;
	float mBobPhase;
	float mWaveTimer;
	uint32_t mColor;
	bool mActive;
};

} /* namespace wp */

#endif
