/*
 * Legal document URL builder (NPXS10025 0x81009390..0x8100a068).
 * Builds URLs for EULA version check, EULA HTML, privacy policy, and Google TOS.
 */
#include "auto_checkin.h"

#include <np/np_common.h>
#include <np/np_manager.h>
#include <std/ctype.h>
#include <std/string.h>

extern "C" int sceNpCommonGetNpEnviroment(char *env);

struct LangCodeEntry {
	int lang;
	const char *code;
};

/* 0x8107b614 */
static const LangCodeEntry s_eulaLangCodes[22] = {
	{ 0, "ja" },
	{ 1, "en" },
	{ 1, "en" },
	{ 2, "fr" },
	{ 3, "es" },
	{ 4, "de" },
	{ 5, "it" },
	{ 6, "nl" },
	{ 7, "pt" },
	{ 7, "pt" },
	{ 8, "ru" },
	{ 9, "ko" },
	{ 10, "ch" },
	{ 11, "zh" },
	{ 12, "fi" },
	{ 13, "se" },
	{ 14, "dk" },
	{ 15, "no" },
	{ 16, "pl" },
	{ 17, "pt" },
	{ 18, "en" },
	{ 19, "tr" },
};

/* 0x8107b6c4 */
static const LangCodeEntry s_googleTosLangCodes[22] = {
	{ 0, "ja" },
	{ 1, "en" },
	{ 1, "en" },
	{ 2, "fr" },
	{ 3, "es" },
	{ 4, "de" },
	{ 5, "it" },
	{ 6, "nl" },
	{ 7, "pt" },
	{ 8, "ru" },
	{ 9, "ko" },
	{ 10, "zh-TW" },
	{ 11, "zh-CN" },
	{ 12, "fi" },
	{ 13, "sv" },
	{ 14, "da" },
	{ 15, "no" },
	{ 16, "pl" },
	{ 17, "pt-BR" },
	{ 18, "en-GB" },
	{ 19, "tr" },
	{ 0, NULL },
};

/* 0x8107b774 */
static const char *const s_npEnvSubdomains[4] = {
	"rc",
	"prod-qa",
	"e1-np",
	"e2-np",
};

/* 0x81009390 */
int nearBuildLegalDocUrl(int docType, paf::string *outUrl, int *outLang)
{
	paf::string url;
	SceNpCountryCode countryCode;
	countryCode.data[0] = 0;
	countryCode.data[1] = 0;
	countryCode.data[2] = 0;
	int langCode = 0;

	int ret = sceNpManagerGetAccountRegion(&countryCode, &langCode);
	if (ret < 0)
		return ret;

	countryCode.data[0] = (char)sce_paf_tolower(countryCode.data[0]);
	countryCode.data[1] = (char)sce_paf_tolower(countryCode.data[1]);
	countryCode.data[2] = 0;
	if (countryCode.data[0] == 'b' && countryCode.data[1] == 'r' && langCode == 7)
		langCode = 17;

	if (outLang != NULL)
		*outLang = langCode;

	paf::string envPrefix;
	if (docType == 1 || docType == 2 || docType == 5) {
		char envBuf[17];
		sce_paf_memset(envBuf, 0, sizeof(envBuf));
		if (sceNpCommonGetNpEnviroment(envBuf) < 0)
			return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;

		for (int i = 0; i < 4; ++i) {
			paf::string known(s_npEnvSubdomains[i]);
			paf::string cur(envBuf);
			if (known == cur)
				envPrefix.assign(envBuf, sce_paf_strlen(envBuf));
		}
	}

	switch (docType) {
	case 1:
	case 2:
	case 3:
	case 4:
		if (docType == 1 || docType == 2) {
			url = "http://neardoc.";
			if (!envPrefix.empty()) {
				url.append(envPrefix);
				url += ".";
				url += "dl.playstation.net/";
				url += "neardoc/psp2-eula/";
				url.append(envPrefix);
				url += "/";
			} else {
				url += "dl.playstation.net/";
				url += "neardoc/psp2-eula/";
			}
			url += countryCode.data;
			if (docType == 1)
				url += "_tosua_version.txt";
			else
				url += "_tosua_";
		} else {
			url = "http://legaldoc.dl.playstation.net/ps3-eula/psn/";
			url += countryCode.data;
			if (docType == 3)
				url += "_tosua_";
			else
				url += "_privacy_";
		}
		if (docType >= 2 && docType <= 4) {
			for (SceUInt32 i = 0; i < 22; ++i) {
				if (s_eulaLangCodes[i].lang == langCode) {
					url.append(s_eulaLangCodes[i].code);
					break;
				}
			}
			url += ".html";
		}
		break;

	case 5:
		url = "http://psvita-map.dl.playstation.net/psvita-map/";
		if (!envPrefix.empty()) {
			url.append(envPrefix);
			url += "/";
		}
		url += "google_tos_";
		for (SceUInt32 i = 0; i < 22; ++i) {
			if (s_googleTosLangCodes[i].lang == langCode) {
				url.append(s_googleTosLangCodes[i].code);
				break;
			}
		}
		url += ".html";
		break;

	default:
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
	}

	if (!url.empty())
		*outUrl = url;
	return 0;
}
