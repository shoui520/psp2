#include <common/char_encoding.h>
#include <std/string.h>
#include "quick_signup_model.h"
#include "quick_signup_internal.h"

using namespace paf;

static vector<SignupCountryEntry> s_countryList((allocator<SignupCountryEntry>()));
static const uint32_t RCO_MSG_VALUE_NONE = 0xAF471967U;
static const uint32_t s_langResIds[20] = {
	0xE7495CCEU, 0x9685804EU, 0x48285C8EU, 0x18355FAAU, 0x7DFCFB59U,
	0x3C2F44E7U, 0xC53644A6U, 0x67C4BD32U, 0x309246E6U, 0x0FFFE029U,
	0x745BD7F4U, 0x6234FCC8U, 0x6E79A394U, 0xD5C378DDU, 0xF5E0CC3DU,
	0x476FA812U, 0x21DBD393U, 0xE3743171U, 0xC36CCB2EU, 0xD3C831CBU
};

void QuickSignupCountryTableClear()
{
	s_countryList.clear();
}

SignupCountryEntry *QuickSignupCountryTableGet(int32_t index)
{
	if (index >= 0 && index < (int32_t)s_countryList.size())
		return &s_countryList[index];
	return NULL;
}

int32_t SignupCountryModel::GetCount()
{
	return (int32_t)s_countryList.size();
}

const wchar_t *SignupCountryModel::GetLabel(int32_t index)
{
	SignupCountryEntry *entry = QuickSignupCountryTableGet(index);
	if (entry == NULL)
		return QuickSignupGetString(IDParam(RCO_MSG_VALUE_NONE));

	map<int32_t, wstring> &labels = entry->labels;
	if (labels.size() == 0)
		return NULL;
	map<int32_t, wstring>::iterator it = labels.find(QuickSignupPlugin::GetPlugin()->m_locale);
	if (it == labels.end()) {
		it = labels.find(1);
		if (it == labels.end())
			it = labels.begin();
	}
	return it->second.c_str();
}

int32_t SignupLanguageModel::GetCount(void)
{
	if (m_countryEntry != NULL)
		return (int32_t)m_countryEntry->languages.size();
	return 0;
}

int32_t SignupLanguageModel::GetLanguageId(int32_t index)
{
	if (index >= 0 && index < GetCount())
		return m_countryEntry->languages[index];
	return -1;
}

const wchar_t *SignupLanguageModel::GetLabel(int32_t index)
{
	int32_t langId = GetLanguageId(index);
	if (langId == -1)
		return QuickSignupGetString(IDParam(RCO_MSG_VALUE_NONE));
	return QuickSignupGetString(IDParam(s_langResIds[langId]));
}

struct SignupCommerceCountryInfo : SceNpCommerce2CountryInfo {
	uint32_t labelCount;
};

struct SignupCommerceCountryLabel {
	uint8_t header[92];
	const char *languageCode;
	const char *name;
};

extern "C" int32_t SceNpCommerce2_AE7334BA(const SignupCommerceCountryInfo *info,
					   uint32_t index, SignupCommerceCountryLabel *label);

static const char *const s_langCodes[20] = {
	"ja", "en", "fr", "es", "de",
	"it", "nl", "pt", "ru", "ko",
	"ch", "zh", "fi", "sv", "da",
	"no", "pl", "pt", "en", "tr"
};

int32_t SigninExtFindLanguageIndex(const char *langCode)
{
	for (int32_t i = 0; i < 20; ++i) {
		if (sce_paf_strcmp(s_langCodes[i], langCode) == 0)
			return i;
	}
	return 1;
}

int32_t QuickSignupCountryTableParse(const void *buf, SceSize size)
{
	s_countryList.clear();

	SceNpCommerce2CountryList list;
	int32_t ret = SceNpCommerce2_86405E79(&list, buf, size);
	if (ret < 0)
		return ret;

	if (s_countryList.capacity() < list.count)
		s_countryList.reserve(list.count);

	for (uint32_t i = 0; i < list.count; ++i) {
		SignupCommerceCountryInfo info;
		ret = SceNpCommerce2_4BE534B6(&list, i, &info);
		if (ret < 0)
			return ret;

		SignupCountryEntry entry;
		entry.code = 0;
		if (info.countryCode != NULL) {
			entry.code = ((uint32_t)(uint8_t)info.countryCode[0] | 0x20U) |
				     (((uint32_t)(uint8_t)info.countryCode[1] | 0x20U) << 8);
		}

		entry.flag = (info.flag != 0);

		for (uint32_t j = 0; j < info.langCount; ++j) {
			const char *langStr = NULL;
			int32_t lret = SceNpCommerce2_BDECB406(&info, j, &langStr);
			if (lret < 0)
				return lret;

			int32_t langId = SigninExtFindLanguageIndex(langStr);
			langId = SigninExtAdjustLanguageForCountry(langId, entry.code);
			entry.languages.push_back(langId);
		}

		if (entry.languages.empty())
			continue;

		for (uint32_t j = 0; j < info.labelCount; ++j) {
			SignupCommerceCountryLabel label;
			ret = SceNpCommerce2_AE7334BA(&info, j, &label);
			if (ret < 0)
				return ret;

			int32_t langId = SigninExtFindLanguageIndex(label.languageCode);
			if (langId == 7 && entry.code == COUNTRY_CODE('b', 'r'))
				langId = 17;
			pair<int32_t, wstring> name(langId, NULL);
			common::Utf8ToUtf16(label.name, &name.second);
			entry.labels.insert(name);
		}
		s_countryList.push_back(entry);
	}
	return 0;
}

bool SignupCountryModel::IsCountry(const uint32_t &code) const
{
	const SignupCountryEntry *entry = QuickSignupCountryTableGet(m_selectedIndex);
	return entry != NULL && entry->code == code;
}

int32_t SignupCountryModel::FindByCode(const char *code)
{
	if (code == NULL || sce_paf_strlen(code) < 2)
		return -1;
	for (int32_t i = 0; i < GetCount(); ++i) {
		uint32_t key = COUNTRY_CODE(code[0] | 0x20, code[1] | 0x20);
		if (s_countryList[i].code == key)
			return i;
	}
	return -1;
}

void SignupLanguageModel::BindCountry(const SignupCountryModel *country)
{
	m_countryEntry = QuickSignupCountryTableGet(country->m_selectedIndex);
	SetSelectedIndex(0);
}

int32_t SignupLanguageModel::FindByCode(const char *code)
{
	if (code == NULL || m_countryEntry == NULL)
		return -1;
	for (int32_t i = 0; i < GetCount(); ++i) {
		int32_t lang = m_countryEntry->languages[i];
		if (lang >= 20)
			lang = 1;
		if (sce_paf_strcmp(s_langCodes[lang], code) == 0)
			return i;
	}
	return -1;
}

const char *SignupCountryModel::GetCountryCode(int32_t index)
{
	const SignupCountryEntry *entry = QuickSignupCountryTableGet(index);
	if (entry == NULL)
		return NULL;
	return reinterpret_cast<const char *>(&entry->code);
}

const char *SignupLanguageModel::GetLanguageCode(int32_t index)
{
	int32_t id = GetLanguageId(index);
	return id != -1 ? s_langCodes[id] : NULL;
}
