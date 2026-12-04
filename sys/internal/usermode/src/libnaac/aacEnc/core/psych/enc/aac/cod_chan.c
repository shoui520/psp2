#include "../../../../../naac_internal.h"

int32_t __f98CreateCodChannel(NaacCodChannel *cod, const NaacPsyParam *param)
{
	if (cod == NULL || param == NULL)
		return NAAC_ERR_INVALID_PARAM;

	int32_t sfbCount = 0;
	int32_t cbCount = 0;
	if (GetPsyBlockParam(param, NAAC_LONG_WINDOW, &sfbCount) != NAAC_OK)
		return NAAC_ERR_INTERNAL;
	if (GetAdaptBlockParam(param, NAAC_LONG_WINDOW, &cbCount) != NAAC_OK)
		return NAAC_ERR_INTERNAL;

	sceClibMemset(cod, 0, sizeof(NaacCodChannel));
	cod->blockType = NAAC_LONG_WINDOW;
	cod->windowShape = NAAC_SHAPE_KBD;
	cod->numWindowGroups = 1;
	cod->windowGroupLength[0] = 1;
	cod->maxSfb = sfbCount;
	cod->globalGain = 128;
	return NAAC_OK;
}

void naacFillCodChannel(NaacCodChannel *cod, const NaacPsyChannel *psy, const NaacPsyParam *param)
{
	if (cod == NULL || psy == NULL || param == NULL)
		return;

	cod->blockType = psy->switchCtrl.currentWindow;
	cod->windowShape = psy->switchCtrl.windowShape;
	cod->numWindowGroups = 1;
	cod->windowGroupLength[0] = 1;

	int32_t sfbCount = 0;
	if (GetPsyBlockParam(param, cod->blockType, &sfbCount) != NAAC_OK)
		sfbCount = (cod->blockType == NAAC_SHORT_WINDOW) ? param->numSfbShort : param->numSfbLong;
	cod->maxSfb = sfbCount;

	sceClibMemcpy_safe(cod->spectrum, psy->mdctSpectrum, sizeof(cod->spectrum));

	if (cod->blockType == NAAC_SHORT_WINDOW) {
		/* Aggregate short-block masking thresholds across 8 short windows */
		for (int32_t sfb = 0; sfb < param->numSfbShort; sfb++) {
			int32_t start = param->sfbOffsetShort[sfb];
			int32_t end = param->sfbOffsetShort[sfb + 1];
			float minBandThr = 1e30f;
			for (int32_t blk = 0; blk < 8; blk++) {
				int32_t base = blk * NAAC_SHORT_SAMPLES;
				float subEng = 0.0f;
				for (int32_t k = start; k < end; k++)
					subEng += cod->spectrum[base + k] * cod->spectrum[base + k];
				float thr = subEng * 0.08f + 1.0f;
				if (thr < minBandThr)
					minBandThr = thr;
			}
			cod->threshold[sfb] = minBandThr;
		}
	} else {
		sceClibMemcpy_safe(cod->threshold, psy->thrChan.thr.threshold, sizeof(cod->threshold));
	}

	/* Reset quantization fields for fresh rate-distortion loop pass */
	for (int32_t sfb = 0; sfb < NAAC_MAX_SFB_LONG; sfb++) {
		cod->scaleFactors[sfb] = 0;
		cod->codebook[sfb] = 0;
	}
}
