/*
 * psn_country_table: PSN country/region and language lookup tables
 * (0x8102138c..0x810218b8).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include "initialsetup_plugin.h"

namespace {

struct PsnCountryEntry {
	const char *code;
	uint32_t nameId;
	int32_t langs[4];
};

struct PsnLangEntry {
	const char *code;
	uint32_t nameId;
};

struct SysLangCountryEntry {
	int32_t sysLang;
	const char *countryCode;
};

PsnCountryEntry kChinaCountryTable[1] = {
	{ "cn", 0xe810c856u, { 11, -1, -1, -1 } },
};

PsnCountryEntry kWorldCountryTable[70] = {
	{ "ar", 0x0350e055u, { 2, 1, -1, -1 } },
	{ "au", 0x35bb6578u, { 13, -1, -1, -1 } },
	{ "at", 0xeb01ec83u, { 0, -1, -1, -1 } },
	{ "bh", 0x5f4f60cau, { 13, -1, -1, -1 } },
	{ "be", 0x9755202fu, { 5, 3, -1, -1 } },
	{ "bo", 0x416e50b3u, { 2, -1, -1, -1 } },
	{ "br", 0xc0bf696bu, { 12, 1, -1, -1 } },
	{ "bg", 0x7ba133a9u, { 13, -1, -1, -1 } },
	{ "ca", 0xcb883f13u, { 1, 3, -1, -1 } },
	{ "cl", 0x01c2e309u, { 2, 1, -1, -1 } },
	{ "cn", 0xe810c856u, { 11, -1, -1, -1 } },
	{ "co", 0xc4144e6cu, { 2, 1, -1, -1 } },
	{ "cr", 0x1a6b8f92u, { 2, -1, -1, -1 } },
	{ "hr", 0xa5142a51u, { 13, -1, -1, -1 } },
	{ "cy", 0x66609cbfu, { 13, -1, -1, -1 } },
	{ "cz", 0xbb5e7430u, { 13, -1, -1, -1 } },
	{ "dk", 0x216b69d7u, { 15, 13, -1, -1 } },
	{ "ec", 0xe7c0279eu, { 2, -1, -1, -1 } },
	{ "sv", 0x08898835u, { 2, -1, -1, -1 } },
	{ "fi", 0x4224acacu, { 14, 13, -1, -1 } },
	{ "fr", 0x631cbc6fu, { 3, -1, -1, -1 } },
	{ "de", 0x5d015bb8u, { 0, -1, -1, -1 } },
	{ "gr", 0xa502c59bu, { 13, -1, -1, -1 } },
	{ "gt", 0xe6660e41u, { 2, -1, -1, -1 } },
	{ "hn", 0x7e698b3eu, { 2, -1, -1, -1 } },
	{ "hk", 0x2f720f1fu, { 10, 13, 11, -1 } },
	{ "hu", 0x8ccc81dcu, { 13, -1, -1, -1 } },
	{ "is", 0x392587d7u, { 13, -1, -1, -1 } },
	{ "in", 0xf9792dbau, { 13, -1, -1, -1 } },
	{ "id", 0xa0a16603u, { 13, -1, -1, -1 } },
	{ "ie", 0x3f8da13cu, { 13, -1, -1, -1 } },
	{ "il", 0x3fadfe26u, { 13, -1, -1, -1 } },
	{ "it", 0x98f2666cu, { 4, -1, -1, -1 } },
	{ "jp", 0xb73db4adu, { 8, -1, -1, -1 } },
	{ "kr", 0x7a6be65du, { 9, -1, -1, -1 } },
	{ "kw", 0x441fbda6u, { 13, -1, -1, -1 } },
	{ "lb", 0xb1e69283u, { 13, -1, -1, -1 } },
	{ "lu", 0x712066f6u, { 0, 3, -1, -1 } },
	{ "my", 0xf00c7a2cu, { 13, -1, -1, -1 } },
	{ "mt", 0xceda2219u, { 13, -1, -1, -1 } },
	{ "mx", 0xc5196748u, { 2, 1, -1, -1 } },
	{ "nl", 0x8d315a9au, { 5, -1, -1, -1 } },
	{ "nz", 0x8db472a1u, { 13, -1, -1, -1 } },
	{ "ni", 0xce6fefb7u, { 2, -1, -1, -1 } },
	{ "no", 0xa590262fu, { 16, 13, -1, -1 } },
	{ "om", 0xa8e6164au, { 13, -1, -1, -1 } },
	{ "pa", 0x1a95ca95u, { 2, -1, -1, -1 } },
	{ "py", 0x2d4ef694u, { 2, -1, -1, -1 } },
	{ "pe", 0xb75ab452u, { 2, 1, -1, -1 } },
	{ "pl", 0xcad46d00u, { 18, 13, -1, -1 } },
	{ "pt", 0xa05e408eu, { 6, -1, -1, -1 } },
	{ "qa", 0xbc7ae8dfu, { 13, -1, -1, -1 } },
	{ "ro", 0xcb855bc0u, { 13, -1, -1, -1 } },
	{ "ru", 0x67742be7u, { 7, -1, -1, -1 } },
	{ "sa", 0x59faf143u, { 13, -1, -1, -1 } },
	{ "sg", 0x9ccc4ef8u, { 13, -1, -1, -1 } },
	{ "sk", 0x7206635bu, { 13, -1, -1, -1 } },
	{ "si", 0x90fb2365u, { 13, -1, -1, -1 } },
	{ "za", 0x43c498e9u, { 13, -1, -1, -1 } },
	{ "es", 0x87a6562eu, { 2, -1, -1, -1 } },
	{ "se", 0xb6b3a978u, { 17, 13, -1, -1 } },
	{ "ch", 0x9330772bu, { 0, 3, 4, -1 } },
	{ "tw", 0x2350c28eu, { 10, 13, -1, -1 } },
	{ "th", 0x7ab54cdfu, { 13, -1, -1, -1 } },
	{ "tr", 0x36531ffeu, { 19, 13, -1, -1 } },
	{ "ua", 0xc4bb4828u, { 7, -1, -1, -1 } },
	{ "ae", 0x4138eabdu, { 13, -1, -1, -1 } },
	{ "gb", 0x2d573de2u, { 13, -1, -1, -1 } },
	{ "us", 0xbf90ee87u, { 1, -1, -1, -1 } },
	{ "uy", 0x85e0707eu, { 2, -1, -1, -1 } },
};

PsnLangEntry kPsnLangTable[20] = {
	{ "de", 0x7dfcfb59u },
	{ "en", 0x9685804eu },
	{ "es", 0x18355faau },
	{ "fr", 0x48285c8eu },
	{ "it", 0x3c2f44e7u },
	{ "nl", 0xc53644a6u },
	{ "pt", 0x67c4bd32u },
	{ "ru", 0x309246e6u },
	{ "ja", 0xe7495cceu },
	{ "ko", 0x0fffe029u },
	{ "ch", 0x745bd7f4u },
	{ "zh", 0x6234fcc8u },
	{ "pt", 0xe3743171u },
	{ "en", 0xc36ccb2eu },
	{ "fi", 0x6e79a394u },
	{ "da", 0xf5e0cc3du },
	{ "no", 0x476fa812u },
	{ "sv", 0xd5c378ddu },
	{ "pl", 0x21dbd393u },
	{ "tr", 0xd3c831cbu },
};

SysLangCountryEntry kLangToCountryTable[20] = {
	{ 4, "de" },
	{ 1, "us" },
	{ 3, "es" },
	{ 2, "fr" },
	{ 5, "it" },
	{ 6, "nl" },
	{ 7, "pt" },
	{ 8, "ru" },
	{ 0, "jp" },
	{ 9, "kr" },
	{ 10, "hk" },
	{ 11, "hk" },
	{ 12, "fi" },
	{ 13, "se" },
	{ 14, "dk" },
	{ 15, "no" },
	{ 16, "pl" },
	{ 17, "br" },
	{ 18, "gb" },
	{ 19, "tr" },
};

} /* namespace */

int32_t getPsnCountryCount()
{
	if (getRegionCode() == 13)
		return 1;
	return 70;
}

int32_t findPsnCountryByCode(const char *code)
{
	if (getRegionCode() == 13) {
		for (int32_t i = 0; i < getPsnCountryCount(); ++i) {
			if (sce_paf_strncmp(kChinaCountryTable[i].code, code, 4) == 0)
				return i;
		}
	} else {
		for (int32_t i = 0; i < getPsnCountryCount(); ++i) {
			if (sce_paf_strncmp(kWorldCountryTable[i].code, code, 4) == 0)
				return i;
		}
	}
	return 0;
}

int32_t getDefaultPsnCountryIndex(int32_t regionCode, int32_t sysLang)
{
	const char *code = "us";
	if (regionCode == 11) {
		for (int32_t i = 0; i < 20; ++i) {
			if (kLangToCountryTable[i].sysLang == sysLang) {
				code = kLangToCountryTable[i].countryCode;
				break;
			}
		}
	} else if (regionCode == 13) {
		code = "cn";
	} else if (sysLang == 1 || sysLang == 18) {
		switch (regionCode) {
		case 2:
			break;
		case 3:
			code = "au";
			break;
		case 4:
			code = "gb";
			break;
		case 5:
			code = "bg";
			break;
		case 7:
			code = "hk";
			break;
		case 8:
			code = "tw";
			break;
		case 9:
			code = "ru";
			break;
		case 10:
			code = "ar";
			break;
		default:
			if (sysLang == 18)
				code = "gb";
			break;
		}
	} else if (sysLang == 2) {
		code = (regionCode == 2) ? "ca" : "fr";
	} else if (sysLang == 3) {
		code = (regionCode == 10) ? "mx" : "es";
	} else if (sysLang == 10) {
		code = (regionCode == 8) ? "tw" : "hk";
	} else {
		for (int32_t i = 0; i < 20; ++i) {
			if (kLangToCountryTable[i].sysLang == sysLang) {
				code = kLangToCountryTable[i].countryCode;
				break;
			}
		}
	}
	return findPsnCountryByCode(code);
}

int32_t getDefaultPsnLangIndex(int32_t sysLang)
{
	switch (sysLang) {
	case 0:
		return 8;
	case 1:
		return 1;
	case 2:
		return 3;
	case 3:
		return 2;
	case 4:
		return 0;
	case 5:
		return 4;
	case 6:
		return 5;
	case 7:
		return 6;
	case 8:
		return 7;
	case 9:
		return 9;
	case 10:
		return 10;
	case 11:
		return 11;
	case 12:
		return 14;
	case 13:
		return 17;
	case 14:
		return 15;
	case 15:
		return 16;
	case 16:
		return 18;
	case 17:
		return 12;
	case 18:
		return 13;
	case 19:
		return 19;
	default:
		return -1;
	}
}

uint32_t getPsnCountryNameId(int32_t countryIndex)
{
	int32_t region = getRegionCode();
	if (countryIndex < 0 || countryIndex >= getPsnCountryCount())
		countryIndex = 0;
	if (region == 13)
		return kChinaCountryTable[countryIndex].nameId;
	return kWorldCountryTable[countryIndex].nameId;
}

const char *getPsnCountryCode(int32_t countryIndex)
{
	int32_t region = getRegionCode();
	if (countryIndex < 0 || countryIndex >= getPsnCountryCount())
		countryIndex = 0;
	if (region == 13)
		return kChinaCountryTable[countryIndex].code;
	return kWorldCountryTable[countryIndex].code;
}

int32_t getPsnLangCountForCountry(int32_t countryIndex)
{
	int32_t region = getRegionCode();
	if (countryIndex < 0 || countryIndex >= getPsnCountryCount())
		countryIndex = 0;
	int32_t count = 0;
	if (region == 13) {
		for (int32_t i = 0; i < 4; ++i) {
			if (kChinaCountryTable[countryIndex].langs[i] == -1)
				break;
			++count;
		}
	} else {
		for (int32_t i = 0; i < 4; ++i) {
			if (kWorldCountryTable[countryIndex].langs[i] == -1)
				break;
			++count;
		}
	}
	return count;
}

int32_t getPsnLangForCountry(int32_t countryIndex, int32_t langPos)
{
	int32_t region = getRegionCode();
	if (countryIndex < 0 || countryIndex >= getPsnCountryCount())
		countryIndex = 0;
	if (langPos < 0 || langPos >= getPsnLangCountForCountry(countryIndex))
		langPos = 0;
	if (region == 13)
		return kChinaCountryTable[countryIndex].langs[langPos];
	return kWorldCountryTable[countryIndex].langs[langPos];
}

bool hasPsnLangSelection(int32_t countryIndex, int32_t langIndex)
{
	int32_t region = getRegionCode();
	if (countryIndex < 0 || countryIndex >= getPsnCountryCount())
		return false;
	if (langIndex < 0 || langIndex >= 20)
		return false;
	if (region == 13) {
		for (int32_t i = 0; i < 4; ++i) {
			if (kChinaCountryTable[countryIndex].langs[i] == langIndex)
				return true;
		}
	} else {
		for (int32_t i = 0; i < 4; ++i) {
			if (kWorldCountryTable[countryIndex].langs[i] == langIndex)
				return true;
		}
	}
	return false;
}

uint32_t getPsnLangNameId(int32_t langId)
{
	if (langId < 0 || langId >= 20)
		langId = 0;
	return kPsnLangTable[langId].nameId;
}

const char *getPsnLangCode(int32_t langId)
{
	if (langId < 0 || langId >= 20)
		langId = 0;
	return kPsnLangTable[langId].code;
}
