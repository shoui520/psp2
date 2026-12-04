#include "../../../../../naac_internal.h"

/* ISO/IEC 13818-7 Perceptual Noise Substitution (PNS) band classifier & noise energy estimator */
int32_t naacAnalyzePnsBands(NaacCodChannel *chan, const NaacPsyParam *param, int32_t bitRate,
                            int32_t *outNoiseEnergy, uint8_t *outPnsMask)
{
	if (chan == NULL || param == NULL || outNoiseEnergy == NULL || outPnsMask == NULL)
		return 0;

	sceClibMemset(outPnsMask, 0, NAAC_MAX_SFB_LONG);
	if (chan->blockType == NAAC_SHORT_WINDOW || bitRate > 128000)
		return 0;

	int32_t pnsStartSfb = (param->numSfbLong * 3) / 5;
	int32_t pnsBands = 0;

	for (int32_t sfb = pnsStartSfb; sfb < chan->maxSfb && sfb < param->numSfbLong; sfb++) {
		int32_t start = param->sfbOffsetLong[sfb];
		int32_t end = param->sfbOffsetLong[sfb + 1];
		int32_t width = end - start;
		if (width < 8)
			continue;

		float energy = 0.0f;
		float peak = 0.0f;
		float absSum = 0.0f;
		for (int32_t k = start; k < end; k++) {
			float mag = naacFabsf(chan->spectrum[k]);
			float sq = mag * mag;
			energy += sq;
			absSum += mag;
			if (sq > peak)
				peak = sq;
		}
		if (energy <= 1e-4f)
			continue;

		float meanSq = energy / (float)width;
		float crestFactor = peak / (meanSq + 1e-6f);
		float l1Ratio = (absSum * absSum) / ((float)width * energy + 1e-6f);

		/* High-frequency noise-like flat bands qualify for PNS */
		if (crestFactor < 5.5f && l1Ratio > 0.55f && energy < chan->threshold[sfb] * 3.0f) {
			float logEnergy = (naacLog10f(energy) / 0.30103f) * 2.0f;
			int32_t nrgIdx = (int32_t)(logEnergy + 0.5f);
			if (nrgIdx < -128)
				nrgIdx = -128;
			if (nrgIdx > 127)
				nrgIdx = 127;
			outNoiseEnergy[sfb] = nrgIdx;
			outPnsMask[sfb] = 1U;
			pnsBands++;
		}
	}
	return pnsBands;
}

/* ISO/IEC 13818-7 Intensity Stereo (IS) position & phase sign estimator for CPE */
int32_t naacAnalyzeIntensityStereo(NaacCodChannel *left, NaacCodChannel *right,
                                   const NaacPsyParam *param, int32_t bitRate,
                                   int32_t *outIsPosition, int32_t *outIsSign)
{
	if (left == NULL || right == NULL || param == NULL || outIsPosition == NULL || outIsSign == NULL)
		return 0;
	if (left->blockType != right->blockType || left->blockType == NAAC_SHORT_WINDOW || bitRate > 96000)
		return 0;

	int32_t startBand = (param->numSfbLong * 5) / 8;
	int32_t maxBand = (left->maxSfb < right->maxSfb) ? left->maxSfb : right->maxSfb;
	int32_t isCount = 0;

	for (int32_t sfb = startBand; sfb < maxBand; sfb++) {
		int32_t start = param->sfbOffsetLong[sfb];
		int32_t end = param->sfbOffsetLong[sfb + 1];
		float engL = 0.0f;
		float engR = 0.0f;
		float cross = 0.0f;

		for (int32_t k = start; k < end; k++) {
			float valL = left->spectrum[k];
			float valR = right->spectrum[k];
			engL += valL * valL;
			engR += valR * valR;
			cross += valL * valR;
		}
		float denom = naacSqrtf(engL * engR + 1e-6f);
		if (denom <= 1e-4f) {
			outIsPosition[sfb] = 0;
			outIsSign[sfb] = 0;
			continue;
		}
		float corr = cross / denom;
		if (naacFabsf(corr) > 0.85f) {
			/* Intensity position = round(-2 * log2(E_L / E_R)) */
			float ratioLog = (naacLog10f((engL + 1e-6f) / (engR + 1e-6f)) / 0.30103f) * (-2.0f);
			int32_t pos = (int32_t)(ratioLog + (ratioLog >= 0.0f ? 0.5f : -0.5f));
			if (pos < -60)
				pos = -60;
			if (pos > 60)
				pos = 60;
			outIsPosition[sfb] = pos;
			outIsSign[sfb] = (corr >= 0.0f) ? 1 : -1;
			isCount++;
		} else {
			outIsPosition[sfb] = 0;
			outIsSign[sfb] = 0;
		}
	}
	return isCount;
}

/* Adaptive spectral bandwidth limiter based on bit-reservoir fullness and frame complexity */
void naacAdaptSpectralBandwidth(NaacCodChannel *chan, const NaacPsyParam *param,
                                int32_t bitReservoir, int32_t maxReservoir)
{
	if (chan == NULL || param == NULL || maxReservoir <= 0)
		return;
	float fillRatio = (float)bitReservoir / (float)maxReservoir;
	if (fillRatio >= 0.25f)
		return;

	int32_t maxBand = (chan->blockType == NAAC_SHORT_WINDOW) ? param->numSfbShort : param->numSfbLong;
	const int32_t *offsets = (chan->blockType == NAAC_SHORT_WINDOW)
	                         ? param->sfbOffsetShort : param->sfbOffsetLong;

	/* Trim top 1..3 high-frequency scalefactor bands when bit reservoir runs critically low */
	int32_t trimBands = (fillRatio < 0.10f) ? 3 : 1;
	int32_t newMaxSfb = chan->maxSfb - trimBands;
	if (newMaxSfb < maxBand / 2)
		newMaxSfb = maxBand / 2;
	if (newMaxSfb < chan->maxSfb) {
		int32_t cutLine = offsets[newMaxSfb];
		if (chan->blockType == NAAC_SHORT_WINDOW) {
			for (int32_t blk = 0; blk < 8; blk++) {
				int32_t base = blk * NAAC_SHORT_SAMPLES;
				for (int32_t k = cutLine; k < NAAC_SHORT_SAMPLES; k++)
					chan->spectrum[base + k] = 0.0f;
			}
		} else {
			for (int32_t k = cutLine; k < NAAC_FRAME_SAMPLES; k++)
				chan->spectrum[k] = 0.0f;
		}
		chan->maxSfb = newMaxSfb;
	}
}
