#include "g729_internal.h"

static inline float g729InterpCorr3(const float *corr, int32_t frac)
{
	int32_t shift = frac;
	const float *center = corr;

	if (shift < 0) {
		shift += 3;
		center--;
	}
	const float *left = center;
	const float *right = center + 1;
	const float *coefLeft = &g_g729Inter3[shift];
	const float *coefRight = &g_g729Inter3[3 - shift];
	float acc = 0.0f;

	for (int32_t k = 0; k < 4; k++) {
		acc += (*left--) * coefLeft[k * 3];
		acc += (*right++) * coefRight[k * 3];
	}
	return acc;
}

int32_t g729PitchOl(const float *signal, int32_t length)
{
	int32_t lagLow = 39;
	float maxCorrLow = -1.0e38f;
	for (int32_t lag = 20; lag < 40; lag++) {
		float corr = 0.0f;
		const float *delayed = &signal[-lag];
		for (int32_t j = 0; j < length; j += 2)
			corr += signal[j] * delayed[j];
		if (corr > maxCorrLow) {
			maxCorrLow = corr;
			lagLow = lag;
		}
	}
	float enerLow = 0.01f;
	for (int32_t j = 0; j < length; j += 2) {
		float sample = signal[j - lagLow];
		enerLow += sample * sample;
	}
	float normLow = maxCorrLow * (1.0f / __builtin_sqrtf(enerLow));

	int32_t lagMid = 79;
	float maxCorrMid = -1.0e38f;
	for (int32_t lag = 40; lag < 80; lag++) {
		float corr = 0.0f;
		const float *delayed = &signal[-lag];
		for (int32_t j = 0; j < length; j += 2)
			corr += signal[j] * delayed[j];
		if (corr > maxCorrMid) {
			maxCorrMid = corr;
			lagMid = lag;
		}
	}
	float enerMid = 0.01f;
	for (int32_t j = 0; j < length; j += 2) {
		float sample = signal[j - lagMid];
		enerMid += sample * sample;
	}
	float normMid = maxCorrMid * (1.0f / __builtin_sqrtf(enerMid));

	int32_t lagHigh = 142;
	float maxCorrHigh = -1.0e38f;
	for (int32_t lag = 80; lag < 144; lag += 2) {
		float corr = 0.0f;
		const float *delayed = &signal[-lag];
		for (int32_t j = 0; j < length; j += 2)
			corr += signal[j] * delayed[j];
		if (corr > maxCorrHigh) {
			maxCorrHigh = corr;
			lagHigh = lag;
		}
	}

	int32_t centerHigh = lagHigh;
	float corrPlus = 0.0f;
	for (int32_t j = 0; j < length; j += 2)
		corrPlus += signal[j] * signal[j - (centerHigh + 1)];
	if (corrPlus > maxCorrHigh) {
		maxCorrHigh = corrPlus;
		lagHigh = centerHigh + 1;
	}

	float corrMinus = 0.0f;
	for (int32_t j = 0; j < length; j += 2)
		corrMinus += signal[j] * signal[j - (centerHigh - 1)];
	if (corrMinus > maxCorrHigh) {
		maxCorrHigh = corrMinus;
		lagHigh = centerHigh - 1;
	}

	float enerHigh = 0.01f;
	for (int32_t j = 0; j < length; j += 2) {
		float sample = signal[j - lagHigh];
		enerHigh += sample * sample;
	}
	float normHigh = maxCorrHigh * (1.0f / __builtin_sqrtf(enerHigh));

	if (2 * lagMid - lagHigh <= 4)
		normMid += normHigh * 0.25f;
	if (3 * lagMid - lagHigh <= 6)
		normMid += normHigh * 0.25f;
	if (2 * lagLow - lagMid <= 4)
		normLow += normMid * 0.2f;
	if (3 * lagLow - lagMid <= 6)
		normLow += normMid * 0.2f;

	int32_t bestLag = lagLow;
	float bestNorm = normLow;
	if (bestNorm < normMid) {
		bestNorm = normMid;
		bestLag = lagMid;
	}
	if (bestNorm < normHigh)
		bestLag = lagHigh;
	return bestLag;
}

int32_t g729PitchFr3(const float *exc, const float *target, const float *impulse, uint32_t subfrLen,
                     int32_t pitMin, int32_t pitMax, int32_t subfr, int32_t *pitFrac, int32_t rateFlag)
{
	float excf[G729_SUBFRAME_LEN];
	float corrBuf[24];
	int32_t lagStart = pitMin - 4;
	int32_t lagEnd = pitMax + 4;

	g729Convolve(&exc[-lagStart], impulse, excf, subfrLen);

	for (int32_t lag = lagStart; lag <= lagEnd; lag++) {
		float xy = 0.0f;
		float yy = 0.01f;
		for (uint32_t i = 0; i < subfrLen; i++) {
			xy += target[i] * excf[i];
			yy += excf[i] * excf[i];
		}
		corrBuf[lag - lagStart] = (subfrLen > 1U) ? (xy / __builtin_sqrtf(yy)) : 0.0f;

		if (lag != lagEnd) {
			float excPrev = exc[-(lag + 1)];
			for (int32_t i = (int32_t)subfrLen - 1; i > 0; i--)
				excf[i] = excf[i - 1] + excPrev * impulse[i];
			excf[0] = excPrev;
		}
	}

	int32_t bestLag = pitMin;
	float maxCorr = corrBuf[pitMin - lagStart];
	for (int32_t lag = pitMin + 1; lag <= pitMax; lag++) {
		float val = corrBuf[lag - lagStart];
		if (val >= maxCorr) {
			maxCorr = val;
			bestLag = lag;
		}
	}

	if (subfr == 0 && bestLag > 84) {
		*pitFrac = 0;
		return bestLag;
	}

	const float *corrAtLag = &corrBuf[bestLag - lagStart];
	int32_t fracStart;
	int32_t fracEnd;
	if (rateFlag != 0 || subfr == 0 || bestLag == pitMax - 5 || bestLag == pitMax - 4) {
		fracStart = -2;
		fracEnd = 2;
	} else if (bestLag == pitMax - 3) {
		fracStart = -2;
		fracEnd = 0;
	} else if (bestLag == pitMax - 6) {
		fracStart = 0;
		fracEnd = 2;
	} else {
		*pitFrac = 0;
		return bestLag;
	}

	int32_t bestFrac = fracStart;
	float bestInterp = g729InterpCorr3(corrAtLag, fracStart);
	for (int32_t frac = fracStart + 1; frac <= fracEnd; frac++) {
		float val = g729InterpCorr3(corrAtLag, frac);
		if (val > bestInterp) {
			bestInterp = val;
			bestFrac = frac;
		}
	}

	if (bestFrac == -2) {
		bestLag--;
		bestFrac = 1;
	} else if (bestFrac == 2) {
		bestLag++;
		bestFrac = -1;
	}

	*pitFrac = bestFrac;
	return bestLag;
}

int32_t g729QuaGain6k(const float *code, const float *gCoeff, int32_t subfrLen,
                      float *gainPit, float *gainCod, int32_t tameFlag, G729CoderState *coder)
{
	float gcode0;

	g729GainPredict(coder->pastQuaEnergy, code, subfrLen, &gcode0);

	float coeffYy = gCoeff[0];
	float coeffXy = gCoeff[1];
	float coeffCc = gCoeff[2];
	float coeffXc = gCoeff[3];
	float coeffYc = gCoeff[4];
	float invDet = -1.0f / (4.0f * coeffYy * coeffCc - coeffYc * coeffYc);
	float gpOpt = invDet * (2.0f * coeffCc * coeffXy - coeffXc * coeffYc);
	float gcOpt = invDet * (2.0f * coeffYy * coeffXc - coeffXy * coeffYc);

	if (tameFlag == 1 && gpOpt > 0.94f)
		gpOpt = 0.94f;

	float yProj = (gcOpt - (gpOpt * 36.632507f + 0.073709f) * gcode0) * -0.027599f;
	float xProj = ((gcode0 * 0.399259f) * (gpOpt * 36.632507f - 2.514171f) - gcOpt * 36.632507f) * -0.027599f;

	int32_t candStartA;
	int32_t candStartB;
	if (gcode0 > 0.0f) {
		if (xProj <= gcode0 * g_g729GainThr1_6k[0])
			candStartA = 0;
		else if (xProj <= gcode0 * g_g729GainThr1_6k[1])
			candStartA = 1;
		else
			candStartA = 2;

		if (yProj <= gcode0 * g_g729GainThr2_6k[0])
			candStartB = 0;
		else if (yProj <= gcode0 * g_g729GainThr2_6k[1])
			candStartB = 1;
		else
			candStartB = 2;
	} else {
		if (xProj >= gcode0 * g_g729GainThr1_6k[0])
			candStartA = 0;
		else if (xProj >= gcode0 * g_g729GainThr1_6k[1])
			candStartA = 1;
		else
			candStartA = 2;

		if (yProj >= gcode0 * g_g729GainThr2_6k[0])
			candStartB = 0;
		else if (yProj >= gcode0 * g_g729GainThr2_6k[1])
			candStartB = 1;
		else
			candStartB = 2;
	}

	float minDist = 1.0e38f;
	int32_t bestIdxA = 0;
	int32_t bestIdxB = 0;
	for (int32_t i = candStartA; i < candStartA + 6; i++) {
		for (int32_t j = candStartB; j < candStartB + 6; j++) {
			float gpCand = g_g729GainCodebookA6k[i][0] + g_g729GainCodebookB6k[j][0];
			if (tameFlag == 1 && gpCand >= 0.9999f)
				continue;
			float gcCand = (g_g729GainCodebookA6k[i][1] + g_g729GainCodebookB6k[j][1]) * gcode0;
			float dist = gpCand * (gpCand * coeffYy + coeffXy + gcCand * coeffYc) + gcCand * (gcCand * coeffCc + coeffXc);
			if (dist < minDist) {
				minDist = dist;
				bestIdxA = i;
				bestIdxB = j;
			}
		}
	}

	float gFactor = g_g729GainCodebookA6k[bestIdxA][1] + g_g729GainCodebookB6k[bestIdxB][1];
	*gainPit = g_g729GainCodebookA6k[bestIdxA][0] + g_g729GainCodebookB6k[bestIdxB][0];
	*gainCod = gFactor * gcode0;
	if (gFactor < 0.2f)
		gFactor = 0.2f;
	g729GainUpdate(coder->pastQuaEnergy, gFactor);

	return g_g729GainImap2_6k[bestIdxB] + 8 * g_g729GainImap1_6k[bestIdxA];
}

int32_t g729QuaGain(const float *code, const float *gCoeff, int32_t subfrLen,
                    float *gainPit, float *gainCod, int32_t tameFlag, G729CoderState *coder)
{
	float gcode0;

	g729GainPredict(coder->pastQuaEnergy, code, subfrLen, &gcode0);

	float coeffYy = gCoeff[0];
	float coeffXy = gCoeff[1];
	float coeffCc = gCoeff[2];
	float coeffXc = gCoeff[3];
	float coeffYc = gCoeff[4];
	float invDet = -1.0f / (4.0f * coeffYy * coeffCc - coeffYc * coeffYc);
	float gpOpt = invDet * (2.0f * coeffCc * coeffXy - coeffXc * coeffYc);
	float gcOpt = invDet * (2.0f * coeffYy * coeffXc - coeffXy * coeffYc);

	if (tameFlag == 1 && gpOpt > 0.94f)
		gpOpt = 0.94f;

	float yProj = (gcOpt - (gpOpt * 31.134575f + 0.053056f) * gcode0) * -0.032623f;
	float xProj = ((gcode0 * 0.481389f) * (gpOpt * 31.134575f - 1.612322f) - gcOpt * 31.134575f) * -0.032623f;

	int32_t candStartA = 0;
	int32_t candStartB = 0;
	if (gcode0 > 0.0f) {
		while (candStartA < 4 && xProj > gcode0 * g_g729GainThr1[candStartA])
			candStartA++;
		while (candStartB < 8 && yProj > gcode0 * g_g729GainThr2[candStartB])
			candStartB++;
	} else {
		while (candStartA < 4 && xProj < gcode0 * g_g729GainThr1[candStartA])
			candStartA++;
		while (candStartB < 8 && yProj < gcode0 * g_g729GainThr2[candStartB])
			candStartB++;
	}

	float minDist = 1.0e38f;
	int32_t bestIdxA = 0;
	int32_t bestIdxB = 0;
	for (int32_t i = candStartA; i < candStartA + 4; i++) {
		for (int32_t j = candStartB; j < candStartB + 8; j++) {
			float gpCand = g_g729GainCodebookA[i][0] + g_g729GainCodebookB[j][0];
			if (tameFlag == 1 && gpCand >= 0.9999f)
				continue;
			float gcCand = (g_g729GainCodebookA[i][1] + g_g729GainCodebookB[j][1]) * gcode0;
			float dist = gpCand * (gpCand * coeffYy + coeffXy + gcCand * coeffYc) + gcCand * (gcCand * coeffCc + coeffXc);
			if (dist < minDist) {
				minDist = dist;
				bestIdxA = i;
				bestIdxB = j;
			}
		}
	}

	float gFactor = g_g729GainCodebookA[bestIdxA][1] + g_g729GainCodebookB[bestIdxB][1];
	*gainPit = g_g729GainCodebookA[bestIdxA][0] + g_g729GainCodebookB[bestIdxB][0];
	*gainCod = gFactor * gcode0;
	g729GainUpdate(coder->pastQuaEnergy, gFactor);

	return g_g729GainImap2[bestIdxB] + 16 * g_g729GainImap1[bestIdxA];
}

G729_VFP float g729Gpitch(const float *target, const float *filtered, float *gCoeff, uint32_t length)
{
	if (length <= 0) {
		gCoeff[0] = 0.01f;
		gCoeff[1] = 0.01f;
		return 0.0f;
	}

	float xyEven = 0.0f;
	float xyOdd = 0.0f;
	for (uint32_t i = 0; i < length; i += 2) {
		xyEven += filtered[i] * target[i];
		xyOdd += filtered[i + 1] * target[i + 1];
	}
	float xy = xyEven + xyOdd;

	float yyEven = 0.0f;
	float yyOdd = 0.0f;
	for (uint32_t i = 0; i < length; i += 2) {
		yyEven += filtered[i] * filtered[i];
		yyOdd += filtered[i + 1] * filtered[i + 1];
	}
	float yy = yyEven + yyOdd + 0.01f;

	gCoeff[0] = yy;
	gCoeff[1] = -2.0f * xy + 0.01f;

	float gain = xy / yy;
	if (gain < 0.0f)
		gain = 0.0f;
	if (gain > 1.2f)
		gain = 1.2f;
	return gain;
}

int32_t g729EncLag3(int32_t pitchLag, int32_t pitchFrac, int32_t *t0Min, int32_t *t0Max,
                    int32_t pitMin, int32_t pitMax, int32_t subfr, int32_t rateFlag)
{
	int32_t index;

	if (subfr == 0) {
		index = pitchLag * 3 - 58 + pitchFrac;
		if (pitchLag > 85)
			index = pitchLag + 112;

		int32_t lo = pitchLag - 5;
		if (lo < pitMin)
			lo = pitMin;
		*t0Min = lo;
		*t0Max = lo + 9;
		if (*t0Max > pitMax) {
			*t0Max = pitMax;
			*t0Min = pitMax - 9;
		}
	} else if (rateFlag != 0) {
		index = (pitchLag - *t0Min) * 3 + 2 + pitchFrac;
	} else {
		int32_t baseMin = *t0Min;
		if (pitchLag <= baseMin + 2)
			index = pitchLag - baseMin;
		else if (pitchLag <= baseMin + 6)
			index = (pitchLag - baseMin - 3) * 3 + pitchFrac + 3;
		else
			index = pitchLag - baseMin + 6;
	}

	return index;
}

void g729CorrXy2(const float *target, const float *filtPitch, const float *filtCode, float *gCoeff)
{
	float codeEnergy = 0.01f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i += 2)
		codeEnergy += filtCode[i + 1] * filtCode[i + 1] + filtCode[i] * filtCode[i];
	gCoeff[2] = codeEnergy;

	float targetCode = 0.01f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		targetCode += target[i] * filtCode[i];
	gCoeff[3] = -2.0f * targetCode;

	float pitchCode = 0.01f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		pitchCode += filtPitch[i] * filtCode[i];
	gCoeff[4] = 2.0f * pitchCode;
}

void g729CorH(const float *impulse, const float *target, float *corrOut)
{
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		float accEven = 0.0f;
		float accOdd = 0.0f;
		int32_t rem = G729_SUBFRAME_LEN - i;
		int32_t limit = rem & ~1;
		int32_t j;

		for (j = 0; j < limit; j += 2) {
			accEven += impulse[j] * target[i + j];
			accOdd += impulse[j + 1] * target[i + j + 1];
		}
		for (; j < rem; j++)
			accEven += impulse[j] * target[i + j];
		corrOut[i] = accEven + accOdd;
	}
}

void g729DecLag3(int32_t index, int32_t pitMin, int32_t pitMax, int32_t subfr,
                 int32_t *pitchLag, int32_t *pitchFrac, int32_t rateFlag)
{
	if (subfr == 0) {
		if (index < 197) {
			int32_t lag = (index + 2) / 3 + 19;
			*pitchLag = lag;
			*pitchFrac = index - lag * 3 + 58;
		} else {
			*pitchLag = index - 112;
			*pitchFrac = 0;
		}
		return;
	}

	int32_t lo = *pitchLag - 5;
	if (lo < pitMin)
		lo = pitMin;
	if (lo + 9 > pitMax)
		lo = pitMax - 9;

	if (rateFlag != 0) {
		int32_t delta = (index + 2) / 3 - 1;
		*pitchLag = delta + lo;
		*pitchFrac = index - 2 - delta * 3;
	} else {
		int32_t masked = index & 15;
		if (masked <= 3) {
			*pitchLag = lo + masked;
			*pitchFrac = 0;
		} else if (masked <= 11) {
			*pitchFrac = masked % 3;
			*pitchLag = (masked - *pitchFrac) / 3 + lo + 2;
			if (*pitchFrac == 2) {
				*pitchFrac = -1;
				(*pitchLag)++;
			}
		} else {
			*pitchLag = lo + masked - 6;
			*pitchFrac = 0;
		}
	}
}

void g729LspDecwReset(float freqPrev[G729_MA_NP][G729_LPC_ORDER], float *prevLsp, int32_t *prevMa)
{
	for (int32_t k = 0; k < G729_MA_NP; k++) {
		for (int32_t j = 0; j < G729_LPC_ORDER; j++)
			freqPrev[k][j] = g_g729FreqPrevReset[j];
	}
	*prevMa = 0;
	for (int32_t j = 0; j < G729_LPC_ORDER; j++)
		prevLsp[j] = g_g729FreqPrevReset[j];
}

void g729Autocorr(const float *samples, float *corr)
{
	float windowed[G729_LPC_WINDOW_LEN];

	for (int32_t i = 0; i < G729_LPC_WINDOW_LEN; i += 8) {
		windowed[i] = samples[i] * g_g729HamWindow[i];
		windowed[i + 1] = samples[i + 1] * g_g729HamWindow[i + 1];
		windowed[i + 2] = samples[i + 2] * g_g729HamWindow[i + 2];
		windowed[i + 3] = samples[i + 3] * g_g729HamWindow[i + 3];
		windowed[i + 4] = samples[i + 4] * g_g729HamWindow[i + 4];
		windowed[i + 5] = samples[i + 5] * g_g729HamWindow[i + 5];
		windowed[i + 6] = samples[i + 6] * g_g729HamWindow[i + 6];
		windowed[i + 7] = samples[i + 7] * g_g729HamWindow[i + 7];
	}

	for (uint32_t lag = 0; lag <= 12U; lag++) {
		float accEven = 0.0f;
		float accOdd = 0.0f;
		uint32_t rem = G729_LPC_WINDOW_LEN - lag;
		uint32_t limit = rem & ~1U;
		uint32_t j;

		for (j = 0; j < limit; j += 2) {
			accEven += windowed[j] * windowed[j + lag];
			accOdd += windowed[j + 1] * windowed[j + lag + 1];
		}
		for (; j < rem; j++)
			accEven += windowed[j] * windowed[j + lag];
		corr[lag] = accEven + accOdd;
	}

	if (corr[0] < 1.0f)
		corr[0] = 1.0f;
}

void g729LagWindow(int32_t order, float *corr)
{
	for (int32_t i = 1; i <= order; i++)
		corr[i] *= g_g729LagWindow[i - 1];
}

void g729LagWindowBwd(float *corr)
{
	for (int32_t i = 1; i <= G729_LPC_ORDER_BWD; i++)
		corr[i] *= g_g729LagWindowBwd[i - 1];
	if (corr[0] < 1.0f)
		corr[0] = 1.0f;
}

void g729LspEncwReset(float freqPrev[G729_MA_NP][G729_LPC_ORDER])
{
	for (int32_t k = 0; k < G729_MA_NP; k++) {
		for (int32_t j = 0; j < G729_LPC_ORDER; j++)
			freqPrev[k][j] = g_g729FreqPrevReset[j];
	}
}

__attribute__((noinline))
void g729GetWeigt(const float *lsf, float *weights)
{
	float diff = lsf[1] - 1.1256638f;
	if (diff > 0.0f)
		weights[0] = 1.0f;
	else
		weights[0] = diff * diff * 10.0f + 1.0f;

	for (int32_t i = 1; i < G729_LPC_ORDER - 1; i++) {
		diff = lsf[i + 1] - lsf[i - 1] - 1.0f;
		if (diff > 0.0f)
			weights[i] = 1.0f;
		else
			weights[i] = diff * diff * 10.0f + 1.0f;
	}

	diff = 1.8902655f - lsf[G729_LPC_ORDER - 2];
	if (diff > 0.0f)
		weights[G729_LPC_ORDER - 1] = 1.0f;
	else
		weights[G729_LPC_ORDER - 1] = diff * diff * 10.0f + 1.0f;

	weights[4] *= 1.2f;
	weights[5] *= 1.2f;
}

__attribute__((noinline))
void g729Relspwed(const float *lsp, const float *wegt, float *lspq,
                  const float lspCb1[][G729_LPC_ORDER], const float lspCb2[][G729_LPC_ORDER],
                  const float fg[2][G729_MA_NP][G729_LPC_ORDER],
                  float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                  const float fgSum[2][G729_LPC_ORDER],
                  const float fgSumInv[2][G729_LPC_ORDER],
                  int32_t *codeAna, float *freqCur, G729CngCommonState *cng)
{
	int32_t cand[2];
	int32_t tindex1[2];
	int32_t tindex2[2];
	float tdist[2];
	float rbuf[G729_LPC_ORDER];
	float buf[G729_LPC_ORDER];
	float resStage2[G729_LPC_ORDER];

	for (int32_t mode = 0; mode < 2; mode++) {
		g729LspPrevExtract(lsp, rbuf, fg[mode], freqPrev, fgSumInv[mode]);

		int32_t bestCb1 = 0;
		float bestDist1 = 1.0e38f;
		for (int32_t i = 0; i < 128; i++) {
			float dist = 0.0f;
			for (int32_t j = 0; j < G729_LPC_ORDER; j++) {
				float d = rbuf[j] - lspCb1[i][j];
				dist += d * d;
			}
			if (dist < bestDist1) {
				bestDist1 = dist;
				bestCb1 = i;
			}
		}
		cand[mode] = bestCb1;

		for (int32_t j = 0; j < G729_NC_ORDER; j++)
			resStage2[j] = rbuf[j] - lspCb1[bestCb1][j];

		int32_t bestLow = 0;
		float bestDistLow = 1.0e38f;
		for (int32_t i = 0; i < 32; i++) {
			float dist = 0.0f;
			for (int32_t j = 0; j < G729_NC_ORDER; j++) {
				float d = resStage2[j] - lspCb2[i][j];
				dist += d * d * wegt[j];
			}
			if (dist < bestDistLow) {
				bestDistLow = dist;
				bestLow = i;
			}
		}
		tindex1[mode] = bestLow;

		for (int32_t j = 0; j < G729_NC_ORDER; j++)
			buf[j] = lspCb1[bestCb1][j] + lspCb2[bestLow][j];
		g729LspExpand1(buf, 0.0012f);

		for (int32_t j = G729_NC_ORDER; j < G729_LPC_ORDER; j++)
			resStage2[j] = rbuf[j] - lspCb1[bestCb1][j];

		int32_t bestHigh = 0;
		float bestDistHigh = 1.0e38f;
		for (int32_t i = 0; i < 32; i++) {
			float dist = 0.0f;
			for (int32_t j = G729_NC_ORDER; j < G729_LPC_ORDER; j++) {
				float d = resStage2[j] - lspCb2[i][j];
				dist += d * d * wegt[j];
			}
			if (dist < bestDistHigh) {
				bestDistHigh = dist;
				bestHigh = i;
			}
		}
		tindex2[mode] = bestHigh;

		for (int32_t j = G729_NC_ORDER; j < G729_LPC_ORDER; j++)
			buf[j] = lspCb1[bestCb1][j] + lspCb2[bestHigh][j];
		g729LspExpand2(buf, 0.0012f);
		g729LspExpand12(buf, 0.0006f);

		float totalDist = 0.0f;
		for (int32_t j = 0; j < G729_LPC_ORDER; j++) {
			float d = (buf[j] - rbuf[j]) * fgSum[mode][j];
			totalDist += d * d * wegt[j];
		}
		tdist[mode] = totalDist;
	}

	int32_t modeIndex = (tdist[1] < tdist[0]) ? 1 : 0;
	codeAna[0] = (modeIndex << 7) | cand[modeIndex];
	codeAna[1] = (tindex1[modeIndex] << 5) | tindex2[modeIndex];

	g729LspGetQuant(lspCb1, lspCb2, cand[modeIndex], tindex1[modeIndex], tindex2[modeIndex],
	                fg[modeIndex], freqPrev, lspq, fgSum[modeIndex], freqCur, cng);
}

void g729LspQuaCs(const float *flspIn, float *lspqOut, int32_t *code,
                  float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                  float *freqCur, G729CngCommonState *cng)
{
	float wegt[G729_LPC_ORDER];

	g729GetWeigt(flspIn, wegt);
	g729Relspwed(flspIn, wegt, lspqOut, g_g729LspCb1, g_g729LspCb2,
	             g_g729MaPred, freqPrev, g_g729MaPredSum, g_g729MaPredSumInv,
	             code, freqCur, cng);
}

void g729QuaLsp(const float *lsp, float *lspQ, int32_t *ana,
                float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                float *freqCur, G729CngCommonState *cng)
{
	float lsf[G729_LPC_ORDER];
	float lsfQ[G729_LPC_ORDER];
	float wegt[G729_LPC_ORDER];

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lsf[i] = g729Acosf(lsp[i]);

	g729GetWeigt(lsf, wegt);
	g729Relspwed(lsf, wegt, lsfQ, g_g729LspCb1, g_g729LspCb2,
	             g_g729MaPred, freqPrev, g_g729MaPredSum, g_g729MaPredSumInv,
	             ana, freqCur, cng);

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspQ[i] = g729Cosf(lsfQ[i]);
}
