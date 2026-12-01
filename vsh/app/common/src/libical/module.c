/*
 * SceLibical / SceLibicalss module start and stop: static constructor table
 * and destructor teardown via paf's __cxa_finalize.
 */
#include <stddef.h>
#include <scetypes.h>
#include "../../../../paf/src/std/stdc++/atexit.h"

void *__dso_handle;

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

static void libicalCrtInit(void);
static void libicalCrtTerm(void);

int module_start(SceSize argSize, const void *argp)
{
	(void)argSize;
	(void)argp;
	libicalCrtInit();
	return 0;
}

int module_stop(SceSize argSize, const void *argp)
{
	(void)argSize;
	(void)argp;
	libicalCrtTerm();
	return 0;
}

static __attribute__((noinline)) void libicalCrtInit(void)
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

static __attribute__((noinline)) void libicalCrtTerm(void)
{
	__cxa_finalize(&__dso_handle);
}
