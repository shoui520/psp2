/* loopmain.c: the quantization and bit allocation loop */
#include <limits.h>
#include "naac_front.h"

_Static_assert(sizeof(SectionCost) == 7952, "SectionCost");
_Static_assert(sizeof(LoopKernel) == 8000, "LoopKernel");
_Static_assert(sizeof(QuantChannel) == 26640, "QuantChannel");
_Static_assert(offsetof(NaacWork, loopKernel) == 58924, "loopKernel");
_Static_assert(offsetof(NaacWork, quantChannel) == 66924, "quantChannel");

#define LOOP_ELEMENT_CHANNELS	2
#define LOOP_GAIN_HISTORY	255
#define LOOP_GAIN_MAX		155
#define LOOP_GAIN_MIN		(-100)
#define LOOP_SCALEFACTOR_RANGE	100
#define LOOP_BITS_FILL		0.93f

/* restore every channel of the element to its best attempt once the gain cannot rise any further */
static void restoreElement(LoopKernel *kernel, const ElementMap *map, SceInt32 first)
{
	QuantChannel *chan;
	int i;

	for (i = 0; i < map->quantGroupSize[first]; i++) {
		chan = kernel->channel[map->quantGroupChannel[first + i]];
		memcpy(&chan->current, &chan->best, sizeof(chan->current));
		chan->current.convergedBits = __f98CountChannelBits(&kernel->sectionCost, chan, 1);
		chan->current.converged = 1;
	}
}

SceInt32 __f98RunInnerLoop(LoopKernel *kernel, const ElementMap *map, const SceInt32 *targetBits)
{
	SceInt32 startGain[LOOP_ELEMENT_CHANNELS];
	SceInt32 repeated[LOOP_ELEMENT_CHANNELS];
	SceInt32 numTried[LOOP_ELEMENT_CHANNELS];
	SceInt32 tried[LOOP_ELEMENT_CHANNELS][LOOP_GAIN_HISTORY];
	QuantChannel *chan;
	SceInt32 count, target, bits, lines, step, lastStep, gain, allRepeated, restored;
	int ch, i, k, sfb;

	for (ch = 0; ch < kernel->numChannels; ch += map->quantGroupSize[ch]) {
		if (map->quantGroupSize[ch] <= 0)
			continue;
		target = 0;
		bits = 0;
		lines = 0;
		for (i = 0; i < map->quantGroupSize[ch]; i++) {
			target += targetBits[map->quantGroupChannel[ch + i]];
			chan = kernel->channel[map->quantGroupChannel[ch + i]];
			chan->numGainSteps = 1;
			chan->numInnerLoops++;
			bits += __f98CountChannelBits(&kernel->sectionCost, chan, 0);
			lines += chan->bandwidthLines;
		}
		if (bits <= target)
			continue;
		count = map->quantGroupSize[ch];
		for (i = 0; i < count; i++)
			startGain[i] = kernel->channel[map->quantGroupChannel[ch + i]]->current.globalGain;
		lastStep = 0;
		repeated[0] = 0;
		repeated[1] = 0;
		numTried[0] = 0;
		numTried[1] = 0;
		restored = 0;
		for (step = __f98CalcGainStep(bits, target, lines); step != 0;
		     step = __f98CalcGainStep(bits, target, lines)) {
			/* never fall below the gain the element started from */
			for (i = 0; i < map->quantGroupSize[ch]; i++) {
				gain = kernel->channel[map->quantGroupChannel[ch + i]]->current.globalGain;
				if (gain + step < startGain[i])
					step = NAAC_MAX(startGain[i] - gain, step);
			}
			/* damp oscillation around the target */
			if (step > 0 && lastStep < 0) {
				if (step >= -lastStep)
					step = -lastStep - 1;
				if (step == 0)
					step = 1;
			}
			if (step < 0 && lastStep > 0 && step <= -lastStep) {
				step = 1 - lastStep;
				if (step == 0)
					break;
			}
			if (bits <= target && bits > target * LOOP_BITS_FILL)
				break;
			allRepeated = 1;
			for (i = 0; i < map->quantGroupSize[ch]; i++)
				allRepeated = allRepeated && repeated[i];
			if (allRepeated && step < 0)
				break;

			bits = 0;
			for (i = 0; i < map->quantGroupSize[ch]; i++) {
				chan = kernel->channel[map->quantGroupChannel[ch + i]];
				gain = chan->current.globalGain + step;
				if (gain > LOOP_GAIN_MAX) {
					if (chan->current.globalGain == LOOP_GAIN_MAX) {
						restoreElement(kernel, map, ch);
						restored = 1;
						break;
					}
					gain = LOOP_GAIN_MAX;
				} else if (gain < LOOP_GAIN_MIN) {
					gain = LOOP_GAIN_MIN;
				}
				chan->current.globalGain = gain;
				chan->numGainSteps++;
				for (sfb = 0; sfb < chan->numSfb; sfb++) {
					if (gain - chan->current.scalefactor[sfb] < -LOOP_SCALEFACTOR_RANGE)
						chan->current.scalefactor[sfb] = gain + LOOP_SCALEFACTOR_RANGE;
				}
				for (k = 0; k < numTried[i]; k++) {
					if (tried[i][k] == gain)
						repeated[i] = 1;
				}
				bits += __f98CountChannelBits(&kernel->sectionCost, chan, 0);
				tried[i][numTried[i]] = chan->current.globalGain;
				numTried[i]++;
			}
			if (restored)
				break;
			lastStep = step;
		}
	}
	return 1;
}

SceInt32 __f98CreateLoopKernel(void *encoder, LoopKernel **result, const PsyConfig *config,
			       const struct NaacChannelMapping *mapping, NaacWork *memory, SceInt32 mode)
{
	LoopKernel *kernel;
	SceInt32 channels, first, last;
	int ch;

	*result = NULL;
	if (config == NULL)
		return __f98ReportError("../../aacEnc/core/quant/enc/aac/mp2aac/loopmain.c", 77, "__f98CreateLoopKernel",
					"invalid procedure parameters");
	channels = mapping->channelConfig;
	if (channels > LOOP_MAX_CHANNELS)
		return __f98ReportError("../../aacEnc/core/quant/enc/aac/mp2aac/loopmain.c", 80, "__f98CreateLoopKernel",
					"number of channels too large");
	kernel = &memory->loopKernel;
	if (kernel == NULL)
		return __f98ReportError("../../aacEnc/core/quant/enc/aac/mp2aac/loopmain.c", 91, "__f98CreateLoopKernel",
					"out of memory");
	kernel->numChannels = channels;
	kernel->mode = mode;
	kernel->numOuterLoops = 4;
	if (channels > 0) {
		first = config->rateClass;
		last = config->param[0].bandwidthLine;
		QuantChannel **slot = kernel->channel;

		for (ch = 0; ch < channels; ch++) {
			QuantChannel *chan = memory->quantChannel + ch;

			*slot++ = chan;
			chan->rateClass = first;
			chan->bandwidthLines = last;
		}
	}
	__f98InitSectionBits(&kernel->sectionCost);
	__f98InitQuantTables();
	*result = kernel;
	return 0;
}

_Static_assert(sizeof(QuantState) == 4524, "QuantState");
_Static_assert(sizeof(SfbLayout) == 976, "SfbLayout");
_Static_assert(offsetof(QuantChannel, current) == 17456, "current");
_Static_assert(offsetof(QuantChannel, usedBits) == 26504, "usedBits");

#define LOOP_GAIN_SPREAD	20
#define LOOP_GAIN_FLOOR		65


SceInt32 __f98AdvanceLoopKernel(LoopKernel *kernel, struct PsyOutChannel *const *psyOut, const ElementMap *map,
				const SceInt32 *targetBits)
{
	const QuantNoise *currentNoise[LOOP_MAX_CHANNELS];
	const QuantNoise *bestNoise[LOOP_MAX_CHANNELS];
	QuantChannel *chan;
	SceInt32 count, maxGain, spread, changed;
	int ch, i, outer;

	if (kernel == NULL)
		return __f98ReportError("../../aacEnc/core/quant/enc/aac/mp2aac/loopmain.c", 901, "__f98AdvanceLoopKernel",
					"invalid procedure parameters");
	for (ch = 0; ch < kernel->numChannels; ch++) {
		memset(kernel->channel[ch]->sign, 0, sizeof(kernel->channel[ch]->sign));
		__f98InitQuantChannel(kernel->channel[ch], *psyOut++, kernel->mode);
		memset(kernel->channel[ch]->quantized, 0, sizeof(kernel->channel[ch]->quantized));
		kernel->channel[ch]->current.converged = 0;
		kernel->channel[ch]->current.convergedBits = 0;
	}

	/* channels of one element start from a common global gain */
	for (ch = 0; ch < kernel->numChannels; ch += count) {
		count = map->quantGroupSize[ch];
		if (count <= 0)
			continue;
		maxGain = INT_MIN;
		for (i = 0; i < count; i++) {
			if (maxGain < kernel->channel[map->quantGroupChannel[ch + i]]->current.globalGain)
				maxGain = kernel->channel[map->quantGroupChannel[ch + i]]->current.globalGain;
		}
		for (i = 0; i < count; i++) {
			chan = kernel->channel[map->quantGroupChannel[ch + i]];
			spread = maxGain - chan->current.globalGain;
			if (spread > LOOP_GAIN_SPREAD && maxGain > LOOP_GAIN_FLOOR)
				spread -= LOOP_GAIN_SPREAD;
			else
				spread = 0;
			chan->current.globalGain = maxGain - spread;
		}
	}

	for (outer = 0; outer < kernel->numOuterLoops; outer++) {
		if (!__f98RunInnerLoop(kernel, map, targetBits)) {
			if (outer == 0)
				return __f98ReportError("../../aacEnc/core/quant/enc/aac/mp2aac/loopmain.c", 961,
							"__f98AdvanceLoopKernel",
							"inner loop failure before first outer loop");
			break;
		}
		for (ch = 0; ch < kernel->numChannels; ch++)
			__f98EvaluateQuantChannel(kernel->channel[ch]);
		if (outer == 0) {
			for (ch = 0; ch < kernel->numChannels; ch++) {
				chan = kernel->channel[ch];
				memcpy(&chan->best, &chan->current, sizeof(chan->best));
			}
		} else {
			/* keep the attempt whose worst band of the element is quieter */
			for (ch = 0; ch < kernel->numChannels; ch += map->quantGroupSize[ch]) {
				count = map->quantGroupSize[ch];
				for (i = 0; i < count; i++) {
					chan = kernel->channel[map->quantGroupChannel[ch + i]];
					currentNoise[i] = &chan->current.noise;
					bestNoise[i] = &chan->best.noise;
				}
				if (__f98GetMaxNoise(i, currentNoise) < __f98GetMaxNoise(i, bestNoise)) {
					for (i = 0; i < map->quantGroupSize[ch]; i++) {
						chan = kernel->channel[map->quantGroupChannel[ch + i]];
						memcpy(&chan->best, &chan->current, sizeof(chan->best));
					}
				}
			}
		}
		if (outer < kernel->numOuterLoops - 1) {
			changed = 0;
			for (ch = 0; ch < kernel->numChannels; ch += map->quantGroupSize[ch]) {
				for (i = 0; i < map->quantGroupSize[ch]; i++) {
					chan = kernel->channel[map->quantGroupChannel[ch + i]];
					if (chan->current.converged != 1 && chan->current.noise.numDistortedSfb > 0) {
						if (__f98RefineScalefactors(chan))
							changed = 1;
					}
				}
			}
			if (!changed)
				break;
		}
	}

	for (ch = 0; ch < kernel->numChannels; ch++) {
		chan = kernel->channel[ch];
		__f98QuantizeSpectrum(chan->numSfb, &chan->sfb, chan->best.globalGain, chan->best.scalefactor,
				      chan->powSpectrum, chan->quantized);
		naacMulInt(chan->sign, chan->quantized, chan->quantized, chan->numLines);
		chan->usedBits = chan->best.section.bits[0] + chan->best.section.bits[1] + chan->best.section.bits[2] + chan->best.section.bits[3] +
				 chan->best.section.bits[4];
	}
	return 0;
}
