/*
 * The process's heap: Doug Lea's malloc 2.8.6 (contrib/dlmalloc-2.8.6) over one mspace that
 * replaces libc's allocator (sceLibcMallocReplace, main.cpp). Its segments are the process's own
 * memory blocks; when none is left the app's memory budget is grown first.
 */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <kernel.h>
#include "user_malloc.h"

#define USER_MALLOC_NAME	"SceWebKitUserMalloc"
/* a block's size is a multiple of this */
#define USER_MALLOC_PAGE_SIZE	0x20000U

/* sceKernelAllocMemBlock: no memory left, in the budget or in the partition */
#define USER_MALLOC_ERROR_NO_FREE_PAGE		((int)0x80024302)
#define USER_MALLOC_ERROR_NO_MEMORY		((int)0x80024303)

/* sceLibcSetHeapInitError's error */
#define USER_MALLOC_ERROR_INIT	3

#define DLMALLOC_EXPORT		static
#define ONLY_MSPACES		1
#define MSPACES			1
#define FOOTERS			1
#define PROCEED_ON_ERROR	1
#define HAVE_MORECORE		0
#define HAVE_MMAP		1
#define HAVE_MREMAP		0
#define MALLOC_ALIGNMENT	((size_t)8U)
#define malloc_getpagesize	((size_t)USER_MALLOC_PAGE_SIZE)
#define DEFAULT_MMAP_THRESHOLD	((size_t)512U * (size_t)1024U)
#define DEFAULT_GRANULARITY	((size_t)USER_MALLOC_PAGE_SIZE)
#define MMAP_CLEARS		0

#define LACKS_FCNTL_H
#define LACKS_SCHED_H
#define LACKS_STRINGS_H
#define LACKS_SYS_MMAN_H
#define LACKS_SYS_PARAM_H
#define LACKS_SYS_TYPES_H
#define LACKS_UNISTD_H

/* the locks are light-weight mutexes, one per mspace and one for the parameters */
#define USE_LOCKS		2
#define MLOCK_T			SceKernelLwMutexWork
#define INITIAL_LOCK(lk)	sceKernelCreateLwMutex(lk, USER_MALLOC_NAME, \
	SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE, 0, NULL)
#define ACQUIRE_LOCK(lk)	sceKernelLockLwMutex(lk, 1, NULL)
#define RELEASE_LOCK(lk)	sceKernelUnlockLwMutex(lk, 1)
#define TRY_LOCK(lk)		(sceKernelTryLockLwMutex(lk, 1) == SCE_OK)
#define DESTROY_LOCK(lk)	sceKernelDeleteLwMutex(lk)
#define NEED_GLOBAL_LOCK_INIT
static SceKernelLwMutexWork malloc_global_mutex;
static int malloc_global_mutex_status = 0;

static void init_malloc_global_mutex(void)
{
	INITIAL_LOCK(&malloc_global_mutex);
	malloc_global_mutex_status = 1;
}

/* a segment: a memory block of the process */
static __inline void *user_mmap(size_t size)
{
	void *base;
	SceUID block = sceKernelAllocMemBlock(USER_MALLOC_NAME, SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
		size, NULL);

	if (block == USER_MALLOC_ERROR_NO_FREE_PAGE || block == USER_MALLOC_ERROR_NO_MEMORY) {
		if (user_malloc_grow_memory(size) < 0) {
			return (void *)~(size_t)0;
		}
		block = sceKernelAllocMemBlock(USER_MALLOC_NAME, SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,
			size, NULL);
	}
	if (block <= 0) {
		return (void *)~(size_t)0;
	}
	base = NULL;
	if (sceKernelGetMemBlockBase(block, &base) != SCE_OK) {
		sceKernelFreeMemBlock(block);
		return (void *)~(size_t)0;
	}
	return base;
}

static __inline int user_munmap(void *addr, size_t size)
{
	SceUID block = sceKernelFindMemBlockByAddr(addr, size);

	if (block > 0 && sceKernelFreeMemBlock(block) == SCE_OK) {
		return 0;
	}
	return -1;
}

#define MMAP(s)			user_mmap(s)
#define DIRECT_MMAP(s)		user_mmap(s)
#define MUNMAP(a, s)		user_munmap((a), (s))

/* malloc.c's assertions stay in, and abort */
#define assert(x)		if (!(x)) abort()

/* a plain definition, as Sony's is, not a common block */
__attribute__((nocommon)) int malloc_corruption_error_count;

#include "malloc.c"

static mspace s_mspace;

void user_malloc_init(void)
{
	s_mspace = create_mspace(0, 1);
	if (s_mspace == NULL) {
		sceLibcSetHeapInitError(USER_MALLOC_ERROR_INIT);
	}
}

/* the blocks go with the process */
void user_malloc_finalize(void)
{
}

void *user_malloc(size_t size)
{
	return mspace_malloc(s_mspace, size);
}

void user_free(void *ptr)
{
	mspace_free(s_mspace, ptr);
}

void *user_calloc(size_t count, size_t size)
{
	return mspace_calloc(s_mspace, count, size);
}

void *user_realloc(void *ptr, size_t size)
{
	return mspace_realloc(s_mspace, ptr, size);
}

void *user_memalign(size_t alignment, size_t size)
{
	return mspace_memalign(s_mspace, alignment, size);
}

void *user_reallocalign(void *ptr, size_t size, size_t alignment)
{
	size_t old_size = mspace_usable_size(ptr);
	void *new_ptr = mspace_memalign(s_mspace, alignment, size);

	if (new_ptr != NULL && ptr != NULL) {
		memcpy(new_ptr, ptr, old_size < size ? old_size : size);
		mspace_free(s_mspace, ptr);
	}
	return new_ptr;
}

int user_malloc_stats(struct malloc_managed_size *stats)
{
	struct mallinfo info = mspace_mallinfo(s_mspace);

	stats->max_system_size = mspace_max_footprint(s_mspace);
	stats->current_system_size = mspace_footprint(s_mspace);
	stats->max_inuse_size = info.usmblks;
	stats->current_inuse_size = info.uordblks;
	return 0;
}

int user_malloc_stats_fast(struct malloc_managed_size *stats)
{
	struct mallinfo info = mspace_mallinfo(s_mspace);

	stats->max_system_size = mspace_max_footprint(s_mspace);
	stats->current_system_size = mspace_footprint(s_mspace);
	stats->max_inuse_size = info.usmblks;
	stats->current_inuse_size = info.uordblks;
	return 0;
}

size_t user_malloc_usable_size(void *ptr)
{
	return mspace_usable_size(ptr);
}
