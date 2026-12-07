/* quantizer helpers (0x81019410..0x8101f19c; no __FILE__ string names their Sony file) */
#include <limits.h>
#include "naac_front.h"

#define QUANT_POW43_SIZE	8192
#define QUANT_STEP_SIZE		256
#define QUANT_ROUNDING		0.4054f
#define QUANT_PEAK_BIAS		0.0946f
#define QUANT_SHORT_GUARD_LINES	15
#define QUANT_PNS_LONG		51
#define QUANT_SF_DELTA_UNSET	0xFFFF
#define QUANT_SF_MAX		255
#define QUANT_SF_START		90.0f
#define QUANT_SF_PER_OCTAVE	5.3333335f
#define QUANT_GAIN_PER_LOG	7.6943736f
#define QUANT_GAIN_BIAS		69.3324f
#define QUANT_SF_SPREAD		20
#define QUANT_GAIN_LIMIT	107
#define QUANT_LOW_GAIN		27
#define QUANT_LOW_SPREAD	51
#define QUANT_GAIN_MIN		(-100)
#define QUANT_SF_RANGE		100
#define QUANT_GAIN_START_MAX	154
#define REFINE_MODE_FIRST	3
#define REFINE_MODE_AGAIN	1
#define QUANT_SF_SEARCH_MIN_INIT 10000
#define QUANT_SF_SEARCH_MAX	90
#define QUANT_SF_SEARCH_MIN	30
#define QUANT_SF_SEARCH_SPREAD	60
#define QUANT_SF_STEP_MAX	6
/* quarter steps of a noise to threshold ratio: 4 * log2(ratio) */
#define QUANT_SF_STEP(ratio)	((SceInt32)(naacLogf(NAAC_LOG_E, ratio) * 1.442695f * 4.0f))

/* filled by __f98InitQuantTables: x^(4/3), 2^(-3/16 step) quantizer steps and 2^(step/4) dequantizer steps */
static float quantPow43[QUANT_POW43_SIZE];
static float quantStep[QUANT_STEP_SIZE];
static float dequantStep[QUANT_STEP_SIZE];


SceInt32 __f98CalcGainStep(SceInt32 bits, SceInt32 targetBits, SceInt32 lines)
{
	SceInt32 diff = bits - targetBits;
	SceInt32 step;

	if (diff == 0)
		return diff;
	if (diff > 0) {
		step = (float)(diff * 16) / (float)(lines * 3) + 0.5f;
		if (step < 1)
			step = 1;
	} else {
		step = (float)(diff * 16) / (float)(lines * 3) - 0.5f;
		if (step > -1)
			step = -1;
	}
	return step;
}

void __f98InitSectionBits(SectionCost *cost)
{
	int length, rest;
	SceInt32 bits;

	for (length = 0; length <= AAC_MAX_SFB_LONG; length++) {
		bits = AAC_CODEBOOK_BITS + AAC_SECT_BITS_LONG;
		for (rest = length - AAC_SECT_ESC_LONG; rest >= 0; rest -= AAC_SECT_ESC_LONG)
			bits += AAC_SECT_BITS_LONG;
		cost->sectionBitsLong[length] = bits;
	}
	for (length = 0; length <= AAC_MAX_SFB_SHORT; length++) {
		bits = AAC_CODEBOOK_BITS + AAC_SECT_BITS_SHORT;
		for (rest = length - AAC_SECT_ESC_SHORT; rest >= 0; rest -= AAC_SECT_ESC_SHORT)
			bits += AAC_SECT_BITS_SHORT;
		cost->sectionBitsShort[length] = bits;
	}
}

float __f98GetMaxNoise(SceInt32 count, const QuantNoise *const *noise)
{
	float maxRatio = 0.0f;
	int i;

	for (i = 0; i < count; i++)
		maxRatio = NAAC_MAX(maxRatio, noise[i]->maxRatio);
	return maxRatio;
}

void __f98QuantizeSpectrum(SceInt32 numSfb, const SfbLayout *sfb, SceInt32 globalGain, const SceInt32 *scalefactor,
			   const float *powSpectrum, SceInt32 *quantized)
{
	int i;

	for (i = 0; i < numSfb; i++)
		naacScaleToInt(powSpectrum + sfb->offset[i], quantized + sfb->offset[i], sfb->width[i], QUANT_ROUNDING,
			       quantStep[globalGain - scalefactor[i] + QUANT_GAIN_OFFSET]);
}

void __f98CalcDistortion(SceInt32 numSfb, const SfbLayout *sfb, SceInt32 globalGain, const SceInt32 *scalefactor,
			 const SceInt32 *index, const float *absSpectrum, float *distortion)
{
	int i, k;

	for (i = 0; i < numSfb; i++) {
		const SceInt32 *line = index + sfb->offset[i];
		const float *spectrum = absSpectrum + sfb->offset[i];
		float scale = dequantStep[globalGain - scalefactor[i] + QUANT_GAIN_OFFSET];
		float sum = 0.0f;

		for (k = 0; k < sfb->width[i]; k += 4) {
			float diff0 = spectrum[k] - scale * quantPow43[line[k]];
			float diff1 = spectrum[k + 1] - scale * quantPow43[line[k + 1]];
			float diff2 = spectrum[k + 2] - scale * quantPow43[line[k + 2]];
			float diff3 = spectrum[k + 3] - scale * quantPow43[line[k + 3]];

			sum += diff0 * diff0;
			sum += diff1 * diff1;
			sum += diff2 * diff2;
			sum += diff3 * diff3;
		}
		*distortion++ = sum;
	}
}

SceInt32 __f98EvaluateQuantChannel(QuantChannel *chan)
{
	float distortion[QUANT_MAX_SFB];

	__f98CalcDistortion(chan->numSfb, &chan->sfb, chan->current.globalGain, chan->current.scalefactor,
			    chan->quantized, chan->absSpectrum, distortion);
	__f98CalcNoiseRatio(chan->numSfb, &chan->sfb, &chan->current.noise, distortion);
	return 1;
}

void __f98CalcNoiseRatio(SceInt32 numSfb, const SfbLayout *sfb, QuantNoise *noise, const float *distortion)
{
	float ratio, maxRatio;
	int i;

	noise->numSfb = numSfb;
	noise->numDistortedSfb = 0;
	noise->maxRatio = 0.0f;
	noise->excessDistortion = 0.0f;
	maxRatio = 0.0f;
	for (i = 0; i < numSfb; i++) {
		ratio = distortion[i] * sfb->invThreshold[i];
		if (ratio > maxRatio)
			maxRatio = ratio;
		noise->ratio[i] = ratio;
		noise->maxRatio = maxRatio;
		if (ratio > 1.0f) {
			noise->numDistortedSfb++;
			noise->excessDistortion += distortion[i] - sfb->threshold[i];
		}
	}
	noise->peakRatio = maxRatio;
}

SceInt32 __f98InitQuantChannel(QuantChannel *chan, PsyOutChannel *psyOut, SceInt32 mode)
{
	SceInt32 numGroups = psyOut->numGroups;
	SceInt32 blockType = psyOut->blockType;
	int group;

	chan->numGroups = numGroups;
	chan->blockType = blockType;
	for (group = 0; group < numGroups; group++)
		chan->groupLength[group] = psyOut->groupLength[group];
	chan->maxSfbPerGroup = psyOut->maxSfbPerGroup;
	chan->windowShape = psyOut->windowShape;
	chan->sfbCount = psyOut->sfbCount;
	chan->sfbPerGroup = psyOut->sfbPerGroup;
	chan->commonWindow = psyOut->commonWindow;
	chan->numLines = __f98PrepareQuantSpectrum(psyOut->spectrum, chan->absSpectrum, chan->sign, chan->powSpectrum,
						   blockType, mode, chan->bandwidthLines, numGroups, chan->groupLength);
	chan->numSfb = __f98InitSfbLayout(chan->powSpectrum, chan->sfbCount, psyOut->sfbWidth, psyOut->sfbOffset,
					  psyOut->sfbEnergy, psyOut->sfbDistortion, chan->numLines, &chan->sfb,
					  chan->blockType, chan->bandwidthLines, chan->numGroups, chan->groupLength,
					  chan->groupSfbStart, chan->groupLineStart, chan->groupSfbEnd, chan->groupLineEnd);
	chan->numLines = chan->groupLineEnd[chan->numGroups - 1];
	__f98InitQuantState(chan->numSfb, chan->blockType, &chan->sfb, psyOut->pnsEnergy, &chan->current,
			    chan->powSpectrum);
	chan->numInnerLoops = 0;
	chan->numGainSteps = 0;
	chan->numRefinements = 0;
	chan->tns = psyOut->tns;
	chan->msUsed = psyOut->msUsed;
	chan->prediction = psyOut->prediction;
	return 1;
}

/* indexed by "refined before" */
static const SceInt32 refineMode[2] = { REFINE_MODE_FIRST, REFINE_MODE_AGAIN };

SceInt32 __f98CountChannelBits(SectionCost *cost, QuantChannel *chan, SceInt32 final)
{
	SceInt32 lines[QUANT_MAX_LINES];
	QuantState *state = &chan->current;
	SceInt32 gain;
	int sfb;

	if (chan->numSfb > 0) {
		gain = state->globalGain;
		if (final != 1) {
			for (sfb = 0; sfb < chan->numSfb; sfb++) {
				if (state->sfDelta[sfb] == gain - state->scalefactor[sfb]) {
					state->changed[sfb] = 0;
				} else {
					state->sfDelta[sfb] = gain - state->scalefactor[sfb];
					state->changed[sfb] = 1;
				}
			}
		} else {
			for (sfb = 0; sfb < chan->numSfb; sfb++) {
				state->sfDelta[sfb] = gain - state->scalefactor[sfb];
				state->changed[sfb] = 1;
			}
		}
	}
	if (chan->numInnerLoops != 1 || chan->numGainSteps == 1)
		__f98QuantizeChangedBands(chan->numSfb, &chan->sfb, state->globalGain, state->scalefactor, chan->powSpectrum,
					  chan->quantized, state->changed);
	else
		__f98QuantizeSpectrum(chan->numSfb, &chan->sfb, state->globalGain, state->scalefactor, chan->powSpectrum,
				      chan->quantized);
	naacMulInt(chan->sign, chan->quantized, lines, chan->numLines);
	if (chan->numInnerLoops == 1 && chan->numGainSteps != 1)
		return __f98CountSpectrumBits(cost, lines, state->scalefactor, state->pnsPresent ? state->pnsEnergy : NULL,
					      chan->blockType, chan->sfbCount, chan->maxSfbPerGroup, chan->numGroups,
					      &chan->sfb, &state->section, chan->quantized);
	return __f98CountChangedSpectrumBits(cost, lines, state->scalefactor,
					     state->pnsPresent ? state->pnsEnergy : NULL, chan->blockType,
					     chan->sfbCount, chan->maxSfbPerGroup, chan->numGroups, &chan->sfb,
					     &state->section, state->changed, chan->quantized);
}

SceInt32 __f98RefineScalefactors(QuantChannel *chan)
{
	SceInt32 mode = refineMode[chan->numRefinements != 0];

	chan->numRefinements++;
	return __f98SearchScalefactors(chan->numSfb, chan->powSpectrum, chan->absSpectrum, &chan->sfb,
				       &chan->current.noise, mode, &chan->current);
}

void __f98QuantizeChangedBands(SceInt32 numSfb, const SfbLayout *sfb, SceInt32 globalGain, const SceInt32 *scalefactor,
			       const float *powSpectrum, SceInt32 *quantized, const SceInt8 *changed)
{
	int i;

	for (i = 0; i < numSfb; i++) {
		if (changed[i])
			naacScaleToInt(powSpectrum + sfb->offset[i], quantized + sfb->offset[i], sfb->width[i],
				       QUANT_ROUNDING, quantStep[globalGain - scalefactor[i] + QUANT_GAIN_OFFSET]);
	}
}

/* splits the coded lines into |x|, sign and |x|^(3/4); lines above the bandwidth are cleared */
SceInt32 __f98PrepareQuantSpectrum(const float *spectrum, float *absSpectrum, SceInt32 *sign, float *powSpectrum,
				   SceInt32 blockType, SceInt32 frameLength, SceInt32 bandwidthLines, SceInt32 numGroups,
				   const SceInt32 *groupLength)
{
	SceInt32 windowLines, codedLines;
	float value, root;
	int group, i;

	if (blockType == BLOCK_SHORT) {
		windowLines = MDCT_SHORT_LENGTH;
		codedLines = NAAC_MIN((bandwidthLines >> 3) + QUANT_SHORT_GUARD_LINES, MDCT_SHORT_LENGTH);
	} else {
		codedLines = NAAC_MIN(bandwidthLines, MDCT_LONG_LENGTH);
		windowLines = MDCT_LONG_LENGTH;
	}
	for (group = 0; group < numGroups; group++) {
		for (i = 0; i < codedLines * groupLength[group]; i++) {
			value = spectrum[i];
			if (value < 0.0f) {
				value = -value;
				sign[i] = -1;
			} else {
				sign[i] = 1;
			}
			absSpectrum[i] = value;
			root = __builtin_sqrtf(value);
			powSpectrum[i] = __builtin_sqrtf(root) * root;
		}
		for (; i < windowLines * groupLength[group]; i++) {
			absSpectrum[i] = 0.0f;
			powSpectrum[i] = 0.0f;
		}
		spectrum += groupLength[group] * MDCT_SHORT_LENGTH;
		absSpectrum += groupLength[group] * MDCT_SHORT_LENGTH;
		sign += groupLength[group] * MDCT_SHORT_LENGTH;
		powSpectrum += groupLength[group] * MDCT_SHORT_LENGTH;
	}
	return frameLength;
}

/* walks the scalefactor bands of every window group: where each group starts and where its coded bands end,
 * the inverse thresholds and the loudest line of every coded band */
SceInt32 __f98InitSfbLayout(const float *powSpectrum, SceInt32 sfbCount, const SceInt32 *sfbWidth,
			    const SceInt32 *sfbOffset, const float *sfbEnergy, const float *sfbThreshold,
			    SceInt32 numLines, SfbLayout *sfb, SceInt32 blockType, SceInt32 bandwidthLines,
			    SceInt32 numGroups, const SceInt32 *groupLength, SceInt32 *groupSfbStart,
			    SceInt32 *groupLineStart, SceInt32 *groupSfbEnd, SceInt32 *groupLineEnd)
{
	const float *threshold = sfbThreshold;
	const float *spectrum;
	SceInt32 windowLines, codedLines, groupLine, line, coded, peak;
	float peakValue;
	int group, band, k;

	if (blockType == BLOCK_SHORT) {
		codedLines = bandwidthLines >> 3;
		windowLines = MDCT_SHORT_LENGTH;
	} else {
		codedLines = bandwidthLines;
		windowLines = MDCT_LONG_LENGTH;
	}
	for (group = 0; group < numGroups; group++) {
		groupSfbStart[group] = 0;
		groupLineStart[group] = 0;
		groupSfbEnd[group] = 0;
		groupLineEnd[group] = 0;
	}
	sfb->offset = sfbOffset;
	sfb->width = sfbWidth;
	sfb->threshold = sfbThreshold;
	sfb->energy = sfbEnergy;

	group = 0;
	groupLine = 0;
	line = 0;
	band = 0;
	if (sfbCount > 0 && numLines > 0) {
		for (;;) {
			spectrum = powSpectrum + sfb->offset[band];
			if (groupLine == 0) {
				groupSfbStart[group] = band;
				groupLineStart[group] = line;
			}
			if (codedLines * groupLength[group] > groupLine) {
				coded = 1;
			} else {
				coded = 0;
				if (groupSfbEnd[group] == 0) {
					groupSfbEnd[group] = band;
					groupLineEnd[group] = line;
				}
			}
			groupLine += sfbWidth[band];
			if (groupLine >= groupLength[group] * windowLines) {
				group++;
				groupLine = 0;
			}
			if (coded) {
				if (sfb->threshold[band] == 0.0f)
					sfb->invThreshold[band] = 0.0f;
				else
					sfb->invThreshold[band] = 1.0f / *threshold;
				peak = 0;
				peakValue = 0.0f;
				for (k = 0; k < sfb->width[band]; k += 4) {
					if (spectrum[k] > peakValue) {
						peakValue = spectrum[k];
						peak = k;
					}
					if (spectrum[k + 1] > peakValue) {
						peakValue = spectrum[k + 1];
						peak = k + 1;
					}
					if (spectrum[k + 2] > peakValue) {
						peakValue = spectrum[k + 2];
						peak = k + 2;
					}
					if (spectrum[k + 3] > peakValue) {
						peakValue = spectrum[k + 3];
						peak = k + 3;
					}
				}
				sfb->peakLine[band] = peak;
			} else {
				sfb->invThreshold[band] = 0.0f;
				sfb->peakLine[band] = 0;
			}
			line += sfbWidth[band];
			band++;
			if (band == sfbCount)
				break;
			threshold++;
			if (line >= numLines)
				break;
		}
	}
	if (groupSfbEnd[group - 1] == 0) {
		groupSfbEnd[group - 1] = band;
		groupLineEnd[group - 1] = MDCT_LONG_LENGTH;
	}
	return groupSfbEnd[numGroups - 1];
}

/* the first estimate: per band scalefactors from the loudest line, a global gain from the loudest band, then the
 * scalefactors are pulled into the range the bitstream can code */
void __f98InitQuantState(SceInt32 numSfb, SceInt32 blockType, const SfbLayout *sfb, const SceInt32 *pnsEnergy,
			 QuantState *state, const float *powSpectrum)
{
	SceInt32 sf, gain, maxSf, minSf, spread, gainLimit, shift, adjust;
	float peak, maxPeak;
	int i;

	state->blockType = blockType;
	if (pnsEnergy != NULL) {
		state->pnsPresent = 1;
		switch (blockType) {
		case BLOCK_LONG:
		case BLOCK_LONG_START:
		case BLOCK_LONG_STOP:
			for (i = 0; i < QUANT_PNS_LONG; i++)
				state->pnsEnergy[i] = pnsEnergy[i];
			break;
		case BLOCK_SHORT:
			for (i = 0; i < QUANT_MAX_SFB; i++)
				state->pnsEnergy[i] = pnsEnergy[i];
			break;
		default:
			break;
		}
	} else {
		state->pnsPresent = 0;
	}
	for (i = 0; i < numSfb; i++)
		state->sfDelta[i] = QUANT_SF_DELTA_UNSET;

	maxPeak = 0.0f;
	maxSf = 0;
	minSf = QUANT_SF_MAX;
	for (i = 0; i < numSfb; i++) {
		peak = powSpectrum[sfb->offset[i] + sfb->peakLine[i]];
		if (maxPeak < peak)
			maxPeak = peak;
		if (peak == 0.0f) {
			state->scalefactor[i] = 0;
			continue;
		}
		sf = (SceInt32)(QUANT_SF_START - (naacLogf(NAAC_LOG_E, peak) * QUANT_SF_PER_OCTAVE) /
						  naacLogf(NAAC_LOG_E, 2.0f));
		state->scalefactor[i] = sf;
		if (sf < 0) {
			state->scalefactor[i] = 0;
			sf = 0;
		}
		if (maxSf < sf)
			maxSf = sf;
		if (minSf >= sf)
			minSf = sf;
	}
	if (maxPeak == 0.0f) {
		gain = 0;
		state->globalGain = 0;
	} else {
		state->globalGain = (SceInt32)ceilf(naacLogf(NAAC_LOG_E, maxPeak) * QUANT_GAIN_PER_LOG -
						     QUANT_GAIN_BIAS);
		spread = maxSf - minSf;
		gainLimit = QUANT_GAIN_LIMIT - maxSf;
		if (maxSf > QUANT_SF_SPREAD) {
			shift = maxSf - QUANT_SF_SPREAD;
			for (i = 0; i < numSfb; i++) {
				state->scalefactor[i] -= shift;
				if (state->scalefactor[i] < 0)
					state->scalefactor[i] = 0;
			}
			maxSf = QUANT_SF_SPREAD;
		}
		if (state->globalGain <= QUANT_LOW_GAIN && spread <= QUANT_LOW_SPREAD) {
			adjust = NAAC_MAX(spread - (QUANT_LOW_SPREAD + 1), -QUANT_SF_SPREAD);
			adjust = NAAC_MAX(adjust, state->globalGain - (QUANT_LOW_GAIN + 1));
			gainLimit += adjust;
			if (maxSf > adjust + QUANT_SF_SPREAD) {
				shift = maxSf - (adjust + QUANT_SF_SPREAD);
				for (i = 0; i < numSfb; i++) {
					state->scalefactor[i] -= shift;
					if (state->scalefactor[i] < 0)
						state->scalefactor[i] = 0;
				}
				maxSf = adjust + QUANT_SF_SPREAD;
			}
		}
		gain = NAAC_MAX(maxSf + state->globalGain, gainLimit);
		if (gain < QUANT_GAIN_MIN)
			gain = QUANT_GAIN_MIN;
		state->globalGain = gain;
	}
	for (i = 0; i < numSfb; i++) {
		if (gain - state->scalefactor[i] < -QUANT_SF_RANGE)
			state->scalefactor[i] = gain + QUANT_SF_RANGE;
	}
	if (gain > QUANT_GAIN_START_MAX)
		state->globalGain = QUANT_GAIN_START_MAX;
}

/* every coded band starts as a section of its own; PNS bands are fixed to the noise codebook */
SceInt32 __f98CountSpectrumBits(SectionCost *cost, const SceInt32 *lines, const SceInt32 *scalefactor,
				const SceInt32 *pnsEnergy, SceInt32 blockType, SceInt32 sfbCount, SceInt32 maxSfbPerGroup,
				SceInt32 numGroups, const SfbLayout *sfb, SectionData *section, const SceInt32 *quantized)
{
	SceInt32 sfbPerGroup;
	SectionEntry *entry;
	int group, band, i;

	section->blockType = blockType;
	sfbPerGroup = sfbCount / numGroups;
	section->numGroups = numGroups;
	section->sfbPerGroup = sfbPerGroup;
	section->maxSfbPerGroup = maxSfbPerGroup;
	for (group = 0; group < sfbPerGroup * numGroups; group += sfbPerGroup) {
		for (i = 0; i < maxSfbPerGroup; i++) {
			band = group + i;
			entry = &section->entry[band];
			entry->sfbStart = band;
			entry->sfbCount = 1;
			if (pnsEnergy != NULL && pnsEnergy[band] != INT_MIN) {
				entry->bits = 0;
				entry->codebook = AAC_NOISE_HCB;
			} else {
				entry->bits = SECTION_BITS_UNKNOWN;
				__f98CountBandBits(lines + sfb->offset[band], sfb->width[band],
						   quantized[sfb->offset[band] + sfb->peakLine[band]], cost->bandBits[band]);
			}
		}
	}
	__f98MergeSections(cost, section, blockType);
	__f98CountSideBits(lines, scalefactor, pnsEnergy, sfb, section);
	return section->bits[1] + section->bits[0] + section->bits[2] + section->bits[3] + section->bits[4];
}

SceInt32 __f98CountChangedSpectrumBits(SectionCost *cost, const SceInt32 *lines, const SceInt32 *scalefactor,
				       const SceInt32 *pnsEnergy, SceInt32 blockType, SceInt32 sfbCount,
				       SceInt32 maxSfbPerGroup, SceInt32 numGroups, const SfbLayout *sfb,
				       SectionData *section, const SceInt8 *changed, const SceInt32 *quantized)
{
	SceInt32 sfbPerGroup;
	SectionEntry *entry;
	int group, band, i;

	section->blockType = blockType;
	sfbPerGroup = sfbCount / numGroups;
	section->numGroups = numGroups;
	section->sfbPerGroup = sfbPerGroup;
	section->maxSfbPerGroup = maxSfbPerGroup;
	for (group = 0; group < sfbPerGroup * numGroups; group += sfbPerGroup) {
		for (i = 0; i < maxSfbPerGroup; i++) {
			band = group + i;
			entry = &section->entry[band];
			entry->sfbStart = band;
			entry->sfbCount = 1;
			if (pnsEnergy != NULL && pnsEnergy[band] != INT_MIN) {
				entry->bits = 0;
				entry->codebook = AAC_NOISE_HCB;
			} else {
				entry->bits = SECTION_BITS_UNKNOWN;
				__f98CountBandBits(lines + sfb->offset[band], sfb->width[band],
						   quantized[sfb->offset[band] + sfb->peakLine[band]], cost->bandBits[band]);
			}
		}
	}
	__f98MergeSections(cost, section, blockType);
	__f98CountSideBits(lines, scalefactor, pnsEnergy, sfb, section);
	return section->bits[1] + section->bits[0] + section->bits[2] + section->bits[3] + section->bits[4];
}

/* scalefactor bits as deltas from the previous coded band (bands quantized to zero at their peak repeat it), and
 * noise energy bits: the first energy as a PCM offset, the rest as deltas */
void __f98CountSideBits(const SceInt32 *lines, const SceInt32 *scalefactor, const SceInt32 *pnsEnergy,
			const SfbLayout *sfb, SectionData *section)
{
	const SectionEntry *entry;
	SceInt32 lastSf, lastEnergy, firstEnergy, delta, end;
	int i, band;

	if (scalefactor == NULL)
		return;
	section->bits[SECTION_BITS_SCALEFACTOR] = 0;
	section->bits[SECTION_BITS_RESERVED] = 0;
	section->bits[SECTION_BITS_PNS] = 0;
	lastSf = scalefactor[0];
	lastEnergy = 0;
	firstEnergy = 1;
	for (i = 0; i < section->numSections; i++) {
		entry = &section->entry[i];
		end = entry->sfbStart + entry->sfbCount;
		if (entry->codebook == AAC_NOISE_HCB) {
			for (band = entry->sfbStart; band < end; band++) {
				if (firstEnergy) {
					section->bits[SECTION_BITS_PNS] += AAC_PNS_FIRST_BITS;
					firstEnergy = 0;
				} else {
					section->bits[SECTION_BITS_PNS] +=
						huffLtabScf[pnsEnergy[band] - lastEnergy + AAC_SF_DELTA_LAV];
				}
				lastEnergy = pnsEnergy[band];
			}
		} else if (entry->codebook != 0) {
			for (band = entry->sfbStart; band < end; band++) {
				if (lines[sfb->offset[band] + sfb->peakLine[band]] != 0) {
					delta = lastSf - scalefactor[band];
					lastSf = scalefactor[band];
				} else {
					delta = 0;
				}
				section->bits[SECTION_BITS_SCALEFACTOR] += huffLtabScf[delta + AAC_SF_DELTA_LAV];
			}
		}
	}
}

/* what coding two neighbouring sections as one saves with the best codebook for both */
void __f98CalcMergeGain(const SectionCost *cost, const SectionData *section, const SceInt32 *sideInfoTab, MergeInfo *merge,
			SceInt32 first, SceInt32 second)
{
	const SectionEntry *a = &section->entry[first];
	const SectionEntry *b = &section->entry[second];
	MergeInfo *info = &merge[first];
	SceInt32 splitBits, sideBits, mergedBits, gain, best;
	int cb;

	info->gain = 0;
	splitBits = a->sideBits + a->bits + b->bits + b->sideBits;
	sideBits = sideInfoTab[a->sfbCount + b->sfbCount];
	if ((a->codebook < AAC_CODEBOOKS) != (b->codebook < AAC_CODEBOOKS)) {
		info->gain = MERGE_GAIN_NOISE;
		info->bits = INT_MAX;
		info->codebook = -1;
		info->sideBits = INT_MAX;
		return;
	}
	best = 0;
	for (cb = 0; cb < AAC_CODEBOOKS; cb++) {
		mergedBits = cost->bandBits[first][cb] + cost->bandBits[second][cb];
		gain = splitBits - (mergedBits + sideBits);
		if (gain > best) {
			best = gain;
			info->gain = gain;
			info->bits = mergedBits;
			info->codebook = cb;
			info->sideBits = sideBits;
		}
	}
}

/* adds one band's bit counts into another's, saturating at the unusable mark */
static inline void mergeBandBits(SceInt32 *into, const SceInt32 *from)
{
	SceInt32 sum;
	int cb;

	for (cb = 0; cb < AAC_CODEBOOKS; cb++) {
		sum = into[cb] + from[cb];
		into[cb] = sum > SECTION_BITS_UNKNOWN ? SECTION_BITS_UNKNOWN : sum;
	}
}

/* sections every window group: each band takes its cheapest codebook, runs of one codebook join, then the
 * neighbours whose merge saves the most bits join until no merge saves any; the sections are then packed */
void __f98MergeSections(SectionCost *cost, SectionData *section, SceInt32 blockType)
{
	const SceInt32 *sideInfoTab;
	SectionEntry *entry;
	MergeInfo *info;
	SceInt32 group, start, end, next, count, gain, maxGain, maxIndex, prevIndex, lastIndex, band, src;
	int cb, i;

	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		sideInfoTab = cost->sectionBitsLong;
		break;
	default:
		sideInfoTab = cost->sectionBitsShort;
		break;
	}
	section->bits[SECTION_BITS_HUFFMAN] = 0;
	section->bits[SECTION_BITS_SIDE] = 0;
	section->numSections = section->numGroups * section->maxSfbPerGroup;
	if (section->maxSfbPerGroup == 0)
		return;

	for (group = 0; group < section->numGroups * section->sfbPerGroup; group += section->sfbPerGroup) {
		/* the cheapest codebook of every band not already coded as noise */
		for (band = group; band - group < section->maxSfbPerGroup; band++) {
			entry = &section->entry[band];
			if (entry->bits != SECTION_BITS_UNKNOWN)
				continue;
			for (cb = 0; cb < AAC_CODEBOOKS; cb++) {
				if (entry->bits > cost->bandBits[band][cb]) {
					entry->bits = cost->bandBits[band][cb];
					entry->codebook = cb;
				}
			}
		}

		/* runs of one codebook become one section */
		start = 0;
		do {
			entry = &section->entry[group + start];
			for (end = start + 1; end < section->maxSfbPerGroup; end++) {
				if (entry->codebook != section->entry[group + end].codebook)
					break;
				entry->bits += section->entry[group + end].bits;
				entry->sfbCount++;
				section->numSections--;
				mergeBandBits(cost->bandBits[group + start], cost->bandBits[group + end]);
			}
			entry->sideBits = sideInfoTab[entry->sfbCount];
			start = end;
		} while (start < section->maxSfbPerGroup);

		for (i = 0; i + section->entry[group + i].sfbCount < section->maxSfbPerGroup;
		     i += section->entry[group + i].sfbCount)
			__f98CalcMergeGain(cost, section, sideInfoTab, cost->merge, group + i,
					   group + i + section->entry[group + i].sfbCount);

		/* merge the neighbours that save the most until nothing is saved */
		for (;;) {
			prevIndex = 0;
			lastIndex = -1;
			maxIndex = 0;
			maxGain = 0;
			for (i = 0;;) {
				band = group + i;
				i += section->entry[band].sfbCount;
				if (i >= section->maxSfbPerGroup)
					break;
				gain = cost->merge[band].gain;
				if (maxGain < gain) {
					prevIndex = lastIndex;
					maxIndex = band;
					maxGain = gain;
				}
				lastIndex = band;
			}
			if (maxGain == 0)
				break;
			entry = &section->entry[maxIndex];
			info = &cost->merge[maxIndex];
			count = entry->sfbCount;
			next = maxIndex + count;
			entry->codebook = info->codebook;
			entry->sfbCount = count + section->entry[next].sfbCount;
			section->numSections--;
			entry->sideBits = info->sideBits;
			entry->bits = info->bits;
			mergeBandBits(cost->bandBits[maxIndex], cost->bandBits[next]);
			if (prevIndex != -1)
				__f98CalcMergeGain(cost, section, sideInfoTab, cost->merge, prevIndex, maxIndex);
			next = maxIndex + section->entry[maxIndex].sfbCount;
			if (next - group < section->maxSfbPerGroup)
				__f98CalcMergeGain(cost, section, sideInfoTab, cost->merge, maxIndex, next);
		}
	}

	/* pack the sections of all groups to the front */
	section->bits[SECTION_BITS_SIDE] = 0;
	section->bits[SECTION_BITS_HUFFMAN] = 0;
	group = 0;
	src = 0;
	for (i = 0; i < section->numSections; i++) {
		section->entry[i] = section->entry[group + src];
		section->bits[SECTION_BITS_SIDE] += section->entry[i].sideBits;
		section->bits[SECTION_BITS_HUFFMAN] += section->entry[i].bits;
		src += section->entry[i].sfbCount;
		if (src == section->maxSfbPerGroup) {
			group += section->sfbPerGroup;
			src = 0;
		}
	}
}

/* x^(4/3) for every quantized value, and the quantizer (2^(-3/16 step)) and dequantizer (2^(step/4)) steps for
 * steps -100..154; the powers of two come from tables (Sony's 2^24 entry reads 16677216) */
void __f98InitQuantTables(void)
{
	float pow2Whole[40] = {
		1.0f, 2.0f, 4.0f, 8.0f,
		16.0f, 32.0f, 64.0f, 128.0f,
		256.0f, 512.0f, 1024.0f, 2048.0f,
		4096.0f, 8192.0f, 16384.0f, 32768.0f,
		65536.0f, 131072.0f, 262144.0f, 524288.0f,
		1048576.0f, 2097152.0f, 4194304.0f, 8388608.0f,
		16677216.0f, 33354432.0f, 66708864.0f, 133417728.0f,
		266835456.0f, 533670912.0f, 1067341824.0f, 2134683648.0f,
		4269367296.0f, 8538734592.0f, 17077469184.0f, 34154938368.0f,
		68309876736.0f, 136619753472.0f, 273239506944.0f, 546479013888.0f,
	};
	float pow2NegWhole[40] = {
		1.0f, 0.5f, 0.25f, 0.125f,
		0.0625f, 0.03125f, 0.015625f, 0.0078125f,
		0.00390625f, 0.001953125f, 0.0009765625f, 0.00048828125f,
		0.00024414062f, 0.00012207031f, 6.1035156e-05f, 3.0517578e-05f,
		1.5258789e-05f, 7.6293945e-06f, 3.8146973e-06f, 1.9073486e-06f,
		9.536743e-07f, 4.7683716e-07f, 2.3841858e-07f, 1.1920929e-07f,
		5.996205e-08f, 2.9981024e-08f, 1.4990512e-08f, 7.495256e-09f,
		3.747628e-09f, 1.873814e-09f, 9.36907e-10f, 4.684535e-10f,
		2.3422675e-10f, 1.1711337e-10f, 5.855669e-11f, 2.9278344e-11f,
		1.4639172e-11f, 7.319586e-12f, 3.659793e-12f, 1.8298965e-12f,
	};
	float pow2Quarter[4] = {
		1.0f, 1.1892071f, 1.4142135f, 1.6817929f,
	};
	float pow2NegSixteenth[16] = {
		1.0f, 0.95760334f, 0.91700405f, 0.87812614f,
		0.8408964f, 0.8052452f, 0.7711054f, 0.7384131f,
		0.70710677f, 0.6771278f, 0.6484198f, 0.6209289f,
		0.5946035f, 0.5693943f, 0.5452539f, 0.52213687f,
	};
	float pow2Sixteenth[16] = {
		1.0f, 1.0442737f, 1.0905077f, 1.1387886f,
		1.1892071f, 1.2418578f, 1.2968396f, 1.3542556f,
		1.4142135f, 1.4768262f, 1.5422108f, 1.6104903f,
		1.681793f, 1.7562522f, 1.8340081f, 1.9152066f,
	};
	int i, step;

	for (i = 0; i < QUANT_POW43_SIZE; i++)
		quantPow43[i] = powf((float)i, 4.0f / 3.0f);
	for (step = 0; step < QUANT_STEP_SIZE - QUANT_GAIN_OFFSET - 1; step++)
		dequantStep[QUANT_GAIN_OFFSET + step] = pow2Whole[step >> 2] * pow2Quarter[step & 3];
	for (i = 0; i < QUANT_GAIN_OFFSET; i++) {
		step = (QUANT_GAIN_OFFSET - i) * 4;
		dequantStep[i] = pow2NegWhole[step >> 4] * pow2NegSixteenth[step & 15];
	}
	for (step = 0; step < QUANT_STEP_SIZE - QUANT_GAIN_OFFSET - 1; step++)
		quantStep[QUANT_GAIN_OFFSET + step] = pow2NegWhole[(step * 3) >> 4] * pow2NegSixteenth[(step * 3) & 15];
	for (i = 0; i < QUANT_GAIN_OFFSET; i++) {
		step = (QUANT_GAIN_OFFSET - i) * 3;
		quantStep[i] = pow2Whole[step >> 4] * pow2Sixteenth[step & 15];
	}
}

/* one line quantized with the band's step: used to see whether a band's loudest line survives */
__attribute__((noinline)) SceUInt32 __f98QuantizePeakLine(SceInt32 band, const float *spectrum, const SfbLayout *sfb, SceInt32 globalGain,
				const SceInt32 *scalefactor)
{
	return (SceUInt32)(spectrum[sfb->peakLine[band]] * quantStep[globalGain - scalefactor[band] + QUANT_GAIN_OFFSET] +
			   0.5f - QUANT_PEAK_BIAS);
}

/* raises the scalefactors of the bands whose noise exceeds the threshold by a quarter step per 1.5 dB of excess
 * (1 to 6 steps), pulls them into a codable range, and keeps the result only when every band's step stays in the
 * tables; otherwise the previous scalefactors come back */
SceInt32 __f98SearchScalefactors(SceInt32 numSfb, const float *powSpectrum, const float *absSpectrum,
				 const SfbLayout *sfb, QuantNoise *noise, SceInt32 mode, QuantState *state)
{
	SceInt32 saved[QUANT_MAX_SFB];
	SceInt32 savedGain, sf, maxSf, minSf, floorSf, valid;
	int i;

	if (numSfb <= 0)
		return 1;
	for (i = 0; i < numSfb; i++)
		saved[i] = state->scalefactor[i];
	savedGain = state->globalGain;
	maxSf = 0;
	minSf = QUANT_SF_SEARCH_MIN_INIT;
	for (i = 0; i < numSfb; i++) {
		if (noise->ratio[i] > 1.0f)
			state->scalefactor[i] += NAAC_MIN(NAAC_MAX(QUANT_SF_STEP(noise->ratio[i]), 1), QUANT_SF_STEP_MAX);
		sf = state->scalefactor[i];
		if (maxSf < sf)
			maxSf = sf;
		if (minSf >= sf)
			minSf = sf;
	}
	if (maxSf > QUANT_SF_SEARCH_MAX) {
		for (i = 0; i < numSfb; i++) {
			if (state->scalefactor[i] > QUANT_SF_SEARCH_MAX)
				state->scalefactor[i] = QUANT_SF_SEARCH_MAX;
		}
		for (i = 0; i < numSfb; i++) {
			if (state->scalefactor[i] < QUANT_SF_SEARCH_MIN)
				state->scalefactor[i] = QUANT_SF_SEARCH_MIN;
		}
	} else if (maxSf - minSf > QUANT_SF_SEARCH_SPREAD) {
		floorSf = maxSf - QUANT_SF_SEARCH_SPREAD;
		for (i = 0; i < numSfb; i++) {
			if (state->scalefactor[i] < floorSf)
				state->scalefactor[i] = floorSf;
		}
	}

	valid = 1;
	for (i = 0; i < numSfb; i++) {
		if (state->globalGain - state->scalefactor[i] < -QUANT_SF_RANGE) {
			valid = 0;
			break;
		}
	}
	if (valid) {
		for (i = 0; i < numSfb; i++) {
			if (__f98QuantizePeakLine(i, powSpectrum + sfb->offset[i], sfb, state->globalGain,
						  state->scalefactor) > QUANT_POW43_SIZE - 1) {
				valid = 0;
				break;
			}
		}
	}
	if (!valid) {
		for (i = 0; i < numSfb; i++)
			state->scalefactor[i] = saved[i];
		state->globalGain = savedGain;
		return 0;
	}
	return 1;
}
