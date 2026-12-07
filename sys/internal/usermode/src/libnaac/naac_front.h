#ifndef NAAC_FRONT_H
#define NAAC_FRONT_H

#include "naac_core.h"

struct NaacProgramConfig;

/* the front end's types (sce_aacenc and the wrappers) */

#define NAAC_MAGIC			0x4341414EU	/* "NAAC" */
#define NAAC_FRAME_LENGTH		1024
#define NAAC_COMMENT_MAX		254
#define NAAC_RESAMPLE_MAX		9216	/* 8 channels plus the filter history */

typedef void (*NaacPcmConverter)(float *dst, const void *src, SceInt32 count);

/* one row of the bit-rate/sample-rate tool table */
typedef struct NaacRateMode {
	SceInt32 minBitRate;
	SceInt32 maxBitRate;
	float minSampleRate;
	float sampleRate;
	float maxSampleRate;
	SceUInt32 tools;
} NaacRateMode;

typedef struct NaacRateLimit {
	SceUInt32 headerType;		/* option 0 */
	float sampleRate;		/* option 2 */
	SceUInt32 useLowpass;		/* option 8 */
} NaacRateLimit;

#define NAAC_TOOL_IS		0x2
#define NAAC_TOOL_TNS		0x4
#define NAAC_TOOL_MS		0x8

typedef struct NaacSetup {
	struct NaacRateLimit *limit;
	float sampleRate;
	SceInt32 bitRate;
	SceUInt32 tools;
	SceInt32 mode;
	NaacChannelMapping mapping;
} NaacSetup;

#define NAAC_PUBLIC_ERROR_BASE	0x806B0000

typedef struct NaacCopyright {
	SceUChar8 id[9];
	SceUChar8 pad[3];		/* copied separately by the public wrapper */
} NaacCopyright;

/* matrix_mixdown_idx_present, matrix_mixdown_idx and pseudo_surround_enable of the program config element */
typedef struct NaacMatrixMixdown {
	SceUInt32 present;
	SceUInt32 index;
	SceUInt32 pseudoSurroundEnable;
} NaacMatrixMixdown;

typedef struct NaacEncoderParam {
	SceInt32 numChannels;
	SceInt32 sampleRate;
	SceInt32 bitRate;
	float bandwidth;
	SceInt32 headerType;
	SceUInt32 useTns;
	SceUInt32 useMs;
	SceUInt32 useLowpass;
	const SceInt32 *channelMap;
	const SceInt32 *channelLimit;
	const SceChar8 *comment;
	SceInt32 copyrightIdPresent;
	NaacCopyright copyright;
	SceUInt32 originalCopy;
	SceUInt32 home;
	SceInt32 dualMono;
	NaacMatrixMixdown mixdown;
	SceInt32 quality;
} NaacEncoderParam;

typedef struct NaacHandle {
	SceUInt32 magic;
	SceInt32 initialized;
	struct NaacCoreInstance *core;
	SceInt32 coreStatus;
	struct NaacCoreInfo *coreInfo;
	NaacSetup *setup;
	NaacRateLimit *limit;
	SceInt32 numChannels;
	SceInt32 flushFrames;
	SceInt32 delay;
	SceInt32 channelMap[9];
	SceInt32 channelLimit[9];
	SceUInt8 *adifHeader;
	SceInt32 adifHeaderSize;
	SceUInt8 *programConfig;
	SceInt32 programConfigSize;
	SceChar8 *comment;
	SceUInt8 *plainProgramConfig;
	SceInt32 plainProgramConfigSize;
	SceInt32 pcmFormat;
	SceInt32 bytesPerSample;
	NaacPcmConverter convert;
	struct NaacResampler *resampler;
	SceInt32 highBitRate;
	SceInt32 pcmCount;
	float *pcm;
	SceInt32 pcmSize;
	float ratio;
	float cutoff;
	float phase;
	SceInt32 filterOrder;
	float beta;
	SceInt32 filterMode;
	struct NaacHeaderState *headerState;
	struct NaacWork *work;
} NaacHandle;

#define NAAC_HEADER_RAW		0
#define NAAC_HEADER_ADIF	1
#define NAAC_HEADER_ADTS	2

/* ---- the Sony platform layer ---- */

/* the frame sizes reported by the PCM format setter */
typedef struct NaacFrameSize {
	SceInt32 inputBytes;
	SceInt32 maxOutputBytes;
} NaacFrameSize;

/* ---- callees in other files ---- */
struct NaacHeaderState *naacGetHeaderState(struct NaacWork *work, SceInt32 index);
void naacClearHeaderState(struct NaacHeaderState *state);
void naacResamplerReset(struct NaacResampler *resampler);
void __f98aacClose(NaacSetup *setup);
SceInt32 __f98aacSetOption(NaacRateLimit *limit, SceInt32 option, const void *value);
SceInt32 __f98aacInitOptions(NaacRateLimit **limit);
SceInt32 __f98aacOpen(struct NaacHeaderState *headerState, struct NaacCoreInstance **core,
	NaacSetup *setup, void *work, const SceInt32 *channelIndex, const SceInt32 *channelStride,
	const NaacCopyright *copyright, SceUInt32 originalCopy, SceUInt32 home, SceInt32 quality,
	float bandwidth);
SceInt32 __f98aacGetInfo(struct NaacCoreInstance *core, struct NaacCoreInfo **info);
SceInt32 __f98aacSetHeaderMode(struct NaacCoreInstance *core, SceInt32 mode, SceInt32 size,
	const SceUInt8 *data);
struct NaacBitBuf *__f98aacGetBitBuffer(struct NaacCoreInstance *core);
struct NaacBitBuf *naacGetBitBuffer(void *work, SceInt32 index, SceInt32 size);
void naacBitBufFlushCrc(struct NaacBitBuf *bb);
float naacKaiserBeta(float attenuation);
SceInt32 naacResamplerProcess(struct NaacResampler *resampler, const float *in, SceUInt32 inCount,
	float *out, SceUInt32 outCount);
SceInt32 naacEncodeFrame(struct NaacCoreInstance *core, float *in, SceInt32 flags, SceUInt8 *out,
	SceInt32 *outBytes, SceInt32 maxOut, void *work);
SceInt32 naacKaiserOrder(float transition, float beta);
SceInt32 naacResamplerInit(struct NaacResampler *resampler, SceInt32 numChannels, double ratio,
	double cutoff, double phase, double beta, SceInt32 order, SceInt32 mode);
SceInt32 __f98aacMakeDefinedProgramConfig(struct NaacProgramConfig *pce, const NaacChannelMapping *mapping,
	SceInt32 numSpeakers, SceInt32 numElements, const SceInt32 *order);
void __f98aacReleaseChannelMapping(NaacChannelMapping *mapping);
SceInt32 __f98aacInitChannelMappingFromConfiguration(NaacChannelMapping *mapping, NaacWork *memory,
						    SceUInt32 numChannels, SceInt32 constantRate, SceInt32 tns,
						    SceInt32 ms, SceInt32 intensity, SceInt32 dualMono);


/* the band-limiting resampler in front of the core */
typedef struct NaacFilterTap {
	float value;
	float delta;			/* to the next table entry, for the linear interpolation */
} NaacFilterTap;

typedef struct NaacResampler {
	double time;			/* where the next output frame falls between input frames */
	double step;			/* input frames per output frame */
	SceInt32 tableStep;		/* filter table entries per input frame, 9 bit fraction */
	SceInt32 windowLength;		/* input frames one output frame reads */
	SceInt32 windowCenter;		/* frames from the window start to the current frame */
	double halfWidth;		/* input frames each wing of the filter reaches */
	SceUInt32 unused;
	const NaacFilterTap *filter;
	SceInt32 delay;			/* frames of delay the filter adds */
	double ratio;			/* output rate / input rate */
	SceInt32 numChannels;
	SceUInt32 bufferedCount;	/* samples held in buffer */
	SceUInt32 bufferSize;
	SceUInt32 readPos;		/* next buffered sample the filter reads (bypass: next input sample) */
	SceUInt32 outPos;		/* samples written to the current output block */
	SceUInt32 inputPos;		/* samples taken from the current input block */
	float *buffer;
	SceInt32 flushed;		/* the input has ended; the buffer tail is zero */
	SceInt32 bypass;		/* copy the input through unfiltered */
	struct NaacResampler *self;	/* set while initialised */
} NaacResampler;

/* filled by __f98aacGetInfo: lives inside the core instance */
typedef struct NaacCoreInfo {
	float sampleRate;
	float bandwidth;
	SceInt32 maxOutputBytes;	/* 768 per channel */
	SceInt32 delay;
	SceInt32 bitRate;
	SceInt32 profile;
	SceInt32 samplingFrequencyIndex;
	SceInt32 maxFrameBits;
} NaacCoreInfo;

/* the stream header the bitstream encoder writes in front of each frame (__f98aacSetHeaderMode) */
typedef struct NaacCoreHeader {
	SceInt32 mode;
	const SceUInt8 *data;
	SceInt32 size;
} NaacCoreHeader;

struct NaacBitstreamEncoder;

/* the mp2aac core instance (aacencifc.c) */
typedef struct NaacCoreInstance {
	Psychoacoustic psy;
	LoopKernel *loop;
	SceUInt32 unusedAfterLoop;
	struct NaacBitstreamEncoder *bitstream;
	float *input;			/* the deinterleaved frame, frameLength samples per channel */
	SceInt32 numChannels;
	SceInt32 frameLength;
	SceInt32 channelIndex[9];	/* the channel's first sample in the interleaved input */
	SceInt32 channelStride[9];	/* samples between two of the channel's input samples */
	NaacCoreInfo info;
	struct NaacBitBuf *copyright;	/* the copyright_id bits */
	NaacCoreHeader header;
	SceUInt32 unusedAfterHeader;
} NaacCoreInstance;

/* bit_enc.c */
SceInt32 __f98CreateBitstreamEncoder(struct NaacHeaderState *state, NaacBitstreamEncoder **result, PsyConfig *config,
	NaacWork *memory, SceInt32 sampleRate, SceInt32 bitRate, SceInt32 frameLength, SceInt32 reservedBits,
	SceInt32 profile, const NaacChannelMapping *mapping, SceInt32 streamType, SceInt32 adts, SceInt32 protection,
	SceUInt32 originalCopy, SceUInt32 home);
SceInt32 __f98AdvanceBitstreamEncoder(NaacBitstreamEncoder *encoder, PsyOutChannel *const *psyOut,
	const ElementMap *map, const BlockType *blockType, SceInt32 ancillaryBits, SceInt32 *targetBits,
	const NaacCoreHeader *header, SceInt32 maxFrameBits);
SceInt32 __f98WriteBitstream(NaacBitstreamEncoder *encoder, const LoopKernel *loop, struct NaacBitBuf *copyright,
	SceInt32 *written, SceUInt8 *out, const NaacCoreHeader *header, SceInt32 mode, struct NaacWork *work);
struct NaacBitBuf *__f98GetBitstreamBitBuffer(NaacBitstreamEncoder *encoder);

/* the caller's work memory: one block, every region at a fixed offset */
/* the whole work area the caller hands to the encoder: the front end's objects, then the core's */
struct NaacWork {
	union {
		NaacHandle handle;
		SceUInt8 handleArea[0x200];
	};
	NaacCoreInstance core;
	NaacResampler resampler;
	SceUInt8 adifHeader[128];
	SceUInt8 programConfig[128];
	SceUInt8 plainProgramConfig[128];
	SceChar8 comment[256];
	float pcm[2048];
	float coreInput[2048];
	NaacRateLimit rateLimit;
	NaacSetup setup;
	NaacMappingMemory mapping;
	NaacBitstreamEncoder bitstream;
	NaacMappingMemory bitstreamMapping;
	BitFrame bitFrame;
	LoopKernel loopKernel;
	QuantChannel quantChannel[NAAC_CORE_CHANNELS];
	ThrData thrData[NAAC_CORE_CHANNELS];
	TnsData tns[NAAC_CORE_CHANNELS][2];		/* by element, then by channel of a pair */
	PsySpectrum spectrum[NAAC_CORE_CHANNELS];
	float threshold[NAAC_CORE_CHANNELS][CB_MAX_BANDS];
	float shortThreshold[NAAC_CORE_CHANNELS][THR_SHORT_WINDOWS][CB_MAX_BANDS];
	ThrChannelMemory thr;
	PsyChannel psyChannel[NAAC_CORE_CHANNELS];
	SwitchControl switchControl[NAAC_CORE_CHANNELS];
	float switchThreshold[NAAC_CORE_CHANNELS][CB_MAX_BANDS];
	MSChannel ms[NAAC_CORE_CHANNELS];		/* by element */
	PsyOutChannel psyOut[NAAC_CORE_CHANNELS];
	PsyOutChannel msOut[NAAC_CORE_CHANNELS][2];	/* by channel pair */
	FloatModuloBuffer modulo[NAAC_CORE_CHANNELS];
	float moduloStorage[NAAC_CORE_CHANNELS][3136];
	float longSpreading[8192];
	float shortSpreading[4096];
	NaacBitBufMemory bitBuf;
	FloatFifoMemory fifo[NAAC_CORE_CHANNELS];
	NaacHeaderState headerState[2];
	SceUInt8 crcFrame[454512 - 446316];	/* the frame bytes the ADTS CRC is computed over */
};


/* the core's program_config_element */
#define NAAC_PCE_MAX_ELEMENTS	16

/* program_config_element(): the elements of each speaker group, as prconfig.c sorts them */
typedef struct NaacProgramConfig {
	SceInt32 profile;
	SceInt32 samplingFrequencyIndex;
	SceInt32 elementInstanceTag;
	SceInt32 numFront;
	SceInt32 numSide;
	SceInt32 numBack;
	SceInt32 numLfe;
	SceInt32 numAssocData;
	SceInt32 numCc;
	const SceChar8 *comment;
	NaacElementInfo *front[NAAC_PCE_MAX_ELEMENTS];
	NaacElementInfo *side[NAAC_PCE_MAX_ELEMENTS];
	NaacElementInfo *back[NAAC_PCE_MAX_ELEMENTS];
	NaacElementInfo *lfe[NAAC_PCE_MAX_ELEMENTS];
	NaacElementInfo *assocData[NAAC_PCE_MAX_ELEMENTS];
	NaacElementInfo *cc[NAAC_PCE_MAX_ELEMENTS];
} NaacProgramConfig;

/* bitbuf.c: NaacBitBuf is in core/naac_core.h */

#define NAAC_CRC_POLYNOMIAL	0x8005
#define NAAC_CRC_MAX_REGIONS	100
#define NAAC_CRC_LONG_BYTES	24	/* single channel elements: the first 192 bits */
#define NAAC_CRC_SHORT_BYTES	16	/* the second channel of a pair: the first 128 bits */

enum {
	NAAC_CRC_REGION_BYTES = 1,	/* whole bytes only */
	NAAC_CRC_REGION_BITS,
	NAAC_CRC_REGION_BITS_TOO,
	NAAC_CRC_REGION_LONG,		/* NAAC_CRC_LONG_BYTES, zero padded */
	NAAC_CRC_REGION_SHORT,		/* NAAC_CRC_SHORT_BYTES, zero padded */
};

typedef struct NaacCrcRegion {
	SceInt32 start;
	SceInt32 end;
	SceInt32 untraced;
	SceInt32 type;
} NaacCrcRegion;

typedef struct NaacCrcInfo {
	SceInt32 untracedHead[2];
	SceInt32 numRegions;
	SceInt32 untracedArea[101];
	NaacCrcRegion region[NAAC_CRC_MAX_REGIONS];
	SceUInt16 crc;
} NaacCrcInfo;

SceInt32 naacBitBufWrite(NaacBitBuf *bb, SceUInt32 value, SceInt32 count);
SceUInt32 naacBitBufRead(NaacBitBuf *bb, SceInt32 count);
SceInt32 naacBitBufGetValidBits(const NaacBitBuf *bb);
SceInt32 naacBitBufWindRead(NaacBitBuf *bb, SceInt32 offset);
SceInt32 naacBitBufWindWrite(NaacBitBuf *bb, SceInt32 offset);
void naacBitBufSetCrcRegister(NaacBitBuf *bb, SceUInt16 value);
void naacBitBufSetCrcPolynomial(NaacBitBuf *bb, SceUInt16 polynomial, SceUInt16 mask);
SceUInt16 naacBitBufGetCrcRegister(const NaacBitBuf *bb);
void naacBitBufStartCrc(NaacBitBuf *bb, SceInt32 count);
void naacBitBufSetCrcLength(NaacBitBuf *bb, SceInt32 length);

extern NaacCrcInfo naacCrcInfo;

/* bit_aac.c */
SceInt32 __f98encodeADIFHeader(NaacBitBuf *bb, SceInt32 bitRate, SceInt32 numPce, const struct NaacProgramConfig *pce,
			       const NaacCopyright *copyright, SceUInt32 originalCopy, SceUInt32 home, SceInt32 *bitsOut,
			       SceUInt32 matrixMixdownIdxPresent, SceUInt32 matrixMixdownIdx,
			       SceUInt32 pseudoSurroundEnable);
SceInt32 __f98encodeProgramConfigElement(const struct NaacProgramConfig *pce, SceInt32 tag, NaacBitBuf *bb,
					 SceInt32 *bitsOut, SceInt32 writeId, SceUInt32 matrixMixdownIdxPresent,
					 SceUInt32 matrixMixdownIdx, SceUInt32 pseudoSurroundEnable);
SceInt32 __f98encodeADTSHeader(NaacBitBuf *bb, SceInt32 frameLength, SceInt32 numBlocks, SceInt32 bufferFullness,
	SceInt32 profile, SceInt32 channelConfig, SceInt32 samplingFrequencyIndex, SceInt32 protection,
	SceInt32 crcRegister, SceInt32 privateBit, SceInt32 originalCopy, SceInt32 home, SceInt32 copyrightIdStart,
	NaacBitBuf *copyrightId, SceInt32 finalPass, const NaacChannelMapping *mapping, SceInt32 frameBytes,
	struct NaacWork *work);
void encodeGlobalGain(const QuantState *state, NaacBitBuf *bb);
void encodeIcsInfo(const QuantChannel *chan, const SectionData *section, NaacBitBuf *bb);
void encodeMSInfo(SceInt32 sfbCount, SceInt32 sfbPerGroup, SceInt32 maxSfb, const SceInt32 *msUsed, NaacBitBuf *bb,
	SceInt32 startSfb);
void encodeSectionData(const SectionData *section, NaacBitBuf *bb);
void encodeScaleFactorData(const SfbLayout *layout, const SectionData *section, const QuantState *state,
	const SceInt32 *quantized, NaacBitBuf *bb);
void encodePulseData(NaacBitBuf *bb);
void encodeTnsData(const TnsData *tns, NaacBitBuf *bb);
void encodeGainControlData(NaacBitBuf *bb);
void encodeSpectralData(const SfbLayout *layout, const SectionData *section, const SceInt32 *quantized,
	NaacBitBuf *bb);
SceInt32 naacCalcCrc(const SceUInt8 *data, SceInt32 size, NaacCrcInfo *info);

/* the SceAacencInternal library: the encoder proper, in sce_aacenc.c */
SceInt32 SceAacencInternal_B3004C1B(NaacHandle *handle);
SceInt32 SceAacencInternal_71BDD121(NaacHandle **out, NaacWork *work);
SceInt32 SceAacencInternal_C867CE87(NaacHandle *handle, const NaacEncoderParam *param);
SceInt32 SceAacencInternal_C1876820(NaacHandle *handle);
SceInt32 SceAacencInternal_9EB15569(NaacHandle *handle, SceInt32 format, NaacFrameSize *size);
SceInt32 SceAacencInternal_C58CA5A8(NaacHandle *handle, SceInt32 *delay);
SceInt32 SceAacencInternal_88BF7DA5(NaacHandle *handle, SceUInt32 mode);
SceInt32 SceAacencInternal_B8BEEDE6(NaacHandle *handle, const void *in, SceInt32 inputBytes,
	SceUInt8 *out, SceInt32 *outBytes, SceInt32 maxOut);
SceInt32 SceAacencInternal_30D75275(NaacHandle *handle, SceUInt8 *out, SceInt32 *outBytes,
	SceInt32 maxOut);
SceInt32 SceAacencInternal_7EC218B7(NaacHandle *handle, void *buffer, SceInt32 *size);
SceInt32 SceAacencInternal_50891A4F(NaacHandle *handle, void *buffer, SceInt32 *size);
SceInt32 SceAacencInternal_118F588C(void);

#endif
