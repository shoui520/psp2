/*
 * nblargs.h - NBLArgs: the keyed entries NBL hands to Linux (a key, an address and a size,
 * and a parameter string), read there by drivers/char/snsc_nblargs.c
 *
 * The entry and its limits are Sony's <linux/snsc_nblargs.h>'s.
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

/* nblargs.c: nblargs_get's entry n; 0 past the last entry, -1 on an error */
int	nblargs_get __P((int, struct nblargs_entry **));
int	nblargs_set __P((int, struct nblargs_entry *));
int	nblargs_add __P((char *, u_int32_t, u_int32_t, char *));

#endif /* _NBLARGS_H_ */
