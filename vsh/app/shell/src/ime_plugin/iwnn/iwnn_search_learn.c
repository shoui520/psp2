#include "iwnn_internal.h"

#define IWNN_LEARN_CACHE_MAX	50u
#define IWNN_LEARN_CHAIN_MAX	5

static inline uint16_t LearnNextActiveSlot(const uint32_t *dicHdr, uint16_t wordIdx)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	const uint8_t *tableBase = &dicBytes[IwnnSwap32(dicHdr[8])];
	uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
	uint16_t tries;

	if (maxEntries == 0)
		return 0;
	for (tries = 0; tries < maxEntries; ++tries) {
		wordIdx = (uint16_t)(wordIdx + 1u);
		if (wordIdx >= maxEntries)
			wordIdx = 0;
		if ((tableBase[stride * wordIdx] & 3u) != 0)
			return wordIdx;
	}
	return 0;
}

static inline uint16_t LearnQueueWordIdx(const uint32_t *dicHdr, uint8_t op, uint32_t queuePos)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint32_t queueOff = (op == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);

	return IwnnReadBe16(&dicBytes[queueOff + 2u * queuePos]);
}

static uint32_t LearnReadQueueAttrWord(const uint32_t *dicHdr, uint16_t wordIdx)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	const uint8_t *p = &dicBytes[IwnnSwap32(dicHdr[17]) + 6u * wordIdx];

	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void LearnCopyQueueAttrToStem(const uint32_t *dicHdr, uint16_t wordIdx,
				     struct IwnnWordStem *stem)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	const uint8_t *p = &dicBytes[IwnnSwap32(dicHdr[17]) + 6u * wordIdx];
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
		uint16_t hi = stem->stemInfo;
		uint16_t lo = stem->yomiInfo;
		if (hi > lo)
			weight = (weight * (int)maxEntries) / (int)(hi - lo);
		score += weight;
	}
	return score;
}

static inline uint16_t LearnScaleStemScore(const struct IwnnWordStem *stem, const uint32_t *dicHdr,
				    int rawScore)
{
	uint32_t dicType = IwnnSwap32(dicHdr[2]);
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	int16_t lo = (int16_t)stem->loc.range.minScore;
	int16_t hi = (int16_t)stem->yomiInfo;
	int16_t outScore = (int16_t)stem->loc.range.score;
	int16_t val;

	if (dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
		val = (int16_t)stem->loc.range.minScore;
	} else if (maxEntries > 1u) {
		val = (int16_t)((rawScore * (int)(stem->yomiInfo - stem->loc.range.minScore)) /
				(int)(maxEntries - 1u) + (int)stem->loc.range.minScore);
	} else {
		val = (int16_t)stem->yomiInfo;
	}
	if (val >= outScore)
		outScore = (val > hi) ? hi : val;
	(void)lo;
	return (uint16_t)outScore;
}

static int LearnCheckWordHinsi(struct IwnnClassState *state, const struct IwnnSearchKey *key,
			       const uint32_t *dicHdr, uint16_t wordIdx)
{
	const struct IwnnLearnQueueMeta *meta = IwnnLearnReadQueueMeta(state, dicHdr, wordIdx);
	uint16_t foreHinsi = 0;
	uint16_t backHinsi = 0;

	if (meta != NULL) {
		struct IwnnLearnWork *lw = &state->arena.conv.learn;
		foreHinsi = lw->slot.foreHinsi;
		backHinsi = lw->slot.backHinsi;
	}
	return IwnnCheckHinsiFilter(key, foreHinsi, backHinsi);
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
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHeader[10]);
	const uint8_t *entry = &tableBase[stride * wordIdx];
	uint8_t typeFlag = entry[0] & 3u;
	uint8_t yomiCharLen = (entry[2] >> 1) & 0x3Fu;
	uint8_t yomiBytes = entry[2] & 0x7Fu;
	uint32_t ringEnd = (uint32_t)maxEntries * stride - 1u;
	const uint8_t *cursor = entry + 5;
	const uint8_t *tableEnd = tableBase + ringEnd;
	uint8_t *dst = (uint8_t *)lw->slotStrBuf;
	uint8_t firstChunk;
	uint8_t remain;
	uint8_t i;

	if (typeFlag == 0 || typeFlag == 3u || yomiCharLen > 40u)
		return NULL;

	*outMeta = yomiCharLen;
	firstChunk = (uint8_t)(stride - 5u);
	if (firstChunk > yomiBytes)
		firstChunk = yomiBytes;
	for (i = 0; i < firstChunk; ++i)
		*dst++ = *cursor++;

	remain = (uint8_t)(yomiBytes - firstChunk);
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
	lw->slotStrBuf[yomiCharLen] = 0;
	return (uint8_t *)lw->slotStrBuf;
}

const uint16_t *IwnnLearnGetQueueCand(struct IwnnClassState *state,
				      const uint32_t *dicHeader, uint16_t wordIdx,
				      uint8_t *outLen)
{
	struct IwnnLearnWork *lw = &state->arena.conv.learn;
	const uint8_t *dicBytes = (const uint8_t *)dicHeader;
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHeader[10]);
	const uint8_t *tableBase = &dicBytes[IwnnSwap32(dicHeader[8])];
	uint16_t stride = (uint16_t)IwnnSwap32(dicHeader[11]);
	const uint8_t *entry;
	uint8_t typeFlag;
	uint8_t yomiBytes;
	uint8_t candBytes;
	uint8_t yomiCharLen;
	uint8_t candCharLen;
	uint32_t ringEnd;
	const uint8_t *cursor;
	const uint8_t *tableEnd;
	uint8_t firstChunk;
	uint8_t skipRemain;
	uint8_t copyRemain;
	uint8_t *dst;
	uint8_t firstSpan;
	uint8_t i;

	if (wordIdx >= maxEntries)
		return NULL;
	entry = &tableBase[stride * wordIdx];
	typeFlag = entry[0] & 3u;
	lw->slot.typeFlags = typeFlag;
	yomiBytes = entry[2] & 0x7Fu;
	lw->slot.yomiByteLen = yomiBytes;
	yomiCharLen = (entry[2] >> 1) & 0x3Fu;
	lw->slot.yomiCharLen = yomiCharLen;
	candBytes = entry[4] & 0x7Fu;
	lw->slot.candByteLen = candBytes;
	candCharLen = (entry[4] >> 1) & 0x3Fu;
	lw->slot.candCharLen = candCharLen;

	if (typeFlag == 0 || typeFlag > 2u)
		return NULL;
	if (yomiCharLen > 40u || candCharLen > 40u)
		return NULL;

	if (candCharLen == 0) {
		const uint16_t *yomi = (const uint16_t *)IwnnLearnGetQueueSlot(
			state, dicHeader, wordIdx, outLen);
		if (yomi == NULL)
			return NULL;
		if ((entry[0] & 0x10u) != 0) {
			*outLen = (uint8_t)IwnnCharStrLen(yomi);
			IwnnHiraganaToKatakana(yomi, lw->slotMaskBuf, *outLen);
			return lw->slotMaskBuf;
		}
		return yomi;
	}

	firstChunk = (uint8_t)(stride - 5u);
	if (firstChunk > yomiBytes)
		firstChunk = yomiBytes;
	cursor = entry + 5 + firstChunk;
	ringEnd = (uint32_t)maxEntries * stride - 1u;
	tableEnd = tableBase + ringEnd;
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

	firstSpan = (uint8_t)(stride - (uint8_t)((cursor - tableBase) % stride));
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

	*outLen = candCharLen;
	lw->slotStrBuf[candCharLen] = 0;
	return lw->slotStrBuf;
}

struct IwnnLearnQueueMeta *IwnnLearnReadQueueMeta(struct IwnnClassState *state,
						  const uint32_t *dicHeader, uint16_t wordIdx)
{
	struct IwnnLearnWork *lw = &state->arena.conv.learn;
	const uint8_t *dicBytes = (const uint8_t *)dicHeader;
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHeader[10]);
	const uint8_t *entry;
	uint8_t typeFlag;

	if (wordIdx >= maxEntries)
		return NULL;
	entry = &dicBytes[IwnnSwap32(dicHeader[8]) + (uint16_t)IwnnSwap32(dicHeader[11]) * wordIdx];
	typeFlag = entry[0] & 3u;
	lw->slot.wordIdx = wordIdx;
	lw->slot.typeFlags = typeFlag;
	lw->slot.foreHinsi = (uint16_t)(((uint16_t)entry[1] << 8) | entry[2]) >> 7;
	lw->slot.backHinsi = (uint16_t)(((uint16_t)entry[3] << 8) | entry[4]) >> 7;
	lw->slot.yomiByteLen = entry[2] & 0x7Fu;
	lw->slot.yomiCharLen = (entry[2] >> 1) & 0x3Fu;
	lw->slot.candByteLen = entry[4] & 0x7Fu;
	lw->slot.candCharLen = (entry[4] >> 1) & 0x3Fu;
	lw->slot.maskFlag = (entry[0] & 0x40u) != 0 ? 1u : 0u;
	if (typeFlag == 0 || typeFlag > 2u)
		return NULL;
	return &lw->slot;
}

static int LearnCompareQueueItem(struct IwnnClassState *state, const uint32_t *dicHdr,
				 uint8_t op, uint16_t wordIdx, const uint16_t *targetStr,
				 uint16_t targetLen, uint8_t *outEntryLen)
{
	const uint8_t *slotStr;

	if (op == 3u)
		slotStr = (const uint8_t *)IwnnLearnGetQueueCand(state, dicHdr, wordIdx, outEntryLen);
	else
		slotStr = IwnnLearnGetQueueSlot(state, dicHdr, wordIdx, outEntryLen);
	if (slotStr == NULL)
		return IWNN_MAKE_ERR(0x22, 0x20);
	return IwnnStrNCmp(targetStr, (const uint16_t *)slotStr, (int16_t)targetLen);
}

static int LearnBinarySearchRange(struct IwnnClassState *state, const uint32_t *dicHdr,
				  uint8_t op, const uint16_t *targetStr, uint16_t targetLen,
				  uint16_t *outStart, uint16_t *outEnd, uint8_t *outExactSeen)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint32_t queueOff = (op == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	const uint8_t *queueBytes = &dicBytes[queueOff];
	uint16_t usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	int lo = 0;
	int hi = (int)usedCount - 1;
	uint8_t entryLen = 0;
	int mid = 0;
	int found = 0;

	*outExactSeen = 0;
	if (op > 3u)
		return IWNN_MAKE_ERR(0x09, 0x20);
	if (usedCount == 0)
		return 0;

	while (lo <= hi) {
		int cmp;
		uint16_t wordIdx;
		mid = (uint16_t)(lo + (hi - lo) / 2);
		wordIdx = IwnnReadBe16(&queueBytes[2u * mid]);
		cmp = LearnCompareQueueItem(state, dicHdr, op, wordIdx, targetStr, targetLen, &entryLen);
		if (cmp <= IWNN_MAKE_ERR(0x22, 0x20))
			return cmp;
		if (op != 1u && cmp == 0) {
			if (*outExactSeen == 0 && targetLen <= entryLen)
				*outExactSeen = 1u;
			if (targetLen > entryLen) {
				lo = (uint16_t)(mid + 1);
				continue;
			}
			if (targetLen < entryLen) {
				if (mid == 0)
					break;
				hi = (uint16_t)(mid - 1);
				continue;
			}
		} else if (cmp != 0) {
			if (cmp >= 0) {
				lo = (uint16_t)(mid + 1);
				continue;
			}
			if (mid == 0)
				break;
			hi = (uint16_t)(mid - 1);
			continue;
		}
		found = 1;
		break;
	}
	if (!found)
		return 0;

	{
		int left = mid - 1;
		while (left >= 0) {
			uint16_t w = IwnnReadBe16(&queueBytes[2u * left]);
			int cmp = LearnCompareQueueItem(state, dicHdr, op, w, targetStr, targetLen, &entryLen);
			if (cmp <= IWNN_MAKE_ERR(0x22, 0x20))
				return cmp;
			if (op == 1u) {
				if (cmp != 0)
					break;
			} else {
				if (cmp == 0 && targetLen > entryLen)
					cmp = 1;
				if (cmp > 0)
					break;
			}
			--left;
		}
		*outStart = (left >= 0) ? (uint16_t)(left + 1) : 0u;
	}
	{
		int right = mid + 1;
		while (right < (int)usedCount) {
			uint16_t w = IwnnReadBe16(&queueBytes[2u * right]);
			int cmp = LearnCompareQueueItem(state, dicHdr, op, w, targetStr, targetLen, &entryLen);
			if (cmp <= IWNN_MAKE_ERR(0x22, 0x20))
				return cmp;
			if (op == 1u) {
				if (cmp != 0)
					break;
			} else {
				if (cmp == 0 && targetLen < entryLen)
					cmp = -1;
				if (cmp < 0)
					break;
			}
			++right;
		}
		*outEnd = (uint16_t)(right - 1);
	}
	return 1;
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
	uint8_t entryLen = 0;
	int mid = 0;
	int found = 0;

	*outOutOfRange = 0;
	if (lo > hi)
		return 0;

	while (lo <= hi) {
		uint16_t w;
		int cmp;
		mid = (uint16_t)(lo + (hi - lo) / 2);
		w = IwnnReadBe16(&queueBytes[2u * mid]);
		cmp = LearnCompareQueueItem(state, dicHdr, op, w, targetStr, targetLen, &entryLen);
		if (cmp <= IWNN_MAKE_ERR(0x22, 0x20))
			return cmp;
		if (cmp == 0) {
			found = 1;
			break;
		}
		if (cmp >= 0) {
			lo = (uint16_t)(mid + 1);
		} else {
			if (mid == 0)
				return 0;
			hi = (uint16_t)(mid - 1);
		}
	}
	if (!found)
		return 0;

	{
		int left = mid - 1;
		while (left >= 0) {
			uint16_t w = IwnnReadBe16(&queueBytes[2u * left]);
			int cmp = LearnCompareQueueItem(state, dicHdr, op, w, targetStr, targetLen, &entryLen);
			if (cmp <= IWNN_MAKE_ERR(0x22, 0x20))
				return cmp;
			if (cmp != 0)
				break;
			--left;
		}
		*outStart = (left >= 0) ? (uint16_t)(left + 1) : 0u;
	}
	{
		int right = mid + 1;
		while (right < (int)usedCount) {
			uint16_t w = IwnnReadBe16(&queueBytes[2u * right]);
			int cmp = LearnCompareQueueItem(state, dicHdr, op, w, targetStr, targetLen, &entryLen);
			if (cmp <= IWNN_MAKE_ERR(0x22, 0x20))
				return cmp;
			if (cmp != 0)
				break;
			++right;
		}
		*outEnd = (uint16_t)(right - 1);
	}
	return 1;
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
	const uint8_t *tableBase = &dicBytes[IwnnSwap32(dicHdr[8])];
	uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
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
	entry = &tableBase[stride * entryIdx];
	typeFlag = entry[0] & 3u;
	if (typeFlag == 0 || typeFlag == 3u)
		return IWNN_MAKE_ERR(0x22, 0x21);
	if (cmpMode == 2u && keyChars == 0)
		return 1;

	yomiBytes = entry[2] & 0x7Fu;
	candBytes = entry[4] & 0x7Fu;
	if (isCand == 1u && candBytes == 0 && (entry[0] & 0x10u) != 0) {
		uint8_t meta = 0;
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

static int LearnCountSameYomiChain(struct IwnnClassState *state, const uint32_t *dicHdr,
				   uint16_t wordIdx)
{
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);
	int16_t count = 0;
	uint16_t tries;

	if (maxEntries == 0)
		return 0;
	for (tries = 0; tries < maxEntries; ++tries) {
		const struct IwnnLearnQueueMeta *meta;
		wordIdx = (uint16_t)(wordIdx + 1u);
		if (wordIdx >= maxEntries)
			wordIdx = 0;
		if (wordIdx == baseHead)
			break;
		meta = IwnnLearnReadQueueMeta(state, dicHdr, wordIdx);
		if (meta == NULL)
			return IWNN_MAKE_ERR(0x22, 0x58);
		if (state->arena.conv.learn.slot.typeFlags != 0) {
			if (state->arena.conv.learn.slot.maskFlag == 0)
				break;
			++count;
			if (count >= IWNN_LEARN_CHAIN_MAX)
				break;
		}
	}
	return count;
}

static __attribute__((noinline)) int LearnCheckChainAvail(struct IwnnClassState *state, const uint32_t *dicHdr,
				uint16_t wordIdx)
{
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);
	uint16_t tries;

	if (maxEntries == 0)
		return 0;
	for (tries = 0; tries < maxEntries; ++tries) {
		const struct IwnnLearnQueueMeta *meta;
		wordIdx = (uint16_t)(wordIdx + 1u);
		if (wordIdx >= maxEntries)
			wordIdx = 0;
		if (wordIdx == baseHead)
			return 0;
		meta = IwnnLearnReadQueueMeta(state, dicHdr, wordIdx);
		if (meta == NULL)
			return IWNN_MAKE_ERR(0x22, 0x57);
		if (state->arena.conv.learn.slot.typeFlags != 0)
			return (state->arena.conv.learn.slot.maskFlag != 0) ? 1 : 0;
	}
	return 0;
}

static int LearnMatchChainWords(struct IwnnClassState *state, const uint32_t *dicHdr,
				uint16_t wordIdx, const uint16_t *yomi, uint16_t yomiLen,
				const uint16_t *kanji, uint8_t matchChain)
{
	uint16_t kanjiRem = (uint16_t)sce_paf_wcslen((const wchar_t *)kanji);
	uint16_t yomiRem = yomiLen;
	int maxSteps = matchChain ? (int16_t)IwnnSwap32(dicHdr[9]) : 1;
	int16_t stepCount = 1;

	while (maxSteps > 0) {
		uint8_t yLen = 0;
		uint8_t cLen = 0;
		const uint16_t *yPtr = (const uint16_t *)IwnnLearnGetQueueSlot(
			state, dicHdr, wordIdx, &yLen);
		const uint16_t *cPtr;
		int avail;

		if (yPtr == NULL)
			return IWNN_MAKE_ERR(0x22, 0x19);
		if (IwnnStrNCmp(yomi, yPtr, yLen) != 0)
			return 0;
		cPtr = IwnnLearnGetQueueCand(state, dicHdr, wordIdx, &cLen);
		if (cPtr == NULL)
			return IWNN_MAKE_ERR(0x22, 0x19);
		if (IwnnStrNCmp(kanji, cPtr, cLen) != 0)
			return 0;
		if (yomiRem == yLen && kanjiRem == cLen)
			return stepCount;
		if (yLen > yomiRem || cLen > kanjiRem)
			return 0;
		avail = LearnCheckChainAvail(state, dicHdr, wordIdx);
		if (avail <= 0)
			return avail;
		if (stepCount >= IWNN_LEARN_CHAIN_MAX)
			return 0;

		yomiRem = (uint16_t)(yomiRem - yLen);
		kanjiRem = (uint16_t)(kanjiRem - cLen);
		yomi += yLen;
		kanji += cLen;
		wordIdx = LearnNextActiveSlot(dicHdr, wordIdx);
		++stepCount;
		--maxSteps;
	}
	return 0;
}

static int LearnReadSlotScore(struct IwnnClassState *state, struct IwnnWordStem *stem, uint8_t op)
{
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint16_t wordIdx = LearnQueueWordIdx(dicHdr, op, stem->entryOffset);
	uint8_t steps = (stem->depth & 0x0Fu);
	int16_t baseHead = (int16_t)IwnnSwap32(dicHdr[12]);
	int16_t maxEntries = (int16_t)IwnnSwap32(dicHdr[10]);

	while (steps > 0) {
		wordIdx = LearnNextActiveSlot(dicHdr, wordIdx);
		--steps;
	}
	if (IwnnLearnReadQueueMeta(state, dicHdr, wordIdx) == NULL)
		return -10000;
	{
		int rawScore = ((int)wordIdx >= (int)baseHead)
			? ((int)wordIdx - (int)baseHead)
			: ((int)wordIdx - (int)baseHead + (int)maxEntries);
		return (int16_t)LearnScaleStemScore(stem, dicHdr, rawScore);
	}
}

static int LearnSequentialStep(struct IwnnClassState *state, const struct IwnnSearchKey *key,
			       struct IwnnWordStem *stem, uint8_t op, uint8_t chainFlag)
{
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint32_t dicVer = IwnnSwap32(dicHdr[1]);
	uint32_t queueOff = (op == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	uint16_t curPos;
	uint16_t endPos;
	uint8_t exactSeen = 0;

	if ((stem->stemOpFlags & 0x0Fu) == 1u) {
		uint16_t startIdx = 0;
		uint16_t endIdx = 0;
		int found = LearnBinarySearchRange(
			state, dicHdr, op, key->reading, key->readingLen,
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
	} else if ((stem->stemOpFlags & 0x0Fu) == 2u) {
		curPos = (uint16_t)(stem->entryOffset + 1u);
		endPos = (uint16_t)stem->subOffset;
	} else {
		stem->stemOpFlags = 3;
		return 0;
	}

	while (curPos <= endPos) {
		uint16_t wordIdx = IwnnReadBe16(&dicBytes[queueOff + 2u * curPos]);
		int cmpRes;

		if (op == 1u)
			cmpRes = LearnCheckSlotPrefix(state, dicHdr, key->reading, key->readingLen, wordIdx, 2u, 0);
		else if (op == 2u)
			cmpRes = LearnMatchChainWords(state, dicHdr, wordIdx, key->reading, key->readingLen, key->kanji, 0);
		else if (op == 3u)
			cmpRes = LearnCheckSlotPrefix(state, dicHdr, key->reading, key->readingLen, wordIdx, 1u, 1u);
		else
			cmpRes = LearnCheckSlotPrefix(state, dicHdr, key->reading, key->readingLen, wordIdx, 1u, 0);

		if (cmpRes < 0)
			return cmpRes;
		if (op != 2u && cmpRes == 2)
			cmpRes = 0;

		if (cmpRes > 0) {
			if (op == 2u) {
				int chainLen = LearnCountSameYomiChain(state, dicHdr, wordIdx);
				if (chainLen < 0)
					return (int16_t)chainLen;
				if (chainLen >= cmpRes) {
					stem->depth = (uint8_t)(cmpRes | (16 * (chainLen + 1)));
					stem->entryOffset = curPos;
					stem->stemOpFlags = 2;
					stem->loc.range.score = (uint16_t)LearnReadSlotScore(state, stem, op);
					if (dicVer == 0x30000u || dicVer == 0x40000u)
						LearnCopyQueueAttrToStem(dicHdr, wordIdx, stem);
					return 1;
				}
			} else if (LearnCheckWordHinsi(state, key, dicHdr, wordIdx) != 0) {
				int extCount = 1;
				if (op == 0 && chainFlag == 1u) {
					uint32_t dType = IwnnGetDicType(stem);
					if (dType == IWNN_DIC_TYPE_AI_YOSOKU ||
					    dType == IWNN_DIC_TYPE_TAN_YOSOKU ||
					    dType == IWNN_DIC_TYPE_COMPRESSED) {
						const uint16_t *tailYomi = &key->reading[key->readingLen];
						uint16_t tailLen = (uint16_t)sce_paf_wcslen((const wchar_t *)tailYomi);
						if (tailLen != 0) {
							uint16_t usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
							uint16_t lim = (usedCount > 0) ? (uint16_t)(usedCount - 1u) : 0u;
							uint16_t cIdx = wordIdx;
							uint16_t sumLen = 0;
							if (IwnnSwap32(dicHdr[2]) == IWNN_DIC_TYPE_COMPRESSED && dicVer == 0x40000u)
								sumLen = (uint16_t)(dicBytes[82u * cIdx + IwnnSwap32(dicHdr[14])] >> 1);
							while (lim > 0) {
								int av = LearnCheckChainAvail(state, dicHdr, cIdx);
								uint8_t nextYomiLen = 0;
								const uint16_t *nextYomi;
								if (av < 0) {
									extCount = av;
									break;
								}
								if (av == 0)
									break;
								cIdx = LearnNextActiveSlot(dicHdr, cIdx);
								if (IwnnSwap32(dicHdr[2]) == IWNN_DIC_TYPE_COMPRESSED && dicVer == 0x40000u) {
									uint16_t segLen = (uint16_t)(dicBytes[82u * cIdx + IwnnSwap32(dicHdr[14])] >> 1);
									if (sumLen + segLen > 40u)
										break;
									sumLen = (uint16_t)(sumLen + segLen);
								}
								nextYomi = (const uint16_t *)IwnnLearnGetQueueSlot(
									state, dicHdr, cIdx, &nextYomiLen);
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
				}
				if (extCount < 0)
					return extCount;
				stem->entryOffset = curPos;
				stem->stemOpFlags = 2;
				stem->depth = (uint8_t)(16u * (extCount & 0x0Fu));
				stem->loc.range.score = (uint16_t)LearnReadSlotScore(state, stem, op);
				if (dicVer == 0x30000u || dicVer == 0x40000u)
					LearnCopyQueueAttrToStem(dicHdr, wordIdx, stem);
				return 1;
			}
		}
		++curPos;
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
	uint16_t pos = 0;
	int hit = 0;
	int mid = 0;

	if (readingLen == 0)
		return 0;

	while (!hit && prefixLen < readingLen) {
		const uint8_t *b = (const uint8_t *)&reading[pos];
		int step = (b[0] >= 0xD8u && b[0] <= 0xDBu && reading[pos + 1u] != 0) ? 2 : 1;
		int s;
		int lo = 0;
		int hi = (int)usedCount - 1;

		for (s = 0; s < step; ++s) {
			prefixBuf[prefixLen++] = reading[pos++];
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
				if (mid == 0)
					break;
				hi = (uint16_t)(mid - 1);
			}
		}
	}
	if (!hit)
		return 0;

	{
		int left = mid - 1;
		while (left >= 0) {
			uint16_t w = IwnnReadBe16(&queueBytes[2u * left]);
			int cmp = LearnCheckSlotPrefix(state, dicHdr, prefixBuf, prefixLen, w, 1u, 0);
			if (cmp < 0)
				return IWNN_MAKE_ERR(0x22, 0x54);
			if (cmp == 2)
				break;
			--left;
		}
		*outStart = (left >= 0) ? (uint16_t)(left + 1) : 0u;
	}
	{
		int right = mid + 1;
		while (right < (int)usedCount) {
			uint16_t w = IwnnReadBe16(&queueBytes[2u * right]);
			int cmp = LearnCheckSlotPrefix(state, dicHdr, reading, readingLen, w, 1u, 0);
			if (cmp < 0)
				return IWNN_MAKE_ERR(0x22, 0x54);
			if (cmp == 0)
				break;
			++right;
		}
		*outEnd = (uint16_t)(right - 1);
	}
	return 1;
}

static int LearnStepBestCand(struct IwnnClassState *state, const struct IwnnSearchKey *key,
			     struct IwnnWordStem *stem, uint8_t op,
			     uint32_t *curPosPtr, uint32_t startPos, uint32_t endPos,
			     int *outScore, uint8_t *outDepth)
{
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint32_t curQueuePos = *curPosPtr;
	uint16_t curWordIdx;
	int curScore;
	int bestScore = -10000;
	uint32_t bestQueuePos = 0x7FFFFFFFu;
	int found = 0;
	int wrapped = 0;
	uint32_t idx;
	uint32_t limit;

	if (curQueuePos == 0xFFFFFFFFu)
		return 0;

	curWordIdx = LearnQueueWordIdx(dicHdr, op, curQueuePos);
	{
		uint8_t stepRem = *outDepth & 0x0Fu;
		while (stepRem > 0) {
			curWordIdx = LearnNextActiveSlot(dicHdr, curWordIdx);
			--stepRem;
		}
	}
	curScore = LearnEvalWordScore(state, dicHdr, stem, curWordIdx);
	*outDepth = 16;

	if (endPos <= curQueuePos) {
		idx = startPos;
		limit = curQueuePos - 1u;
		wrapped = 1;
	} else {
		idx = curQueuePos + 1u;
		limit = endPos;
	}

	while (idx <= limit) {
		uint16_t w = LearnQueueWordIdx(dicHdr, op, idx);
		int sc;
		uint8_t candDepth = 16;
		int chainLen = 0;
		int matchLen = 0;

		int skipCand = 0;

		if (op == 2u) {
			matchLen = LearnMatchChainWords(
				state, dicHdr, w, key->reading, key->readingLen, key->kanji, 1u);
			if (matchLen < 0)
				return matchLen;
			if (matchLen == 0) {
				skipCand = 1;
			} else {
				chainLen = LearnCountSameYomiChain(state, dicHdr, w);
				if (chainLen < 0)
					return (int16_t)chainLen;
				if (chainLen < matchLen) {
					skipCand = 1;
				} else {
					int k;
					for (k = 0; k < matchLen; ++k)
						w = LearnNextActiveSlot(dicHdr, w);
					candDepth = (uint8_t)(matchLen | (16 * (chainLen + 1)));
				}
			}
		}

		if (!skipCand) {
			sc = LearnEvalWordScore(state, dicHdr, stem, w);
			if (idx > curQueuePos && sc == curScore) {
				if (LearnCheckWordHinsi(state, key, dicHdr, w) != 0) {
					*curPosPtr = idx;
					*outScore = sc;
					if (op == 2u)
						*outDepth = candDepth;
					return 1;
				}
				break;
			}
			if (sc < curScore && (sc > bestScore || (sc == bestScore && idx < bestQueuePos))) {
				if (LearnCheckWordHinsi(state, key, dicHdr, w) != 0) {
					found = 1;
					bestScore = sc;
					bestQueuePos = idx;
					if (op == 2u)
						*outDepth = candDepth;
				}
			}
		}

		++idx;
		if (idx > limit && wrapped == 0) {
			if (curQueuePos == startPos)
				break;
			idx = startPos;
			limit = curQueuePos - 1u;
			wrapped = 1;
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
	uint8_t phase = stem->stemOpFlags & 0x0Fu;
	uint16_t startIdx = 0;
	uint16_t endIdx = 0;
	uint8_t exactSeen = 0;
	int bestScore = -10000;
	uint8_t depthVal = 16;
	int hit = 0;

	if (phase == 1u) {
		int found = (op == 2u)
			? LearnPredictBinaryRange(state, dicHdr, key->reading, key->readingLen, &startIdx, &endIdx)
			: LearnBinarySearchRange(state, dicHdr, op, key->reading, key->readingLen,
						 &startIdx, &endIdx, &exactSeen);
		if (found <= 0) {
			stem->stemOpFlags = 3;
			return found;
		}
		stem->matchPos = startIdx;
		stem->subOffset = endIdx;
		{
			uint16_t idx;
			uint32_t bestPos = 0;
			for (idx = startIdx; idx <= endIdx; ++idx) {
				uint16_t w = LearnQueueWordIdx(dicHdr, op, idx);
				int sc;
				uint8_t d = 16;

				if (op == 2u) {
					int m = LearnMatchChainWords(
						state, dicHdr, w, key->reading, key->readingLen, key->kanji, 1u);
					int c;
					int k;
					if (m < 0)
						return m;
					if (m == 0)
						continue;
					c = LearnCountSameYomiChain(state, dicHdr, w);
					if (c < 0)
						return (int16_t)c;
					if (c < m)
						continue;
					for (k = 0; k < m; ++k)
						w = LearnNextActiveSlot(dicHdr, w);
					d = (uint8_t)(m | (16 * (c + 1)));
				}
				sc = LearnEvalWordScore(state, dicHdr, stem, w);
				if (sc > bestScore && LearnCheckWordHinsi(state, key, dicHdr, w) != 0) {
					bestScore = sc;
					bestPos = idx;
					depthVal = d;
					hit = 1;
				}
			}
			stem->entryOffset = bestPos;
		}
	} else if (phase == 2u) {
		uint32_t pos = stem->entryOffset;
		depthVal = stem->depth;
		hit = LearnStepBestCand(
			state, key, stem, op, &pos,
			stem->matchPos, stem->subOffset, &bestScore, &depthVal);
		if (hit < 0)
			return hit;
		stem->entryOffset = pos;
	}

	if (hit == 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	stem->depth = depthVal;
	stem->stemOpFlags = 2;
	LearnCopyQueueAttrToStem(
		dicHdr,
		LearnQueueWordIdx(dicHdr, op, (uint16_t)stem->entryOffset),
		stem);
	stem->loc.range.score = LearnScaleStemScore(stem, dicHdr, bestScore);
	return 1;
}

static int LearnSearchBasic(struct IwnnClassState *state, const struct IwnnSearchKey *key,
			    struct IwnnWordStem *stem, uint8_t op)
{
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint32_t dicVer = IwnnSwap32(dicHdr[1]);
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);
	uint8_t phase = stem->stemOpFlags & 0x0Fu;
	uint16_t startIdx = 0;
	uint16_t endIdx = 0;
	uint8_t exactSeen = 0;
	uint16_t idx;
	uint32_t prevRank = 0;
	int firstPass = 0;
	uint32_t bestRank;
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
		prevRank = LearnQueueRank(dicHdr, LearnQueueWordIdx(dicHdr, op, (uint16_t)stem->entryOffset));
		startIdx = (uint16_t)stem->matchPos;
		endIdx = (uint16_t)stem->subOffset;
	} else {
		stem->stemOpFlags = 3;
		return 0;
	}

	bestRank = (key->mode == 2u) ? (uint32_t)(maxEntries + baseHead) : (uint32_t)baseHead;
	if (startIdx > endIdx) {
		stem->stemOpFlags = 3;
		return 0;
	}

	for (idx = startIdx; idx <= endIdx; ++idx) {
		uint16_t w = LearnQueueWordIdx(dicHdr, op, idx);
		uint32_t rank = LearnQueueRank(dicHdr, w);
		int cmpOk = (key->mode == 2u)
			? (rank <= bestRank && (firstPass || prevRank < rank))
			: (rank >= bestRank && (firstPass || prevRank > rank));
		int mRes = 1;

		if (!cmpOk)
			continue;
		if (op == 2u) {
			mRes = LearnMatchChainWords(
				state, dicHdr, w, key->reading, key->readingLen, key->kanji, 1u);
		} else if (op == 3u) {
			mRes = LearnCheckSlotPrefix(state, dicHdr, key->reading, key->readingLen, w, 1u, 1u);
		} else {
			mRes = LearnCheckSlotPrefix(state, dicHdr, key->reading, key->readingLen, w, 2u, 0);
		}
		if (mRes < 0)
			return mRes;
		if (op != 2u && mRes == 2)
			continue;
		if (mRes <= 0)
			continue;

		if (op == 2u) {
			int c = LearnCountSameYomiChain(state, dicHdr, w);
			if (c < 0)
				return (int16_t)c;
			if (c < mRes)
				continue;
			stem->entryOffset = idx;
			stem->depth = (uint8_t)(mRes | (16 * (c + 1)));
		} else {
			if (LearnCheckWordHinsi(state, key, dicHdr, w) == 0)
				continue;
			stem->entryOffset = idx;
			stem->depth = 16;
		}
		if (dicVer == 0x30000u || dicVer == 0x40000u)
			LearnCopyQueueAttrToStem(dicHdr, w, stem);
		bestRank = rank;
		found = 1;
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
	uint32_t dicVer = IwnnSwap32(dicHdr[1]);
	uint16_t usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	uint8_t phase = stem->stemOpFlags & 0x0Fu;
	int curLimit = 0x7FFFFFFF;
	int bestScore = -10000;
	uint16_t bestPos = 0;
	uint16_t idx;

	if (usedCount == 0 || (dicVer != 0x30000u && dicVer != 0x40000u)) {
		stem->stemOpFlags = 3;
		return 0;
	}
	if (phase == 1u) {
		stem->matchPos = 0;
		stem->subOffset = (uint32_t)(usedCount - 1u);
	} else if (phase == 2u) {
		uint16_t curW = LearnQueueWordIdx(dicHdr, 0, (uint16_t)stem->entryOffset);
		curLimit = LearnEvalWordScore(state, dicHdr, stem, curW);
	} else {
		stem->stemOpFlags = 3;
		return 0;
	}

	for (idx = 0; idx <= (uint16_t)stem->subOffset; ++idx) {
		uint16_t w = LearnQueueWordIdx(dicHdr, 0, idx);
		const uint8_t *attrPtr = &((const uint8_t *)dicHdr)[IwnnSwap32(dicHdr[17]) + 6u * w];
		if ((attrPtr[0] & 0x20u) != 0) {
			int sc = LearnEvalWordScore(state, dicHdr, stem, w);
			if (sc > bestScore && (sc < curLimit || (sc == curLimit && idx > stem->entryOffset))) {
				bestScore = sc;
				bestPos = idx;
			}
		}
	}
	if (bestScore == -10000) {
		stem->stemOpFlags = 3;
		return 0;
	}
	stem->stemOpFlags = 2;
	stem->entryOffset = bestPos;
	stem->depth = 16;
	stem->loc.range.score = LearnScaleStemScore(stem, dicHdr, bestScore);
	LearnCopyQueueAttrToStem(dicHdr, LearnQueueWordIdx(dicHdr, 0, bestPos), stem);
	stem->addHeader = NULL;
	return 1;
}

static int LearnPopulatePredictCache(struct IwnnClassState *state, const struct IwnnSearchKey *key,
				     struct IwnnWordStem *stem, uint8_t op, uint16_t dicIdx)
{
	struct IwnnDicSet *dicSet = key->dicSet;
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)dicSet->dic[dicIdx].addDicHeader;
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint16_t *charsetTbl = (uint16_t *)key->charset;
	int cacheDirty = (cache->status & 1u) == 0;
	uint16_t charLen = key->readingCharLen;
	const uint16_t *curYomi = key->reading;
	uint8_t zeroStart = 0;
	int anyAdded = 0;
	uint16_t pos;

	if (cache->rangeIdx[0] == 0xFFFFu) {
		zeroStart = 1u;
		cache->rangeIdx[0] = 0;
	}
	for (pos = 0; pos < charLen; ++pos) {
		uint8_t exactSeen = 0;
		if (zeroStart == 0 && ((pos != 0 && cache->rangeIdx[pos + 1u] == 0) ||
				       cache->rangeIdx[pos + 2u] == 0))
			zeroStart = 1u;
		if (zeroStart != 0) {
			uint16_t outS = 0;
			uint16_t outE = 0;
			uint16_t chBuf[42];
			int hitCount = 0;

			if (pos == 0) {
				uint16_t chLen;
				uint16_t writeIdx = 0;
				IwnnCharStrNCpy(chBuf, curYomi, 1);
				chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				{
					int res = LearnBinarySearchRange(
						state, dicHdr, op, chBuf, chLen, &outS, &outE, &exactSeen);
					if (res < 0) {
						cache->rangeIdx[pos + 2u] = 0;
						stem->stemOpFlags = 3;
						return res;
					}
					if (res > 0) {
						cache->slots[0].candStart = outS;
						cache->slots[0].candEnd = outE;
						cache->slots[0].prefixPos = chLen;
						writeIdx = 1u;
					}
				}
				cache->rangeIdx[1] = 0;
				cache->rangeIdx[2] = writeIdx;
				if (!anyAdded && charsetTbl != NULL && cacheDirty) {
					uint16_t idx;
					for (idx = 0; idx < charsetTbl[0]; ++idx) {
						uint32_t *pairPtr = (uint32_t *)(void *)&charsetTbl[2u * idx + 2u];
						if (IwnnCharStrNCmp(curYomi, (const uint16_t *)(uintptr_t)pairPtr[0], 1) == 0) {
							uint32_t *dstArr = (uint32_t *)(void *)&charsetTbl[42];
							int res;
							IwnnStrCpy(chBuf, (const uint16_t *)(uintptr_t)dstArr[idx]);
							chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
							res = LearnBinarySearchRange(
								state, dicHdr, op, chBuf, chLen, &outS, &outE, &exactSeen);
							if (res < 0) {
								cache->rangeIdx[pos + 2u] = writeIdx;
								stem->stemOpFlags = 3;
								return res;
							}
							if (res > 0) {
								if (writeIdx >= IWNN_LEARN_CACHE_MAX) {
									cache->rangeIdx[pos + 2u] = 0;
									return IWNN_MAKE_ERR(0x2C, 0x20);
								}
								cache->slots[writeIdx].candStart = outS;
								cache->slots[writeIdx].candEnd = outE;
								cache->slots[writeIdx].prefixPos = chLen;
								if (writeIdx == 0)
									cache->rangeIdx[1] = 0;
								++writeIdx;
								cache->rangeIdx[pos + 2u] = writeIdx;
							}
						}
					}
				}
				if (cache->rangeIdx[pos + 2u] == 0)
					return 0;
			} else {
				uint16_t prevS = cache->rangeIdx[pos];
				uint16_t prevE = cache->rangeIdx[pos + 1u];
				uint16_t writeIdx;

				if ((cache->status & 1u) != 0)
					cache->rangeIdx[pos + 1u] = prevS;
				if (prevS >= IWNN_LEARN_CACHE_MAX || prevE > IWNN_LEARN_CACHE_MAX)
					return IWNN_MAKE_ERR(0x2D, 0x20);
				writeIdx = ((cache->status & 1u) != 0) ? prevS : prevE;

				if (prevS == prevE) {
					cache->rangeIdx[pos + 2u] = prevS;
					anyAdded = 1;
				} else {
					uint16_t iter;
					for (iter = prevS; iter < prevE; ++iter) {
						struct IwnnSearchCacheSlot *sl = &cache->slots[iter];
						uint16_t baseW = LearnQueueWordIdx(dicHdr, op, (uint16_t)sl->candStart);
						uint8_t baseStrLen = 0;
						const uint16_t *baseStr = (const uint16_t *)IwnnLearnGetQueueSlot(
							state, dicHdr, baseW, &baseStrLen);
						uint16_t combLen;
						int res;

						if (baseStr == NULL)
							return IWNN_MAKE_ERR(0x22, 0x20);
						sce_paf_wcsncpy((wchar_t *)chBuf, (const wchar_t *)baseStr, sl->prefixPos);
						chBuf[sl->prefixPos] = 0;
						IwnnCharStrNCpy(&chBuf[sl->prefixPos], curYomi, 1);
						combLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
						res = LearnBinarySearchSlice(
							state, dicHdr, op, chBuf, combLen,
							(uint16_t)sl->candStart, (uint16_t)sl->candEnd,
							&outS, &outE, &exactSeen);
						if (res < 0) {
							cache->rangeIdx[pos + 2u] = writeIdx;
							stem->stemOpFlags = 3;
							return res;
						}
						if (res > 0) {
							if (writeIdx >= IWNN_LEARN_CACHE_MAX) {
								cache->rangeIdx[pos + 2u] = 0;
								return IWNN_MAKE_ERR(0x2C, 0x20);
							}
							cache->slots[writeIdx].candStart = outS;
							cache->slots[writeIdx].candEnd = outE;
							cache->slots[writeIdx].prefixPos = combLen;
							if (hitCount == 0)
								cache->rangeIdx[pos + 1u] = writeIdx;
							++writeIdx;
							++hitCount;
						}
						cache->rangeIdx[pos + 2u] = writeIdx;
					}
					if (hitCount == 0)
						return 0;
				}
			}
		} else if (IwnnCharStrNCmp(&dicSet->keywordBuf[pos], curYomi, 1) != 0) {
			zeroStart = 1u;
			--pos;
			continue;
		}
		{
			const uint8_t *b = (const uint8_t *)curYomi;
			curYomi += (b[0] >= 0xD8u && b[0] <= 0xDBu && curYomi[1] != 0) ? 2 : 1;
		}
	}
	if (cache->rangeIdx[charLen] == cache->rangeIdx[charLen + 1u])
		return 0;
	return 1;
}

static int LearnSearchWithCache(struct IwnnClassState *state, const struct IwnnSearchKey *key,
				struct IwnnWordStem *stem, uint8_t op, uint16_t dicIdx, int isRanked)
{
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)key->dicSet->dic[dicIdx].addDicHeader;
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint8_t phase = stem->stemOpFlags & 0x0Fu;
	uint16_t sIdx;
	uint16_t eIdx;

	if (phase == 1u) {
		int prep = LearnPopulatePredictCache(state, key, stem, op, dicIdx);
		if (prep <= 0) {
			if (prep == 0)
				stem->stemOpFlags = 3;
			return prep;
		}
	} else if (phase != 2u) {
		stem->stemOpFlags = 3;
		return 0;
	}

	sIdx = cache->rangeIdx[key->readingCharLen];
	eIdx = cache->rangeIdx[key->readingCharLen + 1u];
	if (sIdx >= IWNN_LEARN_CACHE_MAX || eIdx > IWNN_LEARN_CACHE_MAX)
		return IWNN_MAKE_ERR(0x2D, 0x20);
	if (sIdx >= eIdx) {
		stem->stemOpFlags = 3;
		return 0;
	}

	if (isRanked) {
		int bestScore = -10000;
		uint16_t bestSlot = 0;
		uint32_t bestPos = 0;
		int hit = 0;

		if (phase == 1u) {
			uint16_t firstScore = 0;
			uint16_t firstSlot = 0;
			int haveFirst = 0;
			uint16_t sl;
			for (sl = sIdx; sl < eIdx; ++sl) {
				struct IwnnSearchCacheSlot *s = &cache->slots[sl];
				int localBest = -10000;
				uint32_t p;
				int slotOk = 0;
				for (p = s->candStart; p <= s->candEnd; ++p) {
					uint16_t w = LearnQueueWordIdx(dicHdr, op, p);
					int sc = LearnEvalWordScore(state, dicHdr, stem, w);
					if (sc > localBest && LearnCheckWordHinsi(state, key, dicHdr, w) != 0) {
						localBest = sc;
						s->candBest = p;
						slotOk = 1;
					}
				}
				if (!slotOk)
					s->candBest = 0xFFFFFFFFu;
				if (!haveFirst) {
					firstScore = (uint16_t)localBest;
					firstSlot = sl;
					haveFirst = 1;
				}
			}
			(void)firstScore;
			(void)firstSlot;
			cache->status |= 2u;
			/* Recompute overall winner on current phase */
		} else if ((cache->status & 2u) != 0) {
			cache->status &= (uint8_t)~2u;
		}

		{
			uint16_t sl;
			for (sl = sIdx; sl < eIdx; ++sl) {
				struct IwnnSearchCacheSlot *s = &cache->slots[sl];
				if (s->candBest != 0xFFFFFFFFu) {
					uint16_t w = LearnQueueWordIdx(dicHdr, op, s->candBest);
					int sc = LearnEvalWordScore(state, dicHdr, stem, w);
					if (sc > bestScore) {
						bestScore = sc;
						bestSlot = sl;
						bestPos = s->candBest;
						hit = 1;
					}
				}
			}
		}
		if (!hit) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->entryOffset = bestPos;
		stem->dicScoreLow = bestSlot;
		stem->stemOpFlags = 2;
		stem->depth = 16;
		stem->loc.range.score = LearnScaleStemScore(stem, dicHdr, bestScore);
		LearnCopyQueueAttrToStem(dicHdr, LearnQueueWordIdx(dicHdr, op, bestPos), stem);
		return 1;
	} else {
		uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
		uint16_t baseHead = (uint16_t)IwnnSwap32(dicHdr[12]);
		uint32_t prevRank = 0;
		uint32_t bestRank = maxEntries + baseHead;
		int found = 0;
		uint16_t sl;

		if (phase == 1u) {
			cache->status |= 2u;
			eIdx = (uint16_t)(sIdx + 1u);
		} else {
			prevRank = LearnQueueRank(
				dicHdr, LearnQueueWordIdx(dicHdr, op, (uint16_t)stem->entryOffset));
			cache->status &= (uint8_t)~2u;
		}

		for (sl = sIdx; sl < eIdx; ++sl) {
			struct IwnnSearchCacheSlot *s = &cache->slots[sl];
			uint32_t p;
			for (p = s->candStart; p <= s->candEnd; ++p) {
				uint16_t w = LearnQueueWordIdx(dicHdr, op, p);
				uint32_t rank = LearnQueueRank(dicHdr, w);
				if (rank >= baseHead &&
				    (phase == 1u || (cache->status & 2u) != 0 || prevRank > rank)) {
					if (LearnCheckWordHinsi(state, key, dicHdr, w) != 0 &&
					    (!found || rank > bestRank)) {
						bestRank = rank;
						stem->entryOffset = p;
						stem->depth = 16;
						if (IwnnSwap32(dicHdr[1]) == 0x30000u ||
						    IwnnSwap32(dicHdr[1]) == 0x40000u)
							LearnCopyQueueAttrToStem(dicHdr, w, stem);
						found = 1;
					}
				}
			}
		}
		if (!found) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->stemOpFlags = 2;
		stem->loc.range.score = (uint16_t)LearnReadSlotScore(state, stem, op);
		return 1;
	}
}

int IwnnSearchLearnDic(struct IwnnClassState *state, struct IwnnSearchKey *key,
		       struct IwnnWordStem *stem, uint8_t opFlag)
{
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint8_t op = key->operation;
	uint32_t dicType;
	uint32_t dicVer;
	int16_t dicIdx;

	if ((uint16_t)IwnnSwap32(dicHdr[9]) == 0) {
		stem->stemOpFlags = 4;
		return 0;
	}
	dicType = IwnnGetDicType(stem);
	if (dicType == IWNN_DIC_TYPE_TAN_YOSOKU || dicType == 0x20003u) {
		const uint8_t *dicBytes = (const uint8_t *)dicHdr;
		if (op == 3u || op == 4u) {
			if (key->readingLen > (IwnnReadBe16(&dicBytes[26]) >> 1)) {
				stem->stemOpFlags = 4;
				return 0;
			}
		} else if ((op == 0 || op == 1u) &&
			   key->readingLen > (IwnnReadBe16(&dicBytes[22]) >> 1)) {
			stem->stemOpFlags = 4;
			return 0;
		}
	}

	dicVer = IwnnSwap32(dicHdr[1]);
	if (op == 2u) {
		if (dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN || key->mode != 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (opFlag == 0)
			return LearnSequentialStep(state, key, stem, op, 0);
		if (state->searchOpt.prevCount == (uint16_t)IwnnRuleGetPos(state->dicSet.rHandle[0], 3))
			return LearnSearchSorted(state, stem);
		return (dicVer == 0x30000u || dicVer == 0x40000u)
			? LearnSearchNoCache(state, key, stem, op)
			: LearnSearchBasic(state, key, stem, op);
	}

	if (op > 3u || key->mode != 0) {
		if (op == 1u && key->mode == 2u) {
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
		if (op == 1u && key->mode == 1u)
			return LearnSequentialStep(state, key, stem, op, 0);
		stem->stemOpFlags = 4;
		return 0;
	}

	if (op == 0 || op == 3u)
		return LearnSequentialStep(state, key, stem, op, (op == 0) ? opFlag : 0);

	for (dicIdx = 0; dicIdx < IWNN_MAX_DICS; ++dicIdx) {
		if (key->dicSet->dic[dicIdx].handle == stem->dicData)
			break;
	}
	if (dicIdx == IWNN_MAX_DICS) {
		stem->stemOpFlags = 3;
		return 0;
	}

	if (key->dicSet->dic[dicIdx].addDicHeader != NULL && key->readingLen != 0 &&
	    (key->dicSet->modeState & 1u) != 0) {
		int isRanked = (dicVer == 0x30000u || dicVer == 0x40000u);
		int res = LearnSearchWithCache(state, key, stem, op, (uint16_t)dicIdx, isRanked);
		if (res == IWNN_MAKE_ERR(0x2C, 0x20)) {
			uint8_t *hdrCache = (uint8_t *)key->dicSet->dic[dicIdx].addDicHeader;
			hdrCache[0] |= 1u;
			res = LearnSearchWithCache(state, key, stem, op, (uint16_t)dicIdx, isRanked);
		}
		return res;
	}
	return (dicVer == 0x30000u || dicVer == 0x40000u)
		? LearnSearchNoCache(state, key, stem, op)
		: LearnSearchBasic(state, key, stem, op);
}

int IwnnLearnDeleteEntry(struct IwnnClassState *state, uint8_t *dicHeader, uint16_t wordIdx)
{
	uint32_t *dicHdr = (uint32_t *)(void *)dicHeader;
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	uint32_t tableOff = IwnnSwap32(dicHdr[8]);
	uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
	uint32_t yomiQueueOff = IwnnSwap32(dicHdr[15]);
	uint32_t candQueueOff = IwnnSwap32(dicHdr[16]);
	int16_t deletedCount = 0;
	uint16_t i;

	if (wordIdx >= maxEntries)
		return IWNN_MAKE_ERR(0x22, 0x17);
	if (usedCount == 0)
		return 0;
	if (usedCount > maxEntries)
		return IWNN_MAKE_ERR(0x22, 0x17);

	if (IwnnSwap32(dicHdr[2]) == IWNN_DIC_TYPE_COMPRESSED && usedCount > 1u) {
		uint16_t nextIdx = LearnNextActiveSlot(dicHdr, wordIdx);
		const struct IwnnLearnQueueMeta *meta;
		if (nextIdx >= maxEntries)
			return IWNN_MAKE_ERR(0x22, 0x17);
		meta = IwnnLearnReadQueueMeta(state, dicHdr, nextIdx);
		if (meta == NULL)
			return IWNN_MAKE_ERR(0x22, 0x17);
		if (state->arena.conv.learn.slot.maskFlag != 0)
			dicHeader[tableOff + (uint32_t)nextIdx * stride] &= (uint8_t)~0x40u;
	}

	for (i = 0; i < usedCount; ++i) {
		if (LearnReadBe16At(dicHdr, yomiQueueOff, i) == wordIdx) {
			uint16_t rem = (uint16_t)(usedCount - i - 1u);
			uint16_t k;
			dicHeader[52] = (uint8_t)((uint16_t)(usedCount - 1u) >> 8);
			dicHeader[53] = (uint8_t)(usedCount - 1u);
			dicHeader[54] = (uint8_t)(wordIdx >> 8);
			dicHeader[55] = (uint8_t)wordIdx;
			for (k = 0; k < rem; ++k) {
				uint32_t dst = yomiQueueOff + 2u * (uint32_t)(i + k);
				uint32_t src = yomiQueueOff + 2u * (uint32_t)(i + k + 1u);
				dicHeader[dst] = dicHeader[src];
				dicHeader[dst + 1u] = dicHeader[src + 1u];
			}
			deletedCount = 1;
			break;
		}
	}

	for (i = 0; i < usedCount; ++i) {
		if (LearnReadBe16At(dicHdr, candQueueOff, i) == wordIdx) {
			uint16_t rem = (uint16_t)(usedCount - i - 1u);
			uint16_t k;
			for (k = 0; k < rem; ++k) {
				uint32_t dst = candQueueOff + 2u * (uint32_t)(i + k);
				uint32_t src = candQueueOff + 2u * (uint32_t)(i + k + 1u);
				dicHeader[dst] = dicHeader[src];
				dicHeader[dst + 1u] = dicHeader[src + 1u];
			}
			++deletedCount;
			dicHeader[tableOff + (uint32_t)wordIdx * stride] = 0;
			dicHeader[38] = dicHeader[52];
			dicHeader[39] = dicHeader[53];
			break;
		}
	}
	return (deletedCount == 1) ? IWNN_MAKE_ERR(0x22, 0x17) : deletedCount;
}

static uint8_t *LearnWriteRingBytes(struct IwnnClassState *state, uint8_t *dicBytes,
				    uint8_t *cursor, const uint8_t *src, uint8_t byteLen)
{
	uint32_t *dicHdr = (uint32_t *)(void *)dicBytes;
	uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint8_t *tableBase = &dicBytes[IwnnSwap32(dicHdr[8])];
	uint8_t *tableEnd = &tableBase[(uint32_t)stride * maxEntries - 1u];
	uint8_t span;
	uint8_t remain = byteLen;

	if (remain == 0)
		return cursor;

	if ((cursor - tableBase) % stride == 0) {
		if (cursor >= tableEnd)
			cursor = tableBase;
		if (*cursor != 0) {
			uint16_t evictIdx = (uint16_t)((cursor - tableBase) / stride);
			if (IwnnLearnDeleteEntry(state, dicBytes, evictIdx) < 0)
				return NULL;
		}
		*cursor++ = 0;
	}

	span = (uint8_t)(stride - (uint8_t)((cursor - tableBase) % stride));
	if (span > remain)
		span = remain;
	sce_paf_memcpy(cursor, src, span);
	cursor += span;
	src += span;
	remain = (uint8_t)(remain - span);

	while (remain != 0) {
		uint8_t chunk;
		if (cursor >= tableEnd)
			cursor = tableBase;
		if (*cursor != 0) {
			uint16_t evictIdx = (uint16_t)((cursor - tableBase) / stride);
			if (IwnnLearnDeleteEntry(state, dicBytes, evictIdx) < 0)
				return NULL;
		}
		*cursor++ = 0;
		chunk = (remain >= stride) ? (uint8_t)(stride - 1u) : remain;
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
	uint32_t tableOff = IwnnSwap32(dicHdr[8]);
	uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
	uint8_t *entry;
	uint16_t yomiWord;
	uint16_t candWord;
	uint8_t *cursor;
	uint32_t dicType;
	uint32_t dicVer;
	uint8_t beIdxHi;
	uint8_t beIdxLo;

	if (usedCount >= maxEntries)
		return IWNN_MAKE_ERR(0x22, 0x22);

	entry = &dicBytes[tableOff + (uint32_t)stride * wordIdx];
	yomiWord = (uint16_t)((2u * (param->yomiLen & 0x3Fu)) | ((param->yomiHinsi & 0x1FFu) << 7));
	candWord = (uint16_t)((2u * (param->candLen & 0x3Fu)) | ((param->candHinsi & 0x1FFu) << 7));
	entry[1] = (uint8_t)(yomiWord >> 8);
	entry[2] = (uint8_t)yomiWord;
	entry[3] = (uint8_t)(candWord >> 8);
	entry[4] = (uint8_t)candWord;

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

	dicType = IwnnSwap32(dicHdr[2]);
	dicVer = IwnnSwap32(dicHdr[1]);
	if ((dicType == IWNN_DIC_TYPE_COMPRESSED && dicVer == 0x40000u) ||
	    (dicType == IWNN_DIC_TYPE_COMPRESSED && dicVer == 0x30000u)) {
		uint8_t *attrDst = &dicBytes[IwnnSwap32(dicHdr[17]) + 6u * wordIdx];
		const uint8_t *attrSrc = (const uint8_t *)&param->subInfo;
		uint16_t stemW = (uint16_t)((2u * (param->stemLen & 0x3Fu)) |
					    ((param->stemHinsi & 0x1FFu) << 7));
		attrDst[0] = attrSrc[0];
		attrDst[1] = attrSrc[1];
		attrDst[2] = attrSrc[2];
		attrDst[3] = attrSrc[3];
		attrDst[4] = (uint8_t)(stemW >> 8);
		attrDst[5] = (uint8_t)stemW;
	}
	if ((dicType == IWNN_DIC_TYPE_COMPRESSED && dicVer == 0x40000u) ||
	    (dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN && dicVer == 0x30000u)) {
		uint8_t *yDst = &dicBytes[IwnnSwap32(dicHdr[14]) + 82u * wordIdx];
		yDst[0] = (uint8_t)(2u * param->auxLen);
		yDst[1] = 0;
		sce_paf_memcpy(yDst + 2, param->aux, 2u * param->auxLen);
	}

	dicBytes[54] = (uint8_t)(wordIdx >> 8);
	dicBytes[55] = (uint8_t)wordIdx;
	if (dicType == IWNN_DIC_TYPE_COMPRESSED) {
		uint16_t nextHead = (uint16_t)(((uint32_t)(cursor - &dicBytes[tableOff] - 1u) / stride) + 1u);
		if (nextHead >= maxEntries)
			nextHead = 0;
		dicBytes[50] = (uint8_t)(nextHead >> 8);
		dicBytes[51] = (uint8_t)nextHead;
	}

	/* Binary search insert position in yomi queue */
	{
		uint32_t yOff = IwnnSwap32(dicHdr[15]);
		int lo = 0;
		int hi = (int)usedCount;
		int k;

		while (lo < hi) {
			int mid = (uint16_t)(lo + (hi - lo) / 2);
			uint16_t mWord = LearnReadBe16At(dicHdr, yOff, (uint16_t)mid);
			uint8_t slotLen = 0;
			const uint16_t *mYomi = (const uint16_t *)IwnnLearnGetQueueSlot(
				state, dicHdr, mWord, &slotLen);
			int cmp;
			if (mYomi == NULL)
				return IWNN_MAKE_ERR(0x22, 0x22);
			cmp = IwnnStrCmp(param->yomi, mYomi);
			if (cmp > 0) {
				lo = (uint16_t)(mid + 1);
			} else if (cmp == 0 && dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
				const uint16_t *mCand = IwnnLearnGetQueueCand(state, dicHdr, mWord, &slotLen);
				if (mCand == NULL)
					return IWNN_MAKE_ERR(0x22, 0x22);
				if (IwnnStrCmp(param->cand, mCand) > 0)
					lo = (uint16_t)(mid + 1);
				else
					hi = mid;
			} else {
				hi = mid;
			}
		}

		dicBytes[52] = (uint8_t)((uint16_t)(usedCount + 1u) >> 8);
		dicBytes[53] = (uint8_t)(usedCount + 1u);
		entry[0] = (uint8_t)(((dupMode == 0) ? 1u : 2u) |
				     ((addFlag == 1u) ? 0x40u : 0u) |
				     (((uint32_t)subMode & 1u) << 4) |
				     (((uint32_t)auxMode & 1u) << 7));
		for (k = (int)usedCount; k > hi; --k) {
			dicBytes[yOff + 2u * (uint32_t)k] = dicBytes[yOff + 2u * (uint32_t)(k - 1)];
			dicBytes[yOff + 2u * (uint32_t)k + 1u] = dicBytes[yOff + 2u * (uint32_t)(k - 1) + 1u];
		}
		beIdxHi = (uint8_t)(wordIdx >> 8);
		beIdxLo = (uint8_t)wordIdx;
		dicBytes[yOff + 2u * (uint32_t)hi] = beIdxHi;
		dicBytes[yOff + 2u * (uint32_t)hi + 1u] = beIdxLo;
	}

	/* Binary search insert position in cand queue */
	{
		uint32_t cOff = IwnnSwap32(dicHdr[16]);
		int lo = 0;
		int hi = (int)usedCount;
		int k;

		while (lo < hi) {
			int mid = (uint16_t)(lo + (hi - lo) / 2);
			uint16_t mWord = LearnReadBe16At(dicHdr, cOff, (uint16_t)mid);
			uint8_t slotLen = 0;
			const uint16_t *mCand = IwnnLearnGetQueueCand(state, dicHdr, mWord, &slotLen);
			if (mCand == NULL)
				return IWNN_MAKE_ERR(0x22, 0x22);
			if (IwnnStrCmp(param->cand, mCand) > 0)
				lo = (uint16_t)(mid + 1);
			else
				hi = mid;
		}
		for (k = (int)usedCount; k > hi; --k) {
			dicBytes[cOff + 2u * (uint32_t)k] = dicBytes[cOff + 2u * (uint32_t)(k - 1)];
			dicBytes[cOff + 2u * (uint32_t)k + 1u] = dicBytes[cOff + 2u * (uint32_t)(k - 1) + 1u];
		}
		dicBytes[cOff + 2u * (uint32_t)hi] = beIdxHi;
		dicBytes[cOff + 2u * (uint32_t)hi + 1u] = beIdxLo;
	}

	dicBytes[38] = dicBytes[52];
	dicBytes[39] = dicBytes[53];
	return 0;
}

int IwnnLearnAddWordEntry(struct IwnnClassState *state, const void *wordInfo,
			  uint8_t addFlag, uint8_t dupMode, int subMode, int auxMode)
{
	const struct IwnnLearnAddParam *inParam = (const struct IwnnLearnAddParam *)wordInfo;
	struct IwnnLearnAddParam localParam = *inParam;
	uint8_t *dicBytes = NULL;
	uint32_t *dicHdr = NULL;
	uint16_t dicIdx;
	uint16_t usedCount;
	uint16_t maxEntries;
	uint16_t wordIdx = 0;
	uint8_t exactSeen = 0;
	uint16_t startIdx = 0;
	uint16_t endIdx = 0;
	uint8_t compressedMask = 0;
	int err;

	for (dicIdx = 0; dicIdx < IWNN_MAX_DICS; ++dicIdx) {
		uint32_t *h = (uint32_t *)state->dicSet.dic[dicIdx].handle;
		uint8_t t = state->dicSet.dic[dicIdx].type;
		uint32_t dType;

		if (h == NULL || t == IWNN_DIC_MEM_ROM || t == IWNN_DIC_MEM_RAM)
			continue;
		dType = (t == IWNN_DIC_MEM_EXTFILE) ? h[0] : IwnnSwap32(h[2]);
		if ((auxMode == 1 && dType == IWNN_DIC_TYPE_COMPRESSED) ||
		    (auxMode != 1 && dType == IWNN_DIC_TYPE_COMPRESSED_LEARN)) {
			dicBytes = (uint8_t *)(void *)h;
			dicHdr = h;
			break;
		}
	}
	if (dicHdr == NULL)
		return IWNN_MAKE_ERR(0x18, 0x15);

	usedCount = (uint16_t)IwnnSwap32(dicHdr[9]);
	maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	if (auxMode == 1) {
		uint32_t needBytes = 2u * localParam.yomiLen + 2u * localParam.candLen + 5u;
		uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
		uint16_t slotsNeeded = 1u;
		uint16_t head = (uint16_t)IwnnSwap32(dicHdr[12]);
		uint16_t i;

		if (needBytes > stride) {
			uint16_t extra = (uint16_t)(needBytes - stride);
			slotsNeeded = (uint16_t)(extra / (stride - 1) + 1);
			if ((extra % (stride - 1)) != 0)
				++slotsNeeded;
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
			if (head >= maxEntries)
				head = 0;
		}
	} else {
		uint32_t tableOff = IwnnSwap32(dicHdr[8]);
		uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
		uint16_t i;

		if (usedCount >= maxEntries)
			return IWNN_MAKE_ERR(0x20, 0x15);
		for (i = 0; i < maxEntries; ++i) {
			if ((dicBytes[tableOff + (uint32_t)i * stride] & 3u) == 0)
				break;
		}
		if (i >= maxEntries)
			return IWNN_MAKE_ERR(0x22, 0x15);
		wordIdx = i;

		if (usedCount != 0) {
			uint16_t yLen = (uint16_t)sce_paf_wcslen((const wchar_t *)localParam.yomi);
			uint16_t qIdx;
			err = LearnBinarySearchRange(
				state, dicHdr, 0, localParam.yomi, yLen,
				&startIdx, &endIdx, &exactSeen);
			if (err < 0)
				return err;
			if (err > 0) {
				for (qIdx = startIdx; qIdx <= endIdx; ++qIdx) {
					uint16_t candWord = LearnReadBe16At(dicHdr, IwnnSwap32(dicHdr[15]), qIdx);
					int m = LearnMatchChainWords(
						state, dicHdr, candWord, localParam.yomi, yLen, localParam.cand, 0);
					if (m < 0)
						return m;
					if (m == 1) {
						const struct IwnnLearnQueueMeta *meta = IwnnLearnReadQueueMeta(state, dicHdr, candWord);
						if (meta == NULL)
							return IWNN_MAKE_ERR(0x22, 0x15);
						if (localParam.yomiHinsi == state->arena.conv.learn.slot.foreHinsi &&
						    localParam.candHinsi == state->arena.conv.learn.slot.backHinsi)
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
	if (IwnnStrCmp(localParam.yomi, localParam.cand) == 0) {
		localParam.candLen = 0;
	} else {
		uint16_t cLen = (uint16_t)sce_paf_wcslen((const wchar_t *)localParam.yomi);
		if ((uint16_t)sce_paf_wcslen((const wchar_t *)localParam.cand) == cLen) {
			IwnnHiraganaToKatakana(localParam.yomi, state->arena.conv.learn.slotMaskBuf, cLen);
			if (IwnnStrCmp(localParam.cand, state->arena.conv.learn.slotMaskBuf) == 0) {
				compressedMask = 1u;
				localParam.candLen = 0;
			}
		}
	}

	err = LearnInsertSlotData(
		state, dicBytes, wordIdx, &localParam, addFlag, dupMode, subMode, compressedMask);
	if (err >= 0) {
		if (IwnnSwap32(dicHdr[2]) == IWNN_DIC_TYPE_COMPRESSED) {
			struct IwnnSearchCache *cache =
				(struct IwnnSearchCache *)state->dicSet.dic[dicIdx].addDicHeader;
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
