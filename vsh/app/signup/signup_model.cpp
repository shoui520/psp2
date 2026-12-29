/*
 * signup_model.cpp: Account, credential, address, opt-in, credit card,
 * billing and card-type models
 * (0x81029120..0x8102dada).
 */
#include <stddef.h>
#include <stdint.h>
#include <common/char_encoding.h>
#include <std/stdio.h>
#include <std/string.h>
#include <versatileparam/idparam.h>
#include "signup_account_models.h"
#include "signup_env.h"
#include "signup_plugin.h"

using namespace paf;

extern "C" {
int32_t SceNpCommerce2_34CDA223(int32_t fieldType, const wchar_t *str, uint32_t *outBits);
int32_t SceNpCommerce2_9FB0D052(void *out);
int32_t SceNpCommerce2_16FE6A6E(const void *list, uint32_t index, void *out);
int32_t SceNpCommerce2_5E7B03D8(const void *list, uint32_t index, void *out);
int32_t SceNpCommerce2_AEB340A6(const void *rawInfo, void *out);
int32_t SceNpCommerce2_486D6DE3(void *out, const void *buf, uint32_t size);
int32_t SceNpCommerce2_23C047F1(void *out, const void *buf, uint32_t size);
}

extern void SignupCountryTableClear();

#define RCO_MSG_VALUE_NONE		0xAF471967U
#define RCO_MSG_MALE			0xBA062FB4U
#define RCO_MSG_FEMALE			0xBEBB1BD8U
#define RCO_MSG_FIRST_NAME		0x05AF07ABU
#define RCO_MSG_LAST_NAME		0xEB3A80D7U
#define RCO_MSG_OPTIN_SCEE		0x78109AC9U
#define RCO_MSG_OPTIN_JP		0xB1425DE8U
#define RCO_MSG_OPTIN_DEFAULT		0x5AB351D2U
#define RCO_MSG_OPTIN_ALT		0xFF627BE7U
#define RCO_MSG_OPTIN_YES_PSN_SCEE	0xC0057794U
#define RCO_MSG_OPTIN_YES_PSN_JP	0x07E0C05FU
#define RCO_MSG_OPTIN_YES_PSN_KR	0x79A97571U
#define RCO_MSG_OPTIN_YES_PSN_USCA	0x52FF29A9U
#define RCO_MSG_OPTIN_YES_PSN		0x17320F42U
#define RCO_MSG_OPTIN_YES_PSN_ALT	0x14E19884U
#define RCO_MSG_OPTIN_YES_PARTNER_SCEE	0x5FEE70C5U
#define RCO_MSG_OPTIN_YES_PARTNER	0xF77CE591U
#define RCO_MSG_OPTIN_YES_PARTNER_ALT	0xE4A56C8BU
#define RCO_MSG_PSN_NOTIFY_SCEE		0x76535D57U
#define RCO_MSG_PSN_NOTIFY_JP		0x2DDB97A2U
#define RCO_MSG_PSN_NOTIFY_KR		0xFA0D0A82U
#define RCO_MSG_PSN_NOTIFY		0xAF642262U
#define RCO_MSG_PSN_NOTIFY_ALT		0x9345433CU
#define RCO_MSG_OTHER_NOTIFY_SCEE	0xB3D46296U
#define RCO_MSG_OTHER_NOTIFY		0x09FBC721U
#define RCO_MSG_OTHER_NOTIFY_ALT	0x98988AC0U
#define RCO_MSG_RECEIVE_NOTIFY		0x269D6E9AU
#define RCO_MSG_NOT_RECEIVE_NOTIFY	0x32A8B2EBU

/* Binary layouts verified from IDA disassembly of SceNpCommerce2 calls */
struct NpCommercePostalInfo {
	uint8_t opaque[0x5C];
	const char *line1;
	const char *state;
	const char *city;
};

struct NpCommerceCardTypeList {
	uint8_t opaque[0x60];
	uint32_t count;
};

struct NpCommerceCardTypeEntry {
	uint8_t opaque[0x5C];
	const char *code;
	const char *name;
	const char *image;
};

struct NpCommerceCardInfo {
	uint8_t opaque[0x5C];
	const char *expiry;
	const char *cardTypeName;
	uint32_t reserved[4];
	const char *holderName;
};

struct NpCommerceBillingInfo {
	uint8_t opaque[0x64];
	const char *line1;
	const char *line2;
	const char *line3;
	const char *city;
	const char *state;
	const char *postalCode;
	int32_t saveFlag;
};

struct NpCommerceAccountInfo {
	uint8_t opaque[0x5C];
	const char *line1;
	const char *line2;
	const char *line3;
	const char *city;
	const char *state;
	const char *postalCode;
};

struct NpCommerceAccountConfig {
	uint8_t opaque[0x60];
	int32_t addressFormat;
	int32_t nameOrder;
	uint32_t opaqueAfterNameOrder[2];
	uint32_t flags;
	uint32_t opaqueAfterFlags[4];
	int32_t postalInputMode;
};

struct NpCommerceOnlineIdInfo {
	uint8_t opaque[0x60];
	uint64_t accountId;
	const char *onlineId;
};

struct NpCommerceFullNameInfo {
	uint8_t opaque[0x68];
	const char *firstName;
	const char *lastName;
};

struct NpCommerceGenderInfo {
	uint8_t opaque[0x5C];
	uint32_t gender;
};

struct NpCommerceOptInInfo {
	uint8_t opaque[0x5C];
	int32_t optIn0;
	int32_t optIn1;
};

/* Globals */
SignupAccountInfoModel *g_signupAccountInfo = NULL;
SignupAccountInfoModel *g_signupAccountInfoBackup = NULL;
BillingInfoModel *g_signupBilling = NULL;
BillingInfoModel *g_signupBillingBackup = NULL;
SignupAccountModel *g_signupAccount = NULL;
SignupAccountModel *g_signupAccountBackup = NULL;
SignupAuthModel *g_signupAuth = NULL;
SignupAuthModel *g_signupAuthBackup = NULL;

int32_t g_addressFormatIndex = 0;
bool g_useJpNameOrder = false;
bool g_postalCodeEnabled = false;
int32_t g_optInMode = 0;
int32_t g_postalInputMode = 3;
bool g_requirePostalCode = false;
bool g_hideGender = true;

static paf::vector<SignupCardTypeEntry> s_cardTypes;
static int32_t s_cachedCurrentYear = 0;

static bool IsCurrentCountryCode(const char *twoChar)
{
	if (g_signupRegion == NULL)
		return false;
	return g_signupRegion->m_country.EqualsCode(twoChar);
}

int32_t SignupGetCurrentYearCached()
{
	int32_t year = s_cachedCurrentYear;
	if (year <= 0) {
		paf::rtc::DateTime dt;
		int32_t ret = SignupPlugin::GetCurrentDateTime(&dt);
		year = dt.year;
		if (ret >= 0)
			s_cachedCurrentYear = year;
	}
	return year;
}

/* ---- TextInputField (20B = 0x14, matching 0x81040fd0 / signin_ext_eula.cpp) ---- */

TextInputField::TextInputField(const TextInputField &other)
	: m_maxLen(other.m_maxLen), m_length(other.m_length), m_fieldType(other.m_fieldType)
{
	m_buf = new wchar_t[m_maxLen + 1];
	sce_paf_memcpy(m_buf, other.m_buf, (m_maxLen + 1) * sizeof(wchar_t));
}

/* ---- SignInIdField ---- */

SignInIdField::SignInIdField()
	: TextInputField(63, 6),
	  m_status(2),
	  m_error(0)
{
}

void SignInIdField::SetWide(const wchar_t *wide)
{
	TextInputField::SetWide(wide);
	Validate();
}

void SignInIdField::Validate()
{
	m_status = 2;
	m_error = 0;
	if (m_length == 0)
		return;

	uint32_t bits = 0;
	if (SceNpCommerce2_34CDA223(39, m_buf, &bits) < 0 || bits != 0)
		m_error = SIGNUP_ERR_INTERNAL_SIGNIN_INVALID;
	else
		m_status = 1;
}

void SignInIdField::SetServerError(int32_t errorCode)
{
	m_status = (errorCode < 0) ? 1 : 0;
	if (errorCode == SIGNUP_ERR_NP_SIGNIN_ID_INVALID)
		m_error = SIGNUP_ERR_NP_SIGNIN_ID_INVALID;
	else if (errorCode == SIGNUP_ERR_NP_NAME_INVALID)
		m_error = SIGNUP_ERR_INTERNAL_SIGNIN_INVALID;
	else
		m_error = 0;
}

/* ---- PasswordField ---- */

SignupPasswordField::SignupPasswordField()
	: TextInputField(30, 7),
	  m_status(2),
	  m_error(0),
	  m_errorBits(0)
{
}

void SignupPasswordField::SetWide(const wchar_t *wide)
{
	TextInputField::SetWide(wide);
	Validate();
}

void SignupPasswordField::Validate()
{
	m_status = 2;
	m_error = 0;
	m_errorBits = 0;
	if (m_length == 0)
		return;

	uint32_t bits = 0;
	if (SceNpCommerce2_34CDA223(40, m_buf, &bits) < 0)
		bits = 0x80U;

	if ((bits & 0x02U) != 0)
		m_errorBits |= 0x01U;
	if ((bits & 0x0CU) != 0)
		m_errorBits |= 0x02U;
	if ((bits & 0x10U) != 0)
		m_errorBits |= 0x04U;
	if ((bits & 0x20U) != 0)
		m_errorBits |= 0x08U;
	if ((bits & 0x80U) != 0)
		m_errorBits |= 0x10U;

	if (m_errorBits == 0x10U)
		m_error = SIGNUP_ERR_INTERNAL_PASSWORD_SERVER;
	else if (m_errorBits != 0)
		m_error = SIGNUP_ERR_INTERNAL_PASSWORD_INVALID;
	else
		m_status = 1;
}

void SignupPasswordField::SetErrorBits(uint32_t bits)
{
	m_error = SIGNUP_ERR_INTERNAL_PASSWORD_INVALID;
	m_status = 2;
	m_errorBits |= bits;
}

void SignupPasswordField::ClearErrorBits(uint32_t bits)
{
	if (m_errorBits == 0)
		return;
	m_errorBits &= ~bits;
	if (m_errorBits == 0) {
		m_status = 1;
		m_error = 0;
	} else if (m_errorBits == 0x10U) {
		m_error = SIGNUP_ERR_INTERNAL_PASSWORD_SERVER;
	}
}

void SignupPasswordField::SetServerError(int32_t errorCode)
{
	m_status = (errorCode < 0) ? 1 : 0;
	if (errorCode == SIGNUP_ERR_NP_PASSWORD_INVALID || errorCode == SIGNUP_ERR_NP_NAME_INVALID)
		m_error = errorCode;
	else
		m_error = 0;
}

/* ---- ConfirmPasswordField ---- */

SignupConfirmPasswordField::SignupConfirmPasswordField()
	: TextInputField(30, 7),
	  m_status(1),
	  m_error(0)
{
}

void SignupConfirmPasswordField::SetWide(const wchar_t *wide)
{
	TextInputField::SetWide(wide);
	m_status = 1;
	m_error = 0;
}

int32_t SignupConfirmPasswordField::CompareWith(const TextInputField &password)
{
	m_status = 1;
	m_error = 0;
	if (m_length == 0 || password.m_length == 0)
		return 0;

	if (Equals(password)) {
		m_status = 0;
		return 0;
	}
	m_error = SIGNUP_ERR_INTERNAL_PASSWORD_MISMATCH;
	return SIGNUP_ERR_INTERNAL_PASSWORD_MISMATCH;
}

/* ---- OnlineIdField ---- */

OnlineIdField::OnlineIdField()
	: TextInputField(16, 4),
	  m_status(2),
	  m_error(0),
	  m_errorBits(0)
{
}

void OnlineIdField::SetWide(const wchar_t *wide)
{
	TextInputField::SetWide(wide);
	Validate();
}

void OnlineIdField::Validate()
{
	m_status = 2;
	m_error = 0;
	m_errorBits = 0;
	if (m_length == 0)
		return;

	uint32_t bits = 0;
	if (SceNpCommerce2_34CDA223(16, m_buf, &bits) < 0)
		bits = 0x80U;

	if ((bits & 0x02U) != 0)
		m_errorBits |= 0x01U;
	if ((bits & 0x80U) != 0)
		m_errorBits |= 0x02U;
	if ((bits & 0x40U) != 0)
		m_errorBits |= 0x04U;

	if (m_errorBits != 0)
		m_error = SIGNUP_ERR_INTERNAL_FIELD_INVALID;
	else
		m_status = 1;
}

void OnlineIdField::SetErrorBits(uint32_t bits)
{
	m_error = SIGNUP_ERR_INTERNAL_FIELD_INVALID;
	m_status = 2;
	m_errorBits |= bits;
}

void OnlineIdField::SetServerError(int32_t errorCode)
{
	m_status = (errorCode < 0) ? 1 : 0;
	if (errorCode == SIGNUP_ERR_NP_ONLINE_ID_INVALID || errorCode == SIGNUP_ERR_NP_ONLINE_ID_NGWORD)
		m_error = errorCode;
	else
		m_error = 0;
}

/* ---- AccountCredentials ---- */

void AccountCredentials::SetSignInId(const wchar_t *wide)
{
	m_signInId.SetWide(wide);
	if (m_signInId.Equals(m_password))
		m_password.SetErrorBits(0x20U);
	else
		m_password.ClearErrorBits(0x20U);
}

void AccountCredentials::SetPassword(const wchar_t *wide)
{
	m_password.SetWide(wide);
	m_confirmPassword.CompareWith(m_password);
	if (m_password.Equals(m_signInId))
		m_password.SetErrorBits(0x20U);
	if (m_password.Equals(m_onlineId))
		m_password.SetErrorBits(0x40U);
}

void AccountCredentials::SetConfirmPassword(const wchar_t *wide)
{
	m_confirmPassword.SetWide(wide);
	m_confirmPassword.CompareWith(m_password);
}

void AccountCredentials::SetOnlineId(const wchar_t *wide)
{
	m_onlineId.SetWide(wide);
	if (m_onlineId.Equals(m_password))
		m_onlineId.SetErrorBits(8U);
}

void AccountCredentials::SetSignInIdError(int32_t errorCode)
{
	m_signInId.SetServerError(errorCode);
}

void AccountCredentials::SetPasswordError(int32_t errorCode)
{
	m_password.SetServerError(errorCode);
}

void AccountCredentials::SetOnlineIdError(int32_t errorCode)
{
	m_onlineId.SetServerError(errorCode);
}

bool AccountCredentials::HasNoErrors() const
{
	return m_signInId.m_status != 2 && m_password.m_status != 2 &&
	       m_confirmPassword.m_status != 1 && m_onlineId.m_status != 2;
}

bool AccountCredentials::AreAllSet() const
{
	return m_signInId.m_length != 0 && m_password.m_length != 0 &&
	       m_confirmPassword.m_length != 0 && m_onlineId.m_length != 0;
}

/* ---- NameModel ---- */

NameModel::NameModel()
	: m_list(),
	  m_name(32, 0),
	  m_status(2),
	  m_error(0)
{
}

int32_t NameModel::SetWide(const wchar_t *wide)
{
	m_name.SetWide(wide);
	m_status = (m_name.m_length != 0) ? 1 : 2;
	m_error = 0;
	return 0;
}

void NameModel::SetServerError(int32_t errorCode)
{
	m_status = (errorCode < 0) ? 1 : 0;
	m_error = (errorCode == SIGNUP_ERR_NP_NAME_INVALID) ? SIGNUP_ERR_NP_NAME_INVALID : 0;
}

/* ---- FullNameModel ---- */

FullNameModel::FullNameModel()
	: m_first(32, 8),
	  m_last(32, 8),
	  m_status(2),
	  m_error(0)
{
}

uint32_t FullNameModel::GetLabelRcoId(int32_t slot)
{
	if (g_useJpNameOrder)
		return (slot == 0) ? RCO_MSG_LAST_NAME : RCO_MSG_FIRST_NAME;
	return (slot == 0) ? RCO_MSG_FIRST_NAME : RCO_MSG_LAST_NAME;
}

TextInputField *FullNameModel::GetField(int32_t slot)
{
	if (g_useJpNameOrder)
		return (slot == 0) ? &m_last : &m_first;
	return (slot == 0) ? &m_first : &m_last;
}

paf::wstring FullNameModel::Format() const
{
	wchar_t buf[66];
	const wchar_t *a = g_useJpNameOrder ? m_last.c_str() : m_first.c_str();
	const wchar_t *b = g_useJpNameOrder ? m_first.c_str() : m_last.c_str();
	sce_paf_swprintf(buf, 66, L"%s %s", a, b);
	return paf::wstring(buf);
}

int32_t FullNameModel::SetField(int32_t slot, const wchar_t *wide)
{
	TextInputField *field = GetField(slot);
	field->SetWide(wide);
	m_status = (m_first.m_length != 0 && m_last.m_length != 0) ? 1 : 2;
	m_error = 0;
	return m_status;
}

int32_t FullNameModel::LoadFromCommerce(const void *rawInfo)
{
	const NpCommerceFullNameInfo *info = static_cast<const NpCommerceFullNameInfo *>(rawInfo);
	m_first.SetUtf8(info->firstName);
	m_last.SetUtf8(info->lastName);
	m_status = (m_first.m_length != 0 && m_last.m_length != 0) ? 1 : 2;
	m_error = 0;
	return 0;
}

void FullNameModel::SetServerError(int32_t errorCode)
{
	m_status = (errorCode < 0) ? 1 : 0;
	m_error = (errorCode == SIGNUP_ERR_NP_NAME_INVALID) ? SIGNUP_ERR_NP_NAME_INVALID : 0;
}

/* ---- GenderModel ---- */

GenderModel::GenderModel()
	: m_status(1)
{
	m_selectedIndex = 0;
}

int32_t GenderModel::GetCount()
{
	return 3;
}

const wchar_t *GenderModel::GetLabel(int32_t index)
{
	if (index == 1)
		return SignupGetString(IDParam("", RCO_MSG_MALE));
	if (index == 2)
		return SignupGetString(IDParam("", RCO_MSG_FEMALE));
	return SignupGetString(IDParam("", RCO_MSG_VALUE_NONE));
}

void GenderModel::SetSelectedIndex(int32_t index)
{
	if (index < 0 || index >= GetCount())
		index = -1;
	m_selectedIndex = index;
	m_status = 1;
}

int32_t GenderModel::LoadFromCommerce(const void *rawInfo)
{
	const NpCommerceGenderInfo *info = static_cast<const NpCommerceGenderInfo *>(rawInfo);
	if (info->gender <= 2)
		SetSelectedIndex(static_cast<int32_t>(info->gender));
	return 0;
}

const wchar_t *AddressListFieldBase::GetText() const
{
	ListModel *list = const_cast<AddressListFieldBase *>(this)->GetListModel();
	return list->GetLabel(list->m_selectedIndex);
}

void AddressListFieldBase::GetUtf8(paf::string *out) const
{
	ListModel *list = const_cast<AddressListFieldBase *>(this)->GetListModel();
	const char *code = NULL;
	if (m_fieldId == 4)
		code = static_cast<CityListModel *>(list)->GetCode(list->m_selectedIndex);
	else if (m_fieldId == 3)
		code = static_cast<StateListModel *>(list)->GetCode(list->m_selectedIndex);
	*out = (code != NULL) ? code : "";
}

bool AddressListFieldBase::IsEmpty() const
{
	return const_cast<AddressListFieldBase *>(this)->GetListModel()->m_selectedIndex < 0;
}

void AddressListFieldBase::SelectByCode(const char *code)
{
	if (code == NULL)
		return;
	ListModel *list = GetListModel();
	if (list == NULL)
		return;
	int32_t count = list->GetCount();
	for (int32_t i = 0; i < count; ++i) {
		const char *entryCode = NULL;
		if (m_fieldId == 4)
			entryCode = static_cast<CityListModel *>(list)->GetCode(i);
		else if (m_fieldId == 3)
			entryCode = static_cast<StateListModel *>(list)->GetCode(i);
		if (entryCode != NULL && sce_paf_strcmp(entryCode, code) == 0) {
			SelectIndex(i);
			break;
		}
	}
}

const wchar_t *AddressTextField::GetText() const
{
	return m_text.m_buf;
}

void AddressTextField::GetUtf8(paf::string *out) const
{
	m_text.ToUtf8(out);
}

bool AddressTextField::IsEmpty() const
{
	return m_text.m_length == 0;
}

void AddressStateField::SelectIndex(int32_t index)
{
	if (index < 0 || index >= m_state.GetCount())
		index = -1;
	m_state.m_selectedIndex = index;
}

void AddressCityField::SelectIndex(int32_t index)
{
	if (index < 0 || index >= m_city.GetCount())
		index = -1;
	m_city.m_selectedIndex = index;
}

AddressModel::AddressModel()
	: m_status(2),
	  m_error(0)
{
	for (int32_t i = 0; i < 7; ++i)
		m_fields[i] = NULL;
	InitFields();
}

AddressModel::~AddressModel()
{
	m_activeFields.clear();
	for (int32_t i = 0; i < 7; ++i) {
		if (m_fields[i] != NULL) {
			delete m_fields[i];
			m_fields[i] = NULL;
		}
	}
}

AddressFieldBase *AddressModel::GetField(int32_t index) const
{
	if (index < 0 || index >= 7)
		return NULL;
	return m_fields[index];
}

AddressFieldBase *AddressModel::GetActiveField(int32_t index) const
{
	if (index < 0 || index >= static_cast<int32_t>(m_activeFields.size()))
		return NULL;
	return m_activeFields[index];
}

void AddressModel::SetListSelection(AddressFieldBase *field, int32_t index)
{
	if (field == NULL || field->m_kind != ADDR_FIELD_LIST)
		return;
	static_cast<AddressListFieldBase *>(field)->SelectIndex(index);
	if (field->m_fieldId == 4 && m_fields[3]->m_kind == ADDR_FIELD_LIST) {
		AddressCityField *city = static_cast<AddressCityField *>(m_fields[3]);
		city->m_city.BindState(index);
	}
	m_status = m_fields[0]->IsEmpty() ? 2 : 1;
	m_error = 0;
}

void AddressModel::SetListSelectionByIndex(int32_t fieldIndex, int32_t itemIndex)
{
	SetListSelection(GetField(fieldIndex), itemIndex);
}

void AddressModel::SetTextWide(int32_t fieldIndex, const wchar_t *wide)
{
	AddressFieldBase *field = GetField(fieldIndex);
	if (field == NULL || field->m_kind != ADDR_FIELD_TEXT)
		return;
	static_cast<AddressTextField *>(field)->m_text.SetWide(wide);
	m_status = m_fields[0]->IsEmpty() ? 2 : 1;
	m_error = 0;
}

void AddressModel::SetTextUtf8(int32_t fieldIndex, const char *utf8)
{
	AddressFieldBase *field = GetField(fieldIndex);
	if (field == NULL || field->m_kind != ADDR_FIELD_TEXT)
		return;
	static_cast<AddressTextField *>(field)->m_text.SetUtf8(utf8);
	m_status = m_fields[0]->IsEmpty() ? 2 : 1;
	m_error = 0;
}

void AddressModel::SetAllUtf8(const char *line1, const char *line2, const char *line3,
			      const char *city, const char *state, const char *postalCode)
{
	for (int32_t i = 0; i < 6; ++i) {
		if (!m_fields[i]->IsEmpty())
			return;
	}
	SetTextUtf8(0, line1);
	SetTextUtf8(1, line2);
	SetTextUtf8(2, line3);

	if (m_fields[4] != NULL) {
		if (m_fields[4]->m_kind == ADDR_FIELD_TEXT) {
			static_cast<AddressTextField *>(m_fields[4])->m_text.SetUtf8(state);
			m_status = m_fields[0]->IsEmpty() ? 2 : 1;
			m_error = 0;
		} else if (m_fields[4]->m_kind == ADDR_FIELD_LIST) {
			AddressListFieldBase *stateList = static_cast<AddressListFieldBase *>(m_fields[4]);
			stateList->SelectByCode(state);
			if (m_fields[4]->m_fieldId == 4 && m_fields[3]->m_kind == ADDR_FIELD_LIST) {
				int32_t sel = stateList->GetListModel()->m_selectedIndex;
				static_cast<AddressCityField *>(m_fields[3])->m_city.BindState(sel);
			}
		}
	}

	if (m_fields[3] != NULL) {
		if (m_fields[3]->m_kind == ADDR_FIELD_TEXT) {
			static_cast<AddressTextField *>(m_fields[3])->m_text.SetUtf8(city);
			m_status = m_fields[0]->IsEmpty() ? 2 : 1;
			m_error = 0;
		} else if (m_fields[3]->m_kind == ADDR_FIELD_LIST) {
			static_cast<AddressListFieldBase *>(m_fields[3])->SelectByCode(city);
		}
	}

	SetTextUtf8(5, postalCode);
}

int32_t AddressModel::LoadFromAccountInfo(const void *rawInfo)
{
	const NpCommerceAccountInfo *info = static_cast<const NpCommerceAccountInfo *>(rawInfo);
	SetAllUtf8(info->line1, info->line2, info->line3,
		   info->city, info->state, info->postalCode);
	return 0;
}

int32_t AddressModel::LoadFromBillingInfo(const void *rawInfo)
{
	const NpCommerceBillingInfo *info = static_cast<const NpCommerceBillingInfo *>(rawInfo);
	SetAllUtf8(info->line1, info->line2, info->line3,
		   info->city, info->state, info->postalCode);
	return 0;
}

int32_t AddressModel::LoadFromCurrentPostal()
{
	NpCommercePostalInfo info;
	int32_t ret = SceNpCommerce2_9FB0D052(&info);
	if (ret < 0)
		return ret;

	SetTextUtf8(0, info.line1);
	if (m_fields[4] != NULL) {
		if (m_fields[4]->m_kind == ADDR_FIELD_TEXT) {
			static_cast<AddressTextField *>(m_fields[4])->m_text.SetUtf8(info.city);
			m_status = m_fields[0]->IsEmpty() ? 2 : 1;
			m_error = 0;
		} else if (m_fields[4]->m_kind == ADDR_FIELD_LIST) {
			AddressListFieldBase *stateList = static_cast<AddressListFieldBase *>(m_fields[4]);
			stateList->SelectByCode(info.city);
			if (m_fields[3]->m_kind == ADDR_FIELD_LIST) {
				int32_t sel = stateList->GetListModel()->m_selectedIndex;
				static_cast<AddressCityField *>(m_fields[3])->m_city.BindState(sel);
			}
		}
	}
	if (m_fields[3] != NULL) {
		if (m_fields[3]->m_kind == ADDR_FIELD_TEXT) {
			static_cast<AddressTextField *>(m_fields[3])->m_text.SetUtf8(info.state);
			m_status = m_fields[0]->IsEmpty() ? 2 : 1;
			m_error = 0;
		} else if (m_fields[3]->m_kind == ADDR_FIELD_LIST) {
			static_cast<AddressListFieldBase *>(m_fields[3])->SelectByCode(info.state);
		}
	}
	return 0;
}

void AddressModel::SetServerError(int32_t errorCode)
{
	m_status = (errorCode < 0) ? 1 : 0;
	if (errorCode == SIGNUP_ERR_NP_ADDRESS_INVALID ||
	    errorCode == SIGNUP_ERR_NP_NAME_INVALID ||
	    errorCode == SIGNUP_ERR_NP_ADDRESS_REJECTED)
		m_error = SIGNUP_ERR_NP_ADDRESS_INVALID;
	else
		m_error = 0;
}

/* ---- PostalCodeModel ---- */

PostalCodeModel::PostalCodeModel()
	: m_birthCode(6, 2),
	  m_postalCode(7, 2),
	  m_status(2),
	  m_error(0)
{
	if (g_postalCodeEnabled && g_signupRegion != NULL)
		SetFromBirthDate(g_signupRegion->m_birthDate);
	else
		m_status = 0;
}

void PostalCodeModel::SetFromBirthDate(const SignupBirthDateModel &birthDate)
{
	if (birthDate.m_status == 2)
		return;
	int32_t yy = const_cast<SignupYearField &>(birthDate.m_year).GetValue() % 100;
	int32_t mm = const_cast<SignupMonthField &>(birthDate.m_month).GetValue();
	int32_t dd = const_cast<SignupDayField &>(birthDate.m_day).GetValue();
	wchar_t buf[8];
	sce_paf_swprintf(buf, 7, L"%02d%02d%02d", yy, mm, dd);
	m_birthCode.SetWide(buf);
	if (m_status == 0)
		m_status = 1;
	m_error = 0;
}

int32_t PostalCodeModel::SetCode(const wchar_t *wide)
{
	m_postalCode.SetWide(wide);
	m_status = 2;
	m_error = 0;
	size_t len = static_cast<size_t>(m_postalCode.m_length);
	if (len == 0)
		return 0;
	if (len != 7) {
		m_error = SIGNUP_ERR_NP_POSTAL_CODE_INVALID;
		return SIGNUP_ERR_NP_POSTAL_CODE_INVALID;
	}
	for (size_t i = 0; i < 7; ++i) {
		wchar_t ch = wide[i];
		if (ch == L' ' || ch == 0x3000) {
			m_error = SIGNUP_ERR_NP_POSTAL_CODE_INVALID;
			return SIGNUP_ERR_NP_POSTAL_CODE_INVALID;
		}
	}
	m_status = 1;
	return 1;
}

paf::wstring PostalCodeModel::Format() const
{
	wchar_t buf[16];
	sce_paf_swprintf(buf, 15, L"%s-%s", m_birthCode.c_str(), m_postalCode.c_str());
	return paf::wstring(buf);
}

void PostalCodeModel::SetServerError(int32_t errorCode)
{
	m_status = (errorCode < 0) ? 1 : 0;
	m_error = (errorCode == SIGNUP_ERR_NP_POSTAL_CODE_INVALID)
		? SIGNUP_ERR_NP_POSTAL_CODE_INVALID : 0;
}

void PostalCodeModel::MarkDirtyIfValid()
{
	if (m_status == 0)
		m_status = 1;
}

/* ---- OptInModel ---- */

OptInModel::OptInModel()
	: m_status(1)
{
	m_entries[0].m_enabled = IsCurrentCountryCode("us");
	m_entries[1].m_enabled = false;
}

int32_t OptInModel::GetEntryCount()
{
	return (g_optInMode == 1) ? 1 : 2;
}

uint32_t OptInModel::GetSectionTitleRcoId()
{
	if (g_optInMode == 2)
		return RCO_MSG_OPTIN_SCEE;
	if (IsCurrentCountryCode("jp"))
		return RCO_MSG_OPTIN_JP;
	if (g_signupRegion != NULL && g_signupRegion->m_regionType == 2)
		return RCO_MSG_OPTIN_ALT;
	return RCO_MSG_OPTIN_DEFAULT;
}

uint32_t OptInModel::GetYesLabelRcoId(int32_t index)
{
	if (index == 0) {
		if (g_optInMode == 2)
			return RCO_MSG_OPTIN_YES_PSN_SCEE;
		if (IsCurrentCountryCode("jp"))
			return RCO_MSG_OPTIN_YES_PSN_JP;
		if (IsCurrentCountryCode("kr"))
			return RCO_MSG_OPTIN_YES_PSN_KR;
		if (IsCurrentCountryCode("us") || IsCurrentCountryCode("ca"))
			return RCO_MSG_OPTIN_YES_PSN_USCA;
		if (g_signupRegion != NULL && g_signupRegion->m_regionType == 2)
			return RCO_MSG_OPTIN_YES_PSN_ALT;
		return RCO_MSG_OPTIN_YES_PSN;
	}
	if (index == 1 && g_optInMode != 1) {
		if (g_optInMode == 2)
			return RCO_MSG_OPTIN_YES_PARTNER_SCEE;
		if (g_signupRegion != NULL && g_signupRegion->m_regionType == 2)
			return RCO_MSG_OPTIN_YES_PARTNER_ALT;
		return RCO_MSG_OPTIN_YES_PARTNER;
	}
	return 0;
}

uint32_t OptInModel::GetOptionTitleRcoId(int32_t index)
{
	if (index == 0) {
		if (g_optInMode == 2)
			return RCO_MSG_PSN_NOTIFY_SCEE;
		if (IsCurrentCountryCode("jp"))
			return RCO_MSG_PSN_NOTIFY_JP;
		if (IsCurrentCountryCode("kr"))
			return RCO_MSG_PSN_NOTIFY_KR;
		if (g_signupRegion != NULL && g_signupRegion->m_regionType == 2)
			return RCO_MSG_PSN_NOTIFY_ALT;
		return RCO_MSG_PSN_NOTIFY;
	}
	if (index == 1 && g_optInMode != 1) {
		if (g_optInMode == 2)
			return RCO_MSG_OTHER_NOTIFY_SCEE;
		if (g_signupRegion != NULL && g_signupRegion->m_regionType == 2)
			return RCO_MSG_OTHER_NOTIFY_ALT;
		return RCO_MSG_OTHER_NOTIFY;
	}
	return 0;
}

int32_t OptInModel::LoadFromCommerce(const void *rawInfo)
{
	const NpCommerceOptInInfo *info = static_cast<const NpCommerceOptInInfo *>(rawInfo);
	m_entries[0].m_enabled = (info->optIn0 == 2);
	m_entries[1].m_enabled = (info->optIn1 == 2);
	m_status = 1;
	return 0;
}

OptInEntry *OptInModel::GetEntry(int32_t index)
{
	if (index < 0 || index >= GetEntryCount())
		return NULL;
	return &m_entries[index];
}

int32_t OptInModel::GetSelectionValue(int32_t index) const
{
	if (index < 0 || index >= GetEntryCount())
		return 2;
	return m_entries[index].m_enabled ? 0 : 1;
}

const wchar_t *OptInModel::GetSelectionLabel(int32_t index) const
{
	if (index < 0 || index >= GetEntryCount())
		return NULL;
	uint32_t rcoId = m_entries[index].m_enabled
		? RCO_MSG_RECEIVE_NOTIFY : RCO_MSG_NOT_RECEIVE_NOTIFY;
	return SignupGetString(IDParam("", rcoId));
}

void OptInModel::SetEnabled(int32_t index, bool enabled)
{
	if (index < 0 || index >= GetEntryCount())
		return;
	m_entries[index].m_enabled = enabled;
	m_status = 1;
}

/* ---- Card types ---- */

void SignupCardTypesClear()
{
	s_cardTypes.clear();
}

static int32_t LoadCardTypesCommon(const void *rawList, bool billing)
{
	const NpCommerceCardTypeList *list = static_cast<const NpCommerceCardTypeList *>(rawList);
	SignupCardTypesClear();
	for (uint32_t i = 0; i < list->count; ++i) {
		NpCommerceCardTypeEntry raw;
		int32_t ret = billing
			? SceNpCommerce2_16FE6A6E(list, i, &raw)
			: SceNpCommerce2_5E7B03D8(list, i, &raw);
		if (ret < 0)
			return ret;

		SignupCardTypeEntry entry;
		entry.code = (raw.code != NULL) ? raw.code : "";
		paf::common::Utf8ToUtf16(raw.name, &entry.name);
		entry.image = (raw.image != NULL) ? raw.image : "";
		if (sce_paf_strcmp(raw.name, "Maestro") == 0 ||
		    sce_paf_strcmp(raw.name, "Solo") == 0)
			entry.securityType = 2;
		else
			entry.securityType = 1;
		s_cardTypes.push_back(entry);
	}
	return 0;
}

int32_t SignupCardTypesLoadBilling(const void *rawList)
{
	return LoadCardTypesCommon(rawList, true);
}

int32_t SignupCardTypesLoadReg(const void *rawList)
{
	return LoadCardTypesCommon(rawList, false);
}

int32_t CardTypeModel::GetCount()
{
	return static_cast<int32_t>(s_cardTypes.size());
}

const wchar_t *CardTypeModel::GetLabel(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return SignupGetString(IDParam("", RCO_MSG_VALUE_NONE));
	return s_cardTypes[index].name.c_str();
}

const char *CardTypeModel::GetCode(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return NULL;
	return s_cardTypes[index].code.c_str();
}

const char *CardTypeModel::GetImage(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return NULL;
	return s_cardTypes[index].image.c_str();
}

int32_t CardTypeModel::GetSecurityType(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return -1;
	return s_cardTypes[index].securityType;
}

/* ---- CardDateField ---- */

void CardDateField::SetField(int32_t fieldIndex, int32_t value)
{
	if (fieldIndex == 0)
		m_year.SetValue(value);
	else if (fieldIndex == 1)
		m_month.SetValue(value);
}

void CardDateField::CopyFrom(const CardDateField &src)
{
	m_year = src.m_year;
	m_month = src.m_month;
}

paf::wstring CardDateField::Format() const
{
	wchar_t buf[10];
	const wchar_t *m = const_cast<SignupMonthField &>(m_month).FormatValue(
		const_cast<SignupMonthField &>(m_month).GetValue());
	const wchar_t *y = const_cast<SignupYearField &>(m_year).FormatValue(
		const_cast<SignupYearField &>(m_year).GetValue());
	sce_paf_swprintf(buf, 10, L"%s / %s", m, y);
	return paf::wstring(buf);
}

/* ---- CreditCardModel ---- */

CreditCardModel::CreditCardModel()
	: m_cardType(),
	  m_holderName(32, 5),
	  m_number(20, 2),
	  m_expiry(SignupGetCurrentYearCached(), SignupGetCurrentYearCached() + 11),
	  m_start(SignupGetCurrentYearCached() - 11, SignupGetCurrentYearCached()),
	  m_cvv(4, 1),
	  m_issueNumber(4, 1),
	  m_status(2),
	  m_error(0)
{
}

void CreditCardModel::UpdateStatus()
{
	if (m_cardType.m_selectedIndex >= 0 &&
	    m_holderName.m_length != 0 &&
	    m_number.m_length != 0 &&
	    m_expiry.m_year.GetValue() >= 0 &&
	    m_expiry.m_month.GetValue() >= 0)
		m_status = 1;
	else
		m_status = 2;
	m_error = 0;
}

void CreditCardModel::SetTextField(int32_t fieldIndex, const wchar_t *wide)
{
	switch (fieldIndex) {
	case 1:
		m_holderName.SetWide(wide);
		break;
	case 2:
		m_number.SetWide(wide);
		break;
	case 4:
		m_cvv.SetWide(wide);
		break;
	case 6:
		m_issueNumber.SetWide(wide);
		break;
	default:
		break;
	}
	UpdateStatus();
}

void CreditCardModel::SetCardType(int32_t fieldIndex, int32_t index)
{
	(void)fieldIndex;
	m_cardType.SetSelectedIndex(index);
	UpdateStatus();
}

void CreditCardModel::SetDateField(int32_t fieldIndex, int32_t value)
{
	(void)fieldIndex;
	(void)value;
	UpdateStatus();
}

int32_t CreditCardModel::LoadFromCommerce(const void *rawInfo)
{
	NpCommerceCardInfo info;
	int32_t ret = SceNpCommerce2_AEB340A6(rawInfo, &info);
	if (ret < 0)
		return ret;

	paf::wstring tmp;
	paf::common::Utf8ToUtf16(info.cardTypeName, &tmp);
	if (tmp.size() != 0) {
		int32_t count = m_cardType.GetCount();
		for (int32_t i = 0; i < count; ++i) {
			if (sce_paf_wcscmp(m_cardType.GetLabel(i), tmp.c_str()) == 0) {
				m_cardType.SetSelectedIndex(i);
				break;
			}
		}
	}
	paf::common::Utf8ToUtf16(info.holderName, &tmp);
	SetTextField(1, tmp.c_str());
	paf::common::Utf8ToUtf16(info.expiry, &tmp);
	SetTextField(2, tmp.c_str());
	m_expiry.m_month.SetValue(0);
	m_expiry.m_year.SetValue(0);
	m_start.m_month.SetValue(0);
	m_start.m_year.SetValue(0);
	m_cvv.SetWide(NULL);
	m_issueNumber.SetWide(NULL);
	UpdateStatus();
	return 0;
}

void CreditCardModel::SetServerError(int32_t errorCode)
{
	m_status = (errorCode < 0) ? 1 : 0;
	if (errorCode == SIGNUP_ERR_NP_CARD_INVALID ||
	    errorCode == SIGNUP_ERR_NP_CARD_NUMBER_INVALID ||
	    errorCode == SIGNUP_ERR_NP_CARD_EXPIRED ||
	    errorCode == SIGNUP_ERR_NP_CARD_BILLING_INVALID)
		m_error = errorCode;
	else
		m_error = 0;
}

/* ---- BillingInfoModel ---- */

BillingInfoModel::BillingInfoModel()
	: m_card(),
	  m_address(),
	  m_useAddress(false)
{
	m_saveFlag.m_enabled = false;
}

void BillingInfoModel::Backup()
{
	if (m_card.m_status == 0)
		m_card.SetServerError(-1);
	if (m_address.m_status == 0)
		m_address.SetServerError(-1);
}

int32_t BillingInfoModel::LoadFromCommerce(const void *buf, uint32_t size)
{
	NpCommerceBillingInfo info;
	int32_t ret = SceNpCommerce2_23C047F1(&info, buf, size);
	if (ret < 0)
		return ret;
	m_useAddress = (info.saveFlag != 0);
	ret = SignupCardTypesLoadBilling(&info);
	if (ret < 0)
		return ret;
	ret = m_address.LoadFromBillingInfo(&info);
	return (ret < 0) ? ret : 0;
}

void BillingInfoModel::UpdateMissingErrors()
{
	if (m_card.m_status == 0)
		m_card.SetServerError(-1);
	if (m_address.m_status == 0)
		m_address.SetServerError(-1);
}

/* ---- SignupAccountModel ---- */

SignupAccountModel::SignupAccountModel()
	: m_onlineId(16, 4)
{
}

void SignupAccountModel::Backup()
{
}

int32_t SignupAccountModel::SetOnlineIdFromCommerce(const void *rawInfo)
{
	const NpCommerceOnlineIdInfo *info = static_cast<const NpCommerceOnlineIdInfo *>(rawInfo);
	m_onlineId.SetUtf8(info->onlineId);
	m_accountId = info->accountId;
	return 0;
}

int32_t SignupAccountModel::LoadCardTypes(const void *buf, uint32_t size)
{
	uint8_t ctx[128];
	int32_t ret = SceNpCommerce2_486D6DE3(ctx, buf, size);
	if (ret < 0)
		return ret;
	ret = SignupCardTypesLoadReg(ctx);
	if (ret < 0)
		return ret;
	ret = m_card.LoadFromCommerce(ctx);
	return (ret < 0) ? ret : 0;
}

bool SignupAccountModel::HasCredentials() const
{
	return m_login.m_loginId.m_length != 0 && m_login.m_password.m_length != 0;
}

bool SignupAccountModel::HasCardStatus() const
{
	return m_card.m_status != 2;
}

/* ---- SignupAuthModel ---- */

SignupAuthModel::SignupAuthModel()
{
}

SignupAuthModel::~SignupAuthModel()
{
}

/* ---- SignupAccountInfoModel ---- */

SignupAccountInfoModel::SignupAccountInfoModel(int32_t mode)
	: m_mode(mode),
	  m_accountId(0),
	  m_needsEmailVerify(false)
{
	if (mode == 1 && g_signupAccount != NULL) {
		m_credentials.SetSignInId(g_signupAccount->m_login.m_loginId.c_str());
		m_credentials.SetSignInIdError(0);
		m_credentials.SetPassword(g_signupAccount->m_login.m_password.c_str());
		m_credentials.SetConfirmPassword(g_signupAccount->m_login.m_password.c_str());
		m_credentials.SetPasswordError(0);
		if (g_signupAccount->m_onlineId.m_length != 0) {
			m_credentials.SetOnlineId(g_signupAccount->m_onlineId.c_str());
			m_credentials.SetOnlineIdError(0);
			m_mode = 2;
		}
		m_accountId = g_signupAccount->m_accountId;
	}
	BuildStepLists();
	UpdateSubSteps();
	m_name.SetWide(L"obsolete");
}

void SignupAccountInfoModel::Backup()
{
	if (m_credentials.m_onlineId.m_status == 0)
		m_credentials.SetOnlineIdError(-1);
	if (m_credentials.m_signInId.m_status == 0)
		m_credentials.SetSignInIdError(-1);
	if (m_credentials.m_password.m_status == 0)
		m_credentials.SetPasswordError(-1);
	if (m_name.m_status == 0)
		m_name.SetServerError(-1);
	if (m_fullName.m_status == 0)
		m_fullName.SetServerError(-1);
	if (m_gender.m_status == 0)
		m_gender.m_status = 1;
	if (m_address.m_status == 0)
		m_address.SetServerError(-1);
	if (g_postalCodeEnabled && m_postalCode.m_status == 0)
		m_postalCode.SetServerError(-1);
	if (m_optIn.m_status == 0)
		m_optIn.m_status = 1;
}

bool SignupAccountInfoModel::AreAllSet() const
{
	return m_credentials.AreAllSet() && m_name.m_list.m_selectedIndex >= 0 &&
	       m_name.m_name.m_length != 0 && m_fullName.m_first.m_length != 0 &&
	       m_fullName.m_last.m_length != 0 && !m_address.m_fields[0]->IsEmpty() &&
	       (!g_postalCodeEnabled || m_postalCode.m_postalCode.m_length != 0);
}

bool SignupAccountInfoModel::HasNoErrors() const
{
	return m_credentials.HasNoErrors() && m_name.m_status != 2 &&
	       m_fullName.m_status != 2 && m_address.m_status != 2 &&
	       m_postalCode.m_status != 2;
}

void SignupAccountInfoModel::BuildStepLists()
{
	if (m_mode == 0) {
		m_steps.push_back(5);
		m_steps.push_back(6);
		if (g_postalCodeEnabled)
			m_steps.push_back(3);
	}
	m_steps.push_back(7);
	if (m_mode == 0)
		m_steps.push_back(8);
	m_steps.push_back(9);
	if (g_signupRegion != NULL && g_signupRegion->m_genderPolicy != 1)
		m_steps.push_back(10);
}

void SignupAccountInfoModel::UpdateSubSteps()
{
	m_extraSteps.swap(m_steps);
	m_steps.clear();
	if (m_mode != 2)
		m_extraSteps.push_back(4);
	if (m_mode == 0) {
		m_extraSteps.push_back(2);
		m_extraSteps.push_back(1);
		m_extraSteps.push_back(0);
	}
}

int32_t SignupAccountInfoModel::LoadFlagsFromCommerce(const void *rawInfo)
{
	const NpCommerceOnlineIdInfo *info = static_cast<const NpCommerceOnlineIdInfo *>(rawInfo);
	m_accountId = info->accountId;
	return 0;
}

void SignupAccountInfoModel::SetServerErrors(int32_t errorCode)
{
	if (m_credentials.m_onlineId.m_status == 0)
		m_credentials.SetOnlineIdError(errorCode);
	if (m_credentials.m_signInId.m_status == 0)
		m_credentials.SetSignInIdError(errorCode);
	if (m_credentials.m_password.m_status == 0)
		m_credentials.SetPasswordError(errorCode);
	if (m_name.m_status == 0)
		m_name.SetServerError(errorCode);
	if (m_fullName.m_status == 0)
		m_fullName.SetServerError(errorCode);
	if (m_gender.m_status == 0)
		m_gender.m_status = (errorCode < 0) ? 1 : 0;
	if (m_address.m_status == 0)
		m_address.SetServerError(errorCode);
	if (g_postalCodeEnabled && m_postalCode.m_status == 0)
		m_postalCode.SetServerError(errorCode);
	if (m_optIn.m_status == 0)
		m_optIn.m_status = 1;
}

SignupAccountInfoModel *SignupAccountInfoModel::CreateSubAccount()
{
	if (g_signupAccountInfo == NULL)
		g_signupAccountInfo = new SignupAccountInfoModel(1);
	return g_signupAccountInfo;
}

void SignupAccountInfoModel::ApplyCommerceConfig(const void *rawInfo)
{
	const NpCommerceAccountConfig *cfg = static_cast<const NpCommerceAccountConfig *>(rawInfo);
	g_useJpNameOrder = (cfg->nameOrder == 2);
	int32_t fmt = (cfg->addressFormat >= 2 && cfg->addressFormat <= 8)
		? (cfg->addressFormat - 1) : 0;
	g_addressFormatIndex = fmt;
	g_postalInputMode = (cfg->postalInputMode == 1) ? 1 : 3;
	g_requirePostalCode = (cfg->flags & 0x10U) != 0;
	g_postalCodeEnabled = (cfg->flags & 0x01U) != 0 &&
		g_signupRegion != NULL && g_signupRegion->m_genderPolicy == 3;
	g_hideGender = (cfg->flags & 0x08U) == 0;
	if ((cfg->flags & 0x80U) != 0)
		g_optInMode = 1;
	else if (g_signupRegion != NULL && g_signupRegion->m_regionType == 1)
		g_optInMode = 2;
	else
		g_optInMode = 0;
}

/* ---- Module lifecycle ---- */

void SignupModelsTerm()
{
	delete g_signupAccountBackup;
	g_signupAccountBackup = NULL;
	delete g_signupAccount;
	g_signupAccount = NULL;
	delete g_signupBillingBackup;
	g_signupBillingBackup = NULL;
	delete g_signupBilling;
	g_signupBilling = NULL;
	delete g_signupAuthBackup;
	g_signupAuthBackup = NULL;
	delete g_signupAuth;
	g_signupAuth = NULL;
	delete g_signupAccountInfoBackup;
	g_signupAccountInfoBackup = NULL;
	delete g_signupAccountInfo;
	g_signupAccountInfo = NULL;
	delete g_signupRegionBackup;
	g_signupRegionBackup = NULL;
	delete g_signupRegion;
	g_signupRegion = NULL;

	SignupCardTypesClear();
	SignupSecQuestionsClear();
	SignupStateTableClear();
	SignupCountryTableClear();
}

void SignupModelsBackupAll()
{
	if (g_signupAccount != NULL) {
		delete g_signupAccountBackup;
		g_signupAccountBackup = NULL;
		g_signupAccount->Backup();
	}
	if (g_signupBilling != NULL) {
		delete g_signupBillingBackup;
		g_signupBillingBackup = NULL;
		g_signupBilling->Backup();
	}
	if (g_signupAuth != NULL) {
		delete g_signupAuthBackup;
		g_signupAuthBackup = NULL;
		g_signupAuth->Backup();
	}
	if (g_signupAccountInfo != NULL) {
		delete g_signupAccountInfoBackup;
		g_signupAccountInfoBackup = NULL;
		g_signupAccountInfo->Backup();
	}
	if (g_signupRegion != NULL) {
		delete g_signupRegionBackup;
		g_signupRegionBackup = NULL;
		g_signupRegion->Backup();
	}
}
