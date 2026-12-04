#include "../../../../../naac_internal.h"

int32_t __f98CreateMSChannel(NaacMsChannel *ms)
{
	if (ms == NULL)
		return NAAC_ERR_INVALID_PARAM;
	sceClibMemset(ms, 0, sizeof(NaacMsChannel));
	return NAAC_OK;
}

/* Full ISO/IEC 13818-7 Mid/Side stereo coding decision with MLD threshold update */
void __f98AdvanceMSChannel(NaacMsChannel *ms, NaacCodChannel *left, NaacCodChannel *right, const NaacPsyParam *param)
{
	if (ms == NULL || left == NULL || right == NULL || param == NULL)
		return;

	if (left->blockType != right->blockType) {
		ms->msMaskPresent = 0;
		sceClibMemset(ms->msUsed, 0, sizeof(ms->msUsed));
		return;
	}

	const int32_t *offsets = (left->blockType == NAAC_SHORT_WINDOW)
	                         ? param->sfbOffsetShort : param->sfbOffsetLong;
	int32_t maxSfb = (left->maxSfb < right->maxSfb) ? left->maxSfb : right->maxSfb;
	int32_t numGroups = (left->blockType == NAAC_SHORT_WINDOW) ? 8 : 1;
	int32_t usedCount = 0;

	for (int32_t sfb = 0; sfb < maxSfb; sfb++) {
		float leftEnergy = 0.0f;
		float rightEnergy = 0.0f;
		float midEnergy = 0.0f;
		float sideEnergy = 0.0f;

		for (int32_t grp = 0; grp < numGroups; grp++) {
			int32_t base = (left->blockType == NAAC_SHORT_WINDOW) ? (grp * NAAC_SHORT_SAMPLES) : 0;
			int32_t start = base + offsets[sfb];
			int32_t end = base + offsets[sfb + 1];
			for (int32_t k = start; k < end; k++) {
				float valL = left->spectrum[k];
				float valR = right->spectrum[k];
				float mid = 0.5f * (valL + valR);
				float side = 0.5f * (valL - valR);
				leftEnergy += valL * valL;
				rightEnergy += valR * valR;
				midEnergy += mid * mid;
				sideEnergy += side * side;
			}
		}

		float thrL = (left->threshold[sfb] > 1e-4f) ? left->threshold[sfb] : 1e-4f;
		float thrR = (right->threshold[sfb] > 1e-4f) ? right->threshold[sfb] : 1e-4f;
		float minThr = (thrL < thrR) ? thrL : thrR;
		float maxThr = (thrL > thrR) ? thrL : thrR;

		/* Compute perceptual bit-rate proxy for L/R vs M/S coding */
		float lrRatio = (leftEnergy / thrL) * (rightEnergy / thrR);
		float msRatio = (midEnergy / minThr) * (sideEnergy / minThr);

		/* Enable M/S when M/S coding reduces perceptual entropy and avoids binaural unmasking */
		if (msRatio < lrRatio * 0.92f && maxThr < minThr * 4.0f) {
			ms->msUsed[sfb] = 1U;
			usedCount++;
			for (int32_t grp = 0; grp < numGroups; grp++) {
				int32_t base = (left->blockType == NAAC_SHORT_WINDOW) ? (grp * NAAC_SHORT_SAMPLES) : 0;
				int32_t start = base + offsets[sfb];
				int32_t end = base + offsets[sfb + 1];
				for (int32_t k = start; k < end; k++) {
					float valL = left->spectrum[k];
					float valR = right->spectrum[k];
					left->spectrum[k] = 0.5f * (valL + valR);
					right->spectrum[k] = 0.5f * (valL - valR);
				}
			}
			left->threshold[sfb] = minThr;
			right->threshold[sfb] = minThr;
		} else {
			ms->msUsed[sfb] = 0U;
		}
	}

	if (usedCount == 0)
		ms->msMaskPresent = 0;
	else if (usedCount == maxSfb)
		ms->msMaskPresent = 2;
	else
		ms->msMaskPresent = 1;
}
