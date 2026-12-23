#include "quick_signup_task.h"
#include "quick_signup_model.h"
#include <kernel/regmgr.h>
#include <std/string.h>

extern "C" int32_t SceNpManager_ED12AF16(const char *signInId, const char *password,
					 const uint64_t *accountId, const char *onlineId);

SignupRegTask::SignupRegTask(Callback1<int32_t> *callback)
	: JobTask(QuickSignupGetJobQueue(), callback, "SceQuickSignupReg")
{
}

SignupRegTask::~SignupRegTask()
{
}

int32_t SignupPreferencesTask::Run()
{
	QuickSignupAccount *account = g_signupAccount;
	char country[3];
	char language[6];
	sce_paf_memset(country, 0, sizeof(country));
	sce_paf_memset(language, 0, sizeof(language));
	RegMgrKeyInfo keys[] = {
		{ sizeof(RegMgrKeyInfo), "country", 1, sizeof(country), { 0 } },
		{ sizeof(RegMgrKeyInfo), "lang", 1, sizeof(language), { 0 } }
	};
	keys[0].data = country;
	keys[1].data = language;
	int32_t result = sceRegMgrGetKeys("/CONFIG/NP", keys, 2);
	if (result < 0)
		return result;

	int format;
	result = sceRegMgrSystemParamGetInt(558966, &format);
	if (result < 0)
		return result;

	account->SetCountry(country);
	account->SetLanguage(language);
	SignupBirthDate date = account->m_birthDate;
	if (format == 1)
		date.m_dateFormat = 2;
	else if (format == 2)
		date.m_dateFormat = 1;
	else
		date.m_dateFormat = 0;
	account->m_birthDate.CopyFrom(date);
	return result;
}

int32_t SignupRegisterAccountTask::Run()
{
	char signInId[65];
	sce_paf_memset(signInId, 0, sizeof(signInId));
	sce_paf_strncpy(signInId, m_signInId.c_str(), 64);
	char password[33];
	sce_paf_memset(password, 0, sizeof(password));
	sce_paf_strncpy(password, m_password.c_str(), 30);
	char onlineId[17];
	sce_paf_memset(onlineId, 0, 16);
	sce_paf_strncpy(onlineId, m_onlineId.c_str(), 16);
	onlineId[16] = '\0';
	uint64_t accountId = m_accountId;
	return SceNpManager_ED12AF16(signInId, password, &accountId, onlineId);
}
