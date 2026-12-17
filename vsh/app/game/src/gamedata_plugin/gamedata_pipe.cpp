/*
 * SceGameDataPlugin: inter-thread ring-buffer pipe and thread launcher
 * (0x810595fc..0x81059e98).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmem.h>
#include <kernel/threadmgr.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/new>

extern "C" {
int sce_paf_printf_dummy(void);
uint64_t sceKernelGetSystemTimeWide(void);
}

class GameDataPipeRingBuffer {
public:
	GameDataPipeRingBuffer(SceSize size, int32_t *outError);
	__attribute__((noinline)) ~GameDataPipeRingBuffer();

	__attribute__((noinline)) SceSize GetWritableSize();
	__attribute__((noinline)) SceSize GetReadableSize();
	void Read(void *dst, SceSize size, SceSize *outRead);
	void Write(const void *src, SceSize size, SceSize *outWritten);

	SceUID m_memBlockId;
	uint8_t *m_base;
	SceSize m_size;
	uint8_t *m_writePtr;
	uint8_t *m_readPtr;
};

class GameDataPipe {
public:
	GameDataPipe(SceSize size, const char *name, int32_t *outError);
	~GameDataPipe();

	int32_t ReadOnce(void *dst, SceSize size, SceSize *outRead);
	int32_t Read(void *dst, SceSize size, SceSize *outRead);
	int32_t WriteOnce(const void *src, SceSize size, SceSize *outWritten);
	int32_t Write(const void *src, SceSize size, SceSize *outWritten);
	int32_t SetState(int32_t state, int32_t errorCode);
	void GetState(int32_t *outState, int32_t *outError);

	GameDataPipeRingBuffer *m_ringBuf;
	SceUID m_condId;
	SceUID m_mutexId;
	char m_name[32];
	int32_t m_state;
	bool m_flushFlag;
	SceSize m_readableBytes;
	SceSize m_writableBytes;
	int32_t m_errorCode;
	uint64_t m_totalRead;
	uint64_t m_totalWritten;
	uint64_t m_firstReadTime;
	uint64_t m_lastReadTime;
	uint64_t m_firstWriteTime;
	uint64_t m_lastWriteTime;
	uint64_t m_readWaitTime;
	uint64_t m_writeWaitTime;
	uint64_t m_readTotalTime;
	uint64_t m_writeTotalTime;
};

int32_t gamedataStartPipeThread(const char *name, SceKernelThreadEntry entry, SceUID *outThid,
				void *arg, int32_t priorityOffset, int32_t cpuAffinityMask);

#define GAMEDATA_PIPE_ASSERT(cond)		\
	do {					\
		if (!(cond)) {			\
			sce_paf_printf_dummy();	\
			while (1)		\
				;		\
		}				\
	} while (0)

#define PIPE_NAME_MAX		0x20
#define PIPE_OBJECT_NAME_MAX	0x80
#define PIPE_STATUS_OPEN	0
#define PIPE_STATUS_INIT	1
#define PIPE_STATUS_CLOSED	2
#define PIPE_STATUS_EOF		3
#define GAMEDATA_ERROR_PIPE	((int32_t)0x80104827)

class ScopedTimeAccum {
public:
	__attribute__((noinline)) ScopedTimeAccum(uint64_t *target);
	__attribute__((noinline)) ~ScopedTimeAccum();

	uint64_t m_start;
	uint64_t *m_target;
};

ScopedTimeAccum::ScopedTimeAccum(uint64_t *target)
	: m_start(sceKernelGetSystemTimeWide()), m_target(target)
{
}

ScopedTimeAccum::~ScopedTimeAccum()
{
	*m_target += sceKernelGetSystemTimeWide() - m_start;
}

GameDataPipe::GameDataPipe(SceSize size, const char *name, int32_t *outError)
{
	char objectName[PIPE_OBJECT_NAME_MAX];

	m_state = PIPE_STATUS_INIT;
	GAMEDATA_PIPE_ASSERT(sce_paf_strlen(name) < PIPE_NAME_MAX);
	GAMEDATA_PIPE_ASSERT(sce_paf_strlen("GameDataPlugin_PipeMx_") + sce_paf_strlen(name) < PIPE_OBJECT_NAME_MAX);
	GAMEDATA_PIPE_ASSERT(sce_paf_strlen("GameDataPlugin_PipeCv_") + sce_paf_strlen(name) < PIPE_OBJECT_NAME_MAX);
	GAMEDATA_PIPE_ASSERT(size != 0 && outError != NULL);

	*outError = 0;
	sce_paf_strncpy(m_name, name, PIPE_NAME_MAX);
	m_ringBuf = new GameDataPipeRingBuffer(size, outError);
	if (m_ringBuf == NULL)
		return;

	sce_paf_strncpy(objectName, "GameDataPlugin_PipeMx_", PIPE_OBJECT_NAME_MAX);
	sce_paf_strncat(objectName, m_name, PIPE_OBJECT_NAME_MAX - sce_paf_strlen("GameDataPlugin_PipeMx_"));
	m_mutexId = sceKernelCreateMutex(objectName, SCE_KERNEL_MUTEX_ATTR_TH_PRIO, 0, NULL);
	if (m_mutexId >= 0) {
		sce_paf_strncpy(objectName, "GameDataPlugin_PipeCv_", PIPE_OBJECT_NAME_MAX);
		sce_paf_strncat(objectName, m_name, PIPE_OBJECT_NAME_MAX - sce_paf_strlen("GameDataPlugin_PipeCv_"));
		m_condId = sceKernelCreateCond(objectName, SCE_KERNEL_COND_ATTR_TH_PRIO, m_mutexId, NULL);
		if (m_condId >= 0) {
			m_readableBytes = m_ringBuf->GetReadableSize();
			m_writableBytes = m_ringBuf->GetWritableSize();
			m_errorCode = 0;
			m_state = PIPE_STATUS_OPEN;
			m_flushFlag = false;
			m_totalRead = 0;
			m_totalWritten = 0;
			m_readWaitTime = 0;
			m_writeWaitTime = 0;
			m_readTotalTime = 0;
			m_writeTotalTime = 0;
			m_firstReadTime = 0;
			m_lastReadTime = 0;
			m_firstWriteTime = 0;
			m_lastWriteTime = 0;
			return;
		}
		sce_paf_printf_dummy();
		*outError = m_condId;
	} else {
		sce_paf_printf_dummy();
		*outError = m_mutexId;
	}

	m_state = PIPE_STATUS_CLOSED;
	if (m_mutexId >= 0) {
		sceKernelDeleteMutex(m_mutexId);
		m_mutexId = -1;
	}
	if (m_ringBuf != NULL) {
		delete m_ringBuf;
		m_ringBuf = NULL;
	}
}

GameDataPipe::~GameDataPipe()
{
	m_state = PIPE_STATUS_CLOSED;
	if (m_condId >= 0) {
		sceKernelDeleteCond(m_condId);
		m_condId = -1;
	}
	if (m_mutexId >= 0) {
		sceKernelDeleteMutex(m_mutexId);
		m_mutexId = -1;
	}
	if (m_ringBuf != NULL) {
		delete m_ringBuf;
		m_ringBuf = NULL;
	}
}

int32_t GameDataPipe::ReadOnce(void *dst, SceSize size, SceSize *outRead)
{
	ScopedTimeAccum totalAccum(&m_readTotalTime);
	int32_t ret;

	if (m_firstReadTime == 0)
		m_firstReadTime = sceKernelGetSystemTimeWide();
	GAMEDATA_PIPE_ASSERT(dst != NULL && outRead != NULL);
	*outRead = 0;

	ret = sceKernelLockMutex(m_mutexId, 1, NULL);
	GAMEDATA_PIPE_ASSERT(ret == 0);
	{
		ScopedTimeAccum waitAccum(&m_readWaitTime);
		while (m_readableBytes == 0 && m_state == PIPE_STATUS_OPEN) {
			ret = sceKernelWaitCond(m_condId, NULL);
			GAMEDATA_PIPE_ASSERT(ret == 0);
		}
		ret = sceKernelUnlockMutex(m_mutexId, 1);
		GAMEDATA_PIPE_ASSERT(ret == 0);
	}

	if (m_state != PIPE_STATUS_OPEN && m_state != PIPE_STATUS_EOF) {
		sce_paf_printf_dummy();
		int32_t err = GAMEDATA_ERROR_PIPE;
		if (m_errorCode != 0)
			err = m_errorCode;
		return err;
	}

	m_ringBuf->Read(dst, size, outRead);
	ret = sceKernelLockMutex(m_mutexId, 1, NULL);
	GAMEDATA_PIPE_ASSERT(ret == 0);
	if (m_writableBytes == 0) {
		ret = sceKernelSignalCondAll(m_condId);
		GAMEDATA_PIPE_ASSERT(ret == 0);
	}
	m_readableBytes = m_ringBuf->GetReadableSize();
	m_writableBytes = m_ringBuf->GetWritableSize();
	m_totalRead += *outRead;
	ret = sceKernelUnlockMutex(m_mutexId, 1);
	GAMEDATA_PIPE_ASSERT(ret == 0);
	m_lastReadTime = sceKernelGetSystemTimeWide();
	return 0;
}

int32_t GameDataPipe::Read(void *dst, SceSize size, SceSize *outRead)
{
	uint8_t *p = (uint8_t *)dst;
	SceSize total = 0;
	SceSize chunk = 0;
	int32_t ret = 0;

	GAMEDATA_PIPE_ASSERT(dst != NULL && outRead != NULL);
	while (size != 0 && ret == 0) {
		ret = ReadOnce(p, size, &chunk);
		if (ret == 0 && chunk == 0)
			break;
		size -= chunk;
		total += chunk;
		p += chunk;
	}
	*outRead = total;
	return ret;
}

int32_t GameDataPipe::WriteOnce(const void *src, SceSize size, SceSize *outWritten)
{
	ScopedTimeAccum totalAccum(&m_writeTotalTime);
	int32_t ret;

	if (m_firstWriteTime == 0)
		m_firstWriteTime = sceKernelGetSystemTimeWide();
	GAMEDATA_PIPE_ASSERT(src != NULL && outWritten != NULL);
	*outWritten = 0;

	ret = sceKernelLockMutex(m_mutexId, 1, NULL);
	GAMEDATA_PIPE_ASSERT(ret == 0);
	{
		ScopedTimeAccum waitAccum(&m_writeWaitTime);
		while (m_writableBytes == 0 && m_state == PIPE_STATUS_OPEN) {
			ret = sceKernelWaitCond(m_condId, NULL);
			GAMEDATA_PIPE_ASSERT(ret == 0);
		}
		ret = sceKernelUnlockMutex(m_mutexId, 1);
		GAMEDATA_PIPE_ASSERT(ret == 0);
	}

	if (m_state != PIPE_STATUS_OPEN && m_state != PIPE_STATUS_EOF) {
		sce_paf_printf_dummy();
		int32_t err = GAMEDATA_ERROR_PIPE;
		if (m_errorCode != 0)
			err = m_errorCode;
		return err;
	}

	m_ringBuf->Write(src, size, outWritten);
	ret = sceKernelLockMutex(m_mutexId, 1, NULL);
	GAMEDATA_PIPE_ASSERT(ret == 0);
	if (m_readableBytes == 0 || m_flushFlag) {
		ret = sceKernelSignalCondAll(m_condId);
		GAMEDATA_PIPE_ASSERT(ret == 0);
	}
	m_readableBytes = m_ringBuf->GetReadableSize();
	m_writableBytes = m_ringBuf->GetWritableSize();
	m_totalWritten += *outWritten;
	ret = sceKernelUnlockMutex(m_mutexId, 1);
	GAMEDATA_PIPE_ASSERT(ret == 0);
	m_lastWriteTime = sceKernelGetSystemTimeWide();
	return 0;
}

int32_t GameDataPipe::Write(const void *src, SceSize size, SceSize *outWritten)
{
	const uint8_t *p = (const uint8_t *)src;
	SceSize total = 0;
	SceSize chunk = 0;
	int32_t ret = 0;

	GAMEDATA_PIPE_ASSERT(src != NULL);
	while (size != 0 && ret == 0) {
		ret = WriteOnce(p, size, &chunk);
		size -= chunk;
		total += chunk;
		p += chunk;
	}
	if (outWritten != NULL)
		*outWritten = total;
	return ret;
}

int32_t GameDataPipe::SetState(int32_t state, int32_t errorCode)
{
	int32_t ret = sceKernelLockMutex(m_mutexId, 1, NULL);
	GAMEDATA_PIPE_ASSERT(ret == 0);
	m_state = state;
	m_errorCode = errorCode;
	ret = sceKernelSignalCondAll(m_condId);
	GAMEDATA_PIPE_ASSERT(ret == 0);
	ret = sceKernelUnlockMutex(m_mutexId, 1);
	GAMEDATA_PIPE_ASSERT(ret == 0);
	return 0;
}

void GameDataPipe::GetState(int32_t *outState, int32_t *outError)
{
	GAMEDATA_PIPE_ASSERT(outState != NULL);
	*outState = m_state;
	if (outError != NULL)
		*outError = m_errorCode;
}

GameDataPipeRingBuffer::GameDataPipeRingBuffer(SceSize size, int32_t *outError)
	: m_memBlockId(-1), m_base(NULL), m_size(0), m_writePtr(NULL), m_readPtr(NULL)
{
	GAMEDATA_PIPE_ASSERT(size != 0 && outError != NULL);
	*outError = 0;
	m_memBlockId = sceKernelAllocMemBlock("SceGameDataPluginMemBlock", 0x0C20D060, size, NULL);
	if (m_memBlockId < 0) {
		sce_paf_printf_dummy();
		*outError = m_memBlockId;
		return;
	}
	void *base = NULL;
	int32_t ret = sceKernelGetMemBlockBase(m_memBlockId, &base);
	if (ret < 0) {
		sce_paf_printf_dummy();
		*outError = ret;
		return;
	}
	m_base = (uint8_t *)base;
	m_size = size;
	m_writePtr = m_base;
	m_readPtr = m_base;
}

GameDataPipeRingBuffer::~GameDataPipeRingBuffer()
{
	if (m_memBlockId >= 0) {
		sceKernelFreeMemBlock(m_memBlockId);
		m_memBlockId = -1;
	}
}

SceSize GameDataPipeRingBuffer::GetWritableSize()
{
	if (m_writePtr < m_readPtr)
		return (SceSize)(m_readPtr - m_writePtr - 1);
	return (SceSize)(m_size - (m_writePtr - m_readPtr) - 1);
}

SceSize GameDataPipeRingBuffer::GetReadableSize()
{
	if (m_writePtr >= m_readPtr)
		return (SceSize)(m_writePtr - m_readPtr);
	return (SceSize)(m_size - (m_readPtr - m_writePtr));
}

void GameDataPipeRingBuffer::Read(void *dst, SceSize size, SceSize *outRead)
{
	GAMEDATA_PIPE_ASSERT(dst != NULL && outRead != NULL);
	SceSize readable = GetReadableSize();
	SceSize copySize = (size < readable) ? size : readable;
	uint8_t *end = m_base + m_size;
	SceSize first = (SceSize)(end - m_readPtr);
	if (copySize < first) {
		sce_paf_memcpy(dst, m_readPtr, copySize);
		m_readPtr += copySize;
	} else {
		sce_paf_memcpy(dst, m_readPtr, first);
		sce_paf_memcpy((uint8_t *)dst + first, m_base, copySize - first);
		m_readPtr = m_base + (copySize - first);
	}
	*outRead = copySize;
}

void GameDataPipeRingBuffer::Write(const void *src, SceSize size, SceSize *outWritten)
{
	GAMEDATA_PIPE_ASSERT(src != NULL && outWritten != NULL);
	SceSize writable = GetWritableSize();
	SceSize copySize = (size < writable) ? size : writable;
	uint8_t *end = m_base + m_size;
	SceSize first = (SceSize)(end - m_writePtr);
	if (copySize < first) {
		sce_paf_memcpy(m_writePtr, src, copySize);
		m_writePtr += copySize;
	} else {
		sce_paf_memcpy(m_writePtr, src, first);
		sce_paf_memcpy(m_base, (const uint8_t *)src + first, copySize - first);
		m_writePtr = m_base + (copySize - first);
	}
	*outWritten = copySize;
}

int32_t gamedataStartPipeThread(const char *name, SceKernelThreadEntry entry, SceUID *outThid,
				void *arg, int32_t priorityOffset, int32_t cpuAffinityMask)
{
	GAMEDATA_PIPE_ASSERT(name != NULL && entry != NULL && outThid != NULL);
	SceUID thid = sceKernelCreateThread(name, entry, priorityOffset + 0x10000100, 0x2000,
					    0, cpuAffinityMask, NULL);
	if (thid < 0) {
		sce_paf_printf_dummy();
		return thid;
	}
	*outThid = thid;
	int32_t ret = sceKernelStartThread(thid, sizeof(arg), &arg);
	if (ret < 0)
		sce_paf_printf_dummy();
	return ret;
}
