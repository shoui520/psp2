/*
 * Text formatting of the shell's, which the applications share.
 */
#ifndef VSH_APP_SHELL_SHELL_TEXT_UTIL_H
#define VSH_APP_SHELL_SHELL_TEXT_UTIL_H

#include <std/string>

/*
 * The format with its %1-style tokens replaced by the texts given, in order, and those of the
 * texts not given by nothing (name ours)
 */
paf::wstring shellFormatText(const wchar_t *format, const wchar_t *first = L"",
			     const wchar_t *second = L"", const wchar_t *third = L"",
			     const wchar_t *fourth = L"", const wchar_t *fifth = L"",
			     const wchar_t *sixth = L"", const wchar_t *seventh = L"",
			     const wchar_t *eighth = L"", const wchar_t *ninth = L"",
			     const wchar_t *tenth = L"", const wchar_t *eleventh = L"");

paf::string shellFormatNumber(paf::string numText, int languageCode, paf::string countryCode);

#endif /* VSH_APP_SHELL_SHELL_TEXT_UTIL_H */
