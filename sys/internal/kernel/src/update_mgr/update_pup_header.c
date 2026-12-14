#include <kernel/iofilemgr_driver.h>
#include "update_internal.h"

int sceSblUsVerifyPupHeader(const char *path)
{
	SceUID fd;
	int result;

	fd = sceIoOpen(path, 0x4000001, 0);
	if (fd < 0)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	result = PupUtilVerifyPupHeader(fd, 1, 0);
	sceIoClose(fd);
	return result;
}
