/*
 * hmac.c - HMAC (RFC 2104) over the TLP library's message digests: SHA-1 only
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "hmac.h"

#define	HMAC_IPAD		0x36
#define	HMAC_OPAD		0x5c

#define	SHA1_DIGEST_LENGTH	20
#define	SHA1_BLOCK_LENGTH	64

static int
hmac_md_init(ctx, type)
	struct hmac_ctx *ctx;
	int type;
{
	int ret = -1;

	switch (type) {
	case HMAC_SHA1:
		SHA1Init(&ctx->sha1);
		ctx->digest_size = SHA1_DIGEST_LENGTH;
		ctx->block_size = SHA1_BLOCK_LENGTH;
		ctx->type = type;
		ret = 0;
		break;
	}
	return (ret);
}

static int
hmac_md_final(ctx, md)
	struct hmac_ctx *ctx;
	u_char *md;
{
	int ret = -1;

	switch (ctx->type) {
	case HMAC_SHA1:
		SHA1Final(md, &ctx->sha1);
		ret = 0;
		break;
	}
	return (ret);
}

/* the message's next `len' bytes */
int
hmac_update(ctx, data, len)
	struct hmac_ctx *ctx;
	const void *data;
	u_int len;
{
	int ret = -1;

	switch (ctx->type) {
	case HMAC_SHA1:
		SHA1Update(&ctx->sha1, data, len);
		ret = 0;
		break;
	}
	return (ret);
}

/* the HMAC: the digest of the outer pad and the inner digest */
int
hmac_final(ctx, mac)
	struct hmac_ctx *ctx;
	u_char *mac;
{
	int i;

	hmac_md_final(ctx, ctx->md);
	memset(ctx->opad, HMAC_OPAD, ctx->block_size);
	for (i = 0; i < ctx->key_len; i++)
		ctx->opad[i] ^= ctx->key[i];
	if (hmac_md_init(ctx, ctx->type) != 0 ||
	    hmac_update(ctx, ctx->opad, ctx->block_size) != 0 ||
	    hmac_update(ctx, ctx->md, ctx->digest_size) != 0 || hmac_md_final(ctx, mac) != 0)
		return (-1);
	return (0);
}

/* the context for digest `type' under `key', with the inner pad hashed */
int
hmac_init(ctx, type, key, len)
	struct hmac_ctx *ctx;
	int type;
	const u_char *key;
	int len;
{
	int i;

	memset(ctx, 0, sizeof(*ctx));
	if (hmac_md_init(ctx, type) != 0)
		return (-1);
	if (len > ctx->block_size) {
		hmac_update(ctx, key, len);
		hmac_md_final(ctx, ctx->key);
		ctx->key_len = ctx->digest_size;
		hmac_md_init(ctx, type);
	} else {
		ctx->key_len = len;
		memset(ctx->key, 0, ctx->block_size);
		memcpy(ctx->key, key, len);
	}
	memset(ctx->ipad, HMAC_IPAD, ctx->block_size);
	for (i = 0; i < ctx->key_len; i++)
		ctx->ipad[i] ^= ctx->key[i];
	if (hmac_update(ctx, ctx->ipad, ctx->block_size) != 0)
		return (-1);
	return (0);
}
