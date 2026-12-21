/*
 * np_sns_fb_heap.cpp
 * Allocator, base class, mutex, and lock guard for SceNpSnsFb
 * (3.650.011-CEX: 0x813F85B4..0x813F891F).
 */
#include "np_sns_fb_internal.h"
#include <kernel/sysmem.h>

extern "C" {
extern void *sceClibMspaceMalloc(void *mspace, SceSize size);
extern void sceClibMspaceFree(void *mspace, void *ptr);
extern int sceKernelFreeMemBlock(SceUID uid);
}

namespace sce {
namespace Np {
namespace SnsFb {

static int s_useCallback = 0;
static int s_externalMspace = 0;
static int s_allocCount = 0;
static AllocFn s_allocFn = NULL;
static FreeFn s_freeFn = NULL;
static void *s_mspace = NULL;
static SceUID s_memblockUid = -1;

__attribute__((noinline)) SnsFbHeapObject::SnsFbHeapObject()
{
}

__attribute__((noinline)) SnsFbHeapObject::~SnsFbHeapObject()
{
}

void *SnsFbHeapObject::operator new(SceSize size)
{
	return snsFbMalloc(size);
}

void SnsFbHeapObject::operator delete(void *ptr)
{
	snsFbFree(ptr);
}

int snsFbHeapInitCallback(AllocFn allocFn, FreeFn freeFn)
{
	s_useCallback = 1;
	s_allocFn = allocFn;
	s_freeFn = freeFn;
	s_externalMspace = 0;
	s_mspace = NULL;
	s_allocCount = 0;
	s_memblockUid = -1;
	if (allocFn == NULL || freeFn == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return 0;
}

void snsFbHeapTerm(void)
{
	if (s_useCallback != 0) {
		s_allocFn = NULL;
		s_freeFn = NULL;
		s_allocCount = 0;
	} else if (s_externalMspace != 0) {
		if (s_mspace != NULL) {
			struct MspaceStats stats;
			sceClibMspaceMallocStats(s_mspace, &stats);
			sceClibMspaceDestroy(s_mspace);
			s_allocCount = 0;
		}
		s_mspace = NULL;
	} else {
		if (s_mspace != NULL) {
			struct MspaceStats stats;
			sceClibMspaceMallocStats(s_mspace, &stats);
			sceClibMspaceDestroy(s_mspace);
			s_allocCount = 0;
			if (s_memblockUid != 0) {
				s_mspace = NULL;
				sceKernelFreeMemBlock(s_memblockUid);
				s_memblockUid = 0;
			}
		}
		s_mspace = NULL;
	}
}

__attribute__((noinline)) void *snsFbMalloc(SceSize size)
{
	void *ptr;
	if (s_useCallback != 0) {
		if (s_allocFn == NULL) {
			return NULL;
		}
		ptr = s_allocFn(size);
		if (ptr == NULL) {
			return NULL;
		}
	} else {
		if (s_mspace == NULL) {
			return NULL;
		}
		ptr = sceClibMspaceMalloc(s_mspace, size);
		if (ptr == NULL) {
			struct MspaceStats stats;
			sceClibMspaceMallocStats(s_mspace, &stats);
			return NULL;
		}
	}
	s_allocCount++;
	return ptr;
}

__attribute__((noinline)) void snsFbFree(void *ptr)
{
	if (s_useCallback != 0) {
		s_allocCount--;
		if (s_freeFn != NULL) {
			s_freeFn(ptr);
		}
	} else {
		s_allocCount--;
		if (s_mspace != NULL) {
			sceClibMspaceFree(s_mspace, ptr);
		}
	}
}

SnsFbMutex::SnsFbMutex(const char *name)
{
	sceKernelCreateLwMutex(&m_work, name, 2u, 0, NULL);
}

SnsFbMutex::~SnsFbMutex()
{
	sceKernelDeleteLwMutex(&m_work);
}

__attribute__((noinline)) void SnsFbMutex::Lock(void)
{
	sceKernelLockLwMutex(&m_work, 1, NULL);
}

__attribute__((noinline)) void SnsFbMutex::Unlock(void)
{
	sceKernelUnlockLwMutex(&m_work, 1);
}

SnsFbLockGuard::SnsFbLockGuard(SnsFbMutex *mutex)
	: m_mutex(mutex)
{
	if (m_mutex != NULL) {
		m_mutex->Lock();
	}
}

SnsFbLockGuard::~SnsFbLockGuard()
{
	if (m_mutex != NULL) {
		m_mutex->Unlock();
	}
}

} /* namespace SnsFb */
} /* namespace Np */
} /* namespace sce */
