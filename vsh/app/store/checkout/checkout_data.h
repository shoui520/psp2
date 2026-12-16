/*
 * SceStoreCheckoutPlugin: checkout data model singletons and Commerce2 loaders
 * (0x8100096C..0x81005317).
 */
#ifndef STORE_CHECKOUT_DATA_H
#define STORE_CHECKOUT_DATA_H

#include <stddef.h>
#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <std/string.h>
#include "checkout_string.h"

struct CheckoutCartItem {
	CheckoutCartItem()
		: skuId(paf::string("")),
		  itemFlags(0),
		  productName(paf::wstring(L"")),
		  skuName(paf::wstring(L"")),
		  skuPrice(0),
		  priceText(paf::string("")),
		  skuType(0),
		  ratingSystem(5),
		  contentId(paf::string("")),
		  entitlementIds(),
		  description(paf::wstring(L"")),
		  isDownloadable(false),
		  isPreorder(false),
		  isTaxIncluded(false),
		  periodUnit(0),
		  periodValue(0),
		  spName(paf::string("")),
		  categoryId(paf::string("")),
		  quantity(0),
		  productNameRaw(paf::string(""))
	{
	}

	CheckoutSecureString skuId;
	uint32_t itemFlags;
	CheckoutSecureWString productName;
	CheckoutSecureWString skuName;
	uint32_t skuPrice;
	CheckoutSecureString priceText;
	uint32_t skuType;
	uint32_t ratingSystem;
	CheckoutSecureString contentId;
	paf::vector<CheckoutSecureString> entitlementIds;
	CheckoutSecureWString description;
	bool isDownloadable;
	bool isPreorder;
	uint64_t releaseDate;
	uint64_t expiryDate;
	bool isTaxIncluded;
	uint32_t periodUnit;
	uint32_t periodValue;
	CheckoutSecureString spName;
	CheckoutSecureString categoryId;
	uint32_t quantity;
	CheckoutSecureString productNameRaw;
};

typedef char CheckoutCartItemSizeCheck[sizeof(CheckoutCartItem) == 0xB8 ? 1 : -1];

class CheckoutCartData {
public:
	CheckoutCartData()
		: m_items(), m_totalPrice(0), m_taxAmount(0),
		  m_walletBalance(0), m_requiredFunds(0), m_subtotal(0), m_itemCount(0),
		  m_hasTax(false), m_hasDiscount(false), m_isPreorder(false), m_isSubscription(false),
		  m_freeSpaceLimit(0x1400000ULL), m_reservedFlag(0), m_requiredSpace(0)
	{
	}

	virtual ~CheckoutCartData()
	{
		for (paf::vector<CheckoutCartItem *>::iterator it = m_items.begin(); it != m_items.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
		m_items.clear();
		m_reservedFlag = 0;
		m_requiredSpace = 0;
	}

	paf::vector<CheckoutCartItem *> m_items;
	uint32_t m_totalPrice;
	uint32_t m_taxAmount;
	uint32_t m_walletBalance;
	uint32_t m_requiredFunds;
	uint32_t m_subtotal;
	uint32_t m_itemCount;
	bool m_hasTax;
	bool m_hasDiscount;
	bool m_isPreorder;
	bool m_isSubscription;
	uint64_t m_freeSpaceLimit;
	uint32_t m_reservedFlag;
	uint64_t m_requiredSpace;
};

typedef char CheckoutCartDataSizeCheck[sizeof(CheckoutCartData) == 0x48 ? 1 : -1];

struct CheckoutDownloadItem {
	CheckoutDownloadItem()
		: titleName(paf::wstring(L"")),
		  contentName(paf::wstring(L"")),
		  platformName(paf::wstring(L"")),
		  contentId(paf::string("")),
		  entitlementId(paf::string("")),
		  skuId(paf::string("")),
		  contentType(0),
		  platformType(0),
		  contentFlags(0),
		  downloadFlags(0),
		  contentSize(0),
		  isAvailable(false),
		  isDownloadable(false),
		  remainingCount(0),
		  totalCount(0),
		  url(paf::string("")),
		  iconUrl(paf::string("")),
		  drmExpiry(0),
		  drmType(paf::string("")),
		  packageType(paf::string("")),
		  serviceId(paf::string("")),
		  extraInfo(paf::string("")),
		  isSelected(false)
	{
		sce_paf_memset(&startDate, 0, sizeof(startDate));
		sce_paf_memset(&endDate, 0, sizeof(endDate));
	}

	CheckoutSecureWString titleName;
	CheckoutSecureWString contentName;
	CheckoutSecureWString platformName;
	uint64_t purchaseDate;
	uint64_t currentDate;
	CheckoutSecureString contentId;
	CheckoutSecureString entitlementId;
	CheckoutSecureString skuId;
	uint32_t contentType;
	uint32_t platformType;
	uint32_t contentFlags;
	uint32_t downloadFlags;
	uint64_t contentSize;
	bool isAvailable;
	bool isDownloadable;
	uint64_t startDate;
	uint64_t endDate;
	uint32_t remainingCount;
	uint32_t totalCount;
	CheckoutSecureString url;
	CheckoutSecureString iconUrl;
	uint64_t drmExpiry;
	CheckoutSecureString drmType;
	CheckoutSecureString packageType;
	CheckoutSecureString serviceId;
	CheckoutSecureString extraInfo;
	bool isSelected;
};

typedef char CheckoutDownloadItemSizeCheck[sizeof(CheckoutDownloadItem) == 0xF0 ? 1 : -1];

class CheckoutDownloadData {
public:
	CheckoutDownloadData()
		: m_flagA(false), m_flagB(false), m_flagC(false),
		  m_freeSpaceLimit(0x1400000ULL), m_totalCount(0), m_currentIndex(0),
		  m_selectedCount(0), m_maxItems(32), m_errorCode(-1),
		  m_state(0), m_mode(2),
		  m_serviceId(paf::string("")),
		  m_entitlementId(paf::string("")),
		  m_contentId(paf::string("")),
		  m_items()
	{
	}

	virtual ~CheckoutDownloadData()
	{
		for (paf::vector<CheckoutDownloadItem *>::iterator it = m_items.begin(); it != m_items.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
	}

	bool m_flagA;
	bool m_flagB;
	bool m_flagC;
	uint64_t m_freeSpaceLimit;
	uint32_t m_totalCount;
	uint32_t m_currentIndex;
	uint32_t m_selectedCount;
	uint32_t m_maxItems;
	int32_t m_errorCode;
	uint32_t m_state;
	uint32_t m_mode;
	CheckoutSecureString m_serviceId;
	CheckoutSecureString m_entitlementId;
	CheckoutSecureString m_contentId;
	paf::vector<CheckoutDownloadItem *> m_items;
};

typedef char CheckoutDownloadDataSizeCheck[sizeof(CheckoutDownloadData) == 0x60 ? 1 : -1];

struct CheckoutBillingData {
	CheckoutBillingData()
		: state(0),
		  fieldA(paf::string("")),
		  fieldB(paf::string("")),
		  fieldC(paf::string("")),
		  fieldD(paf::string("")),
		  fieldE(paf::string("")),
		  amount(0),
		  resultCode(-1),
		  flags(0)
	{
	}

	uint32_t state;
	CheckoutSecureString fieldA;
	CheckoutSecureString fieldB;
	CheckoutSecureString fieldC;
	CheckoutSecureString fieldD;
	CheckoutSecureString fieldE;
	uint32_t amount;
	int32_t resultCode;
	uint32_t flags;
};

typedef char CheckoutBillingDataSizeCheck[sizeof(CheckoutBillingData) == 0x4C ? 1 : -1];

struct CheckoutDetailData {
	CheckoutDetailData()
		: state(0),
		  title(paf::string("")),
		  subtitle(paf::string("")),
		  description(paf::string("")),
		  ready(false),
		  optionMode(0)
	{
	}

	uint32_t state;
	CheckoutSecureString title;
	CheckoutSecureString subtitle;
	CheckoutSecureString description;
	bool ready;
	int32_t optionMode;
};

typedef char CheckoutDetailDataSizeCheck[sizeof(CheckoutDetailData) == 0x30 ? 1 : -1];

struct CheckoutLegalData {
	CheckoutLegalData()
		: state(0),
		  headerText(paf::wstring(L"")),
		  bodyText(paf::wstring(L"")),
		  flags(0),
		  entries()
	{
	}

	uint32_t state;
	CheckoutSecureWString headerText;
	CheckoutSecureWString bodyText;
	uint32_t flags;
	paf::vector<uint32_t> entries;
};

typedef char CheckoutLegalDataSizeCheck[sizeof(CheckoutLegalData) == 0x30 ? 1 : -1];

struct CheckoutPaymentItem {
	CheckoutPaymentItem()
		: id(paf::string("")), label(paf::string("")), value(paf::string(""))
	{
	}

	CheckoutSecureString id;
	CheckoutSecureString label;
	CheckoutSecureString value;
};

typedef char CheckoutPaymentItemSizeCheck[sizeof(CheckoutPaymentItem) == 0x24 ? 1 : -1];

struct CheckoutPaymentSubOption {
	CheckoutPaymentSubOption()
		: name(paf::string("")), code(paf::string(""))
	{
	}

	CheckoutSecureString name;
	CheckoutSecureString code;
};

typedef char CheckoutPaymentSubOptionSizeCheck[sizeof(CheckoutPaymentSubOption) == 0x18 ? 1 : -1];

class CheckoutPaymentSubItem {
public:
	CheckoutPaymentSubItem()
		: m_name(paf::string("")), m_code(paf::string("")), m_options()
	{
	}

	virtual ~CheckoutPaymentSubItem()
	{
		for (paf::vector<CheckoutPaymentSubOption *>::iterator it = m_options.begin();
		     it != m_options.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
	}

	CheckoutSecureString m_name;
	CheckoutSecureString m_code;
	paf::vector<CheckoutPaymentSubOption *> m_options;
};

typedef char CheckoutPaymentSubItemSizeCheck[sizeof(CheckoutPaymentSubItem) == 0x2C ? 1 : -1];

class CheckoutPaymentData {
public:
	CheckoutPaymentData()
		: m_isSavedCard(false),
		  m_cardNumber(paf::string("")),
		  m_cardHolder(paf::string("")),
		  m_securityCode(paf::string("")),
		  m_cardType(0), m_expMonth(0), m_expYear(0), m_billingFlags(0),
		  m_extraA(paf::string("")),
		  m_extraB(paf::string("")),
		  m_phone(paf::string("")),
		  m_country(paf::string("")),
		  m_address1(paf::string("")),
		  m_address2(paf::string("")),
		  m_address3(paf::string("")),
		  m_city(paf::string("")),
		  m_province(paf::string("")),
		  m_postalCode(paf::string("")),
		  m_items(),
		  m_subItems()
	{
	}

	virtual ~CheckoutPaymentData()
	{
		for (paf::vector<CheckoutPaymentItem *>::iterator it = m_items.begin(); it != m_items.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
		m_items.clear();
		for (paf::vector<CheckoutPaymentSubItem *>::iterator it = m_subItems.begin(); it != m_subItems.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
	}

	bool m_isSavedCard;
	CheckoutSecureString m_cardNumber;
	CheckoutSecureString m_cardHolder;
	CheckoutSecureString m_securityCode;
	uint32_t m_cardType;
	uint32_t m_expMonth;
	uint32_t m_expYear;
	uint32_t m_billingFlags;
	CheckoutSecureString m_extraA;
	CheckoutSecureString m_extraB;
	CheckoutSecureString m_phone;
	CheckoutSecureString m_country;
	CheckoutSecureString m_address1;
	CheckoutSecureString m_address2;
	CheckoutSecureString m_address3;
	CheckoutSecureString m_city;
	CheckoutSecureString m_province;
	CheckoutSecureString m_postalCode;
	paf::vector<CheckoutPaymentItem *> m_items;
	paf::vector<CheckoutPaymentSubItem *> m_subItems;
};

typedef char CheckoutPaymentDataSizeCheck[sizeof(CheckoutPaymentData) == 0xD4 ? 1 : -1];

struct CheckoutVoucherData {
	CheckoutVoucherData()
		: code(paf::string("")), isRedeemed(false), isValid(false)
	{
	}

	CheckoutSecureString code;
	bool isRedeemed;
	bool isValid;
};

typedef char CheckoutVoucherDataSizeCheck[sizeof(CheckoutVoucherData) == 0x10 ? 1 : -1];

struct CheckoutSessionData {
	CheckoutSessionData()
		: state(0),
		  errorCode(-1),
		  isOnline(false),
		  ctxId(0),
		  sessionId(0),
		  hasTicket(false),
		  walletLimit(0),
		  currencyDecimals(0),
		  serverTime(0),
		  skuList()
	{
	}

	uint32_t state;
	int32_t errorCode;
	bool isOnline;
	uint32_t ctxId;
	uint32_t sessionId;
	bool hasTicket;
	uint32_t walletLimit;
	uint32_t currencyDecimals;
	uint64_t serverTime;
	paf::vector<CheckoutSecureWString> skuList;
};

typedef char CheckoutSessionDataSizeCheck[sizeof(CheckoutSessionData) == 0x38 ? 1 : -1];

CheckoutCartData *CheckoutGetCartData();
CheckoutDownloadData *CheckoutGetDownloadData();
CheckoutBillingData *CheckoutGetBillingData();
CheckoutDetailData *CheckoutGetDetailData();
CheckoutLegalData *CheckoutGetLegalData();
CheckoutPaymentData *CheckoutGetPaymentData();
CheckoutVoucherData *CheckoutGetVoucherData();
CheckoutSessionData *CheckoutGetSessionData();

void CheckoutDestroyCartData();
void CheckoutDestroyBillingData();
void CheckoutDestroyDetailData();
void CheckoutDestroyLegalData();
void CheckoutDestroyPaymentData();
void CheckoutDestroyVoucherData();
void CheckoutDestroySkuNameList();
void CheckoutDestroyProductNameList();
int CheckoutDestroyAllData();

paf::wstring CheckoutFormatNameWithSuffix(const char *name, const char *suffix);
paf::wstring CheckoutFormatSubscriptionName(const char *name, const void *subInfo);
int CheckoutLoadCartData(const void *cartInfo, const void *walletInfo, uint32_t subtotal, uint32_t requiredFunds);
int CheckoutLoadCartFromCheckoutResult(const void *checkoutResult);
int CheckoutLoadCartFromProductResult(const void *productResult);
int CheckoutLoadPsmDownloadData(const void *productListResult,
				paf::map<paf::string, uint64_t> *purchaseDates,
				const paf::vector<paf::string> *productIds);
int CheckoutLoadDownloadData(const void *entitlementListResult);
int CheckoutLoadVoucherItems(const void *voucherResult);
int CheckoutLoadVoucherInfo(const void *voucherInfoResult);
int CheckoutLoadVoucherRedeemInfo(const void *voucherRedeemResult);
int CheckoutLoadBillingFromResult(const void *billingResult);
int CheckoutLoadDetailFromVoucherResult(const void *voucherResult);
int CheckoutLoadLegalInfo(const void *legalResult);
int CheckoutLoadFundAmounts(const void *walletResult);
int CheckoutLoadPaymentInfo(const void *paymentResult);
int CheckoutLoadBillingAddressShort(const void *addressResult);
int CheckoutLoadBillingAddressFull(const void *addressResult);
int CheckoutLoadSessionIds(const void *sessionResult);
int CheckoutLoadTransactionId(const void *checkoutResult);

#endif
