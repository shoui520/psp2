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

typedef struct SndxsFileInstance {
	int m_handle;                /* 0x000 */
	int m_generation;            /* 0x004 */
	unsigned int m_index;        /* 0x008 */
	int m_lockWord;              /* 0x00C */
	SndxsFileNode m_node;        /* 0x010 (12B) */
	uint32_t m_nodeAlign;        /* 0x01C */
	char m_path[1024];           /* 0x020 */
	uint8_t m_statBuf[8];        /* 0x420 */
	uint8_t m_ioBuf[8];          /* 0x428 */
	int m_fileFd;                /* 0x430 */
	uint8_t m_meta434;           /* 0x434 */
	uint8_t m_queueId;           /* 0x435 */
	uint8_t m_priority;          /* 0x436 */
	uint8_t m_ioMode;            /* 0x437 */
	uint8_t m_active;            /* 0x438 */
	uint8_t m_activeAlign[7];
	int m_pendingOps;            /* 0x440 */
	uint8_t m_opMeta[0x448 - 0x444];
	int m_opStatus;              /* 0x448 */
	int m_opAlign;               /* 0x44C */
	uint8_t m_eventCreated;      /* 0x450 */
	uint8_t m_eventAlign[3];
	SceUID m_eventFlag;          /* 0x454 */
	uint8_t m_tail[0x490 - 0x458];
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
	uint8_t m_tail[0x40 - 0x30];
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
extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);
extern int sndxsQueuePush(unsigned int priority, unsigned int queueId,
			  const SndxsFileIoRequest *req, SndxsFileInstance *inst, void *callback);
extern void sndxsIoCompleteCallback(void);
extern int sndxsInstanceOpenInternal(const char *path, unsigned int flags);
extern int sndxsInstanceSubmitOp(int handle, int op, void *buf, unsigned int size,
				 unsigned int offset, unsigned int extraA, unsigned int extraB,
				 unsigned int flags, const char *name);

int sndxsRequestTerm(void)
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

int sndxsInstanceDispatch(SndxsFileInstance *inst, int op, void *buf, unsigned int size,
			  unsigned int offset, unsigned int extraA, unsigned int extraB,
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
	req.m_fileFd = inst->m_fileFd;
	req.m_flags = flags;
	req.m_statBuf = inst->m_statBuf;
	req.m_ioBuf = inst->m_ioBuf;
	req.m_buf = buf;
	req.m_size = size;
	req.m_offset = offset;
	req.m_extraA = extraA;
	req.m_extraB = extraB;
	req.m_statusOut = &inst->m_opStatus;
	return sndxsQueuePush(inst->m_priority, inst->m_queueId, &req, inst,
			      (void *)sndxsIoCompleteCallback);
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
