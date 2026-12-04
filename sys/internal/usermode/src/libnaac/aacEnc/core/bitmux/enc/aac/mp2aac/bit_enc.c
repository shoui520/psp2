#include "../../../../../../naac_internal.h"

/* Count exact bits of an individual channel stream prior to writing for cross-verification */
static int32_t naacCountIcsBits(const NaacCodChannel *chan, const NaacPsyParam *param, int32_t commonWindow)
{
	int32_t bits = 8; /* global_gain */
	if (commonWindow == 0) {
		bits += 4; /* ics_reserved_bit + window_sequence + window_shape */
		bits += (chan->blockType == NAAC_SHORT_WINDOW) ? 11 : 7;
	}

	/* Section data RLE bit count */
	int32_t sectBits = (chan->blockType == NAAC_SHORT_WINDOW) ? 3 : 5;
	int32_t escVal = (1 << sectBits) - 1;
	int32_t sfb = 0;
	while (sfb < chan->maxSfb) {
		int32_t cb = chan->codebook[sfb] & 0xF;
		int32_t runLen = 1;
		while (sfb + runLen < chan->maxSfb && (chan->codebook[sfb + runLen] & 0xF) == cb)
			runLen++;
		bits += 4;
		int32_t rem = runLen;
		while (rem >= escVal) {
			bits += sectBits;
			rem -= escVal;
		}
		bits += sectBits;
		sfb += runLen;
	}

	/* Scalefactor data bits */
	bits += naacCountScaleFactorBits(chan);

	/* pulse_data_present + tns_data_present + gain_control_data_present */
	bits += 3;

	/* Spectral data bits */
	if (param != NULL) {
		const int32_t *offsets = (chan->blockType == NAAC_SHORT_WINDOW)
		                         ? param->sfbOffsetShort : param->sfbOffsetLong;
		int32_t numGroups = (chan->blockType == NAAC_SHORT_WINDOW && chan->numWindowGroups > 0)
		                    ? chan->numWindowGroups : 1;
		int32_t winBase = 0;
		for (int32_t grp = 0; grp < numGroups; grp++) {
			int32_t gLen = (chan->blockType == NAAC_SHORT_WINDOW && chan->windowGroupLength[grp] > 0)
			               ? chan->windowGroupLength[grp] : 1;
			for (int32_t band = 0; band < chan->maxSfb; band++) {
				int32_t cb = chan->codebook[band];
				if (cb <= 0 || cb > 11)
					continue;
				for (int32_t w = 0; w < gLen; w++) {
					int32_t baseOff = (winBase + w) * NAAC_SHORT_SAMPLES;
					int32_t startLine = (chan->blockType == NAAC_SHORT_WINDOW)
					                    ? (baseOff + offsets[band]) : offsets[band];
					int32_t endLine = (chan->blockType == NAAC_SHORT_WINDOW)
					                  ? (baseOff + offsets[band + 1]) : offsets[band + 1];
					bits += naacCountSfbHuffmanBits(chan->quantSpectrum, startLine, endLine, cb);
				}
			}
			winBase += gLen;
		}
	}
	return bits;
}

/* Write ISO/IEC 13818-7 Fill Element (FIL) to pad CBR frame up to target bit count */
static void naacWriteFillElement(NaacBitBuffer *bb, int32_t padBits)
{
	if (padBits < 7)
		return;
	int32_t remaining = padBits;
	while (remaining >= 15) {
		int32_t payloadBytes = (remaining - 7) >> 3;
		if (payloadBytes > 270)
			payloadBytes = 270;
		naacBitBufWrite(bb, (uint32_t)NAAC_ELEM_FIL, 3);
		if (payloadBytes < 15) {
			naacBitBufWrite(bb, (uint32_t)payloadBytes, 4);
			for (int32_t i = 0; i < payloadBytes; i++)
				naacBitBufWrite(bb, 0U, 8);
			remaining -= 7 + payloadBytes * 8;
		} else {
			int32_t escCount = payloadBytes - 14;
			if (escCount > 255)
				escCount = 255;
			naacBitBufWrite(bb, 15U, 4);
			naacBitBufWrite(bb, (uint32_t)escCount, 8);
			int32_t actualBytes = escCount + 14;
			for (int32_t i = 0; i < actualBytes - 1; i++)
				naacBitBufWrite(bb, 0U, 8);
			remaining -= 15 + (actualBytes - 1) * 8;
		}
	}
}

/* Write ISO/IEC 13818-7 Program Config Element (PCE) */
static void naacWriteProgramConfigElement(NaacBitBuffer *bb, const NaacProgramConfig *pce, const NaacChannelMap *map)
{
	naacBitBufWrite(bb, (uint32_t)NAAC_ELEM_PCE, 3);
	naacBitBufWrite(bb, (uint32_t)(pce->elementInstanceTag & 0xF), 4);
	naacBitBufWrite(bb, (uint32_t)((pce->objectType - 1) & 3), 2);
	naacBitBufWrite(bb, (uint32_t)(pce->samplingFreqIndex & 0xF), 4);
	naacBitBufWrite(bb, (uint32_t)(map->numFrontElements & 0xF), 4);
	naacBitBufWrite(bb, (uint32_t)(map->numSideElements & 0xF), 4);
	naacBitBufWrite(bb, (uint32_t)(map->numBackElements & 0xF), 4);
	naacBitBufWrite(bb, (uint32_t)(map->numLfeElements & 0x3), 2);
	naacBitBufWrite(bb, (uint32_t)(pce->numAssocData & 0x7), 3);
	naacBitBufWrite(bb, (uint32_t)(pce->numValidCc & 0xF), 4);
	naacBitBufWrite(bb, 0U, 1); /* mono_mixdown_present */
	naacBitBufWrite(bb, 0U, 1); /* stereo_mixdown_present */
	naacBitBufWrite(bb, 0U, 1); /* matrix_mixdown_idx_present */

	for (int32_t e = 0; e < map->numElements; e++) {
		const NaacChannelElement *elem = &map->elements[e];
		if (elem->elementType == NAAC_ELEM_LFE) {
			naacBitBufWrite(bb, (uint32_t)(elem->instanceTag & 0xF), 4);
		} else if (elem->elementType == NAAC_ELEM_SCE || elem->elementType == NAAC_ELEM_CPE) {
			uint32_t isCpe = (elem->elementType == NAAC_ELEM_CPE) ? 1U : 0U;
			naacBitBufWrite(bb, isCpe, 1);
			naacBitBufWrite(bb, (uint32_t)(elem->instanceTag & 0xF), 4);
		}
	}
	byteAlignment(bb);

	const char *comment = (pce->comment != NULL) ? pce->comment : NAAC_DEFAULT_COMMENT;
	int32_t commentLen = 0;
	while (comment[commentLen] != '\0' && commentLen < 255)
		commentLen++;
	naacBitBufWrite(bb, (uint32_t)commentLen, 8);
	for (int32_t i = 0; i < commentLen; i++)
		naacBitBufWrite(bb, (uint32_t)(uint8_t)comment[i], 8);
}

int32_t __f98CreateBitstreamEncoder(NaacBitstreamEncoder *enc, const NaacChannelMap *map,
	int32_t sampleRate, int32_t bitRate, int32_t writeAdts)
{
	if (enc == NULL || map == NULL)
		return NAAC_ERR_INVALID_PARAM;
	if (map->numChannels <= 0 || map->numChannels > NAAC_MAX_CHANNELS)
		return NAAC_ERR_INVALID_PARAM;

	sceClibMemset(enc, 0, sizeof(NaacBitstreamEncoder));
	sceClibMemcpy_safe(&enc->channelMap, map, sizeof(NaacChannelMap));
	return __f98InitFrameInfo(&enc->frameInfo, sampleRate, map->numChannels, bitRate, writeAdts);
}

int32_t __f98WriteBitstream(NaacBitstreamEncoder *enc, NaacBitBuffer *bb, const NaacCodChannel *channels,
	const NaacMsChannel *msChannels, const NaacPsyParam *param)
{
	if (enc == NULL || bb == NULL || channels == NULL)
		return NAAC_ERR_INVALID_PARAM;

	int32_t expectedBits = 0;
	int32_t startBitPos = naacBitBufGetBitCount(bb);
	int32_t cpeIndex = 0;

	/* Emit Program Config Element when channel configuration is custom (> 6 or 7 channels) */
	if (enc->frameInfo.channelConfig == 0) {
		NaacProgramConfig pce;
		if (__f98aacMakeDefinedProgramConfig(&pce, &enc->channelMap, enc->frameInfo.sampleRateIndex) == NAAC_OK)
			naacWriteProgramConfigElement(bb, &pce, &enc->channelMap);
		startBitPos = naacBitBufGetBitCount(bb);
	}

	for (int32_t e = 0; e < enc->channelMap.numElements; e++) {
		const NaacChannelElement *elem = &enc->channelMap.elements[e];
		int32_t err = NAAC_OK;
		if (elem->elementType == NAAC_ELEM_SCE) {
			expectedBits += 7 + naacCountIcsBits(&channels[elem->firstChannel], param, 0);
			err = naacWriteSingleChannelElement(bb, &channels[elem->firstChannel], param, elem->instanceTag);
		} else if (elem->elementType == NAAC_ELEM_CPE) {
			const NaacCodChannel *left = &channels[elem->firstChannel];
			const NaacCodChannel *right = &channels[elem->secondChannel];
			const NaacMsChannel *ms = (msChannels != NULL) ? &msChannels[cpeIndex++] : NULL;
			int32_t commonWin = (left->blockType == right->blockType) ? 1 : 0;
			expectedBits += 8;
			if (commonWin != 0) {
				expectedBits += 4 + ((left->blockType == NAAC_SHORT_WINDOW) ? 11 : 7) + 2;
				if (ms != NULL && (ms->msMaskPresent & 3) == 1)
					expectedBits += left->maxSfb;
			}
			expectedBits += naacCountIcsBits(left, param, commonWin);
			expectedBits += naacCountIcsBits(right, param, commonWin);
			err = naacWriteChannelPairElement(bb, left, right, ms, param, elem->instanceTag);
		} else if (elem->elementType == NAAC_ELEM_LFE) {
			if (channels[elem->firstChannel].blockType != NAAC_LONG_WINDOW)
				return NAAC_ERR_INTERNAL;
			expectedBits += 7 + naacCountIcsBits(&channels[elem->firstChannel], param, 0);
			err = naacWriteLfeElement(bb, &channels[elem->firstChannel], param, elem->instanceTag);
		} else if (elem->elementType == NAAC_ELEM_CCE) {
			expectedBits += 7;
			err = writeCouplingChannelElement(bb, &channels[elem->firstChannel]);
		} else {
			return NAAC_ERR_INTERNAL;
		}
		if (err != NAAC_OK)
			return err;
	}

	int32_t actualBits = naacBitBufGetBitCount(bb) - startBitPos;
	if (actualBits < 0 || expectedBits < 0)
		return NAAC_ERR_INTERNAL;

	/* Optional CBR Fill Element padding when raw block is smaller than target frame bits */
	int32_t minTargetBits = enc->frameInfo.frameBits - 64;
	if (minTargetBits > actualBits + 32 && enc->frameInfo.writeAdts != 0)
		naacWriteFillElement(bb, (minTargetBits - actualBits) >> 1);

	naacBitBufWrite(bb, (uint32_t)NAAC_ELEM_END, 3);
	byteAlignment(bb);
	enc->totalBitsWritten = naacBitBufGetBitCount(bb);
	return NAAC_OK;
}

int32_t __f98AdvanceBitstreamEncoder(NaacBitstreamEncoder *enc, const NaacCodChannel *channels,
	const NaacMsChannel *msChannels, const NaacPsyParam *param, uint8_t *outBuf, int32_t maxOutBytes, int32_t *outBytes)
{
	if (enc == NULL || channels == NULL || outBuf == NULL || outBytes == NULL)
		return NAAC_ERR_INVALID_PARAM;

	uint8_t rawBlock[8192];
	NaacBitBuffer rawBb;
	naacBitBufInit(&rawBb, rawBlock, (int32_t)sizeof(rawBlock));

	int32_t err = __f98WriteBitstream(enc, &rawBb, channels, msChannels, param);
	if (err != NAAC_OK)
		return err;

	int32_t rawBytes = (naacBitBufGetBitCount(&rawBb) + 7) >> 3;
	int32_t headerBytes = (enc->frameInfo.writeAdts != 0) ? 7 : 0;
	if (rawBytes + headerBytes > maxOutBytes || rawBytes + headerBytes > 8191)
		return NAAC_ERR_INTERNAL;

	if (enc->frameInfo.writeAdts == 1) {
		NaacBitBuffer hdrBb;
		naacBitBufInit(&hdrBb, outBuf, 7);
		err = __f98encodeADTSHeader(&hdrBb, &enc->frameInfo, rawBytes);
		if (err != NAAC_OK)
			return err;
		sceClibMemcpy_safe(outBuf + 7, rawBlock, (size_t)rawBytes);
		*outBytes = rawBytes + 7;
	} else if (enc->frameInfo.writeAdts == 2) {
		NaacBitBuffer adifBb;
		naacBitBufInit(&adifBb, outBuf, maxOutBytes);
		err = naacWriteAdifHeader(&adifBb, &enc->frameInfo, &enc->channelMap, NAAC_DEFAULT_COMMENT);
		if (err != NAAC_OK)
			return err;
		int32_t hdrLen = (naacBitBufGetBitCount(&adifBb) + 7) >> 3;
		if (hdrLen + rawBytes > maxOutBytes)
			return NAAC_ERR_INTERNAL;
		sceClibMemcpy_safe(outBuf + hdrLen, rawBlock, (size_t)rawBytes);
		*outBytes = hdrLen + rawBytes;
	} else if (enc->frameInfo.writeAdts == 3) {
		NaacCoreInfo muxInfo;
		sceClibMemset(&muxInfo, 0, sizeof(muxInfo));
		muxInfo.sampleRate = enc->frameInfo.sampleRate;
		muxInfo.sampleRateIndex = enc->frameInfo.sampleRateIndex;
		muxInfo.numChannels = enc->frameInfo.numChannels;
		muxInfo.bitRate = enc->frameInfo.bitRate;
		muxInfo.audioObjectType = enc->frameInfo.audioObjectType;
		NaacBitBuffer loasBb;
		naacBitBufInit(&loasBb, outBuf, maxOutBytes);
		err = naacWriteLoasLatmFrame(&loasBb, &muxInfo, rawBlock, rawBytes, 1);
		if (err != NAAC_OK)
			return err;
		*outBytes = (naacBitBufGetBitCount(&loasBb) + 7) >> 3;
	} else {
		if (enc->totalBitsWritten == 0 && rawBytes + 32 <= maxOutBytes) {
			NaacTnsData emptyTns;
			sceClibMemset(&emptyTns, 0, sizeof(emptyTns));
			naacWriteTnsBitstream(&rawBb, &emptyTns, NAAC_LONG_WINDOW, 0);
			naacWriteDataStreamElement(&rawBb, 0, (const uint8_t *)NAAC_DEFAULT_COMMENT, 0);
		}
		sceClibMemcpy_safe(outBuf, rawBlock, (size_t)rawBytes);
		*outBytes = rawBytes;
	}

	enc->headerBits = headerBytes * 8;
	return NAAC_OK;
}
