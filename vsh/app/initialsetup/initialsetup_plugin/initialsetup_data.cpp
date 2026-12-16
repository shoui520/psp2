/*
 * initialsetup_plugin's account and setup state singleton.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <std/new>
#include <std/string>
#include <common/char_encoding.h>
#include "initialsetup_plugin.h"

extern "C" int32_t SceNpManager_B24FC028(int32_t *state);

using namespace paf;

InitialSetupData::RequestContext::~RequestContext()
{
}

InitialSetupData::InitialSetupData()
{
	m_email.assign(NULL, 0);
	m_password.assign(NULL, 0);
	m_signedIn = false;
	m_accountType = 0;
	m_onlineId.assign(NULL, 0);
	m_firstName.assign(NULL, 0);
	m_lastName.assign(NULL, 0);
	m_regionCode.assign(NULL, 0);
	m_status = 0;
	m_region = 0;
	m_errorCode = -1;
	m_language = 0;
	m_country.assign(NULL, 0);
	m_birthYear = 0;
	m_birthMonth = 0;
	m_postalCode.assign(NULL, 0);
	m_gender = 0;
	m_errorMessage.assign(NULL, 0);
	m_networkConfigured = false;
}

InitialSetupData::~InitialSetupData()
{
}

InitialSetupData *InitialSetupData::Instance()
{
	static InitialSetupData s_instance;
	return &s_instance;
}

int32_t InitialSetupData::Init()
{
	NpAccountInitParam param;
	memset(&param, 0, sizeof(param));
	int32_t err = npAccountInit(&param);
	if (err == 0) {
		int32_t state = 0;
		err = SceNpManager_B24FC028(&state);
		m_signedIn = (state == 1);
	}
	return err;
}

int32_t InitialSetupData::Term()
{
	return npAccountTerm();
}

void InitialSetupData::Logout(NpAccountCallback callback, void *userdata)
{
	NpAccountLogoutParam param;
	param.reserved = 0;
	npAccountLogoutParamInit(&param, callback, userdata);
	npAccountLogout(&param);
}

void InitialSetupData::SignIn(NpAccountCallback callback, void *userdata)
{
	RequestContext *ctx = new RequestContext();
	if (ctx != NULL) {
		ctx->m_type = 0;
		ctx->m_owner = this;
		ctx->m_callback = callback;
		ctx->m_userdata = userdata;
	}
	NpAccountSigninParam param;
	param.reserved = 0;
	common::Utf16ToUtf8(m_email, &param.email);
	common::Utf16ToUtf8(m_password, &param.password);
	npAccountSigninParamInit(&param, OnAccountCallback, ctx);
	npAccountSignin(&param);
}

void InitialSetupData::SetEmail(const wstring &email)
{
	m_email = email;
}

void InitialSetupData::SetPassword(const wstring &password)
{
	m_password = password;
}

const wstring &InitialSetupData::GetEmail() const
{
	return m_email;
}

const wstring &InitialSetupData::GetPassword() const
{
	return m_password;
}

bool InitialSetupData::IsSignedIn() const
{
	return m_signedIn;
}

int32_t InitialSetupData::ClearInitializeBit()
{
	int32_t flag = getInitializeFlag();
	setInitializeFlag(flag & ~2);
	return 0;
}

void InitialSetupData::SetNetworkConfigured(bool configured)
{
	m_networkConfigured = configured;
}

bool InitialSetupData::IsNetworkConfigured() const
{
	return m_networkConfigured;
}

void InitialSetupData::CreateAccount(NpAccountCallback callback, void *userdata)
{
	RequestContext *ctx = new RequestContext();
	if (ctx != NULL) {
		ctx->m_owner = this;
		ctx->m_callback = callback;
		ctx->m_userdata = userdata;
		ctx->m_type = 1;
	}
	NpAccountCreateParam param;
	param.region = m_region;
	param.language = m_language;
	param.birthYear = m_birthYear;
	param.birthMonth = m_birthMonth;
	param.flags = 0;
	common::Utf16ToUtf8(m_postalCode, &param.postalCode);
	common::Utf16ToUtf8(m_country, &param.country);
	npAccountCreateParamInit(&param, OnAccountCallback, ctx);
	npAccountCreate(&param);
}

void InitialSetupData::CreateSubAccount(NpAccountCallback callback, void *userdata)
{
	RequestContext *ctx = new RequestContext();
	if (ctx != NULL) {
		ctx->m_owner = this;
		ctx->m_callback = callback;
		ctx->m_userdata = userdata;
		ctx->m_type = 2;
	}
	NpAccountLogoutParam param;
	param.reserved = 0;
	npAccountSubAccountParamInit(&param, OnAccountCallback, ctx);
	npAccountSubAccount(&param);
}

void InitialSetupData::SetRegionInfo(int32_t region, int32_t language)
{
	m_region = region;
	m_language = language;
}

void InitialSetupData::SetBirthDate(int32_t year, int32_t month)
{
	m_birthYear = year;
	m_birthMonth = month;
}

void InitialSetupData::SetCountry(const wstring &country)
{
	m_country = country;
}

void InitialSetupData::SetPostalCode(const wstring &postalCode)
{
	m_postalCode = postalCode;
}

void InitialSetupData::SetGender(const int32_t *gender)
{
	m_gender = *gender;
}

void InitialSetupData::GetRegionInfo(int32_t *region, int32_t *language) const
{
	if (region != NULL)
		*region = m_region;
	if (language != NULL)
		*language = m_language;
}

void InitialSetupData::GetBirthDate(int32_t *year, int32_t *month) const
{
	if (year != NULL)
		*year = m_birthYear;
	if (month != NULL)
		*month = m_birthMonth;
}

int32_t *InitialSetupData::GetAccountTypePtr()
{
	return &m_accountType;
}

wstring *InitialSetupData::GetOnlineIdPtr()
{
	return &m_onlineId;
}

wstring *InitialSetupData::GetFirstNamePtr()
{
	return &m_firstName;
}

wstring *InitialSetupData::GetLastNamePtr()
{
	return &m_lastName;
}

string *InitialSetupData::GetRegionCodePtr()
{
	return &m_regionCode;
}

int32_t InitialSetupData::GetErrorCode() const
{
	return m_errorCode;
}

int32_t InitialSetupData::GetStatus() const
{
	return m_status;
}

int32_t *InitialSetupData::GetGenderPtr()
{
	return &m_gender;
}

void InitialSetupData::UpdateAccount(NpAccountCallback callback, void *userdata)
{
	RequestContext *ctx = new RequestContext();
	if (ctx != NULL) {
		ctx->m_owner = this;
		ctx->m_callback = callback;
		ctx->m_userdata = userdata;
		ctx->m_type = 3;
	}
	NpAccountLogoutParam param;
	param.reserved = 0;
	npAccountUpdateParamInit(&param, OnAccountCallback, ctx);
	npAccountUpdate(&param);
}

string *InitialSetupData::GetErrorMessagePtr()
{
	return &m_errorMessage;
}

void InitialSetupData::OnSignInComplete(int32_t result, RequestContext *ctx)
{
	int32_t err = result;
	if (result == 0) {
		m_signedIn = true;
	} else if (result == -8) {
		NpAccountErrorInfo info;
		int32_t getErr = npAccountGetErrorInfo(&info);
		if (getErr == 0) {
			m_errorMessage = info.message;
			m_errorCode = info.code;
		} else {
			m_errorMessage.assign(NULL, 0);
			m_errorCode = -1;
		}
		if (getErr != 0)
			err = getErr;
	}
	if (ctx != NULL && ctx->m_callback != NULL)
		ctx->m_callback(err, ctx->m_userdata);
}

void InitialSetupData::OnAccountCallback(int32_t result, void *userdata)
{
	RequestContext *ctx = static_cast<RequestContext *>(userdata);
	if (ctx == NULL)
		return;
	if (ctx->m_owner != NULL) {
		switch (ctx->m_type) {
		case 0:
			ctx->m_owner->OnSignInComplete(result, ctx);
			break;
		case 1:
			if (result == 0)
				ctx->m_owner->m_signedIn = true;
			if (ctx->m_callback != NULL)
				ctx->m_callback(result, ctx->m_userdata);
			break;
		case 2:
			if (result == 0)
				ctx->m_owner->m_signedIn = true;
			if (ctx->m_callback != NULL)
				ctx->m_callback(result, ctx->m_userdata);
			break;
		case 3:
			if (ctx->m_callback != NULL)
				ctx->m_callback(result, ctx->m_userdata);
			break;
		default:
			break;
		}
	}
	delete ctx;
}
