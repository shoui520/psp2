#include <sys/param.h>

#include "stand.h"
#include "mpool.h"
#include "nbl_mach.h"

/*
 * The system memory: the pool below NBL (nbl_mach.sysmem_top), from which the platform
 * reserves what it keeps for the next program (the NBLArgs, the boot times).
 */

static struct mpool sysmem;

/*
 * `size' bytes aligned to `align', or NULL.
 */
void *
sysmem_alloc(size, align)
	u_long size, align;
{
	return (mpool_alloc(&sysmem, size, align));
}

/*
 * Make the `size' bytes below nbl_mach.sysmem_top the pool.
 */
void
sysmem_init(size)
	u_long size;
{
	mpool_init(&sysmem, nbl_mach.sysmem_top, size);
}
