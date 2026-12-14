/*
 * nblargs.h - NBLArgs: the keyed entries NBL hands to Linux (a key, an address and a size,
 * and a parameter string), read there by drivers/char/snsc_nblargs.c
 *
 * The entry, the region and their limits are Sony's <linux/snsc_nblargs.h>'s.
 */
#ifndef _NBLARGS_H_
#define _NBLARGS_H_

#define	NBLARGS_KEY_LEN		32
#define	NBLARGS_PARAM_LEN	32
#define	NBLARGS_NUM_TABLE	50

struct nblargs_entry {
	char		key[NBLARGS_KEY_LEN];
	u_int32_t	keylen;		/* if 0 then this whole entry is invalid */
	u_int32_t	addr;
	u_int32_t	size;
	char		param[NBLARGS_PARAM_LEN];
	u_int32_t	paramlen;	/* if 0 then param is invalid */
};

#define	NBLARGS_MAGIC	0x4e626c41	/* "NblA" */

/* the region the entries are in: the entries from pHead, the next free one, the end */
struct nblargs {
	u_int32_t		magic;
	struct nblargs_entry	*pHead;
	struct nblargs_entry	*pNext;
	struct nblargs_entry	*pMax;
	struct nblargs_entry	first_entry;
};

/*
 * platform.c: the sysmem the entries' data is kept in ("NBLArgs param"): the SDM info
 * (sdm_nblargs.c, SDM_NBLARGS_SIZE bytes), then NBL's version (nblver_nblargs.c)
 */
extern char *nblargs_param;

/* nblargs.c: nblargs_get's entry n; 0 past the last entry, -1 on an error */
int	nblargs_add __P((char *, u_int32_t, u_int32_t, char *));
int	nblargs_set __P((u_int, struct nblargs_entry *));
int	nblargs_get __P((u_int, struct nblargs_entry **));
int	nblargs_set_key __P((char *, u_int32_t, u_int32_t, char *));
int	nblargs_get_key __P((char *, struct nblargs_entry *));
void	nblargs_init __P((void *));

#endif /* _NBLARGS_H_ */
