/*
 * SceStoreCheckoutPlugin: CheckoutManager & 22-entry background job table
 * (0x8100532C..0x8100BDA4, vtable 0x810A7B5C).
 */
#include "checkout_manager.h"

#include <std/new>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/map>
#include <std/string>
#include <std/vector>
#include <allocator/heap_allocator.h>
#include <common/shared_ptr.h>
#include <framework.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <vsh/app/shell/src/livespace_db/lsdb_keys.h>
#include <shell_svc/shell_util.h>
#include <common/job_call_queue.h>
#include <thread/thread.h>
#include <widget/core/environment.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#include "checkout_analytics.h"
#include "checkout_bgdl.h"
#include "checkout_commerce.h"
#include "checkout_data.h"
#include "checkout_drm.h"
#include "checkout_drm_form.h"
#include "checkout_http.h"
#include "checkout_job_manager.h"
#include "checkout_page_base.h"
#include "checkout_page_controller.h"
#include "checkout_psm.h"
#include "checkout_psm_metadata.h"
#include "checkout_psm_xml.h"
#include "checkout_store_xml.h"
#include "checkout_string.h"
#include "checkout_telephony.h"
#include "checkout_util.h"
#include "checkout_xml.h"

extern "C" {
unsigned long long sce_paf_strtoull(const char *str, char **endptr, int base);
int sceRegMgrSystemParamGetInt(int id, int *buf);
int sceAppMgrContentInstallPeriodStart(void);
int sceAppMgrContentInstallPeriodStop(void);
int sceAppMgrSendSystemEvent(int unk, uint32_t eventId);
int sceAppMgrAppParamGetString(int pid, int param, char *string, SceSize length);
int sceNpCommerce2GetGameProductInfo(const void *result, void *outInfo);
int SceNpCommerce2_9FBF9536(const char *skuId, char *outProductId, size_t maxLen);
int SceNpCommerce2_E77A9E8B(const void *walletResult, uint32_t index, void *outItem);
int SceNpCommerce2_0FFC4396(const void *storeResult, void *outInfo);
int SceNpCommerce2_57A54D3C(const void *dlListResult, uint32_t index, void *outItem);
int SceNpCommon_BBC13621(void);
int SceNpManager_97291707(char *countryCode, char *languageCode);
int SceNpManager_8D7981D4(void);
int SceNpManager_5EB63590(int reqId, int flags, void *outData);
int SceNpManager_80036A44(int reqId);
int SceNpManager_DDF30B0E(char *loginId, char *outBufB, char *outBufC);
int SceNetCtl_C33D7374(int code, void *info);

typedef void *(*CheckoutFbAllocFunc)(SceSize size);
typedef void (*CheckoutFbFreeFunc)(void *ptr);
int SceNpSnsFacebook_8CB58B88(int index, CheckoutFbAllocFunc allocFunc, CheckoutFbFreeFunc freeFunc);
int SceNpSnsFacebook_C15158EE(int index);
int SceNpSnsFacebook_A9C661E9(int index);
int SceNpSnsFacebook_8770E114(int index, int unused);
int SceNpSnsFacebook_9DE0B1BC(int index, int requestId, int value0, const char *pString0,
			      const char *pString1, int value1, const char *pString2,
			      int value2, int value3, int *pResult);
}

extern void shellRegMgrLogError(int errorCode, int showErrorDialog);
#if !FW_TOOL
extern int gameWhiteListDownload(void);
#endif

/* LiveArea icon parameter helpers (0x8103CA22..0x8103CE45, implemented in Wave 5f) */
extern int CheckoutLiveAreaParamInit(const paf::string *onlineId, int langIndex);
extern void CheckoutLiveAreaParamTerm(void);
extern int CheckoutLiveAreaParamGet(int handle, const paf::string *titleId, void *outBuf);

/* -------------------------------------------------------------------------- */
/* Local data layouts verified from IDA disassembly                           */
/* -------------------------------------------------------------------------- */

static const int32_t s_skipAnalyticsErrors[1] = {
	(int32_t)0x80551005u
};

static paf::math::v4 s_defaultBgColor(0.149f, 0.157f, 0.18f, 1.0f);
static paf::math::v4 s_defaultDimmerColor(0.0f, 0.0f, 0.0f, 0.5f);

struct CheckoutGameProductInfoBuf {
	uint8_t header[0x74];
	const char *appInfoXml;
	uint8_t tail[0x68];
};

struct CheckoutWalletInfoListBuf {
	uint8_t header[0x5C];
	uint32_t count;
};

struct CheckoutWalletInfoItemBuf {
	uint8_t header[0x60];
	uint32_t deviceType;
	uint32_t reservedA;
	uint32_t isActivated;
	uint32_t currentCount;
	uint32_t maxCount;
};

struct CheckoutFundingInfoBuf {
	uint8_t header[0x7C];
	uint32_t hasCard;
};

struct CheckoutBillingInfoBuf {
	uint8_t header[0x5C];
	const char *ticketData;
};

struct CheckoutDownloadListResultBuf {
	uint8_t header[0x5C];
	uint32_t startPos;
	uint32_t count;
	uint32_t totalCount;
	uint8_t tail[0x20];
};

struct CheckoutDownloadListItemBuf {
	uint8_t header[0x5C];
	const char *skuId;
	uint8_t padA[0x08];
	uint64_t purchaseDate;
	uint8_t tail[0x18];
};

struct CheckoutDrmContentResultBuf {
	uint8_t header[0x64];
	uint32_t itemCount;
	uint8_t tail[0x20];
};

struct CheckoutBillingOutParam {
	paf::string fieldA;
	paf::string fieldB;
	paf::string fieldC;
	paf::string fieldD;
	paf::string fieldE;
	uint32_t amount;
};

struct CheckoutCreditCardSaveParam {
	const char *cardNumber;
	uint32_t cardNumberLen;
	const char *cardHolder;
	uint32_t cardHolderLen;
	const char *securityCode;
	uint32_t cardType;
	uint32_t expMonth;
	uint32_t expYear;
	uint32_t billingFlags;
	const char *extraA;
	const char *extraB;
	const char *country;
	const char *phone;
	const char *address1;
	uint32_t address1Len;
	const char *address2;
	uint32_t address2Len;
	const char *address3;
	uint32_t address3Len;
	const char *city;
	uint32_t cityLen;
	const char *province;
	uint32_t provinceLen;
	const char *postalCode;
	uint32_t postalCodeLen;
};

typedef char CheckoutCreditCardSaveParamSizeCheck[sizeof(CheckoutCreditCardSaveParam) == 0x64 ? 1 : -1];

struct CheckoutLiveAreaParamBuf {
	uint8_t header[0xC7];
	char iconUrl[0x479];
};

typedef char CheckoutLiveAreaParamBufSizeCheck[sizeof(CheckoutLiveAreaParamBuf) == 0x540 ? 1 : -1];

struct CheckoutBgdlRegisterResult {
	uint8_t header[0x28];
	int64_t requiredSpace;
	uint8_t tail[0x2B0];
};

typedef char CheckoutBgdlRegisterResultSizeCheck[sizeof(CheckoutBgdlRegisterResult) == 0x2E0 ? 1 : -1];

struct CheckoutBgdlRegisterParam {
	uint32_t type;				/* +0x000 */
	uint32_t flags;				/* +0x004 */
	uint8_t headerPad[0x68];		/* +0x008 */
	char downloadUrl[0x800];		/* +0x070 */
	char iconPath[0x100];			/* +0x870 */
	char titleName[0x2D2];			/* +0x970 */
	char contentId[0x34];			/* +0xC42 */
	char entitlementId[0x34];		/* +0xC76 */
	char licensePath[0x80];			/* +0xCAA */
	char loginId[0x40];			/* +0xD2A */
	char skuId[0x3E];			/* +0xD6A */
	uint32_t sdkVersion;			/* +0xDA8 */
	uint32_t modeType;			/* +0xDAC */
	int32_t langIndex;			/* +0xDB0 */
	uint8_t tailPad[0x0C];			/* +0xDB4 */
};

typedef char CheckoutBgdlRegisterParamSizeCheck[sizeof(CheckoutBgdlRegisterParam) == 0xDC0 ? 1 : -1];

struct CheckoutBgdlFgdlParam {
	uint32_t flags;
	uint32_t sdkVersion;
	uint32_t modeType;
	int32_t langIndex;
	char titleId[0x44];
};

typedef char CheckoutBgdlFgdlParamSizeCheck[sizeof(CheckoutBgdlFgdlParam) == 0x54 ? 1 : -1];

struct CheckoutBgdlAutoDownloadParam {
	char contentId[0x34];
	char titleName[0x101];
	char iconPath[0x103];
	uint64_t contentSize;
	uint64_t purchaseDate;
};

typedef char CheckoutBgdlAutoDownloadParamSizeCheck[sizeof(CheckoutBgdlAutoDownloadParam) == 0x248 ? 1 : -1];

struct CheckoutIoDevctlSizeInfo {
	uint8_t header[0x10];
	uint32_t clusterSize;
	uint32_t reserved;
};

/* -------------------------------------------------------------------------- */
/* ShellUtil lock guard (inlined in Jobs 7, 13, 18; handler 0x81077EB8)       */
/* -------------------------------------------------------------------------- */

struct CheckoutShellUtilLockGuard {
	int lockType;
	paf::thread::Mutex *mutex;
	paf::thread::Cond *cond;
	int32_t eventResult;

	static void EventHandler(int result, int event, int param, void *userData)
	{
		CheckoutShellUtilLockGuard *self = static_cast<CheckoutShellUtilLockGuard *>(userData);
		(void)param;
		paf::thread::Mutex *mtx = self->mutex;
		mtx->Lock();
		if (event == 1 || event == 2) {
			self->eventResult = result;
			self->cond->NotifyAll();
		}
		mtx->Unlock();
	}

	explicit CheckoutShellUtilLockGuard(int type)
		: lockType(type), mutex(NULL), cond(NULL), eventResult(0)
	{
		mutex = new paf::thread::Mutex("SceVshStoreCheckoutWaitShellUtil", NULL);
		cond = new paf::thread::Cond(*mutex, "SceVshStoreCheckoutWaitShellUtil", NULL);
		bool done = false;
		do {
			mutex->Lock();
			if (sceShellUtilRegisterEventHandler(EventHandler, this) < 0) {
				mutex->Unlock();
				break;
			}
			if (sceShellUtilLock(lockType) < 0) {
				mutex->Unlock();
				break;
			}
			cond->Wait(0);
			if (sceShellUtilRegisterEventHandler(NULL, NULL) < 0) {
				mutex->Unlock();
				break;
			}
			if (eventResult == 0)
				done = true;
			mutex->Unlock();
		} while (!done);
	}

	~CheckoutShellUtilLockGuard()
	{
		bool done = false;
		do {
			mutex->Lock();
			if (sceShellUtilRegisterEventHandler(EventHandler, this) < 0) {
				mutex->Unlock();
				break;
			}
			if (sceShellUtilUnlock(lockType) < 0) {
				mutex->Unlock();
				break;
			}
			cond->Wait(0);
			if (sceShellUtilRegisterEventHandler(NULL, NULL) < 0) {
				mutex->Unlock();
				break;
			}
			if (eventResult == 0)
				done = true;
			mutex->Unlock();
		} while (!done);

		if (mutex != NULL)
			delete mutex;
		if (cond != NULL)
			delete cond;
	}
};

/* -------------------------------------------------------------------------- */
/* Custom dialog handlers (vtables 0x810A7BBC, 0x810A7BD4, 0x810A7BEC)        */
/* -------------------------------------------------------------------------- */

class CheckoutLegalAcceptRedeemCallback : public CheckoutLegalDialogCallbackBase {
public:
	explicit CheckoutLegalAcceptRedeemCallback(CheckoutManager *manager)
		: m_manager(manager)
	{
	}
	virtual ~CheckoutLegalAcceptRedeemCallback() {}
	virtual void OnAccept();
	virtual void OnCancel();

	CheckoutManager *m_manager;
};

class CheckoutLegalAcceptPreorderCallback : public CheckoutLegalDialogCallbackBase {
public:
	explicit CheckoutLegalAcceptPreorderCallback(CheckoutManager *manager)
		: m_manager(manager)
	{
	}
	virtual ~CheckoutLegalAcceptPreorderCallback() {}
	virtual void OnAccept();

	CheckoutManager *m_manager;
};

class CheckoutLegalAcceptPurchaseCallback : public CheckoutLegalDialogCallbackBase {
public:
	CheckoutLegalAcceptPurchaseCallback(CheckoutManager *manager, int32_t dialogType)
		: m_manager(manager), m_dialogType(dialogType)
	{
	}
	virtual ~CheckoutLegalAcceptPurchaseCallback() {}
	virtual void OnAccept();

	CheckoutManager *m_manager;
	int32_t m_dialogType;
};

/* -------------------------------------------------------------------------- */
/* Forward declarations of 22-entry job table                                 */
/* -------------------------------------------------------------------------- */

struct CheckoutJobEntry {
	int (*run)(paf::job::JobItem *item, CheckoutManager *manager);
	void (*finish)(paf::job::JobItem *item, CheckoutManager *manager, int result);
};

__attribute__((noinline)) static int CheckoutGetDownloadFlowType();
static int Job00_SessionInitRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job00_SessionInitFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job01_SessionTermRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job01_SessionTermFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int FetchPsmCartMetadata(paf::job::JobItem *item, CheckoutManager *manager);
static int Job02_AddCartRun(paf::job::JobItem *item, CheckoutManager *manager);
__attribute__((noinline))
static bool HasPreorderWithLegal2(CheckoutManager *manager);
static void Job02_AddCartFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job03_GetCartRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job03_GetCartFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static void OnPasswordDialogOpenCallback(void *userData);
static int Job04_CheckActivationRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job04_CheckActivationFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static void Job05_CheckActivationFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job06_GetStoreInfoRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job06_GetStoreInfoFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job07_CheckoutCartRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job07_CheckoutCartFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job08_PostActivityRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job08_PostActivityFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job09_PostFacebookRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job09_PostFacebookFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int LoadPsmDownloadList(paf::job::JobItem *item, CheckoutManager *manager);
static int Job10_GetDownloadListRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job10_GetDownloadListFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job11_RefreshDownloadListRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job11_RefreshDownloadListFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job12_CheckVoucherRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job12_CheckVoucherFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job13_RedeemVoucherRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job13_RedeemVoucherFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job14_GetFundingInfoRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job14_GetFundingInfoFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job15_FundWalletRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job15_FundWalletFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job16_LookupPostalCodeRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job16_LookupPostalCodeFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job17_SaveCreditCardRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job17_SaveCreditCardFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static bool DownloadPsmLiveAreaIcon(CheckoutManager *manager, const paf::string &contentId,
				    const char *fileName, paf::string *outUrl);
static int Job18_StartDownloadRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job18_StartDownloadFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job19_RequestFgdlRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job19_RequestFgdlFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job20_DeleteCartRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job20_DeleteCartFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);
static int Job21_AutoDownloadRun(paf::job::JobItem *item, CheckoutManager *manager);
static void Job21_AutoDownloadFinish(paf::job::JobItem *item, CheckoutManager *manager, int result);

static const CheckoutJobEntry s_jobTable[22] = {
	{ Job00_SessionInitRun,		Job00_SessionInitFinish },
	{ Job01_SessionTermRun,		Job01_SessionTermFinish },
	{ Job02_AddCartRun,		Job02_AddCartFinish },
	{ Job03_GetCartRun,		Job03_GetCartFinish },
	{ Job04_CheckActivationRun,	Job04_CheckActivationFinish },
	{ Job04_CheckActivationRun,	Job05_CheckActivationFinish },
	{ Job06_GetStoreInfoRun,	Job06_GetStoreInfoFinish },
	{ Job07_CheckoutCartRun,	Job07_CheckoutCartFinish },
	{ Job08_PostActivityRun,	Job08_PostActivityFinish },
	{ Job09_PostFacebookRun,	Job09_PostFacebookFinish },
	{ Job10_GetDownloadListRun,	Job10_GetDownloadListFinish },
	{ Job11_RefreshDownloadListRun,	Job11_RefreshDownloadListFinish },
	{ Job12_CheckVoucherRun,	Job12_CheckVoucherFinish },
	{ Job13_RedeemVoucherRun,	Job13_RedeemVoucherFinish },
	{ Job14_GetFundingInfoRun,	Job14_GetFundingInfoFinish },
	{ Job15_FundWalletRun,		Job15_FundWalletFinish },
	{ Job16_LookupPostalCodeRun,	Job16_LookupPostalCodeFinish },
	{ Job17_SaveCreditCardRun,	Job17_SaveCreditCardFinish },
	{ Job18_StartDownloadRun,	Job18_StartDownloadFinish },
	{ Job19_RequestFgdlRun,		Job19_RequestFgdlFinish },
	{ Job20_DeleteCartRun,		Job20_DeleteCartFinish },
	{ Job21_AutoDownloadRun,	Job21_AutoDownloadFinish }
};

class JobCheckoutMain : public paf::job::JobItem {
public:
	JobCheckoutMain(int32_t jobIndex, CheckoutManager *manager)
		: paf::job::JobItem("JobCheckoutMain", NULL),
		  m_jobIndex(jobIndex),
		  m_manager(manager)
	{
	}
	virtual ~JobCheckoutMain() {}

	virtual int Run()
	{
		return s_jobTable[m_jobIndex].run(this, m_manager);
	}

	virtual void Finish(int result)
	{
		if (m_manager != NULL && m_manager->m_activeJob.get() == this) {
			m_manager->m_activeJob.reset();
		}
		s_jobTable[m_jobIndex].finish(this, m_manager, result);
	}

	int32_t m_jobIndex;
	CheckoutManager *m_manager;
};

static void *CheckoutFbAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

static void CheckoutFbFree(void *ptr)
{
	sce_paf_free(ptr);
}

/* -------------------------------------------------------------------------- */
/* CheckoutManager core methods (0x8100532C..0x810061F3)                      */
/* -------------------------------------------------------------------------- */

CheckoutManager::CheckoutManager(paf::Plugin *plugin, uint32_t ctxId, uint32_t sessionId,
				 paf::memory::HeapAllocator *heapAllocator,
				 paf::graph::SurfacePool *surfacePool,
				 paf::graph::SurfacePool *textSurfacePool,
				 void *heapBuf, int32_t heapBufSize, int32_t mode)
	: m_state(0),
	  m_subState(0),
	  m_lastError(0),
	  m_isCanceling(false),
	  m_isAborted(false),
	  m_requestData(NULL),
	  m_responseData(NULL),
	  m_resultCallback(NULL),
	  m_bgColor(s_defaultBgColor),
	  m_dimmerColor(s_defaultDimmerColor),
	  m_commerceClient(NULL),
	  m_drmClient(NULL),
	  m_pageController(NULL),
	  m_imageLoader(NULL),
	  m_eventJobManager(NULL),
	  m_storeXmlParser(NULL),
	  m_activeJob(),
	  m_jobQueue("SceStoreCheckoutJob", NULL),
	  m_flagA(false),
	  m_flagB(false),
	  m_flagC(false),
	  m_flagD(false),
	  m_imageAllocator(heapAllocator),
	  m_surfacePool(surfacePool),
	  m_textSurfacePool(textSurfacePool),
	  m_resultCode(-1)
{
	(void)heapBufSize;
	m_activeJob.reset();
	g_checkoutMode = (uint32_t)mode;
	if (mode == 0x100) {
		m_imageAllocator = new paf::memory::HeapAllocator(
			heapBuf, 0x80000, "SceStoreCheckoutHeapAllocator", NULL);
	}
	if (m_surfacePool == NULL) {
		m_surfacePool = plugin->m_surface_pool;
	}
	CheckoutSetHeapContext(m_imageAllocator);
	if (g_checkoutMode != 0) {
		m_commerceClient = new CheckoutCommerceClient(
			(void *)(uintptr_t)ctxId, (const char *)(uintptr_t)sessionId);
	}
	m_drmClient = new CheckoutDrmClient();
	m_eventJobManager = new CheckoutEventJobManager(this);
	m_pageController = new CheckoutPageController(this);
	m_imageLoader = new CheckoutImageLoader(this);
	m_storeXmlParser = new CheckoutStoreXmlParser();
	CheckoutTelephonyInit();
	CheckoutTelephonyTerm();
	CheckoutPageBase::SetContext(plugin, this);
	CheckoutAnalyticsManager::GetInstance()->SetManager(this);
}

void CheckoutManager::Cleanup()
{
	if (m_state == 0) {
		CheckoutPageBase::ClearContext();
		if (m_storeXmlParser != NULL) {
			delete m_storeXmlParser;
			m_storeXmlParser = NULL;
		}
		if (m_imageLoader != NULL) {
			delete m_imageLoader;
			m_imageLoader = NULL;
		}
		if (m_pageController != NULL) {
			delete m_pageController;
			m_pageController = NULL;
		}
		if (m_eventJobManager != NULL) {
			delete m_eventJobManager;
			m_eventJobManager = NULL;
		}
		if (m_drmClient != NULL) {
			delete m_drmClient;
			m_drmClient = NULL;
		}
		if (m_commerceClient != NULL) {
			delete m_commerceClient;
			m_commerceClient = NULL;
		}
		if (g_checkoutMode == 0x100) {
			if (m_imageAllocator != NULL) {
				delete m_imageAllocator;
				m_imageAllocator = NULL;
			}
		}
		CheckoutAnalyticsManager::GetInstance()->DestroyInstance();
		m_state = 3;
	}
}

CheckoutManager::~CheckoutManager()
{
	Cleanup();
}

void CheckoutManager::ReportError(int32_t errorCode)
{
	if (errorCode != (int32_t)0x80550F10u) {
		bool skipAnalytics = false;
		for (int i = 0; i < 1; ++i) {
			if (errorCode == s_skipAnalyticsErrors[i]) {
				skipAnalytics = true;
				break;
			}
		}
		if (!skipAnalytics) {
			paf::common::SharedPtr<paf::job::JobItem> job(new CheckoutAnalyticsJob(errorCode));
			CheckoutAnalyticsManager::GetInstance()->PostJob(job);
		}
		CheckoutSessionData *session = CheckoutGetSessionData();
		session->state = (uint32_t)errorCode;
		int32_t pageType = m_pageController->GetCurrentPageType();
		int32_t eventId = m_pageController->GetPageEventId(pageType);
		CheckoutGetSessionData()->errorCode = eventId;
		m_pageController->PushPage(0x200);
	}
}

void CheckoutManager::StartJob(int32_t jobIndex)
{
	if (m_activeJob.get() != NULL)
		return;

	paf::common::SharedPtr<paf::job::JobItem> job(new JobCheckoutMain(jobIndex, this));
	m_activeJob = job;
	m_jobQueue.Enqueue(m_activeJob);
	if (m_activeJob.get() != NULL && jobIndex != 11) {
		CheckoutPageBase::IncBusyCount();
	}
}

void CheckoutManager::Start(int32_t action, CheckoutStartParam *param)
{
	int regBuf = 0;
	if (sceRegMgrSystemParamGetInt(0x0089C9CF, &regBuf) == 0 && regBuf != 0) {
		m_state = 1;
		g_checkoutDialogType = (uint32_t)action;
		m_subState = 0;
		m_pageController->PushPage(0x209);
		return;
	}

	paf::ui::Environment *env = paf::Framework::Instance()->GetEnvironmentInstance();
	if (env != NULL && ScePafWidget_A6B659BB(env, 0)) {
		paf::ui::EntryRange range;
		int32_t prio = CheckoutPageBase::s_plugin->m_draw_priority;
		range.m_first = (uint32_t)(prio - 3);
		range.m_last = (uint32_t)prio;
		ScePafWidget_094DF388(env, &range);
	}

	if (m_state != 0)
		return;

	g_checkoutDialogType = (uint32_t)action;
	switch (g_checkoutMode) {
	case 0x100:
		param->type = 3;
		break;
	case 2:
		param->type = 6;
		break;
	case 0:
		param->type = 1;
		break;
	default:
		break;
	}

	g_checkoutSdkVersion = param->sdkVersion;
	g_checkoutFlags = param->flags;
	g_checkoutApiType = param->type;
	g_checkoutSkuIdList = param->skuIds;
	g_checkoutSkuIdCount = param->skuCount;
	g_checkoutProductIdList = param->productIds;
	g_checkoutProductIdCount = param->productCount;
	g_checkoutEntitlementIds = param->entitlementIds;

	if (action != 5 && action != 12) {
		param->serviceId = NULL;
	}
	g_checkoutServiceId = param->serviceId;

	if (g_checkoutDialogType == 3 && (g_checkoutFlags & 0x10000000u) != 0) {
		g_checkoutExtraA = param->extraA;
	} else {
		param->extraA = NULL;
		param->extraB = NULL;
		param->extraC = NULL;
		g_checkoutExtraA = NULL;
	}
	g_checkoutExtraB = param->extraB;
	g_checkoutExtraC = param->extraC;

	m_requestData = param->flagPtr;
	m_responseData = param->stringPtr;
	m_state = 1;
	if (m_commerceClient != NULL) {
		m_subState = m_commerceClient->SetVersion(param->type);
	}

	if (g_checkoutMode == 0x100) {
		uint32_t sdkVer = param->sdkVersion;
		bool badArg = false;
		if (action == 1 && (param->skuIds == NULL || param->skuCount == 0 || param->skuCount > 16)) {
			badArg = true;
		}
		if (action == 5 && (param->skuIds == NULL || param->skuCount == 0 || param->skuCount > 16) &&
		    param->serviceId == NULL) {
			badArg = true;
		}
		if (badArg) {
			if (sdkVer < 0x1500000u)
				m_subState = (int32_t)0x80102202u;
			else
				m_subState = (int32_t)0x80102282u;
		}
		if (sdkVer >= 0x1600000u && action == 12 && param->serviceId != NULL) {
			m_subState = (int32_t)0x80102282u;
		}
		CheckoutReportTelemetry();
	}

	int parentalVal = 0;
	int ret = sceRegMgrSystemParamGetInt(0x0051F6AE, &parentalVal);
	if (ret == 0 && parentalVal == 2) {
		m_subState = (int32_t)0x8010228Bu;
	} else if (ret < 0 && ret != (int32_t)0x800D000Eu) {
		m_subState = ret;
		if (g_checkoutMode != 0x100) {
			shellRegMgrLogError(ret, 1);
		}
	}

	m_flagA = false;
	m_flagB = (g_checkoutFlags & 0x80000000u) != 0;
	if (m_subState != 0) {
		ReportError(m_subState);
	} else if (g_checkoutMode == 0x100 && SceNpCommon_BBC13621() != 0 &&
		   (action == 1 || action == 5) &&
		   param->skuIds != NULL && param->skuCount >= 1 && param->skuCount <= 16) {
		m_pageController->PushPage(0x202);
	} else {
		StartJob(0);
	}
}

void CheckoutManager::ClosePasswordDialog()
{
	if (m_pageController->m_currentPage != NULL) {
		m_pageController->m_currentPage->CloseSubDialog();
	}
}

void CheckoutManager::FinishSession()
{
	paf::inputdevice::Unlock(0x7Fu);
	int32_t errDetail = 0;
	if (m_lastError == (int32_t)0x80102203u) {
		errDetail = (int32_t)CheckoutGetSessionData()->state;
	}
	m_state = 0;
	m_requestData = NULL;
	m_responseData = NULL;
	g_checkoutDialogType = 0;
	g_checkoutApiType = 0;
	g_checkoutSkuIdList = NULL;
	g_checkoutSkuIdCount = 0;
	g_checkoutProductIdList = NULL;
	g_checkoutProductIdCount = 0;
	g_checkoutServiceId = NULL;
	g_checkoutExtraA = NULL;
	g_checkoutExtraB = NULL;
	g_checkoutExtraC = NULL;

	CheckoutResetSessionInfo();
	CheckoutDestroyAllData();

	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;

	if (m_pageController->m_currentPage != NULL) {
		m_pageController->m_currentPage->CloseSubDialog();
	}
	m_pageController->CloseBgPage();
	m_pageController->CloseHeaderPage();
	m_pageController->CloseSubPage();

	paf::ui::Environment *env = paf::Framework::Instance()->GetEnvironmentInstance();
	if (env != NULL && ScePafWidget_A6B659BB(env, 0)) {
		const paf::ui::EntryRange *found = NULL;
		if (ScePafWidget_F5842A6B(env, (uint32_t)CheckoutPageBase::s_plugin->m_draw_priority, &found) == 0) {
			paf::vector<paf::ui::EntryRange>::iterator it(const_cast<paf::ui::EntryRange *>(found));
			paf::vector<paf::ui::EntryRange>::iterator next = it;
			++next;
			env->m_entry_ranges.erase(it, next);
		}
	}

	typedef void (*CheckoutResultCallback)(int32_t, int32_t);
	CheckoutResultCallback cb = reinterpret_cast<CheckoutResultCallback>(m_resultCallback);
	if (cb != NULL) {
		cb(m_lastError, errDetail);
	}
}

void CheckoutManager::CancelCurrentJob()
{
	if (m_commerceClient != NULL) {
		m_commerceClient->Abort();
	}
	if (m_activeJob.get() != NULL) {
		m_activeJob->Cancel();
		m_activeJob.reset();
	}
}

void CheckoutManager::Abort(int32_t reason, bool flag)
{
	if (m_state == 1 || flag) {
		paf::inputdevice::Lock(0x7Fu);
		m_lastError = reason;
		CancelCurrentJob();
		m_imageLoader->Cancel();
		m_imageLoader->ClearCache(true);
		m_pageController->ClearStack();
		if (m_eventJobManager != NULL) {
			m_eventJobManager->Cancel();
		}
		if (CheckoutAnalyticsManager::GetInstance() != NULL) {
			CheckoutAnalyticsManager::GetInstance()->ClearQueue();
		}
		m_state = 2;
		if (m_subState != 0) {
			FinishSession();
		} else {
			StartJob(1);
		}
	}
}

void CheckoutManager::Stop()
{
	Cleanup();
}

void CheckoutManager::DispatchAction()
{
	switch (g_checkoutDialogType) {
	case 1:
		if (g_checkoutMode == 0x100) {
			StartJob(2);
		} else {
			StartJob(3);
		}
		break;
	case 2:
		StartJob(2);
		break;
	case 3:
		if ((g_checkoutFlags & 0x40000000u) != 0 || (g_checkoutFlags & 0x20000000u) != 0) {
			StartJob(2);
		} else if ((g_checkoutFlags & 0x10000000u) != 0) {
			CheckoutGetDownloadData()->m_state = 1;
			uint32_t netInfo[64];
			sce_paf_memset(netInfo, 0, sizeof(netInfo));
			if (SceNetCtl_C33D7374(2, netInfo) == 0 && netInfo[0] == 2 &&
			    CheckoutTelephonyIsLimited()) {
				m_pageController->PushPage(0x208);
			} else {
				m_pageController->PushPage(0x101);
			}
		} else {
			StartJob(10);
		}
		break;
	case 5:
		if ((g_checkoutFlags & 0x80000000u) != 0) {
			StartJob(10);
		} else {
			m_pageController->PushPage(0x102);
			StartJob(11);
		}
		break;
	case 6:
		if ((g_checkoutPaymentMethodFlags & 1u) != 0 ||
		    (g_checkoutPaymentMethodFlags & 2u) == 0) {
			m_pageController->PushPage(0x400);
		} else {
			m_pageController->PushPage(0x402);
		}
		break;
	case 7:
		if (g_checkoutMode == 0x100) {
			m_pageController->ClearStack();
		}
		{
			CheckoutDetailData *detail = CheckoutGetDetailData();
			if (detail != NULL && detail->optionMode == 1) {
				if (!m_storeXmlParser->HasLegalText(5) ||
				    (g_checkoutFlags & 0x2000000u) != 0 ||
				    (g_checkoutDialogType == 3 && (g_checkoutFlags & 0x40000000u) != 0)) {
					StartJob(13);
				} else {
					CheckoutLegalAcceptRedeemCallback *cb =
						new CheckoutLegalAcceptRedeemCallback(this);
					m_pageController->PushCustomDialog(4, (int32_t)(intptr_t)cb);
				}
			} else {
				m_pageController->PushPage(0x402);
			}
		}
		break;
	case 8:
		StartJob(14);
		break;
	case 9:
		m_pageController->OpenPaymentEntryPage();
		break;
	case 12:
		if (g_checkoutMode == 0x100) {
			StartJob(19);
		} else {
			ReportError((int32_t)0x80102282u);
		}
		break;
	default:
		ReportError((int32_t)0x80102282u);
		break;
	}
}

void CheckoutManager::EnqueueJob(paf::common::SharedPtr<paf::job::JobItem> job)
{
	if (job.get() != NULL) {
		m_jobQueue.Enqueue(job);
	}
}

bool CheckoutManager::IsRunningJob11()
{
	JobCheckoutMain *job = static_cast<JobCheckoutMain *>(m_activeJob.get());
	return job != NULL && job->m_jobIndex == 11;
}

bool CheckoutManager::OnExit()
{
	m_jobQueue.CancelAllItems();
	m_jobQueue.WaitEmpty();
	return true;
}

bool CheckoutManager::HasPasswordDialog()
{
	if (m_pageController->m_currentPage != NULL) {
		return m_pageController->m_currentPage->IsSubDialogOpen();
	}
	return false;
}

void CheckoutManager::OnClosePasswordDialogCallback(void *userData)
{
	CheckoutManager *manager = static_cast<CheckoutManager *>(userData);
	if (manager != NULL && manager->m_pageController->m_currentPage != NULL) {
		manager->m_pageController->m_currentPage->CloseSubDialog();
	}
}

void CheckoutManager::ReportErrorWrapper(int32_t errorCode)
{
	ReportError(errorCode);
}

void CheckoutManager::ShowAddFundsPrompt()
{
	CommonGuiLayoutDialogParam param;
	param.text = CheckoutPageBase::GetString(0x376AAC43u);
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.wait = true;
	param.resourcePlugin = CheckoutPageBase::s_plugin;
	if (SceCommonGuiDialog_CCFCD9A6(&param) == 4) {
		StartJob(14);
	}
}

/* -------------------------------------------------------------------------- */
/* 22-entry job table implementations & helpers (0x810061F4..0x8100BCE7)      */
/* -------------------------------------------------------------------------- */

__attribute__((noinline)) static int CheckoutGetDownloadFlowType()
{
	if (g_checkoutDialogType == 5)
		return 5;
	if (g_checkoutDialogType == 3) {
		if ((g_checkoutFlags & 0x10000000u) != 0)
			return 1;
		if ((g_checkoutFlags & 0x40000000u) != 0 || (g_checkoutFlags & 0x20000000u) != 0)
			return 3;
		return 4;
	}
	return 2;
}

static int Job00_SessionInitRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	int ret = 0;
	if (((g_checkoutFlags & 0x8000000u) != 0 || g_checkoutDialogType == 12) &&
	    g_checkoutMode == 0x100) {
		ret = sceAppMgrContentInstallPeriodStart();
		if (ret < 0) {
			if (ret == (int32_t)0x80800041u || ret == (int32_t)0x80010010u) {
				manager->m_isCanceling = true;
				ret = (int32_t)0x80102204u;
			}
			return ret;
		}
		manager->m_isAborted = true;
	}

	if (g_checkoutMode == 2) {
		if (manager->m_commerceClient == NULL)
			return ret;
		uint8_t sessionBuf[112];
		ret = manager->m_commerceClient->GetSessionInfo(sessionBuf);
		if (ret < 0 || item->IsCanceled())
			return ret;
		CheckoutLoadSessionInfoB(sessionBuf);
	} else if ((g_checkoutDialogType == 9 && g_checkoutMode == 0) ||
		   (g_checkoutSdkVersion >= 0x2000000u && g_checkoutDialogType == 12 &&
		    g_checkoutMode == 0x100)) {
		if (!(g_checkoutSdkVersion >= 0x2000000u && g_checkoutDialogType == 12 &&
		      g_checkoutMode == 0x100)) {
			char country[4];
			char lang[8];
			ret = SceNpManager_97291707(country, lang);
			if (ret < 0 || item->IsCanceled())
				return ret;
			CheckoutSetCountryAndLanguage(country, lang);
		}
	} else {
		if (manager->m_commerceClient == NULL)
			return ret;
		uint8_t sessionBuf[96];
		ret = manager->m_commerceClient->CreateSession(sessionBuf);
		if (ret < 0 || item->IsCanceled())
			return ret;
		ret = CheckoutLoadSessionInfoA(sessionBuf);
		if (ret < 0)
			return ret;
	}

	ret = CheckoutGetNpEnv();
	if (ret >= 0 &&
	    !(g_checkoutSdkVersion >= 0x2000000u && g_checkoutDialogType == 12 &&
	      g_checkoutMode == 0x100)) {
		manager->m_storeXmlParser->FetchGlobal(g_checkoutNpEnv, g_checkoutSessionCountry);
		g_checkoutPsmTitleId = manager->m_storeXmlParser->m_psmTitleIdPrefix;
		ret = manager->m_storeXmlParser->FetchLegalText(g_checkoutNpEnv, g_checkoutSessionCountry);
	}
	return ret;
}

static void Job00_SessionInitFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (item->IsCanceled())
		return;

	if (result != 0) {
		if (manager->m_isCanceling) {
			manager->Abort(result, false);
		} else {
			manager->ReportError(result);
		}
		return;
	}

	if (g_checkoutSdkVersion >= 0x2000000u && g_checkoutDialogType == 12 &&
	    g_checkoutMode == 0x100) {
		CheckoutPageBase::SetLocale((Locale)CheckoutPageBase::GetPluginLocale());
	} else {
		CheckoutPageBase::SetLocale((Locale)CheckoutGetLanguageIndex());
	}

	if (g_checkoutMode == 0x100 &&
	    !(g_checkoutSdkVersion >= 0x2000000u && g_checkoutDialogType == 12) &&
	    (g_checkoutSessionAccountFlags & 2u) != 0) {
		paf::wstring msg(L"");
		CheckoutPageBase::GetCountryLegalMessage(msg);
		if (msg.empty() || CheckoutPageBase::OpenLegalDialog(msg) == 2) {
			manager->DispatchAction();
		}
	} else {
		manager->DispatchAction();
	}
}

static int Job01_SessionTermRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	(void)item;
	if (manager->m_commerceClient == NULL)
		return 0;

	if (manager->m_flagA) {
		manager->m_commerceClient->ClearCart();
	}
	if (g_checkoutMode != 2 && g_checkoutMode != 0) {
		manager->m_commerceClient->TerminateSession();
	}
	if (((g_checkoutFlags & 0x8000000u) != 0 || g_checkoutDialogType == 12) &&
	    g_checkoutMode == 0x100 && manager->m_isAborted) {
		if (sceAppMgrContentInstallPeriodStop() < 0)
			return (int32_t)0x80102201u;
	}
	return 0;
}

static void Job01_SessionTermFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (!item->IsCanceled() && result != 0) {
		manager->m_lastError = result;
	}
	manager->FinishSession();
}

static int FetchPsmCartMetadata(paf::job::JobItem *item, CheckoutManager *manager)
{
	CheckoutCartData *cart = CheckoutGetCartData();
	paf::vector<CheckoutCartItem *> items(cart->m_items);
	cart->m_reservedFlag = 0;
	cart->m_requiredSpace = 0;

	int ret = 0;
	for (paf::vector<CheckoutCartItem *>::iterator it = items.begin(); it != items.end(); ++it) {
		CheckoutCartItem *cartItem = *it;
		CheckoutPsmAppInfoParser appInfo;
		CheckoutPsmMetadataParser metadata;

		char productId[52];
		SceNpCommerce2_9FBF9536(cartItem->skuId.c_str(), productId, 49);
		paf::string titleId = CheckoutPsmExtractTitleId(productId);

		uint32_t flagVal = 0;
		uint8_t prodResult[124];
		ret = manager->m_commerceClient->GetProductInfo(NULL, productId, (uint32_t)(uintptr_t)&flagVal, 0, prodResult);
		if (ret < 0 || item->IsCanceled())
			return ret;

		CheckoutGameProductInfoBuf prodInfo;
		ret = sceNpCommerce2GetGameProductInfo(prodResult, &prodInfo);
		if (ret < 0 || item->IsCanceled())
			return ret;

		appInfo.Parse(prodInfo.appInfoXml);

		if (g_checkoutMode == 0x100) {
			metadata.Fetch(g_checkoutNpEnv, titleId.c_str(), appInfo.m_appVersion.c_str(),
				       manager->m_storeXmlParser->m_psmContentRatingType);

			paf::string baseUrl = CheckoutFormatString(
				"http://psm-image.%s.dl.playstation.net/psm/s/", g_checkoutNpEnv);
			paf::string logoUrl = baseUrl + metadata.m_ratingLogo;
			cartItem->contentId = CheckoutSecureString(logoUrl);
			cartItem->entitlementIds.clear();
			cartItem->description = CheckoutSecureWString(paf::wstring(L""));

			paf::vector<paf::string> descriptors = metadata.m_contentDescriptors;
			for (paf::vector<paf::string>::iterator dit = descriptors.begin();
			     dit != descriptors.end(); ++dit) {
				paf::string descUrl = baseUrl + *dit;
				cartItem->entitlementIds.push_back(CheckoutSecureString(descUrl));
			}
			cartItem->ratingSystem = (uint32_t)metadata.m_defaultRatingType;
		}

		uint64_t pkgSize = sce_paf_strtoull(appInfo.m_packageSize.c_str(), NULL, 10);
		if (!cart->m_hasDiscount && pkgSize > cart->m_freeSpaceLimit) {
			cart->m_hasDiscount = true;
		}
		cart->m_requiredSpace += pkgSize;
		cart->m_reservedFlag = 1;
	}
	return ret;
}

static int Job02_AddCartRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	if (manager->m_commerceClient == NULL)
		return 0;

	uint8_t resultBuf[100];
	int ret = manager->m_commerceClient->GetCategoryContents(
		(const char *)(uintptr_t)g_checkoutSkuIdList,
		g_checkoutSkuIdCount,
		(uint32_t)(uintptr_t)g_checkoutProductIdList,
		g_checkoutProductIdCount,
		resultBuf);
	manager->m_flagA = true;
	if (ret >= 0 && !item->IsCanceled()) {
		ret = CheckoutLoadCartFromCheckoutResult(resultBuf);
		CheckoutCartData *cart = CheckoutGetCartData();
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			paf::string prefix = g_checkoutPsmTitleId;
			if (CheckoutPsmIsInTitleList((*it)->skuId.c_str(), prefix.c_str()) != 0) {
				ret = FetchPsmCartMetadata(item, manager);
				break;
			}
		}
	}
	return ret;
}

__attribute__((noinline))
static bool HasPreorderWithLegal2(CheckoutManager *manager)
{
	CheckoutCartData *cart = CheckoutGetCartData();
	for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
	     it != cart->m_items.end(); ++it) {
		if ((*it)->isPreorder) {
			return CheckoutGetCartData()->m_walletBalance == 0 &&
			       manager->m_storeXmlParser->HasLegalText(2);
		}
	}
	return false;
}

static void Job02_AddCartFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (item->IsCanceled())
		return;

	if (result != 0) {
		manager->m_pageController->ClearStack();
		manager->ReportError(result);
		return;
	}

	if (g_checkoutDialogType == 3 &&
	    ((g_checkoutFlags & 0x40000000u) != 0 || (g_checkoutFlags & 0x20000000u) != 0)) {
		if (HasPreorderWithLegal2(manager)) {
			CheckoutLegalAcceptPreorderCallback *cb =
				new CheckoutLegalAcceptPreorderCallback(manager);
			manager->m_pageController->PushCustomDialog(2, (int32_t)(intptr_t)cb);
		} else {
			CheckoutPageBase::OpenWaitDialog(
				paf::wstring(CheckoutPageBase::GetString(0x632B6733u)),
				false, NULL, true);
			manager->StartJob(3);
		}
	} else {
		manager->StartJob(3);
	}
}

static int Job03_GetCartRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	int ret = 0;
	CheckoutVoucherData *voucher = CheckoutGetVoucherData();
	if (manager->m_commerceClient == NULL)
		return 0;

	if (!g_checkoutIsSubAccount && g_checkoutDialogType == 2) {
		CheckoutFundingInfoBuf fundBuf;
		ret = manager->m_commerceClient->GetFundingInfo(&fundBuf);
		if (ret < 0 || item->IsCanceled())
			return ret;
		voucher->isRedeemed = (fundBuf.hasCard != 0);
	}

	uint8_t cartBuf[100];
	ret = manager->m_commerceClient->GetCart(
		(void *)voucher->code.c_str(),
		voucher->isRedeemed ? 1 : 0,
		voucher->isValid ? 1 : 0,
		cartBuf);
	if (ret >= 0 && !item->IsCanceled()) {
		ret = CheckoutLoadCartFromProductResult(cartBuf);
		CheckoutCartData *cart = CheckoutGetCartData();
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			paf::string prefix = g_checkoutPsmTitleId;
			if (CheckoutPsmIsInTitleList((*it)->skuId.c_str(), prefix.c_str()) != 0) {
				ret = FetchPsmCartMetadata(item, manager);
				break;
			}
		}
	}
	return ret;
}

static void OnPasswordDialogOpenCallback(void *userData)
{
	CheckoutManager *manager = static_cast<CheckoutManager *>(userData);
	if (manager != NULL) {
		manager->m_pageController->PushPage(0x104);
	}
}

static void Job03_GetCartFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (item->IsCanceled()) {
		CheckoutDestroyCartData();
		return;
	}

	manager->m_pageController->ClearStack();
	CheckoutDestroyBillingData();

	switch (result) {
	case 0:
		if (g_checkoutDialogType == 3 &&
		    ((g_checkoutFlags & 0x40000000u) != 0 || (g_checkoutFlags & 0x20000000u) != 0)) {
			CheckoutCartData *cart = CheckoutGetCartData();
			bool hasDownloadable = false;
			for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
			     it != cart->m_items.end(); ++it) {
				if ((*it)->isDownloadable) {
					hasDownloadable = true;
					break;
				}
			}
			manager->StartJob(hasDownloadable ? 4 : 7);
		} else {
			manager->m_pageController->PushPage(0x100);
			paf::common::SharedPtr<paf::job::JobItem> job(new CheckoutAnalyticsJob(4, 0));
			CheckoutAnalyticsManager::GetInstance()->PostJob(job);
		}
		break;
	case (int32_t)0x80551012u:
		paf::thread::CallQueue::main_thread_callqueue.Enqueue(
			"CheckoutPasswordDialogOpen", OnPasswordDialogOpenCallback, manager);
		break;
	case (int32_t)0x8055105Fu: {
		CheckoutCartData *cart = CheckoutGetCartData();
		bool hasSub = false;
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4u) != 0) {
				hasSub = true;
				break;
			}
		}
		if (hasSub) {
			manager->ReportError(result);
		} else {
			manager->m_pageController->PushPage(0x201);
		}
		break;
	}
	default:
		manager->ReportError(result);
		break;
	}
}

static int Job04_CheckActivationRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	int ret = 0;
	CheckoutCartData *cart = CheckoutGetCartData();
	bool hasPsm = false;
	for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
	     it != cart->m_items.end(); ++it) {
		paf::string prefix = g_checkoutPsmTitleId;
		if (CheckoutPsmIsInTitleList((*it)->skuId.c_str(), prefix.c_str()) != 0) {
			hasPsm = true;
			break;
		}
	}

	if (hasPsm) {
		bool hasDownloadable = false;
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			if ((*it)->isDownloadable) {
				hasDownloadable = true;
				break;
			}
		}
		if (hasDownloadable) {
			if (manager->m_drmClient != NULL) {
				uint32_t total = 0;
				uint32_t used = 0;
				CheckoutDrmPsmActParam psmParam;
				psmParam.outTotal = &total;
				psmParam.outUsed = &used;
				ret = manager->m_drmClient->Init(3);
				if (ret >= 0) {
					ret = manager->m_drmClient->CheckPsmActivation(&psmParam);
					if (ret >= 0) {
						if (!item->IsCanceled())
							ret = 0;
					} else if (ret == (int32_t)0x808F048Bu) {
						CheckoutSessionData *session = CheckoutGetSessionData();
						if (session != NULL) {
							session->currencyDecimals = used;
						}
					}
				}
				manager->m_drmClient->Term();
			}
			return ret;
		}
	}

	bool hasGame = false;
	for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
	     it != cart->m_items.end(); ++it) {
		if ((*it)->skuType == 1 && (*it)->isDownloadable) {
			hasGame = true;
			break;
		}
	}

	bool hasVideo = false;
	for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
	     it != cart->m_items.end(); ++it) {
		if ((*it)->skuType == 2 && (*it)->isDownloadable) {
			hasVideo = true;
			break;
		}
	}

	CheckoutWalletInfoListBuf walletList;
	ret = manager->m_commerceClient->GetWalletInfo(&walletList);
	if (ret >= 0 && !item->IsCanceled()) {
		for (uint32_t i = 0; i < walletList.count; ++i) {
			CheckoutWalletInfoItemBuf walletItem;
			ret = SceNpCommerce2_E77A9E8B(&walletList, i, &walletItem);
			if (ret < 0)
				return ret;
			if (walletItem.isActivated == 0 && walletItem.currentCount >= walletItem.maxCount) {
				if (walletItem.deviceType == 1 || walletItem.deviceType == 4) {
					if (hasGame)
						ret = (int32_t)0x801022A7u;
				} else if (walletItem.deviceType == 2) {
					if (hasVideo)
						ret = (int32_t)0x801022A8u;
				}
				if (ret < 0) {
					CheckoutSessionData *session = CheckoutGetSessionData();
					if (session != NULL) {
						session->currencyDecimals = walletItem.currentCount;
					}
					return ret;
				}
				if (item->IsCanceled())
					return ret;
			}
		}
		ret = 0;
	}
	return ret;
}

static void Job04_CheckActivationFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (item->IsCanceled())
		return;

	if (result != 0) {
		SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
		CheckoutPageBase::s_dialogId = -1;
		manager->ReportError(result);
	} else {
		manager->StartJob(7);
	}
}

static void Job05_CheckActivationFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (item->IsCanceled())
		return;

	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;
	if (result != 0) {
		manager->ReportError(result);
	} else {
		manager->m_pageController->PushPage(0x204);
	}
}

static int Job06_GetStoreInfoRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	(void)item;
	if (manager->m_commerceClient == NULL)
		return 0;

	uint8_t storeResult[92];
	uint8_t storeInfo[128];
	int ret = manager->m_commerceClient->GetStoreInfo(storeResult);
	if (ret >= 0) {
		ret = SceNpCommerce2_0FFC4396(storeResult, storeInfo);
		if (ret >= 0)
			ret = 0;
	}
	return ret;
}

static void Job06_GetStoreInfoFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;
	if (item->IsCanceled())
		return;

	if (result != 0) {
		manager->m_pageController->PushPage(0x204);
		return;
	}

	if (manager != NULL && CheckoutGetCartData()->m_requiredFunds != 0 &&
	    (manager->m_storeXmlParser->HasLegalText(5) ||
	     manager->m_storeXmlParser->HasLegalText(6))) {
		int32_t dialogType = 0;
		if (manager->m_storeXmlParser->HasLegalText(5)) {
			dialogType = 4;
		} else if (manager->m_storeXmlParser->HasLegalText(6)) {
			dialogType = 5;
		} else {
			return;
		}
		CheckoutLegalAcceptPurchaseCallback *cb =
			new CheckoutLegalAcceptPurchaseCallback(manager, dialogType);
		manager->m_pageController->PushCustomDialog(dialogType, (int32_t)(intptr_t)cb);
		return;
	}

	CheckoutPageBase::OpenWaitDialog(
		paf::wstring(CheckoutPageBase::GetString(0x632B6733u)),
		false, NULL, true);
	CheckoutCartData *cart = CheckoutGetCartData();
	bool hasDownloadable = false;
	for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
	     it != cart->m_items.end(); ++it) {
		if ((*it)->isDownloadable) {
			hasDownloadable = true;
			break;
		}
	}
	manager->StartJob(hasDownloadable ? 4 : 7);
}

static int Job07_CheckoutCartRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	CheckoutVoucherData *voucher = CheckoutGetVoucherData();
	if (manager->m_commerceClient == NULL)
		return 0;

	int ret = 0;
	{
		CheckoutShellUtilLockGuard lockGuard(17);
		uint8_t checkoutBuf[104];
		ret = manager->m_commerceClient->CheckoutCart(
			(void *)voucher->code.c_str(),
			voucher->isRedeemed ? 1 : 0,
			voucher->isValid ? 1 : 0,
			checkoutBuf);
		if (ret >= 0 ||
		    (g_checkoutSdkVersion >= 0x1650000u && (ret & 0xFFFFFF00u) != 0x80551000u)) {
			if (g_checkoutDialogType == 3 && (g_checkoutFlags & 0x40000000u) != 0) {
				sceAppMgrSendSystemEvent(0, 0x10000006u);
			} else {
				sceAppMgrSendSystemEvent(0, 0x10000004u);
			}
		}

		if (ret >= 0) {
			CheckoutLoadTransactionId(checkoutBuf);
			if (CheckoutHasSubscriptionSku() != 0) {
				int reqId = SceNpManager_8D7981D4();
				if (reqId == -1) {
					return (int32_t)0x80AF0080u;
				}
				uint8_t npBuf[4];
				ret = SceNpManager_5EB63590(reqId, 0, npBuf);
				SceNpManager_80036A44(reqId);
				if (ret < 0)
					return ret;
			}
		} else {
			if (ret == (int32_t)0x80551020u) {
				CheckoutLoadSessionIds(checkoutBuf);
			}
			return ret;
		}
	}

	manager->m_flagA = false;
	if (!item->IsCanceled()) {
		CheckoutDestroyVoucherData();
	}
	return ret;
}

static void Job07_CheckoutCartFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;
	if (item->IsCanceled())
		return;

	switch (result) {
	case 0: {
		paf::common::SharedPtr<paf::job::JobItem> job(new CheckoutAnalyticsJob(5, 0));
		CheckoutAnalyticsManager::GetInstance()->PostJob(job);
		if (manager->m_commerceClient != NULL) {
			manager->m_commerceClient->ResetContext();
		}
		bool showShare = false;
		if (CheckoutCanChat()) {
			CheckoutCartData *cart = CheckoutGetCartData();
			for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
			     it != cart->m_items.end(); ++it) {
				if ((*it)->skuType == 1 || (*it)->skuType == 2) {
					showShare = true;
					break;
				}
			}
		}
		if (showShare) {
			manager->m_pageController->PushPage(0x205);
		} else {
			manager->StartJob(10);
		}
		break;
	}
	case (int32_t)0x8055105Fu: {
		CheckoutCartData *cart = CheckoutGetCartData();
		bool hasSub = false;
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4u) != 0) {
				hasSub = true;
				break;
			}
		}
		if (hasSub) {
			manager->ReportError(result);
		} else {
			manager->m_pageController->PushPage(0x201);
		}
		break;
	}
	case (int32_t)0x8055107Au:
		manager->ShowAddFundsPrompt();
		break;
	default:
		manager->ReportError(result);
		break;
	}
}

static int Job08_PostActivityRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	(void)manager;
	CheckoutCartData *cart = CheckoutGetCartData();
	int ret = 0;
	for (size_t i = 0; i < cart->m_items.size(); ++i) {
		CheckoutCartItem *cartItem = cart->m_items[i];
		int itemType = 3;
		bool shouldPost = false;
		if (cartItem->skuType == 1) {
			itemType = 0;
			shouldPost = true;
		} else if (cartItem->skuType == 2) {
			itemType = 1;
			shouldPost = true;
		} else if (cartItem->skuType == 3) {
			itemType = 2;
		}

		int prodKind = (int)(intptr_t)CheckoutFindProductBySku(cartItem->skuId.c_str());
		int qtyFlag = 0;
		if (prodKind == 2)
			qtyFlag = 1;
		else if (prodKind == 3)
			qtyFlag = 2;

		if (shouldPost) {
			paf::string browseUrl;
			if (g_checkoutApiType != 3) {
				browseUrl = paf::string("psns:browse?product=") + cartItem->categoryId.c_str();
			}
			paf::wstring nameW(cartItem->productName.c_str());
			paf::string nameUtf8 = CheckoutWstringToUtf8(nameW);
			int isSub = ((cartItem->itemFlags & 4u) != 0) ? 1 : 0;
			int isFree = (g_checkoutDialogType == 3 && (g_checkoutFlags & 0x20000000u) != 0) ? 1 : 0;
			ret = CheckoutPostStorePurchaseActivity(
				cartItem->skuId.c_str(),
				itemType,
				nameUtf8.c_str(),
				cartItem->spName.c_str(),
				browseUrl.c_str(),
				cartItem->priceText.c_str(),
				isSub,
				qtyFlag,
				isFree);
		}
	}
	item->IsCanceled();
	return ret;
}

static void Job08_PostActivityFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (item->IsCanceled())
		return;

	if (result != 0) {
		manager->ReportError(result);
	} else {
		manager->StartJob(10);
	}
}

static int Job09_PostFacebookRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	(void)manager;
	CheckoutCartData *cart = CheckoutGetCartData();
	int ret = SceNpSnsFacebook_8CB58B88(1, CheckoutFbAlloc, CheckoutFbFree);
	if (ret >= 0) {
		for (size_t i = 0; i < cart->m_items.size(); ++i) {
			CheckoutCartItem *cartItem = cart->m_items[i];
			int itemType = 3;
			bool shouldPost = false;
			ret = 0;
			if (cartItem->skuType == 1) {
				itemType = 0;
				shouldPost = true;
			} else if (cartItem->skuType == 2) {
				itemType = 1;
				shouldPost = true;
			} else if (cartItem->skuType == 3) {
				itemType = 2;
			}

			int prodKind = (int)(intptr_t)CheckoutFindProductBySku(cartItem->skuId.c_str());
			int qtyFlag = 0;
			if (prodKind == 2)
				qtyFlag = 1;
			else if (prodKind == 3)
				qtyFlag = 2;

			if (shouldPost) {
				int reqId = SceNpSnsFacebook_A9C661E9(1);
				if (reqId < 0) {
					ret = reqId;
					break;
				}
				int fbRes = 0;
				paf::wstring nameW(cartItem->productName.c_str());
				paf::string nameUtf8 = CheckoutWstringToUtf8(nameW);
				int isSub = ((cartItem->itemFlags & 4u) != 0) ? 1 : 0;
				int isFree = (g_checkoutDialogType == 3 && (g_checkoutFlags & 0x20000000u) != 0) ? 1 : 0;
				ret = SceNpSnsFacebook_9DE0B1BC(
					1, reqId, itemType,
					nameUtf8.c_str(),
					cartItem->spName.c_str(),
					isSub,
					cartItem->priceText.c_str(),
					qtyFlag,
					isFree,
					&fbRes);
				SceNpSnsFacebook_8770E114(1, reqId);
				if (ret < 0) {
					CheckoutGetSessionData()->isOnline = true;
					break;
				}
			}
		}
		item->IsCanceled();
	}
	SceNpSnsFacebook_C15158EE(1);
	return ret;
}

static void Job09_PostFacebookFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;

	if (item->IsCanceled()) {
		manager->Abort(0, false);
	} else if (result != 0) {
		manager->ReportError(result);
	} else {
		CheckoutPageBase::OpenWaitDialog(
			paf::wstring(CheckoutPageBase::GetString(0x632B6733u)),
			false, NULL, true);
		manager->StartJob(10);
	}
}

static int LoadPsmDownloadList(paf::job::JobItem *item, CheckoutManager *manager)
{
	g_checkoutMutex.Lock();
	CheckoutDownloadData *dlData = CheckoutGetDownloadData();
	for (paf::vector<CheckoutDownloadItem *>::iterator it = dlData->m_items.begin();
	     it != dlData->m_items.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	dlData->m_items.clear();

	paf::vector<paf::string> productIds;
	paf::map<paf::string, uint64_t> purchaseDates;
	bool fromEntitlementList = false;
	int ret = 0;

	if (g_checkoutSkuIdCount != 0) {
		for (uint32_t i = 0; i < g_checkoutSkuIdCount; ++i) {
			char prodBuf[52];
			SceNpCommerce2_9FBF9536(g_checkoutSkuIdList[i], prodBuf, 49);
			productIds.push_back(paf::string(prodBuf));
		}
	} else {
		const char *serviceId = (g_checkoutServiceId != NULL) ? g_checkoutServiceId : "IP9100-NPIA00032_00";
		uint8_t subInfoBuf[136];
		ret = manager->m_commerceClient->GetSubscriptionInfo(NULL, 1, subInfoBuf);
		if (ret < 0) {
			g_checkoutMutex.Unlock();
			return ret;
		}

		CheckoutDownloadListResultBuf dlListBuf;
		ret = manager->m_commerceClient->GetDownloadList(
			serviceId, dlData->m_selectedCount, dlData->m_maxItems, &dlListBuf);
		if (ret < 0) {
			if (ret == (int32_t)0x80551004u) {
				dlData->m_totalCount = 0;
				dlData->m_currentIndex = 0;
				dlData->m_flagA = true;
				g_checkoutMutex.Unlock();
				return 0;
			}
			g_checkoutMutex.Unlock();
			return ret;
		}
		if (item->IsCanceled()) {
			g_checkoutMutex.Unlock();
			return ret;
		}

		for (uint32_t i = 0; i < dlListBuf.count; ++i) {
			CheckoutDownloadListItemBuf dlItem;
			ret = SceNpCommerce2_57A54D3C(&dlListBuf, i, &dlItem);
			if (ret < 0) {
				g_checkoutMutex.Unlock();
				return ret;
			}
			char prodBuf[52];
			SceNpCommerce2_9FBF9536(dlItem.skuId, prodBuf, 49);
			productIds.push_back(paf::string(prodBuf));
			purchaseDates[paf::string(prodBuf)] = dlItem.purchaseDate;
		}
		dlData->m_totalCount = dlListBuf.startPos;
		dlData->m_currentIndex = dlListBuf.totalCount;
		fromEntitlementList = true;
	}

	uint32_t count = productIds.size();
	if (count > 60)
		count = 60;

	const char *idPtrs[60];
	for (uint32_t i = 0; i < count; ++i) {
		idPtrs[i] = productIds[i].c_str();
	}

	uint8_t prodListResult[128];
	ret = manager->m_commerceClient->GetProductInfoList(idPtrs, count, prodListResult);
	if ((ret >= 0 || ret == (int32_t)0x80551011u) && !item->IsCanceled()) {
		ret = CheckoutLoadPsmDownloadData(prodListResult, &purchaseDates, &productIds);
		if (!fromEntitlementList) {
			dlData->m_totalCount = 0;
			dlData->m_currentIndex = count;
		}
		dlData->m_flagA = true;
	}

	g_checkoutMutex.Unlock();
	return ret;
}

static int Job10_GetDownloadListRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	int ret = 0;
	CheckoutDownloadData *dlData = CheckoutGetDownloadData();
	const char *firstProductId = (g_checkoutProductIdList != NULL) ? g_checkoutProductIdList[0] : NULL;
	uint32_t filterMode = 3;
	switch (g_checkoutDownloadFilter) {
	case 2:
	case 4:
		filterMode = 1;
		break;
	case 3:
		filterMode = 2;
		break;
	default:
		break;
	}

	if (manager->m_commerceClient == NULL)
		return 0;

	if (CheckoutAreAllPsmContent()) {
		ret = LoadPsmDownloadList(item, manager);
		if (ret >= 0) {
			item->IsCanceled();
		}
		return ret;
	}

	CheckoutDrmContentResultBuf drmBuf;
	ret = manager->m_commerceClient->GetDrmContentInfo(
		g_checkoutSkuIdList,
		(const void *)(uintptr_t)g_checkoutSkuIdCount,
		g_checkoutServiceId,
		firstProductId,
		(const void *)(uintptr_t)dlData->m_selectedCount,
		(const void *)(uintptr_t)dlData->m_maxItems,
		(const void *)(uintptr_t)filterMode,
		NULL,
		&drmBuf);
	if (manager->m_flagB && drmBuf.itemCount == 0) {
		return (int32_t)0x801022A5u;
	}
	if (ret >= 0 && !item->IsCanceled()) {
		g_checkoutMutex.Lock();
		ret = CheckoutLoadDownloadData(&drmBuf);
		g_checkoutMutex.Unlock();
	}
	return ret;
}

static void Job10_GetDownloadListFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;
	if (item->IsCanceled()) {
		CheckoutDestroyCartData();
		return;
	}

	if (result == (int32_t)0x801022A5u) {
		CheckoutDestroySkuNameList();
		CheckoutDestroyProductNameList();
		manager->ReportError(result);
		CheckoutDestroyCartData();
		return;
	}

	if (result != 0) {
		manager->m_pageController->ClearStack();
		manager->ReportError(result);
		CheckoutDestroyCartData();
		return;
	}

	manager->m_pageController->ClearStack();
	CheckoutDestroyDetailData();

	if (g_checkoutDialogType == 5) {
		manager->m_pageController->PushPage(0x102);
		manager->StartJob(11);
		CheckoutDestroyCartData();
		return;
	}

	CheckoutDownloadData *dlData = CheckoutGetDownloadData();
	dlData->m_state = 1;
	int32_t startIdx = 0;
	int32_t endIdx = (int32_t)dlData->m_items.size() - 1;
	if (dlData->m_errorCode >= 0) {
		startIdx = dlData->m_errorCode - (int32_t)dlData->m_totalCount;
		endIdx = startIdx;
	}

	int32_t vitaCount = 0;
	int32_t otherCount = 0;
	for (int32_t i = startIdx; i <= endIdx; ++i) {
		CheckoutDownloadItem *dlItem = dlData->m_items[i];
		if (dlItem != NULL) {
			if ((dlItem->downloadFlags & 0x8000000u) != 0) {
				++vitaCount;
			} else if ((dlItem->downloadFlags & 0xF0000000u) != 0) {
				++otherCount;
			}
		}
	}

	if (vitaCount > 0) {
		CheckoutCartData *cart = CheckoutGetCartData();
		bool hasSub = false;
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4u) != 0) {
				hasSub = true;
				break;
			}
		}
		if (hasSub) {
			CheckoutPageBase::OpenWaitDialog(
				paf::wstring(CheckoutPageBase::GetString(0x632B6733u)),
				false, NULL, true);
			manager->StartJob(21);
			manager->m_flagC = true;
		} else if (dlData->m_flagB && dlData->m_flagC) {
			manager->m_pageController->PushPage(0x208);
		} else {
			manager->m_pageController->PushPage(0x101);
		}
	} else if (otherCount > 0) {
		g_checkoutDownloadFilter = 1;
		manager->m_pageController->PushPage(0x102);
		manager->StartJob(11);
	} else {
		manager->Abort(0, false);
	}

	CheckoutDestroyCartData();
}

static int Job11_RefreshDownloadListRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	int ret = 0;
	CheckoutDownloadData *dlData = CheckoutGetDownloadData();
	const char *firstProductId = (g_checkoutProductIdList != NULL) ? g_checkoutProductIdList[0] : NULL;
	uint32_t filterMode = 3;
	switch (g_checkoutDownloadFilter) {
	case 2:
	case 4:
		filterMode = 1;
		break;
	case 3:
		filterMode = 2;
		break;
	default:
		break;
	}
	uint32_t optFlag = ((g_checkoutFlags & 0x1000000u) != 0) ? 1u : 0u;

	if (manager->m_commerceClient == NULL)
		return 0;

	if (g_checkoutDownloadFilter == 4) {
		ret = LoadPsmDownloadList(item, manager);
		if (ret >= 0) {
			item->IsCanceled();
		}
		return ret;
	}

	uint8_t drmBuf[136];
	ret = manager->m_commerceClient->GetDrmContentInfo(
		g_checkoutSkuIdList,
		(const void *)(uintptr_t)g_checkoutSkuIdCount,
		g_checkoutServiceId,
		firstProductId,
		(const void *)(uintptr_t)dlData->m_selectedCount,
		(const void *)(uintptr_t)dlData->m_maxItems,
		(const void *)(uintptr_t)filterMode,
		(const void *)(uintptr_t)optFlag,
		drmBuf);
	if (ret >= 0 && !item->IsCanceled()) {
		g_checkoutMutex.Lock();
		ret = CheckoutLoadDownloadData(drmBuf);
		g_checkoutMutex.Unlock();
	}
	return ret;
}

static void Job11_RefreshDownloadListFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	if (item->IsCanceled())
		return;

	if (result == 0) {
		manager->m_pageController->UpdatePages();
	} else if (result != (int32_t)0x80550F10u) {
		manager->ReportError(result);
	}
}

static int Job12_CheckVoucherRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	CheckoutDetailData *detail = CheckoutGetDetailData();
	if (manager->m_commerceClient == NULL)
		return 0;

	uint8_t resultBuf[96];
	int ret = manager->m_commerceClient->GetEntitlementInfo(
		detail->title.c_str(),
		(uint32_t)(uintptr_t)detail->subtitle.c_str(),
		(uint32_t)(uintptr_t)detail->description.c_str(),
		resultBuf);
	if (ret >= 0) {
		if (!item->IsCanceled()) {
			ret = CheckoutLoadDetailFromVoucherResult(resultBuf);
		}
	} else if (ret == (int32_t)0x80551030u) {
		ret = CheckoutLoadVoucherRedeemInfo(resultBuf);
	}
	return ret;
}

static inline void CopyBillingResponse(CheckoutManager *manager)
{
	CheckoutBillingOutParam *out = static_cast<CheckoutBillingOutParam *>(manager->m_responseData);
	if (out != NULL) {
		CheckoutBillingData *billing = CheckoutGetBillingData();
		out->fieldA = billing->fieldA.c_str();
		out->fieldB = billing->fieldB.c_str();
		out->fieldC = billing->fieldC.c_str();
		out->fieldD = billing->fieldD.c_str();
		out->fieldE = billing->fieldE.c_str();
		out->amount = billing->amount;
	}
}

static void Job12_CheckVoucherFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;
	if (item->IsCanceled())
		return;

	if (result == 0) {
		manager->m_pageController->PushPage(0x403);
	} else if (result == 3) {
		manager->StartJob(10);
	} else if (result == 4) {
		CopyBillingResponse(manager);
		manager->Abort(0, false);
	} else {
		manager->ReportError(result);
	}
}

static int Job13_RedeemVoucherRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	CheckoutDetailData *detail = CheckoutGetDetailData();
	if (manager->m_commerceClient == NULL)
		return 0;

	int ret = 0;
	{
		CheckoutShellUtilLockGuard lockGuard(17);
		uint8_t resultBuf[104];
		ret = manager->m_commerceClient->AddToCart(
			detail->title.c_str(),
			detail->subtitle.c_str(),
			(uint32_t)(uintptr_t)detail->description.c_str(),
			detail->ready ? 1 : 0,
			resultBuf);
		if (g_checkoutSdkVersion >= 0x1650000u && ret < 0 &&
		    (ret & 0xFFFFFF00u) != 0x80551000u && (g_checkoutFlags & 0x2000000u) != 0) {
			sceAppMgrSendSystemEvent(0, 0x10000006u);
		}
		if (ret >= 0 && !item->IsCanceled()) {
			CheckoutDestroyDetailData();
			ret = CheckoutLoadVoucherInfo(resultBuf);
			if (ret == 3) {
				sceAppMgrSendSystemEvent(0, 0x10000006u);
			}
		} else if (ret == (int32_t)0x80551020u) {
			CheckoutLoadSessionIds(resultBuf);
		}
	}
	return ret;
}

static void Job13_RedeemVoucherFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;
	if (item->IsCanceled())
		return;

	if (result == 4) {
		CopyBillingResponse(manager);
		manager->Abort(0, false);
	} else if (result == 3) {
		manager->StartJob(10);
	} else if (result == 0) {
		if (manager->m_commerceClient != NULL) {
			manager->m_commerceClient->ResetContext();
		}
		manager->m_pageController->PushPage(0x401);
	} else if (result == (int32_t)0x8055105Fu) {
		CheckoutCartData *cart = CheckoutGetCartData();
		bool hasSub = false;
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4u) != 0) {
				hasSub = true;
				break;
			}
		}
		if (hasSub) {
			manager->m_pageController->PopToPage(0x100, -1, true);
			CheckoutDestroyBillingData();
			manager->ReportError(result);
		} else {
			manager->m_pageController->PopToPage(0, -1, true);
			manager->m_pageController->PushPage(0x201);
		}
	} else {
		manager->m_pageController->PopToPage(0x100, -1, true);
		CheckoutDestroyBillingData();
		manager->ReportError(result);
	}
}

static int Job14_GetFundingInfoRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	if (manager->m_commerceClient == NULL)
		return 0;

	CheckoutFundingInfoBuf fundBuf;
	int ret = manager->m_commerceClient->GetFundingInfo(&fundBuf);
	if (ret < 0 || item->IsCanceled())
		return ret;

	if (fundBuf.hasCard == 0 || g_checkoutDialogType == 8) {
		ret = CheckoutLoadPaymentInfo(&fundBuf);
		if (ret < 0)
			return ret;
		if (fundBuf.hasCard == 0) {
			uint8_t voucherBuf[116];
			ret = manager->m_commerceClient->GetVoucherInfo(voucherBuf);
			if (ret < 0 || item->IsCanceled())
				return ret;
			ret = CheckoutLoadBillingAddressFull(voucherBuf);
			if (ret < 0)
				return ret;
		}
		return 1;
	}

	ret = CheckoutLoadLegalInfo(&fundBuf);
	if (ret < 0)
		return ret;
	uint8_t ccBuf[92];
	ret = manager->m_commerceClient->GetCreditCardInfo(ccBuf);
	if (ret < 0 || item->IsCanceled())
		return ret;
	return CheckoutLoadFundAmounts(ccBuf);
}

static void Job14_GetFundingInfoFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (item->IsCanceled()) {
		CheckoutDestroyLegalData();
	} else {
		manager->m_pageController->PopToPage(0x400, -1, false);
		if (result == 0) {
			manager->m_pageController->PushPage(0x404);
		} else if (result == 1) {
			manager->m_pageController->PushPage(0x406);
		} else {
			CheckoutDestroyLegalData();
			manager->ReportError(result);
		}
	}
	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;
}

static int Job15_FundWalletRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	CheckoutLegalData *legal = CheckoutGetLegalData();
	if (manager->m_commerceClient == NULL)
		return 0;

	uint8_t resultBuf[112];
	int ret = manager->m_commerceClient->FundWallet(
		(const void *)(uintptr_t)legal->flags, resultBuf);
	if (ret >= 0 && !item->IsCanceled()) {
		CheckoutDestroyLegalData();
		ret = CheckoutLoadBillingFromResult(resultBuf);
	}
	return ret;
}

static void Job15_FundWalletFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;
	if (item->IsCanceled())
		return;

	if (result != 0) {
		manager->m_pageController->PopToPage(0x100, -1, true);
		CheckoutDestroyBillingData();
		manager->ReportError(result);
	} else {
		manager->m_pageController->PushPage(0x401);
	}
}

static int Job16_LookupPostalCodeRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	CheckoutPaymentData *payment = CheckoutGetPaymentData();
	if (manager->m_commerceClient == NULL)
		return 0;

	uint8_t resultBuf[104];
	int ret = manager->m_commerceClient->RedeemVoucher(payment->m_postalCode.c_str(), resultBuf);
	if (ret >= 0 && !item->IsCanceled()) {
		ret = CheckoutLoadBillingAddressShort(resultBuf);
	}
	return ret;
}

static void Job16_LookupPostalCodeFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (!item->IsCanceled() && result == 0) {
		manager->m_pageController->UpdatePages();
	}
}

static int Job17_SaveCreditCardRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	(void)item;
	CheckoutPaymentData *payment = CheckoutGetPaymentData();
	CheckoutCreditCardSaveParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	int ret = 0;

	if (manager->m_commerceClient != NULL) {
		param.cardNumber = payment->m_cardNumber.c_str();
		param.cardNumberLen = payment->m_cardNumber.length();
		param.cardHolder = payment->m_cardHolder.c_str();
		param.cardHolderLen = payment->m_cardHolder.length();
		param.securityCode = payment->m_securityCode.c_str();
		param.cardType = payment->m_cardType;
		param.expMonth = payment->m_expMonth;
		param.expYear = payment->m_expYear;
		param.billingFlags = payment->m_billingFlags;
		param.extraA = payment->m_extraA.c_str();
		param.extraB = payment->m_extraB.c_str();
		param.country = payment->m_country.c_str();
		param.phone = payment->m_phone.c_str();
		param.address1 = payment->m_address1.c_str();
		param.address1Len = payment->m_address1.length();
		param.address2 = payment->m_address2.c_str();
		param.address2Len = payment->m_address2.length();
		param.address3 = payment->m_address3.c_str();
		param.address3Len = payment->m_address3.length();
		param.city = payment->m_city.c_str();
		param.cityLen = payment->m_city.length();
		param.province = payment->m_province.c_str();
		param.provinceLen = payment->m_province.length();
		param.postalCode = payment->m_postalCode.c_str();
		param.postalCodeLen = payment->m_postalCode.length();

		ret = manager->m_commerceClient->ValidatePassword(&param);
		if (ret >= 0) {
			CheckoutDestroyPaymentData();
		} else if (ret == (int32_t)0x8055102Cu) {
			ret = (int32_t)0x801022A6u;
		}
	}

	sce_paf_memset(&param, 0, sizeof(param));
	return ret;
}

static void Job17_SaveCreditCardFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (item->IsCanceled()) {
		SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
		CheckoutPageBase::s_dialogId = -1;
		return;
	}

	if (result != 0) {
		manager->ReportError(result);
		SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
		CheckoutPageBase::s_dialogId = -1;
		return;
	}

	paf::common::SharedPtr<paf::job::JobItem> job(new CheckoutAnalyticsJob(15, 0));
	CheckoutAnalyticsManager::GetInstance()->PostJob(job);
	if (manager->m_commerceClient != NULL) {
		manager->m_commerceClient->ResetContext();
	}
	if (manager->m_requestData != NULL) {
		*static_cast<bool *>(manager->m_requestData) = true;
	}

	if (g_checkoutDialogType == 8) {
		manager->Abort(0, false);
		SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
		CheckoutPageBase::s_dialogId = -1;
	} else if (g_checkoutDialogType == 2 && CheckoutGetCartData()->m_hasTax) {
		manager->StartJob(3);
		SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
		CheckoutPageBase::s_dialogId = -1;
	} else {
		manager->StartJob(14);
	}
}

static bool DownloadPsmLiveAreaIcon(CheckoutManager *manager, const paf::string &contentId,
				    const char *fileName, paf::string *outUrl)
{
	(void)manager;
	outUrl->assign(NULL, 0);
	if (contentId.empty() || fileName == NULL || sce_paf_strlen(fileName) == 0)
		return false;

	size_t dashPos = contentId.find("-");
	if (dashPos == paf::string::npos)
		return false;
	size_t startPos = dashPos + 1;
	size_t underPos = contentId.find("_");
	if (underPos == paf::string::npos || (underPos - startPos) != 9)
		return false;

	paf::string titleId = contentId.substr(startPos, 9);
	int langIdx = CheckoutGetLanguageIndex();
	paf::string onlineId(g_checkoutAccountOnlineId.c_str());

	CheckoutLiveAreaParamBuf paramBuf;
	sce_paf_memset(&paramBuf, 0, sizeof(paramBuf));
	int handle = CheckoutLiveAreaParamInit(&onlineId, langIdx);
	int ok = CheckoutLiveAreaParamGet(handle, &titleId, &paramBuf);
	CheckoutLiveAreaParamTerm();
	if (ok == 0)
		return false;

	if (CheckoutDownloadIconToWorkDir(paramBuf.iconUrl, fileName) != 0)
		return false;

	outUrl->assign(paramBuf.iconUrl, sce_paf_strlen(paramBuf.iconUrl));
	return true;
}

static int Job18_StartDownloadRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	CheckoutShellUtilLockGuard lockGuard(17);

	CheckoutBgdlConnectParam bgdlParam;
	sce_paf_memset(&bgdlParam, 0, sizeof(bgdlParam));
	bgdlParam.budgetMode = (g_checkoutMode == 0x100) ? 3 : 2;
	int ret = CheckoutBgdlInit(&bgdlParam);
	if (ret != 0)
		return ret;

	int deferredErr = 0;
	if (item->IsCanceled()) {
		CheckoutBgdlTerm();
		return ret;
	}

	if (g_checkoutDialogType == 3 && (g_checkoutFlags & 0x10000000u) != 0) {
		CheckoutDownloadData *dlData = CheckoutGetDownloadData();
		dlData->m_errorCode = 0;

		CheckoutBgdlRegisterParam regParam;
		CheckoutBgdlRegisterResult regResult;
		sce_paf_memset(&regParam, 0, sizeof(regParam));
		sce_paf_memset(&regResult, 0, sizeof(regResult));
		regParam.sdkVersion = g_checkoutSdkVersion;
		regParam.modeType = (g_checkoutMode == 0x100) ? 2u : ((g_checkoutMode == 0x101) ? 1u : 0u);
		regParam.langIndex = CheckoutGetLanguageIndex();

		paf::string escapedUrl = CheckoutEscapeUrlWrapper(paf::string(g_checkoutExtraC));
		sce_paf_snprintf(regParam.downloadUrl, sizeof(regParam.downloadUrl), "%s?country=%s",
				 escapedUrl.c_str(), g_checkoutSessionCountry);

		paf::string escapedIcon = CheckoutEscapeUrlWrapper(paf::string(g_checkoutExtraB));
		ret = CheckoutDownloadIconToWorkDir(escapedIcon.c_str(), "icon.png");
		if (ret != 0) {
			dlData->m_contentId = CheckoutSecureString(paf::string(""));
		} else {
			sce_paf_snprintf(regParam.iconPath, sizeof(regParam.iconPath), "%s",
					 "ur0:temp/checkout/icon.png");
			dlData->m_contentId = CheckoutSecureString(escapedIcon);
		}

		if (!item->IsCanceled()) {
			sce_paf_snprintf(regParam.titleName, 0x101u, "%s", g_checkoutExtraA);
			ret = CheckoutBgdlRegisterDownload(&regParam, &regResult, (SceUInt32 *)&manager->m_resultCode);
			if (ret < 0) {
				if (ret == (int32_t)0x80103A01u) {
					CheckoutGetSessionData()->serverTime = (uint64_t)regResult.requiredSpace;
				} else if (ret == (int32_t)0x80103A19u) {
					paf::wstring nameW = CheckoutUtf8ToWstring(paf::string(g_checkoutExtraA));
					CheckoutGetSessionData()->skuList.push_back(CheckoutSecureWString(nameW));
				}
			}
			if (!item->IsCanceled()) {
				paf::string skuStr("");
				if (g_checkoutSkuIdList != NULL && g_checkoutSkuIdList[0] != NULL) {
					skuStr = g_checkoutSkuIdList[0];
				}
				paf::string urlStr(g_checkoutExtraC);
				manager->m_commerceClient->PostPurchase(
					(const void *)(uintptr_t)CheckoutGetDownloadFlowType(),
					skuStr.c_str(),
					urlStr.c_str());
			}
		}
		CheckoutBgdlTerm();
		return ret;
	}

	if (manager->m_drmClient == NULL) {
		CheckoutBgdlTerm();
		return ret;
	}

	CheckoutDownloadData *dlData = CheckoutGetDownloadData();
	int32_t startIdx = 0;
	int32_t endIdx = (int32_t)dlData->m_items.size() - 1;
	if (dlData->m_errorCode >= 0) {
		startIdx = dlData->m_errorCode - (int32_t)dlData->m_totalCount;
		endIdx = startIdx;
	}

	bool whiteListDone = false;
	for (int32_t idx = startIdx; idx <= endIdx; ++idx) {
		CheckoutDownloadItem *dlItem = dlData->m_items[idx];
		if (dlItem == NULL || (dlItem->downloadFlags & 0x8000000u) == 0)
			continue;

		CheckoutBgdlRegisterParam regParam;
		CheckoutBgdlRegisterResult regResult;
		sce_paf_memset(&regParam, 0, sizeof(regParam));
		sce_paf_memset(&regResult, 0, sizeof(regResult));

		regParam.sdkVersion = g_checkoutSdkVersion;
		regParam.modeType = (g_checkoutMode == 0x100) ? 2u : ((g_checkoutMode == 0x101) ? 1u : 0u);
		regParam.langIndex = CheckoutGetLanguageIndex();
		regParam.type = 0;
		if (g_checkoutDialogType == 5)
			regParam.flags |= 4u;
		regParam.flags |= 2u;

		int32_t drmMode = 0;
		if (dlItem->platformType == 2) {
			drmMode = 1;
		} else if (dlItem->platformType == 4) {
			drmMode = 2;
		} else {
			paf::string prefix = g_checkoutPsmTitleId;
			if (CheckoutPsmIsInTitleList(dlItem->drmType.c_str(), prefix.c_str()) != 0) {
				drmMode = 3;
			}
		}

		uint32_t psmTotal = 0;
		uint32_t psmUsed = 0;
		uint64_t storageInfo = 0;
		ret = manager->m_drmClient->Init(drmMode);
		if (ret >= 0 && !item->IsCanceled()) {
			CheckoutBillingInfoBuf billingBuf;
			ret = manager->m_commerceClient->GetBillingInfo(&billingBuf);
			if (ret >= 0 && !item->IsCanceled()) {
				bool activatedOk = true;
				if (drmMode == 1) {
					bool forceAct = false;
					char loginId[72];
					char bufB[36];
					char bufC[8];
					ret = SceNpManager_DDF30B0E(loginId, bufB, bufC);
					if (ret >= 0) {
						sce_paf_snprintf(regParam.loginId, 0x40u, "%s", loginId);
						while (true) {
							CheckoutDrmActivateParam actParam;
							actParam.outTotal = &psmTotal;
							actParam.outUsed = &psmUsed;
							actParam.callbackArg = billingBuf.ticketData;
							ret = manager->m_drmClient->Activate(&actParam, forceAct);
							if (ret < 0) {
								CheckoutSessionData *session = CheckoutGetSessionData();
								session->hasTicket = true;
								session->walletLimit = psmTotal;
								session->currencyDecimals = psmUsed;
								activatedOk = false;
								break;
							}
							if (item->IsCanceled()) {
								activatedOk = false;
								break;
							}
							ret = CheckoutDrmStartDownload(loginId, dlItem->contentId.c_str());
							if (ret >= 0) {
								if (item->IsCanceled())
									activatedOk = false;
								break;
							}
							if (ret != (int32_t)0x80105051u) {
								activatedOk = false;
								break;
							}
							forceAct = true;
						}
					} else {
						activatedOk = false;
					}
				} else if (drmMode == 3) {
					CheckoutDrmActivateParam actParam;
					actParam.outTotal = &psmTotal;
					actParam.outUsed = &psmUsed;
					actParam.callbackArg = NULL;
					ret = manager->m_drmClient->Activate(&actParam, false);
					if (ret < 0) {
						CheckoutSessionData *session = CheckoutGetSessionData();
						session->hasTicket = true;
						session->walletLimit = psmTotal;
						session->currencyDecimals = psmUsed;
						activatedOk = false;
					} else if (item->IsCanceled()) {
						activatedOk = false;
					}
				}

				if (activatedOk) {
					bool skipCancelCheck = true;
					CheckoutDrmLicenseParam licParam;
					sce_paf_memset(&licParam, 0, sizeof(licParam));
					bool licOk = true;
					if (dlItem->contentType == 3) {
						if (item->IsCanceled())
							licOk = false;
					} else {
						paf::string drmStr(dlItem->drmType.c_str());
						paf::string serviceSub = drmStr.substr(0, 19);
						if (dlItem->platformType == 1 && dlItem->remainingCount == 1) {
							paf::string iconUrl;
							paf::string cidStr(dlItem->contentId.c_str());
							if (DownloadPsmLiveAreaIcon(manager, cidStr, "icon.png", &iconUrl)) {
								licParam.rfttSrcFile = "icon.png";
								dlData->m_contentId = CheckoutSecureString(iconUrl);
							} else {
								licParam.rfttSrcFile = NULL;
								dlData->m_contentId = CheckoutSecureString(paf::string(""));
							}
							licParam.contentId = dlItem->contentId.c_str();
							licParam.isRftt = true;
							licParam.startTime = dlItem->startDate;
							licParam.endTime = dlItem->endDate;
							licParam.rfttFlags = dlItem->totalCount;
						} else {
							licParam.contentId = dlItem->contentId.c_str();
							licParam.licenseParam = billingBuf.ticketData;
							licParam.outPsmTotal = &psmTotal;
							licParam.outPsmUsed = &psmUsed;
							licParam.outStorageInfo = (uint32_t *)&storageInfo;
							licParam.serviceId = serviceSub.c_str();
							licParam.hasDirectUrl = false;
							licParam.directUrl = NULL;
						}
						ret = manager->m_drmClient->AcquireLicense(&licParam);
						if (ret < 0) {
							if (ret == (int32_t)0x80103A01u) {
								if (drmMode == 1) {
									CheckoutIoDevctlSizeInfo devInfo;
									int ioRet = sceIoDevctl("ux0:", 0x3001u, NULL, 0, &devInfo, sizeof(devInfo));
									uint64_t reqBytes = dlItem->contentSize;
									if (ioRet >= 0) {
										uint64_t csz = devInfo.clusterSize;
										reqBytes = ((reqBytes + csz - 1) / csz) * csz + 68 * csz;
									}
									if (ioRet != 0) {
										ret = ioRet;
									} else {
										CheckoutGetSessionData()->serverTime = storageInfo + reqBytes;
									}
								} else {
									ret = (int32_t)0x80102282u;
								}
							}
							CheckoutSessionData *session = CheckoutGetSessionData();
							session->hasTicket = true;
							session->walletLimit = psmTotal;
							session->currencyDecimals = psmUsed;
							licOk = false;
						} else {
							skipCancelCheck = false;
						}
					}

					if (licOk) {
						sce_paf_snprintf(regParam.downloadUrl, sizeof(regParam.downloadUrl),
								 "%s?country=%s",
								 dlItem->entitlementId.c_str(), g_checkoutSessionCountry);
						if (dlItem->platformType == 1 && dlItem->remainingCount == 1) {
							if (licParam.rfttSrcFile != NULL) {
								sce_paf_strncpy(regParam.iconPath, "ur0:temp/checkout/icon.png",
										sizeof(regParam.iconPath));
							}
						} else {
							ret = CheckoutDownloadIconToWorkDir(dlItem->skuId.c_str(), "icon.png");
							if (ret != 0) {
								dlData->m_contentId = CheckoutSecureString(paf::string(""));
							} else {
								sce_paf_snprintf(regParam.iconPath, sizeof(regParam.iconPath), "%s",
										 "ur0:temp/checkout/icon.png");
								dlData->m_contentId = dlItem->skuId;
							}
						}

						if (!skipCancelCheck || !item->IsCanceled()) {
							paf::wstring chosenTitle;
							if (drmMode != 0) {
								chosenTitle = dlItem->titleName.c_str();
							} else {
								paf::string prefix = g_checkoutPsmTitleId;
								if (CheckoutPsmIsInTitleList(dlItem->drmType.c_str(), prefix.c_str()) != 0) {
									chosenTitle = dlItem->titleName.c_str();
								} else {
									chosenTitle = dlItem->platformName.c_str();
								}
							}
							paf::string titleUtf8 = CheckoutWstringToUtf8(chosenTitle);
							sce_paf_snprintf(regParam.titleName, 0x101u, "%s", titleUtf8.c_str());
							sce_paf_snprintf(regParam.entitlementId, 0x34u, "%s", dlItem->url.c_str());
							sce_paf_snprintf(regParam.contentId, 0x34u, "%s", dlItem->contentId.c_str());
							sce_paf_snprintf(regParam.licensePath, 0x80u, "%s",
									 manager->m_drmClient->m_licensePath.c_str());
							if (g_checkoutSkuIdCount == 1 && g_checkoutSkuIdList != NULL &&
							    g_checkoutSkuIdList[0] != NULL) {
								sce_paf_snprintf(regParam.skuId, 0x3Cu, "%s", g_checkoutSkuIdList[0]);
							}
							if (dlItem->platformType == 1 && dlItem->remainingCount == 1) {
								regParam.flags |= 0x20u;
							} else {
								regParam.flags &= ~0x20u;
							}

							ret = CheckoutBgdlRegisterDownload(&regParam, &regResult,
											   (SceUInt32 *)&manager->m_resultCode);
							if (ret >= 0) {
								if (ret == 1) {
									manager->m_flagD = true;
									int waitRet = CheckoutBgdlWaitDispatcher((SceUInt32)manager->m_resultCode, NULL);
									manager->m_flagD = false;
									ret = waitRet;
									switch (waitRet) {
									case 0:
										ret = 5;
										if (!item->IsCanceled()) {
											manager->m_commerceClient->PostPurchase(
												(const void *)(uintptr_t)CheckoutGetDownloadFlowType(),
												dlItem->contentId.c_str(),
												dlItem->entitlementId.c_str());
											if (!item->IsCanceled()) {
												paf::string q = paf::string("&cntid=") +
														dlItem->contentId.c_str() +
														"&prdid=" +
														dlItem->drmType.c_str();
												g_checkoutMutex.Lock();
												manager->m_eventJobManager->SendEvent(22509, q.c_str());
												g_checkoutMutex.Unlock();
												item->IsCanceled();
											}
										}
										break;
									case (int32_t)0x80103A3Au:
									case (int32_t)0x80103A3Du:
										ret = (int32_t)0x80102289u;
										break;
									case (int32_t)0x80103A3Bu:
									case (int32_t)0x80103A41u:
									case (int32_t)0x80103A42u:
										break;
									default:
										if (g_checkoutSdkVersion >= 0x2000000u)
											ret = (int32_t)0x8010228Eu;
										break;
									}
								} else if (ret == 0) {
									if (!item->IsCanceled()) {
										if (!dlItem->isSelected) {
											manager->m_commerceClient->PostPurchase(
												(const void *)(uintptr_t)CheckoutGetDownloadFlowType(),
												dlItem->contentId.c_str(),
												dlItem->entitlementId.c_str());
											if (!item->IsCanceled()) {
												paf::string q = paf::string("&cntid=") +
														dlItem->contentId.c_str() +
														"&prdid=" +
														dlItem->drmType.c_str();
												g_checkoutMutex.Lock();
												manager->m_eventJobManager->SendEvent(22515, q.c_str());
												g_checkoutMutex.Unlock();
											}
										}
										item->IsCanceled();
									}
								} else {
									item->IsCanceled();
								}
							} else if (ret == (int32_t)0x80103A01u) {
								CheckoutGetSessionData()->serverTime = (uint64_t)regResult.requiredSpace;
							} else if (ret == (int32_t)0x80103A19u) {
								for (; idx <= endIdx; ++idx) {
									CheckoutDownloadItem *remItem = dlData->m_items[idx];
									if (remItem != NULL && (remItem->downloadFlags & 0x8000000u) != 0) {
										if (remItem->platformType == 1) {
											CheckoutGetSessionData()->skuList.push_back(remItem->platformName);
										} else {
											CheckoutGetSessionData()->skuList.push_back(remItem->titleName);
										}
									}
								}
							}
						}
					}
				}
			}
		}

		manager->m_drmClient->Term();
#if !FW_TOOL
		if (g_checkoutMode != 0x100 && !whiteListDone && dlItem->platformType == 1) {
			whiteListDone = (gameWhiteListDownload() == 0);
		}
#else
		(void)whiteListDone;
#endif
		if (ret == (int32_t)0x80103A02u) {
			deferredErr = (int32_t)0x80103A02u;
		} else if (ret < 0) {
			break;
		}
		if (item->IsCanceled())
			break;
	}

	if (ret >= 0 && deferredErr != 0)
		ret = deferredErr;
	CheckoutBgdlCancelAll();
	CheckoutBgdlTerm();
	return ret;
}

static void Job18_StartDownloadFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (item->IsCanceled()) {
		if (g_checkoutSdkVersion >= 0x2000000u && g_checkoutMode == 0x100) {
			manager->m_pageController->PopToPage(0, 0, true);
		} else {
			manager->m_pageController->PopToPage(0, 3, true);
		}
		return;
	}

	CheckoutDownloadData *dlData = CheckoutGetDownloadData();
	if (result == 5 || result == 0) {
		if (dlData->m_errorCode >= 0) {
			dlData->m_errorCode = -1;
		}
		dlData->m_state = (result == 0) ? 2u : 3u;
		manager->m_pageController->OpenSubPage();
	} else if (result == (int32_t)0x80103A03u) {
		CommonGuiLayoutDialogParam param;
		*(paf::math::v4 *)param.bgColor = manager->m_bgColor;
		*(paf::math::v4 *)param.dimmerColor = manager->m_dimmerColor;
		param.layout = SceCommonGuiDialog_22B17F2B;
		param.wait = true;
		param.text = CheckoutPageBase::GetString(0x3D2D1CD6u);
		param.resourcePlugin = CheckoutPageBase::s_plugin;
		param.priority = CheckoutPageBase::s_plugin->m_draw_priority - 3;
		int dlgRes = SceCommonGuiDialog_CCFCD9A6(&param);
		if (dlgRes == 2) {
			dlData->m_state = 1;
			manager->m_pageController->UpdatePages();
		} else if (dlgRes == 3) {
			dlData->m_state = (uint32_t)-1;
			manager->m_pageController->UpdatePages();
			manager->ReportError((int32_t)0x80102289u);
		}
	} else {
		dlData->m_state = (uint32_t)-1;
		manager->m_pageController->UpdatePages();
		manager->ReportError(result);
	}
}

static int Job19_RequestFgdlRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	(void)manager;
	CheckoutBgdlConnectParam bgdlParam;
	sce_paf_memset(&bgdlParam, 0, sizeof(bgdlParam));
	bgdlParam.budgetMode = (g_checkoutMode == 0x100) ? 3 : 2;
	int ret = CheckoutBgdlInit(&bgdlParam);
	if (ret != 0)
		return ret;

	if (!item->IsCanceled()) {
		CheckoutBgdlFgdlParam fgdlParam;
		int outParam = 0;
		sce_paf_memset(&fgdlParam, 0, sizeof(fgdlParam));
		if ((g_checkoutFlags & 0x4000000u) != 0) {
			fgdlParam.flags |= 1u;
		}
		fgdlParam.sdkVersion = g_checkoutSdkVersion;
		fgdlParam.modeType = (g_checkoutMode == 0x100) ? 2u : ((g_checkoutMode == 0x101) ? 1u : 0u);
		if (g_checkoutSdkVersion >= 0x2000000u && g_checkoutDialogType == 12 &&
		    g_checkoutMode == 0x100) {
			fgdlParam.langIndex = CheckoutPageBase::GetPluginLocale();
		} else {
			fgdlParam.langIndex = CheckoutGetLanguageIndex();
		}
		int pid = sceKernelGetProcessId();
		ret = sceAppMgrAppParamGetString(pid, 12, fgdlParam.titleId, 0x10u);
		if (ret == 0) {
			ret = CheckoutBgdlRequestFgdlTitle(&fgdlParam, &outParam);
			if (ret == (int32_t)0x80103A45u) {
				ret = 0;
			}
		}
	}

	CheckoutBgdlTerm();
	return ret;
}

static void Job19_RequestFgdlFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	if (item->IsCanceled())
		return;

	if (result != 0) {
		manager->ReportError(result);
	} else {
		manager->Abort(0, false);
	}
}

static int Job20_DeleteCartRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	(void)item;
	if (manager->m_commerceClient != NULL) {
		return manager->m_commerceClient->DeleteCart();
	}
	return 0;
}

static void Job20_DeleteCartFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;
	if (item->IsCanceled())
		return;

	if (result != 0) {
		manager->ReportError(result);
		return;
	}

	paf::common::SharedPtr<paf::job::JobItem> job(new CheckoutAnalyticsJob(16, 0));
	CheckoutAnalyticsManager::GetInstance()->PostJob(job);
	if (manager->m_commerceClient != NULL) {
		manager->m_commerceClient->ResetContext();
	}
	manager->Abort(0, false);
}

static int Job21_AutoDownloadRun(paf::job::JobItem *item, CheckoutManager *manager)
{
	CheckoutBgdlConnectParam bgdlParam;
	sce_paf_memset(&bgdlParam, 0, sizeof(bgdlParam));
	bgdlParam.budgetMode = (g_checkoutMode == 0x100) ? 3 : 2;
	int ret = CheckoutBgdlInit(&bgdlParam);
	if (ret != 0)
		return ret;

	if (!item->IsCanceled()) {
		CheckoutDownloadData *dlData = CheckoutGetDownloadData();
		int32_t startIdx = 0;
		int32_t endIdx = (int32_t)dlData->m_items.size() - 1;
		if (dlData->m_errorCode >= 0) {
			startIdx = dlData->m_errorCode - (int32_t)dlData->m_totalCount;
			endIdx = startIdx;
		}

		for (int32_t idx = startIdx; idx <= endIdx; ++idx) {
			CheckoutDownloadItem *dlItem = dlData->m_items[idx];
			if (dlItem == NULL || (dlItem->downloadFlags & 0x8000000u) == 0)
				continue;

			int32_t drmMode = 0;
			if (dlItem->platformType == 2) {
				drmMode = 1;
			} else if (dlItem->platformType == 4) {
				drmMode = 2;
			} else {
				paf::string prefix = g_checkoutPsmTitleId;
				if (CheckoutPsmIsInTitleList(dlItem->drmType.c_str(), prefix.c_str()) != 0) {
					drmMode = 3;
				}
			}

			uint32_t psmTotal = 0;
			uint32_t psmUsed = 0;
			ret = manager->m_drmClient->Init(drmMode);
			if (ret >= 0 && !item->IsCanceled()) {
				CheckoutBillingInfoBuf billingBuf;
				ret = manager->m_commerceClient->GetBillingInfo(&billingBuf);
				if (ret >= 0 && !item->IsCanceled()) {
					bool forceAct = false;
					while (true) {
						CheckoutDrmActivateParam actParam;
						actParam.outTotal = &psmTotal;
						actParam.outUsed = &psmUsed;
						actParam.callbackArg = billingBuf.ticketData;
						ret = manager->m_drmClient->Activate(&actParam, forceAct);
						if (ret < 0) {
							CheckoutSessionData *session = CheckoutGetSessionData();
							session->hasTicket = true;
							session->walletLimit = psmTotal;
							session->currencyDecimals = psmUsed;
							break;
						}
						if (item->IsCanceled())
							break;

						if (manager->m_flagC || dlItem->isDownloadable) {
							CheckoutBgdlAutoDownloadParam autoParam;
							sce_paf_memset(&autoParam, 0, sizeof(autoParam));
							if (!forceAct &&
							    CheckoutDownloadIconToWorkDir(dlItem->skuId.c_str(), "icon.png") == 0) {
								sce_paf_snprintf(autoParam.iconPath, 0x100u, "%s",
										 "ur0:temp/checkout/icon.png");
							}
							sce_paf_snprintf(autoParam.contentId, 0x34u, "%s",
									 dlItem->contentId.c_str());

							paf::wstring chosenTitle;
							if (drmMode != 0) {
								chosenTitle = dlItem->titleName.c_str();
							} else {
								paf::string prefix = g_checkoutPsmTitleId;
								if (CheckoutPsmIsInTitleList(dlItem->drmType.c_str(), prefix.c_str()) != 0) {
									chosenTitle = dlItem->titleName.c_str();
								} else {
									chosenTitle = dlItem->platformName.c_str();
								}
							}
							paf::string titleUtf8 = CheckoutWstringToUtf8(chosenTitle);
							sce_paf_snprintf(autoParam.titleName, 0x101u, "%s", titleUtf8.c_str());
							autoParam.contentSize = dlItem->contentSize;
							autoParam.purchaseDate = dlItem->currentDate;
							ret = CheckoutBgdlStartAutoDownload(&autoParam);
							if (ret != (int32_t)0x80105051u)
								break;
							forceAct = true;
						} else {
							char titleBuf[52];
							sce_paf_memset(titleBuf, 0, sizeof(titleBuf));
							sce_paf_snprintf(titleBuf, sizeof(titleBuf), "%s",
									 dlItem->contentId.c_str());
							ret = CheckoutBgdlStartTitleDownload(titleBuf);
							if (ret != (int32_t)0x80105051u)
								break;
							forceAct = true;
						}
					}
				}
			}
			manager->m_drmClient->Term();
			if (ret < 0 || item->IsCanceled())
				break;
		}
	}

	CheckoutBgdlTerm();
	return ret;
}

static void Job21_AutoDownloadFinish(paf::job::JobItem *item, CheckoutManager *manager, int result)
{
	CheckoutPageBase::DecBusyCount();
	SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
	CheckoutPageBase::s_dialogId = -1;
	if (item->IsCanceled())
		return;

	CheckoutDownloadData *dlData = CheckoutGetDownloadData();
	if (result != 0) {
		manager->ReportError(result);
	} else {
		if (dlData->m_errorCode < 0) {
			manager->m_pageController->PushPage(0x207);
		} else {
			dlData->m_errorCode = -1;
		}
		manager->m_flagC = false;
	}
}

/* -------------------------------------------------------------------------- */
/* Legal dialog callbacks (0x8100BAB4..0x8100BCE7)                            */
/* -------------------------------------------------------------------------- */

void CheckoutLegalAcceptPreorderCallback::OnAccept()
{
	if (m_manager != NULL) {
		m_manager->m_pageController->PopToPage(0, -1, true);
		CheckoutPageBase::OpenWaitDialog(
			paf::wstring(CheckoutPageBase::GetString(0x632B6733u)),
			false, NULL, true);
		m_manager->StartJob(3);
	}
}

void CheckoutLegalAcceptPurchaseCallback::OnAccept()
{
	if (m_manager == NULL)
		return;

	if (m_dialogType == 4 && m_manager->m_storeXmlParser->HasLegalText(6)) {
		m_manager->m_pageController->PopToPage(0, -1, true);
		CheckoutLegalAcceptPurchaseCallback *cb =
			new CheckoutLegalAcceptPurchaseCallback(m_manager, 5);
		m_manager->m_pageController->PushCustomDialog(5, (int32_t)(intptr_t)cb);
		return;
	}

	m_manager->m_pageController->PopToPage(0, -1, true);
	CheckoutPageBase::OpenWaitDialog(
		paf::wstring(CheckoutPageBase::GetString(0x632B6733u)),
		false, NULL, true);
	CheckoutCartData *cart = CheckoutGetCartData();
	bool hasDownloadable = false;
	for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
	     it != cart->m_items.end(); ++it) {
		if ((*it)->isDownloadable) {
			hasDownloadable = true;
			break;
		}
	}
	m_manager->StartJob(hasDownloadable ? 4 : 7);
}

void CheckoutLegalAcceptRedeemCallback::OnAccept()
{
	if (m_manager != NULL) {
		m_manager->m_pageController->PopToPage(0, -1, true);
		m_manager->StartJob(13);
	}
}

void CheckoutLegalAcceptRedeemCallback::OnCancel()
{
	m_manager->Abort((int32_t)0x80102201u, false);
}
