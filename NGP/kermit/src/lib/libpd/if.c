/*
 * NGP/kermit/src/lib/libpd/if.c
 *
 * Loopback (LO0: 127.0.0.1/255.0.0.0) interface bring-up & tear-down.
 */

#include "libpd.h"

int pdNetIfLoUp(void)
{
	int ret = sceNetSyscallControl(0, 0, SCE_NULL, 0);
	if (ret < 0)
		PD_LOG_ERR("if.c", 23, "if.c, 23, ret=%x\n", ret);
	return SCE_OK;
}

int pdNetIfLoDown(void)
{
	int ret = sceNetSyscallControl(0, 1, SCE_NULL, 0);
	if (ret < 0)
		PD_LOG_ERR("if.c", 106, "if.c, 106, ret=%x\n", ret);
	return SCE_OK;
}

int pdLibNetIfUp(int ifIndex)
{
	return sceNetSyscallControl(ifIndex, 0, SCE_NULL, 0);
}

int pdLibNetIfDown(int ifIndex)
{
	return sceNetSyscallControl(ifIndex, 1, SCE_NULL, 0);
}
