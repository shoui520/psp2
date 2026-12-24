/* The streams' cipher, AES-128-CBC in the security processor's DMA, and random numbers. */
#include <std/stdlib.h>
#include <std/string.h>
#include <rtc.h>
#include <sbl/ss_mgr.h>
#include "precli.h"

#define CIPHER_KEY_BITS		128

/* sceSblDmac5EncDec's commands */
#define DMAC5_AES_CBC_ENCRYPT	9
#define DMAC5_AES_CBC_DECRYPT	10

int sceSblDmac5EncDec(SceSblDmac5EncDecParam *param, SceUInt32 command);

int precliCipherInit(void *cipher)
{
	return 0;
}

void precliCipherTerm(void *cipher)
{
}

void precliCipherEncryptTo(void *cipher, const void *in, void *out, SceSize size, const void *key,
			   const void *iv)
{
	SceSblDmac5EncDecParam param;
	uint8_t chain[16];

	sce_paf_memcpy(chain, iv, sizeof(chain));
	param.src = in;
	param.dst = out;
	param.length = size;
	param.key = key;
	param.keysize = CIPHER_KEY_BITS;
	param.iv = chain;
	sceSblDmac5EncDec(&param, DMAC5_AES_CBC_ENCRYPT);
}

void precliCipherEncrypt(void *cipher, void *data, SceSize size, const void *key, const void *iv)
{
	SceSblDmac5EncDecParam param;
	uint8_t chain[16];

	sce_paf_memcpy(chain, iv, sizeof(chain));
	param.src = data;
	param.dst = data;
	param.length = size;
	param.key = key;
	param.keysize = CIPHER_KEY_BITS;
	param.iv = chain;
	sceSblDmac5EncDec(&param, DMAC5_AES_CBC_ENCRYPT);
}

void precliCipherDecrypt(void *cipher, void *data, SceSize size, const void *key, const void *iv)
{
	SceSblDmac5EncDecParam param;
	uint8_t chain[16];

	sce_paf_memcpy(chain, iv, sizeof(chain));
	param.src = data;
	param.dst = data;
	param.length = size;
	param.key = key;
	param.keysize = CIPHER_KEY_BITS;
	param.iv = chain;
	sceSblDmac5EncDec(&param, DMAC5_AES_CBC_DECRYPT);
}

void precliRandomSeed(void)
{
	SceRtcTick tick;

	sceRtcGetCurrentTick(&tick);
	sce_paf_srand(tick.tick);
}

int precliRandomGet(void)
{
	return sce_paf_rand();
}
