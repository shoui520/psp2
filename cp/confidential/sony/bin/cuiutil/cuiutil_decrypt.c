/*
 * cuiutil decrypt - a CP update image's data verified, decrypted and written
 */
#include <sys/param.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <openssl/aes.h>
#include <openssl/bn.h>
#include <openssl/rsa.h>
#include <openssl/sha.h>

#include "cui.h"
#include "cuiutil.h"

static int cuiutil_decrypt(int argc, char **argv);

struct cuiutil_command decrypt_command = {
	"decrypt", cuiutil_decrypt, "-k <public key file> -i <cui file> [-o <data file>]"
};

/* the image, and where its data goes */
static const char *key_file;
static const char *cui_file;
static const char *data_file;
static size_t cui_size;
static FILE *data_fp;
static struct cui_header cui_header;
static struct cui_key cui_key;
static int cui_fd = -1;
static u_char *cui_image = MAP_FAILED;

/* the image mapped, and the data's file (the standard output without -o) opened */
static int
decrypt_open(void)
{
	struct stat st;

	if (stat(cui_file, &st) < 0)
		return -1;
	cui_size = st.st_size;
	cui_fd = open(cui_file, O_RDONLY);
	if (cui_fd < 0)
		return -1;
	cui_image = mmap(NULL, cui_size, PROT_READ, MAP_PRIVATE, cui_fd, 0);
	if (cui_image == MAP_FAILED)
		return -1;
	if (data_file != NULL) {
		data_fp = fopen(data_file, "w");
		if (data_fp == NULL)
			return -1;
	} else {
		data_fp = stdout;
	}
	return 0;
}

static int
decrypt_close(void)
{
	int ret;

	ret = 0;
	if (cui_image != MAP_FAILED && munmap(cui_image, cui_size) < 0)
		ret = -1;
	if (cui_fd >= 0 && close(cui_fd) < 0)
		ret = -1;
	if (data_fp != NULL) {
		if (fflush(data_fp) != 0)
			ret = -1;
		if (data_file != NULL && fclose(data_fp) != 0)
			ret = -1;
	}
	return ret;
}

/* the image's header read: -1 for an image too short for one, 1 for a header that is wrong */
static int
decrypt_read_header(void)
{
	if (cui_size < sizeof(cui_header))
		return -1;
	memcpy(&cui_header, cui_image, sizeof(cui_header));
	if (cui_header.magic != CUI_MAGIC ||
	    cui_header.format_version > CUI_FORMAT_VERSION ||
	    cui_header.size != cui_size ||
	    cui_header.size < sizeof(cui_header) + CUI_RSA_SIZE ||
	    cui_header.data_offset != sizeof(cui_header) ||
	    roundup(cui_header.data_size, CUI_BLOCK_SIZE) !=
	    cui_header.size - sizeof(cui_header) - CUI_RSA_SIZE)
		return 1;
	return 0;
}

/* the image's RSA block, its last bytes, opened with the key file's modulus */
static int
decrypt_read_key(void)
{
	u_char block[CUI_RSA_SIZE], modulus[CUI_RSA_SIZE];
	FILE *fp;
	RSA *rsa;
	int ret;

	fp = fopen(key_file, "r");
	if (fp == NULL)
		return -1;
	if (fread(modulus, sizeof(modulus), 1, fp) != 1) {
		rsa = NULL;
		ret = -1;
	} else if ((rsa = RSA_new()) != NULL &&
	    (rsa->e = BN_new()) != NULL &&
	    BN_set_word(rsa->e, CUI_RSA_EXPONENT) != 0 &&
	    (rsa->n = BN_bin2bn(modulus, sizeof(modulus), NULL)) != NULL &&
	    RSA_public_decrypt(CUI_RSA_SIZE, cui_image + cui_header.size - CUI_RSA_SIZE,
			       block, rsa, RSA_PKCS1_PADDING) == sizeof(cui_key)) {
		memcpy(&cui_key, block, sizeof(cui_key));
		ret = 0;
	} else {
		ret = -1;
	}
	if (fclose(fp) != 0)
		ret = -1;
	if (rsa != NULL)
		RSA_free(rsa);
	return ret;
}

/* the digest of the header, the padded data, the iv and the key, against the RSA block's */
static int
decrypt_verify(void)
{
	SHA_CTX sha;
	u_char digest[SHA_DIGEST_LENGTH];

	if (!SHA1_Init(&sha) ||
	    !SHA1_Update(&sha, &cui_header, sizeof(cui_header)) ||
	    !SHA1_Update(&sha, cui_image + cui_header.data_offset,
			 roundup(cui_header.data_size, CUI_BLOCK_SIZE)) ||
	    !SHA1_Update(&sha, cui_key.iv, sizeof(cui_key.iv)) ||
	    !SHA1_Update(&sha, cui_key.key, sizeof(cui_key.key)) ||
	    !SHA1_Final(digest, &sha))
		return -1;
	if (memcmp(cui_key.digest, digest, sizeof(digest)) != 0)
		return -1;
	return 0;
}

/* the data decrypted a block at a time and written, without the last block's padding */
static int
decrypt_write(void)
{
	AES_KEY aes;
	u_char iv[CUI_BLOCK_SIZE], block[CUI_BLOCK_SIZE];
	const u_char *p;
	size_t left, n;

	if (AES_set_decrypt_key(cui_key.key, sizeof(cui_key.key) * 8, &aes) < 0)
		return -1;
	memcpy(iv, cui_key.iv, sizeof(iv));
	p = cui_image + cui_header.data_offset;
	for (left = cui_header.data_size; left != 0; left -= n) {
		n = left < CUI_BLOCK_SIZE ? left : CUI_BLOCK_SIZE;
		AES_cbc_encrypt(p, block, CUI_BLOCK_SIZE, &aes, iv, AES_DECRYPT);
		p += n;
		if (fwrite(block, n, 1, data_fp) != 1)
			return -1;
	}
	return 0;
}

static int
cuiutil_decrypt(int argc, char **argv)
{
	int c, ret;

	while ((c = getopt(argc, argv, ":k:i:o:")) != -1) {
		switch (c) {
		case 'k':
			key_file = optarg;
			break;
		case 'i':
			cui_file = optarg;
			break;
		case 'o':
			data_file = optarg;
			break;
		case ':':
		case '?':
			return CUIUTIL_ERR_USAGE;
		}
	}
	if (key_file == NULL || cui_file == NULL)
		return CUIUTIL_ERR_USAGE;

	if (decrypt_open() < 0)
		ret = CUIUTIL_ERR_FAILED;
	else if ((ret = decrypt_read_header()) < 0)
		ret = CUIUTIL_ERR_FAILED;
	else if (ret != 0)
		ret = CUIUTIL_ERR_USAGE;
	else if (decrypt_read_key() < 0)
		ret = CUIUTIL_ERR_FAILED;
	else if (decrypt_verify() < 0)
		ret = CUIUTIL_ERR_DIGEST;
	else if (decrypt_write() < 0)
		ret = CUIUTIL_ERR_FAILED;
	else
		ret = 0;

	if (decrypt_close() < 0)
		ret = CUIUTIL_ERR_FAILED;
	/* nothing is left of data that is not whole */
	if (ret != 0 && data_file != NULL)
		unlink(data_file);
	return ret;
}
