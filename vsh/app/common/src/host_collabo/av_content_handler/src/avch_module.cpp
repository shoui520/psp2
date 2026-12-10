/*
 * SceAvContentHandler: a device's size (0x8102A734), and the static constructors and
 * destructors run for the module (0x8102A79C, 0x8102A7F2).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/libkernel.h>
#include <iofilemgr/iofilemgr_common.h>
#include "avch_internal.h"

extern "C" {
extern void *__dso_handle;
void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

void __cxa_finalize(void *dso);
}

int avchGetDeviceSize(const char *device, SceUInt64 *maxSize, SceUInt64 *freeSize)
{
	SceIoDevInfo info;

	sceClibMemset(&info, 0, sizeof(info));

	int ret = sceIoDevctl(device, 0x3001, NULL, 0, &info, sizeof(info));

	if (ret == 0) {
		*maxSize = info.maxSize;
		*freeSize = info.freeSize;
	}
	return ret;
}

void avchRunInitArray(void)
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

void avchRunFiniArray(void)
{
	__cxa_finalize(&__dso_handle);
}
