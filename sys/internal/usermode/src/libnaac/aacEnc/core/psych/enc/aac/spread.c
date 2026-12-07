#include "naac_front.h"

SceInt32 FreqToBandWithRounding(float freq, float sampleRate, SceInt32 numBands, const SceInt32 *bandOffset)
{
	SceInt32 line = (SceInt32)((freq / sampleRate + freq / sampleRate) * (float)bandOffset[numBands] + 0.5f);
	SceInt32 band;

	if (line >= bandOffset[numBands])
		return numBands;
	for (band = 0; band < numBands; band++) {
		if (bandOffset[band + 1] > line)
			break;
	}
	if (line - bandOffset[band] > bandOffset[band + 1] - line)
		band++;
	return band;
}

void __f98InitSpreadInfo(SpreadInfo *info, const PsyParam *param, const CbParam *cb)
{
	int i;

	info->minSfbCount = param->tuning.minSfbCount;
	info->sfbCount = param->sfbParam->count;
	info->sfbWidth = param->sfbParam->width;
	info->sfbOffset = param->sfbParam->offset;
	info->lines = param->lines;
	info->numCb = cb->numCb;
	info->mergeSfb = cb->mergeSfb;
	info->cbWidth = cb->width;
	info->lineScale = (float)param->lines / (float)param->sfbParam->lines;
	for (i = 0; i < info->numCb; i++)
		info->cbOffset[i] = cb->offset[i];
	info->cbOffset[info->numCb] = info->cbOffset[info->numCb - 1] + cb->width[info->numCb - 1];
}

/* line position offset of the scale factor band edges, 0.5 unless the encoder runs without delay */
static float sfbLineOffset = 0.5f;

void __f98SetSfbLineOffset(float offset)
{
	sfbLineOffset = offset;
}

static inline void mapCbToSfb(const SpreadInfo *spread, const float *threshold, float *sfbThreshold)
{
	SceInt32 numCb = spread->numCb;
	SceInt32 lines = spread->lines;
	SceInt32 sfbCount = spread->sfbCount;
	SceInt32 minSfbCount = spread->minSfbCount;
	SceInt32 mergeSfb = spread->mergeSfb;
	const SceInt32 *sfbOffset = spread->sfbOffset;
	const SceInt32 *sfbWidth = spread->sfbWidth;
	const SceInt32 *cbOffset = spread->cbOffset;
	const SceInt32 *cbWidth = spread->cbWidth;
	float lineOffset = sfbLineOffset;
	int sfb, cb = 0;

	for (sfb = 0; sfb < minSfbCount; sfb++) {
		float start = lineOffset + spread->lineScale * (float)sfbOffset[sfb];
		float end = lineOffset + spread->lineScale * ((float)sfbOffset[sfb] + (float)sfbWidth[sfb]);
		float minimum = 1.0e30f;
		SceInt32 first, last, width;

		if (numCb > 0) {
			cb = 0;
			while (start > (float)cbOffset[cb + 1])
				if (++cb == numCb)
					break;
			if (cb < numCb && end > (float)cbOffset[cb]) {
				do {
					float ratio = threshold[cb] / (float)cbWidth[cb];

					if (ratio <= minimum)
						minimum = ratio;
					cb++;
				} while (cb < numCb && end > (float)cbOffset[cb]);
			}
		}
		first = (SceInt32)floorf(start);
		last = (SceInt32)ceilf(end);
		if (last > lines)
			width = lines - first;
		else
			width = last - first;
		sfbThreshold[sfb] = minimum * (float)width;
	}

	cb = 0;
	while ((float)cbOffset[cb + 1] < lineOffset + spread->lineScale * (float)sfbOffset[minSfbCount]) {
		cb++;
		if (cb >= numCb)
			break;
	}

	for (sfb = minSfbCount; sfb < mergeSfb; sfb++) {
		float end = lineOffset + spread->lineScale * ((float)sfbOffset[sfb] + (float)sfbWidth[sfb]);
		float sum = 0.0f;

		if (cb < numCb && end > (float)cbOffset[cb]) {
			do {
				sum += threshold[cb];
				cb++;
			} while (cb < numCb && end > (float)cbOffset[cb]);
		}
		sfbThreshold[sfb] = sum;
	}

	for (; sfb < sfbCount; sfb++) {
		float offset = (float)sfbOffset[sfb];
		float start = lineOffset + spread->lineScale * offset;
		float end = lineOffset + spread->lineScale * (offset + (float)sfbWidth[sfb]);
		float sum = 0.0f;

		for (;;) {
			float low = (float)cbOffset[cb];
			float high = (float)(cbOffset[cb] + cbWidth[cb]);

			if (start > low)
				low = start;
			if (end < high)
				high = end;
			sum += (high - low) / (float)cbWidth[cb] * threshold[cb];
			if (end <= (float)cbOffset[cb + 1])
				break;
			if (++cb >= numCb)
				break;
		}
		sfbThreshold[sfb] = sum;
	}
}

void __f98CalcSfbThreshold(const SpreadInfo *spread, const float *threshold, const float *energy, float *sfbThreshold)
{
	mapCbToSfb(spread, threshold, sfbThreshold);
}

void __f98MapCbToSfb(const SpreadInfo *spread, const float *values, float *sfbValues)
{
	mapCbToSfb(spread, values, sfbValues);
}
