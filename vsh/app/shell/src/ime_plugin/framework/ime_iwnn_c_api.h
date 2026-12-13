#ifndef IME_PLUGIN_FRAMEWORK_IME_IWNN_C_API_H
#define IME_PLUGIN_FRAMEWORK_IME_IWNN_C_API_H

#include <stdint.h>
#include <scetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

struct ImeIwnnFileHandle {
	SceUID fd;
	int fileSize;
	int pos;
	uint16_t numCacheBlocks;
	uint16_t reserved;
	void *blockSlots[1];
};

struct ImeIwnnPrefetchState {
	struct ImeIwnnFileHandle *file;
	int nextBlockIdx;
	int retryCount;
};

int ImeIwnnFileGetHandleSize(const char *path);
struct ImeIwnnFileHandle *ImeIwnnFileOpen(const char *path, const char *mode, void *mem);
int ImeIwnnFileSeek(struct ImeIwnnFileHandle *fh, int offset, int whence);
int ImeIwnnFileRead(struct ImeIwnnFileHandle *fh, void *dst, int size);
int ImeIwnnFilePrefetchBlock(struct ImeIwnnPrefetchState *state);
struct ImeIwnnFileHandle *ImeIwnnFileClose(struct ImeIwnnFileHandle *fh);

SceSSize sceArlzDecode(void *dst, SceSize dstSize, const void *src, const void **nextSrc);

struct IwnnDicFreq {
	uint16_t base;
	uint16_t high;
};

struct IwnnDicFileHandle {
	uint32_t dicType;
	uint32_t totalSize;
	uint32_t loadFlags;
	struct ImeIwnnFileHandle *file;
	void *sections[11];
	void *extBuf;
};

struct IwnnDicInfo {
	uint8_t type;
	uint8_t limit;
	uint8_t unused[2];
	void *handle;
	uint32_t size;
	union {
		void *addInfo[2];
		struct {
			void *fileData;
			uint32_t dicAttrWord;
		};
	};
	struct IwnnDicFreq dicFreq[3];
	void *addDicHeader;
};

struct IwnnDicSet {
	struct IwnnDicInfo dic[12];
	void *rHandle[2];
	void *keyword;
	uint16_t modeState;
	uint16_t keywordBuf[41];
};

struct IwnnSearchOption {
	uint16_t mode;
	uint16_t maxCand;
	uint16_t maxLen;
	uint8_t minLen;
	uint8_t maxLen2;
};

struct IwnnSearchLoc {
	void *dicData;
	void *dicHandle;
	union {
		struct IwnnDicFreq freq[2];
		const void *addInfo[2];
	};
	uint32_t entryOffset;
	uint32_t matchPos;
	uint32_t subOffset;
	union {
		uint32_t cacheInfo[5];
		struct {
			void *addHeader;
			uint32_t entryData[4];
		};
	};
	uint32_t wordId;
	uint16_t curLen;
	uint8_t depth;
	uint8_t stemOpFlags;
	uint8_t dicMemType;
	uint8_t stemAlign[3];
};

struct IwnnWordStem {
	union {
		void *wordPtr;
		struct {
			uint16_t score;
			uint16_t minScore;
		} range;
	} loc;
	uint16_t yomiInfo;
	uint16_t stemInfo;
	union {
		uint16_t dicScoreLow;
		int16_t dicScore;
	};
	uint16_t dicScorePad;
	union {
		struct IwnnSearchLoc searchLoc;
		struct {
			void *dicData;
			void *dicHandle;
			/* the frequency range of a dictionary word, the additional-information
			   dictionaries of a program dictionary's */
			union {
				struct IwnnDicFreq freq[2];
				const void *addInfo[2];
			};
			uint32_t entryOffset;
			uint32_t matchPos;
			uint32_t subOffset;
			union {
				uint32_t cacheInfo[5];
				struct {
					void *addHeader;
					uint32_t entryData[4];
				};
			};
			uint32_t wordId;
			uint16_t curLen;
			uint8_t depth;
			uint8_t stemOpFlags;
			uint8_t dicMemType;
			uint8_t stemAlign[3];
		};
	};
};

struct IwnnWord {
	struct IwnnWordStem stem;
	union {
		uint16_t fzkFlags;
		uint8_t fzkFlagsLow;
	};
	uint16_t fzkScore;
	uint16_t fzkYomiInfo;
	uint16_t fzkStemInfo;
	uint16_t fzkSubScore;
	uint16_t fzkTailPad;
};

struct IwnnWordResult {
	union {
		uint16_t wordIdx;
		struct {
			unsigned short clauseCount : 4;
			unsigned short resultMode : 4;
			unsigned short extraBits : 3;
			unsigned short keepFlag : 1;
			unsigned short topBits : 4;
		} wordBits;
	};
	uint16_t wordIdxPad;
	union {
		struct IwnnWord word;
		struct {
			struct IwnnWordStem stem;
			union {
				uint16_t fzkFlags;
				uint8_t fzkFlagsLow;
			};
			uint16_t fzkScore;
			uint16_t fzkYomiInfo;
			uint16_t fzkStemInfo;
			uint16_t fzkSubScore;
			uint16_t fzkTailPad;
		};
	};
};

/* 0x394 bytes: ImeDictionary clears 0x394 bytes of it and keeps the word result right after it */
struct IwnnEnumState {
	uint8_t operation;
	uint8_t sortMode;
	uint16_t flags;
	struct IwnnDicSet *dicSet;
	uint32_t condTail[6];
	const uint8_t *filterStr;
	uint32_t tail[220];
};

struct IwnnFilterPair {
	struct IwnnWordResult *res;
	void *ctx;
};

struct IwnnWordFilterItem {
	struct IwnnSearchKey *key;
	uint16_t *yomi;
	uint16_t *candidate;
	uint16_t *subInfo;
	int16_t yomiLen;
	int16_t candidateLen;
	int subInfoLen;
	struct IwnnWordResult *word;
	void *ctx;
};

struct IwnnFilterConfig {
	uint16_t operation;
	uint16_t mode;
	int (*charFilter)(void *work, void *item);
	void *charCtx;
	int (*wordFilter)(void *work, void *item);
	void *wordCtx;
};

struct IwnnWordInfo {
	uint8_t stemAttr;
	uint8_t stemSubAttr;
	uint16_t stem[41];
	uint16_t yomi[41];
	uint16_t aux[41];
	uint16_t stemYomiLen;
	uint16_t stemCandLen;
	uint32_t stemHinsi;
	uint32_t subInfo;
	uint32_t reserved;
	uint16_t fzkYomiLen;
	uint16_t fzkCandLen;
	uint32_t fzkHinsi;
	uint32_t tailPad[2];
};

struct IwnnClassWork {
	uint8_t workHeader[0x18040];
	struct IwnnDicSet dicSet;
	uint8_t tailState[0x294];
};

struct IwnnDicWordEntry {
	uint16_t word[26];
	uint16_t reading[26];
};

int ImeIwnnMountDictionary(struct IwnnClassWork *work, int ruleFlag, void *handle,
			   int dicFlag, int size);
int ImeIwnnCreateUserDictionary(struct IwnnClassWork *work, void *mem, int dicType,
				int size);
int ImeIwnnCalcExtHeaderSize(struct IwnnClassWork *work, struct ImeIwnnFileHandle *fh);
int ImeIwnnInitExtFileHandle(struct IwnnClassWork *work, struct IwnnDicFileHandle *handle,
			     struct ImeIwnnFileHandle *fh, void *hdrBuf, int hdrSize);
int ImeIwnnInitClass(struct IwnnClassWork *work, struct IwnnFilterConfig *param);
int ImeIwnnSetFilterConfig(struct IwnnClassWork *work, struct IwnnFilterConfig *cfg);
int ImeIwnnSearchWord(struct IwnnClassWork *work, void *statusCallback,
		      const uint16_t *reading, struct IwnnWordResult *outResult,
		      const struct IwnnSearchOption *opt);
int ImeIwnnGetStroke(struct IwnnClassWork *work, struct IwnnWordResult *result,
		     uint16_t *outBuf, int maxBytes);
int ImeIwnnGetCandidateString(struct IwnnClassWork *work, struct IwnnWordResult *result,
			      uint16_t *outBuf, int maxBytes);
int ImeIwnnLearnWord(struct IwnnClassWork *work, struct IwnnWordResult *cursorRes,
		     struct IwnnWordResult *targetRes, int learnFlag);
int ImeIwnnBeginEnumUserWords(struct IwnnClassWork *work, struct IwnnEnumState *enumState);
int ImeIwnnNextUserWord(struct IwnnClassWork *work, struct IwnnEnumState *enumState,
			struct IwnnWordResult *outResult);
int ImeIwnnAddUserWord(struct IwnnClassWork *work, struct IwnnWordInfo *wordInfo,
		       int mode, int overwrite);
int ImeIwnnDeleteUserWord(struct IwnnClassWork *work, struct IwnnWordResult *wordResult);

int ImeKoDecomposeHangul(uint16_t *dst, unsigned int maxLen, const uint16_t *src);

#ifdef __cplusplus
}
#endif

#endif