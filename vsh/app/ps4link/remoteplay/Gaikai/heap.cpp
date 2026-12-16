#include "heap.h"
#include "gaikai-player.h"
#include <kernel/sysmem.h>
#include <kernel/threadmgr.h>
#include <mspace.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <new>

extern "C" unsigned int playerHeapSize;

struct HeapEntry {
	uintptr_t begin;
	uintptr_t end;
	mspace space;

	void *malloc(size_t size);
	void free(void *ptr);
	bool contains(const void *ptr) const;
	void *calloc(size_t count, size_t size);
	void *realloc(void *ptr, size_t size);
	void *memalign(size_t alignment, size_t size);
	void *reallocalign(void *ptr, size_t size, size_t alignment);
	int malloc_stats(struct malloc_managed_size *mmsize);
	int malloc_stats_fast(struct malloc_managed_size *mmsize);
};

static const int maxHeaps = 8;
static HeapEntry heaps[maxHeaps];
static int heapCount;
static void *customHeapBase;
static int readers;
static int writers;
static void *mallocHeapBase;
static void *allocatedHeapBase;
static int mallocHeapId = -1;
static SceUID mallocMemBlockUid = -1;
static bool mallocInitialized;

static inline __attribute__((always_inline)) int increment(int *counter)
{
	int previous;
	do {
		previous = __builtin_ldrex(counter);
	} while (__builtin_strex(previous + 1, counter));
	return previous;
}

static inline __attribute__((always_inline)) void decrement(int *counter)
{
	int previous;
	do {
		previous = __builtin_ldrex(counter);
	} while (__builtin_strex(previous - 1, counter));
}

/* The Vita binary samples the opposing counter once, before the delay loop. */
static inline __attribute__((always_inline)) void waitForHeapAccess(int busy)
{
	while (busy)
		sceKernelDelayThread(1);
}

void *gk_alloc(size_t size)
{
	return gk_malloc(size);
}

void gk_dealloc(void *ptr)
{
	gk_free(ptr);
}

void *gk_aligned_malloc(size_t alignment, size_t size)
{
	if (alignment < sizeof(void *))
		return 0;
	size_t pad = 2 * alignment - 1;
	void *raw = gk_malloc(size + pad);
	if (!raw)
		return 0;
	uintptr_t aligned = ((uintptr_t)raw + pad) & ~(alignment - 1);
	void **header = (void **)aligned - 1;
	*header = raw;
	return (void *)aligned;
}

void gk_aligned_free(void *ptr)
{
	if (ptr) {
		void **header = (void **)ptr - 1;
		gk_free(*header);
	}
}

int gk_create_heap(void *base, size_t size)
{
	if (heapCount >= maxHeaps) {
		printf("gk_create_heap():  Cannot create a new heap, out of heap entries\n");
		return -1;
	}
	waitForHeapAccess(readers);
	increment(&writers);
	heaps[heapCount].begin = reinterpret_cast<uintptr_t>(base);
	heaps[heapCount].end = reinterpret_cast<uintptr_t>(base) + size;
	heaps[heapCount].space = mspace_create(base, size);
	int id = increment(&heapCount);
	decrement(&writers);
	return id;
}

void gk_destroy_heap(int id)
{
	if (id < 0 || id >= maxHeaps) {
		printf("gk_destroy_heap():  HeapID %d is out of range\n", id);
		return;
	}
	waitForHeapAccess(readers);
	increment(&writers);
	int result = mspace_destroy(heaps[id].space);
	if (result < 0)
		printf("mspace_destroy() FAILED:  0x%08x\n", result);
	heaps[id].begin = heaps[id].end = 0;
	for (int index = id; index < heapCount - 1; ++index)
		heaps[index] = heaps[index + 1];
	decrement(&heapCount);
	decrement(&writers);
}

__attribute__((noinline)) void gk_free(void *ptr)
{
	waitForHeapAccess(writers);
	increment(&readers);
	uintptr_t address = reinterpret_cast<uintptr_t>(ptr);
	for (int index = 0; index < heapCount; ++index) {
		if (address >= heaps[index].begin && address < heaps[index].end) {
			mspace_free(heaps[index].space, ptr);
			break;
		}
	}
	decrement(&readers);
}

__attribute__((noinline)) void *gk_malloc(size_t size)
{
	waitForHeapAccess(writers);
	increment(&readers);
	int end = heapCount;
	int index = 0;
	int step = 1;
	if (size > 1024) {
		index = end - 1;
		end = -1;
		step = -1;
	}
	void *ptr = NULL;
	for (; index != end; index += step) {
		ptr = mspace_malloc(heaps[index].space, size);
		if (ptr)
			break;
	}
	decrement(&readers);
	return ptr;
}

void *gk_calloc(size_t count, size_t size)
{
	waitForHeapAccess(writers);
	increment(&readers);
	int end = heapCount;
	int index = 0;
	int step = 1;
	if (size > 1024) {
		index = end - 1;
		end = -1;
		step = -1;
	}
	void *ptr = NULL;
	for (; index != end; index += step) {
		ptr = mspace_calloc(heaps[index].space, count, size);
		if (ptr)
			break;
	}
	decrement(&readers);
	return ptr;
}

__attribute__((noinline)) void *gk_memalign(size_t alignment, size_t size)
{
	waitForHeapAccess(writers);
	increment(&readers);
	int end = heapCount;
	int index = 0;
	int step = 1;
	if (size > 1024) {
		index = end - 1;
		end = -1;
		step = -1;
	}
	void *ptr = NULL;
	if (alignment > 16) {
		for (; index != end; index += step) {
			ptr = mspace_memalign(heaps[index].space, alignment, size);
			if (ptr)
				break;
		}
	} else {
		for (; index != end; index += step) {
			ptr = mspace_malloc(heaps[index].space, size);
			if (ptr)
				break;
		}
	}
	decrement(&readers);
	return ptr;
}

void *gk_reallocalign(void *ptr, size_t size, size_t alignment)
{
	waitForHeapAccess(writers);
	increment(&readers);
	void *result = NULL;
	uintptr_t address = reinterpret_cast<uintptr_t>(ptr);
	for (int index = 0; index < heapCount; ++index) {
		if (address >= heaps[index].begin && address < heaps[index].end) {
			result = mspace_reallocalign(heaps[index].space, ptr, size, alignment);
			if (result == NULL) {
				result = gk_memalign(alignment, size);
				memcpy(result, ptr, size);
				gk_free(ptr);
			}
			break;
		}
	}
	decrement(&readers);
	return result;
}

void *gk_realloc(void *ptr, size_t size)
{
	return gk_reallocalign(ptr, size, 16);
}

int gk_malloc_stats(struct malloc_managed_size *mmsize)
{
	waitForHeapAccess(writers);
	increment(&readers);
	int result = 0;
	memset(mmsize, 0, sizeof(*mmsize));
	for (int index = 0; index < heapCount; ++index) {
		struct malloc_managed_size entry;
		result |= mspace_malloc_stats(heaps[index].space, &entry);
		if (result == 0) {
			mmsize->max_system_size += entry.max_system_size;
			mmsize->current_system_size += entry.current_system_size;
			mmsize->max_inuse_size += entry.max_inuse_size;
			mmsize->current_inuse_size += entry.current_inuse_size;
		}
	}
	decrement(&readers);
	return result;
}

int gk_malloc_stats_fast(struct malloc_managed_size *mmsize)
{
	waitForHeapAccess(writers);
	increment(&readers);
	int result = 0;
	memset(mmsize, 0, sizeof(*mmsize));
	for (int index = 0; index < heapCount; ++index) {
		struct malloc_managed_size entry;
		result |= mspace_malloc_stats_fast(heaps[index].space, &entry);
		if (result == 0) {
			mmsize->max_system_size += entry.max_system_size;
			mmsize->current_system_size += entry.current_system_size;
			mmsize->max_inuse_size += entry.max_inuse_size;
			mmsize->current_inuse_size += entry.current_inuse_size;
		}
	}
	decrement(&readers);
	return result;
}

size_t gk_malloc_usable_size(void *ptr)
{
	return mspace_malloc_usable_size(ptr);
}

void *user_new_align(size_t size, size_t alignment)
{
	if (!size)
		size = 1;
	void *ptr;
	while (!(ptr = gk_memalign(alignment, size)))
		std::get_new_handler()();
	return ptr;
}

void *user_new_align_nothrow(size_t size, const std::nothrow_t &, size_t alignment) throw()
{
	if (!size)
		size = 1;
	void *ptr;
	while (!(ptr = gk_memalign(alignment, size))) {
		std::new_handler handler = std::get_new_handler();
		if (!handler)
			return NULL;
		handler();
	}
	return ptr;
}

void *user_new_array_align(size_t size)
{
	if (!size)
		size = 1;
	void *ptr;
	while (!(ptr = gk_memalign(16, size)))
		std::get_new_handler()();
	return ptr;
}

void *user_new_array_align_nothrow(size_t size, const std::nothrow_t &) throw()
{
	if (!size)
		size = 1;
	void *ptr;
	while (!(ptr = gk_memalign(16, size))) {
		std::new_handler handler = std::get_new_handler();
		if (!handler)
			return NULL;
		handler();
	}
	return ptr;
}

void user_delete_nothrow(void *ptr, const std::nothrow_t &) throw()
{
	if (ptr)
		gk_free(ptr);
}

void user_delete_array_nothrow(void *ptr, const std::nothrow_t &) throw()
{
	if (ptr)
		gk_free(ptr);
}

void user_delete_align(void *ptr, size_t) throw()
{
	if (ptr)
		gk_free(ptr);
}

void user_delete_array_align(void *ptr, size_t) throw()
{
	if (ptr)
		gk_free(ptr);
}

void *operator new(size_t size)
{
	if (!size)
		size = 1;
	void *ptr;
	while (!(ptr = gk_memalign(16, size)))
		std::get_new_handler()();
	return ptr;
}

void *operator new(size_t size, const std::nothrow_t &) throw()
{
	if (!size)
		size = 1;
	void *ptr;
	while (!(ptr = gk_memalign(16, size))) {
		std::new_handler handler = std::get_new_handler();
		if (!handler)
			return NULL;
		handler();
	}
	return ptr;
}

void *operator new[](size_t size)
{
	if (!size)
		size = 1;
	void *ptr;
	while (!(ptr = gk_memalign(16, size)))
		std::get_new_handler()();
	return ptr;
}

void *operator new[](size_t size, const std::nothrow_t &) throw()
{
	if (!size)
		size = 1;
	void *ptr;
	while (!(ptr = gk_memalign(16, size))) {
		std::new_handler handler = std::get_new_handler();
		if (!handler)
			return NULL;
		handler();
	}
	return ptr;
}

void *HeapEntry::malloc(size_t size)
{
	return mspace_malloc(space, size);
}

void HeapEntry::free(void *ptr)
{
	mspace_free(space, ptr);
}

bool HeapEntry::contains(const void *ptr) const
{
	uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
	return addr >= begin && addr < end;
}

void *HeapEntry::calloc(size_t count, size_t size)
{
	return mspace_calloc(space, count, size);
}

void *HeapEntry::realloc(void *ptr, size_t size)
{
	return mspace_realloc(space, ptr, size);
}

void *HeapEntry::memalign(size_t alignment, size_t size)
{
	return mspace_memalign(space, alignment, size);
}

void *HeapEntry::reallocalign(void *ptr, size_t size, size_t alignment)
{
	return mspace_reallocalign(space, ptr, alignment, size);
}

int HeapEntry::malloc_stats(struct malloc_managed_size *mmsize)
{
	return mspace_malloc_stats(space, mmsize);
}

int HeapEntry::malloc_stats_fast(struct malloc_managed_size *mmsize)
{
	return mspace_malloc_stats_fast(space, mmsize);
}

int gaikai_malloc_init(void)
{
	if (mallocInitialized) {
		printf("gaikai_malloc_init() has already been called.\n");
		return -1;
	}
	mallocInitialized = true;
	mallocHeapBase = customHeapBase;
	if (!mallocHeapBase) {
		char name[32];
		snprintf(name, sizeof(name), "%s%s", gk_name_prefix, "UserMalloc");
		mallocMemBlockUid = sceKernelAllocMemBlock(name, SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, playerHeapSize, NULL);
		if (mallocMemBlockUid < 0) {
			printf("gaikai_malloc_init() - sceKernelAllocMemBlock FAILED\n");
			return -1;
		}
		sceKernelGetMemBlockBase(mallocMemBlockUid, &allocatedHeapBase);
		mallocHeapBase = allocatedHeapBase;
	}
	mallocHeapId = gk_create_heap(mallocHeapBase, playerHeapSize);
	return 0;
}

int gaikai_malloc_finalize(void)
{
	if (!mallocInitialized) {
		printf("gaikai_malloc_finalize() NOT initialized.");
	}
	mallocInitialized = false;
	gk_destroy_heap(mallocHeapId);
	mallocHeapId = -1;
	if (allocatedHeapBase) {
		if (mallocMemBlockUid != -1) {
			sceKernelFreeMemBlock(mallocMemBlockUid);
			mallocMemBlockUid = -1;
		}
		allocatedHeapBase = NULL;
	}
	return 0;
}

void *gk_user_malloc(size_t size)
{
	waitForHeapAccess(writers);
	increment(&readers);
	int index = 0;
	int end = heapCount;
	int step = 1;
	if (size > 0x400) {
		index = heapCount - 1;
		end = -1;
		step = -1;
	}
	void *ptr = NULL;
	for (; index != end; index += step) {
		ptr = mspace_malloc(heaps[index].space, size);
		if (ptr)
			break;
	}
	decrement(&readers);
	return ptr;
}

void gk_user_free(void *ptr)
{
	waitForHeapAccess(writers);
	increment(&readers);
	uintptr_t address = reinterpret_cast<uintptr_t>(ptr);
	for (int index = 0; index < heapCount; ++index) {
		if (address >= heaps[index].begin && address < heaps[index].end) {
			mspace_free(heaps[index].space, ptr);
			break;
		}
	}
	decrement(&readers);
}

void *gk_user_calloc(size_t count, size_t size)
{
	waitForHeapAccess(writers);
	increment(&readers);
	int index = 0;
	int end = heapCount;
	int step = 1;
	if (count * size > 0x400) {
		index = heapCount - 1;
		end = -1;
		step = -1;
	}
	void *ptr = NULL;
	for (; index != end; index += step) {
		ptr = mspace_calloc(heaps[index].space, count, size);
		if (ptr)
			break;
	}
	decrement(&readers);
	return ptr;
}

void *gk_user_realloc(void *ptr, size_t size)
{
	waitForHeapAccess(writers);
	increment(&readers);
	void *result = NULL;
	uintptr_t address = reinterpret_cast<uintptr_t>(ptr);
	for (int index = 0; index < heapCount; ++index) {
		if (address >= heaps[index].begin && address < heaps[index].end) {
			result = mspace_realloc(heaps[index].space, ptr, size);
			if (result == NULL) {
				result = gk_user_malloc(size);
				memcpy(result, ptr, size);
				gk_user_free(ptr);
			}
			break;
		}
	}
	decrement(&readers);
	return result;
}

void *gk_user_memalign(size_t alignment, size_t size)
{
	waitForHeapAccess(writers);
	increment(&readers);
	int index = 0;
	int end = heapCount;
	int step = 1;
	if (size > 0x400) {
		index = heapCount - 1;
		end = -1;
		step = -1;
	}
	void *ptr = NULL;
	if (alignment > 16) {
		for (; index != end; index += step) {
			ptr = mspace_memalign(heaps[index].space, alignment, size);
			if (ptr)
				break;
		}
	} else {
		for (; index != end; index += step) {
			ptr = mspace_malloc(heaps[index].space, size);
			if (ptr)
				break;
		}
	}
	decrement(&readers);
	return ptr;
}

int gk_user_malloc_stats(struct malloc_managed_size *mmsize)
{
	waitForHeapAccess(writers);
	increment(&readers);
	int result = 0;
	memset(mmsize, 0, sizeof(*mmsize));
	for (int index = 0; index < heapCount; ++index) {
		struct malloc_managed_size entry;
		result |= mspace_malloc_stats(heaps[index].space, &entry);
		if (result == 0) {
			mmsize->max_system_size += entry.max_system_size;
			mmsize->current_system_size += entry.current_system_size;
			mmsize->max_inuse_size += entry.max_inuse_size;
			mmsize->current_inuse_size += entry.current_inuse_size;
		}
	}
	decrement(&readers);
	return result;
}

int gk_user_malloc_stats_fast(struct malloc_managed_size *mmsize)
{
	waitForHeapAccess(writers);
	increment(&readers);
	int result = 0;
	memset(mmsize, 0, sizeof(*mmsize));
	for (int index = 0; index < heapCount; ++index) {
		struct malloc_managed_size entry;
		result |= mspace_malloc_stats_fast(heaps[index].space, &entry);
		if (result == 0) {
			mmsize->max_system_size += entry.max_system_size;
			mmsize->current_system_size += entry.current_system_size;
			mmsize->max_inuse_size += entry.max_inuse_size;
			mmsize->current_inuse_size += entry.current_inuse_size;
		}
	}
	decrement(&readers);
	return result;
}

size_t gk_user_malloc_usable_size(void *ptr)
{
	return mspace_malloc_usable_size(ptr);
}

void *gk_realloc_for_memalign(void *ptr, size_t size)
{
	return gk_reallocalign(ptr, size, 16);
}

void operator delete(void *ptr) throw()
{
	if (ptr)
		gk_free(ptr);
}

void operator delete(void *ptr, const std::nothrow_t &) throw()
{
	if (ptr)
		gk_free(ptr);
}

void operator delete[](void *ptr) throw()
{
	if (ptr)
		gk_free(ptr);
}

void operator delete[](void *ptr, const std::nothrow_t &) throw()
{
	if (ptr)
		gk_free(ptr);
}

extern "C" {
extern void *__dso_handle;
int __aeabi_atexit(void *obj, void (*dtor)(void *), void *dso);
}

extern void gk_noop_heap_finalize_stub();

int gk_register_heap_finalize()
{
	return __aeabi_atexit(0, reinterpret_cast<void (*)(void *)>(gaikai_malloc_finalize), __dso_handle);
}

int gk_register_heap_noop()
{
	return __aeabi_atexit(0, reinterpret_cast<void (*)(void *)>(gk_noop_heap_finalize_stub), &__dso_handle);
}
