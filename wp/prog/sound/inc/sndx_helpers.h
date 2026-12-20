#ifndef SNDX_HELPERS_H
#define SNDX_HELPERS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SndxArena {
	uint8_t *m_base;
	uint8_t *m_cursor;
	unsigned int m_used;
	unsigned int m_maxAlign;
} SndxArena;

typedef struct SndxParamNode {
	struct SndxParamNode *m_next;
	const char *m_name;
	const char *m_value;
	int m_refCount;
} SndxParamNode;

typedef struct SndxParamList {
	SndxParamNode *m_head;
} SndxParamList;

SndxArena *sndxArenaInit(SndxArena *arena, void *buffer);
void *sndxArenaAllocAligned(SndxArena *arena, unsigned int size, unsigned int align,
			    unsigned char zero);
void *sndxArenaAlloc(SndxArena *arena, unsigned int size, unsigned char zero);
char *sndxArenaStrdup(SndxArena *arena, const char *str);
void *sndxArenaBase(const SndxArena *arena);
unsigned int sndxArenaAlignedDiff(const SndxArena *arena, unsigned int base);
unsigned int sndxArenaTotalSize(const SndxArena *arena);
int sndxParseParams(SndxArena *arena, const char *text, SndxParamList **outList);
int sndxMeasureParamsSize(const char *text, unsigned int *outSize);
int sndxParseParamsIntoBuffer(const char *text, void *buffer, unsigned int expectedSize,
			      SndxParamList **outList);
int sndxParamGetIntRequired(const SndxParamList *list, const char *name, int defaultVal, int *out);
int sndxParamGetInt(const SndxParamList *list, const char *name, int defaultVal, int *out);
int sndxParamGetString(const SndxParamList *list, const char *name, const char *defaultVal,
		       char *out, int outSize);
int sndxParamCheckUnknown(const SndxParamList *list);

extern int sceKernelDelayThread(unsigned int usec);

static inline void sndxSpinLockU32(unsigned int *lockPtr)
{
	unsigned int tries = 0;
	unsigned int got;

	for (;;) {
		do {
			got = __ldrex(lockPtr);
		} while (got == 0 && __strex(1u, lockPtr) != 0);
		if (got == 0)
			break;
		if (tries > 0x80u)
			sceKernelDelayThread(1000);
		else if (tries > 0x40u)
			sceKernelDelayThread(500);
		else if (tries > 0x20u)
			sceKernelDelayThread(199);
		else if (tries > 0x10u)
			sceKernelDelayThread(100);
		++tries;
	}
}

static inline void sndxSpinUnlockU32(unsigned int *lockPtr)
{
	unsigned int got;

	do {
		do {
			got = __ldrex(lockPtr);
		} while (got == 1u && __strex(0u, lockPtr) != 0);
	} while (got != 1u);
}

#ifdef __cplusplus
}
#endif

#endif
