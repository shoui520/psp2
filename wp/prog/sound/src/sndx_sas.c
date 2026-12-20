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

typedef struct SndxSasVtable {
	uint32_t m_magic;              /* 0x00 */
	const char *m_name;            /* 0x04 */
	uint32_t m_ops[4];             /* 0x08..0x18 */
	int (*m_destroy)(void *obj);   /* 0x18 */
	void (*m_unlinkChild)(void *parent, void *child); /* 0x1C */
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
	uint32_t m_vtableMeta[2];      /* 0x28..0x30 */
	SndxSasResetFn m_reset;        /* 0x30 */
	SndxSasLockParamFn m_lockParam;/* 0x34 */
	SndxSasUnlockParamFn m_unlockParam; /* 0x38 */
	uint32_t m_extraOps[1];        /* 0x3C */
	SndxSasSendCmdFn m_sendCmd;    /* 0x40 */
	SndxSasGetStatesFn m_getStates;/* 0x44 */
	uint32_t m_footerMeta[3];      /* 0x48..0x54 */
	uint32_t *m_footer;            /* 0x54 */
} SndxSasObject;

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

extern int sndxSasQueryConfigure(void *query, int mode, const char *name,
				 const char *params, int extra);
extern void sndxSasProcessInternal(SndxSasObject *core, void *buffer, int numGrains);
extern unsigned int sndxVsnprintf(char *dst, unsigned int size, const char *fmt, va_list args);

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

int sndxSasProcess(void *sasCore, void *buffer, int numGrains)
{
	SndxSasObject *core = (SndxSasObject *)sasCore;

	if (core == NULL || core->m_magic != SNDX_SAS_MAGIC_HANDLE ||
	    core->m_kind != SNDX_SAS_MAGIC_CORE || core->m_vtable == NULL)
		return -4;
	sndxSasProcessInternal(core, buffer, numGrains);
	return 0;
}
