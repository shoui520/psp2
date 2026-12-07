/*
 * aacEnc/wrappers/enc/aac/cm_utils.c: the channel mapping, the AAC elements that code a channel configuration.
 */
#include "naac_front.h"

#define CM_UTILS_FILE	"../../aacEnc/wrappers/enc/aac/cm_utils.c"

/* the AAC channelConfiguration for each channel count */
static const SceInt32 naacChannelConfiguration[9] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };

static inline void naacSetSingle(NaacElementInfo *element, SceInt32 tag, SceInt32 group, SceInt32 tns,
				 SceInt32 rate, SceInt32 ms)
{
	element->single.type = NAAC_ELEMENT_SCE;
	element->single.instanceTag = tag;
	element->single.quantGroup = group;
	element->single.encodeGroup = group;
	element->single.tnsEnabled = tns;
	element->single.rateFlag = rate;
	element->single.msFlag = ms;
}

static inline void naacSetPair(NaacElementInfo *element, SceInt32 tag, SceInt32 group, SceInt32 firstChannel,
			       SceInt32 secondChannel, SceInt32 is, SceInt32 tns, SceInt32 rate, SceInt32 ms)
{
	element->pair.type = NAAC_ELEMENT_CPE;
	element->pair.instanceTag = tag;
	element->pair.quantGroup[0] = group;
	element->pair.quantGroup[1] = group;
	element->pair.encodeGroup[0] = firstChannel;
	element->pair.encodeGroup[1] = secondChannel;
	element->pair.commonWindowMode = PSY_COMMON_WINDOW_SYNC;
	element->pair.msEnabled = is;
	element->pair.tnsEnabled[0] = tns;
	element->pair.tnsEnabled[1] = tns;
	element->pair.rateFlag[0] = rate;
	element->pair.rateFlag[1] = rate;
	element->pair.msFlag[0] = ms;
	element->pair.msFlag[1] = ms;
}

void __f98aacReleaseChannelMapping(NaacChannelMapping *mapping)
{
	if (mapping != NULL && mapping->elements != NULL) {
		mapping->numElements = 0;
		mapping->elements = NULL;
	}
}

SceInt32 __f98aacInitChannelMappingFromConfiguration(NaacChannelMapping *mapping, NaacWork *memory,
						    SceUInt32 numChannels, SceInt32 constantRate, SceInt32 tns,
						    SceInt32 ms, SceInt32 intensity, SceInt32 dualMono)
{
	SceInt32 config, numElements, channelMode, i, ret;
	SceInt32 tnsFlag, msFlag, rateFlag, isFlag;

	if (mapping == NULL)
		return __f98ReportError(CM_UTILS_FILE, 190, "__f98aacInitChannelMappingFromConfiguration", "null pointer");
	if (numChannels - 1 > 7 || (config = naacChannelConfiguration[numChannels]) == 0) {
		ret = __f98ReportError(CM_UTILS_FILE, 198, "__f98aacInitChannelMappingFromConfiguration",
				       "invalid channel configuration");
		goto error;
	}
	mapping->channelConfig = 0;
	mapping->numElements = 0;
	switch (numChannels) {
	case 2:
		numElements = 2;
		channelMode = 2;
		if (dualMono == 0) {
			numElements = 1;
			channelMode = 1;
		}
		break;
	case 3:
		numElements = 2;
		channelMode = 3;
		break;
	case 4:
		numElements = 3;
		channelMode = 4;
		break;
	case 5:
		numElements = 3;
		channelMode = 6;
		break;
	case 6:
		numElements = 4;
		channelMode = 7;
		break;
	case 7:
		numElements = 5;
		channelMode = 7;
		break;
	case 8:
		numElements = 5;
		channelMode = 5;
		break;
	default:
		numElements = 1;
		channelMode = 0;
		break;
	}
	mapping->elements = memory->mapping.element;
	if (memory->mapping.storage == NULL) {
		ret = __f98ReportError(CM_UTILS_FILE, 250, "__f98aacInitChannelMappingFromConfiguration",
				       "out of memory");
		goto error;
	}
	for (i = 0; i < numElements; i++)
		memory->mapping.element[i] = &memory->mapping.storage[i];
	mapping->channelMode = channelMode;
	mapping->numChannels = numChannels;
	mapping->numChannelsEff = numChannels;
	isFlag = intensity != 0;
	tnsFlag = tns != 0;
	msFlag = ms != 0;
	rateFlag = constantRate != 0;
	mapping->channelConfig = config;
	mapping->numElements = i;

	switch (numChannels) {
	case 2:
		if (dualMono != 0) {
			mapping->numChannelsEff = 0;
			naacSetSingle(&memory->mapping.storage[0], 0, 0, tnsFlag, rateFlag, msFlag);
			naacSetSingle(&memory->mapping.storage[1], 1, 1, tnsFlag, rateFlag, msFlag);
			return 0;
		}
		naacSetPair(&memory->mapping.storage[0], 0, 0, 0, 1, isFlag, tnsFlag, rateFlag, msFlag);
		break;
	case 3:
		naacSetSingle(&memory->mapping.storage[0], 0, 0, tnsFlag, rateFlag, msFlag);
		naacSetPair(&memory->mapping.storage[1], 0, 1, 1, 2, isFlag, tnsFlag, rateFlag, msFlag);
		break;
	case 4:
		naacSetSingle(&memory->mapping.storage[0], 0, 0, tnsFlag, rateFlag, msFlag);
		naacSetPair(&memory->mapping.storage[1], 0, 1, 1, 2, isFlag, tnsFlag, rateFlag, msFlag);
		naacSetSingle(&memory->mapping.storage[2], 1, 2, tnsFlag, rateFlag, msFlag);
		break;
	case 5:
		naacSetSingle(&memory->mapping.storage[0], 0, 0, tnsFlag, rateFlag, msFlag);
		naacSetPair(&memory->mapping.storage[1], 0, 1, 1, 2, isFlag, tnsFlag, rateFlag, msFlag);
		naacSetPair(&memory->mapping.storage[2], 1, 2, 2, 3, isFlag, tnsFlag, rateFlag, msFlag);
		break;
	case 6:
		naacSetSingle(&memory->mapping.storage[0], 0, 0, tnsFlag, rateFlag, msFlag);
		naacSetPair(&memory->mapping.storage[1], 0, 1, 1, 2, isFlag, tnsFlag, rateFlag, msFlag);
		naacSetPair(&memory->mapping.storage[2], 1, 2, 2, 3, isFlag, tnsFlag, rateFlag, msFlag);
		memory->mapping.storage[3].single.type = NAAC_ELEMENT_LFE;
		memory->mapping.storage[3].single.instanceTag = 0;
		memory->mapping.storage[3].single.quantGroup = 3;
		break;
	case 7:
	case 8:
		mapping->numChannelsEff = 7;
		naacSetSingle(&memory->mapping.storage[0], 0, 0, tnsFlag, rateFlag, msFlag);
		naacSetPair(&memory->mapping.storage[1], 0, 1, 1, 2, isFlag, tnsFlag, rateFlag, msFlag);
		naacSetPair(&memory->mapping.storage[2], 1, 2, 2, 3, isFlag, tnsFlag, rateFlag, msFlag);
		naacSetPair(&memory->mapping.storage[3], 2, 3, 3, 4, isFlag, tnsFlag, rateFlag, msFlag);
		memory->mapping.storage[4].single.type = NAAC_ELEMENT_LFE;
		memory->mapping.storage[4].single.instanceTag = 0;
		memory->mapping.storage[4].single.quantGroup = 4;
		break;
	default:
		naacSetSingle(&memory->mapping.storage[0], 0, 0, tnsFlag, rateFlag, msFlag);
		break;
	}
	return 0;

error:
	if (ret != 0)
		__f98aacReleaseChannelMapping(mapping);
	return ret;
}
