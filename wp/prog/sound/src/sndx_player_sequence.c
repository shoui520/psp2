#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>

#include "../inc/sndx_helpers.h"
#include "../inc/sndx_system.h"

#define SNDX_PLAYER_SEQ_FILE "c:/projects/sndx_systems/source/sndx/sndx_player_sequence.c"

extern unsigned int g_sndxApiFlags;
extern int g_sndxLogErrState;
extern int g_sndxLogState;

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxLogOutput(int flags, int level, int err, const char *file,
			 int line, const char *fmt, va_list ap);
extern int sndxLogPrintf(int flags, int level, int err, const char *file,
			 int line, const char *fmt, ...);
extern int sndxInstanceNotify(unsigned int ownerId, unsigned int event,
			      int paramA, int paramB, const void *payload);
extern void sndxStrCopyN(char *dst, unsigned int size, const char *src);
extern int sceSndxSetGlobalVariable(unsigned int index, int value);
extern const void *sndxResourceGetSeq(const void *resource, unsigned int index);
extern int sndxResourceFindSubData(void *resource, const void *ptr);
extern const void *sndxResourceFindSubDataWithDefault(void *res, unsigned int off, const void *def);
extern void sndxResourceLock(void *resource);
extern void sndxResourceUnlock(void *resource);
extern int sndxResourceCollectRegions(void *resource, const unsigned int *query,
				      const void **outEntries, unsigned int maxCount);
extern const void *sndxResourceGetRequest(void *resource, unsigned int index);
extern unsigned int sndxPlayerNodeGetOwnerId(const void *node);
extern void sndxPlayerNodeFree(void *node);
extern int sndxPlayerCreateNode(void *parent, void *instance, const void *param,
				void **outNodes);
extern int sndxPlayerSetParamFade(void *node, unsigned int paramType, int value,
				  float fadeTime, int arg);
extern int sndxPlayerDispatchControl(void *seq, int target, unsigned int paramType,
				     int value, float fadeTime, int arg);
extern int sndxPlayerVisitWithCallback(void *seq, unsigned int target, int op, unsigned int mask);
extern int sndxPlayerCountNodes(void *seq, unsigned int target, unsigned int mask);
extern int sndxVoiceGetParam(const void *voice, unsigned int index);
extern int sndxSeqCalcRandom(unsigned int seed, unsigned int offset, int mode, int range);
extern int sndxStreamPeekRegion(void *stream, void *a, void *b, unsigned int *outAvail);
extern int sndxStreamMidiPeek(void *stream, void *buf, unsigned int size);
extern int sndxStreamMidiRead(void *stream, void *buf, unsigned int size);
extern int sndxStreamAdvancePos(void *stream, unsigned int size);
extern int sndxStreamIsClosing(void *stream);

typedef struct SndxSeqInstanceRef {
	unsigned int m_ownerId;
	unsigned char m_stateBytes[0x178];
	int m_sharedVars[4];
	unsigned char m_reserved[0xE8];
	unsigned char m_midiMsgMin;
	unsigned char m_midiMsgMax;
	unsigned char m_midiCcMin;
	unsigned char m_midiCcMax;
	void *m_midiStream;
} SndxSeqInstanceRef;

typedef struct SndxSeqNodeLink {
	unsigned int m_reserved[2];
	unsigned int m_childCount;
} SndxSeqNodeLink;

typedef struct SndxSeqLoopFrame {
	unsigned int m_loopTarget;
	int m_loopCount;
	const void *m_callbackData;
	unsigned int m_iterCount;
} SndxSeqLoopFrame;

typedef struct SndxMidiChannel {
	unsigned char m_program;
	unsigned char m_bankMsb;
	unsigned char m_bankLsb;
	unsigned char m_nrpnParam;
	unsigned char m_volume;
	unsigned char m_expression;
	signed char m_pan;
	unsigned char m_reservedB;
	signed short m_pitchBend;
	unsigned short m_reservedC;
} SndxMidiChannel;

typedef struct SndxSeqVoice {
	SndxSeqInstanceRef *m_instance;
	void *m_ownerNode;
	unsigned char m_voiceHeaderA[0x1C];
	SndxSeqNodeLink *m_nodeLink;
	unsigned char m_voiceHeaderB[0x24];
	unsigned int m_voiceId;
	void *m_resource;
	unsigned int m_resourceHandle;
	unsigned int m_seqHandle;
	unsigned int m_seqParamA;
	unsigned int m_seqParamB;
	unsigned int m_flags;
	unsigned char m_paramBlock[0x18];
	unsigned char m_playFlags;
	unsigned char m_stateBytes[0x93];
	unsigned char m_formatType;
	unsigned char m_isFinished;
	unsigned char m_hasAutoStop;
	unsigned char m_seqStateTail;
	unsigned int m_eventDataOff;
	unsigned int m_eventSize;
	unsigned int m_eventOffset;
	const unsigned char *m_eventBase;
	int m_waitTicks;
	SndxSeqLoopFrame m_loopStack[4];
	int m_loopDepth;
	union {
		unsigned char m_raw[0x0C];
		struct {
			unsigned char m_runningStatus;
			unsigned char m_midiStatusTail;
			unsigned short m_timeDivision;
			float m_tickDurationUs;
			unsigned short m_holdMask;
			unsigned short m_monoMask;
		} m_midi;
		int m_localVars[3];
	} m_state;
	SndxMidiChannel m_channels[16];
} SndxSeqVoice;

typedef struct SndxSeqSetupParam {
	unsigned int m_header[5];
	int m_seqType;
	unsigned int m_seqIndex;
} SndxSeqSetupParam;

typedef struct SndxSeqHeader {
	unsigned int m_flags;
	unsigned char m_format;
	unsigned char m_formatTail;
	unsigned short m_timeDivision;
	unsigned int m_headerTail;
	unsigned int m_eventSize;
	unsigned int m_eventOffset;
} SndxSeqHeader;

typedef struct SndxSeqPlayCmd {
	unsigned int m_cmdSize;
	unsigned int m_voiceId;
	unsigned int m_targetId;
	unsigned char m_paramA;
	unsigned char m_flags;
	unsigned short m_reserved;
	unsigned int m_zero;
	unsigned short m_bankLsb;
	unsigned short m_program;
	unsigned short m_note;
	unsigned short m_velocity;
} SndxSeqPlayCmd;

typedef struct SndxSeqSfxToneCmd {
	unsigned int m_cmdSize;
	unsigned int m_voiceId;
	unsigned int m_targetId;
	unsigned char m_paramA;
	unsigned char m_flags;
	unsigned short m_reserved;
	unsigned int m_zero;
	unsigned int m_bank;
	unsigned int m_program;
	unsigned int m_note;
	unsigned int m_velocity;
} SndxSeqSfxToneCmd;

typedef struct SndxSeqSfxSimpleCmd {
	unsigned int m_cmdSize;
	unsigned int m_voiceId;
	unsigned int m_targetId;
	unsigned char m_paramA;
	unsigned char m_flags;
	unsigned short m_reserved;
	unsigned int m_zero;
	unsigned int m_offset;
	unsigned int m_velocity;
} SndxSeqSfxSimpleCmd;

typedef struct SndxSeqToneRef {
	unsigned char m_type;
	unsigned char m_pad[3];
	unsigned short m_index;
} SndxSeqToneRef;

typedef struct SndxSeqRequestRef {
	unsigned int m_reserved;
	unsigned char m_type;
	unsigned char m_pad[3];
	unsigned int m_index;
} SndxSeqRequestRef;

static const int kSndxSeqControlMap[96] = {
	3, 7, -1, -1,
	13, 9, 14, 10,
	8, 4, 5, 6,
	15, 16, 14, -1,
	4096, 4100, 4104, 4108,
	4112, 4116, -1, -1,
	4097, 4101, 4105, 4109,
	4113, 4117, -1, -1,
	4098, 4102, 4106, 4110,
	4114, 4118, -1, -1,
	4099, 4103, 4107, 4111,
	4115, 4119, -1, -1,
	37, 41, -1, -1,
	38, 42, -1, -1,
	39, 43, -1, -1,
	40, 44, -1, -1,
	17, 25, 29, 33,
	21, -1, -1, -1,
	18, 26, 30, 34,
	22, -1, -1, -1,
	19, 27, 31, 35,
	23, -1, -1, -1,
	20, 28, 32, 36,
	24, -1, -1, -1,
};

/* 0x81091b80 */
int sndxSeqLogError(int err, const char *file, int line, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	if ((g_sndxApiFlags & 1u) == 0) {
		if (g_sndxLogErrState == 0) {
			va_end(ap);
			return err;
		}
	}
	sndxLogOutput(0, 1, err, file, line, fmt, ap);
	va_end(ap);
	return err;
}

/* 0x81091ca8 */
void sndxSeqLogTrace(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	if ((g_sndxApiFlags & 4u) == 0) {
		if (g_sndxLogErrState == 0) {
			va_end(ap);
			return;
		}
	}
	sndxLogOutput(0, 4, 0, NULL, 0, fmt, ap);
	va_end(ap);
}

static inline int sndxSeqIsTraceEnabled(void)
{
	if ((g_sndxApiFlags & 0x20000u) != 0)
		return 1;
	if (g_sndxLogState != 0)
		return 1;
	return 0;
}

static inline unsigned int sndxSeqReadVlq(SndxSeqVoice *seq)
{
	unsigned int val = 0;
	unsigned int off = seq->m_eventOffset;
	const unsigned char *p = seq->m_eventBase + off;
	unsigned char b;
	do {
		seq->m_eventOffset = ++off;
		b = *p++;
		val = (val << 7) | (b & 0x7Fu);
	} while ((b & 0x80u) != 0);
	return val;
}

static inline int sndxSeqPushLoop(SndxSeqVoice *seq, int count,
				  const void *callbackData, unsigned int iterCount)
{
	int depth = seq->m_loopDepth;
	SndxSeqLoopFrame *frame;
	if (depth >= 3)
		return sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 264,
				       "Over flow loop stack\n");
	depth += 1;
	seq->m_loopDepth = depth;
	frame = &seq->m_loopStack[depth];
	frame->m_loopTarget = seq->m_eventOffset;
	frame->m_loopCount = (count == 0 && callbackData == NULL) ? -1 : count;
	frame->m_callbackData = callbackData;
	frame->m_iterCount = iterCount;
	return 0;
}

static inline int sndxSeqApplyJump(SndxSeqVoice *seq, int target, unsigned int cmdOffset)
{
	if (target == -1) {
		seq->m_isFinished = 1;
	} else if (target == -2) {
		seq->m_eventOffset = cmdOffset;
		seq->m_waitTicks = 1;
	} else {
		if ((unsigned int)target >= seq->m_eventSize)
			return sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 562,
					       "Out of range jump (%d)\n", target);
		seq->m_eventOffset = (unsigned int)target;
	}
	return 0;
}

static inline unsigned int sndxSeqResolveToneId(SndxSeqVoice *seq, int bank, int tone)
{
	unsigned int query[4];
	const void *entry = NULL;
	unsigned int toneId = 0;

	query[0] = 1u;
	query[1] = (unsigned int)bank;
	query[2] = (unsigned int)tone;
	query[3] = 0x4000u;

	sndxResourceLock(seq->m_resource);
	if (sndxResourceCollectRegions(seq->m_resource, query, &entry, 1u) != 0) {
		const SndxSeqToneRef *ref = (const SndxSeqToneRef *)entry;
		if (ref->m_type == 0xFFu) {
			const SndxSeqRequestRef *req =
				(const SndxSeqRequestRef *)sndxResourceGetRequest(seq->m_resource,
										  ref->m_index);
			if (req != NULL)
				toneId = req->m_index | ((unsigned int)req->m_type << 24);
		} else {
			toneId = (unsigned int)ref->m_index | ((unsigned int)ref->m_type << 24);
		}
	}
	sndxResourceUnlock(seq->m_resource);
	return toneId;
}

static inline int sndxSeqReadBcd(SndxSeqVoice *seq, unsigned int digits)
{
	int value = 0;
	unsigned int off = seq->m_eventOffset;
	const unsigned char *p = seq->m_eventBase + off;
	unsigned int i;
	for (i = 0; i < digits; ++i) {
		unsigned char b = *p++;
		seq->m_eventOffset = ++off;
		value = value * 100 + (b >> 4) * 10 + (b & 0x0Fu);
	}
	return value;
}

static inline void sndxSeqSendEnvelope(SndxSeqVoice *seq, int target, int flagA,
				       int note, int sustain, int rate, int hasFlagB)
{
	unsigned int mask = (hasFlagB != 0) ? 0x01000000u : 0x10000000u;
	unsigned int shift = 0;
	unsigned int val = (unsigned int)rate;
	unsigned int packed;

	while ((val & 0xFFFFF000u) != 0) {
		shift += 1u;
		val >>= 1;
	}
	packed = ((shift & 0xFu) << 12) | ((unsigned int)(unsigned char)sustain << 16) |
		 ((flagA != 0 ? 1u : 0u) << 31) | (((unsigned int)note & 0x7Fu) << 24) |
		 (val & 0xFFFu);
	sndxPlayerDispatchControl(seq, target, 0x2001u, (int)packed, 0.0f, (int)mask);
}

/* 0x81091bec */
int sndxSeqLoopEnd(SndxSeqVoice *seq)
{
	int depth = seq->m_loopDepth;
	if (depth < 0)
		return sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 284,
				       "Under flow loop stack\n");

	if ((seq->m_playFlags & 0x10u) == 0) {
		SndxSeqLoopFrame *frame = &seq->m_loopStack[depth];
		if (frame->m_callbackData != NULL) {
			unsigned int buf[(frame->m_iterCount + 8u) & ~7u];
			int curCount;
			sndxStrCopyN((char *)buf, frame->m_iterCount + 1u,
				     (const char *)frame->m_callbackData);
			curCount = frame->m_loopCount;
			frame->m_loopCount = curCount + 1;
			if (sndxInstanceNotify(seq->m_instance->m_ownerId, 36u, curCount, 0, buf) == 0) {
				seq->m_eventOffset = frame->m_loopTarget;
				return 0;
			}
		} else {
			int curCount = frame->m_loopCount;
			if (curCount < 0) {
				seq->m_eventOffset = frame->m_loopTarget;
				return 0;
			}
			frame->m_loopCount = curCount - 1;
			if (curCount > 0) {
				seq->m_eventOffset = frame->m_loopTarget;
				return 0;
			}
		}
	}

	seq->m_loopDepth = depth - 1;
	return 0;
}

/* 0x81091d02 */
int sndxSeqDriverInit(SndxArena *arena, void *params, void **outPool,
		      unsigned int *outElemSize, unsigned int *outCount)
{
	unsigned int maxSequences = 0;
	void *pool;

	sndxParamGetInt((const SndxParamList *)params, "maxSequences", 96, (int *)&maxSequences);
	if (maxSequences < 1u)
		maxSequences = 1u;
	else if (maxSequences > 1024u)
		maxSequences = 1024u;

	pool = sndxArenaAlloc(arena, maxSequences * sizeof(SndxSeqVoice), 1u);
	if (outPool != NULL)
		*outPool = pool;
	if (outElemSize != NULL)
		*outElemSize = sizeof(SndxSeqVoice);
	if (outCount != NULL)
		*outCount = maxSequences;
	return 0;
}

static inline void sndxSeqResetMidiChannels(SndxSeqVoice *seq)
{
	unsigned int ch;
	seq->m_state.m_midi.m_monoMask = 0;
	seq->m_state.m_midi.m_holdMask = 0;
	for (ch = 0; ch < 16u; ++ch) {
		unsigned short mask = (unsigned short)~(1u << ch);
		seq->m_state.m_midi.m_monoMask &= mask;
		seq->m_state.m_midi.m_holdMask &= mask;
		seq->m_channels[ch].m_program = 0;
		seq->m_channels[ch].m_bankMsb = 0;
		seq->m_channels[ch].m_bankLsb = 0;
		seq->m_channels[ch].m_nrpnParam = 0;
		seq->m_channels[ch].m_volume = 127;
		seq->m_channels[ch].m_expression = 127;
		seq->m_channels[ch].m_pan = 0;
		seq->m_channels[ch].m_pitchBend = 0;
	}
}

/* 0x81091d74 */
int sndxSeqDriverSetup(SndxSeqVoice *seq, const SndxSeqSetupParam *param)
{
	seq->m_isFinished = 0;
	seq->m_hasAutoStop = 0;
	seq->m_waitTicks = 0;
	seq->m_loopDepth = -1;

	if (param->m_seqType > 0) {
		if (param->m_seqType <= 1) {
			seq->m_formatType = 2;
			seq->m_state.m_midi.m_runningStatus = 0;
			seq->m_state.m_midi.m_timeDivision = 0;
			seq->m_state.m_midi.m_tickDurationUs = 0.0f;
			sndxSeqResetMidiChannels(seq);
			seq->m_eventDataOff = 0;
			seq->m_eventSize = 0;
			seq->m_eventOffset = 0;
			seq->m_eventBase = NULL;
		}
	} else if (param->m_seqType >= 0) {
		const SndxSeqHeader *hdr =
			(const SndxSeqHeader *)sndxResourceGetSeq(seq->m_resource,
								       param->m_seqIndex);
		const void *eventPtr = NULL;
		if (hdr == NULL)
			return sndxSeqLogError(-7, SNDX_PLAYER_SEQ_FILE, 188,
					       "Invalid sequence index (%d)\n",
					       param->m_seqIndex);
		if ((hdr->m_flags & 2u) != 0) {
			seq->m_flags |= 2u;
			seq->m_hasAutoStop = 1;
		}
		seq->m_seqHandle = param->m_seqIndex | 0x01000000u;
		if (hdr->m_format == 0) {
			seq->m_formatType = 0;
			sndxMemZero(seq->m_state.m_raw, 16u);
		} else if (hdr->m_format == 1) {
			seq->m_formatType = 1;
			seq->m_state.m_midi.m_runningStatus = 0;
			seq->m_state.m_midi.m_timeDivision = hdr->m_timeDivision;
			seq->m_state.m_midi.m_tickDurationUs =
				500000.0f / (float)hdr->m_timeDivision;
			sndxSeqResetMidiChannels(seq);
		}
		if (hdr->m_eventOffset != 0)
			eventPtr = (const unsigned char *)&hdr->m_eventOffset + hdr->m_eventOffset;
		seq->m_eventDataOff = (unsigned int)sndxResourceFindSubData(seq->m_resource,
									   eventPtr);
		seq->m_eventSize = hdr->m_eventSize;
		seq->m_eventOffset = 0;
		seq->m_eventBase = NULL;
	}
	return 0;
}

/* 0x81091f50 */
int sndxSeqSetVariable(SndxSeqVoice *seq, int scope, unsigned int index, int value)
{
	switch (scope) {
	case 0:
		if (index >= 4u)
			return -7;
		seq->m_instance->m_sharedVars[index] = value;
		break;
	case 1:
		if (index >= 4u)
			return -7;
		seq->m_state.m_localVars[index] = value;
		break;
	case 2: {
		int err = sceSndxSetGlobalVariable(index, value);
		if (err < 0)
			return err;
		break;
	}
	default:
		break;
	}
	return 0;
}

/* 0x81091fa2 */
int sndxSeqReadArg(SndxSeqVoice *seq, int defaultValue)
{
	unsigned char tag = seq->m_eventBase[seq->m_eventOffset];
	unsigned int kind = tag & 0xF0u;
	unsigned int digits = tag & 0x0Fu;

	if (kind >= 0xA0u)
		return defaultValue;

	seq->m_eventOffset += 1u;

	if (kind == 0x50u || kind == 0x60u) {
		unsigned int count = (unsigned int)sndxSeqReadBcd(seq, digits);
		int mode = 0;
		int values[count];
		int weights[count];
		int totalWeight = 0;
		unsigned int i;
		int pick;
		int accum = 0;

		if (count == 0)
			return defaultValue;

		if (kind == 0x60u) {
			int m = sndxSeqReadArg(seq, 0);
			if (m >= 1 && m <= 3)
				mode = m;
		}

		for (i = 0; i < count; ++i) {
			int val = sndxSeqReadArg(seq, 0);
			int w = sndxSeqReadArg(seq, 0);
			if (w < 0)
				w = -w;
			values[i] = val;
			weights[i] = w;
			totalWeight += w;
		}

		if (totalWeight == 0) {
			for (i = 0; i < count; ++i)
				weights[i] = 1;
			totalWeight = (int)count;
		}

		pick = sndxSeqCalcRandom(seq->m_voiceId,
					 seq->m_eventDataOff + seq->m_eventOffset,
					 mode, totalWeight);
		for (i = 0; i < count; ++i) {
			if (weights[i] != 0) {
				int next = accum + weights[i];
				if (pick >= accum && pick < next)
					return values[i];
				accum = next;
			}
		}
		return 0;
	}

	if (kind == 0x20u || kind == 0x30u) {
		int mode = 0;
		int minVal;
		int maxVal;
		int step;
		int range;

		if (kind == 0x30u) {
			int m = sndxSeqReadArg(seq, 0);
			if (m >= 1 && m <= 3)
				mode = m;
		}

		minVal = sndxSeqReadArg(seq, 0);
		maxVal = sndxSeqReadArg(seq, 0);
		step = sndxSeqReadArg(seq, 0);
		if (maxVal < minVal) {
			int tmp = minVal;
			minVal = maxVal;
			maxVal = tmp;
		}
		if (step <= 0)
			step = 1;
		range = (maxVal - minVal + step) / step;
		return minVal + step * sndxSeqCalcRandom(seq->m_voiceId,
							 seq->m_eventDataOff + seq->m_eventOffset,
							 mode, range);
	}

	if (kind != 0x00u && kind != 0x10u) {
		sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 538,
				"Unknown SFX data type (%X)\n", tag);
		return 0;
	}

	{
		int val = sndxSeqReadBcd(seq, digits);
		if (kind == 0x10u)
			val = -val;
		return val;
	}
}

/* 0x8109224a */
int sndxSeqDispatchControl(SndxSeqVoice *seq, int target, unsigned int ctrlType,
			   int value, unsigned int fadeMs, int arg)
{
	int mapped = kSndxSeqControlMap[ctrlType];
	if (ctrlType >= 0x80u && mapped < 0)
		return sndxSeqLogError(-7, SNDX_PLAYER_SEQ_FILE, 782,
				       "Unsupported control type (%d)\n", ctrlType);

	if (mapped == 3 || mapped == 4 || mapped == 5 || mapped == 6 || mapped == 8 ||
	    (mapped >= 41 && mapped <= 44) || (mapped >= 29 && mapped <= 32) ||
	    (mapped >= 4104 && mapped <= 4107) || (mapped >= 4108 && mapped <= 4111)) {
		value *= 4;
	} else if (mapped >= 4096 && mapped <= 4099) {
		value = kSndxSeqControlMap[value];
	}

	sndxPlayerDispatchControl(seq, target, (unsigned int)mapped, value,
				  (float)fadeMs * 0.001f, arg);
	return 0;
}

/* 0x81092342 */
int sndxSeqSendNoteEvent(SndxSeqVoice *seq, int target, int unused,
			 int hasFlagA, unsigned int note, unsigned int group,
			 unsigned int bank, int hasFlagB, int pan,
			 int hasFlagC, unsigned int extra, int arg)
{
	unsigned int flagA = (hasFlagA == 1) ? 1u : 0u;
	unsigned int clampedNote = (note < 0x7Fu) ? note : 0x7Fu;
	unsigned int clampedGroup = (group < 0xFu) ? group : 0xFu;
	unsigned int clampedBank = (bank < 0xFu) ? bank : 0xFu;
	unsigned int flagC = (hasFlagC == 1) ? 1u : 0u;
	unsigned int modeBits;
	unsigned int panVal;
	unsigned int packed;
	(void)unused;

	if (flagC >= 0x1Fu)
		flagC = 0x1Fu;

	if (pan < 0) {
		modeBits = (hasFlagB == 1) ? 6u : 2u;
		panVal = (unsigned int)(pan + 127);
	} else {
		modeBits = (hasFlagB == 1) ? 4u : 0u;
		panVal = (unsigned int)(127 - pan);
	}

	packed = (clampedGroup << 20) | extra | (panVal << 6) | (clampedBank << 16) |
		 (clampedNote << 24) | (flagA << 31) | (flagC << 5) |
		 ((((modeBits >> 1) | (modeBits << 31)) & 3u) << 14);
	sndxPlayerDispatchControl(seq, target, 0x2000u, (int)packed, 0.0f, arg);
	return 0;
}

/* 0x81092424 */
int sndxSeqProcessSfxCommand(SndxSeqVoice *seq)
{
	unsigned int cmdOffset = seq->m_eventOffset;
	unsigned char op = seq->m_eventBase[cmdOffset];
	seq->m_eventOffset = cmdOffset + 1u;

	while ((op & 0xF0u) < 0xA0u) {
		if (seq->m_eventOffset >= seq->m_eventSize)
			return -8;
		op = seq->m_eventBase[seq->m_eventOffset++];
	}

	switch (op) {
	case 0xA0: {
		int target = sndxSeqReadArg(seq, 0);
		int arg = sndxSeqReadArg(seq, 0);
		SndxSeqSfxSimpleCmd cmd;
		cmd.m_cmdSize = 24u;
		cmd.m_voiceId = seq->m_voiceId;
		cmd.m_targetId = (unsigned int)target;
		cmd.m_paramA = (unsigned char)seq->m_seqParamA;
		cmd.m_flags = 0x80u;
		cmd.m_reserved = 0;
		cmd.m_zero = 0;
		cmd.m_offset = 0;
		cmd.m_velocity = (unsigned int)arg;
		sndxPlayerCreateNode(seq, seq->m_instance, &cmd, NULL);
		return 0;
	}
	case 0xA1:
	case 0xAA:
		return sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 1182,
				       "Currently unsupported (%X)\n", op);
	case 0xA2: {
		int target = sndxSeqReadArg(seq, 0);
		int arg = sndxSeqReadArg(seq, 0);
		SndxSeqSfxSimpleCmd cmd;
		cmd.m_cmdSize = 40u;
		cmd.m_voiceId = seq->m_voiceId;
		cmd.m_targetId = (unsigned int)target;
		cmd.m_paramA = (unsigned char)seq->m_seqParamA;
		cmd.m_flags = 0;
		cmd.m_reserved = 0;
		cmd.m_zero = 0;
		cmd.m_offset = 0;
		cmd.m_velocity = (unsigned int)arg;
		sndxPlayerCreateNode(seq, seq->m_instance, &cmd, NULL);
		return 0;
	}
	case 0xA3: {
		int target = sndxSeqReadArg(seq, 0);
		int arg = sndxSeqReadArg(seq, 0);
		SndxSeqSfxSimpleCmd cmd;
		cmd.m_cmdSize = 28u;
		cmd.m_voiceId = seq->m_voiceId;
		cmd.m_targetId = (unsigned int)target;
		cmd.m_paramA = (unsigned char)seq->m_seqParamA;
		cmd.m_flags = 1u;
		cmd.m_reserved = 0;
		cmd.m_zero = 0;
		cmd.m_offset = 0;
		cmd.m_velocity = (unsigned int)arg;
		sndxPlayerCreateNode(seq, seq->m_instance, &cmd, NULL);
		return 0;
	}
	case 0xA4: {
		int target = sndxSeqReadArg(seq, 0);
		int bank = sndxSeqReadArg(seq, 0);
		int program = sndxSeqReadArg(seq, 0);
		int note = sndxSeqReadArg(seq, 0);
		int velocity = sndxSeqReadArg(seq, 4096);
		SndxSeqSfxToneCmd cmd;
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_PLAY_TONE %d,%d,%d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, bank, program, note, velocity);
		}
		cmd.m_cmdSize = 28u;
		cmd.m_voiceId = seq->m_voiceId;
		cmd.m_targetId = (unsigned int)target;
		cmd.m_paramA = (unsigned char)seq->m_seqParamA;
		cmd.m_flags = 0x82u;
		cmd.m_reserved = 0;
		cmd.m_zero = 0;
		cmd.m_bank = (unsigned int)bank;
		cmd.m_program = (unsigned int)program;
		cmd.m_note = (unsigned int)note;
		cmd.m_velocity = (unsigned int)(velocity * 4);
		sndxPlayerCreateNode(seq, seq->m_instance, &cmd, NULL);
		return 0;
	}
	case 0xA5: {
		int target = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_RELEASE %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, allFlag);
		}
		return sndxPlayerVisitWithCallback(seq, (unsigned int)target, 3,
						   allFlag != 0 ? 0x01000000u : 0x10000000u);
	}
	case 0xA6: {
		int target = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_BREAK %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, allFlag);
		}
		return sndxPlayerVisitWithCallback(seq, (unsigned int)target, 4,
						   allFlag != 0 ? 0x01000000u : 0x10000000u);
	}
	case 0xA7: {
		int target = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_STOP %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, allFlag);
		}
		return sndxPlayerVisitWithCallback(seq, (unsigned int)target, 6,
						   allFlag != 0 ? 0x01000000u : 0x10000000u);
	}
	case 0xA8: {
		int target = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_SYNC %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, allFlag);
		}
		if (sndxPlayerCountNodes(seq, (unsigned int)target,
					 allFlag != 0 ? 0x01000000u : 0x10000000u) != 0) {
			seq->m_eventOffset = cmdOffset;
			seq->m_waitTicks = 1;
		}
		return 0;
	}
	case 0xA9: {
		int target = sndxSeqReadArg(seq, 0);
		int ctrlType = sndxSeqReadArg(seq, 0);
		int value = sndxSeqReadArg(seq, 0);
		int fadeMs = sndxSeqReadArg(seq, 0);
		int flagA = sndxSeqReadArg(seq, 0);
		int flagB = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_SET_PARAM %d,%d,%d,%d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, ctrlType, value, fadeMs, flagA, flagB);
		}
		return sndxSeqDispatchControl(seq, target, (unsigned int)ctrlType, value,
					      (unsigned int)fadeMs,
					      (int)((flagB != 0 ? 0x01000000u : 0x10000000u) |
						    (flagA != 0 ? 1u : 0u)));
	}
	case 0xAB: {
		int target = sndxSeqReadArg(seq, 0);
		int unused = sndxSeqReadArg(seq, 0);
		int hasFlagA = sndxSeqReadArg(seq, 0);
		int note = sndxSeqReadArg(seq, 0);
		int group = sndxSeqReadArg(seq, 0);
		int bank = sndxSeqReadArg(seq, 0);
		int hasFlagB = sndxSeqReadArg(seq, 0);
		int pan = sndxSeqReadArg(seq, 0);
		int hasFlagC = sndxSeqReadArg(seq, 0);
		int extra = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_ADSR %d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, unused, hasFlagA, note, group, bank,
				      hasFlagB, pan, hasFlagC, extra);
		}
		return sndxSeqSendNoteEvent(seq, target, unused, hasFlagA, (unsigned int)note,
					    (unsigned int)group, (unsigned int)bank, hasFlagB,
					    pan, hasFlagC, (unsigned int)extra,
					    (int)(allFlag != 0 ? 0x01000000u : 0x10000000u));
	}
	case 0xAC: {
		int target = sndxSeqReadArg(seq, 0);
		int flagA = sndxSeqReadArg(seq, 0);
		int note = sndxSeqReadArg(seq, 0);
		int sustain = sndxSeqReadArg(seq, 0);
		int rate = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_ENVELOPE %d,%d,%d,%d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, flagA, note, sustain, rate, allFlag);
		}
		sndxSeqSendEnvelope(seq, target, flagA, note, sustain, rate, allFlag);
		return 0;
	}
	case 0xB0: {
		int target = sndxSeqReadArg(seq, 0);
		int program = sndxSeqReadArg(seq, 0);
		int note = sndxSeqReadArg(seq, 0);
		int velocity = sndxSeqReadArg(seq, 4096);
		SndxSeqSfxToneCmd cmd;
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_PLAY %d,%d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, program, note, velocity);
		}
		cmd.m_cmdSize = 28u;
		cmd.m_voiceId = seq->m_voiceId;
		cmd.m_targetId = (unsigned int)target | 0x80000000u;
		cmd.m_paramA = (unsigned char)seq->m_seqParamA;
		cmd.m_flags = 0x82u;
		cmd.m_reserved = 0;
		cmd.m_zero = 0;
		cmd.m_bank = 1u;
		cmd.m_program = (unsigned int)program;
		cmd.m_note = (unsigned int)note;
		cmd.m_velocity = (unsigned int)(velocity * 4);
		sndxPlayerCreateNode(seq, seq->m_instance, &cmd, NULL);
		return 0;
	}
	case 0xB1: {
		int target = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_STOP %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, allFlag);
		}
		return sndxPlayerVisitWithCallback(seq, (unsigned int)target | 0x80000000u, 6,
						   allFlag != 0 ? 0x01000000u : 0x10000000u);
	}
	case 0xB2: {
		int target = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_RELEASE %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, allFlag);
		}
		return sndxPlayerVisitWithCallback(seq, (unsigned int)target | 0x80000000u, 3,
						   allFlag != 0 ? 0x01000000u : 0x10000000u);
	}
	case 0xB3: {
		int target = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_SYNC %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, allFlag);
		}
		if (sndxPlayerCountNodes(seq, (unsigned int)target | 0x80000000u,
					 allFlag != 0 ? 0x01000000u : 0x10000000u) != 0) {
			seq->m_eventOffset = cmdOffset;
			seq->m_waitTicks = 1;
		}
		return 0;
	}
	case 0xC0: {
		int target = sndxSeqReadArg(seq, 0);
		int ctrlType = sndxSeqReadArg(seq, 0);
		int value = sndxSeqReadArg(seq, 0);
		int fadeMs = sndxSeqReadArg(seq, 0);
		int flagA = sndxSeqReadArg(seq, 0);
		int flagB = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_MIDI_PARAM %d,%d,%d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, ctrlType, value, fadeMs, flagA);
		}
		return sndxSeqDispatchControl(seq, target, (unsigned int)ctrlType, value,
					      (unsigned int)fadeMs,
					      (int)((flagB != 0 ? 0x01000000u : 0x10000000u) |
						    (flagA != 0 ? 1u : 0u)));
	}
	case 0xC3: {
		int target = sndxSeqReadArg(seq, 0);
		int unused = sndxSeqReadArg(seq, 0);
		int hasFlagA = sndxSeqReadArg(seq, 0);
		int note = sndxSeqReadArg(seq, 0);
		int group = sndxSeqReadArg(seq, 0);
		int bank = sndxSeqReadArg(seq, 0);
		int hasFlagB = sndxSeqReadArg(seq, 0);
		int pan = sndxSeqReadArg(seq, 0);
		int hasFlagC = sndxSeqReadArg(seq, 0);
		int extra = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_MIDI_ADSR %d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, unused, hasFlagA, note, group, bank,
				      hasFlagB, pan, hasFlagC, extra);
		}
		return sndxSeqSendNoteEvent(seq, target, unused, hasFlagA, (unsigned int)note,
					    (unsigned int)group, (unsigned int)bank, hasFlagB,
					    pan, hasFlagC, (unsigned int)extra,
					    (int)(allFlag != 0 ? 0x01000000u : 0x10000000u));
	}
	case 0xC4: {
		int target = sndxSeqReadArg(seq, 0);
		int flagA = sndxSeqReadArg(seq, 0);
		int note = sndxSeqReadArg(seq, 0);
		int sustain = sndxSeqReadArg(seq, 0);
		int rate = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_MIDI_ADSR %d,%d,%d,%d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, flagA, note, sustain, rate, allFlag);
		}
		sndxSeqSendEnvelope(seq, target, flagA, note, sustain, rate, allFlag);
		return 0;
	}
	case 0xD0: {
		int target = sndxSeqReadArg(seq, 0);
		int program = sndxSeqReadArg(seq, 0);
		int note = sndxSeqReadArg(seq, 0);
		int velocity = sndxSeqReadArg(seq, 4096);
		SndxSeqSfxToneCmd cmd;
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_MIDI_PLAY %d,%d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, program, note, velocity);
		}
		cmd.m_cmdSize = 28u;
		cmd.m_voiceId = seq->m_voiceId;
		cmd.m_targetId = (unsigned int)target;
		cmd.m_paramA = (unsigned char)seq->m_seqParamA;
		cmd.m_flags = 0x82u;
		cmd.m_reserved = 0;
		cmd.m_zero = 0;
		cmd.m_bank = 0;
		cmd.m_program = (unsigned int)program;
		cmd.m_note = (unsigned int)note;
		cmd.m_velocity = (unsigned int)(velocity * 4);
		sndxPlayerCreateNode(seq, seq->m_instance, &cmd, NULL);
		return 0;
	}
	case 0xD1: {
		int target = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_MIDI_STOP %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, allFlag);
		}
		return sndxPlayerVisitWithCallback(seq, (unsigned int)target, 6,
						   allFlag != 0 ? 0x01000000u : 0x10000000u);
	}
	case 0xD2: {
		int target = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_MIDI_RELEASE %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, allFlag);
		}
		return sndxPlayerVisitWithCallback(seq, (unsigned int)target, 3,
						   allFlag != 0 ? 0x01000000u : 0x10000000u);
	}
	case 0xD3: {
		int target = sndxSeqReadArg(seq, 0);
		int allFlag = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_MIDI_SYNC %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      target, allFlag);
		}
		if (sndxPlayerCountNodes(seq, (unsigned int)target,
					 allFlag != 0 ? 0x01000000u : 0x10000000u) != 0) {
			seq->m_eventOffset = cmdOffset;
			seq->m_waitTicks = 1;
		}
		return 0;
	}
	case 0xE0:
	case 0xE1:
	case 0xE2:
	case 0xE3:
	case 0xE4:
	case 0xE5:
	case 0xE6:
	case 0xE7:
	case 0xE8: {
		unsigned char tag = seq->m_eventBase[seq->m_eventOffset++];
		unsigned int varType = tag & 0xF0u;
		unsigned int varIdx = (unsigned int)sndxSeqReadBcd(seq, varType);
		int scope;
		if (varType == 0u)
			scope = 2;
		else if (varType == 2u)
			scope = 0;
		else if (varType == 3u)
			scope = 1;
		else
			return sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 1053,
					       "Invalid variable type (%d)\n", varType);
		return sndxSeqSetVariable(seq, scope, varIdx, 0);
	}
	case 0xF0:
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_NONE\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq);
		}
		return 0;
	case 0xF1: {
		int waitMs = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_WAIT %d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq, waitMs);
		}
		seq->m_waitTicks += 1000 * waitMs;
		return 0;
	}
	case 0xF2: {
		int target = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_JUMP %d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq, target);
		}
		return sndxSeqApplyJump(seq, target, cmdOffset);
	}
	case 0xF3: {
		int count = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_LOOP_BEGIN %d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq, count);
		}
		return sndxSeqPushLoop(seq, count, NULL, 0);
	}
	case 0xF4:
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_LOOP_END\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq);
		}
		return sndxSeqLoopEnd(seq);
	case 0xF5: {
		int lhs = sndxSeqReadArg(seq, 0);
		int rhs = sndxSeqReadArg(seq, 0);
		int target = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_JUMP_EQ %d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      lhs, rhs, target);
		}
		if (lhs != rhs)
			return 0;
		return sndxSeqApplyJump(seq, target, cmdOffset);
	}
	case 0xF6: {
		int lhs = sndxSeqReadArg(seq, 0);
		int rhs = sndxSeqReadArg(seq, 0);
		int target = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_JUMP_NE %d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      lhs, rhs, target);
		}
		if (lhs == rhs)
			return 0;
		return sndxSeqApplyJump(seq, target, cmdOffset);
	}
	case 0xF7: {
		int lhs = sndxSeqReadArg(seq, 0);
		int rhs = sndxSeqReadArg(seq, 0);
		int target = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_JUMP_GT %d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      lhs, rhs, target);
		}
		if (lhs >= rhs)
			return 0;
		return sndxSeqApplyJump(seq, target, cmdOffset);
	}
	case 0xF8: {
		int lhs = sndxSeqReadArg(seq, 0);
		int rhs = sndxSeqReadArg(seq, 0);
		int target = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_JUMP_GE %d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      lhs, rhs, target);
		}
		if (lhs > rhs)
			return 0;
		return sndxSeqApplyJump(seq, target, cmdOffset);
	}
	case 0xF9: {
		int marker = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_MARKER %d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq, marker);
		}
		sndxInstanceNotify(seq->m_instance->m_ownerId, 16u, marker, 0, NULL);
		return 0;
	}
	case 0xFA: {
		int bank = sndxSeqReadArg(seq, 0);
		int tone = sndxSeqReadArg(seq, 0);
		unsigned int toneId;
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_BREAK_TONE %d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      bank, tone);
		}
		toneId = sndxSeqResolveToneId(seq, bank, tone);
		return sndxPlayerVisitWithCallback(seq, toneId, 4, 0x02000000u);
	}
	case 0xFB: {
		int bank = sndxSeqReadArg(seq, 0);
		int tone = sndxSeqReadArg(seq, 0);
		int mode = sndxSeqReadArg(seq, 0);
		int visitOp;
		unsigned int toneId;
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_STOP_TONE %d,%d,%d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      bank, tone, mode);
		}
		if (mode == 0)
			visitOp = 6;
		else if (mode == 1)
			visitOp = 3;
		else if (mode == 2)
			visitOp = 5;
		else
			return sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 981,
					       "Unknown stop mode (%d)\n", mode);
		toneId = sndxSeqResolveToneId(seq, bank, tone);
		return sndxPlayerVisitWithCallback(seq, toneId, visitOp, 0x02000000u);
	}
	case 0xFC: {
		int arg = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_HOLD_BEGIN %d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq, arg);
		}
		return 0;
	}
	case 0xFD:
		if ((seq->m_playFlags & 8u) == 0) {
			seq->m_eventOffset = cmdOffset;
			seq->m_waitTicks = 1;
		}
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_WAIT_REPEASE\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq);
		}
		return 0;
	case 0xFE: {
		int val = sndxSeqReadArg(seq, 0);
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_TRACE %d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq, val);
		}
		sndxSeqLogTrace("%X(%d)\n", val, val);
		return 0;
	}
	case 0xFF:
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_TERM\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq);
		}
		seq->m_isFinished = 1;
		return 0;
	default:
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:SFX_UNKNOWN\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq);
		}
		return sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 1270,
				       "Unknown SFX command (%X)\n", op);
	}
}

/* 0x81093fc0 */
int sndxSeqMidiNote(SndxSeqVoice *seq, const unsigned char *msg, unsigned char isNoteOn)
{
	unsigned int ch = msg[0] & 0x0Fu;
	unsigned int note = msg[1];
	unsigned int vel = (unsigned int)msg[2] << 7;
	unsigned short chMask = (unsigned short)(1u << ch);

	if (sndxSeqIsTraceEnabled()) {
		sndxLogPrintf(0, 0x20000, 0, NULL, 0,
			      "$%x,$%p,$%p:MIDI_NOTE $%02x,$%02x,$%02x\n",
			      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
			      msg[0], msg[1], msg[2]);
	}

	if (vel == 0u)
		isNoteOn = 0;
	if ((seq->m_state.m_midi.m_holdMask & chMask) != 0 && isNoteOn == 0)
		return 0;

	{
		unsigned int keyId = (note & 0x00FFFFFFu) | (ch << 24);
		if (isNoteOn != 0) {
			SndxMidiChannel *chan = &seq->m_channels[ch];
			if ((seq->m_state.m_midi.m_monoMask & chMask) != 0)
				sndxPlayerVisitWithCallback(seq, ch, 6, 0x20000000u);
			if (chan->m_bankMsb < 4u) {
				int voiceId = seq->m_instance->m_sharedVars[chan->m_bankMsb];
				SndxSeqPlayCmd cmd;
				void *createdNodes[16];
				int created;
				int i;
				if (voiceId < 0)
					voiceId = (int)seq->m_voiceId;
				cmd.m_cmdSize = 28u;
				cmd.m_voiceId = (unsigned int)voiceId;
				cmd.m_targetId = keyId;
				cmd.m_paramA = (unsigned char)ch;
				cmd.m_flags = 0x82u;
				cmd.m_reserved = 0;
				cmd.m_zero = 0;
				cmd.m_bankLsb = chan->m_bankLsb;
				cmd.m_program = chan->m_program;
				cmd.m_note = (unsigned short)note;
				cmd.m_velocity = (unsigned short)vel;
				created = sndxPlayerCreateNode(seq, seq->m_instance, &cmd, createdNodes);
				for (i = 0; i < created; ++i) {
					void *node = createdNodes[i];
					sndxPlayerSetParamFade(node, 3u,
							       (int)chan->m_volume * (int)chan->m_expression,
							       0.0f, 0);
					sndxPlayerSetParamFade(node, 7u, (int)chan->m_pan << 4, 0.0f, 0);
					sndxPlayerSetParamFade(node, 13u, chan->m_pitchBend, 0.0f, 0);
				}
			}
		} else {
			sndxPlayerVisitWithCallback(seq, keyId, 3, 0x10000000u);
		}
	}
	return 0;
}

/* 0x81094196 */
int sndxSeqMidiControlChange(SndxSeqVoice *seq, const unsigned char *msg)
{
	unsigned int status = msg[0];
	unsigned int ch = status & 0x0Fu;
	unsigned int cc = msg[1];
	unsigned int val = msg[2];
	SndxSeqInstanceRef *inst = seq->m_instance;
	SndxMidiChannel *chan = &seq->m_channels[ch];

	if (sndxSeqIsTraceEnabled()) {
		sndxLogPrintf(0, 0x20000, 0, NULL, 0,
			      "$%x,$%p,$%p:MIDI_CONTROL_CHANGE $%02x,$%02x,$%02x\n",
			      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
			      msg[0], msg[1], msg[2]);
	}

	if (cc >= inst->m_midiCcMin && cc <= inst->m_midiCcMax) {
		unsigned int packed = ((ch | 0xB0u) << 16) | (cc << 8) | val;
		sndxInstanceNotify(inst->m_ownerId, 33u, (int)packed, 0, NULL);
	}

	if (cc <= 95u) {
		if (cc <= 31u) {
			switch (cc) {
			case 0:
				chan->m_bankMsb = (unsigned char)val;
				break;
			case 6:
				chan->m_nrpnParam = (unsigned char)val;
				break;
			case 7:
				chan->m_volume = (unsigned char)val;
				sndxPlayerDispatchControl(seq, (int)ch, 3u,
							  (int)(val * chan->m_expression),
							  0.0f, (int)0x20000000u);
				break;
			case 10:
				chan->m_pan = (signed char)((int)val - 64);
				sndxPlayerDispatchControl(seq, (int)ch, 7u,
							  (int)chan->m_pan << 4,
							  0.0f, (int)0x20000000u);
				break;
			case 11:
				chan->m_expression = (unsigned char)val;
				sndxPlayerDispatchControl(seq, (int)ch, 3u,
							  (int)(val * chan->m_volume),
							  0.0f, (int)0x20000000u);
				break;
			default:
				break;
			}
		} else if (cc == 32u) {
			chan->m_bankLsb = (unsigned char)val;
		} else if (cc == 64u) {
			unsigned short chMask = (unsigned short)(1u << ch);
			if (val < 0x40u) {
				sndxPlayerVisitWithCallback(seq, ch, 3, 0x20000000u);
				seq->m_state.m_midi.m_holdMask &= (unsigned short)~chMask;
			} else {
				seq->m_state.m_midi.m_holdMask |= chMask;
			}
		}
		return 0;
	}

	if (cc > 119u) {
		if (cc <= 127u) {
			switch (cc) {
			case 120:
				sndxPlayerVisitWithCallback(seq, ch, 6, 0x20000000u);
				break;
			case 121: {
				unsigned short mask = (unsigned short)~(1u << ch);
				seq->m_state.m_midi.m_monoMask &= mask;
				seq->m_state.m_midi.m_holdMask &= mask;
				chan->m_program = 0;
				chan->m_bankMsb = 0;
				chan->m_bankLsb = 0;
				chan->m_nrpnParam = 0;
				chan->m_volume = 127;
				chan->m_expression = 127;
				chan->m_pan = 0;
				chan->m_pitchBend = 0;
				sndxPlayerDispatchControl(seq, (int)ch, 3u,
							  (int)chan->m_expression * (int)chan->m_volume,
							  0.0f, (int)0x20000000u);
				sndxPlayerDispatchControl(seq, (int)ch, 7u,
							  (int)chan->m_pan << 4,
							  0.0f, (int)0x20000000u);
				sndxPlayerDispatchControl(seq, (int)ch, 13u,
							  chan->m_pitchBend,
							  0.0f, (int)0x20000000u);
				break;
			}
			case 123:
				sndxPlayerVisitWithCallback(seq, ch, 3, 0x20000000u);
				break;
			case 126:
				seq->m_state.m_midi.m_monoMask |= (unsigned short)(1u << ch);
				break;
			case 127:
				seq->m_state.m_midi.m_monoMask &= (unsigned short)~(1u << ch);
				break;
			default:
				break;
			}
		}
		return 0;
	}

	if (cc == 96u) {
		chan->m_nrpnParam += 1u;
		return 0;
	}
	if (cc == 97u) {
		chan->m_nrpnParam -= 1u;
		return 0;
	}
	if (cc == 99u) {
		switch (val) {
		case 0x14u:
			return sndxSeqPushLoop(seq, chan->m_nrpnParam, NULL, 0);
		case 0x16u:
			sndxInstanceNotify(inst->m_ownerId, 35u, chan->m_nrpnParam, 0, NULL);
			return 0;
		case 0x1Eu:
			return sndxSeqLoopEnd(seq);
		default:
			break;
		}
	}
	return 0;
}

/* 0x8109458e */
int sndxSeqMidiPitchBend(SndxSeqVoice *seq, const unsigned char *msg)
{
	unsigned int ch = msg[0] & 0x0Fu;
	int bend = (int)(((unsigned int)msg[2] << 8) | ((unsigned int)msg[1] << 1)) - 0x4000;

	if (sndxSeqIsTraceEnabled()) {
		sndxLogPrintf(0, 0x20000, 0, NULL, 0,
			      "$%x,$%p,$%p:MIDI_PITCH_BEND $%02x,$%02x,$%02x\n",
			      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
			      msg[0], msg[1], msg[2]);
	}

	seq->m_channels[ch].m_pitchBend = (signed short)bend;
	sndxPlayerDispatchControl(seq, (int)ch, 13u, (signed short)bend,
				  0.0f, (int)0x20000000u);
	return 0;
}

/* 0x81094640 */
int sndxSeqMidiMeta(SndxSeqVoice *seq)
{
	unsigned char metaType = seq->m_eventBase[seq->m_eventOffset++];
	unsigned int len = sndxSeqReadVlq(seq);
	const unsigned char *data = seq->m_eventBase + seq->m_eventOffset;
	seq->m_eventOffset += len;

	switch (metaType) {
	case 0x06:
		if (len != 0 && data[len - 1] == '[') {
			int loopCount = 0;
			const void *cbData = NULL;
			unsigned int iterCount = 0;
			if (data[0] == '?') {
				cbData = data + 1;
				iterCount = len - 2u;
			} else {
				const unsigned char *p = data;
				while (*p != '\0' && *p >= '0' && *p <= '9') {
					loopCount = loopCount * 10 + (*p - '0');
					++p;
				}
			}
			if (sndxSeqIsTraceEnabled()) {
				sndxLogPrintf(0, 0x20000, 0, NULL, 0,
					      "$%x,$%p,$%p:MIDI_LOOP_BEGIN \"%s\"\n",
					      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
					      (const char *)data);
			}
			return sndxSeqPushLoop(seq, loopCount, cbData, iterCount);
		}
		if (data[0] == ']') {
			if (sndxSeqIsTraceEnabled()) {
				sndxLogPrintf(0, 0x20000, 0, NULL, 0,
					      "$%x,$%p,$%p:MIDI_LOOP_END \"%s\"\n",
					      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
					      (const char *)data);
			}
			return sndxSeqLoopEnd(seq);
		}
		sndxInstanceNotify(seq->m_instance->m_ownerId, 35u, 0, 0, data);
		return 0;
	case 0x2F:
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:MIDI_END\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq);
		}
		seq->m_isFinished = 1;
		return 0;
	case 0x51: {
		int tempo = ((int)data[0] << 16) | ((int)data[1] << 8) | (int)data[2];
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:MIDI_BPM %d\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq, tempo);
		}
		seq->m_state.m_midi.m_tickDurationUs =
			(float)tempo / (float)seq->m_state.m_midi.m_timeDivision;
		return 0;
	}
	default:
		return 0;
	}
}

/* 0x810948de */
int sndxSeqProcessMidiCommand(SndxSeqVoice *seq)
{
	unsigned char msg[3];
	unsigned char status;
	unsigned int kind;
	SndxSeqInstanceRef *inst = seq->m_instance;

	if ((seq->m_eventBase[seq->m_eventOffset] & 0x80u) != 0) {
		status = seq->m_eventBase[seq->m_eventOffset++];
		seq->m_state.m_midi.m_runningStatus = status;
	} else {
		status = seq->m_state.m_midi.m_runningStatus;
	}
	msg[0] = status;

	if (inst->m_midiMsgMin != 0 && inst->m_midiMsgMax != 0) {
		unsigned int hi = status & 0xF0u;
		unsigned int lo = status & 0x0Fu;
		if (hi >= (inst->m_midiMsgMin & 0xF0u) && hi <= (inst->m_midiMsgMax & 0xF0u) &&
		    lo >= (inst->m_midiMsgMin & 0x0Fu) && lo <= (inst->m_midiMsgMax & 0x0Fu)) {
			unsigned int packed = ((unsigned int)status << 16) |
					      ((unsigned int)seq->m_eventBase[seq->m_eventOffset] << 8) |
					      seq->m_eventBase[seq->m_eventOffset + 1u];
			sndxInstanceNotify(inst->m_ownerId, 32u, (int)packed, 0, NULL);
		}
	}

	kind = status & 0xF0u;
	switch (kind) {
	case 0x80:
		msg[1] = seq->m_eventBase[seq->m_eventOffset++];
		msg[2] = seq->m_eventBase[seq->m_eventOffset++];
		return sndxSeqMidiNote(seq, msg, 0);
	case 0x90:
		msg[1] = seq->m_eventBase[seq->m_eventOffset++];
		msg[2] = seq->m_eventBase[seq->m_eventOffset++];
		return sndxSeqMidiNote(seq, msg, 1u);
	case 0xA0:
		msg[1] = seq->m_eventBase[seq->m_eventOffset++];
		msg[2] = seq->m_eventBase[seq->m_eventOffset++];
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:MIDI_KEY_PRESSURE $%02x,$%02x,$%02x\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      msg[0], msg[1], msg[2]);
		}
		return 0;
	case 0xB0:
		msg[1] = seq->m_eventBase[seq->m_eventOffset++];
		msg[2] = seq->m_eventBase[seq->m_eventOffset++];
		return sndxSeqMidiControlChange(seq, msg);
	case 0xC0:
		msg[1] = seq->m_eventBase[seq->m_eventOffset++];
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:MIDI_PROGRAM_CHANGE $%02x,$%02x\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      msg[0], msg[1]);
		}
		seq->m_channels[status & 0x0Fu].m_program = msg[1];
		return 0;
	case 0xD0:
		msg[1] = seq->m_eventBase[seq->m_eventOffset++];
		if (sndxSeqIsTraceEnabled()) {
			sndxLogPrintf(0, 0x20000, 0, NULL, 0,
				      "$%x,$%p,$%p:MIDI_CHANNEL_PRESSURE $%02x,$%02x\n",
				      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
				      msg[0], msg[1]);
		}
		return 0;
	case 0xE0:
		msg[1] = seq->m_eventBase[seq->m_eventOffset++];
		msg[2] = seq->m_eventBase[seq->m_eventOffset++];
		return sndxSeqMidiPitchBend(seq, msg);
	case 0xF0:
		return sndxSeqMidiMeta(seq);
	default:
		seq->m_eventOffset += 1u;
		return sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 1873,
				       "Unknown MIDI message %02X\n", status);
	}
}

/* 0x81094c1e */
int sndxSeqProcessRealtimeMidi(SndxSeqVoice *seq)
{
	void *stream = seq->m_instance->m_midiStream;
	int needMore = 0;
	if (stream == NULL)
		return 0;

	while (needMore == 0) {
		unsigned int avail = 0;
		unsigned char msg[3];
		int err = 0;
		sndxStreamPeekRegion(stream, NULL, NULL, &avail);
		if (avail == 0)
			break;
		sndxStreamMidiPeek(stream, msg, 1u);
		switch (msg[0] & 0xF0u) {
		case 0x80:
			if (avail < 3u) {
				needMore = 1;
				break;
			}
			sndxStreamMidiRead(stream, msg, 3u);
			err = sndxSeqMidiNote(seq, msg, 0);
			break;
		case 0x90:
			if (avail < 3u) {
				needMore = 1;
				break;
			}
			sndxStreamMidiRead(stream, msg, 3u);
			err = sndxSeqMidiNote(seq, msg, 1u);
			break;
		case 0xA0:
			if (avail < 3u) {
				needMore = 1;
				break;
			}
			sndxStreamMidiRead(stream, msg, 3u);
			if (sndxSeqIsTraceEnabled()) {
				sndxLogPrintf(0, 0x20000, 0, NULL, 0,
					      "$%x,$%p,$%p:MIDI_KEY_PRESSURE $%02x,$%02x,$%02x\n",
					      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
					      msg[0], msg[1], msg[2]);
			}
			break;
		case 0xB0:
			if (avail < 3u) {
				needMore = 1;
				break;
			}
			sndxStreamMidiRead(stream, msg, 3u);
			err = sndxSeqMidiControlChange(seq, msg);
			break;
		case 0xC0:
			if (avail < 2u) {
				needMore = 1;
				break;
			}
			sndxStreamMidiRead(stream, msg, 2u);
			if (sndxSeqIsTraceEnabled()) {
				sndxLogPrintf(0, 0x20000, 0, NULL, 0,
					      "$%x,$%p,$%p:MIDI_PROGRAM_CHANGE $%02x,$%02x\n",
					      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
					      msg[0], msg[1]);
			}
			seq->m_channels[msg[0] & 0x0Fu].m_program = msg[1];
			break;
		case 0xD0:
			if (avail < 2u) {
				needMore = 1;
				break;
			}
			sndxStreamMidiRead(stream, msg, 2u);
			if (sndxSeqIsTraceEnabled()) {
				sndxLogPrintf(0, 0x20000, 0, NULL, 0,
					      "$%x,$%p,$%p:MIDI_CHANNEL_PRESSURE $%02x,$%02x\n",
					      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
					      msg[0], msg[1]);
			}
			break;
		case 0xE0:
			if (avail < 3u) {
				needMore = 1;
				break;
			}
			sndxStreamMidiRead(stream, msg, 3u);
			err = sndxSeqMidiPitchBend(seq, msg);
			break;
		default:
			sndxStreamAdvancePos(stream, 1u);
			break;
		}
		if (err < 0) {
			seq->m_isFinished = 1;
			return err;
		}
	}

	if (sndxStreamIsClosing(stream) != 0)
		seq->m_isFinished = 1;
	return 0;
}

static inline void sndxSeqReadMidiDelta(SndxSeqVoice *seq)
{
	float tickUs = seq->m_state.m_midi.m_tickDurationUs;
	unsigned int delta = sndxSeqReadVlq(seq);
	int deltaUs = (int)((float)delta * tickUs);
	seq->m_waitTicks += deltaUs;
	if (sndxSeqIsTraceEnabled()) {
		sndxLogPrintf(0, 0x20000, 0, NULL, 0,
			      "$%x,$%p,$%p:MIDI_DELTA %d,%d\n",
			      sndxPlayerNodeGetOwnerId(seq), seq->m_ownerNode, seq,
			      delta, deltaUs);
	}
}

/* 0x81094e8e */
int sndxSeqDriverProcess(SndxSeqVoice *seq, float dt)
{
	if (seq->m_isFinished == 0 && (seq->m_playFlags & 0x42u) == 0 &&
	    (seq->m_hasAutoStop != 0 || (seq->m_playFlags & 8u) == 0)) {
		int stepUs = (int)(((dt * (float)sndxVoiceGetParam(seq->m_paramBlock, 14u)) *
				    0.000244140625f) * 1000000.0f);
		seq->m_eventBase = (const unsigned char *)sndxResourceFindSubDataWithDefault(
			seq->m_resource, seq->m_eventDataOff, NULL);

		if (seq->m_formatType == 0) {
			int iter = 0;
			int aborted = 0;
			while (seq->m_waitTicks <= 0) {
				if (iter > 0x4000) {
					seq->m_isFinished = 1;
					sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 1292,
							"Infinity loop !!\n");
					aborted = 1;
					break;
				}
				if (sndxSeqProcessSfxCommand(seq) < 0 ||
				    seq->m_isFinished != 0 ||
				    seq->m_eventOffset >= seq->m_eventSize) {
					seq->m_isFinished = 1;
					aborted = 1;
					break;
				}
				iter += 1;
			}
			if (aborted == 0)
				seq->m_waitTicks -= stepUs;
		} else if (seq->m_formatType == 1) {
			int iter = 0;
			int aborted = 0;
			if (seq->m_eventOffset == 0)
				sndxSeqReadMidiDelta(seq);
			while (seq->m_waitTicks <= 0) {
				if (iter > 0x4000) {
					seq->m_isFinished = 1;
					sndxSeqLogError(-8, SNDX_PLAYER_SEQ_FILE, 1900,
							"Infinity loop !!\n");
					aborted = 1;
					break;
				}
				if (sndxSeqProcessMidiCommand(seq) < 0 ||
				    seq->m_isFinished != 0 ||
				    seq->m_eventOffset >= seq->m_eventSize) {
					seq->m_isFinished = 1;
					aborted = 1;
					break;
				}
				sndxSeqReadMidiDelta(seq);
				iter += 1;
			}
			if (aborted == 0)
				seq->m_waitTicks -= stepUs;
		} else if (seq->m_formatType == 2) {
			sndxSeqProcessRealtimeMidi(seq);
		}
		seq->m_eventBase = NULL;
	}

	if ((seq->m_isFinished != 0 || (seq->m_playFlags & 0x40u) != 0 ||
	     (seq->m_hasAutoStop == 0 && (seq->m_playFlags & 8u) != 0)) &&
	    seq->m_nodeLink->m_childCount == 0) {
		sndxPlayerNodeFree(seq);
	}
	return 0;
}
