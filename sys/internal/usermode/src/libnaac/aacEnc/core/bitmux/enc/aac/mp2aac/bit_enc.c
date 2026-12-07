/*
 * aacEnc/core/bitmux/enc/aac/mp2aac/bit_enc.c: the AAC bitstream encoder; counts the side information, shares
 * the frame's bits out among the channels and writes the raw data blocks, optionally inside ADTS frames.
 */
#include "naac_front.h"

#define BIT_ENC_FILE	"../../aacEnc/core/bitmux/enc/aac/mp2aac/bit_enc.c"

/* syntactic element ids */
enum { ID_SCE, ID_CPE, ID_CCE, ID_LFE, ID_DSE, ID_PCE, ID_FIL, ID_END };

#define ADTS_HEADER_BITS	56
#define ADTS_CRC_BITS		16
#define ADTS_MAX_FRAME_BYTES	0x2000

#define CRC_POLYNOMIAL		0x8005
#define CRC_MASK		0x8000

/* fixed side information bits */
#define SCE_BITS		18	/* id, tag, global gain, pulse, tns and gain control flags */
#define CPE_BITS		30
#define LFE_BITS		29
#define END_BITS		3
#define ICS_LONG_BITS		11	/* ics_info of a long window */
#define ICS_SHORT_BITS		15
#define ICS_DATA_BITS		11	/* global gain, pulse, tns and gain control flags */
#define LFE_MIN_BITS		230

#define AAC_SAMPLING_FREQUENCY_INDICES	16

/* sampling_frequency_index: 12..15 are reserved */
static const SceInt32 bitEncSamplingFrequency[AAC_SAMPLING_FREQUENCY_INDICES] = {
	96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, -1, -1, -1, -1,
};

/* the bits of tns_data(), without the tns_data_present flag */
static SceInt32 countTnsBits(const TnsData *tns)
{
	const TnsWindowData *win;
	const TnsFilter *filter;
	SceInt32 bits = 0;
	SceInt32 w;
	SceInt32 f;
	SceInt32 i;

	for (w = 0; w < tns->numWindows; w++) {
		win = &tns->window[w];
		if (tns->numWindows == 1)
			bits += 2;
		else
			bits += 1;
		if (win->numFilters <= 0)
			continue;
		bits += 1;
		for (f = 0; f < win->numFilters; f++) {
			filter = &win->filter[f];
			if (tns->numWindows == 1)
				bits += 11;
			else
				bits += 7;
			if (filter->order <= 0)
				continue;
			/* coef_compress: every coefficient fits in one bit less */
			if (win->coefResolution == 4) {
				for (i = 0; i < filter->order; i++) {
					if (filter->index[i] > 3 || filter->index[i] < -4)
						break;
				}
				bits += 2 + (i == filter->order ? 3 : 4) * filter->order;
			} else {
				for (i = 0; i < filter->order; i++) {
					if (filter->index[i] > 1 || filter->index[i] < -2)
						break;
				}
				bits += 2 + (i == filter->order ? 2 : 3) * filter->order;
			}
		}
	}
	return bits;
}

static void writeIndividualChannelStream(SceInt32 commonWindow, SceInt32 channel, const LoopKernel *loop,
					     NaacBitBuf *bb)
{
	encodeGlobalGain(&loop->channel[channel]->best, bb);
	if (!commonWindow)
		encodeIcsInfo(loop->channel[channel], &loop->channel[channel]->best.section, bb);
	encodeSectionData(&loop->channel[channel]->best.section, bb);
	encodeScaleFactorData(&loop->channel[channel]->sfb, &loop->channel[channel]->best.section,
			      &loop->channel[channel]->best, loop->channel[channel]->quantized, bb);
	encodePulseData(bb);
	encodeTnsData(loop->channel[channel]->tns, bb);
	encodeGainControlData(bb);
	encodeSpectralData(&loop->channel[channel]->sfb, &loop->channel[channel]->best.section,
			   loop->channel[channel]->quantized, bb);
}

SceInt32 __f98CreateBitstreamEncoder(struct NaacHeaderState *state, NaacBitstreamEncoder **result, PsyConfig *config,
				     NaacWork *memory, SceInt32 sampleRate, SceInt32 bitRate,
				     SceInt32 frameLength, SceInt32 reservedBits, SceInt32 profile,
				     const NaacChannelMapping *mapping, SceInt32 streamType, SceInt32 adts,
				     SceInt32 protection, SceUInt32 originalCopy, SceUInt32 home)
{
	NaacBitstreamEncoder *encoder;
	SceInt32 numChannels;
	SceInt32 numElements;
	SceInt32 numLfe;
	SceInt32 ret;
	SceInt32 i;

	numChannels = mapping->channelConfig;
	if (numChannels > LOOP_MAX_CHANNELS) {
		ret = __f98ReportError(BIT_ENC_FILE, 218, "__f98CreateBitstreamEncoder", "number of channels too large");
		goto error;
	}
	encoder = &memory->bitstream;
	*result = encoder;
	if (encoder == NULL) {
		ret = __f98ReportError(BIT_ENC_FILE, 229, "__f98CreateBitstreamEncoder", "out of memory");
		goto error;
	}
	encoder->config = config;
	encoder->streamType = streamType;
	encoder->sampleRate = sampleRate;
	encoder->bitresAdjust = 0;
	encoder->equalDistribution = 0;
	encoder->samplingFrequencyIndex = -1;
	for (i = 0; i < AAC_SAMPLING_FREQUENCY_INDICES; i++) {
		if (sampleRate == bitEncSamplingFrequency[i]) {
			(*result)->samplingFrequencyIndex = i;
			break;
		}
	}
	encoder = *result;
	if (encoder->samplingFrequencyIndex == -1) {
		ret = __f98ReportError(BIT_ENC_FILE, 249, "__f98CreateBitstreamEncoder", "invalid sample rate");
		goto error;
	}
	encoder->reservedBits = reservedBits;
	encoder->bitresAdjust = 1;
	encoder->equalDistribution = state->lowpassDisabled;
	encoder->numChannels = numChannels;
	encoder->mapping = *mapping;
	encoder->mapping.elements = memory->bitstreamMapping.element;
	numElements = mapping->numElements;
	for (i = 0; i < numElements; i++)
		encoder->mapping.elements[i] = &memory->bitstreamMapping.storage[i];
	if (encoder->mapping.elements[0] == NULL) {
		ret = __f98ReportError(BIT_ENC_FILE, 317, "__f98CreateBitstreamEncoder", "out of memory");
		goto error;
	}
	numLfe = 0;
	for (i = 0; i < numElements; i++) {
		*encoder->mapping.elements[i] = *mapping->elements[i];
		if (encoder->mapping.elements[i]->type == NAAC_ELEMENT_LFE)
			numLfe++;
	}
	(*result)->frame = &memory->bitFrame;
	ret = __f98InitFrameInfo(state, &(*result)->frame, bitRate, bitRate, numChannels, numChannels, sampleRate,
				 frameLength, encoder->streamType, numLfe);
	if (ret != 0)
		goto error;
	numChannels = encoder->numChannels;
	(*result)->adts = adts;
	(*result)->numRawBlocks = 1;
	(*result)->blockCount = 0;
	(*result)->profile = profile;
	(*result)->protection = protection;
	(*result)->originalCopy = originalCopy;
	(*result)->home = home;
	(*result)->bitBuf = naacGetBitBuffer(memory, NAAC_BITBUF_FRAME, BIT_FRAME_MAX_CHANNEL_BITS * numChannels + 1000);
	if ((*result)->bitBuf == NULL) {
		ret = __f98ReportError(BIT_ENC_FILE, 407, "__f98CreateBitstreamEncoder", "out of memory");
		goto error;
	}
	naacBitBufSetCrcLength((*result)->bitBuf, (*result)->protection);
	naacBitBufSetCrcPolynomial((*result)->bitBuf, CRC_POLYNOMIAL, CRC_MASK);
	naacBitBufSetCrcRegister((*result)->bitBuf, 0);
	return ret;

error:
	*result = NULL;
	return ret;
}

/* ics_info() bits of the channels, the last first */
static inline void countIcsInfoBits(NaacBitstreamEncoder *encoder, PsyOutChannel *const *psyOut, const SceInt32 *channel,
			     SceInt32 numChannels)
{
	const PsyOutChannel *out;
	const NaacPredictionInfo *prediction;
	SceInt32 i;

	for (i = numChannels - 1; i >= 0; i--) {
		out = psyOut[channel[i]];
		prediction = out->prediction;
		switch (encoder->blockType[channel[i]]) {
		case BLOCK_LONG:
		case BLOCK_LONG_START:
		case BLOCK_LONG_STOP:
			encoder->sideInfoBits += ICS_LONG_BITS;
			if (prediction != NULL && prediction->present) {
				encoder->sideInfoBits += 1;
				if (prediction->reset)
					encoder->sideInfoBits += 5;
				encoder->sideInfoBits += NAAC_MIN(out->maxSfbPerGroup, prediction->maxSfb);
			}
			break;
		case BLOCK_SHORT:
			encoder->sideInfoBits += ICS_SHORT_BITS;
			break;
		}
	}
}

static SceInt32 countTnsDataBits(const PsyOutChannel *out)
{
	if (out->tns == NULL || out->tns->tnsActive == 0)
		return 0;
	return countTnsBits(out->tns);
}

/* the ms_mask bits: none when every band or no band is coded M/S */
static SceInt32 countMsMaskBits(const PsyOutChannel *out)
{
	SceInt32 allOn = 1;
	SceInt32 allOff = 1;
	SceInt32 bits = 0;
	SceInt32 group;
	SceInt32 sfb;

	for (group = 0; group < out->sfbCount; group += out->sfbPerGroup) {
		for (sfb = 0; sfb < out->maxSfbPerGroup; sfb++) {
			if (out->msUsed[group + sfb] & NAAC_MS_ON)
				allOff = 0;
			else
				allOn = 0;
		}
		bits += out->maxSfbPerGroup;
	}
	if (allOn || allOff)
		bits = 0;
	return bits;
}

/* the coupling channel element's own bits before its individual channel stream */
static SceInt32 countCouplingBits(const NaacCouplingElement *coupling)
{
	const NaacCoupledElement *coupled;
	SceInt32 bits = 8;
	SceInt32 c;

	for (c = 0; c < coupling->numCoupled; c++) {
		if (coupling->coupled[c].element->type == NAAC_ELEMENT_CPE)
			bits += 7;
		else
			bits += 5;
	}
	bits += 4;
	for (c = 0; c < coupling->numCoupled; c++) {
		coupled = &coupling->coupled[c];
		if (c > 0) {
			if (!coupling->indSwitch)
				bits++;
			bits += huffLtabScf[coupled->gain[0] + AAC_SF_DELTA_LAV];
		}
		if (coupled->element->type == NAAC_ELEMENT_CPE) {
			if (!coupling->indSwitch)
				bits++;
			bits += huffLtabScf[coupled->gain[1] + AAC_SF_DELTA_LAV];
		}
	}
	return bits;
}

SceInt32 __f98AdvanceBitstreamEncoder(NaacBitstreamEncoder *encoder, PsyOutChannel *const *psyOut,
				      const ElementMap *map, const BlockType *blockType, SceInt32 ancillaryBits,
				      SceInt32 *targetBits, const NaacCoreHeader *header, SceInt32 maxFrameBits)
{
	const NaacElementInfo *element;
	PsyOutChannel *out;
	SceInt32 channel[2];
	SceInt32 maxBits;
	SceInt32 grantBits;
	SceInt32 lfeBits;
	SceInt32 lfeChannel;
	SceInt32 divisor;
	SceInt32 limit;
	SceInt32 total;
	SceInt32 bits;
	SceInt32 count;
	SceInt32 first;
	float factor;
	float scale;
	float pe;
	SceInt32 group;
	SceInt32 sfb;
	SceInt32 ch;
	SceInt32 i;

	naacCrcInfo.numRegions = 0;
	memset(naacCrcInfo.region, 0, sizeof(naacCrcInfo.region));

	for (ch = 0; ch < encoder->numChannels; ch++) {
		encoder->blockType[ch] = blockType[ch];
		out = psyOut[ch];
		pe = 0.0f;
		for (group = 0; group < out->numGroups; group++) {
			for (sfb = 0; sfb < out->maxSfbPerGroup; sfb++)
				pe += out->sfbPe[out->sfbPerGroup * group + sfb];
		}
		encoder->pe[ch] = pe;
		out->pe = pe;
	}

	encoder->frameBits = __f98GetFrameBits(encoder->frame, &encoder->frameInfo) - ancillaryBits;
	if (encoder->adts && encoder->blockCount == 0)
		encoder->frameBits -= encoder->protection ? ADTS_HEADER_BITS + ADTS_CRC_BITS : ADTS_HEADER_BITS;
	encoder->sideInfoBits = 0;
	if (header->mode)
		encoder->sideInfoBits = 8 * header->size;

	for (i = 0; i < encoder->mapping.numElements; i++) {
		element = encoder->mapping.elements[i];
		switch (element->type) {
		case NAAC_ELEMENT_SCE:
			channel[0] = element->single.channel;
			encoder->sideInfoBits += SCE_BITS;
			encoder->sideInfoBits += countTnsDataBits(psyOut[channel[0]]);
			countIcsInfoBits(encoder, psyOut, channel, 1);
			break;
		case NAAC_ELEMENT_CPE:
			channel[0] = element->pair.channel[0];
			channel[1] = element->pair.channel[1];
			encoder->sideInfoBits += CPE_BITS;
			encoder->sideInfoBits += countTnsDataBits(psyOut[channel[0]]);
			encoder->sideInfoBits += countTnsDataBits(psyOut[channel[1]]);
			if (psyOut[channel[0]]->commonWindow && psyOut[channel[1]]->commonWindow) {
				encoder->sideInfoBits += 2;
				encoder->sideInfoBits += countMsMaskBits(psyOut[channel[0]]);
				countIcsInfoBits(encoder, psyOut, channel, 1);
			} else {
				countIcsInfoBits(encoder, psyOut, channel, 2);
			}
			break;
		case NAAC_ELEMENT_CCE:
			channel[0] = element->coupling.channel;
			encoder->sideInfoBits += 3 + countCouplingBits(&element->coupling) + ICS_DATA_BITS;
			encoder->sideInfoBits += countTnsDataBits(psyOut[channel[0]]);
			countIcsInfoBits(encoder, psyOut, channel, 1);
			break;
		case NAAC_ELEMENT_LFE:
			channel[0] = element->single.channel;
			if (encoder->blockType[channel[0]] != BLOCK_LONG)
				return __f98ReportError(BIT_ENC_FILE, 736, "__f98AdvanceBitstreamEncoder",
							"encoder error: LFE must be long window");
			encoder->sideInfoBits += LFE_BITS;
			break;
		default:
			return __f98ReportError(BIT_ENC_FILE, 792, "__f98AdvanceBitstreamEncoder", "unknown element type");
		}
	}

	encoder->sideInfoBits += END_BITS;
	maxBits = maxFrameBits - encoder->sideInfoBits - encoder->reservedBits;
	encoder->availableBits = encoder->frameBits - encoder->sideInfoBits - encoder->reservedBits;
	if (encoder->availableBits <= 0)
		return __f98ReportError(BIT_ENC_FILE, 822, "__f98AdvanceBitstreamEncoder", "available Bits < 0");

	if (encoder->equalDistribution == 1) {
		for (ch = 0; ch < encoder->numChannels; ch++)
			encoder->bitFactor[ch] = 1.0f;
	} else {
		for (group = 0; group < encoder->numChannels; group += map->quantGroupSize[group]) {
			count = map->quantGroupSize[group];
			first = encoder->blockType[map->quantGroupChannel[group]];
			pe = encoder->pe[map->quantGroupChannel[group]];
			for (i = 1; i < count; i++) {
				if (encoder->blockType[map->quantGroupChannel[group + i]] != first)
					return __f98ReportError(BIT_ENC_FILE, 856, "__f98AdvanceBitstreamEncoder",
								"blockType mismatch");
				pe += encoder->pe[map->quantGroupChannel[group + i]];
			}
			factor = __f98CalcBitresFactor(encoder->frameInfo.reservoirBits, encoder->frameInfo.maxReservoirBits,
						       &encoder->config->param[PSY_LONG].thrParam,
						       &encoder->config->param[PSY_SHORT].thrParam, first,
						       encoder->bitresAdjust,
						       (float)count * ((float)encoder->sideInfoBits * 0.75f) /
						       (float)encoder->numChannels + pe / (float)count);
			for (i = 0; i < count; i++)
				encoder->bitFactor[map->quantGroupChannel[group + i]] = factor;
		}
	}

	lfeBits = 0;
	lfeChannel = -1;
	divisor = encoder->numChannels;
	if (encoder->numChannels == 6 || encoder->numChannels == 8) {
		bits = encoder->availableBits / encoder->numChannels;
		lfeBits = bits / 10;
		if (lfeBits < LFE_MIN_BITS)
			lfeBits = NAAC_MIN(bits, LFE_MIN_BITS);
		divisor = encoder->numChannels - 1;
		for (i = 0; i < encoder->mapping.numElements; i++) {
			element = encoder->mapping.elements[i];
			if (element->type == NAAC_ELEMENT_LFE) {
				lfeChannel = element->single.channel;
				encoder->targetBits[lfeChannel] = lfeBits;
			}
		}
	}

	total = lfeBits;
	grantBits = NAAC_MIN(encoder->availableBits, maxBits) - lfeBits;
	for (ch = 0; ch < encoder->numChannels; ch++) {
		if (ch == lfeChannel)
			continue;
		if (encoder->equalDistribution == 1) {
			bits = grantBits;
			limit = encoder->availableBits + encoder->frameInfo.reservoirBits;
			if (limit >= maxBits)
				limit = maxBits;
		} else {
			bits = (SceInt32)((float)encoder->availableBits * encoder->bitFactor[ch]);
			limit = encoder->availableBits + encoder->frameInfo.reservoirBits;
			if (limit >= maxBits)
				limit = maxBits;
			bits = NAAC_MIN(bits, limit) - lfeBits;
		}
		encoder->targetBits[ch] = bits / divisor;
		total += encoder->targetBits[ch];
	}

	if (total > limit) {
		scale = (float)limit / (float)total;
		total = 0;
		for (ch = 0; ch < encoder->numChannels; ch++) {
			encoder->targetBits[ch] = (SceInt32)((float)encoder->targetBits[ch] * scale);
			total += encoder->targetBits[ch];
		}
		if (total > limit)
			return __f98ReportError(BIT_ENC_FILE, 1077, "__f98AdvanceBitstreamEncoder", "granted bits overflow");
	}

	for (ch = 0; ch < encoder->numChannels; ch++)
		targetBits[ch] = encoder->targetBits[ch];
	return 0;
}

/* fill elements of 7 + 8 * n bits each; returns the bits written */
static SceInt32 writeFillElement(SceInt32 fillBits, NaacBitBuf *bb)
{
	SceInt32 remaining = fillBits;
	SceInt32 count;
	SceInt32 escape;
	SceInt32 i;

	while (remaining >= 7) {
		count = NAAC_MIN((remaining - 7) / 8, 15);
		naacBitBufWrite(bb, ID_FIL, 3);
		naacBitBufWrite(bb, count, 4);
		remaining -= 7;
		if (count == 15) {
			escape = NAAC_MIN(remaining / 8 - 15, 255);
			naacBitBufWrite(bb, escape, 8);
			remaining -= 8;
			count += escape - 1;
		}
		for (i = 0; i < count; i++) {
			naacBitBufWrite(bb, 0, 8);
			remaining -= 8;
		}
	}
	return fillBits - remaining;
}

static SceInt32 byteAlignment(SceInt32 alignBits, NaacBitBuf *bb)
{
	if (alignBits > 7)
		return __f98ReportError(BIT_ENC_FILE, 1529, "byteAlignment", "alignment bits >= 8");
	naacBitBufWrite(bb, 0, alignBits);
	return 0;
}

static inline SceInt32 writeSingleChannelElement(SceInt32 id, SceInt32 instanceTag, SceInt32 channel, const LoopKernel *loop,
					  NaacBitBuf *bb)
{
	SceInt32 region;

	naacBitBufWrite(bb, id, 3);
	naacCrcInfo.region[naacCrcInfo.numRegions].start = bb->writePos;
	naacBitBufWrite(bb, instanceTag, 4);
	writeIndividualChannelStream(0, channel, loop, bb);
	region = naacCrcInfo.numRegions++;
	naacCrcInfo.region[region].end = bb->writePos;
	naacCrcInfo.region[region].type = NAAC_CRC_REGION_LONG;
	return 0;
}

static SceInt32 writeChannelPairElement(SceInt32 instanceTag, SceInt32 channel, const LoopKernel *loop,
					NaacBitBuf *bb)
{
	const QuantChannel *left = loop->channel[channel];
	SceInt32 commonWindow = left->commonWindow;
	SceInt32 region;

	if (commonWindow != loop->channel[channel + 1]->commonWindow)
		return __f98ReportError(BIT_ENC_FILE, 1815, "__f98WriteBitstream", "commonWindow mismatch");
	naacBitBufWrite(bb, ID_CPE, 3);
	naacCrcInfo.region[naacCrcInfo.numRegions].start = bb->writePos;
	naacBitBufWrite(bb, instanceTag, 4);
	naacBitBufWrite(bb, commonWindow, 1);
	if (commonWindow) {
		encodeIcsInfo(left, &left->best.section, bb);
		encodeMSInfo(left->sfbCount, left->sfbPerGroup, left->maxSfbPerGroup, left->msUsed, bb, 0);
	}
	writeIndividualChannelStream(commonWindow, channel, loop, bb);
	naacCrcInfo.region[naacCrcInfo.numRegions + 1].start = bb->writePos;
	writeIndividualChannelStream(commonWindow, channel + 1, loop, bb);
	region = naacCrcInfo.numRegions;
	naacCrcInfo.numRegions += 2;
	naacCrcInfo.region[region].end = bb->writePos;
	naacCrcInfo.region[region].type = NAAC_CRC_REGION_LONG;
	naacCrcInfo.region[region + 1].end = bb->writePos;
	naacCrcInfo.region[region + 1].type = NAAC_CRC_REGION_SHORT;
	return 0;
}

static SceInt32 writeCouplingChannelElement(const NaacCouplingElement *coupling, SceInt32 channel,
					    const LoopKernel *loop, NaacBitBuf *bb)
{
	const NaacCoupledElement *coupled;
	SceInt32 blockType;
	SceInt32 c;

	naacBitBufStartCrc(bb, 128);
	blockType = loop->channel[channel]->blockType;
	naacBitBufWrite(bb, ID_CCE, 3);
	naacBitBufWrite(bb, coupling->instanceTag, 4);
	naacBitBufWrite(bb, coupling->indSwitch != 0, 1);
	naacBitBufWrite(bb, coupling->numCoupled - 1, 3);
	for (c = 0; c < coupling->numCoupled; c++) {
		coupled = &coupling->coupled[c];
		if (coupled->element->type == NAAC_ELEMENT_CPE) {
			naacBitBufWrite(bb, 1, 1);
			naacBitBufWrite(bb, coupled->element->single.instanceTag, 4);
			naacBitBufWrite(bb, 1, 1);
			naacBitBufWrite(bb, 1, 1);
		} else {
			naacBitBufWrite(bb, 0, 1);
			naacBitBufWrite(bb, coupled->element->single.instanceTag, 4);
		}
	}
	naacBitBufWrite(bb, coupling->domain != 0, 1);
	naacBitBufWrite(bb, coupling->gainSign != 0, 1);
	naacBitBufWrite(bb, coupling->gainScale, 2);
	writeIndividualChannelStream(0, channel, loop, bb);
	for (c = 0; c < coupling->numCoupled; c++) {
		coupled = &coupling->coupled[c];
		if (c > 0) {
			if (!coupling->indSwitch)
				naacBitBufWrite(bb, 1, 1);
			naacBitBufWrite(bb, huffCtabScf[coupled->gain[0] + AAC_SF_DELTA_LAV],
					huffLtabScf[coupled->gain[0] + AAC_SF_DELTA_LAV]);
		}
		if (coupled->element->type == NAAC_ELEMENT_CPE) {
			if (!coupling->indSwitch) {
				if (blockType != loop->channel[coupled->element->pair.channel[0]]->blockType ||
				    blockType != loop->channel[coupled->element->pair.channel[1]]->blockType)
					return __f98ReportError(BIT_ENC_FILE, 1336, "writeCouplingChannelElement",
								"dependent coupling channel has blocktype different from target");
				naacBitBufWrite(bb, 1, 1);
			}
			naacBitBufWrite(bb, huffCtabScf[coupled->gain[1] + AAC_SF_DELTA_LAV],
					huffLtabScf[coupled->gain[1] + AAC_SF_DELTA_LAV]);
		}
	}
	naacBitBufFlushCrc(bb);
	return 0;
}

SceInt32 __f98WriteBitstream(NaacBitstreamEncoder *encoder, const LoopKernel *loop, NaacBitBuf *copyright,
			     SceInt32 *written, SceUInt8 *out, const NaacCoreHeader *header, SceInt32 mode,
			     NaacWork *work)
{
	const NaacElementInfo *element;
	SceInt32 headerBits;
	SceInt32 copyrightStart;
	SceInt32 startBits;
	SceInt32 frameBytes;
	SceInt32 numBytes;
	SceInt32 used;
	SceInt32 channel;
	SceInt32 ret;
	SceInt32 i;

	if (mode == 2) {
		encoder->bitBuf->readPos = 0;
		encoder->bitBuf->writePos = 0;
	}
	*written = 0;
	headerBits = encoder->protection ? ADTS_HEADER_BITS + ADTS_CRC_BITS : ADTS_HEADER_BITS;
	if (encoder->numChannels != loop->numChannels)
		return __f98ReportError(BIT_ENC_FILE, 1587, "__f98WriteBitstream", "wrong no of channels");
	if (encoder->blockCount == 0)
		encoder->bufferFullness = encoder->frameInfo.reservoirBits / 32;

	used = 0;
	for (i = 0; i < loop->numChannels; i++)
		used += loop->channel[i]->usedBits;
	encoder->usedBits = used;
	if (encoder->equalDistribution == 1) {
		__f98UpdateBitReservoir(encoder->frame, 0);
		encoder->fillBits = encoder->availableBits - encoder->usedBits;
	} else {
		encoder->fillBits = __f98UpdateBitReservoir(encoder->frame, encoder->availableBits - used);
	}

	copyrightStart = 0;
	if (encoder->adts && encoder->blockCount == 0) {
		encoder->headerStart = naacBitBufGetValidBits(encoder->bitBuf);
		naacBitBufStartCrc(encoder->bitBuf, ADTS_HEADER_BITS);
		if (copyright != NULL) {
			if (naacBitBufGetValidBits(copyright) <= 0) {
				naacBitBufWindRead(copyright, -72);
				copyrightStart = 1;
			}
			if (naacBitBufGetValidBits(copyright) == 72)
				copyrightStart = 1;
		}
		ret = __f98encodeADTSHeader(encoder->bitBuf, 0, encoder->numRawBlocks, encoder->bufferFullness,
					    encoder->profile, encoder->mapping.numChannelsEff,
					    encoder->samplingFrequencyIndex, encoder->protection,
					    naacBitBufGetCrcRegister(encoder->bitBuf), 0, encoder->originalCopy, encoder->home,
					    copyrightStart, copyright, 0, &encoder->mapping, 0, work);
		if (ret != 0)
			return ret;
	}

	startBits = naacBitBufGetValidBits(encoder->bitBuf);
	if (header->mode) {
		naacBitBufStartCrc(encoder->bitBuf, 8 * header->size);
		for (i = 0; i < header->size; i++)
			naacBitBufWrite(encoder->bitBuf, header->data[i], 8);
		naacBitBufFlushCrc(encoder->bitBuf);
	}

	if ((SceUInt32)(encoder->streamType - 3) > 1)
		return __f98ReportError(BIT_ENC_FILE, 1843, "__f98WriteBitstream", "wrong AAC stream type");

	channel = 0;
	for (i = 0; i < encoder->mapping.numElements; i++) {
		element = encoder->mapping.elements[i];
		switch (element->type) {
		case NAAC_ELEMENT_SCE:
			writeSingleChannelElement(ID_SCE, element->single.instanceTag, channel, loop, encoder->bitBuf);
			channel++;
			break;
		case NAAC_ELEMENT_CPE:
			ret = writeChannelPairElement(element->pair.instanceTag, channel, loop, encoder->bitBuf);
			if (ret != 0)
				return ret;
			channel += 2;
			break;
		case NAAC_ELEMENT_CCE:
			ret = writeCouplingChannelElement(&element->coupling, channel, loop, encoder->bitBuf);
			if (ret != 0)
				return ret;
			channel++;
			break;
		case NAAC_ELEMENT_LFE:
			writeSingleChannelElement(ID_LFE, element->single.instanceTag, channel, loop, encoder->bitBuf);
			channel++;
			break;
		default:
			return __f98ReportError(BIT_ENC_FILE, 1835, "__f98WriteBitstream", "unknown element type");
		}
	}

	encoder->writtenFillBits = writeFillElement(encoder->fillBits, encoder->bitBuf);
	naacBitBufWrite(encoder->bitBuf, ID_END, 3);
	encoder->alignBits = encoder->fillBits - encoder->writtenFillBits;
	ret = byteAlignment(encoder->alignBits, encoder->bitBuf);
	if (ret != 0)
		return ret;
	if (encoder->usedBits + encoder->sideInfoBits + encoder->fillBits !=
	    naacBitBufGetValidBits(encoder->bitBuf) - startBits)
		return __f98ReportError(BIT_ENC_FILE, 1879, "__f98WriteBitstream", "no of counted and calculated Bits differ");

	if (encoder->adts) {
		encoder->blockCount++;
		if (encoder->blockCount == encoder->numRawBlocks) {
			frameBytes = (naacBitBufGetValidBits(encoder->bitBuf) - encoder->headerStart) / 8;
			if (frameBytes >= ADTS_MAX_FRAME_BYTES)
				return __f98ReportError(BIT_ENC_FILE, 1893, "__f98WriteBitstream",
							"too much raw data for ADTS frame");
			naacBitBufWindWrite(encoder->bitBuf, -8 * frameBytes);
			if (copyright != NULL)
				naacBitBufWindRead(copyright, -1);
			encoder->bufferFullness = encoder->frame->reservoirBits / 32 / loop->numChannels;
			ret = __f98encodeADTSHeader(encoder->bitBuf, frameBytes, encoder->numRawBlocks,
						    encoder->bufferFullness, encoder->profile,
						    encoder->mapping.numChannelsEff, encoder->samplingFrequencyIndex,
						    encoder->protection, 0xff, 0, encoder->originalCopy, encoder->home,
						    copyrightStart, copyright, 1, &encoder->mapping, frameBytes, work);
			if (ret != 0)
				return ret;
			naacBitBufWindWrite(encoder->bitBuf, 8 * frameBytes - headerBits);
			encoder->blockCount = 0;
		}
	}
	if (encoder->blockCount != 0)
		return 0;

	numBytes = naacBitBufGetValidBits(encoder->bitBuf) / 8;
	for (i = 0; i < numBytes; i++)
		out[i] = naacBitBufRead(encoder->bitBuf, 8);
	*written = numBytes;
	return 0;
}

NaacBitBuf *__f98GetBitstreamBitBuffer(NaacBitstreamEncoder *encoder)
{
	return encoder->bitBuf;
}
