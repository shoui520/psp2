/*
 * bootprof_auth.c - a boot profile's signature: its "sign" parameter, in hex, signs the
 * profile's packed data together with its kernel
 */
#include <sys/types.h>
#include <sys/errno.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "bootprof.h"
#include "nbl.h"

#define BOOTPROF_AUTH_SIGN_LEN	256	/* the signature, in bytes */

/* the value of the hex digit c; 0 for any other character */
static int
hexval(char c)
{
	if (c >= '0' && c <= '9')
		return (c - '0');
	if (c >= 'a' && c <= 'f')
		return (c - 'a' + 10);
	if (c >= 'A' && c <= 'F')
		return (c - 'A' + 10);
	return (0);
}

/* check the signature of profile name */
int
bootprof_auth(const char *name)
{
	char *sign, *kernel;
	u_char *sig;
	void *data;
	u_int size;
	int len, siglen, ret, i, j;

	ret = bootprof_get_param(name, BOOTPROF_SIGN, &sign);
	if (ret < 0) {
#line 55
		NBL_ERR("cannot get sign param for '%s'\n", name);
		return (ret);
	}
	ret = bootprof_get_param(name, BOOTPROF_KERNEL, &kernel);
	if (ret < 0) {
#line 62
		NBL_ERR("cannot get kernel param for '%s'\n", name);
		return (ret);
	}
	len = strlen(sign);
	if ((len & 1) != 0 || *sign == '\0')
		return (-EAUTH);
	size = bootprof_profile_size();
	sig = alloc(BOOTPROF_AUTH_SIGN_LEN);
	if (sig == NULL) {
#line 78
		NBL_ERR("cannot allocate memory for sign\n");
		return (-ENOMEM);
	}
	data = alloc(size);
	if (data == NULL) {
#line 83
		NBL_ERR("cannot allocate memory for data\n");
		ret = -ENOMEM;
	} else {
		siglen = len / 2;
		for (i = 0, j = 0; i != siglen; i++, j += 2)
			sig[i] = hexval(sign[j]) << 4 | hexval(sign[j + 1]);
		ret = bootprof_pack_profile(name, data, size);
		if (ret < 0) {
#line 97
			NBL_ERR("cannot get packed data for '%s'\n", name);
		} else
			ret = verify_signature(data, ret, sig, siglen, kernel);
		free(data, size);
	}
	free(sig, BOOTPROF_AUTH_SIGN_LEN);
	return (ret);
}
