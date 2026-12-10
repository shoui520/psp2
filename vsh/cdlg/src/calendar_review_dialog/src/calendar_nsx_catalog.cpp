/*
 * Sony CalendarCore NSX recommended calendar catalog entry and country/age
 * eligibility checks (0x810b42e4..0x810b5450).
 */
#include <std/stdlib.h>
#include <std/string.h>
#include <rtc/rtc.h>

#include "calendar_nsx_types.h"
#include "cal_core_const.h"

struct NsxLangMapping {
	int32_t id;
	char code[4];
};

static const NsxLangMapping kNsxLangTable[20] = {
	{  0, "ja" }, {  1, "en" }, {  2, "fr" }, {  3, "es" }, {  4, "de" },
	{  5, "it" }, {  6, "nl" }, {  7, "pt" }, {  8, "ru" }, {  9, "ko" },
	{ 10, "ch" }, { 11, "zh" }, { 12, "fi" }, { 13, "sv" }, { 14, "da" },
	{ 15, "no" }, { 16, "pl" }, { 17, "pt" }, { 18, "en" }, { 19, "tr" },
};

NsxCountryRule::NsxCountryRule()
	: m_country(kCalEmptyStr)
	, m_upperAgeLimit(-1)
	, m_lowerAgeLimit(-1)
{
}

NsxCountryRule::~NsxCountryRule()
{
	Clear();
}

void NsxCountryRule::Clear()
{
	m_country.clear();
	m_upperAgeLimit = -1;
	m_lowerAgeLimit = -1;
}

NsxCatalogEntry::NsxCatalogEntry()
	: m_id(0)
	, m_colorIndex(2)
	, m_minSupportedVer("")
	, m_bgColor("")
	, m_fromDate("")
	, m_untilDate("")
	, m_lastModified("")
	, m_name("")
	, m_owner("")
	, m_desc("")
	, m_url("")
	, m_icsTarget("")
	, m_iconTarget("")
{
}

NsxCatalogEntry::~NsxCatalogEntry()
{
}

void NsxCatalogEntry::Clear()
{
	m_id = 0;
	m_colorIndex = 2;
	m_minSupportedVer.clear();
	m_bgColor.clear();
	m_fromDate.clear();
	m_untilDate.clear();
	m_name.clear();
	m_owner.clear();
	m_desc.clear();
	m_url.clear();
	m_icsTarget.clear();
	m_iconTarget.clear();
	m_langs.clear();
	m_countries.clear();
}

bool NsxCatalogEntry::MatchesLanguage(const paf::string &lang)
{
	bool matched = false;
	if (!m_langs.empty()) {
		for (paf::vector<paf::string>::iterator it = m_langs.begin();
		     it != m_langs.end(); ++it) {
			for (unsigned int i = 0; i < 20; ++i) {
				if (sce_paf_strcmp(it->c_str(), "all") == 0) {
					matched = true;
					break;
				}
				if (sce_paf_atoi(it->c_str()) == kNsxLangTable[i].id) {
					paf::string code(kNsxLangTable[i].code);
					if (sce_paf_strcmp(lang.c_str(), code.c_str()) == 0) {
						matched = true;
						break;
					}
				}
			}
		}
	}
	return matched;
}

bool NsxCatalogEntry::CheckAgeLimit(const NsxCountryRule &rule, uint16_t birthYear,
				    uint16_t birthMonth, uint16_t birthDay)
{
	bool ok = true;
	paf::rtc::DateTime birthDt;
	CalDateTimeInitZero(birthDt);
	birthDt.year = birthYear;
	birthDt.month = birthMonth;
	birthDt.day = birthDay;

	paf::rtc::Tick nowTick;
	paf::rtc::DateTime nowDt;
	paf::rtc::GetCurrentLocalTick(&nowTick);
	paf::rtc::ConvertTickToDateTime(&nowTick, &nowDt, NULL);

	int64_t upperLimit = rule.m_upperAgeLimit;
	int64_t lowerLimit = rule.m_lowerAgeLimit;

	uint16_t age = 0;
	bool nowAfterBirth = false;
	if (nowDt.year > birthDt.year ||
	    (nowDt.year == birthDt.year &&
	     (nowDt.month > birthDt.month ||
	      (nowDt.month == birthDt.month && nowDt.day > birthDt.day)))) {
		age = (uint16_t)(nowDt.year - birthDt.year);
		nowAfterBirth = true;
		if (nowDt.month < birthDt.month ||
		    (nowDt.month == birthDt.month && nowDt.day < birthDt.day))
			--age;
	} else {
		age = (uint16_t)(birthDt.year - nowDt.year);
		nowAfterBirth = false;
		if (birthDt.month < nowDt.month ||
		    (birthDt.month == nowDt.month && birthDt.day < nowDt.day))
			--age;
	}

	if (!nowAfterBirth)
		age = 0;

	if (lowerLimit == -1 || lowerLimit > (int64_t)age)
		ok = false;
	if (upperLimit != -1 && (int64_t)age > upperLimit)
		ok = false;
	return ok;
}

bool NsxCatalogEntry::FindCountryRule(const paf::string &country, NsxCountryRule &outRule)
{
	bool foundExact = false;
	bool foundAll = false;
	bool result = true;

	for (paf::vector<NsxCountryRule>::iterator it = m_countries.begin();
	     it != m_countries.end(); ++it) {
		if (sce_paf_strcmp(it->m_country.c_str(), kCalEmptyStr.c_str()) == 0) {
			result = false;
			break;
		}
		if (sce_paf_strcmp(it->m_country.c_str(), "all") == 0) {
			foundAll = true;
			outRule.m_country = "all";
			outRule.m_upperAgeLimit = it->m_upperAgeLimit;
			outRule.m_lowerAgeLimit = it->m_lowerAgeLimit;
		} else if (sce_paf_strcmp(country.c_str(), it->m_country.c_str()) == 0) {
			outRule.m_country = it->m_country;
			outRule.m_upperAgeLimit = it->m_upperAgeLimit;
			outRule.m_lowerAgeLimit = it->m_lowerAgeLimit;
			foundExact = true;
			break;
		}
	}

	if (!foundExact && !foundAll)
		return false;
	return result;
}

int NsxCatalogEntry::IsEligible(bool *outEligible)
{
	paf::string country = CalendarSystemInfo::Instance()->m_npCountry;
	uint16_t birthYear = (uint16_t)CalendarSystemInfo::Instance()->m_birthYear;
	uint16_t birthMonth = (uint16_t)CalendarSystemInfo::Instance()->m_birthMonth;
	uint16_t birthDay = (uint16_t)CalendarSystemInfo::Instance()->m_birthDay;

	bool ageOk = false;
	NsxCountryRule rule;
	if (FindCountryRule(country, rule))
		ageOk = CheckAgeLimit(rule, birthYear, birthMonth, birthDay);

	if (!ageOk) {
		*outEligible = false;
		return 0;
	}

	paf::string lang = CalendarSystemInfo::Instance()->m_npLang;
	if (!MatchesLanguage(lang)) {
		*outEligible = false;
		return 0;
	}

	SceRtcTick netTick;
	if (!GetCurrentNetworkTick(&netTick)) {
		*outEligible = false;
		return (int)0x8010861D;
	}

	paf::rtc::Tick fromTick = 0;
	paf::rtc::Tick untilTick = 0;
	paf::rtc::SQLiteDateTimeFormatType fmt = paf::rtc::DATE_HOUR_MINUTE_SECOND_MILLISECOND;
	if (paf::rtc::ParseSQLiteDateTime(&fromTick, &fmt, m_fromDate.c_str()) == 0 &&
	    paf::rtc::ParseSQLiteDateTime(&untilTick, &fmt, m_untilDate.c_str()) == 0) {
		if (netTick.tick >= fromTick && untilTick >= netTick.tick) {
			*outEligible = true;
			return 0;
		}
	}

	*outEligible = false;
	return 0;
}

bool NsxCatalogEntry::GetCurrentNetworkTick(SceRtcTick *outTick)
{
	return CalGetAdNetworkTick(outTick);
}
