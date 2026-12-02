/*
 * Welcome Park Top Menu Pictoman troupe (wp/prog/app/topmenuseq/src/pict.cpp).
 */
#include "topmenu2_seq.h"
#include "snd_sys.h"

#include <cmath>

namespace wp {

PictTroupe::PictTroupe()
{
	for (uint32_t i = 0U; i < kPictCount; ++i)
		mBaseAngles[i] = (float)i * (6.2831853f / (float)kPictCount);
}

PictTroupe::~PictTroupe()
{
	finalize();
}

void PictTroupe::initialize()
{
	static const uint32_t kColors[kPictCount] = {
		0xFF60E0FFU, 0xFF60FF80U, 0xFFFFB040U,
		0xFFFF60C0U, 0xFF80D0FFU, 0xFFA0FF60U
	};
	for (uint32_t i = 0U; i < kPictCount; ++i)
		mPicts[i].initialize("top_pict", 480.0f, 290.0f, kColors[i]);
}

void PictTroupe::finalize()
{
	for (uint32_t i = 0U; i < kPictCount; ++i)
		mPicts[i].finalize();
}

void PictTroupe::update(float dtSec, float globeAngle)
{
	for (uint32_t i = 0U; i < kPictCount; ++i) {
		float ang = mBaseAngles[i] + globeAngle;
		float px = 480.0f + std::cos(ang) * 140.0f;
		float py = 290.0f + std::sin(ang) * 82.0f;
		mPicts[i].setPosition(px, py);
		mPicts[i].update(dtSec);
	}
}

void PictTroupe::handleTouch(float tapX, float tapY)
{
	for (uint32_t i = 0U; i < kPictCount; ++i) {
		if (mPicts[i].hitTest(tapX, tapY, 38.0f)) {
			mPicts[i].triggerWave();
			getSndSys().playSe(0U);
		}
	}
}

void PictTroupe::draw(RenderSystem &render) const
{
	for (uint32_t i = 0U; i < kPictCount; ++i)
		mPicts[i].draw(render);
}

} /* namespace wp */
