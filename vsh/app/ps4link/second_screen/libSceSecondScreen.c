#include <stddef.h>
#include <scetypes.h>
#include <src/std/stdc++/atexit.h>
#include <skeleton.h>

void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

static __attribute__((noinline)) void secondScreenModuleInit(void)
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

static __attribute__((noinline)) void secondScreenModuleTerm(void)
{
	__cxa_finalize(&__dso_handle);
}

int module_start(SceSize argSize, const void *argp)
{
	secondScreenModuleInit();
	return 0;
}

int module_stop(SceSize argSize, const void *argp)
{
	secondScreenModuleTerm();
	return 0;
}

STUB(sceSecondScreenTerm)
STUB(sceSecondScreenInit)
STUB(sceSecondScreenGetStatus)
