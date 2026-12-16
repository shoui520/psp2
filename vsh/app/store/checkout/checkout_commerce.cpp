/*
 * SceStoreCheckoutPlugin: SceNpCommerce2 client wrapper
 * (0x8100D83C..0x8100E62B).
 */
#include "checkout_commerce.h"
#include "checkout_http.h"

#include <std/stdio.h>
#include <module/module.h>

extern "C" {
int sceKernelDelayThread(uint32_t delay);

int SceNpCommerce2_AA090F5E(uint32_t version, uint32_t *outCtxId);
int SceNpCommerce2_1EC16D19(uint32_t ctxId);
int SceNpCommerce2_2C6028A0(uint32_t ctxId, uint8_t *outBuf);
int SceNpCommerce2_145137BE(int32_t *outHandle);
int SceNpCommerce2_624B7A50(void);
int SceNpCommerce2_8ECAE666(uint32_t ctxId, int32_t version);
int sceNpCommerce2DestroyReq(uint32_t reqId);
int sceNpCommerce2AbortReq(uint32_t reqId);

int SceNpCommerce2_2F0645A6(void *sessionInfo, uint32_t ctxId, void *buf, uint32_t bufSize, uint32_t *outSize);
int sceNpCommerce2CreateSessionCreateReq(uint32_t ctxId, uint32_t *outReqId);
int sceNpCommerce2CreateSessionStart(uint32_t reqId);
int sceNpCommerce2CreateSessionGetResult(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_1BFF9C73(void *outResult, void *buf, uint32_t size);
int SceNpCommerce2_115DF6B1(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_C737A929(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_2DC2A0F9(uint32_t reqId);
int SceNpCommerce2_7E3C9196(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int SceNpCommerce2_0985546A(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_868D6E88(uint32_t reqId, const char *categoryId, uint32_t startPos, uint32_t maxCount, uint32_t flags);
int SceNpCommerce2_B15F1702(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_30ABA9CA(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_DF504EEF(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_71CCD6E9(uint32_t reqId);
int SceNpCommerce2_84B9CB66(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int SceNpCommerce2_1AF7FC73(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_4BA3CA8C(uint32_t reqId, void *param, uint32_t flagA, uint32_t flagB);
int SceNpCommerce2_4322E924(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_247E42C6(void *outResult, void *buf, uint32_t size);

int sceNpCommerce2GetProductInfoCreateReq(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_00DEFA26(uint32_t reqId, const char *categoryId, const char *productId, uint32_t flags, uint32_t opt);
int SceNpCommerce2_AD4F85E1(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int sceNpCommerce2InitGetProductInfoResult(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_FB35C43D(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_7B4888F0(uint32_t reqId);
int SceNpCommerce2_86E0D693(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_1599647E(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_C8844157(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_3A050F80(uint32_t reqId, void *param, uint32_t flagA, uint32_t flagB);
int SceNpCommerce2_5786F157(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_2ED2CB51(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_42DB888A(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_5DEC2B36(uint32_t reqId, const void *downloadParam, uint32_t startPos, uint32_t maxCount);
int SceNpCommerce2_F9DE9564(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_A8459628(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_ED1A7FD1(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_25A32361(uint32_t reqId, const void *subParam, uint32_t flags);
int SceNpCommerce2_6C0B2508(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_91979E62(void *outResult, void *buf, uint32_t size);

int sceNpCommerce2GetProductInfoListCreateReq(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_B27F7BA1(uint32_t reqId, const void *productIds, uint32_t count);
int SceNpCommerce2_797BC431(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int sceNpCommerce2InitGetProductInfoListResult(void *outResult, void *buf, uint32_t size);

int sceNpCommerce2GetDrmContentInfoCreateReq(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_0D56D112(uint32_t reqId, const void *contentId, const void *drmType, const void *licenseType,
	const void *entitlementId, const void *regionCode, const void *platformId, const void *serviceId, const void *optionFlags);
int SceNpCommerce2_838772EE(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_D44AAECA(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_07C16199(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_D35F548B(uint32_t reqId);
int SceNpCommerce2_B7387C96(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_5953F48D(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_142EAC1B(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_A73CBF33(uint32_t reqId, const void *entitlementId, uint32_t startPos, uint32_t maxCount);
int SceNpCommerce2_81DE35CA(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_37D724FA(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_BDA95C6D(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_E2D8070E(uint32_t reqId, const void *skuIds, const void *skuMeta, uint32_t skuCount, uint32_t flag);
int SceNpCommerce2_3FEEFAB4(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_BA03D443(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_EA4A4CAE(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_1CC9B661(uint32_t reqId);
int SceNpCommerce2_85587466(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_486D6DE3(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_95F62CC5(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_ECCF1C47(uint32_t reqId);
int SceNpCommerce2_05D6DBDB(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_3108F734(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_C0ECF440(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_7D2A014E(uint32_t reqId, const void *param);
int SceNpCommerce2_07E38F93(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_CF1FA4E5(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_CAC11D21(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_D7B43E47(uint32_t reqId);
int SceNpCommerce2_9FA3DB36(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_027A054E(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_984036CB(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_F9730784(uint32_t reqId, const void *param);
int SceNpCommerce2_97BE12D0(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_9FB0D052(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_E4DEA05E(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_FA3E492B(uint32_t reqId, const void *param);
int SceNpCommerce2_89171F84(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int SceNpCommerce2_2AF9CC74(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_B38AB217(uint32_t reqId);
int SceNpCommerce2_C07A3248(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int SceNpCommerce2_2FEC7ABC(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_2DE33C94(uint32_t reqId);
int SceNpCommerce2_DDB91745(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
int SceNpCommerce2_076E2600(void *outResult, void *buf, uint32_t size);

int SceNpCommerce2_9B4811DF(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_96C6955D(uint32_t reqId, const void *orderId, const void *skuId, const void *purchaseData);
int SceNpCommerce2_D039082A(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);

int SceNpCommerce2_9C1C168D(uint32_t ctxId, uint32_t *outReqId);
int SceNpCommerce2_513940B4(uint32_t reqId, const void *param);
int SceNpCommerce2_8E4CB649(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *outSize);
}

CheckoutCommerceClient::CheckoutCommerceClient(void *sessionInfo, const char *psidHex)
	: m_module(NULL),
	  m_ctxId(0),
	  m_sessionInfo(sessionInfo),
	  m_psidHex(psidHex),
	  m_ctxHandle(0),
	  m_reqId(0),
	  m_recvBuf(NULL),
	  m_version(1)
{
	uint8_t rawId[32];
	if (SceNpCommerce2_AA090F5E(2, &m_ctxId) < 0)
		return;
	if (m_psidHex == NULL) {
		if (SceNpCommerce2_2C6028A0(m_ctxId, rawId) < 0)
			return;
		for (int i = 0; i < 32; ++i)
			sce_paf_snprintf(&m_psidBuf[i * 2], 3, "%02X", rawId[i]);
		m_psidBuf[64] = '\0';
		m_psidHex = m_psidBuf;
	}
	m_recvBuf = CheckoutAlloc(0x10000);
	SceNpCommerce2_145137BE(&m_ctxHandle);
}

CheckoutCommerceClient::~CheckoutCommerceClient()
{
	if (m_recvBuf != NULL)
		CheckoutFree(m_recvBuf);
	SceNpCommerce2_1EC16D19(m_ctxId);
	if (m_module != NULL)
		delete m_module;
}

int CheckoutCommerceClient::SetVersion(int32_t version)
{
	int ret = SceNpCommerce2_8ECAE666(m_ctxId, version);
	if (ret >= 0)
		m_version = version;
	return ret;
}

int CheckoutCommerceClient::CreateSession(void *outResult)
{
	int ret = 0;
	uint32_t recvSize = 0;
	if (m_sessionInfo != NULL) {
		ret = SceNpCommerce2_2F0645A6(m_sessionInfo, m_ctxId, m_recvBuf, 0x10000, &recvSize);
		if (ret < 0)
			m_sessionInfo = NULL;
	}
	if (m_sessionInfo == NULL) {
		ret = sceNpCommerce2CreateSessionCreateReq(m_ctxId, &m_reqId);
		if (ret >= 0) {
			ret = sceNpCommerce2CreateSessionStart(m_reqId);
			if (ret >= 0)
				ret = sceNpCommerce2CreateSessionGetResult(m_reqId, m_recvBuf, 0x10000, &recvSize);
			sceNpCommerce2DestroyReq(m_reqId);
			m_reqId = 0;
		}
	}
	SceNpCommerce2_1BFF9C73(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetSessionInfo(void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_2F0645A6(m_sessionInfo, m_ctxId, m_recvBuf, 0x10000, &recvSize);
	SceNpCommerce2_115DF6B1(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::TerminateSession()
{
	int ret = 0;
	if (m_sessionInfo == NULL) {
		uint32_t recvSize = 0;
		ret = SceNpCommerce2_C737A929(m_ctxId, &m_reqId);
		if (ret >= 0) {
			ret = SceNpCommerce2_2DC2A0F9(m_reqId);
			if (ret >= 0)
				ret = SceNpCommerce2_7E3C9196(m_reqId, m_recvBuf, 0x10000, &recvSize);
			sceNpCommerce2DestroyReq(m_reqId);
			m_reqId = 0;
		}
	}
	return ret;
}

int CheckoutCommerceClient::GetCategoryContents(const char *categoryId, uint32_t startPos,
	uint32_t maxCount, uint32_t flags, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_0985546A(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_868D6E88(m_reqId, categoryId, startPos, maxCount, flags);
		if (ret >= 0)
			ret = SceNpCommerce2_B15F1702(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_30ABA9CA(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::ClearCart()
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_DF504EEF(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_71CCD6E9(m_reqId);
		if (ret >= 0)
			ret = SceNpCommerce2_84B9CB66(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	return ret;
}

int CheckoutCommerceClient::GetCart(void *cartParam, uint8_t flagA, uint8_t flagB, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_1AF7FC73(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_4BA3CA8C(m_reqId, cartParam, flagA, flagB);
		if (ret >= 0)
			ret = SceNpCommerce2_4322E924(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_247E42C6(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetProductInfo(const char *categoryId, const char *productId,
	uint32_t flags, uint32_t opt, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = sceNpCommerce2GetProductInfoCreateReq(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_00DEFA26(m_reqId, categoryId, productId, flags, opt);
		if (ret >= 0)
			ret = SceNpCommerce2_AD4F85E1(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	sceNpCommerce2InitGetProductInfoResult(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetWalletInfo(void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_FB35C43D(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_7B4888F0(m_reqId);
		if (ret >= 0)
			ret = SceNpCommerce2_86E0D693(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_1599647E(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::CheckoutCart(void *checkoutParam, uint8_t flagA, uint8_t flagB, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_C8844157(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_3A050F80(m_reqId, checkoutParam, flagA, flagB);
		if (ret >= 0)
			ret = SceNpCommerce2_5786F157(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_2ED2CB51(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetDownloadList(const void *paramA, uint32_t paramB, uint32_t paramC, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_42DB888A(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_5DEC2B36(m_reqId, paramA, paramB, paramC);
		if (ret >= 0)
			ret = SceNpCommerce2_F9DE9564(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_A8459628(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetSubscriptionInfo(const void *paramA, uint32_t paramB, void *outResult)
{
	uint32_t recvSize = 0;
	if (m_version != 6)
		SceNpCommerce2_8ECAE666(m_ctxId, 6);
	int ret = SceNpCommerce2_ED1A7FD1(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_25A32361(m_reqId, paramA, paramB);
		if (ret >= 0)
			ret = SceNpCommerce2_6C0B2508(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_91979E62(outResult, m_recvBuf, recvSize);
	if (m_version != 6)
		ret = SceNpCommerce2_8ECAE666(m_ctxId, m_version);
	return ret;
}

int CheckoutCommerceClient::GetProductInfoList(const void *productIds, uint32_t count, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = sceNpCommerce2GetProductInfoListCreateReq(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_B27F7BA1(m_reqId, productIds, count);
		if (ret >= 0)
			ret = SceNpCommerce2_797BC431(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	sceNpCommerce2InitGetProductInfoListResult(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetDrmContentInfo(const void *contentId, const void *drmType, const void *licenseType,
	const void *entitlementId, const void *regionCode, const void *platformId,
	const void *serviceId, const void *optionFlags, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = sceNpCommerce2GetDrmContentInfoCreateReq(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_0D56D112(m_reqId, contentId, drmType, licenseType,
			entitlementId, regionCode, platformId, serviceId, optionFlags);
		if (ret >= 0)
			ret = SceNpCommerce2_838772EE(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_D44AAECA(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetBillingInfo(void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_07C16199(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_D35F548B(m_reqId);
		if (ret >= 0)
			ret = SceNpCommerce2_B7387C96(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_5953F48D(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetEntitlementInfo(const void *entitlementId, uint32_t startPos, uint32_t maxCount, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_142EAC1B(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_A73CBF33(m_reqId, entitlementId, startPos, maxCount);
		if (ret >= 0)
			ret = SceNpCommerce2_81DE35CA(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_37D724FA(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::AddToCart(const void *skuIds, const void *skuMeta, uint32_t skuCount, uint8_t flag, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_BDA95C6D(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_E2D8070E(m_reqId, skuIds, skuMeta, skuCount, flag);
		if (ret >= 0)
			ret = SceNpCommerce2_3FEEFAB4(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_BA03D443(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetFundingInfo(void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_EA4A4CAE(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_1CC9B661(m_reqId);
		if (ret >= 0)
			ret = SceNpCommerce2_85587466(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_486D6DE3(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetCreditCardInfo(void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_95F62CC5(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_ECCF1C47(m_reqId);
		if (ret >= 0)
			ret = SceNpCommerce2_05D6DBDB(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_3108F734(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::FundWallet(const void *fundParam, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_C0ECF440(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_7D2A014E(m_reqId, fundParam);
		if (ret >= 0)
			ret = SceNpCommerce2_07E38F93(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_CF1FA4E5(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::GetVoucherInfo(void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_CAC11D21(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_D7B43E47(m_reqId);
		if (ret >= 0)
			ret = SceNpCommerce2_9FA3DB36(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_027A054E(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::RedeemVoucher(const void *voucherParam, void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_984036CB(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_F9730784(m_reqId, voucherParam);
		if (ret >= 0)
			ret = SceNpCommerce2_97BE12D0(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_9FB0D052(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::ValidatePassword(const void *passwordParam)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_E4DEA05E(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_FA3E492B(m_reqId, passwordParam);
		if (ret >= 0)
			ret = SceNpCommerce2_89171F84(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	return ret;
}

int CheckoutCommerceClient::DeleteCart()
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_2AF9CC74(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_B38AB217(m_reqId);
		if (ret >= 0)
			ret = SceNpCommerce2_C07A3248(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	return ret;
}

int CheckoutCommerceClient::GetStoreInfo(void *outResult)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_2FEC7ABC(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_2DE33C94(m_reqId);
		if (ret >= 0)
			ret = SceNpCommerce2_DDB91745(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	SceNpCommerce2_076E2600(outResult, m_recvBuf, recvSize);
	return ret;
}

int CheckoutCommerceClient::PostPurchase(const void *orderId, const void *skuId, const void *purchaseData)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_9B4811DF(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_96C6955D(m_reqId, orderId, skuId, purchaseData);
		if (ret >= 0)
			ret = SceNpCommerce2_D039082A(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	return ret;
}

int CheckoutCommerceClient::VerifyAccount(const void *param)
{
	uint32_t recvSize = 0;
	int ret = SceNpCommerce2_9C1C168D(m_ctxId, &m_reqId);
	if (ret >= 0) {
		ret = SceNpCommerce2_513940B4(m_reqId, param);
		if (ret >= 0)
			ret = SceNpCommerce2_8E4CB649(m_reqId, m_recvBuf, 0x10000, &recvSize);
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	return ret;
}

void CheckoutCommerceClient::Abort()
{
	while (m_reqId != 0) {
		sceNpCommerce2AbortReq(m_reqId);
		sceKernelDelayThread(10000);
	}
}

int CheckoutCommerceClient::ResetContext()
{
	SceNpCommerce2_624B7A50();
	return SceNpCommerce2_145137BE(&m_ctxHandle);
}
