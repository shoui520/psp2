#ifndef NGP_KERMIT_SCE_SBL_LIBC_STUB_H
#define NGP_KERMIT_SCE_SBL_LIBC_STUB_H

#include "kermit_types.h"

#ifdef __cplusplus
extern "C" {
#endif

int     sblLibcStubHeapInit(SceSize size);
SceBool sblLibcStubHeapTerm(void);
void   *sblLibcStubMalloc(SceSize size);
void    sblLibcStubFree(void *ptr);
void   *sblLibcStubMemalign(SceSize alignment, SceSize size);
void   *memcpy(void *dst, const void *src, size_t n);
void   *memset(void *dst, int c, size_t n);
char   *strncpy(char *dst, const char *src, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SCE_SBL_LIBC_STUB_H */
