/*
 * tlp_rsa.c - an RSA block opened with a 2048-bit modulus (exponent 65537, PKCS #1 type 1
 * padding: OpenSSL's), and a TRF image's sizes from its header
 */
#include <sys/types.h>

#include <openssl/bn.h>
#include <openssl/rsa.h>

#include "tlp.h"

#define	TLP_RSA_EXPONENT	65537

/* `from' (len bytes, the modulus's) opened into `to': the payload's length, or an error */
int
tlp_rsa_public_decrypt(const unsigned char *n, const unsigned char *from, unsigned char *to,
    int len)
{
	RSA *rsa;
	int ret;

	if (len != TRF_RSA_SIZE)
		return (TLP_ERR_INVAL);
	if ((rsa = RSA_new()) == NULL)
		return (TLP_ERR_IO);
	if ((rsa->e = BN_new()) != NULL && BN_set_word(rsa->e, TLP_RSA_EXPONENT) &&
	    (rsa->n = BN_bin2bn(n, len, NULL)) != NULL &&
	    (ret = RSA_public_decrypt(len, from, to, rsa, RSA_PKCS1_PADDING)) >= 0) {
		RSA_free(rsa);
		return (ret);
	}
	RSA_free(rsa);
	return (TLP_ERR_IO);
}

unsigned int
trf_get_data_size(struct trf *trf)
{
	struct trf_header *hdr = &trf->hdr;
	unsigned int size;

	size = hdr->data_size;
	if (hdr->flags & TRF_ENCRYPTED)
		size = (size + TRF_AES_BLOCK - 1) & ~(TRF_AES_BLOCK - 1);
	return (size);
}

unsigned int
trf_get_load_size(struct trf *trf)
{

	return (trf_get_data_size(trf));
}

/* the image's file holds the header, the data and (signed or encrypted) the RSA block */
int
trf_check_header(struct trf *trf)
{
	struct trf_header *hdr = &trf->hdr;
	unsigned int size;

	if (hdr->data_offset != TRF_HEADER_SIZE)
		return (TLP_ERR_INVAL);
	size = trf_get_data_size(trf) + TRF_HEADER_SIZE;
	if (hdr->flags & (TRF_SIGNED | TRF_ENCRYPTED))
		size += TRF_RSA_SIZE;
	if (size != hdr->total_size)
		return (TLP_ERR_INVAL);
	return (0);
}
