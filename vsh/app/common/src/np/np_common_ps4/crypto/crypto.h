/*
 * SceNpCommonPs4: the SHA-256 and the HMAC over it (crypto/sha256.c, crypto/hmac.c).
 */
#ifndef NP_COMMON_PS4_CRYPTO_H
#define NP_COMMON_PS4_CRYPTO_H

#include <sbl/libaes.h>
#include <libsha256.h>
#include "../np_common_ps4_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* the functions of a hash an HMAC is built on, with the offset of the key block in the HMAC context */
struct NpCommonPs4HashAlgorithm {
	SceSize contextOffset;
	SceSize (*getBlockSize)();
	SceSize (*getDigestSize)(void *context);
	int (*hashKey)(const void *data, SceSize size, void *digest);
	int (*init)(void *context);
	int (*update)(void *context, const void *data, SceSize size);
	int (*final)(void *context, void *digest);
};

extern const struct NpCommonPs4HashAlgorithm g_npCommonPs4Sha256Algorithm;	/* 0x81029ca0 */

SceSize npCommonPs4Sha256GetBlockSize(void);
SceSize npCommonPs4Sha256GetDigestSize(void);

int npCommonPs4Hmac(const void *key, SceSize keySize, const void *data, SceSize dataSize, void *digest,
	const struct NpCommonPs4HashAlgorithm *algorithm);
int npCommonPs4HmacInit(void *context, const void *key, SceSize keySize, const struct NpCommonPs4HashAlgorithm *algorithm);
int npCommonPs4HmacUpdate(void *context, const void *data, SceSize size, const struct NpCommonPs4HashAlgorithm *algorithm);
int npCommonPs4HmacFinal(void *context, void *digest, const struct NpCommonPs4HashAlgorithm *algorithm);
int npAsmHmacSha256(const void *key, SceSize keySize, const void *data, SceSize dataSize, void *digest);
int npAsmHmacSha256Init(void *context, const void *key, SceSize keySize);
int npAsmHmacSha256Update(void *context, const void *data, SceSize size);
int npAsmHmacSha256Final(void *context, void *digest);

#ifdef __cplusplus
}
#endif

#endif
