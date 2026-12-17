/*
 * SceEmailBg (vs0:app/NPXS10073/eboot.bin):
 * Background mail sync/send/clean daemon for the Vita Email application
 * (NPXS10072). Sends pending mail, fetches new mail per account, posts
 * LiveSpace notifications, updates LiveArea frame3 unread count, and runs
 * database cleanup when needed.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <appmgr.h>
#include <kernel/threadmgr.h>
#include <kernel/modulemgr.h>
#include <kernel/processmgr.h>
#include <kernel/sysmodule.h>
#include <net.h>
#include <libnetctl.h>
#include <libssl.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <common/string_util.h>
#include <allocator/heap_allocator.h>
#include <resource/resource/resource_obj.h>

#include "../common/email_engine_client.h"
#include "../common/email_livearea.h"
#include "../common/email_id_util.h"
#include "../../common/src/lsdb_new_event/lsdb_new_event.h"
#include "../../common/src/locale_format/locale_format.h"

extern "C" {
extern const char sceUserMainThreadName[] = "SceEmailBgMain";
extern const int sceUserMainThreadPriority = 0x10000114;
extern const unsigned int sceUserMainThreadStackSize = 0x4000;
extern const char sceProcessName[] = "SceEmailBg";
extern const unsigned int sceKernelPreloadModuleInhibit = 0x01f10000;
extern const unsigned int sceLibcHeapSize = 0x40000;

int sceAppMgrGetAppParam(char *param);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *value);
paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);

struct SqliteMemMethods {
	void *(*xMalloc)(int);
	void (*xFree)(void *);
	void *(*xRealloc)(void *, int);
	int (*xSize)(void *);
	int (*xRoundup)(int);
	int (*xInit)(void *);
	void (*xShutdown)(void *);
	void *pAppData;
};

int sqlite3_config(int op, const SqliteMemMethods *methods);
}

#define SQLITE_CONFIG_MALLOC		4
#define EMAIL_BG_EVENT_SEND		0x0002u
#define EMAIL_BG_EVENT_FETCH		0x0004u
#define EMAIL_BG_EVENT_NOTIFY		0x0008u
#define EMAIL_BG_EVENT_COUNT		0x0010u
#define EMAIL_BG_EVENT_LIVEAREA		0x0020u
#define EMAIL_BG_EVENT_CLEAN		0x0040u
#define EMAIL_BG_EVENT_DONE		0x0100u
#define EMAIL_BG_EVENT_ALL		0x01FEu

#define EMAIL_RCO_ID_NEW_MAIL_NOTIFY	0x383C9B4Du	/* 943496013 */
#define EMAIL_RCO_ID_UNREAD_SINGLE	0x13E4AE66u	/* 333753958 */
#define EMAIL_RCO_ID_UNREAD_PLURAL	0x0A2ACC48u	/* 170576968 */

/* Account tracking entry during background sync (28 bytes) */
struct EmailBgAccountEntry {
	SceInt32 accountId;
	SceInt32 accountType;
	paf::string accountName;
	SceInt32 unreadCount;
	bool sendDone;
	bool fetchDone;
	SceUInt8 pad[2];

	EmailBgAccountEntry()
		: accountId(0)
		, accountType(0)
		, accountName()
		, unreadCount(0)
		, sendDone(false)
		, fetchDone(false)
	{
		pad[0] = 0;
		pad[1] = 0;
	}
};

/* Sony keeps the account list's push_back out of line */
PAF_VECTOR_NOINLINE_PUSH_BACK(EmailBgAccountEntry, paf::allocator<EmailBgAccountEntry>)

/* Background worker state (40 bytes) */
struct EmailBgContext {
	paf::vector<EmailBgAccountEntry> accounts;
	SceInt32 currentAccountId;
	SceInt32 currentFolderId;
	SceInt32 currentAccountIndex;
	bool hasNewMail;
	bool fetchHadError;
	SceInt32 totalUnread;
	bool cleanDone;

	__attribute__((noinline))
	EmailBgContext()
		: accounts()
		, currentAccountId(0)
		, currentFolderId(0)
		, currentAccountIndex(-1)
		, hasNewMail(false)
		, fetchHadError(false)
		, totalUnread(0)
		, cleanDone(false)
	{
	}
};

static paf::memory::HeapAllocator *s_engineHeap = NULL;
static paf::memory::HeapAllocator *s_sqliteHeap = NULL;
static SceUID s_eventFlagId = 0;
static paf::memory::HeapAllocator *s_engineHeapRef = NULL;
static SceInt32 s_workFinished = 0;
static SceUID s_engineModId = 0;
static SceUInt32 s_currentEventBits = 0;
static SceUID s_workThreadId = 0;
static SceUInt8 s_netMemory[0x8000];

/* SQLite allocator callbacks backed by a 256 KiB PAF HeapAllocator */
static void *emailSqliteMalloc(int size)
{
	return s_sqliteHeap->sce_paf_malloc((size_t)((size + 7) & ~7));
}

static void emailSqliteFree(void *ptr)
{
	s_sqliteHeap->sce_paf_free(ptr);
}

static void *emailSqliteRealloc(void *ptr, int size)
{
	return s_sqliteHeap->sce_paf_realloc(ptr, (size_t)((size + 7) & ~7));
}

static int emailSqliteSize(void *ptr)
{
	return (int)s_sqliteHeap->sce_paf_musable_size(ptr);
}

static int emailSqliteRoundup(int size)
{
	return (size + 7) & ~7;
}

static int emailSqliteInit(void *appData)
{
	(void)appData;
	paf::memory::HeapAllocator::Option opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.disable_assert_on_alloc_failure = true;
	opt.memblk_type = paf::memory::AllocationBlockType_User;
	opt.alignment = 0;

	s_sqliteHeap = new paf::memory::HeapAllocator(NULL, 0x40000, "SceEmailSqlite", &opt);
	void *base = NULL;
	size_t size = 0;
	s_sqliteHeap->GetRange(&base, &size);
	return (base != NULL) ? 0 : -1;
}

static void emailSqliteShutdown(void *appData)
{
	(void)appData;
	if (s_sqliteHeap != NULL)
		delete s_sqliteHeap;
	s_sqliteHeap = NULL;
}

static const SqliteMemMethods s_sqliteMemMethods = {
	emailSqliteMalloc,
	emailSqliteFree,
	emailSqliteRealloc,
	emailSqliteSize,
	emailSqliteRoundup,
	emailSqliteInit,
	emailSqliteShutdown,
	NULL,
};

static __attribute__((noinline)) int emailBgInitEngineAndNet()
{
	SceNetInitParam netParam;
	netParam.memory = s_netMemory;
	netParam.size = sizeof(s_netMemory);
	netParam.flags = 0;

	int ret = sceNetInit(&netParam);
	if (ret < 0)
		return ret;
	ret = sceNetCtlInit();
	if (ret < 0)
		return ret;
	ret = sceSslInit(0x4B000);
	if (ret < 0)
		return ret;

	sqlite3_config(SQLITE_CONFIG_MALLOC, &s_sqliteMemMethods);

	paf::memory::HeapAllocator::Option opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.disable_assert_on_alloc_failure = true;
	opt.memblk_type = paf::memory::AllocationBlockType_User;
	opt.alignment = 0;

	s_engineHeap = new paf::memory::HeapAllocator(NULL, 0x80000, "SceEmailEngine", &opt);
	void *base = NULL;
	size_t size = 0;
	s_engineHeap->GetRange(&base, &size);
	s_engineHeapRef = s_engineHeap;

	return EmailEngineClient::Initialize(s_engineHeap, "ux0:email", 0x77, 0, true);
}

static int emailBgStartup(EmailBgContext *ctx)
{
	ctx->cleanDone = false;
	ctx->fetchHadError = false;
	ctx->hasNewMail = false;
	ctx->currentAccountId = 0;
	ctx->currentFolderId = 0;
	ctx->currentAccountIndex = -1;
	ctx->totalUnread = 0;
	ctx->accounts.clear();

	sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
	sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
	sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
	int ret = sceSysmoduleLoadModule(SCE_SYSMODULE_LIVEAREA);
	s_engineModId = sceKernelLoadStartModule("vs0:app/NPXS10072/email_engine.suprx",
						 0, NULL, 0, NULL, NULL);
	if (s_engineModId < 0)
		ret = s_engineModId;
	if (ret == 0)
		return emailBgInitEngineAndNet();
	return ret;
}

static __attribute__((noinline)) int emailBgShutdown()
{
	EmailEngineClient *client = EmailEngineClient::GetInstance();
	if (client != NULL)
		client->CancelAll();
	EmailEngineClient::Finalize();

	if (s_engineHeap != NULL)
		delete s_engineHeap;
	s_engineHeap = NULL;

	sceSysmoduleUnloadModule(SCE_SYSMODULE_LIVEAREA);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
	sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTPS);
	sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
	sceKernelStopUnloadModule(s_engineModId, 0, NULL, 0, NULL, NULL);
	return 0;
}

static __attribute__((noinline)) int emailBgLoadAccounts(EmailBgContext *ctx)
{
	EmailEngineClient *client = EmailEngineClient::GetInstance();
	if (client == NULL)
		return -1;

	ctx->totalUnread = 0;
	paf::vector<EmailAccountInfo> accountList;
	SceUInt32 reqId = 0;
	int ret = client->GetAccountList(&accountList, &reqId, true);
	if (ret == 0) {
		for (paf::vector<EmailAccountInfo>::iterator it = accountList.begin();
		     it != accountList.end(); ++it) {
			EmailAccountInfo info(*it);
			EmailBgAccountEntry entry;
			entry.accountId = info.accountId;
			entry.accountType = info.accountType;
			entry.accountName = info.accountName;
			entry.unreadCount = info.unreadCount;
			entry.sendDone = false;
			entry.fetchDone = false;
			ctx->accounts.push_back(entry);
			ctx->totalUnread += info.unreadCount;
		}
	}
	return ret;
}

static void onSendMessageEvent(void *userArg, SceUInt32 requestId,
			       SceEmailEngineEvent *event)
{
	(void)requestId;
	EmailBgContext *ctx = static_cast<EmailBgContext *>(userArg);
	if (ctx == NULL)
		return;
	if (SceEmailEngine_FA5D426F(event) == EMAIL_EV_MESSAGE_SEND_END) {
		ctx->accounts[ctx->currentAccountIndex].sendDone = true;
		sceKernelSetEventFlag(s_eventFlagId, s_currentEventBits);
	}
}

static void onFetchNewMessagesEvent(void *userArg, SceUInt32 requestId,
				    SceEmailEngineEvent *event)
{
	(void)requestId;
	EmailBgContext *ctx = static_cast<EmailBgContext *>(userArg);
	if (ctx == NULL)
		return;
	if (SceEmailEngine_FA5D426F(event) == EMAIL_EV_NEW_MESSAGE_LIST_RECEIVE &&
	    !ctx->hasNewMail) {
		ctx->hasNewMail = true;
	}
	if (SceEmailEngine_FA5D426F(event) == EMAIL_EV_NEW_MESSAGE_LIST_UNSEEN) {
		void *payload = SceEmailEngine_D4411D62(event);
		ctx->accounts[ctx->currentAccountIndex].unreadCount =
			SceEmailEngine_17D538BC(payload);
	}
	if (SceEmailEngine_FA5D426F(event) == EMAIL_EV_NEW_MESSAGE_LIST_END) {
		ctx->accounts[ctx->currentAccountIndex].fetchDone = true;
		if (SceEmailEngine_56D2822B(event) != 0)
			ctx->fetchHadError = true;
		sceKernelSetEventFlag(s_eventFlagId, s_currentEventBits);
	}
}

static void onCleanMessagesEvent(void *userArg, SceUInt32 requestId,
				 SceEmailEngineEvent *event)
{
	(void)requestId;
	EmailBgContext *ctx = static_cast<EmailBgContext *>(userArg);
	if (ctx == NULL)
		return;
	if (SceEmailEngine_FA5D426F(event) == EMAIL_EV_CLEAN_END) {
		ctx->cleanDone = true;
		sceKernelSetEventFlag(s_eventFlagId, s_currentEventBits);
	}
}

static __attribute__((noinline)) int emailBgProcessSendStep(EmailBgContext *ctx)
{
	int count = (int)ctx->accounts.size();
	int idx = 0;
	for (; idx < count; ++idx) {
		if (!ctx->accounts[idx].sendDone)
			break;
	}

	EmailEngineClient *client = EmailEngineClient::GetInstance();
	if (idx == count) {
		if (client != NULL) {
			client->UnregisterEventCallback(EMAIL_EV_MESSAGE_SEND_START,
							onSendMessageEvent);
			client->UnregisterEventCallback(EMAIL_EV_MESSAGE_SEND_CONNECT,
							onSendMessageEvent);
			client->UnregisterEventCallback(EMAIL_EV_MESSAGE_SEND_GET_HOST_BY_NAME,
							onSendMessageEvent);
			client->UnregisterEventCallback(EMAIL_EV_MESSAGE_SEND_GREETING,
							onSendMessageEvent);
			client->UnregisterEventCallback(EMAIL_EV_MESSAGE_SEND_AUTHENTICATION,
							onSendMessageEvent);
			client->UnregisterEventCallback(EMAIL_EV_MESSAGE_SEND_PROGRESS,
							onSendMessageEvent);
			client->UnregisterEventCallback(EMAIL_EV_MESSAGE_SEND_END,
							onSendMessageEvent);
		}
		return 1;
	}

	ctx->currentFolderId = -1;
	ctx->currentAccountIndex = idx;
	ctx->currentAccountId = ctx->accounts[idx].accountId;
	if (client == NULL)
		return -1;

	client->RegisterEventCallback(EMAIL_EV_MESSAGE_SEND_START, onSendMessageEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_MESSAGE_SEND_CONNECT, onSendMessageEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_MESSAGE_SEND_GET_HOST_BY_NAME,
				      onSendMessageEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_MESSAGE_SEND_GREETING, onSendMessageEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_MESSAGE_SEND_AUTHENTICATION,
				      onSendMessageEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_MESSAGE_SEND_PROGRESS, onSendMessageEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_MESSAGE_SEND_END, onSendMessageEvent, ctx);

	SceUInt32 reqId = 0;
	return client->SendPendingMessages(&reqId, ctx->currentAccountId);
}

static __attribute__((noinline)) int emailBgProcessFetchStep(EmailBgContext *ctx)
{
	int count = (int)ctx->accounts.size();
	int idx = 0;
	for (; idx < count; ++idx) {
		if (!ctx->accounts[idx].fetchDone)
			break;
	}

	EmailEngineClient *client = EmailEngineClient::GetInstance();
	if (idx == count) {
		if (client != NULL) {
			client->UnregisterEventCallback(EMAIL_EV_NEW_MESSAGE_LIST_START,
							onFetchNewMessagesEvent);
			client->UnregisterEventCallback(EMAIL_EV_NEW_MESSAGE_LIST_RECEIVE,
							onFetchNewMessagesEvent);
			client->UnregisterEventCallback(EMAIL_EV_NEW_MESSAGE_LIST_UNSEEN,
							onFetchNewMessagesEvent);
			client->UnregisterEventCallback(EMAIL_EV_NEW_MESSAGE_LIST_END,
							onFetchNewMessagesEvent);
		}
		return 1;
	}

	ctx->currentFolderId = -1;
	ctx->currentAccountIndex = idx;
	ctx->currentAccountId = ctx->accounts[idx].accountId;
	if (client == NULL)
		return -1;

	client->RegisterEventCallback(EMAIL_EV_NEW_MESSAGE_LIST_START,
				      onFetchNewMessagesEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_NEW_MESSAGE_LIST_RECEIVE,
				      onFetchNewMessagesEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_NEW_MESSAGE_LIST_UNSEEN,
				      onFetchNewMessagesEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_NEW_MESSAGE_LIST_END,
				      onFetchNewMessagesEvent, ctx);

	SceUInt32 reqId = 0;
	return client->FetchNewMessages(&reqId, ctx->currentAccountId,
					ctx->currentFolderId, false);
}

static __attribute__((noinline)) int emailBgProcessCleanStep(EmailBgContext *ctx)
{
	EmailEngineClient *client = EmailEngineClient::GetInstance();
	if (ctx->cleanDone) {
		if (client != NULL) {
			client->UnregisterEventCallback(EMAIL_EV_CLEAN_START,
							onCleanMessagesEvent);
			client->UnregisterEventCallback(EMAIL_EV_CLEAN_DB_PRE_PROCESS_FINISHED,
							onCleanMessagesEvent);
			client->UnregisterEventCallback(EMAIL_EV_CLEAN_MESSAGE_DELETED,
							onCleanMessagesEvent);
			client->UnregisterEventCallback(EMAIL_EV_CLEAN_END,
							onCleanMessagesEvent);
		}
		ctx->cleanDone = false;
		return 1;
	}

	if (client == NULL)
		return -1;

	SceUInt32 reqId = 0;
	SceInt32 needClean = 0;
	int ret = client->CheckCleanNeeded(&reqId, &needClean);
	if (ret != 0)
		return ret;
	if (needClean == 0)
		return 1;

	client->RegisterEventCallback(EMAIL_EV_CLEAN_START, onCleanMessagesEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_CLEAN_DB_PRE_PROCESS_FINISHED,
				      onCleanMessagesEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_CLEAN_MESSAGE_DELETED,
				      onCleanMessagesEvent, ctx);
	client->RegisterEventCallback(EMAIL_EV_CLEAN_END, onCleanMessagesEvent, ctx);
	return client->CleanMessages(&reqId);
}

static int emailBgLoadRcoString(SceUInt32 stringId, paf::string *outUtf8, int countArg)
{
	paf::resource::ResourceObj::Option opt;

	paf::resource::ResourceObj rco("vs0:app/NPXS10073/email_bg_plugin.rco", &opt);
	int lang = 0;
	const wchar_t *wstr = NULL;
	uint32_t wlen = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang) != 0 ||
	    ScePafResource_42E4E566(&rco, lang, NULL) != 0 ||
	    rco.GetString(stringId, &wstr, &wlen) != 0) {
		return -1;
	}

	if (countArg != 0) {
		wchar_t numBuf[32];
		sce_paf_swprintf(numBuf, 32, L"%d", countArg);
		paf::wstring formatted = vshFormatMessage(wstr, numBuf);
		paf::common::Utf16ToUtf8(formatted, outUtf8);
	} else {
		paf::wstring wtext(wstr);
		paf::common::Utf16ToUtf8(wtext, outUtf8);
	}
	return 0;
}

static int emailBgSendNewMailNotification()
{
	paf::string msg;
	emailBgLoadRcoString(EMAIL_RCO_ID_NEW_MAIL_NOTIFY, &msg, 0);

	LsdbNewEventData ev;
	ev.appId = "NPXS10072";
	ev.eventKey = "EmailNewEvent";
	ev.eventType = 256;
	ev.subType = 0;
	ev.priority = 2;
	ev.flagA = true;
	ev.iconPath = "vs0:app/NPXS10072/sce_sys/icon0.png";
	ev.title = msg;
	ev.summary = msg;
	ev.launchFlags = 0x20000;
	ev.launchAppId = "NPXS10072";
	ev.launchParam = "EmailAppLaunchFromNotificationIndicator";

	return lsdbSendNewEvent(&ev, true);
}

static __attribute__((noinline)) int emailBgRunStateMachine(paf::common::SharedPtr<EmailBgContext> ctx)
{
	int stepRet = 0;
	int running = 1;

	do {
		SceUInt32 outBits = 0;
		SceUInt timeout = 60000000;
		int waitRet = sceKernelWaitEventFlag(s_eventFlagId, EMAIL_BG_EVENT_ALL,
						     SCE_KERNEL_EVF_WAITMODE_OR |
						     SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
						     &outBits, &timeout);
		if (waitRet == (int)0x80028005)
			continue;

		s_currentEventBits = outBits;
		if ((outBits & EMAIL_BG_EVENT_SEND) != 0) {
			stepRet = emailBgProcessSendStep(ctx.get());
			if (stepRet == 1)
				sceKernelSetEventFlag(s_eventFlagId, EMAIL_BG_EVENT_FETCH);
		}
		if ((s_currentEventBits & EMAIL_BG_EVENT_FETCH) != 0) {
			stepRet = emailBgProcessFetchStep(ctx.get());
			if (stepRet == 1) {
				ctx->totalUnread = 0;
				sceKernelSetEventFlag(s_eventFlagId, EMAIL_BG_EVENT_NOTIFY);
			}
		}
		if ((s_currentEventBits & EMAIL_BG_EVENT_NOTIFY) != 0) {
			if (ctx->hasNewMail)
				emailBgSendNewMailNotification();
			sceKernelSetEventFlag(s_eventFlagId, EMAIL_BG_EVENT_COUNT);
		}
		if ((s_currentEventBits & EMAIL_BG_EVENT_COUNT) != 0) {
			if (ctx->fetchHadError) {
				stepRet = 2;
			} else {
				ctx->totalUnread = 0;
				int n = (int)ctx->accounts.size();
				for (int i = 0; i < n; ++i)
					ctx->totalUnread += ctx->accounts[i].unreadCount;
				stepRet = 1;
			}
			if (stepRet == 1)
				sceKernelSetEventFlag(s_eventFlagId, EMAIL_BG_EVENT_LIVEAREA);
			else if (stepRet == 2)
				sceKernelSetEventFlag(s_eventFlagId, EMAIL_BG_EVENT_CLEAN);
		}
		if ((s_currentEventBits & EMAIL_BG_EVENT_LIVEAREA) != 0) {
			paf::string label;
			int unread = ctx->totalUnread;
			if (unread <= 0) {
				emailUpdateLiveAreaFrame3(false, label);
			} else {
				int rcoRet;
				if (unread == 1)
					rcoRet = emailBgLoadRcoString(EMAIL_RCO_ID_UNREAD_SINGLE,
								      &label, 1);
				else
					rcoRet = emailBgLoadRcoString(EMAIL_RCO_ID_UNREAD_PLURAL,
								      &label, unread);
				if (rcoRet == 0)
					emailUpdateLiveAreaFrame3(true, label);
			}
			sceKernelSetEventFlag(s_eventFlagId, EMAIL_BG_EVENT_CLEAN);
		}
		if ((s_currentEventBits & EMAIL_BG_EVENT_CLEAN) != 0) {
			stepRet = emailBgProcessCleanStep(ctx.get());
			if (stepRet == 1)
				sceKernelSetEventFlag(s_eventFlagId, EMAIL_BG_EVENT_DONE);
		}
		if ((s_currentEventBits & EMAIL_BG_EVENT_DONE) != 0 || stepRet < 0)
			running = 0;
	} while (running == 1);

	return 0;
}

static int emailBgWorkThreadEntry(SceSize args, void *argp)
{
	(void)args;
	(void)argp;

	paf::common::SharedPtr<EmailBgContext> ctx(new EmailBgContext());
	if (ctx.get() == NULL) {
		s_workFinished = 1;
		return -1;
	}

	int ret = emailBgStartup(ctx.get());
	if (ret != 0) {
		s_workFinished = 1;
		return ret;
	}

	ret = emailBgLoadAccounts(ctx.get());
	if (ret != 0) {
		s_workFinished = 1;
		return ret;
	}

	sceKernelSetEventFlag(s_eventFlagId, EMAIL_BG_EVENT_SEND);
	emailBgRunStateMachine(ctx);
	ctx->accounts.clear();
	emailBgShutdown();
	s_workFinished = 1;
	return 0;
}

static __attribute__((noinline)) int emailBgPollWorker()
{
	if (s_workFinished == 1)
		return 1;
	EmailEngineClient *client = EmailEngineClient::GetInstance();
	if (client != NULL)
		client->PollEvents();
	return 0;
}

static __attribute__((noinline)) int emailBgStartWorker()
{
	s_workFinished = 0;
	s_eventFlagId = 0;
	s_eventFlagId = sceKernelCreateEventFlag("SceEmailBgEventFlag",
						 0x1080,
						 0, NULL);
	s_workThreadId = sceKernelCreateThread("SceEmailBgWorkThread",
					       emailBgWorkThreadEntry,
					       0x10000114, 0x4000, 0, 0, NULL);
	int ret = sceKernelStartThread(s_workThreadId, 0, NULL);
	return (ret == 0) ? 0 : ret;
}

static void emailBgNoop(void)
{
}

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;
	(void)emailBgNoop;

	GetGlobalHeapAllocator();

	int launchAction = 0;
	int eventNum = 0;
	sceAppMgrReceiveEventNum(&eventNum);
	for (int i = 0; i < eventNum; ++i) {
		SceAppMgrAppEvent ev;
		sceAppMgrReceiveEvent(&ev);
		switch (ev.eventId) {
		case 0x20000001u:
			launchAction = 1;
			break;
		case 0x10000003u:
			launchAction = 2;
			break;
		case 0x20000004u: {
			char param[1025];
			sce_paf_memset(param, 0, sizeof(param));
			sceAppMgrGetAppParam(param);
			if (sce_paf_strncmp(param, "email_bg:send", 1024) == 0)
				launchAction = 3;
			break;
		}
		default:
			break;
		}
	}

	if (launchAction != 3) {
		SceUInt8 status[128];
		sce_paf_memset(status, 0, sizeof(status));
		if (sceAppMgrGetStatusByName("NPXS10072", status) == 0) {
			SceUID evf = sceKernelOpenEventFlag("SceEmailBgToEmailApp");
			if (evf >= 0)
				sceKernelSetEventFlag(evf, 1u);
			return 0;
		}
	}

	if (!emailIsMemoryCardMounted() ||
	    !emailExistsFile("ux0:email/app/email_id.dat")) {
		return 0;
	}

	int psnStatus = 0;
	if (emailCheckPsnAccountId(&psnStatus) != 0)
		return 0;
	if (psnStatus != 0) {
		int psidStatus = 0;
		if (psnStatus != 2 || emailCheckPsId(&psidStatus) != 0 || psidStatus != 0)
			return 0;
	}

	if (emailBgStartWorker() != 0)
		return 0;

	int running = 1;
	int elapsedUs = 0;
	do {
		sceKernelDelayThread(16666);
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
		elapsedUs += 16666;
		if (elapsedUs > 300000000)
			break;

		int action = 0;
		int num = 0;
		sceAppMgrReceiveEventNum(&num);
		for (int i = 0; i < num; ++i) {
			SceAppMgrAppEvent ev;
			sceAppMgrReceiveEvent(&ev);
			switch (ev.eventId) {
			case 0x20000001u:
				action = 1;
				break;
			case 0x10000003u:
				action = 2;
				break;
			case 0x20000004u: {
				char param[1025];
				sce_paf_memset(param, 0, sizeof(param));
				sceAppMgrGetAppParam(param);
				if (sce_paf_strncmp(param, "email_bg:send", 1024) == 0)
					action = 3;
				break;
			}
			default:
				break;
			}
		}
		if (action == 1 || action == 2)
			running = 0;
	} while (running != 0 && emailBgPollWorker() != 1);

	sceKernelExitProcess(0);
	return 0;
}
