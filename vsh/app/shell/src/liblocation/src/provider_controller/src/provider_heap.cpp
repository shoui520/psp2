/*
 * provider_heap.cpp: custom libc allocator (malloc/free/operator new/delete),
 * PAF stdc wrappers, printf redirect to LocationLogger, and static-libc/unwinder hooks
 * for SceLibLocationProvider (vs0_tarpatch:vsh/shell/liblocation_provider.suprx).
 */
#define SHELL_SKIP_LSDB_KEYS_INIT
#include <stddef.h>
#include <stdarg.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <allocator/heap_allocator.h>
#include "../../location_service/location_internal.h"

namespace std {
struct nothrow_t {};
extern const nothrow_t nothrow = {};
}

#define PRE_HEAP_SLOTS	10

static int s_preHeapCursor = -1;
static int s_preHeapCount = 0;
static void *s_preHeapPtrs[PRE_HEAP_SLOTS];

static inline void *mallocImpl(size_t size)
{
	if (g_locationHeap != NULL)
		return g_locationHeap->sce_paf_malloc(size);

	void *ptr = sce_paf_malloc(size);

	if (ptr != NULL) {
		int stored = 0;
		int attempts = 0;

		do {
			if (attempts >= PRE_HEAP_SLOTS)
				break;
			int next = (s_preHeapCursor == PRE_HEAP_SLOTS - 1) ? 0
									   : (s_preHeapCursor + 1);

			s_preHeapCursor = next;
			if (s_preHeapPtrs[next] == NULL) {
				s_preHeapCount++;
				s_preHeapPtrs[next] = ptr;
				stored = 1;
			}
			attempts++;
		} while (stored == 0);
	}
	return ptr;
}

static inline void freeImpl(void *ptr)
{
	if (ptr != NULL) {
		int idx = 0;
		int checked = 0;
		int found = 0;
		void **slot = s_preHeapPtrs;

		do {
			if (checked >= s_preHeapCount)
				break;
			if (*slot != NULL) {
				if (*slot == ptr) {
					s_preHeapCount--;
					*slot = NULL;
					found = 1;
				}
				checked++;
			}
			slot++;
			idx++;
		} while (found == 0);
		if (found != 0 && idx - 1 >= 0) {
			sce_paf_free(ptr);
			return;
		}
	}
	paf::memory::HeapAllocator *heap = g_locationHeap;

	heap->sce_paf_free(ptr);
	heap->sce_paf_mtrim();
}

extern "C" {

int main(void)
{
	return 0;
}

void _fini(void)
{
}

void _MallocInit(void)
{
}

void _MallocTerm(void)
{
}

void *malloc(size_t size)
{
	return mallocImpl(size);
}

void free(void *ptr)
{
	freeImpl(ptr);
}

int vsnprintf(char *dst, size_t max, const char *fmt, va_list args)
{
	return sce_paf_vsnprintf(dst, max, fmt, args);
}

int snprintf(char *dst, size_t max, const char *fmt, ...)
{
	va_list args;
	int ret;

	va_start(args, fmt);
	ret = sce_paf_vsnprintf(dst, max, fmt, args);
	va_end(args);
	return ret;
}

size_t strlen(const char *s)
{
	return sce_paf_strlen(s);
}

void *memchr(const void *src, int ch, size_t length)
{
	return sce_paf_memchr(src, ch, length);
}

void *memmove(void *dst, const void *src, size_t len)
{
	return sce_paf_memmove(dst, src, len);
}

int memcmp(const void *lhs, const void *rhs, size_t n)
{
	return sce_paf_memcmp(lhs, rhs, n);
}

int printf(const char *fmt, ...)
{
	va_list args;
	int ret = 0;

	va_start(args, fmt);
	if (g_locationLogger != NULL)
		ret = g_locationLogger->VLog(1, fmt, args);
	va_end(args);
	return ret;
}

} /* extern "C" */

void *operator new(size_t size)
{
	return mallocImpl(size);
}

void *operator new[](size_t size)
{
	return mallocImpl(size);
}

void *operator new(size_t size, const std::nothrow_t &) throw()
{
	return mallocImpl(size);
}

void operator delete(void *ptr) throw()
{
	freeImpl(ptr);
}

void operator delete[](void *ptr) throw()
{
	freeImpl(ptr);
}
