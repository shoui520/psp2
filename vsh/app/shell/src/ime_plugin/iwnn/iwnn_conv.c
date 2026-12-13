#include "iwnn_internal.h"

typedef int (*IwnnCustomCandFn)(struct IwnnClassState *state, int reqCode, void *param);

struct IwnnCandDicParam {
	struct IwnnDicSet *dicSet;
	void *stemOrResult;
	uint16_t *yomiStr;
	void *resultOrWord;
	uint16_t *strokeStr;
	void *extBuf;
	uint16_t maxBytes;
	uint16_t dicIdx;
	void *optBuf;
	uint16_t subFlag;
	uint16_t modePad;
};

static uint16_t StepUtf16Units(const uint16_t *p)
{
	const uint8_t *b = (const uint8_t *)p;

	if (b[0] >= 0xD8u && b[0] <= 0xDBu && p[1] != 0u)
		return 2u;
	return 1u;
}

static int TestConnectBit(const uint8_t *bitmap, uint16_t pos)
{
	uint16_t bitIdx = (uint16_t)(pos - 1u);

	return (bitmap[bitIdx >> 3] & (0x80u >> (bitIdx % 8u))) != 0u;
}

static uint32_t GetDicTypeForRes(const struct IwnnWordResult *res)
{
	return IwnnGetDicType(&res->stem);
}

static void ResetResultKeepIdx(struct IwnnWordResult *res, uint16_t wordIdx)
{
	IwnnResetWordResult(&res->word);
	res->wordIdx = wordIdx;
	res->fzkStemInfo = 0u;
	res->fzkSubScore = 0u;
	res->fzkTailPad = 0u;
}

static void BuildSyntheticWordResult(struct IwnnWordResult *res, uint16_t *str,
				     uint16_t len, uint16_t hinsiFront, uint16_t hinsiBack)
{
	IwnnResetWordResult(&res->word);
	res->wordIdx = 2049u;
	res->stem.loc.wordPtr = str;
	res->stem.yomiInfo = (uint16_t)((len & 0x7Fu) | (hinsiFront << 7));
	res->stem.stemInfo = (uint16_t)((len & 0x7Fu) | (hinsiBack << 7));
	res->stem.dicScoreLow = (uint16_t)(int16_t)(-1000 * (int16_t)len);
	res->fzkFlags = 2u;
}

static void CopyDicFreqFromSet(const struct IwnnDicSet *set, void *dicHandle,
			       struct IwnnDicFreq *outFreq)
{
	uint16_t i;

	for (i = 0u; i < IWNN_MAX_DICS; ++i) {
		if (set->dic[i].handle == dicHandle) {
			outFreq->base = set->dic[i].dicFreq[0].base;
			outFreq->high = set->dic[i].dicFreq[0].high;
			return;
		}
	}
}

static inline void PrepareLookupDicSets(struct IwnnDicSet *foreSet, struct IwnnDicSet *backSet,
				 struct IwnnDicSet *gijiSet, struct IwnnDicSet *srcSet)
{
	uint16_t i;

	for (i = 0u; i < IWNN_MAX_DICS; ++i) {
		IwnnResetDicInfo(&foreSet->dic[i]);
		if (backSet != NULL)
			IwnnResetDicInfo(&backSet->dic[i]);
		IwnnResetDicInfo(&gijiSet->dic[i]);
	}

	for (i = 0u; i < IWNN_MAX_DICS; ++i) {
		struct IwnnDicInfo *info = &srcSet->dic[i];
		const uint32_t *hdr = (const uint32_t *)info->handle;
		uint32_t dicType;

		if (hdr == NULL || info->dicFreq[0].high < info->dicFreq[0].base)
			continue;

		if (info->type == IWNN_DIC_MEM_ROM)
			dicType = 0x000E0000u;
		else if (info->type == IWNN_DIC_MEM_RAM)
			dicType = 0x000E0001u;
		else if (info->type == IWNN_DIC_MEM_EXTFILE)
			dicType = hdr[0];
		else
			dicType = IwnnSwap32(hdr[2]);

		if (dicType == 0u || dicType == 3u || dicType == 5u || dicType == 6u ||
		    dicType == 0x20002u || dicType == 0x50000u ||
		    dicType == 0x000E0000u || dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN ||
		    dicType == IWNN_DIC_TYPE_COMPRESSED) {
			if (backSet == NULL || (dicType != IWNN_DIC_TYPE_COMPRESSED &&
			    dicType != 0x20002u && dicType != 0x20003u))
				IwnnCopyDicInfo(&foreSet->dic[i], info, 0);
			else
				IwnnCopyDicInfo(&backSet->dic[i], info, 0);
		} else if (dicType == 1u || dicType == 0x000E0001u) {
			IwnnCopyDicInfo(&gijiSet->dic[i], info, 0);
		} else if (backSet != NULL && dicType == IWNN_DIC_TYPE_COMPRESSED) {
			IwnnCopyDicInfo(&backSet->dic[i], info, 0);
		}
	}
}

static void AssocInsertSort(struct IwnnAssocHeader *assoc, int16_t idx)
{
	struct IwnnStemBeamEntry cur = assoc->stems[idx];
	uint16_t curLen = (uint16_t)(cur.lenAndState & 0x7Fu);
	int16_t curScore = (int16_t)(cur.score - 1000);
	uint16_t prevIdx = (idx != 0) ? (uint16_t)(idx - 1) : 0u;
	const struct IwnnStemBeamEntry *prev = &assoc->stems[prevIdx];
	uint16_t prevLen = (uint16_t)(prev->lenAndState & 0x7Fu);
	int16_t prevScore = (int16_t)(prev->score - 1000);

	if (idx != 0 && curLen >= prevLen && (curLen != prevLen || curScore >= prevScore)) {
		int16_t j = (int16_t)(idx - 1);

		while (j >= 0) {
			struct IwnnStemBeamEntry *e = &assoc->stems[j];
			uint16_t eLen = (uint16_t)(e->lenAndState & 0x7Fu);
			int16_t eScore = (int16_t)(e->score - 1000);

			if (curLen < eLen || (curLen == eLen && curScore <= eScore)) {
				assoc->stems[j + 1] = cur;
				return;
			}
			assoc->stems[j + 1] = *e;
			--j;
		}
		assoc->stems[0] = cur;
	} else {
		uint16_t total = assoc->stemCount;
		int16_t j = (int16_t)(idx + 1);

		while ((uint16_t)j < total) {
			struct IwnnStemBeamEntry *e = &assoc->stems[j];
			uint16_t eLen = (uint16_t)(e->lenAndState & 0x7Fu);
			int16_t eScore = (int16_t)(e->score - 1000);

			if (curLen > eLen || (curLen == eLen && curScore > eScore)) {
				assoc->stems[j - 1] = cur;
				return;
			}
			assoc->stems[j - 1] = *e;
			++j;
		}
		assoc->stems[total] = cur;
	}
}

static int AssocAddStem(struct IwnnAssocHeader *assoc, uint8_t replaceOnTie, uint8_t checkHinsi)
{
	uint16_t count = assoc->stemCount;
	struct IwnnStemBeamEntry candidate = assoc->stems[count];
	uint16_t candStart = (uint16_t)(candidate.posAndFlags & 0x7Fu);
	uint16_t candEnd = (uint16_t)(candidate.lenAndState & 0x7Fu);
	int16_t foundIdx = -1;
	int16_t i;

	for (i = 0; (uint16_t)i < count; ++i) {
		const struct IwnnStemBeamEntry *e = &assoc->stems[i];
		uint16_t eEnd = (uint16_t)(e->lenAndState & 0x7Fu);
		uint16_t eStart = (uint16_t)(e->posAndFlags & 0x7Fu);

		if (eEnd == candEnd) {
			if ((!checkHinsi ||
			     ((e->posAndFlags >> 7) == (candidate.posAndFlags >> 7) &&
			      (e->lenAndState >> 7) == (candidate.lenAndState >> 7))) &&
			    eStart == candStart) {
				foundIdx = i;
				break;
			}
		} else if (eEnd < candEnd) {
			break;
		}
	}

	if (foundIdx < 0) {
		assoc->stemCount = (uint16_t)(count + 1u);
		AssocInsertSort(assoc, (int16_t)count);
		if (assoc->stemCount > 40u)
			assoc->stemCount = 40u;
		return 1;
	}

	{
		struct IwnnStemBeamEntry *dst = &assoc->stems[foundIdx];
		int32_t oldScore = (int16_t)(dst->score - 1000);
		int32_t newScore = (int16_t)(candidate.score - 1000);

		if (oldScore < newScore || (replaceOnTie != 0 && oldScore == newScore)) {
			*dst = candidate;
			AssocInsertSort(assoc, foundIdx);
		}
	}
	return 0;
}

static struct IwnnWordResult *GetAssocResultSlot(struct IwnnAssocHeader *assoc, uint16_t idx)
{
	if (idx < IWNN_MAX_CAND_DEDUP)
		return &assoc->results[idx];
	return &assoc->extraResult;
}

static void AssocSortResults(struct IwnnAssocHeader *assoc, int16_t idx)
{
	struct IwnnWordResult tmp;
	uint16_t tmpId;
	int32_t curLen;
	int32_t curScore;

	if (assoc->singleResultFlag == 1u && idx == 0)
		return;

	tmp = *GetAssocResultSlot(assoc, (uint16_t)idx);
	tmpId = assoc->resultIds[idx];
	curLen = (tmp.stem.yomiInfo & 0x7Fu) + (tmp.fzkYomiInfo & 0x7Fu);
	curScore = (int16_t)tmp.stem.dicScoreLow - 1000;

	if (idx != 0) {
		const struct IwnnWordResult *prev = GetAssocResultSlot(assoc, (uint16_t)(idx - 1));
		int32_t prevLen = (prev->stem.yomiInfo & 0x7Fu) + (prev->fzkYomiInfo & 0x7Fu);
		int32_t prevScore = (int16_t)prev->stem.dicScoreLow - 1000;

		if (curLen >= prevLen && (curLen != prevLen || curScore >= prevScore)) {
			int16_t j = (int16_t)(idx - 1);

			while (j >= 0 && assoc->singleResultFlag == 0u) {
				struct IwnnWordResult *slot = GetAssocResultSlot(assoc, (uint16_t)j);
				int32_t sLen = (slot->stem.yomiInfo & 0x7Fu) + (slot->fzkYomiInfo & 0x7Fu);
				int32_t sScore = (int16_t)slot->stem.dicScoreLow - 1000;

				if (curLen < sLen || (curLen == sLen && curScore <= sScore)) {
					*GetAssocResultSlot(assoc, (uint16_t)(j + 1)) = tmp;
					assoc->resultIds[j + 1] = tmpId;
					return;
				}
				*GetAssocResultSlot(assoc, (uint16_t)(j + 1)) = *slot;
				assoc->resultIds[j + 1] = assoc->resultIds[j];
				--j;
			}
			while (j > 0 && assoc->singleResultFlag == 1u) {
				struct IwnnWordResult *slot = GetAssocResultSlot(assoc, (uint16_t)j);
				int32_t sLen = (slot->stem.yomiInfo & 0x7Fu) + (slot->fzkYomiInfo & 0x7Fu);
				int32_t sScore = (int16_t)slot->stem.dicScoreLow - 1000;

				if (curLen < sLen || (curLen == sLen && curScore <= sScore)) {
					*GetAssocResultSlot(assoc, (uint16_t)(j + 1)) = tmp;
					assoc->resultIds[j + 1] = tmpId;
					return;
				}
				*GetAssocResultSlot(assoc, (uint16_t)(j + 1)) = *slot;
				assoc->resultIds[j + 1] = assoc->resultIds[j];
				--j;
			}
			if (assoc->singleResultFlag == 1u && j <= 0) {
				assoc->results[1] = tmp;
				assoc->resultIds[1] = tmpId;
			} else {
				assoc->results[0] = tmp;
				assoc->resultIds[0] = tmpId;
			}
			return;
		}
	}

	{
		uint16_t total = assoc->resultCount;
		int16_t j = (int16_t)(idx + 1);

		while ((uint16_t)j < total) {
			struct IwnnWordResult *slot = GetAssocResultSlot(assoc, (uint16_t)j);
			int32_t sLen = (slot->stem.yomiInfo & 0x7Fu) + (slot->fzkYomiInfo & 0x7Fu);
			int32_t sScore = (int16_t)slot->stem.dicScoreLow - 1000;

			if (curLen > sLen || (curLen == sLen && curScore > sScore)) {
				*GetAssocResultSlot(assoc, (uint16_t)(j - 1)) = tmp;
				assoc->resultIds[j - 1] = tmpId;
				return;
			}
			*GetAssocResultSlot(assoc, (uint16_t)(j - 1)) = *slot;
			assoc->resultIds[j - 1] = assoc->resultIds[j];
			++j;
		}
		if ((uint16_t)j >= total) {
			*GetAssocResultSlot(assoc, total) = tmp;
			assoc->resultIds[total] = tmpId;
		}
	}
}

static int AssocDedupAndPushResult(struct IwnnClassState *state, struct IwnnAssocHeader *assoc,
				   uint8_t replaceOnTie)
{
	uint16_t curIdx = assoc->resultCount;
	struct IwnnWordResult *curRes = GetAssocResultSlot(assoc, curIdx);
	uint16_t dupId = 0u;
	int16_t matchIdx = -2;
	int dedupRes;

	curRes->wordIdx = (uint16_t)((curRes->wordIdx & 0xFF00u) | 0x31u);
	dedupRes = IwnnDedupCandidate(state, curRes, assoc->baseLen, &dupId);
	if (dedupRes >= 0) {
		if (dedupRes == 1) {
			uint16_t i;
			for (i = 0u; i < assoc->resultCount; ++i) {
				if (assoc->resultIds[i] == dupId) {
					matchIdx = (int16_t)i;
					break;
				}
			}
		} else {
			assoc->resultIds[curIdx] = dupId;
			matchIdx = -1;
		}
	}

	if (matchIdx == -2)
		return 0;

	if (matchIdx >= 0) {
		struct IwnnWordResult *dstRes = GetAssocResultSlot(assoc, (uint16_t)matchIdx);
		int32_t newScore = (int16_t)curRes->stem.dicScoreLow - 1000;
		int32_t oldScore = (int16_t)dstRes->stem.dicScoreLow - 1000;

		if (oldScore < newScore || (replaceOnTie != 0 && oldScore == newScore)) {
			curRes->wordIdx = (uint16_t)((curRes->wordIdx & 0xF7FFu) |
						     (dstRes->wordIdx & 0x0800u));
			*dstRes = *curRes;
			AssocSortResults(assoc, matchIdx);
		}
		return 0;
	}

	{
		uint16_t pushIdx = assoc->resultCount;
		assoc->resultCount = (uint16_t)(pushIdx + 1u);
		AssocSortResults(assoc, (int16_t)pushIdx);
		if (assoc->resultCount > IWNN_MAX_CAND_DEDUP)
			assoc->resultCount = IWNN_MAX_CAND_DEDUP;
		return 1;
	}
}

static inline void PopAssocResult(struct IwnnAssocHeader *assoc, struct IwnnWordResult *outRes)
{
	uint16_t i;

	*outRes = assoc->results[0];
	for (i = 1u; i < assoc->resultCount; ++i)
		*GetAssocResultSlot(assoc, (uint16_t)(i - 1u)) = *GetAssocResultSlot(assoc, i);
	assoc->resultCount--;
}

static void AssocInit(struct IwnnClassState *state, struct IwnnAssocHeader *assoc)
{
	uint16_t i;

	assoc->readingPtr = NULL;
	assoc->baseLen = 0u;
	for (i = 0u; i <= 40u; ++i) {
		assoc->stems[i].posAndFlags = 0u;
		assoc->stems[i].lenAndState = 0u;
		assoc->stems[i].score = 0;
	}
	assoc->stemCount = 0u;
	for (i = 0u; i < IWNN_MAX_CAND_DEDUP; ++i)
		ResetResultKeepIdx(&assoc->results[i], 1u);
	assoc->resultCount = 0u;

	for (i = 0u; i < IWNN_MAX_DICS; ++i) {
		IwnnResetDicInfo(&assoc->foreDicSet.dic[i]);
		IwnnResetDicInfo(&assoc->backDicSet.dic[i]);
		IwnnResetDicInfo(&assoc->gijiDicSet.dic[i]);
	}
	assoc->foreDicSet.rHandle[0] = NULL;
	assoc->foreDicSet.rHandle[1] = NULL;
	assoc->foreDicSet.keyword = NULL;
	assoc->foreDicSet.modeState = 0u;
	assoc->foreDicSet.keywordBuf[0] = 0u;
	assoc->foreDicSet.keywordBuf[1] = 0u;
	assoc->backDicSet.rHandle[0] = NULL;
	assoc->backDicSet.rHandle[1] = NULL;
	assoc->backDicSet.keyword = NULL;
	assoc->backDicSet.modeState = 0u;
	assoc->backDicSet.keywordBuf[0] = 0u;
	assoc->backDicSet.keywordBuf[1] = 0u;
	assoc->gijiDicSet.rHandle[0] = NULL;
	assoc->gijiDicSet.rHandle[1] = NULL;
	assoc->gijiDicSet.keyword = NULL;
	assoc->gijiDicSet.modeState = 0u;
	assoc->gijiDicSet.keywordBuf[0] = 0u;
	assoc->gijiDicSet.keywordBuf[1] = 0u;

	assoc->workDicSet = NULL;
	assoc->yomiPtr = 0u;
	assoc->singleResultFlag = 0u;
	assoc->searchPhase = 0u;
	assoc->branches = state->arena.assoc.branches;
	for (i = 0u; i < 40u; ++i)
		state->arena.assoc.branches[i].cursorSlot = &state->arena.assoc.cursorSlots[i];
}

static int AssocExpandOrPop(struct IwnnClassState *state, struct IwnnAssocHeader *assoc,
			    struct IwnnWordResult *outRes)
{
	uint8_t dummyStatus[4];
	int16_t pushed = 0;

	if (assoc->searchPhase == 0u) {
		const uint8_t *ruleDic = (const uint8_t *)assoc->workDicSet->rHandle[0];
		uint32_t rowPtr = 0u;
		uint16_t pos = 1u;
		uint16_t startCh;

		state->arena.assoc.activeBranchCount = 0u;
		IwnnRuleGetConnectRow(ruleDic, assoc->posNumBack, 0u, &rowPtr);
		startCh = StepUtf16Units(assoc->readingPtr);

		while (pos <= assoc->baseLen) {
			uint16_t brIdx = state->arena.assoc.activeBranchCount;
			struct IwnnAssocBranchInfo *br = &assoc->branches[brIdx];
			struct IwnnAssocCursorSlot *slot = br->cursorSlot;
			int initErr;

			slot->key.operation = 0u;
			slot->key.mode = 0u;
			slot->key.dicSet = &assoc->backDicSet;
			IwnnResetSearchKey(&slot->key);
			slot->key.dicSet = &assoc->backDicSet;
			slot->key.gijiHinsi = (void *)(uintptr_t)rowPtr;
			slot->key.hinsiBack = (void *)(uintptr_t)assoc->frontLimit;
			slot->key.hinsiBackFlag = assoc->posNumBack;
			slot->key.hinsiBackSize = 0u;
			slot->key.extLen = assoc->backLimit;
			slot->key.yomiReserve = 0u;
			slot->key.reading = assoc->readingPtr;
			slot->key.readingLen = pos;
			slot->key.kanji = NULL;
			slot->key.charset = NULL;
			slot->key.endByte = 1u;

			initErr = IwnnEnumInit(state, &slot->key, 1u, dummyStatus);
			if (initErr < 0)
				return initErr;
			if (initErr != 0) {
				struct IwnnWordResult word;
				int nextRes;

				br->activeFlag = 1u;
				for (;;) {
					nextRes = IwnnNextWordSearch(state, &slot->key, &word, 1u);
					if (nextRes <= 0)
						break;
					br->candidates[1] = word;
					if ((word.stem.yomiInfo & 0x7Fu) <= 40u) {
						uint16_t hinsiBack = (uint16_t)(word.stem.stemInfo >> 7);
						uint32_t rowAddr = 0u;
						uint16_t fzkPos = assoc->posSym;

						if (word.fzkFlags == 0u ||
						    (hinsiBack != 0u && fzkPos != 0u &&
						     assoc->frontLimit >= fzkPos &&
						     assoc->backLimit >= hinsiBack &&
						     (IwnnRuleGetConnectRow(ruleDic, hinsiBack, 0u, &rowAddr),
						      TestConnectBit((const uint8_t *)(uintptr_t)rowAddr, fzkPos)))) {
							br->candIdx = 1u;
							break;
						}
					}
				}
				if (nextRes < 0)
					return nextRes;
				if (nextRes == 0)
					br->activeFlag = 0u;
				state->arena.assoc.activeBranchCount++;
			} else if (dummyStatus[0] == 1u) {
				break;
			}
			pos = (uint16_t)(pos + StepUtf16Units(&assoc->readingPtr[pos]));
		}
		assoc->searchPhase = 1u;
	}

	if (assoc->searchPhase == 1u) {
		const uint8_t *ruleDic = (const uint8_t *)assoc->workDicSet->rHandle[0];

		while (outRes == NULL || assoc->resultCount == 0u) {
			uint16_t brCount = state->arena.assoc.activeBranchCount;
			uint16_t bestIdx = 0u;
			int32_t bestScore = -1000;
			uint8_t foundAny = 1u;
			uint16_t b;

			for (b = 0u; b < brCount; ++b) {
				struct IwnnAssocBranchInfo *br = &assoc->branches[b];

				if (br->activeFlag != 0u) {
					int32_t sc = (int16_t)br->candidates[br->candIdx].stem.dicScoreLow - 1000;
					if (foundAny != 0u || bestScore < sc) {
						bestScore = sc;
						bestIdx = b;
						foundAny = 0u;
					}
				}
			}

			if (foundAny != 0u) {
				assoc->searchPhase = 2u;
				break;
			}

			{
				struct IwnnAssocBranchInfo *bestBr = &assoc->branches[bestIdx];
				uint16_t nextIdx;
				uint16_t stemIdx;

				for (stemIdx = 0u; stemIdx < assoc->stemCount; ++stemIdx) {
					const struct IwnnStemBeamEntry *st = &assoc->stems[stemIdx];
					uint16_t stemSpan = (uint16_t)((st->lenAndState & 0x7Fu) - (st->posAndFlags & 0x7Fu));
					struct IwnnWordResult *fzkSrc = &bestBr->candidates[bestBr->candIdx];
					uint16_t matchPos = 0u;
					uint16_t sumLen = 0u;
					uint16_t k;

					for (k = 0u; k < bestBr->candIdx; ++k) {
						sumLen = (uint16_t)(sumLen + (bestBr->candidates[k].stem.yomiInfo & 0x7Fu));
						if (sumLen == stemSpan)
							break;
						++matchPos;
					}
					if (sumLen != stemSpan)
						continue;

					{
						uint16_t leftHinsi = (uint16_t)(st->posAndFlags >> 7);
						uint16_t rightHinsi = (uint16_t)(fzkSrc->stem.stemInfo >> 7);
						uint32_t rowAddr = 0u;
						int canConnect = 0;

						if (leftHinsi != 0u) {
							if (rightHinsi != 0u &&
							    assoc->frontLimit >= leftHinsi &&
							    assoc->backLimit >= rightHinsi) {
								IwnnRuleGetConnectRow(ruleDic, rightHinsi, 0u, &rowAddr);
								canConnect = TestConnectBit((const uint8_t *)(uintptr_t)rowAddr, leftHinsi);
							}
						} else {
							uint16_t bosPos = assoc->posEos;
							if (rightHinsi != 0u && bosPos != 0u &&
							    assoc->frontLimit >= bosPos &&
							    assoc->backLimit >= rightHinsi) {
								IwnnRuleGetConnectRow(ruleDic, rightHinsi, 0u, &rowAddr);
								canConnect = TestConnectBit((const uint8_t *)(uintptr_t)rowAddr, bosPos);
							}
						}

						if (canConnect) {
							struct IwnnWordResult *dst =
								GetAssocResultSlot(assoc, assoc->resultCount);
							int32_t fzkScore = (int16_t)bestBr->candidates[1].stem.dicScoreLow;
							uint16_t fzkYomi = 0u;
							uint16_t fzkSub = 0u;
							uint8_t step;

							*dst = bestBr->candidates[1];
							dst->wordIdx = (uint16_t)((bestBr->candidates[1].wordIdx & 0xFFF0u) | 1u);
							dst->stem.yomiInfo = (uint16_t)((dst->stem.yomiInfo & 0xFF80u) |
											(stemSpan & 0x7Fu));
							dst->fzkFlags = (uint8_t)((dst->fzkFlags & 0x0Fu) |
										  (((matchPos + 1u) & 0xFu) << 4));
							dst->fzkYomiInfo = (uint16_t)((dst->fzkYomiInfo & 0xFF80u) |
										      (st->posAndFlags & 0x7Fu) |
										      (st->posAndFlags & 0xFF80u));
							dst->fzkStemInfo = (uint16_t)((dst->fzkStemInfo & 0x007Fu) |
										      (st->lenAndState & 0xFF80u));

							for (step = 0u; step < (uint8_t)matchPos; ++step) {
								int32_t sc = (int16_t)bestBr->candidates[step + 2u].stem.dicScoreLow;
								fzkYomi = (uint16_t)(fzkYomi + (bestBr->candidates[step + 2u].stem.yomiInfo & 0x7Fu));
								if (fzkScore < sc)
									fzkScore = sc;
							}
							dst->stem.dicScoreLow = (uint16_t)(int16_t)fzkScore;
							fzkSub = (uint16_t)(((dst->stem.stemInfo & 0x7Fu) + fzkYomi) & 0x7Fu);
							dst->stem.stemInfo = (uint16_t)(fzkSub |
											(bestBr->candidates[matchPos + 1u].stem.stemInfo & 0xFF80u));

							if ((fzkSub + (dst->fzkStemInfo & 0x7Fu)) <= 40u) {
								if (state->filter.charFilter != NULL) {
									struct IwnnFilterPair pair;
									pair.res = dst;
									pair.ctx = state->filter.charCtx;
									if (state->filter.charFilter(state, &pair) != 0 &&
									    AssocDedupAndPushResult(state, assoc, 0u) > 0)
										++pushed;
								} else if (AssocDedupAndPushResult(state, assoc, 0u) > 0) {
									++pushed;
								}
							}
						}
					}
				}

				nextIdx = (uint16_t)(bestBr->candIdx + 1u);
				if (nextIdx >= 6u) {
					bestBr->activeFlag = 0u;
				} else {
					int nextRes = 0;
					bestBr->candIdx = (uint8_t)nextIdx;
					for (;;) {
						struct IwnnWordResult word;
						nextRes = IwnnNextWordSearch(state, &bestBr->cursorSlot->key, &word, 1u);
						if (nextRes <= 0)
							break;
						bestBr->candidates[nextIdx] = word;
						if ((word.stem.yomiInfo & 0x7Fu) <= 40u) {
							uint16_t hinsiBack = (uint16_t)(word.stem.stemInfo >> 7);
							uint32_t rowAddr = 0u;
							if (word.fzkFlags == 0u ||
							    (hinsiBack != 0u && assoc->posSym != 0u &&
							     assoc->frontLimit >= assoc->posSym &&
							     assoc->backLimit >= hinsiBack &&
							     (IwnnRuleGetConnectRow(ruleDic, hinsiBack, 0u, &rowAddr),
							      TestConnectBit((const uint8_t *)(uintptr_t)rowAddr, assoc->posSym)))) {
								break;
							}
						}
					}
					if (nextRes < 0)
						return nextRes;
					if (nextRes == 0)
						bestBr->activeFlag = 0u;
				}
			}
		}
		if (outRes != NULL && assoc->resultCount != 0u) {
			PopAssocResult(assoc, outRes);
			return 1;
		}
		return pushed;
	}

	if (assoc->searchPhase == 2u) {
		const uint8_t *ruleDic = (const uint8_t *)assoc->workDicSet->rHandle[0];
		uint32_t rowPtr = 0u;
		uint16_t stemIdx;

		state->arena.assoc.activeBranchCount = 0u;
		IwnnRuleGetConnectRow(ruleDic, assoc->posNumBack, 0u, &rowPtr);

		for (stemIdx = 0u; stemIdx < assoc->stemCount; ++stemIdx) {
			const struct IwnnStemBeamEntry *st = &assoc->stems[stemIdx];
			struct IwnnAssocBranchInfo *br =
				&assoc->branches[state->arena.assoc.activeBranchCount];
			struct IwnnAssocCursorSlot *slot = br->cursorSlot;
			uint16_t stemHinsi = (uint16_t)(st->posAndFlags >> 7);
			uint16_t len = (uint16_t)((st->lenAndState & 0x7Fu) - (st->posAndFlags & 0x7Fu));
			uint32_t hinsiRow = 0u;
			int initErr;

			slot->key.operation = 0u;
			slot->key.mode = 0u;
			slot->key.dicSet = &assoc->gijiDicSet;
			IwnnResetSearchKey(&slot->key);
			slot->key.dicSet = &assoc->gijiDicSet;
			slot->key.gijiHinsi = (void *)(uintptr_t)rowPtr;
			slot->key.hinsiBack = (void *)(uintptr_t)assoc->frontLimit;
			slot->key.hinsiBackFlag = assoc->posNumBack;
			slot->key.hinsiBackSize = 0u;
			IwnnRuleGetConnectRow(ruleDic, (stemHinsi != 0u) ? stemHinsi : assoc->posEos,
					      1u, &hinsiRow);
			slot->key.hinsiFore = (void *)(uintptr_t)hinsiRow;
			slot->key.extLen = assoc->backLimit;
			slot->key.yomiReserve = 0u;
			slot->key.reading = assoc->readingPtr;
			slot->key.readingLen = len;
			slot->key.kanji = NULL;
			slot->key.charset = NULL;
			slot->key.endByte = ((st->posAndFlags & 0x7Fu) != 0u) ? 1u : 0u;

			initErr = IwnnEnumInit(state, &slot->key, 1u, dummyStatus);
			if (initErr < 0)
				return initErr;
			if (initErr != 0) {
				int nextRes;
				br->activeFlag = 1u;
				for (;;) {
					struct IwnnWordResult word;
					nextRes = IwnnNextWordSearch(state, &slot->key, &word, 1u);
					if (nextRes <= 0)
						break;
					br->candidates[0] = word;
					if ((word.stem.yomiInfo & 0x7Fu) <= 40u) {
						uint16_t wordHinsi = (uint16_t)(word.stem.stemInfo >> 7);
						uint32_t rowAddr = 0u;

						if (word.fzkFlags == 0u ||
						    (wordHinsi != 0u && stemHinsi != 0u &&
						     assoc->frontLimit >= stemHinsi &&
						     assoc->backLimit >= wordHinsi &&
						     (IwnnRuleGetConnectRow(ruleDic, wordHinsi, 0u, &rowAddr),
						      TestConnectBit((const uint8_t *)(uintptr_t)rowAddr, stemHinsi)))) {
							br->candIdx = 0u;
							break;
						}
					}
				}
				if (nextRes < 0)
					return nextRes;
				if (nextRes == 0)
					br->activeFlag = 0u;
				state->arena.assoc.activeBranchCount++;
			}
		}
		assoc->searchPhase = 3u;
	}

	if (assoc->searchPhase == 3u) {
		while (outRes == NULL || assoc->resultCount == 0u) {
			uint16_t brCount = state->arena.assoc.activeBranchCount;
			uint16_t bestIdx = 0u;
			int32_t bestScore = -1000;
			uint8_t foundAny = 1u;
			uint16_t b;

			for (b = 0u; b < brCount; ++b) {
				struct IwnnAssocBranchInfo *br = &assoc->branches[b];
				if (br->activeFlag != 0u) {
					int32_t sc = (int16_t)br->candidates[br->candIdx].stem.dicScoreLow - 1000;
					if (foundAny != 0u || bestScore < sc) {
						bestScore = sc;
						bestIdx = b;
						foundAny = 0u;
					}
				}
			}
			if (foundAny != 0u) {
				assoc->searchPhase = 5u;
				break;
			}

			{
				struct IwnnAssocBranchInfo *bestBr = &assoc->branches[bestIdx];
				const struct IwnnStemBeamEntry *st = &assoc->stems[bestIdx];
				struct IwnnWordResult *dst = GetAssocResultSlot(assoc, assoc->resultCount);
				const uint8_t *ruleDic = (const uint8_t *)assoc->workDicSet->rHandle[0];
				int nextRes;

				*dst = bestBr->candidates[0];
				dst->wordIdx = (uint16_t)((bestBr->candidates[0].wordIdx & 0xFFF0u) | 1u);
				dst->fzkYomiInfo = (uint16_t)((dst->fzkYomiInfo & 0xFF80u) |
							      (st->posAndFlags & 0x7Fu) |
							      (st->posAndFlags & 0xFF80u));
				dst->fzkStemInfo = (uint16_t)((dst->fzkStemInfo & 0x007Fu) |
							      (st->lenAndState & 0xFF80u));

				if ((dst->stem.stemInfo & 0x7Fu) + (dst->fzkStemInfo & 0x7Fu) <= 40u) {
					if (state->filter.charFilter != NULL) {
						struct IwnnFilterPair pair;
						pair.res = dst;
						pair.ctx = state->filter.charCtx;
						if (state->filter.charFilter(state, &pair) != 0 &&
						    AssocDedupAndPushResult(state, assoc, 0u) > 0)
							++pushed;
					} else if (AssocDedupAndPushResult(state, assoc, 0u) > 0) {
						++pushed;
					}
				}

				for (;;) {
					struct IwnnWordResult word;
					nextRes = IwnnNextWordSearch(state, &bestBr->cursorSlot->key, &word, 1u);
					if (nextRes <= 0)
						break;
					bestBr->candidates[0] = word;
					if ((word.stem.yomiInfo & 0x7Fu) <= 40u) {
						uint16_t leftHinsi = (uint16_t)(st->posAndFlags >> 7);
						uint16_t rightHinsi = (uint16_t)(word.stem.stemInfo >> 7);
						uint32_t rowAddr = 0u;
						if (word.fzkFlags == 0u ||
						    (leftHinsi != 0u && rightHinsi != 0u &&
						     assoc->frontLimit >= leftHinsi &&
						     assoc->backLimit >= rightHinsi &&
						     (IwnnRuleGetConnectRow(ruleDic, rightHinsi, 0u, &rowAddr),
						      TestConnectBit((const uint8_t *)(uintptr_t)rowAddr, leftHinsi)))) {
							break;
						}
					}
				}
				if (nextRes < 0)
					return nextRes;
				if (nextRes == 0)
					bestBr->activeFlag = 0u;
			}
		}
		if (outRes != NULL && assoc->resultCount != 0u) {
			PopAssocResult(assoc, outRes);
			return 1;
		}
		return pushed;
	}

	if (outRes != NULL && assoc->resultCount != 0u) {
		PopAssocResult(assoc, outRes);
		return 1;
	}
	return pushed;
}

static int AssocBuildStemLattice(struct IwnnClassState *state, struct IwnnAssocHeader *assoc)
{
	const uint8_t *ruleDic = (const uint8_t *)assoc->workDicSet->rHandle[0];
	struct IwnnSearchKey key;
	struct IwnnSearchCursor cursors[IWNN_MAX_DICS];
	uint8_t dummyStatus[4];
	int16_t maxEnd = 0;

	(void)cursors;
	IwnnResetSearchKey(&key);
	key.operation = 0u;
	key.dicSet = &assoc->foreDicSet;
	key.hinsiBackFlag = assoc->backLimit;
	key.yomiReserve = 1u;

	for (;;) {
		int16_t startPos = -1;
		uint16_t stemCursor = 0u;

		if (assoc->stemCount != 0u) {
			int16_t s = (int16_t)(assoc->stemCount - 1u);
			int16_t candMax = -1;

			while (s >= 0) {
				uint16_t curEnd = (uint16_t)(assoc->stems[s].lenAndState & 0x7Fu);
				if (candMax == -1) {
					if ((int16_t)curEnd > maxEnd)
						candMax = (int16_t)curEnd;
				} else if ((int16_t)curEnd > candMax) {
					stemCursor = (uint16_t)(s + 1);
					maxEnd = (int16_t)(assoc->stems[stemCursor].lenAndState & 0x7Fu);
					startPos = maxEnd;
					break;
				}
				--s;
			}
		} else {
			startPos = 0;
		}

		if (startPos <= 0)
			break;

		{
			uint16_t endPos = (uint16_t)startPos;
			while (endPos <= assoc->baseLen) {
				if (endPos != (uint16_t)startPos) {
					int initRes;
					key.reading = &assoc->readingPtr[startPos];
					key.readingLen = (uint16_t)(endPos - (uint16_t)startPos);
					initRes = IwnnEnumInit(state, &key, 1u, dummyStatus);
					if (initRes < 0)
						return initRes;
					if (initRes != 0) {
						while (stemCursor < assoc->stemCount &&
						       (assoc->stems[stemCursor].lenAndState & 0x7Fu) == (uint16_t)startPos) {
							struct IwnnSearchKey workKey;
							struct IwnnWordResult word;
							int nextRes;

							workKey = key;
							while ((nextRes = IwnnNextWordSearch(state, &workKey, &word, 1u)) > 0) {
								struct IwnnStemBeamEntry st = assoc->stems[stemCursor];
								uint16_t wordHinsi = (uint16_t)(word.stem.yomiInfo >> 7);
								uint16_t prevHinsi = (uint16_t)(st.lenAndState >> 7);
								uint32_t rowAddr = 0u;
								int ok = ((st.posAndFlags & 0x7Fu) == 0u);

								if (!ok && wordHinsi != 0u && prevHinsi != 0u &&
								    assoc->frontLimit >= wordHinsi &&
								    assoc->backLimit >= prevHinsi) {
									IwnnRuleGetConnectRow(ruleDic, prevHinsi, 0u, &rowAddr);
									ok = TestConnectBit((const uint8_t *)(uintptr_t)rowAddr, wordHinsi);
								}
								if (ok &&
								    ((st.lenAndState & 0x7Fu) + (word.stem.stemInfo & 0x7Fu)) <= 40u) {
									struct IwnnStemBeamEntry *nextSt =
										&assoc->stems[assoc->stemCount];
									uint16_t newPos = st.posAndFlags;

									if ((newPos & 0x7Fu) == 0u)
										newPos = (uint16_t)((word.stem.yomiInfo & 0xFF80u) | (newPos & 0x7Fu));
									nextSt->posAndFlags = (uint16_t)((newPos & 0xFF80u) |
													 (((newPos & 0x7Fu) + (uint8_t)(endPos - startPos)) & 0x7Fu));
									nextSt->lenAndState = (uint16_t)((((st.lenAndState & 0x7Fu) + (endPos - startPos)) & 0x7Fu) |
													 (word.stem.stemInfo & 0xFF80u));
									nextSt->score = (int16_t)(st.score + (int16_t)word.stem.dicScoreLow);
									if (AssocAddStem(assoc, 0u, 1u) > 0) {
										++stemCursor;
										if (stemCursor >= assoc->stemCount)
											break;
									}
								}
							}
							if (nextRes < 0)
								return nextRes;
							++stemCursor;
						}
					} else if (dummyStatus[0] == 1u) {
						break;
					}
				}
				endPos = (uint16_t)(endPos + StepUtf16Units(&assoc->readingPtr[endPos]));
			}
		}
	}

	{
		uint16_t kept = 0u;
		uint16_t s = 0u;
		while (s < assoc->stemCount &&
		       (assoc->stems[s].lenAndState & 0x7Fu) == assoc->baseLen) {
			struct IwnnStemBeamEntry *cur = &assoc->stems[s];
			uint16_t hinsi = (uint16_t)(cur->lenAndState >> 7);
			uint32_t rowAddr = 0u;
			int keep = ((cur->posAndFlags & 0x7Fu) == 0u);

			if (!keep && hinsi != 0u && assoc->posEos != 0u &&
			    assoc->frontLimit >= assoc->posEos &&
			    assoc->backLimit >= hinsi) {
				IwnnRuleGetConnectRow(ruleDic, hinsi, 0u, &rowAddr);
				keep = TestConnectBit((const uint8_t *)(uintptr_t)rowAddr, assoc->posEos);
			}
			if (keep) {
				++kept;
				++s;
			} else {
				uint16_t k;
				for (k = (uint16_t)(s + 1u); k < assoc->stemCount; ++k)
					assoc->stems[k - 1u] = assoc->stems[k];
				assoc->stemCount--;
			}
		}
		assoc->stemCount = kept;
		return kept;
	}
}

static int AssocNextCandidate(struct IwnnClassState *state, struct IwnnAssocHeader *assoc,
			      struct IwnnWordResult *outRes)
{
	if (assoc->searchPhase == 0u) {
		const uint16_t *ruleDic = (const uint16_t *)assoc->workDicSet->rHandle[0];
		uint16_t step;
		int charCount;
		int skipCount = 0;
		uint16_t pos;

		PrepareLookupDicSets(&assoc->foreDicSet, &assoc->backDicSet,
				     &assoc->gijiDicSet, assoc->workDicSet);
		if (ruleDic == NULL)
			return IWNN_MAKE_ERR(0x08, 0x07);

		assoc->posEos = (uint16_t)IwnnRuleGetPos(ruleDic, 0);
		assoc->posBos = (uint16_t)IwnnRuleGetPos(ruleDic, 1);
		assoc->posFzk = (uint16_t)IwnnRuleGetPos(ruleDic, 2);
		assoc->posNumBack = (uint16_t)IwnnRuleGetPos(ruleDic, 14);
		assoc->posSymBack = (uint16_t)IwnnRuleGetPos(ruleDic, 3);
		if (assoc->posEos == 0u || assoc->posBos == 0u || assoc->posFzk == 0u ||
		    assoc->posNumBack == 0u || assoc->posSymBack == 0u) {
			return IWNN_MAKE_ERR(0x07, 0x07);
		}
		IwnnRuleGetPosLimits((const uint8_t *)ruleDic, &assoc->frontLimit, &assoc->backLimit);

		charCount = 0;
		pos = 0u;
		while (pos < assoc->baseLen) {
			pos = (uint16_t)(pos + StepUtf16Units(&assoc->readingPtr[pos]));
			++charCount;
		}
		if (charCount > 20)
			skipCount = charCount - 21;

		step = StepUtf16Units(assoc->readingPtr);
		while (step <= assoc->baseLen) {
			if (skipCount != 0) {
				--skipCount;
			} else {
				struct IwnnStemBeamEntry *st = &assoc->stems[assoc->stemCount];
				st->posAndFlags = 0u;
				st->lenAndState = (uint16_t)(step & 0x7Fu);
				st->score = 0;
				AssocAddStem(assoc, 1u, 0u);
			}
			step = (uint16_t)(step + StepUtf16Units(&assoc->readingPtr[step]));
		}

		if (AssocBuildStemLattice(state, assoc) < 0)
			return -1;
	}

	if (assoc->singleResultFlag != 0u && outRes == NULL) {
		struct IwnnWordResult lastRes;
		uint16_t dupId = 0u;
		int err;

		lastRes = *(const struct IwnnWordResult *)(uintptr_t)assoc->yomiPtr;
		assoc->results[0] = lastRes;
		assoc->results[0].wordIdx = (uint16_t)((assoc->results[0].wordIdx & 0xFF00u) | 0x31u);
		assoc->resultCount = 1u;
		err = IwnnDedupCandidate(state, &assoc->results[0], assoc->baseLen, &dupId);
		if (err < 0)
			return err;
		assoc->resultIds[0] = dupId;
	}
	return AssocExpandOrPop(state, assoc, outRes);
}

int IwnnAssocSearch(struct IwnnClassState *state, struct IwnnDicSet *dicSet,
		    const struct IwnnWordResult *seedRes, struct IwnnWordResult *outRes)
{
	struct IwnnAssocHeader *assoc = &state->arena.assoc.header;

	if (dicSet == NULL)
		return IWNN_MAKE_ERR(0x00, 0x33);
	if (outRes == NULL)
		return IWNN_MAKE_ERR(0x05, 0x33);
	if (seedRes != NULL) {
		AssocInit(state, assoc);
		assoc->workDicSet = dicSet;
		assoc->readingPtr = (uint16_t *)seedRes->stem.loc.wordPtr;
		assoc->baseLen = (uint16_t)((seedRes->stem.yomiInfo & 0x7Fu) +
					    (seedRes->fzkYomiInfo & 0x7Fu));
		assoc->singleResultFlag = 0u;
	}
	return AssocNextCandidate(state, assoc, outRes);
}

static void ConvInit(struct IwnnConvWork *conv)
{
	uint16_t i;

	for (i = 0u; i <= 100u; ++i) {
		struct IwnnConvClause *cl = &conv->clauses[i];
		uint16_t w;

		cl->yomiLen = 0u;
		cl->candLen = 0u;
		cl->score = 0;
		cl->wordCount = 0u;
		cl->fzkRetryCount = 0u;
		cl->statusFlags = 0u;
		for (w = 0u; w < 2u; ++w)
			ResetResultKeepIdx(&cl->words[w], 1u);
	}
	conv->clauseCount = 0u;
	for (i = 0u; i < IWNN_MAX_DICS; ++i) {
		IwnnResetDicInfo(&conv->frontDicSet.dic[i]);
		IwnnResetDicInfo(&conv->backDicSet.dic[i]);
	}
	conv->frontDicSet.rHandle[0] = NULL;
	conv->frontDicSet.rHandle[1] = NULL;
	conv->frontDicSet.keyword = NULL;
	conv->frontDicSet.modeState = 0u;
	conv->frontDicSet.keywordBuf[0] = 0u;
	conv->frontDicSet.keywordBuf[1] = 0u;
	conv->backDicSet.rHandle[0] = NULL;
	conv->backDicSet.rHandle[1] = NULL;
	conv->backDicSet.keyword = NULL;
	conv->backDicSet.modeState = 0u;
	conv->backDicSet.keywordBuf[0] = 0u;
	conv->backDicSet.keywordBuf[1] = 0u;
	conv->yomiLen = 0u;
	conv->yomiPtr = NULL;
	conv->workDicSet = NULL;
	conv->modeFlag = 0u;
	conv->singleFlag = 0u;
	conv->maxClauses = 0u;
}

static int ConvAppendWord(struct IwnnClassState *state, struct IwnnConvWork *conv,
			  struct IwnnConvClause *clause, const struct IwnnWordResult *wordRes)
{
	uint8_t idx = clause->wordCount;
	uint16_t wordLen;
	uint16_t stemHinsi;
	uint32_t rowAddr = 0u;

	if (idx >= 2u)
		return 0;

	if (state->hdr.morphMode == 3u) {
		wordLen = (uint16_t)((wordRes->stem.yomiInfo & 0x7Fu) + (wordRes->fzkYomiInfo & 0x7Fu));
	} else {
		wordLen = (uint16_t)((wordRes->stem.stemInfo & 0x7Fu) + (wordRes->fzkStemInfo & 0x7Fu));
	}
	if ((int)(clause->candLen + wordLen) > conv->maxTotalLen)
		return 0;

	clause->words[idx] = *wordRes;
	clause->wordCount = (uint8_t)(idx + 1u);
	clause->candLen = (uint16_t)(clause->candLen + wordLen);
	clause->yomiLen = (uint16_t)(clause->yomiLen +
				     (wordRes->stem.yomiInfo & 0x7Fu) +
				     (wordRes->fzkYomiInfo & 0x7Fu));
	clause->score += (int16_t)wordRes->stem.dicScoreLow - 1000;

	if ((wordRes->fzkYomiInfo & 0x7Fu) != 0u)
		stemHinsi = (uint16_t)(wordRes->fzkStemInfo >> 7);
	else
		stemHinsi = (uint16_t)(wordRes->stem.stemInfo >> 7);

	IwnnRuleGetConnectRow((const uint8_t *)conv->workDicSet->rHandle[0],
			      stemHinsi, 0u, &rowAddr);
	clause->connectRow = (const uint8_t *)(uintptr_t)rowAddr;
	return 1;
}

static void ConvInsertSort(struct IwnnConvWork *conv, int16_t idx)
{
	struct IwnnConvClause cur = conv->clauses[idx];
	uint16_t curYomi = cur.yomiLen;
	int32_t curScore = cur.score;
	uint16_t curSingle = (uint16_t)(cur.fzkRetryCount & 0x7Fu);

	if (idx > 0) {
		struct IwnnConvClause *prev = &conv->clauses[idx - 1];
		uint16_t prevYomi = prev->yomiLen;

		if (curSingle == 1u)
			curYomi = 0u;
		else if ((prev->fzkRetryCount & 0x7Fu) == 1u)
			prevYomi = 0u;

		if (curYomi >= prevYomi && (curYomi != prevYomi || curScore >= prev->score)) {
			int16_t j = (int16_t)(idx - 1);

			while (j >= 0) {
				struct IwnnConvClause *e = &conv->clauses[j];
				uint16_t eYomi = e->yomiLen;
				uint16_t cYomi = cur.yomiLen;

				if (curSingle == 1u)
					cYomi = 0u;
				else if ((e->fzkRetryCount & 0x7Fu) == 1u)
					eYomi = 0u;

				if (cYomi < eYomi || (cYomi == eYomi && curScore <= e->score)) {
					conv->clauses[j + 1] = cur;
					return;
				}
				conv->clauses[j + 1] = *e;
				--j;
			}
			conv->clauses[0] = cur;
			return;
		}
	}

	{
		int16_t total = (int16_t)conv->clauseCount;
		int16_t j = (int16_t)(idx + 1);

		while (j < total) {
			struct IwnnConvClause *e = &conv->clauses[j];
			uint16_t eYomi = e->yomiLen;
			uint16_t cYomi = cur.yomiLen;

			if (curSingle == 1u)
				cYomi = 0u;
			else if ((e->fzkRetryCount & 0x7Fu) == 1u)
				eYomi = 0u;

			if (cYomi > eYomi || (cYomi == eYomi && curScore > e->score)) {
				conv->clauses[j - 1] = cur;
				return;
			}
			conv->clauses[j - 1] = *e;
			++j;
		}
		conv->clauses[total] = cur;
	}
}

static int ConvInsertClause(struct IwnnConvWork *conv)
{
	int16_t count = (int16_t)conv->clauseCount;
	struct IwnnConvClause *cand = &conv->clauses[count];
	uint16_t candYomi = cand->yomiLen;
	uint16_t candPos = 0u;
	int16_t found = -1;
	int16_t i;

	if (count > 0 && cand->wordCount == 2u && candYomi < (uint16_t)(conv->clauses[0].yomiLen / 3u))
		return 0;

	if (cand->wordCount != 0u) {
		const struct IwnnWordResult *lastW = &cand->words[cand->wordCount - 1u];
		candPos = (uint16_t)(((lastW->fzkYomiInfo & 0x7Fu) != 0u) ?
				     (lastW->fzkStemInfo >> 7) : (lastW->stem.stemInfo >> 7));
	}

	for (i = 0; i < count; ++i) {
		const struct IwnnConvClause *e = &conv->clauses[i];
		if (e->yomiLen == candYomi) {
			uint16_t ePos = 0u;
			if (e->wordCount != 0u) {
				const struct IwnnWordResult *lw = &e->words[e->wordCount - 1u];
				ePos = (uint16_t)(((lw->fzkYomiInfo & 0x7Fu) != 0u) ?
						  (lw->fzkStemInfo >> 7) : (lw->stem.stemInfo >> 7));
			}
			if (ePos == candPos) {
				found = i;
				break;
			}
		} else if (e->yomiLen < candYomi) {
			break;
		}
	}

	if (found < 0) {
		conv->clauseCount = (uint16_t)(count + 1u);
		ConvInsertSort(conv, count);
		if ((int16_t)conv->clauseCount >= 100)
			conv->clauseCount--;
		return 1;
	}

	{
		struct IwnnConvClause *dst = &conv->clauses[found];
		if (dst->score < cand->score) {
			cand->statusFlags &= ~0x80u;
			*dst = *cand;
			ConvInsertSort(conv, found);
		} else if (dst->score == cand->score) {
			const struct IwnnWordResult *dw = &dst->words[dst->wordCount - 1u];
			const struct IwnnWordResult *cw = &cand->words[cand->wordCount - 1u];
			uint16_t dLen = (uint16_t)((dw->stem.yomiInfo & 0x7Fu) + (dw->fzkYomiInfo & 0x7Fu));
			uint16_t cLen = (uint16_t)((cw->stem.yomiInfo & 0x7Fu) + (cw->fzkYomiInfo & 0x7Fu));
			if (dLen < cLen) {
				cand->statusFlags &= ~0x80u;
				*dst = *cand;
				ConvInsertSort(conv, found);
			}
		}
	}
	return 0;
}

static struct IwnnWordResult *ConvPopLastWord(struct IwnnClassState *state,
					      struct IwnnConvWork *conv,
					      struct IwnnConvClause *clause)
{
	uint8_t wc = clause->wordCount;
	struct IwnnWordResult *w;
	uint16_t yomiSpan;
	uint16_t stemHinsi = 0u;
	uint32_t rowAddr = 0u;

	if (wc == 0u)
		return NULL;

	wc = (uint8_t)(wc - 1u);
	clause->wordCount = wc;
	w = &clause->words[wc];

	if (state->hdr.morphMode == 3u)
		clause->candLen = (uint16_t)(clause->candLen - ((w->stem.yomiInfo & 0x7Fu) + (w->fzkYomiInfo & 0x7Fu)));
	else
		clause->candLen = (uint16_t)(clause->candLen - ((w->stem.stemInfo & 0x7Fu) + (w->fzkStemInfo & 0x7Fu)));

	yomiSpan = (uint16_t)((w->stem.yomiInfo & 0x7Fu) + (w->fzkYomiInfo & 0x7Fu));
	clause->yomiLen = (uint16_t)(clause->yomiLen - yomiSpan);
	clause->score -= (int16_t)w->stem.dicScoreLow - 1000;

	if (wc != 0u) {
		const struct IwnnWordResult *prevW = &clause->words[wc - 1u];
		stemHinsi = (uint16_t)(((prevW->fzkYomiInfo & 0x7Fu) != 0u) ?
				       (prevW->fzkStemInfo >> 7) : (prevW->stem.stemInfo >> 7));
	}

	IwnnRuleGetConnectRow((const uint8_t *)conv->workDicSet->rHandle[0],
			      stemHinsi, 0u, &rowAddr);
	clause->connectRow = (const uint8_t *)(uintptr_t)rowAddr;
	return w;
}

static void ResetConvClause(struct IwnnConvClause *cl)
{
	uint16_t w;

	cl->yomiLen = 0u;
	cl->candLen = 0u;
	cl->score = 0;
	cl->wordCount = 0u;
	cl->fzkRetryCount = 0u;
	cl->statusFlags = 0u;
	for (w = 0u; w < 2u; ++w)
		ResetResultKeepIdx(&cl->words[w], 1u);
}

static void PruneConvClauses(struct IwnnConvWork *conv)
{
	int16_t total = (int16_t)conv->clauseCount;
	int16_t minKeep;
	int16_t dst = 0;
	int16_t i;

	if (total <= 0)
		return;

	minKeep = (int16_t)(conv->clauses[0].wordCount + conv->clauses[0].fzkRetryCount);
	for (i = 0; i < total; ++i) {
		if ((int16_t)(conv->clauses[i].wordCount + conv->clauses[i].fzkRetryCount) >= minKeep) {
			if (dst != i)
				conv->clauses[dst] = conv->clauses[i];
			++dst;
		}
	}
	conv->clauseCount = (uint16_t)dst;
}

static int ConvExtendClauses(struct IwnnClassState *state, struct IwnnConvWork *conv,
			     uint16_t minLen)
{
	const uint8_t *ruleDic = (const uint8_t *)conv->workDicSet->rHandle[0];
	struct IwnnSearchKey key;
	struct IwnnSearchCursor cursors[IWNN_MAX_DICS];
	struct IwnnWordResult bosWord;
	uint8_t dummyStatus[4];
	int16_t added = 0;
	uint16_t cIdx = 0u;
	uint16_t bosPos = conv->hinsiBos;
	uint16_t fzkPos = conv->hinsiFzk;
	uint16_t midPos = conv->hinsiMid;
	uint16_t eosPos = conv->hinsiEos;

	(void)cursors;
	for (;;) {
		uint16_t startYomi;
		uint16_t endYomi;
		uint8_t skipRoot = 0u;

		if (conv->clauseCount == 0u) {
			struct IwnnConvClause *rootCl = &conv->clauses[0];
			struct IwnnWordResult rootW;

			ResetConvClause(rootCl);
			BuildSyntheticWordResult(&rootW, conv->yomiPtr, 0u, bosPos, fzkPos);
			rootW.stem.yomiInfo = (uint16_t)(bosPos << 7);
			rootW.stem.stemInfo = (uint16_t)(fzkPos << 7);
			rootW.stem.dicScoreLow = 1000u;
			ConvAppendWord(state, conv, rootCl, &rootW);
			if (ConvInsertClause(conv) > 0) {
				++added;
				cIdx = 1u;
			}
		}

		while (cIdx < conv->clauseCount) {
			struct IwnnConvClause *cl = &conv->clauses[cIdx];
			int canExt = (state->hdr.morphMode == 3u) ?
				     TestConnectBit(cl->connectRow, eosPos) :
				     TestConnectBit(cl->connectRow, midPos);

			if (canExt) {
				startYomi = cl->yomiLen;
				if (startYomi == conv->yomiLen) {
					if (cl->wordCount + cl->fzkRetryCount < 2u)
						cl->fzkRetryCount++;
					++cIdx;
					continue;
				}
				if (cl->statusFlags == 0u) {
					int exceed = (state->hdr.morphMode == 3u) ?
						     ((int)(minLen + cl->candLen) > conv->maxTotalLen) :
						     ((int)(minLen + cl->candLen) > (conv->maxTotalLen - conv->yomiLen + startYomi));
					if (!exceed)
						break;
					cl->statusFlags = 1u;
					state->hdr.maxClauseLen = 1u;
				}
			} else {
				cl->statusFlags = 1u;
			}
			++cIdx;
		}

		if (cIdx >= conv->clauseCount)
			break;

		startYomi = conv->clauses[cIdx].yomiLen;
		if (startYomi == 0u)
			break;

		endYomi = (uint16_t)(startYomi + StepUtf16Units(&conv->yomiPtr[startYomi]));
		IwnnResetSearchKey(&key);
		key.operation = (state->hdr.morphMode == 3u) ? 3u : 0u;
		key.mode = 0u;
		key.dicSet = &conv->frontDicSet;
		{
			uint32_t rowAddr = 0u;
			IwnnRuleGetConnectRow(ruleDic, conv->frontLimit, 0u, &rowAddr);
			key.hinsiFore = (void *)(uintptr_t)rowAddr;
			key.hinsiForeSize = conv->backLimit;
		}

		while (endYomi <= conv->yomiLen) {
			int initRes;
			uint8_t stepCount = 0u;
			int nextRes = 0;

			key.reading = &conv->yomiPtr[startYomi];
			key.readingLen = (uint16_t)(endYomi - startYomi);
			initRes = IwnnEnumInit(state, &key, 1u, dummyStatus);
			if (initRes == 0) {
				if (dummyStatus[0] == 1u)
					break;
				endYomi = (uint16_t)(endYomi + StepUtf16Units(&conv->yomiPtr[endYomi]));
				continue;
			}
			if (initRes < 0) {
				if ((initRes & 0x7F00) == 0x600)
					break;
				return initRes;
			}

			while ((nextRes = IwnnNextWordSearch(state, &key, &bosWord, 1u)) > 0) {
				struct IwnnConvClause *dstCl;
				struct IwnnWordResult tailWords[4];
				struct IwnnWordResult *curW;
				uint8_t subTotal;
				struct IwnnDicFreq freqRange = { 0u, 0u };
				uint16_t leftPos = (uint16_t)(conv->clauses[cIdx].yomiLen == 0u ? 0u : 1u);
				uint8_t s;
				int overLimit;

				if (++stepCount > 32u)
					break;

				dstCl = &conv->clauses[conv->clauseCount];
				if (startYomi != 0u)
					*dstCl = conv->clauses[cIdx];
				else
					ResetConvClause(dstCl);

				subTotal = (uint8_t)(bosWord.fzkFlags >> 4);
				if (subTotal == 0u)
					subTotal = 1u;

				curW = &bosWord;
				overLimit = (state->hdr.morphMode == 3u) ?
					    ((int)(dstCl->candLen + (curW->stem.yomiInfo & 0x7Fu) + (curW->fzkYomiInfo & 0x7Fu) + minLen) > conv->maxTotalLen) :
					    ((int)(dstCl->candLen + (curW->stem.stemInfo & 0x7Fu) + (curW->fzkStemInfo & 0x7Fu) + minLen) >
					     (int)(dstCl->yomiLen + (curW->stem.yomiInfo & 0x7Fu) + (curW->fzkYomiInfo & 0x7Fu) + conv->maxTotalLen - conv->yomiLen));

				if (overLimit) {
					state->hdr.maxClauseLen = 1u;
					continue;
				}
				(void)leftPos;
				CopyDicFreqFromSet(conv->workDicSet, bosWord.stem.dicData, &freqRange);

				for (s = 1u; s < subTotal; ++s) {
					struct IwnnWordResult subW;
					int subErr = IwnnBuildSubResult(state, curW, &subW, &freqRange);
					uint16_t nextCandLen;
					uint16_t nextYomiLen;

					if (subErr < 0)
						return subErr;

					nextCandLen = (uint16_t)(dstCl->candLen +
								 (curW->stem.stemInfo & 0x7Fu) + (curW->fzkStemInfo & 0x7Fu) +
								 (subW.stem.stemInfo & 0x7Fu) + (subW.fzkStemInfo & 0x7Fu));
					nextYomiLen = (uint16_t)(dstCl->yomiLen +
								 (curW->stem.yomiInfo & 0x7Fu) + (curW->fzkYomiInfo & 0x7Fu) +
								 (subW.stem.yomiInfo & 0x7Fu) + (subW.fzkYomiInfo & 0x7Fu));

					if (state->hdr.morphMode == 3u) {
						overLimit = ((int)(nextYomiLen + minLen) > conv->maxTotalLen);
					} else {
						overLimit = ((int)(nextCandLen + minLen) >
							     (int)(nextYomiLen + conv->maxTotalLen - conv->yomiLen));
					}
					if (overLimit) {
						bosWord.fzkFlags = (uint8_t)(s << 4);
						break;
					}

					bosWord.stem.yomiInfo = (uint16_t)((bosWord.stem.yomiInfo & 0xFF80u) |
									   (((bosWord.stem.yomiInfo & 0x7Fu) + (subW.stem.yomiInfo & 0x7Fu)) & 0x7Fu));
					bosWord.stem.stemInfo = (uint16_t)(((bosWord.stem.stemInfo & 0x7Fu) + (subW.stem.stemInfo & 0x7Fu)) & 0x7Fu |
									   (subW.stem.stemInfo & 0xFF80u));
					if ((int16_t)bosWord.stem.dicScoreLow < (int16_t)subW.stem.dicScoreLow)
						bosWord.stem.dicScoreLow = subW.stem.dicScoreLow;
					tailWords[0] = subW;
					*curW = tailWords[0];
				}

				if (ConvAppendWord(state, conv, dstCl, &bosWord) != 0 &&
				    ConvInsertClause(conv) > 0) {
					++added;
					if (startYomi != 0u) {
						++cIdx;
						if (cIdx >= conv->clauseCount)
							break;
					} else if (cIdx + 1u > conv->clauseCount) {
						--cIdx;
					}
				}
			}
			if (nextRes < 0)
				return nextRes;

			skipRoot = 1u;
			endYomi = (uint16_t)(endYomi + StepUtf16Units(&conv->yomiPtr[endYomi]));
		}

		if (startYomi == 0u)
			break;
		if (skipRoot != 0u) {
			while (cIdx < conv->clauseCount && conv->clauses[cIdx].yomiLen == startYomi)
				++cIdx;
		} else {
			++cIdx;
		}
	}

	PruneConvClauses(conv);
	return added;
}

static int ConvExtendGiji(struct IwnnClassState *state, struct IwnnConvWork *conv,
			  uint16_t minLen, uint8_t skipZero)
{
	int16_t origCount = (int16_t)conv->clauseCount;
	int16_t added = 0;
	int16_t idx = 0;
	uint16_t i;

	if (origCount <= 100)
		ResetConvClause(&conv->clauses[origCount]);

	while (idx <= origCount) {
		struct IwnnConvClause *srcCl = &conv->clauses[idx];
		uint16_t curYomi = (idx == origCount) ? 0u : srcCl->yomiLen;

		if (srcCl->statusFlags == 1u || (curYomi == 0u && skipZero != 0u)) {
			++idx;
			continue;
		}
		if (curYomi == conv->yomiLen) {
			if (srcCl->wordCount + srcCl->fzkRetryCount < 2u)
				srcCl->fzkRetryCount++;
			++idx;
			continue;
		}

		{
			uint16_t step = StepUtf16Units(&conv->yomiPtr[curYomi]);
			struct IwnnConvClause *dstCl = &conv->clauses[origCount];
			uint16_t fzkPos = conv->hinsiFzk;
			uint16_t bosPos = conv->hinsiBos;
			struct IwnnWordResult syn;

			if (curYomi != 0u) {
				uint16_t prevPos = 0u;
				uint8_t wc;

				*dstCl = *srcCl;
				wc = dstCl->wordCount;
				if (wc != 0u) {
					const struct IwnnWordResult *lw = &dstCl->words[wc - 1u];
					prevPos = (uint16_t)(((lw->fzkYomiInfo & 0x7Fu) != 0u) ?
							     (lw->fzkStemInfo >> 7) : (lw->stem.stemInfo >> 7));
				}
				if (prevPos == fzkPos) {
					struct IwnnWordResult *popped = ConvPopLastWord(state, conv, dstCl);
					uint16_t candLen;
					uint16_t span;

					if (popped == NULL)
						return IWNN_MAKE_ERR(0x1B, 0x06);

					span = (uint16_t)((state->hdr.morphMode == 3u) ?
							  ((popped->stem.yomiInfo & 0x7Fu) + (popped->fzkYomiInfo & 0x7Fu)) :
							  ((popped->stem.stemInfo & 0x7Fu) + (popped->fzkStemInfo & 0x7Fu)));
					candLen = (uint16_t)(minLen + dstCl->candLen + span + step);
					if ((int)candLen > conv->maxTotalLen) {
						state->hdr.maxClauseLen = 1u;
						++idx;
						continue;
					}
					if ((popped->fzkYomiInfo & 0x7Fu) == 0u &&
					    popped->fzkFlags == 2u && popped->stem.dicData == NULL) {
						uint16_t newLen = (uint16_t)((popped->stem.yomiInfo & 0x7Fu) + step);
						uint16_t *oldPtr = (uint16_t *)popped->stem.loc.wordPtr;
						BuildSyntheticWordResult(popped, oldPtr, newLen, bosPos, fzkPos);
						srcCl->statusFlags = 2u;
					}
					if (ConvAppendWord(state, conv, dstCl, popped) == 0) {
						++idx;
						continue;
					}
				}
				if (srcCl->statusFlags == 0u) {
					uint16_t checkBit = (state->hdr.morphMode == 3u) ?
							    conv->hinsiEos : conv->hinsiMid;
					if (TestConnectBit(srcCl->connectRow, checkBit)) {
						BuildSyntheticWordResult(&syn, &conv->yomiPtr[curYomi],
									 step, bosPos, fzkPos);
						if ((int)(minLen + dstCl->candLen + step) <= conv->maxTotalLen) {
							if (ConvAppendWord(state, conv, dstCl, &syn) != 0 &&
							    ConvInsertClause(conv) > 0) {
								++added;
								++idx;
							}
						} else {
							state->hdr.maxClauseLen = 1u;
						}
					}
				}
			} else {
				ResetConvClause(dstCl);
				BuildSyntheticWordResult(&syn, &conv->yomiPtr[curYomi], step, bosPos, fzkPos);
				if ((int)(minLen + dstCl->candLen + step) <= conv->maxTotalLen) {
					if (ConvAppendWord(state, conv, dstCl, &syn) != 0 &&
					    ConvInsertClause(conv) > 0) {
						++added;
						++idx;
					}
				} else {
					state->hdr.maxClauseLen = 1u;
				}
			}
		}
		++idx;
		origCount = (int16_t)conv->clauseCount;
	}

	{
		uint16_t kept = 0u;
		for (i = 0u; i < conv->clauseCount; ++i) {
			if (conv->clauses[i].statusFlags != 2u) {
				if (kept != i)
					conv->clauses[kept] = conv->clauses[i];
				++kept;
			}
		}
		conv->clauseCount = kept;
	}
	PruneConvClauses(conv);
	return added;
}

static int ConvExtendFzk(struct IwnnClassState *state, struct IwnnConvWork *conv, uint16_t minLen)
{
	const uint8_t *ruleDic = (const uint8_t *)conv->workDicSet->rHandle[0];
	struct IwnnSearchKey key;
	struct IwnnSearchCursor cursors[IWNN_MAX_DICS];
	struct IwnnWordResult fzkWord;
	uint8_t dummyStatus[4];
	int16_t added = 0;
	int16_t rank = 0;
	uint16_t i;

	(void)cursors;
	for (i = 0u; i < conv->clauseCount; ++i)
		conv->clauses[i].statusFlags &= ~0x80u;

	IwnnResetSearchKey(&key);
	key.operation = 0u;
	key.mode = 0u;
	key.dicSet = &conv->backDicSet;
	key.hinsiBackFlag = conv->backLimit;
	key.yomiReserve = 1u;

	for (;;) {
		int16_t total = (int16_t)conv->clauseCount;
		int16_t cIdx = 0;
		int16_t curStart = -1;

		if (total > 0) {
			int16_t k = (int16_t)(total - 1);
			int16_t y = (int16_t)conv->clauses[k].yomiLen;
			int16_t r = rank;

			if (r >= 0) {
				for (;;) {
					while (k >= 0 && (int16_t)conv->clauses[k].yomiLen == y)
						--k;
					if (k < 0)
						break;
					y = (int16_t)conv->clauses[k].yomiLen;
					--r;
					if (r < 0) {
						cIdx = (int16_t)(k + 1);
						curStart = (int16_t)conv->clauses[cIdx].yomiLen;
						break;
					}
				}
				if (k < 0 && r == 0)
					curStart = y;
			}
		} else {
			curStart = 0;
		}

		if (curStart < 0)
			break;

		{
			uint16_t startYomi = (uint16_t)curStart;
			uint16_t endYomi = (uint16_t)(startYomi + StepUtf16Units(&conv->yomiPtr[startYomi]));

			while (endYomi <= conv->yomiLen) {
				int initRes;
				key.reading = &conv->yomiPtr[startYomi];
				key.readingLen = (uint16_t)(endYomi - startYomi);
				initRes = IwnnEnumInit(state, &key, 1u, dummyStatus);
				if (initRes == 0) {
					if (dummyStatus[0] == 1u)
						break;
				} else if (initRes < 0) {
					return initRes;
				} else {
					int16_t j = cIdx;
					while (j < (int16_t)conv->clauseCount &&
					       conv->clauses[j].yomiLen == startYomi) {
						struct IwnnConvClause *srcCl = &conv->clauses[j];

						if ((srcCl->statusFlags & 0x7Fu) == 0u) {
							int over = (state->hdr.morphMode == 3u) ?
								   ((int)(minLen + srcCl->candLen) > conv->maxTotalLen) :
								   ((int)(minLen + srcCl->candLen) >
								    (int)(conv->maxTotalLen - conv->yomiLen + startYomi));
							if (over) {
								srcCl->statusFlags |= 1u;
								state->hdr.maxClauseLen = 1u;
							} else {
								struct IwnnSearchKey workKey = key;
								int nextRes;

								workKey.hinsiFore = (void *)(uintptr_t)srcCl->connectRow;
								workKey.hinsiForeSize = conv->backLimit;
								workKey.hinsiBackFlag = 0u;
								while ((nextRes = IwnnNextWordSearch(state, &workKey, &fzkWord, 1u)) > 0) {
									uint16_t fzkHinsi = (uint16_t)(fzkWord.stem.yomiInfo >> 7);
									if (TestConnectBit(srcCl->connectRow, fzkHinsi)) {
										struct IwnnConvClause *dstCl =
											&conv->clauses[conv->clauseCount];
										struct IwnnWordResult *baseW;

										*dstCl = *srcCl;
										baseW = ConvPopLastWord(state, conv, dstCl);
										if (baseW != NULL) {
											uint16_t fYomi = (uint16_t)(fzkWord.stem.yomiInfo & 0x7Fu);
											uint16_t baseY = (uint16_t)(baseW->fzkYomiInfo & 0x7Fu);
											uint16_t combinedY = (uint16_t)((baseY + (endYomi - startYomi)) & 0x7Fu);
											int32_t nextOver;

											if (baseY == 0u)
												baseW->fzkYomiInfo = (uint16_t)((fzkWord.stem.yomiInfo & 0xFF80u) | combinedY);
											else
												baseW->fzkYomiInfo = (uint16_t)((baseW->fzkYomiInfo & 0xFF80u) | combinedY);
											baseW->fzkStemInfo = (uint16_t)(combinedY | (fzkWord.stem.stemInfo & 0xFF80u));
											if ((int16_t)baseW->fzkSubScore < (int16_t)fzkWord.stem.dicScoreLow)
												baseW->fzkSubScore = fzkWord.stem.dicScoreLow;

											nextOver = (state->hdr.morphMode == 3u) ?
												   ((int)(dstCl->candLen + minLen + combinedY + (baseW->stem.yomiInfo & 0x7Fu)) > conv->maxTotalLen) :
												   ((int)(dstCl->candLen + minLen + combinedY + (baseW->stem.stemInfo & 0x7Fu)) >
												    (int)(dstCl->yomiLen + combinedY + (baseW->stem.yomiInfo & 0x7Fu) + conv->maxTotalLen - conv->yomiLen));

											if (nextOver) {
												state->hdr.maxClauseLen = 1u;
											} else if (ConvAppendWord(state, conv, dstCl, baseW) != 0) {
												dstCl->statusFlags |= 0x80u;
												if (ConvInsertClause(conv) > 0) {
													++added;
													++j;
													if (j >= (int16_t)conv->clauseCount)
														break;
												}
											}
											(void)fYomi;
										}
									}
								}
								if (nextRes < 0)
									return nextRes;
							}
						}
						++j;
					}
				}
				endYomi = (uint16_t)(endYomi + StepUtf16Units(&conv->yomiPtr[endYomi]));
			}
		}
		++rank;
	}

	{
		int16_t total = (int16_t)conv->clauseCount;
		if (total > 0) {
			uint8_t firstWords = conv->clauses[0].wordCount;
			const struct IwnnWordResult *fw = &conv->clauses[0].words[firstWords - 1u];
			int32_t maxDrop = (int32_t)(((fw->stem.yomiInfo & 0x7Fu) + (fw->fzkYomiInfo & 0x7Fu)) / 3u);
			int16_t dst = 0;

			for (i = 0u; i < (uint16_t)total; ++i) {
				struct IwnnConvClause *cl = &conv->clauses[i];
				const struct IwnnWordResult *lw = &cl->words[cl->wordCount - 1u];
				uint16_t span = (uint16_t)((lw->stem.yomiInfo & 0x7Fu) + (lw->fzkYomiInfo & 0x7Fu));

				if (cl->wordCount <= firstWords &&
				    (cl->fzkRetryCount != 0u || span != 0u) &&
				    span != 0u && (int32_t)span < maxDrop) {
					if ((cl->statusFlags & 0x80u) != 0u)
						--added;
				} else {
					if (dst != (int16_t)i)
						conv->clauses[dst] = *cl;
					++dst;
				}
			}
			conv->clauseCount = (uint16_t)dst;
			for (i = 0u; i < conv->clauseCount; ++i)
				conv->clauses[i].statusFlags &= ~0x80u;
			if (conv->clauseCount > 0u && conv->clauses[conv->clauseCount - 1u].yomiLen == 0u)
				conv->clauseCount--;
		}
	}
	(void)ruleDic;
	return added;
}

static int ConvEmitClauses(struct IwnnClassState *state, struct IwnnConvWork *conv,
			   struct IwnnConvOutput *out, struct IwnnConvClause *clause,
			   uint16_t wordCount)
{
	uint16_t emYomi = out->readingLen;
	uint16_t emOutIdx = out->resultCount;
	uint16_t merged = 0u;
	uint16_t wIdx;

	for (wIdx = 0u; wIdx < wordCount; ++wIdx) {
		struct IwnnWordResult *w = &clause->words[wIdx];
		uint16_t spanYomi = (state->hdr.morphMode == 3u) ?
				    (uint16_t)((w->stem.yomiInfo & 0x7Fu) + (w->fzkYomiInfo & 0x7Fu)) :
				    (uint16_t)((w->stem.stemInfo & 0x7Fu) + (w->fzkStemInfo & 0x7Fu));
		uint8_t subTotal = 1u;
		struct IwnnDicFreq dicFreq = { 0u, 0u };
		struct IwnnWordResult savedW;
		struct IwnnWordResult *outSlot;
		uint16_t fzkYi;
		uint16_t fzkSi;
		uint16_t fzkSc;
		int checkErr;

		if ((uint32_t)emYomi + spanYomi > conv->maxTotalLen)
			return 0;

		emYomi = (uint16_t)(emYomi + spanYomi);
		if (w->stem.dicData != NULL) {
			subTotal = (uint8_t)(w->fzkFlags >> 4);
			if (subTotal == 0u)
				subTotal = 1u;
		}
		if ((uint32_t)emOutIdx + subTotal > out->maxResults)
			return 0;

		outSlot = &out->results[emOutIdx];
		*outSlot = *w;

		if (subTotal == 1u) {
			++emOutIdx;
			if (state->hdr.morphMode != 3u || w->stem.dicData != NULL ||
			    (w->stem.yomiInfo & 0x7Fu) == 0u) {
				if (outSlot->stem.dicData == NULL && (outSlot->stem.yomiInfo & 0x7Fu) != 0u) {
					int cType = IwnnClassifyStringType((const uint16_t *)outSlot->stem.loc.wordPtr,
									   (uint16_t)(outSlot->stem.yomiInfo & 0x7Fu));
					if (cType == 11 || cType == 12)
						outSlot->stem.stemInfo = (uint16_t)((outSlot->stem.stemInfo & 0x7Fu) |
										    (conv->hinsiNum << 7));
				}
			} else {
				uint16_t remUnits = (uint16_t)(spanYomi - (w->fzkYomiInfo & 0x7Fu));
				const uint16_t *scanP = (const uint16_t *)w->stem.loc.wordPtr;
				int curType = IwnnClassifyCharType(scanP);
				int prevType = curType;
				uint16_t step = StepUtf16Units(scanP);
				const uint16_t *segStart = scanP;

				remUnits = (uint16_t)(remUnits - step);
				scanP += step;
				while (remUnits > 0u) {
					int nextType = IwnnClassifyCharType(scanP);
					if (nextType != prevType) {
						int keep = 0;
						switch (curType) {
						case 0:
							keep = (nextType <= 1);
							break;
						case 1:
							if (nextType <= 1) {
								curType = 0;
								keep = 1;
							} else if (nextType == 4 || nextType == 5 ||
								   nextType == 6 || nextType == 10) {
								curType = nextType;
								keep = 1;
							}
							break;
						case 2:
							keep = (nextType == 2 || nextType == 3);
							break;
						case 3:
							if (nextType == 2 || nextType == 3) {
								curType = 2;
								keep = 1;
							} else if (nextType == 7 || nextType == 8 || nextType == 9) {
								curType = nextType;
								keep = 1;
							}
							break;
						case 4:
							keep = (nextType == 4 || nextType == 1 || nextType == 6);
							break;
						case 5:
							keep = (nextType == 5 || nextType == 1 || nextType == 6);
							break;
						case 6:
							if (nextType == 4 || nextType == 5 || nextType == 10) {
								curType = nextType;
								keep = 1;
							}
							break;
						case 7:
							keep = (nextType == 7 || nextType == 3 || nextType == 8);
							break;
						case 8:
							if (nextType == 7 || nextType == 9) {
								curType = nextType;
								keep = 1;
							}
							break;
						default:
							break;
						}
						if (!keep) {
							struct IwnnWordResult *prevOut = &out->results[emOutIdx - 1u];
							uint16_t chunkLen = (uint16_t)(scanP - segStart);
							if ((curType == 0 && prevType != 1) ||
							    (curType == 2 && prevType != 3)) {
								prevOut->stem.stemInfo = (uint16_t)((prevOut->stem.stemInfo & 0x7Fu) |
												    (conv->hinsiNum << 7));
							}
							prevOut->stem.yomiInfo = (uint16_t)((prevOut->stem.yomiInfo & 0xFF80u) |
											    (chunkLen & 0x7Fu));
							prevOut->fzkYomiInfo = (uint16_t)(prevOut->fzkYomiInfo & 0xFF80u);
							if (emOutIdx >= 50u)
								return 0;
							out->results[emOutIdx] = *w;
							out->results[emOutIdx].stem.loc.wordPtr = (void *)(uintptr_t)scanP;
							out->results[emOutIdx].stem.yomiInfo = (uint16_t)((out->results[emOutIdx].stem.yomiInfo & 0xFF80u) |
													  (remUnits & 0x7Fu));
							++emOutIdx;
							segStart = scanP;
							curType = nextType;
						}
					}
					prevType = nextType;
					step = StepUtf16Units(scanP);
					remUnits = (uint16_t)(remUnits - step);
					scanP += step;
				}
				if ((curType == 0 && prevType != 1) ||
				    (curType == 2 && prevType != 3)) {
					struct IwnnWordResult *lastOut = &out->results[emOutIdx - 1u];
					lastOut->stem.stemInfo = (uint16_t)((lastOut->stem.stemInfo & 0x7Fu) |
									    (conv->hinsiNum << 7));
				}
			}

			if (state->hdr.morphMode == 3u && emOutIdx > 1u) {
				struct IwnnWordResult *curOut = &out->results[emOutIdx - 1u];
				struct IwnnWordResult *prevOut = &out->results[emOutIdx - 2u];
				uint16_t cLen = (uint16_t)(curOut->stem.yomiInfo & 0x7Fu);
				uint16_t pLen = (uint16_t)(prevOut->stem.yomiInfo & 0x7Fu);

				if (cLen < 3u && (prevOut->fzkYomiInfo & 0x7Fu) == 0u &&
				    IwnnClassifyStringType((const uint16_t *)curOut->stem.loc.wordPtr, cLen) == 3 &&
				    IwnnClassifyStringType((const uint16_t *)prevOut->stem.loc.wordPtr, pLen) == 3) {
					uint16_t newLen = (uint16_t)(pLen + cLen);
					uint16_t *pStr = (uint16_t *)prevOut->stem.loc.wordPtr;
					uint16_t savedFzkY = curOut->fzkYomiInfo;
					uint16_t savedFzkS = curOut->fzkStemInfo;
					uint16_t savedFzkSc = curOut->fzkSubScore;

					BuildSyntheticWordResult(prevOut, pStr, newLen, conv->hinsiBos, conv->hinsiFzk);
					prevOut->fzkYomiInfo = savedFzkY;
					prevOut->fzkStemInfo = savedFzkS;
					prevOut->fzkSubScore = savedFzkSc;
					++merged;
					--emOutIdx;
				}
			}
			continue;
		}

		fzkYi = w->fzkYomiInfo;
		fzkSi = w->fzkStemInfo;
		fzkSc = w->fzkSubScore;
		savedW = *w;

		CopyDicFreqFromSet(conv->workDicSet, w->stem.dicData, &dicFreq);
		checkErr = IwnnCheckResultMatch(state, conv->workDicSet, &savedW.stem, 0,
						&w->word);
		if (checkErr < 0)
			return 0;

		if (state->hdr.morphMode != 3u && w->stem.dicData != NULL &&
		    GetDicTypeForRes(w) == IWNN_DIC_TYPE_COMPRESSED &&
		    w->stem.dicScoreLow > (uint16_t)(dicFreq.base + (uint16_t)(8u * (dicFreq.high - dicFreq.base) / 10u))) {
			*outSlot = *w;
			++emOutIdx;
			continue;
		}

		w->stem = savedW.stem;
		w->fzkYomiInfo = 0u;
		w->fzkStemInfo = 0u;
		w->fzkSubScore = 0u;
		*outSlot = *w;
		++emOutIdx;

		{
			struct IwnnWordResult *curOut = outSlot;
			uint8_t s;
			for (s = 1u; s < subTotal; ++s) {
				struct IwnnWordResult *nextOut = &out->results[emOutIdx++];
				if (IwnnBuildSubResult(state, curOut, nextOut, &dicFreq) < 0)
					return 0;
				nextOut->stem.loc.wordPtr = (uint16_t *)curOut->stem.loc.wordPtr +
							    (curOut->stem.yomiInfo & 0x7Fu);
				curOut->fzkFlags &= 0x0Fu;
				nextOut->fzkYomiInfo = 0u;
				nextOut->fzkStemInfo = 0u;
				nextOut->fzkSubScore = 0u;
				curOut = nextOut;
			}
			curOut->fzkYomiInfo = fzkYi;
			curOut->fzkStemInfo = fzkSi;
			curOut->fzkSubScore = fzkSc;
			curOut->fzkFlags &= 0x0Fu;
		}
	}

	{
		uint16_t emitted = (uint16_t)(emOutIdx - out->resultCount + merged);
		out->readingLen = emYomi;
		out->resultCount = emOutIdx;
		return emitted;
	}
}

static int ConvBuildBestPath(struct IwnnClassState *state, struct IwnnConvWork *conv,
			     struct IwnnConvOutput *out)
{
	const uint16_t *ruleDic = (const uint16_t *)conv->workDicSet->rHandle[0];
	int ret = 0;

	PrepareLookupDicSets(&conv->frontDicSet, NULL, &conv->backDicSet, conv->workDicSet);
	conv->frontDicSet.rHandle[0] = conv->workDicSet->rHandle[0];
	conv->backDicSet.rHandle[0] = conv->workDicSet->rHandle[0];

	if (ruleDic == NULL)
		return IWNN_MAKE_ERR(0x08, 0x05);

	conv->hinsiUnknown = (uint16_t)IwnnRuleGetPos(ruleDic, 15);
	conv->hinsiEos = (uint16_t)IwnnRuleGetPos(ruleDic, 0);
	conv->hinsiMid = (uint16_t)IwnnRuleGetPos(ruleDic, 16);
	conv->hinsiBos = (uint16_t)IwnnRuleGetPos(ruleDic, 1);
	conv->hinsiFzk = (uint16_t)IwnnRuleGetPos(ruleDic, 2);
	conv->hinsiNum = (uint16_t)IwnnRuleGetPos(ruleDic, 14);
	conv->hinsiSymbol = (uint16_t)IwnnRuleGetPos(ruleDic, 3);
	if (conv->hinsiUnknown == 0u || conv->hinsiEos == 0u || conv->hinsiMid == 0u ||
	    conv->hinsiBos == 0u || conv->hinsiFzk == 0u || conv->hinsiNum == 0u ||
	    conv->hinsiSymbol == 0u) {
		return IWNN_MAKE_ERR(0x07, 0x05);
	}
	IwnnRuleGetPosLimits((const uint8_t *)ruleDic, &conv->frontLimit, &conv->backLimit);

	conv->yomiPtr = out->readingPtr;
	conv->yomiLen = (uint16_t)sce_paf_wcslen((const wchar_t *)out->readingPtr);
	out->resultCount = 0u;

	if (out->maxResults >= conv->maxClauses)
		return out->resultCount;

	for (;;) {
		int extRes = -1;
		uint8_t usedGiji = 0u;
		int modeFlag = 0;
		uint16_t iter = 0u;

		while (conv->clauses[0].wordCount < 2u) {
			if (iter > conv->yomiLen ||
			    (iter != 0u && conv->yomiLen == conv->clauses[0].yomiLen))
				break;
			if (out->readingLen > conv->maxTotalLen) {
				modeFlag = 2;
				break;
			}
			if (extRes != 0) {
				extRes = ConvExtendClauses(state, conv, out->readingLen);
				if (extRes < 0)
					return extRes;
				if (extRes == 1 && conv->clauseCount == 1u &&
				    conv->clauses[0].words[0].wordIdx == 0u &&
				    conv->clauses[0].yomiLen == 0u) {
					--iter;
				}
				if (state->hdr.maxClauseLen != 0u && state->hdr.morphMode == 3u)
					break;
				if (extRes != 0 && (conv->clauses[0].wordCount + conv->clauses[0].fzkRetryCount >= 2u)) {
					int fzkRes = ConvExtendFzk(state, conv, out->readingLen);
					if (fzkRes < 0)
						return fzkRes;
					extRes = (int16_t)(extRes + fzkRes);
					if (state->hdr.maxClauseLen != 0u && state->hdr.morphMode == 3u)
						break;
				}
			}
			if (extRes == 0 || conv->clauses[0].wordCount < 2u) {
				if (conv->modeFlag == 1u) {
					if (conv->yomiLen != conv->clauses[0].yomiLen)
						return 0;
					break;
				}
				extRes = ConvExtendGiji(state, conv, out->readingLen, usedGiji);
				if (extRes < 0)
					return extRes;
				if (state->hdr.maxClauseLen != 0u && state->hdr.morphMode == 3u)
					break;
				usedGiji = 1u;
				if (extRes == 0) {
					modeFlag = 2;
					break;
				}
				extRes = ConvExtendFzk(state, conv, out->readingLen);
				if (extRes < 0)
					return extRes;
				if (state->hdr.maxClauseLen != 0u && state->hdr.morphMode == 3u)
					break;
				if (conv->clauses[0].wordCount >= 2u) {
					modeFlag = 1;
					break;
				}
				extRes = ConvExtendClauses(state, conv, out->readingLen);
				if (extRes < 0)
					return extRes;
				if (state->hdr.maxClauseLen != 0u && state->hdr.morphMode == 3u)
					break;
			}
			++iter;
		}

		if (conv->singleFlag == 1u)
			return 0;

		if (state->hdr.maxClauseLen != 0u && state->hdr.morphMode == 3u) {
			struct IwnnConvClause *top = &conv->clauses[0];
			uint16_t topLen = (uint16_t)((top->words[0].stem.yomiInfo & 0x7Fu) +
						     (top->words[1].stem.yomiInfo & 0x7Fu));
			if (top->wordCount == 2u && (int)(out->readingLen + topLen) <= conv->maxTotalLen) {
				ConvEmitClauses(state, conv, out, top, 1u);
				return out->resultCount;
			}
			if (top->wordCount == 1u &&
			    (uint16_t)(top->words[0].stem.yomiInfo >> 7) == conv->hinsiBos &&
			    (uint16_t)(top->words[0].stem.stemInfo >> 7) == conv->hinsiFzk &&
			    topLen >= 25u) {
				ConvEmitClauses(state, conv, out, top, 1u);
				return out->resultCount;
			}
			if (out->resultCount == 0u && top->wordCount == 1u &&
			    (top->words[1].stem.yomiInfo & 0x7Fu) != 0u) {
				int16_t k;
				for (k = 0; k < (int16_t)conv->clauseCount; ++k) {
					if (TestConnectBit(conv->clauses[k].connectRow, conv->hinsiEos)) {
						ConvEmitClauses(state, conv, out, &conv->clauses[k], 1u);
						return out->resultCount;
					}
				}
				if ((top->words[0].stem.stemInfo & 0x7Fu) != 0u) {
					uint16_t rightPos = (uint16_t)(top->words[0].stem.stemInfo >> 7);
					uint32_t rowAddr = 0u;
					if (rightPos != 0u && conv->hinsiEos != 0u &&
					    conv->frontLimit >= conv->hinsiEos &&
					    conv->backLimit >= rightPos &&
					    (IwnnRuleGetConnectRow((const uint8_t *)ruleDic, rightPos, 0u, &rowAddr),
					     TestConnectBit((const uint8_t *)(uintptr_t)rowAddr, conv->hinsiEos))) {
						ResetResultKeepIdx(&top->words[1], 1u);
						ConvEmitClauses(state, conv, out, top, 1u);
						return out->resultCount;
					}
					top->words[0].stem.yomiInfo = (uint16_t)((((top->words[0].stem.yomiInfo & 0x7Fu) +
										   (top->words[1].stem.yomiInfo & 0x7Fu)) & 0x7Fu) |
										 (conv->hinsiBos << 7));
					top->words[0].stem.stemInfo = (uint16_t)((((top->words[0].stem.stemInfo & 0x7Fu) +
										   (top->words[1].stem.stemInfo & 0x7Fu)) & 0x7Fu) |
										 (conv->hinsiFzk << 7));
					ResetResultKeepIdx(&top->words[1], 1u);
					ConvEmitClauses(state, conv, out, top, 1u);
				}
			}
			return out->resultCount;
		}

		if (modeFlag == 2) {
			if (state->hdr.morphMode != 3u) {
				struct IwnnWordResult *tail = &out->results[out->resultCount];
				uint16_t len = (uint16_t)sce_paf_wcslen((const wchar_t *)out->readingPtr);
				BuildSyntheticWordResult(tail, out->readingPtr, len,
							 conv->hinsiBos, conv->hinsiFzk);
				tail->stem.stemInfo = (uint16_t)((tail->stem.stemInfo & 0x7Fu) | (conv->hinsiFzk << 7));
				out->resultCount = 1u;
				out->readingLen = len;
				return 1;
			}
			if (out->resultCount == 0u)
				ConvEmitClauses(state, conv, out, &conv->clauses[0], 1u);
			return out->resultCount;
		}

		if (modeFlag == 0 && conv->yomiLen <= conv->clauses[0].yomiLen) {
			int16_t k;
			for (k = 0; k < (int16_t)conv->clauseCount &&
			     conv->clauses[k].yomiLen == conv->yomiLen; ++k) {
				struct IwnnConvClause *cl = &conv->clauses[k];
				uint16_t checkPos = (state->hdr.morphMode == 3u) ?
						    conv->hinsiEos : conv->hinsiUnknown;
				if (TestConnectBit(cl->connectRow, checkPos)) {
					if (ConvEmitClauses(state, conv, out, cl, cl->wordCount) >= cl->wordCount)
						return out->resultCount;
				}
			}
		}

		{
			int16_t k = 0;
			int16_t totalCl = (int16_t)conv->clauseCount;

			while (k < totalCl) {
				struct IwnnConvClause *cl = &conv->clauses[k];
				uint16_t checkPos = (state->hdr.morphMode == 3u) ?
						    conv->hinsiEos : conv->hinsiMid;
				if (TestConnectBit(cl->connectRow, checkPos)) {
					if (cl->yomiLen < conv->yomiLen) {
						int overflow = (state->hdr.morphMode == 3u) ?
							       ((int)(out->readingLen + cl->candLen) > conv->maxTotalLen) :
							       ((int)(out->readingLen + cl->candLen) > (conv->maxTotalLen - conv->yomiLen + cl->yomiLen));
						if (!overflow)
							break;
						cl->statusFlags = 1u;
					} else {
						break;
					}
				}
				++k;
			}

			{
				struct IwnnConvClause *chosen = (k == totalCl) ? &conv->clauses[0] : &conv->clauses[k];
				uint8_t baseWc = chosen->wordCount;

				if (ConvEmitClauses(state, conv, out, chosen, (uint16_t)(baseWc - 1u)) < (int)(baseWc - 1u))
					return IWNN_MAKE_ERR(0x1B, 0x02);

				{
					const struct IwnnWordResult *lastW = &chosen->words[baseWc - 1u];
					uint16_t deltaYomi = (uint16_t)(chosen->yomiLen -
									((lastW->stem.yomiInfo & 0x7Fu) + (lastW->fzkYomiInfo & 0x7Fu)));
					uint16_t j = 0u;

					conv->yomiLen = (uint16_t)(conv->yomiLen - deltaYomi);
					conv->yomiPtr += deltaYomi;

					while ((int16_t)j < (int16_t)conv->clauseCount && j <= 100u) {
						struct IwnnConvClause *curCl = &conv->clauses[j];
						if (curCl->wordCount == baseWc && curCl->statusFlags != 1u) {
							const struct IwnnWordResult *lw = &curCl->words[curCl->wordCount - 1u];
							uint16_t lwYomi = (uint16_t)((lw->stem.yomiInfo & 0x7Fu) + (lw->fzkYomiInfo & 0x7Fu));
							if ((uint16_t)(curCl->yomiLen - lwYomi) == deltaYomi) {
								if (curCl->wordCount != 1u) {
									uint8_t s;
									curCl->words[0] = curCl->words[curCl->wordCount - 1u];
									curCl->score = 0;
									for (s = 1u; s < curCl->wordCount; ++s) {
										curCl->score -= (int16_t)curCl->words[s].stem.dicScoreLow - 1000;
										ResetResultKeepIdx(&curCl->words[s], 1u);
									}
									curCl->score = (int16_t)curCl->words[0].stem.dicScoreLow - 1000;
									curCl->yomiLen = (uint16_t)((curCl->words[0].stem.yomiInfo & 0x7Fu) +
												    (curCl->words[0].fzkYomiInfo & 0x7Fu));
									curCl->candLen = (state->hdr.morphMode == 3u) ?
											 curCl->yomiLen :
											 (uint16_t)((curCl->words[0].stem.stemInfo & 0x7Fu) +
												    (curCl->words[0].fzkStemInfo & 0x7Fu));
									curCl->wordCount = 1u;
									curCl->fzkRetryCount = 0u;
								}
								++j;
								continue;
							}
						}
						{
							int16_t rm;
							for (rm = (int16_t)(j + 1u); rm < (int16_t)conv->clauseCount; ++rm)
								conv->clauses[rm - 1] = conv->clauses[rm];
							conv->clauseCount--;
						}
					}
				}
			}
		}

		if (out->resultCount >= conv->maxClauses)
			return out->resultCount;
	}
	return ret;
}

int IwnnConvSegmentClauses(struct IwnnClassState *state, struct IwnnDicSet *dicSet,
			   uint16_t *reading, uint8_t maxClauses, uint8_t firstClauseLen,
			   struct IwnnWordResult *outResults, uint8_t singleOnly)
{
	struct IwnnConvWork *conv = &state->arena.conv.conv;
	struct IwnnWordResult prefixWord;
	struct IwnnAssocHeader *assoc = &state->arena.assoc.header;
	struct IwnnConvOutput out = { NULL, 0u, 0u, NULL, 0u, 0u };
	uint16_t prefixCount = 0u;
	uint16_t limitMask = firstClauseLen;
	uint16_t i;
	int ret;

	(void)assoc;
	if (state == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x31);
	if (outResults == NULL)
		return IWNN_MAKE_ERR(0x05, 0x31);
	if (reading == NULL)
		return IWNN_MAKE_ERR(0x01, 0x31);

	if (state->hdr.morphMode == 3u) {
		if (*reading == 0u)
			return 0;
		if (firstClauseLen != 0u)
			return IWNN_MAKE_ERR(0x03, 0x31);
	} else {
		uint16_t rLen = (uint16_t)sce_paf_wcslen((const wchar_t *)reading);
		if (rLen == 0u || rLen > 40u)
			return IWNN_MAKE_ERR(0x02, 0x31);
		if (rLen < firstClauseLen)
			return IWNN_MAKE_ERR(0x03, 0x31);
	}

	out.readingLen = 0u;
	if (state->hdr.morphMode != 3u && (maxClauses == 0u || maxClauses > 40u))
		return IWNN_MAKE_ERR(0x04, 0x31);

	if (maxClauses == 1u) {
		struct IwnnWordResult tmpSeed;
		int assocRes;

		BuildSyntheticWordResult(&tmpSeed, reading,
					 (uint16_t)sce_paf_wcslen((const wchar_t *)reading), 0u, 0u);
		if (dicSet == NULL)
			return IWNN_MAKE_ERR(0x00, 0x33);

		AssocInit(state, assoc);
		assoc->workDicSet = dicSet;
		assoc->readingPtr = reading;
		assoc->baseLen = (uint16_t)((tmpSeed.stem.yomiInfo & 0x7Fu) + (tmpSeed.fzkYomiInfo & 0x7Fu));
		assoc->singleResultFlag = 0u;
		assocRes = AssocNextCandidate(state, assoc, outResults);
		if (assocRes == 0) {
			const uint16_t *ruleDic = (const uint16_t *)dicSet->rHandle[0];
			uint16_t hBos = (uint16_t)IwnnRuleGetPos(ruleDic, 1);
			uint16_t hFzk = (uint16_t)IwnnRuleGetPos(ruleDic, 2);
			uint16_t rLen = (uint16_t)sce_paf_wcslen((const wchar_t *)reading);

			if (hBos == 0u || hFzk == 0u)
				return IWNN_MAKE_ERR(0x22, 0x31);
			BuildSyntheticWordResult(outResults, reading, rLen, hBos, hFzk);
			outResults->wordIdx = (uint16_t)((outResults->wordIdx & 0xFF00u) | 0x31u);
			return 1;
		}
		if (assocRes > 0) {
			outResults->wordIdx = (uint16_t)((outResults->wordIdx & 0xFF00u) | 0x31u);
			return 1;
		}
		return assocRes;
	}

	if (firstClauseLen != 0u) {
		struct IwnnConvOutput tailOut = { NULL, 0u, 0u, NULL, 0u, 0u };
		uint16_t tailReadingLen = (uint16_t)sce_paf_wcslen((const wchar_t *)reading);
		uint16_t savedChar;
		int assocErr;

		if (tailReadingLen > firstClauseLen) {
			tailOut.readingPtr = &reading[firstClauseLen];
			tailOut.readingLen = 0u;
			tailOut.results = &outResults[1];
			tailOut.maxResults = (uint16_t)(maxClauses - 1u);
			tailOut.resultCount = 0u;
			ConvInit(conv);
			conv->workDicSet = dicSet;
			conv->modeFlag = 0u;
			conv->maxClauses = (uint8_t)(maxClauses - 1u);
			conv->maxTotalLen = 40u;
			ret = ConvBuildBestPath(state, conv, &tailOut);
			if (ret < 0)
				return ret;
			if (ret == 0) {
				const uint16_t *ruleDic = (const uint16_t *)dicSet->rHandle[0];
				uint16_t hBos = (uint16_t)IwnnRuleGetPos(ruleDic, 1);
				uint16_t hFzk = (uint16_t)IwnnRuleGetPos(ruleDic, 2);
				uint16_t tLen = (uint16_t)sce_paf_wcslen((const wchar_t *)&reading[firstClauseLen]);

				if (hBos == 0u || hFzk == 0u)
					return IWNN_MAKE_ERR(0x22, 0x31);
				BuildSyntheticWordResult(&outResults[1], &reading[firstClauseLen],
							 tLen, hBos, hFzk);
			}
			prefixCount = tailOut.readingLen;
		}

		BuildSyntheticWordResult(&prefixWord, reading, (uint16_t)(firstClauseLen & 0x7Fu), 0u, 0u);
		savedChar = reading[firstClauseLen];
		reading[firstClauseLen] = 0u;

		AssocInit(state, assoc);
		assoc->workDicSet = dicSet;
		assoc->readingPtr = reading;
		assoc->baseLen = (uint16_t)((prefixWord.stem.yomiInfo & 0x7Fu) +
					    (prefixWord.fzkYomiInfo & 0x7Fu));
		assoc->singleResultFlag = 0u;
		do {
			assocErr = AssocNextCandidate(state, assoc, outResults);
			if (assocErr <= 0)
				break;
		} while (((outResults->stem.stemInfo & 0x7Fu) +
			  (outResults->fzkStemInfo & 0x7Fu) + prefixCount) > 40u);

		reading[firstClauseLen] = savedChar;
		if (assocErr < 0)
			return assocErr;
		if (assocErr == 0) {
			const uint16_t *ruleDic = (const uint16_t *)dicSet->rHandle[0];
			uint16_t hBos = (uint16_t)IwnnRuleGetPos(ruleDic, 1);
			uint16_t hFzk = (uint16_t)IwnnRuleGetPos(ruleDic, 2);

			if (hBos == 0u || hFzk == 0u)
				return IWNN_MAKE_ERR(0x22, 0x31);
			BuildSyntheticWordResult(outResults, reading, firstClauseLen, hBos, hFzk);
			if (reading[firstClauseLen] == 0u) {
				ret = 1;
			} else if (tailOut.readingPtr != NULL && (firstClauseLen + prefixCount) <= 40u) {
				ret = (int16_t)(tailOut.resultCount + 1);
			} else {
				uint16_t tLen = (uint16_t)sce_paf_wcslen((const wchar_t *)&reading[firstClauseLen]);
				BuildSyntheticWordResult(&outResults[1], &reading[firstClauseLen],
							 tLen, hBos, hFzk);
				ret = 2;
			}
		} else {
			ret = (tailOut.readingPtr != NULL) ? (int16_t)(tailOut.resultCount + 1) : 1;
		}

		for (i = 0u; (int)i < ret && i < maxClauses; ++i)
			outResults[i].wordIdx = (uint16_t)((outResults[i].wordIdx & 0xFF00u) | 0x11u);
		(void)limitMask;
		return ret;
	}

	out.readingPtr = reading;
	out.results = outResults;
	out.maxResults = maxClauses;
	ConvInit(conv);
	conv->workDicSet = dicSet;
	conv->singleFlag = (singleOnly != 0u) ? 1u : 0u;
	conv->maxClauses = maxClauses;
	conv->maxTotalLen = (state->hdr.morphMode == 3u) ? 50u : 40u;

	ret = ConvBuildBestPath(state, conv, &out);
	if (ret < 0)
		return ret;
	if (ret == 0) {
		const uint16_t *ruleDic = (const uint16_t *)dicSet->rHandle[0];
		uint16_t hBos;
		uint16_t hFzk;
		uint16_t rLen;

		if (singleOnly == 1u)
			return 0;
		hBos = (uint16_t)IwnnRuleGetPos(ruleDic, 1);
		hFzk = (uint16_t)IwnnRuleGetPos(ruleDic, 2);
		if (hBos == 0u || hFzk == 0u)
			return IWNN_MAKE_ERR(0x22, 0x31);
		rLen = (state->hdr.morphMode == 3u) ?
		       (uint16_t)IwnnStrNLen(reading, 50u) :
		       (uint16_t)sce_paf_wcslen((const wchar_t *)reading);
		BuildSyntheticWordResult(outResults, reading, rLen, hBos, hFzk);
		ret = 1;
	}

	for (i = 0u; (int)i < ret && i < maxClauses; ++i) {
		uint16_t baseFlags = (uint16_t)(outResults[i].wordIdx & 0xFF00u);
		outResults[i].wordIdx = (state->hdr.morphMode == 3u) ?
					(uint16_t)(baseFlags | 0x63u) :
					(uint16_t)(baseFlags | 0x11u);
	}
	return (int16_t)i;
}

int IwnnConvSplitPhrase(struct IwnnClassState *state, struct IwnnDicSet *dicSet,
			uint16_t *reading, struct IwnnWordResult *outResults, uint16_t maxResults)
{
	struct IwnnConvWork *conv = &state->arena.conv.conv;
	struct IwnnConvOutput out = { NULL, 0u, 0u, NULL, 0u, 0u };
	uint16_t i;
	int ret;

	if (state == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x34);
	if (dicSet == NULL)
		return IWNN_MAKE_ERR(0x00, 0x34);
	if (reading == NULL)
		return IWNN_MAKE_ERR(0x01, 0x34);
	if ((uint32_t)sce_paf_wcslen((const wchar_t *)reading) > 40u)
		return IWNN_MAKE_ERR(0x06, 0x34);
	if (outResults == NULL)
		return IWNN_MAKE_ERR(0x05, 0x34);

	out.readingPtr = reading;
	out.readingLen = 0u;
	out.results = outResults;
	out.maxResults = maxResults;
	ConvInit(conv);
	conv->workDicSet = dicSet;
	conv->modeFlag = 1u;
	conv->maxClauses = 2u;
	conv->maxTotalLen = 40u;

	ret = ConvBuildBestPath(state, conv, &out);
	if (ret < 0)
		return ret;

	for (i = 0u; i < conv->clauseCount && i < maxResults; ++i)
		outResults[i] = conv->clauses[i].words[0];
	return (int16_t)i;
}

int IwnnResetMorphMode(struct IwnnClassState *state)
{
	state->hdr.morphMode = 0u;
	return 0;
}

int IwnnConvGetYomi(const struct IwnnWordResult *res, uint16_t *dst, uint16_t maxBytes)
{
	uint32_t totalLen = (res->stem.yomiInfo & 0x7Fu) + (res->fzkYomiInfo & 0x7Fu);

	if ((res->wordIdx & 0xFu) == 3u) {
		if (totalLen > 50u)
			return IWNN_MAKE_ERR(0x06, 0x35);
	} else {
		if (totalLen > 40u)
			return IWNN_MAKE_ERR(0x06, 0x35);
	}
	if (totalLen == 0u)
		return IWNN_MAKE_ERR(0x1B, 0x35);
	if (maxBytes < 2u * (totalLen + 1u))
		return IWNN_MAKE_ERR(0x14, 0x35);

	sce_paf_wcsncpy((wchar_t *)dst, (const wchar_t *)res->stem.loc.wordPtr, totalLen);
	dst[totalLen] = 0u;
	return (int16_t)totalLen;
}

int IwnnConvGetCand(struct IwnnClassState *state, struct IwnnWordResult *res,
		    void *dst, uint16_t maxBytes)
{
	uint16_t stemLen = (uint16_t)(res->stem.stemInfo & 0x7Fu);
	uint16_t fzkStemLen = (uint16_t)(res->fzkStemInfo & 0x7Fu);
	uint32_t totalLen = stemLen + fzkStemLen;
	uint16_t *dstBuf = (uint16_t *)dst;
	int16_t written = 0;

	if (totalLen > 40u)
		return IWNN_MAKE_ERR(0x0C, 0x36);
	if (totalLen == 0u)
		return IWNN_MAKE_ERR(0x1B, 0x36);
	if (maxBytes < 2u * (totalLen + 1u))
		return IWNN_MAKE_ERR(0x14, 0x36);

	if (stemLen != 0u) {
		if (res->fzkFlags != 0u) {
			if (res->fzkFlags == 2u) {
				sce_paf_wcsncpy((wchar_t *)dstBuf,
						(const wchar_t *)res->stem.loc.wordPtr, stemLen);
				dstBuf[stemLen] = 0u;
				written = (int16_t)stemLen;
			} else {
				IwnnCustomCandFn fn = (IwnnCustomCandFn)(void *)res->stem.dicData;
				struct IwnnCandDicParam param;

				IwnnResetWordStem((struct IwnnWordStem *)(void *)&param);
				param.resultOrWord = dstBuf;
				param.maxBytes = maxBytes;
				written = (int16_t)fn(state, 5, &param);
				if (written < 0)
					return IWNN_MAKE_ERR(written, 0x90);
			}
		} else {
			struct IwnnWordResult cur = *res;
			struct IwnnWordResult next;
			uint8_t subTotal = (uint8_t)(res->fzkFlags == 0u ? 1u : 1u);
			uint16_t totalCopied = 0u;
			int err;

			err = IwnnGetWordCandidateInternal(state, res, dstBuf, maxBytes);
			if (err < 0)
				return err;

			totalCopied = (uint16_t)sce_paf_wcslen((const wchar_t *)dstBuf);
			subTotal = (uint8_t)(res->stem.depth >> 4);
			if (subTotal > 1u) {
				uint8_t rem = (uint8_t)(subTotal - 1u);
				while (rem > 0u) {
					err = IwnnBuildSubResult(state, &cur, &next, &totalLen);
					if (err < 0)
						return err;
					err = IwnnGetWordCandidateInternal(state, &next,
									   dstBuf + totalCopied,
									   (uint16_t)(maxBytes - 2u * totalCopied));
					if (err < 0)
						return err;
					totalCopied = (uint16_t)(totalCopied + (uint16_t)err);
					cur = next;
					--rem;
				}
			}
			written = (int16_t)stemLen;
		}
	}

	if (fzkStemLen != 0u) {
		sce_paf_wcsncpy((wchar_t *)(dstBuf + written),
				(const wchar_t *)((const uint16_t *)res->stem.loc.wordPtr +
						  (res->stem.yomiInfo & 0x7Fu)),
				fzkStemLen);
	}
	dstBuf[written + fzkStemLen] = 0u;
	return (int16_t)totalLen;
}

int IwnnDedupCandidate(struct IwnnClassState *state, struct IwnnWordResult *res,
		       uint16_t fullLen, uint16_t *outId)
{
	int16_t count = (int16_t)state->dedup.textCount;
	uint16_t *slot;
	int16_t idx;

	if (count >= IWNN_MAX_CAND_DEDUP)
		return IWNN_MAKE_ERR(0x14, 0x60);

	slot = state->dedup.pool.texts[count];
	if (ImeIwnnGetCandidateString((struct IwnnClassWork *)(void *)state, res,
				      slot, 82) < 0) {
		return IWNN_MAKE_ERR(0x1B, 0x60);
	}

	for (idx = 0; idx < count; ++idx) {
		const uint16_t *existing = state->dedup.pool.texts[idx];
		if (existing[0] == slot[0] && IwnnStrCmp(existing, slot) == 0) {
			*outId = (uint16_t)idx;
			return 1;
		}
	}

	*outId = state->dedup.textCount++;
	res->wordIdx &= 0xF0FFu;
	if (fullLen != 0u &&
	    fullLen == (uint16_t)((res->stem.yomiInfo & 0x7Fu) + (res->fzkYomiInfo & 0x7Fu)) &&
	    res->fzkFlags != 0u) {
		res->wordIdx |= 0x0800u;
	}
	return 0;
}

int IwnnClearDedupCache(struct IwnnClassState *state)
{
	state->dedup.textCount = 0u;
	state->dedup.pool.half.subCount = 0u;
	return 0;
}
