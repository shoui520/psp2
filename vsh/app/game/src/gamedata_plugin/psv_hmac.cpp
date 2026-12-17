/*
 * SceGameDataPlugin: PSV/VMP HMAC-SHA1 & AES-CBC key derivation
 * (0x810db1ac..0x810db51a, 0x810db8b0..0x810dbc2a).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <string.h>
#include <sbl/libaes.h>
#include <libsha1.h>

extern uint32_t gamedataVmcSafeDiv(uint32_t num, uint32_t denom);

typedef struct PsvAesCbcContext {
	SceAesContext aes;
	uint8_t iv[32];
} PsvAesCbcContext;

typedef struct PsvHmacContext {
	SceSha1Context sha1;
	uint8_t innerDigest[20];
	uint8_t keyPad[64];
	uint8_t pad[4];
} PsvHmacContext;

static const uint8_t s_psvIv[16] = {
	0xB3, 0x0F, 0xFE, 0xED, 0xB7, 0xDC, 0x5E, 0xB7,
	0x13, 0x3D, 0xA6, 0x0D, 0x1B, 0x6B, 0x2C, 0xDC,
};

static const uint8_t s_psvKey[16] = {
	0xAB, 0x5A, 0xBC, 0x9F, 0xC1, 0xF4, 0x9D, 0xE6,
	0xA0, 0x51, 0xDB, 0xAE, 0xFA, 0x51, 0x88, 0x59,
};

static uint8_t s_seedCounter = 0;

int32_t psvStubZero0(void)
{
	return 0;
}

int32_t psvExternalDerive(int32_t mode, const void *iv, void *buf)
{
	(void)mode;
	(void)iv;
	(void)buf;
	return 0;
}

int32_t psvAesCbcEncrypt(uint8_t *dst, const uint8_t *src, uint32_t len,
			 const void *key, int32_t keyBits, const uint8_t *iv)
{
	(void)keyBits;
	PsvAesCbcContext ctx;
	PsvAesCbcContext remCtx;
	uint8_t tmp[32];
	uint8_t work[32];

	memset(&ctx, 0, sizeof(ctx));
	if (sceAesScheduleKey(&ctx.aes, 128, 128, key) >= 0) {
		uint32_t n = 4 * ctx.aes.blockWords;
		for (uint32_t i = 0; i < n; ++i)
			ctx.iv[i] = iv[i];
	}
	uint32_t remBlocks = gamedataVmcSafeDiv(len & 0xFU, ctx.aes.blockWords);
	uint32_t fullBlocks = len >> 4;
	uint8_t *outPtr = dst;
	const uint8_t *inPtr = src;
	for (uint32_t i = 0; i < fullBlocks; ++i) {
		uint32_t n = 4 * ctx.aes.blockWords;
		for (uint32_t j = 0; j < n; ++j)
			work[j] = ctx.iv[j] ^ inPtr[j];
		sceAesEncrypt(&ctx.aes, work, outPtr);
		n = 4 * ctx.aes.blockWords;
		for (uint32_t j = 0; j < n; ++j)
			ctx.iv[j] = outPtr[j];
		outPtr += 16;
		inPtr += 16;
	}

	if (sceAesScheduleKey(&remCtx.aes, 128, 128, key) >= 0) {
		uint32_t n = 4 * remCtx.aes.blockWords;
		for (uint32_t i = 0; i < n; ++i)
			remCtx.iv[i] = ctx.iv[i];
	}
	uint32_t baseOff = fullBlocks * 16;
	for (uint32_t k = 0; k < remBlocks; ++k) {
		sceAesEncrypt(&remCtx.aes, tmp, work);
		uint32_t n = 4 * remCtx.aes.blockWords;
		for (uint32_t j = 0; j < n; ++j) {
			uint8_t c = src[baseOff + k + j] ^ work[j];
			dst[baseOff + k + j] = c;
			remCtx.iv[j] = c;
		}
	}
	return 0;
}

int32_t psvAesCbcDecrypt(uint8_t *dst, const uint8_t *src, uint32_t len,
			 const void *key, int32_t keyBits, const uint8_t *iv)
{
	(void)keyBits;
	PsvAesCbcContext ctx;
	PsvAesCbcContext remCtx;
	uint8_t tmp[32];
	uint8_t work[32];

	memset(&ctx, 0, sizeof(ctx));
	if (sceAesScheduleKey(&ctx.aes, 128, 128, key) >= 0) {
		uint32_t n = 4 * ctx.aes.blockWords;
		for (uint32_t i = 0; i < n; ++i)
			ctx.iv[i] = iv[i];
	}
	uint32_t remBlocks = gamedataVmcSafeDiv(len & 0xFU, ctx.aes.blockWords);
	uint32_t fullBlocks = len >> 4;
	uint8_t *outPtr = dst;
	const uint8_t *inPtr = src;
	for (uint32_t i = 0; i < fullBlocks; ++i) {
		sceAesDecrypt(&ctx.aes, inPtr, work);
		uint32_t n = 4 * ctx.aes.blockWords;
		for (uint32_t j = 0; j < n; ++j) {
			uint8_t prev = ctx.iv[j];
			uint8_t c = inPtr[j];
			outPtr[j] = prev ^ work[j];
			ctx.iv[j] = c;
		}
		outPtr += 16;
		inPtr += 16;
	}

	if (sceAesScheduleKey(&remCtx.aes, 128, 128, key) >= 0) {
		uint32_t n = 4 * remCtx.aes.blockWords;
		for (uint32_t i = 0; i < n; ++i)
			remCtx.iv[i] = ctx.iv[i];
	}
	uint32_t baseOff = fullBlocks * 16;
	for (uint32_t k = 0; k < remBlocks; ++k) {
		sceAesEncrypt(&remCtx.aes, tmp, work);
		uint32_t n = 4 * remCtx.aes.blockWords;
		for (uint32_t j = 0; j < n; ++j) {
			uint8_t c = src[baseOff + k + j];
			dst[baseOff + k + j] = work[j] ^ c;
			remCtx.iv[j] = c;
		}
	}
	return 0;
}

int32_t psvDecryptSeed(uint8_t *buf, int32_t reserved, uint64_t size,
		       const uint8_t *iv, const void *key)
{
	(void)reserved;
	if (size != 20)
		return -1;
	uint8_t copy[32];
	memcpy(copy, buf, 20);
	psvAesCbcDecrypt(buf, copy, 20, key, 128, iv);
	return 0;
}

int32_t psvAesCbcEncryptWrap(uint8_t *dst, const uint8_t *src, uint32_t len,
			     const void *key, int32_t keyBits, const uint8_t *iv)
{
	return psvAesCbcEncrypt(dst, src, len, key, keyBits, iv);
}

int32_t psvAesCbcDecryptWrap(uint8_t *dst, const uint8_t *src, uint32_t len,
			     const void *key, int32_t keyBits, const uint8_t *iv)
{
	return psvAesCbcDecrypt(dst, src, len, key, keyBits, iv);
}

int32_t psvSha1BlockInitWrap(SceSha1Context *ctx)
{
	return sceSha1BlockInit(ctx);
}

int32_t psvSha1BlockUpdateWrap(SceSha1Context *ctx, const void *data, uint32_t len)
{
	return sceSha1BlockUpdate(ctx, data, len);
}

int32_t psvSha1BlockResultWrap(void *digest, SceSha1Context *ctx)
{
	return sceSha1BlockResult(ctx, static_cast<SceUChar8 *>(digest));
}

int32_t psvHmacSha1Init(PsvHmacContext *ctx, const void *key, uint32_t keyLen)
{
	memset(ctx, 0, sizeof(*ctx));
	if (keyLen > 64)
		sceSha1Digest(key, keyLen, ctx->keyPad);
	else
		memcpy(ctx->keyPad, key, keyLen);
	for (uint32_t i = 0; i < 64; ++i)
		ctx->keyPad[i] ^= 0x36;
	sceSha1BlockInit(&ctx->sha1);
	sceSha1BlockUpdate(&ctx->sha1, ctx->keyPad, 64);
	return 0;
}

int32_t psvHmacSha1Update(PsvHmacContext *ctx, const void *data, uint32_t len)
{
	sceSha1BlockUpdate(&ctx->sha1, data, len);
	return 0;
}

int32_t psvHmacSha1Final(void *outDigest, PsvHmacContext *ctx)
{
	sceSha1BlockResult(&ctx->sha1, ctx->innerDigest);
	for (uint32_t i = 0; i < 64; ++i)
		ctx->keyPad[i] ^= 0x6A;
	sceSha1BlockInit(&ctx->sha1);
	sceSha1BlockUpdate(&ctx->sha1, ctx->keyPad, 64);
	sceSha1BlockUpdate(&ctx->sha1, ctx->innerDigest, 20);
	sceSha1BlockResult(&ctx->sha1, static_cast<SceUChar8 *>(outDigest));
	return 0;
}

int32_t psvHmacSha1Digest(void *outDigest, const void *data, uint32_t dataLen,
			  const void *key, uint32_t keyLen)
{
	PsvHmacContext ctx;
	psvHmacSha1Init(&ctx, key, keyLen);
	psvHmacSha1Update(&ctx, data, dataLen);
	psvHmacSha1Final(outDigest, &ctx);
	return 0;
}

int32_t psvSha1InitWrap(SceSha1Context *ctx)
{
	psvSha1BlockInitWrap(ctx);
	return 1;
}

int32_t psvSha1UpdateWrap(SceSha1Context *ctx, uint32_t len, const void *data)
{
	psvSha1BlockUpdateWrap(ctx, data, len);
	return 1;
}

int32_t psvSha1FinalWrap(SceSha1Context *ctx, void *outDigest)
{
	psvSha1BlockResultWrap(outDigest, ctx);
	return 1;
}

int32_t psvHmacInitWrap(PsvHmacContext *ctx, const void *key)
{
	psvHmacSha1Init(ctx, key, 20);
	return 1;
}

int32_t psvHmacUpdateWrap(PsvHmacContext *ctx, uint32_t len, const void *data)
{
	psvHmacSha1Update(ctx, data, len);
	return 1;
}

int32_t psvHmacFinalWrap(PsvHmacContext *ctx, void *outDigest)
{
	psvHmacSha1Final(outDigest, ctx);
	return 1;
}

int32_t psvFillSeed(uint8_t *outSeed, int32_t unused, int32_t len, int32_t flags)
{
	(void)unused;
	(void)flags;
	if (len > 0) {
		uint8_t cur = s_seedCounter;
		for (int32_t i = 0; i < len; ++i)
			outSeed[i] = (uint8_t)(cur + i);
		s_seedCounter = (uint8_t)(cur + len);
	}
	return 0;
}

int32_t psvDeriveKey(uint8_t *outKey, const uint8_t *seed, int32_t mode)
{
	if (mode == 0) {
		memcpy(outKey, seed, 20);
		psvDecryptSeed(outKey, 0, 20, s_psvIv, s_psvKey);
		return 0;
	}
	if (mode != 1)
		return 0;

	memcpy(outKey, seed, 20);
	uint8_t iv[16];
	uint8_t buf[64];
	memcpy(iv, s_psvIv, 16);
	memset(buf, 0, sizeof(buf));
	memcpy(buf, seed, 20);
	int32_t ret = psvExternalDerive(3, iv, buf);
	if (ret == 0) {
		memcpy(outKey, buf, 20);
		return 0;
	}
	return ret;
}

extern "C" {

int32_t gamedataPsvGenSeed(void *outSeed)
{
	return psvFillSeed(static_cast<uint8_t *>(outSeed), 0, 20, 0);
}

int32_t gamedataPsvHmacOneShot(void *outMac, int32_t mode, const void *seed,
			       int32_t unused, const void *data, int32_t unused2, uint32_t len)
{
	(void)unused;
	(void)unused2;
	uint8_t key[32];
	uint8_t mac[20];
	PsvHmacContext ctx;

	if (psvDeriveKey(key, static_cast<const uint8_t *>(seed), mode) != 0)
		return (int32_t)0x8001050F;
	psvHmacInitWrap(&ctx, key);
	psvHmacUpdateWrap(&ctx, len, data);
	psvHmacFinalWrap(&ctx, mac);
	memcpy(outMac, mac, 20);
	memset(&ctx, 0, sizeof(ctx));
	return 0;
}

int32_t gamedataPsvHmacInit(void *ctx, int32_t mode, const void *seed)
{
	uint8_t key[32];
	if (psvDeriveKey(key, static_cast<const uint8_t *>(seed), mode) != 0)
		return (int32_t)0x8001050F;
	psvHmacInitWrap(static_cast<PsvHmacContext *>(ctx), key);
	return 0;
}

int32_t gamedataPsvHmacUpdate(void *ctx, uint64_t len, const void *buf)
{
	psvHmacUpdateWrap(static_cast<PsvHmacContext *>(ctx), (uint32_t)len, buf);
	return 0;
}

int32_t gamedataPsvHmacFinal(void *ctx, void *outMac)
{
	uint8_t mac[20];
	psvHmacFinalWrap(static_cast<PsvHmacContext *>(ctx), mac);
	memcpy(outMac, mac, 20);
	memset(ctx, 0, sizeof(PsvHmacContext));
	return 0;
}

} /* extern "C" */
