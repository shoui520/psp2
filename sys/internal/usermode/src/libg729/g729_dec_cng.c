#include "g729_internal.h"

G729_VFP void g729DecCng(int32_t pastFtyp, float sidSav, const int32_t *parm, float *exc, float *lspOld,
                         float *aT, uint16_t *seed, float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                         G729CngCommonState *cng)
{
	float ener[2];
	float enerq;
	int32_t gainIdx;
	float curGain;

	ener[0] = sidSav;
	if (parm[0] == 0) {
		if (pastFtyp > 1) {
			g729QuaSidGain(ener, 0, &enerq, &gainIdx);
			cng->sidGain = g_g729TabSidGain[gainIdx];
			curGain = cng->sidGain;
		} else {
			curGain = cng->curGain * 0.875f + cng->sidGain * 0.125f;
		}
	} else {
		cng->sidGain = g_g729TabSidGain[parm[4]];
		g729SidLspDecode(&parm[1], cng->sidLsp, freqPrev, cng);
		if (pastFtyp > 1)
			curGain = cng->sidGain;
		else
			curGain = cng->curGain * 0.875f + cng->sidGain * 0.125f;
	}
	cng->curGain = curGain;

	g729CalcExcRand(curGain, exc, seed, 0, cng);
	g729IntQlpc(lspOld, cng->sidLsp, aT);
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspOld[i] = cng->sidLsp[i];
}
