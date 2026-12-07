/*
 * filecopy: Replicator copies one file. Its reader thread fills pool blocks from the source
 * and queues them; its writer thread writes them out and returns the blocks.
 */
#include <kernel/processmgr.h>
#include <std/string.h>
#include "filecopy_internal.h"

using namespace paf;

#define REPLICATOR_THREAD_PRIORITY	192
#define REPLICATOR_THREAD_STACK_SIZE	0x2000
#define REPLICATOR_THREAD_CPU_MASK	0xF0000
#define REPLICATOR_WRITE_RETRY_MAX	5

static bool s_mutexCreated = false;

Replicator::Replicator(const char *srcPath, const char *dstPath, int64_t size, SceUID ticket,
		       int *result)
	: m_srcFd(-1), m_dstFd(-1), m_readerThread(0), m_writerThread(0)
{
	m_ticket = ticket;
	m_readerEnd = false;
	m_size = size;
	m_writerEnd = false;

	Replicator *self = this;
	int ret = sceKernelCreateLwMutex(&m_mutex, "SceFileCopyRepMutex", 0, 0, NULL);

	if (ret != 0) {
#line 51
		FILECOPY_PRINT_ERROR("sceKernelCreateLwMutex Error\n");
		*result = ret;
		return;
	}
	s_mutexCreated = true;
	m_partCounter = sceKernelCreateSema("SceFileCopyRepPartCounter", 0, 0, 0xFFFFFF, NULL);
	if (m_partCounter < 0) {
#line 60
		FILECOPY_PRINT_ERROR("sceKernelCreateSema Error\n");
		*result = m_partCounter;
		return;
	}
	m_srcFd = sceIoOpen(srcPath, SCE_O_RDONLY, 0);
	if (m_srcFd < 0) {
#line 67
		FILECOPY_PRINT_ERROR("srcFile sceIoOpen Error\n");
		*result = m_srcFd;
		return;
	}
	m_dstFd = sceIoOpen(dstPath, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0407);
	if (m_dstFd < 0) {
#line 74
		FILECOPY_PRINT_ERROR("dstFile sceIoOpen Error\n");
		*result = m_dstFd;
		return;
	}
	m_readerThread = sceKernelCreateThread("SceFilecopyReader", readerEntry,
					       REPLICATOR_THREAD_PRIORITY,
					       REPLICATOR_THREAD_STACK_SIZE, 0,
					       REPLICATOR_THREAD_CPU_MASK, NULL);
	if (m_readerThread < 0) {
#line 81
		FILECOPY_PRINT_ERROR("readerThread sceKernelCreateThread Error\n");
		*result = m_readerThread;
		return;
	}
	m_writerThread = sceKernelCreateThread("SceFilecopyWriter", writerEntry,
					       REPLICATOR_THREAD_PRIORITY,
					       REPLICATOR_THREAD_STACK_SIZE, 0,
					       REPLICATOR_THREAD_CPU_MASK, NULL);
	if (m_writerThread < 0) {
#line 88
		FILECOPY_PRINT_ERROR("writerThread sceKernelCreateThread Error\n");
		*result = m_writerThread;
		return;
	}
	ret = sceKernelStartThread(m_readerThread, sizeof(self), &self);
	if (ret != 0) {
		*result = ret;
		return;
	}
	ret = sceKernelStartThread(m_writerThread, sizeof(self), &self);
	if (ret != 0) {
#line 102
		FILECOPY_PRINT_ERROR("writerThread sceKernelStartThread Error\n");
		*result = ret;
		return;
	}
	*result = 0;
}

Replicator::~Replicator()
{
	if (m_readerThread > 0) {
		sceKernelWaitThreadEnd(m_readerThread, NULL, NULL);
		sceKernelDeleteThread(m_readerThread);
		m_readerThread = 0;
	}
	if (m_writerThread > 0) {
		sceKernelWaitThreadEnd(m_writerThread, NULL, NULL);
		sceKernelDeleteThread(m_writerThread);
		m_writerThread = 0;
	}
	if (m_dstFd > 0) {
		sceIoClose(m_dstFd);
		m_dstFd = 0;
	}
	if (m_srcFd > 0) {
		sceIoClose(m_srcFd);
		m_srcFd = 0;
	}
	if (m_partCounter > 0) {
		sceKernelDeleteSema(m_partCounter);
		m_partCounter = 0;
	}
	if (s_mutexCreated == true) {
		sceKernelDeleteLwMutex(&m_mutex);
		s_mutexCreated = false;
	}
}

int Replicator::join()
{
	int ret = 0;
	int ret_read_result = 0;
	int ret_write_result = 0;

	sceKernelWaitThreadEnd(m_readerThread, &ret_read_result, NULL);
	sceKernelWaitThreadEnd(m_writerThread, &ret_write_result, NULL);
	if ((ret_read_result | ret_write_result) < 0) {
		ret = FILECOPY_ERROR;
#line 163
		FILECOPY_PRINT_ERROR("ret_read_result = 0x%08x, ret_write_result = 0x%08x\n",
				     ret_read_result, ret_write_result);
	}
	return ret;
}

bool Replicator::isFinished()
{
	return m_readerEnd && m_writerEnd;
}

int Replicator::readerLoop()
{
	FileCopyPart *part = NULL;
	SceIoStat stat;
	FileCopyBlock *block;
	int ret;

	sce_paf_memset(&stat, 0, sizeof(stat));
	sceIoGetstatByFd(m_srcFd, &stat);
	for (;;) {
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
		part = NULL;
		block = FileCopyMemPool::Allocate();

		if (block == NULL) {
#line 209
			FILECOPY_PRINT_ERROR("block is NULL!!");
			ret = FILECOPY_ERROR;
			break;
		}
		if (block->buf.get() == NULL) {
#line 214
			FILECOPY_PRINT_ERROR("block->buf is NULL!!");
			ret = FILECOPY_ERROR;
			break;
		}

		int size = sceIoRead(m_srcFd, block->buf->GetAddr(), block->buf->GetSize());

		if (size > 0) {
			part = new FileCopyPart;
			if (part == NULL) {
#line 225
				FILECOPY_PRINT_ERROR("Part is NULL!!");
				ret = FILECOPY_ERROR;
				break;
			}
			part->block = block;
			part->size = size;
			part->stat = stat;
		} else {
			FileCopyMemPool::Free(block);
		}

		int mutex_result = sceKernelLockLwMutex(&m_mutex, 1, NULL);

#line 236
		FILECOPY_ASSERT(mutex_result >= 0);
		m_parts.push_back(part);
		mutex_result = sceKernelUnlockLwMutex(&m_mutex, 1);
#line 241
		FILECOPY_ASSERT(mutex_result >= 0);
		ret = sceKernelSignalSema(m_partCounter, 1);
#line 244
		FILECOPY_ASSERT(ret >= 0);
		if (size < 0) {
#line 245
			FILECOPY_PRINT_ERROR(
				"sceIoRead(uid = 0x%x, buf_adr = %p, buf_size = %u) returned %d (0x%x)\n",
				m_srcFd, block->buf->GetAddr(), block->buf->GetSize(), size, size);
			ret = size;
			break;
		}
		if (part == NULL)
			break;
	}
	sceIoClose(m_srcFd);
	m_srcFd = 0;

	int mutex_result = sceKernelLockLwMutex(&m_mutex, 1, NULL);

#line 258
	FILECOPY_ASSERT(mutex_result >= 0);
	m_readerEnd = true;
	if (m_writerEnd)
		sceKernelSignalSema(m_ticket, 1);
	mutex_result = sceKernelUnlockLwMutex(&m_mutex, 1);
#line 267
	FILECOPY_ASSERT(mutex_result >= 0);
	return ret;
}

SceInt32 Replicator::readerEntry(SceSize argSize, void *argBlock)
{
	Replicator *replicator = *static_cast<Replicator **>(argBlock);

	SceThreadmgrCoredumpTime_sceKernelExitThread(replicator->readerLoop());
	return 0;
}

int Replicator::writerLoop()
{
	SceIoStat stat;
	int64_t total = 0;
	FileCopyPart *part;
	int ret;

	do {
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
		ret = sceKernelWaitSema(m_partCounter, 1, NULL);
#line 299
		FILECOPY_ASSERT(ret >= 0);

		int mutex_result = sceKernelLockLwMutex(&m_mutex, 1, NULL);

#line 302
		FILECOPY_ASSERT(mutex_result >= 0);
		part = m_parts.front();
		m_parts.pop_front();
		mutex_result = sceKernelUnlockLwMutex(&m_mutex, 1);
#line 308
		FILECOPY_ASSERT(mutex_result >= 0);
		if (part != NULL) {
			FileCopyBlock *block = part->block;
			const char *addr = NULL;
			SceSize remain = 0;
			int retry = 0;

			if (block != NULL && block->buf.get() != NULL) {
				addr = static_cast<const char *>(block->buf->GetAddr());
				remain = part->size;
			}

			int written = FILECOPY_ERROR;

			while (remain != 0) {
				written = sceIoWrite(m_dstFd, addr, remain);
				if (written != remain) {
					if (written < 0) {
#line 330
						FILECOPY_PRINT_ERROR("The file system has a trouble.\n");
						break;
					}
					retry++;
					if (retry == REPLICATOR_WRITE_RETRY_MAX) {
#line 337
						FILECOPY_PRINT_ERROR("Give up retrying\n");
						ret = FILECOPY_ERROR;
						break;
					}
#line 341
					FILECOPY_PRINT_ERROR("Retrying ...\n");
				}
				if (written > 0) {
					FileCopyMemPool::SetWroteBuffSize(written);
					total += written;
				}
				remain -= written;
				addr += written;
			}
			sce_paf_memset(&stat, 0, sizeof(stat));
			stat = part->stat;
			FileCopyMemPool::Free(part->block);
			delete part;
			if (written < 0) {
#line 365
				FILECOPY_PRINT_ERROR("write loop error.");
				ret = written;
				break;
			}
		}
	} while (part != NULL);
	if (ret == 0) {
		FileCopyMemPool::SetWroteFileSize(total);
		sceIoSyncByFd(m_dstFd, 0);
		sceIoChstatByFd(m_dstFd, &stat, SCE_CST_MODE | SCE_CST_CT | SCE_CST_AT | SCE_CST_MT);
	}

	int closeResult = sceIoClose(m_dstFd);

	if (ret == 0 && closeResult < 0)
		ret = closeResult;
	m_dstFd = 0;

	int mutex_result = sceKernelLockLwMutex(&m_mutex, 1, NULL);

#line 387
	FILECOPY_ASSERT(mutex_result >= 0);
	m_writerEnd = true;
	if (m_readerEnd)
		sceKernelSignalSema(m_ticket, 1);
	mutex_result = sceKernelUnlockLwMutex(&m_mutex, 1);
#line 396
	FILECOPY_ASSERT(mutex_result >= 0);
	return ret;
}

SceInt32 Replicator::writerEntry(SceSize argSize, void *argBlock)
{
	Replicator *replicator = *static_cast<Replicator **>(argBlock);

	SceThreadmgrCoredumpTime_sceKernelExitThread(replicator->writerLoop());
	return 0;
}
