#include "spkg_peripherals.h"
#include <update_mgr/update_mgr.h>
#include <deci4p_cpup/cpup.h>

int CpUtilCheckFirmwareType(uint64_t hardwareInfo)
{
	unsigned int protocol = 0;
	unsigned int packageVersion = 0;
	unsigned int boardVersion = 0;

	if (!updateCpupConnected)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	if (sceDeci4pCpupInquireVersionForDriver(&protocol, &packageVersion,
		&boardVersion))
		return SCE_SBL_US_ERROR_IO;
	if (boardVersion - 3 <= 1)
		boardVersion = 2;
	return boardVersion == (uint32_t)(hardwareInfo >> 32) ?
		0 : SCE_SBL_US_ERROR_NOT_FOUND;
}
