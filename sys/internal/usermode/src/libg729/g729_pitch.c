#include "g729_internal.h"

G729_VFP float g729Gpitch(const float *target, const float *filtered, float *gCoeff, int32_t length)
{
	if (length <= 0) {
		gCoeff[0] = 0.01f;
		gCoeff[1] = 0.01f;
		return 0.0f;
	}

	float xyEven = 0.0f;
	float xyOdd = 0.0f;
	for (int32_t i = 0; i < length; i += 2) {
		xyEven += filtered[i] * target[i];
		xyOdd += filtered[i + 1] * target[i + 1];
	}
	float xy = xyEven + xyOdd;

	float yyEven = 0.0f;
	float yyOdd = 0.0f;
	for (int32_t i = 0; i < length; i += 2) {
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
		return index;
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
			int32_t q = masked / 3;
			*pitchFrac = masked - q * 3;
			*pitchLag = q + lo + 2;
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
