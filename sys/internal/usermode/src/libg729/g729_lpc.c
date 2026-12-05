#include "g729_internal.h"

void g729Convolve(const float *vecA, const float *vecB, float *out, uint32_t length)
{
	for (uint32_t n = 0; n < length; n++) {
		float accEven = 0.0f;
		float accOdd = 0.0f;
		uint32_t limit = n & ~1U;
		uint32_t i;

		for (i = 0; i < limit; i += 2) {
			accEven += vecA[i] * vecB[n - i];
			accOdd += vecA[i + 1] * vecB[n - i - 1];
		}
		for (; i <= n; i++)
			accEven += vecA[i] * vecB[n - i];
		out[n] = accEven + accOdd;
	}
}

void g729SynFilt(uint32_t order, const float *lpc, const float *exc, float *synth, uint32_t length, float *mem, int32_t update)
{
	float work[G729_SUBFRAME_LEN + G729_LPC_ORDER_BWD];

	for (uint32_t i = 0; i < order; i++)
		work[i] = mem[i];

	for (uint32_t i = 0; i < length; i++) {
		float accEven = exc[i];
		float accOdd = 0.0f;

		for (uint32_t j = 0; j < order; j += 2) {
			accEven -= lpc[j + 1] * work[order + i - j - 1];
			accOdd -= lpc[j + 2] * work[order + i - j - 2];
		}
		float sample = accEven + accOdd;
		work[order + i] = sample;
		synth[i] = sample;
	}

	if (update != 0) {
		for (uint32_t i = 0; i < order; i++)
			mem[i] = work[length + i];
	}
}

void g729Residu40(uint32_t order, const float *lpc, const float *speech, float *residual)
{
	uint32_t quadCount = order >> 2;
	uint32_t tailCount = order & 3U;

	for (int32_t i = 0; i < 10; i++) {
		float acc0 = speech[i];
		float acc1 = speech[i + 10];
		float acc2 = speech[i + 20];
		float acc3 = speech[i + 30];
		const float *coef = &lpc[1];
		const float *sp0 = &speech[i - 1];
		const float *sp1 = &speech[i + 9];
		const float *sp2 = &speech[i + 19];
		const float *sp3 = &speech[i + 29];

		for (uint32_t q = 0; q < quadCount; q++) {
			float tap0 = coef[0];
			float tap1 = coef[1];
			float tap2 = coef[2];
			float tap3 = coef[3];
			acc0 += tap0 * sp0[0] + tap1 * sp0[-1] + tap2 * sp0[-2] + tap3 * sp0[-3];
			acc1 += tap0 * sp1[0] + tap1 * sp1[-1] + tap2 * sp1[-2] + tap3 * sp1[-3];
			acc2 += tap0 * sp2[0] + tap1 * sp2[-1] + tap2 * sp2[-2] + tap3 * sp2[-3];
			acc3 += tap0 * sp3[0] + tap1 * sp3[-1] + tap2 * sp3[-2] + tap3 * sp3[-3];
			coef += 4;
			sp0 -= 4;
			sp1 -= 4;
			sp2 -= 4;
			sp3 -= 4;
		}
		for (uint32_t r = 0; r < tailCount; r++) {
			float c = *coef++;
			acc0 += c * *sp0--;
			acc1 += c * *sp1--;
			acc2 += c * *sp2--;
			acc3 += c * *sp3--;
		}
		residual[i] = acc0;
		residual[i + 10] = acc1;
		residual[i + 20] = acc2;
		residual[i + 30] = acc3;
	}
}

void g729Residu80(uint32_t order, const float *lpc, const float *speech, float *residual)
{
	uint32_t quadCount = order >> 2;
	uint32_t tailCount = order & 3U;

	for (int32_t i = 0; i < 20; i++) {
		float acc0 = speech[i];
		float acc1 = speech[i + 20];
		float acc2 = speech[i + 40];
		float acc3 = speech[i + 60];
		const float *coef = &lpc[1];
		const float *sp0 = &speech[i - 1];
		const float *sp1 = &speech[i + 19];
		const float *sp2 = &speech[i + 39];
		const float *sp3 = &speech[i + 59];

		for (uint32_t q = 0; q < quadCount; q++) {
			float tap0 = coef[0];
			float tap1 = coef[1];
			float tap2 = coef[2];
			float tap3 = coef[3];
			acc0 += tap0 * sp0[0] + tap1 * sp0[-1] + tap2 * sp0[-2] + tap3 * sp0[-3];
			acc1 += tap0 * sp1[0] + tap1 * sp1[-1] + tap2 * sp1[-2] + tap3 * sp1[-3];
			acc2 += tap0 * sp2[0] + tap1 * sp2[-1] + tap2 * sp2[-2] + tap3 * sp2[-3];
			acc3 += tap0 * sp3[0] + tap1 * sp3[-1] + tap2 * sp3[-2] + tap3 * sp3[-3];
			coef += 4;
			sp0 -= 4;
			sp1 -= 4;
			sp2 -= 4;
			sp3 -= 4;
		}
		for (uint32_t r = 0; r < tailCount; r++) {
			float c = *coef++;
			acc0 += c * *sp0--;
			acc1 += c * *sp1--;
			acc2 += c * *sp2--;
			acc3 += c * *sp3--;
		}
		residual[i] = acc0;
		residual[i + 20] = acc1;
		residual[i + 40] = acc2;
		residual[i + 60] = acc3;
	}
}

__attribute__((noinline))
void g729GetLspPol(const float *lsp, float *poly)
{
	poly[0] = 1.0f;
	poly[1] = -2.0f * lsp[0];
	lsp += 2;
	float *f = &poly[2];

	for (int32_t i = 2; i <= G729_NC_ORDER; i++) {
		float b = -2.0f * (*lsp);
		*f = b * f[-1] + 2.0f * f[-2];
		for (int32_t j = i - 1; j > 1; j--)
			poly[j] += b * poly[j - 1] + poly[j - 2];
		poly[1] += b;
		f++;
		lsp += 2;
	}
}

__attribute__((noinline))
void g729LspAz(const float *lsp, float *lpc)
{
	float evenPoly[G729_NC_ORDER + 1];
	float oddPoly[G729_NC_ORDER + 1];

	g729GetLspPol(&lsp[0], evenPoly);
	g729GetLspPol(&lsp[1], oddPoly);

	for (int32_t i = G729_NC_ORDER; i > 0; i--) {
		evenPoly[i] += evenPoly[i - 1];
		oddPoly[i] -= oddPoly[i - 1];
	}

	lpc[0] = 1.0f;
	for (int32_t i = 1, j = G729_LPC_ORDER; i <= G729_NC_ORDER; i++, j--) {
		lpc[i] = 0.5f * (evenPoly[i] + oddPoly[i]);
		lpc[j] = 0.5f * (evenPoly[i] - oddPoly[i]);
	}
}

void g729LspLsf(const float *lsp, float *lsf, int32_t order)
{
	for (int32_t i = 0; i < order; i++)
		lsf[i] = g729Acosf(lsp[i]);
}

G729_VFP void g729WeightAz(const float *lpc, float gamma, uint32_t order, float *weighted)
{
	weighted[0] = lpc[0];
	float fac = gamma;
	for (uint32_t i = 1; i < order; i++) {
		weighted[i] = fac * lpc[i];
		fac *= gamma;
	}
	weighted[order] = fac * lpc[order];
}

void g729IntQlpc(const float *lspOld, const float *lspNew, float *azBoth)
{
	float lspMid[G729_LPC_ORDER];

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspMid[i] = 0.5f * (lspOld[i] + lspNew[i]);

	g729LspAz(lspMid, &azBoth[0]);
	g729LspAz(lspNew, &azBoth[G729_LPC_ORDER + 1]);
}

void g729IntLpc(const float *lspOld, const float *lspNew, float *lsfInt, float *lsfNew, float *azBoth)
{
	float lspMid[G729_LPC_ORDER];

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspMid[i] = 0.5f * (lspOld[i] + lspNew[i]);

	g729LspAz(lspMid, azBoth);
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lsfInt[i] = g729Acosf(lspMid[i]);
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lsfNew[i] = g729Acosf(lspNew[i]);
}

G729_VFP void g729LspExpand1(float *buf, float gap)
{
	for (int32_t j = 1; j < G729_NC_ORDER; j++) {
		float diff = (buf[j - 1] - buf[j] + gap) * 0.5f;
		if (diff > 0.0f) {
			buf[j - 1] -= diff;
			buf[j] += diff;
		}
	}
}

G729_VFP void g729LspExpand2(float *buf, float gap)
{
	for (int32_t j = G729_NC_ORDER; j < G729_LPC_ORDER; j++) {
		float diff = (buf[j - 1] - buf[j] + gap) * 0.5f;
		if (diff > 0.0f) {
			buf[j - 1] -= diff;
			buf[j] += diff;
		}
	}
}

G729_VFP void g729LspExpand12(float *buf, float gap)
{
	for (int32_t j = 1; j < G729_LPC_ORDER; j++) {
		float diff = (buf[j - 1] - buf[j] + gap) * 0.5f;
		if (diff > 0.0f) {
			buf[j - 1] -= diff;
			buf[j] += diff;
		}
	}
}

__attribute__((noinline))
void g729LspPrevCompose(const float *lspEle, float *lsp, const float fg[G729_MA_NP][G729_LPC_ORDER],
                        const float freqPrev[G729_MA_NP][G729_LPC_ORDER], const float *fgSum)
{
	for (int32_t j = 0; j < G729_LPC_ORDER; j++) {
		lsp[j] = lspEle[j] * fgSum[j];
		for (int32_t k = 0; k < G729_MA_NP; k++)
			lsp[j] += freqPrev[k][j] * fg[k][j];
	}
}

void g729LspPrevExtract(const float *lsp, float *lspEle, const float fg[G729_MA_NP][G729_LPC_ORDER],
                        const float freqPrev[G729_MA_NP][G729_LPC_ORDER], const float *fgSumInv)
{
	for (int32_t j = 0; j < G729_LPC_ORDER; j++) {
		float acc = lsp[j];
		for (int32_t k = 0; k < G729_MA_NP; k++)
			acc -= freqPrev[k][j] * fg[k][j];
		lspEle[j] = acc * fgSumInv[j];
	}
}

void g729LspPrevUpdate(const float *lspEle, float freqPrev[G729_MA_NP][G729_LPC_ORDER])
{
	for (int32_t k = G729_MA_NP - 1; k > 0; k--) {
		for (int32_t j = 0; j < G729_LPC_ORDER; j++)
			freqPrev[k][j] = freqPrev[k - 1][j];
	}
	for (int32_t j = 0; j < G729_LPC_ORDER; j++)
		freqPrev[0][j] = lspEle[j];
}

__attribute__((noinline))
void g729LspStability(float *buf, G729CngCommonState *cng)
{
	for (int32_t j = 0; j < G729_LPC_ORDER - 1; j++) {
		if (buf[j + 1] - buf[j] < 0.0f) {
			float tmp = buf[j + 1];
			buf[j + 1] = buf[j];
			buf[j] = tmp;
		}
	}

	if (buf[0] < 0.005f) {
		buf[0] = 0.005f;
		cng->internalError = 101;
	}

	for (int32_t j = 0; j < G729_LPC_ORDER - 1; j++) {
		if (buf[j + 1] - buf[j] < 0.0392f)
			buf[j + 1] = buf[j] + 0.0392f;
	}

	if (buf[G729_LPC_ORDER - 1] > 3.135f) {
		buf[G729_LPC_ORDER - 1] = 3.135f;
		cng->internalError = 102;
	}
}

void g729LspGetQuant(const float lspCb1[][G729_LPC_ORDER], const float lspCb2[][G729_LPC_ORDER],
                     int32_t code0, int32_t code1, int32_t code2,
                     const float fg[G729_MA_NP][G729_LPC_ORDER],
                     const float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                     float *lspQ, const float *fgSum, float *lspEleOut, G729CngCommonState *cng)
{
	float buf[G729_LPC_ORDER];

	for (int32_t j = 0; j < G729_NC_ORDER; j++)
		buf[j] = lspCb1[code0][j] + lspCb2[code1][j];
	for (int32_t j = G729_NC_ORDER; j < G729_LPC_ORDER; j++)
		buf[j] = lspCb1[code0][j] + lspCb2[code2][j];

	for (int32_t j = 1; j < G729_LPC_ORDER; j++) {
		float diff = (buf[j - 1] - buf[j] + 0.0012f) * 0.5f;
		if (diff > 0.0f) {
			buf[j - 1] -= diff;
			buf[j] += diff;
		}
	}
	for (int32_t j = 1; j < G729_LPC_ORDER; j++) {
		float diff = (buf[j - 1] - buf[j] + 0.0006f) * 0.5f;
		if (diff > 0.0f) {
			buf[j - 1] -= diff;
			buf[j] += diff;
		}
	}

	g729LspPrevCompose(buf, lspQ, fg, freqPrev, fgSum);
	for (int32_t j = 0; j < G729_LPC_ORDER; j++)
		lspEleOut[j] = buf[j];
	g729LspStability(lspQ, cng);
}

void g729PredLt3(float *exc, int32_t pitchLag, int32_t pitchFrac, int32_t subfrLen)
{
	const float *srcBase = &exc[-pitchLag];
	int32_t fracIdx = -pitchFrac;

	if (fracIdx < 0) {
		fracIdx += 3;
		srcBase--;
	}

	for (int32_t j = 0; j < subfrLen; j++) {
		const float *xFwd = &srcBase[j];
		const float *xBwd = &srcBase[j + 1];
		const float *cFwd = &g_g729Inter3L[fracIdx];
		const float *cBwd = &g_g729Inter3L[3 - fracIdx];
		float accFwd = 0.0f;
		float accBwd = 0.0f;

		for (int32_t k = 0; k < 10; k++) {
			accFwd += xFwd[-k] * cFwd[3 * k];
			accBwd += xBwd[k] * cBwd[3 * k];
		}
		exc[j] = accFwd + accBwd;
	}
}

void g729DLsp(const int32_t *prm, float *lspQ, int32_t eraseFlag,
              float freqPrev[G729_MA_NP][G729_LPC_ORDER], float *prevLsp, int32_t *prevMa,
              G729CngCommonState *cng)
{
	float lspEle[G729_LPC_ORDER];

	if (eraseFlag != 0) {
		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			lspQ[i] = prevLsp[i];
		g729LspPrevExtract(prevLsp, lspEle, g_g729MaPred[*prevMa], freqPrev, g_g729MaPredSumInv[*prevMa]);
	} else {
		int32_t modeIndex = (prm[0] >> 7) & 1;
		int32_t code0 = prm[0] & 0x7F;
		int32_t code1 = (prm[1] >> 5) & 0x1F;
		int32_t code2 = prm[1] & 0x1F;

		g729LspGetQuant(g_g729LspCb1, g_g729LspCb2, code0, code1, code2,
		                g_g729MaPred[modeIndex], freqPrev, lspQ, g_g729MaPredSum[modeIndex],
		                lspEle, cng);
		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			prevLsp[i] = lspQ[i];
		*prevMa = modeIndex;
	}

	g729LspPrevUpdate(lspEle, freqPrev);
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspQ[i] = g729Cosf(lspQ[i]);
}

G729_VFP float g729Levinson(int32_t order, float *autoCorr, float *lpcOut, float *reflCoef,
                            float *oldLpc, float *oldReflCoef)
{
	float corr0 = autoCorr[0];
	float corr1 = autoCorr[1];

	if (corr1 > corr0) {
		corr1 = corr0;
		autoCorr[1] = corr0;
	}
	reflCoef[0] = -corr1 / corr0;
	lpcOut[0] = 1.0f;
	lpcOut[1] = reflCoef[0];
	float err = corr0 + reflCoef[0] * corr1;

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

static inline float g729ChebEval(float gridX, const float *poly)
{
	float twoX = gridX + gridX;
	float cheb4 = twoX + poly[1];
	float cheb3 = twoX * cheb4 - 1.0f + poly[2];
	float cheb2 = twoX * cheb3 - cheb4 + poly[3];
	float cheb1 = twoX * cheb2 - cheb3 + poly[4];
	return gridX * cheb1 - cheb2 + 0.5f * poly[5];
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
