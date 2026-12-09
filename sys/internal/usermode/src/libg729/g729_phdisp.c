#include "g729_internal.h"

G729_VFP void g729UpdateBfiGain(G729TamingState *state, float pitchGain, float codeGain)
{
	for (int32_t i = 5; i > 0; i--)
		state->pastPitchGain[i] = state->pastPitchGain[i - 1];
	state->pastPitchGain[0] = pitchGain;
	state->bfiMode = 2;
	state->pastCodeGain = codeGain;
	state->onsetFlag = 0;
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
