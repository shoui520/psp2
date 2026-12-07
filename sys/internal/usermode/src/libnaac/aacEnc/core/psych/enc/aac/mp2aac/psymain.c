#include "naac_front.h"

#define PSYMAIN_FILE "../../aacEnc/core/psych/enc/aac/mp2aac/psymain.c"

#define PSY_TNS_MIN_ATTACK_RATIO	1.018f
#define PSY_TNS_COEF_RESOLUTION		4
/* half the base 2 logarithm of e: bits per line from a natural log energy ratio */
#define PSY_PE_PER_LOG			0.7213475f

/* adds a value to a list of distinct values */
#define PSY_ADD_DISTINCT(list, count, value)                                                                           \
	do {                                                                                                           \
		SceInt32 distinct_ = 1;                                                                                \
		int k_;                                                                                                \
		for (k_ = 0; k_ < (count); k_++)                                                                       \
			if ((list)[k_] == (value))                                                                     \
				distinct_ = 0;                                                                         \
		if (distinct_)                                                                                         \
			(list)[(count)++] = (value);                                                                   \
	} while (0)

/* builds the psychoacoustic model of every channel and pair, then sorts the channels into their quantizer and
 * encoder groups */
SceInt32 __f98CreatePsychoacoustic(void *psych, NaacWork *memory, Psychoacoustic *psy, SceInt32 numChannels,
				   SceInt32 frameLength, SceUInt32 bitRate, NaacChannelMapping *mapping, float sampleRate,
				   float reserved)
{
	SceInt32 longOnly[PSY_MAX_CHANNELS];
	SceInt32 groups[PSY_MAX_CHANNELS];
	SceUInt32 channelBitRate;
	NaacElementInfo *element;
	PsyPairElement *pair;
	TnsData **first, **second;
	SceInt32 ret, channel, numPairs, numGroups, total, count;
	int i, k, group;

	if (numChannels > PSY_MAX_CHANNELS)
		return __f98ReportError(PSYMAIN_FILE, 91, "__f98CreatePsychoacoustic", "number of channels too large");
	channelBitRate = bitRate / numChannels;
	ret = __f98InitPsyConfiguration(psych, memory, &psy->config, frameLength, channelBitRate, mapping->channelMode,
					sampleRate, reserved);
	if (ret != 0)
		return ret;
	psy->numChannels = numChannels;
	psy->frameLength = frameLength;
	__f98InitTnsConfiguration(&psy->tnsConfig, (SceInt32)sampleRate, channelBitRate, mapping->channelMode,
				  frameLength);

	channel = 0;
	numPairs = 0;
	for (i = 0; i < mapping->numElements; i++) {
		element = mapping->elements[i];
		switch (element->type) {
		case NAAC_ELEMENT_SCE:
		case NAAC_ELEMENT_CCE:
			longOnly[channel] = 0;
			element->single.channel = channel;
			first = element->single.tnsEnabled ? &psy->tns[channel] : NULL;
			second = NULL;
			channel++;
			break;
		case NAAC_ELEMENT_CPE:
			pair = &psy->pair[numPairs++];
			longOnly[channel] = 0;
			longOnly[channel + 1] = 0;
			element->pair.channel[0] = channel;
			element->pair.channel[1] = channel + 1;
			pair->channel[0] = channel;
			pair->channel[1] = channel + 1;
			first = element->pair.tnsEnabled[0] ? &psy->tns[channel] : NULL;
			second = element->pair.tnsEnabled[1] ? &psy->tns[channel + 1] : NULL;
			channel += 2;
			break;
		case NAAC_ELEMENT_LFE:
			longOnly[channel] = 1;
			element->single.channel = channel++;
			continue;
		default:
			continue;
		}
		if (first != NULL) {
			*first = &memory->tns[i][0];
			ret = __f98CreateTnsData(first);
			if (ret != 0)
				return ret;
		}
		if (second != NULL) {
			*second = &memory->tns[i][1];
			ret = __f98CreateTnsData(second);
			if (ret != 0)
				return ret;
		}
	}

	ret = __f98CreateThrChannel(psych, &psy->thr, memory, &psy->config);
	if (ret != 0)
		return ret;
	ret = __f98CreateCodChannel(&psy->cod, &psy->config);
	if (ret != 0)
		return ret;
	for (channel = 0; channel < numChannels; channel++) {
		ret = __f98CreatePsyChannel(psych, &psy->psyChannel[channel], &psy->config, memory, channel,
					    psy->frameLength, longOnly[channel]);
		if (ret != 0)
			return ret;
		psy->thrData[channel] = &memory->thrData[channel];
		ret = __f98CreateThrData(&psy->thrData[channel], memory, channel, &psy->config);
		if (ret != 0)
			return ret;
		psy->spectrum[channel] = &memory->spectrum[channel];
		if (psy->spectrum[channel] == NULL)
			return 0;
		psy->psyOut[channel] = &memory->psyOut[channel];
		if (psy->psyOut[channel] == NULL)
			return 0;
	}

	numPairs = 0;
	for (i = 0; i < mapping->numElements; i++) {
		element = mapping->elements[i];
		if (element->type != NAAC_ELEMENT_CPE)
			continue;
		pair = &psy->pair[numPairs];
		switch (element->pair.commonWindowMode) {
		case PSY_COMMON_WINDOW_OFF:
			pair->commonWindow = 0;
			pair->syncBlockSwitching = 0;
			break;
		case PSY_COMMON_WINDOW_ON:
			pair->commonWindow = 1;
			pair->syncBlockSwitching = 0;
			break;
		case PSY_COMMON_WINDOW_SYNC:
			pair->commonWindow = 0;
			pair->syncBlockSwitching = 1;
			break;
		default:
			return __f98ReportError(PSYMAIN_FILE, 330, "__f98CreatePsychoacoustic",
						"unsupported commonWindowMode");
		}
		pair->msEnabled = element->pair.msEnabled;
		if (pair->msEnabled) {
			pair->ms = &memory->ms[i];
			ret = __f98CreateMSChannel(&psy->config, &pair->ms);
			if (ret != 0)
				return ret;
			pair->psyChannel[0] = psy->psyChannel[pair->channel[0]];
			pair->psyChannel[1] = psy->psyChannel[pair->channel[1]];
			pair->thrData[0] = psy->thrData[pair->channel[0]];
			pair->thrData[1] = psy->thrData[pair->channel[1]];
			pair->spectrum[0] = psy->spectrum[pair->channel[0]];
			pair->spectrum[1] = psy->spectrum[pair->channel[1]];
			psy->msOut[pair->channel[0]] = &memory->msOut[numPairs][0];
			if (psy->msOut[pair->channel[0]] == NULL)
				return 0;
			psy->msOut[pair->channel[1]] = &memory->msOut[numPairs][1];
			if (psy->msOut[pair->channel[1]] == NULL)
				return 0;
		}
		numPairs++;
	}
	psy->numPairs = numPairs;

	/* the encoder groups: channels of the same group value, a group needs two channels at least */
	numGroups = 0;
	for (i = 0; i < mapping->numElements; i++) {
		element = mapping->elements[i];
		if (element->type == NAAC_ELEMENT_CPE) {
			for (k = 0; k < 2; k++)
				PSY_ADD_DISTINCT(groups, numGroups, element->pair.encodeGroup[k]);
		} else if (element->type == NAAC_ELEMENT_SCE || element->type == NAAC_ELEMENT_CCE) {
			PSY_ADD_DISTINCT(groups, numGroups, element->single.encodeGroup);
		}
	}
	total = 0;
	for (group = 0; group < numGroups; group++) {
		psy->encodeGroupSize[total] = 0;
		count = 0;
		for (i = 0; i < mapping->numElements; i++) {
			element = mapping->elements[i];
			if (element->type == NAAC_ELEMENT_CPE) {
				for (k = 0; k < 2; k++) {
					if (groups[group] == element->pair.encodeGroup[k]) {
						psy->encodeGroupChannel[total + count] = element->pair.channel[k];
						count = ++psy->encodeGroupSize[total];
					}
				}
			} else if (element->type == NAAC_ELEMENT_SCE || element->type == NAAC_ELEMENT_CCE) {
				if (groups[group] == element->single.encodeGroup) {
					psy->encodeGroupChannel[total + count] = element->single.channel;
					count = ++psy->encodeGroupSize[total];
				}
			}
		}
		if (count > 1)
			total += count;
		else
			psy->encodeGroupSize[total] = 0;
	}
	psy->numEncodeGroupChannels = total;

	/* the quantizer groups */
	numGroups = 0;
	for (i = 0; i < mapping->numElements; i++) {
		element = mapping->elements[i];
		switch (element->type) {
		case NAAC_ELEMENT_SCE:
		case NAAC_ELEMENT_CCE:
		case NAAC_ELEMENT_LFE:
			PSY_ADD_DISTINCT(psy->map.quantGroup, numGroups, element->single.quantGroup);
			break;
		case NAAC_ELEMENT_CPE:
			for (k = 0; k < 2; k++)
				PSY_ADD_DISTINCT(psy->map.quantGroup, numGroups, element->pair.quantGroup[k]);
			break;
		default:
			break;
		}
	}
	for (i = 0; i < mapping->numElements; i++) {
		element = mapping->elements[i];
		switch (element->type) {
		case NAAC_ELEMENT_SCE:
		case NAAC_ELEMENT_CCE:
		case NAAC_ELEMENT_LFE:
			psy->map.channelQuantGroup[element->single.channel] = element->single.quantGroup;
			psy->map.channelInPair[element->single.channel] = 0;
			break;
		case NAAC_ELEMENT_CPE:
			psy->map.channelQuantGroup[element->pair.channel[0]] = element->pair.quantGroup[0];
			psy->map.channelInPair[element->pair.channel[0]] = 1;
			psy->map.channelQuantGroup[element->pair.channel[1]] = element->pair.quantGroup[1];
			psy->map.channelInPair[element->pair.channel[1]] = 1;
			break;
		default:
			break;
		}
	}
	psy->map.numQuantGroups = numGroups;
	return 0;
}

/* runs the model over one frame of interleaved channel blocks: block switching, transforms, thresholds, M/S
 * decisions and the perceptual entropy of every band, then the quantizer groups of this frame */
SceInt32 naacAdvancePsychoacoustic(Psychoacoustic *psy, const float *input)
{
	float msSpectrum[2][MDCT_LONG_LENGTH];
	float interleaved[2][MDCT_LONG_LENGTH];
	ShortSfbValues msValues[2];
	ShortSfbValues values;
	float groupedDistortion[2][PSY_OUT_MAX_SFB];
	float groupedEnergy[2][PSY_OUT_MAX_SFB];
	SceInt32 paired[2 * PSY_MAX_PAIRS];
	float shortSampleRate, ratio, pe;
	PsyChannel *chan;
	PsyOutChannel *out, *left, *right;
	PsyPairElement *pair;
	SceInt32 numPaired, attack, unpaired, count, position, index, first, second, msEnabled, maxSfb;
	int channel, k, group, band;

	for (channel = 0; channel < psy->numChannels; channel++)
		AddFloatModuloBuffer(psy->psyChannel[channel]->modulo, input + psy->frameLength * channel,
				     psy->psyChannel[channel]->blockLength >> 1);

	numPaired = 0;
	for (k = 0; k < psy->numPairs; k++) {
		first = psy->pair[k].channel[0];
		second = psy->pair[k].channel[1];
		paired[numPaired++] = first;
		paired[numPaired++] = second;
		attack = __f98GroupShortWindows(psy->psyChannel[first], psy->cod.psyParam[PSY_SHORT].sampleRate);
		attack |= __f98GroupShortWindows(psy->psyChannel[second], psy->cod.psyParam[PSY_SHORT].sampleRate);
		__f98TransformShortBlocks(psy->psyChannel[first], attack, &psy->config.shortMdct);
		__f98TransformShortBlocks(psy->psyChannel[second], attack, &psy->config.shortMdct);
	}
	for (channel = 0; channel < psy->numChannels; channel++) {
		unpaired = 1;
		for (k = 0; k < numPaired; k++)
			if (paired[k] == channel)
				unpaired = 0;
		if (!unpaired)
			continue;
		chan = psy->psyChannel[channel];
		if (chan->longOnly) {
			chan->nextBlockType = BLOCK_LONG;
		} else {
			attack = __f98GroupShortWindows(chan, psy->cod.psyParam[PSY_SHORT].sampleRate);
			__f98TransformShortBlocks(chan, attack, &psy->config.shortMdct);
		}
	}
	for (channel = 0; channel < psy->numChannels; channel++)
		psy->blockType[channel] = psy->psyChannel[channel]->nextBlockType;
	for (k = 0; k < psy->numPairs; k++)
		if (psy->pair[k].syncBlockSwitching == 1)
			__f98SyncBlockSwitching(psy->psyChannel, &psy->pair[k].commonWindow, psy->pair[k].channel,
						psy->blockType);
	for (channel = 0; channel < psy->numChannels; channel++)
		if (!psy->psyChannel[channel]->longOnly)
			psy->psyChannel[channel]->switchControl->attack = psy->blockType[channel];

	for (channel = 0; channel < psy->numChannels; channel++) {
		chan = psy->psyChannel[channel];
		__f98TransformLongBlock(chan, psy->blockType[channel], &psy->config.longMdct);
		__f98GetPsySpectrum(psy->spectrum[channel], chan, psy->frameLength, psy->blockType[channel]);
		if (psy->tns[channel] != NULL) {
			if (chan->attackRatio > PSY_TNS_MIN_ATTACK_RATIO && psy->blockType[channel] != BLOCK_SHORT)
				__f98TnsDetect(&psy->tnsConfig, psy->tns[channel], psy->spectrum[channel]->spectrum,
					       psy->config.cb.longCb.offset, psy->config.cb.longCb.numCb,
					       psy->config.spread[PSY_LONG].sfbOffset,
					       psy->config.spread[PSY_LONG].sfbCount,
					       (SceInt32)psy->config.param[PSY_LONG].sampleRate, psy->blockType[channel],
					       PSY_TNS_COEF_RESOLUTION);
			else
				psy->tns[channel]->tnsActive = 0;
		}
		__f98CalcLineWeights(&psy->thr, chan, psy->blockType[channel]);
		__f98CalcThrChannel(&psy->thr, psy->thrData[channel], chan, psy->tns[channel], psy->blockType[channel]);
		__f98CalcCodChannel(&psy->cod, &values, psy->spectrum[channel]->blockType,
				    psy->spectrum[channel]->spectrum, psy->thrData[channel]->sfbThreshold.longSfb);
		__f98BuildPsyOut(psy->psyOut[channel], &psy->config, 0, chan, &psy->cod, &values, psy->tns[channel],
				 psy->spectrum[channel], psy->frameLength);
		out = psy->psyOut[channel];
		for (index = 0; index < PSY_OUT_MAX_SFB; index++)
			out->sfbPe[index] = 0.0f;
		out->pe = 0.0f;
		for (group = 0; group < out->numGroups; group++) {
			for (band = 0; band < out->maxSfbPerGroup; band++) {
				index = band + out->sfbPerGroup * group;
				ratio = out->sfbEnergy[index] / out->sfbDistortion[index];
				if (ratio <= 1.0f) {
					pe = 0.0f;
					out->sfbPe[index] = 0.0f;
				} else {
					pe = (float)out->sfbWidth[index] * PSY_PE_PER_LOG *
					     naacLogf(NAAC_LOG_E, ratio);
					out->sfbPe[index] = pe;
				}
				out->pe += pe;
			}
		}
	}

	for (k = 0; k < psy->numPairs; k++) {
		pair = &psy->pair[k];
		if (!pair->commonWindow)
			continue;
		first = pair->channel[0];
		second = pair->channel[1];
		msEnabled = pair->msEnabled;
		left = psy->psyOut[first];
		right = psy->psyOut[second];
		maxSfb = left->maxSfbPerGroup;
		left->commonWindow = 1;
		right->commonWindow = 1;
		maxSfb = NAAC_MAX(maxSfb, right->maxSfbPerGroup);
		left->maxSfbPerGroup = maxSfb;
		right->maxSfbPerGroup = maxSfb;
		if (!msEnabled)
			continue;
		__f98AdvanceMSChannel(pair->ms, pair->psyChannel, &psy->thr, pair->thrData, pair->spectrum,
				      msSpectrum[0], msSpectrum[1], msValues, &psy->cod);
		if (pair->ms->midBlockType == BLOCK_SHORT)
			__f98GroupShortSfbValues(pair->psyChannel[0], &psy->cod, &msValues[0], msSpectrum[0],
						 interleaved[0], groupedDistortion[0], groupedEnergy[0],
						 psy->frameLength);
		if (pair->ms->sideBlockType == BLOCK_SHORT)
			__f98GroupShortSfbValues(pair->psyChannel[1], &psy->cod, &msValues[1], msSpectrum[1],
						 interleaved[1], groupedDistortion[1], groupedEnergy[1],
						 psy->frameLength);
		if (pair->ms->midBlockType == BLOCK_SHORT)
			__f98DecideMSStereo(psy->psyOut[pair->channel[0]], psy->psyOut[pair->channel[1]], interleaved[0],
					    groupedDistortion[0], groupedEnergy[0], interleaved[1],
					    groupedDistortion[1], groupedEnergy[1]);
		else
			__f98DecideMSStereo(psy->psyOut[pair->channel[0]], psy->psyOut[pair->channel[1]],
					    msSpectrum[0], msValues[0].distortion[0], msValues[0].energy[0],
					    msSpectrum[1], msValues[1].distortion[0], msValues[1].energy[0]);
		left = psy->msOut[first];
		right = psy->msOut[second];
		maxSfb = NAAC_MAX(left->maxSfbPerGroup, right->maxSfbPerGroup);
		left->maxSfbPerGroup = maxSfb;
		right->maxSfbPerGroup = maxSfb;
	}

	/* the quantizer groups of this frame: a pair without a common window is quantized on its own */
	position = 0;
	for (group = 0; group < psy->map.numQuantGroups; group++) {
		psy->map.quantGroupSize[position] = 0;
		count = 0;
		for (channel = 0; channel < psy->numChannels; channel++) {
			if (psy->map.channelQuantGroup[channel] == psy->map.quantGroup[group] &&
			    (!psy->map.channelInPair[channel] || psy->psyOut[channel]->commonWindow)) {
				psy->map.quantGroupChannel[position + count] = channel;
				count = ++psy->map.quantGroupSize[position];
			}
		}
		position += count;
	}
	for (channel = 0; channel < psy->numChannels; channel++) {
		if (psy->map.channelInPair[channel] && !psy->psyOut[channel]->commonWindow) {
			psy->map.quantGroupChannel[position] = channel;
			psy->map.quantGroupSize[position] = 1;
			position++;
		}
	}
	return 0;
}
