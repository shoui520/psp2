/*
 * NGP/kermit/src/lib/crt0/crt0.c
 *
 * Self-contained Sony PSP2 crt0 entry point (mirrors 0x81000154..0x8100031a
 * in factTest_3.50_sdk400_base.elf) plus thin libc/libm forwarding wrappers
 * to SceLibKernel / SceLibm imports.
 */

#include "kermit_types.h"
#include "sce_kernel.h"

extern int main(int argc, char *argv[]);

extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

/* Dinkumware SceLibm trigonometric entry points imported via SceLibm */
float  _FSinx(float x, unsigned int quadrant, int dflag);
double _Sinx(double x, unsigned int quadrant, int dflag);

/* SceLibKernel string helper */
char *sceClibStrchr(const char *s, int c);

/* DSO handle & argument storage (mirrors 0x818EC044 and 0x818F091C) */
void *__dso_handle = SCE_NULL;
static void *s_tls_info = SCE_NULL;
static int   s_argc = 0;
static char *s_argv[32];

static void run_init_array(void)
{
	void (**fn)(void);

	for (fn = __start__Zpreinit_array; fn < __stop__Zpreinit_array; fn++) {
		if (*fn != SCE_NULL)
			(*fn)();
	}
	for (fn = __start__Zinit_array; fn < __stop__Zinit_array; fn++) {
		if (*fn != SCE_NULL)
			(*fn)();
	}
}

static void __attribute__((noreturn)) crt0_start(SceSize arglen, const void *argp)
{
	const char *cursor = (const char *)argp;
	int argc = 0;
	int ret;

	__dso_handle = (void *)&__dso_handle;
	__cxa_set_dso_handle_main(__dso_handle);

	if (s_tls_info != SCE_NULL) {
		if (_sceLdTlsRegisterModuleInfo(__dso_handle, s_tls_info, 1) != 0)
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

	run_init_array();

	ret = main(s_argc, s_argv);
	exit(ret);
	for (;;)
		sceKernelExitThread(ret);
}

int module_start(SceSize arglen, const void *argp)
{
	crt0_start(arglen, argp);
	return 0;
}

int atexit(void (*func)(void))
{
	return __cxa_atexit((void (*)(void *))func, SCE_NULL, &__dso_handle);
}

int at_quick_exit(void (*func)(void))
{
	return __at_quick_exit((void (*)(void *))func, SCE_NULL, &__dso_handle);
}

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

/* Thin forwarding wrappers for standard math/string calls used by libpd & factTest */
float sinf(float x)
{
	return _FSinx(x, 0, 0);
}

float cosf(float x)
{
	return _FSinx(x, 1, 0);
}

double sin(double x)
{
	return _Sinx(x, 0, 0);
}

double cos(double x)
{
	return _Sinx(x, 1, 0);
}

char *strchr(const char *s, int c)
{
	return sceClibStrchr(s, c);
}

char *strcpy(char *dst, const char *src)
{
	char *out = dst;
	while ((*dst++ = *src++) != '\0')
		;
	return out;
}

int abs(int x)
{
	return (x < 0) ? -x : x;
}

float fabsf(float x)
{
	return (x < 0.0f) ? -x : x;
}

unsigned long strtoul(const char *nptr, char **endptr, int base)
{
	const char *p = nptr;
	unsigned long acc = 0;
	int neg = 0;
	int any = 0;

	if (p == SCE_NULL) {
		if (endptr != SCE_NULL)
			*endptr = SCE_NULL;
		return 0;
	}

	while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\f' || *p == '\v')
		p++;

	if (*p == '-') {
		neg = 1;
		p++;
	} else if (*p == '+') {
		p++;
	}

	if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
		p += 2;
		base = 16;
	} else if (base == 0) {
		base = (*p == '0') ? 8 : 10;
	}

	if (base < 2 || base > 36) {
		if (endptr != SCE_NULL)
			*endptr = (char *)nptr;
		return 0;
	}

	while (*p != '\0') {
		int c = (unsigned char)*p;
		int d;
		if (c >= '0' && c <= '9')
			d = c - '0';
		else if (c >= 'a' && c <= 'z')
			d = c - 'a' + 10;
		else if (c >= 'A' && c <= 'Z')
			d = c - 'A' + 10;
		else
			break;
		if (d >= base)
			break;
		acc = acc * (unsigned long)base + (unsigned long)d;
		any = 1;
		p++;
	}

	if (endptr != SCE_NULL)
		*endptr = (char *)(any ? p : nptr);

	return neg ? (unsigned long)(-(long)acc) : acc;
}

char *strstr(const char *haystack, const char *needle)
{
	SceSize nlen;

	if (haystack == SCE_NULL || needle == SCE_NULL)
		return SCE_NULL;
	if (*needle == '\0')
		return (char *)haystack;

	nlen = strlen(needle);
	for (; *haystack != '\0'; haystack++) {
		if (*haystack == *needle && strncmp(haystack, needle, nlen) == 0)
			return (char *)haystack;
	}
	return SCE_NULL;
}
