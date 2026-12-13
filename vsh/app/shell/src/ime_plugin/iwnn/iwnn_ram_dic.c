#include "iwnn_internal.h"

static uint32_t ReadBeUintN(const uint8_t *p, uint32_t nBytes)
{
	uint32_t v = p[0];
	uint32_t i;

	for (i = 1; i < nBytes; ++i)
		v = (v << 8) | p[i];
	return v;
}

static uint16_t LearnQueueNextActive(const uint8_t *dicBytes, uint16_t startIdx, uint32_t maxEntries,
				     uint32_t tableOff, uint32_t stride)
{
	uint16_t cur = startIdx;
	uint16_t tries = 0;

	if (maxEntries == 0)
		return 0;
	while (tries < (uint16_t)maxEntries) {
		cur = (uint16_t)(cur + 1u);
		if (cur >= (uint16_t)maxEntries)
			cur = 0;
		if ((dicBytes[tableOff + (uint32_t)cur * stride] & 3u) != 0)
			return cur;
		++tries;
	}
	return 0;
}

int IwnnRamDicDeleteWord(struct IwnnClassState *state, struct IwnnWordResult *res)
{
	uint16_t wordIdx = (uint16_t)(res->stem.entryOffset >> 16);
	int ret;

	if (state->learnIterLocked != 0) {
		uint16_t lo = state->learnIterStart;
		uint16_t hi = state->learnIterEnd;

		if ((uint32_t)lo >= (uint32_t)hi) {
			if (lo >= wordIdx && hi <= wordIdx)
				return IWNN_MAKE_ERR(0x36, 0x53);
		} else {
			if (lo >= wordIdx || hi <= wordIdx)
				return IWNN_MAKE_ERR(0x36, 0x53);
		}
	}

	ret = IwnnLearnDeleteEntry(state, (uint8_t *)res->stem.dicData, wordIdx);
	if (ret < 0)
		return ret;
	return (ret != 0) ? 0 : IWNN_MAKE_ERR(0x24, 0x14);
}

int IwnnRamDicStepCursor(struct IwnnClassState *state, const struct IwnnWordStem *srcStem,
			 struct IwnnWordResult *dstRes)
{
	const uint32_t *dicHdr = (const uint32_t *)srcStem->dicData;
	const uint8_t *dicBytes = (const uint8_t *)srcStem->dicData;
	uint8_t opMode = srcStem->stemOpFlags >> 4;
	uint32_t queueOff = (opMode == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	uint16_t wordIdx = IwnnReadBe16(&dicBytes[queueOff + 2u * (uint16_t)srcStem->entryOffset]);
	uint32_t steps = (uint32_t)(srcStem->depth & 0xFu);
	uint32_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint32_t tableOff = IwnnSwap32(dicHdr[8]);
	uint32_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
	const struct IwnnLearnQueueMeta *meta;

	while (steps > 0) {
		wordIdx = LearnQueueNextActive(dicBytes, wordIdx, maxEntries, tableOff, stride);
		--steps;
	}

	meta = IwnnLearnReadQueueMeta(state, dicHdr, wordIdx);
	if (meta == NULL)
		return -0x66E5;

	IwnnCopyStemData(&dstRes->stem, srcStem);
	dstRes->stem.entryOffset = (uint16_t)srcStem->entryOffset | ((uint32_t)wordIdx << 16);
	dstRes->stem.dicScoreLow = srcStem->loc.range.score;

	if (opMode == 3u) {
		uint8_t stemLen = meta->yomiCharLen & 0x7Fu;
		uint8_t auxLen = meta->candCharLen;
		dstRes->stem.yomiInfo = (uint16_t)((meta->foreHinsi << 7) | ((auxLen != 0) ? (auxLen & 0x7Fu) : stemLen));
		dstRes->stem.stemInfo = (uint16_t)((meta->backHinsi << 7) | stemLen);
	} else {
		uint8_t stemLen = meta->yomiCharLen & 0x7Fu;
		uint8_t auxLen = meta->candCharLen;
		uint16_t lowPart = (auxLen != 0) ? (auxLen & 0x7Fu) : stemLen;
		dstRes->stem.yomiInfo = (uint16_t)((meta->foreHinsi << 7) | stemLen);
		dstRes->stem.stemInfo = (uint16_t)((meta->backHinsi << 7) | lowPart);
	}
	dstRes->fzkFlagsLow = 0;
	return 1;
}

/* the score of the queue entry pos places after the queue top: the top gets the low score,
   the newest entry the high one */
static inline uint16_t QueueEntryScore(const uint16_t *scoreRange, int pos, uint16_t count)
{
	if (count > 1u)
		return (uint16_t)((pos * (scoreRange[1] - scoreRange[0])) / (count - 1) + scoreRange[0]);
	return scoreRange[1];
}

int IwnnRamDicLookupAt(struct IwnnClassState *state, const uint32_t *const *dicPtr,
		       struct IwnnWordResult *res, const uint16_t *scoreRange)
{
	const uint32_t *dicHdr = *dicPtr;
	uint16_t queueTop = (uint16_t)IwnnSwap32(dicHdr[12]);
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t wordIdx = LearnQueueNextActive((const uint8_t *)dicHdr,
						(uint16_t)(res->stem.entryOffset >> 16), maxEntries,
						IwnnSwap32(dicHdr[8]),
						(uint16_t)IwnnSwap32(dicHdr[11]));
	const struct IwnnLearnQueueMeta *meta = IwnnLearnReadQueueMeta(state, dicHdr, wordIdx);
	uint16_t count;
	uint16_t backBits;
	uint8_t yomiLen;
	uint32_t dicType;
	int pos;
	int16_t score;

	if (meta == NULL)
		return -0x66AB;

	res->stem.entryOffset = (uint16_t)res->stem.entryOffset | ((uint32_t)wordIdx << 16);
	res->stem.yomiInfo = (uint16_t)((res->stem.yomiInfo & 0x7Fu) | (meta->foreHinsi << 7));
	res->stem.stemInfo = (uint16_t)((res->stem.stemInfo & 0x7Fu) | (meta->backHinsi << 7));

	dicHdr = *dicPtr;
	count = (uint16_t)IwnnSwap32(dicHdr[10]);
	backBits = res->stem.stemInfo & 0xFF80u;
	pos = wordIdx - queueTop;
	if (wordIdx < queueTop)
		pos += count;
	dicType = IwnnSwap32(dicHdr[2]);
	if (dicType == 0x80020000u)
		score = (int16_t)QueueEntryScore(scoreRange, pos, count);
	else if (dicType == 0x80030000u)
		score = (int16_t)scoreRange[0];
	else
		score = (int16_t)QueueEntryScore(scoreRange, pos, count);
	if (score < 0)
		score = 0;
	else if (score > 1000)
		score = 1000;
	res->stem.dicScoreLow = (uint16_t)score;

	yomiLen = meta->yomiCharLen & 0x7Fu;
	res->stem.yomiInfo = (uint16_t)((res->stem.yomiInfo & 0xFF80u) | yomiLen);
	if (meta->candCharLen != 0)
		res->stem.stemInfo = (uint16_t)(backBits | (meta->candCharLen & 0x7Fu));
	else
		res->stem.stemInfo = (uint16_t)(backBits | yomiLen);
	res->fzkFlagsLow = 0;
	return 1;
}

int IwnnUserDicGetStroke(struct IwnnClassState *state, const struct IwnnWordStem *stem,
			 uint16_t *dst, uint16_t maxBytes)
{
	uint16_t lenInfo = ((stem->stemOpFlags >> 4) == 3u) ? stem->stemInfo : stem->yomiInfo;
	uint16_t yomiLen = lenInfo & 0x7Fu;
	uint8_t outLen = 0;
	const uint16_t *src;

	if ((uint32_t)(2u * (yomiLen + 1u)) > maxBytes)
		return IWNN_MAKE_ERR(0x13, 0x1D);
	if (yomiLen == 0)
		return IWNN_MAKE_ERR(0x1B, 0x1D);

	src = (const uint16_t *)IwnnLearnGetQueueSlot(
		state, (const uint32_t *)stem->dicData,
		(uint16_t)(stem->entryOffset >> 16), &outLen);
	if (src == NULL)
		return IWNN_MAKE_ERR(0x22, 0x1D);
	IwnnStrCpy(dst, src);
	return (int)outLen;
}

int IwnnUserDicGetCand(struct IwnnClassState *state, const struct IwnnWordStem *stem,
		       uint16_t *dst, uint16_t maxBytes)
{
	uint16_t lenInfo = ((stem->stemOpFlags >> 4) == 3u) ? stem->yomiInfo : stem->stemInfo;
	uint16_t candLen = lenInfo & 0x7Fu;
	uint8_t outLen = 0;
	const uint16_t *src;

	if ((uint32_t)maxBytes < (uint32_t)(2u * (candLen + 1u)))
		return IWNN_MAKE_ERR(0x13, 0x1C);
	src = IwnnLearnGetQueueCand(
		state, (const uint32_t *)stem->dicData,
		(uint16_t)(stem->entryOffset >> 16), &outLen);
	if (src == NULL)
		return IWNN_MAKE_ERR(0x22, 0x1C);
	IwnnStrCpy(dst, src);
	return (int16_t)candLen;
}

static void ShiftOutQueueHole(uint8_t *dicBytes, uint32_t arrOff, uint16_t totalUsed, uint16_t holePos)
{
	uint16_t rem = (uint16_t)(totalUsed - holePos);
	uint16_t i;

	for (i = 0; i < rem; ++i) {
		uint32_t dstOff = arrOff + 2u * (uint32_t)(holePos + i);
		uint32_t srcOff = arrOff + 2u * (uint32_t)(holePos + i + 1u);
		dicBytes[dstOff] = dicBytes[srcOff];
		dicBytes[dstOff + 1u] = dicBytes[srcOff + 1u];
	}
}

static int FindDupOrOutOfBoundsInQueue(const uint8_t *dicBytes, uint32_t arrOff, uint16_t usedCount,
				       uint16_t maxEntries, uint16_t tailIdx,
				       uint16_t *outDupPos, int *outHasMatch)
{
	uint16_t prevVal = 0;
	uint16_t i;

	*outDupPos = 0xFFFFu;
	*outHasMatch = 0;
	for (i = 0; i < usedCount; ++i) {
		uint16_t v = IwnnReadBe16(&dicBytes[arrOff + 2u * i]);
		if (v >= maxEntries)
			return -1;
		if (v == tailIdx)
			*outHasMatch = 1;
		if (i > 0 && prevVal == v)
			*outDupPos = (uint16_t)(i - 1u);
		prevVal = v;
	}
	return 0;
}

int IwnnRamDicVerifyAndRepair(struct IwnnClassState *state, uint8_t *dicData, int canRepair)
{
	uint32_t *hdr = (uint32_t *)(void *)dicData;
	uint32_t dicType = IwnnSwap32(hdr[2]);
	uint32_t usedCount = IwnnSwap32(hdr[9]);
	uint32_t maxEntries = IwnnSwap32(hdr[10]);
	uint32_t yomiQueueOff = IwnnSwap32(hdr[15]);
	uint32_t candQueueOff = IwnnSwap32(hdr[16]);
	uint16_t pendingCount = IwnnReadBe16(&dicData[52]);
	uint16_t tailIdx = IwnnReadBe16(&dicData[54]);
	uint32_t entryTableOff = IwnnSwap32(hdr[8]);
	uint32_t stride = IwnnSwap32(hdr[11]);
	uint16_t i;
	uint16_t dupYomiPos = 0xFFFFu;
	uint16_t dupCandPos = 0xFFFFu;
	int matchYomi = 0;
	int matchCand = 0;
	int dupErr = canRepair ? IWNN_MAKE_ERR(0x23, 0x1F) : IWNN_MAKE_ERR(0x22, 0x1F);
	uint8_t tmpMeta[4];

	if (dicType != IWNN_DIC_TYPE_COMPRESSED && dicType != IWNN_DIC_TYPE_COMPRESSED_LEARN)
		return IWNN_MAKE_ERR(0x0E, 0x1F);
	if (usedCount > maxEntries)
		return dupErr;
	if (pendingCount != (uint16_t)usedCount &&
	    pendingCount != (uint16_t)(usedCount + 1u) &&
	    pendingCount != (uint16_t)(usedCount - 1u)) {
		return dupErr;
	}
	if (tailIdx >= maxEntries)
		return dupErr;

	if (pendingCount == (uint16_t)(usedCount + 1u)) {
		if (!canRepair)
			return IWNN_MAKE_ERR(0x22, 0x1F);
		if (FindDupOrOutOfBoundsInQueue(dicData, yomiQueueOff, (uint16_t)usedCount,
						(uint16_t)maxEntries, tailIdx, &dupYomiPos, &matchYomi) < 0)
			return dupErr;
		if (FindDupOrOutOfBoundsInQueue(dicData, candQueueOff, (uint16_t)usedCount,
						(uint16_t)maxEntries, tailIdx, &dupCandPos, &matchCand) < 0)
			return dupErr;
		if (!matchYomi && !matchCand) {
			if (dupYomiPos != 0xFFFFu)
				ShiftOutQueueHole(dicData, yomiQueueOff, (uint16_t)usedCount, dupYomiPos);
			if (dupCandPos != 0xFFFFu)
				ShiftOutQueueHole(dicData, candQueueOff, (uint16_t)usedCount, dupCandPos);
			dicData[entryTableOff + stride * tailIdx] = 0;
			dicData[52] = dicData[38];
			dicData[53] = dicData[39];
		} else {
			if (matchYomi) {
				for (i = 0; i < (uint16_t)usedCount; ++i) {
					uint16_t v = IwnnReadBe16(&dicData[yomiQueueOff + 2u * i]);
					if (v == tailIdx) {
						ShiftOutQueueHole(dicData, yomiQueueOff, (uint16_t)usedCount, i);
						break;
					}
				}
			}
			if (matchCand) {
				for (i = 0; i < (uint16_t)usedCount; ++i) {
					uint16_t v = IwnnReadBe16(&dicData[candQueueOff + 2u * i]);
					if (v == tailIdx) {
						ShiftOutQueueHole(dicData, candQueueOff, (uint16_t)usedCount, i);
						break;
					}
				}
			}
			dicData[entryTableOff + stride * tailIdx] = 0;
			dicData[52] = dicData[38];
			dicData[53] = dicData[39];
		}
		usedCount = IwnnSwap32(hdr[9]);
	} else if (pendingCount == (uint16_t)(usedCount - 1u)) {
		if (!canRepair)
			return IWNN_MAKE_ERR(0x22, 0x1F);
		if (FindDupOrOutOfBoundsInQueue(dicData, yomiQueueOff, (uint16_t)usedCount,
						(uint16_t)maxEntries, tailIdx, &dupYomiPos, &matchYomi) < 0)
			return dupErr;
		if (matchYomi) {
			for (i = 0; i < (uint16_t)usedCount; ++i) {
				if (IwnnReadBe16(&dicData[yomiQueueOff + 2u * i]) == tailIdx) {
					ShiftOutQueueHole(dicData, yomiQueueOff, (uint16_t)usedCount, i);
					break;
				}
			}
		}
		if (FindDupOrOutOfBoundsInQueue(dicData, candQueueOff, (uint16_t)usedCount,
						(uint16_t)maxEntries, tailIdx, &dupCandPos, &matchCand) < 0)
			return dupErr;
		if (matchCand) {
			for (i = 0; i < (uint16_t)usedCount; ++i) {
				if (IwnnReadBe16(&dicData[candQueueOff + 2u * i]) == tailIdx) {
					ShiftOutQueueHole(dicData, candQueueOff, (uint16_t)usedCount, i);
					break;
				}
			}
		}
		dicData[entryTableOff + stride * tailIdx] = 0;
		dicData[38] = dicData[52];
		dicData[39] = dicData[53];
		usedCount = IwnnSwap32(hdr[9]);
	} else {
		for (i = 0; i < (uint16_t)usedCount; ++i) {
			uint16_t yIdx = IwnnReadBe16(&dicData[yomiQueueOff + 2u * i]);
			uint16_t cIdx = IwnnReadBe16(&dicData[candQueueOff + 2u * i]);
			if (yIdx >= maxEntries || cIdx >= maxEntries)
				return dupErr;
		}
	}

	for (i = 0; i < (uint16_t)usedCount; ++i) {
		uint16_t yIdx = IwnnReadBe16(&dicData[yomiQueueOff + 2u * i]);
		uint16_t cIdx = IwnnReadBe16(&dicData[candQueueOff + 2u * i]);
		if (cIdx >= maxEntries)
			return dupErr;
		if (IwnnLearnGetQueueCand(state, hdr, yIdx, tmpMeta) == NULL)
			return dupErr;
	}
	return 0;
}

int IwnnRamDicInitTables(uint32_t *dicHeader)
{
	uint8_t *dicBytes = (uint8_t *)(void *)dicHeader;
	uint16_t *queue = (uint16_t *)(void *)(dicBytes + IwnnSwap32(dicHeader[15]));
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHeader[10]);
	uint8_t *entry;
	uint32_t i;

	for (i = 0; i <= (uint32_t)maxEntries; ++i)
		*queue++ = 0;
	queue = (uint16_t *)(void *)(dicBytes + IwnnSwap32(dicHeader[16]));
	for (i = 0; i <= (uint32_t)maxEntries; ++i)
		*queue++ = 0;
	entry = dicBytes + IwnnSwap32(dicHeader[8]);
	for (i = maxEntries; i != 0; --i) {
		*entry = 0;
		entry += (uint16_t)IwnnSwap32(dicHeader[11]);
	}
	return 0;
}

static int CheckLearnIterAllowed(const struct IwnnClassState *state, uint16_t wordIdx)
{
	uint16_t lo;
	uint16_t hi;

	if (state->learnIterLocked == 0)
		return 1;
	lo = state->learnIterStart;
	hi = state->learnIterEnd;
	if ((uint32_t)lo < (uint32_t)hi)
		return (wordIdx > lo && wordIdx < hi);
	return (wordIdx > lo || wordIdx < hi);
}

int IwnnLearnDicEvictOld(struct IwnnClassState *state, uint16_t count, uint8_t useQueue)
{
	uint8_t *learnDic = NULL;
	uint32_t *hdr = NULL;
	uint16_t i;
	uint16_t usedCount;

	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		uint32_t *d = (uint32_t *)state->dicSet.dic[i].handle;
		uint8_t memType = state->dicSet.dic[i].type;
		uint32_t dType;

		if (d == NULL || memType == IWNN_DIC_MEM_ROM || memType == IWNN_DIC_MEM_RAM)
			continue;
		dType = (memType == IWNN_DIC_MEM_EXTFILE) ? d[0] : IwnnSwap32(d[2]);
		if (dType == IWNN_DIC_TYPE_COMPRESSED) {
			learnDic = (uint8_t *)(void *)d;
			hdr = d;
			break;
		}
	}

	if (hdr == NULL)
		return 0;

	usedCount = (uint16_t)IwnnSwap32(hdr[9]);
	if (usedCount == 0)
		return 0;

	if (useQueue == 1u) {
		uint32_t maxEntries = IwnnSwap32(hdr[10]);
		uint16_t head = (uint16_t)IwnnSwap32(hdr[12]);
		uint32_t tableOff = IwnnSwap32(hdr[8]);
		uint32_t stride = (uint16_t)IwnnSwap32(hdr[11]);

		for (i = 0; i < count; ++i) {
			if (!CheckLearnIterAllowed(state, head))
				return IWNN_MAKE_ERR(0x36, 0x53);
			if ((learnDic[tableOff + stride * head] & 3u) != 0) {
				int err = IwnnLearnDeleteEntry(state, learnDic, head);
				if (err < 0)
					return err;
			}
			head = (uint16_t)(head + 1u);
			if ((uint32_t)head >= maxEntries)
				head = 0;
		}
		usedCount = (uint16_t)IwnnSwap32(hdr[9]);
	}

	{
		uint16_t prevCand[41];
		uint32_t candQueueOff = IwnnSwap32(hdr[15]);
		int16_t runLen = 0;
		uint8_t tmpMeta[4];

		prevCand[0] = 0;
		for (i = 0; i < usedCount; ++i) {
			uint16_t wordIdx = IwnnReadBe16(&learnDic[candQueueOff + 2u * i]);
			const uint16_t *candStr = IwnnLearnGetQueueCand(state, hdr, wordIdx, tmpMeta);
			if (candStr == NULL)
				return IWNN_MAKE_ERR(0x22, 0x53);
			if (IwnnStrCmp(candStr, prevCand) != 0) {
				runLen = 1;
				IwnnStrCpy(prevCand, candStr);
			} else if (++runLen > 50) {
				int err;
				if (!CheckLearnIterAllowed(state, wordIdx))
					return IWNN_MAKE_ERR(0x36, 0x53);
				err = IwnnLearnDeleteEntry(state, learnDic, wordIdx);
				if (err < 0)
					return err;
			}
		}
	}
	return 0;
}

int IwnnLearnDicGetScoreTime(struct IwnnClassState *state, const struct IwnnWordStem *stem,
			     uint16_t *outTime, uint8_t *outLen)
{
	const uint8_t *dicBytes = (const uint8_t *)stem->dicData;
	uint32_t dicVer = IwnnReadBe32(&dicBytes[4]);
	uint32_t infoOff;
	uint16_t packed;

	(void)state;
	if (dicVer != 0x40000u && dicVer != 0x30000u)
		return 0;
	infoOff = IwnnReadBe32(&dicBytes[68]) + 6u * (uint16_t)(stem->entryOffset >> 16);
	packed = IwnnReadBe16(&dicBytes[infoOff + 4u]);
	*outTime = packed >> 7;
	*outLen = (uint8_t)((packed >> 1) & 0x3Fu);
	return 1;
}

int IwnnLearnDicGetYomi(struct IwnnClassState *state, const struct IwnnWordStem *stem,
		       int subIdx, uint16_t *dst, uint32_t maxBytes)
{
	const uint8_t *dicBytes = (const uint8_t *)stem->dicData;
	uint32_t dicType = IwnnReadBe32(&dicBytes[8]);
	uint32_t dicVer = IwnnReadBe32(&dicBytes[4]);
	const uint8_t *entry;
	uint32_t byteLen;

	(void)state;
	(void)subIdx;
	if ((dicType == IWNN_DIC_TYPE_COMPRESSED && dicVer != 0x40000u) ||
	    (dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN && dicVer != 0x30000u)) {
		return 0;
	}
	entry = &dicBytes[82u * (uint16_t)(stem->entryOffset >> 16) + IwnnReadBe32(&dicBytes[56])];
	byteLen = entry[0];
	if (maxBytes < byteLen + 2u)
		return IWNN_MAKE_ERR(0x14, 0x66);
	sce_paf_memcpy(dst, entry + 2u, byteLen);
	dst[(byteLen & 0xFEu) >> 1] = 0;
	return (int)((uint8_t)byteLen >> 1);
}

uint32_t IwnnRomDicGetWordAttr(const uint32_t *dicHeader, int attrIdx)
{
	const uint8_t *dicBytes = (const uint8_t *)(const void *)dicHeader;
	uint32_t idxOff = IwnnSwap32(dicHeader[14]);
	uint32_t idxBytes = IwnnSwap32(dicHeader[15]);
	uint32_t valOff = IwnnSwap32(dicHeader[19]);
	uint32_t count = IwnnSwap32(dicHeader[20]);
	uint32_t valBytes = IwnnSwap32(dicHeader[21]);
	uint32_t tableIdx;

	if (idxBytes == 0 || count == 0 || valBytes == 0)
		return 0;
	tableIdx = ReadBeUintN(&dicBytes[idxOff + (uint32_t)attrIdx * idxBytes - idxBytes], idxBytes);
	if (tableIdx == 0)
		return 0;
	{
		uint8_t raw[4];
		uint32_t outWord = 0;
		const uint8_t *src = &dicBytes[valOff + tableIdx * valBytes - valBytes];
		uint32_t i;

		sce_paf_memset(raw, 0, sizeof(raw));
		for (i = 0; i < valBytes && i < 4u; ++i)
			raw[i] = src[i];
		sce_paf_memcpy(&outWord, raw, 4);
		return outWord;
	}
}

static int EvalRomCandidateScore(struct IwnnClassState *state, struct IwnnWordStem *stem,
				 uint8_t attrByte, uint32_t attrVal)
{
	int score = (int)(attrByte & 0x7Fu);

	if (attrVal != 0) {
		int bonus = IwnnLearnNormalizeScore(state, (int)attrVal);
		uint16_t hi = stem->yomiInfo;
		uint16_t lo = stem->loc.range.minScore;
		if (hi > lo)
			bonus = (63 * bonus) / (int)(hi - lo);
		score += bonus;
	}
	return score;
}

static uint16_t NormalizeRomScore(const struct IwnnWordStem *stem, int bestScore)
{
	uint16_t lo = stem->loc.range.minScore;
	uint16_t hi = stem->yomiInfo;
	int16_t scaled = (int16_t)((bestScore * (int)(hi - lo)) / 63 + (int)lo);

	if (scaled < (int16_t)stem->dicScoreLow)
		return stem->dicScoreLow;
	if (scaled > (int16_t)stem->stemInfo)
		return stem->stemInfo;
	return (uint16_t)scaled;
}

int IwnnRamDicSearch(struct IwnnClassState *state, const struct IwnnSearchKey *key,
		     struct IwnnWordStem *stem)
{
	const uint8_t *dicBytes = (const uint8_t *)stem->dicData;
	const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
	uint16_t extLen = key->extLen;
	uint16_t yomiLen = key->readingLen;
	const uint8_t *yomiOffTbl;
	uint32_t candStart;
	uint32_t candEnd;
	uint32_t candTableOff;

	if (key->operation == 0 || key->operation > 2u) {
		stem->stemOpFlags = 3;
		return 0;
	}
	if (key->operation == 1u && sce_paf_wcslen((const wchar_t *)key->reading) == 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	if (extLen == 0 || key->mode != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	if ((stem->stemOpFlags & 0xFu) == 1u) {
		uint32_t yomiCount = IwnnSwap32(dicHdr[8]);
		uint32_t maxYomiIdx = IwnnSwap32(dicHdr[9]);
		uint32_t yomiIdx;
		uint32_t indOff = IwnnSwap32(dicHdr[13]);
		uint32_t indWord;

		if (yomiCount < extLen) {
			stem->stemOpFlags = 3;
			return 0;
		}
		yomiOffTbl = &dicBytes[IwnnSwap32(dicHdr[12])];
		yomiIdx = IwnnReadBe32(&yomiOffTbl[4u * extLen - 4u]);
		if (yomiIdx == 0 || maxYomiIdx < yomiIdx) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->matchPos = yomiIdx;
		indWord = IwnnReadBe32(&dicBytes[indOff + 4u * yomiIdx - 4u]);
		if ((dicBytes[indOff + 4u * yomiIdx - 4u] & 0x80u) == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->subOffset = (indWord & 0xFFFFFFu) + yomiIdx - 1u;

		if (key->operation == 1u && yomiLen > 0) {
			uint32_t lo = stem->matchPos;
			uint32_t hi = stem->subOffset;
			uint32_t candTableBase = IwnnSwap32(dicHdr[10]);
			uint32_t strBase = IwnnSwap32(dicHdr[11]);
			uint16_t kLen = yomiLen;
			int foundLeft = 0;
			uint32_t leftPos = 0;

			while (lo <= hi && hi <= stem->subOffset && lo >= stem->matchPos) {
				uint32_t mid = (lo + hi) >> 1;
				uint32_t entryIdx = IwnnReadBe32(&dicBytes[indOff + 4u * mid]) & 0xFFFFFFu;
				const uint8_t *entry = &dicBytes[candTableBase + 10u * entryIdx - 10u];
				uint16_t eYomiLen = (entry[0] >> 1) & 0x3Fu;
				uint32_t cmpLen = (kLen < eYomiLen) ? kLen : eYomiLen;
				uint32_t strOff = IwnnReadBe32(entry) & 0xFFFFFFu;
				int cmp = sce_paf_memcmp(&dicBytes[strBase + strOff], key->reading, 2u * cmpLen);

				if (cmp < 0) {
					lo = mid + 1u;
				} else if (cmp > 0) {
					if (mid == 0)
						break;
					hi = mid - 1u;
				} else {
					if (eYomiLen >= kLen) {
						leftPos = mid;
						foundLeft = 1;
					}
					if (lo == hi)
						break;
					if (kLen == eYomiLen) {
						hi = mid;
					} else if (kLen < eYomiLen) {
						if (mid == 0)
							break;
						hi = mid - 1u;
					} else {
						lo = mid + 1u;
					}
				}
			}
			if (!foundLeft) {
				stem->stemOpFlags = 3;
				return 0;
			}
			stem->matchPos = leftPos;
			int foundRight = 0;
			lo = leftPos;
			hi = stem->subOffset;
			while (lo <= hi) {
				uint32_t mid = (lo + hi) >> 1;
				uint32_t entryIdx = IwnnReadBe32(&dicBytes[indOff + 4u * mid]) & 0xFFFFFFu;
				const uint8_t *entry = &dicBytes[candTableBase + 10u * entryIdx - 10u];
				uint16_t eYomiLen = (entry[0] >> 1) & 0x3Fu;
				uint32_t cmpLen = (kLen < eYomiLen) ? kLen : eYomiLen;
				uint32_t strOff = IwnnReadBe32(entry) & 0xFFFFFFu;
				int cmp = sce_paf_memcmp(&dicBytes[strBase + strOff], key->reading, 2u * cmpLen);

				if (cmp == 0) {
					leftPos = mid;
					foundRight = 1;
				}
				if (cmp < 0 || (cmp == 0 && kLen <= eYomiLen))
					lo = mid + 1u;
				else
					hi = mid - 1u;
			}
			if (!foundRight) {
				stem->stemOpFlags = 3;
				return 0;
			}
			stem->subOffset = leftPos;
		}

		{
			int bestScore = -10000;
			uint32_t bestIdx = 0;
			uint32_t idx;

			candTableOff = IwnnSwap32(dicHdr[13]);
			for (idx = stem->matchPos; idx <= stem->subOffset; ++idx) {
				uint32_t rawWord = IwnnReadBe32(&dicBytes[candTableOff + 4u * idx]);
				uint32_t attrVal = IwnnRomDicGetWordAttr(dicHdr, (int)(rawWord & 0xFFFFFFu));
				int sc = EvalRomCandidateScore(state, stem, dicBytes[candTableOff + 4u * idx], attrVal);
				if (sc > bestScore) {
					bestScore = sc;
					bestIdx = idx;
				}
			}
			stem->depth = 16;
			stem->entryOffset = bestIdx;
			{
				uint32_t rawWord = IwnnReadBe32(&dicBytes[candTableOff + 4u * bestIdx]);
				stem->wordId = IwnnRomDicGetWordAttr(dicHdr, (int)(rawWord & 0xFFFFFFu));
			}
			stem->loc.range.score = NormalizeRomScore(stem, bestScore);
			stem->stemOpFlags = 2;
			return 1;
		}
	}

	candTableOff = IwnnSwap32(dicHdr[13]);
	candStart = stem->entryOffset;
	candEnd = stem->subOffset;
	{
		uint32_t curRaw = IwnnReadBe32(&dicBytes[candTableOff + 4u * candStart]);
		int targetScore = EvalRomCandidateScore(
			state, stem, dicBytes[candTableOff + 4u * candStart],
			IwnnRomDicGetWordAttr(dicHdr, (int)(curRaw & 0xFFFFFFu)));
		int bestScore = -10000;
		uint32_t bestIdx = 0;
		int found = 0;
		int wrapped = 0;
		uint32_t idx = (candEnd <= candStart) ? stem->matchPos : (candStart + 1u);

		if (candEnd < idx) {
			stem->stemOpFlags = 3;
			return 0;
		}
		while (idx <= candEnd) {
			uint32_t rawWord = IwnnReadBe32(&dicBytes[candTableOff + 4u * idx]);
			uint32_t attrVal = IwnnRomDicGetWordAttr(dicHdr, (int)(rawWord & 0xFFFFFFu));
			int sc = EvalRomCandidateScore(state, stem, dicBytes[candTableOff + 4u * idx], attrVal);

			if (idx > candStart && sc == targetScore) {
				stem->entryOffset = idx;
				stem->stemOpFlags = 2;
				stem->depth = 16;
				stem->wordId = IwnnRomDicGetWordAttr(dicHdr, (int)(rawWord & 0xFFFFFFu));
				return 1;
			}
			if (sc < targetScore && (sc > bestScore || (sc == bestScore && idx < bestIdx))) {
				found = 1;
				bestScore = sc;
				bestIdx = idx;
			}
			++idx;
			if (idx > candEnd && !wrapped) {
				idx = stem->matchPos;
				candEnd = candStart - 1u;
				wrapped = 1;
			}
		}
		if (!found) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->entryOffset = bestIdx;
		stem->depth = 16;
		stem->stemOpFlags = 2;
		{
			uint32_t rawWord = IwnnReadBe32(&dicBytes[candTableOff + 4u * bestIdx]);
			stem->wordId = IwnnRomDicGetWordAttr(dicHdr, (int)(rawWord & 0xFFFFFFu));
		}
		stem->loc.range.score = NormalizeRomScore(stem, bestScore);
		return 1;
	}
}

int IwnnRomDicSetStemAttr(const struct IwnnWordStem *srcStem, struct IwnnWordResult *result)
{
	struct IwnnWordStem *dstStem = &result->stem;
	const uint8_t *dicBytes;
	const uint32_t *dicHdr;
	uint32_t entryIdx;
	const uint8_t *entry;
	uint32_t hinsiBase;
	uint16_t packedHinsi;
	uint8_t fBits;
	uint8_t bBits;
	uint16_t fVal = 0;
	uint16_t bVal = 0;
	uint8_t fSize;
	uint8_t bSize;
	uint32_t bOff;
	uint8_t yLen;
	uint8_t kLen;
	uint16_t fHinsi;
	uint16_t bHinsi;

	if ((srcStem->stemOpFlags & 0xFu) == 3u)
		return 0;
	dicBytes = (const uint8_t *)srcStem->dicData;
	dicHdr = (const uint32_t *)srcStem->dicData;
	entryIdx = IwnnReadBe32(&dicBytes[IwnnSwap32(dicHdr[13]) + 4u * srcStem->entryOffset]) & 0xFFFFFFu;
	entry = &dicBytes[IwnnSwap32(dicHdr[10]) + 10u * entryIdx - 10u];
	hinsiBase = IwnnSwap32(dicHdr[16]);
	packedHinsi = IwnnReadBe16(&entry[8]);
	fBits = dicBytes[71];
	bBits = dicBytes[75];
	if (fBits != 0)
		fVal = (uint16_t)(packedHinsi >> (16u - fBits));
	if (bBits != 0)
		bVal = (uint16_t)((packedHinsi >> (16u - fBits - bBits)) & (0xFFFFu >> (16u - bBits)));
	fSize = dicBytes[70];
	bSize = dicBytes[74];
	fHinsi = (fSize == 2u) ? IwnnReadBe16(&dicBytes[hinsiBase + fSize * fVal])
				: dicBytes[hinsiBase + fSize * fVal];
	bOff = hinsiBase + fSize * IwnnReadBe16(&dicBytes[68]) + bSize * bVal;
	bHinsi = (bSize == 2u) ? IwnnReadBe16(&dicBytes[bOff]) : dicBytes[bOff];
	yLen = (entry[0] >> 1) & 0x3Fu;
	kLen = (entry[4] >> 1) & 0x3Fu;
	if (kLen == 0)
		kLen = yLen;
	dstStem->dicScoreLow = srcStem->loc.range.score;
	IwnnCopyStemData(dstStem, srcStem);
	dstStem->yomiInfo = (uint16_t)((fHinsi << 7) | yLen);
	dstStem->stemInfo = (uint16_t)((bHinsi << 7) | kLen);
	result->fzkFlagsLow = 0;
	return 1;
}

int IwnnRomDicGetStroke(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	uint8_t opMode = stem->stemOpFlags >> 4;
	const uint8_t *dicBytes;
	const uint32_t *dicHdr;
	uint32_t entryIdx;
	const uint8_t *entry;
	uint8_t yLen;
	uint32_t byteLen;
	uint32_t strOff;

	if (opMode != 1u && opMode != 2u)
		return -0x646E;
	if ((stem->yomiInfo & 0x7Fu) == 0)
		return -0x646E;
	dicBytes = (const uint8_t *)stem->dicData;
	dicHdr = (const uint32_t *)stem->dicData;
	entryIdx = IwnnReadBe32(&dicBytes[IwnnSwap32(dicHdr[13]) + 4u * stem->entryOffset]) & 0xFFFFFFu;
	entry = &dicBytes[IwnnSwap32(dicHdr[10]) + 10u * entryIdx - 10u];
	yLen = (entry[0] >> 1) & 0x3Fu;
	if (maxBytes < 2u * (yLen + 1u))
		return -0x6B6E;
	byteLen = entry[0] & 0x7Eu;
	strOff = IwnnReadBe32(&entry[0]) & 0xFFFFFFu;
	sce_paf_memcpy(dst, &dicBytes[IwnnSwap32(dicHdr[11]) + strOff], byteLen);
	dst[yLen] = 0;
	return (int16_t)yLen;
}

int IwnnRomDicGetCand(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	uint8_t opMode = stem->stemOpFlags >> 4;
	const uint8_t *dicBytes;
	const uint32_t *dicHdr;
	uint32_t entryIdx;
	const uint8_t *entry;
	uint8_t cLen;
	uint32_t byteLen;
	uint32_t strOff;

	if (opMode != 1u && opMode != 2u)
		return -0x646F;
	if ((stem->yomiInfo & 0x7Fu) == 0)
		return -0x646F;
	dicBytes = (const uint8_t *)stem->dicData;
	dicHdr = (const uint32_t *)stem->dicData;
	entryIdx = IwnnReadBe32(&dicBytes[IwnnSwap32(dicHdr[13]) + 4u * stem->entryOffset]) & 0xFFFFFFu;
	entry = &dicBytes[IwnnSwap32(dicHdr[10]) + 10u * entryIdx - 10u];
	cLen = (entry[4] >> 1) & 0x3Fu;
	if (cLen == 0) {
		uint8_t yLen = (entry[0] >> 1) & 0x3Fu;
		if (maxBytes < 2u * (yLen + 1u))
			return -0x6B6F;
		byteLen = entry[0] & 0x7Eu;
		strOff = IwnnReadBe32(&entry[0]) & 0xFFFFFFu;
		if ((entry[4] & 0x80u) != 0) {
			uint16_t tmpBuf[42];
			sce_paf_memcpy(tmpBuf, &dicBytes[IwnnSwap32(dicHdr[11]) + strOff], byteLen);
			tmpBuf[yLen] = 0;
			IwnnHiraganaToKatakana(tmpBuf, dst, yLen);
		} else {
			sce_paf_memcpy(dst, &dicBytes[IwnnSwap32(dicHdr[11]) + strOff], byteLen);
		}
		dst[yLen] = 0;
		return (int16_t)yLen;
	}
	if (maxBytes < 2u * (cLen + 1u))
		return -0x6B6F;
	byteLen = entry[4] & 0x7Eu;
	strOff = IwnnReadBe32(&entry[4]) & 0xFFFFFFu;
	sce_paf_memcpy(dst, &dicBytes[IwnnSwap32(dicHdr[11]) + strOff], byteLen);
	dst[cLen] = 0;
	return (int16_t)cLen;
}

int IwnnProgDicGetSubInfo(struct IwnnClassState *state, const struct IwnnWordStem *stem,
			  uint8_t idx, uint16_t *dst, uint32_t maxBytes)
{
	uint8_t opMode = stem->stemOpFlags >> 4;
	const uint8_t *dicBytes;
	const uint32_t *dicHdr;
	const uint8_t *subDic;
	const uint32_t *subHdr;
	uint32_t indOff;
	uint32_t entryIdx;
	const uint8_t *entry;
	uint16_t lenField;
	uint32_t byteLen;

	(void)state;
	if (opMode != 1u && opMode != 2u)
		return IWNN_MAKE_ERR(0x1B, 0x99);
	if ((stem->yomiInfo & 0x7Fu) == 0)
		return IWNN_MAKE_ERR(0x1B, 0x99);
	dicBytes = (const uint8_t *)stem->dicData;
	dicHdr = (const uint32_t *)stem->dicData;
	if (idx >= 2u)
		return IWNN_MAKE_ERR(0x1B, 0x99);
	subDic = (const uint8_t *)stem->addInfo[idx];
	subHdr = (const uint32_t *)subDic;
	indOff = IwnnSwap32(dicHdr[13]);
	entryIdx = IwnnReadBe32(&dicBytes[indOff + 4u * stem->entryOffset]) & 0xFFFFFFu;
	entry = &subDic[IwnnSwap32(subHdr[4]) + 6u * entryIdx];
	lenField = IwnnReadBe16(entry - 6);
	byteLen = lenField & 0xFFFEu;
	if (maxBytes < byteLen + 2u)
		return IWNN_MAKE_ERR(0x14, 0x99);
	if (idx == 0 && (IwnnSwap32(subHdr[9]) & 0x80u) != 0 && (lenField >> 1) > 40u)
		return IWNN_MAKE_ERR(0x14, 0x99);
	{
		uint32_t strOff = IwnnReadBe32(entry - 4);
		sce_paf_memcpy(dst, &subDic[IwnnSwap32(subHdr[6]) + strOff], byteLen);
		dst[lenField >> 1] = 0;
		return (int16_t)(lenField >> 1);
	}
}

int IwnnRuleGetPos(const uint16_t *ruleDic, uint8_t posType)
{
	if (ruleDic == NULL)
		return 0;
	switch (posType) {
	case 0:  return (int16_t)IwnnSwap16(ruleDic[20]);
	case 1:  return (int16_t)IwnnSwap16(ruleDic[22]);
	case 2:  return (int16_t)IwnnSwap16(ruleDic[23]);
	case 3:  return (int16_t)IwnnSwap16(ruleDic[21]);
	case 4:  return (int16_t)IwnnSwap16(ruleDic[24]);
	case 5:  return (int16_t)IwnnSwap16(ruleDic[25]);
	case 6:  return (int16_t)IwnnSwap16(ruleDic[27]);
	case 7:  return (int16_t)IwnnSwap16(ruleDic[28]);
	case 8:  return (int16_t)IwnnSwap16(ruleDic[29]);
	case 9:  return (int16_t)IwnnSwap16(ruleDic[30]);
	case 10: return (int16_t)IwnnSwap16(ruleDic[31]);
	case 11: return (int16_t)IwnnSwap16(ruleDic[32]);
	case 12: return (int16_t)IwnnSwap16(ruleDic[33]);
	case 13: return (int16_t)IwnnSwap16(ruleDic[34]);
	case 14: return (int16_t)IwnnSwap16(ruleDic[26]);
	case 15: return (int16_t)IwnnSwap16(ruleDic[41]);
	case 16: return (int16_t)IwnnSwap16(ruleDic[42]);
	default: return 0;
	}
}

int IwnnRuleGetConnectRow(const uint8_t *ruleDic, uint16_t hinsi, uint8_t backFlag,
			  uint32_t *outPtr)
{
	uint32_t bitCount;
	uint32_t off;
	uint32_t rowBytes;

	if (ruleDic == NULL || hinsi == 0)
		return 0;
	if (backFlag != 0) {
		bitCount = IwnnReadBe16(&ruleDic[30]);
		off = IwnnReadBe32(&ruleDic[36]);
	} else {
		bitCount = IwnnReadBe16(&ruleDic[28]);
		off = IwnnReadBe32(&ruleDic[32]);
	}
	rowBytes = (uint16_t)((bitCount + 7u) >> 3);
	*outPtr = (uint32_t)(uintptr_t)&ruleDic[off + (uint32_t)(hinsi - 1u) * rowBytes];
	return 0;
}

int IwnnRuleGetPosLimits(const uint8_t *ruleDic, uint16_t *outFront, uint16_t *outBack)
{
	if (ruleDic == NULL)
		return 0;
	*outFront = IwnnReadBe16(&ruleDic[28]);
	*outBack = IwnnReadBe16(&ruleDic[30]);
	return 0;
}
