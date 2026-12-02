#ifndef WP_PROG_APP_SURVIVAL_SEQ_H
#define WP_PROG_APP_SURVIVAL_SEQ_H

#include "graphics_sys.h"
#include "touch_sys.h"
#include "chara.h"
#include "wp_mt19937.h"
#include <stdint.h>

namespace wp {

struct RollingHazard {
	float x;
	float y;
	float vx;
	float vy;
	float radius;
	int kind; /* 0=ball hazard, 1=silver star (+50), 2=gold star (+150) */
	bool active;
};

class SurvivalSeq {
public:
	static const uint32_t kMaxEntities = 24U;

	SurvivalSeq();
	~SurvivalSeq();

	bool enter();
	void leave();
	bool update(float dtSec);
	void render(RenderSystem &render);

private:
	void spawnEntity();
	void finishRun();

	Chara mPlayer;
	RollingHazard mEntities[kMaxEntities];
	WpMt19937Context mRng;
	float mGroundY;
	float mPlayerX;
	float mPlayerY;
	float mPlayerVy;
	bool mOnGround;
	uint32_t mScore;
	int mLives;
	int mLevel;
	float mSpawnTimer;
	float mElapsedSec;
	bool mGameOver;
	bool mNewRecord;
	bool mActive;
};

} /* namespace wp */

#endif
