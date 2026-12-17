#include <scetypes.h>

extern "C" {
#include "../../../../../../paf/src/std/stdc++/atexit.h"

void *__dso_handle;
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

__attribute__((noinline)) void emailModuleInit(void)
{
	__dso_handle = &__dso_handle;
	for (void (**init)() = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init)
			(*init)();
	}
	for (void (**init)() = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init)
			(*init)();
	}
}

__attribute__((noinline)) void emailModuleTerm(void)
{
	__cxa_finalize(&__dso_handle);
}

int module_start(SceSize, const void *)
{
	emailModuleInit();
	return 0;
}

int module_stop(SceSize, const void *)
{
	emailModuleTerm();
	return 0;
}

int module_exit(SceSize arglen, const void *)
{
	return arglen;
}
}
