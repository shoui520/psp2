#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>

#include "../inc/sndx_helpers.h"
#include "../inc/sndx_system.h"

#define SNDX_PLAYER_SEQ_FILE "c:/projects/sndx_systems/source/sndx/sndx_player_sequence.c"

extern unsigned int g_sndxApiFlags;
extern int g_sndxLogErrState;

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxParamGetU32(const char *params, const char *key,
			   unsigned int defaultValue, unsigned int *outValue);
extern int sndxLogOutput(int flags, int level, int err, const char *file,
			 int line, const char *fmt, va_list ap);
extern int sndxInstanceNotify(unsigned int ownerId, unsigned int event,
			      int paramA, int paramB, const void *payload);
extern int sndxFormatIntArray(void *out, unsigned int value, unsigned int count);
extern int sceSndxSetGlobalVariable(unsigned int index, int value);
extern void *sndxResourceGetSeqEntry(void *resource, unsigned int index);
extern void *sndxResourceResolveOffset(void *resource, const void *ptr);
extern int sndxPlayerDispatchControl(void *seq, int target, unsigned int paramType,
				     int value, float fadeTime, int arg);

typedef struct SndxSeqInstanceRef {
	unsigned int m_ownerId;
	unsigned char m_stateBytes[0x178];
	int m_sharedVars[4];
} SndxSeqInstanceRef;

typedef struct SndxSeqLoopFrame {
	unsigned int m_loopTarget;
	int m_loopCount;
	unsigned int m_isCallback;
	unsigned int m_iterCount;
} SndxSeqLoopFrame;

typedef struct SndxMidiChannel {
	unsigned char m_program;
	unsigned char m_bankMsb;
	unsigned char m_bankLsb;
	unsigned char m_reservedA;
	unsigned char m_volume;
	unsigned char m_expression;
	unsigned char m_pan;
	unsigned char m_reservedB;
	unsigned short m_pitchBend;
	unsigned short m_reservedC;
} SndxMidiChannel;

typedef struct SndxSeqVoice {
	SndxSeqInstanceRef *m_instance;
	unsigned char m_voiceHeader[0x4C];
	void *m_resource;
	unsigned int m_resourceHandle;
	unsigned int m_seqHandle;
	unsigned int m_seqParamA;
	unsigned int m_seqParamB;
	unsigned int m_flags;
	unsigned char m_voiceBody[0x18];
	unsigned char m_playFlags;
	unsigned char m_stateBytes[0x93];
	unsigned char m_formatType;
	unsigned char m_flagInit;
	unsigned char m_hasAutoStop;
	unsigned char m_seqStateTail;
	void *m_eventBase;
	unsigned int m_eventSize;
	unsigned int m_eventOffset;
	unsigned int m_tickAccum;
	unsigned int m_waitTicks;
	SndxSeqLoopFrame m_loopStack[4];
	int m_loopDepth;
	union {
		unsigned char m_raw[0x0C];
		struct {
			unsigned char m_runningStatus;
			unsigned char m_midiStatusTail;
			unsigned short m_timeDivision;
			float m_tickDurationUs;
			unsigned short m_activeMaskA;
			unsigned short m_activeMaskB;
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
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, ap);
	va_end(ap);
	return err;
}

/* 0x81091ca8 */
void sndxSeqLogTrace(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	if ((g_sndxApiFlags & 4u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 4, 0, NULL, 0, fmt, ap);
	va_end(ap);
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
		if (frame->m_isCallback != 0) {
			unsigned int buf[(frame->m_iterCount + 8u) & ~7u];
			int curCount;
			sndxFormatIntArray(buf, frame->m_iterCount + 1u, frame->m_isCallback);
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

	sndxParamGetU32((const char *)params, "maxSequences", 96u, &maxSequences);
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
	seq->m_state.m_midi.m_activeMaskB = 0;
	seq->m_state.m_midi.m_activeMaskA = 0;
	for (ch = 0; ch < 16u; ++ch) {
		unsigned short mask = (unsigned short)~(1u << ch);
		seq->m_state.m_midi.m_activeMaskB &= mask;
		seq->m_state.m_midi.m_activeMaskA &= mask;
		seq->m_channels[ch].m_program = 0;
		seq->m_channels[ch].m_bankMsb = 0;
		seq->m_channels[ch].m_bankLsb = 0;
		seq->m_channels[ch].m_reservedA = 0;
		seq->m_channels[ch].m_volume = 127;
		seq->m_channels[ch].m_expression = 127;
		seq->m_channels[ch].m_pan = 0;
		seq->m_channels[ch].m_pitchBend = 0;
	}
}

/* 0x81091d74 */
int sndxSeqDriverSetup(SndxSeqVoice *seq, const SndxSeqSetupParam *param)
{
	seq->m_flagInit = 0;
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
			seq->m_eventBase = NULL;
			seq->m_eventSize = 0;
			seq->m_eventOffset = 0;
			seq->m_tickAccum = 0;
		}
	} else if (param->m_seqType >= 0) {
		const SndxSeqHeader *hdr =
			(const SndxSeqHeader *)sndxResourceGetSeqEntry(seq->m_resource,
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
		seq->m_eventBase = sndxResourceResolveOffset(seq->m_resource, eventPtr);
		seq->m_eventSize = hdr->m_eventSize;
		seq->m_eventOffset = 0;
		seq->m_tickAccum = 0;
	}
	return 0;
}

/* 0x81091f50 */
int sndxSeqSetVariable(SndxSeqVoice *seq, int scope, unsigned int index, int value)
{
	if (scope == 0) {
		if (index >= 4u)
			return -7;
		seq->m_instance->m_sharedVars[index] = value;
		return 0;
	}
	if (scope == 1) {
		if (index >= 4u)
			return -7;
		seq->m_state.m_localVars[index] = value;
		return 0;
	}
	if (scope == 2) {
		int err = sceSndxSetGlobalVariable(index, value);
		if (err >= 0)
			return 0;
		return err;
	}
	return 0;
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
