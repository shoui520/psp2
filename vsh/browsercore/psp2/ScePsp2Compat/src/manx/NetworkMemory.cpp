#include <manx/NetworkMemory.h>

#include <stdlib.h>
#include <string.h>

extern "C" {
void *mspace_create_internal(void *base, size_t capacity, int locked);
int mspace_destroy(void *msp);
void *mspace_malloc(void *msp, size_t bytes);
void mspace_free(void *msp, void *mem);
void *mspace_realloc(void *msp, void *mem, size_t bytes);
void *mspace_calloc(void *msp, size_t nmemb, size_t size);
int __aeabi_atexit(void *object, void (*destroyer)(void *), void *dso_handle);
extern void *__dso_handle;
}

static void *s_networkMspace = 0;

static int s_networkMemoryAtExit = __aeabi_atexit(0, (void (*)(void *))ScePsp2Compat_ACCE85CA, __dso_handle);

extern "C" {

void *ScePsp2Compat_5002280E(void)
{
	if (s_networkMspace == 0)
		s_networkMspace = mspace_create_internal(0, 0, 6);
	return s_networkMspace;
}

void ScePsp2Compat_ACCE85CA(void)
{
	if (s_networkMspace != 0) {
		mspace_destroy(s_networkMspace);
		s_networkMspace = 0;
	}
}

void *ScePsp2Compat_7C6402D5(size_t size)
{
	return mspace_malloc(s_networkMspace, size);
}

void ScePsp2Compat_2D7C9C05(void *ptr)
{
	mspace_free(s_networkMspace, ptr);
}

void *ScePsp2Compat_CB150792(void *ptr, size_t size)
{
	return mspace_realloc(s_networkMspace, ptr, size);
}

char *ScePsp2Compat_F31AD582(const char *str)
{
	int len = (int)strlen(str);
	if (len < 0)
		return 0;
	int allocSize = len + 1;
	if (allocSize <= 0)
		return 0;
	char *copy = (char *)mspace_malloc(s_networkMspace, (size_t)allocSize);
	if (copy != 0)
		memcpy(copy, str, (size_t)allocSize);
	return copy;
}

void *ScePsp2Compat_7EC3681C(size_t nmemb, size_t size)
{
	return mspace_calloc(s_networkMspace, nmemb, size);
}

} // extern "C"
