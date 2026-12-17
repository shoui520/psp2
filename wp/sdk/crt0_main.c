/*
 * SDK 0.996 program startup (crt0_main_snc.o): module_start -> _initialize
 * registers __dso_handle, splits the argument block into __argc/__argv, runs
 * .preinit_array and .init_array constructors, calls main and exit.
 */
#include <stddef.h>
#include <stdint.h>

#define SCE_CRT0_ARGV_MAX	32

typedef void (*SceCrt0InitFunc)(void);

extern void __cxa_set_dso_handle_main(void *handle);
extern int __cxa_atexit(void (*func)(void *), void *arg, void *dso);

extern SceCrt0InitFunc __start__Zpreinit_array[];
extern SceCrt0InitFunc __stop__Zpreinit_array[];
extern SceCrt0InitFunc __start__Zinit_array[];
extern SceCrt0InitFunc __stop__Zinit_array[];

extern int main(int argc, char *argv[]) __attribute__((weak));
extern void exit(int status);

void *__dso_handle = NULL;

static int __argc = 0;
static char *__argv[SCE_CRT0_ARGV_MAX] = { NULL };

void _initialize(uint32_t args, char *argp) __attribute__((noreturn));

void module_start(uint32_t args, const void *argp)
{
	_initialize(args, (char *)argp);
}

void _initialize(uint32_t args, char *argp)
{
	SceCrt0InitFunc *init;
	char *arg = argp;
	int argc, length;

	__dso_handle = &__dso_handle;
	__cxa_set_dso_handle_main(&__dso_handle);
	__argc = 0;
	for (argc = 0; argc < SCE_CRT0_ARGV_MAX - 1; argc++) {
		if (arg - argp >= (int)args)
			break;
		__argv[argc] = arg;
		for (length = 0; arg[length] != '\0'; length++)
			;
		arg += length + 1;
	}
	__argc = argc;
	__argv[argc] = NULL;

	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; init++) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; init++) {
		if (*init != NULL)
			(*init)();
	}

	exit(main(__argc, __argv));
	for (;;)
		;
}

int _stop(void)
{
	return 0;
}

int atexit(void (*func)(void))
{
	return __cxa_atexit((void (*)(void *))func, NULL, &__dso_handle);
}

int getargc(void)
{
	return __argc;
}

char **getargv(void)
{
	return __argv;
}
