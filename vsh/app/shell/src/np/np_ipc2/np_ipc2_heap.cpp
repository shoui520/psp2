/*
 * np_ipc2_heap.cpp
 * Heap and allocator wrappers for SceShell np_ipc2 server.
 *
 * Addresses (3.650.011-CEX):
 *   InitHeap              0x813b6b64
 *   TermHeap              0x813b6b86
 *   GetAllocator          0x813b6b96
 *   GetAllocatorWithError 0x813b6bb2
 *   Alloc                 0x813b6bd6
 *   Free                  0x813b6bec
 */
#include "np_ipc2_internal.h"

namespace sce {
namespace Np {
namespace Ipc2 {

static NpIpc2Allocator s_allocator;
static NpIpc2AllocatorWithError s_allocatorWithError;
static NpIpc2Heap s_heap;

int InitHeap(SceSize size)
{
	int ret = SceNpCommonPs4_39CF37A2(&s_heap, size, "SceNpIpc2ServerHeap");
	return (ret >= 0) ? 0 : ret;
}

void TermHeap(void)
{
	SceNpCommonPs4_C52C787A(&s_heap);
}

NpIpc2Allocator *GetAllocator(void)
{
	SceNpCommonPs4_EDB4C46E(&s_heap, &s_allocator);
	return &s_allocator;
}

NpIpc2AllocatorWithError *GetAllocatorWithError(void)
{
	SceNpCommonPs4_5A6F85BC(&s_heap, SCE_NP_IPC2_ERROR_OUT_OF_MEMORY, &s_allocatorWithError);
	return &s_allocatorWithError;
}

void *Alloc(SceSize size)
{
	return SceNpCommonPs4_EB6E37A8(&s_heap.mspace, size);
}

void Free(void *pointer)
{
	SceNpCommonPs4_1514F370(&s_heap.mspace, pointer);
}

} /* namespace Ipc2 */
} /* namespace Np */
} /* namespace sce */
