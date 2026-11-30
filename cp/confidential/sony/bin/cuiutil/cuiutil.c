/*
 * cuiutil - CP update images (cui.h) looked at and decrypted
 *
 *	cuiutil info -i <cui file>
 *	cuiutil decrypt -k <public key file> -i <cui file> [-o <data file>]
 *
 * The public key file is the RSA modulus, 256 bytes. Exits with 0, 1 for a wrong command
 * line or image, 2 for a failure, or 3 for an image whose digest does not match.
 */
#include <sys/param.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <openssl/aes.h>
#include <openssl/bn.h>
#include <openssl/rsa.h>
#include <openssl/sha.h>

#include "cui.h"

#define CUIUTIL_ERR_USAGE	1	/* the command line, or the image's header */
#define CUIUTIL_ERR_FAILED	2
#define CUIUTIL_ERR_DIGEST	3

struct cuiutil_command {
	const char *name;
	int (*func)(int argc, char **argv);
	const char *usage;
};

static int cuiutil_info(int argc, char **argv);
static int cuiutil_decrypt(int argc, char **argv);

static struct cuiutil_command info_command = {
	"info", cuiutil_info, "-i <cui file>"
};

static struct cuiutil_command decrypt_command = {
	"decrypt", cuiutil_decrypt, "-k <public key file> -i <cui file> [-o <data file>]"
};

static struct cuiutil_command *cuiutil_commands[] = {
	&info_command,
	&decrypt_command,
	NULL
};

/* the decrypt command's image, and where its data goes */
static const char *key_file;
static const char *cui_file;
static const char *data_file;
static size_t cui_size;
static FILE *data_fp;
static struct cui_header cui_header;
static struct cui_key cui_key;
static int cui_fd = -1;
static u_char *cui_image = MAP_FAILED;

int
main(int argc, char **argv)
{
	struct cuiutil_command **command;
	int ret;

	if (argc < 2) {
		printf("usage: cuiutil <command> [arg...]\n");
		for (command = cuiutil_commands; *command != NULL; command++)
			printf("    cuiutil %s %s\n", (*command)->name, (*command)->usage);
		return CUIUTIL_ERR_USAGE;
	}
	ret = CUIUTIL_ERR_USAGE;
	for (command = cuiutil_commands; *command != NULL; command++) {
		if (strcmp(argv[1], (*command)->name) == 0) {
			ret = (*command)->func(argc - 1, argv + 1);
			break;
		}
	}
	if (ret != 0)
		fprintf(stderr, "error %d\n", ret);
	return ret;
}

/* a version's four bytes, as text in `buf' */
static char *
version_string(char *buf, size_t size, u_int32_t version)
{
	snprintf(buf, size, "%u.%u.%u.%u", version >> 24, (version >> 16) & 0xff,
		 (version >> 8) & 0xff, version & 0xff);
	return buf;
}

static int
cuiutil_info(int argc, char **argv)
{
	char text[32];
	struct cui_header header;
	int magic[4];
	const char *file;
	FILE *fp;
	int c, i, ret;

	file = NULL;
	while ((c = getopt(argc, argv, ":i:")) != -1) {
		switch (c) {
		case 'i':
			file = optarg;
			break;
		case ':':
		case '?':
			return CUIUTIL_ERR_USAGE;
		}
	}
	if (file == NULL)
		return CUIUTIL_ERR_USAGE;

	fp = fopen(file, "r");
	if (fp == NULL)
		return CUIUTIL_ERR_FAILED;
	if (fread(&header, sizeof(header), 1, fp) != 1)
		ret = -1;
	else
		ret = 0;
	if (fclose(fp) != 0 || ret < 0)
		return CUIUTIL_ERR_FAILED;

	/* the magic's characters, the first in its top byte */
	for (i = 0; i < 4; i++) {
		c = (header.magic >> (i * 8)) & 0xff;
		if (!isprint(c))
			c = '?';
		magic[i] = c;
	}
	snprintf(text, sizeof(text), "%c%c%c%c", magic[3], magic[2], magic[1], magic[0]);
	printf("magic       : %-15s (0x%08x)\n", text, header.magic);
	printf("cp version  : %-15s (0x%08x)\n",
	       version_string(text, sizeof(text), header.cp_version), header.cp_version);
	printf("fmt version : %-15s (0x%08x)\n",
	       version_string(text, sizeof(text), header.format_version),
	       header.format_version);
	printf("size        : %-15u (0x%08x)\n", header.size, header.size);
	printf("data offset : %-15u (0x%08x)\n", header.data_offset, header.data_offset);
	printf("data size   : %-15u (0x%08x)\n", header.data_size, header.data_size);
	return 0;
}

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
