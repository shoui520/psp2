#include <sys/param.h>

#include "stand.h"
#include "mpool.h"

/*
 * The pool `mp' of the `size' bytes below `top'.
 */
void
mpool_init(mp, top, size)
	struct mpool *mp;
	u_long top, size;
{
	mp->mpl_top = top;
	mp->mpl_bottom = top - size;
	mp->mpl_next = top;
}

/*
 * A block of `size' bytes (at least 8) from `mp', aligned to `align' (0: to the power of two
 * the size rounds up to); NULL and errno when the pool is used up.
 */
void *
mpool_alloc(mp, size, align)
	struct mpool *mp;
	u_long size, align;
{
	u_long p, bit;
	int shift;

	if (size == 0) {
		errno = EINVAL;
		return (NULL);
	}
	if (align == 0) {
		if (size < 8)
			size = 8;
		for (shift = 0, bit = 1; shift < 32; shift++, bit <<= 1)
			if (bit >= size)
				break;
		align = 1 << shift;
	}
	p = (mp->mpl_next - size) & -align;
	if (p < mp->mpl_bottom) {
		errno = ENOMEM;
		return (NULL);
	}
	mp->mpl_next = p;
	return ((void *)p);
}
