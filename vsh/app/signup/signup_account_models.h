#pragma once

#include <stddef.h>
#include <stdint.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include "signup_models.h"

/* Error codes verified from IDA disassembly (0x81029000..0x8102dc00) */
#define SIGNUP_ERR_INTERNAL_SIGNIN_INVALID	static_cast<int32_t>(0x81000003U)
#define SIGNUP_ERR_INTERNAL_PASSWORD_INVALID	static_cast<int32_t>(0x81000004U)
#define SIGNUP_ERR_INTERNAL_PASSWORD_MISMATCH	static_cast<int32_t>(0x81000005U)
#define SIGNUP_ERR_INTERNAL_PASSWORD_SERVER	static_cast<int32_t>(0x81000007U)
#define SIGNUP_ERR_NP_SIGNIN_ID_INVALID		static_cast<int32_t>(0x80551044U)
#define SIGNUP_ERR_NP_PASSWORD_INVALID		static_cast<int32_t>(0x80551042U)
#define SIGNUP_ERR_NP_POSTAL_CODE_INVALID	static_cast<int32_t>(0x8055104EU)
#define SIGNUP_ERR_NP_ADDRESS_INVALID		static_cast<int32_t>(0x80551041U)
#define SIGNUP_ERR_NP_ADDRESS_REJECTED		static_cast<int32_t>(0x8055102AU)
#define SIGNUP_ERR_NP_CARD_INVALID		static_cast<int32_t>(0x8055105AU)
#define SIGNUP_ERR_NP_CARD_NUMBER_INVALID	static_cast<int32_t>(0x80551027U)
#define SIGNUP_ERR_NP_CARD_EXPIRED		static_cast<int32_t>(0x8055102BU)
#define SIGNUP_ERR_NP_CARD_BILLING_INVALID	static_cast<int32_t>(0x8055102CU)

/* ---- Credential fields (AccountCredentials, 0x7C bytes) ---- */

class SignInIdField : public TextInputField {
public:
	SignInIdField();
	virtual ~SignInIdField() {}
	virtual void SetWide(const wchar_t *wide);
	virtual void Validate();

	void SetServerError(int32_t errorCode);

	int32_t m_status;
	int32_t m_error;
};

class SignupPasswordField : public TextInputField {
public:
	SignupPasswordField();
	virtual ~SignupPasswordField() {}
	virtual void SetWide(const wchar_t *wide);
	void Validate();

	void SetErrorBits(uint32_t bits);
	void ClearErrorBits(uint32_t bits);
	void SetServerError(int32_t errorCode);

	int32_t m_status;
	int32_t m_error;
	uint32_t m_errorBits;
};

class SignupConfirmPasswordField : public TextInputField {
public:
	SignupConfirmPasswordField();
	virtual ~SignupConfirmPasswordField() {}
	virtual void SetWide(const wchar_t *wide);

	int32_t CompareWith(const TextInputField &password);

	int32_t m_status;
	int32_t m_error;
};

class OnlineIdField : public TextInputField {
public:
	OnlineIdField();
	virtual ~OnlineIdField() {}
	virtual void SetWide(const wchar_t *wide);
	void Validate();

	void SetErrorBits(uint32_t bits);
	void SetServerError(int32_t errorCode);

	int32_t m_status;
	int32_t m_error;
	uint32_t m_errorBits;
};

class AccountCredentials {
public:
	AccountCredentials() {}
	virtual ~AccountCredentials() {}

	void SetSignInId(const wchar_t *wide);
	void SetPassword(const wchar_t *wide);
	void SetConfirmPassword(const wchar_t *wide);
	void SetOnlineId(const wchar_t *wide);
	void SetSignInIdError(int32_t errorCode);
	void SetPasswordError(int32_t errorCode);
	void SetOnlineIdError(int32_t errorCode);
	bool HasNoErrors() const;
	bool AreAllSet() const;

	SignInIdField m_signInId;
	SignupPasswordField m_password;
	SignupConfirmPasswordField m_confirmPassword;
	OnlineIdField m_onlineId;
};

/* ---- Account profile sub-models ---- */

class StatusListModel : public ListModel {
public:
	StatusListModel() { m_selectedIndex = 0; }
	virtual ~StatusListModel() {}
	virtual int32_t GetCount();
	virtual const wchar_t *GetLabel(int32_t index);

	int32_t GetQuestionId(int32_t index);
};

class NameModel {
public:
	NameModel();
	virtual ~NameModel() {}

	int32_t SetWide(const wchar_t *wide);
	void SetServerError(int32_t errorCode);

	StatusListModel m_list;
	TextInputField m_name;
	int32_t m_status;
	int32_t m_error;
};

class FullNameModel {
public:
	FullNameModel();
	virtual ~FullNameModel() {}

	static uint32_t GetLabelRcoId(int32_t slot);
	TextInputField *GetField(int32_t slot);
	paf::wstring Format() const;
	int32_t SetField(int32_t slot, const wchar_t *wide);
	int32_t LoadFromCommerce(const void *rawInfo);
	void SetServerError(int32_t errorCode);

	TextInputField m_first;
	TextInputField m_last;
	int32_t m_status;
	int32_t m_error;
};

class GenderModel : public ListModel {
public:
	GenderModel();
	virtual ~GenderModel() {}
	virtual int32_t GetCount();
	virtual const wchar_t *GetLabel(int32_t index);
	virtual void SetSelectedIndex(int32_t index);
	virtual bool IsValid() const { return true; }

	int32_t LoadFromCommerce(const void *rawInfo);
	void SetServerError(int32_t errorCode);

	int32_t m_status;
};

/* ---- State / City tables & address model ---- */

struct SignupCityEntry {
	paf::string code;
	paf::wstring name;
};

struct SignupStateListEntry {
	paf::string code;
	paf::wstring name;
	paf::vector<SignupCityEntry> cities;
};

int32_t SignupStateTableLoad(const void *buf, uint32_t size);
int32_t SignupStateTableReload(const void *buf, uint32_t size);
void SignupStateTableClear();
bool SignupStateTableHasCities();

class StateListModel : public ListModel {
public:
	StateListModel() { m_selectedIndex = -1; }
	virtual ~StateListModel() {}
	virtual int32_t GetCount();
	virtual const wchar_t *GetLabel(int32_t index);

	virtual const char *GetCode(int32_t index);
};

class CityListModel : public ListModel {
public:
	CityListModel() : m_state(NULL) { m_selectedIndex = -1; }
	virtual ~CityListModel() {}
	virtual int32_t GetCount();
	virtual const wchar_t *GetLabel(int32_t index);

	void BindState(int32_t stateIndex);
	virtual const char *GetCode(int32_t index);

	const SignupStateListEntry *m_state;
};

enum SignupAddressFieldKind {
	ADDR_FIELD_TEXT = 0,
	ADDR_FIELD_LIST = 1,
	ADDR_FIELD_COUNTRY = 2
};

class AddressFieldBase {
public:
	AddressFieldBase(int32_t fieldId, int32_t kind) : m_fieldId(fieldId), m_kind(kind) {}
	virtual ~AddressFieldBase() {}
	virtual const wchar_t *GetText() const = 0;
	virtual void GetUtf8(paf::string *out) const = 0;
	virtual bool IsEmpty() const = 0;

	uint32_t GetLabelRcoId() const;

	int32_t m_fieldId;
	int32_t m_kind;
};

class AddressListFieldBase : public AddressFieldBase {
public:
	AddressListFieldBase(int32_t fieldId) : AddressFieldBase(fieldId, ADDR_FIELD_LIST) {}
	virtual ~AddressListFieldBase() {}
	virtual const wchar_t *GetText() const;
	virtual void GetUtf8(paf::string *out) const;
	virtual bool IsEmpty() const;
	virtual ListModel *GetListModel() = 0;
	virtual void SelectIndex(int32_t index) = 0;

	void SelectByCode(const char *code);
};

class AddressTextField : public AddressFieldBase {
public:
	AddressTextField(int32_t fieldId, int32_t maxLen, int32_t mode)
		: AddressFieldBase(fieldId, ADDR_FIELD_TEXT), m_text(maxLen, mode) {}
	virtual ~AddressTextField() {}
	virtual const wchar_t *GetText() const;
	virtual void GetUtf8(paf::string *out) const;
	virtual bool IsEmpty() const;

	TextInputField m_text;
};

class AddressLine1Field : public AddressTextField {
public:
	AddressLine1Field() : AddressTextField(0, 32, 0) {}
	virtual ~AddressLine1Field() {}
};

class AddressLine2Field : public AddressTextField {
public:
	AddressLine2Field() : AddressTextField(1, 32, 0) {}
	virtual ~AddressLine2Field() {}
};

class AddressLine3Field : public AddressTextField {
public:
	AddressLine3Field() : AddressTextField(2, 32, 0) {}
	virtual ~AddressLine3Field() {}
};

class AddressCityTextField : public AddressTextField {
public:
	AddressCityTextField() : AddressTextField(3, 32, 0) {}
	virtual ~AddressCityTextField() {}
};

class AddressStateTextField : public AddressTextField {
public:
	AddressStateTextField() : AddressTextField(4, 32, 0) {}
	virtual ~AddressStateTextField() {}
};

class AddressPostalField : public AddressTextField {
public:
	explicit AddressPostalField(int32_t mode) : AddressTextField(5, 10, mode) {}
	virtual ~AddressPostalField() {}
};

class AddressCityField : public AddressListFieldBase {
public:
	AddressCityField() : AddressListFieldBase(3), m_city() {}
	virtual ~AddressCityField() {}
	virtual ListModel *GetListModel() { return &m_city; }
	virtual void SelectIndex(int32_t index);

	CityListModel m_city;
};

class AddressStateField : public AddressListFieldBase {
public:
	AddressStateField() : AddressListFieldBase(4), m_state() {}
	virtual ~AddressStateField() {}
	virtual ListModel *GetListModel() { return &m_state; }
	virtual void SelectIndex(int32_t index);

	StateListModel m_state;
};

class AddressCountryField : public AddressFieldBase {
public:
	AddressCountryField() : AddressFieldBase(6, ADDR_FIELD_COUNTRY) {}
	virtual ~AddressCountryField() {}
	virtual const wchar_t *GetText() const;
	virtual void GetUtf8(paf::string *out) const;
	virtual bool IsEmpty() const;
};

class AddressModel {
public:
	AddressModel();
	AddressModel(const AddressModel &src);
	virtual ~AddressModel();

	void InitFields();
	AddressFieldBase *GetField(int32_t index) const;
	AddressFieldBase *GetActiveField(int32_t index) const;
	void SetListSelection(AddressFieldBase *field, int32_t index);
	void SetListSelectionByIndex(int32_t fieldIndex, int32_t itemIndex);
	void SetTextWide(int32_t fieldIndex, const wchar_t *wide);
	void SetTextUtf8(int32_t fieldIndex, const char *utf8);
	void SetAllUtf8(const char *line1, const char *line2, const char *line3,
			const char *city, const char *state, const char *postalCode);
	int32_t LoadFromAccountInfo(const void *rawInfo);
	int32_t LoadFromBillingInfo(const void *rawInfo);
	int32_t LoadFromCurrentPostal(const char *data, int32_t size);
	void SetServerError(int32_t errorCode);

	AddressFieldBase *m_fields[7];
	paf::vector<AddressFieldBase *> m_activeFields;
	int32_t m_status;
	int32_t m_error;
};

/* ---- Postal code & opt-in ---- */

class PostalCodeModel {
public:
	PostalCodeModel();
	virtual ~PostalCodeModel() {}

	void SetFromBirthDate(const SignupBirthDateModel &birthDate);
	int32_t SetCode(const wchar_t *wide);
	paf::wstring Format() const;
	void SetServerError(int32_t errorCode);
	void MarkDirtyIfValid();

	TextInputField m_birthCode;
	TextInputField m_postalCode;
	int32_t m_status;
	int32_t m_error;
};

struct OptInEntry {
	OptInEntry() : m_enabled(false) {}
	virtual ~OptInEntry() {}
	bool m_enabled;
};

class OptInModel {
public:
	OptInModel();
	virtual ~OptInModel() {}

	static int32_t GetEntryCount();
	static uint32_t GetSectionTitleRcoId();
	static uint32_t GetYesLabelRcoId(int32_t index);
	static uint32_t GetOptionTitleRcoId(int32_t index);

	int32_t LoadFromCommerce(const void *rawInfo);
	OptInEntry *GetEntry(int32_t index);
	int32_t GetSelectionValue(int32_t index) const;
	const wchar_t *GetSelectionLabel(int32_t index) const;
	void SetEnabled(int32_t index, bool enabled);

	OptInEntry m_entries[2];
	int32_t m_status;
};

/* ---- Card types, credit card & billing ---- */

struct SignupCardTypeEntry {
	paf::string code;
	paf::wstring name;
	paf::string image;
	int32_t securityType;
};

int32_t SignupCardTypesLoadReg(const void *rawList);
int32_t SignupCardTypesLoadBilling(const void *rawList);
void SignupCardTypesClear();
void SignupSecQuestionsClear();

class CardTypeModel : public ListModel {
public:
	CardTypeModel() { m_selectedIndex = -1; }
	virtual ~CardTypeModel() {}
	virtual int32_t GetCount();
	virtual const wchar_t *GetLabel(int32_t index);

	const char *GetCode(int32_t index);
	const char *GetImage(int32_t index);
	int32_t GetSecurityType(int32_t index);
};

class CardDateField {
public:
	CardDateField(int32_t minYear, int32_t maxYear)
		: m_year(minYear, maxYear, 0), m_month(0) {}
	virtual ~CardDateField() {}

	void SetField(int32_t fieldIndex, int32_t value);
	void CopyFrom(const CardDateField &src);
	paf::wstring Format() const;

	SignupYearField m_year;
	SignupMonthField m_month;
};

class CreditCardModel {
public:
	CreditCardModel();
	virtual ~CreditCardModel() {}

	void SetTextField(int32_t fieldIndex, const wchar_t *wide);
	void SetCardType(int32_t fieldIndex, int32_t index);
	void SetDateField(int32_t fieldIndex, const CardDateField &date);
	int32_t LoadFromCommerce(const void *rawInfo);
	void SetServerError(int32_t errorCode);
	void UpdateStatus();

	CardTypeModel m_cardType;
	TextInputField m_holderName;
	TextInputField m_number;
	CardDateField m_expiry;
	CardDateField m_start;
	TextInputField m_cvv;
	TextInputField m_issueNumber;
	int32_t m_status;
	int32_t m_error;
};

class BillingInfoModel : public BackupableModel<BillingInfoModel> {
public:
	BillingInfoModel();
	virtual ~BillingInfoModel() {}
	virtual void Backup();

	int32_t LoadFromCommerce(const void *buf, uint32_t size);
	void UpdateMissingErrors();

	CreditCardModel m_card;
	AddressModel m_address;
	OptInEntry m_saveFlag;
	bool m_useAddress;
};

/* ---- SignupAccountModel (248B = 0xF8, global 0x8108612C) ---- */

class SignupAccountModel : public BackupableModel<SignupAccountModel> {
public:
	SignupAccountModel();
	virtual ~SignupAccountModel() {}

	int32_t SetOnlineIdFromCommerce(const void *info);
	int32_t LoadCardTypes(const void *buf, uint32_t size);
	bool HasCredentials() const;
	bool HasCardStatus() const;

	SignupLoginCredentials m_login;
	CreditCardModel m_card;		/* +0x30..+0xDC */
	TextInputField m_onlineId;	/* +0xDC..+0xF0 */
	uint64_t m_accountId;		/* +0xF0..+0xF8 */
};

/* ---- SignupAccountInfoModel (416B = 0x1A0, global 0x81086110) ---- */

class SignupAccountInfoModel : public BackupableModel<SignupAccountInfoModel> {
public:
	explicit SignupAccountInfoModel(int32_t mode);
	virtual ~SignupAccountInfoModel() {}
	virtual void Backup();

	bool AreAllSet() const;
	bool HasNoErrors() const;
	void BuildStepLists();
	void UpdateSubSteps();
	bool HasSubStep(int32_t step);
	int32_t LoadFlagsFromCommerce(const void *rawInfo);
	void SetServerErrors(int32_t errorCode);

	static SignupAccountInfoModel *CreateSubAccount();
	static int32_t ApplyCommerceConfig(const void *rawInfo);

	int32_t m_mode;
	paf::list<int32_t> m_steps;
	paf::list<int32_t> m_extraSteps;
	AccountCredentials m_credentials;
	NameModel m_name;
	FullNameModel m_fullName;
	GenderModel m_gender;
	AddressModel m_address;
	PostalCodeModel m_postalCode;
	OptInModel m_optIn;
	uint64_t m_accountId;
	paf::list<int32_t> m_subSteps;
	bool m_needsEmailVerify;
};

void SignupModelsInit();
void SignupModelsTerm();
void SignupModelsBackupAll();
int32_t SignupGetCurrentYearCached();

extern SignupAccountInfoModel *g_signupAccountInfo;
extern SignupAccountInfoModel *g_signupAccountInfoBackup;
extern BillingInfoModel *g_signupBilling;
extern BillingInfoModel *g_signupBillingBackup;
extern SignupAccountModel *g_signupAccount;
extern SignupAccountModel *g_signupAccountBackup;
extern SignupAuthModel *g_signupAuth;
extern SignupAuthModel *g_signupAuthBackup;
extern int32_t g_addressFormatIndex;
extern bool g_postalCodeEnabled;
extern int32_t g_optInMode;
extern int32_t g_postalInputMode;
extern bool g_requirePostalCode;
extern bool g_hideGender;
