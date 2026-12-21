/*
 * bindlib/bindlib.cpp: SceBindLib implementation for PSN account binding,
 * SceNpCommerce2 async tasks, SceNpManager auth polling, and SceBindLibJobQueue
 * (0x81046ce0..0x81049de4).
 */
#include "bindlib/bindlib.h"

#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <kernel/processmgr.h>
#include <kernel/sysmodule.h>
#include <rtc/rtc.h>
#include <std/ctype.h>
#include <std/stdlib.h>
#include <std/string.h>

extern "C" {
int32_t sceNpCheckCallback(void);
int32_t sceNpCommerce2Init(void);
int32_t sceNpCommerce2Term(void);
int32_t sceNpCommerce2DestroyReq(uint32_t reqId);
int32_t sceNpCommerce2AbortReq(uint32_t reqId);

int32_t SceNpCommerce2_115DF6B1(void *res, void *buf, uint32_t size);
int32_t SceNpCommerce2_1CC9B661(uint32_t reqId);
int32_t SceNpCommerce2_1EC16D19(uint32_t ctxId);
int32_t SceNpCommerce2_2AD3766D(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *recvSize);
int32_t SceNpCommerce2_2AF9CC74(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_2DC2A0F9(uint32_t reqId);
int32_t SceNpCommerce2_4615377F(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_486D6DE3(void *res, const void *buf, uint32_t size);
int32_t SceNpCommerce2_4A36892A(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *recvSize);
int32_t SceNpCommerce2_4C406B2A(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_536DA1DA(uint32_t reqId);
int32_t SceNpCommerce2_5AB115CE(void *res, void *outAcct);
int32_t SceNpCommerce2_5D8B5B59(void *res, void *buf, uint32_t size);
int32_t SceNpCommerce2_5E7B03D8(void *res, uint32_t idx, void *outEntry);
int32_t SceNpCommerce2_7E3C9196(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *recvSize);
int32_t SceNpCommerce2_85587466(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *recvSize);
int32_t SceNpCommerce2_8ECAE666(uint32_t ctxId, int32_t serverEnv);
int32_t SceNpCommerce2_94B068D1(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *recvSize);
int32_t SceNpCommerce2_9F34247B(uint32_t reqId, const void *cardParam);
int32_t SceNpCommerce2_AA090F5E(uint32_t version, uint32_t *ctxId);
int32_t SceNpCommerce2_AEB340A6(void *res, void *outDetail);
int32_t SceNpCommerce2_B37493FA(void *res, void *outAcct);
int32_t SceNpCommerce2_B38AB217(uint32_t reqId);
int32_t SceNpCommerce2_B75D54D3(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_BFDC7B9F(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *recvSize);
int32_t SceNpCommerce2_C07A3248(uint32_t reqId, void *buf, uint32_t bufSize, uint32_t *recvSize);
int32_t SceNpCommerce2_C46EB548(void *res, void *outSubAcct);
int32_t SceNpCommerce2_C737A929(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_C7B04A45(uint32_t reqId, const char *email, const char *password);
int32_t SceNpCommerce2_EA4A4CAE(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_F88D6E68(uint32_t ctxId, uint32_t *reqId);
int32_t SceNpCommerce2_FE0EB375(uint32_t reqId, int32_t mode, const char *email,
				const char *password, int32_t flags);

int32_t SceNpManager_0F6AC47E(int32_t reqHandle, int32_t checkLevel, int32_t cacheOpt,
			      int32_t mode, int32_t *outFlag);
int32_t SceNpManager_27112D01(void);
int32_t SceNpManager_29C9B8A5(int32_t reqId);
int32_t SceNpManager_80036A44(int32_t reqId);
int32_t SceNpManager_96534006(int32_t authId, int32_t *outResult);
int32_t SceNpManager_D157DC12(int32_t mode);
int32_t SceNpManager_D1D191FB(int32_t authId);
int32_t SceNpManager_E41932D4(int32_t *outAuthId, int32_t flags);
int32_t SceNpManager_EB16514C(int32_t authId);
int32_t SceNpManager_ED12AF16(const char *email, const char *password, const uint64_t *accountId,
			      const char *onlineId);
int32_t SceNpManager_FAEA7A73(int32_t authId);

int32_t sceRegMgrSrvGetRegion(void);
int32_t sceRegMgrSetKeys(const char *category, const void *keys, int32_t count);
}

#define SCE_SYSMODULE_NP_COMMERCE2_ID	0x0018
#define BINDLIB_RECV_BUF_SIZE		0x10000U

namespace bindlib {

struct RegKeyEntry {
	uint32_t structSize;
	const char *name;
	uint16_t type;
	uint16_t size;
	int32_t value;
};

typedef void *(*AllocFunc)(SceSize size);
typedef void (*FreeFunc)(void *ptr);

static AccountState *s_accountState = NULL;
static CardState *s_cardState = NULL;
static paf::job::JobQueue *s_commerceQueue = NULL;
static void *s_commerceRecvBuf = NULL;

static Task *s_runningTask = NULL;
static paf::job::JobQueue *s_envQueue = NULL;
static AllocFunc s_envAlloc = NULL;
static FreeFunc s_envFree = NULL;

class Context;
static Context *s_context = NULL;

static bool s_commerceInited = false;
static bool s_commerceModLoaded = false;
static bool s_commerceLibInited = false;
static uint32_t s_commerceCtxId = 0;
static bool s_commerceSessionActive = false;

static const char *const kLangCodes[20] = {
	"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko",
	"ch", "zh", "fi", "sv", "da", "no", "pl", "pt", "en", "tr"
};

static const char *const kLegalDocSuffixes[7] = {
	"_tosua_", "_privacy_", "_about_", "_health_", "_rating_",
	"_copyright_", "_softwareusage_"
};

static const RegKeyEntry kNpSaveKeys5[5] = {
	{ 16, "country", 1, 3, 0 },
	{ 16, "lang", 1, 6, 0 },
	{ 16, "yob", 0, 4, 0 },
	{ 16, "mob", 0, 4, 0 },
	{ 16, "dob", 0, 4, 0 }
};

static const RegKeyEntry kNpSaveKeys6[6] = {
	{ 16, "country", 1, 3, 0 },
	{ 16, "lang", 1, 6, 0 },
	{ 16, "yob", 0, 4, 0 },
	{ 16, "mob", 0, 4, 0 },
	{ 16, "dob", 0, 4, 0 },
	{ 16, "login_id", 1, 65, 0 }
};

/* --- Environment & allocator helpers (0x810498e0..0x8104995c, 0x81049d5a..0x81049d6c) --- */

static __attribute__((noinline)) void envFree(void *ptr);
static __attribute__((noinline)) paf::job::JobQueue *envGetQueue();

static void commerceBindQueue()
{
	s_commerceQueue = envGetQueue();
}

static inline __attribute__((always_inline)) int32_t commerceTermInline()
{
	if (!s_commerceInited)
		return 0;
	if (s_commerceCtxId != 0) {
		SceNpCommerce2_1EC16D19(s_commerceCtxId);
		s_commerceCtxId = 0;
	}
	if (s_commerceRecvBuf != NULL) {
		envFree(s_commerceRecvBuf);
		s_commerceRecvBuf = NULL;
	}
	s_commerceSessionActive = false;
	if (s_commerceLibInited) {
		sceNpCommerce2Term();
		s_commerceLibInited = false;
	}
	if (s_commerceModLoaded) {
		sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_COMMERCE2_ID);
		s_commerceModLoaded = false;
	}
	s_commerceInited = false;
	return 0;
}

static int32_t commerceTerm()
{
	return commerceTermInline();
}

static void commerceUnbindQueue()
{
	commerceTermInline();
	s_commerceQueue = NULL;
}

static void envInit(paf::job::JobQueue *queue, AllocFunc allocFn, FreeFunc freeFn)
{
	s_envQueue = queue;
	s_envAlloc = allocFn;
	s_envFree = freeFn;
	commerceBindQueue();
}

static void envTerm()
{
	commerceUnbindQueue();
	s_envQueue = NULL;
	s_envAlloc = NULL;
	s_envFree = NULL;
}

static void *envAlloc(SceSize size)
{
	return s_envAlloc(size);
}

static __attribute__((noinline)) void envFree(void *ptr)
{
	if (ptr != NULL)
		s_envFree(ptr);
}

static __attribute__((noinline)) paf::job::JobQueue *envGetQueue()
{
	return s_envQueue;
}

static void *defaultAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

static void defaultFree(void *ptr)
{
	sce_paf_free(ptr);
}

/* --- PowerTickGuard (0x810494d8..0x81049574) --- */

PowerTickGuard::PowerTickGuard()
	: m_registered(false)
{
}

PowerTickGuard::~PowerTickGuard()
{
	if (m_registered) {
		paf::common::MainThreadCallList::Unregister(OnMainThreadTick, this);
		m_registered = false;
	}
}

void PowerTickGuard::Start()
{
	if (!m_registered) {
		m_registered = true;
		paf::common::MainThreadCallList::Register(OnMainThreadTick, this);
	}
}

void PowerTickGuard::OnMainThreadTick(void *userdata)
{
	(void)userdata;
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}

/* --- TaskRunner & Task / JobTask (0x81049574..0x810498e0) --- */

static bool isTaskRunning()
{
	return s_runningTask != NULL;
}

static void cancelRunningTask()
{
	if (s_runningTask != NULL)
		s_runningTask->Abort();
}

static void submitTask(Task *task)
{
	if (task == NULL)
		return;
	if (s_runningTask != NULL) {
		task->NotifyCallback(-2136014815); /* 0x80AF0021 */
		delete task;
	} else {
		s_runningTask = task;
		task->Start();
	}
}

Task::~Task()
{
	if (m_callback != NULL) {
		delete m_callback;
		m_callback = NULL;
	}
}

void Task::FinishAndDelete(int32_t result)
{
	Task *cur = s_runningTask;
	s_runningTask = NULL;
	NotifyCallback(result);
	if (cur != NULL)
		delete cur;
}

void Task::NotifyCallback(int32_t result)
{
	Callback *cb = m_callback;
	if (cb != NULL) {
		m_callback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

JobTask::~JobTask()
{
}

void JobTask::Start()
{
	paf::common::SharedPtr<paf::job::JobItem> item(static_cast<paf::job::JobItem *>(this));
	m_queue->Enqueue(item);
}

void JobTask::Abort()
{
	paf::job::JobItem::Cancel();
}

void JobTask::FinishAndDelete(int32_t result)
{
	s_runningTask = NULL;
	NotifyCallback(result);
}

void JobTask::Finish(int32_t result)
{
	if (IsCanceled())
		result = -1;
	FinishAndDelete(result);
}

/* --- Operation base (0x81046fa8..0x81047088) --- */

Operation::~Operation()
{
}

void Operation::Start(Callback *callback)
{
	m_callback = callback;
}

void Operation::Complete(int32_t result)
{
	m_result = result;
	DispatchComplete();
}

void Operation::DispatchComplete()
{
	if (isTaskRunning()) {
		cancelRunningTask();
		return;
	}
	Callback *cb = m_callback;
	if (cb != NULL) {
		int32_t res = m_result;
		m_callback = NULL;
		cb->Invoke(res);
		delete cb;
	}
}

void Operation::Abort()
{
	Complete(-1);
}

/* --- AccountState (0x81047f06..0x81048482) --- */

AccountState::~AccountState()
{
}

void AccountState::Create()
{
	if (s_accountState == NULL)
		s_accountState = new AccountState();
}

void AccountState::Destroy()
{
	if (s_accountState != NULL) {
		delete s_accountState;
		s_accountState = NULL;
	}
}

void AccountState::ResetCredentials(const char *email, const char *password)
{
	sce_paf_memset(m_email, 0, sizeof(m_email));
	if (email != NULL)
		sce_paf_strncpy(m_email, email, sizeof(m_email) - 1);
	sce_paf_memset(m_password, 0, sizeof(m_password));
	if (password != NULL)
		sce_paf_strncpy(m_password, password, sizeof(m_password) - 1);
	sce_paf_memset(m_onlineId, 0, sizeof(m_onlineId));
	m_accountId = 0;
	m_country.assign(NULL, 0);
	m_lang.assign(NULL, 0);
	m_langIndex = -1;
	m_yob = 0;
	m_mob = 0;
	m_dob = 0;
	m_accountFlag = 0;
	if (s_cardState != NULL)
		s_cardState->ClearCardType();
}

int32_t AccountState::UpdateFromCommerce(const CommerceAccountData *data)
{
	char country[4];
	for (int32_t i = 0; i < 2; ++i)
		country[i] = (char)sce_paf_tolower(data->countryCode[i]);
	country[2] = '\0';

	if (sceRegMgrSrvGetRegion() == 13 && sce_paf_strncmp(country, "cn", 2) != 0)
		return -2141908921; /* 0x80551047 */

	m_country.assign(country, sce_paf_strlen(country));
	m_lang.assign(data->langCode, (data->langCode != NULL) ? sce_paf_strlen(data->langCode) : 0);

	for (int32_t i = 0; i < 20; ++i) {
		if (sce_paf_strcmp(kLangCodes[i], data->langCode) == 0)
			m_langIndex = i;
	}
	if (m_langIndex == -1)
		m_langIndex = 1;

	sce_paf_strncpy(m_onlineId, data->onlineId, 16);
	m_onlineId[16] = '\0';
	m_accountId = data->accountId;

	paf::rtc::Tick tick;
	paf::rtc::DateTime dt;
	if (paf::rtc::GetCurrentNetworkTick(&tick) < 0)
		paf::rtc::GetCurrentTick(&tick);
	paf::rtc::ConvertTickToDateTime(&tick, &dt, NULL);

	m_yob = (int32_t)dt.year - data->age;
	m_mob = dt.month;
	m_dob = dt.day;
	return 0;
}

int32_t AccountState::UpdateAccountFlag(const CommerceSubAccountData *data)
{
	switch (data->accountFlag) {
	case 5:
		m_accountFlag = 4;
		break;
	case 4:
		m_accountFlag = 3;
		break;
	case 3:
		m_accountFlag = 2;
		break;
	default:
		m_accountFlag = (data->accountFlag != 1) ? 1 : 0;
		break;
	}
	return 0;
}

int32_t AccountState::BuildLegalUrl(uint32_t docType, paf::string *outUrl)
{
	if (docType > 6)
		return -2136014705; /* 0x80AF008F */
	if (m_country.empty() || m_lang.empty())
		return -2136014844; /* 0x80AF0004 */
	if (docType == 6 && m_accountFlag != 1)
		return -2136014705; /* 0x80AF008F */

	*outUrl = "http://legaldoc.dl.playstation.net/ps3-eula/psn/";
	outUrl->append(m_country);
	*outUrl += kLegalDocSuffixes[docType];
	outUrl->append(m_lang);
	*outUrl += ".html";
	return 0;
}

/* --- CardState (0x81048482..0x8104872c) --- */

CardState::~CardState()
{
}

void CardState::Create()
{
	if (s_cardState == NULL)
		s_cardState = new CardState();
}

void CardState::Destroy()
{
	if (s_cardState != NULL) {
		delete s_cardState;
		s_cardState = NULL;
	}
}

int32_t CardState::ParseFromCommerce(const void *buf, uint32_t size)
{
	CommerceCardResult cardRes;
	CommerceCardDetail detail;
	CommerceCardTypeEntry entry;

	int32_t ret = SceNpCommerce2_486D6DE3(&cardRes, buf, size);
	if (ret < 0)
		return ret;
	ret = SceNpCommerce2_AEB340A6(&cardRes, &detail);
	if (ret < 0)
		return ret;

	for (uint32_t i = 0; i < cardRes.cardTypeCount; ++i) {
		ret = SceNpCommerce2_5E7B03D8(&cardRes, i, &entry);
		if (ret < 0)
			return ret;
		if (sce_paf_strcmp(entry.cardType, detail.cardType) == 0) {
			m_displayName.assign(entry.displayName,
					     (entry.displayName != NULL)
						     ? sce_paf_strlen(entry.displayName)
						     : 0);
			break;
		}
	}

	m_isMaestroOrSolo = (sce_paf_strcmp(detail.cardType, "Maestro") == 0 ||
			     sce_paf_strcmp(detail.cardType, "Solo") == 0)
				    ? 1
				    : 0;
	m_cardType.assign(detail.cardType,
			  (detail.cardType != NULL) ? sce_paf_strlen(detail.cardType) : 0);
	m_holderName.assign(detail.holderName,
			    (detail.holderName != NULL) ? sce_paf_strlen(detail.holderName) : 0);
	m_maskedNumber.assign(detail.maskedNumber,
			      (detail.maskedNumber != NULL) ? sce_paf_strlen(detail.maskedNumber)
							    : 0);
	m_langIndex = s_accountState->m_langIndex;
	m_accountFlag = s_accountState->m_accountFlag;
	return 0;
}

void CardState::ClearCardType()
{
	m_cardType.assign(NULL, 0);
}

void CardState::SetCardInput(const NpAccountCreateParam *param)
{
	if (m_cardType.empty())
		return;
	m_expireYear = param->region;
	m_expireMonth = param->language;
	sce_paf_memset(m_securityCode, 0, 5);
	sce_paf_memset(m_issueNumber, 0, 5);
	if (m_isMaestroOrSolo != 0) {
		sce_paf_strncpy(m_issueNumber, param->postalCode.c_str(), 4);
		m_startYear = param->birthYear;
		m_startMonth = param->birthMonth;
	} else {
		sce_paf_strncpy(m_securityCode, param->country.c_str(), 4);
		m_startYear = 0;
		m_startMonth = 0;
	}
}

/* --- Commerce2 lifecycle & tasks (0x81048884..0x810493a6) --- */

static int32_t commerceSetServerEnv(int32_t envMode)
{
	int32_t mapped;
	switch (envMode) {
	case 1: mapped = 6; break;
	case 2: mapped = 1; break;
	case 3: mapped = 7; break;
	case 4: mapped = 8; break;
	default: mapped = 5; break;
	}
	return SceNpCommerce2_8ECAE666(s_commerceCtxId, mapped);
}

static int32_t commerceInit()
{
	if (s_commerceInited)
		return 0;

	int32_t ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_COMMERCE2_ID);
	if (ret >= 0) {
		s_commerceModLoaded = true;
		ret = sceNpCommerce2Init();
		if (ret >= 0) {
			s_commerceLibInited = true;
			s_commerceRecvBuf = envAlloc(BINDLIB_RECV_BUF_SIZE);
			if (s_commerceRecvBuf == NULL) {
				ret = -2136014814; /* 0x80AF0022 */
			} else {
				ret = SceNpCommerce2_AA090F5E(2, &s_commerceCtxId);
				if (ret >= 0) {
					commerceSetServerEnv(0);
					s_commerceInited = true;
				}
			}
		}
	}
	if (ret < 0)
		commerceTermInline();
	return ret;
}

class CommerceInitTask : public JobTask {
public:
	explicit CommerceInitTask(Callback *callback)
		: JobTask(s_commerceQueue, callback, NULL)
	{
	}
	virtual ~CommerceInitTask() {}
	virtual int32_t Run()
	{
		return commerceInit();
	}
};

class CommerceTermTask : public JobTask {
public:
	explicit CommerceTermTask(Callback *callback)
		: JobTask(s_commerceQueue, callback, NULL)
	{
	}
	virtual ~CommerceTermTask() {}
	virtual int32_t Run()
	{
		return commerceTerm();
	}
};

class CommerceReqTask : public JobTask {
public:
	inline __attribute__((noinline)) explicit CommerceReqTask(Callback *callback)
		: JobTask(s_commerceQueue, callback, NULL),
		  m_reqId(0),
		  m_recvSize(0)
	{
	}
	virtual ~CommerceReqTask() {}
	virtual void Finish(int32_t result)
	{
		if (result == -2141908987) /* 0x80551005 */
			s_commerceSessionActive = false;
		JobTask::Finish(result);
	}
	virtual int32_t Run()
	{
		int32_t ret = CreateReq();
		if (ret >= 0) {
			if (IsCanceled()) {
				ret = -1;
			} else {
				ret = StartReq();
				if (ret >= 0)
					ret = GetResult();
			}
		}
		if (m_reqId != 0) {
			sceNpCommerce2DestroyReq(m_reqId);
			m_reqId = 0;
		}
		return ret;
	}
	virtual int32_t CreateReq() = 0;
	virtual int32_t StartReq() = 0;
	virtual int32_t GetResult() = 0;
	virtual void Cancel()
	{
		if (m_reqId != 0)
			sceNpCommerce2AbortReq(m_reqId);
		paf::job::JobItem::Cancel();
	}

protected:
	uint32_t m_reqId;
	uint32_t m_recvSize;
};

class LogoutReqTask : public CommerceReqTask {
public:
	explicit LogoutReqTask(Callback *callback) : CommerceReqTask(callback) {}
	virtual ~LogoutReqTask() {}
	virtual void NotifyCallback(int32_t result)
	{
		(void)result;
		s_commerceSessionActive = false;
		Task::NotifyCallback(0);
	}
	virtual int32_t Run()
	{
		if (s_commerceSessionActive)
			return CommerceReqTask::Run();
		return 0;
	}
	virtual int32_t CreateReq()
	{
		return SceNpCommerce2_C737A929(s_commerceCtxId, &m_reqId);
	}
	virtual int32_t StartReq()
	{
		return SceNpCommerce2_2DC2A0F9(m_reqId);
	}
	virtual int32_t GetResult()
	{
		return SceNpCommerce2_7E3C9196(m_reqId, s_commerceRecvBuf,
					       BINDLIB_RECV_BUF_SIZE, &m_recvSize);
	}
};

static void logoutSyncIfActive()
{
	LogoutReqTask *task = new LogoutReqTask(NULL);
	if (task != NULL) {
		int32_t ret = task->Run();
		task->NotifyCallback(ret);
		delete task;
	}
}

class CheckAccountReqTask : public CommerceReqTask {
public:
	explicit CheckAccountReqTask(Callback *callback) : CommerceReqTask(callback) {}
	virtual ~CheckAccountReqTask() {}
	virtual int32_t Run()
	{
		if (s_commerceSessionActive)
			logoutSyncIfActive();
		return CommerceReqTask::Run();
	}
	virtual int32_t CreateReq()
	{
		commerceSetServerEnv(0);
		return SceNpCommerce2_4C406B2A(s_commerceCtxId, &m_reqId);
	}
	virtual int32_t StartReq()
	{
		return SceNpCommerce2_C7B04A45(m_reqId, s_accountState->m_email,
					       s_accountState->m_password);
	}
	virtual int32_t GetResult()
	{
		return SceNpCommerce2_BFDC7B9F(m_reqId, s_commerceRecvBuf,
					       BINDLIB_RECV_BUF_SIZE, &m_recvSize);
	}
	virtual void NotifyCallback(int32_t result)
	{
		if (result >= 0) {
			uint8_t resBuf[104];
			CommerceAccountData acct;
			result = SceNpCommerce2_5D8B5B59(resBuf, s_commerceRecvBuf, m_recvSize);
			if (result >= 0) {
				result = SceNpCommerce2_5AB115CE(resBuf, &acct);
				if (result >= 0)
					result = s_accountState->UpdateFromCommerce(&acct);
			}
		} else if (result == -2141909101) { /* 0x80550F93 */
			result = -2141908972; /* 0x80551014 */
		}
		Task::NotifyCallback(result);
	}
};

class LoginReqTask : public CommerceReqTask {
public:
	explicit LoginReqTask(Callback *callback) : CommerceReqTask(callback) {}
	virtual ~LoginReqTask() {}
	virtual int32_t Run()
	{
		if (s_commerceSessionActive)
			logoutSyncIfActive();
		return CommerceReqTask::Run();
	}
	virtual int32_t CreateReq()
	{
		commerceSetServerEnv(1);
		return SceNpCommerce2_B75D54D3(s_commerceCtxId, &m_reqId);
	}
	virtual int32_t StartReq()
	{
		return SceNpCommerce2_FE0EB375(m_reqId, 1, s_accountState->m_email,
					       s_accountState->m_password, 0);
	}
	virtual int32_t GetResult()
	{
		return SceNpCommerce2_4A36892A(m_reqId, s_commerceRecvBuf,
					       BINDLIB_RECV_BUF_SIZE, &m_recvSize);
	}
	virtual void NotifyCallback(int32_t result)
	{
		if (result >= 0) {
			uint8_t resBuf[112];
			CommerceAccountData acct;
			CommerceSubAccountData subAcct;
			s_commerceSessionActive = true;
			result = SceNpCommerce2_115DF6B1(resBuf, s_commerceRecvBuf, m_recvSize);
			if (result >= 0) {
				result = SceNpCommerce2_B37493FA(resBuf, &acct);
				if (result >= 0) {
					result = s_accountState->UpdateFromCommerce(&acct);
					if (result >= 0) {
						result = SceNpCommerce2_C46EB548(resBuf, &subAcct);
						if (result >= 0)
							result = s_accountState->UpdateAccountFlag(&subAcct);
					}
				}
			}
		}
		Task::NotifyCallback(result);
	}
};

class GetCardReqTask : public CommerceReqTask {
public:
	explicit GetCardReqTask(Callback *callback) : CommerceReqTask(callback) {}
	virtual ~GetCardReqTask() {}
	virtual int32_t CreateReq()
	{
		return SceNpCommerce2_EA4A4CAE(s_commerceCtxId, &m_reqId);
	}
	virtual int32_t StartReq()
	{
		return SceNpCommerce2_1CC9B661(m_reqId);
	}
	virtual int32_t GetResult()
	{
		return SceNpCommerce2_85587466(m_reqId, s_commerceRecvBuf,
					       BINDLIB_RECV_BUF_SIZE, &m_recvSize);
	}
	virtual void NotifyCallback(int32_t result)
	{
		if (result >= 0)
			s_cardState->ParseFromCommerce(s_commerceRecvBuf, m_recvSize);
		Task::NotifyCallback(result);
	}
};

class AgreeEulaReqTask : public CommerceReqTask {
public:
	explicit AgreeEulaReqTask(Callback *callback) : CommerceReqTask(callback) {}
	virtual ~AgreeEulaReqTask() {}
	virtual int32_t CreateReq()
	{
		return SceNpCommerce2_2AF9CC74(s_commerceCtxId, &m_reqId);
	}
	virtual int32_t StartReq()
	{
		return SceNpCommerce2_B38AB217(m_reqId);
	}
	virtual int32_t GetResult()
	{
		return SceNpCommerce2_C07A3248(m_reqId, s_commerceRecvBuf,
					       BINDLIB_RECV_BUF_SIZE, &m_recvSize);
	}
};

class UpdateCardReqTask : public CommerceReqTask {
public:
	explicit UpdateCardReqTask(Callback *callback) : CommerceReqTask(callback) {}
	virtual ~UpdateCardReqTask() {}
	virtual int32_t CreateReq()
	{
		return SceNpCommerce2_F88D6E68(s_commerceCtxId, &m_reqId);
	}
	virtual int32_t StartReq()
	{
		CommerceCardUpdateParam param;
		sce_paf_memset(&param, 0, sizeof(param));
		param.startMonth = s_cardState->m_startMonth;
		param.startYear = s_cardState->m_startYear;
		param.expireMonth = s_cardState->m_expireMonth;
		param.expireYear = s_cardState->m_expireYear;
		param.securityCode = s_cardState->m_securityCode;
		param.issueNumber = s_cardState->m_issueNumber;
		return SceNpCommerce2_9F34247B(m_reqId, &param);
	}
	virtual int32_t GetResult()
	{
		return SceNpCommerce2_94B068D1(m_reqId, s_commerceRecvBuf,
					       BINDLIB_RECV_BUF_SIZE, &m_recvSize);
	}
};

class LoginForResetReqTask : public CommerceReqTask {
public:
	explicit LoginForResetReqTask(Callback *callback) : CommerceReqTask(callback) {}
	virtual ~LoginForResetReqTask() {}
	virtual int32_t Run()
	{
		if (s_commerceSessionActive)
			logoutSyncIfActive();
		return CommerceReqTask::Run();
	}
	virtual int32_t CreateReq()
	{
		commerceSetServerEnv(4);
		return SceNpCommerce2_B75D54D3(s_commerceCtxId, &m_reqId);
	}
	virtual int32_t StartReq()
	{
		return SceNpCommerce2_FE0EB375(m_reqId, 1, s_accountState->m_email,
					       s_accountState->m_password, 0);
	}
	virtual int32_t GetResult()
	{
		return SceNpCommerce2_4A36892A(m_reqId, s_commerceRecvBuf,
					       BINDLIB_RECV_BUF_SIZE, &m_recvSize);
	}
	virtual void NotifyCallback(int32_t result)
	{
		if (result == -2141908892 || result >= 0) { /* 0x80551064 */
			uint8_t resBuf[112];
			CommerceAccountData acct;
			s_commerceSessionActive = true;
			result = SceNpCommerce2_115DF6B1(resBuf, s_commerceRecvBuf, m_recvSize);
			if (result >= 0) {
				result = SceNpCommerce2_B37493FA(resBuf, &acct);
				if (result >= 0)
					result = s_accountState->UpdateFromCommerce(&acct);
			}
		}
		Task::NotifyCallback(result);
	}
};

class ResetPasswordReqTask : public CommerceReqTask {
public:
	explicit ResetPasswordReqTask(Callback *callback) : CommerceReqTask(callback) {}
	virtual ~ResetPasswordReqTask() {}
	virtual int32_t CreateReq()
	{
		return SceNpCommerce2_4615377F(s_commerceCtxId, &m_reqId);
	}
	virtual int32_t StartReq()
	{
		return SceNpCommerce2_536DA1DA(m_reqId);
	}
	virtual int32_t GetResult()
	{
		return SceNpCommerce2_2AD3766D(m_reqId, s_commerceRecvBuf,
					       BINDLIB_RECV_BUF_SIZE, &m_recvSize);
	}
};

class SaveNpAccountTask : public JobTask {
public:
	explicit SaveNpAccountTask(Callback *callback)
		: JobTask(s_commerceQueue, callback, NULL)
	{
	}
	virtual ~SaveNpAccountTask() {}
	virtual int32_t Run()
	{
		char email[65];
		char password[33];
		char onlineId[17];
		uint64_t accountId = s_accountState->m_accountId;

		sce_paf_memset(email, 0, sizeof(email));
		sce_paf_strncpy(email, s_accountState->m_email, 64);
		sce_paf_memset(password, 0, sizeof(password));
		sce_paf_strncpy(password, s_accountState->m_password, 30);
		sce_paf_memset(onlineId, 0, 16);
		sce_paf_strncpy(onlineId, s_accountState->m_onlineId, 16);
		onlineId[16] = '\0';

		int32_t ret = SceNpManager_ED12AF16(email, password, &accountId, onlineId);
		if (ret < 0)
			return ret;

		RegKeyEntry keys[5];
		sce_paf_memcpy(keys, kNpSaveKeys5, sizeof(keys));
		keys[0].value = (int32_t)(uintptr_t)s_accountState->m_country.c_str();
		keys[1].value = (int32_t)(uintptr_t)s_accountState->m_lang.c_str();
		keys[2].value = s_accountState->m_yob;
		keys[3].value = s_accountState->m_mob;
		keys[4].value = s_accountState->m_dob;

		ret = sceRegMgrSetKeys("/CONFIG/NP", keys, 5);
		return (ret < 0) ? ret : 0;
	}
};

class CheckNpVersionTask : public JobTask {
public:
	explicit CheckNpVersionTask(Callback *callback)
		: JobTask(s_commerceQueue, callback, NULL),
		  m_reqId(-1)
	{
	}
	virtual ~CheckNpVersionTask() {}
	virtual int32_t Run()
	{
		int32_t flag = 0;
		int32_t ret = SceNpManager_D157DC12(3);
		if (ret >= 0) {
			m_reqId = ret;
			ret = SceNpManager_0F6AC47E(ret, 0, 0, 3, &flag);
			if (ret >= 0 && flag != 0)
				ret = -2;
		}
		if (m_reqId >= 0) {
			SceNpManager_80036A44(m_reqId);
			m_reqId = -1;
		}
		return ret;
	}
	virtual void Cancel()
	{
		if (m_reqId >= 0)
			SceNpManager_29C9B8A5(m_reqId);
		paf::job::JobItem::Cancel();
	}

private:
	int32_t m_reqId;
};

class LoginForSubAccountReqTask : public CommerceReqTask {
public:
	explicit LoginForSubAccountReqTask(Callback *callback) : CommerceReqTask(callback) {}
	virtual ~LoginForSubAccountReqTask() {}
	virtual int32_t Run()
	{
		if (s_commerceSessionActive)
			logoutSyncIfActive();
		return CommerceReqTask::Run();
	}
	virtual int32_t CreateReq()
	{
		commerceSetServerEnv(3);
		return SceNpCommerce2_B75D54D3(s_commerceCtxId, &m_reqId);
	}
	virtual int32_t StartReq()
	{
		return SceNpCommerce2_FE0EB375(m_reqId, 1, s_accountState->m_email,
					       s_accountState->m_password, 0);
	}
	virtual int32_t GetResult()
	{
		return SceNpCommerce2_4A36892A(m_reqId, s_commerceRecvBuf,
					       BINDLIB_RECV_BUF_SIZE, &m_recvSize);
	}
	virtual void NotifyCallback(int32_t result)
	{
		if (result >= 0 || result == -2141908904) { /* 0x80551058 */
			uint8_t resBuf[112];
			CommerceAccountData acct;
			s_commerceSessionActive = true;
			result = SceNpCommerce2_115DF6B1(resBuf, s_commerceRecvBuf, m_recvSize);
			if (result >= 0) {
				result = SceNpCommerce2_B37493FA(resBuf, &acct);
				if (result >= 0)
					result = s_accountState->UpdateFromCommerce(&acct);
			}
		}
		Task::NotifyCallback(result);
	}
};

class SaveNpKeys6Task : public JobTask {
public:
	explicit SaveNpKeys6Task(Callback *callback)
		: JobTask(s_commerceQueue, callback, NULL)
	{
	}
	virtual ~SaveNpKeys6Task() {}
	virtual int32_t Run()
	{
		RegKeyEntry keys[6];
		sce_paf_memcpy(keys, kNpSaveKeys6, sizeof(keys));
		keys[0].value = (int32_t)(uintptr_t)s_accountState->m_country.c_str();
		keys[1].value = (int32_t)(uintptr_t)s_accountState->m_lang.c_str();
		keys[2].value = s_accountState->m_yob;
		keys[3].value = s_accountState->m_mob;
		keys[4].value = s_accountState->m_dob;
		keys[5].value = (int32_t)(uintptr_t)s_accountState->m_email;
		return sceRegMgrSetKeys("/CONFIG/NP", keys, 6);
	}
};

/* --- AuthTask (0x810493a6..0x810494d8) --- */

class AuthTask : public Task {
public:
	explicit AuthTask(Callback *callback)
		: Task(callback), m_authId(0), m_canceled(false)
	{
	}
	virtual ~AuthTask() {}
	virtual void Start()
	{
		int32_t ret = SceNpManager_27112D01();
		if (ret < 0) {
			FinishAndDelete(ret);
			return;
		}
		ret = SceNpManager_E41932D4(&m_authId, 0);
		if (ret < 0) {
			FinishAndDelete(ret);
			return;
		}
		paf::common::MainThreadCallList::Register(OnPoll, this);
	}
	virtual void Abort()
	{
		m_canceled = true;
		if (m_authId != 0)
			SceNpManager_EB16514C(m_authId);
	}

private:
	static void OnPoll(void *userdata)
	{
		AuthTask *self = static_cast<AuthTask *>(userdata);
		int32_t result = 0;
		if (SceNpManager_D1D191FB(self->m_authId) == 2) {
			int32_t ret = SceNpManager_96534006(self->m_authId, &result);
			if (ret < 0)
				result = ret;
			int32_t id = self->m_authId;
			self->m_authId = 0;
			SceNpManager_FAEA7A73(id);
			if (self->m_canceled)
				result = -1;
			paf::common::MainThreadCallList::Unregister(OnPoll, self);
			self->FinishAndDelete(result);
		}
	}

	int32_t m_authId;
	bool m_canceled;
};

static void submitAuthTask(Callback *callback)
{
	submitTask(new AuthTask(callback));
}

/* --- Operations (0x81047088..0x81047f06, 0x81049d6c..0x81049de4) --- */

class SigninOp : public Operation {
public:
	SigninOp(const char *email, const char *password);
	virtual ~SigninOp() {}
	virtual void Start(Callback *callback)
	{
		Operation::Start(callback);
		submitTask(new CommerceInitTask(
			new MemberCallback<SigninOp>(this, &SigninOp::OnCommerceInit)));
	}

private:
	void OnCommerceInit(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new CheckAccountReqTask(
			new MemberCallback<SigninOp>(this, &SigninOp::OnCheckAccount)));
	}

	void OnCheckAccount(int32_t result)
	{
		switch (result) {
		case -2141908901: /* 0x8055105B */
			submitTask(new LoginReqTask(
				new MemberCallback<SigninOp>(this, &SigninOp::OnLoginForCard)));
			break;
		case -2141908892: /* 0x80551064 */
			submitTask(new LoginForResetReqTask(
				new MemberCallback<SigninOp>(this, &SigninOp::OnLoginForReset)));
			break;
		case -2141908904: /* 0x80551058 */
			submitTask(new LoginForSubAccountReqTask(
				new MemberCallback<SigninOp>(this, &SigninOp::OnLoginForSub)));
			break;
		default:
			if (result < 0) {
				Complete(result);
				return;
			}
			submitTask(new SaveNpAccountTask(
				new MemberCallback<SigninOp>(this, &SigninOp::OnSavedAccount)));
			break;
		}
	}

	void OnLoginForCard(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new GetCardReqTask(
			new MemberCallback<SigninOp>(this, &SigninOp::OnGetCard)));
	}

	void OnGetCard(int32_t result)
	{
		Complete((result < 0) ? result : -2141908901); /* 0x8055105B */
	}

	void OnSavedAccount(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new CommerceTermTask(
			new MemberCallback<SigninOp>(this, &SigninOp::OnDone)));
	}

	void OnLoginForReset(int32_t result)
	{
		Complete((result < 0) ? result : -2141908892); /* 0x80551064 */
	}

	void OnDone(int32_t result)
	{
		(void)result;
		Complete(0);
	}

	void OnLoginForSub(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new SaveNpKeys6Task(
			new MemberCallback<SigninOp>(this, &SigninOp::OnSavedSub)));
	}

	void OnSavedSub(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new CommerceTermTask(
			new MemberCallback<SigninOp>(this, &SigninOp::OnSubDone)));
	}

	void OnSubDone(int32_t result)
	{
		(void)result;
		Complete(-2141908904); /* 0x80551058 */
	}
};

class AcceptEulaOp : public Operation {
public:
	AcceptEulaOp();
	virtual ~AcceptEulaOp() {}
	virtual void Start(Callback *callback)
	{
		Operation::Start(callback);
		if (s_cardState->m_cardType.empty()) {
			Complete(-2136014844); /* 0x80AF0004 */
			return;
		}
		submitTask(new CommerceInitTask(
			new MemberCallback<AcceptEulaOp>(this, &AcceptEulaOp::OnCommerceInit)));
	}

private:
	void OnCommerceInit(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new LoginReqTask(
			new MemberCallback<AcceptEulaOp>(this, &AcceptEulaOp::OnLogin)));
	}

	void OnLogin(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new AgreeEulaReqTask(
			new MemberCallback<AcceptEulaOp>(this, &AcceptEulaOp::OnAgreeEula)));
	}

	void OnAgreeEula(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new SaveNpAccountTask(
			new MemberCallback<AcceptEulaOp>(this, &AcceptEulaOp::OnSavedAccount)));
	}

	void OnSavedAccount(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new LogoutReqTask(
			new MemberCallback<AcceptEulaOp>(this, &AcceptEulaOp::OnLogout)));
	}

	void OnLogout(int32_t result)
	{
		(void)result;
		submitTask(new CommerceTermTask(
			new MemberCallback<AcceptEulaOp>(this, &AcceptEulaOp::OnDone)));
	}

	void OnDone(int32_t result)
	{
		(void)result;
		if (s_cardState != NULL)
			s_cardState->ClearCardType();
		Complete(0);
	}
};

class ResetPasswordOp : public Operation {
public:
	ResetPasswordOp();
	virtual ~ResetPasswordOp() {}
	virtual void Start(Callback *callback)
	{
		Operation::Start(callback);
		if (!s_cardState->m_cardType.empty() || s_accountState->m_langIndex == -1) {
			Complete(-2136014844); /* 0x80AF0004 */
			return;
		}
		submitTask(new LoginForResetReqTask(
			new MemberCallback<ResetPasswordOp>(this, &ResetPasswordOp::OnLogin)));
	}

private:
	void OnLogin(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new ResetPasswordReqTask(
			new MemberCallback<ResetPasswordOp>(this, &ResetPasswordOp::OnReset)));
	}

	void OnReset(int32_t result)
	{
		if (result == -2141908906 || result >= 0) /* 0x80551056 */
			Complete(0);
		else
			Complete(result);
	}
};

class AuthCheckOp : public Operation {
public:
	AuthCheckOp() {}
	virtual ~AuthCheckOp() {}
	virtual void Start(Callback *callback)
	{
		Operation::Start(callback);
		submitAuthTask(new MemberCallback<AuthCheckOp>(this, &AuthCheckOp::OnAuth));
	}

private:
	void OnAuth(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new CheckNpVersionTask(
			new MemberCallback<AuthCheckOp>(this, &AuthCheckOp::OnVersionCheck)));
	}

	void OnVersionCheck(int32_t result)
	{
		Complete((result < 0) ? result : 0);
	}
};

class UpdateCardOp : public Operation {
public:
	explicit UpdateCardOp(const NpAccountCreateParam *param);
	virtual ~UpdateCardOp() {}
	virtual void Start(Callback *callback)
	{
		Operation::Start(callback);
		if (s_cardState->m_cardType.empty()) {
			Complete(-2136014844); /* 0x80AF0004 */
			return;
		}
		submitTask(new CommerceInitTask(
			new MemberCallback<UpdateCardOp>(this, &UpdateCardOp::OnCommerceInit)));
	}

private:
	void OnCommerceInit(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new LoginReqTask(
			new MemberCallback<UpdateCardOp>(this, &UpdateCardOp::OnLogin)));
	}

	void OnLogin(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new UpdateCardReqTask(
			new MemberCallback<UpdateCardOp>(this, &UpdateCardOp::OnUpdateCard)));
	}

	void OnUpdateCard(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new SaveNpAccountTask(
			new MemberCallback<UpdateCardOp>(this, &UpdateCardOp::OnSavedAccount)));
	}

	void OnSavedAccount(int32_t result)
	{
		if (result < 0) {
			Complete(result);
			return;
		}
		submitTask(new LogoutReqTask(
			new MemberCallback<UpdateCardOp>(this, &UpdateCardOp::OnLogout)));
	}

	void OnLogout(int32_t result)
	{
		(void)result;
		submitTask(new CommerceTermTask(
			new MemberCallback<UpdateCardOp>(this, &UpdateCardOp::OnDone)));
	}

	void OnDone(int32_t result)
	{
		(void)result;
		if (s_cardState != NULL)
			s_cardState->ClearCardType();
		Complete(0);
	}
};

class CleanupOp : public Operation {
public:
	CleanupOp() {}
	virtual ~CleanupOp() {}
	virtual void Start(Callback *callback)
	{
		Operation::Start(callback);
		submitTask(new LogoutReqTask(
			new MemberCallback<CleanupOp>(this, &CleanupOp::OnLogout)));
	}
	virtual void Abort() {}

private:
	void OnLogout(int32_t result)
	{
		(void)result;
		Complete(1);
	}
};

/* --- BindLib Context (0x8104995c..0x81049d5a) --- */

class Context {
public:
	explicit Context(const NpAccountInitParam *param)
		: m_ownedQueue(NULL),
		  m_currentOp(NULL),
		  m_currentCallback(NULL),
		  m_lastResult(0)
	{
		paf::job::JobQueue *queue =
			reinterpret_cast<paf::job::JobQueue *>((uintptr_t)param->reserved[0]);
		if (queue == NULL) {
			m_ownedQueue = new paf::job::JobQueue("SceBindLibJobQueue", NULL);
			queue = m_ownedQueue;
		}
		AllocFunc allocFn = reinterpret_cast<AllocFunc>((uintptr_t)param->reserved[1]);
		FreeFunc freeFn = reinterpret_cast<FreeFunc>((uintptr_t)param->reserved[2]);
		if (allocFn == NULL || freeFn == NULL) {
			allocFn = defaultAlloc;
			freeFn = defaultFree;
		}
		envInit(queue, allocFn, freeFn);
		paf::common::MainThreadCallList::Register(OnNpCallbackPoll, NULL);
		AccountState::Create();
		CardState::Create();
	}
	virtual ~Context();

	static int32_t Init(const NpAccountInitParam *param);
	static int32_t Term();
	static int32_t Exec(Operation *op, OpCallback *callback);

private:
	static void OnNpCallbackPoll(void *userdata);
	void OnOpComplete(int32_t result);
	void OnCleanupComplete(int32_t result);

	paf::job::JobQueue *m_ownedQueue;
	Operation *m_currentOp;
	OpCallback *m_currentCallback;
	int32_t m_lastResult;
};

SigninOp::SigninOp(const char *email, const char *password)
{
	if (s_accountState != NULL)
		s_accountState->ResetCredentials(email, password);
}

AcceptEulaOp::AcceptEulaOp()
{
}

ResetPasswordOp::ResetPasswordOp()
{
}

UpdateCardOp::UpdateCardOp(const NpAccountCreateParam *param)
{
	if (s_cardState != NULL)
		s_cardState->SetCardInput(param);
}

Context::~Context()
{
	CardState::Destroy();
	AccountState::Destroy();
	paf::common::MainThreadCallList::Unregister(OnNpCallbackPoll, NULL);
	envTerm();
	if (m_ownedQueue != NULL) {
		if (m_ownedQueue->NumItems() != 0) {
			m_ownedQueue->CancelAllItems();
			m_ownedQueue->WaitEmpty();
		}
		delete m_ownedQueue;
	}
}

int32_t Context::Init(const NpAccountInitParam *param)
{
	if (s_context != NULL)
		return -2136014816; /* 0x80AF0020 */
	s_context = new Context(param);
	return 0;
}

int32_t Context::Term()
{
	if (s_context == NULL)
		return -2136014816; /* 0x80AF0020 */
	if (s_context->m_currentOp != NULL)
		return -2136014815; /* 0x80AF0021 */
	delete s_context;
	s_context = NULL;
	return 0;
}

int32_t Context::Exec(Operation *op, OpCallback *callback)
{
	Context *ctx = s_context;
	int32_t err = 0;
	if (ctx == NULL)
		err = -2136014847; /* 0x80AF0001 */
	else if (op == NULL)
		err = -2136014717; /* 0x80AF0083 */
	else if (ctx->m_currentOp != NULL)
		err = -2136014815; /* 0x80AF0021 */

	if (err != 0) {
		if (op != NULL)
			delete op;
		if (callback != NULL) {
			callback->Invoke(err);
			delete callback;
		}
		return 0;
	}

	ctx->m_currentCallback = callback;
	ctx->m_currentOp = op;
	op->Start(new MemberCallback<Context>(ctx, &Context::OnOpComplete));
	return 0;
}

void Context::OnNpCallbackPoll(void *userdata)
{
	(void)userdata;
	sceNpCheckCallback();
}

void Context::OnOpComplete(int32_t result)
{
	if (m_currentOp != NULL)
		delete m_currentOp;
	m_lastResult = result;
	m_currentOp = new CleanupOp();
	m_currentOp->Start(new MemberCallback<Context>(this, &Context::OnCleanupComplete));
}

void Context::OnCleanupComplete(int32_t result)
{
	(void)result;
	if (m_currentOp != NULL)
		delete m_currentOp;
	m_currentOp = NULL;

	switch (m_lastResult) {
	case -2141908972: m_lastResult = -3; break;  /* 0x80551014 */
	case -2141908965:
	case -2141908964: m_lastResult = -4; break;  /* 0x8055101B..C */
	case -2141908963: m_lastResult = -5; break;  /* 0x8055101D */
	case -2141908953:
	case -2141908947:
	case -2141908906: m_lastResult = -10; break; /* 0x80551027/2D/56 */
	case -2141908950:
	case -2141908949: m_lastResult = -11; break; /* 0x8055102A..B */
	case -2141908948: m_lastResult = -12; break; /* 0x8055102C */
	case -2141908921:
	case -2141908867: m_lastResult = -14; break; /* 0x80551047/7D */
	case -2141908904: m_lastResult = -7; break;  /* 0x80551058 */
	case -2141908902: m_lastResult = -13; break; /* 0x8055105A */
	case -2141908901: m_lastResult = -9; break;  /* 0x8055105B */
	case -2141908898: m_lastResult = -15; break; /* 0x8055105E */
	case -2141908892: m_lastResult = -8; break;  /* 0x80551064 */
	default: break;
	}

	OpCallback *cb = m_currentCallback;
	if (cb != NULL) {
		m_currentCallback = NULL;
		cb->Invoke(m_lastResult);
		delete cb;
	}
}

} /* namespace bindlib */

/* --- Public NP account API (0x81046ce0..0x81046fa8) --- */

void npAccountLogoutParamInit(NpAccountLogoutParam *param, NpAccountCallback cb, void *userdata)
{
	if (param->reserved == 0)
		param->reserved = 0;
	param->reserved = (int32_t)(uintptr_t)new bindlib::FuncCallback(cb, userdata);
}

void npAccountSigninParamInit(NpAccountSigninParam *param, NpAccountCallback cb, void *userdata)
{
	if (param->reserved == 0)
		param->reserved = 0;
	param->reserved = (int32_t)(uintptr_t)new bindlib::FuncCallback(cb, userdata);
}

void npAccountUpdateParamInit(NpAccountLogoutParam *param, NpAccountCallback cb, void *userdata)
{
	if (param->reserved == 0)
		param->reserved = 0;
	param->reserved = (int32_t)(uintptr_t)new bindlib::FuncCallback(cb, userdata);
}

void npAccountSubAccountParamInit(NpAccountLogoutParam *param, NpAccountCallback cb,
				  void *userdata)
{
	if (param->reserved == 0)
		param->reserved = 0;
	param->reserved = (int32_t)(uintptr_t)new bindlib::FuncCallback(cb, userdata);
}

void npAccountCreateParamInit(NpAccountCreateParam *param, NpAccountCallback cb, void *userdata)
{
	if (param->flags == 0)
		param->flags = 0;
	param->flags = (int32_t)(uintptr_t)new bindlib::FuncCallback(cb, userdata);
}

int32_t npAccountInit(const NpAccountInitParam *param)
{
	return bindlib::Context::Init(param);
}

int32_t npAccountTerm()
{
	return bindlib::Context::Term();
}

int32_t npAccountLogout(const NpAccountLogoutParam *param)
{
	return bindlib::Context::Exec(
		new bindlib::AuthCheckOp(),
		reinterpret_cast<bindlib::OpCallback *>((uintptr_t)param->reserved));
}

int32_t npAccountSignin(const NpAccountSigninParam *param)
{
	return bindlib::Context::Exec(
		new bindlib::SigninOp(param->email.c_str(), param->password.c_str()),
		reinterpret_cast<bindlib::OpCallback *>((uintptr_t)param->reserved));
}

int32_t npAccountGetErrorInfo(NpAccountErrorInfo *info)
{
	bindlib::AccountState *acct = bindlib::s_accountState;
	if (acct == NULL || bindlib::s_cardState == NULL)
		return -2136014847; /* 0x80AF0001 */
	if (!bindlib::s_cardState->m_cardType.empty())
		return -2136014844; /* 0x80AF0004 */

	paf::string country;
	country.assign(acct->m_country.c_str(),
		       (acct->m_country.c_str() != NULL) ? sce_paf_strlen(acct->m_country.c_str())
							 : 0);
	int32_t langIdx = acct->m_langIndex;
	if (country.empty() || langIdx == -1)
		return -2136014844; /* 0x80AF0004 */

	info->message = country;
	info->code = langIdx;
	return 0;
}

int32_t npAccountUpdate(const NpAccountLogoutParam *param)
{
	return bindlib::Context::Exec(
		new bindlib::ResetPasswordOp(),
		reinterpret_cast<bindlib::OpCallback *>((uintptr_t)param->reserved));
}

int32_t npAccountSubAccount(const NpAccountLogoutParam *param)
{
	return bindlib::Context::Exec(
		new bindlib::AcceptEulaOp(),
		reinterpret_cast<bindlib::OpCallback *>((uintptr_t)param->reserved));
}

int32_t npAccountCreate(const NpAccountCreateParam *param)
{
	return bindlib::Context::Exec(
		new bindlib::UpdateCardOp(param),
		reinterpret_cast<bindlib::OpCallback *>((uintptr_t)param->flags));
}

int32_t getLegalNoticeUrl(int32_t docType, paf::string *outUrl)
{
	if (bindlib::s_accountState == NULL || bindlib::s_cardState == NULL)
		return -2136014847; /* 0x80AF0001 */
	if (bindlib::s_cardState->m_cardType.empty())
		return -2136014844; /* 0x80AF0004 */
	return bindlib::s_accountState->BuildLegalUrl((uint32_t)docType, outUrl);
}
