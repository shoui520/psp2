#include "g729_internal.h"

void g729SetLpcMode(const float *signalPtr, const float *aFwd, float *aBwd, int32_t *mode,
                    const float *lspCur, const float *lspOld, int32_t *bwdDominant,
                    int32_t prevMode, const float *prevFilterBwd, float *cStatBwd,
                    int16_t *globStat, int16_t *statBwd, int16_t *valStatBwd,
                    G729CoderState *coder)
{
	float resBuf[G729_FRAME_LEN];
	float *aBwdSecond = &aBwd[G729_LPC_ORDER_BWD + 1];

	g729Residu80(G729_LPC_ORDER_BWD, aBwdSecond, signalPtr, resBuf);
	float gapBwd = g729EnerDb(signalPtr, G729_FRAME_LEN) - g729EnerDb(resBuf, G729_FRAME_LEN);

	g729IntBwd(aBwd, prevFilterBwd, cStatBwd);

	g729Residu40(G729_LPC_ORDER_BWD, aBwd, signalPtr, resBuf);
	g729Residu40(G729_LPC_ORDER_BWD, aBwdSecond, &signalPtr[G729_SUBFRAME_LEN], &resBuf[G729_SUBFRAME_LEN]);
	float gapBwdInt = g729EnerDb(signalPtr, G729_FRAME_LEN) - g729EnerDb(resBuf, G729_FRAME_LEN);

	g729Residu40(G729_LPC_ORDER, aFwd, signalPtr, resBuf);
	g729Residu40(G729_LPC_ORDER, &aFwd[G729_LPC_ORDER + 1], &signalPtr[G729_SUBFRAME_LEN], &resBuf[G729_SUBFRAME_LEN]);
	float gapFwd = g729EnerDb(signalPtr, G729_FRAME_LEN) - g729EnerDb(resBuf, G729_FRAME_LEN);

	int16_t gStat = *globStat;
	float thresh = gapFwd + (-1.0f - (float)gStat * 0.000114375f);
	if (gapBwdInt > thresh && gapBwd > thresh && gapBwd > 0.0f && gapBwdInt > 0.0f)
		*mode = 1;
	else
		*mode = 0;

	if (gStat < 13000)
		*mode = 0;

	float distLsp = 0.0f;
	for (int32_t i = 0; i < G729_LPC_ORDER; i++) {
		float diff = lspOld[i] - lspCur[i];
		distLsp += diff * diff;
	}
	float distThresh = (gStat >= 32000) ? 0.03f : 0.0f;
	if (distLsp < distThresh && prevMode == 1 && *mode == 0 && gapBwd > 0.0f && gapBwdInt > 0.0f)
		*mode = 1;

	if (g729EnerDb(signalPtr, G729_FRAME_LEN) < 40.0f) {
		*mode = 0;
		if (*globStat > 13000)
			*globStat = 13000;
		*cStatBwd = 1.1f;
		return;
	}

	g729BwdStatMode(bwdDominant, *mode, &coder->cngCommon);

	int32_t skipGapUp = 0;
	if (*mode != 0) {
		int16_t sBwd = (int16_t)(*statBwd + 1);
		if (sBwd >= 21)
			sBwd = 21;
		*statBwd = sBwd;

		if (*valStatBwd <= 32516)
			*valStatBwd = (int16_t)(*valStatBwd + 250);
		else
			*valStatBwd = 32767;

		gStat = *globStat;
		if (sBwd == 20) {
			if (gStat > 30266) {
				gStat = 32767;
				*globStat = gStat;
				skipGapUp = 1;
			} else {
				gStat = (int16_t)(gStat + 2500);
				*globStat = gStat;
			}
		} else if (sBwd > 20) {
			gStat = (int16_t)(gStat + 500);
			*globStat = gStat;
		}
	} else {
		if (prevMode == 1) {
			if (*statBwd <= 19)
				*globStat = (int16_t)(*globStat - (5000 - *valStatBwd));
			*statBwd = 0;
			*valStatBwd = 0;
		}
		gStat = *globStat;
	}

	if (!skipGapUp && gStat < 13000) {
		if (gapBwd > gapFwd + 4.0f)
			gStat = (int16_t)(gStat + 3200);
		else if (gapBwd > gapFwd + 3.0f)
			gStat = (int16_t)(gStat + 2400);
		else if (gapBwd > gapFwd + 2.0f)
			gStat = (int16_t)(gStat + 1600);
		else if (gapBwd > gapFwd + 1.0f)
			gStat = (int16_t)(gStat + 800);
		else if (gapBwd > gapFwd)
			gStat = (int16_t)(gStat + 400);
		*globStat = gStat;
	}

	if (gapBwd < gapFwd - 4.7f)
		gStat = (int16_t)(gStat - 6400);
	else if (gapBwd < gapFwd - 4.0f)
		gStat = (int16_t)(gStat - 3200);
	else if (gapBwd < gapFwd - 3.0f)
		gStat = (int16_t)(gStat - 1600);
	else if (gapBwd < gapFwd - 2.0f)
		gStat = (int16_t)(gStat - 800);
	else if (gapBwd < gapFwd - 1.0f)
		gStat = (int16_t)(gStat - 400);
	*globStat = gStat;

	if (gStat > 32000)
		*globStat = 32000;
	else if (gStat < 0)
		*globStat = 0;

	if (*mode == 0)
		*cStatBwd = 1.1f;
}

void g729SetStatBwd(int32_t *statBwd, int32_t *valStatBwd, float *statCoeff, int16_t *globalStat)
{
	if (*globalStat > 10000) {
		*globalStat = (int16_t)(*globalStat - 2621);
		if (*globalStat < 10000)
			*globalStat = 10000;
	}
	*statBwd = 0;
	*valStatBwd = 0;
	*statCoeff = 1.1f;
}
