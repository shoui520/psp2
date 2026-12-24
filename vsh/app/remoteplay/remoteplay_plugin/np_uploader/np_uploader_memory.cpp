/* The NP uploader client's memory, from its own heap. */
#include "np_uploader_internal.h"

static SceUInt8 s_initialized = 0;

int npMemoryInit(void)
{
	if (s_initialized == 1)
		return SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;
	s_initialized = 1;
	return 0;
}

int npMemoryTerm(void)
{
	if (s_initialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	s_initialized = 0;
	return 0;
}

void *npMalloc(SceSize size)
{
	return npHeapMalloc(size);
}

void npFree(void *ptr)
{
	npHeapFree(ptr);
}
