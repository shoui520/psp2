/*
 * Welcome Park GPU VRAM/LPDDR memory administrator
 * (wp/prog/graphics/src/vrm_admin.cpp).
 */
#include "graphics_sys.h"

#include <cstring>

namespace wp {

static SceSize alignPage(SceSize sz, SceSize align)
{
	return (sz + align - 1U) & ~(align - 1U);
}

bool VrmAdmin::allocGpu(SceSize size, uint32_t memType, uint32_t gxmAttribs, VrmBlock *out)
{
	if (!out || size == 0U)
		return false;
	std::memset(out, 0, sizeof(*out));
	out->uid = -1;

	SceSize align = (memType == WP_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW) ? (256U * 1024U) : 4096U;
	SceSize allocSz = alignPage(size, align);
	SceUID uid = sceKernelAllocMemBlock("WpVrmGpu", memType, (int)allocSz, NULL);
	if (uid < 0)
		return false;

	void *base = NULL;
	if (sceKernelGetMemBlockBase(uid, &base) < 0 || !base) {
		sceKernelFreeMemBlock(uid);
		return false;
	}

	if (sceGxmMapMemory(base, allocSz, gxmAttribs) < 0) {
		sceKernelFreeMemBlock(uid);
		return false;
	}

	out->uid = uid;
	out->addr = base;
	out->size = allocSz;
	out->kind = (memType == WP_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW) ? 1 : 0;
	return true;
}

bool VrmAdmin::allocVertexUsse(SceSize size, VrmBlock *out)
{
	if (!out || size == 0U)
		return false;
	std::memset(out, 0, sizeof(*out));
	out->uid = -1;

	SceSize allocSz = alignPage(size, 4096U);
	SceUID uid = sceKernelAllocMemBlock("WpVrmVUsse", WP_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, (int)allocSz, NULL);
	if (uid < 0)
		return false;

	void *base = NULL;
	if (sceKernelGetMemBlockBase(uid, &base) < 0 || !base) {
		sceKernelFreeMemBlock(uid);
		return false;
	}

	uint32_t offset = 0U;
	if (sceGxmMapVertexUsseMemory(base, allocSz, &offset) < 0) {
		sceKernelFreeMemBlock(uid);
		return false;
	}

	out->uid = uid;
	out->addr = base;
	out->size = allocSz;
	out->usseOffset = offset;
	out->kind = 2;
	return true;
}

bool VrmAdmin::allocFragmentUsse(SceSize size, VrmBlock *out)
{
	if (!out || size == 0U)
		return false;
	std::memset(out, 0, sizeof(*out));
	out->uid = -1;

	SceSize allocSz = alignPage(size, 4096U);
	SceUID uid = sceKernelAllocMemBlock("WpVrmFUsse", WP_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, (int)allocSz, NULL);
	if (uid < 0)
		return false;

	void *base = NULL;
	if (sceKernelGetMemBlockBase(uid, &base) < 0 || !base) {
		sceKernelFreeMemBlock(uid);
		return false;
	}

	uint32_t offset = 0U;
	if (sceGxmMapFragmentUsseMemory(base, allocSz, &offset) < 0) {
		sceKernelFreeMemBlock(uid);
		return false;
	}

	out->uid = uid;
	out->addr = base;
	out->size = allocSz;
	out->usseOffset = offset;
	out->kind = 3;
	return true;
}

void VrmAdmin::freeBlock(VrmBlock *blk)
{
	if (!blk || blk->uid < 0)
		return;
	if (blk->addr) {
		if (blk->kind == 2)
			sceGxmUnmapVertexUsseMemory(blk->addr);
		else if (blk->kind == 3)
			sceGxmUnmapFragmentUsseMemory(blk->addr);
		else
			sceGxmUnmapMemory(blk->addr);
	}
	sceKernelFreeMemBlock(blk->uid);
	std::memset(blk, 0, sizeof(*blk));
	blk->uid = -1;
}

} /* namespace wp */
