/*
 * SceMtpClient module entry points and C++ runtime init/fini (0x81000000..0x8100007A).
 */
#include <stddef.h>
#include <scetypes.h>
#include "../../../../paf/src/std/stdc++/atexit.h"

void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

static void mtpClientModuleInit(void);
static void mtpClientModuleTerm(void);

/* 0x81000000 */
int module_start(SceSize argSize, const void *argp)
{
	(void)argSize;
	(void)argp;
	mtpClientModuleInit();
	return 0;
}

/* 0x8100000A */
int module_stop(SceSize argSize, const void *argp)
{
	(void)argSize;
	(void)argp;
	mtpClientModuleTerm();
	return 0;
}

/* 0x81000014 */
static __attribute__((noinline)) void mtpClientModuleInit(void)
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

/* 0x8100006A */
static __attribute__((noinline)) void mtpClientModuleTerm(void)
{
	__cxa_finalize(&__dso_handle);
}
