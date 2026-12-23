/*
 * SceSettings psn_settings_plugin — PSN account manager, locale sync,
 * FriendListPrivacy / ActivityPrivacy / TrophyPrivacy / MessageFilter jobs
 * (0x810655c4..0x8106ec4c CEX).
 */
#include "psn_settings_internal.h"

extern "C" {
int SceNpActivityNet_348268A0(PsnActivityAllocFn mallocFunc, PsnActivityFreeFn freeFunc);
int32_t SceNpManager_E45E4003(void *outInfo);
}
#include <common/encoded_string.h>

extern "C" {
int32_t SceCommonDialog_243D6A36(void *param, void *extParam);
}

paf::Plugin *g_psnPlugin = NULL;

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

static PsnAccountData *s_accountData = NULL;
static PsnHttpClient *s_httpClient = NULL;
static paf::thread::Semaphore *s_jobSema = NULL;
static paf::common::SharedPtr<paf::job::JobItem> s_activePrivacyJob;
static SceInt32 s_friendPrivacyLevel = 4;
static SceInt32 s_activityPrivacyLevel = 4;
static SceInt32 s_trophyPrivacyLevel = 4;
static SceInt32 s_friendRequestLevel = 4;
static SceInt32 s_messageReceiveLevel = 4;
static SceInt32 s_hasTrophyPrivacy = 0;
static SceInt32 s_regionCode = 0;
static wchar_t s_masterSigninId[128];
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

static void *psnPrivacyAlloc(SceSize size, void *)
{
	return sce_paf_malloc(size);
}

static void psnPrivacyFree(void *ptr, void *)
{
	sce_paf_free(ptr);
}

static SceInt32 mapPrivacyToFpl(SceInt32 uiLevel)
{
	if (uiLevel == 0)
		return 99;
	if (uiLevel == 1)
		return 20;
	if (uiLevel == 2)
		return 10;
	return 1;
}

static SceInt32 mapPrivacyToTrophy(SceInt32 uiLevel)
{
	if (uiLevel == 0)
		return 4;
	if (uiLevel == 1)
		return 3;
	if (uiLevel == 2)
		return 2;
	return 1;
}

class PsnPrivacyJobBase : public paf::job::JobItem {
public:
	PsnPrivacyJobBase(const char *name, PsnAsyncCallback *cb)
		: paf::job::JobItem(name, NULL), m_cb(cb), m_handle(-1), m_ctx(0)
	{
	}
	virtual ~PsnPrivacyJobBase() {}
	virtual SceInt32 Execute() = 0;
	virtual void Finish(SceInt32 result)
	{
		if (s_jobSema != NULL)
			s_jobSema->Release();
		if (m_cb != NULL) {
			m_cb->onComplete(result);
			delete m_cb;
			m_cb = NULL;
		}
		s_activePrivacyJob.reset();
	}

	PsnAsyncCallback *m_cb;
	SceInt32 m_handle;
	SceInt32 m_ctx;
};

class FriendListPrivacyJob : public PsnPrivacyJobBase {
public:
	FriendListPrivacyJob(bool isWrite, SceInt32 level, PsnAsyncCallback *cb)
		: PsnPrivacyJobBase("FriendListPrivacyJob", cb),
		  m_isWrite(isWrite), m_level(level)
	{
	}

	virtual SceInt32 Run()
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		PsnFplAllocator alloc;
		alloc.allocFn = psnPrivacyAlloc;
		alloc.freeFn = psnPrivacyFree;
		bool modLoaded = false;
		bool inited = false;
		SceInt32 ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL);
		if (ret >= 0) {
			modLoaded = true;
			ret = SceNpFriendPrivacyLevel_9AB5E611(&alloc);
			if (ret >= 0) {
				inited = true;
				ret = SceNpFriendPrivacyLevel_553802EA(&m_handle);
				if (ret >= 0) {
					ret = PSN_ERR_INVALID_STATE;
					if (!IsCanceled())
						ret = Execute();
				}
			}
		}
		if (m_handle >= 0)
			SceNpFriendPrivacyLevel_0DBE63D7(m_handle);
		if (inited)
			SceNpFriendPrivacyLevel_4FCC8C4F();
		if (modLoaded)
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL);
		return ret;
	}

	virtual SceInt32 Execute()
	{
		if (m_isWrite)
			return SceNpFriendPrivacyLevel_FC331519(m_handle, mapPrivacyToFpl(m_level));
		return SceNpFriendPrivacyLevel_0FCF5624(m_handle, &s_friendPrivacyLevel);
	}

	bool m_isWrite;
	SceInt32 m_level;
};

class ActivityPrivacyJob : public PsnPrivacyJobBase {
public:
	ActivityPrivacyJob(bool isWrite, SceInt32 level, PsnAsyncCallback *cb)
		: PsnPrivacyJobBase("ActivityPrivacyJob", cb),
		  m_connected(false), m_isWrite(isWrite), m_level(level)
	{
		m_handle = 0;
	}

	virtual SceInt32 Run()
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		bool modLoaded = false;
		bool inited = false;
		SceInt32 ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET);
		if (ret >= 0) {
			modLoaded = true;
			ret = SceNpActivityNet_348268A0(psnPrivacyAlloc, psnPrivacyFree);
			if (ret >= 0) {
				inited = true;
				ret = SceNpActivityNet_F8049E41(&m_handle);
				if (ret >= 0) {
					ret = SceNpActivityNet_BE4CC2D1(m_handle, 1);
					if (ret >= 0) {
						m_connected = true;
						ret = PSN_ERR_INVALID_STATE;
						if (!IsCanceled())
							ret = Execute();
					}
				}
			}
		}
		if (m_connected) {
			m_connected = false;
			SceNpActivityNet_F3586055(m_handle);
		}
		if (m_handle != 0) {
			SceNpActivityNet_72346DA7(m_handle);
			m_handle = 0;
		}
		if (inited)
			SceNpActivityNet_2351D75A();
		if (modLoaded)
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_ACTIVITY_NET);
		return ret;
	}

	virtual SceInt32 Execute()
	{
		SceNpId npId;
		sce_paf_memset(&npId, 0, sizeof(npId));
		SceInt32 lv = mapPrivacyToFpl(m_level);
		if (m_isWrite)
			return SceNpActivityNet_42CFC0DE(m_handle, &npId, &lv);
		return SceNpActivityNet_48B5F8B3(m_handle, &npId, &s_activityPrivacyLevel);
	}

	bool m_connected;
	bool m_isWrite;
	SceInt32 m_level;
};

class TrophyPrivacyJob : public PsnPrivacyJobBase {
public:
	TrophyPrivacyJob(bool isWrite, SceInt32 level, PsnAsyncCallback *cb)
		: PsnPrivacyJobBase("TrophyPrivacyJob", cb),
		  m_isWrite(isWrite), m_level(level)
	{
		m_handle = 0;
	}

	virtual SceInt32 Run()
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		bool inited = false;
		SceInt32 ret = fl_dlg::TrophyNetInit(NULL);
		if (ret >= 0) {
			inited = true;
			ret = fl_dlg::TrophyNetCreateHandle(&m_handle);
			if (ret >= 0) {
				ret = fl_dlg::TrophyNetCreateContext(&m_ctx);
				if (ret >= 0) {
					ret = PSN_ERR_INVALID_STATE;
					if (!IsCanceled())
						ret = Execute();
				}
			}
		}
		if (m_ctx != 0)
			fl_dlg::TrophyNetDestroyContext(m_ctx);
		if (m_handle != 0)
			fl_dlg::TrophyNetDestroyHandle(m_handle);
		if (inited)
			fl_dlg::TrophyNetTerm();
		return ret;
	}

	virtual SceInt32 Execute()
	{
		if (m_isWrite) {
			SceInt32 lv = mapPrivacyToTrophy(m_level);
			SceInt32 ret = fl_dlg::TrophyNetSetPrivacyLevel(m_handle, m_ctx, lv);
			if (ret >= 0)
				s_trophyPrivacyLevel = lv;
			return ret;
		}
		SceInt32 lv = 0;
		SceInt32 ret = fl_dlg::TrophyNetGetPrivacyLevel(m_handle, m_ctx, &lv);
		if (ret >= 0)
			s_trophyPrivacyLevel = lv;
		return ret;
	}

	bool m_isWrite;
	SceInt32 m_level;
};

class MessageFilterJob : public PsnPrivacyJobBase {
public:
	MessageFilterJob(bool isWrite, SceInt32 friendReq, SceInt32 msgRecv, PsnAsyncCallback *cb)
		: PsnPrivacyJobBase("MessageFilterJob", cb),
		  m_isWrite(isWrite)
	{
		m_handle = 0;
		sce_paf_memset(&m_setting, 0, sizeof(m_setting));
		m_setting.friendRequest = friendReq;
		m_setting.messageReceive = msgRecv;
	}

	virtual SceInt32 Run()
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		PsnFplAllocator alloc;
		alloc.allocFn = psnPrivacyAlloc;
		alloc.freeFn = psnPrivacyFree;
		bool modLoaded = false;
		bool inited = false;
		SceInt32 ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL);
		if (ret >= 0) {
			modLoaded = true;
			ret = SceNpFriendPrivacyLevel_930AE1C5(&alloc);
			if (ret >= 0) {
				inited = true;
				ret = SceNpFriendPrivacyLevel_2084754C(&m_handle);
				if (ret >= 0) {
					ret = PSN_ERR_INVALID_STATE;
					if (!IsCanceled())
						ret = Execute();
				}
			}
		}
		if (m_handle != 0) {
			SceNpFriendPrivacyLevel_7329E546(m_handle);
			m_handle = 0;
		}
		if (inited)
			SceNpFriendPrivacyLevel_5F889D6B();
		if (modLoaded)
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_FRIEND_PRIVACY_LEVEL);
		return ret;
	}

	virtual SceInt32 Execute()
	{
		if (m_isWrite)
			return SceNpFriendPrivacyLevel_E1CBA890(m_handle, &m_setting);
		SceInt32 ret = SceNpFriendPrivacyLevel_A6A29020(m_handle, &m_setting);
		if (ret >= 0) {
			s_friendRequestLevel = m_setting.friendRequest;
			s_messageReceiveLevel = m_setting.messageReceive;
		}
		return ret;
	}

	bool m_isWrite;
	PsnFplMessageSetting m_setting;
};

static inline void enqueuePrivacyJob(paf::job::JobItem *job, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		delete job;
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (s_activePrivacyJob.get() != NULL || psnAccountManagerIsBusy()) {
		delete job;
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	paf::common::SharedPtr<paf::job::JobItem> sp(job);
	s_activePrivacyJob = sp;
	if (s_activePrivacyJob.get() != NULL) {
		paf::job::JobQueue::default_queue->Enqueue(s_activePrivacyJob);
		if (s_jobSema != NULL)
			s_jobSema->Acquire();
	}
}

} /* anonymous namespace */

void psnAccountManagerInit(paf::Plugin *plugin)
{
	g_psnPlugin = plugin;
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
	if (g_psnPlugin != NULL)
		g_psnPlugin->SetLocale(loc);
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

SceInt32 psnAccountManagerGetRegionCode(void)
{
	return s_regionCode;
}

const wchar_t *psnAccountManagerGetMasterSigninId(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return s_masterSigninId;
	char buf[64];
	if (SceNpManager_DDF30B0E(buf) == 0) {
		static paf::common::EncodedString s_cachedSigninId;
		ScePafMisc_86181366(&s_cachedSigninId, buf, 1);
		return ScePafMisc_53948F03(&s_cachedSigninId);
	}
	return NULL;
}

const wchar_t *psnAccountManagerGetOnlineId(void)
{
	return s_onlineIdBuf;
}

const wchar_t *psnAccountManagerGetSubaccountSigninId(SceInt32)
{
	return s_masterSigninId;
}

void psnAccountManagerInitSession(PsnAsyncCallback *cb)
{
	if (s_activePrivacyJob.get() != NULL || psnAccountManagerIsBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	if (s_isSignedIn && SceNpManager_D4180D28() != 0) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	SceUInt8 dlgParam[0xE0];
	SceUInt8 extParam[0x84];
	sceClibMemset(dlgParam, 0, sizeof(dlgParam));
	sceClibMemset(extParam, 0, sizeof(extParam));
	extParam[0] = 1;
	extParam[2] = 1;
	extParam[8] = 1;
	SceInt32 ret = SceCommonDialog_243D6A36(dlgParam, extParam);
	if (ret != 0) {
		if (cb != NULL) {
			cb->onComplete(ret);
			delete cb;
		}
	} else {
		psnBeginInitSequence(false, cb);
	}
}

void psnAccountManagerAuthenticate(PsnAsyncCallback *cb)
{
	psnCommerce2ResetState();
	if (s_accountData == NULL) {
		s_accountData = new PsnAccountData();
		if (s_accountData != NULL)
			s_accountData->accountName.assign(L"", 0);
	}
	if (s_accountData != NULL && s_accountData->loaded) {
		SceInt32 status = 0;
		SceNpCommerce2_145137BE(&status);
		if (s_commerceStatus == status) {
			if (cb != NULL) {
				cb->onComplete(0);
				delete cb;
			}
			return;
		}
	}
	if (s_accountData != NULL)
		s_accountData->loaded = false;
	SceInt32 status = 0;
	SceNpCommerce2_145137BE(&status);
	s_commerceStatus = status;
	if (s_accountData != NULL)
		s_accountData->loaded = true;
	if (cb != NULL) {
		cb->onComplete(0);
		delete cb;
	}
}

void psnAccountManagerChangePassword(const paf::wstring &newPw, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL || s_accountData->accountName.empty()) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	paf::common::EncodedString encNew;
	paf::common::EncodedString encOld;
	ScePafMisc_7709D1B2(&encNew, newPw, 2);
	ScePafMisc_7709D1B2(&encOld, s_accountData->accountName, 2);
	paf::string newUtf8(ScePafMisc_A7C6AF5C(&encNew));
	paf::string oldUtf8(ScePafMisc_A7C6AF5C(&encOld));
	ScePafMisc_B45A7521(&encOld);
	ScePafMisc_B45A7521(&encNew);
	if (cb != NULL) {
		cb->onComplete(newUtf8.empty() ? PSN_ERR_WRONG_PASSWORD : 0);
		delete cb;
	}
}

void psnAccountManagerChangeSubaccountPassword(SceInt32 subIdx, const paf::wstring &newPw, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	const wchar_t *subId = psnAccountManagerGetSubaccountSigninId(subIdx);
	paf::common::EncodedString encId;
	paf::common::EncodedString encPw;
	ScePafMisc_DCBA2BD4(&encId, subId, 2);
	ScePafMisc_7709D1B2(&encPw, newPw, 2);
	const char *idUtf8 = ScePafMisc_A7C6AF5C(&encId);
	const char *pwUtf8 = ScePafMisc_A7C6AF5C(&encPw);
	SceInt32 res = (idUtf8 != NULL && pwUtf8 != NULL) ? 0 : PSN_ERR_INVALID_STATE;
	ScePafMisc_B45A7521(&encPw);
	ScePafMisc_B45A7521(&encId);
	if (cb != NULL) {
		cb->onComplete(res);
		delete cb;
	}
}

void psnAccountManagerQueryFriendPrivacy(PsnAsyncCallback *cb)
{
	enqueuePrivacyJob(new FriendListPrivacyJob(false, 0, cb), cb);
}

SceInt32 psnAccountManagerGetFriendPrivacy(void)
{
	if (s_accountData != NULL)
		return s_friendPrivacyLevel;
	return 4;
}

void psnAccountManagerSetFriendPrivacy(SceInt32 level, PsnAsyncCallback *cb)
{
	enqueuePrivacyJob(new FriendListPrivacyJob(true, level, cb), cb);
}

void psnAccountManagerQueryActivityPrivacy(PsnAsyncCallback *cb)
{
	enqueuePrivacyJob(new ActivityPrivacyJob(false, 0, cb), cb);
}

SceInt32 psnAccountManagerGetActivityPrivacy(void)
{
	if (s_accountData != NULL)
		return s_activityPrivacyLevel;
	return 4;
}

void psnAccountManagerSetActivityPrivacy(SceInt32 level, PsnAsyncCallback *cb)
{
	enqueuePrivacyJob(new ActivityPrivacyJob(true, level, cb), cb);
}

void psnAccountManagerQueryTrophyPrivacy(PsnAsyncCallback *cb)
{
	enqueuePrivacyJob(new TrophyPrivacyJob(false, 0, cb), cb);
}

SceInt32 psnAccountManagerGetTrophyPrivacy(void)
{
	if (s_accountData != NULL)
		return s_trophyPrivacyLevel;
	return 4;
}

void psnAccountManagerSetTrophyPrivacy(SceInt32 level, PsnAsyncCallback *cb)
{
	enqueuePrivacyJob(new TrophyPrivacyJob(true, level, cb), cb);
}

bool psnAccountManagerHasTrophyPrivacy(void)
{
	return s_hasTrophyPrivacy != 0;
}

void psnAccountManagerQueryMessageSetting(PsnAsyncCallback *cb)
{
	enqueuePrivacyJob(new MessageFilterJob(false, 0, 0, cb), cb);
}

SceInt32 psnAccountManagerGetFriendRequest(void)
{
	if (s_accountData != NULL)
		return s_friendRequestLevel;
	return 4;
}

SceInt32 psnAccountManagerGetMessageReceive(void)
{
	if (s_accountData != NULL)
		return s_messageReceiveLevel;
	return 4;
}

void psnAccountManagerSetMessageSetting(SceInt32 friendReq, SceInt32 msgRecv, PsnAsyncCallback *cb)
{
	enqueuePrivacyJob(new MessageFilterJob(true, friendReq, msgRecv, cb), cb);
}

bool psnAccountManagerHasPurchaseLimit(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->accountType != 0);
	return false;
}

bool psnAccountManagerHasVideoService(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->accountType & 2) != 0;
	return false;
}

bool psnAccountManagerHasVideoService2(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->accountType & 4) != 0;
	return false;
}

bool psnAccountManagerIsAutoUpdateAvailable(void)
{
	SceInt32 val = 0;
	if (SceNpManager_BF8921C8(&val) == 0)
		return (val != 0);
	return false;
}

void psnAccountManagerFetchNsxVideoXml(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (s_accountData->hasGlobalXml) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	s_accountData->hasGlobalXml = true;
	if (cb != NULL) {
		cb->onComplete(0);
		delete cb;
	}
}

bool psnAccountManagerCanRestrictContent(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->extraCount & 0x20) != 0;
	return false;
}

void psnAccountManagerGetPurchaseLimits(SceUInt32 *outCount, const SceInt32 **outLimits)
{
	if (s_accountData != NULL && s_accountData->loaded) {
		if (outCount != NULL)
			*outCount = 0;
		if (outLimits != NULL)
			*outLimits = NULL;
	}
}

void psnAccountManagerFormatCurrency(wchar_t *outBuf, SceInt32 maxLen, SceInt32 amount)
{
	if (outBuf == NULL || maxLen <= 0)
		return;
	outBuf[0] = L'\0';
	if (s_accountData == NULL || !s_accountData->loaded)
		return;
	char tmp[32];
	sce_paf_snprintf(tmp, sizeof(tmp), "%d", amount);
	SceInt32 i = 0;
	while (tmp[i] != '\0' && i < maxLen - 1) {
		outBuf[i] = static_cast<wchar_t>(tmp[i]);
		++i;
	}
	outBuf[i] = L'\0';
}

void psnAccountManagerFetchPanelCategories(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (cb != NULL) {
		cb->onComplete(0);
		delete cb;
	}
}

void psnAccountManagerFetchPanelRange(SceUInt32, SceUInt32, SceUInt32, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

bool psnAccountManagerHasPanelCategory(SceUInt32)
{
	return (s_accountData != NULL && s_accountData->loaded);
}

SceInt32 psnAccountManagerGetPanelCount(SceUInt32)
{
	return 0;
}

SceInt32 psnAccountManagerGetPanelInfo(SceInt32, SceInt32, PsnPanelInfo *outInfo)
{
	if (s_accountData == NULL)
		return PSN_ERR_INVALID_STATE;
	if (outInfo != NULL) {
		outInfo->id = 0;
		outInfo->color = 0;
		outInfo->url = "";
	}
	return PSN_ERR_INVALID_STATE;
}

void psnAccountManagerSetProfilePanel(const SceInt32 *, const wchar_t *, SceInt32,
	const SceInt32 *, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerGetSubaccountControls(SceInt32, bool *outContentRestrict,
	bool *outChatRestrict, SceInt32 *outPurchaseLimit)
{
	if (outContentRestrict != NULL)
		*outContentRestrict = false;
	if (outChatRestrict != NULL)
		*outChatRestrict = false;
	if (outPurchaseLimit != NULL)
		*outPurchaseLimit = -1;
}

void psnAccountManagerSetSubaccountControls(SceInt32, bool, bool, SceInt32, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerSetActivation(SceInt32, bool, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

bool psnAccountManagerHasAccount(void)
{
	return s_hasAccount;
}

const char *psnAccountManagerGetCountryCode(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return s_accountData->countryStr;
	return "";
}

const char *psnAccountManagerGetAccountLangCode(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return s_accountData->langStr;
	return "";
}

const char *psnAccountManagerGetLangCode(SceInt32 locale)
{
	if (locale >= 0 && locale < 20)
		return kNpLanguageCodes[locale];
	return "en";
}

void psnAccountManagerSetLocale(SceInt32 locale)
{
	s_accountLocale = locale;
}

SceInt32 psnAccountManagerGetAvatarId(void)
{
	return -1;
}

SceInt32 psnAccountManagerGetPanelId(void)
{
	return -1;
}

const char *psnAccountManagerGetPanelUrl(void)
{
	return "";
}

void psnAccountManagerLaunchSignup(void (*cb)(SceInt32), bool)
{
	if (cb != NULL)
		cb(0);
}

void psnAccountManagerFetchAvatarCategories1(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerFetchAvatarCategories2(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerFetchAvatarCategories3(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

SceUInt32 psnAccountManagerGetAvatarCategoryCount(void)
{
	return 0;
}

SceInt32 psnAccountManagerGetAvatarCategoryInfo(SceUInt32, PsnAvatarCategoryInfo *outInfo)
{
	if (outInfo != NULL) {
		outInfo->id = -1;
		outInfo->name = "";
	}
	return PSN_ERR_INVALID_STATE;
}

bool psnAccountManagerHasAvatarCategory(SceUInt32)
{
	return (s_accountData != NULL && s_accountData->loaded);
}

SceInt32 psnAccountManagerGetAvatarCount(SceUInt32)
{
	return 0;
}

void psnAccountManagerFetchAvatarRange(SceUInt32, SceUInt32, SceUInt32, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

SceInt32 psnAccountManagerGetAvatarInfo(SceInt32, SceInt32, PsnAvatarItemInfo *outInfo)
{
	if (outInfo != NULL) {
		outInfo->id = 0;
		outInfo->url = "";
	}
	return PSN_ERR_INVALID_STATE;
}

bool psnAccountManagerIsTwitterRestricted(void)
{
	return false;
}

void psnAccountManagerFetchTwitterAuth(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerDeleteTwitterAccount(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

const wchar_t *psnAccountManagerGetAboutMe(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetDefaultLanguage(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetLanguageName(SceInt32)
{
	return L"";
}

const wchar_t *psnAccountManagerGetMyLanguage1(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetMyLanguage2(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetMyLanguage3(void)
{
	return L"";
}

const char *psnAccountManagerGetAvatarUrl(void)
{
	return "";
}

SceUInt32 psnAccountManagerGetPanelColor(void)
{
	return 0;
}

void psnAccountManagerSetAvatar(SceInt32, const char *, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerCancelRequest(void)
{
	psnHttpXmlAbort();
}

SceInt32 psnAccountManagerGetCountryId(void)
{
	if (s_accountData != NULL && s_accountData->countryStr[0] != '\0') {
		return (static_cast<SceInt32>(static_cast<SceUInt8>(s_accountData->countryStr[0])) << 8) |
			static_cast<SceInt32>(static_cast<SceUInt8>(s_accountData->countryStr[1]));
	}
	return 0;
}

const wchar_t *psnAccountManagerGetCountryName(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetGender(void)
{
	return L"";
}

SceInt32 psnAccountManagerGetLocaleFromName(const wchar_t *)
{
	return psnAccountManagerGetLocale();
}

const wchar_t *psnAccountManagerGetLanguageDisplayName(SceInt32)
{
	return L"";
}

const wchar_t *psnAccountManagerGetCurrentLanguageName(void)
{
	return L"";
}

void psnAccountManagerGetAvailableLanguages(SceInt32 *outCount, const SceInt32 **outLocales)
{
	if (outCount != NULL)
		*outCount = 0;
	if (outLocales != NULL)
		*outLocales = NULL;
}

SceInt32 psnAccountManagerGetNameOrder(void)
{
	return 1;
}

SceInt32 psnAccountManagerGetAddressFormatType(void)
{
	return 1;
}

SceInt32 psnAccountManagerGetPostcodeKeyboardType(void)
{
	return 0;
}

bool psnAccountManagerHasPostcodeSearch(void)
{
	return false;
}

bool psnAccountManagerHasOptin(void)
{
	return (s_accountData != NULL && s_accountData->loaded);
}

bool psnAccountManagerHasOptinPartner(void)
{
	return false;
}

bool psnAccountManagerIsNameReadOnly(void)
{
	return false;
}

bool psnAccountManagerHasStateList(void)
{
	return false;
}

void psnAccountManagerGetStateList(SceInt32 *outCount, const paf::wstring **outList)
{
	if (outCount != NULL)
		*outCount = 0;
	if (outList != NULL)
		*outList = NULL;
}

bool psnAccountManagerHasCityList(void)
{
	return false;
}

void psnAccountManagerGetCityList(const paf::wstring *, SceInt32 *outCount, const paf::wstring **outList)
{
	if (outCount != NULL)
		*outCount = 0;
	if (outList != NULL)
		*outList = NULL;
}

const wchar_t *psnAccountManagerGetMaskedPassword(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetFirstName(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetLastName(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetAddress1(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetAddress2(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetAddress3(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetCity(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetState(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetPostcode(void)
{
	return L"";
}

void psnAccountManagerSearchPostcode(const paf::wstring *, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

const wchar_t *psnAccountManagerGetSearchAddress1(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetSearchCity(void)
{
	return L"";
}

const wchar_t *psnAccountManagerGetSearchState(void)
{
	return L"";
}

SceInt32 psnAccountManagerGetOptin(void)
{
	return 1;
}

SceInt32 psnAccountManagerGetOptinPartner(void)
{
	return 1;
}

bool psnAccountManagerHasEmailVerifyNotice(void)
{
	if (s_accountData != NULL)
		return s_accountData->hasGlobalXml;
	return false;
}

void psnAccountManagerFetchAccountInfo(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerFetchLanguageInfo(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerFetchNameInfo(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerFetchStateCityList(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerFetchAddressInfo(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerFetchOptinInfo(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerCheckLanguageEula(SceInt32, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerAcceptLanguageEula(SceInt32, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerSetLanguage(SceInt32, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerChangeSigninId(const paf::wstring *, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerChangeAccountPassword(const paf::wstring *, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerSetName(const paf::wstring *, const paf::wstring *, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerSetAddress(const paf::wstring *, const paf::wstring *,
	const paf::wstring *, const paf::wstring *, const paf::wstring *,
	const paf::wstring *, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerSetOptin(SceInt32, SceInt32, PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

void psnAccountManagerFetchSigninResult(PsnAsyncCallback *cb)
{
	if (cb != NULL) {
		cb->onComplete(s_accountData != NULL ? 0 : PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

SceInt32 psnAccountManagerGetLastServerError(void)
{
	return 0;
}
