#include "iwnn_internal.h"

#define IWNN_USER_DIC_MAGIC	0x43444A4Eu
#define IWNN_ROM_DIC_MAGIC	0x4E4A4443u

typedef int (*IwnnCustomDicFn)(struct IwnnClassState *state, int reqCode, void *param);

/* the message a program dictionary's function gets with each request */
struct IwnnCustomDicParam {
	void *keyOrEnv;
	void *stemOrResult;
	void *dicSet;
	void *resultOrWord;
	struct IwnnCustomDicWordInfo *wordInfo;
	uint16_t *stroke;
	uint16_t *string;
	uint16_t *additional;
	uint16_t strokeSize;
	uint16_t stringSize;
	uint32_t additionalSize;
	uint16_t dicIdx;
};

/* the parts of speech and the learning mode of a word handed to a program dictionary */
struct IwnnCustomDicWordInfo {
	uint16_t yomiHinsi;
	uint16_t candHinsi;
	uint16_t opMode;
	uint16_t replaceFlag;
};

int IwnnResetSearchCursor(struct IwnnSearchCursor *cursor)
{
	int16_t i;

	cursor->dicMemType = 0;
	cursor->loc.range.score = 0;
	cursor->loc.range.minScore = 0;
	cursor->yomiInfo = 0;
	cursor->dicData = NULL;
	cursor->dicHandle = NULL;
	for (i = 0; i < 2; ++i)
		cursor->addInfo[i] = NULL;
	cursor->entryOffset = 0;
	cursor->depth = 16;
	cursor->matchPos = 0;
	cursor->subOffset = 0;
	cursor->wordId = 0;
	cursor->curLen = 0;
	cursor->stemOpFlags = 1;
	for (i = 0; i < 5; ++i)
		cursor->cacheInfo[i] = 0;
	return 1;
}

int IwnnResetSearchKey(struct IwnnSearchKey *key)
{
	key->endByte = 0;
	key->statusByte = 0;
	key->mode = 0;
	key->operation = 0;
	key->dicSet = NULL;
	key->hinsiFore = NULL;
	key->hinsiForeSize = 0;
	key->hinsiForeFlag = 0;
	key->hinsiBack = NULL;
	key->gijiHinsi = NULL;
	key->extLen = 0;
	key->reading = NULL;
	key->readingLen = 0;
	key->readingCharLen = 0;
	key->charset = NULL;
	key->kanji = NULL;
	return 1;
}

int IwnnResetWordResult(struct IwnnWord *word)
{
	int16_t i;

	word->stem.dicMemType = 0;
	word->fzkFlagsLow = 0;
	word->stem.loc.wordPtr = NULL;
	word->stem.yomiInfo = 0;
	word->stem.stemInfo = 0;
	word->stem.dicScoreLow = 0;
	word->fzkYomiInfo = 0;
	word->fzkStemInfo = 0;
	word->fzkSubScore = 0;
	word->stem.dicData = NULL;
	word->stem.dicHandle = NULL;
	for (i = 0; i < 2; ++i)
		word->stem.addInfo[i] = NULL;
	word->stem.entryOffset = 0;
	word->stem.matchPos = 0;
	word->stem.subOffset = 0;
	word->stem.curLen = 0;
	word->stem.depth = 16;
	word->stem.stemOpFlags = 1;
	word->stem.wordId = 0;
	for (i = 0; i < 5; ++i)
		word->stem.cacheInfo[i] = 0;
	return 1;
}

int IwnnResetWordStem(struct IwnnWordStem *stem)
{
	uint32_t *words = (uint32_t *)(void *)stem;
	uint16_t *halves = (uint16_t *)(void *)stem;

	words[0] = 0;
	words[1] = 0;
	words[2] = 0;
	words[3] = 0;
	words[4] = 0;
	words[5] = 0;
	words[6] = 0;
	halves[16] = 0;
	halves[20] = 0;
	halves[17] = 0;
	return 1;
}

int IwnnResetDicInfo(struct IwnnDicInfo *info)
{
	int16_t i;

	info->limit = 0;
	info->type = 0;
	info->dicFreq[0].base = 0;
	info->dicFreq[0].high = 0;
	info->dicFreq[1].base = 0;
	info->dicFreq[1].high = 0;
	info->dicFreq[2].base = 0;
	info->dicFreq[2].high = 0;
	info->handle = NULL;
	info->size = 0;
	for (i = 0; i < 2; ++i)
		info->addInfo[i] = NULL;
	info->addDicHeader = NULL;
	return 1;
}

int IwnnCopyDicInfo(struct IwnnDicInfo *dst, const struct IwnnDicInfo *src, int16_t freqIdx)
{
	int16_t i;

	dst->type = src->type;
	dst->size = src->size;
	for (i = 0; i < 2; ++i)
		dst->addInfo[i] = src->addInfo[i];
	dst->handle = src->handle;
	dst->dicFreq[0].base = src->dicFreq[freqIdx].base;
	dst->dicFreq[0].high = src->dicFreq[freqIdx].high;
	return 1;
}

int IwnnMarkDicCursorDone(struct IwnnSearchKey *key, uint16_t dicIdx)
{
	struct IwnnSearchCursor *cursors;

	if (key == NULL || dicIdx >= IWNN_MAX_DICS)
		return 1;
	cursors = (struct IwnnSearchCursor *)(key + 1);
	cursors[dicIdx].stemOpFlags = 4;
	return 1;
}

void IwnnFinalizeResultHeader(struct IwnnSearchLoc *loc, uint8_t isFzk, uint16_t *outHeader)
{
	uint32_t dicType;
	uint16_t tag;

	if (loc->dicData == NULL)
		return;
	dicType = IwnnGetLocDicType(loc);
	switch (dicType) {
	case IWNN_DIC_TYPE_NORMAL:
	case IWNN_DIC_TYPE_YOSOKU:
	case IWNN_DIC_TYPE_TAN_KANJI:
	case IWNN_DIC_TYPE_EXT_DIC:
	case IWNN_DIC_TYPE_JIRITSU_EXT:
	case IWNN_DIC_TYPE_PROGRAM:
	case IWNN_DIC_TYPE_GIJI:
	case IWNN_DIC_TYPE_LEARN:
	case IWNN_DIC_TYPE_USER:
		tag = 0x1000u;
		break;
	case IWNN_DIC_TYPE_DOCOMO_WEB:
	case IWNN_DIC_TYPE_TAN_YOSOKU:
	case 0x00020003u:
		tag = 0x2000u;
		break;
	case IWNN_DIC_TYPE_COMPRESSED:
		tag = 0x3000u;
		break;
	case IWNN_DIC_TYPE_COMPRESSED_LEARN:
		tag = 0x4000u;
		break;
	case 0x000E0000u:
	case 0x000E0001u:
		tag = 0x5000u;
		break;
	default:
		tag = 0x1000u;
		break;
	}

	if (isFzk == 1u)
		*outHeader = (uint16_t)(tag | 0x50u);
	else
		*outHeader = tag;
}

int IwnnGetWordStrokeInternal(struct IwnnClassState *state, struct IwnnWordResult *res,
			      uint16_t *dst, uint16_t maxBytes)
{
	struct IwnnWordStem *stem = &res->stem;
	uint32_t dicType;
	int err;

	if (stem->dicData == NULL)
		return IWNN_MAKE_ERR(0x1B, 0x2A);

	dicType = IwnnGetDicType(stem);
	switch (dicType) {
	case IWNN_DIC_TYPE_NORMAL:
	case IWNN_DIC_TYPE_YOSOKU:
	case IWNN_DIC_TYPE_TAN_KANJI:
	case IWNN_DIC_TYPE_DOCOMO_WEB:
	case IWNN_DIC_TYPE_EXT_DIC:
	case IWNN_DIC_TYPE_JIRITSU_EXT:
		if (((stem->stemOpFlags >> 4) & 0xFu) != 0) {
			err = IwnnRomGetStroke(stem, dst, maxBytes);
			break;
		}
		{
			uint16_t len = stem->yomiInfo & 0x7Fu;
			if (maxBytes < 2u * (len + 1u))
				return IWNN_MAKE_ERR(0x14, 0x2A);
			if (len == 0)
				return IWNN_MAKE_ERR(0x1B, 0x2A);
			sce_paf_wcsncpy((wchar_t *)dst, (const wchar_t *)stem->loc.wordPtr, len);
			dst[len] = 0;
			return (int16_t)len;
		}
	case IWNN_DIC_TYPE_PROGRAM:
	case IWNN_DIC_TYPE_USER:
		if (((stem->stemOpFlags >> 4) & 0xFu) != 0) {
			err = IwnnExtGetStroke(stem, dst, maxBytes);
			break;
		}
		{
			uint16_t len = stem->yomiInfo & 0x7Fu;
			if (maxBytes < 2u * (len + 1u))
				return IWNN_MAKE_ERR(0x14, 0x2A);
			if (len == 0)
				return IWNN_MAKE_ERR(0x1B, 0x2A);
			sce_paf_wcsncpy((wchar_t *)dst, (const wchar_t *)stem->loc.wordPtr, len);
			dst[len] = 0;
			return (int16_t)len;
		}
	case IWNN_DIC_TYPE_GIJI:
		err = IwnnGijiGetStroke(stem, dst, maxBytes);
		break;
	case IWNN_DIC_TYPE_LEARN:
		err = IwnnRomDicGetStroke(stem, dst, maxBytes);
		break;
	case IWNN_DIC_TYPE_TAN_YOSOKU:
	case 0x00020003u:
	case IWNN_DIC_TYPE_COMPRESSED:
	case IWNN_DIC_TYPE_COMPRESSED_LEARN:
		err = IwnnUserDicGetStroke(state, stem, dst, maxBytes);
		break;
	case 0x000E0000u:
	case 0x000E0001u:
	{
		IwnnCustomDicFn fn = (IwnnCustomDicFn)(void *)stem->dicData;
		struct IwnnCustomDicParam param;

		param.keyOrEnv = NULL;
		param.stemOrResult = NULL;
		param.dicSet = NULL;
		param.resultOrWord = stem;
		param.wordInfo = NULL;
		param.stroke = dst;
		param.string = NULL;
		param.strokeSize = maxBytes;
		param.stringSize = 0;
		param.dicIdx = 0;
		err = fn(state, 4, &param);
		if (err < 0)
			return IWNN_MAKE_ERR(err, 0x90);
		break;
	}
	default:
		return IWNN_MAKE_ERR(0x0E, 0x2A);
	}
	return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2A) : err;
}

int IwnnGetWordCandidateInternal(struct IwnnClassState *state, struct IwnnWordResult *res,
				 uint16_t *dst, uint16_t maxBytes)
{
	struct IwnnWordStem *stem = &res->stem;
	uint32_t dicType;
	int err;

	if (stem->dicData == NULL)
		return IWNN_MAKE_ERR(0x1B, 0x2B);

	dicType = IwnnGetDicType(stem);
	switch (dicType) {
	case IWNN_DIC_TYPE_NORMAL:
	case IWNN_DIC_TYPE_YOSOKU:
	case IWNN_DIC_TYPE_TAN_KANJI:
	case IWNN_DIC_TYPE_DOCOMO_WEB:
	case IWNN_DIC_TYPE_EXT_DIC:
	case IWNN_DIC_TYPE_JIRITSU_EXT:
		if (((stem->stemOpFlags >> 4) & 0xFu) != 3u) {
			err = IwnnRomGetCand(stem, dst, maxBytes);
			break;
		}
		{
			uint16_t len = stem->yomiInfo & 0x7Fu;
			if (maxBytes < 2u * (len + 1u))
				return IWNN_MAKE_ERR(0x14, 0x2B);
			sce_paf_wcsncpy((wchar_t *)dst, (const wchar_t *)stem->loc.wordPtr, len);
			dst[len] = 0;
			return (int16_t)len;
		}
	case IWNN_DIC_TYPE_PROGRAM:
	case IWNN_DIC_TYPE_USER:
		if (((stem->stemOpFlags >> 4) & 0xFu) != 3u) {
			err = IwnnExtGetCand(stem, dst, maxBytes);
			break;
		}
		{
			uint16_t len = stem->yomiInfo & 0x7Fu;
			if (maxBytes < 2u * (len + 1u))
				return IWNN_MAKE_ERR(0x14, 0x2B);
			sce_paf_wcsncpy((wchar_t *)dst, (const wchar_t *)stem->loc.wordPtr, len);
			dst[len] = 0;
			return (int16_t)len;
		}
	case IWNN_DIC_TYPE_GIJI:
		err = IwnnGijiGetCand(stem, dst, maxBytes);
		break;
	case IWNN_DIC_TYPE_LEARN:
		err = IwnnRomDicGetCand(stem, dst, maxBytes);
		break;
	case IWNN_DIC_TYPE_TAN_YOSOKU:
	case 0x00020003u:
	case IWNN_DIC_TYPE_COMPRESSED:
	case IWNN_DIC_TYPE_COMPRESSED_LEARN:
		err = IwnnUserDicGetCand(state, stem, dst, maxBytes);
		break;
	case 0x000E0000u:
	case 0x000E0001u:
	{
		IwnnCustomDicFn fn = (IwnnCustomDicFn)(void *)stem->dicData;
		struct IwnnCustomDicParam param;

		param.keyOrEnv = NULL;
		param.stemOrResult = NULL;
		param.dicSet = NULL;
		param.resultOrWord = stem;
		param.wordInfo = NULL;
		param.stroke = NULL;
		param.string = dst;
		param.strokeSize = 0;
		param.stringSize = maxBytes;
		param.dicIdx = 0;
		err = fn(state, 5, &param);
		if (err < 0)
			return IWNN_MAKE_ERR(err, 0x90);
		break;
	}
	default:
		return IWNN_MAKE_ERR(0x0E, 0x2B);
	}
	return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2B) : err;
}

int IwnnCheckResultMatch(struct IwnnClassState *state, struct IwnnDicSet *dicSet,
			 struct IwnnWordStem *stem, int16_t dicIdx, struct IwnnWord *outWord)
{
	uint32_t dicType;
	struct IwnnCustomDicParam param;
	int err;

	if ((stem->stemOpFlags & 0xFu) == 3u)
		return 0;
	if (stem->dicData == NULL)
		return -0x71DB;

	dicType = IwnnGetDicType(stem);
	switch (dicType) {
	case IWNN_DIC_TYPE_NORMAL:
	case IWNN_DIC_TYPE_YOSOKU:
	case IWNN_DIC_TYPE_TAN_KANJI:
	case IWNN_DIC_TYPE_DOCOMO_WEB:
	case IWNN_DIC_TYPE_EXT_DIC:
	case IWNN_DIC_TYPE_JIRITSU_EXT:
		return IwnnRomSetStemAttr(stem, outWord);
	case IWNN_DIC_TYPE_PROGRAM:
	case IWNN_DIC_TYPE_USER:
		return IwnnExtSetStemAttr(stem, outWord);
	case IWNN_DIC_TYPE_GIJI:
		return IwnnGijiSetStemAttr(stem, outWord);
	case IWNN_DIC_TYPE_LEARN:
		return IwnnRomDicSetStemAttr(stem, outWord);
	case IWNN_DIC_TYPE_TAN_YOSOKU:
	case 0x00020003u:
	case IWNN_DIC_TYPE_COMPRESSED:
	case IWNN_DIC_TYPE_COMPRESSED_LEARN:
		return IwnnRamDicStepCursor(state, stem, outWord);
	case 0x000E0000u:
	case 0x000E0001u:
		param.keyOrEnv = NULL;
		param.stemOrResult = stem;
		param.dicSet = dicSet;
		param.resultOrWord = outWord;
		param.wordInfo = NULL;
		param.stroke = NULL;
		param.string = NULL;
		param.strokeSize = 0;
		param.stringSize = 0;
		param.dicIdx = (uint16_t)dicIdx;
		err = ((IwnnCustomDicFn)(void *)stem->dicData)(state, 3, &param);
		if (err < 0)
			return IWNN_MAKE_ERR(err, 0x90);
		return err;
	default:
		return -0x71DB;
	}
}

int IwnnBuildSubResult(struct IwnnClassState *state, struct IwnnWordResult *src,
		       struct IwnnWordResult *dst, void *extra)
{
	uint8_t flags;
	int nextIdx;
	uint32_t dicType;
	int ok;

	if (src->stem.dicData == NULL)
		return -0x64DA;
	flags = src->stem.depth;
	nextIdx = (flags & 0xF) + 1;
	if ((int)((flags >> 4) & 0xFu) <= nextIdx)
		return -0x64DA;

	dst->fzkFlagsLow = 0;
	dst->stem.loc.wordPtr = NULL;
	dst->stem.yomiInfo = 0;
	dst->stem.stemInfo = 0;
	dst->stem.dicScoreLow = 0;
	dst->fzkYomiInfo = 0;
	dst->fzkStemInfo = 0;
	dst->fzkSubScore = 0;
	dst->stem.searchLoc = src->stem.searchLoc;
	dst->stem.depth = (uint8_t)((flags & 0xF0u) | nextIdx);
	if (dst->stem.dicMemType != IWNN_DIC_MEM_ROM &&
	    dst->stem.dicMemType != IWNN_DIC_MEM_RAM) {
		const uint32_t *hdr = (const uint32_t *)src->stem.dicData;
		dicType = (dst->stem.dicMemType == IWNN_DIC_MEM_EXTFILE)
			? hdr[0] : IwnnSwap32(hdr[2]);
		switch (dicType) {
		case IWNN_DIC_TYPE_PROGRAM:
		case IWNN_DIC_TYPE_USER:
			ok = IwnnExtGetSubWordAttr(&dst->stem.dicData, &dst->word,
						   (const int16_t *)extra);
			goto done_lookup;
		default:
			break;
		}
	}
	ok = IwnnRamDicLookupAt(state, &dst->stem.searchLoc, &dst->word,
				(const uint16_t *)extra);
done_lookup:
	if (ok != 1)
		return -0x64DA;
	IwnnFinalizeResultHeader(&dst->stem.searchLoc, 0, (uint16_t *)(void *)dst);
	return 1;
}

/* the additional information of the word idx (0xFF: the first, only when the dictionary has
   any), the parts of a compound word appended one after the other */
int IwnnGetWordSubInfo(struct IwnnClassState *state, struct IwnnWordResult *res,
		       int8_t idx, uint16_t *dst, int maxBytes)
{
	struct IwnnWordResult cur;
	struct IwnnWordResult next;
	uint16_t scoreRange[2];
	uint32_t dicType;
	uint8_t targetIdx;
	int ret;
	int total;
	uint8_t parts;

	if (res->stem.dicData == NULL)
		return IWNN_MAKE_ERR(0x1B, 0x95);
	scoreRange[1] = 0;
	scoreRange[0] = 0;
	targetIdx = (idx != -1) ? (uint8_t)idx : 0;
	dicType = IwnnGetDicType(&res->stem);

	switch (dicType) {
	case 0x000E0000u:
	case 0x000E0001u:
	{
		IwnnCustomDicFn fn = (IwnnCustomDicFn)(void *)res->stem.dicData;
		struct IwnnCustomDicParam param;

		param.keyOrEnv = NULL;
		param.stemOrResult = NULL;
		param.dicSet = NULL;
		param.wordInfo = NULL;
		param.stroke = NULL;
		param.string = NULL;
		param.strokeSize = 0;
		param.stringSize = 0;
		param.resultOrWord = &res->stem;
		param.additional = dst;
		param.additionalSize = (uint32_t)maxBytes;
		param.dicIdx = targetIdx;
		ret = fn(state, 10, &param);
		if (ret < 0)
			return IWNN_MAKE_ERR(ret, 0x90);
		break;
	}
	case IWNN_DIC_TYPE_LEARN:
		if (idx == -1 &&
		    (IwnnSwap32(((const uint32_t *)res->stem.addInfo[0])[9]) & 0x80u) == 0)
			return 0;
		ret = IwnnProgDicGetSubInfo(state, &res->stem, targetIdx, dst,
					    (uint32_t)maxBytes);
		break;
	case IWNN_DIC_TYPE_COMPRESSED:
	case IWNN_DIC_TYPE_COMPRESSED_LEARN:
		if (targetIdx != 0)
			return 0;
		ret = IwnnLearnDicGetYomi(state, &res->stem, 0, dst, (uint32_t)maxBytes);
		if (ret < 0)
			break;
		total = (int)sce_paf_wcslen((const wchar_t *)dst);
		if (idx == -1 || res->fzkFlagsLow != 0 || ((res->stem.stemOpFlags >> 4) & 0xFu) != 0)
			break;
		parts = (uint8_t)((res->stem.depth >> 4) & 0xFu);
		if ((int)parts > 1) {
			cur = *res;
			for (parts = (uint8_t)(parts - 1u); (int)parts > 0; parts = (uint8_t)(parts - 1u)) {
				int subLen = IwnnBuildSubResult(state, &cur, &next, scoreRange);
				if (subLen < 0)
					return subLen;
				subLen = IwnnLearnDicGetYomi(state, &next.stem, 0, &dst[total],
							     (uint16_t)(maxBytes - 2 * total));
				if (subLen < 0)
					return subLen;
				total += subLen;
				cur = next;
			}
		}
		ret = total;
		break;
	case IWNN_DIC_TYPE_PROGRAM:
	case IWNN_DIC_TYPE_USER:
		if (idx == -1 &&
		    (IwnnSwap32(((const uint32_t *)res->stem.addInfo[0])[9]) & 0x80u) == 0)
			return 0;
		ret = IwnnExtGetSubInfo(state, &res->stem, targetIdx, dst, (uint32_t)maxBytes);
		if (ret < 0)
			break;
		total = (int)sce_paf_wcslen((const wchar_t *)dst);
		if (idx == -1 || res->fzkFlagsLow != 0 ||
		    (((res->stem.stemOpFlags >> 4) & 0xFu) != 0 &&
		     ((res->stem.stemOpFlags >> 4) & 0xFu) != 1u))
			break;
		parts = (uint8_t)((res->stem.depth >> 4) & 0xFu);
		if ((int)parts > 1) {
			cur = *res;
			for (parts = (uint8_t)(parts - 1u); (int)parts > 0; parts = (uint8_t)(parts - 1u)) {
				int subLen = IwnnBuildSubResult(state, &cur, &next, scoreRange);
				if (subLen < 0)
					return subLen;
				subLen = IwnnExtGetSubInfo(state, &next.stem, targetIdx, &dst[total],
							   (uint16_t)(maxBytes - 2 * total));
				if (subLen < 0)
					return subLen;
				total += subLen;
				cur = next;
			}
		}
		ret = total;
		break;
	default:
		return IWNN_MAKE_ERR(0x0E, 0x95);
	}
	return ret;
}

int IwnnSearchWordWithDic(struct IwnnClassState *state, struct IwnnSearchKey *key,
			  struct IwnnWordStem *stem, uint32_t dicType,
			  uint16_t dicIdx, uint16_t fnCode, uint8_t opFlag)
{
	switch (dicType) {
	case IWNN_DIC_TYPE_NORMAL:
	case IWNN_DIC_TYPE_YOSOKU:
	case IWNN_DIC_TYPE_TAN_KANJI:
	case IWNN_DIC_TYPE_DOCOMO_WEB:
	case IWNN_DIC_TYPE_EXT_DIC:
	case IWNN_DIC_TYPE_JIRITSU_EXT:
		return IwnnSearchRomDic(key, stem);
	case IWNN_DIC_TYPE_PROGRAM:
	case IWNN_DIC_TYPE_USER:
		return IwnnSearchExtDic(state, key, stem, opFlag, dicIdx);
	case IWNN_DIC_TYPE_GIJI:
		return IwnnSearchGijiDic(key, stem);
	case IWNN_DIC_TYPE_TAN_YOSOKU:
	case 0x00020003u:
	case IWNN_DIC_TYPE_COMPRESSED:
	case IWNN_DIC_TYPE_COMPRESSED_LEARN:
		return IwnnSearchLearnDic(state, key, stem, opFlag);
	case IWNN_DIC_TYPE_LEARN:
		return IwnnRamDicSearch(state, key, stem, dicIdx);
	case 0x000E0000u:
	case 0x000E0001u:
	{
		IwnnCustomDicFn fn = (IwnnCustomDicFn)(void *)stem->dicData;
		struct IwnnCustomDicParam param;
		int err;

		param.keyOrEnv = key;
		param.stemOrResult = stem;
		param.dicSet = key->dicSet;
		param.resultOrWord = NULL;
		param.wordInfo = NULL;
		param.stroke = NULL;
		param.string = NULL;
		param.strokeSize = 0;
		param.stringSize = 0;
		param.dicIdx = dicIdx;
		err = fn(state, (int)fnCode, &param);
		if (err < 0)
			return IWNN_MAKE_ERR(err, 0x90);
		return err;
	}
	default:
		return -0x71DC;
	}
}

int IwnnEnumInit(struct IwnnClassState *state, struct IwnnSearchKey *key,
		 int opFlag, uint8_t *outStatus)
{
	struct IwnnSearchCursor *cursors;
	struct IwnnDicSet *dicSet = key->dicSet;
	uint16_t i;
	int16_t j;
	int anyHit = 0;

	if (dicSet == NULL)
		return IWNN_MAKE_ERR(0x00, 0x23);

	cursors = (struct IwnnSearchCursor *)(key + 1);
	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		struct IwnnSearchCursor *cur = &cursors[i];
		const struct IwnnDicInfo *src = &dicSet->dic[i];

		cur->loc.range.score = 0;
		cur->loc.range.minScore = 0;
		cur->yomiInfo = 0;
		cur->dicMemType = 0;
		cur->dicData = NULL;
		cur->dicHandle = NULL;
		for (j = 0; j < 2; ++j)
			cur->addInfo[j] = NULL;
		cur->depth = 16;
		cur->entryOffset = 0;
		cur->matchPos = 0;
		cur->subOffset = 0;
		cur->wordId = 0;
		cur->curLen = 0;
		cur->stemOpFlags = 1;
		for (j = 0; j < 5; ++j)
			cur->cacheInfo[j] = 0;

		if (src->handle != NULL) {
			uint16_t freqHigh = src->dicFreq[0].high;
			if (freqHigh > 1000u)
				return IWNN_MAKE_ERR(0x2B, 0x23);
			cur->dicData = src->handle;
			cur->dicMemType = src->type;
			cur->dicHandle = (void *)(uintptr_t)src->size;
			for (j = 0; j < 2; ++j)
				cur->addInfo[j] = src->addInfo[j];
			cur->depth = 16;
			cur->stemOpFlags = 1;
			cur->loc.range.minScore = src->dicFreq[0].base;
			cur->yomiInfo = freqHigh;
			cur->stemInfo = (uint16_t)state->scoreTable->dicHigh[i];
			cur->dicScoreLow = (uint16_t)state->scoreTable->dicLow[i];
		}
	}

	if (key->reading == NULL)
		return IWNN_MAKE_ERR(0x01, 0x23);
	if (key->operation == 3u || key->operation == 4u) {
		if (key->readingLen > IWNN_MAX_YOMI_LEN)
			return IWNN_MAKE_ERR(0x06, 0x23);
	} else {
		if (key->readingLen > IWNN_MAX_YOMI_LEN)
			return IWNN_MAKE_ERR(0x06, 0x23);
	}
	if (key->operation == 2u && key->kanji == NULL)
		return IWNN_MAKE_ERR(0x0B, 0x23);
	if (key->kanji != NULL && sce_paf_wcslen((const wchar_t *)key->kanji) > IWNN_MAX_YOMI_LEN)
		return IWNN_MAKE_ERR(0x0C, 0x23);

	switch (key->operation) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
		if (key->mode > 2u)
			return IWNN_MAKE_ERR(0x0A, 0x23);
		break;
	default:
		return IWNN_MAKE_ERR(0x09, 0x23);
	}

	*outStatus = 1;
	for (j = 0; j < IWNN_MAX_DICS; ++j) {
		struct IwnnSearchCursor *cur = &cursors[j];
		uint32_t dicType;
		int err;

		state->activeDicMask[j] = 0;
		if (cur->dicData == NULL)
			continue;

		dicType = IwnnGetDicType(cur);
		switch (dicType) {
		case IWNN_DIC_TYPE_NORMAL:
		case IWNN_DIC_TYPE_YOSOKU:
		case IWNN_DIC_TYPE_TAN_KANJI:
		case IWNN_DIC_TYPE_DOCOMO_WEB:
		case IWNN_DIC_TYPE_EXT_DIC:
		case IWNN_DIC_TYPE_JIRITSU_EXT:
			err = IwnnSearchRomDic(key, cur);
			break;
		case IWNN_DIC_TYPE_PROGRAM:
		case IWNN_DIC_TYPE_USER:
			err = IwnnSearchExtDic(state, key, cur, (uint8_t)opFlag, (uint16_t)j);
			break;
		case IWNN_DIC_TYPE_GIJI:
			err = IwnnSearchGijiDic(key, cur);
			break;
		case IWNN_DIC_TYPE_TAN_YOSOKU:
		case 0x00020003u:
		case IWNN_DIC_TYPE_COMPRESSED:
		case IWNN_DIC_TYPE_COMPRESSED_LEARN:
			err = IwnnSearchLearnDic(state, key, cur, (uint8_t)opFlag);
			break;
		case IWNN_DIC_TYPE_LEARN:
			err = IwnnRamDicSearch(state, key, cur, (uint16_t)j);
			break;
		case 0x000E0000u:
		case 0x000E0001u:
		{
			IwnnCustomDicFn fn = (IwnnCustomDicFn)(void *)cur->dicData;
			struct IwnnCustomDicParam param;

			param.keyOrEnv = key;
			param.stemOrResult = cur;
			param.dicSet = key->dicSet;
			param.resultOrWord = NULL;
			param.wordInfo = NULL;
			param.stroke = NULL;
			param.string = NULL;
			param.strokeSize = 0;
			param.stringSize = 0;
			param.dicIdx = (uint16_t)j;
			err = fn(state, 1, &param);
			if (err < 0)
				return IWNN_MAKE_ERR(err, 0x90);
			break;
		}
		default:
			return IWNN_MAKE_ERR(0x0E, 0x3C);
		}
		if (err < 0)
			return err;
		if (err != 0) {
			anyHit = 1;
			*outStatus = 0;
		} else {
			if ((cur->stemOpFlags & 0xFu) == 3u && *outStatus == 1u)
				*outStatus = 0;
			cur->stemOpFlags = 3;
		}
	}
	return anyHit;
}

int IwnnFetchNextWord(struct IwnnClassState *state, struct IwnnSearchKey *key,
		      struct IwnnWordResult *outRes, uint8_t opFlag)
{
	struct IwnnSearchCursor *cursors = (struct IwnnSearchCursor *)(key + 1);
	struct IwnnWord initWord;
	struct IwnnWordResult candRes;
	uint16_t bestYomi[41];
	uint16_t tmpYomi[41];
	int bestLen = 0;
	int bestIdx = -1;
	int deferredExact = 0;
	int16_t j;
	int i;

	initWord.stem.dicMemType = 0;
	initWord.fzkFlagsLow = 0;
	initWord.stem.loc.wordPtr = NULL;
	initWord.stem.yomiInfo = 0;
	initWord.stem.stemInfo = 0;
	initWord.stem.dicScoreLow = 0;
	initWord.fzkYomiInfo = 0;
	initWord.fzkStemInfo = 0;
	initWord.fzkSubScore = 0;
	initWord.stem.dicData = NULL;
	initWord.stem.dicHandle = NULL;
	for (j = 0; j < 2; ++j)
		initWord.stem.addInfo[j] = NULL;
	initWord.stem.entryOffset = 0;
	initWord.stem.matchPos = 0;
	initWord.stem.subOffset = 0;
	initWord.stem.curLen = 0;
	initWord.stem.depth = 16;
	initWord.stem.stemOpFlags = 1;
	initWord.stem.wordId = 0;
	for (j = 0; j < 5; ++j)
		initWord.stem.cacheInfo[j] = 0;

	outRes->word = initWord;
	candRes.word = initWord;

	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		struct IwnnSearchCursor *cur = &cursors[i];
		uint32_t dicType;
		int candYomiLen;
		int err;

		if (cur->dicData == NULL)
			continue;
		if ((cur->stemOpFlags & 0xFu) == 3u || (cur->stemOpFlags & 0xFu) == 4u)
			continue;

		dicType = IwnnGetDicType(cur);
		if (dicType <= 6u || dicType == 0x50000u ||
		    dicType == 0xE0000u || dicType == 0xE0001u) {
			candRes.stem.loc.wordPtr = key->reading;
			candRes.stem.yomiInfo = key->readingLen;
		}

		if ((state->filter.mode & 2u) != 0 && key->mode == 0 &&
		    (key->dicSet->modeState & 3u) != 0) {
			const struct IwnnSearchCache *cache =
				(const struct IwnnSearchCache *)key->dicSet->dic[i].addDicHeader;
			if (cache != NULL && (cache->status & 2u) != 0 && key->operation == 1u) {
				err = IwnnSearchWordWithDic(state, key, cur, dicType, (uint16_t)i, 1u, opFlag);
				if (err < 0)
					return err;
			}
		}

		cur->stemOpFlags |= (uint8_t)(key->operation << 4);

		if (key->mode != 0) {
			err = IwnnCheckResultMatch(state, key->dicSet, cur, (int16_t)i,
						   &candRes.word);
			if (err < 0)
				return err;
			err = IwnnGetWordStrokeInternal(state, &candRes, tmpYomi, sizeof(tmpYomi));
			if (err <= 0)
				return (err == 0 || (err & 0x7F00) == 0x1400) ? IWNN_MAKE_ERR(0x1B, 0x24) : err;
			if (bestIdx == -1 || IwnnStrCmp(bestYomi, tmpYomi) > 0) {
				if (key->operation == 3u || key->operation == 4u)
					IwnnFinalizeResultHeader(&cur->searchLoc, 1, (uint16_t *)(void *)outRes);
				else
					IwnnFinalizeResultHeader(&cur->searchLoc, 0, (uint16_t *)(void *)outRes);
				outRes->word = candRes.word;
				state->curCandFlags = (state->activeDicMask[i] == 1u) ? 1u : 0u;
				bestIdx = i;
				IwnnStrCpy(bestYomi, tmpYomi);
			}
			continue;
		}

		if ((key->dicSet->modeState & 3u) != 0 &&
		    key->dicSet->dic[i].addDicHeader != NULL &&
		    (((const struct IwnnSearchCache *)key->dicSet->dic[i].addDicHeader)->status & 2u) != 0 &&
		    key->operation == 1u) {
			err = IwnnCheckResultMatch(state, key->dicSet, cur, (int16_t)i, &candRes.word);
			if (err < 0)
				return err;
			err = IwnnGetWordStrokeInternal(state, &candRes, tmpYomi, sizeof(tmpYomi));
			if (err <= 0)
				return (err == 0 || (err & 0x7F00) == 0x1400) ? IWNN_MAKE_ERR(0x1B, 0x24) : err;
			candYomiLen = 0;
			while (candYomiLen < (int)key->readingLen &&
			       key->reading[candYomiLen] == tmpYomi[candYomiLen]) {
				++candYomiLen;
			}
			err = IwnnSearchWordWithDic(state, key, cur, dicType, (uint16_t)i, 1u, opFlag);
			deferredExact = 1;
			if (err < 0)
				return err;
		} else {
			err = IwnnCheckResultMatch(state, key->dicSet, cur, (int16_t)i, &candRes.word);
			if (err < 0)
				return err;
			candYomiLen = (int)key->readingLen;
		}

		if (candYomiLen > bestLen ||
		    (candYomiLen == bestLen &&
		     (int16_t)candRes.stem.dicScoreLow > (int16_t)outRes->stem.dicScoreLow) ||
		    bestIdx == -1) {
			if (key->operation == 3u || key->operation == 4u)
				IwnnFinalizeResultHeader(&cur->searchLoc, 1, (uint16_t *)(void *)outRes);
			else
				IwnnFinalizeResultHeader(&cur->searchLoc, 0, (uint16_t *)(void *)outRes);
			outRes->word = candRes.word;
			state->curCandFlags = (state->activeDicMask[i] == 1u) ? 1u : 0u;
			bestLen = candYomiLen;
			bestIdx = i;
		}
	}

	if (bestIdx == -1)
		return 0;

	if (!deferredExact || (cursors[bestIdx].dicData != NULL && key->dicSet->dic[bestIdx].addDicHeader == NULL)) {
		struct IwnnSearchCursor *bestCur = &cursors[bestIdx];
		int err = IwnnSearchWordWithDic(state, key, bestCur, IwnnGetDicType(bestCur),
						(uint16_t)bestIdx, 2u, opFlag);
		if (err < 0)
			return err;
	}
	return 1;
}

int IwnnNextWordSearch(struct IwnnClassState *state, struct IwnnSearchKey *key,
		       struct IwnnWordResult *outRes, uint8_t opFlag)
{
	int16_t scoreRange[2];
	struct IwnnWordFilterItem item;
	struct IwnnWordResult current;
	struct IwnnWordResult next;
	uint16_t yomiStr[41];
	uint16_t candStr[41];
	uint16_t subStr[41];
	int remain = 1000000;

	for (;;) {
		uint32_t type;
		int16_t hit = (int16_t)IwnnFetchNextWord(state, key, outRes, opFlag);
		if (hit <= 0)
			return hit;
		if (--remain == 0)
			return 0;

		item.yomiLen = 0;
		if ((key->statusByte & 0x80u) == 0 && state->hdr.morphMode == 0) {
			uint16_t op = state->searchOpt.searchType;
			if (op == 1u || op == 2u || op == 3u) {
				int chars;
				item.yomiLen = (int16_t)IwnnGetWordStrokeInternal(state, outRes, yomiStr,
										 sizeof(yomiStr));
				if (item.yomiLen <= 0)
					return item.yomiLen;
				chars = IwnnCharStrLen(yomiStr);
				if (chars < state->searchOpt.opt.minLen || chars > state->searchOpt.opt.maxLen2)
					continue;
			}
		}
		if (state->filter.wordFilter == NULL)
			return hit;
		if (item.yomiLen == 0) {
			item.yomiLen = (int16_t)IwnnGetWordStrokeInternal(state, outRes, yomiStr, sizeof(yomiStr));
			if (item.yomiLen <= 0)
				return item.yomiLen;
		}
		item.candidateLen = (int16_t)IwnnGetWordCandidateInternal(state, outRes, candStr, 82);
		if (item.candidateLen <= 0)
			return item.candidateLen;
		type = IwnnGetDicType(&outRes->stem);
		if (outRes->stem.addInfo[0] != NULL || type == IWNN_DIC_TYPE_COMPRESSED ||
		    type == IWNN_DIC_TYPE_COMPRESSED_LEARN || type == 0xE0000u || type == 0xE0001u) {
			item.subInfoLen = IwnnGetWordSubInfo(state, outRes, -1, subStr, 82);
			if (item.subInfoLen < 0)
				return (int16_t)item.subInfoLen;
		} else {
			item.subInfoLen = 0;
			subStr[0] = 0;
		}
		item.key = key;
		item.yomi = yomiStr;
		item.candidate = candStr;
		item.subInfo = subStr;
		item.word = outRes;
		item.ctx = state->filter.wordCtx;
		if (!state->filter.wordFilter(state, &item))
			continue;

		/* A rejected continuation truncates the compound to its accepted prefix. */
		if ((((outRes->stem.stemOpFlags >> 4) & 0xFu) == 0 ||
		     ((outRes->stem.stemOpFlags >> 4) & 0xFu) == 1u) &&
		    (int)((outRes->stem.depth >> 4) & 0xFu) > 1) {
			int count = (int)((outRes->stem.depth >> 4) & 0xFu);
			uint8_t index;

			scoreRange[0] = 0;
			scoreRange[1] = 0;
			current = *outRes;
			for (index = 1; index < count; ++index) {
				hit = (int16_t)IwnnBuildSubResult(state, &current, &next, scoreRange);
				if (hit < 0)
					return hit;
				next.stem.loc.wordPtr = (uint16_t *)current.stem.loc.wordPtr +
							(current.stem.yomiInfo & 0x7Fu);
				item.yomiLen = (int16_t)IwnnGetWordStrokeInternal(state, &next, yomiStr,
										 sizeof(yomiStr));
				if (item.yomiLen <= 0)
					return item.yomiLen;
				item.candidateLen = (int16_t)IwnnGetWordCandidateInternal(state, &next, candStr, 82);
				if (item.candidateLen <= 0)
					return item.candidateLen;
				type = IwnnGetDicType(&next.stem);
				if (next.stem.addInfo[0] != NULL || type == IWNN_DIC_TYPE_COMPRESSED ||
				    type == IWNN_DIC_TYPE_COMPRESSED_LEARN || type == 0xE0000u ||
				    type == 0xE0001u) {
					item.subInfoLen = IwnnGetWordSubInfo(state, &next, -1, subStr, 82);
					if (item.subInfoLen < 0)
						return (int16_t)item.subInfoLen;
				} else {
					item.subInfoLen = 0;
					subStr[0] = 0;
				}
				item.key = key;
				item.yomi = yomiStr;
				item.candidate = candStr;
				item.subInfo = subStr;
				item.word = &next;
				item.ctx = state->filter.wordCtx;
				if (!state->filter.wordFilter(state, &item)) {
					outRes->stem.depth = (uint8_t)((index & 0xFu) << 4);
					break;
				}
				current = next;
			}
		}
		if (hit != 0)
			return hit;
	}
}

int ImeIwnnDeleteUserWord(struct IwnnClassWork *work, struct IwnnWordResult *wordResult)
{
	struct IwnnClassState *state = IwnnGetState(work);
	uint32_t dicType;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x2F);
	if (wordResult == NULL)
		return IWNN_MAKE_ERR(0x05, 0x2F);
	if (wordResult->stem.dicData == NULL)
		return IWNN_MAKE_ERR(0x0F, 0x2F);

	dicType = IwnnGetDicType(&wordResult->stem);
	switch (dicType) {
	case IWNN_DIC_TYPE_PROGRAM:
	case IWNN_DIC_TYPE_USER:
		if ((wordResult->wordIdx & 0xFu) == 2u && wordResult->stem.dicHandle != NULL)
			return IwnnExtDeleteWord(state, &wordResult->stem.searchLoc);
		return IWNN_MAKE_ERR(0x0E, 0x2F);
	case IWNN_DIC_TYPE_COMPRESSED:
	case IWNN_DIC_TYPE_COMPRESSED_LEARN:
		if ((wordResult->wordIdx & 0xFu) == 0 || (wordResult->wordIdx & 0xFu) == 2u)
			return IwnnRamDicDeleteWord(state, &wordResult->stem.searchLoc);
		return IWNN_MAKE_ERR(0x0E, 0x2F);
	case 0x000E0000u:
	case 0x000E0001u:
	{
		IwnnCustomDicFn fn = (IwnnCustomDicFn)(void *)wordResult->stem.dicData;
		struct IwnnCustomDicParam param;
		int err;

		param.keyOrEnv = NULL;
		param.stemOrResult = NULL;
		param.dicSet = NULL;
		param.resultOrWord = &wordResult->word;
		param.wordInfo = NULL;
		param.stroke = NULL;
		param.string = NULL;
		param.strokeSize = 0;
		param.stringSize = 0;
		param.dicIdx = 0;
		err = fn(state, 9, &param);
		return (err < 0) ? IWNN_MAKE_ERR(err, 0x90) : err;
	}
	default:
		return IWNN_MAKE_ERR(0x0E, 0x2F);
	}
}

#pragma control %push O=3
int ImeIwnnCreateUserDictionary(struct IwnnClassWork *work, void *mem, int dicType, int size)
{
	uint32_t *hdr = (uint32_t *)mem;
	uint32_t uSize = (uint32_t)size;
	uint32_t maxEntries;
	int8_t kind = (int8_t)dicType;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x29);
	if (mem == NULL)
		return IWNN_MAKE_ERR(0x0F, 0x29);

	if (kind == 1) {
		if (uSize < 0x74u)
			return IWNN_MAKE_ERR(0x13, 0x29);
		maxEntries = (uSize - 80u) / 36u;
	} else if (kind == 2) {
		if (uSize < 0x7Au)
			return IWNN_MAKE_ERR(0x13, 0x29);
		maxEntries = (uSize - 80u) / 42u;
	} else if (kind == 4) {
		if (uSize < 0xCCu)
			return IWNN_MAKE_ERR(0x13, 0x29);
		maxEntries = (uSize - 80u) / 124u;
	} else if (kind == 0) {
		if (uSize < 0xF9u)
			return IWNN_MAKE_ERR(0x13, 0x29);
		maxEntries = (uSize - 80u) / 169u;
	} else if (kind == 3) {
		if (uSize < 0x14Bu)
			return IWNN_MAKE_ERR(0x13, 0x29);
		maxEntries = (uSize - 80u) / 251u;
	} else {
		return IWNN_MAKE_ERR(0x16, 0x29);
	}

	if (maxEntries > 0x7FFFu)
		return IWNN_MAKE_ERR(0x13, 0x29);

	hdr[0] = 0;
	if (kind == 4)
		hdr[1] = IwnnSwap32(0x00040000u);
	else if (kind == 2 || kind == 3)
		hdr[1] = IwnnSwap32(0x00030000u);
	else
		hdr[1] = IwnnSwap32(0x00020000u);

	hdr[2] = (kind == 1 || kind == 2 || kind == 4)
		? IwnnSwap32(IWNN_DIC_TYPE_COMPRESSED)
		: IwnnSwap32(IWNN_DIC_TYPE_COMPRESSED_LEARN);
	hdr[5] = IwnnSwap32(0x50u);
	hdr[3] = IwnnSwap32(uSize - 72u);
	hdr[4] = IwnnSwap32(0x2Cu);
	hdr[6] = IwnnSwap32(0x50u);
	hdr[7] = 0;
	hdr[8] = IwnnSwap32(4u * maxEntries + 76u);
	hdr[9] = 0;
	hdr[10] = IwnnSwap32(maxEntries);
	hdr[11] = (kind == 1 || kind == 2 || kind == 4) ? IwnnSwap32(0x20u) : IwnnSwap32(0xA5u);
	hdr[12] = 0;
	hdr[13] = 0;
	if (kind == 4)
		hdr[14] = IwnnSwap32(4u * maxEntries + 38u * maxEntries + 76u);
	else if (kind == 3)
		hdr[14] = IwnnSwap32(4u * maxEntries + 165u * maxEntries + 76u);
	else
		hdr[14] = 0;
	hdr[15] = IwnnSwap32(0x48u);
	hdr[16] = IwnnSwap32(2u * maxEntries + 74u);
	hdr[17] = (kind == 2 || kind == 4) ? IwnnSwap32(36u * maxEntries + 76u) : 0u;
	((uint32_t *)(void *)((uint8_t *)mem + uSize - 4u))[0] = IwnnSwap32(IWNN_ROM_DIC_MAGIC);
	IwnnRamDicInitTables(hdr);
	hdr[0] = IwnnSwap32(IWNN_ROM_DIC_MAGIC);
	return 0;
}
#pragma control %pop O

#pragma control %push O=3
int ImeIwnnBeginEnumUserWords(struct IwnnClassWork *work, struct IwnnEnumState *enumState)
{
	struct IwnnClassState *state = IwnnGetState(work);
	struct IwnnSearchKey *key = (struct IwnnSearchKey *)(void *)enumState;
	struct IwnnDicSet *dicSet;
	uint8_t statusOut;
	int foundExt = 0;
	uint8_t i;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x2C);
	if (enumState == NULL)
		return IWNN_MAKE_ERR(0x0D, 0x2C);

	key->endByte = 0;
	key->statusByte = 0;
	key->hinsiFore = NULL;
	key->hinsiForeSize = 0;
	key->hinsiForeFlag = 0;
	key->hinsiBack = NULL;
	key->hinsiBackSize = 0;
	key->hinsiBackFlag = 0;
	key->gijiHinsi = NULL;
	key->extLen = 0;
	if (key->reading == NULL) {
		key->readingLen = 0;
		key->readingCharLen = 0;
	} else {
		key->readingLen = (uint16_t)sce_paf_wcslen((const wchar_t *)key->reading);
		key->readingCharLen = (uint16_t)IwnnCharStrLen(key->reading);
	}

	dicSet = key->dicSet;
	if (dicSet == NULL)
		return IWNN_MAKE_ERR(0x00, 0x23);

	dicSet->modeState = 0;
	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		struct IwnnDicInfo *d = &dicSet->dic[i];
		const uint32_t *hdr = (const uint32_t *)d->handle;
		uint32_t dicType;

		if (hdr == NULL || d->addDicHeader == NULL)
			continue;
		if (d->type == IWNN_DIC_MEM_ROM || d->type == IWNN_DIC_MEM_RAM)
			continue;
		dicType = (d->type == IWNN_DIC_MEM_EXTFILE) ? hdr[0] : IwnnSwap32(hdr[2]);
		switch (dicType) {
		case IWNN_DIC_TYPE_PROGRAM:
		case IWNN_DIC_TYPE_USER:
		{
			struct IwnnSearchCache *cache = (struct IwnnSearchCache *)dicSet->dic[i].addDicHeader;
			dicSet->modeState = 2;
			cache->status = 0;
			cache->stepCount = 0;
			cache = (struct IwnnSearchCache *)dicSet->dic[i].addDicHeader;
			cache->rangeIdx[0] = 0;
			cache->rangeIdx[1] = 0;
			if (key->reading == NULL) {
				dicSet->keywordBuf[0] = 0;
				dicSet->keywordBuf[1] = 0;
			} else {
				IwnnStrCpy(dicSet->keywordBuf, key->reading);
				dicSet = key->dicSet;
			}
			foundExt = 1;
			break;
		}
		default:
			break;
		}
	}

	if (!foundExt)
		key->charset = NULL;
	key->statusByte |= 0x80u;
	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		const struct IwnnDicInfo *d = &dicSet->dic[i];
		if (d->handle != NULL && d->dicFreq[0].base > d->dicFreq[0].high)
			return IWNN_MAKE_ERR(0x2B, 0x23);
	}
	return IwnnEnumInit(state, key, 0, &statusOut);
}
#pragma control %pop O

int ImeIwnnNextUserWord(struct IwnnClassWork *work, struct IwnnEnumState *enumState,
			struct IwnnWordResult *outResult)
{
	struct IwnnClassState *state = IwnnGetState(work);
	struct IwnnSearchKey *key = (struct IwnnSearchKey *)(void *)enumState;
	int (*cb)(void *work, void *item);
	int hit;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x2D);
	if (enumState == NULL)
		return IWNN_MAKE_ERR(0x0D, 0x2D);
	if (outResult == NULL)
		return IWNN_MAKE_ERR(0x05, 0x2D);

	cb = state->filter.charFilter;
	if (cb != NULL) {
		struct IwnnFilterPair cbParam;
		cbParam.ctx = state->filter.charCtx;
		do {
			hit = IwnnNextWordSearch(state, key, outResult, 0);
			if ((int16_t)hit <= 0)
				break;
			cbParam.res = outResult;
		} while (cb((void *)state, &cbParam) == 0);
		return hit;
	}
	return IwnnNextWordSearch(state, key, outResult, 0);
}

int IwnnLearnDicAddWord(struct IwnnClassState *state, struct IwnnLearnAddParam *wordParam,
			uint8_t opMode, uint8_t replaceFlag)
{
	struct IwnnCustomDicWordInfo info;
	struct IwnnCustomDicParam param;
	uint16_t i;

	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		void *handle = state->dicSet.dic[i].handle;
		uint8_t memType;
		const uint32_t *hdr = (const uint32_t *)handle;
		uint32_t dicType;
		int err;

		if (handle == NULL)
			continue;
		memType = state->dicSet.dic[i].type;
		if (memType != IWNN_DIC_MEM_ROM && memType != IWNN_DIC_MEM_RAM) {
			dicType = (memType == IWNN_DIC_MEM_EXTFILE) ? hdr[0] : IwnnSwap32(hdr[2]);
			if (dicType != 0xE0000u && dicType != 0xE0001u)
				continue;
		}
		info.yomiHinsi = wordParam->yomiHinsi;
		info.candHinsi = wordParam->candHinsi;
		info.opMode = opMode;
		info.replaceFlag = replaceFlag;
		param.keyOrEnv = NULL;
		param.stemOrResult = NULL;
		param.dicSet = &state->dicSet;
		param.resultOrWord = NULL;
		param.wordInfo = &info;
		param.stroke = wordParam->yomi;
		param.string = wordParam->cand;
		param.additional = wordParam->aux;
		param.strokeSize = wordParam->yomiLen;
		param.stringSize = wordParam->candLen;
		param.additionalSize = wordParam->auxLen;
		param.dicIdx = i;
		err = ((IwnnCustomDicFn)handle)(state, 8, &param);
		if (err < 0)
			return IWNN_MAKE_ERR(err, 0x90);
	}
	return 0;
}

int ImeIwnnAddUserWord(struct IwnnClassWork *work, struct IwnnWordInfo *wordInfo,
		       int mode, int overwrite)
{
	struct IwnnClassState *state = IwnnGetState(work);
	struct IwnnLearnAddParam addParam;
	uint8_t opMode = (uint8_t)mode;
	uint8_t ovrFlag = (uint8_t)overwrite;
	int yLen;
	int cLen;
	int aLen;
	int err;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x2E);
	if (state->dicSet.rHandle[0] == NULL)
		return IWNN_MAKE_ERR(0x08, 0x2E);
	if (wordInfo == NULL)
		return IWNN_MAKE_ERR(0x17, 0x2E);
	if (opMode != 0 && opMode != 1u && opMode != 2u)
		return IWNN_MAKE_ERR(0x0E, 0x2E);
	if ((int)ovrFlag > 1)
		return IWNN_MAKE_ERR(0x1A, 0x2E);

	yLen = (int)sce_paf_wcslen((const wchar_t *)wordInfo->stem);
	cLen = (int)sce_paf_wcslen((const wchar_t *)wordInfo->yomi);
	aLen = (int)sce_paf_wcslen((const wchar_t *)wordInfo->aux);
	if (opMode == 0) {
		if ((uint16_t)yLen == 0 || (uint16_t)yLen > IWNN_MAX_YOMI_LEN)
			return IWNN_MAKE_ERR(0x1E, 0x2E);
		if ((uint16_t)cLen == 0 || (uint16_t)cLen > IWNN_MAX_KOUHO_LEN)
			return IWNN_MAKE_ERR(0x1F, 0x2E);
		if ((uint16_t)aLen > IWNN_MAX_KOUHO_LEN)
			return IWNN_MAKE_ERR(0x38, 0x2E);
	} else {
		if ((uint16_t)yLen == 0 || (uint16_t)yLen > IWNN_MAX_YOMI_LEN)
			return IWNN_MAKE_ERR(0x1E, 0x2E);
		if ((uint16_t)cLen == 0 || (uint16_t)cLen > IWNN_MAX_KOUHO_LEN)
			return IWNN_MAKE_ERR(0x1F, 0x2E);
		if ((uint16_t)aLen > IWNN_MAX_KOUHO_LEN)
			return IWNN_MAKE_ERR(0x38, 0x2E);
	}

	IwnnStrCpy(addParam.yomi, wordInfo->stem);
	addParam.yomiLen = (uint8_t)yLen;
	IwnnStrCpy(addParam.cand, wordInfo->yomi);
	addParam.candLen = (uint8_t)cLen;
	IwnnStrCpy(addParam.aux, wordInfo->aux);
	addParam.auxLen = (uint8_t)aLen;

	if (wordInfo->stemAttr == 0xFFu) {
		uint16_t maxFront;
		uint16_t maxBack;

		if (wordInfo->stemYomiLen + wordInfo->fzkYomiLen != (uint16_t)yLen ||
		    wordInfo->fzkYomiLen != wordInfo->fzkCandLen) {
			return IWNN_MAKE_ERR(0x1E, 0x2E);
		}
		if (wordInfo->stemCandLen + wordInfo->fzkCandLen != (uint16_t)cLen)
			return IWNN_MAKE_ERR(0x1F, 0x2E);
		if (IwnnStrCmp(&wordInfo->stem[wordInfo->stemYomiLen],
			       &wordInfo->yomi[wordInfo->stemCandLen]) != 0) {
			return IWNN_MAKE_ERR(0x1E, 0x2E);
		}
		addParam.subInfo = wordInfo->subInfo;
		if (wordInfo->stemYomiLen == 0) {
			uint32_t fh = wordInfo->fzkHinsi;
			addParam.yomiHinsi = (uint16_t)(fh >> 16);
			addParam.stemHinsi = (uint16_t)fh;
			addParam.candHinsi = (uint16_t)fh;
		} else {
			uint32_t sh = wordInfo->stemHinsi;
			addParam.yomiHinsi = (uint16_t)(sh >> 16);
			addParam.stemHinsi = (uint16_t)sh;
			addParam.candHinsi = (uint16_t)sh;
			if (wordInfo->fzkYomiLen != 0)
				addParam.candHinsi = (uint16_t)wordInfo->fzkHinsi;
		}
		addParam.stemLen = (uint8_t)wordInfo->fzkYomiLen;
		IwnnRuleGetPosLimits((const uint8_t *)state->dicSet.rHandle[0], &maxFront, &maxBack);
		if (addParam.yomiHinsi == 0 || addParam.candHinsi == 0 || addParam.stemHinsi == 0 ||
		    maxFront < addParam.yomiHinsi || maxBack < addParam.candHinsi ||
		    maxBack < addParam.stemHinsi) {
			return IWNN_MAKE_ERR(0x15, 0x2E);
		}
	} else {
		uint8_t fPosId;
		uint8_t bPosId;

		addParam.subInfo = 0;
		switch (wordInfo->stemAttr) {
		case 0:
			fPosId = 6;
			bPosId = 7;
			break;
		case 1:
			fPosId = 8;
			bPosId = 9;
			break;
		case 2:
			fPosId = 10;
			bPosId = 11;
			break;
		case 3:
			fPosId = 12;
			bPosId = 13;
			break;
		default:
			return IWNN_MAKE_ERR(0x15, 0x2E);
		}
		addParam.yomiHinsi = (uint16_t)IwnnRuleGetPos(state->dicSet.rHandle[0], fPosId);
		addParam.candHinsi = (uint16_t)IwnnRuleGetPos(state->dicSet.rHandle[0], bPosId);
		addParam.stemHinsi = addParam.candHinsi;
		addParam.stemLen = 0;
	}
	if (addParam.yomiHinsi == 0 || addParam.candHinsi == 0)
		return IWNN_MAKE_ERR(0x22, 0x2E);

	if (opMode != 0) {
		if (opMode == 1u) {
			err = IwnnLearnAddWordEntry(state, &addParam, ovrFlag, 0, 1, 1);
			if (err < 0)
				return err;
		} else {
			err = IwnnLearnDicAddWord(state, &addParam, ovrFlag, 1u);
			if (err < 0)
				return err;
		}
	} else {
		err = IwnnLearnAddWordEntry(state, &addParam, 0, 0, 0, 0);
		if (err < 0)
			return err;
		err = IwnnLearnAddWordEntry(state, &addParam, ovrFlag, 0, 1, 1);
		if (err < 0) {
			if ((err & 0x7F00) == 0x1800)
				return 0;
			return err;
		}
	}

	if ((state->filter.mode & 1u) != 0)
		return 0;
	return IwnnLearnDicEvictOld(state, 40u, 0);
}

int ImeIwnnMountDictionary(struct IwnnClassWork *work, int ruleFlag, void *handle,
			   int dicFlag, int size)
{
	const uint32_t *hdr = (const uint32_t *)handle;
	const uint32_t *dataHdr;
	uint32_t magic;
	uint32_t version;
	uint32_t dicType;
	uint32_t dataSize;
	uint32_t hdrExtSize;
	uint32_t footerMagic;
	uint8_t rFlag = (uint8_t)ruleFlag;
	uint8_t dFlag = (uint8_t)dicFlag;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x30);
	if (handle == NULL)
		return IWNN_MAKE_ERR(0x0F, 0x30);
	if (dFlag > 1u)
		return IWNN_MAKE_ERR(0x1A, 0x30);
	if (rFlag != 0 && rFlag != 3u)
		return IWNN_MAKE_ERR(0x26, 0x30);
	if ((uint32_t)size <= 0x1Cu)
		return IWNN_MAKE_ERR(0x13, 0x30);

	if (rFlag == 3u) {
		const struct IwnnDicFileHandle *fh = (const struct IwnnDicFileHandle *)handle;
		if (fh->dicType != 6u && fh->dicType != 327680u)
			return IWNN_MAKE_ERR(0x26, 0x30);
		dataHdr = (const uint32_t *)fh->sections[0];
		if ((uint32_t)size != IwnnSwap32(dataHdr[3]) + IwnnSwap32(dataHdr[4]) + 28u)
			return IWNN_MAKE_ERR(0x13, 0x30);
		magic = IwnnSwap32(dataHdr[0]);
	} else {
		if ((uint32_t)size != IwnnSwap32(hdr[3]) + IwnnSwap32(hdr[4]) + 28u)
			return IWNN_MAKE_ERR(0x13, 0x30);
		dataHdr = hdr;
		magic = IwnnSwap32(hdr[0]);
	}

	if (magic != IWNN_ROM_DIC_MAGIC)
		return IWNN_MAKE_ERR(0x10, 0x28);

	version = IwnnSwap32(dataHdr[1]);
	if (version != 0x10000u && version != 0x20000u && version != 0x20001u &&
	    version != 0x30000u && version != 0x40000u) {
		return IWNN_MAKE_ERR(0x10, 0x28);
	}

	dicType = IwnnSwap32(dataHdr[2]);
	dataSize = IwnnSwap32(dataHdr[3]);
	hdrExtSize = IwnnSwap32(dataHdr[4]);
	if (IwnnSwap32(dataHdr[5]) > 0x50u || IwnnSwap32(dataHdr[6]) > 0x50u)
		return IWNN_MAKE_ERR(0x10, 0x28);

	if (rFlag == 3u) {
		uint32_t rawFooter;
		if (IwnnExtDicReadRaw((struct IwnnDicFileHandle *)handle,
				      dataSize + hdrExtSize + 24u, 4u, &rawFooter) < 0)
			return IWNN_MAKE_ERR(0x10, 0x28);
		footerMagic = IwnnSwap32(rawFooter);
	} else {
		footerMagic = IwnnReadBe32((const uint8_t *)dataHdr + dataSize + hdrExtSize + 24u);
	}
	if (footerMagic != IWNN_ROM_DIC_MAGIC)
		return IWNN_MAKE_ERR(0x10, 0x28);

	switch (dicType) {
	case IWNN_DIC_TYPE_NORMAL:
	case IWNN_DIC_TYPE_YOSOKU:
		if (version != 0x20000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return 0;
	case IWNN_DIC_TYPE_TAN_KANJI:
		if (version != 0x20000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return 0;
	case IWNN_DIC_TYPE_DOCOMO_WEB:
		if (version != 0x20000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return 0;
	case IWNN_DIC_TYPE_EXT_DIC:
		if (version != 0x20000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return 0;
	case IWNN_DIC_TYPE_JIRITSU_EXT:
		if (version != 0x20000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return 0;
	case IWNN_DIC_TYPE_PROGRAM:
		if (version != 0x20000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return 0;
	case IWNN_DIC_TYPE_TAN_YOSOKU:
	case IWNN_DIC_TYPE_USER:
		if (version != 0x20000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return 0;
	case IWNN_DIC_TYPE_GIJI:
	case IWNN_DIC_TYPE_LEARN:
		if (version != 0x10000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return 0;
	case IWNN_DIC_TYPE_RULE:
		if (version != 0x20001u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return 0;
	case 0x00020003u:
		if (version != 0x20000u && version != 0x30000u && version != 0x40000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return 0;
	case IWNN_DIC_TYPE_COMPRESSED:
		if (version != 0x20000u && version != 0x30000u && version != 0x40000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return IwnnRamDicVerifyAndRepair(IwnnGetState(work), (uint8_t *)handle, dFlag);
	case IWNN_DIC_TYPE_COMPRESSED_LEARN:
		if (version != 0x20000u && version != 0x30000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return IwnnRamDicVerifyAndRepair(IwnnGetState(work), (uint8_t *)handle, dFlag);
	default:
		return IWNN_MAKE_ERR(0x0E, 0x28);
	}
}

int IwnnEnumSameDicWords(struct IwnnClassState *state, struct IwnnWordResult *baseRes,
			 struct IwnnLearnAddParam *wordParam, uint8_t opMode, uint8_t replaceFlag,
			 uint8_t checkFlag)
{
	struct IwnnCustomDicWordInfo info;
	struct IwnnCustomDicParam param;
	uint16_t i;
	int err = 0;

	info.yomiHinsi = wordParam->yomiHinsi;
	info.candHinsi = wordParam->candHinsi;
	info.opMode = opMode;
	info.replaceFlag = replaceFlag;
	param.keyOrEnv = NULL;
	param.stemOrResult = NULL;
	param.dicSet = &state->dicSet;
	param.resultOrWord = &baseRes->word;
	param.wordInfo = &info;
	param.stroke = wordParam->yomi;
	param.string = wordParam->cand;
	param.additional = wordParam->aux;
	param.strokeSize = wordParam->yomiLen;
	param.stringSize = wordParam->candLen;
	param.additionalSize = wordParam->auxLen;
	param.dicIdx = 0;

	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		void *handle = state->dicSet.dic[i].handle;
		uint8_t memType;
		const uint32_t *hdr = (const uint32_t *)handle;
		uint32_t dicType;

		if (handle == NULL)
			continue;
		memType = state->dicSet.dic[i].type;
		if (memType == IWNN_DIC_MEM_ROM)
			dicType = 0x000E0000u;
		else if (memType == IWNN_DIC_MEM_RAM)
			dicType = 0x000E0001u;
		else if (memType == IWNN_DIC_MEM_EXTFILE)
			dicType = hdr[0];
		else
			dicType = IwnnSwap32(hdr[2]);

		switch (dicType) {
		case IWNN_DIC_TYPE_PROGRAM:
		case IWNN_DIC_TYPE_USER:
			if (checkFlag != 0)
				err = IwnnExtAddWord(state, &baseRes->stem, wordParam, i);
			if (err < 0)
				return err;
			break;
		case 0x000E0000u:
		case 0x000E0001u:
			param.dicIdx = i;
			err = ((IwnnCustomDicFn)handle)(state, 6, &param);
			if (err < 0)
				return IWNN_MAKE_ERR(err, 0x90);
			break;
		default:
			if (err < 0)
				return err;
			break;
		}
	}
	return err;
}

int IwnnResetDicCaches(struct IwnnClassState *state)
{
	uint16_t i;
	int ret = 0;

	if (state == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x3A);
	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		void *handle = state->dicSet.dic[i].handle;
		uint8_t memType;
		const uint32_t *hdr = (const uint32_t *)handle;
		uint32_t dicType;

		if (handle == NULL || state->dicSet.dic[i].size == 0)
			continue;
		memType = state->dicSet.dic[i].type;
		if (memType != IWNN_DIC_MEM_ROM && memType != IWNN_DIC_MEM_RAM) {
			dicType = (memType == IWNN_DIC_MEM_EXTFILE) ? hdr[0] : IwnnSwap32(hdr[2]);
			if (dicType == 6u || dicType == 327680u)
				ret = IwnnExtClearCache(state, handle,
							(void *)(uintptr_t)state->dicSet.dic[i].size);
		}
		if (ret < 0)
			break;
	}
	return ret;
}

int ImeIwnnCalcExtHeaderSize(struct IwnnClassWork *work, struct ImeIwnnFileHandle *fh)
{
	uint32_t dicTypeRaw;
	uint32_t dicType;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x9B);
	if (fh == NULL)
		return IWNN_MAKE_ERR(0x3B, 0x9B);
	if (ImeIwnnFileSeek(fh, 8, 0) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9B);
	if (ImeIwnnFileRead(fh, &dicTypeRaw, 4) == 0)
		return IWNN_MAKE_ERR(0x3D, 0x9B);
	dicType = IwnnSwap32(dicTypeRaw);
	switch (dicType) {
	case IWNN_DIC_TYPE_PROGRAM:
	case IWNN_DIC_TYPE_USER:
		return IwnnExtDicMeasureHeader(work, dicType, fh);
	default:
		return IWNN_MAKE_ERR(0x26, 0x9B);
	}
}

int ImeIwnnInitExtFileHandle(struct IwnnClassWork *work, struct IwnnDicFileHandle *handle,
			     struct ImeIwnnFileHandle *fh, void *hdrBuf, int hdrSize)
{
	uint32_t headerTypeBe;
	uint32_t confirmTypeBe;
	uint32_t dicType;
	int needed;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x9C);
	if (fh == NULL)
		return IWNN_MAKE_ERR(0x3B, 0x9C);
	if (handle == NULL || hdrBuf == NULL)
		return IWNN_MAKE_ERR(0x3E, 0x9C);
	if (ImeIwnnFileSeek(fh, 8, 0) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9B);
	if (ImeIwnnFileRead(fh, &headerTypeBe, 4) == 0)
		return IWNN_MAKE_ERR(0x3D, 0x9B);
	dicType = IwnnSwap32(headerTypeBe);
	switch (dicType) {
	case IWNN_DIC_TYPE_PROGRAM:
	case IWNN_DIC_TYPE_USER:
		needed = IwnnExtDicMeasureHeader(work, dicType, fh);
		break;
	default:
		needed = IWNN_MAKE_ERR(0x26, 0x9B);
		break;
	}
	if (needed < 0)
		return needed;
	if ((uint32_t)hdrSize < (uint32_t)needed)
		return IWNN_MAKE_ERR(0x2C, 0x9C);
	if (ImeIwnnFileSeek(fh, 8, 0) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9C);
	if (ImeIwnnFileRead(fh, &confirmTypeBe, 4) == 0)
		return IWNN_MAKE_ERR(0x3D, 0x9C);
	dicType = IwnnSwap32(confirmTypeBe);
	switch (dicType) {
	case IWNN_DIC_TYPE_PROGRAM:
	case IWNN_DIC_TYPE_USER:
		return IwnnExtDicLoadSections(work, handle, dicType, fh, hdrBuf, (uint32_t)hdrSize);
	default:
		return IWNN_MAKE_ERR(0x26, 0x9C);
	}
}
