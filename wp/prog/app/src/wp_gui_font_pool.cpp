#include "wp_gui_font_pool.h"

#include <string.h>
#include <ult.h>

extern void *wpFontEngineInit(void *mem, const void *params);

WpGuiFontProxyBase *g_ultAlloc;
static void *g_ultPoolWorkArea;
static SceUltWaitingQueueResourcePool g_ultPool;

int wpUltPoolInit(WpGuiFontProxyBase *alloc)
{
	WpGuiFontProxyBase *cur = g_ultAlloc;
	if (alloc != NULL) {
		g_ultAlloc = alloc;
		cur = alloc;
	}
	uint32_t workAreaSize = sceUltWaitingQueueResourcePoolGetWorkAreaSize(8, 3);
	void *workArea = cur->alloc(workAreaSize);
	g_ultPoolWorkArea = workArea;
	memset(&g_ultPool, 0, sizeof(g_ultPool));
	return sceUltWaitingQueueResourcePoolCreate(&g_ultPool, "resource pool", 8, 3,
						    workArea, NULL);
}

void wpUltPoolTerm()
{
	sceUltWaitingQueueResourcePoolDestroy(&g_ultPool);
	g_ultAlloc->free(g_ultPoolWorkArea);
}

void *wpUltCreateFontEngine(const void *params)
{
	void *mem = wpUltAllocA(0x340);
	if (mem != NULL)
		return wpFontEngineInit(mem, params);
	return NULL;
}

void wpUltFreeA(void *ptr)
{
	g_ultAlloc->free(ptr);
}

__attribute__((noinline)) void *wpUltAllocA(size_t size)
{
	return g_ultAlloc->alloc(size);
}

void *wpUltAllocB(size_t size)
{
	return g_ultAlloc->alloc(size);
}

void wpUltFreeB(void *ptr)
{
	g_ultAlloc->free(ptr);
}

int *wpUltResetHandle(int *handle)
{
	*handle = 0;
	return handle;
}
