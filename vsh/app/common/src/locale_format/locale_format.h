/*
 * Message placeholder formatting (%1..%9, %(10), %(11), %%) and Sony's
 * 79-entry locale number format table (shared across VSH apps and plugins).
 */
#ifndef VSH_APP_COMMON_LOCALE_FORMAT_H
#define VSH_APP_COMMON_LOCALE_FORMAT_H

#include <std/string>

/* fmt with %1..%9, %(10) and %(11) replaced by the strings that follow it */
paf::wstring vshFormatMessage(const wchar_t *fmt,
			      const wchar_t * = L"", const wchar_t * = L"", const wchar_t * = L"",
			      const wchar_t * = L"", const wchar_t * = L"", const wchar_t * = L"",
			      const wchar_t * = L"", const wchar_t * = L"", const wchar_t * = L"",
			      const wchar_t * = L"", const wchar_t * = L"");

#endif /* VSH_APP_COMMON_LOCALE_FORMAT_H */
