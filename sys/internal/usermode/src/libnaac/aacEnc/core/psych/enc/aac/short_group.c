/* short_group.c: short-window grouping of spectra and sfb values (Sony file name unknown, 0x81012d7c..0x81013cb0) */
#include "naac_front.h"

SceInt32 __f98InterleaveShortSpectrum(const float *spectrum, SceInt32 sfbCount, const SceInt32 *sfbWidth,
				      SceInt32 numGroups, const SceInt32 *groupLength, SceInt32 length, float *interleaved)
{
	SceInt32 groupStart[SWITCH_WINDOWS];
	SceInt32 windowLength = length / SWITCH_WINDOWS;
	SceInt32 line = 0;
	int group, sfb, window, k;

	if (numGroups > 0) {
		SceInt32 windows = 0;

		for (group = 0; group < numGroups; group++) {
			groupStart[group] = windowLength * windows;
			windows += groupLength[group];
		}
		for (group = 0; group < numGroups; group++) {
			SceInt32 offset = groupStart[group];

			for (sfb = 0; sfb < sfbCount; sfb++) {
				SceInt32 width = sfbWidth[sfb];
				const float *source = spectrum + offset;

				for (window = 0; window < groupLength[group]; window++) {
					for (k = 0; k < width; k += 4) {
						interleaved[line] = source[k];
						interleaved[line + 1] = source[k + 1];
						interleaved[line + 2] = source[k + 2];
						interleaved[line + 3] = source[k + 3];
						line += 4;
					}
					source += windowLength;
				}
				offset += width;
			}
		}
	}
	for (; line < length; line++)
		interleaved[line] = 0.0f;
	return 0;
}

SceInt32 __f98GroupShortSfbValues(PsyChannel *chan, const CodChannel *cod, const ShortSfbValues *values,
				  const float *spectrum, float *interleaved, float *groupedDistortion,
				  float *groupedEnergy, SceInt32 length)
{
	SwitchControl *control = chan->switchControl;
	const SfbParam *sfb = cod->psyParam[PSY_SHORT].sfbParam;
	SceInt32 numGroups = control->numGroups;
	SceInt32 sfbCount = sfb->count;
	SceInt32 window = 0;
	int group, band, w;

	for (group = 0; group < numGroups; group++) {
		SceInt32 windows = control->groupLength[group];

		for (band = 0; band < sfbCount; band++) {
			groupedDistortion[band] = 0.0f;
			groupedEnergy[band] = 0.0f;
			for (w = 0; w < windows; w++) {
				groupedDistortion[band] += values->distortion[window + w][band];
				groupedEnergy[band] += values->energy[window + w][band];
			}
		}
		window += windows;
		groupedDistortion += sfbCount;
		groupedEnergy += sfbCount;
	}
	__f98InterleaveShortSpectrum(spectrum, sfb->count, sfb->width, numGroups, control->groupLength, length,
				     interleaved);
	return 0;
}

SceInt32 __f98BuildPsyOut(PsyOutChannel *out, const PsyConfig *config, SceInt32 reserved, PsyChannel *chan,
			  const CodChannel *cod, const ShortSfbValues *values, TnsData *tns, const PsySpectrum *spectrum,
			  SceInt32 length)
{
	SceInt32 blockType = spectrum->blockType;
	const SfbParam *sfb;
	SceInt32 offset, count;
	int group, band, w, k;

	out->commonWindow = reserved;
	out->blockType = blockType;
	out->frameLines = config->param[PSY_LONG].sfbParam->lines;
	out->windowShape = chan->shape[blockType][1];
	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		out->numGroups = 1;
		out->groupLength[0] = 1;
		break;
	case BLOCK_SHORT:
		out->numGroups = chan->switchControl->numGroups;
		for (group = 0; group < SWITCH_WINDOWS; group++)
			out->groupLength[group] = chan->switchControl->groupLength[group];
		break;
	}

	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		sfb = cod->psyParam[PSY_LONG].sfbParam;
		count = sfb->count;
		out->sfbCount = count;
		out->sfbPerGroup = count;
		offset = 0;
		for (band = 0; band < count; band++) {
			out->sfbWidth[band] = sfb->width[band];
			out->sfbOffset[band] = offset;
			offset += sfb->width[band];
		}
		out->sfbOffset[count] = offset;
		break;
	case BLOCK_SHORT:
		sfb = cod->psyParam[PSY_SHORT].sfbParam;
		count = sfb->count;
		out->sfbPerGroup = count;
		out->sfbCount = out->numGroups * count;
		offset = 0;
		for (group = 0; group < out->numGroups; group++) {
			for (band = 0; band < count; band++) {
				SceInt32 width = sfb->width[band] * out->groupLength[group];

				out->sfbWidth[group * count + band] = width;
				out->sfbOffset[group * count + band] = offset;
				offset += width;
			}
		}
		out->sfbOffset[out->numGroups * count] = offset;
		break;
	}

	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		for (band = 0; band < out->sfbCount; band++) {
			out->sfbDistortion[band] = values->distortion[0][band];
			out->sfbEnergy[band] = values->energy[0][band];
		}
		memcpy(out->spectrum, spectrum->spectrum, sizeof(out->spectrum));
		break;
	case BLOCK_SHORT: {
		SceInt32 window = 0;
		SceInt32 sfbIndex = 0;

		for (group = 0; group < out->numGroups; group++) {
			for (band = 0; band < out->sfbPerGroup; band++) {
				out->sfbDistortion[sfbIndex + band] = 0.0f;
				out->sfbEnergy[sfbIndex + band] = 0.0f;
				for (w = 0; w < out->groupLength[group]; w++) {
					out->sfbDistortion[sfbIndex + band] += values->distortion[window + w][band];
					out->sfbEnergy[sfbIndex + band] += values->energy[window + w][band];
				}
			}
			sfbIndex += out->sfbPerGroup;
			window += out->groupLength[group];
		}
		__f98InterleaveShortSpectrum(spectrum->spectrum, cod->psyParam[PSY_SHORT].sfbParam->count,
					     cod->psyParam[PSY_SHORT].sfbParam->width, out->numGroups, out->groupLength,
					     length, out->spectrum);
		break;
	}
	}

	for (band = out->sfbPerGroup; band > 0; band--) {
		SceInt32 allZero = 1;

		for (group = 0; group < out->numGroups; group++) {
			SceInt32 index = group * out->sfbPerGroup + band - 1;
			SceInt32 width = out->sfbWidth[index];

			for (k = 0; k < width; k++) {
				if (out->spectrum[out->sfbOffset[index] + k] != 0.0f) {
					allZero = 0;
					break;
				}
			}
		}
		if (!allZero)
			break;
	}
	out->maxSfbPerGroup = band;
	out->prediction = NULL;
	out->tns = tns;
	out->pnsEnergy = NULL;
	return 0;
}
