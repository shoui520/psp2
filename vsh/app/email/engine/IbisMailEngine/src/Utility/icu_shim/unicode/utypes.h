#ifndef EMAIL_ICU_UTYPES_H
#define EMAIL_ICU_UTYPES_H

#include "common/unicode/utypes.h"

#ifdef __cplusplus
#undef U_SUCCESS
#undef U_FAILURE
#define U_SUCCESS(x) ((x) <= U_ZERO_ERROR)
#define U_FAILURE(x) ((x) > U_ZERO_ERROR)
#endif

#endif
