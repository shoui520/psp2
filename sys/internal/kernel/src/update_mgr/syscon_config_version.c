#include "spkg_peripherals.h"
#include <kernel/update_mgr.h>
#include <driver/ernie/syscon.h>

int SysconUtilGetConfigVersion(uint32_t *version)
{
	uint16_t information[4];
	int result;

	result = SceSysconForDriver_CE48E8EB(information);
	if (result)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	*version = (uint16_t)((information[0] << 8) | (information[0] >> 8));
	return result;
}
