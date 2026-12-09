#include "g729_internal.h"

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
