#include "iwnn_internal.h"

static uint32_t ReadBeUintN(const uint8_t *p, uint32_t nBytes)
{
	uint32_t v = p[0];
	uint32_t i;

	for (i = 1; i < nBytes; ++i)
		v = (v << 8) | p[i];
	return v;
}

static uint16_t LearnQueueNextActive(const uint32_t *dicHdr, uint16_t startIdx, uint16_t maxEntries)
{
	const uint8_t *dicBytes = (const uint8_t *)dicHdr;
	uint16_t cur = startIdx;
	uint16_t tries;

	if (maxEntries > 0) {
		const uint8_t *tableBase = &dicBytes[IwnnSwap32(dicHdr[8])];
		uint16_t stride = (uint16_t)IwnnSwap32(dicHdr[11]);
		tries = 0;
		do {
			cur = (uint16_t)(cur + 1);
			if (cur >= maxEntries)
				cur = 0;
			if ((tableBase[(uint32_t)cur * stride] & 3u) != 0)
				return cur;
			tries = (uint16_t)(tries + 1);
		} while (tries < maxEntries);
	}
	return 0;
}

int IwnnRamDicDeleteWord(struct IwnnClassState *state, struct IwnnSearchLoc *loc)
{
	uint16_t wordIdx = (uint16_t)(loc->entryOffset >> 16);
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

	ret = IwnnLearnDeleteEntry(state, (uint8_t *)loc->dicData, wordIdx);
	if (ret < 0)
		return ret;
	return (ret != 0) ? 0 : IWNN_MAKE_ERR(0x24, 0x14);
}

int IwnnRamDicStepCursor(struct IwnnClassState *state, const struct IwnnWordStem *srcStem,
			 struct IwnnWord *dstWord)
{
	const uint32_t *dicHdr = (const uint32_t *)srcStem->dicData;
	const uint8_t *dicBytes = (const uint8_t *)srcStem->dicData;
	uint8_t opMode = (srcStem->stemOpFlags >> 4) & 0xFu;
	uint32_t queueOff = (opMode == 3u) ? IwnnSwap32(dicHdr[16]) : IwnnSwap32(dicHdr[15]);
	uint16_t wordIdx = IwnnReadBe16(&dicBytes[queueOff + 2u * (uint16_t)srcStem->entryOffset]);
	uint8_t steps = srcStem->depth & 0xFu;
	const struct IwnnLearnQueueMeta *meta;

	while (steps-- != 0) {
		wordIdx = LearnQueueNextActive(dicHdr, wordIdx, (uint16_t)IwnnSwap32(dicHdr[10]));
	}

	meta = IwnnLearnReadQueueMeta(state, dicHdr, wordIdx);
	if (meta == NULL)
		return -0x66E5;

	{
		int16_t score;
		dstWord->stem.searchLoc = srcStem->searchLoc;
		score = (int16_t)srcStem->loc.range.score;
		dstWord->stem.entryOffset = (uint16_t)dstWord->stem.entryOffset | ((uint32_t)wordIdx << 16);
		dstWord->stem.dicScoreLow = (uint16_t)score;
	}
	{
		uint16_t yomiHi = (uint16_t)(((dstWord->stem.yomiInfo & 0x7Fu) | (meta->foreHinsi << 7)) & 0xFF80u);
		uint16_t stemHi = (uint16_t)(dstWord->stem.stemInfo & 0xFF80u);
		uint8_t stemLen = meta->yomiCharLen & 0x7Fu;
		if (((srcStem->stemOpFlags >> 4) & 0xFu) == 3u) {
			uint8_t candLen = meta->candCharLen;
			uint16_t newStem = (uint16_t)((stemHi | stemLen) & 0x7Fu);
			if (candLen > 0)
				dstWord->stem.yomiInfo = (uint16_t)(yomiHi | (candLen & 0x7Fu));
			else
				dstWord->stem.yomiInfo = (uint16_t)(yomiHi | stemLen);
			dstWord->stem.stemInfo = (uint16_t)(newStem | (meta->backHinsi << 7));
		} else {
			uint8_t auxLen;
			dstWord->stem.yomiInfo = (uint16_t)(yomiHi | stemLen);
			auxLen = meta->candCharLen;
			if (auxLen > 0)
				stemLen = auxLen & 0x7Fu;
			dstWord->stem.stemInfo = (uint16_t)(((stemHi | stemLen) & 0x7Fu) | (meta->backHinsi << 7));
		}
	}
	dstWord->fzkFlagsLow = 0;
	return 1;
}

/* the score of the queue entry pos places after the queue top: the top gets the low score,
   the newest entry the high one */
static inline uint16_t QueueEntryScore(const uint16_t *scoreRange, int pos, uint16_t count)
{
	if (count > 1)
		return (uint16_t)((pos * (scoreRange[1] - scoreRange[0])) / (count - 1) + scoreRange[0]);
	return scoreRange[1];
}

int IwnnRamDicLookupAt(struct IwnnClassState *state, struct IwnnSearchLoc *loc,
		       struct IwnnWord *word, const uint16_t *scoreRange)
{
	const uint32_t *dicHdr = (const uint32_t *)loc->dicData;
	uint16_t queueTop = (uint16_t)IwnnSwap32(dicHdr[12]);
	uint16_t maxEntries = (uint16_t)IwnnSwap32(dicHdr[10]);
	uint16_t wordIdx = 0;
	const struct IwnnLearnQueueMeta *meta;
	uint16_t count;
	uint16_t backBits;
	uint8_t yomiLen;
	uint32_t dicType;
	int pos;
	int16_t score;

	wordIdx = LearnQueueNextActive(dicHdr,
				       (uint16_t)(word->stem.entryOffset >> 16), maxEntries);
	meta = IwnnLearnReadQueueMeta(state, dicHdr, wordIdx);

	if (meta == NULL)
		return -0x66AB;

	word->stem.entryOffset = (uint16_t)word->stem.entryOffset | ((uint32_t)wordIdx << 16);
	word->stem.yomiInfo = (uint16_t)((word->stem.yomiInfo & 0x7Fu) | (meta->foreHinsi << 7));
	word->stem.stemInfo = (uint16_t)((word->stem.stemInfo & 0x7Fu) | (meta->backHinsi << 7));

	dicHdr = (const uint32_t *)loc->dicData;
	count = (uint16_t)IwnnSwap32(dicHdr[10]);
	backBits = word->stem.stemInfo & 0xFF80u;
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
	word->stem.dicScoreLow = (uint16_t)score;

	yomiLen = meta->yomiCharLen & 0x7Fu;
	word->stem.yomiInfo = (uint16_t)((word->stem.yomiInfo & 0xFF80u) | yomiLen);
	if (meta->candCharLen != 0)
		word->stem.stemInfo = (uint16_t)(backBits | (meta->candCharLen & 0x7Fu));
	else
		word->stem.stemInfo = (uint16_t)(backBits | yomiLen);
	word->fzkFlagsLow = 0;
	return 1;
}

int IwnnUserDicGetStroke(struct IwnnClassState *state, const struct IwnnWordStem *stem,
			 uint16_t *dst, uint16_t maxBytes)
{
	uint16_t wordIdx = (uint16_t)(stem->entryOffset >> 16);
	uint16_t lenInfo = (((stem->stemOpFlags >> 4) & 0xFu) == 3u) ? stem->stemInfo : stem->yomiInfo;
	int yomiLen = lenInfo & 0x7F;
	uint8_t outLen[4];
	const uint16_t *src;

	if ((int)(uint16_t)((uint16_t)(yomiLen + 1) * 2u) > (int)maxBytes)
		return IWNN_MAKE_ERR(0x14, 0x1D);
	if (yomiLen == 0)
		return IWNN_MAKE_ERR(0x1B, 0x1D);

	src = (const uint16_t *)IwnnLearnGetQueueSlot(
		state, (const uint32_t *)stem->dicData, wordIdx, outLen);
	if (src == NULL)
		return IWNN_MAKE_ERR(0x22, 0x1D);
	IwnnStrCpy(dst, src);
	return (int16_t)outLen[0];
}

int IwnnUserDicGetCand(struct IwnnClassState *state, const struct IwnnWordStem *stem,
		       uint16_t *dst, uint16_t maxBytes)
{
	uint16_t wordIdx = (uint16_t)(stem->entryOffset >> 16);
	uint16_t lenInfo = (((stem->stemOpFlags >> 4) & 0xFu) == 3u) ? stem->yomiInfo : stem->stemInfo;
	int candLen = lenInfo & 0x7F;
	uint8_t outLen[4];
	const uint16_t *src;

	if ((uint32_t)maxBytes < (uint32_t)(2 * (candLen + 1)))
		return IWNN_MAKE_ERR(0x14, 0x1C);
	src = IwnnLearnGetQueueCand(
		state, (const uint32_t *)stem->dicData, wordIdx, outLen);
	if (src == NULL)
		return IWNN_MAKE_ERR(0x22, 0x1C);
	IwnnStrCpy(dst, src);
	return (int16_t)candLen;
}

static inline void ShiftQueueLeftCount(uint16_t *q, uint16_t startPos, uint16_t shiftCount)
{
	uint16_t i;

	for (i = 0; i < shiftCount; ++i)
		q[startPos + i] = q[startPos + i + 1u];
}

int IwnnRamDicVerifyAndRepair(struct IwnnClassState *state, uint8_t *dicData, uint8_t canRepair)
{
	uint32_t *hdr = (uint32_t *)(void *)dicData;
	uint32_t dicType = IwnnSwap32(hdr[2]);
	uint16_t usedCount;
	uint16_t maxEntries;
	uint8_t *yomiQ;
	uint8_t *candQ;
	uint16_t pendingCount;
	uint16_t tailIdx;
	uint16_t i;
	uint16_t prevVal = 0;
	int dupErr = canRepair ? IWNN_MAKE_ERR(0x23, 0x1F) : IWNN_MAKE_ERR(0x22, 0x1F);
	uint8_t tmpMeta[4];

	if (dicType != IWNN_DIC_TYPE_COMPRESSED && dicType != IWNN_DIC_TYPE_COMPRESSED_LEARN)
		return IWNN_MAKE_ERR(0x0E, 0x1F);

	usedCount = (uint16_t)IwnnSwap32(hdr[9]);
	maxEntries = (uint16_t)IwnnSwap32(hdr[10]);
	if (usedCount > maxEntries)
		return dupErr;

	yomiQ = &dicData[IwnnSwap32(hdr[15])];
	for (i = 0; i < usedCount; ++i) {
		prevVal = IwnnReadBe16(&yomiQ[2u * i]);
		if (prevVal >= maxEntries)
			return dupErr;
	}

	candQ = &dicData[IwnnSwap32(hdr[16])];
	for (i = 0; i < usedCount; ++i) {
		prevVal = IwnnReadBe16(&candQ[2u * i]);
		if (prevVal >= maxEntries)
			return dupErr;
	}

	pendingCount = IwnnReadBe16(&dicData[52]);
	tailIdx = IwnnReadBe16(&dicData[54]);
	if ((pendingCount != usedCount &&
	     pendingCount != (uint16_t)(usedCount + 1u) &&
	     pendingCount != (uint16_t)(usedCount - 1u)) ||
	    tailIdx >= maxEntries) {
		return dupErr;
	}

	if (pendingCount == (uint16_t)(usedCount + 1u)) {
		uint16_t dupPos = 0xFFFFu;
		int foundTailYomi = 0;

		if (!canRepair)
			return IWNN_MAKE_ERR(0x22, 0x1F);

		for (i = 0; i < usedCount; ++i) {
			uint16_t v = IwnnReadBe16(&yomiQ[2u * i]);
			if (v == tailIdx) {
				foundTailYomi = 1;
				break;
			}
			if (i > 0 && prevVal == v) {
				dupPos = (uint16_t)(i - 1u);
				break;
			}
			prevVal = v;
		}

		if (foundTailYomi) {
			uint16_t dupCandPos = 0xFFFFu;
			int foundTailCand = 0;

			for (i = 0; i < usedCount; ++i) {
				uint16_t v = IwnnReadBe16(&candQ[2u * i]);
				if (v == tailIdx) {
					foundTailCand = 1;
					break;
				}
				if (i > 0 && prevVal == v) {
					dupCandPos = (uint16_t)(i - 1u);
					break;
				}
				prevVal = v;
			}

			if (foundTailCand) {
				dicData[38] = dicData[52];
				dicData[39] = dicData[53];
			} else {
				uint32_t entryTableOff = IwnnSwap32(hdr[8]);
				uint16_t stride = (uint16_t)IwnnSwap32(hdr[11]);

				if (dupCandPos != 0xFFFFu)
					ShiftQueueLeftCount((uint16_t *)(void *)candQ, dupCandPos,
							    (uint16_t)(usedCount - dupCandPos));
				for (i = 0; i < usedCount; ++i) {
					if (IwnnReadBe16(&yomiQ[2u * i]) == tailIdx)
						ShiftQueueLeftCount((uint16_t *)(void *)yomiQ, i,
								    (uint16_t)(usedCount - i));
				}
				dicData[entryTableOff + (uint32_t)stride * tailIdx] = 0;
				dicData[52] = dicData[38];
				dicData[53] = dicData[39];
				yomiQ = &dicData[IwnnSwap32(hdr[15])];
				usedCount = (uint16_t)IwnnSwap32(hdr[9]);
			}
		} else {
			uint32_t entryTableOff = IwnnSwap32(hdr[8]);
			uint16_t stride = (uint16_t)IwnnSwap32(hdr[11]);

			if (dupPos != 0xFFFFu) {
				ShiftQueueLeftCount((uint16_t *)(void *)yomiQ, dupPos,
						    (uint16_t)(usedCount - dupPos));
			} else {
				uint16_t dupCandPos = 0xFFFFu;
				int foundTailCand = 0;

				for (i = 0; i < usedCount; ++i) {
					uint16_t v = IwnnReadBe16(&candQ[2u * i]);
					if (v == tailIdx) {
						foundTailCand = 1;
						ShiftQueueLeftCount((uint16_t *)(void *)candQ, i,
								    (uint16_t)(usedCount - i));
						break;
					}
					if (i > 0 && prevVal == v) {
						dupCandPos = (uint16_t)(i - 1u);
						break;
					}
					prevVal = v;
				}
				if (!foundTailCand && dupCandPos != 0xFFFFu)
					ShiftQueueLeftCount((uint16_t *)(void *)candQ, dupCandPos,
							    (uint16_t)(usedCount - dupCandPos));
			}
			dicData[entryTableOff + (uint32_t)stride * tailIdx] = 0;
			dicData[52] = dicData[38];
			dicData[53] = dicData[39];
			yomiQ = &dicData[IwnnSwap32(hdr[15])];
			usedCount = (uint16_t)IwnnSwap32(hdr[9]);
		}
	} else if (pendingCount == (uint16_t)(usedCount - 1u)) {
		uint32_t entryTableOff = IwnnSwap32(hdr[8]);
		uint16_t stride = (uint16_t)IwnnSwap32(hdr[11]);
		uint16_t holePos = 0xFFFFu;

		if (!canRepair)
			return IWNN_MAKE_ERR(0x22, 0x1F);

		for (i = 0; i < usedCount; ++i) {
			uint16_t v = IwnnReadBe16(&yomiQ[2u * i]);
			if (v == tailIdx) {
				holePos = i;
				break;
			}
			if (i > 0 && prevVal == v) {
				holePos = (uint16_t)(i - 1u);
				break;
			}
			prevVal = v;
		}
		if (holePos != 0xFFFFu) {
			uint16_t rem = (uint16_t)(usedCount - holePos);
			if (rem != 1u)
				ShiftQueueLeftCount((uint16_t *)(void *)yomiQ, holePos,
						    (uint16_t)(rem - 1u));
		}

		holePos = 0xFFFFu;
		for (i = 0; i < usedCount; ++i) {
			uint16_t v = IwnnReadBe16(&candQ[2u * i]);
			if (v == tailIdx) {
				holePos = i;
				break;
			}
			if (i > 0 && prevVal == v) {
				holePos = (uint16_t)(i - 1u);
				break;
			}
			prevVal = v;
		}
		if (holePos != 0xFFFFu) {
			uint16_t rem = (uint16_t)(usedCount - holePos);
			if (rem != 1u)
				ShiftQueueLeftCount((uint16_t *)(void *)candQ, holePos,
						    (uint16_t)(rem - 1u));
		}

		dicData[entryTableOff + (uint32_t)stride * tailIdx] = 0;
		dicData[38] = dicData[52];
		dicData[39] = dicData[53];
		yomiQ = &dicData[IwnnSwap32(hdr[15])];
		usedCount = (uint16_t)IwnnSwap32(hdr[9]);
	}

	for (i = 0; i < usedCount; ++i) {
		uint16_t yIdx = IwnnReadBe16(&yomiQ[2u * i]);
		if (IwnnLearnGetQueueCand(state, hdr, yIdx, tmpMeta) == NULL)
			return dupErr;
	}
	candQ = &dicData[IwnnSwap32(hdr[16])];
	for (i = 0; i < usedCount; ++i) {
		if (IwnnReadBe16(&candQ[2u * i]) >= maxEntries)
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

int IwnnLearnDicEvictOld(struct IwnnClassState *state, uint16_t count, uint8_t useQueue)
{
	uint16_t prevYomi[41];
	uint8_t tmpMeta;
	uint8_t *learnDic = NULL;
	uint32_t *hdr = NULL;
	int16_t i;
	uint16_t usedCount;
	int16_t runLen = 0;

	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		uint32_t *d = (uint32_t *)state->dicSet.dic[i].handle;
		uint8_t memType;
		uint32_t dType;

		if (d == NULL)
			continue;
		memType = state->dicSet.dic[i].type;
		if (memType == IWNN_DIC_MEM_ROM || memType == IWNN_DIC_MEM_RAM)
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

	if ((uint16_t)IwnnSwap32(hdr[9]) == 0)
		return 0;

	if (useQueue == 1u) {
		uint16_t maxEntries = (uint16_t)IwnnSwap32(hdr[10]);
		uint16_t head = (uint16_t)IwnnSwap32(hdr[12]);
		uint16_t j;

		for (j = 0; j < count; ++j) {
			if (state->learnIterLocked != 0) {
				uint16_t lo = state->learnIterStart;
				uint16_t hi = state->learnIterEnd;
				if ((int)lo >= (int)hi) {
					if ((int)lo >= (int)head && (int)hi <= (int)head)
						return IWNN_MAKE_ERR(0x36, 0x53);
				} else {
					if ((int)lo >= (int)head || (int)hi <= (int)head)
						return IWNN_MAKE_ERR(0x36, 0x53);
				}
			}
			if ((learnDic[IwnnSwap32(hdr[8]) + (uint16_t)IwnnSwap32(hdr[11]) * head] & 3u) != 0) {
				int err = IwnnLearnDeleteEntry(state, learnDic, head);
				if (err < 0)
					return err;
			}
			head = (uint16_t)(head + 1u);
			if (head >= maxEntries)
				head = 0;
		}
	}

	usedCount = (uint16_t)IwnnSwap32(hdr[9]);
	{
		const uint8_t *qPtr = &learnDic[IwnnSwap32(hdr[15])];
		uint16_t j;

		prevYomi[0] = 0;
		for (j = 0; j < usedCount; ++j) {
			uint16_t wordIdx = IwnnReadBe16(qPtr);
			const uint16_t *yomiStr = (const uint16_t *)IwnnLearnGetQueueSlot(
				state, hdr, wordIdx, &tmpMeta);
			if (yomiStr == NULL)
				return IWNN_MAKE_ERR(0x22, 0x53);
			if (IwnnStrCmp(yomiStr, prevYomi) == 0) {
				if (++runLen > 50) {
					int err;
					wordIdx = IwnnReadBe16(qPtr);
					if (state->learnIterLocked != 0) {
						uint16_t lo = state->learnIterStart;
						uint16_t hi = state->learnIterEnd;
						if ((int)lo >= (int)hi) {
							if ((int)lo >= (int)wordIdx && (int)hi <= (int)wordIdx)
								return IWNN_MAKE_ERR(0x36, 0x53);
						} else {
							if ((int)lo >= (int)wordIdx || (int)hi <= (int)wordIdx)
								return IWNN_MAKE_ERR(0x36, 0x53);
						}
					}
					err = IwnnLearnDeleteEntry(state, learnDic, wordIdx);
					if (err < 0)
						return err;
					continue;
				}
			} else {
				runLen = 1;
				IwnnStrCpy(prevYomi, yomiStr);
			}
			qPtr += 2;
		}
	}
	return 0;
}

int IwnnLearnDicGetScoreTime(struct IwnnClassState *state, const struct IwnnWordStem *stem,
			     uint16_t *outTime, uint8_t *outLen)
{
	const uint8_t *dicBytes = (const uint8_t *)stem->dicData;
	uint32_t dicVer = IwnnReadBe32(&dicBytes[4]);
	const uint8_t *entry;

	(void)state;
	if (dicVer != 0x30000u && dicVer != 0x40000u)
		return 0;
	entry = &dicBytes[IwnnReadBe32(&dicBytes[68]) + 6u * (uint16_t)(stem->entryOffset >> 16)];
	*outTime = (uint16_t)(IwnnReadBe16(&entry[4]) >> 7);
	*outLen = (uint8_t)((IwnnReadBe16(&entry[4]) >> 1) & 0x3Fu);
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
		return IWNN_MAKE_ERR(0x14, 0x96);
	sce_paf_memcpy(dst, entry + 2u, byteLen);
	dst[(byteLen & 0xFEu) >> 1] = 0;
	return (int16_t)((byteLen >> 1) & 0x7Fu);
}

uint32_t IwnnRomDicGetWordAttr(const uint32_t *dicHeader, int attrIdx)
{
	const uint8_t *dicBytes = (const uint8_t *)(const void *)dicHeader;
	const uint8_t *idxTbl = dicBytes + IwnnSwap32(dicHeader[14]);
	uint32_t idxBytes = IwnnSwap32(dicHeader[15]);
	const uint8_t *valTbl = dicBytes + IwnnSwap32(dicHeader[19]);
	uint32_t count = IwnnSwap32(dicHeader[20]);
	uint32_t valBytes = IwnnSwap32(dicHeader[21]);
	uint32_t outWord = 0;
	uint32_t tableIdx;

	if (idxTbl == NULL || idxBytes == 0 || valTbl == NULL || count == 0 || valBytes == 0)
		return 0;
	tableIdx = ReadBeUintN(&idxTbl[(uint32_t)attrIdx * idxBytes - idxBytes], idxBytes);
	if (tableIdx == 0)
		return 0;
	{
		const uint8_t *src = &valTbl[tableIdx * valBytes - valBytes];
		uint8_t *dst = (uint8_t *)(void *)&outWord;

		while (valBytes != 0) {
			*dst++ = *src++;
			--valBytes;
		}
	}
	return outWord;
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
		     struct IwnnWordStem *stem, uint16_t dicIdx)
{
	uint16_t extLen;

	(void)dicIdx;

	switch (key->operation) {
	case 1:
		if (sce_paf_wcslen((const wchar_t *)key->reading) == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		extLen = key->extLen;
		if (extLen == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		break;
	case 2:
		extLen = key->extLen;
		if (extLen == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		break;
	default:
		stem->stemOpFlags = 3;
		return 0;
	}

	if (key->mode != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	if ((stem->stemOpFlags & 0xFu) == 1u) {
		const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
		const uint8_t *dicBytes = (const uint8_t *)dicHdr;
		const uint16_t *reading = key->reading;
		int yomiLen = key->readingLen;
		int bestScore = -10000;
		const uint8_t *yomiOffTbl = &dicBytes[IwnnSwap32(dicHdr[12])];
		uint32_t yomiIdx;
		const uint8_t *indTbl;
		uint32_t lo;
		uint32_t hi;

		if (IwnnSwap32(dicHdr[8]) < extLen) {
			stem->stemOpFlags = 3;
			return 0;
		}
		yomiIdx = IwnnReadBe32(&yomiOffTbl[4u * extLen - 4u]);
		if (yomiIdx == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		indTbl = &dicBytes[IwnnSwap32(dicHdr[13])];
		if (IwnnSwap32(dicHdr[9]) < yomiIdx) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->matchPos = yomiIdx;
		if ((indTbl[4u * yomiIdx - 4u] & 0x80u) == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		hi = (IwnnReadBe32(&indTbl[4u * yomiIdx - 4u]) & 0xFFFFFFu) + yomiIdx - 1u;
		stem->subOffset = hi;
		lo = yomiIdx;

		if (key->operation == 1u && yomiLen > 0) {
			const uint8_t *candTable = &dicBytes[IwnnSwap32(dicHdr[10])];
			uint32_t foundPos = 0;
			uint8_t foundLeft = 0;

			if (lo > hi) {
				stem->stemOpFlags = 3;
				return 0;
			}
			for (;;) {
				uint32_t mid = (lo + hi) >> 1;
				uint32_t entryIdx = IwnnReadBe32(&indTbl[4u * mid]) & 0xFFFFFFu;
				const uint8_t *entry = &candTable[10u * entryIdx - 10u];
				int eYomiLen = (entry[0] >> 1) & 0x3F;
				int16_t cmpLen = (int16_t)((yomiLen < eYomiLen) ? yomiLen : eYomiLen);
				uint32_t strOff = IwnnReadBe32(entry) & 0xFFFFFFu;
				int cmp = (int16_t)sce_paf_memcmp(
					&dicBytes[IwnnSwap32(dicHdr[11]) + strOff],
					reading, 2u * (uint16_t)(cmpLen & 0x7FFF));

				if (cmp < 0) {
					lo = mid + 1u;
				} else if (cmp > 0) {
					hi = mid - 1u;
				} else {
					if (eYomiLen >= yomiLen) {
						foundPos = mid;
						foundLeft = 1;
					}
					if (lo == hi)
						break;
					if (yomiLen == eYomiLen) {
						hi = mid;
					} else if (yomiLen < eYomiLen) {
						hi = mid - 1u;
					} else {
						lo = mid + 1u;
					}
				}
				if (hi > stem->subOffset || lo < stem->matchPos || lo > hi)
					break;
			}
			if (foundLeft == 0) {
				stem->stemOpFlags = 3;
				return 0;
			}
			lo = foundPos;
			hi = stem->subOffset;
			stem->matchPos = foundPos;
			if (lo > hi) {
				stem->stemOpFlags = 3;
				return 0;
			}
			{
				uint8_t foundRight = 0;
				do {
					uint32_t mid = (lo + hi) >> 1;
					uint32_t entryIdx = IwnnReadBe32(&indTbl[4u * mid]) & 0xFFFFFFu;
					const uint8_t *entry = &candTable[10u * entryIdx - 10u];
					int eYomiLen = (entry[0] >> 1) & 0x3F;
					int16_t cmpLen = (int16_t)((yomiLen < eYomiLen) ? yomiLen : eYomiLen);
					uint32_t strOff = IwnnReadBe32(entry) & 0xFFFFFFu;
					int cmp = (int16_t)sce_paf_memcmp(
						&dicBytes[IwnnSwap32(dicHdr[11]) + strOff],
						reading, 2u * (uint16_t)(cmpLen & 0x7FFF));

					if (cmp < 0) {
						lo = mid + 1u;
					} else if (cmp > 0) {
						hi = mid - 1u;
					} else {
						foundPos = mid;
						foundRight = 1;
						if (yomiLen == eYomiLen) {
							lo = mid + 1u;
						} else if (yomiLen < eYomiLen) {
							lo = mid + 1u;
						} else {
							hi = mid - 1u;
						}
					}
				} while (lo <= hi);
				if (foundRight == 0) {
					stem->stemOpFlags = 3;
					return 0;
				}
				hi = foundPos;
				stem->subOffset = foundPos;
				dicHdr = (const uint32_t *)stem->dicData;
				lo = stem->matchPos;
			}
		}

		{
			uint32_t bestIdx = 0;
			uint32_t idx = lo;

			if (idx <= hi) {
				const uint32_t *curWord = (const uint32_t *)(const void *)&indTbl[4u * idx];
				do {
					int sc = (int)(*(const uint8_t *)curWord & 0x7Fu);
					uint32_t attrVal = IwnnRomDicGetWordAttr(
						dicHdr, (int)(IwnnSwap32(*curWord) & 0xFFFFFFu));
					if (attrVal != 0) {
						int norm = IwnnLearnNormalizeScore(state, attrVal);
						if (stem->yomiInfo > stem->loc.range.minScore)
							norm = (63 * norm) / (int)(stem->yomiInfo - stem->loc.range.minScore);
						sc += norm;
					}
					dicHdr = (const uint32_t *)stem->dicData;
					if (bestScore < sc) {
						bestScore = sc;
						bestIdx = idx;
					}
					++idx;
					++curWord;
				} while (idx <= stem->subOffset);
			}
			stem->depth = 16;
			stem->entryOffset = bestIdx;
			stem->wordId = IwnnRomDicGetWordAttr(
				dicHdr, (int)(IwnnReadBe32(&indTbl[4u * bestIdx]) & 0xFFFFFFu));
			stem->loc.range.score = NormalizeRomScore(stem, bestScore);
		}
	}

	if ((stem->stemOpFlags & 0xFu) == 1u) {
		stem->stemOpFlags = 2;
		return 1;
	}

	{
		const uint32_t *dicHdr = (const uint32_t *)stem->dicData;
		const uint8_t *dicBytes = (const uint8_t *)dicHdr;
		const uint8_t *indTbl = &dicBytes[IwnnSwap32(dicHdr[13])];
		uint32_t candStart = stem->entryOffset;
		uint32_t candEnd = stem->subOffset;
		uint32_t curRaw = IwnnReadBe32(&indTbl[4u * candStart]);
		int targetScore = EvalRomCandidateScore(
			state, stem, indTbl[4u * candStart],
			IwnnRomDicGetWordAttr(dicHdr, (int)(curRaw & 0xFFFFFFu)));
		int bestScore = -10000;
		uint32_t bestIdx = 0;
		uint8_t found = 0;
		int wrapped = 0;
		uint32_t idx = (candEnd <= candStart) ? stem->matchPos : (candStart + 1u);

		if (candEnd < idx) {
			stem->stemOpFlags = 3;
			return 0;
		}
		do {
			uint32_t rawWord = IwnnReadBe32(&indTbl[4u * idx]);
			uint32_t attrVal = IwnnRomDicGetWordAttr(
				(const uint32_t *)stem->dicData, (int)(rawWord & 0xFFFFFFu));
			int sc = EvalRomCandidateScore(state, stem, indTbl[4u * idx], attrVal);
			uint32_t origStart = stem->entryOffset;

			if (idx > origStart && sc == targetScore) {
				stem->entryOffset = idx;
				stem->stemOpFlags = 2;
				stem->depth = 16;
				stem->wordId = IwnnRomDicGetWordAttr(
					(const uint32_t *)stem->dicData, (int)(rawWord & 0xFFFFFFu));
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
				candEnd = origStart - 1u;
				wrapped = 1;
			}
		} while (idx <= candEnd);
		if (!found) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->entryOffset = bestIdx;
		stem->depth = 16;
		stem->stemOpFlags = 2;
		stem->wordId = IwnnRomDicGetWordAttr(
			(const uint32_t *)stem->dicData,
			(int)(IwnnReadBe32(&indTbl[4u * bestIdx]) & 0xFFFFFFu));
		stem->loc.range.score = NormalizeRomScore(stem, bestScore);
		return 1;
	}
}

int IwnnRomDicSetStemAttr(const struct IwnnWordStem *srcStem, struct IwnnWord *dstWord)
{
	struct IwnnWordStem *dstStem = &dstWord->stem;
	const uint8_t *dicBytes;
	const uint32_t *dicHdr;
	const uint32_t *indTbl;
	uint32_t entryIdx;
	const uint8_t *entBase;
	const uint8_t *entry;
	const uint8_t *hinsiBase;
	uint16_t packedHinsi;
	int8_t fBits;
	int8_t bBits;
	uint32_t fVal;
	uint32_t bVal;
	uint8_t fSize;
	uint8_t bSize;
	const uint8_t *fp;
	const uint8_t *bp;
	uint8_t yLen;
	int16_t kLen;
	uint16_t fHinsi;
	uint16_t bHinsi;

	if ((srcStem->stemOpFlags & 0xFu) == 3u)
		return 0;
	dicBytes = (const uint8_t *)srcStem->dicData;
	dicHdr = (const uint32_t *)srcStem->dicData;
	indTbl = (const uint32_t *)(const void *)&dicBytes[IwnnSwap32(dicHdr[13])];
	entryIdx = IwnnSwap32(indTbl[srcStem->entryOffset]) & 0xFFFFFFu;
	entBase = &dicBytes[IwnnSwap32(dicHdr[10])];
	entry = &entBase[10u * entryIdx];
	fVal = 0;
	fBits = (int8_t)dicBytes[71];
	bBits = (int8_t)dicBytes[75];
	packedHinsi = (uint16_t)(((uint32_t)entry[-2] << 8) | entry[-1]);
	hinsiBase = &dicBytes[IwnnSwap32(dicHdr[16])];
	if (fBits != 0)
		fVal = (uint16_t)((int)packedHinsi >> (16 - fBits));
	bVal = 0;
	if (bBits != 0)
		bVal = (uint16_t)(((int)packedHinsi >> (16 - fBits - bBits)) & (0xFFFF >> (16 - bBits)));
	fSize = dicBytes[70];
	fp = &hinsiBase[fSize * fVal];
	fHinsi = fp[0];
	if (fSize == 2u)
		fHinsi = (uint16_t)((fHinsi << 8) | fp[1]);
	bSize = dicBytes[74];
	bp = &hinsiBase[fSize * (int16_t)IwnnReadBe16(&dicBytes[68]) + bSize * bVal];
	bHinsi = bp[0];
	if (bSize == 2u)
		bHinsi = (uint16_t)((bHinsi << 8) | bp[1]);
	yLen = (entry[-10] >> 1) & 0x3Fu;
	kLen = (int16_t)((entry[-6] >> 1) & 0x3Fu);
	if (kLen == 0)
		kLen = yLen;
	dstStem->yomiInfo = (uint16_t)((dstStem->yomiInfo & 0x7Fu) | (fHinsi << 7));
	dstStem->yomiInfo = (uint16_t)((dstStem->yomiInfo & 0xFF80u) | yLen);
	dstStem->stemInfo = (uint16_t)((dstStem->stemInfo & 0x7Fu) | (bHinsi << 7));
	dstStem->stemInfo = (uint16_t)((dstStem->stemInfo & 0xFF80u) | (uint16_t)kLen);
	dstStem->dicScoreLow = (uint16_t)(int16_t)srcStem->loc.range.score;
	dstStem->searchLoc = srcStem->searchLoc;
	dstWord->fzkFlagsLow = 0;
	return 1;
}

int IwnnRomDicGetStroke(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	int opMode = (stem->stemOpFlags >> 4) & 0xF;
	const uint8_t *dicBytes;
	const uint32_t *dicHdr;
	const uint8_t *idxTbl;
	const uint8_t *entTbl;
	const uint8_t *yomiPool;
	uint32_t entryIdx;
	const uint8_t *entry;
	int yLen;
	uint32_t byteLen;
	uint32_t strOff;

	if (opMode != 1 && opMode != 2)
		return -0x646E;
	if ((stem->yomiInfo & 0x7Fu) == 0)
		return -0x646E;
	dicBytes = (const uint8_t *)stem->dicData;
	dicHdr = (const uint32_t *)stem->dicData;
	idxTbl = &dicBytes[IwnnSwap32(dicHdr[13])];
	entryIdx = IwnnReadBe32(&idxTbl[4u * stem->entryOffset]) & 0xFFFFFFu;
	entTbl = &dicBytes[IwnnSwap32(dicHdr[10])];
	entry = &entTbl[10u * entryIdx - 10u];
	yLen = (entry[0] >> 1) & 0x3F;
	if ((uint32_t)maxBytes < (uint32_t)((yLen + 1) << 1))
		return -0x6B6E;
	byteLen = entry[0] & 0x7Eu;
	strOff = IwnnReadBe32(&entry[0]) & 0xFFFFFFu;
	yomiPool = &dicBytes[IwnnSwap32(dicHdr[11])];
	sce_paf_memcpy(dst, &yomiPool[strOff], byteLen);
	dst[yLen] = 0;
	return (int16_t)yLen;
}

int IwnnRomDicGetCand(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	int opMode = (stem->stemOpFlags >> 4) & 0xF;
	const uint8_t *dicBytes;
	const uint32_t *dicHdr;
	const uint8_t *idxTbl;
	const uint8_t *entTbl;
	const uint8_t *strPool;
	uint32_t entryIdx;
	const uint8_t *entry;
	int cLen;
	uint32_t byteLen;
	uint32_t strOff;

	if (opMode != 1 && opMode != 2)
		return -0x646F;
	if ((stem->yomiInfo & 0x7Fu) == 0)
		return -0x646F;
	dicBytes = (const uint8_t *)stem->dicData;
	dicHdr = (const uint32_t *)stem->dicData;
	idxTbl = &dicBytes[IwnnSwap32(dicHdr[13])];
	entryIdx = IwnnReadBe32(&idxTbl[4u * stem->entryOffset]) & 0xFFFFFFu;
	entTbl = &dicBytes[IwnnSwap32(dicHdr[10])];
	entry = &entTbl[10u * entryIdx - 10u];
	cLen = (entry[4] >> 1) & 0x3F;
	if (cLen == 0) {
		int yLen = (entry[0] >> 1) & 0x3F;
		if ((uint32_t)maxBytes < (uint32_t)((yLen + 1) << 1))
			return -0x6B6F;
		byteLen = entry[0] & 0x7Eu;
		strOff = IwnnReadBe32(&entry[0]) & 0xFFFFFFu;
		strPool = &dicBytes[IwnnSwap32(dicHdr[11])];
		if ((entry[4] & 0x80u) != 0) {
			uint16_t tmpBuf[42];
			sce_paf_memcpy(tmpBuf, &strPool[strOff], byteLen);
			tmpBuf[yLen] = 0;
			IwnnHiraganaToKatakana(tmpBuf, dst, (uint16_t)yLen);
		} else {
			sce_paf_memcpy(dst, &strPool[strOff], byteLen);
		}
		dst[yLen] = 0;
		return (int16_t)yLen;
	}
	if ((uint32_t)maxBytes < (uint32_t)((cLen + 1) << 1))
		return -0x6B6F;
	byteLen = entry[4] & 0x7Eu;
	strOff = IwnnReadBe32(&entry[4]) & 0xFFFFFFu;
	strPool = &dicBytes[IwnnSwap32(dicHdr[11])];
	sce_paf_memcpy(dst, &strPool[strOff], byteLen);
	dst[cLen] = 0;
	return (int16_t)cLen;
}

int IwnnProgDicGetSubInfo(struct IwnnClassState *state, const struct IwnnWordStem *stem,
			  uint8_t idx, uint16_t *dst, uint32_t maxBytes)
{
	int opMode = (stem->stemOpFlags >> 4) & 0xF;
	const uint8_t *dicBytes;
	const uint32_t *dicHdr;
	const uint8_t *subDic;
	const uint32_t *subHdr;
	uint32_t indOff;
	uint32_t entryIdx;
	const uint8_t *entry;
	uint32_t lenField;
	uint16_t charLen;
	uint32_t byteLen;

	(void)state;
	if (opMode != 1 && opMode != 2)
		return IWNN_MAKE_ERR(0x1B, 0x99);
	if ((stem->yomiInfo & 0x7Fu) == 0)
		return IWNN_MAKE_ERR(0x1B, 0x99);
	dicBytes = (const uint8_t *)stem->dicData;
	dicHdr = (const uint32_t *)stem->dicData;
	indOff = IwnnSwap32(dicHdr[13]);
	entryIdx = IwnnSwap32(((const uint32_t *)(const void *)(dicBytes + indOff))[stem->entryOffset]) & 0xFFFFFFu;
	subDic = (const uint8_t *)stem->addInfo[idx];
	subHdr = (const uint32_t *)subDic;
	entry = &subDic[IwnnSwap32(subHdr[4]) + 6u * entryIdx];
	{
		const uint8_t *strPool;
		uint32_t strOff;
		uint32_t rawLen = ((uint32_t)entry[-6] << 8) | (uint32_t)entry[-5];

		charLen = (uint16_t)(rawLen >> 1);
		byteLen = (uint32_t)charLen * 2u;
		if (maxBytes < byteLen + 2u)
			return IWNN_MAKE_ERR(0x14, 0x99);
		if (idx == 0 && (IwnnSwap32(subHdr[9]) & 0x80u) != 0 && charLen > 40u)
			return IWNN_MAKE_ERR(0x14, 0x99);
		strPool = &subDic[IwnnSwap32(subHdr[6])];
		strOff = IwnnReadBe32(entry - 4);
		sce_paf_memcpy(dst, &strPool[strOff], (uint32_t)(uint16_t)(rawLen & 0xFFFEu));
		dst[charLen] = 0;
		return (int)charLen;
	}
}

int IwnnRuleGetPos(const void *ruleDic, uint8_t posType)
{
	const uint8_t *b = (const uint8_t *)ruleDic;

	if (b == NULL)
		return 0;
	switch (posType) {
	case 0:  return (int16_t)IwnnReadBe16(&b[40]);
	case 1:  return (int16_t)IwnnReadBe16(&b[44]);
	case 2:  return (int16_t)IwnnReadBe16(&b[46]);
	case 3:  return (int16_t)IwnnReadBe16(&b[42]);
	case 4:  return (int16_t)IwnnReadBe16(&b[48]);
	case 5:  return (int16_t)IwnnReadBe16(&b[50]);
	case 6:  return (int16_t)IwnnReadBe16(&b[54]);
	case 7:  return (int16_t)IwnnReadBe16(&b[56]);
	case 8:  return (int16_t)IwnnReadBe16(&b[58]);
	case 9:  return (int16_t)IwnnReadBe16(&b[60]);
	case 10: return (int16_t)IwnnReadBe16(&b[62]);
	case 11: return (int16_t)IwnnReadBe16(&b[64]);
	case 12: return (int16_t)IwnnReadBe16(&b[66]);
	case 13: return (int16_t)IwnnReadBe16(&b[68]);
	case 14: return (int16_t)IwnnReadBe16(&b[52]);
	case 15: return (int16_t)IwnnReadBe16(&b[82]);
	case 16: return (int16_t)IwnnReadBe16(&b[84]);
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
