#ifndef EMAIL_ICU_UCLN_IN_H
#define EMAIL_ICU_UCLN_IN_H

#include "unicode/utypes.h"
#include "ucln.h"

typedef enum ECleanupI18NType {
	UCLN_I18N_START = -1,
	UCLN_I18N_TRANSLITERATOR,
	UCLN_I18N_REGEX,
	UCLN_I18N_ISLAMIC_CALENDAR,
	UCLN_I18N_CHINESE_CALENDAR,
	UCLN_I18N_HEBREW_CALENDAR,
	UCLN_I18N_ASTRO_CALENDAR,
	UCLN_I18N_CALENDAR,
	UCLN_I18N_ZONEMETA,
	UCLN_I18N_ZSFORMAT,
	UCLN_I18N_TIMEZONE,
	UCLN_I18N_PLURAL_RULE,
	UCLN_I18N_CURRENCY,
	UCLN_I18N_NUMFMT,
	UCLN_I18N_USEARCH,
	UCLN_I18N_COLLATOR,
	UCLN_I18N_UCOL,
	UCLN_I18N_UCOL_RES,
	UCLN_I18N_UCOL_BLD,
	UCLN_I18N_CSDET,
	UCLN_I18N_COLL_DATA,
	UCLN_I18N_COUNT
} ECleanupI18NType;

#ifdef __cplusplus
extern "C" {
#endif
extern cleanupFunc *gEmailIcuCleanupFunctions[UCLN_I18N_COUNT];
#ifdef __cplusplus
}
#endif

static inline void ucln_i18n_registerCleanup(ECleanupI18NType type, cleanupFunc *func)
{
	if (UCLN_I18N_START < type && type < UCLN_I18N_COUNT)
		gEmailIcuCleanupFunctions[type] = func;
}

#endif
