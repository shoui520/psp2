#include "sndx_system.h"
#include "sndx_helpers.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

typedef struct SndxListNode {
	struct SndxListNode *m_next;
	struct SndxListNode *m_prev;
	struct SndxInstanceObject *m_owner;
} SndxListNode;

typedef struct SndxSpeakerSend {
	uint8_t m_bus;
	uint8_t m_channel;
	uint16_t m_angleQ12;
	int16_t m_panQ14;
	uint16_t m_levelQ14;
} SndxSpeakerSend;

typedef struct SndxInstanceObject {
	int m_handle;                /* 0x000 */
	int m_generation;            /* 0x004 */
	unsigned int m_index;        /* 0x008 */
	int m_lockWord;              /* 0x00C */
	SndxListNode m_node;         /* 0x010 (12B) */
	unsigned int m_poolMask;     /* 0x01C */
	int m_state;                 /* 0x020 */
	int m_errorState;            /* 0x024 */
	int m_resourceHandle;        /* 0x028 */
	void *m_resourcePtr;         /* 0x02C */
	int m_activeRef;             /* 0x030 */
	int m_startTick;             /* 0x034 */
	uint8_t m_playParam[0x78 - 0x38];
	unsigned int m_playFlags;    /* 0x078 */
	uint8_t m_paramMeta[0x80 - 0x7C];
	struct SndxVoiceListHolder *m_voiceHolder; /* 0x80 */
	uint32_t m_paramTail;        /* 0x84 */
	uint16_t m_statusFlags;      /* 0x088 */
	uint8_t m_sendFlags;         /* 0x08A */
	uint8_t m_requestKind;       /* 0x08B */
	uint8_t m_priorityGroup;     /* 0x08C */
	uint8_t m_priorityLevel;     /* 0x08D */
	uint8_t m_isPaused;          /* 0x08E */
	uint8_t m_isMuted;           /* 0x08F */
	uint8_t m_fadeMode;          /* 0x090 */
	uint8_t m_loopMode;          /* 0x091 */
	uint8_t m_isDuckable;        /* 0x092 */
	uint8_t m_metaFlag;          /* 0x093 */
	int m_requestIndex;          /* 0x094 */
	float m_userParam;           /* 0x098 */
	unsigned int m_paramLock;    /* 0x09C */
	uint8_t m_voiceParams[0x108 - 0xA0];
	uint8_t m_secondaryVoice[0x118 - 0x108];
	uint32_t m_voiceMutedFlag;   /* 0x118 */
	uint32_t m_voiceMetaTail;    /* 0x11C */
	uint8_t m_voiceCmdFlags;     /* 0x120 */
	uint8_t m_voiceCmdSnap;      /* 0x121 */
	uint8_t m_secondaryTail[0x170 - 0x122];
	unsigned int m_categoryMask; /* 0x170 */
	uint16_t m_baseVolumeQ14;    /* 0x174 */
	uint16_t m_fadeVolumeQ14;    /* 0x176 */
	float m_lastPanAngle;        /* 0x178 */
	float m_userVec[4];          /* 0x17C */
	float m_userScalar;          /* 0x18C */
	uint8_t m_releaseFlag;       /* 0x190 */
	uint8_t m_metaGain;          /* 0x191 */
	int16_t m_gainQ14;           /* 0x192 */
	int16_t m_fadeFromQ14;       /* 0x194 */
	int16_t m_fadeToQ14;         /* 0x196 */
	float m_fadeElapsed;         /* 0x198 */
	float m_fadeDuration;        /* 0x19C */
	float m_delaySec;            /* 0x1A0 */
	float m_delayTarget;         /* 0x1A4 */
	int m_slotIds[4];            /* 0x1A8 */
	float m_releaseTime;         /* 0x1B8 */
	uint8_t m_curveMeta[0x1D8 - 0x1BC];
	SndxSpeakerSend m_sends[16]; /* 0x1D8 */
	unsigned int m_sendCount;    /* 0x258 */
	uint8_t m_sendTail[0x25C - 0x258];
	uint32_t m_curSamplePos;     /* 0x25C */
	uint32_t m_nextSamplePos;    /* 0x260 */
	uint8_t m_sendEndMeta[0x274 - 0x264];
	uint8_t m_groupA;            /* 0x274 */
	uint8_t m_groupB;            /* 0x275 */
	uint8_t m_busA;              /* 0x276 */
	uint8_t m_busB;              /* 0x277 */
	void *m_streamHandle;        /* 0x278 */
	uint32_t m_tailTag;          /* 0x27C */
} SndxInstanceObject;

typedef struct SndxCategoryEntry {
	int16_t m_fadeFromQ14;
	int16_t m_fadeToQ14;
	int16_t m_volumeQ14;
	int16_t m_reserved;
	float m_fadeElapsed;
	float m_fadeDuration;
} SndxCategoryEntry;

typedef struct SndxInstanceState {
	unsigned int m_listLock;         /* 0x00 */
	SndxListNode m_activeList;       /* 0x04 (12B) */
	uint8_t m_activeMeta[0x14 - 0x10];
	SndxListNode *m_freeList;        /* 0x14 */
	uint8_t m_freeMeta[0x1C - 0x18];
	SndxInstanceObject *m_instances; /* 0x1C */
	unsigned int m_maxInstances;     /* 0x20 */
	unsigned int m_handleMin;        /* 0x24 */
	unsigned int m_handleMax;        /* 0x28 */
	unsigned int m_handleMask;       /* 0x2C */
	unsigned int m_genShift;         /* 0x30 */
	int16_t m_masterVolumeQ14;       /* 0x34 */
	int16_t m_categoryVolQ14[32];    /* 0x36 */
	unsigned int m_poolAvailMask;    /* 0x78 */
	uint8_t m_categoryState[0xFC - 0x7C];
	unsigned int m_categoryMaskWord; /* 0xFC */
	unsigned int m_categoryLock;     /* 0x100 */
	unsigned int m_categoryFadeMask; /* 0x104 */
	SndxCategoryEntry m_categories[32]; /* 0x108 (512B) */
	int m_duckOverride;              /* 0x308 */
} SndxInstanceState;

typedef struct SndxHandleRange {
	unsigned int m_genBits;
	unsigned int m_nextBase;
} SndxHandleRange;

typedef struct SndxInstancePlayParam {
	unsigned int m_size;
	int m_resourceHandle;
	int m_parentHandle;
	uint8_t m_groupId;
	uint8_t m_priority;
	uint16_t m_flags;
	unsigned int m_userData;
	unsigned int m_index;
} SndxInstancePlayParam;

SndxInstanceState *g_sndxInstanceCtx = NULL;

extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);
extern int wpSndxLog(int channel, const char *func, const char *fmt, int lr, int result,
		     void *argsPtr);
extern void sndxEngineFlushState(void);
extern void sndxMemZero(void *dst, unsigned int size);
extern void sndxMemMove(void *dst, const void *src, unsigned int size);
extern unsigned int sndxInstanceCollectFiltered(SndxInstanceObject **outList,
						unsigned int maxCount, const int *filter,
						unsigned int filterCount, int flag);
extern int sndxAudioGetDuckState(void);
extern void sndxVoiceSetParam(void *voiceParams, int paramId, int value);
extern void sndxVoiceInit(void *voiceParams);
extern void sndxVoiceCmd(void *voiceParams, int cmd);
extern int sndxInstanceStopImmediate(int handle);
extern int sndxResourceAcquire(int handle, void **outRes);
extern void sndxResourceLock(void *res);
extern void sndxResourceUnlock(void *res);
extern void sndxResourceRelease(void *res);
extern void *sndxResourceGetRequest(void *res, unsigned int index);
extern const char *sndxResourceFindSubDataWithDefault(const void *res, unsigned int offset,
						      const char *fallback);
extern int sndxWildcardMatch(const char *str, const char *pattern);
extern int sndxStreamAcquireHandle(int mode, int path, int arg, void **outStream);
extern void sndxStreamReleaseHandle(void *stream);
extern void sndxInstanceSetupFromRequest(SndxInstanceObject *inst, void *request);

typedef struct SndxVoiceParamDesc {
	uint8_t m_width;
	uint8_t m_offset;
	uint8_t m_group;
	uint8_t m_flagBit;
	int32_t m_defaultVal;
	int32_t m_minVal;
	int32_t m_maxVal;
} SndxVoiceParamDesc;

typedef struct SndxVoiceState {
	uint32_t m_pendingMask[2];  /* 0x00 */
	uint32_t m_dirtyMask[2];    /* 0x08 */
	uint32_t m_groupDirty;      /* 0x10 */
	uint32_t m_groupPending;    /* 0x14 */
	uint8_t m_cmdFlags;         /* 0x18 */
	uint8_t m_cmdSnapshot;      /* 0x19 */
	uint8_t m_payload[0x68 - 0x1A];
} SndxVoiceState;

static const SndxVoiceParamDesc s_sndxVoiceParamTable[45] = {
	{ 1, 0x1a, 1,  0, 0,      0,      16    },
	{ 3, 0x1c, 6,  0, 16384,  0,      16384 },
	{ 2, 0x1e, 3,  1, 0,      -72,    6144  },
	{ 3, 0x20, 6,  0, 16384,  0,      16384 },
	{ 3, 0x22, 6,  0, 16384,  0,      16384 },
	{ 3, 0x24, 6,  0, 16384,  0,      16384 },
	{ 2, 0x26, 3,  0, 0,      0,      16384 },
	{ 2, 0x28, 8,  0, 0,      -16,    4096  },
	{ 2, 0x2a, 7,  0, 16384,  -64,    16384 },
	{ 3, 0x2c, 4,  1, 4096,   0,      16384 },
	{ 2, 0x2e, 3,  1, 0,      -72,    6144  },
	{ 2, 0x30, 0,  2, 6,      0,      72    },
	{ 2, 0x32, 0,  2, 6,      0,      24    },
	{ 2, 0x34, 0,  2, 0,      -64,    16384 },
	{ 3, 0x36, 4,  3, 4096,   0,      16384 },
	{ 3, 0x38, 5,  4, 4096,   0,      16384 },
	{ 3, 0x3a, 5,  4, 4096,   0,      16384 },
	{ 1, 0x40, 1, 16, 0,      -1,     9     },
	{ 1, 0x41, 1, 17, 0,      -1,     9     },
	{ 1, 0x42, 1, 18, 0,      -1,     9     },
	{ 1, 0x43, 1, 19, 0,      -1,     9     },
	{ 1, 0x3c, 1, 16, 0,      -1,     5     },
	{ 1, 0x3d, 1, 17, 0,      -1,     5     },
	{ 1, 0x3e, 1, 18, 0,      -1,     5     },
	{ 1, 0x3f, 1, 19, 0,      -1,     5     },
	{ 3, 0x44, 2, 16, 0,      0,      24000 },
	{ 3, 0x46, 2, 17, 0,      0,      24000 },
	{ 3, 0x48, 2, 18, 0,      0,      24000 },
	{ 3, 0x4a, 2, 19, 0,      0,      24000 },
	{ 3, 0x4c, 2, 16, 0,      0,      16384 },
	{ 3, 0x4e, 2, 17, 0,      0,      16384 },
	{ 3, 0x50, 2, 18, 0,      0,      16384 },
	{ 3, 0x52, 2, 19, 0,      0,      16384 },
	{ 3, 0x54, 2, 16, 4096,   0,      16384 },
	{ 3, 0x56, 2, 17, 4096,   0,      16384 },
	{ 3, 0x58, 2, 18, 4096,   0,      16384 },
	{ 3, 0x5a, 2, 19, 4096,   0,      16384 },
	{ 0, 0x5c, 1, 24, 0,      -1,     127   },
	{ 0, 0x5d, 1, 25, -1,     -1,     127   },
	{ 0, 0x5e, 1, 26, -1,     -1,     127   },
	{ 0, 0x5f, 1, 27, -1,     -1,     127   },
	{ 3, 0x60, 6, 24, 16384,  0,      16384 },
	{ 3, 0x62, 6, 25, 16384,  0,      16384 },
	{ 3, 0x64, 6, 26, 16384,  0,      16384 },
	{ 3, 0x66, 6, 27, 16384,  0,      16384 },
};

void sndxVoiceInit(void *voiceParams)
{
	SndxVoiceState *v = (SndxVoiceState *)voiceParams;

	sndxMemZero(v->m_dirtyMask, sizeof(v->m_dirtyMask));
	v->m_groupPending = 0;
	v->m_cmdFlags = 0;
	sndxMemZero(v->m_pendingMask, sizeof(v->m_pendingMask));
	v->m_groupDirty = 0;
	v->m_cmdSnapshot = v->m_cmdFlags;
}

void sndxVoiceCmd(void *voiceParams, int cmd)
{
	SndxVoiceState *v = (SndxVoiceState *)voiceParams;
	uint8_t flags = v->m_cmdFlags;

	if (cmd == 1)
		flags = (uint8_t)((flags & 0xF9u) | 2u);
	else if (cmd == 2)
		flags = (uint8_t)((flags & 0xF9u) | 4u);
	else
		flags = (uint8_t)(flags | (1u << cmd));
	v->m_cmdFlags = flags;
}

void sndxVoiceSetParam(void *voiceParams, int paramId, int value)
{
	SndxVoiceState *v = (SndxVoiceState *)voiceParams;
	const SndxVoiceParamDesc *desc;
	unsigned int wordIdx;
	unsigned int bit;
	uint8_t *raw;
	unsigned int groupBit;

	if ((unsigned int)paramId >= 45u)
		return;
	desc = &s_sndxVoiceParamTable[paramId];
	raw = (uint8_t *)voiceParams;
	if (desc->m_width <= 1u)
		raw[desc->m_offset] = (uint8_t)value;
	else if (desc->m_width <= 3u)
		*(uint16_t *)(raw + desc->m_offset) = (uint16_t)value;

	wordIdx = (unsigned int)paramId >> 5;
	bit = 1u << ((unsigned int)paramId & 31u);
	v->m_pendingMask[wordIdx] |= bit;
	v->m_dirtyMask[wordIdx] |= bit;
	groupBit = 1u << desc->m_flagBit;
	v->m_groupDirty |= groupBit;
	v->m_groupPending |= groupBit;
}
extern int sndxInstanceStart(const SndxInstancePlayParam *param, int a, int b, int c,
			     unsigned int flags);
extern int sndxInstanceCommand(int handle, int cmd, const float *args, int argCount,
			       const char *cmdName);
extern int sndxInstanceCommandList(const unsigned int *target, int cmd, const void *arg,
				   int argCount, int flags);
extern int sndxResourceFindToneByName(int resourceHandle, const char *name, int *outHandle);

int sndxInstanceLogError(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

static void sndxInstanceReleaseLock(SndxInstanceObject *inst)
{
	unsigned int *lockPtr = (unsigned int *)&inst->m_lockWord;
	int cur;
	unsigned int got;

	do {
		cur = inst->m_lockWord;
		do {
			got = __ldrex(lockPtr);
		} while (got == (unsigned int)cur &&
			 __strex(((unsigned int)cur & 0x80000000u) |
				 (((unsigned int)cur & 0x7FFFFFFFu) - 1u),
				 lockPtr) != 0);
	} while (got != (unsigned int)cur);
}

int sndxInstanceAcquire(int handle, unsigned char requireActive, const char *funcName,
			void **outInstance)
{
	SndxInstanceState *ctx = g_sndxInstanceCtx;
	unsigned int masked;
	unsigned int index;
	SndxInstanceObject *inst;
	unsigned int *lockPtr;
	int cur;
	unsigned int got;

	*outInstance = NULL;
	masked = (unsigned int)handle & ctx->m_handleMask;
	if (ctx->m_handleMin > masked || masked > ctx->m_handleMax) {
		if (funcName != NULL)
			sndxInstanceLogError(
				-9, "c:/projects/sndx_systems/source/sndx/sndx_instance.c", 332,
				"sceSndxInstance%s() unknown handle (%d)\n", funcName, handle);
		return -9;
	}
	index = masked - ctx->m_handleMin;
	if ((int)index < 0) {
		if (funcName != NULL)
			sndxInstanceLogError(
				-9, "c:/projects/sndx_systems/source/sndx/sndx_instance.c", 332,
				"sceSndxInstance%s() unknown handle (%d)\n", funcName, handle);
		return -9;
	}
	inst = &ctx->m_instances[index];
	lockPtr = (unsigned int *)&inst->m_lockWord;
	do {
		cur = inst->m_lockWord;
		if (cur < 0)
			return -9;
		do {
			got = __ldrex(lockPtr);
		} while (got == (unsigned int)cur && __strex(cur + 1, lockPtr) != 0);
	} while (got != (unsigned int)cur);
	if (inst->m_handle != handle) {
		sndxInstanceReleaseLock(inst);
		return -9;
	}
	if ((inst->m_statusFlags & 1u) == 0 ||
	    (requireActive != 0 &&
	     ((inst->m_voiceParams[0x18] & 0x40u) != 0 || inst->m_releaseFlag != 0))) {
		sndxInstanceReleaseLock(inst);
		return -9;
	}
	*outInstance = inst;
	return 0;
}

int sndxSystemRebindAlias(int handle)
{
	unsigned int target[2];
	unsigned char buf[32];

	target[0] = 2;
	target[1] = (unsigned int)handle;
	return sndxInstanceCommandList(target, 8, buf, 0, 0);
}

int sndxSystemStopResource(int handle)
{
	unsigned int target[2];
	unsigned int arg[8];

	target[0] = 2;
	target[1] = (unsigned int)handle;
	arg[0] = 0;
	return sndxInstanceCommandList(target, 1, arg, 0, 0);
}

typedef struct SndxRequestTag {
	uint8_t m_type;
	uint8_t m_subType;
	int16_t m_step;
	union {
		uint32_t m_mask;
		struct {
			uint8_t m_mode;
			uint8_t m_group;
			uint8_t m_flags;
			uint8_t m_limit;
		} m_prio;
	} m_data;
} SndxRequestTag;

static inline int sndxComputeDuckedVolume(const SndxInstanceObject *inst)
{
	if (inst->m_isDuckable != 0) {
		int duckState = sndxAudioGetDuckState();
		if (duckState > 0 && duckState <= 1)
			return 0;
		if (duckState == 0 && g_sndxInstanceCtx->m_duckOverride == 0)
			return 0;
	}
	{
		SndxInstanceState *st = g_sndxInstanceCtx;
		unsigned int mask = inst->m_categoryMask;
		int idx = 0;
		int vol = (((int)inst->m_baseVolumeQ14 * (int)inst->m_fadeVolumeQ14) >> 14) *
				  (int)st->m_masterVolumeQ14 >>
			  14;
		while (mask != 0) {
			if ((mask & 1u) != 0) {
				vol = (vol * (int)st->m_categoryVolQ14[idx]) >> 14;
				vol = (vol * (int)st->m_categories[idx].m_volumeQ14) >> 14;
			}
			mask >>= 1;
			++idx;
		}
		return ((int)inst->m_gainQ14 * vol) >> 14;
	}
}

static inline float sndxClampFloat(float v, float lo, float hi)
{
	if (v < lo)
		return lo;
	if (v > hi)
		return hi;
	return v;
}

static inline float sndxWrapUnit(float v)
{
	float frac = v - (float)(int)v;
	return (v < 0.0f) ? (frac + 1.0f) : frac;
}

int sndxInstanceStart(const SndxInstancePlayParam *param, int kind, int streamPath, int streamArg,
		      unsigned int flags)
{
	void *res = NULL;
	void *stream = NULL;
	uint8_t *req = NULL;
	int resHandle = param->m_resourceHandle;
	int reqKind = kind;
	int reqIndex = -1;
	unsigned int catMask = 0;
	uint8_t prioGroup = 0;
	int err = 0;
	SndxInstanceObject *inst = NULL;

	if (resHandle >= 0) {
		err = sndxResourceAcquire(resHandle, &res);
		if (err >= 0) {
			sndxResourceLock(res);
			if (param->m_priority == 0x80u) {
				req = (uint8_t *)sndxResourceGetRequest(res, param->m_index);
				if (req == NULL) {
					err = sndxInstanceLogError(
						-11,
						"c:/projects/sndx_systems/source/sndx/sndx_instance.c",
						590, "Unknown request index (%d)\n", -1);
				} else {
					reqKind = req[4];
					reqIndex = (int)param->m_index;
				}
			}
		}
		if (err < 0) {
			if (res != NULL) {
				sndxResourceUnlock(res);
				sndxResourceRelease(res);
			}
			return err;
		}
	}

	if ((flags >> 26) != 0)
		catMask = 1u << ((flags >> 26) - 1u);

	if (req != NULL && ((*(uint32_t *)req) & 1u) != 0) {
		const SndxRequestTag *tag = (const SndxRequestTag *)(req + 16);
		while (tag != NULL) {
			if (tag->m_type == 8u) {
				catMask |= tag->m_data.m_mask;
			} else if (tag->m_type == 6u) {
				uint8_t grp = tag->m_data.m_prio.m_group;
				uint8_t limit = tag->m_data.m_prio.m_limit;
				prioGroup = grp;
				if (grp != 0 || limit != 0) {
					int filter[1];
					SndxInstanceObject *list[g_sndxInstanceCtx->m_maxInstances];
					unsigned int count;
					unsigned int matched = 0;
					unsigned int i;
					filter[0] = 1;
					count = sndxInstanceCollectFiltered(
						list, g_sndxInstanceCtx->m_maxInstances, filter,
						1u, 1);
					for (i = 0; i < count; i++) {
						SndxInstanceObject *it = list[i];
						if (grp == 0) {
							if (it->m_resourceHandle == resHandle &&
							    it->m_requestKind == (uint8_t)reqKind &&
							    it->m_requestIndex == reqIndex)
								++matched;
						} else if (grp > 0x7Fu) {
							if (it->m_priorityGroup == grp)
								++matched;
						} else {
							if (it->m_resourceHandle == resHandle &&
							    it->m_priorityGroup == grp)
								++matched;
						}
					}
					if (matched >= ((limit > 1u) ? (unsigned int)limit : 1u)) {
						err = -5;
						break;
					}
				}
			}
			{
				int16_t step = tag->m_step;
				tag = (step != 0)
					      ? (const SndxRequestTag *)((const uint8_t *)tag +
									 step + 2)
					      : NULL;
			}
		}
	}

	if (err >= 0 && streamPath != 0 && streamArg != 0)
		err = sndxStreamAcquireHandle(-1, streamPath, streamArg, &stream);

	if (err >= 0) {
		SndxInstanceState *ctx = g_sndxInstanceCtx;
		sndxSpinLockU32(&ctx->m_listLock);
		inst = ctx->m_freeList->m_owner;
		while (inst != NULL) {
			if (catMask != 0 && (catMask & ctx->m_poolAvailMask) != 0) {
				if ((catMask & inst->m_poolMask) != 0)
					break;
			} else if (inst->m_poolMask == 0) {
				break;
			}
			inst = inst->m_node.m_prev->m_owner;
		}
		if (inst != NULL) {
			SndxListNode *node = &inst->m_node;
			if (node->m_next != node) {
				node->m_next->m_prev = node->m_prev;
				node->m_prev->m_next = node->m_next;
				node->m_prev = node;
				node->m_next = node;
			}
		}
		sndxSpinUnlockU32(&ctx->m_listLock);
		if (inst == NULL)
			err = -4;
	}

	if (err < 0) {
		if (stream != NULL)
			sndxStreamReleaseHandle(stream);
		if (res != NULL) {
			sndxResourceUnlock(res);
			sndxResourceRelease(res);
		}
		return err;
	}

	inst->m_resourceHandle = resHandle;
	inst->m_state = 0;
	inst->m_errorState = 0;
	inst->m_resourcePtr = res;
	inst->m_activeRef = 0;
	inst->m_startTick = 0;
	sndxMemMove(inst->m_playParam, param, param->m_size);
	inst->m_playFlags = flags;
	inst->m_statusFlags = 1u;
	inst->m_sendFlags = 0;
	inst->m_requestKind = (uint8_t)reqKind;
	inst->m_priorityGroup = prioGroup;
	inst->m_priorityLevel = (uint8_t)((flags >> 20) & 0x3Fu);
	inst->m_requestIndex = reqIndex;
	inst->m_isPaused = 0;
	inst->m_isMuted = 0;
	inst->m_fadeMode = 0;
	inst->m_loopMode = 0;
	inst->m_isDuckable = (uint8_t)((flags & 4u) != 0);
	inst->m_userParam = 0.0f;
	inst->m_paramLock = 0;
	sndxVoiceInit(inst->m_voiceParams);
	sndxVoiceInit(inst->m_secondaryVoice);
	if ((flags & 2u) == 0)
		sndxVoiceCmd(inst->m_voiceParams, 0);
	inst->m_categoryMask = catMask;
	inst->m_baseVolumeQ14 = 0x4000u;
	inst->m_fadeVolumeQ14 = 0x4000u;
	inst->m_lastPanAngle = 0.0f;
	sndxMemZero(inst->m_userVec, sizeof(inst->m_userVec));
	inst->m_userScalar = 0.0f;
	inst->m_releaseFlag = 0;
	inst->m_gainQ14 = 0x4000;
	inst->m_fadeFromQ14 = 0x4000;
	inst->m_fadeToQ14 = 0x4000;
	inst->m_fadeElapsed = 0.0f;
	inst->m_fadeDuration = 0.0f;
	inst->m_delaySec = 0.0f;
	inst->m_delayTarget = 0.0f;
	inst->m_slotIds[0] = -1;
	inst->m_slotIds[1] = -1;
	inst->m_slotIds[2] = -1;
	inst->m_slotIds[3] = -1;
	inst->m_releaseTime = 0.0f;
	inst->m_sendCount = 0;
	inst->m_groupA = 0;
	inst->m_groupB = 0;
	inst->m_busA = 0xFFu;
	inst->m_busB = 0xFFu;
	inst->m_streamHandle = stream;
	if (req != NULL)
		sndxInstanceSetupFromRequest(inst, req);

	sndxSpinLockU32(&inst->m_paramLock);
	sndxVoiceSetParam(inst->m_voiceParams, 3, sndxComputeDuckedVolume(inst));
	sndxSpinUnlockU32(&inst->m_paramLock);

	{
		SndxInstanceState *ctx = g_sndxInstanceCtx;
		int handle;
		SndxListNode *node = &inst->m_node;

		inst->m_generation += 1;
		handle = (int)((inst->m_index + ctx->m_handleMin) |
			       (((unsigned int)inst->m_generation << ctx->m_genShift) >> 1));
		inst->m_handle = handle;
		inst->m_lockWord = 0;
		sndxSpinLockU32(&ctx->m_listLock);
		if (node->m_next != node) {
			node->m_next->m_prev = node->m_prev;
			node->m_prev->m_next = node->m_next;
			node->m_prev = node;
			node->m_next = node;
		}
		node->m_next = ctx->m_activeList.m_next;
		node->m_prev = &ctx->m_activeList;
		ctx->m_activeList.m_next->m_prev = node;
		ctx->m_activeList.m_next = node;
		sndxSpinUnlockU32(&ctx->m_listLock);
		if (res != NULL)
			sndxResourceUnlock(res);
		return handle;
	}
}

int sndxInstanceCommand(int handle, int cmd, const float *args, int argCount,
			const char *cmdName)
{
	void *rawInst = NULL;
	SndxInstanceObject *inst;
	int ret;

	(void)argCount;
	ret = sndxInstanceAcquire(handle, 0, cmdName, &rawInst);
	if (ret < 0)
		return ret;
	inst = (SndxInstanceObject *)rawInst;
	sndxSpinLockU32(&inst->m_paramLock);

	switch (cmd) {
	case 0:
		sndxVoiceCmd(inst->m_voiceParams, 0);
		break;
	case 1:
		if ((inst->m_voiceParams[0x18] & 0x40u) == 0) {
			if (args[0] > 0.0f) {
				if (inst->m_releaseFlag == 0) {
					inst->m_releaseFlag = 1;
					inst->m_fadeFromQ14 = inst->m_gainQ14;
					inst->m_fadeToQ14 = 0;
					inst->m_fadeElapsed = 0.0f;
					inst->m_fadeDuration = args[0];
				}
			} else {
				unsigned int prev;
				do {
					prev = __ldrex((unsigned int *)&inst->m_state);
				} while (prev == 0u &&
					 __strex(3u, (unsigned int *)&inst->m_state) != 0);
				if (prev != 0u) {
					do {
						prev = __ldrex((unsigned int *)&inst->m_state);
					} while (prev == 1u &&
						 __strex(3u, (unsigned int *)&inst->m_state) != 0);
				}
				if (prev == 0u || prev == 1u) {
					sndxSpinUnlockU32(&inst->m_paramLock);
					sndxInstanceReleaseLock(inst);
					return sndxInstanceStopImmediate(handle);
				}
				sndxVoiceCmd(inst->m_voiceParams, 6);
			}
		}
		break;
	case 2:
		if (*(const uint8_t *)args != 0)
			inst->m_statusFlags |= 0x400u;
		else
			inst->m_statusFlags &= (uint16_t)~0x400u;
		break;
	case 3:
		sndxVoiceCmd(inst->m_voiceParams, 3);
		inst->m_statusFlags |= 0x80u;
		break;
	case 5:
	case 6: {
		float duration = args[2];
		if (duration <= 0.0f) {
			int16_t volume =
				(int16_t)(int)(sndxClampFloat(args[1], 0.0f, 1.0f) * 16384.0f);
			inst->m_gainQ14 = volume;
			inst->m_fadeFromQ14 = volume;
			inst->m_fadeToQ14 = volume;
			inst->m_fadeElapsed = 0.0f;
			inst->m_fadeDuration = 0.0f;
		} else {
			inst->m_fadeFromQ14 =
				(cmd == 5)
					? inst->m_gainQ14
					: (int16_t)(int)(sndxClampFloat(args[0], 0.0f, 1.0f) *
							 16384.0f);
			inst->m_fadeToQ14 =
				(int16_t)(int)(sndxClampFloat(args[1], 0.0f, 1.0f) * 16384.0f);
			inst->m_fadeElapsed = 0.0f;
			inst->m_fadeDuration = duration;
		}
		break;
	}
	case 7:
		inst->m_playFlags &= ~1u;
		break;
	case 8: {
		unsigned int prev;
		do {
			prev = __ldrex((unsigned int *)&inst->m_state);
		} while (prev == 2u && __strex(4u, (unsigned int *)&inst->m_state) != 0);
		break;
	}
	case 9:
		sndxVoiceSetParam(inst->m_voiceParams, 0, *(const int *)args);
		break;
	case 10:
		inst->m_fadeVolumeQ14 =
			(uint16_t)(int)(sndxClampFloat(args[0], 0.0f, 1.0f) * 16384.0f);
		sndxVoiceSetParam(inst->m_voiceParams, 3, sndxComputeDuckedVolume(inst));
		break;
	case 11:
	case 12:
	case 13:
		sndxVoiceSetParam(inst->m_voiceParams, cmd - 7,
				  (int)(sndxClampFloat(args[0], 0.0f, 1.0f) * 16384.0f));
		break;
	case 14: {
		float target = sndxWrapUnit(args[0]) * 0.5f;
		float cur = sndxWrapUnit(inst->m_lastPanAngle);
		float opp = sndxWrapUnit(target + 0.5f);
		float dOpp = cur - opp;
		float dCur = cur - target;
		if (dOpp < 0.0f)
			dOpp = -dOpp;
		if (dOpp > 0.5f)
			dOpp = 1.0f - dOpp;
		if (dCur < 0.0f)
			dCur = -dCur;
		if (dCur > 0.5f)
			dCur = 1.0f - dCur;
		if (dOpp < dCur)
			target += 0.5f;
		sndxVoiceSetParam(inst->m_voiceParams, 7, (int)((target * 2.0f) * 4096.0f));
		sndxVoiceSetParam(inst->m_voiceParams, 8,
				  (int)(sndxClampFloat(args[1], -1.0f, 1.0f) * 16384.0f));
		inst->m_lastPanAngle = target;
		break;
	}
	case 15: {
		const struct {
			const uint32_t *m_entries;
			unsigned int m_count;
		} *req = (const void *)args;
		unsigned int i;
		for (i = 0; i < req->m_count; i++) {
			const float *item = (const float *)(req->m_entries + i * 5);
			const int *itemInt = (const int *)(req->m_entries + i * 5);
			inst->m_sends[i].m_bus = (uint8_t)itemInt[0];
			inst->m_sends[i].m_channel = (uint8_t)itemInt[1];
			inst->m_sends[i].m_angleQ12 = (uint16_t)(int)(sndxWrapUnit(item[2]) * 4096.0f);
			inst->m_sends[i].m_panQ14 =
				(int16_t)(int)(sndxClampFloat(item[3], -1.0f, 1.0f) * 16384.0f);
			inst->m_sends[i].m_levelQ14 =
				(uint16_t)(int)(sndxClampFloat(item[4], 0.0f, 1.0f) * 16384.0f);
		}
		inst->m_sendCount = req->m_count;
		if (req->m_count != 0)
			inst->m_sendFlags |= 1u;
		else
			inst->m_sendFlags &= (uint8_t)~1u;
		inst->m_voiceParams[0x10] |= 1u;
		break;
	}
	case 16: {
		const struct {
			unsigned int m_flag;
			unsigned int m_offset;
			unsigned int m_clearLen;
			unsigned int m_slot;
			float m_level;
		} *req = (const void *)args;
		uint8_t *base = (uint8_t *)inst + req->m_offset;
		if ((inst->m_sendFlags & req->m_flag) == 0) {
			unsigned int j;
			for (j = 0; j < req->m_clearLen; j++)
				base[j] = 0x80u;
			inst->m_sendFlags |= (uint8_t)req->m_flag;
		}
		base[req->m_slot] = (uint8_t)(int)(sndxClampFloat(req->m_level, 0.0f, 1.0f) * 128.0f);
		inst->m_voiceParams[0x10] |= 1u;
		break;
	}
	case 17:
		sndxVoiceSetParam(inst->m_voiceParams, 9,
				  (int)(sndxClampFloat(args[0], 0.0f, 4.0f) * 4096.0f));
		break;
	case 18:
	case 19:
	case 20:
		sndxVoiceSetParam(inst->m_voiceParams, cmd - 4,
				  (int)(sndxClampFloat(args[0], 0.0f, 4.0f) * 4096.0f));
		break;
	case 21: {
		const struct {
			int m_index;
			int m_p1;
			int m_p2;
			float m_freq;
			float m_gain;
			float m_q;
			int m_mask;
		} *req = (const void *)args;
		if ((req->m_mask & 1) != 0)
			sndxVoiceSetParam(inst->m_voiceParams, req->m_index + 17, req->m_p1);
		if ((req->m_mask & 2) != 0)
			sndxVoiceSetParam(inst->m_voiceParams, req->m_index + 21, req->m_p2);
		if ((req->m_mask & 4) != 0)
			sndxVoiceSetParam(inst->m_voiceParams, req->m_index + 25,
					  (int)sndxClampFloat(req->m_freq, 0.0f, 24000.0f));
		if ((req->m_mask & 8) != 0)
			sndxVoiceSetParam(inst->m_voiceParams, req->m_index + 29,
					  (int)(sndxClampFloat(req->m_gain, 0.0f, 1.0f) * 16384.0f));
		if ((req->m_mask & 16) != 0)
			sndxVoiceSetParam(inst->m_voiceParams, req->m_index + 33,
					  (int)(sndxClampFloat(req->m_q, 0.0f, 4.0f) * 4096.0f));
		break;
	}
	case 22: {
		const struct {
			int m_index;
			int m_mode;
			float m_level;
			int m_mask;
		} *req = (const void *)args;
		if ((req->m_mask & 1) != 0)
			sndxVoiceSetParam(inst->m_voiceParams, req->m_index + 37, req->m_mode);
		if ((req->m_mask & 2) != 0)
			sndxVoiceSetParam(inst->m_voiceParams, req->m_index + 41,
					  (int)(sndxClampFloat(req->m_level, 0.0f, 1.0f) * 16384.0f));
		break;
	}
	case 23:
		inst->m_userVec[*(const int *)args] = args[1];
		break;
	case 24:
		inst->m_userScalar = args[0];
		break;
	case 25: {
		const struct {
			int m_slot;
			int m_value;
		} *req = (const void *)args;
		inst->m_slotIds[req->m_slot] = req->m_value;
		break;
	}
	case 26:
		inst->m_userParam = args[0];
		break;
	case 27:
		inst->m_releaseTime = (args[0] > 0.0f) ? args[0] : 0.0f;
		break;
	case 28:
		inst->m_delaySec = args[0];
		inst->m_delayTarget = args[1];
		break;
	case 29:
		inst->m_groupA = (uint8_t)*(const int *)args;
		inst->m_groupB = (uint8_t)*((const int *)args + 1);
		break;
	case 30:
		inst->m_busA = (uint8_t)*(const int *)args;
		inst->m_busB = (uint8_t)*((const int *)args + 1);
		break;
	case 31:
		inst->m_categoryMask = *(const unsigned int *)args;
		sndxVoiceSetParam(inst->m_voiceParams, 3, sndxComputeDuckedVolume(inst));
		break;
	default:
		ret = sndxInstanceLogError(
			-7, "c:/projects/sndx_systems/source/sndx/sndx_instance.c", 1279,
			"Unknown parameter type (%d,%p)\n", cmd, args);
		break;
	}

	sndxSpinUnlockU32(&inst->m_paramLock);
	sndxInstanceReleaseLock(inst);
	return ret;
}

void sndxEngineFlushState(void)
{
	SndxInstanceState *ctx = g_sndxInstanceCtx;
	int filter[1];
	SndxInstanceObject *list[ctx->m_maxInstances];
	unsigned int count;
	unsigned int i;

	filter[0] = 1;
	count = sndxInstanceCollectFiltered(list, ctx->m_maxInstances, filter, 1u, 1);
	for (i = 0; i < count; i++) {
		SndxInstanceObject *inst = list[i];
		sndxSpinLockU32(&inst->m_paramLock);
		sndxVoiceSetParam(inst->m_voiceParams, 3, sndxComputeDuckedVolume(inst));
		sndxSpinUnlockU32(&inst->m_paramLock);
	}
}

typedef struct SndxInstanceFilter {
	int m_flags;
	int m_resourceHandle;
	const char *m_pattern;
	unsigned int m_categoryMask;
} SndxInstanceFilter;

unsigned int sndxInstanceCollectFiltered(SndxInstanceObject **outList, unsigned int maxCount,
					 const int *filterRaw, unsigned int filterCount,
					 int lockFlag)
{
	SndxInstanceState *ctx = g_sndxInstanceCtx;
	const SndxInstanceFilter *filter = (const SndxInstanceFilter *)filterRaw;
	unsigned int count = 0;
	SndxInstanceObject *it;

	(void)filterCount;
	if (lockFlag != 0)
		sndxSpinLockU32(&ctx->m_listLock);
	it = ctx->m_activeList.m_owner;
	while (it != NULL) {
		int skip = 0;
		if ((it->m_voiceParams[0x18] & 0x40u) != 0)
			skip = 1;
		if (skip == 0 && filter != NULL && (filter->m_flags & 1) == 0) {
			if ((filter->m_flags & 4) != 0) {
				const char *name;
				int matched;
				sndxResourceLock(it->m_resourcePtr);
				name = sndxResourceFindSubDataWithDefault(
					it->m_resourcePtr, (unsigned int)it->m_activeRef, "");
				matched = sndxWildcardMatch(name, filter->m_pattern);
				sndxResourceUnlock(it->m_resourcePtr);
				if (matched == 0)
					skip = 1;
			}
			if (skip == 0 && (filter->m_flags & 2) != 0 &&
			    it->m_resourceHandle != filter->m_resourceHandle)
				skip = 1;
			if (skip == 0 && (filter->m_flags & 8) != 0 &&
			    (it->m_categoryMask & filter->m_categoryMask) == 0)
				skip = 1;
			if (skip == 0 && filter->m_flags < 0 && (it->m_playFlags & 0x8000u) == 0)
				skip = 1;
		}
		if (skip == 0) {
			if (count < maxCount)
				outList[count] = it;
			count++;
		}
		it = it->m_node.m_prev->m_owner;
	}
	if (lockFlag != 0)
		sndxSpinUnlockU32(&ctx->m_listLock);
	return count;
}

int sndxInstanceStopImmediate(int handle)
{
	void *rawInst = NULL;
	SndxInstanceObject *inst;
	int ret;
	int claimed = 0;
	unsigned int *lockPtr;
	int cur;
	unsigned int got;

	ret = sndxInstanceAcquire(handle, 0, NULL, &rawInst);
	if (ret < 0)
		return ret;
	inst = (SndxInstanceObject *)rawInst;
	lockPtr = (unsigned int *)&inst->m_lockWord;
	do {
		cur = inst->m_lockWord;
		if (cur < 0) {
			claimed = 0;
			break;
		}
		do {
			got = __ldrex(lockPtr);
		} while (got == (unsigned int)cur &&
			 __strex((unsigned int)cur | 0x80000000u, lockPtr) != 0);
		claimed = 1;
	} while (got != (unsigned int)cur);
	sndxInstanceReleaseLock(inst);
	if (claimed == 0)
		return -7;

	while (((unsigned int)inst->m_lockWord & 0x7FFFFFFFu) != 0)
		sceKernelDelayThread(1000);
	if (inst->m_resourcePtr != NULL)
		sndxResourceRelease(inst->m_resourcePtr);
	if (inst->m_streamHandle != NULL)
		sndxStreamReleaseHandle(inst->m_streamHandle);
	inst->m_statusFlags = 0;

	{
		SndxInstanceState *ctx = g_sndxInstanceCtx;
		SndxListNode *node = &inst->m_node;
		sndxSpinLockU32(&ctx->m_listLock);
		if (node->m_next != node) {
			node->m_next->m_prev = node->m_prev;
			node->m_prev->m_next = node->m_next;
		}
		node->m_next = ctx->m_freeList->m_next;
		node->m_prev = ctx->m_freeList;
		ctx->m_freeList->m_next->m_prev = node;
		ctx->m_freeList->m_next = node;
		sndxSpinUnlockU32(&ctx->m_listLock);
	}
	return 0;
}

typedef struct SndxVoiceListHolder {
	uint32_t m_holderMeta[2];
	void *m_head;
} SndxVoiceListHolder;

typedef struct SndxRequestParamChunk {
	uint8_t m_type;
	uint8_t m_count;
	int16_t m_nextDelta;
} SndxRequestParamChunk;

typedef struct SndxRequestHeader {
	uint32_t m_flags;          /* 0x00 */
	uint8_t m_kind;            /* 0x04 */
	uint8_t m_reservedKind;    /* 0x05 */
	uint16_t m_baseVolumeQ14;  /* 0x06 */
	uint32_t m_headerMeta;     /* 0x08 */
	uint32_t m_subOffset;      /* 0x0C */
} SndxRequestHeader;

typedef struct SndxRequestFilterBand {
	uint8_t m_bus;
	uint8_t m_channel;
	uint16_t m_freq;
	uint16_t m_level;
	uint16_t m_width;
} SndxRequestFilterBand;

typedef struct SndxRequestSendEntry {
	uint8_t m_slot;
	uint8_t m_mode;
	uint16_t m_level;
} SndxRequestSendEntry;

typedef struct SndxRequestSubDataChunk {
	SndxRequestParamChunk m_chunk;
	uint32_t m_subOffset;
} SndxRequestSubDataChunk;

extern void *sndxPlayerNodeNextSibling(void *voice);
extern void sndxPlayerNodeCallback(void *voice, int reason);
extern void sndxPlayerUpdateTree(void *voice, float dt);
extern void sndxPlayerRenderTree(void *voice, int muted);
extern void sndxPlayerNodeFree(void *voice);
extern void sndxPlayerClearDirtySubtree(void *voiceList);
extern int sndxPlayerCreateNode(void *parent, SndxInstanceObject *inst, const void *playParam,
				void **outNode);
extern void *sndxResourceFindSubData(void *res, const void *relPtr);
extern int sndxResourceReleasePtr(void *res);
extern int sndxAudioGetDuckState(void);

void sndxInstanceSetupFromRequest(SndxInstanceObject *inst, void *request)
{
	const SndxRequestHeader *req = (const SndxRequestHeader *)request;
	const uint8_t *reqBytes = (const uint8_t *)request;
	uint32_t flags = req->m_flags;
	uint32_t subOff = req->m_subOffset;
	const void *subPtr = (subOff != 0) ? (const void *)(reqBytes + subOff + 12) : NULL;

	inst->m_activeRef = (int)(uintptr_t)sndxResourceFindSubData(inst->m_resourcePtr, subPtr);
	if ((flags & 2u) != 0)
		inst->m_loopMode = 1;
	if ((flags & 4u) != 0)
		inst->m_isDuckable = 1;
	inst->m_requestKind = req->m_kind;
	inst->m_baseVolumeQ14 = req->m_baseVolumeQ14;

	if ((flags & 1u) != 0) {
		const SndxRequestParamChunk *chunk =
			(const SndxRequestParamChunk *)(req + 1);
		sndxSpinLockU32(&inst->m_paramLock);
		while (chunk != NULL) {
			const uint8_t *cb = (const uint8_t *)chunk;
			switch (chunk->m_type) {
			case 2: {
				const SndxRequestFilterBand *entries =
					(const SndxRequestFilterBand *)(chunk + 1);
				unsigned int i;
				for (i = 0; i < chunk->m_count; i++) {
					sndxVoiceSetParam(inst->m_voiceParams, (int)(i + 17),
							  entries[i].m_bus);
					sndxVoiceSetParam(inst->m_voiceParams, (int)(i + 21),
							  entries[i].m_channel);
					sndxVoiceSetParam(inst->m_voiceParams, (int)(i + 25),
							  entries[i].m_freq);
					sndxVoiceSetParam(inst->m_voiceParams, (int)(i + 29),
							  entries[i].m_level);
					sndxVoiceSetParam(inst->m_voiceParams, (int)(i + 33),
							  entries[i].m_width);
				}
				break;
			}
			case 3: {
				const SndxRequestSendEntry *entries =
					(const SndxRequestSendEntry *)(chunk + 1);
				unsigned int i;
				for (i = 0; i < chunk->m_count; i++) {
					sndxVoiceSetParam(inst->m_voiceParams,
							  entries[i].m_slot + 37,
							  entries[i].m_mode);
					sndxVoiceSetParam(inst->m_voiceParams,
							  entries[i].m_slot + 41,
							  entries[i].m_level);
				}
				break;
			}
			case 7: {
				const uint8_t *val = (const uint8_t *)(chunk + 1);
				sndxVoiceSetParam(inst->m_voiceParams, 0, val[0]);
				break;
			}
			case 9: {
				const SndxRequestSubDataChunk *subChunk =
					(const SndxRequestSubDataChunk *)chunk;
				const void *subData = (subChunk->m_subOffset != 0) ?
					(const void *)(cb + subChunk->m_subOffset + 4) : NULL;
				inst->m_startTick = (int)(uintptr_t)sndxResourceFindSubData(
					inst->m_resourcePtr, subData);
				break;
			}
			default:
				break;
			}
			chunk = (chunk->m_nextDelta != 0) ?
				(const SndxRequestParamChunk *)(cb + chunk->m_nextDelta + 2) : NULL;
		}
		sndxSpinUnlockU32(&inst->m_paramLock);
	}
}

static inline int sndxComputeVoiceUpdateVolume(SndxInstanceObject *inst)
{
	SndxInstanceState *ctx = g_sndxInstanceCtx;
	unsigned int mask = inst->m_categoryMask;
	int vol;
	int catIdx = 0;

	if (inst->m_isDuckable != 0) {
		int duck = sndxAudioGetDuckState();
		if (duck == 1 || (duck == 0 && ctx->m_duckOverride == 0))
			return 0;
	}
	vol = (((inst->m_fadeVolumeQ14 * inst->m_baseVolumeQ14) >> 14) * ctx->m_masterVolumeQ14) >> 14;
	while (mask != 0) {
		if ((mask & 1u) != 0)
			vol = (((vol * ctx->m_categoryVolQ14[catIdx]) >> 14) *
			       ctx->m_categories[catIdx].m_volumeQ14) >> 14;
		mask >>= 1;
		catIdx++;
	}
	return (inst->m_gainQ14 * vol) >> 14;
}

int sndxSubUpdateA(float dt)
{
	SndxInstanceState *ctx = g_sndxInstanceCtx;
	SndxInstanceObject *list[ctx->m_maxInstances];
	unsigned int count = sndxInstanceCollectFiltered(list, ctx->m_maxInstances, NULL, 0, 1);
	unsigned int i;

	for (i = 0; i < count; i++) {
		SndxInstanceObject *inst = list[i];
		SndxVoiceListHolder *holder = inst->m_voiceHolder;

		if (inst->m_state == 4) {
			void *v = holder->m_head;
			while (v != NULL) {
				sndxPlayerNodeCallback(v, 6);
				v = sndxPlayerNodeNextSibling(v);
			}
			if (inst->m_resourcePtr != NULL) {
				sndxResourceRelease(inst->m_resourcePtr);
				inst->m_resourcePtr = NULL;
				if (sndxResourceAcquire(inst->m_resourceHandle,
							&inst->m_resourcePtr) >= 0 &&
				    inst->m_requestIndex >= 0) {
					void *req;
					sndxResourceLock(inst->m_resourcePtr);
					req = sndxResourceGetRequest(inst->m_resourcePtr,
								     inst->m_requestIndex);
					if (req != NULL)
						sndxInstanceSetupFromRequest(inst, req);
					sndxResourceUnlock(inst->m_resourcePtr);
					sndxSpinLockU32(&inst->m_paramLock);
					sndxVoiceSetParam(inst->m_voiceParams, 3,
							  sndxComputeVoiceUpdateVolume(inst));
					sndxSpinUnlockU32(&inst->m_paramLock);
				}
			}
			inst->m_state = 1;
		}

		if (inst->m_state == 1) {
			unsigned int prev;
			do {
				prev = __ldrex((unsigned int *)&inst->m_state);
			} while (prev == 1u &&
				 __strex(2u, (unsigned int *)&inst->m_state) != 0);
			if (prev != 1u)
				continue;
			sndxSpinLockU32(&inst->m_paramLock);
			inst->m_statusFlags |= 2u;
			sndxSpinUnlockU32(&inst->m_paramLock);
			{
				int err = sndxPlayerCreateNode(NULL, inst, inst->m_playParam, NULL);
				if (err < 0) {
					inst->m_errorState = err;
					continue;
				}
			}
			sndxSpinLockU32(&inst->m_paramLock);
			inst->m_statusFlags |= 4u;
			sndxSpinUnlockU32(&inst->m_paramLock);
		}

		if (inst->m_state == 2) {
			if ((ctx->m_categoryMaskWord & inst->m_categoryMask) != 0 ||
			    (inst->m_statusFlags & 0x400u) != 0) {
				if ((inst->m_statusFlags & 0x20u) == 0) {
					sndxSpinLockU32(&inst->m_paramLock);
					sndxVoiceCmd(inst->m_voiceParams, 1);
					inst->m_statusFlags |= 0x20u;
					sndxSpinUnlockU32(&inst->m_paramLock);
				}
			} else if ((inst->m_statusFlags & 0x20u) != 0) {
				sndxSpinLockU32(&inst->m_paramLock);
				sndxVoiceCmd(inst->m_voiceParams, 2);
				inst->m_statusFlags &= ~0x20u;
				sndxSpinUnlockU32(&inst->m_paramLock);
			}

			{
				void *v = holder->m_head;
				while (v != NULL) {
					void *next = sndxPlayerNodeNextSibling(v);
					unsigned int pending =
						inst->m_voiceCmdFlags &
						(inst->m_voiceCmdSnap ^
						 inst->m_voiceCmdFlags);
					int bit = 0;
					while (pending != 0 && bit < 8) {
						if ((pending & 1u) != 0)
							sndxPlayerNodeCallback(v, bit);
						pending >>= 1;
						bit++;
					}
					sndxPlayerUpdateTree(v, dt);
					v = next;
				}
			}
		}
	}
	return 0;
}

int sndxSubUpdateC(void)
{
	SndxInstanceState *ctx = g_sndxInstanceCtx;
	SndxInstanceObject *list[ctx->m_maxInstances];
	unsigned int count = sndxInstanceCollectFiltered(list, ctx->m_maxInstances, NULL, 0, 1);
	unsigned int i;

	for (i = 0; i < count; i++) {
		SndxInstanceObject *inst = list[i];
		SndxVoiceListHolder *holder = inst->m_voiceHolder;

		if (inst->m_state == 2) {
			void *v = holder->m_head;
			uint8_t anyMuted = 0;
			uint32_t maxPos = 0;
			int muted = (inst->m_voiceMutedFlag != 0) ? 1 : 0;

			inst->m_fadeMode = 0;
			inst->m_nextSamplePos = 0;
			while (v != NULL) {
				void *next = sndxPlayerNodeNextSibling(v);
				sndxPlayerRenderTree(v, muted);
				v = next;
			}
			inst->m_isMuted = anyMuted;
			inst->m_curSamplePos = maxPos;
		}
	}
	return 0;
}

int sndxSubUpdateE(void)
{
	SndxInstanceState *ctx = g_sndxInstanceCtx;
	SndxInstanceObject *list[ctx->m_maxInstances];
	unsigned int count = sndxInstanceCollectFiltered(list, ctx->m_maxInstances, NULL, 0, 1);
	unsigned int i;

	for (i = 0; i < count; i++) {
		SndxInstanceObject *inst = list[i];
		SndxVoiceListHolder *holder = inst->m_voiceHolder;

		if (inst->m_state != 2)
			continue;

		if ((inst->m_statusFlags & 0x100u) == 0 && holder->m_head == NULL) {
			sndxSpinLockU32(&inst->m_paramLock);
			inst->m_statusFlags = (uint16_t)((inst->m_statusFlags & 0xFEFB) | 0x100u);
			sndxSpinUnlockU32(&inst->m_paramLock);
		}
		if ((inst->m_statusFlags & 0x200u) == 0 && inst->m_errorState < 0) {
			sndxSpinLockU32(&inst->m_paramLock);
			inst->m_statusFlags |= 0x200u;
			sndxSpinUnlockU32(&inst->m_paramLock);
		}
		if (((inst->m_voiceCmdFlags & 0x40u) == 0 &&
		     (inst->m_playFlags & 1u) != 0) ||
		    holder->m_head != NULL ||
		    ((unsigned int)inst->m_lockWord & 0x7FFFFFFFu) != 0) {
			void *v = holder->m_head;
			while (v != NULL) {
				sndxPlayerNodeFree(v);
				v = sndxPlayerNodeNextSibling(v);
			}
			sndxPlayerClearDirtySubtree(inst->m_secondaryVoice);
		} else {
			sndxInstanceStopImmediate(inst->m_handle);
		}
	}
	return 0;
}

int sndxInstanceCommandList(const unsigned int *target, int cmd, const void *arg,
			    int argCount, int flags)
{
	SndxInstanceState *ctx = g_sndxInstanceCtx;
	SndxInstanceObject *list[ctx->m_maxInstances];
	unsigned int count;
	unsigned int i;

	count = sndxInstanceCollectFiltered(list, ctx->m_maxInstances, (const int *)target,
					    (unsigned int)argCount, 1);
	for (i = 0; i < count; i++)
		sndxInstanceCommand(list[i]->m_handle, cmd, (const float *)arg, argCount,
				    (const char *)(uintptr_t)flags);
	return 0;
}

int sndxInstanceSubsystemInit(SndxArena *arena, void *params, SndxHandleRange *range)
{
	unsigned int numInstances;
	unsigned int clamped;
	SndxInstanceState *ctx;
	SndxInstanceObject *pool;

	sndxParamGetInt(params, "numInstances", 96, (int *)&numInstances);
	if (numInstances == 0u)
		clamped = 1u;
	else if (numInstances > 1024u)
		clamped = 1024u;
	else
		clamped = numInstances;
	numInstances = clamped;

	ctx = (SndxInstanceState *)sndxArenaAlloc(arena, sizeof(*ctx), 1);
	if (ctx != NULL) {
		unsigned int i;
		ctx->m_duckOverride = 1;
		g_sndxInstanceCtx = ctx;
		ctx->m_masterVolumeQ14 = 0x4000;
		for (i = 0; i < 32u; i++) {
			ctx->m_categoryVolQ14[i] = 0x4000;
			ctx->m_categoryState[i * 2] = 0;
			ctx->m_categoryState[i * 2 + 1] = 0;
			*(uint16_t *)&ctx->m_categoryState[0x40 + i * 2] =
				(uint16_t)(numInstances - 1u);
		}
		ctx->m_categoryMaskWord = 0;
		ctx->m_categoryLock = 0;
		ctx->m_categoryFadeMask = 0;
		for (i = 0; i < 32u; i++) {
			ctx->m_categories[i].m_fadeFromQ14 = 0x4000;
			ctx->m_categories[i].m_fadeToQ14 = 0x4000;
			ctx->m_categories[i].m_volumeQ14 = 0x4000;
			ctx->m_categories[i].m_reserved = 0;
			ctx->m_categories[i].m_fadeElapsed = 0.0f;
			ctx->m_categories[i].m_fadeDuration = 0.0f;
		}
	}

	pool = (SndxInstanceObject *)sndxArenaAlloc(arena, numInstances * sizeof(*pool), 1);
	if (pool != NULL) {
		SndxListNode *activeHead;
		SndxListNode *freeHead;
		unsigned int i;

		ctx = g_sndxInstanceCtx;
		ctx->m_listLock = 0;
		activeHead = &ctx->m_activeList;
		activeHead->m_next = activeHead;
		activeHead->m_prev = activeHead;
		activeHead->m_owner = NULL;
		freeHead = (SndxListNode *)&ctx->m_activeMeta[0];
		freeHead->m_next = freeHead;
		freeHead->m_prev = freeHead;
		freeHead->m_owner = NULL;
		ctx->m_handleMin = range->m_nextBase;
		ctx->m_handleMax = range->m_nextBase + numInstances;
		ctx->m_handleMask = (1u << range->m_genBits) - 1u;
		ctx->m_genShift = range->m_genBits + 1u;

		for (i = 0; i < numInstances; i++) {
			SndxInstanceObject *inst = &pool[i];
			SndxListNode *node = &inst->m_node;
			SndxListNode *voiceList = (SndxListNode *)&inst->m_paramMeta[0];

			inst->m_index = i;
			inst->m_paramTail = 0;
			inst->m_handle = -1;
			inst->m_generation = 0;
			inst->m_lockWord = (int)0x80000000u;
			inst->m_node.m_owner = inst;
			inst->m_paramLock = 0;
			voiceList->m_next = voiceList;
			voiceList->m_prev = voiceList;

			node->m_next = freeHead->m_next;
			node->m_prev = freeHead;
			freeHead->m_next->m_prev = node;
			freeHead->m_next = node;
		}
		ctx->m_instances = pool;
		ctx->m_maxInstances = numInstances;
	}
	range->m_nextBase += numInstances;
	return 0;
}

int sndxInstanceSubsystemTerm(void)
{
	if (g_sndxInstanceCtx != NULL) {
		sndxMemZero(g_sndxInstanceCtx, sizeof(*g_sndxInstanceCtx));
		g_sndxInstanceCtx = NULL;
	}
	return 0;
}

int sndxInstanceGetOwnerId(const int *ownerKey)
{
	if (ownerKey == NULL)
		return -7;
	return *ownerKey;
}

static int sndxEnterApi(void)
{
	int value;
	unsigned int cur;

	do {
		value = g_sndxApiCounter;
		if (value < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)value &&
			 __strex(value + 1, (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)value);
	return 0;
}

static int sndxLeaveApi(void)
{
	int value;
	unsigned int cur;

	do {
		value = g_sndxApiCounter;
		if (value < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)value &&
			 __strex(value - 1, (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)value);
	return 0;
}

int sceSndxInstanceSetMasterVolume(float volume)
{
	float args[1];
	int ret;

	args[0] = volume;
	ret = sndxEnterApi();
	if (ret == 0) {
		float clamped = args[0];
		if (clamped < 0.0f)
			clamped = 0.0f;
		else if (clamped > 1.0f)
			clamped = 1.0f;
		args[0] = clamped;
		g_sndxInstanceCtx->m_masterVolumeQ14 = (int16_t)(int)(clamped * 16384.0f);
		sndxEngineFlushState();
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetMasterVolume", "F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sceSndxInstancePlay(int resourceHandle, unsigned int index, unsigned int flags)
{
	struct {
		int resourceHandle;
		unsigned int index;
		unsigned int flags;
	} args;
	int ret;

	args.resourceHandle = resourceHandle;
	args.index = index;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		SndxInstancePlayParam param;
		param.m_size = 24;
		param.m_resourceHandle = args.resourceHandle;
		param.m_parentHandle = -1;
		param.m_groupId = 0xFFu;
		param.m_priority = 0x80u;
		param.m_flags = (uint16_t)flags;
		param.m_userData = 0;
		param.m_index = index;
		ret = sndxInstanceStart(&param, 0, 0, 0, flags);
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstancePlay", "H U X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxInstancePlayByName(int resourceHandle, const char *name, unsigned int flags)
{
	struct {
		int resourceHandle;
		const char *name;
		unsigned int flags;
	} args;
	int ret;

	args.resourceHandle = resourceHandle;
	args.name = name;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		int resolvedHandle = 0;
		int findRet = sndxResourceFindToneByName(args.resourceHandle, name, &resolvedHandle);
		if (findRet >= 0) {
			SndxInstancePlayParam param;
			param.m_size = 24;
			param.m_resourceHandle = resolvedHandle;
			param.m_parentHandle = -1;
			param.m_groupId = 0xFFu;
			param.m_priority = 0x80u;
			param.m_flags = (uint16_t)flags;
			param.m_userData = 0;
			param.m_index = (unsigned int)findRet;
			ret = sndxInstanceStart(&param, 0, 0, 0, flags);
		} else {
			ret = sndxInstanceLogError(
				findRet, "c:/projects/sndx_systems/source/sndx/sndx_instance.c",
				2246, "Unknown sound name (%s)\n", name);
		}
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstancePlayByName", "H T X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxInstanceDoFade(int handle, float targetVolume, float duration)
{
	struct {
		int handle;
		float targetVolume;
		float duration;
	} args;
	int ret;

	args.handle = handle;
	args.targetVolume = targetVolume;
	args.duration = duration;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[3];
		cmdArgs[0] = 0.0f;
		cmdArgs[1] = targetVolume;
		cmdArgs[2] = duration;
		ret = sndxInstanceCommand(args.handle, 5, cmdArgs, 1, "Fade");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceDoFade", "H F F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxInstanceSetVolume(int handle, float volume)
{
	struct {
		int handle;
		float volume;
	} args;
	int ret;

	args.handle = handle;
	args.volume = volume;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[1];
		cmdArgs[0] = volume;
		ret = sndxInstanceCommand(args.handle, 10, cmdArgs, 1, "SetVolume");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetVolume", "H F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxInstanceSetPan(int handle, float pan, float fadeTime)
{
	struct {
		int handle;
		float pan;
		float fadeTime;
	} args;
	int ret;

	args.handle = handle;
	args.pan = pan;
	args.fadeTime = fadeTime;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[2];
		cmdArgs[0] = fadeTime;
		cmdArgs[1] = pan;
		ret = sndxInstanceCommand(args.handle, 14, cmdArgs, 1, "SetPan");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetPan", "H F F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int wpSndxStopSound(int handle, float fadeTime)
{
	struct {
		int handle;
		float fadeTime;
	} args;
	int ret;

	args.handle = handle;
	args.fadeTime = fadeTime;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[1];
		cmdArgs[0] = fadeTime;
		ret = sndxInstanceCommand(args.handle, 1, cmdArgs, 0, "Stop");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceStop", "H F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int wpSndxGetStatus(int handle)
{
	void *rawInst = NULL;
	int ret;

	ret = sndxEnterApi();
	if (ret != 0)
		return ret;

	if (sndxInstanceAcquire(handle, 1, NULL, &rawInst) >= 0) {
		SndxInstanceObject *inst = (SndxInstanceObject *)rawInst;
		int lockWord;
		unsigned int cur;

		ret = (int)inst->m_statusFlags;
		if (inst->m_fadeElapsed < inst->m_fadeDuration)
			ret |= 0x40;
		if (inst->m_isPaused != 0)
			ret |= 0x08;
		if (inst->m_isMuted != 0)
			ret |= 0x10;
		if (inst->m_errorState < 0)
			ret |= 0x200;

		do {
			lockWord = inst->m_lockWord;
			do {
				cur = __ldrex((unsigned int *)&inst->m_lockWord);
			} while (cur == (unsigned int)lockWord &&
				 __strex(((unsigned int)lockWord & 0x80000000u) |
						 (((unsigned int)lockWord & 0x7FFFFFFFu) - 1u),
					 (unsigned int *)&inst->m_lockWord) != 0);
		} while (cur != (unsigned int)lockWord);
	} else {
		ret = 0;
	}

	if (sndxLeaveApi() != 0)
		return -3;
	return ret;
}

extern int sndxAudioOutIsBgmAdopted(void);
extern int sceKernelDelayThread(unsigned int usec);

void sndxVoiceClearDirty(void *voiceParams)
{
	SndxVoiceState *v = (SndxVoiceState *)voiceParams;

	sndxMemZero(v->m_dirtyMask, sizeof(v->m_dirtyMask));
	v->m_cmdSnapshot = v->m_cmdFlags;
	v->m_groupDirty = 0;
}

void sndxVoiceCommitDirty(void *dstParams, const void *srcParams)
{
	SndxVoiceState *dst = (SndxVoiceState *)dstParams;
	const SndxVoiceState *src = (const SndxVoiceState *)srcParams;
	uint8_t *dstRaw = (uint8_t *)dstParams;
	const uint8_t *srcRaw = (const uint8_t *)srcParams;
	unsigned int wordIdx;

	dst->m_cmdFlags = src->m_cmdFlags;
	dst->m_cmdSnapshot = src->m_cmdSnapshot;
	for (wordIdx = 0; wordIdx < 2u; wordIdx++) {
		unsigned int mask = src->m_dirtyMask[wordIdx];

		if (mask != 0) {
			const SndxVoiceParamDesc *desc = &s_sndxVoiceParamTable[wordIdx * 32u];
			unsigned int bit = 0;

			while (mask != 0 && bit < 32u) {
				if ((mask & 1u) != 0) {
					if (desc->m_width <= 1u)
						dstRaw[desc->m_offset] = srcRaw[desc->m_offset];
					else if (desc->m_width <= 3u)
						*(uint16_t *)(dstRaw + desc->m_offset) =
							*(const uint16_t *)(srcRaw + desc->m_offset);
				}
				mask >>= 1;
				desc++;
				bit++;
			}
			dst->m_dirtyMask[wordIdx] = src->m_dirtyMask[wordIdx];
			dst->m_pendingMask[wordIdx] = src->m_pendingMask[wordIdx];
		}
	}
	dst->m_groupDirty = src->m_groupDirty;
	dst->m_groupPending = src->m_groupPending;
}

static void sndxSpinLock(unsigned int *lockPtr)
{
	unsigned int tries = 0;

	for (;;) {
		unsigned int prev;

		do {
			prev = __ldrex(lockPtr);
		} while (prev == 0 && __strex(1u, lockPtr) != 0);
		if (prev == 0)
			return;
		if (tries > 128u)
			sceKernelDelayThread(1000);
		else if (tries > 64u)
			sceKernelDelayThread(500);
		else if (tries > 32u)
			sceKernelDelayThread(199);
		else if (tries > 16u)
			sceKernelDelayThread(100);
		tries++;
	}
}

static void sndxSpinUnlock(unsigned int *lockPtr)
{
	unsigned int prev;

	do {
		do {
			prev = __ldrex(lockPtr);
		} while (prev == 1u && __strex(0, lockPtr) != 0);
	} while (prev != 1u);
}

int sndxSubFlush(float dt)
{
	SndxInstanceState *st = g_sndxInstanceCtx;
	unsigned int updatedCatMask = 0;
	unsigned int fadeMask;
	unsigned int catIdx = 0;
	int duckChanged = 0;
	int bgmAdopted;
	unsigned int count;
	unsigned int i;

	sndxSpinLock(&st->m_categoryLock);
	fadeMask = st->m_categoryFadeMask;
	while (fadeMask != 0) {
		if ((fadeMask & 1u) != 0) {
			SndxCategoryEntry *cat = &st->m_categories[catIdx];
			unsigned int catBit = 1u << catIdx;
			float ratio;

			if ((st->m_categoryMaskWord & catBit) == 0)
				cat->m_fadeElapsed += dt;
			if (cat->m_fadeElapsed < cat->m_fadeDuration) {
				ratio = cat->m_fadeElapsed / cat->m_fadeDuration;
			} else {
				cat->m_fadeElapsed = 0.0f;
				cat->m_fadeDuration = 0.0f;
				ratio = 1.0f;
				st->m_categoryFadeMask &= ~catBit;
			}
			updatedCatMask |= catBit;
			cat->m_volumeQ14 = (int16_t)(unsigned int)(
				(float)cat->m_fadeFromQ14 +
				(float)(cat->m_fadeToQ14 - cat->m_fadeFromQ14) * ratio);
		}
		fadeMask >>= 1;
		catIdx++;
	}
	sndxSpinUnlock(&st->m_categoryLock);

	bgmAdopted = (sndxAudioOutIsBgmAdopted() != 0);
	if (bgmAdopted != st->m_duckOverride) {
		st->m_duckOverride = bgmAdopted;
		duckChanged = 1;
	}

	{
		SndxInstanceObject *list[st->m_maxInstances];

		count = sndxInstanceCollectFiltered(list, st->m_maxInstances, 0, 0, 1);
		for (i = 0; i < count; i++) {
			SndxInstanceObject *inst = list[i];
			int volDirty = duckChanged;

			if (inst->m_fadeDuration >= 0.0f &&
			    (inst->m_releaseFlag != 0 || (inst->m_voiceMutedFlag & 2u) == 0)) {
				sndxSpinLock(&inst->m_paramLock);
				if (inst->m_fadeElapsed < inst->m_fadeDuration) {
					float ratio;

					inst->m_fadeElapsed += dt;
					if (inst->m_fadeElapsed < inst->m_fadeDuration) {
						ratio = inst->m_fadeElapsed / inst->m_fadeDuration;
					} else {
						inst->m_fadeElapsed = 0.0f;
						inst->m_fadeDuration = 0.0f;
						ratio = 1.0f;
					}
					inst->m_gainQ14 = (int16_t)(unsigned int)(
						(float)inst->m_fadeFromQ14 +
						(float)(inst->m_fadeToQ14 - inst->m_fadeFromQ14) * ratio);
					volDirty = 1;
				}
				sndxSpinUnlock(&inst->m_paramLock);
			}

			if (volDirty != 0 || (updatedCatMask & inst->m_categoryMask) != 0)
				sndxVoiceSetParam(inst->m_voiceParams, 3, sndxComputeDuckedVolume(inst));

			if (inst->m_releaseFlag != 0 && inst->m_fadeDuration <= inst->m_fadeElapsed) {
				if (inst->m_releaseFlag == 1u)
					inst->m_releaseFlag = 2u;
				else if (inst->m_releaseFlag == 2u)
					wpSndxStopSound(inst->m_handle, 0.0f);
			}

			sndxSpinLock(&inst->m_paramLock);
			sndxVoiceCommitDirty(inst->m_secondaryVoice, inst->m_voiceParams);
			sndxVoiceClearDirty(inst->m_voiceParams);
			sndxSpinUnlock(&inst->m_paramLock);

			if (inst->m_state == 0 && (inst->m_voiceCmdFlags & 1u) != 0) {
				unsigned int *statePtr = (unsigned int *)&inst->m_state;
				unsigned int prev;

				do {
					prev = __ldrex(statePtr);
				} while (prev == 0 && __strex(1u, statePtr) != 0);
			}
		}
	}
	return 0;
}

/* 0x8108fcf2 */
int sndxVoiceGetParam(const void *voiceState, unsigned int paramId)
{
	const unsigned int *mask = (const unsigned int *)voiceState;
	const uint8_t *base = (const uint8_t *)voiceState;
	const SndxVoiceParamDesc *desc;

	if (paramId >= 0x2Du)
		return 0;
	desc = &s_sndxVoiceParamTable[paramId];
	if ((mask[paramId >> 5] & (1u << (paramId & 31u))) == 0)
		return desc->m_defaultVal;
	switch (desc->m_width) {
	case 0:
		return (int)(int8_t)base[desc->m_offset];
	case 1:
		return (int)(uint8_t)base[desc->m_offset];
	case 2:
		return (int)*(const int16_t *)(base + desc->m_offset);
	case 3:
		return (int)*(const uint16_t *)(base + desc->m_offset);
	default:
		return 0;
	}
}

/* 0x8108fdf2 */
unsigned int sndxVoiceMergeState(void *dstVoice, const void *srcVoice)
{
	unsigned int *dstWords = (unsigned int *)dstVoice;
	const unsigned int *srcWords = (const unsigned int *)srcVoice;
	uint8_t *dstBytes = (uint8_t *)dstVoice;
	const uint8_t *srcBytes = (const uint8_t *)srcVoice;
	unsigned int wordIdx;

	if ((srcWords[5] & 2u) != 0) {
		int pan = sndxVoiceGetParam(dstVoice, 10u);
		int lfo = sndxVoiceGetParam(srcVoice, 13u);
		if (lfo != 0) {
			int range = sndxVoiceGetParam(srcVoice, (lfo < 0) ? 11u : 12u);
			pan += (lfo * range) >> 14;
		}
		sndxVoiceSetParam(dstVoice, 10u, pan);
	}

	for (wordIdx = 0; wordIdx < 2u; ++wordIdx) {
		unsigned int srcMask = srcWords[wordIdx];
		if (srcMask != 0) {
			unsigned int dstMask = dstWords[wordIdx];
			const SndxVoiceParamDesc *desc = &s_sndxVoiceParamTable[wordIdx * 32u];
			unsigned int bit = 0;
			do {
				if (bit >= 32u)
					break;
				if ((srcMask & 1u) != 0) {
					unsigned int off = desc->m_offset;
					switch (desc->m_group) {
					case 1:
						dstBytes[off] = srcBytes[off];
						break;
					case 2:
						*(uint16_t *)(dstBytes + off) =
							*(const uint16_t *)(srcBytes + off);
						break;
					case 3: {
						int cur = ((dstMask & 1u) != 0)
							? (int)*(const int16_t *)(dstBytes + off)
							: (int)(int16_t)desc->m_defaultVal;
						int sum = cur + (int)*(const int16_t *)(srcBytes + off);
						if (sum < -32768)
							sum = -32768;
						else if (sum > 0x7FFF)
							sum = 0x7FFF;
						*(int16_t *)(dstBytes + off) = (int16_t)sum;
						break;
					}
					case 4: {
						unsigned int cur = ((dstMask & 1u) != 0)
							? (unsigned int)*(const uint16_t *)(dstBytes + off)
							: (unsigned int)(uint16_t)desc->m_defaultVal;
						unsigned int prod = ((unsigned int)*(const uint16_t *)(srcBytes + off) * cur) >> 12;
						if (prod > 0x3FFFu)
							prod = 0x3FFFu;
						*(uint16_t *)(dstBytes + off) = (uint16_t)prod;
						break;
					}
					case 5: {
						unsigned int cur = ((dstMask & 1u) != 0)
							? (unsigned int)*(const uint16_t *)(dstBytes + off)
							: (unsigned int)(uint16_t)desc->m_defaultVal;
						unsigned int prod = ((unsigned int)*(const uint16_t *)(srcBytes + off) * cur) >> 12;
						if (prod > 0xFFFFu)
							prod = 0xFFFFu;
						*(uint16_t *)(dstBytes + off) = (uint16_t)prod;
						break;
					}
					case 6: {
						unsigned int cur = ((dstMask & 1u) != 0)
							? (unsigned int)*(const uint16_t *)(dstBytes + off)
							: (unsigned int)(uint16_t)desc->m_defaultVal;
						unsigned int prod = ((unsigned int)*(const uint16_t *)(srcBytes + off) * cur) >> 14;
						if (prod > 0x3FFFu)
							prod = 0x3FFFu;
						*(uint16_t *)(dstBytes + off) = (uint16_t)prod;
						break;
					}
					case 7: {
						int cur = ((dstMask & 1u) != 0)
							? (int)*(const int16_t *)(dstBytes + off)
							: (int)(int16_t)desc->m_defaultVal;
						int prod = ((int)*(const int16_t *)(srcBytes + off) * cur) >> 14;
						if (prod < -16383)
							prod = -16383;
						else if (prod > 0x3FFF)
							prod = 0x3FFF;
						*(int16_t *)(dstBytes + off) = (int16_t)prod;
						break;
					}
					case 8: {
						int cur = ((dstMask & 1u) != 0)
							? (int)*(const uint16_t *)(dstBytes + off)
							: desc->m_defaultVal;
						*(uint16_t *)(dstBytes + off) =
							(uint16_t)((cur + (int)*(const uint16_t *)(srcBytes + off)) & 0x1FFF);
						break;
					}
					default:
						break;
					}
				}
				srcMask >>= 1;
				dstMask >>= 1;
				++desc;
				++bit;
			} while (srcMask != 0);
			dstWords[wordIdx + 2u] |= srcWords[wordIdx + 2u];
			dstWords[wordIdx] |= srcWords[wordIdx];
		}
	}

	dstWords[4] |= srcWords[4];
	dstWords[5] = (srcWords[5] & ~2u) | dstWords[5];
	return dstWords[5];
}

/* 0x8109003a */
int sndxVoiceClampParam(unsigned int paramType, int value)
{
	const SndxVoiceParamDesc *desc;

	if (paramType >= 0x2Du)
		return value;
	desc = &s_sndxVoiceParamTable[paramType];
	if (value < desc->m_minVal)
		return desc->m_minVal;
	if (value > desc->m_maxVal)
		return desc->m_maxVal;
	return value;
}

typedef int (*SndxInstanceNotifyCb)(unsigned int handle, unsigned int event,
				    int argA, int argB, void *data, void *userData);

typedef struct SndxInstanceNotifyTarget {
	unsigned int m_handle;
	uint8_t m_body[0x1A0 - 0x04];
	SndxInstanceNotifyCb m_callback; /* 0x1A0 */
	void *m_userData;                /* 0x1A4 */
} SndxInstanceNotifyTarget;

/* 0x8108bb86 */
int sndxInstanceNotify(void *instPtr, unsigned int event, int argA, int argB, void *data)
{
	SndxInstanceNotifyTarget *inst = (SndxInstanceNotifyTarget *)instPtr;

	if (inst->m_callback != NULL) {
		return inst->m_callback(inst->m_handle, event, argA, argB, data,
					inst->m_userData);
	}
	return 0;
}

/* 0x8108ed98 */
int sceSndxInstanceStart(int handle)
{
	struct {
		int handle;
	} args;
	int ret;

	args.handle = handle;
	ret = sndxEnterApi();
	if (ret == 0) {
		ret = sndxInstanceCommand(args.handle, 0, NULL, 1, "Start");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceStart", "H",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108ee70 */
int sceSndxInstanceStopCond(const unsigned int *cond, float fadeSec)
{
	struct {
		const unsigned int *cond;
		float fadeSec;
	} args;
	int ret;

	args.cond = cond;
	args.fadeSec = fadeSec;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[1];
		cmdArgs[0] = fadeSec;
		ret = sndxInstanceCommandList(args.cond, 1, cmdArgs, 0, "StopCond");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceStopCond", "P F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108f03c */
int sceSndxInstanceDoFade2(int handle, float startVolume, float targetVolume, float duration)
{
	struct {
		int handle;
		float startVolume;
		float targetVolume;
		float duration;
	} args;
	int ret;

	args.handle = handle;
	args.startVolume = startVolume;
	args.targetVolume = targetVolume;
	args.duration = duration;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[3];
		cmdArgs[0] = startVolume;
		cmdArgs[1] = targetVolume;
		cmdArgs[2] = duration;
		ret = sndxInstanceCommand(args.handle, 6, cmdArgs, 1, "Fade2");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceDoFade2", "H F F F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108f12c */
int sceSndxInstanceDoFadeCond(const unsigned int *cond, float targetVolume, float duration)
{
	struct {
		const unsigned int *cond;
		float targetVolume;
		float duration;
	} args;
	int ret;

	args.cond = cond;
	args.targetVolume = targetVolume;
	args.duration = duration;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[3];
		cmdArgs[0] = 0.0f;
		cmdArgs[1] = targetVolume;
		cmdArgs[2] = duration;
		ret = sndxInstanceCommandList(args.cond, 5, cmdArgs, 1, NULL);
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceDoFadeCond", "P F F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108f3de */
int sceSndxInstanceSetPitch(int handle, float pitch)
{
	struct {
		int handle;
		float pitch;
	} args;
	int ret;

	args.handle = handle;
	args.pitch = pitch;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[1];
		cmdArgs[0] = pitch;
		ret = sndxInstanceCommand(args.handle, 17, cmdArgs, 1, "SetPitch");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetPitch", "H F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108f4ba */
int sceSndxInstanceSetSpeed(int handle, float speed)
{
	struct {
		int handle;
		float speed;
	} args;
	int ret;

	args.handle = handle;
	args.speed = speed;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[1];
		cmdArgs[0] = speed;
		ret = sndxInstanceCommand(args.handle, 18, cmdArgs, 1, "SetSpeed");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetSpeed", "H F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108f750 */
int sceSndxInstanceSetCallbackHandler(int handle, const void *cb, const void *userData)
{
	struct {
		int handle;
		const void *cb;
		const void *userData;
	} args;
	int ret;

	args.handle = handle;
	args.cb = cb;
	args.userData = userData;
	ret = sndxEnterApi();
	if (ret == 0) {
		const void *cmdArgs[2];
		cmdArgs[0] = cb;
		cmdArgs[1] = userData;
		ret = sndxInstanceCommand(args.handle, 28, (const float *)cmdArgs, 1,
					  "SetCallbackHandler");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetCallbackHandler", "H P P",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108f830 */
int sceSndxInstanceSetMidiCmCallbackRange(int handle, unsigned int start, unsigned int end)
{
	struct {
		int handle;
		unsigned int start;
		unsigned int end;
	} args;
	int ret;

	args.handle = handle;
	args.start = start;
	args.end = end;
	ret = sndxEnterApi();
	if (ret == 0) {
		unsigned int cmdArgs[2];
		cmdArgs[0] = start;
		cmdArgs[1] = end;
		ret = sndxInstanceCommand(args.handle, 29, (const float *)cmdArgs, 1,
					  "SetMidiCcCallbackRange");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetMidiCmCallbackRange", "H U U",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108f910 */
int sceSndxInstanceSetMidiCcCallbackRange(int handle, unsigned int start, unsigned int end)
{
	struct {
		int handle;
		unsigned int start;
		unsigned int end;
	} args;
	int ret;

	args.handle = handle;
	args.start = start;
	args.end = end;
	ret = sndxEnterApi();
	if (ret == 0) {
		unsigned int cmdArgs[2];
		cmdArgs[0] = start;
		cmdArgs[1] = end;
		ret = sndxInstanceCommand(args.handle, 30, (const float *)cmdArgs, 1,
					  "SetMidiCcCallbackRange");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetMidiCcCallbackRange", "H U U",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108f9f0 */
int sceSndxInstanceSetCategoryFlags(int handle, unsigned int flags)
{
	struct {
		int handle;
		unsigned int flags;
	} args;
	int ret;

	args.handle = handle;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		unsigned int cmdArgs[1];
		cmdArgs[0] = flags;
		ret = sndxInstanceCommand(args.handle, 31, (const float *)cmdArgs, 1,
					  "SetCategoryFlags");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetCategoryFlags", "H X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108bc3a */
int sceSndxCategorySetVolume(unsigned int categoryId, float volume)
{
	if (categoryId >= 32u)
		return sndxInstanceLogError(
			-7, "c:/projects/sndx_systems/source/sndx/sndx_instance.c", 1530,
			"Invalid category ID (%d)\n", categoryId);
	if (volume < 0.0f)
		volume = 0.0f;
	else if (volume > 1.0f)
		volume = 1.0f;
	g_sndxInstanceCtx->m_categoryVolQ14[categoryId] = (int16_t)(int)(volume * 16384.0f);
	sndxEngineFlushState();
	return 0;
}

extern int sndxResourceFindToneMapSfx(int resourceHandle, uint16_t bank, uint16_t note, uint16_t vel);

/* 0x8108ebb2 */
int sceSndxInstancePlayByTone(int resourceHandle, int toneType, unsigned int bank,
			      unsigned int note, unsigned int velocity, int flags)
{
	struct {
		int resourceHandle;
		int toneType;
		unsigned int bank;
		unsigned int note;
		unsigned int velocity;
		int flags;
	} args;
	int ret;

	args.resourceHandle = resourceHandle;
	args.toneType = toneType;
	args.bank = bank;
	args.note = note;
	args.velocity = velocity;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		if (bank >= 0x4000u || note >= 0x4000u) {
			ret = sndxInstanceLogError(
				-7, "c:/projects/sndx_systems/source/sndx/sndx_instance.c", 2281,
				"Out of range tone parameter (%d,%d,%d)\n",
				toneType, bank, note);
		} else {
			struct {
				unsigned int m_size;
				int m_resourceHandle;
				int m_parentHandle;
				uint8_t m_groupId;
				uint8_t m_priority;
				uint16_t m_flags;
				unsigned int m_userData;
				uint16_t m_payload[4];
			} param;
			int ok = 1;
			if (velocity > 0x4000u)
				velocity = 0x4000u;
			memset(&param, 0, sizeof(param));
			if (toneType == 0) {
				param.m_size = 28;
				param.m_resourceHandle = resourceHandle;
				param.m_parentHandle = -1;
				param.m_groupId = 0xFFu;
				param.m_priority = 0x82u;
				param.m_flags = (uint16_t)flags;
				param.m_payload[0] = (uint16_t)toneType;
				param.m_payload[1] = (uint16_t)bank;
				param.m_payload[2] = (uint16_t)note;
				param.m_payload[3] = (uint16_t)velocity;
			} else if (toneType == 1) {
				int sfxIdx = sndxResourceFindToneMapSfx(
					resourceHandle, (uint16_t)bank, (uint16_t)note,
					(uint16_t)velocity);
				if (sfxIdx < 0) {
					ret = sndxInstanceLogError(
						sfxIdx,
						"c:/projects/sndx_systems/source/sndx/sndx_instance.c",
						2308, "Not found SFX in tone map (%d,%d)\n",
						bank, note);
					ok = 0;
				} else {
					param.m_size = 24;
					param.m_resourceHandle = resourceHandle;
					param.m_parentHandle = -1;
					param.m_groupId = 0xFFu;
					param.m_priority = 0x80u;
					param.m_flags = (uint16_t)flags;
					*(int *)param.m_payload = sfxIdx;
				}
			} else {
				ret = sndxInstanceLogError(
					-7, "c:/projects/sndx_systems/source/sndx/sndx_instance.c",
					2322, "Invalid tone type (%d)\n", toneType);
				ok = 0;
			}
			if (ok)
				ret = sndxInstanceStart((const SndxInstancePlayParam *)&param, 130, 0, 0, flags);
		}
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstancePlayByTone", "H U U U U X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108f596 */
int sceSndxInstanceSetFilterInLevel(int handle, float level)
{
	struct {
		int handle;
		float level;
	} args;
	int ret;

	args.handle = handle;
	args.level = level;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[1];
		cmdArgs[0] = level;
		ret = sndxInstanceCommand(args.handle, 19, cmdArgs, 1, "SetFilterInLevel");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetFilterInLevel", "H F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

/* 0x8108f672 */
int sceSndxInstanceSetFilterOutLevel(int handle, float level)
{
	struct {
		int handle;
		float level;
	} args;
	int ret;

	args.handle = handle;
	args.level = level;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[1];
		cmdArgs[0] = level;
		ret = sndxInstanceCommand(args.handle, 20, cmdArgs, 1, "SetFilterOutLevel");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetFilterOutLevel", "H F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}
