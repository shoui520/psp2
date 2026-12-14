/*
 * platform.h - what the SDM driver takes from the platform: the TLP information and AES
 *
 * The TLP information is the key and IV the SDM registry is encrypted with (tlp.c) and the
 * RSA modulus the boot loader's TRF images are signed with. The platform keeps it
 * scattered, one bit in each byte of a 4 KiB region;
 * platform_get_tlp_info() gathers it, platform_cleanse_tlp_info() erases a gathered copy
 * and platform_terminate_tlp_info() the region itself.
 */
#ifndef PLATFORM_H
#define PLATFORM_H

/* the platform's errors */
#define PLATFORM_ERR_INVAL	(-131)		/* not a whole number of AES blocks */
#define PLATFORM_ERR_CRYPT	(-132)

/* the region the platform keeps the TLP information in, one bit in bit 0 of each byte */
#define PLATFORM_SCATTERED_TLP_INFO_SIZE 4096

/* the TLP information, gathered */
struct platform_tlp_info {
	unsigned char iv[16];
	unsigned char key[16];		/* AES-128 */
	unsigned char modulus[256];	/* RSA-2048, the TRF images' (exponent 65537) */
	unsigned char unused[224];
};

int platform_get_tlp_info(struct platform_tlp_info *info);
void platform_terminate_tlp_info(void);
void platform_cleanse_tlp_info(struct platform_tlp_info *info);
unsigned char *platform_get_scattered_tlp_info(void);
int platform_crypt_aes_decrypt(const unsigned char *key, const unsigned char *iv,
			       const unsigned char *in, unsigned char *out, unsigned int len);
int platform_crypt_aes_encrypt(const unsigned char *key, const unsigned char *iv,
			       const unsigned char *in, unsigned char *out, unsigned int len);

#endif /* PLATFORM_H */
