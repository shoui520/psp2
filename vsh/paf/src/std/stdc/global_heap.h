#ifndef PAF_STD_GLOBAL_HEAP_H
#define PAF_STD_GLOBAL_HEAP_H

#include "../../misc/allocator/heap_allocator.h"

/* operator new(size_t, paf::memory::HeapAllocator *): NULL where there is no heap */
void *_ZnwjPN3paf6memory13HeapAllocatorE(size_t size, HeapAllocator *allocator);
void *_ZnajPN3paf6memory13HeapAllocatorE(size_t size, HeapAllocator *allocator);
void *_ZnwjjPN3paf6memory13HeapAllocatorE(size_t size, size_t alignment,
			  HeapAllocator *allocator);
void *_ZnajjPN3paf6memory13HeapAllocatorE(size_t size, size_t alignment,
			  HeapAllocator *allocator);
void _ZdlPvPN3paf6memory13HeapAllocatorE(void *ptr, HeapAllocator *allocator);
void _ZdaPvPN3paf6memory13HeapAllocatorE(void *ptr, HeapAllocator *allocator);
void _ZdlPvjjPN3paf6memory13HeapAllocatorE(void *ptr, size_t unused1, size_t unused2,
			 HeapAllocator *allocator);
void _ZdaPvjjPN3paf6memory13HeapAllocatorE(void *ptr, size_t unused1, size_t unused2,
			 HeapAllocator *allocator);

HeapAllocator *GlobalHeapConstruct(HeapAllocator *self);
HeapAllocator *GlobalHeapDestruct(HeapAllocator *self);
int GlobalHeapInitialize(void);

#endif
