/*
 * SceGameCardInstallerPlugin: a device's size (0x8100F010), and the static constructors and
 * destructors run for the module (0x8100F078, 0x8100F0CE).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/libkernel.h>
#include "gamecard_installer_plugin.h"

extern "C" {
extern void *__dso_handle;
void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

void __cxa_finalize(void *dso);
}

int gameCardInstallerGetDeviceSize(const char *device, SceUInt64 *maxSize, SceUInt64 *freeSize)
{
	GameCardDevInfo info;

	sceClibMemset(&info, 0, sizeof(info));

	int ret = sceIoDevctl(device, GAMECARD_DEVCTL_GET_INFO, NULL, 0, &info, sizeof(info));

	if (ret == 0) {
		*maxSize = info.maxSize;
		*freeSize = info.freeSize;
	}
	return ret;
}

void gameCardInstallerRunInitArray(void)
{
	void (**init)(void);

	__dso_handle = &__dso_handle;
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
}

void gameCardInstallerRunFiniArray(void)
{
	__cxa_finalize(&__dso_handle);
}
