/*
 * platform_crypt.c - the platform's AES: OpenSSL's (aes_core.c, aes_cbc.c), in CBC mode with
 * a 128-bit key
 */
#include <string.h>
#include <openssl/aes.h>

#include "platform.h"

/* AES-128-CBC of len bytes, a whole number of blocks; the key schedule and IV are erased */
static int platform_crypt_aes(const unsigned char *key, const unsigned char *iv,
			      const unsigned char *in, unsigned char *out, unsigned int len,
			      int enc)
{
	AES_KEY aes_key;
	unsigned char ivec[AES_BLOCK_SIZE];
	int ret;

	if (len % AES_BLOCK_SIZE != 0)
		return PLATFORM_ERR_INVAL;
	if (enc)
		ret = AES_set_encrypt_key(key, 128, &aes_key);
	else
		ret = AES_set_decrypt_key(key, 128, &aes_key);
	if (ret < 0)
		return PLATFORM_ERR_CRYPT;

	memcpy(ivec, iv, AES_BLOCK_SIZE);
	AES_cbc_encrypt(in, out, len, &aes_key, ivec, enc ? AES_ENCRYPT : AES_DECRYPT);
	memset(&aes_key, 0, sizeof(aes_key));
	memset(ivec, 0, sizeof(ivec));
	return 0;
}

int platform_crypt_aes_decrypt(const unsigned char *key, const unsigned char *iv,
			       const unsigned char *in, unsigned char *out, unsigned int len)
{
	return platform_crypt_aes(key, iv, in, out, len, 0);
}

int platform_crypt_aes_encrypt(const unsigned char *key, const unsigned char *iv,
			       const unsigned char *in, unsigned char *out, unsigned int len)
{
	return platform_crypt_aes(key, iv, in, out, len, 1);
}
