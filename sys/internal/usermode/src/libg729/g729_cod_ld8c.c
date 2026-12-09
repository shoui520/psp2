#include "g729_internal.h"

__attribute__((noinline))
void g729InitCoderLd8c(int32_t vadEnable, G729CoderState *coder)
{
	/* the initial LSPs, cos(i * pi / 11) for i = 1..10 */
	static const float lspInit[G729_LPC_ORDER] = {
		0.95949297f, 0.84125353f, 0.65486073f, 0.41541501f, 0.14231484f,
		-0.14231484f, -0.41541501f, -0.65486073f, -0.84125353f, -0.95949297f
	};

	coder->newSpeech = &coder->oldSpeech[160];
	coder->speech = &coder->oldSpeech[120];
	coder->pWindow = &coder->oldSpeech[0];
	coder->wsp = &coder->oldWsp[143];
	coder->exc = &coder->oldExc[154];
	coder->zero = &coder->aiZero[31];
	coder->error = &coder->errorBuf[0];

	for (int32_t i = 0; i < G729_LPC_WINDOW_LEN; i++)
		coder->oldSpeech[i] = 0.0f;
	for (int32_t i = 0; i < 154; i++)
		coder->oldExc[i] = 0.0f;
	for (int32_t i = 0; i < 143; i++)
		coder->oldWsp[i] = 0.0f;
	for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++) {
		coder->memSyn[i] = 0.0f;
		coder->memW[i] = 0.0f;
		coder->memW0[i] = 0.0f;
		coder->memErr[i] = 0.0f;
	}
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		coder->zero[i] = 0.0f;

	coder->sharp = 0.2f;
	for (int32_t i = 0; i < G729_LPC_ORDER; i++) {
		coder->lspOld[i] = lspInit[i];
		coder->lspOldQ[i] = lspInit[i];
	}
	for (int32_t i = 0; i < 5; i++) {
		coder->pastLag[i] = 20;
		coder->pastGain[i] = 0.7f;
	}

	g729LspEncwReset(coder->freqPrev);
	g729InitExcErr(&coder->cngCommon);

	if (vadEnable == 1) {
		coder->pastVad = 1;
		coder->ppastVad = 1;
		coder->seed = 11111U;
		g729VadInit(coder);
	}

	for (int32_t i = 0; i < 145; i++)
		coder->synthBuf[i] = 0.0f;
	coder->synth = &coder->synthBuf[65];

	coder->bwdDominant = 0;
	coder->statBwd = 0;
	coder->valStatBwd = 0;
	coder->prevLpcMode = 0;
	coder->cStatBwd = 1.1f;
	coder->globalStat = 10000;

	for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++) {
		coder->rexp[i] = 0.0f;
		coder->aBwdMem[i] = 0.0f;
		coder->oldABwd[i] = 0.0f;
		coder->oldABwdPrev[i] = 0.0f;
	}
	coder->oldABwd[0] = 1.0f;
	coder->oldABwdPrev[0] = 1.0f;
	coder->oldRcBwd[0] = 0.0f;
	coder->oldRcBwd[1] = 0.0f;

	for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
		coder->oldAFwd[i] = 0.0f;
	coder->oldAFwd[0] = 1.0f;
	coder->oldRcFwd[0] = 0.0f;
	coder->oldRcFwd[1] = 0.0f;

	coder->pwfSmooth = 1;
	coder->musMeanPg = 0.5f;
	for (int32_t i = 0; i < 4; i++)
		coder->pastQuaEnergy[i] = -14.0f;
}

__attribute__((noinline))
int32_t g729CoderLd8c(int32_t *prm, int32_t frameNum, int32_t vadEnable, uint32_t rate, G729CoderState *coder)
{
	float aBwdT[2 * (G729_LPC_ORDER_BWD + 1)];
	float aT[2 * (G729_LPC_ORDER + 1)];
	float aqT[2 * (G729_LPC_ORDER + 1)];
	float ap1[G729_LPC_ORDER_BWD + 1];
	float ap2[G729_LPC_ORDER_BWD + 1];
	float rAuto[G729_LPC_ORDER + 3];
	float rAutoRaw[G729_LPC_ORDER + 1];
	float rcFwd[G729_LPC_ORDER];
	float rBwd[G729_LPC_ORDER_BWD + 1];
	float rcBwd[G729_LPC_ORDER_BWD];
	float lspNew[G729_LPC_ORDER];
	float lspNewQ[G729_LPC_ORDER];
	float lsfInt[G729_LPC_ORDER];
	float lsfNew[G729_LPC_ORDER];
	float freqCur[G729_LPC_ORDER];
	float freqPrevBuf[G729_MA_NP][G729_LPC_ORDER];
	float impulse[G729_SUBFRAME_LEN];
	float targetXn[G729_SUBFRAME_LEN];
	float targetXn2[G729_SUBFRAME_LEN];
	float code[G729_SUBFRAME_LEN];
	float filtPitch[G729_SUBFRAME_LEN];
	float filtCode[G729_SUBFRAME_LEN];
	float resSubfr[G729_SUBFRAME_LEN];
	float gCoeff[5];
	int32_t lspPrm[2];
	int32_t vad = 1;
	float energyDb = 0.0f;
	int32_t lpcMode = 0;

	/* Forward LPC analysis */
	g729Autocorr(coder->pWindow, rAuto);
	for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
		rAutoRaw[i] = rAuto[i];
	g729LagWindow(G729_LPC_ORDER + 2, rAuto);
	g729Levinson(G729_LPC_ORDER, rAuto, &aT[G729_LPC_ORDER + 1], rcFwd, coder->oldAFwd, coder->oldRcFwd);
	g729AzLsp(&aT[G729_LPC_ORDER + 1], lspNew, coder->lspOld);

	/* VAD, music detection, and CNG autocorrelation history */
	if (vadEnable == 1) {
		g729LspLsf(lspNew, lsfNew, G729_LPC_ORDER);
		g729Vad(lsfNew, rAuto, coder->pWindow, frameNum, coder->pastVad, coder->ppastVad,
		        &vad, &energyDb, coder, rcFwd[1]);
		g729MusDetect((int32_t)rate, rAuto[0], rcFwd, coder->pastLag, coder->pastGain,
		              coder->prevLpcMode, frameNum, coder->pastVad, &vad, energyDb, coder);
		g729UpdateCng(rAutoRaw, vad, coder);
	} else {
		vad = 1;
	}

	/* Backward 30th-order LPC analysis for 11.8 kbps active frames */
	if (rate == G729_RATE_11800 && vad == 1) {
		float *aBwdSecond = &aBwdT[G729_LPC_ORDER_BWD + 1];
		g729AutocorrHybWindow(coder->synthBuf, rBwd, coder->rexp);
		g729LagWindowBwd(rBwd);
		g729Levinson(G729_LPC_ORDER_BWD, rBwd, aBwdSecond, rcBwd, coder->oldABwdPrev, coder->oldRcBwd);

		int32_t unstable = 0;
		for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++) {
			if (aBwdSecond[i] >= 8.0f)
				unstable = 1;
		}
		if (unstable != 0) {
			for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
				aBwdSecond[i] = coder->aBwdMem[i];
		} else {
			for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
				coder->aBwdMem[i] = aBwdSecond[i];
		}
		g729WeightAz(aBwdSecond, 0.98f, G729_LPC_ORDER_BWD, aBwdSecond);
	}

	/* Shift backward synthesis history buffer */
	for (int32_t i = 0; i < 65; i++)
		coder->synthBuf[i] = coder->synthBuf[i + G729_FRAME_LEN];

	/* Forward LPC interpolation */
	if (coder->prevLpcMode != 0) {
		g729LspAz(lspNew, aT);
		g729LspLsf(lspNew, lsfNew, G729_LPC_ORDER);
		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			lsfInt[i] = lsfNew[i];
	} else {
		g729IntLpc(coder->lspOld, lspNew, lsfInt, lsfNew, aT);
	}

	/* LSP quantization and forward/backward LPC mode selection */
	if (vad == 1) {
		g729QuaLsp(lspNew, lspNewQ, lspPrm, coder->freqPrev, freqCur, &coder->cngCommon);
		if (coder->prevLpcMode != 0) {
			g729LspAz(lspNewQ, &aqT[G729_LPC_ORDER + 1]);
			for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
				aqT[i] = aqT[G729_LPC_ORDER + 1 + i];
		} else {
			g729IntQlpc(coder->lspOldQ, lspNewQ, aqT);
		}

		if (rate == G729_RATE_11800) {
			g729SetLpcMode(coder->speech, aqT, aBwdT, &lpcMode, lspNew, coder->lspOld,
			               &coder->bwdDominant, coder->prevLpcMode, coder->oldABwd,
			               &coder->cStatBwd, &coder->globalStat, &coder->statBwd,
			               &coder->valStatBwd, coder);
		} else {
			g729SetStatBwd(&lpcMode, &coder->bwdDominant, &coder->cStatBwd, &coder->globalStat);
		}
	} else {
		g729SetStatBwd(&lpcMode, &coder->bwdDominant, &coder->cStatBwd, &coder->globalStat);
	}

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		coder->lspOld[i] = lspNew[i];

	/* Perceptual weighting filter parameters and weighted speech wsp[] */
	const float *pwfFilter;
	uint32_t pwfOrder;
	int32_t pwfStride;
	int32_t memWOff;

	if (lpcMode != 0) {
		if (coder->bwdDominant != 0) {
			pwfOrder = G729_LPC_ORDER_BWD;
			pwfStride = G729_LPC_ORDER_BWD + 1;
			memWOff = 0;
			pwfFilter = aBwdT;
		} else {
			pwfOrder = G729_LPC_ORDER;
			pwfStride = G729_LPC_ORDER + 1;
			memWOff = 20;
			pwfFilter = aT;
		}
		g729PwfGamma(coder->gamma1, coder->gamma2, coder->bwdDominant);
	} else {
		pwfFilter = (coder->bwdDominant != 0) ? aqT : aT;
		pwfOrder = G729_LPC_ORDER;
		pwfStride = G729_LPC_ORDER + 1;
		memWOff = 20;
		g729PercVar(coder->gamma1, coder->gamma2, lsfInt, lsfNew, rcFwd, coder);
	}

	for (int32_t subIdx = 0; subIdx < 2; subIdx++) {
		const float *curPwf = &pwfFilter[subIdx * pwfStride];
		int32_t subfr = subIdx * G729_SUBFRAME_LEN;
		g729WeightAz(curPwf, coder->gamma1[subIdx], pwfOrder, ap1);
		g729WeightAz(curPwf, coder->gamma2[subIdx], pwfOrder, ap2);
		g729Residu40(pwfOrder, ap1, &coder->speech[subfr], &coder->wsp[subfr]);
		g729SynFilt(pwfOrder, ap2, &coder->wsp[subfr], &coder->wsp[subfr],
		            G729_SUBFRAME_LEN, &coder->memW[memWOff]);
		for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
			coder->memW[i] = coder->wsp[subfr + 10 + i];
	}

	/* DTX / CNG inactive frame branch */
	if (vad == 0) {
		for (int32_t i = 0; i < G729_MA_NP; i++) {
			for (int32_t j = 0; j < G729_LPC_ORDER; j++)
				freqPrevBuf[i][j] = coder->freqPrev[i][j];
		}

		g729CodCng(coder->exc, coder->pastVad, coder->lspOldQ, coder->oldAFwd, coder->oldRcFwd,
		           aqT, prm, freqPrevBuf, &coder->seed, coder);

		for (int32_t i = 0; i < G729_MA_NP; i++) {
			for (int32_t j = 0; j < G729_LPC_ORDER; j++)
				coder->freqPrev[i][j] = freqPrevBuf[i][j];
		}

		coder->ppastVad = coder->pastVad;
		coder->pastVad = vad;

		for (int32_t subIdx = 0; subIdx < 2; subIdx++) {
			int32_t subfr = subIdx * G729_SUBFRAME_LEN;
			const float *curA = &aT[subIdx * (G729_LPC_ORDER + 1)];
			const float *curAq = &aqT[subIdx * (G729_LPC_ORDER + 1)];

			g729WeightAz(curA, coder->gamma1[subIdx], G729_LPC_ORDER, ap1);
			g729WeightAz(curA, coder->gamma2[subIdx], G729_LPC_ORDER, ap2);
			g729SynFilt(G729_LPC_ORDER, curAq, &coder->exc[subfr], &coder->synth[subfr],
			            G729_SUBFRAME_LEN, &coder->memSyn[20]);
			for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
				coder->memSyn[i] = coder->synth[subfr + 10 + i];

			for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
				coder->error[i] = coder->speech[subfr + i] - coder->synth[subfr + i];
			g729Residu40(G729_LPC_ORDER, ap1, coder->error, targetXn);
			g729SynFilt(G729_LPC_ORDER, ap2, targetXn, targetXn,
			            G729_SUBFRAME_LEN, &coder->memW0[20]);

			for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++) {
				coder->memW0[i] = targetXn[10 + i];
				coder->memErr[i] = coder->error[10 + i];
			}

			for (int32_t i = 0; i < 4; i++)
				coder->pastGain[i] = coder->pastGain[i + 1];
			coder->pastGain[4] = 0.5f;
		}

		for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
			coder->oldABwd[i] = aqT[G729_LPC_ORDER + 1 + i];
		for (int32_t i = G729_LPC_ORDER + 1; i <= G729_LPC_ORDER_BWD; i++)
			coder->oldABwd[i] = 0.0f;

		coder->prevLpcMode = lpcMode;
		coder->sharp = 0.2f;

		for (int32_t i = 0; i < 160; i++)
			coder->oldSpeech[i] = coder->oldSpeech[i + G729_FRAME_LEN];
		for (int32_t i = 0; i < 143; i++)
			coder->oldWsp[i] = coder->oldWsp[i + G729_FRAME_LEN];
		for (int32_t i = 0; i < 154; i++)
			coder->oldExc[i] = coder->oldExc[i + G729_FRAME_LEN];
		return 0;
	}

	/* Active speech frame branch */
	prm[0] = (int32_t)rate + 2;

	const float *synFilter;
	uint32_t synOrder;
	int32_t synMemOff;

	if (lpcMode != 0) {
		if (coder->bwdDominant == 0) {
			for (int32_t i = G729_LPC_ORDER + 1; i <= G729_LPC_ORDER_BWD; i++)
				coder->aiZero[i] = 0.0f;
		}
		for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
			coder->oldABwd[i] = aBwdT[G729_LPC_ORDER_BWD + 1 + i];
		synFilter = aBwdT;
		synOrder = G729_LPC_ORDER_BWD;
		synMemOff = 0;
	} else {
		for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
			coder->oldABwd[i] = aqT[G729_LPC_ORDER + 1 + i];
		for (int32_t i = G729_LPC_ORDER + 1; i <= G729_LPC_ORDER_BWD; i++) {
			coder->oldABwd[i] = 0.0f;
			coder->aiZero[i] = 0.0f;
		}
		synFilter = aqT;
		synOrder = G729_LPC_ORDER;
		synMemOff = 20;
	}

	if (vadEnable == 1) {
		coder->seed = 11111U;
		coder->ppastVad = coder->pastVad;
		coder->pastVad = vad;
	}

	int32_t *prmPtr = prm + 1;
	if (rate == G729_RATE_11800)
		*prmPtr++ = lpcMode;

	if (lpcMode == 0) {
		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			coder->lspOldQ[i] = lspNewQ[i];
		g729LspPrevUpdate(freqCur, coder->freqPrev);
		*prmPtr++ = lspPrm[0];
		*prmPtr++ = lspPrm[1];
	}

	/* Open-loop pitch analysis and lag history smoothing */
	int32_t openLag = g729PitchOl(coder->wsp, G729_FRAME_LEN);
	for (int32_t i = 0; i < 4; i++)
		coder->pastLag[i] = coder->pastLag[i + 1];

	int32_t lagSum = coder->pastLag[0] + coder->pastLag[1] + coder->pastLag[2] + coder->pastLag[3];
	int32_t avgLag = (int32_t)((float)lagSum * 0.25f + 0.5f);
	int32_t halfDiff = openLag / 2 - avgLag;
	if (halfDiff < 0)
		halfDiff = -(openLag / 2) - avgLag;
	if (halfDiff <= 2) {
		coder->pastLag[4] = openLag / 2;
	} else {
		int32_t thirdDiff = openLag / 3 - avgLag;
		if (thirdDiff < 0)
			thirdDiff = -(openLag / 3) - avgLag;
		coder->pastLag[4] = (thirdDiff <= 2) ? (openLag / 3) : openLag;
	}

	int32_t lagMin = openLag - 3;
	if (lagMin < G729_PITCH_MIN)
		lagMin = G729_PITCH_MIN;
	int32_t lagMax = lagMin + 6;
	if (lagMax > G729_PITCH_MAX) {
		lagMax = G729_PITCH_MAX;
		lagMin = G729_PITCH_MAX - 6;
	}

	/* Subframe loop */
	for (int32_t subIdx = 0; subIdx < 2; subIdx++) {
		int32_t subfr = subIdx * G729_SUBFRAME_LEN;
		const float *curPwf = &pwfFilter[subIdx * pwfStride];
		const float *curSyn = &synFilter[subIdx * (int32_t)(synOrder + 1U)];

		g729WeightAz(curPwf, coder->gamma1[subIdx], pwfOrder, ap1);
		g729WeightAz(curPwf, coder->gamma2[subIdx], pwfOrder, ap2);

		for (uint32_t i = 0; i <= pwfOrder; i++)
			coder->aiZero[i] = ap1[i];

		g729SynFilt(synOrder, curSyn, coder->aiZero, impulse, G729_SUBFRAME_LEN, coder->zero);
		g729SynFilt(pwfOrder, ap2, impulse, impulse, G729_SUBFRAME_LEN, coder->zero);

		g729Residu40(synOrder, curSyn, &coder->speech[subfr], &coder->exc[subfr]);
		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			resSubfr[i] = coder->exc[subfr + i];

		g729SynFilt(synOrder, curSyn, &coder->exc[subfr], coder->error,
		            G729_SUBFRAME_LEN, &coder->memErr[synMemOff]);
		g729Residu40(pwfOrder, ap1, coder->error, targetXn);
		g729SynFilt(pwfOrder, ap2, targetXn, targetXn,
		            G729_SUBFRAME_LEN, &coder->memW0[memWOff]);

		int32_t pitchFrac = 0;
		int32_t pitchLag = g729PitchFr3(&coder->exc[subfr], targetXn, impulse,
		                                G729_SUBFRAME_LEN, lagMin, lagMax, subfr,
		                                &pitchFrac, (int32_t)rate);
		int32_t lagIdx = g729EncLag3(pitchLag, pitchFrac, &lagMin, &lagMax,
		                             G729_PITCH_MIN, G729_PITCH_MAX, subfr, (int32_t)rate);
		*prmPtr++ = lagIdx;

		if (subfr == 0 && rate != G729_RATE_6400) {
			int32_t parity = g729ParityPitch(lagIdx);
			if (rate == G729_RATE_11800)
				parity ^= ((lagIdx >> 1) & 1);
			*prmPtr++ = parity;
		}

		g729PredLt3(&coder->exc[subfr], pitchLag, pitchFrac, G729_SUBFRAME_LEN);
		g729Convolve(&coder->exc[subfr], impulse, filtPitch, G729_SUBFRAME_LEN);

		float gainPit = g729Gpitch(targetXn, filtPitch, gCoeff, G729_SUBFRAME_LEN);
		int32_t tameFlag = g729TestErr(pitchLag, pitchFrac, &coder->cngCommon);
		if (tameFlag == 1 && gainPit > 0.95f)
			gainPit = 0.95f;

		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			targetXn2[i] = targetXn[i] - filtPitch[i] * gainPit;

		float gainCod = 0.0f;
		int32_t gainIdx;
		int32_t signBits = 0;

		switch (rate) {
		case G729_RATE_6400:
			*prmPtr++ = g729AcelpCode64k(targetXn2, impulse, pitchLag, coder->sharp,
			                             code, filtCode, &signBits);
			*prmPtr++ = signBits;
			g729CorrXy2(targetXn, filtPitch, filtCode, gCoeff);
			gainIdx = g729QuaGain6k(code, gCoeff, G729_SUBFRAME_LEN, &gainPit, &gainCod, tameFlag, coder);
			break;
		case G729_RATE_8000:
			*prmPtr++ = g729AcelpCode8k(targetXn2, impulse, pitchLag, coder->sharp,
			                            code, filtCode, &signBits);
			*prmPtr++ = signBits;
			g729CorrXy2(targetXn, filtPitch, filtCode, gCoeff);
			gainIdx = g729QuaGain(code, gCoeff, G729_SUBFRAME_LEN, &gainPit, &gainCod, tameFlag, coder);
			break;
		case G729_RATE_11800:
			if (pitchLag < G729_SUBFRAME_LEN) {
				for (int32_t i = pitchLag; i < G729_SUBFRAME_LEN; i++)
					impulse[i] += impulse[i - pitchLag] * coder->sharp;
			}
			for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
				resSubfr[i] -= coder->exc[subfr + i] * gainPit;

			if (lpcMode != 0)
				g729AcelpCode12p(targetXn2, resSubfr, impulse, code, filtCode, prmPtr);
			else
				g729AcelpCode10p(targetXn2, resSubfr, impulse, code, filtCode, prmPtr);
			prmPtr += 5;

			if (pitchLag < G729_SUBFRAME_LEN) {
				for (int32_t i = pitchLag; i < G729_SUBFRAME_LEN; i++)
					code[i] += code[i - pitchLag] * coder->sharp;
			}
			g729CorrXy2(targetXn, filtPitch, filtCode, gCoeff);
			gainIdx = g729QuaGain(code, gCoeff, G729_SUBFRAME_LEN, &gainPit, &gainCod, tameFlag, coder);
			break;
		default:
			coder->cngCommon.internalError = 259;
			return -1;
		}

		*prmPtr++ = gainIdx;

		for (int32_t i = 0; i < 4; i++)
			coder->pastGain[i] = coder->pastGain[i + 1];
		coder->pastGain[4] = gainPit;

		coder->sharp = gainPit;
		if (coder->sharp > 0.7945f)
			coder->sharp = 0.7945f;
		else if (coder->sharp < 0.2f)
			coder->sharp = 0.2f;

		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			coder->exc[subfr + i] = coder->exc[subfr + i] * gainPit + code[i] * gainCod;

		g729UpdateExcErr(pitchLag, &coder->cngCommon, gainPit);

		g729SynFilt(synOrder, curSyn, &coder->exc[subfr], &coder->synth[subfr],
		            G729_SUBFRAME_LEN, &coder->memSyn[synMemOff]);

		for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++) {
			coder->memSyn[i] = coder->synth[subfr + 10 + i];
			coder->memErr[i] = coder->speech[subfr + 10 + i] - coder->synth[subfr + 10 + i];
			coder->memW0[i] = targetXn[10 + i] - filtPitch[10 + i] * gainPit - filtCode[10 + i] * gainCod;
		}
	}

	/* Shift frame history buffers */
	for (int32_t i = 0; i < 160; i++)
		coder->oldSpeech[i] = coder->oldSpeech[i + G729_FRAME_LEN];
	for (int32_t i = 0; i < 143; i++)
		coder->oldWsp[i] = coder->oldWsp[i + G729_FRAME_LEN];
	for (int32_t i = 0; i < 154; i++)
		coder->oldExc[i] = coder->oldExc[i + G729_FRAME_LEN];

	coder->prevLpcMode = lpcMode;
	return 0;
}
