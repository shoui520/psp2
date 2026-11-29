/*
 * platform.c - the platform's TLP information and AES, for the SDM driver
 *
 * AES is OpenSSL's (aes_core.c, aes_cbc.c: contrib/cp/openssl-0.9.8g), in CBC mode with a
 * 128-bit key.
 */
#include <string.h>
#include <openssl/aes.h>

#include "platform.h"

/* gather the TLP information: bit n of its byte i is bit 0 of scattered byte i * 8 + n */
int platform_get_tlp_info(struct platform_tlp_info *info)
{
	const unsigned char *scattered = platform_get_scattered_tlp_info();
	unsigned char *bytes = (unsigned char *)info;
	int i, bit;

	for (i = 0; i != sizeof(*info); i++) {
		for (bit = 0; bit != 8; bit++) {
			bytes[i] &= ~(1 << bit);
			bytes[i] |= (scattered[i * 8 + bit] & 1) << bit;
		}
	}
	return 0;
}

void platform_terminate_tlp_info(void)
{
	memset(platform_get_scattered_tlp_info(), 0, PLATFORM_SCATTERED_TLP_INFO_SIZE);
}

void platform_cleanse_tlp_info(struct platform_tlp_info *info)
{
	memset(info, 0, sizeof(*info));
}

unsigned char *platform_get_scattered_tlp_info(void)
{
	return (unsigned char *)PLATFORM_SCATTERED_TLP_INFO;
}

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
