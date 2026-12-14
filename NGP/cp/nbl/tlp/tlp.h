/*
 * tlp.h - the TLP library's own declarations: its errors, a TRF image's header and handle,
 * and the calls between its files
 *
 * A TRF image is its header (0x120 bytes), its data and, when it is signed or encrypted, a
 * 256-byte RSA block after the data: the platform's TLP information's modulus opens it to the
 * image's AES IV and key and the SHA-1 digest of the header, the data, the key and the IV.
 */
#ifndef _NBL_TLP_H_
#define _NBL_TLP_H_

/* the library's errors (platform.h's PLATFORM_ERR_INVAL and PLATFORM_ERR_CRYPT among them) */
#define	TLP_ERR_DENIED		(-129)	/* an encrypted image after exec_disable() */
#define	TLP_ERR_VERIFY		(-130)	/* a digest or signature that does not match */
#define	TLP_ERR_INVAL		(-131)
#define	TLP_ERR_IO		(-132)	/* reading, writing or the cryptography failed */
#define	TLP_ERR_BUSY		(-133)	/* the TRF handle is open already */
#define	TLP_ERR_OPEN		(-134)	/* the image's file cannot be opened */

#define	TRF_MAGIC		0x23642745
#define	TRF_VERSION		0x100
#define	TRF_HEADER_SIZE		0x120
#define	TRF_RSA_SIZE		256	/* the RSA block, a 2048-bit modulus */
#define	TRF_AES_BLOCK		16

/* the header's flags */
#define	TRF_SIGNED		0x0001	/* the RSA block holds the image's digest */
#define	TRF_ENCRYPTED		0x0002	/* the data is AES-128-CBC, padded to a block */
#define	TRF_TYPE		0x0f00	/* 0: an executable, with a load address and entry */

struct trf_header {
	unsigned int	magic;		/* TRF_MAGIC */
	unsigned short	version;	/* at most TRF_VERSION */
	unsigned short	flags;		/* TRF_SIGNED, TRF_ENCRYPTED, TRF_TYPE */
	unsigned int	total_size;	/* the header, the data and the RSA block */
	unsigned int	data_offset;	/* TRF_HEADER_SIZE */
	unsigned int	data_size;	/* before the padding */
	unsigned int	load_addr;
	unsigned int	entry;
	unsigned char	reserved[TRF_HEADER_SIZE - 28];
};

/* the image's file, through its methods (tlp_if.c's NBL files) */
struct trf_ops {
	int	(*open)(void *);
	int	(*read)(void *, off_t, void *, unsigned int);	/* the bytes read, or < 0 */
	int	(*close)(void *);
};

/* the one TRF image open at a time */
struct trf {
	int			open;
	const struct trf_ops	*ops;
	void			*arg;		/* the methods' file */
	struct trf_header	hdr;
};

/* the RSA block, opened */
struct trf_rsa_block {
	unsigned char	iv[TRF_AES_BLOCK];
	unsigned char	key[TRF_AES_BLOCK];	/* AES-128 */
	unsigned char	digest[20];		/* SHA-1 */
	unsigned char	padding[TRF_RSA_SIZE - 52];
};

/* tlp_rsa.c */
int	tlp_rsa_public_decrypt(const unsigned char *, const unsigned char *, unsigned char *,
	    int);
unsigned int	trf_get_data_size(struct trf *);	/* padded to an AES block */
unsigned int	trf_get_load_size(struct trf *);
int	trf_check_header(struct trf *);

/* tlp_key.c: a folder's key file, the digest of its files under a key and the device's ID */
int	write_key_file(const char *, const unsigned char *, int);
int	check_key_file(const char *, const unsigned char *, int);

/* platform_nbl.c: the scattered TLP information copied to where Linux looks for it */
void	platform_set_linux_tlp_info(void);

/* tlp_sha1.c */
int	sha1_final(unsigned char *);
int	sha1_update(const void *, unsigned int);
int	sha1_init(void);

/* tlp_digest.c: the digest a boot profile's signature holds, of data and a kernel image */
int	tlp_digest(const void *, unsigned int, const char *, unsigned char *);

/* tlp_if.c */
int	trf_is_signed(struct trf *);

/* tlp_malloc.c: OpenSSL's blocks */
void	tlp_free(void *);
void	*tlp_malloc(unsigned int);

#endif /* !_NBL_TLP_H_ */
