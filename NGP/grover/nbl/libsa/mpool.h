/*
 * A pool of memory handed out from its top down, never given back
 */
#ifndef _MPOOL_H_
#define _MPOOL_H_

struct mpool {
	u_long	mpl_top;	/* where it ends */
	u_long	mpl_bottom;	/* where it starts */
	u_long	mpl_next;	/* the last block handed out */
};

void	mpool_init __P((struct mpool *, u_long, u_long));
void	*mpool_alloc __P((struct mpool *, u_long, u_long));

#endif /* _MPOOL_H_ */
