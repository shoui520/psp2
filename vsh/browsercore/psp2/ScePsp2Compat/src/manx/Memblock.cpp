#include <manx/Memblock.h>

#include <stdint.h>
#include <stdlib.h>

typedef int32_t SceUID;
typedef uint32_t SceSize;

struct SceKernelAllocMemBlockOpt {
	SceSize size;
	uint32_t attr;
	SceSize alignment;
	SceUID uidBaseBlock;
	const char *strBaseBlockName;
};

extern "C" {
int sceKernelSyncVMDomain(SceUID uid, void *data, SceSize size);
int sceKernelOpenVMDomain(void);
int sceKernelCloseVMDomain(void);
SceUID sceKernelAllocMemBlock(const char *name, uint32_t type, SceSize size, SceKernelAllocMemBlockOpt *opt);
SceUID sceKernelAllocMemBlockForVM(const char *name, SceSize size);
int sceKernelGetMemBlockBase(SceUID uid, void **base);
SceUID sceKernelFindMemBlockByAddr(const void *addr, SceSize size);
int sceKernelFreeMemBlock(SceUID uid);
}

SceUID s_vmMemBlockUid = -1;
static volatile unsigned int s_vmOpenCount = 0;

namespace Manx {

void Memblock::cacheFlush(void *addr, size_t size)
{
	uintptr_t alignedAddr = reinterpret_cast<uintptr_t>(addr) & ~static_cast<uintptr_t>(0x1f);
	size_t alignedSize = ((size + 0x1f) & ~static_cast<size_t>(0x1f))
		+ ((reinterpret_cast<uintptr_t>(addr) & 0x1f) != 0 ? 0x20 : 0);
	if (sceKernelSyncVMDomain(s_vmMemBlockUid, reinterpret_cast<void *>(alignedAddr), alignedSize) != 0)
		abort();
}

void Memblock::setWritable(bool writable)
{
	if (writable) {
		unsigned int prev;
		do {
			prev = __ldrex(&s_vmOpenCount);
		} while (__strex(prev + 1, &s_vmOpenCount) != 0);
		if (prev == 0 && sceKernelOpenVMDomain() != 0)
			abort();
	} else {
		unsigned int next;
		do {
			next = __ldrex(&s_vmOpenCount) - 1;
		} while (__strex(next, &s_vmOpenCount) != 0);
		if (next == 0 && sceKernelCloseVMDomain() != 0)
			abort();
	}
}

void *Memblock::allocate(size_t alignment, size_t size, bool executable)
{
	SceUID uid;
	if (executable) {
		uid = sceKernelAllocMemBlockForVM("ManxMemblockRX", size);
		s_vmMemBlockUid = uid;
	} else {
		SceKernelAllocMemBlockOpt opt;
		opt.size = sizeof(SceKernelAllocMemBlockOpt);
		opt.attr = 4;
		opt.alignment = (alignment != 0) ? alignment : 4096;
		uid = sceKernelAllocMemBlock("ManxMemblockRW", 0x0c20d060u, size, &opt);
	}

	if (uid < 0)
		return 0;

	void *base = 0;
	if (sceKernelGetMemBlockBase(uid, &base) < 0)
		return 0;
	return base;
}

void Memblock::deallocate(void *addr, size_t size)
{
	SceUID uid = sceKernelFindMemBlockByAddr(addr, size);
	if (uid < 0)
		abort();
	if (sceKernelFreeMemBlock(uid) != 0)
		abort();
}

} // namespace Manx
