/*
 * NGP/kermit/src/lib/libpd/ether.c
 *
 * Wired Ethernet PHY diagnostics (Dolce / PSTV) over ScePdEther.
 */

#include "libpd.h"

int pdLibEtherGetMac(SceUInt8 mac[6])
{
	if (mac == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	return ScePdEther_1C0A3D42(mac);
}

int pdLibEtherReadPhyReg(int reg, SceUInt16 *val)
{
	return ScePdEther_78E3FC70(reg, val);
}

int pdLibEtherWritePhyReg(int reg, SceUInt16 val)
{
	return ScePdEther_95F6338D(reg, val);
}

int pdLibEtherGetLinkStatus(int *linkUp)
{
	return ScePdEther_BBB6E7B7(linkUp);
}

int pdLibEtherSetLoopback(int enable)
{
	return ScePdEther_FE1CD724(enable);
}
