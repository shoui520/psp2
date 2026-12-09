#include "g729_internal.h"

static inline uint16_t g729DecRandom16(uint16_t *seed)
{
	uint16_t next = (uint16_t)((uint32_t)(*seed) * 31821U + 13849U);
	*seed = next;
	return next;
}

__attribute__((noinline))
void g729InitDecodLd8c(G729DecoderCoreState *core)
{
	core->exc = &core->oldExc[154];
	for (int32_t i = 0; i < 154; i++)
		core->oldExc[i] = 0.0f;
	for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
		core->memSyn[i] = 0.0f;
	core->sharp = 0.2f;
	core->oldPitchLag = 60;
	core->oldPitchFrac = 0;
	core->gainCode = 0.0f;
	core->gainPitch = 0.0f;

	g729LspDecwReset(core->freqPrev, core->prevLsp, &core->prevMa);

	core->aBwdMem[0] = 1.0f;
	core->aBwdPrev[0] = 1.0f;
	for (int32_t i = 1; i <= G729_LPC_ORDER_BWD; i++) {
		core->aBwdMem[i] = 0.0f;
		core->aBwdPrev[i] = 0.0f;
	}
	core->cStatBwd = 1.1f;
	core->bwdInterpAlpha = 0.0f;
	core->prevVoicing = 0;
	core->prevBfi = 0;
	core->prevLpcMode = 0;

	core->oldABwd[0] = 1.0f;
	for (int32_t i = 1; i <= G729_LPC_ORDER_BWD; i++)
		core->oldABwd[i] = 0.0f;
	core->prevLagSmooth = 30;
	core->smoothCount = 0;

	for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
		core->rexp[i] = 0.0f;
	core->oldALev[0] = 1.0f;
	for (int32_t i = 1; i <= G729_LPC_ORDER_BWD; i++)
		core->oldALev[i] = 0.0f;
	core->oldRcLev[0] = 0.0f;
	core->oldRcLev[1] = 0.0f;

	core->lastPitchGain = 0.0f;
	core->lastCodeGain = 0.0f;
	core->prevPitchGain = 1.0f;
	core->prevBfiCount = 0;
	core->bwdBfiCount = 0;
	core->seed2 = 21845U;
	core->seed = 11111U;
	core->pastFtyp = 3;
	core->sidSav = 0.0f;
}

__attribute__((noinline))
void g729DecodLd8c(int32_t *prm, int32_t voicing, float *synthBuf, float *azDec, int32_t *t0First, int32_t *bwdDominant, int32_t *mStat, int32_t *mRate, G729DecoderCoreState *core)
{
	float aBwd[G729_LPC_ORDER_BWD + 1];
	float azBwd[2 * (G729_LPC_ORDER_BWD + 1)];
	float azFwd[2 * (G729_LPC_ORDER + 1)];
	float lspNew[G729_LPC_ORDER];
	float rBwd[G729_LPC_ORDER_BWD + 1];
	float rcBwd[G729_LPC_ORDER_BWD];
	float code[G729_SUBFRAME_LEN];
	float excPhDisp[G729_SUBFRAME_LEN];
	int32_t bfi = prm[0];
	int32_t ftyp;
	int32_t rate;
	int32_t lpcMode;
	int32_t *prmPtr;

	if (bfi == 1) {
		ftyp = core->pastFtyp;
		if (ftyp == 1)
			ftyp = 0;
		prm[1] = ftyp;
	} else {
		ftyp = prm[1];
	}
	*mRate = ftyp;
	rate = ftyp - 2;

	if (rate == 2) {
		if (bfi != 0) {
			lpcMode = core->prevLpcMode;
			prm[2] = lpcMode;
		} else {
			lpcMode = prm[2];
		}
		prmPtr = &prm[3];
		if (core->prevBfi != 0)
			voicing = core->prevVoicing;
	} else {
		lpcMode = 0;
		prmPtr = &prm[2];
	}

	if (bfi == 0) {
		core->prevBfiCount = 0;
		core->prevPitchGain = 1.0f;
	}

	if (rate == 2) {
		g729AutocorrHybWindow(synthBuf, rBwd, core->rexp);
		g729LagWindowBwd(rBwd);
		g729Levinson(G729_LPC_ORDER_BWD, rBwd, aBwd, rcBwd, core->oldALev, core->oldRcLev);

		int32_t unstable = 0;
		for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++) {
			if (aBwd[i] >= 8.0f)
				unstable = 1;
		}
		if (unstable != 0) {
			for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
				aBwd[i] = core->aBwdPrev[i];
		} else {
			for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
				core->aBwdPrev[i] = aBwd[i];
		}
		g729WeightAz(aBwd, 0.98f, G729_LPC_ORDER_BWD, aBwd);
	}

	for (int32_t i = 0; i < 65; i++)
		synthBuf[i] = synthBuf[i + G729_FRAME_LEN];

	if (lpcMode == 1 && core->bwdInterpAlpha != 0.0f) {
		float alpha = core->bwdInterpAlpha;
		float oneMinusAlpha = 1.0f - alpha;
		for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
			aBwd[i] = aBwd[i] * oneMinusAlpha + core->aBwdMem[i] * alpha;
	}

	if (bfi != 0 && core->prevBfi == 0 && core->pastFtyp > 3) {
		for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
			core->aBwdMem[i] = aBwd[i];
	}

	if (ftyp > 1) {
		const float *lpcCur;
		uint32_t lpcOrder;
		int32_t lpcStep;
		float *memSynPtr;

		core->seed = 11111U;
		if (lpcMode != 0) {
			for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
				azBwd[G729_LPC_ORDER_BWD + 1 + i] = aBwd[i];
			g729IntBwd(azBwd, core->oldABwd, &core->cStatBwd);
			for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
				core->oldABwd[i] = aBwd[i];
			lpcCur = azBwd;
			lpcOrder = G729_LPC_ORDER_BWD;
			lpcStep = G729_LPC_ORDER_BWD + 1;
			memSynPtr = &core->memSyn[0];
		} else {
			g729DLsp(prmPtr, lspNew, bfi, core->freqPrev, core->prevLsp, &core->prevMa, &core->cngCommon);
			prmPtr += 2;
			if (core->prevLpcMode != 0) {
				g729LspAz(lspNew, azFwd);
				for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
					azFwd[G729_LPC_ORDER + 1 + i] = azFwd[i];
			} else {
				g729IntQlpc(core->lspOld, lspNew, azFwd);
			}
			for (int32_t i = 0; i < G729_LPC_ORDER; i++)
				core->lspOld[i] = lspNew[i];
			core->cStatBwd = 1.1f;
			for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
				core->oldABwd[i] = azFwd[G729_LPC_ORDER + 1 + i];
			for (int32_t i = G729_LPC_ORDER + 1; i <= G729_LPC_ORDER_BWD; i++)
				core->oldABwd[i] = 0.0f;
			lpcCur = azFwd;
			lpcOrder = G729_LPC_ORDER;
			lpcStep = G729_LPC_ORDER + 1;
			memSynPtr = &core->memSyn[20];
		}

		for (int32_t iSubfr = 0; iSubfr < G729_FRAME_LEN; iSubfr += G729_SUBFRAME_LEN) {
			float *excSubfr = &core->exc[iSubfr];
			float *synthSubfr = &synthBuf[65 + iSubfr];
			int32_t pitchLag;
			int32_t pitchFrac;
			int32_t pitchIndex = *prmPtr++;

			if (iSubfr == 0) {
				int32_t badPitch = 0;
				if (rate != 0)
					badPitch = *prmPtr++;
				if (bfi + badPitch != 0) {
					if (bfi == 0)
						core->cngCommon.internalError = 103;
					pitchLag = core->oldPitchLag;
					if (rate == 2) {
						pitchFrac = core->oldPitchFrac;
					} else {
						pitchFrac = 0;
						core->oldPitchLag++;
						if (core->oldPitchLag > G729_PITCH_MAX)
							core->oldPitchLag = G729_PITCH_MAX;
					}
				} else {
					g729DecLag3(pitchIndex, G729_PITCH_MIN, G729_PITCH_MAX, 0,
					            &pitchLag, &pitchFrac, rate);
					core->oldPitchLag = pitchLag;
					core->oldPitchFrac = pitchFrac;
				}
				t0First[0] = pitchLag;
			} else {
				if (bfi != 0) {
					pitchLag = core->oldPitchLag;
					if (rate == 2) {
						pitchFrac = core->oldPitchFrac;
					} else {
						pitchFrac = 0;
						core->oldPitchLag++;
						if (core->oldPitchLag > G729_PITCH_MAX)
							core->oldPitchLag = G729_PITCH_MAX;
					}
				} else {
					g729DecLag3(pitchIndex, G729_PITCH_MIN, G729_PITCH_MAX, iSubfr,
					            &pitchLag, &pitchFrac, rate);
					core->oldPitchLag = pitchLag;
					core->oldPitchFrac = pitchFrac;
				}
				t0First[1] = pitchLag;
			}

			g729PredLt3(excSubfr, pitchLag, pitchFrac, G729_SUBFRAME_LEN);
			if (rate == 2) {
				g729LagControl(&core->oldPitchLag, &core->oldPitchFrac, &core->prevLagSmooth,
				               &core->smoothCount, &core->savedLag, &core->savedFrac);
			} else {
				int32_t tmpLag = core->oldPitchLag;
				int32_t tmpFrac = core->oldPitchFrac;
				g729LagControl(&tmpLag, &tmpFrac, &core->prevLagSmooth,
				               &core->smoothCount, &core->savedLag, &core->savedFrac);
			}

			if (bfi != 0) {
				prmPtr[0] = (int32_t)(int16_t)g729DecRandom16(&core->seed2);
				prmPtr[1] = (int32_t)(int16_t)g729DecRandom16(&core->seed2);
				if (rate == 2) {
					prmPtr[2] = (int32_t)(int16_t)g729DecRandom16(&core->seed2);
					prmPtr[3] = (int32_t)(int16_t)g729DecRandom16(&core->seed2);
					prmPtr[4] = (int32_t)(int16_t)g729DecRandom16(&core->seed2);
				}
			}

			int32_t voicedFlag = 0;
			if (rate == 2) {
				if (lpcMode != 0) {
					g729DecAcelp12p((const uint32_t *)prmPtr, code);
					core->bwdBfiCount++;
					if (core->bwdBfiCount > 29) {
						voicedFlag = 1;
						core->bwdBfiCount = 30;
					}
				} else {
					g729DecAcelp10p((const uint32_t *)prmPtr, code);
					core->bwdBfiCount = 0;
				}
				prmPtr += 5;
			} else if (rate == 1) {
				uint32_t posBits = (uint32_t)prmPtr[0];
				uint32_t signBits = (uint32_t)prmPtr[1];
				prmPtr += 2;
				g729DecAcelp4p(signBits, posBits, code);
				core->bwdBfiCount = 0;
			} else if (rate == 0) {
				uint32_t posBits = (uint32_t)prmPtr[0];
				uint32_t signBits = (uint32_t)prmPtr[1];
				prmPtr += 2;
				g729DecAcelp2p(signBits, posBits, code);
				core->bwdBfiCount = 0;
			}

			if (pitchLag < G729_SUBFRAME_LEN) {
				for (int32_t i = pitchLag; i < G729_SUBFRAME_LEN; i++)
					code[i] += code[i - pitchLag] * core->sharp;
			}

			uint32_t gainIndex = (uint32_t)(*prmPtr++);
			if (rate != 0) {
				g729DecGain(gainIndex, code, G729_SUBFRAME_LEN, bfi,
				            &core->gainPitch, &core->gainCode, rate, &core->prevPitchGain,
				            core->prevBfiCount, voicedFlag, core,
				            core->lastPitchGain, core->lastCodeGain);
			} else {
				g729DecGain64k(gainIndex, code, G729_SUBFRAME_LEN, bfi,
				               &core->gainPitch, &core->gainCode, core);
			}

			float gp = core->gainPitch;
			float gc = core->gainCode;
			core->lastPitchGain = gp;
			core->lastCodeGain = gc;
			core->sharp = gp;
			if (core->sharp > 0.7945f)
				core->sharp = 0.7945f;
			else if (core->sharp < 0.2f)
				core->sharp = 0.2f;

			if (bfi != 0) {
				core->prevBfiCount++;
				if (voicing != 0)
					gc = 0.0f;
				else
					gp = 0.0f;
			}

			for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
				excSubfr[i] = excSubfr[i] * gp + code[i] * gc;

			if (rate != 0) {
				g729SynFilt(lpcOrder, lpcCur, excSubfr, synthSubfr, G729_SUBFRAME_LEN, memSynPtr, 0);
				g729UpdateBfiGain(&core->cngCommon, core->gainPitch, core->gainCode);
			} else {
				g729PhDisp(excSubfr, excPhDisp, code, &core->cngCommon, core->gainCode, core->gainPitch);
				g729SynFilt(lpcOrder, lpcCur, excPhDisp, synthSubfr, G729_SUBFRAME_LEN, memSynPtr, 0);
			}

			for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
				core->memSyn[i] = synthSubfr[10 + i];
			lpcCur += lpcStep;
		}
	} else {
		float freqPrevTmp[G729_MA_NP][G729_LPC_ORDER];
		for (int32_t i = 0; i < G729_MA_NP; i++) {
			for (int32_t j = 0; j < G729_LPC_ORDER; j++)
				freqPrevTmp[i][j] = core->freqPrev[i][j];
		}

		g729DecCng(core->pastFtyp, core->sidSav, prmPtr - 1, core->exc, core->lspOld,
		           azFwd, &core->seed, freqPrevTmp, &core->cngCommon);

		for (int32_t i = 0; i < G729_MA_NP; i++) {
			for (int32_t j = 0; j < G729_LPC_ORDER; j++)
				core->freqPrev[i][j] = freqPrevTmp[i][j];
		}

		g729SynFilt(G729_LPC_ORDER, &azFwd[0], &core->exc[0], &synthBuf[65],
		            G729_SUBFRAME_LEN, &core->memSyn[20], 0);
		for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
			core->memSyn[i] = synthBuf[75 + i];
		t0First[0] = core->oldPitchLag;

		g729SynFilt(G729_LPC_ORDER, &azFwd[G729_LPC_ORDER + 1], &core->exc[G729_SUBFRAME_LEN],
		            &synthBuf[105], G729_SUBFRAME_LEN, &core->memSyn[20], 0);
		for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
			core->memSyn[i] = synthBuf[115 + i];
		t0First[1] = core->oldPitchLag;

		core->bwdBfiCount = 0;
		core->smoothCount = 0;
		core->sharp = 0.2f;
		core->cStatBwd = 1.1f;
		for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
			core->oldABwd[i] = azFwd[G729_LPC_ORDER + 1 + i];
		for (int32_t i = G729_LPC_ORDER + 1; i <= G729_LPC_ORDER_BWD; i++)
			core->oldABwd[i] = 0.0f;
	}

	if (bfi == 0) {
		float excEnergy = 0.0f;
		for (int32_t i = 0; i < G729_FRAME_LEN; i++)
			excEnergy += core->exc[i] * core->exc[i];
		core->sidSav = excEnergy;
	}

	core->pastFtyp = ftyp;
	if (g729EnerDb(&synthBuf[65], G729_FRAME_LEN) >= 40.0f)
		g729BwdStatMode(bwdDominant, lpcMode, &core->cngCommon);

	for (int32_t i = 0; i < 154; i++)
		core->oldExc[i] = core->oldExc[i + G729_FRAME_LEN];

	if (lpcMode != 0) {
		for (int32_t i = 0; i < 2 * (G729_LPC_ORDER_BWD + 1); i++)
			azDec[i] = azBwd[i];
		*mStat = G729_LPC_ORDER_BWD;
	} else {
		for (int32_t i = 0; i < 2 * (G729_LPC_ORDER + 1); i++)
			azDec[i] = azFwd[i];
		*mStat = G729_LPC_ORDER;
	}

	core->prevBfi = bfi;
	core->prevLpcMode = lpcMode;
	core->prevVoicing = voicing;

	if (bfi != 0) {
		core->bwdInterpAlpha = 1.0f;
	} else if (lpcMode != 0) {
		core->bwdInterpAlpha -= (*bwdDominant == 1) ? 0.1f : 0.5f;
		if (core->bwdInterpAlpha < 0.0f)
			core->bwdInterpAlpha = 0.0f;
	} else {
		core->bwdInterpAlpha = 0.0f;
	}
}
