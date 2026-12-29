/*
 * signup_country.cpp: CountryTable, CountryModel, LanguageModel, and
 * SignupRegionModel (0x8102a66a..0x8102b084, 0x8102c748..0x8102c930).
 */
#include <stddef.h>
#include <stdint.h>
#include <versatileparam/idparam.h>
#include <common/char_encoding.h>
#include <std/map>
#include <std/stdlib.h>
#include <std/string>
#include <std/vector>
#include "signup_env.h"
#include "signup_models.h"
#include "signup_plugin.h"

#define RCO_MSG_VALUE_NONE	0xAF471967U

struct SignupCountryEntry {
	uint32_t code;
	paf::vector<int32_t> langIds;
	int32_t dateFormat;
	bool flag;
	paf::map<int32_t, paf::wstring> langNames;

	SignupCountryEntry() : code(0), dateFormat(1), flag(false) {}
};

struct SceNpCommerce2CountryListRaw {
	uint8_t header[92];
	uint32_t count;
};

struct SceNpCommerce2CountryInfoRaw {
	uint8_t header[92];
	const char *countryCode;
	uint32_t dateFormat;
	uint32_t langCount;
	int32_t flag;
};

struct SceNpCommerce2CountryLangRaw {
	uint8_t header[92];
	const char *langCode;
	const char *name;
};

extern "C" {
int32_t SceNpCommerce2_86405E79(SceNpCommerce2CountryListRaw *list, const void *buf, uint32_t size);
int32_t SceNpCommerce2_4BE534B6(const SceNpCommerce2CountryListRaw *list, uint32_t index,
				SceNpCommerce2CountryInfoRaw *info);
int32_t SceNpCommerce2_BDECB406(const SceNpCommerce2CountryInfoRaw *info, uint32_t index,
				const char **langCode);
int32_t SceNpCommerce2_AE7334BA(const SceNpCommerce2CountryInfoRaw *info, uint32_t index,
				SceNpCommerce2CountryLangRaw *langInfo);
}

static const char *s_langCodes[20] = {
	"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko",
	"ch", "zh", "fi", "sv", "da", "no", "pl", "pt", "en", "tr"
};

static const int32_t s_langLocales[20] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
	10, 11, 12, 13, 14, 15, 16, 7, 1, 19
};

static const uint32_t s_langNameRcoIds[20] = {
	0xE7495CCEU, 0x9685804EU, 0x48285C8EU, 0x18355FAAU,
	0x7DFCFB59U, 0x3C2F44E7U, 0xC53644A6U, 0x67C4BD32U,
	0x309246E6U, 0x0FFFE029U, 0x745BD7F4U, 0x6234FCC8U,
	0x6E79A394U, 0xD5C378DDU, 0xF5E0CC3DU, 0x476FA812U,
	0x21DBD393U, 0xE3743171U, 0xC36CCB2EU, 0xD3C831CBU
};

static paf::vector<SignupCountryEntry> s_countryTable;

static uint32_t PackCountryCodeLower(const char *code)
{
	if (code == NULL)
		return 0;
	uint32_t first = static_cast<uint8_t>(code[0] | 0x20);
	uint32_t second = static_cast<uint8_t>(code[1] | 0x20);
	return first | (second << 8);
}

static int32_t FindLanguageIndex(const char *langCode)
{
	for (int32_t i = 0; i < 20; ++i) {
		if (sce_paf_strcmp(s_langCodes[i], langCode) == 0)
			return i;
	}
	return 1;
}

static int32_t RemapLanguageForCountry(int32_t langId, uint32_t cc)
{
	if (langId == 7 && cc == 0x7262U) /* br -> pt-BR */
		return 17;
	if (langId == 1
	    && cc != 0x7375U && cc != 0x6163U && cc != 0x786DU && cc != 0x7262U
	    && cc != 0x6C63U && cc != 0x6570U && cc != 0x7261U && cc != 0x6F63U)
		return 18;
	return langId;
}

void SignupCountryTableClear()
{
	s_countryTable.clear();
}

int32_t SignupCountryTableLoad(const void *buf, uint32_t size)
{
	s_countryTable.clear();

	SceNpCommerce2CountryListRaw list;
	int32_t ret = SceNpCommerce2_86405E79(&list, buf, size);
	if (ret < 0)
		return ret;

	if (s_countryTable.capacity() < list.count)
		s_countryTable.reserve(list.count);

	for (uint32_t i = 0; i < list.count; ++i) {
		SceNpCommerce2CountryInfoRaw info;
		ret = SceNpCommerce2_4BE534B6(&list, i, &info);
		if (ret < 0)
			return ret;

		SignupCountryEntry entry;
		entry.code = PackCountryCodeLower(info.countryCode);
		if (SignupPlugin::IsDebugEnv() && entry.code != 0x6E63U)
			continue;

		if (info.dateFormat == 2)
			entry.dateFormat = 2;
		else if (info.dateFormat == 3)
			entry.dateFormat = 0;
		else
			entry.dateFormat = 1;

		entry.flag = (info.flag != 0);

		for (uint32_t j = 0; j < info.langCount; ++j) {
			const char *langStr = NULL;
			ret = SceNpCommerce2_BDECB406(&info, j, &langStr);
			if (ret < 0)
				return ret;
			int32_t langId = RemapLanguageForCountry(FindLanguageIndex(langStr), entry.code);
			entry.langIds.push_back(langId);
		}

		if (entry.langIds.empty())
			continue;

		s_countryTable.push_back(entry);
	}
	return 0;
}

static const SignupCountryEntry *GetCountryEntryByIndex(int32_t index)
{
	if (index < 0 || index >= static_cast<int32_t>(s_countryTable.size()))
		return NULL;
	return &s_countryTable[index];
}

static void AddFallbackCountry(const char *countryCode, const char *langCode)
{
	SignupCountryEntry entry;
	entry.code = PackCountryCodeLower(countryCode);
	int32_t langId = RemapLanguageForCountry(FindLanguageIndex(langCode), entry.code);
	entry.langIds.push_back(langId);
	entry.dateFormat = 1;
	entry.flag = false;
	s_countryTable.push_back(entry);
}

/* ---- CountryModel ---- */

SignupCountryModel::SignupCountryModel()
{
	m_selectedIndex = -1;
}

int32_t SignupCountryModel::GetCount()
{
	return static_cast<int32_t>(s_countryTable.size());
}

const wchar_t *SignupCountryModel::GetLabel(int32_t index)
{
	const SignupCountryEntry *entry = GetCountryEntryByIndex(index);
	if (entry == NULL)
		return SignupGetString(paf::IDParam("", RCO_MSG_VALUE_NONE));
	paf::map<int32_t, paf::wstring> &labels =
		const_cast<paf::map<int32_t, paf::wstring> &>(entry->langNames);
	if (labels.size() == 0)
		return NULL;

	int32_t locale = (SignupPlugin::s_instance != NULL)
		? SignupPlugin::s_instance->m_plugin->m_locale
		: 1;
	paf::map<int32_t, paf::wstring>::iterator it = labels.find(locale);
	if (it == labels.end()) {
		it = labels.find(1);
		if (it == labels.end())
			it = labels.begin();
	}
	return it->second.c_str();
}

bool SignupCountryModel::EqualsCodeRaw(const uint32_t *code4) const
{
	const SignupCountryEntry *entry = GetCountryEntryByIndex(m_selectedIndex);
	if (entry == NULL)
		return false;
	return entry->code == *code4;
}

bool SignupCountryModel::EqualsCode(const char *code) const
{
	if (code == NULL || sce_paf_strlen(code) < 2)
		return false;
	uint32_t packed = PackCountryCodeLower(code);
	return EqualsCodeRaw(&packed);
}

const SignupCountryEntry *SignupCountryModel::GetEntry(int32_t index) const
{
	return GetCountryEntryByIndex(index);
}

int32_t SignupCountryModel::FindByCode(const char *code)
{
	if (code == NULL || sce_paf_strlen(code) < 2)
		return -1;
	uint32_t packed = PackCountryCodeLower(code);
	int32_t count = GetCount();
	for (int32_t i = 0; i < count; ++i) {
		if (s_countryTable[i].code == packed)
			return i;
	}
	return -1;
}

/* ---- LanguageModel ---- */

SignupLanguageModel::SignupLanguageModel() : m_country(NULL)
{
	m_selectedIndex = -1;
}

void SignupLanguageModel::BindCountry(const SignupCountryModel *country)
{
	m_country = GetCountryEntryByIndex(country->m_selectedIndex);
	SetSelectedIndex(0);
}

int32_t SignupLanguageModel::GetCount()
{
	if (m_country == NULL)
		return 0;
	return static_cast<int32_t>(m_country->langIds.size());
}

int32_t SignupLanguageModel::GetLanguageId(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return -1;
	return m_country->langIds[index];
}

const wchar_t *SignupLanguageModel::GetLabel(int32_t index)
{
	int32_t langId = GetLanguageId(index);
	if (langId == -1)
		return SignupGetString(paf::IDParam("", RCO_MSG_VALUE_NONE));
	return SignupGetString(paf::IDParam("", s_langNameRcoIds[langId]));
}

const char *SignupLanguageModel::GetCode(int32_t index)
{
	int32_t langId = GetLanguageId(index);
	if (langId == -1)
		return NULL;
	return s_langCodes[langId];
}

int32_t SignupLanguageModel::GetLocale(int32_t index)
{
	int32_t langId = GetLanguageId(index);
	if (langId == -1)
		return -1;
	return s_langLocales[langId];
}

int32_t SignupLanguageModel::FindByCode(const char *code)
{
	if (code == NULL)
		return -1;
	int32_t langId = FindLanguageIndex(code);
	int32_t count = GetCount();
	for (int32_t i = 0; i < count; ++i) {
		if (m_country->langIds[i] == langId)
			return i;
	}
	return -1;
}

/* ---- SignupRegionModel ---- */

SignupRegionModel::SignupRegionModel()
	: m_country(),
	  m_language(),
	  m_birthDate(),
	  m_regionType(0),
	  m_genderPolicy(0),
	  m_ageThreshold1(0),
	  m_ageThreshold2(0),
	  m_hasBillingInfo(false),
	  m_stepTotal(0),
	  m_stepCurrent(0),
	  m_text(),
	  m_surface(),
	  m_subtitle()
{
}

SignupRegionModel::~SignupRegionModel()
{
}

void SignupRegionModel::SetCountryIndex(int32_t index)
{
	m_country.SetSelectedIndex(index);
	m_language.BindCountry(&m_country);
}

void SignupRegionModel::SetCountryByCode(const char *code)
{
	m_country.m_selectedIndex = m_country.FindByCode(code);
	m_language.BindCountry(&m_country);
}

void SignupRegionModel::SetLanguageIndex(int32_t index)
{
	m_language.SetSelectedIndex(index);
}

void SignupRegionModel::SetLanguageByCode(const char *code)
{
	m_language.m_selectedIndex = m_language.FindByCode(code);
}

void SignupRegionModel::ApplyLanguageLocale()
{
	int32_t langId = m_language.GetLanguageId(m_language.m_selectedIndex);
	SignupSetLocale(langId);
}

void SignupRegionModel::SetSubtitleUtf8(const char *utf8)
{
	if (utf8 != NULL)
		paf::common::Utf8ToUtf16(utf8, &m_subtitle);
	else
		m_subtitle.assign(NULL, 0);
}

struct SceNpCommerce2AccountInfoRaw {
	uint8_t header[108];
	const char *countryCode;
	const char *languageCode;
};

struct SceNpCommerce2FlagsInfoRaw {
	uint8_t header[108];
	uint32_t genderPolicy;
	uint32_t flags;
	int32_t ageThreshold1;
	int32_t ageThreshold2;
	uint32_t commerceMeta[3];
	uint32_t regionType;
};

int32_t SignupRegionModel::LoadFromCommerce(const void *rawInfo)
{
	const SceNpCommerce2AccountInfoRaw *info =
		static_cast<const SceNpCommerce2AccountInfoRaw *>(rawInfo);
	SignupCountryModel probe;
	probe.m_selectedIndex = probe.FindByCode(info->countryCode);
	if (probe.m_selectedIndex < 0) {
		if (SignupPlugin::IsDebugEnv())
			return SIGNUP_ERR_INTERNAL_UNKNOWN_COUNTRY;
		AddFallbackCountry(info->countryCode, info->languageCode);
	}
	m_country.m_selectedIndex = m_country.FindByCode(info->countryCode);
	m_language.BindCountry(&m_country);
	m_language.m_selectedIndex = m_language.FindByCode(info->languageCode);
	return 0;
}

int32_t SignupRegionModel::LoadFlagsFromCommerce(const void *rawInfo)
{
	const SceNpCommerce2FlagsInfoRaw *info =
		static_cast<const SceNpCommerce2FlagsInfoRaw *>(rawInfo);
	switch (info->regionType) {
	case 5:
		m_regionType = 4;
		break;
	case 4:
		m_regionType = 3;
		break;
	case 3:
		m_regionType = 2;
		break;
	default:
		m_regionType = (info->regionType != 1) ? 1 : 0;
		break;
	}

	if (info->genderPolicy == 1)
		m_genderPolicy = 1;
	else if (info->genderPolicy == 2)
		m_genderPolicy = 2;
	else if (info->genderPolicy == 3)
		m_genderPolicy = 3;
	else
		m_genderPolicy = 0;

	m_ageThreshold1 = info->ageThreshold1;
	m_ageThreshold2 = info->ageThreshold2;
	m_hasBillingInfo = (info->flags & 4U) != 0;
	return 0;
}

void SignupRegionModel::SetStepRange(int32_t total)
{
	if (total > 0) {
		m_stepTotal = total;
		m_stepCurrent = 1;
	} else {
		m_stepTotal = 0;
		m_stepCurrent = 0;
	}
}

void SignupRegionModel::AdvanceStep()
{
	m_stepCurrent++;
	if (m_stepCurrent > m_stepTotal)
		m_stepCurrent = m_stepTotal;
}

SignupRegionModel *g_signupRegion = NULL;
SignupRegionModel *g_signupRegionBackup = NULL;

void SignupRegionModel::Backup()
{
	if (g_signupRegion != NULL && g_signupRegionBackup != NULL) {
		delete g_signupRegionBackup;
		g_signupRegionBackup = NULL;
	}
	if (g_signupRegion != NULL && g_signupRegionBackup == NULL) {
		SignupRegionModel *copy = new SignupRegionModel(*g_signupRegion);
		g_signupRegionBackup = copy;
	}
}
