/*
 * Welcome Park Quick Touch / Digit Chase ring & target manager
 * (wp/prog/app/firsttouch/src/btouch_ring.cpp).
 */
#include "firsttouch_seq.h"
#include "menu.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace wp {

BTouchRingMgr::BTouchRingMgr()
	: mCount(0U)
{
	std::memset(mRings, 0, sizeof(mRings));
}

void BTouchRingMgr::reset()
{
	std::memset(mRings, 0, sizeof(mRings));
	mCount = 0U;
}

void BTouchRingMgr::spawnNumberedSet(uint32_t count, WpMt19937Context &rng)
{
	reset();
	if (count > kMaxRings) count = kMaxRings;
	/* Place numbered targets on a jittered grid so targets never overlap */
	uint32_t cols = 5U;
	uint32_t rows = (count + cols - 1U) / cols;
	float cellW = 800.0f / (float)cols;
	float cellH = 400.0f / (float)(rows ? rows : 1U);

	uint32_t order[kMaxRings];
	for (uint32_t i = 0U; i < count; ++i)
		order[i] = i;
	for (uint32_t i = count - 1U; i > 0U; --i) {
		uint32_t j = sceMt19937UInt(&rng) % (i + 1U);
		uint32_t tmp = order[i];
		order[i] = order[j];
		order[j] = tmp;
	}

	for (uint32_t i = 0U; i < count; ++i) {
		uint32_t slot = order[i];
		uint32_t col = slot % cols;
		uint32_t row = slot / cols;
		float jitterX = (float)(sceMt19937UInt(&rng) % 40U) - 20.0f;
		float jitterY = (float)(sceMt19937UInt(&rng) % 24U) - 12.0f;
		BTouchRing &r = mRings[i];
		r.x = 80.0f + ((float)col + 0.5f) * cellW + jitterX;
		r.y = 85.0f + ((float)row + 0.5f) * cellH + jitterY;
		r.radius = 36.0f;
		r.pulsePhase = (float)i * 0.4f;
		r.number = (int)(i + 1U);
		r.rearRequired = false;
		r.cleared = false;
		r.active = true;
	}
	mCount = count;
}

void BTouchRingMgr::spawnFlickCards(uint32_t count, WpMt19937Context &rng)
{
	reset();
	if (count > 8U) count = 8U;
	for (uint32_t i = 0U; i < count; ++i) {
		BTouchRing &r = mRings[i];
		r.x = 180.0f + (float)(i % 4U) * 195.0f;
		r.y = 175.0f + (float)(i / 4U) * 190.0f;
		r.radius = 52.0f;
		r.pulsePhase = (float)(sceMt19937UInt(&rng) % 100U) * 0.06f;
		r.number = (int)(i + 1U);
		r.rearRequired = false;
		r.cleared = false;
		r.active = true;
	}
	mCount = count;
}

void BTouchRingMgr::spawnRearTouchPairs(uint32_t count, WpMt19937Context &rng)
{
	reset();
	if (count > 6U) count = 6U;
	for (uint32_t i = 0U; i < count; ++i) {
		BTouchRing &r = mRings[i];
		r.x = 220.0f + (float)(sceMt19937UInt(&rng) % 520U);
		r.y = 140.0f + (float)(sceMt19937UInt(&rng) % 280U);
		r.radius = 48.0f;
		r.pulsePhase = (float)i * 0.7f;
		r.number = (int)(i + 1U);
		r.rearRequired = true;
		r.cleared = false;
		r.active = true;
	}
	mCount = count;
}

void BTouchRingMgr::update(float dtSec)
{
	for (uint32_t i = 0U; i < mCount; ++i) {
		if (mRings[i].active && !mRings[i].cleared)
			mRings[i].pulsePhase += dtSec * 5.0f;
	}
}

void BTouchRingMgr::draw(RenderSystem &render, int nextExpected) const
{
	for (uint32_t i = 0U; i < mCount; ++i) {
		const BTouchRing &r = mRings[i];
		if (!r.active || r.cleared)
			continue;
		float pulse = std::sin(r.pulsePhase) * 3.0f;
		uint32_t outerCol = r.rearRequired ? 0xFF9040FFU : (r.number == nextExpected ? 0xFF30E050U : 0xFFE09030U);
		uint32_t innerCol = r.rearRequired ? 0xFF5020A0U : (r.number == nextExpected ? 0xFF188030U : 0xFF305080U);
		render.drawCircle2D(r.x, r.y, r.radius + pulse, outerCol);
		render.drawCircle2D(r.x, r.y, r.radius - 6.0f, innerCol);
		char numTxt[16];
		std::snprintf(numTxt, sizeof(numTxt), "%d", r.number);
		float tx = r.x - (float)std::strlen(numTxt) * 7.5f;
		getMenuSys().drawText(render, tx, r.y - 9.0f, 2.5f, 0xFFFFFFFFU, numTxt);
	}
}

} /* namespace wp */
