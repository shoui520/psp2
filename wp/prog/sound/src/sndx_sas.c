#include <kernel.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#define SNDX_SAS_MAGIC_HANDLE 0x41534853u
#define SNDX_SAS_MAGIC_CORE   0x434F5245u

typedef int (*SndxSasResetFn)(void *rack);
typedef int (*SndxSasLockParamFn)(void *rack, unsigned int id, void **outParam);
typedef int (*SndxSasUnlockParamFn)(void *rack, uint32_t token);
typedef int (*SndxSasSendCmdFn)(void *rack, const unsigned int *cmds, int count);
typedef int (*SndxSasGetStatesFn)(void *sys, unsigned int paramId, void *outStates);
typedef void (*SndxSasPrepareFn)(void *rack, void *ctx);

typedef struct SndxSasVtable {
	uint32_t m_magic;              /* 0x00 */
	const char *m_name;            /* 0x04 */
	uint32_t m_ops[3];             /* 0x08..0x14 */
	int (*m_create)(void *query, const char *params, void **outObj); /* 0x14 */
	int (*m_destroy)(void *obj);   /* 0x18 */
	void (*m_unlinkChild)(void *parent, void *child); /* 0x1C */
	SndxSasResetFn m_reset;        /* 0x20 */
	SndxSasLockParamFn m_lockParam;/* 0x24 */
	SndxSasUnlockParamFn m_unlockParam; /* 0x28 */
	void *m_opFlush;               /* 0x2C */
	SndxSasSendCmdFn m_sendCmd;    /* 0x30 */
	SndxSasGetStatesFn m_getStates;/* 0x34 */
	void *m_op18;                  /* 0x38 */
	int (*m_beginMix)(void *rack, void *ctx, void *engine); /* 0x3C */
	int (*m_endMix)(void *rack, void *ctx); /* 0x40 */
} SndxSasVtable;

typedef struct SndxSasObject {
	uint32_t m_magic;              /* 0x00 */
	uint32_t m_kind;               /* 0x04 */
	SndxSasVtable *m_vtable;       /* 0x08 */
	struct SndxSasObject *m_parent;/* 0x0C */
	void *m_mem;                   /* 0x10 */
	unsigned int m_memSize;        /* 0x14 */
	int m_refCount;                /* 0x18 */
	unsigned int m_childLock;      /* 0x1C */
	struct SndxSasObject *m_child; /* 0x20 */
	struct SndxSasObject *m_nextSibling; /* 0x24 */
	uint32_t m_numChannels;        /* 0x28 */
	uint32_t m_numGrains;          /* 0x2C */
	SndxSasResetFn m_reset;        /* 0x30 */
	SndxSasLockParamFn m_lockParam;/* 0x34 */
	SndxSasUnlockParamFn m_unlockParam; /* 0x38 */
	void *m_opFlush;               /* 0x3C */
	SndxSasSendCmdFn m_sendCmd;    /* 0x40 */
	SndxSasGetStatesFn m_getStates;/* 0x44 */
	SndxSasPrepareFn m_prepare;    /* 0x48 */
	void *m_op19;                  /* 0x4C */
	void *m_op20;                  /* 0x50 */
	uint32_t *m_footer;            /* 0x54 */
	uint32_t m_sampleRate;         /* 0x58 */
	uint16_t m_grainSize;          /* 0x5C */
	uint8_t m_channels;            /* 0x5E */
	uint8_t m_sampleBytes;         /* 0x5F */
	void *m_engineCtx;             /* 0x60 */
	uint32_t m_coreMeta[2];        /* 0x64..0x6C */
	void *m_bussRack;              /* 0x6C */
	uint32_t m_rackMeta[2];        /* 0x70..0x78 */
	struct SndxSasObject **m_racks;/* 0x78 */
	uint16_t m_rackCount;          /* 0x7C */
	uint16_t m_rackCountPad;       /* 0x7E */
	uint8_t m_hasCoreSema;         /* 0x80 */
	uint8_t m_coreSemaPad[7];      /* 0x81..0x88 */
	SceUID m_coreSema;             /* 0x88 */
	uint8_t m_midMeta[0xA8 - 0x8C];
	uint8_t m_hasRackSema;         /* 0xA8 */
	uint8_t m_rackSemaPad[7];      /* 0xA9..0xB0 */
	SceUID m_rackSema;             /* 0xB0 */
} SndxSasObject;

typedef struct SndxSasMixContext {
	uint32_t m_sampleRate;         /* 0x00 */
	uint32_t m_numGrains;          /* 0x04 */
	uint8_t m_channels;            /* 0x08 */
	uint8_t m_bussChannels;        /* 0x09 */
	uint8_t m_outChannels;         /* 0x0A */
	uint8_t m_sampleBytes;         /* 0x0B */
	void *m_bussState;             /* 0x0C */
	void *m_buffer;                /* 0x10 */
	uint32_t m_extra;              /* 0x14 */
} SndxSasMixContext;

typedef struct SndxSasQuery {
	uint32_t m_flagsA;
	uint32_t m_flagsB;
	unsigned int m_baseSize;
	unsigned int m_extraSize;
} SndxSasQuery;

typedef struct SndxSasRackListParam {
	void **m_racks;                /* 0x00 */
	uint16_t m_count;              /* 0x04 */
	uint16_t m_capacity;           /* 0x06 */
} SndxSasRackListParam;

typedef struct SndxSasParamBlockHeader {
	SndxSasObject *m_owner;
	uint32_t m_token;
} SndxSasParamBlockHeader;

extern SndxSasVtable *g_sndxSasVtableList[];
unsigned int sndxSasVsnprintf(char *dst, unsigned int size, const char *fmt, va_list args);
extern int sceKernelWaitSema(SceUID semaid, int signal, SceUInt *timeout);
extern int sceKernelSignalSema(SceUID semaid, int signalCount);
extern int SceLibKernel_A7819967(void *work, unsigned int lockCount, unsigned int *timeout);
extern int SceLibKernel_499EA781(void *work, unsigned int unlockCount);

static int sndxSasDefaultReset(void *rack) { (void)rack; return 0; }
static int sndxSasDefaultLockParam(void *rack, unsigned int id, void **outParam)
{ (void)rack; (void)id; (void)outParam; return -4; }
static int sndxSasDefaultUnlockParam(void *rack, uint32_t token)
{ (void)rack; (void)token; return -4; }
static int sndxSasDefaultSendCmd(void *rack, const unsigned int *cmds, int count)
{ (void)rack; (void)cmds; (void)count; return -4; }
static int sndxSasDefaultGetStates(void *sys, unsigned int paramId, void *outStates)
{ (void)sys; (void)paramId; (void)outStates; return -4; }
static void sndxSasDefaultPrepare(void *rack, void *ctx) { (void)rack; (void)ctx; }
static int sndxSasDefaultBeginMix(void *rack, void *ctx, void *engine)
{ (void)rack; (void)ctx; (void)engine; return 0; }
static int sndxSasDefaultEndMix(void *rack, void *ctx) { (void)rack; (void)ctx; return 0; }

typedef void (*SndxSasLogCallback)(int channel, int err, const char *msg);

static SndxSasLogCallback g_sndxSasLogCallbacks[4];

int sndxSasRegisterLog(void *logFn)
{
	int i;

	for (i = 0; i < 4; i++) {
		volatile unsigned int got;
		do {
			got = __ldrex((unsigned int *)&g_sndxSasLogCallbacks[i]);
		} while (got == 0u &&
			 __strex((unsigned int)(uintptr_t)logFn,
				 (unsigned int *)&g_sndxSasLogCallbacks[i]) != 0);
		if (got == 0u)
			return 0;
	}
	return -2;
}

int sndxSasUnregisterLog(void *logFn)
{
	int i;

	for (i = 0; i < 4; i++) {
		unsigned int got;
		do {
			got = __ldrex((unsigned int *)&g_sndxSasLogCallbacks[i]);
		} while (got == (unsigned int)(uintptr_t)logFn &&
			 __strex(0u, (unsigned int *)&g_sndxSasLogCallbacks[i]) != 0);
		if (got == (unsigned int)(uintptr_t)logFn)
			return 0;
	}
	return -4;
}

int sndxSasLogError(int err, const char *fmt, ...)
{
	char buf[1024];
	va_list args;
	int i;

	va_start(args, fmt);
	for (i = 0; i < 4; i++) {
		SndxSasLogCallback cb = g_sndxSasLogCallbacks[i];
		if (cb != NULL) {
			sndxSasVsnprintf(buf, sizeof(buf), fmt, args);
			cb(0, err, buf);
		}
	}
	va_end(args);
	return err;
}

void *sndxSasZeroMem(void *dst, unsigned int size)
{
	uintptr_t addr = (uintptr_t)dst;

	if ((addr & 1u) == 0 && (size & 7u) == 0) {
		uint64_t *q = (uint64_t *)dst;
		unsigned int n = size >> 3;
		while (n != 0u) {
			*q++ = 0u;
			n--;
		}
		return dst;
	}
	if (((addr | size) & 3u) == 0) {
		uint32_t *w = (uint32_t *)dst;
		unsigned int n = size >> 2;
		while (n != 0u) {
			*w++ = 0u;
			n--;
		}
	} else if (((addr | size) & 1u) == 0) {
		uint16_t *h = (uint16_t *)dst;
		unsigned int n = size >> 1;
		while (n != 0u) {
			*h++ = 0u;
			n--;
		}
	} else {
		uint8_t *b = (uint8_t *)dst;
		while (size != 0u) {
			*b++ = 0u;
			size--;
		}
	}
	return dst;
}

__attribute__((noinline)) void *sndxSasQueryInit(void *queryPtr, int flags)
{
	SndxSasQuery *query = (SndxSasQuery *)queryPtr;

	if (query != NULL) {
		query->m_flagsA = (uint32_t)flags;
		query->m_flagsB = (uint32_t)flags;
		query->m_baseSize = 0;
		query->m_extraSize = 0;
	}
	return query;
}

__attribute__((noinline)) unsigned int sndxSasQueryGetNeededSize(void *queryPtr)
{
	const SndxSasQuery *query = (const SndxSasQuery *)queryPtr;

	if (query == NULL)
		return 0;
	return query->m_baseSize + query->m_extraSize;
}

static inline int sndxSasAcquireRef(SndxSasObject *obj)
{
	int cur;
	unsigned int got;

	if (obj == NULL || obj->m_magic != SNDX_SAS_MAGIC_HANDLE)
		return -4;

	do {
		cur = obj->m_refCount;
		if (cur < 0)
			return -4;
		do {
			got = __ldrex((unsigned int *)&obj->m_refCount);
		} while (got == (unsigned int)cur &&
			 __strex((unsigned int)(cur + 1), (unsigned int *)&obj->m_refCount) != 0);
	} while (got != (unsigned int)cur);
	return 0;
}

static inline void sndxSasReleaseRef(SndxSasObject *obj)
{
	int cur;
	unsigned int got;

	do {
		cur = obj->m_refCount;
		do {
			got = __ldrex((unsigned int *)&obj->m_refCount);
		} while (got == (unsigned int)cur &&
			 __strex((unsigned int)(cur - 1), (unsigned int *)&obj->m_refCount) != 0);
	} while (got != (unsigned int)cur);
}

int sndxSasRackReset(void *rack)
{
	SndxSasObject *obj = (SndxSasObject *)rack;
	int ret;

	if (sndxSasAcquireRef(obj) != 0)
		return -4;
	ret = obj->m_reset(obj);
	sndxSasReleaseRef(obj);
	return ret;
}

int sndxSasSendCommand(void *rack, unsigned int cmdId)
{
	SndxSasObject *obj = (SndxSasObject *)rack;
	unsigned int cmd = cmdId;
	int ret;

	if (sndxSasAcquireRef(obj) != 0)
		return -4;
	ret = obj->m_sendCmd(obj, &cmd, 1);
	sndxSasReleaseRef(obj);
	return ret;
}

/* 0x810a4ffa */
int sndxSasSendCommands(void *rack, const unsigned int *cmds, int count)
{
	SndxSasObject *obj = (SndxSasObject *)rack;
	int ret;

	if (sndxSasAcquireRef(obj) != 0)
		return -4;
	ret = obj->m_sendCmd(obj, cmds, count);
	sndxSasReleaseRef(obj);
	return ret;
}

int sndxSasRackLockParams(void *rack, unsigned int id, void **outParam)
{
	SndxSasObject *obj = (SndxSasObject *)rack;
	int ret;

	if (outParam == NULL)
		return -4;
	if (sndxSasAcquireRef(obj) != 0)
		return -4;
	ret = obj->m_lockParam(obj, id, outParam);
	sndxSasReleaseRef(obj);
	return ret;
}

int sndxSasRackUnlockParams(void *param)
{
	SndxSasParamBlockHeader *hdr;
	SndxSasObject *obj;
	int ret;

	if (param == NULL)
		return -4;
	hdr = ((SndxSasParamBlockHeader *)param) - 1;
	obj = hdr->m_owner;
	if (sndxSasAcquireRef(obj) != 0)
		return -4;
	ret = obj->m_unlockParam(hdr->m_owner, hdr->m_token);
	sndxSasReleaseRef(obj);
	return ret;
}

int sndxSasGetEngineStates(void *sasSystem, unsigned int paramId, void *outStates)
{
	SndxSasObject *obj = (SndxSasObject *)sasSystem;
	int ret;

	if (outStates == NULL)
		return -4;
	if (sndxSasAcquireRef(obj) != 0)
		return -4;
	ret = obj->m_getStates(obj, paramId, outStates);
	sndxSasReleaseRef(obj);
	return ret;
}

int sndxSasGetRackNeededMem(const char *name, const char *params, unsigned int *outSize)
{
	uint8_t query[20];
	int ret;

	sndxSasQueryInit(query, 0);
	ret = sndxSasQueryConfigure(query, 0, name, params, 0);
	if (ret >= 0) {
		if (outSize != NULL)
			*outSize = sndxSasQueryGetNeededSize(query);
		return 0;
	}
	return ret;
}

int sndxSasSetBuss(void *sasCore, void *bussRack)
{
	SndxSasObject *core = (SndxSasObject *)sasCore;
	void **slot = NULL;
	int ret;

	if (core == NULL || core->m_magic != SNDX_SAS_MAGIC_HANDLE ||
	    core->m_kind != SNDX_SAS_MAGIC_CORE || core->m_vtable == NULL)
		return -4;
	ret = sndxSasRackLockParams(core, 0, (void **)&slot);
	if (ret >= 0) {
		*slot = bussRack;
		ret = sndxSasRackUnlockParams(slot);
		if (ret >= 0)
			return 0;
	}
	return ret;
}

int sndxSasSetRacks(void *sasCore, void **racks, int count)
{
	SndxSasObject *core = (SndxSasObject *)sasCore;
	SndxSasRackListParam *list = NULL;
	int ret;

	if (core == NULL || core->m_magic != SNDX_SAS_MAGIC_HANDLE ||
	    core->m_kind != SNDX_SAS_MAGIC_CORE || core->m_vtable == NULL)
		return -4;
	ret = sndxSasRackLockParams(core, 1, (void **)&list);
	if (ret >= 0) {
		if ((int)list->m_capacity < count) {
			sndxSasRackUnlockParams(list);
			return -4;
		}
		if (count > 0) {
			int i;
			for (i = 0; i < count; i++)
				list->m_racks[i] = racks[i];
		}
		list->m_count = (uint16_t)count;
		ret = sndxSasRackUnlockParams(list);
		if (ret >= 0)
			return 0;
	}
	return ret;
}

static inline void sndxSasLockChildren(SndxSasObject *obj)
{
	unsigned int spinCount = 0;
	int cur;
	unsigned int got;

	do {
		for (cur = (int)obj->m_childLock; (cur & 1) != 0; cur = (int)obj->m_childLock) {
			if (spinCount > 0x80u)
				sceKernelDelayThread(1000);
			else if (spinCount > 0x40u)
				sceKernelDelayThread(500);
			else if (spinCount > 0x20u)
				sceKernelDelayThread(199);
			else if (spinCount > 0x10u)
				sceKernelDelayThread(100);
			spinCount++;
		}
		got = __ldrex(&obj->m_childLock);
	} while (got != (unsigned int)cur ||
		 __strex((unsigned int)(cur | 1), &obj->m_childLock) != 0);
}

static inline void sndxSasUnlockChildren(SndxSasObject *obj)
{
	int cur;
	unsigned int got;

	do {
		cur = (int)obj->m_childLock;
		if ((cur & 1) == 0)
			break;
		got = __ldrex(&obj->m_childLock);
	} while (got == (unsigned int)cur &&
		 __strex((unsigned int)(cur & ~1), &obj->m_childLock) != 0);
}

int sndxSasUnlinkChild(SndxSasObject *child)
{
	SndxSasObject *parent = child->m_parent;
	SndxSasObject **link;
	SndxSasObject *cur;

	if (parent == NULL)
		return 0;
	if (sndxSasAcquireRef(parent) != 0)
		return -4;

	sndxSasLockChildren(parent);
	link = &parent->m_child;
	cur = *link;
	while (cur != NULL) {
		if (cur == child) {
			*link = cur->m_nextSibling;
			parent->m_vtable->m_unlinkChild(parent, child);
			break;
		}
		link = &cur->m_nextSibling;
		cur = *link;
	}
	sndxSasUnlockChildren(parent);
	sndxSasReleaseRef(parent);
	return 0;
}

int sndxSasDestroyRack(void *rack, void **outMem, unsigned int *outSize)
{
	SndxSasObject *obj = (SndxSasObject *)rack;
	unsigned int spinCount;
	int cur;
	unsigned int got;

	if (obj == NULL || obj->m_magic != SNDX_SAS_MAGIC_HANDLE)
		return -6;
	if (*obj->m_footer != 0x41534654u)
		sndxSasLogError(-100, "Sub system has broken (%X,%X)\n",
				obj->m_magic, *obj->m_footer);

	while (1) {
		SndxSasObject *child;
		spinCount = 0;
		do {
			for (cur = (int)obj->m_childLock; (cur & 1) != 0;
			     cur = (int)obj->m_childLock) {
				if (spinCount > 0x80u)
					sceKernelDelayThread(1000);
				else if (spinCount > 0x40u)
					sceKernelDelayThread(500);
				else if (spinCount > 0x20u)
					sceKernelDelayThread(199);
				else if (spinCount > 0x10u)
					sceKernelDelayThread(100);
				spinCount++;
			}
			got = __ldrex(&obj->m_childLock);
		} while (got != (unsigned int)cur ||
			 __strex((unsigned int)(cur | 1), &obj->m_childLock) != 0);

		child = obj->m_child;
		do {
			cur = (int)obj->m_childLock;
			if ((cur & 1) == 0)
				break;
			got = __ldrex(&obj->m_childLock);
		} while (got == (unsigned int)cur &&
			 __strex((unsigned int)(cur & ~1), &obj->m_childLock) != 0);

		if (child == NULL)
			break;
		{
			int ret = sndxSasDestroyRack(child, NULL, NULL);
			if (ret < 0)
				return ret;
		}
	}

	do {
		got = __ldrex((unsigned int *)&obj->m_refCount);
	} while (got == 0u && __strex(0xFFFFFFFFu, (unsigned int *)&obj->m_refCount) != 0);

	if (got != 0u)
		return sndxSasLogError(-1,
				       "Couldn't destroy AS handle. The handler is still using. (%p,%s)\n",
				       obj, obj->m_vtable->m_name);

	if (obj->m_vtable->m_destroy(obj) < 0)
		sndxSasLogError(-1, "Failed to destroy AS handle. (%p,%s)\n",
				obj, obj->m_vtable->m_name);

	sndxSasUnlinkChild(obj);
	if (outMem != NULL)
		*outMem = obj->m_mem;
	if (outSize != NULL)
		*outSize = obj->m_memSize;
	if (obj->m_parent != NULL)
		sndxSasReleaseRef(obj->m_parent);
	sndxSasZeroMem(obj, 88);
	return 0;
}

static SndxSasObject *g_sndxSasRootChild = NULL;
static unsigned int g_sndxSasRootLock = 0;

/* 0x810a42c6 */
int sndxSasAttachChild(SndxSasObject *obj, SndxSasObject *parent)
{
	if (parent != NULL) {
		int oldRef;
		unsigned int got;
		if (parent->m_magic != SNDX_SAS_MAGIC_HANDLE)
			return -4;
		do {
			oldRef = parent->m_refCount;
			if (oldRef < 0)
				return -4;
			do {
				got = __ldrex((unsigned int *)&parent->m_refCount);
			} while (got == (unsigned int)oldRef &&
				 __strex((unsigned int)(oldRef + 1),
					 (unsigned int *)&parent->m_refCount) != 0);
		} while (got != (unsigned int)oldRef);

		sndxSasLockChildren(parent);
		obj->m_nextSibling = parent->m_child;
		parent->m_child = obj;
		sndxSasUnlockChildren(parent);
		sndxSasReleaseRef(parent);
		return 0;
	}

	sndxSasLockChildren((SndxSasObject *)((uint8_t *)&g_sndxSasRootLock - 0x1C));
	obj->m_nextSibling = g_sndxSasRootChild;
	g_sndxSasRootChild = obj;
	sndxSasUnlockChildren((SndxSasObject *)((uint8_t *)&g_sndxSasRootLock - 0x1C));
	return 0;
}

typedef struct SndxSasBussHeader {
	uint8_t m_hdr[0x73];
	uint8_t m_channels;            /* 0x73 */
	void *m_state;                 /* 0x74 */
	uint8_t m_hasLock;             /* 0x78 */
	uint8_t m_lockPad[7];          /* 0x79..0x7F */
	SceKernelLwMutexWork m_lockWork;/* 0x80 */
} SndxSasBussHeader;

/* 0x810a55c0 */
void *sndxSasBussGetState(void *bussRack, uint32_t *outChannels)
{
	SndxSasBussHeader *buss = (SndxSasBussHeader *)bussRack;

	if (outChannels != NULL)
		*outChannels = buss->m_channels;
	return buss->m_state;
}

/* 0x810a55ce */
int sndxSasBussBeginMix(void *bussRack)
{
	SndxSasBussHeader *buss = (SndxSasBussHeader *)bussRack;

	if (&buss->m_hasLock != NULL && buss->m_hasLock != 0)
		SceLibKernel_A7819967(&buss->m_lockWork, 1u, NULL);
	return 0;
}

/* 0x810a55ec */
int sndxSasBussEndMix(void *bussRack)
{
	SndxSasBussHeader *buss = (SndxSasBussHeader *)bussRack;

	if (&buss->m_hasLock != NULL && buss->m_hasLock != 0)
		SceLibKernel_499EA781(&buss->m_lockWork, 1u);
	return 0;
}

/* 0x810a5f16 */
int sndxSasStrCaseCmp(const char *a, const char *b)
{
	int ca = *a;
	int cb = *b;

	while (ca != 0 && cb != 0 && ca == cb) {
		ca = *++a;
		cb = *++b;
	}
	return ca - cb;
}

typedef struct SndxSasArena {
	uint8_t *m_base;
	uint8_t *m_cursor;
	unsigned int m_used;
	unsigned int m_maxAlign;
} SndxSasArena;

/* 0x810a6b10 */
__attribute__((noinline)) void *sndxSasArenaAllocAligned(void *query, unsigned int size,
							 unsigned int align, unsigned char zero)
{
	SndxSasArena *arena = (SndxSasArena *)query;
	unsigned int mask;
	unsigned int usedAligned;
	uint8_t *ptr;

	if (arena == NULL)
		return NULL;
	if (align == 0u) {
		align = 8u;
		mask = ~7u;
	} else {
		mask = (unsigned int)(-(int)align);
		if (align != (align & mask))
			return NULL;
	}

	usedAligned = (arena->m_used + align - 1u) & mask;
	if (arena->m_cursor != NULL) {
		uintptr_t addr = ((uintptr_t)arena->m_cursor + align - 1u) & (uintptr_t)mask;
		ptr = (uint8_t *)addr;
		arena->m_cursor = ptr + size;
		if (zero != 0)
			sndxSasZeroMem(ptr, size);
	} else {
		ptr = NULL;
	}
	arena->m_used = usedAligned + size;
	if (arena->m_maxAlign < align)
		arena->m_maxAlign = align;
	return ptr;
}

/* 0x810a6b80 */
__attribute__((noinline)) void *sndxSasQueryAlloc(void *query, unsigned int size, unsigned int zero)
{
	return sndxSasArenaAllocAligned(query, size, 16u, (unsigned char)zero);
}

/* 0x810a6bee */
void *sndxSasQueryGetBase(void *query)
{
	return (query != NULL) ? *(void **)query : NULL;
}

/* 0x810a6bfc */
int sndxSasQueryRegister(void *query, const void *ptr)
{
	SndxSasArena *arena = (SndxSasArena *)query;
	if (arena == NULL || arena->m_cursor == NULL)
		return 0;
	return (int)((((uintptr_t)arena->m_cursor + 15u) & ~(uintptr_t)15u) - (uintptr_t)ptr);
}

typedef struct SndxSasParseArena {
	void *m_base;
	void *m_cursor;
	unsigned int m_sizeA;
	unsigned int m_sizeB;
} SndxSasParseArena;

static int sndxSasIsDelim(char c)
{
	return c == ' ' || c == '\t' || c == ';' || c == ',' || c == '\r' || c == '\n';
}

/* 0x810a6b8c */
char *sndxSasArenaStrdup(void *query, const char *str)
{
	unsigned int len = 0;
	const char *s = str;
	char *dst;

	if (query == NULL)
		return NULL;
	while (*s != '\0') {
		len++;
		s++;
	}
	dst = (char *)sndxSasArenaAllocAligned(query, len + 1u, 1u, 0);
	if (dst != NULL && len + 1u != 0u && str != NULL) {
		char *p = dst;
		while (len != 0u) {
			*p++ = *str++;
			len--;
		}
		*p = '\0';
	}
	return dst;
}

/* 0x810a6c24 */
const char *sndxSasParseCopyToken(const char *src, char *dst, unsigned int dstSize,
				  unsigned int *outLen)
{
	const char *p = src;
	unsigned int len = 0;
	char c;

	while (*p != '\0' && sndxSasIsDelim(*p))
		p++;

	c = *p;
	if (c == '=') {
		len = 1;
		if (dst != NULL && dstSize > 1u)
			dst[0] = c;
		p++;
	} else if (c == '\'' || c == '"') {
		char quote = c;
		p++;
		while (*p != '\0' && *p != quote) {
			len++;
			if (dst != NULL && len < dstSize)
				dst[len - 1] = *p;
			p++;
		}
		if (*p == quote)
			p++;
	} else if ((c >= '0' && c <= '9') || c == '+' || c == '-') {
		if (c == '+' || c == '-') {
			if (dst != NULL && dstSize > 1u)
				dst[0] = c;
			len = 1;
			p++;
		}
		while (*p != '\0' && *p >= '0' && *p <= '9') {
			len++;
			if (dst != NULL && len < dstSize)
				dst[len - 1] = *p;
			p++;
		}
		if (*p == '.') {
			if (dst != NULL && len + 1u < dstSize)
				dst[len] = '.';
			p++;
			len++;
		}
		while (*p != '\0' && *p >= '0' && *p <= '9') {
			len++;
			if (dst != NULL && len < dstSize)
				dst[len - 1] = *p;
			p++;
		}
	} else {
		while (*p != '\0' && !sndxSasIsDelim(*p) && *p != '=') {
			len++;
			if (dst != NULL && len < dstSize)
				dst[len - 1] = *p;
			p++;
		}
	}

	while (*p != '\0' && sndxSasIsDelim(*p))
		p++;
	if (dst != NULL && dstSize != 0u)
		dst[dstSize - 1] = '\0';
	if (outLen != NULL)
		*outLen = len + 1u;
	return p;
}

/* 0x810a6e00 */
int sndxSasParseScan(void *arena, const char *params, void **outList)
{
	const char *p = (params != NULL) ? params : "";
	void **head = (void **)sndxSasArenaAllocAligned(arena, 4u, 16u, 0);

	if (head != NULL)
		*head = NULL;

	while (*p == ' ' || *p == '\t' || *p == ';' || *p == ',' || *p == '\r' || *p == '\n')
		p++;

	while (*p != '\0') {
		unsigned int tokLen = 0;
		char *keyCopy;
		char *valCopy;
		const char *afterKey;
		const char *afterVal;
		void **entry;

		sndxSasParseCopyToken(p, NULL, 0u, &tokLen);
		{
			char keyBuf[(tokLen + 7u) & ~7u];
			afterKey = sndxSasParseCopyToken(p, keyBuf, tokLen, NULL);
			keyCopy = sndxSasArenaStrdup(arena, keyBuf);
		}
		if (*afterKey != '=')
			return -5;
		p = afterKey + 1;

		sndxSasParseCopyToken(p, NULL, 0u, &tokLen);
		{
			char valBuf[(tokLen + 7u) & ~7u];
			afterVal = sndxSasParseCopyToken(p, valBuf, tokLen, NULL);
			valCopy = sndxSasArenaStrdup(arena, valBuf);
		}

		entry = (void **)sndxSasArenaAllocAligned(arena, 16u, 16u, 0);
		if (entry != NULL && head != NULL) {
			entry[1] = keyCopy;
			entry[2] = valCopy;
			entry[3] = NULL;
			entry[0] = *head;
			*head = entry;
		}
		p = afterVal;
	}

	if (outList != NULL)
		*outList = head;
	return 0;
}

typedef struct SndxSasEngineTask {
	int m_type;
	void (*m_fn)(void *params, void *state, void *user);
	uint8_t m_state[0x60];
	void *m_user;
} SndxSasEngineTask;

typedef struct SndxSasEngineCtx {
	SndxSasEngineTask **m_tasks;
	unsigned int m_capacity;
	unsigned int m_count;
} SndxSasEngineCtx;

typedef struct SndxSasEngineMixParam {
	uint32_t m_sampleRate;         /* 0x00 */
	uint32_t m_numGrains;          /* 0x04 */
	uint32_t m_channelInfo;        /* 0x08 */
	void *m_bussState;             /* 0x0C */
	uint8_t *m_buffer;             /* 0x10 */
	uint32_t m_extra;              /* 0x14 */
} SndxSasEngineMixParam;

/* 0x810a77b0 */
int sndxSasEngineLock(void *engineCtx)
{
	SndxSasEngineCtx *eng = (SndxSasEngineCtx *)engineCtx;

	eng->m_count = 0;
	return 0;
}

/* 0x810a77b8 */
int sndxSasEngineSetStage(void *engineCtx, int stage)
{
	(void)engineCtx;
	(void)stage;
	return 0;
}

/* 0x810a77bc */
int sndxSasEngineUnlock(void *engineCtx)
{
	(void)engineCtx;
	return 0;
}

/* 0x810a77c0 */
int sndxSasSetStage(void *engineCtx, void *task)
{
	SndxSasEngineCtx *eng = (SndxSasEngineCtx *)engineCtx;
	unsigned int count = eng->m_count;
	if (eng->m_capacity <= count)
		return sndxSasLogError(-2, "Overflow task entry count (%d)\n", count);
	eng->m_count = count + 1u;
	eng->m_tasks[count] = (SndxSasEngineTask *)task;
	return 0;
}

/* 0x810a77ea */
unsigned int sndxSasEngineMix(void *engineCtx, SndxSasMixContext *mixCtx, unsigned int numFrames)
{
	SndxSasEngineCtx *eng = (SndxSasEngineCtx *)engineCtx;
	SndxSasEngineMixParam param;
	unsigned int pos = 0;

	param.m_sampleRate = mixCtx->m_sampleRate;
	param.m_channelInfo = *(const uint32_t *)&mixCtx->m_channels;
	param.m_bussState = mixCtx->m_bussState;
	param.m_extra = mixCtx->m_extra;

	while (pos < numFrames) {
		unsigned int grain = mixCtx->m_numGrains;
		unsigned int remain = numFrames - pos;
		unsigned int i;

		if (remain < grain)
			grain = remain;
		param.m_numGrains = grain;
		param.m_buffer = (uint8_t *)mixCtx->m_buffer +
				 (unsigned int)mixCtx->m_outChannels *
					 (unsigned int)mixCtx->m_sampleBytes * pos;
		for (i = 0; i < eng->m_count; i++) {
			SndxSasEngineTask *task = eng->m_tasks[i];
			if (task != NULL && task->m_type == 0)
				task->m_fn(&param, task->m_state, task->m_user);
		}
		pos += grain;
	}
	return 0;
}

/* 0x810a6f30 */
int sndxSasParseGetSize(const char *params, unsigned int *outSize)
{
	SndxSasParseArena arena = { NULL, NULL, 0, 0 };
	int ret = sndxSasParseScan(&arena, params, NULL);

	if (ret >= 0) {
		if (outSize != NULL)
			*outSize = arena.m_sizeA + arena.m_sizeB;
		return 0;
	}
	return ret;
}

/* 0x810a6f62 */
int sndxSasParseInit(const char *params, void *buf, unsigned int size, const char **outParsed)
{
	SndxSasParseArena arena = { NULL, NULL, 0, 0 };
	int ret = sndxSasParseScan(&arena, params, NULL);

	if (ret < 0)
		return ret;
	if (arena.m_sizeA + arena.m_sizeB != size)
		return -4;

	arena.m_base = buf;
	arena.m_cursor = buf;
	arena.m_sizeA = 0;
	arena.m_sizeB = 0;
	ret = sndxSasParseScan(&arena, params, outParsed);
	return (ret >= 0) ? 0 : ret;
}

typedef struct SndxSasParamEntry {
	struct SndxSasParamEntry *m_next;
	const char *m_key;
	const char *m_val;
	int m_refCount;
} SndxSasParamEntry;

typedef struct SndxSasParamList {
	SndxSasParamEntry *m_head;
} SndxSasParamList;

/* 0x810a6fd4 */
int sndxSasParseGetInt(const char *parsed, const char *key, int defaultVal, int *outVal)
{
	const SndxSasParamList *list = (const SndxSasParamList *)parsed;
	SndxSasParamEntry *e;

	if (list != NULL && (e = list->m_head) != NULL) {
		while (e != NULL) {
			const char *p = e->m_key;
			const char *q = key;
			int cp = *p;
			int cq = *q;
			while (cp != 0 && cq != 0 && cp == cq) {
				cp = *++p;
				cq = *++q;
			}
			if (cp == cq)
				break;
			e = e->m_next;
		}
		if (e != NULL) {
			const char *s;
			const char *chk;
			int val = 0;
			int sign = 1;

			e->m_refCount++;
			s = e->m_val;
			chk = s;
			if (*chk == '\0')
				return -5;
			if (*chk == '-' || *chk == '+')
				chk++;
			while (*chk != '\0' && *chk >= '0' && *chk <= '9')
				chk++;
			if (*chk != '\0')
				return -5;
			if (outVal != NULL) {
				while (*s == ' ' || *s == '\t')
					s++;
				if (*s == '-') {
					sign = -1;
					s++;
				} else if (*s == '+') {
					s++;
				}
				while (*s >= '0' && *s <= '9') {
					val = val * 10 + (*s - '0');
					s++;
				}
				*outVal = sign * val;
			}
			return 0;
		}
	}
	if (outVal != NULL)
		*outVal = defaultVal;
	return 0;
}

/* 0x810a44e8 */
int sndxSasQueryConfigure(void *query, SndxSasObject *parent, const char *name,
			  const char *params, SndxSasObject **outObj)
{
	SndxSasVtable *vt = NULL;
	unsigned int i;
	unsigned int parseBufSize = 0;
	const char *parsed = NULL;
	int numChannels = 0;
	int numGrains = 0;
	int shift;
	unsigned int grainPow;
	SndxSasObject *obj = NULL;
	int ret;

	for (i = 0; g_sndxSasVtableList[i] != NULL; i++) {
		if (sndxSasStrCaseCmp(g_sndxSasVtableList[i]->m_name, name) == 0) {
			vt = g_sndxSasVtableList[i];
			break;
		}
	}
	if (vt == NULL)
		return -9;

	ret = sndxSasParseGetSize(params, &parseBufSize);
	if (ret < 0)
		return ret;

	{
		unsigned int alignedSize = (parseBufSize + 7u) & ~7u;
		uint8_t parseBuf[alignedSize];

		ret = sndxSasParseInit(params, parseBuf, parseBufSize, &parsed);
		if (ret < 0)
			return ret;

		sndxSasParseGetInt(parsed, "numChannels", 2, &numChannels);
		if (numChannels < 2)
			numChannels = 2;
		else if (numChannels > 8)
			numChannels = 8;

		sndxSasParseGetInt(parsed, "numGrains", 256, &numGrains);
		if (numGrains < 32)
			numGrains = 32;
		else if (numGrains > 2048)
			numGrains = 2048;

		shift = 0;
		{
			unsigned int tmp = (unsigned int)numGrains;
			while (tmp != 0u) {
				tmp >>= 1;
				shift++;
			}
			grainPow = (shift > 0) ? (1u << (shift - 1)) : 0u;
		}
		numGrains = (int)(((unsigned int)numGrains + grainPow - 1u) & ~(grainPow - 1u));

		ret = vt->m_create(query, parsed, (void **)&obj);
		if (ret < 0)
			return ret;
	}

	{
		uint32_t *footer = (uint32_t *)sndxSasQueryAlloc(query, 4u, 1u);
		if (obj != NULL) {
			obj->m_magic = SNDX_SAS_MAGIC_HANDLE;
			obj->m_kind = vt->m_magic;
			obj->m_vtable = vt;
			obj->m_parent = parent;
			obj->m_mem = sndxSasQueryGetBase(query);
			obj->m_memSize = sndxSasQueryGetNeededSize(query);
			obj->m_child = NULL;
			obj->m_nextSibling = NULL;
			obj->m_numChannels = (uint32_t)numChannels;
			obj->m_numGrains = (uint32_t)numGrains;
			obj->m_reset = vt->m_reset ? vt->m_reset : sndxSasDefaultReset;
			obj->m_lockParam = vt->m_lockParam ? vt->m_lockParam : sndxSasDefaultLockParam;
			obj->m_unlockParam = vt->m_unlockParam ? vt->m_unlockParam : sndxSasDefaultUnlockParam;
			obj->m_opFlush = vt->m_opFlush ? vt->m_opFlush : (void *)sndxSasDefaultUnlockParam;
			obj->m_sendCmd = vt->m_sendCmd ? vt->m_sendCmd : sndxSasDefaultSendCmd;
			obj->m_getStates = vt->m_getStates ? vt->m_getStates : sndxSasDefaultGetStates;
			obj->m_prepare = sndxSasDefaultPrepare;
			obj->m_op19 = (void *)sndxSasDefaultBeginMix;
			obj->m_op20 = (void *)sndxSasDefaultEndMix;
			obj->m_footer = footer;
			*footer = 0x41534654u;
			sndxSasAttachChild(obj, parent);
			if (vt->m_reset != NULL)
				vt->m_reset(obj);
		}
	}

	if (outObj != NULL)
		*outObj = obj;
	return 0;
}

/* 0x810a47c0 */
int sndxSasCreateRack(SndxSasObject *parent, const char *name, const char *params,
		      void *mem, unsigned int memSize, SndxSasObject **outRack)
{
	uint8_t query[32];
	unsigned int needed = 0;
	int refAdded = 0;
	int ret;

	sndxSasQueryInit(query, NULL);
	ret = sndxSasQueryConfigure(query, NULL, name, params, NULL);
	if (ret >= 0) {
		needed = sndxSasQueryGetNeededSize(query);
		ret = 0;
	}
	if (ret < 0)
		return ret;
	if (memSize < needed)
		return -4;

	if (parent != NULL) {
		int oldRef;
		unsigned int got;
		do {
			oldRef = parent->m_refCount;
			if (oldRef < 0)
				return sndxSasLogError(-6, "Parent handle is invalid handle (%p)\n",
						       parent);
			do {
				got = __ldrex((unsigned int *)&parent->m_refCount);
			} while (got == (unsigned int)oldRef &&
				 __strex((unsigned int)(oldRef + 1),
					 (unsigned int *)&parent->m_refCount) != 0);
		} while (got != (unsigned int)oldRef);
		refAdded = 1;
	}

	sndxSasQueryInit(query, mem);
	ret = sndxSasQueryConfigure(query, parent, name, params, outRack);
	if (ret < 0) {
		if (refAdded != 0)
			sndxSasReleaseRef(parent);
		return ret;
	}
	return 0;
}

/* 0x810a5a00 */
int sndxSasProcessInternal(SndxSasObject *core, void *buffer, int numGrains)
{
	SndxSasMixContext mixCtx;
	uint32_t bussChannels = 0;
	int ret;
	unsigned int i;

	if (core == NULL || core->m_magic != SNDX_SAS_MAGIC_HANDLE ||
	    core->m_kind != SNDX_SAS_MAGIC_CORE)
		return -6;

	if (core->m_hasCoreSema != 0)
		sceKernelWaitSema(core->m_coreSema, 1, NULL);

	mixCtx.m_bussState = sndxSasBussGetState(core->m_bussRack, &bussChannels);
	mixCtx.m_sampleRate = core->m_sampleRate;
	mixCtx.m_numGrains = core->m_grainSize;
	mixCtx.m_channels = core->m_channels;
	mixCtx.m_bussChannels = (uint8_t)bussChannels;
	mixCtx.m_outChannels = core->m_channels;
	mixCtx.m_sampleBytes = core->m_sampleBytes;
	mixCtx.m_buffer = buffer;

	if (core->m_hasRackSema != 0)
		sceKernelWaitSema(core->m_rackSema, 1, NULL);

	for (i = 0; i < (unsigned int)core->m_rackCount; i++) {
		SndxSasObject *rack = core->m_racks[i];
		if (rack != NULL)
			rack->m_prepare(rack, &mixCtx);
	}

	if (core->m_hasRackSema != 0)
		sceKernelSignalSema(core->m_rackSema, 1);

	if (core->m_bussRack != NULL && core->m_rackCount != 0) {
		ret = sndxSasEngineLock(core->m_engineCtx);
		if (ret < 0)
			return ret;
		ret = sndxSasEngineSetStage(core->m_engineCtx, 1);
		if (ret < 0)
			return ret;
		for (i = 0; i < (unsigned int)core->m_rackCount; i++) {
			SndxSasObject *rack = core->m_racks[i];
			if (rack != NULL && rack->m_vtable->m_beginMix != NULL) {
				ret = rack->m_vtable->m_beginMix(rack, &mixCtx, core->m_engineCtx);
				if (ret < 0)
					return ret;
			}
		}
		ret = sndxSasEngineUnlock(core->m_engineCtx);
		if (ret < 0)
			return ret;
		sndxSasBussBeginMix(core->m_bussRack);
		ret = sndxSasEngineMix(core->m_engineCtx, &mixCtx, numGrains);
		if (ret < 0)
			return ret;
		sndxSasBussEndMix(core->m_bussRack);
		for (i = (unsigned int)core->m_rackCount; i-- > 0; ) {
			SndxSasObject *rack = core->m_racks[i];
			if (rack != NULL && rack->m_vtable->m_endMix != NULL) {
				ret = rack->m_vtable->m_endMix(rack, &mixCtx);
				if (ret < 0)
					return ret;
			}
		}
	} else {
		sndxSasZeroMem(buffer, (unsigned int)core->m_sampleBytes *
					       (unsigned int)core->m_channels *
					       (unsigned int)core->m_grainSize);
	}

	if (core->m_hasCoreSema != 0)
		sceKernelSignalSema(core->m_coreSema, 1);
	return 0;
}

int sndxSasProcess(void *sasCore, void *buffer, int numGrains)
{
	SndxSasObject *core = (SndxSasObject *)sasCore;

	if (core == NULL || core->m_magic != SNDX_SAS_MAGIC_HANDLE ||
	    core->m_kind != SNDX_SAS_MAGIC_CORE || core->m_vtable == NULL)
		return -4;
	sndxSasProcessInternal(core, buffer, numGrains);
	return 0;
}

/* 0x810a4eda */
int sndxSasRackSetParam(void *rackPtr, const char *key, const char *value)
{
	SndxSasObject *rack = (SndxSasObject *)rackPtr;
	int ret;

	(void)key;
	(void)value;
	if (rack == NULL || rack->m_magic != SNDX_SAS_MAGIC_HANDLE)
		return -4;
	for (;;) {
		int oldCount = rack->m_refCount;
		unsigned int got;
		if (oldCount < 0)
			return -4;
		do {
			got = __ldrex((unsigned int *)&rack->m_refCount);
		} while (got == (unsigned int)oldCount &&
			 __strex((unsigned int)(oldCount + 1),
				 (unsigned int *)&rack->m_refCount) != 0);
		if (got == (unsigned int)oldCount)
			break;
	}
	ret = ((int (*)(void *))rack->m_opFlush)(rack);
	for (;;) {
		int oldCount = rack->m_refCount;
		unsigned int got;
		do {
			got = __ldrex((unsigned int *)&rack->m_refCount);
		} while (got == (unsigned int)oldCount &&
			 __strex((unsigned int)(oldCount - 1),
				 (unsigned int *)&rack->m_refCount) != 0);
		if (got == (unsigned int)oldCount)
			break;
	}
	return ret;
}

typedef struct SndxSasLwLock {
	uint8_t m_created;
	uint8_t m_pad[7];
	SceKernelLwMutexWork m_work;
} SndxSasLwLock;

typedef struct SndxSasBussObject {
	uint8_t m_hdr[0x58];
	unsigned int m_paramLock;      /* 0x58 */
	unsigned int m_paramDirty;     /* 0x5C */
	struct SndxSasBussObject *m_self; /* 0x60 */
	uint32_t m_magic;              /* 0x64 */
	uint8_t m_numBusses;           /* 0x68 */
	uint8_t m_numChannels;         /* 0x69 */
	uint16_t m_numGrains;          /* 0x6A */
	void **m_buffers;              /* 0x6C */
	uint16_t m_outGrains;          /* 0x70 */
	uint8_t m_outChannels;         /* 0x72 */
	uint8_t m_outBusses;           /* 0x73 */
	void **m_outBuffers;           /* 0x74 */
	SndxSasLwLock m_lock;          /* 0x78 */
	uint8_t m_tail[0x4A0 - (0x78 + sizeof(SndxSasLwLock))];
} SndxSasBussObject;

typedef struct SndxSasCoreObject {
	uint8_t m_hdr[0x58];
	uint32_t m_sampleRate;         /* 0x58 */
	uint16_t m_grainSize;          /* 0x5C */
	uint8_t m_channels;            /* 0x5E */
	uint8_t m_sampleBytes;         /* 0x5F */
	void *m_engineCtx;             /* 0x60 */
	struct SndxSasCoreObject *m_selfA; /* 0x64 */
	uint32_t m_bussParamToken;     /* 0x68 */
	void *m_bussRack;              /* 0x6C */
	struct SndxSasCoreObject *m_selfB; /* 0x70 */
	uint32_t m_one74;              /* 0x74 */
	void **m_racks;                /* 0x78 */
	uint16_t m_rackCount;          /* 0x7C */
	uint16_t m_rackCapacity;       /* 0x7E */
	SndxSasLwLock m_renderLock;    /* 0x80 */
	SndxSasLwLock m_updateLock;    /* 0xA8 */
	uint8_t m_tail[0x4D0 - (0xA8 + sizeof(SndxSasLwLock))];
} SndxSasCoreObject;

static inline void sndxSasLwLockInit(SndxSasLwLock *lock, const char *name)
{
	if (lock != NULL &&
	    sceKernelCreateLwMutex(&lock->m_work, name, 2u, 0, NULL) >= 0) {
		lock->m_created = 1;
	}
}

static inline void sndxSasLwLockTerm(SndxSasLwLock *lock)
{
	if (lock != NULL && lock->m_created != 0) {
		sceKernelDeleteLwMutex(&lock->m_work);
		lock->m_created = 0;
	}
}

static inline void sndxSasLwLockEnter(SndxSasLwLock *lock)
{
	if (lock != NULL && lock->m_created != 0)
		SceLibKernel_A7819967(&lock->m_work, 1u, NULL);
}

static inline void sndxSasLwLockLeave(SndxSasLwLock *lock)
{
	if (lock != NULL && lock->m_created != 0)
		SceLibKernel_499EA781(&lock->m_work, 1u);
}

static inline unsigned int sndxSasAlignPow2(unsigned int value)
{
	unsigned int tmp = value;
	unsigned int shift = 0;
	unsigned int bit;

	if (tmp != 0u) {
		while (tmp != 0u) {
			bit = shift;
			tmp >>= 1;
			shift++;
		}
		bit = 1u << bit;
	} else {
		bit = 0u;
	}
	return (value + bit - 1u) & (unsigned int)(-(int)bit);
}

/* 0x810a70e4 */
int sndxSasParseGetStr(const char *parsed, const char *key, const char *defaultVal,
		       char *outBuf, int bufSize)
{
	const SndxSasParamList *list = (const SndxSasParamList *)parsed;
	SndxSasParamEntry *e = NULL;

	if (list != NULL) {
		e = list->m_head;
		while (e != NULL) {
			const char *p = e->m_key;
			const char *q = key;
			int cp = *p;
			int cq = *q;
			while (cp != 0 && cq != 0 && cp == cq) {
				cp = *++p;
				cq = *++q;
			}
			if (cp == cq) {
				e->m_refCount++;
				break;
			}
			e = e->m_next;
		}
	}

	if (e != NULL) {
		if (outBuf != NULL && bufSize != 0 && e->m_val != NULL) {
			const char *src = e->m_val;
			int remain = bufSize - 1;
			char *dst = outBuf;
			while (remain != 0) {
				*dst++ = *src++;
				remain--;
			}
			*dst = '\0';
		}
	} else if (outBuf != NULL && bufSize != 0 && defaultVal != NULL) {
		const char *src = defaultVal;
		int remain = bufSize - 1;
		char *dst = outBuf;
		while (remain != 0) {
			*dst++ = *src++;
			remain--;
		}
		*dst = '\0';
	}
	return 0;
}

static inline float sndxSasFabsf(float x)
{
	union {
		float f;
		uint32_t u;
	} v;
	v.f = x;
	v.u &= 0x7FFFFFFFu;
	return v.f;
}

/* 0x810a71ba */
float sndxSasSqrtf(float x)
{
	union {
		float f;
		int32_t i;
	} guess;
	float tol;
	float cur;

	if (x == 0.0f)
		return 0.0f;

	guess.f = x;
	guess.i = ((guess.i - 0x3F800000) >> 1) + 0x3F800000;
	cur = guess.f;
	tol = cur * 0.00001f;
	if (sndxSasFabsf(cur - 0.0f) > tol) {
		float prev;
		do {
			prev = cur;
			cur = cur - (cur - x / cur) * 0.5f;
		} while (sndxSasFabsf(cur - prev) > tol);
	}
	return cur;
}

static inline float sndxSasWrapAngle(float x)
{
	const float twoPi = 6.2831854820251465f;
	const float pi = 3.1415927410125732f;
	float k = x / twoPi;
	float rem;

	if (k >= -2147483648.0f && k <= 2147483648.0f) {
		float tr = (float)(int)k;
		if (k < 0.0f) {
			if (k - tr < 0.0f)
				k = tr - 1.0f;
			else
				k = tr;
		} else {
			k = tr;
		}
	}
	rem = x - (k * 2.0f) * pi;
	if (rem > pi)
		rem -= twoPi;
	if (rem < -pi)
		rem += twoPi;
	return rem;
}

static inline float sndxSasSinPoly(float x)
{
	float xSq = x * x;
	float acc = -2.5052108e-8f;
	acc = 2.7557319e-6f + xSq * acc;
	acc = -1.984127e-4f + xSq * acc;
	acc = 8.3333337e-3f + xSq * acc;
	acc = -1.6666667e-1f + xSq * acc;
	return x * (1.0f + xSq * acc);
}

/* 0x810a7248 */
float sndxSasSinf(float x)
{
	const float pi = 3.1415927410125732f;
	const float halfPi = 1.5707963705062866f;
	float a = sndxSasWrapAngle(x);

	if (a == 0.0f)
		return 0.0f;
	if (a == halfPi)
		return 1.0f;
	if (a == -halfPi)
		return -1.0f;
	if (sndxSasFabsf(a) >= halfPi) {
		if (a >= 0.0f)
			a = pi - a;
		else
			a = -pi - a;
	}
	return sndxSasSinPoly(a);
}

/* 0x810a7426 */
float sndxSasCosf(float x)
{
	const float halfPi = 1.5707963705062866f;
	float a = sndxSasWrapAngle(x);

	if (a == 0.0f)
		return 1.0f;
	if (a == halfPi || a == -halfPi)
		return 0.0f;
	if (a >= 0.0f)
		a = halfPi - a;
	else
		a = a + halfPi;
	return sndxSasSinPoly(a);
}

/* 0x810a75d2 */
float sndxSasExpf(float x)
{
	if (x < 0.0f) {
		float ax = -x;
		float sum = 1.0f + ax;
		float p = ax;
		float fact = 1.0f;
		int i;
		for (i = 2; i < 15; i++) {
			p *= ax;
			fact *= (float)i;
			sum += (1.0f / fact) * p;
		}
		return 1.0f / sum;
	}
	if (x < 1.0f) {
		float sum = 1.0f + x;
		float p = x;
		float fact = 1.0f;
		int i;
		for (i = 2; i < 15; i++) {
			p *= x;
			fact *= (float)i;
			sum += (1.0f / fact) * p;
		}
		return sum;
	}
	{
		int n = (int)x;
		float intPart = 1.0f;
		float frac = x - (float)n;
		float sum = 1.0f + frac;
		float p = frac;
		float fact = 1.0f;
		int i;
		for (i = 1; i <= n; i++)
			intPart *= 2.7182817f;
		for (i = 2; i < 15; i++) {
			p *= frac;
			fact *= (float)i;
			sum += (1.0f / fact) * p;
		}
		return intPart * sum;
	}
}

static const float g_sndxDbIntTable[289] = {
	6.309600308895824e-08f, 7.079499653173116e-08f, 7.943300062152048e-08f, 8.912500248925426e-08f,
	1.0000000116860974e-07f, 1.1220200235584343e-07f, 1.2589299558385392e-07f, 1.412540058254308e-07f,
	1.5848900147830136e-07f, 1.7782799943688588e-07f, 1.9952599927819392e-07f, 2.2387199294371385e-07f,
	2.511889931611222e-07f, 2.8183799827274925e-07f, 3.162280108881532e-07f, 3.5481301097206597e-07f,
	3.9810700513953634e-07f, 4.466839982342208e-07f, 5.011870030102727e-07f, 5.623409720101336e-07f,
	6.309570039775281e-07f, 7.079460146997008e-07f, 7.943280024846899e-07f, 8.912509770198085e-07f,
	9.999999974752427e-07f, 1.1220180340387742e-06f, 1.2589249536176794e-06f, 1.4125380403129384e-06f,
	1.5848929706407944e-06f, 1.7782790564524475e-06f, 1.9952619823015993e-06f, 2.2387209810403874e-06f,
	2.511885895728483e-06f, 2.81838310911553e-06f, 3.1622780625184532e-06f, 3.5481339182297233e-06f,
	3.9810720409150235e-06f, 4.46683588961605e-06f, 5.011871962778969e-06f, 5.6234130170196295e-06f,
	6.309573109319899e-06f, 7.0794581006339286e-06f, 7.943282071209978e-06f, 8.912508747016545e-06f,
	9.999999747378752e-06f, 1.1220185115234926e-05f, 1.2589253856276628e-05f, 1.4125374946161173e-05f,
	1.58489328896394e-05f, 1.778279329300858e-05f, 1.9952622096752748e-05f, 2.2387210265151225e-05f,
	2.511886486900039e-05f, 2.8183829272165895e-05f, 3.162277789670043e-05f, 3.548133827280253e-05f,
	3.981071859016083e-05f, 4.46683588961605e-05f, 5.0118724175263196e-05f, 5.62341338081751e-05f,
	6.30957365501672e-05f, 7.079458009684458e-05f, 7.943282253108919e-05f, 8.912509656511247e-05f,
	9.999999747378752e-05f, 0.00011220184387639165f, 0.0001258925476577133f, 0.00014125375309959054f,
	0.00015848931798245758f, 0.00017782794020604342f, 0.0001995262282434851f, 0.00022387212084140629f,
	0.0002511886414140463f, 0.00028183829272165895f, 0.0003162277571391314f, 0.0003548133827280253f,
	0.0003981071640737355f, 0.00044668358168564737f, 0.0005011872272007167f, 0.000562341301701963f,
	0.000630957365501672f, 0.0007079457864165306f, 0.0007943282253108919f, 0.0008912509656511247f,
	0.0010000000474974513f, 0.0011220184387639165f, 0.001258925418369472f, 0.0014125375309959054f,
	0.0015848932089284062f, 0.0017782794311642647f, 0.00199526222422719f, 0.0022387211211025715f,
	0.002511886414140463f, 0.0028183830436319113f, 0.003162277629598975f, 0.003548133885487914f,
	0.003981071524322033f, 0.004466835875064135f, 0.005011872388422489f, 0.005623413249850273f,
	0.0063095735386013985f, 0.007079457864165306f, 0.007943281903862953f, 0.008912509307265282f,
	0.009999999776482582f, 0.011220184154808521f, 0.012589254416525364f, 0.01412537507712841f,
	0.015848932787775993f, 0.017782794311642647f, 0.019952623173594475f, 0.02238721214234829f,
	0.025118865072727203f, 0.02818382903933525f, 0.03162277489900589f, 0.03548133745789528f,
	0.03981071710586548f, 0.04466835781931877f, 0.05011872202157974f, 0.05623413249850273f,
	0.06309573352336884f, 0.07079457491636276f, 0.07943282276391983f, 0.08912509679794312f,
	0.10000000149011612f, 0.11220184713602066f, 0.1258925348520279f, 0.1412537544965744f,
	0.15848931670188904f, 0.17782793939113617f, 0.19952623546123505f, 0.223872110247612f,
	0.25118863582611084f, 0.2818382978439331f, 0.3162277638912201f, 0.3548133969306946f,
	0.3981071710586548f, 0.4466835856437683f, 0.5011872053146362f, 0.5623413324356079f,
	0.6309573650360107f, 0.7079457640647888f, 0.7943282127380371f, 0.8912509083747864f,
	1.0f, 1.1220184564590454f, 1.258925437927246f, 1.4125375747680664f,
	1.5848932266235352f, 1.778279423713684f, 1.9952622652053833f, 2.2387211322784424f,
	2.5118863582611084f, 2.818382978439331f, 3.1622776985168457f, 3.5481338500976562f,
	3.981071710586548f, 4.466835975646973f, 5.011872291564941f, 5.6234130859375f,
	6.309573650360107f, 7.079457759857178f, 7.943282127380371f, 8.912508964538574f,
	10.0f, 11.220184326171875f, 12.589254379272461f, 14.125375747680664f,
	15.848932266235352f, 17.782794952392578f, 19.95262336730957f, 22.387210845947266f,
	25.118864059448242f, 28.18383026123047f, 31.62277603149414f, 35.48133850097656f,
	39.81071853637695f, 44.668357849121094f, 50.11872482299805f, 56.234130859375f,
	63.095733642578125f, 70.7945785522461f, 79.43282318115234f, 89.12509155273438f,
	100.0f, 112.20184326171875f, 125.89253997802734f, 141.25375366210938f,
	158.48931884765625f, 177.82794189453125f, 199.52622985839844f, 223.8721160888672f,
	251.1886444091797f, 281.8382873535156f, 316.2277526855469f, 354.8133850097656f,
	398.107177734375f, 446.68359375f, 501.1872253417969f, 562.34130859375f,
	630.9573364257812f, 707.94580078125f, 794.3282470703125f, 891.2509155273438f,
	1000.0f, 1122.0184326171875f, 1258.9254150390625f, 1412.53759765625f,
	1584.8931884765625f, 1778.2794189453125f, 1995.2623291015625f, 2238.72119140625f,
	2511.886474609375f, 2818.3828125f, 3162.277587890625f, 3548.1337890625f,
	3981.07177734375f, 4466.8359375f, 5011.87255859375f, 5623.4130859375f,
	6309.5732421875f, 7079.4580078125f, 7943.2822265625f, 8912.509765625f,
	10000.0f, 11220.1845703125f, 12589.25390625f, 14125.375f,
	15848.931640625f, 17782.794921875f, 19952.623046875f, 22387.2109375f,
	25118.865234375f, 28183.830078125f, 31622.77734375f, 35481.33984375f,
	39810.71875f, 44668.359375f, 50118.72265625f, 56234.1328125f,
	63095.734375f, 70794.578125f, 79432.8203125f, 89125.09375f,
	100000.0f, 112201.84375f, 125892.5390625f, 141253.75f,
	158489.3125f, 177827.9375f, 199526.234375f, 223872.109375f,
	251188.640625f, 281838.28125f, 316227.78125f, 354813.375f,
	398107.15625f, 446683.59375f, 501187.21875f, 562341.3125f,
	630957.375f, 707945.8125f, 794328.25f, 891250.9375f,
	1000000.0f, 1122018.5f, 1258925.375f, 1412537.5f,
	1584893.25f, 1778279.375f, 1995262.375f, 2238721.25f,
	2511886.5f, 2818383.0f, 3162277.75f, 3548134.0f,
	3981071.75f, 4466836.0f, 5011872.5f, 5623413.5f,
	6309573.5f, 7079458.0f, 7943282.5f, 8912509.0f,
	10000000.0f, 11220185.0f, 12589254.0f, 14125375.0f,
	15848932.0f,
};

static const float g_sndxDbFracTable[128] = {
	1.0f, 1.0008999109268188f, 1.001800537109375f, 1.002701997756958f,
	1.0036042928695679f, 1.0045074224472046f, 1.0054112672805786f, 1.0063159465789795f,
	1.0072215795516968f, 1.0081279277801514f, 1.0090349912643433f, 1.0099430084228516f,
	1.0108518600463867f, 1.0117614269256592f, 1.0126718282699585f, 1.0135831832885742f,
	1.0144952535629272f, 1.0154081583023071f, 1.0163217782974243f, 1.017236351966858f,
	1.0181517601013184f, 1.0190678834915161f, 1.0199849605560303f, 1.0209027528762817f,
	1.02182137966156f, 1.0227409601211548f, 1.0236612558364868f, 1.0245823860168457f,
	1.0255043506622314f, 1.026427149772644f, 1.0273507833480835f, 1.0282752513885498f,
	1.029200553894043f, 1.030126690864563f, 1.0310536623001099f, 1.0319814682006836f,
	1.0329099893569946f, 1.033839464187622f, 1.0347697734832764f, 1.0357009172439575f,
	1.0366328954696655f, 1.0375657081604004f, 1.038499355316162f, 1.0394338369369507f,
	1.0403692722320557f, 1.041305422782898f, 1.042242407798767f, 1.0431803464889526f,
	1.0441190004348755f, 1.0450586080551147f, 1.0459989309310913f, 1.0469402074813843f,
	1.047882318496704f, 1.0488252639770508f, 1.0497690439224243f, 1.0507136583328247f,
	1.051659107208252f, 1.0526055097579956f, 1.0535526275634766f, 1.054500699043274f,
	1.0554496049880981f, 1.0563993453979492f, 1.0573499202728271f, 1.0583014488220215f,
	1.0592536926269531f, 1.0602068901062012f, 1.061160922050476f, 1.0621157884597778f,
	1.063071608543396f, 1.0640281438827515f, 1.0649856328964233f, 1.065943956375122f,
	1.0669031143188477f, 1.0678632259368896f, 1.0688241720199585f, 1.0697859525680542f,
	1.0707485675811768f, 1.0717121362686157f, 1.072676420211792f, 1.0736416578292847f,
	1.0746078491210938f, 1.0755748748779297f, 1.076542615890503f, 1.0775114297866821f,
	1.0784809589385986f, 1.0794514417648315f, 1.0804228782653809f, 1.0813950300216675f,
	1.0823681354522705f, 1.0833420753479004f, 1.0843169689178467f, 1.0852926969528198f,
	1.0862692594528198f, 1.0872467756271362f, 1.0882251262664795f, 1.0892043113708496f,
	1.0901844501495361f, 1.091165542602539f, 1.0921473503112793f, 1.093130111694336f,
	1.094113826751709f, 1.0950983762741089f, 1.0960837602615356f, 1.0970700979232788f,
	1.0980572700500488f, 1.0990453958511353f, 1.1000343561172485f, 1.1010242700576782f,
	1.1020150184631348f, 1.1030066013336182f, 1.103999137878418f, 1.1049926280975342f,
	1.1059869527816772f, 1.1069821119308472f, 1.107978343963623f, 1.1089752912521362f,
	1.1099731922149658f, 1.1109720468521118f, 1.1119717359542847f, 1.112972378730774f,
	1.11397385597229f, 1.1149762868881226f, 1.115979552268982f, 1.1169837713241577f,
	1.11798894405365f, 1.118994951248169f, 1.1200019121170044f, 1.1210097074508667f,
};


/* 0x810a76c0 */
float sndxCalcDbToLinear(float db, float minDb)
{
	float clamped;
	float shifted;
	int idx;
	int fracIdx;

	if (db == 0.0f)
		return 1.0f;
	if (db <= minDb)
		return 0.0f;
	clamped = (db > -144.0f) ? db : -144.0f;
	if (clamped > 144.0f)
		clamped = 144.0f;
	shifted = clamped + 144.0f;
	idx = (int)shifted;
	fracIdx = (int)((shifted - (float)idx) * 128.0f);
	return g_sndxDbIntTable[idx] * g_sndxDbFracTable[fracIdx];
}

/* 0x810a776c */
int sndxSasEngineJobQueueInit(void *query, int numJobs, SndxSasEngineCtx **outCtx)
{
	SndxSasEngineCtx *ctx = (SndxSasEngineCtx *)sndxSasQueryAlloc(query, 12u, 1u);
	SndxSasEngineTask **tasks =
		(SndxSasEngineTask **)sndxSasQueryAlloc(query, (unsigned int)numJobs * 4u, 1u);

	if (ctx != NULL) {
		ctx->m_tasks = tasks;
		ctx->m_capacity = (unsigned int)numJobs;
		ctx->m_count = 0;
	}
	if (outCtx != NULL)
		*outCtx = ctx;
	return 0;
}

/* 0x810a77a2 */
int sndxSasEngineJobQueueTerm(void *engineCtx)
{
	return (engineCtx != NULL) ? 0 : -4;
}

/* 0x810a5608 */
int sndxSasBussCreate(void *query, const char *params, SndxSasBussObject **outBuss)
{
	int numGrains = 256;
	int numChannels = 2;
	int numBusses = 1;
	int alignSize = 16;
	int numBussBuffers = 1;
	char bussIdMap[132];
	void **buffers;
	unsigned int total;
	SndxSasBussObject *buss;

	sndxSasParseGetInt(params, "numGrains", 256, &numGrains);
	if ((unsigned int)numGrains < 32u)
		numGrains = 32;
	else if ((unsigned int)numGrains > 2048u)
		numGrains = 2048;
	numGrains = (int)sndxSasAlignPow2((unsigned int)numGrains);

	sndxSasParseGetInt(params, "numChannels", 2, &numChannels);
	if ((unsigned int)numChannels < 2u)
		numChannels = 2;
	else if ((unsigned int)numChannels > 8u)
		numChannels = 8;

	sndxSasParseGetInt(params, "numBusses", 1, &numBusses);
	if ((unsigned int)numBusses < 1u)
		numBusses = 1;
	else if ((unsigned int)numBusses > 128u)
		numBusses = 128;

	sndxSasParseGetStr(params, "bussIdMap", "", bussIdMap, 129);

	sndxSasParseGetInt(params, "bussBufferAlignSize", 16, &alignSize);
	if ((unsigned int)alignSize <= 16u)
		alignSize = 16;
	alignSize = (int)sndxSasAlignPow2((unsigned int)alignSize);

	total = (unsigned int)numBusses * (unsigned int)numChannels;
	buffers = (void **)sndxSasQueryAlloc(query, total * 4u, 1u);

	if (bussIdMap[0] != '\0') {
		unsigned int i;
		for (i = 0; i < total; i++) {
			char c = bussIdMap[i / (unsigned int)numChannels];
			if (c == '\0')
				break;
			if (c == '1') {
				void *buf = sndxSasArenaAllocAligned(
					query, (unsigned int)numGrains * 4u,
					(unsigned int)alignSize, 1);
				if (buffers != NULL)
					buffers[i] = buf;
			}
		}
	} else {
		unsigned int i;
		sndxSasParseGetInt(params, "numBussBuffers", numBusses, &numBussBuffers);
		if ((unsigned int)numBussBuffers < 1u)
			numBussBuffers = 1;
		else if ((unsigned int)numBussBuffers > (unsigned int)numBusses)
			numBussBuffers = numBusses;
		for (i = 0; i < (unsigned int)numBussBuffers * (unsigned int)numChannels; i++) {
			void *buf = sndxSasArenaAllocAligned(
				query, (unsigned int)numGrains * 4u,
				(unsigned int)alignSize, 1);
			if (buffers != NULL)
				buffers[i] = buf;
		}
	}

	buss = (SndxSasBussObject *)sndxSasArenaAllocAligned(
		query, sizeof(SndxSasBussObject), 16u, 1);
	if (buss != NULL) {
		buss->m_self = buss;
		buss->m_magic = 0x81000000u;
		buss->m_numBusses = (uint8_t)numBusses;
		buss->m_numChannels = (uint8_t)numChannels;
		buss->m_numGrains = (uint16_t)numGrains;
		buss->m_buffers = buffers;
		buss->m_outGrains = (uint16_t)numGrains;
		buss->m_outChannels = (uint8_t)numChannels;
		buss->m_outBusses = (uint8_t)numBusses;
		buss->m_outBuffers = buffers;
		sndxSasLwLockInit(&buss->m_lock, "SceSasAsBussBuffer");
	}
	if (outBuss != NULL)
		*outBuss = buss;
	return 0;
}

/* 0x810a5866 */
int sndxSasBussDestroy(SndxSasBussObject *buss)
{
	sndxSasLwLockTerm(&buss->m_lock);
	return 0;
}

/* 0x810a588a */
int sndxSasBussLockParam(SndxSasBussObject *buss, unsigned int paramId, void **outParam)
{
	unsigned int spinCount = 0;
	unsigned int cur;
	unsigned int got;

	if ((paramId >> 16) != 0x8100u)
		return -4;

	*outParam = &buss->m_numBusses;
	sndxSasLwLockEnter(&buss->m_lock);

	do {
		for (cur = buss->m_paramLock; (cur & 1u) != 0u; cur = buss->m_paramLock) {
			if (spinCount > 0x80u)
				sceKernelDelayThread(1000);
			else if (spinCount > 0x40u)
				sceKernelDelayThread(500);
			else if (spinCount > 0x20u)
				sceKernelDelayThread(199);
			else if (spinCount > 0x10u)
				sceKernelDelayThread(100);
			spinCount++;
		}
		got = __ldrex(&buss->m_paramLock);
	} while (got != cur || __strex(cur | 1u, &buss->m_paramLock) != 0);

	return 0;
}

/* 0x810a594e */
int sndxSasBussUnlockParam(SndxSasBussObject *buss, unsigned int paramId)
{
	unsigned int cur;
	unsigned int got;

	if ((paramId >> 16) != 0x8100u)
		return -4;

	sndxSasLwLockLeave(&buss->m_lock);

	do {
		cur = buss->m_paramDirty;
		do {
			got = __ldrex(&buss->m_paramDirty);
		} while (got == cur && __strex(cur | 1u, &buss->m_paramDirty) != 0);
	} while (got != cur);

	do {
		cur = buss->m_paramLock;
		if ((cur & 1u) == 0u)
			return -7;
		do {
			got = __ldrex(&buss->m_paramLock);
		} while (got == cur && __strex(cur & ~1u, &buss->m_paramLock) != 0);
	} while (got != cur);

	return 0;
}

/* 0x810a5bb8 */
int sndxSasCoreCreate(void *query, const char *params, SndxSasCoreObject **outCore)
{
	int fs = 48000;
	int numGrains = 256;
	int numChannels = 2;
	int outputSampleSize = 2;
	int numRacks = 64;
	int numJobs = 64;
	SndxSasCoreObject *core;
	void **racks;
	SndxSasEngineCtx *engineCtx = NULL;
	int ret;

	sndxSasParseGetInt(params, "fs", 48000, &fs);
	sndxSasParseGetInt(params, "numGrains", 256, &numGrains);
	sndxSasParseGetInt(params, "numChannels", 2, &numChannels);
	sndxSasParseGetInt(params, "outputSampleSize", 2, &outputSampleSize);
	sndxSasParseGetInt(params, "numRacks", 64, &numRacks);
	sndxSasParseGetInt(params, "numJobs", numRacks, &numJobs);

	core = (SndxSasCoreObject *)sndxSasArenaAllocAligned(
		query, sizeof(SndxSasCoreObject), 16u, 1);
	if (core != NULL) {
		core->m_sampleRate = (uint32_t)fs;
		core->m_grainSize = (uint16_t)numGrains;
		core->m_channels = (uint8_t)numChannels;
		core->m_sampleBytes = (uint8_t)outputSampleSize;
	}

	racks = (void **)sndxSasQueryAlloc(query, (unsigned int)numRacks * 4u, 1u);
	if (core != NULL) {
		core->m_selfA = core;
		core->m_bussParamToken = 0;
		core->m_bussRack = NULL;
		core->m_selfB = core;
		core->m_one74 = 1;
		core->m_racks = racks;
		core->m_rackCapacity = (uint16_t)numRacks;
		core->m_rackCount = 0;
	}

	ret = sndxSasEngineJobQueueInit(query, numJobs, &engineCtx);
	if (ret < 0)
		return ret;

	if (core != NULL) {
		core->m_engineCtx = engineCtx;
		sndxSasLwLockInit(&core->m_renderLock, "SceSasAsCoreRender");
		sndxSasLwLockInit(&core->m_updateLock, "SceSasAsCoreUpdate");
	}
	if (outCore != NULL)
		*outCore = core;
	return 0;
}

/* 0x810a5d00 */
int sndxSasCoreDestroy(SndxSasCoreObject *core)
{
	sndxSasEngineJobQueueTerm(core->m_engineCtx);
	sndxSasLwLockTerm(&core->m_updateLock);
	sndxSasLwLockTerm(&core->m_renderLock);
	return 0;
}

/* 0x810a5d46 */
int sndxSasCoreUnlinkChild(SndxSasCoreObject *core, void *child)
{
	unsigned int i;
	unsigned int count;

	sndxSasLwLockEnter(&core->m_renderLock);
	count = core->m_rackCount;
	if (core->m_bussRack == child)
		core->m_bussRack = NULL;
	for (i = 0; i < count; i++) {
		if (core->m_racks[i] == child)
			core->m_racks[i] = NULL;
	}
	sndxSasLwLockLeave(&core->m_renderLock);
	return 0;
}

/* 0x810a5db0 */
int sndxSasCoreLockParam(SndxSasCoreObject *core, int paramId, void **outParam)
{
	switch (paramId) {
	case 0:
		*outParam = &core->m_bussRack;
		break;
	case 1:
		*outParam = &core->m_racks;
		break;
	default:
		return -9;
	}

	sndxSasLwLockEnter(&core->m_renderLock);
	return 0;
}

/* 0x810a5df2 */
int sndxSasCoreUnlockParam(SndxSasCoreObject *core, int paramId)
{
	switch (paramId) {
	case 0:
	case 1:
		break;
	default:
		return -9;
	}

	sndxSasLwLockLeave(&core->m_renderLock);
	return 0;
}

/* 0x810a5e2c */
void *sndxSasCopyMem(void *dst, const void *src, unsigned int size)
{
	uintptr_t d = (uintptr_t)dst;
	uintptr_t s = (uintptr_t)src;

	if ((d & 1u) == 0u && (s & 1u) == 0u && (size & 7u) == 0u) {
		const uint64_t *qsrc = (const uint64_t *)src;
		uint64_t *qdst = (uint64_t *)dst;
		unsigned int n = size >> 3;
		size = n;
		while (n != 0u) {
			*qdst++ = *qsrc++;
			n--;
		}
	}
	if (((d | s | size) & 3u) == 0u) {
		const uint32_t *wsrc = (const uint32_t *)src;
		uint32_t *wdst = (uint32_t *)dst;
		unsigned int n = size >> 2;
		while (n != 0u) {
			*wdst++ = *wsrc++;
			n--;
		}
	} else if (((d | s | size) & 1u) == 0u) {
		const uint16_t *hsrc = (const uint16_t *)src;
		uint16_t *hdst = (uint16_t *)dst;
		unsigned int n = size >> 1;
		while (n != 0u) {
			*hdst++ = *hsrc++;
			n--;
		}
	} else {
		const uint8_t *bsrc = (const uint8_t *)src;
		uint8_t *bdst = (uint8_t *)dst;
		while (size != 0u) {
			*bdst++ = *bsrc++;
			size--;
		}
	}
	return dst;
}

/* 0x810a5f4a */
int sndxSasAtoi(const char *str)
{
	const char *p = str;
	int sign = 1;
	int val = 0;

	while (*p == ' ' || *p == '\t')
		p++;
	if (*p == '-') {
		sign = -1;
		p++;
	} else if (*p == '+') {
		p++;
	}
	while (*p >= '0' && *p <= '9') {
		val = val * 10 + (*p - '0');
		p++;
	}
	return sign * val;
}

/* 0x810a5fb0 */
float sndxSasAtof(const char *str)
{
	const char *p = str;
	float sign = 1.0f;
	float val = 0.0f;

	while (*p == ' ' || *p == '\t')
		p++;
	if (*p == '-') {
		sign = -1.0f;
		p++;
	} else if (*p == '+') {
		p++;
	}
	while ((*p >= '0' && *p <= '9') || *p == '.') {
		if (*p == '.') {
			float scale = 0.1f;
			p++;
			while (*p >= '0' && *p <= '9') {
				val += (float)(*p - '0') * scale;
				scale *= 0.1f;
				p++;
			}
			break;
		}
		val = (float)(*p - '0') + val * 10.0f;
		p++;
	}
	return sign * val;
}

static inline const char *sndxSasStrChr(const char *s, char c)
{
	while (*s != '\0') {
		if (*s == c)
			return s;
		s++;
	}
	return NULL;
}

/* 0x810a6062 */
const char *sndxSasParseCsvToken(const char *src, char *dst, unsigned int dstSize,
				 const char *delims, const char *trimChars)
{
	const char *p = src;
	char *out = dst;

	if (delims == NULL)
		delims = ",";
	if (trimChars == NULL)
		trimChars = " \t";

	while (*p != '\0' && sndxSasStrChr(trimChars, *p) != NULL)
		p++;

	if (dst != NULL) {
		while (*p != '\0' && sndxSasStrChr(delims, *p) == NULL && dstSize >= 2u) {
			*out++ = *p++;
			dstSize--;
		}
	}

	while (*p != '\0' && sndxSasStrChr(delims, *p) == NULL)
		p++;

	if (out != NULL) {
		while (out != dst && sndxSasStrChr(trimChars, out[-1]) != NULL)
			out--;
		*out = '\0';
	}

	if (*p != '\0' && sndxSasStrChr(delims, *p) != NULL)
		p++;

	while (*p != '\0' && sndxSasStrChr(trimChars, *p) != NULL)
		p++;

	return p;
}

/* 0x810a61fe */
int sndxVsnFormatInt64(char *dst, int base, char flags, int unused, long long value)
{
	char *start = dst;
	char *p = dst;
	unsigned long long uval;
	(void)unused;

	if ((flags & 8) != 0) {
		if (value < 0) {
			*p++ = '-';
			uval = (unsigned long long)(-value);
		} else {
			if ((flags & 4) != 0)
				*p++ = '+';
			uval = (unsigned long long)value;
		}
	} else {
		uval = (unsigned long long)value;
	}

	switch (base) {
	case 16: {
		char alpha = ((flags & 0x10) != 0) ? 'A' : 'a';
		int nibble = 15;
		while (nibble >= 0 && ((uval >> (nibble * 4)) & 0xFu) == 0u)
			nibble--;
		while (nibble >= 0) {
			unsigned int d = (unsigned int)((uval >> (nibble * 4)) & 0xFu);
			*p++ = (char)((d >= 10u) ? (d + (unsigned int)alpha - 10u) : (d + '0'));
			nibble--;
		}
		break;
	}
	case 10: {
		char tmp[24];
		int count = 0;
		int i;
		while (uval != 0u) {
			tmp[count++] = (char)((uval % 10u) + '0');
			uval /= 10u;
		}
		for (i = count - 1; i >= 0; i--)
			*p++ = tmp[i];
		break;
	}
	case 2: {
		int bit = 63;
		while (bit >= 0 && ((uval >> bit) & 1u) == 0u)
			bit--;
		while (bit >= 0) {
			*p++ = (char)(((uval >> bit) & 1u) + '0');
			bit--;
		}
		break;
	}
	default:
		break;
	}

	if (p == start)
		*p++ = '0';
	*p = '\0';
	return (int)(p - start);
}

/* 0x810a63ca */
unsigned int sndxVsnAppendStr(char *dst, unsigned int pos, unsigned int maxLen, const char *str)
{
	if (str == NULL)
		return sndxVsnAppendStr(dst, pos, maxLen, "(null)");

	while (*str != '\0') {
		if (pos < maxLen)
			dst[pos] = *str;
		pos++;
		str++;
	}
	return pos;
}

/* 0x810a641a */
unsigned int sndxVsnAppendPaddedStr(char *dst, unsigned int pos, unsigned int maxLen,
				    char flags, unsigned int width, const char *str)
{
	unsigned int len = 0;
	const char *p = str;

	while (*p != '\0') {
		len++;
		p++;
	}

	if (len >= width)
		return sndxVsnAppendStr(dst, pos, maxLen, str);

	{
		unsigned int pad = width - len;
		if ((flags & 1) != 0) {
			pos = sndxVsnAppendStr(dst, pos, maxLen, str);
			while (pad != 0u) {
				if (pos < maxLen)
					dst[pos] = ' ';
				pos++;
				pad--;
			}
			return pos;
		}
		if ((flags & 2) != 0) {
			while (pad != 0u) {
				if (pos < maxLen)
					dst[pos] = '0';
				pos++;
				pad--;
			}
		} else {
			while (pad != 0u) {
				if (pos < maxLen)
					dst[pos] = ' ';
				pos++;
				pad--;
			}
		}
		return sndxVsnAppendStr(dst, pos, maxLen, str);
	}
}

typedef struct SndxSasParamSpec {
	const char *m_name;            /* 0x00 */
	uint16_t m_groupId;            /* 0x04 */
	uint16_t m_type;               /* 0x06 */
	uint16_t m_offset;             /* 0x08 */
	uint16_t m_elemSize;           /* 0x0A */
	uint16_t m_countOffset;        /* 0x0C */
	uint16_t m_countSize;          /* 0x0E */
	uint16_t m_arrayOffset;        /* 0x10 */
	uint16_t m_stride;             /* 0x12 */
	const char *m_range;           /* 0x14 */
} SndxSasParamSpec;

/* 0x810a42a0 */
int sndxSasIsValidHandle(const SndxSasObject *obj, uint32_t kind)
{
	return obj != NULL && obj->m_magic == SNDX_SAS_MAGIC_HANDLE &&
	       obj->m_kind == kind && obj->m_vtable != NULL;
}

/* 0x810a5242 */
int sndxSasSetParamStr(SndxSasObject *obj, const char *key, const char *value)
{
	const SndxSasParamSpec *spec = (const SndxSasParamSpec *)obj->m_vtable->m_ops[1];
	unsigned int index = 0;
	uint16_t type;
	int intVal = 0;
	float floatVal = 0.0f;
	void *paramBlock = NULL;
	uint8_t *target;
	unsigned int count = 1;
	int ret;

	if (spec == NULL || spec->m_name == NULL)
		return -4;

	for (;;) {
		const char *sp = spec->m_name;
		const char *kp = key;
		while (*sp != '\0' && *kp != '\0' && *sp == *kp) {
			sp++;
			kp++;
		}
		if (*sp == '\0') {
			if (*kp == '\0')
				break;
			if (spec->m_countSize != 0u) {
				unsigned int parsedIdx = 0;
				const char *dp = kp;
				int ok = 1;
				while (*dp != '\0') {
					if (*dp < '0' || *dp > '9') {
						ok = 0;
						break;
					}
					parsedIdx = parsedIdx * 10u + (unsigned int)(*dp - '0');
					dp++;
				}
				if (ok) {
					index = parsedIdx;
					break;
				}
			}
		}
		spec++;
		if (spec->m_name == NULL)
			return -4;
	}

	type = spec->m_type;
	if (type == 0u) {
		const char *cursor = spec->m_range;
		char entryBuf[64];
		char nameBuf[32];
		char valBuf[32];
		int matched = 0;

		for (;;) {
			cursor = sndxSasParseCsvToken(cursor, entryBuf, sizeof(entryBuf), " ", NULL);
			if (*cursor == '\0' && entryBuf[0] == '\0')
				break;
			{
				const char *vp = sndxSasParseCsvToken(entryBuf, nameBuf, sizeof(nameBuf), ":", NULL);
				sndxSasParseCsvToken(vp, valBuf, sizeof(valBuf), NULL, NULL);
			}
			if (sndxSasStrCaseCmp(nameBuf, value) == 0 ||
			    sndxSasStrCaseCmp(valBuf, value) == 0) {
				type = 2u;
				intVal = sndxSasAtoi(valBuf);
				matched = 1;
				break;
			}
		}
		if (!matched)
			return -4;
	} else if (type <= 2u) {
		intVal = sndxSasAtoi(value);
		if (spec->m_range != NULL) {
			char loBuf[32];
			char hiBuf[32];
			const char *rp = sndxSasParseCsvToken(spec->m_range, loBuf, sizeof(loBuf), "~", NULL);
			sndxSasParseCsvToken(rp, hiBuf, sizeof(hiBuf), "", NULL);
			{
				int lo = sndxSasAtoi(loBuf);
				int hi = sndxSasAtoi(hiBuf);
				if (intVal < lo)
					intVal = lo;
				else if (intVal > hi)
					intVal = hi;
			}
		}
	} else if (type == 3u) {
		floatVal = sndxSasAtof(value);
		if (spec->m_range != NULL) {
			char loBuf[32];
			char hiBuf[32];
			const char *rp = sndxSasParseCsvToken(spec->m_range, loBuf, sizeof(loBuf), "~", NULL);
			sndxSasParseCsvToken(rp, hiBuf, sizeof(hiBuf), "", NULL);
			{
				float lo = sndxSasAtof(loBuf);
				float hi = sndxSasAtof(hiBuf);
				if (floatVal < lo)
					floatVal = lo;
				else if (floatVal > hi)
					floatVal = hi;
			}
		}
	} else {
		return -1;
	}

	ret = obj->m_lockParam(obj, (unsigned int)spec->m_groupId << 16, &paramBlock);
	if (ret != 0)
		return ret;

	if (spec->m_countSize == 0u) {
		target = (uint8_t *)paramBlock + spec->m_offset;
		count = 1u;
	} else {
		uint8_t *base = *(uint8_t **)((uint8_t *)paramBlock + spec->m_arrayOffset);
		target = base + (unsigned int)spec->m_stride * index + spec->m_offset;
		if (spec->m_countSize == 1u)
			count = *((uint8_t *)paramBlock + spec->m_countOffset);
		else if (spec->m_countSize == 2u)
			count = *(uint16_t *)((uint8_t *)paramBlock + spec->m_countOffset);
		else if (spec->m_countSize == 4u)
			count = *(uint32_t *)((uint8_t *)paramBlock + spec->m_countOffset);
		else
			count = 0u;
	}

	if (index >= count) {
		ret = -4;
	} else {
		if (type == 1u || type == 2u) {
			if (spec->m_elemSize == 1u)
				*(uint8_t *)target = (uint8_t)intVal;
			else if (spec->m_elemSize == 2u)
				*(uint16_t *)target = (uint16_t)intVal;
			else if (spec->m_elemSize == 4u)
				*(int *)target = intVal;
		} else if (type == 3u) {
			*(float *)target = floatVal;
		}
		ret = 0;
	}
	obj->m_unlockParam(obj, (uint32_t)spec->m_groupId << 16);
	return ret;
}

/* 0x810a64ec */
unsigned int sndxSasVsnprintf(char *dst, unsigned int size, const char *fmt, va_list args)
{
	const char *p = fmt;
	unsigned int pos = 0;

	if (dst != NULL && size != 0u)
		dst[size - 1u] = '\0';

	while (*p != '\0') {
		char ch = *p++;
		if (ch != '%') {
			if (pos < size)
				dst[pos] = ch;
			pos++;
			continue;
		}

		char flags = 0;
		unsigned int width = 0;
		unsigned int precision = 6u;
		int isLongLong = 0;
		long long intVal = 0;
		double dblVal = 0.0;
		const char *strVal = NULL;
		char numBuf[64];

		ch = *p;
		if (ch == '-') {
			flags |= 1;
			ch = *++p;
		}
		if (ch == '+') {
			flags |= 4;
			ch = *++p;
		}
		if (ch == '0') {
			flags |= 2;
			ch = *++p;
		}
		while (ch >= '0' && ch <= '9') {
			width = width * 10u + (unsigned int)(ch - '0');
			ch = *++p;
		}
		if (ch == '.') {
			precision = 0u;
			ch = *++p;
			while (ch >= '0' && ch <= '9') {
				precision = precision * 10u + (unsigned int)(ch - '0');
				ch = *++p;
			}
		}
		if (ch == 'l') {
			ch = *++p;
			if (ch == 'l') {
				isLongLong = 1;
				ch = *++p;
			}
		}
		p++;

		if (ch == '\0') {
			if (pos < size)
				dst[pos] = '%';
			pos++;
			break;
		}
		switch (ch) {
		case 'c':
			intVal = va_arg(args, int);
			if (pos < size)
				dst[pos] = (char)intVal;
			pos++;
			break;
		case 'b':
			intVal = isLongLong ? va_arg(args, long long) : (long long)va_arg(args, unsigned int);
			sndxVsnFormatInt64(numBuf, 2, flags, 0, intVal);
			pos = sndxVsnAppendPaddedStr(dst, pos, size, flags, width, numBuf);
			break;
		case 'd':
			intVal = isLongLong ? va_arg(args, long long) : (long long)va_arg(args, int);
			sndxVsnFormatInt64(numBuf, 10, (char)(flags | 8), 0, intVal);
			pos = sndxVsnAppendPaddedStr(dst, pos, size, flags, width, numBuf);
			break;
		case 'u':
			intVal = isLongLong ? va_arg(args, long long) : (long long)va_arg(args, unsigned int);
			sndxVsnFormatInt64(numBuf, 10, flags, 0, intVal);
			pos = sndxVsnAppendPaddedStr(dst, pos, size, flags, width, numBuf);
			break;
		case 'x':
			intVal = isLongLong ? va_arg(args, long long) : (long long)va_arg(args, unsigned int);
			sndxVsnFormatInt64(numBuf, 16, flags, 0, intVal);
			pos = sndxVsnAppendPaddedStr(dst, pos, size, flags, width, numBuf);
			break;
		case 'X':
			intVal = isLongLong ? va_arg(args, long long) : (long long)va_arg(args, unsigned int);
			sndxVsnFormatInt64(numBuf, 16, (char)(flags | 0x10), 0, intVal);
			pos = sndxVsnAppendPaddedStr(dst, pos, size, flags, width, numBuf);
			break;
		case 'p':
		case 'P':
			strVal = (const char *)va_arg(args, void *);
			sndxVsnFormatInt64(numBuf, 16, flags, 0, (long long)(uintptr_t)strVal);
			pos = sndxVsnAppendPaddedStr(dst, pos, size, flags, width, numBuf);
			break;
		case 's':
			strVal = va_arg(args, const char *);
			pos = sndxVsnAppendPaddedStr(dst, pos, size, flags, width, strVal);
			break;
		case 'f': {
			char *out = numBuf;
			long long whole;
			double frac;
			unsigned int i;

			dblVal = va_arg(args, double);
			if (dblVal < 0.0) {
				dblVal = -dblVal;
				*out++ = '-';
			}
			whole = (long long)dblVal;
			out += sndxVsnFormatInt64(out, 10, (char)(flags | 8), 0, whole);
			*out++ = '.';
			frac = dblVal - (double)whole;
			for (i = 0; i < precision; i++) {
				int digit;
				frac *= 10.0;
				digit = (int)frac;
				*out++ = (char)('0' + digit);
				frac -= (double)digit;
			}
			*out = '\0';
			pos = sndxVsnAppendPaddedStr(dst, pos, size, flags, width, numBuf);
			break;
		}
		default:
			if (pos < size)
				dst[pos] = '%';
			if (pos + 1u < size)
				dst[pos + 1u] = ch;
			pos += 2u;
			break;
		}
	}
	if (pos < size)
		dst[pos] = '\0';
	return pos + 1u;
}

/* ------------------------------------------------------------------------- */
/* Built-in SAS rack / effect vtable registry (0x81239298)                   */
/* ------------------------------------------------------------------------- */

extern int sndxSynthCreate(void *query, const char *params, void **outObj);
extern int sndxSynthLockClear(void *obj);
extern int sndxSynthParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxSynthParamCommit(void *rack, unsigned int id);
extern int sndxSynthSendCommands(void *rack, const unsigned int *cmds, unsigned int count);
extern int sndxSynthGetState(void *rack, unsigned int stateId, void *outBuf);
extern int sndxSynthPrepare(void *rack);
extern int sndxSynthBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxSynthEndFrame(void *rack, void *ctx);

extern int sndxLimiterCreate(void *query, const char *params, void **outObj);
extern int sndxLimiterNoop(void *obj);
extern int sndxLimiterReset(void *rack);
extern int sndxLimiterParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxLimiterSetParam(void *rack, unsigned int id);
extern int sndxLimiterPrepare(void *rack);
extern int sndxLimiterBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxLimiterEndFrame(void *rack, void *ctx);

extern int sndxThruCreate(void *query, const char *params, void **outObj);
extern int sndxThruNoop(void *obj);
extern int sndxThruReset(void *rack);
extern int sndxThruParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxThruParamCommit(void *rack, unsigned int id);
extern int sndxThruPrepare(void *rack);
extern int sndxThruBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxThruEndFrame(void *rack, void *ctx);

extern int sndxGainCreate(void *query, const char *params, void **outObj);
extern int sndxGainNoop(void *obj);
extern int sndxGainReset(void *rack);
extern int sndxGainParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxGainParamCommit(void *rack, unsigned int id);
extern int sndxGainPrepare(void *rack);
extern int sndxGainBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxGainEndFrame(void *rack, void *ctx);

extern int sndxEqCreate(void *query, const char *params, void **outObj);
extern int sndxEqNoop(void *obj);
extern int sndxEqReset(void *rack);
extern int sndxEqParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxEqParamCommit(void *rack, unsigned int id);
extern int sndxEqCommit(void *rack);
extern int sndxEqBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxEqEndFrame(void *rack, void *ctx);

extern int sndxChorusCreate(void *query, const char *params, void **outObj);
extern int sndxChorusNoop(void *obj);
extern int sndxChorusReset(void *rack);
extern int sndxChorusParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxChorusParamCommit(void *rack, unsigned int id);
extern int sndxChorusPrepare(void *rack);
extern int sndxChorusBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxChorusEndFrame(void *rack, void *ctx);

extern int sndxMatrixCreate(void *query, const char *params, void **outObj);
extern int sndxMatrixNoop(void *obj);
extern int sndxMatrixReset(void *rack);
extern int sndxMatrixParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxMatrixParamCommit(void *rack, unsigned int id);
extern int sndxMatrixPrepare(void *rack);
extern int sndxMatrixBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxMatrixEndFrame(void *rack, void *ctx);

extern int sndxCompCreate(void *query, const char *params, void **outObj);
extern int sndxCompNoop(void *obj);
extern int sndxCompReset(void *rack);
extern int sndxCompParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxCompParamCommit(void *rack, unsigned int id);
extern int sndxCompPrepare(void *rack);
extern int sndxCompBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxCompEndFrame(void *rack, void *ctx);

extern int sndxDelayCreate(void *query, const char *params, void **outObj);
extern int sndxDelayNoop(void *obj);
extern int sndxDelayReset(void *rack);
extern int sndxDelayParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxDelayParamCommit(void *rack, unsigned int id);
extern int sndxDelayPrepare(void *rack);
extern int sndxDelayBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxDelayEndFrame(void *rack, void *ctx);

extern int sndxDistCreate(void *query, const char *params, void **outObj);
extern int sndxDistNoop(void *obj);
extern int sndxDistReset(void *rack);
extern int sndxDistParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxDistParamCommit(void *rack, unsigned int id);
extern int sndxDistPrepare(void *rack);
extern int sndxDistBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxDistEndFrame(void *rack, void *ctx);

extern int sndxDecimCreate(void *query, const char *params, void **outObj);
extern int sndxDecimNoop(void *obj);
extern int sndxDecimReset(void *rack);
extern int sndxDecimParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxDecimParamCommit(void *rack, unsigned int id);
extern int sndxDecimPrepare(void *rack);
extern int sndxDecimBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxDecimEndFrame(void *rack, void *ctx);

extern int sndxReverbCreate(void *query, const char *params, void **outObj);
extern int sndxReverbNoop(void *obj);
extern int sndxReverbReset(void *rack);
extern int sndxReverbParamLock(void *rack, unsigned int id, void **outParam);
extern int sndxReverbParamCommit(void *rack, unsigned int id);
extern int sndxReverbPrepare(void *rack);
extern int sndxReverbBeginFrame(void *rack, void *ctx, void *engine);
extern int sndxReverbEndFrame(void *rack, void *ctx);

static SndxSasVtable s_sndxCoreVtable = {
	0x434F5245u, "CORE", { 0x1000u, 0u, 0u },
	(int (*)(void *, const char *, void **))sndxSasCoreCreate,
	(int (*)(void *))sndxSasCoreDestroy,
	(void (*)(void *, void *))sndxSasCoreUnlinkChild,
	NULL,
	(SndxSasLockParamFn)sndxSasCoreLockParam,
	(SndxSasUnlockParamFn)sndxSasCoreUnlockParam,
	NULL, NULL, NULL, NULL, NULL, NULL
};

static SndxSasVtable s_sndxBussVtable = {
	0x42555353u, "BUSS", { 0x1000u, 0u, 0u },
	(int (*)(void *, const char *, void **))sndxSasBussCreate,
	(int (*)(void *))sndxSasBussDestroy,
	NULL, NULL,
	(SndxSasLockParamFn)sndxSasBussLockParam,
	(SndxSasUnlockParamFn)sndxSasBussUnlockParam,
	NULL, NULL, NULL, NULL, NULL, NULL
};

static SndxSasVtable s_sndxSynthVtable = {
	0x5241434Bu, "SYNTH", { 0x1000u, 0u, 0u },
	sndxSynthCreate, sndxSynthLockClear, NULL, NULL,
	sndxSynthParamLock, sndxSynthParamCommit, NULL,
	sndxSynthSendCommands, sndxSynthGetState,
	(void *)sndxSynthPrepare, sndxSynthBeginFrame, sndxSynthEndFrame
};

static SndxSasVtable s_sndxLimiterVtable = {
	0x5241434Bu, "FINAL", { 0x1000u, 0u, 0u },
	sndxLimiterCreate, sndxLimiterNoop, NULL, sndxLimiterReset,
	sndxLimiterParamLock, sndxLimiterSetParam, NULL, NULL, NULL,
	(void *)sndxLimiterPrepare, sndxLimiterBeginFrame, sndxLimiterEndFrame
};

static SndxSasVtable s_sndxThruVtable = {
	0x5241434Bu, "THRU", { 0x1000u, 0u, 0u },
	sndxThruCreate, sndxThruNoop, NULL, sndxThruReset,
	sndxThruParamLock, sndxThruParamCommit, NULL, NULL, NULL,
	(void *)sndxThruPrepare, sndxThruBeginFrame, sndxThruEndFrame
};

static SndxSasVtable s_sndxGainVtable = {
	0x5241434Bu, "AMP", { 0x1000u, 0u, 0u },
	sndxGainCreate, sndxGainNoop, NULL, sndxGainReset,
	sndxGainParamLock, sndxGainParamCommit, NULL, NULL, NULL,
	(void *)sndxGainPrepare, sndxGainBeginFrame, sndxGainEndFrame
};

static SndxSasVtable s_sndxEqVtable = {
	0x5241434Bu, "EQ", { 0x1000u, 0u, 0u },
	sndxEqCreate, sndxEqNoop, NULL, sndxEqReset,
	sndxEqParamLock, sndxEqParamCommit, NULL, NULL, NULL,
	(void *)sndxEqCommit, sndxEqBeginFrame, sndxEqEndFrame
};

static SndxSasVtable s_sndxChorusVtable = {
	0x5241434Bu, "CHORUS", { 0x1000u, 0u, 0u },
	sndxChorusCreate, sndxChorusNoop, NULL, sndxChorusReset,
	sndxChorusParamLock, sndxChorusParamCommit, NULL, NULL, NULL,
	(void *)sndxChorusPrepare, sndxChorusBeginFrame, sndxChorusEndFrame
};

static SndxSasVtable s_sndxMatrixVtable = {
	0x5241434Bu, "CHMIX", { 0x1000u, 0u, 0u },
	sndxMatrixCreate, sndxMatrixNoop, NULL, sndxMatrixReset,
	sndxMatrixParamLock, sndxMatrixParamCommit, NULL, NULL, NULL,
	(void *)sndxMatrixPrepare, sndxMatrixBeginFrame, sndxMatrixEndFrame
};

static SndxSasVtable s_sndxCompVtable = {
	0x5241434Bu, "COMP", { 0x1000u, 0u, 0u },
	sndxCompCreate, sndxCompNoop, NULL, sndxCompReset,
	sndxCompParamLock, sndxCompParamCommit, NULL, NULL, NULL,
	(void *)sndxCompPrepare, sndxCompBeginFrame, sndxCompEndFrame
};

static SndxSasVtable s_sndxDelayVtable = {
	0x5241434Bu, "DELAY", { 0x1000u, 0u, 0u },
	sndxDelayCreate, sndxDelayNoop, NULL, sndxDelayReset,
	sndxDelayParamLock, sndxDelayParamCommit, NULL, NULL, NULL,
	(void *)sndxDelayPrepare, sndxDelayBeginFrame, sndxDelayEndFrame
};

static SndxSasVtable s_sndxDistVtable = {
	0x5241434Bu, "DISTO", { 0x1000u, 0u, 0u },
	sndxDistCreate, sndxDistNoop, NULL, sndxDistReset,
	sndxDistParamLock, sndxDistParamCommit, NULL, NULL, NULL,
	(void *)sndxDistPrepare, sndxDistBeginFrame, sndxDistEndFrame
};

static SndxSasVtable s_sndxDecimVtable = {
	0x5241434Bu, "LOFI", { 0x1000u, 0u, 0u },
	sndxDecimCreate, sndxDecimNoop, NULL, sndxDecimReset,
	sndxDecimParamLock, sndxDecimParamCommit, NULL, NULL, NULL,
	(void *)sndxDecimPrepare, sndxDecimBeginFrame, sndxDecimEndFrame
};

static SndxSasVtable s_sndxReverbVtable = {
	0x5241434Bu, "TVERB", { 0x1000u, 0u, 0u },
	sndxReverbCreate, sndxReverbNoop, NULL, sndxReverbReset,
	sndxReverbParamLock, sndxReverbParamCommit, NULL, NULL, NULL,
	(void *)sndxReverbPrepare, sndxReverbBeginFrame, sndxReverbEndFrame
};

SndxSasVtable *g_sndxSasVtableList[] = {
	&s_sndxCoreVtable,
	&s_sndxBussVtable,
	&s_sndxSynthVtable,
	&s_sndxLimiterVtable,
	&s_sndxThruVtable,
	&s_sndxGainVtable,
	&s_sndxEqVtable,
	&s_sndxChorusVtable,
	&s_sndxMatrixVtable,
	&s_sndxCompVtable,
	&s_sndxDelayVtable,
	&s_sndxDistVtable,
	&s_sndxDecimVtable,
	&s_sndxReverbVtable,
	NULL
};
