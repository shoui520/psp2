/*
 * filecopy internals: the buffer pool with the progress count, and the Replicator that
 * copies one file.
 */
#ifndef VSH_APP_COMMON_FILECOPY_INTERNAL_H
#define VSH_APP_COMMON_FILECOPY_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <std/list>
#include "filecopy.h"

#define FILECOPY_PRINT_ERROR(...) \
	do { \
		sceClibPrintf("[%s (%d)]: ***ERROR*** ", __FUNCTION__, __LINE__); \
		sceClibPrintf(__VA_ARGS__); \
	} while (0)

#define FILECOPY_ASSERT(cond) \
	do { \
		if (!(cond)) { \
			sceClibPrintf("ASSERT(%s %d \"%s\")\n", __FUNCTION__, __LINE__, #cond); \
			for (;;) \
				; \
		} \
	} while (0)

#define FILECOPY_REPLICATOR_MAX		2	/* files copied at a time */

/* one lent buffer, in the pool's free list while no read holds it */
struct FileCopyBlock {
	FileCopyBlock(paf::common::SharedPtr<paf::Buffer> buffer) : buf(buffer), next(NULL)
	{
	}

	paf::common::SharedPtr<paf::Buffer> buf;
	FileCopyBlock *next;
};

/* one read on its way to the writer */
struct FileCopyPart {
	FileCopyBlock *block;
	int32_t size;
	SceIoStat stat;		/* the source file's */
};

class FileCopyMemPool {
public:
	static int Finalize();
	static int Initialize(paf::common::SharedPtr<paf::Buffer> *buffers, uint32_t count,
			      int32_t clusterSize);
	static FileCopyBlock *Allocate();
	static void Free(FileCopyBlock *block);
	static void SetWroteBuffSize(int64_t size);
	static void SetDirectorySize();
	static void SetWroteFileSize(int64_t size);
	static int64_t GetWroteFileSize();
};

class Replicator {
public:
	Replicator(const char *srcPath, const char *dstPath, int64_t size, SceUID ticket,
		   int *result);
	~Replicator();

	int join();
	bool isFinished();

private:
	int readerLoop();
	static SceInt32 readerEntry(SceSize argSize, void *argBlock);
	int writerLoop();
	static SceInt32 writerEntry(SceSize argSize, void *argBlock);

	SceUID m_srcFd;
	SceUID m_dstFd;
	uint32_t m_size;
	SceUID m_ticket;		/* signalled when both threads are done */
	SceUID m_readerThread;
	bool m_readerEnd;
	SceUID m_writerThread;
	bool m_writerEnd;
	SceKernelLwMutexWork m_mutex;	/* guards m_parts and the end flags */
	paf::list<FileCopyPart *> m_parts;
	SceUID m_partCounter;		/* counts m_parts */
};

extern "C" int SceThreadmgrCoredumpTime_sceKernelExitThread(int exitStatus);

#endif
