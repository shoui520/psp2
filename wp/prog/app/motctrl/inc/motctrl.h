#ifndef WP_PROG_APP_MOTCTRL_H
#define WP_PROG_APP_MOTCTRL_H

#include "wp_pk.h"
#include <stdint.h>

namespace wp {

struct MotionClip {
	char name[64];
	float duration;
	bool looping;
	bool loaded;
};

class CMotCtrl {
public:
	static const uint32_t kMaxClips = 32U;

	CMotCtrl();
	~CMotCtrl();

	bool init(const char *skelPath);
	void finalize();

	int32_t registerClip(const char *name, float duration, bool looping);
	bool playById(int32_t clipId, float blendTime = 0.2f);
	bool playByName(const char *name, float blendTime = 0.2f);
	void update(float dtSec);

	int32_t currentClipId() const { return mCurClip; }
	float currentTime() const { return mCurTime; }
	float blendRate() const { return mBlendRate; }
	bool isFinished() const;

private:
	MotionClip mClips[kMaxClips];
	uint32_t mClipCount;
	int32_t mCurClip;
	int32_t mPrevClip;
	float mCurTime;
	float mBlendRate;
	float mBlendSpeed;
	bool mInitialized;
};

} /* namespace wp */

#endif
