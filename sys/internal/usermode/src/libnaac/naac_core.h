/* The FhG mp2aac core: every object lives at a fixed place in the core's work memory. */
#ifndef NAAC_CORE_H
#define NAAC_CORE_H

#include <scetypes.h>
#include <stddef.h>

struct ElementMap;

#define NAAC_CORE_CHANNELS		2

/* the error hook every core file reports through; returns 1 (failure) */
int __f98ReportError(const char *file, int line, const char *function, ...);

/* prints a message (an empty hook in this build) */
void __f98ReportMessage(const char *message, const char *file, int line, const char *function);

#define NAAC_PI			3.14159265358979323846

/* the platform maths (sce_aacenc.c) */
enum { NAAC_TRIG_SIN, NAAC_TRIG_COS };
float naacTrigf(int function, float x);
float naacLogf(int base, float x);
float asinf(float x);
float atanf(float x);
float powf(float x, float y);
enum { NAAC_LOG_E, NAAC_LOG_10, NAAC_LOG_2 };

#define NAAC_MIN(a, b)	((a) < (b) ? (a) : (b))
#define NAAC_MAX(a, b)	((a) > (b) ? (a) : (b))
#define NAAC_ABS(a)	((a) < 0 ? -(a) : (a))

void *memcpy(void *dst, const void *src, SceSize size);
void *memset(void *dst, int value, SceSize size);
void *memmove(void *dst, const void *src, SceSize size);

/* vector helpers (cm_vector.c) */
void naacCopyFloat(const float *src, float *dst, SceInt32 count);
void naacSetFloat(float *dst, SceInt32 count, float value);
void naacCopyFloatStride(const float *src, SceInt32 srcStride, float *dst, SceInt32 dstStride, SceInt32 count);
void naacMulInt(const SceInt32 *a, const SceInt32 *b, SceInt32 *out, SceInt32 count);
void naacMinFloat(const float *a, const float *b, float *out, SceInt32 count);
void naacScaleToInt(const float *src, SceInt32 *dst, SceInt32 count, float offset, float scale);
float sqrtf(float);

/* ---- fifo_buf.c ---- */

/* a ring of fixed-size slots, newest first */
typedef struct FloatFifoBuffer {
	SceInt32 length;	/* floats per slot */
	SceUInt32 fill;		/* slots written so far, up to depth */
	SceUInt32 depth;
	float *buffer;
	float **slots;
} FloatFifoBuffer;

enum FloatFifoId {
	FIFO_PSY_LONG,		/* one long block */
	FIFO_PSY_SHORT,		/* sixteen short blocks */
	FIFO_PSY_LONG_DELAYED,
	FIFO_PSY_SHORT_DELAYED,
	FIFO_SWITCH,		/* switch control history */
	FIFO_THR		/* threshold data history */
};

#define FIFO_LONG_LENGTH		2048
#define FIFO_SHORT_LENGTH		256
#define FIFO_SHORT_DEPTH		16
#define FIFO_SWITCH_DEPTH		8
#define FIFO_THR_DEPTH			3
#define FIFO_RECORD_SIZE		460	/* bytes in a switch or threshold record */

/* one channel's fifo memory */
typedef struct FloatFifoMemory {
	FloatFifoBuffer psyLongFifo;
	FloatFifoBuffer psyShortFifo;
	FloatFifoBuffer psyLongDelayedFifo;
	FloatFifoBuffer psyShortDelayedFifo;
	FloatFifoBuffer switchFifo;
	FloatFifoBuffer thrFifo;
	float *psyLongSlots[1];
	float *psyShortSlots[FIFO_SHORT_DEPTH];
	float *psyLongDelayedSlots[1];
	float *psyShortDelayedSlots[FIFO_SHORT_DEPTH];
	float *switchSlots[FIFO_SWITCH_DEPTH];
	float *thrSlots[FIFO_THR_DEPTH];
	float psyLong[1][FIFO_LONG_LENGTH];
	float psyShort[FIFO_SHORT_DEPTH][FIFO_SHORT_LENGTH];
	float psyLongDelayed[1][FIFO_LONG_LENGTH];
	float psyShortDelayed[FIFO_SHORT_DEPTH][FIFO_SHORT_LENGTH];
	SceUInt8 switchRecords[FIFO_SWITCH_DEPTH][FIFO_RECORD_SIZE];
	SceUInt8 thrRecords[FIFO_THR_DEPTH][FIFO_RECORD_SIZE];
} FloatFifoMemory;

/* ---- psyparam.c ---- */

#define SFB_MAX			51

/* a frame length's scale factor bands at one sample rate (offsets filled in on first use) */
typedef struct SfbParam {
	SceInt32 lines;
	SceInt32 count;
	SceInt32 lastLine;
	SceInt32 width[SFB_MAX];
	SceInt32 offset[SFB_MAX + 1];
} SfbParam;

typedef struct SfbParamRow {
	float sampleRate;
	SfbParam *longBlock;
	SfbParam *shortBlock;
} SfbParamRow;

typedef struct SfbParamTable {
	SceInt32 frameLength;
	const SfbParamRow *rows;
} SfbParamTable;

/* bit-rate dependent psychoacoustic tuning, one for long and one for short blocks */
#define PSY_BARK_BANDS 25

typedef struct PsyTuning {
	float lowFrequency;
	float quietOffset;
	float quietLevel[PSY_BARK_BANDS];	/* dB, by Bark */
	float barkWeight[PSY_BARK_BANDS];
	SceInt32 noLowSpread;
	SceInt32 spreadModel;
	float lowSlope;
	float highSlope;
	float tonalFactor;
	SceInt32 maxSfb;
	float minSnr[PSY_BARK_BANDS];		/* dB, by Bark */
	float limit;
	float limitOffset;
	float limitSlope;
	float noiseSnr;
	float pePerBit;
	SceInt32 fixedLimitStart;
	SceInt32 fixedLimitEnd;
	float fixedLimit;
	float preEchoMinRatio;
	float preEchoRatio[PSY_BARK_BANDS];
	float preEchoRatio2;
	SceInt32 minSfbCount;			/* scale factor bands taking the minimum partition threshold */
	SceInt32 weightMode;			/* line weight variant, passed to __f98CalcLineWeight */
	float highFrequency;
} PsyTuning;

typedef struct PsyTuningRange {
	SceUInt32 minBitRate;
	SceUInt32 maxBitRate;
	PsyTuning *longBlock;
	PsyTuning *shortBlock;
} PsyTuningRange;

/* bit reservoir control: PE window and fill-level save/spend lines */
typedef struct BresParam {
	float clipSaveLow;
	float clipSaveHigh;
	float minBitSave;
	float maxBitSave;
	float clipSpendLow;
	float clipSpendHigh;
	float minBitSpend;
	float maxBitSpend;
} BresParam;

/* per block kind: the bandwidth and the bit reservoir's PE window (bitres.c adapts peMin/peMax) */
typedef struct ThrParam {
	float bandwidth;
	SceInt32 peMin;
	SceInt32 peMax;
	BresParam bresParam;
} ThrParam;

/* bandwidth and threshold adaption, by mode, bit rate and sample rate */
typedef struct ThrParamRow {
	SceInt32 mode;
	SceUInt32 minBitRate;
	SceUInt32 maxBitRate;
	float minSampleRate;
	float maxSampleRate;
	ThrParam longBlock;
	ThrParam shortBlock;
} ThrParamRow;

#define THR_PARAM_ROWS		353

typedef struct PsyParam {
	float sampleRate;
	SceInt32 bitRate;
	SceInt32 lines;
	SceInt32 lastLine;
	SceInt32 bandwidthLine;
	SceInt32 line1500Hz;
	SceInt32 lowLine;
	SceInt32 highLine;
	SfbParam *sfbParam;
	PsyTuning tuning;
	ThrParam thrParam;
} PsyParam;

SfbParam *getSfbParam(SceInt32 blockType, SceInt32 frameLength, float sampleRate);
void selectPsyTuning(PsyTuning *tuning, SceInt32 blockType, SceUInt32 bitRate, SceInt32 noMaxSfb);
void selectThrParam(ThrParam *param, SceInt32 blockType, SceUInt32 bitRate, SceInt32 mode, float sampleRate,
		    float reserved);
int __f98CreatePsyParam(void *psych, PsyParam *param, SceInt32 blockLength, SceInt32 frameLength,
			SceUInt32 bitRate, SceInt32 mode, SceInt32 blockType, SceInt32 noMaxSfb, float sampleRate,
			float reserved);

/* ---- calcwindow.c and the window tables ---- */

enum { WINDOW_SHAPE_SINE, WINDOW_SHAPE_KBD, WINDOW_SHAPE_SINE_SQUARED };

extern double kbdShort240[120];
extern double kbdLong1920[960];
extern double kbdShort256[128];
extern double kbdLong2048[1024];

void CalculateKbdWindow(double *window, int length, double alpha);
void __f98CalculateLongWindow(float *window, int length, SceUInt32 shape);
void __f98CalculateShortWindow(float *window, int length, SceUInt32 shape);

/* the core's work memory (offsets checked against Sony's code) */
typedef struct NaacWork NaacWork;
typedef struct CodChannel CodChannel;
typedef struct SwitchControl SwitchControl;

int __f98CreateFloatFifoBuffer(FloatFifoBuffer **fifo, NaacWork *memory, int id, int channel,
			       SceUInt32 depth, SceInt32 length);
SceInt32 __f98PushFloatFifoBuffer(FloatFifoBuffer *fifo, const float *data);
SceInt32 __f98RotateFloatFifoBuffer(FloatFifoBuffer *fifo);
float *__f98GetFloatFifoSlot(FloatFifoBuffer *fifo, SceUInt32 index);
FloatFifoBuffer *__f98AdvanceFloatFifoBuffer(FloatFifoBuffer *fifo);

/* window.c */
typedef struct WindowShapeSet {
	float longWindow[1024];
	float shortWindow[128];
} WindowShapeSet;

typedef struct BlockWindow {
	SceInt32 length;
	const float *left;
	const float *right;
} BlockWindow;

typedef enum BlockType {
	BLOCK_LONG,
	BLOCK_LONG_START,
	BLOCK_SHORT,
	BLOCK_LONG_STOP
} BlockType;

SceInt32 __f98InitWindowShape(SceUInt32 shape, SceInt32 length, WindowShapeSet *set);
void __f98ApplyWindow(const BlockWindow *window, float *data, SceInt32 blockType);
SceInt32 __f98SetWindow(const SceInt32 shape[2], BlockWindow *window, SceInt32 length, SceInt32 blockType,
			const WindowShapeSet *sets);

/* tns.c */
#define TNS_MAX_WINDOWS 8
#define TNS_ACF_WINDOW_SIZE 32

typedef struct TnsBlockConfig {
	SceInt32 maxOrder;
	float gainThreshold;
	float fineResolutionGain;
	SceInt32 lpcStartFrequency;
	SceInt32 lpcStopFrequency;
	SceInt32 tnsStartFrequency;
} TnsBlockConfig;

typedef struct TnsRateConfig {
	SceInt32 maxOrder;
	SceInt32 direction;
	SceInt32 flags;
	float timeResolutionLong;
	float timeResolutionLongWide;
	float timeResolutionShort;
} TnsRateConfig;

typedef struct TnsMaxBands {
	SceInt32 longBlock;
	SceInt32 shortBlock;
} TnsMaxBands;

typedef struct TnsConfig {
	TnsMaxBands maxBands;
	TnsBlockConfig longBlock;
	TnsBlockConfig shortBlock;
	TnsRateConfig rate;
	float acfWindowLong[TNS_ACF_WINDOW_SIZE];
	float acfWindowLongWide[TNS_ACF_WINDOW_SIZE];
	float acfWindowShort[TNS_ACF_WINDOW_SIZE];
} TnsConfig;

#define TNS_MAX_FILTER_ORDER 31
#define TNS_MAX_FILTERS 3
#define TNS_MAX_COEFS 32
#define TNS_MAX_WEIGHTS 115

/* one TNS filter of a window; the encoder only ever uses the first */
typedef struct TnsFilter {
	SceInt32 startBand;
	SceInt32 stopBand;
	SceInt32 order;
	SceInt32 direction;
	SceInt16 index[TNS_MAX_COEFS];	/* the quantised reflection coefficients */
} TnsFilter;

typedef struct TnsWindowData {
	SceInt32 numFilters;
	SceInt32 coefResolution;
	TnsFilter filter[TNS_MAX_FILTERS];
	SceInt32 maxOrder;
	SceInt32 maxSfb;
	const SceInt32 *sfbOffset;
	float parcor[TNS_MAX_FILTER_ORDER];
	float lpc[TNS_MAX_FILTER_ORDER];
} TnsWindowData;

typedef struct TnsData {
	SceInt32 tnsActive;
	SceInt32 numWindows;
	TnsWindowData window[TNS_MAX_WINDOWS];
	float weights[TNS_MAX_WINDOWS][TNS_MAX_WEIGHTS];
} TnsData;

float expf(float x);
SceInt32 FreqToBandWithRounding(float freq, float sampleRate, SceInt32 numBands, const SceInt32 *bandOffset);
void __f98TnsDetect(const TnsConfig *config, TnsData *data, float *spectrum, const SceInt32 *cbOffset, SceInt32 numCb,
		    const SceInt32 *sfbOffset, SceInt32 numSfb, SceInt32 sampleRate, SceInt32 blockType,
		    SceInt32 coefResolution);
SceInt32 __f98CreateTnsData(TnsData **data);
void __f98InitTnsConfiguration(TnsConfig *config, SceInt32 sampleRate, SceUInt32 bitRate, SceInt32 mode,
			       SceInt32 frameLength);

/* float modulo (ring) buffer */
typedef struct FloatModuloBuffer {
	SceUInt32 size;
	SceUInt32 position;
	SceUInt32 count;
	float *buffer;
} FloatModuloBuffer;

FloatModuloBuffer *CreateFloatModuloBuffer(FloatModuloBuffer *modulo, SceUInt32 size);
SceInt32 AddFloatModuloBuffer(FloatModuloBuffer *modulo, const float *data, SceUInt32 count);
SceInt32 ZeroFloatModuloBuffer(FloatModuloBuffer *modulo, SceUInt32 count);
SceInt32 GetFloatModuloBuffer(FloatModuloBuffer *modulo, float *data, SceUInt32 count, SceUInt32 delay);

/* psy_chan.c */
#define PSY_SHORT_WINDOWS 8
#define PSY_BLOCK_TYPES 4

typedef struct PsyFifoPair {
	FloatFifoBuffer *longFifo;
	FloatFifoBuffer *shortFifo;
} PsyFifoPair;

typedef struct PsyChannel {
	SceInt32 blockLength;
	SceInt32 shortLength;
	SceInt32 lookaheadOffset;
	SceInt32 windowOffset[PSY_SHORT_WINDOWS];
	SceInt32 longOnly;
	SceInt32 noDelay;
	FloatModuloBuffer *modulo;
	PsyFifoPair delayedFifo;
	BlockWindow delayedWindow[PSY_BLOCK_TYPES];
	PsyFifoPair fifo;
	BlockWindow window[PSY_BLOCK_TYPES];
	SceInt32 shape[PSY_BLOCK_TYPES][2];
	SwitchControl *switchControl;
	SceInt32 nextBlockType;
	float attackRatio;
	SceInt32 active;			/* set to 1 by __f98CreatePsyChannel; nothing in libnaac reads it */
} PsyChannel;

/* draft: psych configuration (0x81012bd4), only the window block is decoded */

#define CB_MAX_BANDS 115

/* spreading of one partition: count values starting at partition first */
typedef struct CbSpreading {
	SceInt32 count;
	SceInt32 first;
	float *values;
} CbSpreading;

/* cb_param.c: partition (critical band) parameters, 5564 bytes */
typedef struct CbParam {
	SceInt32 numCb;
	SceInt32 lowCb;
	SceInt32 line1500Hz;
	SceInt32 lowCbLine;
	SceInt32 highCbLine;
	SceInt32 width[CB_MAX_BANDS];
	SceInt32 offset[CB_MAX_BANDS + 1];
	float barc[CB_MAX_BANDS];
	float thresholdQuiet[CB_MAX_BANDS];
	float barkWeight[CB_MAX_BANDS];
	float preEchoRatio[CB_MAX_BANDS];
	SceInt32 maxCb;
	float minSnr[CB_MAX_BANDS];
	float spreadNorm[CB_MAX_BANDS];
	float limit[CB_MAX_BANDS];
	SceInt32 spreadTotal;
	float *spreadStorage;
	CbSpreading spreading[CB_MAX_BANDS];
	SceInt32 numSpacedCb;
	SceInt32 mergeSfb;
} CbParam;

/* the spreading description built from a PsyParam and a CbParam (500 bytes) */
typedef struct SpreadInfo {
	SceInt32 sfbCount;
	const SceInt32 *sfbWidth;
	const SceInt32 *sfbOffset;
	SceInt32 numCb;
	SceInt32 cbOffset[CB_MAX_BANDS + 1];
	const SceInt32 *cbWidth;
	SceInt32 lines;
	float lineScale;
	SceInt32 minSfbCount;
	SceInt32 mergeSfb;
} SpreadInfo;

/* index of the long and short block parameters in PsyConfig */
enum { PSY_LONG, PSY_SHORT, PSY_BLOCK_KINDS };

#define MDCT_LONG_LENGTH	1024
#define MDCT_SHORT_LENGTH	128

/* the long and short partitions together; the threshold channel keeps a pointer to the whole set */
typedef struct CbParamSet {
	CbParam longCb;
	CbParam shortCb;
	SceInt32 thrSetting;			/* set to 14 by __f98CreateThrChannel; nothing in libnaac reads it */
	SceInt32 shortToLongCb[CB_MAX_BANDS];
	SceUInt32 headerFlags;			/* NaacHeaderState.flags */
} CbParamSet;

/* tables of __f98Mdct, filled by __f98InitMdctTables */
typedef struct LongMdctTables {
	SceInt32 bitReverse[MDCT_LONG_LENGTH / 2];
	float twiddle[MDCT_LONG_LENGTH];
	float preTwiddle[MDCT_LONG_LENGTH / 2 - 1];
	float postTwiddle[MDCT_LONG_LENGTH / 2];
} LongMdctTables;

typedef struct ShortMdctTables {
	SceInt32 bitReverse[MDCT_SHORT_LENGTH / 2];
	float twiddle[MDCT_SHORT_LENGTH];
	float preTwiddle[MDCT_SHORT_LENGTH / 2 - 1];
	float postTwiddle[MDCT_SHORT_LENGTH / 2];
} ShortMdctTables;

typedef struct PsyConfig {
	SceInt32 rateClass;
	PsyParam param[PSY_BLOCK_KINDS];
	CbParamSet cb;
	SpreadInfo spread[PSY_BLOCK_KINDS];
	SceInt32 noMaxSfb;
	WindowShapeSet windowShape[3];
	LongMdctTables longMdct;
	ShortMdctTables shortMdct;
} PsyConfig;

SceInt32 __f98CreateCbParam(CbParam *cb, NaacWork *memory, SceInt32 isShort, PsyParam *param,
			    SceInt32 fixedWidths, SceInt32 noBarkWeight);
void __f98MapShortToLongCb(SceInt32 numCb, const SceInt32 *shortOffset, const SceInt32 *longOffset, SceInt32 *map);
void __f98PreEchoControl(const float *threshold, const float *lastThreshold, const float *olderThreshold,
			 const float *ratio, SceInt32 numCb, float *result, float minRatio, float olderRatio);
void __f98CalcThreshold(const CbParam *cb, const float *tonality, const float *energy, float *threshold,
			float noiseSnr);
void __f98SpreadEnergy(const float *energy, const float *tonalEnergy, SceInt32 numCb, const CbSpreading *spreading,
		       float *spreadEnergy, float *spreadTonalEnergy);
void __f98CalcTonality(const float *energy, const float *tonalEnergy, SceInt32 numCb, float *tonality);
void __f98InitSpreadInfo(SpreadInfo *info, const PsyParam *param, const CbParam *cb);
void __f98InitMdctTables(SceInt32 *bitReverse, float *twiddle, float *preTwiddle, float *postTwiddle, SceInt32 length);
SceInt32 __f98InitPsyConfiguration(void *psych, NaacWork *memory, PsyConfig *config, SceInt32 frameLength,
				   SceUInt32 bitRate, SceInt32 mode, float sampleRate, float reserved);
CbParamSet *__f98GetCbParamSet(PsyConfig *config);
PsyParam *__f98GetPsyBlockParam(PsyConfig *config);
SpreadInfo *__f98GetAdaptBlockParam(PsyConfig *config);

void __f98InitBlockShapes(SceInt32 shape[PSY_BLOCK_TYPES][2], SceInt32 longOnly);
SceInt32 __f98CreateSwitchControlChannel(void *psych, SwitchControl **result, NaacWork *memory, SceInt32 channel,
					 const PsyConfig *config);
SceInt32 __f98CreatePsyChannel(void *psych, PsyChannel **result, const PsyConfig *config, NaacWork *memory,
			       SceInt32 channel, SceInt32 frameLength, SceInt32 longOnly);

/* draft core memory layout */

/* sw_cont.c */
#define SWITCH_WINDOWS 8

struct SwitchControl {
	FloatFifoBuffer *fifo;
	const CbParam *cbParam;
	float *thresholdQuiet;
	float energy[SWITCH_WINDOWS];
	SceInt32 attack;
	SceInt32 lastAttack;
	SceInt32 attackIndex;
	SceInt32 lastAttackIndex;
	SceInt32 history[2];			/* cleared by __f98CreateSwitchControl; nothing in libnaac reads it */
	SceInt32 groupLength[SWITCH_WINDOWS];
	SceInt32 numGroups;
	SceInt32 nextGroupLength[SWITCH_WINDOWS];
	SceInt32 nextNumGroups;
};

const CbParam *__f98GetCbParam(const PsyConfig *config, SceInt32 blockType);
void __f98GetAttackBlockType(SceInt32 blockType, SceInt32 *next);
void __f98GetReleaseBlockType(SceInt32 blockType, SceInt32 *next);
void __f98SyncBlockSwitching(PsyChannel **channels, long *commonWindow, const SceInt32 pair[2], BlockType *blockType);

/* thr_chan.c: one block's band analysis (long block, or one short window) */
#define THR_SHORT_WINDOWS 8

typedef struct ThrBlock {
	float *lineWeight;
	float *energy;
	float *tonalEnergy;
	float *spreadEnergy;
	float *spreadTonalEnergy;
	float *tonality;
} ThrBlock;

typedef struct ThrChannel {
	CbParamSet *cb;
	PsyParam *param;
	SpreadInfo *spread;
	ThrBlock longBlock;
	ThrBlock shortBlock[THR_SHORT_WINDOWS];
} ThrChannel;

typedef struct ThrBlockMemory {
	float energy[CB_MAX_BANDS];
	float tonalEnergy[CB_MAX_BANDS];
	float spreadEnergy[CB_MAX_BANDS];
	float spreadTonalEnergy[CB_MAX_BANDS];
	float tonality[CB_MAX_BANDS];
} ThrBlockMemory;

typedef struct ThrShortMemory {
	float lineWeight[4 * MDCT_SHORT_LENGTH];
	ThrBlockMemory bands;
} ThrShortMemory;

typedef struct ThrChannelMemory {
	float lineWeight[2 * MDCT_LONG_LENGTH];
	ThrBlockMemory bands;
	ThrShortMemory shortWindow[THR_SHORT_WINDOWS];
} ThrChannelMemory;

typedef struct NaacHeaderState {
	SceInt32 lowpassDisabled;
	SceUInt32 flags;
} NaacHeaderState;

/* per-channel threshold state: the threshold history, then the long and short window thresholds */
#define THR_HISTORY 3
#define THR_SFB_PER_WINDOW 15

typedef struct ThrData {
	FloatFifoBuffer *history;
	SceInt32 unused;
	float *threshold;
	float *shortThreshold[THR_SHORT_WINDOWS];
	union {
		float longSfb[THR_SHORT_WINDOWS * THR_SFB_PER_WINDOW];
		float shortSfb[THR_SHORT_WINDOWS][THR_SFB_PER_WINDOW];
	} sfbThreshold;
} ThrData;

/* per-sfb energy and allowed distortion of the long block or the eight short windows (cod_chan.c) */
typedef struct ShortSfbValues {
	float energy[THR_SHORT_WINDOWS][THR_SFB_PER_WINDOW];
	float distortion[THR_SHORT_WINDOWS][THR_SFB_PER_WINDOW];
} ShortSfbValues;

SceInt32 __f98InterleaveShortSpectrum(const float *spectrum, SceInt32 sfbCount, const SceInt32 *sfbWidth,
				      SceInt32 numGroups, const SceInt32 *groupLength, SceInt32 length, float *interleaved);
SceInt32 __f98GroupShortSfbValues(PsyChannel *chan, const CodChannel *cod, const ShortSfbValues *values,
				  const float *spectrum, float *interleaved, float *groupedDistortion,
				  float *groupedEnergy, SceInt32 length);
SceInt32 __f98CreateThrData(ThrData **result, NaacWork *memory, SceInt32 channel, PsyConfig *config);
void __f98CalcLineWeight(SceInt32 blockType, const float *spectrum, SceInt32 line1500Hz, SceInt32 lowCbLine,
			 SceInt32 highCbLine, SceInt32 weightMode, float *lineWeight, float tonalFactor);
void __f98CalcBandEnergy(const float *spectrum, const float *lineWeight, SceInt32 numCb, SceInt32 lowCb,
			 const SceInt32 *width, float *energy, float *tonalEnergy, float tonalFactor);
void __f98CalcSfbThreshold(const SpreadInfo *spread, const float *threshold, const float *energy, float *sfbThreshold);
void __f98MapCbToSfb(const SpreadInfo *spread, const float *values, float *sfbValues);
void __f98CalcSfbDistortion(SceInt32 sfbCount, const float *sfbEnergy, const float *sfbThreshold, float *sfbDistortion);
SceInt32 __f98ComplexFft(float *data, SceInt32 points, SceInt32 sign);
SceInt32 __f98RealFft(float *data, SceInt32 length);
void __f98ClearSpectrum(float *spectrum, SceInt32 firstLine, SceInt32 lastLine);
void __f98CalcSfbEnergy(const float *spectrum, SceInt32 sfbCount, const SceInt32 *sfbWidth, float *sfbEnergy);
SceInt32 __f98TransformLongBlock(PsyChannel *chan, SceInt32 blockType, const LongMdctTables *tables);
SceInt32 __f98GroupShortWindows(PsyChannel *chan, float sampleRate);
SceInt32 __f98TransformShortBlocks(PsyChannel *chan, SceInt32 attack, const ShortMdctTables *tables);
SceInt32 __f98Mdct(const float *input, float *output, SceInt32 length, const SceInt32 *bitReverse,
		   const float *twiddle, const float *preTwiddle, const float *postTwiddle);
float floorf(float x) __attribute__((const));
float ceilf(float x) __attribute__((const));
SceInt32 __f98CalcLineWeights(ThrChannel *thr, PsyChannel *chan, SceInt32 blockType);
SceInt32 __f98CalcThrChannel(ThrChannel *thr, ThrData *data, PsyChannel *chan, TnsData *tns, SceInt32 blockType);
SceInt32 __f98CreateThrChannel(NaacHeaderState *psych, ThrChannel *thr, NaacWork *memory, PsyConfig *config);
void __f98SetSfbLineOffset(float offset);

/* loopmain.c: the quantization loop's state at its fixed place in the core memory */
#define LOOP_MAX_CHANNELS	9
#define AAC_CODEBOOK_BITS	4
#define AAC_SECT_BITS_LONG	5
#define AAC_SECT_ESC_LONG	((1 << AAC_SECT_BITS_LONG) - 1)
#define AAC_SECT_BITS_SHORT	3
#define AAC_SECT_ESC_SHORT	((1 << AAC_SECT_BITS_SHORT) - 1)
#define AAC_MAX_SFB_LONG	51
#define AAC_MAX_SFB_SHORT	15

#define QUANT_MAX_LINES		1024
#define QUANT_MAX_SFB		120
#define QUANT_GAIN_OFFSET	100
#define QUANT_MAX_GROUPS	8
#define AAC_CODEBOOKS		12

/* what merging a section with the next one would save, and how the merged section would be coded */
typedef struct MergeInfo {
	SceInt32 gain;
	SceInt32 codebook;
	SceInt32 sideBits;
	SceInt32 bits;
} MergeInfo;

typedef struct SectionCost {
	SceInt32 bandBits[QUANT_MAX_SFB][AAC_CODEBOOKS];
	MergeInfo merge[QUANT_MAX_SFB];
	SceInt32 sectionBitsLong[AAC_MAX_SFB_LONG + 1];
	SceInt32 sectionBitsShort[AAC_MAX_SFB_SHORT + 1];
} SectionCost;


/* noise to masking threshold ratios of one quantization attempt */
typedef struct QuantNoise {
	float ratio[QUANT_MAX_SFB];
	float maxRatio;
	SceInt32 numSfb;
	SceInt32 numDistortedSfb;
	float excessDistortion;
	float peakRatio;
} QuantNoise;

#define SECTION_BITS_UNKNOWN	0x1FFFFFFF
#define AAC_NOISE_HCB		13
#define SECTION_BIT_PARTS	5
#define SECTION_BITS_SIDE	0
#define SECTION_BITS_HUFFMAN	1
#define SECTION_BITS_SCALEFACTOR 2
#define SECTION_BITS_RESERVED	3
#define SECTION_BITS_PNS	4
#define AAC_ESC_LAV		16	/* largest value the escape codebook counts without an escape */
#define AAC_SF_DELTA_LAV	60	/* scalefactor deltas are coded -60..60 */
#define MERGE_GAIN_NOISE	(-42)	/* a noise section never merges with a coded one */
#define AAC_PNS_FIRST_BITS	9	/* the first noise energy is sent as a 9-bit PCM offset */

/* Huffman code lengths; the spectral tables pack two codebooks into one entry, the scalefactor table is indexed by
 * delta + AAC_SF_DELTA_LAV */
extern const SceInt32 huffLtab1_2[3][3][3][3];
extern const SceInt32 huffLtab3_4[3][3][3][3];
extern const SceInt32 huffLtab5_6[9][9];
extern const SceInt32 huffLtab7_8[8][8];
extern const SceInt32 huffLtab9_10[13][13];
extern const SceInt32 huffLtab11[17][17];
extern const SceInt32 huffLtabScf[2 * AAC_SF_DELTA_LAV + 1];
/* the paired length tables hold the first codebook in the upper half, the second in the lower half */
#define HUFF_HI(sum)	((sum) >> 16)
#define HUFF_LO(sum)	((sum) & 0xffff)
extern const SceUInt32 huffCtab1[3][3][3][3];
extern const SceUInt32 huffCtab2[3][3][3][3];
extern const SceUInt32 huffCtab3[3][3][3][3];
extern const SceUInt32 huffCtab4[3][3][3][3];
extern const SceUInt32 huffCtab5[9][9];
extern const SceUInt32 huffCtab6[9][9];
extern const SceUInt32 huffCtab7[8][8];
extern const SceUInt32 huffCtab8[8][8];
extern const SceUInt32 huffCtab9[13][13];
extern const SceUInt32 huffCtab10[13][13];
extern const SceUInt32 huffCtab11[17][17];
extern const SceUInt32 huffCtabScf[121];

/* counts one band in every codebook that can hold its largest value */
typedef void (*BandBitCounter)(const SceInt32 *lines, SceInt32 width, SceInt32 *bandBits);

/* one band's section before merging: its codebook, first band, band count and bits */
typedef struct SectionEntry {
	SceInt32 codebook;
	SceInt32 sfbStart;
	SceInt32 sfbCount;
	SceInt32 sideBits;
	SceInt32 bits;
} SectionEntry;

typedef struct SectionData {
	SceInt32 blockType;
	SceInt32 sfbPerGroup;
	SceInt32 maxSfbPerGroup;
	SceInt32 numGroups;
	SceInt32 numSections;
	SectionEntry entry[QUANT_MAX_SFB];
	SceInt32 bits[SECTION_BIT_PARTS];
} SectionData;

/* one quantization attempt: copied whole into QuantChannel.best when it beats the best so far */
typedef struct QuantState {
	SceInt32 blockType;
	SceInt32 scalefactor[QUANT_MAX_SFB];
	SceInt32 unused;
	SceInt32 globalGain;
	SceInt32 pnsPresent;
	SceInt32 pnsEnergy[QUANT_MAX_SFB];
	SceInt32 sfDelta[QUANT_MAX_SFB];
	SceInt8 changed[QUANT_MAX_SFB];
	SectionData section;
	QuantNoise noise;
	SceInt32 converged;
	SceInt32 convergedBits;
} QuantState;

typedef struct SfbLayout {
	const SceInt32 *offset;
	const SceInt32 *width;
	const float *threshold;
	const float *energy;
	SceInt32 peakLine[QUANT_MAX_SFB];
	float invThreshold[QUANT_MAX_SFB];
} SfbLayout;

/* main profile prediction side info; the encoder never makes one (always NULL), only the writers read it */
typedef struct NaacPredictionInfo {
	SceInt32 unread;		/* no reader */
	SceInt32 maxSfb;		/* prediction_used flags go up to here */
	SceInt32 present;		/* predictor_data_present */
	SceInt32 reset;			/* predictor_reset */
	SceInt32 resetGroup;		/* predictor_reset_group_number */
} NaacPredictionInfo;

/* PsyOutChannel.msUsed flags */
#define NAAC_MS_ON		0x01
#define NAAC_PREDICTION_USED	0x04	/* prediction_used, main profile only */
#define NAAC_MS_INTENSITY	0x10	/* never set; written as a used band but excludes "all bands" */

typedef struct QuantChannel {
	SceInt32 rateClass;
	SceInt32 blockType;
	SceInt32 windowShape;
	SceInt32 numGroups;
	SceInt32 groupLength[QUANT_MAX_GROUPS];
	float absSpectrum[QUANT_MAX_LINES];
	SceInt32 sign[QUANT_MAX_LINES];
	float powSpectrum[QUANT_MAX_LINES];
	SfbLayout sfb;
	SceInt32 numLines;
	SceInt32 numSfb;
	SceInt32 sfbCount;
	SceInt32 sfbPerGroup;
	SceInt32 maxSfbPerGroup;
	const SceInt32 *msUsed;
	const NaacPredictionInfo *prediction;
	TnsData *tns;
	SceInt32 commonWindow;
	SceInt32 numInnerLoops;
	SceInt32 numGainSteps;
	SceInt32 numRefinements;
	SceInt32 quantized[QUANT_MAX_LINES];
	QuantState current;
	QuantState best;
	SceInt32 usedBits;
	SceInt32 bandwidthLines;
	SceInt32 groupSfbStart[QUANT_MAX_GROUPS];
	SceInt32 groupLineStart[QUANT_MAX_GROUPS];
	SceInt32 groupSfbEnd[QUANT_MAX_GROUPS];
	SceInt32 groupLineEnd[QUANT_MAX_GROUPS];
} QuantChannel;

typedef struct LoopKernel {
	SceInt32 numChannels;
	SceInt32 mode;
	QuantChannel *channel[LOOP_MAX_CHANNELS];
	SceInt32 numOuterLoops;
	SectionCost sectionCost;
} LoopKernel;


struct NaacChannelMapping;

SceInt32 __f98CreateLoopKernel(void *encoder, LoopKernel **result, const PsyConfig *config,
			       const struct NaacChannelMapping *mapping, NaacWork *memory, SceInt32 mode);
void __f98InitSectionBits(SectionCost *cost);
struct PsyOutChannel;

SceInt32 __f98AdvanceLoopKernel(LoopKernel *kernel, struct PsyOutChannel *const *psyOut, const struct ElementMap *map,
				const SceInt32 *targetBits);
SceInt32 __f98InitQuantChannel(QuantChannel *chan, struct PsyOutChannel *psyOut, SceInt32 mode);
SceInt32 __f98PrepareQuantSpectrum(const float *spectrum, float *absSpectrum, SceInt32 *sign, float *powSpectrum,
				   SceInt32 blockType, SceInt32 frameLength, SceInt32 bandwidthLines, SceInt32 numGroups,
				   const SceInt32 *groupLength);
SceInt32 __f98InitSfbLayout(const float *powSpectrum, SceInt32 sfbCount, const SceInt32 *sfbWidth,
			    const SceInt32 *sfbOffset, const float *sfbEnergy, const float *sfbThreshold,
			    SceInt32 numLines, SfbLayout *sfb, SceInt32 blockType, SceInt32 bandwidthLines,
			    SceInt32 numGroups, const SceInt32 *groupLength, SceInt32 *groupSfbStart,
			    SceInt32 *groupLineStart, SceInt32 *groupSfbEnd, SceInt32 *groupLineEnd);
void __f98InitQuantState(SceInt32 numSfb, SceInt32 blockType, const SfbLayout *sfb, const SceInt32 *pnsEnergy,
			 QuantState *state, const float *powSpectrum);
SceInt32 __f98RunInnerLoop(LoopKernel *kernel, const struct ElementMap *map, const SceInt32 *targetBits);
SceInt32 __f98CountChannelBits(SectionCost *cost, QuantChannel *chan, SceInt32 final);
void __f98QuantizeChangedBands(SceInt32 numSfb, const SfbLayout *sfb, SceInt32 globalGain, const SceInt32 *scalefactor,
			       const float *powSpectrum, SceInt32 *quantized, const SceInt8 *changed);
SceInt32 __f98CountSpectrumBits(SectionCost *cost, const SceInt32 *lines, const SceInt32 *scalefactor,
				const SceInt32 *pnsEnergy, SceInt32 blockType, SceInt32 sfbCount, SceInt32 maxSfbPerGroup,
				SceInt32 numGroups, const SfbLayout *sfb, SectionData *section, const SceInt32 *quantized);
SceInt32 __f98CountChangedSpectrumBits(SectionCost *cost, const SceInt32 *lines, const SceInt32 *scalefactor,
				       const SceInt32 *pnsEnergy, SceInt32 blockType, SceInt32 sfbCount,
				       SceInt32 maxSfbPerGroup, SceInt32 numGroups, const SfbLayout *sfb,
				       SectionData *section, const SceInt8 *changed, const SceInt32 *quantized);
void __f98CountBandBits(const SceInt32 *lines, SceInt32 width, SceInt32 maxValue, SceInt32 *bandBits);
void __f98CalcMergeGain(const SectionCost *cost, const SectionData *section, const SceInt32 *sideInfoTab, MergeInfo *merge,
			SceInt32 first, SceInt32 second);
void __f98MergeSections(SectionCost *cost, SectionData *section, SceInt32 blockType);
void __f98CountSideBits(const SceInt32 *lines, const SceInt32 *scalefactor, const SceInt32 *pnsEnergy,
			const SfbLayout *sfb, SectionData *section);
SceInt32 __f98SearchScalefactors(SceInt32 numSfb, const float *powSpectrum, const float *absSpectrum,
				 const SfbLayout *sfb, QuantNoise *noise, SceInt32 mode, QuantState *state);
SceInt32 __f98EvaluateQuantChannel(QuantChannel *chan);
SceInt32 __f98RefineScalefactors(QuantChannel *chan);
float __f98GetMaxNoise(SceInt32 count, const QuantNoise *const *noise);
void __f98QuantizeSpectrum(SceInt32 numSfb, const SfbLayout *sfb, SceInt32 globalGain, const SceInt32 *scalefactor,
			   const float *powSpectrum, SceInt32 *quantized);
void __f98CalcDistortion(SceInt32 numSfb, const SfbLayout *sfb, SceInt32 globalGain, const SceInt32 *scalefactor,
			 const SceInt32 *index, const float *absSpectrum, float *distortion);
void __f98CalcNoiseRatio(SceInt32 numSfb, const SfbLayout *sfb, QuantNoise *noise, const float *distortion);
void __f98InitQuantTables(void);
SceUInt32 __f98QuantizePeakLine(SceInt32 band, const float *spectrum, const SfbLayout *sfb, SceInt32 globalGain,
				const SceInt32 *scalefactor);


/* cod_chan.c */
struct CodChannel {
	SpreadInfo *adaptParam;
	PsyParam *psyParam;
};

SceInt32 __f98CreateCodChannel(CodChannel *cod, PsyConfig *config);
SceInt32 __f98CalcCodChannel(const CodChannel *cod, ShortSfbValues *values, SceInt32 blockType, float *spectrum,
			     const float *threshold);
SceInt32 __f98RecalcCodChannel(const CodChannel *cod, ShortSfbValues *values, SceInt32 blockType, float *spectrum,
			       const float *threshold);

typedef struct PsySpectrum {
	SceInt32 blockType;
	float spectrum[1024];
} PsySpectrum;

/* ms_chan.c */
typedef struct MSChannel {
	SceInt32 blockType;
	CbParamSet *cb;
	PsyParam *psyParam;
	SpreadInfo *adaptParam;
	SceInt32 midBlockType;
	SceInt32 sideBlockType;
} MSChannel;

SceInt32 __f98CreateMSChannel(PsyConfig *config, MSChannel **result);
SceInt32 __f98AdvanceMSChannel(MSChannel *ms, PsyChannel *chan[2], const ThrChannel *thrChannel, ThrData *thr[2],
			       PsySpectrum *spectrum[2], float *mid, float *side, ShortSfbValues values[2],
			       CodChannel *cod);

/* psychoacoustic output of one channel, handed to the quantizer (7540 bytes) */
#define PSY_OUT_MAX_SFB	(THR_SHORT_WINDOWS * THR_SFB_PER_WINDOW)

typedef struct PsyOutChannel {
	SceInt32 commonWindow;
	SceInt32 windowShape;
	SceInt32 blockType;
	SceInt32 frameLines;
	SceInt32 sfbCount;
	SceInt32 sfbPerGroup;
	SceInt32 maxSfbPerGroup;
	SceInt32 numGroups;
	SceInt32 groupLength[SWITCH_WINDOWS];
	SceInt32 sfbWidth[PSY_OUT_MAX_SFB];
	SceInt32 sfbOffset[PSY_OUT_MAX_SFB + 1];
	float spectrum[MDCT_LONG_LENGTH];
	float sfbEnergy[2 * PSY_OUT_MAX_SFB];
	float sfbDistortion[PSY_OUT_MAX_SFB];
	float sfbPe[PSY_OUT_MAX_SFB];
	float pe;
	SceInt32 msUsed[PSY_OUT_MAX_SFB];
	const NaacPredictionInfo *prediction;
	TnsData *tns;
	const SceInt32 *pnsEnergy;
} PsyOutChannel;

/* psymain.c: the coded elements as the channel mapping (cm_utils.c) describes them; the ids are AAC's */
enum { NAAC_ELEMENT_SCE, NAAC_ELEMENT_CPE, NAAC_ELEMENT_CCE, NAAC_ELEMENT_LFE, NAAC_ELEMENT_DSE };

typedef struct NaacSingleElement {
	SceInt32 type;
	SceInt32 instanceTag;
	SceInt32 channel;
	SceInt32 quantGroup;
	SceInt32 encodeGroup;
	SceInt32 tnsEnabled;
	SceInt32 rateFlag;		/* the setup's rate mode was 0 */
	SceInt32 msFlag;		/* the setup's NAAC_TOOL_MS bit */
} NaacSingleElement;

typedef struct NaacPairElement {
	SceInt32 type;
	SceInt32 instanceTag;
	SceInt32 channel[2];
	SceInt32 quantGroup[2];
	SceInt32 encodeGroup[2];
	SceInt32 commonWindowMode;
	SceInt32 msEnabled;
	SceInt32 tnsEnabled[2];
	SceInt32 rateFlag[2];
	SceInt32 msFlag[2];
} NaacPairElement;

union NaacElementInfo;

/* one coupling target; gain[0] is its gain element list's common gain (none for the first target), gain[1] the
 * second list of a channel pair target */
typedef struct NaacCoupledElement {
	SceInt32 gain[2];
	const union NaacElementInfo *element;
} NaacCoupledElement;

typedef struct NaacCouplingElement {
	SceInt32 type;
	SceInt32 instanceTag;
	SceInt32 channel;
	SceInt32 quantGroup;
	SceInt32 encodeGroup;
	SceInt32 tnsEnabled;
	SceInt32 rateFlag;
	SceInt32 msFlag;
	SceInt32 indSwitch;		/* ind_sw_cce_flag */
	SceInt32 domain;		/* cc_domain */
	SceInt32 gainSign;		/* gain_element_sign */
	SceInt32 gainScale;		/* gain_element_scale */
	SceInt32 numCoupled;
	const NaacCoupledElement *coupled;
} NaacCouplingElement;

typedef union NaacElementInfo {
	SceInt32 type;
	NaacSingleElement single;
	NaacPairElement pair;
	NaacCouplingElement coupling;
} NaacElementInfo;

typedef struct NaacChannelMapping {
	SceInt32 channelMode;
	SceInt32 channelConfig;
	SceInt32 numElements;
	SceInt32 numChannels;
	SceInt32 numChannelsEff;
	NaacElementInfo **elements;
} NaacChannelMapping;

/* cm_utils.c: the mapping's element table; configurations above stereo write past both arrays, as Sony's does */
typedef struct NaacMappingMemory {
	NaacElementInfo *element[NAAC_CORE_CHANNELS];
	NaacElementInfo storage[NAAC_CORE_CHANNELS];
} NaacMappingMemory;

/* bitbuf.c */
typedef struct NaacBitBuf {
	SceUInt32 *data;
	SceInt32 readPos;
	SceInt32 writePos;
	SceInt32 size;
	SceInt32 crcLength;
	SceInt32 crcRemaining;
	SceUInt16 crcRegister;
	SceUInt16 crcMask;
	SceUInt16 crcPolynomial;
} NaacBitBuf;

/* the bit buffers naacGetBitBuffer hands out, in the core memory */
enum {
	NAAC_BITBUF_FRAME,		/* the bitstream encoder's frame */
	NAAC_BITBUF_ADIF,		/* the ADIF header */
	NAAC_BITBUF_PCE,		/* the program_config_element */
	NAAC_BITBUF_COPYRIGHT,		/* the copyright_id */
	NAAC_BITBUF_COUNT
};

typedef struct NaacBitBufMemory {
	NaacBitBuf buffer[NAAC_BITBUF_COUNT];
	SceUInt32 frame[416];
	SceUInt32 adif[33];
	SceUInt32 programConfig[33];
	SceUInt32 copyright[3];
} NaacBitBufMemory;

/* bit_fram.c: frame size and bit reservoir */
#define BIT_FRAME_MAX_CHANNEL_BITS	6144
#define BIT_FRAME_MODE_UNSUPPORTED	5
#define NAAC_ERR_FRAME_MODE		(-6)

typedef struct BitFrame {
	SceInt32 reservoirSize;
	SceInt32 bitRate;
	SceInt32 frameLength;
	SceInt32 sampleRate;
	SceInt32 mode;
	SceInt32 reservoirBits;
	SceInt32 maxReservoirBits;
	SceInt32 padding;
} BitFrame;

typedef struct FrameBits {
	SceInt32 frameBytes;
	SceInt32 paddingByte;
	SceInt32 unused;
	SceInt32 reservoirBits;
	SceInt32 maxReservoirBits;
} FrameBits;

SceInt32 __f98InitFrameInfo(void *encoder, BitFrame **result, SceInt32 bitRate, SceInt32 maxBitRate,
			    SceInt32 numChannels, SceInt32 coupledChannels, SceInt32 sampleRate, SceInt32 frameLength,
			    SceInt32 mode, SceInt32 lfeChannels);
SceInt32 __f98GetFrameBits(BitFrame *frame, FrameBits *bits);
SceInt32 __f98UpdateBitReservoir(BitFrame *frame, SceInt32 unusedBits);

/* bit_enc.c: the bitstream encoder; Create keeps it and its element copies in the core memory */
typedef struct NaacBitstreamEncoder {
	SceInt32 streamType;
	SceInt32 sampleRate;
	SceInt32 samplingFrequencyIndex;
	NaacChannelMapping mapping;
	SceInt32 reservedBits;
	SceInt32 numChannels;
	SceInt32 bitresAdjust;
	SceInt32 equalDistribution;	/* the header state's flag: every channel gets an equal share */
	PsyConfig *config;
	SceInt32 blockType[LOOP_MAX_CHANNELS];
	float pe[LOOP_MAX_CHANNELS];
	float bitFactor[LOOP_MAX_CHANNELS];
	SceInt32 sideInfoBits;
	SceInt32 frameBits;
	SceInt32 availableBits;
	SceInt32 usedBits;
	SceInt32 fillBits;
	SceInt32 writtenFillBits;
	SceInt32 alignBits;
	SceInt32 targetBits[LOOP_MAX_CHANNELS];
	BitFrame *frame;
	FrameBits frameInfo;
	SceInt32 adts;
	SceInt32 protection;
	SceInt32 numRawBlocks;
	SceUInt32 originalCopy;
	SceUInt32 home;
	SceInt32 bufferFullness;
	SceInt32 headerStart;
	SceInt32 blockCount;
	SceInt32 profile;
	NaacBitBuf *bitBuf;
} NaacBitstreamEncoder;


enum { PSY_COMMON_WINDOW_OFF, PSY_COMMON_WINDOW_ON, PSY_COMMON_WINDOW_SYNC };

#define PSY_MAX_CHANNELS	9
#define PSY_MAX_PAIRS		4

typedef struct PsyPairElement {
	SceInt32 channel[2];
	long commonWindow;
	SceInt32 syncBlockSwitching;
	SceInt32 msEnabled;
	MSChannel *ms;
	PsyChannel *psyChannel[2];
	ThrData *thrData[2];
	PsySpectrum *spectrum[2];
} PsyPairElement;

/* the channels grouped for quantization; the loop kernel and the bitstream encoder walk it by group */
typedef struct ElementMap {
	SceInt32 numQuantGroups;
	SceInt32 quantGroup[PSY_MAX_CHANNELS];
	SceInt32 channelQuantGroup[PSY_MAX_CHANNELS];
	SceInt32 channelInPair[PSY_MAX_CHANNELS];
	SceInt32 quantGroupSize[PSY_MAX_CHANNELS];	/* indexed by the position of the group's first channel */
	SceInt32 quantGroupChannel[PSY_MAX_CHANNELS];
} ElementMap;

typedef struct Psychoacoustic {
	SceInt32 numChannels;
	SceInt32 frameLength;
	PsyConfig config;
	ThrChannel thr;
	TnsConfig tnsConfig;
	CodChannel cod;
	PsyChannel *psyChannel[PSY_MAX_CHANNELS];
	PsySpectrum *spectrum[PSY_MAX_CHANNELS];
	ThrData *thrData[PSY_MAX_CHANNELS];
	TnsData *tns[PSY_MAX_CHANNELS];
	PsyOutChannel *psyOut[PSY_MAX_CHANNELS];
	PsyOutChannel *msOut[PSY_MAX_CHANNELS];
	BlockType blockType[PSY_MAX_CHANNELS];
	ElementMap map;
	SceInt32 numPairs;
	PsyPairElement pair[PSY_MAX_PAIRS];
	SceInt32 numEncodeGroupChannels;
	SceInt32 encodeGroupSize[PSY_MAX_CHANNELS];	/* indexed like quantGroupSize */
	SceInt32 encodeGroupChannel[PSY_MAX_CHANNELS];
} Psychoacoustic;

SceInt32 __f98CreatePsychoacoustic(void *psych, NaacWork *memory, Psychoacoustic *psy, SceInt32 numChannels,
				   SceInt32 frameLength, SceUInt32 bitRate, NaacChannelMapping *mapping, float sampleRate,
				   float reserved);
SceInt32 naacAdvancePsychoacoustic(Psychoacoustic *psy, const float *input);

/* M/S band decision by perceptual entropy */
void __f98DecideMSStereo(PsyOutChannel *left, PsyOutChannel *right, const float *midSpectrum,
			 const float *midDistortion, const float *midEnergy, const float *sideSpectrum,
			 const float *sideDistortion, const float *sideEnergy);

SceInt32 __f98BuildPsyOut(PsyOutChannel *out, const PsyConfig *config, SceInt32 reserved, PsyChannel *chan,
			  const CodChannel *cod, const ShortSfbValues *values, TnsData *tns, const PsySpectrum *spectrum,
			  SceInt32 length);

SceInt32 __f98GetPsySpectrum(PsySpectrum *out, const PsyChannel *chan, SceInt32 length, SceInt32 blockType);



void __f98AdjustPeMinMax(SceInt32 *peMin, SceInt32 *peMax, SceInt32 maxBitresBits, float pe, float factor);
float __f98CalcBitresFactor(SceInt32 bitresBits, SceInt32 maxBitresBits, ThrParam *longState,
			    ThrParam *shortState, SceInt32 windowSequence, SceInt32 adjust, float pe);

SceInt32 __f98CalcGainStep(SceInt32 bits, SceInt32 targetBits, SceInt32 lines);

#endif
