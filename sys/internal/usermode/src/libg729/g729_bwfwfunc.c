#include "g729_internal.h"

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
