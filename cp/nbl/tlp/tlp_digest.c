/*
 * tlp_digest.c - the digest a boot profile's signature holds: SHA-1 over the profile's data
 * and, when it names a kernel, the RSA block of the kernel's TRF image (so the profile is
 * signed for that kernel)
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "trf.h"
#include "tlp.h"

int
tlp_digest(data, len, kernel, digest)
	const void *data;
	u_int len;
	const char *kernel;
	u_char *digest;
{
	struct trf *trf;
	u_char rsa[TRF_RSA_SIZE];
	int ret, with_kernel;

	if (*kernel == '\0') {
		with_kernel = 0;
	} else {
		if ((ret = trf_open(&trf, kernel)) < 0)
			return (ret);
		if (!trf_is_signed(trf))
			ret = TLP_ERR_VERIFY;
		else
			ret = (*trf->ops->read)(trf->arg,
			    trf->hdr.data_offset + trf_get_data_size(trf), rsa, sizeof(rsa));
		if (ret < 0) {
			trf_close(trf);
			return (ret);
		}
		trf_close(trf);
		with_kernel = 1;
	}
	if (sha1_init() < 0 || sha1_update(data, len) < 0 ||
	    (with_kernel && sha1_update(rsa, sizeof(rsa)) < 0) || sha1_final(digest) < 0)
		return (TLP_ERR_VERIFY);
	return (0);
}
