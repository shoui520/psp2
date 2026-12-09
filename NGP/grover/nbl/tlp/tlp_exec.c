/*
 * tlp_exec.c - whether what NBL loaded may run, a boot profile's signature, and the TLP
 * information's end: erased before anything else runs, or left for Linux
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "nbl.h"
#include "nbl_mach.h"
#include "platform.h"
#include "tlp.h"

#define	SHA1_DIGEST_LENGTH	20

int	tlp_setup_linux __P((void));
int	tlp_terminate __P((void));

/* cleared by the first image that fails its check, or is loaded unchecked */
static int exec_enable = 1;

/* Linux gets the scattered TLP information; NBL's own copy is erased */
int
tlp_setup_linux()
{

	platform_set_linux_tlp_info();
	platform_terminate_tlp_info();
	return (0);
}

/*
 * The signature (an RSA block under the TLP information's modulus) holds the digest of the
 * data and of `kernel', the TRF image the data is signed for.
 */
int
verify_signature(data, len, sign, signlen, kernel)
	const void *data;
	int len;
	const u_char *sign;
	int signlen;
	const char *kernel;
{
	struct platform_tlp_info info;
	u_char plain[TRF_RSA_SIZE], digest[SHA1_DIGEST_LENGTH];
	int ret;

	if (data == NULL || sign == NULL)
		return (TLP_ERR_INVAL);
	if (kernel == NULL || signlen != TRF_RSA_SIZE)
		return (TLP_ERR_INVAL);
	if (!exec_enabled())
		return (TLP_ERR_VERIFY);
	if (platform_get_tlp_info(&info) < 0)
		return (TLP_ERR_IO);
	if (tlp_rsa_public_decrypt(info.modulus, sign, plain, sizeof(plain)) !=
	    sizeof(digest) || tlp_digest(data, len, kernel, digest) < 0)
		ret = TLP_ERR_IO;
	else if (memcmp(plain, digest, sizeof(digest)) != 0)
		ret = TLP_ERR_VERIFY;
	else
		ret = 0;
	platform_cleanse_tlp_info(&info);
	memset(plain, 0, sizeof(plain));
	memset(digest, 0, sizeof(digest));
	return (ret);
}

int
exec_enabled()
{

	return (exec_enable != 0);
}

void
exec_failed()
{

	nbl_fatal("cannot exec kernel");
}

void
exec_disable()
{

	if (exec_enable)
		exec_enable = 0;
}

int
tlp_terminate()
{

	platform_terminate_tlp_info();
	return (0);
}
