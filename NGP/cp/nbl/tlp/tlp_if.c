/*
 * tlp_if.c - NBL's side of the TLP library: a folder's key file checked against the target's
 * key, and TRF images, read from NBL's files, checked and decrypted as they are loaded
 *
 * A TRF image is loaded as it is stored while exec_disable() holds (nothing loaded runs
 * then), except an encrypted one; otherwise its RSA block is opened when the image is
 * encrypted or its digest is to be checked, and an image whose digest does not match
 * disables exec (an encrypted one is not loaded).
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "trf.h"
#include "arm/target.h"
#include "platform.h"
#include "tlp.h"

/* a TRF image's file */
struct trf_file {
	int		fd;
	const char	*name;
};

static int	trf_file_close __P((void *));
static int	trf_file_read __P((void *, off_t, void *, u_int));
static int	trf_file_open __P((void *));
static int	trf_open_ops __P((struct trf **, struct trf_ops *, void *));
static int	trf_is_valid __P((struct trf *));
static int	trf_load_verified __P((struct trf *, void *, int));

static struct trf_file trf_file;
static struct trf trf_handle;

static struct trf_ops trf_file_ops = {
	trf_file_open, trf_file_read, trf_file_close
};

/* the folder's key file holds the digest of its files under the target's key */
int
verify_key_file(dir)
	const char *dir;
{
	const u_char *key;
	int len;

	if (target_get_verify_key(&key, &len) < 0 || check_key_file(dir, key, len) < 0)
		return (-1);
	return (0);
}

int
trf_open(trfp, name)
	struct trf **trfp;
	const char *name;
{

	if (name == NULL) {
		*trfp = NULL;
		return (TLP_ERR_INVAL);
	}
	trf_file.name = name;
	return (trf_open_ops(trfp, &trf_file_ops, &trf_file));
}

static int
trf_file_close(arg)
	void *arg;
{
	struct trf_file *file = arg;

	if (close(file->fd) < 0)
		return (TLP_ERR_IO);
	return (0);
}

static int
trf_file_read(arg, offset, buf, len)
	void *arg;
	off_t offset;
	void *buf;
	u_int len;
{
	struct trf_file *file = arg;
	char *p;
	u_int resid;
	int n;

	if ((int)lseek(file->fd, offset, SEEK_SET) < 0)
		return (TLP_ERR_IO);
	for (p = buf, resid = len; resid != 0; resid -= n, p += n) {
		n = read(file->fd, p, resid);
		if (n < 0)
			return (TLP_ERR_IO);
		if (n == 0)
			return (TLP_ERR_IO);
	}
	return (len);
}

static int
trf_file_open(arg)
	void *arg;
{
	struct trf_file *file = arg;
	int fd;

	if ((fd = open(file->name, F_NOINFLATE)) < 0)
		return (TLP_ERR_OPEN);
	file->fd = fd;
	return (0);
}

/* the image's data loaded at `addr': its length, or an error */
int
trf_load(trf, addr, verify)
	struct trf *trf;
	u_long addr;
	int verify;
{
	struct trf_header *hdr;
	u_int len;
	int ret;

	if (!trf_is_valid(trf))
		return (TLP_ERR_INVAL);
	hdr = &trf->hdr;
	if (!exec_enabled()) {
		if (hdr->flags & TRF_ENCRYPTED)
			return (TLP_ERR_DENIED);
		len = hdr->data_size;
		ret = (*trf->ops->read)(trf->arg, hdr->data_offset, (void *)addr, len);
		if (ret >= 0)
			ret = len;
		return (ret);
	}
	return (trf_load_verified(trf, (void *)addr, verify));
}

static int
trf_is_valid(trf)
	struct trf *trf;
{

	return (trf == &trf_handle);
}

/* the handle opened on the methods' file, with its header read and checked */
static int
trf_open_ops(trfp, ops, arg)
	struct trf **trfp;
	struct trf_ops *ops;
	void *arg;
{
	struct trf *trf = &trf_handle;
	struct trf_header *hdr = &trf->hdr;
	int ret;

	if (trfp == NULL)
		return (TLP_ERR_INVAL);
	if (ops == NULL)
		return (TLP_ERR_INVAL);
	if (trf->open) {
		*trfp = NULL;
		return (TLP_ERR_BUSY);
	}
	trf->open = 1;
	*trfp = trf;
	trf->ops = ops;
	trf->arg = arg;
	if ((ret = (*ops->open)(arg)) >= 0) {
		if ((ret = (*trf->ops->read)(trf->arg, 0, hdr, sizeof(*hdr))) >= 0) {
			if (hdr->magic != TRF_MAGIC || hdr->version > TRF_VERSION ||
			    hdr->data_offset >= hdr->total_size ||
			    hdr->data_size > hdr->total_size - hdr->data_offset)
				ret = TLP_ERR_INVAL;
			else if ((ret = trf_check_header(trf)) >= 0)
				return (0);
		}
		(*trf_handle.ops->close)(trf_handle.arg);
	}
	(*trfp)->open = 0;
	*trfp = NULL;
	return (ret);
}

int
trf_is_encrypted(trf)
	struct trf *trf;
{

	if (trf != &trf_handle)
		return (TLP_ERR_INVAL);
	return ((trf->hdr.flags & TRF_ENCRYPTED) != 0);
}

int
trf_is_signed(trf)
	struct trf *trf;
{

	if (trf != &trf_handle)
		return (TLP_ERR_INVAL);
	return (trf->hdr.flags & TRF_SIGNED);
}

int
trf_get_size(trf, size)
	struct trf *trf;
	u_long *size;
{

	if (trf != &trf_handle)
		return (TLP_ERR_INVAL);
	if (size == NULL)
		return (TLP_ERR_INVAL);
	*size = trf_get_load_size(trf);
	return (0);
}

int
trf_get_entry(trf, entry)
	struct trf *trf;
	u_long *entry;
{
	struct trf_header *hdr = &trf->hdr;

	if (trf != &trf_handle)
		return (TLP_ERR_INVAL);
	if (entry == NULL)
		return (TLP_ERR_INVAL);
	if (hdr->flags & TRF_TYPE)
		return (TLP_ERR_INVAL);
	*entry = hdr->entry;
	return (0);
}

int
trf_get_load_addr(trf, addr)
	struct trf *trf;
	u_long *addr;
{
	struct trf_header *hdr = &trf->hdr;

	if (trf != &trf_handle)
		return (TLP_ERR_INVAL);
	if (addr == NULL)
		return (TLP_ERR_INVAL);
	if (hdr->flags & TRF_TYPE)
		return (TLP_ERR_INVAL);
	*addr = hdr->load_addr;
	return (0);
}

int
trf_close(trf)
	struct trf *trf;
{
	int ret;

	if (trf != &trf_handle)
		return (TLP_ERR_INVAL);
	ret = (*trf->ops->close)(trf->arg);
	trf->open = 0;
	return (ret);
}

/*
 * The data read into `buf' and, when the image is encrypted or its digest is checked, its RSA
 * block opened with the TLP information's modulus: the digest compared (a mismatch disables
 * exec) and the data decrypted. The data's length, or an error (the data cleared).
 */
static int
trf_load_verified(trf, buf, verify)
	struct trf *trf;
	void *buf;
	int verify;
{
	struct trf_header *hdr = &trf->hdr;
	struct platform_tlp_info info;
	struct trf_rsa_block rsa;
	u_char digest[20];
	u_int size;
	int open_rsa, ret;

	verify = verify != 0;
	open_rsa = (verify & hdr->flags) || (hdr->flags & TRF_ENCRYPTED) != 0;
	size = trf_get_data_size(trf);
	if ((*trf->ops->read)(trf->arg, hdr->data_offset, buf, size) < 0)
		ret = TLP_ERR_IO;
	else if (open_rsa &&
	    ((*trf->ops->read)(trf->arg, size + hdr->data_offset, &rsa, sizeof(rsa)) < 0 ||
	    platform_get_tlp_info(&info) < 0 ||
	    tlp_rsa_public_decrypt(info.modulus, (u_char *)&rsa, (u_char *)&rsa,
	    sizeof(rsa)) < 0))
		ret = TLP_ERR_IO;
	else if (verify && (!(hdr->flags & TRF_SIGNED) || sha1_init() < 0 ||
	    sha1_update(hdr, sizeof(*hdr)) < 0 || sha1_update(buf, size) < 0 ||
	    ((hdr->flags & TRF_ENCRYPTED) && (sha1_update(rsa.key, sizeof(rsa.key)) < 0 ||
	    sha1_update(rsa.iv, sizeof(rsa.iv)) < 0)) ||
	    sha1_final(digest) < 0 || memcmp(rsa.digest, digest, sizeof(digest)) != 0)) {
		exec_disable();
		ret = hdr->flags & TRF_ENCRYPTED ? TLP_ERR_DENIED : 0;
	} else if ((hdr->flags & TRF_ENCRYPTED) &&
	    platform_crypt_aes_decrypt(rsa.key, rsa.iv, buf, buf, size) < 0)
		ret = TLP_ERR_IO;
	else
		ret = 0;
	if (open_rsa) {
		platform_cleanse_tlp_info(&info);
		memset(&rsa, 0, sizeof(rsa));
	}
	if (ret < 0) {
		memset(buf, 0, size);
		return (ret);
	}
	return (hdr->data_size);
}
