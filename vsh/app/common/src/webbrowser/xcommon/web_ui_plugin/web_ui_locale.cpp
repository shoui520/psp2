/*
 * SceWebUIPlugin: message positional formatting (format substitutions)
 * and Sony's 79-entry locale number format table.
 */
#include "web_ui_plugin_internal.h"

using namespace paf;

static const wchar_t *(*s_webCustomFormatHandler)(wchar_t ch) = NULL;

wstring WebFormatMessage(const wchar_t *fmt,
			 const wchar_t *subA, const wchar_t *subB, const wchar_t *subC,
			 const wchar_t *subD, const wchar_t *subE, const wchar_t *subF,
			 const wchar_t *subG, const wchar_t *subH, const wchar_t *subI,
			 const wchar_t *subJ, const wchar_t *subK)
{
	const wchar_t *args[11] = {
		subA, subB, subC, subD, subE, subF, subG, subH, subI, subJ, subK
	};
	wstring out;
	const wchar_t *p = fmt;
	int32_t replaced = 0;

	for (;;) {
		const wchar_t *pct = sce_paf_wcschr(p, L'%');
		if (pct == NULL)
			break;

		out.append(p, (size_t)(pct - p));
		wchar_t ch = pct[1];
		if (ch == L'%') {
			out.append(1, L'%');
			p = pct + 2;
		} else if (ch >= L'1' && ch <= L'9') {
			const wchar_t *val = args[ch - L'1'];
			out.append(val, sce_paf_wcslen(val));
			p = pct + 2;
		} else if ((ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z')) {
			if (s_webCustomFormatHandler != NULL) {
				const wchar_t *val = s_webCustomFormatHandler(ch);
				out.append(val, sce_paf_wcslen(val));
			}
			p = pct + 2;
		} else if (ch == L'(' && pct[2] == L'1' &&
			   (pct[3] == L'0' || pct[3] == L'1') && pct[4] == L')') {
			const wchar_t *val = args[9 + (pct[3] - L'0')];
			out.append(val, sce_paf_wcslen(val));
			p = pct + 5;
		} else if (ch == L'\0') {
			return out;
		} else {
			p = pct + 2;
		}
		++replaced;
	}

	if (replaced != 0)
		out.append(p, sce_paf_wcslen(p));
	else if (fmt != NULL)
		out.assign(fmt, sce_paf_wcslen(fmt));

	return out;
}

struct WebLocaleNumberFormat {
	string country;
	int32_t languageId;
	string decimalSep;
	string thousandSep;
};

static const WebLocaleNumberFormat s_webLocaleNumberFormats[79] = {
	{ "JP",  0, ".", "," }, { "US",  1, ".", "," }, { "CA",  1, ".", "," },
	{ "CA",  2, ",", " " }, { "MX",  3, ".", "," }, { "MX",  1, ".", "," },
	{ "BR", 17, ",", "." }, { "BR",  1, ".", "," }, { "CL",  3, ",", " " },
	{ "CL",  1, ".", "," }, { "PE",  3, ",", " " }, { "PE",  1, ".", "," },
	{ "AR",  3, ",", " " }, { "AR",  1, ".", "," }, { "CO",  3, ",", " " },
	{ "CO",  1, ".", "," }, { "GB", 18, ".", "," }, { "IE", 18, ".", "," },
	{ "BE",  6, ",", " " }, { "BE",  2, ",", " " }, { "LU",  4, ",", "." },
	{ "LU",  2, ",", " " }, { "NL",  6, ",", "." }, { "FR",  2, ",", " " },
	{ "DE",  4, ",", "." }, { "AT",  4, ",", "." }, { "CH",  4, ",", " " },
	{ "CH",  2, ",", " " }, { "CH",  5, ",", " " }, { "IT",  5, ",", "." },
	{ "PT",  7, ",", "." }, { "DK", 14, ",", " " }, { "DK", 18, ".", "," },
	{ "FI", 12, ",", " " }, { "FI", 18, ".", "," }, { "NO", 15, ",", " " },
	{ "NO", 18, ".", "," }, { "SE", 13, ",", " " }, { "SE", 18, ".", "," },
	{ "AU", 18, ".", "," }, { "NZ", 18, ".", "," }, { "ES",  3, ",", "." },
	{ "RU",  8, ",", " " }, { "AE", 18, ".", "," }, { "ZA", 18, ".", "," },
	{ "PL", 16, ",", " " }, { "PL", 18, ".", "," }, { "GR", 18, ".", "," },
	{ "SA", 18, ".", "," }, { "CZ", 18, ".", "," }, { "TR", 18, ".", "," },
	{ "TR", 19, ",", "." }, { "IN", 18, ".", "," }, { "HR", 18, ".", "," },
	{ "SI", 18, ".", "," }, { "KW", 18, ".", "," }, { "IL", 18, ".", "," },
	{ "UA",  8, ",", " " }, { "BG", 18, ".", "," }, { "RO", 18, ".", "," },
	{ "HU", 18, ".", "," }, { "QA", 18, ".", "," }, { "SK", 18, ".", "," },
	{ "BH", 18, ".", "," }, { "LB", 18, ".", "," }, { "OM", 18, ".", "," },
	{ "MT", 18, ".", "," }, { "IS", 18, ".", "," }, { "CY", 18, ".", "," },
	{ "HK", 10, ".", "," }, { "HK", 18, ".", "," }, { "HK", 11, ".", "," },
	{ "TW", 10, ".", "," }, { "TW", 18, ".", "," }, { "SG", 18, ".", "," },
	{ "MY", 18, ".", "," }, { "ID", 18, ".", "," }, { "TH", 18, ".", "," },
	{ "KR",  9, ".", "," }
};
