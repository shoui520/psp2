/*
 * SceNpCommerce2: the NP commerce client, a library of the PlayStation Store's web API.
 * Sony built it with SNC 3.57. No debug record names its files or functions: the exports'
 * names are the SDK's (np/np_commerce2.h) where it has one, the rest are the NID's; the
 * internal names are ours, taken from what the code does.
 */
#ifndef NP_COMMERCE2_INTERNAL_H
#define NP_COMMERCE2_INTERNAL_H

#include <stddef.h>
#include <fw.h>
#include <scetypes.h>
#include <kernel/error.h>
#include <kernel/libkernel.h>
#include <kernel/threadmgr.h>
#include <kernel/sysmem.h>
#include <libkernel/libkernel.h>
#include <libhttp.h>
#include <libssl.h>
#include <np/np_common.h>
#include <np/np_error.h>
#include <np/np_commerce2.h>
#include <np_common/np_common.h>

/* the libkernel mspace calls the tree has no header of yet */
typedef void *SceClibMspace;
extern void *sceClibMspaceMalloc(SceClibMspace mspace, SceSize size);
extern void sceClibMspaceFree(SceClibMspace mspace, void *ptr);
extern SceClibMspace sceClibMspaceCreate(void *base, SceSize size);
extern int sceClibMspaceDestroy(SceClibMspace mspace);

extern int sceHttpsEnableOptionPrivate(int id, SceUInt32 sslFlags);
extern int sceHttpsDisableOptionPrivate(int id, SceUInt32 sslFlags);

/* the imports SceNpCommerce2 takes from libraries the tree has no header of yet */
extern void SceNpManager_9554802B(const void *category, const void *tagName, const void *option);
extern int SceNpManager_B24FC028(int *value);
extern int SceNpManager_A775A452(void);
extern SceUInt32 SceLibKernel_9F793F84(void);
extern SceInt32 sceHttpSslIsCtxCreated(int tmplId, int *created);

#define NP_COMMERCE2_ERROR_NP_NOT_READY		-2141909134	/* 0x80550f72 */
#define NP_COMMERCE2_ERROR_SSL_MEMORY		-2141909135	/* 0x80550f71 */
#define NP_COMMERCE2_ERROR_HTTP_MEMORY		-2141909136	/* 0x80550f70 */

/* the request kinds the Start and GetResult exports of one operation come in */
#define NP_COMMERCE2_VERSION_1		0
#define NP_COMMERCE2_VERSION_2		1
#define NP_COMMERCE2_VERSION_3		2

/* the operations of the store API (the library's strings name them): the type of a request */
enum {
	NP_COMMERCE2_OP_CR_SESS = 1,
	NP_COMMERCE2_OP_DEL_SESS = 2,
	NP_COMMERCE2_OP_GET_CAT = 3,
	NP_COMMERCE2_OP_GET_PROD = 4,
	NP_COMMERCE2_OP_SRCH_PROD = 5,
	NP_COMMERCE2_OP_GET_WAL = 6,
	NP_COMMERCE2_OP_GET_DRM = 7,
	NP_COMMERCE2_OP_PUR_PREV = 8,
	NP_COMMERCE2_OP_PURCH = 9,
	NP_COMMERCE2_OP_GET_C_C = 10,
	NP_COMMERCE2_OP_TOPUP_C_C = 11,
	NP_COMMERCE2_OP_VCHR_RED_PREV = 12,
	NP_COMMERCE2_OP_VCHR_RED = 13,
	NP_COMMERCE2_OP_TOP_EDY = 14,
	NP_COMMERCE2_OP_TOP_EDY_RES = 15,
	NP_COMMERCE2_OP_ADD_CART = 16,
	NP_COMMERCE2_OP_REM_CART = 17,
	NP_COMMERCE2_OP_CLEAR_CART = 18,
	NP_COMMERCE2_OP_GET_CART = 19,
	NP_COMMERCE2_OP_GET_PROV = 20,
	NP_COMMERCE2_OP_GET_PAY = 21,
	NP_COMMERCE2_OP_GET_BILL = 22,
	NP_COMMERCE2_OP_REG_C_C = 23,
	NP_COMMERCE2_OP_GET_ADDR = 24,
	NP_COMMERCE2_OP_GET_RES_ADDR = 25,
	NP_COMMERCE2_OP_EVENT_LOG = 26,
	NP_COMMERCE2_OP_GET_COUNTRIES = 27,
	NP_COMMERCE2_OP_BIND_ACCOUNT = 28,
	NP_COMMERCE2_OP_START_REG = 29,
	NP_COMMERCE2_OP_GET_SEC_Q = 30,
	NP_COMMERCE2_OP_SET_CRED = 31,
	NP_COMMERCE2_OP_SET_LID = 32,
	NP_COMMERCE2_OP_UPD_PASS = 33,
	NP_COMMERCE2_OP_VERIFY_OID = 34,
	NP_COMMERCE2_OP_SET_OID = 35,
	NP_COMMERCE2_OP_GET_NAME = 36,
	NP_COMMERCE2_OP_SET_NAME = 37,
	NP_COMMERCE2_OP_SET_RES_ADDR = 38,
	NP_COMMERCE2_OP_SET_RRN = 39,
	NP_COMMERCE2_OP_GET_OPT_IN = 40,
	NP_COMMERCE2_OP_SET_OPT_IN = 41,
	NP_COMMERCE2_OP_AUTH_MASTER = 42,
	NP_COMMERCE2_OP_GET_BILL_INFO = 43,
	NP_COMMERCE2_OP_SET_SUB_CTRL = 44,
	NP_COMMERCE2_OP_RESET_SUB_PASS = 45,
	NP_COMMERCE2_OP_GET_WAL_OPT = 46,
	NP_COMMERCE2_OP_SET_WAL_OPT = 47,
	NP_COMMERCE2_OP_SUBMIT_REG = 48,
	NP_COMMERCE2_OP_AUTHENTICATE = 49,
	NP_COMMERCE2_OP_REM_PAY = 50,
	NP_COMMERCE2_OP_GET_TRAN_HIST = 51,
	NP_COMMERCE2_OP_GET_TRAN_DETAIL = 52,
	NP_COMMERCE2_OP_GET_SRVS = 53,
	NP_COMMERCE2_OP_GET_SRV_DETAIL = 54,
	NP_COMMERCE2_OP_GET_SUBSCR = 55,
	NP_COMMERCE2_OP_GET_SUBSCR_PLAN = 56,
	NP_COMMERCE2_OP_CHANGE_SUBSCR = 57,
	NP_COMMERCE2_OP_CANCEL_SUBSCR = 58,
	NP_COMMERCE2_OP_GET_CNSL_ACT = 59,
	NP_COMMERCE2_OP_ACPT_EULA = 60,
	NP_COMMERCE2_OP_VERIFY_DOB = 61,
	NP_COMMERCE2_OP_VERIFY_SEC_ANS = 62,
	NP_COMMERCE2_OP_SEND_PASS_RESET_MAIL = 63,
	NP_COMMERCE2_OP_VERIFY_MASTER_BILL = 64,
	NP_COMMERCE2_OP_GET_EPW = 65,
	NP_COMMERCE2_OP_CR_GUEST_SESS = 66,
	NP_COMMERCE2_OP_RESET_PASS = 67,
	NP_COMMERCE2_OP_GET_MASTER_BILL = 68,
	NP_COMMERCE2_OP_SEND_CONSENT_MAIL = 69,
	NP_COMMERCE2_OP_GET_MASTER_RES_ADDR = 70,
	NP_COMMERCE2_OP_GET_PROD_LIST = 71,
	NP_COMMERCE2_OP_GET_SKU_LIST = 72,
	NP_COMMERCE2_OP_GET_REWARD = 73,
	NP_COMMERCE2_OP_SET_SEC_Q = 74,
	NP_COMMERCE2_OP_SUBMIT_UPGRADE = 75,
	NP_COMMERCE2_OP_RECOM_PRODS = 76,
	NP_COMMERCE2_OP_VERIFY_BILL = 77,
	NP_COMMERCE2_OP_REG_DEVICE = 78,
	NP_COMMERCE2_OP_DEREG_DEVICE = 79,
	NP_COMMERCE2_OP_GET_PROD_IDS = 80,
	NP_COMMERCE2_OP_CR_SESS_TICKET = 81,
	NP_COMMERCE2_OP_GET_USERS_FROM_C_I_D = 82,
	NP_COMMERCE2_OP_GET_ACT_CODE = 83,
	NP_COMMERCE2_OP_SET_ACCOUNT_LANG = 84,
	NP_COMMERCE2_OP_GET_PIVOT_FOR_PROD = 85,
	NP_COMMERCE2_OP_GET_PROD_FOR_PIVOT = 86,
	NP_COMMERCE2_OP_CANCEL_ORDER = 87,
	NP_COMMERCE2_OP_CHECK_ACCOUNT_EULA = 88,
	NP_COMMERCE2_OP_USE_ENTLMT = 89,
	NP_COMMERCE2_OP_OP90 = 90,
	NP_COMMERCE2_OP_OP91 = 91,
	NP_COMMERCE2_OP_OP92 = 92,
	NP_COMMERCE2_OP_OP93 = 93,
	NP_COMMERCE2_OP_OP94 = 94,
	NP_COMMERCE2_OP_OP95 = 95,
	NP_COMMERCE2_OP_GET_ENT_STATE = 96,
	NP_COMMERCE2_OP_ESN_DUID = 97,
	NP_COMMERCE2_OP_CR_SESS_EXP_TICKET = 98,
	NP_COMMERCE2_OP_OP99 = 99,
	NP_COMMERCE2_OP_SEND_EMAIL_VER = 100,
	NP_COMMERCE2_OP_HE_REGISTRATION = 101,
	NP_COMMERCE2_OP_GET_ENT_REV = 102,
	NP_COMMERCE2_OP_CR_SESS_BY_TICK_LITE = 103,
	NP_COMMERCE2_OP_CR_SESS_EXP_TICK_LITE = 104,
	NP_COMMERCE2_OP_CR_SESS_BY_ACCESS_TOKEN = 105,
	NP_COMMERCE2_OP_OP106 = 106,
	NP_COMMERCE2_OP_OP107 = 107,
	NP_COMMERCE2_OP_OP108 = 108,
	NP_COMMERCE2_OP_OP109 = 109,
	NP_COMMERCE2_OP_OP110 = 110,
	NP_COMMERCE2_OP_OP111 = 111,
	NP_COMMERCE2_OP_CR_SESS_BY_ACCESS_TOKEN_LITE = 112,
	NP_COMMERCE2_OP_VERIFY_ACCOUNT_PASS = 113,
};

extern int npCommerce2CreateRequest(SceUInt32 ctxId, int type, SceUInt32 *reqId, int version);

/* a request kind the operation does not have */
#define NP_COMMERCE2_ERROR_INVALID_VERSION	-2141909100	/* 0x80550f94 */

/* the request does not name what it is for */
#define NP_COMMERCE2_ERROR_NO_TARGET	-2141908950	/* 0x805510aa */

/* a store check was asked for a target type it does not have */
#define NP_COMMERCE2_ERROR_INVALID_TARGET_TYPE	-2141909098	/* 0x80550f96 */

/* a name did not fit the buffer it was copied to */
#define NP_COMMERCE2_ERROR_BUF_TOO_SMALL	-2141909116	/* 0x80550f84 */

extern int SceNpCommon_F585C86C(void);
extern int SceNpCommon_187C0A8D(int *value);

/* the library's memory: a 8 KiB memory block with an mspace over it */
#define NP_COMMERCE2_HEAP_SIZE		0x2000
#define NP_COMMERCE2_HEAP_MEMTYPE	0x0C20D060

/* what the session result's accessor (export 64E27331) reads out of the response */
typedef struct NpCommerce2SessionData {
	SceNpCommerce2CommonData commonData;
	const char *currencyCode;
	const char *currencySymbol;
	SceUInt16 decimals;
	SceUInt32 reserved[3];
	SceUInt32 symbolPosition;
	SceUInt32 symbolWithSpace;
	SceUInt32 padding;
	const char *thousandSeparator;
	const char *decimalLetter;
} NpCommerce2SessionData;

extern int g_libInitialized;
extern SceUID g_heapMemBlock;
extern SceClibMspace g_heap;
extern int npCommerce2Initialize(const char *environment, int npCommonValue, int environmentType);
extern int npCommerce2Finalize(void);
extern int npCommerce2InitTable(const char *environment, int npCommonValue, int environmentType);
extern int npCommerce2TermTable(void);
extern SceKernelLwMutexWork g_tableLock;

#define NP_COMMERCE2_ERROR_NO_SHELL_SLOT	-2141909072	/* 0x80550fb0 */
#define NP_COMMERCE2_ERROR_NO_SHELL_QUERY	-2141909070	/* 0x80550fb2 */
#define NP_COMMERCE2_ERROR_NO_SUCH_SHELL_SLOT	-2141909071	/* 0x80550fb1 */
#define NP_COMMERCE2_SHELL_SLOT_NUM	16

typedef struct NpCommerce2ShellSlot {
	int used;
	int notified;
	int aborted;
	int waiting;
	int type;
	SceUID semaphore;
	int shellRequest;
} NpCommerce2ShellSlot;

extern NpCommerce2ShellSlot g_shellSlots[NP_COMMERCE2_SHELL_SLOT_NUM];
extern int npCommerce2CreateShellSlot(int type, int *slotId);
extern int npCommerce2WaitShellSlot(int slotId);
extern int g_shellReady;
extern int g_shellLockReady;
extern SceKernelLwMutexWork g_shellLock;
extern int SceShellSvc_D943CE15(int event, int (*callback)(int), int arg);
extern int SceShellSvc_7CBF442B(int event);
extern int npCommerce2InitShellEvents(void);
extern void npCommerce2TermShellEvents(int ignored);
extern SceUInt32 g_checkCtxId;
extern SceUInt32 g_checkReqId;
extern int g_checkAborted;
extern int SceShellSvc_B31E7F1C(void);
extern int npCommerce2StartShellSlot(int slotId, void *request);
extern int npCommerce2StartShellSlot_8101848C(int slotId, void *request);
extern int npCommerce2StartShellSlot_81018494(int slotId, void *request);
extern int npCommerce2StartShellSlot_8101849C(int slotId, void *request);
extern int npCommerce2StartShellSlot_810184A4(int slotId, void *request);
extern int npCommerce2StartShellSlot_810184AC(int slotId, void *request);
extern int npCommerce2StartShellSlot_810184B4(int slotId, void *request);
extern int npCommerce2StartShellSlot_810184BC(int slotId, void *request);
extern int npCommerce2StartShellSlot_810184C4(int slotId, void *request);
extern int npCommerce2StartShellSlot_810184CC(int slotId, void *request);
extern int npCommerce2StartShellSlot_8101884A(int slotId, void *request);
extern int npCommerce2GetShellSlotResult(int slotId, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out6);
extern int npCommerce2NotifyShellSlots(int event, int enabled);
extern int npCommerce2ShellEnabled(int event);
extern int npCommerce2ShellDisabled(int event);
extern int npCommerce2ShellOp00(void);
extern int npCommerce2ShellOp01(void *value);
extern int npCommerce2ShellOp02(int mode);
extern int npCommerce2ShellOp03(int slot, int *counter);


/* Init's settings and the heap (settings.c) */
#define NP_COMMERCE2_ERROR_NO_ENVIRONMENT	-2141909109	/* 0x80550f8b */
#define NP_COMMERCE2_ERROR_ENVIRONMENT_TOO_LONG	-2141909108	/* 0x80550f8c */
extern int g_npCommonValue;
extern int g_environmentType;
extern char g_npEnvironment[17];
extern int npCommerce2SetNpEnvironment(const char *environment);
extern int npCommerce2SetNpCommonValue(int value);
extern int npCommerce2SetEnvironmentType(int type);
extern void *npCommerce2Alloc(SceSize size);
extern void npCommerce2Free(void *ptr);

/* a request of a context: the HTTP request it runs and the shell slot it reports to */
typedef struct NpCommerce2Request {
	struct NpCommerce2Request *next;
	int refCount;
	SceUInt32 id;			/* the context's ID in the high half */
	SceUInt32 flags;		/* NP_COMMERCE2_REQUEST_FLAG_* */
	int httpRequest;
	SceUInt16 type;
	int shellSlot;
} NpCommerce2Request;

#define NP_COMMERCE2_REQUEST_FLAG_REMOVED	0x1
#define NP_COMMERCE2_REQUEST_FLAG_ABORTED	0x2

/* a context: the HTTP template and connection its requests run on, and their list */
typedef struct NpCommerce2Context {
	struct NpCommerce2Context *next;
	int refCount;
	SceUInt32 version;
	SceUInt32 id;
	SceUInt32 flags;		/* NP_COMMERCE2_CONTEXT_FLAG_* */
	SceUInt32 reserved;
	int httpTemplate;
	int httpConnection;
	NpCommerce2Request *requests;
	char text[0x100];
	char response[0x400];
	SceUInt32 responseSize;
	SceUInt32 mode;
	SceUInt64 lastRequestTime;
	SceUInt32 kind;			/* 0: the context of the library, 1: the shell's */
	SceUInt32 nativeBuildVersion;	/* the store's X-NativeBuildVersion of its last response */
	char currencyCode[4];
	char countryCode[4];
	SceUInt32 sslCreated;
	SceInt32 sslShortfall;
	SceInt32 httpShortfall;
	SceUInt32 shellSlot;
	SceUInt32 shellCounter;
} NpCommerce2Context;

#define NP_COMMERCE2_CONTEXT_FLAG_REMOVED	0x1

/* the request starters (start_request.c) and the senders of each operation */
extern int npCommerce2SendClearCart(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendGetCart(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendGetCC(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendGetProv(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendGetBill(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendGetWal(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendGetSecQ(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendUpdPass(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *newPassword, const char *currentPassword);
extern int npCommerce2SendVerifySecAns(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, SceUInt32 securityQuestion, const char *securityAnswer, int answerLength);
extern int npCommerce2SendGetName(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendGetOptIn(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendGetWalOpt(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendSubmitReg(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendResetPass(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);

extern int npCommerce2StartRemCart(SceUInt32 reqId, int skuId);
extern int npCommerce2StartClearCart(SceUInt32 reqId, int ignored);
extern int npCommerce2StartGetCart(SceUInt32 reqId);
extern int npCommerce2StartPurPrev(SceUInt32 reqId, int password, int quickPurchase, int autoDeposit);
extern int npCommerce2StartGetCC(SceUInt32 reqId);
extern int npCommerce2StartGetProv(SceUInt32 reqId);
extern int npCommerce2StartGetPay(SceUInt32 reqId, int paymentType, int ignored);
extern int npCommerce2StartGetBill(SceUInt32 reqId);
extern int npCommerce2StartRegCC(SceUInt32 reqId, int address);
extern int npCommerce2StartGetAddr(SceUInt32 reqId, int postalCode);
extern int npCommerce2StartGetWal(SceUInt32 reqId);
extern int npCommerce2StartTopupCC(SceUInt32 reqId, int topupAmount);
extern int npCommerce2StartTopEdyRes(SceUInt32 reqId, int edyReceiptId, int topupResult);
extern int npCommerce2StartEventLog(SceUInt32 reqId, int eventType, int id, int url);
extern int npCommerce2StartGetSecQ(SceUInt32 reqId);
extern int npCommerce2StartSetLid(SceUInt32 reqId, int loginName);
extern int npCommerce2StartUpdPass(SceUInt32 reqId, int newPassword, int currentPassword, int ignored);
extern int npCommerce2StartVerifyOid(SceUInt32 reqId, int psHandle);
extern int npCommerce2StartGetName(SceUInt32 reqId);
extern int npCommerce2StartSetResAddr(SceUInt32 reqId, int address);
extern int npCommerce2StartSetRrn(SceUInt32 reqId, int koreanId1, int koreanId2);
extern int npCommerce2StartGetOptIn(SceUInt32 reqId);
extern int npCommerce2StartSetOptIn(SceUInt32 reqId, int scexOptIn, int affiliatesOptIn);
extern int npCommerce2StartAuthMaster(SceUInt32 reqId, int loginName, int password);
extern int npCommerce2StartGetWalOpt(SceUInt32 reqId);
extern int npCommerce2StartSetWalOpt(SceUInt32 reqId, int autoDeposit, int commercePassword);
extern int npCommerce2StartSubmitReg(SceUInt32 reqId);
extern int npCommerce2StartGetTranDetail(SceUInt32 reqId, int unused, int transactionIdHigh, int transactionIdLow);
extern int npCommerce2StartGetSrvs(SceUInt32 reqId, int startPosition, int maxCount);
extern int npCommerce2StartGetSrvDetail(SceUInt32 reqId, int serviceId, int startPosition, int maxCount);
extern int npCommerce2StartGetSubscr(SceUInt32 reqId, int serviceId, int startPosition, int maxCount);
extern int npCommerce2StartChangeSubscr(SceUInt32 reqId, int skuId);
extern int npCommerce2StartCancelSubscr(SceUInt32 reqId, int skuId);
extern int npCommerce2StartGetCnslAct(SceUInt32 reqId);
extern int npCommerce2StartVerifyMasterBill(SceUInt32 reqId, int address, int save);
extern int npCommerce2StartGetEpw(SceUInt32 reqId);
extern int npCommerce2StartResetPass(SceUInt32 reqId, int ignored);
extern int npCommerce2StartGetProdList(SceUInt32 reqId, int productIds, int productCount);
extern int npCommerce2StartVerifyBill(SceUInt32 reqId, int address);
extern int npCommerce2StartGetProdIds(SceUInt32 reqId, int contentId, int fileId);
extern int npCommerce2StartSetAccountLang(SceUInt32 reqId, int language);
extern int npCommerce2StartDelSess(SceUInt32 reqId);
extern int npCommerce2StartGetCountries(SceUInt32 reqId);
extern int npCommerce2StartGetTranHist(SceUInt32 reqId, int hasLoginName, const char *loginName, int fromYear, int fromMonth, int fromDay, int toYear, int toMonth, int toDay, int timezone);
extern int npCommerce2WriteCurrency(const SceNpCommerce2SessionInfo *info, char *place, SceSize size);
extern int npCommerce2GetApiVersion(NpCommerce2Context *ctx, int *apiVersion);
extern int npCommerce2GetNpId(NpCommerce2Context *ctx, void *npId, int unused1, int unused2);
extern int npCommerce2GetOnlineId(NpCommerce2Context *ctx, void *onlineId);
extern int npCommerce2GetOnlineIdOfContext(SceUInt32 ctxId, void *onlineId);
extern int npCommerce2CreateReqDelSess(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetCat(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2AddRequest(SceKernelLwMutexWork *lock, NpCommerce2Request *req, SceUInt32 ctxId,
				 SceUInt32 *reqId);
extern int SceNpManager_DDF30B0E(void *loginId, int password, int reserved);
extern int SceNpManager_CFAEB050(void *onlineId);
#define NP_COMMERCE2_ERROR_NO_API_VERSION	-2141909117	/* 0x80550f83 */
extern int npCommerce2StartBindAccount(SceUInt32 reqId, const char *username, const char *password);
extern int npCommerce2StartStartReg(SceUInt32 reqId, const char *country, const char *language, int birthYear, int birthMonth, int birthDay, int usePsnEntity);
extern int npCommerce2StartAuthenticate(SceUInt32 reqId, int useExplicitCreds, const char *username, const char *password, int usePsnEntity);
extern int npCommerce2StartVerifyDob(SceUInt32 reqId, const char *loginName, int birthYear, int birthMonth, int birthDay);
extern int npCommerce2StartCrGuestSess(SceUInt32 reqId, const char *country, const char *language, int birthYear, int birthMonth, int birthDay);
extern int npCommerce2StartSendEmailVer(SceUInt32 reqId, const char *username);
extern int npCommerce2SetMode(SceUInt32 ctxId, SceUInt32 mode);
extern int npCommerce2GetNativeBuildVersion(SceUInt32 ctxId, SceUInt32 *value);
extern int npCommerce2GetSslShortfall(SceUInt32 ctxId, SceInt32 *shortfall);
extern int npCommerce2GetHttpShortfall(SceUInt32 ctxId, SceInt32 *shortfall);
extern int npCommerce2CopyResponse(SceUInt32 ctxId, SceUInt32 targetId, void *buf, SceSize bufLen, SceSize *fillSize);
extern int npCommerce2CheckInput(int kind, const char *text, SceUInt32 *flags);
extern int npCommerce2StartRecomProds(SceUInt32 reqId, int productIds, int productCount, int startPosition, int maxCount, int recommendationType);
extern int npCommerce2StartVerifySecAns(SceUInt32 reqId, int securityQuestion, int securityAnswer, int answerLength);
extern int npCommerce2StartCancelOrder(SceUInt32 reqId, int unused, SceUInt64 transactionId, SceUInt64 orderItemId);
extern int npCommerce2StartGetCat(SceUInt32 reqId, int categoryId, int rewardIds, int hasRewards, int startPosition, SceUInt32 maxCount);
extern int npCommerce2StartGetProd(SceUInt32 reqId, int categoryId, int productId, int rewardIds, int hasRewards);
extern int npCommerce2StartAddCart(SceUInt32 reqId, int skuIds, int skuCount, int rewardIds, int rewardCount);
extern int npCommerce2StartGetDrm(SceUInt32 reqId, int skuIds, int skuCount, int serviceId, int rewardIds, int startPosition, int maxCount, int drmContentType, int autoDownload);
extern int npCommerce2StartVchrRedPrev(SceUInt32 reqId, int voucherCode1, int voucherCode2, int voucherCode3, int autoDeposit);
extern int npCommerce2StartSrchProd(SceUInt32 reqId, SceUInt32 mode, int startPosition, int maxCount, int entries, int count, int unused);
extern int npCommerce2StartSetCred(SceUInt32 reqId, int loginName, int password, int securityQuestion, int securityAnswer, int answerLength);
extern int npCommerce2StartSetName(SceUInt32 reqId, int firstName, int firstNameLength, int lastName, int lastNameLength, int firstNameAscii, int lastNameAscii, int sex);
extern int npCommerce2StartSetSubCtrl(SceUInt32 reqId, int subLoginName, int contentRating, int chatControl, int spendingLimitFlag, int spendingLimit);
extern int npCommerce2StartResetSubPass(SceUInt32 reqId, int subLoginName, int password);
extern int npCommerce2CheckRequest(NpCommerce2Context *ctx, NpCommerce2Request *req);
extern int npCommerce2GetSystemTime(SceUInt64 *time);
extern int npCommerce2RenewConnection(int httpTemplate, int *httpConnection, int timeout);
#define NP_COMMERCE2_ERROR_SHELL_CHANGED	-2141909099	/* 0x80550f95 */

/* the header of a response */
typedef struct NpCommerce2ResponseHeader {
	SceUInt32 version;
	SceUInt32 reserved;
	SceUInt32 length;
	SceUInt32 status;
	SceUInt32 nativeBuildVersion;
	char currencyCode[4];
	char countryCode[4];
	char decimalPoint[4];
	char thousandsSeparator[4];
	SceUInt8 padding[0x64 - 36];
} NpCommerce2ResponseHeader;

extern int npCommerce2ParseResponseHeader(const char *data, SceSize size, SceUInt32 *version,
					  SceUInt32 *dataLength, SceUInt32 *status);
extern int npCommerce2ResponseHasRecord78(const char *data, SceSize size, int *has);

/* a result or an item of a response: the common part and what its operation reads out */
typedef struct NpCommerce2Item {
	SceNpCommerce2CommonData commonData;
	SceUInt32 value[2];
} NpCommerce2Item;

/* exports the library's own exports call (commerce2.c) */
extern int SceNpCommerce2_1BFF9C73(NpCommerce2Item *result, const char *data, int size);
extern int SceNpCommerce2_64E27331(int result, int index, int entry);
extern int SceNpCommerce2_F6A4FC50(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int SceNpCommerce2_EC09FF89(const NpCommerce2Item *item, SceNpCommerce2GameProductInfo *info);
extern int SceNpCommerce2_9E082DB2(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int SceNpCommerce2_F988A255(const SceNpCommerce2GetProductInfoResult *result,
				   SceNpCommerce2GameProductInfo *gameProductInfo);
extern int SceNpCommerce2_C4CC8E22(const NpCommerce2Item *info, int index, SceNpCommerce2ContentRatingDescriptor *descriptor);
extern void SceNpCommerce2_FF13E2C3(const char *label, const char **titleId, int enable);
extern int SceNpCommerce2_AA090F5E(SceUInt32 version, SceUInt32 *ctxId);
extern int SceNpCommerce2_1EC16D19(SceUInt32 ctxId);
extern int SceNpCommerce2_8ECAE666(int ctxId, SceUInt32 mode);
extern int SceNpCommerce2_7DE103BB(SceUInt32 ctxId, SceUInt32 *reqId);
extern int SceNpCommerce2_00F16110(SceUInt32 reqId);
extern int SceNpCommerce2_6218343E(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize);
extern int SceNpCommerce2_C737A929(SceUInt32 ctxId, SceUInt32 *reqId);
extern int SceNpCommerce2_2DC2A0F9(SceUInt32 reqId);
extern int SceNpCommerce2_7E3C9196(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize);
extern int SceNpCommerce2_1A9E8047(int reqId, const char *categoryId, int rewardIds, int hasRewards, int startPosition,
				   int maxCount);
extern int SceNpCommerce2_8B4BEA99(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize);
extern int SceNpCommerce2_00DEFA26(int reqId, const char *categoryId, const char *productId, int rewardIds, int hasRewards);
extern int SceNpCommerce2_AD4F85E1(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize);

/* a bigger item: eleven values after the common part */
typedef struct NpCommerce2LargeItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 value[11];
} NpCommerce2LargeItem;

extern int npCommerce2ReadItem0x15(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2Item *item);

/* the Init...Result exports and the items read out of a response (response.c) */
extern int npCommerce2InitResult0x78(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2InitResult0x16(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadItem0x57(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2ReadItem0x78(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2Item *item);

/* the store's response records (tlv.c) */
#define NP_COMMERCE2_ERROR_RECORD_NOT_FOUND	-2141909113	/* 0x80550f87 */
#define NP_COMMERCE2_ERROR_RECORD_CUT_OFF	-2141909112	/* 0x80550f88 */
#define NP_COMMERCE2_ERROR_RECORD_TOO_SHORT	-2141909111	/* 0x80550f89 */
#define NP_COMMERCE2_ERROR_RECORD_TRUNCATED	-2141909110	/* 0x80550f8a */
extern int npCommerce2FindRecord(const char *data, SceSize size, SceUInt16 tag, SceUInt16 minLength,
				 SceUInt16 *length, int partial);
extern int npCommerce2FindRecordWhole(const char *data, SceSize size, SceUInt16 tag, SceUInt16 minLength,
				      SceUInt16 *length);
#define NP_COMMERCE2_ERROR_RECORD_INDEX		-2141909242	/* 0x80550f06 */
/* what a table record's header holds */
typedef struct NpCommerce2TableHeader {
	SceUInt32 cells;
	SceUInt32 rows;
	SceUInt32 rowSize;
	char reserved[0x20];
} NpCommerce2TableHeader;

extern int npCommerce2FindTableRecord(const char *data, SceSize size, SceUInt16 tag, SceUInt16 *length,
				      NpCommerce2TableHeader *table, int partial);
extern int npCommerce2FindTableRow(const char *data, SceSize size, SceUInt16 tag, SceUInt16 minLength,
				   SceUInt32 index, SceUInt16 *length, int partial);
extern int npCommerce2ReadCategoryInfo(const char *data, SceSize length, const SceUChar8 *bufHead,
				       SceUInt32 version, int dataType, SceNpCommerce2CategoryInfo *info);
/* a result whose records are a table */
typedef struct NpCommerce2TableResult {
	SceNpCommerce2CommonData commonData;
	NpCommerce2TableHeader table;
	char reserved[0x20];
} NpCommerce2TableResult;

extern int npCommerce2InitCategoryContentsResult(NpCommerce2TableResult *result, const char *data, SceSize size);
extern int npCommerce2ReadTableItem(const NpCommerce2TableResult *result, SceUInt32 index, NpCommerce2LargeItem *item);
extern int npCommerce2GetCategoryOfResult(const NpCommerce2Item *result, SceNpCommerce2CategoryInfo *info);
extern int npCommerce2GetCategoryOfContent(const NpCommerce2Item *content, SceNpCommerce2CategoryInfo *info);

/* the product record of a response, read out of its records (product.c) */
typedef struct NpCommerce2ProductItem {
	SceNpCommerce2CommonData commonData;
	const char *productId;
	SceUInt32 skuCount;
	SceUInt32 padding;
	SceUInt64 releaseDate;
	SceUInt32 status;
	SceUInt32 kind;
	SceUInt32 downloadable;
	SceUInt32 price;
	SceUInt32 annotation;
	const char *name;
	const char *shortDescription;
	const char *imageUrl;
	const char *spName;
	SceUInt32 countOfRewards;
	const char *rewards;
	const char *contentRatings;
} NpCommerce2ProductItem;

extern int npCommerce2ReadItem0x28(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2ReadRecord0x11(const NpCommerce2Item *result, SceUInt32 index, const char **record);
extern int npCommerce2ReadProductId(const char *buf, const char **productId, SceUInt32 *skuCount,
				    SceUInt64 *releaseDate);
extern int npCommerce2ReadProductValues(const SceUChar8 *header, const char *buf, const char **productId,
					SceUInt32 *skuCount, SceUInt64 *releaseDate, SceUInt32 *status,
					SceUInt32 *kind, SceUInt32 *downloadable, SceUInt32 *price,
					SceUInt32 *annotation);
extern int npCommerce2ReadProductTexts(const SceNpCommerce2CommonData *item, const char *buf, SceUInt16 length,
				       const char **name, const char **shortDescription,
				       const char **imageUrl, const char **spName);
extern int npCommerce2ReadProductItem(const NpCommerce2Item *result, NpCommerce2ProductItem *item, int kind);
extern int npCommerce2ReadGameProductInfo(const char *data, SceSize length, const SceUChar8 *bufHead,
					  SceUInt32 version, int dataType, SceNpCommerce2GameProductInfo *info);
extern int npCommerce2ReadContentRatingInfo(const char *data, SceSize length, const SceUChar8 *bufHead,
					    SceUInt32 version, SceNpCommerce2ContentRatingInfo *info);
extern int npCommerce2GetGameProductInfoOfItem(const NpCommerce2Item *item, SceNpCommerce2GameProductInfo *info);
extern int npCommerce2GetContentRatingInfoOfItem(const NpCommerce2Item *item,
						 SceNpCommerce2ContentRatingInfo *info);
extern int npCommerce2GetContentRatingInfoAt(const NpCommerce2Item *item, SceUInt32 index,
					     SceNpCommerce2ContentRatingInfo *info);
extern int npCommerce2ReadContentRatingDescriptor(const NpCommerce2Item *info, SceUInt32 index,
						  SceNpCommerce2ContentRatingDescriptor *descriptor);
/* a listed entry (tag 0x16) and a detail record (tag 0x4b) of a response (entry.c) */
typedef struct NpCommerce2Entry {
	SceNpCommerce2CommonData commonData;
	const char *entryId;
	const char *name;
	SceUInt16 kind;
	SceUInt16 padding;
	SceUInt32 attrA;
	SceUInt32 attrB;
	SceUInt32 countOfChildren;
	SceUInt32 attrC;
	SceUInt32 attrD;
	SceUInt32 attrE;
	const char *description;
	const char *imageUrl;
} NpCommerce2Entry;

typedef struct NpCommerce2Detail {
	SceNpCommerce2CommonData commonData;
	SceUInt32 valueA;
	SceUInt32 valueB;
	const char *textA;
	const char *textB;
	const char *textC;
	SceUInt32 hasExtra;
	SceUInt32 extraA;
	SceUInt32 extraB;
	SceUInt32 extraC;
} NpCommerce2Detail;

extern int npCommerce2ReadEntry0x16(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2Entry *entry);
extern int npCommerce2ReadExtra0x4a(const SceNpCommerce2CommonData *detail, SceUInt32 *hasExtra,
				    SceUInt32 *extraA, SceUInt32 *extraB, SceUInt32 *extraC);
extern int npCommerce2ReadDetail0x4b(SceUInt32 version, const SceUChar8 *bufHead, const char *data,
				     SceSize size, const char *records, NpCommerce2Detail *detail);
/* where the SKU record reader stores what it reads: a table of pointers into the caller's item;
 * an optional value has no pointer (NULL) when the caller does not want it */
typedef struct NpCommerce2SkuOutputs {
	const SceUChar8 *head;
	SceUInt32 mask;
	SceUInt32 *flags;
	const char **skuId;
	SceUInt32 *skuType;
	SceUInt32 *count;
	SceUInt32 *time;
	SceUInt32 *purchasability;
	SceUInt32 *annotation;
	SceUInt32 *downloadable;
	SceUInt32 *price;
	SceUInt32 *valueA;
	SceUInt32 *valueB;
	SceUInt32 *valueC;
	SceUInt32 *valueD;
	SceUInt32 *valueE;
	SceUInt64 *dateA;
	SceUInt64 *dateB;
	SceUInt64 *dateC;
	SceUInt64 *dateD;
	SceUInt64 *dateE;
	SceUInt32 *valueF;
	SceUInt64 *valueG;
} NpCommerce2SkuOutputs;

/* a SKU of a response */
typedef struct NpCommerce2SkuItem {
	SceNpCommerce2CommonData commonData;
	const char *skuId;
	SceUInt32 skuType;
	SceUInt32 count;
	SceUInt32 time;
	SceUInt32 purchasability;
	SceUInt32 annotation;
	SceUInt32 downloadable;
	SceUInt32 price;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 valueD;
	SceUInt32 padding;
	SceUInt64 dateC;
	SceUInt64 dateD;
	SceUInt64 dateE;
	SceUInt32 valueF;
	SceUInt64 valueG;
	SceUInt32 valueE;
	SceUInt64 dateA;
	SceUInt64 dateB;
	const char *text;
	SceUInt32 countOfRewards;
	SceUInt32 countOfEntitlements;
	SceUInt32 flags;
	const char *description;
} NpCommerce2SkuItem;

/* a SKU of a list in a response */
typedef struct NpCommerce2SkuListItem {
	SceNpCommerce2CommonData commonData;
	const char *skuId;
	SceUInt32 skuType;
	SceUInt32 count;
	SceUInt32 time;
	SceUInt32 purchasability;
	SceUInt32 annotation;
	SceUInt32 downloadable;
	SceUInt32 price;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 valueD;
	SceUInt32 padding;
	SceUInt64 dateC;
	SceUInt64 dateD;
	SceUInt64 dateE;
	SceUInt32 valueF;
	SceUInt64 valueG;
	SceUInt32 valueE;
	SceUInt64 dateA;
	SceUInt64 dateB;
	const char *textA;
	const char *textB;
	const char *textC;
	const char *textD;
	SceUInt32 countOfA;
	SceUInt32 countOfB;
	SceUInt32 countOfC;
	SceUInt32 countOfD;
	SceUInt32 countOfE;
	SceUInt32 flags;
	const char *description;
} NpCommerce2SkuListItem;

extern int npCommerce2ReadSkuListItem(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2SkuListItem *item,
				      int kind);


extern int npCommerce2ReadSkuValues(const char *buf, const NpCommerce2SkuOutputs *out, int detail, int unused);
extern int npCommerce2ReadSkuRecord(const char *buf, const NpCommerce2SkuOutputs *out);
extern int npCommerce2ReadSkuItem(const NpCommerce2Item *result, NpCommerce2SkuItem *item, int kind);
typedef struct NpCommerce2Detail0x91 {
	SceNpCommerce2CommonData commonData;
	SceUInt32 valueA;
	SceUInt32 valueB;
	const char *text;
	SceUInt32 hasExtra;
	SceUInt32 extraA;
	SceUInt32 extraB;
	SceUInt32 extraC;
} NpCommerce2Detail0x91;

extern int npCommerce2ReadDetail0x91(SceUInt32 version, const SceUChar8 *bufHead, const char *data,
				     SceSize size, const char *records, NpCommerce2Detail0x91 *detail);
extern int npCommerce2ReadDetailOf0x4b(const NpCommerce2Item *result, NpCommerce2Detail *detail);
extern int npCommerce2ReadDetailOf0x91(const NpCommerce2Item *result, NpCommerce2Detail0x91 *detail);
extern int npCommerce2InitPlainResult(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadItem0x29(const NpCommerce2Item *result, NpCommerce2Item *item);
/* the longer product record */
typedef struct NpCommerce2ProductItemLong {
	SceNpCommerce2CommonData commonData;
	const char *productId;
	SceUInt32 kind;
	SceUInt32 skuCount;
	SceUInt64 releaseDate;
	SceUInt32 status;
	SceUInt32 downloadable;
	SceUInt32 price;
	SceUInt32 annotation;
	const char *name;
	const char *shortDescription;
	const char *imageUrl;
	const char *spName;
	SceUInt32 countOfRewards;
	const char *longDescription;
	SceUInt32 countOfA;
	SceUInt32 countOfB;
	SceUInt32 countOfC;
	const char *rewards;
	const char *textA;
	const char *legalDescription;
	const char *contentRatings;
	SceUInt32 padding;
} NpCommerce2ProductItemLong;

extern int npCommerce2ReadProductItemLong(const NpCommerce2Item *result, NpCommerce2ProductItemLong *item, int kind);
/* items made of a few texts */
typedef struct NpCommerce2TextItem2 {
	SceNpCommerce2CommonData commonData;
	const char *textA;
	const char *textB;
	SceUInt32 padding;
} NpCommerce2TextItem2;

typedef struct NpCommerce2TextItem3 {
	SceNpCommerce2CommonData commonData;
	SceUInt32 value;
	const char *textA;
	const char *textB;
	const char *textC;
	SceUInt32 padding;
} NpCommerce2TextItem3;

extern int npCommerce2ReadGameSkuInfo(const char *data, SceSize length, const SceUChar8 *bufHead,
				      SceUInt32 version, int dataType, SceNpCommerce2GameSkuInfo *info);
extern int npCommerce2GetGameSkuInfoOf(const SceNpCommerce2GameProductInfo *productInfo, int dataType,
				       SceUInt32 index, SceNpCommerce2GameSkuInfo *info);
extern int npCommerce2ReadRecord0x23(const NpCommerce2Item *result, SceUInt32 index, const char **record);
extern int npCommerce2ReadTextItem0x24(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2TextItem2 *item);
extern int npCommerce2ReadTextItem0x25(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2TextItem3 *item);
/* more records read at an index (reward.c) */
typedef struct NpCommerce2RewardItem {
	SceNpCommerce2CommonData commonData;
	const char *rewardId;
	SceUInt32 valueA;
	const char *textA;
	const char *textB;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 valueD;
	const char *textC;
	SceUInt32 valueE;
	SceUInt64 date;
	SceUInt32 valueF;
	const char *name;
	const char *description;
} NpCommerce2RewardItem;

typedef struct NpCommerce2ValueItem {
	SceNpCommerce2CommonData commonData;
	const char *valueId;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 padding;
	SceUInt64 valueD;
	SceUInt64 valueE;
} NpCommerce2ValueItem;

extern int npCommerce2ReadRewardItem0x80(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2RewardItem *item);
extern int npCommerce2ReadTextItem0x96(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2TextItem2 *item);
extern int npCommerce2ReadValueItem0x9c(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2ValueItem *item);
typedef struct NpCommerce2GrantItem {
	SceNpCommerce2CommonData commonData;
	const char *grantId;
	SceUInt32 valueA;
	const char *textA;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 valueD;
	const char *textB;
	SceUInt32 valueE;
	SceUInt32 padding;
	SceUInt64 date;
	SceUInt32 valueF;
	SceUInt32 valueG;
	const char *name;
	SceUInt32 countOfA;
	SceUInt32 valueH;
	SceUInt64 valueI;
	SceUInt32 valueJ;
	SceUInt32 valueK;
} NpCommerce2GrantItem;

typedef struct NpCommerce2OfferItem {
	SceNpCommerce2CommonData commonData;
	const char *offerId;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 valueD;
	SceUInt32 valueE;
	SceUInt32 padding;
	SceUInt64 valueF;
	const char *name;
	SceUInt32 countOfA;
	SceUInt32 countOfB;
	const char *textOrCount;
} NpCommerce2OfferItem;

extern int npCommerce2ReadGrantItem0x95(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2GrantItem *item);
extern int npCommerce2ReadOfferItem(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2OfferItem *item,
				    int kind);
typedef struct NpCommerce2DateItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 value;
	SceUInt64 date;
} NpCommerce2DateItem;

typedef struct NpCommerce2CountItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 countOfA;
} NpCommerce2CountItem;

extern int npCommerce2FindIndexedRecordPartial(const char *data, SceSize size, SceUInt16 tag, SceUInt16 minLength,
					       SceUInt32 index, SceUInt16 *length, int partial);
extern int npCommerce2InitResult0x2d(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadDateItem0x2c(const NpCommerce2Item *result, NpCommerce2DateItem *item);
extern int npCommerce2ReadCountItem0x2f(const NpCommerce2Item *result, NpCommerce2CountItem *item);
typedef struct NpCommerce2ListItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 valueD;
	SceUInt32 valueE;
	SceUInt32 valueF;
	SceUInt32 hasExtra;
	SceUInt32 valueG;
	SceUInt32 padding;
} NpCommerce2ListItem;

extern int npCommerce2ReadListItem0x2e(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2ListItem *item);
extern int npCommerce2ReadItem0x4e(const NpCommerce2Item *result, int indexed, SceUInt32 index, NpCommerce2Item *item);
extern int npCommerce2ReadSkuTexts(const SceNpCommerce2CommonData *item, const char *buf, SceUInt16 length,
				   int kind, const char **textA, const char **textB, const char **textC,
				   const char **textD, const char **textE, const char **textF, SceUInt32 *countOfA,
				   const char **description);
typedef struct NpCommerce2SkuDetail {
	SceNpCommerce2CommonData commonData;
	const char *skuId;
	SceUInt32 skuType;
	SceUInt32 count;
	SceUInt32 time;
	SceUInt32 downloadable;
	SceUInt32 valueC;
	SceUInt32 valueD;
	SceUInt32 valueE;
	SceUInt32 padding;
	SceUInt64 dateA;
	SceUInt64 dateB;
	const char *textA;
	const char *textB;
	const char *textC;
	const char *textD;
	const char *textE;
	const char *textF;
	SceUInt32 countOfA;
	SceUInt32 flags;
	SceUInt32 countOfB;
	const char *description;
} NpCommerce2SkuDetail;

typedef struct NpCommerce2SkuDetailLong {
	SceNpCommerce2CommonData commonData;
	const char *skuId;
	SceUInt32 skuType;
	SceUInt32 count;
	SceUInt32 time;
	SceUInt32 downloadable;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 valueD;
	SceUInt64 dateC;
	SceUInt64 dateD;
	SceUInt64 dateE;
	SceUInt32 valueF;
	SceUInt32 padding;
	SceUInt64 valueG;
	SceUInt32 valueE;
	SceUInt64 dateA;
	SceUInt64 dateB;
	const char *textA;
	const char *textB;
	const char *textC;
	const char *textG;
	SceUInt32 countOfA;
	SceUInt32 countOfB;
	const char *textD;
	const char *textE;
	const char *textF;
	const char *textH;
	SceUInt32 countOfC;
	SceUInt32 countOfD;
	SceUInt32 flags;
	const char *description;
	SceUInt32 rewardKind;
} NpCommerce2SkuDetailLong;

extern int npCommerce2ReadSkuDetail0x4c(const NpCommerce2Item *result, NpCommerce2SkuDetail *item);
extern int npCommerce2ReadSkuDetailLong(const NpCommerce2Item *result, NpCommerce2SkuDetailLong *item, int kind);
extern int npCommerce2ReadRecord0x3d(const NpCommerce2Item *result, SceUInt32 index, const char **record,
				     SceUInt32 *value);
extern int npCommerce2ReadRecord0x3e(const NpCommerce2Item *result, SceUInt32 index, const char **record);
/* forwarding functions (thunks.c) */
extern int npCommerce2ReadDateItem0x2c_81010B14(const NpCommerce2Item *result, NpCommerce2DateItem *item);
extern int npCommerce2ReadDateItem0x2c_810115FC(const NpCommerce2Item *result, NpCommerce2DateItem *item);
extern int npCommerce2ReadDateItem0x2c_810116FA(const NpCommerce2Item *result, NpCommerce2DateItem *item);
extern int npCommerce2ReadDateItem0x2c_810117FC(const NpCommerce2Item *result, NpCommerce2DateItem *item);
extern int npCommerce2ReadDateItem0x2c_810119A0(const NpCommerce2Item *result, NpCommerce2DateItem *item);
extern int npCommerce2ReadDateItem0x2c_81012BD6(const NpCommerce2Item *result, NpCommerce2DateItem *item);
extern int npCommerce2ReadCountItem0x2f_81010BEC(const NpCommerce2Item *result, NpCommerce2CountItem *item);
extern int npCommerce2ReadCountItem0x2f_81011604(const NpCommerce2Item *result, NpCommerce2CountItem *item);
extern int npCommerce2ReadCountItem0x2f_81011702(const NpCommerce2Item *result, NpCommerce2CountItem *item);
extern int npCommerce2ReadCountItem0x2f_810118B0(const NpCommerce2Item *result, NpCommerce2CountItem *item);
extern int npCommerce2ReadCountItem0x2f_810119A8(const NpCommerce2Item *result, NpCommerce2CountItem *item);
extern int npCommerce2ReadEntry0x16_81014D62(const NpCommerce2Item *result, int index, NpCommerce2Entry *entry);
extern int npCommerce2InitResult0x2d_8101150E(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2InitResult0x2d_8101160C(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2InitResult0x2dNoStatus_8101170A(NpCommerce2Item *result, const char *data, SceSize size);
typedef struct NpCommerce2Record0x30 {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	const char *textA;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 valueD;
	const char *textB;
	const char *textC;
	const char *textD;
} NpCommerce2Record0x30;

extern int npCommerce2ReadItem0x58(const SceNpCommerce2CommonData *result, const char *buf, SceSize size,
				   NpCommerce2Item *item);
extern int npCommerce2InitResult0x15(NpCommerce2DateItem *result, const char *data, SceSize size);
extern int npCommerce2InitBareResult(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadRecord0x30(const NpCommerce2Item *result, NpCommerce2Record0x30 *record);
extern int npCommerce2ReadRecord0x30_81011C24(const NpCommerce2Item *result, NpCommerce2Record0x30 *record);
extern int npCommerce2ReadRecord0x30_81012CE8(const NpCommerce2Item *result, NpCommerce2Record0x30 *record);
extern int npCommerce2ReadRecord0x30_81014AA2(const NpCommerce2Item *result, NpCommerce2Record0x30 *record);
extern int npCommerce2ReadRecord0x30_8101690C(const NpCommerce2Item *result, NpCommerce2Record0x30 *record);
extern int npCommerce2InitResult0x37(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2InitResult0x39(NpCommerce2Item *result, const char *data, SceSize size);
typedef struct NpCommerce2CountedText {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	const char *text;
	SceUInt32 count;
} NpCommerce2CountedText;
extern int npCommerce2ReadCountedText0x37(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2CountedText *item);
extern int npCommerce2ReadTextItem0x3b(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2TextItem2 *item);
extern int npCommerce2ReadCountedText0x37_81011D84(const NpCommerce2Item *result, int index, NpCommerce2CountedText *item);
extern int npCommerce2ReadCountedText0x37_81014A92(const NpCommerce2Item *result, int index, NpCommerce2CountedText *item);
extern int npCommerce2ReadCountedText0x37_810168FC(const NpCommerce2Item *result, int index, NpCommerce2CountedText *item);
typedef struct NpCommerce2TextValueItem {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	const char *textA;
	const char *textB;
	SceUInt32 value;
} NpCommerce2TextValueItem;

typedef struct NpCommerce2SmallTableResult {
	SceNpCommerce2CommonData commonData;
	NpCommerce2TableHeader table;
} NpCommerce2SmallTableResult;

extern int npCommerce2ReadTextItem0x39(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2TextValueItem *item);
extern int npCommerce2ReadTextItem0x39_81011FC8(const NpCommerce2Item *result, SceUInt32 index,
						NpCommerce2TextValueItem *item);
extern int npCommerce2InitTableResult0x2b(NpCommerce2SmallTableResult *result, const char *data, SceSize size);
extern int npCommerce2ReadDetailRecord(const NpCommerce2Item *result, void *detail, int kind);
typedef struct NpCommerce2Texts6Result {
	SceNpCommerce2CommonData commonData;
	const char *textA;
	const char *textB;
	const char *textC;
	const char *textD;
	const char *textE;
	const char *textF;
	SceUInt32 padding;
} NpCommerce2Texts6Result;

typedef struct NpCommerce2Texts3Result {
	SceNpCommerce2CommonData commonData;
	const char *textA;
	const char *textB;
	const char *textC;
	SceUInt32 padding;
} NpCommerce2Texts3Result;

typedef struct NpCommerce2ValuesResult {
	SceNpCommerce2CommonData commonData;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 padding;
	SceUInt64 valueC;
} NpCommerce2ValuesResult;

extern int npCommerce2InitTextsResult0x4f(NpCommerce2Texts6Result *result, const char *data, SceSize size);
extern int npCommerce2InitTextsResult0x4f3(NpCommerce2Texts3Result *result, const char *data, SceSize size);
extern int npCommerce2InitBareResult_81012B60(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2InitResult0x15x2d3(NpCommerce2ValuesResult *result, const char *data, SceSize size);
typedef struct NpCommerce2ValueTextItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 valueA;
	SceUInt32 valueB;
	const char *textA;
	const char *textB;
	SceUInt32 padding;
} NpCommerce2ValueTextItem;

extern int npCommerce2InitBareResult_81012CF0(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadValueText0x34(const NpCommerce2Item *result, NpCommerce2ValueTextItem *item);
extern int npCommerce2InitResult0x31(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadItem0x32(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2ReadCount0x33(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2ReadItem0x32_81012F80(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2ReadCount0x33_81013012(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2ReadItem0x32_81013A22(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2ReadCount0x33_81013A2A(const NpCommerce2Item *result, NpCommerce2Item *item);
typedef struct NpCommerce2TextsItem {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	SceUInt64 date;
	SceUInt32 valueA;
	const char *textA;
	const char *textB;
	const char *textC;
	const char *textD;
	const char *textE;
	const char *textF;
	const char *textG;
	SceUInt32 valueB;
	SceUInt32 valueC;
	SceUInt32 countOfA;
} NpCommerce2TextsItem;

typedef struct NpCommerce2CountedValues {
	SceNpCommerce2CommonData commonData;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 countOfA;
	SceUInt32 padding[2];
} NpCommerce2CountedValues;

extern int npCommerce2ReadTextsItem0x7a(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2TextsItem *item);
extern int npCommerce2ReadCountItem0x99(const NpCommerce2Item *result, NpCommerce2CountedValues *item);
extern int npCommerce2InitResult0x31x3(NpCommerce2DateItem *result, const char *data, SceSize size);
typedef struct NpCommerce2PackageItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 flag;
	SceUInt32 valueC;
	SceUInt32 valueD;
	SceUInt32 valueE;
	SceUInt32 flags;
	SceUInt32 valueF;
	SceUInt32 valueG;
	SceUInt64 dateA;
	SceUInt64 dateB;
	SceUInt64 dateC;
	SceUInt32 valueH;
	SceUInt32 padding;
	SceUInt64 valueI;
	SceUInt32 countOfA;
	SceUInt32 countOfB;
	SceUInt32 countOfC;
	const char *textA;
	const char *textB;
	const char *textC;
	SceUInt32 countOfD;
	SceUInt32 countOfE;
	SceUInt32 countOfF;
	const char *textD;
} NpCommerce2PackageItem;

extern int npCommerce2ReadPackageItem(const NpCommerce2Item *result, NpCommerce2PackageItem *item, int kind);
extern int npCommerce2InitTextsResult0x4f_81013A32(NpCommerce2Texts6Result *result, const char *data, SceSize size);
typedef struct NpCommerce2CountedPair {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	SceUInt32 valueA;
	SceUInt32 countOfA;
	SceUInt32 valueB;
	SceUInt32 countOfB;
	SceUInt32 padding;
} NpCommerce2CountedPair;

extern int npCommerce2InitTableResult0x28(NpCommerce2SmallTableResult *result, const char *data, SceSize size);
extern int npCommerce2ReadTableRowItem0x28(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2Item *item);
extern int npCommerce2InitResult0x5b(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadCountedItem0x5b(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2CountedPair *item);
typedef struct NpCommerce2ValuesItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 padding;
	SceUInt64 valueA;
	const char *textA;
	const char *textB;
	const char *textC;
	SceUInt32 valueB;
	const char *textD;
	SceUInt32 flag;
	SceUInt32 valueC;
	SceUInt64 valueD;
	SceUInt16 valueE;
} NpCommerce2ValuesItem;

extern int npCommerce2ReadRecord0x5c(const NpCommerce2Item *result, SceUInt32 index, const char **record);
extern int npCommerce2ReadTextItem0x9b(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2TextItem2 *item);
extern int npCommerce2InitResult0x93(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadValuesItem0x5e(const NpCommerce2Item *result, NpCommerce2ValuesItem *item);
typedef struct NpCommerce2ValueRecord {
	SceNpCommerce2CommonData commonData;
	SceUInt32 values[16];
} NpCommerce2ValueRecord;

extern int npCommerce2ReadTextRecord0x9b(const NpCommerce2Item *result, NpCommerce2TextItem2 *item);
extern int npCommerce2ReadItem0x93At(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2Item *item);
extern int npCommerce2InitBareResult_81014250(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadValueRecord0x5f(const NpCommerce2Item *result, NpCommerce2ValueRecord *item);
typedef struct NpCommerce2ValueTextItem2 {
	SceNpCommerce2CommonData commonData;
	SceUInt32 value;
	const char *text;
	SceUInt32 padding;
} NpCommerce2ValueTextItem2;

extern int npCommerce2InitResult0x61(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadTextItem0x61Fields(const SceNpCommerce2CommonData *result, const char *base,
					     const char *record, SceUInt16 length, NpCommerce2ValueTextItem2 *item);
extern int npCommerce2ReadTextItem0x61At(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2ValueTextItem2 *item);
extern int npCommerce2InitBareResult_8101461E(NpCommerce2Item *result, const char *data, SceSize size);
typedef struct NpCommerce2TextsRecord {
	SceNpCommerce2CommonData commonData;
	SceUInt32 value;
	const char *textA;
	const char *textB;
	const char *textC;
	const char *textD;
	SceUInt32 padding;
} NpCommerce2TextsRecord;

typedef struct NpCommerce2CountsTextsResult {
	SceNpCommerce2CommonData commonData;
	SceUInt32 countOfA;
	SceUInt32 countOfB;
	const char *textA;
	const char *textB;
	const char *textC;
	const char *textD;
	const char *textE;
	const char *textF;
	SceUInt32 hasExtra;
	SceUInt32 padding;
} NpCommerce2CountsTextsResult;

extern int npCommerce2ReadTextsRecord0x67(const NpCommerce2Item *result, NpCommerce2TextsRecord *item);
extern int npCommerce2InitBareResult_8101478E(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadItem0x68(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2InitCountsTextsResult(NpCommerce2CountsTextsResult *result, const char *data, SceSize size);
typedef struct NpCommerce2CountsResult {
	SceNpCommerce2CommonData commonData;
	SceUInt32 countOfA;
	SceUInt32 countOfB;
	SceUInt32 countOfC;
	SceUInt32 padding;
	const char *text;
	SceUInt32 endPadding;
} NpCommerce2CountsResult;

typedef struct NpCommerce2FlagsItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 value;
	SceUInt32 flagA;
	SceUInt32 flagB;
	SceUInt32 flagC;
	SceUInt32 flagD;
	SceUInt32 valueB;
	const char *text;
} NpCommerce2FlagsItem;

extern int npCommerce2ReadFlagsItem0x69(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2InitCountsResult0x16(NpCommerce2CountsResult *result, const char *data, SceSize size);
extern int npCommerce2ReadFlagsItem0x64(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2FlagsItem *item);
extern int npCommerce2ReadValue0x58At(const NpCommerce2Item *result, SceUInt32 index, SceUInt32 *value);
typedef struct NpCommerce2DatedItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 padding;
	SceUInt64 valueA;
	SceUInt64 valueB;
	SceUInt64 date;
	SceUInt32 valueC;
	SceUInt32 valueD;
	SceUInt32 valueE;
	SceUInt32 valueF;
	SceUInt32 flag;
	const char *textA;
	const char *textB;
	SceUInt32 countOfA;
} NpCommerce2DatedItem;

extern int npCommerce2InitResult0x6b(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadDatedItem0x6b(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2DatedItem *item);
extern int npCommerce2InitBareResult_810151B8(NpCommerce2Item *result, const char *data, SceSize size);
typedef struct NpCommerce2DatedPair {
	SceNpCommerce2CommonData commonData;
	SceUInt32 padding;
	SceUInt64 valueA;
	SceUInt64 date;
	SceUInt32 valueB;
	SceUInt32 valueC;
	const char *text;
	SceUInt32 countOfA;
} NpCommerce2DatedPair;

extern int npCommerce2ReadDatedItem0x70(const NpCommerce2Item *result, NpCommerce2DatedItem *item);
extern int npCommerce2ReadDatedPair0x6f(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2DatedPair *item);
typedef struct NpCommerce2NegatedItem {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	SceUInt64 valueA;
	SceUInt64 valueB;
	SceUInt32 negatedA;
	SceUInt32 negatedB;
	SceUInt32 negatedC;
	const char *textA;
	SceUInt32 valueC;
	SceUInt32 valueD;
	const char *textB;
	const char *textC;
	const char *textD;
	SceUInt32 padding;
} NpCommerce2NegatedItem;

typedef struct NpCommerce2TextValuesItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 valueA;
	const char *text;
	SceUInt32 valueB;
	SceUInt32 valueC;
} NpCommerce2TextValuesItem;

extern int npCommerce2ReadNegatedItem0x6d(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2NegatedItem *item);
extern int npCommerce2ReadTextValuesItem(const NpCommerce2Item *result, NpCommerce2TextValuesItem *item, int kind);
extern int npCommerce2InitTableResult0x71(NpCommerce2SmallTableResult *result, const char *data, SceSize size);
typedef struct NpCommerce2DatedRow {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	SceUInt64 date;
	SceUInt32 valueA;
	SceUInt32 valueB;
	const char *textA;
	const char *textB;
	const char *textC;
	SceUInt32 padding;
} NpCommerce2DatedRow;

extern int npCommerce2ReadTableRowDated0x71(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2DatedRow *item);
extern int npCommerce2InitTableResult0x72(NpCommerce2SmallTableResult *result, const char *data, SceSize size);
extern int npCommerce2ReadEntry0x16_8100D8E4(const NpCommerce2Item *result, int index, NpCommerce2Entry *entry);
typedef struct NpCommerce2DatesRow {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	const char *textA;
	SceUInt32 flag;
	SceUInt64 dateA;
	SceUInt64 dateB;
	SceUInt32 valueA;
	SceUInt32 valueB;
	const char *textB;
	SceUInt32 countOfA;
} NpCommerce2DatesRow;

extern int npCommerce2ReadTableRowDates0x72(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2DatesRow *item);
extern int npCommerce2InitTableResult0x73(NpCommerce2SmallTableResult *result, const char *data, SceSize size);
typedef struct NpCommerce2DatesRow3 {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	const char *textA;
	SceUInt32 valueA;
	SceUInt64 dateA;
	SceUInt32 valueB;
	SceUInt32 flag;
	SceUInt64 dateB;
	SceUInt64 dateC;
	const char *textB;
	const char *textC;
	const char *textD;
	SceUInt32 countOfA;
	SceUInt32 countOfB;
	SceUInt32 padding;
} NpCommerce2DatesRow3;

typedef struct NpCommerce2ThreeValuesText {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	SceUInt32 valueA;
	SceUInt32 valueB;
	SceUInt32 valueC;
	const char *text;
	SceUInt32 padding;
} NpCommerce2ThreeValuesText;

extern int npCommerce2ReadTableRowDates0x73(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2DatesRow3 *item);
extern int npCommerce2ReadTextValuesItem0x7b(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2ThreeValuesText *item);
extern int npCommerce2InitResult0x74(NpCommerce2Item *result, const char *data, SceSize size);
typedef struct NpCommerce2KindItem {
	SceNpCommerce2CommonData commonData;
	SceUInt32 kind;
	SceUInt32 rawKind;
	SceUInt32 valueA;
	SceUInt32 flag;
	SceUInt32 valueB;
	SceUInt32 valueC;
} NpCommerce2KindItem;

extern int npCommerce2ReadKindItem0x74(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2KindItem *item);
extern int npCommerce2InitBareResult_8101652E(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2InitBareResult_810165F0(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadTextRecord0x61(const NpCommerce2Item *result, NpCommerce2ValueTextItem2 *item);
typedef struct NpCommerce2TextResult {
	SceNpCommerce2CommonData commonData;
	const char *text;
	SceUInt32 padding;
} NpCommerce2TextResult;

extern int npCommerce2InitTextResult0x76(NpCommerce2TextResult *result, const char *data, SceSize size);
extern int npCommerce2InitCountsTextsResult_8101670C(NpCommerce2CountsTextsResult *result, const char *data, SceSize size);
typedef struct NpCommerce2CountResult28 {
	SceNpCommerce2CommonData commonData;
	SceUInt32 countOfA;
	SceUInt32 padding[8];
} NpCommerce2CountResult28;

typedef struct NpCommerce2TableTextResult {
	SceNpCommerce2CommonData commonData;
	NpCommerce2TableHeader table;
	const char *text;
} NpCommerce2TableTextResult;

extern int npCommerce2InitCountResult0x28(NpCommerce2CountResult28 *result, const char *data, SceSize size);
extern int npCommerce2ReadItem0x28Partial(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2Item *item);
extern int npCommerce2InitTableTextResult0x28(NpCommerce2TableTextResult *result, const char *data, SceSize size);
extern int npCommerce2InitBareResult_81016B50(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2InitResult0x38(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2ReadRecord0x38(const NpCommerce2Item *result, SceUInt32 index, const char **record);
extern int npCommerce2ReadTextItem0x39_81014A9A(const NpCommerce2Item *result, SceUInt32 index,
						NpCommerce2TextValueItem *item);
extern int npCommerce2ReadTextItem0x39_81016904(const NpCommerce2Item *result, SceUInt32 index,
						NpCommerce2TextValueItem *item);
extern int npCommerce2ReadItem0x58Of_810118A2(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2ReadItem0x58Of_810119B0(const NpCommerce2Item *result, NpCommerce2Item *item);
extern int npCommerce2InitBareResult_81014AAA(NpCommerce2Item *result, const char *data, SceSize size);
extern int npCommerce2InitBareResult_81014BCE(NpCommerce2Item *result, const char *data, SceSize size);
typedef struct NpCommerce2BigRow {
	SceNpCommerce2CommonData commonData;
	const char *recordId;
	SceUInt32 valueA;
	SceUInt32 kind;
	SceUInt32 valueC;
	SceUInt32 padding;
	SceUInt64 rawA;
	SceUInt64 dateA;
	SceUInt64 dateB;
	SceUInt32 flagA;
	SceUInt64 dateC;
	SceUInt64 dateD;
	SceUInt32 valueD;
	SceUInt32 flagB;
	const char *textA;
	const char *textB;
	const char *textC;
	const char *textD;
	const char *textE;
	const char *textF;
	SceUInt32 valueE;
	SceUInt32 valueF;
	SceUInt64 rawB;
	SceUInt32 countOfA;
	const char *textG;
	const char *textH;
	const char *textI;
	SceUInt32 mark;
	const char *textJ;
	const char *textK;
	SceUInt64 rawC;
	SceUInt32 countOfB;
	SceUInt32 valueG;
} NpCommerce2BigRow;

extern int npCommerce2ReadTableRowBig0x2b(const NpCommerce2Item *result, SceUInt32 index, NpCommerce2BigRow *item);
extern int npCommerce2SetHeaderLocale(char *header, SceSize size, const char *currencyCode, const char *countryCode);
extern int npCommerce2SetHeaderStatus(char *header, SceSize size, SceUInt32 dataLength, SceUInt32 status);
extern int npCommerce2StoreResponse(NpCommerce2Context *ctx, NpCommerce2Request *req, void *buf, SceSize bufSize,
				    SceSize length);
/* reading the store's HTTP responses (http.c) */
#define NP_COMMERCE2_ERROR_NO_RESPONSE		-2141909103	/* 0x80550f91 */
#define NP_COMMERCE2_ERROR_CONTENT_TOO_LONG	-2141909104	/* 0x80550f90 */
extern int npCommerce2GetResponseStatus(int httpRequest, int *nativeBuildVersion);
extern int npCommerce2ReadResponseData(int httpRequest, char *data, SceSize size);
extern int npCommerce2ReadResponseBody(int httpRequest, const char *base, char *data, SceSize size, int *tooLong,
				       int skip);
extern int npCommerce2ForwardCookie(int httpTemplate, int httpConnection, int httpRequest, char *buf, SceSize size);
/* building and sending a store request (sender.c) */
#define NP_COMMERCE2_ERROR_INVALID_TYPE		-2141909119	/* 0x80550f81 */
#define NP_COMMERCE2_ERROR_INVALID_MODE		-2141909098	/* 0x80550f96 */
#define NP_COMMERCE2_ERROR_TEXT_TOO_LONG	-2141909231	/* 0x80550f11 */
struct NpCommerce2QueryKey {
	SceSize length;
	const char *text;
};
extern const struct NpCommerce2QueryKey g_queryKeys[87];
#define NP_COMMERCE2_ERROR_UNSUPPORTED_ARGUMENT	-2141909118	/* 0x80550f82 */
extern SceInt32 sceHttpUriEscape(char *out, SceSize *require, SceSize prepare, const char *in);
extern int npCommerce2UriEscape(char *out, SceSize prepare, const char *in, int length, SceSize *require);
extern int npCommerce2AddCookie(int httpTemplate, int httpConnection, const char *cookie);
extern int npCommerce2WriteTextField(int sending, int httpRequest, int key, const char *text, int notFirst);
extern int npCommerce2WriteNumberField(int sending, int httpRequest, int key, SceUInt32 value, int notFirst);
extern int npCommerce2SendRemCart(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *skuId);
extern int npCommerce2SendGetPay(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, int paymentType);
extern int npCommerce2SendPurPrev(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *password, int quickPurchase, int autoDeposit);
extern int npCommerce2SendTopEdyRes(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *edyReceiptId, int topupResult);
/* a card and its billing address, or an account's address, as the requests send them: the form fields
 * the texts go to (some with their lengths) */
typedef struct NpCommerce2Address {
	const char *paymentMethodId;
	int paymentMethodIdLength;
	const char *holderName;
	int holderNameLength;
	const char *cardNumber;
	SceUInt32 startYear;
	SceUInt32 startMonth;
	SceUInt32 expireYear;
	SceUInt32 expireMonth;
	const char *securityCode;
	const char *issueNumber;
	const char *phoneNumber;
	const char *cpfNumber;
	const char *address1;
	int address1Length;
	const char *address2;
	int address2Length;
	const char *address3;
	int address3Length;
	const char *city;
	int cityLength;
	const char *province;
	int provinceLength;
	const char *postalCode;
	int postalCodeLength;
} NpCommerce2Address;

extern int npCommerce2WritePrefixedField(int sending, int httpRequest, const char * const *prefixes, SceUInt32 count,
					 int key, const char *text, int length, int notFirst);
extern int npCommerce2WriteAddressFields(int sending, int httpRequest, SceUInt64 *total, SceUInt32 kind,
					 const NpCommerce2Address *address, int hasFlag, int flag);
extern int npCommerce2SendRegCC(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    const NpCommerce2Address *address);
extern int npCommerce2SendSetResAddr(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    const NpCommerce2Address *address);
extern int npCommerce2SendGetAddr(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *postalCode);
extern int npCommerce2SendTopupCC(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, SceUInt32 topupAmount);
extern int npCommerce2SendSetLid(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *loginName);
extern int npCommerce2SendVerifyOid(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *psHandle);
extern int npCommerce2SendEventLog(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    int eventType, const char *id, const char *url);
extern int npCommerce2SendSetRrn(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *koreanId1, const char *koreanId2);
extern int npCommerce2SendSetOptIn(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, int scexOptIn, int affiliatesOptIn);
extern int npCommerce2SendSetWalOpt(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, int autoDeposit, int commercePassword);
extern int npCommerce2SendAuthMaster(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    const char *loginName, const char *password);
extern int npCommerce2FormatU64(char *buf, SceSize size, SceUInt32 high, SceUInt32 low, int decimal);
extern int npCommerce2SendGetTranDetail(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, int unused, SceUInt32 transactionIdHigh, SceUInt32 transactionIdLow);
extern int npCommerce2SendGetSrvs(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    SceUInt32 startPosition, SceUInt32 maxCount);
extern int npCommerce2SendGetSrvDetail(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *serviceId, SceUInt32 startPosition, SceUInt32 maxCount);
extern int npCommerce2SendGetSubscr(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *serviceId, SceUInt32 startPosition, SceUInt32 maxCount);
extern int npCommerce2SendVerifyMasterBill(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const NpCommerce2Address *address, int save);
extern int npCommerce2WriteListField(int sending, int httpRequest, int key, const char * const *list, SceUInt32 count,
				     char *buf, SceSize maxLength, int repeatFirst, int notFirst);
extern int npCommerce2SendGetEpw(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern int npCommerce2SendVerifyBill(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    const NpCommerce2Address *address);
extern int npCommerce2SendGetProdList(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char * const *productIds, SceUInt32 productCount);
extern int npCommerce2SendGetProdIds(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    const char *contentId, const char *fileId);
extern int npCommerce2SendGetCat(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    const char *categoryId, const char * const *rewardIds, int hasRewards,
				    SceUInt32 startPosition, SceUInt32 maxCount);
extern int npCommerce2SendGetProd(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    const char *categoryId, const char *productId, const char * const *rewardIds,
				    int hasRewards);
extern int npCommerce2SendGetCountries(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    SceUInt32 version);
extern int npCommerce2SendAddCart(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    const char * const *skuIds, SceUInt32 skuCount, const char * const *rewardIds,
				    SceUInt32 rewardCount);
extern int npCommerce2SendVchrRedPrev(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *voucherCode1, const char *voucherCode2, const char *voucherCode3, int autoDeposit);
extern int npCommerce2SendSetCred(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *loginName, const char *password, SceUInt32 securityQuestion, const char *securityAnswer, int answerLength);
extern int npCommerce2SendSetName(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *firstName, int firstNameLength, const char *lastName, int lastNameLength, const char *firstNameAscii, const char *lastNameAscii, int sex);
extern int npCommerce2SendSetSubCtrl(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *subLoginName, int contentRating, int chatControl, int spendingLimitFlag, SceUInt32 spendingLimit);
extern int npCommerce2SendResetSubPass(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *subLoginName, const char *password);
extern int npCommerce2WriteTransactionCriteria(int sending, int httpRequest, SceUInt64 *total, const char *loginName, SceUInt32 fromYear, SceUInt32 fromMonth, SceUInt32 fromDay, SceUInt32 toYear, SceUInt32 toMonth, SceUInt32 toDay, int timezone);
extern int npCommerce2SendGetTranHist(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *loginName, SceUInt32 fromYear, SceUInt32 fromMonth, SceUInt32 fromDay, SceUInt32 toYear, SceUInt32 toMonth, SceUInt32 toDay, int timezone);
extern int npCommerce2SendRecomProds(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char * const *productIds, SceUInt32 productCount, SceUInt32 startPosition, SceUInt32 maxCount, SceUInt32 recommendationType);
extern int npCommerce2SendSetAccountLang(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char *language);
extern int npCommerce2SendCancelOrder(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, int unused, SceUInt64 transactionId, SceUInt64 orderItemId);
extern int npCommerce2SendGetDrm(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest, const char * const *skuIds, SceUInt32 skuCount, const char *serviceId, const char *rewardIds, SceUInt32 startPosition, SceUInt32 maxCount, SceUInt32 drmContentType, int autoDownload);
/* a search condition: the index of the field it names and its value with the length */
typedef struct NpCommerce2SearchEntry {
	SceUInt32 field;
	const char *value;
	int valueLength;
} NpCommerce2SearchEntry;

extern int npCommerce2WriteSearchFields(int sending, int httpRequest, SceUInt64 *total, SceUInt32 mode,
					SceUInt32 startPosition, SceUInt32 maxCount,
					const NpCommerce2SearchEntry *entries, SceUInt32 count);
extern int npCommerce2SendSrchProd(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest,
				    SceUInt32 startPosition, SceUInt32 maxCount, const NpCommerce2SearchEntry *entries,
				    SceUInt32 count, int unused);
extern int npCommerce2GetEnvironmentName(char *buf, SceSize len);
extern int npCommerce2GetRequestPath(SceUInt32 mode, SceUInt16 type, const char **prefix, const char **name);
extern int npCommerce2CreateHttpRequest(int httpTemplate, int mode, int type, const char *prefix, const char *name,
					int unused, int *httpConnection, int *httpRequest,
					SceULong64 contentLength);
extern int npCommerce2SendHttpRequest(int httpRequest, const void *data, SceSize size);
extern int npCommerce2SendDelSess(int mode, int httpTemplate, int *httpConnection, int type, int *httpRequest);
extern SceUInt64 sceNetNtohll(SceUInt64 net64);
extern int npCommerce2FindNestedRecord(const char *data, SceSize size, SceUInt16 tag, SceUInt16 *length,
				       SceUInt32 *count, int partial);
extern int npCommerce2FindNestedRecordWhole(const char *data, SceSize size, SceUInt16 tag,
					    SceUInt16 *length, SceUInt32 *count);
extern int npCommerce2FindIndexedRecord(const char *data, SceSize size, SceUInt16 tag, SceUInt16 minLength,
					SceUInt32 index, SceUInt16 *length);
extern SceUInt32 sceNetNtohl(SceUInt32 net32);
extern SceUInt16 sceNetNtohs(SceUInt16 net16);

/* the object table (object_table.c, request_table.c) */
extern int npCommerce2AddContext(SceKernelLwMutexWork *lock, NpCommerce2Context *ctx, SceUInt32 *ctxId, int kind);
extern int npCommerce2GetContext(SceKernelLwMutexWork *lock, SceUInt32 ctxId, NpCommerce2Context **ctx, int notRemoved);
extern int npCommerce2ReleaseContext(SceKernelLwMutexWork *lock, NpCommerce2Context *ctx);
extern int npCommerce2UnlinkContext(SceKernelLwMutexWork *lock, SceUInt32 ctxId);
extern int npCommerce2DestroyAllContexts(SceKernelLwMutexWork *lock);
extern int npCommerce2CreateHttpTemplate(int *httpTemplate, int *httpConnection);
extern int npCommerce2DeleteHttpTemplate(int httpTemplate, int httpConnection);
extern int npCommerce2GetRequest(SceKernelLwMutexWork *lock, SceUInt32 reqId, NpCommerce2Request **req);
extern void npCommerce2ReleaseRequest(SceKernelLwMutexWork *lock, NpCommerce2Request *req);
extern int npCommerce2RemoveRequest(SceKernelLwMutexWork *lock, SceUInt32 reqId);
extern int npCommerce2RemoveAllRequests(SceKernelLwMutexWork *lock, SceUInt32 ctxId);
extern int npCommerce2DeleteHttpRequest(int httpRequest);
extern int npCommerce2AbortHttpRequest(int httpRequest);
extern int npCommerce2DeleteShellSlot(int slot);
extern int npCommerce2AbortShellSlot(int slot);
extern NpCommerce2Context *g_contextList;
extern SceUInt32 g_lastContextId;

#define NP_COMMERCE2_ERROR_CTX_MAX_REACHED	SCE_NP_COMMERCE2_ERROR_CTX_MAX

/* set by Init, cleared by Term */
extern int g_initialized;

/* the context and request tables (commerce2.c) */
extern int npCommerce2CreateContext(SceUInt32 version, SceUInt32 *ctxId, int shell);
extern int npCommerce2DestroyContext(SceUInt32 ctxId);
extern int npCommerce2DestroyRequest(SceUInt32 reqId);
extern int npCommerce2AbortRequest(SceUInt32 reqId);
extern int npCommerce2DestroyAllContextsLocked(void);

/* request builders and result readers not understood well enough to name yet; named by address */
extern int npCommerce2GetResultData(SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize);
extern int npCommerce2GetResultByContext(int type, SceUInt32 reqId, void *buf, SceSize bufLen, SceSize *fillSize);
extern int npCommerce2ReadResponseHead(NpCommerce2Context *ctx, int httpRequest, int type, SceUInt8 *status, char *buf,
				       SceUInt32 bufSize, SceSize *headLength);
#if FW_DEVKIT
extern int npCommerce2GetEnvironment(void);
#else
/* the retail build has no function for it: the callers read the setting */
#define npCommerce2GetEnvironment()	g_environmentType
#endif
#if FW_DEVKIT
extern char g_shortText[0x39];
extern char g_longText[0xFA1];
#endif
extern int npCommerce2CreateReqGetProd(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2GetGameProductInfoOfProductResult(const SceNpCommerce2GetProductInfoResult *result,
							SceNpCommerce2GameProductInfo *gameProductInfo);
extern int npCommerce2GetContentRatingInfoAtOfProduct(const NpCommerce2Item *item, SceUInt32 index,
						      SceNpCommerce2ContentRatingInfo *info);
extern int npCommerce2ReadListTexts(const SceNpCommerce2CommonData *item, const char *buf, SceUInt16 length,
				    int kind, const char **textA, const char **textB, const char **textC);
extern int npCommerce2CreateReqAddCart(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqRemCart(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqClearCart(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetCart(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqPurPrev(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqPurch(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetCC(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetProv(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetPay(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetDrm(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetBill(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqRegCC(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetAddr(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetWal(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqTopupCC(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqTopEdy(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqTopEdyRes(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqVchrRedPrev(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqVchrRed(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetResAddr(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqEventLog(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSrchProd(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetCountries(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqBindAccount(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqStartReg(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetSecQ(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSetCred(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSetLid(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqUpdPass(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqVerifyAccountPass(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqVerifyOid(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSetOid(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetName(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSetName(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSetResAddr(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSetRrn(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetOptIn(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSetOptIn(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqAuthMaster(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetBillInfo(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSetSubCtrl(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqResetSubPass(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetWalOpt(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSetWalOpt(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSubmitReg(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqAuthenticate(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqRemPay(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetTranHist(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetTranDetail(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetSrvs(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetSrvDetail(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetSubscr(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqChangeSubscr(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqCancelSubscr(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetCnslAct(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqAcptEula(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqVerifyDob(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqVerifySecAns(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSendPassResetMail(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqVerifyMasterBill(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetEpw(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSendEmailVer(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqCrGuestSess(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqResetPass(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetMasterBill(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSendConsentMail(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetMasterResAddr(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetProdList(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqRecomProds(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqVerifyBill(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqGetProdIds(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqSetAccountLang(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqCancelOrder(SceUInt32 ctxId, SceUInt32 *reqId);
extern int npCommerce2CreateReqCheckAccountEula(SceUInt32 ctxId, SceUInt32 *reqId);

/* the session requests (CreateSession) */
extern int npCommerce2CreateSessionRequest(SceUInt32 ctxId, SceUInt32 *reqId, int version);
extern int npCommerce2StartSessionRequest(SceUInt32 reqId);
extern int npCommerce2GetResult(int type, SceUInt32 reqId, void *buf, SceSize bufLen,
				SceSize *fillSize);

/* the requests to the shell: their first word is their size */
typedef struct NpCommerce2ShellRequestNames {		/* 524 */
	SceUInt32 size;
	char first[259];
	char second[261];
} NpCommerce2ShellRequestNames;

typedef struct NpCommerce2ShellRequestText {		/* 276 */
	SceUInt32 size;
	char text[260];
	int values[3];
} NpCommerce2ShellRequestText;

typedef struct NpCommerce2ShellRequestCodes {		/* 28 and 24 */
	SceUInt32 size;
	char first[4];
	char second[4];
	int values[4];
} NpCommerce2ShellRequestCodes;

typedef struct NpCommerce2ShellRequestPair {		/* 532 */
	SceUInt32 size;
	int value;
	char first[259];
	char second[261];
	int last;
} NpCommerce2ShellRequestPair;

typedef struct NpCommerce2ShellRequestOne {		/* 264 */
	SceUInt32 size;
	char text[260];
} NpCommerce2ShellRequestOne;

/* the shell's store service: an object with a table of functions */
struct NpCommerce2Ipc;
typedef struct NpCommerce2IpcInput {
	const void *data;
	SceSize size;
} NpCommerce2IpcInput;
typedef struct NpCommerce2IpcOutput {
	void *data;
	SceSize size;
	SceSize written;
} NpCommerce2IpcOutput;
typedef struct NpCommerce2IpcVtable {
	void *reserved[5];
	int (*call)(struct NpCommerce2Ipc *service, SceUInt32 op, const NpCommerce2IpcInput *in, SceUInt32 inCount,
		    int *result, NpCommerce2IpcOutput *out, SceUInt32 outCount);
} NpCommerce2IpcVtable;
typedef struct NpCommerce2Ipc {
	const NpCommerce2IpcVtable *vtbl;
} NpCommerce2Ipc;
extern int npCommerce2IpcOp00(NpCommerce2Ipc *service);
extern int npCommerce2IpcOp01(NpCommerce2Ipc *service, void *value);
extern int npCommerce2IpcOp02(NpCommerce2Ipc *service, int value);
extern int npCommerce2IpcOp03(NpCommerce2Ipc *service, int value, void *result);
extern int npCommerce2IpcOp04(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp05(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp06(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp07(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp08(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp09(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp0A(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp0B(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp0C(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp0D(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp0E(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp0F(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp10(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp11(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp12(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp13(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp14(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp15(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp16(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp17(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp18(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp19(NpCommerce2Ipc *service, void *out0, void *out1, void *out2, int in0, void *out3, void *out4, int in1, void *out5, void *out6);
extern int npCommerce2IpcOp1A(NpCommerce2Ipc *service, void *request);
extern int npCommerce2IpcOp1B(NpCommerce2Ipc *service, void *out0, void *out1, int in0, void *out2);
extern int npCommerce2IpcOp1C(NpCommerce2Ipc *service, int value);
extern int npCommerce2IpcOp1D(NpCommerce2Ipc *service, int value, void *result);
extern int npCommerce2IpcOp1E(NpCommerce2Ipc *service, int value);
extern int npCommerce2IpcOp1F(NpCommerce2Ipc *service);

#endif
