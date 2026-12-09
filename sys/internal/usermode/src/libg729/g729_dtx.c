#include "g729_internal.h"

static inline void g729CalcAutoFilter(const float *lpc, float *autoOut)
{
	float ener = 0.0f;
	for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
		ener += lpc[i] * lpc[i];
	autoOut[0] = ener;

	for (int32_t lag = 1; lag <= G729_LPC_ORDER; lag++) {
		float sum = 0.0f;
		for (int32_t i = 0; i <= G729_LPC_ORDER - lag; i++)
			sum += lpc[i] * lpc[i + lag];
		autoOut[lag] = 2.0f * sum;
	}
}

__attribute__((noinline))
void g729InitCodCng(G729CoderState *coder)
{
	for (int32_t i = 0; i < 33; i++)
		coder->cngSumAcf[i] = 0.0f;
	for (int32_t i = 0; i < 22; i++)
		coder->cngAcf[i] = 0.0f;
	coder->cngCurGain = 0.0f;
	coder->cngEner[0] = 0.0f;
	coder->cngEner[1] = 0.0f;
	coder->cngNbSumacf = 0;
	coder->cngFlagChange = 0;
}

__attribute__((noinline))
void g729CodCng(float *exc, int32_t pastVad, float *lspOldQ, float *oldAFwd, float *oldRcFwd,
                float *aqT, int32_t *ana, float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                uint16_t *seed, G729CoderState *coder)
{
	float curAcf[G729_LPC_ORDER + 1];
	float sumAcf[G729_LPC_ORDER + 1];
	float lpcCur[G729_LPC_ORDER + 1];
	float rcCur[G729_LPC_ORDER + 1];
	float rcSum[G729_LPC_ORDER];
	float lspNew[G729_LPC_ORDER];
	float enerq;
	int32_t gainIdx;

	coder->cngEner[1] = coder->cngEner[0];
	for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
		curAcf[i] = coder->cngAcf[i] + coder->cngAcf[i + 11];

	if (curAcf[0] == 0.0f) {
		coder->cngEner[0] = 0.0f;
	} else {
		coder->cngEner[0] = g729Levinson(G729_LPC_ORDER, curAcf, lpcCur, rcCur, oldAFwd, oldRcFwd);
	}

	if (pastVad != 0) {
		ana[0] = 1;
		coder->cngCountFr = 0;
		coder->cngNbCuracf = 1;
		g729QuaSidGain(coder->cngEner, 1, &enerq, &gainIdx);
	} else {
		coder->cngNbCuracf++;
		if (coder->cngNbCuracf > 2)
			coder->cngNbCuracf = 2;
		g729QuaSidGain(coder->cngEner, coder->cngNbCuracf, &enerq, &gainIdx);

		float itakura = 0.0f;
		for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
			itakura += curAcf[i] * coder->rCur[i];
		if (itakura > coder->cngEner[0] * 1.1481628f)
			coder->cngFlagChange = 1;
		if (g729Fabsf(coder->cngPrevEner - enerq) > 2.0f)
			coder->cngFlagChange = 1;

		coder->cngCountFr++;
		if (coder->cngCountFr < 3) {
			ana[0] = 0;
		} else {
			ana[0] = (coder->cngFlagChange != 0) ? 1 : 0;
			coder->cngCountFr = 3;
		}
	}

	if (ana[0] == 1) {
		coder->cngCountFr = 0;
		coder->cngFlagChange = 0;

		for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
			sumAcf[i] = coder->cngSumAcf[i] + coder->cngSumAcf[i + 11] + coder->cngSumAcf[i + 22];

		if (sumAcf[0] == 0.0f) {
			coder->aSid[0] = 1.0f;
			for (int32_t i = 1; i <= G729_LPC_ORDER; i++)
				coder->aSid[i] = 0.0f;
		} else {
			g729Levinson(G729_LPC_ORDER, sumAcf, coder->aSid, rcSum, oldAFwd, oldRcFwd);
		}

		g729CalcAutoFilter(coder->aSid, coder->rCur);

		float itakuraSum = 0.0f;
		for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
			itakuraSum += curAcf[i] * coder->rCur[i];

		const float *lpcSel = coder->aSid;
		if (itakuraSum > coder->cngEner[0] * 1.0966465f) {
			g729CalcAutoFilter(lpcCur, coder->rCur);
			lpcSel = lpcCur;
		}

		g729AzLsp(lpcSel, lspNew, lspOldQ);
		g729SidLspQuant(lspNew, coder->lspSidQ, freqPrev, &ana[1], coder);

		coder->cngPrevEner = enerq;
		ana[4] = gainIdx;
		coder->cngSidGain = g_g729TabSidGain[gainIdx];
	}

	if (pastVad != 0)
		coder->cngCurGain = coder->cngSidGain;
	else
		coder->cngCurGain = coder->cngCurGain * 0.875f + coder->cngSidGain * 0.125f;

	g729CalcExcRand(coder->cngCurGain, exc, seed, 1, &coder->cngCommon);
	g729IntQlpc(lspOldQ, coder->lspSidQ, aqT);
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspOldQ[i] = coder->lspSidQ[i];

	if (coder->cngNbSumacf == 0) {
		for (int32_t i = 32; i >= 11; i--)
			coder->cngSumAcf[i] = coder->cngSumAcf[i - 11];
		for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
			coder->cngSumAcf[i] = coder->cngAcf[i] + coder->cngAcf[i + 11];
	}
}

__attribute__((noinline))
void g729UpdateCng(const float *rAuto, int32_t vad, G729CoderState *coder)
{
	for (int32_t i = 21; i >= 11; i--)
		coder->cngAcf[i] = coder->cngAcf[i - 11];
	for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
		coder->cngAcf[i] = rAuto[i];

	coder->cngNbSumacf++;
	if (coder->cngNbSumacf == 2) {
		coder->cngNbSumacf = 0;
		if (vad != 0) {
			float *src = &coder->cngSumAcf[21];
			float *dst = &coder->cngSumAcf[32];
			for (int32_t i = 0; i < 22; i++)
				*dst-- = *src--;
			for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
				coder->cngSumAcf[i] = 0.0f;
			for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
				coder->cngSumAcf[i] = coder->cngSumAcf[i] + coder->cngAcf[i];
			for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
				coder->cngSumAcf[i] = coder->cngAcf[G729_LPC_ORDER + 1 + i] + coder->cngSumAcf[i];
		}
	}
}
