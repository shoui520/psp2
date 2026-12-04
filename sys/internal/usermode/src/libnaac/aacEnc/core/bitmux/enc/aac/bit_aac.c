#include "../../../../../naac_internal.h"

void naacBitBufInit(NaacBitBuffer *bb, uint8_t *storage, int32_t capacityBytes)
{
	bb->buffer = storage;
	bb->capacityBits = capacityBytes * 8;
	bb->bitPos = 0;
	bb->totalBits = 0;
	if (storage != NULL && capacityBytes > 0)
		sceClibMemset(storage, 0, (size_t)capacityBytes);
}

void naacBitBufWrite(NaacBitBuffer *bb, uint32_t value, int32_t numBits)
{
	if (bb == NULL || bb->buffer == NULL || numBits <= 0)
		return;
	for (int32_t i = numBits - 1; i >= 0; i--) {
		if (bb->bitPos >= bb->capacityBits)
			break;
		uint32_t bit = (value >> i) & 1U;
		int32_t bytePos = bb->bitPos >> 3;
		int32_t bitOffset = 7 - (bb->bitPos & 7);
		if (bit != 0U)
			bb->buffer[bytePos] |= (uint8_t)(1U << bitOffset);
		bb->bitPos++;
		bb->totalBits++;
	}
}

uint32_t naacBitBufRead(NaacBitBuffer *bb, int32_t numBits)
{
	if (bb == NULL || bb->buffer == NULL || numBits <= 0)
		return 0U;
	uint32_t result = 0U;
	for (int32_t i = 0; i < numBits; i++) {
		result <<= 1;
		if (bb->bitPos < bb->capacityBits) {
			int32_t bytePos = bb->bitPos >> 3;
			int32_t bitOffset = 7 - (bb->bitPos & 7);
			result |= (uint32_t)((bb->buffer[bytePos] >> bitOffset) & 1U);
			bb->bitPos++;
		}
	}
	return result;
}

int32_t naacBitBufGetBitCount(const NaacBitBuffer *bb)
{
	return (bb != NULL) ? bb->totalBits : 0;
}

int32_t byteAlignment(NaacBitBuffer *bb)
{
	if (bb == NULL)
		return 0;
	int32_t rem = bb->bitPos & 7;
	if (rem != 0) {
		int32_t padBits = 8 - rem;
		naacBitBufWrite(bb, 0U, padBits);
		return padBits;
	}
	return 0;
}

static int32_t naacAbsInt(int32_t val)
{
	return (val < 0) ? -val : val;
}

static int32_t naacClampInt(int32_t val, int32_t lo, int32_t hi)
{
	if (val < lo)
		return lo;
	if (val > hi)
		return hi;
	return val;
}

/* Compute bit length for ISO/IEC 13818-7 escape sequence (|x| >= 16) */
static int32_t naacEscapeBitLength(int32_t absVal)
{
	if (absVal < 16)
		return 0;
	int32_t numBits = 4;
	int32_t threshold = 32;
	while (absVal >= threshold && numBits < 13) {
		numBits++;
		threshold <<= 1;
	}
	/* (numBits - 4) ones + zero separator + numBits payload bits */
	return (numBits - 4) + 1 + numBits;
}

/* Write ISO/IEC 13818-7 escape sequence for codebook 11 */
static void naacWriteEscapeValue(NaacBitBuffer *bb, int32_t absVal)
{
	int32_t numBits = 4;
	int32_t threshold = 32;
	while (absVal >= threshold && numBits < 13) {
		numBits++;
		threshold <<= 1;
	}
	int32_t prefixOnes = numBits - 4;
	uint32_t prefixMask = (prefixOnes > 0) ? ((1U << prefixOnes) - 1U) : 0U;
	if (prefixOnes > 0)
		naacBitBufWrite(bb, prefixMask, prefixOnes);
	naacBitBufWrite(bb, 0U, 1);
	uint32_t payload = (uint32_t)(absVal - (1 << numBits));
	naacBitBufWrite(bb, payload, numBits);
}

/* Count exact Huffman bits needed to code lines [startLine..endLine) with codebook */
int32_t naacCountSfbHuffmanBits(const int32_t *quantSpec, int32_t startLine, int32_t endLine, int32_t codebook)
{
	if (codebook <= 0 || codebook > 11)
		return 0;

	int32_t totalBits = 0;
	if (codebook <= 2) {
		int32_t col = codebook - 1;
		for (int32_t i = startLine; i + 3 < endLine; i += 4) {
			int32_t valA = naacClampInt(quantSpec[i], -1, 1) + 1;
			int32_t valB = naacClampInt(quantSpec[i + 1], -1, 1) + 1;
			int32_t valC = naacClampInt(quantSpec[i + 2], -1, 1) + 1;
			int32_t valD = naacClampInt(quantSpec[i + 3], -1, 1) + 1;
			int32_t tblIdx = ((valA * 3 + valB) * 3 + valC) * 3 + valD;
			totalBits += (int32_t)g_naacHcbLen12[tblIdx][col];
		}
	} else if (codebook <= 4) {
		int32_t col = codebook - 3;
		for (int32_t i = startLine; i + 3 < endLine; i += 4) {
			int32_t absA = naacClampInt(naacAbsInt(quantSpec[i]), 0, 2);
			int32_t absB = naacClampInt(naacAbsInt(quantSpec[i + 1]), 0, 2);
			int32_t absC = naacClampInt(naacAbsInt(quantSpec[i + 2]), 0, 2);
			int32_t absD = naacClampInt(naacAbsInt(quantSpec[i + 3]), 0, 2);
			int32_t tblIdx = ((absA * 3 + absB) * 3 + absC) * 3 + absD;
			totalBits += (int32_t)g_naacHcbLen34[tblIdx][col];
			if (absA != 0)
				totalBits++;
			if (absB != 0)
				totalBits++;
			if (absC != 0)
				totalBits++;
			if (absD != 0)
				totalBits++;
		}
	} else if (codebook <= 6) {
		int32_t col = codebook - 5;
		for (int32_t i = startLine; i + 1 < endLine; i += 2) {
			int32_t valA = naacClampInt(quantSpec[i], -4, 4) + 4;
			int32_t valB = naacClampInt(quantSpec[i + 1], -4, 4) + 4;
			int32_t tblIdx = valA * 9 + valB;
			totalBits += (int32_t)g_naacHcbLen56[tblIdx][col];
		}
	} else if (codebook <= 8) {
		int32_t col = codebook - 7;
		for (int32_t i = startLine; i + 1 < endLine; i += 2) {
			int32_t absA = naacClampInt(naacAbsInt(quantSpec[i]), 0, 7);
			int32_t absB = naacClampInt(naacAbsInt(quantSpec[i + 1]), 0, 7);
			int32_t tblIdx = absA * 8 + absB;
			totalBits += (int32_t)g_naacHcbLen78[tblIdx][col];
			if (absA != 0)
				totalBits++;
			if (absB != 0)
				totalBits++;
		}
	} else if (codebook <= 10) {
		int32_t col = codebook - 9;
		for (int32_t i = startLine; i + 1 < endLine; i += 2) {
			int32_t absA = naacClampInt(naacAbsInt(quantSpec[i]), 0, 12);
			int32_t absB = naacClampInt(naacAbsInt(quantSpec[i + 1]), 0, 12);
			int32_t tblIdx = absA * 13 + absB;
			totalBits += (int32_t)g_naacHcbLen910[tblIdx][col];
			if (absA != 0)
				totalBits++;
			if (absB != 0)
				totalBits++;
		}
	} else {
		for (int32_t i = startLine; i + 1 < endLine; i += 2) {
			int32_t rawA = naacAbsInt(quantSpec[i]);
			int32_t rawB = naacAbsInt(quantSpec[i + 1]);
			int32_t symA = (rawA >= 16) ? 16 : rawA;
			int32_t symB = (rawB >= 16) ? 16 : rawB;
			int32_t tblIdx = symA * 17 + symB;
			totalBits += (int32_t)g_naacHcbLen11[tblIdx];
			if (rawA != 0)
				totalBits++;
			if (rawB != 0)
				totalBits++;
			if (rawA >= 16)
				totalBits += naacEscapeBitLength(rawA);
			if (rawB >= 16)
				totalBits += naacEscapeBitLength(rawB);
		}
	}
	return totalBits;
}

/* Write ISO/IEC 13818-7 Huffman-coded spectral lines for one scalefactor band */
void naacWriteSfbSpectralData(NaacBitBuffer *bb, const int32_t *quantSpec, int32_t startLine, int32_t endLine, int32_t codebook)
{
	if (codebook <= 0 || codebook > 11)
		return;

	if (codebook == 1 || codebook == 2) {
		int32_t col = codebook - 1;
		const uint32_t *codeTbl = (codebook == 1) ? g_naacHcbCode1 : g_naacHcbCode2;
		for (int32_t i = startLine; i + 3 < endLine; i += 4) {
			int32_t valA = naacClampInt(quantSpec[i], -1, 1) + 1;
			int32_t valB = naacClampInt(quantSpec[i + 1], -1, 1) + 1;
			int32_t valC = naacClampInt(quantSpec[i + 2], -1, 1) + 1;
			int32_t valD = naacClampInt(quantSpec[i + 3], -1, 1) + 1;
			int32_t tblIdx = ((valA * 3 + valB) * 3 + valC) * 3 + valD;
			naacBitBufWrite(bb, codeTbl[tblIdx], (int32_t)g_naacHcbLen12[tblIdx][col]);
		}
	} else if (codebook == 3 || codebook == 4) {
		int32_t col = codebook - 3;
		const uint32_t *codeTbl = (codebook == 3) ? g_naacHcbCode3 : g_naacHcbCode4;
		for (int32_t i = startLine; i + 3 < endLine; i += 4) {
			int32_t absA = naacClampInt(naacAbsInt(quantSpec[i]), 0, 2);
			int32_t absB = naacClampInt(naacAbsInt(quantSpec[i + 1]), 0, 2);
			int32_t absC = naacClampInt(naacAbsInt(quantSpec[i + 2]), 0, 2);
			int32_t absD = naacClampInt(naacAbsInt(quantSpec[i + 3]), 0, 2);
			int32_t tblIdx = ((absA * 3 + absB) * 3 + absC) * 3 + absD;
			naacBitBufWrite(bb, codeTbl[tblIdx], (int32_t)g_naacHcbLen34[tblIdx][col]);
			if (absA != 0)
				naacBitBufWrite(bb, (quantSpec[i] < 0) ? 1U : 0U, 1);
			if (absB != 0)
				naacBitBufWrite(bb, (quantSpec[i + 1] < 0) ? 1U : 0U, 1);
			if (absC != 0)
				naacBitBufWrite(bb, (quantSpec[i + 2] < 0) ? 1U : 0U, 1);
			if (absD != 0)
				naacBitBufWrite(bb, (quantSpec[i + 3] < 0) ? 1U : 0U, 1);
		}
	} else if (codebook == 5 || codebook == 6) {
		int32_t col = codebook - 5;
		const uint32_t *codeTbl = (codebook == 5) ? g_naacHcbCode5 : g_naacHcbCode6;
		for (int32_t i = startLine; i + 1 < endLine; i += 2) {
			int32_t valA = naacClampInt(quantSpec[i], -4, 4) + 4;
			int32_t valB = naacClampInt(quantSpec[i + 1], -4, 4) + 4;
			int32_t tblIdx = valA * 9 + valB;
			naacBitBufWrite(bb, codeTbl[tblIdx], (int32_t)g_naacHcbLen56[tblIdx][col]);
		}
	} else if (codebook == 7 || codebook == 8) {
		int32_t col = codebook - 7;
		const uint32_t *codeTbl = (codebook == 7) ? g_naacHcbCode7 : g_naacHcbCode8;
		for (int32_t i = startLine; i + 1 < endLine; i += 2) {
			int32_t absA = naacClampInt(naacAbsInt(quantSpec[i]), 0, 7);
			int32_t absB = naacClampInt(naacAbsInt(quantSpec[i + 1]), 0, 7);
			int32_t tblIdx = absA * 8 + absB;
			naacBitBufWrite(bb, codeTbl[tblIdx], (int32_t)g_naacHcbLen78[tblIdx][col]);
			if (absA != 0)
				naacBitBufWrite(bb, (quantSpec[i] < 0) ? 1U : 0U, 1);
			if (absB != 0)
				naacBitBufWrite(bb, (quantSpec[i + 1] < 0) ? 1U : 0U, 1);
		}
	} else if (codebook == 9 || codebook == 10) {
		int32_t col = codebook - 9;
		const uint32_t *codeTbl = (codebook == 9) ? g_naacHcbCode9 : g_naacHcbCode10;
		for (int32_t i = startLine; i + 1 < endLine; i += 2) {
			int32_t absA = naacClampInt(naacAbsInt(quantSpec[i]), 0, 12);
			int32_t absB = naacClampInt(naacAbsInt(quantSpec[i + 1]), 0, 12);
			int32_t tblIdx = absA * 13 + absB;
			naacBitBufWrite(bb, codeTbl[tblIdx], (int32_t)g_naacHcbLen910[tblIdx][col]);
			if (absA != 0)
				naacBitBufWrite(bb, (quantSpec[i] < 0) ? 1U : 0U, 1);
			if (absB != 0)
				naacBitBufWrite(bb, (quantSpec[i + 1] < 0) ? 1U : 0U, 1);
		}
	} else {
		for (int32_t i = startLine; i + 1 < endLine; i += 2) {
			int32_t rawA = naacAbsInt(quantSpec[i]);
			int32_t rawB = naacAbsInt(quantSpec[i + 1]);
			int32_t symA = (rawA >= 16) ? 16 : rawA;
			int32_t symB = (rawB >= 16) ? 16 : rawB;
			int32_t tblIdx = symA * 17 + symB;
			naacBitBufWrite(bb, g_naacHcbCode11[tblIdx], (int32_t)g_naacHcbLen11[tblIdx]);
			if (rawA != 0)
				naacBitBufWrite(bb, (quantSpec[i] < 0) ? 1U : 0U, 1);
			if (rawB != 0)
				naacBitBufWrite(bb, (quantSpec[i + 1] < 0) ? 1U : 0U, 1);
			if (rawA >= 16)
				naacWriteEscapeValue(bb, rawA);
			if (rawB >= 16)
				naacWriteEscapeValue(bb, rawB);
		}
	}
}

/* Count differential Huffman bits for scalefactor coding */
int32_t naacCountScaleFactorBits(const NaacCodChannel *chan)
{
	int32_t lastSf = chan->globalGain;
	int32_t bits = 0;
	for (int32_t sfb = 0; sfb < chan->maxSfb; sfb++) {
		if (chan->codebook[sfb] == 0)
			continue;
		int32_t diff = naacClampInt(chan->scaleFactors[sfb] - lastSf, -60, 60);
		bits += (int32_t)g_naacHcbSfLen[diff + 60];
		lastSf = chan->scaleFactors[sfb];
	}
	return bits;
}

int32_t __f98encodeADTSHeader(NaacBitBuffer *bb, const NaacFrameInfo *frameInfo, int32_t rawDataBytes)
{
	if (bb == NULL || frameInfo == NULL)
		return NAAC_ERR_INVALID_PARAM;

	int32_t frameLength = rawDataBytes + 7;
	if (frameLength > 8191)
		return NAAC_ERR_INTERNAL;

	naacBitBufWrite(bb, 0xFFFU, 12);
	naacBitBufWrite(bb, 0U, 1);
	naacBitBufWrite(bb, 0U, 2);
	naacBitBufWrite(bb, (uint32_t)frameInfo->protectionAbsent, 1);
	naacBitBufWrite(bb, (uint32_t)(frameInfo->audioObjectType - 1), 2);
	naacBitBufWrite(bb, (uint32_t)frameInfo->sampleRateIndex, 4);
	naacBitBufWrite(bb, 0U, 1);
	naacBitBufWrite(bb, (uint32_t)frameInfo->channelConfig, 3);
	naacBitBufWrite(bb, 0U, 1);
	naacBitBufWrite(bb, 0U, 1);
	naacBitBufWrite(bb, 0U, 1);
	naacBitBufWrite(bb, 0U, 1);
	naacBitBufWrite(bb, (uint32_t)frameLength, 13);
	naacBitBufWrite(bb, 0x7FFU, 11);
	naacBitBufWrite(bb, 0U, 2);
	return NAAC_OK;
}

int32_t naacWriteAudioSpecificConfig(NaacBitBuffer *bb, const NaacCoreInfo *info, int32_t *outBits)
{
	if (bb == NULL || info == NULL)
		return NAAC_ERR_INVALID_PARAM;

	int32_t startBits = naacBitBufGetBitCount(bb);
	int32_t chanConfig = (info->numChannels == 8) ? 7 : info->numChannels;
	naacBitBufWrite(bb, (uint32_t)info->audioObjectType, 5);
	naacBitBufWrite(bb, (uint32_t)info->sampleRateIndex, 4);
	naacBitBufWrite(bb, (uint32_t)chanConfig, 4);
	naacBitBufWrite(bb, 0U, 3);
	if (outBits != NULL)
		*outBits = naacBitBufGetBitCount(bb) - startBits;
	return NAAC_OK;
}

int32_t naacWriteStreamMuxConfig(NaacBitBuffer *bb, const NaacCoreInfo *info, int32_t *outBits)
{
	if (bb == NULL || info == NULL)
		return NAAC_ERR_INVALID_PARAM;

	int32_t startBits = naacBitBufGetBitCount(bb);
	naacBitBufWrite(bb, 0U, 1);
	naacBitBufWrite(bb, 1U, 1);
	naacBitBufWrite(bb, 0U, 6);
	naacBitBufWrite(bb, 0U, 4);
	naacBitBufWrite(bb, 0U, 3);
	naacWriteAudioSpecificConfig(bb, info, NULL);
	naacBitBufWrite(bb, 0U, 3);
	naacBitBufWrite(bb, 0xFFU, 8);
	naacBitBufWrite(bb, 0U, 1);
	naacBitBufWrite(bb, 0U, 1);
	if (outBits != NULL)
		*outBits = naacBitBufGetBitCount(bb) - startBits;
	return NAAC_OK;
}

static __attribute__((noinline)) void naacWriteIcsInfo(NaacBitBuffer *bb, const NaacCodChannel *chan)
{
	naacBitBufWrite(bb, 0U, 1);
	naacBitBufWrite(bb, (uint32_t)(chan->blockType & 3), 2);
	naacBitBufWrite(bb, (uint32_t)(chan->windowShape & 1), 1);
	if (chan->blockType == NAAC_SHORT_WINDOW) {
		naacBitBufWrite(bb, (uint32_t)(chan->maxSfb & 0xF), 4);
		uint32_t groupBits = 0U;
		int32_t winIdx = 0;
		for (int32_t g = 0; g < chan->numWindowGroups; g++) {
			int32_t gLen = chan->windowGroupLength[g];
			if (gLen <= 0)
				gLen = 1;
			for (int32_t w = 0; w < gLen; w++) {
				if (winIdx > 0 && winIdx <= 7 && w > 0)
					groupBits |= (1U << (7 - winIdx));
				winIdx++;
			}
		}
		naacBitBufWrite(bb, groupBits, 7);
	} else {
		naacBitBufWrite(bb, (uint32_t)(chan->maxSfb & 0x3F), 6);
		naacBitBufWrite(bb, 0U, 1);
	}
}

static __attribute__((noinline)) void naacWriteIndividualChannelStream(NaacBitBuffer *bb, const NaacCodChannel *chan,
	const NaacPsyParam *param, int32_t commonWindow)
{
	naacBitBufWrite(bb, (uint32_t)(chan->globalGain & 0xFF), 8);
	if (commonWindow == 0)
		naacWriteIcsInfo(bb, chan);

	/* Section data: run-length encode codebook runs across maxSfb */
	int32_t sectBits = (chan->blockType == NAAC_SHORT_WINDOW) ? 3 : 5;
	int32_t escVal = (1 << sectBits) - 1;
	int32_t sfb = 0;
	while (sfb < chan->maxSfb) {
		int32_t cb = chan->codebook[sfb] & 0xF;
		int32_t runLen = 1;
		while (sfb + runLen < chan->maxSfb && (chan->codebook[sfb + runLen] & 0xF) == cb)
			runLen++;
		naacBitBufWrite(bb, (uint32_t)cb, 4);
		int32_t rem = runLen;
		while (rem >= escVal) {
			naacBitBufWrite(bb, (uint32_t)escVal, sectBits);
			rem -= escVal;
		}
		naacBitBufWrite(bb, (uint32_t)rem, sectBits);
		sfb += runLen;
	}

	/* Scale factor data: differential Huffman coding via g_naacHcbSfCode */
	int32_t lastSf = chan->globalGain;
	for (int32_t band = 0; band < chan->maxSfb; band++) {
		if (chan->codebook[band] == 0)
			continue;
		int32_t diff = naacClampInt(chan->scaleFactors[band] - lastSf, -60, 60);
		naacBitBufWrite(bb, g_naacHcbSfCode[diff + 60], (int32_t)g_naacHcbSfLen[diff + 60]);
		lastSf = chan->scaleFactors[band];
	}

	naacBitBufWrite(bb, 0U, 1); /* pulse_data_present */
	naacBitBufWrite(bb, 0U, 1); /* tns_data_present */
	naacBitBufWrite(bb, 0U, 1); /* gain_control_data_present */

	/* Spectral data: encode each non-zero scalefactor band using its selected Huffman codebook */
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
					naacWriteSfbSpectralData(bb, chan->quantSpectrum, startLine, endLine, cb);
				}
			}
			winBase += gLen;
		}
	}
}

int32_t naacWriteSingleChannelElement(NaacBitBuffer *bb, const NaacCodChannel *chan,
	const NaacPsyParam *param, int32_t tag)
{
	if (bb == NULL || chan == NULL)
		return NAAC_ERR_INVALID_PARAM;
	naacBitBufWrite(bb, (uint32_t)NAAC_ELEM_SCE, 3);
	naacBitBufWrite(bb, (uint32_t)(tag & 0xF), 4);
	naacWriteIndividualChannelStream(bb, chan, param, 0);
	return NAAC_OK;
}

int32_t naacWriteChannelPairElement(NaacBitBuffer *bb, const NaacCodChannel *left, const NaacCodChannel *right,
	const NaacMsChannel *ms, const NaacPsyParam *param, int32_t tag)
{
	if (bb == NULL || left == NULL || right == NULL)
		return NAAC_ERR_INVALID_PARAM;
	naacBitBufWrite(bb, (uint32_t)NAAC_ELEM_CPE, 3);
	naacBitBufWrite(bb, (uint32_t)(tag & 0xF), 4);

	int32_t commonWindow = (left->blockType == right->blockType) ? 1 : 0;
	naacBitBufWrite(bb, (uint32_t)commonWindow, 1);
	if (commonWindow != 0) {
		naacWriteIcsInfo(bb, left);
		uint32_t msMask = (ms != NULL) ? (uint32_t)(ms->msMaskPresent & 3) : 0U;
		naacBitBufWrite(bb, msMask, 2);
		if (msMask == 1U && ms != NULL) {
			for (int32_t sfb = 0; sfb < left->maxSfb; sfb++)
				naacBitBufWrite(bb, ms->msUsed[sfb] ? 1U : 0U, 1);
		}
	}
	naacWriteIndividualChannelStream(bb, left, param, commonWindow);
	naacWriteIndividualChannelStream(bb, right, param, commonWindow);
	return NAAC_OK;
}

int32_t naacWriteLfeElement(NaacBitBuffer *bb, const NaacCodChannel *chan,
	const NaacPsyParam *param, int32_t tag)
{
	if (bb == NULL || chan == NULL)
		return NAAC_ERR_INVALID_PARAM;
	naacBitBufWrite(bb, (uint32_t)NAAC_ELEM_LFE, 3);
	naacBitBufWrite(bb, (uint32_t)(tag & 0xF), 4);
	naacWriteIndividualChannelStream(bb, chan, param, 0);
	return NAAC_OK;
}

int32_t writeCouplingChannelElement(NaacBitBuffer *bb, const NaacCodChannel *chan)
{
	if (bb == NULL || chan == NULL)
		return NAAC_ERR_INVALID_PARAM;
	naacBitBufWrite(bb, (uint32_t)NAAC_ELEM_CCE, 3);
	naacBitBufWrite(bb, 0U, 4);
	naacWriteCceGainLists(bb, chan, 1);
	return NAAC_OK;
}
