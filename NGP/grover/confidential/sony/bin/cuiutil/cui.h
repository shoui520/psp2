/*
 * cui.h - a CP update image ("CpUp"): this header, the data encrypted with AES-128 in CBC
 * mode (padded to whole blocks), and an RSA-2048 block that holds the data's key
 */
#ifndef CUI_H
#define CUI_H

#include <sys/types.h>

#define CUI_MAGIC		0x43705570	/* "CpUp" */
#define CUI_FORMAT_VERSION	0x01000000	/* the newest format cuiutil reads: 1.0.0.0 */
#define CUI_BLOCK_SIZE		16		/* the cipher's */
#define CUI_RSA_SIZE		256		/* the RSA block's, and the public modulus's */
#define CUI_RSA_EXPONENT	65537

struct cui_header {
	u_int32_t magic;		/* CUI_MAGIC */
	u_int32_t cp_version;		/* a.b.c.d, a byte each */
	u_int32_t reserved[2];
	u_int32_t format_version;
	u_int32_t size;			/* the whole image's */
	u_int32_t data_offset;		/* this header's size */
	u_int32_t data_size;		/* before padding */
};

/* what the RSA block holds, under PKCS #1 padding */
struct cui_key {
	u_char iv[CUI_BLOCK_SIZE];
	u_char key[CUI_BLOCK_SIZE];
	u_char digest[20];		/* SHA-1 of the header, the padded data, iv and key */
};

#endif /* CUI_H */
