/* libSceHmac's HMAC-MD5 (the SDK's md5.o) */
#include <libmd5.h>
#include "priv.h"

static SceUInt32 _sceHmacMd5GetBlockSize(const void *pContext)
{
	(void)pContext;
	return SCE_MD5_BLOCK_SIZE;
}

static SceUInt32 _sceHmacMd5GetDigestSize(const void *pContext)
{
	(void)pContext;
	return SCE_MD5_DIGEST_SIZE;
}

static const SceHmacHashAlgorithm s_hashMd5 = {
	sizeof(SceMd5Context),
	_sceHmacMd5GetBlockSize,
	_sceHmacMd5GetDigestSize,
	sceMd5Digest,
	(SceInt32 (*)(void *))sceMd5BlockInit,
	(SceInt32 (*)(void *, const void *, SceUInt32))sceMd5BlockUpdate,
	(SceInt32 (*)(void *, SceUChar8 *))sceMd5BlockResult,
};

SceInt32 sceHmacMd5Digest(const void *secretkey, SceUInt32 keylen, const void *plain,
			  SceUInt32 datalen, SceUChar8 *digest)
{
	return _sceHmacCommonDigest(secretkey, keylen, plain, datalen, digest, &s_hashMd5);
}

SceInt32 sceHmacMd5BlockInit(void *pContext, const void *secretkey, SceUInt32 keylen)
{
	return _sceHmacCommonBlockInit(pContext, secretkey, keylen, &s_hashMd5);
}

SceInt32 sceHmacMd5BlockUpdate(void *pContext, const void *plain, SceUInt32 len)
{
	return _sceHmacCommonBlockUpdate(pContext, plain, len, &s_hashMd5);
}

SceInt32 sceHmacMd5BlockResult(void *pContext, SceUChar8 *digest)
{
	return _sceHmacCommonBlockResult(pContext, digest, &s_hashMd5);
}
