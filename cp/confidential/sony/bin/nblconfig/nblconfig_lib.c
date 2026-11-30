/*
 * nblconfig_lib.c - the boot config's operations, on the platform's implementation
 */
#include <stddef.h>

#include "nblconfig.h"

/* called once the boot state is BOOT_DONE, when set */
int (*nblconfig_bootdone_hook)(void);

int
nblconfig_bootdone(void)
{
	int ret;

	if (nblconfig_ops.bootdone == NULL)
		return NBLCONFIG_EBOOTDONE;
	ret = nblconfig_ops.bootdone();
	if (ret == 0 && nblconfig_bootdone_hook != NULL)
		ret = nblconfig_bootdone_hook();
	return ret;
}

int
nblconfig_ksel(int ksel)
{
	if (ksel != NBLCONFIG_KSEL_RECOVERY && ksel != NBLCONFIG_KSEL_NORMAL)
		return NBLCONFIG_EINVAL;
	if (nblconfig_ops.ksel == NULL)
		return NBLCONFIG_EKSEL;
	return nblconfig_ops.ksel(ksel);
}

int
nblconfig_show(struct nblconfig *config)
{
	if (config == NULL)
		return NBLCONFIG_EINVAL;
	if (nblconfig_ops.show == NULL)
		return NBLCONFIG_ESHOW;
	return nblconfig_ops.show(config);
}
