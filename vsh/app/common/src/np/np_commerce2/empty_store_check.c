/*
 * SceNpCommerce2: the empty-store check, which asks the store whether a category or a product
 * has content, on a context and a request of its own.
 */

#include "np_commerce2_internal.h"

SceUInt32 g_checkCtxId = 0;		/* 0x81026010 */
SceUInt32 g_checkReqId = 0;		/* 0x81026014 */
int g_checkAborted = 0;			/* 0x81026018 */

/* whether the category's or the product's answer has content: nonzero when the store lists something */
static inline void npCommerce2SetEmpty(int *empty, SceUInt32 count, int notEmpty)
{
#if FW_TYPE_TOOL
	switch (npCommerce2GetEnvironment()) {
	case 0:
	case 1:
		if (count != 0)
			*empty = notEmpty;
		else
			*empty = 1;
		break;
	case 2:
		*empty = 1;
		break;
	}
#else
	if (count != 0)
		*empty = notEmpty;
	else
		*empty = 1;
#endif
}

/* the empty store check: asks the store whether a category (kind 1) or a product (kind 2) has content */
int sceNpCommerce2StartEmptyStoreCheck(int kind, const char *id, void *buf, SceSize bufSize, int *empty)
{
	const char *idList = id;
	NpCommerce2Item productItem;
	SceNpCommerce2GetProductInfoResult productResult;
	SceNpCommerce2GetCategoryContentsResult categoryResult;
	SceNpCommerce2GameProductInfo product;
	SceSize discardedFill;
	char unused[36];
	int notEmpty = 0;
	int done = 0;
	SceSize fill;
	int started = 0;
	int ret;
	int r;
	SceUInt32 ctxId;

	g_checkAborted = 0;
	if (kind <= 0 || kind > 2) {
		ret = SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	} else if (id == NULL || buf == NULL || bufSize == 0 || empty == NULL) {
		ret = SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	} else {
		sceClibMemset(unused, 0, 0x24);
		SceNpCommerce2_FF13E2C3("NpCommerce2 EmptyStoreCheck", &idList, 1);
		ret = SceNpCommerce2_AA090F5E(2, &g_checkCtxId);
		if (ret >= 0) {
			ret = SceNpCommerce2_8ECAE666(g_checkCtxId, 3);
			if (ret >= 0) {
				r = SceNpCommerce2_7DE103BB(g_checkCtxId, &g_checkReqId);
				if (r >= 0) {
					ret = SceNpCommerce2_00F16110(g_checkReqId);
					if (ret >= 0)
						ret = SceNpCommerce2_6218343E(g_checkReqId, buf, bufSize, &fill);
					sceNpCommerce2DestroyReq(g_checkReqId);
					g_checkReqId = 0;
				} else {
					ret = r;
				}
				if (ret >= 0) {
					if (g_checkAborted == 1) {
						ret = SCE_NP_COMMERCE2_ERROR_ABORTED;
						started = 1;
					} else if (kind > 1) {
						r = sceNpCommerce2GetProductInfoCreateReq(g_checkCtxId, &g_checkReqId);
						if (r >= 0) {
							ret = SceNpCommerce2_00DEFA26(g_checkReqId, NULL, idList, 0, 0);
							if (ret >= 0)
								ret = SceNpCommerce2_AD4F85E1(g_checkReqId, buf, bufSize, &fill);
							sceNpCommerce2DestroyReq(g_checkReqId);
							g_checkReqId = 0;
						} else {
							ret = r;
						}
						started = 1;
						if (ret >= 0) {
							ret = sceNpCommerce2InitGetProductInfoResult(&productResult, buf, fill);
							if (ret >= 0) {
								ret = SceNpCommerce2_9E082DB2((const NpCommerce2Item *)&productResult,
											      &productItem);
								if (ret >= 0)
									ret = SceNpCommerce2_F988A255(
										(const SceNpCommerce2GetProductInfoResult *)&productItem, &product);
							}
							started = 1;
							if (ret >= 0) {
								npCommerce2SetEmpty(empty, product.countOfSku, notEmpty);
								ret = done;
								started = 1;
							}
						}
					} else if (kind > 0) {
						r = sceNpCommerce2GetCategoryContentsCreateReq(g_checkCtxId, &g_checkReqId);
						if (r >= 0) {
							ret = SceNpCommerce2_1A9E8047(g_checkReqId, idList, 0, 0, 0, 1);
							if (ret >= 0)
								ret = SceNpCommerce2_8B4BEA99(g_checkReqId, buf, bufSize, &fill);
							sceNpCommerce2DestroyReq(g_checkReqId);
							g_checkReqId = 0;
						} else {
							ret = r;
						}
						started = 1;
						if (ret >= 0) {
							ret = sceNpCommerce2InitGetCategoryContentsResult(&categoryResult, buf, fill);
							started = 1;
							if (ret >= 0) {
								npCommerce2SetEmpty(empty,
										    categoryResult.rangeOfContents.totalCountOfResults,
										    notEmpty);
								ret = done;
								started = 1;
							}
						}
					} else {
						ret = done;
						started = 1;
					}
				}
			}
		}
	}
	ctxId = g_checkCtxId;
	if (started == 1 && g_checkAborted == 0) {
		r = SceNpCommerce2_C737A929(g_checkCtxId, &g_checkReqId);
		if (r >= 0) {
			if (SceNpCommerce2_2DC2A0F9(g_checkReqId) >= 0)
				SceNpCommerce2_7E3C9196(g_checkReqId, buf, bufSize, &discardedFill);
		}
		sceNpCommerce2DestroyReq(g_checkReqId);
		g_checkReqId = done;
		ctxId = g_checkCtxId;
	}
	if (ctxId != 0)
		SceNpCommerce2_1EC16D19(ctxId);
	return ret;
}

int sceNpCommerce2StopEmptyStoreCheck(void)
{
	if (g_checkReqId != 0)
		sceNpCommerce2AbortReq(g_checkReqId);
	g_checkAborted = 1;
	return 0;
}
