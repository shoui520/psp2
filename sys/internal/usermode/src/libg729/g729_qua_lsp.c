#include "g729_internal.h"

void g729LspEncwReset(float freqPrev[G729_MA_NP][G729_LPC_ORDER])
{
	for (int32_t k = 0; k < G729_MA_NP; k++) {
		for (int32_t j = 0; j < G729_LPC_ORDER; j++)
			freqPrev[k][j] = g_g729FreqPrevReset[j];
	}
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
