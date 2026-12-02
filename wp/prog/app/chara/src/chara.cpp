/*
 * Welcome Park Pictoman character controller (wp/prog/app/chara/src/chara.cpp).
 */
#include "chara.h"

#include <cmath>

namespace wp {

Chara::Chara()
	: mRenderHandle(-1), mX(480.0f), mY(272.0f), mVx(0.0f), mVy(0.0f),
	  mBobPhase(0.0f), mWaveTimer(0.0f), mColor(0xFF40D0FFU), mActive(false)
{
}

Chara::~Chara()
{
	finalize();
}

bool Chara::initialize(const char *name, float x, float y, uint32_t colorAbgr)
{
	finalize();
	mX = x;
	mY = y;
	mColor = colorAbgr;
	mMotCtrl.init("base.skelpsp2");
	mMotCtrl.registerClip("idle", 1.2f, true);
	mMotCtrl.registerClip("wave", 0.8f, false);
	mMotCtrl.registerClip("jump", 0.6f, false);
	mMotCtrl.playByName("idle", 0.0f);
	mRenderHandle = getRenderSystem().addInstance(name ? name : "pictoman", 0U);
	mActive = true;
	return true;
}

void Chara::finalize()
{
	if (mRenderHandle >= 0) {
		getRenderSystem().removeInstance(mRenderHandle);
		mRenderHandle = -1;
	}
	mMotCtrl.finalize();
	mActive = false;
}

void Chara::setPosition(float x, float y)
{
	mX = x;
	mY = y;
}

void Chara::setVelocity(float vx, float vy)
{
	mVx = vx;
	mVy = vy;
}

void Chara::triggerJump(float impulse)
{
	mVy = -impulse;
	mMotCtrl.playByName("jump", 0.1f);
}

void Chara::triggerWave()
{
	mWaveTimer = 1.0f;
	mMotCtrl.playByName("wave", 0.1f);
}

void Chara::update(float dtSec)
{
	if (!mActive)
		return;
	mBobPhase += dtSec * 4.5f;
	mX += mVx * dtSec;
	mY += mVy * dtSec;
	if (mWaveTimer > 0.0f) {
		mWaveTimer -= dtSec;
		if (mWaveTimer <= 0.0f)
			mMotCtrl.playByName("idle", 0.2f);
	}
	mMotCtrl.update(dtSec);
}

void Chara::draw(RenderSystem &render) const
{
	if (!mActive)
		return;
	float bob = std::sin(mBobPhase) * 3.0f;
	float cy = mY + bob;
	/* Pictoman silhouette: round head + rounded torso + animated arms */
	render.drawCircle2D(mX, cy - 22.0f, 11.0f, mColor);
	render.drawRect2D(mX - 10.0f, cy - 8.0f, 20.0f, 24.0f, mColor);
	float armLift = (mWaveTimer > 0.0f) ? (-12.0f + std::sin(mBobPhase * 4.0f) * 6.0f) : 4.0f;
	render.drawLine2D(mX - 10.0f, cy - 4.0f, mX - 22.0f, cy + armLift, mColor);
	render.drawLine2D(mX + 10.0f, cy - 4.0f, mX + 22.0f, cy + armLift, mColor);
	render.drawLine2D(mX - 5.0f, cy + 16.0f, mX - 9.0f, cy + 30.0f, mColor);
	render.drawLine2D(mX + 5.0f, cy + 16.0f, mX + 9.0f, cy + 30.0f, mColor);
}

bool Chara::hitTest(float px, float py, float radius) const
{
	float dx = px - mX;
	float dy = py - mY;
	return (dx * dx + dy * dy) <= (radius * radius);
}

} /* namespace wp */
