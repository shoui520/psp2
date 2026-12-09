#include "g729_internal.h"

__attribute__((noinline))
void g729SidLspQuant(const float *lsp, float *lspQ, float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                     int32_t *ana, G729CoderState *coder)
{
	float lsf[G729_LPC_ORDER];
	float lsfQ[G729_LPC_ORDER];
	float weight[G729_LPC_ORDER];
	float residMode[2][G729_LPC_ORDER];
	float distStage1[2][32];
	float minDistStage1[4];
	int32_t candMode[4];
	int32_t candCb1[4];
	float residCand[4][G729_LPC_ORDER];
	float distStage2[4][16];
	float lspEle[G729_LPC_ORDER];

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lsf[i] = g729Acosf(lsp[i]);

	if (lsf[0] < 0.005f)
		lsf[0] = 0.005f;
	for (int32_t i = 0; i < G729_LPC_ORDER - 1; i++) {
		if (lsf[i + 1] - lsf[i] < 0.0784f)
			lsf[i + 1] = lsf[i] + 0.0784f;
	}
	if (lsf[G729_LPC_ORDER - 1] > 3.135f)
		lsf[G729_LPC_ORDER - 1] = 3.135f;
	if (lsf[G729_LPC_ORDER - 2] > lsf[G729_LPC_ORDER - 1])
		lsf[G729_LPC_ORDER - 2] = lsf[G729_LPC_ORDER - 1] - 0.0392f;

	g729GetWeigt(lsf, weight);

	for (int32_t mode = 0; mode < 2; mode++) {
		g729LspPrevExtract(lsf, residMode[mode], g_g729MaPredSid[mode], freqPrev,
		                   g_g729MaPredSumInvSid[mode]);
	}

	for (int32_t mode = 0; mode < 2; mode++) {
		for (int32_t i = 0; i < 32; i++) {
			const float *cbEntry = g_g729LspCb1[g_g729PtrTab1[i]];
			float dist = 0.0f;
			for (int32_t j = 0; j < G729_LPC_ORDER; j++) {
				float delta = residMode[mode][j] - cbEntry[j];
				dist += delta * delta;
			}
			distStage1[mode][i] = dist * g_g729SidModeWeight[mode];
		}
	}

	for (int32_t k = 0; k < 4; k++) {
		minDistStage1[k] = 1.0e38f;
		candMode[k] = 0;
		candCb1[k] = 0;
		for (int32_t mode = 0; mode < 2; mode++) {
			for (int32_t i = 0; i < 32; i++) {
				if (distStage1[mode][i] < minDistStage1[k]) {
					minDistStage1[k] = distStage1[mode][i];
					candMode[k] = mode;
					candCb1[k] = i;
				}
			}
		}
		distStage1[candMode[k]][candCb1[k]] = 1.0e38f;
	}

	for (int32_t k = 0; k < 4; k++) {
		int32_t mode = candMode[k];
		const float *cbEntry = g_g729LspCb1[g_g729PtrTab1[candCb1[k]]];
		for (int32_t j = 0; j < G729_LPC_ORDER; j++)
			residCand[k][j] = residMode[mode][j] - cbEntry[j];
	}

	for (int32_t k = 0; k < 4; k++) {
		const float *fgSum = g_g729MaPredSumSid[candMode[k]];
		for (int32_t i = 0; i < 16; i++) {
			const float *cbLow = g_g729LspCb2[g_g729PtrTab2[0][i]];
			const float *cbHigh = g_g729LspCb2[g_g729PtrTab2[1][i]];
			float dist = 0.0f;
			for (int32_t j = 0; j < G729_NC_ORDER; j++) {
				float delta = residCand[k][j] - cbLow[j];
				dist += (fgSum[j] * fgSum[j] * weight[j]) * delta * delta;
			}
			for (int32_t j = G729_NC_ORDER; j < G729_LPC_ORDER; j++) {
				float delta = residCand[k][j] - cbHigh[j];
				dist += (fgSum[j] * fgSum[j] * weight[j]) * delta * delta;
			}
			distStage2[k][i] = dist;
		}
	}

	float bestDist = 1.0e38f;
	int32_t bestCand = 0;
	int32_t bestStage2 = 0;
	for (int32_t k = 0; k < 4; k++) {
		for (int32_t i = 0; i < 16; i++) {
			if (distStage2[k][i] < bestDist) {
				bestDist = distStage2[k][i];
				bestCand = k;
				bestStage2 = i;
			}
		}
	}

	int32_t bestMode = candMode[bestCand];
	int32_t bestCb1 = candCb1[bestCand];
	ana[0] = bestMode;
	ana[1] = bestCb1;
	ana[2] = bestStage2;

	const float *cbFirst = g_g729LspCb1[g_g729PtrTab1[bestCb1]];
	const float *cbSecLow = g_g729LspCb2[g_g729PtrTab2[0][bestStage2]];
	const float *cbSecHigh = g_g729LspCb2[g_g729PtrTab2[1][bestStage2]];
	for (int32_t j = 0; j < G729_NC_ORDER; j++)
		lspEle[j] = cbFirst[j] + cbSecLow[j];
	for (int32_t j = G729_NC_ORDER; j < G729_LPC_ORDER; j++)
		lspEle[j] = cbFirst[j] + cbSecHigh[j];

	g729LspExpand12(lspEle, 0.0012f);
	g729LspPrevCompose(lspEle, lsfQ, g_g729MaPredSid[bestMode], freqPrev, g_g729MaPredSumSid[bestMode]);
	g729LspPrevUpdate(lspEle, freqPrev);
	g729LspStability(lsfQ, &coder->cngCommon);

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspQ[i] = g729Cosf(lsfQ[i]);
}
