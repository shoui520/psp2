#include "PRXMain.h"
#include "../Utility/Object.h"
#include <allocator/heap_allocator.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <scetypes.h>

extern "C" {
#include "../../../../../../paf/src/std/stdc++/atexit.h"

void *__dso_handle;
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

__attribute__((noinline)) void emailModuleInit(void)
{
	__dso_handle = &__dso_handle;
	for (void (**init)() = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init)
			(*init)();
	}
	for (void (**init)() = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init)
			(*init)();
	}
}

__attribute__((noinline)) void emailModuleTerm(void)
{
	__cxa_finalize(&__dso_handle);
}

int module_start(SceSize, const void *)
{
	emailModuleInit();
	return 0;
}

int module_stop(SceSize, const void *)
{
	emailModuleTerm();
	return 0;
}

int module_exit(SceSize arglen, const void *)
{
	return arglen;
}
}

static paf::memory::HeapAllocator *s_allocator;

void emailSetAllocator(paf::memory::HeapAllocator *allocator)
{
	s_allocator = allocator;
}

__attribute__((noinline)) void emailFree(void *ptr)
{
	s_allocator->sce_paf_free(ptr);
}

__attribute__((noinline)) void *emailMalloc(size_t size)
{
	return s_allocator->sce_paf_malloc(size);
}

void *emailRealloc(void *ptr, size_t size)
{
	return s_allocator->sce_paf_realloc(ptr, size);
}

void *emailMemalign(size_t alignment, size_t size)
{
	return s_allocator->sce_paf_memalign(alignment, size);
}

void *operator new(size_t size)
{
	return emailMalloc(size);
}

void *operator new[](size_t size)
{
	return emailMalloc(size);
}

void operator delete(void *ptr)
{
	emailFree(ptr);
}

void operator delete[](void *ptr)
{
	emailFree(ptr);
}

int email_atoi(const char *text)
{
	return sce_paf_atoi(text);
}

void *email_memcpy(void *dst, const void *src, size_t size)
{
	return sce_paf_memcpy(dst, src, size);
}

int email_memcmp(const void *left, const void *right, size_t size)
{
	return sce_paf_memcmp(left, right, size);
}

void *email_memmove(void *dst, const void *src, size_t size)
{
	return sce_paf_memmove(dst, src, size);
}

void *email_memset(void *dst, int value, size_t size)
{
	return sce_paf_memset(dst, value, size);
}

int email_strcmp(const char *left, const char *right)
{
	return sce_paf_strcmp(left, right);
}

int email_strncmp(const char *left, const char *right, size_t size)
{
	return sce_paf_strncmp(left, right, size);
}

int email_strcasecmp(const char *left, const char *right)
{
	return sce_paf_strcasecmp(left, right);
}

int email_strncasecmp(const char *left, const char *right, size_t size)
{
	return sce_paf_strncasecmp(left, right, size);
}

char *email_strncpy(char *dst, const char *src, size_t size)
{
	return sce_paf_strncpy(dst, src, size);
}

size_t email_strlen(const char *text)
{
	return sce_paf_strlen(text);
}

char *email_strtok_r(char *text, const char *delimiters, char **save)
{
	return sce_paf_strtok_r(text, delimiters, save);
}

extern "C" void SceEmailEngine_621D8498(IbisObject *object)
{
	delete object;
}

extern "C" void SceEmailEngine_66805192(IbisObject *object)
{
	delete object;
}

extern "C" void SceEmailEngine_5306EEA4(IbisObject *object)
{
	delete object;
}

extern "C" void SceEmailEngine_86D2F016(IbisObject *object)
{
	delete object;
}

extern "C" void SceEmailEngine_1655DFDE(IbisObject *object)
{
	delete object;
}

extern "C" void SceEmailEngine_CDAFC449(IbisObject *object)
{
	delete object;
}
