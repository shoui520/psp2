#include "g729_internal.h"

/* ITU-T G.729B 14-region Voice Activity Detector (vad) */
int32_t g729VadDecisionFull(G729VadState *vad, const float *refl, const float *lsf,
                            const float *corr, const float *speech)
{
	vad->frameCounter++;

	/* Full-band energy in dB */
	float fullEnergy = 10.0f * g729Log10f(corr[0] / (float)G729_LPC_WINDOW_LEN + 1e-6f);

	/* Low-band energy (0..1 kHz) via autocorrelation inner product with LBF impulse autocorrelation */
	float lowBandAcc = g_g729VadLbfCorr[0] * corr[0];
	for (int i = 1; i <= G729_LPC_ORDER; i++)
		lowBandAcc += 2.0f * g_g729VadLbfCorr[i] * corr[i];
	if (lowBandAcc < 1e-6f)
		lowBandAcc = 1e-6f;
	float lowEnergy = 10.0f * g729Log10f(lowBandAcc / (float)G729_LPC_WINDOW_LEN + 1e-6f);

	/* Normalized zero-crossing rate over current 80-sample frame */
	int32_t zeroCross = 0;
	for (int i = 1; i < G729_FRAME_LEN; i++) {
		if ((speech[i] >= 0.0f && speech[i - 1] < 0.0f) ||
		    (speech[i] < 0.0f && speech[i - 1] >= 0.0f)) {
			zeroCross++;
		}
	}
	float zcRate = (float)zeroCross / (float)G729_FRAME_LEN;

	/* Spectral distortion relative to running background LSF average */
	float spectralDist = 0.0f;
	for (int i = 0; i < G729_LPC_ORDER; i++) {
		float diff = lsf[i] - vad->meanLsf[i];
		spectralDist += diff * diff;
	}

	/* Track running minimum energy window over 128 frames */
	if (fullEnergy < vad->minEnergyNext)
		vad->minEnergyNext = fullEnergy;
	if ((vad->frameCounter & 7) == 0) {
		vad->minEnergyPrev = vad->minEnergy;
		vad->minEnergy = vad->minEnergyNext;
		vad->minEnergyNext = 1e6f;
		float candidate = (vad->minEnergy < vad->minEnergyPrev) ? vad->minEnergy : vad->minEnergyPrev;
		if (candidate < vad->energyFloor)
			vad->energyFloor = candidate;
		else
			vad->energyFloor = 0.99f * vad->energyFloor + 0.01f * candidate;
	}

	/* Initial 32-frame background statistics training */
	if (vad->frameCounter <= 32) {
		if (fullEnergy < 21.0f) {
			vad->speechFlag = 0;
		} else {
			vad->speechFlag = 1;
			vad->meanFullEnergy = 0.875f * vad->meanFullEnergy + 0.125f * fullEnergy;
			vad->meanLowEnergy = 0.875f * vad->meanLowEnergy + 0.125f * lowEnergy;
			vad->meanZeroCross = 0.875f * vad->meanZeroCross + 0.125f * zcRate;
			for (int i = 0; i < G729_LPC_ORDER; i++)
				vad->meanLsf[i] = 0.875f * vad->meanLsf[i] + 0.125f * lsf[i];
		}
		return vad->speechFlag;
	}

	/* Compute ITU-T G.729B differential features */
	float dFull = vad->meanFullEnergy - fullEnergy;
	float dLow = vad->meanLowEnergy - lowEnergy;
	float dZc = vad->meanZeroCross - zcRate;

	/* Multi-boundary 14-region speech/noise classification */
	int32_t marker = 1;
	if (fullEnergy < 15.0f) {
		marker = 0;
	} else {
		if (spectralDist < 0.002532959f && dFull < 3.0f && dLow < 3.0f && dZc > -0.1f && dZc < 0.1f)
			marker = 0;
		if (dFull > -0.7f && dLow > -0.9f && spectralDist < 0.008f) {
			if (dZc > -0.15f && dZc < 0.15f)
				marker = 0;
		}
		if (dFull > 1.5f && dLow > 1.5f && spectralDist < 0.015f)
			marker = 0;
		if (dFull > -1.2f && dLow > -0.5f && spectralDist < 0.0045f && g729Fabsf(refl[0]) < 0.65f)
			marker = 0;
		if (dFull > 0.2f && dZc > 0.08f && spectralDist < 0.012f)
			marker = 0;
		if (dLow > 2.5f && dFull > -0.5f && spectralDist < 0.02f)
			marker = 0;
	}

	/* Speech burst & hangover smoothing */
	if (marker != 0) {
		vad->burstCount++;
		if (vad->burstCount >= 3)
			vad->hangoverCount = 5;
	} else {
		vad->burstCount = 0;
		if (vad->hangoverCount > 0) {
			vad->hangoverCount--;
			marker = 1;
		}
	}

	/* Adaptive background noise model update during inactive frames */
	if (marker == 0 || (fullEnergy < vad->energyFloor + 3.0f && vad->frameCounter > 128)) {
		float alpha = (vad->frameCounter < 128) ? 0.1f : 0.03f;
		float beta = 1.0f - alpha;
		vad->meanFullEnergy = beta * vad->meanFullEnergy + alpha * fullEnergy;
		vad->meanLowEnergy = beta * vad->meanLowEnergy + alpha * lowEnergy;
		vad->meanZeroCross = beta * vad->meanZeroCross + alpha * zcRate;
		for (int i = 0; i < G729_LPC_ORDER; i++)
			vad->meanLsf[i] = beta * vad->meanLsf[i] + alpha * lsf[i];
	}

	vad->speechFlag = marker;
	return marker;
}

/* Compute smoothed LPC filter from accumulated background autocorrelation */
void g729CalcPastFilt(const float *autoCorrSum, float *lpcOut)
{
	float windowed[G729_LPC_ORDER + 1];
	float refl[G729_LPC_ORDER];
	for (int i = 0; i <= G729_LPC_ORDER; i++)
		windowed[i] = autoCorrSum[i];
	g729LagWindow(G729_LPC_ORDER, windowed);
	g729Levinson(windowed, lpcOut, refl, G729_LPC_ORDER);
}

/* Compute autocorrelation of LPC impulse response for Itakura-Saito distance */
void g729CalcRCoeff(const float *lpc, float *rCoeff)
{
	for (int lag = 0; lag <= G729_LPC_ORDER; lag++) {
		float sum = 0.0f;
		for (int i = 0; i <= G729_LPC_ORDER - lag; i++)
			sum += lpc[i] * lpc[i + lag];
		rCoeff[lag] = sum;
	}
}

/* Quantize comfort noise SID excitation gain (5-bit logarithmic quantizer) */
int32_t g729QuaSidGain(const float *energyHist, int32_t count, float *outGainQ)
{
	float avgEnergy = 0.0f;
	if (count <= 0)
		count = 1;
	for (int i = 0; i < count; i++)
		avgEnergy += energyHist[i];
	avgEnergy /= (float)count;
	if (avgEnergy < 1.0f)
		avgEnergy = 1.0f;

	float logEnergy = 10.0f * g729Log10f(avgEnergy);
	int32_t gainIdx = (int32_t)((logEnergy + 12.0f) * 0.5f);
	if (gainIdx < 0)
		gainIdx = 0;
	if (gainIdx > 31)
		gainIdx = 31;

	*outGainQ = g729Powf(10.0f, ((float)gainIdx * 2.0f - 12.0f) / 20.0f);
	return gainIdx;
}

/* Quantize SID comfort-noise LSF vector (1 + 5 + 4 bits) using G.729 LSF codebooks */
void g729SidLsfqEncode(const float *lsf, float *lsfQ, int32_t *indices,
                       float freqPrev[G729_MA_NP][G729_LPC_ORDER])
{
	float bestDist = 1e30f;
	int32_t bestMode = 0;
	int32_t bestStage1 = 0;
	int32_t bestStage2 = 0;
	float bestResidual[G729_LPC_ORDER];
	float bestLsfQ[G729_LPC_ORDER];

	for (int mode = 0; mode < 2; mode++) {
		float targetRes[G729_LPC_ORDER];
		float pred[G729_LPC_ORDER];
		for (int i = 0; i < G729_LPC_ORDER; i++) {
			float p = 0.0f;
			for (int k = 0; k < G729_MA_NP; k++)
				p += g_g729MaPred[mode][k][i] * freqPrev[k][i];
			pred[i] = p;
			targetRes[i] = (lsf[i] - p) * g_g729MaPredSumInv[mode][i];
		}

		/* Stage 1: search 32 sub-sampled entries of g_g729LspCb1 (5 bits) */
		int32_t cand1 = 0;
		float minD1 = 1e30f;
		for (int c = 0; c < 32; c++) {
			int32_t idx = c * 4;
			float dist = 0.0f;
			for (int i = 0; i < G729_LPC_ORDER; i++) {
				float d = targetRes[i] - g_g729LspCb1[idx][i];
				dist += d * d;
			}
			if (dist < minD1) {
				minD1 = dist;
				cand1 = c;
			}
		}

		/* Stage 2: search 16 sub-sampled entries of g_g729LspCb2 (4 bits) */
		int32_t cand2 = 0;
		float minD2 = 1e30f;
		for (int c = 0; c < 16; c++) {
			int32_t idx = c * 2;
			float dist = 0.0f;
			for (int i = 0; i < G729_LPC_ORDER; i++) {
				float qRes = g_g729LspCb1[cand1 * 4][i] + g_g729LspCb2[idx][i];
				float d = targetRes[i] - qRes;
				dist += d * d;
			}
			if (dist < minD2) {
				minD2 = dist;
				cand2 = c;
			}
		}

		float totalDist = 0.0f;
		float curRes[G729_LPC_ORDER];
		float curLsf[G729_LPC_ORDER];
		for (int i = 0; i < G729_LPC_ORDER; i++) {
			curRes[i] = g_g729LspCb1[cand1 * 4][i] + g_g729LspCb2[cand2 * 2][i];
			curLsf[i] = curRes[i] * g_g729MaPredSum[mode][i] + pred[i];
			float d = lsf[i] - curLsf[i];
			totalDist += d * d;
		}
		if (totalDist < bestDist) {
			bestDist = totalDist;
			bestMode = mode;
			bestStage1 = cand1;
			bestStage2 = cand2;
			for (int i = 0; i < G729_LPC_ORDER; i++) {
				bestResidual[i] = curRes[i];
				bestLsfQ[i] = curLsf[i];
			}
		}
	}

	indices[0] = bestMode;
	indices[1] = bestStage1;
	indices[2] = bestStage2;

	for (int k = G729_MA_NP - 1; k > 0; k--) {
		for (int i = 0; i < G729_LPC_ORDER; i++)
			freqPrev[k][i] = freqPrev[k - 1][i];
	}
	for (int i = 0; i < G729_LPC_ORDER; i++) {
		freqPrev[0][i] = bestResidual[i];
		lsfQ[i] = bestLsfQ[i];
	}
}

/* Generate Gaussian-like comfort-noise excitation sequence (Calc_exc_rand) */
void g729CalcExcRand(float curGain, float *exc, uint32_t *seed, int32_t length)
{
	float subEnergy = 0.01f;
	for (int i = 0; i < length; i++) {
		/* Sum 3 uniform PRNG draws for approximate Gaussian distribution */
		int32_t drawA = (int16_t)g729PrngNext(seed);
		int32_t drawB = (int16_t)g729PrngNext(seed);
		int32_t drawC = (int16_t)g729PrngNext(seed);
		float sample = (float)(drawA + drawB + drawC) / 65536.0f;
		exc[i] = sample;
		subEnergy += sample * sample;
	}

	float scale = curGain * g729Sqrtf((float)length / subEnergy);
	for (int i = 0; i < length; i++)
		exc[i] *= scale;
}

/* ITU-T G.729B encoder Comfort Noise Generator & SID decision (Cod_cng) */
void g729CodCng(G729CoderState *state, const float *autoCorr, int32_t *prm, float *azBoth)
{
	float lpcPast[G729_LPC_ORDER + 1];
	float rCoeff[G729_LPC_ORDER + 1];
	float curLsp[G729_LPC_ORDER];
	float curLsf[G729_LPC_ORDER];
	float sidLsfQ[G729_LPC_ORDER];
	float sidLspQ[G729_LPC_ORDER];

	g729CalcPastFilt(autoCorr, lpcPast);
	g729CalcRCoeff(lpcPast, rCoeff);
	g729AzLsp(lpcPast, curLsp, state->lspOldQ);
	g729LspLsf(curLsp, curLsf, G729_LPC_ORDER);

	/* Compute Itakura-Saito spectral distance against last transmitted SID filter */
	float energy = rCoeff[0] * autoCorr[0];
	for (int i = 1; i <= G729_LPC_ORDER; i++)
		energy += 2.0f * rCoeff[i] * autoCorr[i];
	float curGainEst = g729Sqrtf((energy > 1.0f ? energy : 1.0f) / (float)G729_LPC_WINDOW_LEN);

	float lsfDiff = 0.0f;
	for (int i = 0; i < G729_LPC_ORDER; i++) {
		float d = curLsf[i] - state->vad.sidLsf[i];
		lsfDiff += d * d;
	}

	int32_t sendSid = 0;
	if (state->vad.prevVadDecision != 0)
		sendSid = 1;
	else if (g729CmpFiltItakura(rCoeff, autoCorr, 1.14f) != 0)
		sendSid = 1;
	else if (lsfDiff > 0.025f)
		sendSid = 1;
	else if (g729Fabsf(curGainEst - state->vad.sidGain) > 0.35f * (state->vad.sidGain + 1.0f))
		sendSid = 1;
	else if (state->vad.sidFrameCount >= 8)
		sendSid = 1;

	if (sendSid != 0) {
		int32_t sidLsfIdx[3];
		float energyHist[2];
		energyHist[0] = state->vad.pastExcEnergy[0];
		energyHist[1] = energy / (float)G729_LPC_WINDOW_LEN;
		float gainQ = 0.0f;
		int32_t gainIdx = g729QuaSidGain(energyHist, 2, &gainQ);
		g729SidLsfqEncode(curLsf, sidLsfQ, sidLsfIdx, state->freqPrev);

		prm[0] = 1;
		prm[1] = sidLsfIdx[0];
		prm[2] = sidLsfIdx[1];
		prm[3] = sidLsfIdx[2];
		prm[4] = gainIdx;

		state->vad.sidGain = gainQ;
		state->vad.sidFrameCount = 0;
		for (int i = 0; i < G729_LPC_ORDER; i++)
			state->vad.sidLsf[i] = sidLsfQ[i];
	} else {
		prm[0] = 0;
		state->vad.sidFrameCount++;
	}

	state->vad.pastExcEnergy[1] = state->vad.pastExcEnergy[0];
	state->vad.pastExcEnergy[0] = energy / (float)G729_LPC_WINDOW_LEN;
	state->vad.curGain = 0.875f * state->vad.curGain + 0.125f * state->vad.sidGain;

	g729LsfLsp(state->vad.sidLsf, sidLspQ, G729_LPC_ORDER);
	g729IntQlpc(state->lspOldQ, sidLspQ, azBoth);
	for (int i = 0; i < G729_LPC_ORDER; i++)
		state->lspOldQ[i] = sidLspQ[i];

	/* Synthesize comfort noise to maintain encoder filter memories */
	for (int sub = 0; sub < 2; sub++) {
		float *subExc = &state->excPtr[sub * G729_SUBFRAME_LEN];
		float synthSub[G729_SUBFRAME_LEN];
		g729CalcExcRand(state->vad.curGain, subExc, &state->vad.prngSeed, G729_SUBFRAME_LEN);
		g729SynFilt(&azBoth[sub * (G729_LPC_ORDER + 1)], subExc, synthSub,
		            G729_SUBFRAME_LEN, state->memSyn, 1, G729_LPC_ORDER);
	}
}

/* ITU-T G.729B decoder Comfort Noise Generator (Dec_cng) */
void g729DecCng(G729DecoderCoreState *state, const int32_t *prm, float *synthOut,
                float *azDec, int32_t *pitchDelays)
{
	int32_t frameType = prm[1];
	if (frameType == 1) {
		int32_t mode = prm[2] & 1;
		int32_t cbOneIdx = (prm[3] & 31) * 4;
		int32_t cbTwoIdx = (prm[4] & 15) * 2;
		int32_t gainIdx = prm[5] & 31;

		float lsfQ[G729_LPC_ORDER];
		float res[G729_LPC_ORDER];
		for (int i = 0; i < G729_LPC_ORDER; i++) {
			float pred = 0.0f;
			for (int k = 0; k < G729_MA_NP; k++)
				pred += g_g729MaPred[mode][k][i] * state->freqPrev[k][i];
			res[i] = g_g729LspCb1[cbOneIdx][i] + g_g729LspCb2[cbTwoIdx][i];
			lsfQ[i] = res[i] * g_g729MaPredSum[mode][i] + pred;
		}
		for (int k = G729_MA_NP - 1; k > 0; k--) {
			for (int i = 0; i < G729_LPC_ORDER; i++)
				state->freqPrev[k][i] = state->freqPrev[k - 1][i];
		}
		for (int i = 0; i < G729_LPC_ORDER; i++) {
			state->freqPrev[0][i] = res[i];
			state->sidLsf[i] = lsfQ[i];
		}
		state->sidGain = g729Powf(10.0f, ((float)gainIdx * 2.0f - 12.0f) / 20.0f);
	}

	state->curGain = 0.875f * state->curGain + 0.125f * state->sidGain;

	float sidLsp[G729_LPC_ORDER];
	g729LsfLsp(state->sidLsf, sidLsp, G729_LPC_ORDER);
	g729IntQlpc(state->lspOld, sidLsp, azDec);
	for (int i = 0; i < G729_LPC_ORDER; i++)
		state->lspOld[i] = sidLsp[i];

	for (int sub = 0; sub < 2; sub++) {
		float *subExc = &state->excPtr[sub * G729_SUBFRAME_LEN];
		g729GaussExcCng(state->curGain, subExc, subExc, &state->prngSeed, G729_SUBFRAME_LEN);
		g729SynFilt(&azDec[sub * (G729_LPC_ORDER + 1)], subExc,
		            &synthOut[sub * G729_SUBFRAME_LEN], G729_SUBFRAME_LEN,
		            state->memSyn, 1, G729_LPC_ORDER);
		pitchDelays[sub] = state->oldT0;
	}
}
