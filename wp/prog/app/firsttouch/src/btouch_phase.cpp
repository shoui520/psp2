/*
 * Welcome Park Quick Touch / Digit Chase minigame sequence
 * (wp/prog/app/firsttouch/src/btouch_phase.cpp).
 */
#include "firsttouch_seq.h"
#include "menu.h"
#include "snd_sys.h"
#include "trophy.h"
#include "cdialog.h"

#include <cstdio>

namespace wp {

FirstTouchSeq::FirstTouchSeq()
	: mPhase(PHASE_TAP), mNextNumber(1), mElapsedSec(0.0f),
	  mPhaseBannerTimer(0.0f), mNewRecord(false), mActive(false)
{
}

FirstTouchSeq::~FirstTouchSeq()
{
	leave();
}

bool FirstTouchSeq::enter()
{
	sceMt19937Init(&mRng, (uint32_t)sceKernelGetProcessTimeWide());
	mElapsedSec = 0.0f;
	mNewRecord = false;
	mActive = true;
	getSndSys().loadBank(SND_BANK_BGM, "sound/BGM_InGame1.sxd");
	getSndSys().playBgm(SND_BANK_BGM, 0U, 0.7f);
	startPhase(PHASE_TAP);
	return true;
}

void FirstTouchSeq::leave()
{
	mActive = false;
	getSndSys().stopBgm();
}

void FirstTouchSeq::startPhase(Phase ph)
{
	mPhase = ph;
	mNextNumber = 1;
	mPhaseBannerTimer = 1.6f;
	if (ph == PHASE_TAP)
		mRings.spawnNumberedSet(20U, mRng);
	else if (ph == PHASE_FLICK)
		mRings.spawnFlickCards(6U, mRng);
	else if (ph == PHASE_BACK_TOUCH)
		mRings.spawnRearTouchPairs(4U, mRng);
}

void FirstTouchSeq::finishAll()
{
	mPhase = PHASE_RESULT;
	uint32_t clearMs = (uint32_t)(mElapsedSec * 1000.0f);
	WpSaveData &save = getCommonDialogMgr().saveData();
	if (save.quickTouchBestMs[0] == 0U || clearMs < save.quickTouchBestMs[0]) {
		save.quickTouchBestMs[0] = clearMs;
		mNewRecord = true;
		getCommonDialogMgr().saveSaveDataAsync();
	}
	getTrophySys().unlockTrophy(WP_TROPHY_QUICK_TOUCH_STAGE_3);
	if (mElapsedSec <= 60.0f)
		getTrophySys().unlockTrophy(WP_TROPHY_DIGIT_CHASER);
}

bool FirstTouchSeq::update(float dtSec)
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

	if (mPhase == PHASE_RESULT) {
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
	if (mPhaseBannerTimer > 0.0f)
		mPhaseBannerTimer -= dtSec;
	mRings.update(dtSec);

	BTouchRing *rings = mRings.rings();
	uint32_t cnt = mRings.count();

	if (mPhase == PHASE_TAP) {
		if (tapped) {
			for (uint32_t i = 0U; i < cnt; ++i) {
				if (!rings[i].cleared && rings[i].number == mNextNumber) {
					float dx = tapX - rings[i].x;
					float dy = tapY - rings[i].y;
					if (dx * dx + dy * dy <= (rings[i].radius + 14.0f) * (rings[i].radius + 14.0f)) {
						rings[i].cleared = true;
						mNextNumber++;
						getSndSys().playSe(0U);
						break;
					}
				}
			}
			if ((uint32_t)(mNextNumber - 1) >= cnt) {
				getTrophySys().unlockTrophy(WP_TROPHY_QUICK_TOUCH_STAGE_1);
				startPhase(PHASE_FLICK);
			}
		}
	} else if (mPhase == PHASE_FLICK) {
		float fdx = 0.0f, fdy = 0.0f;
		if (input.isFlicked(WP_TOUCH_PORT_FRONT, &fdx, &fdy)) {
			for (uint32_t i = 0U; i < cnt; ++i) {
				if (!rings[i].cleared) {
					rings[i].cleared = true;
					mNextNumber++;
					getSndSys().playSe(1U);
					break;
				}
			}
			bool allDone = true;
			for (uint32_t i = 0U; i < cnt; ++i) {
				if (!rings[i].cleared) { allDone = false; break; }
			}
			if (allDone) {
				getTrophySys().unlockTrophy(WP_TROPHY_QUICK_TOUCH_STAGE_2);
				startPhase(PHASE_BACK_TOUCH);
			}
		}
	} else if (mPhase == PHASE_BACK_TOUCH) {
		/* Match active rear touch against the next uncleared ring */
		for (uint32_t p = 0U; p < TouchSys::kMaxPoints; ++p) {
			const TouchPoint *bp = input.point(WP_TOUCH_PORT_BACK, p);
			if (!bp || !bp->active)
				continue;
			for (uint32_t i = 0U; i < cnt; ++i) {
				if (!rings[i].cleared) {
					float dx = bp->x - rings[i].x;
					float dy = bp->y - rings[i].y;
					if (dx * dx + dy * dy <= (rings[i].radius + 32.0f) * (rings[i].radius + 32.0f)) {
						rings[i].cleared = true;
						mNextNumber++;
						getSndSys().playSe(2U);
						break;
					}
				}
			}
		}
		bool allDone = true;
		for (uint32_t i = 0U; i < cnt; ++i) {
			if (!rings[i].cleared) { allDone = false; break; }
		}
		if (allDone)
			finishAll();
	}

	return true;
}

void FirstTouchSeq::render(RenderSystem &render)
{
	char info[64];
	std::snprintf(info, sizeof(info), "TIME %05.2fS", mElapsedSec);
	const char *phaseTitle = "QUICK TOUCH - TAP";
	if (mPhase == PHASE_FLICK) phaseTitle = "QUICK TOUCH - FLICK";
	else if (mPhase == PHASE_BACK_TOUCH) phaseTitle = "QUICK TOUCH - REAR TOUCH";
	else if (mPhase == PHASE_RESULT) phaseTitle = "QUICK TOUCH - RESULT";

	getMenuSys().drawHeaderBar(render, phaseTitle, info);

	if (mPhase == PHASE_RESULT) {
		char val[64];
		std::snprintf(val, sizeof(val), "%.2f SEC", mElapsedSec);
		getMenuSys().drawResultCard(render, "STAGE CLEAR!", "FASTEST TIME", val, mNewRecord);
		return;
	}

	mRings.draw(render, mNextNumber);
	if (mPhaseBannerTimer > 0.0f) {
		render.drawRect2D(220.0f, 230.0f, 520.0f, 70.0f, 0xCC182436U);
		getMenuSys().drawText(render, 270.0f, 252.0f, 3.0f, 0xFF60FFFFU, phaseTitle);
	}
}

} /* namespace wp */
