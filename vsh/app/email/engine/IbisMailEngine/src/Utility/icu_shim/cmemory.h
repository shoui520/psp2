#ifndef EMAIL_ICU_CMEMORY_H
#define EMAIL_ICU_CMEMORY_H
#define CMEMORY_H

#include "unicode/utypes.h"
#include "../../IbisMailEngine/PRXMain.h"

#define uprv_memcpy(dst, src, size) email_memcpy((dst), (src), (size))
#define uprv_memmove(dst, src, size) email_memmove((dst), (src), (size))
#define uprv_memset(buffer, mark, size) email_memset((buffer), (mark), (size))
#define uprv_memcmp(buffer1, buffer2, size) email_memcmp((buffer1), (buffer2), (size))
#define uprv_malloc(s) emailMalloc(s)
#define uprv_realloc(buffer, size) emailRealloc((buffer), (size))
#define uprv_free(buffer) emailFree(buffer)
#define uprv_checkValidMemory(start, len)

#ifndef U_ALIGNMENT_OFFSET
#define U_ALIGNMENT_OFFSET(ptr) (((size_t)(ptr)) & (sizeof(double) - 1))
#endif

#ifndef U_ALIGNMENT_OFFSET_UP
#define U_ALIGNMENT_OFFSET_UP(ptr) (sizeof(double) - U_ALIGNMENT_OFFSET(ptr))
#endif

typedef union {
	long longVal;
	double doubleVal;
	void *ptrVal;
} UAlignedMemory;

#endif
