#include "iwnn_internal.h"

#define IWNN_PREDICT_MAX_SLOTS	50u

static uint16_t ReadBitShort(const uint8_t *base, uint16_t bitPos, uint8_t width)
{
	uint32_t byteOff = (uint32_t)bitPos >> 3;
	int raw = ((int)base[byteOff] << 8) | base[byteOff + 1u];
	int shift = 16 - (int)width - (int)(bitPos & 7u);

	return (uint16_t)((raw >> shift) & (0xFFFF >> (16 - (int)width)));
}

static uint32_t ReadBitWord(const uint8_t *base, uint32_t bitPos, int16_t width)
{
	uint32_t raw = IwnnReadBe32(&base[(uint16_t)(bitPos >> 3)]);
	int shift = 32 - (int)width - (int)(bitPos & 7u);

	return (raw >> shift) & (0xFFFFFFFFu >> (32 - (int)width));
}

static uint8_t ReadTrieSymbolByte(const uint8_t *node, uint16_t bitPos)
{
	uint32_t byteOff = (uint32_t)bitPos >> 3;
	uint16_t raw = (uint16_t)(((uint16_t)node[byteOff] << 8) | node[byteOff + 1u]);

	return (uint8_t)(raw >> (8u - (bitPos & 7u)));
}

static inline uint8_t ReadRomNodeScoreByte(const uint8_t *dicBytes, const uint8_t *node)
{
	uint32_t scoreTblOff = IwnnReadBe32(&dicBytes[38]);
	uint8_t flagBit = dicBytes[51];
	int16_t idx = 0;

	if ((dicBytes[28] & 3u) != 0)
		flagBit = (uint8_t)(flagBit + 1u);
	if (dicBytes[50] != 0)
		idx = (int16_t)ReadBitShort(node, (uint16_t)(flagBit + 1u), dicBytes[50]);
	return dicBytes[scoreTblOff + idx];
}

static uint16_t ScaleRomScore(const struct IwnnWordStem *stem, uint8_t rawScore)
{
	int lo = (int)stem->loc.range.minScore;
	int hi = (int)stem->yomiInfo;

	return (uint16_t)(((int)rawScore * (hi - lo)) / 63 + lo);
}

static inline uint32_t RomCandAreaEnd(const uint8_t *dicBytes)
{
	if ((dicBytes[28] & 3u) != 0)
		return IwnnReadBe32(&dicBytes[82]);
	return IwnnReadBe32(&dicBytes[12]) + IwnnReadBe32(&dicBytes[16]) + 24u;
}

static inline uint32_t ReadRomRevEntryOff(const uint8_t *dicBytes, uint32_t idxBytesOffset)
{
	uint8_t width = dicBytes[89];
	const uint8_t *revTbl = &dicBytes[IwnnReadBe32(&dicBytes[82])];
	uint32_t raw = IwnnReadBe32(&revTbl[idxBytesOffset]);
	uint32_t shift = 32u - 8u * width;

	return (uint32_t)(((int32_t)raw >> shift) & (0xFFFFFFFFu >> shift));
}

static inline int LookupRomCharCode(const uint8_t *charTbl, uint8_t count, uint8_t width,
			     uint8_t hiByte, uint8_t loByte)
{
	int lo = 0;
	int hi = count;

	if (width == 1u)
		return -1;
	if (width == 2u) {
		while (lo <= hi) {
			int mid = (int16_t)((lo + hi) >> 1);
			const uint8_t *entry = &charTbl[2 * mid];
			if (hiByte == entry[0]) {
				if (loByte == entry[1])
					return (int16_t)(mid + 1);
				if (loByte >= entry[1])
					lo = (int16_t)(mid + 1);
				else
					hi = (int16_t)(mid - 1);
			} else if (hiByte >= entry[0]) {
				lo = (int16_t)(mid + 1);
			} else {
				hi = (int16_t)(mid - 1);
			}
		}
		return -1;
	}
	{
		int code = ((int)hiByte << 8) | loByte;
		while (lo <= hi) {
			int mid = (int16_t)((lo + hi) >> 1);
			int entryVal = charTbl[mid * width];
			if (code == entryVal)
				return (int16_t)(mid + 1);
			if (code >= entryVal)
				lo = (int16_t)(mid + 1);
			else
				hi = (int16_t)(mid - 1);
		}
		return -1;
	}
}

static inline uint32_t ReadTrieChildStep(const uint8_t *node, int16_t childBits)
{
	uint32_t bitPos = ((node[0] & 0x10u) != 0) ? 8u : 4u;

	return ReadBitWord(node, bitPos, childBits);
}

static inline uint16_t ReadRomNodeForeHinsiEx(const uint8_t *dicBytes, const uint8_t *node,
					      uint8_t flagBit, uint8_t hinsiWidth)
{
	const uint8_t *p = &dicBytes[IwnnReadBe32(&dicBytes[29])];
	uint32_t foreBits = dicBytes[48];

	if (foreBits != 0)
		p += hinsiWidth * ReadBitShort(node, (uint16_t)(flagBit + dicBytes[50] + 1u), (uint8_t)foreBits);
	return (hinsiWidth == 2u) ? IwnnReadBe16(p) : p[0];
}

static inline uint16_t ReadRomNodeBackHinsiEx(const uint8_t *dicBytes, const uint8_t *node,
					      uint8_t flagBit, uint8_t hinsiWidth)
{
	uint32_t hinsiOff = IwnnReadBe32(&dicBytes[29]);
	int16_t baseBack = (int16_t)IwnnReadBe16(&dicBytes[33]);
	uint32_t backBits = dicBytes[49];
	const uint8_t *p = &dicBytes[hinsiOff + hinsiWidth * baseBack];

	if (backBits != 0)
		p += hinsiWidth * ReadBitShort(node, (uint16_t)(flagBit + dicBytes[50] + dicBytes[48] + 1u),
					       (uint8_t)backBits);
	return (hinsiWidth == 2u) ? IwnnReadBe16(p) : p[0];
}

static inline void ReadRomNodeHinsi(const uint8_t *dicBytes, const uint8_t *node,
			     uint16_t *outFore, uint16_t *outBack)
{
	uint8_t flagBit = dicBytes[51];
	uint8_t hinsiWidth = dicBytes[37];

	if ((dicBytes[28] & 3u) != 0)
		flagBit = (uint8_t)(flagBit + 1u);
	if (outFore != NULL)
		*outFore = ReadRomNodeForeHinsiEx(dicBytes, node, flagBit, hinsiWidth);
	if (outBack != NULL)
		*outBack = ReadRomNodeBackHinsiEx(dicBytes, node, flagBit, hinsiWidth);
}

static int IwnnRomCalcNodeSize(const uint8_t *dicBytes, const uint8_t *node)
{
	uint8_t flagBit = dicBytes[51];
	uint8_t lenBits = dicBytes[47];
	uint32_t bitPos;
	uint16_t candLen;
	uint16_t extraLen = 0;

	if ((dicBytes[28] & 3u) != 0)
		flagBit = (uint8_t)(flagBit + 1u);
	bitPos = (uint32_t)flagBit + dicBytes[50] + dicBytes[48] + dicBytes[49] + 1u;
	candLen = ReadBitShort(node, (uint16_t)bitPos, lenBits);
	bitPos += lenBits;
	if ((dicBytes[28] & 0x80u) != 0 && (node[0] & 0x80u) != 0) {
		uint8_t yBits = dicBytes[53];
		extraLen = ReadBitShort(node, (uint16_t)bitPos, yBits);
		bitPos += yBits;
	}
	return (int16_t)((uint8_t)((bitPos + 7u) >> 3) + candLen + extraLen);
}

static uint16_t IwnnRomReadCandLen(const uint8_t *dicBytes, const uint8_t *node,
				   struct IwnnWordAttr *outMeta)
{
	int flagBit = dicBytes[51];
	uint8_t lenBits = dicBytes[47];
	uint32_t bitPos;
	uint16_t candLen;
	uint16_t *metaWords = (uint16_t *)(void *)outMeta;

	if ((dicBytes[28] & 3u) != 0)
		++flagBit;
	bitPos = (uint32_t)flagBit + dicBytes[50] + dicBytes[48] + dicBytes[49] + 1u;
	candLen = ReadBitShort(node, (uint16_t)bitPos, lenBits);
	bitPos += lenBits;
	if ((dicBytes[28] & 0x80u) != 0 && (node[0] & 0x80u) != 0) {
		uint8_t yBits = dicBytes[53];
		metaWords[6] = ReadBitShort(node, (uint16_t)bitPos, yBits);
		bitPos += yBits;
	} else {
		metaWords[6] = 0;
	}
	return (uint16_t)((uint8_t)((bitPos + 7u) >> 3) + candLen);
}

static int IwnnRomCompareYomi(const uint8_t *dicBytes, const uint8_t *keyStr,
			      uint8_t keyChars, const uint8_t *nodeStr,
			      uint8_t nodeLen, uint8_t maskedFlag,
			      uint16_t *outMatchChars)
{
	const uint8_t *charTbl = &dicBytes[IwnnReadBe32(&dicBytes[66])];
	uint8_t useCharTbl = dicBytes[70];
	uint8_t charWidth = dicBytes[71];
	uint16_t matched = 0;
	uint16_t pos = 0;
	uint16_t maskedBuf[3];
	uint16_t unitBuf[3];

	*outMatchChars = 0;
	if (useCharTbl != 0) {
		while (keyChars != 0 && pos < nodeLen) {
			const uint8_t *src = &charTbl[(int)nodeStr[pos] * charWidth - charWidth];
			uint16_t *cmpPtr;

			if (charWidth == 2u) {
				uint8_t *ub = (uint8_t *)(void *)unitBuf;
				ub[0] = src[0];
				ub[1] = src[1];
				unitBuf[1] = 0;
			} else {
				unitBuf[0] = src[0];
				unitBuf[1] = 0;
			}
			cmpPtr = unitBuf;
			if (maskedFlag != 0) {
				IwnnHiraganaToKatakana(unitBuf, maskedBuf, 1u);
				cmpPtr = maskedBuf;
			}
			if (*(const uint16_t *)keyStr != cmpPtr[0]) {
				const uint8_t *ba = keyStr;
				const uint8_t *bb = (const uint8_t *)(void *)cmpPtr;
				if (ba[0] == bb[0])
					return (int16_t)(ba[1] - bb[1]);
				return (int16_t)(ba[0] - bb[0]);
			}
			matched = (uint16_t)(*outMatchChars + 1u);
			*outMatchChars = matched;
			keyStr += 2;
			++pos;
			if (matched >= keyChars)
				break;
		}
	} else {
		while (keyChars != 0 && pos < nodeLen) {
			const uint8_t *src = &nodeStr[pos];
			uint16_t *cmpPtr;

			if (maskedFlag != 0) {
				uint8_t *ub = (uint8_t *)(void *)unitBuf;
				ub[0] = src[0];
				ub[1] = src[1];
				unitBuf[1] = 0;
				IwnnHiraganaToKatakana(unitBuf, maskedBuf, 1u);
				cmpPtr = maskedBuf;
			} else {
				uint8_t *mb = (uint8_t *)(void *)maskedBuf;
				mb[0] = src[0];
				mb[1] = src[1];
				maskedBuf[1] = 0;
				cmpPtr = maskedBuf;
			}
			if (*(const uint16_t *)keyStr != cmpPtr[0]) {
				const uint8_t *ba = keyStr;
				const uint8_t *bb = (const uint8_t *)(void *)cmpPtr;
				if (ba[0] == bb[0])
					return (int16_t)(ba[1] - bb[1]);
				return (int16_t)(ba[0] - bb[0]);
			}
			matched = (uint16_t)(*outMatchChars + 1u);
			*outMatchChars = matched;
			keyStr += 2;
			pos = (uint16_t)(pos + 2u);
			if (matched >= keyChars)
				break;
		}
	}
	if (keyChars == matched) {
		if (nodeLen != pos)
			*outMatchChars = (uint16_t)(keyChars + 1u);
		return 0;
	}
	return 1;
}

static int IwnnRomForwardSearch(const struct IwnnSearchKey *key, struct IwnnWordStem *stem)
{
	const uint8_t *dicBytes = (const uint8_t *)stem->dicData;
	const uint8_t *trieRoot = &dicBytes[IwnnReadBe32(&dicBytes[72])];
	const uint8_t *trieStart = &trieRoot[IwnnReadBe32(&dicBytes[78])];
	const uint8_t *charTbl = &dicBytes[IwnnReadBe32(&dicBytes[66])];
	uint32_t candBase = IwnnReadBe32(&dicBytes[43]);
	uint8_t childBits = dicBytes[77];
	uint8_t leafBits = dicBytes[76];
	uint8_t charWidth = dicBytes[71];
	uint8_t useCharTbl = dicBytes[70];
	uint8_t charCount = dicBytes[70];
	const uint16_t *keyWords = key->reading;
	const uint8_t *keyBytes = (const uint8_t *)keyWords;
	int remainBytes = 2 * (int)(key->readingLen & 0x7FFFu);
	const uint8_t *curNode = trieStart;
	const uint8_t *matchedNode = NULL;
	int symIdx = 0;
	int rolledOver = 0;
	uint8_t span = 1;
	uint32_t leafOff;

	if (key->operation == 1u && keyWords[0] == 0) {
		matchedNode = trieRoot;
	} else if (remainBytes > 0) {
		while (1) {
			uint8_t symByte;
			const uint8_t *nextKey;
			int nextRemain;

			if (useCharTbl != 0) {
				int code;
				if (charWidth == 1u) {
					stem->stemOpFlags = 4;
					return 0;
				}
				code = LookupRomCharCode(charTbl, charCount, charWidth,
							 keyBytes[0], keyBytes[1]);
				if (code < 0) {
					stem->stemOpFlags = 4;
					return 0;
				}
				symByte = (uint8_t)code;
				nextKey = keyBytes + 2;
				nextRemain = remainBytes - 2;
			} else {
				symByte = keyBytes[0];
				nextKey = keyBytes + 1;
				nextRemain = remainBytes - 1;
			}
			remainBytes = nextRemain;
			keyBytes = nextKey;

			while (curNode < dicBytes + candBase) {
				uint32_t bitPos = 4u;
				uint8_t nodeSym;

				span = 1u;
				if ((curNode[0] & 0x10u) != 0) {
					span = (uint8_t)((curNode[0] & 0x0Fu) + 2u);
					bitPos = 8u;
				}
				if ((curNode[0] & 0x40u) != 0)
					bitPos += childBits;
				if ((curNode[0] & 0x20u) != 0)
					bitPos += leafBits;
				nodeSym = ReadTrieSymbolByte(curNode, bitPos + 8u * (uint32_t)symIdx);
				if (symByte == nodeSym)
					break;
				if ((curNode[0] & 0x80u) != 0 || symByte <= nodeSym || symIdx != 0) {
					if (curNode != trieStart || rolledOver != 0 || symByte >= nodeSym ||
					    symIdx != 0 || trieRoot == trieStart) {
						stem->stemOpFlags = 4;
						return 0;
					}
					symIdx = 0;
					curNode = trieRoot;
					rolledOver = 1;
				} else {
					curNode += (uint8_t)((bitPos + 8u * span + 7u) >> 3);
					if (curNode == trieStart) {
						stem->stemOpFlags = 4;
						return 0;
					}
				}
			}
			if (span <= (uint16_t)(symIdx + 1)) {
				matchedNode = curNode;
				symIdx = 0;
				if (remainBytes == 0)
					break;
				if ((curNode[0] & 0x40u) == 0) {
					stem->stemOpFlags = 4;
					return 0;
				}
				curNode += ReadTrieChildStep(curNode, childBits);
			} else {
				if (remainBytes == 0) {
					if (key->operation != 1u) {
						stem->stemOpFlags = 3;
						return 0;
					}
					matchedNode = curNode;
					break;
				}
				symIdx = (uint8_t)(symIdx + 1);
			}
		}
	}

	if (matchedNode == NULL) {
		stem->stemOpFlags = 3;
		return 0;
	}
	if ((matchedNode[0] & 0x20u) == 0) {
		if (key->operation != 1u) {
			stem->stemOpFlags = 3;
			return 0;
		}
		curNode = matchedNode;
		while ((curNode[0] & 0x20u) == 0) {
			if ((curNode[0] & 0x40u) == 0) {
				stem->stemOpFlags = 3;
				return 0;
			}
			curNode += ReadTrieChildStep(curNode, childBits);
		}
		matchedNode = curNode;
	}

	{
		uint32_t bitPos = ((matchedNode[0] & 0x10u) != 0) ? 8u : 4u;
		if ((matchedNode[0] & 0x40u) != 0)
			bitPos += childBits;
		leafOff = ReadBitWord(matchedNode, bitPos, leafBits);
	}
	stem->entryOffset = 0;
	stem->matchPos = leafOff;
	if (key->operation != 1u)
		return 1;

	{
		uint32_t endOff = leafOff;
		const uint8_t *walkNode;

		int walkOk = 1;

		if (keyWords[0] != 0) {
			if ((matchedNode[0] & 0x40u) == 0)
				walkOk = 0;
			else
				walkNode = matchedNode + ReadTrieChildStep(matchedNode, childBits);
		} else {
			walkNode = trieStart;
		}
		while (walkOk && walkNode < dicBytes + candBase) {
			uint32_t bitPos;
			uint32_t symBits;
			if ((walkNode[0] & 0x80u) != 0) {
				if ((walkNode[0] & 0x40u) != 0) {
					walkNode += ReadTrieChildStep(walkNode, childBits);
					continue;
				}
				if ((walkNode[0] & 0x20u) == 0)
					return IWNN_MAKE_ERR(0x22, 0x62);
				bitPos = ((walkNode[0] & 0x10u) != 0) ? 8u : 4u;
				endOff = ReadBitWord(walkNode, bitPos, leafBits);
				break;
			}
			bitPos = 4u;
			symBits = 8u;
			if ((walkNode[0] & 0x10u) != 0) {
				bitPos = 8u;
				symBits = 8u * (uint8_t)((walkNode[0] & 0x0Fu) + 2u);
			}
			if ((walkNode[0] & 0x40u) != 0)
				bitPos += childBits;
			if ((walkNode[0] & 0x20u) != 0)
				bitPos += leafBits;
			walkNode += (uint8_t)((bitPos + symBits + 7u) >> 3);
		}

		{
			const uint8_t *candBasePtr = dicBytes + candBase;
			const uint8_t *endPtr = candBasePtr + endOff;
			const uint8_t *curPtr = candBasePtr + leafOff;
			uint8_t bestScore = ReadRomNodeScoreByte(dicBytes, curPtr);
			uint32_t bestRel = 0;

			while ((endPtr[0] & 0x80u) == 0)
				endPtr += IwnnRomCalcNodeSize(dicBytes, endPtr);
			stem->subOffset = (uint32_t)(endPtr - candBasePtr);

			if (key->mode == 0) {
				uint32_t rel = (uint32_t)IwnnRomCalcNodeSize(dicBytes, curPtr);
				const uint8_t *p = curPtr + rel;
				while (p <= endPtr) {
					uint8_t sc = ReadRomNodeScoreByte(dicBytes, p);
					int step;
					if (sc > bestScore) {
						bestScore = sc;
						bestRel = rel;
					}
					step = IwnnRomCalcNodeSize(dicBytes, p);
					p += step;
					rel += (uint32_t)step;
				}
			}
			stem->entryOffset = bestRel;
			stem->loc.range.score = ScaleRomScore(stem, bestScore);
			return 1;
		}
	}
}

static int IwnnRomNextForward(const struct IwnnSearchKey *key, struct IwnnWordStem *stem)
{
	const uint8_t *dicBytes = (const uint8_t *)stem->dicData;
	const uint8_t *candBase = &dicBytes[IwnnReadBe32(&dicBytes[43])];
	const uint8_t *node = &candBase[stem->matchPos + stem->entryOffset];
	const uint8_t *endPtr;
	int16_t deltaOff = 0;

	if ((stem->stemOpFlags & 0x0Fu) != 1u) {
		int step;
		if ((node[0] & 0x80u) != 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		step = IwnnRomCalcNodeSize(dicBytes, node);
		dicBytes = (const uint8_t *)stem->dicData;
		node += step;
		deltaOff = (int16_t)step;
	}
	endPtr = dicBytes + RomCandAreaEnd(dicBytes);
	{
		uint8_t flagBit = dicBytes[51];
		uint8_t hinsiWidth = dicBytes[37];
		if ((dicBytes[28] & 3u) != 0)
			flagBit = (uint8_t)(flagBit + 1u);
		while (node < endPtr) {
			uint16_t foreHinsi = (key->hinsiFore != NULL) ? ReadRomNodeForeHinsiEx(dicBytes, node, flagBit, hinsiWidth) : 0;
			uint16_t backHinsi = (key->hinsiBack != NULL) ? ReadRomNodeBackHinsiEx(dicBytes, node, flagBit, hinsiWidth) : 0;
			if (IwnnCheckHinsiFilter(key, foreHinsi, backHinsi) != 0) {
				const uint8_t *curDic;
				int hi;
				int lo;
				uint8_t sc;
				stem->stemOpFlags = 2;
				stem->entryOffset += (uint32_t)deltaOff;
				curDic = (const uint8_t *)stem->dicData;
				stem->depth = 16;
				hi = (int)stem->yomiInfo;
				lo = (int)stem->loc.range.minScore;
				sc = ReadRomNodeScoreByte(curDic, node);
				stem->loc.range.score = (uint16_t)(((int)sc * (hi - lo)) / 63 + lo);
				return 1;
			}
			if ((node[0] & 0x80u) != 0) {
				stem->stemOpFlags = 3;
				return 0;
			}
			{
				int step = IwnnRomCalcNodeSize((const uint8_t *)stem->dicData, node);
				dicBytes = (const uint8_t *)stem->dicData;
				node += step;
				deltaOff = (int16_t)(deltaOff + step);
			}
		}
	}
	stem->stemOpFlags = 3;
	return 0;
}

static int IwnnRomStepForward(const struct IwnnSearchKey *key, struct IwnnWordStem *stem)
{
	const uint8_t *dicBytes;
	const uint8_t *candBase;
	const uint8_t *curNode;
	const uint8_t *leafEnd;
	const uint8_t *areaEnd;
	uint32_t rel;
	int16_t bestScore = -1;
	uint32_t bestRel = 0;
	const uint8_t *startNode;
	uint8_t wrapped = 0;

	rel = stem->entryOffset;
	if ((stem->stemOpFlags & 0x0Fu) == 1u) {
		stem->stemOpFlags = 2;
		stem->depth = 16;
		return 1;
	}
	dicBytes = (const uint8_t *)stem->dicData;
	candBase = &dicBytes[IwnnReadBe32(&dicBytes[43])];
	curNode = &candBase[stem->matchPos + rel];
	startNode = curNode;
	leafEnd = &candBase[stem->subOffset];
	areaEnd = dicBytes + RomCandAreaEnd(dicBytes);

	if (key->mode == 0) {
		if (curNode >= areaEnd) {
			stem->stemOpFlags = 3;
			return 0;
		}
		while (1) {
			int step = IwnnRomCalcNodeSize(dicBytes, curNode);
			int16_t candScore;

			curNode += step;
			rel += (uint32_t)step;
			dicBytes = (const uint8_t *)stem->dicData;
			if (curNode > leafEnd) {
				if ((int16_t)stem->loc.range.score == 0) {
					stem->stemOpFlags = 3;
					return 0;
				}
				if (wrapped == 1u) {
					stem->stemOpFlags = 3;
					return 0;
				}
				stem->loc.range.score = (uint16_t)((int16_t)stem->loc.range.score - 1);
				curNode = &candBase[stem->matchPos];
				rel = 0;
				wrapped = 1u;
			}
			if (bestScore != -1 && curNode == startNode) {
				stem->stemOpFlags = 2;
				stem->depth = 16;
				stem->entryOffset = bestRel;
				stem->loc.range.score = (uint16_t)bestScore;
				return 1;
			}
			candScore = (int16_t)ScaleRomScore(stem, ReadRomNodeScoreByte(dicBytes, curNode));
			if (candScore == (int16_t)stem->loc.range.score) {
				stem->depth = 16;
				stem->stemOpFlags = 2;
				stem->entryOffset = rel;
				return 1;
			}
			if (candScore < (int16_t)stem->loc.range.score &&
			    ((candScore == bestScore && rel < bestRel) || candScore > bestScore)) {
				bestScore = candScore;
				bestRel = rel;
			}
			if (curNode >= areaEnd) {
				stem->stemOpFlags = 3;
				return 0;
			}
		}
	} else {
		int step = IwnnRomCalcNodeSize(dicBytes, curNode);
		if (&curNode[step] <= leafEnd) {
			uint8_t sc = ReadRomNodeScoreByte((const uint8_t *)stem->dicData, &curNode[step]);
			stem->stemOpFlags = 2;
			stem->entryOffset = rel + (uint32_t)step;
			stem->depth = 16;
			stem->loc.range.score = ScaleRomScore(stem, sc);
			return 1;
		}
		stem->stemOpFlags = 3;
		return 0;
	}
}

static int IwnnRomNextExact(const struct IwnnSearchKey *key, struct IwnnWordStem *stem)
{
	const uint8_t *dicBytes = (const uint8_t *)stem->dicData;
	const uint8_t *revTbl = &dicBytes[IwnnReadBe32(&dicBytes[82])];
	uint32_t count = IwnnReadBe32(&dicBytes[86]) >> 8;
	uint8_t width = dicBytes[89];
	const uint8_t *revEnd = &revTbl[count * width];
	const uint8_t *revPtr = &revTbl[stem->entryOffset];
	uint32_t deltaOff = 0;
	const uint8_t *node;
	uint8_t flagBit;
	uint8_t lenBits;
	uint32_t candBitPos;
	uint16_t lenVal;
	uint32_t subOff;
	struct IwnnWordAttr meta;
	uint16_t *metaWords = (uint16_t *)(void *)&meta;
	uint16_t cmpLen;

	if ((stem->stemOpFlags & 0x0Fu) == 1u) {
		const uint8_t *candBase = &dicBytes[IwnnReadBe32(&dicBytes[43])];
		node = &candBase[ReadRomRevEntryOff(dicBytes, stem->entryOffset)];
	} else {
		const uint8_t *candBase;

		revPtr += width;
		deltaOff = width;
		if (revPtr >= revEnd) {
			stem->stemOpFlags = 3;
			return 0;
		}
		candBase = &dicBytes[IwnnReadBe32(&dicBytes[43])];
		node = &candBase[ReadRomRevEntryOff(dicBytes, stem->entryOffset + deltaOff)];
		flagBit = dicBytes[51];
		if ((dicBytes[28] & 3u) != 0)
			flagBit = (uint8_t)(flagBit + 1u);
		lenBits = dicBytes[47];
		candBitPos = (uint32_t)flagBit + dicBytes[50] + dicBytes[48] + dicBytes[49] + 1u;
		lenVal = ReadBitShort(node, (uint16_t)candBitPos, lenBits);
		{
			uint32_t nextBit = candBitPos + lenBits;
			if ((dicBytes[28] & 0x80u) != 0 && (node[0] & 0x80u) != 0)
				nextBit += dicBytes[53];
			subOff = (uint8_t)((nextBit + 7u) >> 3);
		}
		if (lenVal != 0) {
			if (2u * key->readingLen != lenVal ||
			    sce_paf_memcmp(key->reading, &node[subOff], lenVal) != 0) {
				stem->stemOpFlags = 3;
				return 0;
			}
		} else {
			const uint8_t *leaf = node;
			const uint8_t *orig = node;
			uint16_t yOff;

			while ((leaf[0] & 0x80u) == 0)
				leaf += IwnnRomCalcNodeSize((const uint8_t *)stem->dicData, leaf);
			yOff = IwnnRomReadCandLen((const uint8_t *)stem->dicData, leaf, &meta);
			if (IwnnRomCompareYomi((const uint8_t *)stem->dicData,
					       (const uint8_t *)key->reading,
					       (uint8_t)key->readingLen, &leaf[yOff],
					       (uint8_t)metaWords[6], orig[0] & 0x40u, &cmpLen) != 0 ||
			    key->readingLen != cmpLen) {
				stem->stemOpFlags = 3;
				return 0;
			}
			node = orig;
		}
	}

	{
		uint8_t hinsiFlagBit = dicBytes[51];
		uint8_t hinsiWidth = dicBytes[37];
		if ((dicBytes[28] & 3u) != 0)
			hinsiFlagBit = (uint8_t)(hinsiFlagBit + 1u);
		while (revPtr < revEnd) {
			uint16_t foreHinsi;
			uint16_t backHinsi;
			const uint8_t *candBase;

			dicBytes = (const uint8_t *)stem->dicData;
			foreHinsi = (key->hinsiFore != NULL) ? ReadRomNodeForeHinsiEx(dicBytes, node, hinsiFlagBit, hinsiWidth) : 0;
			backHinsi = (key->hinsiBack != NULL) ? ReadRomNodeBackHinsiEx(dicBytes, node, hinsiFlagBit, hinsiWidth) : 0;
			if (IwnnCheckHinsiFilter(key, foreHinsi, backHinsi) != 0) {
				uint8_t sc;
				stem->stemOpFlags = 2;
				stem->entryOffset += deltaOff;
				stem->depth = 16;
				sc = ReadRomNodeScoreByte((const uint8_t *)stem->dicData, node);
				stem->loc.range.score = ScaleRomScore(stem, sc);
				return 1;
			}
		revPtr += width;
		deltaOff += width;
		if (revPtr >= revEnd) {
			stem->stemOpFlags = 3;
			return 0;
		}
		dicBytes = (const uint8_t *)stem->dicData;
		candBase = &dicBytes[IwnnReadBe32(&dicBytes[43])];
		node = &candBase[ReadRomRevEntryOff(dicBytes, stem->entryOffset + deltaOff)];
		flagBit = dicBytes[51];
		if ((dicBytes[28] & 3u) != 0)
			flagBit = (uint8_t)(flagBit + 1u);
		lenBits = dicBytes[47];
		candBitPos = (uint32_t)flagBit + dicBytes[50] + dicBytes[48] + dicBytes[49] + 1u;
		lenVal = ReadBitShort(node, (uint16_t)candBitPos, lenBits);
		{
			uint32_t nextBit = candBitPos + lenBits;
			if ((dicBytes[28] & 0x80u) != 0 && (node[0] & 0x80u) != 0)
				nextBit += dicBytes[53];
			subOff = (uint8_t)((nextBit + 7u) >> 3);
		}
		if (lenVal != 0) {
			if (2u * key->readingLen != lenVal ||
			    sce_paf_memcmp(key->reading, &node[subOff], lenVal) != 0) {
				stem->stemOpFlags = 3;
				return 0;
			}
		} else {
			const uint8_t *leaf = node;
			const uint8_t *orig = node;
			uint16_t yOff;

			while ((leaf[0] & 0x80u) == 0)
				leaf += IwnnRomCalcNodeSize((const uint8_t *)stem->dicData, leaf);
			yOff = IwnnRomReadCandLen((const uint8_t *)stem->dicData, leaf, &meta);
			if (IwnnRomCompareYomi((const uint8_t *)stem->dicData,
					       (const uint8_t *)key->reading,
					       (uint8_t)key->readingLen, &leaf[yOff],
					       (uint8_t)metaWords[6], orig[0] & 0x40u, &cmpLen) != 0 ||
			    key->readingLen != cmpLen) {
				stem->stemOpFlags = 3;
				return 0;
			}
			node = orig;
		}
	}
	}
	stem->stemOpFlags = 3;
	return 0;
}

static int IwnnRomPredictGetScore(const uint8_t *candBase, uint32_t areaEndAbs,
				  struct IwnnWordStem *stem,
				  struct IwnnSearchCache *cache, uint16_t slotIdx)
{
	int16_t targetScore = (int16_t)stem->loc.range.score;
	struct IwnnSearchCacheSlot *slot = &cache->slots[slotIdx];
	uint32_t rel = slot->candBest;
	const uint8_t *dicBytes;
	int16_t bestScore = -1;
	uint32_t bestRel = 0;
	const uint8_t *curNode;
	const uint8_t *startNode;
	const uint8_t *leafEnd;
	uint8_t wrapped = 0;
	int ret = -1;

	if (rel == 0xFFFFFFFFu)
		return ret;
	curNode = candBase + slot->candStart + rel;
	startNode = curNode;
	leafEnd = candBase + slot->candEnd;
	dicBytes = (const uint8_t *)stem->dicData;
	while ((uintptr_t)curNode < areaEndAbs) {
		int step = IwnnRomCalcNodeSize(dicBytes, curNode);
		int16_t sc;

		dicBytes = (const uint8_t *)stem->dicData;
		curNode += step;
		rel += (uint32_t)step;
		if (curNode > leafEnd) {
			if (targetScore == 0 || wrapped == 1u) {
				slot->candBest = 0xFFFFFFFFu;
				return ret;
			}
			--targetScore;
			rel = 0;
			wrapped = 1u;
			curNode = candBase + slot->candStart;
		}
		if (bestScore != -1 && curNode == startNode) {
			slot->candBest = bestRel;
			return bestScore;
		}
		sc = (int16_t)ScaleRomScore(stem, ReadRomNodeScoreByte(dicBytes, curNode));
		if (sc == targetScore) {
			slot->candBest = rel;
			return sc;
		}
		if (sc < targetScore && (sc > bestScore || (sc == bestScore && rel < bestRel))) {
			bestScore = sc;
			bestRel = rel;
		}
	}
	slot->candBest = 0xFFFFFFFFu;
	return ret;
}

static int IwnnRomPredictProbe(uint8_t op, const uint8_t *prevLeaf, const uint8_t *curNode,
			       uint16_t prefixPos, const uint8_t *keyBytes, int16_t keyCharBytes,
			       const uint8_t *trieRoot, const uint8_t *trieStart,
			       uint8_t childBits, uint8_t leafBits, uint32_t candBaseAbs,
			       int16_t charCount, uint16_t charWidth,
			       const uint8_t *charTbl, struct IwnnSearchCacheSlot *outSlot,
			       const uint8_t **outLeaf, uint32_t *outCandOff)
{
	const uint8_t *lastMatched = prevLeaf;
	int symIdx = prefixPos;
	int16_t remainBytes = (int16_t)(2 * (keyCharBytes & 0x7FFFu));
	const uint8_t *cursor = keyBytes;
	int rolledOver = 0;
	uint8_t span = 1u;

	*outLeaf = NULL;
	outSlot->prefixPos = 0;
	if (remainBytes != 0) {
		while (1) {
			uint8_t symByte;
			if (charCount != 0) {
				int code;
				if (charWidth == 1u)
					return -1;
				code = LookupRomCharCode(charTbl, (uint8_t)charCount,
							 (uint8_t)charWidth, cursor[0], cursor[1]);
				if (code < 0)
					return -1;
				symByte = (uint8_t)code;
				cursor += 2;
				remainBytes = (int16_t)(remainBytes - 2);
			} else {
				symByte = cursor[0];
				cursor += 1;
				remainBytes = (int16_t)(remainBytes - 1);
			}

			while ((uintptr_t)curNode < candBaseAbs) {
				uint32_t bitPos = 4u;
				uint8_t nodeSym;

				span = 1u;
				if ((curNode[0] & 0x10u) != 0) {
					span = (uint8_t)((curNode[0] & 0x0Fu) + 2u);
					bitPos = 8u;
				}
				if ((curNode[0] & 0x40u) != 0)
					bitPos += childBits;
				if ((curNode[0] & 0x20u) != 0)
					bitPos += leafBits;
				nodeSym = ReadTrieSymbolByte(curNode, bitPos + 8u * (uint32_t)symIdx);
				if (symByte == nodeSym)
					break;
				if ((curNode[0] & 0x80u) != 0 || symByte <= nodeSym || symIdx != 0) {
					if (curNode != trieStart || rolledOver != 0 ||
					    symByte >= nodeSym || symIdx != 0 || trieRoot == trieStart)
						return -1;
					rolledOver = 1;
					symIdx = 0;
					curNode = trieRoot;
				} else {
					curNode += (uint8_t)((bitPos + 8u * span + 7u) >> 3);
					if (curNode == trieStart)
						return -1;
				}
			}
			if (span <= (uint16_t)(symIdx + 1)) {
				symIdx = 0;
				outSlot->trieStart = curNode;
				lastMatched = curNode;
				if (remainBytes == 0) {
					*outLeaf = curNode;
					if ((curNode[0] & 0x40u) != 0) {
						curNode += ReadTrieChildStep(curNode, childBits);
						outSlot->trieNext = curNode;
					} else {
						outSlot->trieNext = curNode;
					}
					break;
				}
				if ((curNode[0] & 0x40u) == 0)
					return -1;
				curNode += ReadTrieChildStep(curNode, childBits);
				outSlot->trieNext = curNode;
			} else if (remainBytes == 0) {
				if (op == 1u) {
					outSlot->trieStart = curNode;
					outSlot->trieNext = curNode;
					outSlot->prefixPos = (uint16_t)(symIdx + 1);
					lastMatched = curNode;
					break;
				}
				return -2;
			} else {
				symIdx = (uint16_t)(symIdx + 1);
			}
		}
	}

	if (*outLeaf == NULL)
		*outLeaf = curNode;
	if (lastMatched == NULL)
		return -2;
	if ((lastMatched[0] & 0x20u) == 0) {
		const uint8_t *walk;
		int foundLeaf = 0;

		if (op != 1u)
			return -2;
		walk = lastMatched;
		while ((walk[0] & 0x40u) != 0) {
			walk += ReadTrieChildStep(walk, childBits);
			lastMatched = walk;
			if ((walk[0] & 0x20u) != 0) {
				foundLeaf = 1;
				break;
			}
		}
		if (!foundLeaf)
			return -2;
	}

	{
		uint32_t bitPos = ((lastMatched[0] & 0x10u) != 0) ? 8u : 4u;
		if ((lastMatched[0] & 0x40u) != 0)
			bitPos += childBits;
		*outCandOff = ReadBitWord(lastMatched, bitPos, leafBits);
	}
	return 1;
}

static int IwnnRomPredictFindBestLeaf(const uint16_t *keyYomi, const uint8_t *matchedNode,
				      const uint8_t *walkNode, uint32_t candBaseAbs,
				      int16_t childBits, int16_t leafBits,
				      uint32_t fallbackOff, const uint8_t *dicBytes,
				      uint32_t *outEndOff)
{
	uint32_t endOff = fallbackOff;
	const uint8_t *endPtr;
	int walkActive = 1;

	if (keyYomi[0] != 0) {
		uint8_t hdr = matchedNode[0];
		if ((hdr & 0x40u) == 0) {
			walkActive = 0;
		} else {
			uint32_t bitPos = ((hdr & 0x10u) != 0) ? 8u : 4u;
			walkNode = matchedNode + ReadBitWord(matchedNode, bitPos, childBits);
		}
	}

	if (walkActive) {
		while ((uintptr_t)walkNode < candBaseAbs) {
			uint8_t hdr = walkNode[0];
			uint16_t bitPos;
			uint32_t symBits;
			if ((hdr & 0x80u) != 0) {
				if ((hdr & 0x40u) != 0) {
					uint32_t bpos = ((hdr & 0x10u) != 0) ? 8u : 4u;
					walkNode += ReadBitWord(walkNode, bpos, childBits);
					continue;
				}
				if ((hdr & 0x20u) == 0)
					return IWNN_MAKE_ERR(0x22, 0x62);
				{
					uint32_t bpos = ((hdr & 0x10u) != 0) ? 8u : 4u;
					endOff = ReadBitWord(walkNode, bpos, leafBits);
				}
				break;
			}
			bitPos = 4u;
			symBits = 8u;
			if ((hdr & 0x10u) != 0) {
				bitPos = 8u;
				symBits = 8u * (uint8_t)((hdr & 0x0Fu) + 2u);
			}
			if ((hdr & 0x40u) != 0)
				bitPos = (uint16_t)(bitPos + childBits);
			if ((hdr & 0x20u) != 0)
				bitPos = (uint16_t)(bitPos + leafBits);
			walkNode += (uint8_t)(((uint32_t)bitPos + symBits + 7u) >> 3);
		}
	}

	endPtr = (const uint8_t *)(uintptr_t)candBaseAbs + endOff;
	while ((endPtr[0] & 0x80u) == 0)
		endPtr += IwnnRomCalcNodeSize(dicBytes, endPtr);
	*outEndOff = (uint32_t)((uintptr_t)endPtr - candBaseAbs);
	return 1;
}

static int IwnnRomPredictInitCache(const struct IwnnSearchKey *key,
				   struct IwnnWordStem *stem, uint16_t dicIdx)
{
	struct IwnnDicSet *dicSet = key->dicSet;
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)dicSet->dic[dicIdx].addDicHeader;
	const uint8_t *dicBytes = (const uint8_t *)stem->dicData;
	const uint8_t *trieRoot = &dicBytes[IwnnReadBe32(&dicBytes[72])];
	const uint8_t *trieStart = &trieRoot[IwnnReadBe32(&dicBytes[78])];
	const uint8_t *charTbl = &dicBytes[IwnnReadBe32(&dicBytes[66])];
	uint32_t candBaseAbs = (uint32_t)(uintptr_t)&dicBytes[IwnnReadBe32(&dicBytes[43])];
	const uint8_t *candBasePtr = (const uint8_t *)(uintptr_t)candBaseAbs;
	uint8_t childBits = dicBytes[77];
	uint8_t leafBits = dicBytes[76];
	int16_t charCount = dicBytes[70];
	uint16_t charWidth = (uint16_t)(int8_t)dicBytes[71];
	uint16_t keyCharLen = key->readingCharLen;
	const uint16_t *curYomi = key->reading;
	uint16_t *charsetTbl = (uint16_t *)key->charset;
	int cacheDirty = (cache->status & 1u) == 0;
	int anyAdded = 0;
	uint8_t zeroStart = 0;
	uint16_t pos;

	for (pos = 0; pos < keyCharLen; ++pos) {
		if (zeroStart == 0) {
			if ((pos != 0 && cache->rangeIdx[pos + 1u] == 0) ||
			    cache->rangeIdx[pos + 2u] == 0)
				zeroStart = 1u;
		}
		if (zeroStart == 0 || pos == 0) {
			if (pos == 0) {
				uint16_t chBuf[3];
				struct IwnnSearchCacheSlot probe;
				const uint8_t *leafPtr = NULL;
				uint32_t candStartOff = 0;
				uint16_t slotIdx = 0;
				int slotAdded = 0;

				IwnnCharStrNCpy(chBuf, curYomi, 1);
				if (IwnnRomPredictProbe(key->operation, NULL, trieStart, 0,
							(const uint8_t *)chBuf,
							(int16_t)sce_paf_wcslen((const wchar_t *)chBuf),
							trieRoot, trieStart, childBits, leafBits,
							candBaseAbs, charCount, charWidth, charTbl,
							&probe, &leafPtr, &candStartOff) >= 0) {
					cache->slots[slotIdx] = probe;
					cache->slots[slotIdx].candStart = candStartOff;
					if (key->operation == 1u) {
						int err = IwnnRomPredictFindBestLeaf(
							curYomi, leafPtr, trieStart, candBaseAbs,
							childBits, leafBits, candStartOff,
							dicBytes, &cache->slots[slotIdx].candEnd);
						if (err < 0)
							return err;
					}
					++slotIdx;
					++slotAdded;
				}
				if (charsetTbl != NULL && cacheDirty) {
					uint16_t entryIdx = 0;
					uint16_t totalPairs = charsetTbl[0];
					for (entryIdx = 0; entryIdx < totalPairs; ++entryIdx) {
						uint32_t *pairPtr = (uint32_t *)(void *)&charsetTbl[2u * entryIdx + 2u];
						if (IwnnCharStrNCmp(curYomi, (const uint16_t *)(uintptr_t)pairPtr[0], 1) == 0) {
							uint16_t altBuf[41];
							uint32_t *dstArr = (uint32_t *)(void *)&charsetTbl[42];
							IwnnStrCpy(altBuf, (const uint16_t *)(uintptr_t)dstArr[entryIdx]);
							if (IwnnRomPredictProbe(key->operation, NULL, trieStart, 0,
										(const uint8_t *)altBuf,
										(int16_t)sce_paf_wcslen((const wchar_t *)altBuf),
										trieRoot, trieStart, childBits, leafBits,
										candBaseAbs, charCount, charWidth, charTbl,
										&probe, &leafPtr, &candStartOff) >= 0) {
								if (slotIdx >= IWNN_PREDICT_MAX_SLOTS) {
									cache->rangeIdx[pos + 2u] = 0;
									return IWNN_MAKE_ERR(0x2C, 0x62);
								}
								cache->slots[slotIdx] = probe;
								cache->slots[slotIdx].candStart = candStartOff;
								if (key->operation == 1u) {
									int err = IwnnRomPredictFindBestLeaf(
										curYomi, leafPtr, trieStart, candBaseAbs,
										childBits, leafBits, candStartOff,
										dicBytes, &cache->slots[slotIdx].candEnd);
									if (err < 0)
										return err;
								}
								++slotIdx;
								++slotAdded;
							}
						}
					}
				}
				cache->rangeIdx[1] = 0;
				cache->rangeIdx[2] = slotIdx;
				if (slotAdded == 0)
					break;
			} else {
				uint16_t chBuf[3];
				uint16_t prevStart;
				uint16_t prevEnd;
				uint16_t writeIdx;

				IwnnCharStrNCpy(chBuf, curYomi, 1);
				prevStart = cache->rangeIdx[pos];
				prevEnd = cache->rangeIdx[pos + 1u];
				if (prevStart == prevEnd) {
					cache->rangeIdx[pos + 2u] = prevStart;
					anyAdded = 1;
				} else {
					int slotAdded = 0;
					uint16_t iterIdx;

					writeIdx = ((cache->status & 1u) != 0) ? prevStart : prevEnd;
					if ((cache->status & 1u) != 0)
						cache->rangeIdx[pos + 1u] = prevStart;
					if (prevEnd > IWNN_PREDICT_MAX_SLOTS || prevStart >= IWNN_PREDICT_MAX_SLOTS ||
					    writeIdx > IWNN_PREDICT_MAX_SLOTS)
						return IWNN_MAKE_ERR(0x2D, 0x62);

					for (iterIdx = prevStart; iterIdx < prevEnd; ++iterIdx) {
						struct IwnnSearchCacheSlot *prevSlot = &cache->slots[iterIdx];
						if (prevSlot->trieStart != prevSlot->trieNext || prevSlot->prefixPos != 0) {
							struct IwnnSearchCacheSlot probe;
							const uint8_t *leafPtr = NULL;
							uint32_t candStartOff = 0;
							int16_t chLen = (int16_t)sce_paf_wcslen((const wchar_t *)chBuf);

							if (IwnnRomPredictProbe(key->operation, prevSlot->trieStart,
										prevSlot->trieNext, prevSlot->prefixPos,
										(const uint8_t *)chBuf, chLen, trieRoot, trieStart,
										childBits, leafBits, candBaseAbs, charCount,
										charWidth, charTbl, &probe, &leafPtr,
										&candStartOff) >= 0) {
								if (writeIdx >= IWNN_PREDICT_MAX_SLOTS) {
									cache->rangeIdx[pos + 2u] = 0;
									return IWNN_MAKE_ERR(0x2C, 0x62);
								}
								cache->slots[writeIdx] = probe;
								cache->slots[writeIdx].candStart = candStartOff;
								if (key->operation == 1u) {
									int err = IwnnRomPredictFindBestLeaf(
										curYomi, leafPtr, trieStart, candBaseAbs,
										childBits, leafBits, candStartOff,
										dicBytes, &cache->slots[writeIdx].candEnd);
									if (err < 0)
										return err;
								}
								++writeIdx;
								++slotAdded;
							}
							if (charsetTbl != NULL && cacheDirty) {
								uint16_t entryIdx;
								for (entryIdx = 0; entryIdx < charsetTbl[0]; ++entryIdx) {
									uint32_t *pairPtr = (uint32_t *)(void *)&charsetTbl[2u * entryIdx + 2u];
									if (IwnnCharStrNCmp(curYomi, (const uint16_t *)(uintptr_t)pairPtr[0], 1) == 0) {
										uint16_t altBuf[41];
										uint32_t *dstArr = (uint32_t *)(void *)&charsetTbl[42];
										int16_t altLen;
										IwnnStrCpy(altBuf, (const uint16_t *)(uintptr_t)dstArr[entryIdx]);
										altLen = (int16_t)sce_paf_wcslen((const wchar_t *)altBuf);
										if (IwnnRomPredictProbe(key->operation, prevSlot->trieStart,
													prevSlot->trieNext, prevSlot->prefixPos,
													(const uint8_t *)altBuf, altLen, trieRoot,
													trieStart, childBits, leafBits, candBaseAbs,
													charCount, charWidth, charTbl, &probe, &leafPtr,
													&candStartOff) >= 0) {
											if (writeIdx >= IWNN_PREDICT_MAX_SLOTS) {
												cache->rangeIdx[pos + 2u] = 0;
												return IWNN_MAKE_ERR(0x2C, 0x62);
											}
											cache->slots[writeIdx] = probe;
											cache->slots[writeIdx].candStart = candStartOff;
											if (key->operation == 1u) {
												int err = IwnnRomPredictFindBestLeaf(
													curYomi, leafPtr, trieStart, candBaseAbs,
													childBits, leafBits, candStartOff,
													dicBytes, &cache->slots[writeIdx].candEnd);
												if (err < 0)
													return err;
											}
											++writeIdx;
											++slotAdded;
										}
									}
								}
							}
						}
					}
					cache->rangeIdx[pos + 2u] = writeIdx;
					if (slotAdded == 0)
						break;
				}
			}
		} else if (IwnnCharStrNCmp(&dicSet->keywordBuf[pos], curYomi, 1) != 0) {
			uint16_t prevStart = cache->rangeIdx[pos];
			uint16_t prevEnd = cache->rangeIdx[pos + 1u];
			uint16_t writeIdx = prevStart;
			uint16_t chBuf[3];
			int slotAdded = 0;
			uint16_t iterIdx;

			if (prevEnd > IWNN_PREDICT_MAX_SLOTS || prevStart >= IWNN_PREDICT_MAX_SLOTS)
				return IWNN_MAKE_ERR(0x2D, 0x62);
			cache->rangeIdx[pos + 1u] = prevStart;
			IwnnCharStrNCpy(chBuf, curYomi, 1);
			for (iterIdx = prevStart; iterIdx < prevEnd; ++iterIdx) {
				struct IwnnSearchCacheSlot *prevSlot = &cache->slots[iterIdx];
				if (prevSlot->trieStart != prevSlot->trieNext || prevSlot->prefixPos != 0) {
					struct IwnnSearchCacheSlot probe;
					const uint8_t *leafPtr = NULL;
					uint32_t candStartOff = 0;
					int16_t chLen = (int16_t)sce_paf_wcslen((const wchar_t *)chBuf);

					if (IwnnRomPredictProbe(key->operation, prevSlot->trieStart,
								prevSlot->trieNext, prevSlot->prefixPos,
								(const uint8_t *)chBuf, chLen, trieRoot, trieStart,
								childBits, leafBits, candBaseAbs, charCount,
								charWidth, charTbl, &probe, &leafPtr,
								&candStartOff) >= 0) {
						if (writeIdx >= IWNN_PREDICT_MAX_SLOTS) {
							cache->rangeIdx[pos + 2u] = 0;
							return IWNN_MAKE_ERR(0x2C, 0x62);
						}
						cache->slots[writeIdx] = probe;
						cache->slots[writeIdx].candStart = candStartOff;
						if (key->operation == 1u) {
							int err = IwnnRomPredictFindBestLeaf(
								curYomi, leafPtr, trieStart, candBaseAbs,
								childBits, leafBits, candStartOff,
								dicBytes, &cache->slots[writeIdx].candEnd);
							if (err < 0)
								return err;
						}
						++writeIdx;
						++slotAdded;
					}
					if (charsetTbl != NULL && cacheDirty) {
						uint16_t entryIdx;
						for (entryIdx = 0; entryIdx < charsetTbl[0]; ++entryIdx) {
							uint32_t *pairPtr = (uint32_t *)(void *)&charsetTbl[2u * entryIdx + 2u];
							if (IwnnCharStrNCmp(curYomi, (const uint16_t *)(uintptr_t)pairPtr[0], 1) == 0) {
								uint16_t altBuf[41];
								uint32_t *dstArr = (uint32_t *)(void *)&charsetTbl[42];
								int16_t altLen;
								IwnnStrCpy(altBuf, (const uint16_t *)(uintptr_t)dstArr[entryIdx]);
								altLen = (int16_t)sce_paf_wcslen((const wchar_t *)altBuf);
								if (IwnnRomPredictProbe(key->operation, prevSlot->trieStart,
											prevSlot->trieNext, prevSlot->prefixPos,
											(const uint8_t *)altBuf, altLen, trieRoot,
											trieStart, childBits, leafBits, candBaseAbs,
											charCount, charWidth, charTbl, &probe, &leafPtr,
											&candStartOff) >= 0) {
									if (writeIdx >= IWNN_PREDICT_MAX_SLOTS) {
										cache->rangeIdx[pos + 2u] = 0;
										return IWNN_MAKE_ERR(0x2C, 0x62);
									}
									cache->slots[writeIdx] = probe;
									cache->slots[writeIdx].candStart = candStartOff;
									if (key->operation == 1u) {
										int err = IwnnRomPredictFindBestLeaf(
											curYomi, leafPtr, trieStart, candBaseAbs,
											childBits, leafBits, candStartOff,
											dicBytes, &cache->slots[writeIdx].candEnd);
										if (err < 0)
											return err;
									}
									++writeIdx;
									++slotAdded;
								}
							}
						}
					}
				}
			}
			cache->rangeIdx[pos + 2u] = writeIdx;
			if (slotAdded == 0)
				break;
		}
		if (anyAdded != 0)
			break;
		{
			const uint8_t *b = (const uint8_t *)curYomi;
			int step = (b[0] >= 0xD8u && b[0] <= 0xDBu && curYomi[1] != 0) ? 2 : 1;
			curYomi += step;
		}
	}

	if (anyAdded != 0 || cache->rangeIdx[keyCharLen] != cache->rangeIdx[keyCharLen + 1u]) {
		if (keyCharLen == 0) {
			uint16_t startSlot = cache->rangeIdx[0];
			stem->entryOffset = 0;
			if (cache->rangeIdx[1] > IWNN_PREDICT_MAX_SLOTS || startSlot >= IWNN_PREDICT_MAX_SLOTS)
				return IWNN_MAKE_ERR(0x2D, 0x62);
			stem->matchPos = cache->slots[startSlot].candStart;
			stem->subOffset = cache->slots[startSlot].candEnd;
			stem->loc.range.score = ScaleRomScore(
				stem, ReadRomNodeScoreByte(dicBytes, &candBasePtr[stem->matchPos]));
			stem->dicScoreLow = startSlot;
			cache->stepCount = 1u;
			return 1;
		}
		{
			uint16_t startSlot = cache->rangeIdx[keyCharLen];
			uint16_t endSlot = cache->rangeIdx[keyCharLen + 1u];
			uint16_t bestSlot = startSlot;
			uint8_t bestScore = 0;
			uint32_t bestRel = 0;
			uint16_t idx;

			if (endSlot > IWNN_PREDICT_MAX_SLOTS || startSlot >= IWNN_PREDICT_MAX_SLOTS)
				return IWNN_MAKE_ERR(0x2D, 0x62);
			if (key->mode != 0) {
				uint32_t cStart = cache->slots[startSlot].candStart;
				bestScore = ReadRomNodeScoreByte(dicBytes, &candBasePtr[cStart]);
			} else {
				for (idx = startSlot; idx < endSlot; ++idx) {
					struct IwnnSearchCacheSlot *s = &cache->slots[idx];
					const uint8_t *p = &candBasePtr[s->candStart];
					const uint8_t *endPtr = &candBasePtr[s->candEnd];
					uint32_t rel = 0;
					uint8_t slotBestScore = 0;
					uint32_t slotBestRel = 0;

					while (p <= endPtr) {
						uint8_t sc = ReadRomNodeScoreByte(dicBytes, p);
						int step;
						if (sc > slotBestScore) {
							slotBestScore = sc;
							slotBestRel = rel;
						}
						step = IwnnRomCalcNodeSize(dicBytes, p);
						p += step;
						rel += (uint32_t)step;
					}
					s->candBest = slotBestRel;
					if (slotBestScore > bestScore) {
						bestScore = slotBestScore;
						bestSlot = idx;
						bestRel = slotBestRel;
					}
				}
			}
			stem->entryOffset = bestRel;
			stem->matchPos = cache->slots[bestSlot].candStart;
			stem->subOffset = cache->slots[bestSlot].candEnd;
			stem->loc.range.score = ScaleRomScore(stem, bestScore);
			stem->dicScoreLow = bestSlot;
			cache->status |= 2u;
			cache->stepCount = 1u;
			return 1;
		}
	}
	stem->stemOpFlags = 3;
	return 0;
}

static int IwnnRomPredictStep(const struct IwnnSearchKey *key,
			      struct IwnnWordStem *stem, uint16_t dicIdx)
{
	struct IwnnSearchCache *cache = (struct IwnnSearchCache *)key->dicSet->dic[dicIdx].addDicHeader;
	const uint8_t *dicBytes = (const uint8_t *)stem->dicData;
	const uint8_t *candBase = &dicBytes[IwnnReadBe32(&dicBytes[43])];
	uint32_t areaEndAbs = (uint32_t)(uintptr_t)(dicBytes + RomCandAreaEnd(dicBytes));
	uint32_t rel = stem->entryOffset;

	if ((stem->stemOpFlags & 0x0Fu) == 1u) {
		stem->stemOpFlags = 2;
		stem->depth = 16;
		return 1;
	}
	if ((cache->status & 2u) != 0) {
		cache->status &= (uint8_t)~2u;
		if (key->readingLen != 0) {
			uint16_t s = cache->rangeIdx[key->readingCharLen];
			uint16_t e = cache->rangeIdx[key->readingCharLen + 1u];
			uint16_t bestSlot = s;
			uint8_t bestScore = 0;
			uint32_t bestRel = 0;

			if (e > IWNN_PREDICT_MAX_SLOTS || s >= IWNN_PREDICT_MAX_SLOTS)
				return IWNN_MAKE_ERR(0x2D, 0x62);
			if (key->mode != 0) {
				bestScore = ReadRomNodeScoreByte(dicBytes, &candBase[cache->slots[s].candStart]);
			} else {
				uint16_t idx;
				for (idx = s; idx < e; ++idx) {
					struct IwnnSearchCacheSlot *sl = &cache->slots[idx];
					const uint8_t *p = &candBase[sl->candStart];
					const uint8_t *endPtr = &candBase[sl->candEnd];
					uint32_t off = 0;
					uint8_t localBest = 0;
					uint32_t localRel = 0;

					while (p <= endPtr) {
						uint8_t sc = ReadRomNodeScoreByte(dicBytes, p);
						int step;
						if (sc > localBest) {
							localBest = sc;
							localRel = off;
						}
						step = IwnnRomCalcNodeSize(dicBytes, p);
						p += step;
						off += (uint32_t)step;
					}
					sl->candBest = localRel;
					if (localBest > bestScore) {
						bestScore = localBest;
						bestSlot = idx;
						bestRel = localRel;
					}
				}
			}
			stem->entryOffset = bestRel;
			stem->matchPos = cache->slots[bestSlot].candStart;
			stem->subOffset = cache->slots[bestSlot].candEnd;
			stem->loc.range.score = ScaleRomScore(stem, bestScore);
			stem->dicScoreLow = bestSlot;
			cache->stepCount = 1u;
		} else {
			uint8_t bestScore = ReadRomNodeScoreByte(dicBytes, &candBase[stem->matchPos]);
			uint32_t bestRel = 0;
			if (key->mode == 0) {
				uint32_t off = (uint32_t)IwnnRomCalcNodeSize(dicBytes, &candBase[stem->matchPos]);
				const uint8_t *p = &candBase[stem->matchPos] + off;
				while ((uintptr_t)p <= (uintptr_t)&candBase[stem->subOffset]) {
					uint8_t sc = ReadRomNodeScoreByte(dicBytes, p);
					int step;
					if (sc > bestScore) {
						bestScore = sc;
						bestRel = off;
					}
					step = IwnnRomCalcNodeSize(dicBytes, p);
					p += step;
					off += (uint32_t)step;
				}
			}
			stem->entryOffset = bestRel;
			stem->loc.range.score = ScaleRomScore(stem, bestScore);
		}
		return 1;
	}

	if (key->mode != 0) {
		const uint8_t *curNode = &candBase[stem->matchPos + rel];
		int step = IwnnRomCalcNodeSize(dicBytes, curNode);
		if ((uintptr_t)&curNode[step] <= (uintptr_t)&candBase[stem->subOffset]) {
			uint8_t sc = ReadRomNodeScoreByte(dicBytes, &curNode[step]);
			stem->stemOpFlags = 2;
			stem->entryOffset = rel + (uint32_t)step;
			stem->depth = 16;
			stem->loc.range.score = ScaleRomScore(stem, sc);
			return 1;
		}
		stem->stemOpFlags = 3;
		return 0;
	}

	{
		uint16_t startSlot = cache->rangeIdx[key->readingCharLen];
		uint16_t endSlot = cache->rangeIdx[key->readingCharLen + 1u];
		uint16_t slotRange;
		uint16_t curSlot = stem->dicScoreLow;
		uint16_t bestSlot = 0;
		int16_t bestScore = 0;
		int16_t deadSlots = 0;
		int forceWrap = 0;
		int16_t curScore;
		uint16_t nextSlot;

		if (endSlot > IWNN_PREDICT_MAX_SLOTS || startSlot >= IWNN_PREDICT_MAX_SLOTS)
			return IWNN_MAKE_ERR(0x2D, 0x62);
		slotRange = (uint16_t)(endSlot - startSlot);
		if (endSlot == startSlot) {
			stem->stemOpFlags = 3;
			return 0;
		}
		curScore = (int16_t)IwnnRomPredictGetScore((const uint8_t *)candBase, areaEndAbs, stem, cache, curSlot);
		if (curScore == (int16_t)stem->loc.range.score) {
			if ((uint8_t)(cache->stepCount + 1u) <= 2u) {
				cache->stepCount = (uint8_t)(cache->stepCount + 1u);
				stem->stemOpFlags = 2;
				stem->depth = 16;
				stem->entryOffset = cache->slots[curSlot].candBest;
				stem->dicScoreLow = curSlot;
				return 1;
			}
			cache->stepCount = 0;
			forceWrap = 1;
		} else {
			if (curScore == -1)
				deadSlots = 1;
			bestScore = curScore;
			bestSlot = curSlot;
		}

		nextSlot = (uint16_t)(curSlot + 1u);
		if (nextSlot >= endSlot)
			nextSlot = startSlot;
		if (deadSlots == slotRange) {
			stem->stemOpFlags = 3;
			return 0;
		}
		while (1) {
			struct IwnnSearchCacheSlot *sl = &cache->slots[nextSlot];
			uint32_t candRel = sl->candBest;
			int16_t nextSc;

			if (candRel == 0xFFFFFFFFu) {
				nextSc = -1;
			} else {
				uint8_t b = ReadRomNodeScoreByte(dicBytes, &candBase[sl->candStart + candRel]);
				nextSc = (int16_t)ScaleRomScore(stem, b);
			}
			if (nextSc == (int16_t)stem->loc.range.score &&
			    stem->matchPos == sl->candStart && stem->entryOffset == candRel)
				nextSc = (int16_t)IwnnRomPredictGetScore((const uint8_t *)candBase, areaEndAbs,
									 stem, cache, nextSlot);
			if (nextSc == (int16_t)stem->loc.range.score) {
				stem->stemOpFlags = 2;
				stem->depth = 16;
				stem->entryOffset = sl->candBest;
				stem->matchPos = sl->candStart;
				stem->subOffset = sl->candEnd;
				stem->dicScoreLow = nextSlot;
				cache->stepCount = 1u;
				return 1;
			}
			if (nextSc == -1)
				deadSlots = (int16_t)(deadSlots + 1);
			if (bestScore < nextSc) {
				bestScore = nextSc;
				bestSlot = nextSlot;
			}
			nextSlot = (uint16_t)(nextSlot + 1u);
			if (nextSlot >= endSlot)
				nextSlot = startSlot;
			if (nextSlot == curSlot) {
				if (forceWrap == 1) {
					struct IwnnSearchCacheSlot *w = &cache->slots[nextSlot];
					stem->stemOpFlags = 2;
					stem->depth = 16;
					stem->entryOffset = w->candBest;
					stem->matchPos = w->candStart;
					stem->subOffset = w->candEnd;
					stem->dicScoreLow = nextSlot;
					cache->stepCount = 1u;
					return 1;
				}
				if (bestScore != -1) {
					struct IwnnSearchCacheSlot *b = &cache->slots[bestSlot];
					stem->stemOpFlags = 2;
					stem->loc.range.score = (uint16_t)bestScore;
					stem->depth = 16;
					stem->entryOffset = b->candBest;
					stem->matchPos = b->candStart;
					stem->subOffset = b->candEnd;
					stem->dicScoreLow = bestSlot;
					cache->stepCount = 1u;
					return 1;
				}
			}
			if (deadSlots == slotRange) {
				stem->stemOpFlags = 3;
				return 0;
			}
		}
	}
}

int IwnnSearchRomDic(const struct IwnnSearchKey *key, struct IwnnWordStem *stem)
{
	const uint8_t *dicBytes;
	uint8_t op = key->operation;
	uint8_t phase;

	if (op > 1u) {
		if (op != 3u || ((((const uint8_t *)stem->dicData)[28] & 3u) == 0) || key->mode != 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
	} else if (op != 0) {
		const uint8_t *hdr = (const uint8_t *)stem->dicData;
		if (key->mode == 2u || (hdr[28] & 0x80u) == 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
		if (stem->dicMemType != 1u && stem->dicMemType != 2u) {
			uint32_t dType = IwnnGetDicType(stem);
			if (dType != 3u && key->reading[0] == 0) {
				stem->stemOpFlags = 4;
				return 0;
			}
		} else if (key->reading[0] == 0) {
			stem->stemOpFlags = 4;
			return 0;
		}
	} else if (key->mode != 0) {
		stem->stemOpFlags = 4;
		return 0;
	}

	dicBytes = (const uint8_t *)stem->dicData;
	if (op == 3u) {
		int16_t maxYomi = (int16_t)(IwnnReadBe16(&dicBytes[26]) >> 1);
		if (key->readingLen > maxYomi) {
			stem->stemOpFlags = 4;
			return 0;
		}
	} else {
		int16_t maxYomi = (int16_t)(IwnnReadBe16(&dicBytes[22]) >> 1);
		if (key->readingLen > maxYomi) {
			stem->stemOpFlags = 4;
			return 0;
		}
	}

	phase = stem->stemOpFlags & 0x0Fu;
	if (phase == 1u) {
		if (op == 0) {
			int res = IwnnRomForwardSearch(key, stem);
			if (res > 0) {
				res = IwnnRomNextForward(key, stem);
				if (res <= 0)
					stem->stemOpFlags = 3;
			}
			return res;
		}
		if (op == 1u) {
			struct IwnnDicSet *dicSet = key->dicSet;
			int16_t dicIdx;
			int res;

			for (dicIdx = 0; dicIdx < IWNN_MAX_DICS; ++dicIdx) {
				if (dicSet->dic[dicIdx].handle == stem->dicData)
					break;
			}
			if (dicIdx == IWNN_MAX_DICS) {
				stem->stemOpFlags = 3;
				return 0;
			}
			if (dicSet->dic[dicIdx].addDicHeader != NULL && key->readingLen != 0 &&
			    (dicSet->modeState & 1u) != 0) {
				res = IwnnRomPredictInitCache(key, stem, (uint16_t)dicIdx);
				if (res == IWNN_MAKE_ERR(0x2C, 0x62)) {
					uint8_t *hdrCache = (uint8_t *)dicSet->dic[dicIdx].addDicHeader;
					hdrCache[0] |= 1u;
					res = IwnnRomPredictInitCache(key, stem, (uint16_t)dicIdx);
				}
				if (res <= 0)
					return res;
				res = IwnnRomPredictStep(key, stem, (uint16_t)dicIdx);
			} else {
				res = IwnnRomForwardSearch(key, stem);
				if (res <= 0)
					return res;
				res = IwnnRomStepForward(key, stem);
			}
			if (res <= 0)
				stem->stemOpFlags = 3;
			return res;
		}
		{
			uint32_t tblOff = IwnnReadBe32(&dicBytes[82]);
			uint32_t revCnt = IwnnReadBe32(&dicBytes[86]) >> 8;
			uint8_t width = dicBytes[89];
			uint32_t candBaseAbs = (uint32_t)(uintptr_t)&dicBytes[IwnnReadBe32(&dicBytes[43])];
			uint8_t flagBit = dicBytes[51];
			uint8_t lenBits = dicBytes[47];
			uint32_t candBitBase;
			uint32_t lo = 0;
			uint32_t hi = revCnt - 1u;
			int seenAny = 0;
			uint32_t firstMatch = 0;
			int exactHit = 0;
			int res = 0;

			if ((dicBytes[28] & 3u) != 0)
				flagBit = (uint8_t)(flagBit + 1u);
			candBitBase = (uint32_t)flagBit + dicBytes[50] + dicBytes[48] + dicBytes[49] + 1u;

			while (lo <= hi) {
				uint32_t mid = (lo + hi) >> 1;
				uint32_t nodeOff = ReadRomRevEntryOff(dicBytes, mid * width);
				const uint8_t *node = (const uint8_t *)(uintptr_t)(candBaseAbs + nodeOff);
				uint16_t lenVal = ReadBitShort(node, candBitBase, lenBits);
				uint16_t matchChars = (uint16_t)(lenVal >> 1);
				int cmp;

				if (matchChars != 0) {
					uint32_t endBit = candBitBase + lenBits;
					const uint8_t *cPtr;
					uint16_t aChar;
					uint16_t bChar;

					if ((node[0] & 0x80u) != 0)
						endBit += dicBytes[53];
					cPtr = &node[(uint8_t)((endBit + 7u) >> 3)];
					aChar = ((const uint8_t *)key->reading)[0];
					bChar = cPtr[0];
					if (aChar == bChar) {
						aChar = ((const uint8_t *)key->reading)[1];
						bChar = cPtr[1];
					}
					cmp = (int16_t)(aChar - bChar);
					if (cmp == 0) {
						if (matchChars < key->readingLen) {
							cmp = (int16_t)sce_paf_memcmp(key->reading, cPtr, lenVal & 0xFFFEu);
							if (cmp == 0) {
								lo = mid + 1u;
								continue;
							}
						} else {
							cmp = (int16_t)sce_paf_memcmp(
								key->reading, cPtr, 2u * (key->readingLen & 0x7FFFu));
						}
					}
				} else {
					const uint8_t *leaf = node;
					const uint8_t *orig = node;
					struct IwnnWordAttr meta;
					uint16_t yOff;

					while ((leaf[0] & 0x80u) == 0)
						leaf += (uint8_t)((candBitBase + lenBits + 7u) >> 3) +
							ReadBitShort(leaf, (uint16_t)candBitBase, lenBits);
					yOff = IwnnRomReadCandLen((const uint8_t *)stem->dicData, leaf, &meta);
					cmp = IwnnRomCompareYomi((const uint8_t *)stem->dicData,
								 (const uint8_t *)key->reading,
								 (uint8_t)key->readingLen, &leaf[yOff],
								 (uint8_t)((const uint16_t *)(void *)&meta)[6],
								 orig[0] & 0x40u, &matchChars);
				}

				if (cmp == 0) {
					seenAny = 1;
					if (key->readingLen == matchChars) {
						firstMatch = mid;
						exactHit = 1;
					}
					if (mid == 0)
						break;
					hi = mid - 1u;
				} else if (cmp >= 0) {
					lo = mid + 1u;
				} else {
					if (mid == 0)
						break;
					hi = mid - 1u;
				}
			}

			(void)tblOff;
			if (exactHit != 0) {
				stem->matchPos = 0;
				stem->entryOffset = firstMatch * width;
				res = IwnnRomNextExact(key, stem);
				if (res <= 0)
					stem->stemOpFlags = 3;
				return res;
			}
			stem->stemOpFlags = seenAny ? 3u : 4u;
			return 0;
		}
	}

	if (phase == 2u) {
		if (op > 1u) {
			int res = IwnnRomNextExact(key, stem);
			if (res <= 0)
				stem->stemOpFlags = 3;
			return res;
		}
		if (op != 0) {
			struct IwnnDicSet *dicSet = key->dicSet;
			int16_t dicIdx;
			int res;

			for (dicIdx = 0; dicIdx < IWNN_MAX_DICS; ++dicIdx) {
				if (dicSet->dic[dicIdx].handle == stem->dicData)
					break;
			}
			if (dicIdx == IWNN_MAX_DICS) {
				stem->stemOpFlags = 3;
				return 0;
			}
			if (dicSet->dic[dicIdx].addDicHeader != NULL && key->readingLen != 0 &&
			    (dicSet->modeState & 1u) != 0)
				res = IwnnRomPredictStep(key, stem, (uint16_t)dicIdx);
			else
				res = IwnnRomStepForward(key, stem);
			if (res <= 0)
				stem->stemOpFlags = 3;
			return res;
		}
		{
			int res = IwnnRomNextForward(key, stem);
			if (res <= 0)
				stem->stemOpFlags = 3;
			return res;
		}
	}

	stem->stemOpFlags = 3;
	return 0;
}

int IwnnRomSetStemAttr(const struct IwnnWordStem *src, struct IwnnWord *dstWord)
{
	struct IwnnWordStem *dst = &dstWord->stem;
	struct IwnnWordAttr meta;
	uint16_t *metaWords = (uint16_t *)(void *)&meta;
	uint8_t opFlags = src->stemOpFlags;
	const uint8_t *dicBytes;
	const uint8_t *candBase;
	const uint8_t *node;
	uint8_t opMode;
	uint8_t kind;
	uint32_t nodeOff;
	uint8_t flagBit;
	uint32_t scoreTblOff;
	const uint8_t *hinsiTbl;
	uint32_t bitPos = 0;
	uint8_t scoreByte;
	uint16_t foreHinsi;
	uint16_t backHinsi;
	uint16_t yomiByteLen = 0;

	if ((opFlags & 0x0Fu) == 3u)
		return 0;

	dicBytes = (const uint8_t *)src->dicData;
	candBase = &dicBytes[IwnnReadBe32(&dicBytes[43])];
	opMode = (uint8_t)(opFlags >> 4);
	if (opMode == 3u) {
		nodeOff = ReadRomRevEntryOff(dicBytes, src->entryOffset);
		kind = 1u;
	} else {
		kind = (opMode == 1u) ? 0u : 2u;
		nodeOff = src->entryOffset + src->matchPos;
	}
	node = candBase + nodeOff;
	flagBit = dicBytes[51];
	scoreTblOff = IwnnReadBe32(&dicBytes[38]);
	hinsiTbl = &dicBytes[IwnnReadBe32(&dicBytes[29])];
	if ((dicBytes[28] & 3u) != 0)
		flagBit = (uint8_t)(flagBit + 1u);

	if (dicBytes[50] != 0) {
		bitPos = (uint32_t)flagBit + 1u;
		metaWords[3] = ReadBitShort(node, (uint16_t)bitPos, dicBytes[50]);
		scoreByte = dicBytes[scoreTblOff + metaWords[3]];
	} else {
		metaWords[3] = 0;
		scoreByte = dicBytes[scoreTblOff];
	}
	metaWords[4] = scoreByte;

	{
		uint16_t hIdx;
		uint8_t hWidth = dicBytes[37];
		const uint8_t *hPtr;

		if (dicBytes[48] != 0) {
			bitPos = (uint32_t)flagBit + dicBytes[50] + 1u;
			hIdx = ReadBitShort(node, (uint16_t)bitPos, dicBytes[48]);
			metaWords[7] = hIdx;
		} else {
			hIdx = 0;
			metaWords[7] = 0;
		}
		hPtr = &hinsiTbl[(uint32_t)hWidth * hIdx];
		if (hWidth == 2u) {
			foreHinsi = (uint16_t)(((uint16_t)hPtr[0] << 8) | hPtr[1]);
			metaWords[9] = foreHinsi;
		} else {
			foreHinsi = hPtr[0];
			metaWords[9] = foreHinsi;
		}

		if (dicBytes[49] != 0) {
			bitPos = (uint32_t)flagBit + dicBytes[50] + dicBytes[48] + 1u;
			metaWords[8] = ReadBitShort(node, (uint16_t)bitPos, dicBytes[49]);
			hPtr = &hinsiTbl[(uint32_t)hWidth * (uint32_t)(metaWords[8] + (int16_t)IwnnReadBe16(&dicBytes[33]))];
		} else {
			metaWords[8] = 0;
			hPtr = &hinsiTbl[(uint32_t)hWidth * (uint32_t)(int16_t)IwnnReadBe16(&dicBytes[33])];
		}
		if (hWidth == 2u) {
			backHinsi = (uint16_t)(((uint16_t)hPtr[0] << 8) | hPtr[1]);
			metaWords[10] = backHinsi;
		} else {
			backHinsi = hPtr[0];
			metaWords[10] = backHinsi;
		}
	}

	if (kind != 1u) {
		uint8_t lenBits = dicBytes[47];
		bitPos = (uint32_t)flagBit + dicBytes[50] + dicBytes[48] + dicBytes[49] + 1u;
		metaWords[5] = ReadBitShort(node, (uint16_t)bitPos, lenBits);
		bitPos += lenBits;
	}

	if (kind == 0u) {
		yomiByteLen = 0;
		metaWords[6] = 0;
		if ((dicBytes[28] & 0x80u) != 0) {
			if ((candBase[nodeOff] & 0x80u) != 0) {
				yomiByteLen = ReadBitShort(node, (uint16_t)bitPos, dicBytes[53]);
				metaWords[6] = yomiByteLen;
			} else {
				const uint8_t *leaf = node;
				do {
					leaf += IwnnRomCalcNodeSize(dicBytes, leaf);
				} while ((leaf[0] & 0x80u) == 0);
				IwnnRomReadCandLen(dicBytes, leaf, &meta);
				opFlags = src->stemOpFlags;
				opMode = (uint8_t)(opFlags >> 4);
				yomiByteLen = metaWords[6];
				foreHinsi = metaWords[9];
				backHinsi = metaWords[10];
				scoreByte = (uint8_t)metaWords[4];
			}
		}
		if (yomiByteLen != 0 && dicBytes[70] != 0) {
			uint16_t k;
			int16_t cnt = 0;
			for (k = 0; (int)k < (int)yomiByteLen; ++k) {
				if (dicBytes[71] == 2u)
					++cnt;
				else
					++cnt;
			}
			yomiByteLen = (uint16_t)(2 * cnt);
		}
	}

	if (opMode == 1u)
		dst->yomiInfo = (uint16_t)(yomiByteLen >> 1);
	{
		uint16_t stemLen = dst->yomiInfo & 0x7Fu;
		dst->yomiInfo = (uint16_t)(stemLen | (foreHinsi << 7));
		if (kind != 1u) {
			if (metaWords[5] != 0)
				stemLen = (uint16_t)(metaWords[5] >> 1);
			else if ((opFlags >> 4) == 1u)
				stemLen = (uint16_t)(yomiByteLen >> 1);
		}
		dst->stemInfo = (uint16_t)((stemLen & 0x7Fu) | (backHinsi << 7));
	}
	dst->dicScoreLow = ScaleRomScore(src, scoreByte);
	dst->searchLoc = src->searchLoc;
	dstWord->fzkFlagsLow = 0;
	return 1;
}

static int IwnnRomDecodeString(const uint8_t *dicBytes, const uint8_t *nodePtr,
			       uint16_t *dst, uint16_t strOff, uint16_t rawLen,
			       uint16_t maxBytes)
{
	const uint8_t *src = &nodePtr[strOff];
	int8_t charWidth = (int8_t)dicBytes[71];
	const uint8_t *charTbl = &dicBytes[IwnnReadBe32(&dicBytes[66])];
	uint16_t written;

	if ((int16_t)dicBytes[70] != 0) {
		uint16_t i;
		written = 0;
		for (i = 0; i < rawLen; ++i) {
			const uint8_t *entry = &charTbl[(int)(src[i] - 1) * charWidth];
			if (charWidth == 2) {
				uint16_t k;
				uint8_t *dstBytes = (uint8_t *)dst;
				if ((uint32_t)((written + 2) << 1) > maxBytes)
					return maxBytes;
				for (k = 1; k > 0; --k) {
					dstBytes[2 * written] = entry[0];
					dstBytes[2 * written + 1] = entry[1];
					entry += 2;
					++written;
				}
			} else {
				if ((uint32_t)((written + 2) << 1) > maxBytes)
					return maxBytes;
				dst[written] = entry[0];
				++written;
			}
		}
	} else {
		if ((uint32_t)rawLen + 2u > maxBytes)
			return maxBytes;
		sce_paf_memcpy(dst, src, rawLen);
		written = (uint16_t)(rawLen >> 1);
	}
	dst[written] = 0;
	return written;
}

int IwnnRomGetCand(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	uint8_t opMode = (stem->stemOpFlags >> 4) & 0x0Fu;
	const uint8_t *dicBytes;
	const uint8_t *candBase;
	const uint8_t *node;
	uint8_t flagBit;
	uint8_t lenBits;
	uint32_t bitPos;
	uint16_t candLen;
	uint16_t textOff;
	const uint16_t *srcWords;
	uint16_t tmpBuf[41];
	int charLen;
	struct IwnnWordAttr meta;
	uint16_t *metaWords = (uint16_t *)(void *)&meta;

	if (opMode != 0 && opMode != 1u)
		return IWNN_MAKE_ERR(0x1B, 0x10);

	dicBytes = (const uint8_t *)stem->dicData;
	candBase = &dicBytes[IwnnReadBe32(&dicBytes[43])];
	node = &candBase[stem->entryOffset + stem->matchPos];
	flagBit = dicBytes[51];
	if ((dicBytes[28] & 3u) != 0)
		flagBit = (uint8_t)(flagBit + 1u);
	lenBits = dicBytes[47];
	bitPos = (uint32_t)flagBit + dicBytes[50] + dicBytes[48] + dicBytes[49] + 1u;
	candLen = ReadBitShort(node, bitPos, lenBits);
	bitPos += lenBits;
	metaWords[5] = candLen;
	if ((dicBytes[28] & 0x80u) != 0 && (node[0] & 0x80u) != 0)
		bitPos += dicBytes[53];
	textOff = (uint8_t)((bitPos + 7u) >> 3);
	metaWords[0] = textOff;

	if ((candLen >> 1) == 0) {
		if (opMode == 0) {
			charLen = stem->yomiInfo & 0x7Fu;
			if (maxBytes < 2u * (uint32_t)(charLen + 1))
				return IWNN_MAKE_ERR(0x14, 0x10);
			srcWords = (const uint16_t *)stem->loc.wordPtr;
		} else {
			const uint8_t *origNode = node;
			uint16_t yOff;

			while ((node[0] & 0x80u) == 0)
				node += IwnnRomCalcNodeSize((const uint8_t *)stem->dicData, node);
			yOff = IwnnRomReadCandLen((const uint8_t *)stem->dicData, node, &meta);
			charLen = IwnnRomDecodeString((const uint8_t *)stem->dicData, node, tmpBuf, yOff,
						      metaWords[6], maxBytes);
			if (maxBytes < 2u * (uint32_t)(charLen + 1))
				return IWNN_MAKE_ERR(0x14, 0x10);
			srcWords = tmpBuf;
			node = origNode;
		}
		if ((node[0] & 0x40u) != 0) {
			IwnnHiraganaToKatakana(srcWords, dst, (uint16_t)charLen);
		} else {
			uint16_t i;
			uint16_t *out = dst;
			for (i = 0; i < (uint16_t)charLen; ++i)
				*out++ = *srcWords++;
			*out = 0;
		}
		return (int16_t)charLen;
	} else {
		uint16_t words = (uint16_t)(candLen >> 1);
		const uint8_t *srcB;
		uint8_t *dstB;
		uint16_t i;

		if (maxBytes < (uint32_t)candLen + 2u)
			return IWNN_MAKE_ERR(0x14, 0x10);
		srcB = &node[textOff];
		dstB = (uint8_t *)(void *)dst;
		for (i = 0; i < words; ++i) {
			dstB[0] = srcB[0];
			dstB[1] = srcB[1];
			srcB += 2;
			dstB += 2;
		}
		*(uint16_t *)(void *)dstB = 0;
		return (int16_t)words;
	}
}

int IwnnRomGetStroke(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	uint8_t opMode = stem->stemOpFlags >> 4;
	const uint8_t *dicBytes;
	const uint8_t *candBase;
	const uint8_t *node;
	uint32_t nodeOff;
	struct IwnnWordAttr meta;
	uint16_t *metaWords = (uint16_t *)(void *)&meta;
	uint16_t yOff;
	int outChars;

	if (opMode == 1u) {
		if ((stem->yomiInfo & 0x7Fu) == 0)
			return IWNN_MAKE_ERR(0x1B, 0x61);
		dicBytes = (const uint8_t *)stem->dicData;
		candBase = &dicBytes[IwnnReadBe32(&dicBytes[43])];
		nodeOff = stem->matchPos + stem->entryOffset;
	} else if (opMode == 3u) {
		dicBytes = (const uint8_t *)stem->dicData;
		candBase = &dicBytes[IwnnReadBe32(&dicBytes[43])];
		nodeOff = ReadRomRevEntryOff(dicBytes, stem->entryOffset);
	} else {
		return IWNN_MAKE_ERR(0x1B, 0x61);
	}

	node = candBase + nodeOff;
	while ((node[0] & 0x80u) == 0)
		node += IwnnRomCalcNodeSize((const uint8_t *)stem->dicData, node);
	yOff = IwnnRomReadCandLen((const uint8_t *)stem->dicData, node, &meta);
	if (metaWords[6] == 0)
		return IWNN_MAKE_ERR(0x1B, 0x61);
	outChars = (int16_t)IwnnRomDecodeString((const uint8_t *)stem->dicData, node, dst, yOff,
						metaWords[6], maxBytes);
	if (maxBytes >= 2u * (((uint16_t)outChars + 1u) & 0x7FFFu)) {
		dst[(int16_t)outChars] = 0;
		return outChars;
	}
	return IWNN_MAKE_ERR(0x14, 0x61);
}

int IwnnCheckHinsiFilter(const struct IwnnSearchKey *key, uint16_t foreHinsi, uint16_t backHinsi)
{
	const uint8_t *foreMap = (const uint8_t *)key->hinsiFore;
	const uint8_t *backMap;

	if (foreMap != NULL) {
		int idx;
		if (foreHinsi == 0)
			return 0;
		idx = (int)(uint16_t)(foreHinsi - 1u);
		if (idx >= (int)key->hinsiForeSize)
			return 0;
		if ((foreMap[idx / 8] & (0x80 >> (idx % 8))) != 0) {
			if (key->hinsiForeFlag != 0)
				return 0;
		} else if (key->hinsiForeFlag == 0) {
			return 0;
		}
	}
	backMap = (const uint8_t *)key->hinsiBack;
	if (backMap == NULL)
		return 1;
	if (backHinsi != 0) {
		int idx = (int)(uint16_t)(backHinsi - 1u);
		if (idx < (int)key->hinsiBackSize) {
			if ((backMap[idx / 8] & (0x80 >> (idx % 8))) != 0) {
				if (key->hinsiBackFlag == 0)
					return 1;
			} else if (key->hinsiBackFlag != 0) {
				return 1;
			}
		}
	}
	return 0;
}

int IwnnLearnNormalizeScore(struct IwnnClassState *state, int score)
{
	uint32_t rawWord = (uint32_t)score;
	const uint8_t *p = (const uint8_t *)(const void *)&rawWord;
	int maxPos = -1001;
	int minNeg = 1001;
	uint8_t bIdx;

	for (bIdx = 0; bIdx < 4u; ++bIdx, ++p) {
		if (*p != 0) {
			uint8_t mask = 0x80u;
			uint8_t bit = 0;
			uint8_t wIdx = (uint8_t)(8u * (bIdx & 0x1Fu));
			do {
				int16_t w;
				if (wIdx >= 16u)
					break;
				w = state->attrWeights[wIdx];
				if (w != 0 && (*p & mask) != 0) {
					if (maxPos < w)
						maxPos = w;
					if (minNeg > w)
						minNeg = w;
				}
				++bit;
				mask >>= 1;
				++wIdx;
			} while (bit < 8u);
		}
	}
	if (maxPos < 0)
		maxPos = 0;
	if (minNeg > 0)
		minNeg = 0;
	return maxPos + minNeg;
}

static int IwnnGijiConvertCandBytes(const uint8_t *dicBytes, const uint8_t *src,
				    uint16_t byteCount, uint16_t *dst, uint16_t maxBytes)
{
	const uint8_t *lut = &dicBytes[IwnnReadBe32(&dicBytes[28])];
	uint16_t charWidth = IwnnReadBe16(&dicBytes[34]);
	uint16_t *out = dst;
	uint16_t charCount = 0;
	uint16_t i;

	if (charWidth != 2u)
		return 0;
	for (i = 0; i < byteCount; ++i) {
		uint16_t off = (uint16_t)(*src++ * charWidth - charWidth);
		uint32_t needBytes = ((uint32_t)charCount + 2u) << 1;
		if (charWidth == 2u) {
			uint16_t k = 0;
			if (needBytes > maxBytes)
				return maxBytes >> 1;
			do {
				uint8_t *dstB = (uint8_t *)(void *)out;
				dstB[0] = lut[off + k];
				dstB[1] = lut[off + k + 1u];
				++k;
				++out;
				charCount = (uint16_t)(charCount + 1u);
			} while (k < 1u);
		} else {
			if (needBytes > maxBytes)
				return maxBytes >> 1;
			*out++ = lut[off];
			charCount = (uint16_t)(charCount + 1u);
		}
	}
	*out = 0;
	return charCount;
}

int IwnnSearchGijiDic(const struct IwnnSearchKey *key, struct IwnnWordStem *stem)
{
	uint8_t op = key->operation;
	uint8_t phase;
	const uint8_t *dicBytes;
	const uint8_t *entry;
	uint32_t curOff;
	void *savedFore;
	struct IwnnSearchKey *mutKey = (struct IwnnSearchKey *)(uintptr_t)key;
	uint16_t totalEntries;
	uint16_t idx;

	if (op == 1u) {
		if (key->reading[0] == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
		if (key->gijiHinsi == NULL || key->hinsiForeSize == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
	} else if (op == 2u) {
		if (key->gijiHinsi == NULL || key->hinsiForeSize == 0) {
			stem->stemOpFlags = 3;
			return 0;
		}
	} else {
		stem->stemOpFlags = 3;
		return 0;
	}
	if (key->mode != 0) {
		stem->stemOpFlags = 3;
		return 0;
	}
	phase = stem->stemOpFlags & 0x0Fu;
	if (phase != 1u && phase != 2u) {
		stem->stemOpFlags = 3;
		return 0;
	}

	dicBytes = (const uint8_t *)stem->dicData;
	curOff = stem->entryOffset;
	entry = &dicBytes[IwnnReadBe32(&dicBytes[36]) + curOff];
	if (phase != 1u) {
		entry += 10u;
		curOff += 10u;
		if (entry >= &dicBytes[IwnnReadBe32(&dicBytes[40])]) {
			stem->stemOpFlags = 3;
			return 0;
		}
	}

	savedFore = mutKey->hinsiFore;
	mutKey->hinsiFore = mutKey->gijiHinsi;
	totalEntries = (uint16_t)((&dicBytes[IwnnReadBe32(&dicBytes[40])] - entry) / 10);

	for (idx = 0; idx < totalEntries; ++idx, entry += 10u, curOff += 10u) {
		uint16_t foreHinsi = (uint16_t)(((uint32_t)entry[0] << 1) | ((uint32_t)entry[1] >> 7));
		uint16_t backHinsi = (uint16_t)((((uint32_t)entry[1] << 2) | ((uint32_t)entry[2] >> 6)) & 0x1FFu);

		if (IwnnCheckHinsiFilter(key, foreHinsi, backHinsi) != 0) {
			if (key->operation != 2u) {
				const uint8_t *curDic = (const uint8_t *)stem->dicData;
				const uint16_t *keyReading = key->reading;
				uint32_t strOff = (((uint32_t)entry[6] << 16) |
						   ((uint32_t)entry[7] << 8) | entry[8]) & 0xFFFFFu;
				const uint8_t *rawStr = &curDic[IwnnReadBe32(&curDic[44]) + strOff];
				uint16_t yomiBuf[41];
				uint16_t byteLen = entry[9];
				uint16_t gijiLen;
				uint16_t reqLen;

				if (IwnnReadBe16(&curDic[32]) == 0) {
					uint8_t *dstB = (uint8_t *)(void *)yomiBuf;
					uint16_t i;
					gijiLen = byteLen >> 1;
					if (2u * ((uint32_t)gijiLen + 1u) > sizeof(yomiBuf))
						continue;
					for (i = 0; i < gijiLen; ++i) {
						dstB[0] = rawStr[0];
						dstB[1] = rawStr[1];
						rawStr += 2;
						dstB += 2;
					}
					*(uint16_t *)(void *)dstB = 0;
				} else {
					gijiLen = (uint16_t)IwnnGijiConvertCandBytes(
						curDic, rawStr, byteLen, yomiBuf, sizeof(yomiBuf));
					if (2u * ((uint32_t)gijiLen + 1u) > sizeof(yomiBuf))
						continue;
				}
				reqLen = (uint16_t)sce_paf_wcslen((const wchar_t *)keyReading);
				if (gijiLen < reqLen || IwnnStrNCmp(keyReading, yomiBuf, (int16_t)reqLen) != 0)
					continue;
			}
			stem->depth = 16;
			stem->entryOffset = curOff;
			stem->stemOpFlags = 2;
			{
				const uint8_t *d = (const uint8_t *)stem->dicData;
				const uint8_t *e = &d[IwnnReadBe32(&d[36]) + curOff];
				int base = stem->loc.range.minScore;
				int range = stem->yomiInfo - base;
				uint16_t sc = (uint16_t)(base + ((e[2] & 0x3F) * range) / 63);
				mutKey->hinsiFore = savedFore;
				stem->loc.range.score = sc;
			}
			return 1;
		}
	}

	mutKey->hinsiFore = savedFore;
	stem->stemOpFlags = 3;
	return 0;
}

int IwnnGijiGetStroke(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	const uint8_t *dicBytes;
	const uint8_t *entryTbl;
	const uint8_t *entry;
	const uint8_t *strPool;
	uint32_t strOff;
	uint32_t byteLen;
	const uint8_t *rawStr;
	int outChars;

	if ((stem->yomiInfo & 0x7Fu) == 0)
		return -0x64EE;
	dicBytes = (const uint8_t *)stem->dicData;
	entryTbl = &dicBytes[IwnnReadBe32(&dicBytes[36])];
	entry = &entryTbl[stem->entryOffset];
	strOff = (((uint32_t)entry[6] << 16) | ((uint32_t)entry[7] << 8) | entry[8]) & 0xFFFFFu;
	byteLen = entry[9];
	strPool = &dicBytes[IwnnReadBe32(&dicBytes[44])];
	rawStr = &strPool[strOff];

	if (IwnnReadBe16(&dicBytes[32]) == 0) {
		uint16_t words = (uint16_t)(byteLen >> 1);
		uint8_t *bytes = (uint8_t *)(void *)dst;
		if ((uint32_t)maxBytes < ((uint32_t)words + 1u) << 1)
			return -0x6BEE;
		if (words != 0) {
			int rem = (int)words;
			do {
				--rem;
				bytes[0] = rawStr[0];
				bytes[1] = rawStr[1];
				rawStr += 2;
				bytes += 2;
			} while (rem != 0);
		}
		*(uint16_t *)(void *)bytes = 0;
		return (int16_t)words;
	}
	outChars = IwnnGijiConvertCandBytes(dicBytes, rawStr, (uint16_t)byteLen, dst, maxBytes);
	if ((uint32_t)maxBytes < ((uint32_t)outChars + 1u) << 1)
		return -0x6BEE;
	return (int16_t)outChars;
}

int IwnnGijiSetStemAttr(const struct IwnnWordStem *src, struct IwnnWord *dstWord)
{
	const uint8_t *dicBytes;
	const uint8_t *entryTbl;
	const uint8_t *entry;
	struct IwnnWordStem *dst = &dstWord->stem;
	uint16_t strokeBuf[41];
	int yLen;

	if ((src->stemOpFlags & 0x0Fu) == 3u)
		return 0;

	dicBytes = (const uint8_t *)src->dicData;
	entryTbl = &dicBytes[IwnnReadBe32(&dicBytes[36])];
	entry = &entryTbl[src->entryOffset];

	dst->yomiInfo = (dst->yomiInfo & 0xFF80u) | 1u;
	dst->searchLoc = src->searchLoc;

	yLen = IwnnGijiGetStroke(dst, strokeBuf, sizeof(strokeBuf));
	if (yLen <= 0)
		return -0x64EF;

	{
		uint16_t foreHinsi;
		uint16_t backHinsi;
		int16_t candLen;
		int16_t freq;
		uint16_t scaledScore;

		dst->yomiInfo = (uint16_t)yLen;
		foreHinsi = (uint16_t)((((uint32_t)entry[0] << 1) | ((uint32_t)entry[1] >> 7)) & 0x1FFu);
		dst->yomiInfo |= (uint16_t)(foreHinsi << 7);

		backHinsi = (uint16_t)((((uint32_t)entry[1] << 2) | ((uint32_t)entry[2] >> 6)) & 0x1FFu);
		dst->stemInfo = (uint16_t)(backHinsi << 7);

		candLen = (int16_t)(((uint8_t)((entry[5] << 4) | (entry[6] >> 4))) >> 1);
		if (candLen == 0)
			candLen = (int16_t)yLen;
		dst->stemInfo |= (uint16_t)candLen;

		freq = (int16_t)(entry[2] & 0x3F);
		scaledScore = (uint16_t)(
			((int)freq * ((int)src->yomiInfo - (int)src->loc.range.minScore)) / 63 +
			(int)src->loc.range.minScore);
		dstWord->fzkFlagsLow = 0;
		dst->dicScoreLow = scaledScore;
		return 1;
	}
}

int IwnnGijiGetCand(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes)
{
	const uint8_t *dicBytes = (const uint8_t *)stem->dicData;
	const uint8_t *entryTbl = &dicBytes[IwnnReadBe32(&dicBytes[36])];
	const uint8_t *entry = &entryTbl[stem->entryOffset];
	uint32_t candByteLen = (((uint32_t)entry[5] << 4) | ((uint32_t)entry[6] >> 4)) & 0xFFu;
	uint16_t candLen = (uint16_t)(candByteLen >> 1);
	uint16_t tmpBuf[42];

	if ((uint32_t)maxBytes < ((uint32_t)candLen + 1u) << 1)
		return -0x6BED;

	if (candLen != 0) {
		uint32_t strOff = ((uint32_t)entry[3] << 12) | ((uint32_t)entry[4] << 4) | (entry[5] >> 4);
		const uint8_t *candPool = &dicBytes[IwnnReadBe32(&dicBytes[40])];
		const uint8_t *src = &candPool[strOff];
		uint16_t i;
		uint8_t *bytes = (uint8_t *)(void *)dst;
		for (i = 0; i < candLen; ++i) {
			bytes[2u * i] = src[0];
			bytes[2u * i + 1u] = src[1];
			src += 2;
		}
		dst[candLen] = 0;
		return (int16_t)candLen;
	}

	{
		uint32_t strOff = (((uint32_t)entry[6] << 16) | ((uint32_t)entry[7] << 8) | entry[8]) & 0xFFFFFu;
		const uint8_t *strPool = &dicBytes[IwnnReadBe32(&dicBytes[44])];
		const uint8_t *rawStr = &strPool[strOff];
		uint32_t byteLen = entry[9];

		if (IwnnReadBe16(&dicBytes[32]) == 0) {
			uint16_t words = (uint16_t)(byteLen >> 1);
			uint16_t i;
			uint8_t *bytes = (uint8_t *)(void *)dst;
			if ((uint32_t)maxBytes < ((uint32_t)words + 1u) << 1)
				return -0x6BEE;
			for (i = 0; i < words; ++i) {
				bytes[2u * i] = rawStr[0];
				bytes[2u * i + 1u] = rawStr[1];
				rawStr += 2;
			}
			dst[words] = 0;
			return (int16_t)words;
		}
		{
			int words = IwnnGijiConvertCandBytes(dicBytes, rawStr, (uint16_t)byteLen, tmpBuf, maxBytes);
			if ((uint32_t)maxBytes < ((uint32_t)words + 1u) << 1)
				return -0x6BED;
			if (((((uint32_t)entry[3] << 12) | ((uint32_t)entry[4] << 4)) & 0x80000u) != 0) {
				IwnnHiraganaToKatakana(tmpBuf, dst, (uint16_t)words);
			} else {
				uint16_t i;
				for (i = 0; i < (uint16_t)words; ++i)
					dst[i] = tmpBuf[i];
			}
			dst[words] = 0;
			return (int16_t)words;
		}
	}
}
