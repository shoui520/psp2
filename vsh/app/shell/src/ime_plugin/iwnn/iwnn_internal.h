#ifndef IME_PLUGIN_IWNN_IWNN_INTERNAL_H
#define IME_PLUGIN_IWNN_IWNN_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <std/string.h>

#include "../framework/ime_iwnn_c_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Omron iWnn error constructor: high byte 0x80|reason, low byte funcId. */
#define IWNN_MAKE_ERR(reason, func) ((int16_t)(0x8000u | (((uint16_t)(reason) & 0x7Fu) << 8) | ((uint16_t)(func) & 0xFFu)))

static inline uint16_t IwnnReadBe16(const void *p)
{
	const uint8_t *b = (const uint8_t *)p;
	return (uint16_t)(((uint16_t)b[0] << 8) | b[1]);
}

static inline uint32_t IwnnReadBe32(const void *p)
{
	const uint8_t *b = (const uint8_t *)p;
	return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
	       ((uint32_t)b[2] << 8) | (uint32_t)b[3];
}

static inline uint32_t IwnnSwap32(uint32_t v)
{
	return __builtin_rev(v);
}

static inline uint16_t IwnnSwap16(uint16_t v)
{
	return (uint16_t)((v >> 8) | (v << 8));
}

/* Result flag masks stored in IwnnWordResult::wordIdx / yomiLen / stemLen. */
#define IWNN_MAX_DICS		12
#define IWNN_MAX_YOMI_LEN	40
#define IWNN_MAX_KOUHO_LEN	40
#define IWNN_MAX_CAND_DEDUP	100
#define IWNN_MAX_HIST_RESULTS	50
#define IWNN_MAX_CLAUSE_RESULTS	40
#define IWNN_MAX_PHRASE_RESULTS	2

#define IWNN_DIC_MEM_INTERNAL	0
#define IWNN_DIC_MEM_ROM	1
#define IWNN_DIC_MEM_RAM	2
#define IWNN_DIC_MEM_EXTFILE	3
#define IWNN_DIC_MEM_EXTBUF	4

#define IWNN_DIC_TYPE_NORMAL		0x00000000u
#define IWNN_DIC_TYPE_YOSOKU		0x00000001u
#define IWNN_DIC_TYPE_TAN_KANJI		0x00000002u
#define IWNN_DIC_TYPE_DOCOMO_WEB	0x00000003u
#define IWNN_DIC_TYPE_EXT_DIC		0x00000004u
#define IWNN_DIC_TYPE_JIRITSU_EXT	0x00000005u
#define IWNN_DIC_TYPE_PROGRAM		0x00000006u
#define IWNN_DIC_TYPE_GIJI		0x00010000u
#define IWNN_DIC_TYPE_AI_YOSOKU		0x00020000u
#define IWNN_DIC_TYPE_YOSOKU_T		0x00020001u
#define IWNN_DIC_TYPE_TAN_YOSOKU	0x00020002u
#define IWNN_DIC_TYPE_LEARN		0x00040000u
#define IWNN_DIC_TYPE_USER		0x00050000u
#define IWNN_DIC_TYPE_RULE		0x000F0000u
#define IWNN_DIC_TYPE_COMPRESSED	0x80020000u
#define IWNN_DIC_TYPE_COMPRESSED_LEARN	0x80030000u

#define IWNN_SEARCH_COND_NORMAL		0
#define IWNN_SEARCH_COND_TAIL		1
#define IWNN_SEARCH_COND_NO_OPT		2
#define IWNN_SEARCH_COND_FULL		3
#define IWNN_SEARCH_COND_EXACT		4

#define IWNN_SEARCH_OP_NORMAL		0
#define IWNN_SEARCH_OP_PREFIX		1
#define IWNN_SEARCH_OP_PARTIAL		2
#define IWNN_SEARCH_OP_REVERSE		3

struct IwnnWordAttr {
	uint16_t score;
	uint16_t hinsi;
	uint32_t relation;
};

struct IwnnSearchKey {
	uint8_t operation;       /* +0x00 */
	uint8_t mode;            /* +0x01 */
	uint16_t condReserve;    /* +0x02 */
	struct IwnnDicSet *dicSet; /* +0x04 */
	void *hinsiFore;         /* +0x08 */
	uint16_t hinsiForeSize;  /* +0x0C */
	uint16_t hinsiForeFlag;  /* +0x0E */
	void *hinsiBack;         /* +0x10 */
	uint16_t hinsiBackSize;  /* +0x14 */
	uint16_t hinsiBackFlag;  /* +0x16 */
	void *gijiHinsi;         /* +0x18 */
	uint16_t extLen;         /* +0x1C */
	uint16_t yomiReserve;    /* +0x1E */
	uint16_t *reading;       /* +0x20 */
	uint16_t readingLen;     /* +0x24 */
	uint16_t readingCharLen; /* +0x26 */
	uint16_t *kanji;         /* +0x28 */
	void *charset;           /* +0x2C */
	uint8_t endByte;         /* +0x30 */
	uint8_t statusByte;      /* +0x31 */
	uint16_t tailPad;        /* +0x32 */
};

struct IwnnSearchCacheSlot {
	uint32_t candBest;
	uint32_t candStart;
	uint32_t candEnd;
	const uint8_t *trieStart;
	const uint8_t *trieNext;
	uint16_t prefixPos;
	uint16_t slotPad;
};

struct IwnnSearchCache {
	uint8_t status;
	uint8_t stepCount;
	uint16_t rangeIdx[41];
	struct IwnnSearchCacheSlot slots[50];
};

/* Each search cursor is a 72-byte NJ_WORD (struct IwnnWordStem). */
#define IwnnSearchCursor IwnnWordStem

struct IwnnLearnSlot {
	uint32_t stemHash;
	uint32_t yomiHash;
};

struct IwnnLearnEntry {
	uint16_t entryFlags;
	uint16_t posAttr;
	uint8_t yomiLen;
	uint8_t stemLen;
	uint16_t entryFlagsPad;
	uint16_t yomi[41];
	uint16_t stem[41];
	uint32_t stemAttr;
	uint32_t tailAttr[2];
	uint16_t auxWords[2];
	uint16_t tailAux[38];
};

struct IwnnLearnAddParam {
	uint16_t yomiHinsi;
	uint16_t candHinsi;
	uint8_t yomiLen;
	uint8_t candLen;
	uint8_t auxLen;
	uint8_t entryAttrAlign;
	uint16_t yomi[41];
	uint16_t cand[41];
	uint16_t aux[42];
	uint32_t subInfo;
	uint16_t stemHinsi;
	uint8_t stemLen;
	uint8_t stemPad;
};

/* the queue entry IwnnLearnReadQueueMeta last decoded */
struct IwnnLearnQueueMeta {
	uint16_t wordIdx;
	uint8_t typeFlags;
	uint8_t alignPad;
	uint16_t foreHinsi;
	uint16_t backHinsi;
	uint8_t yomiCharLen;
	uint8_t candCharLen;
	uint8_t yomiByteLen;
	uint8_t candByteLen;
	uint8_t maskFlag;
	uint8_t metaPad;
};

struct IwnnLearnWork {
	uint8_t compressScratch[772];
	struct IwnnLearnQueueMeta slot;
	uint16_t slotStrBuf[41];
	uint16_t slotMaskBuf[42];
	struct IwnnLearnEntry recent[5];
	struct IwnnLearnEntry scratchEntry;
	uint8_t ringHead;
	uint8_t ringCount;
	uint16_t ringPad;
	struct IwnnLearnSlot activeSlots[IWNN_MAX_DICS];
};

struct IwnnAssocCursorSlot {
	struct IwnnSearchKey key;
	struct IwnnSearchCursor cursors[IWNN_MAX_DICS];
};

struct IwnnAssocBranchInfo {
	struct IwnnAssocCursorSlot *cursorSlot;
	struct IwnnWordResult candidates[6];
	uint8_t candIdx;
	uint8_t activeFlag;
	uint8_t branchPad[2];
};

struct IwnnStemBeamEntry {
	uint16_t posAndFlags;
	uint16_t lenAndState;
	int16_t score;
};

struct IwnnAssocHeader {
	uint16_t *readingPtr;
	struct IwnnStemBeamEntry stems[41];
	uint16_t stemCount;
	struct IwnnAssocBranchInfo *branches;
	struct IwnnWordResult results[IWNN_MAX_CAND_DEDUP];
	struct IwnnWordResult extraResult;
	uint16_t baseLen;
	uint16_t resultIds[101];
	uint16_t resultCount;
	uint16_t headerPad;
	struct IwnnDicSet foreDicSet;
	struct IwnnDicSet backDicSet;
	struct IwnnDicSet gijiDicSet;
	uint16_t posEos;
	uint16_t posNum;
	uint16_t posSym;
	uint16_t posBos;
	uint16_t posFzk;
	uint16_t posNumBack;
	uint16_t posSymBack;
	uint16_t frontLimit;
	uint16_t backLimit;
	uint16_t limitAlignPad;
	struct IwnnDicSet *workDicSet;
	uint32_t yomiPtr;
	uint8_t singleResultFlag;
	uint8_t searchPhase;
	uint8_t assocFlagsPad[2];
};

struct IwnnConvClause {
	uint16_t yomiLen;
	uint16_t candLen;
	int32_t score;
	struct IwnnWordResult words[2];
	uint8_t wordCount;
	uint8_t fzkRetryCount;
	uint8_t statusFlags;
	uint8_t alignPad;
	const uint8_t *connectRow;
};

struct IwnnConvOutput {
	uint16_t *readingPtr;
	uint16_t readingLen;
	uint16_t outputAlignPad;
	struct IwnnWordResult *results;
	uint16_t maxResults;
	uint16_t resultCount;
};

struct IwnnConvWork {
	struct IwnnConvClause clauses[101];
	uint16_t clauseCount;
	uint16_t yomiLen;
	uint16_t *yomiPtr;
	uint8_t maxTotalLen;
	uint8_t convMetaPad[3];
	struct IwnnDicSet frontDicSet;
	struct IwnnDicSet backDicSet;
	uint16_t hinsiEos;
	uint16_t hinsiUnknown;
	uint16_t hinsiMid;
	uint16_t hinsiBos;
	uint16_t hinsiFzk;
	uint16_t hinsiNum;
	uint16_t hinsiSymbol;
	uint16_t frontLimit;
	uint16_t backLimit;
	uint16_t hinsiPad;
	struct IwnnDicSet *workDicSet;
	uint8_t modeFlag;
	uint8_t singleFlag;
	uint8_t maxClauses;
	uint8_t convAlignPad;
};

struct IwnnConvState {
	uint16_t wordCount;
	uint16_t activeFlag;
	uint32_t clauseLimit;
	struct IwnnWordResult clausePool[IWNN_MAX_CLAUSE_RESULTS];
};

struct IwnnClassHeader {
	uint8_t searchCounter;
	uint8_t initStateA;
	uint8_t initStateB;
	uint8_t morphMode;
	void *inputPtr;
	uint16_t maxClauseLen;
	uint16_t headerPad;
	struct IwnnWordResult *outputPtr;
	uint16_t outputCount;
	uint16_t outputFlags;
};

struct IwnnCandDedupWork {
	union {
		uint16_t texts[IWNN_MAX_CAND_DEDUP][41];
		struct {
			uint16_t headTexts[50][41];
			uint16_t tailTmpText[41];
			uint16_t subCount;
		} half;
	} pool;
	uint16_t tmpText[41];
	uint16_t textCount;
};

struct IwnnSearchWork {
	uint32_t searchMode;
	struct IwnnDicSet dicSet;
	uint32_t dicSetTailFlags;
	struct IwnnSearchKey key;
	struct IwnnSearchCursor cursors[IWNN_MAX_DICS];
};

struct IwnnSearchOptionState {
	uint32_t statusWord;
	uint16_t prevCount;
	uint16_t searchType;
	uint16_t readingLen;
	uint16_t minLen;
	struct IwnnSearchOption opt;
};

struct IwnnScoreTable {
	int16_t baseMax[16];
	int16_t baseMin[16];
	int16_t bonus[16];
	int16_t penalty[16];
	int16_t stemConnect[16][16];
	int16_t dicHigh[IWNN_MAX_DICS];
	int16_t dicLow[IWNN_MAX_DICS];
};

struct IwnnClassTail {
	struct IwnnWordResult learnWork;
	uint8_t learnFlags;
	uint8_t unused[3];
	int16_t attrWeights[16];
	uint32_t extraMetaPad;
	const struct IwnnScoreTable *scoreTable;
	struct IwnnLearnSlot extraSlots;
	uint8_t reserved[512];
};

struct IwnnClassState {
	struct IwnnClassHeader hdr;
	union {
		struct {
			struct IwnnConvWork conv;
			uint8_t convTail[57316];
			struct IwnnLearnWork learn;
		} conv;
		struct {
			struct IwnnAssocHeader header;
			uint8_t headerTail[9524];
			struct IwnnAssocBranchInfo branches[40];
			uint16_t activeBranchCount;
			uint16_t branchAlignPad;
			struct IwnnAssocCursorSlot cursorSlots[40];
			uint8_t tailExt[1864];
		} assoc;
	} arena;
	struct IwnnWordResult assocHistory[IWNN_MAX_HIST_RESULTS];
	uint32_t assocHistoryCount;
	struct IwnnCandDedupWork dedup;
	struct IwnnSearchWork search;
	struct IwnnSearchOptionState searchOpt;
	struct IwnnWordResult phraseResults[IWNN_MAX_PHRASE_RESULTS];
	uint16_t phraseResultCount;
	uint16_t phraseResultPad;
	struct IwnnWordResult clauseResults[IWNN_MAX_CLAUSE_RESULTS];
	uint16_t clauseResultCount;
	uint16_t resultFlags;
	uint16_t learnCandCount;
	uint16_t learnMatchedCount;
	int16_t learnRingCursor;
	uint16_t curClauseIdx;
	uint8_t curCandFlags;
	uint8_t activeDicMask[IWNN_MAX_DICS];
	uint8_t statusTailPad[3];
	struct IwnnFilterConfig filter;
	struct IwnnDicSet dicSet;
	uint8_t tailReserved[528];
	int16_t attrWeights[16];
	uint16_t candCharCount[2];
	const struct IwnnScoreTable *scoreTable;
	uint8_t learnIterLocked;
	uint8_t learnIterPad;
	uint16_t learnIterStart;
	uint16_t learnIterEnd;
	uint8_t tailStatePad[84];
};

typedef char IwnnAssertClassSize[sizeof(struct IwnnClassState) == sizeof(struct IwnnClassWork) ? 1 : -1];
typedef char IwnnAssertWordResSize[sizeof(struct IwnnWordResult) == 88u ? 1 : -1];
typedef char IwnnAssertStemDicOff[offsetof(struct IwnnWordResult, stem.dicData) == 16u ? 1 : -1];
typedef char IwnnAssertStemMemOff[offsetof(struct IwnnWordResult, stem.dicMemType) == 72u ? 1 : -1];
typedef char IwnnAssertFzkOff[offsetof(struct IwnnWordResult, fzkFlags) == 76u ? 1 : -1];
typedef char IwnnAssertDicSetOff[offsetof(struct IwnnClassState, dicSet) == offsetof(struct IwnnClassWork, dicSet) ? 1 : -1];
typedef char IwnnAssertFilterOff[offsetof(struct IwnnClassState, filter) == 0x1802Cu ? 1 : -1];
typedef char IwnnAssertClauseOff[offsetof(struct IwnnClassState, clauseResults) == 0x17250u ? 1 : -1];
typedef char IwnnAssertPhraseOff[offsetof(struct IwnnClassState, phraseResults) == 0x1719Cu ? 1 : -1];
typedef char IwnnAssertSearchOff[offsetof(struct IwnnClassState, search) == 0x16BDCu ? 1 : -1];
typedef char IwnnAssertDedupOff[offsetof(struct IwnnClassState, dedup) == 0x14B80u ? 1 : -1];
typedef char IwnnAssertHistOff[offsetof(struct IwnnClassState, assocHistory) == 80460u ? 1 : -1];
typedef char IwnnAssertHistCountOff[offsetof(struct IwnnClassState, assocHistoryCount) == 84860u ? 1 : -1];
typedef char IwnnAssertConvCountOff[offsetof(struct IwnnClassState, arena.conv.conv.clauseCount) == 19412u ? 1 : -1];
typedef char IwnnAssertConvDicOff[offsetof(struct IwnnClassState, arena.conv.conv.frontDicSet) == 19424u ? 1 : -1];
typedef char IwnnAssertConvEosOff[offsetof(struct IwnnClassState, arena.conv.conv.hinsiEos) == 20480u ? 1 : -1];
typedef char IwnnAssertConvWorkDicOff[offsetof(struct IwnnClassState, arena.conv.conv.workDicSet) == 20500u ? 1 : -1];
typedef char IwnnAssertAssocResOff[offsetof(struct IwnnClassState, arena.assoc.header.resultCount) == 9368u ? 1 : -1];
typedef char IwnnAssertAssocBranchOff[offsetof(struct IwnnClassState, arena.assoc.branches) == 20512u ? 1 : -1];
typedef char IwnnAssertAssocSlotOff[offsetof(struct IwnnClassState, arena.assoc.cursorSlots) == 41956u ? 1 : -1];
typedef char IwnnAssertScoreOff[offsetof(struct IwnnClassState, scoreTable) == 0x18484u ? 1 : -1];
typedef char IwnnAssertIterOff[offsetof(struct IwnnClassState, learnIterLocked) == 0x18488u ? 1 : -1];
typedef char IwnnAssertKeySize[sizeof(struct IwnnSearchKey) == 52u ? 1 : -1];
typedef char IwnnAssertKeyReadingOff[offsetof(struct IwnnSearchKey, reading) == 32u ? 1 : -1];
typedef char IwnnAssertKeyLenOff[offsetof(struct IwnnSearchKey, readingLen) == 36u ? 1 : -1];
typedef char IwnnAssertKeyKanjiOff[offsetof(struct IwnnSearchKey, kanji) == 40u ? 1 : -1];
typedef char IwnnAssertKeyCharsetOff[offsetof(struct IwnnSearchKey, charset) == 44u ? 1 : -1];
typedef char IwnnAssertKeyStatusOff[offsetof(struct IwnnSearchKey, statusByte) == 49u ? 1 : -1];
typedef char IwnnAssertLearnOff[offsetof(struct IwnnClassState, arena.conv.learn) == 0x13000u ? 1 : -1];
typedef char IwnnAssertSearchCacheSize[sizeof(struct IwnnSearchCache) == 0x504u ? 1 : -1];
typedef char IwnnAssertOptModeOff[offsetof(struct IwnnClassState, searchOpt.opt.mode) == 94612u ? 1 : -1];
typedef char IwnnAssertOptMinLenOff[offsetof(struct IwnnClassState, searchOpt.opt.minLen) == 94618u ? 1 : -1];

static inline struct IwnnClassState *IwnnGetState(struct IwnnClassWork *work)
{
	return (struct IwnnClassState *)(void *)work;
}

/* Search results inherit the dictionary state, but keep their own score and lengths. */
static inline void IwnnCopyStemData(struct IwnnWordStem *dst, const struct IwnnWordStem *src)
{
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
	dst->dicMemType = src->dicMemType;
	dst->stemAlign[0] = src->stemAlign[0];
	dst->stemAlign[1] = src->stemAlign[1];
	dst->stemAlign[2] = src->stemAlign[2];
}

static inline uint32_t IwnnGetDicType(const struct IwnnWordStem *stem)
{
	const uint32_t *dicWords;

	if (stem->dicMemType == IWNN_DIC_MEM_ROM)
		return 0x000E0000u;
	if (stem->dicMemType == IWNN_DIC_MEM_RAM)
		return 0x000E0001u;
	dicWords = (const uint32_t *)stem->dicData;
	if (stem->dicMemType == IWNN_DIC_MEM_EXTFILE)
		return dicWords[0];
	return IwnnSwap32(dicWords[2]);
}

extern const struct IwnnScoreTable g_iwnnDefaultScoreTable;

/* String helpers (iwnn_str.c) */
uint16_t *IwnnStrCpy(uint16_t *dst, const uint16_t *src);
int IwnnStrCmp(const uint16_t *a, const uint16_t *b);
int IwnnStrNCmp(const uint16_t *a, const uint16_t *b, int16_t maxLen);
int IwnnCharStrLen(const uint16_t *s);
int IwnnCharStrNCmp(const uint16_t *a, const uint16_t *b, int16_t charCount);
uint16_t *IwnnCharStrNCpy(uint16_t *dst, const uint16_t *src, int16_t charCount);
int IwnnStrNLen(const uint16_t *s, uint16_t maxLen);

/* File & cache I/O helpers (iwnn_fio.c) */
int IwnnExtDicParseHeader(int mode, uint32_t dicType, struct ImeIwnnFileHandle *fh,
			  uint32_t *outSizes, uint32_t *outOffsets, uint32_t *outTotalSize);
int IwnnExtDicMeasureHeader(int mode, uint32_t dicType, struct ImeIwnnFileHandle *fh);
int IwnnExtDicLoadSections(int mode, struct IwnnDicFileHandle *handle,
			   struct ImeIwnnFileHandle *fh, uint32_t dicType,
			   void *buf, uint32_t bufSize);
int IwnnExtDicReadRaw(struct IwnnDicFileHandle *handle, uint32_t offset,
		      uint32_t size, void *dst);
int IwnnExtDicGetCachePtr(struct IwnnDicFileHandle *handle, uint32_t sectionIdx,
			  uint32_t offset, uint32_t size, void **outPtr);

/* Word / dic management (iwnn_dic.c) */
int IwnnResetSearchCursor(struct IwnnSearchCursor *cursor);
int IwnnResetSearchKey(struct IwnnSearchKey *key);
int IwnnResetWordResult(struct IwnnWordResult *res);
int IwnnResetDicInfo(struct IwnnDicInfo *info);
int IwnnCopyDicInfo(struct IwnnDicInfo *dst, const struct IwnnDicInfo *src, int16_t freqIdx);
int IwnnMarkDicCursorDone(struct IwnnSearchKey *key, uint16_t dicIdx);
int IwnnGetWordStrokeInternal(struct IwnnClassState *state, struct IwnnWordResult *res,
			      uint16_t *dst, uint16_t maxBytes);
int IwnnCheckResultMatch(struct IwnnClassState *state, struct IwnnDicSet *dicSet,
			 struct IwnnWordStem *stem, int16_t dicIdx, struct IwnnWordResult *result);
int IwnnResetWordStem(struct IwnnWordStem *stem);
int IwnnEnumInit(struct IwnnClassState *state, struct IwnnSearchKey *key,
		 int opFlag, uint8_t *outStatus);
void IwnnFinalizeResultHeader(struct IwnnWordStem *stem, uint8_t isFzk, uint16_t *outHeader);
int IwnnBuildSubResult(struct IwnnClassState *state, struct IwnnWordResult *src,
		       struct IwnnWordResult *dst, void *extra);
int IwnnGetWordSubInfo(struct IwnnClassState *state, struct IwnnWordResult *res,
		       int8_t idx, uint16_t *dst, int maxBytes);
int IwnnGetWordCandidateInternal(struct IwnnClassState *state, struct IwnnWordResult *res,
				 uint16_t *dst, uint16_t maxBytes);
int IwnnSearchWordWithDic(struct IwnnClassState *state, struct IwnnSearchKey *key,
			  struct IwnnWordStem *stem, uint32_t dicType,
			  uint16_t dicIdx, uint16_t fnCode, uint8_t opFlag);
int IwnnFetchNextWord(struct IwnnClassState *state, struct IwnnSearchKey *key,
		      struct IwnnWordResult *outRes, uint8_t opFlag);
int IwnnNextWordSearch(struct IwnnClassState *state, struct IwnnSearchKey *key,
		       struct IwnnWordResult *outRes, uint8_t opFlag);
int IwnnLearnDicAddWord(struct IwnnClassState *state, struct IwnnLearnAddParam *wordParam,
			uint8_t opMode, uint8_t replaceFlag);
int IwnnEnumSameDicWords(struct IwnnClassState *state, struct IwnnWordResult *baseRes,
			 struct IwnnLearnAddParam *wordParam, uint8_t opMode, uint8_t replaceFlag,
			 uint8_t checkFlag);
int IwnnResetDicCaches(struct IwnnClassState *state);

/* Writable user / learn RAM dictionary & rule table (iwnn_ram_dic.c) */
int IwnnRamDicDeleteWord(struct IwnnClassState *state, struct IwnnWordResult *res);
int IwnnRamDicStepCursor(struct IwnnClassState *state, const struct IwnnWordStem *srcStem,
			 struct IwnnWordResult *dstRes);
int IwnnRamDicLookupAt(struct IwnnClassState *state, const uint32_t *const *dicPtr,
		       struct IwnnWordResult *res, const uint16_t *scoreRange);
int IwnnUserDicGetStroke(struct IwnnClassState *state, const struct IwnnWordStem *stem,
			 uint16_t *dst, uint16_t maxBytes);
int IwnnUserDicGetCand(struct IwnnClassState *state, const struct IwnnWordStem *stem,
		       uint16_t *dst, uint16_t maxBytes);
int IwnnRamDicVerifyAndRepair(struct IwnnClassState *state, uint8_t *dicData, int canRepair);
int IwnnRamDicInitTables(uint32_t *dicHeader);
int IwnnLearnDicEvictOld(struct IwnnClassState *state, uint16_t count, uint8_t useQueue);
int IwnnLearnDicGetScoreTime(struct IwnnClassState *state, const struct IwnnWordStem *stem,
			     uint16_t *outTime, uint8_t *outLen);
int IwnnLearnDicGetYomi(struct IwnnClassState *state, const struct IwnnWordStem *stem,
		       int subIdx, uint16_t *dst, uint32_t maxBytes);
uint32_t IwnnRomDicGetWordAttr(const uint32_t *dicHeader, int attrIdx);
int IwnnRamDicSearch(struct IwnnClassState *state, const struct IwnnSearchKey *key,
		     struct IwnnWordStem *stem);
int IwnnRomDicSetStemAttr(const struct IwnnWordStem *srcStem, struct IwnnWordResult *result);
int IwnnRomDicGetStroke(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes);
int IwnnRomDicGetCand(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes);
int IwnnProgDicGetSubInfo(struct IwnnClassState *state, const struct IwnnWordStem *stem,
			  uint8_t idx, uint16_t *dst, uint32_t maxBytes);
int IwnnRuleGetPos(const uint16_t *ruleDic, uint8_t posType);
int IwnnRuleGetConnectRow(const uint8_t *ruleDic, uint16_t hinsi, uint8_t backFlag,
			  uint32_t *outPtr);
int IwnnRuleGetPosLimits(const uint8_t *ruleDic, uint16_t *outFront, uint16_t *outBack);

/* ROM & external dictionary search helpers (iwnn_search_rom.c / iwnn_search_ext.c) */
int IwnnSearchRomDic(const struct IwnnSearchKey *key, struct IwnnWordStem *stem);
int IwnnSearchGijiDic(const struct IwnnSearchKey *key, struct IwnnWordStem *stem);
int IwnnSearchLearnDic(struct IwnnClassState *state, struct IwnnSearchKey *key,
		       struct IwnnWordStem *stem, uint8_t opFlag);
int IwnnSearchExtDic(struct IwnnClassState *state, struct IwnnSearchKey *key,
		     struct IwnnWordStem *stem, uint8_t opFlag, uint16_t dicIdx);
int IwnnRomGetStroke(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes);
int IwnnRomGetCand(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes);
int IwnnRomSetStemAttr(const struct IwnnWordStem *src, struct IwnnWordStem *dst);
int IwnnGijiGetStroke(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes);
int IwnnGijiGetCand(const struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes);
int IwnnGijiSetStemAttr(const struct IwnnWordStem *src, struct IwnnWordResult *result);
int IwnnExtGetStroke(struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes);
int IwnnExtGetCand(struct IwnnWordStem *stem, uint16_t *dst, uint16_t maxBytes);
int IwnnExtGetSubInfo(struct IwnnClassState *state, struct IwnnWordStem *stem,
		      uint8_t idx, uint16_t *dst, uint32_t maxBytes);
int IwnnExtClearCache(struct IwnnClassState *state, void *handle, void *addMem);
int IwnnExtDeleteWord(struct IwnnClassState *state, struct IwnnWordStem *stem);
int IwnnExtAddWord(struct IwnnClassState *state, struct IwnnWordStem *stem,
		   const void *wordParam, uint16_t dicIdx);
int IwnnExtGetSubWordAttr(void *const *dicDataPtr, struct IwnnWordStem *stem,
			  const int16_t *extra);
int IwnnExtSetStemAttr(const struct IwnnWordStem *src, struct IwnnWordStem *dst);
int IwnnLearnNormalizeScore(struct IwnnClassState *state, int score);
struct IwnnLearnEntry *IwnnLearnGetHistory(struct IwnnClassState *state, int idx);
uint8_t *IwnnLearnGetQueueSlot(struct IwnnClassState *state, const uint32_t *dicHeader,
			       uint16_t wordIdx, uint8_t *outMeta);
struct IwnnLearnQueueMeta *IwnnLearnReadQueueMeta(struct IwnnClassState *state,
						  const uint32_t *dicHeader, uint16_t wordIdx);
const uint16_t *IwnnLearnGetQueueCand(struct IwnnClassState *state,
				      const uint32_t *dicHeader, uint16_t wordIdx,
				      uint8_t *outLen);
int IwnnLearnAddWordEntry(struct IwnnClassState *state, const void *wordInfo,
			  uint8_t addFlag, uint8_t dupMode, int subMode, int auxMode);
int IwnnLearnDeleteEntry(struct IwnnClassState *state, uint8_t *dicHeader, uint16_t wordIdx);
int IwnnLearnClearByIndex(struct IwnnClassState *state);
int IwnnCheckRamEntryValid(const struct IwnnClassState *state, const uint32_t *dicHeader,
			   uint16_t entryIdx, void *unused);

/* Conversion & morphological analysis (iwnn_conv.c) */
int IwnnConvGetYomi(const struct IwnnWordResult *res, uint16_t *dst, uint16_t maxBytes);
int IwnnConvGetCand(struct IwnnClassState *state, struct IwnnWordResult *res,
		    void *dst, uint16_t maxBytes);
int IwnnConvSegmentClauses(struct IwnnClassState *state, struct IwnnDicSet *dicSet,
			   uint16_t *reading, uint8_t maxClauses, uint8_t firstClauseLen,
			   struct IwnnWordResult *outResults, uint8_t singleOnly);
int IwnnConvSplitPhrase(struct IwnnClassState *state, struct IwnnDicSet *dicSet,
			uint16_t *reading, struct IwnnWordResult *outResults, uint16_t maxResults);
int IwnnAssocSearch(struct IwnnClassState *state, struct IwnnDicSet *dicSet,
		    const struct IwnnWordResult *seedRes, struct IwnnWordResult *outRes);
int IwnnResetMorphMode(struct IwnnClassState *state);
int IwnnDedupCandidate(struct IwnnClassState *state, struct IwnnWordResult *res,
		       uint16_t fullLen, uint16_t *outId);
int IwnnClearDedupCache(struct IwnnClassState *state);

/* API helpers (iwnn_api.c) */
int IwnnResetClassSearchState(struct IwnnClassState *state);
int IwnnGetResultPool(struct IwnnClassState *state, uint8_t poolType,
		      struct IwnnWordResult **outPool);
int IwnnGetCandFromYomi(struct IwnnClassState *state, struct IwnnWordResult *res,
			uint16_t *dst, uint16_t maxBytes);
int IwnnGetStrokeFromYomi(struct IwnnClassState *state, struct IwnnWordResult *res,
			  uint16_t *dst, uint16_t maxBytes);
int IwnnBuildSearchEnv(struct IwnnClassState *state, struct IwnnDicSet *dstSet,
		       const struct IwnnDicSet *srcSet, uint16_t op, uint16_t yomiLen,
		       const struct IwnnSearchOption *opt);
int IwnnClassifyStringType(const uint16_t *str, uint16_t maxLen);
int IwnnClassifyCharType(const uint16_t *ch);
int IwnnHiraganaToKatakana(const uint16_t *src, uint16_t *dst, uint16_t maxLen);

#ifdef __cplusplus
}
#endif

#endif
