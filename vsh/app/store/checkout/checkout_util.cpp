/*
 * SceStoreCheckoutPlugin: session, currency, date/price formatting, and NP/NetCtl helpers
 * (0x8100C0BC..0x8100D83B).
 */
#include "checkout_util.h"
#include "checkout_psm.h"
#include "checkout_url.h"
#include <std/stdio.h>
#include <std/string.h>
#include <std/ctype.h>
#include <thread/thread.h>

extern "C" {
int SceNpCommerce2_E2415631(const void *result, uint32_t index, void *item);
int SceNpCommerce2_1A53A505(const void *result, void *accountInfo);
int SceNpCommerce2_B37493FA(const void *result, void *accountInfo);
int SceNpCommerce2_9DB36783(const void *accountInfo, void *textItem);
int SceNpCommerce2_C1542070(const void *result, void *valueRecord);
int SceNpCommerce2_C46EB548(const void *result, void *valueRecord);
int SceNpCommerce2_64E27331(const void *result, uint32_t index, void *sessionData);
int SceNpCommerce2_AED6006D(const void *result, uint32_t index, void *sessionData);
void SceNpCommerce2_FF13E2C3(const char *label, const char **titleId, int enable);
int SceNpCommerce2_BC44F7F9(const char *skuId, int *isSubscription);
int sceNpCommonGetNpEnviroment(char *env);
int sceNpManagerGetChatRestrictionFlag(int *flag);
int SceNpManager_BF8921C8(int *flag);
int SceNetCtl_E8E8DF18(int *state);
int SceNetCtl_C33D7374(int code, void *info);

void ScePafMisc_09BAD2FF(void *enc, const paf::string *src, int mode);
const wchar_t *ScePafMisc_53948F03(void *enc);
void ScePafMisc_7709D1B2(void *enc, const paf::wstring *src, int mode);
const char *ScePafMisc_A7C6AF5C(void *enc);
void ScePafMisc_B45A7521(void *enc);
}

extern void shellSizeText(paf::wstring *text, SceUInt64 size);

char g_checkoutNpEnv[17];
char g_checkoutSessionCountry[3];
char g_checkoutSessionSignInId[65];
char g_checkoutSessionLanguage[6];
bool g_checkoutIsSubAccount = false;
uint32_t g_checkoutDateFormat = 0;
uint32_t g_checkoutTimeFormat = 0;
uint32_t g_checkoutPaymentMethodFlags = 0;
uint32_t g_checkoutSessionAccountFlags = 0;
uint32_t g_checkoutCardTypeFlags = 0;
uint32_t g_checkoutAddressFormatFlags = 0;
uint32_t g_checkoutSessionRegionFlag = 0;
int32_t g_checkoutTimeZoneOffsetMinutes = 0;
uint32_t g_checkoutTaxDisplayMode = 0;
bool g_checkoutCurrencySpace = false;
uint32_t g_checkoutCurrencyMaxFund = 0;
uint32_t g_checkoutCurrencySymbolPos = 0;
uint32_t g_checkoutCurrencyDecimals = 0;
uint32_t g_checkoutCurrencyPadding = 0;
uint32_t g_checkoutMode = 0;
uint32_t g_checkoutDialogType = 0;
uint32_t g_checkoutSdkVersion = 0;
uint32_t g_checkoutFlags = 0;
int32_t g_checkoutApiType = 0;
uint32_t g_checkoutDownloadFilter = 0;
uint32_t g_checkoutSkuIdCount = 0;
uint32_t g_checkoutProductIdCount = 0;
const char **g_checkoutSkuIdList = NULL;
const char **g_checkoutProductIdList = NULL;
int32_t *g_checkoutEntitlementIds = NULL;
const char *g_checkoutServiceId = NULL;
const char *g_checkoutExtraA = NULL;
const char *g_checkoutExtraB = NULL;
const char *g_checkoutExtraC = NULL;
const char *g_checkoutTitleId = NULL;

static const paf::string s_countryCodeBrazil("br");
paf::string g_checkoutAccountOnlineId("");
CheckoutSecureWString g_checkoutCurrencySymbol(paf::wstring(L""));
CheckoutSecureWString g_checkoutThousandSeparator(paf::wstring(L""));
CheckoutSecureWString g_checkoutDecimalLetter(paf::wstring(L""));
paf::vector<uint32_t> g_checkoutFundAmounts;
paf::thread::Mutex g_checkoutMutex("SceStoreCheckoutMutex", 0);
paf::string g_checkoutPsmTitleId("");
paf::string g_checkoutCurrencyCode("");

static const char *const s_checkoutLanguageTable[20] = {
	"ja", "en", "fr", "es", "de",
	"it", "nl", "pt", "ru", "ko",
	"ch", "zh", "fi", "sv", "da",
	"no", "pl", "pt-br", "en-gb", "tr",
};

static inline paf::wstring utf8PtrToWstring(const char *src)
{
	paf::string utf8(src);
	uint32_t enc[3];
	ScePafMisc_09BAD2FF(enc, &utf8, 1);
	paf::wstring out(ScePafMisc_53948F03(enc));
	ScePafMisc_B45A7521(enc);
	return out;
}

int CheckoutInitCurrency(const CheckoutCommerceSessionData *sessionData)
{
	g_checkoutCurrencyMaxFund = sessionData->maxFund;
	g_checkoutCurrencySpace = (sessionData->symbolWithSpace != 0);
	g_checkoutCurrencySymbolPos = sessionData->symbolPosition;
	g_checkoutCurrencyDecimals = sessionData->decimals;
	g_checkoutCurrencyPadding = sessionData->padding;

	g_checkoutCurrencySymbol = utf8PtrToWstring(sessionData->currencySymbol);
	g_checkoutThousandSeparator = utf8PtrToWstring(sessionData->thousandSeparator);
	g_checkoutDecimalLetter = utf8PtrToWstring(sessionData->decimalLetter);
	g_checkoutCurrencyCode = sessionData->currencyCode;

	for (uint32_t i = 0; i < sessionData->fundCount; ++i) {
		CheckoutCommerceItem item;
		int ret = SceNpCommerce2_E2415631(sessionData, i, &item);
		if (ret < 0)
			return ret;
		if (sessionData->minFund <= item.value[0] && item.value[0] <= sessionData->maxFund)
			g_checkoutFundAmounts.push_back(item.value[0]);
	}

	if (sessionData->minFund <= sessionData->maxFund)
		g_checkoutFundAmounts.push_back(sessionData->maxFund);

	return 0;
}

static inline int loadSessionCommon(const CheckoutCommerceAccountInfo &acct,
				    const CheckoutCommerceValueRecord &rec,
				    const CheckoutCommerceSessionData &sess)
{
	(void)acct;
	(void)rec;
	(void)sess;
	return 0;
}

int CheckoutLoadSessionInfoA(const void *sessionResult)
{
	CheckoutCommerceAccountInfo acctInfo;
	int ret = SceNpCommerce2_1A53A505(sessionResult, &acctInfo);
	if (ret < 0)
		return ret;

	for (uint32_t i = 0; i < 3; ++i)
		g_checkoutSessionCountry[i] = static_cast<char>(sce_paf_tolower(acctInfo.countryCode[i]));

	CheckoutCommerceSignInItem signInItem;
	ret = SceNpCommerce2_9DB36783(&acctInfo, &signInItem);
	if (ret >= 0) {
		sce_paf_strncpy(g_checkoutSessionSignInId, signInItem.signInId, 0x41U);
		sce_paf_strncpy(g_checkoutSessionLanguage, acctInfo.languageCode, 6U);
		g_checkoutIsSubAccount = (acctInfo.accountType == 2);
		g_checkoutAccountOnlineId = acctInfo.onlineId;
		ret = 0;
	}
	if (ret < 0)
		return ret;

	CheckoutCommerceValueRecord valRec;
	ret = SceNpCommerce2_C1542070(sessionResult, &valRec);
	if (ret < 0)
		return ret;

	if (g_checkoutMode == 0x100 && (valRec.values[8] & 1) == 0) {
		ret = static_cast<int>(0x80102283U);
	} else {
		g_checkoutDateFormat = valRec.values[0];
		g_checkoutTimeFormat = valRec.values[1];
		g_checkoutPaymentMethodFlags = valRec.values[5];
		g_checkoutSessionAccountFlags = valRec.values[8];
		g_checkoutCardTypeFlags = valRec.values[9];
		g_checkoutAddressFormatFlags = valRec.values[10];
		g_checkoutSessionRegionFlag = valRec.values[11];
		g_checkoutTimeZoneOffsetMinutes = static_cast<int32_t>(valRec.values[12]);
		g_checkoutTaxDisplayMode = valRec.values[14];
		ret = 0;
	}
	if (ret < 0)
		return ret;

	CheckoutCommerceSessionData sessionData;
	ret = SceNpCommerce2_64E27331(sessionResult, 0, &sessionData);
	if (ret < 0)
		return ret;

	ret = CheckoutInitCurrency(&sessionData);
	if (ret < 0)
		return ret;

	return 0;
}

int CheckoutLoadSessionInfoB(const void *sessionResult)
{
	CheckoutCommerceAccountInfo acctInfo;
	int ret = SceNpCommerce2_B37493FA(sessionResult, &acctInfo);
	if (ret < 0)
		return ret;

	for (uint32_t i = 0; i < 3; ++i)
		g_checkoutSessionCountry[i] = static_cast<char>(sce_paf_tolower(acctInfo.countryCode[i]));

	CheckoutCommerceSignInItem signInItem;
	ret = SceNpCommerce2_9DB36783(&acctInfo, &signInItem);
	if (ret >= 0) {
		sce_paf_strncpy(g_checkoutSessionSignInId, signInItem.signInId, 0x41U);
		sce_paf_strncpy(g_checkoutSessionLanguage, acctInfo.languageCode, 6U);
		g_checkoutIsSubAccount = (acctInfo.accountType == 2);
		g_checkoutAccountOnlineId = acctInfo.onlineId;
		ret = 0;
	}
	if (ret < 0)
		return ret;

	CheckoutCommerceValueRecord valRec;
	ret = SceNpCommerce2_C46EB548(sessionResult, &valRec);
	if (ret < 0)
		return ret;

	if (g_checkoutMode == 0x100 && (valRec.values[8] & 1) == 0) {
		ret = static_cast<int>(0x80102283U);
	} else {
		g_checkoutDateFormat = valRec.values[0];
		g_checkoutTimeFormat = valRec.values[1];
		g_checkoutPaymentMethodFlags = valRec.values[5];
		g_checkoutSessionAccountFlags = valRec.values[8];
		g_checkoutCardTypeFlags = valRec.values[9];
		g_checkoutAddressFormatFlags = valRec.values[10];
		g_checkoutSessionRegionFlag = valRec.values[11];
		g_checkoutTimeZoneOffsetMinutes = static_cast<int32_t>(valRec.values[12]);
		g_checkoutTaxDisplayMode = valRec.values[14];
		ret = 0;
	}
	if (ret < 0)
		return ret;

	CheckoutCommerceSessionData sessionData;
	ret = SceNpCommerce2_AED6006D(sessionResult, 0, &sessionData);
	if (ret < 0)
		return ret;

	ret = CheckoutInitCurrency(&sessionData);
	if (ret < 0)
		return ret;

	return 0;
}

void CheckoutResetSessionInfo()
{
	g_checkoutIsSubAccount = false;
	g_checkoutDateFormat = 0;
	g_checkoutTimeFormat = 0;
	g_checkoutPaymentMethodFlags = 0;
	g_checkoutSessionAccountFlags = 0;
	g_checkoutCardTypeFlags = 0;
	g_checkoutAddressFormatFlags = 0;
	g_checkoutSessionRegionFlag = 0;
	g_checkoutTimeZoneOffsetMinutes = 0;
	g_checkoutTaxDisplayMode = 0;
	g_checkoutCurrencySpace = false;
	g_checkoutCurrencyMaxFund = 0;
	g_checkoutCurrencySymbolPos = 0;
	g_checkoutCurrencyDecimals = 0;
	g_checkoutCurrencyPadding = 0;

	g_checkoutCurrencySymbol = paf::wstring(L"");
	g_checkoutThousandSeparator = paf::wstring(L"");
	g_checkoutDecimalLetter = paf::wstring(L"");
	g_checkoutFundAmounts.clear();
	g_checkoutCurrencyCode.clear();
}

int CheckoutGetLanguageIndex()
{
	int langIdx = 1;
	for (uint32_t i = 0; i < 20; ++i) {
		if (sce_paf_strcmp(g_checkoutSessionLanguage, s_checkoutLanguageTable[i]) == 0) {
			langIdx = static_cast<int>(i);
			break;
		}
	}

	if (langIdx == 1 && g_checkoutSessionRegionFlag != 1)
		return 18;

	if (langIdx == 7 && sce_paf_strcmp(g_checkoutSessionCountry, "br") == 0)
		return 17;

	return langIdx;
}

void CheckoutGetCurrentDateTime(SceDateTime *outTime)
{
	SceRtcTick tick;
	SceRtcTick localTick;
	SceDateTime dt;

	sce_paf_memset(&dt, 0, sizeof(dt));
	int ret = sceRtcGetCurrentNetworkTick(&tick);
	if (ret < 0)
		ret = sceRtcGetCurrentTick(&tick);
	if (ret >= 0 && sceRtcTickAddMinutes(&localTick, &tick, g_checkoutTimeZoneOffsetMinutes) >= 0)
		sceRtcSetTick(&dt, &localTick);

	*outTime = dt;
}

paf::string CheckoutWstringToUtf8(const paf::wstring &wstr)
{
	uint32_t enc[3];
	ScePafMisc_7709D1B2(enc, &wstr, 2);
	paf::string out(ScePafMisc_A7C6AF5C(enc));
	ScePafMisc_B45A7521(enc);
	return out;
}

paf::wstring CheckoutFormatPrice(int32_t price)
{
	bool isNeg = false;
	if (price < 0) {
		isNeg = true;
		price = -price;
	}

	wchar_t buf[512];
	buf[511] = L'\0';
	int pos = 511;

	if (isNeg) {
		buf[510] = L')';
		pos = 510;
	}

	if (g_checkoutCurrencySymbolPos == 1) {
		pos -= static_cast<int>(g_checkoutCurrencySymbol.length());
		if (pos < 0)
			return paf::wstring(L"");
		sce_paf_memcpy(&buf[pos], g_checkoutCurrencySymbol.c_str(),
			       g_checkoutCurrencySymbol.length() * sizeof(wchar_t));
		if (g_checkoutCurrencySpace) {
			if (--pos < 0)
				return paf::wstring(L"");
			buf[pos] = L' ';
		}
	}

	if (g_checkoutCurrencyDecimals != 0) {
		size_t decLen = g_checkoutDecimalLetter.length();
		for (uint32_t i = 0; i < g_checkoutCurrencyDecimals; ++i) {
			if (decLen != 0) {
				if (--pos < 0)
					return paf::wstring(L"");
				buf[pos] = static_cast<wchar_t>((price % 10) + L'0');
			}
			price /= 10;
		}
		pos -= static_cast<int>(decLen);
		if (pos < 0)
			return paf::wstring(L"");
		sce_paf_memcpy(&buf[pos], g_checkoutDecimalLetter.c_str(), decLen * sizeof(wchar_t));
	}

	if (price > 0) {
		int digits = 0;
		while (price > 0) {
			if (digits == 3) {
				pos -= static_cast<int>(g_checkoutThousandSeparator.length());
				if (pos < 0)
					return paf::wstring(L"");
				sce_paf_memcpy(&buf[pos], g_checkoutThousandSeparator.c_str(),
					       g_checkoutThousandSeparator.length() * sizeof(wchar_t));
				digits = 0;
			}
			if (--pos < 0)
				return paf::wstring(L"");
			++digits;
			buf[pos] = static_cast<wchar_t>((price % 10) + L'0');
			price /= 10;
		}
	} else {
		if (--pos < 0)
			return paf::wstring(L"");
		buf[pos] = L'0';
	}

	if (g_checkoutCurrencySymbolPos == 0) {
		if (g_checkoutCurrencySpace) {
			if (--pos < 0)
				return paf::wstring(L"");
			buf[pos] = L' ';
		}
		pos -= static_cast<int>(g_checkoutCurrencySymbol.length());
		if (pos < 0)
			return paf::wstring(L"");
		sce_paf_memcpy(&buf[pos], g_checkoutCurrencySymbol.c_str(),
			       g_checkoutCurrencySymbol.length() * sizeof(wchar_t));
	}

	if (isNeg) {
		if (--pos < 0)
			return paf::wstring(L"");
		buf[pos] = L'(';
	}

	return paf::wstring(&buf[pos]);
}

paf::wstring CheckoutFormatSize(uint64_t sizeBytes)
{
	paf::wstring out;
	shellSizeText(&out, sizeBytes);
	return out;
}

paf::wstring CheckoutFormatDate(int year, int month, int day)
{
	wchar_t buf[512];
	switch (g_checkoutDateFormat) {
	case 1:
		sce_paf_swprintf(buf, 512, L"%02d/%02d/%d", month, day, year);
		break;
	case 2:
		sce_paf_swprintf(buf, 512, L"%02d/%02d/%d", day, month, year);
		break;
	case 3:
		sce_paf_swprintf(buf, 512, L"%d/%02d/%02d", year, month, day);
		break;
	default:
		break;
	}
	return paf::wstring(buf);
}

paf::wstring CheckoutFormatTickDate(const SceRtcTick *tick)
{
	if (tick->tick == 0)
		return paf::wstring(L"");

	SceRtcTick localTick;
	if (sceRtcTickAddMinutes(&localTick, tick, g_checkoutTimeZoneOffsetMinutes) < 0)
		return paf::wstring(L"");

	SceDateTime dt;
	if (sceRtcSetTick(&dt, &localTick) < 0)
		return paf::wstring(L"");

	return CheckoutFormatDate(dt.year, dt.month, dt.day);
}

void CheckoutFormatDateRange(const SceRtcTick *startTick, const SceRtcTick *endTick,
			     paf::wstring *outStart, paf::wstring *outEnd)
{
	SceRtcTick nowTick;
	SceRtcTick nextDayTick;
	sceRtcGetCurrentTick(&nowTick);
	sceRtcTickAddDays(&nextDayTick, endTick, 1);

	const SceRtcTick *effectiveStart = (nowTick.tick > startTick->tick) ? &nowTick : startTick;
	*outStart = CheckoutFormatTickDate(effectiveStart);
	*outEnd = CheckoutFormatTickDate(&nextDayTick);
}

paf::wstring CheckoutFormatBidiDate(const paf::wstring &dateStr)
{
	size_t len = dateStr.size();
	paf::wstring out;
	out.append(len * 2, L'\0');

	int slashCount = 0;
	bool prevWasSlash = false;
	size_t dstIdx = 0;
	for (size_t i = 0; i < len; ++i) {
		wchar_t ch = dateStr.c_str()[i];
		const_cast<wchar_t *>(out.c_str())[dstIdx++] = ch;
		if (!prevWasSlash || slashCount != 2)
			const_cast<wchar_t *>(out.c_str())[dstIdx++] = static_cast<wchar_t>(0x83);
		prevWasSlash = false;
		if (ch == L'/') {
			prevWasSlash = true;
			++slashCount;
		}
	}
	return out;
}

paf::string CheckoutEscapeUrlWrapper(const paf::string &url)
{
	return CheckoutEscapeUrl(url);
}

paf::string CheckoutIntToString(int value)
{
	char buf[512];
	sce_paf_snprintf(buf, sizeof(buf), "%d", value);
	return paf::string(buf);
}

paf::wstring CheckoutIntToWstring(int value)
{
	wchar_t buf[512];
	sce_paf_swprintf(buf, 512, L"%d", value);
	return paf::wstring(buf);
}

void CheckoutReportTelemetry()
{
	if (g_checkoutTitleId == NULL)
		return;

	char label[64];
	if (g_checkoutDialogType == 1)
		sce_paf_strlcpy(label, "StoreCheckoutDialog Checkout", sizeof(label));
	else if (g_checkoutDialogType == 5)
		sce_paf_strlcpy(label, "StoreCheckoutDialog DownloadList", sizeof(label));
	else
		sce_paf_strlcpy(label, "StoreCheckoutDialog", sizeof(label));

	SceNpCommerce2_FF13E2C3(label, &g_checkoutTitleId, 1);
}

int CheckoutGetNpEnv()
{
	return sceNpCommonGetNpEnviroment(g_checkoutNpEnv);
}

bool CheckoutIsBrazil()
{
	return s_countryCodeBrazil == paf::string(g_checkoutSessionCountry);
}

const char *CheckoutFindProductBySku(const char *skuId)
{
	if (g_checkoutSkuIdCount == 0 || g_checkoutSkuIdList == NULL || g_checkoutSkuIdList[0] == NULL)
		return NULL;

	for (uint32_t i = 0; i < g_checkoutSkuIdCount; ++i) {
		if (sce_paf_strcmp(g_checkoutSkuIdList[i], skuId) == 0) {
			if (i >= g_checkoutProductIdCount || g_checkoutProductIdList == NULL)
				return NULL;
			return g_checkoutProductIdList[i];
		}
	}
	return NULL;
}

int CheckoutWaitNetCtlInfo(uint32_t *outInfo)
{
	int elapsed = 0;
	int state = 0;
	uint32_t info[64];
	sce_paf_memset(info, 0, sizeof(info));

	for (;;) {
		int ret = SceNetCtl_E8E8DF18(&state);
		if (ret < 0)
			return ret;
		if (state == 4) {
			ret = SceNetCtl_C33D7374(2, info);
			if (ret >= 0)
				*outInfo = info[0];
			return ret;
		}
		paf::thread::Sleep(17);
		elapsed += 60;
		if (elapsed > 3000)
			return static_cast<int>(0x80102287U);
	}
}

bool CheckoutCanChat()
{
	if (!g_checkoutIsSubAccount)
		return true;

	int restricted = 1;
	if (sceNpManagerGetChatRestrictionFlag(&restricted) < 0 || restricted != 0)
		return false;

	return true;
}

bool CheckoutAreAllPsmContent()
{
	if (g_checkoutSkuIdCount != 0 && g_checkoutSkuIdList != NULL && g_checkoutSkuIdList[0] != NULL) {
		for (uint32_t i = 0; i < g_checkoutSkuIdCount; ++i) {
			if (!CheckoutPsmIsInTitleList(g_checkoutSkuIdList[i], g_checkoutPsmTitleId.c_str()) ||
			    CheckoutPsmIsNonBaseContent(g_checkoutSkuIdList[i]))
				return false;
		}
		return true;
	}

	return g_checkoutTitleId != NULL &&
	       CheckoutPsmIsInTitleList(g_checkoutTitleId, g_checkoutPsmTitleId.c_str()) &&
	       !CheckoutPsmIsNonBaseContent(g_checkoutTitleId);
}

paf::string CheckoutBuildPsmPkgUrl(const char *contentId, const char *pkgName)
{
	char fmt[60] = "http://psm-pkg.%s.dl.playstation.net/psm/%s/%s/%s/%s/%s.pkg";

	paf::string titleId = CheckoutPsmExtractTitleId(contentId);
	paf::string prefix = CheckoutPsmGetTitlePrefix(titleId.c_str());
	paf::string hashed = CheckoutPsmHashTitleId(titleId.c_str());

	char url[512];
	sce_paf_snprintf(url, sizeof(url), fmt, g_checkoutNpEnv, g_checkoutNpEnv,
			 prefix.c_str(), hashed.c_str(), pkgName, titleId.c_str());
	return paf::string(url);
}

int CheckoutHasSubscriptionSku()
{
	if (g_checkoutSkuIdCount == 0 || g_checkoutSkuIdList == NULL || g_checkoutSkuIdList[0] == NULL)
		return 0;

	for (uint32_t i = 0; i < g_checkoutSkuIdCount; ++i) {
		int isSub = 0;
		if (SceNpCommerce2_BC44F7F9(g_checkoutSkuIdList[i], &isSub) == 0 && isSub == 1)
			return 1;
	}
	return 0;
}

bool CheckoutIsAccountSuspended()
{
	int flag;
	if (SceNpManager_BF8921C8(&flag) == 0)
		return flag != 0;
	return false;
}
