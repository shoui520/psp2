#ifndef WP_PROG_APP_FIRSTTOUCH_SEQ_H
#define WP_PROG_APP_FIRSTTOUCH_SEQ_H

#include "graphics_sys.h"
#include "touch_sys.h"
#include "wp_mt19937.h"
#include <stdint.h>

namespace wp {

struct BTouchRing {
	float x;
	float y;
	float radius;
	float pulsePhase;
	int number;
	bool rearRequired;
	bool cleared;
	bool active;
};

class BTouchRingMgr {
public:
	static const uint32_t kMaxRings = 24U;

	BTouchRingMgr();
	void reset();
	void spawnNumberedSet(uint32_t count, WpMt19937Context &rng);
	void spawnFlickCards(uint32_t count, WpMt19937Context &rng);
	void spawnRearTouchPairs(uint32_t count, WpMt19937Context &rng);
	void update(float dtSec);
	void draw(RenderSystem &render, int nextExpected) const;

	BTouchRing *rings() { return mRings; }
	uint32_t count() const { return mCount; }

private:
	BTouchRing mRings[kMaxRings];
	uint32_t mCount;
};

class FirstTouchSeq {
public:
	enum Phase {
		PHASE_TAP = 0,
		PHASE_FLICK = 1,
		PHASE_BACK_TOUCH = 2,
		PHASE_RESULT = 3
	};

	FirstTouchSeq();
	~FirstTouchSeq();

	bool enter();
	void leave();
	bool update(float dtSec);
	void render(RenderSystem &render);

private:
	void startPhase(Phase ph);
	void finishAll();

	Phase mPhase;
	BTouchRingMgr mRings;
	WpMt19937Context mRng;
	int mNextNumber;
	float mElapsedSec;
	float mPhaseBannerTimer;
	bool mNewRecord;
	bool mActive;
};

} /* namespace wp */

#endif
