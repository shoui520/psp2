#include "../../../../../naac_internal.h"

/* Refine per-SFB scalefactors to close isolated distortion holes and equalize NMR */
int32_t naacRefineScaleFactors(NaacCodChannel *chan, const NaacPsyParam *param, int32_t targetBits)
{
	if (chan == NULL || param == NULL || chan->maxSfb <= 0)
		return 0;

	const int32_t *offsets = (chan->blockType == NAAC_SHORT_WINDOW)
	                         ? param->sfbOffsetShort : param->sfbOffsetLong;
	int32_t isShort = (chan->blockType == NAAC_SHORT_WINDOW) ? 1 : 0;
	int32_t numGroups = (isShort != 0) ? 8 : 1;

	/* Compute per-SFB noise-to-mask ratio (NMR) */
	float bandNmr[NAAC_MAX_SFB_LONG];
	float maxNmr = 0.0f;
	int32_t worstBand = -1;

	for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
		float step = naacPowf(2.0f, (float)(chan->scaleFactors[sfb] - 100) * 0.25f);
		float errSum = 0.0f;
		for (int32_t g = 0; g < numGroups; g++) {
			int32_t base = (isShort != 0) ? (g * NAAC_SHORT_SAMPLES) : 0;
			int32_t start = base + offsets[sfb];
			int32_t end = base + offsets[sfb + 1];
			for (int32_t k = start; k < end; k++) {
				int32_t qVal = chan->quantSpectrum[k];
				float absQ = (float)(qVal < 0 ? -qVal : qVal);
				float recon = naacPowf(absQ, 1.33333337f) * step;
				if (qVal < 0)
					recon = -recon;
				float diff = chan->spectrum[k] - recon;
				errSum += diff * diff;
			}
		}
		float thr = (chan->threshold[sfb] > 1.0f) ? chan->threshold[sfb] : 1.0f;
		bandNmr[sfb] = errSum / thr;
		if (bandNmr[sfb] > maxNmr) {
			maxNmr = bandNmr[sfb];
			worstBand = sfb;
		}
	}

	/* Iteratively lower scalefactor on highest-NMR band while staying under bit budget */
	int32_t refinements = 0;
	for (int32_t iter = 0; iter < 6 && worstBand >= 0 && maxNmr > 1.05f; iter++) {
		int32_t candSf = chan->scaleFactors[worstBand] - 1;
		if (candSf < 0)
			break;

		/* Verify differential scalefactor bounds against neighbors */
		if (worstBand > 0 && (chan->scaleFactors[worstBand - 1] - candSf) > 58)
			break;
		if (worstBand + 1 < chan->maxSfb && (chan->scaleFactors[worstBand + 1] - candSf) > 58)
			break;

		float invStep = 1.0f / naacPowf(2.0f, (float)(candSf - 100) * 0.25f);
		int32_t savedSpec[128];
		int32_t savedCount = 0;
		int32_t maxMag = 0;
		for (int32_t g = 0; g < numGroups; g++) {
			int32_t base = (isShort != 0) ? (g * NAAC_SHORT_SAMPLES) : 0;
			int32_t start = base + offsets[worstBand];
			int32_t end = base + offsets[worstBand + 1];
			for (int32_t k = start; k < end; k++) {
				if (savedCount < 128)
					savedSpec[savedCount++] = chan->quantSpectrum[k];
				float mag = naacFabsf(chan->spectrum[k]) * invStep;
				int32_t qVal = (int32_t)(naacPowf(mag, 0.75f) + 0.4054f);
				if (qVal > 8191)
					qVal = 8191;
				chan->quantSpectrum[k] = (chan->spectrum[k] < 0.0f) ? -qVal : qVal;
				if (qVal > maxMag)
					maxMag = qVal;
			}
		}

		/* Estimate updated bit consumption */
		int32_t oldSf = chan->scaleFactors[worstBand];
		int32_t oldCb = chan->codebook[worstBand];
		chan->scaleFactors[worstBand] = candSf;
		int32_t newCb = (maxMag == 0) ? 0 : ((maxMag <= 1) ? 1 : ((maxMag <= 2) ? 3 :
		                ((maxMag <= 4) ? 5 : ((maxMag <= 7) ? 7 : ((maxMag <= 12) ? 9 : 11)))));
		chan->codebook[worstBand] = newCb;

		int32_t totalBits = naacCountScaleFactorBits(chan);
		for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
			int32_t cb = chan->codebook[sfb];
			if (cb <= 0)
				continue;
			for (int32_t g = 0; g < numGroups; g++) {
				int32_t base = (isShort != 0) ? (g * NAAC_SHORT_SAMPLES) : 0;
				totalBits += naacCountSfbHuffmanBits(chan->quantSpectrum,
				                                     base + offsets[sfb],
				                                     base + offsets[sfb + 1], cb);
			}
		}

		if (totalBits <= targetBits) {
			refinements++;
			bandNmr[worstBand] *= 0.7f;
		} else {
			/* Roll back band quantization */
			chan->scaleFactors[worstBand] = oldSf;
			chan->codebook[worstBand] = oldCb;
			int32_t restoreIdx = 0;
			for (int32_t g = 0; g < numGroups; g++) {
				int32_t base = (isShort != 0) ? (g * NAAC_SHORT_SAMPLES) : 0;
				int32_t start = base + offsets[worstBand];
				int32_t end = base + offsets[worstBand + 1];
				for (int32_t k = start; k < end && restoreIdx < savedCount; k++)
					chan->quantSpectrum[k] = savedSpec[restoreIdx++];
			}
			break;
		}

		maxNmr = 0.0f;
		worstBand = -1;
		for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
			if (bandNmr[sfb] > maxNmr) {
				maxNmr = bandNmr[sfb];
				worstBand = sfb;
			}
		}
	}

	/* Hole-filling: smoothly interpolate scalefactors across zeroed interior bands */
	int32_t lastActiveSf = chan->globalGain;
	for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
		if (chan->codebook[sfb] != 0) {
			lastActiveSf = chan->scaleFactors[sfb];
		} else {
			chan->scaleFactors[sfb] = lastActiveSf;
		}
	}
	return refinements;
}

/* Estimate dynamic bit-reservoir target adjustment from perceptual entropy & preset range */
int32_t naacComputeReservoirTarget(const NaacLoopKernel *loop, const NaacCodChannel *channels,
                                   const NaacPsyParam *param, const NaacPsyTunePreset *preset)
{
	if (loop == NULL || channels == NULL || param == NULL)
		return 0;

	float totalPe = 0.0f;
	int32_t hasShortBlock = 0;
	for (int32_t ch = 0; ch < loop->numChannels; ch++) {
		if (channels[ch].blockType == NAAC_SHORT_WINDOW)
			hasShortBlock = 1;
		const int32_t *offsets = (channels[ch].blockType == NAAC_SHORT_WINDOW)
		                         ? param->sfbOffsetShort : param->sfbOffsetLong;
		int32_t numSfb = channels[ch].maxSfb;
		for (int32_t sfb = 0; sfb < numSfb; sfb++) {
			float eng = 0.0f;
			for (int32_t k = offsets[sfb]; k < offsets[sfb + 1]; k++)
				eng += channels[ch].spectrum[k] * channels[ch].spectrum[k];
			float thr = (channels[ch].threshold[sfb] > 1.0f) ? channels[ch].threshold[sfb] : 1.0f;
			if (eng > thr)
				totalPe += (float)(offsets[sfb + 1] - offsets[sfb]) * naacLog10f(eng / thr);
		}
	}

	float peMin = (preset != NULL) ? (float)((hasShortBlock != 0) ? preset->shortPeMin : preset->longPeMin) : 300.0f;
	float peMax = (preset != NULL) ? (float)((hasShortBlock != 0) ? preset->shortPeMax : preset->longPeMax) : 1400.0f;
	if (peMax <= peMin + 1.0f)
		peMax = peMin + 400.0f;

	float peNorm = (totalPe - peMin) / (peMax - peMin);
	if (peNorm < 0.0f)
		peNorm = 0.0f;
	if (peNorm > 1.0f)
		peNorm = 1.0f;

	/* Scale bit allocation smoothly from 0.75x (calm frame -> save) to 1.50x (transient -> borrow) */
	float factor = 0.75f + 0.75f * peNorm;
	if (hasShortBlock != 0)
		factor += 0.20f;

	int32_t desiredBits = (int32_t)((float)loop->averageBitsPerFrame * factor);
	int32_t maxFrameBits = loop->averageBitsPerFrame + (loop->bitReservoir >> 1);
	if (desiredBits > maxFrameBits)
		desiredBits = maxFrameBits;
	int32_t minFrameBits = loop->averageBitsPerFrame >> 1;
	if (desiredBits < minFrameBits)
		desiredBits = minFrameBits;
	return desiredBits;
}

/* Compute stereo channel-pair spectral cross-correlation and M/S vs Intensity Stereo metric */
void naacAnalyzeStereoCoupling(NaacCodChannel *left, NaacCodChannel *right,
                               const NaacPsyParam *param, float *outCoherence)
{
	if (left == NULL || right == NULL || param == NULL)
		return;

	int32_t maxSfb = (left->maxSfb < right->maxSfb) ? left->maxSfb : right->maxSfb;
	const int32_t *offsets = (left->blockType == NAAC_SHORT_WINDOW)
	                         ? param->sfbOffsetShort : param->sfbOffsetLong;
	float sumCoh = 0.0f;
	int32_t activeBands = 0;

	for (int32_t sfb = 0; sfb < maxSfb; sfb++) {
		int32_t start = offsets[sfb];
		int32_t end = offsets[sfb + 1];
		float engL = 0.0f;
		float engR = 0.0f;
		float cross = 0.0f;
		for (int32_t k = start; k < end; k++) {
			engL += left->spectrum[k] * left->spectrum[k];
			engR += right->spectrum[k] * right->spectrum[k];
			cross += left->spectrum[k] * right->spectrum[k];
		}
		float denom = naacSqrtf(engL * engR + 1e-6f);
		if (denom > 1e-3f) {
			sumCoh += naacFabsf(cross) / denom;
			activeBands++;
		}
	}

	if (outCoherence != NULL)
		*outCoherence = (activeBands > 0) ? (sumCoh / (float)activeBands) : 0.0f;
}
