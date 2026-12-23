/*
 * SceSettings psn_settings_plugin — PSN account manager, locale sync,
 * Commerce2/HttpXml account/profile/avatar/panel APIs, NSX XML fetchers,
 * DRM activation jobs, Privacy jobs, and Twitter/Signup jobs
 * (0x810655c4..0x8106f060 CEX).
 */
#include "psn_settings_internal.h"
#include <libbase64.h>
#include <rtc.h>
#include <datetime/datetime.h>
#include <system/system.h>
#include <file/localfile.h>
#include <kernel/modulemgr.h>
#include <kernel/processmgr.h>
#include <appmgr.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/common/src/bXCe/bxce_internal.h>
#include <vsh/app/shell/src/livespace_db/lsdb_keys.h>

typedef void (*SceShellUtilEventHandler)(int result, int mode, void *userData);

extern "C" {
int SceNpActivityNet_348268A0(PsnActivityAllocFn mallocFunc, PsnActivityFreeFn freeFunc);
int32_t SceNpManager_E45E4003(void *outInfo);
int32_t SceCommonDialog_243D6A36(void *param, void *extParam);
int32_t sceNpCommonGetNpEnviroment(char *outEnv);
int32_t sceNpCheckCallback(void);
SceInt32 sceShellUtilLock(SceUInt32 type);
SceInt32 sceShellUtilUnlock(SceUInt32 type);
SceInt32 sceShellUtilRegisterEventHandler(SceShellUtilEventHandler handler, void *userData);
SceInt32 sceAppMgrLaunchAppByName(SceUInt32 flags, const char *titleId, const char *param);
}

paf::Plugin *g_psnPlugin = NULL;

namespace {

static const char *const kNpLanguageCodes[20] = {
	"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko",
	"zh-t", "zh-s", "fi", "sv", "da", "no", "pl", "pt-b", "en-g", "tr"
};

static const SceUInt32 kLocaleRcoHashes[20] = {
	0xE7495CCEu, 0x9685804Eu, 0x48285C8Eu, 0x18355FAAu,
	0x7DFCFB59u, 0x3C2F44E7u, 0xC53644A6u, 0x67C4BD32u,
	0x309246E6u, 0x0FFFE029u, 0x745BD7F4u, 0x6234FCC8u,
	0x6E79A394u, 0xD5C378DDu, 0xF5E0CC3Du, 0x476FA812u,
	0x21DBD393u, 0xE3743171u, 0xC36CCB2Eu, 0xD3C831CBu
};

static const SceUInt32 kProfileLangRcoHashes[23] = {
	0x904C585Au, 0x0FF67B24u, 0x62E6FE16u, 0x5369E4E9u,
	0x49C27C58u, 0x13920C03u, 0xB1252AFCu, 0xF7936AB3u,
	0xB7343627u, 0xE8B1B5D7u, 0xA14BA7B6u, 0xF4A1BECEu,
	0xCA92AD66u, 0xC37070EFu, 0x3D6973F3u, 0x5DE49FACu,
	0x66063D05u, 0xBF8C3FC0u, 0x9A2E8D18u, 0xB37F4301u,
	0x2E6697B4u, 0xB3AA9CC8u, 0x144ABD08u
};

static const char *const kNpAuthServiceIds[5] = {
	"IP9100-NPIA00027_00",
	"IP9100-NPIA00028_00",
	"IP9100-NPIA00029_00",
	"IP9100-NPIA00029_00",
	"IP9100-NPIA00030_00"
};

static const SceUInt8 kTwitterBgColor[4] = { 0x28, 0x27, 0x37, 0xFF };
static const SceUInt8 kTwitterTextColor[4] = { 0xFF, 0xFF, 0xFF, 0xFF };

static const SceUInt32 kShellUtilLockMask = 0x717u;

/* ---- Commerce2 response structs ---- */

struct PsnCommerce2AuthResult {
	SceUInt8 header[0x5C];
	SceUInt32 currencyCount;
	SceUInt32 subaccountCount;
	SceUInt32 purchaseLimitCount;
	SceUInt8 tail[0x08];
};

struct PsnCommerce2AccountInfo {
	SceUInt8 header[0x6C];
	const char *countryCode;
	const char *langCode;
	SceInt32 accountType;
	const char *loginId;
	SceUInt8 tail[0x1C];
};

struct PsnCommerce2CountryName {
	SceUInt8 header[0x60];
	const char *name;
};

struct PsnCommerce2RegionInfo {
	SceUInt8 header[0x5C];
	SceInt32 fields[13];
	SceUInt8 tail[0x1C];
};

struct PsnCommerce2CurrencyInfo {
	SceUInt8 header[0x5C];
	const char *code;
	const char *symbol;
	SceUInt16 decimals;
	SceUInt16 pad;
	SceInt32 minVal;
	SceInt32 maxVal;
	SceInt32 step;
	SceInt32 symbolPos;
	SceInt32 hasSpace;
	SceInt32 reservedCurrency;
	const char *thousandsSep;
	const char *decimalSep;
};

struct PsnCommerce2SubaccountInfo {
	SceUInt8 header[0x5C];
	SceUInt32 id;
	SceInt32 contentRestrict;
	SceInt32 chatRestrict;
	SceInt32 hasLimit;
	SceInt32 limit;
	SceInt32 pad;
	const char *loginId;
};

struct PsnCommerce2SupportedCountriesRes {
	SceUInt8 header[0x5C];
	SceUInt32 count;
};

struct PsnCommerce2CountryLangs {
	SceUInt8 header[0x5C];
	const char *countryCode;
	SceUInt8 mid[0x08];
	SceUInt32 langCount;
};

struct PsnCommerce2ProvincesRes {
	SceUInt8 header[0x5C];
	SceUInt32 count;
};

struct PsnCommerce2ProvinceEntry {
	SceUInt8 header[0x5C];
	const char *code;
	const char *name;
	SceUInt32 reserved;
	SceUInt32 cityCount;
};

struct PsnCommerce2CityEntry {
	SceUInt8 header[0x5C];
	const char *name;
	const char *code;
};

struct PsnCommerce2NameRes {
	SceUInt8 header[0x5C];
};

struct PsnCommerce2NameInfo {
	SceUInt8 header[0x5C];
	SceInt32 gender;
	SceUInt32 reserved[2];
	const char *firstName;
	const char *lastName;
};

struct PsnCommerce2AddressRes {
	SceUInt8 header[0x5C];
	const char *addr1;
	const char *addr2;
	const char *addr3;
	const char *city;
	const char *state;
	const char *postalCode;
};

struct PsnCommerce2PostalRes {
	SceUInt8 header[0x5C];
	const char *addr1;
	const char *city;
	const char *state;
};

struct PsnCommerce2OptinRes {
	SceUInt8 header[0x5C];
};

struct PsnCommerce2OptinInfo {
	SceUInt8 header[0x5C];
	SceInt32 optin;
	SceInt32 optinPartner;
};

struct PsnCommerce2EncPwRes {
	SceUInt8 header[0x5C];
	const char *encPassword;
};

struct PsnCommerce2SetAddrParam {
	SceUInt32 reserved[13];
	const char *addr1;
	SceSize addr1Len;
	const char *addr2;
	SceSize addr2Len;
	const char *addr3;
	SceSize addr3Len;
	const char *city;
	SceSize cityLen;
	const char *state;
	SceSize stateLen;
	const char *postalCode;
	SceSize postalCodeLen;
};

/* ---- Account Data Model (0x28E4 bytes) ---- */

struct PsnSubaccountEntry {
	SceUInt32 id;               /* +0x00 */
	bool contentRestrict;       /* +0x04 */
	bool chatRestrict;          /* +0x05 */
	bool hasPurchaseLimit;      /* +0x06 */
	SceInt32 purchaseLimit;     /* +0x08 */
	wchar_t signinId[64];       /* +0x0C */
};

struct PsnCityList {
	SceUInt32 count;            /* +0x00 */
	paf::string *codes;         /* +0x04 */
	paf::wstring *names;        /* +0x08 */

	PsnCityList() : count(0), codes(NULL), names(NULL) {}
	~PsnCityList()
	{
		delete[] codes;
		codes = NULL;
		delete[] names;
		names = NULL;
	}
};

struct PsnProvinceList {
	SceUInt32 count;            /* +0x00 */
	paf::string *codes;         /* +0x04 */
	paf::wstring *names;        /* +0x08 */
	PsnCityList *cities;        /* +0x0C */

	PsnProvinceList() : count(0), codes(NULL), names(NULL), cities(NULL) {}
	~PsnProvinceList()
	{
		delete[] cities;
		cities = NULL;
		delete[] codes;
		codes = NULL;
		delete[] names;
		names = NULL;
	}
};

struct PsnCategoryEntry {
	SceInt32 id;                /* +0x00 */
	paf::string name;           /* +0x04 */
	SceUInt32 totalCount;       /* +0x10 */
	SceUInt8 flags;             /* +0x14: bit0=loaded, bit1=hasMore */

	PsnCategoryEntry() : id(0), totalCount(0), flags(2) {}
};

struct PsnCacheSlotMeta {
	SceInt32 catId;             /* +0x00 */
	SceInt32 startIndex;        /* +0x04 */
	SceUInt32 count;            /* +0x08 */

	PsnCacheSlotMeta() : catId(-1), startIndex(-1), count(0) {}
};

struct PsnAvatarItem {
	SceInt32 id;                /* +0x00 */
	paf::string url;            /* +0x04 */
};

struct PsnPanelItem {
	SceInt32 id;                /* +0x00 */
	paf::string url;            /* +0x04 */
	SceUInt32 color;            /* +0x10 */
};

struct PsnCategoryCacheBase {
	paf::vector<PsnCategoryEntry> categories; /* +0x00 (16B) */
	PsnCacheSlotMeta slots[4];                /* +0x10 */
};

struct PsnAvatarCache : public PsnCategoryCacheBase {
	PsnAvatarItem items[4][64];               /* +0x40 (0x1000 bytes) */
};

struct PsnPanelCache : public PsnCategoryCacheBase {
	PsnPanelItem items[4][64];                /* +0x40 (0x1400 bytes) */
};

struct PsnAccountData {
	SceInt16 countryCode16;                   /* +0x0000 */
	SceInt32 sessionInfo;                     /* +0x0004 */
	bool hasGlobalXml;                        /* +0x0008 */
	bool isPsmAvailable;                      /* +0x0009 */
	bool hasEmailVerifyXml;                   /* +0x000A */
	bool hasAvatarXml;                        /* +0x000B */
	bool hasPremiumAvatar;                    /* +0x000C */
	SceUInt8 xmlFlagTail[3];                  /* +0x000D..+0x000F */
	bool loaded;                              /* +0x0010 */
	SceUInt32 currencyCount;                  /* +0x0014 */
	SceUInt32 subaccountCount;                /* +0x0018 */
	SceUInt32 purchaseLimitCount;             /* +0x001C */
	char countryStr[3];                       /* +0x0020 */
	char langStr[6];                          /* +0x0023 */
	SceInt32 accountType;                     /* +0x002C */
	wchar_t masterSigninId[64];               /* +0x0030 */
	SceInt32 regionFields[13];                /* +0x00B0..+0x00E0 */
	char currencyCode[4];                     /* +0x00E4 */
	wchar_t currencySymbol[4];                /* +0x00E8 */
	SceUInt16 currencyDecimals;               /* +0x00F0 */
	SceInt32 currencyMin;                     /* +0x00F4 */
	SceInt32 currencyMax;                     /* +0x00F8 */
	SceInt32 currencyStep;                    /* +0x00FC */
	SceInt32 currencySymbolPos;               /* +0x0100 */
	bool currencyHasSpace;                    /* +0x0104 */
	wchar_t currencyThousandsSep[4];          /* +0x0106 */
	wchar_t currencyDecimalSep[4];            /* +0x010E */
	PsnSubaccountEntry *subaccounts;          /* +0x0118 */
	SceInt32 *purchaseLimits;                 /* +0x011C */
	paf::wstring countryName;                 /* +0x0120 (12B) */
	SceInt32 countryNameLang;                 /* +0x012C */
	bool hasSupportedLangs;                   /* +0x0130 */
	paf::vector<SceInt32> supportedLangs;     /* +0x0134 */
	bool hasNameInfo;                         /* +0x0144 */
	SceInt32 gender;                          /* +0x0148 */
	wchar_t firstName[33];                    /* +0x014C */
	wchar_t lastName[33];                     /* +0x018E */
	bool hasAddressInfo;                      /* +0x01D0 */
	wchar_t address1[33];                     /* +0x01D2 */
	wchar_t address2[33];                     /* +0x0214 */
	wchar_t address3[33];                     /* +0x0256 */
	wchar_t city[33];                         /* +0x0298 */
	wchar_t state[33];                        /* +0x02DA */
	wchar_t postcode[11];                     /* +0x031C */
	bool hasSearchAddress;                    /* +0x0332 */
	wchar_t searchAddress1[33];               /* +0x0334 */
	wchar_t searchCity[33];                   /* +0x0376 */
	wchar_t searchState[33];                  /* +0x03B8 */
	PsnProvinceList *provinces;               /* +0x03FC */
	bool hasOptinInfo;                        /* +0x0400 */
	SceInt32 optin;                           /* +0x0404 */
	SceInt32 optinPartner;                    /* +0x0408 */
	SceInt32 optinThirdParty;                 /* +0x040C */
	paf::string encryptedPassword;            /* +0x0410 */
	SceInt32 avatarId;                        /* +0x041C */
	SceInt32 myLanguages[3];                  /* +0x0420..+0x0428 */
	paf::wstring aboutMe;                     /* +0x042C */
	bool twitterRestricted;                   /* +0x0438 */
	bool hasProfileInfo;                      /* +0x0439 */
	SceInt32 authEntitlementId;               /* +0x043C */
	PsnAvatarCache avatarCache;               /* +0x0440..+0x147F */
	PsnPanelCache panelCache;                 /* +0x1480..+0x28BF */
	SceInt32 friendPrivacy;                   /* +0x28C0 */
	SceInt32 activityPrivacy;                 /* +0x28C4 */
	SceInt32 trophyPrivacy;                   /* +0x28C8 */
	SceInt32 friendRequestLevel;              /* +0x28CC */
	SceInt32 messageReceiveLevel;             /* +0x28D0 */
	paf::wstring verifiedPassword;            /* +0x28D4 */

	PsnAccountData()
		: countryCode16(0x7F7F), sessionInfo(0),
		  hasGlobalXml(false), isPsmAvailable(false), hasEmailVerifyXml(false),
		  hasAvatarXml(false), hasPremiumAvatar(false), loaded(false),
		  currencyCount(0), subaccountCount(0), purchaseLimitCount(0),
		  accountType(0), currencyDecimals(0), currencyMin(0), currencyMax(0),
		  currencyStep(0), currencySymbolPos(0), currencyHasSpace(false),
		  subaccounts(NULL), purchaseLimits(NULL), hasSupportedLangs(false),
		  hasNameInfo(false), gender(0), hasAddressInfo(false),
		  hasSearchAddress(false), provinces(NULL), hasOptinInfo(false),
		  optin(0), optinPartner(0), avatarId(0), twitterRestricted(false),
		  hasProfileInfo(false), authEntitlementId(0),
		  friendPrivacy(4), activityPrivacy(4), trophyPrivacy(4),
		  friendRequestLevel(4), messageReceiveLevel(4)
	{
		myLanguages[0] = -1;
		myLanguages[1] = -1;
		myLanguages[2] = -1;
		verifiedPassword.assign(L"");
	}

	~PsnAccountData()
	{
		delete[] subaccounts;
		delete[] purchaseLimits;
		delete provinces;
	}
};

/* ---- Static state ---- */

static PsnAccountData *s_accountData = NULL;
static PsnHttpClient *s_httpClient = NULL;
static paf::thread::Semaphore *s_jobSema = NULL;
static paf::common::SharedPtr<paf::job::JobItem> s_activeJob;
static SceInt32 s_accountLocale = -1;
static SceInt32 s_hasSubaccount = 0;
static SceInt32 s_panelId = -1;
static SceUInt32 s_panelColor = 0;
static char s_panelUrl[129];
static wchar_t s_onlineIdBuf[17];
static char s_avatarUrl[128];
static SceInt32 s_initResult = 0;
static SceInt32 s_npAuthReqId = -1;
static SceInt32 s_activeDialogType = 0;
static PsnAsyncCallback *s_dialogCb = NULL;
static bool s_isPsnSettingsEntry = false;
static bool s_isAvatarXmlBusy = false;
static bool s_isDialogBusy = false;
static bool s_chatRestricted = false;
static bool s_isNpDebugEnv = false;
static bool s_isSignedIn = false;
static bool s_hasAccount = false;
static bool s_needReauth = false;
static bool s_waitingNetCheckBg = false;
static bool s_hasTrophyPrivacy = false;
static SceInt32 s_signinError = 0;
static SceInt32 s_commerceStatus = 0;
static SceInt32 s_lastDrmResult = 0;
static Locale s_savedFwLocale = static_cast<Locale>(0);
static Locale s_savedCommonLocale = static_cast<Locale>(0);
static Locale s_savedMainLocale = static_cast<Locale>(0);
static bool s_initSeqShowDialog = false;
static SceInt32 s_initSeqDialogId = -1;
static PsnDeactivateCallback *s_initSeqCb = NULL;
static PsnDeactivateCallback *s_deactivateAllCb = NULL;
static SceUInt32 s_deactivateAllStep = 0;
static SceUInt32 s_initSeqStep = 0;

/* Forward declarations */
static void onMainThreadUpdate(void *);
static void fetchProfileInfo(PsnAsyncCallback *cb);
static void applyLocaleToUi(SceInt32 locale);
static void clearProvinces(PsnAccountData *data);
static void startDrmJob(PsnAsyncCallback *cb, SceInt32 contentType, bool activate);
static void fetchAvatarPage(SceInt32 slotIdx, SceUInt32 catIdx, SceInt32 pageIdx, PsnAsyncCallback *cb);
static void fetchPanelPage(SceInt32 slotIdx, SceUInt32 catIdx, SceInt32 pageIdx, PsnAsyncCallback *cb);

static void *psnPrivacyAlloc(SceSize size, void *)
{
	return sce_paf_malloc(size);
}

static void psnPrivacyFree(void *ptr, void *)
{
	sce_paf_free(ptr);
}

static SceUInt32 swapBytes32(SceUInt32 val)
{
	SceUInt8 out[4];
	const SceUInt8 *in = reinterpret_cast<const SceUInt8 *>(&val);
	out[0] = in[3];
	out[1] = in[2];
	out[2] = in[1];
	out[3] = in[0];
	SceUInt32 res = 0;
	sce_paf_memcpy(&res, out, 4);
	return res;
}

static SceInt32 resolvePsnLocale(const char *langStr, SceInt16 countryCode)
{
	SceInt32 region = psnAccountManagerGetRegionCode();
	SceInt32 idx = -1;
	if (langStr != NULL) {
		for (SceInt32 i = 0; i < 20; ++i) {
			if (sce_paf_strcmp(kNpLanguageCodes[i], langStr) == 0) {
				idx = i;
				break;
			}
		}
	}
	if (idx == 7 && countryCode == 0x6272) /* "br" */
		return 17;
	if (idx == 1 && region != 1)
		return 18;
	return idx;
}

static void applyLocaleToUi(SceInt32 locale)
{
	Locale loc = (locale == -1) ? s_savedFwLocale : static_cast<Locale>(locale);
	if (g_psnPlugin != NULL && static_cast<Locale>(g_psnPlugin->m_locale) != loc)
		g_psnPlugin->SetLocale(loc);
	paf::Framework *fw = paf::Framework::Instance();
	if (fw != NULL) {
		if (fw->GetLocale() != loc)
			fw->SetLocale(loc);
		if (fw->GetCommonResourceLocale() != loc)
			fw->SetCommonResourceLocale(loc);
	}
	paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
	if (mainPlugin != NULL && static_cast<Locale>(mainPlugin->m_locale) != loc)
		mainPlugin->SetLocale(loc);
}

static inline void refreshSignInState(void)
{
	psnAccountManagerRefreshSignInState();
}

static void invalidateCommerceSession(void)
{
	s_needReauth = true;
	SceNpCommerce2_624B7A50();
	SceNpCommerce2_BC89C4D3(3);
	SceNpCommerce2_BC89C4D3(1);
}

/* ---- Generic Commerce2 Request wrappers (0x811a4df8..0x811a4ef0) ---- */

class Commerce2Req0 : public PsnCommerce2Request {
public:
	typedef SceInt32 (*SendFn)(SceUInt32 reqId);

	Commerce2Req0(const char *name, CreateReqFn createFn, RecvFn recvFn, SendFn sendFn)
		: PsnCommerce2Request(name, createFn, recvFn), m_sendFn(sendFn) {}
	virtual SceInt32 send(SceUInt32 reqId) { return m_sendFn(reqId); }

	SendFn m_sendFn;
};

template <typename T1>
class Commerce2Req1 : public PsnCommerce2Request {
public:
	typedef SceInt32 (*SendFn)(SceUInt32 reqId, T1 arg);

	Commerce2Req1(const char *name, CreateReqFn createFn, RecvFn recvFn, SendFn sendFn, T1 arg)
		: PsnCommerce2Request(name, createFn, recvFn), m_sendFn(sendFn), m_arg(arg) {}
	virtual SceInt32 send(SceUInt32 reqId) { return m_sendFn(reqId, m_arg); }

	SendFn m_sendFn;
	T1 m_arg;
};

template <typename T1, typename T2>
class Commerce2Req2 : public PsnCommerce2Request {
public:
	typedef SceInt32 (*SendFn)(SceUInt32 reqId, T1 first, T2 second);

	Commerce2Req2(const char *name, CreateReqFn createFn, RecvFn recvFn, SendFn sendFn, T1 first, T2 second)
		: PsnCommerce2Request(name, createFn, recvFn), m_sendFn(sendFn), m_first(first), m_second(second) {}
	virtual SceInt32 send(SceUInt32 reqId) { return m_sendFn(reqId, m_first, m_second); }

	SendFn m_sendFn;
	T1 m_first;
	T2 m_second;
};

class Commerce2ReqAuth : public PsnCommerce2Request {
public:
	typedef SceInt32 (*SendFn)(SceUInt32 reqId, SceInt32 loginType, const char *email, const char *password, SceInt32 authFlags);

	Commerce2ReqAuth(const char *name, CreateReqFn createFn, RecvFn recvFn, SendFn sendFn,
			 SceInt32 loginType, const char *email, const char *password, SceInt32 authFlags)
		: PsnCommerce2Request(name, createFn, recvFn), m_sendFn(sendFn),
		  m_loginType(loginType), m_email(email), m_password(password), m_authFlags(authFlags) {}
	virtual SceInt32 send(SceUInt32 reqId) { return m_sendFn(reqId, m_loginType, m_email, m_password, m_authFlags); }

	SendFn m_sendFn;
	SceInt32 m_loginType;
	const char *m_email;
	const char *m_password;
	SceInt32 m_authFlags;
};

class Commerce2ReqSetName : public PsnCommerce2Request {
public:
	typedef SceInt32 (*SendFn)(SceUInt32 reqId, const char *first, SceSize firstLen,
				   const char *last, SceSize lastLen, const char *mid,
				   SceSize midLen, SceInt32 gender);

	Commerce2ReqSetName(const char *name, CreateReqFn createFn, RecvFn recvFn, SendFn sendFn,
			    const char *first, SceSize firstLen, const char *last, SceSize lastLen,
			    const char *mid, SceSize midLen, SceInt32 gender)
		: PsnCommerce2Request(name, createFn, recvFn), m_sendFn(sendFn),
		  m_first(first), m_firstLen(firstLen), m_last(last), m_lastLen(lastLen),
		  m_mid(mid), m_midLen(midLen), m_gender(gender) {}
	virtual SceInt32 send(SceUInt32 reqId)
	{
		return m_sendFn(reqId, m_first, m_firstLen, m_last, m_lastLen, m_mid, m_midLen, m_gender);
	}

	SendFn m_sendFn;
	const char *m_first;
	SceSize m_firstLen;
	const char *m_last;
	SceSize m_lastLen;
	const char *m_mid;
	SceSize m_midLen;
	SceInt32 m_gender;
};

class Commerce2ReqSubControls : public PsnCommerce2Request {
public:
	typedef SceInt32 (*SendFn)(SceUInt32 reqId, const char *subId, SceInt32 contentRestrict,
				   SceInt32 chatRestrict, SceInt32 hasLimit, SceInt32 limit);

	Commerce2ReqSubControls(const char *name, CreateReqFn createFn, RecvFn recvFn, SendFn sendFn,
				const char *subId, SceInt32 contentRestrict, SceInt32 chatRestrict,
				SceInt32 hasLimit, SceInt32 limit)
		: PsnCommerce2Request(name, createFn, recvFn), m_sendFn(sendFn),
		  m_subId(subId), m_contentRestrict(contentRestrict), m_chatRestrict(chatRestrict),
		  m_hasLimit(hasLimit), m_limit(limit) {}
	virtual SceInt32 send(SceUInt32 reqId)
	{
		return m_sendFn(reqId, m_subId, m_contentRestrict, m_chatRestrict, m_hasLimit, m_limit);
	}

	SendFn m_sendFn;
	const char *m_subId;
	SceInt32 m_contentRestrict;
	SceInt32 m_chatRestrict;
	SceInt32 m_hasLimit;
	SceInt32 m_limit;
};

/* ---- Commerce2 Re-auth Retry Callback (0x8106dd2e & 0x811a4f38) ---- */

class Commerce2ReauthCb : public PsnAsyncCallback {
public:
	Commerce2ReauthCb(PsnCommerce2Request *req, PsnCommerce2Callback *cb)
		: m_req(req), m_cb(cb)
	{
		if (m_req != NULL)
			++m_req->m_refCount;
		if (m_cb != NULL)
			++m_cb->m_refCount;
	}

	virtual ~Commerce2ReauthCb()
	{
		if (m_req != NULL) {
			if (m_req->m_refCount <= 0)
				delete m_req;
			else
				--m_req->m_refCount;
		}
		if (m_cb != NULL) {
			if (m_cb->m_refCount <= 0)
				delete m_cb;
			else
				--m_cb->m_refCount;
		}
	}

	virtual void onComplete(SceInt32 result)
	{
		if (result != 0)
			m_cb->onCommerce2Complete(result, NULL, NULL, 0);
		else
			psnCommerce2Enqueue(m_req, m_cb);
	}

	PsnCommerce2Request *m_req;
	PsnCommerce2Callback *m_cb;
};

class Commerce2CallbackBase : public PsnCommerce2Callback {
public:
	explicit Commerce2CallbackBase(PsnAsyncCallback *cb) : m_cb(cb) {}
	virtual ~Commerce2CallbackBase()
	{
		if (m_cb != NULL)
			delete m_cb;
	}

	virtual void onCommerce2Complete(SceInt32 result, PsnCommerce2Request *req,
					 const void *buf, SceSize size)
	{
		if (s_accountData == NULL)
			result = PSN_ERR_INVALID_STATE;
		if (psnAccountManagerIsSessionError(result) && req != NULL &&
		    sce_paf_strcmp(req->m_name, "Authenticate") != 0 &&
		    sce_paf_strcmp(req->m_name, "AcceptEula") != 0) {
			invalidateCommerceSession();
			psnAccountManagerAuthenticate(new Commerce2ReauthCb(req, this));
			return;
		}
		SceInt32 finalResult = handleResponse(result, buf, size);
		if (m_cb != NULL)
			m_cb->onComplete(finalResult);
	}

	virtual SceInt32 handleResponse(SceInt32 result, const void *, SceSize)
	{
		return result;
	}

	PsnAsyncCallback *m_cb;
};

/* ---- HttpXml Callback Base (0x811a4f08) ---- */

class HttpXmlCallbackBase : public PsnHttpXmlCallback {
public:
	explicit HttpXmlCallbackBase(PsnAsyncCallback *cb) : m_cb(cb) {}
	virtual ~HttpXmlCallbackBase()
	{
		if (m_cb != NULL)
			delete m_cb;
	}

	virtual void onHttpXmlComplete(SceInt32 result, PsnHttpXmlRequest *req)
	{
		if (s_accountData == NULL)
			result = PSN_ERR_INVALID_STATE;
		SceInt32 finalResult = handleResponse(result, req);
		if (m_cb != NULL)
			m_cb->onComplete(finalResult);
	}

	virtual SceInt32 handleResponse(SceInt32 result, PsnHttpXmlRequest *req) = 0;

	PsnAsyncCallback *m_cb;
};

/* ---- Account Data Parsing Helpers (0x81065740..0x81067098) ---- */

static SceInt32 parseAuthenticateResult(PsnAccountData *data, const void *buf, SceSize size)
{
	data->sessionInfo = psnCommerce2GetSessionInfo();
	PsnCommerce2AuthResult authRes;
	SceInt32 ret = SceNpCommerce2_115DF6B1(&authRes, buf, size);
	if (ret < 0)
		return ret;

	data->currencyCount = authRes.currencyCount;
	data->subaccountCount = authRes.subaccountCount;
	data->purchaseLimitCount = authRes.purchaseLimitCount;

	PsnCommerce2AccountInfo acctInfo;
	ret = SceNpCommerce2_B37493FA(&authRes, &acctInfo);
	if (ret < 0)
		return ret;

	sce_paf_snprintf(data->countryStr, 3, "%s", acctInfo.countryCode);
	sce_paf_snprintf(data->langStr, 6, "%s", acctInfo.langCode);
	data->accountType = acctInfo.accountType;

	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, acctInfo.loginId, 1);
		sce_paf_swprintf(data->masterSigninId, 64, L"%ls", ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);
	}

	PsnCommerce2CountryName countryName;
	if (SceNpCommerce2_9DB36783(&acctInfo, &countryName) >= 0) {
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, countryName.name, 1);
		const wchar_t *w = ScePafMisc_53948F03(&enc);
		data->countryName.assign(w, (w != NULL) ? sce_paf_wcslen(w) : 0);
		ScePafMisc_B45A7521(&enc);
	}

	PsnCommerce2RegionInfo regInfo;
	ret = SceNpCommerce2_C46EB548(&authRes, &regInfo);
	if (ret < 0)
		return ret;
	for (SceInt32 i = 0; i < 13; ++i)
		data->regionFields[i] = regInfo.fields[i];

	if (authRes.currencyCount != 0) {
		PsnCommerce2CurrencyInfo curInfo;
		ret = SceNpCommerce2_AED6006D(&authRes, 0, &curInfo);
		if (ret < 0)
			return ret;
		sce_paf_snprintf(data->currencyCode, 4, "%s", curInfo.code);
		{
			paf::common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, curInfo.symbol, 1);
			sce_paf_swprintf(data->currencySymbol, 4, L"%ls", ScePafMisc_53948F03(&enc));
			ScePafMisc_B45A7521(&enc);
		}
		data->currencyDecimals = curInfo.decimals;
		data->currencyMin = curInfo.minVal;
		data->currencyMax = curInfo.maxVal;
		data->currencyStep = curInfo.step;
		data->currencySymbolPos = curInfo.symbolPos;
		data->currencyHasSpace = (curInfo.hasSpace != 0);
		{
			paf::common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, curInfo.thousandsSep, 1);
			sce_paf_swprintf(data->currencyThousandsSep, 4, L"%ls", ScePafMisc_53948F03(&enc));
			ScePafMisc_B45A7521(&enc);
		}
		{
			paf::common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, curInfo.decimalSep, 1);
			sce_paf_swprintf(data->currencyDecimalSep, 4, L"%ls", ScePafMisc_53948F03(&enc));
			ScePafMisc_B45A7521(&enc);
		}
	}

	delete[] data->subaccounts;
	data->subaccounts = new PsnSubaccountEntry[authRes.subaccountCount];
	for (SceUInt32 i = 0; i < authRes.subaccountCount; ++i) {
		PsnCommerce2SubaccountInfo subInfo;
		ret = SceNpCommerce2_5EE39E3F(&authRes, i, &subInfo);
		if (ret < 0)
			return ret;
		PsnSubaccountEntry &entry = data->subaccounts[i];
		entry.id = subInfo.id;
		entry.contentRestrict = (subInfo.contentRestrict != 0);
		entry.chatRestrict = (subInfo.chatRestrict != 0);
		entry.hasPurchaseLimit = (subInfo.hasLimit != 0);
		entry.purchaseLimit = subInfo.limit;
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, subInfo.loginId, 1);
		sce_paf_swprintf(entry.signinId, 64, L"%ls", ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);
	}

	delete[] data->purchaseLimits;
	data->purchaseLimits = new SceInt32[authRes.purchaseLimitCount];
	for (SceUInt32 i = 0; i < authRes.purchaseLimitCount; ++i) {
		SceInt32 val = 0;
		ret = SceNpCommerce2_26602DA1(&authRes, i, &val);
		if (ret < 0)
			return ret;
		data->purchaseLimits[i] = val;
	}

	data->loaded = true;
	SceInt16 cc16 = 0x7F7F;
	if (data->countryStr[0] != '\0' && data->countryStr[1] != '\0')
		cc16 = static_cast<SceInt16>(((static_cast<SceUInt16>(static_cast<SceUInt8>(data->countryStr[0])) << 8) |
			static_cast<SceUInt8>(data->countryStr[1])) | 0x2020u);
	data->countryCode16 = cc16;
	s_accountLocale = resolvePsnLocale(data->langStr, cc16);

	SceInt32 hasSub = 0;
	if (s_accountData != NULL &&
	    (!s_accountData->loaded || s_accountData->accountType == 1) &&
	    s_accountData->loaded && static_cast<SceInt32>(s_accountData->subaccountCount) > 0) {
		hasSub = 1;
	}
	if (s_hasSubaccount != hasSub) {
		s_hasSubaccount = hasSub;
		sceRegMgrSetKeyInt("/CONFIG/NP", "has_subaccount", hasSub);
	}
	return 0;
}

static SceInt32 parseSupportedLanguages(PsnAccountData *data, const void *buf, SceSize size)
{
	PsnCommerce2SupportedCountriesRes res;
	SceInt32 ret = SceNpCommerce2_86405E79(&res, buf, size);
	if (ret < 0)
		return ret;

	data->supportedLangs.clear();
	PsnCommerce2CountryLangs country;
	sce_paf_memset(&country, 0, sizeof(country));
	for (SceUInt32 i = 0; i < res.count; ++i) {
		ret = SceNpCommerce2_4BE534B6(&res, i, &country);
		if (ret < 0)
			return ret;
		if (sce_paf_strcmp(data->countryStr, country.countryCode) == 0) {
			data->supportedLangs.resize(country.langCount, -1);
			for (SceUInt32 j = 0; j < country.langCount; ++j) {
				const char *langStr = NULL;
				ret = SceNpCommerce2_BDECB406(&country, j, &langStr);
				if (ret < 0)
					return ret;
				data->supportedLangs[j] = resolvePsnLocale(langStr, data->countryCode16);
			}
			break;
		}
	}
	data->hasSupportedLangs = true;
	return 0;
}

static void clearProvinces(PsnAccountData *data)
{
	data->hasAddressInfo = false;
	if (data->provinces != NULL) {
		delete data->provinces;
		data->provinces = NULL;
	}
}

static SceInt32 parseProvinces(PsnAccountData *data, const void *buf, SceSize size)
{
	PsnCommerce2ProvincesRes res;
	SceInt32 ret = SceNpCommerce2_B70BF176(&res, buf, size);
	if (ret < 0)
		return ret;

	delete data->provinces;
	data->provinces = new PsnProvinceList();
	data->provinces->count = res.count;
	if (res.count == 0)
		return 0;

	data->provinces->codes = new paf::string[res.count];
	data->provinces->names = new paf::wstring[res.count];
	data->provinces->cities = new PsnCityList[res.count];

	for (SceUInt32 i = 0; i < res.count; ++i) {
		PsnCommerce2ProvinceEntry prov;
		ret = SceNpCommerce2_C3B1179E(&res, i, &prov);
		if (ret < 0) {
			delete data->provinces;
			data->provinces = NULL;
			return ret;
		}
		data->provinces->codes[i].assign(prov.code, (prov.code != NULL) ? sce_paf_strlen(prov.code) : 0);
		{
			paf::common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, prov.name, 1);
			const wchar_t *w = ScePafMisc_53948F03(&enc);
			data->provinces->names[i].assign(w, (w != NULL) ? sce_paf_wcslen(w) : 0);
			ScePafMisc_B45A7521(&enc);
		}
		PsnCityList &cityList = data->provinces->cities[i];
		cityList.count = prov.cityCount;
		if (prov.cityCount != 0) {
			cityList.codes = new paf::string[prov.cityCount];
			cityList.names = new paf::wstring[prov.cityCount];
			for (SceUInt32 j = 0; j < prov.cityCount; ++j) {
				PsnCommerce2CityEntry city;
				ret = SceNpCommerce2_F682B145(&prov, j, &city);
				if (ret < 0) {
					delete data->provinces;
					data->provinces = NULL;
					return ret;
				}
				cityList.codes[j].assign(city.code, (city.code != NULL) ? sce_paf_strlen(city.code) : 0);
				paf::common::EncodedString enc;
				ScePafMisc_C11CB5E4(&enc, city.name, 1);
				const wchar_t *w = ScePafMisc_53948F03(&enc);
				cityList.names[j].assign(w, (w != NULL) ? sce_paf_wcslen(w) : 0);
				ScePafMisc_B45A7521(&enc);
			}
		}
	}
	return 0;
}

static SceInt32 parseNameResult(PsnAccountData *data, const void *buf, SceSize size)
{
	PsnCommerce2NameRes res;
	SceInt32 ret = SceNpCommerce2_53235A9F(&res, buf, size);
	if (ret < 0)
		return ret;
	PsnCommerce2NameInfo info;
	ret = SceNpCommerce2_3DF0BC8F(&res, &info);
	if (ret < 0)
		return ret;

	data->gender = info.gender;
	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, info.firstName, 1);
		sce_paf_swprintf(data->firstName, 33, L"%ls", ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);
	}
	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, info.lastName, 1);
		sce_paf_swprintf(data->lastName, 33, L"%ls", ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);
	}
	data->hasNameInfo = true;
	return 0;
}

static void resolveProvinceCityNames(PsnAccountData *data, const char *stateCode,
				     const char *cityCode, paf::wstring &outState,
				     paf::wstring &outCity)
{
	SceInt32 stateIdx = -1;
	if (data->provinces != NULL) {
		for (SceUInt32 i = 0; i < data->provinces->count; ++i) {
			if (sce_paf_strcmp(data->provinces->codes[i].c_str(), stateCode) == 0) {
				stateIdx = static_cast<SceInt32>(i);
				break;
			}
		}
	}
	if (stateIdx >= 0) {
		outState.assign(data->provinces->names[stateIdx].c_str());
	} else {
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, stateCode, 1);
		const wchar_t *w = ScePafMisc_53948F03(&enc);
		if (w != NULL)
			outState.assign(w);
		ScePafMisc_B45A7521(&enc);
	}

	SceInt32 cityIdx = -1;
	if (stateIdx >= 0 && data->provinces->cities != NULL) {
		PsnCityList &cities = data->provinces->cities[stateIdx];
		for (SceUInt32 i = 0; i < cities.count; ++i) {
			if (sce_paf_strcmp(cities.codes[i].c_str(), cityCode) == 0) {
				cityIdx = static_cast<SceInt32>(i);
				break;
			}
		}
		if (cityIdx >= 0) {
			outCity.assign(cities.names[cityIdx].c_str());
			return;
		}
	}
	paf::common::EncodedString enc;
	ScePafMisc_C11CB5E4(&enc, cityCode, 1);
	const wchar_t *w = ScePafMisc_53948F03(&enc);
	if (w != NULL)
		outCity.assign(w);
	ScePafMisc_B45A7521(&enc);
}

static SceInt32 parseAddressResult(PsnAccountData *data, const void *buf, SceSize size)
{
	PsnCommerce2AddressRes res;
	SceInt32 ret = SceNpCommerce2_027A054E(&res, buf, size);
	if (ret < 0)
		return ret;

	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, res.addr1, 1);
		sce_paf_swprintf(data->address1, 33, L"%ls", ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);
	}
	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, res.addr2, 1);
		sce_paf_swprintf(data->address2, 33, L"%ls", ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);
	}
	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, res.addr3, 1);
		sce_paf_swprintf(data->address3, 33, L"%ls", ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);
	}

	paf::wstring stateW;
	paf::wstring cityW;
	resolveProvinceCityNames(data, res.state, res.city, stateW, cityW);
	sce_paf_swprintf(data->state, 33, L"%ls", stateW.c_str());
	sce_paf_swprintf(data->city, 33, L"%ls", cityW.c_str());

	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, res.postalCode, 1);
		sce_paf_swprintf(data->postcode, 11, L"%ls", ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);
	}
	data->hasAddressInfo = true;
	return 0;
}

static SceInt32 parsePostalResult(PsnAccountData *data, const void *buf, SceSize size)
{
	PsnCommerce2PostalRes res;
	SceInt32 ret = SceNpCommerce2_9FB0D052(&res, buf, size);
	if (ret < 0)
		return ret;

	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, res.addr1, 1);
		sce_paf_swprintf(data->searchAddress1, 33, L"%ls", ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);
	}
	paf::wstring stateW;
	paf::wstring cityW;
	resolveProvinceCityNames(data, res.state, res.city, stateW, cityW);
	sce_paf_swprintf(data->searchState, 33, L"%ls", stateW.c_str());
	sce_paf_swprintf(data->searchCity, 33, L"%ls", cityW.c_str());
	data->hasSearchAddress = true;
	return 0;
}

struct PsnProfilePanelBlob {
	SceUInt32 color;
	SceInt32 type;
	SceInt32 id;
	char url[129];
};

static void applyPanelBlob(const PsnProfilePanelBlob *blob)
{
	SceUInt32 color = 0xFF989898u;
	if (blob->type != 0)
		color = swapBytes32(blob->color);
	s_panelColor = color;
	if (blob->type == 2 && sce_paf_strncmp(blob->url, "http", 4) == 0) {
		s_panelId = blob->id;
		sce_paf_strlcpy(s_panelUrl, blob->url, sizeof(s_panelUrl));
	} else {
		s_panelId = -1;
		s_panelUrl[0] = '\0';
	}
}

struct PsnProfileBlob {
	char onlineId[88];          /* +0x000 */
	char avatarUrl[132];        /* +0x058 */
	SceInt32 myLanguages[3];    /* +0x0DC */
	SceInt32 reservedLang;      /* +0x0E8 */
	SceInt32 avatarId;          /* +0x0EC */
	char aboutMe[64];           /* +0x0F0 */
	PsnProfilePanelBlob panel;  /* +0x130 */
	SceUInt8 reservedPanel[11];
	SceInt32 twitterRestricted; /* +0x1C0 */
};

static void applyProfileBlob(PsnAccountData *data, const void *rawProfile)
{
	const PsnProfileBlob *p = static_cast<const PsnProfileBlob *>(rawProfile);
	data->avatarId = p->avatarId;
	sce_paf_strlcpy(s_avatarUrl, p->avatarUrl, sizeof(s_avatarUrl));
	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, p->onlineId, 1);
		sce_paf_wcsncpy(s_onlineIdBuf, ScePafMisc_53948F03(&enc), 16);
		s_onlineIdBuf[16] = L'\0';
		ScePafMisc_B45A7521(&enc);
	}
	applyPanelBlob(&p->panel);
	data->myLanguages[0] = p->myLanguages[0];
	data->myLanguages[1] = p->myLanguages[1];
	data->myLanguages[2] = p->myLanguages[2];
	{
		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, p->aboutMe, 1);
		const wchar_t *w = ScePafMisc_53948F03(&enc);
		data->aboutMe.assign(w, (w != NULL) ? sce_paf_wcslen(w) : 0);
		ScePafMisc_B45A7521(&enc);
	}
	data->twitterRestricted = (p->twitterRestricted != 0);
	data->hasProfileInfo = true;
}

static void applyAvatarCategories(PsnAccountData *data, PsnHttpXmlRequest *req)
{
	if (s_accountData == NULL)
		return;
	SceUInt32 count = 0;
	void *rawData = NULL;
	psnHttpXmlGetCategoriesResult(req, &count, &rawData);

	PsnCategoryEntry defEntry;
	s_accountData->avatarCache.categories.resize(count, defEntry);
	const char *base = static_cast<const char *>(rawData);
	for (SceUInt32 i = 0; i < count; ++i) {
		const SceInt32 *idPtr = reinterpret_cast<const SceInt32 *>(base + i * 412);
		const char *nameStr = base + i * 412 + 8;
		s_accountData->avatarCache.categories[i].id = *idPtr;
		s_accountData->avatarCache.categories[i].name.assign(nameStr);
	}
	if (!data->hasPremiumAvatar) {
		paf::vector<PsnCategoryEntry> &cats = data->avatarCache.categories;
		for (paf::vector<PsnCategoryEntry>::iterator it = cats.begin(); it != cats.end(); ++it) {
			if (it->id == 99) {
				cats.erase(it);
				break;
			}
		}
	}
}

static void applyAvatarList(PsnAccountData *data, SceInt32 slotIdx, PsnHttpXmlRequest *req)
{
	SceInt32 catId = 0;
	SceInt32 startIndex = 0;
	void *idsPtr = NULL;
	void *urlsPtr = NULL;
	SceUInt32 maxCount = 0;
	SceUInt32 count = 0;
	SceInt32 hasMore = 0;
	psnHttpXmlGetAvatarListResult(req, &catId, &startIndex, &idsPtr, &urlsPtr,
				      &maxCount, &count, &hasMore);

	SceInt32 catPos = -1;
	for (SceUInt32 i = 0; i < data->avatarCache.categories.size(); ++i) {
		if (data->avatarCache.categories[i].id == catId) {
			catPos = static_cast<SceInt32>(i);
			break;
		}
	}
	if (catPos < 0)
		return;

	PsnCategoryEntry &cat = data->avatarCache.categories[catPos];
	cat.totalCount = count;
	cat.flags = static_cast<SceUInt8>((cat.flags | 1u) & ~2u);
	if (hasMore != 0)
		cat.flags |= 2u;

	data->avatarCache.slots[slotIdx].catId = catId;
	data->avatarCache.slots[slotIdx].startIndex = startIndex;
	data->avatarCache.slots[slotIdx].count = maxCount;

	const SceInt32 *ids = static_cast<const SceInt32 *>(idsPtr);
	const char *urls = static_cast<const char *>(urlsPtr);
	for (SceUInt32 i = 0; i < 64; ++i) {
		SceInt32 itemId = (i < count) ? ids[i] : 0;
		const char *itemUrl = (i < count) ? (urls + i * 128) : NULL;
		data->avatarCache.items[slotIdx][i].id = itemId;
		data->avatarCache.items[slotIdx][i].url.assign(itemUrl, (itemUrl != NULL) ? sce_paf_strlen(itemUrl) : 0);
	}
}

static void applyPanelCategories(PsnAccountData *, PsnHttpXmlRequest *req)
{
	if (s_accountData == NULL)
		return;
	SceUInt32 count = 0;
	void *rawData = NULL;
	psnHttpXmlGetCategoriesResult(req, &count, &rawData);

	PsnCategoryEntry defEntry;
	s_accountData->panelCache.categories.resize(count, defEntry);
	const char *base = static_cast<const char *>(rawData);
	for (SceUInt32 i = 0; i < count; ++i) {
		const SceInt32 *idPtr = reinterpret_cast<const SceInt32 *>(base + i * 412);
		const char *nameStr = base + i * 412 + 8;
		s_accountData->panelCache.categories[i].id = *idPtr;
		s_accountData->panelCache.categories[i].name.assign(nameStr);
	}
}

static void applyPanelList(PsnAccountData *data, SceInt32 slotIdx, PsnHttpXmlRequest *req)
{
	SceInt32 catId = 0;
	SceInt32 startIndex = 0;
	void *idsPtr = NULL;
	void *urlsPtr = NULL;
	void *colorsPtr = NULL;
	SceUInt32 maxCount = 0;
	SceUInt32 count = 0;
	psnHttpXmlGetPanelListResult(req, &catId, &startIndex, &idsPtr, &urlsPtr,
				     &colorsPtr, &maxCount, &count);

	SceInt32 catPos = -1;
	for (SceUInt32 i = 0; i < data->panelCache.categories.size(); ++i) {
		if (data->panelCache.categories[i].id == catId) {
			catPos = static_cast<SceInt32>(i);
			break;
		}
	}
	if (catPos < 0)
		return;

	PsnCategoryEntry &cat = data->panelCache.categories[catPos];
	cat.totalCount = count;
	cat.flags |= 1u;

	data->panelCache.slots[slotIdx].catId = catId;
	data->panelCache.slots[slotIdx].startIndex = startIndex;
	data->panelCache.slots[slotIdx].count = maxCount;

	const SceInt32 *ids = static_cast<const SceInt32 *>(idsPtr);
	const char *urls = static_cast<const char *>(urlsPtr);
	const SceUInt32 *colors = static_cast<const SceUInt32 *>(colorsPtr);
	for (SceUInt32 i = 0; i < 64; ++i) {
		SceInt32 itemId = (i < count) ? ids[i] : 0;
		const char *itemUrl = (i < count) ? (urls + i * 128) : NULL;
		SceUInt32 itemColor = (i < count) ? colors[i] : 0;
		data->panelCache.items[slotIdx][i].id = itemId;
		data->panelCache.items[slotIdx][i].url.assign(itemUrl, (itemUrl != NULL) ? sce_paf_strlen(itemUrl) : 0);
		data->panelCache.items[slotIdx][i].color = itemColor;
	}
}

/* ---- Concrete Commerce2 / HttpXml Callbacks (0x8106dd54..0x8106e766) ---- */

class AuthCommerce2Cb : public Commerce2CallbackBase {
public:
	explicit AuthCommerce2Cb(PsnAsyncCallback *cb) : Commerce2CallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, const void *buf, SceSize size)
	{
		if (s_accountData == NULL) {
			if (m_cb != NULL) {
				m_cb->onComplete(PSN_ERR_INVALID_STATE);
				delete m_cb;
				m_cb = NULL;
			}
			return PSN_ERR_INVALID_STATE;
		}
		if (result == 0) {
			result = parseAuthenticateResult(s_accountData, buf, size);
			if (result == 0) {
				applyLocaleToUi(s_accountLocale);
				SceNpCommerce2_145137BE(&s_commerceStatus);
				PsnAsyncCallback *cb = m_cb;
				m_cb = NULL;
				fetchProfileInfo(cb);
			}
		}
		return result;
	}
};

class DeleteSessionCb : public PsnCommerce2Callback {
public:
	explicit DeleteSessionCb(PsnAsyncCallback *cb) : m_cb(cb) {}
	virtual ~DeleteSessionCb()
	{
		if (m_cb != NULL)
			delete m_cb;
	}

	virtual void onCommerce2Complete(SceInt32, PsnCommerce2Request *, const void *, SceSize)
	{
		delete s_accountData;
		s_accountData = NULL;
		SceNpManager_1796CD2E();
		invalidateCommerceSession();
		refreshSignInState();
		applyLocaleToUi(static_cast<SceInt32>(s_savedFwLocale));
		if (m_cb != NULL)
			m_cb->onComplete(0);
	}

	PsnAsyncCallback *m_cb;
};

class GetSupportedCountriesCb : public Commerce2CallbackBase {
public:
	explicit GetSupportedCountriesCb(PsnAsyncCallback *cb) : Commerce2CallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, const void *buf, SceSize size)
	{
		if (result == 0)
			return parseSupportedLanguages(s_accountData, buf, size);
		return result;
	}
};

class SetAccountLanguageCb : public Commerce2CallbackBase {
public:
	SetAccountLanguageCb(PsnAsyncCallback *cb, SceInt32 locale)
		: Commerce2CallbackBase(cb), m_locale(locale) {}
	virtual SceInt32 handleResponse(SceInt32 result, const void *, SceSize)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			SceNpManager_BB384A4D();
			invalidateCommerceSession();
			clearProvinces(s_accountData);
			const char *code = (static_cast<SceUInt32>(m_locale) < 20u) ? kNpLanguageCodes[m_locale] : NULL;
			sce_paf_strncpy(s_accountData->langStr, code, 6);
			s_accountLocale = m_locale;
			applyLocaleToUi(m_locale);
		}
		return result;
	}

	SceInt32 m_locale;
};

class SetLoginIdCb : public Commerce2CallbackBase {
public:
	SetLoginIdCb(PsnAsyncCallback *cb, const paf::wstring &loginId)
		: Commerce2CallbackBase(cb)
	{
		paf::common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, loginId, 2);
		const char *utf8 = ScePafMisc_A7C6AF5C(&enc);
		m_loginId.assign(utf8, (utf8 != NULL) ? sce_paf_strlen(utf8) : 0);
		ScePafMisc_B45A7521(&enc);
	}

	virtual SceInt32 handleResponse(SceInt32 result, const void *, SceSize)
	{
		if (result == 0 || result == static_cast<SceInt32>(0x80551072u)) {
			if (result == static_cast<SceInt32>(0x80551072u))
				SceNpManager_BB384A4D();
			invalidateCommerceSession();
			if (s_accountData != NULL) {
				paf::common::EncodedString enc;
				ScePafMisc_C11CB5E4(&enc, m_loginId.c_str(), 1);
				sce_paf_swprintf(s_accountData->masterSigninId, 64, L"%ls", ScePafMisc_53948F03(&enc));
				ScePafMisc_B45A7521(&enc);

				char buf[68];
				sce_paf_memset(buf, 0, sizeof(buf));
				sce_paf_strncpy(buf, m_loginId.c_str(), 65);
				SceInt32 ret = SceNpManager_6CDB2AEC(buf, 0, 0);
				if (ret < 0)
					result = ret;
			} else {
				result = PSN_ERR_INVALID_STATE;
			}
		}
		return result;
	}

	paf::string m_loginId;
};

class UpdatePasswordCb : public Commerce2CallbackBase {
public:
	UpdatePasswordCb(PsnAsyncCallback *cb, const paf::wstring &newPw, const paf::wstring &oldPw)
		: Commerce2CallbackBase(cb)
	{
		paf::common::EncodedString encNew;
		ScePafMisc_7709D1B2(&encNew, newPw, 2);
		const char *n = ScePafMisc_A7C6AF5C(&encNew);
		m_newPw.assign(n, (n != NULL) ? sce_paf_strlen(n) : 0);
		ScePafMisc_B45A7521(&encNew);

		paf::common::EncodedString encOld;
		ScePafMisc_7709D1B2(&encOld, oldPw, 2);
		const char *o = ScePafMisc_A7C6AF5C(&encOld);
		m_oldPw.assign(o, (o != NULL) ? sce_paf_strlen(o) : 0);
		ScePafMisc_B45A7521(&encOld);
	}

	virtual SceInt32 handleResponse(SceInt32 result, const void *, SceSize)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			paf::common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, m_newPw.c_str(), 1);
			const wchar_t *w = ScePafMisc_53948F03(&enc);
			if (w != NULL)
				s_accountData->verifiedPassword.assign(w);
			ScePafMisc_B45A7521(&enc);
			return 0;
		}
		return result;
	}

	paf::string m_newPw;
	paf::string m_oldPw;
};

class VerifyPasswordCb : public Commerce2CallbackBase {
public:
	VerifyPasswordCb(PsnAsyncCallback *cb, const paf::string &pw)
		: Commerce2CallbackBase(cb), m_pw(pw) {}

	virtual SceInt32 handleResponse(SceInt32 result, const void *, SceSize)
	{
		if (result != 0) {
			if (result == static_cast<SceInt32>(0x80551014u))
				return PSN_ERR_WRONG_PASSWORD;
			return result;
		}
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		paf::common::EncodedString enc;
		ScePafMisc_09BAD2FF(&enc, m_pw, 1);
		const wchar_t *w = ScePafMisc_53948F03(&enc);
		if (w != NULL)
			s_accountData->verifiedPassword.assign(w);
		ScePafMisc_B45A7521(&enc);
		return 0;
	}

	paf::string m_pw;
};

class GetProvincesCb : public Commerce2CallbackBase {
public:
	explicit GetProvincesCb(PsnAsyncCallback *cb) : Commerce2CallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, const void *buf, SceSize size)
	{
		if (s_accountData == NULL)
			result = PSN_ERR_INVALID_STATE;
		else if (result == 0)
			result = parseProvinces(s_accountData, buf, size);
		if (result == static_cast<SceInt32>(0x80551004u))
			return 0;
		return result;
	}
};

class GetNameCb : public Commerce2CallbackBase {
public:
	explicit GetNameCb(PsnAsyncCallback *cb) : Commerce2CallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, const void *buf, SceSize size)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0)
			return parseNameResult(s_accountData, buf, size);
		return result;
	}
};

class SetNameCb : public Commerce2CallbackBase {
public:
	explicit SetNameCb(PsnAsyncCallback *cb) : Commerce2CallbackBase(cb)
	{
		ScePafMisc_D1E648EF(&m_first);
		ScePafMisc_D1E648EF(&m_last);
	}
	virtual ~SetNameCb()
	{
		ScePafMisc_B45A7521(&m_last);
		ScePafMisc_B45A7521(&m_first);
	}

	virtual SceInt32 handleResponse(SceInt32 result, const void *, SceSize)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			sce_paf_swprintf(s_accountData->firstName, 33, L"%ls", ScePafMisc_53948F03(&m_first));
			sce_paf_swprintf(s_accountData->lastName, 33, L"%ls", ScePafMisc_53948F03(&m_last));
		}
		return result;
	}

	paf::common::EncodedString m_first;
	paf::common::EncodedString m_last;
};

class GetAddressCb : public Commerce2CallbackBase {
public:
	explicit GetAddressCb(PsnAsyncCallback *cb) : Commerce2CallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, const void *buf, SceSize size)
	{
		if (result == 0)
			return parseAddressResult(s_accountData, buf, size);
		return result;
	}
};

class SearchPostalCb : public Commerce2CallbackBase {
public:
	SearchPostalCb(PsnAsyncCallback *cb, const paf::wstring &postal)
		: Commerce2CallbackBase(cb)
	{
		paf::common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, postal, 2);
		const char *utf8 = ScePafMisc_A7C6AF5C(&enc);
		m_postal.assign(utf8, (utf8 != NULL) ? sce_paf_strlen(utf8) : 0);
		ScePafMisc_B45A7521(&enc);
		SceSize pos = m_postal.find("-");
		if (pos != paf::string::npos)
			m_postal.erase(pos, 1);
	}

	virtual SceInt32 handleResponse(SceInt32 result, const void *buf, SceSize size)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0)
			return parsePostalResult(s_accountData, buf, size);
		return result;
	}

	paf::string m_postal;
};

class SetAddressCb : public Commerce2CallbackBase {
public:
	SetAddressCb(PsnAsyncCallback *cb, const paf::wstring &addr1, const paf::wstring &addr2,
		     const paf::wstring &addr3, const paf::wstring &city,
		     const paf::wstring &state, const paf::wstring &postal)
		: Commerce2CallbackBase(cb)
	{
		ScePafMisc_7709D1B2(&m_addr1, addr1, 2);
		ScePafMisc_7709D1B2(&m_addr2, addr2, 2);
		ScePafMisc_7709D1B2(&m_addr3, addr3, 2);
		ScePafMisc_7709D1B2(&m_cityDisplay, city, 2);
		ScePafMisc_D1E648EF(&m_cityCode);
		ScePafMisc_7709D1B2(&m_stateDisplay, state, 2);
		ScePafMisc_D1E648EF(&m_stateCode);
		ScePafMisc_7709D1B2(&m_postal, postal, 2);
		sce_paf_memset(&m_param, 0, sizeof(m_param));

		SceInt32 stateIdx = -1;
		PsnProvinceList *provs = s_accountData->provinces;
		if (provs != NULL) {
			for (SceUInt32 i = 0; i < provs->count; ++i) {
				if (sce_paf_wcscmp(provs->names[i].c_str(), state.c_str()) == 0) {
					stateIdx = static_cast<SceInt32>(i);
					break;
				}
			}
		}
		if (stateIdx >= 0)
			ScePafMisc_E75B0F78(&m_stateCode, provs->codes[stateIdx], 1);
		else
			ScePafMisc_EA362AC1(&m_stateCode, state, 2);

		SceInt32 cityIdx = -1;
		if (stateIdx >= 0 && provs->cities != NULL) {
			PsnCityList &cities = provs->cities[stateIdx];
			for (SceUInt32 i = 0; i < cities.count; ++i) {
				if (sce_paf_wcscmp(cities.names[i].c_str(), city.c_str()) == 0) {
					cityIdx = static_cast<SceInt32>(i);
					break;
				}
			}
			if (cityIdx >= 0)
				ScePafMisc_E75B0F78(&m_cityCode, cities.codes[cityIdx], 1);
			else
				ScePafMisc_EA362AC1(&m_cityCode, city, 2);
		} else {
			ScePafMisc_EA362AC1(&m_cityCode, city, 2);
		}

		m_param.addr1 = ScePafMisc_A7C6AF5C(&m_addr1);
		m_param.addr1Len = ScePafMisc_40753A45(&m_addr1);
		m_param.addr2 = ScePafMisc_A7C6AF5C(&m_addr2);
		m_param.addr2Len = ScePafMisc_40753A45(&m_addr2);
		m_param.addr3 = ScePafMisc_A7C6AF5C(&m_addr3);
		m_param.addr3Len = ScePafMisc_40753A45(&m_addr3);
		m_param.city = ScePafMisc_A7C6AF5C(&m_cityCode);
		m_param.cityLen = ScePafMisc_40753A45(&m_cityDisplay);
		m_param.state = ScePafMisc_A7C6AF5C(&m_stateCode);
		m_param.stateLen = ScePafMisc_40753A45(&m_stateDisplay);
		m_param.postalCode = ScePafMisc_A7C6AF5C(&m_postal);
		m_param.postalCodeLen = ScePafMisc_40753A45(&m_postal);
	}

	virtual ~SetAddressCb()
	{
		ScePafMisc_B45A7521(&m_postal);
		ScePafMisc_B45A7521(&m_stateCode);
		ScePafMisc_B45A7521(&m_stateDisplay);
		ScePafMisc_B45A7521(&m_cityCode);
		ScePafMisc_B45A7521(&m_cityDisplay);
		ScePafMisc_B45A7521(&m_addr3);
		ScePafMisc_B45A7521(&m_addr2);
		ScePafMisc_B45A7521(&m_addr1);
	}

	virtual SceInt32 handleResponse(SceInt32 result, const void *, SceSize)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			sce_paf_swprintf(s_accountData->address1, 33, L"%ls", ScePafMisc_53948F03(&m_addr1));
			sce_paf_swprintf(s_accountData->address2, 33, L"%ls", ScePafMisc_53948F03(&m_addr2));
			sce_paf_swprintf(s_accountData->address3, 33, L"%ls", ScePafMisc_53948F03(&m_addr3));
			sce_paf_swprintf(s_accountData->city, 33, L"%ls", ScePafMisc_53948F03(&m_cityDisplay));
			sce_paf_swprintf(s_accountData->state, 33, L"%ls", ScePafMisc_53948F03(&m_stateDisplay));
			sce_paf_swprintf(s_accountData->postcode, 11, L"%ls", ScePafMisc_53948F03(&m_postal));
		}
		return result;
	}

	PsnCommerce2SetAddrParam m_param;
	paf::common::EncodedString m_addr1;
	paf::common::EncodedString m_addr2;
	paf::common::EncodedString m_addr3;
	paf::common::EncodedString m_cityDisplay;
	paf::common::EncodedString m_cityCode;
	paf::common::EncodedString m_stateDisplay;
	paf::common::EncodedString m_stateCode;
	paf::common::EncodedString m_postal;
};

class GetOptinCb : public Commerce2CallbackBase {
public:
	explicit GetOptinCb(PsnAsyncCallback *cb) : Commerce2CallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, const void *buf, SceSize size)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			PsnCommerce2OptinRes res;
			result = SceNpCommerce2_F762E758(&res, buf, size);
			if (result >= 0) {
				PsnCommerce2OptinInfo info;
				result = SceNpCommerce2_447274CD(&res, &info);
				if (result >= 0) {
					s_accountData->optin = info.optin;
					s_accountData->optinPartner = info.optinPartner;
					s_accountData->hasOptinInfo = true;
					result = 0;
				}
			}
		}
		return result;
	}
};

class SetOptinCb : public Commerce2CallbackBase {
public:
	SetOptinCb(PsnAsyncCallback *cb, SceInt32 optin, SceInt32 optinPartner)
		: Commerce2CallbackBase(cb), m_optin(optin), m_optinPartner(optinPartner) {}
	virtual SceInt32 handleResponse(SceInt32 result, const void *, SceSize)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			s_accountData->optin = m_optin;
			s_accountData->optinPartner = m_optinPartner;
		}
		return result;
	}

	SceInt32 m_optin;
	SceInt32 m_optinPartner;
};

class SetSubControlsCb : public Commerce2CallbackBase {
public:
	SetSubControlsCb(PsnAsyncCallback *cb, SceInt32 subIdx, const wchar_t *subId,
			 bool contentRestrict, bool chatRestrict, bool hasLimit, SceInt32 limit)
		: Commerce2CallbackBase(cb), m_subIdx(subIdx),
		  m_contentRestrict(contentRestrict), m_chatRestrict(chatRestrict),
		  m_hasLimit(hasLimit), m_limit(limit)
	{
		ScePafMisc_DCBA2BD4(&m_subId, subId, 2);
	}
	virtual ~SetSubControlsCb()
	{
		ScePafMisc_B45A7521(&m_subId);
	}

	virtual SceInt32 handleResponse(SceInt32 result, const void *, SceSize)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			invalidateCommerceSession();
			PsnSubaccountEntry &e = s_accountData->subaccounts[m_subIdx];
			e.contentRestrict = m_contentRestrict;
			e.chatRestrict = m_chatRestrict;
			e.hasPurchaseLimit = m_hasLimit;
			e.purchaseLimit = m_limit;
		}
		return result;
	}

	SceInt32 m_subIdx;
	paf::common::EncodedString m_subId;
	bool m_contentRestrict;
	bool m_chatRestrict;
	bool m_hasLimit;
	SceInt32 m_limit;
};

class ResetSubPasswordCb : public Commerce2CallbackBase {
public:
	ResetSubPasswordCb(PsnAsyncCallback *cb, const wchar_t *subId, const paf::wstring &newPw)
		: Commerce2CallbackBase(cb)
	{
		ScePafMisc_DCBA2BD4(&m_subId, subId, 2);
		ScePafMisc_7709D1B2(&m_newPw, newPw, 2);
	}
	virtual ~ResetSubPasswordCb()
	{
		ScePafMisc_B45A7521(&m_newPw);
		ScePafMisc_B45A7521(&m_subId);
	}

	paf::common::EncodedString m_subId;
	paf::common::EncodedString m_newPw;
};

class GetEncPasswordCb : public Commerce2CallbackBase {
public:
	GetEncPasswordCb(PsnAsyncCallback *cb, SceInt32 contentType, bool activate)
		: Commerce2CallbackBase(cb), m_contentType(contentType), m_activate(activate) {}
	virtual SceInt32 handleResponse(SceInt32 result, const void *buf, SceSize size)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			s_accountData->encryptedPassword.assign(NULL, 0);
			PsnCommerce2EncPwRes res;
			result = SceNpCommerce2_5953F48D(&res, buf, size);
			if (result >= 0) {
				const char *pw = res.encPassword;
				s_accountData->encryptedPassword.assign(pw, (pw != NULL) ? sce_paf_strlen(pw) : 0);
				result = 0;
			}
			if (result == 0) {
				PsnAsyncCallback *cb = m_cb;
				m_cb = NULL;
				startDrmJob(cb, m_contentType, m_activate);
			}
		}
		return result;
	}

	SceInt32 m_contentType;
	bool m_activate;
};

/* ---- Concrete HttpXml Callbacks ---- */

class GetProfileXmlCb : public HttpXmlCallbackBase {
public:
	explicit GetProfileXmlCb(PsnAsyncCallback *cb) : HttpXmlCallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, PsnHttpXmlRequest *req)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			void *profile = NULL;
			psnHttpXmlGetProfileResult(req, &profile);
			applyProfileBlob(s_accountData, profile);
		}
		return result;
	}
};

class GetAvatarCatsXmlCb : public HttpXmlCallbackBase {
public:
	explicit GetAvatarCatsXmlCb(PsnAsyncCallback *cb) : HttpXmlCallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, PsnHttpXmlRequest *req)
	{
		if (result == 0) {
			if (s_accountData == NULL)
				return PSN_ERR_INVALID_STATE;
			applyAvatarCategories(s_accountData, req);
		}
		return result;
	}
};

class GetAvatarListXmlCb : public HttpXmlCallbackBase {
public:
	GetAvatarListXmlCb(PsnAsyncCallback *cb, SceInt32 slotIdx)
		: HttpXmlCallbackBase(cb), m_slotIdx(slotIdx) {}
	virtual SceInt32 handleResponse(SceInt32 result, PsnHttpXmlRequest *req)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0)
			applyAvatarList(s_accountData, m_slotIdx, req);
		return result;
	}

	SceInt32 m_slotIdx;
};

class SetAvatarXmlCb : public HttpXmlCallbackBase {
public:
	explicit SetAvatarXmlCb(PsnAsyncCallback *cb) : HttpXmlCallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, PsnHttpXmlRequest *req)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			SceInt32 avatarId = 0;
			const char *url = NULL;
			psnHttpXmlGetSetAvatarResult(req, &avatarId, &url);
			s_accountData->avatarId = avatarId;
			sce_paf_strlcpy(s_avatarUrl, url, sizeof(s_avatarUrl));
		}
		return result;
	}
};

class GetPanelCatsXmlCb : public HttpXmlCallbackBase {
public:
	explicit GetPanelCatsXmlCb(PsnAsyncCallback *cb) : HttpXmlCallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, PsnHttpXmlRequest *req)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0)
			applyPanelCategories(s_accountData, req);
		return result;
	}
};

class GetPanelListXmlCb : public HttpXmlCallbackBase {
public:
	GetPanelListXmlCb(PsnAsyncCallback *cb, SceInt32 slotIdx)
		: HttpXmlCallbackBase(cb), m_slotIdx(slotIdx) {}
	virtual SceInt32 handleResponse(SceInt32 result, PsnHttpXmlRequest *req)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0)
			applyPanelList(s_accountData, m_slotIdx, req);
		return result;
	}

	SceInt32 m_slotIdx;
};

class UpdateProfileXmlCb : public HttpXmlCallbackBase {
public:
	explicit UpdateProfileXmlCb(PsnAsyncCallback *cb) : HttpXmlCallbackBase(cb) {}
	virtual SceInt32 handleResponse(SceInt32 result, PsnHttpXmlRequest *req)
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		if (result == 0) {
			void *profile = NULL;
			psnHttpXmlGetUpdateProfileResult(req, &profile);
			applyProfileBlob(s_accountData, profile);
		}
		return result;
	}
};

static void fetchProfileInfo(PsnAsyncCallback *cb)
{
	if (s_accountData->hasProfileInfo || s_isNpDebugEnv) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	psnHttpXmlResetState();
	psnHttpXmlEnqueue(psnHttpXmlCreateGetProfile(3), new GetProfileXmlCb(cb));
}

/* ---- NSX / Avatar XML Helpers (0x8106c87c..0x8106d83c) ---- */

static bool checkXmlDateRange(const bXCe::Dom::Document *doc, BxceNodeId node,
			      const char *fromAttr, const char *untilAttr, bool requireBoth)
{
	const char *fromStr = doc->getAttribute(node, fromAttr);
	const char *untilStr = doc->getAttribute(node, untilAttr);
	paf::string fromVal(fromStr ? fromStr : "");
	paf::string untilVal(untilStr ? untilStr : "");

	if (requireBoth && (fromVal.empty() || untilVal.empty()))
		return false;

	paf::datetime::DateTime now(0, 0, 0, 0, 0, 0, 0);
	paf::datetime::DateTime bound(0, 0, 0, 0, 0, 0, 0);
	SceRtcTick tick;
	if (sceRtcGetCurrentAdNetworkTick(&tick) >= 0) {
		SceUInt64 t = tick.tick;
		now = paf::datetime::DateTime::ConvertRtcTickToDateTime(&t);
	} else {
		now = paf::datetime::DateTime::UTC();
	}

	if (!fromVal.empty()) {
		bound = paf::datetime::DateTime::ParseRFC3339(fromVal.c_str());
		if (now < bound)
			return false;
	}
	if (!untilVal.empty()) {
		bound = paf::datetime::DateTime::ParseRFC3339(untilVal.c_str());
		if (bound < now)
			return false;
	}
	return true;
}

static bool checkXmlCountry(const bXCe::Dom::Document *doc, BxceNodeId node)
{
	const char *acctCountry = (s_accountData != NULL && s_accountData->loaded)
		? s_accountData->countryStr : "";
	bool matched = false;
	bXCe::Dom::NodeList *list = doc->getElementsByTagName(node, "cntry");
	if (list != NULL) {
		SceInt32 len = list->getLength();
		for (SceInt32 i = 0; i < len; ++i) {
			BxceNodeId child = doc->getFirstChild(list->item(i));
			const char *text = doc->getText(child);
			if (sce_paf_strcmp(text, "all") == 0 || sce_paf_strcasecmp(text, acctCountry) == 0) {
				matched = true;
				break;
			}
		}
		delete list;
	}
	return matched;
}

static bool checkXmlLanguage(const bXCe::Dom::Document *doc, BxceNodeId node)
{
	SceInt32 langIdx = -1;
	if (static_cast<SceUInt32>(s_accountLocale) < 20u && kNpLanguageCodes[s_accountLocale] != NULL) {
		const char *cur = kNpLanguageCodes[s_accountLocale];
		for (SceInt32 i = 0; i < 20; ++i) {
			if (sce_paf_strcmp(kNpLanguageCodes[i], cur) == 0) {
				langIdx = i;
				break;
			}
		}
	}
	char langNum[4];
	sce_paf_snprintf(langNum, 3, "%d", langIdx);

	bool matched = false;
	bXCe::Dom::NodeList *list = doc->getElementsByTagName(node, "lang");
	if (list != NULL) {
		SceInt32 len = list->getLength();
		for (SceInt32 i = 0; i < len; ++i) {
			BxceNodeId child = doc->getFirstChild(list->item(i));
			const char *text = doc->getText(child);
			if (sce_paf_strcmp(text, "all") == 0 || sce_paf_strcmp(text, langNum) == 0) {
				matched = true;
				break;
			}
		}
		delete list;
	}
	return matched;
}

static bool isIgnorableXmlHttpError(SceInt32 err)
{
	return err == static_cast<SceInt32>(0x80436007u) ||
	       err == static_cast<SceInt32>(0x80AF50B3u) ||
	       err == static_cast<SceInt32>(0x80AF50B4u);
}

__attribute__((always_inline)) static inline char *extractNsxMaterialBase64(const char *xml, const char *ltId,
				      const char *spcId, const char *dataType)
{
	bXCe::Dom::DocumentBuilder *builder = new bXCe::Dom::DocumentBuilder();
	bXCe::Dom::Document *doc = NULL;
	bXCe::Dom::NodeList *mtrlList = NULL;
	char *b64Copy = NULL;

	if (builder->initialize() == 0) {
		builder->setSkipIgnorableWhiteSpace(true);
		if (builder->setSkipIgnorableText(true) == 0 &&
		    builder->parse(xml, static_cast<int>(sce_paf_strlen(xml)), true) == 0) {
			doc = new bXCe::Dom::Document(builder->getDocument());
			BxceNodeId cur = doc->getRoot();

			bXCe::Dom::NodeList *nsxList = doc->getElementsByTagName(cur, "nsx");
			if (nsxList != NULL) {
				for (SceInt32 i = 0; i < nsxList->getLength(); ++i) {
					if (sce_paf_strcmp(doc->getAttribute(nsxList->item(i), "lt-id"), ltId) == 0) {
						cur = nsxList->item(i);
						break;
					}
				}
				delete nsxList;
			}
			if (cur != 0) {
				bXCe::Dom::NodeList *spcList = doc->getElementsByTagName(cur, "spc");
				if (spcList != NULL) {
					for (SceInt32 i = 0; i < spcList->getLength(); ++i) {
						if (sce_paf_strcmp(doc->getAttribute(spcList->item(i), "id"), spcId) == 0) {
							cur = spcList->item(i);
							break;
						}
					}
					delete spcList;
				}
			}
			if (cur != 0) {
				mtrlList = doc->getElementsByTagName(cur, "mtrl");
				if (mtrlList != NULL) {
					for (SceInt32 i = 0; i < mtrlList->getLength(); ++i) {
						BxceNodeId mtrl = mtrlList->item(i);
						if (mtrl == 0)
							break;
						if (checkXmlDateRange(doc, mtrl, "from", "until", false) &&
						    checkXmlCountry(doc, mtrl) &&
						    checkXmlLanguage(doc, mtrl)) {
							BxceNodeId dataNode = mtrl;
							bXCe::Dom::NodeList *dataList = doc->getElementsByTagName(mtrl, "data");
							if (dataList != NULL) {
								for (SceInt32 j = 0; j < dataList->getLength(); ++j) {
									if (sce_paf_strcmp(doc->getAttribute(dataList->item(j), "type"), dataType) == 0) {
										dataNode = dataList->item(j);
										break;
									}
								}
								delete dataList;
							}
							BxceNodeId child = doc->getFirstChild(dataNode);
							const char *txt = doc->getText(child);
							if (txt != NULL) {
								SceSize len = sce_paf_strlen(txt) + 1;
								if (len < 0x40000u) {
									b64Copy = new char[len];
									sce_paf_strlcpy(b64Copy, txt, len);
								}
							}
							break;
						}
					}
				}
			}
		}
	}

	delete mtrlList;
	if (doc != NULL) {
		doc->terminate();
		delete doc;
	}
	if (builder != NULL) {
		builder->terminate();
		delete builder;
	}
	return b64Copy;
}

class NsxGlobalXmlCb : public PsnHttpCallback {
public:
	explicit NsxGlobalXmlCb(PsnAsyncCallback *cb) : m_cb(cb) {}
	virtual void onHttpComplete(SceInt32 result, const void *data, SceSize)
	{
		if (result < 0) {
			if (isIgnorableXmlHttpError(result))
				result = 0;
			if (m_cb != NULL) {
				m_cb->onComplete(result);
				delete m_cb;
			}
			return;
		}
		if (s_accountData == NULL) {
			if (m_cb != NULL) {
				m_cb->onComplete(PSN_ERR_INVALID_STATE);
				delete m_cb;
			}
			return;
		}

		char *base64Str = (data != NULL)
			? extractNsxMaterialBase64(static_cast<const char *>(data), "128", "32769", "33")
			: NULL;
		if (base64Str != NULL) {
			SceSize base64Len = sce_paf_strlen(base64Str);
			char *decoded = new char[(base64Len & ~3u) - (base64Len >> 2) + 1u];
			SceInt32 decLen = sceBase64Decoder(decoded, base64Str, base64Len);
			delete[] base64Str;

			bXCe::Dom::DocumentBuilder *builder = new bXCe::Dom::DocumentBuilder();
			bXCe::Dom::Document *doc = NULL;
			bXCe::Dom::NodeList *list = NULL;
			if (builder->initialize() == 0) {
				builder->setSkipIgnorableWhiteSpace(true);
				if (builder->setSkipIgnorableText(true) == 0 &&
				    builder->parse(decoded, decLen, true) == 0) {
					doc = new bXCe::Dom::Document(builder->getDocument());
					list = doc->getElementsByTagName(doc->getRoot(), "cntryinfo");
					if (list != NULL && list->getLength() != 0) {
						BxceNodeId item = list->item(0);
						s_accountData->hasGlobalXml = true;
						s_accountData->isPsmAvailable = checkXmlDateRange(
							doc, item, "psm_available_from", "psm_available_until", true);
					}
				}
			}
			delete[] decoded;
			delete list;
			if (doc != NULL) {
				doc->terminate();
				delete doc;
			}
			if (builder != NULL) {
				builder->terminate();
				delete builder;
			}
		}

		if (m_cb != NULL) {
			m_cb->onComplete(result);
			delete m_cb;
		}
	}

	PsnAsyncCallback *m_cb;
};

class NsxEmailVerifyXmlCb : public PsnHttpCallback {
public:
	explicit NsxEmailVerifyXmlCb(PsnAsyncCallback *cb) : m_cb(cb) {}
	virtual void onHttpComplete(SceInt32 result, const void *data, SceSize)
	{
		if (s_accountData == NULL) {
			if (m_cb != NULL) {
				m_cb->onComplete(PSN_ERR_INVALID_STATE);
				delete m_cb;
			}
			return;
		}
		s_accountData->hasEmailVerifyXml = false;
		if (result < 0) {
			if (isIgnorableXmlHttpError(result))
				result = 0;
			if (m_cb != NULL) {
				m_cb->onComplete(result);
				delete m_cb;
			}
			return;
		}

		char *base64Str = (data != NULL)
			? extractNsxMaterialBase64(static_cast<const char *>(data), "148", "36893", "144")
			: NULL;
		if (base64Str != NULL) {
			SceSize base64Len = sce_paf_strlen(base64Str);
			char *decoded = new char[(base64Len & ~3u) - (base64Len >> 2) + 1u];
			SceInt32 decLen = sceBase64Decoder(decoded, base64Str, base64Len);
			delete[] base64Str;

			bXCe::Dom::DocumentBuilder *builder = new bXCe::Dom::DocumentBuilder();
			bXCe::Dom::Document *doc = NULL;
			bXCe::Dom::NodeList *list = NULL;
			if (builder->initialize() == 0) {
				builder->setSkipIgnorableWhiteSpace(true);
				if (builder->setSkipIgnorableText(true) == 0 &&
				    builder->parse(decoded, decLen, true) == 0) {
					doc = new bXCe::Dom::Document(builder->getDocument());
					list = doc->getElementsByTagName(doc->getRoot(), "email-verification");
					if (list != NULL && list->getLength() != 0)
						s_accountData->hasEmailVerifyXml = true;
				}
			}
			delete[] decoded;
			delete list;
			if (doc != NULL) {
				doc->terminate();
				delete doc;
			}
			if (builder != NULL) {
				builder->terminate();
				delete builder;
			}
		}

		if (m_cb != NULL) {
			m_cb->onComplete(result);
			delete m_cb;
		}
	}

	PsnAsyncCallback *m_cb;
};

class AvatarXmlCb : public PsnHttpCallback {
public:
	explicit AvatarXmlCb(PsnAsyncCallback *cb) : m_cb(cb) {}
	virtual void onHttpComplete(SceInt32 result, const void *data, SceSize)
	{
		s_isAvatarXmlBusy = false;
		if (result < 0) {
			if (isIgnorableXmlHttpError(result))
				result = 0;
			if (m_cb != NULL) {
				m_cb->onComplete(result);
				delete m_cb;
			}
			return;
		}
		if (data != NULL && s_accountData != NULL) {
			const char *xml = static_cast<const char *>(data);
			bXCe::Dom::DocumentBuilder *builder = new bXCe::Dom::DocumentBuilder();
			bXCe::Dom::Document *doc = NULL;
			bXCe::Dom::NodeList *list = NULL;
			if (builder->initialize() == 0) {
				builder->setSkipIgnorableWhiteSpace(true);
				if (builder->setSkipIgnorableText(true) == 0 &&
				    builder->parse(xml, static_cast<int>(sce_paf_strlen(xml)), true) == 0) {
					doc = new bXCe::Dom::Document(builder->getDocument());
					list = doc->getElementsByTagName(doc->getRoot(), "premium-avatar");
					if (list != NULL && list->getLength() != 0) {
						const char *typeAttr = doc->getAttribute(list->item(0), "type");
						s_accountData->hasAvatarXml = true;
						s_accountData->hasPremiumAvatar = (sce_paf_strcmp(typeAttr, "0") != 0);
					}
				}
			}
			delete list;
			if (doc != NULL) {
				doc->terminate();
				delete doc;
			}
			if (builder != NULL) {
				builder->terminate();
				delete builder;
			}
		}
		if (m_cb != NULL) {
			m_cb->onComplete(result);
			delete m_cb;
		}
	}

	PsnAsyncCallback *m_cb;
};

/* ---- Paged Cache Helper (0x8106a206) ---- */

typedef void (*PsnPageFetchFn)(SceInt32 slotIdx, SceUInt32 catIdx, SceInt32 pageIdx, PsnAsyncCallback *cb);

static void requestCacheRange(SceUInt32 catIdx, SceUInt32 startIdx, SceUInt32 endIdx,
			      PsnAsyncCallback *cb, PsnCategoryCacheBase *cache,
			      PsnPageFetchFn fetchFn)
{
	SceInt32 catId = cache->categories[catIdx].id;
	SceUInt32 totalCount = 0;
	if (catIdx < cache->categories.size() && (cache->categories[catIdx].flags & 1u) != 0)
		totalCount = cache->categories[catIdx].totalCount;

	SceInt32 maxPage = (totalCount != 0) ? static_cast<SceInt32>((totalCount - 1u) >> 6) : 0;
	SceInt32 pStart = static_cast<SceInt32>(startIdx >> 6);
	SceInt32 pEnd = static_cast<SceInt32>(endIdx >> 6);
	SceInt32 pPrev = (pStart > 1) ? (pStart - 1) : 0;
	SceInt32 pNext = (pEnd + 1 < maxPage) ? (pEnd + 1) : maxPage;

	SceInt32 targetPage = -1;
	SceInt32 pages[4] = { pStart, pEnd, pPrev, pNext };
	for (SceInt32 p = 0; p < 4; ++p) {
		bool found = false;
		for (SceInt32 s = 0; s < 4; ++s) {
			if (cache->slots[s].catId == catId &&
			    cache->slots[s].count != 0 &&
			    cache->slots[s].startIndex == (pages[p] << 6)) {
				found = true;
				break;
			}
		}
		if (!found) {
			targetPage = pages[p];
			break;
		}
	}

	if (targetPage < 0) {
		if (cb != NULL)
			delete cb;
		return;
	}

	for (SceInt32 s = 0; s < 4; ++s) {
		SceInt32 slotPage = cache->slots[s].startIndex / 64;
		if (cache->slots[s].count == 0 ||
		    cache->slots[s].catId != catId ||
		    slotPage < pPrev || slotPage > pNext) {
			fetchFn(s, catIdx, targetPage, cb);
			return;
		}
	}

	if (cb != NULL) {
		cb->onComplete(PSN_ERR_INVALID_STATE);
		delete cb;
	}
}

static void fetchAvatarPage(SceInt32 slotIdx, SceUInt32 catIdx, SceInt32 pageIdx, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	SceInt32 catId = (catIdx < s_accountData->avatarCache.categories.size())
		? s_accountData->avatarCache.categories[catIdx].id : 0;
	SceInt32 authReqId = -1;
	SceInt32 entitlementId = 0;
	if (s_accountData->hasPremiumAvatar && (catId == 0 || catId == 99)) {
		authReqId = s_npAuthReqId;
		entitlementId = s_accountData->authEntitlementId;
	}
	PsnHttpXmlRequest *req = psnHttpXmlCreateGetAvatarList(
		catId, 3, pageIdx << 6, 64, authReqId, entitlementId);
	psnHttpXmlEnqueue(req, new GetAvatarListXmlCb(cb, slotIdx));
}

static void fetchPanelPage(SceInt32 slotIdx, SceUInt32 catIdx, SceInt32 pageIdx, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	SceInt32 catId = (catIdx < s_accountData->panelCache.categories.size())
		? s_accountData->panelCache.categories[catIdx].id : 0;
	PsnHttpXmlRequest *req = psnHttpXmlCreateGetPanelList(catId, 0, pageIdx << 6, 64);
	psnHttpXmlEnqueue(req, new GetPanelListXmlCb(cb, slotIdx));
}

/* ---- Background Job Helpers ---- */

static inline bool isAnyJobOrDialogBusy(void)
{
	return (s_activeJob.get() != NULL) ||
	       (s_activeDialogType != 0) ||
	       psnHttpXmlIsBusy() ||
	       s_isAvatarXmlBusy ||
	       psnCommerce2IsBusy();
}

static void releaseActiveJob(void)
{
	s_activeJob.reset();
	s_jobSema->Release();
}

__attribute__((always_inline)) static inline void enqueueBackgroundJob(paf::job::JobItem *job)
{
	s_activeJob = paf::common::SharedPtr<paf::job::JobItem>(job);
	if (s_activeJob.get() != NULL) {
		paf::job::JobQueue::default_queue->Enqueue(s_activeJob);
		s_jobSema->Acquire();
	}
}

/* ---- Signup Job (0x811a5018..0x811a50ec) ---- */

class SignupJob : public paf::job::JobItem {
public:
	explicit SignupJob(bool isQuick)
		: paf::job::JobItem("SignupJob", NULL), m_isQuick(isQuick) {}
	virtual SceInt32 Run()
	{
		const char *titleId = m_isQuick ? "NPXS10030" : "NPXS10018";
		sceAppMgrLaunchAppByName(0x60000, titleId, NULL);
		return 0;
	}
	virtual void Finish(SceInt32)
	{
		releaseActiveJob();
	}

	bool m_isQuick;
};

/* ---- DRM Activation / Deactivation Jobs (0x811a5150..0x811a575c) ---- */

class DrmJobBase : public paf::job::JobItem {
public:
	DrmJobBase(PsnAsyncCallback *cb, bool needShellLock)
		: paf::job::JobItem("DrmJob", NULL),
		  m_mutex(NULL), m_cond(NULL), m_shellResult(0), m_drmStatus(0),
		  m_encPassword(NULL), m_inExec(false), m_cb(cb)
	{
		if (needShellLock) {
			m_mutex = new paf::thread::Mutex("SceVshSettingsPsnWaitShellUtil", 0);
			m_cond = new paf::thread::Cond(*m_mutex, "SceVshSettingsPsnWaitShellUtil", 0);
		}
	}

	virtual ~DrmJobBase()
	{
		delete m_mutex;
		delete m_cond;
		if (m_cb != NULL)
			delete m_cb;
		m_cb = NULL;
	}

	static void onShellUtilEvent(int result, int mode, void *userData)
	{
		if (mode == 1) {
			DrmJobBase *self = static_cast<DrmJobBase *>(userData);
			self->m_shellResult = result;
			self->m_cond->NotifyAll();
		}
	}

	virtual void Cancel()
	{
		paf::job::JobItem::Cancel();
		if (m_inExec)
			abortDrm();
	}

	virtual SceInt32 Run()
	{
		if (s_accountData == NULL)
			return PSN_ERR_INVALID_STATE;
		m_encPassword = s_accountData->encryptedPassword.c_str();
		SceInt32 ret = initDrm();
		if (ret >= 0) {
			m_inExec = true;
			if (m_mutex != NULL) {
				m_mutex->Lock();
				sceShellUtilRegisterEventHandler(onShellUtilEvent, this);
				sceShellUtilLock(kShellUtilLockMask);
				m_cond->Wait(0);
				sceShellUtilRegisterEventHandler(NULL, NULL);
				if (m_shellResult != 0) {
					m_mutex->Unlock();
					return m_shellResult;
				}
				ret = execDrm();
				sceShellUtilUnlock(kShellUtilLockMask);
				m_mutex->Unlock();
			} else {
				ret = execDrm();
			}
		}
		m_inExec = false;
		termDrm();
		return ret;
	}

	virtual void Finish(SceInt32 result)
	{
		s_lastDrmResult = m_drmStatus;
		releaseActiveJob();
		if (m_cb != NULL) {
			if (IsCanceled())
				result = PSN_ERR_INVALID_STATE;
			m_cb->onComplete(result);
		}
	}

	virtual SceInt32 initDrm() = 0;
	virtual SceInt32 execDrm() { paf::thread::Sleep(5000); return 0; }
	virtual void abortDrm() = 0;
	virtual void termDrm() = 0;

	paf::thread::Mutex *m_mutex;
	paf::thread::Cond *m_cond;
	SceInt32 m_shellResult;
	SceInt32 m_drmStatus;
	const char *m_encPassword;
	bool m_inExec;
	PsnAsyncCallback *m_cb;
};

class GameDrmJobBase : public DrmJobBase {
public:
	GameDrmJobBase(PsnAsyncCallback *cb, bool needShellLock)
		: DrmJobBase(cb, needShellLock),
		  m_modLoaded(false), m_mem(NULL), m_inited(false) {}

	virtual SceInt32 initDrm()
	{
		SceInt32 ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_KDC);
		if (ret < 0)
			return ret;
		m_modLoaded = true;
		m_mem = sce_paf_malloc(0x8000u);
		if (m_mem == NULL)
			return static_cast<SceInt32>(0x80AF0022u);
		ret = SceNpKdc_26F8A1B9(0x8000u, m_mem);
		if (ret < 0)
			return ret;
		m_inited = true;
		return 0;
	}

	virtual void abortDrm() { SceNpKdc_C3B78C87(); }

	virtual void termDrm()
	{
		if (m_inited)
			SceNpKdc_06CB1007();
		if (m_mem != NULL) {
			sce_paf_free(m_mem);
			m_mem = NULL;
		}
		if (m_modLoaded)
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_KDC);
	}

	bool m_modLoaded;
	void *m_mem;
	bool m_inited;
};

class GameDrmActivateJob : public GameDrmJobBase {
public:
	explicit GameDrmActivateJob(PsnAsyncCallback *cb) : GameDrmJobBase(cb, false) {}
	virtual SceInt32 execDrm()
	{
		SceInt32 outRes = 0;
		return SceNpKdc_D8903721(&outRes, &m_drmStatus, m_encPassword);
	}
};

class GameDrmDeactivateJob : public GameDrmJobBase {
public:
	explicit GameDrmDeactivateJob(PsnAsyncCallback *cb) : GameDrmJobBase(cb, true) {}
	virtual SceInt32 execDrm()
	{
		SceInt32 outRes = 0;
		return SceNpKdc_23521D81(&outRes, &m_drmStatus, m_encPassword, 0);
	}
};

class VideoDrmJobBase : public DrmJobBase {
public:
	explicit VideoDrmJobBase(PsnAsyncCallback *cb)
		: DrmJobBase(cb, false), m_marlinModId(-1), m_downloaderModId(-1) {}

	virtual SceInt32 initDrm()
	{
		int status = 0;
		m_marlinModId = sceKernelLoadStartModule("vs0:vsh/common/libmarlin.suprx", 0, NULL, 0, NULL, &status);
		if (m_marlinModId < 0)
			return m_marlinModId;
		m_downloaderModId = sceKernelLoadStartModule("vs0:vsh/common/libmarlindownloader.suprx", 0, NULL, 0, NULL, &status);
		if (m_downloaderModId < 0)
			return m_downloaderModId;
		return status;
	}

	virtual void abortDrm() { mlndl_C2783A9F(); }

	virtual void termDrm()
	{
		int status = 0;
		if (m_downloaderModId >= 0)
			sceKernelStopUnloadModule(m_downloaderModId, 0, NULL, 0, NULL, &status);
		if (m_marlinModId >= 0)
			sceKernelStopUnloadModule(m_marlinModId, 0, NULL, 0, NULL, &status);
	}

	SceUID m_marlinModId;
	SceUID m_downloaderModId;
};

class VideoDrmActivateJob : public VideoDrmJobBase {
public:
	explicit VideoDrmActivateJob(PsnAsyncCallback *cb) : VideoDrmJobBase(cb) {}
	virtual SceInt32 execDrm()
	{
		SceInt32 outRes = 0;
		return sceMlnDrmExecActivation(&outRes, &m_drmStatus, m_encPassword);
	}
};

class VideoDrmDeactivateJob : public VideoDrmJobBase {
public:
	explicit VideoDrmDeactivateJob(PsnAsyncCallback *cb) : VideoDrmJobBase(cb) {}
	virtual SceInt32 execDrm()
	{
		SceInt32 outRes = 0;
		SceInt32 ret = sceMlnDrmExecDeactivation(&outRes, &m_drmStatus, m_encPassword, 0);
		if (ret == static_cast<SceInt32>(0x80103802u) || ret == static_cast<SceInt32>(0x80103803u))
			ret = 0;
		return ret;
	}
};

class PsmDrmJobBase : public DrmJobBase {
public:
	PsmDrmJobBase(PsnAsyncCallback *cb, bool needShellLock)
		: DrmJobBase(cb, needShellLock),
		  m_ticket(NULL), m_ticketSize(0), m_modLoaded(false),
		  m_mem(NULL), m_inited(false) {}

	virtual SceInt32 initDrm()
	{
		SceInt32 ctxId = SceNpManager_8D7981D4();
		if (ctxId == -1)
			return static_cast<SceInt32>(0x80AF0080u);
		SceInt32 ret = SceNpManager_7CE94530(ctxId, NULL, &m_ticketSize);
		if (ret == 0) {
			m_ticket = new SceUInt8[m_ticketSize];
			ret = SceNpManager_7CE94530(ctxId, m_ticket, &m_ticketSize);
		}
		SceNpManager_80036A44(ctxId);
		if (ret < 0)
			return ret;

		ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
		if (ret < 0)
			return ret;
		m_modLoaded = true;
		m_mem = sce_paf_malloc(0x8000u);
		if (m_mem == NULL)
			return static_cast<SceInt32>(0x80AF0022u);
		ret = scePsmDrmKdcInit(0x8000u, m_mem, "ux0:psm");
		if (ret < 0)
			return ret;
		m_inited = true;
		return 0;
	}

	virtual void abortDrm() { SceDrmPsmKdc_5380412F(); }

	virtual void termDrm()
	{
		if (m_inited)
			SceDrmPsmKdc_7EE0F1BC();
		if (m_mem != NULL) {
			sce_paf_free(m_mem);
			m_mem = NULL;
		}
		if (m_modLoaded)
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
		delete[] m_ticket;
		m_ticket = NULL;
	}

	SceUInt8 *m_ticket;
	SceSize m_ticketSize;
	bool m_modLoaded;
	void *m_mem;
	bool m_inited;
};

class PsmDrmActivateJob : public PsmDrmJobBase {
public:
	explicit PsmDrmActivateJob(PsnAsyncCallback *cb) : PsmDrmJobBase(cb, false) {}
	virtual SceInt32 execDrm()
	{
		SceInt32 reqCheck = 0;
		SceInt32 ret = sceRegMgrGetKeyInt("/CONFIG/PSM", "revocation_check_req", &reqCheck);
		if (ret < 0)
			return ret;
		if (reqCheck > 0)
			paf::LocalFile::RemoveFile("ur0:/psm/rvk.dat");
		SceInt32 total = 0;
		SceInt32 used = 0;
		if (s_isPsnSettingsEntry)
			ret = SceDrmPsmKdc_4321FAB4(m_ticket, m_ticketSize, &total, &used);
		else
			ret = SceDrmPsmKdc_BEDD3A8B(m_ticket, m_ticketSize, &total, &used);
		m_drmStatus = total - used;
		if (ret == 0) {
			ret = sceRegMgrSetKeyInt("/CONFIG/PSM", "revocation_check_req", 0);
		} else if (ret == static_cast<SceInt32>(0x80010013u) && !paf::LocalFile::Exists("ux0:/")) {
			ret = PSN_ERR_NO_MEMORY_CARD;
		}
		return ret;
	}
};

class PsmDrmDeactivateJob : public PsmDrmJobBase {
public:
	explicit PsmDrmDeactivateJob(PsnAsyncCallback *cb) : PsmDrmJobBase(cb, true) {}
	virtual SceInt32 execDrm()
	{
		SceInt32 total = 0;
		SceInt32 used = 0;
		SceInt32 ret = SceDrmPsmKdc_A4B7788D(m_ticket, m_ticketSize, &total, &used);
		m_drmStatus = total - used;
		if (ret == static_cast<SceInt32>(0x808F048Cu))
			ret = 0;
		return ret;
	}
};

static void startDrmJob(PsnAsyncCallback *cb, SceInt32 contentType, bool activate)
{
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	paf::job::JobItem *job = NULL;
	if (contentType == 1) {
		job = activate ? static_cast<paf::job::JobItem *>(new VideoDrmActivateJob(cb))
			       : static_cast<paf::job::JobItem *>(new VideoDrmDeactivateJob(cb));
	} else if (contentType == 2) {
		job = activate ? static_cast<paf::job::JobItem *>(new PsmDrmActivateJob(cb))
			       : static_cast<paf::job::JobItem *>(new PsmDrmDeactivateJob(cb));
	} else {
		job = activate ? static_cast<paf::job::JobItem *>(new GameDrmActivateJob(cb))
			       : static_cast<paf::job::JobItem *>(new GameDrmDeactivateJob(cb));
	}
	enqueueBackgroundJob(job);
}

/* ---- Privacy Jobs (0x8106d83c..0x8106dafc & 0x811a575c..0x811a5df4) ---- */

static SceInt32 mapPrivacyFromFpl(SceInt32 lv)
{
	switch (lv) {
	case 99: return 0;
	case 20: return 1;
	case 10: return 2;
	case 1:  return 3;
	default: return 4;
	}
}

static SceInt32 mapPrivacyToFpl(SceInt32 uiLevel)
{
	if (uiLevel == 0) return 99;
	if (uiLevel == 1) return 20;
	if (uiLevel == 2) return 10;
	return 1;
}

static SceInt32 mapPrivacyFromTrophy(SceInt32 lv)
{
	switch (lv) {
	case 4: return 0;
	case 3: return 1;
	case 2: return 2;
	case 1: return 3;
	default: return 4;
	}
}

static SceInt32 mapPrivacyToTrophy(SceInt32 uiLevel)
{
	if (uiLevel == 0) return 4;
	if (uiLevel == 1) return 3;
	if (uiLevel == 2) return 2;
	return 1;
}

class FriendListPrivacyJob : public paf::job::JobItem {
public:
	explicit FriendListPrivacyJob(PsnAsyncCallback *cb)
		: paf::job::JobItem("FriendListPrivacyJob", NULL), m_cb(cb), m_handle(-1) {}
	virtual ~FriendListPrivacyJob()
	{
		if (m_cb != NULL)
			delete m_cb;
		m_cb = NULL;
	}
	virtual void Cancel()
	{
		paf::job::JobItem::Cancel();
		if (m_handle >= 0)
			SceNpFriendPrivacyLevel_75AD3F62(m_handle);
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
	virtual void Finish(SceInt32 result)
	{
		releaseActiveJob();
		if (m_cb != NULL)
			m_cb->onComplete(result);
	}
	virtual SceInt32 Execute() { paf::thread::Sleep(1000); return 0; }

	PsnAsyncCallback *m_cb;
	SceInt32 m_handle;
};

class FriendListPrivacyReadJob : public FriendListPrivacyJob {
public:
	explicit FriendListPrivacyReadJob(PsnAsyncCallback *cb)
		: FriendListPrivacyJob(cb) {}
	virtual void Finish(SceInt32 result)
	{
		if (s_accountData == NULL)
			result = PSN_ERR_INVALID_STATE;
		else if (result == 0)
			s_accountData->friendPrivacy = mapPrivacyFromFpl(m_level);
		releaseActiveJob();
		if (m_cb != NULL)
			m_cb->onComplete(result);
	}
	virtual SceInt32 Execute() { return SceNpFriendPrivacyLevel_0FCF5624(m_handle, &m_level); }

	SceInt32 m_level;
};

class FriendListPrivacyWriteJob : public FriendListPrivacyJob {
public:
	FriendListPrivacyWriteJob(SceInt32 uiLevel, PsnAsyncCallback *cb)
		: FriendListPrivacyJob(cb)
	{
		switch (uiLevel) {
		case 0: m_level = 99; break;
		case 1: m_level = 20; break;
		case 2: m_level = 10; break;
		default: m_level = 1; break;
		}
	}
	virtual SceInt32 Execute() { return SceNpFriendPrivacyLevel_FC331519(m_handle, m_level); }

	SceInt32 m_level;
};

class ActivityPrivacyJob : public paf::job::JobItem {
public:
	explicit ActivityPrivacyJob(PsnAsyncCallback *cb)
		: paf::job::JobItem("ActivityPrivacyJob", NULL),
		  m_cb(cb), m_handle(0), m_connected(false) {}
	virtual ~ActivityPrivacyJob()
	{
		if (m_cb != NULL)
			delete m_cb;
		m_cb = NULL;
	}
	virtual void Cancel()
	{
		paf::job::JobItem::Cancel();
		if (m_handle != 0 && m_connected)
			SceNpActivityNet_35B49CA4(m_handle);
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
	virtual void Finish(SceInt32 result)
	{
		releaseActiveJob();
		if (m_cb != NULL)
			m_cb->onComplete(result);
	}
	virtual SceInt32 Execute() { paf::thread::Sleep(1000); return 0; }

	PsnAsyncCallback *m_cb;
	SceInt32 m_handle;
	bool m_connected;
};

class ActivityPrivacyReadJob : public ActivityPrivacyJob {
public:
	explicit ActivityPrivacyReadJob(PsnAsyncCallback *cb) : ActivityPrivacyJob(cb)
	{
		m_levels[0] = 0;
		m_levels[1] = 0;
	}
	virtual void Finish(SceInt32 result)
	{
		if (s_accountData == NULL)
			result = PSN_ERR_INVALID_STATE;
		if (result == static_cast<SceInt32>(0x80558A6Fu)) {
			s_accountData->activityPrivacy = 4;
			result = 0;
		} else if (result == 0) {
			s_accountData->activityPrivacy = mapPrivacyFromFpl(m_levels[0]);
		}
		releaseActiveJob();
		if (m_cb != NULL)
			m_cb->onComplete(result);
	}
	virtual SceInt32 Execute() { return SceNpActivityNet_48B5F8B3(m_handle, NULL, m_levels); }

	SceInt32 m_levels[2];
};

class ActivityPrivacyWriteJob : public ActivityPrivacyJob {
public:
	ActivityPrivacyWriteJob(SceInt32 uiLevel, PsnAsyncCallback *cb)
		: ActivityPrivacyJob(cb)
	{
		switch (uiLevel) {
		case 0: m_level = 99; break;
		case 1: m_level = 20; break;
		case 2: m_level = 10; break;
		default: m_level = 1; break;
		}
	}
	virtual SceInt32 Execute()
	{
		SceInt32 levels[2] = { m_level, m_level };
		return SceNpActivityNet_42CFC0DE(m_handle, NULL, levels);
	}

	SceInt32 m_level;
};

class TrophyPrivacyJob : public paf::job::JobItem {
public:
	explicit TrophyPrivacyJob(PsnAsyncCallback *cb)
		: paf::job::JobItem("TrophyPrivacyJob", NULL),
		  m_cb(cb), m_handle(0), m_ctx(0) {}
	virtual ~TrophyPrivacyJob()
	{
		if (m_cb != NULL)
			delete m_cb;
		m_cb = NULL;
	}
	virtual void Cancel()
	{
		paf::job::JobItem::Cancel();
		if (m_handle != 0)
			fl_dlg::TrophyNetAbortHandle(m_handle);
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
	virtual void Finish(SceInt32 result)
	{
		releaseActiveJob();
		if (m_cb != NULL)
			m_cb->onComplete(result);
	}
	virtual SceInt32 Execute() { paf::thread::Sleep(1000); return 0; }

	PsnAsyncCallback *m_cb;
	SceInt32 m_handle;
	SceInt32 m_ctx;
};

class TrophyPrivacyReadJob : public TrophyPrivacyJob {
public:
	explicit TrophyPrivacyReadJob(PsnAsyncCallback *cb)
		: TrophyPrivacyJob(cb), m_level(0) {}
	virtual void Finish(SceInt32 result)
	{
		if (s_accountData == NULL)
			result = PSN_ERR_INVALID_STATE;
		else if (result == 0)
			s_accountData->trophyPrivacy = mapPrivacyFromTrophy(m_level);
		releaseActiveJob();
		if (m_cb != NULL)
			m_cb->onComplete(result);
	}
	virtual SceInt32 Execute()
	{
		return fl_dlg::TrophyNetGetPrivacyLevel(m_handle, m_ctx, &m_level);
	}

	SceInt32 m_level;
};

class TrophyPrivacyWriteJob : public TrophyPrivacyJob {
public:
	TrophyPrivacyWriteJob(SceInt32 uiLevel, PsnAsyncCallback *cb)
		: TrophyPrivacyJob(cb)
	{
		switch (uiLevel) {
		case 0: m_level = 4; break;
		case 1: m_level = 3; break;
		case 2: m_level = 2; break;
		default: m_level = 1; break;
		}
	}
	virtual SceInt32 Execute()
	{
		return fl_dlg::TrophyNetSetPrivacyLevel(m_handle, m_ctx, m_level);
	}

	SceInt32 m_level;
};

struct PsnMessageFilterData {
	SceInt32 reserved[2];
	SceInt32 messageReceive;
	SceInt32 friendRequest;
	SceUInt32 flags;
};

class MessageFilterJob : public paf::job::JobItem {
public:
	explicit MessageFilterJob(PsnAsyncCallback *cb)
		: paf::job::JobItem("MessageFilterJob", NULL), m_cb(cb), m_handle(-1) {}
	virtual ~MessageFilterJob()
	{
		if (m_cb != NULL)
			delete m_cb;
		m_cb = NULL;
	}
	virtual void Cancel()
	{
		paf::job::JobItem::Cancel();
		if (m_handle >= 0)
			SceNpFriendPrivacyLevel_CA5CCFC3(m_handle);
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
	virtual void Finish(SceInt32 result)
	{
		releaseActiveJob();
		if (m_cb != NULL)
			m_cb->onComplete(result);
	}
	virtual SceInt32 Execute() { paf::thread::Sleep(1000); return 0; }

	PsnAsyncCallback *m_cb;
	SceInt32 m_handle;
};

class MessageFilterReadJob : public MessageFilterJob {
public:
	explicit MessageFilterReadJob(PsnAsyncCallback *cb) : MessageFilterJob(cb)
	{
		sce_paf_memset(&m_data, 0, sizeof(m_data));
	}
	virtual void Finish(SceInt32 result)
	{
		SceInt32 reqUi = 4;
		if (m_data.friendRequest == 99) reqUi = 0;
		else if (m_data.friendRequest == 20) reqUi = 1;
		else if (m_data.friendRequest == 1) reqUi = 3;

		SceInt32 msgUi = 4;
		if (m_data.messageReceive == 99) msgUi = 0;
		else if (m_data.messageReceive == 10) msgUi = 2;
		else if (m_data.messageReceive == 1) msgUi = 3;

		if (s_accountData != NULL) {
			s_accountData->friendRequestLevel = reqUi;
			s_accountData->messageReceiveLevel = msgUi;
		} else {
			result = PSN_ERR_INVALID_STATE;
		}
		releaseActiveJob();
		if (m_cb != NULL)
			m_cb->onComplete(result);
	}
	virtual SceInt32 Execute()
	{
		sce_paf_memset(&m_data, 0, sizeof(m_data));
		m_data.flags |= 0xCu;
		return SceNpFriendPrivacyLevel_A6A29020(m_handle, reinterpret_cast<PsnFplMessageSetting *>(&m_data));
	}

	PsnMessageFilterData m_data;
};

class MessageFilterWriteJob : public MessageFilterJob {
public:
	MessageFilterWriteJob(SceInt32 friendReq, SceInt32 msgRecv, PsnAsyncCallback *cb)
		: MessageFilterJob(cb)
	{
		switch (friendReq) {
		case 0: m_friendReq = 99; break;
		case 1: m_friendReq = 20; break;
		case 2: m_friendReq = 10; break;
		default: m_friendReq = 1; break;
		}
		switch (msgRecv) {
		case 0: m_msgRecv = 99; break;
		case 1: m_msgRecv = 20; break;
		case 2: m_msgRecv = 10; break;
		default: m_msgRecv = 1; break;
		}
	}
	virtual SceInt32 Execute()
	{
		PsnMessageFilterData data;
		sce_paf_memset(&data, 0, sizeof(data));
		data.flags |= 0xCu;
		data.messageReceive = m_msgRecv;
		data.friendRequest = m_friendReq;
		return SceNpFriendPrivacyLevel_E1CBA890(m_handle, reinterpret_cast<const PsnFplMessageSetting *>(&data));
	}

	SceInt32 m_friendReq;
	SceInt32 m_msgRecv;
};

/* ---- Twitter Jobs (0x8106c3ea..0x8106c87c & 0x811a5df4..0x811a6074) ---- */

static bool hasTwitterAccessTokens(void)
{
	typedef SceInt32 (*GetRegStrFn)(void *regObj, const char *path, char *buf, SceSize size, SceInt32 flags);
	char token[64];
	sce_paf_memset(token, 0, sizeof(token));
	void *reg = SceSystemSettingsCore_51A8F9FA();
	void **vt = *static_cast<void ***>(reg);
	GetRegStrFn getStr = reinterpret_cast<GetRegStrFn>(vt[4]);
	if (getStr(reg, "/CONFIG/NP2/TWITTER/access_token", token, 64, 1) != 0)
		token[0] = '\0';
	if (token[0] == '\0')
		return false;

	char secret[64];
	sce_paf_memset(secret, 0, sizeof(secret));
	reg = SceSystemSettingsCore_51A8F9FA();
	vt = *static_cast<void ***>(reg);
	getStr = reinterpret_cast<GetRegStrFn>(vt[4]);
	if (getStr(reg, "/CONFIG/NP2/TWITTER/access_token_secret", secret, 64, 1) != 0)
		secret[0] = '\0';
	return (secret[0] != '\0');
}

class TwitterBindJob : public paf::job::JobItem {
public:
	explicit TwitterBindJob(PsnAsyncCallback *cb)
		: paf::job::JobItem("TwitterBindJob", NULL), m_cb(cb) {}
	virtual ~TwitterBindJob()
	{
		if (m_cb != NULL)
			delete m_cb;
	}
	virtual SceInt32 Run()
	{
		return sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
	}
	virtual void Finish(SceInt32 result)
	{
		releaseActiveJob();
		s_isDialogBusy = false;
		if (result < 0) {
			if (m_cb != NULL)
				m_cb->onComplete(result);
			return;
		}
		if (hasTwitterAccessTokens()) {
			sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
			if (m_cb != NULL)
				m_cb->onComplete(0);
			return;
		}
		SceInt32 ret = static_cast<SceInt32>(0x80AF0021u);
		if (s_activeDialogType == 0) {
			struct TwDialogCommonParam {
				SceUInt32 sdkVersion;
				SceUInt8 pad[0x40];
				SceUInt32 magic;
				SceUInt32 mode;
				void *extParam;
				SceUInt8 tail[0x28];
			};
			struct TwDialogExtParam {
				const char *consumerKey;
				const char *consumerSecret;
				SceUInt8 textColor[4];
				SceUInt8 reserved[0x40];
			};
			TwDialogCommonParam param;
			TwDialogExtParam ext;
			sceClibMemset(&param, 0, sizeof(param));
			sceClibMemset(&ext, 0, sizeof(ext));
			param.sdkVersion = 0x03650011u;
			param.magic = reinterpret_cast<SceUInt32>(&param) - 0x3F2E5EF7u;
			param.mode = 2;
			param.extParam = &ext;
			ext.consumerKey = "";
			ext.consumerSecret = "";
			sce_paf_memcpy(ext.textColor, kTwitterTextColor, 4);
			ret = sceTwDialogInit(&param);
			if (ret == 0) {
				s_activeDialogType = 3;
				s_dialogCb = m_cb;
				if (m_cb != NULL)
					m_cb->onComplete(1000);
				m_cb = NULL;
			}
		}
		if (ret != 0) {
			sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
			if (m_cb != NULL)
				m_cb->onComplete(ret);
		}
	}

	PsnAsyncCallback *m_cb;
};

class TwitterUnbindJob : public paf::job::JobItem {
public:
	explicit TwitterUnbindJob(PsnAsyncCallback *cb)
		: paf::job::JobItem("TwitterUnbindJob", NULL), m_cb(cb) {}
	virtual ~TwitterUnbindJob()
	{
		if (m_cb != NULL)
			delete m_cb;
	}
	virtual SceInt32 Run()
	{
		SceInt32 ret = psnClearTwitterAppData();
		paf::thread::Sleep(500);
		return ret;
	}
	virtual void Finish(SceInt32 result)
	{
		releaseActiveJob();
		if (m_cb != NULL)
			m_cb->onComplete(result);
	}

	PsnAsyncCallback *m_cb;
};

/* ---- Main Thread Dialog Polling (0x8106e7fc) ---- */

static void onMainThreadUpdate(void *)
{
	sceNpCheckCallback();
	if (isAnyJobOrDialogBusy())
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);

	if (s_activeDialogType == 1) {
		if (sceNetCheckDialogGetStatus() == 2) {
			s_isDialogBusy = false;
			struct NetCheckResult {
				SceInt32 result;
				SceUInt8 pad[0x80];
			} res;
			sce_paf_memset(&res, 0, sizeof(res));
			sceNetCheckDialogGetResult(&res);
			sceNetCheckDialogTerm();
			s_activeDialogType = 0;

			refreshSignInState();
			psnAccountManagerRefreshLocale();
			if (res.result == 0)
				s_needReauth = false;
			else if (res.result < 0)
				res.result = PSN_ERR_INVALID_STATE;

			if (s_dialogCb != NULL) {
				s_dialogCb->onComplete(res.result);
				delete s_dialogCb;
				s_dialogCb = NULL;
			}
		} else if (s_waitingNetCheckBg) {
			paf::Plugin *ncPlugin = paf::Plugin::Find("NetCheckDialog");
			if (ncPlugin != NULL) {
				paf::IDParam bgId("page_background");
				if (ncPlugin->PageRoot(bgId) != NULL) {
					if (s_dialogCb != NULL)
						s_dialogCb->onComplete(1000);
					s_waitingNetCheckBg = false;
				}
			}
		}
	} else if (s_activeDialogType == 2) {
		if (sceNpSnsFacebookDialogGetStatus() == 2) {
			s_isDialogBusy = false;
			struct FbResult {
				SceUInt8 pad[0x128];
				SceInt32 result;
				SceUInt8 tail[0x24];
			} res;
			sce_paf_memset(&res, 0, sizeof(res));
			sceNpSnsFacebookDialogGetResult(&res);
			sceNpSnsFacebookDialogTerm();
			s_activeDialogType = 0;
			if (res.result < 0)
				res.result = PSN_ERR_INVALID_STATE;
			SceNpSnsFacebook_06A167FC();
			sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_SNS_FACEBOOK);
			if (s_dialogCb != NULL) {
				s_dialogCb->onComplete(res.result);
				delete s_dialogCb;
				s_dialogCb = NULL;
			}
		}
	} else if (s_activeDialogType == 3) {
		if (sceTwDialogGetStatus() == 2) {
			s_isDialogBusy = false;
			struct TwResult {
				SceInt32 pad;
				SceInt32 result;
				SceUInt8 tail[0x20];
			} res;
			sce_paf_memset(&res, 0, sizeof(res));
			sceTwDialogGetResult(&res);
			sceTwDialogTerm();
			s_activeDialogType = 0;
			if (res.result < 0)
				res.result = PSN_ERR_INVALID_STATE;
			sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
			if (s_dialogCb != NULL) {
				s_dialogCb->onComplete(res.result);
				delete s_dialogCb;
				s_dialogCb = NULL;
			}
		}
	}
}

/* ---- NP Auth Callback (0x8106eb6e) ---- */

static SceInt32 onNpAuthCallback(SceNpAuthRequestId, SceInt32 result, void *arg)
{
	PsnAsyncCallback *cb = static_cast<PsnAsyncCallback *>(arg);
	if (s_accountData == NULL) {
		result = PSN_ERR_INVALID_STATE;
	} else if (result >= 0) {
		s_accountData->authEntitlementId = result;
		result = 0;
	} else if (result == static_cast<SceInt32>(0x80550420u)) {
		result = 0;
	}
	if (cb != NULL) {
		cb->onComplete(result);
		delete cb;
	}
	return 0;
}

/* ---- Init Sequence (0x8106ec4c..0x8106f060) ---- */

static void initStepActivatePsm(PsnAsyncCallback *cb)
{
	psnAccountManagerSetActivation(2, true, cb);
}

static const PsnInitStepFn kInitSequenceSteps[2] = {
	psnAccountManagerAuthenticate,
	initStepActivatePsm
};

class InitSeqCallback : public PsnAsyncCallback {
public:
	virtual void onComplete(SceInt32 result)
	{
		++s_initSeqStep;
		if (result == 0 && s_initSeqStep < 2) {
			kInitSequenceSteps[s_initSeqStep](new InitSeqCallback());
			return;
		}
		if (s_initSeqShowDialog) {
			SceCommonGuiDialog_BC311DC0(s_initSeqDialogId);
			s_initSeqDialogId = -1;
			if (result < 0)
				psnShowErrorDialog(result, NULL);
		}
		if (s_initSeqCb != NULL) {
			s_initSeqCb->onFinish(result);
			delete s_initSeqCb;
			s_initSeqCb = NULL;
		}
		paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
		if (mainPlugin != NULL) {
			void *iface = mainPlugin->GetInterface(1);
			if (iface != NULL) {
				typedef void (*NotifyFn)(void);
				(*reinterpret_cast<NotifyFn *>(static_cast<char *>(iface) + 0x10))();
			}
		}
	}
};

/* ---- Deactivate All Systems (0x8106f724..0x8106fa50) ---- */

static void deactivateStepGame(PsnAsyncCallback *cb)
{
	int actType = 0;
	int version = 0;
	SceUInt64 accountId = 0;
	SceUInt64 startTime = 0;
	SceUInt64 endTime = 0;
	if (sceNpDrmCheckActData(&actType, &version, &accountId, &startTime, &endTime) ==
	    static_cast<SceInt32>(0x80870006u)) {
		cb->onComplete(0);
		delete cb;
		return;
	}
	psnAccountManagerSetActivation(0, false, cb);
}

static void deactivateStepVideo(PsnAsyncCallback *cb)
{
	int status = 0;
	SceUID marlinId = sceKernelLoadStartModule("vs0:vsh/common/libmarlin.suprx", 0, NULL, 0, NULL, &status);
	if (marlinId < 0) {
		cb->onComplete(marlinId);
		delete cb;
		return;
	}
	SceUID dlId = sceKernelLoadStartModule("vs0:vsh/common/libmarlindownloader.suprx", 0, NULL, 0, NULL, &status);
	if (dlId < 0) {
		cb->onComplete(dlId);
		delete cb;
		return;
	}
	SceInt32 actState = 0;
	SceInt32 ret = mlndl_15B43EC9(&actState);
	int unloadStatus = 0;
	sceKernelStopUnloadModule(dlId, 0, NULL, 0, NULL, &unloadStatus);
	sceKernelStopUnloadModule(marlinId, 0, NULL, 0, NULL, &unloadStatus);
	if (ret == 0 && actState == 2) {
		cb->onComplete(0);
		delete cb;
		return;
	}
	psnAccountManagerSetActivation(1, false, cb);
}

static void deactivateStepPsm(PsnAsyncCallback *cb)
{
	int actType = 0;
	int version = 0;
	SceUInt64 accountId = 0;
	SceUInt64 startTime = 0;
	SceUInt64 endTime = 0;
	if (KdcGetActInfo(&actType, &version, &accountId, &startTime, &endTime) ==
	    static_cast<SceInt32>(0x808F0106u)) {
		cb->onComplete(0);
		delete cb;
		return;
	}
	psnAccountManagerSetActivation(2, false, cb);
}

static const PsnInitStepFn kDeactivateAllSteps[5] = {
	psnAccountManagerInitSession,
	psnAccountManagerAuthenticate,
	deactivateStepGame,
	deactivateStepVideo,
	deactivateStepPsm
};

class DeactivateAllCallback : public PsnAsyncCallback {
public:
	virtual void onComplete(SceInt32 result)
	{
		if (result == 1000)
			return;
		if (result == 0 && s_deactivateAllStep == 0 && s_deactivateAllCb != NULL)
			s_deactivateAllCb->onAuthDone();
		++s_deactivateAllStep;
		if (result != 0 || s_deactivateAllStep >= 5) {
			if (s_deactivateAllCb != NULL) {
				if (result == PSN_ERR_INVALID_STATE)
					result = 1;
				s_deactivateAllCb->onFinish(result);
				delete s_deactivateAllCb;
				s_deactivateAllCb = NULL;
			}
			return;
		}
		kDeactivateAllSteps[s_deactivateAllStep](new DeactivateAllCallback());
	}
};

} /* anonymous namespace */

/* ---- Public Account Manager API ---- */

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
	s_activeDialogType = 0;
	if (s_dialogCb != NULL) {
		delete s_dialogCb;
		s_dialogCb = NULL;
	}
	paf::common::MainThreadCallList::Register(onMainThreadUpdate, NULL);

	s_onlineIdBuf[0] = L'\0';
	struct NpManagerCachedProfile {
		char onlineId[56];
		char avatarUrl[128];
		PsnProfilePanelBlob panel;
	} cachedInfo;
	sce_paf_memset(&cachedInfo, 0, sizeof(cachedInfo));
	if (SceNpManager_E45E4003(&cachedInfo) == 0) {
		paf::common::EncodedString encBuf;
		ScePafMisc_C11CB5E4(&encBuf, cachedInfo.onlineId, 1);
		const wchar_t *wstr = ScePafMisc_53948F03(&encBuf);
		if (wstr != NULL)
			sce_paf_wcsncpy(s_onlineIdBuf, wstr, 16);
		s_onlineIdBuf[16] = L'\0';
		ScePafMisc_B45A7521(&encBuf);
		sce_paf_strlcpy(s_avatarUrl, cachedInfo.avatarUrl, sizeof(s_avatarUrl));
		applyPanelBlob(&cachedInfo.panel);
	}

	refreshSignInState();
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

	SceInt16 cc16 = 0x7F7F;
	if (country.data[0] != 0 && country.data[1] != 0)
		cc16 = static_cast<SceInt16>(((static_cast<SceUInt16>(static_cast<SceUInt8>(country.data[0])) << 8) |
			static_cast<SceUInt8>(country.data[1])) | 0x2020u);

	s_accountLocale = resolvePsnLocale(langBuf, cc16);
	applyLocaleToUi(s_accountLocale);
}

void psnAccountManagerStart(void)
{
	if (s_initResult < 0)
		return;
	paf::Framework *fw = paf::Framework::Instance();
	if (fw != NULL) {
		s_savedFwLocale = static_cast<Locale>(fw->GetLocale());
		s_savedCommonLocale = static_cast<Locale>(fw->GetCommonResourceLocale());
	}
	paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
	if (mainPlugin != NULL)
		s_savedMainLocale = static_cast<Locale>(mainPlugin->m_locale);
	psnAccountManagerRefreshLocale();
}

void psnAccountManagerStop(void)
{
	if (s_activeJob.get() != NULL)
		s_activeJob->Cancel();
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
	return isAnyJobOrDialogBusy() && !s_isDialogBusy;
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
	return s_hasSubaccount > 0;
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
		return static_cast<SceInt32>(s_accountData->subaccountCount);
	return 0;
}

SceInt32 psnAccountManagerGetRegionCode(void)
{
	if (s_accountData != NULL && s_accountData->loaded) {
		switch (s_accountData->regionFields[11]) {
		case 1: return 1;
		case 2: return 2;
		case 3: return 3;
		case 4: return 4;
		case 5: return 5;
		default: break;
		}
	}
	return 0;
}

const wchar_t *psnAccountManagerGetMasterSigninId(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return s_accountData->masterSigninId;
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

const wchar_t *psnAccountManagerGetSubaccountSigninId(SceInt32 index)
{
	SceInt32 count = psnAccountManagerGetSubaccountCount();
	if (index < count && s_accountData != NULL)
		return s_accountData->subaccounts[index].signinId;
	return NULL;
}

void psnAccountManagerInitSession(PsnAsyncCallback *cb)
{
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	if (s_hasAccount && SceNpManager_D4180D28() != 0 && !s_needReauth) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}

	SceUInt8 dlgParam[0xE0];
	SceUInt8 extParam[0x84];
	SceUInt8 optFlags[4] = { 0, 0, 0, 0 };
	sceClibMemset(dlgParam, 0, sizeof(dlgParam));
	sceClibMemset(extParam, 0, sizeof(extParam));
	*reinterpret_cast<SceInt32 *>(dlgParam) = -1;
	*reinterpret_cast<SceUInt32 *>(dlgParam + 0x50) = reinterpret_cast<SceUInt32>(dlgParam) - 0x3F2E5EF7u;
	*reinterpret_cast<SceUInt32 *>(dlgParam + 0x54) = 2;
	dlgParam[0x70] = 0xFF;
	*reinterpret_cast<SceUInt16 *>(extParam + 0) = 1;
	*reinterpret_cast<SceUInt16 *>(extParam + 2) = 1;
	*reinterpret_cast<SceUInt16 *>(extParam + 8) = 1;
	(void)optFlags;

	SceInt32 ret = SceCommonDialog_243D6A36(dlgParam, extParam);
	if (ret != 0) {
		if (cb != NULL) {
			cb->onComplete(ret);
			delete cb;
		}
	} else {
		s_dialogCb = cb;
		s_isDialogBusy = true;
		s_waitingNetCheckBg = true;
		s_activeDialogType = 1;
	}
}

void psnAccountManagerAuthenticate(PsnAsyncCallback *cb)
{
	psnCommerce2ResetState();
	if (s_accountData == NULL)
		s_accountData = new PsnAccountData();
	if (s_accountData->loaded) {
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
	s_accountData->loaded = false;
	PsnCommerce2Request *req = new Commerce2ReqAuth(
		"Authenticate",
		SceNpCommerce2_B75D54D3, SceNpCommerce2_4A36892A, SceNpCommerce2_FE0EB375,
		0, "", "", 1);
	psnCommerce2Enqueue(req, new AuthCommerce2Cb(cb));
}

void psnAccountManagerChangePassword(const paf::wstring &newPw, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL || s_accountData->verifiedPassword.empty())
		return;
	UpdatePasswordCb *c2cb = new UpdatePasswordCb(cb, newPw, s_accountData->verifiedPassword);
	PsnCommerce2Request *req = new Commerce2Req2<const char *, const char *>(
		"UpdatePassword",
		SceNpCommerce2_F4DD3FD8, SceNpCommerce2_2FC09E2B, SceNpCommerce2_A4C52416,
		c2cb->m_newPw.c_str(), c2cb->m_oldPw.c_str());
	psnCommerce2Enqueue(req, c2cb);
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
	const wchar_t *subId = s_accountData->subaccounts[subIdx].signinId;
	ResetSubPasswordCb *c2cb = new ResetSubPasswordCb(cb, subId, newPw);
	PsnCommerce2Request *req = new Commerce2Req2<const char *, const char *>(
		"ResetSubAccountPassword",
		SceNpCommerce2_9A24EB17, SceNpCommerce2_92DF40CC, SceNpCommerce2_4FB61A81,
		ScePafMisc_A7C6AF5C(&c2cb->m_subId),
		ScePafMisc_A7C6AF5C(&c2cb->m_newPw));
	psnCommerce2Enqueue(req, c2cb);
}

void psnAccountManagerQueryFriendPrivacy(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	enqueueBackgroundJob(new FriendListPrivacyReadJob(cb));
}

SceInt32 psnAccountManagerGetFriendPrivacy(void)
{
	if (s_accountData != NULL)
		return s_accountData->friendPrivacy;
	return 4;
}

void psnAccountManagerSetFriendPrivacy(SceInt32 level, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	enqueueBackgroundJob(new FriendListPrivacyWriteJob(level, cb));
}

void psnAccountManagerQueryActivityPrivacy(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	enqueueBackgroundJob(new ActivityPrivacyReadJob(cb));
}

SceInt32 psnAccountManagerGetActivityPrivacy(void)
{
	if (s_accountData != NULL)
		return s_accountData->activityPrivacy;
	return 4;
}

void psnAccountManagerSetActivityPrivacy(SceInt32 level, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	enqueueBackgroundJob(new ActivityPrivacyWriteJob(level, cb));
}

void psnAccountManagerQueryTrophyPrivacy(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	s_hasTrophyPrivacy = false;
	enqueueBackgroundJob(new TrophyPrivacyReadJob(cb));
}

SceInt32 psnAccountManagerGetTrophyPrivacy(void)
{
	if (s_accountData != NULL)
		return s_accountData->trophyPrivacy;
	return 4;
}

void psnAccountManagerSetTrophyPrivacy(SceInt32 level, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	enqueueBackgroundJob(new TrophyPrivacyWriteJob(level, cb));
}

bool psnAccountManagerHasTrophyPrivacy(void)
{
	return s_hasTrophyPrivacy;
}

void psnAccountManagerQueryMessageSetting(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	enqueueBackgroundJob(new MessageFilterReadJob(cb));
}

SceInt32 psnAccountManagerGetFriendRequest(void)
{
	if (s_accountData != NULL)
		return s_accountData->friendRequestLevel;
	return 4;
}

SceInt32 psnAccountManagerGetMessageReceive(void)
{
	if (s_accountData != NULL)
		return s_accountData->messageReceiveLevel;
	return 4;
}

void psnAccountManagerSetMessageSetting(SceInt32 friendReq, SceInt32 msgRecv, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	enqueueBackgroundJob(new MessageFilterWriteJob(friendReq, msgRecv, cb));
}

bool psnAccountManagerHasPurchaseLimit(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->regionFields[8] != 0);
	return false;
}

bool psnAccountManagerHasVideoService(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->regionFields[8] & 2) != 0;
	return false;
}

bool psnAccountManagerHasVideoService2(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->regionFields[8] & 4) != 0;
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
	char env[16];
	sceNpCommonGetNpEnviroment(env);
	const char *modelStr = (paf::system::Model::GetType() == 0) ? "VT" : "DC";
	paf::string countryUp(s_accountData->countryStr);
	for (SceSize i = 0; i < countryUp.size(); ++i) {
		if (countryUp[i] >= 'a' && countryUp[i] <= 'z')
			countryUp[i] = static_cast<char>(countryUp[i] - 32);
	}
	char url[128];
	sce_paf_snprintf(url, 0x75u,
		"https://nsx.sec.%s.dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr/c/NSXVID/NSXVID-PN.%s.%s-GLOBAL.xml",
		env, modelStr, countryUp.c_str());
	s_httpClient->request(url, 0, new NsxGlobalXmlCb(cb));
}

bool psnAccountManagerCanRestrictContent(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->regionFields[5] & 0x20) != 0;
	return false;
}

void psnAccountManagerGetPurchaseLimits(SceUInt32 *outCount, const SceInt32 **outLimits)
{
	if (s_accountData != NULL && s_accountData->loaded) {
		if (outCount != NULL)
			*outCount = s_accountData->purchaseLimitCount;
		if (outLimits != NULL)
			*outLimits = s_accountData->purchaseLimits;
	}
}

void psnAccountManagerFormatCurrency(wchar_t *outBuf, SceInt32 maxLen, SceInt32 amount)
{
	if (outBuf == NULL || maxLen == 0)
		return;
	outBuf[0] = L'\0';
	if (s_accountData == NULL || !s_accountData->loaded)
		return;

	const wchar_t *sym = s_accountData->currencySymbol;
	SceInt32 symLen = static_cast<SceInt32>(sce_paf_wcslen(sym));
	SceUInt16 decimals = s_accountData->currencyDecimals;
	bool hasSpace = s_accountData->currencyHasSpace;
	bool symAfter = (s_accountData->currencySymbolPos == 1);
	SceInt32 thouLen = static_cast<SceInt32>(sce_paf_wcslen(s_accountData->currencyThousandsSep));
	SceInt32 decLen = static_cast<SceInt32>(sce_paf_wcslen(s_accountData->currencyDecimalSep));

	wchar_t *tmp = new wchar_t[maxLen];
	if (tmp == NULL)
		return;

	bool neg = false;
	if (amount < 0) {
		neg = true;
		amount = -amount;
	}

	SceInt32 pos = maxLen - 1;
	if (pos < 0) {
		delete[] tmp;
		return;
	}
	tmp[pos] = L'\0';

	if (neg) {
		if (--pos < 0) {
			delete[] tmp;
			return;
		}
		tmp[pos] = L')';
	}

	if (symAfter) {
		pos -= symLen;
		if (pos < 0) {
			delete[] tmp;
			return;
		}
		sce_paf_memcpy(&tmp[pos], sym, static_cast<SceSize>(symLen) * sizeof(wchar_t));
		if (hasSpace) {
			if (--pos < 0) {
				delete[] tmp;
				return;
			}
			tmp[pos] = L' ';
		}
	}

	if (decimals != 0) {
		for (SceUInt16 d = 0; d < decimals; ++d) {
			if (decLen > 0) {
				if (--pos < 0) {
					delete[] tmp;
					return;
				}
				tmp[pos] = static_cast<wchar_t>((amount % 10) + L'0');
			}
			amount /= 10;
		}
		pos -= decLen;
		if (pos < 0) {
			delete[] tmp;
			return;
		}
		sce_paf_memcpy(&tmp[pos], s_accountData->currencyDecimalSep, static_cast<SceSize>(decLen) * sizeof(wchar_t));
	}

	if (amount > 0) {
		SceInt32 group = 0;
		while (amount > 0) {
			if (group == 3) {
				pos -= thouLen;
				if (pos < 0) {
					delete[] tmp;
					return;
				}
				sce_paf_memcpy(&tmp[pos], s_accountData->currencyThousandsSep, static_cast<SceSize>(thouLen) * sizeof(wchar_t));
				group = 0;
			}
			if (--pos < 0) {
				delete[] tmp;
				return;
			}
			tmp[pos] = static_cast<wchar_t>((amount % 10) + L'0');
			++group;
			amount /= 10;
		}
	} else {
		if (--pos < 0) {
			delete[] tmp;
			return;
		}
		tmp[pos] = L'0';
	}

	if (!symAfter) {
		if (hasSpace) {
			if (--pos < 0) {
				delete[] tmp;
				return;
			}
			tmp[pos] = L' ';
		}
		pos -= symLen;
		if (pos < 0) {
			delete[] tmp;
			return;
		}
		sce_paf_memcpy(&tmp[pos], sym, static_cast<SceSize>(symLen) * sizeof(wchar_t));
	}

	if (neg) {
		if (--pos < 0) {
			delete[] tmp;
			return;
		}
		tmp[pos] = L'(';
	}

	sce_paf_wcsncpy(outBuf, &tmp[pos], static_cast<SceSize>(maxLen));
	delete[] tmp;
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
	s_accountData->panelCache.categories.clear();
	for (SceInt32 i = 0; i < 4; ++i) {
		s_accountData->panelCache.slots[i].catId = -1;
		s_accountData->panelCache.slots[i].startIndex = -1;
		s_accountData->panelCache.slots[i].count = 0;
	}
	psnHttpXmlEnqueue(psnHttpXmlCreateGetPanelCategories(-1), new GetPanelCatsXmlCb(cb));
}

void psnAccountManagerFetchPanelRange(SceUInt32 catIdx, SceUInt32 startIdx, SceUInt32 endIdx, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (catIdx >= s_accountData->panelCache.categories.size() && cb != NULL) {
		cb->onComplete(static_cast<SceInt32>(0x80AF0082u));
		delete cb;
	}
	requestCacheRange(catIdx, startIdx, endIdx, cb, &s_accountData->panelCache, fetchPanelPage);
}

bool psnAccountManagerHasPanelCategory(SceUInt32 catIdx)
{
	if (s_accountData != NULL) {
		PsnCategoryEntry *cat = (catIdx < s_accountData->panelCache.categories.size())
			? &s_accountData->panelCache.categories[catIdx] : NULL;
		if (cat != NULL)
			return (cat->flags & 1u) != 0;
	}
	return false;
}

SceInt32 psnAccountManagerGetPanelCount(SceUInt32 catIdx)
{
	if (s_accountData != NULL) {
		PsnCategoryEntry *cat = (catIdx < s_accountData->panelCache.categories.size())
			? &s_accountData->panelCache.categories[catIdx] : NULL;
		if (cat != NULL && (cat->flags & 1u) != 0)
			return static_cast<SceInt32>(cat->totalCount);
	}
	return 0;
}

SceInt32 psnAccountManagerGetPanelInfo(SceInt32 catIdx, SceInt32 itemIdx, PsnPanelInfo *outInfo)
{
	if (s_accountData == NULL)
		return PSN_ERR_INVALID_STATE;
	SceInt32 catId = s_accountData->panelCache.categories[catIdx].id;
	SceInt32 slot = -1;
	for (SceInt32 i = 0; i < 4; ++i) {
		if (s_accountData->panelCache.slots[i].catId == catId &&
		    s_accountData->panelCache.slots[i].count != 0 &&
		    s_accountData->panelCache.slots[i].startIndex == (itemIdx & ~63)) {
			slot = i;
			break;
		}
	}
	if (slot < 0)
		return PSN_ERR_INVALID_STATE;
	if (outInfo != NULL) {
		SceInt32 offset = itemIdx - s_accountData->panelCache.slots[slot].startIndex;
		const PsnPanelItem &item = s_accountData->panelCache.items[slot][offset];
		outInfo->id = item.id;
		outInfo->url = item.url.c_str();
		outInfo->color = swapBytes32(item.color);
	}
	return 0;
}

static SceInt32 findProfileLanguageIndex(const wchar_t *name)
{
	for (SceInt32 i = 0; i < 23; ++i) {
		paf::IDParam id(kProfileLangRcoHashes[i]);
		const wchar_t *s = g_psnPlugin->GetString(id);
		if (sce_paf_wcscmp(s, name) == 0)
			return i;
	}
	return -1;
}

void psnAccountManagerSetProfilePanel(const paf::wstring *langArr, const paf::wstring *aboutMe,
				      const SceInt32 *avatarId, const SceInt32 *panelId,
				      PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	SceInt32 langIds[4];
	const SceInt32 *langIdsPtr = NULL;
	if (langArr != NULL) {
		sce_paf_memset(langIds, 0, sizeof(langIds));
		langIds[0] = findProfileLanguageIndex(langArr[0].c_str());
		langIds[1] = findProfileLanguageIndex(langArr[1].c_str());
		langIds[2] = findProfileLanguageIndex(langArr[2].c_str());
		langIdsPtr = langIds;
	}
	char aboutBuf[64];
	const char *aboutPtr = NULL;
	if (aboutMe != NULL) {
		sce_paf_memset(aboutBuf, 0, sizeof(aboutBuf));
		paf::common::EncodedString enc;
		ScePafMisc_DCBA2BD4(&enc, aboutMe->c_str(), 2);
		sce_paf_strncpy(aboutBuf, ScePafMisc_A7C6AF5C(&enc), 64);
		ScePafMisc_B45A7521(&enc);
		aboutPtr = aboutBuf;
	}
	PsnHttpXmlRequest *req = psnHttpXmlCreateUpdateProfile(
		NULL, langIdsPtr, aboutPtr, avatarId, NULL, 3, panelId);
	psnHttpXmlEnqueue(req, new UpdateProfileXmlCb(cb));
}

void psnAccountManagerGetSubaccountControls(SceInt32 subIdx, bool *outContentRestrict,
					    bool *outChatRestrict, SceInt32 *outPurchaseLimit)
{
	if (s_accountData == NULL)
		return;
	SceInt32 count = psnAccountManagerGetSubaccountCount();
	if (subIdx >= count)
		return;
	const PsnSubaccountEntry &e = s_accountData->subaccounts[subIdx];
	if (outContentRestrict != NULL)
		*outContentRestrict = e.contentRestrict;
	if (outChatRestrict != NULL)
		*outChatRestrict = e.chatRestrict;
	if (outPurchaseLimit != NULL)
		*outPurchaseLimit = e.hasPurchaseLimit ? e.purchaseLimit : -1;
}

void psnAccountManagerSetSubaccountControls(SceInt32 subIdx, bool chatRestrict, bool contentRestrict,
					    SceInt32 limitIdx, PsnAsyncCallback *cb)
{
	SceInt32 count = psnAccountManagerGetSubaccountCount();
	if (subIdx >= count)
		return;
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	const PsnSubaccountEntry &e = s_accountData->subaccounts[subIdx];
	SceInt32 limitVal = e.purchaseLimit;
	bool hasLimit = false;
	if (limitIdx >= 0 && limitIdx < static_cast<SceInt32>(s_accountData->purchaseLimitCount)) {
		hasLimit = true;
		limitVal = s_accountData->purchaseLimits[limitIdx];
	}
	SetSubControlsCb *c2cb = new SetSubControlsCb(
		cb, subIdx, e.signinId, contentRestrict, chatRestrict, hasLimit, limitVal);
	PsnCommerce2Request *req = new Commerce2ReqSubControls(
		"SetSubAccountControls",
		SceNpCommerce2_5402711A, SceNpCommerce2_6632CE20, SceNpCommerce2_10B76A6F,
		ScePafMisc_A7C6AF5C(&c2cb->m_subId),
		contentRestrict ? 1 : 0, chatRestrict ? 1 : 0,
		hasLimit ? 1 : 0, limitVal);
	psnCommerce2Enqueue(req, c2cb);
}

void psnAccountManagerSetActivation(SceInt32 contentType, bool activate, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (!s_accountData->encryptedPassword.empty()) {
		startDrmJob(cb, contentType, activate);
		return;
	}
	PsnCommerce2Request *req = new Commerce2Req0(
		"GetEncryptedPassword",
		SceNpCommerce2_07C16199, SceNpCommerce2_B7387C96, SceNpCommerce2_D35F548B);
	psnCommerce2Enqueue(req, new GetEncPasswordCb(cb, contentType, activate));
}

bool psnAccountManagerHasAccount(void)
{
	return s_isSignedIn;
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
	if (locale >= 0 && locale <= 19)
		return kNpLanguageCodes[locale];
	return NULL;
}

void psnAccountManagerSetLocale(SceInt32 locale)
{
	applyLocaleToUi(locale);
}

SceInt32 psnAccountManagerGetAvatarId(void)
{
	if (s_accountData != NULL && s_accountData->hasProfileInfo)
		return s_accountData->avatarId;
	return 0;
}

SceInt32 psnAccountManagerGetPanelId(void)
{
	return s_panelId;
}

const char *psnAccountManagerGetPanelUrl(void)
{
	return s_panelUrl;
}

void psnAccountManagerLaunchSignup(void (*cb)(SceInt32), bool isQuick)
{
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL)
			cb(static_cast<SceInt32>(0x80AF0021u));
		return;
	}
	enqueueBackgroundJob(new SignupJob(isQuick));
	if (cb != NULL)
		cb(0);
}

void psnAccountManagerFetchAvatarCategories1(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (s_accountData->hasAvatarXml) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	char env[16];
	sceNpCommonGetNpEnviroment(env);
	char url[128];
	sce_paf_snprintf(url, 0x63u,
		"http://static-resource.%s.community.playstation.net/np/resource/basic/avatar.xml", env);
	s_isAvatarXmlBusy = true;
	s_httpClient->request(url, 0, new AvatarXmlCb(cb));
}

void psnAccountManagerFetchAvatarCategories2(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (s_accountData->authEntitlementId > 0) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	if (s_npAuthReqId >= 0) {
		sceNpAuthDestroyRequest(s_npAuthReqId);
		s_npAuthReqId = -1;
	}
	SceNpAuthRequestParameter param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.size = sizeof(param);
	param.version.major = 3;
	param.version.minor = 0;
	SceUInt32 idx = 4;
	SceUInt32 regionMinus1 = static_cast<SceUInt32>(s_accountData->regionFields[11] - 1);
	if (regionMinus1 < 4u)
		idx = regionMinus1;
	param.serviceId = kNpAuthServiceIds[idx];
	param.ticketCb = onNpAuthCallback;
	param.cbArg = cb;

	s_npAuthReqId = sceNpAuthCreateStartRequest(&param);
	if (s_npAuthReqId < 0 && cb != NULL) {
		cb->onComplete(s_npAuthReqId);
		delete cb;
	}
}

void psnAccountManagerFetchAvatarCategories3(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	s_accountData->avatarCache.categories.clear();
	for (SceInt32 i = 0; i < 4; ++i) {
		s_accountData->avatarCache.slots[i].catId = -1;
		s_accountData->avatarCache.slots[i].startIndex = -1;
		s_accountData->avatarCache.slots[i].count = 0;
	}
	PsnCategoryEntry defEntry;
	s_accountData->avatarCache.categories.resize(0, defEntry);
	psnHttpXmlEnqueue(psnHttpXmlCreateGetAvatarCategories(s_accountLocale), new GetAvatarCatsXmlCb(cb));
}

SceUInt32 psnAccountManagerGetAvatarCategoryCount(void)
{
	if (s_accountData != NULL)
		return s_accountData->avatarCache.categories.size();
	return 0;
}

SceInt32 psnAccountManagerGetAvatarCategoryInfo(SceUInt32 idx, PsnAvatarCategoryInfo *outInfo)
{
	if (s_accountData == NULL || idx >= s_accountData->avatarCache.categories.size())
		return PSN_ERR_INVALID_STATE;
	static const PsnCategoryEntry s_empty;
	const PsnCategoryEntry &cat = (idx < s_accountData->avatarCache.categories.size())
		? s_accountData->avatarCache.categories[idx]
		: s_empty;
	if (outInfo != NULL) {
		outInfo->id = cat.id;
		outInfo->name = cat.name.c_str();
	}
	return 0;
}

bool psnAccountManagerHasAvatarCategory(SceUInt32 idx)
{
	if (s_accountData != NULL && idx < s_accountData->avatarCache.categories.size())
		return (s_accountData->avatarCache.categories[idx].flags & 1u) != 0;
	return false;
}

SceInt32 psnAccountManagerGetAvatarCount(SceUInt32 idx)
{
	if (s_accountData != NULL) {
		PsnCategoryEntry *cat = (idx < s_accountData->avatarCache.categories.size())
			? &s_accountData->avatarCache.categories[idx] : NULL;
		if (cat != NULL && (cat->flags & 1u) != 0)
			return static_cast<SceInt32>(cat->totalCount);
	}
	return 0;
}

void psnAccountManagerFetchAvatarRange(SceUInt32 catIdx, SceUInt32 startIdx, SceUInt32 endIdx, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (catIdx >= s_accountData->avatarCache.categories.size() && cb != NULL) {
		cb->onComplete(static_cast<SceInt32>(0x80AF0082u));
		delete cb;
	}
	requestCacheRange(catIdx, startIdx, endIdx, cb, &s_accountData->avatarCache, fetchAvatarPage);
}

SceInt32 psnAccountManagerGetAvatarInfo(SceInt32 catIdx, SceInt32 itemIdx, PsnAvatarItemInfo *outInfo)
{
	if (s_accountData == NULL)
		return PSN_ERR_INVALID_STATE;
	SceInt32 catId = s_accountData->avatarCache.categories[catIdx].id;
	SceInt32 slot = -1;
	for (SceInt32 i = 0; i < 4; ++i) {
		if (s_accountData->avatarCache.slots[i].catId == catId &&
		    s_accountData->avatarCache.slots[i].count != 0 &&
		    s_accountData->avatarCache.slots[i].startIndex == (itemIdx & ~63)) {
			slot = i;
			break;
		}
	}
	if (slot < 0)
		return PSN_ERR_INVALID_STATE;
	if (outInfo != NULL) {
		SceInt32 offset = itemIdx - s_accountData->avatarCache.slots[slot].startIndex;
		const PsnAvatarItem &item = s_accountData->avatarCache.items[slot][offset];
		outInfo->id = item.id;
		outInfo->url = item.url.c_str();
	}
	return 0;
}

bool psnAccountManagerIsTwitterRestricted(void)
{
	return s_chatRestricted;
}

void psnAccountManagerFetchTwitterAuth(PsnAsyncCallback *cb)
{
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	s_activeJob = paf::common::SharedPtr<paf::job::JobItem>(static_cast<paf::job::JobItem *>(new TwitterBindJob(cb)));
	if (s_activeJob.get() != NULL) {
		s_isDialogBusy = true;
		paf::job::JobQueue::default_queue->Enqueue(s_activeJob);
		s_jobSema->Acquire();
	} else if (cb != NULL) {
		cb->onComplete(static_cast<SceInt32>(0x80AF0022u));
		delete cb;
	}
}

void psnAccountManagerDeleteTwitterAccount(PsnAsyncCallback *cb)
{
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	s_activeJob = paf::common::SharedPtr<paf::job::JobItem>(static_cast<paf::job::JobItem *>(new TwitterUnbindJob(cb)));
	if (s_activeJob.get() != NULL) {
		paf::job::JobQueue::default_queue->Enqueue(s_activeJob);
		s_jobSema->Acquire();
	} else if (cb != NULL) {
		cb->onComplete(static_cast<SceInt32>(0x80AF0022u));
		delete cb;
	}
}

const wchar_t *psnAccountManagerGetAboutMe(void)
{
	if (s_accountData != NULL && s_accountData->hasProfileInfo)
		return s_accountData->aboutMe.c_str();
	if (s_isNpDebugEnv)
		return L"Nav-only NP is On";
	return L"";
}

const wchar_t *psnAccountManagerGetDefaultLanguage(void)
{
	paf::IDParam id(0xAF471967u);
	return g_psnPlugin->GetString(id);
}

const wchar_t *psnAccountManagerGetLanguageName(SceInt32 langId)
{
	paf::IDParam noneId(0xAF471967u);
	const wchar_t *res = g_psnPlugin->GetString(noneId);
	if (static_cast<SceUInt32>(langId) < 23u) {
		paf::IDParam id(kProfileLangRcoHashes[langId]);
		res = g_psnPlugin->GetString(id);
	}
	return res;
}

static const wchar_t *getMyLanguageSlot(SceUInt32 slot1Based)
{
	paf::IDParam noneId(0xAF471967u);
	const wchar_t *res = g_psnPlugin->GetString(noneId);
	if (s_accountData != NULL && s_accountData->hasProfileInfo &&
	    slot1Based >= 1u && slot1Based <= 3u) {
		res = psnAccountManagerGetLanguageName(s_accountData->myLanguages[slot1Based - 1u]);
	}
	return res;
}

const wchar_t *psnAccountManagerGetMyLanguage1(void) { return getMyLanguageSlot(1); }
const wchar_t *psnAccountManagerGetMyLanguage2(void) { return getMyLanguageSlot(2); }
const wchar_t *psnAccountManagerGetMyLanguage3(void) { return getMyLanguageSlot(3); }

const char *psnAccountManagerGetAvatarUrl(void)
{
	return s_avatarUrl;
}

SceUInt32 psnAccountManagerGetPanelColor(void)
{
	return s_panelColor;
}

void psnAccountManagerSetAvatar(SceInt32 avatarId, const char *url, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	PsnHttpXmlRequest *req = psnHttpXmlCreateSetAvatar(
		avatarId, url, 3, s_npAuthReqId, s_accountData->authEntitlementId);
	psnHttpXmlEnqueue(req, new SetAvatarXmlCb(cb));
}

void psnAccountManagerCancelRequest(void)
{
	psnAccountManagerStop();
}

SceInt32 psnAccountManagerGetCountryId(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return s_accountData->countryCode16;
	return 0x7F7F;
}

const wchar_t *psnAccountManagerGetCountryName(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return s_accountData->countryName.c_str();
	return L"";
}

const wchar_t *psnAccountManagerGetGender(void)
{
	if (s_accountData == NULL || !s_accountData->hasNameInfo || g_psnPlugin == NULL)
		return L"-";
	SceUInt32 hash;
	switch (s_accountData->gender) {
	case 1:
		hash = 0xBA062FB4u;
		break;
	case 2:
		hash = 0xBEBB1BD8u;
		break;
	default:
		hash = 0xAF471967u;
		break;
	}
	paf::IDParam id(hash);
	return g_psnPlugin->GetString(id);
}

SceInt32 psnAccountManagerGetLocaleFromName(const wchar_t *langName)
{
	for (SceInt32 i = 0; i < 20; ++i) {
		paf::IDParam id(kLocaleRcoHashes[i]);
		if (sce_paf_wcscmp(g_psnPlugin->GetString(id), langName) == 0)
			return i;
	}
	return -1;
}

const wchar_t *psnAccountManagerGetLanguageDisplayName(SceInt32 locale)
{
	if (static_cast<SceUInt32>(locale) < 20u) {
		paf::IDParam id(kLocaleRcoHashes[locale]);
		return g_psnPlugin->GetString(id);
	}
	return L"";
}

const wchar_t *psnAccountManagerGetCurrentLanguageName(void)
{
	return psnAccountManagerGetLanguageDisplayName(s_accountLocale);
}

void psnAccountManagerGetAvailableLanguages(SceInt32 *outCount, const SceInt32 **outLocales)
{
	if (s_accountData != NULL && s_accountData->hasSupportedLangs) {
		*outCount = static_cast<SceInt32>(s_accountData->supportedLangs.size());
		if (outLocales != NULL)
			*outLocales = &s_accountData->supportedLangs[0];
	} else {
		*outCount = 0;
		if (outLocales != NULL)
			*outLocales = NULL;
	}
}

SceInt32 psnAccountManagerGetNameOrder(void)
{
	if (s_accountData != NULL && s_accountData->loaded && s_accountData->regionFields[2] == 2)
		return 2;
	return 1;
}

SceInt32 psnAccountManagerGetAddressFormatType(void)
{
	if (s_accountData != NULL && s_accountData->loaded) {
		switch (s_accountData->regionFields[1]) {
		case 2: return 2;
		case 3: return 3;
		case 4: return 4;
		case 5: return 5;
		case 6: return 6;
		case 7: return 7;
		case 8: return 8;
		default: break;
		}
	}
	return 1;
}

SceInt32 psnAccountManagerGetPostcodeKeyboardType(void)
{
	if (s_accountData != NULL && s_accountData->loaded && s_accountData->regionFields[10] == 1)
		return 1;
	return 2;
}

bool psnAccountManagerHasPostcodeSearch(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->regionFields[5] & 0x10) != 0;
	return false;
}

bool psnAccountManagerHasOptin(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->accountType == 1 || s_accountData->regionFields[4] == 2);
	return false;
}

bool psnAccountManagerHasOptinPartner(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->regionFields[5] & 0x80) == 0;
	return false;
}

bool psnAccountManagerIsNameReadOnly(void)
{
	if (s_accountData != NULL && s_accountData->loaded)
		return (s_accountData->regionFields[5] & 8) != 0;
	return false;
}

bool psnAccountManagerHasStateList(void)
{
	return (s_accountData != NULL && s_accountData->provinces != NULL &&
		s_accountData->provinces->count != 0);
}

void psnAccountManagerGetStateList(SceInt32 *outCount, const paf::wstring **outList)
{
	if (s_accountData != NULL) {
		*outCount = static_cast<SceInt32>(s_accountData->provinces->count);
		*outList = s_accountData->provinces->names;
	} else {
		*outCount = 0;
		*outList = NULL;
	}
}

bool psnAccountManagerHasCityList(void)
{
	return (s_accountData != NULL && s_accountData->provinces != NULL &&
		s_accountData->provinces->count != 0 &&
		s_accountData->provinces->cities != NULL &&
		s_accountData->provinces->cities[0].count != 0);
}

void psnAccountManagerGetCityList(const paf::wstring *state, SceInt32 *outCount, const paf::wstring **outList)
{
	*outCount = 0;
	*outList = NULL;
	if (s_accountData == NULL || s_accountData->provinces == NULL || s_accountData->provinces->count == 0)
		return;
	PsnProvinceList *provs = s_accountData->provinces;
	for (SceUInt32 i = 0; i < provs->count; ++i) {
		if (sce_paf_wcscmp(provs->names[i].c_str(), state->c_str()) == 0) {
			*outCount = static_cast<SceInt32>(provs->cities[i].count);
			*outList = provs->cities[i].names;
			return;
		}
	}
}

const wchar_t *psnAccountManagerGetMaskedPassword(void)
{
	if (s_accountData != NULL && !s_accountData->verifiedPassword.empty())
		return s_accountData->verifiedPassword.c_str();
	return NULL;
}

const wchar_t *psnAccountManagerGetFirstName(void)
{
	if (s_accountData != NULL && s_accountData->hasNameInfo)
		return s_accountData->firstName;
	return NULL;
}

const wchar_t *psnAccountManagerGetLastName(void)
{
	if (s_accountData != NULL && s_accountData->hasNameInfo)
		return s_accountData->lastName;
	return NULL;
}

const wchar_t *psnAccountManagerGetAddress1(void)
{
	if (s_accountData != NULL && s_accountData->hasAddressInfo)
		return s_accountData->address1;
	return NULL;
}

const wchar_t *psnAccountManagerGetAddress2(void)
{
	if (s_accountData != NULL && s_accountData->hasAddressInfo)
		return s_accountData->address2;
	return NULL;
}

const wchar_t *psnAccountManagerGetAddress3(void)
{
	if (s_accountData != NULL && s_accountData->hasAddressInfo)
		return s_accountData->address3;
	return NULL;
}

const wchar_t *psnAccountManagerGetCity(void)
{
	if (s_accountData != NULL && s_accountData->hasAddressInfo)
		return s_accountData->city;
	return NULL;
}

const wchar_t *psnAccountManagerGetState(void)
{
	if (s_accountData != NULL && s_accountData->hasAddressInfo)
		return s_accountData->state;
	return NULL;
}

const wchar_t *psnAccountManagerGetPostcode(void)
{
	if (s_accountData != NULL && s_accountData->hasAddressInfo)
		return s_accountData->postcode;
	return NULL;
}

void psnAccountManagerSearchPostcode(const paf::wstring *postcode, PsnAsyncCallback *cb)
{
	SearchPostalCb *c2cb = new SearchPostalCb(cb, *postcode);
	PsnCommerce2Request *req = new Commerce2Req1<const char *>(
		"GetAddressFromPostalCode",
		SceNpCommerce2_984036CB, SceNpCommerce2_97BE12D0, SceNpCommerce2_F9730784,
		c2cb->m_postal.c_str());
	psnCommerce2Enqueue(req, c2cb);
}

const wchar_t *psnAccountManagerGetSearchAddress1(void)
{
	if (s_accountData != NULL && s_accountData->hasSearchAddress)
		return s_accountData->searchAddress1;
	return NULL;
}

const wchar_t *psnAccountManagerGetSearchCity(void)
{
	if (s_accountData != NULL && s_accountData->hasSearchAddress)
		return s_accountData->searchCity;
	return NULL;
}

const wchar_t *psnAccountManagerGetSearchState(void)
{
	if (s_accountData != NULL && s_accountData->hasSearchAddress)
		return s_accountData->searchState;
	return NULL;
}

SceInt32 psnAccountManagerGetOptin(void)
{
	if (s_accountData != NULL && s_accountData->hasOptinInfo)
		return s_accountData->optin;
	return 0;
}

SceInt32 psnAccountManagerGetOptinPartner(void)
{
	if (s_accountData != NULL && s_accountData->hasOptinInfo)
		return s_accountData->optinPartner;
	return 0;
}

bool psnAccountManagerHasEmailVerifyNotice(void)
{
	if (s_accountData != NULL)
		return s_accountData->hasEmailVerifyXml;
	return false;
}

void psnAccountManagerFetchAccountInfo(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (s_accountData->hasEmailVerifyXml) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	char env[16];
	sceNpCommonGetNpEnviroment(env);
	paf::string countryUp(s_accountData->countryStr);
	for (SceSize i = 0; i < countryUp.size(); ++i) {
		if (countryUp[i] >= 'a' && countryUp[i] <= 'z')
			countryUp[i] = static_cast<char>(countryUp[i] - 32);
	}
	char url[128];
	sce_paf_snprintf(url, 0x7Au,
		"https://nsx.sec.%s.dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr/c/NSXVID/NSXVID-PN.VT.%s-EMAILVERIFY.xml",
		env, countryUp.c_str());
	s_httpClient->request(url, 0, new NsxEmailVerifyXmlCb(cb));
}

void psnAccountManagerFetchLanguageInfo(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (s_accountData->hasSupportedLangs) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	PsnCommerce2Request *req = new Commerce2Req0(
		"GetSupportedCountries",
		SceNpCommerce2_749C8571, SceNpCommerce2_45ACE466, SceNpCommerce2_D09A38DA);
	psnCommerce2Enqueue(req, new GetSupportedCountriesCb(cb));
}

void psnAccountManagerFetchNameInfo(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (s_accountData->hasNameInfo) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	PsnCommerce2Request *req = new Commerce2Req0(
		"GetName",
		SceNpCommerce2_27E08EFA, SceNpCommerce2_DDB75C18, SceNpCommerce2_68CF4B6B);
	psnCommerce2Enqueue(req, new GetNameCb(cb));
}

void psnAccountManagerFetchStateCityList(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (s_accountData->provinces != NULL && s_accountData->provinces->count != 0) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	PsnCommerce2Request *req = new Commerce2Req0(
		"GetProvinces",
		SceNpCommerce2_F8D3F362, SceNpCommerce2_22640144, SceNpCommerce2_C9C5EBF7);
	psnCommerce2Enqueue(req, new GetProvincesCb(cb));
}

void psnAccountManagerFetchAddressInfo(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (s_accountData->hasAddressInfo) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	PsnCommerce2Request *req = new Commerce2Req0(
		"GetResidentialAddress",
		SceNpCommerce2_CAC11D21, SceNpCommerce2_9FA3DB36, SceNpCommerce2_D7B43E47);
	psnCommerce2Enqueue(req, new GetAddressCb(cb));
}

void psnAccountManagerFetchOptinInfo(PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	if (!s_accountData->loaded ||
	    (s_accountData->accountType != 1 && s_accountData->regionFields[4] != 2) ||
	    s_accountData->hasOptinInfo) {
		if (cb != NULL) {
			cb->onComplete(0);
			delete cb;
		}
		return;
	}
	PsnCommerce2Request *req = new Commerce2Req0(
		"GetOptIn",
		SceNpCommerce2_AC9457D4, SceNpCommerce2_9E1F6D58, SceNpCommerce2_8EDA59C2);
	psnCommerce2Enqueue(req, new GetOptinCb(cb));
}

void psnAccountManagerCheckLanguageEula(SceInt32 locale, PsnAsyncCallback *cb)
{
	if (isAnyJobOrDialogBusy()) {
		if (cb != NULL) {
			cb->onComplete(static_cast<SceInt32>(0x80AF0021u));
			delete cb;
		}
		return;
	}
	const char *code = (locale >= 0 && locale <= 19) ? kNpLanguageCodes[locale] : NULL;
	PsnCommerce2Request *req = new Commerce2Req1<const char *>(
		"CheckAccountEula",
		SceNpCommerce2_24257016, SceNpCommerce2_4C1B2B7B, SceNpCommerce2_518197E0, code);
	psnCommerce2Enqueue(req, new Commerce2CallbackBase(cb));
}

void psnAccountManagerAcceptLanguageEula(SceInt32 locale, PsnAsyncCallback *cb)
{
	const char *code = (locale >= 0 && locale <= 19) ? kNpLanguageCodes[locale] : NULL;
	PsnCommerce2Request *req = new Commerce2Req1<const char *>(
		"AcceptEula",
		SceNpCommerce2_76DA0D80, SceNpCommerce2_F40D2B1E, SceNpCommerce2_F50D7BE4, code);
	psnCommerce2Enqueue(req, new Commerce2CallbackBase(cb));
}

void psnAccountManagerSetLanguage(SceInt32 locale, PsnAsyncCallback *cb)
{
	const char *code = (locale >= 0 && locale <= 19) ? kNpLanguageCodes[locale] : NULL;
	PsnCommerce2Request *req = new Commerce2Req1<const char *>(
		"SetAccountLanguage",
		SceNpCommerce2_E324B61B, SceNpCommerce2_12467D66, SceNpCommerce2_AFD1BEE5, code);
	psnCommerce2Enqueue(req, new SetAccountLanguageCb(cb, locale));
}

void psnAccountManagerChangeSigninId(const paf::wstring *newId, PsnAsyncCallback *cb)
{
	SetLoginIdCb *c2cb = new SetLoginIdCb(cb, *newId);
	PsnCommerce2Request *req = new Commerce2Req1<const char *>(
		"SetLoginId",
		SceNpCommerce2_F764DBA5, SceNpCommerce2_0CA0B23F, SceNpCommerce2_7DB5D84A,
		c2cb->m_loginId.c_str());
	psnCommerce2Enqueue(req, c2cb);
}

void psnAccountManagerSetName(const paf::wstring *firstName, const paf::wstring *lastName, PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	SetNameCb *c2cb = new SetNameCb(cb);
	ScePafMisc_EA362AC1(&c2cb->m_first, *firstName, 2);
	ScePafMisc_EA362AC1(&c2cb->m_last, *lastName, 2);
	PsnCommerce2Request *req = new Commerce2ReqSetName(
		"SetName",
		SceNpCommerce2_693EAE89, SceNpCommerce2_E6BB6285, SceNpCommerce2_BD0555F8,
		ScePafMisc_A7C6AF5C(&c2cb->m_first), ScePafMisc_40753A45(&c2cb->m_first),
		ScePafMisc_A7C6AF5C(&c2cb->m_last), ScePafMisc_40753A45(&c2cb->m_last),
		NULL, 0, s_accountData->gender);
	psnCommerce2Enqueue(req, c2cb);
}

void psnAccountManagerSetAddress(const paf::wstring *addr1, const paf::wstring *addr2,
				 const paf::wstring *addr3, const paf::wstring *city,
				 const paf::wstring *state, const paf::wstring *postcode,
				 PsnAsyncCallback *cb)
{
	if (s_accountData == NULL) {
		if (cb != NULL) {
			cb->onComplete(PSN_ERR_INVALID_STATE);
			delete cb;
		}
		return;
	}
	SetAddressCb *c2cb = new SetAddressCb(cb, *addr1, *addr2, *addr3, *city, *state, *postcode);
	PsnCommerce2Request *req = new Commerce2Req1<const void *>(
		"SetResidentialAddress",
		SceNpCommerce2_4E4A2898, SceNpCommerce2_E16A3E4F, SceNpCommerce2_D4D3D6D2,
		&c2cb->m_param);
	psnCommerce2Enqueue(req, c2cb);
}

void psnAccountManagerSetOptin(SceInt32 optin, SceInt32 optinPartner, PsnAsyncCallback *cb)
{
	PsnCommerce2Request *req = new Commerce2Req2<SceInt32, SceInt32>(
		"SetOptIn",
		SceNpCommerce2_1729CBC6, SceNpCommerce2_BC05DE41, SceNpCommerce2_81C509DA,
		optin, optinPartner);
	psnCommerce2Enqueue(req, new SetOptinCb(cb, optin, optinPartner));
}

void psnAccountManagerFetchSigninResult(PsnAsyncCallback *cb)
{
	PsnCommerce2Request *req = new Commerce2Req0(
		"DeleteSession",
		SceNpCommerce2_C737A929, SceNpCommerce2_7E3C9196, SceNpCommerce2_2DC2A0F9);
	psnCommerce2Enqueue(req, new DeleteSessionCb(cb));
}

SceInt32 psnAccountManagerGetLastServerError(void)
{
	return s_lastDrmResult;
}

void psnAccountManagerResetCommerce2(void)
{
	s_needReauth = true;
	SceNpCommerce2_624B7A50();
	SceNpCommerce2_BC89C4D3(3);
	SceNpCommerce2_BC89C4D3(1);
}

bool psnAccountManagerIsCommerce2SessionValid(void)
{
	SceInt32 status = 0;
	SceNpCommerce2_145137BE(&status);
	return s_commerceStatus == status;
}

bool psnAccountManagerIsDialogBusy(void)
{
	return s_activeDialogType == 1;
}

void psnAccountManagerDeleteSession(PsnAsyncCallback *cb)
{
	if (s_accountData != NULL && s_accountData->loaded) {
		delete s_accountData;
		s_accountData = NULL;
		PsnCommerce2Request *req = new Commerce2Req0(
			"DeleteSession",
			SceNpCommerce2_C737A929, SceNpCommerce2_7E3C9196, SceNpCommerce2_2DC2A0F9);
		psnCommerce2Enqueue(req, new DeleteSessionCb(cb));
	} else if (cb != NULL) {
		cb->onComplete(0);
		delete cb;
	}
}

SceInt32 psnAccountManagerGetSigninError(void)
{
	return s_signinError;
}

bool psnAccountManagerIsSessionActive(void)
{
	return SceNpManager_D4180D28() != 0;
}

SceInt32 psnAccountManagerVerifyPassword(const paf::string &pw, PsnAsyncCallback *cb)
{
	VerifyPasswordCb *c2cb = new VerifyPasswordCb(cb, pw);
	PsnCommerce2Request *req = new Commerce2Req1<const char *>(
		"VerifyAccountPassword",
		SceNpCommerce2_9C1C168D, SceNpCommerce2_8E4CB649, SceNpCommerce2_513940B4,
		c2cb->m_pw.c_str());
	psnCommerce2Enqueue(req, c2cb);
	return 0;
}

SceInt32 psnAccountManagerGetDrmResult(void)
{
	return s_lastDrmResult;
}

void psnAccountManagerRefreshSignInState(void)
{
	SceInt32 state = 0;
	s_isSignedIn = (SceNpManager_B24FC028(&state) == 0 && state != 0);
	s_hasAccount = s_isSignedIn && (SceNpManager_A775A452(0) != 0);
	if (s_hasAccount) {
		s_signinError = 0;
		s_chatRestricted = false;
		SceInt32 chatFlag = 0;
		if (sceNpManagerGetChatRestrictionFlag(&chatFlag) >= 0)
			s_chatRestricted = (chatFlag != 0);
	} else {
		s_signinError = SceNpManager_4E94274C();
	}
	s_needReauth = true;
}

bool psnAccountManagerIsAnyJobOrDialogBusy(void)
{
	return (s_activeJob.get() != NULL) ||
	       (s_activeDialogType != 0) ||
	       psnHttpXmlIsBusy() ||
	       s_isAvatarXmlBusy ||
	       psnCommerce2IsBusy();
}

void psnBeginInitSequence(bool showWaitDialog, PsnDeactivateCallback *cb)
{
	s_initSeqShowDialog = showWaitDialog;
	SceInt32 initRes = psnAccountManagerGetInitResult();
	if (initRes < 0) {
		if (cb != NULL) {
			cb->onFinish(initRes);
			delete cb;
		}
		paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
		if (mainPlugin != NULL) {
			void *iface = mainPlugin->GetInterface(1);
			if (iface != NULL) {
				typedef void (*NotifyFn)(void);
				(*reinterpret_cast<NotifyFn *>(static_cast<char *>(iface) + 0x10))();
			}
		}
		return;
	}

	if (s_initSeqShowDialog) {
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = psnGetPlugin();
		paf::IDParam waitId(0x632B6733u);
		param.text.assign(param.resourcePlugin->GetString(waitId));
		param.layout = SceCommonGuiDialog_2A68B4A4;
		param.dimmerColor[0] = 0.0f;
		param.dimmerColor[1] = 0.0f;
		param.dimmerColor[2] = 0.0f;
		param.dimmerColor[3] = 0.0f;
		endTextFieldEdit();
		s_initSeqDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	}

	if (s_initSeqCb != NULL)
		delete s_initSeqCb;
	s_initSeqStep = 0;
	s_initSeqCb = cb;
	kInitSequenceSteps[0](new InitSeqCallback());
}

void psnDeactivateAllSystems(PsnDeactivateCallback *cb)
{
	SceInt32 initRes = psnAccountManagerGetInitResult();
	if (initRes < 0) {
		if (cb != NULL) {
			cb->onFinish(initRes);
			delete cb;
		}
		return;
	}
	s_deactivateAllStep = 0;
	if (s_deactivateAllCb != NULL)
		delete s_deactivateAllCb;
	s_deactivateAllCb = cb;
	kDeactivateAllSteps[0](new DeactivateAllCallback());
}
