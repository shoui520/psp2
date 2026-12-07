#include "g729_internal.h"

void g729LagControl(int32_t *curLag, int32_t *curFrac, int32_t *prevLag, int32_t *smoothCount,
                    int32_t *savedLag, int32_t *savedFrac)
{
	int32_t lagVal = *curLag;
	int32_t prevVal = *prevLag;
	int32_t diff = lagVal - prevVal;
	int32_t lagLarger = 1;

	if (diff < 0) {
		diff = -diff;
		lagLarger = 0;
	}

	if (diff <= 4) {
		int32_t count = *smoothCount + 1;
		if (count >= 7)
			count = 7;
		*smoothCount = count;
		*savedLag = *curLag;
		*savedFrac = *curFrac;
	} else {
		if (lagLarger != 0) {
			for (int32_t mult = 2; mult <= 4; mult++) {
				int32_t prod = mult * prevVal;
				int32_t delta = prod - lagVal;
				if (delta < 0)
					delta = -prod - lagVal;
				if (delta < diff)
					diff = delta;
			}
		} else {
			for (int32_t mult = 2; mult <= 4; mult++) {
				int32_t prod = mult * lagVal;
				int32_t delta = prod - prevVal;
				if (delta < 0)
					delta = -prod - prevVal;
				if (delta < diff)
					diff = delta;
			}
		}

		if (diff > 4) {
			*smoothCount = 0;
			*savedLag = *curLag;
			*savedFrac = *curFrac;
		} else {
			if (*smoothCount > 0) {
				*curLag = *savedLag;
				*curFrac = *savedFrac;
			}
			(*smoothCount)--;
			if (*smoothCount < 0)
				*smoothCount = 0;
		}
	}

	*prevLag = *curLag;
}

__attribute__((noinline))
void g729DecPulses(uint32_t index, int32_t track, uint32_t numPulses, float *codeVec)
{
	float sign = ((index & 8U) != 0U) ? -1.0f : 1.0f;
	uint32_t posFirst = 5U * (index & 7U) + (uint32_t)track;

	codeVec[posFirst] = sign;
	if (numPulses > 1U) {
		uint32_t posSecond = 5U * ((index >> 4) & 7U) + (uint32_t)track;
		if (posFirst < posSecond)
			sign = -sign;
		codeVec[posSecond] += sign;
		if (numPulses == 3U) {
			uint32_t posThird = 5U * ((index >> 7) & 7U) + (uint32_t)track;
			if (posSecond < posThird)
				sign = -sign;
			codeVec[posThird] += sign;
		}
	}
}

void g729DecAcelp4p(uint32_t signBits, uint32_t posBits, float *codeVec)
{
	uint32_t pos[4];

	pos[0] = 5U * (posBits & 7U);
	pos[1] = 5U * ((posBits >> 3) & 7U) + 1U;
	pos[2] = 5U * ((posBits >> 6) & 7U) + 2U;
	pos[3] = 5U * ((posBits >> 10) & 7U) + (((posBits >> 9) & 1U) + 3U);

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		codeVec[i] = 0.0f;

	for (int32_t j = 0; j < 4; j++) {
		if ((signBits & 1U) != 0U)
			codeVec[pos[j]] = 1.0f;
		else
			codeVec[pos[j]] = -1.0f;
		signBits >>= 1;
	}
}

void g729DecAcelp10p(const uint32_t *indices, float *codeVec)
{
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		codeVec[i] = 0.0f;
	g729DecPulses(indices[0], 0, 2U, codeVec);
	g729DecPulses(indices[1], 1, 2U, codeVec);
	g729DecPulses(indices[2], 2, 2U, codeVec);
	g729DecPulses(indices[3], 3, 2U, codeVec);
	g729DecPulses(indices[4], 4, 2U, codeVec);
}

void g729DecAcelp12p(const uint32_t *indices, float *codeVec)
{
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		codeVec[i] = 0.0f;

	uint32_t track = (indices[0] >> 10) & 7U;
	if (track > 4U)
		track = 4U;

	g729DecPulses(indices[0], (int32_t)track, 3U, codeVec);
	track++;
	if (track >= 5U)
		track = 0U;
	g729DecPulses(indices[1], (int32_t)track, 3U, codeVec);
	track++;
	if (track >= 5U)
		track = 0U;
	g729DecPulses(indices[2], (int32_t)track, 2U, codeVec);
	track++;
	if (track >= 5U)
		track = 0U;
	g729DecPulses(indices[3], (int32_t)track, 2U, codeVec);
	track++;
	if (track >= 5U)
		track = 0U;
	g729DecPulses(indices[4], (int32_t)track, 2U, codeVec);
}

void g729DecAcelp2p(uint32_t signBits, uint32_t posBits, float *codeVec)
{
	int32_t pos[2];

	pos[0] = g_g729TrackTable0[g_g729Gray[posBits & 0xFU]];
	pos[1] = g_g729TrackTable1[g_g729Gray[(posBits >> 4) & 0x1FU]];

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		codeVec[i] = 0.0f;

	for (int32_t j = 0; j < 2; j++) {
		if ((signBits & 1U) != 0U)
			codeVec[pos[j]] += 1.0f;
		else
			codeVec[pos[j]] -= 1.0f;
		signBits >>= 1;
	}
}

G729_VFP void g729UpdateBfiGain(G729TamingState *state, float pitchGain, float codeGain)
{
	for (int32_t i = 5; i > 0; i--)
		state->pastPitchGain[i] = state->pastPitchGain[i - 1];
	state->pastPitchGain[0] = pitchGain;
	state->bfiMode = 2;
	state->pastCodeGain = codeGain;
	state->onsetFlag = 0;
}

void g729BwdStatMode(int32_t *bwdDominant, int32_t isBwd, G729BwdCountState *counts)
{
	if (isBwd != 0)
		counts->bwdCount++;
	else
		counts->fwdCount++;

	uint32_t total = counts->bwdCount + counts->fwdCount;
	if (total == 100U) {
		counts->bwdCount >>= 1;
		counts->fwdCount >>= 1;
	}

	*bwdDominant = 0;
	if (total >= 10U) {
		if (counts->bwdCount > 4U * counts->fwdCount)
			*bwdDominant = 1;
	}
}

void g729InitExcErr(G729TamingState *state)
{
	for (int32_t i = 0; i < 4; i++)
		state->excErr[i] = 1.0f;
}

int32_t g729TestErr(int32_t pitchLag, int32_t pitchFrac, const G729TamingState *state)
{
	if (pitchFrac > 0)
		pitchLag++;

	int32_t zoneEnd = (int32_t)((float)(pitchLag + 8) * 0.025f);
	int32_t delta = pitchLag - 50;
	if (delta < 0)
		delta = 0;
	int32_t zoneStart = (int32_t)((float)delta * 0.025f);

	float maxErr = -1.0f;
	for (int32_t i = zoneEnd; i >= zoneStart; i--) {
		if (maxErr < state->excErr[i])
			maxErr = state->excErr[i];
	}

	return (maxErr > 60000.0f) ? 1 : 0;
}

G729_VFP void g729UpdateExcErr(int32_t pitchLag, G729TamingState *state, float gainPitch)
{
	float worst = -1.0f;
	int32_t startOffset = pitchLag - G729_SUBFRAME_LEN;

	if (startOffset < 0) {
		float tmp = 1.0f + gainPitch * state->excErr[0];
		if (worst < tmp)
			worst = tmp;
		tmp = 1.0f + gainPitch * tmp;
		if (worst < tmp)
			worst = tmp;
	} else {
		int32_t zoneStart = (int32_t)((float)startOffset * 0.025f);
		int32_t zoneEnd = (int32_t)((float)(pitchLag - 1) * 0.025f);
		for (int32_t i = zoneStart; i <= zoneEnd; i++) {
			float tmp = 1.0f + gainPitch * state->excErr[i];
			if (worst < tmp)
				worst = tmp;
		}
	}

	for (int32_t i = 3; i >= 1; i--)
		state->excErr[i] = state->excErr[i - 1];
	state->excErr[0] = worst;
}

void g729GainPredict(const float *pastQuaEn, const float *codeVec, int32_t subfrLen, float *outGcode)
{
	float energy = 0.01f;
	for (int32_t i = 0; i < subfrLen; i++)
		energy += codeVec[i] * codeVec[i];

	float enerLog = g729Log10f(energy / (float)subfrLen);
	float pred = pastQuaEn[0] * g_g729GainPred[0] + pastQuaEn[1] * g_g729GainPred[1];
	pred = pred + 36.0f + pastQuaEn[2] * g_g729GainPred[2] - enerLog * 10.0f + pastQuaEn[3] * g_g729GainPred[3];

	*outGcode = pred;
	*outGcode = g729Powf(10.0f, *outGcode * 0.05f);
}

G729_VFP void g729GainUpdate(float *pastQuaEn, float codeGain)
{
	for (int32_t i = 3; i > 0; i--)
		pastQuaEn[i] = pastQuaEn[i - 1];
	pastQuaEn[0] = 20.0f * g729Log10f(codeGain);
}

void g729GainUpdateErasure(float *pastQuaEn)
{
	float prevTwo = pastQuaEn[2];
	float prevZero = pastQuaEn[0];
	float prevOne = pastQuaEn[1];
	float prevThree = pastQuaEn[3];
	float avgPred = (((prevTwo + prevZero) + prevOne) + prevThree) * 0.25f - 4.0f;

	pastQuaEn[3] = prevTwo;
	pastQuaEn[1] = prevZero;
	pastQuaEn[2] = prevOne;
	if (avgPred < -14.0f)
		avgPred = -14.0f;
	pastQuaEn[0] = avgPred;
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

void g729PwfGamma(float *gammaNum, float *gammaDen, int32_t isBwd)
{
	float val = (isBwd != 0) ? 0.98f : 0.9f;
	gammaNum[0] = val;
	gammaNum[1] = val;
	gammaDen[0] = 0.4f;
	gammaDen[1] = 0.4f;
}

void g729VadInit(G729CoderState *coder)
{
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		coder->vad.meanLsf[i] = 0.0f;
	coder->vad.minE = 1e38f;
	coder->vad.meanEInit = 0.0f;
	coder->vad.meanE = 0.0f;
	coder->vad.meanEl = 0.0f;
	coder->vad.meanZc = 0.0f;
	coder->vad.countSil = 0;
	coder->vad.countUpdate = 0;
	coder->vad.countExt = 0;
	coder->vad.flag = 1;
	coder->vad.lessCount = 0;
}

G729_VFP void g729PhDisp(const float *excIn, float *excOut, float *codeVec, G729CngCommonState *state,
                         float gainCode, float gainPitch)
{
	float ltpExc[G729_SUBFRAME_LEN];
	float origCode[G729_SUBFRAME_LEN];
	int32_t pulsePos[G729_SUBFRAME_LEN];
	int32_t numPulses = 0;

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		ltpExc[i] = excIn[i] - gainCode * codeVec[i];
		origCode[i] = codeVec[i];
		codeVec[i] = 0.0f;
	}

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		if (origCode[i] != 0.0f)
			pulsePos[numPulses++] = i;
	}

	int32_t dispMode;
	if (gainPitch <= 0.6f)
		dispMode = 0;
	else if (gainPitch >= 0.9f)
		dispMode = 2;
	else
		dispMode = 1;

	for (int32_t i = 5; i > 0; i--)
		state->pastPitchGain[i] = state->pastPitchGain[i - 1];
	state->pastPitchGain[0] = gainPitch;

	if (gainCode > 2.0f * state->pastCodeGain) {
		state->onsetFlag = 2;
	} else if (state->onsetFlag != 0) {
		state->onsetFlag--;
	}

	int32_t lowPitchCount = 0;
	for (int32_t i = 0; i < 6; i++) {
		if (state->pastPitchGain[i] < 0.6f)
			lowPitchCount++;
	}
	if (lowPitchCount > 2 && state->onsetFlag == 0)
		dispMode = 0;

	if (state->onsetFlag == 0) {
		if (dispMode - state->bfiMode > 1)
			dispMode--;
	} else {
		if (dispMode < 2)
			dispMode++;
	}

	state->bfiMode = dispMode;
	state->pastCodeGain = gainCode;

	const float *impTable = NULL;
	if (dispMode == 0)
		impTable = g_g729PhImpLow;
	else if (dispMode == 1)
		impTable = g_g729PhImpMid;
	else if (dispMode == 2)
		impTable = g_g729PhImpHigh;

	if (impTable != NULL) {
		for (int32_t p = 0; p < numPulses; p++) {
			int32_t pos = pulsePos[p];
			float amp = origCode[pos];
			for (int32_t k = pos; k < G729_SUBFRAME_LEN; k++)
				codeVec[k] += impTable[k - pos] * amp;
			for (int32_t k = 0; k < pos; k++)
				codeVec[k] += impTable[G729_SUBFRAME_LEN - pos + k] * amp;
		}
	}

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		excOut[i] = ltpExc[i] + codeVec[i] * gainCode;
}

void g729IntBwd(float *aBwd, const float *oldABwd, float *cStatBwd)
{
	float coeff = *cStatBwd - 0.1f;
	if (coeff < 0.0f)
		coeff = 0.0f;

	float oneMinusCoeff = 1.0f - coeff;
	float *aBwdSecond = &aBwd[G729_LPC_ORDER_BWD + 1];

	for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
		aBwdSecond[i] = oneMinusCoeff * aBwdSecond[i] + coeff * oldABwd[i];

	for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
		aBwd[i] = 0.5f * (oldABwd[i] + aBwdSecond[i]);

	*cStatBwd = coeff;
}

G729_VFP float g729EnerDb(const float *synth, int32_t lWindow)
{
	float energy = 0.0f;
	for (int32_t i = 0; i < lWindow; i++)
		energy += synth[i] * synth[i];

	float log2Energy = g729Log10f(energy) / g729Log10f(2.0f);
	if (log2Energy < 4.0f)
		return 0.005f;
	if (energy > 2147483648.0f)
		return 93.181396f;

	int32_t exp = (int32_t)log2Energy;
	int32_t masked = ((int32_t)energy) & (-1 << (exp - 4));
	return 10.0f * g729Log10f((float)masked);
}

void g729AutocorrHybWindow(const float *synth, float *rBwd, float *rexp)
{
	float windowed[145];

	for (int32_t n = 0; n < 145; n++)
		windowed[n] = synth[n] * g_g729HybWindow[144 - n];

	for (int32_t lag = 0; lag <= G729_LPC_ORDER_BWD; lag++) {
		float sumRec = 0.0f;
		for (int32_t j = 30; j < 110; j++)
			sumRec += windowed[j] * windowed[j - lag];
		rexp[lag] = 0.31640625f * rexp[lag] + sumRec;

		float sumTail = 0.0f;
		for (int32_t j = 110; j < 145; j++)
			sumTail += windowed[j] * windowed[j - lag];
		rBwd[lag] = rexp[lag] + sumTail;
	}
}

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

static inline void g729ScaleCrossBlock(float block[8][8], const float *signVec,
                                       const float *signNeg, int32_t trackA, int32_t trackB)
{
	for (int32_t i = 0; i < 8; i++) {
		const float *signRow = (signVec[5 * i + trackA] >= 0.0f) ? signVec : signNeg;
		for (int32_t j = 0; j < 8; j++)
			block[i][j] *= signRow[5 * j + trackB];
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

static inline void g729ScaleCrossBlockInt(float block[8][8], const int32_t *signVec,
                                          int32_t trackA, int32_t trackB)
{
	for (int32_t i = 0; i < 8; i++) {
		int32_t sA = signVec[5 * i + trackA];
		for (int32_t j = 0; j < 8; j++)
			block[i][j] *= (float)(sA * signVec[5 * j + trackB]);
	}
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

void g729AcelpCode12p(const float *target, const float *residual, const float *impulse,
                      float *codeOut, float *filtCodeOut, int32_t *indices)
{
	float crossCorr[5][8][8];
	float hPad[3 * G729_SUBFRAME_LEN];
	float hNeg[G729_SUBFRAME_LEN];
	float dn[G729_SUBFRAME_LEN];
	float signVec[G729_SUBFRAME_LEN];
	float signNeg[G729_SUBFRAME_LEN];
	float diagCorr[5][8];
	float vec[G729_SUBFRAME_LEN];
	float corTrackA[8];
	float corTrackB[8];
	float trackMax[5];
	int32_t trackBestPos[5];
	int32_t startTrack[3];
	int32_t curPos[12];
	int32_t bestPos[12];

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		hPad[i] = 0.0f;
		hPad[G729_SUBFRAME_LEN + i] = impulse[i];
		hPad[2 * G729_SUBFRAME_LEN + i] = 0.0f;
	}
	float *hBase = &hPad[G729_SUBFRAME_LEN];

	g729CorH(hBase, target, dn);

	float enerRes = 0.0f;
	float enerDn = 0.0f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		enerRes += residual[i] * residual[i];
		enerDn += dn[i] * dn[i];
	}
	if (enerRes < 0.01f)
		enerRes = 0.01f;
	if (enerDn < 0.01f)
		enerDn = 0.01f;
	float invRes = 1.0f / g729Sqrtf(enerRes);
	float invDn = 1.0f / g729Sqrtf(enerDn);

	for (int32_t t = 0; t < 5; t++) {
		float maxScore = -1.0f;
		int32_t maxPos = t;
		for (int32_t pos = t; pos < G729_SUBFRAME_LEN; pos += 5) {
			float score = invRes * residual[pos] + invDn * dn[pos];
			if (score < 0.0f) {
				signVec[pos] = -1.0f;
				signNeg[pos] = 1.0f;
				dn[pos] = -dn[pos];
			} else {
				signVec[pos] = 1.0f;
				signNeg[pos] = -1.0f;
			}
			float absScore = g729Fabsf(score);
			if (absScore > maxScore) {
				maxScore = absScore;
				maxPos = pos;
			}
		}
		trackMax[t] = maxScore;
		trackBestPos[t] = maxPos;
	}

	g729CorHDiag(signVec, signNeg, hBase, hNeg, diagCorr, crossCorr);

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

		float ps = dn[curPos[0]] + dn[curPos[1]];
		float alp = diagCorr[initTrackA][curPos[0] / 5] + diagCorr[initTrackB][curPos[1] / 5]
		          + crossCorr[initTrackA][curPos[0] / 5][curPos[1] / 5];

		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			vec[i] = 0.0f;

		int32_t prevA = curPos[0];
		int32_t prevB = curPos[1];
		for (int32_t m = 0; m < 5; m++) {
			const float *srcA = (signVec[prevA] >= 0.0f) ? hBase : hNeg;
			const float *srcB = (signVec[prevB] >= 0.0f) ? hBase : hNeg;
			for (int32_t k = prevA; k < G729_SUBFRAME_LEN; k++)
				vec[k] += srcA[k - prevA];
			for (int32_t k = prevB; k < G729_SUBFRAME_LEN; k++)
				vec[k] += srcB[k - prevB];

			int32_t trackA = g_g729TrackOrder[tStart + 2 * m + 2];
			int32_t trackB = g_g729TrackOrder[tStart + 2 * m + 3];
			g729CorHTrack(hBase, vec, trackA, signVec, diagCorr, corTrackA, corTrackB);

			float subPs2 = -1.0f;
			float subAlp = 1.0f;
			int32_t pickA = trackA;
			int32_t pickB = trackB;
			for (int32_t ia = 0; ia < 8; ia++) {
				int32_t posA = 5 * ia + trackA;
				float ps1 = ps + dn[posA];
				float alp1 = alp + corTrackA[ia];
				for (int32_t ib = 0; ib < 8; ib++) {
					int32_t posB = 5 * ib + trackB;
					float ps2 = (ps1 + dn[posB]) * (ps1 + dn[posB]);
					float alp2 = alp1 + corTrackB[ib] + crossCorr[trackA][ia][ib];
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
			ps += dn[pickA] + dn[pickB];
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
		if (signVec[pos] > 0.0f) {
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
		if (signVec[pos] > 0.0f) {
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
	float crossCorr[5][8][8];
	float hPad[3 * G729_SUBFRAME_LEN];
	float hNeg[G729_SUBFRAME_LEN];
	float dn[G729_SUBFRAME_LEN];
	float signVec[G729_SUBFRAME_LEN];
	float signNeg[G729_SUBFRAME_LEN];
	float diagCorr[5][8];
	float vec[G729_SUBFRAME_LEN];
	float corTrackA[8];
	float corTrackB[8];
	float trackMax[5];
	int32_t trackBestPos[5];
	int32_t startTrack[3];
	int32_t curPos[10];
	int32_t bestPos[10];

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		hPad[i] = 0.0f;
		hPad[G729_SUBFRAME_LEN + i] = impulse[i];
		hPad[2 * G729_SUBFRAME_LEN + i] = 0.0f;
	}
	float *hBase = &hPad[G729_SUBFRAME_LEN];

	g729CorH(hBase, target, dn);

	float enerRes = 0.0f;
	float enerDn = 0.0f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		enerRes += residual[i] * residual[i];
		enerDn += dn[i] * dn[i];
	}
	if (enerRes < 0.01f)
		enerRes = 0.01f;
	if (enerDn < 0.01f)
		enerDn = 0.01f;
	float invRes = 1.0f / g729Sqrtf(enerRes);
	float invDn = 1.0f / g729Sqrtf(enerDn);

	for (int32_t t = 0; t < 5; t++) {
		float maxScore = -1.0f;
		int32_t maxPos = t;
		for (int32_t pos = t; pos < G729_SUBFRAME_LEN; pos += 5) {
			float score = invRes * residual[pos] + invDn * dn[pos];
			if (score < 0.0f) {
				signVec[pos] = -1.0f;
				signNeg[pos] = 1.0f;
				dn[pos] = -dn[pos];
			} else {
				signVec[pos] = 1.0f;
				signNeg[pos] = -1.0f;
			}
			float absScore = g729Fabsf(score);
			if (absScore > maxScore) {
				maxScore = absScore;
				maxPos = pos;
			}
		}
		trackMax[t] = maxScore;
		trackBestPos[t] = maxPos;
	}

	g729CorHDiag(signVec, signNeg, hBase, hNeg, diagCorr, crossCorr);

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

		float ps = dn[curPos[0]] + dn[curPos[1]];
		float alp = diagCorr[initTrackA][curPos[0] / 5] + diagCorr[initTrackB][curPos[1] / 5]
		          + crossCorr[initTrackA][curPos[0] / 5][curPos[1] / 5];

		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			vec[i] = 0.0f;

		int32_t prevA = curPos[0];
		int32_t prevB = curPos[1];
		for (int32_t m = 0; m < 4; m++) {
			const float *srcA = (signVec[prevA] >= 0.0f) ? hBase : hNeg;
			const float *srcB = (signVec[prevB] >= 0.0f) ? hBase : hNeg;
			for (int32_t k = prevA; k < G729_SUBFRAME_LEN; k++)
				vec[k] += srcA[k - prevA];
			for (int32_t k = prevB; k < G729_SUBFRAME_LEN; k++)
				vec[k] += srcB[k - prevB];

			int32_t trackA = g_g729TrackOrder[tStart + 2 * m + 2];
			int32_t trackB = g_g729TrackOrder[tStart + 2 * m + 3];
			g729CorHTrack(hBase, vec, trackA, signVec, diagCorr, corTrackA, corTrackB);

			float subPs2 = -1.0f;
			float subAlp = 1.0f;
			int32_t pickA = trackA;
			int32_t pickB = trackB;
			for (int32_t ia = 0; ia < 8; ia++) {
				int32_t posA = 5 * ia + trackA;
				float ps1 = ps + dn[posA];
				float alp1 = alp + corTrackA[ia];
				for (int32_t ib = 0; ib < 8; ib++) {
					int32_t posB = 5 * ib + trackB;
					float ps2 = (ps1 + dn[posB]) * (ps1 + dn[posB]);
					float alp2 = alp1 + corTrackB[ib] + crossCorr[trackA][ia][ib];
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
			ps += dn[pickA] + dn[pickB];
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
		if (signVec[pos] > 0.0f) {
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

void g729PercVar(float *gamma1, float *gamma2, const float *lsfInt, const float *lsfNew,
                 const float *rC, G729CoderState *coder)
{
	float larNew[2];
	float larInt[2];

	larNew[0] = g729Log10f((1.0f + rC[0]) / (1.0f - rC[0]));
	larNew[1] = g729Log10f((1.0f + rC[1]) / (1.0f - rC[1]));

	larInt[0] = 0.5f * (larNew[0] + coder->pwfLarOld[0]);
	larInt[1] = 0.5f * (larNew[1] + coder->pwfLarOld[1]);
	coder->pwfLarOld[0] = larNew[0];
	coder->pwfLarOld[1] = larNew[1];

	for (uint32_t sf = 0; sf < 2; sf++) {
		const float *lar = (sf == 0) ? larInt : larNew;
		const float *lsf = (sf == 0) ? lsfInt : lsfNew;

		if (coder->pwfSmooth != 0) {
			if (lar[0] < -1.74f && lar[1] > 0.65f)
				coder->pwfSmooth = 0;
		} else {
			if (lar[0] > -1.52f || lar[1] < 0.43f)
				coder->pwfSmooth = 1;
		}

		if (coder->pwfSmooth == 0) {
			gamma1[sf] = 0.98f;
			float minDist = lsf[1] - lsf[0];
			for (uint32_t i = 1; i < G729_LPC_ORDER - 1; i++) {
				float d = lsf[i + 1] - lsf[i];
				if (d < minDist)
					minDist = d;
			}
			float gVal = -6.0f * minDist + 1.0f;
			if (gVal > 0.7f)
				gVal = 0.7f;
			else if (gVal < 0.4f)
				gVal = 0.4f;
			gamma2[sf] = gVal;
		} else {
			gamma1[sf] = 0.94f;
			gamma2[sf] = 0.6f;
		}
	}
}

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

G729_VFP void g729MusDetect(int32_t rate, float rZero, const float *rc, const int32_t *lags,
                            const float *pgains, int32_t prevVad, int32_t frmCount,
                            int32_t prevPrevVad, int32_t *vad, float frmEn,
                            G729CoderState *coder)
{
	float specDiff = 0.0f;
	for (int32_t i = 0; i < G729_LPC_ORDER; i++) {
		float delta = coder->musMeanRc[i] - rc[i];
		specDiff += delta * delta;
	}

	float predGain = (1.0f - rc[0] * rc[0]) * (1.0f - rc[1] * rc[1])
	               * (1.0f - rc[2] * rc[2]) * (1.0f - rc[3] * rc[3]);
	float resEner = 10.0f * g729Log10f(predGain * (rZero * 0.004166667f) + 1.175495e-38f);

	if (*vad == 0) {
		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			coder->musMeanRc[i] = coder->musMeanRc[i] * 0.9f + rc[i] * 0.1f;
		coder->musMeanResEner = coder->musMeanResEner * 0.9f + resEner * 0.1f;
	}

	float pgThresh = (rate != 0) ? 0.63f : 0.73f;
	float avgPg = (pgains[0] + pgains[1] + pgains[2] + pgains[3] + pgains[4]) * 0.040000003f;
	coder->musMeanPg = coder->musMeanPg * 0.8f + avgPg;

	float meanLag = (float)(lags[0] + lags[1] + lags[2] + lags[3] + lags[4]) * 0.2f;
	float lagVar = 0.0f;
	for (int32_t i = 0; i < 5; i++) {
		float d = (float)lags[i] - meanLag;
		lagVar += d * d;
	}
	int32_t pitchStable = (__builtin_sqrtf(lagVar * 0.25f) < 1.3f && coder->musMeanPg > 0.45f) ? 1 : 0;
	int32_t pichFlag = ((pitchStable != 0 || coder->musMeanPg > pgThresh) && prevPrevVad != 0)
	                 || (coder->musMeanPg > pgThresh);

	if (rc[1] <= 0.45f && rc[1] >= 0.0f && coder->musMeanPg < 0.5f)
		coder->musCountLowRc++;
	else
		coder->musCountLowRc = 0;

	if (prevVad == 1 && *vad == 1)
		coder->musCountPich++;

	if ((frmCount & 63) == 0) {
		if (frmCount == 64)
			coder->musMeanPich = (float)coder->musCountPich;
		else
			coder->musMeanPich = coder->musMeanPich * 0.9f + (float)coder->musCountPich * 0.1f;
	}

	if (coder->musCountPich != 0) {
		coder->musCountPichZero = 0;
	} else {
		coder->musCountPichZero++;
		if (coder->musCountPichZero > 500)
			coder->musMeanPich = 0.0f;
	}
	if (coder->musCountLowRc > 150)
		coder->musMeanPich = 0.0f;
	if ((frmCount & 63) == 0)
		coder->musCountPich = 0;

	if (pichFlag != 0)
		coder->musCountConsec++;

	if ((frmCount & 63) == 0) {
		if (frmCount == 64) {
			coder->musMeanConsec = (float)coder->musCountConsec;
		} else if (coder->musCountConsec > 25) {
			coder->musMeanConsec = coder->musMeanConsec * 0.98f + (float)coder->musCountConsec * 0.02f;
		} else if (coder->musCountConsec > 20) {
			coder->musMeanConsec = coder->musMeanConsec * 0.95f + (float)coder->musCountConsec * 0.05f;
		} else {
			coder->musMeanConsec = coder->musMeanConsec * 0.9f + (float)coder->musCountConsec * 0.1f;
		}
	}

	if (coder->musCountConsec != 0) {
		coder->musCountConsecZero = 0;
	} else {
		coder->musCountConsecZero++;
		if (coder->musCountConsecZero > 100)
			coder->musMeanConsec = 0.0f;
	}
	if (coder->musCountLowRc > 150)
		coder->musMeanConsec = 0.0f;
	if ((frmCount & 63) == 0)
		coder->musCountConsec = 0;

	if (rate == 2) {
		int32_t lowPitchCond = (frmCount <= 63) ? 1 : ((coder->musMeanPich >= 5.0f) ? 1 : 0);
		if ((specDiff > 0.15f && (resEner - coder->musMeanResEner) > 4.0f && frmEn > 50.0f)
		 || ((specDiff > 0.38f || (resEner - coder->musMeanResEner) > 4.0f) && frmEn > 50.0f)
		 || ((coder->musMeanConsec >= 10.0f || lowPitchCond != 0) && frmEn > 7.0f)) {
			*vad = 1;
		}
	}
}

G729_VFP void g729Vad(float *lsf, const float *rAuto, const float *sigpp, int32_t frmCount,
                      int32_t prevMarker, int32_t pprevMarker, int32_t *marker,
                      float *energyDb, G729CoderState *coder, float rcFirst)
{
	float fullEner = 10.0f * g729Log10f(rAuto[0] * 0.004166667f + 1.175495e-38f);
	*energyDb = fullEner;

	float lowAcc = 0.0f;
	for (int32_t i = 1; i < 13; i++)
		lowAcc += rAuto[i] * g_g729LbfCorr[i];
	float lowLin = 2.0f * lowAcc + rAuto[0] * g_g729LbfCorr[0];
	if (lowLin < 0.0f)
		lowLin = 0.0f;
	float lowEner = 10.0f * g729Log10f(lowLin * 0.004166667f + 1.175495e-38f);

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lsf[i] *= 0.15915494f;

	float specDist = 0.0f;
	for (int32_t i = 0; i < G729_LPC_ORDER; i++) {
		float delta = lsf[i] - coder->vad.meanLsf[i];
		specDist += delta * delta;
	}

	float zcCount = 0.0f;
	for (int32_t i = 121; i <= 200; i++) {
		if (sigpp[i] * sigpp[i - 1] < 0.0f)
			zcCount += 1.0f;
	}
	float zcRate = zcCount * 0.0125f;

	if (frmCount <= 128) {
		if (fullEner < coder->vad.minE) {
			coder->vad.minE = fullEner;
			coder->vad.prevMin = fullEner;
		}
		if ((frmCount & 7) == 0) {
			coder->vad.minBuf[(frmCount >> 3) - 1] = coder->vad.minE;
			coder->vad.minE = 1.0e38f;
			float minVal = coder->vad.minBuf[0];
			for (int32_t i = 1; i < 15; i++) {
				if (coder->vad.minBuf[i] < minVal)
					minVal = coder->vad.minBuf[i];
			}
			coder->vad.prevMin = minVal;
		}
	} else {
		int32_t mod8 = frmCount & 7;
		if (mod8 == 0) {
			float minVal = coder->vad.minBuf[0];
			for (int32_t i = 1; i < 15; i++) {
				if (coder->vad.minBuf[i] < minVal)
					minVal = coder->vad.minBuf[i];
			}
			coder->vad.prevMin = minVal;
		} else if (mod8 == 1) {
			coder->vad.minE = coder->vad.prevMin;
			coder->vad.nextMin = 1.0e38f;
		}
		if (fullEner < coder->vad.minE)
			coder->vad.minE = fullEner;
		if (fullEner < coder->vad.nextMin)
			coder->vad.nextMin = fullEner;
		if (mod8 == 0) {
			for (int32_t i = 0; i < 15; i++)
				coder->vad.minBuf[i] = coder->vad.minBuf[i + 1];
			coder->vad.minBuf[15] = coder->vad.nextMin;
			float minVal = coder->vad.minBuf[0];
			for (int32_t i = 1; i < 16; i++) {
				if (coder->vad.minBuf[i] < minVal)
					minVal = coder->vad.minBuf[i];
			}
			coder->vad.prevMin = minVal;
		}
	}

	if (frmCount <= 32) {
		if (fullEner < 21.0f) {
			coder->vad.lessCount++;
			*marker = 0;
		} else {
			*marker = 1;
			float weightPrev = (float)(frmCount - coder->vad.lessCount - 1);
			float invCount = 1.0f / (float)(frmCount - coder->vad.lessCount);
			coder->vad.meanEInit = (fullEner + weightPrev * coder->vad.meanEInit) * invCount;
			coder->vad.meanZc = (zcRate + weightPrev * coder->vad.meanZc) * invCount;
			for (int32_t i = 0; i < G729_LPC_ORDER; i++)
				coder->vad.meanLsf[i] = (lsf[i] + weightPrev * coder->vad.meanLsf[i]) * invCount;
		}
		if (frmCount != 32) {
			coder->vad.prevEnergy = fullEner;
			return;
		}
		coder->vad.meanE = coder->vad.meanEInit - 10.0f;
		coder->vad.meanEl = coder->vad.meanEInit - 12.0f;
	}

	float dZc = coder->vad.meanZc - zcRate;
	float dEf = coder->vad.meanE - fullEner;
	float dEl = coder->vad.meanEl - lowEner;

	if (fullEner >= 21.0f) {
		int32_t active = (specDist > dZc * 0.00175f + 0.00085f)
		              || (specDist > dZc * -0.004545455f + 0.001159091f)
		              || (dEf < dZc * -25.0f - 5.0f)
		              || (dEf < dZc * 20.0f - 6.0f)
		              || (dEf < -4.7f)
		              || (dEf < specDist * 8800.0f - 12.2f)
		              || (specDist > 0.0009f)
		              || (dEf < dZc * 25.0f - 7.0f)
		              || (dEf < dZc * -29.09091f - 4.8182f)
		              || (dEf < -5.3f)
		              || (dEl < specDist * 14000.0f - 15.5f)
		              || (dEl > dEf * 0.928571f + 1.14285f)
		              || (dEl < dEf * -1.5f - 9.0f)
		              || (dEl < dEf * 0.714285f - 2.142857f);
		*marker = active ? 1 : 0;
	} else {
		*marker = 0;
	}

	coder->vad.prevMarker = 0;
	if (prevMarker != 0 && *marker == 0 && fullEner > coder->vad.meanE + 2.0f && fullEner > 21.0f) {
		*marker = 1;
		coder->vad.prevMarker = 1;
	}

	if (coder->vad.flag == 1) {
		if (pprevMarker == 1 && prevMarker == 1 && *marker == 0 && g729Fabsf(coder->vad.prevEnergy - fullEner) <= 3.0f) {
			coder->vad.countExt++;
			*marker = 1;
			coder->vad.prevMarker = 1;
			if (coder->vad.countExt <= 4) {
				coder->vad.flag = 1;
			} else {
				coder->vad.countExt = 0;
				coder->vad.flag = 0;
			}
		}
	} else {
		coder->vad.flag = 1;
	}

	if (*marker == 0)
		coder->vad.countSil++;

	if (*marker == 1 && coder->vad.countSil > 10 && (fullEner - coder->vad.prevEnergy) <= 3.0f) {
		*marker = 0;
		coder->vad.countSil = 0;
	}
	if (*marker == 1)
		coder->vad.countSil = 0;

	if (fullEner < coder->vad.meanE + 3.0f && frmCount > 128 && coder->vad.prevMarker == 0 && rcFirst < 0.6f)
		*marker = 0;

	if (fullEner < coder->vad.meanE + 3.0f && rcFirst < 0.75f && specDist < 0.002532959f) {
		coder->vad.countUpdate++;
		float cLsf;
		float cE;
		float cZc;
		if (coder->vad.countUpdate < 20) {
			cE = 0.75f;
			cLsf = 0.6f;
			cZc = 0.8f;
		} else if (coder->vad.countUpdate < 30) {
			cE = 0.95f;
			cLsf = 0.65f;
			cZc = 0.92f;
		} else if (coder->vad.countUpdate < 40) {
			cE = 0.97f;
			cLsf = 0.7f;
			cZc = 0.94f;
		} else if (coder->vad.countUpdate < 50) {
			cE = 0.99f;
			cLsf = 0.75f;
			cZc = 0.96f;
		} else if (coder->vad.countUpdate < 60) {
			cE = 0.995f;
			cLsf = 0.75f;
			cZc = 0.99f;
		} else {
			cE = 0.995f;
			cLsf = 0.75f;
			cZc = 0.998f;
		}

		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			coder->vad.meanLsf[i] = cLsf * coder->vad.meanLsf[i] + (1.0f - cLsf) * lsf[i];
		coder->vad.meanE = cE * coder->vad.meanE + (1.0f - cE) * fullEner;
		coder->vad.meanEl = cE * coder->vad.meanEl + (1.0f - cE) * lowEner;
		coder->vad.meanZc = cZc * coder->vad.meanZc + (1.0f - cZc) * zcRate;
	}

	if ((frmCount > 128 && coder->vad.minE > coder->vad.meanE && specDist < 0.002532959f)
	 || (coder->vad.minE + 10.0f < coder->vad.meanE)) {
		coder->vad.meanE = coder->vad.minE;
		coder->vad.countUpdate = 0;
	}

	coder->vad.prevEnergy = fullEner;
}
