#include "sndx_system.h"

#include <kernel.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

typedef struct SndxsFileNode {
	struct SndxsFileNode *m_next;
	struct SndxsFileNode *m_prev;
	struct SndxsFileInstance *m_owner;
} SndxsFileNode;

typedef struct SndxsStreamSegment {
	unsigned long long m_offset;
	unsigned long long m_length;
	unsigned int m_loopCount;
	unsigned int m_flags;
} SndxsStreamSegment;

typedef struct SndxsFileInstance {
	int m_handle;                /* 0x000 */
	int m_generation;            /* 0x004 */
	unsigned int m_index;        /* 0x008 */
	int m_lockWord;              /* 0x00C */
	SndxsFileNode m_node;        /* 0x010 (12B) */
	unsigned int m_ringLock;     /* 0x01C */
	char m_path[1024];           /* 0x020 */
	int m_openResult;            /* 0x420 */
	int m_openResultHi;          /* 0x424 */
	unsigned long long m_fileSize; /* 0x428 */
	unsigned int m_openFlags;    /* 0x430 */
	uint8_t m_instanceType;      /* 0x434 */
	uint8_t m_queueId;           /* 0x435 */
	uint8_t m_priority;          /* 0x436 */
	uint8_t m_ioMode;            /* 0x437 */
	uint8_t m_active;            /* 0x438 */
	uint8_t m_activeAlign[7];
	int m_pendingOps;            /* 0x440 */
	int m_pendingAlign;          /* 0x444 */
	int m_opStatus;              /* 0x448 */
	int m_opAlign;               /* 0x44C */
	uint8_t m_eventCreated;      /* 0x450 */
	uint8_t m_eventAlign[3];
	SceUID m_eventFlag;          /* 0x454 */
	uint8_t *m_ringBuf;          /* 0x458 */
	unsigned int m_ringSize;     /* 0x45C */
	unsigned int m_ringThreshold;/* 0x460 */
	float m_ringRatio;           /* 0x464 */
	unsigned int m_ringWritePos; /* 0x468 */
	unsigned int m_ringReadPos;  /* 0x46C */
	unsigned int m_ringAvailable;/* 0x470 */
	unsigned int m_streamQueued; /* 0x474 */
	unsigned int m_streamSubmitted; /* 0x478 */
	SndxsStreamSegment *m_segments; /* 0x47C */
	unsigned int m_segCap;       /* 0x480 */
	uint8_t m_segReserved;       /* 0x484 */
	uint8_t m_segIndex;          /* 0x485 */
	uint8_t m_segLoopDone;       /* 0x486 */
	uint8_t m_segCount;          /* 0x487 */
	unsigned long long m_segOffset; /* 0x488 */
} SndxsFileInstance;

typedef struct SndxsFileManager {
	unsigned int m_handleBase;   /* 0x00 */
	unsigned int m_handleEnd;    /* 0x04 */
	unsigned int m_handleMask;   /* 0x08 */
	unsigned int m_genShift;     /* 0x0C */
	unsigned int m_listLock;     /* 0x10 */
	SndxsFileNode m_usedList;    /* 0x14 (12B) */
	SndxsFileNode m_freeList;    /* 0x20 (12B) */
	SndxsFileInstance *m_pool;   /* 0x2C */
	unsigned int m_poolCount;    /* 0x30 */
	unsigned int m_maxSegments;  /* 0x34 */
	unsigned int m_tailMeta[2];  /* 0x38 */
} SndxsFileManager;

typedef struct SndxsFileIoRequest {
	uint8_t m_op;                /* 0x00 */
	uint8_t m_ioMode;            /* 0x01 */
	uint8_t m_headerAlign[2];
	char *m_path;                /* 0x04 */
	int m_fileFd;                /* 0x08 */
	int m_flags;                 /* 0x0C */
	uint8_t *m_statBuf;          /* 0x10 */
	uint8_t *m_ioBuf;            /* 0x14 */
	void *m_buf;                 /* 0x18 */
	unsigned int m_size;         /* 0x1C */
	unsigned int m_offset;       /* 0x20 */
	unsigned int m_extraA;       /* 0x24 */
	unsigned int m_extraB;       /* 0x28 */
	int *m_statusOut;            /* 0x2C */
} SndxsFileIoRequest;

SndxsFileManager g_sndxsFileMgr;

extern unsigned int g_sndxsApiFlags;
extern void sndxMemZero(void *dst, unsigned int size);
extern void sndxStrCopyN(char *dst, unsigned int size, const char *src);
extern int sndxSnprintf(char *dst, unsigned int size, const char *fmt, ...);
extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);
extern unsigned int sndxsGetQueueCount(void);
extern int sndxsQueuePush(unsigned int priority, unsigned int queueId,
			  const SndxsFileIoRequest *req, SndxsFileInstance *inst, void *callback);
extern void sndxsIoCompleteCallback(SndxsFileInstance *inst,
				    const SndxsFileIoRequest *req, int result);

int sndxsInstanceTerm(void)
{
	sndxMemZero(&g_sndxsFileMgr, sizeof(g_sndxsFileMgr));
	return 0;
}

int sndxsInstanceLogLocal(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxsApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(1, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

static void sndxsInstanceDecRef(SndxsFileInstance *inst)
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

static void sndxsMgrSpinLock(void)
{
	unsigned int *lockPtr = &g_sndxsFileMgr.m_listLock;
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

static void sndxsMgrSpinUnlock(void)
{
	unsigned int *lockPtr = &g_sndxsFileMgr.m_listLock;
	unsigned int got;

	do {
		do {
			got = __ldrex(lockPtr);
		} while (got == 1u && __strex(0u, lockPtr) != 0);
	} while (got != 1u);
}

SndxsFileInstance *sndxsInstanceAcquire(int handle, const char *funcName)
{
	unsigned int masked = (unsigned int)handle & g_sndxsFileMgr.m_handleMask;
	unsigned int index;
	SndxsFileInstance *inst;
	unsigned int *lockPtr;
	int cur;
	unsigned int got;

	if (g_sndxsFileMgr.m_handleBase > masked || masked > g_sndxsFileMgr.m_handleEnd ||
	    (int)(masked - g_sndxsFileMgr.m_handleBase) < 0) {
		if (funcName != NULL)
			sndxsInstanceLogLocal(
				-9, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
				293, "sceSndxsFile%s() unknown handle (%d)\n", funcName, handle);
		return NULL;
	}
	index = masked - g_sndxsFileMgr.m_handleBase;
	inst = &g_sndxsFileMgr.m_pool[index];
	lockPtr = (unsigned int *)&inst->m_lockWord;
	do {
		cur = inst->m_lockWord;
		if (cur < 0)
			return NULL;
		do {
			got = __ldrex(lockPtr);
		} while (got == (unsigned int)cur && __strex(cur + 1, lockPtr) != 0);
	} while (got != (unsigned int)cur);
	if (inst->m_handle != handle || inst->m_active == 0) {
		sndxsInstanceDecRef(inst);
		return NULL;
	}
	return inst;
}

__attribute__((noinline)) int sndxsInstanceDispatch(SndxsFileInstance *inst, int op, void *buf,
						  unsigned int size, unsigned int offset,
						  unsigned int extraA, unsigned int extraB,
						  int flags)
{
	unsigned int *pendPtr = (unsigned int *)&inst->m_pendingOps;
	int cur;
	unsigned int next;
	unsigned int got;
	SndxsFileIoRequest req;

	do {
		cur = inst->m_pendingOps;
		if (cur < 0)
			return sndxsInstanceLogLocal(
				-9, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
				833, "Invalid file handle (%X)\n", inst->m_handle);
		next = (unsigned int)(cur + 1);
		if (op == 1)
			next |= 0x80000000u;
		do {
			got = __ldrex(pendPtr);
		} while (got == (unsigned int)cur && __strex(next, pendPtr) != 0);
	} while (got != (unsigned int)cur);

	req.m_op = (uint8_t)op;
	req.m_ioMode = inst->m_ioMode;
	req.m_path = inst->m_path;
	req.m_fileFd = (int)inst->m_openFlags;
	req.m_flags = flags;
	req.m_statBuf = (uint8_t *)&inst->m_openResult;
	req.m_ioBuf = (uint8_t *)&inst->m_fileSize;
	req.m_buf = buf;
	req.m_size = size;
	req.m_offset = offset;
	req.m_extraA = extraA;
	req.m_extraB = extraB;
	req.m_statusOut = &inst->m_opStatus;
	return sndxsQueuePush(inst->m_priority, inst->m_queueId, &req, inst,
			      (void *)sndxsIoCompleteCallback);
}

static void sndxsSpinLockU32(unsigned int *lockPtr);
static void sndxsSpinUnlockU32(unsigned int *lockPtr);

void sndxsIoCompleteCallback(SndxsFileInstance *inst, const SndxsFileIoRequest *req, int result)
{
	int handle = inst->m_handle;
	unsigned int *pendPtr = (unsigned int *)&inst->m_pendingOps;
	int cur;
	unsigned int got;

	sndxsInstanceAcquire(handle, NULL);
	do {
		cur = inst->m_pendingOps;
		do {
			got = __ldrex(pendPtr);
		} while (got == (unsigned int)cur &&
			 __strex(((unsigned int)cur & 0x80000000u) |
				 (((unsigned int)cur & 0x7FFFFFFFu) - 1u),
				 pendPtr) != 0);
	} while (got != (unsigned int)cur);

	if (result < 0)
		inst->m_pendingAlign = result;

	if (req->m_op == 3u) {
		sndxsSpinLockU32(&inst->m_ringLock);
		inst->m_streamQueued += req->m_extraA;
		inst->m_streamSubmitted -= req->m_extraA;
		inst->m_ringAvailable += req->m_extraA;
		sndxsSpinUnlockU32(&inst->m_ringLock);
	}

	sceKernelSetEventFlag(inst->m_eventFlag, 1u);
	sndxsInstanceDecRef(inst);
	if ((req->m_flags & 0x100) != 0 && (req->m_op == 1u || req->m_op == 8u))
		sndxsInstanceRelease(handle);
}

__attribute__((noinline)) int sndxsInstanceWaitEvent(int handle, unsigned char block)
{
	int pending;

	do {
		SndxsFileInstance *inst = sndxsInstanceAcquire(handle, NULL);
		if (inst == NULL)
			return 0;
		pending = 0;
		if (((unsigned int)inst->m_pendingOps & 0xFFFFFFu) != 0) {
			pending = 1;
			if (block != 0) {
				SceUInt timeout = 1000000u;
				sceKernelWaitEventFlag(inst->m_eventFlag, 1u, 2u, NULL, &timeout);
			}
		}
		sndxsInstanceDecRef(inst);
	} while (pending != 0 && block != 0);
	return pending;
}

int sndxsInstanceRelease(int handle)
{
	SndxsFileInstance *inst = sndxsInstanceAcquire(handle, NULL);
	unsigned int *lockPtr;
	int cur;
	unsigned int got;
	int claimed = 0;

	if (inst == NULL)
		return -9;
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
	sndxsInstanceDecRef(inst);
	if (claimed == 0)
		return -7;

	while (((unsigned int)inst->m_lockWord & 0x7FFFFFFFu) != 0) {
		sceKernelSetEventFlag(inst->m_eventFlag, 1u);
		sceKernelDelayThread(1000);
	}
	if (inst->m_eventCreated != 0) {
		sceKernelDeleteEventFlag(inst->m_eventFlag);
		inst->m_eventFlag = -1;
	}
	inst->m_eventCreated = 0;
	inst->m_active = 0;

	sndxsMgrSpinLock();
	{
		SndxsFileNode *node = &inst->m_node;
		if (node->m_next != node) {
			node->m_next->m_prev = node->m_prev;
			node->m_prev->m_next = node->m_next;
		}
		node->m_next = g_sndxsFileMgr.m_freeList.m_next;
		node->m_prev = &g_sndxsFileMgr.m_freeList;
		g_sndxsFileMgr.m_freeList.m_next->m_prev = node;
		g_sndxsFileMgr.m_freeList.m_next = node;
	}
	sndxsMgrSpinUnlock();
	return 0;
}

static void sndxsSpinLockU32(unsigned int *lockPtr)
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

static void sndxsSpinUnlockU32(unsigned int *lockPtr)
{
	unsigned int got;

	do {
		do {
			got = __ldrex(lockPtr);
		} while (got == 1u && __strex(0u, lockPtr) != 0);
	} while (got != 1u);
}

int sndxsInstanceSubmitOp(int handle, int op, void *buf, unsigned int size, unsigned int offset,
			  unsigned int extraA, unsigned int extraB, unsigned int flags,
			  const char *name)
{
	SndxsFileInstance *inst = sndxsInstanceAcquire(handle, name);
	int ret = 0;
	unsigned int effFlags = flags;

	if (inst == NULL)
		return -9;

	if (inst->m_instanceType == 0) {
		switch (op) {
		case 0:
		case 1:
		case 2:
		case 4:
		case 5:
		case 6:
			ret = sndxsInstanceDispatch(inst, op, buf, size, offset, extraA, extraB,
						    (int)flags);
			break;
		case 3:
			sndxsSpinLockU32(&inst->m_ringLock);
			if (inst->m_ringBuf != NULL && inst->m_segCount != 0 &&
			    (inst->m_streamQueued - inst->m_streamSubmitted) <=
				    inst->m_ringThreshold) {
				unsigned long long fileSize = inst->m_fileSize;
				SndxsStreamSegment *seg = &inst->m_segments[inst->m_segIndex];
				unsigned long long startOff =
					(seg->m_offset < fileSize) ? seg->m_offset : fileSize;
				unsigned long long segLen =
					(seg->m_length != 0 &&
					 seg->m_length < (fileSize - startOff))
						? seg->m_length
						: (fileSize - startOff);
				unsigned long long curPos = inst->m_segOffset;
				unsigned int availA = inst->m_ringSize - inst->m_streamQueued -
						      inst->m_streamSubmitted;
				unsigned int availB = inst->m_ringSize - inst->m_ringWritePos;
				unsigned int space = (availB > availA) ? availA : availB;
				unsigned long long rem = segLen - curPos;
				unsigned int toRead =
					((unsigned long long)space < rem) ? space : (unsigned int)rem;

				effFlags = 256u;
				if (toRead != 0) {
					unsigned long long readOff = startOff + curPos;
					ret = sndxsInstanceDispatch(
						inst, op,
						(void *)(uintptr_t)(unsigned int)readOff,
						(unsigned int)(readOff >> 32),
						(uintptr_t)(inst->m_ringBuf + inst->m_ringWritePos),
						toRead, extraB, 256);
					if (ret >= 0) {
						unsigned long long nextPos = curPos + toRead;
						inst->m_segOffset = nextPos;
						inst->m_ringWritePos =
							(inst->m_ringWritePos + toRead) %
							inst->m_ringSize;
						inst->m_streamSubmitted += toRead;
						if (segLen <= nextPos) {
							if (seg->m_loopCount != 0) {
								inst->m_segLoopDone++;
								if (seg->m_loopCount <=
								    inst->m_segLoopDone) {
									inst->m_segIndex =
										(uint8_t)(((unsigned int)inst->m_segIndex + 1u) %
											  g_sndxsFileMgr.m_maxSegments);
									inst->m_segCount--;
									inst->m_segLoopDone = 0;
								}
							}
							inst->m_segOffset = 0;
						}
						ret = (int)toRead;
					}
				}
			}
			sndxsSpinUnlockU32(&inst->m_ringLock);
			break;
		case 9:
			ret = sndxsInstanceLogLocal(
				-14, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
				986, "Invalid operation (sceSndxsFile%s)\n", name);
			break;
		default:
			ret = sndxsInstanceLogLocal(
				-7, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
				989, "Unknown file opration (%d)\n", op);
			break;
		}
	} else if (inst->m_instanceType == 1) {
		switch (op) {
		case 0:
			ret = sndxsInstanceDispatch(inst, 7, buf, size, offset, extraA, extraB,
						    (int)flags);
			break;
		case 1:
			ret = sndxsInstanceDispatch(inst, 8, buf, size, offset, extraA, extraB,
						    (int)flags);
			break;
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
			ret = sndxsInstanceLogLocal(
				-14, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
				1016, "Invalid operation (sceSndxsFile%s)\n", name);
			break;
		case 9:
			ret = sndxsInstanceDispatch(inst, op, buf, size, offset, extraA, extraB,
						    (int)flags);
			break;
		default:
			ret = sndxsInstanceLogLocal(
				-7, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
				1019, "Unknown file opration (%d)\n", op);
			break;
		}
	} else {
		ret = sndxsInstanceLogLocal(
			-1, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
			1025, "Unknown file instance type (%d)\n", inst->m_instanceType);
	}

	if (ret >= 0 && (effFlags & 0x100u) == 0) {
		ret = sndxsInstanceWaitEvent(handle, 1);
		if (ret >= 0 && (op == 1 || op == 8)) {
			sndxsInstanceDecRef(inst);
			return sndxsInstanceRelease(handle);
		}
	}
	sndxsInstanceDecRef(inst);
	return ret;
}

static inline void sndxsCleanupFailedOpen(SndxsFileInstance *inst)
{
	unsigned int *lockPtr = (unsigned int *)&inst->m_lockWord;
	int cur;
	unsigned int got;
	SndxsFileNode *node = &inst->m_node;

	if (inst->m_eventCreated != 0) {
		sceKernelDeleteEventFlag(inst->m_eventFlag);
		inst->m_eventFlag = -1;
	}
	inst->m_eventCreated = 0;
	inst->m_active = 0;
	do {
		cur = inst->m_lockWord;
		if (cur < 0)
			break;
		do {
			got = __ldrex(lockPtr);
		} while (got == (unsigned int)cur &&
			 __strex((unsigned int)cur | 0x80000000u, lockPtr) != 0);
	} while (got != (unsigned int)cur);

	sndxsMgrSpinLock();
	if (node->m_next != node) {
		node->m_next->m_prev = node->m_prev;
		node->m_prev->m_next = node->m_next;
		node->m_prev = node;
		node->m_next = node;
	}
	node->m_next = g_sndxsFileMgr.m_freeList.m_next;
	node->m_prev = &g_sndxsFileMgr.m_freeList;
	g_sndxsFileMgr.m_freeList.m_next->m_prev = node;
	g_sndxsFileMgr.m_freeList.m_next = node;
	sndxsMgrSpinUnlock();
}

int sndxsInstanceOpenInternal(const char *path, unsigned int flags)
{
	unsigned int queueId = flags >> 24;
	unsigned int prio = (flags >> 20) & 0xFu;
	SndxsFileInstance *inst = NULL;
	SndxsFileNode *node;
	char eventName[32];
	int handle;
	int ret;

	if (sndxsGetQueueCount() <= queueId)
		return sndxsInstanceLogLocal(
			-7, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
			353, "Invalid file queue ID (%d)\n", queueId);

	sndxsMgrSpinLock();
	inst = g_sndxsFileMgr.m_freeList.m_owner;
	if (inst != NULL) {
		node = &inst->m_node;
		if (node->m_next != node) {
			node->m_next->m_prev = node->m_prev;
			node->m_prev->m_next = node->m_next;
			node->m_prev = node;
			node->m_next = node;
		}
	}
	sndxsMgrSpinUnlock();

	if (inst == NULL)
		return sndxsInstanceLogLocal(
			-4, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
			366, "Empty file instance (%s,%X)\n", path, flags);

	sndxStrCopyN(inst->m_path, sizeof(inst->m_path), path);
	inst->m_openResult = 0;
	inst->m_openFlags = flags;
	inst->m_fileSize = 0;
	inst->m_instanceType = (uint8_t)((flags & 0x10u) != 0);
	inst->m_active = 1;
	inst->m_queueId = 1;
	inst->m_priority = (uint8_t)queueId;
	inst->m_ioMode = (uint8_t)prio;
	inst->m_pendingOps = 0;
	inst->m_openResultHi = 0;
	inst->m_opStatus = 0;
	inst->m_ringBuf = NULL;
	inst->m_ringSize = 0;
	inst->m_ringThreshold = 0;
	inst->m_ringRatio = 0.5f;
	inst->m_ringWritePos = 0;
	inst->m_ringReadPos = 0;
	inst->m_ringAvailable = 0;
	inst->m_streamQueued = 0;
	inst->m_streamSubmitted = 0;
	inst->m_segReserved = 0;
	inst->m_segIndex = 0;
	inst->m_segLoopDone = 0;
	inst->m_segCount = 0;
	inst->m_segOffset = 0;

	inst->m_generation += 1;
	handle = (int)((inst->m_index + g_sndxsFileMgr.m_handleBase) |
		       (((unsigned int)inst->m_generation << g_sndxsFileMgr.m_genShift) >> 1));
	inst->m_handle = handle;
	inst->m_lockWord = 0;

	sndxSnprintf(eventName, sizeof(eventName), "sndx_event_flag_%X\n", handle);
	ret = sceKernelCreateEventFlag(eventName, 0x1000u, 0, NULL);
	inst->m_eventFlag = ret;
	if (ret < 0) {
		sndxsInstanceLogLocal(
			ret, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
			418, "Failed to create event flags\n");
		sndxsCleanupFailedOpen(inst);
		return ret;
	}
	inst->m_eventCreated = 1;

	ret = sndxsInstanceSubmitOp(handle, 0, NULL, 0, 0, 0, 0, flags, "Open");
	if (ret < 0 || ((flags & 0x100u) == 0 && (ret = inst->m_openResult) < 0)) {
		sndxsCleanupFailedOpen(inst);
		return ret;
	}

	node = &inst->m_node;
	sndxsMgrSpinLock();
	if (node->m_next != node) {
		node->m_next->m_prev = node->m_prev;
		node->m_prev->m_next = node->m_next;
		node->m_prev = node;
		node->m_next = node;
	}
	node->m_next = g_sndxsFileMgr.m_usedList.m_next;
	node->m_prev = &g_sndxsFileMgr.m_usedList;
	g_sndxsFileMgr.m_usedList.m_next->m_prev = node;
	g_sndxsFileMgr.m_usedList.m_next = node;
	sndxsMgrSpinUnlock();
	return handle;
}

int sndxsRequestOpen(const char *path, unsigned int flags)
{
	return sndxsInstanceOpenInternal(path, flags);
}

int sndxsRequestClose(int handle, unsigned int flags)
{
	return sndxsInstanceSubmitOp(handle, 1, NULL, 0, 0, 0, 0, flags, "Close");
}

int sndxsRequestWait(int handle, unsigned char block)
{
	return sndxsInstanceWaitEvent(handle, block);
}

int sndxsRequestRead(int handle, void *buf, unsigned int size, unsigned int offset,
		     unsigned int extraA, unsigned int extraB, unsigned int flags)
{
	if ((flags & 0xFFFFE0FFu) != 0)
		return -7;
	return sndxsInstanceSubmitOp(handle, 2, buf, size, offset, extraA, extraB, flags, "Read");
}

extern int sndxParamGetInt(const void *params, const char *key, int defaultVal, int *outVal);
extern void *sndxArenaBase(void *arena);
extern void *sndxArenaAlloc(void *arena, unsigned int size, unsigned int align);

int sndxsInstanceInit(void *arena, const void *params, unsigned int *handleRange)
{
	int maxHandles = 0;
	int maxRegions = 0;
	SndxsFileInstance *pool;
	SndxsStreamSegment *segs;
	int i;

	sndxParamGetInt(params, "maxFileHandles", 128, &maxHandles);
	if (maxHandles < 1)
		maxHandles = 1;
	else if (maxHandles > 1024)
		maxHandles = 1024;

	sndxParamGetInt(params, "maxFileStreamRegions", 8, &maxRegions);
	if (maxHandles < 1)
		maxRegions = 1;
	else if (maxHandles > 127)
		maxRegions = 127;
	else
		maxRegions = maxHandles;

	if (sndxArenaBase(arena) != NULL)
		sndxMemZero(&g_sndxsFileMgr, sizeof(g_sndxsFileMgr));

	pool = (SndxsFileInstance *)sndxArenaAlloc(arena, (unsigned int)maxHandles * sizeof(SndxsFileInstance), 1u);
	segs = (SndxsStreamSegment *)sndxArenaAlloc(arena, (unsigned int)(maxRegions * maxHandles) * sizeof(SndxsStreamSegment), 1u);
	if (pool != NULL) {
		g_sndxsFileMgr.m_listLock = 0;
		g_sndxsFileMgr.m_usedList.m_next = &g_sndxsFileMgr.m_usedList;
		g_sndxsFileMgr.m_usedList.m_prev = &g_sndxsFileMgr.m_usedList;
		g_sndxsFileMgr.m_usedList.m_owner = NULL;
		g_sndxsFileMgr.m_handleBase = handleRange[1];
		g_sndxsFileMgr.m_handleEnd = handleRange[1] + (unsigned int)maxHandles;
		g_sndxsFileMgr.m_handleMask = (1u << handleRange[0]) - 1u;
		g_sndxsFileMgr.m_genShift = handleRange[0] + 1u;
		g_sndxsFileMgr.m_freeList.m_next = &g_sndxsFileMgr.m_freeList;
		g_sndxsFileMgr.m_freeList.m_prev = &g_sndxsFileMgr.m_freeList;
		g_sndxsFileMgr.m_freeList.m_owner = NULL;

		for (i = 0; i < maxHandles; i++) {
			SndxsFileInstance *inst = &pool[i];
			SndxsFileNode *head;

			inst->m_handle = -1;
			inst->m_generation = 0;
			inst->m_index = (unsigned int)i;
			inst->m_lockWord = (int)0x80000000u;
			inst->m_node.m_owner = inst;
			head = g_sndxsFileMgr.m_freeList.m_next;
			inst->m_node.m_next = head;
			inst->m_node.m_prev = &g_sndxsFileMgr.m_freeList;
			head->m_prev = &inst->m_node;
			g_sndxsFileMgr.m_freeList.m_next = &inst->m_node;
			inst->m_segments = &segs[maxRegions];
		}

		g_sndxsFileMgr.m_pool = pool;
		g_sndxsFileMgr.m_poolCount = (unsigned int)maxHandles;
		g_sndxsFileMgr.m_maxSegments = (unsigned int)maxRegions;
	}
	handleRange[1] += (unsigned int)maxHandles;
	return 0;
}

/* 0x810a0fb2 */
int sndxsInstanceGetParam(int handle, int paramType, unsigned int *outVals, const char *caller)
{
	SndxsFileInstance *inst = sndxsInstanceAcquire(caller, handle);
	int result = 0;
	int needPump = 0;
	unsigned int spinCount = 0;
	unsigned int got;
	unsigned int oldLock;

	if (inst == NULL)
		return -9;

	for (;;) {
		do {
			got = __ldrex(&inst->m_ringLock);
		} while (got == 0u && __strex(1u, &inst->m_ringLock) != 0);
		if (got == 0u)
			break;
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

	switch (paramType) {
	case 0:
		outVals[0] = (unsigned int)inst->m_pendingAlign;
		outVals[1] = (unsigned int)inst->m_opStatus;
		break;
	case 1:
		outVals[0] = (unsigned int)inst->m_opAlign;
		break;
	case 2:
		outVals[0] = (unsigned int)(uintptr_t)inst->m_ringBuf;
		outVals[1] = inst->m_ringSize;
		break;
	case 3:
		*(float *)&outVals[0] = inst->m_ringRatio;
		break;
	case 4:
	case 6:
	case 7:
		result = sndxsInstanceLogLocal(
			-7, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
			716, "Specified parameter is read only (%d,%p)\n", paramType, outVals);
		break;
	case 5: {
		unsigned int readPos = inst->m_ringReadPos;
		unsigned int avail = inst->m_ringSize - readPos;
		unsigned int ringAvail = inst->m_ringAvailable;

		outVals[0] = (unsigned int)(uintptr_t)(inst->m_ringBuf + readPos);
		if (ringAvail < avail)
			avail = ringAvail;
		outVals[1] = avail;
		outVals[2] = ringAvail;
		result = (inst->m_segCount != 0 || inst->m_streamSubmitted != 0 ||
			  ringAvail != 0) ? 1 : 0;
		needPump = 1;
		break;
	}
	default:
		result = sndxsInstanceLogLocal(
			-7, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_instance.c",
			719, "Unknown file parameter type (%d,%p)\n", paramType, outVals);
		break;
	}

	do {
		do {
			got = __ldrex(&inst->m_ringLock);
		} while (got == 1u && __strex(0u, &inst->m_ringLock) != 0);
	} while (got != 1u);

	do {
		oldLock = (unsigned int)inst->m_lockWord;
		do {
			got = __ldrex((unsigned int *)&inst->m_lockWord);
		} while (got == oldLock &&
			 __strex((oldLock & 0x80000000u) | ((oldLock & 0x7FFFFFFFu) - 1u),
				 (unsigned int *)&inst->m_lockWord) != 0);
	} while (got != oldLock);

	if (needPump != 0) {
		while (sndxsInstanceSubmitOp(handle, 3, 0, 0, 0, 0, 0, 0, caller) > 0)
			;
	}
	return result;
}

/* 0x810a11c0 */
int sndxsRequestStatus(int handle)
{
	unsigned int vals[4];
	int ret = sndxsInstanceGetParam(handle, 0, vals, "GetLastError");

	if (ret >= 0)
		return (int)vals[0];
	return ret;
}
