#include <stddef.h>
#include <stdint.h>

#define SNDX_SAS_MAGIC_HANDLE 0x41534853u
#define SNDX_SAS_MAGIC_CORE   0x434F5245u

typedef int (*SndxSasResetFn)(void *rack);
typedef int (*SndxSasLockParamFn)(void *rack, unsigned int id, void **outParam);
typedef int (*SndxSasUnlockParamFn)(void *rack, uint32_t token);
typedef int (*SndxSasGetStatesFn)(void *sys, unsigned int paramId, void *outStates);

typedef struct SndxSasObject {
	uint32_t m_magic;              /* 0x00 */
	uint32_t m_kind;               /* 0x04 */
	uint32_t m_activeHandle;       /* 0x08 */
	uint32_t m_meta[3];            /* 0x0C..0x18 */
	int m_refCount;                /* 0x18 */
	uint32_t m_vtableMeta[5];      /* 0x1C..0x30 */
	SndxSasResetFn m_reset;        /* 0x30 */
	SndxSasLockParamFn m_lockParam;/* 0x34 */
	SndxSasUnlockParamFn m_unlockParam; /* 0x38 */
	uint32_t m_extraOps[2];        /* 0x3C..0x44 */
	SndxSasGetStatesFn m_getStates;/* 0x44 */
} SndxSasObject;

typedef struct SndxSasRackListParam {
	void **m_racks;                /* 0x00 */
	uint16_t m_count;              /* 0x04 */
	uint16_t m_capacity;           /* 0x06 */
} SndxSasRackListParam;

typedef struct SndxSasParamBlockHeader {
	SndxSasObject *m_owner;
	uint32_t m_token;
} SndxSasParamBlockHeader;

extern void sndxSasQueryInit(void *query, int flags);
extern int sndxSasQueryConfigure(void *query, int mode, const char *name,
				 const char *params, int extra);
extern unsigned int sndxSasQueryGetNeededSize(void *query);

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
	    core->m_kind != SNDX_SAS_MAGIC_CORE || core->m_activeHandle == 0)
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
	    core->m_kind != SNDX_SAS_MAGIC_CORE || core->m_activeHandle == 0)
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
