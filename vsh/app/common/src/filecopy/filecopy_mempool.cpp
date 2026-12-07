/*
 * filecopy: the pool of lent buffers and the count of bytes written.
 */
#include "filecopy_internal.h"

using namespace paf;

static FileCopyBlock *s_freeBlock = NULL;
static bool s_poolMutexCreated = false;
static bool s_sizeMutexCreated = false;
static SceUID s_poolSema;		/* counts the free blocks */
static SceKernelLwMutexWork s_poolMutex;
static int32_t s_clusterSize;		/* the device's */
static int64_t s_wroteSize;
static SceKernelLwMutexWork s_sizeMutex;

int FileCopyMemPool::Finalize()
{
	while (s_freeBlock != NULL) {
		FileCopyBlock *block = s_freeBlock;

		s_freeBlock = block->next;
		delete block;
	}
	if (s_poolSema > 0)
		sceKernelDeleteSema(s_poolSema);
	if (s_poolMutexCreated) {
		sceKernelDeleteLwMutex(&s_poolMutex);
		s_poolMutexCreated = false;
	}
	if (s_sizeMutexCreated) {
		sceKernelDeleteLwMutex(&s_sizeMutex);
		s_sizeMutexCreated = false;
	}
	s_clusterSize = 0;
	s_wroteSize = 0;
	return 0;
}

int FileCopyMemPool::Initialize(common::SharedPtr<Buffer> *buffers, uint32_t count,
				int32_t clusterSize)
{
	int ret = sceKernelCreateLwMutex(&s_sizeMutex, "SceFilecopySizeMutex", 0, 0, NULL);

	if (ret != 0) {
#line 44
		FILECOPY_PRINT_ERROR("sceKernelCreateLwMutex Error\n");
	} else {
		s_wroteSize = 0;
		s_sizeMutexCreated = true;
		ret = sceKernelCreateLwMutex(&s_poolMutex, "SceFilecopyMemPoolMutex", 0, 0, NULL);
		if (ret != 0) {
#line 53
			FILECOPY_PRINT_ERROR("sceKernelCreateLwMutex Error\n");
		} else {
			s_poolMutexCreated = true;
			s_poolSema = sceKernelCreateSema("SceFileCopyMemPoolSema", 0, count, count,
							 NULL);
			if (s_poolSema < 0) {
#line 61
				FILECOPY_PRINT_ERROR("sceKernelCreateSema Error\n");
			} else {
				for (uint32_t i = 0; i < count; i++) {
					FileCopyBlock *block = new FileCopyBlock(buffers[i]);

					if (block == NULL) {
#line 68
						FILECOPY_PRINT_ERROR("malloc Error\n");
						Finalize();
						return ret;
					}
					block->next = s_freeBlock;
					s_freeBlock = block;
				}
				s_clusterSize = clusterSize;
				return 0;
			}
		}
	}
	Finalize();
	return ret;
}

FileCopyBlock *FileCopyMemPool::Allocate()
{
	int mutex_result = sceKernelWaitSema(s_poolSema, 1, NULL);

#line 123
	FILECOPY_ASSERT(mutex_result >= 0);
	mutex_result = sceKernelLockLwMutex(&s_poolMutex, 1, NULL);
#line 126
	FILECOPY_ASSERT(mutex_result >= 0);

	FileCopyBlock *block = s_freeBlock;

	s_freeBlock = block->next;
	mutex_result = sceKernelUnlockLwMutex(&s_poolMutex, 1);
#line 132
	FILECOPY_ASSERT(mutex_result >= 0);
	return block;
}

void FileCopyMemPool::Free(FileCopyBlock *block)
{
	int mutex_result = sceKernelLockLwMutex(&s_poolMutex, 1, NULL);

#line 145
	FILECOPY_ASSERT(mutex_result >= 0);
	block->next = s_freeBlock;
	s_freeBlock = block;
	mutex_result = sceKernelUnlockLwMutex(&s_poolMutex, 1);
#line 152
	FILECOPY_ASSERT(mutex_result >= 0);
	mutex_result = sceKernelSignalSema(s_poolSema, 1);
#line 155
	FILECOPY_ASSERT(mutex_result >= 0);
}

void FileCopyMemPool::SetWroteBuffSize(int64_t size)
{
	int mutex_result = sceKernelLockLwMutex(&s_sizeMutex, 1, NULL);

#line 169
	FILECOPY_ASSERT(mutex_result >= 0);
	s_wroteSize += size;
	mutex_result = sceKernelUnlockLwMutex(&s_sizeMutex, 1);
#line 176
	FILECOPY_ASSERT(mutex_result >= 0);
}

/* a directory takes one cluster */
void FileCopyMemPool::SetDirectorySize()
{
	int mutex_result = sceKernelLockLwMutex(&s_sizeMutex, 1, NULL);

#line 190
	FILECOPY_ASSERT(mutex_result >= 0);
	s_wroteSize += s_clusterSize;
	mutex_result = sceKernelUnlockLwMutex(&s_sizeMutex, 1);
#line 197
	FILECOPY_ASSERT(mutex_result >= 0);
}

/* A complete file of size bytes: counts its clusters in place of the bytes its writes added. */
void FileCopyMemPool::SetWroteFileSize(int64_t size)
{
	int mutex_result = sceKernelLockLwMutex(&s_sizeMutex, 1, NULL);

#line 211
	FILECOPY_ASSERT(mutex_result >= 0);
	if (s_wroteSize > size)
		s_wroteSize -= size;
	else
		s_wroteSize = 0;
	if (size > 0 && s_clusterSize > 0)
		s_wroteSize += s_clusterSize * ((size + (s_clusterSize - 1)) / s_clusterSize);
	mutex_result = sceKernelUnlockLwMutex(&s_sizeMutex, 1);
#line 227
	FILECOPY_ASSERT(mutex_result >= 0);
}

int64_t FileCopyMemPool::GetWroteFileSize()
{
	if (!s_sizeMutexCreated)
		return FILECOPY_ERROR_NOT_INITIALIZED;

	int mutex_result = sceKernelLockLwMutex(&s_sizeMutex, 1, NULL);

#line 247
	FILECOPY_ASSERT(mutex_result >= 0);

	int64_t size = s_wroteSize;

	mutex_result = sceKernelUnlockLwMutex(&s_sizeMutex, 1);
#line 254
	FILECOPY_ASSERT(mutex_result >= 0);
	return size;
}
