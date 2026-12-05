/*
 * SceNearDialogPlugin's common functions: the check of the caller's SDK version, the %1..%11
 * formatter, and a number in a country's format. Sony linked an older copy of the message
 * dialog's file (libcdlg_msg) into the plugin; no Sony record names the file or its functions
 * (the names are ours).
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <modulemgr/modulemgr_syscall.h>
#include <std/ctype.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include "near_dialog_plugin.h"

using namespace paf;

/* the SDK versions from which the caller sees the newer dialogs: 1.500, 1.800 and 2.000 */
#define NEAR_DIALOG_SDK_VERSION_LEVEL1	0x01500000
#define NEAR_DIALOG_SDK_VERSION_LEVEL2	0x01800000
#define NEAR_DIALOG_SDK_VERSION_LEVEL3	0x02000000

/* a country's number format: the system language it is for, its decimal point and the separator
   of its thousands */
struct NearDialogNumberFormat {
	string country;
	SceInt32 language;
	string decimalPoint;
	string groupSeparator;
};

static SceUInt32 s_sdkVersion;
static SceUInt32 s_allowedSdkVersion;
static int s_sdkLevel;

static NearDialogNumberFormat s_numberFormats[] = {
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

/* what Format puts for %A..%Z and %a..%z: nothing while it is not set */
const wchar_t *(*g_nearDialogFormatLetter)(wchar_t letter);

/* checks the caller's SDK version against the system's, and keeps its level */
int NearDialogCheckSdkVersion(SceUInt32 sdkVersion)
{
	SceUInt32 allowed;
	int level;

	if (s_sdkVersion == 0) {
		s_sdkVersion = SceLibKernel_9F793F84();
		if (s_sdkVersion == 0)
			return NEAR_DIALOG_PLUGIN_ERROR_NO_SDK_VERSION;
	}
	allowed = s_allowedSdkVersion;
	if (allowed == 0) {
		allowed = sceKernelGetAllowedSdkVersionOnSystem();
		s_allowedSdkVersion = allowed;
		if (allowed == 0)
			return NEAR_DIALOG_PLUGIN_ERROR_NO_ALLOWED_SDK_VERSION;
	}
	if (allowed < sdkVersion)
		return NEAR_DIALOG_PLUGIN_ERROR_SDK_VERSION_TOO_NEW;

	level = 0;
	if (sdkVersion >= NEAR_DIALOG_SDK_VERSION_LEVEL1) {
		level = 1;
		if (sdkVersion >= NEAR_DIALOG_SDK_VERSION_LEVEL2) {
			level = 3;
			if (sdkVersion < NEAR_DIALOG_SDK_VERSION_LEVEL3)
				level = 2;
		}
	}
	s_sdkLevel = level;
	return SCE_OK;
}

/*
 * The format with %1..%9, %(10) and %(11) replaced by the arguments, %% by %, and a letter by
 * what g_nearDialogFormatLetter gives for it; a % at the end stops it.
 */
wstring NearDialogFormat(const wchar_t *format, const wchar_t *valA, const wchar_t *valB,
			const wchar_t *valC, const wchar_t *valD, const wchar_t *valE,
			const wchar_t *valF, const wchar_t *valG, const wchar_t *valH,
			const wchar_t *valI, const wchar_t *valJ, const wchar_t *valK)
{
	const wchar_t *args[11] = { valA, valB, valC, valD, valE, valF, valG, valH, valI, valJ,
				    valK };
	wstring out;
	const wchar_t *p = format;
	const wchar_t *percent;
	const wchar_t *arg;
	int count = 0;

	for (count = 0;; count++) {
		wchar_t c;

		percent = sce_paf_wcschr(p, L'%');
		if (percent == NULL) {
			if (count == 0)
				out.assign(format);
			else
				out.append(p, sce_paf_wcslen(p));
			break;
		}
		out.append(p, percent - p);
		c = percent[1];
		if (c == L'%') {
			out.append(1, L'%');
		} else if (c >= L'1' && c <= L'9') {
			arg = args[c - L'1'];
			out.append(arg, sce_paf_wcslen(arg));
		} else if ((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z')) {
			if (g_nearDialogFormatLetter != NULL) {
				arg = g_nearDialogFormatLetter(c);
				out.append(arg, sce_paf_wcslen(arg));
			}
		} else if (c == L'(') {
			if (percent[2] == L'1' && percent[3] >= L'0' && percent[3] <= L'1' &&
			    percent[4] == L')') {
				arg = args[percent[3] - L'0' + 9];
				out.append(arg, sce_paf_wcslen(arg));
				p = percent + 5;
				continue;
			}
		} else if (c == L'\0') {
			break;
		}
		p = percent + 2;
	}
	return out;
}

/*
 * A number's digits in the country's format for the system language: its decimal point, and the
 * separator before each group of three digits of its whole part (not before the first digit or
 * the sign). A country without its own format takes "." and ",".
 */
string NearDialogFormatNumberString(string number, SceInt32 language, string country)
{
	string decimalPoint(".");
	string groupSeparator(",");
	string upper("");
	SceUInt32 i;

	for (i = 0; i < country.length(); i++) {
		string ch(1, (char)sce_paf_toupper(country.at(i)));

		upper.insert(i, ch.c_str(), ch.length());
	}
	for (i = 0; i < sizeof(s_numberFormats) / sizeof(s_numberFormats[0]); i++) {
		if (s_numberFormats[i].country == upper && s_numberFormats[i].language == language) {
			decimalPoint = s_numberFormats[i].decimalPoint;
			groupSeparator = s_numberFormats[i].groupSeparator;
			break;
		}
	}

	string out(number);
	bool negative = out.find("-") == 0;
	SceSize point = out.find(".");
	SceSize end;

	if (point == string::npos) {
		end = out.length();
		point = end;
	} else {
		end = point;
		out.replace(point, decimalPoint.c_str(), decimalPoint.length());
	}
	if (point != 0) {
		int pos = point - 1;
		SceSize digits = end - pos;

		do {
			if (digits % 3 == 0 && pos != negative)
				out.insert(pos, groupSeparator.c_str(), groupSeparator.length());
			pos--;
			digits++;
		} while (pos != -1);
	}
	return out;
}

/* a whole number in the country's format for the system language */
string NearDialogFormatNumber(SceInt32 value, SceInt32 language, string country)
{
	char buf[64];

	sce_paf_snprintf(buf, sizeof(buf), "%d", value);
	string number(buf);

	return NearDialogFormatNumberString(number, language, country);
}
