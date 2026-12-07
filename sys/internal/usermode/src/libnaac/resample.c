/*
 * The band-limiting resampler in front of the encoder: a windowed sinc filter read from a table of {value, delta}
 * pairs, over a buffer that is refilled from the caller's input blocks. The encoder always initialises it as a
 * bypass, which copies the input through.
 */
#include "naac_front.h"

void *memmove(void *dst, const void *src, SceSize size);


#define NAAC_RESAMPLER_BLOCK_DONE	1	/* the output block is full */
#define NAAC_RESAMPLER_NEED_INPUT	2	/* the input block is used up */

#define NAAC_RESAMPLER_MAX_CHANNELS	10
#define NAAC_FILTER_PHASE_SCALE		262144.0	/* table position in 9.9 fixed point: entry = position >> 9 */
#define NAAC_FILTER_ENTRY_SHIFT		9

static inline double filterTap(const NaacFilterTap *filter, SceUInt32 position, double phase)
{
	const NaacFilterTap *entry = &filter[position >> NAAC_FILTER_ENTRY_SHIFT];

	return entry->value + entry->delta * phase;
}

/* one output frame per step of 1 / ratio input frames: the left wing runs back from the current frame, the right
 * wing forward from the next one; mono and stereo have their own loops */
SceInt32 naacResamplerFilter(NaacResampler *resampler, const float *in, float *out, SceInt32 numChannels,
			     SceUInt32 inCount, SceUInt32 outCount, SceInt32 *inUsed, SceUInt32 *outMade, double ratio)
{
	double acc[NAAC_RESAMPLER_MAX_CHANNELS];
	const float *center;
	const float *x;
	float *y;
	const NaacFilterTap *filter;
	double timeStep;
	double time;
	double step;
	double phase;
	double tap;
	SceUInt32 position;
	SceInt32 tableStep;
	SceInt32 taps;
	SceInt32 i;
	SceInt32 ch;

	if (!(ratio > 0.0))
		return 4;
	center = in + numChannels * resampler->windowCenter;
	*outMade = 0;
	timeStep = 1.0 / ratio;
	*inUsed = 0;
	if (numChannels == 1) {
		double sum;

		while (*inUsed + resampler->windowLength <= inCount && *outMade < outCount) {
			time = resampler->time;
			step = resampler->step;
			tableStep = resampler->tableStep;
			filter = resampler->filter;
			x = center + *inUsed;
			y = out + *outMade;

			taps = (int)(resampler->halfWidth - time);
			phase = step * time;
			position = (SceUInt32)(phase * NAAC_FILTER_PHASE_SCALE);
			if (taps & 1) {
				taps--;
				tap = filterTap(filter, position, phase);
				position += tableStep;
				phase += step;
				sum = tap * x[0];
				x--;
			} else {
				sum = 0.0;
			}
			for (i = 0; i < taps; i += 2) {
				sum += filterTap(filter, position, phase) * x[0];
				position += tableStep;
				phase += step;
				sum += filterTap(filter, position, phase) * x[-1];
				position += tableStep;
				phase += step;
				x -= 2;
			}

			x = center + *inUsed + 1;
			taps = (int)(time + resampler->halfWidth) - 1;
			phase = step * (1.0 - time);
			position = (SceUInt32)(phase * NAAC_FILTER_PHASE_SCALE);
			if (taps & 1) {
				taps--;
				tap = filterTap(filter, position, phase);
				position += tableStep;
				phase += step;
				sum += tap * x[0];
				x++;
			}
			for (i = 0; i < taps; i += 2) {
				sum += filterTap(filter, position, phase) * x[0];
				position += tableStep;
				phase += step;
				sum += filterTap(filter, position, phase) * x[1];
				position += tableStep;
				phase += step;
				x += 2;
			}

			y[0] = sum;
			*outMade += 1;
			resampler->time += timeStep;
			if (resampler->time >= 1.0) {
				*inUsed += (int)resampler->time;
				resampler->time -= (int)resampler->time;
			}
		}
	} else if (numChannels == 2) {
		double left;
		double right;

		while (*inUsed + 2 * resampler->windowLength <= inCount && *outMade < outCount) {
			time = resampler->time;
			step = resampler->step;
			tableStep = resampler->tableStep;
			filter = resampler->filter;
			x = center + *inUsed;
			y = out + *outMade;

			left = 0.0;
			right = 0.0;
			taps = (int)(resampler->halfWidth - time);
			phase = step * time;
			position = (SceUInt32)(phase * NAAC_FILTER_PHASE_SCALE);
			for (i = 0; i < taps; i++) {
				tap = filterTap(filter, position, phase);
				left += tap * x[0];
				right += tap * x[1];
				position += tableStep;
				phase += step;
				x -= 2;
			}

			x = center + *inUsed + 2;
			taps = (int)(time + resampler->halfWidth) - 1;
			phase = step * (1.0 - time);
			position = (SceUInt32)(phase * NAAC_FILTER_PHASE_SCALE);
			for (i = 0; i < taps; i++) {
				tap = filterTap(filter, position, phase);
				left += tap * x[0];
				right += tap * x[1];
				position += tableStep;
				phase += step;
				x += 2;
			}

			y[0] = left;
			y[1] = right;
			*outMade += 2;
			resampler->time += timeStep;
			if (resampler->time >= 1.0) {
				*inUsed += 2 * (int)resampler->time;
				resampler->time -= (int)resampler->time;
			}
		}
	} else {
		while (*inUsed + resampler->windowLength * numChannels <= inCount && *outMade < outCount) {
			step = resampler->step;
			filter = resampler->filter;
			x = center + *inUsed;
			y = out + *outMade;
			tableStep = resampler->tableStep;
			for (ch = 0; ch < numChannels; ch++)
				acc[ch] = 0.0;

			time = resampler->time;
			taps = (int)(resampler->halfWidth - time);
			phase = step * time;
			position = (SceUInt32)(phase * NAAC_FILTER_PHASE_SCALE);
			for (i = 0; i < taps; i++) {
				tap = filterTap(filter, position, phase);
				for (ch = 0; ch < numChannels; ch++)
					acc[ch] += tap * x[ch];
				position += tableStep;
				phase += step;
				x -= numChannels;
			}

			x = center + *inUsed + numChannels;
			taps = (int)(time + resampler->halfWidth) - 1;
			phase = step * (1.0 - time);
			position = (SceUInt32)(phase * NAAC_FILTER_PHASE_SCALE);
			for (i = 0; i < taps; i++) {
				tap = filterTap(filter, position, phase);
				for (ch = 0; ch < numChannels; ch++)
					acc[ch] += tap * x[ch];
				position += tableStep;
				phase += step;
				x += numChannels;
			}

			for (ch = 0; ch < numChannels; ch++)
				y[ch] = acc[ch];
			*outMade += numChannels;
			resampler->time += timeStep;
			if (resampler->time >= 1.0) {
				*inUsed += numChannels * (int)resampler->time;
				resampler->time -= (int)resampler->time;
			}
		}
	}
	return 0;
}

void naacResamplerReset(NaacResampler *resampler)
{
	if (resampler == NULL || resampler->self != resampler)
		return;
	resampler->self = NULL;
	resampler->buffer = NULL;
	if (resampler->bypass == 0)
		resampler->filter = NULL;
}

SceInt32 naacResamplerInit(NaacResampler *resampler, SceInt32 numChannels, double ratio, double cutoff,
			   double phase, double beta, SceInt32 order, SceInt32 mode)
{
	if (resampler == NULL)
		return 5;
	memset(resampler, 0, sizeof(*resampler));
	resampler->numChannels = numChannels;
	resampler->ratio = ratio;
	resampler->inputPos = 0;
	resampler->buffer = NULL;
	resampler->readPos = 0;
	resampler->outPos = 0;
	resampler->bypass = 1;
	resampler->self = resampler;
	return 0;
}

/* Kaiser's beta for a stop band attenuation in dB */
float naacKaiserBeta(float attenuation)
{
	return -0.0001f * attenuation * attenuation + 0.126f * attenuation - 1.5297f;
}

/* the filter order for a transition band and beta */
SceInt32 naacKaiserOrder(float transition, float beta)
{
	float spread = powf(beta, 0.83f);
	float growth = expf((transition - 0.87f) * 14.5f);

	return (SceUInt32)(2.0f * (beta + 2.0f + spread * (growth - 1.0f)));
}

SceInt32 naacResamplerProcess(NaacResampler *resampler, const float *in, SceUInt32 inCount, float *out,
			      SceUInt32 outCount)
{
	SceUInt32 buffered, readPos, need, inPos, size, i;
	SceInt32 numChannels, left, room, used;
	SceUInt32 made;
	float *buffer;

	if (resampler->bypass) {
		left = inCount - resampler->readPos;
		if (left == 0) {
			resampler->readPos = left;
			return NAAC_RESAMPLER_NEED_INPUT;
		}
		room = outCount - resampler->outPos;
		if (left >= room) {
			memmove(out + resampler->outPos, in + resampler->readPos, room * sizeof(float));
			resampler->outPos = 0;
			resampler->readPos += room;
			return NAAC_RESAMPLER_BLOCK_DONE;
		}
		memmove(out + resampler->outPos, in + resampler->readPos, left * sizeof(float));
		resampler->readPos = 0;
		resampler->outPos += left;
		return NAAC_RESAMPLER_NEED_INPUT;
	}

	buffered = resampler->bufferedCount;
	readPos = resampler->readPos;
	numChannels = resampler->numChannels;
	need = resampler->windowLength * numChannels;
	for (;;) {
		while (buffered - readPos < need) {
			inPos = resampler->inputPos;
			if (inPos == inCount && (inCount != 0 || resampler->flushed))
				goto drained;
			buffer = resampler->buffer;
			if (readPos != 0) {
				for (i = 0; readPos + i < buffered; i++)
					buffer[i] = buffer[readPos + i];
				resampler->readPos = 0;
				buffered -= readPos;
				resampler->bufferedCount = buffered;
			}
			size = resampler->bufferSize;
			if (inCount != 0) {
				for (i = 0; buffered + i < size && inPos + i < inCount; i++)
					buffer[buffered + i] = in[inPos + i];
				resampler->inputPos = inPos + i;
				buffered += i;
				readPos = 0;
			} else {
				resampler->flushed = 1;
				for (; buffered < size; buffered++)
					buffer[buffered] = 0.0f;
				readPos = resampler->readPos;
			}
			resampler->bufferedCount = buffered;
		}
		naacResamplerFilter(resampler, resampler->buffer + readPos, out + resampler->outPos, numChannels,
				    buffered - readPos, outCount - resampler->outPos, &used, &made, resampler->ratio);
		resampler->outPos += made;
		readPos = resampler->readPos + used;
		resampler->readPos = readPos;
		if (outCount == resampler->outPos) {
			resampler->outPos = 0;
			return NAAC_RESAMPLER_BLOCK_DONE;
		}
		buffered = resampler->bufferedCount;
		numChannels = resampler->numChannels;
		need = resampler->windowLength * numChannels;
	}

drained:
	if (resampler->flushed) {
		for (i = resampler->outPos; i < outCount; i++)
			out[i] = 0.0f;
	}
	resampler->inputPos = 0;
	return NAAC_RESAMPLER_NEED_INPUT;
}
