#include "iwnn_internal.h"

#define IWNN_EXT_MAX_SLOTS	50u
#define IWNN_EXT_HIST_LIMIT	128u

struct IwnnExtStemMeta {
	uint16_t rawMeta[4];
	uint16_t baseScore;
	uint16_t candCharLen;
	uint16_t yomiCharLen;
	uint16_t foreTblIdx;
	uint16_t backTblIdx;
	uint16_t foreHinsi;
	uint16_t backHinsi;
};

static uint32_t ReadBe24(const uint8_t *p)
{
	return (((uint32_t)(uint16_t)(((uint32_t)p[0] << 8) | (uint32_t)p[1])) << 8) | (uint32_t)p[2];
}

static inline uint32_t ReadBe24Word(const void *p)
{
	return IwnnSwap32(*(const uint32_t *)p) & 0xFFFFFFu;
}

static uint16_t ScaleExtScore(const struct IwnnWordStem *stem, int rawScore)
{
	uint16_t minS = stem->loc.range.minScore;
	uint16_t maxS = stem->yomiInfo;
	int16_t lowClamp = (int16_t)stem->dicScoreLow;
	int16_t scaled = (int16_t)((rawScore * ((int32_t)maxS - (int32_t)minS)) / 100 +
				   (int32_t)minS);

	if (scaled < lowClamp)
		return (uint16_t)lowClamp;
	if (scaled > (int16_t)stem->stemInfo)
		return stem->stemInfo;
	return (uint16_t)scaled;
}

static const uint8_t s_extHighSurrogateFirst[2] = { 0xD8, 0x00 };
static const uint8_t s_extHighSurrogateLast[2] = { 0xDB, 0xFF };

static inline int ExtCharUnitsU16(const uint16_t *p)
{
	const uint8_t *c = (const uint8_t *)p;
	int units = 1;

	if ((c[0] > 0xD8 || (c[0] == 0xD8 && c[1] >= s_extHighSurrogateFirst[1])) &&
	    (c[0] < 0xDB || (c[0] == 0xDB && c[1] <= s_extHighSurrogateLast[1]))) {
		units = (p[1] != 0) ? 2 : units;
	}
	return units;
}

static inline int ExtCharUnitsBytes(const uint8_t *c)
{
	int units = 1;

	if ((c[0] > 0xD8 || (c[0] == 0xD8 && c[1] >= s_extHighSurrogateFirst[1])) &&
	    (c[0] < 0xDB || (c[0] == 0xDB && c[1] <= s_extHighSurrogateLast[1]))) {
		units = (c[1] != 0) ? 2 : units;
	}
	return units;
}

static int IsExtSurrogateChar(const uint16_t *p)
{
	return ExtCharUnitsU16(p);
}

static int IsExtSurrogateUpperBound(const uint16_t *p)
{
	return ExtCharUnitsU16(p);
}

static uint16_t ReadExtHinsiVal(const uint8_t *hinsiTbl, uint32_t tblIdx, uint8_t entryWidth,
				uint32_t baseOffsetBytes)
{
	const uint8_t *p = &hinsiTbl[baseOffsetBytes + (uint32_t)entryWidth * tblIdx];
	uint16_t v = p[0];

	if (entryWidth == 2u)
		v = (uint16_t)((v << 8) | p[1]);
	return v;
}

static inline uint16_t ExtractExtForeHinsi(const struct IwnnDicFileHandle *handle, const uint8_t *rec)
{
	const uint8_t *hdrBytes = (const uint8_t *)handle->sections[0];
	const uint8_t *hinsiTbl = (const uint8_t *)handle->sections[4];
	uint8_t bits = hdrBytes[75];
	uint8_t width = hdrBytes[74];
	uint16_t tblIdx = 0;

	if (bits != 0) {
		uint16_t packed = (uint16_t)(((uint16_t)rec[8] << 8) | rec[9]);
		tblIdx = (uint16_t)((int)packed >> (16 - (int)bits));
	}
	return ReadExtHinsiVal(hinsiTbl, tblIdx, width, 0);
}

static inline uint16_t ExtractExtBackHinsi(const struct IwnnDicFileHandle *handle, const uint8_t *rec)
{
	const uint8_t *hdrBytes = (const uint8_t *)handle->sections[0];
	const uint8_t *hinsiTbl = (const uint8_t *)handle->sections[4];
	uint8_t foreBits = hdrBytes[75];
	uint8_t backBits = hdrBytes[79];
	uint8_t foreWidth = hdrBytes[74];
	uint8_t backWidth = hdrBytes[78];
	int16_t totalHinsi = (int16_t)IwnnReadBe16(&hdrBytes[72]);
	uint16_t tblIdx = 0;

	if (backBits != 0) {
		uint16_t packed = (uint16_t)(((uint16_t)rec[8] << 8) | rec[9]);
		int shift = 16 - (int)foreBits - (int)backBits;
		tblIdx = (uint16_t)(((int)packed >> shift) & (0xFFFF >> (16 - (int)backBits)));
	}
	return ReadExtHinsiVal(hinsiTbl, tblIdx, backWidth, (uint32_t)foreWidth * (uint32_t)totalHinsi);
}

static uint32_t IwnnExtReadSubWordAttrVal(const struct IwnnDicFileHandle *handle, uint32_t entryIdx)
{
	uint32_t result = 0;
	uint32_t val = 0;

	if (handle->dicType == 327680u) {
		const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
		const uint8_t *idxSec = (const uint8_t *)handle->sections[7];
		const uint8_t *attrSec = (const uint8_t *)handle->sections[6];
		uint32_t idxWidth = IwnnSwap32(hdrWords[16]);
		uint32_t attrCount = IwnnSwap32(hdrWords[26]);
		uint32_t attrWidth = IwnnSwap32(hdrWords[27]);

		if (idxSec != NULL && idxWidth != 0 && attrSec != NULL &&
		    attrWidth != 0 && attrCount != 0) {
			const uint8_t *p = &idxSec[(entryIdx - 1u) * idxWidth];
			uint32_t rawAttrIdx = *p++;
			uint32_t rem;

			if (idxWidth > 1u) {
				rem = idxWidth - 1u;
				do {
					rawAttrIdx = (rawAttrIdx << 8) | *p++;
				} while (--rem != 0);
			}
			if (rawAttrIdx != 0) {
				const uint8_t *src = &attrSec[rawAttrIdx * attrWidth - attrWidth];
				uint8_t *dst = (uint8_t *)(void *)&val;
				while (attrWidth != 0) {
					*dst++ = *src++;
					--attrWidth;
				}
				result = val;
			}
		}
	}
	return result;
}

static int IwnnExtEvalCandScore(struct IwnnClassState *state, uint32_t entryIdx,
				int16_t baseScore, struct IwnnWordStem *stem,
				uint8_t *outRelationHit, uint16_t dicIdx)
{
	const struct IwnnDicFileHandle *handle = (const struct IwnnDicFileHandle *)stem->dicData;
	const uint8_t *addHdr = (const uint8_t *)stem->dicHandle;
	int score = (int)baseScore;
	uint32_t attrWord;

	if (addHdr != NULL) {
		const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
		const uint8_t *freqBytes = addHdr + IwnnSwap32(hdrWords[4]) + 60u;
		if (freqBytes != NULL) {
			score = (int)baseScore + (int)(freqBytes[entryIdx - 1u] & 0x3Fu);
			if (score > 100)
				score = 100;
		}
	}

	if (outRelationHit != NULL) {
		const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];
		*outRelationHit = 0;
		if (state->arena.conv.learn.ringCount != 0 &&
		    (state->searchOpt.opt.mode & 0x200u) != 0) {
			uint32_t lo = state->arena.conv.learn.activeSlots[dicIdx].stemHash;
			uint32_t hi = state->arena.conv.learn.activeSlots[dicIdx].yomiHash;

			if (lo != 0 && hi != 0 && (candFreqTbl[2u * entryIdx - 2u] & 0x80u) != 0) {
				const uint8_t *relSec = (const uint8_t *)handle->sections[8];
				int16_t relScore = -10000;
				while (lo <= hi) {
					uint32_t mid = (lo + hi) >> 1;
					const uint8_t *relRec = &relSec[4u * mid - 4u];
					uint32_t relEntry = ReadBe24Word(relRec);
					if (relEntry == entryIdx) {
						relScore = (int16_t)(relRec[0] & 0x3Fu);
						break;
					}
					if (relEntry <= entryIdx)
						lo = mid + 1u;
					else
						hi = mid - 1u;
				}
				if (relScore != -10000) {
					*outRelationHit = 1;
					score += (int)relScore;
				}
			}
		}
	}

	attrWord = IwnnExtReadSubWordAttrVal(handle, entryIdx);
	if (attrWord != 0) {
		int norm = IwnnLearnNormalizeScore(state, (int)attrWord);
		uint16_t hi = stem->yomiInfo;
		uint16_t lo = stem->loc.range.minScore;
		if (hi > lo)
			norm = (100 * norm) / (int32_t)(hi - lo);
		score += norm;
	}
	return score;
}

static int IwnnExtFindRelationMatches(struct IwnnClassState *state,
					const struct IwnnSearchKey *key,
					struct IwnnWordStem *stem, uint16_t dicIdx)
{
	struct IwnnDicFileHandle *handle;
	const uint32_t *hdrWords;
	const uint8_t *relIdxSec;
	const uint16_t *targetYomi;
	const uint16_t *targetCand;
	uint32_t candTblOff;
	uint32_t strTblOff;
	uint32_t relCount;
	uint32_t lo;
	uint32_t hi;
	uint32_t matchedIdx;

	if (key->operation == 1u) {
		struct IwnnLearnEntry *hist;
		if (state->arena.conv.learn.ringCount == 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		hist = IwnnLearnGetHistory(state, 0);
		handle = (struct IwnnDicFileHandle *)stem->dicData;
		hdrWords = (const uint32_t *)handle->sections[0];
		relIdxSec = (const uint8_t *)handle->sections[2];
		targetYomi = hist->yomi;
		targetCand = hist->stem;
	} else if (key->operation == 2u) {
		if (key->reading == NULL || key->kanji == NULL || key->readingLen == 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		handle = (struct IwnnDicFileHandle *)stem->dicData;
		hdrWords = (const uint32_t *)handle->sections[0];
		relIdxSec = (const uint8_t *)handle->sections[2];
		targetYomi = key->reading;
		targetCand = key->kanji;
	} else {
		stem->stemOpFlags = 4;
		return 0;
	}

	candTblOff = IwnnSwap32(hdrWords[8]);
	strTblOff = IwnnSwap32(hdrWords[9]);
	relCount = IwnnSwap32(hdrWords[23]);
	matchedIdx = 0;
	if (relCount == 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	lo = 1u;
	hi = relCount;
	do {
		uint32_t mid = lo + ((hi - lo) >> 1);
		const uint8_t *relIdxRec = &relIdxSec[6u * (mid - 1u)];
		uint32_t recIdx = ReadBe24(relIdxRec);
		uint8_t *recBytes;
		uint8_t *strPtr;
		uint16_t yomiBuf[41];
		uint16_t candBuf[41];
		const uint16_t *cmpCand;
		int yomiChars;
		int candChars;
		int cmp;

		if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 5u,
					  candTblOff + 10u * recIdx - 10u,
					  10u, (void **)&recBytes, 0) < 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		yomiChars = (int)((recBytes[0] >> 1) & 0x3Fu);
		if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 9u,
					  strTblOff + ReadBe24Word(recBytes),
					  recBytes[0] & 0x7Eu, (void **)&strPtr, 1) < 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		{
			uint8_t *dstY = (uint8_t *)yomiBuf;
			int rem = yomiChars;
			while (rem > 0) {
				dstY[0] = strPtr[0];
				dstY[1] = strPtr[1];
				strPtr += 2;
				dstY += 2;
				--rem;
			}
			*(uint16_t *)(void *)dstY = 0;
		}

		candChars = (int)((recBytes[4] >> 1) & 0x3Fu);
		if (candChars != 0) {
			uint8_t *candPtr;
			if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 9u,
						  strTblOff + ReadBe24Word(&recBytes[4]),
						  recBytes[4] & 0x7Eu, (void **)&candPtr, 2) < 0) {
				stem->stemOpFlags = 4;
				return 0;
			}
			{
				uint8_t *dstC = (uint8_t *)candBuf;
				int rem = candChars;
				while (rem > 0) {
					dstC[0] = candPtr[0];
					dstC[1] = candPtr[1];
					candPtr += 2;
					dstC += 2;
					--rem;
				}
				*(uint16_t *)(void *)dstC = 0;
			}
			cmpCand = candBuf;
		} else if ((recBytes[4] & 0x80u) != 0) {
			IwnnHiraganaToKatakana(yomiBuf, candBuf, (uint16_t)yomiChars);
			cmpCand = candBuf;
		} else {
			cmpCand = yomiBuf;
		}

		cmp = IwnnStrCmp(targetYomi, yomiBuf);
		if (cmp != 0) {
			if (cmp >= 0)
				lo = mid + 1u;
			else
				hi = mid - 1u;
		} else {
			cmp = IwnnStrCmp(targetCand, cmpCand);
			if (cmp != 0) {
				if (cmp >= 0)
					lo = mid + 1u;
				else
					hi = mid - 1u;
			} else {
				matchedIdx = mid;
				hi = mid - 1u;
			}
		}
	} while (lo <= hi);

	if (matchedIdx == 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	{
		const uint8_t *hitRec = &relIdxSec[6u * matchedIdx - 6u];
		uint32_t relStart = ReadBe24(&hitRec[3]);
		uint32_t relCur = relStart;
		uint32_t relEnd = relStart;
		uint32_t bestPos = relStart;
		uint32_t bestEntry = matchedIdx;
		int bestScore = -10000;
		const uint8_t *relSec = (const uint8_t *)((struct IwnnDicFileHandle *)stem->dicData)->sections[8];
		const uint8_t *rp = &relSec[4u * relStart - 4u];
		uint32_t candEntry = ReadBe24Word(rp);

		if (candEntry == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		do {
			relEnd = relCur;
			if ((rp[0] & 0x40u) != 0) {
				int sc = IwnnExtEvalCandScore(state, candEntry, (int16_t)(rp[0] & 0x3Fu),
							      stem, NULL, dicIdx);
				if (sc > bestScore) {
					bestScore = sc;
					bestPos = relCur;
					bestEntry = candEntry;
				}
			}
			rp += 4;
			++relCur;
			candEntry = ReadBe24Word(rp);
		} while (candEntry != 0);

		if (bestScore == -10000) {
			stem->stemOpFlags = 3;
			return 0;
		}

		stem->entryOffset = bestPos;
		stem->wordId = IwnnExtReadSubWordAttrVal(
			(const struct IwnnDicFileHandle *)stem->dicData, bestEntry);
		stem->matchPos = relStart;
		stem->subOffset = relEnd;
		stem->loc.range.score = ScaleExtScore(stem, bestScore);
		return 1;
	}
}

typedef struct IwnnExtYomiIndexBlock {
	uint8_t prefix[4];
	uint32_t offsets[257];
} IwnnExtYomiIndexBlock;

static int IwnnExtLookupYomiBlock(const struct IwnnDicFileHandle *handle, const uint16_t *yomi,
				  int16_t charCount, uint32_t *outStart, uint32_t *outEnd)
{
	int16_t targetBytes = (int16_t)(2 * charCount);
	const IwnnExtYomiIndexBlock *blkBase = (const IwnnExtYomiIndexBlock *)handle->sections[1];
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	int blkCount = (int)IwnnSwap32(hdrWords[22]);
	int blkIdx = 1;
	const IwnnExtYomiIndexBlock *curBlk = blkBase;
	const uint8_t *yomiBytes = (const uint8_t *)yomi;
	const uint8_t *probeStr = NULL;
	int16_t matchedBytes = 0;
	int cmp = -1;
	const uint32_t *loPtr;
	const uint32_t *hiPtr;
	uint32_t startOff;
	uint32_t endOff;

	while (blkIdx <= blkCount) {
		const uint8_t *hdrStr = curBlk->prefix;
		uint8_t hc = *hdrStr;

		probeStr = yomiBytes;
		cmp = -1;
		matchedBytes = 0;
		while (hc != 0 && matchedBytes < targetBytes) {
			uint8_t pc = *probeStr;
			if (hc < pc) {
				cmp = -1;
				break;
			}
			if (hc > pc) {
				cmp = 1;
				break;
			}
			++hdrStr;
			hc = *hdrStr;
			++probeStr;
			matchedBytes = (int16_t)(matchedBytes + 1);
			cmp = 0;
			if (hc == 0)
				break;
			if (matchedBytes >= targetBytes) {
				cmp = 1;
				break;
			}
		}
		if (cmp == -1 || cmp == 0)
			break;
		++blkIdx;
		++curBlk;
	}

	if (cmp == -1) {
		curBlk = &blkBase[blkCount - 1];
		if (IwnnSwap32(*(const uint32_t *)(const void *)curBlk->prefix) != 0)
			return -1;
		matchedBytes = (int16_t)(matchedBytes + 1);
		++probeStr;
	} else if (cmp == 1) {
		return -1;
	}

	loPtr = &curBlk->offsets[0];
	hiPtr = &curBlk->offsets[256];
	if (matchedBytes < targetBytes) {
		int16_t byteVal = (int16_t)*probeStr;
		matchedBytes = (int16_t)(matchedBytes + 1);
		loPtr = &curBlk->offsets[(uint8_t)byteVal];
		hiPtr = &curBlk->offsets[(uint16_t)(byteVal + 1)];
	}
	startOff = IwnnSwap32(*loPtr);
	endOff = IwnnSwap32(*hiPtr);
	if (endOff > startOff) {
		--endOff;
	} else if (startOff == endOff) {
		return -1;
	}
	*outStart = startOff;
	*outEnd = endOff;
	return matchedBytes;
}

static int IwnnExtCompareWordBytes(const uint8_t *keyStr, const uint8_t *recStr, int unitCount)
{
	int i;

	for (i = 0; i < unitCount; ++i) {
		uint16_t k = keyStr[0];
		uint16_t r = recStr[0];
		int diff;

		if (k == r) {
			k = keyStr[1];
			r = recStr[1];
		}
		diff = (int16_t)(k - r);
		if (diff != 0)
			return diff;
		keyStr += 2;
		recStr += 2;
	}
	return 0;
}

static int IwnnExtBinarySearchRange(struct IwnnDicFileHandle *handle, const uint8_t *addHdr,
				    uint8_t op, uint32_t startIdx, uint32_t endIdx,
				    const uint16_t *yomi, int16_t yomiCharLen,
				    uint16_t matchStartOff, int16_t filterMode,
				    uint32_t *outStart, uint32_t *outEnd, int *outMatchCount)
{
	const uint32_t *hdrWords;
	uint32_t candTblOff;
	uint32_t strTblOff;
	uint32_t lo = startIdx;
	uint32_t hi = endIdx;
	uint16_t prefixSkip;
	const uint8_t *yomiBytes = (const uint8_t *)yomi;

	if (startIdx == 0 || endIdx == 0 || endIdx < startIdx) {
		*outStart = 0;
		*outEnd = 0;
		return -1;
	}

	hdrWords = (const uint32_t *)handle->sections[0];
	candTblOff = IwnnSwap32(hdrWords[8]);
	strTblOff = IwnnSwap32(hdrWords[9]);
	*outMatchCount = 0;
	prefixSkip = matchStartOff;

	if (op == 1u) {
		const uint16_t *curYomi = yomi;
		uint16_t remMatched = 0;
		uint16_t matchedChars = 0;

		if (yomiCharLen > 0) {
			while (1) {
				int stepChars = IsExtSurrogateUpperBound(curYomi);
				uint32_t scanLo = lo;
				uint32_t scanHi = hi;
				int foundLo = 0;
				int foundHi = 0;
				uint32_t newHi = hi;
				uint32_t newLo = lo;

				while (scanLo <= scanHi) {
					uint32_t mid = scanLo + ((scanHi - scanLo) >> 1);
					uint8_t *rec = NULL;
					void *strPtr = NULL;

					if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * mid - 10u,
								  10u, (void **)&rec, 0) < 0)
						return -1;
					if ((int16_t)((rec[0] >> 1) & 0x3Fu) <= (int16_t)prefixSkip) {
						scanLo = mid + 1u;
					} else {
						int cmp;
						if (IwnnExtDicGetCachePtr(
							    handle, 9u,
							    strTblOff + ReadBe24Word(rec) +
								    (uint32_t)(2 * (int16_t)prefixSkip),
							    (uint32_t)(2 * stepChars), &strPtr, 1) < 0)
							return -1;
						cmp = IwnnExtCompareWordBytes((const uint8_t *)curYomi,
									      (const uint8_t *)strPtr,
									      stepChars);
						if (cmp < 0) {
							scanHi = mid - 1u;
						} else if (cmp > 0) {
							scanLo = mid + 1u;
						} else {
							newLo = mid;
							foundLo = 1;
							scanHi = mid - 1u;
						}
					}
				}
				if (!foundLo)
					return -1;

				scanLo = newLo;
				scanHi = hi;
				while (scanLo <= scanHi) {
					uint32_t mid = scanLo + ((scanHi - scanLo) >> 1);
					uint8_t *rec = NULL;
					void *strPtr = NULL;

					if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * mid - 10u,
								  10u, (void **)&rec, 0) < 0)
						return -1;
					if ((int16_t)((rec[0] >> 1) & 0x3Fu) <= (int16_t)prefixSkip) {
						scanHi = mid - 1u;
					} else {
						int cmp;
						if (IwnnExtDicGetCachePtr(
							    handle, 9u,
							    strTblOff + ReadBe24Word(rec) +
								    (uint32_t)(2 * (int16_t)prefixSkip),
							    (uint32_t)(2 * stepChars), &strPtr, 1) < 0)
							return -1;
						cmp = IwnnExtCompareWordBytes((const uint8_t *)curYomi,
									      (const uint8_t *)strPtr,
									      stepChars);
						if (cmp < 0) {
							scanHi = mid - 1u;
						} else if (cmp > 0) {
							scanLo = mid + 1u;
						} else {
							newHi = mid;
							scanLo = mid + 1u;
							foundHi = 1;
						}
					}
				}
				if (!foundHi)
					return -1;

				*outMatchCount += 1;
				lo = newLo;
				hi = newHi;
				matchedChars = (uint16_t)(remMatched + (uint16_t)stepChars);
				prefixSkip = (uint16_t)(prefixSkip + (uint16_t)stepChars);
				curYomi += stepChars;
				remMatched = matchedChars;
				if (matchedChars >= (uint16_t)yomiCharLen) {
					prefixSkip = (uint16_t)yomiCharLen;
					break;
				}
			}
		} else {
			prefixSkip = 0;
		}
	} else {
		uint32_t cmpBytes = (uint32_t)(2 * ((uint16_t)yomiCharLen & 0x7FFFu));
		uint32_t exactFirst = 0;
		uint32_t exactBoundLo = 0;
		uint32_t exactBoundHi = endIdx;
		int seenPrefixMatch = 0;

		while (lo <= hi) {
			uint32_t mid = lo + ((hi - lo) >> 1);
			uint8_t *rec = NULL;
			uint8_t *strPtr = NULL;
			uint8_t rawHead;
			uint16_t recChars;
			uint32_t recBytes;
			int16_t diff;

			if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * mid - 10u,
						  10u, (void **)&rec, 0) < 0)
				return -1;
			rawHead = rec[0];
			recChars = (uint16_t)((rawHead >> 1) & 0x3Fu);
			recBytes = (uint32_t)(rawHead & 0x7Eu);
			if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24Word(rec),
						  recBytes, (void **)&strPtr, 1) < 0)
				return -1;

			{
				uint16_t ka = yomiBytes[0];
				uint16_t kb = strPtr[0];
				if (ka == kb) {
					ka = yomiBytes[1];
					kb = strPtr[1];
				}
				diff = (int16_t)(ka - kb);
			}
			if (diff == 0) {
				if (recChars < (uint16_t)yomiCharLen) {
					diff = (int16_t)sce_paf_memcmp(yomiBytes, strPtr, recBytes);
					if (diff == 0) {
						lo = mid + 1u;
						continue;
					}
				} else {
					diff = (int16_t)sce_paf_memcmp(yomiBytes, strPtr, cmpBytes);
					if (diff == 0) {
						if (recChars == (uint16_t)yomiCharLen) {
							exactFirst = mid;
							if (mid > exactBoundLo) {
								exactBoundLo = mid;
								exactBoundHi = hi;
							}
						}
						seenPrefixMatch = 1;
						hi = mid - 1u;
						continue;
					}
				}
			}
			if (diff < 0)
				hi = mid - 1u;
			else
				lo = mid + 1u;
		}

		if (exactBoundLo == 0) {
			if (seenPrefixMatch)
				return -2;
			if (lo <= endIdx) {
				uint8_t *rec = NULL;
				void *strPtr = NULL;
				if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * lo - 10u,
							  10u, (void **)&rec, 0) >= 0 &&
				    ((rec[0] >> 1) & 0x3Fu) >= (uint16_t)yomiCharLen &&
				    IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24Word(rec),
							  (uint32_t)(2 * (uint16_t)yomiCharLen),
							  &strPtr, 1) >= 0 &&
				    sce_paf_memcmp(yomiBytes, strPtr, cmpBytes) == 0) {
					return -2;
				}
			}
			return -1;
		}

		lo = exactFirst;
		hi = 0;
		{
			uint32_t scanLo = exactBoundLo;
			uint32_t scanHi = exactBoundHi;
			while (scanLo <= scanHi) {
				uint32_t mid = scanLo + ((scanHi - scanLo) >> 1);
				uint8_t *rec = NULL;
				uint8_t *strPtr = NULL;
				uint8_t rawHead;
				uint16_t recChars;
				uint32_t recBytes;
				int16_t diff;

				if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * mid - 10u,
							  10u, (void **)&rec, 0) < 0)
					return -1;
				rawHead = rec[0];
				recChars = (uint16_t)((rawHead >> 1) & 0x3Fu);
				recBytes = (uint32_t)(rawHead & 0x7Eu);
				if (IwnnExtDicGetCachePtr(
					    handle, 9u,
					    strTblOff + ReadBe24Word(rec) + (int16_t)matchStartOff,
					    recBytes, (void **)&strPtr, 1) < 0)
					return -1;

				{
					uint16_t ka = yomiBytes[0];
					uint16_t kb = strPtr[0];
					if (ka == kb) {
						ka = yomiBytes[1];
						kb = strPtr[1];
					}
					diff = (int16_t)(ka - kb);
				}
				if (diff == 0) {
					if (recChars < (uint16_t)yomiCharLen) {
						diff = (int16_t)sce_paf_memcmp(yomiBytes, strPtr, recBytes);
						if (diff == 0) {
							scanLo = mid + 1u;
							continue;
						}
					} else {
						diff = (int16_t)sce_paf_memcmp(yomiBytes, strPtr, cmpBytes);
						if (diff == 0) {
							if (recChars == (uint16_t)yomiCharLen) {
								scanLo = mid + 1u;
								hi = mid;
							} else {
								scanHi = mid - 1u;
							}
							continue;
						}
					}
				}
				if (diff >= 0)
					scanLo = mid + 1u;
				else
					scanHi = mid - 1u;
			}
			if (hi == 0)
				return -1;
			prefixSkip = (uint16_t)yomiCharLen;
		}
	}

	if (filterMode != -1) {
		const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];
		uint32_t idx;
		int anyFiltered = 0;

		if (filterMode == 1) {
			const uint8_t *addFreq = (addHdr != NULL) ? (addHdr + IwnnSwap32(hdrWords[4]) + 60u) : NULL;
			for (idx = lo; idx <= hi; ++idx) {
				if (addFreq != NULL) {
					uint8_t f = addFreq[idx - 1u];
					if ((f & 0x40u) != 0)
						continue;
					if ((f & 0x80u) != 0) {
						anyFiltered = 1;
						break;
					}
				}
				if ((candFreqTbl[2u * idx - 1u] & 0xC0u) != 0) {
					anyFiltered = 1;
					break;
				}
			}
		} else {
			for (idx = lo; idx <= hi; ++idx) {
				if ((candFreqTbl[2u * idx - 2u] & 0x40u) != 0) {
					anyFiltered = 1;
					break;
				}
			}
		}
		if (!anyFiltered)
			return -1;
	}

	*outStart = lo;
	*outEnd = hi;
	return (int)(int16_t)prefixSkip;
}

static inline int ExtCheckModeFreqMask(const uint8_t *addFreq, const uint8_t *candFreqTbl,
				uint32_t entryIdx, uint8_t keyStatus, int minLen)
{
	if ((keyStatus & 0x80u) != 0) {
		if (addFreq != NULL && ((addFreq + entryIdx)[-1] & 0x40u) != 0)
			return 0;
		if ((addFreq == NULL || ((addFreq + entryIdx)[-1] & 0x80u) == 0) &&
		    ((candFreqTbl + 2u * entryIdx)[-1] & 0xC0u) == 0)
			return 0;
		return 1;
	} else {
		if (addFreq != NULL && ((addFreq + entryIdx)[-1] & 0x40u) != 0)
			return 0;
		if ((addFreq == NULL || ((addFreq + entryIdx)[-1] & 0x80u) == 0) &&
		    (minLen != 1 || ((candFreqTbl + 2u * entryIdx)[-1] & 0xC0u) != 0x40u) &&
		    (minLen != 2 || ((candFreqTbl + 2u * entryIdx)[-1] & 0xC0u) == 0xC0u ||
		     ((candFreqTbl + 2u * entryIdx)[-1] & 0xC0u) == 0) &&
		    (minLen < 3 || ((candFreqTbl + 2u * entryIdx)[-1] & 0xC0u) == 0))
			return 0;
		return 1;
	}
}

static int IwnnExtSearchFirstWord(struct IwnnClassState *state,
				  const struct IwnnSearchKey *key,
				  struct IwnnWordStem *stem, uint16_t dicIdx)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	const uint8_t *addHdr;
	const uint8_t *addFreq;
	const uint8_t *candFreqTbl;
	int16_t yomiLen = (int16_t)key->readingLen;
	uint32_t startIdx = 1u;
	uint32_t endIdx;
	int filterCnt = 0;
	uint32_t bestIdx;
	int bestScore;
	int found = 0;

	if (yomiLen <= 0) {
		startIdx = 1u;
		endIdx = IwnnSwap32(hdrWords[20]);
		filterCnt = 3;
	} else {
		uint32_t blkLo = 0;
		uint32_t blkHi = 0;
		int srchErr;

		if (IwnnExtLookupYomiBlock(handle, key->reading, yomiLen, &blkLo, &blkHi) < 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (key->operation == 1u && state->arena.conv.learn.ringCount != 0 &&
		    (state->searchOpt.opt.mode & 0x200u) != 0) {
			if (IwnnExtFindRelationMatches(state, key, stem, dicIdx) <= 0) {
				state->arena.conv.learn.activeSlots[dicIdx].stemHash = 0;
				state->arena.conv.learn.activeSlots[dicIdx].yomiHash = 0;
			} else {
				state->arena.conv.learn.activeSlots[dicIdx].stemHash = stem->matchPos;
				state->arena.conv.learn.activeSlots[dicIdx].yomiHash = stem->subOffset;
			}
			stem->stemOpFlags = 1;
		} else {
			state->arena.conv.learn.activeSlots[dicIdx].stemHash = 0;
			state->arena.conv.learn.activeSlots[dicIdx].yomiHash = 0;
		}

		srchErr = IwnnExtBinarySearchRange(
			(struct IwnnDicFileHandle *)stem->dicData,
			(const uint8_t *)stem->dicHandle,
			key->operation, blkLo, blkHi,
			key->reading, (uint16_t)yomiLen, 0, -1,
			&startIdx, &endIdx, &filterCnt);
		handle = (struct IwnnDicFileHandle *)stem->dicData;
		if (srchErr < 0) {
			if (key->operation != 0)
				stem->stemOpFlags = 4;
			else if (srchErr == -2)
				stem->stemOpFlags = 3;
			else
				stem->stemOpFlags = 4;
			return 0;
		}
	}

	addHdr = (const uint8_t *)stem->dicHandle;
	addFreq = (addHdr != NULL) ? (addHdr + IwnnSwap32(hdrWords[4]) + 60u) : NULL;
	candFreqTbl = (const uint8_t *)handle->sections[10];
	bestIdx = startIdx;
	bestScore = -10000;

	if (key->operation == 0) {
		uint32_t idx;
		for (idx = startIdx; idx <= endIdx; ++idx) {
			uint8_t flags = candFreqTbl[2u * idx - 2u];
			if ((flags & 0x40u) != 0) {
				bestIdx = idx;
				bestScore = (int)(flags & 0x3Fu);
				found = 1;
				break;
			}
		}
	} else if (key->operation == 1u) {
		if (key->mode != 0) {
			uint32_t idx;
			for (idx = startIdx; idx <= endIdx; ++idx) {
				if (ExtCheckModeFreqMask(addFreq, candFreqTbl, idx,
							 key->statusByte, filterCnt)) {
					bestIdx = idx;
					bestScore = (int)(candFreqTbl[2u * idx - 1u] & 0x3Fu);
					found = 1;
					break;
				}
			}
		} else {
			int minLen = (int)state->searchOpt.opt.minLen;
			uint32_t idx;
			if (filterCnt >= minLen)
				minLen = filterCnt;
			for (idx = startIdx; idx <= endIdx; ++idx) {
				if (ExtCheckModeFreqMask(addFreq, candFreqTbl, idx,
							 key->statusByte, minLen)) {
					uint8_t relHit = 0;
					int sc = IwnnExtEvalCandScore(
						state, idx, (int16_t)(candFreqTbl[2u * idx - 1u] & 0x3Fu),
						stem, &relHit, dicIdx);
					if (sc > bestScore) {
						bestScore = sc;
						bestIdx = idx;
						if (relHit == 1u)
							state->activeDicMask[dicIdx] = 1u;
						else
							state->activeDicMask[dicIdx] = 0u;
						found = 1;
					}
				}
			}
		}
	} else {
		stem->stemOpFlags = 4;
		return 0;
	}

	if (!found) {
		if (key->operation != 0)
			stem->stemOpFlags = 4;
		else
			stem->stemOpFlags = 3;
		return 0;
	}

	stem->entryOffset = bestIdx;
	stem->wordId = IwnnExtReadSubWordAttrVal((struct IwnnDicFileHandle *)stem->dicData, bestIdx);
	stem->matchPos = startIdx;
	stem->subOffset = endIdx;
	stem->loc.range.score = ScaleExtScore(stem, bestScore);
	return 1;
}

static int IwnnExtMatchCompound(struct IwnnDicFileHandle *handle, uint32_t entryIdx,
				const uint16_t *candStr, uint16_t prefixChars,
				struct IwnnWordStem *stem)
{
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	uint32_t relCount = IwnnSwap32(hdrWords[23]);
	uint32_t candTblOff = IwnnSwap32(hdrWords[8]);
	uint32_t strTblOff = IwnnSwap32(hdrWords[9]);
	const uint8_t *relIdxSec = (const uint8_t *)handle->sections[2];
	const uint8_t *relSec = (const uint8_t *)handle->sections[8];
	uint16_t remCandLen;
	const uint16_t *curCand = candStr;
	int16_t curPrefixLen = (int16_t)prefixChars;
	uint32_t curEntry = entryIdx;
	int16_t segCount = 1;
	uint32_t step;

	if (relCount == 0)
		return 1;

	remCandLen = (uint16_t)sce_paf_wcslen((const wchar_t *)&candStr[prefixChars]);
	if (remCandLen == 0)
		return 1;

	stem->addHeader = NULL;
	stem->entryData[0] = 0;
	stem->entryData[1] = 0;
	stem->entryData[2] = 0;
	stem->entryData[3] = 0;

	for (step = 0; step < 5u; ++step) {
		uint32_t lo = 1u;
		uint32_t hi = relCount;
		uint32_t relStart = 0;

		while (lo <= hi) {
			uint32_t mid = lo + ((hi - lo) >> 1);
			const uint8_t *relIdxRec = relIdxSec + 6u * mid - 6u;
			uint32_t recEntry = ReadBe24(relIdxRec);

			if (recEntry == curEntry) {
				relStart = ReadBe24(&relIdxRec[3]);
				break;
			}
			{
				uint8_t *rec = NULL;
				void *strPtr = NULL;
				int recChars;
				uint32_t cmpBytes;
				int diff;

				if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * recEntry - 10u,
							  10u, (void **)&rec, 0) < 0)
					return 0;
				recChars = (int)((rec[0] >> 1) & 0x3Fu);
				if (recChars == (int)curPrefixLen && recEntry == curEntry) {
					relStart = ReadBe24(&relIdxRec[3]);
					break;
				}
				if (recChars >= (int)curPrefixLen) {
					if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24Word(rec),
								  (uint16_t)(2 * curPrefixLen), &strPtr, 1) < 0)
						return 0;
					diff = (int16_t)sce_paf_memcmp(strPtr, curCand, (uint16_t)(2 * curPrefixLen));
				} else {
					cmpBytes = (uint32_t)(int16_t)(2 * recChars);
					if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24Word(rec),
								  cmpBytes, &strPtr, 1) < 0)
						return 0;
					diff = (int16_t)sce_paf_memcmp(strPtr, curCand, cmpBytes);
					if (diff == 0) {
						lo = mid + 1u;
						continue;
					}
				}
				if (diff < 0)
					lo = mid + 1u;
				else
					hi = mid - 1u;
			}
		}

		if (relStart == 0) {
			uint32_t scan = lo;
			const uint8_t *scanPtr = relIdxSec + 6u * lo - 6u;
			while (scan < relCount) {
				uint32_t recEntry = ReadBe24(scanPtr);
				uint8_t *rec = NULL;
				if (recEntry == curEntry) {
					relStart = ReadBe24(&scanPtr[3]);
					break;
				}
				if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * recEntry - 10u,
							  10u, (void **)&rec, 0) < 0)
					return 0;
				if ((int)((rec[0] >> 1) & 0x3Fu) != (int)curPrefixLen)
					break;
				++scan;
				scanPtr += 6;
			}
		}

		if (relStart == 0)
			break;

		curCand += curPrefixLen;
		{
			uint32_t relPos = relStart;
			const uint32_t *rp = (const uint32_t *)(const void *)(relSec + 4u * relStart);
			const uint32_t *curRp = rp - 1;
			uint32_t candEntry = IwnnSwap32(*curRp) & 0xFFFFFFu;
			int bestChars = 0;
			int bestSubScore = -10000;
			uint32_t bestNextEntry = 0;
			uint32_t bestRelIdx = 0;

			while (candEntry != 0) {
				const uint8_t *rpBytes = (const uint8_t *)curRp;
				if ((rpBytes[0] & 0x80u) != 0) {
					uint8_t *rec = NULL;
					void *strPtr = NULL;
					int recChars;
					if (IwnnExtDicGetCachePtr(handle, 5u,
								  candTblOff + 10u * candEntry - 10u,
								  10u, (void **)&rec, 0) < 0)
						return 0;
					recChars = (int)((rec[0] >> 1) & 0x3Fu);
					if ((uint32_t)remCandLen >= (uint32_t)recChars) {
						if (IwnnExtDicGetCachePtr(
							    handle, 9u, strTblOff + ReadBe24Word(rec),
							    (uint32_t)(2 * recChars), &strPtr, 1) < 0)
							return 0;
						if (sce_paf_memcmp(curCand, strPtr,
								   (uint32_t)(2 * (recChars & 0x7FFF))) == 0) {
							int sc = (int)(rpBytes[0] & 0x3Fu);
							if (bestChars < recChars ||
							    (bestChars == recChars && bestSubScore < sc)) {
								bestChars = recChars;
								bestSubScore = sc;
								bestNextEntry = candEntry;
								bestRelIdx = relPos;
								if ((uint32_t)remCandLen == (uint32_t)recChars)
									break;
							}
						}
					}
				}
				candEntry = IwnnSwap32(*rp) & 0xFFFFFFu;
				curRp = rp;
				++rp;
				++relPos;
			}

			if (bestNextEntry == 0)
				break;
			{
				uint32_t *relSlots = (uint32_t *)(void *)&stem->addHeader;
				relSlots[segCount - 1] = bestRelIdx;
			}
			++segCount;
			curEntry = bestNextEntry;
			curPrefixLen = (int16_t)bestChars;
			remCandLen = (uint16_t)sce_paf_wcslen((const wchar_t *)&curCand[(int16_t)bestChars]);
			if (remCandLen == 0)
				break;
		}
	}

	if (segCount > 1)
		stem->depth = (uint8_t)(16 * segCount);
	return (int)segCount;
}

static int ExtDecodeWordString(struct IwnnDicFileHandle *handle, const uint8_t *rec,
			       uint32_t strTblOff, uint16_t *dst)
{
	uint8_t candBits = rec[4];
	int candChars = (int)((candBits >> 1) & 0x3Fu);
	uint8_t *dstBytes = (uint8_t *)dst;
	uint8_t *strPtr;

	if (candChars == 0) {
		uint8_t yomiBits = rec[0];
		int yomiChars = (int)((yomiBits >> 1) & 0x3Fu);
		uint32_t yomiBytes = (uint32_t)(yomiBits & 0x7Eu);
		uint32_t strOff = strTblOff + ReadBe24Word(rec);
		uint16_t tmpBuf[42];

		if ((candBits & 0x80u) == 0) {
			int rem = yomiChars;
			if (IwnnExtDicGetCachePtr(handle, 9u, strOff, yomiBytes, (void **)&strPtr, 1) < 0)
				return -1;
			while (rem != 0) {
				dstBytes[0] = strPtr[0];
				dstBytes[1] = strPtr[1];
				strPtr += 2;
				dstBytes += 2;
				--rem;
			}
			*(uint16_t *)(void *)dstBytes = 0;
		} else {
			uint8_t *tmpBytes = (uint8_t *)tmpBuf;
			int rem = yomiChars;
			if (IwnnExtDicGetCachePtr(handle, 9u, strOff, yomiBytes, (void **)&strPtr, 1) < 0)
				return -1;
			while (rem != 0) {
				tmpBytes[0] = strPtr[0];
				tmpBytes[1] = strPtr[1];
				strPtr += 2;
				tmpBytes += 2;
				--rem;
			}
			tmpBuf[yomiChars] = 0;
			IwnnHiraganaToKatakana(tmpBuf, dst, (uint16_t)yomiChars);
			dst[yomiChars] = 0;
		}
		return (int)(int8_t)yomiChars;
	} else {
		int rem = candChars;
		if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24Word(&rec[4]),
					  candBits & 0x7Eu, (void **)&strPtr, 2) < 0)
			return -1;
		while (rem != 0) {
			dstBytes[0] = strPtr[0];
			dstBytes[1] = strPtr[1];
			strPtr += 2;
			dstBytes += 2;
			--rem;
		}
		*(uint16_t *)(void *)dstBytes = 0;
		return (int)(int8_t)candChars;
	}
}

static int IwnnExtSearchRelationBinaryRange(struct IwnnDicFileHandle *handle,
					    const struct IwnnSearchKey *key,
					    const uint16_t *kanji, uint16_t kanjiChars,
					    uint32_t relStart, uint32_t relEnd,
					    uint16_t matchedChars, uint32_t *outLo,
					    uint32_t *outHi)
{
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	uint32_t candTblOff = IwnnSwap32(hdrWords[8]);
	uint32_t strTblOff = IwnnSwap32(hdrWords[9]);
	uint32_t relTblOff = IwnnSwap32(hdrWords[14]);
	uint32_t lo = relStart;
	uint32_t hi = relEnd;
	const uint16_t *curStr = kanji;
	uint16_t remChars = kanjiChars;
	uint16_t curMatched = matchedChars;
	uint16_t decBuf[42];
	uint8_t *relPtr;
	uint8_t *recPtr;
	uint32_t outStart = relStart;
	uint32_t outEnd = relEnd;
	uint16_t retLen = matchedChars;

	if (key->operation == 4u) {
		if ((int)remChars > 0) {
			do {
				int step = IsExtSurrogateUpperBound(curStr);
				uint32_t sLo = lo;
				uint32_t sHi = hi;
				int foundLo = 0;
				int foundHi = 0;
				uint32_t newLo = lo;
				uint32_t newHi = hi;

				while (sLo <= sHi) {
					uint32_t mid = sLo + ((sHi - sLo) >> 1);
					int decLen;

					if (IwnnExtDicGetCachePtr(handle, 3u,
								  relTblOff + 4u * mid - 4u, 4u,
								  (void **)&relPtr, 0) < 0 ||
					    IwnnExtDicGetCachePtr(
						    handle, 5u,
						    candTblOff + 10u * ReadBe24Word(relPtr) - 10u,
						    10u, (void **)&recPtr, 0) < 0)
						return -1;
					decLen = ExtDecodeWordString(handle, recPtr, strTblOff,
								     decBuf);
					if (decLen <= (int16_t)curMatched) {
						if (decLen < 0)
							return -1;
						sLo = mid + 1u;
					} else {
						int cmp = IwnnStrNCmp(
							curStr, &decBuf[(int16_t)curMatched],
							(int16_t)step);
						if (cmp != 0) {
							if (cmp >= 0)
								sLo = mid + 1u;
							else
								sHi = mid - 1u;
						} else {
							newLo = mid;
							foundLo = 1;
							sHi = mid - 1u;
						}
					}
				}
				if (!foundLo)
					return -1;

				sLo = newLo;
				sHi = hi;
				while (sLo <= sHi) {
					uint32_t mid = sLo + ((sHi - sLo) >> 1);
					int decLen;

					if (IwnnExtDicGetCachePtr(handle, 3u,
								  relTblOff + 4u * mid - 4u, 4u,
								  (void **)&relPtr, 0) < 0 ||
					    IwnnExtDicGetCachePtr(
						    handle, 5u,
						    candTblOff + 10u * ReadBe24Word(relPtr) - 10u,
						    10u, (void **)&recPtr, 0) < 0)
						return -1;
					decLen = ExtDecodeWordString(handle, recPtr, strTblOff,
								     decBuf);
					if (decLen <= (int16_t)curMatched) {
						if (decLen < 0)
							return -1;
						sHi = mid - 1u;
					} else {
						int cmp = IwnnStrNCmp(
							curStr, &decBuf[(int16_t)curMatched],
							(int16_t)step);
						if (cmp != 0) {
							if (cmp >= 0)
								sLo = mid + 1u;
							else
								sHi = mid - 1u;
						} else {
							newHi = mid;
							foundHi = 1;
							sLo = mid + 1u;
						}
					}
				}
				if (!foundHi)
					return -1;

				lo = newLo;
				hi = newHi;
				remChars = (uint16_t)(remChars - (uint16_t)step);
				curStr += step;
				curMatched = (uint16_t)(curMatched + (uint16_t)step);
			} while (remChars != 0);
		}
		outStart = lo;
		outEnd = hi;
		retLen = curMatched;
	} else {
		uint32_t boundLo = 0;
		int seenPrefix = 0;
		uint16_t tailLen = (uint16_t)(kanjiChars - 1u);

		retLen = kanjiChars;
		while (lo <= hi) {
			uint32_t mid = lo + ((hi - lo) >> 1);
			int decLen;
			const uint8_t *kBytes = (const uint8_t *)kanji;
			const uint8_t *dBytes = (const uint8_t *)decBuf;
			uint16_t ka;
			uint16_t kb;
			int16_t diff;

			if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * mid - 4u,
						  4u, (void **)&relPtr, 0) < 0 ||
			    IwnnExtDicGetCachePtr(handle, 5u,
						  candTblOff + 10u * ReadBe24Word(relPtr) - 10u,
						  10u, (void **)&recPtr, 0) < 0)
				return -1;
			decLen = ExtDecodeWordString(handle, recPtr, strTblOff, decBuf);
			if (decLen < 0)
				return -1;

			ka = kBytes[0];
			kb = dBytes[0];
			if (ka == kb) {
				ka = kBytes[1];
				kb = dBytes[1];
			}
			diff = (int16_t)(ka - kb);
			if (diff == 0) {
				if ((uint32_t)decLen < (uint32_t)kanjiChars) {
					diff = (int16_t)IwnnStrNCmp(&kanji[1], &decBuf[1],
								    (int16_t)(decLen - 1));
					if (diff == 0) {
						lo = mid + 1u;
						continue;
					}
				} else {
					diff = (int16_t)IwnnStrNCmp(&kanji[1], &decBuf[1],
								    (int16_t)tailLen);
					if (diff == 0) {
						if ((uint32_t)decLen == (uint32_t)kanjiChars) {
							outStart = mid;
							if (mid > boundLo) {
								boundLo = mid;
								outEnd = hi;
							}
						}
						seenPrefix = 1;
						hi = mid - 1u;
						continue;
					}
				}
			}
			if (diff < 0)
				hi = mid - 1u;
			else
				lo = mid + 1u;
		}

		if (boundLo == 0) {
			if (seenPrefix)
				return -2;
			if (lo <= relEnd) {
				if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * lo - 4u,
							  4u, (void **)&relPtr, 0) >= 0 &&
				    IwnnExtDicGetCachePtr(
					    handle, 5u,
					    candTblOff + 10u * ReadBe24Word(relPtr) - 10u,
					    10u, (void **)&recPtr, 0) >= 0 &&
				    ExtDecodeWordString(handle, recPtr, strTblOff, decBuf) >=
					    (int)kanjiChars &&
				    IwnnStrNCmp(kanji, decBuf, (int16_t)kanjiChars) == 0) {
					return -2;
				}
			}
			return -1;
		}

		if (boundLo == outEnd) {
			*outLo = outStart;
			*outHi = outEnd;
			return (int)(int16_t)kanjiChars;
		}

		{
			uint32_t sLo = boundLo;
			uint32_t sHi = outEnd;

			outEnd = 0;
			while (sLo <= sHi) {
				uint32_t mid = sLo + ((sHi - sLo) >> 1);
				int decLen;
				const uint8_t *kBytes = (const uint8_t *)kanji;
				const uint8_t *dBytes = (const uint8_t *)decBuf;
				uint16_t ka;
				uint16_t kb;
				int16_t diff;

				if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * mid - 4u,
							  4u, (void **)&relPtr, 0) < 0 ||
				    IwnnExtDicGetCachePtr(
					    handle, 5u,
					    candTblOff + 10u * ReadBe24Word(relPtr) - 10u,
					    10u, (void **)&recPtr, 0) < 0)
					return -1;
				decLen = ExtDecodeWordString(handle, recPtr, strTblOff, decBuf);
				if (decLen < 0)
					return -1;

				ka = kBytes[0];
				kb = dBytes[0];
				if (ka == kb) {
					ka = kBytes[1];
					kb = dBytes[1];
				}
				diff = (int16_t)(ka - kb);
				if (diff == 0) {
					if ((uint32_t)decLen < (uint32_t)kanjiChars) {
						diff = (int16_t)IwnnStrNCmp(&kanji[1], &decBuf[1],
									    (int16_t)(decLen - 1));
						if (diff == 0) {
							sLo = mid + 1u;
							continue;
						}
					} else {
						diff = (int16_t)IwnnStrNCmp(&kanji[1], &decBuf[1],
									    (int16_t)tailLen);
						if (diff == 0) {
							if ((uint32_t)decLen == (uint32_t)kanjiChars) {
								sLo = mid + 1u;
								outEnd = mid;
							} else {
								sHi = mid - 1u;
							}
							continue;
						}
					}
				}
				if (diff >= 0)
					sLo = mid + 1u;
				else
					sHi = mid - 1u;
			}
			if (outEnd == 0)
				return -1;
		}
	}

	*outLo = outStart;
	*outHi = outEnd;
	return (int)(int16_t)retLen;
}

static int IwnnExtSearchFirstCand(const struct IwnnSearchKey *key,
				  struct IwnnWordStem *stem)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint8_t *addHdr = (const uint8_t *)stem->dicHandle;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	const uint8_t *addFreq = (addHdr != NULL) ? (addHdr + IwnnSwap32(hdrWords[4]) + 60u) : NULL;
	uint8_t op = key->operation;
	uint32_t relTblOff;
	uint32_t startIdx = 0;
	uint32_t endIdx = 0;
	uint32_t bestIdx;
	int bestScore;
	int found = 0;
	uint8_t *relPtr;

	if (op != 3u && op != 4u) {
		stem->stemOpFlags = 4;
		return 0;
	}

	relTblOff = IwnnSwap32(hdrWords[14]);
	int err;

	if ((int16_t)key->readingLen > 0) {
		err = IwnnExtSearchRelationBinaryRange(
			handle, key, key->reading, key->readingLen,
			1u, IwnnSwap32(hdrWords[24]), 0, &startIdx, &endIdx);
		op = key->operation;
		handle = (struct IwnnDicFileHandle *)stem->dicData;
	} else {
		startIdx = 1u;
		endIdx = IwnnSwap32(hdrWords[24]);
		err = (endIdx == 0) ? -1 : 0;
	}
	if (err < 0) {
		if (op == 3u) {
			if (err == -2)
				stem->stemOpFlags = 3;
			else
				stem->stemOpFlags = 4;
		} else {
			stem->stemOpFlags = 4;
		}
		return 0;
	}

	if (key->mode != 0 || op != 4u) {
		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * startIdx - 4u,
					  4u, (void **)&relPtr, 0) >= 0) {
			bestIdx = startIdx;
			bestScore = (int)(relPtr[0] & 0x7Fu);
		} else {
			stem->stemOpFlags = 4;
			return 0;
		}
	} else {
		uint32_t idx = startIdx;
		bestScore = -10000;
		bestIdx = 0;
		if (idx <= endIdx) {
			const uint8_t *af = addFreq + idx - 1;
			do {
				int sc;
				if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
							  relTblOff + 4u * idx - 4u,
							  4u, (void **)&relPtr, 0) < 0) {
					stem->stemOpFlags = 4;
					return 0;
				}
				sc = (int)(relPtr[0] & 0x7Fu);
				if (addFreq != NULL)
					sc += (int)(*af & 0x3Fu);
				if (sc > bestScore) {
					found = 1;
					bestScore = sc;
					bestIdx = idx;
				}
				++idx;
				++af;
			} while (idx <= endIdx);
		}
		if (found == 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
	}

	stem->entryOffset = bestIdx;
	if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
				  relTblOff + 4u * bestIdx - 4u,
				  4u, (void **)&relPtr, 0) < 0) {
		stem->stemOpFlags = 4;
		return 0;
	}
	stem->wordId = IwnnExtReadSubWordAttrVal((struct IwnnDicFileHandle *)stem->dicData,
						 ReadBe24Word(relPtr));
	stem->matchPos = startIdx;
	stem->subOffset = endIdx;
	stem->loc.range.score = ScaleExtScore(stem, bestScore);
	return 1;
}

static int IwnnExtSearchNextCand(const struct IwnnSearchKey *key, struct IwnnWordStem *stem)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint8_t *hdrBytes = (const uint8_t *)handle->sections[0];
	const uint32_t *hdrWords = (const uint32_t *)hdrBytes;
	const uint8_t *hinsiTbl = (const uint8_t *)handle->sections[4];
	uint32_t candTblOff = IwnnSwap32(hdrWords[8]);
	uint32_t relTblOff = IwnnSwap32(hdrWords[14]);
	uint32_t curIdx = stem->entryOffset;
	uint32_t firstRelOff = relTblOff + 4u * curIdx - 4u;
	uint8_t *relPtr = NULL;
	uint8_t *recPtr = NULL;
	uint8_t phase;
	uint32_t recIdx;
	uint8_t headerFlag;

	if (IwnnExtDicGetCachePtr(handle, 3u, firstRelOff, 4u, (void **)&relPtr, 0) < 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	recIdx = ReadBe24Word(relPtr);
	if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 5u, candTblOff,
				  1u, (void **)&recPtr, 0) < 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	headerFlag = recPtr[0];
	if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 5u,
				  candTblOff + 10u * recIdx - 10u, 10u, (void **)&recPtr, 0) < 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	curIdx = stem->entryOffset;
	phase = stem->stemOpFlags & 0x0Fu;
	if (key->operation == 3u) {
		uint8_t foreWidth = hdrBytes[74];
		uint8_t backWidth = hdrBytes[78];
		if (phase != 1u) {
			if (curIdx == stem->subOffset) {
				stem->stemOpFlags = 3;
				return 0;
			}
			if (key->mode == 0) {
				++curIdx;
				if (curIdx > stem->subOffset) {
					stem->stemOpFlags = 3;
					return 0;
				}
				if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
							  relTblOff + 4u * curIdx - 4u,
							  4u, (void **)&relPtr, 0) < 0) {
					stem->stemOpFlags = 3;
					return 0;
				}
				if (IwnnExtDicGetCachePtr(
					    (struct IwnnDicFileHandle *)stem->dicData, 5u,
					    candTblOff + 10u * ReadBe24Word(relPtr) - 10u,
					    10u, (void **)&recPtr, 0) < 0) {
					stem->stemOpFlags = 3;
					return 0;
				}
			}
		}

		while (curIdx <= stem->subOffset) {
			uint16_t foreH = 0;
			uint16_t backH = 0;
			if (key->hinsiFore != NULL) {
				const uint8_t *p = hinsiTbl;
				if (hdrBytes[75] != 0) {
					uint16_t packed = (uint16_t)(((uint16_t)recPtr[8] << 8) | recPtr[9]);
					uint16_t idx = (uint16_t)(packed >> (16 - hdrBytes[75]));
					p = &hinsiTbl[(uint32_t)foreWidth * idx];
				}
				foreH = (foreWidth == 2u) ? (uint16_t)(((uint16_t)p[0] << 8) | p[1]) : p[0];
			}
			if (key->hinsiBack != NULL) {
				int16_t totalFore = (int16_t)IwnnReadBe16(&hdrBytes[72]);
				uint32_t off = (uint32_t)foreWidth * (uint32_t)totalFore;
				const uint8_t *p;
				if (hdrBytes[79] != 0) {
					uint16_t packed = (uint16_t)(((uint16_t)recPtr[8] << 8) | recPtr[9]);
					int shift = 16 - (int)hdrBytes[79] - (int)hdrBytes[75];
					uint16_t idx = (uint16_t)((packed >> shift) & (0xFFFF >> (16 - (int)hdrBytes[79])));
					off = (uint32_t)backWidth * idx + (uint32_t)foreWidth * (uint32_t)totalFore;
				}
				p = &hinsiTbl[off];
				backH = (backWidth == 2u) ? (uint16_t)(((uint16_t)p[0] << 8) | p[1]) : p[0];
			}
			if (IwnnCheckHinsiFilter(key, foreH, backH) != 0) {
				stem->stemOpFlags = 2;
				stem->entryOffset = curIdx;
				if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
							  relTblOff + 4u * curIdx - 4u,
							  4u, (void **)&relPtr, 0) < 0) {
					stem->stemOpFlags = 3;
					return 0;
				}
				stem->wordId = IwnnExtReadSubWordAttrVal(
					(struct IwnnDicFileHandle *)stem->dicData, ReadBe24Word(relPtr));
				stem->depth = 16;
				stem->loc.range.score = ScaleExtScore(stem, (int)(relPtr[0] & 0x7Fu));
				return 1;
			}
			if ((headerFlag & 0x80u) != 0) {
				stem->stemOpFlags = 3;
				return 0;
			}
			++curIdx;
			if (curIdx > stem->subOffset) {
				stem->stemOpFlags = 3;
				return 0;
			}
			if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
						  relTblOff + 4u * curIdx - 4u,
						  4u, (void **)&relPtr, 0) < 0) {
				stem->stemOpFlags = 3;
				return 0;
			}
			if (IwnnExtDicGetCachePtr(
				    (struct IwnnDicFileHandle *)stem->dicData, 5u,
				    candTblOff + 10u * ReadBe24Word(relPtr) - 10u,
				    10u, (void **)&recPtr, 0) < 0) {
				stem->stemOpFlags = 3;
				return 0;
			}
		}
		stem->stemOpFlags = 3;
		return 0;
	}

	if (phase == 1u) {
		stem->stemOpFlags = 2;
		stem->depth = 16;
		return 1;
	}

	if (key->mode != 0) {
		if (curIdx == stem->subOffset) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->stemOpFlags = 2;
		stem->entryOffset = curIdx + 1u;
		if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
					  relTblOff + 4u * curIdx,
					  4u, (void **)&relPtr, 0) < 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->wordId = IwnnExtReadSubWordAttrVal(
			(struct IwnnDicFileHandle *)stem->dicData, ReadBe24Word(relPtr));
		stem->depth = 16;
		stem->loc.range.score = ScaleExtScore(stem, (int)(relPtr[0] & 0x7Fu));
		return 1;
	}

	{
		int curScore;
		uint32_t scan;
		int bestScore = -10000;
		uint32_t bestIdx = 0;

		if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
					  firstRelOff, 4u, (void **)&relPtr, 0) < 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		curScore = (int8_t)(relPtr[0] & 0x7Fu);
		{
			uint32_t relOff = relTblOff + 4u * stem->matchPos;
			for (scan = stem->matchPos; scan <= stem->subOffset; ++scan, relOff += 4u) {
				int sc;
				if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
							  relOff - 4u,
							  4u, (void **)&relPtr, 0) < 0) {
					stem->stemOpFlags = 3;
					return 0;
				}
				sc = (int8_t)(relPtr[0] & 0x7Fu);
				if (scan > curIdx && sc == curScore) {
					stem->entryOffset = scan;
					stem->stemOpFlags = 2;
					stem->depth = 16;
					if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
								  relTblOff + 4u * scan - 4u,
								  4u, (void **)&relPtr, 0) < 0) {
						stem->stemOpFlags = 3;
						return 0;
					}
					stem->wordId = IwnnExtReadSubWordAttrVal(
						(struct IwnnDicFileHandle *)stem->dicData, ReadBe24Word(relPtr));
					return 1;
				}
				if (sc < curScore && sc > bestScore) {
					bestScore = sc;
					bestIdx = scan;
				}
			}
		}

		if (bestIdx == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->stemOpFlags = 2;
		stem->entryOffset = bestIdx;
		if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
					  relTblOff + 4u * bestIdx - 4u,
					  4u, (void **)&relPtr, 0) < 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->wordId = IwnnExtReadSubWordAttrVal(
			(struct IwnnDicFileHandle *)stem->dicData, ReadBe24Word(relPtr));
		stem->depth = 16;
		stem->loc.range.score = ScaleExtScore(stem, bestScore);
		return 1;
	}
}

static int ExtCheckWordLenFits(struct IwnnDicFileHandle *handle, uint32_t entryIdx, uint8_t minCharLen)
{
	const uint32_t *hdrWords;
	uint32_t candTblOff;
	uint8_t *rec;
	uint8_t *strPtr;
	int recChars;
	uint8_t charCount;
	uint8_t unitCount;

	if (minCharLen == 0)
		return 1;
	hdrWords = (const uint32_t *)handle->sections[0];
	candTblOff = IwnnSwap32(hdrWords[8]);
	if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * entryIdx - 10u,
				  4u, (void **)&rec, 0) < 0)
		return 0;
	recChars = (int)((rec[0] >> 1) & 0x3Fu);
	if ((int)minCharLen > recChars)
		return 0;
	if ((int)(2u * minCharLen) > recChars) {
		const uint32_t *hdrAfter = (const uint32_t *)handle->sections[0];
		uint32_t strTblOff = IwnnSwap32(hdrAfter[9]);
		if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24Word(rec),
					  rec[0] & 0x7Eu, (void **)&strPtr, 1) < 0)
			return 0;
		if (recChars <= 0)
			return 0;
		charCount = 0;
		unitCount = 0;
		do {
			uint8_t step;
			charCount = (uint8_t)(charCount + 1u);
			if ((int)charCount >= (int)minCharLen)
				return 1;
			step = (uint8_t)ExtCharUnitsBytes(strPtr);
			strPtr += 2u * step;
			unitCount = (uint8_t)(unitCount + step);
		} while ((int)unitCount < recChars);
		return 0;
	}
	return 1;
}

static int IwnnExtSearchNextNoCache(struct IwnnClassState *state,
				    const struct IwnnSearchKey *key,
				    struct IwnnWordStem *stem, uint16_t dicIdx)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	const uint8_t *addHdr = (const uint8_t *)stem->dicHandle;
	const uint8_t *addFreq = (addHdr != NULL) ? (addHdr + IwnnSwap32(hdrWords[4]) + 60u) : NULL;
	const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];
	uint32_t curEntry = stem->entryOffset;
	uint32_t endIdx = stem->subOffset;
	uint32_t idx;
	int wrapped = 0;
	uint8_t dummyHit = 0;

	if ((stem->stemOpFlags & 0x0Fu) == 1u) {
		stem->stemOpFlags = 2;
		stem->depth = 16;
		return 1;
	}

	if (key->mode != 0) {
		for (idx = curEntry + 1u; idx <= endIdx; ++idx) {
			if (ExtCheckModeFreqMask(addFreq, candFreqTbl, idx,
						 key->statusByte, key->readingCharLen)) {
				stem->loc.range.score = ScaleExtScore(
					stem, (int)(candFreqTbl[2u * idx - 1u] & 0x3Fu));
				stem->stemOpFlags = 2;
				stem->depth = 16;
				stem->entryOffset = idx;
				stem->wordId = IwnnExtReadSubWordAttrVal(handle, idx);
				return 1;
			}
		}
		stem->stemOpFlags = 3;
		return 0;
	}

	{
		int curScore = IwnnExtEvalCandScore(
			state, curEntry, (int16_t)(candFreqTbl[2u * curEntry - 1u] & 0x3Fu),
			stem, &dummyHit, dicIdx);
		int minLen = (int)state->searchOpt.opt.minLen;
		uint32_t bestIdx = 0;
		int bestScore = -10000;

		if ((int)key->readingCharLen > minLen)
			minLen = (int)key->readingCharLen;

		if (endIdx <= curEntry) {
			idx = stem->matchPos;
			endIdx = curEntry;
			wrapped = 1;
		} else {
			idx = curEntry + 1u;
		}

		while (idx <= endIdx) {
			int matched = 0;
			if (ExtCheckModeFreqMask(addFreq, candFreqTbl, idx,
						 key->statusByte, minLen)) {
				if ((key->statusByte & 0x80u) != 0 ||
				    ExtCheckWordLenFits(handle, idx, state->searchOpt.opt.minLen) != 0) {
					matched = 1;
				}
			}
			if (matched) {
				int sc = IwnnExtEvalCandScore(
					state, idx, (int16_t)(candFreqTbl[2u * idx - 1u] & 0x3Fu),
					stem, &dummyHit, dicIdx);
				if (idx > stem->entryOffset && sc == curScore) {
					stem->stemOpFlags = 2;
					stem->depth = 16;
					stem->entryOffset = idx;
					stem->wordId = IwnnExtReadSubWordAttrVal(handle, idx);
					state->activeDicMask[dicIdx] = (dummyHit == 1u) ? 1u : 0u;
					return 1;
				}
				if (sc < curScore &&
				    (bestScore < sc || (sc == bestScore && idx < bestIdx))) {
					bestScore = sc;
					bestIdx = idx;
					state->activeDicMask[dicIdx] = (dummyHit == 1u) ? 1u : 0u;
				}
			}
			++idx;
			if (idx > endIdx && !wrapped) {
				idx = stem->matchPos;
				endIdx = stem->entryOffset;
				wrapped = 1;
			}
		}

		if (bestIdx == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->loc.range.score = ScaleExtScore(stem, bestScore);
		stem->stemOpFlags = 2;
		stem->depth = 16;
		stem->entryOffset = bestIdx;
		stem->wordId = IwnnExtReadSubWordAttrVal(handle, bestIdx);
		return 1;
	}
}

static int ExtLookupCacheFirst(const struct IwnnSearchKey *key,
			       struct IwnnWordStem *stem, uint16_t dicIdx)
{
	struct IwnnDicSet *dicSet = key->dicSet;
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)dicSet->dic[dicIdx].addDicHeader;
	const uint32_t *hdrWords = (const uint32_t *)((struct IwnnDicFileHandle *)stem->dicData)->sections[0];
	int noCharset = (cache->status & 1u) == 0;
	const uint16_t *curYomi = key->reading;
	const uint16_t *prevKey = dicSet->keywordBuf;
	uint16_t len = key->readingCharLen;
	uint8_t invalidated = 0;
	uint8_t emptyPrev = 0;
	int anyAdded = 0;
	uint16_t pos;

	if (key->mode != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	for (pos = 0; pos < len; ++pos) {
		uint32_t rangeLo = 0;
		uint32_t rangeHi = 0;
		uint16_t chBuf[3];
		uint16_t altBuf[41];

		if (!invalidated) {
			uint16_t endChk = cache->rangeIdx[pos + 1];
			if ((pos != 0 && cache->rangeIdx[pos] == 0) || endChk == 0)
				invalidated = 1u;
		}
		anyAdded = 0;

		if (invalidated) {
			if (pos == 0) {
				uint16_t chLen;
				uint16_t slotIdx = 0;
				uint16_t *charsetTbl;

				IwnnCharStrNCpy(chBuf, curYomi, 1);
				chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				cache->rangeIdx[0] = 0;
				if (IwnnExtSearchRelationBinaryRange(
					    (struct IwnnDicFileHandle *)stem->dicData, key, chBuf, chLen, 1u,
					    IwnnSwap32(hdrWords[24]), 0,
					    &rangeLo, &rangeHi) >= 0) {
					cache->slots[0].candStart = rangeLo;
					cache->slots[0].candEnd = rangeHi;
					cache->slots[0].prefixPos = chLen;
					slotIdx = 1u;
				}
				anyAdded = (int)slotIdx;
				charsetTbl = (uint16_t *)key->charset;
				if (charsetTbl != NULL && noCharset && charsetTbl[0] != 0) {
					uint16_t cIdx = 0;
					do {
						uint32_t *pairPtr = (uint32_t *)(void *)&charsetTbl[2u * cIdx + 2u];
						if (IwnnCharStrNCmp(prevKey, (const uint16_t *)(uintptr_t)pairPtr[0], 1) == 0) {
							uint32_t *dstArr = (uint32_t *)(void *)&((uint16_t *)key->charset)[42];
							uint16_t altLen;
							IwnnStrCpy(altBuf, (const uint16_t *)(uintptr_t)dstArr[cIdx]);
							altLen = (uint16_t)sce_paf_wcslen((const wchar_t *)altBuf);
							if (IwnnExtSearchRelationBinaryRange(
								    (struct IwnnDicFileHandle *)stem->dicData, key, altBuf, altLen, 1u,
								    IwnnSwap32(hdrWords[24]), 0,
								    &rangeLo, &rangeHi) >= 0) {
								cache->slots[slotIdx].candStart = rangeLo;
								cache->slots[slotIdx].candEnd = rangeHi;
								cache->slots[slotIdx].prefixPos = altLen;
								if (slotIdx >= IWNN_EXT_MAX_SLOTS) {
									cache->rangeIdx[1] = 0;
									return IWNN_MAKE_ERR(0x2C, 0x80);
								}
								++anyAdded;
								++slotIdx;
							}
						}
						charsetTbl = (uint16_t *)key->charset;
						++cIdx;
					} while (cIdx < charsetTbl[0]);
				}
				cache->rangeIdx[1] = slotIdx;
			} else {
				uint16_t chLen;
				uint16_t prevStart = cache->rangeIdx[pos - 1];
				uint16_t prevEnd = cache->rangeIdx[pos];

				IwnnCharStrNCpy(chBuf, curYomi, 1);
				chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);

				if (prevEnd == prevStart) {
					cache->rangeIdx[pos + 1] = prevStart;
					anyAdded = 0;
					emptyPrev = 1u;
				} else {
					uint16_t writeIdx = prevEnd;
					uint16_t iter;

					if ((cache->status & 1u) != 0) {
						writeIdx = prevStart;
						cache->rangeIdx[pos] = prevStart;
					}
					if (writeIdx > IWNN_EXT_MAX_SLOTS || prevStart >= IWNN_EXT_MAX_SLOTS ||
					    prevEnd > IWNN_EXT_MAX_SLOTS)
						return IWNN_MAKE_ERR(0x2D, 0x80);

					for (iter = prevStart; iter < prevEnd; ++iter) {
						struct IwnnSearchCacheSlot *ps = &cache->slots[iter];
						uint16_t *charsetTbl;
						if (IwnnExtSearchRelationBinaryRange(
							    (struct IwnnDicFileHandle *)stem->dicData, key, chBuf, chLen,
							    ps->candStart, ps->candEnd,
							    ps->prefixPos, &rangeLo, &rangeHi) >= 0) {
							if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
								cache->rangeIdx[pos + 1] = 0;
								return IWNN_MAKE_ERR(0x2C, 0x80);
							}
							cache->slots[writeIdx].candStart = rangeLo;
							cache->slots[writeIdx].candEnd = rangeHi;
							cache->slots[writeIdx].prefixPos =
								(uint16_t)(ps->prefixPos + chLen);
							++anyAdded;
							++writeIdx;
						}
						charsetTbl = (uint16_t *)key->charset;
						if (charsetTbl != NULL && noCharset && charsetTbl[0] != 0) {
							uint16_t cIdx = 0;
							do {
								uint32_t *pairPtr = (uint32_t *)(void *)&charsetTbl[2u * cIdx + 2u];
								if (IwnnCharStrNCmp(prevKey, (const uint16_t *)(uintptr_t)pairPtr[0], 1) == 0) {
									uint32_t *dstArr = (uint32_t *)(void *)&((uint16_t *)key->charset)[42];
									uint16_t altLen;
									IwnnStrCpy(altBuf, (const uint16_t *)(uintptr_t)dstArr[cIdx]);
									altLen = (uint16_t)sce_paf_wcslen((const wchar_t *)altBuf);
									if (IwnnExtSearchRelationBinaryRange(
										    (struct IwnnDicFileHandle *)stem->dicData, key, altBuf, altLen,
										    ps->candStart, ps->candEnd,
										    ps->prefixPos, &rangeLo, &rangeHi) >= 0) {
										if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
											cache->rangeIdx[pos + 1] = 0;
											return IWNN_MAKE_ERR(0x2C, 0x80);
										}
										cache->slots[writeIdx].candStart = rangeLo;
										cache->slots[writeIdx].candEnd = rangeHi;
										cache->slots[writeIdx].prefixPos =
											(uint16_t)(ps->prefixPos + altLen);
										++anyAdded;
										++writeIdx;
									}
								}
								charsetTbl = (uint16_t *)key->charset;
								++cIdx;
							} while (cIdx < charsetTbl[0]);
						}
					}
					cache->rangeIdx[pos + 1] = writeIdx;
				}
			}
		}

		curYomi += IsExtSurrogateChar(curYomi);
		prevKey += IsExtSurrogateUpperBound(prevKey);
	}

	{
		uint16_t finalStart;
		uint16_t finalEnd;
		uint32_t relTblOff;
		int bestScore = -10000;
		uint16_t bestSlotIdx = 0;
		uint16_t slotIdx;

		if ((anyAdded == 0 && cache->rangeIdx[len - 1] == cache->rangeIdx[len]) || emptyPrev != 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->entryOffset = 0;
		finalEnd = cache->rangeIdx[key->readingCharLen];
		finalStart = cache->rangeIdx[key->readingCharLen - 1];
		relTblOff = IwnnSwap32(hdrWords[14]);
		if (finalEnd > IWNN_EXT_MAX_SLOTS || finalStart >= IWNN_EXT_MAX_SLOTS)
			return IWNN_MAKE_ERR(0x2D, 0x80);
		if (finalStart >= finalEnd) {
			stem->stemOpFlags = 3;
			return 0;
		}

		for (slotIdx = finalStart; slotIdx < finalEnd; ++slotIdx) {
			struct IwnnSearchCacheSlot *s = &cache->slots[slotIdx];
			uint8_t *relPtr = NULL;
			int slotBest;

			s->candBest = s->candStart;
			if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
						  relTblOff + 4u * s->candStart - 4u,
						  4u, (void **)&relPtr, 0) < 0)
				return IWNN_MAKE_ERR(0x3D, 0x80);
			slotBest = (int)(relPtr[0] & 0x7Fu);
			if (key->operation == 4u) {
				uint32_t e = s->candStart + 1u;
				uint32_t eEnd = s->candEnd;
				for (; e <= eEnd; ++e) {
					if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
								  relTblOff + 4u * e - 4u,
								  4u, (void **)&relPtr, 0) < 0)
						return IWNN_MAKE_ERR(0x3D, 0x80);
					if ((int)(relPtr[0] & 0x7Fu) > slotBest) {
						slotBest = (int)(relPtr[0] & 0x7Fu);
						s->candBest = e;
					}
				}
			}
			if (slotBest > bestScore) {
				bestScore = slotBest;
				bestSlotIdx = slotIdx;
			}
		}

		if (bestScore <= -10000) {
			stem->stemOpFlags = 3;
			return 0;
		}

		{
			struct IwnnSearchCacheSlot *win = &cache->slots[bestSlotIdx];
			stem->matchPos = win->candStart;
			stem->subOffset = win->candEnd;
			stem->loc.range.score = ScaleExtScore(stem, bestScore);
			stem->entryOffset = win->candBest;
			stem->curLen = bestSlotIdx;
			cache->stepCount = 1;
			cache->status &= (uint8_t)~2u;
			return 1;
		}
	}
}

static int ExtSlotNextCandEntry(struct IwnnWordStem *stem, struct IwnnSearchCache *cache,
				uint16_t slotIdx)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	struct IwnnSearchCacheSlot *slot = &cache->slots[slotIdx];
	uint32_t curEntry = slot->candBest;
	int bestScore = -10000;
	uint8_t *relPtr;

	if (curEntry != 0xFFFFFFFFu && curEntry != 0) {
		uint32_t relTblOff = IwnnSwap32(hdrWords[14]);
		uint32_t bestEntry = 0;

		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * curEntry - 4u,
					  4u, (void **)&relPtr, 0) < 0)
			return -10000;
		{
			uint32_t e = slot->candStart;
			int curScore = (int)(int8_t)(relPtr[0] & 0x7Fu);

			if (e <= slot->candEnd) {
				for (;;) {
					int sc;
					if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
								  relTblOff + 4u * e - 4u,
								  4u, (void **)&relPtr, 0) < 0)
						return -10000;
					sc = (int)(int8_t)(relPtr[0] & 0x7Fu);
					if (sc == curScore && slot->candBest < e) {
						slot->candBest = e;
						return sc;
					}
					if (sc < curScore && sc > bestScore) {
						bestScore = sc;
						bestEntry = e;
					}
					++e;
					if (e > slot->candEnd) {
						if (bestScore == -10000)
							break;
						slot->candBest = bestEntry;
						return bestScore;
					}
				}
			}
		}
	}
	slot->candBest = 0xFFFFFFFFu;
	return -10000;
}

static int ExtCacheNextCand(const struct IwnnSearchKey *key, struct IwnnWordStem *stem,
			    uint16_t dicIdx)
{
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)key->dicSet->dic[dicIdx].addDicHeader;
	uint16_t len = key->readingCharLen;
	uint16_t startSlot;
	uint16_t endSlot;
	uint16_t count;
	uint16_t curSlot;
	uint32_t relTblOff;
	uint8_t *relPtr;
	int8_t targetScore;
	int firstScore;
	int bestScore = -10000;
	uint16_t bestSlot = 0;
	uint16_t missCount = 0;
	uint8_t wrappedWrap = 0;
	uint16_t idx;

	if (key->mode != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	if ((stem->stemOpFlags & 0x0Fu) == 1u) {
		stem->stemOpFlags = 2;
		stem->depth = 16;
		return 1;
	}
	if ((cache->status & 2u) != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	{
		const uint16_t *rangeBase = &cache->rangeIdx[0] - 1;
		startSlot = rangeBase[len];
		endSlot = cache->rangeIdx[len];
	}
	if (endSlot > IWNN_EXT_MAX_SLOTS || startSlot >= IWNN_EXT_MAX_SLOTS)
		return IWNN_MAKE_ERR(0x2D, 0x80);
	count = (uint16_t)(endSlot - startSlot);
	if (endSlot == startSlot) {
		stem->stemOpFlags = 3;
		return 0;
	}
	curSlot = (stem->curLen >= startSlot) ? stem->curLen : startSlot;

	firstScore = ExtSlotNextCandEntry(stem, cache, curSlot);
	relTblOff = IwnnSwap32(
		((const uint32_t *)((struct IwnnDicFileHandle *)stem->dicData)->sections[0])[14]);
	if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
				  relTblOff + 4u * stem->entryOffset - 4u, 4u, (void **)&relPtr,
				  0) < 0)
		return IWNN_MAKE_ERR(0x3D, 0x80);
	targetScore = (int8_t)(relPtr[0] & 0x7Fu);

	if (targetScore == firstScore) {
		uint8_t nextStep = (uint8_t)(cache->stepCount + 1u);
		if (nextStep <= 2u) {
			stem->stemOpFlags = 2;
			stem->depth = 16;
			cache->stepCount = nextStep;
			stem->entryOffset = cache->slots[curSlot].candBest;
			stem->curLen = curSlot;
			if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
						  relTblOff + 4u * stem->entryOffset - 4u, 4u,
						  (void **)&relPtr, 0) < 0)
				return IWNN_MAKE_ERR(0x3D, 0x80);
			stem->wordId = IwnnExtReadSubWordAttrVal(
				(struct IwnnDicFileHandle *)stem->dicData, ReadBe24Word(relPtr));
			return 1;
		}
		cache->stepCount = 0;
		wrappedWrap = 1u;
	} else {
		missCount = (uint16_t)(firstScore <= -10000);
		bestScore = firstScore;
		bestSlot = curSlot;
	}

	idx = (uint16_t)(curSlot + 1u);
	if (idx >= endSlot)
		idx = startSlot;

	while (missCount != count) {
		struct IwnnSearchCacheSlot *s = &cache->slots[idx];
		int sc = -10000;

		if (s->candBest != 0xFFFFFFFFu && s->candBest != 0) {
			uint8_t *slotRel;
			if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
						  relTblOff + 4u * s->candBest - 4u, 4u,
						  (void **)&slotRel, 0) >= 0)
				sc = (int)(slotRel[0] & 0x7Fu);
		}
		if (targetScore == sc && stem->matchPos == s->candStart && stem->entryOffset == s->candBest)
			sc = ExtSlotNextCandEntry(stem, cache, idx);

		if (targetScore == sc) {
			stem->stemOpFlags = 2;
			stem->depth = 16;
			stem->entryOffset = s->candBest;
			stem->matchPos = s->candStart;
			stem->subOffset = s->candEnd;
			stem->curLen = idx;
			if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData, 3u,
						  relTblOff + 4u * s->candBest - 4u, 4u,
						  (void **)&relPtr, 0) < 0)
				return IWNN_MAKE_ERR(0x3D, 0x80);
			stem->wordId = IwnnExtReadSubWordAttrVal(
				(struct IwnnDicFileHandle *)stem->dicData, ReadBe24Word(relPtr));
			cache->stepCount = 1;
			return 1;
		}
		if (sc <= -10000)
			++missCount;
		if (sc > bestScore) {
			bestScore = sc;
			bestSlot = idx;
		}
		idx = (uint16_t)(idx + 1u);
		if (idx >= endSlot)
			idx = startSlot;
		if (idx == curSlot) {
			if (wrappedWrap == 1u) {
				struct IwnnSearchCacheSlot *ws = &cache->slots[idx];

				stem->stemOpFlags = 2;
				stem->depth = 16;
				stem->entryOffset = ws->candBest;
				stem->matchPos = ws->candStart;
				stem->subOffset = ws->candEnd;
				stem->curLen = idx;
				if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData,
							  3u, relTblOff + 4u * ws->candBest - 4u,
							  4u, (void **)&relPtr, 0) < 0)
					return IWNN_MAKE_ERR(0x3D, 0x80);
				stem->wordId = IwnnExtReadSubWordAttrVal(
					(struct IwnnDicFileHandle *)stem->dicData,
					ReadBe24Word(relPtr));
				cache->stepCount = 1;
				return 1;
			}
			if (bestScore != -10000) {
				struct IwnnSearchCacheSlot *bs = &cache->slots[bestSlot];

				stem->loc.range.score = ScaleExtScore(stem, bestScore);
				stem->stemOpFlags = 2;
				stem->depth = 16;
				stem->entryOffset = bs->candBest;
				stem->matchPos = bs->candStart;
				stem->subOffset = bs->candEnd;
				stem->curLen = bestSlot;
				if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)stem->dicData,
							  3u, relTblOff + 4u * bs->candBest - 4u,
							  4u, (void **)&relPtr, 0) < 0)
					return IWNN_MAKE_ERR(0x3D, 0x80);
				stem->wordId = IwnnExtReadSubWordAttrVal(
					(struct IwnnDicFileHandle *)stem->dicData,
					ReadBe24Word(relPtr));
				cache->stepCount = 1;
				return 1;
			}
		}
	}

	stem->stemOpFlags = 3;
	return 0;
}

static int ExtSlotNextPredictEntry(struct IwnnClassState *state, struct IwnnWordStem *stem,
				   struct IwnnSearchCache *cache, uint16_t slotIdx,
				   uint16_t minLenArg, uint16_t dicIdx, uint8_t keyStatus)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	const uint8_t *addHdr;
	const uint8_t *addFreq = NULL;
	const uint8_t *candFreqTbl;
	struct IwnnSearchCacheSlot *slot = &cache->slots[slotIdx];
	uint32_t curEntry = slot->candBest;
	uint8_t dummyHit = 0;
	int curScore;
	int bestScore = -10000;
	uint32_t bestEntry = 0;
	uint16_t minLen;
	uint32_t idx;
	uint32_t limit;
	int wrapped = 0;

	if (curEntry != 0xFFFFFFFFu && curEntry != 0) {
		addHdr = (const uint8_t *)stem->dicHandle;
		if (addHdr != NULL)
			addFreq = addHdr + IwnnSwap32(hdrWords[4]) + 60u;
		candFreqTbl = (const uint8_t *)handle->sections[10];

		curScore = IwnnExtEvalCandScore(
			state, curEntry, (int16_t)((candFreqTbl + 2u * curEntry)[-1] & 0x3Fu),
			stem, &dummyHit, dicIdx);
		limit = slot->candEnd;
		curEntry = slot->candBest;
		idx = (limit <= curEntry) ? slot->candStart : (curEntry + 1u);
		minLen = minLenArg;
		if ((int)minLen < (int)state->searchOpt.opt.minLen)
			minLen = state->searchOpt.opt.minLen;
		if (idx <= limit) {
			uint8_t statusHi = keyStatus & 0x80u;
			do {
				int ok = 1;
				int sc;
				if (statusHi != 0) {
					if (addFreq != NULL && ((addFreq + idx)[-1] & 0x40u) != 0) {
						ok = 0;
					} else if ((addFreq == NULL || ((addFreq + idx)[-1] & 0x80u) == 0) &&
						   ((candFreqTbl + 2u * idx)[-1] & 0xC0u) == 0) {
						ok = 0;
					}
				} else {
					if (addFreq != NULL && ((addFreq + idx)[-1] & 0x40u) != 0) {
						ok = 0;
					} else if ((addFreq == NULL || ((addFreq + idx)[-1] & 0x80u) == 0) &&
						   (minLen != 1u || ((candFreqTbl + 2u * idx)[-1] & 0xC0u) != 0x40u) &&
						   (minLen != 2u || ((candFreqTbl + 2u * idx)[-1] & 0xC0u) == 0xC0u ||
						    ((candFreqTbl + 2u * idx)[-1] & 0xC0u) == 0) &&
						   (minLen < 3u || ((candFreqTbl + 2u * idx)[-1] & 0xC0u) == 0)) {
						ok = 0;
					} else if (ExtCheckWordLenFits((struct IwnnDicFileHandle *)stem->dicData,
								       idx, state->searchOpt.opt.minLen) == 0) {
						ok = 0;
					}
				}
				if (!ok) {
					if (++idx > limit && !wrapped) {
						limit = slot->candBest;
						wrapped = 1;
						idx = slot->candStart;
					}
					continue;
				}
				sc = IwnnExtEvalCandScore(
					state, idx, (int16_t)((candFreqTbl + 2u * idx)[-1] & 0x3Fu),
					stem, &dummyHit, dicIdx);
				if (sc == curScore && idx > slot->candBest) {
					slot->candBest = idx;
					if (dummyHit == 1u)
						state->activeDicMask[dicIdx] = 1u;
					else
						state->activeDicMask[dicIdx] = 0u;
					return sc;
				}
				if (sc < curScore && ((sc == bestScore && idx < bestEntry) || sc > bestScore)) {
					bestScore = sc;
					bestEntry = idx;
					if (dummyHit == 1u)
						state->activeDicMask[dicIdx] = 1u;
					else
						state->activeDicMask[dicIdx] = 0u;
				}
				if (++idx > limit && !wrapped) {
					limit = slot->candBest;
					wrapped = 1;
					idx = slot->candStart;
				}
			} while (idx <= limit);

			if (bestScore != -10000) {
				slot->candBest = bestEntry;
				return bestScore;
			}
		}
	}
	slot->candBest = 0xFFFFFFFFu;
	return -10000;
}

static int ExtCacheFirstPredict(struct IwnnClassState *state,
				const struct IwnnSearchKey *key,
				struct IwnnWordStem *stem, uint16_t dicIdx)
{
	struct IwnnDicSet *dicSet = key->dicSet;
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)dicSet->dic[dicIdx].addDicHeader;
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	const uint8_t *addHdr = (const uint8_t *)stem->dicHandle;
	const uint8_t *addFreq = (addHdr != NULL) ? (addHdr + IwnnSwap32(hdrWords[4]) + 60u) : NULL;
	const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];
	uint16_t *charsetTbl = (uint16_t *)key->charset;
	int noCharset = (cache->status & 1u) == 0;
	const uint16_t *curYomi = key->reading;
	const uint16_t *prevKey = dicSet->keywordBuf;
	uint16_t len = key->readingCharLen;
	uint8_t invalidated = 0;
	uint8_t emptyPrev = 0;
	int anyAdded = 0;
	uint16_t pos;

	if (key->mode != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	for (pos = 0; pos < len; ++pos) {
		uint32_t rangeLo = 0;
		uint32_t rangeHi = 0;
		uint16_t chBuf[3];
		uint16_t altBuf[41];

		if (!invalidated) {
			uint16_t endChk = cache->rangeIdx[pos + 1];
			if ((pos != 0 && cache->rangeIdx[pos] == 0) || endChk == 0)
				invalidated = 1u;
		}
		anyAdded = 0;

		if (invalidated) {
			IwnnCharStrNCpy(chBuf, curYomi, 1);
			if (pos == 0) {
				uint16_t chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				uint32_t blkStart = 0;
				uint32_t blkEnd = 0;
				int filterDummy = 0;
				uint16_t slotIdx = 0;

				cache->rangeIdx[0] = 0;
				if (IwnnExtLookupYomiBlock(handle, chBuf, (int16_t)chLen, &blkStart, &blkEnd) >= 0 &&
				    IwnnExtBinarySearchRange(handle, addHdr, key->operation, blkStart, blkEnd,
							     chBuf, (int16_t)chLen, 0, 1,
							     &rangeLo, &rangeHi, &filterDummy) >= 0) {
					cache->slots[0].candStart = rangeLo;
					cache->slots[0].candEnd = rangeHi;
					cache->slots[0].prefixPos = chLen;
					slotIdx = 1u;
				}
				anyAdded = (int)slotIdx;
				if (charsetTbl != NULL && noCharset && charsetTbl[0] != 0) {
					uint16_t cIdx;
					for (cIdx = 0; cIdx < charsetTbl[0]; ++cIdx) {
						uint32_t *pairPtr = (uint32_t *)(void *)&charsetTbl[2u * cIdx + 2u];
						if (IwnnCharStrNCmp(prevKey, (const uint16_t *)(uintptr_t)pairPtr[0], 1) == 0) {
							uint32_t *dstArr = (uint32_t *)(void *)&charsetTbl[42];
							uint16_t altLen;
							IwnnStrCpy(altBuf, (const uint16_t *)(uintptr_t)dstArr[cIdx]);
							altLen = (uint16_t)sce_paf_wcslen((const wchar_t *)altBuf);
							if (IwnnExtLookupYomiBlock(handle, altBuf, (int16_t)altLen,
										   &blkStart, &blkEnd) >= 0 &&
							    IwnnExtBinarySearchRange(handle, addHdr, key->operation, blkStart, blkEnd,
										     altBuf, (int16_t)altLen, 0, 1,
										     &rangeLo, &rangeHi, &filterDummy) >= 0) {
								if (slotIdx >= IWNN_EXT_MAX_SLOTS) {
									cache->rangeIdx[1] = 0;
									return IWNN_MAKE_ERR(0x2C, 0x80);
								}
								cache->slots[slotIdx].candStart = rangeLo;
								cache->slots[slotIdx].candEnd = rangeHi;
								cache->slots[slotIdx].prefixPos = altLen;
								++anyAdded;
								++slotIdx;
							}
						}
					}
				}
				cache->rangeIdx[1] = slotIdx;
			} else {
				uint16_t chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				uint16_t prevStart = cache->rangeIdx[pos - 1];
				uint16_t prevEnd = cache->rangeIdx[pos];

				if (prevEnd == prevStart) {
					cache->rangeIdx[pos + 1] = prevStart;
					anyAdded = 0;
					emptyPrev = 1u;
				} else {
					uint16_t writeIdx = prevEnd;
					uint16_t iter;

					if ((cache->status & 1u) != 0) {
						writeIdx = prevStart;
						cache->rangeIdx[pos] = prevStart;
					}
					if (writeIdx > IWNN_EXT_MAX_SLOTS || prevStart >= IWNN_EXT_MAX_SLOTS ||
					    prevEnd > IWNN_EXT_MAX_SLOTS)
						return IWNN_MAKE_ERR(0x2D, 0x80);

					for (iter = prevStart; iter < prevEnd; ++iter) {
						struct IwnnSearchCacheSlot *ps = &cache->slots[iter];
						int dummyCnt = 0;
						if (IwnnExtBinarySearchRange(handle, addHdr, key->operation, ps->candStart, ps->candEnd,
									     chBuf, (int16_t)chLen, ps->prefixPos, 1,
									     &rangeLo, &rangeHi, &dummyCnt) >= 0) {
							if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
								cache->rangeIdx[pos + 1] = 0;
								return IWNN_MAKE_ERR(0x2C, 0x80);
							}
							cache->slots[writeIdx].candStart = rangeLo;
							cache->slots[writeIdx].candEnd = rangeHi;
							cache->slots[writeIdx].prefixPos = (uint16_t)(ps->prefixPos + chLen);
							++anyAdded;
							++writeIdx;
						}
						if (charsetTbl != NULL && noCharset && charsetTbl[0] != 0) {
							uint16_t cIdx;
							for (cIdx = 0; cIdx < charsetTbl[0]; ++cIdx) {
								uint32_t *pairPtr = (uint32_t *)(void *)&charsetTbl[2u * cIdx + 2u];
								if (IwnnCharStrNCmp(prevKey, (const uint16_t *)(uintptr_t)pairPtr[0], 1) == 0) {
									uint32_t *dstArr = (uint32_t *)(void *)&charsetTbl[42];
									uint16_t altLen;
									IwnnStrCpy(altBuf, (const uint16_t *)(uintptr_t)dstArr[cIdx]);
									altLen = (uint16_t)sce_paf_wcslen((const wchar_t *)altBuf);
									if (IwnnExtBinarySearchRange(
										    handle, addHdr, key->operation, ps->candStart, ps->candEnd,
										    altBuf, (int16_t)altLen, ps->prefixPos, 1,
										    &rangeLo, &rangeHi, &dummyCnt) >= 0) {
										if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
											cache->rangeIdx[pos + 1] = 0;
											return IWNN_MAKE_ERR(0x2C, 0x80);
										}
										cache->slots[writeIdx].candStart = rangeLo;
										cache->slots[writeIdx].candEnd = rangeHi;
										cache->slots[writeIdx].prefixPos =
											(uint16_t)(ps->prefixPos + altLen);
										++anyAdded;
										++writeIdx;
									}
								}
							}
						}
					}
					cache->rangeIdx[pos + 1] = writeIdx;
				}
			}
		}

		curYomi += IsExtSurrogateChar(curYomi);
		prevKey += IsExtSurrogateUpperBound(prevKey);
	}

	{
		uint16_t finalStart = (len > 0) ? cache->rangeIdx[len - 1] : (uint16_t)(cache->status | ((uint16_t)cache->stepCount << 8));
		uint16_t finalEnd = cache->rangeIdx[len];
		int minLen = (int)state->searchOpt.opt.minLen;
		int bestScore = -10000;
		uint32_t bestSlotEntry = 0;
		uint16_t slotIdx;

		if ((anyAdded == 0 && finalStart == finalEnd) || emptyPrev != 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->entryOffset = 0;
		if (finalEnd > IWNN_EXT_MAX_SLOTS || finalStart >= IWNN_EXT_MAX_SLOTS)
			return IWNN_MAKE_ERR(0x2D, 0x80);

		if (key->operation == 1u && state->arena.conv.learn.ringCount != 0) {
			if (IwnnExtFindRelationMatches(state, key, stem, dicIdx) <= 0) {
				state->arena.conv.learn.activeSlots[dicIdx].stemHash = 0;
				state->arena.conv.learn.activeSlots[dicIdx].yomiHash = 0;
			} else {
				state->arena.conv.learn.activeSlots[dicIdx].stemHash = stem->matchPos;
				state->arena.conv.learn.activeSlots[dicIdx].yomiHash = stem->subOffset;
			}
		} else {
			state->arena.conv.learn.activeSlots[dicIdx].stemHash = 0;
			state->arena.conv.learn.activeSlots[dicIdx].yomiHash = 0;
		}
		stem->stemOpFlags = 1;

		if ((int)len > minLen)
			minLen = (int)len;

		for (slotIdx = finalStart; slotIdx < finalEnd; ++slotIdx) {
			struct IwnnSearchCacheSlot *s = &cache->slots[slotIdx];
			uint8_t hitRel = 0;
			uint32_t e;

			for (e = s->candStart; e <= s->candEnd; ++e) {
				if (ExtCheckModeFreqMask(addFreq, candFreqTbl, e, key->statusByte, minLen)) {
					int sc = IwnnExtEvalCandScore(
						state, e, (int16_t)(candFreqTbl[2u * e - 1u] & 0x3Fu),
						stem, &hitRel, dicIdx);
					if (sc > bestScore) {
						bestScore = sc;
						bestSlotEntry = e;
						state->activeDicMask[dicIdx] = (hitRel == 1u) ? 1u : 0u;
					}
				}
			}
			if (bestScore > -10000) {
				s->candBest = bestSlotEntry;
				break;
			}
			s->candBest = 0xFFFFFFFFu;
		}

		if (bestScore <= -10000) {
			stem->stemOpFlags = 3;
			return 0;
		}

		{
			struct IwnnSearchCacheSlot *win = &cache->slots[slotIdx];
			stem->matchPos = win->candStart;
			stem->subOffset = win->candEnd;
			stem->loc.range.score = ScaleExtScore(stem, bestScore);
			stem->entryOffset = bestSlotEntry;
			stem->wordId = IwnnExtReadSubWordAttrVal(handle, bestSlotEntry);
			stem->curLen = slotIdx;
			cache->stepCount = 1;
			cache->status |= 2u;
			return 1;
		}
	}
}

static int ExtCacheNextPredict(struct IwnnClassState *state,
			       const struct IwnnSearchKey *key,
			       struct IwnnWordStem *stem, uint16_t dicIdx)
{
	struct IwnnDicSet *dicSet = key->dicSet;
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)dicSet->dic[dicIdx].addDicHeader;
	struct IwnnDicFileHandle *handle;
	const uint32_t *hdrWords;
	const uint8_t *addHdr;
	const uint8_t *addFreq;
	const uint8_t *candFreqTbl;
	uint16_t len = key->readingCharLen;
	uint8_t dummyHit = 0;

	if (key->mode != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	if ((stem->stemOpFlags & 0x0Fu) == 1u) {
		stem->stemOpFlags = 2;
		stem->depth = 16;
		return 1;
	}

	handle = (struct IwnnDicFileHandle *)stem->dicData;
	hdrWords = (const uint32_t *)handle->sections[0];
	addHdr = (const uint8_t *)stem->dicHandle;
	addFreq = (addHdr != NULL) ? (addHdr + IwnnSwap32(hdrWords[4]) + 60u) : NULL;
	candFreqTbl = (const uint8_t *)handle->sections[10];

	if ((cache->status & 2u) != 0) {
		cache->status &= (uint8_t)~2u;
		if (key->operation != 1u)
			return 1;
		if ((int16_t)key->readingLen > 0) {
			uint16_t startSlot = (len > 0) ? cache->rangeIdx[len - 1] : (uint16_t)(cache->status | ((uint16_t)cache->stepCount << 8));
			uint16_t endSlot = cache->rangeIdx[len];
			int minLen = (int)state->searchOpt.opt.minLen;
			uint32_t bestEntry = 0;
			int bestScore = -10000;
			uint16_t bestSlot = startSlot;
			uint16_t slotIdx;

			if (endSlot > IWNN_EXT_MAX_SLOTS || startSlot >= IWNN_EXT_MAX_SLOTS)
				return IWNN_MAKE_ERR(0x2D, 0x80);
			if ((int)len > minLen)
				minLen = (int)len;

			for (slotIdx = startSlot; slotIdx < endSlot; ++slotIdx) {
				struct IwnnSearchCacheSlot *s = &cache->slots[slotIdx];
				int slotBest = -10000;
				uint32_t bestSlotEntry = 0;
				uint8_t bestHitRel = 0;
				uint32_t e;

				for (e = s->candStart; e <= s->candEnd; ++e) {
					if (ExtCheckModeFreqMask(addFreq, candFreqTbl, e,
								 key->statusByte, minLen)) {
						int sc = IwnnExtEvalCandScore(
							state, e,
							(int16_t)(candFreqTbl[2u * e - 1u] & 0x3Fu),
							stem, &dummyHit, dicIdx);
						if (sc > slotBest) {
							slotBest = sc;
							bestSlotEntry = e;
							bestHitRel = (dummyHit == 1u) ? 1u : 0u;
						}
					}
				}
				if (bestSlotEntry == 0) {
					s->candBest = 0xFFFFFFFFu;
				} else {
					s->candBest = bestSlotEntry;
					if (slotBest > bestScore) {
						bestScore = slotBest;
						bestSlot = slotIdx;
						bestEntry = bestSlotEntry;
						state->activeDicMask[dicIdx] = bestHitRel;
					}
				}
			}

			{
				struct IwnnSearchCacheSlot *win = &cache->slots[bestSlot];
				stem->matchPos = win->candStart;
				stem->subOffset = win->candEnd;
				stem->loc.range.score = ScaleExtScore(stem, bestScore);
				stem->entryOffset = bestEntry;
				stem->wordId = IwnnExtReadSubWordAttrVal(handle, bestEntry);
				stem->curLen = bestSlot;
				cache->stepCount = 1;
				return 1;
			}
		} else {
			uint32_t curEntry = stem->entryOffset;
			uint32_t endIdx = stem->subOffset;
			uint32_t idx = (endIdx <= curEntry) ? stem->matchPos : (curEntry + 1u);
			int bestScore = -10000;
			uint32_t bestEntry = 0;
			int wrapped = 0;

			while (idx <= endIdx) {
				uint32_t nextIdx = idx + 1u;
				if (ExtCheckModeFreqMask(addFreq, candFreqTbl, idx,
							 key->statusByte, len)) {
					int sc = IwnnExtEvalCandScore(
						state, idx, (int16_t)(candFreqTbl[2u * idx - 1u] & 0x3Fu),
						stem, &dummyHit, dicIdx);
					if (sc > bestScore) {
						bestScore = sc;
						bestEntry = idx;
						state->activeDicMask[dicIdx] = (dummyHit == 1u) ? 1u : 0u;
					}
				}
				idx = nextIdx;
				if (idx > endIdx && !wrapped) {
					endIdx = stem->entryOffset;
					wrapped = 1;
					idx = stem->matchPos;
				}
			}
			stem->loc.range.score = ScaleExtScore(stem, bestScore);
			stem->entryOffset = bestEntry;
			stem->wordId = IwnnExtReadSubWordAttrVal(handle, bestEntry);
			return 1;
		}
	}

	{
		uint16_t startSlot = (len > 0) ? cache->rangeIdx[len - 1] : (uint16_t)(cache->status | ((uint16_t)cache->stepCount << 8));
		uint16_t endSlot = cache->rangeIdx[len];
		uint16_t count;
		uint16_t curSlot;
		int curScore;
		int slotScore;
		int bestScore = -10000;
		uint16_t bestSlot = 0;
		uint16_t missCount = 0;
		uint8_t wrapMatched = 0;
		uint16_t idx;

		if (endSlot > IWNN_EXT_MAX_SLOTS || startSlot >= IWNN_EXT_MAX_SLOTS)
			return IWNN_MAKE_ERR(0x2D, 0x80);
		count = (uint16_t)(endSlot - startSlot);
		if (count == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}

		curSlot = (stem->curLen >= startSlot) ? stem->curLen : startSlot;
		slotScore = ExtSlotNextPredictEntry(state, stem, cache, curSlot, len,
						    dicIdx, key->statusByte);
		curScore = IwnnExtEvalCandScore(
			state, stem->entryOffset,
			(int16_t)(candFreqTbl[2u * stem->entryOffset - 1u] & 0x3Fu),
			stem, NULL, dicIdx);

		if (slotScore < curScore) {
			if (slotScore <= -10000)
				missCount = 1u;
			bestScore = slotScore;
			bestSlot = curSlot;
		} else {
			uint8_t steps = (uint8_t)(cache->stepCount + 1u);
			if (steps <= 2u) {
				uint32_t nextEntry = cache->slots[curSlot].candBest;
				stem->stemOpFlags = 2;
				stem->depth = 16;
				cache->stepCount = steps;
				stem->entryOffset = nextEntry;
				stem->wordId = IwnnExtReadSubWordAttrVal(handle, nextEntry);
				stem->curLen = curSlot;
				return 1;
			}
			cache->stepCount = 0;
			wrapMatched = 1u;
		}

		idx = (uint16_t)(curSlot + 1u);
		if (idx >= endSlot)
			idx = startSlot;

		while (missCount < count) {
			struct IwnnSearchCacheSlot *s = &cache->slots[idx];
			int sc = -10000;

			if (s->candBest != 0xFFFFFFFFu) {
				sc = IwnnExtEvalCandScore(
					state, s->candBest,
					(int16_t)(candFreqTbl[2u * s->candBest - 1u] & 0x3Fu),
					stem, &state->activeDicMask[dicIdx], dicIdx);
			}
			if (curScore == sc && stem->matchPos == s->candStart && stem->entryOffset == s->candBest)
				sc = ExtSlotNextPredictEntry(state, stem, cache, idx, len,
							     dicIdx, key->statusByte);
			if (curScore == sc) {
				stem->stemOpFlags = 2;
				stem->depth = 16;
				stem->entryOffset = s->candBest;
				stem->matchPos = s->candStart;
				stem->subOffset = s->candEnd;
				stem->wordId = IwnnExtReadSubWordAttrVal(handle, s->candBest);
				stem->curLen = idx;
				cache->stepCount = 1;
				return 1;
			}
			if (sc <= -10000)
				missCount = (uint16_t)(missCount + 1u);
			if (sc > bestScore) {
				bestScore = sc;
				bestSlot = idx;
			}
			idx = (uint16_t)(idx + 1u);
			if (idx >= endSlot)
				idx = startSlot;
			if (idx == curSlot) {
				if (wrapMatched == 1u) {
					struct IwnnSearchCacheSlot *ws = &cache->slots[idx];
					stem->stemOpFlags = 2;
					stem->depth = 16;
					stem->entryOffset = ws->candBest;
					stem->matchPos = ws->candStart;
					stem->subOffset = ws->candEnd;
					stem->wordId = IwnnExtReadSubWordAttrVal(handle, ws->candBest);
					stem->curLen = idx;
					cache->stepCount = 1;
					return 1;
				}
				if (bestScore != -10000) {
					struct IwnnSearchCacheSlot *bs = &cache->slots[bestSlot];
					stem->loc.range.score = ScaleExtScore(stem, bestScore);
					stem->stemOpFlags = 2;
					stem->depth = 16;
					stem->entryOffset = bs->candBest;
					stem->matchPos = bs->candStart;
					stem->subOffset = bs->candEnd;
					stem->wordId = IwnnExtReadSubWordAttrVal(handle, bs->candBest);
					stem->curLen = bestSlot;
					cache->stepCount = 1;
					return 1;
				}
			}
		}

		stem->stemOpFlags = 3;
		return 0;
	}
}

int IwnnSearchExtDic(struct IwnnClassState *state, struct IwnnSearchKey *key,
		     struct IwnnWordStem *stem, uint8_t opFlag, uint16_t dicIdx)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint8_t *hdrBytes = (const uint8_t *)handle->sections[0];
	int16_t maxChars = (int16_t)((uint32_t)IwnnReadBe16(&hdrBytes[22]) >> 1);
	int16_t maxYomiChars = (int16_t)((uint32_t)IwnnReadBe16(&hdrBytes[26]) >> 1);
	uint8_t phase = stem->stemOpFlags & 0x0Fu;
	int res;

	switch (key->operation) {
	case 0:
		if (key->mode != 0 || key->readingLen == 0 || (int16_t)key->readingLen > maxChars) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (phase == 1u) {
			res = IwnnExtSearchFirstWord(state, key, stem, dicIdx);
			if (res <= 0)
				return res;
			handle = (struct IwnnDicFileHandle *)stem->dicData;
		}
		{
			const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
			uint32_t candTblOff = IwnnSwap32(hdrWords[8]);
			const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];
			uint32_t curEntry = stem->entryOffset;
			uint8_t *recPtr = NULL;
			uint8_t firstByte = 0;

			res = 0;
			if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff, 1u, (void **)&recPtr, 0) < 0) {
				stem->stemOpFlags = 3;
			} else {
				firstByte = recPtr[0];
				if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * curEntry - 10u,
							  10u, (void **)&recPtr, 0) < 0) {
					stem->stemOpFlags = 3;
				} else {
					uint32_t endEntry = stem->subOffset;
					int ok = 1;

					if ((stem->stemOpFlags & 0x0Fu) != 1u) {
						if (curEntry == endEntry) {
							stem->stemOpFlags = 3;
							ok = 0;
						} else {
							uint32_t prevEntry = curEntry;
							curEntry = prevEntry + 1u;
							if (IwnnExtDicGetCachePtr(handle, 5u,
										  candTblOff + 10u * prevEntry,
										  10u, (void **)&recPtr, 0) < 0) {
								stem->stemOpFlags = 3;
								ok = 0;
							} else {
								endEntry = stem->subOffset;
							}
						}
					}
					if (ok) {
						int stopOnReject = (firstByte & 0x80u) != 0;

						while (curEntry <= endEntry) {
							if ((candFreqTbl[2u * curEntry - 2u] & 0x40u) != 0) {
								uint16_t foreH = (key->hinsiFore != NULL)
											 ? ExtractExtForeHinsi(handle, recPtr)
											 : 0;
								uint16_t backH = (key->hinsiBack != NULL)
											 ? ExtractExtBackHinsi(handle, recPtr)
											 : 0;
								if (IwnnCheckHinsiFilter(key, foreH, backH) != 0) {
									int rawScore = (int)(candFreqTbl[2u * curEntry - 2u] & 0x3Fu);
									stem->stemOpFlags = 2;
									stem->entryOffset = curEntry;
									stem->wordId = IwnnExtReadSubWordAttrVal(handle, curEntry);
									stem->depth = 16;
									stem->loc.range.score = ScaleExtScore(stem, rawScore);
									res = 1;
									break;
								}
								if (stopOnReject) {
									stem->stemOpFlags = 3;
									break;
								}
							}
							++curEntry;
							if (IwnnExtDicGetCachePtr(handle, 5u,
										  candTblOff + 10u * curEntry - 10u,
										  10u, (void **)&recPtr, 0) < 0) {
								stem->stemOpFlags = 3;
								break;
							}
							endEntry = stem->subOffset;
						}
						if (res <= 0)
							stem->stemOpFlags = 3;
					}
				}
			}
		}
		if (res > 0) {
			if (opFlag == 1u && key->reading[key->readingLen] != 0)
				res = IwnnExtMatchCompound((struct IwnnDicFileHandle *)stem->dicData,
							   stem->entryOffset, key->reading,
							   key->readingLen, stem);
		} else {
			stem->stemOpFlags = 3;
		}
		return res;

	case 1:
		if (key->mode == 2u || key->readingLen == 0 || (int16_t)key->readingLen > maxChars) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (key->dicSet->dic[dicIdx].addDicHeader == NULL ||
		    (key->dicSet->modeState & 3u) == 0 || key->mode != 0) {
			if (phase == 1u) {
				res = IwnnExtSearchFirstWord(state, key, stem, dicIdx);
				if (res <= 0)
					return res;
			}
			res = IwnnExtSearchNextNoCache(state, key, stem, dicIdx);
		} else {
			if (phase == 1u) {
				res = ExtCacheFirstPredict(state, key, stem, dicIdx);
				if (res == IWNN_MAKE_ERR(0x2C, 0x80)) {
					struct IwnnSearchCache *cache =
						(struct IwnnSearchCache *)key->dicSet->dic[dicIdx].addDicHeader;
					cache->status |= 1u;
					res = ExtCacheFirstPredict(state, key, stem, dicIdx);
				}
				if (res <= 0)
					return res;
			}
			res = ExtCacheNextPredict(state, key, stem, dicIdx);
		}
		if (res <= 0)
			stem->stemOpFlags = 3;
		return res;

	case 2:
		if (key->mode != 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (phase == 1u) {
			res = IwnnExtFindRelationMatches(state, key, stem, dicIdx);
			if (res <= 0)
				return res;
			phase = stem->stemOpFlags & 0x0Fu;
			handle = (struct IwnnDicFileHandle *)stem->dicData;
		}
		if (phase == 1u) {
			stem->stemOpFlags = 2;
			stem->depth = 16;
			return 1;
		}
		if (key->mode != 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		{
			const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
			const uint8_t *relSec = (const uint8_t *)handle->sections[8];
			uint32_t curPos = stem->entryOffset;
			uint32_t endPos = stem->subOffset;
			uint32_t curRaw = IwnnReadBe32(&relSec[4u * curPos - 4u]);
			int curScore = IwnnExtEvalCandScore(state, curRaw & 0xFFFFFFu,
							    (int16_t)((curRaw >> 24) & 0x3Fu),
							    stem, NULL, dicIdx);
			uint32_t scan = (endPos <= curPos) ? stem->matchPos : (curPos + 1u);
			int wrapped = 0;
			int bestScore = -10000;
			uint32_t bestPos = 0;
			(void)hdrWords;

			while (scan <= endPos) {
				uint32_t raw = IwnnReadBe32(&relSec[4u * scan - 4u]);
				if (((raw >> 24) & 0x40u) != 0) {
					int sc = IwnnExtEvalCandScore(state, raw & 0xFFFFFFu,
								      (int16_t)((raw >> 24) & 0x3Fu),
								      stem, NULL, dicIdx);
					if (scan > stem->entryOffset && sc == curScore) {
						stem->stemOpFlags = 2;
						stem->depth = 16;
						stem->entryOffset = scan;
						stem->wordId = IwnnExtReadSubWordAttrVal(handle, raw & 0xFFFFFFu);
						return 1;
					}
					if (sc < curScore &&
					    (sc > bestScore || (scan < bestPos && sc == bestScore))) {
						bestScore = sc;
						bestPos = scan;
					}
				}
				++scan;
				if (scan > endPos && !wrapped) {
					endPos = stem->entryOffset;
					scan = stem->matchPos;
					wrapped = 1;
				}
			}

			if (bestPos != 0) {
				uint32_t raw = IwnnReadBe32(&relSec[4u * bestPos - 4u]);
				stem->loc.range.score = ScaleExtScore(stem, bestScore);
				stem->stemOpFlags = 2;
				stem->depth = 16;
				stem->entryOffset = bestPos;
				stem->wordId = IwnnExtReadSubWordAttrVal(handle, raw & 0xFFFFFFu);
				return 1;
			}
			stem->stemOpFlags = 3;
			return 0;
		}

	case 3:
		if (key->mode != 0 || key->readingLen == 0 || (int16_t)key->readingLen > maxYomiChars) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (phase == 1u) {
			res = IwnnExtSearchFirstCand(key, stem);
			if (res <= 0)
				return res;
		}
		res = IwnnExtSearchNextCand(key, stem);
		if (res <= 0)
			stem->stemOpFlags = 3;
		return res;

	case 4:
		if (key->readingLen == 0 || (int16_t)key->readingLen > maxYomiChars) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (key->dicSet->dic[dicIdx].addDicHeader != NULL &&
		    (key->dicSet->modeState & 2u) != 0 && key->mode == 0) {
			if (phase == 1u) {
				res = ExtLookupCacheFirst(key, stem, dicIdx);
				if (res == IWNN_MAKE_ERR(0x2C, 0x80)) {
					struct IwnnSearchCache *cache =
						(struct IwnnSearchCache *)key->dicSet->dic[dicIdx].addDicHeader;
					cache->status |= 1u;
					res = ExtLookupCacheFirst(key, stem, dicIdx);
				}
				if (res <= 0)
					return res;
			}
			res = ExtCacheNextCand(key, stem, dicIdx);
			return res;
		}
		if (phase == 1u) {
			res = IwnnExtSearchFirstCand(key, stem);
			if (res <= 0)
				return res;
		}
		res = IwnnExtSearchNextCand(key, stem);
		if (res <= 0)
			stem->stemOpFlags = 3;
		return res;

	default:
		stem->stemOpFlags = 4;
		return 0;
	}
}

static __attribute__((noinline)) int ExtFillStemMeta(const struct IwnnDicFileHandle *handle,
						     const uint8_t *rec,
						     struct IwnnExtStemMeta *meta,
						     uint8_t opMode, uint32_t candEntryIdx)
{
	const uint8_t *freqSec = (const uint8_t *)handle->sections[10];
	const uint8_t *hdrBytes;
	const uint8_t *hinsiTbl;
	uint16_t packed;
	uint16_t foreIdx;
	uint16_t backIdx;
	uint8_t foreWidth;
	uint8_t backWidth;
	int16_t totalHinsi;

	switch ((int)opMode) {
	case 0:
		meta->baseScore = freqSec[2u * candEntryIdx - 2u] & 0x3Fu;
		break;
	case 1:
		meta->baseScore = freqSec[2u * candEntryIdx - 1u] & 0x3Fu;
		break;
	default:
		break;
	}

	packed = (uint16_t)(((uint16_t)rec[8] << 8) | rec[9]);
	hdrBytes = (const uint8_t *)handle->sections[0];
	hinsiTbl = (const uint8_t *)handle->sections[4];
	if (hdrBytes[75] != 0) {
		foreIdx = (uint16_t)((int)packed >> (16 - (int)hdrBytes[75]));
		meta->foreTblIdx = foreIdx;
	} else {
		foreIdx = 0;
		meta->foreTblIdx = 0;
	}

	foreWidth = hdrBytes[74];
	meta->foreHinsi = ReadExtHinsiVal(hinsiTbl, foreIdx, foreWidth, 0);

	if (hdrBytes[79] != 0) {
		int shift = 16 - (int)hdrBytes[79] - (int)hdrBytes[75];
		backIdx = (uint16_t)(((int)packed >> shift) & (0xFFFF >> (16 - (int)hdrBytes[79])));
		meta->backTblIdx = backIdx;
	} else {
		backIdx = 0;
		meta->backTblIdx = 0;
	}

	totalHinsi = (int16_t)IwnnReadBe16(&hdrBytes[72]);
	backWidth = hdrBytes[78];
	meta->backHinsi = ReadExtHinsiVal(hinsiTbl, backIdx, backWidth,
					  (uint32_t)foreWidth * (uint32_t)totalHinsi);

	meta->candCharLen = (uint16_t)((rec[4] >> 1) & 0x3Fu);
	meta->yomiCharLen = (uint16_t)((rec[0] >> 1) & 0x3Fu);
	return (int)meta->yomiCharLen;
}

int IwnnExtSetStemAttr(const struct IwnnWordStem *src, struct IwnnWord *dst)
{
	uint8_t opMode;
	struct IwnnDicFileHandle *handle;
	const uint32_t *hdrWords;
	uint32_t candTblOff;
	uint32_t relTblOff;
	uint32_t relIdx;
	uint32_t candEntryIdx;
	uint8_t *recPtr;
	struct IwnnExtStemMeta meta;
	uint16_t yomiChar;
	uint16_t candChar;

	if ((src->stemOpFlags & 0x0Fu) == 3u)
		return 0;

	handle = (struct IwnnDicFileHandle *)src->dicData;
	opMode = (src->stemOpFlags >> 4) & 0x0Fu;
	hdrWords = (const uint32_t *)handle->sections[0];
	candTblOff = IwnnSwap32(hdrWords[8]);
	relIdx = src->entryOffset;

	if (opMode == 3u || opMode == 4u) {
		relTblOff = IwnnSwap32(hdrWords[14]);
		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * relIdx - 4u,
					  4u, (void **)&recPtr, 0) < 0) {
			((struct IwnnWordStem *)(uintptr_t)src)->stemOpFlags = 3;
			return 0;
		}
		candEntryIdx = ReadBe24Word(recPtr);
		meta.baseScore = (uint16_t)(int8_t)(recPtr[0] & 0x7Fu);
		if (IwnnExtDicGetCachePtr((struct IwnnDicFileHandle *)src->dicData, 5u,
					  candTblOff + 10u * candEntryIdx - 10u,
					  10u, (void **)&recPtr, 0) < 0) {
			((struct IwnnWordStem *)(uintptr_t)src)->stemOpFlags = 3;
			return 0;
		}
	} else if (opMode == 2u) {
		const uint8_t *relSec = (const uint8_t *)handle->sections[8];
		const uint8_t *relPtr = &relSec[4u * relIdx - 4u];
		meta.baseScore = (uint16_t)(relPtr[0] & 0x3Fu);
		candEntryIdx = ReadBe24Word(relPtr);
		if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * candEntryIdx - 10u,
					  10u, (void **)&recPtr, 0) < 0) {
			((struct IwnnWordStem *)(uintptr_t)src)->stemOpFlags = 3;
			return 0;
		}
	} else {
		candEntryIdx = relIdx;
		meta.baseScore = 0;
		if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * candEntryIdx - 10u,
					  10u, (void **)&recPtr, 0) < 0) {
			((struct IwnnWordStem *)(uintptr_t)src)->stemOpFlags = 3;
			return 0;
		}
	}

	ExtFillStemMeta((const struct IwnnDicFileHandle *)src->dicData, recPtr, &meta,
			opMode, candEntryIdx);
	candChar = (uint16_t)meta.candCharLen;
	yomiChar = (uint16_t)meta.yomiCharLen;
	{
		uint8_t outYomi;
		uint8_t outCand = (uint8_t)yomiChar;
		if (opMode == 0u || opMode == 1u || opMode == 2u) {
			outYomi = (uint8_t)yomiChar & 0x7Fu;
			if (candChar != 0)
				outCand = (uint8_t)candChar;
		} else {
			uint8_t tmp = (uint8_t)candChar;
			if (candChar == 0)
				tmp = (uint8_t)yomiChar;
			outYomi = tmp & 0x7Fu;
		}
		dst->stem.yomiInfo = (uint16_t)((outYomi & 0x7Fu) | (meta.foreHinsi << 7));
		dst->stem.stemInfo = (uint16_t)((outCand & 0x7Fu) | (meta.backHinsi << 7));
	}
	if (opMode == 1u)
		dst->stem.dicScoreLow = src->loc.range.score;
	else
		dst->stem.dicScoreLow = ScaleExtScore(src, meta.baseScore);

	dst->stem.searchLoc = src->searchLoc;
	dst->fzkFlagsLow = 0;
	return 1;
}

int IwnnExtGetCand(struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	int opMode = (int)((stem->stemOpFlags >> 4) & 0x0Fu);
	uint32_t candEntryIdx;
	uint32_t candTblOff;
	uint8_t *recPtr;
	int16_t candChars;
	int16_t outChars;

	if (opMode <= 2 && opMode >= 0) {
		candEntryIdx = stem->entryOffset;
		candTblOff = IwnnSwap32(hdrWords[8]);
		if (opMode > 1) {
			const uint8_t *relSec = (const uint8_t *)handle->sections[8];
			candEntryIdx = ReadBe24Word(&relSec[4u * candEntryIdx - 4u]);
		}
	} else if (opMode == 4) {
		if (IwnnExtDicGetCachePtr(handle, 3u, IwnnSwap32(hdrWords[14]) + 4u * stem->entryOffset - 4u,
					  4u, (void **)&recPtr, 0) < 0)
			return IWNN_MAKE_ERR(0x3D, 0x81);
		candEntryIdx = ReadBe24Word(recPtr);
		handle = (struct IwnnDicFileHandle *)stem->dicData;
		candTblOff = IwnnSwap32(hdrWords[8]);
	} else {
		return IWNN_MAKE_ERR(0x1B, 0x81);
	}

	if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * candEntryIdx - 10u,
				  10u, (void **)&recPtr, 0) < 0)
		return IWNN_MAKE_ERR(0x3D, 0x81);

	candChars = (int16_t)((recPtr[4] >> 1) & 0x3Fu);
	if (candChars == 0)
		candChars = (int16_t)((recPtr[0] >> 1) & 0x3Fu);
	if ((int)maxBytes < 2 * (((uint16_t)candChars + 1) & 0x7FFF))
		return IWNN_MAKE_ERR(0x14, 0x81);

	outChars = (int8_t)ExtDecodeWordString((struct IwnnDicFileHandle *)stem->dicData, recPtr,
					       IwnnSwap32(hdrWords[9]), dst);
	if (outChars < 0)
		return IWNN_MAKE_ERR(0x3D, 0x81);
	return (int)outChars;
}

int IwnnExtGetStroke(struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	int opMode = (int)((stem->stemOpFlags >> 4) & 0x0Fu);
	uint32_t candOff;
	uint8_t *recPtr;
	void *strPtr;
	uint8_t yomiBits;
	uint16_t yomiChars;
	int16_t outLen;

	if (opMode <= 1) {
		if (opMode <= 0 || (stem->yomiInfo & 0x7Fu) == 0)
			return IWNN_MAKE_ERR(0x1B, 0x82);
		candOff = IwnnSwap32(hdrWords[8]) + 10u * stem->entryOffset - 10u;
	} else if (opMode <= 2) {
		const uint8_t *relSec = (const uint8_t *)handle->sections[8];
		uint32_t relOff = 4u * stem->entryOffset - 4u;
		uint32_t idx = ReadBe24Word(relSec + relOff);
		candOff = IwnnSwap32(hdrWords[8]) + 10u * idx - 10u;
	} else if (opMode <= 4) {
		if (IwnnExtDicGetCachePtr(handle, 3u,
					  IwnnSwap32(hdrWords[14]) + 4u * stem->entryOffset - 4u,
					  4u, (void **)&recPtr, 0) < 0)
			return IWNN_MAKE_ERR(0x3D, 0x82);
		handle = (struct IwnnDicFileHandle *)stem->dicData;
		candOff = IwnnSwap32(hdrWords[8]) + 10u * ReadBe24Word(recPtr) - 10u;
	} else {
		return IWNN_MAKE_ERR(0x1B, 0x82);
	}

	if (IwnnExtDicGetCachePtr(handle, 5u, candOff, 10u, (void **)&recPtr, 0) < 0)
		return IWNN_MAKE_ERR(0x3D, 0x82);

	yomiBits = recPtr[0];
	handle = (struct IwnnDicFileHandle *)stem->dicData;
	yomiChars = (uint16_t)((yomiBits >> 1) & 0x3Fu);
	if (2u * ((uint32_t)yomiChars + 1u) <= (uint32_t)maxBytes) {
		const uint32_t *strHdr = (const uint32_t *)handle->sections[0];
		uint32_t copyBytes = yomiBits & 0x7Eu;
		outLen = (int16_t)(maxBytes >> 1);
		if (IwnnExtDicGetCachePtr(handle, 9u,
					  IwnnSwap32(strHdr[9]) + ReadBe24Word(recPtr),
					  copyBytes, &strPtr, 1) >= 0) {
			sce_paf_memcpy(dst, strPtr, copyBytes);
			dst[yomiChars] = 0;
			outLen = (int16_t)yomiChars;
		}
	} else {
		outLen = (int16_t)(maxBytes >> 1);
	}

	if ((int)maxBytes < 2 * (((uint16_t)outLen + 1) & 0x7FFF))
		return IWNN_MAKE_ERR(0x14, 0x82);
	dst[outLen] = 0;
	return (int)outLen;
}

int IwnnExtGetSubWordAttr(void *const *dicDataPtr, struct IwnnWord *word,
			  const int16_t *extra)
{
	struct IwnnDicFileHandle *handle;
	const uint32_t *hdrWords;
	const uint8_t *hdrBytes;
	const uint8_t *hinsiTbl;
	const uint8_t *relSec;
	uint32_t relIdx;
	uint32_t candEntryIdx;
	uint32_t candTblOff;
	uint8_t *recPtr;
	uint8_t foreWidth;
	uint8_t foreBits;
	uint8_t backWidth;
	uint8_t backBits;
	uint16_t foreHinsi;
	uint16_t backHinsi;
	int16_t totalHinsi;
	int16_t score = 0;
	int16_t candChar;
	uint16_t yomiInfo;
	uint16_t stemInfo;
	uint8_t i;

	relIdx = (uint32_t)(uintptr_t)word->stem.addHeader;
	if (relIdx == 0)
		return IWNN_MAKE_ERR(0x19, 0x85);

	handle = (struct IwnnDicFileHandle *)*dicDataPtr;
	hdrWords = (const uint32_t *)handle->sections[0];
	hdrBytes = (const uint8_t *)hdrWords;
	hinsiTbl = (const uint8_t *)handle->sections[4];
	relSec = (const uint8_t *)handle->sections[8];
	candEntryIdx = ReadBe24Word(&relSec[4u * relIdx - 4u]);

	word->stem.entryOffset = candEntryIdx;
	word->stem.matchPos = candEntryIdx;
	word->stem.subOffset = candEntryIdx;

	for (i = 0; i < 4; ++i)
		word->stem.cacheInfo[i] = word->stem.cacheInfo[i + 1];
	word->stem.cacheInfo[4] = 0;

	candTblOff = IwnnSwap32(hdrWords[8]);
	if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * word->stem.entryOffset - 10u,
				  10u, (void **)&recPtr, 0) < 0)
		return IWNN_MAKE_ERR(0x3D, 0x85);

	foreBits = hdrBytes[75];
	foreWidth = hdrBytes[74];
	{
		uint16_t tblIdx = 0;
		if (foreBits != 0) {
			uint16_t packed = (uint16_t)(((uint16_t)recPtr[8] << 8) | recPtr[9]);
			tblIdx = (uint16_t)((int)packed >> (16 - (int)foreBits));
		}
		foreHinsi = ReadExtHinsiVal(hinsiTbl, tblIdx, foreWidth, 0);
	}
	yomiInfo = (uint16_t)((word->stem.yomiInfo & 0x7Fu) | (foreHinsi << 7));
	word->stem.yomiInfo = yomiInfo;

	totalHinsi = (int16_t)IwnnReadBe16(&hdrBytes[72]);
	backBits = hdrBytes[79];
	backWidth = hdrBytes[78];
	{
		uint32_t off = (uint32_t)foreWidth * (uint32_t)(int)totalHinsi;
		if (backBits != 0) {
			uint16_t packed = (uint16_t)(((uint16_t)recPtr[8] << 8) | recPtr[9]);
			int shift = 16 - (int)hdrBytes[75] - (int)backBits;
			uint16_t tblIdx = (uint16_t)(((int)packed >> shift) & (0xFFFF >> (16 - (int)backBits)));
			off += (uint32_t)backWidth * (uint32_t)tblIdx;
		}
		backHinsi = ReadExtHinsiVal(hinsiTbl, 0, backWidth, off);
	}
	stemInfo = (uint16_t)((word->stem.stemInfo & 0x7Fu) | (backHinsi << 7));
	word->stem.stemInfo = stemInfo;

	if ((int16_t)(uint16_t)*extra >= 0)
		score = ((int16_t)(uint16_t)*extra <= 1000) ? (int16_t)(uint16_t)*extra : 1000;
	word->stem.dicScoreLow = (uint16_t)score;

	word->stem.yomiInfo = (uint16_t)((yomiInfo & 0xFF80u) | ((recPtr[0] >> 1) & 0x3Fu));
	candChar = (int16_t)((recPtr[4] >> 1) & 0x3Fu);
	if (candChar == 0)
		candChar = (int16_t)((recPtr[0] >> 1) & 0x3Fu);
	word->fzkFlagsLow = 0;
	word->stem.stemInfo = (uint16_t)((stemInfo & 0xFF80u) | (uint16_t)candChar);
	return 1;
}

int IwnnExtDeleteWord(struct IwnnClassState *state, struct IwnnSearchLoc *loc)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)loc->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	uint8_t *addHdr = (uint8_t *)loc->dicHandle;
	(void)state;

	addHdr[IwnnSwap32(hdrWords[4]) + loc->entryOffset + 59u] = 0x40u;
	return 1;
}

int IwnnExtAddWord(struct IwnnClassState *state, struct IwnnWordStem *stem,
		   const void *wordParam, uint16_t dicIdx)
{
	const struct IwnnLearnAddParam *wp = (const struct IwnnLearnAddParam *)wordParam;
	struct IwnnDicInfo *dicInfo = &state->dicSet.dic[dicIdx];
	uint8_t *addMem = (uint8_t *)(uintptr_t)dicInfo->size;
	struct IwnnDicFileHandle *handle;
	const uint32_t *hdrWords;
	uint8_t *addTarget;
	uint32_t candEntryIdx = 0;

	if (addMem == NULL)
		return 0;
	handle = (struct IwnnDicFileHandle *)dicInfo->handle;
	hdrWords = (const uint32_t *)handle->sections[0];

	if ((struct IwnnDicFileHandle *)stem->dicData == handle && stem->dicHandle != NULL) {
		int opMode = (int)((stem->stemOpFlags >> 4) & 0x0Fu);
		addTarget = (uint8_t *)stem->dicHandle;
		switch (opMode) {
		case 0:
		case 1:
			candEntryIdx = stem->entryOffset;
			break;
		case 2:
		{
			const uint8_t *relSec = (const uint8_t *)handle->sections[8];
			candEntryIdx = ReadBe24Word(&relSec[4u * stem->entryOffset - 4u]);
			break;
		}
		default:
			return 0;
		}
	} else {
		uint32_t blkLo;
		uint32_t blkHi;
		uint32_t lo;
		uint32_t hi;
		int dummyCnt = 0;
		uint16_t matchYomiChars = (uint16_t)(wp->yomiLen - wp->stemLen);
		uint16_t rawCandLen;
		uint16_t matchCandChars;
		uint32_t candTblOff;
		uint32_t idx;

		addTarget = (uint8_t *)(uintptr_t)dicInfo->size;
		if (addTarget == NULL)
			return 0;
		if (IwnnExtLookupYomiBlock(handle, wp->yomi, (int16_t)matchYomiChars, &blkLo, &blkHi) < 0 ||
		    IwnnExtBinarySearchRange(handle, (uint8_t *)(uintptr_t)dicInfo->size, 0, blkLo, blkHi, wp->yomi,
					     (int16_t)matchYomiChars, 0, -1, &lo, &hi, &dummyCnt) < 0)
			return 0;

		rawCandLen = (wp->candLen != 0) ? wp->candLen : wp->yomiLen;
		candTblOff = IwnnSwap32(hdrWords[8]);
		matchCandChars = (uint16_t)(rawCandLen - wp->stemLen);
		candEntryIdx = 0;
		for (idx = lo; idx <= hi; ++idx) {
			uint8_t *recPtr;
			struct IwnnExtStemMeta meta;
			uint16_t recCandChars;

			if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * idx - 10u,
						  10u, (void **)&recPtr, 0) < 0)
				return 0;
			ExtFillStemMeta(handle, recPtr, &meta, 0, idx);
			recCandChars = (meta.candCharLen != 0) ? meta.candCharLen : meta.yomiCharLen;
			if (recCandChars == matchCandChars) {
				struct IwnnWordStem tmpStem;
				uint16_t candBuf[42];

				tmpStem.dicData = handle;
				tmpStem.entryOffset = idx;
				tmpStem.stemOpFlags = 0;
				if (IwnnExtGetCand(&tmpStem, candBuf, 82u) >= 0 &&
				    IwnnStrNCmp(wp->cand, candBuf, (int16_t)recCandChars) == 0 &&
				    wp->yomiHinsi == meta.foreHinsi &&
				    wp->stemHinsi == meta.backHinsi) {
					candEntryIdx = idx;
					break;
				}
			}
		}
	}

	if (addTarget != NULL && candEntryIdx != 0) {
		const uint32_t *addWords = (const uint32_t *)(void *)addTarget;
		uint8_t *freqPtr = addTarget + IwnnSwap32(hdrWords[4]);
		int curFreq;
		uint8_t *slotByte;

		if (IwnnSwap32(addWords[28]) < candEntryIdx)
			return IWNN_MAKE_ERR(0x14, 0x8C);
		slotByte = &freqPtr[candEntryIdx + 59u];
		curFreq = (int)(*slotByte & 0x3Fu);
		if (curFreq < 63) {
			uint8_t seed = (uint8_t)(((37 * (int)state->hdr.searchCounter) % 251) + 1);
			state->hdr.searchCounter = seed;
			if (((int)seed % 63) >= curFreq)
				++curFreq;
		}
		if (curFreq < 5) {
			const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];
			if ((candFreqTbl[2u * candEntryIdx - 1u] & 0xC0u) == 0 ||
			    (*slotByte & 0x40u) != 0)
				*slotByte = (uint8_t)((*slotByte & 0xC0u) | curFreq);
			else
				*slotByte = (uint8_t)(curFreq | 0x80u);
		} else {
			*slotByte = (uint8_t)(curFreq | 0x80u);
		}
		if (curFreq >= 63)
			addTarget[24] |= 0x80u;
	}
	return 0;
}

int IwnnExtClearCache(struct IwnnClassState *state, void *handle, void *addMem)
{
	uint8_t *addBytes = (uint8_t *)addMem;
	const struct IwnnDicFileHandle *fh;
	const uint32_t *hdrWords;
	const uint32_t *addWords;
	uint32_t count;
	uint8_t *freqPtr;
	uint32_t i;
	(void)state;

	if ((addBytes[24] & 0x80u) == 0)
		return 0;

	fh = (const struct IwnnDicFileHandle *)handle;
	hdrWords = (const uint32_t *)fh->sections[0];
	addWords = (const uint32_t *)addMem;
	count = IwnnSwap32(addWords[5]);
	freqPtr = addBytes + IwnnSwap32(hdrWords[4]) + 60u;
	for (i = 0; i < count; ++i) {
		uint8_t v = freqPtr[i];
		int f = (int)(v & 0x3Fu);
		if (f > 0 || (f == 0 && (v & 0xC0u) != 0)) {
			int half = f / 2;
			if (half >= 5)
				freqPtr[i] = (uint8_t)((v & 0xC0u) | ((uint8_t)f >> 1));
			else
				freqPtr[i] = (uint8_t)(half | 0x40);
		}
	}
	addBytes[24] = 0;
	return 1;
}

int IwnnExtGetSubInfo(struct IwnnClassState *state, struct IwnnWordStem *stem,
		      uint8_t idx, uint16_t *dst, uint32_t maxBytes)
{
	uint8_t opMode = (stem->stemOpFlags >> 4) & 0x0Fu;
	const struct IwnnSearchLoc *loc = &stem->searchLoc;
	const uint32_t *subHdr;
	const uint8_t *subBytes;
	uint32_t entryIdx;
	const uint8_t *recPtr;
	uint32_t rawLen;
	uint32_t reqBytes;
	uint32_t charCount;
	uint8_t *relPtr = NULL;
	(void)state;

	switch (opMode) {
	case 0:
	case 1:
		entryIdx = stem->entryOffset;
		subHdr = (const uint32_t *)loc->addInfo[idx];
		break;
	case 2:
	{
		struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
		const uint8_t *relSec = (const uint8_t *)handle->sections[8];
		entryIdx = ReadBe24Word(&relSec[4u * stem->entryOffset - 4u]);
		subHdr = (const uint32_t *)loc->addInfo[idx];
		break;
	}
	case 3:
	case 4:
	{
		struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
		const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
		if (IwnnExtDicGetCachePtr(handle, 3u, IwnnSwap32(hdrWords[14]) + 4u * stem->entryOffset - 4u,
					  4u, (void **)&relPtr, 0) < 0)
			return IWNN_MAKE_ERR(0x1B, 0x98);
		entryIdx = ReadBe24Word(relPtr);
		subHdr = (const uint32_t *)loc->addInfo[idx];
		break;
	}
	default:
		return IWNN_MAKE_ERR(0x1B, 0x98);
	}

	subBytes = (const uint8_t *)subHdr;
	recPtr = &subBytes[IwnnSwap32(subHdr[4]) + 6u * entryIdx];
	rawLen = ((uint32_t)recPtr[-6] << 8) | (uint32_t)recPtr[-5];
	charCount = (rawLen >> 1) & 0xFFFFu;
	reqBytes = charCount * 2u;

	if (maxBytes < reqBytes + 2u)
		return IWNN_MAKE_ERR(0x14, 0x98);
	if (idx == 0 && (IwnnSwap32(subHdr[9]) & 0x80u) != 0 && charCount > 40u)
		return IWNN_MAKE_ERR(0x14, 0x98);

	sce_paf_memcpy(dst, &subBytes[IwnnSwap32(subHdr[6]) + IwnnSwap32(*(const uint32_t *)(const void *)(recPtr - 4))],
		       (uint16_t)reqBytes);
	dst[reqBytes >> 1] = 0;
	return (int)charCount;
}
