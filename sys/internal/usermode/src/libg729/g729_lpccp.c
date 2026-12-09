#include "g729_internal.h"

G729_VFP float g729EnerDb(const float *synth, int32_t lWindow)
{
	float energy0 = 0.0f, energy1 = 0.0f, energy2 = 0.0f, energy3 = 0.0f;
	const float *x = synth;
	for (int32_t i = 0; i < lWindow; i += 4) {
		energy0 += x[0] * x[0];
		energy1 += x[1] * x[1];
		energy2 += x[2] * x[2];
		energy3 += x[3] * x[3];
		x += 4;
	}
	float energy = energy0 + (energy1 + (energy2 + energy3));

	float log2Energy = g729Log10f(energy) / g729Log10f(2.0f);
	if (!(log2Energy >= 4.0f))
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

void g729LagWindowBwd(float *corr)
{
	for (int32_t i = 1; i <= G729_LPC_ORDER_BWD; i++)
		corr[i] *= g_g729LagWindowBwd[i - 1];
	if (corr[0] < 1.0f)
		corr[0] = 1.0f;
}
