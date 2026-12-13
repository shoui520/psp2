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
	for (i = 0; i < 2; ++i) {
		cursor->freq[i].base = 0;
		cursor->freq[i].high = 0;
	}
	cursor->entryOffset = 0;
	cursor->depth = 16;
	cursor->matchPos = 0;
	cursor->subOffset = 0;
	cursor->wordId = 0;
	cursor->curLen = 0;
	cursor->stemOpFlags = 1;
	cursor->addHeader = NULL;
	for (i = 0; i < 4; ++i)
		cursor->entryData[i] = 0;
	return 1;
}

int IwnnResetSearchKey(struct IwnnSearchKey *key)
{
	key->operation = 0;
	key->mode = 0;
	key->condReserve = 0;
	key->dicSet = NULL;
	key->hinsiFore = NULL;
	key->hinsiForeSize = 0;
	key->hinsiForeFlag = 0;
	key->hinsiBack = NULL;
	key->hinsiBackSize = 0;
	key->hinsiBackFlag = 0;
	key->gijiHinsi = NULL;
	key->extLen = 0;
	key->yomiReserve = 0;
	key->reading = NULL;
	key->readingLen = 0;
	key->readingCharLen = 0;
	key->kanji = NULL;
	key->charset = NULL;
	key->endByte = 0;
	key->statusByte = 0;
	key->tailPad = 0;
	return 1;
}

int IwnnResetWordResult(struct IwnnWordResult *res)
{
	int16_t i;

	res->stem.dicMemType = 0;
	res->stem.curLen = 0;
	res->stem.depth = 16;
	res->stem.stemOpFlags = 1;
	res->wordIdx = 0;
	res->stem.loc.range.score = 0;
	res->stem.loc.range.minScore = 0;
	res->stem.yomiInfo = 0;
	res->stem.stemInfo = 0;
	res->fzkFlags = 0;
	res->fzkScore = 0;
	res->fzkYomiInfo = 0;
	res->stem.dicData = NULL;
	res->stem.dicHandle = NULL;
	res->stem.addHeader = NULL;
	for (i = 0; i < 2; ++i) {
		res->stem.freq[i].base = 0;
		res->stem.freq[i].high = 0;
	}
	res->stem.entryOffset = 0;
	res->stem.matchPos = 0;
	res->stem.subOffset = 0;
	res->stem.wordId = 0;
	for (i = 0; i < 4; ++i)
		res->stem.entryData[i] = 0;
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
	info->unused[0] = 0;
	info->unused[1] = 0;
	info->handle = NULL;
	info->size = 0;
	info->fileData = NULL;
	info->dicAttrWord = 0;
	for (i = 0; i < 3; ++i) {
		info->dicFreq[i].base = 0;
		info->dicFreq[i].high = 0;
	}
	info->addDicHeader = NULL;
	return 1;
}

int IwnnCopyDicInfo(struct IwnnDicInfo *dst, const struct IwnnDicInfo *src, int16_t freqIdx)
{
	dst->type = src->type;
	dst->handle = src->handle;
	dst->size = src->size;
	dst->fileData = src->fileData;
	dst->dicAttrWord = src->dicAttrWord;
	dst->dicFreq[0] = src->dicFreq[freqIdx];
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

void IwnnFinalizeResultHeader(struct IwnnWordStem *stem, uint8_t isFzk, uint16_t *outHeader)
{
	uint32_t dicType;
	uint16_t tag = 0x1000u;

	if (stem->dicData == NULL)
		return;
	dicType = IwnnGetDicType(stem);
	if (dicType == 3u || dicType == 0x20002u || dicType == 0x20003u)
		tag = 0x2000u;
	else if (dicType == IWNN_DIC_TYPE_COMPRESSED)
		tag = 0x3000u;
	else if (dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN)
		tag = 0x4000u;
	else if (dicType == 0xE0000u || dicType == 0xE0001u)
		tag = 0x5000u;

	if (isFzk == 1)
		tag |= 0x50u;
	*outHeader = tag;
}

int IwnnGetWordStrokeInternal(struct IwnnClassState *state, struct IwnnWordResult *res,
			      uint16_t *dst, uint16_t maxBytes)
{
	struct IwnnWordStem *stem = &res->stem;
	uint32_t dicType;
	uint8_t opMode;

	if (stem->dicData == NULL)
		return IWNN_MAKE_ERR(0x1B, 0x2A);

	dicType = IwnnGetDicType(stem);
	opMode = stem->stemOpFlags >> 4;

	if (dicType <= 5u) {
		if (opMode != 0) {
			int err = IwnnRomGetStroke(stem, dst, maxBytes);
			return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2A) : err;
		}
		if (stem->loc.wordPtr == NULL)
			return IWNN_MAKE_ERR(0x1B, 0x2A);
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
	}
	if (dicType == 6u || dicType == 0x50000u) {
		if (opMode != 0) {
			int err = IwnnExtGetStroke(stem, dst, maxBytes);
			return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2A) : err;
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
	}
	if (dicType == 0x10000u) {
		int err = IwnnGijiGetStroke(stem, dst, maxBytes);
		return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2A) : err;
	}
	if (dicType == 0x40000u) {
		int err = IwnnRomDicGetStroke(stem, dst, maxBytes);
		return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2A) : err;
	}
	if (dicType == 0x20002u || dicType == 0x20003u ||
	    dicType == IWNN_DIC_TYPE_COMPRESSED || dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
		int err = IwnnUserDicGetStroke(state, stem, dst, maxBytes);
		return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2A) : err;
	}
	if (dicType > 0xE0001u)
		return IWNN_MAKE_ERR(0x0E, 0x2A);

	{
		IwnnCustomDicFn fn = (IwnnCustomDicFn)(void *)stem->dicData;
		struct IwnnCustomDicParam param;
		int err;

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
		return err;
	}
}

int IwnnGetWordCandidateInternal(struct IwnnClassState *state, struct IwnnWordResult *res,
				 uint16_t *dst, uint16_t maxBytes)
{
	struct IwnnWordStem *stem = &res->stem;
	uint32_t dicType;
	uint8_t opMode;

	if (stem->dicData == NULL)
		return IWNN_MAKE_ERR(0x1B, 0x2B);

	dicType = IwnnGetDicType(stem);
	opMode = stem->stemOpFlags >> 4;

	if (dicType <= 5u) {
		if (opMode != 3u) {
			int err = IwnnRomGetCand(stem, dst, maxBytes);
			return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2B) : err;
		}
		{
			uint16_t len = stem->yomiInfo & 0x7Fu;
			if (maxBytes < 2u * (len + 1u))
				return IWNN_MAKE_ERR(0x14, 0x2B);
			sce_paf_wcsncpy((wchar_t *)dst, (const wchar_t *)stem->loc.wordPtr, len);
			dst[len] = 0;
			return (int16_t)len;
		}
	}
	if (dicType == 6u || dicType == 0x50000u) {
		if (opMode != 3u) {
			int err = IwnnExtGetCand(stem, dst, maxBytes);
			return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2B) : err;
		}
		{
			uint16_t len = stem->yomiInfo & 0x7Fu;
			if (maxBytes < 2u * (len + 1u))
				return IWNN_MAKE_ERR(0x14, 0x2B);
			sce_paf_wcsncpy((wchar_t *)dst, (const wchar_t *)stem->loc.wordPtr, len);
			dst[len] = 0;
			return (int16_t)len;
		}
	}
	if (dicType == 0x10000u) {
		int err = IwnnGijiGetCand(stem, dst, maxBytes);
		return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2B) : err;
	}
	if (dicType == 0x40000u) {
		int err = IwnnRomDicGetCand(stem, dst, maxBytes);
		return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2B) : err;
	}
	if (dicType == 0x20002u || dicType == 0x20003u ||
	    dicType == IWNN_DIC_TYPE_COMPRESSED || dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
		int err = IwnnUserDicGetCand(state, stem, dst, maxBytes);
		return (err == 0) ? IWNN_MAKE_ERR(0x1B, 0x2B) : err;
	}
	if (dicType > 0xE0001u)
		return IWNN_MAKE_ERR(0x0E, 0x2B);

	{
		IwnnCustomDicFn fn = (IwnnCustomDicFn)(void *)stem->dicData;
		struct IwnnCustomDicParam param;
		int err;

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
		return err;
	}
}

int IwnnCheckResultMatch(struct IwnnClassState *state, struct IwnnDicSet *dicSet,
			 struct IwnnWordStem *stem, int16_t dicIdx, struct IwnnWordResult *result)
{
	uint32_t dicType;
	struct IwnnCustomDicParam param;
	int err;

	if ((stem->stemOpFlags & 0xFu) == 3u)
		return 0;
	if (stem->dicData == NULL)
		return -0x71DB;

	dicType = IwnnGetDicType(stem);
	if (dicType <= 5u)
		return IwnnRomSetStemAttr(stem, &result->stem);
	if (dicType == 0x10000u)
		return IwnnGijiSetStemAttr(stem, result);
	if (dicType == 0x40000u)
		return IwnnRomDicSetStemAttr(stem, result);
	if (dicType == 6u || dicType == 0x50000u)
		return IwnnExtSetStemAttr(stem, &result->stem);
	if (dicType == 0x20002u || dicType == 0x20003u ||
	    dicType == IWNN_DIC_TYPE_COMPRESSED || dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN)
		return IwnnRamDicStepCursor(state, stem, result);
	if (dicType < 0xE0000u || dicType > 0xE0001u)
		return -0x71DB;

	param.keyOrEnv = NULL;
	param.stemOrResult = stem;
	param.dicSet = dicSet;
	param.resultOrWord = &result->stem;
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
}

int IwnnBuildSubResult(struct IwnnClassState *state, struct IwnnWordResult *src,
		       struct IwnnWordResult *dst, void *extra)
{
	uint8_t flags;
	uint32_t dicType;
	int ok;

	if (src->stem.dicData == NULL)
		return -0x64DA;
	flags = src->stem.depth;
	if ((uint32_t)(flags & 0xFu) + 1u >= (uint32_t)(flags >> 4))
		return -0x64DA;

	dst->fzkFlagsLow = 0;
	dst->stem.loc.wordPtr = NULL;
	dst->stem.yomiInfo = 0;
	dst->stem.stemInfo = 0;
	dst->stem.dicScoreLow = 0;
	dst->fzkYomiInfo = 0;
	dst->fzkStemInfo = 0;
	dst->fzkSubScore = 0;
	IwnnCopyStemData(&dst->stem, &src->stem);
	dst->stem.depth = (uint8_t)((flags & 0xF0u) | ((flags + 1u) & 0xFu));

	dicType = IwnnGetDicType(&src->stem);
	if (dicType == 0x50000u || dicType == 6u)
		ok = IwnnExtGetSubWordAttr(&dst->stem.dicData, &dst->stem, (const int16_t *)extra);
	else
		ok = IwnnRamDicLookupAt(state, (const uint32_t *const *)&dst->stem.dicData, dst,
					(const uint16_t *)extra);
	if (ok != 1)
		return -0x64DA;
	IwnnFinalizeResultHeader(&dst->stem, 0, (uint16_t *)(void *)dst);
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
	uint8_t parts;
	int len;
	int total;

	if (res->stem.dicData == NULL)
		return IWNN_MAKE_ERR(0x1B, 0x95);
	scoreRange[1] = 0;
	scoreRange[0] = 0;
	targetIdx = (idx != -1) ? (uint8_t)idx : 0;
	dicType = IwnnGetDicType(&res->stem);

	if (dicType <= 0xDFFFFu) {
		if (dicType == 0x40000u) {
			if (idx == -1 &&
			    (IwnnSwap32(((const uint32_t *)res->stem.addInfo[0])[9]) & 0x80u) == 0)
				return 0;
			return IwnnProgDicGetSubInfo(state, &res->stem, targetIdx, dst,
						     (uint32_t)maxBytes);
		}
		if (dicType != 0x50000u && dicType != 6u)
			return IWNN_MAKE_ERR(0x0E, 0x95);
		if (idx == -1 &&
		    (IwnnSwap32(((const uint32_t *)res->stem.addInfo[0])[9]) & 0x80u) == 0)
			return 0;
		len = IwnnExtGetSubInfo(state, &res->stem, targetIdx, dst, (uint32_t)maxBytes);
		if (len < 0)
			return len;
		total = (int)sce_paf_wcslen((const wchar_t *)dst);
		if (idx == -1 || res->fzkFlags != 0 ||
		    ((res->stem.stemOpFlags >> 4) != 0 && (res->stem.stemOpFlags >> 4) != 1u))
			return len;
		parts = res->stem.depth >> 4;
		if (parts > 1u) {
			cur = *res;
			for (parts = (uint8_t)(parts - 1u); parts != 0; parts = (uint8_t)(parts - 1u)) {
				len = IwnnBuildSubResult(state, &cur, &next, scoreRange);
				if (len < 0)
					return len;
				len = IwnnExtGetSubInfo(state, &next.stem, targetIdx, &dst[total],
							(uint16_t)(maxBytes - 2 * total));
				if (len < 0)
					return len;
				total += len;
				cur = next;
			}
		}
		return total;
	}

	if (dicType <= 0xE0001u) {
		IwnnCustomDicFn fn = (IwnnCustomDicFn)(void *)res->stem.dicData;
		struct IwnnCustomDicParam param;

		param.keyOrEnv = NULL;
		param.stemOrResult = NULL;
		param.dicSet = NULL;
		param.resultOrWord = &res->stem;
		param.wordInfo = NULL;
		param.stroke = NULL;
		param.string = NULL;
		param.additional = dst;
		param.strokeSize = 0;
		param.stringSize = 0;
		param.additionalSize = (uint32_t)maxBytes;
		param.dicIdx = targetIdx;
		len = fn(state, 10, &param);
		if (len < 0)
			return IWNN_MAKE_ERR(len, 0x90);
		return len;
	}
	if (dicType != IWNN_DIC_TYPE_COMPRESSED && dicType != IWNN_DIC_TYPE_COMPRESSED_LEARN)
		return IWNN_MAKE_ERR(0x0E, 0x95);

	if (targetIdx != 0)
		return 0;
	len = IwnnLearnDicGetYomi(state, &res->stem, 0, dst, (uint32_t)maxBytes);
	if (len < 0)
		return len;
	total = (int)sce_paf_wcslen((const wchar_t *)dst);
	if (idx == -1 || res->fzkFlags != 0 || (res->stem.stemOpFlags >> 4) != 0)
		return len;
	parts = res->stem.depth >> 4;
	if (parts > 1u) {
		cur = *res;
		for (parts = (uint8_t)(parts - 1u); parts != 0; parts = (uint8_t)(parts - 1u)) {
			len = IwnnBuildSubResult(state, &cur, &next, scoreRange);
			if (len < 0)
				return len;
			len = IwnnLearnDicGetYomi(state, &next.stem, 0, &dst[total],
						  (uint16_t)(maxBytes - 2 * total));
			if (len < 0)
				return len;
			total += len;
			cur = next;
		}
	}
	return total;
}

int IwnnSearchWordWithDic(struct IwnnClassState *state, struct IwnnSearchKey *key,
			  struct IwnnWordStem *stem, uint32_t dicType,
			  uint16_t dicIdx, uint16_t fnCode, uint8_t opFlag)
{
	if (dicType <= 0x40000u) {
		if (dicType <= 0x20001u) {
			if (dicType <= 6u) {
				if (dicType == 6u)
					return IwnnSearchExtDic(state, key, stem, opFlag, dicIdx);
				return IwnnSearchRomDic(key, stem);
			}
			if (dicType == 0x10000u)
				return IwnnSearchGijiDic(key, stem);
			return -0x71DC;
		}
		if (dicType <= 0x20003u)
			return IwnnSearchLearnDic(state, key, stem, opFlag);
		if (dicType == 0x40000u)
			return IwnnRamDicSearch(state, key, stem);
		return -0x71DC;
	}
	if (dicType > 0xE0001u) {
		if (dicType == IWNN_DIC_TYPE_COMPRESSED || dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN)
			return IwnnSearchLearnDic(state, key, stem, opFlag);
		return -0x71DC;
	}
	if (dicType == 0x50000u)
		return IwnnSearchExtDic(state, key, stem, opFlag, dicIdx);
	if (dicType <= 0xDFFFFu)
		return -0x71DC;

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
}

int IwnnEnumInit(struct IwnnClassState *state, struct IwnnSearchKey *key,
		 int opFlag, uint8_t *outStatus)
{
	struct IwnnSearchCursor *cursors;
	struct IwnnDicSet *dicSet = key->dicSet;
	uint16_t i;
	int anyHit = 0;

	if (dicSet == NULL)
		return IWNN_MAKE_ERR(0x00, 0x23);
	if (key->reading == NULL || key->readingLen > IWNN_MAX_YOMI_LEN)
		return (key->reading == NULL) ? IWNN_MAKE_ERR(0x01, 0x23) : IWNN_MAKE_ERR(0x06, 0x23);
	if (key->operation == 2u && key->kanji == NULL)
		return IWNN_MAKE_ERR(0x0B, 0x23);
	if (key->kanji != NULL && sce_paf_wcslen((const wchar_t *)key->kanji) > IWNN_MAX_YOMI_LEN)
		return IWNN_MAKE_ERR(0x0C, 0x23);
	if (key->operation > 4u || (key->mode > 2u))
		return (key->operation > 4u) ? IWNN_MAKE_ERR(0x09, 0x23) : IWNN_MAKE_ERR(0x0A, 0x23);

	cursors = (struct IwnnSearchCursor *)(key + 1);
	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		struct IwnnSearchCursor *cur = &cursors[i];
		const struct IwnnDicInfo *src = &dicSet->dic[i];

		IwnnResetSearchCursor(cur);
		cur->loc.range.score = i;
		if (src->handle != NULL) {
			if (src->limit > 1000u)
				return IWNN_MAKE_ERR(0x2B, 0x23);
			cur->dicData = src->handle;
			cur->dicMemType = src->type;
			cur->dicHandle = (void *)(uintptr_t)src->size;
			cur->freq[0] = src->dicFreq[0];
			cur->freq[1] = src->dicFreq[1];
			cur->depth = 16;
			cur->stemOpFlags = 1;
			cur->loc.range.minScore = src->limit;
			cur->yomiInfo = src->dicFreq[0].high;
			cur->stemInfo = state->scoreTable->dicHigh[i];
			cur->dicScoreLow = state->scoreTable->dicLow[i];
		}
	}

	*outStatus = 1;
	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		struct IwnnSearchCursor *cur = &cursors[i];
		uint32_t dicType;
		int err;

		state->activeDicMask[i] = 0;
		if (cur->dicData == NULL)
			continue;

		dicType = IwnnGetDicType(cur);
		if (dicType == 0x000E0000u || dicType == 0x000E0001u || dicType > 0xE0001u) {
			IwnnCustomDicFn fn = (IwnnCustomDicFn)cur->dicData;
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
			param.dicIdx = i;
			err = fn(state, 1, &param);
			if (err < 0)
				return IWNN_MAKE_ERR(err, 0x90);
		} else {
			err = IwnnSearchWordWithDic(state, key, cur, dicType, i, 1u, (uint8_t)opFlag);
			if (err < 0)
				return err;
		}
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
	struct IwnnWordResult candRes;
	uint16_t bestYomi[41];
	uint16_t tmpYomi[41];
	uint16_t bestLen = 0;
	int bestIdx = -1;
	int anyFound = 0;
	int deferredExact = 0;
	uint16_t i;

	IwnnResetWordResult(outRes);
	IwnnResetWordResult(&candRes);

	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		struct IwnnSearchCursor *cur = &cursors[i];
		uint32_t dicType;
		uint16_t candYomiLen;
		int err;

		if (cur->dicData == NULL)
			continue;
		if ((cur->stemOpFlags & 0xFu) == 3u || (cur->stemOpFlags & 0xFu) == 4u)
			continue;

		dicType = IwnnGetDicType(cur);
		cur->stemOpFlags |= (uint8_t)(key->operation << 4);

		if (key->mode != 0) {
			err = IwnnCheckResultMatch(state, key->dicSet, cur, (int16_t)i,
						   &candRes);
			if (err < 0)
				return err;
			err = IwnnGetWordStrokeInternal(state, &candRes, tmpYomi, sizeof(tmpYomi));
			if (err <= 0)
				return (err == 0 || (err & 0x7F00) == 0x1400) ? IWNN_MAKE_ERR(0x1B, 0x24) : err;
			if (bestIdx == -1 || IwnnStrCmp(bestYomi, tmpYomi) > 0) {
				int isFzk = (key->operation == 3u || key->operation == 4u);
				IwnnFinalizeResultHeader(cur, isFzk, (uint16_t *)(void *)outRes);
				outRes->stem = candRes.stem;
				state->curCandFlags = state->activeDicMask[i] ? 1 : 0;
				bestIdx = i;
				IwnnStrCpy(bestYomi, tmpYomi);
				anyFound = err;
			}
			continue;
		}

		err = IwnnCheckResultMatch(state, key->dicSet, cur, (int16_t)i,
					   &candRes);
		if (err < 0)
			return err;

		candYomiLen = key->readingLen;
		if ((key->dicSet->dic[i].limit != 0) && (state->filter.mode & 2u) != 0 && key->operation == 1u) {
			deferredExact = 1;
			err = IwnnSearchWordWithDic(state, key, cur, dicType, i, 1u, opFlag);
			if (err < 0)
				return err;
		}
		if (candYomiLen > bestLen ||
		    (candYomiLen == bestLen && (int16_t)candRes.stem.loc.range.score > (int16_t)outRes->stem.loc.range.score) ||
		    bestIdx == -1) {
			int isFzk = (key->operation == 3u || key->operation == 4u);
			IwnnFinalizeResultHeader(cur, isFzk, (uint16_t *)(void *)outRes);
			outRes->stem = candRes.stem;
			state->curCandFlags = state->activeDicMask[i] ? 1 : 0;
			bestLen = candYomiLen;
			bestIdx = i;
		}
		anyFound = 1;
	}

	if (bestIdx == -1)
		return anyFound;

	if (!deferredExact || (cursors[bestIdx].dicData != NULL && key->dicSet->dic[bestIdx].addDicHeader == NULL)) {
		struct IwnnSearchCursor *bestCur = &cursors[bestIdx];
		int err = IwnnSearchWordWithDic(state, key, bestCur, IwnnGetDicType(bestCur),
						(uint16_t)bestIdx, 2u, opFlag);
		if (err < 0)
			return err;
	}
	return 1;
}

static inline int IwnnPrepareWordFilter(struct IwnnClassState *state, struct IwnnSearchKey *key,
				      struct IwnnWordResult *word, struct IwnnWordFilterItem *item,
				      uint16_t *yomi, uint16_t *candidate, uint16_t *subInfo)
{
	uint32_t type;

	item->candidateLen = (int16_t)IwnnGetWordCandidateInternal(state, word, candidate, 82);
	if (item->candidateLen <= 0)
		return item->candidateLen;
	type = IwnnGetDicType(&word->stem);
	if (word->stem.addInfo[0] != NULL || type == IWNN_DIC_TYPE_COMPRESSED ||
	    type == IWNN_DIC_TYPE_COMPRESSED_LEARN || type == 0xE0000u || type == 0xE0001u) {
		item->subInfoLen = IwnnGetWordSubInfo(state, word, -1, subInfo, 82);
		if (item->subInfoLen < 0)
			return (int16_t)item->subInfoLen;
	} else {
		item->subInfoLen = 0;
		subInfo[0] = 0;
	}
	item->key = key;
	item->yomi = yomi;
	item->candidate = candidate;
	item->subInfo = subInfo;
	item->word = word;
	item->ctx = state->filter.wordCtx;
	return 1;
}

int IwnnNextWordSearch(struct IwnnClassState *state, struct IwnnSearchKey *key,
		       struct IwnnWordResult *outRes, uint8_t opFlag)
{
	uint16_t candStr[41];
	uint16_t yomiStr[41];
	uint16_t subStr[41];
	struct IwnnWordFilterItem item;
	int remain = 1000000;

	for (;;) {
		int err;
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
		err = IwnnPrepareWordFilter(state, key, outRes, &item, yomiStr, candStr, subStr);
		if (err <= 0)
			return err;
		if (!state->filter.wordFilter(state, &item))
			continue;

		/* A rejected continuation truncates the compound to its accepted prefix. */
		if ((outRes->stem.stemOpFlags >> 4) <= 1 && (outRes->stem.depth >> 4) > 1) {
			int count = outRes->stem.depth >> 4;
			int16_t scoreRange[2] = { 0, 0 };
			struct IwnnWordResult current = *outRes;
			uint8_t index;

			for (index = 1; index < count; ++index) {
				struct IwnnWordResult next;
				hit = (int16_t)IwnnBuildSubResult(state, &current, &next, scoreRange);
				if (hit < 0)
					return hit;
				next.stem.loc.wordPtr = (uint16_t *)current.stem.loc.wordPtr +
							(current.stem.yomiInfo & 0x7Fu);
				item.yomiLen = (int16_t)IwnnGetWordStrokeInternal(state, &next, yomiStr,
										 sizeof(yomiStr));
				if (item.yomiLen <= 0)
					return item.yomiLen;
				err = IwnnPrepareWordFilter(state, key, &next, &item, yomiStr, candStr, subStr);
				if (err <= 0)
					return err;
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
	if (dicType == 5u || dicType == 327680u) {
		if ((wordResult->wordIdx & 0xFu) == 2u && wordResult->stem.dicHandle != NULL)
			return IwnnExtDeleteWord(state, &wordResult->stem);
		return IWNN_MAKE_ERR(0x0E, 0x2F);
	}
	if (dicType == IWNN_DIC_TYPE_COMPRESSED || dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
		uint32_t lo = wordResult->wordIdx & 0xFu;
		if (lo == 0 || lo == 2u)
			return IwnnRamDicDeleteWord(state, wordResult);
		return IWNN_MAKE_ERR(0x0E, 0x2F);
	}
	if (dicType <= 0xE0001u) {
		IwnnCustomDicFn fn = (IwnnCustomDicFn)wordResult->stem.dicData;
		struct IwnnCustomDicParam param;
		int err;

		param.keyOrEnv = NULL;
		param.stemOrResult = NULL;
		param.dicSet = NULL;
		param.resultOrWord = &wordResult->stem;
		param.wordInfo = NULL;
		param.stroke = NULL;
		param.string = NULL;
		param.strokeSize = 0;
		param.stringSize = 0;
		param.dicIdx = 0;
		err = fn(state, 9, &param);
		return (err < 0) ? IWNN_MAKE_ERR(err, 0x90) : err;
	}
	return IWNN_MAKE_ERR(0x0E, 0x2F);
}

int ImeIwnnCreateUserDictionary(struct IwnnClassWork *work, void *mem, int dicType, int size)
{
	uint32_t *hdr = (uint32_t *)mem;
	uint32_t uSize = (uint32_t)size;
	uint32_t maxEntries;
	uint32_t i;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x29);
	if (mem == NULL)
		return IWNN_MAKE_ERR(0x0F, 0x29);

	switch (dicType) {
	case 0:
		if (uSize < 0xF9u)
			return IWNN_MAKE_ERR(0x13, 0x29);
		maxEntries = (uSize - 80u) / 169u;
		break;
	case 1:
		if (uSize < 0x74u)
			return IWNN_MAKE_ERR(0x13, 0x29);
		maxEntries = (uSize - 80u) / 36u;
		break;
	case 2:
		if (uSize < 0x7Au)
			return IWNN_MAKE_ERR(0x13, 0x29);
		maxEntries = (uSize - 80u) / 42u;
		break;
	case 3:
		if (uSize < 0x14Bu)
			return IWNN_MAKE_ERR(0x13, 0x29);
		maxEntries = (uSize - 80u) / 251u;
		break;
	case 4:
		if (uSize < 0xCCu)
			return IWNN_MAKE_ERR(0x13, 0x29);
		maxEntries = (uSize - 80u) / 124u;
		break;
	default:
		return IWNN_MAKE_ERR(0x16, 0x29);
	}

	if (maxEntries > 0x7FFFu)
		return IWNN_MAKE_ERR(0x13, 0x29);

	for (i = 0; i < 18u; ++i)
		hdr[i] = 0;

	if (dicType == 4)
		hdr[1] = 0x400u;
	else if (dicType == 2 || dicType == 3)
		hdr[1] = 0x300u;
	else
		hdr[1] = 0x200u;

	hdr[2] = (dicType == 1 || dicType == 2 || dicType == 4) ? 0x280u : 0x380u;
	hdr[3] = IwnnSwap32(uSize - 72u);
	hdr[4] = 0x2C000000u;
	hdr[5] = 0x50000000u;
	hdr[6] = 0x50000000u;
	hdr[7] = 0;
	hdr[8] = IwnnSwap32(4u * maxEntries + 76u);
	hdr[9] = 0;
	hdr[10] = IwnnSwap32(maxEntries);
	hdr[11] = (dicType == 1 || dicType == 2 || dicType == 4) ? 0x20000000u : 0xA5000000u;
	hdr[14] = (dicType == 4) ? IwnnSwap32(42u * maxEntries + 76u)
				 : ((dicType == 3) ? IwnnSwap32(169u * maxEntries + 76u) : 0u);
	hdr[15] = 0x48000000u;
	hdr[16] = IwnnSwap32(2u * maxEntries + 74u);
	hdr[17] = (dicType == 2 || dicType == 4) ? IwnnSwap32(36u * maxEntries + 76u) : 0u;
	((uint32_t *)(void *)((uint8_t *)mem + uSize - 4u))[0] = IWNN_USER_DIC_MAGIC;
	IwnnRamDicInitTables(hdr);
	hdr[0] = IWNN_USER_DIC_MAGIC;
	return 0;
}

int ImeIwnnBeginEnumUserWords(struct IwnnClassWork *work, struct IwnnEnumState *enumState)
{
	struct IwnnClassState *state = IwnnGetState(work);
	struct IwnnSearchKey *key = (struct IwnnSearchKey *)(void *)enumState;
	struct IwnnDicSet *dicSet;
	uint8_t statusOut = 0;
	int foundExt = 0;
	uint16_t i;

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
	if (key->reading != NULL) {
		key->readingLen = (uint16_t)sce_paf_wcslen((const wchar_t *)key->reading);
		key->readingCharLen = (uint16_t)IwnnCharStrLen(key->reading);
	} else {
		key->readingLen = 0;
		key->readingCharLen = 0;
	}

	dicSet = key->dicSet;
	if (dicSet == NULL)
		return IWNN_MAKE_ERR(0x00, 0x2C);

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
		if (dicType == 6u || dicType == 327680u) {
			struct IwnnSearchCache *cache = (struct IwnnSearchCache *)d->addDicHeader;
			dicSet->modeState = 2;
			cache->status = 0;
			cache->stepCount = 0;
			cache->rangeIdx[0] = 0;
			cache->rangeIdx[1] = 0;
			if (key->reading != NULL)
				IwnnStrCpy(dicSet->keywordBuf, key->reading);
			else
				dicSet->keywordBuf[0] = 0;
			foundExt = 1;
		}
	}

	if (!foundExt)
		key->charset = NULL;
	key->statusByte |= 0x80u;
	for (i = 0; i < IWNN_MAX_DICS; ++i) {
		const struct IwnnDicInfo *d = &dicSet->dic[i];
		if (d->handle != NULL && d->dicFreq[0].base > d->dicFreq[0].high)
			return IWNN_MAKE_ERR(0x2B, 0x2C);
	}
	return IwnnEnumInit(state, key, 0, &statusOut);
}

int ImeIwnnNextUserWord(struct IwnnClassWork *work, struct IwnnEnumState *enumState,
			struct IwnnWordResult *outResult)
{
	struct IwnnClassState *state = IwnnGetState(work);
	struct IwnnSearchKey *key = (struct IwnnSearchKey *)(void *)enumState;
	int hit;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x2D);
	if (enumState == NULL)
		return IWNN_MAKE_ERR(0x0D, 0x2D);
	if (outResult == NULL)
		return IWNN_MAKE_ERR(0x05, 0x2D);

	if (state->filter.charFilter != NULL) {
		struct IwnnFilterPair cbParam;
		cbParam.ctx = state->filter.charCtx;
		do {
			hit = IwnnNextWordSearch(state, key, outResult, 0);
			if ((int16_t)hit <= 0)
				break;
			cbParam.res = outResult;
		} while (state->filter.charFilter((void *)state, &cbParam) == 0);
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
		uint8_t memType = state->dicSet.dic[i].type;
		const uint32_t *hdr = (const uint32_t *)handle;
		uint32_t dicType;
		int err;

		if (handle == NULL)
			continue;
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
	size_t yLen;
	size_t cLen;
	size_t aLen;
	const uint16_t *auxSrc;
	int err;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x2E);
	if (state->dicSet.rHandle[0] == NULL)
		return IWNN_MAKE_ERR(0x08, 0x2E);
	if (wordInfo == NULL)
		return IWNN_MAKE_ERR(0x17, 0x2E);
	if ((uint32_t)mode > 2u)
		return IWNN_MAKE_ERR(0x0E, 0x2E);
	if ((uint32_t)overwrite > 1u)
		return IWNN_MAKE_ERR(0x1A, 0x2E);

	sce_paf_memset(&addParam, 0, sizeof(addParam));
	yLen = sce_paf_wcslen((const wchar_t *)wordInfo->yomi);
	cLen = sce_paf_wcslen((const wchar_t *)wordInfo->stem);
	auxSrc = &wordInfo->stem[83]; /* 254B total IwnnWordInfo -> aux string follows yomi */
	(void)auxSrc;
	if (yLen == 0 || yLen > IWNN_MAX_YOMI_LEN)
		return IWNN_MAKE_ERR(0x1E, 0x2E);
	if (cLen == 0 || cLen > IWNN_MAX_KOUHO_LEN)
		return IWNN_MAKE_ERR(0x1F, 0x2E);

	aLen = 0;
	IwnnStrCpy(addParam.yomi, wordInfo->yomi);
	IwnnStrCpy(addParam.cand, wordInfo->stem);
	addParam.yomiLen = (uint8_t)yLen;
	addParam.candLen = (uint8_t)cLen;
	addParam.auxLen = (uint8_t)aLen;

	{
		const uint16_t *ruleDic = (const uint16_t *)state->dicSet.rHandle[0];
		uint8_t fPosId;
		uint8_t bPosId;

		if (wordInfo->stemAttr == 0) {
			fPosId = 6;
			bPosId = 7;
		} else if (wordInfo->stemAttr == 1u) {
			fPosId = 8;
			bPosId = 9;
		} else if (wordInfo->stemAttr == 2u) {
			fPosId = 10;
			bPosId = 11;
		} else if (wordInfo->stemAttr == 3u) {
			fPosId = 12;
			bPosId = 13;
		} else {
			return IWNN_MAKE_ERR(0x15, 0x2E);
		}
		addParam.yomiHinsi = (uint16_t)IwnnRuleGetPos(ruleDic, fPosId);
		addParam.candHinsi = (uint16_t)IwnnRuleGetPos(ruleDic, bPosId);
		addParam.stemHinsi = addParam.yomiHinsi;
	}
	if (addParam.yomiHinsi == 0 || addParam.candHinsi == 0)
		return IWNN_MAKE_ERR(0x22, 0x2E);

	if (mode != 0) {
		err = (mode == 1)
			? IwnnLearnAddWordEntry(state, &addParam, (uint8_t)overwrite, 0, 1, 1)
			: IwnnLearnDicAddWord(state, &addParam, (uint8_t)overwrite, 1u);
		if (err < 0)
			return err;
	} else {
		err = IwnnLearnAddWordEntry(state, &addParam, 0, 0, 0, 0);
		if (err < 0)
			return err;
		err = IwnnLearnAddWordEntry(state, &addParam, (uint8_t)overwrite, 0, 1, 1);
		if (err < 0)
			return err;
		err = IwnnLearnDicAddWord(state, &addParam, (uint8_t)overwrite, 1u);
		if (err < 0 && (err & 0x7F00) != 0x1800)
			return err;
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

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x30);
	if (handle == NULL)
		return IWNN_MAKE_ERR(0x0F, 0x30);
	if ((uint32_t)dicFlag > 1u)
		return IWNN_MAKE_ERR(0x1A, 0x30);
	if (ruleFlag != 0 && ruleFlag != 3)
		return IWNN_MAKE_ERR(0x26, 0x30);
	if ((uint32_t)size <= 0x1Cu)
		return IWNN_MAKE_ERR(0x13, 0x30);

	if (ruleFlag == 3) {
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

	if (ruleFlag == 3) {
		uint32_t rawFooter = 0;
		if (IwnnExtDicReadRaw((struct IwnnDicFileHandle *)handle,
				      dataSize + hdrExtSize + 24u, 4u, &rawFooter) < 0)
			return IWNN_MAKE_ERR(0x10, 0x28);
		footerMagic = IwnnSwap32(rawFooter);
	} else {
		footerMagic = IwnnReadBe32((const uint8_t *)dataHdr + dataSize + hdrExtSize + 24u);
	}
	if (footerMagic != IWNN_ROM_DIC_MAGIC)
		return IWNN_MAKE_ERR(0x10, 0x28);

	if (dicType == 0x10000u || dicType == 0x40000u)
		return (version == 0x10000u) ? 0 : IWNN_MAKE_ERR(0x10, 0x28);
	if (dicType == 0xF0000u)
		return (version == 0x20001u) ? 0 : IWNN_MAKE_ERR(0x10, 0x28);
	if (dicType <= 6u || dicType == 0x20002u || dicType == 0x50000u)
		return (version == 0x20000u) ? 0 : IWNN_MAKE_ERR(0x10, 0x28);
	if (dicType == IWNN_DIC_TYPE_COMPRESSED) {
		if (version != 0x20000u && version != 0x30000u && version != 0x40000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return IwnnRamDicVerifyAndRepair(IwnnGetState(work), (uint8_t *)handle, dicFlag);
	}
	if (dicType == IWNN_DIC_TYPE_COMPRESSED_LEARN) {
		if (version != 0x20000u && version != 0x30000u)
			return IWNN_MAKE_ERR(0x10, 0x28);
		return IwnnRamDicVerifyAndRepair(IwnnGetState(work), (uint8_t *)handle, dicFlag);
	}
	return IWNN_MAKE_ERR(0x0E, 0x28);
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
	param.resultOrWord = &baseRes->stem;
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
		uint8_t memType = state->dicSet.dic[i].type;
		const uint32_t *hdr = (const uint32_t *)handle;
		uint32_t dicType;

		if (handle == NULL)
			continue;
		if (memType != IWNN_DIC_MEM_ROM && memType != IWNN_DIC_MEM_RAM) {
			dicType = (memType == IWNN_DIC_MEM_EXTFILE) ? hdr[0] : IwnnSwap32(hdr[2]);
			if (dicType == 6u || dicType == 327680u) {
				if (checkFlag != 0)
					err = IwnnExtAddWord(state, &baseRes->stem, wordParam, i);
				if (err < 0)
					return err;
				continue;
			}
			if (dicType > 0xE0001u)
				continue;
		}
		param.dicIdx = i;
		err = ((IwnnCustomDicFn)handle)(state, 6, &param);
		if (err < 0)
			return IWNN_MAKE_ERR(err, 0x90);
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
		uint8_t memType = state->dicSet.dic[i].type;
		const uint32_t *hdr = (const uint32_t *)handle;
		uint32_t dicType;

		if (handle == NULL || state->dicSet.dic[i].size == 0)
			continue;
		if (memType == IWNN_DIC_MEM_ROM || memType == IWNN_DIC_MEM_RAM)
			continue;
		dicType = (memType == IWNN_DIC_MEM_EXTFILE) ? hdr[0] : IwnnSwap32(hdr[2]);
		if (dicType == 6u || dicType == 327680u)
			ret = IwnnExtClearCache(state, handle, (void *)(uintptr_t)state->dicSet.dic[i].size);
	}
	return ret;
}

int ImeIwnnCalcExtHeaderSize(struct IwnnClassWork *work, struct ImeIwnnFileHandle *fh)
{
	uint32_t dicTypeRaw = 0;
	uint32_t dicType;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x9B);
	if (fh == NULL)
		return IWNN_MAKE_ERR(0x3B, 0x9B);
	if (ImeIwnnFileSeek(fh, 8) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9B);
	if (ImeIwnnFileRead(fh, &dicTypeRaw, 4) == 0)
		return IWNN_MAKE_ERR(0x3D, 0x9B);
	dicType = IwnnSwap32(dicTypeRaw);
	if (dicType != 6u && dicType != 327680u)
		return IWNN_MAKE_ERR(0x26, 0x9B);
	return IwnnExtDicMeasureHeader(0, dicType, fh);
}

int ImeIwnnInitExtFileHandle(struct IwnnClassWork *work, struct IwnnDicFileHandle *handle,
			     struct ImeIwnnFileHandle *fh, void *hdrBuf, int hdrSize)
{
	uint32_t headerTypeBe = 0;
	uint32_t confirmTypeBe = 0;
	uint32_t dicType;
	int needed;

	if (work == NULL)
		return IWNN_MAKE_ERR(0x2E, 0x9C);
	if (fh == NULL)
		return IWNN_MAKE_ERR(0x3B, 0x9C);
	if (handle == NULL || hdrBuf == NULL)
		return IWNN_MAKE_ERR(0x3E, 0x9C);
	if (ImeIwnnFileSeek(fh, 8) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9B);
	if (ImeIwnnFileRead(fh, &headerTypeBe, 4) == 0)
		return IWNN_MAKE_ERR(0x3D, 0x9B);
	dicType = IwnnSwap32(headerTypeBe);
	if (dicType != 6u && dicType != 327680u)
		return IWNN_MAKE_ERR(0x26, 0x9B);
	needed = IwnnExtDicMeasureHeader(0, dicType, fh);
	if (needed < 0)
		return needed;
	if (hdrSize < needed)
		return IWNN_MAKE_ERR(0x2C, 0x9C);
	if (ImeIwnnFileSeek(fh, 8) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9C);
	if (ImeIwnnFileRead(fh, &confirmTypeBe, 4) == 0)
		return IWNN_MAKE_ERR(0x3D, 0x9C);
	dicType = IwnnSwap32(confirmTypeBe);
	if (dicType != 6u && dicType != 327680u)
		return IWNN_MAKE_ERR(0x26, 0x9C);
	return IwnnExtDicLoadSections(0, handle, fh, dicType, hdrBuf, (uint32_t)hdrSize);
}
