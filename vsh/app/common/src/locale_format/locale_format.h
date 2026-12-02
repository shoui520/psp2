/*
 * Message placeholder formatting (%1..%9, %(10), %(11), %%) and Sony's
 * 79-entry locale number format table (shared across VSH apps and plugins).
 */
#ifndef VSH_APP_COMMON_LOCALE_FORMAT_H
#define VSH_APP_COMMON_LOCALE_FORMAT_H

#include <std/string>

paf::wstring vshFormatMessage(const wchar_t *fmt,
			      const wchar_t *arg1 = NULL, const wchar_t *arg2 = NULL,
			      const wchar_t *arg3 = NULL, const wchar_t *arg4 = NULL,
			      const wchar_t *arg5 = NULL, const wchar_t *arg6 = NULL,
			      const wchar_t *arg7 = NULL, const wchar_t *arg8 = NULL,
			      const wchar_t *arg9 = NULL, const wchar_t *arg10 = NULL,
			      const wchar_t *arg11 = NULL);

#endif /* VSH_APP_COMMON_LOCALE_FORMAT_H */
