#include "iwnn_internal.h"

#define IWNN_LEARN_CACHE_MAX	50u
#define IWNN_LEARN_CHAIN_MAX	5

static inline uint16_t LearnNextActiveSlot(const uint32_t *dicHdr, uint16_t wordIdx)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t tries = 0;

	if (maxEntries > 0) {
		const uint8_t *tableBase = &dicBytes[IwnnSwap32(dicHdr[8])];
		uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
		do {
			wordIdx = (uint16_t)(wordIdx + 1u);
			if (wordIdx >= maxEntries)
				wordIdx = 0;
			if ((tableBase[stride * wordIdx] & 3u) != 0)
				return wordIdx;
		} while (++tries < maxEntries);
	}
	return 0;
}

static inline uint16_t LearnQueueWordIdx(const uint32_t *dicHdr, uint8_t op, uint32_t queuePos)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint32_t queueOff = (op == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	const uint8_t *queueBase = &dicBytes[queueOff];

	return IwnnReadBe16(&queueBase[2u * queuePos]);
}

static inline uint32_t LearnReadQueueAttrWord(const uint32_t *dicHdr, uint16_t wordIdx)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	const uint8_t *p = &(&dicBytes[IwnnSwap32(dicHdr[17])])[6u * wordIdx];
	union {
		uint8_t b[4];
		uint32_t w;
	} u;

	u.b[0] = p[0];
	u.b[1] = p[1];
	u.b[2] = p[2];
	u.b[3] = p[3];
	return u.w;
}

static inline void LearnCopyQueueAttrRaw(const uint32_t *dicHdr, uint16_t wordIdx,
					 struct IwnnWordStem *stem)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	const uint8_t *p = &(&dicBytes[IwnnSwap32(dicHdr[17])])[6u * wordIdx];
	uint8_t *dst = (uint8_t *)&stem->wordId;

	dst[0] = p[0];
	dst[1] = p[1];
	dst[2] = p[2];
	dst[3] = p[3];
}

static inline int LearnEvalWordScore(struct IwnnClassState *state, const uint32_t *dicHdr,
			      struct IwnnWordStem *stem, uint16_t wordIdx)
{
	uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	int score = (wordIdx >= baseHead) ? ((int)wordIdx - (int)baseHead)
					  : ((int)wordIdx - (int)baseHead + (int)maxEntries);
	uint32_t attrWord = LearnReadQueueAttrWord(dicHdr, wordIdx);

	if (attrWord != 0 && maxEntries != 0) {
		int weight = IwnnLearnNormalizeScore(state, (int)attrWord);
		uint16_t hi = stem->yomiInfo;
		uint16_t lo = stem->loc.range.minScore;
		if (hi > lo)
			weight = (weight * (int)maxEntries) / (int)(hi - lo);
		score += weight;
	}
	return score;
}

static inline int16_t LearnScaleStemScore(const struct IwnnWordStem *stem, const uint32_t *dicHdr,
					  int rawScore)
{
	uint32_t dicType = IwnnSwap32(dicHdr[2]);
	int maxEntries = (int)(uint16_t)IwnnSwap32(dicHdr[10]);
	int16_t lo = (int16_t)stem->dicScoreLow;
	int16_t hi = (int16_t)stem->stemInfo;
	int16_t val;

	if (dicType == IWNN_DIC_TYPE_COMPRESSED) {
		val = (int16_t)stem->yomiInfo;
		if (maxEntries > 1)
			val = (int16_t)((rawScore * ((int)stem->yomiInfo - (int)stem->loc.range.minScore)) /
					(maxEntries - 1) + (int)stem->loc.range.minScore);
	} else if (dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
		val = (int16_t)stem->loc.range.minScore;
	} else {
		val = (int16_t)stem->yomiInfo;
		if (maxEntries > 1)
			val = (int16_t)((rawScore * ((int)stem->yomiInfo - (int)stem->loc.range.minScore)) /
					(maxEntries - 1) + (int)stem->loc.range.minScore);
	}
	if (val >= lo) {
		if (val > hi)
			val = hi;
		lo = val;
	}
	return lo;
}

static inline int LearnCheckWordHinsi(struct IwnnClassState *state, const struct IwnnSearchKey *key,
				      const uint32_t *dicHdr, uint16_t wordIdx)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	struct IwnnLearnQueueMeta *meta = NULL;

	if (wordIdx < (uint16_t)IwnnSwap32(dicHdr[10])) {
		const uint8_t *e = &(&dicBytes[IwnnSwap32(dicHdr[8])])
					[(uint16_t)IwnnSwap32(dicHdr[11]) * wordIdx];
		uint8_t tf = e[0] & 3u;
		state->arena.conv.learn.slot.typeFlags = tf;
		state->arena.conv.learn.slot.foreHinsi =
			(uint16_t)(((uint32_t)e[2] | ((uint32_t)e[1] << 8)) >> 7);
		state->arena.conv.learn.slot.backHinsi =
			(uint16_t)(((uint32_t)e[4] | ((uint32_t)e[3] << 8)) >> 7);
		if (tf != 0 && tf <= 2u)
			meta = &state->arena.conv.learn.slot;
	}
	return IwnnCheckHinsiFilter(key, meta->foreHinsi, meta->backHinsi);
}

static uint16_t LearnQueueRank(const uint32_t *dicHdr, uint16_t wordIdx)
{
	uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);

	if (wordIdx < baseHead)
		return (uint16_t)(wordIdx + maxEntries);
	return wordIdx;
}

static uint16_t LearnReadBe16At(const uint32_t *dicHdr, uint32_t arrOff, uint16_t idx)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;

	return IwnnReadBe16(&dicBytes[arrOff + 2u * idx]);
}

uint8_t *IwnnLearnGetQueueSlot(struct IwnnClassState *state, const uint32_t *dicHeader,
			       uint16_t wordIdx, uint8_t *outMeta)
{
	struct IwnnLearnWork *lw = &state->arena.conv.learn;
	const uint8_t *dicBytes = (const uint8_t *)dicHeader;
	const uint8_t *tableBase = &dicBytes[IwnnSwap32(dicHeader[8])];
	uint16_t stride = (uint16_t)IwnnSwap32(dicHeader[11]);
	const uint8_t *entry = &tableBase[stride * wordIdx];
	uint8_t typeFlag = entry[0] & 3u;
	uint8_t yomiMetaHi;
	uint8_t yomiMetaLo;
	uint8_t yomiCharLen;
	uint8_t yomiBytes;
	const uint8_t *cursor;
	const uint8_t *tableEnd;
	uint8_t *dst;
	uint8_t firstChunk;
	uint8_t remain;
	uint8_t i;

	if ((int)typeFlag <= 0 || (int)typeFlag > 2)
		return NULL;

	yomiMetaHi = entry[1];
	yomiMetaLo = entry[2];
	yomiCharLen = (uint8_t)((((uint32_t)yomiMetaLo | ((uint32_t)yomiMetaHi << 8)) >> 1) & 0x3Fu);
	*outMeta = yomiCharLen;
	yomiBytes = yomiMetaLo & 0x7Fu;
	if (IwnnSwap32(dicHeader[2]) == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
		if ((int)yomiCharLen > 40)
			return NULL;
	} else {
		if ((int)yomiCharLen > 40)
			return NULL;
	}

	stride = (uint16_t)IwnnSwap32(dicHeader[11]);
	firstChunk = (uint8_t)(stride - 5u);
	dst = (uint8_t *)lw->slotStrBuf;
	cursor = entry + 5;
	if (firstChunk > yomiBytes)
		firstChunk = yomiBytes;
	for (i = 0; i < firstChunk; ++i)
		*dst++ = *cursor++;

	tableBase = &dicBytes[IwnnSwap32(dicHeader[8])];
	remain = (uint8_t)(yomiBytes - firstChunk);
	tableEnd = &tableBase[(uint32_t)stride * (uint16_t)IwnnSwap32(dicHeader[10]) - 1u];
	while (remain != 0) {
		uint8_t chunk;
		if (cursor >= tableEnd)
			cursor = tableBase;
		if (*cursor != 0)
			return NULL;
		++cursor;
		chunk = (remain >= stride) ? (uint8_t)(stride - 1u) : remain;
		for (i = 0; i < chunk; ++i)
			*dst++ = *cursor++;
		remain = (uint8_t)(remain - chunk);
	}
	lw->slotStrBuf[*outMeta] = 0;
	return (uint8_t *)lw->slotStrBuf;
}

const uint16_t *IwnnLearnGetQueueCand(struct IwnnClassState *state,
				      const uint32_t *dicHeader, uint16_t wordIdx,
				      uint8_t *outLen)
{
	struct IwnnLearnWork *lw = &state->arena.conv.learn;
	const uint8_t *dicBytes = (const uint8_t *)dicHeader;
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHeader[10]);
	const uint8_t *tableBase;
	uint16_t stride;
	const uint8_t *entry;
	uint8_t typeFlag;
	uint8_t yomiBytes;
	uint8_t candBytes;
	uint8_t yomiCharLen;
	uint8_t candCharLen;
	const uint8_t *cursor;
	const uint8_t *tableEnd;
	uint8_t firstChunk;
	uint8_t skipRemain;
	uint8_t copyRemain;
	uint8_t *dst;
	uint8_t firstSpan;
	uint8_t i;

	struct IwnnLearnQueueMeta *meta;
	if (wordIdx >= maxEntries) {
		meta = NULL;
	} else {
		uint8_t yomiMetaLo;
		uint8_t candMetaLo;
		tableBase = dicBytes + IwnnSwap32(dicHeader[8]);
		entry = tableBase + (uint16_t)IwnnSwap32(dicHeader[11]) * wordIdx;
		typeFlag = entry[0] & 3u;
		lw->slot.typeFlags = typeFlag;
		yomiMetaLo = entry[2];
		yomiBytes = yomiMetaLo & 0x7Fu;
		lw->slot.yomiByteLen = yomiBytes;
		yomiCharLen = (yomiMetaLo >> 1) & 0x3Fu;
		lw->slot.yomiCharLen = yomiCharLen;
		candMetaLo = entry[4];
		candBytes = candMetaLo & 0x7Fu;
		lw->slot.candByteLen = candBytes;
		candCharLen = (candMetaLo >> 1) & 0x3Fu;
		lw->slot.candCharLen = candCharLen;
		switch ((int)typeFlag) {
		case 1:
		case 2:
			meta = &lw->slot;
			break;
		default:
			meta = NULL;
			break;
		}
	}
	if (meta == NULL)
		return NULL;
	if (IwnnSwap32(dicHeader[2]) == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
		if ((int)yomiCharLen > 40 || (int)candCharLen > 40)
			return NULL;
	} else {
		if ((int)yomiCharLen > 40 || (int)candCharLen > 40)
			return NULL;
	}

	tableBase = &dicBytes[IwnnSwap32(dicHeader[8])];
	stride = (uint16_t)IwnnSwap32(dicHeader[11]);
	entry = &tableBase[stride * wordIdx];
	if (candCharLen == 0) {
		const uint16_t *yomi = (const uint16_t *)IwnnLearnGetQueueSlot(
			state, dicHeader, wordIdx, outLen);
		if (yomi == NULL)
			return NULL;
		if ((entry[0] & 0x10u) != 0) {
			*outLen = (uint8_t)IwnnHiraganaToKatakana(yomi, lw->slotMaskBuf, *outLen);
			return lw->slotMaskBuf;
		}
		return yomi;
	}

	firstChunk = (uint8_t)(stride - 5u);
	if (firstChunk > yomiBytes)
		firstChunk = yomiBytes;
	cursor = entry + 5 + firstChunk;
	tableEnd = &tableBase[(uint32_t)stride * (uint16_t)IwnnSwap32(dicHeader[10]) - 1u];
	skipRemain = (uint8_t)(yomiBytes - firstChunk);

	while (skipRemain != 0) {
		uint8_t step;
		if (cursor >= tableEnd)
			cursor = tableBase;
		if (*cursor != 0)
			return NULL;
		step = (skipRemain >= stride) ? (uint8_t)(stride - 1u) : skipRemain;
		skipRemain = (uint8_t)(skipRemain - step);
		cursor += step + 1u;
	}

	if ((cursor - tableBase) % stride == 0) {
		if (cursor >= tableEnd)
			cursor = tableBase;
		if (*cursor++ != 0)
			return NULL;
	}

	firstSpan = (uint8_t)(stride - (cursor - tableBase) % stride);
	if (firstSpan > candBytes)
		firstSpan = candBytes;
	dst = (uint8_t *)lw->slotStrBuf;
	for (i = 0; i < firstSpan; ++i)
		*dst++ = *cursor++;

	copyRemain = (uint8_t)(candBytes - firstSpan);
	while (copyRemain != 0) {
		uint8_t chunk;
		if (cursor >= tableEnd)
			cursor = tableBase;
		if (*cursor != 0)
			return NULL;
		++cursor;
		chunk = (copyRemain >= stride) ? (uint8_t)(stride - 1u) : copyRemain;
		for (i = 0; i < chunk; ++i)
			*dst++ = *cursor++;
		copyRemain = (uint8_t)(copyRemain - chunk);
	}

	*outLen = lw->slot.candCharLen;
	lw->slotStrBuf[*outLen] = 0;
	return lw->slotStrBuf;
}

struct IwnnLearnQueueMeta *IwnnLearnReadQueueMeta(struct IwnnClassState *state,
						  const uint32_t *dicHeader, uint16_t wordIdx)
{
	struct IwnnLearnWork *lw = &state->arena.conv.learn;
	const uint8_t *dicBytes = (const uint8_t *)dicHeader;
	const uint8_t *entry;
	uint8_t typeFlag;
	uint8_t yomiMetaLo;
	uint8_t candMetaLo;

	if (wordIdx >= (uint16_t)IwnnSwap32(dicHeader[10]))
		return NULL;
	lw->slot.wordIdx = wordIdx;
	entry = &dicBytes[IwnnSwap32(dicHeader[8]) + (uint16_t)IwnnSwap32(dicHeader[11]) * wordIdx];
	typeFlag = entry[0] & 3u;
	lw->slot.typeFlags = typeFlag;
	lw->slot.foreHinsi = (uint16_t)(((uint32_t)entry[2] | ((uint32_t)entry[1] << 8)) >> 7);
	lw->slot.backHinsi = (uint16_t)(((uint32_t)entry[4] | ((uint32_t)entry[3] << 8)) >> 7);
	yomiMetaLo = entry[2];
	lw->slot.yomiByteLen = yomiMetaLo & 0x7Fu;
	lw->slot.yomiCharLen = (yomiMetaLo >> 1) & 0x3Fu;
	candMetaLo = entry[4];
	lw->slot.candByteLen = candMetaLo & 0x7Fu;
	lw->slot.candCharLen = (candMetaLo >> 1) & 0x3Fu;
	lw->slot.maskFlag = (entry[0] >> 6) & 1u;
	if ((int)typeFlag <= 0 || (int)typeFlag > 2)
		return NULL;
	return &lw->slot;
}

static int LearnBinarySearchRange(struct IwnnClassState *state, const uint32_t *dicHdr,
				  int op, const uint16_t *targetStr, uint16_t targetLen,
				  uint16_t *outStart, uint16_t *outEnd, uint8_t *outExactSeen)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint32_t queueOff = (op == 3) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	const uint8_t *queueBytes = &dicBytes[queueOff];
	uint16_t usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	int lo = 0;
	int hi = (uint16_t)(usedCount - 1u);
	uint8_t entryLen;
	int mid;

	*outExactSeen = 0;
	if (op < 0 || (op != 0 && op != 1 && op > 3))
		return IWNN_MAKE_ERR(0x09, 0x20);

	while (lo <= hi) {
		const uint16_t *slotStr;
		int cmp;
		uint16_t wordIdx;

		mid = (uint16_t)(lo + (hi - lo) / 2);
		wordIdx = IwnnReadBe16(&queueBytes[2u * mid]);
		if (op == 3u)
			slotStr = IwnnLearnGetQueueCand(state, dicHdr, wordIdx, &entryLen);
		else
			slotStr = (const uint16_t *)IwnnLearnGetQueueSlot(state, dicHdr, wordIdx, &entryLen);
		if (slotStr == NULL)
			return IWNN_MAKE_ERR(0x22, 0x20);
		cmp = IwnnStrNCmp(targetStr, slotStr, targetLen);
		if (op != 1u && cmp == 0) {
			if (*outExactSeen == 0 && targetLen <= entryLen)
				*outExactSeen = 1u;
			if (targetLen > entryLen)
				cmp = 1;
			else if (targetLen < entryLen)
				cmp = -1;
		}
		if (cmp == 0) {
			int right;
			if (mid == 0) {
				right = 1;
				*outStart = 0;
			} else {
				int left = mid - 1;
				const uint8_t *qPtr = &queueBytes[2u * mid - 2u];
				while (left >= 0) {
					const uint16_t *lStr;
					uint16_t w = IwnnReadBe16(qPtr);
					if (op == 3u)
						lStr = IwnnLearnGetQueueCand(state, dicHdr, w, &entryLen);
					else
						lStr = (const uint16_t *)IwnnLearnGetQueueSlot(state, dicHdr, w, &entryLen);
					if (lStr == NULL)
						return IWNN_MAKE_ERR(0x22, 0x20);
					if (op == 1u) {
						if (IwnnStrNCmp(targetStr, lStr, targetLen) != 0)
							break;
					} else {
						int lcmp = IwnnStrNCmp(targetStr, lStr, targetLen);
						if (lcmp == 0) {
							if (targetLen > entryLen)
								lcmp = 1;
							else if (targetLen < entryLen)
								lcmp = -1;
						}
						if (lcmp > 0)
							break;
					}
					--left;
					qPtr -= 2;
				}
				if (left >= 0)
					*outStart = (uint16_t)(left + 1);
				else
					*outStart = 0u;
				right = mid + 1;
			}
			if (right >= (int)usedCount) {
				*outEnd = (uint16_t)mid;
			} else {
				uint16_t r = (uint16_t)right;
				const uint8_t *qPtr = &queueBytes[2u * mid + 2u];
				while (r < usedCount) {
					const uint16_t *rStr;
					uint16_t w = IwnnReadBe16(qPtr);
					if (op == 3u)
						rStr = IwnnLearnGetQueueCand(state, dicHdr, w, &entryLen);
					else
						rStr = (const uint16_t *)IwnnLearnGetQueueSlot(state, dicHdr, w, &entryLen);
					if (rStr == NULL)
						return IWNN_MAKE_ERR(0x22, 0x20);
					if (op == 1u) {
						if (IwnnStrNCmp(targetStr, rStr, targetLen) != 0)
							break;
					} else {
						int rcmp = IwnnStrNCmp(targetStr, rStr, targetLen);
						if (rcmp == 0) {
							if (targetLen <= entryLen) {
								if (targetLen < entryLen)
									rcmp = -1;
							} else {
								++r;
								qPtr += 2;
								continue;
							}
						}
						if (rcmp < 0)
							break;
					}
					++r;
					qPtr += 2;
				}
				*outEnd = (uint16_t)(r - 1u);
			}
			return 1;
		}
		if (cmp >= 0) {
			lo = (uint16_t)(mid + 1);
		} else {
			hi = (uint16_t)(mid - 1);
			if (mid == 0)
				break;
		}
	}
	return 0;
}

static __attribute__((noinline)) int LearnBinarySearchSlice(struct IwnnClassState *state, const uint32_t *dicHdr,
				  uint8_t op, const uint16_t *targetStr, uint16_t targetLen,
				  uint16_t loBound, uint16_t hiBound,
				  uint16_t *outStart, uint16_t *outEnd, uint8_t *outOutOfRange)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint32_t queueOff = (op == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	const uint8_t *queueBytes = &dicBytes[queueOff];
	uint16_t usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	int lo = (int)loBound;
	int hi = (int)hiBound;
	uint8_t entryLen;
	int mid;

	*outOutOfRange = 0;
	if (lo > hi)
		return 0;

	do {
		uint16_t w;
		const uint16_t *slotStr;
		int cmp;
		mid = (uint16_t)(lo + (hi - lo) / 2);
		w = IwnnReadBe16(&queueBytes[2u * mid]);
		slotStr = (const uint16_t *)IwnnLearnGetQueueSlot(state, dicHdr, w, &entryLen);
		if (slotStr == NULL)
			return IWNN_MAKE_ERR(0x22, 0x20);
		cmp = IwnnStrNCmp(targetStr, slotStr, (int16_t)targetLen);
		if (cmp == 0) {
			if (mid == 0) {
				*outStart = 0;
			} else {
				int left = mid - 1;
				const uint8_t *qPtr = &queueBytes[2u * mid - 2u];
				while (left >= 0) {
					const uint16_t *lStr = (const uint16_t *)IwnnLearnGetQueueSlot(
						state, dicHdr, IwnnReadBe16(qPtr), &entryLen);
					if (lStr == NULL)
						return IWNN_MAKE_ERR(0x22, 0x20);
					if (IwnnStrNCmp(targetStr, lStr, (int16_t)targetLen) != 0)
						break;
					--left;
					qPtr -= 2;
				}
				if (left >= 0)
					*outStart = (uint16_t)(left + 1);
				else
					*outStart = 0u;
			}
			{
				uint16_t right = (uint16_t)(mid + 1);
				if (right >= usedCount) {
					*outEnd = (uint16_t)mid;
					return 1;
				} else {
					const uint8_t *qPtr = &queueBytes[2u * mid + 2u];
					while (right < usedCount) {
						const uint16_t *rStr = (const uint16_t *)IwnnLearnGetQueueSlot(
							state, dicHdr, IwnnReadBe16(qPtr), &entryLen);
						if (rStr == NULL)
							return IWNN_MAKE_ERR(0x22, 0x20);
						if (IwnnStrNCmp(targetStr, rStr, (int16_t)targetLen) != 0)
							break;
						++right;
						qPtr += 2;
					}
					*outEnd = (uint16_t)(right - 1u);
					return 1;
				}
			}
		}
		if (cmp >= 0) {
			lo = (uint16_t)(mid + 1);
		} else {
			hi = (uint16_t)(mid - 1);
			if (mid == 0)
				return 0;
		}
	} while (lo <= hi);
	return 0;
}

int IwnnCheckRamEntryValid(const struct IwnnClassState *state, const uint32_t *dicHeader,
			   uint16_t entryIdx, void *unused)
{
	struct IwnnClassState *mutState = (struct IwnnClassState *)(uintptr_t)state;
	const uint8_t *dicBytes = (const uint8_t *)dicHeader;
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHeader[10]);
	const uint8_t *tableBase = &dicBytes[IwnnSwap32(dicHeader[8])];
	uint16_t stride = (uint16_t)IwnnSwap32(dicHeader[11]);
	const uint8_t *entry;
	uint8_t typeFlag;
	const uint8_t *strBytes;
	uint8_t mode = 1;
	uint16_t prefixChars = 0;
	const uint8_t *prefixBytes = NULL;

	(void)unused;
	if (entryIdx >= maxEntries)
		return IWNN_MAKE_ERR(0x22, 0x21);
	entry = &tableBase[stride * entryIdx];
	typeFlag = entry[0] & 3u;
	if (typeFlag > 1u && typeFlag == 3u)
		return IWNN_MAKE_ERR(0x22, 0x21);

	/* Standalone signature verification wrapper used by RAM verifier callers. */
	strBytes = IwnnLearnGetQueueSlot(mutState, dicHeader, entryIdx, &mode);
	if (strBytes == NULL)
		return IWNN_MAKE_ERR(0x22, 0x21);
	(void)prefixChars;
	(void)prefixBytes;
	return 1;
}

static int LearnCheckSlotPrefix(struct IwnnClassState *state, const uint32_t *dicHdr,
				const uint16_t *keyWords, uint16_t keyChars,
				uint16_t entryIdx, uint8_t cmpMode, uint8_t isCand)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	const uint8_t *tableBase;
	uint16_t stride;
	const uint8_t *entry;
	uint8_t typeFlag;
	uint8_t yomiBytes;
	uint8_t candBytes;
	const uint8_t *cursor;
	const uint8_t *tableEnd;
	uint8_t span;
	uint8_t cmpBytes;
	uint16_t matchedBytes = 0;
	uint8_t inSpan = 0;
	const uint8_t *keyBytes = (const uint8_t *)keyWords;
	int diff;

	if (entryIdx >= maxEntries)
		return IWNN_MAKE_ERR(0x22, 0x21);
	tableBase = &dicBytes[IwnnSwap32(dicHdr[8])];
	stride = (uint16_t)IwnnSwap32(dicHdr[11]);
	entry = &tableBase[stride * entryIdx];
	typeFlag = entry[0] & 3u;
	switch ((int)typeFlag) {
	case 0:
	case 1:
	case 2:
		break;
	default:
		return IWNN_MAKE_ERR(0x22, 0x21);
	}
	if (cmpMode == 2u && keyChars == 0)
		return 1;

	yomiBytes = entry[2] & 0x7Fu;
	candBytes = entry[4] & 0x7Fu;
	if (isCand == 1u && candBytes == 0 && (entry[0] & 0x10u) != 0) {
		uint8_t meta;
		const uint16_t *yomi = (const uint16_t *)IwnnLearnGetQueueSlot(
			state, dicHdr, entryIdx, &meta);
		int cmp;
		if (yomi == NULL)
			return IWNN_MAKE_ERR(0x22, 0x21);
		IwnnHiraganaToKatakana(yomi, state->arena.conv.learn.slotMaskBuf, meta);
		cmp = IwnnStrNCmp(keyWords, state->arena.conv.learn.slotMaskBuf, (int16_t)keyChars);
		if (cmp < 0)
			return 0;
		return (cmp == 0) ? 1 : 2;
	}

	tableEnd = &tableBase[(uint32_t)maxEntries * stride - 1u];
	cursor = entry + 5;
	span = (uint8_t)(stride - 5u);
	cmpBytes = yomiBytes;
	if (isCand == 1u && candBytes > 0) {
		if (span > yomiBytes) {
			cursor += yomiBytes;
			span = (uint8_t)(span - yomiBytes);
		} else {
			uint8_t skipRem = yomiBytes;
			while (1) {
				const uint8_t *hdrByte = &cursor[span];
				if (hdrByte >= tableEnd)
					hdrByte = tableBase;
				cursor = hdrByte + 1;
				if (*hdrByte != 0)
					return IWNN_MAKE_ERR(0x22, 0x21);
				skipRem = (uint8_t)(skipRem - span);
				span = (uint8_t)(stride - 1u);
				if (span > skipRem) {
					cursor += skipRem;
					span = (uint8_t)(span - skipRem);
					break;
				}
			}
		}
		cmpBytes = candBytes;
	}

	{
		uint16_t targetBytes = (uint16_t)(2u * (keyChars & 0x7FFFu));
		diff = (int16_t)((int16_t)keyBytes[0] - (int16_t)cursor[0]);
		if (diff == 0) {
			while (1) {
				++inSpan;
				++matchedBytes;
				if (inSpan >= cmpBytes) {
					if (cmpBytes == targetBytes)
						return 1;
					return (cmpMode == 2u) ? 2 : (int16_t)(cmpMode + 1u);
				}
				if (matchedBytes >= targetBytes)
					break;
				++keyBytes;
				++cursor;
				if (inSpan >= span) {
					if (cursor >= tableEnd)
						cursor = tableBase;
					if (*cursor++ != 0)
						return IWNN_MAKE_ERR(0x22, 0x21);
					span = (uint8_t)(span + stride - 1u);
				}
				diff = (int16_t)((int16_t)keyBytes[0] - (int16_t)cursor[0]);
				if (diff != 0)
					break;
			}
		}
		if (diff != 0)
			return (diff < 0) ? 0 : 2;
		if (targetBytes >= cmpBytes)
			return 2;
		return (cmpMode == 2u) ? 1 : 0;
	}
}

static int16_t LearnCountSameYomiChain(struct IwnnClassState *state, const uint32_t *dicHdr,
				       uint16_t wordIdx)
{
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);
	int16_t count = 0;
	uint16_t tries;

	for (tries = 0; tries < maxEntries; ++tries) {
		const uint8_t *dicBytes = (const uint8_t *)dicHdr;
		uint16_t curMax = (uint16_t)IwnnSwap32(dicHdr[10]);
		struct IwnnLearnQueueMeta *meta;
		wordIdx = (uint16_t)(wordIdx + 1u);
		if (wordIdx >= maxEntries)
			wordIdx = 0;
		if (wordIdx == baseHead)
			return count;
		if (wordIdx >= curMax) {
			meta = NULL;
		} else {
			const uint8_t *tableBase = dicBytes + IwnnSwap32(dicHdr[8]);
			const uint8_t *e = tableBase + (uint16_t)IwnnSwap32(dicHdr[11]) * wordIdx;
			uint8_t tf = e[0] & 3u;
			state->arena.conv.learn.slot.typeFlags = tf;
			state->arena.conv.learn.slot.maskFlag = (e[0] >> 6) & 1u;
			switch ((int)tf) {
			case 0:
			case 1:
			case 2:
				meta = &state->arena.conv.learn.slot;
				break;
			default:
				meta = NULL;
				break;
			}
		}
		if (meta == NULL)
			return IWNN_MAKE_ERR(0x22, 0x58);
		if (meta->typeFlags != 0) {
			if (meta->maskFlag == 0)
				return count;
			++count;
			if (count >= IWNN_LEARN_CHAIN_MAX)
				return count;
		}
	}
	return 0;
}

static __attribute__((noinline)) int LearnCheckChainAvail(struct IwnnClassState *state, const uint32_t *dicHdr,
				uint16_t wordIdx)
{
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);
	uint16_t tries;
	int16_t ret = 0;

	for (tries = 0; tries < maxEntries; ++tries) {
		const uint8_t *dicBytes = (const uint8_t *)dicHdr;
		uint16_t curMax = (uint16_t)IwnnSwap32(dicHdr[10]);
		struct IwnnLearnQueueMeta *meta;
		wordIdx = (uint16_t)(wordIdx + 1u);
		if (wordIdx >= curMax)
			wordIdx = 0;
		if (wordIdx == baseHead)
			return 0;
		if (wordIdx >= curMax) {
			meta = NULL;
		} else {
			const uint8_t *tableBase = dicBytes + IwnnSwap32(dicHdr[8]);
			const uint8_t *e = tableBase + (uint16_t)IwnnSwap32(dicHdr[11]) * wordIdx;
			uint8_t tf = e[0] & 3u;
			state->arena.conv.learn.slot.typeFlags = tf;
			state->arena.conv.learn.slot.maskFlag = (e[0] >> 6) & 1u;
			switch ((int)tf) {
			case 0:
			case 1:
			case 2:
				meta = &state->arena.conv.learn.slot;
				break;
			default:
				meta = NULL;
				break;
			}
		}
		if (meta == NULL)
			return IWNN_MAKE_ERR(0x22, 0x57);
		if (meta->typeFlags != 0) {
			if (meta->maskFlag != 0)
				ret = 1;
			return ret;
		}
	}
	return 0;
}

static int LearnMatchChainWords(struct IwnnClassState *state, const uint32_t *dicHdr,
				    uint16_t wordIdx, const uint16_t *yomi, uint16_t yomiLen,
				    const uint16_t *kanji, uint8_t matchChain)
{
	uint16_t kanjiRem = (uint16_t)sce_paf_wcslen((const wchar_t *)kanji);
	uint16_t yomiRem = yomiLen;
	int16_t maxSteps = matchChain ? (int16_t)IwnnSwap32(dicHdr[9]) : 1;
	int16_t stepCount = 1;

	while (maxSteps-- != 0) {
		uint8_t len;
		uint8_t yLen;
		uint8_t cLen;
		const uint16_t *yPtr = (const uint16_t *)IwnnLearnGetQueueSlot(
			state, dicHdr, wordIdx, &len);
		const uint16_t *cPtr;
		int avail;

		if (yPtr == NULL)
			return IWNN_MAKE_ERR(0x22, 0x19);
		yLen = len;
		if (IwnnStrNCmp(yomi, yPtr, (int16_t)yLen) != 0)
			return 0;
		cPtr = IwnnLearnGetQueueCand(state, dicHdr, wordIdx, &len);
		if (cPtr == NULL)
			return IWNN_MAKE_ERR(0x22, 0x19);
		cLen = len;
		if (IwnnStrNCmp(kanji, cPtr, (int16_t)cLen) != 0)
			return 0;
		if (yomiRem == yLen && kanjiRem == cLen)
			return stepCount;
		if (yLen > yomiRem || cLen > kanjiRem)
			return 0;
		avail = LearnCheckChainAvail(state, dicHdr, wordIdx);
		if (avail <= 0)
			return (int16_t)avail;
		if (stepCount >= IWNN_LEARN_CHAIN_MAX)
			return 0;

		yomiRem = (uint16_t)(yomiRem - yLen);
		kanjiRem = (uint16_t)(kanjiRem - cLen);
		yomi += yLen;
		kanji += cLen;
		wordIdx = LearnNextActiveSlot(dicHdr, wordIdx);
		++stepCount;
	}
	return 0;
}

static int LearnReadSlotScore(struct IwnnClassState *state, struct IwnnWordStem *stem, uint8_t op)
{
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint16_t wordIdx = LearnQueueWordIdx(dicHdr, op, (uint16_t)stem->entryOffset);
	uint8_t steps = (stem->depth & 0x0Fu);
	uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);

	while (steps-- != 0)
		wordIdx = LearnNextActiveSlot(dicHdr, wordIdx);
	if (IwnnLearnReadQueueMeta(state, dicHdr, wordIdx) == NULL)
		return -10000;
	dicHdr = (const uint32_t *)stem->dicData;
	{
		uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
		int rawScore = ((int)wordIdx >= (int)baseHead)
			? ((int)wordIdx - (int)baseHead)
			: ((int)wordIdx - (int)baseHead + (int)maxEntries);
		return LearnScaleStemScore(stem, dicHdr, rawScore);
	}
}

static int LearnSequentialStep(struct IwnnClassState *state, const struct IwnnSearchKey *key,
			       struct IwnnWordStem *stem, uint8_t op, uint8_t chainFlag)
{
	const uint32_t *dicHdr;
	uint32_t dicVer;
	uint32_t queueOff;
	const uint8_t *qPtr;
	uint16_t curPos;
	uint32_t endPos;
	uint8_t exactSeen = 0;

	if ((stem->stemOpFlags & 0x0Fu) == 1u) {
		uint16_t startIdx = 0;
		uint16_t endIdx = 0;
		int found = LearnBinarySearchRange(
			state, (const uint32_t *)stem->dicData, op, key->reading, key->readingLen,
			&startIdx, &endIdx, &exactSeen);
		if (found < 0)
			return found;
		if (found == 0) {
			stem->stemOpFlags = exactSeen ? 3u : 4u;
			return 0;
		}
		stem->matchPos = startIdx;
		stem->subOffset = endIdx;
		curPos = startIdx;
		endPos = endIdx;
		dicHdr = (const uint32_t *)stem->dicData;
		dicVer = IwnnSwap32(dicHdr[1]);
	} else if ((stem->stemOpFlags & 0x0Fu) == 2u) {
		curPos = (uint16_t)(stem->entryOffset + 1u);
		dicHdr = (const uint32_t *)stem->dicData;
		dicVer = IwnnSwap32(dicHdr[1]);
		endPos = stem->subOffset;
	} else {
		stem->stemOpFlags = 3;
		return 0;
	}

	queueOff = (key->operation == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	qPtr = &((const uint8_t *)dicHdr)[queueOff + 2u * curPos];

	while (curPos <= endPos) {
		const uint32_t *curHdr = (const uint32_t *)stem->dicData;
		uint16_t wordIdx = IwnnReadBe16(qPtr);
		int cmpRes;

		if (op == 0u) {
			cmpRes = LearnCheckSlotPrefix(state, curHdr, key->reading, key->readingLen, wordIdx, 1u, 0);
			if (cmpRes == 2) {
				++curPos;
				qPtr += 2;
				continue;
			}
		} else if (op == 1u) {
			cmpRes = LearnCheckSlotPrefix(state, curHdr, key->reading, key->readingLen, wordIdx, 2u, 0);
			if (cmpRes == 2) {
				++curPos;
				qPtr += 2;
				continue;
			}
		} else if (op == 2u) {
			cmpRes = LearnMatchChainWords(state, curHdr, wordIdx, key->reading, key->readingLen, key->kanji, 0);
		} else {
			cmpRes = LearnCheckSlotPrefix(state, curHdr, key->reading, key->readingLen, wordIdx, 1u, 1u);
			if (cmpRes == 2) {
				++curPos;
				qPtr += 2;
				continue;
			}
		}

		if (cmpRes < 0)
			return cmpRes;

		if (cmpRes > 0) {
			const uint32_t *hitHdr = (const uint32_t *)stem->dicData;
			if (op == 2u) {
				int chainLen = LearnCountSameYomiChain(state, hitHdr, wordIdx);
				if (chainLen < 0)
					return chainLen;
				if (chainLen >= cmpRes) {
					stem->depth = (uint8_t)(cmpRes | (((uint8_t)(chainLen + 1)) << 4));
					stem->entryOffset = curPos;
					stem->stemOpFlags = 2;
					stem->loc.range.score = (uint16_t)LearnReadSlotScore(state, stem, op);
					if (dicVer == 0x30000u || dicVer == 0x40000u)
						LearnCopyQueueAttrRaw((const uint32_t *)stem->dicData, wordIdx, stem);
					return 1;
				}
			} else if (op == 3u) {
				if (LearnCheckWordHinsi(state, key, hitHdr, wordIdx) != 0) {
					stem->entryOffset = curPos;
					stem->stemOpFlags = 2;
					stem->depth = 16;
					stem->loc.range.score = (uint16_t)LearnReadSlotScore(state, stem, op);
					if (dicVer == 0x30000u || dicVer == 0x40000u)
						LearnCopyQueueAttrRaw((const uint32_t *)stem->dicData, wordIdx, stem);
					return 1;
				}
			} else if (LearnCheckWordHinsi(state, key, hitHdr, wordIdx) != 0) {
				int extCount = 1;
				uint32_t dType = IwnnGetDicType(stem);
				if ((dType == IWNN_DIC_TYPE_TAN_YOSOKU ||
				     dType == 0x00020003u ||
				     dType == IWNN_DIC_TYPE_COMPRESSED) &&
				    op == 0 && chainFlag == 1u) {
					const uint32_t *chHdr = (const uint32_t *)stem->dicData;
					const uint8_t *chBytes = (const uint8_t *)chHdr;
					const uint16_t *tailYomi = &key->reading[key->readingLen];
					uint16_t tailLen = (uint16_t)sce_paf_wcslen((const wchar_t *)tailYomi);
					if (tailLen != 0) {
						uint16_t usedCount = (uint16_t)IwnnSwap32(chHdr[9]);
						uint16_t lim = (uint16_t)(usedCount - 1u);
						uint16_t cIdx = wordIdx;
						const uint8_t *v4Ptr = NULL;
						uint16_t sumLen = 0;
						if (IwnnSwap32(chHdr[2]) == IWNN_DIC_TYPE_COMPRESSED &&
						    IwnnSwap32(chHdr[1]) == 0x40000u) {
							v4Ptr = &chBytes[82u * cIdx + IwnnSwap32(chHdr[14])];
							sumLen = (uint16_t)(*v4Ptr >> 1);
						}
						while (lim != 0) {
							int av = LearnCheckChainAvail(state, chHdr, cIdx);
							uint8_t nextYomiLen = 0;
							const uint16_t *nextYomi;
							if (av < 0) {
								extCount = av;
								break;
							}
							if (av == 0)
								break;
							cIdx = LearnNextActiveSlot(chHdr, cIdx);
							if (v4Ptr != NULL) {
								v4Ptr = &chBytes[82u * cIdx + IwnnSwap32(chHdr[14])];
								if (sumLen + (*v4Ptr >> 1) > 40u)
									break;
								sumLen = (uint16_t)(sumLen + (*v4Ptr >> 1));
							}
							nextYomi = (const uint16_t *)IwnnLearnGetQueueSlot(
								state, chHdr, cIdx, &nextYomiLen);
							if (nextYomi == NULL) {
								extCount = IWNN_MAKE_ERR(0x22, 0x56);
								break;
							}
							if (nextYomiLen > tailLen || IwnnStrNCmp(tailYomi, nextYomi, nextYomiLen) != 0)
								break;
							++extCount;
							if (nextYomiLen == tailLen || extCount >= 6)
								break;
							tailYomi += nextYomiLen;
							tailLen = (uint16_t)(tailLen - nextYomiLen);
							--lim;
						}
					}
				}
				if (extCount < 0)
					return extCount;
				stem->entryOffset = curPos;
				stem->stemOpFlags = 2;
				stem->depth = (uint8_t)(16u * (extCount & 0x0Fu));
				stem->loc.range.score = (uint16_t)LearnReadSlotScore(state, stem, op);
				if (dicVer == 0x30000u || dicVer == 0x40000u)
					LearnCopyQueueAttrRaw((const uint32_t *)stem->dicData, wordIdx, stem);
				return 1;
			}
		}
		++curPos;
		qPtr += 2;
	}
	stem->stemOpFlags = 3;
	return 0;
}

static int LearnPredictBinaryRange(struct IwnnClassState *state, const uint32_t *dicHdr,
				   const uint16_t *reading, uint16_t readingLen,
				   uint16_t *outStart, uint16_t *outEnd)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	const uint8_t *queueBytes = &dicBytes[IwnnSwap32(dicHdr[15])];
	uint16_t usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	uint16_t prefixBuf[42];
	uint16_t prefixLen = 0;
	const uint16_t *rp = reading;
	int hit = 0;
	int mid = 0;

	if (readingLen == 0)
		return 0;

	do {
		static const uint8_t s_surrLo[2] = { 0xD8, 0x00 };
		static const uint8_t s_surrHi[2] = { 0xDB, 0xFF };
		const uint8_t *b = (const uint8_t *)rp;
		int step = 1;
		int s;
		int lo = 0;
		int hi = (uint16_t)(usedCount - 1u);

		if ((b[0] > 0xD8u || (b[0] == 0xD8u && b[1] >= s_surrLo[1])) &&
		    (b[0] < 0xDBu || (b[0] == 0xDBu && b[1] <= s_surrHi[1]))) {
			step = (rp[1] != 0) ? 2 : 1;
		}

		for (s = 0; s < step; ++s) {
			uint16_t *dst = &prefixBuf[prefixLen];
			*dst = *rp++;
			++prefixLen;
		}
		prefixBuf[prefixLen] = 0;

		while (lo <= hi) {
			uint16_t w;
			int cmp;
			mid = (uint16_t)(lo + (hi - lo) / 2);
			w = IwnnReadBe16(&queueBytes[2u * mid]);
			cmp = LearnCheckSlotPrefix(state, dicHdr, prefixBuf, prefixLen, w, 1u, 0);
			if (cmp < 0)
				return IWNN_MAKE_ERR(0x22, 0x54);
			if (cmp == 1) {
				hit = 1;
				break;
			}
			if (cmp != 0) {
				lo = (uint16_t)(mid + 1);
			} else {
				hi = (uint16_t)(mid - 1);
				if (mid == 0)
					break;
			}
		}
	} while (!hit && prefixLen < readingLen);
	if (!hit)
		return 0;

	{
		int right;
		if (mid == 0) {
			right = 1;
			*outStart = 0u;
		} else {
			int left = mid - 1;
			const uint8_t *q = &queueBytes[2 * mid - 2];
			while (left >= 0) {
				uint16_t w = IwnnReadBe16(q);
				int cmp = LearnCheckSlotPrefix(state, dicHdr, prefixBuf, prefixLen, w, 1u, 0);
				if (cmp < 0)
					return IWNN_MAKE_ERR(0x22, 0x54);
				if (cmp == 2)
					break;
				q -= 2;
				--left;
			}
			if (left >= 0)
				*outStart = (uint16_t)(left + 1);
			else
				*outStart = 0u;
			right = mid + 1;
		}
		if (right < (int)usedCount) {
			uint16_t r = (uint16_t)right;
			const uint8_t *q = &queueBytes[2 * mid + 2];
			while ((int)r < (int)usedCount) {
				uint16_t w = IwnnReadBe16(q);
				int cmp = LearnCheckSlotPrefix(state, dicHdr, reading, readingLen, w, 1u, 0);
				if (cmp < 0)
					return IWNN_MAKE_ERR(0x22, 0x54);
				if (cmp == 0)
					break;
				q += 2;
				++r;
			}
			*outEnd = (uint16_t)(r - 1u);
		} else {
			*outEnd = (uint16_t)mid;
		}
	}
	return 1;
}

static __attribute__((noinline)) int LearnStepBestCand(
	struct IwnnClassState *state, const struct IwnnSearchKey *key,
	struct IwnnWordStem *stem, uint8_t op,
	const uint32_t *dicHdr, const uint8_t *queueBase,
	uint32_t *curPosPtr, uint32_t startPos, uint32_t endPos,
	int *outScore, uint8_t *outDepth)
{
	uint32_t curQueuePos = *curPosPtr;
	uint16_t curWordIdx;
	int curScore;
	int bestScore;
	uint32_t bestQueuePos = 0x7FFFFFFFu;
	int found = 0;
	int wrapped = 0;
	uint32_t idx;
	uint32_t limit;

	if (curQueuePos == 0xFFFFFFFFu)
		return 0;

	curWordIdx = IwnnReadBe16(&queueBase[2u * curQueuePos]);
	{
		int16_t stepRem = (int16_t)(*outDepth & 0x0Fu);
		if (stepRem != 0) {
			const uint32_t *stemHdr = (const uint32_t *)stem->dicData;
			int16_t step;
			for (step = 0; step < stepRem; ++step)
				curWordIdx = LearnNextActiveSlot(stemHdr, curWordIdx);
		}
	}
	curScore = LearnEvalWordScore(state, dicHdr, stem, curWordIdx);
	*outDepth = 16;

	if (endPos <= curQueuePos) {
		idx = startPos;
		limit = endPos;
		wrapped = 1;
	} else {
		idx = curQueuePos + 1u;
		limit = endPos;
	}
	bestScore = -10000;
	if (idx <= endPos) {
		while (1) {
			uint16_t w = IwnnReadBe16(&queueBase[2u * idx]);

			if (op == 2u) {
				int matchLen = LearnMatchChainWords(
					state, dicHdr, w,
					key->reading, key->readingLen, key->kanji, 1u);
				if (matchLen < 0)
					return matchLen;
				if (matchLen > 0) {
					int16_t chainLen = LearnCountSameYomiChain(state, dicHdr, w);
					if (chainLen < 0)
						return chainLen;
					if (chainLen >= matchLen) {
						int16_t k;
						int sc;
						for (k = 0; k < matchLen; ++k)
							w = LearnNextActiveSlot(dicHdr, w);
						sc = LearnEvalWordScore(state, dicHdr, stem, w);
						if (idx > *curPosPtr && sc == curScore) {
							if (LearnCheckWordHinsi(state, key, dicHdr, w) != 0) {
								bestScore = sc;
								bestQueuePos = idx;
								*outDepth = (uint8_t)(matchLen | (((uint8_t)(chainLen + 1)) << 4));
								found = 1;
							}
							break;
						}
						if (sc < curScore && (sc > bestScore || (sc == bestScore && idx < bestQueuePos))) {
							if (LearnCheckWordHinsi(state, key, dicHdr, w) != 0) {
								bestScore = sc;
								bestQueuePos = idx;
								*outDepth = (uint8_t)(matchLen | (((uint8_t)(chainLen + 1)) << 4));
								found = 1;
							}
						}
					}
				}
			} else {
				int sc = LearnEvalWordScore(state, dicHdr, stem, w);
				if (idx > *curPosPtr && sc == curScore) {
					if (LearnCheckWordHinsi(state, key, dicHdr, w) != 0) {
						bestScore = sc;
						bestQueuePos = idx;
						found = 1;
					}
					break;
				}
				if (sc < curScore && (sc > bestScore || (sc == bestScore && idx < bestQueuePos))) {
					if (LearnCheckWordHinsi(state, key, dicHdr, w) != 0) {
						found = 1;
						bestScore = sc;
						bestQueuePos = idx;
					}
				}
			}

			++idx;
			if (idx > limit && wrapped == 0) {
				if (*curPosPtr == startPos)
					break;
				idx = startPos;
				limit = *curPosPtr - 1u;
				wrapped = 1;
			}
			if (idx > limit)
				break;
		}
	}

	if (found != 0) {
		*curPosPtr = bestQueuePos;
		*outScore = bestScore;
		return 1;
	}
	*curPosPtr = 0xFFFFFFFFu;
	return 0;
}

static int LearnSearchNoCache(struct IwnnClassState *state, const struct IwnnSearchKey *key,
			      struct IwnnWordStem *stem, uint8_t op)
{
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint32_t queueOff = (key->operation == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	const uint8_t *queueBase = &dicBytes[queueOff];
	uint8_t phase;
	uint16_t startIdx;
	uint16_t endIdx;
	uint8_t exactSeen;
	int bestScore = -10000;
	uint8_t depthVal = 16;
	int16_t hit = 0;
	uint32_t bestPos = 0;

	if (queueBase == NULL)
		return 0;

	phase = stem->stemOpFlags & 0x0Fu;
	if (phase == 1u) {
		if (op == 2u) {
			int found = LearnPredictBinaryRange(
				state, dicHdr, key->reading, key->readingLen, &startIdx, &endIdx);
			uint16_t idx;
			if (found <= 0) {
				stem->stemOpFlags = 3;
				return found;
			}
			stem->matchPos = startIdx;
			stem->subOffset = endIdx;
			for (idx = startIdx; idx <= endIdx; ++idx) {
				uint16_t w = IwnnReadBe16(&queueBase[2u * idx]);
				const uint32_t *curHdr = (const uint32_t *)stem->dicData;
				int m = LearnMatchChainWords(
					state, curHdr, w,
					key->reading, key->readingLen, key->kanji, 1u);
				if (m < 0)
					return (int16_t)m;
				if (m > 0) {
					int c = LearnCountSameYomiChain(
						state, (const uint32_t *)stem->dicData, w);
					if (c < 0)
						return (int16_t)c;
					if (c >= m) {
						const uint32_t *chainDicHdr = (const uint32_t *)stem->dicData;
						int16_t k;
						int sc;
						for (k = 0; k < m; ++k)
							w = LearnNextActiveSlot(chainDicHdr, w);
						sc = LearnEvalWordScore(state, chainDicHdr, stem, w);
						if (sc > bestScore &&
						    LearnCheckWordHinsi(state, key, (const uint32_t *)stem->dicData, w) != 0) {
							bestScore = sc;
							depthVal = (uint8_t)(m | (((uint8_t)(c + 1)) << 4));
							bestPos = idx;
							hit = 1;
						}
					}
				}
			}
			stem->entryOffset = bestPos;
		} else {
			int found = LearnBinarySearchRange(
				state, dicHdr, op, key->reading, key->readingLen,
				&startIdx, &endIdx, &exactSeen);
			uint16_t idx;
			if (found <= 0) {
				stem->stemOpFlags = 3;
				return found;
			}
			stem->matchPos = startIdx;
			stem->subOffset = endIdx;
			for (idx = startIdx; idx <= endIdx; ++idx) {
				const uint32_t *curHdr = (const uint32_t *)stem->dicData;
				uint16_t w = IwnnReadBe16(&queueBase[2u * idx]);
				int sc = LearnEvalWordScore(state, curHdr, stem, w);
				if (sc > bestScore &&
				    LearnCheckWordHinsi(state, key, (const uint32_t *)stem->dicData, w) != 0) {
					bestScore = sc;
					depthVal = 16;
					hit = 1;
					bestPos = idx;
				}
			}
			stem->entryOffset = bestPos;
		}
	} else if (phase == 2u) {
		depthVal = stem->depth;
		hit = (int16_t)LearnStepBestCand(
			state, key, stem, op, dicHdr, queueBase,
			&stem->entryOffset, stem->matchPos, stem->subOffset,
			&bestScore, &depthVal);
	}

	if (hit == 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	stem->depth = depthVal;
	{
		const uint32_t *curHdr = (const uint32_t *)stem->dicData;
		uint16_t w = IwnnReadBe16(&queueBase[2u * stem->entryOffset]);
		uint8_t stepCount = depthVal & 0x0Fu;
		uint16_t k;
		for (k = 0; k < stepCount; ++k)
			w = LearnNextActiveSlot(curHdr, w);
		LearnCopyQueueAttrRaw(curHdr, w, stem);
		stem->stemOpFlags = 2;
		stem->loc.range.score = LearnScaleStemScore(stem, curHdr, bestScore);
	}
	return 1;
}

static int LearnSearchBasic(struct IwnnClassState *state, const struct IwnnSearchKey *key,
			    struct IwnnWordStem *stem, uint8_t op)
{
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint32_t dicVer = IwnnSwap32(dicHdr[1]);
	uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);
	const uint8_t *queueBase = &((const uint8_t *)dicHdr)[
		IwnnSwap32((key->operation == 3u) ? dicHdr[16] : dicHdr[15])];
	uint8_t phase = stem->stemOpFlags & 0x0Fu;
	uint16_t startIdx;
	uint16_t endIdx;
	uint8_t exactSeen = 0;
	uint16_t idx;
	uint32_t prevRank = 0;
	int firstPass = 0;
	uint32_t bestRank;
	const uint8_t *qPtr;
	int found = 0;

	if (phase == 1u) {
		int res = (op == 2u)
			? LearnPredictBinaryRange(state, dicHdr, key->reading, key->readingLen, &startIdx, &endIdx)
			: LearnBinarySearchRange(state, dicHdr, op, key->reading, key->readingLen,
						 &startIdx, &endIdx, &exactSeen);
		if (res <= 0) {
			stem->stemOpFlags = 3;
			if (res == 0 && op == 3u && exactSeen == 0)
				stem->stemOpFlags = 4;
			return res;
		}
		stem->matchPos = startIdx;
		stem->subOffset = endIdx;
		firstPass = 1;
	} else if (phase == 2u) {
		uint16_t prevW = IwnnReadBe16(&queueBase[2u * stem->entryOffset]);
		prevRank = prevW;
		if (prevRank < baseHead)
			prevRank += (uint16_t)IwnnSwap32(dicHdr[10]);
		startIdx = (uint16_t)stem->matchPos;
		endIdx = (uint16_t)stem->subOffset;
	} else {
		stem->stemOpFlags = 3;
		return 0;
	}

	bestRank = baseHead;
	if (key->mode == 2u)
		bestRank += (uint16_t)IwnnSwap32(((const uint32_t *)stem->dicData)[10]);
	qPtr = &queueBase[2u * startIdx];
	if (startIdx <= endIdx) {
		idx = startIdx;
		do {
			uint16_t w = IwnnReadBe16(qPtr);
			uint32_t rank = w;
			int cmpOk;

			if (rank < baseHead)
				rank += (uint16_t)IwnnSwap32(((const uint32_t *)stem->dicData)[10]);
			if (key->mode == 2u) {
				if (rank <= bestRank && (firstPass || prevRank < rank))
					cmpOk = 1;
				else
					cmpOk = 0;
			} else {
				if (rank >= bestRank && (firstPass || prevRank > rank))
					cmpOk = 1;
				else
					cmpOk = 0;
			}
			if (cmpOk) {
				const uint32_t *curHdr = (const uint32_t *)stem->dicData;
				int mRes;

				if (op == 2u) {
					mRes = LearnMatchChainWords(
						state, curHdr, w, key->reading, key->readingLen, key->kanji, 1u);
				} else if (op == 3u) {
					mRes = LearnCheckSlotPrefix(state, curHdr, key->reading, key->readingLen,
								    IwnnReadBe16(qPtr), 1u, 1u);
					if (mRes == 2)
						mRes = 0;
				} else {
					mRes = LearnCheckSlotPrefix(state, curHdr, key->reading, key->readingLen,
								    IwnnReadBe16(qPtr), 2u, 0);
					if (mRes == 2)
						mRes = 0;
				}
				if (mRes < 0)
					return mRes;
				if (mRes > 0) {
					if (op == 2u) {
						int c = LearnCountSameYomiChain(
							state, (const uint32_t *)stem->dicData, w);
						if (c < 0)
							return c;
						if (c >= mRes) {
							stem->entryOffset = idx;
							stem->depth = (uint8_t)(mRes | (((uint8_t)(c + 1)) << 4));
							if (dicVer == 0x30000u || dicVer == 0x40000u)
								LearnCopyQueueAttrRaw((const uint32_t *)stem->dicData, w, stem);
							bestRank = rank;
							found = 1;
						}
					} else if (op == 3u) {
						if (LearnCheckWordHinsi(state, key, (const uint32_t *)stem->dicData, w) != 0) {
							stem->entryOffset = idx;
							stem->depth = 16;
							if (dicVer == 0x30000u || dicVer == 0x40000u)
								LearnCopyQueueAttrRaw((const uint32_t *)stem->dicData, w, stem);
							bestRank = rank;
							found = 1;
						}
					} else {
						if (LearnCheckWordHinsi(state, key, (const uint32_t *)stem->dicData, w) != 0) {
							stem->entryOffset = idx;
							stem->depth = 16;
							if (dicVer == 0x30000u || dicVer == 0x40000u)
								LearnCopyQueueAttrRaw((const uint32_t *)stem->dicData, w, stem);
							bestRank = rank;
							found = 1;
						}
					}
				}
			}
			qPtr += 2;
			idx = (uint16_t)(idx + 1u);
		} while (idx <= (uint16_t)stem->subOffset);
	}

	if (!found) {
		stem->stemOpFlags = 3;
		return 0;
	}
	stem->stemOpFlags = 2;
	stem->loc.range.score = (uint16_t)LearnReadSlotScore(state, stem, op);
	return 1;
}

static int LearnSearchSorted(struct IwnnClassState *state, struct IwnnWordStem *stem)
{
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint32_t dicVer;
	uint16_t usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	uint8_t phase;
	int curLimit = 0x7FFFFFFF;
	int bestScore = -10000;
	uint16_t bestPos = 0;
	uint32_t idx;
	uint32_t endPos;
	const uint8_t *queueBase;

	if (usedCount == 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	dicVer = IwnnSwap32(dicHdr[1]);
	if (dicVer != 0x30000u && dicVer != 0x40000u) {
		stem->stemOpFlags = 3;
		return 0;
	}
	queueBase = &((const uint8_t *)dicHdr)[IwnnSwap32(dicHdr[15])];
	phase = stem->stemOpFlags & 0x0Fu;
	if (phase == 1u) {
		stem->matchPos = 0;
		endPos = (uint32_t)((uint16_t)IwnnSwap32(dicHdr[9]) - 1u);
		stem->subOffset = endPos;
	} else if (phase == 2u) {
		uint16_t curW = IwnnReadBe16(&queueBase[2u * stem->entryOffset]);
		curLimit = LearnEvalWordScore(state, dicHdr, stem, curW);
		endPos = stem->subOffset;
	} else {
		stem->stemOpFlags = 3;
		return 0;
	}

	idx = 0u;
	do {
		uint16_t w = IwnnReadBe16(&queueBase[2u * idx]);
		const uint32_t *curHdr = (const uint32_t *)stem->dicData;
		const uint8_t *attrBase = &((const uint8_t *)curHdr)[IwnnSwap32(curHdr[17])];
		const uint8_t *attrPtr = &attrBase[6u * w];
		if ((attrPtr[0] & 0x20u) != 0) {
			uint16_t baseHead = (uint16_t)IwnnSwap32(curHdr[12]);
			uint16_t maxEntries = (uint16_t)IwnnSwap32(curHdr[10]);
			int sc = (w >= baseHead) ? ((int)w - (int)baseHead)
						 : ((int)w - (int)baseHead + (int)maxEntries);
			uint32_t attrWord = LearnReadQueueAttrWord(curHdr, w);
			if (attrWord != 0 && maxEntries > 0) {
				int weight = IwnnLearnNormalizeScore(state, (int)attrWord);
				uint16_t hi = stem->yomiInfo;
				uint16_t lo = stem->loc.range.minScore;
				endPos = stem->subOffset;
				if (hi > lo)
					weight = (weight * (int)maxEntries) / (int)(hi - lo);
				sc += weight;
			}
			if (sc > bestScore && (sc < curLimit || (sc == curLimit && idx > stem->entryOffset))) {
				bestScore = sc;
				bestPos = (uint16_t)idx;
			}
		}
		idx = (uint16_t)(idx + 1u);
	} while (idx <= endPos);
	if (bestScore == -10000) {
		stem->stemOpFlags = 3;
		return 0;
	}
	stem->stemOpFlags = 2;
	stem->entryOffset = bestPos;
	stem->depth = 16;
	{
		const uint32_t *curHdr = (const uint32_t *)stem->dicData;
		uint32_t curVer = IwnnSwap32(curHdr[1]);
		stem->loc.range.score = LearnScaleStemScore(stem, curHdr, bestScore);
		if (curVer == 0x30000u || curVer == 0x40000u) {
			const uint8_t *qPtr = &queueBase[2u * bestPos];
			uint8_t *dst = (uint8_t *)&stem->wordId;
			dst[0] = (&((const uint8_t *)curHdr)[IwnnSwap32(curHdr[17])])[6u * IwnnReadBe16(qPtr)];
			dst[1] = (&((const uint8_t *)curHdr)[IwnnSwap32(curHdr[17])])[6u * IwnnReadBe16(qPtr) + 1u];
			dst[2] = (&((const uint8_t *)curHdr)[IwnnSwap32(curHdr[17])])[6u * IwnnReadBe16(qPtr) + 2u];
			dst[3] = (&((const uint8_t *)curHdr)[IwnnSwap32(curHdr[17])])[6u * IwnnReadBe16(qPtr) + 3u];
		}
	}
	stem->addHeader = NULL;
	return 1;
}

struct IwnnCharsetTable {
	uint16_t count;
	uint16_t pad;
	const uint16_t *src[20];
	const uint16_t *dst[20];
};

static __attribute__((always_inline)) inline int LearnFillPredictCacheLevels(struct IwnnClassState *state,
					      const struct IwnnSearchKey *key,
					      struct IwnnWordStem *stem,
					      struct IwnnSearchCache *cache,
					      const uint8_t *queueBase, uint8_t op)
{
	const struct IwnnCharsetTable *charsetTbl = (const struct IwnnCharsetTable *)key->charset;
	uint8_t allowCharset = ((cache->status & 1u) == 0) ? 1u : 0u;
	uint16_t charLen = key->readingCharLen;
	const uint16_t *curYomi = key->reading;
	uint8_t zeroStart = 0;
	uint8_t emptyPrev = 0;
	uint16_t lastHits = 0;
	uint16_t pos;

	if (cache->rangeIdx[0] == 0xFFFFu) {
		zeroStart = 1u;
		cache->rangeIdx[0] = 0;
	}
	for (pos = 0; pos < charLen; ++pos) {
		uint8_t exactSeen = 0;
		if (zeroStart == 0) {
			if ((pos != 0 && cache->rangeIdx[pos] == 0) || cache->rangeIdx[pos + 1] == 0)
				zeroStart = 1u;
		}
		if (zeroStart != 0) {
			uint16_t outS = 0;
			uint16_t outE = 0;
			uint16_t chBuf[41];

			if (pos == 0) {
				uint16_t writeIdx = 0;
				uint16_t chLen;
				int res;

				IwnnCharStrNCpy(chBuf, curYomi, 1);
				chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				res = LearnBinarySearchRange(
					state, (const uint32_t *)stem->dicData, op,
					chBuf, chLen, &outS, &outE, &exactSeen);
				if (res < 0) {
					cache->rangeIdx[1] = 0;
					stem->stemOpFlags = 3;
					return res;
				}
				if (res > 0) {
					cache->slots[0].candStart = outS;
					cache->slots[0].candEnd = outE;
					cache->slots[0].prefixPos = chLen;
					writeIdx = 1u;
				}
				cache->rangeIdx[1] = writeIdx;
				lastHits = writeIdx;
				if (emptyPrev == 0 && charsetTbl != NULL && allowCharset != 0) {
					uint16_t idx;
					uint16_t totalHits = writeIdx;
					for (idx = 0; idx < charsetTbl->count; ++idx) {
						if (IwnnCharStrNCmp(curYomi, charsetTbl->src[idx], 1) == 0) {
							IwnnStrCpy(chBuf, charsetTbl->dst[idx]);
							chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
							res = LearnBinarySearchRange(
								state, (const uint32_t *)stem->dicData, op,
								chBuf, chLen, &outS, &outE, &exactSeen);
							if (res < 0) {
								cache->rangeIdx[1] = writeIdx;
								stem->stemOpFlags = 3;
								return res;
							}
							if (res > 0) {
								if (writeIdx >= IWNN_LEARN_CACHE_MAX) {
									cache->rangeIdx[1] = 0;
									return IWNN_MAKE_ERR(0x2C, 0x20);
								}
								cache->slots[writeIdx].candStart = outS;
								cache->slots[writeIdx].candEnd = outE;
								cache->slots[writeIdx].prefixPos = chLen;
								if (totalHits == 0)
									cache->rangeIdx[0] = writeIdx;
								++writeIdx;
								cache->rangeIdx[1] = writeIdx;
								++totalHits;
							} else {
								cache->rangeIdx[1] = writeIdx;
							}
						}
					}
					lastHits = totalHits;
				}
			} else {
				uint16_t prevS = cache->rangeIdx[pos - 1];
				uint16_t prevE = cache->rangeIdx[pos];
				if (prevS == prevE) {
					cache->rangeIdx[pos + 1] = prevS;
					emptyPrev = 1u;
				} else {
					uint16_t writeIdx = prevE;
					uint16_t iter;
					uint16_t hitCount = 0;

					if ((cache->status & 1u) != 0) {
						writeIdx = prevS;
						cache->rangeIdx[pos] = prevS;
					}
					if (writeIdx > IWNN_LEARN_CACHE_MAX || prevS >= IWNN_LEARN_CACHE_MAX ||
					    prevE > IWNN_LEARN_CACHE_MAX)
						return IWNN_MAKE_ERR(0x2D, 0x20);

					for (iter = prevS; iter < prevE; ++iter) {
						struct IwnnSearchCacheSlot *sl = &cache->slots[iter];
						uint8_t baseLen = 0;
						uint16_t baseW = IwnnReadBe16(&queueBase[2u * sl->candStart]);
						const uint16_t *baseStr = (const uint16_t *)IwnnLearnGetQueueSlot(
							state, (const uint32_t *)stem->dicData, baseW, &baseLen);
						uint16_t *appendDst;
						uint16_t combLen;
						int res;

						if (baseStr == NULL)
							return IWNN_MAKE_ERR(0x22, 0x20);
						sce_paf_wcsncpy((wchar_t *)chBuf, (const wchar_t *)baseStr, sl->prefixPos);
						chBuf[sl->prefixPos] = 0;
						appendDst = &chBuf[sl->prefixPos];
						IwnnCharStrNCpy(appendDst, curYomi, 1);
						combLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
						res = LearnBinarySearchSlice(
							state, (const uint32_t *)stem->dicData, op,
							chBuf, combLen,
							(uint16_t)sl->candStart, (uint16_t)sl->candEnd,
							&outS, &outE, &exactSeen);
						if (res < 0) {
							cache->rangeIdx[pos + 1] = writeIdx;
							stem->stemOpFlags = 3;
							return res;
						}
						if (res > 0) {
							if (writeIdx >= IWNN_LEARN_CACHE_MAX) {
								cache->rangeIdx[pos + 1] = 0;
								return IWNN_MAKE_ERR(0x2C, 0x20);
							}
							cache->slots[writeIdx].candStart = outS;
							cache->slots[writeIdx].candEnd = outE;
							cache->slots[writeIdx].prefixPos = combLen;
							if (hitCount == 0)
								cache->rangeIdx[pos] = writeIdx;
							++writeIdx;
							cache->rangeIdx[pos + 1] = writeIdx;
							++hitCount;
						} else {
							cache->rangeIdx[pos + 1] = writeIdx;
						}

						if (emptyPrev == 0 && charsetTbl != NULL && allowCharset != 0) {
							uint16_t idx;
							for (idx = 0; idx < charsetTbl->count; ++idx) {
								if (IwnnCharStrNCmp(curYomi, charsetTbl->src[idx], 1) == 0) {
									const uint16_t *altStr = charsetTbl->dst[idx];
									uint16_t altLen = (uint16_t)sce_paf_wcslen((const wchar_t *)altStr);
									sce_paf_wcsncpy((wchar_t *)appendDst, (const wchar_t *)altStr, altLen);
									appendDst[altLen] = 0;
									combLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
									res = LearnBinarySearchSlice(
										state, (const uint32_t *)stem->dicData, op,
										chBuf, combLen,
										(uint16_t)sl->candStart, (uint16_t)sl->candEnd,
										&outS, &outE, &exactSeen);
									if (res < 0) {
										cache->rangeIdx[pos + 1] = writeIdx;
										stem->stemOpFlags = 3;
										return res;
									}
									if (res > 0) {
										if (writeIdx >= IWNN_LEARN_CACHE_MAX) {
											cache->rangeIdx[pos + 1] = 0;
											return IWNN_MAKE_ERR(0x2C, 0x20);
										}
										cache->slots[writeIdx].candStart = outS;
										cache->slots[writeIdx].candEnd = outE;
										cache->slots[writeIdx].prefixPos = combLen;
										++writeIdx;
										cache->rangeIdx[pos + 1] = writeIdx;
										++hitCount;
									} else {
										cache->rangeIdx[pos + 1] = writeIdx;
									}
								}
							}
						}
					}
					lastHits = hitCount;
				}
			}
		}
		++curYomi;
	}
	if (lastHits == 0 && cache->rangeIdx[charLen - 1] == cache->rangeIdx[charLen]) {
		stem->stemOpFlags = 3;
		return 0;
	}
	if (emptyPrev != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	return 1;
}

static __attribute__((noinline)) int LearnSearchWithCache(
	struct IwnnClassState *state, const struct IwnnSearchKey *key,
	struct IwnnWordStem *stem, uint8_t op, uint16_t dicIdx)
{
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)key->dicSet->dic[dicIdx].addDicHeader;
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint32_t queueOff = (key->operation == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	const uint8_t *queueBase = &((const uint8_t *)dicHdr)[queueOff];
	uint8_t phase;
	uint16_t sIdx;
	uint16_t eIdx;
	int bestScore = -10000;
	uint8_t depthVal = 16;
	int16_t bestSlot = 0;
	uint32_t bestPos = 0;
	int hit = 0;

	if (queueBase == NULL)
		return 0;

	phase = stem->stemOpFlags & 0x0Fu;
	if (phase == 1u) {
		int prep = LearnFillPredictCacheLevels(state, key, stem, cache, queueBase, op);
		if (prep <= 0)
			return prep;
	} else if (phase == 2u) {
		if ((cache->status & 2u) != 0) {
			cache->status &= ~2;
		} else {
			struct IwnnSearchCacheSlot *s = &cache->slots[stem->curLen];
			(void)LearnStepBestCand(
				state, key, stem, op, dicHdr, queueBase,
				&s->candBest, s->candStart, s->candEnd,
				&bestScore, &depthVal);
		}
	} else {
		stem->stemOpFlags = 3;
		return 0;
	}

	sIdx = cache->rangeIdx[key->readingCharLen - 1];
	eIdx = cache->rangeIdx[key->readingCharLen];
	if (sIdx >= IWNN_LEARN_CACHE_MAX || eIdx > IWNN_LEARN_CACHE_MAX)
		return IWNN_MAKE_ERR(0x2D, 0x20);
	if (sIdx < eIdx) {
		if ((stem->stemOpFlags & 0x0Fu) == 1u) {
			int firstScore = -10000;
			uint16_t firstSlot = 0;
			uint16_t sl;
			for (sl = sIdx; sl < eIdx; ++sl) {
				struct IwnnSearchCacheSlot *s = &cache->slots[sl];
				int localBest = -10000;
				uint16_t p;
				int slotOk = 0;
				for (p = (uint16_t)s->candStart; p <= (uint16_t)s->candEnd; ++p) {
					const uint32_t *curHdr = (const uint32_t *)stem->dicData;
					uint16_t w = IwnnReadBe16(&queueBase[2u * p]);
					int sc = LearnEvalWordScore(state, curHdr, stem, w);
					if (sc > localBest &&
					    LearnCheckWordHinsi(state, key, (const uint32_t *)stem->dicData, w) != 0) {
						localBest = sc;
						s->candBest = p;
						slotOk = 1;
					}
				}
				if (!slotOk)
					s->candBest = 0xFFFFFFFFu;
				if (firstScore == -10000) {
					firstScore = localBest;
					firstSlot = sl;
				}
			}
			if (firstScore == -10000) {
				stem->stemOpFlags = 3;
				return 0;
			}
			bestPos = cache->slots[firstSlot].candBest;
			bestScore = firstScore;
			bestSlot = (int16_t)firstSlot;
			cache->status |= 2u;
			hit = 1;
		} else {
			uint16_t sl;
			for (sl = sIdx; sl < eIdx; ++sl) {
				struct IwnnSearchCacheSlot *s = &cache->slots[sl];
				if (s->candBest != 0xFFFFFFFFu) {
					const uint32_t *curHdr = (const uint32_t *)stem->dicData;
					uint16_t p = (uint16_t)s->candBest;
					uint16_t w = IwnnReadBe16(&queueBase[2u * p]);
					int sc = LearnEvalWordScore(state, curHdr, stem, w);
					if (sc > bestScore) {
						bestScore = sc;
						hit = 1;
						bestSlot = (int16_t)sl;
						bestPos = p;
					}
				}
			}
		}
	}
	if (!hit) {
		stem->stemOpFlags = 3;
		return 0;
	}
	stem->depth = 16;
	stem->entryOffset = bestPos;
	{
		const uint32_t *curHdr = (const uint32_t *)stem->dicData;
		uint16_t w = IwnnReadBe16(&queueBase[2u * bestPos]);
		LearnCopyQueueAttrRaw(curHdr, w, stem);
		stem->curLen = (uint16_t)bestSlot;
		stem->stemOpFlags = 2;
		stem->loc.range.score = LearnScaleStemScore(stem, curHdr, bestScore);
	}
	return 1;
}

static __attribute__((noinline)) int LearnPopulatePredictCache(
	struct IwnnClassState *state, const struct IwnnSearchKey *key,
	struct IwnnWordStem *stem, uint8_t op, uint16_t dicIdx)
{
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)key->dicSet->dic[dicIdx].addDicHeader;
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint32_t dicVer = IwnnSwap32(dicHdr[1]);
	uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);
	uint32_t queueOff = (key->operation == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	const uint8_t *queueBase = &((const uint8_t *)dicHdr)[queueOff];
	uint8_t phase = stem->stemOpFlags & 0x0Fu;
	uint32_t prevRank = 0;
	uint32_t bestRank = baseHead;
	uint16_t sIdx;
	uint16_t eIdx;
	int found = 0;

	if (phase == 1u) {
		int prep = LearnFillPredictCacheLevels(state, key, stem, cache, queueBase, op);
		if (prep <= 0)
			return prep;
	} else if (phase == 2u) {
		uint16_t prevW = IwnnReadBe16(&queueBase[2u * stem->entryOffset]);
		prevRank = prevW;
		if (prevW < baseHead)
			prevRank = prevW + (uint16_t)IwnnSwap32(dicHdr[10]);
	} else {
		stem->stemOpFlags = 3;
		return 0;
	}

	sIdx = cache->rangeIdx[key->readingCharLen - 1];
	eIdx = cache->rangeIdx[key->readingCharLen];
	if (sIdx >= IWNN_LEARN_CACHE_MAX || eIdx > IWNN_LEARN_CACHE_MAX)
		return IWNN_MAKE_ERR(0x2D, 0x20);
	if (sIdx < eIdx) {
		uint16_t sl;
		if ((stem->stemOpFlags & 0x0Fu) == 1u) {
			cache->status |= 2u;
			eIdx = (uint16_t)(sIdx + 1u);
		}
		for (sl = sIdx; sl < eIdx; ++sl) {
			struct IwnnSearchCacheSlot *s = &cache->slots[sl];
			uint16_t p;
			for (p = (uint16_t)s->candStart; p <= (uint16_t)s->candEnd; ++p) {
				uint16_t w = IwnnReadBe16(&queueBase[2u * p]);
				uint32_t rank = w;
				if (w < baseHead)
					rank = w + (uint16_t)IwnnSwap32(((const uint32_t *)stem->dicData)[10]);
				if (rank >= bestRank &&
				    ((stem->stemOpFlags & 0x0Fu) == 1u ||
				     ((stem->stemOpFlags & 0x0Fu) == 2u && (cache->status & 2u) != 0) ||
				     prevRank > rank)) {
					uint8_t dummyLen = 0;
					if (IwnnLearnGetQueueSlot(
						    state, (const uint32_t *)stem->dicData, w,
						    &dummyLen) == NULL)
						return IWNN_MAKE_ERR(0x22, 0x20);
					if (LearnCheckWordHinsi(state, key, (const uint32_t *)stem->dicData, w) != 0) {
						stem->depth = 16;
						stem->entryOffset = p;
						if (dicVer == 0x30000u || dicVer == 0x40000u)
							LearnCopyQueueAttrRaw(
								(const uint32_t *)stem->dicData, w, stem);
						bestRank = rank;
						found = 1;
					}
				}
			}
		}
	}
	if ((stem->stemOpFlags & 0x0Fu) != 1u)
		cache->status &= ~2;
	if (!found) {
		stem->stemOpFlags = 3;
		return 0;
	}
	stem->stemOpFlags = 2;
	stem->loc.range.score = (uint16_t)LearnReadSlotScore(state, stem, op);
	return 1;
}

int IwnnSearchLearnDic(struct IwnnClassState *state, struct IwnnSearchKey *key,
		       struct IwnnWordStem *stem, uint8_t opFlag)
{
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint8_t op;
	uint32_t dicType;
	uint32_t dicVer;
	uint16_t dicIdx;

	if ((uint16_t)IwnnSwap32(dicHdr[9]) == 0) {
		stem->stemOpFlags = 4;
		return 0;
	}
	op = key->operation;
	dicType = IwnnGetDicType(stem);
	if (dicType == IWNN_DIC_TYPE_TAN_YOSOKU || dicType == 0x20003u) {
		const uint8_t *dicBytes = (const uint8_t *)dicHdr;
		if (op == 3u || op == 4u) {
			if ((int)key->readingLen > (int)(int16_t)(IwnnReadBe16(&dicBytes[26]) >> 1)) {
				stem->stemOpFlags = 4;
				return 0;
			}
		} else if ((op == 0 || op == 1u) &&
			   (int)key->readingLen > (int)(int16_t)(IwnnReadBe16(&dicBytes[22]) >> 1)) {
			stem->stemOpFlags = 4;
			return 0;
		}
	}

	switch (key->operation) {
	case 0:
		if (key->mode != 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		return LearnSequentialStep(state, key, stem, op, opFlag);
	case 1:
		if (key->mode == 2u) {
			if (dicType != IWNN_DIC_TYPE_COMPRESSED_LEARN &&
			    dicType != IWNN_DIC_TYPE_COMPRESSED &&
			    dicType != 0x20003u) {
				stem->stemOpFlags = 3;
				return 0;
			}
			if (key->readingLen != 0) {
				stem->stemOpFlags = 3;
				return 0;
			}
			return LearnSearchBasic(state, key, stem, op);
		}
		if (key->mode == 1u)
			return LearnSequentialStep(state, key, stem, op, 0);
		{
			struct IwnnDicSet *dicSet = key->dicSet;
			const struct IwnnDicInfo *entry = dicSet->dic;
			for (dicIdx = 0; dicIdx < IWNN_MAX_DICS; ++dicIdx, ++entry) {
				if (entry->handle == stem->dicData)
					break;
			}
			if (dicIdx == IWNN_MAX_DICS) {
				stem->stemOpFlags = 3;
				return 0;
			}

			dicVer = IwnnSwap32(dicHdr[1]);
			if (dicSet->dic[dicIdx].addDicHeader != NULL && key->readingLen != 0 &&
			    (dicSet->modeState & 1u) != 0) {
				int16_t res = (int16_t)((dicVer == 0x30000u || dicVer == 0x40000u)
					? LearnSearchWithCache(state, key, stem, op, dicIdx)
					: LearnPopulatePredictCache(state, key, stem, op, dicIdx));
				if (res == (int16_t)IWNN_MAKE_ERR(0x2C, 0x20)) {
					uint8_t *hdrCache = (uint8_t *)key->dicSet->dic[dicIdx].addDicHeader;
					uint32_t retryVer;
					hdrCache[0] |= 1u;
					retryVer = IwnnSwap32(((const uint32_t *)stem->dicData)[1]);
					res = (int16_t)((retryVer == 0x30000u || retryVer == 0x40000u)
						? LearnSearchWithCache(state, key, stem, key->operation, dicIdx)
						: LearnPopulatePredictCache(state, key, stem, key->operation, dicIdx));
				}
				return res;
			}
			return (int16_t)((dicVer == 0x30000u || dicVer == 0x40000u)
				? LearnSearchNoCache(state, key, stem, op)
				: LearnSearchBasic(state, key, stem, op));
		}
	case 2:
		if (IwnnGetDicType(stem) == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (key->mode != 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (IwnnGetDicType(stem) == IWNN_DIC_TYPE_COMPRESSED_LEARN || opFlag == 0)
			return LearnSequentialStep(state, key, stem, op, 0);
		if ((int)state->searchOpt.prevCount == IwnnRuleGetPos(state->dicSet.rHandle[0], 3))
			return LearnSearchSorted(state, stem);
		dicVer = IwnnSwap32(((const uint32_t *)stem->dicData)[1]);
		return (int16_t)((dicVer == 0x30000u || dicVer == 0x40000u)
			? LearnSearchNoCache(state, key, stem, key->operation)
			: LearnSearchBasic(state, key, stem, key->operation));
	case 3:
		if (key->mode != 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		switch (IwnnGetDicType(stem)) {
		case IWNN_DIC_TYPE_COMPRESSED:
		case IWNN_DIC_TYPE_COMPRESSED_LEARN:
			return LearnSearchBasic(state, key, stem, op);
		default:
			return LearnSequentialStep(state, key, stem, op, opFlag);
		}
	default:
		stem->stemOpFlags = 4;
		return 0;
	}
}

int IwnnLearnDeleteEntry(struct IwnnClassState *state, uint8_t *dicHeader, uint16_t wordIdx)
{
	uint32_t *dicHdr = (uint32_t *)(void *)dicHeader;
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t usedCount;
	int16_t deletedCount = 0;
	uint16_t i;

	if (wordIdx >= maxEntries)
		return IWNN_MAKE_ERR(0x22, 0x17);
	usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	if (usedCount == 0)
		return 0;
	if (usedCount > maxEntries)
		return IWNN_MAKE_ERR(0x22, 0x17);

	if (IwnnSwap32(dicHdr[2]) == IWNN_DIC_TYPE_COMPRESSED && usedCount > 1u) {
		uint16_t nextIdx = LearnNextActiveSlot(dicHdr, wordIdx);
		struct IwnnLearnQueueMeta *slotMeta;
		const uint8_t *base;
		const uint8_t *e;
		uint8_t tf;
		uint8_t mf;
		uint16_t queueEntryStride;
		if (nextIdx >= maxEntries)
			return IWNN_MAKE_ERR(0x22, 0x17);
		base = &dicHeader[IwnnSwap32(dicHdr[8])];
		queueEntryStride = (uint16_t)IwnnSwap32(dicHdr[11]);
		e = &base[(uint32_t)queueEntryStride * nextIdx];
		tf = e[0] & 3u;
		state->arena.conv.learn.slot.typeFlags = tf;
		mf = (e[0] >> 6) & 1u;
		state->arena.conv.learn.slot.maskFlag = mf;
		switch ((int)tf) {
		case 0:
		case 1:
		case 2:
			slotMeta = &state->arena.conv.learn.slot;
			break;
		default:
			slotMeta = NULL;
			break;
		}
		if (slotMeta == NULL)
			return IWNN_MAKE_ERR(0x22, 0x17);
		if (mf != 0) {
			uint8_t *clearBase = &dicHeader[IwnnSwap32(dicHdr[8])];
			uint16_t clearEntryStride = (uint16_t)IwnnSwap32(dicHdr[11]);
			uint8_t *ce = &clearBase[(uint32_t)clearEntryStride * nextIdx];
			*ce &= (uint8_t)~0x40u;
		}
	}

	{
		uint8_t *p = &dicHeader[IwnnSwap32(dicHdr[15])];
		for (i = 0; i < usedCount; ++i) {
			uint8_t *cur = p;
			uint16_t v = IwnnReadBe16(cur);
			p = cur + 2;
			if (v == wordIdx) {
				uint16_t rem = (uint16_t)(usedCount - i - 1u);
				uint16_t *dst = (uint16_t *)(void *)cur;
				uint16_t *src = (uint16_t *)(void *)p;
				uint16_t newUsed = (uint16_t)(usedCount - 1u);
				uint16_t k;
				*(uint16_t *)(void *)&dicHeader[54] =
					(uint16_t)(((wordIdx & 0x00FFu) << 8) | ((wordIdx & 0xFF00u) >> 8));
				*(uint16_t *)(void *)&dicHeader[52] =
					(uint16_t)(((newUsed & 0x00FFu) << 8) | ((newUsed & 0xFF00u) >> 8));
				for (k = 0; k < rem; ++k)
					*dst++ = *src++;
				deletedCount = 1;
				break;
			}
		}
	}

	{
		uint8_t *p = &dicHeader[IwnnSwap32(dicHdr[16])];
		for (i = 0; i < usedCount; ++i) {
			uint8_t *cur = p;
			uint16_t v = IwnnReadBe16(cur);
			p = cur + 2;
			if (v == wordIdx) {
				uint16_t rem = (uint16_t)(usedCount - i - 1u);
				uint16_t *dst = (uint16_t *)(void *)cur;
				uint16_t *src = (uint16_t *)(void *)p;
				uint16_t k;
				for (k = 0; k < rem; ++k)
					*dst++ = *src++;
				++deletedCount;
				{
					uint8_t *clearBase = &dicHeader[IwnnSwap32(dicHdr[8])];
					uint16_t clearStride = (uint16_t)IwnnSwap32(dicHdr[11]);
					uint8_t *ce = &clearBase[(uint32_t)clearStride * wordIdx];
					*ce = 0;
				}
				*(uint16_t *)(void *)&dicHeader[38] = *(uint16_t *)(void *)&dicHeader[52];
				break;
			}
		}
	}
	return (deletedCount == 1) ? IWNN_MAKE_ERR(0x22, 0x17) : deletedCount;
}

static uint8_t *LearnWriteRingBytes(struct IwnnClassState *state, uint8_t *dicBytes,
				    uint8_t *cursor, const uint8_t *src, uint8_t byteLen)
{
	uint32_t *dicHdr = (uint32_t *)(void *)dicBytes;
	uint16_t stride;
	uint8_t *tableBase;
	uint8_t span;
	uint8_t remain = byteLen;

	if (remain == 0)
		return cursor;

	stride = (uint16_t)IwnnSwap32(dicHdr[11]);
	tableBase = &dicBytes[IwnnSwap32(dicHdr[8])];
	if ((cursor - tableBase) % stride == 0) {
		if (cursor >= &tableBase[(uint32_t)stride * (uint16_t)IwnnSwap32(dicHdr[10]) - 1u])
			cursor = tableBase;
		if (*cursor != 0) {
			uint16_t evictIdx = (uint16_t)((cursor - tableBase) / stride);
			if (IwnnLearnDeleteEntry(state, dicBytes, evictIdx) < 0)
				return NULL;
		}
		*cursor++ = 0;
		stride = (uint16_t)IwnnSwap32(dicHdr[11]);
		tableBase = &dicBytes[IwnnSwap32(dicHdr[8])];
	}

	span = (uint8_t)(stride - (cursor - tableBase) % stride);
	if (span > remain)
		span = remain;
	sce_paf_memcpy(cursor, src, span);
	cursor += span;
	src += span;
	remain = (uint8_t)(remain - span);

	while (remain != 0) {
		uint8_t chunk;
		uint16_t curStride = (uint16_t)IwnnSwap32(dicHdr[11]);
		uint8_t *curBase = &dicBytes[IwnnSwap32(dicHdr[8])];
		if (cursor >= &curBase[(uint32_t)curStride * (uint16_t)IwnnSwap32(dicHdr[10]) - 1u])
			cursor = curBase;
		if (*cursor != 0) {
			uint16_t evictIdx = (uint16_t)((cursor - curBase) / curStride);
			if (IwnnLearnDeleteEntry(state, dicBytes, evictIdx) < 0)
				return NULL;
		}
		*cursor++ = 0;
		curStride = (uint16_t)IwnnSwap32(dicHdr[11]);
		chunk = ((int)remain > (int)curStride - 1) ? (uint8_t)(curStride - 1u) : remain;
		sce_paf_memcpy(cursor, src, chunk);
		cursor += chunk;
		src += chunk;
		remain = (uint8_t)(remain - chunk);
	}
	return cursor;
}

static int LearnInsertSlotData(struct IwnnClassState *state, uint8_t *dicBytes,
			       uint16_t wordIdx, const struct IwnnLearnAddParam *param,
			       uint8_t addFlag, uint8_t dupMode, int subMode, int auxMode)
{
	uint32_t *dicHdr = (uint32_t *)(void *)dicBytes;
	uint16_t usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t *dicWords = (uint16_t *)(void *)dicBytes;
	uint8_t *entry;
	uint8_t *cursor;
	uint32_t dicType;
	uint32_t dicVer;
	uint16_t beWordIdx;
	uint8_t *yomiQueueBytes;

	if (usedCount >= maxEntries)
		return IWNN_MAKE_ERR(0x22, 0x22);

	entry = &(&dicBytes[IwnnSwap32(dicHdr[8])])[(uint16_t)IwnnSwap32(dicHdr[11]) * (uint32_t)wordIdx];
	entry[1] = (uint8_t)((uint16_t)(((uint32_t)param->yomiHinsi << 7) | ((param->yomiLen & 0x3Fu) << 1)) >> 8);
	entry[2] = (uint8_t)(((uint32_t)param->yomiHinsi << 7) | ((param->yomiLen & 0x3Fu) << 1));
	yomiQueueBytes = &dicBytes[IwnnSwap32(dicHdr[15])];
	entry[3] = (uint8_t)((uint16_t)(((uint32_t)param->candHinsi << 7) | ((param->candLen & 0x3Fu) << 1)) >> 8);
	entry[4] = (uint8_t)(((uint32_t)param->candHinsi << 7) | ((param->candLen & 0x3Fu) << 1));

	dicType = IwnnSwap32(dicHdr[2]);
	cursor = LearnWriteRingBytes(
		state, dicBytes, entry + 5, (const uint8_t *)param->yomi,
		(uint8_t)(2u * (param->yomiLen & 0x7Fu)));
	if (cursor == NULL)
		return IWNN_MAKE_ERR(0x22, 0x22);

	cursor = LearnWriteRingBytes(
		state, dicBytes, cursor, (const uint8_t *)param->cand,
		(uint8_t)(2u * (param->candLen & 0x7Fu)));
	if (cursor == NULL)
		return IWNN_MAKE_ERR(0x22, 0x22);

	dicVer = IwnnSwap32(dicHdr[1]);
	if ((dicType == IWNN_DIC_TYPE_COMPRESSED && dicVer == 0x40000u) ||
	    (dicType == IWNN_DIC_TYPE_COMPRESSED && dicVer == 0x30000u)) {
		uint8_t *attrDst = &(&dicBytes[IwnnSwap32(dicHdr[17])])[6u * wordIdx];
		const uint8_t *attrSrc = (const uint8_t *)&param->subInfo;
		attrDst[0] = attrSrc[0];
		attrDst[1] = attrSrc[1];
		attrDst[2] = attrSrc[2];
		attrDst[3] = attrSrc[3];
		attrDst[4] = (uint8_t)((uint16_t)(((uint32_t)param->stemHinsi << 7) | ((param->stemLen & 0x3Fu) << 1)) >> 8);
		attrDst[5] = (uint8_t)(((uint32_t)param->stemHinsi << 7) | ((param->stemLen & 0x3Fu) << 1));
	}
	if ((dicType == IWNN_DIC_TYPE_COMPRESSED && dicVer == 0x40000u) ||
	    (dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN && dicVer == 0x30000u)) {
		uint8_t *yDst = &(&dicBytes[IwnnSwap32(dicHdr[14])])[82u * wordIdx];
		yDst[0] = (uint8_t)(2u * param->auxLen);
		yDst[1] = 0;
		sce_paf_memcpy(yDst + 2, param->aux, 2u * param->auxLen);
	}

	beWordIdx = (uint16_t)(((wordIdx & 0x00FFu) << 8) | ((wordIdx & 0xFF00u) >> 8));
	dicWords[27] = beWordIdx;
	if (dicType == IWNN_DIC_TYPE_COMPRESSED) {
		uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
		uint16_t nextHead = (uint16_t)((((int)(cursor - &dicBytes[IwnnSwap32(dicHdr[8])] - 1)) / stride) + 1);
		if (nextHead >= (uint16_t)IwnnSwap32(dicHdr[10]))
			nextHead = 0;
		dicWords[25] = (uint16_t)(((nextHead & 0x00FFu) << 8) | ((nextHead & 0xFF00u) >> 8));
	}

	/* Binary search insert position in yomi queue */
	{
		int lo = 0;
		int hi = (int)(uint16_t)IwnnSwap32(dicHdr[9]);
		uint16_t curUsed = (uint16_t)hi;
		uint16_t nextUsed;
		uint8_t flags;
		uint16_t *qWords;

		while (lo < hi) {
			uint16_t mid = (uint16_t)(lo + (hi - lo) / 2);
			uint16_t mWord = IwnnReadBe16(&yomiQueueBytes[2u * mid]);
			uint8_t slotLen = 0;
			const uint16_t *mYomi = (const uint16_t *)IwnnLearnGetQueueSlot(
				state, dicHdr, mWord, &slotLen);
			int cmp;
			if (mYomi == NULL)
				return IWNN_MAKE_ERR(0x22, 0x22);
			cmp = IwnnStrCmp(param->yomi, mYomi);
			if (cmp > 0) {
				lo = (uint16_t)(mid + 1u);
			} else if (cmp == 0 && dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
				const uint16_t *mCand = IwnnLearnGetQueueCand(state, dicHdr, mWord, &slotLen);
				if (mCand == NULL)
					return IWNN_MAKE_ERR(0x22, 0x22);
				if (IwnnStrCmp(param->cand, mCand) > 0)
					lo = (uint16_t)(mid + 1u);
				else
					hi = mid;
			} else {
				hi = mid;
			}
		}

		nextUsed = (uint16_t)(curUsed + 1u);
		dicWords[26] = (uint16_t)(((nextUsed & 0x00FFu) << 8) | ((nextUsed & 0xFF00u) >> 8));
		entry = &(&dicBytes[IwnnSwap32(dicHdr[8])])[(uint16_t)IwnnSwap32(dicHdr[11]) * (uint32_t)wordIdx];
		flags = (uint8_t)(((uint32_t)(auxMode & 1) << 4) | ((uint32_t)(subMode & 1) << 7));
		flags |= (uint8_t)(((addFlag == 1u) ? 1u : 0u) << 6);
		entry[0] = (uint8_t)(flags | ((dupMode == 0u) ? 1u : 2u));

		qWords = (uint16_t *)(void *)yomiQueueBytes;
		if (hi < (int)curUsed) {
			uint16_t count = (uint16_t)(curUsed - (uint16_t)hi);
			uint16_t *dst = &qWords[(uint16_t)hi + count];
			uint16_t *src = dst - 1;
			uint16_t i;
			for (i = 0; i < count; ++i)
				*dst-- = *src--;
		}
		qWords[hi] = beWordIdx;

		/* Binary search insert position in cand queue */
		{
			uint8_t *candQueueBytes = &dicBytes[IwnnSwap32(dicHdr[16])];
			uint16_t *cqWords = (uint16_t *)(void *)candQueueBytes;
			int clo = 0;
			int chi = (int)curUsed;

			while (clo < chi) {
				uint16_t mid = (uint16_t)(clo + (chi - clo) / 2);
				uint16_t mWord = IwnnReadBe16(&candQueueBytes[2u * mid]);
				uint8_t slotLen = 0;
				const uint16_t *mCand = IwnnLearnGetQueueCand(state, dicHdr, mWord, &slotLen);
				if (mCand == NULL)
					return IWNN_MAKE_ERR(0x22, 0x22);
				if (IwnnStrCmp(param->cand, mCand) > 0)
					clo = (uint16_t)(mid + 1u);
				else
					chi = mid;
			}
			if (chi < (int)curUsed) {
				uint16_t count = (uint16_t)(curUsed - (uint16_t)chi);
				uint16_t *dst = &cqWords[(uint16_t)chi + count];
				uint16_t *src = dst - 1;
				uint16_t i;
				for (i = 0; i < count; ++i)
					*dst-- = *src--;
			}
			cqWords[chi] = beWordIdx;
		}
	}

	dicWords[19] = dicWords[26];
	return 0;
}

int IwnnLearnAddWordEntry(struct IwnnClassState *state, const void *wordInfo,
			  uint8_t addFlag, uint8_t dupMode, int subMode, int auxMode)
{
	struct IwnnLearnAddParam *param = (struct IwnnLearnAddParam *)(uintptr_t)wordInfo;
	struct IwnnDicSet *dicSet = &state->dicSet;
	uint8_t *dicBytes = NULL;
	uint32_t *dicHdr = NULL;
	int16_t dicIdx;
	uint16_t usedCount;
	uint16_t wordIdx = 0;
	uint8_t exactSeen = 0;
	uint16_t startIdx = 0;
	uint16_t endIdx = 0;
	int compressedMask = 0;
	int err;

	if (auxMode == 1) {
		for (dicIdx = 0; dicIdx < IWNN_MAX_DICS; ++dicIdx) {
			uint32_t *h = (uint32_t *)dicSet->dic[dicIdx].handle;
			if (h != NULL) {
				uint8_t t = dicSet->dic[dicIdx].type;
				if (t != IWNN_DIC_MEM_ROM && t != IWNN_DIC_MEM_RAM) {
					uint32_t dType = (t == IWNN_DIC_MEM_EXTFILE) ? h[0] : IwnnSwap32(h[2]);
					if (dType == IWNN_DIC_TYPE_COMPRESSED) {
						dicHdr = h;
						break;
					}
				}
			}
		}
	} else {
		for (dicIdx = 0; dicIdx < IWNN_MAX_DICS; ++dicIdx) {
			uint32_t *h = (uint32_t *)dicSet->dic[dicIdx].handle;
			if (h != NULL) {
				uint8_t t = dicSet->dic[dicIdx].type;
				if (t != IWNN_DIC_MEM_ROM && t != IWNN_DIC_MEM_RAM) {
					uint32_t dType = (t == IWNN_DIC_MEM_EXTFILE) ? h[0] : IwnnSwap32(h[2]);
					if (dType == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
						dicHdr = h;
						break;
					}
				}
			}
		}
	}
	if (dicHdr == NULL)
		return IWNN_MAKE_ERR(0x18, 0x15);
	dicBytes = (uint8_t *)(void *)dicHdr;

	usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	if (auxMode == 1) {
		uint32_t needBytes = 2u * param->yomiLen + 2u * param->candLen + 5u;
		uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
		int slotsNeeded = 1;
		uint16_t head = (uint16_t)IwnnSwap32(dicHdr[12]);
		int16_t i;

		if (needBytes > stride) {
			uint16_t extra = (uint16_t)(needBytes - stride);
			slotsNeeded = (uint16_t)(extra / (stride - 1) + 1);
			if ((extra % (stride - 1)) != 0)
				slotsNeeded = (uint16_t)(slotsNeeded + 1);
		}
		wordIdx = head;
		for (i = 0; i < slotsNeeded; ++i) {
			if (state->learnIterLocked != 0) {
				uint16_t lo = state->learnIterStart;
				uint16_t hi = state->learnIterEnd;
				if ((uint32_t)lo < (uint32_t)hi) {
					if (lo >= head || hi <= head)
						return IWNN_MAKE_ERR(0x36, 0x53);
				} else if (lo >= head && hi <= head) {
					return IWNN_MAKE_ERR(0x36, 0x53);
				}
			}
			head = (uint16_t)(head + 1u);
			if (head == (uint16_t)IwnnSwap32(dicHdr[10]))
				head = 0;
		}
	} else {
		uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
		uint16_t stride;
		const uint8_t *tableBase;
		uint16_t i;

		if (usedCount >= maxEntries)
			return IWNN_MAKE_ERR(0x20, 0x15);
		stride = (uint16_t)IwnnSwap32(dicHdr[11]);
		tableBase = &dicBytes[IwnnSwap32(dicHdr[8])];
		for (i = 0; i < maxEntries; ++i) {
			if ((tableBase[(uint32_t)stride * i] & 3u) == 0)
				break;
		}
		if (i >= maxEntries)
			return IWNN_MAKE_ERR(0x22, 0x15);
		wordIdx = i;

		if (usedCount != 0) {
			uint16_t yLen = (uint16_t)sce_paf_wcslen((const wchar_t *)param->yomi);
			err = LearnBinarySearchRange(
				state, dicHdr, 0, param->yomi, yLen,
				&startIdx, &endIdx, &exactSeen);
			if (err < 0)
				return err;
			if (err > 0) {
				uint16_t qIdx;
				const uint8_t *qPtr = &dicBytes[IwnnSwap32(dicHdr[15]) + 2u * startIdx];
				for (qIdx = startIdx; qIdx <= endIdx; ++qIdx, qPtr += 2) {
					uint16_t candWord = IwnnReadBe16(qPtr);
					int m = LearnMatchChainWords(
						state, dicHdr, candWord, param->yomi,
						(uint16_t)sce_paf_wcslen((const wchar_t *)param->yomi),
						param->cand, 0);
					if (m < 0)
						return m;
					if (m == 1) {
						const struct IwnnLearnQueueMeta *meta = NULL;
						if (candWord < (uint16_t)IwnnSwap32(dicHdr[10])) {
							const uint8_t *e = &(&dicBytes[IwnnSwap32(dicHdr[8])])[(uint16_t)IwnnSwap32(dicHdr[11]) * (uint32_t)candWord];
							uint8_t tf = e[0] & 3u;
							state->arena.conv.learn.slot.typeFlags = tf;
							state->arena.conv.learn.slot.foreHinsi = (uint16_t)((((uint32_t)e[1] << 8) | e[2]) >> 7);
							state->arena.conv.learn.slot.backHinsi = (uint16_t)((((uint32_t)e[3] << 8) | e[4]) >> 7);
							if (tf != 0 && tf <= 2u)
								meta = &state->arena.conv.learn.slot;
						}
						if (meta == NULL)
							return IWNN_MAKE_ERR(0x22, 0x15);
						if (param->yomiHinsi == meta->foreHinsi &&
						    param->candHinsi == meta->backHinsi)
							return IWNN_MAKE_ERR(0x21, 0x15);
					}
				}
			}
		}
	}

	if (auxMode == 1) {
		err = IwnnLearnDeleteEntry(state, dicBytes, wordIdx);
		if (err < 0)
			return err;
	}
	{
		uint16_t cLen;
		if (IwnnStrCmp(param->yomi, param->cand) == 0 ||
		    ((cLen = (uint16_t)sce_paf_wcslen((const wchar_t *)param->yomi)),
		     (uint16_t)sce_paf_wcslen((const wchar_t *)param->cand) == cLen &&
		     (IwnnHiraganaToKatakana(param->yomi, state->arena.conv.learn.slotMaskBuf, cLen),
		      IwnnStrCmp(param->cand, state->arena.conv.learn.slotMaskBuf) == 0) &&
		     ((compressedMask = 1), 1))) {
			param->candLen = 0;
		}
	}

	err = LearnInsertSlotData(
		state, dicBytes, wordIdx, param, addFlag, dupMode, (uint8_t)subMode, compressedMask);
	if (err >= 0) {
		if (IwnnSwap32(dicHdr[2]) == IWNN_DIC_TYPE_COMPRESSED) {
			struct IwnnSearchCache *cache =
				(struct IwnnSearchCache *)dicSet->dic[dicIdx].addDicHeader;
			if (cache != NULL) {
				cache->status = 0;
				cache->stepCount = 0;
				cache->rangeIdx[0] = 0;
				cache->rangeIdx[1] = 0;
			}
		}
		return 0;
	}
	return err;
}
