/*
 * SceNpCommerce2: the export layer. Every export checks that the library is initialized and
 * its arguments, then hands over to the request builders.
 */

#include "np_commerce2_internal.h"

/* set by Init and cleared by Term */
int g_initialized = 0;

#if FW_DEVKIT
/* the placeholder texts of the products the test environment answers with: filled with "Z",
 * the long one ends with "----END" (devkit builds only) */
char g_shortText[0x39];
char g_longText[0xFA1];
#endif

/* tells NpManager which store label and title the following requests are made for */
void SceNpCommerce2_FF13E2C3(const char *label, const char **titleId, int enable)
{
	const char *start;
	const char *end;
	SceSize length;
	const char *cur;
	char name[32];
	char commId[32];
	char c;

	if (label == NULL || titleId == NULL || enable == 0)
		return;

	start = *titleId;
	end = start;
	c = *end;
	for (;;) {
		cur = end;
		if (c == 0)
			break;
		if (c == '-') {
			c = cur[1];
			end++;
			if (c != 0) {
				do {
					if (c == '-')
						break;
					c = *++end;
				} while (c != 0);
			}
			break;
		}
		c = *++end;
	}
	length = end - start;
	if (length > 31)
		length = 31;
	sceClibMemcpy_safe(commId, start, length);
	commId[length] = '\0';

	sceClibMemset(name, 0, sizeof(name));
	sceClibStrlcpy(name, "NpCommerce2", sizeof(name));
	SceNpManager_9554802B(label, *titleId, name);
}

int SceNpCommerce2_25C58D33(void)
{
	return g_initialized;
}

int sceNpCommerce2CreateCtx(SceUInt32 version, SceUInt32 *ctxId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2CreateContext(version, ctxId, 0);
}

int SceNpCommerce2_AA090F5E(SceUInt32 version, SceUInt32 *ctxId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2CreateContext(version, ctxId, 1);
}

int SceNpCommerce2_B45A7935(void)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2DestroyAllContextsLocked();
}

int sceNpCommerce2DestroyCtx(SceUInt32 ctxId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2DestroyContext(ctxId);
}

int SceNpCommerce2_1EC16D19(SceUInt32 ctxId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2DestroyContext(ctxId);
}

int sceNpCommerce2DestroyReq(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2DestroyRequest(reqId);
}

int sceNpCommerce2AbortReq(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2AbortRequest(reqId);
}

int SceNpCommerce2_8F24F115(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (data != NULL && size != 0)
		return npCommerce2InitResult0x78(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_1B0B5798(const NpCommerce2Item *result, int index, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x78(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2CreateSessionCreateReq(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateSessionRequest(ctxId, reqId, NP_COMMERCE2_VERSION_1);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7DE103BB(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateSessionRequest(ctxId, reqId, NP_COMMERCE2_VERSION_2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_DA5B6779(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateSessionRequest(ctxId, reqId, NP_COMMERCE2_VERSION_3);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2CreateSessionStart(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartSessionRequest(reqId);
}

int SceNpCommerce2_00F16110(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartSessionRequest(reqId);
}

int SceNpCommerce2_6B743513(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartSessionRequest(reqId);
}

/* the result of a session request: the request kind decides the layout */
__attribute__((noinline)) static int getSessionResult(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize,
			    int version)
{
	int type;

	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (version > 0) {
		if (version > 1) {
			if (version > 2)
				return NP_COMMERCE2_ERROR_INVALID_VERSION;
			type = 11;
		} else {
			type = 2;
		}
	} else {
		if (version < 0)
			return NP_COMMERCE2_ERROR_INVALID_VERSION;
		type = 1;
	}
	return npCommerce2GetResult(type, reqId, buf, bufLen, fillSize);
}

int sceNpCommerce2CreateSessionGetResult(SceUInt32 reqId, void *buf, SceSize bufLen,
					 SceSize *fillSize)
{
	return getSessionResult(reqId, buf, bufLen, fillSize, NP_COMMERCE2_VERSION_1);
}

int SceNpCommerce2_6218343E(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	return getSessionResult(reqId, buf, bufLen, fillSize, NP_COMMERCE2_VERSION_2);
}

int SceNpCommerce2_3CA01B22(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	return getSessionResult(reqId, buf, bufLen, fillSize, NP_COMMERCE2_VERSION_3);
}

int SceNpCommerce2_1BFF9C73(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x16(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_64E27331(int result, int index, int entry)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && entry != 0)
		return npCommerce2ReadEntry0x16_8100D8E4(result, index, entry);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_499732CA(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x57(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_1A53A505(const NpCommerce2Item *result, NpCommerce2ValuesItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValuesItem0x5e(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C1542070(const NpCommerce2Item *result, NpCommerce2ValueRecord *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValueRecord0x5f(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E2415631(const NpCommerce2Item *result, int index, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x15(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C737A929(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqDelSess(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2DC2A0F9(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartDelSess(reqId);
}

int SceNpCommerce2_7E3C9196(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultByContext(8, reqId, buf, bufLen, fillSize);
}

int sceNpCommerce2GetCategoryContentsCreateReq(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetCat(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetCategoryContentsStart(SceUInt32 reqId, const char *categoryId,
					   SceUInt32 startPosition, SceUInt32 maxCountOfResults)
{
	const char *id = categoryId;

	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (id == NULL || maxCountOfResults > 60)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;

	SceNpCommerce2_FF13E2C3("NpCommerce2 GetCategoryContents", &id, 1);
	return npCommerce2StartGetCat(reqId, id, 0, 0, startPosition, maxCountOfResults);
}

int SceNpCommerce2_1A9E8047(int reqId, const char *categoryId, int rewardIds, int hasRewards, int startPosition, int maxCount)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (categoryId != NULL)
		return npCommerce2StartGetCat(reqId, categoryId, rewardIds, hasRewards, startPosition, maxCount);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetCategoryContentsGetResult(SceUInt32 reqId, void *buf, SceSize bufLen,
					       SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (bufLen >= SCE_NP_COMMERCE2_RECV_BUF_SIZE)
		return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
	return SCE_NP_COMMERCE2_ERROR_INSUFFICIENT_BUF_SIZE;
}

int SceNpCommerce2_8B4BEA99(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int sceNpCommerce2InitGetCategoryContentsResult(SceNpCommerce2GetCategoryContentsResult *result,
						void *buf, SceSize bufLen)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != NULL && buf != NULL && bufLen != 0)
		return npCommerce2InitCategoryContentsResult((NpCommerce2TableResult *)result, (const char *)buf, bufLen);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetCategoryInfo(const SceNpCommerce2GetCategoryContentsResult *result,
				  SceNpCommerce2CategoryInfo *categoryInfo)
{
	int ret;

	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result == NULL || categoryInfo == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;

	ret = npCommerce2GetCategoryOfResult(result, categoryInfo);
	if (ret >= 0 && npCommerce2GetEnvironment() == 2) {
		categoryInfo->countOfSubCategory = 0;
		categoryInfo->countOfProduct = 0;
	}
	return ret;
}

int sceNpCommerce2GetContentInfo(const SceNpCommerce2GetCategoryContentsResult *result,
				 SceUInt32 index, SceNpCommerce2ContentInfo *contentInfo)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != NULL && contentInfo != NULL)
		return npCommerce2ReadTableItem((const NpCommerce2TableResult *)result, index, (NpCommerce2LargeItem *)contentInfo);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetCategoryInfoFromContentInfo(const SceNpCommerce2ContentInfo *contentInfo,
						 SceNpCommerce2CategoryInfo *categoryInfo)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (contentInfo != NULL && categoryInfo != NULL)
		return npCommerce2GetCategoryOfContent(contentInfo, categoryInfo);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F6A4FC50(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x28(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A66EF528(const NpCommerce2Item *result, NpCommerce2ProductItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadProductItem(result, item, 2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_EC09FF89(const NpCommerce2Item *item, SceNpCommerce2GameProductInfo *info)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (item != 0 && info != 0)
		return npCommerce2GetGameProductInfoOfItem(item, info);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetContentRatingInfoFromCategoryInfo(const SceNpCommerce2CategoryInfo *categoryInfo,
						       SceNpCommerce2ContentRatingInfo *contentRatingInfo)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (categoryInfo != NULL && contentRatingInfo != NULL)
		return npCommerce2GetContentRatingInfoOfItem((const NpCommerce2Item *)categoryInfo, contentRatingInfo);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C4CC8E22(const NpCommerce2Item *info, int index, SceNpCommerce2ContentRatingDescriptor *descriptor)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (info != 0 && descriptor != 0)
		return npCommerce2ReadContentRatingDescriptor(info, index, descriptor);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9B1AE84E(const NpCommerce2Item *item, int index, SceNpCommerce2ContentRatingInfo *info)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (item != 0 && info != 0)
		return npCommerce2GetContentRatingInfoAt(item, index, info);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_85C62297(const NpCommerce2Item *result, NpCommerce2SkuItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadSkuItem(result, item, 2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2EAFF40C(const NpCommerce2Item *result, int index, NpCommerce2TextItem2 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x96(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7F6077C9(const NpCommerce2Item *result, int index, NpCommerce2GrantItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadGrantItem0x95(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_006200AD(const NpCommerce2Item *result, int index, NpCommerce2ValueItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValueItem0x9c(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F708CC37(const NpCommerce2Item *result, int index, NpCommerce2GrantItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadGrantItem0x95(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_1CCF4344(const NpCommerce2Item *result, int index, NpCommerce2GrantItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadGrantItem0x95(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B1BB4660(const NpCommerce2Item *result, int index, NpCommerce2GrantItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadGrantItem0x95(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A3A7C1FC(const NpCommerce2Item *result, int index, NpCommerce2GrantItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadGrantItem0x95(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D0831EFE(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2447BED0(const NpCommerce2Item *result, NpCommerce2Detail *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailOf0x4b(result, detail);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetProductInfoCreateReq(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetProd(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetProductInfoStart(SceUInt32 reqId, const char *categoryId,
				      const char *productId)
{
	const char *id = productId;

	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (id == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;

	SceNpCommerce2_FF13E2C3("NpCommerce2 GetProductInfo", &id, 1);
	return npCommerce2StartGetProd(reqId, categoryId, id, 0, 0);
}

int SceNpCommerce2_00DEFA26(int reqId, const char *categoryId, const char *productId, int rewardIds, int hasRewards)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (productId != NULL)
		return npCommerce2StartGetProd(reqId, categoryId, productId, rewardIds, hasRewards);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetProductInfoGetResult(SceUInt32 reqId, void *buf, SceSize bufLen,
					  SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (bufLen >= SCE_NP_COMMERCE2_RECV_BUF_SIZE)
		return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
	return SCE_NP_COMMERCE2_ERROR_INSUFFICIENT_BUF_SIZE;
}

int SceNpCommerce2_AD4F85E1(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int sceNpCommerce2InitGetProductInfoResult(SceNpCommerce2GetProductInfoResult *result,
					   void *buf, SceSize bufLen)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != NULL && buf != NULL && bufLen != 0)
		return npCommerce2InitPlainResult((NpCommerce2Item *)result, buf, bufLen);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9E082DB2(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x29(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7471D20F(const NpCommerce2Item *result, NpCommerce2ProductItemLong *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadProductItemLong(result, item, 2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F988A255(const SceNpCommerce2GetProductInfoResult *result,
			    SceNpCommerce2GameProductInfo *gameProductInfo)
{
	int ret;

	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result == NULL || gameProductInfo == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;

#if FW_DEVKIT
	ret = npCommerce2GetGameProductInfoOfProductResult(result, gameProductInfo);
	if (ret >= 0 && npCommerce2GetEnvironment() == 1) {
		gameProductInfo->productLongDescription = g_longText;
		gameProductInfo->legalDescription = g_longText;
	}
	return ret;
#else
	return npCommerce2GetGameProductInfoOfProductResult(result, gameProductInfo);
#endif
}

int SceNpCommerce2_A88EA64B(const NpCommerce2Item *item, int index, SceNpCommerce2ContentRatingInfo *info)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (item != 0 && info != 0)
		return npCommerce2GetContentRatingInfoAtOfProduct(item, index, info);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetContentRatingInfoFromGameProductInfo(
	const SceNpCommerce2GameProductInfo *gameProductInfo,
	SceNpCommerce2ContentRatingInfo *contentRatingInfo)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (gameProductInfo != NULL && contentRatingInfo != NULL)
		return npCommerce2GetContentRatingInfoOfItem((const NpCommerce2Item *)gameProductInfo, contentRatingInfo);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_71B86720(const NpCommerce2Item *result, int index, NpCommerce2SkuListItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadSkuListItem(result, index, item, 2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5730F4A4(const NpCommerce2Item *result, int index, const char **record, SceUInt32 *value)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x3d(result, index, record, value);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D3BCDADD(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x3e(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_580C74F2(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_BB8069E3(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_61634358(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x23(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A200696D(const NpCommerce2Item *result, int index, NpCommerce2TextItem2 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x24(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E793945B(const NpCommerce2Item *result, int index, NpCommerce2TextItem3 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x25(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_677FE58A(const NpCommerce2Item *result, NpCommerce2Detail *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailOf0x4b(result, detail);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7377AEC9(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadDateItem0x2c_81010B14(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_DBC8B377(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCountItem0x2f_81010BEC(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_8672B0EB(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x4e(result, 0, 0, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetGameSkuInfoFromGameProductInfo(const SceNpCommerce2GameProductInfo *gameProductInfo,
						    SceUInt32 idx,
						    SceNpCommerce2GameSkuInfo *gameSkuInfo)
{
	int ret;

	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (gameProductInfo == NULL || gameSkuInfo == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;

#if FW_DEVKIT
	ret = npCommerce2GetGameSkuInfoOf(gameProductInfo, gameProductInfo->dataType, idx, gameSkuInfo);
	if (ret >= 0 && npCommerce2GetEnvironment() == 1) {
		gameSkuInfo->skuId = g_shortText;
		gameSkuInfo->price = 99999;
	}
	return ret;
#else
	return npCommerce2GetGameSkuInfoOf(gameProductInfo, gameProductInfo->dataType, idx, gameSkuInfo);
#endif
}

int SceNpCommerce2_0985546A(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqAddCart(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_868D6E88(int reqId, int skuIds, int skuCount, int rewardIds, int rewardCount)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (skuIds != 0 && skuCount != 0 && (rewardCount == 0 || rewardCount == skuCount))
		return npCommerce2StartAddCart(reqId, skuIds, skuCount, rewardIds, rewardCount);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B15F1702(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_30ABA9CA(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x2d(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_FFED270E(const NpCommerce2Item *result, int index, NpCommerce2ListItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadListItem0x2e(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_54BCEFA6(const NpCommerce2Item *item, SceNpCommerce2ContentRatingInfo *info)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (item != 0 && info != 0)
		return npCommerce2GetContentRatingInfoOfItem(item, info);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_98E244BA(const NpCommerce2Item *result, NpCommerce2SkuDetail *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadSkuDetail0x4c(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A3A80BFA(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_57C93D02(const NpCommerce2Item *result, int index, NpCommerce2ValueItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValueItem0x9c(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_093460F3(const NpCommerce2Item *result, NpCommerce2SkuDetailLong *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadSkuDetailLong(result, item, 2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5541AF3C(const NpCommerce2Item *result, int index, const char **record, SceUInt32 *value)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x3d(result, index, record, value);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_3449647C(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x3e(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5EA4E81E(const NpCommerce2Item *result, NpCommerce2Detail *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailOf0x4b(result, detail);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_94C1EA04(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D42FB74B(const NpCommerce2Item *result, int index, NpCommerce2OfferItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadOfferItem(result, index, item, 2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_ACABE7E1(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqRemCart(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7FC86589(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartRemCart(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9833E1F1(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_869EA46B(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x2d_8101150E(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_85C461FE(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadDateItem0x2c_810115FC(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_CCF71DBE(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCountItem0x2f_81011604(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_DF504EEF(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqClearCart(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_71CCD6E9(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartClearCart(reqId, SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED);
}

int SceNpCommerce2_4C30AF39(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetCart(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_974B42AE(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetCart(reqId);
}

int SceNpCommerce2_84B9CB66(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_777ADB4A(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_2BCB23B2(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x2d_8101160C(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7C13533C(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadDateItem0x2c_810116FA(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B523FE1A(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCountItem0x2f_81011702(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_1AF7FC73(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqPurPrev(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4BA3CA8C(SceUInt32 reqId, void *password, SceSize quickPurchase, SceSize *autoDeposit)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartPurPrev(reqId, password, quickPurchase, autoDeposit);
}

int SceNpCommerce2_4322E924(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_247E42C6(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x2dNoStatus_8101170A(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C995829A(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadDateItem0x2c_810117FC(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A1E8C739(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCountItem0x2f_810118B0(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2B7C71D0(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x58Of_810118A2(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C8844157(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqPurch(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_3A050F80(SceUInt32 reqId, void *password, SceSize quickPurchase, SceSize *autoDeposit)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartPurPrev(reqId, password, quickPurchase, autoDeposit);
}

int SceNpCommerce2_5786F157(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_2ED2CB51(NpCommerce2DateItem *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x15(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5F4626FA(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadDateItem0x2c_810119A0(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_FC459CE8(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCountItem0x2f_810119A8(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_307290E8(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x58Of_810119B0(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2FEC7ABC(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetCC(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2DE33C94(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetCC(reqId);
}

int SceNpCommerce2_DDB91745(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_076E2600(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0FFC4396(int result, int record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x30_81011C24(result, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F8D3F362(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetProv(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C9C5EBF7(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetProv(reqId);
}

int SceNpCommerce2_22640144(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_B70BF176(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x37(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C3B1179E(int result, int index, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCountedText0x37_81011D84(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F682B145(const NpCommerce2Item *result, int index, NpCommerce2TextItem2 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x3b(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_94AB4446(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetPay(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_31782CA7(int reqId, int paymentType)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetPay(reqId, paymentType, SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED);
}

int SceNpCommerce2_8D4FDF78(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_62BBC725(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x39(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A18757A4(const NpCommerce2Item *result, int index, NpCommerce2TextValueItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x39_81011FC8(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetDrmContentInfoCreateReq(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetDrm(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0D56D112(int reqId, int skuIds, int skuCount, int serviceId, int rewardIds, int startPosition, int maxCount, int drmContentType, int autoDownload)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetDrm(reqId, skuIds, skuCount, serviceId, rewardIds, startPosition, maxCount, drmContentType, autoDownload);
}

int SceNpCommerce2_838772EE(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_D44AAECA(NpCommerce2SmallTableResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTableResult0x2b(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D5E21C19(const NpCommerce2Item *result, int index, NpCommerce2BigRow *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTableRowBig0x2b(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_1E26E2D1(const NpCommerce2Item *result, void *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailRecord(result, detail, 2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_29154ADF(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4A6B0527(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetBill(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_FC8B048C(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetBill(reqId);
}

int SceNpCommerce2_188B27D3(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_8B8465E2(NpCommerce2Texts6Result *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTextsResult0x4f(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E4DEA05E(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqRegCC(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_89171F84(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_984036CB(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetAddr(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F9730784(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartGetAddr(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_97BE12D0(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_9FB0D052(NpCommerce2Texts3Result *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTextsResult0x4f3(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_95F62CC5(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetWal(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_ECCF1C47(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetWal(reqId);
}

int SceNpCommerce2_05D6DBDB(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_3108F734(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_81012B60(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2A9DB98C(int result, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadDateItem0x2c_81012BD6(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_FA3E492B(int reqId, const int *address)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (address == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	if (address[14] != 0)
		return npCommerce2StartRegCC(reqId, address);
	return NP_COMMERCE2_ERROR_NO_TARGET;
}

int SceNpCommerce2_C0ECF440(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqTopupCC(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7D2A014E(int reqId, int topupAmount)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartTopupCC(reqId, topupAmount);
}

int SceNpCommerce2_07E38F93(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_CF1FA4E5(NpCommerce2ValuesResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x15x2d3(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_37610D66(int result, int record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x30_81012CE8(result, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_72ABB589(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqTopEdy(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9CF6BDA3(int reqId, int topupAmount)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartTopupCC(reqId, topupAmount);
}

int SceNpCommerce2_592C3D4A(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_B8F96BD2(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_81012CF0(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_303DE914(const NpCommerce2Item *result, NpCommerce2ValueTextItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValueText0x34(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B5D6F4AF(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqTopEdyRes(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_3D49ABFA(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_142EAC1B(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqVchrRedPrev(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_81DE35CA(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_9AF7E167(int reqId, int edyReceiptId, int topupResult)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (edyReceiptId != 0)
		return npCommerce2StartTopEdyRes(reqId, edyReceiptId, topupResult);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A73CBF33(int reqId, int voucherCode1, int voucherCode2, int voucherCode3)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (voucherCode1 != 0 && voucherCode2 != 0 && voucherCode3 != 0)
		return npCommerce2StartVchrRedPrev(reqId, voucherCode1, voucherCode2, voucherCode3, 0);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_37D724FA(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x31(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2463E793(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x32_81012F80(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0666D252(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCount0x33_81013012(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_95C0850D(const NpCommerce2Item *result, int index, NpCommerce2TextsItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextsItem0x7a(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2EBDD562(const NpCommerce2Item *item, SceNpCommerce2ContentRatingInfo *info)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (item != 0 && info != 0)
		return npCommerce2GetContentRatingInfoOfItem(item, info);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A793AF75(const NpCommerce2Item *result, NpCommerce2CountedValues *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadCountItem0x99(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5354E2C3(const NpCommerce2Item *result, int index, NpCommerce2ValueItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValueItem0x9c(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_165CA716(const NpCommerce2Item *result, NpCommerce2PackageItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadPackageItem(result, item, 2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_17690AAD(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_87D67D0B(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x23(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_6308701B(const NpCommerce2Item *result, int index, NpCommerce2TextItem2 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x24(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9F845F18(const NpCommerce2Item *result, int index, NpCommerce2TextItem3 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x25(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0A121766(const NpCommerce2Item *result, NpCommerce2Detail *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailOf0x4b(result, detail);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0DDBF063(const NpCommerce2Item *result, int index, const char **record, SceUInt32 *value)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x3d(result, index, record, value);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_3C62D93E(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x3e(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_523F9F84(const NpCommerce2Item *result, int index, NpCommerce2OfferItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadOfferItem(result, index, item, 2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_BDA95C6D(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqVchrRed(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E2D8070E(int reqId, int voucherCode1, int voucherCode2, int voucherCode3, int autoDeposit)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (voucherCode1 != 0 && voucherCode2 != 0 && voucherCode3 != 0)
		return npCommerce2StartVchrRedPrev(reqId, voucherCode1, voucherCode2, voucherCode3, autoDeposit);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_3FEEFAB4(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_BA03D443(NpCommerce2DateItem *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x31x3(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_6C65E2E2(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x32_81013A22(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4D3698A1(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCount0x33_81013A2A(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_CAC11D21(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetResAddr(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D7B43E47(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetBill(reqId);
}

int SceNpCommerce2_9FA3DB36(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_027A054E(NpCommerce2Texts6Result *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTextsResult0x4f_81013A32(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9B4811DF(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqEventLog(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_96C6955D(SceUInt32 reqId, void *eventType, SceSize id, SceSize *url)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartEventLog(reqId, eventType, id, url);
}

int SceNpCommerce2_D039082A(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_B98EE069(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSrchProd(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_98345A30(int reqId, SceUInt32 mode, int startPosition, int maxCount, int entries, int count, SceUInt32 sortMethod)
{
	const SceUInt32 *entry = entries;
	int i;

	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (mode == 0 || mode >= 9)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	if (count != 1 || sortMethod > 7)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	for (i = 0; i < 1; i++) {
		if (entry[0] >= 7 || entry[1] == 0 || entry[2] == 0)
			return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
		entry += 3;
	}
	return npCommerce2StartSrchProd(reqId, mode, startPosition, maxCount, entries, count, sortMethod);
}

int SceNpCommerce2_771C582F(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_204066EA(NpCommerce2SmallTableResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTableResult0x28(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0390787C(const NpCommerce2Item *result, int index, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTableRowItem0x28(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_749C8571(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetCountries(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D09A38DA(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetCountries(reqId);
}

int SceNpCommerce2_45ACE466(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_86405E79(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x5b(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4BE534B6(const NpCommerce2Item *result, int index, NpCommerce2CountedPair *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCountedItem0x5b(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_BDECB406(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x5c(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_AE7334BA(const NpCommerce2Item *result, int index, NpCommerce2TextItem2 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x9b(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9DB36783(const NpCommerce2Item *result, NpCommerce2TextItem2 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextRecord0x9b(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4C406B2A(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqBindAccount(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C7B04A45(int reqId, const char *username, const char *password)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (username != 0 && password != 0)
		return npCommerce2StartBindAccount(reqId, username, password);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5D8B5B59(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x93(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5AB115CE(const NpCommerce2Item *result, NpCommerce2ValuesItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValuesItem0x5e(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_BFDC7B9F(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResult(6, reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_A94C2A99(const NpCommerce2Item *result, int index, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x93At(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5A1ACD90(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqStartReg(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2837D9E2(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_81014250(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0DE0C8B1(const NpCommerce2Item *result, NpCommerce2ValueRecord *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValueRecord0x5f(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_95C185B5(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetSecQ(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D3509F1B(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetSecQ(reqId);
}

int SceNpCommerce2_8D8509B1(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_C28139BD(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x61(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_1A37B2BA(const NpCommerce2Item *result, int index, NpCommerce2ValueTextItem2 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x61At(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B7D151D1(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSetCred(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C81DF030(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_F764DBA5(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSetLid(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E8F39860(int reqId, const char *country, const char *language, int birthYear, int birthMonth, int birthDay, int usePsnEntity)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (country != 0 && language != 0 && birthYear != 0 && birthMonth != 0 && birthDay != 0)
		return npCommerce2StartStartReg(reqId, country, language, birthYear, birthMonth, birthDay, usePsnEntity);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A6CC5E4A(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResult(5, reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_92DCC788(int reqId, int loginName, int password, int securityQuestion, int securityAnswer, int answerLength)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (securityAnswer != 0 && answerLength != 0)
		return npCommerce2StartSetCred(reqId, loginName, password, securityQuestion, securityAnswer, answerLength);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7DB5D84A(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartSetLid(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0CA0B23F(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_F4DD3FD8(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqUpdPass(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2FC09E2B(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_9C1C168D(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqVerifyAccountPass(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_8E4CB649(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_8AA18E16(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqVerifyOid(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_528BF506(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartVerifyOid(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7B93B7A6(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_6E0F1699(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSetOid(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_BAB8A533(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartVerifyOid(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E89CF937(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_27E08EFA(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetName(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A4C52416(int reqId, int newPassword, int currentPassword)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (newPassword != 0)
		return npCommerce2StartUpdPass(reqId, newPassword, currentPassword, SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_513940B4(int reqId, int newPassword, int currentPassword, int ignored)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (newPassword != 0)
		return npCommerce2StartUpdPass(reqId, newPassword, 0, ignored);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_68CF4B6B(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetName(reqId);
}

int SceNpCommerce2_DDB75C18(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_53235A9F(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_8101461E(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_3DF0BC8F(const NpCommerce2Item *result, NpCommerce2TextsRecord *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextsRecord0x67(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_693EAE89(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSetName(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E6BB6285(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_4E4A2898(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSetResAddr(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E16A3E4F(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_65743DF2(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSetRrn(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E13EBC17(int reqId, int koreanId1, int koreanId2)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (koreanId1 != 0 && koreanId2 != 0)
		return npCommerce2StartSetRrn(reqId, koreanId1, koreanId2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_39E7EB72(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_AC9457D4(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetOptIn(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_8EDA59C2(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetOptIn(reqId);
}

int SceNpCommerce2_BD0555F8(int reqId, int firstName, int firstNameLength, int lastName, int lastNameLength, int firstNameAscii, int lastNameAscii, int sex)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (firstName != 0 && firstNameLength != 0 && lastName != 0 && lastNameLength != 0)
		return npCommerce2StartSetName(reqId, firstName, firstNameLength, lastName, lastNameLength, firstNameAscii, lastNameAscii, sex);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D4D3D6D2(int reqId, const int *address)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (address == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	if (address[14] != 0)
		return npCommerce2StartSetResAddr(reqId, address);
	return NP_COMMERCE2_ERROR_NO_TARGET;
}

int SceNpCommerce2_9E1F6D58(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_F762E758(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_8101478E(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_447274CD(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x68(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_1729CBC6(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSetOptIn(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_81C509DA(int reqId, int scexOptIn, int affiliatesOptIn)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartSetOptIn(reqId, scexOptIn, affiliatesOptIn);
}

int SceNpCommerce2_BC05DE41(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_DACD1180(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqAuthMaster(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_EB8775F5(int reqId, int loginName, int password)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (loginName != 0 && password != 0)
		return npCommerce2StartAuthMaster(reqId, loginName, password);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2D3073AF(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_EA4A4CAE(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetBillInfo(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_486D6DE3(NpCommerce2CountsTextsResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitCountsTextsResult(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_17DF6D62(int result, int index, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCountedText0x37_81014A92(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5E7B03D8(const NpCommerce2Item *result, int index, NpCommerce2TextValueItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x39_81014A9A(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_85587466(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_1CC9B661(int reqId, int paymentType, int ignored)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetPay(reqId, 0, ignored);
}

int SceNpCommerce2_AEB340A6(int result, int record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x30_81014AA2(result, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5402711A(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSetSubCtrl(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_10B76A6F(int reqId, int subLoginName, int contentRating, int chatControl, int spendingLimitFlag, int spendingLimit)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (subLoginName != 0)
		return npCommerce2StartSetSubCtrl(reqId, subLoginName, contentRating, chatControl, spendingLimitFlag, spendingLimit);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_6632CE20(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_9A24EB17(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqResetSubPass(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4FB61A81(int reqId, int subLoginName, int password)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (subLoginName != 0 && password != 0)
		return npCommerce2StartResetSubPass(reqId, subLoginName, password);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_92DF40CC(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_2EBD25FF(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetWalOpt(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_1BA1F399(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetWalOpt(reqId);
}

int SceNpCommerce2_6A717339(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_42A33732(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_81014AAA(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C9183FC5(const NpCommerce2Item *result, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadFlagsItem0x69(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_48171860(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSetWalOpt(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_CD382E48(int reqId, int autoDeposit, int commercePassword)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartSetWalOpt(reqId, autoDeposit, commercePassword);
}

int SceNpCommerce2_CD123380(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_E0B222F3(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSubmitReg(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_527C3D90(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartSubmitReg(reqId);
}

int SceNpCommerce2_2AA6C91E(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_05002E87(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_81014BCE(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E829D968(const NpCommerce2Item *result, NpCommerce2ValuesItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValuesItem0x5e(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B75D54D3(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqAuthenticate(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_115DF6B1(NpCommerce2CountsResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitCountsResult0x16(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B37493FA(const NpCommerce2Item *result, NpCommerce2ValuesItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValuesItem0x5e(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C46EB548(const NpCommerce2Item *result, NpCommerce2ValueRecord *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValueRecord0x5f(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_AED6006D(int result, int index, int entry)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && entry != 0)
		return npCommerce2ReadEntry0x16_81014D62(result, index, entry);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5EE39E3F(const NpCommerce2Item *result, int index, NpCommerce2FlagsItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadFlagsItem0x64(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_26602DA1(const NpCommerce2Item *result, int index, SceUInt32 *value)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && value != 0)
		return npCommerce2ReadValue0x58At(result, index, value);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_FE0EB375(int reqId, int useExplicitCreds, const char *username, const char *password, int usePsnEntity)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (useExplicitCreds != 1 || (username != 0 && password != 0))
		return npCommerce2StartAuthenticate(reqId, useExplicitCreds, username, password, usePsnEntity);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4A36892A(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResult(4, reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_2AF9CC74(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqRemPay(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B38AB217(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartClearCart(reqId, SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED);
}

int SceNpCommerce2_C07A3248(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_A9DFEF68(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetTranHist(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_1DE3D522(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_A5ADC2A6(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x6b(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B882FC31(const NpCommerce2Item *result, int index, NpCommerce2DatedItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadDatedItem0x6b(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F1E443C9(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetTranDetail(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_8BB68957(SceUInt32 reqId, int unused, int transactionIdHigh, int transactionIdLow)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetTranDetail(reqId, SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED, transactionIdHigh, transactionIdLow);
}

int SceNpCommerce2_3EFF3363(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_E9C58817(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_810151B8(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_43B04705(const NpCommerce2Item *result, NpCommerce2DatedItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadDatedItem0x70(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E3E40B5E(const NpCommerce2Item *result, int index, NpCommerce2DatedPair *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadDatedPair0x6f(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4ABFA125(const NpCommerce2Item *result, int index, NpCommerce2NegatedItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadNegatedItem0x6d(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_6ABA5313(const NpCommerce2Item *result, NpCommerce2TextValuesItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextValuesItem(result, item, 2);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C3F5383C(int reqId, int hasLoginName, const char *loginName, int fromYear, int fromMonth, int fromDay, int toYear, int toMonth, int toDay, int timezone)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if ((hasLoginName != 1 || loginName != 0) && fromYear != 0 && fromMonth != 0 && fromDay != 0 && toYear != 0 && toMonth != 0 && toDay != 0)
		return npCommerce2StartGetTranHist(reqId, hasLoginName, loginName, fromYear, fromMonth, fromDay, toYear, toMonth, toDay, timezone);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_03B6777B(const NpCommerce2Item *result, NpCommerce2TextValuesItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextValuesItem(result, item, 3);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4A315A31(const NpCommerce2Item *result, NpCommerce2Detail *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailOf0x4b(result, detail);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_398B0940(const NpCommerce2Item *result, NpCommerce2Detail0x91 *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailOf0x91(result, detail);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_ED1A7FD1(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetSrvs(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_25A32361(int reqId, int startPosition, int maxCount)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetSrvs(reqId, startPosition, maxCount);
}

int SceNpCommerce2_6C0B2508(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_91979E62(NpCommerce2SmallTableResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTableResult0x71(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_50F7E2CD(const NpCommerce2Item *result, int index, NpCommerce2DatedRow *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTableRowDated0x71(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_42DB888A(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetSrvDetail(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_5DEC2B36(int reqId, int serviceId, int startPosition, int maxCount)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (serviceId != 0)
		return npCommerce2StartGetSrvDetail(reqId, serviceId, startPosition, maxCount);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F9DE9564(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_A8459628(NpCommerce2SmallTableResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTableResult0x72(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_57A54D3C(const NpCommerce2Item *result, int index, NpCommerce2DatesRow *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTableRowDates0x72(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_12A3F4BA(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_6F3A7FEF(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetSubscr(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D9A80442(int reqId, int serviceId, int startPosition, int maxCount)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (serviceId != 0)
		return npCommerce2StartGetSubscr(reqId, serviceId, startPosition, maxCount);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_03A27E16(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_4DAE27BE(NpCommerce2SmallTableResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTableResult0x73(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D8E5E2DA(const NpCommerce2Item *result, int index, NpCommerce2DatesRow3 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTableRowDates0x73(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E46F89EA(const NpCommerce2Item *result, int index, NpCommerce2ThreeValuesText *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextValuesItem0x7b(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_429EA2AF(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0BF3C1C4(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqChangeSubscr(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B7434181(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartChangeSubscr(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F9C7F5F5(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_907BC19E(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqCancelSubscr(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0E7B2BCD(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartCancelSubscr(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A609C808(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_FB35C43D(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetCnslAct(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7B4888F0(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetCnslAct(reqId);
}

int SceNpCommerce2_86E0D693(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_1599647E(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x74(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E77A9E8B(const NpCommerce2Item *result, int index, NpCommerce2KindItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadKindItem0x74(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_76DA0D80(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqAcptEula(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F40D2B1E(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_E1C27906(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqVerifyDob(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F0E90E02(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_8101652E(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_DFC84F4F(const NpCommerce2Item *result, NpCommerce2ValueTextItem2 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextRecord0x61(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_DB8BA72E(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqVerifySecAns(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4121F2A1(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_E53BD365(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_810165F0(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_791774B7(const NpCommerce2Item *result, NpCommerce2ValuesItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValuesItem0x5e(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F50D7BE4(int reqId, int language)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (language != 0)
		return npCommerce2StartSetAccountLang(reqId, language);
	return npCommerce2StartClearCart(reqId, 0);
}

int SceNpCommerce2_1B229032(int reqId, const char *loginName, int birthYear, int birthMonth, int birthDay)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (loginName != 0 && birthYear != 0 && birthMonth != 0 && birthDay != 0)
		return npCommerce2StartVerifyDob(reqId, loginName, birthYear, birthMonth, birthDay);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2A22BEAF(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResult(7, reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_922382C1(int reqId, int securityQuestion, int securityAnswer, int answerLength)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (securityAnswer != 0 && answerLength != 0)
		return npCommerce2StartVerifySecAns(reqId, securityQuestion, securityAnswer, answerLength);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9FEE1E0E(const NpCommerce2Item *result, NpCommerce2ValueRecord *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValueRecord0x5f(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4615377F(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSendPassResetMail(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_536DA1DA(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartResetPass(reqId, SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED);
}

int SceNpCommerce2_2AD3766D(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_4C5EA07A(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqVerifyMasterBill(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4719EB55(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_07C16199(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetEpw(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D35F548B(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetEpw(reqId);
}

int SceNpCommerce2_B7387C96(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_5953F48D(NpCommerce2TextResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTextResult0x76(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9FD5705B(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSendEmailVer(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B7552026(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartSendEmailVer(ctxId, (const char *)reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4D00AA32(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqCrGuestSess(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_8B99ED11(int reqId, const int *address, int save)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (address == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	if (address[14] != 0)
		return npCommerce2StartVerifyMasterBill(reqId, address, save);
	return NP_COMMERCE2_ERROR_NO_TARGET;
}

int SceNpCommerce2_FFFC0101(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResult(12, reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_901E6455(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqResetPass(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D494B4CE(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_577F8BF3(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetMasterBill(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_94AA1BFB(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_23C047F1(NpCommerce2CountsTextsResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitCountsTextsResult_8101670C(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0FA01B8E(int result, int index, int item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadCountedText0x37_810168FC(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_16FE6A6E(const NpCommerce2Item *result, int index, NpCommerce2TextValueItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x39_81016904(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4B49C464(int result, int record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x30_8101690C(result, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4D7B5ACE(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSendConsentMail(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_917646A1(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartResetPass(reqId, SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED);
}

int SceNpCommerce2_C3765C32(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_34194245(int reqId, const char *country, const char *language, int birthYear, int birthMonth, int birthDay)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (country != 0 && language != 0 && birthYear != 0 && birthMonth != 0 && birthDay != 0)
		return npCommerce2StartCrGuestSess(reqId, country, language, birthYear, birthMonth, birthDay);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4329A980(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResult(3, reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_08E8D89D(int reqId, int newPassword, int currentPassword, int ignored)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (newPassword != 0)
		return npCommerce2StartUpdPass(reqId, newPassword, 0, ignored);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D160F700(int reqId, int paymentType, int ignored)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetPay(reqId, 0, ignored);
}

int SceNpCommerce2_0C33B954(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetMasterResAddr(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_B9BC6885(SceUInt32 reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartGetBill(reqId);
}

int SceNpCommerce2_A222BBDC(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_BFC26DA2(NpCommerce2Texts6Result *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTextsResult0x4f_81013A32(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetProductInfoListCreateReq(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetProdList(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_797BC431(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_DAE82F31(const NpCommerce2Item *result, int index, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadItem0x28Partial(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_3625C8E7(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0507F960(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetProductInfoListGetResult(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (bufLen >= SCE_NP_COMMERCE2_RECV_BUF_SIZE)
		return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
	return SCE_NP_COMMERCE2_ERROR_INSUFFICIENT_BUF_SIZE;
}

int sceNpCommerce2GetProductInfoListStart(SceUInt32 reqId, const char *productIds[],
					  SceUInt32 productNum)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (productIds == NULL || productNum == 0 || productNum > SCE_NP_COMMERCE2_GETPRODLIST_MAX_COUNT)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;

	SceNpCommerce2_FF13E2C3("NpCommerce2 GetProductInfoList", productIds, productNum);
	return npCommerce2StartGetProdList(reqId, productIds, productNum);
}

int SceNpCommerce2_B27F7BA1(int reqId, const char **productIds, int productCount)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (productIds != NULL && productCount != 0)
		return npCommerce2StartGetProdList(reqId, productIds, productCount);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2InitGetProductInfoListResult(SceNpCommerce2GetProductInfoListResult *result,
					       void *buf, SceSize bufLen)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != NULL && buf != NULL && bufLen != 0)
		return npCommerce2InitCountResult0x28((NpCommerce2CountResult28 *)result, buf, bufLen);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetGameProductInfoFromGetProductInfoListResult(
	const SceNpCommerce2GetProductInfoListResult *result, SceUInt32 idx,
	SceNpCommerce2GameProductInfo *gameProductInfo)
{
	char entry[96];
	int ret;

	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;

	ret = SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	if (result != NULL)
		ret = npCommerce2ReadItem0x28Partial((const NpCommerce2Item *)result, idx, (NpCommerce2Item *)entry);
	if (ret >= 0) {
		if (g_initialized != 0) {
			ret = SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
			if (gameProductInfo != NULL)
				ret = npCommerce2GetGameProductInfoOfItem((const NpCommerce2Item *)entry, gameProductInfo);
		} else {
			ret = SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
		}
	}
	return ret;
}

int SceNpCommerce2_7FECE927(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x3e(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_8A804C00(const NpCommerce2Item *result, int index, NpCommerce2RewardItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadRewardItem0x80(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_935C25D1(const NpCommerce2Item *result, NpCommerce2Detail0x91 *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailOf0x91(result, detail);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D7ED457F(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x3e(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9A095860(const NpCommerce2Item *result, NpCommerce2SkuDetailLong *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadSkuDetailLong(result, item, 3);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_AC59EBB3(const NpCommerce2Item *result, NpCommerce2PackageItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadPackageItem(result, item, 3);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_838F1DAB(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x23(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2C3EF0F5(const NpCommerce2Item *result, int index, NpCommerce2TextItem2 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x24(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_938D7819(const NpCommerce2Item *result, int index, NpCommerce2TextItem3 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x25(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_3E8B077C(const NpCommerce2Item *result, NpCommerce2Detail0x91 *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailOf0x91(result, detail);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E5E79E63(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x3e(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_EA3FF0FC(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x11(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_C51EA536(const NpCommerce2Item *result, int index, NpCommerce2OfferItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadOfferItem(result, index, item, 3);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_EFEA25A3(const NpCommerce2Item *result, NpCommerce2SkuItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadSkuItem(result, item, 3);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F520899E(const NpCommerce2Item *item, int index, SceNpCommerce2ContentRatingInfo *info)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (item != 0 && info != 0)
		return npCommerce2GetContentRatingInfoAt(item, index, info);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_A62BBCE3(const NpCommerce2Item *result, NpCommerce2Detail0x91 *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailOf0x91(result, detail);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_58BFD97B(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x11(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2EB4B433(const NpCommerce2Item *item, int index, SceNpCommerce2ContentRatingInfo *info)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (item != 0 && info != 0)
		return npCommerce2GetContentRatingInfoAtOfProduct(item, index, info);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_1D9934A3(const NpCommerce2Item *result, int index, NpCommerce2SkuListItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadSkuListItem(result, index, item, 3);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_0D9666D8(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x23(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_42799B8B(const NpCommerce2Item *result, NpCommerce2Detail0x91 *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailOf0x91(result, detail);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7575795A(const NpCommerce2Item *result, int index, NpCommerce2TextItem2 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x24(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_60137ABB(const NpCommerce2Item *result, int index, NpCommerce2TextItem3 *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTextItem0x25(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_D0B44018(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x11(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_22490B90(const NpCommerce2Item *result, NpCommerce2ProductItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadProductItem(result, item, 3);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_CAA91CCE(const NpCommerce2Item *result, NpCommerce2ProductItemLong *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != NULL)
		return npCommerce2ReadProductItemLong(result, item, 3);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_947A58B6(const NpCommerce2Item *result, void *detail)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && detail != 0)
		return npCommerce2ReadDetailRecord(result, detail, 3);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2CCC62DD(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqRecomProds(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4ABA502B(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_4075B119(int reqId, int productIds, int productCount, int startPosition, SceUInt32 maxCount, SceUInt32 recommendationType)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (recommendationType > 1) {
		if (recommendationType <= 2) {
			if (maxCount > 60)
				return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
			return npCommerce2StartRecomProds(reqId, productIds, productCount, startPosition, maxCount, recommendationType);
		}
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	}
	if (recommendationType == 0)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	if (productIds == 0 || productCount == 0 || maxCount > 60)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	return npCommerce2StartRecomProds(reqId, productIds, productCount, startPosition, maxCount, recommendationType);
}

int SceNpCommerce2_39AE7F83(NpCommerce2TableTextResult *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitTableTextResult0x28(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_28B9A03A(const NpCommerce2Item *result, int index, NpCommerce2Item *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadTableRowItem0x28(result, index, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_F88D6E68(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqVerifyBill(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_9F34247B(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartVerifyBill(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_94B068D1(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_50E50CFB(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitBareResult_81016B50(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_EC0BD12F(const NpCommerce2Item *result, NpCommerce2ValuesItem *item)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && item != 0)
		return npCommerce2ReadValuesItem0x5e(result, item);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_FDB807AC(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqGetProdIds(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2E9BE5D6(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_AA0D88AE(NpCommerce2Item *result, const char *data, int size)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && data != NULL && size != 0)
		return npCommerce2InitResult0x38(result, data, size);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_58587046(const NpCommerce2Item *result, int index, const char **record)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (result != 0 && record != 0)
		return npCommerce2ReadRecord0x38(result, index, record);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_E324B61B(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqSetAccountLang(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_AFD1BEE5(int ctxId, int reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartSetAccountLang(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_12467D66(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_397F839E(int reqId, int contentId, int fileId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if ((contentId | fileId) != 0)
		return npCommerce2StartGetProdIds(reqId, contentId, fileId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_2511F962(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqCancelOrder(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_7A8CA2C5(SceUInt32 reqId, int unused, SceUInt64 transactionId, SceUInt64 orderItemId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2StartCancelOrder(reqId, unused, transactionId, orderItemId);
}

int SceNpCommerce2_4C69865E(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_24257016(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2CreateReqCheckAccountEula(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_518197E0(int ctxId, int reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2StartSetAccountLang(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_4C1B2B7B(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetResultData(reqId, buf, bufLen, fillSize);
}

int SceNpCommerce2_2C6028A0(SceUInt32 ctxId, SceUInt32 *reqId)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (reqId != NULL)
		return npCommerce2GetOnlineIdOfContext(ctxId, reqId);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_71ADF5A6(int ctxId, SceUInt32 *value)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	return npCommerce2GetNativeBuildVersion(ctxId, value);
}

int SceNpCommerce2_2F0645A6(int ctxId, int targetId, void *buf, int bufLen, SceSize *fillSize)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (buf != 0 && bufLen != 0)
		return npCommerce2CopyResponse(ctxId, targetId, buf, bufLen, fillSize);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int SceNpCommerce2_8ECAE666(int ctxId, SceUInt32 mode)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (mode != 0 && mode < 9)
		return npCommerce2SetMode(ctxId, mode);
	return NP_COMMERCE2_ERROR_INVALID_TARGET_TYPE;
}

int SceNpCommerce2_60187EF1(int kind, const char *text, SceUInt32 *flags)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (text == NULL || flags == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	*flags = 0;
	return npCommerce2CheckInput(kind, text, flags);
}

/* the SKU ID's text ends at its third part: cuts off what follows the second '-' */
int SceNpCommerce2_884BF45A(char *skuId)
{
	char *p;
	int ret = 0;
	SceUInt32 i;

	if (skuId == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_SKUID;
	for (i = 0; i < 2; i++) {
		p = sceClibStrchr(skuId, '-');
		if (p == NULL)
			return SCE_NP_COMMERCE2_ERROR_INVALID_SKUID;
		skuId = p + 1;
	}
	p = sceClibStrchr(skuId, '-');
	if (p != NULL)
		*p = '\0';
	return ret;
}

/* copies the SKU ID's first two parts, up to the next '-' or the end, to buf */
int SceNpCommerce2_9FBF9536(char *skuId, void *buf, SceSize bufLen)
{
	const char *start = skuId;
	char *p;
	int ret = 0;
	SceUInt32 i;
	SceSize length;

	if (skuId == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_SKUID;
	for (i = 0; i < 2; i++) {
		p = sceClibStrchr(skuId, '-');
		if (p == NULL)
			return SCE_NP_COMMERCE2_ERROR_INVALID_SKUID;
		skuId = p + 1;
	}
	p = sceClibStrchr(skuId, '-');
	if (p == NULL)
		p = (char *)start + sceClibStrnlen(start, SCE_NP_COMMERCE2_SKU_ID_LEN);
	length = p - start;
	if (length >= bufLen)
		return NP_COMMERCE2_ERROR_BUF_TOO_SMALL;
	sceClibMemcpy_safe(buf, start, length);
	((char *)buf)[length] = '\0';
	return ret;
}

/* the length of the SKU ID's first two parts, with the '-' between */
int SceNpCommerce2_87A71049(const char *skuId)
{
	const char *start = skuId;
	const char *p;
	SceUInt32 i;

	if (skuId == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	for (i = 0; i < 2; i++) {
		p = sceClibStrchr(skuId, '-');
		if (p == NULL)
			return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
		skuId = p + 1;
	}
	return skuId - start - 1;
}

/* the UTF-16 text cut down to ASCII; *flags gets 0x80 when a character did not fit 7 bits */
int SceNpCommerce2_34CDA223(int kind, const SceUInt16 *input, int *flags)
{
	char text[256];
	char *dst;
	const SceUInt16 *src;
	int bits;
	SceUInt32 c;
	SceUInt32 n;

	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (input == NULL || flags == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;

	bits = 0;
	c = *input;
	dst = text;
	*flags = 0;
	n = 0;
	src = input;
	for (;;) {
		if (c == 0)
			break;
		if (n >= 0x100)
			break;
		if (c > 0x7F) {
			bits |= 0x80;
			*flags = bits;
		}
		*dst++ = c;
		c = src[1];
		src++;
		n++;
	}
	if (n == 0x100)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
	text[n] = '\0';
	return npCommerce2CheckInput(kind, text, (SceUInt32 *)flags);
}

/* the title ID's store label of the content's category (1 to 5), its SKU ID's prefix */
/* (titleId and serviceId are only checked for NULL; their names are ours) */
int SceNpCommerce2_9B444B7C(int titleId, int serviceId, const int *contentInfo, char *dst, SceSize dstSize)
{
	const char *label = NULL;
	int ret;
	SceSize length;

	if (titleId == 0 || serviceId == 0 || contentInfo == 0 || dst == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;

	ret = 0;
	switch (contentInfo[34]) {
	case 1:
		label = "IP9101-NPIA90005";
		break;
	case 2:
		label = "IP9102-NPIA90006";
		break;
	case 3:
		label = "IP9103-NPIA90007";
		break;
	case 4:
		label = "IP9104-NPIA90008";
		break;
	case 5:
		label = "IP9105-NPIA90009";
		break;
	default:
		ret = SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
		break;
	}
	if (ret >= 0) {
		length = sceClibStrnlen(label, SCE_NP_COMMERCE2_SKU_ID_LEN);
		if (dstSize > sceClibStrnlen("_01--STORE", SCE_NP_COMMERCE2_SKU_ID_LEN) + length)
			sceClibSnprintf(dst, dstSize, "%s%s", label, "_01--STORE");
		else
			return NP_COMMERCE2_ERROR_BUF_TOO_SMALL;
	}
	return ret;
}

/* tells whether the ID is a content of the "IP910n-NPIA9000x_" form (n 1-5, x 5-9) */
int SceNpCommerce2_BC44F7F9(const char *id, int *isStoreContent)
{
	const char *p;
	const char *q;
	SceSize length;
	int c;
	int ret = 0;

	if (id == NULL || isStoreContent == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;

	length = sceClibStrnlen(id, SCE_NP_COMMERCE2_SKU_ID_LEN);
	if (length >= sceClibStrnlen("-NPIA9000", SCE_NP_COMMERCE2_SKU_ID_LEN) +
	    sceClibStrnlen("IP910", SCE_NP_COMMERCE2_SKU_ID_LEN) + 4) {
		if (sceClibStrncmp("IP910", id, sceClibStrnlen("IP910", SCE_NP_COMMERCE2_SKU_ID_LEN)) != 0) {
			*isStoreContent = 0;
		} else {
			p = id + sceClibStrnlen("IP910", SCE_NP_COMMERCE2_SKU_ID_LEN);
			c = *p;
			if (c >= '1' && c <= '5') {
				q = p + 1;
				if (sceClibStrncmp("-NPIA9000", q,
						   sceClibStrnlen("-NPIA9000", SCE_NP_COMMERCE2_SKU_ID_LEN)) != 0) {
					*isStoreContent = 0;
				} else {
					length = sceClibStrnlen("-NPIA9000", SCE_NP_COMMERCE2_SKU_ID_LEN);
					c = p[length + 1];
					q += length;
					*isStoreContent = c >= '5' && c <= '9' && q[1] == '_';
				}
			} else {
				*isStoreContent = 0;
			}
		}
	} else {
		*isStoreContent = 0;
	}
	return ret;
}

/* tells whether the ID is a content of the "IP9100-NPIA0900n_00-CC" form (n 2-6) */
int SceNpCommerce2_043F86FF(const char *id, int *isStoreContent)
{
	const char *p;
	SceSize length;
	int c;
	int ret = 0;

	if (id == NULL || isStoreContent == NULL)
		return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;

	length = sceClibStrnlen(id, SCE_NP_COMMERCE2_SKU_ID_LEN);
	if (length >= sceClibStrnlen("_00-CC", SCE_NP_COMMERCE2_SKU_ID_LEN) +
	    sceClibStrnlen("IP9100-NPIA0900", SCE_NP_COMMERCE2_SKU_ID_LEN) + 1) {
		if (sceClibStrncmp("IP9100-NPIA0900", id,
				   sceClibStrnlen("IP9100-NPIA0900", SCE_NP_COMMERCE2_SKU_ID_LEN)) != 0) {
			*isStoreContent = 0;
		} else {
			p = id + sceClibStrnlen("IP9100-NPIA0900", SCE_NP_COMMERCE2_SKU_ID_LEN);
			c = *p;
			if (c >= '2' && c <= '6') {
				p++;
				if (sceClibStrncmp("_00-CC", p,
						   sceClibStrnlen("_00-CC", SCE_NP_COMMERCE2_SKU_ID_LEN)) != 0) {
					*isStoreContent = 0;
				} else {
					sceClibStrnlen("_00-CC", SCE_NP_COMMERCE2_SKU_ID_LEN);
					*isStoreContent = 1;
				}
			} else {
				*isStoreContent = 0;
			}
		}
	} else {
		*isStoreContent = 0;
	}
	return ret;
}

int sceNpCommerce2GetShortfallOfLibsslPool(SceUInt32 ctxId, SceInt32 *shortfall)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (shortfall != NULL)
		return npCommerce2GetSslShortfall(ctxId, shortfall);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

int sceNpCommerce2GetShortfallOfLibhttpPool(SceUInt32 ctxId, SceInt32 *shortfall)
{
	if (g_initialized == 0)
		return SCE_NP_COMMERCE2_ERROR_NOT_INITIALIZED;
	if (shortfall != NULL)
		return npCommerce2GetHttpShortfall(ctxId, shortfall);
	return SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;
}

/* the library's start: the shell events and the object table, and in the test
 * environment the placeholder texts the products carry */
int npCommerce2Initialize(const char *environment, int npCommonValue, int environmentType)
{
	int ret;

	if (g_initialized != 0)
		return SCE_NP_COMMERCE2_ERROR_ALREADY_INITIALIZED;

	ret = npCommerce2InitShellEvents();
	if (ret >= 0) {
		ret = npCommerce2InitTable(environment, npCommonValue, environmentType);
		if (ret >= 0) {
#if FW_DEVKIT
			if (npCommerce2GetEnvironment() == 1) {
				sceClibMemset(g_shortText, 'Z', 0x39);
				g_shortText[0x38] = '\0';
				sceClibMemset(g_longText, 'Z', 0xFA1);
				sceClibMemcpy_safe(&g_longText[0xF99], "----END", 8);
			}
#endif
			g_initialized = 1;
			return 0;
		}
	}
	return ret;
}

int npCommerce2Finalize(void)
{
	int ret;

	if (g_initialized != 0) {
		ret = npCommerce2TermTable();
		npCommerce2TermShellEvents(ret);
		g_initialized = 0;
	}
	return 0;
}
