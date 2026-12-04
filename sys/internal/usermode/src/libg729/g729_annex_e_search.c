#include "g729_internal.h"

/* ITU-T G.729E 11.8 kbps forward-mode 10-pulse (35-bit) ACELP codebook search */
void g729SearchAcelp10i40(const float *target, const float *impulse, int32_t pitchLag,
                          float sharp, float *codeVec, float *filtCode, int32_t *outWords)
{
	float modImpulse[G729_SUBFRAME_LEN];
	float corr[G729_SUBFRAME_LEN];
	float absCorr[G729_SUBFRAME_LEN];
	float signVec[G729_SUBFRAME_LEN];
	float rr[G729_SUBFRAME_LEN][G729_SUBFRAME_LEN];

	for (int i = 0; i < G729_SUBFRAME_LEN; i++)
		modImpulse[i] = impulse[i];
	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int i = pitchLag; i < G729_SUBFRAME_LEN; i++)
			modImpulse[i] += sharp * modImpulse[i - pitchLag];
	}

	g729CorH(modImpulse, rr);
	g729CorHX(modImpulse, target, corr);

	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		if (corr[i] >= 0.0f) {
			absCorr[i] = corr[i];
			signVec[i] = 1.0f;
		} else {
			absCorr[i] = -corr[i];
			signVec[i] = -1.0f;
		}
	}
	for (int row = 0; row < G729_SUBFRAME_LEN; row++) {
		for (int col = row + 1; col < G729_SUBFRAME_LEN; col++) {
			float prod = signVec[row] * signVec[col];
			rr[row][col] *= prod;
			rr[col][row] = rr[row][col];
		}
	}

	/* Compute energy-normalized track ranking to order search passes */
	int32_t trackPosFirst[5] = { 0, 1, 2, 3, 4 };
	int32_t trackPosSecond[5] = { 0, 1, 2, 3, 4 };
	float bestOverall = -1.0f;

	for (int perm = 0; perm < 5; perm++) {
		int32_t curFirst[5];
		int32_t curSecond[5];
		int32_t chosenPos[10];
		int32_t chosenCount = 0;
		float sumCorr = 0.0f;
		float sumEng = 0.0f;

		for (int step = 0; step < 5; step++) {
			int32_t trk = g_g729TrackPhase[(perm + step) & 15];
			int32_t bestA = trk;
			int32_t bestB = trk;
			float bestNumSq = -1.0f;
			float bestDen = 1.0f;

			for (int posA = trk; posA < G729_SUBFRAME_LEN; posA += 5) {
				float cA = sumCorr + absCorr[posA];
				float eA = sumEng + rr[posA][posA];
				for (int q = 0; q < chosenCount; q++)
					eA += rr[posA][chosenPos[q]];

				for (int posB = posA; posB < G729_SUBFRAME_LEN; posB += 5) {
					float cAB = cA + absCorr[posB];
					float eAB = eA + rr[posB][posB] + rr[posA][posB];
					for (int q = 0; q < chosenCount; q++)
						eAB += rr[posB][chosenPos[q]];
					float numSq = cAB * cAB;
					if (numSq * bestDen > bestNumSq * eAB) {
						bestNumSq = numSq;
						bestDen = eAB;
						bestA = posA;
						bestB = posB;
					}
				}
			}

			curFirst[trk] = bestA;
			curSecond[trk] = bestB;
			chosenPos[chosenCount++] = bestA;
			chosenPos[chosenCount++] = bestB;
			sumCorr += absCorr[bestA] + absCorr[bestB];
			sumEng = bestDen;
		}

		/* Coordinate refinement pass replacing one track pair at a time */
		for (int trk = 0; trk < 5; trk++) {
			int32_t oldA = curFirst[trk];
			int32_t oldB = curSecond[trk];
			float baseCorr = sumCorr - absCorr[oldA] - absCorr[oldB];
			float baseEng = sumEng - rr[oldA][oldA] - rr[oldB][oldB] - rr[oldA][oldB];
			for (int other = 0; other < 5; other++) {
				if (other == trk)
					continue;
				baseEng -= rr[oldA][curFirst[other]] + rr[oldA][curSecond[other]];
				baseEng -= rr[oldB][curFirst[other]] + rr[oldB][curSecond[other]];
			}

			int32_t bestA = oldA;
			int32_t bestB = oldB;
			float bestNumSq = (sumCorr * sumCorr);
			float bestDen = (sumEng > 1e-6f) ? sumEng : 1e-6f;
			for (int posA = trk; posA < G729_SUBFRAME_LEN; posA += 5) {
				float cA = baseCorr + absCorr[posA];
				float eA = baseEng + rr[posA][posA];
				for (int other = 0; other < 5; other++) {
					if (other == trk)
						continue;
					eA += rr[posA][curFirst[other]] + rr[posA][curSecond[other]];
				}
				for (int posB = posA; posB < G729_SUBFRAME_LEN; posB += 5) {
					float cAB = cA + absCorr[posB];
					float eAB = eA + rr[posB][posB] + rr[posA][posB];
					for (int other = 0; other < 5; other++) {
						if (other == trk)
							continue;
						eAB += rr[posB][curFirst[other]] + rr[posB][curSecond[other]];
					}
					float numSq = cAB * cAB;
					if (numSq * bestDen > bestNumSq * eAB) {
						bestNumSq = numSq;
						bestDen = eAB;
						bestA = posA;
						bestB = posB;
					}
				}
			}
			curFirst[trk] = bestA;
			curSecond[trk] = bestB;
			sumCorr = baseCorr + absCorr[bestA] + absCorr[bestB];
			sumEng = bestDen;
		}

		float score = (sumEng > 1e-6f) ? ((sumCorr * sumCorr) / sumEng) : 0.0f;
		if (score > bestOverall) {
			bestOverall = score;
			for (int trk = 0; trk < 5; trk++) {
				trackPosFirst[trk] = curFirst[trk];
				trackPosSecond[trk] = curSecond[trk];
			}
		}
	}

	sceClibMemset(codeVec, 0, sizeof(float) * G729_SUBFRAME_LEN);
	for (int trk = 0; trk < 5; trk++) {
		int32_t posFirst = trackPosFirst[trk];
		int32_t posSecond = trackPosSecond[trk];
		codeVec[posFirst] += signVec[posFirst];
		codeVec[posSecond] += signVec[posSecond];

		int32_t idxFirst = posFirst / 5;
		int32_t idxSecond = posSecond / 5;
		int32_t signFirst = (signVec[posFirst] > 0.0f) ? 1 : 0;
		int32_t signSecond = (signVec[posSecond] > 0.0f) ? 1 : 0;
		if (signFirst == signSecond)
			outWords[trk] = ((idxFirst & 7) << 4) | ((idxSecond & 7) << 1) | signFirst;
		else
			outWords[trk] = ((idxSecond & 7) << 4) | ((idxFirst & 7) << 1) | signSecond;
	}

	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int i = pitchLag; i < G729_SUBFRAME_LEN; i++)
			codeVec[i] += sharp * codeVec[i - pitchLag];
	}
	g729Convolve(codeVec, impulse, filtCode, G729_SUBFRAME_LEN);
}

/* ITU-T G.729E 30th-order backward LPC adaptive postfilter (Post_bwd) */
void g729PostFilterBwd30(int32_t pitchDelay, const float *synthIn, const float *lpcBwd,
                         float *synthOut, int32_t *voicing, G729PostFilterState *pf)
{
	float aNum[G729_LPC_ORDER_BWD + 1];
	float aDen[G729_LPC_ORDER_BWD + 1];
	float ltOut[G729_SUBFRAME_LEN];
	float impResp[20];
	float synthZero[G729_SUBFRAME_LEN];
	float tiltOut[G729_SUBFRAME_LEN];

	for (int i = 0; i < G729_PITCH_MAX + 10; i++)
		pf->resBuf[i] = pf->resBuf[i + G729_SUBFRAME_LEN];

	float *curRes = &pf->resBuf[G729_PITCH_MAX + 10];
	g729WeightAz(lpcBwd, 0.55f, G729_LPC_ORDER_BWD, aNum);
	g729WeightAz(lpcBwd, 0.70f, G729_LPC_ORDER_BWD, aDen);
	g729Residu(aNum, synthIn, curRes, G729_SUBFRAME_LEN, G729_LPC_ORDER_BWD);

	int32_t localVoicing = 0;
	g729PostFilterLongTerm(pitchDelay, curRes, ltOut, &localVoicing, G729_LPC_ORDER_BWD);

	float zeroMem[G729_LPC_ORDER_BWD];
	sceClibMemset(zeroMem, 0, sizeof(zeroMem));
	float unitBuf[20];
	for (int i = 0; i < 20; i++)
		unitBuf[i] = aNum[i];
	g729SynFilt(aDen, unitBuf, impResp, 20, zeroMem, 0, G729_LPC_ORDER_BWD);

	float energyZero = 0.01f;
	float energyOne = 0.0f;
	for (int i = 0; i < 20; i++)
		energyZero += impResp[i] * impResp[i];
	for (int i = 0; i < 19; i++)
		energyOne += impResp[i] * impResp[i + 1];

	float firstRefl = -energyOne / energyZero;
	float tiltCoeff = (firstRefl < 0.0f) ? (0.8f * firstRefl) : (0.2f * firstRefl);

	g729SynFilt(aDen, ltOut, synthZero, G729_SUBFRAME_LEN, pf->memSynPst, 1, G729_LPC_ORDER_BWD);

	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		tiltOut[i] = synthZero[i] - tiltCoeff * pf->memPre;
		pf->memPre = synthZero[i];
	}

	float inNorm = 0.01f;
	float outNorm = 0.01f;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		inNorm += g729Fabsf(synthIn[i]);
		outNorm += g729Fabsf(tiltOut[i]);
	}
	float targetScale = inNorm / outNorm;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		pf->pastGain = 0.85f * pf->pastGain + 0.15f * targetScale;
		synthOut[i] = tiltOut[i] * pf->pastGain;
	}
	if (voicing != NULL)
		*voicing = localVoicing;
}
