#include "g729_internal.h"

/* ITU-T G.729E hybrid recursive-nonrecursive 30th-order autocorrelation (Autocorr_hyb_window) */
void g729AutocorrHybWindow(const float *synthBuf, float *autoCorr, float *recAutoCorr)
{
	float windowed[144];
	for (int i = 0; i < 144; i++)
		windowed[i] = synthBuf[i] * g_g729HybridWindow[i];

	/* Recursive exponential tail decay (alpha = 0.75) + non-recursive window block */
	for (int lag = 0; lag <= G729_LPC_ORDER_BWD; lag++) {
		float nonRec = 0.0f;
		for (int i = 0; i < 144 - lag; i++)
			nonRec += windowed[i] * windowed[i + lag];

		float recPart = 0.75f * recAutoCorr[lag];
		for (int i = 0; i < 35 - lag; i++)
			recPart += windowed[i] * windowed[i + lag];
		recAutoCorr[lag] = recPart;

		float total = nonRec + recPart;
		if (lag == 0)
			autoCorr[0] = (total < 1.0f) ? 1.0f : (total * 1.0001f);
		else
			autoCorr[lag] = total * g_g729LagWindowBwd[lag - 1];
	}
}

/* ITU-T G.729E music/tonal signal detector for backward LPC mode switching (Mus_detect) */
void g729MusicDetect(G729BwdState *bwd, const float *refl, const float *lpcBwd,
                     float pitchGain, float frameEnergy)
{
	bwd->meanPitchGain = 0.9f * bwd->meanPitchGain + 0.1f * pitchGain;

	float lpcDiff = 0.0f;
	for (int i = 1; i <= G729_LPC_ORDER_BWD; i++) {
		float d = lpcBwd[i] - bwd->bwdLpcPrev[i];
		lpcDiff += d * d;
	}

	float rcEnergy = 0.0f;
	for (int i = 0; i < G729_LPC_ORDER; i++)
		rcEnergy += refl[i] * refl[i];

	if (lpcDiff < 0.08f && frameEnergy > 20.0f)
		bwd->globalStationarity++;
	else if (bwd->globalStationarity > 0)
		bwd->globalStationarity--;

	if (bwd->globalStationarity > 32)
		bwd->globalStationarity = 32;

	if (bwd->globalStationarity >= 8 && bwd->meanPitchGain > 0.6f && rcEnergy > 0.5f)
		bwd->musicFlag = 1;
	else if (bwd->globalStationarity <= 2 || frameEnergy < 10.0f)
		bwd->musicFlag = 0;
}

/* ITU-T G.729E forward/backward LPC mode selector (Set_lpc_mode) */
void g729SetLpcMode(G729BwdState *bwd, const float *speech, const float *synthBwd,
                    const float *lpcFwd, const float *lpcBwd, float predGainFwd,
                    float predGainBwd, int32_t *outMode)
{
	float resFwd[G729_FRAME_LEN];
	float resBwd[G729_FRAME_LEN];
	float errFwd = 0.01f;
	float errBwd = 0.01f;

	g729Residu(lpcFwd, speech, resFwd, G729_FRAME_LEN, G729_LPC_ORDER);
	g729Residu(lpcBwd, synthBwd, resBwd, G729_FRAME_LEN, G729_LPC_ORDER_BWD);

	for (int i = 0; i < G729_FRAME_LEN; i++) {
		errFwd += resFwd[i] * resFwd[i];
		errBwd += resBwd[i] * resBwd[i];
	}

	float gainRatio = 10.0f * g729Log10f(errFwd / errBwd);
	float predDiff = predGainBwd - predGainFwd;

	for (int i = 3; i > 0; i--)
		bwd->predGainHist[i] = bwd->predGainHist[i - 1];
	bwd->predGainHist[0] = gainRatio;

	float avgRatio = 0.25f * (bwd->predGainHist[0] + bwd->predGainHist[1]
	                          + bwd->predGainHist[2] + bwd->predGainHist[3]);

	float threshold = (bwd->musicFlag != 0) ? 0.5f : 1.5f;
	if (gainRatio > threshold && avgRatio > 0.25f && predDiff > -1.0f) {
		bwd->bwdDominantCount++;
		if (bwd->bwdDominantCount > 100)
			bwd->bwdDominantCount = 100;
		*outMode = 1;
	} else {
		bwd->bwdDominantCount = 0;
		*outMode = 0;
	}
	bwd->prevMode = *outMode;
}

/* Smooth interpolation between previous and current backward LPC filters (Int_bwd) */
void g729IntBwd(const float *lpcBwdPrev, const float *lpcBwdCur, float *lpcInt, int32_t order)
{
	lpcInt[0] = 1.0f;
	for (int i = 1; i <= order; i++)
		lpcInt[i] = 0.5f * (lpcBwdPrev[i] + lpcBwdCur[i]);
}

/* ITU-T G.729E adaptive perceptual weighting factors gamma1/gamma2 (Perc_var_e) */
void g729PercVarE(const float *lpc, float *gamma1, float *gamma2,
                  const float *lsfInt, const float *lsfNew, int32_t isBwd)
{
	(void)lpc;
	if (isBwd != 0) {
		gamma1[0] = 0.98f;
		gamma1[1] = 0.98f;
		gamma2[0] = 0.40f;
		gamma2[1] = 0.40f;
		return;
	}

	const float *lsfSet[2] = { lsfInt, lsfNew };
	for (int sub = 0; sub < 2; sub++) {
		const float *cur = lsfSet[sub];
		float minDist = 3.14159f;
		for (int i = 0; i < G729_LPC_ORDER - 1; i++) {
			float d = cur[i + 1] - cur[i];
			if (d < minDist)
				minDist = d;
		}
		float gammaVal = 0.7f - 6.0f * (minDist - 0.05f);
		if (gammaVal < 0.4f)
			gammaVal = 0.4f;
		if (gammaVal > 0.7f)
			gammaVal = 0.7f;
		gamma1[sub] = 0.94f;
		gamma2[sub] = gammaVal;
	}
}

/* Fractional 1/8-sample harmonic long-term postfilter (Pst_ltp + Search_del + Filt_plt) */
void g729PostFilterLongTerm(int32_t pitchDelay, const float *resIn, float *resOut,
                            int32_t *voicing, int32_t maxOrder)
{
	int32_t lagMin = pitchDelay - 3;
	int32_t lagMax = pitchDelay + 3;
	if (lagMin < G729_PITCH_MIN)
		lagMin = G729_PITCH_MIN;
	if (lagMax > G729_PITCH_MAX)
		lagMax = G729_PITCH_MAX;
	(void)maxOrder;

	/* Integer delay search around decoded pitch lag */
	int32_t bestIntLag = pitchDelay;
	float bestCorr = -1e30f;
	for (int32_t lag = lagMin; lag <= lagMax; lag++) {
		float corr = 0.0f;
		for (int i = 0; i < G729_SUBFRAME_LEN; i++)
			corr += resIn[i] * resIn[i - lag];
		if (corr > bestCorr) {
			bestCorr = corr;
			bestIntLag = lag;
		}
	}

	/* Compute current residual energy */
	float resEnergy = 0.01f;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++)
		resEnergy += resIn[i] * resIn[i];

	/* 1/8-sample fractional search via short upsampling sinc filter g_g729PostUpShort */
	int32_t bestFrac = 0;
	float bestNum = bestCorr;
	float bestDen = 0.01f;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++)
		bestDen += resIn[i - bestIntLag] * resIn[i - bestIntLag];

	float delayedBuf[G729_SUBFRAME_LEN];
	float bestDelayed[G729_SUBFRAME_LEN];
	for (int i = 0; i < G729_SUBFRAME_LEN; i++)
		bestDelayed[i] = resIn[i - bestIntLag];

	for (int frac = -3; frac <= 3; frac++) {
		if (frac == 0)
			continue;
		int32_t phase = (frac < 0) ? (frac + 7) : (frac - 1);
		int32_t baseLag = (frac < 0) ? (bestIntLag - 1) : bestIntLag;
		const float *hTab = &g_g729PostUpShort[phase * 4];

		float num = 0.0f;
		float den = 0.01f;
		for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
			const float *src = &resIn[i - baseLag];
			float val = src[-1] * hTab[0] + src[0] * hTab[1] + src[1] * hTab[2] + src[2] * hTab[3];
			delayedBuf[i] = val;
			num += resIn[i] * val;
			den += val * val;
		}
		if (num > 0.0f && (num * num * bestDen) > (bestNum * bestNum * den)) {
			bestNum = num;
			bestDen = den;
			bestFrac = frac;
			for (int i = 0; i < G729_SUBFRAME_LEN; i++)
				bestDelayed[i] = delayedBuf[i];
		}
	}

	/* Refine selected fractional candidate with long 16-tap sinc filter g_g729PostUpLong */
	if (bestFrac != 0) {
		int32_t phase = (bestFrac < 0) ? (bestFrac + 7) : (bestFrac - 1);
		int32_t baseLag = (bestFrac < 0) ? (bestIntLag - 1) : bestIntLag;
		const float *hLong = &g_g729PostUpLong[phase * 16];
		float numL = 0.0f;
		float denL = 0.01f;
		for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
			const float *src = &resIn[i - baseLag - 7];
			float val = 0.0f;
			for (int k = 0; k < 16; k++)
				val += src[k] * hLong[k];
			delayedBuf[i] = val;
			numL += resIn[i] * val;
			denL += val * val;
		}
		if (numL > 0.0f && (numL * numL * bestDen) >= (bestNum * bestNum * denL)) {
			bestNum = numL;
			bestDen = denL;
			for (int i = 0; i < G729_SUBFRAME_LEN; i++)
				bestDelayed[i] = delayedBuf[i];
		}
	}

	/* Decide voicing and compute harmonic postfilter gain gl */
	float normCorrSq = (bestNum > 0.0f) ? ((bestNum * bestNum) / (resEnergy * bestDen)) : 0.0f;
	if (normCorrSq < 0.25f) {
		*voicing = 0;
		for (int i = 0; i < G729_SUBFRAME_LEN; i++)
			resOut[i] = resIn[i];
		return;
	}

	*voicing = bestIntLag;
	float gl = bestNum / bestDen;
	if (gl > 1.0f)
		gl = 1.0f;
	gl *= 0.5f;
	float scale0 = 1.0f / (1.0f + gl);
	float scale1 = gl * scale0;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++)
		resOut[i] = scale0 * resIn[i] + scale1 * bestDelayed[i];
}

/* Short-term pole-zero postfilter + spectral tilt compensation + AGC (Scale_st) */
void g729PostFilterShortTerm(const float *resIn, const float *lpc, float *synthOut,
                             int32_t order, G729PostFilterState *pf)
{
	float aNum[G729_LPC_ORDER_BWD + 1];
	float aDen[G729_LPC_ORDER_BWD + 1];
	float impResp[20];
	float synthZero[G729_SUBFRAME_LEN];
	float tiltOut[G729_SUBFRAME_LEN];

	if (order > G729_LPC_ORDER_BWD)
		order = G729_LPC_ORDER_BWD;

	g729WeightAz(lpc, pf->gammaNum, order, aNum);
	g729WeightAz(lpc, pf->gammaDen, order, aDen);

	/* Compute truncated impulse response of A(z/gammaNum) / A(z/gammaDen) for tilt estimation */
	float zeroMem[G729_LPC_ORDER_BWD];
	sceClibMemset(zeroMem, 0, sizeof(zeroMem));
	float unitBuf[20];
	sceClibMemset(unitBuf, 0, sizeof(unitBuf));
	for (int i = 0; i <= order && i < 20; i++)
		unitBuf[i] = aNum[i];
	g729SynFilt(aDen, unitBuf, impResp, 20, zeroMem, 0, order);

	float corrZero = 0.01f;
	float corrOne = 0.0f;
	for (int i = 0; i < 20; i++)
		corrZero += impResp[i] * impResp[i];
	for (int i = 0; i < 19; i++)
		corrOne += impResp[i] * impResp[i + 1];

	float reflFirst = -corrOne / corrZero;
	float tiltGain = (reflFirst < 0.0f) ? (0.8f * reflFirst) : (0.2f * reflFirst);

	/* Short-term all-pole synthesis followed by first-order tilt compensation */
	g729SynFilt(aDen, resIn, synthZero, G729_SUBFRAME_LEN, pf->memSynPst, 1, order);

	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		tiltOut[i] = synthZero[i] - tiltGain * pf->memPre;
		pf->memPre = synthZero[i];
	}

	/* Adaptive Gain Control (Scale_st) matching input/output L1 norm */
	float inAbs = 0.01f;
	float outAbs = 0.01f;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		inAbs += g729Fabsf(resIn[i]);
		outAbs += g729Fabsf(tiltOut[i]);
	}
	float targetGain = inAbs / outAbs;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		pf->pastGain = 0.85f * pf->pastGain + 0.15f * targetGain;
		synthOut[i] = tiltOut[i] * pf->pastGain;
	}
}

/* Full 2-stage split LSF vector quantizer using ITU-T G.729 codebooks g_g729LspCb1 & g_g729LspCb2 */
void g729QuaLspFull(const float *lsp, float *lspQ, int32_t *indices,
                    float freqPrev[G729_MA_NP][G729_LPC_ORDER])
{
	float lsf[G729_LPC_ORDER];
	float weights[G729_LPC_ORDER];
	g729LspLsf(lsp, lsf, G729_LPC_ORDER);

	/* Compute ITU-T G.729 spectral sensitivity weights */
	for (int i = 0; i < G729_LPC_ORDER; i++) {
		float dLo = (i == 0) ? (lsf[0] - 0.04f) : (lsf[i] - lsf[i - 1]);
		float dHi = (i == G729_LPC_ORDER - 1) ? (3.10f - lsf[i]) : (lsf[i + 1] - lsf[i]);
		float dMin = (dLo < dHi) ? dLo : dHi;
		if (dMin < 0.04f)
			dMin = 0.04f;
		float w = 10.0f * (dMin - 0.5f) * (dMin - 0.5f) + 1.0f;
		if (i == 4 || i == 5)
			w *= 1.2f;
		weights[i] = w;
	}

	float bestTotalDist = 1e30f;
	int32_t bestMode = 0;
	int32_t bestC1 = 0;
	int32_t bestC2Lo = 0;
	int32_t bestC2Hi = 0;
	float bestRes[G729_LPC_ORDER];
	float bestLsfQ[G729_LPC_ORDER];

	for (int mode = 0; mode < 2; mode++) {
		float pred[G729_LPC_ORDER];
		float targetRes[G729_LPC_ORDER];
		for (int i = 0; i < G729_LPC_ORDER; i++) {
			float p = 0.0f;
			for (int k = 0; k < G729_MA_NP; k++)
				p += g_g729MaPred[mode][k][i] * freqPrev[k][i];
			pred[i] = p;
			targetRes[i] = (lsf[i] - p) * g_g729MaPredSumInv[mode][i];
		}

		/* Stage 1: pre-select best entry in 128-vector codebook g_g729LspCb1 */
		int32_t stageOneIdx = 0;
		float minD1 = 1e30f;
		for (int j = 0; j < 128; j++) {
			float d = 0.0f;
			for (int i = 0; i < G729_LPC_ORDER; i++) {
				float diff = targetRes[i] - g_g729LspCb1[j][i];
				d += diff * diff;
			}
			if (d < minD1) {
				minD1 = d;
				stageOneIdx = j;
			}
		}

		/* Stage 2 lower subvector (0..4) in 32-vector codebook g_g729LspCb2 */
		int32_t c2Lo = 0;
		float minDLo = 1e30f;
		for (int j = 0; j < 32; j++) {
			float d = 0.0f;
			for (int i = 0; i < 5; i++) {
				float diff = targetRes[i] - (g_g729LspCb1[stageOneIdx][i] + g_g729LspCb2[j][i]);
				d += weights[i] * diff * diff;
			}
			if (d < minDLo) {
				minDLo = d;
				c2Lo = j;
			}
		}

		/* Stage 2 upper subvector (5..9) in 32-vector codebook g_g729LspCb2 */
		int32_t c2Hi = 0;
		float minDHi = 1e30f;
		for (int j = 0; j < 32; j++) {
			float d = 0.0f;
			for (int i = 5; i < G729_LPC_ORDER; i++) {
				float diff = targetRes[i] - (g_g729LspCb1[stageOneIdx][i] + g_g729LspCb2[j][i]);
				d += weights[i] * diff * diff;
			}
			if (d < minDHi) {
				minDHi = d;
				c2Hi = j;
			}
		}

		/* Reconstruct quantized residual and compute weighted distortion */
		float curRes[G729_LPC_ORDER];
		float curLsf[G729_LPC_ORDER];
		for (int i = 0; i < 5; i++)
			curRes[i] = g_g729LspCb1[stageOneIdx][i] + g_g729LspCb2[c2Lo][i];
		for (int i = 5; i < G729_LPC_ORDER; i++)
			curRes[i] = g_g729LspCb1[stageOneIdx][i] + g_g729LspCb2[c2Hi][i];

		/* Enforce minimum LSF separation (Lsp_expand_1_2) */
		for (int pass = 0; pass < 2; pass++) {
			float minGap = (pass == 0) ? 0.0012f : 0.0006f;
			for (int i = 1; i < G729_LPC_ORDER; i++) {
				float diff = (curRes[i - 1] - curRes[i]) + minGap;
				if (diff > 0.0f) {
					curRes[i - 1] -= 0.5f * diff;
					curRes[i] += 0.5f * diff;
				}
			}
		}

		float totalDist = 0.0f;
		for (int i = 0; i < G729_LPC_ORDER; i++) {
			curLsf[i] = curRes[i] * g_g729MaPredSum[mode][i] + pred[i];
			float diff = lsf[i] - curLsf[i];
			totalDist += weights[i] * diff * diff;
		}
		if (totalDist < bestTotalDist) {
			bestTotalDist = totalDist;
			bestMode = mode;
			bestC1 = stageOneIdx;
			bestC2Lo = c2Lo;
			bestC2Hi = c2Hi;
			for (int i = 0; i < G729_LPC_ORDER; i++) {
				bestRes[i] = curRes[i];
				bestLsfQ[i] = curLsf[i];
			}
		}
	}

	indices[0] = bestMode;
	indices[1] = bestC1;
	indices[2] = bestC2Lo;
	indices[3] = bestC2Hi;

	for (int k = G729_MA_NP - 1; k > 0; k--) {
		for (int i = 0; i < G729_LPC_ORDER; i++)
			freqPrev[k][i] = freqPrev[k - 1][i];
	}
	for (int i = 0; i < G729_LPC_ORDER; i++)
		freqPrev[0][i] = bestRes[i];

	/* Clamp boundaries and convert LSF back to cosine LSP domain */
	if (bestLsfQ[0] < 0.005f)
		bestLsfQ[0] = 0.005f;
	for (int i = 0; i < G729_LPC_ORDER - 1; i++) {
		if (bestLsfQ[i + 1] - bestLsfQ[i] < 0.0391f)
			bestLsfQ[i + 1] = bestLsfQ[i] + 0.0391f;
	}
	if (bestLsfQ[G729_LPC_ORDER - 1] > 3.135f)
		bestLsfQ[G729_LPC_ORDER - 1] = 3.135f;

	g729LsfLsp(bestLsfQ, lspQ, G729_LPC_ORDER);
}

/* Full 2-stage split LSF decoder using g_g729LspCb1 & g_g729LspCb2 */
void g729DecLspFull(const int32_t *indices, float *lspQ, int32_t bfi,
                    float freqPrev[G729_MA_NP][G729_LPC_ORDER])
{
	float lsfQ[G729_LPC_ORDER];
	float res[G729_LPC_ORDER];
	int32_t mode = indices[0] & 1;

	if (bfi != 0) {
		for (int i = 0; i < G729_LPC_ORDER; i++) {
			float pred = 0.0f;
			for (int k = 0; k < G729_MA_NP; k++)
				pred += g_g729MaPred[mode][k][i] * freqPrev[k][i];
			lsfQ[i] = pred;
		}
	} else {
		int32_t stageOneIdx = indices[1] & 127;
		int32_t c2Lo = indices[2] & 31;
		int32_t c2Hi = indices[3] & 31;
		for (int i = 0; i < 5; i++)
			res[i] = g_g729LspCb1[stageOneIdx][i] + g_g729LspCb2[c2Lo][i];
		for (int i = 5; i < G729_LPC_ORDER; i++)
			res[i] = g_g729LspCb1[stageOneIdx][i] + g_g729LspCb2[c2Hi][i];

		for (int i = 0; i < G729_LPC_ORDER; i++) {
			float pred = 0.0f;
			for (int k = 0; k < G729_MA_NP; k++)
				pred += g_g729MaPred[mode][k][i] * freqPrev[k][i];
			lsfQ[i] = res[i] * g_g729MaPredSum[mode][i] + pred;
		}

		for (int k = G729_MA_NP - 1; k > 0; k--) {
			for (int i = 0; i < G729_LPC_ORDER; i++)
				freqPrev[k][i] = freqPrev[k - 1][i];
		}
		for (int i = 0; i < G729_LPC_ORDER; i++)
			freqPrev[0][i] = res[i];
	}

	if (lsfQ[0] < 0.005f)
		lsfQ[0] = 0.005f;
	for (int i = 0; i < G729_LPC_ORDER - 1; i++) {
		if (lsfQ[i + 1] - lsfQ[i] < 0.0391f)
			lsfQ[i + 1] = lsfQ[i] + 0.0391f;
	}
	if (lsfQ[G729_LPC_ORDER - 1] > 3.135f)
		lsfQ[G729_LPC_ORDER - 1] = 3.135f;

	g729LsfLsp(lsfQ, lspQ, G729_LPC_ORDER);
}
