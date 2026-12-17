#ifndef EMAIL_ICU_UMUTEX_H
#define EMAIL_ICU_UMUTEX_H

#include "unicode/utypes.h"

typedef void *UMTX;

#define umtx_lock(mutex)
#define umtx_unlock(mutex)
#define UMTX_CHECK(mutex, expression, result) ((result) = (expression))

#endif
