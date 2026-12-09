#include "g729_internal.h"

void g729CorrXy2(const float *target, const float *filtPitch, const float *filtCode, float *gCoeff)
{
	float codeEnergy = 0.01f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i += 2)
		codeEnergy += filtCode[i + 1] * filtCode[i + 1] + filtCode[i] * filtCode[i];
	gCoeff[2] = codeEnergy;

	float targetCode = 0.01f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		targetCode += target[i] * filtCode[i];
	gCoeff[3] = -2.0f * targetCode;

	float pitchCode = 0.01f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		pitchCode += filtPitch[i] * filtCode[i];
	gCoeff[4] = 2.0f * pitchCode;
}

void g729CorH(const float *impulse, const float *target, float *corrOut)
{
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		float accEven = 0.0f;
		float accOdd = 0.0f;
		int32_t rem = G729_SUBFRAME_LEN - i;
		int32_t limit = rem & ~1;
		int32_t j;

		for (j = 0; j < limit; j += 2) {
			accEven += impulse[j] * target[i + j];
			accOdd += impulse[j + 1] * target[i + j + 1];
		}
		for (; j < rem; j++)
			accEven += impulse[j] * target[i + j];
		corrOut[i] = accEven + accOdd;
	}
}
