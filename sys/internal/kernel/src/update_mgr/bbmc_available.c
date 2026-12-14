#include <kernel/modulemgr_driver.h>
#include "bbmc_update.h"

int BbmcUtilIsAvailable(void)
{
	int (*volatile getVersion)(int, uint32_t *) = sceBbmcDLUpdaterGetArchiveVersionForDriver;

	if (SceModulemgrForDriver_BBE1771C("SceBbmc") < 0)
		return 0;
	return getVersion != 0;
}
