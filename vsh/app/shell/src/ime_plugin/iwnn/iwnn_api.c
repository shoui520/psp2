#include "iwnn_internal.h"

const struct IwnnScoreTable g_iwnnDefaultScoreTable = {
	{ 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000,
	  1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000 },
	{ -1000, -1000, -1000, -1000, -1000, -1000, -1000, -1000,
	  -1000, -1000, -1000, -1000, -1000, -1000, -1000, -1000 },
	{ 0 },
	{ 0 },
	{
		{ 0 },
		{ 0 },
		{ 0 },
		{ 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
		{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 }
	},
	{ 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000,
	  1000, 1000, 1000, 1000 },
	{ 0 }
};

static uint16_t ReadBe16Char(const uint16_t *p)
{
	return IwnnReadBe16(p);
}

static uint16_t StepUtf16BeUnits(const uint16_t *p)
{
	const uint8_t *b = (const uint8_t *)p;

	if (b[0] >= 0xD8u && b[0] <= 0xDBu && p[1] != 0)
		return 2u;
	return 1u;
}

static uint32_t GetResultDicType(const struct IwnnWordResult *res)
{
	return IwnnGetDicType(&res->stem);
}

static void ClearLearnAssocCursors(struct IwnnClassState *state)
{
	uint16_t i;

	state->arena.conv.learn.ringCount = 0;
	state->arena.conv.learn.ringHead = 4;
	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		state->arena.conv.learn.activeSlots[i].stemHash = 0;
		state->arena.conv.learn.activeSlots[i].yomiHash = 0;
	}
	state->assocHistoryCount = 0;
}

static inline void ResetUnconfirmedLearnEntries(struct IwnnClassState *state)
{
	uint16_t i;

	if ((state->searchOpt.opt.mode & 4u) != 0)
		return;

	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		struct IwnnDicInfo *info = &state->dicSet.dic[i];
		const uint32_t *hdr = (const uint32_t *)info->handle;
		struct IwnnSearchCache *cache = (struct IwnnSearchCache *)info->addDicHeader;
		uint32_t dicType;

		if (hdr == NULL || cache == NULL)
			continue;
		if (info->type == IWNN_DIC_MEM_ROM || info->type == IWNN_DIC_MEM_RAM)
			continue;
		dicType = (info->type == IWNN_DIC_MEM_EXTFILE) ? hdr[0] : IwnnSwap32(hdr[2]);
		if (dicType == IWNN_DIC_TYPE_COMPRESSED && cache->rangeIdx[0] == 0xFFFFu)
			cache->rangeIdx[0] = 0;
	}
}

static __attribute__((noinline)) int FetchSubInfoInternal(struct IwnnClassState *state,
							  struct IwnnWordResult *res,
							  uint8_t idx, uint16_t *dst,
							  int maxBytes)
{
	uint16_t count = 1u;
	int totalLen = 0;
	int remBytes = maxBytes;
	int16_t i;
	uint8_t targetIdx = (idx == 0xFFu) ? 0u : idx;
	struct IwnnWordResult *arr = res;
	uint32_t dicType;

	if (state == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x9A);
	if (res == NULL)
		return IWNN_MAKE_ERR(0x05, 0x9A);
	if ((int8_t)idx >= 2)
		return IWNN_MAKE_ERR(0x37, 0x9A);
	if (dst == NULL || maxBytes == 0)
		return IWNN_MAKE_ERR(0x14, 0x9A);

	if (res->stem.dicData == NULL) {
		dst[0] = 0;
		return 0;
	}

	dicType = GetResultDicType(res);
	if (res->stem.addInfo[targetIdx] == NULL &&
	    dicType != IWNN_DIC_TYPE_COMPRESSED &&
	    dicType != IWNN_DIC_TYPE_COMPRESSED_LEARN &&
	    dicType != 0x000E0000u &&
	    dicType != 0x000E0001u) {
		dst[0] = 0;
		return 0;
	}

	if ((res->wordIdx & 0xFu) == 2u) {
		uint32_t poolTag = res->wordIdx & 0xF0u;

		if (poolTag == 0x10u) {
			count = state->clauseResultCount;
			arr = state->clauseResults;
		} else if (poolTag == 0x20u) {
			count = state->phraseResultCount;
			arr = state->phraseResults;
		}
	}

	for (i = 0; i < (int16_t)count; ++i) {
		struct IwnnWordResult *cur = &arr[i];

		if (cur->stem.dicData == NULL) {
			dst[0] = 0;
			continue;
		}
		dicType = GetResultDicType(cur);
		if (cur->stem.addInfo[targetIdx] != NULL ||
		    dicType == IWNN_DIC_TYPE_COMPRESSED ||
		    dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN ||
		    dicType == 0x000E0000u ||
		    dicType == 0x000E0001u) {
			int len = IwnnGetWordSubInfo(state, cur, (int8_t)idx, dst, remBytes);
			if (len < 0)
				return len;
			remBytes -= 2 * len;
			totalLen += len;
			dst += len;
		} else {
			dst[0] = 0;
		}
	}
	return totalLen;
}

static int FillLearnParam(struct IwnnClassState *state, struct IwnnLearnAddParam *param,
			  struct IwnnWordResult *res)
{
	const uint16_t *ruleDic = (const uint16_t *)state->dicSet.rHandle[0];
	uint16_t mapPos;
	int err;

	err = FetchSubInfoInternal(state, res, 0xFFu, param->aux, sizeof(param->aux) - 2u);
	if (err < 0)
		return (int16_t)err;
	param->auxLen = (uint8_t)err;

	err = ImeIwnnGetStroke((struct IwnnClassWork *)(void *)state, res,
			       param->yomi, sizeof(param->yomi));
	if (err < 0)
		return err;
	param->yomiLen = (uint8_t)err;

	err = ImeIwnnGetCandidateString((struct IwnnClassWork *)(void *)state, res,
					param->cand, sizeof(param->cand));
	if (err < 0)
		return err;
	param->candLen = (uint8_t)err;

	param->subInfo = res->stem.wordId;
	param->yomiHinsi = (uint16_t)(res->stem.yomiInfo >> 7);
	param->stemHinsi = (uint16_t)(res->stem.stemInfo >> 7);
	param->stemLen = (uint8_t)(res->fzkYomiInfo & 0x7Fu);
	if (param->stemLen == 0)
		param->stemHinsi = (uint16_t)(res->stem.stemInfo >> 7);
	else
		param->candHinsi = (uint16_t)(res->fzkStemInfo >> 7);
	if (param->stemLen == 0)
		param->candHinsi = (uint16_t)(res->stem.stemInfo >> 7);

	mapPos = (uint16_t)IwnnRuleGetPos(ruleDic, 4);
	if (mapPos != 0 && param->yomiHinsi == mapPos) {
		uint16_t repl = (uint16_t)IwnnRuleGetPos(ruleDic, 10);
		if (repl != 0)
			param->yomiHinsi = repl;
	}

	mapPos = (uint16_t)IwnnRuleGetPos(ruleDic, 5);
	if (mapPos != 0 && param->candHinsi == mapPos) {
		uint16_t repl = (uint16_t)IwnnRuleGetPos(ruleDic, 11);
		if (repl != 0)
			param->candHinsi = repl;
	}

	if (mapPos != 0 && param->stemHinsi == mapPos) {
		uint16_t repl = (uint16_t)IwnnRuleGetPos(ruleDic, 11);
		if (repl != 0)
			param->stemHinsi = repl;
	}

	if ((res->stem.depth & 0xF0u) == 0x10u && res->fzkFlags == 0 && res->stem.dicData != NULL) {
		if (GetResultDicType(res) == IWNN_DIC_TYPE_COMPRESSED) {
			uint8_t extraLen = 0;
			if (IwnnLearnDicGetScoreTime(state, &res->stem, &param->stemHinsi, &extraLen) != 0)
				param->stemLen = (uint8_t)(param->stemLen + extraLen);
		}
	}

	return 0;
}

static void UpdateAttrWeightsOnLearn(struct IwnnClassState *state, uint32_t subInfoBits)
{
	const struct IwnnScoreTable *tbl = state->scoreTable;
	uint8_t byteIdx;
	uint16_t attrIdx;

	for (attrIdx = 0; attrIdx < 16u; ++attrIdx) {
		int16_t penalty = tbl->penalty[attrIdx];
		if (penalty != 0 && state->attrWeights[attrIdx] < 0) {
			int32_t adj = (int32_t)state->attrWeights[attrIdx] + penalty;
			if (adj > 0)
				adj = 0;
			state->attrWeights[attrIdx] = (int16_t)adj;
		}
	}

	for (byteIdx = 0; byteIdx < 4u; ++byteIdx) {
		uint8_t bits = (uint8_t)(subInfoBits >> (8u * byteIdx));
		uint8_t bitPos;
		uint16_t mask = 0x80u;
		uint16_t baseAttr = (uint16_t)(8u * (byteIdx & 0x1Fu));

		if (bits == 0)
			continue;
		for (bitPos = 0; bitPos < 8u; ++bitPos) {
			uint16_t row = (uint16_t)(baseAttr + bitPos);
			if (row >= 16u)
				break;
			if ((bits & mask) != 0) {
				for (attrIdx = 0; attrIdx < 16u; ++attrIdx) {
					int32_t sum = (int32_t)state->attrWeights[attrIdx] +
						      tbl->stemConnect[row][attrIdx];
					if (sum > tbl->baseMax[attrIdx])
						sum = tbl->baseMax[attrIdx];
					else if (sum < tbl->baseMin[attrIdx])
						sum = tbl->baseMin[attrIdx];
					state->attrWeights[attrIdx] = (int16_t)sum;
				}
			}
			mask >>= 1;
		}
	}
}

static int AdvanceSearchPhase(struct IwnnClassState *state)
{
	uint16_t searchType;

	if (state == NULL)
		return IWNN_MAKE_ERR(0x09, 0x84);

	searchType = state->searchOpt.searchType;
	if (searchType == 7u)
		return 1;

	if (searchType == 0u) {
		if (state->search.key.operation != 2u || state->learnCandCount != 0u) {
			if ((state->searchOpt.opt.mode & 0x100u) != 0u)
				state->searchOpt.searchType = 3u;
			else
				state->searchOpt.searchType = 2u;
		} else {
			state->searchOpt.searchType = 1u;
		}
		return 1;
	}

	if (searchType >= (uint16_t)state->searchOpt.opt.minLen &&
	    searchType <= (uint16_t)state->searchOpt.opt.maxLen2) {
		if (searchType <= 3u && searchType != 1u &&
		    (state->searchOpt.opt.mode & 1u) == 0u &&
		    state->learnCandCount != 0u &&
		    state->searchOpt.opt.maxLen >= state->searchOpt.readingLen) {
			state->searchOpt.searchType = 4u;
			return 1;
		}
		if (searchType <= 4u && searchType != 1u &&
		    (state->searchOpt.opt.mode & 2u) == 0u &&
		    state->learnCandCount != 0u) {
			state->searchOpt.searchType = 5u;
			return 1;
		}
		if (searchType <= 5u && searchType != 1u &&
		    (state->searchOpt.opt.mode & 0x20u) == 0u &&
		    state->learnCandCount != 0u) {
			state->searchOpt.searchType = 6u;
			return 1;
		}
	}

	state->searchOpt.searchType = 7u;
	return 1;
}

static int StepSearchCandidate(struct IwnnClassState *state, struct IwnnWordResult *outRes)
{
	uint8_t statusByte[4];
	int ret = 0;

	switch (state->searchOpt.searchType) {
	case 1u:
		if (state->learnRingCursor < 0)
			break;
		for (;;) {
			struct IwnnLearnEntry *hist;
			int16_t nextCursor;

			state->curCandFlags = 0;
			if (state->searchOpt.readingLen != 0) {
				int next = IwnnNextWordSearch(state, &state->search.key, outRes, 1u);
				ret = next;
				if (ret < 0)
					break;
				if (next > 0) {
					state->searchOpt.readingLen++;
					outRes->wordIdx = (uint16_t)((outRes->wordIdx & 0xFF00u) | 0x42u);
					if (state->curCandFlags == 1u)
						outRes->wordIdx |= 0x80u;
					return ret;
				}
			} else {
				uint32_t expHandle = (uint32_t)(uintptr_t)state->search.dicSet.rHandle[1];
				(void)expHandle;
				IwnnRuleGetConnectRow((const uint8_t *)state->search.dicSet.rHandle[1],
						      state->searchOpt.prevCount, 0,
						      (uint32_t *)&state->search.key.gijiHinsi);
				IwnnRuleGetPosLimits((const uint8_t *)state->search.dicSet.rHandle[1],
						     (uint16_t *)&state->search.key.hinsiBack,
						     &state->search.key.extLen);
				state->search.key.hinsiBackFlag = state->searchOpt.prevCount;
				IwnnBuildSearchEnv(state, &state->search.dicSet, &state->dicSet,
						   1u, state->search.key.readingCharLen,
						   &state->searchOpt.opt);
				state->search.key.dicSet = &state->search.dicSet;
				ret = IwnnEnumInit(state, &state->search.key, 1u, statusByte);
				if (ret < 0)
					break;
				if (ret > 0) {
					int next = IwnnNextWordSearch(state, &state->search.key, outRes, 1u);
					ret = next;
					if (ret < 0)
						break;
					if (next > 0) {
						state->searchOpt.readingLen++;
						outRes->wordIdx = (uint16_t)((outRes->wordIdx & 0xFF00u) | 0x42u);
						if (state->curCandFlags == 1u)
							outRes->wordIdx |= 0x80u;
						return ret;
					}
				}
			}

			if (state->learnRingCursor == 0)
				state->learnRingCursor = -1;
			nextCursor = state->learnRingCursor;
			state->searchOpt.readingLen = 0;
			hist = NULL;
			while (nextCursor > 0) {
				hist = IwnnLearnGetHistory(state, nextCursor);
				nextCursor = (int16_t)(state->learnRingCursor - 1);
				state->learnRingCursor = nextCursor;
				if (hist != NULL)
					break;
			}
			if (hist != NULL) {
				state->searchOpt.prevCount = hist->posAttr;
				state->search.key.reading = hist->yomi;
				state->search.key.readingLen = hist->yomiLen;
				state->search.key.kanji = hist->stem;
			}
			if (nextCursor < 0)
				break;
		}
		if (ret == 0) {
			state->searchOpt.readingLen = 0xFFFFu;
			AdvanceSearchPhase(state);
		}
		return ret;

	case 2u:
	case 3u: {
		state->curCandFlags = 0;
		if (state->searchOpt.readingLen == 0) {
			uint16_t yomiLimit = state->search.key.readingCharLen;
			int initRes;

			IwnnRuleGetConnectRow((const uint8_t *)state->search.dicSet.rHandle[1],
					      state->searchOpt.prevCount, 0,
					      (uint32_t *)&state->search.key.gijiHinsi);
			IwnnRuleGetPosLimits((const uint8_t *)state->search.dicSet.rHandle[1],
					     (uint16_t *)&state->search.key.hinsiBack,
					     &state->search.key.extLen);
			state->search.key.hinsiBackFlag = state->searchOpt.prevCount;
			if (yomiLimit <= (uint16_t)state->searchOpt.opt.minLen)
				yomiLimit = state->searchOpt.opt.minLen;
			IwnnBuildSearchEnv(state, &state->search.dicSet, &state->dicSet,
					   state->searchOpt.searchType, yomiLimit,
					   &state->searchOpt.opt);
			state->search.key.dicSet = &state->search.dicSet;
			initRes = IwnnEnumInit(state, &state->search.key, 1u, statusByte);
			IwnnStrCpy(state->dicSet.keywordBuf,
				   state->search.key.dicSet->keywordBuf);
			if (initRes <= 0) {
				if (initRes == 0) {
					state->searchOpt.readingLen = 0xFFFFu;
					AdvanceSearchPhase(state);
				}
				return initRes;
			}
		}
		ret = IwnnNextWordSearch(state, &state->search.key, outRes, 1u);
		if (ret > 0) {
			state->searchOpt.readingLen++;
			outRes->wordIdx = (uint16_t)((outRes->wordIdx & 0xFF00u) | 2u);
			if (state->curCandFlags == 1u)
				outRes->wordIdx |= 0x80u;
		} else if (ret == 0) {
			state->searchOpt.readingLen = 0xFFFFu;
			AdvanceSearchPhase(state);
		}
		return ret;
	}

	case 4u:
		if (state->searchOpt.readingLen == 0) {
			uint16_t *reading = (uint16_t *)state->searchOpt.statusWord;
			IwnnBuildSearchEnv(state, &state->search.dicSet, &state->dicSet,
					   4u, state->search.key.readingCharLen,
					   &state->searchOpt.opt);
			ret = IwnnConvSegmentClauses(state, &state->search.dicSet, reading,
						     40u, 0u, state->clauseResults, 0u);
			if (ret > 0) {
				int16_t i;

				state->searchOpt.readingLen++;
				for (i = 0; i < (int16_t)ret; ++i)
					state->clauseResults[i].wordIdx =
						(uint16_t)((state->clauseResults[i].wordIdx & 0xFF00u) | 0x12u);
				*outRes = state->clauseResults[0];
				state->clauseResultCount = (uint16_t)ret;
				return ret;
			}
		}
		if (ret == 0) {
			state->searchOpt.readingLen = 0xFFFFu;
			AdvanceSearchPhase(state);
		}
		return ret;

	case 5u:
		if (state->searchOpt.readingLen == 0) {
			uint16_t *reading = (uint16_t *)state->searchOpt.statusWord;
			int splitCount;

			IwnnBuildSearchEnv(state, &state->search.dicSet, &state->dicSet,
					   5u, state->search.key.readingCharLen,
					   &state->searchOpt.opt);
			splitCount = IwnnConvSplitPhrase(state, &state->search.dicSet, reading,
							 state->phraseResults, 1u);
			if (splitCount > 0) {
				int candRes;
				uint16_t totalLen = (uint16_t)sce_paf_wcslen((const wchar_t *)reading);
				uint16_t prefixLen = (uint16_t)((state->phraseResults[0].stem.yomiInfo & 0x7Fu) +
								(state->phraseResults[0].fzkYomiInfo & 0x7Fu));

				if (totalLen >= prefixLen) {
					state->searchOpt.readingLen++;
					state->phraseResults[0].wordIdx =
						(uint16_t)((state->phraseResults[0].wordIdx & 0xFF00u) | 0x22u);
					*outRes = state->phraseResults[0];
					if (totalLen != prefixLen) {
						uint16_t tailYomiLen = (uint16_t)(totalLen - prefixLen);
						uint16_t stemUsed = (uint16_t)((state->phraseResults[0].stem.stemInfo & 0x7Fu) +
									       (state->phraseResults[0].fzkStemInfo & 0x7Fu));
						if ((int)(stemUsed + tailYomiLen) <= 40) {
							const uint16_t *ruleDic = (const uint16_t *)state->dicSet.rHandle[0];
							struct IwnnWordResult *tailRes = &state->phraseResults[1];
							uint16_t hinsiBos = (uint16_t)IwnnRuleGetPos(ruleDic, 1);
							uint16_t hinsiFzk = (uint16_t)IwnnRuleGetPos(ruleDic, 2);

							IwnnResetWordResult(&tailRes->word);
							tailRes->wordIdx = 2049u;
							tailRes->stem.loc.wordPtr = reading + prefixLen;
							tailRes->stem.yomiInfo = (uint16_t)((tailYomiLen & 0x7Fu) | (hinsiBos << 7));
							tailRes->stem.stemInfo = (uint16_t)((tailYomiLen & 0x7Fu) | (hinsiFzk << 7));
							tailRes->stem.dicScoreLow = (uint16_t)(int16_t)(-1000 * (int16_t)tailYomiLen);
							tailRes->fzkFlags = 2u;
							state->phraseResultCount = 2u;
							candRes = 2;
						} else {
							candRes = 0;
						}
					} else {
						uint16_t mode = state->searchOpt.opt.mode;
						if ((mode & 1u) != 0 && (mode & 0x20u) != 0) {
							state->phraseResultCount = 1u;
							candRes = 1;
						} else {
							candRes = 0;
						}
					}
					if (candRes != 0)
						return candRes;
				} else {
					candRes = 0;
				}
			} else {
				ret = splitCount;
				if (ret != 0)
					return ret;
			}
		}
		state->searchOpt.readingLen = 0xFFFFu;
		AdvanceSearchPhase(state);
		return 0;

	case 6u:
		if (state->searchOpt.readingLen != 0) {
			ret = IwnnAssocSearch(state, &state->search.dicSet, NULL, outRes);
		} else {
			struct IwnnWordResult seedRes;
			uint16_t *reading = (uint16_t *)state->searchOpt.statusWord;

			IwnnBuildSearchEnv(state, &state->search.dicSet, &state->dicSet,
					   6u, state->search.key.readingCharLen,
					   &state->searchOpt.opt);
			IwnnResetWordResult(&seedRes.word);
			seedRes.wordIdx = 0;
			seedRes.stem.loc.wordPtr = reading;
			seedRes.stem.yomiInfo = (uint16_t)(sce_paf_wcslen((const wchar_t *)reading) & 0x7Fu);
			seedRes.fzkFlags = 0;
			ret = IwnnAssocSearch(state, &state->search.dicSet, &seedRes, outRes);
		}
		if (ret > 0) {
			state->searchOpt.readingLen++;
			outRes->wordIdx = (uint16_t)((outRes->wordIdx & 0xFF00u) | 0x32u);
			return 1;
		}
		if (ret == 0) {
			state->searchOpt.readingLen = 0xFFFFu;
			AdvanceSearchPhase(state);
		}
		return ret;

	case 7u:
		state->searchOpt.readingLen = 0;
		AdvanceSearchPhase(state);
		return 0;

	default:
		return IWNN_MAKE_ERR(0x09, 0x51);
	}
	return ret;
}

int ImeIwnnGetCandidateString(struct IwnnClassWork *work, struct IwnnWordResult *result,
			      uint16_t *outBuf, int maxBytes)
{
	struct IwnnClassState *state = IwnnGetState(work);
	uint16_t limit = (uint16_t)maxBytes;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x42);
	if (result == NULL)
		return IWNN_MAKE_ERR(0x05, 0x42);
	if (outBuf == NULL || limit == 0)
		return IWNN_MAKE_ERR(0x14, 0x42);

	switch (result->wordIdx & 0xFu) {
	case 0u:
		return IwnnGetWordCandidateInternal(state, result, outBuf, limit);
	case 1u:
	case 4u:
		return IwnnConvGetCand(state, result, outBuf, limit);
	case 2u:
		return IwnnGetCandFromYomi(state, result, outBuf, limit);
	case 3u:
		return IwnnConvGetYomi(result, outBuf, limit);
	default:
		return IWNN_MAKE_ERR(0x1B, 0x42);
	}
}

int ImeIwnnGetStroke(struct IwnnClassWork *work, struct IwnnWordResult *result,
		     uint16_t *outBuf, int maxBytes)
{
	struct IwnnClassState *state = IwnnGetState(work);
	uint16_t limit = (uint16_t)maxBytes;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x43);
	if (result == NULL)
		return IWNN_MAKE_ERR(0x05, 0x43);
	if (outBuf == NULL || limit == 0)
		return IWNN_MAKE_ERR(0x14, 0x43);

	switch (result->wordIdx & 0xFu) {
	case 0u:
		return IwnnGetWordStrokeInternal(state, result, outBuf, limit);
	case 1u:
	case 4u:
		return IwnnConvGetYomi(result, outBuf, limit);
	case 2u:
		return IwnnGetStrokeFromYomi(state, result, outBuf, limit);
	case 3u:
		return IWNN_MAKE_ERR(0x28, 0x43);
	default:
		return IWNN_MAKE_ERR(0x1B, 0x43);
	}
}

int ImeIwnnLearnWord(struct IwnnClassWork *work, struct IwnnWordResult *cursorRes,
		     struct IwnnWordResult *targetRes, int learnFlag)
{
	struct IwnnClassState *state = IwnnGetState(work);
	struct IwnnLearnAddParam addParam;
	struct IwnnLearnAddParam dupParam;
	struct IwnnWordResult *curPtr = cursorRes;
	struct IwnnWordResult *tgtPtr = targetRes;
	uint16_t count;
	uint16_t wordType = 0;
	uint8_t curLearn;
	int firstFlag = 1;
	int16_t i;
	int ret;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x40);
	if (state->dicSet.rHandle[0] == NULL || state->dicSet.rHandle[1] == NULL)
		return IWNN_MAKE_ERR(0x08, 0x40);
	if ((uint32_t)(uint8_t)learnFlag > 1u)
		return IWNN_MAKE_ERR(0x1A, 0x40);
	if (cursorRes != NULL && (cursorRes->wordIdx & 0xFu) == 3u)
		return IWNN_MAKE_ERR(0x28, 0x40);
	if (targetRes != NULL && (targetRes->wordIdx & 0xFu) == 3u)
		return IWNN_MAKE_ERR(0x28, 0x40);

	state->hdr.searchCounter++;
	if ((uint8_t)learnFlag == 0u)
		ClearLearnAssocCursors(state);

	ret = IwnnResetDicCaches(state);
	if (ret < 0)
		return ret;

	curLearn = (uint8_t)learnFlag;
	if (curPtr != NULL) {
		count = 1u;
		wordType = curPtr->wordIdx & 0xFu;
		if (wordType == 2u) {
			uint32_t poolTag = curPtr->wordIdx & 0xF0u;
			if (poolTag == 0x10u || poolTag == 0x20u) {
				int cnt = (poolTag == 0x10u) ?
					IwnnGetResultPool(state, 0u, &curPtr) :
					IwnnGetResultPool(state, 1u, &curPtr);
				count = (uint16_t)cnt;
				for (i = 0; i < (int16_t)cnt; ++i) {
					curPtr[i].wordIdx &= 0xFFF0u;
					curPtr[i].wordIdx |= 1u;
				}
			}
		}

		for (i = 0; i < (int16_t)count; ++i) {
			struct IwnnWordResult *item = &curPtr[i];

			ret = FillLearnParam(state, &addParam, item);
			if (ret < 0)
				return ret;
			if (state->attrWeights[2] <= 0)
				addParam.subInfo &= ~0x20u;
			else
				addParam.subInfo |= 0x20u;
			dupParam = addParam;

			ret = IwnnLearnAddWordEntry(state, &addParam, curLearn, 0u, firstFlag, 1);
			if (ret < 0 && (ret & 0x7F00) != 0x1800)
				return ret;

			ret = IwnnEnumSameDicWords(state, item, &dupParam, curLearn,
						   (uint8_t)firstFlag, 1);
			if (ret < 0)
				return ret;

			UpdateAttrWeightsOnLearn(state, addParam.subInfo);
			firstFlag = 0;
			curLearn = 1u;
			state->attrWeights[2] = 0;
		}

		if (wordType == 0u) {
			ret = IwnnLearnDicEvictOld(state, 40u, 0u);
			if (ret < 0)
				return ret;
		}
	}

	if (tgtPtr != NULL) {
		count = 1u;
		if ((tgtPtr->wordIdx & 0xFu) == 2u) {
			uint32_t poolTag = tgtPtr->wordIdx & 0xF0u;
			if (poolTag == 0x10u || poolTag == 0x20u) {
				int cnt = (poolTag == 0x10u) ?
					IwnnGetResultPool(state, 0u, &tgtPtr) :
					IwnnGetResultPool(state, 1u, &tgtPtr);
				count = (uint16_t)cnt;
				for (i = 0; i < (int16_t)cnt; ++i) {
					tgtPtr[i].wordIdx &= 0xFFF0u;
					tgtPtr[i].wordIdx |= 1u;
				}
			}
		}

		for (i = 0; i < (int16_t)count; ++i) {
			struct IwnnLearnWork *lw = &state->arena.conv.learn;
			uint8_t nextIdx;

			nextIdx = (uint8_t)(lw->ringHead + 1u);
			if (nextIdx >= 5u)
				nextIdx = 0u;
			lw->ringHead = nextIdx;
			ret = FillLearnParam(state,
					     (struct IwnnLearnAddParam *)(void *)&lw->recent[nextIdx],
					     &tgtPtr[i]);
			if (ret < 0)
				return ret;
			if (lw->ringCount < 5u)
				lw->ringCount++;
		}
	} else {
		ClearLearnAssocCursors(state);
	}

	return 0;
}

void ImeIwnnSetFilterConfig(struct IwnnClassWork *work, struct IwnnFilterConfig *cfg)
{
	struct IwnnClassState *state = IwnnGetState(work);

	if (work == NULL)
		return;
	if (cfg != NULL) {
		state->filter = *cfg;
		if (state->searchOpt.opt.maxLen > 100u)
			state->searchOpt.opt.maxLen = 100u;
	} else {
		state->filter.operation = 100u;
		state->filter.mode = 0u;
		state->filter.charFilter = NULL;
		state->filter.charCtx = NULL;
		state->filter.wordFilter = NULL;
		state->filter.wordCtx = NULL;
	}
}

int ImeIwnnInitClass(struct IwnnClassWork *work, struct IwnnFilterConfig *param)
{
	struct IwnnClassState *state = IwnnGetState(work);
	int16_t i;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x41);

	ClearLearnAssocCursors(state);
	state->hdr.initStateA = 0;
	state->hdr.initStateB = 0;
	ImeIwnnSetFilterConfig(work, param);
	IwnnResetClassSearchState(state);
	IwnnResetMorphMode(state);
	state->learnIterLocked = 0;
	for (i = 0; i < 16; ++i)
		state->attrWeights[i] = 0;
	for (i = 0; i < 2; ++i)
		state->candCharCount[i] = 0;
	state->scoreTable = &g_iwnnDefaultScoreTable;
	return 0;
}

struct IwnnLearnEntry *IwnnLearnGetHistory(struct IwnnClassState *state, int idx)
{
	struct IwnnLearnWork *lw = &state->arena.conv.learn;
	struct IwnnLearnEntry *out = &lw->scratchEntry;
	int steps;
	int curIdx;
	int done = 0;

	if (idx < 0 || lw->ringCount < idx || lw->ringCount == 0 || lw->ringCount > 5u)
		return NULL;

	if (idx <= 0) {
		*out = lw->recent[lw->ringHead];
		return out;
	}

	steps = idx - 1;
	curIdx = lw->ringHead;
	if (steps > lw->ringHead) {
		curIdx = 5 - (steps - lw->ringHead);
	} else {
		curIdx -= steps;
	}

	*out = lw->recent[curIdx];
	while (done < steps) {
		const struct IwnnLearnEntry *nextEntry;

		++curIdx;
		if (curIdx >= 5)
			curIdx = 0;
		nextEntry = &lw->recent[curIdx];
		if ((uint32_t)out->yomiLen + (uint32_t)nextEntry->yomiLen > 40u ||
		    (uint32_t)out->stemLen + (uint32_t)nextEntry->stemLen > 40u) {
			return NULL;
		}
		out->posAttr = nextEntry->posAttr;
		sce_paf_wcsncpy((wchar_t *)&out->yomi[out->yomiLen],
				(const wchar_t *)nextEntry->yomi, nextEntry->yomiLen);
		out->yomiLen = (uint8_t)(out->yomiLen + nextEntry->yomiLen);
		out->yomi[out->yomiLen] = 0;
		sce_paf_wcsncpy((wchar_t *)&out->stem[out->stemLen],
				(const wchar_t *)nextEntry->stem, nextEntry->stemLen);
		out->stemLen = (uint8_t)(out->stemLen + nextEntry->stemLen);
		out->stem[out->stemLen] = 0;
		++done;
	}
	return out;
}

int IwnnClassifyStringType(const uint16_t *str, uint16_t maxLen)
{
	uint32_t mask = 0xFFFFu;
	uint16_t rem = maxLen;

	while (rem > 0u && *str != 0u) {
		uint16_t ch = ReadBe16Char(str);

		--rem;
		if (ch >= 0x0030u && ch <= 0x0039u) {
			mask &= 8u;
		} else if (ch == 0x002Cu || ch == 0x002Eu) {
			if ((mask & 8u) == 0u || (rem != 0u && str[1] != 0u))
				mask &= 0x2Cu;
			else
				mask &= 0x24u;
		} else if (ch >= 0x3041u && ch <= 0x3093u) {
			mask &= 1u;
		} else if (ch >= 0x30A1u && ch <= 0x30F6u) {
			mask &= 2u;
		} else if (ch >= 0xFF10u && ch <= 0xFF19u) {
			mask &= 0x10u;
		} else {
			switch (ch) {
			case 0xFF0Cu:
			case 0xFF0Eu:
				if ((mask & 0x10u) == 0u || rem != 0u)
					mask &= 0x13u;
				else
					mask &= 3u;
				break;
			case 0x30FCu:
			case 0xFF5Eu:
			case 0x3001u:
			case 0x3002u:
			case 0xFF1Fu:
			case 0xFF01u:
			case 0x30FBu:
			case 0xFF1Du:
			case 0xFF06u:
			case 0x309Bu:
			case 0x309Cu:
				mask &= 3u;
				break;
			case 0x0021u:
			case 0x0026u:
			case 0x002Du:
			case 0x003Du:
			case 0x003Fu:
			case 0x007Eu:
			case 0xFF61u:
			case 0xFF64u:
			case 0xFF65u:
			case 0xFF70u:
			case 0xFF9Eu:
			case 0xFF9Fu:
				mask &= 0x24u;
				break;
			default:
				if (ch < 0xFF66u || ch > 0xFF9Fu)
					return 0;
				mask &= 4u;
				break;
			}
		}
		++str;
		if (mask == 0u)
			break;
	}

	switch (mask) {
	case 1u:
		return 2;
	case 2u:
		return 3;
	case 4u:
		return 4;
	case 8u:
		return 11;
	case 16u:
		return 12;
	default:
		return 0;
	}
}

int IwnnClassifyCharType(const uint16_t *chPtr)
{
	uint16_t ch = ReadBe16Char(chPtr);

	if (ch <= 0x00FFu || (ch >= 0xFF61u && ch <= 0xFF9Fu)) {
		if (ch >= 0x0030u && ch <= 0x0039u)
			return 2;
		if (ch == 0x002Cu || ch == 0x002Eu)
			return 3;
		if (ch >= 0xFF66u && ch <= 0xFF9Fu && ch != 0xFF70u)
			return 7;
		if (ch == 0x0021u || ch == 0x0026u || ch == 0x003Du || ch == 0x003Fu ||
		    ch == 0x007Eu || ch == 0xFF61u || ch == 0xFF64u || ch == 0xFF65u ||
		    ch == 0xFF70u)
			return 8;
		return 9;
	}

	if (ch >= 0xFF10u && ch <= 0xFF19u)
		return 0;
	if (ch == 0xFF0Cu || ch == 0xFF0Eu)
		return 1;
	if (ch >= 0x3041u && ch <= 0x3093u)
		return 4;
	if (ch >= 0x30A1u && ch <= 0x30F6u)
		return 5;
	if (ch == 0x30FCu || ch == 0xFF5Eu || ch == 0x3001u || ch == 0x3002u ||
	    ch == 0xFF1Fu || ch == 0xFF01u || ch == 0x30FBu || ch == 0xFF1Du ||
	    ch == 0xFF06u || ch == 0x309Bu || ch == 0x309Cu)
		return 6;
	return 10;
}

int IwnnHiraganaToKatakana(const uint16_t *src, uint16_t *dst, uint16_t maxLen)
{
	uint16_t count = 0u;

	if (maxLen == 0u) {
		*dst = 0u;
		return 0;
	}

	while (*src != 0u) {
		uint16_t ch = ReadBe16Char(src);

		++src;
		++count;
		if (ch >= 0x3041u && ch <= 0x3093u)
			*dst = IwnnSwap16((uint16_t)(ch + 0x60u));
		else
			*dst = *(src - 1);
		++dst;
		if (count >= maxLen) {
			*dst = 0u;
			return (int16_t)count;
		}
	}
	return (int16_t)count;
}

int IwnnBuildSearchEnv(struct IwnnClassState *state, struct IwnnDicSet *dstSet,
		       const struct IwnnDicSet *srcSet, uint16_t op, uint16_t yomiLen,
		       const struct IwnnSearchOption *opt)
{
	const struct IwnnDicSet *rHandleAnchor;
	int16_t freqIdx;
	uint16_t i;

	*dstSet = *srcSet;

	switch (op) {
	case 1u:
	case 2u:
	case 3u:
		freqIdx = 1;
		rHandleAnchor = NULL;
		break;
	case 4u:
	case 5u:
		freqIdx = 0;
		rHandleAnchor = srcSet;
		break;
	default:
		freqIdx = 0;
		rHandleAnchor = NULL;
		break;
	}

	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		struct IwnnDicInfo *info = &dstSet->dic[i];
		const uint32_t *hdr = (const uint32_t *)info->handle;
		uint32_t dicType;
		int keep = 0;

		if (hdr == NULL)
			continue;
		if (info->dicFreq[freqIdx].high < info->dicFreq[freqIdx].base) {
			info->handle = NULL;
			continue;
		}

		if (info->type == IWNN_DIC_MEM_ROM)
			dicType = 0x000E0000u;
		else if (info->type == IWNN_DIC_MEM_RAM)
			dicType = 0x000E0001u;
		else if (info->type == IWNN_DIC_MEM_EXTFILE)
			dicType = hdr[0];
		else
			dicType = IwnnSwap32(hdr[2]);

		if (op == 1u || op == 2u || op == 3u) {
			if (info->limit > yomiLen) {
				info->handle = NULL;
				continue;
			}
			if (dicType == IWNN_DIC_TYPE_COMPRESSED) {
				if ((opt->mode & 8u) != 0u ||
				    opt->maxCand == 0u || opt->maxLen == 0u) {
					info->handle = NULL;
					continue;
				}
			} else {
				if ((opt->mode & 0x10u) != 0u || opt->maxLen == 0u) {
					info->handle = NULL;
					continue;
				}
				if ((dicType == IWNN_DIC_TYPE_GIJI || dicType == IWNN_DIC_TYPE_LEARN) &&
				    (op == 2u || (op == 1u && state->learnRingCursor != 0))) {
					info->handle = NULL;
					continue;
				}
			}
		}

		if (dicType <= 6u) {
			if (dicType <= 1u)
				keep = (op == 4u || op == 5u || op == 6u);
			else if (dicType == 2u)
				keep = (op == 6u);
			else if (dicType == 3u)
				keep = (op == 2u || op == 3u || op == 6u);
			else if (dicType == 4u)
				keep = (op == 2u || op == 3u);
			else if (dicType == 5u)
				keep = (op == 2u || op == 3u || op == 4u || op == 5u || op == 6u);
			else
				keep = 1;
		} else if (dicType <= 0x20001u) {
			if (dicType == 0x10000u)
				keep = (op == 1u || op == 3u);
		} else if (dicType <= 0x40000u) {
			if (dicType <= 0x20003u)
				keep = (op != 4u && op != 5u);
			else if (dicType == 0x40000u)
				keep = (op == 1u || op == 3u);
		} else if (dicType <= 0xE0001u) {
			if (dicType >= 0x50000u && dicType <= 0x5FFFFu)
				keep = 1;
			else if (dicType >= 0xE0000u)
				keep = 1;
		} else if (dicType == IWNN_DIC_TYPE_COMPRESSED) {
			keep = 1;
		} else if (dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
			keep = (op != 1u);
		}

		if (!keep) {
			info->handle = NULL;
		} else {
			info->dicFreq[0] = info->dicFreq[freqIdx];
			info->dicFreq[1].base = 0u;
			info->dicFreq[1].high = 0u;
			info->dicFreq[2].base = 0u;
			info->dicFreq[2].high = 0u;
		}
	}

	if (rHandleAnchor != NULL)
		dstSet->rHandle[0] = rHandleAnchor->rHandle[0];
	else
		dstSet->rHandle[0] = srcSet->rHandle[1];
	dstSet->rHandle[1] = NULL;
	dstSet->keyword = NULL;
	return 0;
}

int ImeIwnnSearchWord(struct IwnnClassWork *work, void *statusCallback,
		      const uint16_t *reading, struct IwnnWordResult *outResult,
		      const struct IwnnSearchOption *opt)
{
	struct IwnnClassState *state = IwnnGetState(work);
	uint16_t *savedKeyword;
	uint16_t commonUnits = 0u;
	uint16_t prevCharCount;
	uint16_t resetLimit;
	uint16_t curLen;
	uint16_t iter = 1u;
	uint16_t i;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x50);
	if (state->dicSet.rHandle[0] == NULL || state->dicSet.rHandle[1] == NULL)
		return IWNN_MAKE_ERR(0x08, 0x50);
	if (outResult == NULL)
		return IWNN_MAKE_ERR(0x05, 0x50);

	if (reading != NULL) {
		if (opt != NULL) {
			if (opt->maxCand > 100u || opt->maxLen > 100u ||
			    opt->maxCand > opt->maxLen)
				return IWNN_MAKE_ERR(0x29, 0x50);
			if (opt->minLen > opt->maxLen2 ||
			    opt->minLen > 40u || opt->maxLen2 > 40u)
				return IWNN_MAKE_ERR(0x32, 0x50);
			state->searchOpt.opt = *opt;
		} else {
			state->searchOpt.opt.maxCand = 30u;
			state->searchOpt.opt.maxLen = 100u;
			state->searchOpt.opt.minLen = 0u;
			state->searchOpt.opt.maxLen2 = 40u;
			state->searchOpt.opt.mode = 771u;
		}

		curLen = (uint16_t)sce_paf_wcslen((const wchar_t *)reading);
		if (curLen > 40u)
			return IWNN_MAKE_ERR(0x02, 0x50);

		if (state->search.key.dicSet != &state->dicSet) {
			for (i = 0; i < IWNN_MAX_DICS; ++i) {
				struct IwnnSearchCache *cache =
					(struct IwnnSearchCache *)state->dicSet.dic[i].addDicHeader;
				if (state->dicSet.dic[i].handle != NULL && cache != NULL) {
					cache->status = 0u;
					cache->stepCount = 0u;
					cache->rangeIdx[0] = 0u;
					cache->rangeIdx[1] = 0u;
				}
			}
			state->dicSet.keywordBuf[0] = 0u;
			state->dicSet.keywordBuf[1] = 0u;
		}

		state->search.searchMode = (uint32_t)(uintptr_t)&state->dicSet;
		IwnnResetSearchKey(&state->search.key);
		state->search.key.reading = (uint16_t *)(uintptr_t)reading;
		state->search.key.readingLen = curLen;
		state->search.key.charset = statusCallback;
		state->search.key.mode = 0u;
		state->searchOpt.searchType = 0u;
		state->searchOpt.statusWord = (uint32_t)(uintptr_t)reading;
		state->learnCandCount = curLen;
		state->searchOpt.readingLen = 0u;
		state->searchOpt.minLen = 0u;
		state->learnMatchedCount = 0u;
		state->learnRingCursor = (int16_t)state->arena.conv.learn.ringCount;
		state->dicSet.modeState = 1u;

		{
			uint16_t charLen = (uint16_t)IwnnCharStrLen(reading);
			const uint16_t *pNew = reading;
			const uint16_t *pOld = state->dicSet.keywordBuf;
			uint16_t matched = 0u;

			state->search.key.readingCharLen = charLen;
			while (matched < charLen &&
			       IwnnCharStrNCmp(pNew, pOld, 1) == 0) {
				uint16_t sNew = StepUtf16BeUnits(pNew);
				uint16_t sOld = StepUtf16BeUnits(pOld);
				pNew += sNew;
				pOld += sOld;
				++matched;
			}
			if (matched != 0u)
				commonUnits = (uint16_t)(matched + 1u);
		}

		prevCharCount = (uint16_t)IwnnCharStrLen(state->dicSet.keywordBuf);
		resetLimit = state->search.key.readingCharLen;
		if (prevCharCount >= resetLimit)
			resetLimit = prevCharCount;
		resetLimit = (uint16_t)(resetLimit + 1u);

		for (i = 0; i < IWNN_MAX_DICS; ++i) {
			struct IwnnDicInfo *info = &state->dicSet.dic[i];
			struct IwnnSearchCache *cache = (struct IwnnSearchCache *)info->addDicHeader;

			if (info->handle == NULL || cache == NULL)
				continue;
			if ((cache->status & 1u) != 0u) {
				uint16_t diffPos = 1u;
				uint16_t k;
				for (k = 0; k < prevCharCount; ++k) {
					if (cache->rangeIdx[k] == cache->rangeIdx[k + 1u])
						break;
					diffPos = (uint16_t)(k + 2u);
				}
				if (commonUnits < diffPos)
					diffPos = commonUnits;
				for (k = diffPos; k < resetLimit; ++k)
					cache->rangeIdx[k] = 0u;
				for (k = 1u; k < resetLimit; ++k) {
					if (cache->rangeIdx[k - 1u] > cache->rangeIdx[k] &&
					    cache->rangeIdx[k] != 0u) {
						ResetUnconfirmedLearnEntries(state);
						return IWNN_MAKE_ERR(0x2D, 0x50);
					}
				}
				cache->status &= (uint8_t)~1u;
			} else {
				uint16_t k;
				for (k = commonUnits; k < resetLimit; ++k)
					cache->rangeIdx[k] = 0u;
				for (k = 1u; k < resetLimit; ++k) {
					if (cache->rangeIdx[k - 1u] > cache->rangeIdx[k] &&
					    cache->rangeIdx[k] != 0u) {
						ResetUnconfirmedLearnEntries(state);
						return IWNN_MAKE_ERR(0x2D, 0x50);
					}
				}
			}

			if ((state->searchOpt.opt.mode & 4u) == 0u &&
			    info->type != IWNN_DIC_MEM_ROM && info->type != IWNN_DIC_MEM_RAM) {
				uint32_t dicType = (info->type == IWNN_DIC_MEM_EXTFILE) ?
						   ((const uint32_t *)info->handle)[0] :
						   IwnnSwap32(((const uint32_t *)info->handle)[2]);
				if (dicType == IWNN_DIC_TYPE_COMPRESSED)
					cache->rangeIdx[0] = 0xFFFFu;
			}
		}

		savedKeyword = state->search.key.reading;
		IwnnStrCpy(state->dicSet.keywordBuf, savedKeyword);
		IwnnClearDedupCache(state);
		IwnnResetMorphMode(state);

		if (curLen != 0u) {
			struct IwnnLearnEntry *hist = IwnnLearnGetHistory(state, 0);
			int evictErr;

			if (hist != NULL) {
				state->searchOpt.prevCount = hist->posAttr;
			} else if ((state->searchOpt.opt.mode & 0x100u) != 0u &&
				   state->attrWeights[2] > 0) {
				state->searchOpt.prevCount =
					(uint16_t)IwnnRuleGetPos((const uint16_t *)state->dicSet.rHandle[1], 3);
			} else {
				state->searchOpt.prevCount = 0u;
				state->searchOpt.opt.mode &= ~0x100u;
			}
			state->search.key.operation = 1u;
			evictErr = IwnnLearnDicEvictOld(state, 40u, 1u);
			if (evictErr < 0) {
				ResetUnconfirmedLearnEntries(state);
				return evictErr;
			}
		} else {
			struct IwnnLearnEntry *hist = NULL;
			int evictErr;

			state->assocHistoryCount = 0u;
			while (state->learnRingCursor > 0) {
				hist = IwnnLearnGetHistory(state, state->learnRingCursor);
				state->learnRingCursor--;
				if (hist != NULL)
					break;
			}
			if (hist != NULL) {
				state->searchOpt.prevCount = hist->posAttr;
				state->search.key.reading = hist->yomi;
				state->search.key.readingLen = hist->yomiLen;
				state->search.key.kanji = hist->stem;
			} else {
				if (state->attrWeights[2] <= 0) {
					state->searchOpt.searchType = 7u;
					state->searchOpt.readingLen = 0xFFFFu;
					state->searchOpt.minLen = 0u;
					ResetUnconfirmedLearnEntries(state);
					return 0;
				}
				state->searchOpt.prevCount =
					(uint16_t)IwnnRuleGetPos((const uint16_t *)state->dicSet.rHandle[1], 3);
				state->search.key.kanji = state->search.key.reading;
			}
			state->search.key.operation = 2u;
			evictErr = IwnnLearnDicEvictOld(state, 40u, 1u);
			if (evictErr < 0) {
				ResetUnconfirmedLearnEntries(state);
				return evictErr;
			}
		}

		state->search.key.mode = state->search.key.operation;
		AdvanceSearchPhase(state);
		if ((state->searchOpt.searchType == 1u ||
		     state->searchOpt.searchType == 2u ||
		     state->searchOpt.searchType == 3u) &&
		    state->searchOpt.opt.maxLen == 0u) {
			AdvanceSearchPhase(state);
			state->searchOpt.readingLen = 0u;
		}
	} else {
		if (state->searchOpt.statusWord == 0u) {
			ResetUnconfirmedLearnEntries(state);
			return IWNN_MAKE_ERR(0x1C, 0x50);
		}
	}

	curLen = (uint16_t)sce_paf_wcslen((const wchar_t *)(void *)state->searchOpt.statusWord);
	for (;;) {
		int found = StepSearchCandidate(state, outResult);

		if (state->searchOpt.readingLen == 0xFFFFu) {
			state->searchOpt.readingLen = 0u;
			if (++iter > 20000u)
				break;
			continue;
		}
		if (found <= 0) {
			ResetUnconfirmedLearnEntries(state);
			return found;
		}

		if ((outResult->wordIdx & 0xF0u) == 0x30u) {
			state->searchOpt.minLen++;
			break;
		}

		if (state->filter.charFilter != NULL) {
			struct IwnnFilterPair pair;

			pair.res = outResult;
			pair.ctx = state->filter.charCtx;
			if (state->filter.charFilter(state, &pair) == 0) {
				if (++iter > 20000u)
					break;
				continue;
			}
		}

		{
			uint16_t dupId = 0u;
			int dedupErr = IwnnDedupCandidate(state, outResult, curLen, &dupId);

			if (dedupErr == 0) {
				state->searchOpt.minLen++;
				break;
			}
			if (dedupErr < 0) {
				ResetUnconfirmedLearnEntries(state);
				if ((dedupErr & 0x7F00) == 0x1400)
					return 0;
				return dedupErr;
			}
		}

		if (++iter > 20000u)
			break;
	}

	if (iter > 20000u) {
		ResetUnconfirmedLearnEntries(state);
		return 0;
	}

	if (state->search.key.operation == 2u && state->assocHistoryCount < 50u) {
		state->assocHistory[state->assocHistoryCount] = *outResult;
		state->assocHistoryCount++;
	}

	if (state->searchOpt.searchType == 1u ||
	    state->searchOpt.searchType == 2u ||
	    state->searchOpt.searchType == 3u) {
		if (outResult->stem.dicData != NULL &&
		    GetResultDicType(outResult) == IWNN_DIC_TYPE_COMPRESSED) {
			state->learnMatchedCount++;
			if (state->learnMatchedCount >= (uint16_t)state->searchOpt.opt.maxCand) {
				for (i = 0; i < IWNN_MAX_DICS; ++i) {
					struct IwnnDicInfo *d = &state->search.dicSet.dic[i];
					const uint32_t *hdr = (const uint32_t *)d->handle;
					uint32_t dt;

					if (hdr == NULL || d->type == IWNN_DIC_MEM_ROM ||
					    d->type == IWNN_DIC_MEM_RAM)
						continue;
					dt = (d->type == IWNN_DIC_MEM_EXTFILE) ?
					     hdr[0] : IwnnSwap32(hdr[2]);
					if (dt == IWNN_DIC_TYPE_COMPRESSED)
						IwnnMarkDicCursorDone(&state->search.key, i);
				}
			}
		}
		if (state->searchOpt.minLen >= state->searchOpt.opt.maxLen) {
			AdvanceSearchPhase(state);
			state->searchOpt.readingLen = 0u;
		}
	}

	ResetUnconfirmedLearnEntries(state);
	return 1;
}

int IwnnResetClassSearchState(struct IwnnClassState *state)
{
	int16_t i;

	state->search.searchMode = 0u;
	state->search.dicSet.rHandle[0] = NULL;
	state->search.dicSet.rHandle[1] = NULL;
	state->search.dicSet.keyword = NULL;
	state->search.dicSet.modeState = 0u;
	state->search.dicSet.keywordBuf[0] = 0u;
	state->search.dicSet.keywordBuf[1] = 0u;
	IwnnResetSearchKey(&state->search.key);
	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		IwnnResetDicInfo(&state->search.dicSet.dic[i]);
		IwnnResetSearchCursor(&state->search.cursors[i]);
	}
	state->search.key.operation = 0u;
	state->searchOpt.statusWord = 0u;
	state->searchOpt.prevCount = 0u;
	state->searchOpt.searchType = 7u;
	state->searchOpt.readingLen = 0u;
	state->searchOpt.minLen = 0u;
	for (i = 0; i < IWNN_MAX_PHRASE_RESULTS; ++i) {
		IwnnResetWordResult(&state->phraseResults[i].word);
		state->phraseResults[i].wordIdx = 0u;
	}
	state->phraseResultCount = 0u;
	for (i = 0; i < IWNN_MAX_CLAUSE_RESULTS; ++i) {
		IwnnResetWordResult(&state->clauseResults[i].word);
		state->clauseResults[i].wordIdx = 0u;
	}
	state->clauseResultCount = 0u;
	return 0;
}

__attribute__((noinline)) int IwnnGetResultPool(struct IwnnClassState *state,
						 uint8_t poolType,
						 struct IwnnWordResult **outPool)
{
	if (poolType == 1u) {
		*outPool = state->phraseResults;
		return state->phraseResultCount;
	}
	*outPool = state->clauseResults;
	return state->clauseResultCount;
}

int IwnnGetCandFromYomi(struct IwnnClassState *state, struct IwnnWordResult *res,
			uint16_t *dst, uint16_t maxBytes)
{
	struct IwnnWordResult *arr = res;
	uint16_t count = 1u;
	uint32_t poolTag = res->wordIdx & 0xF0u;
	uint16_t rem = maxBytes;
	int16_t total = 0;
	int16_t i;

	if ((res->wordIdx & 0xFu) == 2u) {
		if (poolTag == 0x10u) {
			count = state->clauseResultCount;
			arr = state->clauseResults;
		} else if (poolTag == 0x20u) {
			count = state->phraseResultCount;
			arr = state->phraseResults;
		}
	}

	for (i = 0; i < (int16_t)count; ++i) {
		int len;

		if (poolTag == 0x80u || poolTag == 0x40u || poolTag == 0u)
			len = IwnnGetWordCandidateInternal(state, &arr[i], dst, rem);
		else
			len = IwnnConvGetCand(state, &arr[i], dst, rem);
		if (len < 0)
			return len;
		total = (int16_t)(total + len);
		rem = (uint16_t)(rem - 2 * len);
		dst += len;
	}
	return total;
}

int IwnnGetStrokeFromYomi(struct IwnnClassState *state, struct IwnnWordResult *res,
			  uint16_t *dst, uint16_t maxBytes)
{
	struct IwnnWordResult *arr = res;
	uint16_t count = 1u;
	uint32_t poolTag = res->wordIdx & 0xF0u;
	uint16_t rem = maxBytes;
	int16_t total = 0;
	int16_t i;

	if ((res->wordIdx & 0xFu) == 2u) {
		if (poolTag == 0x10u) {
			count = state->clauseResultCount;
			arr = state->clauseResults;
		} else if (poolTag == 0x20u) {
			count = state->phraseResultCount;
			arr = state->phraseResults;
		}
	}

	for (i = 0; i < (int16_t)count; ++i) {
		int len;

		if (poolTag == 0x80u || poolTag == 0x40u || poolTag == 0u)
			len = IwnnGetWordStrokeInternal(state, &arr[i], dst, rem);
		else
			len = IwnnConvGetYomi(&arr[i], dst, rem);
		if (len < 0)
			return len;
		total = (int16_t)(total + len);
		rem = (uint16_t)(rem - 2 * len);
		dst += len;
	}
	return total;
}
