/*
 * Locale integer formatter (NPXS10025 0x81053e8c..0x81055200).
 * Formats integer values with country/language decimal and thousands separators.
 */
#include "auto_checkin.h"

#include <std/stdio.h>
#include <std/string.h>
#include <std/ctype.h>

struct LocaleNumberFormat {
	paf::string country;
	int language;
	paf::string decimal;
	paf::string thousands;
};

static const int kLocaleFormatCount = 79;

/* 0x8107bbc4 (initialized by 0x8105428e) */
static LocaleNumberFormat s_localeFormats[kLocaleFormatCount] = {
	{ "JP", 0, ".", "," },
	{ "US", 1, ".", "," },
	{ "CA", 1, ".", "," },
	{ "CA", 2, ",", " " },
	{ "MX", 3, ".", "," },
	{ "MX", 1, ".", "," },
	{ "BR", 17, ",", "." },
	{ "BR", 1, ".", "," },
	{ "CL", 3, ",", " " },
	{ "CL", 1, ".", "," },
	{ "PE", 3, ",", " " },
	{ "PE", 1, ".", "," },
	{ "AR", 3, ",", " " },
	{ "AR", 1, ".", "," },
	{ "CO", 3, ",", " " },
	{ "CO", 1, ".", "," },
	{ "GB", 18, ".", "," },
	{ "IE", 18, ".", "," },
	{ "BE", 6, ",", " " },
	{ "BE", 2, ",", " " },
	{ "LU", 4, ",", "." },
	{ "LU", 2, ",", " " },
	{ "NL", 6, ",", "." },
	{ "FR", 2, ",", " " },
	{ "DE", 4, ",", "." },
	{ "AT", 4, ",", "." },
	{ "CH", 4, ",", " " },
	{ "CH", 2, ",", " " },
	{ "CH", 5, ",", " " },
	{ "IT", 5, ",", "." },
	{ "PT", 7, ",", "." },
	{ "DK", 14, ",", " " },
	{ "DK", 18, ".", "," },
	{ "FI", 12, ",", " " },
	{ "FI", 18, ".", "," },
	{ "NO", 15, ",", " " },
	{ "NO", 18, ".", "," },
	{ "SE", 13, ",", " " },
	{ "SE", 18, ".", "," },
	{ "AU", 18, ".", "," },
	{ "NZ", 18, ".", "," },
	{ "ES", 3, ",", "." },
	{ "RU", 8, ",", " " },
	{ "AE", 18, ".", "," },
	{ "ZA", 18, ".", "," },
	{ "PL", 16, ",", " " },
	{ "PL", 18, ".", "," },
	{ "GR", 18, ".", "," },
	{ "SA", 18, ".", "," },
	{ "CZ", 18, ".", "," },
	{ "TR", 18, ".", "," },
	{ "TR", 19, ",", "." },
	{ "IN", 18, ".", "," },
	{ "HR", 18, ".", "," },
	{ "SI", 18, ".", "," },
	{ "KW", 18, ".", "," },
	{ "IL", 18, ".", "," },
	{ "UA", 8, ",", " " },
	{ "BG", 18, ".", "," },
	{ "RO", 18, ".", "," },
	{ "HU", 18, ".", "," },
	{ "QA", 18, ".", "," },
	{ "SK", 18, ".", "," },
	{ "BH", 18, ".", "," },
	{ "LB", 18, ".", "," },
	{ "OM", 18, ".", "," },
	{ "MT", 18, ".", "," },
	{ "IS", 18, ".", "," },
	{ "CY", 18, ".", "," },
	{ "HK", 10, ".", "," },
	{ "HK", 18, ".", "," },
	{ "HK", 11, ".", "," },
	{ "TW", 10, ".", "," },
	{ "TW", 18, ".", "," },
	{ "SG", 18, ".", "," },
	{ "MY", 18, ".", "," },
	{ "ID", 18, ".", "," },
	{ "TH", 18, ".", "," },
	{ "KR", 9, ".", "," },
};

/* 0x81053e8c */
paf::string nearFormatNumberString(const paf::string &numStr, int language, const paf::string &country)
{
	paf::string decSep(".");
	paf::string thouSep(",");
	paf::string upperCountry("");

	for (SceSize i = 0; i < country.size(); ++i) {
		char ch = (char)sce_paf_toupper(country[i]);
		upperCountry.replace(i, 1, paf::string(1, ch));
	}

	for (int i = 0; i < kLocaleFormatCount; ++i) {
		if (s_localeFormats[i].country == upperCountry && s_localeFormats[i].language == language) {
			decSep = s_localeFormats[i].decimal;
			thouSep = s_localeFormats[i].thousands;
			break;
		}
	}

	paf::string out(numStr);
	SceSize minusPos = out.find("-");
	SceSize stopIdx = (minusPos == 0) ? 1 : 0;

	SceSize dotPos = out.find(".");
	SceSize intEnd;
	if (dotPos == paf::string::npos) {
		intEnd = out.size();
	} else {
		out.replace(dotPos, 1, decSep);
		intEnd = dotPos;
	}

	for (int i = (int)intEnd - 1; i >= 0; --i) {
		int fromEnd = (int)intEnd - i;
		if ((fromEnd % 3) == 0 && (SceSize)i != stopIdx)
			out.insert((SceSize)i, thouSep.c_str());
	}
	return out;
}

/* 0x81054154 */
paf::string nearFormatLocaleInt(int value, int language, const paf::string &country)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%d", value);
	paf::string numStr(buf);
	return nearFormatNumberString(numStr, language, country);
}
