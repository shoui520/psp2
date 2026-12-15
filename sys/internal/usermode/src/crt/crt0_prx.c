/*
 * crt0_prx.c: the SDK's PRX startup and termination glue for modules linked against shared or static
 * SceLibc (e.g. liblocation_dolce_provider, liblocation_provider). Sets __dso_handle,
 * initializes the static C library, runs .preinit_array/.init_array constructors, and
 * invokes the module's own module_start/module_stop/module_exit.
 */
#include <stddef.h>
#include <scetypes.h>

typedef void (*SceCrt0InitFunc)(void);

extern SceCrt0InitFunc __start__Zpreinit_array[];
extern SceCrt0InitFunc __stop__Zpreinit_array[];
extern SceCrt0InitFunc __start__Zinit_array[];
extern SceCrt0InitFunc __stop__Zinit_array[];

#ifdef SCE_CRT0_LIBC_TLS
#include "../libc/ldtls.h"

extern const LdTlsDescRegionInfo *_sceLdTlsModuleInfo;
extern int __at_quick_exit(void (*func)(void *), void *arg, void *dso);
#else
extern void _sceLibcInit(void);
extern void _sceLibcTerm(void);
#endif
extern int __cxa_atexit(void (*func)(void *), void *arg, void *dso);
extern void __cxa_finalize(void *dso);

extern int module_start(SceSize args, const void *argp) __attribute__((weak));
extern int module_stop(SceSize args, const void *argp) __attribute__((weak));
extern int module_exit(SceSize args, const void *argp) __attribute__((weak));

void *__dso_handle;

__attribute__((noinline))
int _module_start_internal(SceSize args, const void *argp)
{
	SceCrt0InitFunc *init;
	int ret = 0;

	__dso_handle = &__dso_handle;
#ifdef SCE_CRT0_LIBC_TLS
	if (_sceLdTlsModuleInfo != NULL &&
	    _sceLdTlsRegisterModuleInfo(__dso_handle, _sceLdTlsModuleInfo, 0) != 0)
		return 2;
#else
	_sceLibcInit();
#endif
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; init++) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; init++) {
		if (*init != NULL)
			(*init)();
	}
	if (module_start != NULL) {
		int r = module_start(args, argp);

		if (r == 2 || r == 1) {
			__cxa_finalize(&__dso_handle);
#ifdef SCE_CRT0_LIBC_TLS
			if (_sceLdTlsModuleInfo != NULL && _sceLdTlsUnregisterModuleInfo(__dso_handle) != 0)
				return 2;
#endif
			return r;
		}
		ret = r;
	}
	return ret;
}

__attribute__((noinline))
int _module_stop_internal(SceSize args, const void *argp)
{
	int ret = 0;

	if (module_stop != NULL)
		ret = module_stop(args, argp);
	if (ret != 1)
		__cxa_finalize(&__dso_handle);
#ifdef SCE_CRT0_LIBC_TLS
	if (ret != 1 && _sceLdTlsModuleInfo != NULL && _sceLdTlsUnregisterModuleInfo(__dso_handle) != 0)
		return 1;
#else
	_sceLibcTerm();
#endif
	return ret;
}

__attribute__((noinline))
void _module_exit_internal(SceSize args, const void *argp)
{
	if (module_exit != NULL)
		module_exit(args, argp);
	__cxa_finalize(&__dso_handle);
#ifdef SCE_CRT0_LIBC_TLS
	if (_sceLdTlsModuleInfo != NULL)
		_sceLdTlsUnregisterModuleInfo(__dso_handle);
#else
	_sceLibcTerm();
#endif
}

#ifdef SCE_CRT0_LIBC_TLS
int at_quick_exit(void (*func)(void))
{
	return __at_quick_exit((void (*)(void *))func, NULL, &__dso_handle);
}
#endif

int atexit(void (*func)(void))
{
	return __cxa_atexit((void (*)(void *))func, NULL, &__dso_handle);
}

int __module_start__(SceSize args, const void *argp)
{
	return _module_start_internal(args, argp);
}

int __module_stop__(SceSize args, const void *argp)
{
	return _module_stop_internal(args, argp);
}

void __module_exit__(SceSize args, const void *argp)
{
	_module_exit_internal(args, argp);
}
