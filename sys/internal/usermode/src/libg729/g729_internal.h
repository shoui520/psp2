#ifndef SCE_G729_INTERNAL_H
#define SCE_G729_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

extern void *sceClibMemset(void *dst, int ch, SceSize len);

/* SceG729 error codes */
#define SCE_G729_OK                     0
#define SCE_G729_ERROR_INVALID_PARAM    ((int32_t)0x80680001)
#define SCE_G729_ERROR_NOT_INITIALIZED  ((int32_t)0x80680002)
#define SCE_G729_ERROR_INTERNAL         ((int32_t)0x80680004)
#define SCE_G729_ERROR_CORRUPT_DATA     ((int32_t)0x80680005)

/* ITU-T G.729C+ frame and filter constants */
#define G729_FRAME_LEN       80
#define G729_SUBFRAME_LEN    40
#define G729_LPC_ORDER       10
#define G729_LPC_ORDER_BWD   30
#define G729_LPC_WINDOW_LEN  240
#define G729_PITCH_MIN       20
#define G729_PITCH_MAX       143
#define G729_INTERPOL_LEN    10
#define G729_MA_NP           4
#define G729_NC_ORDER        5
#define G729_PAST_SPEECH_LEN 240
#define G729_MAX_PRM         20

/* Rate selector values for sceG729EncodeInit */
#define G729_RATE_6400       0U
#define G729_RATE_8000       1U
#define G729_RATE_11800      2U

/* Bit lengths per 10 ms frame */
#define G729_BITS_DTX        0U
#define G729_BITS_SID        15U
#define G729_BITS_SID_ALT    16U
#define G729_BITS_6400       64U
#define G729_BITS_8000       80U
#define G729_BITS_11800      118U

/* Context sizes reported by Sony's GetContextSize exports */
#define G729_ENCODER_CONTEXT_SIZE  6048U
#define G729_DECODER_CONTEXT_SIZE  4836U

/* Pre-process / post-process 2nd-order IIR high-pass filter state */
typedef struct G729HpfState {
	float xHistPrev;
	float xHistPrevPrev;
	float yHistPrev;
	float yHistPrevPrev;
} G729HpfState;

/* VAD / DTX / CNG encoder state */
typedef struct G729VadState {
	float meanLsf[G729_LPC_ORDER];
	float meanFullEnergy;
	float meanLowEnergy;
	float meanZeroCross;
	float minEnergy;
	float minEnergyPrev;
	float minEnergyNext;
	float energyFloor;
	int32_t frameCounter;
	int32_t hangoverCount;
	int32_t burstCount;
	int32_t speechFlag;
	int32_t sidFrameCount;
	int32_t prevVadDecision;
	float sidGain;
	float curGain;
	float sidLsf[G729_LPC_ORDER];
	float curLsf[G729_LPC_ORDER];
	float pastExcEnergy[2];
	uint32_t prngSeed;
} G729VadState;

/* Backward LPC / music detector state (Annex E) */
typedef struct G729BwdState {
	float synthBuf[G729_LPC_ORDER_BWD + G729_FRAME_LEN + 40];
	float bwdLpc[G729_LPC_ORDER_BWD + 1];
	float bwdLpcPrev[G729_LPC_ORDER_BWD + 1];
	float autoCorr[G729_LPC_ORDER_BWD + 1];
	float predGainHist[4];
	int32_t bwdDominantCount;
	int32_t prevMode;
	int32_t globalStationarity;
	int32_t musicFlag;
	float meanPitchGain;
} G729BwdState;

/* Common SID/CNG, backward-dominance, phase-dispersion and taming state block (0x70 bytes) */
typedef struct G729CngCommonState {
	uint32_t bwdCount;                /* +0x00 */
	uint32_t fwdCount;                /* +0x04 */
	float curGain;                    /* +0x08 */
	float sidLsp[G729_LPC_ORDER];     /* +0x0C..+0x33 */
	float sidGain;                    /* +0x34 */
	int32_t bfiMode;                  /* +0x38 */
	float pastPitchGain[6];           /* +0x3C..+0x53 */
	float pastCodeGain;               /* +0x54 */
	int32_t onsetFlag;                /* +0x58 */
	float excErr[4];                  /* +0x5C..+0x6B */
	int32_t internalError;            /* +0x6C */
} G729CngCommonState;

typedef G729CngCommonState G729TamingState;
typedef G729CngCommonState G729BwdCountState;

_Static_assert(sizeof(G729CngCommonState) == 0x70, "G729CngCommonState size mismatch");
_Static_assert(offsetof(G729CngCommonState, curGain) == 0x08, "curGain offset mismatch");
_Static_assert(offsetof(G729CngCommonState, sidLsp) == 0x0C, "sidLsp offset mismatch");
_Static_assert(offsetof(G729CngCommonState, sidGain) == 0x34, "sidGain offset mismatch");
_Static_assert(offsetof(G729CngCommonState, bfiMode) == 0x38, "bfiMode offset mismatch");
_Static_assert(offsetof(G729CngCommonState, excErr) == 0x5C, "excErr offset mismatch");
_Static_assert(offsetof(G729CngCommonState, internalError) == 0x6C, "cng internalError offset mismatch");

/* VAD state block embedded at coder + 0x1654 (size = 0xA0) */
typedef struct G729VadBlock {
	float meanLsf[G729_LPC_ORDER];    /* +0x00..+0x27 (coder + 5716) */
	float minBuf[16];                 /* +0x28..+0x67 (coder + 5756) */
	float prevMin;                    /* +0x68 (coder + 5820) */
	float nextMin;                    /* +0x6C (coder + 5824) */
	float minE;                       /* +0x70 (coder + 5828 = 1e38f) */
	float meanEInit;                  /* +0x74 (coder + 5832) */
	float meanE;                      /* +0x78 (coder + 5836) */
	float meanEl;                     /* +0x7C (coder + 5840) */
	float meanZc;                     /* +0x80 (coder + 5844) */
	float prevEnergy;                 /* +0x84 (coder + 5848) */
	int32_t countSil;                 /* +0x88 (coder + 5852) */
	int32_t countUpdate;              /* +0x8C (coder + 5856) */
	int32_t countExt;                 /* +0x90 (coder + 5860) */
	int32_t flag;                     /* +0x94 (coder + 5864 = 1) */
	int32_t prevMarker;               /* +0x98 (coder + 5868) */
	int32_t lessCount;                /* +0x9C (coder + 5872) */
} G729VadBlock;

/* Core encoder DSP state (exact Sony layout at ctx + 0x28, size = 0x1778) */
typedef struct G729CoderState {
	float speechLead;                 /* +0x0000 */
	float oldSpeech[G729_LPC_WINDOW_LEN]; /* +0x0004..+0x03C3 (240 floats) */
	float *speech;                    /* +0x03C4 (&oldSpeech[120]) */
	float *pWindow;                   /* +0x03C8 (&oldSpeech[0]) */
	float *newSpeech;                 /* +0x03CC (ctx + 0x03F4, &oldSpeech[160]) */
	float oldWsp[223];                /* +0x03D0..+0x074B (143 + 80 floats) */
	float *wsp;                       /* +0x074C (&oldWsp[143]) */
	float oldExc[234];                /* +0x0750..+0x0AF7 (154 + 80 floats) */
	float *exc;                       /* +0x0AF8 (&oldExc[154]) */
	float aiZero[71];                 /* +0x0AFC..+0x0C17 (31 + 40 floats) */
	float *zero;                      /* +0x0C18 (&aiZero[31]) */
	float lspOld[G729_LPC_ORDER];     /* +0x0C1C..+0x0C43 */
	float lspOldQ[G729_LPC_ORDER];    /* +0x0C44..+0x0C6B */
	float memSyn[G729_LPC_ORDER_BWD]; /* +0x0C6C..+0x0CE3 */
	float memW0[G729_LPC_ORDER_BWD];  /* +0x0CE4..+0x0D5B */
	float memW[G729_LPC_ORDER_BWD];   /* +0x0D5C..+0x0DD3 */
	float memErr[G729_LPC_ORDER_BWD]; /* +0x0DD4..+0x0E4B */
	float errorBuf[G729_SUBFRAME_LEN]; /* +0x0E4C..+0x0EEB */
	float *error;                     /* +0x0EEC (&errorBuf[0]) */
	float sharp;                      /* +0x0EF0 */
	int32_t pastVad;                  /* +0x0EF4 */
	int32_t ppastVad;                 /* +0x0EF8 */
	uint16_t seed;                    /* +0x0EFC */
	int16_t globalStat;               /* +0x0EFE */
	int16_t statBwd;                  /* +0x0F00 */
	int16_t valStatBwd;               /* +0x0F02 */
	float rexp[G729_LPC_ORDER_BWD + 1]; /* +0x0F04..+0x0F7F */
	float synthBuf[145];              /* +0x0F80..+0x11C3 */
	float *synth;                     /* +0x11C4 (&synthBuf[65]) */
	int32_t prevLpcMode;              /* +0x11C8 */
	float gamma1[2];                  /* +0x11CC..+0x11D3 */
	float gamma2[2];                  /* +0x11D4..+0x11DB */
	float aBwdMem[G729_LPC_ORDER_BWD + 1]; /* +0x11DC..+0x1257 */
	int32_t bwdDominant;              /* +0x1258 */
	float cStatBwd;                   /* +0x125C */
	float oldABwd[G729_LPC_ORDER_BWD + 1]; /* +0x1260..+0x12DB */
	float oldABwdPrev[G729_LPC_ORDER_BWD + 1]; /* +0x12DC..+0x1357 */
	float oldRcBwd[2];                /* +0x1358..+0x135F */
	float oldAFwd[G729_LPC_ORDER + 1]; /* +0x1360..+0x138B */
	float oldRcFwd[2];                /* +0x138C..+0x1393 */
	float freqPrev[G729_MA_NP][G729_LPC_ORDER]; /* +0x1394..+0x1433 */
	int32_t pastLag[5];               /* +0x1434..+0x1447 */
	float pastGain[5];                /* +0x1448..+0x145B */
	float lspSidQ[G729_LPC_ORDER];    /* +0x145C..+0x1483 */
	float aSid[G729_LPC_ORDER + 1];   /* +0x1484..+0x14AF */
	float rCur[G729_LPC_ORDER + 1];   /* +0x14B0..+0x14DB */
	float cngAcf[22];                 /* +0x14DC..+0x1533 (2 * 11 floats) */
	float cngSumAcf[33];              /* +0x1534..+0x15B7 (3 * 11 floats) */
	float cngEner[2];                 /* +0x15B8..+0x15BF */
	int32_t cngNbSumacf;              /* +0x15C0 */
	float cngCurGain;                 /* +0x15C4 */
	int32_t cngNbCuracf;              /* +0x15C8 */
	float cngSidGain;                 /* +0x15CC */
	int32_t cngFlagChange;            /* +0x15D0 */
	float cngPrevEner;                /* +0x15D4 */
	int32_t cngCountFr;               /* +0x15D8 */
	int32_t musCountPich;             /* +0x15DC */
	float musMeanPich;                /* +0x15E0 */
	int32_t musCountPichZero;         /* +0x15E4 */
	float musMeanPg;                  /* +0x15E8 */
	int32_t musCountConsec;           /* +0x15EC */
	float musMeanConsec;              /* +0x15F0 */
	int32_t musCountConsecZero;       /* +0x15F4 */
	int32_t musCountLowRc;            /* +0x15F8 */
	float musMeanRc[G729_LPC_ORDER];  /* +0x15FC..+0x1623 */
	float musMeanResEner;             /* +0x1624 */
	G729HpfState hpf;                 /* +0x1628..+0x1637 */
	int32_t pwfSmooth;                /* +0x1638 */
	float pwfLarOld[2];               /* +0x163C..+0x1643 */
	float pastQuaEnergy[4];           /* +0x1644..+0x1653 */
	G729VadBlock vad;                 /* +0x1654..+0x16F3 */
	G729CngCommonState cngCommon;     /* +0x16F4..+0x1763 (internalError at +0x1760 / ctx + 0x1788) */
	int32_t frameNumber;              /* +0x1764 (ctx + 0x178C) */
	uint32_t trailing[4];             /* +0x1768..+0x1777 */
} G729CoderState;

/* Encoder parameter/status block at offset 0x10 of G729EncoderContext */
typedef struct G729EncParam {
	uint32_t rate;
	uint32_t vad;
	uint32_t statusRate;
	uint32_t statusVad;
	int32_t statusBits;
	uint32_t statusError;
} G729EncParam;

/* Public encoder context (exact size = 6048 bytes = 0x17A0) */
typedef struct G729EncoderContext {
	uint32_t activeRate;
	uint32_t activeVad;
	int32_t encodedBits;
	int32_t initialized;
	G729EncParam param;
	G729CoderState coder;
} G729EncoderContext;

/* Core decoder DSP state (exact Sony layout at ctx + 0x20, size = 0x12C4) */
typedef struct G729DecoderCoreState {
	float oldExc[234];                /* +0x0000..+0x03A7 (154 past + 80 frame) */
	float *exc;                       /* +0x03A8 (= &oldExc[154]) */
	float lspOld[G729_LPC_ORDER];     /* +0x03AC..+0x03D3 (ctx + 0x03CC) */
	float memSyn[G729_LPC_ORDER_BWD]; /* +0x03D4..+0x044B */
	float sharp;                      /* +0x044C */
	float gainCode;                   /* +0x0450 */
	float gainPitch;                  /* +0x0454 */
	int32_t oldPitchLag;              /* +0x0458 */
	int32_t oldPitchFrac;             /* +0x045C */
	int32_t pastFtyp;                 /* +0x0460 */
	float sidSav;                     /* +0x0464 */
	uint16_t seed;                    /* +0x0468 */
	uint16_t seed2;                   /* +0x046A */
	float rexp[G729_LPC_ORDER_BWD + 1];     /* +0x046C..+0x04E7 */
	float aBwdMem[G729_LPC_ORDER_BWD + 1];  /* +0x04E8..+0x0563 */
	float aBwdPrev[G729_LPC_ORDER_BWD + 1]; /* +0x0564..+0x05DF */
	int32_t prevVoicing;              /* +0x05E0 */
	int32_t prevBfi;                  /* +0x05E4 */
	int32_t prevLpcMode;              /* +0x05E8 */
	float bwdInterpAlpha;             /* +0x05EC */
	float cStatBwd;                   /* +0x05F0 */
	float oldABwd[G729_LPC_ORDER_BWD + 1];  /* +0x05F4..+0x066F */
	int32_t prevLagSmooth;            /* +0x0670 */
	int32_t smoothCount;              /* +0x0674 */
	int32_t savedLag;                 /* +0x0678 */
	int32_t savedFrac;                /* +0x067C */
	float oldALev[G729_LPC_ORDER_BWD + 1];  /* +0x0680..+0x06FB */
	float oldRcLev[2];                /* +0x06FC..+0x0703 */
	float lastPitchGain;              /* +0x0704 */
	float lastCodeGain;               /* +0x0708 */
	float prevPitchGain;              /* +0x070C */
	int32_t prevBfiCount;             /* +0x0710 */
	int32_t bwdBfiCount;              /* +0x0714 */
	float freqPrev[G729_MA_NP][G729_LPC_ORDER]; /* +0x0718..+0x07B7 */
	int32_t prevMa;                   /* +0x07B8 */
	float prevLsp[G729_LPC_ORDER];    /* +0x07BC..+0x07E3 */
	float pastQuaEnergy[4];           /* +0x07E4..+0x07F3 (ctx + 0x0804) */
	G729HpfState postHpf;             /* +0x07F4..+0x0803 */
	float pfAp3[G729_LPC_ORDER_BWD + 1]; /* +0x0804..+0x087F */
	float pfMemZero;                  /* +0x0880 */
	float pfMemSynPst[G729_LPC_ORDER_BWD];  /* +0x0884..+0x08FB */
	float pfMemSigIn[G729_LPC_ORDER_BWD];   /* +0x08FC..+0x0973 */
	float pfRes2Buf[152];             /* +0x0974..+0x0BD3 */
	float pfRes2Cur[G729_SUBFRAME_LEN];     /* +0x0BD4..+0x0C73 */
	float *pfRes2Ptr;                 /* +0x0C74 */
	float *pfMemSynPstLast;           /* +0x0C78 */
	float pfPastGain;                 /* +0x0C7C */
	float shortRes2Buf[183];          /* +0x0C80..+0x0F5B */
	float *shortRes2Ptr;              /* +0x0F5C */
	float shortMemSynPst[G729_LPC_ORDER];   /* +0x0F60..+0x0F87 */
	float shortMemPre;                /* +0x0F88 */
	float shortPastGain;              /* +0x0F8C */
	float synthHist[65];              /* +0x0F90..+0x1093 (ctx + 0x0FB0) */
	float synthFrame[G729_FRAME_LEN]; /* +0x1094..+0x11D3 (ctx + 0x10B4) */
	int32_t parm[21];                 /* +0x11D4..+0x1227 (ctx + 0x11F4) */
	int32_t voicing;                  /* +0x1228 (ctx + 0x1248) */
	float gammaDen;                   /* +0x122C (ctx + 0x124C) */
	float gammaNum;                   /* +0x1230 (ctx + 0x1250) */
	float gammaHarm;                  /* +0x1234 (ctx + 0x1254) */
	int32_t lastOrder;                /* +0x1238 (ctx + 0x1258) */
	int32_t lastRate;                 /* +0x123C (ctx + 0x125C) */
	int32_t bwdDominant;              /* +0x1240 (ctx + 0x1260) */
	G729CngCommonState cngCommon;     /* +0x1244..+0x12B3 (ctx + 0x1264; internalError at +0x12B0 / ctx + 0x12D0) */
	uint32_t trailing[4];             /* +0x12B4..+0x12C3 */
} G729DecoderCoreState;

/* Decoder parameter/status block at offset 0x0C of G729DecoderContext */
typedef struct G729DecParam {
	uint32_t bitLength;
	uint32_t bfi;
	int32_t decodedBitLen;
	uint32_t statusBfi;
	uint32_t statusError;
} G729DecParam;

/* Public decoder context (exact size = 4836 bytes = 0x12E4) */
typedef struct G729DecoderContext {
	uint32_t activeBitLen;
	uint32_t activeBfi;
	int32_t initialized;
	G729DecParam param;
	G729DecoderCoreState core;
} G729DecoderContext;

_Static_assert(sizeof(G729EncoderContext) == G729_ENCODER_CONTEXT_SIZE, "G729EncoderContext size mismatch");
_Static_assert(sizeof(G729DecoderContext) == G729_DECODER_CONTEXT_SIZE, "G729DecoderContext size mismatch");
_Static_assert(offsetof(G729EncoderContext, coder) == 0x28, "coder offset mismatch");
_Static_assert(offsetof(G729EncoderContext, coder.newSpeech) == 0x3F4, "newSpeech offset mismatch");
_Static_assert(offsetof(G729EncoderContext, coder.hpf) == 0x1650, "hpf offset mismatch");
_Static_assert(offsetof(G729EncoderContext, coder.cngCommon) == 0x171C, "cngCommon offset mismatch");
_Static_assert(offsetof(G729EncoderContext, coder.cngCommon.internalError) == 0x1788, "enc internalError offset mismatch");
_Static_assert(offsetof(G729EncoderContext, coder.frameNumber) == 0x178C, "frameNumber offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core) == 0x20, "core offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core.lspOld) == 0x3CC, "lspOld offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core.pastQuaEnergy) == 0x804, "pastQuaEnergy offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core.postHpf) == 0x814, "postHpf offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core.pfRes2Ptr) == 0xC94, "pfRes2Ptr offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core.shortRes2Ptr) == 0xF7C, "shortRes2Ptr offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core.synthFrame) == 0x10B4, "synthFrame offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core.parm) == 0x11F4, "parm offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core.lastOrder) == 0x1258, "lastOrder offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core.cngCommon) == 0x1264, "dec cngCommon offset mismatch");
_Static_assert(offsetof(G729DecoderContext, core.cngCommon.internalError) == 0x12D0, "dec internalError offset mismatch");

/* Tables (g729_tables.c) */
extern const float g_g729HamWindow[G729_LPC_WINDOW_LEN];
extern const float g_g729LagWindow[];
extern const float g_g729LagWindowBwd[G729_LPC_ORDER_BWD];
extern const float g_g729FreqPrevReset[G729_LPC_ORDER];
extern const float g_g729LspInit[G729_LPC_ORDER];
extern const float g_g729MaPred[2][G729_MA_NP][G729_LPC_ORDER];
extern const float g_g729MaPredSum[2][G729_LPC_ORDER];
extern const float g_g729MaPredSumInv[2][G729_LPC_ORDER];
extern const float g_g729MaPredSid[2][G729_MA_NP][G729_LPC_ORDER];
extern const float g_g729MaPredSumSid[2][G729_LPC_ORDER];
extern const float g_g729MaPredSumInvSid[2][G729_LPC_ORDER];
extern const float g_g729SidModeWeight[2];
extern const float g_g729LbfCorr[13];
extern const float g_g729PhImpHigh[G729_SUBFRAME_LEN];
extern const float g_g729PhImpMid[G729_SUBFRAME_LEN];
extern const float g_g729PhImpLow[G729_SUBFRAME_LEN];
extern const float g_g729HybWindow[145];
extern const float g_g729TabHupL[7][16];
extern const float g_g729TabHupS[7][4];
extern const float g_g729GainCodebookA[8][2];
extern const float g_g729GainCodebookB[16][2];
extern const int32_t g_g729GainMap1[8];
extern const int32_t g_g729GainMap2[16];
extern const float g_g729GainCodebookA6k[8][2];
extern const float g_g729GainCodebookB6k[8][2];
extern const int32_t g_g729GainMap1_6k[8];
extern const int32_t g_g729GainMap2_6k[8];
extern const int32_t g_g729GainImap1[8];
extern const int32_t g_g729GainImap2[16];
extern const int32_t g_g729GainImap1_6k[8];
extern const int32_t g_g729GainImap2_6k[8];
extern const float g_g729GainThr1[4];
extern const float g_g729GainThr2[8];
extern const float g_g729GainThr1_6k[2];
extern const float g_g729GainThr2_6k[2];
extern const float g_g729TabSidGain[32];
extern const float g_g729SidFact[3];
extern const int32_t g_g729PtrTab1[32];
extern const int32_t g_g729PtrTab2[2][16];
extern const float g_g729LspCb1[128][G729_LPC_ORDER];
extern const float g_g729LspCb2[32][G729_LPC_ORDER];
extern const float g_g729Inter3L[31];
extern const float g_g729Inter3[13];
extern const float g_g729ChebGrid[61];
extern const int32_t g_g729BitsNo8k[11];
extern const int32_t g_g729BitsNo64k[10];
extern const int32_t g_g729BitsNo118kFwd[17];
extern const int32_t g_g729BitsNo118kBwd[15];
extern const int32_t g_g729BitsNoSid[4];
extern const float g_g729PreProcA[3];
extern const float g_g729PreProcB[3];
extern const float g_g729PostProcA[3];
extern const float g_g729PostProcB[3];
extern const int32_t g_g729Gray[32];
extern const int32_t g_g729InvGray[32];
extern const int32_t g_g729TrackTable0[16];
extern const int32_t g_g729TrackTable1[32];
extern const int32_t g_g729TrackOrder[16];
extern const float g_g729GainPred[4];

/* Math helpers (g729_math.c — Sony hard-float VFP math library) */
#define G729_VFP __attribute__((pcs("aapcs-vfp")))

G729_VFP float g729AtanPositive(float x);
G729_VFP float g729Sinf(float angle);
G729_VFP __attribute__((const)) float g729Cosf(float angle);
G729_VFP float g729Atanf(float x);
G729_VFP float g729Atan2f(float y, float x);
G729_VFP float g729Asinf(float x);
G729_VFP float g729Acosf(float x);
G729_VFP float g729Tanf(float angle);
G729_VFP float g729Logf(float x);
G729_VFP float g729Log2f(float x);
G729_VFP float g729Log10f(float x);
G729_VFP float g729Expf(float x);
G729_VFP float g729Exp2f(float x);
G729_VFP float g729Exp10f(float x);
G729_VFP float g729Powf(float base, float exponent);

static inline float g729Fabsf(float value)
{
	return __builtin_fabsf(value);
}

static inline float g729Sqrtf(float value)
{
	return (value <= 0.0f) ? 0.0f : __builtin_sqrtf(value);
}

static inline float g729Floorf(float value)
{
	int32_t truncated = (int32_t)value;
	if ((float)truncated > value)
		truncated--;
	return (float)truncated;
}

static inline uint16_t g729PrngNext(uint32_t *seed)
{
	uint32_t next = (*seed) * 31821U + 13849U;
	*seed = next & 0xFFFFU;
	return (uint16_t)(*seed);
}

/* Bitstream packing / unpacking (g729_bits.c) */
int32_t g729ParityPitch(int32_t pitchIndex);
int32_t g729CheckParityPitch(int32_t pitchIndex, int32_t parityBit);
int32_t g729Prm2BitsLd8c(const int32_t *prm, uint8_t *bitstreamOut, int32_t *numBits, G729CngCommonState *cng);
int32_t g729Bits2PrmLd8c(uint8_t *bitstreamIn, int32_t *prm, uint32_t bitLength, int32_t *bfi, G729CngCommonState *cng);
void g729InitDecBitState(G729CngCommonState *cng);
void g729SidLspDecode(const int32_t *index, float *lspq, float freqPrev[G729_MA_NP][G729_LPC_ORDER], G729CngCommonState *cng);
G729_VFP void g729DecCng(int32_t pastFtyp, float sidSav, const int32_t *parm, float *exc, float *lspOld,
                         float *aT, uint16_t *seed, float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                         G729CngCommonState *cng);
void g729QuaSidGain(const float *energy, int32_t nbEner, float *enerq, int32_t *idx);
G729_VFP void g729CalcExcRand(float curGain, float *exc, uint16_t *seed, int32_t flagCod, G729CngCommonState *cng);
G729_VFP void g729DecGain(uint32_t index, const float *code, int32_t lSubfr, int32_t bfi,
                          float *gainPit, float *gainCod, int32_t rateFlag, float *prevPitchGain,
                          int32_t prevBfiCount, int32_t voicedFlag, G729DecoderCoreState *core,
                          float lastPitchGain, float lastCodeGain);
void g729DecGain64k(uint32_t index, const float *code, int32_t lSubfr, int32_t bfi,
                    float *gainPit, float *gainCod, G729DecoderCoreState *core);

/* Gain / ACELP / taming / VAD helpers (g729_dsp.c) */
void g729LagControl(int32_t *curLag, int32_t *curFrac, int32_t *prevLag, int32_t *smoothCount,
                    int32_t *savedLag, int32_t *savedFrac);
void g729DecPulses(uint32_t index, int32_t track, uint32_t numPulses, float *codeVec);
void g729DecAcelp4p(uint32_t signBits, uint32_t posBits, float *codeVec);
void g729DecAcelp10p(const uint32_t *indices, float *codeVec);
void g729DecAcelp12p(const uint32_t *indices, float *codeVec);
void g729DecAcelp2p(uint32_t signBits, uint32_t posBits, float *codeVec);
G729_VFP void g729UpdateBfiGain(G729TamingState *state, float pitchGain, float codeGain);
void g729BwdStatMode(int32_t *bwdDominant, int32_t isBwd, G729BwdCountState *counts);
void g729InitExcErr(G729TamingState *state);
int32_t g729TestErr(int32_t pitchLag, int32_t pitchFrac, const G729TamingState *state);
G729_VFP void g729UpdateExcErr(int32_t pitchLag, G729TamingState *state, float gainPitch);
void g729GainPredict(const float *pastQuaEn, const float *codeVec, int32_t subfrLen, float *outGcode);
G729_VFP void g729GainUpdate(float *pastQuaEn, float codeGain);
void g729GainUpdateErasure(float *pastQuaEn);
void g729SetStatBwd(int32_t *statBwd, int32_t *valStatBwd, float *statCoeff, int16_t *globalStat);
void g729PwfGamma(float *gammaNum, float *gammaDen, int32_t isBwd);
void g729VadInit(G729CoderState *coder);
G729_VFP void g729PhDisp(const float *excIn, float *excOut, float *codeVec, G729CngCommonState *state,
                         float gainCode, float gainPitch);
void g729IntBwd(float *aBwd, const float *oldABwd, float *cStatBwd);
G729_VFP float g729EnerDb(const float *synth, int32_t lWindow);
void g729AutocorrHybWindow(const float *synth, float *rBwd, float *rexp);

/* LPC / LSP / Filter helpers (g729_lpc.c) */
void g729Convolve(const float *vecA, const float *vecB, float *out, uint32_t length);
void g729SynFilt(uint32_t order, const float *lpc, const float *exc, float *synth, uint32_t length, float *mem, int32_t update);
void g729DLsp(const int32_t *prm, float *lspQ, int32_t eraseFlag,
              float freqPrev[G729_MA_NP][G729_LPC_ORDER], float *prevLsp, int32_t *prevMa,
              G729CngCommonState *cng);
G729_VFP float g729Levinson(int32_t order, float *autoCorr, float *lpcOut, float *reflCoef, float *oldLpc, float *oldReflCoef);
void g729AzLsp(const float *a, float *lsp, const float *oldLsp);
void g729Residu40(uint32_t order, const float *lpc, const float *speech, float *residual);
void g729Residu80(uint32_t order, const float *lpc, const float *speech, float *residual);
void g729GetLspPol(const float *lsp, float *poly);
void g729LspAz(const float *lsp, float *lpc);
void g729LspLsf(const float *lsp, float *lsf, int32_t order);
G729_VFP void g729WeightAz(const float *lpc, float gamma, int32_t order, float *weighted);
void g729IntQlpc(const float *lspOld, const float *lspNew, float *azBoth);
void g729IntLpc(const float *lspOld, const float *lspNew, float *lsfInt, float *lsfNew, float *azBoth);
G729_VFP void g729LspExpand1(float *buf, float gap);
G729_VFP void g729LspExpand2(float *buf, float gap);
G729_VFP void g729LspExpand12(float *buf, float gap);
void g729LspPrevCompose(const float *lspEle, float *lsp, const float fg[G729_MA_NP][G729_LPC_ORDER],
                        const float freqPrev[G729_MA_NP][G729_LPC_ORDER], const float *fgSum);
void g729LspPrevExtract(const float *lsp, float *lspEle, const float fg[G729_MA_NP][G729_LPC_ORDER],
                        const float freqPrev[G729_MA_NP][G729_LPC_ORDER], const float *fgSumInv);
void g729LspPrevUpdate(const float *lspEle, float freqPrev[G729_MA_NP][G729_LPC_ORDER]);
void g729LspStability(float *buf, G729CngCommonState *cng);
void g729LspGetQuant(const float lspCb1[][G729_LPC_ORDER], const float lspCb2[][G729_LPC_ORDER],
                     int32_t code0, int32_t code1, int32_t code2,
                     const float fg[G729_MA_NP][G729_LPC_ORDER],
                     const float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                     float *lspQ, const float *fgSum, float *lspEleOut, G729CngCommonState *cng);
void g729PredLt3(float *exc, int32_t pitchLag, int32_t pitchFrac, int32_t subfrLen);

/* Pitch / correlation / windowing helpers (g729_pitch.c) */
int32_t g729PitchOl(const float *signal, int32_t length);
int32_t g729PitchFr3(const float *exc, const float *target, const float *impulse, uint32_t subfrLen,
                     int32_t pitMin, int32_t pitMax, int32_t subfr, int32_t *pitFrac, int32_t rateFlag);
int32_t g729QuaGain6k(const float *code, const float *gCoeff, int32_t subfrLen,
                      float *gainPit, float *gainCod, int32_t tameFlag, G729CoderState *coder);
int32_t g729QuaGain(const float *code, const float *gCoeff, int32_t subfrLen,
                    float *gainPit, float *gainCod, int32_t tameFlag, G729CoderState *coder);
G729_VFP float g729Gpitch(const float *target, const float *filtered, float *gCoeff, int32_t length);
int32_t g729EncLag3(int32_t pitchLag, int32_t pitchFrac, int32_t *t0Min, int32_t *t0Max,
                    int32_t pitMin, int32_t pitMax, int32_t subfr, int32_t rateFlag);
void g729CorrXy2(const float *target, const float *filtPitch, const float *filtCode, float *gCoeff);
void g729CorH(const float *impulse, const float *target, float *corrOut);
void g729DecLag3(int32_t index, int32_t pitMin, int32_t pitMax, int32_t subfr,
                 int32_t *pitchLag, int32_t *pitchFrac, int32_t rateFlag);
void g729LspDecwReset(float freqPrev[G729_MA_NP][G729_LPC_ORDER], float *prevLsp, int32_t *prevMa);
void g729Autocorr(const float *samples, float *corr);
void g729LagWindow(int32_t order, float *corr);
void g729LagWindowBwd(float *corr);
void g729LspEncwReset(float freqPrev[G729_MA_NP][G729_LPC_ORDER]);
void g729GetWeigt(const float *lsf, float *weights);
void g729Relspwed(const float *lsp, const float *wegt, float *lspq,
                  const float lspCb1[][G729_LPC_ORDER], const float lspCb2[][G729_LPC_ORDER],
                  const float fg[2][G729_MA_NP][G729_LPC_ORDER],
                  float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                  const float fgSum[2][G729_LPC_ORDER],
                  const float fgSumInv[2][G729_LPC_ORDER],
                  int32_t *codeAna, float *freqCur, G729CngCommonState *cng);
void g729LspQuaCs(const float *flspIn, float *lspqOut, int32_t *code,
                  float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                  float *freqCur, G729CngCommonState *cng);
void g729QuaLsp(const float *lsp, float *lspQ, int32_t *ana,
                float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                float *freqCur, G729CngCommonState *cng);

/* Encoder core (g729_coder.c) */
void g729PreProcessInit(G729CoderState *coder);
void g729PreProcess(float *signal, int32_t length, G729CoderState *coder);
void g729InitCodCng(G729CoderState *coder);
void g729UpdateCng(const float *rAuto, int32_t vad, G729CoderState *coder);
void g729SidLspQuant(const float *lsp, float *lspQ, float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                     int32_t *ana, G729CoderState *coder);
void g729CodCng(float *exc, int32_t pastVad, float *lspOldQ, float *oldAFwd, float *oldRcFwd,
                float *aqT, int32_t *ana, float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                uint16_t *seed, G729CoderState *coder);
void g729InitCoderLd8c(int32_t vadEnable, G729CoderState *coder);
int32_t g729CoderLd8c(int32_t *prm, int32_t frameNum, int32_t vadEnable, uint32_t rate, G729CoderState *coder);

/* Encoder ACELP codebook search (g729_dsp.c) */
void g729CorHMatrix(const float *impulse, float *corrMat, int32_t rateFlag);
void g729CorHTrack(const float *impulse, const float *vec, uint32_t track, const float *signVec,
                   const float diagCorr[5][8], float *corTrackA, float *corTrackB);
void g729CorHDiag(const float *signVec, const float *signNeg, const float *impulse, float *impulseNeg,
                  float diagCorr[5][8], float crossCorr[5][8][8]);
G729_VFP int32_t g729AcelpCode8k(const float *target, float *impulse, int32_t pitchLag, float pitchSharp,
                                 float *codeOut, float *filtCodeOut, int32_t *signOut);
G729_VFP int32_t g729AcelpCode64k(const float *target, float *impulse, int32_t pitchLag, float pitchSharp,
                                  float *codeOut, float *filtCodeOut, int32_t *signOut);
void g729AcelpCode12p(const float *target, const float *residual, const float *impulse,
                      float *codeOut, float *filtCodeOut, int32_t *indices);
void g729AcelpCode10p(const float *target, const float *residual, const float *impulse,
                      float *codeOut, float *filtCodeOut, int32_t *indices);

/* Encoder perceptual weighting, LPC mode, music detection, VAD (g729_dsp.c) */
void g729PercVar(float *gamma1, float *gamma2, const float *lsfInt, const float *lsfNew,
                 const float *rC, G729CoderState *coder);
void g729SetLpcMode(const float *signalPtr, const float *aFwd, float *aBwd, int32_t *mode,
                    const float *lspCur, const float *lspOld, int32_t *bwdDominant,
                    int32_t prevMode, const float *prevFilterBwd, float *cStatBwd,
                    int16_t *globStat, int16_t *statBwd, int16_t *valStatBwd,
                    G729CoderState *coder);
G729_VFP void g729MusDetect(int32_t rate, float rZero, const float *rc, const int32_t *lags,
                            const float *pgains, int32_t prevVad, int32_t frmCount,
                            int32_t prevPrevVad, int32_t *vad, float frmEn,
                            G729CoderState *coder);
G729_VFP void g729Vad(float *lsf, const float *rAuto, const float *sigpp, int32_t frmCount,
                      int32_t prevMarker, int32_t pprevMarker, int32_t *marker,
                      float *energyDb, G729CoderState *coder, float rc1);

/* Decoder core (g729_decoder.c) */
void g729InitPostProcess(G729DecoderCoreState *core);
void g729PostProcess(float *signal, int32_t length, G729DecoderCoreState *core);
void g729PostFilterInit(G729DecoderCoreState *core);
G729_VFP void g729PostFilter(int32_t pitchDelay, const float *synthIn, const float *lpc, float *synthOut, int32_t *voicing, int32_t maxOrder, int32_t order, int32_t rate, G729DecoderCoreState *core, float gammaDen, float gammaNum, float gammaHarm);
void g729InitPostFilterShort(G729DecoderCoreState *core);
void g729PostFilterShort(float *synthIn, const float *lpc, const int32_t *pitchDelays, G729DecoderCoreState *core);
void g729InitDecodLd8c(G729DecoderCoreState *core);
void g729DecodLd8c(int32_t *prm, int32_t voicing, float *synthBuf, float *azDec, int32_t *t0First, int32_t *bwdDominant, int32_t *mStat, int32_t *mRate, G729DecoderCoreState *core);

/* Encoder/decoder wrapper interfaces (external TUs called by g729_api.c) */
int32_t g729EncGetWorkSize(void);
int32_t g729EncOpen(const G729EncParam *param, G729EncoderContext *ctx);
int32_t g729EncGetError(G729EncParam *param, const G729EncoderContext *ctx);
int32_t g729EncGetInfo(G729EncParam *param, const G729EncoderContext *ctx);
int32_t g729EncExec(const int16_t *pcmIn, uint8_t *bitstreamOut, G729EncoderContext *ctx);
int32_t g729DecGetWorkSize(void);
int32_t g729DecOpen(const G729DecParam *param, G729DecoderContext *ctx);
int32_t g729DecSetParam(const G729DecParam *param, G729DecoderContext *ctx);
int32_t g729DecGetInfo(G729DecParam *param, const G729DecoderContext *ctx);
int32_t g729DecGetError(G729DecParam *param, const G729DecoderContext *ctx);
int32_t g729DecExec(const uint8_t *bitstreamIn, int16_t *pcmOut, G729DecoderContext *ctx);

/* Public API exports (g729_api.c) */
int32_t sceG729EncodeGetContextSize(void);
int32_t sceG729EncodeInit(void *context, uint32_t rate, uint32_t vadEnable);
int32_t sceG729EncodeReset(void *context);
int32_t sceG729EncodeCore(void *context, const int16_t *pcmIn, uint8_t *bitstreamOut);
int32_t sceG729DecodeGetContextSize(void);
int32_t sceG729DecodeReset(void *context);
int32_t sceG729DecodeInit(void *context);
int32_t sceG729DecodeCore(void *context, uint32_t bitLength, uint32_t bfi, const uint8_t *bitstreamIn, int16_t *pcmOut);

#endif /* SCE_G729_INTERNAL_H */
