/*
 * SceStoreCheckoutPlugin: SceNpCommerce2 client wrapper
 * (0x8100D83C..0x8100E62B, vtable 0x810A7C24).
 */
#ifndef STORE_CHECKOUT_COMMERCE_H
#define STORE_CHECKOUT_COMMERCE_H

#include <stddef.h>
#include <stdint.h>

namespace paf {
class Module;
}

class CheckoutCommerceClient {
public:
	CheckoutCommerceClient(void *sessionInfo, const char *psidHex);
	virtual ~CheckoutCommerceClient();

	int SetVersion(int32_t version);
	int CreateSession(void *outResult);
	int GetSessionInfo(void *outResult);
	int TerminateSession();
	int GetCategoryContents(const char *categoryId, uint32_t startPos,
		uint32_t maxCount, uint32_t flags, void *outResult);
	int ClearCart();
	int GetCart(void *cartParam, uint8_t flagA, uint8_t flagB, void *outResult);
	int GetProductInfo(const char *categoryId, const char *productId,
		uint32_t flags, uint32_t opt, void *outResult);
	int GetWalletInfo(void *outResult);
	int CheckoutCart(void *checkoutParam, uint8_t flagA, uint8_t flagB, void *outResult);
	int GetDownloadList(const void *paramA, uint32_t paramB, uint32_t paramC, void *outResult);
	int GetSubscriptionInfo(const void *paramA, uint32_t paramB, void *outResult);
	int GetProductInfoList(const void *productIds, uint32_t count, void *outResult);
	int GetDrmContentInfo(const void *contentId, const void *drmType, const void *licenseType,
		const void *entitlementId, const void *regionCode, const void *platformId,
		const void *serviceId, const void *optionFlags, void *outResult);
	int GetBillingInfo(void *outResult);
	int GetEntitlementInfo(const void *entitlementId, uint32_t startPos, uint32_t maxCount, void *outResult);
	int AddToCart(const void *skuIds, const void *skuMeta, uint32_t skuCount, uint8_t flag, void *outResult);
	int GetFundingInfo(void *outResult);
	int GetCreditCardInfo(void *outResult);
	int FundWallet(const void *fundParam, void *outResult);
	int GetVoucherInfo(void *outResult);
	int RedeemVoucher(const void *voucherParam, void *outResult);
	int ValidatePassword(const void *passwordParam);
	int DeleteCart();
	int GetStoreInfo(void *outResult);
	int PostPurchase(const void *orderId, const void *skuId, const void *purchaseData);
	int VerifyAccount(const void *param);
	void Abort();
	int ResetContext();

	paf::Module *m_module;
	uint32_t m_ctxId;
	void *m_sessionInfo;
	const char *m_psidHex;
	char m_psidBuf[68];
	int32_t m_ctxHandle;
	uint32_t m_reqId;
	void *m_recvBuf;
	int32_t m_version;
};

typedef char CheckoutCommerceClientSizeCheck[sizeof(CheckoutCommerceClient) == 0x68 ? 1 : -1];

#endif
