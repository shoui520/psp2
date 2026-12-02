/*
 * Welcome Park skeletal motion controller (wp/prog/app/motctrl/src/motctrl.cpp).
 */
#include "motctrl.h"
#include "file_sys.h"

#include <cstring>

namespace wp {

CMotCtrl::CMotCtrl()
	: mClipCount(0U), mCurClip(-1), mPrevClip(-1),
	  mCurTime(0.0f), mBlendRate(1.0f), mBlendSpeed(0.0f), mInitialized(false)
{
	std::memset(mClips, 0, sizeof(mClips));
}

CMotCtrl::~CMotCtrl()
{
	finalize();
}

bool CMotCtrl::init(const char *skelPath)
{
	finalize();
	if (skelPath) {
		FileBuffer buf;
		getFileSys().loadFile(skelPath, buf);
	}
	mInitialized = true;
	return true;
}

void CMotCtrl::finalize()
{
	mClipCount = 0U;
	mCurClip = -1;
	mPrevClip = -1;
	mCurTime = 0.0f;
	mBlendRate = 1.0f;
	mBlendSpeed = 0.0f;
	mInitialized = false;
}

int32_t CMotCtrl::registerClip(const char *name, float duration, bool looping)
{
	if (!name || mClipCount >= kMaxClips)
		return -1;
	MotionClip &c = mClips[mClipCount];
	std::memset(&c, 0, sizeof(c));
	std::strncpy(c.name, name, sizeof(c.name) - 1U);
	c.duration = duration > 0.01f ? duration : 1.0f;
	c.looping = looping;
	c.loaded = true;
	return (int32_t)(mClipCount++);
}

bool CMotCtrl::playById(int32_t clipId, float blendTime)
{
	if (clipId < 0 || (uint32_t)clipId >= mClipCount)
		return false;
	mPrevClip = mCurClip;
	mCurClip = clipId;
	mCurTime = 0.0f;
	if (blendTime > 0.001f && mPrevClip >= 0) {
		mBlendRate = 0.0f;
		mBlendSpeed = 1.0f / blendTime;
	} else {
		mBlendRate = 1.0f;
		mBlendSpeed = 0.0f;
	}
	return true;
}

bool CMotCtrl::playByName(const char *name, float blendTime)
{
	if (!name)
		return false;
	for (uint32_t i = 0U; i < mClipCount; ++i) {
		if (std::strcmp(mClips[i].name, name) == 0)
			return playById((int32_t)i, blendTime);
	}
	return false;
}

void CMotCtrl::update(float dtSec)
{
	if (!mInitialized || mCurClip < 0 || (uint32_t)mCurClip >= mClipCount)
		return;
	const MotionClip &clip = mClips[mCurClip];
	mCurTime += dtSec;
	if (clip.looping) {
		while (mCurTime >= clip.duration)
			mCurTime -= clip.duration;
	} else if (mCurTime > clip.duration) {
		mCurTime = clip.duration;
	}
	if (mBlendRate < 1.0f && mBlendSpeed > 0.0f) {
		mBlendRate += mBlendSpeed * dtSec;
		if (mBlendRate > 1.0f)
			mBlendRate = 1.0f;
	}
}

bool CMotCtrl::isFinished() const
{
	if (mCurClip < 0 || (uint32_t)mCurClip >= mClipCount)
		return true;
	const MotionClip &clip = mClips[mCurClip];
	return !clip.looping && mCurTime >= clip.duration;
}

} /* namespace wp */
