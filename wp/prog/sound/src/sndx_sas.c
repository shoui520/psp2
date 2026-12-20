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

extern unsigned int sndxVsnprintf(char *dst, unsigned int size, const char *fmt, va_list args);
extern SndxSasVtable *g_sndxSasVtableList[];
extern int sceKernelWaitSema(SceUID semaid, int signal, SceUInt *timeout);
extern int sceKernelSignalSema(SceUID semaid, int signalCount);

static int sndxSasDefaultReset(void *rack) { (void)rack; return 0; }
static int sndxSasDefaultLockParam(void *rack, unsigned int id, void **outParam)
{ (void)rack; (void)id; (void)outParam; return -4; }
static int sndxSasDefaultUnlockParam(void *rack, uint32_t token)
{ (void)rack; (void)token; return -4; }
extern int sndxSasDefaultFlush(void *rack);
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
		unsigned int got;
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
			sndxVsnprintf(buf, sizeof(buf), fmt, args);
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

void *sndxSasQueryInit(void *queryPtr, int flags)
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

unsigned int sndxSasQueryGetNeededSize(void *queryPtr)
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
	uint8_t query[32];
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
	uint8_t m_hasSema;             /* 0x78 */
	uint8_t m_semaPad[7];          /* 0x79..0x7F */
	SceUID m_sema;                 /* 0x80 */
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

	if (buss != NULL && buss->m_hasSema != 0)
		sceKernelWaitSema(buss->m_sema, 1, NULL);
	return 0;
}

/* 0x810a55ec */
int sndxSasBussEndMix(void *bussRack)
{
	SndxSasBussHeader *buss = (SndxSasBussHeader *)bussRack;

	if (buss != NULL && buss->m_hasSema != 0)
		sceKernelSignalSema(buss->m_sema, 1);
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
void *sndxSasQueryAlloc(void *query, unsigned int size, unsigned int zero)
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
	char *dst;

	if (query == NULL)
		return NULL;
	while (str[len] != '\0')
		len++;
	dst = (char *)sndxSasArenaAllocAligned(query, len + 1u, 1u, 0);
	if (dst != NULL && len + 1u != 0u && str != NULL) {
		unsigned int i;
		for (i = 0; i < len; i++)
			dst[i] = str[i];
		dst[len] = '\0';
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
			obj->m_opFlush = vt->m_opFlush ? vt->m_opFlush : (void *)sndxSasDefaultFlush;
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

int sndxSasDefaultFlush(void *rack)
{
	(void)rack;
	return -4;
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
