/*
 * PRX C++ static constructor / destructor hooks for SceNpMessage.
 */
#include <stddef.h>
#include <scetypes.h>

typedef void (*SceInitFunc)(void);

extern SceInitFunc __start__Zinit_array[] __attribute__((weak));
extern SceInitFunc __stop__Zinit_array[] __attribute__((weak));
extern void __cxa_finalize(void *dso);

void *__dso_handle;

/* Static PAF global heap configuration for SceNpMessage (512 KB) */
SceUInt32 global_heap_size = 0x00080000;
SceInt32 sce_paf_is_common_dialog_mode = 0;
SceInt32 global_heap_alignment = 0;
SceInt32 global_heap_disable_assert_on_alloc_failure = 0;

char *sce_paf_strstr(const char *haystack, const char *needle)
{
	const char *h;
	const char *n;

	if (*needle == '\0')
		return (char *)haystack;
	for (; *haystack != '\0'; ++haystack) {
		h = haystack;
		n = needle;
		while (*n != '\0' && *h == *n) {
			++h;
			++n;
		}
		if (*n == '\0')
			return (char *)haystack;
	}
	return NULL;
}

void psmModuleCrtInit(void)
{
	SceInitFunc *fn;

	__dso_handle = &__dso_handle;
	for (fn = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}
}

void psmModuleCrtFini(void)
{
	__cxa_finalize(&__dso_handle);
}
