#include "naac_front.h"

_Static_assert(offsetof(PsyConfig, cb) == 1132, "longCb");
_Static_assert(offsetof(PsyConfig, cb.shortToLongCb) == 12264, "map");
_Static_assert(offsetof(PsyConfig, spread) == 12728, "longSpread");
_Static_assert(offsetof(PsyConfig, noMaxSfb) == 13728, "noMaxSfb");
_Static_assert(offsetof(PsyConfig, longMdct.bitReverse) == 27556, "long mdct");
_Static_assert(offsetof(PsyConfig, longMdct.postTwiddle) == 35744, "long post");
_Static_assert(offsetof(PsyConfig, shortMdct.bitReverse) == 37792, "short mdct");
_Static_assert(offsetof(PsyConfig, shortMdct.postTwiddle) == 38812, "short post");

const CbParam *__f98GetCbParam(const PsyConfig *config, SceInt32 blockType)
{
	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		return &config->cb.longCb;
	case BLOCK_SHORT:
		return &config->cb.shortCb;
	default:
		return NULL;
	}
}

CbParamSet *__f98GetCbParamSet(PsyConfig *config)
{
	return &config->cb;
}

PsyParam *__f98GetPsyBlockParam(PsyConfig *config)
{
	return &config->param[PSY_LONG];
}

SpreadInfo *__f98GetAdaptBlockParam(PsyConfig *config)
{
	return &config->spread[PSY_LONG];
}

SceInt32 __f98InitPsyConfiguration(void *psych, NaacWork *memory, PsyConfig *config, SceInt32 frameLength,
				   SceUInt32 bitRate, SceInt32 mode, float sampleRate, float reserved)
{
	SceInt32 blockLength = 2 * frameLength;
	SceInt32 err;

	config->noMaxSfb = 1;
	err = __f98CreatePsyParam(psych, &config->param[PSY_LONG], blockLength, frameLength, bitRate, mode, BLOCK_LONG,
				  config->noMaxSfb, sampleRate, reserved);
	if (err != 0)
		return err;
	err = __f98CreatePsyParam(psych, &config->param[PSY_SHORT], frameLength / 4, frameLength, bitRate, mode,
				  BLOCK_SHORT, config->noMaxSfb, sampleRate, reserved);
	if (err != 0)
		return err;
	err = __f98CreateCbParam(&config->cb.longCb, memory, 0, &config->param[PSY_LONG], config->noMaxSfb, 0);
	if (err != 0)
		return err;
	err = __f98CreateCbParam(&config->cb.shortCb, memory, 1, &config->param[PSY_SHORT], config->noMaxSfb, 0);
	if (err != 0)
		return err;
	__f98MapShortToLongCb(config->cb.shortCb.numCb, config->cb.shortCb.offset, config->cb.longCb.offset,
			      config->cb.shortToLongCb);
	__f98InitSpreadInfo(&config->spread[PSY_LONG], &config->param[PSY_LONG], &config->cb.longCb);
	__f98InitSpreadInfo(&config->spread[PSY_SHORT], &config->param[PSY_SHORT], &config->cb.shortCb);
	__f98InitWindowShape(WINDOW_SHAPE_SINE, blockLength, &config->windowShape[WINDOW_SHAPE_SINE]);
	__f98InitWindowShape(WINDOW_SHAPE_KBD, blockLength, &config->windowShape[WINDOW_SHAPE_KBD]);
	__f98InitWindowShape(WINDOW_SHAPE_SINE_SQUARED, blockLength, &config->windowShape[WINDOW_SHAPE_SINE_SQUARED]);
	__f98InitMdctTables(config->longMdct.bitReverse, config->longMdct.twiddle, config->longMdct.preTwiddle,
			    config->longMdct.postTwiddle, MDCT_LONG_LENGTH);
	__f98InitMdctTables(config->shortMdct.bitReverse, config->shortMdct.twiddle, config->shortMdct.preTwiddle,
			    config->shortMdct.postTwiddle, MDCT_SHORT_LENGTH);
	if (sampleRate > 24000.0f)
		config->rateClass = 0;
	else if (sampleRate > 12000.0f)
		config->rateClass = 1;
	else
		config->rateClass = 2;
	return err;
}

#define MDCT_PERMUTATION_SIZE	(2 * MDCT_LONG_LENGTH)

void __f98InitMdctTables(SceInt32 *bitReverse, float *twiddle, float *preTwiddle, float *postTwiddle, SceInt32 length)
{
	SceInt32 permutation[MDCT_PERMUTATION_SIZE];
	SceInt32 size = 2 * length;
	SceInt32 step;
	int i, k;

	permutation[size - 1] = size - 1;
	for (step = size; step != 1; step >>= 1) {
		for (i = 0; i < size; i += step) {
			SceInt32 j = i + step / 2 - 1;

			if (i & step)
				permutation[j] = size - permutation[j - step] - 2;
			else
				permutation[j] = (permutation[j + step / 2] - 1) / 2;
		}
	}

	for (k = 0; k < length / 2; k++) {
		float angle = (double)(2 * k + 1) * NAAC_PI * 0.25 / (double)length;

		twiddle[k] = -0.5 / naacTrigf(NAAC_TRIG_COS, angle);
		twiddle[length / 2 + k] = -0.5 / naacTrigf(NAAC_TRIG_SIN, angle);
	}

	for (k = 0; k < length - 1; k++) {
		float angle = (double)(permutation[2 * k + 1] + 1) * NAAC_PI * 0.25 / (double)length;

		if (k & 1) {
			preTwiddle[k >> 1] = 0.5 / naacTrigf(NAAC_TRIG_COS, angle);
		} else {
			postTwiddle[k >> 1] = 0.5 / naacTrigf(NAAC_TRIG_COS, angle);
			bitReverse[k >> 1] = permutation[2 * k] / 2;
		}
	}
}
