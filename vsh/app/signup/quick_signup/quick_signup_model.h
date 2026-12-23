#pragma once

#include "signin_ext_internal.h"
#include <std/map>

struct SignupCountryEntry {
	uint32_t code;
	paf::vector<int32_t> languages;
	bool flag;
	paf::map<int32_t, paf::wstring> labels;
};

SignupCountryEntry *QuickSignupCountryTableGet(int32_t index);
void QuickSignupCountryTableClear();
int32_t QuickSignupCountryTableParse(const void *buf, SceSize size);

class SignupCountryModel : public SelectListModel {
public:
	virtual ~SignupCountryModel() {}
	bool IsCountry(const uint32_t &code) const;
	const char *GetCountryCode(int32_t index);
	int32_t FindByCode(const char *code);
	virtual int32_t GetCount();
	virtual const wchar_t *GetLabel(int32_t index);
};

class SignupLanguageModel : public SelectListModel {
public:
	SignupLanguageModel() : m_countryEntry(QuickSignupCountryTableGet(-1)) { m_selectedIndex = -1; }
	virtual ~SignupLanguageModel() {}
	void BindCountry(const SignupCountryModel *country);
	int32_t FindByCode(const char *code);
	virtual int32_t GetCount();
	virtual const wchar_t *GetLabel(int32_t index);
	int32_t GetLanguageId(int32_t index);
	const char *GetLanguageCode(int32_t index);

	const SignupCountryEntry *m_countryEntry;
};

class SignupOption {
public:
	SignupOption() : m_value(false) {}
	virtual ~SignupOption() {}
	bool m_value;
};

class SignupYearField : public SpinFieldModel {
public:
	SignupYearField(int32_t minYear, int32_t maxYear, int32_t value);
	virtual ~SignupYearField() {}
	virtual void SetRange(int32_t minYear, int32_t maxYear);
	virtual const wchar_t *FormatValue(int32_t value);
};

class SignupBirthDate {
public:
	SignupBirthDate() : m_dateFormat(0), m_year(0, 0, -1), m_month(0), m_day(0) {}
	virtual ~SignupBirthDate() {}

	/* the fields are reached through their base's virtuals (accessors ours) */
	SpinFieldModel &Year() { return m_year; }
	SpinFieldModel &Month() { return m_month; }
	SpinFieldModel &Day() { return m_day; }

	void Validate();
	bool IsComplete() const;
	paf::wstring FormatDisplayString();
	void SetYear(int32_t year);
	void SetMonth(int32_t month);
	void SetDay(int32_t day);
	void SetField(int32_t field, int32_t value);
	void CopyFrom(const SignupBirthDate &src);
	void SetRange(int32_t field, int32_t min, int32_t max);

	int32_t m_dateFormat;
	SignupYearField m_year;
	MonthField m_month;
	DayField m_day;
};

class QuickSignupAccount {
public:
	QuickSignupAccount();
	virtual ~QuickSignupAccount() {}
	void UpdateYearRange();
	void SetCountry(const char *code);
	void SetLanguage(const char *code);
	void SetCountry(int32_t index);
	void SetLanguage(int32_t index);
	void SetOption(int32_t index, bool value);
	SignupOption *GetOption(int32_t index);
	bool IsSubAccount();
	bool IsChatEnabled();
	bool HasContentRestriction();
	bool IsContentRestricted();
	int32_t GetBirthYear();
	void ApplyLanguage();
	int32_t SetAccountInfo(const SceNpCommerce2AccountInfo *info, const char *password);
	bool IsComplete();

	SignupCountryModel m_country;
	SignupLanguageModel m_language;
	SignupOption m_options[3];
	SignupBirthDate m_birthDate;
	TextInputField m_loginId;
	TextInputField m_password;
	TextInputField m_onlineId;
	uint64_t m_accountId;
};

extern QuickSignupAccount *g_signupAccount;
int32_t QuickSignupCurrentYear();
