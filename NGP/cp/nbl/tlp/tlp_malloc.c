/*
 * tlp_malloc.c - the C library's allocator for the TLP library's OpenSSL (its mem.c): blocks
 * of NBL's second heap, from the BIOS, each with its size kept before it
 */
#include <sys/param.h>

#include "arm/bios.h"
#include "tlp.h"

#define	TLP_BLOCK_ALIGN		8	/* a block's alignment, and the room for its size */

void
tlp_free(ptr)
	void *ptr;
{
	u_int *block;

	if (ptr == NULL)
		return;
	block = (u_int *)(((u_long)ptr - sizeof(u_int)) & ~(TLP_BLOCK_ALIGN - 1));
	bios_sfree(block, *block);
}

void *
tlp_malloc(size)
	u_int size;
{
	u_int *block;

	if (size == 0)
		return (NULL);
	size += TLP_BLOCK_ALIGN;
	if ((block = bios_salloc(size)) == NULL)
		return (NULL);
	*block = size;
	return ((void *)(((u_long)block + sizeof(u_int) + TLP_BLOCK_ALIGN - 1) &
	    ~(TLP_BLOCK_ALIGN - 1)));
}
