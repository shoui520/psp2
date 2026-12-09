#include "g729_internal.h"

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
