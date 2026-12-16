/* ICU 4.0.1 platform.h for ScePsp2Compat (PSP2 / SNC) */
#ifndef _PLATFORM_H
#define _PLATFORM_H

#define U_HAVE_INTTYPES_H 1
#define U_HAVE_INT8_T 1
#define U_HAVE_UINT8_T 1
#define U_HAVE_INT16_T 1
#define U_HAVE_UINT16_T 1
#define U_HAVE_INT32_T 1
#define U_HAVE_UINT32_T 1
#define U_HAVE_INT64_T 1
#define U_HAVE_UINT64_T 1

#include <inttypes.h>
#include <stdint.h>

#define U_INT64_IS_LONG_LONG 1
#define U_IS_BIG_ENDIAN 0
#define U_SIZEOF_WCHAR_T 2
#define U_HAVE_WCHAR_H 1
#define U_HAVE_WCSCPY 1

#define U_HAVE_NAMESPACE 1
#define U_IOSTREAM_SOURCE 0
#define ICU_USE_THREADS 0
#define U_POSIX_LOCALE 0

#ifndef U_DISABLE_RENAMING
#define U_DISABLE_RENAMING 1
#endif

#ifndef U_OVERRIDE_CXX_ALLOCATION
#define U_OVERRIDE_CXX_ALLOCATION 1
#endif

#ifndef U_HAVE_PLACEMENT_NEW
#define U_HAVE_PLACEMENT_NEW 1
#endif

#ifndef U_ENABLE_TRACING
#define U_ENABLE_TRACING 0
#endif

#ifndef U_DEFAULT_SHOW_DRAFT
#define U_DEFAULT_SHOW_DRAFT 1
#endif

#define U_HAVE_LIB_SUFFIX 0
#define U_LIB_SUFFIX_C_NAME
#define U_LIB_SUFFIX_C_NAME_STRING ""

#define U_HAVE_MMAP 0
#define U_HAVE_POPEN 0
#define U_HAVE_NL_LANGINFO_CODESET 0
#define U_HAVE_TIMEZONE 0
#define U_HAVE_TZNAME 0
#define U_HAVE_TZSET 0

#define U_EXPORT
#define U_EXPORT2
#define U_IMPORT

#ifndef U_INLINE
#ifdef __cplusplus
#define U_INLINE inline
#else
#define U_INLINE __inline
#endif
#endif

#define U_ALIGN_CODE(val)

#define U_HAVE_DIRENT_H 1
#define U_HAVE_PTHREAD_H 1

#endif /* _PLATFORM_H */
