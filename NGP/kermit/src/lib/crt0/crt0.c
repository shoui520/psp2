/*
 * NGP/kermit/src/lib/crt0/crt0.c
 *
 * Self-contained Sony PSP2 crt0 entry point matching Sony's SDK crt0
 * (0x81000144..0x8100030a in battCheck_3.650.011.elf and
 * 0x81000154..0x8100031a in factTest_3.50_sdk400_base.elf).
 */

#include "kermit_types.h"
#include "sce_kernel.h"

extern int main(int argc, char *argv[]);

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

/* Optional weak module preload list provided by applications */
extern const char * const sce_preload_module_list[] __attribute__((weak));
extern const SceUInt32 sce_preload_module_num __attribute__((weak));

/* DSO handle, TLS metadata & parsed argument storage */
void *__dso_handle = SCE_NULL;
void *__sce_tls_info = SCE_NULL;
static int   s_argc = 0;
static char *s_argv[32];

void __attribute__((noreturn)) _start(SceSize arglen, const void *argp)
{
	const char *cursor = (const char *)argp;
	int argc = 0;
	void (**fn)(void);
	int ret;

	__dso_handle = (void *)&__dso_handle;
	__cxa_set_dso_handle_main(__dso_handle);

	if (__sce_tls_info != SCE_NULL) {
		if (_sceLdTlsRegisterModuleInfo(__dso_handle, __sce_tls_info, 1) != 0)
			abort();
	}

	s_argc = 0;
	if ((SceInt32)arglen > 0 && cursor != SCE_NULL) {
		const char *end = cursor + arglen;
		while (cursor < end && argc < 31) {
			s_argv[argc++] = (char *)cursor;
			while (cursor < end && *cursor != '\0')
				cursor++;
			if (cursor < end)
				cursor++;
		}
		s_argc = argc;
	}
	s_argv[s_argc] = SCE_NULL;

	if (sce_preload_module_list != SCE_NULL && &sce_preload_module_num != SCE_NULL) {
		SceUInt32 i;
		SceUInt32 count = sce_preload_module_num;
		for (i = 0; i < count; i++) {
			ret = sceKernelLoadStartModule(sce_preload_module_list[i], 0, SCE_NULL, 0, SCE_NULL, SCE_NULL);
			if (ret < 0) {
				sceClibPrintf("Preload module failed 0x%08x : %s\n", ret, sce_preload_module_list[i]);
				abort();
			}
		}
	}

	for (fn = __start__Zpreinit_array; fn < __stop__Zpreinit_array; fn++) {
		if (*fn != SCE_NULL)
			(*fn)();
	}
	for (fn = __start__Zinit_array; fn < __stop__Zinit_array; fn++) {
		if (*fn != SCE_NULL)
			(*fn)();
	}

	ret = main(s_argc, s_argv);
	exit(ret);
	for (;;)
		sceKernelExitThread(ret);
}

int module_start(SceSize arglen, const void *argp)
{
	_start(arglen, argp);
	return 0;
}

int module_stop(void)
{
	return 0;
}

int atexit(void (*func)(void))
{
	return __cxa_atexit((void (*)(void *))func, SCE_NULL, &__dso_handle);
}

#if !defined(KERMIT_SDK_VERSION) || KERMIT_SDK_VERSION >= 0x03500000u
int at_quick_exit(void (*func)(void))
{
	return __at_quick_exit((void (*)(void *))func, SCE_NULL, &__dso_handle);
}
#endif

int __aeabi_idiv0(int val)
{
	__sce_aeabi_idiv0();
	return val;
}

SceInt64 __aeabi_ldiv0(SceInt64 val)
{
	__sce_aeabi_ldiv0();
	return val;
}

int _sceGetArgc(void)
{
	return s_argc;
}

char **_sceGetArgv(void)
{
	return s_argv;
}
