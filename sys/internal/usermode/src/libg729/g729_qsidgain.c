#include "g729_internal.h"

void g729QuaSidGain(const float *energy, int32_t nbEner, float *enerq, int32_t *idx)
{
	float avgEner;

	if (nbEner == 0) {
		avgEner = energy[0] * g_g729SidFact[0];
	} else if (nbEner > 0) {
		float sum = energy[0];
		for (int32_t i = 1; i < nbEner; i++)
			sum += energy[i];
		avgEner = sum * g_g729SidFact[nbEner];
	} else {
		avgEner = 0.0f;
	}

	float quantized;
	int32_t qIdx;

	if (avgEner <= 0.15884893f) {
		quantized = -12.0f;
		qIdx = 0;
	} else {
		float enerDb = 10.0f * g729Log10f(avgEner);

		if (enerDb <= -8.0f) {
			quantized = -12.0f;
			qIdx = 0;
		} else if (enerDb >= 65.0f) {
			quantized = 66.0f;
			qIdx = 31;
		} else if (enerDb <= 14.0f) {
			qIdx = (int32_t)((enerDb + 10.0f) * 0.25f);
			if (qIdx <= 0) {
				qIdx = 1;
				quantized = -4.0f;
			} else {
				quantized = (float)qIdx * 4.0f - 8.0f;
			}
		} else {
			qIdx = (int32_t)((enerDb - 3.0f) * 0.5f);
			if (qIdx <= 5) {
				qIdx = 6;
				quantized = 16.0f;
			} else {
				quantized = (float)qIdx * 2.0f + 4.0f;
			}
		}
	}
	*enerq = quantized;
	*idx = qIdx;
}
