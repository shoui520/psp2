#include "wp_gui_material.h"

#include <gxm.h>
#include <kernel.h>
#include <map>
#include <stdlib.h>

static std::map<void *, SceUID> *g_guiGxmMemMap = NULL;

/* 0x8112f852 */
__attribute__((noinline))
static void *wpGuiPkAllocMemBlock(SceKernelMemBlockType type, size_t align,
				  size_t size, SceGxmMemoryAttribFlags attr)
{
	(void)align;
	SceSize alignedSize = (type == SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW)
		? ((size + 0x3FFFFu) & ~0x3FFFFu)
		: ((size + 0xFFFu) & ~0xFFFu);
	SceUID uid = sceKernelAllocMemBlock("libPK", type, alignedSize, NULL);
	void *base = NULL;
	sceKernelGetMemBlockBase(uid, &base);
	sceGxmMapMemory(base, alignedSize, attr);
	g_guiGxmMemMap->insert(std::make_pair(base, uid));
	return base;
}

/* 0x8112f97a */
__attribute__((noinline))
static void wpGuiPkFreeMemBlock(void *ptr)
{
	if (ptr == NULL)
		return;
	std::map<void *, SceUID>::iterator it = g_guiGxmMemMap->find(ptr);
	if (it != g_guiGxmMemMap->end()) {
		SceUID uid = it->second;
		sceGxmUnmapMemory(ptr);
		sceKernelFreeMemBlock(uid);
		g_guiGxmMemMap->erase(it);
	}
}

struct WpGuiLibcAllocator : public WpGuiAllocatorBase {
	virtual ~WpGuiLibcAllocator() {}
	virtual void *alloc(size_t size) { return malloc(size); }
	virtual void *allocAligned(size_t align, size_t size) { return memalign(align, size); }
	virtual void *realloc(void *ptr, size_t size) { return ::realloc(ptr, size); }
	virtual void free(void *ptr) { ::free(ptr); }
	virtual void *allocArray(size_t size, int tag, int info)
	{
		(void)tag;
		(void)info;
		return malloc(size);
	}
	virtual void *allocAlignedArray(size_t align, size_t size, int tag, int info)
	{
		(void)tag;
		(void)info;
		return memalign(align, size);
	}
	virtual void *reallocArray(void *ptr, size_t size, int tag, int info)
	{
		(void)tag;
		(void)info;
		return ::realloc(ptr, size);
	}
	virtual void freeArray(void *ptr, int tag, int info)
	{
		(void)tag;
		(void)info;
		::free(ptr);
	}
};

struct WpGuiGxmLpddrAllocator : public WpGuiAllocatorBase {
	virtual ~WpGuiGxmLpddrAllocator() {}
	virtual void *alloc(size_t size) { return allocAligned(16u, size); }
	virtual void *allocAligned(size_t align, size_t size)
	{
		return wpGuiPkAllocMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
					    align, size, SCE_GXM_MEMORY_ATTRIB_READ);
	}
	virtual void *realloc(void *ptr, size_t size)
	{
		(void)ptr;
		(void)size;
		return NULL;
	}
	virtual void free(void *ptr) { wpGuiPkFreeMemBlock(ptr); }
	virtual void *allocArray(size_t size, int tag, int info)
	{
		return allocAlignedArray(16u, size, tag, info);
	}
	virtual void *allocAlignedArray(size_t align, size_t size, int tag, int info)
	{
		(void)tag;
		(void)info;
		return wpGuiPkAllocMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
					    align, size, SCE_GXM_MEMORY_ATTRIB_READ);
	}
	virtual void *reallocArray(void *ptr, size_t size, int tag, int info)
	{
		(void)ptr;
		(void)size;
		(void)tag;
		(void)info;
		return NULL;
	}
	virtual void freeArray(void *ptr, int tag, int info)
	{
		(void)tag;
		(void)info;
		wpGuiPkFreeMemBlock(ptr);
	}
};

struct WpGuiGxmCdramAllocator : public WpGuiAllocatorBase {
	virtual ~WpGuiGxmCdramAllocator() {}
	virtual void *alloc(size_t size) { return allocAligned(16u, size); }
	virtual void *allocAligned(size_t align, size_t size)
	{
		return wpGuiPkAllocMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
					    align, size,
					    static_cast<SceGxmMemoryAttribFlags>(
						    SCE_GXM_MEMORY_ATTRIB_READ |
						    SCE_GXM_MEMORY_ATTRIB_WRITE));
	}
	virtual void *realloc(void *ptr, size_t size)
	{
		(void)ptr;
		(void)size;
		return NULL;
	}
	virtual void free(void *ptr) { wpGuiPkFreeMemBlock(ptr); }
	virtual void *allocArray(size_t size, int tag, int info)
	{
		return allocAlignedArray(16u, size, tag, info);
	}
	virtual void *allocAlignedArray(size_t align, size_t size, int tag, int info)
	{
		(void)tag;
		(void)info;
		return wpGuiPkAllocMemBlock(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
					    align, size,
					    static_cast<SceGxmMemoryAttribFlags>(
						    SCE_GXM_MEMORY_ATTRIB_READ |
						    SCE_GXM_MEMORY_ATTRIB_WRITE));
	}
	virtual void *reallocArray(void *ptr, size_t size, int tag, int info)
	{
		(void)ptr;
		(void)size;
		(void)tag;
		(void)info;
		return NULL;
	}
	virtual void freeArray(void *ptr, int tag, int info)
	{
		(void)tag;
		(void)info;
		wpGuiPkFreeMemBlock(ptr);
	}
};

static WpGuiLibcAllocator g_pkLibcAllocator;
static WpGuiGxmLpddrAllocator g_pkLpddrAllocator;
static WpGuiGxmCdramAllocator g_pkCdramAllocator;
