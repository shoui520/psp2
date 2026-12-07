/* bit_aac.c: the ADIF, ADTS and program config headers */
#include "naac_front.h"

#define BIT_AAC_FILE "../../aacEnc/core/bitmux/enc/aac/bit_aac.c"

#define ADTS_SYNCWORD		0xfff
#define ADTS_ID_MPEG2		1
#define ADTS_MAX_RAW_BLOCKS	4
#define ID_PCE			5

NaacCrcInfo naacCrcInfo;

#define ADIF_COPYRIGHT_ID_BYTES	9
#define PCE_FIXED_BITS		34	/* element_instance_tag .. matrix_mixdown_idx_present */
#define PCE_MATRIX_MIXDOWN_BITS	3	/* matrix_mixdown_idx and pseudo_surround_enable */

/* adif_header(): the copyright id, the bitrate and one program_config_element per program */
SceInt32 __f98encodeADIFHeader(NaacBitBuf *bb, SceInt32 bitRate, SceInt32 numPce, const NaacProgramConfig *pce,
			       const NaacCopyright *copyright, SceUInt32 originalCopy, SceUInt32 home, SceInt32 *bitsOut,
			       SceUInt32 matrixMixdownIdxPresent, SceUInt32 matrixMixdownIdx,
			       SceUInt32 pseudoSurroundEnable)
{
	SceUInt32 variableRate = (SceUInt32)bitRate >> 31;
	SceInt32 start = naacBitBufGetValidBits(bb);
	int i;

	naacBitBufWrite(bb, 'A', 8);
	naacBitBufWrite(bb, 'D', 8);
	naacBitBufWrite(bb, 'I', 8);
	naacBitBufWrite(bb, 'F', 8);
	naacBitBufWrite(bb, copyright != NULL, 1);
	if (copyright != NULL) {
		for (i = 0; i < ADIF_COPYRIGHT_ID_BYTES; i++)
			naacBitBufWrite(bb, copyright->id[i], 8);
	}
	naacBitBufWrite(bb, originalCopy != 0, 1);
	naacBitBufWrite(bb, home != 0, 1);
	naacBitBufWrite(bb, variableRate, 1);
	naacBitBufWrite(bb, bitRate < 0 ? -bitRate : bitRate, 23);
	naacBitBufWrite(bb, numPce - 1, 4);
	for (i = 0; i < numPce; i++) {
		if (!variableRate)
			naacBitBufWrite(bb, 0, 20);	/* adif_buffer_fullness */
		__f98encodeProgramConfigElement(&pce[i], pce[i].elementInstanceTag, bb, NULL, 0,
						matrixMixdownIdxPresent, matrixMixdownIdx, pseudoSurroundEnable);
	}
	if (bitsOut != NULL)
		*bitsOut = naacBitBufGetValidBits(bb) - start;
	return 0;
}

/* writes the fixed and variable ADTS header; the first pass records the header as a CRC region, the final pass
 * computes the CRC over the frame bytes and writes it */
SceInt32 __f98encodeADTSHeader(NaacBitBuf *bb, SceInt32 frameLength, SceInt32 numBlocks, SceInt32 bufferFullness,
			       SceInt32 profile, SceInt32 channelConfig, SceInt32 samplingFrequencyIndex,
			       SceInt32 protection, SceInt32 crcRegister, SceInt32 privateBit, SceInt32 originalCopy,
			       SceInt32 home, SceInt32 copyrightIdStart, NaacBitBuf *copyrightId, SceInt32 finalPass,
			       const NaacChannelMapping *mapping, SceInt32 frameBytes, NaacWork *work)
{
	int i;

	naacBitBufGetValidBits(bb);
	if (numBlocks < 1 || numBlocks > ADTS_MAX_RAW_BLOCKS)
		return __f98ReportError(BIT_AAC_FILE, 240, "__f98encodeADTSHeader", "wrong number of blocks in frame");
	if (!finalPass)
		naacCrcInfo.region[naacCrcInfo.numRegions].start = bb->writePos;
	naacBitBufWrite(bb, ADTS_SYNCWORD, 12);
	naacBitBufWrite(bb, ADTS_ID_MPEG2, 1);
	naacBitBufWrite(bb, 0, 2);
	naacBitBufWrite(bb, protection == 0, 1);
	naacBitBufWrite(bb, profile, 2);
	naacBitBufWrite(bb, samplingFrequencyIndex, 4);
	naacBitBufWrite(bb, privateBit != 0, 1);
	naacBitBufWrite(bb, channelConfig, 3);
	naacBitBufWrite(bb, originalCopy != 0, 1);
	naacBitBufWrite(bb, home != 0, 1);
	if (copyrightId != NULL) {
		naacBitBufWrite(bb, naacBitBufRead(copyrightId, 1), 1);
		naacBitBufWrite(bb, copyrightIdStart != 0, 1);
	} else {
		naacBitBufWrite(bb, 0, 2);
	}
	naacBitBufWrite(bb, frameLength, 13);
	naacBitBufWrite(bb, bufferFullness, 11);
	naacBitBufWrite(bb, numBlocks - 1, 2);
	if (finalPass) {
		for (i = 0; i < frameBytes; i++)
			work->crcFrame[i] = naacBitBufRead(bb, 8);
		bb->readPos = 0;
		naacCalcCrc(work->crcFrame, frameBytes, &naacCrcInfo);
	} else {
		i = naacCrcInfo.numRegions++;
		naacCrcInfo.region[i].end = bb->writePos;
		naacCrcInfo.region[i].type = NAAC_CRC_REGION_BYTES;
	}
	if (protection)
		naacBitBufWrite(bb, naacCrcInfo.crc, 16);
	naacBitBufGetValidBits(bb);
	return 0;
}

static inline SceInt32 commentLength(const SceChar8 *comment)
{
	SceInt32 length = 0;

	if (comment == NULL)
		return 0;
	while (comment[length] != 0)
		length++;
	return length;
}

/* a matrix mixdown is only signalled for the 3/2 layout: SCE + CPE in front, one CPE at the back */
static inline SceInt32 hasMatrixMixdown(const NaacProgramConfig *pce)
{
	return pce->numFront == 2 && pce->front[0]->type != NAAC_ELEMENT_CPE &&
	       pce->front[1]->type == NAAC_ELEMENT_CPE && pce->numSide == 0 && pce->numBack == 1 &&
	       pce->back[0]->type == NAAC_ELEMENT_CPE;
}

/* program_config_element(); the CRC covers the whole element */
inline SceInt32 __f98encodeProgramConfigElement(const NaacProgramConfig *pce, SceInt32 tag, NaacBitBuf *bb,
					 SceInt32 *bitsOut, SceInt32 writeId, SceUInt32 matrixMixdownIdxPresent,
					 SceUInt32 matrixMixdownIdx, SceUInt32 pseudoSurroundEnable)
{
	SceInt32 length = commentLength(pce->comment);
	SceInt32 mixdownBits = hasMatrixMixdown(pce) && matrixMixdownIdxPresent ? PCE_MATRIX_MIXDOWN_BITS : 0;
	SceInt32 crcBits = 5 * (pce->numFront + pce->numSide + pce->numBack) + 4 * pce->numLfe + PCE_FIXED_BITS + 8 +
			   5 * pce->numCc + 4 * pce->numAssocData + 8 * length + 7 + mixdownBits;
	SceInt32 bits = 0;
	SceInt32 align;
	int i;

	if (writeId) {
		bits = 3;
		naacBitBufWrite(bb, ID_PCE, 3);
	}
	naacBitBufStartCrc(bb, crcBits / 8 * 8);
	naacBitBufWrite(bb, tag, 4);
	naacBitBufWrite(bb, pce->profile, 2);
	naacBitBufWrite(bb, pce->samplingFrequencyIndex, 4);
	naacBitBufWrite(bb, pce->numFront, 4);
	naacBitBufWrite(bb, pce->numSide, 4);
	naacBitBufWrite(bb, pce->numBack, 4);
	naacBitBufWrite(bb, pce->numLfe, 2);
	naacBitBufWrite(bb, pce->numAssocData, 3);
	naacBitBufWrite(bb, pce->numCc, 4);
	naacBitBufWrite(bb, 0, 1);	/* mono_mixdown_present */
	naacBitBufWrite(bb, 0, 1);	/* stereo_mixdown_present */
	bits += PCE_FIXED_BITS;
	if (hasMatrixMixdown(pce) && matrixMixdownIdxPresent) {
		bits += PCE_MATRIX_MIXDOWN_BITS;
		naacBitBufWrite(bb, 1, 1);
		naacBitBufWrite(bb, matrixMixdownIdx, 2);
		naacBitBufWrite(bb, pseudoSurroundEnable, 1);
	} else {
		naacBitBufWrite(bb, 0, 1);
	}
	for (i = 0; i < pce->numFront; i++) {
		bits += 5;
		naacBitBufWrite(bb, pce->front[i]->type == NAAC_ELEMENT_CPE, 1);
		naacBitBufWrite(bb, pce->front[i]->single.instanceTag, 4);
	}
	for (i = 0; i < pce->numSide; i++) {
		bits += 5;
		naacBitBufWrite(bb, pce->side[i]->type == NAAC_ELEMENT_CPE, 1);
		naacBitBufWrite(bb, pce->side[i]->single.instanceTag, 4);
	}
	for (i = 0; i < pce->numBack; i++) {
		bits += 5;
		naacBitBufWrite(bb, pce->back[i]->type == NAAC_ELEMENT_CPE, 1);
		naacBitBufWrite(bb, pce->back[i]->single.instanceTag, 4);
	}
	for (i = 0; i < pce->numLfe; i++) {
		bits += 4;
		naacBitBufWrite(bb, pce->lfe[i]->single.instanceTag, 4);
	}
	for (i = 0; i < pce->numAssocData; i++) {
		bits += 4;
		naacBitBufWrite(bb, pce->assocData[i]->single.instanceTag, 4);
	}
	for (i = 0; i < pce->numCc; i++) {
		bits += 5;
		naacBitBufWrite(bb, pce->cc[i]->coupling.indSwitch, 1);
		naacBitBufWrite(bb, pce->cc[i]->single.instanceTag, 4);
	}
	align = naacBitBufGetValidBits(bb) & 7;
	if (align != 0) {
		bits += 8 - align;
		naacBitBufWrite(bb, 0, 8 - align);	/* byte_alignment() */
	}
	length = commentLength(pce->comment);
	naacBitBufWrite(bb, length, 8);
	bits += 8;
	if (length > 0) {
		for (i = 0; i < length; i++)
			naacBitBufWrite(bb, pce->comment[i], 8);
		bits += 8 * i;
	}
	if (bitsOut != NULL)
		*bitsOut = bits;
	return 0;
}

/* ---- the individual channel stream parts (bit_enc.c's writeIndividualChannelStream puts them together) ---- */

#define AAC_GLOBAL_GAIN_OFFSET	100

void encodeGlobalGain(const QuantState *state, NaacBitBuf *bb)
{
	naacBitBufWrite(bb, state->globalGain - state->scalefactor[0] + AAC_GLOBAL_GAIN_OFFSET, 8);
}

void encodeIcsInfo(const QuantChannel *chan, const SectionData *section, NaacBitBuf *bb)
{
	SceUInt32 groupingMask;
	SceInt32 group;
	SceInt32 window;
	SceInt32 sfb;

	naacBitBufWrite(bb, 0, 1);
	naacBitBufWrite(bb, chan->blockType, 2);
	naacBitBufWrite(bb, chan->windowShape, 1);
	switch (chan->blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		naacBitBufWrite(bb, section->maxSfbPerGroup, 6);
		if (chan->prediction == NULL) {
			naacBitBufWrite(bb, 0, 1);
			break;
		}
		naacBitBufWrite(bb, chan->prediction->present, 1);
		if (chan->prediction->present == 0)
			break;
		naacBitBufWrite(bb, chan->prediction->reset, 1);
		if (chan->prediction->reset != 0)
			naacBitBufWrite(bb, chan->prediction->resetGroup, 5);
		for (sfb = 0; sfb < NAAC_MIN(chan->prediction->maxSfb, chan->maxSfbPerGroup); sfb++)
			naacBitBufWrite(bb, (chan->msUsed[sfb] & NAAC_PREDICTION_USED) != 0, 1);
		break;
	case BLOCK_SHORT:
		/* scale_factor_grouping: a 1 for each short window that joins the group before it */
		groupingMask = 0;
		for (group = 0; group < chan->numGroups; group++) {
			groupingMask <<= 1;
			for (window = 1; window < chan->groupLength[group]; window++)
				groupingMask = (groupingMask << 1) | 1;
		}
		naacBitBufWrite(bb, section->maxSfbPerGroup, 4);
		naacBitBufWrite(bb, groupingMask, 7);
		break;
	}
}

void encodeMSInfo(SceInt32 sfbCount, SceInt32 sfbPerGroup, SceInt32 maxSfb, const SceInt32 *msUsed, NaacBitBuf *bb,
		  SceInt32 startSfb)
{
	SceInt32 allOff = 1;
	SceInt32 allOn = 1;
	SceInt32 group;
	SceInt32 sfb;

	for (group = 0; group < sfbCount; group += sfbPerGroup) {
		for (sfb = startSfb; sfb < maxSfb; sfb++) {
			if (msUsed[group + sfb] & NAAC_MS_ON)
				allOff = 0;
			else
				allOn = 0;
			if (msUsed[group + sfb] & NAAC_MS_INTENSITY)
				allOn = 0;
		}
	}
	if (allOff) {
		naacBitBufWrite(bb, 0, 2);
	} else if (allOn) {
		naacBitBufWrite(bb, 2, 2);
	} else {
		naacBitBufWrite(bb, 1, 2);
		for (group = 0; group < sfbCount; group += sfbPerGroup) {
			for (sfb = startSfb; sfb < maxSfb; sfb++) {
				if (msUsed[group + sfb] & (NAAC_MS_ON | NAAC_MS_INTENSITY))
					naacBitBufWrite(bb, 1, 1);
				else
					naacBitBufWrite(bb, 0, 1);
			}
		}
	}
}

void encodeSectionData(const SectionData *section, NaacBitBuf *bb)
{
	SceInt32 escapeValue = 0;
	SceInt32 lengthBits = 0;
	SceInt32 length;
	SceInt32 i;

	switch (section->blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		escapeValue = 31;
		lengthBits = 5;
		break;
	case BLOCK_SHORT:
		escapeValue = 7;
		lengthBits = 3;
		break;
	}
	for (i = 0; i < section->numSections; i++) {
		naacBitBufWrite(bb, section->entry[i].codebook, 4);
		length = section->entry[i].sfbCount;
		while (length >= escapeValue) {
			length -= escapeValue;
			naacBitBufWrite(bb, escapeValue, lengthBits);
		}
		naacBitBufWrite(bb, length, lengthBits);
	}
}

#define AAC_NOISE_FIRST_OFFSET	256	/* the first noise energy is sent as a 9 bit value */

void encodeScaleFactorData(const SfbLayout *layout, const SectionData *section, const QuantState *state,
			   const SceInt32 *quantized, NaacBitBuf *bb)
{
	const SectionEntry *entry;
	SceInt32 lastScalefactor = state->scalefactor[0];
	SceInt32 lastNoise = state->globalGain - state->scalefactor[0] + 10;
	SceInt32 firstNoise = 1;
	SceInt32 delta;
	SceInt32 sfb;
	SceInt32 i;

	for (i = 0; i < section->numSections; i++) {
		entry = &section->entry[i];
		if (entry->codebook == AAC_NOISE_HCB) {
			for (sfb = entry->sfbStart; sfb < entry->sfbStart + entry->sfbCount; sfb++) {
				delta = state->pnsEnergy[sfb] - lastNoise;
				if (firstNoise)
					naacBitBufWrite(bb, delta + AAC_NOISE_FIRST_OFFSET, 9);
				else
					naacBitBufWrite(bb, huffCtabScf[delta + AAC_SF_DELTA_LAV],
							huffLtabScf[delta + AAC_SF_DELTA_LAV]);
				firstNoise = 0;
				lastNoise = state->pnsEnergy[sfb];
			}
		} else if (entry->codebook != 0) {
			for (sfb = entry->sfbStart; sfb < entry->sfbStart + entry->sfbCount; sfb++) {
				/* a band with no nonzero line repeats the last scalefactor */
				delta = 0;
				if (quantized[layout->offset[sfb] + layout->peakLine[sfb]] != 0) {
					delta = lastScalefactor - state->scalefactor[sfb];
					lastScalefactor = state->scalefactor[sfb];
				}
				naacBitBufWrite(bb, huffCtabScf[delta + AAC_SF_DELTA_LAV], huffLtabScf[delta + AAC_SF_DELTA_LAV]);
			}
		}
	}
}

void encodePulseData(NaacBitBuf *bb)
{
	naacBitBufWrite(bb, 0, 1);
}

void encodeTnsData(const TnsData *tns, NaacBitBuf *bb)
{
	const TnsWindowData *win;
	const TnsFilter *filter;
	SceInt32 compress;
	SceInt32 coefBits;
	SceInt32 length;
	SceInt32 w;
	SceInt32 f;
	SceInt32 i;

	if (tns == NULL || tns->tnsActive == 0) {
		naacBitBufWrite(bb, 0, 1);
		return;
	}
	naacBitBufWrite(bb, 1, 1);
	for (w = 0; w < tns->numWindows; w++) {
		win = &tns->window[w];
		if (tns->numWindows == 1)
			naacBitBufWrite(bb, win->numFilters, 2);
		else
			naacBitBufWrite(bb, win->numFilters, 1);
		if (win->numFilters <= 0)
			continue;
		if (win->coefResolution == 3)
			naacBitBufWrite(bb, 0, 1);
		else
			naacBitBufWrite(bb, 1, 1);
		for (f = 0; f < win->numFilters; f++) {
			filter = &win->filter[f];
			length = filter->stopBand - filter->startBand;
			if (length < 0)
				length = -length;
			if (tns->numWindows == 1) {
				naacBitBufWrite(bb, length, 6);
				naacBitBufWrite(bb, filter->order, 5);
			} else {
				naacBitBufWrite(bb, length, 4);
				naacBitBufWrite(bb, filter->order, 3);
			}
			if (filter->order <= 0)
				continue;
			naacBitBufWrite(bb, filter->direction, 1);
			/* coef_compress: drop the top bit when every coefficient fits in one bit less */
			compress = 1;
			if (win->coefResolution == 4) {
				for (i = 0; i < filter->order; i++) {
					if (filter->index[i] > 3 || filter->index[i] < -4) {
						compress = 0;
						break;
					}
				}
				coefBits = compress ? 3 : 4;
			} else {
				for (i = 0; i < filter->order; i++) {
					if (filter->index[i] > 1 || filter->index[i] < -2) {
						compress = 0;
						break;
					}
				}
				coefBits = compress ? 2 : 3;
			}
			naacBitBufWrite(bb, compress, 1);
			for (i = 0; i < filter->order; i++)
				naacBitBufWrite(bb, filter->index[i], coefBits);
		}
	}
}

void encodeGainControlData(NaacBitBuf *bb)
{
	naacBitBufWrite(bb, 0, 1);
}

/* the sign bits of the nonzero values of an unsigned codebook, first value in the top bit */
#define NAAC_TAKE_SIGN(value, sign, signLength)	\
	do {						\
		if ((value) != 0) {			\
			(signLength)++;			\
			(sign) <<= 1;			\
			if ((value) < 0) {		\
				(sign) |= 1;		\
				(value) = -(value);	\
			}				\
		}					\
	} while (0)

static inline void encodeEscape(SceInt32 value, NaacBitBuf *bb)
{
	SceInt32 n = 0;
	SceInt32 rest = value;

	while ((rest >>= 1) >= AAC_ESC_LAV) {
		naacBitBufWrite(bb, 1, 1);
		n++;
	}
	naacBitBufWrite(bb, 0, 1);
	naacBitBufWrite(bb, value - (1 << (n + 4)), n + 4);
}

static inline void codeValues(const SceInt32 *values, SceInt32 width, SceInt32 codebook, NaacBitBuf *bb)
{
	SceInt32 w, x, y, z;
	SceInt32 sign, signLength;
	SceInt32 i;

	switch (codebook) {
	case 1:
		for (i = 0; i < width; i += 4) {
			w = values[i + 0];
			x = values[i + 1];
			y = values[i + 2];
			z = values[i + 3];
			naacBitBufWrite(bb, huffCtab1[w + 1][x + 1][y + 1][z + 1],
					HUFF_HI(huffLtab1_2[w + 1][x + 1][y + 1][z + 1]));
		}
		break;
	case 2:
		for (i = 0; i < width; i += 4) {
			w = values[i + 0];
			x = values[i + 1];
			y = values[i + 2];
			z = values[i + 3];
			naacBitBufWrite(bb, huffCtab2[w + 1][x + 1][y + 1][z + 1],
					HUFF_LO(huffLtab1_2[w + 1][x + 1][y + 1][z + 1]));
		}
		break;
	case 3:
		for (i = 0; i < width; i += 4) {
			sign = 0;
			signLength = 0;
			w = values[i + 0];
			NAAC_TAKE_SIGN(w, sign, signLength);
			x = values[i + 1];
			NAAC_TAKE_SIGN(x, sign, signLength);
			y = values[i + 2];
			NAAC_TAKE_SIGN(y, sign, signLength);
			z = values[i + 3];
			NAAC_TAKE_SIGN(z, sign, signLength);
			naacBitBufWrite(bb, huffCtab3[w][x][y][z], HUFF_HI(huffLtab3_4[w][x][y][z]));
			naacBitBufWrite(bb, sign, signLength);
		}
		break;
	case 4:
		for (i = 0; i < width; i += 4) {
			sign = 0;
			signLength = 0;
			w = values[i + 0];
			NAAC_TAKE_SIGN(w, sign, signLength);
			x = values[i + 1];
			NAAC_TAKE_SIGN(x, sign, signLength);
			y = values[i + 2];
			NAAC_TAKE_SIGN(y, sign, signLength);
			z = values[i + 3];
			NAAC_TAKE_SIGN(z, sign, signLength);
			naacBitBufWrite(bb, huffCtab4[w][x][y][z], HUFF_LO(huffLtab3_4[w][x][y][z]));
			naacBitBufWrite(bb, sign, signLength);
		}
		break;
	case 5:
		for (i = 0; i < width; i += 2) {
			w = values[i + 0];
			x = values[i + 1];
			naacBitBufWrite(bb, huffCtab5[w + 4][x + 4], HUFF_HI(huffLtab5_6[w + 4][x + 4]));
		}
		break;
	case 6:
		for (i = 0; i < width; i += 2) {
			w = values[i + 0];
			x = values[i + 1];
			naacBitBufWrite(bb, huffCtab6[w + 4][x + 4], HUFF_LO(huffLtab5_6[w + 4][x + 4]));
		}
		break;
	case 7:
		for (i = 0; i < width; i += 2) {
			sign = 0;
			signLength = 0;
			w = values[i + 0];
			NAAC_TAKE_SIGN(w, sign, signLength);
			x = values[i + 1];
			NAAC_TAKE_SIGN(x, sign, signLength);
			naacBitBufWrite(bb, huffCtab7[w][x], HUFF_HI(huffLtab7_8[w][x]));
			naacBitBufWrite(bb, sign, signLength);
		}
		break;
	case 8:
		for (i = 0; i < width; i += 2) {
			sign = 0;
			signLength = 0;
			w = values[i + 0];
			NAAC_TAKE_SIGN(w, sign, signLength);
			x = values[i + 1];
			NAAC_TAKE_SIGN(x, sign, signLength);
			naacBitBufWrite(bb, huffCtab8[w][x], HUFF_LO(huffLtab7_8[w][x]));
			naacBitBufWrite(bb, sign, signLength);
		}
		break;
	case 9:
		for (i = 0; i < width; i += 2) {
			sign = 0;
			signLength = 0;
			w = values[i + 0];
			NAAC_TAKE_SIGN(w, sign, signLength);
			x = values[i + 1];
			NAAC_TAKE_SIGN(x, sign, signLength);
			naacBitBufWrite(bb, huffCtab9[w][x], HUFF_HI(huffLtab9_10[w][x]));
			naacBitBufWrite(bb, sign, signLength);
		}
		break;
	case 10:
		for (i = 0; i < width; i += 2) {
			sign = 0;
			signLength = 0;
			w = values[i + 0];
			NAAC_TAKE_SIGN(w, sign, signLength);
			x = values[i + 1];
			NAAC_TAKE_SIGN(x, sign, signLength);
			naacBitBufWrite(bb, huffCtab10[w][x], HUFF_LO(huffLtab9_10[w][x]));
			naacBitBufWrite(bb, sign, signLength);
		}
		break;
	case 11:
		for (i = 0; i < width; i += 2) {
			sign = 0;
			signLength = 0;
			w = values[i + 0];
			NAAC_TAKE_SIGN(w, sign, signLength);
			x = values[i + 1];
			NAAC_TAKE_SIGN(x, sign, signLength);
			naacBitBufWrite(bb, huffCtab11[NAAC_MIN(w, AAC_ESC_LAV)][NAAC_MIN(x, AAC_ESC_LAV)],
					huffLtab11[NAAC_MIN(w, AAC_ESC_LAV)][NAAC_MIN(x, AAC_ESC_LAV)]);
			naacBitBufWrite(bb, sign, signLength);
			if (w >= AAC_ESC_LAV)
				encodeEscape(w, bb);
			if (x >= AAC_ESC_LAV)
				encodeEscape(x, bb);
		}
		break;
	default:
		break;
	}
}

void encodeSpectralData(const SfbLayout *layout, const SectionData *section, const SceInt32 *quantized,
			NaacBitBuf *bb)
{
	const SectionEntry *entry;
	SceInt32 sfb;
	SceInt32 i;

	for (i = 0; i < section->numSections; i++) {
		entry = &section->entry[i];
		for (sfb = entry->sfbStart; sfb < entry->sfbStart + entry->sfbCount; sfb++)
			codeValues(quantized + layout->offset[sfb], layout->width[sfb], entry->codebook, bb);
	}
}
