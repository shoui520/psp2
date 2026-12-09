#include "g729_internal.h"

void g729InitDecBitState(G729CngCommonState *cng)
{
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		cng->sidLsp[i] = g729Cosf(g_g729FreqPrevReset[i]);
	cng->sidGain = g_g729TabSidGain[0];
}

void g729SidLspDecode(const int32_t *index, float *lspq, float freqPrev[G729_MA_NP][G729_LPC_ORDER], G729CngCommonState *cng)
{
	float lsfq[G729_LPC_ORDER];
	float lspEle[G729_LPC_ORDER];
	int32_t cb1Idx = g_g729PtrTab1[index[1]];
	int32_t cb2Low = g_g729PtrTab2[0][index[2]];
	int32_t cb2High = g_g729PtrTab2[1][index[2]];

	for (int32_t i = 0; i < G729_NC_ORDER; i++)
		lspEle[i] = g_g729LspCb1[cb1Idx][i] + g_g729LspCb2[cb2Low][i];
	for (int32_t i = G729_NC_ORDER; i < G729_LPC_ORDER; i++)
		lspEle[i] = g_g729LspCb1[cb1Idx][i] + g_g729LspCb2[cb2High][i];

	g729LspExpand12(lspEle, 0.0012f);
	g729LspPrevCompose(lspEle, lsfq, g_g729MaPredSid[index[0]], freqPrev, g_g729MaPredSumSid[index[0]]);
	g729LspPrevUpdate(lspEle, freqPrev);
	g729LspStability(lsfq, cng);

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspq[i] = g729Cosf(lsfq[i]);
}
