#include "g729_internal.h"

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
	float *excErr = state->excErr;
	float worst = -1.0f;
	int32_t startOffset = pitchLag - G729_SUBFRAME_LEN;

	if (startOffset < 0) {
		float tmp = 1.0f + gainPitch * excErr[0];
		if (worst < tmp)
			worst = tmp;
		tmp = 1.0f + gainPitch * tmp;
		if (worst < tmp)
			worst = tmp;
	} else {
		int32_t zoneStart = (int32_t)((float)startOffset * 0.025f);
		int32_t zoneEnd = (int32_t)((float)(pitchLag - 1) * 0.025f);
		for (int32_t i = zoneStart; i <= zoneEnd; i++) {
			float tmp = 1.0f + gainPitch * excErr[i];
			if (worst < tmp)
				worst = tmp;
		}
	}

	for (int32_t i = 3; i >= 1; i--)
		excErr[i] = excErr[i - 1];
	excErr[0] = worst;
}
