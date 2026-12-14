/* Descriptive file name: no source-file debug records exist in the original. */
#include "mgvideo_private.h"
#include <kernel/threadmgr_driver.h>

void notifyContextFinalized(void)
{
}

int lockVideoDriver(void)
{
	return sceKernelLockMutex(driverMutex, 1, 0);
}

int unlockVideoDriver(void)
{
	return sceKernelUnlockMutex(driverMutex, 1);
}
