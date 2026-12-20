#ifndef SNDX_SYSTEM_H
#define SNDX_SYSTEM_H

#include <kernel.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SndxMutex {
	uint8_t m_created;
	uint8_t m_alignGap[7];
	SceKernelLwMutexWork m_work;
} SndxMutex;

typedef struct SndxLinkedList {
	void *m_head;
	void *m_tail;
	unsigned int m_count;
} SndxLinkedList;

typedef struct SndxRandomGenNode {
	uint16_t m_next;
	uint16_t m_prev;
	uint32_t m_owner;
	uint32_t m_state[6];
} SndxRandomGenNode;

typedef struct SndxSystemState {
	SndxMutex m_updateMutex;       /* 0x000 (40B) */
	int m_ownerThreadId;           /* 0x028 */
	int m_ownerLockDepth;          /* 0x02C */
	SndxMutex m_flushMutex;        /* 0x030 (40B) */
	SndxMutex m_taskPrepareMutex;  /* 0x058 (40B) */
	SndxMutex m_taskPostMutex;     /* 0x080 (40B) */
	SndxMutex m_renderMutex;       /* 0x0A8 (40B) */
	SndxLinkedList m_taskLists[2]; /* 0x0D0 (24B) */
	int m_randomSeed;              /* 0x0E8 */
	int m_globalVars[32];          /* 0x0EC */
	int m_outputMode;              /* 0x16C */
	int m_outputReady;             /* 0x170 */
	int m_speakerLayout[15];       /* 0x174 */
	int16_t m_speakerAngles[16][9];/* 0x1B0 (288B) */
	uint8_t m_sortedSpeakers[16][160]; /* 0x2D0 (2560B) */
	unsigned int m_speakerCounts[16];  /* 0xCD0 (64B) */
	int m_updatePhase;             /* 0xD10 */
	int m_updateAlign;             /* 0xD14 */
	unsigned long long m_frameCount; /* 0xD18 */
	float m_totalTime;             /* 0xD20 */
	float m_prepareTime;           /* 0xD24 */
	float m_processTime;           /* 0xD28 */
	int m_renderPhase;             /* 0xD2C */
	unsigned long long m_renderFrameCount; /* 0xD30 */
	float m_renderLoadTime;        /* 0xD38 */
	unsigned int m_randomListLock; /* 0xD3C */
	uint8_t m_tailState[0xD60 - 0xD40];
	SndxRandomGenNode *m_randomGens; /* 0xD60 */
	unsigned int m_randomGenCount;   /* 0xD64 */
} SndxSystemState;

extern SndxSystemState *g_sndxSystemCtx;
extern int g_sndxApiCounter;
extern unsigned int g_sndxApiFlags;
extern int g_sndxLogErrState;
extern int g_sndxLogState;

void *sndxSystemAlloc(unsigned int size, unsigned char zero);
void sndxSystemFree(void *ptr);
void sndxLockSystem(void);
void sndxUnlockSystem(void);
int sndxSystemGetAllocFuncs(void *(**outAlloc)(size_t), void (**outFree)(void *));
int sceSndxSetOutputMode(int mode);
int sceSndxUpdate(float deltaTime);
int sceSndxInit(const char *params);
int sceSndxSetRandomSeed(unsigned int seed);
int sceSndxSetGlobalVariable(unsigned int index, int value);

#ifdef __cplusplus
}
#endif

#endif
