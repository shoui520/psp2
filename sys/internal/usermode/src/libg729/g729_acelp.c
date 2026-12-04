#include "g729_internal.h"

/* Compute autocorrelation matrix of weighted impulse response h[0..39] */
void g729CorH(const float *impulse, float rr[G729_SUBFRAME_LEN][G729_SUBFRAME_LEN])
{
	float sum = 0.0f;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		int idx = G729_SUBFRAME_LEN - 1 - i;
		sum += impulse[i] * impulse[i];
		rr[idx][idx] = sum;
	}

	for (int diag = 1; diag < G729_SUBFRAME_LEN; diag++) {
		float cross = 0.0f;
		int row = G729_SUBFRAME_LEN - 1;
		int col = G729_SUBFRAME_LEN - 1 - diag;
		for (int k = 0; k < G729_SUBFRAME_LEN - diag; k++) {
			cross += impulse[k] * impulse[k + diag];
			rr[row][col] = cross;
			rr[col][row] = cross;
			row--;
			col--;
		}
	}

	/* Halve diagonal entries for quadratic form efficiency in ACELP search */
	for (int i = 0; i < G729_SUBFRAME_LEN; i++)
		rr[i][i] *= 0.5f;
}

/* Compute backward-filtered target correlation d[i] = sum_{j=i}^{39} x[j] * h[j-i] */
void g729CorHX(const float *impulse, const float *target, float *corr)
{
	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		float sum = 0.0f;
		for (int j = i; j < G729_SUBFRAME_LEN; j++)
			sum += target[j] * impulse[j - i];
		corr[i] = sum;
	}
}

/* Pre-sign correlation vector and autocorrelation matrix for algebraic search */
static void g729PrepareSignMatrix(const float *corrIn, float *absCorr, float *signVec,
                                  float rr[G729_SUBFRAME_LEN][G729_SUBFRAME_LEN])
{
	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		if (corrIn[i] >= 0.0f) {
			absCorr[i] = corrIn[i];
			signVec[i] = 1.0f;
		} else {
			absCorr[i] = -corrIn[i];
			signVec[i] = -1.0f;
		}
	}

	for (int row = 0; row < G729_SUBFRAME_LEN; row++) {
		float rowSign = signVec[row];
		for (int col = row + 1; col < G729_SUBFRAME_LEN; col++) {
			float prod = rowSign * signVec[col];
			rr[row][col] *= prod;
			rr[col][row] = rr[row][col];
		}
	}
}

/* ITU-T G.729 8 kbps 4-pulse algebraic codebook search (D4i40_17) */
int32_t g729AcelpCodebook8k(const float *target, const float *impulse, int32_t pitchLag,
                            float sharp, int32_t subframeIdx, float *codeVec,
                            float *filtCode, int32_t *outSign)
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
	g729PrepareSignMatrix(corr, absCorr, signVec, rr);

	/* Compute track-wise correlation peaks for adaptive pruning threshold */
	float trackMax[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	float avgPeak = 0.0f;
	for (int trk = 0; trk < 3; trk++) {
		float localMax = -1.0f;
		for (int pos = trk; pos < G729_SUBFRAME_LEN; pos += 5) {
			if (absCorr[pos] > localMax)
				localMax = absCorr[pos];
		}
		trackMax[trk] = localMax;
		avgPeak += localMax;
	}
	float sumTrackThree = 0.0f;
	for (int pos = 0; pos < G729_SUBFRAME_LEN; pos += 5) {
		if (absCorr[pos + 3] > trackMax[3])
			trackMax[3] = absCorr[pos + 3];
		if (absCorr[pos + 4] > trackMax[3])
			trackMax[3] = absCorr[pos + 4];
		sumTrackThree += absCorr[pos] + absCorr[pos + 1] + absCorr[pos + 2];
	}
	float meanThree = sumTrackThree / 8.0f;
	float threshold = meanThree + 0.4f * (avgPeak - meanThree);

	int32_t bestPosA = 0;
	int32_t bestPosB = 1;
	int32_t bestPosC = 2;
	int32_t bestPosD = 3;
	float bestNumSq = -1.0f;
	float bestDen = 1.0f;
	int32_t iterBudget = (subframeIdx == 0) ? 180 : 120;
	int32_t iterUsed = 0;

	for (int posA = 0; posA < G729_SUBFRAME_LEN; posA += 5) {
		float corrA = absCorr[posA];
		float engA = rr[posA][posA];
		for (int posB = 1; posB < G729_SUBFRAME_LEN; posB += 5) {
			float corrAB = corrA + absCorr[posB];
			float engAB = engA + rr[posB][posB] + rr[posA][posB];
			for (int posC = 2; posC < G729_SUBFRAME_LEN; posC += 5) {
				float corrABC = corrAB + absCorr[posC];
				if (corrABC < threshold)
					continue;
				iterUsed++;
				if (iterUsed > iterBudget)
					break;
				float engABC = engAB + rr[posC][posC] + rr[posA][posC] + rr[posB][posC];
				for (int trackAlt = 0; trackAlt < 2; trackAlt++) {
					for (int posD = 3 + trackAlt; posD < G729_SUBFRAME_LEN; posD += 5) {
						float totalCorr = corrABC + absCorr[posD];
						float totalEng = engABC + rr[posD][posD] + rr[posA][posD]
						                 + rr[posB][posD] + rr[posC][posD];
						float numSq = totalCorr * totalCorr;
						if (numSq * bestDen > bestNumSq * totalEng) {
							bestNumSq = numSq;
							bestDen = totalEng;
							bestPosA = posA;
							bestPosB = posB;
							bestPosC = posC;
							bestPosD = posD;
						}
					}
				}
			}
			if (iterUsed > iterBudget)
				break;
		}
		if (iterUsed > iterBudget)
			break;
	}

	sceClibMemset(codeVec, 0, sizeof(float) * G729_SUBFRAME_LEN);
	codeVec[bestPosA] = signVec[bestPosA];
	codeVec[bestPosB] = signVec[bestPosB];
	codeVec[bestPosC] = signVec[bestPosC];
	codeVec[bestPosD] = signVec[bestPosD];

	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int i = pitchLag; i < G729_SUBFRAME_LEN; i++)
			codeVec[i] += sharp * codeVec[i - pitchLag];
	}

	/* Compute filtered fixed-codebook vector */
	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		float acc = 0.0f;
		if (i >= bestPosA)
			acc += signVec[bestPosA] * modImpulse[i - bestPosA];
		if (i >= bestPosB)
			acc += signVec[bestPosB] * modImpulse[i - bestPosB];
		if (i >= bestPosC)
			acc += signVec[bestPosC] * modImpulse[i - bestPosC];
		if (i >= bestPosD)
			acc += signVec[bestPosD] * modImpulse[i - bestPosD];
		filtCode[i] = acc;
	}

	int32_t signMask = 0;
	if (signVec[bestPosA] > 0.0f)
		signMask |= 1;
	if (signVec[bestPosB] > 0.0f)
		signMask |= 2;
	if (signVec[bestPosC] > 0.0f)
		signMask |= 4;
	if (signVec[bestPosD] > 0.0f)
		signMask |= 8;
	*outSign = signMask;

	int32_t idxA = bestPosA / 5;
	int32_t idxB = bestPosB / 5;
	int32_t idxC = bestPosC / 5;
	int32_t idxD = bestPosD / 5;
	int32_t trackFlag = ((bestPosD % 5) == 4) ? 1 : 0;
	return idxA | (idxB << 3) | (idxC << 6) | (trackFlag << 9) | (idxD << 10);
}

/* ITU-T G.729D 6.4 kbps 2-pulse algebraic codebook search (D2i40_11) */
int32_t g729AcelpCodebook64k(const float *target, const float *impulse, int32_t pitchLag,
                             float sharp, float *codeVec, float *filtCode, int32_t *outSign)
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
	g729PrepareSignMatrix(corr, absCorr, signVec, rr);

	int32_t bestIdxA = 0;
	int32_t bestIdxB = 0;
	float bestNumSq = -1.0f;
	float bestDen = 1.0f;

	for (int idxA = 0; idxA < 32; idxA++) {
		int32_t posA = g_g729TrackPosA[idxA];
		if (posA >= G729_SUBFRAME_LEN)
			continue;
		float corrA = absCorr[posA];
		float engA = rr[posA][posA];
		for (int idxB = 0; idxB < 16; idxB++) {
			int32_t posB = g_g729TrackPosB[idxB];
			if (posB >= G729_SUBFRAME_LEN)
				continue;
			float totalCorr = corrA + absCorr[posB];
			float totalEng = engA + rr[posB][posB] + rr[posA][posB];
			float numSq = totalCorr * totalCorr;
			if (numSq * bestDen > bestNumSq * totalEng) {
				bestNumSq = numSq;
				bestDen = totalEng;
				bestIdxA = idxA;
				bestIdxB = idxB;
			}
		}
	}

	int32_t posA = g_g729TrackPosA[bestIdxA];
	int32_t posB = g_g729TrackPosB[bestIdxB];
	sceClibMemset(codeVec, 0, sizeof(float) * G729_SUBFRAME_LEN);
	codeVec[posA] = signVec[posA];
	codeVec[posB] = signVec[posB];

	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int i = pitchLag; i < G729_SUBFRAME_LEN; i++)
			codeVec[i] += sharp * codeVec[i - pitchLag];
	}

	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		float acc = 0.0f;
		if (i >= posA)
			acc += signVec[posA] * modImpulse[i - posA];
		if (i >= posB)
			acc += signVec[posB] * modImpulse[i - posB];
		filtCode[i] = acc;
	}

	int32_t signMask = 0;
	if (signVec[posA] > 0.0f)
		signMask |= 1;
	if (signVec[posB] > 0.0f)
		signMask |= 2;
	*outSign = signMask;

	return (g_g729GrayCode[bestIdxA] << 4) | (g_g729GrayCode[bestIdxB] & 15);
}

/* ITU-T G.729E 11.8 kbps multi-track ACELP search (10-pulse 35-bit / 12-pulse 44-bit) */
void g729AcelpCodebook118k(const float *target, const float *impulse, int32_t pitchLag,
                           float sharp, int32_t isBwdMode, float *codeVec,
                           float *filtCode, int32_t *outIndices)
{
	float modImpulse[G729_SUBFRAME_LEN];
	float corr[G729_SUBFRAME_LEN];
	float absCorr[G729_SUBFRAME_LEN];
	float signVec[G729_SUBFRAME_LEN];
	float rr[G729_SUBFRAME_LEN][G729_SUBFRAME_LEN];
	int32_t numTracks = 5;
	int32_t pulsePositions[12];
	float pulseSigns[12];
	int32_t totalPulses = (isBwdMode != 0) ? 12 : 10;

	for (int i = 0; i < G729_SUBFRAME_LEN; i++)
		modImpulse[i] = impulse[i];
	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int i = pitchLag; i < G729_SUBFRAME_LEN; i++)
			modImpulse[i] += sharp * modImpulse[i - pitchLag];
	}

	g729CorH(modImpulse, rr);
	g729CorHX(modImpulse, target, corr);
	g729PrepareSignMatrix(corr, absCorr, signVec, rr);

	/* Iterative two-pulse-per-track search across 5 interleaved tracks */
	float bestOverall = -1.0f;
	int32_t bestPositions[12];
	float bestSigns[12];
	for (int i = 0; i < 12; i++) {
		bestPositions[i] = i % G729_SUBFRAME_LEN;
		bestSigns[i] = 1.0f;
	}

	for (int iter = 0; iter < 4; iter++) {
		float curCorr = 0.0f;
		float curEng = 0.0f;
		int32_t pulseCount = 0;

		for (int step = 0; step < numTracks; step++) {
			int32_t trk = g_g729TrackPhase[(iter + step) & 15];
			int32_t pairA = trk;
			int32_t pairB = trk;
			float bestPairNumSq = -1.0f;
			float bestPairDen = 1.0f;

			for (int posA = trk; posA < G729_SUBFRAME_LEN; posA += 5) {
				float cA = curCorr + absCorr[posA];
				float eA = curEng + rr[posA][posA];
				for (int p = 0; p < pulseCount; p++)
					eA += rr[posA][pulsePositions[p]];

				for (int posB = posA; posB < G729_SUBFRAME_LEN; posB += 5) {
					float cAB = cA + absCorr[posB];
					float eAB = eA + rr[posB][posB] + rr[posA][posB];
					for (int p = 0; p < pulseCount; p++)
						eAB += rr[posB][pulsePositions[p]];

					float numSq = cAB * cAB;
					if (numSq * bestPairDen > bestPairNumSq * eAB) {
						bestPairNumSq = numSq;
						bestPairDen = eAB;
						pairA = posA;
						pairB = posB;
					}
				}
			}

			pulsePositions[pulseCount] = pairA;
			pulseSigns[pulseCount] = signVec[pairA];
			pulseCount++;
			pulsePositions[pulseCount] = pairB;
			pulseSigns[pulseCount] = signVec[pairB];
			pulseCount++;

			curCorr += absCorr[pairA] + absCorr[pairB];
			curEng = bestPairDen;
		}

		/* Extra 2 pulses in backward LPC mode (tracks 0 and 1 get a 3rd pulse) */
		if (totalPulses == 12) {
			for (int extraTrk = 0; extraTrk < 2; extraTrk++) {
				int32_t bestExtraPos = extraTrk;
				float bestExtraNumSq = -1.0f;
				float bestExtraDen = 1.0f;
				for (int pos = extraTrk; pos < G729_SUBFRAME_LEN; pos += 5) {
					float cP = curCorr + absCorr[pos];
					float eP = curEng + rr[pos][pos];
					for (int p = 0; p < pulseCount; p++)
						eP += rr[pos][pulsePositions[p]];
					float numSq = cP * cP;
					if (numSq * bestExtraDen > bestExtraNumSq * eP) {
						bestExtraNumSq = numSq;
						bestExtraDen = eP;
						bestExtraPos = pos;
					}
				}
				pulsePositions[pulseCount] = bestExtraPos;
				pulseSigns[pulseCount] = signVec[bestExtraPos];
				pulseCount++;
				curCorr += absCorr[bestExtraPos];
				curEng = bestExtraDen;
			}
		}

		float iterScore = (curEng > 1e-6f) ? ((curCorr * curCorr) / curEng) : 0.0f;
		if (iterScore > bestOverall) {
			bestOverall = iterScore;
			for (int p = 0; p < totalPulses; p++) {
				bestPositions[p] = pulsePositions[p];
				bestSigns[p] = pulseSigns[p];
			}
		}
	}

	sceClibMemset(codeVec, 0, sizeof(float) * G729_SUBFRAME_LEN);
	for (int p = 0; p < totalPulses; p++)
		codeVec[bestPositions[p]] += bestSigns[p];

	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int i = pitchLag; i < G729_SUBFRAME_LEN; i++)
			codeVec[i] += sharp * codeVec[i - pitchLag];
	}

	g729Convolve(codeVec, impulse, filtCode, G729_SUBFRAME_LEN);

	/* Pack per-track pulse indices into 5 x 7-bit (fwd) or 3 x 13-bit (bwd) words */
	if (isBwdMode == 0) {
		for (int trk = 0; trk < 5; trk++) {
			int32_t posFirst = bestPositions[2 * trk] / 5;
			int32_t posSecond = bestPositions[2 * trk + 1] / 5;
			int32_t signBit = (bestSigns[2 * trk] > 0.0f) ? 1 : 0;
			outIndices[trk] = ((posFirst & 7) << 4) | ((posSecond & 7) << 1) | signBit;
		}
	} else {
		for (int grp = 0; grp < 3; grp++) {
			int32_t a = bestPositions[4 * grp] / 5;
			int32_t b = bestPositions[4 * grp + 1] / 5;
			int32_t c = bestPositions[4 * grp + 2] / 5;
			int32_t d = bestPositions[4 * grp + 3] / 5;
			int32_t s = (bestSigns[4 * grp] > 0.0f) ? 1 : 0;
			outIndices[grp] = ((a & 7) << 10) | ((b & 7) << 7) | ((c & 7) << 4) | ((d & 7) << 1) | s;
		}
	}
}

/* Decode 8 kbps 4-pulse ACELP fixed-codebook vector */
void g729DecodeAcelp8k(int32_t cbIdx, int32_t signMask, float *codeVec)
{
	sceClibMemset(codeVec, 0, sizeof(float) * G729_SUBFRAME_LEN);
	int32_t posA = (cbIdx & 7) * 5;
	int32_t posB = ((cbIdx >> 3) & 7) * 5 + 1;
	int32_t posC = ((cbIdx >> 6) & 7) * 5 + 2;
	int32_t trackFlag = (cbIdx >> 9) & 1;
	int32_t posD = ((cbIdx >> 10) & 7) * 5 + 3 + trackFlag;

	if (posA < G729_SUBFRAME_LEN)
		codeVec[posA] = ((signMask & 1) != 0) ? 1.0f : -1.0f;
	if (posB < G729_SUBFRAME_LEN)
		codeVec[posB] = ((signMask & 2) != 0) ? 1.0f : -1.0f;
	if (posC < G729_SUBFRAME_LEN)
		codeVec[posC] = ((signMask & 4) != 0) ? 1.0f : -1.0f;
	if (posD < G729_SUBFRAME_LEN)
		codeVec[posD] = ((signMask & 8) != 0) ? 1.0f : -1.0f;
}

/* Decode 6.4 kbps Annex D 2-pulse ACELP fixed-codebook vector */
void g729DecodeAcelp64k(int32_t cbIdx, int32_t signMask, float *codeVec)
{
	sceClibMemset(codeVec, 0, sizeof(float) * G729_SUBFRAME_LEN);
	int32_t idxA = g_g729InvGrayCode[(cbIdx >> 4) & 31];
	int32_t idxB = g_g729InvGrayCode[cbIdx & 15] & 15;
	int32_t posA = g_g729TrackPosA[idxA & 31];
	int32_t posB = g_g729TrackPosB[idxB & 15];

	if (posA < G729_SUBFRAME_LEN)
		codeVec[posA] = ((signMask & 1) != 0) ? 1.0f : -1.0f;
	if (posB < G729_SUBFRAME_LEN)
		codeVec[posB] += ((signMask & 2) != 0) ? 1.0f : -1.0f;
}

/* Decode 11.8 kbps Annex E multi-track ACELP fixed-codebook vector */
void g729DecodeAcelp118k(const int32_t *indices, int32_t isBwdMode, float *codeVec)
{
	sceClibMemset(codeVec, 0, sizeof(float) * G729_SUBFRAME_LEN);
	if (isBwdMode == 0) {
		for (int trk = 0; trk < 5; trk++) {
			int32_t word = indices[trk];
			int32_t posA = ((word >> 4) & 7) * 5 + trk;
			int32_t posB = ((word >> 1) & 7) * 5 + trk;
			float sign = ((word & 1) != 0) ? 1.0f : -1.0f;
			if (posA < G729_SUBFRAME_LEN)
				codeVec[posA] += sign;
			if (posB < G729_SUBFRAME_LEN)
				codeVec[posB] += (posB >= posA) ? sign : -sign;
		}
	} else {
		for (int grp = 0; grp < 3; grp++) {
			int32_t word = indices[grp];
			int32_t pA = ((word >> 10) & 7) * 5 + ((grp * 4) % 5);
			int32_t pB = ((word >> 7) & 7) * 5 + ((grp * 4 + 1) % 5);
			int32_t pC = ((word >> 4) & 7) * 5 + ((grp * 4 + 2) % 5);
			int32_t pD = ((word >> 1) & 7) * 5 + ((grp * 4 + 3) % 5);
			float sign = ((word & 1) != 0) ? 1.0f : -1.0f;
			if (pA < G729_SUBFRAME_LEN)
				codeVec[pA] += sign;
			if (pB < G729_SUBFRAME_LEN)
				codeVec[pB] += sign;
			if (pC < G729_SUBFRAME_LEN)
				codeVec[pC] -= sign;
			if (pD < G729_SUBFRAME_LEN)
				codeVec[pD] += sign;
		}
	}
}
