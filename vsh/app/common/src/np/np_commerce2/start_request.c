/*
 * SceNpCommerce2: the request starters. Each takes the context and the request of an ID,
 * checks that the request may run, renews the connection when it is a second old, and hands
 * the request to its operation's sender. Only the sender and the arguments after the request ID
 * differ between them.
 */

#include "np_commerce2_internal.h"

/* whether the shell the context talks to is still the one it was linked to */
static int npCommerce2CheckShell(NpCommerce2Context *ctx)
{
	int linked = 0;
	int ret;

	if (ctx->shellSlot == 0)
		return 0;
	ret = npCommerce2ShellOp03(ctx->shellSlot, &linked);
	if (ret < 0)
		return 0;
	if (linked != ctx->shellCounter) {
		ctx->text[0] = '\0';
		ret = NP_COMMERCE2_ERROR_SHELL_CHANGED;
	}
	return ret;
}

/* renews the connection once it has been idle for a second */
static void npCommerce2RenewIdleConnection(NpCommerce2Context *ctx)
{
	SceUInt64 now;

	if (npCommerce2GetSystemTime(&now) >= 0 && now - ctx->lastRequestTime >= 10000000)
		npCommerce2RenewConnection(ctx->httpTemplate, &ctx->httpConnection, 10000000);
}

/* one request starter */
#define NP_COMMERCE2_ARGS(...)	, __VA_ARGS__
#define NP_COMMERCE2_NO_ARGS
#define NP_COMMERCE2_UNPAREN(...)	__VA_ARGS__
#define NP_COMMERCE2_START_REQUEST_X(name, send, firstArg, precond, shellCheck, locals, pre, mid, extra, after)	\
{												\
	SceKernelLwMutexWork *lock = &g_tableLock;						\
	NpCommerce2Context *ctx = NULL;								\
	NpCommerce2Request *req = NULL;								\
	locals											\
	int ret;										\
												\
	ret = npCommerce2GetContext(lock, reqId >> 16, &ctx, 1);			\
	if (ret >= 0) {										\
		ret = npCommerce2GetRequest(lock, reqId, &req);				\
		if (ret >= 0) {									\
			pre;									\
			if (ret >= 0) {								\
				if (!(precond)) {						\
					ret = SCE_NP_COMMERCE2_ERROR_INVALID_ARGUMENT;		\
				} else {							\
					ret = npCommerce2CheckRequest(ctx, req);		\
					if (ret >= 0) {						\
						mid;						\
						if (ret >= 0 && (shellCheck))			\
							ret = npCommerce2CheckShell(ctx);	\
						if (ret >= 0) {					\
							npCommerce2RenewIdleConnection(ctx);	\
							ret = send(firstArg, ctx->httpTemplate, &ctx->httpConnection, \
								   req->type, &req->httpRequest NP_COMMERCE2_UNPAREN extra); \
							if (ret >= 0)				\
								{ npCommerce2GetSystemTime(&ctx->lastRequestTime); after } \
						}						\
					}							\
				}								\
			}									\
		}										\
	}											\
	if (req != NULL) {									\
		if ((req->flags & NP_COMMERCE2_REQUEST_FLAG_ABORTED) != 0)			\
			ret = SCE_NP_COMMERCE2_ERROR_ABORTED;					\
		npCommerce2ReleaseRequest(lock, req);					\
	}											\
	if (ctx != NULL)									\
		npCommerce2ReleaseContext(lock, ctx);					\
	return ret;										\
}

#define NP_COMMERCE2_START_REQUEST_EX(name, send, firstArg, precond, shellCheck, extra, after)			\
	NP_COMMERCE2_START_REQUEST_X(name, send, firstArg, precond, shellCheck, , , , extra, after)

/* the common starter: the sender gets the context's mode */
#define NP_COMMERCE2_START_REQUEST(name, send, extra, after)					\
	NP_COMMERCE2_START_REQUEST_EX(name, send, ctx->mode, 1, 1, (extra), after)

int npCommerce2StartRemCart(SceUInt32 reqId, int skuId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartRemCart, npCommerce2SendRemCart, NP_COMMERCE2_ARGS(skuId), )

int npCommerce2StartClearCart(SceUInt32 reqId, int ignored)
NP_COMMERCE2_START_REQUEST(npCommerce2StartClearCart, npCommerce2SendClearCart, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartGetCart(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetCart, npCommerce2SendGetCart, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartPurPrev(SceUInt32 reqId, int password, int quickPurchase, int autoDeposit)
NP_COMMERCE2_START_REQUEST(npCommerce2StartPurPrev, npCommerce2SendPurPrev, NP_COMMERCE2_ARGS(password, quickPurchase, autoDeposit), )

int npCommerce2StartGetCC(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetCC, npCommerce2SendGetCC, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartGetProv(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetProv, npCommerce2SendGetProv, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartGetPay(SceUInt32 reqId, int paymentType, int ignored)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetPay, npCommerce2SendGetPay, NP_COMMERCE2_ARGS(paymentType), )

int npCommerce2StartGetBill(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetBill, npCommerce2SendGetBill, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartRegCC(SceUInt32 reqId, int address)
NP_COMMERCE2_START_REQUEST(npCommerce2StartRegCC, npCommerce2SendRegCC, NP_COMMERCE2_ARGS(address), )

int npCommerce2StartGetAddr(SceUInt32 reqId, int postalCode)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetAddr, npCommerce2SendGetAddr, NP_COMMERCE2_ARGS(postalCode), )

int npCommerce2StartGetWal(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetWal, npCommerce2SendGetWal, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartTopupCC(SceUInt32 reqId, int topupAmount)
NP_COMMERCE2_START_REQUEST(npCommerce2StartTopupCC, npCommerce2SendTopupCC, NP_COMMERCE2_ARGS(topupAmount), )

int npCommerce2StartTopEdyRes(SceUInt32 reqId, int edyReceiptId, int topupResult)
NP_COMMERCE2_START_REQUEST(npCommerce2StartTopEdyRes, npCommerce2SendTopEdyRes, NP_COMMERCE2_ARGS(edyReceiptId, topupResult), )

int npCommerce2StartEventLog(SceUInt32 reqId, int eventType, int id, int url)
NP_COMMERCE2_START_REQUEST(npCommerce2StartEventLog, npCommerce2SendEventLog, NP_COMMERCE2_ARGS(eventType, id, url), )

int npCommerce2StartGetSecQ(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetSecQ, npCommerce2SendGetSecQ, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartSetLid(SceUInt32 reqId, int loginName)
NP_COMMERCE2_START_REQUEST(npCommerce2StartSetLid, npCommerce2SendSetLid, NP_COMMERCE2_ARGS(loginName), )

int npCommerce2StartUpdPass(SceUInt32 reqId, int newPassword, int currentPassword, int ignored)
NP_COMMERCE2_START_REQUEST(npCommerce2StartUpdPass, npCommerce2SendUpdPass, NP_COMMERCE2_ARGS(newPassword, currentPassword), )

int npCommerce2StartVerifyOid(SceUInt32 reqId, int psHandle)
NP_COMMERCE2_START_REQUEST(npCommerce2StartVerifyOid, npCommerce2SendVerifyOid, NP_COMMERCE2_ARGS(psHandle), )

int npCommerce2StartGetName(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetName, npCommerce2SendGetName, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartSetResAddr(SceUInt32 reqId, int address)
NP_COMMERCE2_START_REQUEST(npCommerce2StartSetResAddr, npCommerce2SendSetResAddr, NP_COMMERCE2_ARGS(address), )

int npCommerce2StartSetRrn(SceUInt32 reqId, int koreanId1, int koreanId2)
NP_COMMERCE2_START_REQUEST(npCommerce2StartSetRrn, npCommerce2SendSetRrn, NP_COMMERCE2_ARGS(koreanId1, koreanId2), )

int npCommerce2StartGetOptIn(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetOptIn, npCommerce2SendGetOptIn, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartSetOptIn(SceUInt32 reqId, int scexOptIn, int affiliatesOptIn)
NP_COMMERCE2_START_REQUEST(npCommerce2StartSetOptIn, npCommerce2SendSetOptIn, NP_COMMERCE2_ARGS(scexOptIn, affiliatesOptIn), )

int npCommerce2StartAuthMaster(SceUInt32 reqId, int loginName, int password)
NP_COMMERCE2_START_REQUEST(npCommerce2StartAuthMaster, npCommerce2SendAuthMaster, NP_COMMERCE2_ARGS(loginName, password), )

int npCommerce2StartGetWalOpt(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetWalOpt, npCommerce2SendGetWalOpt, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartSetWalOpt(SceUInt32 reqId, int autoDeposit, int commercePassword)
NP_COMMERCE2_START_REQUEST(npCommerce2StartSetWalOpt, npCommerce2SendSetWalOpt, NP_COMMERCE2_ARGS(autoDeposit, commercePassword), )

int npCommerce2StartSubmitReg(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartSubmitReg, npCommerce2SendSubmitReg, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartGetTranDetail(SceUInt32 reqId, SceUInt64 transactionId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetTranDetail, npCommerce2SendGetTranDetail, NP_COMMERCE2_ARGS(transactionId), )

int npCommerce2StartGetSrvs(SceUInt32 reqId, int startPosition, int maxCount)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetSrvs, npCommerce2SendGetSrvs, NP_COMMERCE2_ARGS(startPosition, maxCount), )

int npCommerce2StartGetSrvDetail(SceUInt32 reqId, int serviceId, int startPosition, int maxCount)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetSrvDetail, npCommerce2SendGetSrvDetail, NP_COMMERCE2_ARGS(serviceId, startPosition, maxCount), )

int npCommerce2StartGetSubscr(SceUInt32 reqId, int serviceId, int startPosition, int maxCount)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetSubscr, npCommerce2SendGetSubscr, NP_COMMERCE2_ARGS(serviceId, startPosition, maxCount), )

int npCommerce2StartChangeSubscr(SceUInt32 reqId, int skuId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartChangeSubscr, npCommerce2SendRemCart, NP_COMMERCE2_ARGS(skuId), )

int npCommerce2StartCancelSubscr(SceUInt32 reqId, int skuId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartCancelSubscr, npCommerce2SendRemCart, NP_COMMERCE2_ARGS(skuId), )

int npCommerce2StartGetCnslAct(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetCnslAct, npCommerce2SendGetProv, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartVerifyMasterBill(SceUInt32 reqId, int address, int save)
NP_COMMERCE2_START_REQUEST(npCommerce2StartVerifyMasterBill, npCommerce2SendVerifyMasterBill, NP_COMMERCE2_ARGS(address, save), )

int npCommerce2StartGetEpw(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetEpw, npCommerce2SendGetEpw, NP_COMMERCE2_NO_ARGS, )

int npCommerce2StartResetPass(SceUInt32 reqId, int ignored)
NP_COMMERCE2_START_REQUEST(npCommerce2StartResetPass, npCommerce2SendResetPass, NP_COMMERCE2_NO_ARGS,
			   ctx->responseSize = 0;)

int npCommerce2StartGetProdList(SceUInt32 reqId, int productIds, int productCount)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetProdList, npCommerce2SendGetProdList, NP_COMMERCE2_ARGS(productIds, productCount), )

int npCommerce2StartVerifyBill(SceUInt32 reqId, int address)
NP_COMMERCE2_START_REQUEST(npCommerce2StartVerifyBill, npCommerce2SendVerifyBill, NP_COMMERCE2_ARGS(address), )

int npCommerce2StartGetProdIds(SceUInt32 reqId, int contentId, int fileId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetProdIds, npCommerce2SendGetProdIds, NP_COMMERCE2_ARGS(contentId, fileId), )

int npCommerce2StartSetAccountLang(SceUInt32 reqId, int language)
NP_COMMERCE2_START_REQUEST(npCommerce2StartSetAccountLang, npCommerce2SendSetAccountLang, NP_COMMERCE2_ARGS(language), )

/* starters of operations that carry their arguments on to the sender */
int npCommerce2StartGetCat(SceUInt32 reqId, int categoryId, int rewardIds, int hasRewards, int startPosition, SceUInt32 maxCount)
NP_COMMERCE2_START_REQUEST_EX(npCommerce2StartGetCat, npCommerce2SendGetCat, ctx->mode,
			      ctx->kind != 0 || maxCount <= 0x3c, 1, (NP_COMMERCE2_ARGS(categoryId, rewardIds, hasRewards, startPosition, maxCount)), )

int npCommerce2StartGetProd(SceUInt32 reqId, int categoryId, int productId, int rewardIds, int hasRewards)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetProd, npCommerce2SendGetProd, NP_COMMERCE2_ARGS(categoryId, productId, rewardIds, hasRewards), )

int npCommerce2StartAddCart(SceUInt32 reqId, int skuIds, int skuCount, int rewardIds, int rewardCount)
NP_COMMERCE2_START_REQUEST(npCommerce2StartAddCart, npCommerce2SendAddCart, NP_COMMERCE2_ARGS(skuIds, skuCount, rewardIds, rewardCount), )

int npCommerce2StartGetDrm(SceUInt32 reqId, int skuIds, int skuCount, int serviceId, int rewardIds, int startPosition, int maxCount, int drmContentType, int autoDownload)
NP_COMMERCE2_START_REQUEST(npCommerce2StartGetDrm, npCommerce2SendGetDrm,
			   NP_COMMERCE2_ARGS(skuIds, skuCount, serviceId, rewardIds, startPosition, maxCount, drmContentType, autoDownload), )

int npCommerce2StartVchrRedPrev(SceUInt32 reqId, int voucherCode1, int voucherCode2, int voucherCode3, int autoDeposit)
NP_COMMERCE2_START_REQUEST(npCommerce2StartVchrRedPrev, npCommerce2SendVchrRedPrev, NP_COMMERCE2_ARGS(voucherCode1, voucherCode2, voucherCode3, autoDeposit), )

int npCommerce2StartSrchProd(SceUInt32 reqId, SceUInt32 mode, int startPosition, int maxCount, int entries, int count, int unused)
NP_COMMERCE2_START_REQUEST_EX(npCommerce2StartSrchProd, npCommerce2SendSrchProd, mode, 1, 1,
			      (NP_COMMERCE2_ARGS(startPosition, maxCount, entries, count, unused)), )

int npCommerce2StartSetCred(SceUInt32 reqId, int loginName, int password, int securityQuestion, int securityAnswer, int answerLength)
NP_COMMERCE2_START_REQUEST(npCommerce2StartSetCred, npCommerce2SendSetCred, NP_COMMERCE2_ARGS(loginName, password, securityQuestion, securityAnswer, answerLength), )

int npCommerce2StartSetName(SceUInt32 reqId, int firstName, int firstNameLength, int lastName, int lastNameLength, int firstNameAscii, int lastNameAscii, int sex)
NP_COMMERCE2_START_REQUEST(npCommerce2StartSetName, npCommerce2SendSetName,
			   NP_COMMERCE2_ARGS(firstName, firstNameLength, lastName, lastNameLength, firstNameAscii, lastNameAscii, sex), )

int npCommerce2StartSetSubCtrl(SceUInt32 reqId, int subLoginName, int contentRating, int chatControl, int spendingLimitFlag, int spendingLimit)
NP_COMMERCE2_START_REQUEST(npCommerce2StartSetSubCtrl, npCommerce2SendSetSubCtrl, NP_COMMERCE2_ARGS(subLoginName, contentRating, chatControl, spendingLimitFlag, spendingLimit), )

int npCommerce2StartResetSubPass(SceUInt32 reqId, int subLoginName, int password)
NP_COMMERCE2_START_REQUEST_EX(npCommerce2StartResetSubPass, npCommerce2SendResetSubPass, ctx->mode, 1, 0,
			      (NP_COMMERCE2_ARGS(subLoginName, password)), )

int npCommerce2StartRecomProds(SceUInt32 reqId, int productIds, int productCount, int startPosition, int maxCount, int recommendationType)
NP_COMMERCE2_START_REQUEST(npCommerce2StartRecomProds, npCommerce2SendRecomProds, NP_COMMERCE2_ARGS(productIds, productCount, startPosition, maxCount, recommendationType), )

int npCommerce2StartVerifySecAns(SceUInt32 reqId, int securityQuestion, int securityAnswer, int answerLength)
NP_COMMERCE2_START_REQUEST_EX(npCommerce2StartVerifySecAns, npCommerce2SendVerifySecAns, ctx->mode, 1, 0,
			      (NP_COMMERCE2_ARGS(securityQuestion, securityAnswer, answerLength)), )

int npCommerce2StartCancelOrder(SceUInt32 reqId, SceUInt64 transactionId, SceUInt64 orderItemId)
NP_COMMERCE2_START_REQUEST(npCommerce2StartCancelOrder, npCommerce2SendCancelOrder, NP_COMMERCE2_ARGS(transactionId, orderItemId), )

/* the starter of the session request: the shell's when the context talks to it, the store's otherwise */
int npCommerce2StartDelSess(SceUInt32 reqId)
{
	NpCommerce2Context *ctx = NULL;
	NpCommerce2Context *shellCtx;
	NpCommerce2Context *c;
	NpCommerce2Request *shellReq;
	int linked;
	NpCommerce2Context *plain;
	NpCommerce2Request *req;
	int ret;
	int r;

	ret = npCommerce2GetContext(&g_tableLock, reqId >> 16, &ctx, 1);
	if (ret >= 0) {
		if (ctx->shellSlot == 0) {
			plain = NULL;
			req = NULL;
			r = npCommerce2GetContext(&g_tableLock, reqId >> 16, &plain, 1);
			if (r >= 0) {
				r = npCommerce2GetRequest(&g_tableLock, reqId, &req);
				if (r >= 0) {
					r = npCommerce2CheckRequest(plain, req);
					if (r >= 0) {
						npCommerce2RenewIdleConnection(plain);
						r = npCommerce2SendDelSess(plain->mode, plain->httpTemplate, &plain->httpConnection,
									     req->type, &req->httpRequest);
						if (r >= 0) {
							npCommerce2GetSystemTime(&plain->lastRequestTime);
							plain->responseSize = 0;
						}
					}
				}
			}
			if (req != NULL) {
				if ((req->flags & NP_COMMERCE2_REQUEST_FLAG_ABORTED) != 0)
					r = SCE_NP_COMMERCE2_ERROR_ABORTED;
				npCommerce2ReleaseRequest(&g_tableLock, req);
			}
			if (plain != NULL)
				npCommerce2ReleaseContext(&g_tableLock, plain);
			ret = r;
		} else {
			shellCtx = NULL;
			shellReq = NULL;
			r = npCommerce2GetContext(&g_tableLock, reqId >> 16, &shellCtx, 1);
			if (r >= 0) {
				r = npCommerce2GetRequest(&g_tableLock, reqId, &shellReq);
				if (r >= 0) {
					c = shellCtx;
					linked = 0;
					if (c->shellSlot == 0) {
						r = 0;
					} else {
						r = npCommerce2ShellOp03(c->shellSlot, &linked);
						if (r < 0) {
							r = 0;
						} else if (linked != c->shellCounter) {
							c->text[0] = '\0';
							r = NP_COMMERCE2_ERROR_SHELL_CHANGED;
						}
					}
					if (r >= 0) {
						struct {
							SceUInt32 size;
							SceUInt32 shellSlot;
						} request;

						sceClibMemset(&request, 0, 8);
						request.size = 8;
						request.shellSlot = shellCtx->shellSlot;
						r = npCommerce2StartShellSlot_8101884A(shellReq->shellSlot, &request);
						if (r >= 0)
							shellCtx->responseSize = 0;
					}
				}
			}
			if (shellReq != NULL) {
				if ((shellReq->flags & NP_COMMERCE2_REQUEST_FLAG_ABORTED) != 0)
					r = SCE_NP_COMMERCE2_ERROR_ABORTED;
				npCommerce2ReleaseRequest(&g_tableLock, shellReq);
			}
			if (shellCtx != NULL)
				npCommerce2ReleaseContext(&g_tableLock, shellCtx);
			ret = r;
		}
	}
	if (ctx != NULL)
		npCommerce2ReleaseContext(&g_tableLock, ctx);
	return ret;
}

/* the starter of the request that names the API version the account needs */
int npCommerce2StartGetCountries(SceUInt32 reqId)
NP_COMMERCE2_START_REQUEST_X(npCommerce2StartGetCountries, npCommerce2SendGetCountries, ctx->mode, 1, 0,
			     int apiVersion;, , ret = npCommerce2GetApiVersion(ctx, &apiVersion),
			     (NP_COMMERCE2_ARGS(apiVersion)), )

/* the starter of the request that tells the account's name; without a name it asks the account */
int npCommerce2StartGetTranHist(SceUInt32 reqId, int hasLoginName, const char *loginName, int fromYear, int fromMonth, int fromDay, int toYear, int toMonth,
			      int toDay, int timezone)
NP_COMMERCE2_START_REQUEST_X(npCommerce2StartGetTranHist, npCommerce2SendGetTranHist, ctx->mode, 1, 1,
			     char npId[68]; const char *name;,
			     if (hasLoginName != 0) name = loginName; else { ret = npCommerce2GetNpId(ctx, npId, 0, 0); name = npId; },
			     ,
			     (NP_COMMERCE2_ARGS(name, fromYear, fromMonth, fromDay, toYear, toMonth, toDay, timezone)), )
