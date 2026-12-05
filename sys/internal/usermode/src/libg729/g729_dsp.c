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
	coder->vad.meanLsf[0] = 0.0f;
	coder->vad.meanLsf[1] = 0.0f;
	coder->vad.meanLsf[2] = 0.0f;
	for (int32_t i = 0; i < 7; i++)
		coder->vad.meanEnergy[i] = 0.0f;
	coder->vad.minEnergy = 1e38f;
	coder->vad.minEnergyNext = 0.0f;
	coder->vad.minEnergyPrev = 0.0f;
	coder->vad.energyFloor = 0.0f;
	coder->vad.meanFullEnergy = 0.0f;
	coder->vad.meanLowEnergy = 0.0f;
	coder->vad.frameCounter = 0;
	coder->vad.hangoverCount = 0;
	coder->vad.prevVadDecision = 1;
	coder->vad.speechFlag = 0;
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
