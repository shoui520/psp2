#include "model_resources.h"

#include <stddef.h>
#include <stdint.h>

#include "sh_heap.h"

extern "C" {
void *mspace_create(void *base, size_t capacity);
void *mspace_memalign(void *msp, size_t alignment, size_t bytes);
void mspace_free(void *msp, void *mem);
}

namespace JfConcurrent {
class LwMutex {
public:
	LwMutex(const char *name);
	~LwMutex();
	uint32_t m_words[8];
};
extern LwMutex g_charaTextureAllocLock;
}
using JfConcurrent::g_charaTextureAllocLock;

struct WpTextureAllocatorSlot {
	void *(*m_alloc)(unsigned int size, unsigned int alignment, unsigned int offset);
	void (*m_free)(void *ptr, void *table, unsigned int offset);
	const char *m_name;
};

extern "C++" {
int wpCharaTextureAllocLock(unsigned int *lock);
int wpCharaTextureAllocUnlock(unsigned int *lock);
}
unsigned char g_charaTextureAllocatorInitialized;

WpTextureAllocatorSlot *g_charaTextureAllocTable;
unsigned int g_charaTextureAllocTableCount;

void *g_charaTextureAllocMspaceDefault;
void *g_charaTextureAllocMspaceShader;
void *g_charaTextureAllocMspaceCdram;
void *g_charaTextureAllocMspaceLpddr;

void *g_charaTextureAllocStorageDefault;
void *g_charaTextureAllocStorageShader;
void *g_charaTextureAllocStorageCdram;
void *g_charaTextureAllocStorageLpddr;

static void *wpTextureAllocDefault(unsigned int size, unsigned int alignment, unsigned int offset)
{
	(void)offset;
	return mspace_memalign(g_charaTextureAllocMspaceDefault, alignment, size);
}

static void wpTextureFreeDefault(void *ptr, void *table, unsigned int offset)
{
	(void)table;
	(void)offset;
	mspace_free(g_charaTextureAllocMspaceDefault, ptr);
}

static void *wpTextureAllocShader(unsigned int size, unsigned int alignment, unsigned int offset)
{
	(void)offset;
	return mspace_memalign(g_charaTextureAllocMspaceShader, alignment, size);
}

static void wpTextureFreeShader(void *ptr, void *table, unsigned int offset)
{
	(void)table;
	(void)offset;
	mspace_free(g_charaTextureAllocMspaceShader, ptr);
}

static void *wpTextureAllocCdram(unsigned int size, unsigned int alignment, unsigned int offset)
{
	(void)offset;
	return mspace_memalign(g_charaTextureAllocMspaceCdram, alignment, size);
}

static void wpTextureFreeCdram(void *ptr, void *table, unsigned int offset)
{
	(void)table;
	(void)offset;
	mspace_free(g_charaTextureAllocMspaceCdram, ptr);
}

static void *wpTextureAllocLpddr(unsigned int size, unsigned int alignment, unsigned int offset)
{
	(void)offset;
	return mspace_memalign(g_charaTextureAllocMspaceLpddr, alignment, size);
}

static void wpTextureFreeLpddr(void *ptr, void *table, unsigned int offset)
{
	(void)table;
	(void)offset;
	mspace_free(g_charaTextureAllocMspaceLpddr, ptr);
}

const char g_charaTextureAllocNameDefault[8] = "Default";
const char g_charaTextureAllocNameShader[8] = "Shader ";
const char g_charaTextureAllocNameCdram[8] = "CDRAM  ";
const char g_charaTextureAllocNameLpddr[8] = "LPDDR  ";

static const WpTextureAllocatorSlot g_charaTextureAllocatorSlots[4] = {
	{ wpTextureAllocDefault, wpTextureFreeDefault, g_charaTextureAllocNameDefault },
	{ wpTextureAllocShader, wpTextureFreeShader, g_charaTextureAllocNameShader },
	{ wpTextureAllocCdram, wpTextureFreeCdram, g_charaTextureAllocNameCdram },
	{ wpTextureAllocLpddr, wpTextureFreeLpddr, g_charaTextureAllocNameLpddr },
};

__attribute__((noinline)) unsigned int *wpCharaSetTextureAllocatorTable(WpTextureAllocatorSlot *table,
	unsigned int count)
{
	g_charaTextureAllocTable = table;
	g_charaTextureAllocTableCount = count;
	return &g_charaTextureAllocTableCount;
}

__attribute__((noinline)) unsigned int *wpCharaInitTextureAllocator(unsigned int defaultSize,
	unsigned int shaderSize, unsigned int cdramSize, unsigned int lpddrSize)
{
	unsigned int defaultBytes = defaultSize ? defaultSize : 0x100000;
	unsigned int shaderBytes = shaderSize ? shaderSize : 0x100000;
	unsigned int cdramBytes = cdramSize ? cdramSize : 0x1000000;
	unsigned int lpddrBytes = lpddrSize ? lpddrSize : 0x2000000;
	g_charaTextureAllocStorageDefault = g_wpHeaps[4].mHeap.allocateAligned(0x80, defaultBytes);
	g_charaTextureAllocStorageShader = g_wpHeaps[4].mHeap.allocateAligned(0x80, shaderBytes);
	g_charaTextureAllocStorageCdram = g_wpHeaps[2].mHeap.allocateAligned(0x10, cdramBytes);
	g_charaTextureAllocStorageLpddr = g_wpHeaps[0].mHeap.allocateAligned(0x10, lpddrBytes);
	g_charaTextureAllocMspaceDefault = mspace_create(g_charaTextureAllocStorageDefault, defaultBytes);
	g_charaTextureAllocMspaceShader = mspace_create(g_charaTextureAllocStorageShader, shaderBytes);
	g_charaTextureAllocMspaceCdram = mspace_create(g_charaTextureAllocStorageCdram, cdramBytes);
	g_charaTextureAllocMspaceLpddr = mspace_create(g_charaTextureAllocStorageLpddr, lpddrBytes);
	return wpCharaSetTextureAllocatorTable(
		(WpTextureAllocatorSlot *)g_charaTextureAllocatorSlots, 4);
}

void *wpCharaAllocTextureMem(unsigned int size, unsigned int alignment, int mode)
{
	wpCharaTextureAllocLock((unsigned int *)&g_charaTextureAllocLock);
	WpTextureAllocatorSlot *slot = &g_charaTextureAllocTable[mode];
	void *result = slot->m_alloc(size, alignment,
		(unsigned int)mode * sizeof(WpTextureAllocatorSlot));
	wpCharaTextureAllocUnlock((unsigned int *)&g_charaTextureAllocLock);
	return result;
}

void wpCharaFreeTextureObject(void *ptr, int mode)
{
	wpCharaTextureAllocLock((unsigned int *)&g_charaTextureAllocLock);
	WpTextureAllocatorSlot *slot = &g_charaTextureAllocTable[mode];
	slot->m_free(ptr, g_charaTextureAllocTable,
		(unsigned int)mode * sizeof(WpTextureAllocatorSlot));
	wpCharaTextureAllocUnlock((unsigned int *)&g_charaTextureAllocLock);
}

int wpCharaInitShaderEnv(unsigned int defaultSize, unsigned int shaderSize,
	unsigned int cdramSize, unsigned int lpddrSize)
{
	if (g_charaTextureAllocatorInitialized != 0)
		return -2;
	wpCharaInitTextureAllocator(defaultSize, shaderSize, cdramSize, lpddrSize);
	g_charaTextureAllocatorInitialized = 1;
	return 0;
}
