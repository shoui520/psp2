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

G729_VFP float g729Gpitch(const float *target, const float *filtered, float *gCoeff, int32_t length)
{
	const float *y = filtered;
	const float *x = target;
	float xyEven = 0.0f;
	float xyOdd = 0.0f;
	for (int32_t i = 0; i < length; i += 2) {
		xyEven += y[0] * x[0];
		xyOdd += y[1] * x[1];
		y += 2;
		x += 2;
	}
	float xy = xyEven + xyOdd;

	float yyEven = 0.01f;
	float yyOdd = 0.0f;
	y = filtered;
	for (int32_t i = 0; i < length; i += 2) {
		yyEven += y[0] * y[0];
		yyOdd += y[1] * y[1];
		y += 2;
	}
	float yy = yyEven + yyOdd;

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
