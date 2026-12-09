/*
 * tlp.c - the SDM registry's encryption
 *
 * The registry's data is encrypted in place with AES-128-CBC, under the key and IV of the
 * platform's TLP information (platform.c), which is gathered for each call and erased
 * again. The header (the registry's first SDR_HEADER_SIZE bytes) is not used.
 */
#include "sdmreg.h"
#include "platform.h"

#define TLP_SDMREG_ENCUNIT	16		/* an AES block */

int tlp_sdmreg_get_encunit(void)
{
	return TLP_SDMREG_ENCUNIT;
}

int tlp_sdmreg_encrypt(void *data, unsigned int len, void *header)
{
	struct platform_tlp_info info;
	int ret = PLATFORM_ERR_CRYPT;

	if (platform_get_tlp_info(&info) >= 0) {
		if (platform_crypt_aes_encrypt(info.key, info.iv, data, data, len) < 0)
			ret = PLATFORM_ERR_CRYPT;
		else
			ret = 0;
		platform_cleanse_tlp_info(&info);
	}
	return ret;
}

int tlp_sdmreg_decrypt(void *data, unsigned int len, void *header)
{
	struct platform_tlp_info info;
	int ret = PLATFORM_ERR_CRYPT;

	if (platform_get_tlp_info(&info) >= 0) {
		if (platform_crypt_aes_decrypt(info.key, info.iv, data, data, len) < 0)
			ret = PLATFORM_ERR_CRYPT;
		else
			ret = 0;
		platform_cleanse_tlp_info(&info);
	}
	return ret;
}
