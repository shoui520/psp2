#ifndef SNDX_RESOURCE_H
#define SNDX_RESOURCE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SndxResourceNode {
	struct SndxResourceNode *m_next;
	struct SndxResourceNode *m_prev;
	struct SndxResource *m_owner;
} SndxResourceNode;

typedef struct SndxResourceAliasNode {
	struct SndxResourceAliasNode *m_head;
	struct SndxResource *m_tail;
} SndxResourceAliasNode;

typedef struct SndxResource {
	int m_handle;                          /* 0x000 */
	unsigned int m_generation;             /* 0x004 */
	unsigned int m_refCount;               /* 0x008 */
	int m_lockWord;                        /* 0x00C */
	SndxResourceNode m_listNode;           /* 0x010 (12B) */
	unsigned int m_flags;                  /* 0x01C */
	unsigned int m_state;                  /* 0x020 */
	char m_name[28];                       /* 0x024 */
	const void *m_bussFxSection;           /* 0x040 */
	uint8_t m_sectionTable[0x64 - 0x44];   /* 0x044 */
	uint8_t m_digest[16];                  /* 0x064 */
	uint8_t m_sectionData[0xA8 - 0x74];    /* 0x074 */
	struct SndxResource *m_aliasTarget;    /* 0x0A8 */
	unsigned int m_aliasLinkState;         /* 0x0AC */
	SndxResourceAliasNode m_aliasNode;     /* 0x0B0 (8B) */
	int m_activeVoiceCount;                /* 0x0B8 */
	unsigned int m_voiceStateFlags;        /* 0x0BC */
	void *m_userData;                      /* 0x0C0 */
	unsigned int m_userSize;               /* 0x0C4 */
	uint8_t m_extraData[0x208 - 0xC8];     /* 0x0C8 */
	void *m_copyBuffer;                    /* 0x208 */
} __attribute__((aligned(16))) SndxResource;

typedef struct SndxResourceManager {
	unsigned int m_nextId;                 /* 0x00 */
	int m_namedCount;                      /* 0x04 */
	unsigned int m_listLock;               /* 0x08 */
	SndxResourceNode m_usedList;           /* 0x0C (12B) */
	SndxResourceNode m_freeList;           /* 0x18 (12B) */
	unsigned int m_handleBase;             /* 0x24 */
	unsigned int m_handleEnd;              /* 0x28 */
	unsigned int m_handleMask;             /* 0x2C */
	unsigned int m_genShift;               /* 0x30 */
	SndxResource *m_pool;                  /* 0x34 */
	unsigned int m_poolCount;              /* 0x38 */
} SndxResourceManager;

typedef struct SndxResourceHandleLayout {
	unsigned int m_indexBits;
	unsigned int m_nextBase;
} SndxResourceHandleLayout;

extern SndxResourceManager *g_sndxResourceMgr;

int sndxResourceAcquire(int handle, SndxResource **outRes);
int sndxResourceAddRef(SndxResource *res);
int sndxResourceRelease(SndxResource *res);
int sndxResourceLock(SndxResource *res);
int sndxResourceUnlock(SndxResource *res);
int sndxResourceGetBussFxSetup(SndxResource *res, void *outParam, unsigned int *outSize);
int sndxResourceFindBussFxPatch(SndxResource *res, const char *name);
int sndxResourceGetBussFxPatch(SndxResource *res, unsigned int index, void *outPatch,
			       unsigned int *outSize);
int wpSndxRegisterResource(void *data, const char *name, unsigned long long size, unsigned int flags);
int sceSndxResourceUnregister(int handle, void **outData, unsigned int *outSize);

#ifdef __cplusplus
}
#endif

#endif
