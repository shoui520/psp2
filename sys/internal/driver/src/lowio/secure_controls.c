/* GRAB secure-monitor services: the monitor also gets the registers a caller leaves unset. */
#include "lowio_internal.h"
#include <driver/grab.h>

uint32_t Smc11B(uint32_t mask, uint32_t enable);
uint32_t Smc11C(uint32_t handle, int32_t value);
uint32_t Smc11D(uint32_t bank, uint32_t paddr);
uint32_t Smc11EOperation0(void);
uint32_t Smc11EOperation1(uint32_t mode);
uint32_t Smc11EOperation2(void);
uint32_t Smc11F(uint32_t which);
uint32_t Smc121(uint32_t first, uint32_t second);

int LowioGrabInit(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

uint32_t SceGrabForDriver_B22EE8BC(uint32_t mask, uint32_t enable)
{
	return Smc11B(mask, enable);
}

uint32_t SceGrabForDriver_188BBCC8(uint32_t handle, int32_t value)
{
	return Smc11C(handle, value);
}

uint32_t SceGrabForDriver_E9C25A28(uint32_t bank, uint32_t paddr)
{
	return Smc11D(bank, paddr);
}

uint32_t SceGrabForDriver_072B8D93(uint32_t mode)
{
	return Smc11EOperation1(mode);
}

uint32_t SceGrabForDriver_379130B2(void)
{
	return Smc11EOperation2();
}

uint32_t SceGrabForDriver_F13C63DD(void)
{
	return Smc11EOperation0();
}

/* which: 1 to 3; the monitor waits on it */
uint32_t SceGrabForDriver_5F36ABC4(uint32_t which)
{
	return Smc11F(which);
}

/* two compat memory banks, 0 to 7 each */
uint32_t SceGrabForDriver_1F292554(uint32_t first, uint32_t second)
{
	return Smc121(first, second);
}
