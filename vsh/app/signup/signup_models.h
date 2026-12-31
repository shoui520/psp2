#pragma once

#include <stddef.h>
#include <stdint.h>
#include <versatileparam/idparam.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <std/string>
#include <thread/thread.h>
#include "signup_internal.h"

#define SIGNUP_ERR_INTERNAL_PREFS_LOADED	static_cast<int32_t>(0x8100000BU)
#define SIGNUP_ERR_INTERNAL_UNKNOWN_COUNTRY	static_cast<int32_t>(0x8100000CU)
#define SIGNUP_ERR_INTERNAL_FIELD_INVALID	static_cast<int32_t>(0x81000008U)
#define SIGNUP_ERR_NP_BIRTHDATE_INVALID		static_cast<int32_t>(0x80551046U)
#define SIGNUP_ERR_NP_ONLINE_ID_INVALID		static_cast<int32_t>(0x80551048U)
#define SIGNUP_ERR_NP_ONLINE_ID_NGWORD		static_cast<int32_t>(0x80551049U)
#define SIGNUP_ERR_NP_NAME_INVALID		static_cast<int32_t>(0x80550F93U)

/* Matches Sony's SignupEnv helper in signup_text.cpp */
const wchar_t *SignupGetString(const paf::IDParam &id);

/* Text input field (20B = 0x14, shared with signin_ext_eula.cpp 0x81040fd0) */
class TextInputField {
public:
	TextInputField(int32_t maxLen, int32_t fieldType);
	TextInputField(const TextInputField &other);
	virtual ~TextInputField();
	virtual void SetWide(const wchar_t *wide);

	void ToUtf8(paf::string *out) const;
	void SetUtf8(const char *utf8);
	bool Equals(const TextInputField &other) const;

	wchar_t *m_buf;
	int32_t m_maxLen;
	int32_t m_length;
	int32_t m_fieldType;

	const wchar_t *c_str() const { return m_buf; }
};

/* Spin wheel numeric field base (16B = 0x10; shared COMDAT with signin_ext_model) */
class SpinFieldModel {
public:
	virtual ~SpinFieldModel() {}
	virtual void SetRange(int32_t min, int32_t max)
	{
		m_min = min;
		m_max = max;
		if (m_value >= 0) {
			if (m_value < min)
				m_value = min;
			else if (m_value > max)
				m_value = max;
		}
	}
	virtual int32_t GetMin(void) { return m_min; }
	virtual int32_t GetMax(void) { return m_max; }
	virtual void SetValue(int32_t value)
	{
		if (value < m_min || value > m_max)
			value = -1;
		m_value = value;
	}
	virtual int32_t GetValue(void) { return m_value; }
	virtual const wchar_t *FormatValue(int32_t value) = 0;

	int32_t m_min;
	int32_t m_max;
	int32_t m_value;
};

typedef SpinFieldModel SignupSpinFieldModel;

class SignupYearField : public SignupSpinFieldModel {
public:
	SignupYearField(int32_t minYear, int32_t maxYear, int32_t value);
	virtual ~SignupYearField() {}
	virtual void SetRange(int32_t minValue, int32_t maxValue);
	virtual const wchar_t *FormatValue(int32_t value);
};

class SignupMonthField : public SignupSpinFieldModel {
public:
	explicit SignupMonthField(int32_t value);
	virtual ~SignupMonthField() {}
	virtual const wchar_t *FormatValue(int32_t value);
};

class SignupDayField : public SignupSpinFieldModel {
public:
	explicit SignupDayField(int32_t value);
	virtual ~SignupDayField() {}
	virtual const wchar_t *FormatValue(int32_t value);
};

/* Birth date model (64B = 0x40, vtable 0x81081e48) */
class SignupBirthDateModel {
public:
	SignupBirthDateModel()
		: m_dateFormat(0),
		  m_year(0, 0, 0),
		  m_month(0),
		  m_day(0),
		  m_status(2),
		  m_error(0)
	{
	}
	virtual ~SignupBirthDateModel() {}

	int32_t Validate();
	void SetField(int32_t fieldIndex, int32_t value);
	void CopyFrom(const SignupBirthDateModel &src);
	void SetYear(int32_t value);
	void SetMonth(int32_t value);
	void SetDay(int32_t value);
	void SetRange(int32_t fieldIndex, int32_t minValue, int32_t maxValue);
	paf::wstring Format() const;
	void SetError(int32_t errorCode);

	int32_t m_dateFormat;
	SignupYearField m_year;
	SignupMonthField m_month;
	SignupDayField m_day;
	int32_t m_status;
	int32_t m_error;
};

/* SelectListModel (shared COMDAT with signin_ext_app / signin_ext_model, vtbl 0x81080ff0) */
class SelectListModel {
public:
	SelectListModel() : m_selectedIndex(-1) {}
	virtual ~SelectListModel() {}

	virtual int32_t GetCount(void) = 0;
	virtual const wchar_t *GetLabel(int32_t index) = 0;
	virtual void SetSelectedIndex(int32_t index)
	{
		if (index < 0 || index >= GetCount())
			index = -1;
		m_selectedIndex = index;
	}

	int32_t m_selectedIndex;
};

typedef SelectListModel ListModel;

struct SignupCountryEntry;

const SignupCountryEntry *GetCountryEntryByIndex(int32_t index);

class SignupCountryModel : public ListModel {
public:
	SignupCountryModel(int32_t selectedIndex = -1)
	{
		m_selectedIndex = selectedIndex;
	}
	virtual ~SignupCountryModel() {}
	virtual int32_t GetCount();
	virtual const wchar_t *GetLabel(int32_t index);

	bool EqualsCode(const char *code) const;
	bool EqualsCodeRaw(const uint32_t *code4) const;
	int32_t FindByCode(const char *code);
	const SignupCountryEntry *GetEntry(int32_t index) const;
};

class SignupLanguageModel : public ListModel {
public:
	SignupLanguageModel() : m_country(GetCountryEntryByIndex(-1))
	{
		m_selectedIndex = -1;
	}
	virtual ~SignupLanguageModel() {}
	virtual int32_t GetCount();
	virtual const wchar_t *GetLabel(int32_t index);

	void BindCountry(const SignupCountryModel *country);
	int32_t GetLanguageId(int32_t index);
	const char *GetCode(int32_t index);
	int32_t GetLocale(int32_t index);
	int32_t FindByCode(const char *code);

	const SignupCountryEntry *m_country;
};

/* Backupable model interface (per-model vtable copies) */
template <typename Model>
class BackupableModel {
public:
	virtual ~BackupableModel() {}
	virtual void Backup() {}
};

/* SignupRegionModel (144B = 0x90, 0x8102ae44) */
class SignupRegionModel : public BackupableModel<SignupRegionModel> {
public:
	SignupRegionModel();
	virtual ~SignupRegionModel() {}
	virtual void Backup();

	void SetCountryIndex(int32_t index);
	void SetCountryByCode(const char *code);
	void SetLanguageIndex(int32_t index);
	void SetLanguageByCode(const char *code);
	void ApplyLanguageLocale();
	void SetSubtitleUtf8(const char *utf8);
	int32_t LoadFromCommerce(const void *info);
	int32_t LoadFlagsFromCommerce(const void *info);
	void SetStepRange(int32_t total);
	void AdvanceStep();

	SignupCountryModel m_country;		/* +0x04..+0x0C */
	SignupLanguageModel m_language;	/* +0x0C..+0x18 */
	SignupBirthDateModel m_birthDate; /* +0x18..+0x58 */
	int32_t m_regionType;		/* +0x58 */
	int32_t m_genderPolicy;		/* +0x5C */
	int32_t m_ageThreshold1;	/* +0x60 */
	int32_t m_ageThreshold2;	/* +0x64 */
	bool m_hasBillingInfo;		/* +0x68 */
	int32_t m_stepTotal;		/* +0x6C */
	int32_t m_stepCurrent;		/* +0x70 */
	paf::string m_text;		/* +0x74..+0x80 */
	paf::intrusive_ptr<paf::graph::Surface> m_surface; /* +0x80 */
	paf::wstring m_subtitle;	/* +0x84..+0x90 */
};

class SignupLoginCredentials {
public:
	SignupLoginCredentials() : m_loginId(63, 6), m_password(30, 7) {}
	virtual ~SignupLoginCredentials() {}

	TextInputField m_loginId;
	TextInputField m_password;
};

class SignupAuthModelBase {
public:
	virtual ~SignupAuthModelBase() {}
	virtual void Backup() {}
};

class SignupAuthModel : public SignupAuthModelBase {
public:
	SignupAuthModel();
	virtual ~SignupAuthModel();

	SignupLoginCredentials m_login;
};

/* ShellUtil power/PS-button lock (SceSignupPS) */
class SignupShellUtilLock {
public:
	SignupShellUtilLock();
	~SignupShellUtilLock();
	int32_t Lock();
	int32_t Unlock();

	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_cond;
	int32_t m_eventResult;
};

/* Registry / account tasks (signup_reg.cpp) */
class SignupRegTask : public SignupJobTask {
public:
	explicit SignupRegTask(Callback1<int32_t> *callback);
	virtual ~SignupRegTask();
};

class SignupPreferencesTask : public SignupRegTask {
public:
	explicit SignupPreferencesTask(Callback1<int32_t> *callback)
		: SignupRegTask(callback) {}
	virtual int32_t Run();
};

class SignupRegisterAccountTask : public SignupRegTask {
public:
	SignupRegisterAccountTask(Callback1<int32_t> *callback,
				  const paf::string &signInId,
				  const paf::string &password,
				  uint64_t accountId,
				  const paf::string &onlineId)
		: SignupRegTask(callback),
		  m_signInId(signInId),
		  m_password(password),
		  m_onlineId(onlineId),
		  m_accountId(accountId) {}
	virtual int32_t Run();

	SignupShellUtilLock m_lock;
	paf::string m_signInId;
	paf::string m_password;
	paf::string m_onlineId;
	uint64_t m_accountId;
};

extern SignupRegionModel *g_signupRegion;
extern SignupRegionModel *g_signupRegionBackup;
extern SignupCountryModel s_addressCountry;
