/*
 * SceStoreCheckoutPlugin: checkout data model singletons and Commerce2 loaders
 * (0x8100096C..0x81005317).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include <std/stdlib.h>
#include <rtc.h>
#include "checkout_data.h"
#include "checkout_util.h"
#include "checkout_psm.h"
#include "checkout_psm_xml.h"
#include "checkout_telephony.h"
#include "msg_dialog_util.h"

#include "checkout_page_base.h"

PAF_VECTOR_INLINE_DTOR(SceUInt32)

extern "C" {
uint64_t sce_paf_strtoull(const char *str, char **endptr, int base);
int SceNpCommerce2_FFED270E(const void *cartInfo, uint32_t index, void *outItem);
int SceNpCommerce2_54BCEFA6(const void *cartItem, void *outRatingInfo);
int SceNpCommerce2_C4CC8E22(const void *ratingInfo, uint32_t index, void *outDesc);
int SceNpCommerce2_8672B0EB(const void *cartItem, void *outSkuInfo);
int SceNpCommerce2_98E244BA(const void *skuInfo, void *outGameSku);
int SceNpCommerce2_57C93D02(const void *gameSku, uint32_t index, void *outContent);
int SceNpCommerce2_093460F3(const void *skuInfo, void *outSubSku);
int SceNpCommerce2_5EA4E81E(const void *subSku, void *outSubDetail);
int SceNpCommerce2_D42FB74B(const void *subSku, uint32_t index, void *outContent);
int SceNpCommerce2_DBC8B377(const void *checkoutResult, void *outCartInfo);
int SceNpCommerce2_7377AEC9(const void *checkoutResult, void *outWalletInfo);
int SceNpCommerce2_A1E8C739(const void *productResult, void *outCartInfo);
int SceNpCommerce2_C995829A(const void *productResult, void *outWalletInfo);
int sceNpCommerce2GetGameProductInfoFromGetProductInfoListResult(const void *result, uint32_t index, void *outProduct);
int SceNpCommerce2_D5E21C19(const void *entitlementListResult, uint32_t index, void *outEntitlement);
int SceNpCommerce2_1E26E2D1(const void *entitlementInfo, void *outSubDetail);
int SceNpCommerce2_29154ADF(const void *entitlementInfo, uint32_t index, void *outDrmDetail);
int SceNpCommerce2_95C0850D(const void *voucherResult, uint32_t index, void *outVoucherItem);
int SceNpCommerce2_17690AAD(const void *voucherItem, uint32_t index, void *outVoucherDetail);
int SceNpCommerce2_6C65E2E2(const void *voucherInfoResult, void *outBillingInfo);
int SceNpCommerce2_4D3698A1(const void *voucherInfoResult, void *outVoucherResult);
int SceNpCommerce2_0666D252(const void *voucherRedeemResult, void *outVoucherResult);
int SceNpCommerce2_2463E793(const void *voucherResult, void *outDetailInfo);
int SceNpCommerce2_AEB340A6(const void *result, void *outInfo);
int SceNpCommerce2_2A9DB98C(const void *walletResult, void *outWalletInfo);
int SceNpCommerce2_17DF6D62(const void *paymentResult, uint32_t index, void *outSubItem);
int SceNpCommerce2_F682B145(const void *subItem, uint32_t index, void *outSubOption);
int SceNpCommerce2_5E7B03D8(const void *paymentResult, uint32_t index, void *outPaymentItem);
int SceNpCommerce2_307290E8(const void *sessionResult, void *outSessionIds);
}

namespace {

struct CommerceCartInfo {
	CheckoutCommerceCommonData commonData;
	uint32_t totalPrice;
	uint32_t taxAmount;
	uint32_t walletBalance;
	uint32_t itemCount;
};

struct CommerceWalletInfo {
	CheckoutCommerceCommonData commonData;
	uint32_t itemCount;
	uint32_t reserved[2];
};

struct CommerceCheckoutResult {
	CheckoutCommerceCommonData commonData;
	uint32_t subtotal;
	uint32_t requiredFunds;
};

struct CommerceCartItem {
	CheckoutCommerceCommonData commonData;
	uint32_t quantity;
	uint32_t reserved;
	uint32_t skuPrice;
	uint32_t extra[5];
};

struct CommerceRatingInfo {
	CheckoutCommerceCommonData commonData;
	const char *ratingSystemName;
	const char *contentId;
	uint32_t descriptorCount;
	uint32_t extra[8];
};

struct CommerceRatingDesc {
	CheckoutCommerceCommonData commonData;
	uint32_t type;
	const char *iconUrl;
	const char *text;
	uint32_t extra[8];
};

struct CommerceSkuInfo {
	CheckoutCommerceCommonData commonData;
	uint32_t skuType;
};

struct CommerceContentInfo {
	CheckoutCommerceCommonData commonData;
	uint32_t reservedA[3];
	uint32_t contentFlags;
	uint32_t reservedB[3];
	uint64_t contentSize;
};

struct CommerceSubDetail {
	CheckoutCommerceCommonData commonData;
	uint32_t reserved;
	uint32_t duration;
	const char *season;
	const char *skuName;
	const char *title;
	uint32_t extra[4];
};

struct CommerceGameSkuInfo {
	CheckoutCommerceCommonData commonData;
	const char *skuId;
	uint32_t itemFlags;
	uint32_t reservedA[2];
	uint32_t isDownloadable;
	uint32_t reservedB[4];
	uint64_t releaseDate;
	uint64_t expiryDate;
	const char *spName;
	const char *categoryId;
	uint32_t reservedC;
	const char *productName;
	const char *priceText;
	const char *skuName;
	uint32_t reservedD;
	uint32_t flags;
	uint32_t entitlementCount;
	uint32_t extra[3];
};

struct CommerceSubSkuInfo {
	CheckoutCommerceCommonData commonData;
	const char *skuId;
	uint32_t itemFlags;
	uint32_t reservedA[2];
	uint32_t isDownloadable;
	uint32_t reservedB;
	uint32_t periodUnit;
	uint32_t periodValue;
	uint32_t reservedC[13];
	uint64_t releaseDate;
	uint64_t expiryDate;
	const char *spName;
	const char *categoryId;
	uint32_t reservedD[4];
	const char *productName;
	const char *priceText;
	uint32_t reservedE;
	const char *skuName;
	uint32_t reservedF;
	uint32_t entitlementCount;
	uint32_t reservedG[2];
	uint32_t subType;
	uint32_t extra[2];
};

struct CommerceProductListResult {
	CheckoutCommerceCommonData commonData;
	uint32_t productCount;
};

struct CommerceProductInfo {
	CheckoutCommerceCommonData commonData;
	uint32_t reservedA;
	const char *productId;
	uint32_t reservedB[3];
	const char *titleName;
	const char *spData;
	const char *iconUrl;
	const char *contentName;
	uint32_t extra[24];
};

struct CommerceEntitlementListResult {
	CheckoutCommerceCommonData commonData;
	uint32_t totalCount;
	uint32_t count;
	uint32_t startPosition;
};

struct CommerceEntitlementInfo {
	CheckoutCommerceCommonData commonData;
	const char *contentId;
	uint32_t contentType;
	uint32_t platformType;
	uint32_t contentFlags;
	uint32_t reservedA;
	uint64_t contentSize;
	uint64_t startDate;
	uint64_t endDate;
	uint32_t isAvailable;
	uint32_t reservedB;
	uint64_t purchaseDate;
	uint64_t currentDate;
	uint32_t downloadFlags;
	uint32_t isDownloadable;
	uint32_t reservedC;
	const char *platformName;
	const char *contentName;
	const char *titleName;
	const char *skuId;
	const char *entitlementId;
	uint32_t remainingCount;
	uint32_t totalCount;
	uint32_t reservedD[3];
	const char *url;
	const char *iconUrl;
	const char *altTitleName;
	uint32_t subType;
	const char *altContentName;
	const char *drmType;
	uint32_t reservedE;
	uint64_t drmExpiry;
	uint32_t hasDrmDetail;
	uint32_t extra[2];
};

struct CommerceDrmDetail {
	CheckoutCommerceCommonData commonData;
	const char *packageType;
	uint32_t reservedA;
	const char *serviceId;
	uint32_t reservedB[9];
	const char *extraInfo;
	uint32_t extra[2];
};

struct CommerceVoucherResult {
	CheckoutCommerceCommonData commonData;
	uint32_t count;
};

struct CommerceVoucherItem {
	CheckoutCommerceCommonData commonData;
	const char *skuId;
	uint32_t reservedA[2];
	uint32_t itemType;
	uint32_t reservedB;
	const char *fieldA;
	const char *fieldB;
	uint32_t reservedC[6];
	uint32_t hasDetails;
	uint32_t extra[2];
};

struct CommerceVoucherDetail {
	CheckoutCommerceCommonData commonData;
	const char *fieldC;
	uint32_t reservedA;
	const char *fieldD;
	uint32_t reservedB[4];
	const char *fieldE;
	uint32_t amount;
	uint32_t extra[6];
};

struct CommerceVoucherInfoResult {
	CheckoutCommerceCommonData commonData;
	uint32_t type;
};

struct CommerceBillingInfo {
	CheckoutCommerceCommonData commonData;
	uint32_t flags;
	uint32_t state;
};

struct CommerceDetailInfo {
	CheckoutCommerceCommonData commonData;
	uint32_t state;
};

struct CommerceLegalInfo {
	CheckoutCommerceCommonData commonData;
	const char *headerText;
	const char *bodyText;
	uint32_t extra[7];
};

struct CommerceWalletBalanceInfo {
	CheckoutCommerceCommonData commonData;
	uint32_t balance;
	uint32_t extra[2];
};

struct CommercePaymentResult {
	CheckoutCommerceCommonData commonData;
	uint32_t subItemCount;
	uint32_t itemCount;
	const char *address1;
	const char *address2;
	const char *address3;
	const char *city;
	const char *province;
	const char *postalCode;
	uint32_t isSavedCard;
};

struct CommerceSavedCardInfo {
	CheckoutCommerceCommonData commonData;
	const char *securityCode;
	const char *cardTypeCode;
	uint32_t billingFlags;
	uint32_t cardType;
	uint32_t expMonth;
	uint32_t expYear;
	const char *cardHolder;
	const char *country;
	const char *phone;
};

struct CommercePaymentSubItemInfo {
	CheckoutCommerceCommonData commonData;
	const char *code;
	const char *name;
	uint32_t optionCount;
};

struct CommercePaymentSubOptionInfo {
	CheckoutCommerceCommonData commonData;
	const char *code;
	const char *name;
};

struct CommercePaymentItemInfo {
	CheckoutCommerceCommonData commonData;
	const char *id;
	const char *label;
	const char *value;
	uint32_t extra;
};

struct CommerceAddressShortResult {
	CheckoutCommerceCommonData commonData;
	const char *address1;
	const char *city;
	const char *province;
};

struct CommerceAddressFullResult {
	CheckoutCommerceCommonData commonData;
	const char *address1;
	const char *address2;
	const char *address3;
	const char *city;
	const char *province;
	const char *postalCode;
};

struct CommerceSessionIdsInfo {
	CheckoutCommerceCommonData commonData;
	uint32_t ctxId;
	uint32_t sessionId;
};

struct RatingSystemEntry {
	const char *name;
	uint32_t id;
};

static const RatingSystemEntry s_ratingSystemTable[8] = {
	{ "CERO",  0 },
	{ "ESRB",  1 },
	{ "PEGI",  2 },
	{ "EIRIN", 3 },
	{ "MPAA",  3 },
	{ "TV-US", 3 },
	{ "ICAA",  3 },
	{ "IFC",   3 },
};

} // namespace

static CheckoutCartData *s_cartData = NULL;
static CheckoutDownloadData *s_downloadData = NULL;
static CheckoutBillingData *s_billingData = NULL;
static CheckoutDetailData *s_detailData = NULL;
static CheckoutLegalData *s_legalData = NULL;
static CheckoutPaymentData *s_paymentData = NULL;
static CheckoutVoucherData *s_voucherData = NULL;
static CheckoutSessionData *s_sessionData = NULL;

char **g_checkoutSkuNameList = NULL;
char **g_checkoutProductNameList = NULL;
uint32_t g_checkoutSkuNameCount = 0;
uint32_t g_checkoutProductNameCount = 0;
uint64_t g_checkoutTimestamp = 0;

CheckoutCartData *CheckoutGetCartData()
{
	if (s_cartData == NULL)
		s_cartData = new CheckoutCartData();
	return s_cartData;
}

CheckoutDownloadData *CheckoutGetDownloadData()
{
	if (s_downloadData == NULL)
		s_downloadData = new CheckoutDownloadData();
	return s_downloadData;
}

CheckoutBillingData *CheckoutGetBillingData()
{
	if (s_billingData == NULL)
		s_billingData = new CheckoutBillingData();
	return s_billingData;
}

CheckoutDetailData *CheckoutGetDetailData()
{
	if (s_detailData == NULL)
		s_detailData = new CheckoutDetailData();
	return s_detailData;
}

CheckoutLegalData *CheckoutGetLegalData()
{
	if (s_legalData == NULL)
		s_legalData = new CheckoutLegalData();
	return s_legalData;
}

CheckoutPaymentData *CheckoutGetPaymentData()
{
	if (s_paymentData == NULL)
		s_paymentData = new CheckoutPaymentData();
	return s_paymentData;
}

CheckoutVoucherData *CheckoutGetVoucherData()
{
	if (s_voucherData == NULL)
		s_voucherData = new CheckoutVoucherData();
	return s_voucherData;
}

CheckoutSessionData *CheckoutGetSessionData()
{
	if (s_sessionData == NULL)
		s_sessionData = new CheckoutSessionData();
	return s_sessionData;
}

void CheckoutDestroyCartData()
{
	if (s_cartData != NULL) {
		delete s_cartData;
		s_cartData = NULL;
	}
}

void CheckoutDestroyBillingData()
{
	if (s_billingData != NULL) {
		delete s_billingData;
		s_billingData = NULL;
	}
}

void CheckoutDestroyDetailData()
{
	if (s_detailData != NULL) {
		delete s_detailData;
		s_detailData = NULL;
	}
}

void CheckoutDestroyLegalData()
{
	if (s_legalData != NULL) {
		delete s_legalData;
		s_legalData = NULL;
	}
}

void CheckoutDestroyPaymentData()
{
	if (s_paymentData != NULL) {
		delete s_paymentData;
		s_paymentData = NULL;
	}
}

void CheckoutDestroyVoucherData()
{
	if (s_voucherData != NULL) {
		delete s_voucherData;
		s_voucherData = NULL;
	}
}

void CheckoutDestroySkuNameList()
{
	if (g_checkoutSkuNameList != NULL) {
		for (uint32_t i = 0; i < g_checkoutSkuNameCount; ++i)
			delete[] g_checkoutSkuNameList[i];
		delete[] g_checkoutSkuNameList;
		g_checkoutSkuNameList = NULL;
	}
}

void CheckoutDestroyProductNameList()
{
	if (g_checkoutProductNameList != NULL) {
		for (uint32_t i = 0; i < g_checkoutProductNameCount; ++i)
			delete[] g_checkoutProductNameList[i];
		delete[] g_checkoutProductNameList;
		g_checkoutProductNameList = NULL;
	}
}

int CheckoutDestroyAllData()
{
	if (s_cartData != NULL) {
		delete s_cartData;
		s_cartData = NULL;
	}
	if (s_downloadData != NULL) {
		delete s_downloadData;
		s_downloadData = NULL;
	}
	if (s_billingData != NULL) {
		delete s_billingData;
		s_billingData = NULL;
	}
	if (s_detailData != NULL) {
		delete s_detailData;
		s_detailData = NULL;
	}
	if (s_legalData != NULL) {
		delete s_legalData;
		s_legalData = NULL;
	}
	if (s_paymentData != NULL) {
		delete s_paymentData;
		s_paymentData = NULL;
	}
	if (s_voucherData != NULL) {
		delete s_voucherData;
		s_voucherData = NULL;
	}
	if (s_sessionData != NULL) {
		delete s_sessionData;
		s_sessionData = NULL;
	}
	CheckoutDestroySkuNameList();
	CheckoutDestroyProductNameList();
	g_checkoutTimestamp = 0;
	return 0;
}

paf::wstring CheckoutFormatSubscriptionName(const char *name, const void *subInfoPtr)
{
	const CommerceSubDetail *subInfo = (const CommerceSubDetail *)subInfoPtr;
	paf::wstring result(L"");
	result = CheckoutUtf8ToWstring(paf::string(subInfo->title));

	if (g_checkoutSessionRegionFlag == 2) {
		result.append(L" ");
		const wchar_t *fmt = CheckoutPageBase::GetString(0x8800E40BU);
		paf::wstring durationStr = CheckoutIntToWstring((int)subInfo->duration);
		paf::wstring formatted = MsgDialogFormat(
			fmt, durationStr.c_str(), L"", L"", L"", L"", L"", L"", L"", L"", L"", L"");
		result.append(formatted);
		if (name != NULL && *name != '\0') {
			result.append(L" ");
			result.append(CheckoutUtf8ToWstring(paf::string(name)));
		}
	} else {
		if (subInfo->season != NULL && *subInfo->season != '\0') {
			result.append(L": ");
			const wchar_t *seasonFmt = CheckoutPageBase::GetString(0x9C496FAEU);
			paf::wstring seasonStr = CheckoutUtf8ToWstring(paf::string(subInfo->season));
			paf::wstring formattedSeason = MsgDialogFormat(
				seasonFmt, seasonStr.c_str(), L"", L"", L"", L"", L"", L"", L"", L"", L"", L"");
			result.append(formattedSeason);
		}
		result.append(L": ");
		const wchar_t *fmt = CheckoutPageBase::GetString(0x8800E40BU);
		paf::wstring durationStr = CheckoutIntToWstring((int)subInfo->duration);
		paf::wstring formatted = MsgDialogFormat(
			fmt, durationStr.c_str(), L"", L"", L"", L"", L"", L"", L"", L"", L"", L"");
		result.append(formatted);
		if (name != NULL && *name != '\0') {
			result.append(L": ");
			result.append(CheckoutUtf8ToWstring(paf::string(name)));
		}
	}
	return result;
}

paf::wstring CheckoutFormatNameWithSuffix(const char *name, const char *suffix)
{
	paf::wstring result(L"");
	result = CheckoutUtf8ToWstring(paf::string(name));
	if (suffix != NULL && *suffix != '\0') {
		result.append(L" (");
		result.append(CheckoutUtf8ToWstring(paf::string(suffix)));
		result.append(L")");
	}
	return result;
}

int CheckoutLoadCartData(const void *cartInfoPtr, const void *walletInfoPtr, uint32_t subtotal, uint32_t requiredFunds)
{
	const CommerceCartInfo *cartInfo = (const CommerceCartInfo *)cartInfoPtr;
	const CommerceWalletInfo *walletInfo = (const CommerceWalletInfo *)walletInfoPtr;
	CheckoutCartData *cart = CheckoutGetCartData();

	for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
	     it != cart->m_items.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	cart->m_items.clear();
	cart->m_reservedFlag = 0;
	cart->m_requiredSpace = 0;

	CheckoutTelephonyInit();
	cart->m_isSubscription = CheckoutTelephonyIsLimited();
	cart->m_freeSpaceLimit = (uint64_t)CheckoutTelephonyGetDownloadLimit();
	CheckoutTelephonyTerm();

	for (uint32_t i = 0; i < cartInfo->itemCount; ++i) {
		CommerceCartItem cartItem;
		int ret = SceNpCommerce2_FFED270E(cartInfo, i, &cartItem);
		if (ret < 0)
			return ret;

		CheckoutCartItem *item = new CheckoutCartItem();
		if (item == NULL)
			return (int)0x80102281U;

		cart->m_items.push_back(item);
		item->skuPrice = cartItem.skuPrice;
		item->quantity = cartItem.quantity;

		CommerceRatingInfo ratingInfo;
		ret = SceNpCommerce2_54BCEFA6(&cartItem, &ratingInfo);
		if (ret < 0)
			return ret;

		paf::string descText("");
		for (uint32_t j = 0; j < ratingInfo.descriptorCount; ++j) {
			CommerceRatingDesc desc;
			ret = SceNpCommerce2_C4CC8E22(&ratingInfo, j, &desc);
			if (ret < 0)
				return ret;

			if (desc.type == 1) {
				CheckoutSecureString iconStr(paf::string(desc.iconUrl));
				item->entitlementIds.push_back(iconStr);
			} else if (desc.type == 2) {
				if (descText != "")
					descText += "\n";
				descText += desc.text;
			} else {
				return (int)0x801022A3U;
			}
		}

		item->contentId = paf::string(ratingInfo.contentId);
		item->description = CheckoutUtf8ToWstring(descText);

		CommerceSkuInfo skuInfo;
		ret = SceNpCommerce2_8672B0EB(&cartItem, &skuInfo);
		if (ret < 0)
			return ret;

		item->skuType = skuInfo.skuType;
		uint32_t ratingId = 5;
		for (uint32_t r = 0; r < 8; ++r) {
			if (sce_paf_strcmp(ratingInfo.ratingSystemName, s_ratingSystemTable[r].name) == 0) {
				ratingId = s_ratingSystemTable[r].id;
				break;
			}
		}
		if (ratingId == 5) {
			if (descText.c_str() != NULL && *descText.c_str() != '\0')
				ratingId = 1;
			else
				ratingId = 2;
		}
		item->ratingSystem = ratingId;

		if (skuInfo.skuType == 1) {
			CommerceGameSkuInfo gameSku;
			ret = SceNpCommerce2_98E244BA(&skuInfo, &gameSku);
			if (ret < 0)
				return ret;

			item->skuId = paf::string(gameSku.skuId);
			item->itemFlags = gameSku.itemFlags;
			item->productNameRaw = paf::string(gameSku.productName);
			item->productName = CheckoutFormatNameWithSuffix(gameSku.productName, gameSku.spName);
			item->skuName = CheckoutUtf8ToWstring(paf::string(gameSku.skuName));
			item->priceText = paf::string(gameSku.priceText);
			item->spName = paf::string(gameSku.spName);
			item->categoryId = paf::string(gameSku.categoryId);
			item->releaseDate = gameSku.releaseDate;
			item->expiryDate = gameSku.expiryDate;
			item->isTaxIncluded = ((g_checkoutSessionAccountFlags & 0x800000U) != 0);
			item->isPreorder = ((gameSku.flags & 4U) != 0);

			if (gameSku.isDownloadable != 0) {
				int dlCount = 0;
				for (uint32_t k = 0; k < gameSku.entitlementCount; ++k) {
					CommerceContentInfo content;
					ret = SceNpCommerce2_57C93D02(&gameSku, k, &content);
					if (ret < 0)
						return ret;
					if ((content.contentFlags & 0x08000000U) != 0) {
						if (content.contentSize >= cart->m_freeSpaceLimit &&
						    cart->m_freeSpaceLimit != 0x7FFFFFFFFFFFFFFFULL) {
							cart->m_hasDiscount = true;
						}
						cart->m_requiredSpace += content.contentSize;
						cart->m_reservedFlag++;
						dlCount++;
					}
				}
				item->isDownloadable = (dlCount > 0);
			} else {
				if (CheckoutPsmIsInTitleList(gameSku.skuId, g_checkoutPsmTitleId.c_str()) != 0)
					item->isDownloadable = !CheckoutPsmIsNonBaseContent(gameSku.skuId);
			}
		} else if (skuInfo.skuType == 2 &&
			   ((g_checkoutMode & 0x100U) == 0 || g_checkoutMode == 257U)) {
			CommerceSubSkuInfo subSku;
			ret = SceNpCommerce2_093460F3(&skuInfo, &subSku);
			if (ret < 0)
				return ret;

			item->skuId = paf::string(subSku.skuId);
			item->itemFlags = subSku.itemFlags;
			item->productNameRaw = paf::string(subSku.productName);
			item->productName = CheckoutUtf8ToWstring(paf::string(subSku.productName));
			item->skuName = CheckoutUtf8ToWstring(paf::string(subSku.skuName));
			item->priceText = paf::string(subSku.priceText);
			item->periodUnit = subSku.periodUnit;
			item->periodValue = subSku.periodValue;
			item->spName = paf::string(subSku.spName);
			item->categoryId = paf::string(subSku.categoryId);
			item->releaseDate = subSku.releaseDate;
			item->expiryDate = subSku.expiryDate;

			if (subSku.subType == 3) {
				CommerceSubDetail subDetail;
				if (SceNpCommerce2_5EA4E81E(&subSku, &subDetail) >= 0) {
					item->productName = CheckoutFormatSubscriptionName(subSku.productName, &subDetail);
					item->skuName = CheckoutUtf8ToWstring(paf::string(subDetail.skuName));
				}
			}

			if (subSku.isDownloadable != 0) {
				int dlCount = 0;
				for (uint32_t k = 0; k < subSku.entitlementCount; ++k) {
					CommerceContentInfo content;
					ret = SceNpCommerce2_D42FB74B(&subSku, k, &content);
					if (ret < 0)
						return ret;
					if ((content.contentFlags & 0x08000000U) != 0) {
						if (content.contentSize >= cart->m_freeSpaceLimit &&
						    cart->m_freeSpaceLimit != 0x7FFFFFFFFFFFFFFFULL) {
							cart->m_hasDiscount = true;
						}
						cart->m_requiredSpace += content.contentSize;
						cart->m_reservedFlag++;
						dlCount++;
					}
				}
				item->isDownloadable = (dlCount > 0);
			}
		} else {
			return (int)0x801022A0U;
		}
	}

	cart->m_totalPrice = cartInfo->totalPrice;
	cart->m_taxAmount = cartInfo->taxAmount;
	cart->m_walletBalance = cartInfo->walletBalance;
	cart->m_requiredFunds = requiredFunds;
	cart->m_subtotal = subtotal;
	cart->m_itemCount = walletInfo->itemCount;

	uint32_t netInfo = 0;
	int ret = CheckoutWaitNetCtlInfo(&netInfo);
	if (ret >= 0) {
		if (netInfo == 2)
			cart->m_isPreorder = true;
		ret = 0;
	}
	return ret;
}

int CheckoutLoadCartFromCheckoutResult(const void *checkoutResultPtr)
{
	const CommerceCheckoutResult *res = (const CommerceCheckoutResult *)checkoutResultPtr;
	CommerceCartInfo cartInfo;
	CommerceWalletInfo walletInfo;

	int ret = SceNpCommerce2_DBC8B377(res, &cartInfo);
	if (ret < 0)
		return ret;
	ret = SceNpCommerce2_7377AEC9(res, &walletInfo);
	if (ret < 0)
		return ret;
	return CheckoutLoadCartData(&cartInfo, &walletInfo, res->subtotal, res->requiredFunds);
}

int CheckoutLoadCartFromProductResult(const void *productResultPtr)
{
	const CommerceCheckoutResult *res = (const CommerceCheckoutResult *)productResultPtr;
	CommerceCartInfo cartInfo;
	CommerceWalletInfo walletInfo;

	int ret = SceNpCommerce2_A1E8C739(res, &cartInfo);
	if (ret < 0)
		return ret;
	ret = SceNpCommerce2_C995829A(res, &walletInfo);
	if (ret < 0)
		return ret;
	return CheckoutLoadCartData(&cartInfo, &walletInfo, res->subtotal, res->requiredFunds);
}

int CheckoutLoadPsmDownloadData(const void *productListResultPtr,
				paf::map<paf::string, uint64_t> *purchaseDates,
				const paf::vector<paf::string> *productIds)
{
	const CommerceProductListResult *listRes = (const CommerceProductListResult *)productListResultPtr;
	CheckoutDownloadData *dlData = CheckoutGetDownloadData();

	CheckoutTelephonyInit();
	dlData->m_flagC = CheckoutTelephonyIsLimited();
	dlData->m_freeSpaceLimit = (uint64_t)CheckoutTelephonyGetDownloadLimit();
	CheckoutTelephonyTerm();

	for (uint32_t i = 0; i < productIds->size(); ++i) {
		bool found = false;
		for (uint32_t j = 0; j < listRes->productCount; ++j) {
			CommerceProductInfo prod;
			int ret = sceNpCommerce2GetGameProductInfoFromGetProductInfoListResult(listRes, j, &prod);
			if (ret < 0)
				return ret;

			if (sce_paf_strcmp((*productIds)[i].c_str(), prod.productId) == 0) {
				CheckoutDownloadItem *item = new CheckoutDownloadItem();
				if (item == NULL)
					return (int)0x80102281U;

				dlData->m_items.push_back(item);

				CheckoutPsmAppInfoParser appInfo;
				appInfo.Parse(prod.spData);
				CheckoutPsmVersionParser versionInfo;
				paf::string titleId = CheckoutPsmExtractTitleId(prod.productId);
				versionInfo.Fetch(g_checkoutNpEnv, titleId.c_str());

				SceRtcTick tick;
				sceRtcGetCurrentTick(&tick);
				item->purchaseDate = (*purchaseDates)[paf::string(prod.productId)];
				item->currentDate = tick.tick;
				item->contentId = paf::string(versionInfo.m_contentId.c_str());
				item->entitlementId = CheckoutBuildPsmPkgUrl(prod.productId, appInfo.m_appVersion.c_str());
				item->skuId = CheckoutEscapeUrlWrapper(paf::string(prod.iconUrl));
				item->contentType = 2;
				item->platformType = 1;
				item->contentFlags = 0x08000000U;
				item->downloadFlags = 1;
				item->contentSize = sce_paf_strtoull(appInfo.m_packageSize.c_str(), NULL, 10);
				item->isAvailable = true;
				item->isDownloadable = true;
				item->drmType = paf::string(prod.productId);
				item->titleName = CheckoutUtf8ToWstring(paf::string(prod.titleName));
				item->contentName = CheckoutUtf8ToWstring(paf::string(prod.contentName));
				found = true;
				break;
			}
		}

		if (!found) {
			CheckoutDownloadItem *item = new CheckoutDownloadItem();
			if (item == NULL)
				return (int)0x80102281U;

			dlData->m_items.push_back(item);

			SceRtcTick tick;
			sceRtcGetCurrentTick(&tick);
			item->purchaseDate = (*purchaseDates)[(*productIds)[i]];
			item->currentDate = tick.tick;
			item->contentId = paf::string("");
			item->entitlementId = paf::string("");
			item->skuId = paf::string("");
			item->contentFlags = 0;
			item->contentType = 2;
			item->platformType = 1;
			item->downloadFlags = 1;
			item->contentSize = 0;
			item->isAvailable = false;
			item->isDownloadable = false;
			item->drmType = paf::string("");
			item->titleName = paf::wstring(L"");
			item->contentName = paf::wstring(L"");
		}
	}

	uint32_t netInfo = 0;
	int ret = CheckoutWaitNetCtlInfo(&netInfo);
	if (ret >= 0) {
		if (netInfo == 2)
			dlData->m_flagB = true;
		ret = 0;
	}
	return ret;
}

int CheckoutLoadDownloadData(const void *entitlementListResultPtr)
{
	const CommerceEntitlementListResult *listRes =
		(const CommerceEntitlementListResult *)entitlementListResultPtr;
	CheckoutDownloadData *dlData = CheckoutGetDownloadData();

	for (paf::vector<CheckoutDownloadItem *>::iterator it = dlData->m_items.begin();
	     it != dlData->m_items.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	dlData->m_items.clear();

	CheckoutTelephonyInit();
	dlData->m_flagC = CheckoutTelephonyIsLimited();
	dlData->m_freeSpaceLimit = (uint64_t)CheckoutTelephonyGetDownloadLimit();
	CheckoutTelephonyTerm();

	for (uint32_t i = 0; i < listRes->count; ++i) {
		CommerceEntitlementInfo ent;
		int ret = SceNpCommerce2_D5E21C19(listRes, i, &ent);
		if (ret < 0)
			return ret;

		CheckoutDownloadItem *item = new CheckoutDownloadItem();
		if (item == NULL)
			return (int)0x80102281U;

		dlData->m_items.push_back(item);
		item->purchaseDate = ent.purchaseDate;
		item->currentDate = ent.currentDate;
		item->contentId = paf::string(ent.contentId);
		item->entitlementId = CheckoutEscapeUrlWrapper(paf::string(ent.entitlementId));
		item->skuId = CheckoutEscapeUrlWrapper(paf::string(ent.skuId));
		item->contentType = ent.contentType;
		item->platformType = ent.platformType;
		item->contentFlags = ent.contentFlags;
		item->downloadFlags = ent.downloadFlags;
		item->contentSize = ent.contentSize;
		item->isAvailable = (ent.isAvailable != 0);
		item->isDownloadable = (ent.isDownloadable != 0);
		item->drmType = paf::string(ent.drmType);

		if (ent.platformType == 1) {
			item->titleName = CheckoutUtf8ToWstring(paf::string(ent.titleName));
			item->contentName = CheckoutUtf8ToWstring(paf::string(ent.contentName));
			item->platformName = CheckoutUtf8ToWstring(paf::string(ent.platformName));
			if (ent.remainingCount == 1) {
				item->startDate = ent.startDate;
				item->endDate = ent.endDate;
				item->remainingCount = 1;
				item->totalCount = ent.totalCount;
			}
		} else if (ent.platformType == 2 && g_checkoutMode != 256U) {
			item->titleName = CheckoutUtf8ToWstring(paf::string(ent.altTitleName));
			item->contentName = CheckoutUtf8ToWstring(paf::string(ent.altContentName));
			item->startDate = ent.startDate;
			item->endDate = ent.endDate;
			item->remainingCount = ent.remainingCount;
			item->totalCount = ent.totalCount;
			item->url = paf::string(ent.url);
			item->iconUrl = paf::string(ent.iconUrl);
			if (ent.subType == 3) {
				CommerceSubDetail subDetail;
				if (SceNpCommerce2_1E26E2D1(&ent, &subDetail) >= 0) {
					item->titleName = CheckoutFormatSubscriptionName(ent.altTitleName, &subDetail);
					item->contentName = CheckoutUtf8ToWstring(paf::string(subDetail.skuName));
				}
			}
		} else if (ent.platformType == 4 && g_checkoutMode != 256U) {
			item->titleName = CheckoutUtf8ToWstring(paf::string(ent.altTitleName));
			item->contentName = CheckoutUtf8ToWstring(paf::string(ent.altContentName));
			item->startDate = ent.startDate;
			item->endDate = ent.endDate;
			item->remainingCount = ent.remainingCount;
			item->totalCount = ent.totalCount;
			item->url = paf::string(ent.url);
			item->iconUrl = paf::string(ent.iconUrl);
		} else {
			return (int)0x801022A1U;
		}

		if (ent.hasDrmDetail != 0) {
			CommerceDrmDetail drm;
			ret = SceNpCommerce2_29154ADF(&ent, 0, &drm);
			if (ret < 0)
				return ret;
			item->drmExpiry = ent.drmExpiry;
			item->packageType = paf::string(drm.packageType);
			item->serviceId = paf::string(drm.serviceId);
			item->extraInfo = paf::string(drm.extraInfo);
		}
	}

	dlData->m_totalCount = listRes->totalCount;
	dlData->m_currentIndex = listRes->startPosition;
	dlData->m_flagA = true;

	uint32_t netInfo = 0;
	int ret = CheckoutWaitNetCtlInfo(&netInfo);
	if (ret >= 0) {
		if (netInfo == 2)
			dlData->m_flagB = true;
		ret = 0;
	}
	return ret;
}

int CheckoutLoadVoucherItems(const void *voucherResultPtr)
{
	const CommerceVoucherResult *res = (const CommerceVoucherResult *)voucherResultPtr;
	if (res->count == 0)
		return 3;

	CommerceVoucherItem item;
	int ret = SceNpCommerce2_95C0850D(res, 0, &item);
	if (ret < 0)
		return ret;

	if (item.hasDetails != 0) {
		if (g_checkoutMode == 256U)
			return (int)0x801022A2U;

		CommerceVoucherDetail detail;
		ret = SceNpCommerce2_17690AAD(&item, 0, &detail);
		if (ret < 0)
			return ret;

		if (detail.amount != 0) {
			CheckoutBillingData *billing = CheckoutGetBillingData();
			billing->fieldA = paf::string(item.fieldA);
			billing->fieldB = paf::string(item.fieldB);
			billing->fieldC = paf::string(detail.fieldC);
			billing->fieldD = paf::string(detail.fieldD);
			billing->fieldE = paf::string(detail.fieldE);
			billing->amount = detail.amount;
			return 4;
		}

		g_checkoutProductNameList = new char *[1];
		if (g_checkoutProductNameList == NULL)
			return (int)0x80102281U;
		g_checkoutProductIdList = (const char **)g_checkoutProductNameList;

		size_t len = sce_paf_strlen(detail.fieldC) + 1;
		g_checkoutProductNameList[0] = new char[len];
		if (g_checkoutProductNameList[0] == NULL) {
			g_checkoutProductIdCount = 0;
			if (g_checkoutProductNameList != NULL) {
				delete[] g_checkoutProductNameList;
				g_checkoutProductNameList = NULL;
			}
			return (int)0x80102281U;
		}
		sce_paf_memcpy(g_checkoutProductNameList[0], detail.fieldC, len);
		g_checkoutProductIdCount = 1;
		return 3;
	}

	g_checkoutSkuNameList = new char *[res->count];
	if (g_checkoutSkuNameList == NULL)
		return (int)0x80102281U;
	g_checkoutSkuIdList = (const char **)g_checkoutSkuNameList;

	uint32_t i = 0;
	for (; i < res->count; ++i) {
		ret = SceNpCommerce2_95C0850D(res, i, &item);
		if (ret < 0) {
			g_checkoutSkuIdCount = i;
			if (g_checkoutSkuNameList != NULL) {
				for (uint32_t k = 0; k < g_checkoutSkuIdCount; ++k)
					delete[] g_checkoutSkuNameList[k];
				delete[] g_checkoutSkuNameList;
				g_checkoutSkuNameList = NULL;
			}
			return ret;
		}

		if (item.itemType == 0 || item.itemType >= 4) {
			g_checkoutSkuIdCount = i;
			if (g_checkoutSkuNameList != NULL) {
				for (uint32_t k = 0; k < g_checkoutSkuIdCount; ++k)
					delete[] g_checkoutSkuNameList[k];
				delete[] g_checkoutSkuNameList;
				g_checkoutSkuNameList = NULL;
			}
			return (int)0x801022A2U;
		}

		size_t len = sce_paf_strlen(item.skuId) + 1;
		g_checkoutSkuNameList[i] = new char[len];
		if (g_checkoutSkuNameList[i] == NULL) {
			g_checkoutSkuIdCount = i;
			if (g_checkoutSkuNameList != NULL) {
				for (uint32_t k = 0; k < g_checkoutSkuIdCount; ++k)
					delete[] g_checkoutSkuNameList[k];
				delete[] g_checkoutSkuNameList;
				g_checkoutSkuNameList = NULL;
			}
			return (int)0x80102281U;
		}
		sce_paf_memcpy(g_checkoutSkuNameList[i], item.skuId, len);
	}

	g_checkoutSkuIdCount = i;
	return 3;
}

int CheckoutLoadVoucherInfo(const void *voucherInfoResultPtr)
{
	const CommerceVoucherInfoResult *res = (const CommerceVoucherInfoResult *)voucherInfoResultPtr;
	switch (res->type) {
	case 1: {
		CommerceBillingInfo info;
		int ret = SceNpCommerce2_6C65E2E2(res, &info);
		if (ret < 0)
			return ret;
		CheckoutBillingData *billing = CheckoutGetBillingData();
		billing->state = info.state;
		billing->flags = info.flags;
		billing->resultCode = 1;
		return 0;
	}
	case 2:
		if (g_checkoutDialogType == 7U) {
			CommerceVoucherResult voucherRes;
			int ret = SceNpCommerce2_4D3698A1(res, &voucherRes);
			if (ret < 0)
				return ret;
			return CheckoutLoadVoucherItems(&voucherRes);
		}
		return (int)0x801022A4U;
	default:
		return (int)0x801022A4U;
	}
}

int CheckoutLoadVoucherRedeemInfo(const void *voucherRedeemResultPtr)
{
	const CommerceVoucherInfoResult *res = (const CommerceVoucherInfoResult *)voucherRedeemResultPtr;
	switch (res->type) {
	case 1:
		return (int)0x801022A5U;
	case 2:
		if (g_checkoutDialogType == 7U) {
			CommerceVoucherResult voucherRes;
			int ret = SceNpCommerce2_0666D252(res, &voucherRes);
			if (ret < 0)
				return ret;
			return CheckoutLoadVoucherItems(&voucherRes);
		}
		return (int)0x801022A4U;
	default:
		return (int)0x801022A4U;
	}
}

int CheckoutLoadBillingFromResult(const void *billingResultPtr)
{
	const CommerceBillingInfo *info = (const CommerceBillingInfo *)billingResultPtr;
	CheckoutBillingData *billing = CheckoutGetBillingData();
	billing->state = info->state;
	billing->flags = info->flags;
	billing->resultCode = 0;
	return 0;
}

int CheckoutLoadDetailFromVoucherResult(const void *voucherResultPtr)
{
	const CommerceVoucherInfoResult *res = (const CommerceVoucherInfoResult *)voucherResultPtr;
	if (res->type != 1)
		return (int)0x801022A4U;
	if (g_checkoutIsSubAccount)
		return (int)0x80102285U;

	CommerceDetailInfo detail;
	int ret = SceNpCommerce2_2463E793(res, &detail);
	if (ret < 0)
		return ret;
	CheckoutGetDetailData()->state = detail.state;
	return 0;
}

int CheckoutLoadLegalInfo(const void *legalResultPtr)
{
	CommerceLegalInfo info;
	int ret = SceNpCommerce2_AEB340A6(legalResultPtr, &info);
	if (ret < 0)
		return ret;

	CheckoutLegalData *legal = CheckoutGetLegalData();
	legal->headerText = CheckoutUtf8ToWstring(paf::string(info.headerText));
	legal->bodyText = CheckoutUtf8ToWstring(paf::string(info.bodyText));
	return 0;
}

int CheckoutLoadFundAmounts(const void *walletResultPtr)
{
	CommerceWalletBalanceInfo walletInfo;
	int ret = SceNpCommerce2_2A9DB98C(walletResultPtr, &walletInfo);
	if (ret < 0)
		return ret;

	CheckoutLegalData *legal = CheckoutGetLegalData();
	legal->entries.clear();
	legal->state = walletInfo.balance;

	int32_t required = 0;
	if (g_checkoutDialogType == 1U || g_checkoutDialogType == 2U)
		required = (int32_t)CheckoutGetCartData()->m_taxAmount;

	if (g_checkoutFundAmounts.size() != 0) {
		int32_t minNeeded = required - (int32_t)legal->state;
		int32_t maxFund = (int32_t)g_checkoutFundAmounts[g_checkoutFundAmounts.size() - 1];
		int32_t maxAllowed = maxFund - (int32_t)legal->state;
		int32_t minFund = (int32_t)g_checkoutFundAmounts[0];

		if (minNeeded <= maxFund && minFund <= maxAllowed) {
			for (uint32_t i = 0; i < g_checkoutFundAmounts.size(); ++i) {
				int32_t amt = (int32_t)g_checkoutFundAmounts[i];
				if (minNeeded > amt)
					amt = minNeeded;
				if (maxAllowed < amt)
					amt = maxAllowed;
				int32_t prev = 0;
				if (legal->entries.size() != 0)
					prev = (int32_t)legal->entries.back();
				if (prev != amt)
					legal->entries.push_back((uint32_t)amt);
			}
		}
	}

	if (legal->entries.size() == 0)
		return (int)0x80102284U;

	legal->flags = legal->entries[0];
	return 0;
}

int CheckoutLoadPaymentInfo(const void *paymentResultPtr)
{
	const CommercePaymentResult *res = (const CommercePaymentResult *)paymentResultPtr;
	paf::string savedCardTypeCode("");
	CheckoutPaymentData *payment = CheckoutGetPaymentData();

	payment->m_isSavedCard = (res->isSavedCard != 0);
	if (res->isSavedCard != 0) {
		payment->m_address1 = paf::string(res->address1);
		payment->m_address2 = paf::string(res->address2);
		payment->m_address3 = paf::string(res->address3);
		payment->m_city = paf::string(res->city);
		payment->m_province = paf::string(res->province);
		payment->m_postalCode = paf::string(res->postalCode);

		CommerceSavedCardInfo cardInfo;
		int ret = SceNpCommerce2_AEB340A6(res, &cardInfo);
		if (ret < 0)
			return ret;

		payment->m_securityCode = paf::string(cardInfo.securityCode);
		payment->m_billingFlags = cardInfo.cardType;
		payment->m_cardType = cardInfo.expMonth;
		payment->m_expMonth = cardInfo.expYear;
		payment->m_expYear = cardInfo.billingFlags;
		payment->m_cardHolder = paf::string(cardInfo.cardHolder);
		payment->m_phone = paf::string(cardInfo.phone);
		payment->m_country = paf::string(cardInfo.country);
		savedCardTypeCode = cardInfo.cardTypeCode;
	}

	for (paf::vector<CheckoutPaymentSubItem *>::iterator it = payment->m_subItems.begin();
	     it != payment->m_subItems.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	payment->m_subItems.clear();

	for (uint32_t i = 0; i < res->subItemCount; ++i) {
		CommercePaymentSubItemInfo subInfo;
		int ret = SceNpCommerce2_17DF6D62(res, i, &subInfo);
		if (ret < 0)
			return ret;

		CheckoutPaymentSubItem *subItem = new CheckoutPaymentSubItem();
		if (subItem == NULL)
			return (int)0x80102281U;

		payment->m_subItems.push_back(subItem);
		subItem->m_name = paf::string(subInfo.name);
		subItem->m_code = paf::string(subInfo.code);

		for (uint32_t j = 0; j < subInfo.optionCount; ++j) {
			CommercePaymentSubOptionInfo optInfo;
			ret = SceNpCommerce2_F682B145(&subInfo, j, &optInfo);
			if (ret < 0)
				return ret;

			CheckoutPaymentSubOption *opt = new CheckoutPaymentSubOption();
			if (opt == NULL)
				return (int)0x80102281U;

			subItem->m_options.push_back(opt);
			opt->name = paf::string(optInfo.name);
			opt->code = paf::string(optInfo.code);
		}
	}

	for (paf::vector<CheckoutPaymentItem *>::iterator it = payment->m_items.begin();
	     it != payment->m_items.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	payment->m_items.clear();

	for (uint32_t i = 0; i < res->itemCount; ++i) {
		CommercePaymentItemInfo itemInfo;
		int ret = SceNpCommerce2_5E7B03D8(res, i, &itemInfo);
		if (ret < 0)
			return ret;

		CheckoutPaymentItem *item = new CheckoutPaymentItem();
		if (item == NULL)
			return (int)0x80102281U;

		payment->m_items.push_back(item);
		item->id = paf::string(itemInfo.id);
		item->label = paf::string(itemInfo.label);
		item->value = paf::string(itemInfo.value);

		if (savedCardTypeCode == itemInfo.label)
			payment->m_cardNumber = item->id;
	}

	return 0;
}

int CheckoutLoadBillingAddressShort(const void *addressResultPtr)
{
	const CommerceAddressShortResult *res = (const CommerceAddressShortResult *)addressResultPtr;
	CheckoutPaymentData *payment = CheckoutGetPaymentData();
	payment->m_address1 = paf::string(res->address1);
	payment->m_city = paf::string(res->city);
	payment->m_province = paf::string(res->province);
	return 0;
}

int CheckoutLoadBillingAddressFull(const void *addressResultPtr)
{
	const CommerceAddressFullResult *res = (const CommerceAddressFullResult *)addressResultPtr;
	CheckoutPaymentData *payment = CheckoutGetPaymentData();
	payment->m_address1 = paf::string(res->address1);
	payment->m_address2 = paf::string(res->address2);
	payment->m_address3 = paf::string(res->address3);
	payment->m_city = paf::string(res->city);
	payment->m_province = paf::string(res->province);
	payment->m_postalCode = paf::string(res->postalCode);
	return 0;
}

int CheckoutLoadSessionIds(const void *sessionResultPtr)
{
	CommerceSessionIdsInfo info;
	int ret = SceNpCommerce2_307290E8(sessionResultPtr, &info);
	if (ret < 0)
		return ret;

	CheckoutSessionData *session = CheckoutGetSessionData();
	session->ctxId = info.ctxId;
	session->sessionId = info.sessionId;
	return 0;
}

extern uint64_t g_checkoutTransactionId;

struct CommerceTransactionResult {
	uint8_t header[0x60];
	uint64_t transactionId;
};

int CheckoutLoadTransactionId(const void *checkoutResultPtr)
{
	const CommerceTransactionResult *res = (const CommerceTransactionResult *)checkoutResultPtr;
	g_checkoutTransactionId = res->transactionId;
	return 0;
}
