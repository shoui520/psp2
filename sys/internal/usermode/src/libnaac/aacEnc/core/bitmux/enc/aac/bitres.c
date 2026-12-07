/* bit reservoir control (0x8100f36c..0x8100f728; Sony file not named by any string) */
#include "naac_front.h"


void __f98AdjustPeMinMax(SceInt32 *peMin, SceInt32 *peMax, SceInt32 maxBitresBits, float pe, float factor)
{
	const float halfRange = (*peMax - *peMin) * 0.5f;
	float center = *peMin + halfRange;
	float range = 1.0f;
	float diff, step;
	SceInt32 rangeHigh, rangeLow;

	if (halfRange != 0.0f)
		range = halfRange;
	diff = pe - center;
	step = diff / range * 0.03f;
	if (step > 0.03f)
		step = 0.07f;
	else if (step < -0.02f)
		step = 0.02f;
	else
		step = step + 0.04f;
	step *= factor;
	rangeHigh = maxBitresBits * 0.05f;
	rangeLow = maxBitresBits * 0.01f;
	center += diff * step;
	range += (__builtin_fabsf(diff) - range) * step;
	range = NAAC_MIN(range, rangeHigh);
	range = NAAC_MAX(range, rangeLow);
	if (range > center * 0.8f)
		range = center * 0.8f;
	*peMin = center - range + 0.5f;
	*peMax = range + center + 0.5f;
}

static float bitSave(float fillLevel, const BresParam *param)
{
	fillLevel = NAAC_MAX(param->clipSaveLow, fillLevel);
	fillLevel = NAAC_MIN(param->clipSaveHigh, fillLevel);
	return param->maxBitSave - (param->maxBitSave - param->minBitSave) /
					   (param->clipSaveHigh - param->clipSaveLow) * (fillLevel - param->clipSaveLow);
}

static float bitSpend(float fillLevel, const BresParam *param)
{
	fillLevel = NAAC_MAX(param->clipSpendLow, fillLevel);
	fillLevel = NAAC_MIN(param->clipSpendHigh, fillLevel);
	return param->minBitSpend + (param->maxBitSpend - param->minBitSpend) /
					    (param->clipSpendHigh - param->clipSpendLow) * (fillLevel - param->clipSpendLow);
}

static inline float bitresFactor(SceInt32 bitresBits, SceInt32 maxBitresBits, const ThrParam *state, float pe)
{
	float pex, fillLevel, save, spend;

	pex = NAAC_MAX(pe, (float)state->peMin);
	pex = NAAC_MIN(pex, (float)state->peMax);
	if (maxBitresBits == 0 || state->peMin == state->peMax)
		return 0.0f;
	fillLevel = (float)bitresBits / (float)maxBitresBits;
	save = bitSave(fillLevel, &state->bresParam);
	spend = bitSpend(fillLevel, &state->bresParam);
	return (spend + save) / (state->peMax - state->peMin) * (pex - state->peMin) - save;
}

float __f98CalcBitresFactor(SceInt32 bitresBits, SceInt32 maxBitresBits, ThrParam *longState,
			    ThrParam *shortState, SceInt32 windowSequence, SceInt32 adjust, float pe)
{
	float factor = 0.0f;

	switch (windowSequence) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		factor = bitresFactor(bitresBits, maxBitresBits, longState, pe);
		if (adjust) {
			__f98AdjustPeMinMax(&longState->peMin, &longState->peMax, maxBitresBits, pe, 1.0f);
			__f98AdjustPeMinMax(&shortState->peMin, &shortState->peMax, maxBitresBits, pe, 0.8f);
		}
		break;
	case BLOCK_SHORT:
		factor = bitresFactor(bitresBits, maxBitresBits, shortState, pe);
		if (adjust) {
			__f98AdjustPeMinMax(&shortState->peMin, &shortState->peMax, maxBitresBits, pe, 1.0f);
			__f98AdjustPeMinMax(&longState->peMin, &longState->peMax, maxBitresBits, pe, 0.6f);
		}
		break;
	}
	return factor + 1.0f;
}
