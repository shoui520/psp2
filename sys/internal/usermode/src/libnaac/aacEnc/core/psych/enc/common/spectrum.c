/* spectrum.c: spectrum clearing and per-sfb energies (Sony file name unknown, between fifo_buf and psyparam) */
#include "naac_front.h"

void __f98ClearSpectrum(float *spectrum, SceInt32 firstLine, SceInt32 lastLine)
{
	int line;

	for (line = firstLine; line < lastLine; line++)
		spectrum[line] = 0.0f;
}

void __f98CalcSfbEnergy(const float *spectrum, SceInt32 sfbCount, const SceInt32 *sfbWidth, float *sfbEnergy)
{
	int sfb, k, line = 0;

	for (sfb = 0; sfb < sfbCount; sfb++) {
		SceInt32 width = sfbWidth[sfb];
		float energy = 0.0f;

		for (k = 0; k < width; k += 4) {
			energy += spectrum[line] * spectrum[line];
			energy += spectrum[line + 1] * spectrum[line + 1];
			energy += spectrum[line + 2] * spectrum[line + 2];
			energy += spectrum[line + 3] * spectrum[line + 3];
			line += 4;
		}
		sfbEnergy[sfb] = energy;
	}
}
