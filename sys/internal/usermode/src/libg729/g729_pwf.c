#include "g729_internal.h"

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
