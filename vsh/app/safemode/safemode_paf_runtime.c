/*
 * safemode_paf_runtime.c: static 3.65 PAF C/C++ runtime hooks needed by SafeMode
 * (ScePafStdc_D608246A, __cxa_pure_virtual, StdioInitialize).
 */
#include <stddef.h>
#include <scetypes.h>
#include "src/std/stdc/stdlib.h"
#include "src/std/stdc++/atexit.h"
#include "src/thread/mutex.h"

extern void *__dso_handle;
static Mutex s_stdioMutex;

int ScePafStdc_D608246A(void)
{
	sce_paf_printf_dummy();
	__breakpoint(0);
	return -1;
}

void __cxa_pure_virtual(void)
{
}

int StdioInitialize(void)
{
	MutexConstruct(&s_stdioMutex, "ScePafStdio", MutexOption_None);
	return __aeabi_atexit(&s_stdioMutex, (void (*)(void *))MutexDestroy, &__dso_handle);
}
