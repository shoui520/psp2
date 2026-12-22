/*
 * SceSettings psn_settings_plugin — PSN account manager, locale sync,
 * FriendListPrivacy / ActivityPrivacy / TrophyPrivacy / MessageFilter jobs
 * (0x810655c4..0x8106ec4c CEX).
 */
#include "psn_settings_internal.h"

namespace {

struct PsnAccountData {
	SceUInt16 countryCode16;
	SceInt32 sessionVersion;
	bool hasGlobalXml;
	bool hasAvatarXml;
	bool hasEmailVerifyXml;
	bool loaded;
	SceInt32 currencyCount;
	SceInt32 subaccountCount;
	SceInt32 extraCount;
	char countryStr[4];
	char langStr[8];
	SceInt32 accountType;
	wchar_t onlineId[64];
	paf::wstring accountName;

	PsnAccountData()
		: countryCode16(0x7F7Fu), sessionVersion(0), hasGlobalXml(false), hasAvatarXml(false),
		  hasEmailVerifyXml(false), loaded(false),
		  currencyCount(0), subaccountCount(0), extraCount(0),
		  accountType(0)
	{
		sce_paf_memset(countryStr, 0, sizeof(countryStr));
		sce_paf_memset(langStr, 0, sizeof(langStr));
		sce_paf_memset(onlineId, 0, sizeof(onlineId));
	}
};

static paf::Plugin *s_plugin = NULL;
static PsnAccountData *s_accountData = NULL;
static PsnHttpClient *s_httpClient = NULL;
static paf::thread::Semaphore *s_jobSema = NULL;
static SceInt32 s_initResult = 0;
static SceInt32 s_hasSubaccount = 0;
static SceInt32 s_npAuthReqId = -1;
static SceInt32 s_accountLocale = -1;
static Locale s_savedFwLocale = static_cast<Locale>(0);
static Locale s_savedCommonLocale = static_cast<Locale>(0);
static Locale s_savedMainLocale = static_cast<Locale>(0);
static bool s_isPsnSettingsEntry = false;
static bool s_isSignedIn = false;
static bool s_hasAccount = false;
static bool s_chatRestricted = false;
static bool s_isInitialized = false;
static bool s_isNpDebugEnv = false;
static SceInt32 s_signinError = 0;
static SceInt32 s_commerceStatus = 0;
static wchar_t s_onlineIdBuf[17];
static char s_signinIdBuf[128];

static const char *const kNpLanguageCodes[20] = {
	"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko",
	"zh-t", "zh-s", "fi", "sv", "da", "no", "pl", "pt-b", "en-g", "tr"
};

static SceInt32 resolvePsnLocale(const char *langStr, SceUInt16 countryCode)
{
	(void)countryCode;
	if (langStr == NULL)
		return -1;
	for (SceInt32 i = 0; i < 20; ++i) {
		if (sce_paf_strcmp(langStr, kNpLanguageCodes[i]) == 0)
			return i;
	}
	return -1;
}

static void onMainThreadUpdate(void *)
{
}

} /* anonymous namespace */

void psnAccountManagerInit(paf::Plugin *plugin)
{
	s_plugin = plugin;
	s_accountData = NULL;

	paf::string arg = plugin->GetArg("arg", NULL);
	if (arg == "psn_settings")
		s_isPsnSettingsEntry = true;

	psnNetCtlInit();
	s_initResult = psnNetCtlGetInitResult();
	if (s_initResult != 0)
		return;

	s_httpClient = new PsnHttpClient(GetGlobalHeapAllocator(), NULL);
	s_jobSema = new paf::thread::Semaphore("SceVshSettingsPsnAccountManagerJob", 1, 1, 0);

	s_initResult = sceRegMgrGetKeyInt("/CONFIG/NP", "has_subaccount", &s_hasSubaccount);
	if (s_initResult < 0)
		return;

	psnCommerce2Init();
	s_initResult = sceNpAuthInit();
	if (s_initResult < 0)
		return;

	psnHttpXmlInit();
	paf::common::MainThreadCallList::Register(onMainThreadUpdate, NULL);

	s_onlineIdBuf[0] = L'\0';
	SceUInt8 npInfo[256];
	sce_paf_memset(npInfo, 0, sizeof(npInfo));
	if (SceNpManager_E45E4003(npInfo) == 0) {
		paf::common::EncodedString encBuf;
		ScePafMisc_C11CB5E4(&encBuf, reinterpret_cast<const char *>(npInfo), 1);
		const wchar_t *wstr = ScePafMisc_53948F03(&encBuf);
		if (wstr != NULL)
			sce_paf_wcsncpy(s_onlineIdBuf, wstr, 16);
		s_onlineIdBuf[16] = L'\0';
		ScePafMisc_B45A7521(&encBuf);
		sce_paf_strlcpy(s_signinIdBuf, reinterpret_cast<const char *>(npInfo + 20), sizeof(s_signinIdBuf));
	}

	SceInt32 signState = 0;
	s_isSignedIn = (SceNpManager_B24FC028(&signState) == 0 && signState != 0);
	s_hasAccount = s_isSignedIn && (SceNpManager_A775A452(0) != 0);
	if (s_hasAccount) {
		s_signinError = 0;
		SceInt32 chatFlag = 0;
		s_chatRestricted = (sceNpManagerGetChatRestrictionFlag(&chatFlag) >= 0 && chatFlag != 0);
	} else {
		s_signinError = SceNpManager_4E94274C();
	}
	s_isInitialized = true;
	s_isNpDebugEnv = (SceNpCommon_F585C86C() != 0);
}

void psnAccountManagerRefreshLocale(void)
{
	if (!s_hasAccount)
		return;

	SceNpCountryCode country;
	SceInt32 langCode = 0;
	char langBuf[8];
	sce_paf_memset(&country, 0, sizeof(country));
	sce_paf_memset(langBuf, 0, sizeof(langBuf));

	if (sceNpManagerGetAccountRegion(&country, &langCode) == 0) {
		const char *code = (static_cast<SceUInt32>(langCode) < 20u) ? kNpLanguageCodes[langCode] : NULL;
		if (code != NULL)
			sce_paf_strncpy(langBuf, code, 6);
	} else {
		RegMgrKeyInfo keys[2];
		sce_paf_memset(keys, 0, sizeof(keys));
		keys[0].size = sizeof(RegMgrKeyInfo);
		keys[0].name = "country";
		keys[0].type = 1;
		keys[0].valueSize = 3;
		keys[0].data = &country;
		keys[1].size = sizeof(RegMgrKeyInfo);
		keys[1].name = "lang";
		keys[1].type = 1;
		keys[1].valueSize = 6;
		keys[1].data = langBuf;
		if (sceRegMgrGetKeys("/CONFIG/NP", keys, 2) < 0)
			return;
	}

	SceUInt16 cc16 = 0x7F7Fu;
	if (country.data[0] != 0 && country.data[1] != 0)
		cc16 = static_cast<SceUInt16>(((static_cast<SceUInt16>(country.data[0]) << 8) | static_cast<SceUInt8>(country.data[1])) | 0x2020u);

	s_accountLocale = resolvePsnLocale(langBuf, cc16);
	Locale loc = (s_accountLocale == -1) ? s_savedFwLocale : static_cast<Locale>(s_accountLocale);
	if (s_plugin != NULL)
		s_plugin->SetLocale(loc);
	paf::Framework *fw = paf::Framework::Instance();
	if (fw != NULL) {
		fw->SetLocale(loc);
		if (fw->GetCommonResourceLocale() != loc)
			fw->SetCommonResourceLocale(loc);
	}
	paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
	if (mainPlugin != NULL)
		mainPlugin->SetLocale(loc);
}

void psnAccountManagerStart(void)
{
	if (s_initResult < 0)
		return;
	paf::Framework *fw = paf::Framework::Instance();
	if (fw != NULL) {
		s_savedCommonLocale = static_cast<Locale>(fw->GetCommonResourceLocale());
		s_savedFwLocale = s_savedCommonLocale;
	}
	psnAccountManagerRefreshLocale();
}

void psnAccountManagerStop(void)
{
	psnHttpXmlAbort();
	if (s_npAuthReqId >= 0)
		sceNpAuthAbortRequest(s_npAuthReqId);
	psnCommerce2Abort();
}

void psnAccountManagerExit(void)
{
	delete s_accountData;
	s_accountData = NULL;
	if (s_jobSema != NULL) {
		s_jobSema->Acquire();
		delete s_jobSema;
		s_jobSema = NULL;
	}
	paf::common::MainThreadCallList::Unregister(onMainThreadUpdate, NULL);
	if (s_npAuthReqId >= 0) {
		sceNpAuthDestroyRequest(s_npAuthReqId);
		s_npAuthReqId = -1;
	}
	psnHttpXmlTerm();
	sceNpAuthTerm();
	psnCommerce2Term();
	delete s_httpClient;
	s_httpClient = NULL;
	psnNetCtlTerm();

	paf::Framework *fw = paf::Framework::Instance();
	if (fw != NULL) {
		fw->SetLocale(s_savedFwLocale);
		fw->SetCommonResourceLocale(s_savedCommonLocale);
	}
	paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
	if (mainPlugin != NULL)
		mainPlugin->SetLocale(s_savedMainLocale);
}

SceInt32 psnAccountManagerGetInitResult(void)
{
	return s_initResult;
}

bool psnAccountManagerIsBusy(void)
{
	return psnHttpXmlIsBusy() || psnCommerce2IsBusy();
}

bool psnAccountManagerIsSignedIn(void)
{
	return s_hasAccount;
}

bool psnAccountManagerIsSessionError(SceInt32 err)
{
	return err == static_cast<SceInt32>(0x80551005u) ||
	       err == static_cast<SceInt32>(0x80550F95u) ||
	       err == static_cast<SceInt32>(0x80550F91u);
}

bool psnAccountManagerHasSubaccount(void)
{
	return s_hasSubaccount != 0;
}

SceInt32 psnAccountManagerGetLocale(void)
{
	return s_accountLocale;
}

SceInt32 psnAccountManagerGetAccountType(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return s_accountData->accountType;
	return 0;
}

bool psnAccountManagerIsMasterAccount(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return s_accountData->accountType == 1;
	return true;
}

SceInt32 psnAccountManagerGetSubaccountCount(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return s_accountData->subaccountCount;
	return 0;
}
