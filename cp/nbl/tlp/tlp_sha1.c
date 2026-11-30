/*
 * tlp_sha1.c - the TLP library's one SHA-1 digest at a time (libkern's SHA-1), its context
 * erased once the digest is taken
 */
#include <sys/param.h>
#include <sys/sha1.h>
#include <lib/libkern/libkern.h>

#include "tlp.h"

static SHA1_CTX sha1_ctx;

int
sha1_final(digest)
	u_char *digest;
{

	SHA1Final(digest, &sha1_ctx);
	memset(&sha1_ctx, 0, sizeof(sha1_ctx));
	return (0);
}

int
sha1_update(data, len)
	const void *data;
	u_int len;
{

	SHA1Update(&sha1_ctx, data, len);
	return (0);
}

int
sha1_init()
{

	SHA1Init(&sha1_ctx);
	return (0);
}
