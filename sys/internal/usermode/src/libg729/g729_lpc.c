#include "g729_internal.h"

static inline float g729ChebEval(float gridX, const float *poly)
{
	float twoX = gridX + gridX;
	float cheb4 = twoX + poly[1];
	float cheb3 = twoX * cheb4 - 1.0f + poly[2];
	float cheb2 = twoX * cheb3 - cheb4 + poly[3];
	float cheb1 = twoX * cheb2 - cheb3 + poly[4];
	return gridX * cheb1 - cheb2 + 0.5f * poly[5];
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

G729_VFP float g729Levinson(int32_t order, float *autoCorr, float *lpcOut, float *reflCoef,
                            float *oldLpc, float *oldReflCoef)
{
	if (autoCorr[1] > autoCorr[0])
		autoCorr[1] = autoCorr[0];
	reflCoef[0] = -autoCorr[1] / autoCorr[0];
	lpcOut[0] = 1.0f;
	lpcOut[1] = reflCoef[0];
	float err = autoCorr[0] + reflCoef[0] * autoCorr[1];

	for (int32_t stage = 2; stage <= order; stage++) {
		float sum = 0.0f;
		for (int32_t j = 0; j < stage; j++)
			sum += lpcOut[j] * autoCorr[stage - j];

		if (err == 0.0f) {
			reflCoef[stage - 1] = 1.0f;
			for (int32_t j = 0; j <= order; j++)
				lpcOut[j] = oldLpc[j];
			reflCoef[0] = oldReflCoef[0];
			reflCoef[1] = oldReflCoef[1];
			return 0.001f;
		}

		float kStage = -sum / err;
		reflCoef[stage - 1] = kStage;
		if (g729Fabsf(kStage) > 0.999451f) {
			for (int32_t j = 0; j <= order; j++)
				lpcOut[j] = oldLpc[j];
			reflCoef[0] = oldReflCoef[0];
			reflCoef[1] = oldReflCoef[1];
			return err;
		}

		int32_t half = stage >> 1;
		for (int32_t j = 1; j <= half; j++) {
			float lo = lpcOut[j];
			float hi = lpcOut[stage - j];
			lpcOut[j] = lo + kStage * hi;
			lpcOut[stage - j] = hi + kStage * lo;
		}
		lpcOut[stage] = kStage;
		err += sum * kStage;
		if (err <= 0.0f)
			err = 0.001f;
	}

	for (int32_t j = 0; j <= order; j++)
		oldLpc[j] = lpcOut[j];
	oldReflCoef[0] = reflCoef[0];
	oldReflCoef[1] = reflCoef[1];
	return err;
}

void g729AzLsp(const float *lpc, float *lspOut, const float *oldLsp)
{
	float polyEven[6];
	float polyOdd[6];

	polyEven[0] = 1.0f;
	polyOdd[0] = 1.0f;
	for (int32_t i = 1; i <= G729_NC_ORDER; i++) {
		polyEven[i] = lpc[i] + lpc[G729_LPC_ORDER + 1 - i] - polyEven[i - 1];
		polyOdd[i] = lpc[i] - lpc[G729_LPC_ORDER + 1 - i] + polyOdd[i - 1];
	}

	int32_t numRoots = 0;
	int32_t polySel = 0;
	const float *curPoly = polyEven;
	float xLow = g_g729ChebGrid[0];
	float yLow = g729ChebEval(xLow, curPoly);
	int32_t gridIdx = 0;

	while (numRoots < G729_LPC_ORDER && gridIdx < 60) {
		gridIdx++;
		float xHigh = xLow;
		float yHigh = yLow;
		xLow = g_g729ChebGrid[gridIdx];
		yLow = g729ChebEval(xLow, curPoly);

		if (yLow * yHigh <= 0.0f) {
			for (int32_t step = 0; step < 4; step++) {
				float xMid = 0.5f * (xLow + xHigh);
				float yMid = g729ChebEval(xMid, curPoly);
				if (yMid * yLow <= 0.0f) {
					xHigh = xMid;
					yHigh = yMid;
				} else {
					xLow = xMid;
					yLow = yMid;
				}
			}
			float root = xLow - yLow * (xHigh - xLow) / (yHigh - yLow);
			lspOut[numRoots++] = root;
			polySel = 1 - polySel;
			curPoly = (polySel != 0) ? polyOdd : polyEven;
			xLow = root;
			yLow = g729ChebEval(xLow, curPoly);
		}
	}

	if (numRoots < G729_LPC_ORDER) {
		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			lspOut[i] = oldLsp[i];
	}
}
