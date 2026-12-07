/* M/S band decision by perceptual entropy (0x8100ce44; Sony file not named by any string) */
#include "naac_front.h"

/* 1 / (2 ln 2): turns ln(energy / distortion) into half a bit per line */
#define PE_LOG_SCALE	0.7213475f

void __f98DecideMSStereo(PsyOutChannel *left, PsyOutChannel *right, const float *midSpectrum,
			 const float *midDistortion, const float *midEnergy, const float *sideSpectrum,
			 const float *sideDistortion, const float *sideEnergy)
{
	float pe[2][PSY_OUT_MAX_SFB];
	float gain = 0.0f;
	float loss = 0.0f;
	float limit;
	int group, sfb, line;

	for (group = 0; group < left->numGroups; group++) {
		for (sfb = 0; sfb < left->maxSfbPerGroup; sfb++) {
			const int index = group * left->sfbPerGroup + sfb;
			const SceInt32 width = left->sfbWidth[index];
			float ratio, saving;

			ratio = midEnergy[index] / midDistortion[index];
			if (ratio > 1.0f)
				pe[0][index] = width * PE_LOG_SCALE * naacLogf(NAAC_LOG_E, ratio);
			else
				pe[0][index] = 0.0f;
			ratio = sideEnergy[index] / sideDistortion[index];
			if (ratio > 1.0f)
				pe[1][index] = width * PE_LOG_SCALE * naacLogf(NAAC_LOG_E, ratio);
			else
				pe[1][index] = 0.0f;
			saving = right->sfbPe[index] + left->sfbPe[index] - pe[0][index] - pe[1][index];
			if (saving < 0.0f) {
				loss -= saving;
				left->msUsed[index] = 0;
			} else {
				gain += saving;
				left->msUsed[index] = 1;
			}
		}
	}

	limit = left->maxSfbPerGroup * left->numGroups * 0.75f;
	if (loss < limit) {
		for (group = 0; group < left->numGroups; group++)
			for (sfb = 0; sfb < left->maxSfbPerGroup; sfb++)
				left->msUsed[group * left->sfbPerGroup + sfb] = 1;
	} else if (gain != 0.0f && gain < limit) {
		for (group = 0; group < left->numGroups; group++)
			for (sfb = 0; sfb < left->maxSfbPerGroup; sfb++)
				left->msUsed[group * left->sfbPerGroup + sfb] = 0;
	}

	for (group = 0; group < left->numGroups; group++) {
		for (sfb = 0; sfb < left->maxSfbPerGroup; sfb++) {
			const int index = group * left->sfbPerGroup + sfb;
			const SceInt32 width = left->sfbWidth[index];
			const SceInt32 offset = left->sfbOffset[index];

			if (!left->msUsed[index])
				continue;
			left->sfbDistortion[index] = midDistortion[index];
			right->sfbDistortion[index] = sideDistortion[index];
			left->sfbEnergy[index] = midEnergy[index];
			right->sfbEnergy[index] = sideEnergy[index];
			left->sfbPe[index] = pe[0][index];
			right->sfbPe[index] = pe[1][index];
			for (line = 0; line < width; line++) {
				left->spectrum[offset + line] = midSpectrum[offset + line];
				right->spectrum[offset + line] = sideSpectrum[offset + line];
			}
		}
	}
}
