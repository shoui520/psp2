/* The NP uploader client's heap in the memory its caller gives it. */
#include "np_uploader_internal.h"

static int s_initialized = 0;
static void *s_mspace;

int npHeapInit(SceSize size, void *memory)
{
	if (s_initialized > 0)
		return SCE_NP_ERROR_ALREADY_INITIALIZED;
	s_mspace = sceClibMspaceCreate(memory, size);
	s_initialized = 1;
	return 0;
}

void npHeapTerm(void)
{
	if (s_initialized != 0) {
		sceClibMspaceDestroy(s_mspace);
		s_initialized = 0;
	}
}

void *npHeapMalloc(SceSize size)
{
	return sceClibMspaceMalloc(s_mspace, size);
}

void npHeapFree(void *ptr)
{
	sceClibMspaceFree(s_mspace, ptr);
}
