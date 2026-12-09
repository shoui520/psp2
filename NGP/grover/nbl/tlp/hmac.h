/*
 * hmac.h - the TLP library's HMAC (hmac.c): a message digest's context, keyed
 */
#ifndef _NBL_TLP_HMAC_H_
#define _NBL_TLP_HMAC_H_

#include <sys/sha1.h>

#define	HMAC_SHA1		1	/* the one digest */

#define	HMAC_BLOCK_MAX		128	/* the largest digest block */
#define	HMAC_DIGEST_MAX		64

struct hmac_ctx {
	int		type;			/* HMAC_SHA1 */
	u_char		ipad[HMAC_BLOCK_MAX];	/* the key XOR 0x36 */
	u_char		opad[HMAC_BLOCK_MAX];	/* the key XOR 0x5c */
	u_char		key[HMAC_BLOCK_MAX];	/* the key, or the digest of a longer one */
	u_char		md[HMAC_DIGEST_MAX];	/* the inner digest */
	int		block_size;
	int		digest_size;
	int		key_len;
	SHA1_CTX	sha1;
};

/* 0, or -1 for a digest other than HMAC_SHA1 */
int	hmac_init __P((struct hmac_ctx *, int, const u_char *, int));
int	hmac_update __P((struct hmac_ctx *, const void *, u_int));
int	hmac_final __P((struct hmac_ctx *, u_char *));

#endif /* !_NBL_TLP_HMAC_H_ */
