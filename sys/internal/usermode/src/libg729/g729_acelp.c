#include "g729_internal.h"

typedef struct G729CorrMatLayout {
	float diag[5][8];
	float corr01[8][8];
	float corr02Or11[8][8];
	float corr03[8][8];
	float corr04Or34[8][8];
	float corr12[8][8];
	float corr13[8][8];
	float corr14[8][8];
	float corr23[8][8];
	float corr24[8][8];
} G729CorrMatLayout;

static inline void g729FillCrossCorrBlock(const float *impulse, float block[8][8],
                                          int32_t trackA, int32_t trackB)
{
	for (int32_t i = 0; i < 8; i++) {
		int32_t posA = 5 * i + trackA;
		for (int32_t j = 0; j < 8; j++) {
			int32_t posB = 5 * j + trackB;
			int32_t maxPos = (posA > posB) ? posA : posB;
			int32_t diff = (posA > posB) ? (posA - posB) : (posB - posA);
			float sum = 0.0f;
			for (int32_t k = 0; k < G729_SUBFRAME_LEN - maxPos; k++)
				sum += impulse[k] * impulse[k + diff];
			block[i][j] = sum;
		}
	}
}

static inline void g729ScaleCrossBlock(float block[8][8], const float *signVec,
                                       const float *signNeg, int32_t trackA, int32_t trackB)
{
	for (int32_t i = 0; i < 8; i++) {
		const float *signRow = (signVec[5 * i + trackA] >= 0.0f) ? signVec : signNeg;
		for (int32_t j = 0; j < 8; j++)
			block[i][j] *= signRow[5 * j + trackB];
	}
}

static inline void g729ScaleCrossBlockInt(float block[8][8], const int32_t *signVec,
                                          int32_t trackA, int32_t trackB)
{
	for (int32_t i = 0; i < 8; i++) {
		int32_t sA = signVec[5 * i + trackA];
		for (int32_t j = 0; j < 8; j++)
			block[i][j] *= (float)(sA * signVec[5 * j + trackB]);
	}
}

static inline void g729PackTwoPulses(int32_t *trackIdx, int32_t track, int32_t pulseCode)
{
	int32_t prev = trackIdx[track];
	if (prev < 0) {
		trackIdx[track] = pulseCode;
		return;
	}
	if (((pulseCode ^ prev) & 8) != 0) {
		if (((uint32_t)prev & 7U) > ((uint32_t)pulseCode & 7U))
			trackIdx[track] = (pulseCode + 16 * prev) | 0x100;
		else
			trackIdx[track] = (prev + 16 * pulseCode) | 0x100;
	} else {
		if (prev <= pulseCode)
			trackIdx[track] = (pulseCode + 16 * prev) | 0x100;
		else
			trackIdx[track] = (prev + 16 * pulseCode) | 0x100;
	}
}

void g729CorHMatrix(const float *impulse, float *corrMat, int32_t rateFlag)
{
	G729CorrMatLayout *mat = (G729CorrMatLayout *)corrMat;

	float diagSum = 0.0f;
	for (int32_t k = 0; k < G729_SUBFRAME_LEN; k++) {
		diagSum += impulse[k] * impulse[k];
		int32_t pos = G729_SUBFRAME_LEN - 1 - k;
		mat->diag[pos % 5][pos / 5] = diagSum;
	}

	g729FillCrossCorrBlock(impulse, mat->corr01, 0, 1);
	if (rateFlag == 1) {
		g729FillCrossCorrBlock(impulse, mat->corr02Or11, 0, 2);
		g729FillCrossCorrBlock(impulse, mat->corr04Or34, 0, 4);
	} else {
		g729FillCrossCorrBlock(impulse, mat->corr02Or11, 1, 1);
		g729FillCrossCorrBlock(impulse, mat->corr04Or34, 3, 4);
	}
	g729FillCrossCorrBlock(impulse, mat->corr03, 0, 3);
	g729FillCrossCorrBlock(impulse, mat->corr12, 1, 2);
	g729FillCrossCorrBlock(impulse, mat->corr13, 1, 3);
	g729FillCrossCorrBlock(impulse, mat->corr14, 1, 4);
	g729FillCrossCorrBlock(impulse, mat->corr23, 2, 3);
	g729FillCrossCorrBlock(impulse, mat->corr24, 2, 4);
}

void g729CorHTrack(const float *impulse, const float *vec, uint32_t track, const float *signVec,
                   const float diagCorr[5][8], float *corTrackA, float *corTrackB)
{
	int32_t nextTrack = (track + 1) % 5;
	int32_t posA = track;
	int32_t posB = nextTrack;

	if (track > nextTrack) {
		int32_t lenA = G729_SUBFRAME_LEN - track;
		int32_t lenB = G729_SUBFRAME_LEN - nextTrack;
		for (int32_t i = 0; i < 8; i++) {
			float sumA = 0.0f;
			float sumB = 0.0f;
			int32_t k = 0;
			for (; k < lenA; k++) {
				sumA += impulse[k] * vec[posA + k];
				sumB += impulse[k] * vec[posB + k];
			}
			for (; k < lenB; k++)
				sumB += impulse[k] * vec[posB + k];

			corTrackA[i] = diagCorr[track][i] + sumA * signVec[posA];
			corTrackB[i] = diagCorr[nextTrack][i] + sumB * signVec[posB];
			posA += 5;
			posB += 5;
			lenA -= 5;
			lenB -= 5;
		}
	} else {
		int32_t lenA = G729_SUBFRAME_LEN - track;
		int32_t lenB = G729_SUBFRAME_LEN - nextTrack;
		for (int32_t i = 0; i < 8; i++) {
			float sumA = 0.0f;
			float sumB = 0.0f;
			int32_t k = 0;
			for (; k < lenB; k++) {
				sumA += impulse[k] * vec[posA + k];
				sumB += impulse[k] * vec[posB + k];
			}
			for (; k < lenA; k++)
				sumA += impulse[k] * vec[posA + k];

			corTrackA[i] = diagCorr[track][i] + sumA * signVec[posA];
			corTrackB[i] = diagCorr[nextTrack][i] + sumB * signVec[posB];
			posA += 5;
			posB += 5;
			lenA -= 5;
			lenB -= 5;
		}
	}
}

void g729CorHDiag(const float *signVec, const float *signNeg, const float *impulse, float *impulseNeg,
                  float diagCorr[5][8], float crossCorr[5][8][8])
{
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		impulseNeg[i] = -impulse[i];

	float diagSum = 0.0f;
	for (int32_t k = 0; k < G729_SUBFRAME_LEN; k++) {
		diagSum += impulse[k] * impulse[k];
		int32_t pos = G729_SUBFRAME_LEN - 1 - k;
		diagCorr[pos % 5][pos / 5] = diagSum;
	}
	for (int32_t t = 0; t < 5; t++) {
		for (int32_t i = 0; i < 8; i++)
			diagCorr[t][i] *= 0.5f;
	}

	for (int32_t t = 0; t < 5; t++) {
		int32_t nextTrack = g_g729TrackOrder[t + 1];
		g729FillCrossCorrBlock(impulse, crossCorr[t], t, nextTrack);
		for (int32_t i = 0; i < 8; i++) {
			int32_t posA = 5 * i + t;
			const float *signRow = (signVec[posA] >= 0.0f) ? signVec : signNeg;
			for (int32_t j = 0; j < 8; j++)
				crossCorr[t][i][j] *= signRow[5 * j + nextTrack];
		}
	}
}

G729_VFP int32_t g729AcelpCode8k(const float *target, float *impulse, int32_t pitchLag, float pitchSharp,
                                 float *codeOut, float *filtCodeOut, int32_t *signOut)
{
	G729CorrMatLayout mat;
	float dn[G729_SUBFRAME_LEN];
	float signVec[G729_SUBFRAME_LEN];
	float signNeg[G729_SUBFRAME_LEN];
	float partialEner[8];

	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int32_t i = pitchLag; i < G729_SUBFRAME_LEN; i++)
			impulse[i] += impulse[i - pitchLag] * pitchSharp;
	}

	g729CorHMatrix(impulse, &mat.diag[0][0], 1);
	g729CorH(impulse, target, dn);

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		if (dn[i] >= 0.0f) {
			signVec[i] = 1.0f;
			signNeg[i] = -1.0f;
		} else {
			dn[i] = -dn[i];
			signVec[i] = -1.0f;
			signNeg[i] = 1.0f;
		}
	}

	g729ScaleCrossBlock(mat.corr01, signVec, signNeg, 0, 1);
	g729ScaleCrossBlock(mat.corr02Or11, signVec, signNeg, 0, 2);
	g729ScaleCrossBlock(mat.corr03, signVec, signNeg, 0, 3);
	g729ScaleCrossBlock(mat.corr04Or34, signVec, signNeg, 0, 4);
	g729ScaleCrossBlock(mat.corr12, signVec, signNeg, 1, 2);
	g729ScaleCrossBlock(mat.corr13, signVec, signNeg, 1, 3);
	g729ScaleCrossBlock(mat.corr14, signVec, signNeg, 1, 4);
	g729ScaleCrossBlock(mat.corr23, signVec, signNeg, 2, 3);
	g729ScaleCrossBlock(mat.corr24, signVec, signNeg, 2, 4);

	float globalBestPs2 = -1.0f;
	float globalBestAlp = 1.0f;
	int32_t bestPos0 = 0;
	int32_t bestPos1 = 1;
	int32_t bestPos2 = 2;
	int32_t bestPos3 = 3;

	for (int32_t track3 = 3; track3 <= 4; track3++) {
		const float *diag3 = mat.diag[track3];
		float (*corr0X)[8] = (track3 == 3) ? mat.corr03 : mat.corr04Or34;
		float (*corr1X)[8] = (track3 == 3) ? mat.corr13 : mat.corr14;
		float (*corr2X)[8] = (track3 == 3) ? mat.corr23 : mat.corr24;

		/* Pass A: fix best (i2, i3) from top-2 peaks of track 2, then search all (i0, i1) */
		float pairPs2 = -1.0f;
		float pairAlp = 1.0f;
		float pairPs = 0.0f;
		int32_t chosenI2 = 2;
		int32_t chosenI3 = track3;
		int32_t prevPeak2 = -1;

		for (int32_t peakIter = 0; peakIter < 2; peakIter++) {
			float maxDn = -1.0f;
			int32_t peak2 = 2;
			for (int32_t idx = 0; idx < 8; idx++) {
				int32_t pos = 5 * idx + 2;
				if (pos != prevPeak2 && dn[pos] > maxDn) {
					maxDn = dn[pos];
					peak2 = pos;
				}
			}
			prevPeak2 = peak2;

			int32_t slotC = peak2 / 5;
			float halfDiag2 = 0.5f * mat.diag[2][slotC];
			for (int32_t slotD = 0; slotD < 8; slotD++) {
				int32_t pos3 = 5 * slotD + track3;
				float ps = dn[peak2] + dn[pos3];
				float ps2 = ps * ps;
				float alp = halfDiag2 + 0.5f * diag3[slotD] + corr2X[slotC][slotD];
				if (ps2 * pairAlp > alp * pairPs2) {
					pairPs2 = ps2;
					pairAlp = alp;
					pairPs = ps;
					chosenI2 = peak2;
					chosenI3 = pos3;
				}
			}
		}

		int32_t chosenSlotC = chosenI2 / 5;
		int32_t packedTriplet = chosenI3 / 5;
		for (int32_t slotB = 0; slotB < 8; slotB++)
			partialEner[slotB] = 0.5f * mat.diag[1][slotB] + mat.corr12[slotB][chosenSlotC] + corr1X[slotB][packedTriplet];

		float subPs2 = -1.0f;
		float subAlp = 1.0f;
		int32_t candI0 = 0;
		int32_t candI1 = 1;
		for (int32_t slotA = 0; slotA < 8; slotA++) {
			float ps0 = pairPs + dn[5 * slotA];
			float alp0 = pairAlp + 0.5f * mat.diag[0][slotA] + mat.corr02Or11[slotA][chosenSlotC] + corr0X[slotA][packedTriplet];
			for (int32_t slotB = 0; slotB < 8; slotB++) {
				float ps = ps0 + dn[5 * slotB + 1];
				float ps2 = ps * ps;
				float alp = alp0 + partialEner[slotB] + mat.corr01[slotA][slotB];
				if (ps2 * subAlp > alp * subPs2) {
					subPs2 = ps2;
					subAlp = alp;
					candI0 = 5 * slotA;
					candI1 = 5 * slotB + 1;
				}
			}
		}

		if (subPs2 * globalBestAlp > subAlp * globalBestPs2) {
			globalBestPs2 = subPs2;
			globalBestAlp = subAlp;
			bestPos0 = candI0;
			bestPos1 = candI1;
			bestPos2 = chosenI2;
			bestPos3 = chosenI3;
		}

		/* Pass B: fix best (i0, i3) from top-2 peaks of track3, then search all (i1, i2) */
		pairPs2 = -1.0f;
		pairAlp = 1.0f;
		pairPs = 0.0f;
		int32_t chosenI0 = 0;
		chosenI3 = track3;
		int32_t prevPeak3 = -1;

		for (int32_t peakIter = 0; peakIter < 2; peakIter++) {
			float maxDn = -1.0f;
			int32_t peak3 = track3;
			for (int32_t idx = 0; idx < 8; idx++) {
				int32_t pos = 5 * idx + track3;
				if (pos != prevPeak3 && dn[pos] > maxDn) {
					maxDn = dn[pos];
					peak3 = pos;
				}
			}
			prevPeak3 = peak3;

			int32_t slotD = peak3 / 5;
			float halfDiag3 = 0.5f * diag3[slotD];
			for (int32_t slotA = 0; slotA < 8; slotA++) {
				int32_t pos0 = 5 * slotA;
				float ps = dn[peak3] + dn[pos0];
				float ps2 = ps * ps;
				float alp = halfDiag3 + 0.5f * mat.diag[0][slotA] + corr0X[slotA][slotD];
				if (ps2 * pairAlp > alp * pairPs2) {
					pairPs2 = ps2;
					pairAlp = alp;
					pairPs = ps;
					chosenI0 = pos0;
					chosenI3 = peak3;
				}
			}
		}

		int32_t chosenSlotA = chosenI0 / 5;
		packedTriplet = chosenI3 / 5;
		for (int32_t slotC = 0; slotC < 8; slotC++)
			partialEner[slotC] = 0.5f * mat.diag[2][slotC] + mat.corr02Or11[chosenSlotA][slotC] + corr2X[slotC][packedTriplet];

		subPs2 = -1.0f;
		subAlp = 1.0f;
		candI1 = 1;
		int32_t candI2 = 2;
		for (int32_t slotB = 0; slotB < 8; slotB++) {
			float ps1 = pairPs + dn[5 * slotB + 1];
			float alp1 = pairAlp + 0.5f * mat.diag[1][slotB] + mat.corr01[chosenSlotA][slotB] + corr1X[slotB][packedTriplet];
			for (int32_t slotC = 0; slotC < 8; slotC++) {
				float ps = ps1 + dn[5 * slotC + 2];
				float ps2 = ps * ps;
				float alp = alp1 + partialEner[slotC] + mat.corr12[slotB][slotC];
				if (ps2 * subAlp > alp * subPs2) {
					subPs2 = ps2;
					subAlp = alp;
					candI1 = 5 * slotB + 1;
					candI2 = 5 * slotC + 2;
				}
			}
		}

		if (subPs2 * globalBestAlp > subAlp * globalBestPs2) {
			globalBestPs2 = subPs2;
			globalBestAlp = subAlp;
			bestPos0 = chosenI0;
			bestPos1 = candI1;
			bestPos2 = candI2;
			bestPos3 = chosenI3;
		}
	}

	int32_t signA = (int32_t)signVec[bestPos0];
	int32_t signB = (int32_t)signVec[bestPos1];
	int32_t signC = (int32_t)signVec[bestPos2];
	int32_t signD = (int32_t)signVec[bestPos3];

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		codeOut[i] = 0.0f;
		filtCodeOut[i] = 0.0f;
	}
	codeOut[bestPos0] = (float)signA;
	codeOut[bestPos1] = (float)signB;
	codeOut[bestPos2] = (float)signC;
	codeOut[bestPos3] = (float)signD;

	for (int32_t i = bestPos0; i < G729_SUBFRAME_LEN; i++)
		filtCodeOut[i] = (signA > 0) ? impulse[i - bestPos0] : -impulse[i - bestPos0];
	for (int32_t i = bestPos1; i < G729_SUBFRAME_LEN; i++)
		filtCodeOut[i] += (signB > 0) ? impulse[i - bestPos1] : -impulse[i - bestPos1];
	for (int32_t i = bestPos2; i < G729_SUBFRAME_LEN; i++)
		filtCodeOut[i] += (signC > 0) ? impulse[i - bestPos2] : -impulse[i - bestPos2];
	for (int32_t i = bestPos3; i < G729_SUBFRAME_LEN; i++)
		filtCodeOut[i] += (signD > 0) ? impulse[i - bestPos3] : -impulse[i - bestPos3];

	int32_t signs = 0;
	if (signA > 0)
		signs += 1;
	if (signB > 0)
		signs += 2;
	if (signC > 0)
		signs += 4;
	if (signD > 0)
		signs += 8;
	*signOut = signs;

	int32_t codeIdx = (bestPos0 / 5) + ((bestPos1 / 5) << 3) + ((bestPos2 / 5) << 6)
	                + (((bestPos3 % 5) - 3 + 2 * (bestPos3 / 5)) << 9);

	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int32_t i = pitchLag; i < G729_SUBFRAME_LEN; i++)
			codeOut[i] += codeOut[i - pitchLag] * pitchSharp;
	}

	return codeIdx;
}

G729_VFP int32_t g729AcelpCode64k(const float *target, float *impulse, int32_t pitchLag, float pitchSharp,
                                  float *codeOut, float *filtCodeOut, int32_t *signOut)
{
	G729CorrMatLayout mat;
	float dn[G729_SUBFRAME_LEN];
	int32_t signVec[G729_SUBFRAME_LEN];

	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int32_t i = pitchLag; i < G729_SUBFRAME_LEN; i++)
			impulse[i] += impulse[i - pitchLag] * pitchSharp;
	}

	g729CorH(impulse, target, dn);
	g729CorHMatrix(impulse, &mat.diag[0][0], 0);

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		if (dn[i] >= 0.0f) {
			signVec[i] = 1;
		} else {
			dn[i] = -dn[i];
			signVec[i] = -1;
		}
	}

	g729ScaleCrossBlockInt(mat.corr01, signVec, 0, 1);
	g729ScaleCrossBlockInt(mat.corr02Or11, signVec, 1, 1);
	g729ScaleCrossBlockInt(mat.corr03, signVec, 0, 3);
	g729ScaleCrossBlockInt(mat.corr04Or34, signVec, 3, 4);
	g729ScaleCrossBlockInt(mat.corr12, signVec, 1, 2);
	g729ScaleCrossBlockInt(mat.corr13, signVec, 1, 3);
	g729ScaleCrossBlockInt(mat.corr14, signVec, 1, 4);
	g729ScaleCrossBlockInt(mat.corr23, signVec, 2, 3);
	g729ScaleCrossBlockInt(mat.corr24, signVec, 2, 4);

	int32_t bestSlotA = 1;
	int32_t bestSlotB = 0;
	float bestAlp = 1.0e38f;
	float bestPs2 = 0.0f;

	/* Track 0 residue 1 (even chosenSlotA = 2*i) vs Track 1 residue 0 (idx1 = 3*j) */
	for (int32_t j = 0; j < 8; j++) {
		for (int32_t i = 0; i < 8; i++) {
			float ps = dn[5 * j] + dn[5 * i + 1];
			float ps2 = ps * ps;
			float alp = mat.diag[0][j] + mat.diag[1][i] + 2.0f * mat.corr01[j][i];
			if (ps2 * bestAlp > alp * bestPs2) {
				bestAlp = alp;
				bestPs2 = ps2;
				bestSlotA = 2 * i;
				bestSlotB = 3 * j;
			}
		}
	}

	/* Track 0 residue 1 (chosenSlotA = 2*i) vs Track 1 residue 2 (idx1 = 3*j + 1) */
	for (int32_t i = 0; i < 8; i++) {
		for (int32_t j = 0; j < 8; j++) {
			float ps = dn[5 * i + 1] + dn[5 * j + 2];
			float ps2 = ps * ps;
			float alp = mat.diag[1][i] + mat.diag[2][j] + 2.0f * mat.corr12[i][j];
			if (ps2 * bestAlp > alp * bestPs2) {
				bestAlp = alp;
				bestPs2 = ps2;
				bestSlotA = 2 * i;
				bestSlotB = 3 * j + 1;
			}
		}
	}

	/* Track 0 residue 1 (chosenSlotA = 2*i) vs Track 1 residue 4 (idx1 = 3*j + 2) */
	for (int32_t i = 0; i < 8; i++) {
		for (int32_t j = 0; j < 8; j++) {
			float ps = dn[5 * i + 1] + dn[5 * j + 4];
			float ps2 = ps * ps;
			float alp = mat.diag[1][i] + mat.diag[4][j] + 2.0f * mat.corr14[i][j];
			if (ps2 * bestAlp > alp * bestPs2) {
				bestAlp = alp;
				bestPs2 = ps2;
				bestSlotA = 2 * i;
				bestSlotB = 3 * j + 2;
			}
		}
	}

	/* Track 0 residue 1 (chosenSlotA = 2*i) vs Track 1 residue 1 (idx1 = 24 + j) */
	for (int32_t i = 0; i < 8; i++) {
		for (int32_t j = 0; j < 8; j++) {
			float ps = dn[5 * i + 1] + dn[5 * j + 1];
			float ps2 = ps * ps;
			float alp = mat.diag[1][i] + mat.diag[1][j] + 2.0f * mat.corr02Or11[i][j];
			if (ps2 * bestAlp > alp * bestPs2) {
				bestAlp = alp;
				bestPs2 = ps2;
				bestSlotA = 2 * i;
				bestSlotB = 24 + j;
			}
		}
	}

	/* Track 0 residue 3 (odd chosenSlotA = 2*i + 1) vs Track 1 residue 0 (idx1 = 3*j) */
	for (int32_t j = 0; j < 8; j++) {
		for (int32_t i = 0; i < 8; i++) {
			float ps = dn[5 * j] + dn[5 * i + 3];
			float ps2 = ps * ps;
			float alp = mat.diag[0][j] + mat.diag[3][i] + 2.0f * mat.corr03[j][i];
			if (ps2 * bestAlp > alp * bestPs2) {
				bestAlp = alp;
				bestPs2 = ps2;
				bestSlotA = 2 * i + 1;
				bestSlotB = 3 * j;
			}
		}
	}

	/* Track 0 residue 3 (chosenSlotA = 2*i + 1) vs Track 1 residue 2 (idx1 = 3*j + 1) */
	for (int32_t j = 0; j < 8; j++) {
		for (int32_t i = 0; i < 8; i++) {
			float ps = dn[5 * j + 2] + dn[5 * i + 3];
			float ps2 = ps * ps;
			float alp = mat.diag[2][j] + mat.diag[3][i] + 2.0f * mat.corr23[j][i];
			if (ps2 * bestAlp > alp * bestPs2) {
				bestAlp = alp;
				bestPs2 = ps2;
				bestSlotA = 2 * i + 1;
				bestSlotB = 3 * j + 1;
			}
		}
	}

	/* Track 0 residue 3 (chosenSlotA = 2*i + 1) vs Track 1 residue 4 (idx1 = 3*j + 2) */
	for (int32_t i = 0; i < 8; i++) {
		for (int32_t j = 0; j < 8; j++) {
			float ps = dn[5 * i + 3] + dn[5 * j + 4];
			float ps2 = ps * ps;
			float alp = mat.diag[3][i] + mat.diag[4][j] + 2.0f * mat.corr04Or34[i][j];
			if (ps2 * bestAlp > alp * bestPs2) {
				bestAlp = alp;
				bestPs2 = ps2;
				bestSlotA = 2 * i + 1;
				bestSlotB = 3 * j + 2;
			}
		}
	}

	/* Track 0 residue 3 (chosenSlotA = 2*i + 1) vs Track 1 residue 1 (idx1 = 24 + j) */
	for (int32_t j = 0; j < 8; j++) {
		for (int32_t i = 0; i < 8; i++) {
			float ps = dn[5 * j + 1] + dn[5 * i + 3];
			float ps2 = ps * ps;
			float alp = mat.diag[1][j] + mat.diag[3][i] + 2.0f * mat.corr13[j][i];
			if (ps2 * bestAlp > alp * bestPs2) {
				bestAlp = alp;
				bestPs2 = ps2;
				bestSlotA = 2 * i + 1;
				bestSlotB = 24 + j;
			}
		}
	}

	int32_t pos0 = g_g729TrackTable0[bestSlotA];
	int32_t pos1 = g_g729TrackTable1[bestSlotB];
	int32_t signA = signVec[pos0];
	int32_t signB = signVec[pos1];

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		codeOut[i] = 0.0f;
		filtCodeOut[i] = 0.0f;
	}
	codeOut[pos0] = (float)signA;
	codeOut[pos1] += (float)signB;
	*signOut = (signA > 0) + 2 * (signB > 0);

	for (int32_t i = pos0; i < G729_SUBFRAME_LEN; i++)
		filtCodeOut[i] = (signA > 0) ? impulse[i - pos0] : -impulse[i - pos0];
	for (int32_t i = pos1; i < G729_SUBFRAME_LEN; i++)
		filtCodeOut[i] += (signB > 0) ? impulse[i - pos1] : -impulse[i - pos1];

	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int32_t i = pitchLag; i < G729_SUBFRAME_LEN; i++)
			codeOut[i] += codeOut[i - pitchLag] * pitchSharp;
	}

	return g_g729InvGray[bestSlotA] + 16 * g_g729InvGray[bestSlotB];
}

/* the search buffers of the 10- and 12-pulse codebooks, one frame object */
typedef struct G729AcelpSearch {
	float crossCorr[5][8][8];
	float hPad[3 * G729_SUBFRAME_LEN];
	float hNeg[G729_SUBFRAME_LEN];
	float dn[G729_SUBFRAME_LEN];
	float signVec[G729_SUBFRAME_LEN];
	float signNeg[G729_SUBFRAME_LEN];
	float diagCorr[5][8];
} G729AcelpSearch;

void g729AcelpCode12p(const float *target, const float *residual, const float *impulse,
                      float *codeOut, float *filtCodeOut, int32_t *indices)
{
	G729AcelpSearch search;
	float corTrackA[8];
	float corTrackB[8];
	float trackMax[5];
	int32_t trackBestPos[5];
	int32_t startTrack[3];
	int32_t curPos[12];
	int32_t bestPos[12];

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		search.hPad[i] = 0.0f;
		search.hPad[2 * G729_SUBFRAME_LEN + i] = 0.0f;
	}
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		search.hPad[G729_SUBFRAME_LEN + i] = impulse[i];
	float *hBase = &search.hPad[G729_SUBFRAME_LEN];

	g729CorH(hBase, target, search.dn);

	float enerRes = 0.0f;
	float enerDn = 0.0f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		enerRes += residual[i] * residual[i];
		enerDn += search.dn[i] * search.dn[i];
	}
	if (enerRes < 0.01f)
		enerRes = 0.01f;
	if (enerDn < 0.01f)
		enerDn = 0.01f;
	float invRes = 1.0f / __builtin_sqrtf(enerRes);
	float invDn = 1.0f / __builtin_sqrtf(enerDn);

	int32_t maxPos = 0;
	for (int32_t t = 0; t < 5; t++) {
		float maxScore = -1.0f;
		for (int32_t pos = t; pos < G729_SUBFRAME_LEN; pos += 5) {
			float dnVal = search.dn[pos];
			float score = invRes * residual[pos] + dnVal * invDn;
			if (score >= 0.0f) {
				search.signVec[pos] = 1.0f;
				search.signNeg[pos] = -1.0f;
			} else {
				search.signVec[pos] = -1.0f;
				search.signNeg[pos] = 1.0f;
				dnVal = -dnVal;
			}
			float absScore = g729Fabsf(score);
			if (absScore > maxScore) {
				maxScore = absScore;
				maxPos = pos;
			}
			search.dn[pos] = dnVal;
		}
		trackMax[t] = maxScore;
		trackBestPos[t] = maxPos;
	}

	g729CorHDiag(search.signVec, search.signNeg, hBase, search.hNeg, search.diagCorr, search.crossCorr);
	float *vec = search.signNeg;	/* the pulse vector reuses signNeg, dead from here */

	float pairScore[5];
	for (int32_t t = 0; t < 5; t++)
		pairScore[t] = trackMax[t] + trackMax[(t + 1) % 5];

	for (int32_t iter = 0; iter < 3; iter++) {
		float maxPair = pairScore[0];
		int32_t bestT = 0;
		for (int32_t t = 1; t < 5; t++) {
			if (pairScore[t] > maxPair) {
				maxPair = pairScore[t];
				bestT = t;
			}
		}
		startTrack[iter] = bestT;
		pairScore[bestT] = -1.0f;
	}

	float bestPs2 = -1.0f;
	float bestAlp = 1.0f;

	for (int32_t iter = 0; iter < 3; iter++) {
		int32_t tStart = startTrack[iter];
		int32_t initTrackA = g_g729TrackOrder[tStart];
		int32_t initTrackB = g_g729TrackOrder[tStart + 1];
		curPos[0] = trackBestPos[initTrackA];
		curPos[1] = trackBestPos[initTrackB];

		float ps = search.dn[curPos[0]] + search.dn[curPos[1]];
		float alp = search.diagCorr[initTrackA][curPos[0] / 5] + search.diagCorr[initTrackB][curPos[1] / 5]
		          + search.crossCorr[initTrackA][curPos[0] / 5][curPos[1] / 5];

		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			vec[i] = 0.0f;

		int32_t prevA = curPos[0];
		int32_t prevB = curPos[1];
		for (int32_t m = 0; m < 5; m++) {
			const float *srcA = (search.signVec[prevA] >= 0.0f) ? hBase : search.hNeg;
			const float *srcB = (search.signVec[prevB] >= 0.0f) ? hBase : search.hNeg;
			for (int32_t k = prevA; k < G729_SUBFRAME_LEN; k++)
				vec[k] += srcA[k - prevA];
			for (int32_t k = prevB; k < G729_SUBFRAME_LEN; k++)
				vec[k] += srcB[k - prevB];

			int32_t trackA = g_g729TrackOrder[tStart + 2 * m + 2];
			int32_t trackB = g_g729TrackOrder[tStart + 2 * m + 3];
			g729CorHTrack(hBase, vec, trackA, search.signVec, search.diagCorr, corTrackA, corTrackB);

			float subPs2 = -1.0f;
			float subAlp = 1.0f;
			int32_t pickA = trackA;
			int32_t pickB = trackB;
			for (int32_t ia = 0; ia < 8; ia++) {
				int32_t posA = 5 * ia + trackA;
				float ps1 = ps + search.dn[posA];
				float alp1 = alp + corTrackA[ia];
				for (int32_t ib = 0; ib < 8; ib++) {
					int32_t posB = 5 * ib + trackB;
					float ps2 = (ps1 + search.dn[posB]) * (ps1 + search.dn[posB]);
					float alp2 = alp1 + corTrackB[ib] + search.crossCorr[trackA][ia][ib];
					if (ps2 * subAlp > alp2 * subPs2) {
						subPs2 = ps2;
						subAlp = alp2;
						pickA = posA;
						pickB = posB;
					}
				}
			}

			curPos[2 * m + 2] = pickA;
			curPos[2 * m + 3] = pickB;
			ps += search.dn[pickA] + search.dn[pickB];
			alp = subAlp;
			prevA = pickA;
			prevB = pickB;
		}

		float totalPs2 = ps * ps;
		if (totalPs2 * bestAlp > alp * bestPs2) {
			for (int32_t i = 0; i < 12; i++)
				bestPos[i] = curPos[i];
			bestAlp = alp;
			bestPs2 = totalPs2;
		}
	}

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		codeOut[i] = 0.0f;
		filtCodeOut[i] = 0.0f;
	}

	int32_t trackIdx[5] = { -1, -1, -1, -1, -1 };
	for (int32_t p = 2; p < 12; p++) {
		int32_t pos = bestPos[p];
		int32_t q = pos / 5;
		int32_t track = pos % 5;
		if (search.signVec[pos] > 0.0f) {
			codeOut[pos] += 1.0f;
			for (int32_t k = pos; k < G729_SUBFRAME_LEN; k++)
				filtCodeOut[k] += hBase[k - pos];
		} else {
			codeOut[pos] -= 1.0f;
			for (int32_t k = pos; k < G729_SUBFRAME_LEN; k++)
				filtCodeOut[k] -= hBase[k - pos];
			q += 8;
		}
		g729PackTwoPulses(trackIdx, track, q);
	}

	int32_t lastTrack = 0;
	for (int32_t p = 0; p < 2; p++) {
		int32_t pos = bestPos[p];
		uint32_t q = (uint32_t)(pos / 5);
		int32_t track = pos % 5;
		lastTrack = track;
		if (search.signVec[pos] > 0.0f) {
			codeOut[pos] += 1.0f;
			for (int32_t k = pos; k < G729_SUBFRAME_LEN; k++)
				filtCodeOut[k] += hBase[k - pos];
		} else {
			codeOut[pos] -= 1.0f;
			for (int32_t k = pos; k < G729_SUBFRAME_LEN; k++)
				filtCodeOut[k] -= hBase[k - pos];
			q += 8U;
		}

		uint32_t packed = (uint32_t)trackIdx[track];
		uint32_t pulseA = (packed >> 4) & 0xFU;
		uint32_t pulseB = packed & 0xFU;
		uint32_t pulseC = q;

		if ((pulseA & 7U) > (pulseB & 7U)) {
			uint32_t tmp = pulseA;
			pulseA = pulseB;
			pulseB = tmp;
		}
		if ((pulseC & 7U) < (pulseA & 7U)) {
			uint32_t tmp = pulseA;
			pulseA = pulseC;
			pulseC = tmp;
		}
		if ((pulseB & 7U) > (pulseC & 7U)) {
			uint32_t tmp = pulseB;
			pulseB = pulseC;
			pulseC = tmp;
		}

		uint32_t signMask = ((pulseC & 8U) != 0U ? 1U : 0U)
		                  + ((pulseB >> 2) & 2U)
		                  + ((pulseA >> 1) & 4U);
		int32_t packedTriplet;
		switch (signMask) {
		case 1:
		case 6:
			packedTriplet = (int32_t)(pulseB + 16U * (pulseA & 7U) + ((pulseC & 7U) << 7));
			break;
		case 2:
		case 5:
			packedTriplet = (int32_t)(pulseC + 16U * (pulseA & 7U) + ((pulseB & 7U) << 7));
			break;
		case 3:
		case 4:
			packedTriplet = (int32_t)(pulseA + 16U * (pulseC & 7U) + ((pulseB & 7U) << 7));
			break;
		default:
			packedTriplet = (int32_t)(pulseC + 16U * (pulseB & 7U) + ((pulseA & 7U) << 7));
			break;
		}

		if (p == 0)
			indices[0] = packedTriplet + (track << 10);
		else
			indices[1] = packedTriplet;
	}

	indices[2] = trackIdx[(lastTrack + 1) % 5] & 0x7F;
	indices[3] = trackIdx[(lastTrack + 2) % 5] & 0x7F;
	indices[4] = trackIdx[(lastTrack + 3) % 5] & 0x7F;
}

void g729AcelpCode10p(const float *target, const float *residual, const float *impulse,
                      float *codeOut, float *filtCodeOut, int32_t *indices)
{
	G729AcelpSearch search;
	float corTrackA[8];
	float corTrackB[8];
	float trackMax[5];
	int32_t trackBestPos[5];
	int32_t startTrack[3];
	int32_t curPos[10];
	int32_t bestPos[10];

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		search.hPad[i] = 0.0f;
		search.hPad[2 * G729_SUBFRAME_LEN + i] = 0.0f;
	}
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		search.hPad[G729_SUBFRAME_LEN + i] = impulse[i];
	float *hBase = &search.hPad[G729_SUBFRAME_LEN];

	g729CorH(hBase, target, search.dn);

	float enerRes = 0.0f;
	float enerDn = 0.0f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		enerRes += residual[i] * residual[i];
		enerDn += search.dn[i] * search.dn[i];
	}
	if (enerRes < 0.01f)
		enerRes = 0.01f;
	if (enerDn < 0.01f)
		enerDn = 0.01f;
	float invRes = 1.0f / __builtin_sqrtf(enerRes);
	float invDn = 1.0f / __builtin_sqrtf(enerDn);

	int32_t maxPos = 0;
	for (int32_t t = 0; t < 5; t++) {
		float maxScore = -1.0f;
		for (int32_t pos = t; pos < G729_SUBFRAME_LEN; pos += 5) {
			float dnVal = search.dn[pos];
			float score = invRes * residual[pos] + dnVal * invDn;
			if (score >= 0.0f) {
				search.signVec[pos] = 1.0f;
				search.signNeg[pos] = -1.0f;
			} else {
				search.signVec[pos] = -1.0f;
				search.signNeg[pos] = 1.0f;
				dnVal = -dnVal;
			}
			float absScore = g729Fabsf(score);
			if (absScore > maxScore) {
				maxScore = absScore;
				maxPos = pos;
			}
			search.dn[pos] = dnVal;
		}
		trackMax[t] = maxScore;
		trackBestPos[t] = maxPos;
	}

	g729CorHDiag(search.signVec, search.signNeg, hBase, search.hNeg, search.diagCorr, search.crossCorr);
	float *vec = search.signNeg;	/* the pulse vector reuses signNeg, dead from here */

	float pairScore[5];
	for (int32_t t = 0; t < 5; t++)
		pairScore[t] = trackMax[t] + trackMax[(t + 1) % 5];

	for (int32_t iter = 0; iter < 3; iter++) {
		float maxPair = pairScore[0];
		int32_t bestT = 0;
		for (int32_t t = 1; t < 5; t++) {
			if (pairScore[t] > maxPair) {
				maxPair = pairScore[t];
				bestT = t;
			}
		}
		startTrack[iter] = bestT;
		pairScore[bestT] = -1.0f;
	}

	float bestPs2 = -1.0f;
	float bestAlp = 1.0f;

	for (int32_t iter = 0; iter < 3; iter++) {
		int32_t tStart = startTrack[iter];
		int32_t initTrackA = g_g729TrackOrder[tStart];
		int32_t initTrackB = g_g729TrackOrder[tStart + 1];
		curPos[0] = trackBestPos[initTrackA];
		curPos[1] = trackBestPos[initTrackB];

		float ps = search.dn[curPos[0]] + search.dn[curPos[1]];
		float alp = search.diagCorr[initTrackA][curPos[0] / 5] + search.diagCorr[initTrackB][curPos[1] / 5]
		          + search.crossCorr[initTrackA][curPos[0] / 5][curPos[1] / 5];

		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			vec[i] = 0.0f;

		int32_t prevA = curPos[0];
		int32_t prevB = curPos[1];
		for (int32_t m = 0; m < 4; m++) {
			const float *srcA = (search.signVec[prevA] >= 0.0f) ? hBase : search.hNeg;
			const float *srcB = (search.signVec[prevB] >= 0.0f) ? hBase : search.hNeg;
			for (int32_t k = prevA; k < G729_SUBFRAME_LEN; k++)
				vec[k] += srcA[k - prevA];
			for (int32_t k = prevB; k < G729_SUBFRAME_LEN; k++)
				vec[k] += srcB[k - prevB];

			int32_t trackA = g_g729TrackOrder[tStart + 2 * m + 2];
			int32_t trackB = g_g729TrackOrder[tStart + 2 * m + 3];
			g729CorHTrack(hBase, vec, trackA, search.signVec, search.diagCorr, corTrackA, corTrackB);

			float subPs2 = -1.0f;
			float subAlp = 1.0f;
			int32_t pickA = trackA;
			int32_t pickB = trackB;
			for (int32_t ia = 0; ia < 8; ia++) {
				int32_t posA = 5 * ia + trackA;
				float ps1 = ps + search.dn[posA];
				float alp1 = alp + corTrackA[ia];
				for (int32_t ib = 0; ib < 8; ib++) {
					int32_t posB = 5 * ib + trackB;
					float ps2 = (ps1 + search.dn[posB]) * (ps1 + search.dn[posB]);
					float alp2 = alp1 + corTrackB[ib] + search.crossCorr[trackA][ia][ib];
					if (ps2 * subAlp > alp2 * subPs2) {
						subPs2 = ps2;
						subAlp = alp2;
						pickA = posA;
						pickB = posB;
					}
				}
			}

			curPos[2 * m + 2] = pickA;
			curPos[2 * m + 3] = pickB;
			ps += search.dn[pickA] + search.dn[pickB];
			alp = subAlp;
			prevA = pickA;
			prevB = pickB;
		}

		float totalPs2 = ps * ps;
		if (totalPs2 * bestAlp > alp * bestPs2) {
			for (int32_t i = 0; i < 10; i++)
				bestPos[i] = curPos[i];
			bestAlp = alp;
			bestPs2 = totalPs2;
		}
	}

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		codeOut[i] = 0.0f;
		filtCodeOut[i] = 0.0f;
	}
	for (int32_t t = 0; t < 5; t++)
		indices[t] = -1;

	for (int32_t p = 0; p < 10; p++) {
		int32_t pos = bestPos[p];
		int32_t q = pos / 5;
		int32_t track = pos % 5;
		if (search.signVec[pos] > 0.0f) {
			codeOut[pos] += 1.0f;
			for (int32_t k = pos; k < G729_SUBFRAME_LEN; k++)
				filtCodeOut[k] += hBase[k - pos];
		} else {
			codeOut[pos] -= 1.0f;
			for (int32_t k = pos; k < G729_SUBFRAME_LEN; k++)
				filtCodeOut[k] -= hBase[k - pos];
			q += 8;
		}
		g729PackTwoPulses(indices, track, q);
	}

	for (int32_t t = 0; t < 5; t++)
		indices[t] &= 0x7F;
}
