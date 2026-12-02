/*
 * 0.996.070 crt0_main_snc and process/libc parameters for Welcome Park
 * (pd0:app/NPXS10007/eboot.bin).
 */
#include "wp_sdk.h"

extern void __cxa_set_dso_handle_main(void *dsoHandle);
extern int __cxa_atexit(void (*func)(void *), void *arg, void *dsoHandle);
extern void exit(int status);
extern int main(int argc, char *argv[]);

typedef void (*WpInitFn)(void);
extern WpInitFn __start__Zinit_array[];
extern WpInitFn __stop__Zinit_array[];

void *__dso_handle = (void *)&__dso_handle;

static int sArgc = 0;
static char *sArgv[32];

static uint32_t sHeapSize = 0x10000000U;
static uint32_t sHeapSizeDefault = 0x00040000U;
static uint32_t sHeapExtendedAlloc = 1U;

const WpLibcParam sceLibcParam = {
	sizeof(WpLibcParam),
	0U,
	&sHeapSize,
	&sHeapSizeDefault,
	&sHeapExtendedAlloc,
	NULL,
	0x00996070U,
	0U,
	NULL,
	NULL
};

const WpProcessParam sceProcessParam = {
	sizeof(WpProcessParam),
	0x32505350U, /* 'PSP2' */
	5U,
	0x00996070U,
	"WelcomeParkMain",
	0x10000100,
	0x00040000U,
	0U,
	"NPXS10007",
	0U,
	0x00070000U,
	&sceLibcParam
};

int atexit(void (*func)(void))
{
	return __cxa_atexit((void (*)(void *))func, NULL, &__dso_handle);
}

int __get_argc(void)
{
	return sArgc;
}

char **__get_argv(void)
{
	return sArgv;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

static void runCrtStart(SceSize arglen, const void *argp)
{
	__dso_handle = (void *)&__dso_handle;
	__cxa_set_dso_handle_main(&__dso_handle);

	sArgc = 0;
	const char *base = (const char *)argp;
	const char *cursor = base;
	while (cursor && sArgc < 31 && (SceSize)(cursor - base) < arglen) {
		sArgv[sArgc++] = (char *)cursor;
		while (*cursor != '\0' && (SceSize)(cursor - base) < arglen)
			++cursor;
		++cursor;
	}
	sArgv[sArgc] = NULL;

	for (WpInitFn *fn = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn)
			(*fn)();
	}

	int status = main(sArgc, sArgv);
	exit(status);
	for (;;) {
	}
}

int module_start(SceSize arglen, const void *argp)
{
	runCrtStart(arglen, argp);
	return 0;
}
