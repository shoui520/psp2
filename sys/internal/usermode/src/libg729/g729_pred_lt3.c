#include "g729_internal.h"

void g729PredLt3(float *exc, int32_t pitchLag, int32_t pitchFrac, int32_t subfrLen)
{
	const float *srcBase = &exc[-pitchLag];
	int32_t fracIdx = -pitchFrac;

	if (fracIdx < 0) {
		fracIdx += 3;
		srcBase--;
	}

	for (int32_t j = 0; j < subfrLen; j++) {
		const float *xFwd = &srcBase[j];
		const float *xBwd = &srcBase[j + 1];
		const float *cFwd = &g_g729Inter3L[fracIdx];
		const float *cBwd = &g_g729Inter3L[3 - fracIdx];
		float accFwd = 0.0f;
		float accBwd = 0.0f;

		for (int32_t k = 0; k < 10; k++) {
			accFwd += xFwd[-k] * cFwd[3 * k];
			accBwd += xBwd[k] * cBwd[3 * k];
		}
		exc[j] = accFwd + accBwd;
	}
}
