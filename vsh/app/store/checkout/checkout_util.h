/*
 * SceStoreCheckoutPlugin: session, currency, date/price formatting, and NP/NetCtl helpers
 * (0x8100C0BC..0x8100D83B).
 */
#ifndef STORE_CHECKOUT_UTIL_H
#define STORE_CHECKOUT_UTIL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <rtc.h>
#include <std/string>
#include <std/vector>
#include <thread/thread.h>
#include "checkout_string.h"

struct CheckoutCommerceCommonData {
	uint8_t raw[0x5C];
};

struct CheckoutCommerceItem {
	CheckoutCommerceCommonData commonData;
	uint32_t value[2];
};

struct CheckoutCommerceSignInItem {
	CheckoutCommerceCommonData commonData;
	const char *accountId;
	const char *signInId;
};

struct CheckoutCommerceSessionData {
	CheckoutCommerceCommonData commonData;
	const char *currencyCode;
	const char *currencySymbol;
	uint16_t decimals;
	uint32_t minFund;
	uint32_t maxFund;
	uint32_t fundCount;
	uint32_t symbolPosition;
	uint32_t symbolWithSpace;
	uint32_t padding;
	const char *thousandSeparator;
	const char *decimalLetter;
};

struct CheckoutCommerceAccountInfo {
	CheckoutCommerceCommonData commonData;
	uint32_t padding;
	uint64_t valueA;
	const char *onlineId;
	const char *countryCode;
	const char *languageCode;
	uint32_t accountType;
	const char *textD;
	uint32_t flag;
	uint32_t valueC;
	uint64_t valueD;
	uint16_t valueE;
};

struct CheckoutCommerceValueRecord {
	CheckoutCommerceCommonData commonData;
	uint32_t values[16];
};

extern char g_checkoutNpEnv[17];
extern char g_checkoutSessionCountry[3];
extern char g_checkoutSessionSignInId[65];
extern char g_checkoutSessionLanguage[6];
extern bool g_checkoutIsSubAccount;
extern paf::string g_checkoutAccountOnlineId;
extern uint32_t g_checkoutDateFormat;
extern uint32_t g_checkoutTimeFormat;
extern uint32_t g_checkoutPaymentMethodFlags;
extern uint32_t g_checkoutSessionAccountFlags;
extern uint32_t g_checkoutCardTypeFlags;
extern uint32_t g_checkoutAddressFormatFlags;
extern uint32_t g_checkoutSessionRegionFlag;
extern int32_t g_checkoutTimeZoneOffsetMinutes;
extern uint32_t g_checkoutTaxDisplayMode;
extern bool g_checkoutCurrencySpace;
extern uint32_t g_checkoutCurrencyMaxFund;
extern uint32_t g_checkoutCurrencySymbolPos;
extern uint32_t g_checkoutCurrencyDecimals;
extern uint32_t g_checkoutCurrencyPadding;
extern CheckoutSecureWString g_checkoutCurrencySymbol;
extern CheckoutSecureWString g_checkoutThousandSeparator;
extern CheckoutSecureWString g_checkoutDecimalLetter;
extern paf::vector<uint32_t> g_checkoutFundAmounts;
extern paf::thread::Mutex g_checkoutMutex;
extern uint32_t g_checkoutMode;
extern uint32_t g_checkoutDialogType;
extern uint32_t g_checkoutSdkVersion;
extern uint32_t g_checkoutFlags;
extern int32_t g_checkoutApiType;
extern uint32_t g_checkoutDownloadFilter;
extern uint32_t g_checkoutSkuIdCount;
extern uint32_t g_checkoutProductIdCount;
extern const char **g_checkoutSkuIdList;
extern const char **g_checkoutProductIdList;
extern int32_t *g_checkoutEntitlementIds;
extern const char *g_checkoutServiceId;
extern const char *g_checkoutExtraA;
extern const char *g_checkoutExtraB;
extern const char *g_checkoutExtraC;
extern const char *g_checkoutTitleId;
extern paf::string g_checkoutPsmTitleId;
extern paf::string g_checkoutCurrencyCode;

int CheckoutInitCurrency(const CheckoutCommerceSessionData *sessionData);
int CheckoutLoadSessionInfoA(const void *sessionResult);
int CheckoutLoadSessionInfoB(const void *sessionResult);
void CheckoutResetSessionInfo();
int CheckoutGetLanguageIndex();
void CheckoutGetCurrentDateTime(SceDateTime *outTime);
paf::string CheckoutWstringToUtf8(const paf::wstring &wstr);
paf::wstring CheckoutFormatPrice(int32_t price);
paf::wstring CheckoutFormatSize(uint64_t sizeBytes);
paf::wstring CheckoutFormatDate(int year, int month, int day);
paf::wstring CheckoutFormatTickDate(const SceRtcTick *tick);
void CheckoutFormatDateRange(const SceRtcTick *startTick, const SceRtcTick *endTick,
			     paf::wstring *outStart, paf::wstring *outEnd);
paf::wstring CheckoutFormatBidiDate(const paf::wstring &dateStr);
paf::string CheckoutEscapeUrlWrapper(const paf::string &url);
paf::string CheckoutIntToString(int value);
paf::wstring CheckoutIntToWstring(int value);
void CheckoutReportTelemetry();
int CheckoutGetNpEnv();
bool CheckoutIsBrazil();
const char *CheckoutFindProductBySku(const char *skuId);
int CheckoutWaitNetCtlInfo(uint32_t *outInfo);
bool CheckoutCanChat();
bool CheckoutAreAllPsmContent();
paf::string CheckoutBuildPsmPkgUrl(const char *contentId, const char *pkgName);
int CheckoutHasSubscriptionSku();
bool CheckoutIsAccountSuspended();

#endif
