/* The allocation functions of the message middleware. */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include "mw_util.h"

namespace msgmw {

void *(*g_malloc)(size_t size) = sce_paf_malloc;
void (*g_free)(void *ptr) = sce_paf_free;

void *Alloc(SceSize size)
{
	return g_malloc(size);
}

void Free(void *ptr)
{
	g_free(ptr);
}

}
