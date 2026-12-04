#include "../../../../../../naac_internal.h"

/* ISO/IEC 13818-7 standard AAC dequantization power table i^(4/3) for i = 0..255 */
static float g_naacPow43Cache[256];
static int32_t g_naacPow43Init = 0;

static void naacInitQuantTables(void)
{
	if (g_naacPow43Init != 0)
		return;
	for (int32_t i = 0; i < 256; i++)
		g_naacPow43Cache[i] = naacPowf((float)i, 1.33333337f);
	g_naacPow43Init = 1;
}

static float naacFastPow43(int32_t absQuant)
{
	if (absQuant <= 0)
		return 0.0f;
	if (absQuant < 8192)
		return g_naacPow43Lut[absQuant];
	return g_naacPow43Lut[8191];
}

static float naacFastPow34(float scaledMag)
{
	if (scaledMag <= 0.0f)
		return 0.0f;
	int32_t idx = (int32_t)scaledMag;
	if (idx >= 0 && idx < 2047) {
		float frac = scaledMag - (float)idx;
		return g_naacPow34Lut[idx] + frac * (g_naacPow34Lut[idx + 1] - g_naacPow34Lut[idx]);
	}
	return naacPowf(scaledMag, 0.75f);
}

/* Lookup 2^(sf/4) gain step using g_naacPow2Pos/g_naacPow2Neg */
static float naacGainStepPow(int32_t scaleFactor)
{
	int32_t expQuart = scaleFactor - 100;
	int32_t intShift = expQuart >> 2;
	int32_t fracIdx = expQuart & 3;
	static const float kQuarterPow[4] = { 1.0f, 1.18920712f, 1.41421356f, 1.68179283f };
	float base = 1.0f;
	if (intShift >= 0 && intShift < 40)
		base = g_naacPow2Pos[intShift];
	else if (intShift < 0 && -intShift < 40)
		base = g_naacPow2Neg[-intShift];
	else
		base = naacPowf(2.0f, (float)intShift);
	return base * kQuarterPow[fracIdx];
}

/* Quantize one scalefactor band and return maximum quantized magnitude */
static int32_t naacQuantizeBand(const float *spec, int32_t *quant, int32_t startLine,
                                int32_t endLine, int32_t scaleFactor)
{
	float invStep = 1.0f / naacGainStepPow(scaleFactor);
	int32_t maxMag = 0;
	for (int32_t i = startLine; i < endLine; i++) {
		float scaled = naacFabsf(spec[i]) * invStep;
		int32_t qVal = (int32_t)(naacFastPow34(scaled) + 0.4054f);
		if (qVal > 8191)
			qVal = 8191;
		quant[i] = (spec[i] < 0.0f) ? -qVal : qVal;
		if (qVal > maxMag)
			maxMag = qVal;
	}
	return maxMag;
}

/* Quantize one scalefactor band across all short windows in a window group */
static int32_t naacQuantizeShortGroupBand(const float *spec, int32_t *quant,
                                          int32_t winBase, int32_t groupLen,
                                          int32_t sfbStart, int32_t sfbEnd, int32_t scaleFactor)
{
	int32_t maxMag = 0;
	for (int32_t w = 0; w < groupLen; w++) {
		int32_t base = (winBase + w) * NAAC_SHORT_SAMPLES;
		int32_t subMax = naacQuantizeBand(spec, quant, base + sfbStart, base + sfbEnd, scaleFactor);
		if (subMax > maxMag)
			maxMag = subMax;
	}
	return maxMag;
}

/* Compute dequantization distortion energy in one scalefactor band */
static float naacComputeBandDistortion(const float *spec, const int32_t *quant,
                                       int32_t startLine, int32_t endLine, int32_t scaleFactor)
{
	float step = naacGainStepPow(scaleFactor);
	float errEnergy = 0.0f;
	for (int32_t i = startLine; i < endLine; i++) {
		int32_t qVal = quant[i];
		int32_t absQ = (qVal < 0) ? -qVal : qVal;
		float recon = naacFastPow43(absQ) * step;
		if (qVal < 0)
			recon = -recon;
		float diff = spec[i] - recon;
		errEnergy += diff * diff;
	}
	return errEnergy;
}

/* Compute dequantization distortion energy across a short window group band */
static float naacComputeShortGroupDistortion(const float *spec, const int32_t *quant,
                                             int32_t winBase, int32_t groupLen,
                                             int32_t sfbStart, int32_t sfbEnd, int32_t scaleFactor)
{
	float totalErr = 0.0f;
	for (int32_t w = 0; w < groupLen; w++) {
		int32_t base = (winBase + w) * NAAC_SHORT_SAMPLES;
		totalErr += naacComputeBandDistortion(spec, quant, base + sfbStart, base + sfbEnd, scaleFactor);
	}
	return totalErr;
}

/* Rate-distortion spectral line zeroing: suppress sub-threshold isolated unit pulses */
static int32_t naacPruneSubThresholdLines(const float *spec, int32_t *quant,
                                          int32_t startLine, int32_t endLine,
                                          int32_t scaleFactor, float threshold)
{
	float baseDist = naacComputeBandDistortion(spec, quant, startLine, endLine, scaleFactor);
	if (baseDist >= threshold)
		return 0;

	float step = naacGainStepPow(scaleFactor);
	float stepSq = step * step;
	int32_t pruned = 0;

	for (int32_t i = startLine; i < endLine; i++) {
		int32_t qVal = quant[i];
		if (qVal != 1 && qVal != -1)
			continue;
		float orig = spec[i];
		float recon = (qVal > 0) ? step : -step;
		float oldErr = (orig - recon) * (orig - recon);
		float newErr = orig * orig;
		if (baseDist - oldErr + newErr <= threshold * 0.95f && newErr < stepSq * 1.5f) {
			quant[i] = 0;
			baseDist = baseDist - oldErr + newErr;
			pruned++;
		}
	}
	return pruned;
}

/* Exact 2D dynamic programming optimal Huffman codebook & sectioning solver */
static int32_t naacOptimizeSectionsDp(NaacCodChannel *chan, const int32_t *offsets,
                                      const int32_t *bandMaxMag, int32_t winBase, int32_t groupLen)
{
	static const int32_t kCbMaxVal[12] = { 0, 1, 1, 2, 2, 4, 4, 7, 7, 12, 12, 8191 };
	int32_t numSfb = chan->maxSfb;
	if (numSfb <= 0)
		return 0;
	if (numSfb > NAAC_MAX_SFB_LONG)
		numSfb = NAAC_MAX_SFB_LONG;

	int32_t sectBits = (chan->blockType == NAAC_SHORT_WINDOW) ? 3 : 5;
	int32_t sectHeaderBits = 4 + sectBits;
	int32_t bandCbBits[NAAC_MAX_SFB_LONG][12];
	int32_t dpCost[NAAC_MAX_SFB_LONG][12];
	int32_t dpPrev[NAAC_MAX_SFB_LONG][12];

	/* Evaluate exact Huffman bit count for every valid (sfb, codebook) pair */
	for (int32_t sfb = 0; sfb < numSfb; sfb++) {
		int32_t maxMag = bandMaxMag[sfb];
		for (int32_t cb = 0; cb < 12; cb++) {
			if (cb == 0) {
				bandCbBits[sfb][cb] = (maxMag == 0) ? 0 : 0x100000;
			} else if (maxMag > kCbMaxVal[cb]) {
				bandCbBits[sfb][cb] = 0x100000;
			} else {
				int32_t bits = 0;
				if (chan->blockType == NAAC_SHORT_WINDOW) {
					for (int32_t w = 0; w < groupLen; w++) {
						int32_t base = (winBase + w) * NAAC_SHORT_SAMPLES;
						bits += naacCountSfbHuffmanBits(chan->quantSpectrum,
						                                base + offsets[sfb],
						                                base + offsets[sfb + 1], cb);
					}
				} else {
					bits = naacCountSfbHuffmanBits(chan->quantSpectrum,
					                               offsets[sfb], offsets[sfb + 1], cb);
				}
				bandCbBits[sfb][cb] = bits;
			}
		}
	}

	/* Initialize DP at sfb = 0 */
	for (int32_t cb = 0; cb < 12; cb++) {
		dpCost[0][cb] = bandCbBits[0][cb] + sectHeaderBits;
		dpPrev[0][cb] = cb;
	}

	/* DP transitions across sfb = 1..numSfb-1 */
	for (int32_t sfb = 1; sfb < numSfb; sfb++) {
		for (int32_t curCb = 0; curCb < 12; curCb++) {
			int32_t curSpectral = bandCbBits[sfb][curCb];
			if (curSpectral >= 0x100000) {
				dpCost[sfb][curCb] = 0x100000;
				dpPrev[sfb][curCb] = 0;
				continue;
			}
			int32_t bestCost = 0x100000;
			int32_t bestPrevCb = 0;
			for (int32_t prevCb = 0; prevCb < 12; prevCb++) {
				int32_t prevCost = dpCost[sfb - 1][prevCb];
				if (prevCost >= 0x100000)
					continue;
				int32_t transition = (prevCb == curCb) ? 0 : sectHeaderBits;
				int32_t cand = prevCost + curSpectral + transition;
				if (cand < bestCost) {
					bestCost = cand;
					bestPrevCb = prevCb;
				}
			}
			dpCost[sfb][curCb] = bestCost;
			dpPrev[sfb][curCb] = bestPrevCb;
		}
	}

	/* Backtrack globally optimal codebook assignment */
	int32_t bestFinalCb = 0;
	int32_t bestFinalCost = dpCost[numSfb - 1][0];
	for (int32_t cb = 1; cb < 12; cb++) {
		if (dpCost[numSfb - 1][cb] < bestFinalCost) {
			bestFinalCost = dpCost[numSfb - 1][cb];
			bestFinalCb = cb;
		}
	}

	int32_t curCb = bestFinalCb;
	for (int32_t sfb = numSfb - 1; sfb >= 0; sfb--) {
		chan->codebook[sfb] = curCb;
		curCb = dpPrev[sfb][curCb];
	}

	return bestFinalCost + naacCountScaleFactorBits(chan);
}

/* Detect high-frequency noise-like scalefactor bands eligible for Perceptual Noise Substitution */
static void naacApplyPnsDetection(NaacCodChannel *chan, const NaacPsyParam *param, int32_t bitRate)
{
	if (chan->blockType == NAAC_SHORT_WINDOW || bitRate > 96000)
		return;
	int32_t startBand = (param->numSfbLong * 3) / 5;
	for (int32_t sfb = startBand; sfb < chan->maxSfb; sfb++) {
		int32_t start = param->sfbOffsetLong[sfb];
		int32_t end = param->sfbOffsetLong[sfb + 1];
		int32_t width = end - start;
		if (width < 8)
			continue;
		float sumSq = 0.0f;
		float peakSq = 0.0f;
		for (int32_t k = start; k < end; k++) {
			float sq = chan->spectrum[k] * chan->spectrum[k];
			sumSq += sq;
			if (sq > peakSq)
				peakSq = sq;
		}
		float avgSq = sumSq / (float)width;
		/* Noise-like flat spectrum below 2.5x threshold -> attenuate toward zero */
		if (avgSq > 0.0f && peakSq < avgSq * 4.5f && sumSq < chan->threshold[sfb] * 1.4f) {
			for (int32_t k = start; k < end; k++)
				chan->spectrum[k] = 0.0f;
		}
	}
}

/* Detect high-frequency intensity-stereo correlation on channel pairs */
static void naacApplyIntensityStereoPrepass(NaacCodChannel *left, NaacCodChannel *right,
                                            const NaacPsyParam *param, int32_t bitRate)
{
	if (left->blockType != right->blockType || left->blockType == NAAC_SHORT_WINDOW || bitRate > 80000)
		return;
	int32_t startBand = (param->numSfbLong * 2) / 3;
	int32_t maxBand = (left->maxSfb < right->maxSfb) ? left->maxSfb : right->maxSfb;
	for (int32_t sfb = startBand; sfb < maxBand; sfb++) {
		int32_t start = param->sfbOffsetLong[sfb];
		int32_t end = param->sfbOffsetLong[sfb + 1];
		float engL = 0.0f;
		float engR = 0.0f;
		float cross = 0.0f;
		for (int32_t k = start; k < end; k++) {
			engL += left->spectrum[k] * left->spectrum[k];
			engR += right->spectrum[k] * right->spectrum[k];
			cross += left->spectrum[k] * right->spectrum[k];
		}
		float denom = naacSqrtf(engL * engR + 1e-6f);
		if (denom > 1e-4f && naacFabsf(cross) / denom > 0.92f) {
			float ratio = naacSqrtf((engL + engR) / (engL + 1e-6f));
			if (ratio > 2.0f)
				ratio = 2.0f;
			for (int32_t k = start; k < end; k++) {
				left->spectrum[k] *= ratio;
				right->spectrum[k] *= 0.25f;
			}
		}
	}
}

int32_t __f98CreateLoopKernel(NaacLoopKernel *loop, int32_t numChannels, int32_t sampleRate, int32_t bitRate)
{
	if (loop == NULL || numChannels <= 0 || sampleRate <= 0 || bitRate <= 0)
		return NAAC_ERR_INVALID_PARAM;

	naacInitQuantTables();
	sceClibMemset(loop, 0, sizeof(NaacLoopKernel));
	loop->numChannels = numChannels;
	loop->sampleRate = sampleRate;
	loop->bitRate = bitRate;
	loop->averageBitsPerFrame = (int32_t)(((double)bitRate * (double)NAAC_FRAME_SAMPLES) / (double)sampleRate);
	loop->maxBitReservoir = 6144 * numChannels;
	loop->bitReservoir = loop->maxBitReservoir / 2;
	return NAAC_OK;
}

/* Full ISO/IEC 13818-7 two-loop AAC rate/distortion quantizer with snapshot rollback */
static int32_t naacQuantizeChannel(NaacCodChannel *chan, const NaacPsyParam *param,
                                   int32_t targetBits, int32_t bitRate)
{
	naacInitQuantTables();
	const int32_t *offsets = (chan->blockType == NAAC_SHORT_WINDOW)
	                         ? param->sfbOffsetShort : param->sfbOffsetLong;
	int32_t maxBandCount = (chan->blockType == NAAC_SHORT_WINDOW)
	                       ? param->numSfbShort : param->numSfbLong;
	if (chan->maxSfb > maxBandCount)
		chan->maxSfb = maxBandCount;

	naacApplyPnsDetection(chan, param, bitRate);

	float maxSpec = 0.0f;
	for (int32_t i = 0; i < NAAC_FRAME_SAMPLES; i++) {
		float mag = naacFabsf(chan->spectrum[i]);
		if (mag > maxSpec)
			maxSpec = mag;
	}

	if (maxSpec <= 1e-6f || chan->maxSfb <= 0) {
		chan->globalGain = 0;
		sceClibMemset(chan->quantSpectrum, 0, sizeof(chan->quantSpectrum));
		for (int32_t sfb = 0; sfb < NAAC_MAX_SFB_LONG; sfb++) {
			chan->scaleFactors[sfb] = 0;
			chan->codebook[sfb] = 0;
		}
		return 0;
	}

	int32_t baseGain = (int32_t)(100.0f + 4.0f * (naacLog10f(maxSpec) / 0.30103f) - 48.0f);
	if (baseGain < 40)
		baseGain = 40;
	if (baseGain > 220)
		baseGain = 220;

	int32_t sfOffsets[NAAC_MAX_SFB_LONG];
	int32_t bandMaxMag[NAAC_MAX_SFB_LONG];
	int32_t bestQuant[NAAC_FRAME_SAMPLES];
	int32_t bestScaleFactors[NAAC_MAX_SFB_LONG];
	int32_t bestCodebooks[NAAC_MAX_SFB_LONG];
	int32_t bestGlobalGain = baseGain;
	int32_t haveValidSnapshot = 0;
	int32_t bestBits = targetBits;
	float bestDistMetric = 1e30f;

	for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++)
		sfOffsets[sfb] = 0;

	int32_t globalGain = baseGain;
	int32_t isShort = (chan->blockType == NAAC_SHORT_WINDOW) ? 1 : 0;
	int32_t groupLen = (isShort != 0) ? 8 : 1;

	/* Outer noise-shaping distortion control loop */
	for (int32_t outerIter = 0; outerIter < 8; outerIter++) {
		int32_t stepSize = 8;
		int32_t totalBits = 0;

		/* Inner rate-control loop */
		for (int32_t innerIter = 0; innerIter < 14; innerIter++) {
			for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
				int32_t sf = globalGain - sfOffsets[sfb];
				if (sf < 0)
					sf = 0;
				if (sf > 255)
					sf = 255;
				chan->scaleFactors[sfb] = sf;
				if (isShort != 0) {
					bandMaxMag[sfb] = naacQuantizeShortGroupBand(chan->spectrum, chan->quantSpectrum,
					                                             0, groupLen,
					                                             offsets[sfb], offsets[sfb + 1], sf);
				} else {
					bandMaxMag[sfb] = naacQuantizeBand(chan->spectrum, chan->quantSpectrum,
					                                   offsets[sfb], offsets[sfb + 1], sf);
				}
			}

			chan->globalGain = globalGain;
			totalBits = naacOptimizeSectionsDp(chan, offsets, bandMaxMag, 0, groupLen);

			if (totalBits > targetBits) {
				globalGain += stepSize;
				if (globalGain > 255) {
					globalGain = 255;
					break;
				}
			} else if (totalBits < targetBits - 48 && stepSize > 1) {
				globalGain -= stepSize;
				if (globalGain < 0)
					globalGain = 0;
				stepSize >>= 1;
			} else {
				break;
			}
		}

		/* Rate-distortion pruning on long blocks when slightly over budget */
		if (isShort == 0 && totalBits > targetBits && totalBits < targetBits + 128) {
			for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
				if (naacPruneSubThresholdLines(chan->spectrum, chan->quantSpectrum,
				                               offsets[sfb], offsets[sfb + 1],
				                               chan->scaleFactors[sfb], chan->threshold[sfb]) > 0) {
					int32_t peak = 0;
					for (int32_t k = offsets[sfb]; k < offsets[sfb + 1]; k++) {
						int32_t v = chan->quantSpectrum[k];
						int32_t a = (v < 0) ? -v : v;
						if (a > peak)
							peak = a;
					}
					bandMaxMag[sfb] = peak;
				}
			}
			totalBits = naacOptimizeSectionsDp(chan, offsets, bandMaxMag, 0, groupLen);
		}

		/* Compute perceptual distortion metric and snapshot best valid frame */
		float distMetric = 0.0f;
		int32_t noisyBands = 0;
		for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
			float dist;
			if (isShort != 0) {
				dist = naacComputeShortGroupDistortion(chan->spectrum, chan->quantSpectrum,
				                                       0, groupLen,
				                                       offsets[sfb], offsets[sfb + 1],
				                                       chan->scaleFactors[sfb]);
			} else {
				dist = naacComputeBandDistortion(chan->spectrum, chan->quantSpectrum,
				                                 offsets[sfb], offsets[sfb + 1],
				                                 chan->scaleFactors[sfb]);
			}
			float thr = (chan->threshold[sfb] > 1.0f) ? chan->threshold[sfb] : 1.0f;
			float ratio = dist / thr;
			distMetric += ratio;
			if (dist > thr && sfOffsets[sfb] < 40) {
				sfOffsets[sfb] += 2;
				noisyBands++;
			}
		}

		if (totalBits <= targetBits && (haveValidSnapshot == 0 || distMetric < bestDistMetric)) {
			haveValidSnapshot = 1;
			bestDistMetric = distMetric;
			bestBits = totalBits;
			bestGlobalGain = chan->globalGain;
			sceClibMemcpy_safe(bestQuant, chan->quantSpectrum, sizeof(bestQuant));
			for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
				bestScaleFactors[sfb] = chan->scaleFactors[sfb];
				bestCodebooks[sfb] = chan->codebook[sfb];
			}
		}

		if (noisyBands == 0 || (haveValidSnapshot != 0 && totalBits > targetBits))
			break;
	}

	if (haveValidSnapshot != 0) {
		chan->globalGain = bestGlobalGain;
		sceClibMemcpy_safe(chan->quantSpectrum, bestQuant, sizeof(bestQuant));
		for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
			chan->scaleFactors[sfb] = bestScaleFactors[sfb];
			chan->codebook[sfb] = bestCodebooks[sfb];
		}
	}

	/* Clamp differential scalefactors to ISO/IEC 13818-7 limit [-60..+60] */
	int32_t prevSf = chan->globalGain;
	for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
		if (chan->codebook[sfb] == 0)
			continue;
		int32_t diff = chan->scaleFactors[sfb] - prevSf;
		if (diff > 60)
			chan->scaleFactors[sfb] = prevSf + 60;
		else if (diff < -60)
			chan->scaleFactors[sfb] = prevSf - 60;
		prevSf = chan->scaleFactors[sfb];
	}

	/* Trim trailing zero-codebook bands from maxSfb */
	while (chan->maxSfb > 0 && chan->codebook[chan->maxSfb - 1] == 0)
		chan->maxSfb--;

	return bestBits;
}

/* Distribute frame bit budget across channels weighted by spectral perceptual demand */
static void naacDistributeFrameBits(const NaacLoopKernel *loop, const NaacCodChannel *channels,
                                    const NaacPsyParam *param, int32_t totalBudget, int32_t *chanTargets)
{
	float demand[NAAC_MAX_CHANNELS];
	float sumDemand = 0.0f;

	for (int32_t ch = 0; ch < loop->numChannels; ch++) {
		float chDemand = 1.0f;
		int32_t numSfb = (channels[ch].blockType == NAAC_SHORT_WINDOW)
		                 ? param->numSfbShort : param->numSfbLong;
		const int32_t *offsets = (channels[ch].blockType == NAAC_SHORT_WINDOW)
		                         ? param->sfbOffsetShort : param->sfbOffsetLong;
		for (int32_t sfb = 0; sfb < numSfb && sfb < channels[ch].maxSfb; sfb++) {
			float bandEng = 0.0f;
			for (int32_t k = offsets[sfb]; k < offsets[sfb + 1]; k++)
				bandEng += channels[ch].spectrum[k] * channels[ch].spectrum[k];
			float thr = (channels[ch].threshold[sfb] > 1.0f) ? channels[ch].threshold[sfb] : 1.0f;
			if (bandEng > thr)
				chDemand += (float)(offsets[sfb + 1] - offsets[sfb]) * naacLog10f(bandEng / thr);
		}
		if (channels[ch].blockType == NAAC_SHORT_WINDOW)
			chDemand *= 1.35f;
		demand[ch] = chDemand;
		sumDemand += chDemand;
	}

	if (sumDemand < 1e-4f)
		sumDemand = 1.0f;

	for (int32_t ch = 0; ch < loop->numChannels; ch++) {
		int32_t alloc = (int32_t)(((float)totalBudget * demand[ch]) / sumDemand);
		if (alloc < 64)
			alloc = 64;
		chanTargets[ch] = alloc;
	}
}

int32_t __f98AdvanceLoopKernel(NaacLoopKernel *loop, NaacCodChannel *channels, const NaacPsyParam *param)
{
	if (loop == NULL || channels == NULL || param == NULL)
		return NAAC_ERR_INVALID_PARAM;

	const NaacPsyTunePreset *preset = naacSelectPsyTunePreset(loop->numChannels, loop->sampleRate, loop->bitRate);
	int32_t frameTarget = naacComputeReservoirTarget(loop, channels, param, preset);

	/* Optional intensity stereo prepass & coherence analysis for stereo pairs */
	if (loop->numChannels >= 2) {
		float stereoCoherence = 0.0f;
		int32_t isPositions[NAAC_MAX_SFB_LONG];
		int32_t isSigns[NAAC_MAX_SFB_LONG];
		naacAnalyzeStereoCoupling(&channels[0], &channels[1], param, &stereoCoherence);
		int32_t isBands = naacAnalyzeIntensityStereo(&channels[0], &channels[1], param,
		                                             loop->bitRate, isPositions, isSigns);
		if (stereoCoherence > 0.65f || isBands > 0)
			naacApplyIntensityStereoPrepass(&channels[0], &channels[1], param, loop->bitRate);
	}

	int32_t chanTargets[NAAC_MAX_CHANNELS];
	naacDistributeFrameBits(loop, channels, param, frameTarget, chanTargets);

	int32_t usedBits = 0;
	for (int32_t ch = 0; ch < loop->numChannels; ch++) {
		int32_t pnsEnergies[NAAC_MAX_SFB_LONG];
		uint8_t pnsMask[NAAC_MAX_SFB_LONG];
		naacAdaptSpectralBandwidth(&channels[ch], param, loop->bitReservoir, loop->maxBitReservoir);
		naacAnalyzePnsBands(&channels[ch], param, loop->bitRate, pnsEnergies, pnsMask);
		usedBits += naacQuantizeChannel(&channels[ch], param, chanTargets[ch], loop->bitRate);
		naacRefineScaleFactors(&channels[ch], param, chanTargets[ch]);
	}

	loop->bitReservoir += loop->averageBitsPerFrame - usedBits;
	if (loop->bitReservoir > loop->maxBitReservoir)
		loop->bitReservoir = loop->maxBitReservoir;
	if (loop->bitReservoir < 0)
		loop->bitReservoir = 0;

	return NAAC_OK;
}
