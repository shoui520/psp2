/*
 * SceAppSettings: the static constructors and destructors run for the module (0x810259EC,
 * 0x81025A42).
 */
#include <stddef.h>
#include <scetypes.h>
#include "app_settings_internal.h"

extern "C" {
extern void *__dso_handle;
void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

void __cxa_finalize(void *dso);
}

void appSettingsRunInitArray(void)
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

void appSettingsRunFiniArray(void)
{
	__cxa_finalize(&__dso_handle);
}
