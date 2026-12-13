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
	return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[2];
}

static uint16_t ScaleExtScore(const struct IwnnWordStem *stem, int rawScore)
{
	int16_t minS = (int16_t)stem->loc.range.minScore;
	int16_t maxS = (int16_t)stem->yomiInfo;
	int16_t clamped = (int16_t)stem->stemInfo;
	int16_t scaled = (int16_t)((rawScore * ((int32_t)maxS - (int32_t)minS)) / 100 +
				   (int32_t)minS);

	if (scaled >= clamped) {
		if (scaled > maxS)
			clamped = maxS;
		else
			clamped = scaled;
	}
	return (uint16_t)clamped;
}

static int IsExtSurrogateChar(const uint16_t *p)
{
	uint8_t hiByte = (uint8_t)(*p & 0xFFu);
	const uint8_t *raw = (const uint8_t *)p;
	(void)hiByte;

	return (raw[0] >= 0xD8u && raw[0] <= 0xDBu && p[1] != 0) ? 2 : 1;
}

static int IsExtSurrogateUpperBound(const uint16_t *p)
{
	const uint8_t *raw = (const uint8_t *)p;
	uint8_t b = raw[0];

	if (b >= 0xD8u && b <= 0xDBu && p[1] != 0)
		return 2;
	return 1;
}

static uint16_t ReadExtHinsiVal(const uint8_t *hinsiTbl, uint32_t tblIdx, uint8_t entryWidth,
				uint32_t baseOffsetBytes)
{
	const uint8_t *p = &hinsiTbl[baseOffsetBytes + (uint32_t)entryWidth * tblIdx];

	if (entryWidth == 2u)
		return IwnnReadBe16(p);
	return p[0];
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
		tblIdx = (uint16_t)(packed >> (16u - bits));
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
		tblIdx = (uint16_t)((packed >> shift) & (0xFFFFu >> (16u - backBits)));
	}
	return ReadExtHinsiVal(hinsiTbl, tblIdx, backWidth, (uint32_t)foreWidth * (uint32_t)totalHinsi);
}

static uint32_t IwnnExtReadSubWordAttrVal(const struct IwnnDicFileHandle *handle, uint32_t entryIdx)
{
	const uint32_t *hdrWords;
	const uint8_t *idxSec;
	const uint8_t *attrSec;
	uint32_t idxWidth;
	uint32_t attrCount;
	uint32_t attrWidth;
	uint32_t rawAttrIdx = 0;
	uint32_t i;
	uint32_t val = 0;
	uint8_t buf[4];

	if (handle->dicType != 327680u)
		return 0;

	hdrWords = (const uint32_t *)handle->sections[0];
	idxSec = (const uint8_t *)handle->sections[7];
	attrSec = (const uint8_t *)handle->sections[6];
	idxWidth = IwnnSwap32(hdrWords[16]);
	attrCount = IwnnSwap32(hdrWords[26]);
	attrWidth = IwnnSwap32(hdrWords[27]);

	if (idxSec == NULL || idxWidth == 0 || attrSec == NULL || attrWidth == 0 || attrCount == 0)
		return 0;

	{
		const uint8_t *p = &idxSec[(entryIdx - 1u) * idxWidth];
		for (i = 0; i < idxWidth; ++i)
			rawAttrIdx = (rawAttrIdx << 8) | p[i];
	}
	if (rawAttrIdx == 0)
		return 0;

	buf[0] = 0;
	buf[1] = 0;
	buf[2] = 0;
	buf[3] = 0;
	{
		const uint8_t *src = &attrSec[(rawAttrIdx - 1u) * attrWidth];
		for (i = 0; i < attrWidth && i < 4u; ++i)
			buf[i] = src[i];
	}
	sce_paf_memcpy(&val, buf, 4u);
	return val;
}

static int IwnnExtEvalCandScore(struct IwnnClassState *state, uint32_t entryIdx,
				int16_t baseScore, struct IwnnWordStem *stem,
				uint8_t *outRelationHit, uint16_t dicIdx)
{
	const struct IwnnDicFileHandle *handle = (const struct IwnnDicFileHandle *)stem->dicData;
	const uint8_t *addHdr = (const uint8_t *)stem->dicHandle;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	int score = (int)baseScore;
	uint32_t attrWord;

	if (addHdr != NULL) {
		const uint8_t *freqBytes = addHdr + IwnnSwap32(hdrWords[4]) + 60u;
		score = (int)baseScore + (int)(freqBytes[entryIdx - 1u] & 0x3Fu);
		if (score > 100)
			score = 100;
	}

	if (outRelationHit != NULL) {
		*outRelationHit = 0;
		if (state->arena.conv.learn.ringCount != 0 &&
		    (state->searchOpt.opt.mode & 0x200u) != 0) {
			uint32_t lo = state->arena.conv.learn.activeSlots[dicIdx].stemHash;
			uint32_t hi = state->arena.conv.learn.activeSlots[dicIdx].yomiHash;
			const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];

			if (lo != 0 && hi != 0 && (candFreqTbl[2u * entryIdx - 2u] & 0x80u) != 0) {
				const uint8_t *relSec = (const uint8_t *)handle->sections[8];
				while (lo <= hi) {
					uint32_t mid = (lo + hi) >> 1;
					const uint8_t *relRec = &relSec[4u * mid - 4u];
					uint32_t relEntry = ReadBe24(&relRec[1]);
					if (relEntry == entryIdx) {
						*outRelationHit = 1;
						score += (int)(relRec[0] & 0x3Fu);
						break;
					}
					if (relEntry <= entryIdx)
						lo = mid + 1u;
					else
						hi = mid - 1u;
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
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	const uint8_t *relIdxSec = (const uint8_t *)handle->sections[2];
	const uint8_t *relSec = (const uint8_t *)handle->sections[8];
	const uint16_t *targetYomi;
	const uint16_t *targetCand;
	uint32_t candTblOff = IwnnSwap32(hdrWords[8]);
	uint32_t strTblOff = IwnnSwap32(hdrWords[9]);
	uint32_t relCount = IwnnSwap32(hdrWords[23]);
	uint32_t lo;
	uint32_t hi;
	uint32_t matchedIdx = 0;

	if (key->operation == 1u) {
		struct IwnnLearnEntry *hist;
		if (state->arena.conv.learn.ringCount == 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		hist = IwnnLearnGetHistory(state, 0);
		targetYomi = hist->yomi;
		targetCand = hist->stem;
	} else if (key->operation == 2u) {
		if (key->reading == NULL || key->kanji == NULL || key->readingLen == 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		targetYomi = key->reading;
		targetCand = key->kanji;
	} else {
		stem->stemOpFlags = 4;
		return 0;
	}

	if (relCount == 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	lo = 1u;
	hi = relCount;
	while (lo <= hi) {
		uint32_t mid = lo + ((hi - lo) >> 1);
		const uint8_t *relIdxRec = &relIdxSec[6u * mid - 6u];
		uint32_t recIdx = ReadBe24(relIdxRec);
		uint8_t *recBytes = NULL;
		void *strPtr = NULL;
		uint16_t yomiBuf[41];
		uint16_t candBuf[41];
		const uint16_t *cmpCand;
		uint16_t yomiChars;
		uint16_t candChars;
		int cmp;

		if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * recIdx - 10u,
					  10u, (void **)&recBytes) < 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		yomiChars = (uint16_t)((recBytes[0] >> 1) & 0x3Fu);
		if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24(&recBytes[1]),
					  recBytes[0] & 0x7Eu, &strPtr) < 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (yomiChars > 0)
			sce_paf_memcpy(yomiBuf, strPtr, 2u * yomiChars);
		yomiBuf[yomiChars] = 0;

		candChars = (uint16_t)((recBytes[4] >> 1) & 0x3Fu);
		if (candChars != 0) {
			void *candPtr = NULL;
			if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24(&recBytes[5]),
						  recBytes[4] & 0x7Eu, &candPtr) < 0) {
				stem->stemOpFlags = 4;
				return 0;
			}
			sce_paf_memcpy(candBuf, candPtr, 2u * candChars);
			candBuf[candChars] = 0;
			cmpCand = candBuf;
		} else if ((recBytes[4] & 0x80u) != 0) {
			IwnnHiraganaToKatakana(yomiBuf, candBuf, yomiChars);
			cmpCand = candBuf;
		} else {
			cmpCand = yomiBuf;
		}

		cmp = IwnnStrCmp(targetYomi, yomiBuf);
		if (cmp == 0)
			cmp = IwnnStrCmp(targetCand, cmpCand);
		if (cmp > 0) {
			lo = mid + 1u;
		} else if (cmp < 0) {
			hi = mid - 1u;
		} else {
			matchedIdx = mid;
			hi = mid - 1u;
		}
	}

	if (matchedIdx == 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	{
		const uint8_t *hitRec = &relIdxSec[6u * matchedIdx - 6u];
		uint32_t relStart = ReadBe24(&hitRec[3]);
		uint32_t relCur = relStart;
		uint32_t relEnd = relStart;
		uint32_t bestPos = 0;
		uint32_t bestEntry = 0;
		int bestScore = -10000;
		const uint8_t *rp = &relSec[4u * relStart - 4u];
		uint32_t candEntry = ReadBe24(&rp[1]);
		uint8_t dummyHit = 0;

		while (candEntry != 0) {
			relEnd = relCur;
			if ((rp[0] & 0x40u) != 0) {
				int sc = IwnnExtEvalCandScore(state, candEntry, (int16_t)(rp[0] & 0x3Fu),
							      stem, &dummyHit, dicIdx);
				if (sc > bestScore) {
					bestScore = sc;
					bestPos = relCur;
					bestEntry = candEntry;
				}
			}
			rp += 4;
			++relCur;
			candEntry = ReadBe24(&rp[1]);
		}

		if (bestScore == -10000) {
			stem->stemOpFlags = 3;
			return 0;
		}

		stem->entryOffset = bestPos;
		stem->wordId = IwnnExtReadSubWordAttrVal(handle, bestEntry);
		stem->matchPos = relStart;
		stem->subOffset = relEnd;
		stem->loc.range.score = ScaleExtScore(stem, bestScore);
		return 1;
	}
}

static int IwnnExtLookupYomiBlock(const struct IwnnDicFileHandle *handle, const uint16_t *yomi,
				  int16_t charCount, uint32_t *outStart, uint32_t *outEnd)
{
	int16_t targetBytes = (int16_t)(2 * charCount);
	const uint8_t *blkBase = (const uint8_t *)handle->sections[1];
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	int blkCount = (int)IwnnSwap32(hdrWords[22]);
	int blkIdx = 1;
	const uint8_t *curBlk = blkBase;
	const uint8_t *yomiBytes = (const uint8_t *)yomi;
	int matchedBytes = 0;
	int tblLoOff = 0;
	int tblHiOff = 1024;
	uint32_t startOff;
	uint32_t endOff;

	if (blkCount < 1) {
		curBlk = &blkBase[1032 * (blkCount - 1)];
		if (IwnnReadBe32(curBlk) != 0)
			return -1;
		matchedBytes = 1;
		yomiBytes = (const uint8_t *)(uintptr_t)1;
	} else {
		int cmp = -1;
		while (blkIdx <= blkCount) {
			const uint8_t *hdrStr = curBlk;
			const uint8_t *probeStr = yomiBytes;
			uint8_t hc = *hdrStr;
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
			yomiBytes = probeStr;
			if (cmp != 1)
				break;
			++blkIdx;
			if (blkIdx <= blkCount)
				curBlk += 1032;
		}
		if (cmp == 1)
			return -1;
	}

	if (matchedBytes < targetBytes) {
		uint8_t byteVal = *yomiBytes;
		matchedBytes = (int16_t)(matchedBytes + 1);
		tblLoOff = 4 * (int)byteVal;
		tblHiOff = 4 * ((int)byteVal + 1);
	}
	startOff = IwnnReadBe32(&curBlk[tblLoOff + 4]);
	endOff = IwnnReadBe32(&curBlk[tblHiOff + 4]);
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
								  10u, (void **)&rec) < 0)
						return -1;
					if ((int16_t)((rec[0] >> 1) & 0x3Fu) <= (int16_t)prefixSkip) {
						scanLo = mid + 1u;
					} else {
						int cmp;
						if (IwnnExtDicGetCachePtr(
							    handle, 9u,
							    strTblOff + ReadBe24(&rec[1]) +
								    (uint32_t)(2 * (int16_t)prefixSkip),
							    (uint32_t)(2 * stepChars), &strPtr) < 0)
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
								  10u, (void **)&rec) < 0)
						return -1;
					if ((int16_t)((rec[0] >> 1) & 0x3Fu) <= (int16_t)prefixSkip) {
						scanHi = mid - 1u;
					} else {
						int cmp;
						if (IwnnExtDicGetCachePtr(
							    handle, 9u,
							    strTblOff + ReadBe24(&rec[1]) +
								    (uint32_t)(2 * (int16_t)prefixSkip),
							    (uint32_t)(2 * stepChars), &strPtr) < 0)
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
						  10u, (void **)&rec) < 0)
				return -1;
			rawHead = rec[0];
			recChars = (uint16_t)((rawHead >> 1) & 0x3Fu);
			recBytes = (uint32_t)(rawHead & 0x7Eu);
			if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24(&rec[1]),
						  recBytes, (void **)&strPtr) < 0)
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
							  10u, (void **)&rec) >= 0 &&
				    ((rec[0] >> 1) & 0x3Fu) >= (uint16_t)yomiCharLen &&
				    IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24(&rec[1]),
							  (uint32_t)(2 * (uint16_t)yomiCharLen),
							  &strPtr) >= 0 &&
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
							  10u, (void **)&rec) < 0)
					return -1;
				rawHead = rec[0];
				recChars = (uint16_t)((rawHead >> 1) & 0x3Fu);
				recBytes = (uint32_t)(rawHead & 0x7Eu);
				if (IwnnExtDicGetCachePtr(
					    handle, 9u,
					    strTblOff + ReadBe24(&rec[1]) + (int16_t)matchStartOff,
					    recBytes, (void **)&strPtr) < 0)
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
	uint8_t hiFreq = candFreqTbl[2u * entryIdx - 1u];

	if (addFreq != NULL) {
		uint8_t af = addFreq[entryIdx - 1u];
		if ((af & 0x40u) != 0)
			return 0;
		if ((af & 0x80u) != 0)
			return 1;
	}

	if ((keyStatus & 0x80u) != 0)
		return (hiFreq & 0xC0u) != 0;

	if (minLen == 1 && (hiFreq & 0xC0u) == 0x40u)
		return 1;
	if (minLen == 2 && (hiFreq & 0xC0u) != 0xC0u && (hiFreq & 0xC0u) != 0)
		return 1;
	if (minLen >= 3 && (hiFreq & 0xC0u) != 0)
		return 1;
	return 0;
}

static int IwnnExtSearchFirstWord(struct IwnnClassState *state,
				  const struct IwnnSearchKey *key,
				  struct IwnnWordStem *stem, uint16_t dicIdx)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	const uint8_t *addHdr = (const uint8_t *)stem->dicHandle;
	const uint8_t *addFreq = (addHdr != NULL) ? (addHdr + IwnnSwap32(hdrWords[4]) + 60u) : NULL;
	const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];
	int16_t yomiLen = (int16_t)key->readingLen;
	uint32_t startIdx = 1u;
	uint32_t endIdx;
	int filterCnt = 3;
	uint32_t bestIdx = 0;
	int bestScore = -10000;
	uint8_t op = key->operation;

	if (yomiLen <= 0) {
		endIdx = IwnnSwap32(hdrWords[20]);
	} else {
		uint32_t blkLo = 0;
		uint32_t blkHi = 0;
		int srchErr;

		if (IwnnExtLookupYomiBlock(handle, key->reading, yomiLen, &blkLo, &blkHi) < 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (op == 1u && state->arena.conv.learn.ringCount != 0 &&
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

		srchErr = IwnnExtBinarySearchRange(handle, addHdr, op, blkLo, blkHi,
						   key->reading, yomiLen, 0, -1,
						   &startIdx, &endIdx, &filterCnt);
		if (srchErr < 0) {
			if (op != 0)
				stem->stemOpFlags = 4;
			else
				stem->stemOpFlags = (srchErr == -2) ? 3u : 4u;
			return 0;
		}
	}

	if (op == 0) {
		uint32_t idx;
		int found = 0;
		for (idx = startIdx; idx <= endIdx; ++idx) {
			uint8_t flags = candFreqTbl[2u * idx - 2u];
			if ((flags & 0x40u) != 0) {
				bestIdx = idx;
				bestScore = (int)(flags & 0x3Fu);
				found = 1;
				break;
			}
		}
		if (!found) {
			stem->stemOpFlags = 3;
			return 0;
		}
	} else if (op == 1u) {
		if (key->mode != 0) {
			uint32_t idx;
			int found = 0;
			for (idx = startIdx; idx <= endIdx; ++idx) {
				if (ExtCheckModeFreqMask(addFreq, candFreqTbl, idx,
							 key->statusByte, filterCnt)) {
					bestIdx = idx;
					bestScore = (int)(candFreqTbl[2u * idx - 1u] & 0x3Fu);
					found = 1;
					break;
				}
			}
			if (!found) {
				stem->stemOpFlags = 4;
				return 0;
			}
		} else {
			int minLen = (int)state->searchOpt.opt.minLen;
			uint32_t idx;
			int found = 0;
			if (filterCnt > minLen)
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
						state->activeDicMask[dicIdx] = (relHit == 1u) ? 1u : 0u;
						found = 1;
					}
				}
			}
			if (!found) {
				stem->stemOpFlags = 4;
				return 0;
			}
		}
	} else {
		stem->stemOpFlags = 4;
		return 0;
	}

	stem->entryOffset = bestIdx;
	stem->wordId = IwnnExtReadSubWordAttrVal(handle, bestIdx);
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
	uint16_t curPrefixLen = prefixChars;
	uint32_t curEntry = entryIdx;
	uint16_t segCount = 1u;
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
			const uint8_t *relIdxRec = &relIdxSec[6u * mid - 6u];
			uint32_t recEntry = ReadBe24(relIdxRec);

			if (recEntry == curEntry) {
				relStart = ReadBe24(&relIdxRec[3]);
				break;
			}
			{
				uint8_t *rec = NULL;
				void *strPtr = NULL;
				uint16_t recChars;
				uint32_t cmpBytes;
				int diff;

				if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * recEntry - 10u,
							  10u, (void **)&rec) < 0)
					return 0;
				recChars = (uint16_t)((rec[0] >> 1) & 0x3Fu);
				if (recChars == curPrefixLen && recEntry == curEntry) {
					relStart = ReadBe24(&relIdxRec[3]);
					break;
				}
				if (recChars >= curPrefixLen) {
					if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24(&rec[1]),
								  (uint32_t)(2 * (int16_t)curPrefixLen), &strPtr) < 0)
						return 0;
					diff = (int16_t)sce_paf_memcmp(strPtr, curCand, 2u * curPrefixLen);
					if (diff < 0)
						lo = mid + 1u;
					else
						hi = mid - 1u;
				} else {
					cmpBytes = (uint32_t)(2 * (int16_t)recChars);
					if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24(&rec[1]),
								  cmpBytes, &strPtr) < 0)
						return 0;
					diff = sce_paf_memcmp(strPtr, curCand, cmpBytes);
					if (diff <= 0)
						lo = mid + 1u;
					else
						hi = mid - 1u;
				}
			}
		}

		if (relStart == 0) {
			uint32_t scan;
			for (scan = lo; scan < relCount; ++scan) {
				const uint8_t *relIdxRec = &relIdxSec[6u * scan - 6u];
				uint32_t recEntry = ReadBe24(relIdxRec);
				uint8_t *rec = NULL;
				if (recEntry == curEntry) {
					relStart = ReadBe24(&relIdxRec[3]);
					break;
				}
				if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * recEntry - 10u,
							  10u, (void **)&rec) < 0)
					return 0;
				if (((rec[0] >> 1) & 0x3Fu) != curPrefixLen)
					break;
			}
		}

		if (relStart == 0)
			break;

		curCand += curPrefixLen;
		{
			uint32_t relPos = relStart;
			const uint8_t *rp = &relSec[4u * relStart - 4u];
			uint32_t candEntry = ReadBe24(&rp[1]);
			uint16_t bestChars = 0;
			int bestSubScore = -10000;
			uint32_t bestNextEntry = 0;
			uint32_t bestRelIdx = 0;

			while (candEntry != 0) {
				if ((rp[0] & 0x80u) != 0) {
					uint8_t *rec = NULL;
					void *strPtr = NULL;
					uint16_t recChars;
					if (IwnnExtDicGetCachePtr(handle, 5u,
								  candTblOff + 10u * candEntry - 10u,
								  10u, (void **)&rec) < 0)
						return 0;
					recChars = (uint16_t)((rec[0] >> 1) & 0x3Fu);
					if (remCandLen >= recChars) {
						if (IwnnExtDicGetCachePtr(
							    handle, 9u, strTblOff + ReadBe24(&rec[1]),
							    2u * (uint32_t)recChars, &strPtr) < 0)
							return 0;
						if (sce_paf_memcmp(curCand, strPtr,
								   2u * (recChars & 0x7FFFu)) == 0) {
							int sc = (int)(rp[0] & 0x3Fu);
							if (bestChars < recChars ||
							    (bestChars == recChars && bestSubScore < sc)) {
								bestChars = recChars;
								bestSubScore = sc;
								bestNextEntry = candEntry;
								bestRelIdx = relPos;
								if (remCandLen == recChars)
									break;
							}
						}
					}
				}
				rp += 4;
				++relPos;
				candEntry = ReadBe24(&rp[1]);
			}

			if (bestNextEntry == 0)
				break;
			if (segCount == 1u)
				stem->addHeader = (void *)(uintptr_t)bestRelIdx;
			else if (segCount >= 2u && segCount <= 5u)
				stem->entryData[segCount - 2u] = bestRelIdx;
			++segCount;
			curEntry = bestNextEntry;
			curPrefixLen = bestChars;
			remCandLen = (uint16_t)sce_paf_wcslen((const wchar_t *)&curCand[(int16_t)bestChars]);
			if (remCandLen == 0)
				break;
		}
	}

	if ((int16_t)segCount > 1)
		stem->depth = (uint8_t)(16u * segCount);
	return (int)(int16_t)segCount;
}

static int ExtDecodeWordString(struct IwnnDicFileHandle *handle, const uint8_t *rec,
			       uint32_t strTblOff, uint16_t *dst)
{
	uint8_t candBits = rec[4];
	uint16_t candChars = (uint16_t)((candBits >> 1) & 0x3Fu);

	if (candChars != 0) {
		void *strPtr = NULL;
		if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24(&rec[5]),
					  candBits & 0x7Eu, &strPtr) < 0)
			return -1;
		sce_paf_memcpy(dst, strPtr, 2u * candChars);
		dst[candChars] = 0;
		return (int)(int8_t)candChars;
	}

	{
		uint8_t yomiBits = rec[0];
		uint16_t yomiChars = (uint16_t)((yomiBits >> 1) & 0x3Fu);
		uint32_t yomiBytes = (uint32_t)(yomiBits & 0x7Eu);
		void *strPtr = NULL;
		uint16_t tmpBuf[42];

		if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24(&rec[1]),
					  yomiBytes, &strPtr) < 0)
			return -1;

		if ((candBits & 0x80u) == 0) {
			if (yomiChars != 0)
				sce_paf_memcpy(dst, strPtr, 2u * yomiChars);
			dst[yomiChars] = 0;
		} else {
			if (yomiChars != 0)
				sce_paf_memcpy(tmpBuf, strPtr, 2u * yomiChars);
			tmpBuf[yomiChars] = 0;
			IwnnHiraganaToKatakana(tmpBuf, dst, yomiChars);
			dst[yomiChars] = 0;
		}
		return (int)(int8_t)yomiChars;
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

	if (relStart == 0 || relEnd == 0 || relEnd < relStart) {
		*outLo = 0;
		*outHi = 0;
		return -1;
	}

	if (key->operation == 4u) {
		while (remChars > 0) {
			int step = IsExtSurrogateUpperBound(curStr);
			uint32_t sLo = lo;
			uint32_t sHi = hi;
			int foundLo = 0;
			int foundHi = 0;
			uint32_t newLo = lo;
			uint32_t newHi = hi;

			while (sLo <= sHi) {
				uint32_t mid = sLo + ((sHi - sLo) >> 1);
				uint8_t *relPtr = NULL;
				uint8_t *recPtr = NULL;
				uint16_t decBuf[42];
				int decLen;

				if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * mid - 4u,
							  4u, (void **)&relPtr) < 0 ||
				    IwnnExtDicGetCachePtr(handle, 5u,
							  candTblOff + 10u * ReadBe24(&relPtr[1]) - 10u,
							  10u, (void **)&recPtr) < 0)
					return -1;
				decLen = ExtDecodeWordString(handle, recPtr, strTblOff, decBuf);
				if (decLen < 0)
					return -1;
				if (decLen <= (int16_t)curMatched) {
					sLo = mid + 1u;
				} else {
					int cmp = IwnnStrNCmp(curStr, &decBuf[(int16_t)curMatched],
							      (int16_t)step);
					if (cmp < 0) {
						sHi = mid - 1u;
					} else if (cmp > 0) {
						sLo = mid + 1u;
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
				uint8_t *relPtr = NULL;
				uint8_t *recPtr = NULL;
				uint16_t decBuf[42];
				int decLen;

				if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * mid - 4u,
							  4u, (void **)&relPtr) < 0 ||
				    IwnnExtDicGetCachePtr(handle, 5u,
							  candTblOff + 10u * ReadBe24(&relPtr[1]) - 10u,
							  10u, (void **)&recPtr) < 0)
					return -1;
				decLen = ExtDecodeWordString(handle, recPtr, strTblOff, decBuf);
				if (decLen < 0)
					return -1;
				if (decLen <= (int16_t)curMatched) {
					sHi = mid - 1u;
				} else {
					int cmp = IwnnStrNCmp(curStr, &decBuf[(int16_t)curMatched],
							      (int16_t)step);
					if (cmp < 0) {
						sHi = mid - 1u;
					} else if (cmp > 0) {
						sLo = mid + 1u;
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
		}
		*outLo = lo;
		*outHi = hi;
		return (int)(int16_t)curMatched;
	}

	{
		uint32_t exactFirst = 0;
		uint32_t boundLo = 0;
		uint32_t boundHi = relEnd;
		int seenPrefix = 0;
		uint16_t tailLen = (uint16_t)(kanjiChars - 1u);

		while (lo <= hi) {
			uint32_t mid = lo + ((hi - lo) >> 1);
			uint8_t *relPtr = NULL;
			uint8_t *recPtr = NULL;
			uint16_t decBuf[42];
			int decLen;
			const uint8_t *kBytes = (const uint8_t *)kanji;
			const uint8_t *dBytes = (const uint8_t *)decBuf;
			uint16_t ka;
			uint16_t kb;
			int16_t diff;

			if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * mid - 4u,
						  4u, (void **)&relPtr) < 0 ||
			    IwnnExtDicGetCachePtr(handle, 5u,
						  candTblOff + 10u * ReadBe24(&relPtr[1]) - 10u,
						  10u, (void **)&recPtr) < 0)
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
							exactFirst = mid;
							if (mid > boundLo) {
								boundLo = mid;
								boundHi = hi;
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
				uint8_t *relPtr = NULL;
				uint8_t *recPtr = NULL;
				uint16_t decBuf[42];
				if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * lo - 4u,
							  4u, (void **)&relPtr) >= 0 &&
				    IwnnExtDicGetCachePtr(
					    handle, 5u,
					    candTblOff + 10u * ReadBe24(&relPtr[1]) - 10u,
					    10u, (void **)&recPtr) >= 0 &&
				    ExtDecodeWordString(handle, recPtr, strTblOff, decBuf) >=
					    (int)kanjiChars &&
				    IwnnStrNCmp(kanji, decBuf, (int16_t)kanjiChars) == 0) {
					return -2;
				}
			}
			return -1;
		}

		lo = exactFirst;
		if (boundLo == boundHi) {
			*outLo = exactFirst;
			*outHi = boundLo;
			return (int)(int16_t)kanjiChars;
		}

		{
			uint32_t sLo = boundLo;
			uint32_t sHi = boundHi;
			uint32_t foundEnd = 0;

			while (sLo <= sHi) {
				uint32_t mid = sLo + ((sHi - sLo) >> 1);
				uint8_t *relPtr = NULL;
				uint8_t *recPtr = NULL;
				uint16_t decBuf[42];
				int decLen;
				const uint8_t *kBytes = (const uint8_t *)kanji;
				const uint8_t *dBytes = (const uint8_t *)decBuf;
				uint16_t ka;
				uint16_t kb;
				int16_t diff;

				if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * mid - 4u,
							  4u, (void **)&relPtr) < 0 ||
				    IwnnExtDicGetCachePtr(
					    handle, 5u,
					    candTblOff + 10u * ReadBe24(&relPtr[1]) - 10u,
					    10u, (void **)&recPtr) < 0)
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
								foundEnd = mid;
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
			if (foundEnd == 0)
				return -1;
			*outLo = lo;
			*outHi = foundEnd;
			return (int)(int16_t)kanjiChars;
		}
	}
}

static int IwnnExtSearchFirstCand(struct IwnnClassState *state,
				  const struct IwnnSearchKey *key,
				  struct IwnnWordStem *stem, uint16_t dicIdx)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	const uint8_t *addHdr = (const uint8_t *)stem->dicHandle;
	const uint8_t *addFreq = (addHdr != NULL) ? (addHdr + IwnnSwap32(hdrWords[4]) + 60u) : NULL;
	uint32_t relTblOff = IwnnSwap32(hdrWords[14]);
	uint32_t startIdx = 1u;
	uint32_t endIdx;
	uint32_t bestIdx = 0;
	int bestScore = -10000;
	int found = 0;

	if (key->operation != 3u && key->operation != 4u) {
		stem->stemOpFlags = 4;
		return 0;
	}

	if (key->readingLen != 0) {
		int err = IwnnExtSearchRelationBinaryRange(
			handle, key, key->reading, key->readingLen,
			1u, IwnnSwap32(hdrWords[24]), 0, &startIdx, &endIdx);
		if (err < 0) {
			stem->stemOpFlags = (key->operation == 3u && err == -2) ? 3u : 4u;
			return 0;
		}
	} else {
		endIdx = IwnnSwap32(hdrWords[24]);
		if (endIdx == 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
	}

	if (key->mode != 0 || key->operation != 4u) {
		uint8_t *relPtr = NULL;
		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * startIdx - 4u,
					  4u, (void **)&relPtr) < 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		bestIdx = startIdx;
		bestScore = (int)(relPtr[0] & 0x7Fu);
		found = 1;
	} else {
		uint32_t idx;
		for (idx = startIdx; idx <= endIdx; ++idx) {
			uint8_t *relPtr = NULL;
			int sc;
			if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * idx - 4u,
						  4u, (void **)&relPtr) < 0) {
				stem->stemOpFlags = 4;
				return 0;
			}
			sc = (int)(relPtr[0] & 0x7Fu);
			if (addFreq != NULL)
				sc += (int)(addFreq[idx - 1u] & 0x3Fu);
			if (sc > bestScore) {
				bestScore = sc;
				bestIdx = idx;
				found = 1;
			}
		}
	}

	if (!found) {
		stem->stemOpFlags = 4;
		return 0;
	}

	{
		uint8_t *relPtr = NULL;
		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * bestIdx - 4u,
					  4u, (void **)&relPtr) < 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		(void)dicIdx;
		stem->entryOffset = bestIdx;
		stem->wordId = IwnnExtReadSubWordAttrVal(handle, ReadBe24(&relPtr[1]));
		stem->matchPos = startIdx;
		stem->subOffset = endIdx;
		stem->loc.range.score = ScaleExtScore(stem, bestScore);
		return 1;
	}
}

static int IwnnExtSearchNextCand(const struct IwnnSearchKey *key, struct IwnnWordStem *stem)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	const uint8_t *hinsiTbl = (const uint8_t *)handle->sections[4];
	uint32_t candTblOff = IwnnSwap32(hdrWords[8]);
	uint32_t relTblOff = IwnnSwap32(hdrWords[14]);
	uint32_t curIdx = stem->entryOffset;
	uint8_t *relPtr = NULL;
	uint8_t *recPtr = NULL;
	uint8_t *hdrRec = NULL;
	uint8_t phase = stem->stemOpFlags & 0x0Fu;
	uint32_t recIdx;
	uint8_t headerFlag;

	if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * curIdx - 4u,
				  4u, (void **)&relPtr) < 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	recIdx = ReadBe24(&relPtr[1]);
	if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff, 1u, (void **)&hdrRec) < 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	headerFlag = hdrRec[0];
	if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * recIdx - 10u,
				  10u, (void **)&recPtr) < 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	if (key->operation == 3u) {
		if (phase != 1u) {
			if (curIdx == stem->subOffset) {
				stem->stemOpFlags = 3;
				return 0;
			}
			if (key->mode == 0) {
				++curIdx;
				if (curIdx > stem->subOffset ||
				    IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * curIdx - 4u,
							  4u, (void **)&relPtr) < 0 ||
				    IwnnExtDicGetCachePtr(
					    handle, 5u,
					    candTblOff + 10u * ReadBe24(&relPtr[1]) - 10u,
					    10u, (void **)&recPtr) < 0) {
					stem->stemOpFlags = 3;
					return 0;
				}
			}
		}

		while (curIdx <= stem->subOffset) {
			uint16_t foreH = (key->hinsiFore != NULL) ? ExtractExtForeHinsi(handle, recPtr) : 0;
			uint16_t backH = (key->hinsiBack != NULL) ? ExtractExtBackHinsi(handle, recPtr) : 0;
			(void)hinsiTbl;
			if (IwnnCheckHinsiFilter(key, foreH, backH) != 0) {
				if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * curIdx - 4u,
							  4u, (void **)&relPtr) < 0) {
					stem->stemOpFlags = 3;
					return 0;
				}
				stem->stemOpFlags = 2;
				stem->entryOffset = curIdx;
				stem->wordId = IwnnExtReadSubWordAttrVal(handle, ReadBe24(&relPtr[1]));
				stem->depth = 16;
				stem->loc.range.score = ScaleExtScore(stem, (int)(relPtr[0] & 0x7Fu));
				return 1;
			}
			if ((headerFlag & 0x80u) != 0)
				break;
			++curIdx;
			if (curIdx > stem->subOffset)
				break;
			if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * curIdx - 4u,
						  4u, (void **)&relPtr) < 0 ||
			    IwnnExtDicGetCachePtr(
				    handle, 5u,
				    candTblOff + 10u * ReadBe24(&relPtr[1]) - 10u,
				    10u, (void **)&recPtr) < 0)
				break;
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
		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * curIdx,
					  4u, (void **)&relPtr) < 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->stemOpFlags = 2;
		stem->entryOffset = curIdx + 1u;
		stem->wordId = IwnnExtReadSubWordAttrVal(handle, ReadBe24(&relPtr[1]));
		stem->depth = 16;
		stem->loc.range.score = ScaleExtScore(stem, (int)(relPtr[0] & 0x7Fu));
		return 1;
	}

	{
		uint32_t curScore;
		uint32_t scan;
		int bestScore = -10000;
		uint32_t bestIdx = 0;

		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * curIdx - 4u,
					  4u, (void **)&relPtr) < 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		curScore = relPtr[0] & 0x7Fu;
		for (scan = stem->matchPos; scan <= stem->subOffset; ++scan) {
			uint32_t sc;
			if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * scan - 4u,
						  4u, (void **)&relPtr) < 0) {
				stem->stemOpFlags = 3;
				return 0;
			}
			sc = relPtr[0] & 0x7Fu;
			if (scan > curIdx && sc == curScore) {
				stem->entryOffset = scan;
				stem->stemOpFlags = 2;
				stem->depth = 16;
				if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * scan - 4u,
							  4u, (void **)&relPtr) < 0) {
					stem->stemOpFlags = 3;
					return 0;
				}
				stem->wordId = IwnnExtReadSubWordAttrVal(handle, ReadBe24(&relPtr[1]));
				return 1;
			}
			if ((int)sc > bestScore && (int)sc < (int)curScore) {
				bestScore = (int)sc;
				bestIdx = scan;
			}
		}

		if (bestIdx == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->stemOpFlags = 2;
		stem->entryOffset = bestIdx;
		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * bestIdx - 4u,
					  4u, (void **)&relPtr) < 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->wordId = IwnnExtReadSubWordAttrVal(handle, ReadBe24(&relPtr[1]));
		stem->depth = 16;
		stem->loc.range.score = ScaleExtScore(stem, bestScore);
		return 1;
	}
}

static int ExtCheckWordLenFits(struct IwnnDicFileHandle *handle, uint32_t entryIdx, uint8_t minCharLen)
{
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	uint32_t candTblOff = IwnnSwap32(hdrWords[8]);
	uint32_t strTblOff = IwnnSwap32(hdrWords[9]);
	uint8_t *rec = NULL;
	const uint16_t *strPtr = NULL;
	uint16_t recChars;
	uint8_t charCount = 0;
	uint8_t unitCount = 0;

	if (minCharLen == 0)
		return 1;
	if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * entryIdx - 10u,
				  4u, (void **)&rec) < 0)
		return 0;
	recChars = (uint16_t)((rec[0] >> 1) & 0x3Fu);
	if (minCharLen > recChars)
		return 0;
	if (2u * minCharLen > recChars) {
		if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24(&rec[1]),
					  rec[0] & 0x7Eu, (void **)&strPtr) < 0)
			return 0;
		if (recChars == 0)
			return 0;
		while (1) {
			uint8_t step;
			charCount = (uint8_t)(charCount + 1u);
			if (charCount >= minCharLen)
				break;
			step = (uint8_t)IsExtSurrogateUpperBound(strPtr);
			strPtr += step;
			unitCount = (uint8_t)(unitCount + step);
			if (unitCount >= recChars)
				return 0;
		}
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
						 key->statusByte, key->readingLen)) {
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

		if (key->readingLen > minLen)
			minLen = (int)key->readingLen;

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

static int ExtLookupCacheFirst(struct IwnnClassState *state,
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
	uint16_t len = key->readingLen;
	uint8_t invalidated = 0;
	int anyAdded = 0;
	uint16_t pos;
	int err;

	if (key->mode != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}

	for (pos = 0; pos < len; ++pos) {
		uint32_t rangeLo = 0;
		uint32_t rangeHi = 0;
		uint16_t chBuf[3];
		uint16_t altBuf[41];
		int prevSame;

		if (!invalidated) {
			uint16_t endChk = cache->rangeIdx[pos + 1u];
			if ((pos != 0 && cache->rangeIdx[pos] == 0) || endChk == 0)
				invalidated = 1u;
		}

		if (invalidated) {
			IwnnCharStrNCpy(chBuf, curYomi, 1);
			if (pos == 0) {
				uint16_t chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				uint16_t slotIdx = 0;

				if (IwnnExtLookupYomiBlock(handle, chBuf, (int16_t)chLen,
							   &rangeLo, &rangeHi) >= 0) {
					cache->slots[0].candStart = rangeLo;
					cache->slots[0].candEnd = rangeHi;
					cache->slots[0].prefixPos = chLen;
					slotIdx = 1u;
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
							if (IwnnExtLookupYomiBlock(handle, altBuf, (int16_t)altLen,
										   &rangeLo, &rangeHi) >= 0) {
								if (slotIdx >= IWNN_EXT_MAX_SLOTS) {
									cache->rangeIdx[1] = 0;
									return IWNN_MAKE_ERR(0x53, 0xAC);
								}
								cache->slots[slotIdx].candStart = rangeLo;
								cache->slots[slotIdx].candEnd = rangeHi;
								cache->slots[slotIdx].prefixPos = altLen;
								++slotIdx;
							}
						}
					}
				}
				cache->rangeIdx[0] = 0;
				cache->rangeIdx[1] = slotIdx;
				anyAdded = (int)slotIdx;
			} else {
				uint16_t chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				uint16_t prevStart = cache->rangeIdx[pos - 1u];
				uint16_t prevEnd = cache->rangeIdx[pos];
				uint16_t writeIdx;
				int slotAdded = 0;
				uint16_t iter;

				if ((cache->status & 1u) != 0) {
					prevEnd = prevStart;
					cache->rangeIdx[pos] = prevStart;
				}
				if (prevEnd > IWNN_EXT_MAX_SLOTS || prevStart >= IWNN_EXT_MAX_SLOTS)
					return IWNN_MAKE_ERR(0x80, 0xAD);
				writeIdx = prevEnd;

				for (iter = prevStart; iter < prevEnd; ++iter) {
					struct IwnnSearchCacheSlot *ps = &cache->slots[iter];
					int dummyCnt = 0;
					err = IwnnExtBinarySearchRange(
						handle, addHdr, 1u, ps->candStart, ps->candEnd,
						chBuf, (int16_t)chLen, ps->prefixPos,
						-1, &rangeLo, &rangeHi, &dummyCnt);
					if (err >= 0) {
						if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
							cache->rangeIdx[pos + 1u] = 0;
							return IWNN_MAKE_ERR(0x80, 0xAC);
						}
						cache->slots[writeIdx].candStart = rangeLo;
						cache->slots[writeIdx].candEnd = rangeHi;
						cache->slots[writeIdx].prefixPos = (uint16_t)(ps->prefixPos + chLen);
						++writeIdx;
						++slotAdded;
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
									    handle, addHdr, 1u, ps->candStart, ps->candEnd,
									    altBuf, (int16_t)altLen, ps->prefixPos,
									    -1, &rangeLo, &rangeHi, &dummyCnt) >= 0) {
									if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
										cache->rangeIdx[pos + 1u] = 0;
										return IWNN_MAKE_ERR(0x80, 0xAC);
									}
									cache->slots[writeIdx].candStart = rangeLo;
									cache->slots[writeIdx].candEnd = rangeHi;
									cache->slots[writeIdx].prefixPos =
										(uint16_t)(ps->prefixPos + altLen);
									++writeIdx;
									++slotAdded;
								}
							}
						}
					}
				}
				cache->rangeIdx[pos + 1u] = writeIdx;
				anyAdded = slotAdded;
			}
		} else {
			prevSame = 1;
		if (pos == 0) {
			uint16_t s = cache->rangeIdx[0];
			uint16_t e = cache->rangeIdx[1];
			if (s != e) {
				cache->rangeIdx[1] = s;
			} else {
				uint16_t chLen;
				uint16_t slotIdx = 0;
				IwnnCharStrNCpy(chBuf, curYomi, 1);
				chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				cache->rangeIdx[0] = 0;
				if (IwnnExtLookupYomiBlock(handle, chBuf, (int16_t)chLen,
							   &rangeLo, &rangeHi) >= 0) {
					cache->slots[0].candStart = rangeLo;
					cache->slots[0].candEnd = rangeHi;
					cache->slots[0].prefixPos = chLen;
					slotIdx = 1u;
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
							if (IwnnExtLookupYomiBlock(handle, altBuf, (int16_t)altLen,
										   &rangeLo, &rangeHi) >= 0) {
								if (slotIdx >= IWNN_EXT_MAX_SLOTS) {
									cache->rangeIdx[1] = 0;
									return IWNN_MAKE_ERR(0x80, 0xAC);
								}
								cache->slots[slotIdx].candStart = rangeLo;
								cache->slots[slotIdx].candEnd = rangeHi;
								cache->slots[slotIdx].prefixPos = altLen;
								++slotIdx;
							}
						}
					}
				}
				cache->rangeIdx[1] = slotIdx;
				anyAdded = (int)slotIdx;
			}
			prevSame = 0;
		} else {
			IwnnCharStrNCpy(chBuf, curYomi, 1);
			if (IwnnCharStrNCmp(prevKey, chBuf, 1) != 0) {
				prevSame = 0;
			} else if (cache->rangeIdx[pos - 1u] == cache->rangeIdx[pos]) {
				cache->rangeIdx[pos + 1u] = cache->rangeIdx[pos - 1u];
			} else {
				prevSame = 0;
			}
		}

		if (prevSame) {
			/* Reusing existing prefix range. */
		} else if (pos > 0) {
			uint16_t chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
			uint16_t prevStart = cache->rangeIdx[pos - 1u];
			uint16_t prevEnd = cache->rangeIdx[pos];
			uint16_t writeIdx = ((cache->status & 1u) != 0) ? prevStart : prevEnd;
			int slotAdded = 0;
			uint16_t iter;

			if ((cache->status & 1u) != 0)
				cache->rangeIdx[pos] = prevStart;
			if (writeIdx > IWNN_EXT_MAX_SLOTS || prevStart >= IWNN_EXT_MAX_SLOTS ||
			    prevEnd > IWNN_EXT_MAX_SLOTS)
				return IWNN_MAKE_ERR(0x80, 0xAD);

			for (iter = prevStart; iter < prevEnd; ++iter) {
				struct IwnnSearchCacheSlot *ps = &cache->slots[iter];
				int dummyCnt = 0;
				if (IwnnExtBinarySearchRange(
					    handle, addHdr, 1u, ps->candStart, ps->candEnd,
					    chBuf, (int16_t)chLen, ps->prefixPos,
					    -1, &rangeLo, &rangeHi, &dummyCnt) >= 0) {
					if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
						cache->rangeIdx[pos + 1u] = 0;
						return IWNN_MAKE_ERR(0x80, 0xAC);
					}
					cache->slots[writeIdx].candStart = rangeLo;
					cache->slots[writeIdx].candEnd = rangeHi;
					cache->slots[writeIdx].prefixPos = (uint16_t)(ps->prefixPos + chLen);
					++writeIdx;
					++slotAdded;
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
								    handle, addHdr, 1u, ps->candStart, ps->candEnd,
								    altBuf, (int16_t)altLen, ps->prefixPos,
								    -1, &rangeLo, &rangeHi, &dummyCnt) >= 0) {
								if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
									cache->rangeIdx[pos + 1u] = 0;
									return IWNN_MAKE_ERR(0x80, 0xAC);
								}
								cache->slots[writeIdx].candStart = rangeLo;
								cache->slots[writeIdx].candEnd = rangeHi;
								cache->slots[writeIdx].prefixPos =
									(uint16_t)(ps->prefixPos + altLen);
								++writeIdx;
								++slotAdded;
							}
						}
					}
				}
			}
			cache->rangeIdx[pos + 1u] = writeIdx;
			anyAdded = slotAdded;
		}
		}

		curYomi += IsExtSurrogateChar(curYomi);
		prevKey += IsExtSurrogateUpperBound(prevKey);
	}

	{
		uint16_t finalStart = (len > 0) ? cache->rangeIdx[len - 1u] : (uint16_t)(cache->status | ((uint16_t)cache->stepCount << 8));
		uint16_t finalEnd = cache->rangeIdx[len];
		uint32_t relTblOff = IwnnSwap32(hdrWords[14]);
		int bestScore = -10000;
		uint16_t bestSlotIdx = 0;
		uint16_t slotIdx;

		if (anyAdded == 0 && finalStart == finalEnd) {
			stem->stemOpFlags = 3;
			return 0;
		}
		if (finalEnd > IWNN_EXT_MAX_SLOTS || finalStart >= IWNN_EXT_MAX_SLOTS)
			return IWNN_MAKE_ERR(0x80, 0xAD);
		if (finalStart >= finalEnd) {
			stem->stemOpFlags = 3;
			return 0;
		}

		stem->entryOffset = 0;
		for (slotIdx = finalStart; slotIdx < finalEnd; ++slotIdx) {
			struct IwnnSearchCacheSlot *s = &cache->slots[slotIdx];
			uint8_t *relPtr = NULL;
			uint32_t bestSlotEntry = s->candStart;
			int slotBest;

			if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * bestSlotEntry - 4u,
						  4u, (void **)&relPtr) < 0)
				return IWNN_MAKE_ERR(0x80, 0xBD);
			slotBest = (int)(relPtr[0] & 0x7Fu);
			if (key->operation == 4u) {
				uint32_t e;
				for (e = s->candStart + 1u; e <= s->candEnd; ++e) {
					if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * e - 4u,
								  4u, (void **)&relPtr) < 0)
						return IWNN_MAKE_ERR(0x80, 0xBD);
					if ((int)(relPtr[0] & 0x7Fu) > slotBest) {
						slotBest = (int)(relPtr[0] & 0x7Fu);
						bestSlotEntry = e;
					}
				}
			}
			s->candBest = bestSlotEntry;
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
			uint8_t *relPtr = NULL;
			if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * win->candBest - 4u,
						  4u, (void **)&relPtr) < 0)
				return IWNN_MAKE_ERR(0x80, 0xBD);
			(void)addFreq;
			(void)candFreqTbl;
			stem->matchPos = win->candStart;
			stem->subOffset = win->candEnd;
			stem->entryOffset = win->candBest;
			stem->curLen = bestSlotIdx;
			stem->wordId = IwnnExtReadSubWordAttrVal(handle, ReadBe24(&relPtr[1]));
			stem->loc.range.score = ScaleExtScore(stem, bestScore);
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
	uint32_t relTblOff = IwnnSwap32(hdrWords[14]);
	struct IwnnSearchCacheSlot *slot = &cache->slots[slotIdx];
	uint32_t curEntry = slot->candBest;
	uint8_t *relPtr = NULL;
	int curScore;
	int bestScore = -10000;
	uint32_t bestEntry = 0;
	uint32_t e;

	if (curEntry == 0xFFFFFFFFu || curEntry == 0) {
		slot->candBest = 0xFFFFFFFFu;
		return -10000;
	}
	if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * curEntry - 4u,
				  4u, (void **)&relPtr) < 0)
		return -10000;
	curScore = (int)(relPtr[0] & 0x7Fu);

	for (e = slot->candStart; e <= slot->candEnd; ++e) {
		int sc;
		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * e - 4u,
					  4u, (void **)&relPtr) < 0)
			return -10000;
		sc = (int)(relPtr[0] & 0x7Fu);
		if (sc == curScore && e > slot->candBest) {
			slot->candBest = e;
			return sc;
		}
		if (sc < curScore && sc > bestScore) {
			bestScore = sc;
			bestEntry = e;
		}
	}
	if (bestScore == -10000) {
		slot->candBest = 0xFFFFFFFFu;
		return -10000;
	}
	slot->candBest = bestEntry;
	return bestScore;
}

static int ExtCacheNextCand(const struct IwnnSearchKey *key, struct IwnnWordStem *stem,
			    uint16_t dicIdx)
{
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)key->dicSet->dic[dicIdx].addDicHeader;
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	uint32_t relTblOff = IwnnSwap32(hdrWords[14]);
	uint16_t len = key->readingLen;
	uint16_t startSlot;
	uint16_t endSlot;
	uint16_t count;
	uint16_t curSlot;
	uint8_t *relPtr = NULL;
	int targetScore;
	int firstScore;
	int bestScore = -10000;
	uint16_t bestSlot = 0;
	uint16_t missCount = 0;
	uint8_t wrappedWrap = 0;
	uint16_t idx;

	if (key->mode != 0 || (cache->status & 2u) != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	if ((stem->stemOpFlags & 0x0Fu) == 1u) {
		stem->stemOpFlags = 2;
		stem->depth = 16;
		return 1;
	}

	startSlot = (len > 0) ? cache->rangeIdx[len - 1u] : (uint16_t)(cache->status | ((uint16_t)cache->stepCount << 8));
	endSlot = cache->rangeIdx[len];
	if (endSlot > IWNN_EXT_MAX_SLOTS || startSlot >= IWNN_EXT_MAX_SLOTS)
		return IWNN_MAKE_ERR(0x80, 0xAD);
	if (startSlot == endSlot) {
		stem->stemOpFlags = 3;
		return 0;
	}
	count = (uint16_t)(endSlot - startSlot);
	curSlot = (stem->curLen >= startSlot) ? stem->curLen : startSlot;

	if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * stem->entryOffset - 4u,
				  4u, (void **)&relPtr) < 0)
		return IWNN_MAKE_ERR(0x80, 0xBD);
	targetScore = (int)(relPtr[0] & 0x7Fu);

	firstScore = ExtSlotNextCandEntry(stem, cache, curSlot);
	if (firstScore == targetScore && (uint8_t)(cache->stepCount + 1u) <= 2u) {
		cache->stepCount = (uint8_t)(cache->stepCount + 1u);
		stem->stemOpFlags = 2;
		stem->depth = 16;
		stem->entryOffset = cache->slots[curSlot].candStart;
		stem->curLen = curSlot;
		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * stem->entryOffset - 4u,
					  4u, (void **)&relPtr) < 0)
			return IWNN_MAKE_ERR(0x80, 0xBD);
		stem->wordId = IwnnExtReadSubWordAttrVal(handle, ReadBe24(&relPtr[1]));
		return 1;
	}
	if (firstScore == targetScore) {
		cache->stepCount = 0;
		wrappedWrap = 1u;
	} else {
		if (firstScore <= -10000)
			++missCount;
		bestScore = firstScore;
		bestSlot = curSlot;
	}

	idx = (uint16_t)(curSlot + 1u);
	if (idx >= endSlot)
		idx = startSlot;

	while (missCount < count) {
		struct IwnnSearchCacheSlot *s = &cache->slots[idx];
		int sc = -10000;

		if (s->candBest != 0xFFFFFFFFu && s->candBest != 0) {
			uint8_t *slotRel = NULL;
			if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * s->candBest - 4u,
						  4u, (void **)&slotRel) >= 0)
				sc = (int)(slotRel[0] & 0x7Fu);
		}
		if (sc == targetScore && stem->matchPos == s->candStart && stem->entryOffset == s->candBest)
			sc = ExtSlotNextCandEntry(stem, cache, idx);

		if (sc == targetScore) {
			stem->stemOpFlags = 2;
			stem->depth = 16;
			stem->entryOffset = s->candBest;
			stem->matchPos = s->candStart;
			stem->subOffset = s->candEnd;
			stem->curLen = idx;
			if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * s->candBest - 4u,
						  4u, (void **)&relPtr) < 0)
				return IWNN_MAKE_ERR(0x80, 0xBD);
			stem->wordId = IwnnExtReadSubWordAttrVal(handle, ReadBe24(&relPtr[1]));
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
				if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * ws->candBest - 4u,
							  4u, (void **)&relPtr) < 0)
					return IWNN_MAKE_ERR(0x80, 0xBD);
				stem->wordId = IwnnExtReadSubWordAttrVal(handle, ReadBe24(&relPtr[1]));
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
				if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * bs->candBest - 4u,
							  4u, (void **)&relPtr) < 0)
					return IWNN_MAKE_ERR(0x80, 0xBD);
				stem->wordId = IwnnExtReadSubWordAttrVal(handle, ReadBe24(&relPtr[1]));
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
	const uint8_t *addHdr = (const uint8_t *)stem->dicHandle;
	const uint8_t *addFreq = (addHdr != NULL) ? (addHdr + IwnnSwap32(hdrWords[4]) + 60u) : NULL;
	const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];
	struct IwnnSearchCacheSlot *slot = &cache->slots[slotIdx];
	uint32_t curEntry = slot->candBest;
	uint8_t dummyHit = 0;
	int curScore;
	int bestScore = -10000;
	uint32_t bestEntry = 0;
	int minLen = (int)state->searchOpt.opt.minLen;
	uint32_t idx;
	uint32_t limit;
	int wrapped = 0;

	if (curEntry == 0xFFFFFFFFu || curEntry == 0) {
		slot->candBest = 0xFFFFFFFFu;
		return -10000;
	}
	if ((int)minLenArg > minLen)
		minLen = (int)minLenArg;

	curScore = IwnnExtEvalCandScore(
		state, curEntry, (int16_t)(candFreqTbl[2u * curEntry - 1u] & 0x3Fu),
		stem, &dummyHit, dicIdx);
	limit = slot->candEnd;
	if (limit <= curEntry) {
		idx = slot->candStart;
		limit = curEntry;
		wrapped = 1;
	} else {
		idx = curEntry + 1u;
	}
	if (idx > limit) {
		slot->candBest = 0xFFFFFFFFu;
		return -10000;
	}

	while (idx <= limit) {
		if (ExtCheckModeFreqMask(addFreq, candFreqTbl, idx, keyStatus, minLen) &&
		    ((keyStatus & 0x80u) != 0 ||
		     ExtCheckWordLenFits(handle, idx, state->searchOpt.opt.minLen) != 0)) {
			int sc = IwnnExtEvalCandScore(
				state, idx, (int16_t)(candFreqTbl[2u * idx - 1u] & 0x3Fu),
				stem, &dummyHit, dicIdx);
			if (sc == curScore && idx > slot->candBest) {
				slot->candBest = idx;
				state->activeDicMask[dicIdx] = (dummyHit == 1u) ? 1u : 0u;
				return sc;
			}
			if (sc < curScore && (sc > bestScore || (sc == bestScore && idx < bestEntry))) {
				bestScore = sc;
				bestEntry = idx;
				state->activeDicMask[dicIdx] = (dummyHit == 1u) ? 1u : 0u;
			}
		}
		++idx;
		if (idx > limit && !wrapped) {
			idx = slot->candStart;
			limit = slot->candBest;
			wrapped = 1;
		}
	}

	if (bestScore == -10000) {
		slot->candBest = 0xFFFFFFFFu;
		return -10000;
	}
	slot->candBest = bestEntry;
	return bestScore;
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
	uint16_t len = key->readingLen;
	uint8_t invalidated = 0;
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
		uint16_t blkLo = 0;
		uint16_t blkHi = 0;
		(void)blkLo;
		(void)blkHi;

		if (!invalidated) {
			uint16_t endChk = cache->rangeIdx[pos + 1u];
			if ((pos != 0 && cache->rangeIdx[pos] == 0) || endChk == 0)
				invalidated = 1u;
		}

		if (invalidated) {
			IwnnCharStrNCpy(chBuf, curYomi, 1);
			if (pos == 0) {
				uint16_t chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				uint32_t blkStart = 0;
				uint32_t blkEnd = 0;
				int filterDummy = 0;
				uint16_t slotIdx = 0;

				if (IwnnExtLookupYomiBlock(handle, chBuf, (int16_t)chLen, &blkStart, &blkEnd) >= 0 &&
				    IwnnExtBinarySearchRange(handle, addHdr, 1u, blkStart, blkEnd,
							     chBuf, (int16_t)chLen, 0, 1,
							     &rangeLo, &rangeHi, &filterDummy) >= 0) {
					cache->slots[0].candStart = rangeLo;
					cache->slots[0].candEnd = rangeHi;
					cache->slots[0].prefixPos = chLen;
					slotIdx = 1u;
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
							if (IwnnExtLookupYomiBlock(handle, altBuf, (int16_t)altLen,
										   &blkStart, &blkEnd) >= 0 &&
							    IwnnExtBinarySearchRange(handle, addHdr, 1u, blkStart, blkEnd,
										     altBuf, (int16_t)altLen, 0, 1,
										     &rangeLo, &rangeHi, &filterDummy) >= 0) {
								if (slotIdx >= IWNN_EXT_MAX_SLOTS) {
									cache->rangeIdx[1] = 0;
									return IWNN_MAKE_ERR(0x80, 0xAC);
								}
								cache->slots[slotIdx].candStart = rangeLo;
								cache->slots[slotIdx].candEnd = rangeHi;
								cache->slots[slotIdx].prefixPos = altLen;
								++slotIdx;
							}
						}
					}
				}
				cache->rangeIdx[0] = 0;
				cache->rangeIdx[1] = slotIdx;
				anyAdded = (int)slotIdx;
			} else {
				uint16_t chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				uint16_t prevStart = cache->rangeIdx[pos - 1u];
				uint16_t prevEnd = cache->rangeIdx[pos];
				uint16_t writeIdx;
				int slotAdded = 0;
				uint16_t iter;

				if ((cache->status & 1u) != 0) {
					prevEnd = prevStart;
					cache->rangeIdx[pos] = prevStart;
				}
				if (prevEnd > IWNN_EXT_MAX_SLOTS || prevStart >= IWNN_EXT_MAX_SLOTS)
					return IWNN_MAKE_ERR(0x80, 0xAD);
				writeIdx = prevEnd;

				for (iter = prevStart; iter < prevEnd; ++iter) {
					struct IwnnSearchCacheSlot *ps = &cache->slots[iter];
					int dummyCnt = 0;
					if (IwnnExtBinarySearchRange(handle, addHdr, 1u, ps->candStart, ps->candEnd,
								     chBuf, (int16_t)chLen, ps->prefixPos, 1,
								     &rangeLo, &rangeHi, &dummyCnt) >= 0) {
						if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
							cache->rangeIdx[pos + 1u] = 0;
							return IWNN_MAKE_ERR(0x80, 0xAC);
						}
						cache->slots[writeIdx].candStart = rangeLo;
						cache->slots[writeIdx].candEnd = rangeHi;
						cache->slots[writeIdx].prefixPos = (uint16_t)(ps->prefixPos + chLen);
						++writeIdx;
						++slotAdded;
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
									    handle, addHdr, 1u, ps->candStart, ps->candEnd,
									    altBuf, (int16_t)altLen, ps->prefixPos, 1,
									    &rangeLo, &rangeHi, &dummyCnt) >= 0) {
									if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
										cache->rangeIdx[pos + 1u] = 0;
										return IWNN_MAKE_ERR(0x80, 0xAC);
									}
									cache->slots[writeIdx].candStart = rangeLo;
									cache->slots[writeIdx].candEnd = rangeHi;
									cache->slots[writeIdx].prefixPos =
										(uint16_t)(ps->prefixPos + altLen);
									++writeIdx;
									++slotAdded;
								}
							}
						}
					}
				}
				cache->rangeIdx[pos + 1u] = writeIdx;
				anyAdded = slotAdded;
			}
		} else if (pos == 0) {
			if (cache->rangeIdx[0] != cache->rangeIdx[1]) {
				cache->rangeIdx[1] = cache->rangeIdx[0];
			} else {
				uint16_t chLen;
				uint32_t blkStart = 0;
				uint32_t blkEnd = 0;
				int filterDummy = 0;
				uint16_t slotIdx = 0;

				IwnnCharStrNCpy(chBuf, curYomi, 1);
				chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				cache->rangeIdx[0] = 0;
				if (IwnnExtLookupYomiBlock(handle, chBuf, (int16_t)chLen, &blkStart, &blkEnd) >= 0 &&
				    IwnnExtBinarySearchRange(handle, addHdr, 1u, blkStart, blkEnd,
							     chBuf, (int16_t)chLen, 0, 1,
							     &rangeLo, &rangeHi, &filterDummy) >= 0) {
					cache->slots[0].candStart = rangeLo;
					cache->slots[0].candEnd = rangeHi;
					cache->slots[0].prefixPos = chLen;
					slotIdx = 1u;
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
							if (IwnnExtLookupYomiBlock(handle, altBuf, (int16_t)altLen,
										   &blkStart, &blkEnd) >= 0 &&
							    IwnnExtBinarySearchRange(handle, addHdr, 1u, blkStart, blkEnd,
										     altBuf, (int16_t)altLen, 0, 1,
										     &rangeLo, &rangeHi, &filterDummy) >= 0) {
								if (slotIdx >= IWNN_EXT_MAX_SLOTS) {
									cache->rangeIdx[1] = 0;
									return IWNN_MAKE_ERR(0x80, 0xAC);
								}
								cache->slots[slotIdx].candStart = rangeLo;
								cache->slots[slotIdx].candEnd = rangeHi;
								cache->slots[slotIdx].prefixPos = altLen;
								++slotIdx;
							}
						}
					}
				}
				cache->rangeIdx[1] = slotIdx;
				anyAdded = (int)slotIdx;
			}
		} else {
			IwnnCharStrNCpy(chBuf, curYomi, 1);
			if (IwnnCharStrNCmp(prevKey, chBuf, 1) == 0 &&
			    cache->rangeIdx[pos - 1u] == cache->rangeIdx[pos]) {
				cache->rangeIdx[pos + 1u] = cache->rangeIdx[pos - 1u];
			} else {
				uint16_t chLen = (uint16_t)sce_paf_wcslen((const wchar_t *)chBuf);
				uint16_t prevStart = cache->rangeIdx[pos - 1u];
				uint16_t prevEnd = cache->rangeIdx[pos];
				uint16_t writeIdx = ((cache->status & 1u) != 0) ? prevStart : prevEnd;
				int slotAdded = 0;
				uint16_t iter;

				if ((cache->status & 1u) != 0)
					cache->rangeIdx[pos] = prevStart;
				if (writeIdx > IWNN_EXT_MAX_SLOTS || prevStart >= IWNN_EXT_MAX_SLOTS ||
				    prevEnd > IWNN_EXT_MAX_SLOTS)
					return IWNN_MAKE_ERR(0x80, 0xAD);

				for (iter = prevStart; iter < prevEnd; ++iter) {
					struct IwnnSearchCacheSlot *ps = &cache->slots[iter];
					int dummyCnt = 0;
					if (IwnnExtBinarySearchRange(handle, addHdr, 1u, ps->candStart, ps->candEnd,
								     chBuf, (int16_t)chLen, ps->prefixPos, 1,
								     &rangeLo, &rangeHi, &dummyCnt) >= 0) {
						if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
							cache->rangeIdx[pos + 1u] = 0;
							return IWNN_MAKE_ERR(0x80, 0xAC);
						}
						cache->slots[writeIdx].candStart = rangeLo;
						cache->slots[writeIdx].candEnd = rangeHi;
						cache->slots[writeIdx].prefixPos = (uint16_t)(ps->prefixPos + chLen);
						++writeIdx;
						++slotAdded;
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
									    handle, addHdr, 1u, ps->candStart, ps->candEnd,
									    altBuf, (int16_t)altLen, ps->prefixPos, 1,
									    &rangeLo, &rangeHi, &dummyCnt) >= 0) {
									if (writeIdx >= IWNN_EXT_MAX_SLOTS) {
										cache->rangeIdx[pos + 1u] = 0;
										return IWNN_MAKE_ERR(0x80, 0xAC);
									}
									cache->slots[writeIdx].candStart = rangeLo;
									cache->slots[writeIdx].candEnd = rangeHi;
									cache->slots[writeIdx].prefixPos =
										(uint16_t)(ps->prefixPos + altLen);
									++writeIdx;
									++slotAdded;
								}
							}
						}
					}
				}
				cache->rangeIdx[pos + 1u] = writeIdx;
				anyAdded = slotAdded;
			}
		}

		curYomi += IsExtSurrogateChar(curYomi);
		prevKey += IsExtSurrogateUpperBound(prevKey);
	}

	if (anyAdded == 0 && cache->rangeIdx[len - 1u] == cache->rangeIdx[len]) {
		stem->stemOpFlags = 3;
		return 0;
	}

	{
		uint16_t finalStart = (len > 0) ? cache->rangeIdx[len - 1u] : (uint16_t)(cache->status | ((uint16_t)cache->stepCount << 8));
		uint16_t finalEnd = cache->rangeIdx[len];
		int minLen = (int)state->searchOpt.opt.minLen;
		int bestScore = -10000;
		uint16_t bestSlotIdx = 0;
		uint16_t slotIdx;

		if (finalEnd > IWNN_EXT_MAX_SLOTS || finalStart >= IWNN_EXT_MAX_SLOTS)
			return IWNN_MAKE_ERR(0x80, 0xAD);
		if (finalStart >= finalEnd) {
			stem->stemOpFlags = 3;
			return 0;
		}
		stem->entryOffset = 0;

		if (key->operation == 1u && state->arena.conv.learn.ringCount != 0) {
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

		if ((int)len > minLen)
			minLen = (int)len;

		for (slotIdx = finalStart; slotIdx < finalEnd; ++slotIdx) {
			struct IwnnSearchCacheSlot *s = &cache->slots[slotIdx];
			uint32_t bestSlotEntry = 0;
			int slotBest = -10000;
			uint8_t hitRel = 0;
			uint32_t e;

			for (e = s->candStart; e <= s->candEnd; ++e) {
				if (ExtCheckModeFreqMask(addFreq, candFreqTbl, e, key->statusByte, minLen)) {
					int sc = IwnnExtEvalCandScore(
						state, e, (int16_t)(candFreqTbl[2u * e - 1u] & 0x3Fu),
						stem, &hitRel, dicIdx);
					if (sc > slotBest) {
						slotBest = sc;
						bestSlotEntry = e;
						state->activeDicMask[dicIdx] = (hitRel == 1u) ? 1u : 0u;
					}
				}
			}
			if (slotBest > -10000) {
				s->candBest = bestSlotEntry;
				if (slotBest > bestScore) {
					bestScore = slotBest;
					bestSlotIdx = slotIdx;
				}
			} else {
				s->candBest = 0xFFFFFFFFu;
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
			stem->entryOffset = win->candBest;
			stem->wordId = IwnnExtReadSubWordAttrVal(handle, win->candBest);
			stem->curLen = bestSlotIdx;
			stem->loc.range.score = ScaleExtScore(stem, bestScore);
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
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	const uint8_t *addHdr = (const uint8_t *)stem->dicHandle;
	const uint8_t *addFreq = (addHdr != NULL) ? (addHdr + IwnnSwap32(hdrWords[4]) + 60u) : NULL;
	const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];
	uint16_t len = key->readingLen;
	uint8_t dummyHit = 0;

	if ((stem->stemOpFlags & 0x0Fu) == 1u) {
		stem->stemOpFlags = 2;
		stem->depth = 16;
		return 1;
	}

	if ((cache->status & 2u) != 0) {
		cache->status &= (uint8_t)~2u;
		if (key->operation != 1u) {
			stem->stemOpFlags = 3;
			return 0;
		}
		if (key->readingLen != 0) {
			uint16_t startSlot = cache->rangeIdx[len];
			uint16_t endSlot = cache->rangeIdx[len + 1u];
			int minLen = (int)state->searchOpt.opt.minLen;
			uint32_t bestEntry = 0;
			int bestScore = -10000;
			uint16_t bestSlot = startSlot;
			uint16_t slotIdx;

			if (endSlot > IWNN_EXT_MAX_SLOTS || startSlot >= IWNN_EXT_MAX_SLOTS)
				return IWNN_MAKE_ERR(0x80, 0xAD);
			if ((int)len > minLen)
				minLen = (int)len;

			for (slotIdx = startSlot; slotIdx < endSlot; ++slotIdx) {
				struct IwnnSearchCacheSlot *s = &cache->slots[slotIdx];
				int slotBest = -10000;
				uint32_t bestSlotEntry = 0;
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
						state->activeDicMask[dicIdx] = (dummyHit == 1u) ? 1u : 0u;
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
		uint16_t startSlot = cache->rangeIdx[len];
		uint16_t endSlot = cache->rangeIdx[len + 1u];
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
			return IWNN_MAKE_ERR(0x80, 0xAD);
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
		res = IwnnExtSearchNextNoCache(state, key, stem, dicIdx);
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
				if (res == IWNN_MAKE_ERR(0x80, 0xAC)) {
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
			res = IwnnExtSearchFirstCand(state, key, stem, dicIdx);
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
				res = ExtLookupCacheFirst(state, key, stem, dicIdx);
				if (res == IWNN_MAKE_ERR(0x80, 0xAC)) {
					struct IwnnSearchCache *cache =
						(struct IwnnSearchCache *)key->dicSet->dic[dicIdx].addDicHeader;
					cache->status |= 1u;
					res = ExtLookupCacheFirst(state, key, stem, dicIdx);
				}
				if (res <= 0)
					return res;
			}
			res = ExtCacheNextCand(key, stem, dicIdx);
			return res;
		}
		if (phase == 1u) {
			res = IwnnExtSearchFirstCand(state, key, stem, dicIdx);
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

static __attribute__((noinline)) void ExtFillStemMeta(const struct IwnnDicFileHandle *handle,
							const uint8_t *rec,
							struct IwnnExtStemMeta *meta,
							uint8_t opMode, uint32_t candEntryIdx)
{
	const uint8_t *freqSec = (const uint8_t *)handle->sections[10];

	if (opMode == 0)
		meta->baseScore = freqSec[2u * candEntryIdx - 2u] & 0x3Fu;
	else if (opMode <= 1u)
		meta->baseScore = freqSec[2u * candEntryIdx - 1u] & 0x3Fu;

	meta->foreHinsi = ExtractExtForeHinsi(handle, rec);
	meta->backHinsi = ExtractExtBackHinsi(handle, rec);
	meta->candCharLen = (uint16_t)((rec[4] >> 1) & 0x3Fu);
	meta->yomiCharLen = (uint16_t)((rec[0] >> 1) & 0x3Fu);
}

int IwnnExtSetStemAttr(const struct IwnnWordStem *src, struct IwnnWordStem *dst)
{
	uint8_t opMode;
	struct IwnnDicFileHandle *handle;
	const uint32_t *hdrWords;
	uint32_t candTblOff;
	uint32_t relTblOff;
	uint32_t relIdx;
	uint32_t candEntryIdx;
	uint8_t *recPtr = NULL;
	struct IwnnExtStemMeta meta;
	uint16_t yomiChar;
	uint16_t candChar;

	if ((src->stemOpFlags & 0x0Fu) == 3u)
		return 0;

	handle = (struct IwnnDicFileHandle *)src->dicData;
	opMode = src->stemOpFlags >> 4;
	hdrWords = (const uint32_t *)handle->sections[0];
	candTblOff = IwnnSwap32(hdrWords[8]);
	relIdx = src->entryOffset;
	meta.baseScore = 0;

	if (opMode == 3u || opMode == 4u) {
		uint8_t *relPtr = NULL;
		relTblOff = IwnnSwap32(hdrWords[14]);
		if (IwnnExtDicGetCachePtr(handle, 3u, relTblOff + 4u * relIdx - 4u,
					  4u, (void **)&relPtr) < 0) {
			((struct IwnnWordStem *)(uintptr_t)src)->stemOpFlags = 3;
			return 0;
		}
		meta.baseScore = relPtr[0] & 0x7Fu;
		candEntryIdx = ReadBe24(&relPtr[1]);
	} else if (opMode == 2u) {
		const uint8_t *relSec = (const uint8_t *)handle->sections[8];
		uint32_t relWord = IwnnReadBe32(&relSec[4u * relIdx - 4u]);
		meta.baseScore = (uint16_t)((relWord >> 24) & 0x3Fu);
		candEntryIdx = relWord & 0xFFFFFFu;
	} else {
		candEntryIdx = relIdx;
	}

	if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * candEntryIdx - 10u,
				  10u, (void **)&recPtr) < 0) {
		((struct IwnnWordStem *)(uintptr_t)src)->stemOpFlags = 3;
		return 0;
	}

	ExtFillStemMeta(handle, recPtr, &meta, opMode, candEntryIdx);
	candChar = (uint16_t)meta.candCharLen;
	yomiChar = (uint16_t)meta.yomiCharLen;
	if (opMode > 2u) {
		if (candChar == 0)
			candChar = yomiChar;
	} else if (candChar == 0) {
		candChar = yomiChar;
	} else {
		uint16_t t = yomiChar;
		yomiChar = candChar;
		candChar = t;
	}

	dst->yomiInfo = (uint16_t)((yomiChar & 0x7Fu) | (meta.foreHinsi << 7));
	dst->stemInfo = (uint16_t)((candChar & 0x7Fu) | (meta.backHinsi << 7));
	if (opMode == 1u)
		dst->loc.range.minScore = src->loc.range.score;
	else
		dst->loc.range.minScore = ScaleExtScore(src, meta.baseScore);

	dst->dicData = src->dicData;
	dst->dicHandle = src->dicHandle;
	dst->freq[0] = src->freq[0];
	dst->freq[1] = src->freq[1];
	dst->entryOffset = src->entryOffset;
	dst->matchPos = src->matchPos;
	dst->subOffset = src->subOffset;
	dst->addHeader = src->addHeader;
	dst->entryData[0] = src->entryData[0];
	dst->entryData[1] = src->entryData[1];
	dst->entryData[2] = src->entryData[2];
	dst->entryData[3] = src->entryData[3];
	dst->wordId = src->wordId;
	dst->curLen = src->curLen;
	dst->depth = src->depth;
	dst->stemOpFlags = src->stemOpFlags;
	dst->dicMemType = 0;
	return 1;
}

int IwnnExtGetCand(struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	uint32_t candTblOff = IwnnSwap32(hdrWords[8]);
	uint32_t strTblOff = IwnnSwap32(hdrWords[9]);
	uint8_t opMode = stem->stemOpFlags >> 4;
	uint32_t candEntryIdx;
	uint8_t *recPtr = NULL;
	uint16_t candChars;
	int outChars;

	if (opMode > 2u) {
		uint8_t *relPtr = NULL;
		if (opMode != 4u)
			return IWNN_MAKE_ERR(0x81, 0x9B);
		if (IwnnExtDicGetCachePtr(handle, 3u, IwnnSwap32(hdrWords[14]) + 4u * stem->entryOffset - 4u,
					  4u, (void **)&relPtr) < 0)
			return IWNN_MAKE_ERR(0x81, 0xBD);
		candEntryIdx = ReadBe24(&relPtr[1]);
	} else if (opMode > 1u) {
		const uint8_t *relSec = (const uint8_t *)handle->sections[8];
		candEntryIdx = ReadBe24(&relSec[4u * stem->entryOffset - 3u]);
	} else {
		candEntryIdx = stem->entryOffset;
	}

	if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * candEntryIdx - 10u,
				  10u, (void **)&recPtr) < 0)
		return IWNN_MAKE_ERR(0x81, 0xBD);

	candChars = (uint16_t)((recPtr[4] >> 1) & 0x3Fu);
	if (candChars == 0)
		candChars = (uint16_t)((recPtr[0] >> 1) & 0x3Fu);
	if ((uint32_t)maxBytes < 2u * ((candChars + 1u) & 0x7FFFu))
		return IWNN_MAKE_ERR(0x81, 0x94);

	outChars = ExtDecodeWordString(handle, recPtr, strTblOff, dst);
	if (outChars < 0)
		return IWNN_MAKE_ERR(0x81, 0xBD);
	return outChars;
}

int IwnnExtGetStroke(struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	uint32_t candTblOff = IwnnSwap32(hdrWords[8]);
	uint32_t strTblOff = IwnnSwap32(hdrWords[9]);
	uint8_t opMode = stem->stemOpFlags >> 4;
	uint32_t candEntryIdx;
	uint8_t *recPtr = NULL;
	void *strPtr = NULL;
	uint8_t yomiBits;
	uint16_t yomiChars;
	int16_t outLen;

	if (opMode <= 1u) {
		if (opMode == 0 || (stem->yomiInfo & 0x7Fu) == 0)
			return IWNN_MAKE_ERR(0x82, 0x9B);
		candEntryIdx = stem->entryOffset;
	} else if (opMode <= 2u) {
		const uint8_t *relSec = (const uint8_t *)handle->sections[8];
		candEntryIdx = ReadBe24(&relSec[4u * stem->entryOffset - 3u]);
	} else if (opMode <= 4u) {
		uint8_t *relPtr = NULL;
		if (IwnnExtDicGetCachePtr(handle, 3u, IwnnSwap32(hdrWords[14]) + 4u * stem->entryOffset - 4u,
					  4u, (void **)&relPtr) < 0)
			return IWNN_MAKE_ERR(0x82, 0xBD);
		candEntryIdx = ReadBe24(&relPtr[1]);
	} else {
		return IWNN_MAKE_ERR(0x82, 0x9B);
	}

	if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * candEntryIdx - 10u,
				  10u, (void **)&recPtr) < 0)
		return IWNN_MAKE_ERR(0x82, 0xBD);

	yomiBits = recPtr[0];
	yomiChars = (uint16_t)((yomiBits >> 1) & 0x3Fu);
	if (2u * ((uint32_t)yomiChars + 1u) <= (uint32_t)maxBytes) {
		uint32_t copyBytes = (uint32_t)(yomiBits & 0x7Eu);
		if (IwnnExtDicGetCachePtr(handle, 9u, strTblOff + ReadBe24(&recPtr[1]),
					  copyBytes, &strPtr) >= 0) {
			sce_paf_memcpy(dst, strPtr, copyBytes);
			dst[yomiChars] = 0;
			outLen = (int16_t)yomiChars;
		} else {
			outLen = (int16_t)(maxBytes >> 1);
		}
	} else {
		outLen = (int16_t)(maxBytes >> 1);
	}

	if ((uint32_t)maxBytes < 2u * (((uint16_t)outLen + 1u) & 0x7FFFu))
		return IWNN_MAKE_ERR(0x82, 0x94);
	dst[outLen] = 0;
	return (int)outLen;
}

int IwnnExtGetSubWordAttr(void *const *dicDataPtr, struct IwnnWordStem *stem,
			  const int16_t *extra)
{
	struct IwnnDicFileHandle *handle;
	const uint32_t *hdrWords;
	const uint8_t *relSec;
	uint32_t relIdx;
	uint32_t candEntryIdx;
	uint32_t candTblOff;
	uint8_t *recPtr = NULL;
	uint16_t foreHinsi;
	uint16_t backHinsi;
	int16_t score;
	uint16_t yomiChar;
	uint16_t candChar;

	relIdx = (uint32_t)(uintptr_t)stem->addHeader;
	if (relIdx == 0)
		return IWNN_MAKE_ERR(0x85, 0x99);

	handle = (struct IwnnDicFileHandle *)*dicDataPtr;
	hdrWords = (const uint32_t *)handle->sections[0];
	relSec = (const uint8_t *)handle->sections[8];
	candEntryIdx = ReadBe24(&relSec[4u * relIdx - 3u]);

	stem->entryOffset = candEntryIdx;
	stem->matchPos = candEntryIdx;
	stem->subOffset = candEntryIdx;

	stem->addHeader = (void *)(uintptr_t)stem->entryData[0];
	stem->entryData[0] = stem->entryData[1];
	stem->entryData[1] = stem->entryData[2];
	stem->entryData[2] = stem->entryData[3];
	stem->entryData[3] = 0;
	stem->wordId = 0;

	candTblOff = IwnnSwap32(hdrWords[8]);
	if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * candEntryIdx - 10u,
				  10u, (void **)&recPtr) < 0)
		return IWNN_MAKE_ERR(0x85, 0xBD);

	foreHinsi = ExtractExtForeHinsi(handle, recPtr);
	backHinsi = ExtractExtBackHinsi(handle, recPtr);

	score = 0;
	if (*extra >= 0)
		score = (*extra <= 1000) ? *extra : 1000;

	yomiChar = (uint16_t)((recPtr[0] >> 1) & 0x3Fu);
	candChar = (uint16_t)((recPtr[4] >> 1) & 0x3Fu);
	if (candChar == 0)
		candChar = yomiChar;

	stem->yomiInfo = (uint16_t)((yomiChar & 0x7Fu) | (foreHinsi << 7));
	stem->stemInfo = (uint16_t)((candChar & 0x7Fu) | (backHinsi << 7));
	stem->dicScoreLow = (uint16_t)score;
	stem->dicMemType = 0;
	return 1;
}

int IwnnExtDeleteWord(struct IwnnClassState *state, struct IwnnWordStem *stem)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	uint8_t *addHdr = (uint8_t *)stem->dicHandle;
	(void)state;

	addHdr[IwnnSwap32(hdrWords[4]) + stem->entryOffset + 59u] = 0x40u;
	return 1;
}

int IwnnExtAddWord(struct IwnnClassState *state, struct IwnnWordStem *stem,
		   const void *wordParam, uint16_t dicIdx)
{
	const struct IwnnLearnAddParam *wp = (const struct IwnnLearnAddParam *)wordParam;
	struct IwnnDicInfo *dicInfo = &state->dicSet.dic[dicIdx];
	uint8_t *addMem = (uint8_t *)(uintptr_t)dicInfo->size;
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)dicInfo->handle;
	const uint32_t *hdrWords;
	uint8_t *addTarget;
	uint32_t candEntryIdx = 0;

	if (addMem == NULL)
		return 0;
	hdrWords = (const uint32_t *)handle->sections[0];

	if ((struct IwnnDicFileHandle *)stem->dicData == handle && stem->dicHandle != NULL) {
		uint8_t opMode = stem->stemOpFlags >> 4;
		addTarget = (uint8_t *)stem->dicHandle;
		if (opMode <= 1u) {
			candEntryIdx = stem->entryOffset;
		} else if (opMode <= 2u) {
			const uint8_t *relSec = (const uint8_t *)handle->sections[8];
			candEntryIdx = ReadBe24(&relSec[4u * stem->entryOffset - 3u]);
		} else {
			return 0;
		}
	} else {
		uint32_t blkLo = 0;
		uint32_t blkHi = 0;
		uint32_t lo = 0;
		uint32_t hi = 0;
		int dummyCnt = 0;
		uint16_t matchYomiChars = (uint16_t)(wp->yomiLen - wp->stemLen);
		uint16_t rawCandLen = (wp->candLen != 0) ? wp->candLen : wp->yomiLen;
		uint16_t matchCandChars = (uint16_t)(rawCandLen - wp->stemLen);
		uint32_t candTblOff = IwnnSwap32(hdrWords[8]);
		uint32_t idx;

		addTarget = addMem;
		if (IwnnExtLookupYomiBlock(handle, wp->yomi, (int16_t)matchYomiChars, &blkLo, &blkHi) < 0 ||
		    IwnnExtBinarySearchRange(handle, addMem, 0, blkLo, blkHi, wp->yomi,
					     (int16_t)matchYomiChars, 0, -1, &lo, &hi, &dummyCnt) < 0)
			return 0;

		for (idx = lo; idx <= hi; ++idx) {
			uint8_t *recPtr = NULL;
			struct IwnnExtStemMeta meta;
			uint16_t recCandChars;

			if (IwnnExtDicGetCachePtr(handle, 5u, candTblOff + 10u * idx - 10u,
						  10u, (void **)&recPtr) < 0)
				return 0;
			ExtFillStemMeta(handle, recPtr, &meta, 0, idx);
			recCandChars = (meta.candCharLen != 0) ? meta.candCharLen : meta.yomiCharLen;
			if (recCandChars == matchCandChars) {
				struct IwnnWordStem tmpStem;
				uint16_t candBuf[42];

				sce_paf_memset(&tmpStem, 0, sizeof(tmpStem));
				tmpStem.dicData = handle;
				tmpStem.entryOffset = idx;
				tmpStem.stemOpFlags = 0;
				if (IwnnExtGetCand(&tmpStem, candBuf, sizeof(candBuf)) >= 0 &&
				    IwnnStrNCmp(wp->cand, candBuf, (int16_t)recCandChars) == 0 &&
				    wp->yomiHinsi == meta.foreHinsi &&
				    wp->stemHinsi == meta.backHinsi) {
					candEntryIdx = idx;
					break;
				}
			}
		}
	}

	if (candEntryIdx != 0) {
		const uint32_t *addWords = (const uint32_t *)(void *)addTarget;
		const uint8_t *candFreqTbl = (const uint8_t *)handle->sections[10];
		uint8_t *freqPtr;
		uint8_t curFreq;
		uint8_t *slotByte;

		if (IwnnSwap32(addWords[28]) < candEntryIdx)
			return IWNN_MAKE_ERR(0x8C, 0x94);
		freqPtr = addTarget + IwnnSwap32(hdrWords[4]);
		slotByte = &freqPtr[candEntryIdx + 59u];
		curFreq = *slotByte & 0x3Fu;
		if (curFreq < 63u) {
			uint8_t seed = (uint8_t)((((int32_t)state->hdr.searchCounter * 37) % 251) + 1);
			state->hdr.searchCounter = seed;
			if (((int32_t)seed % 63) >= (int32_t)curFreq)
				++curFreq;
		}
		if (curFreq < 5u) {
			if ((candFreqTbl[2u * candEntryIdx - 1u] & 0xC0u) == 0 ||
			    (*slotByte & 0x40u) != 0)
				*slotByte = (uint8_t)((*slotByte & 0xC0u) | curFreq);
			else
				*slotByte = (uint8_t)(curFreq | 0x80u);
		} else {
			*slotByte = (uint8_t)(curFreq | 0x80u);
		}
		if (curFreq >= 63u)
			addTarget[24] |= 0x80u;
	}
	return 0;
}

int IwnnExtClearCache(struct IwnnClassState *state, void *handle, void *addMem)
{
	uint8_t *addBytes = (uint8_t *)addMem;
	const struct IwnnDicFileHandle *fh = (const struct IwnnDicFileHandle *)handle;
	const uint32_t *hdrWords = (const uint32_t *)fh->sections[0];
	const uint32_t *addWords = (const uint32_t *)addMem;
	uint32_t count;
	uint8_t *freqPtr;
	uint32_t i;
	(void)state;

	if ((addBytes[24] & 0x80u) == 0)
		return 0;

	count = IwnnSwap32(addWords[5]);
	freqPtr = addBytes + IwnnSwap32(hdrWords[4]) + 60u;
	for (i = 0; i < count; ++i) {
		uint8_t v = freqPtr[i];
		if ((v & 0x3Fu) != 0 || (v & 0xC0u) != 0) {
			uint8_t half = (uint8_t)((v & 0x3Fu) / 2u);
			if (half >= 5u)
				freqPtr[i] = (uint8_t)((v & 0xC0u) | ((v & 0x3Fu) >> 1));
			else
				freqPtr[i] = (uint8_t)(half | 0x40u);
		}
	}
	addBytes[24] = 0;
	return 1;
}

int IwnnExtGetSubInfo(struct IwnnClassState *state, struct IwnnWordStem *stem,
		      uint8_t idx, uint16_t *dst, uint32_t maxBytes)
{
	struct IwnnDicFileHandle *handle = (struct IwnnDicFileHandle *)stem->dicData;
	const uint32_t *hdrWords = (const uint32_t *)handle->sections[0];
	uint8_t opMode = stem->stemOpFlags >> 4;
	const void *const *subDicList = stem->addInfo;
	const uint32_t *subHdr;
	const uint8_t *subBytes;
	uint32_t entryIdx;
	const uint8_t *recPtr;
	uint32_t reqBytes;
	uint32_t charCount;
	(void)state;

	switch (opMode) {
	case 0:
	case 1:
		entryIdx = stem->entryOffset;
		subHdr = subDicList[idx];
		break;
	case 2:
	{
		const uint8_t *relSec = (const uint8_t *)handle->sections[8];
		entryIdx = ReadBe24(&relSec[4u * stem->entryOffset - 3u]);
		subHdr = subDicList[idx];
		break;
	}
	case 3:
	case 4:
	{
		uint8_t *relPtr = NULL;
		if (IwnnExtDicGetCachePtr(handle, 3u, IwnnSwap32(hdrWords[14]) + 4u * stem->entryOffset - 4u,
					  4u, (void **)&relPtr) < 0)
			return IWNN_MAKE_ERR(0x98, 0x9B);
		entryIdx = ReadBe24(&relPtr[1]);
		subHdr = subDicList[idx];
		break;
	}
	default:
		return IWNN_MAKE_ERR(0x98, 0x9B);
	}

	subBytes = (const uint8_t *)subHdr;
	recPtr = &subBytes[IwnnSwap32(subHdr[4]) + 6u * entryIdx];
	reqBytes = ((uint32_t)recPtr[-6] << 8) | (uint32_t)(recPtr[-5] & 0xFEu);
	charCount = (((uint32_t)recPtr[-6] << 8) | (uint32_t)recPtr[-5]) >> 1;

	if (maxBytes < reqBytes + 2u)
		return IWNN_MAKE_ERR(0x98, 0x94);
	if (idx == 0 && (IwnnSwap32(subHdr[9]) & 0x80u) != 0 && charCount > 40u)
		return IWNN_MAKE_ERR(0x98, 0x94);

	sce_paf_memcpy(dst, &subBytes[IwnnSwap32(subHdr[6]) + IwnnSwap32(*(const uint32_t *)(const void *)(recPtr - 4))],
		       reqBytes);
	((uint8_t *)dst)[reqBytes] = 0;
	((uint8_t *)dst)[reqBytes + 1u] = 0;
	return (int)charCount;
}
