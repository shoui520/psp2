#include "g729_internal.h"

void g729PostProcessInit(G729HpfState *hpf)
{
	hpf->xHistPrev = 0.0f;
	hpf->xHistPrevPrev = 0.0f;
	hpf->yHistPrev = 0.0f;
	hpf->yHistPrevPrev = 0.0f;
}

void g729PostProcess(float *signal, int32_t length, G729HpfState *hpf)
{
	for (int32_t i = 0; i < length; i++) {
		float xPrevPrev = hpf->xHistPrev;
		float xCur = signal[i];
		float yOut = 0.93980581f * xCur
		           - 1.8795834f * hpf->xHistPrev
		           + 0.93980581f * hpf->xHistPrevPrev
		           + 1.9330735f * hpf->yHistPrev
		           - 0.93589199f * hpf->yHistPrevPrev;
		hpf->xHistPrevPrev = xPrevPrev;
		hpf->xHistPrev = xCur;
		hpf->yHistPrevPrev = hpf->yHistPrev;
		hpf->yHistPrev = yOut;
		signal[i] = yOut;
	}
}

void g729PostFilterInit(G729PostFilterState *pf)
{
	sceClibMemset(pf, 0, sizeof(G729PostFilterState));
	pf->pastGain = 1.0f;
	pf->gammaDen = 0.70f;
	pf->gammaNum = 0.65f;
	pf->gammaHarm = 0.25f;
	pf->lpcOrder = G729_LPC_ORDER;
	pf->shortTermOrder = 60;
}

void g729PostFilter(int32_t pitchDelay, const float *synthIn, const float *lpc, float *synthOut, int32_t *voicing, int32_t maxOrder, int32_t order, G729PostFilterState *pf)
{
	float aNum[G729_LPC_ORDER_BWD + 1];
	float ltOut[G729_SUBFRAME_LEN];

	if (order >= G729_LPC_ORDER_BWD) {
		g729PostFilterBwd30(pitchDelay, synthIn, lpc, synthOut, voicing, pf);
		return;
	}

	/* Shift residual history buffer and compute numerator-weighted residual */
	for (int i = 0; i < G729_PITCH_MAX + 10; i++)
		pf->resBuf[i] = pf->resBuf[i + G729_SUBFRAME_LEN];

	float *curRes = &pf->resBuf[G729_PITCH_MAX + 10];
	g729WeightAz(lpc, pf->gammaNum, order, aNum);
	g729Residu(aNum, synthIn, curRes, G729_SUBFRAME_LEN, order);

	int32_t localVoicing = 0;
	g729PostFilterLongTerm(pitchDelay, curRes, ltOut, &localVoicing, maxOrder);
	g729PostFilterShortTerm(ltOut, lpc, synthOut, order, pf);

	if (voicing != NULL)
		*voicing = localVoicing;
}

void g729PostFilterShort(const float *synthIn, const float *lpc, const int32_t *pitchDelays, float *synthOut, G729PostFilterState *pf)
{
	int32_t voicing = 0;
	g729PostFilter(pitchDelays[0], &synthIn[0], &lpc[0], &synthOut[0], &voicing, 20, G729_LPC_ORDER, pf);
	g729PostFilter(pitchDelays[1], &synthIn[G729_SUBFRAME_LEN], &lpc[G729_LPC_ORDER + 1],
	               &synthOut[G729_SUBFRAME_LEN], &voicing, 20, G729_LPC_ORDER, pf);
}

void g729InitDecoder(G729DecoderCoreState *state)
{
	sceClibMemset(state, 0, sizeof(G729DecoderCoreState));
	state->excPtr = &state->oldExc[G729_PITCH_MAX + G729_INTERPOL_LEN];
	state->sharp = 0.2f;
	state->oldT0 = 60;
	state->prngSeed = 21845U;
	state->lastOrder = G729_LPC_ORDER;
	state->lastRate = (int32_t)G729_BITS_8000;
	state->bwd.bwdLpc[0] = 1.0f;
	state->bwd.bwdLpcPrev[0] = 1.0f;

	for (int i = 0; i < G729_LPC_ORDER; i++) {
		state->lspOld[i] = g_g729LspInit[i];
		for (int k = 0; k < G729_MA_NP; k++)
			state->freqPrev[k][i] = (float)(i + 1) * 0.28559933f;
	}
	for (int i = 0; i < 4; i++)
		state->pastQuaEnergy[i] = -14.0f;
}

void g729DecodeFrame(const int32_t *prm, int32_t voicing, float *synthOut, float *azDec, int32_t *pitchDelays, int32_t *outOrder, G729DecoderCoreState *state)
{
	int32_t bfi = prm[0];
	int32_t frameType = prm[1];
	float lspNew[G729_LPC_ORDER];

	(void)voicing;
	*outOrder = G729_LPC_ORDER;

	if (frameType == 0 || frameType == 1) {
		g729DecCng(state, prm, synthOut, azDec, pitchDelays);
		for (int i = 0; i < G729_PITCH_MAX + G729_INTERPOL_LEN; i++)
			state->oldExc[i] = state->oldExc[i + G729_FRAME_LEN];
		state->prevBfi = bfi;
		state->prevFrameType = frameType;
		return;
	}

	uint32_t rate = (frameType == 2) ? G729_RATE_6400 : ((frameType == 4) ? G729_RATE_11800 : G729_RATE_8000);
	int32_t prmIdx = 2;
	int32_t isBwdMode = 0;
	if (frameType == 4) {
		isBwdMode = prm[prmIdx++];
		if (isBwdMode != 0)
			*outOrder = G729_LPC_ORDER_BWD;
	}

	float bwdIntLpc[G729_LPC_ORDER_BWD + 1];
	if (isBwdMode == 0) {
		g729DecLsp(&prm[prmIdx], lspNew, bfi, state->freqPrev);
		prmIdx += 4;
		g729IntQlpc(state->lspOld, lspNew, azDec);
		for (int i = 0; i < G729_LPC_ORDER; i++)
			state->lspOld[i] = lspNew[i];
	} else {
		g729IntBwd(state->bwd.bwdLpcPrev, state->bwd.bwdLpc, bwdIntLpc, G729_LPC_ORDER_BWD);
		for (int i = 0; i <= G729_LPC_ORDER_BWD; i++) {
			azDec[i] = bwdIntLpc[i];
			azDec[G729_LPC_ORDER_BWD + 1 + i] = state->bwd.bwdLpc[i];
		}
		g729LspDecwResetE(state->bwd.bwdLpc, state->lspOld, state->freqPrev);
	}

	int32_t lagMin = G729_PITCH_MIN;
	int32_t lagMax = G729_PITCH_MAX;
	for (int sub = 0; sub < 2; sub++) {
		int32_t curOrder = (isBwdMode != 0) ? G729_LPC_ORDER_BWD : G729_LPC_ORDER;
		const float *curAz = &azDec[sub * (curOrder + 1)];
		int32_t pitchCode = prm[prmIdx++];
		int32_t parityErr = 0;
		if (sub == 0 && frameType != 2) {
			int32_t parityBit = prm[prmIdx++];
			parityErr = g729CheckParityPitch(pitchCode, parityBit);
		}

		int32_t lag = state->oldT0;
		int32_t frac = 0;
		if (bfi == 0 && parityErr == 0) {
			g729DecLag3(pitchCode, lagMin, lagMax, sub, &lag, &frac, rate);
			if (sub == 0) {
				lagMin = lag - 5;
				if (lagMin < G729_PITCH_MIN)
					lagMin = G729_PITCH_MIN;
				lagMax = lagMin + 9;
				if (lagMax > G729_PITCH_MAX) {
					lagMax = G729_PITCH_MAX;
					lagMin = lagMax - 9;
				}
			}
		} else {
			lag = state->oldT0;
			if (lag < G729_PITCH_MAX)
				state->oldT0++;
			frac = 0;
		}
		state->oldT0 = lag;
		pitchDelays[sub] = lag;

		float *subExc = &state->excPtr[sub * G729_SUBFRAME_LEN];
		g729PredLt3Full(subExc, lag, frac);

		float codeVec[G729_SUBFRAME_LEN];
		if (bfi != 0) {
			g729ConcealHighRate(state, subExc, codeVec, lag, isBwdMode);
		} else if (rate == G729_RATE_6400) {
			int32_t cbIdx = prm[prmIdx++];
			int32_t signMask = prm[prmIdx++];
			g729DecodeAcelp64k(cbIdx, signMask, codeVec);
		} else if (rate == G729_RATE_11800) {
			int32_t wordCount = (isBwdMode != 0) ? 3 : 5;
			g729DecodeAcelp118k(&prm[prmIdx], isBwdMode, codeVec);
			prmIdx += wordCount;
		} else {
			int32_t cbIdx = prm[prmIdx++];
			int32_t signMask = prm[prmIdx++];
			g729DecodeAcelp8k(cbIdx, signMask, codeVec);
		}

		if (lag < G729_SUBFRAME_LEN) {
			for (int i = lag; i < G729_SUBFRAME_LEN; i++)
				codeVec[i] += state->sharp * codeVec[i - lag];
		}

		int32_t gainIdx = prm[prmIdx++];
		if (bfi == 0)
			g729DecGain(gainIdx, codeVec, bfi, &state->gainPitch, &state->gainCode, state->pastQuaEnergy, rate);
		else
			g729GainUpdateErasure(state->pastQuaEnergy);

		g729PhdispFilter(codeVec, state->gainPitch, state->gainCode,
		                 state->prevPitchGainHist, state->prevCodeGainHist,
		                 &state->prevOnsetGain, bfi, rate);

		state->sharp = state->gainPitch;
		if (state->sharp > 0.7945f)
			state->sharp = 0.7945f;
		if (state->sharp < 0.2f)
			state->sharp = 0.2f;

		for (int i = 0; i < G729_SUBFRAME_LEN; i++)
			subExc[i] = state->gainPitch * subExc[i] + state->gainCode * codeVec[i];

		g729SynFilt(curAz, subExc, &synthOut[sub * G729_SUBFRAME_LEN], G729_SUBFRAME_LEN, state->memSyn, 1, curOrder);
	}

	if (rate == G729_RATE_11800)
		g729BwdLpcAnalysis(&state->bwd, synthOut);

	for (int i = 0; i < G729_PITCH_MAX + G729_INTERPOL_LEN; i++)
		state->oldExc[i] = state->oldExc[i + G729_FRAME_LEN];
	state->prevPrevBfi = state->prevBfi;
	state->prevBfi = bfi;
	state->prevFrameType = frameType;
}
