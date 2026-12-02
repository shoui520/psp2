/*
 * Welcome Park Skate Loop / Bound Ball motion-tilt survival minigame
 * (wp/prog/app/survival/src/survival_seq.cpp).
 */
#include "survival_seq.h"
#include "menu.h"
#include "snd_sys.h"
#include "trophy.h"
#include "cdialog.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace wp {

SurvivalSeq::SurvivalSeq()
	: mGroundY(440.0f), mPlayerX(480.0f), mPlayerY(440.0f), mPlayerVy(0.0f),
	  mOnGround(true), mScore(0U), mLives(3), mLevel(1),
	  mSpawnTimer(0.0f), mElapsedSec(0.0f), mGameOver(false), mNewRecord(false), mActive(false)
{
	std::memset(mEntities, 0, sizeof(mEntities));
}

SurvivalSeq::~SurvivalSeq()
{
	leave();
}

bool SurvivalSeq::enter()
{
	std::memset(mEntities, 0, sizeof(mEntities));
	sceMt19937Init(&mRng, (uint32_t)sceKernelGetProcessTimeWide());
	getTouchSys().resetMotion();

	mPlayerX = 480.0f;
	mPlayerY = mGroundY;
	mPlayerVy = 0.0f;
	mOnGround = true;
	mScore = 0U;
	mLives = 3;
	mLevel = 1;
	mSpawnTimer = 0.8f;
	mElapsedSec = 0.0f;
	mGameOver = false;
	mNewRecord = false;
	mActive = true;

	mPlayer.initialize("bb_skater", mPlayerX, mPlayerY, 0xFF40E0FFU);
	getSndSys().loadBank(SND_BANK_BGM, "sound/BGM_InGame2.sxd");
	getSndSys().playBgm(SND_BANK_BGM, 0U, 0.7f);
	return true;
}

void SurvivalSeq::leave()
{
	mPlayer.finalize();
	mActive = false;
	getSndSys().stopBgm();
}

void SurvivalSeq::spawnEntity()
{
	for (uint32_t i = 0U; i < kMaxEntities; ++i) {
		if (!mEntities[i].active) {
			RollingHazard &e = mEntities[i];
			uint32_t r = sceMt19937UInt(&mRng);
			bool fromLeft = (r & 1U) != 0U;
			e.active = true;
			e.x = fromLeft ? -30.0f : 990.0f;
			uint32_t kindRoll = (r >> 1) % 10U;
			if (kindRoll < 6U) {
				e.kind = 0; /* Bouncing hazard ball */
				e.radius = 22.0f + (float)(r % 10U);
				e.y = mGroundY - e.radius;
				e.vx = (fromLeft ? 1.0f : -1.0f) * (170.0f + (float)mLevel * 35.0f);
				e.vy = -180.0f - (float)(r % 140U);
			} else if (kindRoll < 9U) {
				e.kind = 1; /* Silver star */
				e.radius = 18.0f;
				e.y = 260.0f + (float)(r % 140U);
				e.vx = (fromLeft ? 1.0f : -1.0f) * 140.0f;
				e.vy = 0.0f;
			} else {
				e.kind = 2; /* Gold star */
				e.radius = 20.0f;
				e.y = 210.0f + (float)(r % 120U);
				e.vx = (fromLeft ? 1.0f : -1.0f) * 180.0f;
				e.vy = 0.0f;
			}
			return;
		}
	}
}

void SurvivalSeq::finishRun()
{
	mGameOver = true;
	WpSaveData &save = getCommonDialogMgr().saveData();
	if (mScore > save.skateLoopBestScore) {
		save.skateLoopBestScore = mScore;
		mNewRecord = true;
		getCommonDialogMgr().saveSaveDataAsync();
	}
	if (mScore >= 500U)
		getTrophySys().unlockTrophy(WP_TROPHY_SKATE_LOOP_500);
	if (mScore >= 1000U)
		getTrophySys().unlockTrophy(WP_TROPHY_SKATE_LOOP_1000);
}

bool SurvivalSeq::update(float dtSec)
{
	if (!mActive)
		return false;

	TouchSys &input = getTouchSys();
	float tapX = 0.0f, tapY = 0.0f;
	bool tapped = input.isTapped(WP_TOUCH_PORT_FRONT, &tapX, &tapY);

	if (tapped && getMenuSys().hitButton(tapX, tapY, 12.0f, 6.0f, 110.0f, 36.0f))
		return false;
	if (input.ctrlPressed() & 0x00002000U)
		return false;

	if (mGameOver) {
		if (tapped) {
			if (getMenuSys().hitButton(tapX, tapY, 240.0f, 355.0f, 200.0f, 50.0f)) {
				enter();
				return true;
			}
			if (getMenuSys().hitButton(tapX, tapY, 500.0f, 355.0f, 200.0f, 50.0f))
				return false;
		}
		return true;
	}

	mElapsedSec += dtSec;
	mScore += (uint32_t)(dtSec * 25.0f);
	int newLevel = 1 + (int)(mScore / 250U);
	if (newLevel > mLevel) {
		mLevel = newLevel;
		getSndSys().playSe(3U);
	}

	/* Tilt steering from SceMotion acceleration + analog/dpad fallback */
	float steer = input.motionState().acceleration.x * 580.0f;
	uint32_t btns = input.ctrlData().buttons;
	if (btns & 0x00000080U) steer -= 320.0f; /* LEFT */
	if (btns & 0x00000020U) steer += 320.0f; /* RIGHT */
	mPlayerX += steer * dtSec;
	if (mPlayerX < 60.0f) mPlayerX = 60.0f;
	if (mPlayerX > 900.0f) mPlayerX = 900.0f;

	/* Jump on tap or cross button */
	if (mOnGround && (tapped || (input.ctrlPressed() & 0x00004000U))) {
		mPlayerVy = -460.0f;
		mOnGround = false;
		mPlayer.triggerJump(460.0f);
		getSndSys().playSe(0U);
	}

	mPlayerVy += 1100.0f * dtSec;
	mPlayerY += mPlayerVy * dtSec;
	if (mPlayerY >= mGroundY) {
		mPlayerY = mGroundY;
		mPlayerVy = 0.0f;
		mOnGround = true;
	}
	mPlayer.setPosition(mPlayerX, mPlayerY - 26.0f);
	mPlayer.update(dtSec);

	mSpawnTimer -= dtSec;
	if (mSpawnTimer <= 0.0f) {
		spawnEntity();
		mSpawnTimer = 1.1f - (float)mLevel * 0.08f;
		if (mSpawnTimer < 0.35f) mSpawnTimer = 0.35f;
	}

	for (uint32_t i = 0U; i < kMaxEntities; ++i) {
		RollingHazard &e = mEntities[i];
		if (!e.active)
			continue;
		e.x += e.vx * dtSec;
		if (e.kind == 0) {
			e.vy += 680.0f * dtSec;
			e.y += e.vy * dtSec;
			if (e.y + e.radius >= mGroundY) {
				e.y = mGroundY - e.radius;
				e.vy = -std::fabs(e.vy) * 0.85f;
				if (e.vy > -180.0f) e.vy = -240.0f;
				getSndSys().playSe(1U, 0.5f);
			}
		}
		if (e.x < -80.0f || e.x > 1040.0f) {
			e.active = false;
			continue;
		}
		float dx = e.x - mPlayerX;
		float dy = e.y - (mPlayerY - 26.0f);
		float hitR = e.radius + 20.0f;
		if (dx * dx + dy * dy <= hitR * hitR) {
			e.active = false;
			if (e.kind == 0) {
				mLives--;
				getSndSys().playSe(2U);
				if (mLives <= 0) {
					finishRun();
					return true;
				}
			} else if (e.kind == 1) {
				mScore += 50U;
				getSndSys().playSe(4U);
			} else {
				mScore += 150U;
				getSndSys().playSe(5U);
			}
		}
	}

	return true;
}

void SurvivalSeq::render(RenderSystem &render)
{
	char hud[64];
	std::snprintf(hud, sizeof(hud), "SCORE %u  LV %d  HP %d", mScore, mLevel, mLives);
	getMenuSys().drawHeaderBar(render, "SKATE LOOP", hud);

	/* Track surface */
	render.drawRect2D(0.0f, mGroundY, 960.0f, 104.0f, 0xFF284858U);
	render.drawRect2D(0.0f, mGroundY, 960.0f, 4.0f, 0xFF80F0FFU);

	mPlayer.draw(render);

	for (uint32_t i = 0U; i < kMaxEntities; ++i) {
		const RollingHazard &e = mEntities[i];
		if (!e.active)
			continue;
		uint32_t col = (e.kind == 0) ? 0xFF4040FFU : (e.kind == 1 ? 0xFFE0E0E0U : 0xFF30D8FFU);
		render.drawCircle2D(e.x, e.y, e.radius, col);
	}

	if (mGameOver) {
		char val[64];
		std::snprintf(val, sizeof(val), "%u PTS", mScore);
		getMenuSys().drawResultCard(render, "GAME OVER", "FINAL SCORE", val, mNewRecord);
	}
}

} /* namespace wp */
