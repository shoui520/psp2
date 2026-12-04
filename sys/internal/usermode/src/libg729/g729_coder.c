#include "g729_internal.h"

void g729PreProcessInit(G729HpfState *hpf)
{
	hpf->xHistPrev = 0.0f;
	hpf->xHistPrevPrev = 0.0f;
	hpf->yHistPrev = 0.0f;
	hpf->yHistPrevPrev = 0.0f;
}

void g729PreProcess(float *signal, int32_t length, G729HpfState *hpf)
{
	for (int32_t i = 0; i < length; i++) {
		float xPrevPrev = hpf->xHistPrev;
		float xCur = signal[i];
		float yOut = 0.92727435f * xCur
		           - 1.8544941f * hpf->xHistPrev
		           + 0.92727435f * hpf->xHistPrevPrev
		           + 1.9059465f * hpf->yHistPrev
		           - 0.9114024f * hpf->yHistPrevPrev;
		hpf->xHistPrevPrev = xPrevPrev;
		hpf->xHistPrev = xCur;
		hpf->yHistPrevPrev = hpf->yHistPrev;
		hpf->yHistPrev = yOut;
		signal[i] = yOut;
	}
}

void g729VadInit(G729VadState *vad)
{
	sceClibMemset(vad, 0, sizeof(G729VadState));
	vad->minEnergy = 1e6f;
	vad->minEnergyPrev = 1e6f;
	vad->minEnergyNext = 1e6f;
	vad->energyFloor = 1e6f;
	vad->prevVadDecision = 1;
	vad->prngSeed = 11111U;
}

int32_t g729VadDecision(G729VadState *vad, const float *refl, const float *lsf, const float *corr)
{
	float zeroSpeech[G729_FRAME_LEN];
	sceClibMemset(zeroSpeech, 0, sizeof(zeroSpeech));
	return g729VadDecisionFull(vad, refl, lsf, corr, zeroSpeech);
}

void g729InitCoder(int32_t vadEnable, G729CoderState *state)
{
	sceClibMemset(state, 0, sizeof(G729CoderState));
	state->newSpeech = &state->oldSpeech[G729_PAST_SPEECH_LEN - G729_FRAME_LEN];
	state->speechPtr = state->newSpeech - 40;
	state->windowPtr = state->oldSpeech;
	state->wspPtr = &state->oldWsp[G729_PITCH_MAX];
	state->excPtr = &state->oldExc[G729_PITCH_MAX + G729_INTERPOL_LEN];
	state->sharp = 0.2f;
	state->bwd.bwdLpc[0] = 1.0f;
	state->bwd.bwdLpcPrev[0] = 1.0f;

	for (int i = 0; i < G729_LPC_ORDER; i++) {
		state->lspOld[i] = g_g729LspInit[i];
		state->lspOldQ[i] = g_g729LspInit[i];
		for (int k = 0; k < G729_MA_NP; k++)
			state->freqPrev[k][i] = (float)(i + 1) * 0.28559933f;
	}
	for (int i = 0; i < 4; i++) {
		state->pastQuaEnergy[i] = -14.0f;
		state->excErr[i] = 1.0f;
	}

	if (vadEnable != 0)
		g729VadInit(&state->vad);
}

int32_t g729CoderFrame(int32_t *prm, int32_t frameNum, int32_t vadEnable, uint32_t rate, G729CoderState *state)
{
	float corr[G729_LPC_ORDER + 1];
	float lpc[G729_LPC_ORDER + 1];
	float refl[G729_LPC_ORDER];
	float lspNew[G729_LPC_ORDER];
	float lspNewQ[G729_LPC_ORDER];
	float lsfInt[G729_LPC_ORDER];
	float lsfNew[G729_LPC_ORDER];
	float azBoth[(G729_LPC_ORDER + 1) * 2];
	float aWeight1[G729_LPC_ORDER_BWD + 1];
	float aWeight2[G729_LPC_ORDER_BWD + 1];
	float gamma1[2];
	float gamma2[2];
	float frameSynth[G729_FRAME_LEN];

	(void)frameNum;

	g729Autocorr(state->windowPtr, G729_LPC_ORDER, corr);
	g729LagWindow(G729_LPC_ORDER, corr);
	float predErrFwd = g729Levinson(corr, lpc, refl, G729_LPC_ORDER);
	g729AzLsp(lpc, lspNew, state->lspOld);
	g729IntLpc(state->lspOld, lspNew, lsfInt, lsfNew, azBoth);

	if (vadEnable != 0) {
		int32_t vadFlag = g729VadDecisionFull(&state->vad, refl, lsfNew, corr, state->speechPtr);
		if (vadFlag == 0) {
			g729CodCng(state, corr, prm, azBoth);
			state->vad.prevVadDecision = 0;
			for (int i = 0; i < G729_PAST_SPEECH_LEN - G729_FRAME_LEN; i++)
				state->oldSpeech[i] = state->oldSpeech[i + G729_FRAME_LEN];
			for (int i = 0; i < G729_PITCH_MAX; i++)
				state->oldWsp[i] = state->oldWsp[i + G729_FRAME_LEN];
			for (int i = 0; i < G729_PITCH_MAX + G729_INTERPOL_LEN; i++)
				state->oldExc[i] = state->oldExc[i + G729_FRAME_LEN];
			return 0;
		}
		state->vad.prevVadDecision = 1;
	}

	int32_t isBwdMode = 0;
	if (rate == G729_RATE_11800) {
		float predGainFwd = 10.0f * g729Log10f(corr[0] / (predErrFwd > 1e-6f ? predErrFwd : 1e-6f));
		float predGainBwd = 10.0f * g729Log10f((state->bwd.autoCorr[0] > 1.0f ? state->bwd.autoCorr[0] : 1.0f) / 100.0f);
		g729MusicDetect(&state->bwd, refl, state->bwd.bwdLpc, state->sharp,
		                10.0f * g729Log10f(corr[0] / (float)G729_LPC_WINDOW_LEN + 1e-6f));
		g729SetLpcMode(&state->bwd, state->speechPtr, &state->bwd.synthBuf[G729_LPC_ORDER_BWD + 40],
		               lpc, state->bwd.bwdLpc, predGainFwd, predGainBwd, &isBwdMode);
	}

	int32_t lspIndices[4] = { 0, 0, 0, 0 };
	g729QuaLsp(lspNew, lspNewQ, lspIndices, state->freqPrev);
	g729IntQlpc(state->lspOldQ, lspNewQ, azBoth);

	for (int i = 0; i < G729_LPC_ORDER; i++) {
		state->lspOld[i] = lspNew[i];
		state->lspOldQ[i] = lspNewQ[i];
	}

	g729PercVarE(lpc, gamma1, gamma2, lsfInt, lsfNew, isBwdMode);

	for (int sub = 0; sub < 2; sub++) {
		const float *curAz = &azBoth[sub * (G729_LPC_ORDER + 1)];
		g729WeightAz(curAz, gamma1[sub], G729_LPC_ORDER, aWeight1);
		g729WeightAz(curAz, gamma2[sub], G729_LPC_ORDER, aWeight2);
		float res[G729_SUBFRAME_LEN];
		g729Residu(aWeight1, &state->speechPtr[sub * G729_SUBFRAME_LEN], res, G729_SUBFRAME_LEN, G729_LPC_ORDER);
		g729SynFilt(aWeight2, res, &state->wspPtr[sub * G729_SUBFRAME_LEN], G729_SUBFRAME_LEN, state->memW, 1, G729_LPC_ORDER);
	}

	int32_t openLag = g729PitchOpenLoopFull(state->wspPtr, G729_PITCH_MIN, G729_PITCH_MAX);
	int32_t lagMin = openLag - 3;
	if (lagMin < G729_PITCH_MIN)
		lagMin = G729_PITCH_MIN;
	int32_t lagMax = lagMin + 6;
	if (lagMax > G729_PITCH_MAX) {
		lagMax = G729_PITCH_MAX;
		lagMin = lagMax - 6;
	}

	prm[0] = (rate == G729_RATE_6400) ? 2 : ((rate == G729_RATE_11800) ? 4 : 3);
	int32_t prmIdx = 1;
	if (rate == G729_RATE_11800)
		prm[prmIdx++] = isBwdMode;
	if (isBwdMode == 0) {
		prm[prmIdx++] = lspIndices[0];
		prm[prmIdx++] = lspIndices[1];
		prm[prmIdx++] = lspIndices[2];
		prm[prmIdx++] = lspIndices[3];
	}

	float bwdIntLpc[G729_LPC_ORDER_BWD + 1];
	if (isBwdMode != 0)
		g729IntBwd(state->bwd.bwdLpcPrev, state->bwd.bwdLpc, bwdIntLpc, G729_LPC_ORDER_BWD);

	for (int sub = 0; sub < 2; sub++) {
		int32_t curOrder = (isBwdMode != 0) ? G729_LPC_ORDER_BWD : G729_LPC_ORDER;
		const float *curAz = (isBwdMode != 0)
		                     ? ((sub == 0) ? bwdIntLpc : state->bwd.bwdLpc)
		                     : &azBoth[sub * (G729_LPC_ORDER + 1)];
		float impulse[G729_SUBFRAME_LEN];
		float xn[G729_SUBFRAME_LEN];
		float xn2[G729_SUBFRAME_LEN];
		float filteredPitch[G729_SUBFRAME_LEN];
		float codeVec[G729_SUBFRAME_LEN];
		float filteredCode[G729_SUBFRAME_LEN];
		float gCoeff[5];

		g729WeightAz(curAz, gamma1[sub], curOrder, aWeight1);
		g729WeightAz(curAz, gamma2[sub], curOrder, aWeight2);

		float unitImpulse[G729_SUBFRAME_LEN];
		sceClibMemset(unitImpulse, 0, sizeof(unitImpulse));
		unitImpulse[0] = 1.0f;
		float tmpMem[G729_LPC_ORDER_BWD];
		sceClibMemset(tmpMem, 0, sizeof(tmpMem));
		g729SynFilt(aWeight2, unitImpulse, impulse, G729_SUBFRAME_LEN, tmpMem, 0, curOrder);

		float *subExc = &state->excPtr[sub * G729_SUBFRAME_LEN];
		g729Residu(curAz, &state->speechPtr[sub * G729_SUBFRAME_LEN], subExc, G729_SUBFRAME_LEN, curOrder);
		g729SynFilt(aWeight2, subExc, xn, G729_SUBFRAME_LEN, state->memW0, 0, G729_LPC_ORDER);

		int32_t frac = 0;
		int32_t lag = g729PitchFr3(subExc, xn, impulse, lagMin, lagMax, sub, &frac, rate);
		int32_t pitchCode = g729EncLag3(lag, frac, &lagMin, &lagMax, sub, rate);

		g729PredLt3Full(subExc, lag, frac);
		g729Convolve(subExc, impulse, filteredPitch, G729_SUBFRAME_LEN);

		float gpEst = g729ComputePitchGain(xn, filteredPitch, gCoeff);
		for (int i = 0; i < G729_SUBFRAME_LEN; i++)
			xn2[i] = xn[i] - gpEst * filteredPitch[i];

		prm[prmIdx++] = pitchCode;
		if (sub == 0 && rate != G729_RATE_6400)
			prm[prmIdx++] = g729ParityPitch(pitchCode);

		if (rate == G729_RATE_6400) {
			int32_t signMask = 0;
			int32_t cbIdx = g729AcelpCodebook64k(xn2, impulse, lag, state->sharp, codeVec, filteredCode, &signMask);
			prm[prmIdx++] = cbIdx;
			prm[prmIdx++] = signMask;
		} else if (rate == G729_RATE_11800) {
			int32_t trackWords[5];
			if (isBwdMode == 0)
				g729SearchAcelp10i40(xn2, impulse, lag, state->sharp, codeVec, filteredCode, trackWords);
			else
				g729AcelpCodebook118k(xn2, impulse, lag, state->sharp, isBwdMode, codeVec, filteredCode, trackWords);
			int32_t wordCount = (isBwdMode != 0) ? 3 : 5;
			for (int w = 0; w < wordCount; w++)
				prm[prmIdx++] = trackWords[w];
		} else {
			int32_t signMask = 0;
			int32_t cbIdx = g729AcelpCodebook8k(xn2, impulse, lag, state->sharp, sub, codeVec, filteredCode, &signMask);
			prm[prmIdx++] = cbIdx;
			prm[prmIdx++] = signMask;
		}

		/* Compute cross-terms for joint conjugate-structured gain VQ */
		float y2y2 = 0.01f;
		float xy2 = 0.0f;
		float y1y2 = 0.0f;
		for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
			y2y2 += filteredCode[i] * filteredCode[i];
			xy2 += xn[i] * filteredCode[i];
			y1y2 += filteredPitch[i] * filteredCode[i];
		}
		gCoeff[2] = y2y2;
		gCoeff[3] = -2.0f * xy2;
		gCoeff[4] = y1y2;

		float gainPitch = 0.0f;
		float gainCode = 0.0f;
		int32_t tameFlag = g729TestExcErr(state->excErr, lag, frac);
		int32_t gainIdx;
		if (rate == G729_RATE_6400)
			gainIdx = g729QuaGain64k(codeVec, gCoeff, &gainPitch, &gainCode, tameFlag, state->pastQuaEnergy);
		else
			gainIdx = g729QuaGain8k(codeVec, gCoeff, &gainPitch, &gainCode, tameFlag, state->pastQuaEnergy);
		g729UpdateExcErr(state->excErr, gainPitch, lag);
		prm[prmIdx++] = gainIdx;

		state->sharp = gainPitch;
		if (state->sharp > 0.7945f)
			state->sharp = 0.7945f;
		if (state->sharp < 0.2f)
			state->sharp = 0.2f;

		for (int i = 0; i < G729_SUBFRAME_LEN; i++)
			subExc[i] = gainPitch * subExc[i] + gainCode * codeVec[i];

		g729SynFilt(curAz, subExc, &frameSynth[sub * G729_SUBFRAME_LEN], G729_SUBFRAME_LEN, state->memSyn, 1, curOrder);
	}

	if (rate == G729_RATE_11800)
		g729BwdLpcAnalysis(&state->bwd, frameSynth);

	for (int i = 0; i < G729_PAST_SPEECH_LEN - G729_FRAME_LEN; i++)
		state->oldSpeech[i] = state->oldSpeech[i + G729_FRAME_LEN];
	for (int i = 0; i < G729_PITCH_MAX; i++)
		state->oldWsp[i] = state->oldWsp[i + G729_FRAME_LEN];
	for (int i = 0; i < G729_PITCH_MAX + G729_INTERPOL_LEN; i++)
		state->oldExc[i] = state->oldExc[i + G729_FRAME_LEN];

	return 0;
}
