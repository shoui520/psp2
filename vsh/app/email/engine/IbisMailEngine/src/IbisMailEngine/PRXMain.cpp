#include "PRXMain.h"
#include "PRXObjects.h"
#include "EventQueueAdapter.h"
#include "EventResultBase.h"
#include "EventResult.h"
#include "EventRequest.h"
#include "RequestAccountDelete.h"
#include "RequestAccountInfo.h"
#include "RequestAccountList.h"
#include "RequestAccountRegist.h"
#include "RequestAccountUpdate.h"
#include "RequestAttachmentAdd.h"
#include "RequestAttachmentDelete.h"
#include "RequestCheckClean.h"
#include "RequestClean.h"
#include "RequestCleanRecycleBin.h"
#include "RequestCreateMhtmlFile.h"
#include "RequestAutoFetchUpdate.h"
#include "RequestBaseSetting.h"
#include "RequestBccMeUpdate.h"
#include "RequestCheckIncomingServer.h"
#include "RequestCheckOutgoingServer.h"
#include "RequestDefaultAccountUpdate.h"
#include "RequestFindIncomingServer.h"
#include "RequestFindOutgoingServer.h"
#include "RequestFolderInit.h"
#include "RequestFolderListUpdate.h"
#include "RequestGetUpdateDate.h"
#include "RequestLeaveMessageFlagUpdate.h"
#include "RequestLocalFolderList.h"
#include "RequestMessageBodyDivide.h"
#include "RequestMessageBodyLine.h"
#include "RequestMessageBufferIDList.h"
#include "RequestMessageDraft.h"
#include "RequestMessageEdit.h"
#include "RequestMessageEditCancel.h"
#include "RequestMessageList.h"
#include "RequestMessageListInit.h"
#include "RequestMessageListReset.h"
#include "RequestMessageListSearch2.h"
#include "RequestMoreMessageListSearch2.h"
#include "RequestMessageMove.h"
#include "RequestMessageMoveTrash.h"
#include "RequestMessagePartFileDownloadImap.h"
#include "RequestMessageRetry.h"
#include "RequestMessageSave.h"
#include "RequestMessageSend.h"
#include "RequestMoreMessageList.h"
#include "RequestNewMessageEdit.h"
#include "RequestNewMessageList.h"
#include "RequestMessagePartList.h"
#include "RequestRecordUpdateDate.h"
#include "RequestReplyMessageEdit.h"
#include "RequestSettingInit.h"
#include "RequestSignature.h"
#include "RequestSignatureUpdate.h"
#include "RequestSmtpInfo.h"
#include "RequestSmtpRegist.h"
#include "RequestSmtpUpdate.h"
#include "RequestSpecialFolderChange.h"
#include "RequestSwitchSeen.h"
#include "WorkerThread.h"
#include "../Data/Account.h"
#include "../Data/Attachment.h"
#include "../Data/BaseSetting.h"
#include "../Data/Connection.h"
#include "../Data/DraftMessage.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessageBody.h"
#include "../Data/MessagePart.h"
#include "../Data/MessagePartInfo.h"
#include "../Data/MessageStatus.h"
#include "../Data/ServerCheckResult.h"
#include "../Data/SmtpInfo.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/Object.h"
#include "../Utility/ResponseBufferStream.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteCrypto.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqliteStatement.h"
#include "../Protocol/MailReceiveManager.h"
#include "../../../../common/email_engine_init.h"
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <kernel/sysmodule.h>
#include <allocator/heap_allocator.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <scetypes.h>
#include <stdint.h>

extern "C" {
#include "../../../../../../paf/src/std/stdc++/atexit.h"

void *__dso_handle;
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

__attribute__((noinline)) void emailModuleInit(void)
{
	__dso_handle = &__dso_handle;
	for (void (**init)() = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init)
			(*init)();
	}
	for (void (**init)() = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init)
			(*init)();
	}
}

__attribute__((noinline)) void emailModuleTerm(void)
{
	__cxa_finalize(&__dso_handle);
}

int module_start(SceSize, const void *)
{
	emailModuleInit();
	return 0;
}

int module_stop(SceSize, const void *)
{
	emailModuleTerm();
	return 0;
}

int module_exit(SceSize arglen, const void *)
{
	return arglen;
}
}

static paf::memory::HeapAllocator *s_allocator;

void emailSetAllocator(paf::memory::HeapAllocator *allocator)
{
	s_allocator = allocator;
}

__attribute__((noinline)) void emailFree(void *ptr)
{
	s_allocator->sce_paf_free(ptr);
}

__attribute__((noinline)) void *emailMalloc(size_t size)
{
	return s_allocator->sce_paf_malloc(size);
}

void *emailRealloc(void *ptr, size_t size)
{
	return s_allocator->sce_paf_realloc(ptr, size);
}

void *emailMemalign(size_t alignment, size_t size)
{
	return s_allocator->sce_paf_memalign(alignment, size);
}

void *operator new(size_t size)
{
	return emailMalloc(size);
}

void *operator new[](size_t size)
{
	return emailMalloc(size);
}

void operator delete(void *ptr)
{
	emailFree(ptr);
}

void operator delete[](void *ptr)
{
	emailFree(ptr);
}

int email_atoi(const char *text)
{
	return sce_paf_atoi(text);
}

__attribute__((noinline)) void *email_memcpy(void *dst, const void *src, size_t size)
{
	return sce_paf_memcpy(dst, src, size);
}

int email_memcmp(const void *left, const void *right, size_t size)
{
	return sce_paf_memcmp(left, right, size);
}

void *email_memmove(void *dst, const void *src, size_t size)
{
	return sce_paf_memmove(dst, src, size);
}

void *email_memset(void *dst, int value, size_t size)
{
	return sce_paf_memset(dst, value, size);
}

int email_strcmp(const char *left, const char *right)
{
	return sce_paf_strcmp(left, right);
}

int email_strncmp(const char *left, const char *right, size_t size)
{
	return sce_paf_strncmp(left, right, size);
}

int email_strcasecmp(const char *left, const char *right)
{
	return sce_paf_strcasecmp(left, right);
}

int email_strncasecmp(const char *left, const char *right, size_t size)
{
	return sce_paf_strncasecmp(left, right, size);
}

__attribute__((noinline)) char *email_strncpy(char *dst, const char *src, size_t size)
{
	return sce_paf_strncpy(dst, src, size);
}

size_t email_strlen(const char *text)
{
	return sce_paf_strlen(text);
}

char *email_strtok_r(char *text, const char *delimiters, char **save)
{
	return sce_paf_strtok_r(text, delimiters, save);
}

__attribute__((noinline)) int emailToLower(int ch)
{
	return sceClibTolower(ch);
}

__attribute__((noinline)) int emailToUpper(int ch)
{
	return sceClibToupper(ch);
}

extern "C" void SceEmailEngine_621D8498(IbisObject *object)
{
	delete object;
}

extern "C" void SceEmailEngine_66805192(IbisObject *object)
{
	delete object;
}

extern "C" void SceEmailEngine_5306EEA4(IbisObject *object)
{
	delete object;
}

extern "C" void SceEmailEngine_86D2F016(IbisObject *object)
{
	delete object;
}

extern "C" void SceEmailEngine_1655DFDE(IbisObject *object)
{
	delete object;
}

extern "C" void SceEmailEngine_CDAFC449(IbisObject *object)
{
	delete object;
}

extern "C" int SceEmailEngine_B5D1D32D(const SceEmailEngineInitParam *param)
{
	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NET) != 0)
		return static_cast<int>(0x80106A80u);
	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_HTTPS) != 0)
		return static_cast<int>(0x80106A80u);
	if (sceSysmoduleIsLoadedInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH) != 0)
		return static_cast<int>(0x80106A80u);
	if (param->allocator == NULL)
		return static_cast<int>(0x80106A04u);

	emailSetAllocator(param->allocator);
	g_env.Initialize();

	if (param->workDir == NULL || email_strlen(param->workDir) == 0) {
		g_env.m_workDirSet = false;
		return static_cast<int>(0x80106A83u);
	}

	IbisAutoPtr<StringBase> workDir(new StringBase(param->workDir, -1));
	if (!workDir->EndsWith("\\") && !workDir->EndsWith("/"))
		workDir->Append("/", -1);

	const char *workDirStr = workDir->GetString();
	if (g_env.m_workDir) {
		delete g_env.m_workDir;
		g_env.m_workDir = NULL;
	}
	g_env.m_workDir = new StringBase(workDirStr, -1);
	g_env.m_workDirSet = true;

	g_env.m_startupSettings[0] = param->startupSettings[0];
	g_env.m_startupSettings[1] = param->startupSettings[1];
	g_env.m_syncMessageCount = param->syncMessageCount;
	g_env.m_moreMessageCount = param->moreMessageCount;
	g_env.m_maxMessageCount = param->maxMessageCount;
	g_env.m_maxListMessageCount = static_cast<int>(param->maxListMessageCount);
	g_env.m_maxFolderPathLength = param->maxFolderPathLength;
	g_env.m_maxFolderCount = param->maxFolderCount;
	g_env.m_maxFormattedMessageLength = param->maxFormattedMessageLength;
	g_env.m_maxAttachmentSize = static_cast<int>(param->maxAttachmentSize);
	g_env.m_maxCacheSize = param->maxCacheSize;

	if (param->workerEnabled) {
		if (g_env.m_workerThread.name) {
			delete g_env.m_workerThread.name;
			g_env.m_workerThread.name = NULL;
		}
		g_env.m_workerThread.name = new StringBase(param->workerThreadName, -1);
		g_env.m_workerThread.stackSize = param->workerThreadStackSize;
		g_env.m_workerThread.priority = param->workerThreadPriority;
		g_env.m_workerThread.cpuMask = param->workerThreadCpuMask;
	} else {
		if (g_env.m_workerThread.name) {
			delete g_env.m_workerThread.name;
			g_env.m_workerThread.name = NULL;
		}
		g_env.m_workerThread.name = new StringBase(param->defaultThreadName, -1);
		g_env.m_workerThread.stackSize = param->defaultThreadStackSize;
		g_env.m_workerThread.priority = param->defaultThreadPriority;
		g_env.m_workerThread.cpuMask = param->defaultThreadCpuMask;
	}

	if (param->requestEnabled) {
		if (g_env.m_requestThread.name) {
			delete g_env.m_requestThread.name;
			g_env.m_requestThread.name = NULL;
		}
		g_env.m_requestThread.name = new StringBase(param->requestThreadName, -1);
		g_env.m_requestThread.stackSize = param->requestThreadStackSize;
		g_env.m_requestThread.priority = param->requestThreadPriority;
		g_env.m_requestThread.cpuMask = param->requestThreadCpuMask;
	} else {
		if (g_env.m_requestThread.name) {
			delete g_env.m_requestThread.name;
			g_env.m_requestThread.name = NULL;
		}
		g_env.m_requestThread.name = new StringBase(param->defaultThreadName, -1);
		g_env.m_requestThread.stackSize = param->defaultThreadStackSize;
		g_env.m_requestThread.priority = param->defaultThreadCpuMask;
		g_env.m_requestThread.cpuMask = param->defaultThreadCpuMask;
	}

	if (param->receiveEnabled) {
		if (g_env.m_receiveThread.name) {
			delete g_env.m_receiveThread.name;
			g_env.m_receiveThread.name = NULL;
		}
		g_env.m_receiveThread.name = new StringBase(param->receiveThreadName, -1);
		g_env.m_receiveThread.stackSize = param->receiveThreadStackSize;
		g_env.m_receiveThread.priority = param->receiveThreadPriority;
		g_env.m_receiveThread.cpuMask = param->receiveThreadCpuMask;
	} else {
		if (g_env.m_receiveThread.name) {
			delete g_env.m_receiveThread.name;
			g_env.m_receiveThread.name = NULL;
		}
		g_env.m_receiveThread.name = new StringBase(param->defaultThreadName, -1);
		g_env.m_receiveThread.stackSize = param->defaultThreadStackSize;
		g_env.m_receiveThread.priority = param->defaultThreadPriority;
		g_env.m_receiveThread.cpuMask = param->defaultThreadCpuMask;
	}

	if (param->taskEnabled) {
		if (g_env.m_taskThread.name) {
			delete g_env.m_taskThread.name;
			g_env.m_taskThread.name = NULL;
		}
		g_env.m_taskThread.name = new StringBase(param->taskThreadName, -1);
		g_env.m_taskThread.stackSize = param->taskThreadStackSize;
		g_env.m_taskThread.priority = param->taskThreadPriority;
		g_env.m_taskThread.cpuMask = param->taskThreadCpuMask;
	} else {
		if (g_env.m_taskThread.name) {
			delete g_env.m_taskThread.name;
			g_env.m_taskThread.name = NULL;
		}
		g_env.m_taskThread.name = new StringBase(param->defaultThreadName, -1);
		g_env.m_taskThread.stackSize = param->defaultThreadStackSize;
		g_env.m_taskThread.priority = param->defaultThreadPriority;
		g_env.m_taskThread.cpuMask = param->defaultThreadCpuMask;
	}

	if (g_env.m_responseBufferStream->Init() != 0)
		return static_cast<int>(0x80106A04u);

	if (g_env.m_core == NULL) {
		SceEmailEngineCore *core = reinterpret_cast<SceEmailEngineCore *>(operator new(1));
		if (g_env.m_core == NULL)
			g_env.m_core = core;
	}

	if (g_env.m_worker == NULL) {
		WorkerThread *worker = new WorkerThread();
		if (g_env.m_worker == NULL)
			g_env.m_worker = worker;
		g_env.m_worker->Start();
	}

	int ret = SqliteCrypto::GetInstance()->Initialize();
	if (ret < 0)
		return ret;

	email_sqlite3_config(13, 0, 0);
	ret = SqliteDatabase::Initialize();
	if (ret != 0)
		return ret;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL)
		return SqliteDatabase::GetInitializeError();

	if (!db.Get()->BeginTransaction())
		return db.Get()->GetLastError();

	IbisAutoPtr<SqliteStatement> stmt(db.Get()->CreateStatement());
	if (stmt.Get() == NULL) {
		db.Get()->RollbackTransaction();
		return static_cast<int>(0x80106A04u);
	}

	ret = stmt->ExecuteUpdate(g_sqlCreateTables);
	if (ret < 0) {
		db.Get()->RollbackTransaction();
		return ret;
	}

	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		return ret;
	}

	return 0;
}

extern "C" int SceEmailEngine_15922ECF()
{
	if (g_env.m_worker) {
		delete g_env.m_worker;
		g_env.m_worker = NULL;
	}
	if (g_env.m_receiveManager) {
		delete g_env.m_receiveManager;
		g_env.m_receiveManager = NULL;
	}
	if (g_env.m_core) {
		operator delete(g_env.m_core);
		g_env.m_core = NULL;
	}
	SqliteDatabase::Finalize();
	g_env.Finalize();
	g_env.m_initialized = false;
	// The original leaves the environment address in the return register.
	return reinterpret_cast<intptr_t>(&g_env);
}

extern "C" SceEmailEngineCore *SceEmailEngine_2163858E()
{
	return g_env.m_core;
}

extern "C" void SceEmailEngine_F31AAD03()
{
	g_env.m_worker->CancelAll();
}

extern "C" void SceEmailEngine_3EDE583A(void *context, int sequenceId)
{
	g_env.m_worker->Cancel(sequenceId);
}

extern "C" EventResultBase *SceEmailEngine_F4871458()
{
	return g_env.m_worker->m_queue->Pop();
}

extern "C" int SceEmailEngine_B1CED422()
{
	return g_env.m_worker->GetRequestCount();
}

extern "C" int SceEmailEngine_A88C2871(void *context, int sequenceId, int messageId)
{
	g_env.m_worker->SetLoadingMessageId(messageId);
	return 0;
}

extern "C" int SceEmailEngine_037D0470()
{
	g_env.m_worker->SetLoadingMessageId(-1);
	return 0;
}

extern "C" EventResultBase *SceEmailEngine_6B8D4F7E(void *context, int sequenceId)
{
	RequestClean *request = new RequestClean(sequenceId);
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1643, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 607);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_13CF9623(void *context, int sequenceId, int accountId)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 303, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1998);
	RequestAccountDelete *request = new RequestAccountDelete(sequenceId);
	request->m_accountId = accountId;
	request->m_worker = g_env.m_worker;
	int ret = request->m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 303, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2011);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_B8052939(void *context, int sequenceId, int accountId)
{
	RequestCleanRecycleBin *request = new RequestCleanRecycleBin(sequenceId);
	request->m_accountId = accountId;
	request->m_worker = g_env.m_worker;
	int ret = request->m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 507, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2036);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_92636820(void *context, int sequenceId, int accountId,
						      const int *messageIds, int count)
{
	RequestCleanRecycleBin *request = new RequestCleanRecycleBin(sequenceId);
	request->m_accountId = accountId;
	request->SetMessageIds(messageIds, count);
	request->m_worker = g_env.m_worker;
	int ret = request->m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 507, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2165);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_5A57CCE4(void *context, int sequenceId, int accountId,
						      int folderId, int messageId)
{
	RequestCreateMhtmlFile *request = new RequestCreateMhtmlFile(sequenceId);
	request->m_accountId = accountId;
	request->m_messageId = messageId;
	request->m_folderId = folderId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_42C394E5(void *context, int sequenceId, int autoFetch)
{
	RequestAutoFetchUpdate *request = new RequestAutoFetchUpdate(sequenceId);
	request->m_autoFetch = autoFetch;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_5F165787(void *context, int sequenceId, int bccMe)
{
	RequestBccMeUpdate *request = new RequestBccMeUpdate(sequenceId);
	request->m_bccMe = bccMe;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_CDF71863(void *context, int sequenceId)
{
	RequestBaseSetting *request = new RequestBaseSetting(sequenceId);
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_C809C152(void *context, int sequenceId, int accountId, int leaveMessageFlag)
{
	RequestLeaveMessageFlagUpdate *request = new RequestLeaveMessageFlagUpdate(sequenceId);
	request->m_accountId = accountId;
	request->m_leaveMessageFlag = leaveMessageFlag;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_A79F60E9(void *context, int sequenceId, int accountId)
{
	RequestLocalFolderList *request = new RequestLocalFolderList(sequenceId);
	request->m_accountId = accountId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_8A201A7F(void *context, int sequenceId)
{
	RequestSignature *request = new RequestSignature(sequenceId);
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_BBE17130(void *context, int sequenceId, const char *signature)
{
	RequestSignatureUpdate *request = new RequestSignatureUpdate(sequenceId);
	request->SetSignature(signature);
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_7B49E9B5(void *context, int sequenceId, int initMode, int autoFetch)
{
	RequestSettingInit *request = new RequestSettingInit(sequenceId, initMode);
	request->m_initMode = initMode;
	request->m_autoFetch = autoFetch;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_9399EA3F(void *context, int sequenceId, int smtpId)
{
	RequestSmtpInfo *request = new RequestSmtpInfo(sequenceId);
	request->m_smtpId = smtpId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_FDAF04B5(void *context, int sequenceId,
						   const EmailSmtpInfo *info)
{
	RequestSmtpUpdate *request = new RequestSmtpUpdate(sequenceId);
	if (info) {
		request->m_smtpId = SceEmailEngine_5FFB10EA(info);
		if (SceEmailEngine_3C5B6EDE(info))
			request->SetHostName(SceEmailEngine_350598E0(SceEmailEngine_3C5B6EDE(info)));
		request->m_port = SceEmailEngine_C322E3E1(info);
		if (SceEmailEngine_9A5052AB(info))
			request->SetUserId(SceEmailEngine_350598E0(SceEmailEngine_9A5052AB(info)));
		if (SceEmailEngine_64D0F044(info))
			request->SetPassword(SceEmailEngine_350598E0(SceEmailEngine_64D0F044(info)));
		request->m_useSSL = SceEmailEngine_A377D285(info);
		request->m_authType = SceEmailEngine_A502374C(info);
	}
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_59FC55AD(void *context, int sequenceId, int accountId)
{
	RequestDefaultAccountUpdate *request = new RequestDefaultAccountUpdate(sequenceId);
	request->m_accountId = accountId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_30C55F0D(void *context, int sequenceId, int accountId, int folderId, int messageId)
{
	RequestMessagePartList *request = new RequestMessagePartList(sequenceId);
	request->m_accountId = accountId;
	request->m_messageId = messageId;
	request->m_folderId = folderId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_BE440F9F(void *context, int sequenceId, int enabledOnly)
{
	RequestAccountList *request = new RequestAccountList(sequenceId);
	request->m_enabledOnly = enabledOnly;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_EF50475B(void *context, int sequenceId, int accountId)
{
	RequestFolderInit *request = new RequestFolderInit(sequenceId);
	request->m_accountId = accountId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_35BA5B04(void *context, int sequenceId, void *account)
{
	RequestAccountUpdate *request = new RequestAccountUpdate(sequenceId);
	request->m_accountId = SceEmailEngine_D4476660(account);
	switch (SceEmailEngine_E1DC4A2F(account)) {
	case 0:
		request->m_enable = 0;
		break;
	case 1:
		request->m_enable = 1;
		break;
	case -1:
		request->m_enable = -1;
		break;
	}
	request->m_type = SceEmailEngine_3C529DB1(account);
	if (SceEmailEngine_972944A5(account))
		request->SetAccountName(SceEmailEngine_350598E0(SceEmailEngine_972944A5(account)));
	if (SceEmailEngine_B38BC5FB(account))
		request->SetName(SceEmailEngine_350598E0(SceEmailEngine_B38BC5FB(account)));
	if (SceEmailEngine_BD00A9F1(account))
		request->SetAddress(SceEmailEngine_350598E0(SceEmailEngine_BD00A9F1(account)));
	if (SceEmailEngine_04BD344B(account))
		request->SetHostName(SceEmailEngine_350598E0(SceEmailEngine_04BD344B(account)));
	request->m_port = SceEmailEngine_8D7D8D85(account);
	if (SceEmailEngine_246C1BD5(account))
		request->SetUserId(SceEmailEngine_350598E0(SceEmailEngine_246C1BD5(account)));
	if (SceEmailEngine_4B69C62C(account))
		request->SetPassword(SceEmailEngine_350598E0(SceEmailEngine_4B69C62C(account)));
	request->m_useSSL = SceEmailEngine_4F4F2193(account);
	request->m_authType = SceEmailEngine_2E77130B(account);
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_FB54E8F9(void *context, int sequenceId, int accountId,
						      int sourceId, int destinationId,
						      const int *messageIds, int count)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1277, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2321);
	RequestMessageMove *request = new RequestMessageMove(sequenceId);
	request->m_accountId = accountId;
	request->m_sourceFolderId = sourceId;
	request->m_destinationFolderId = destinationId;
	request->SetMessageIds(messageIds, count);
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1277, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2337);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_A4A71F4D(void *context, int sequenceId, int accountId,
						      int folderId, const int *messageIds, int count)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1218, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2348);
	RequestMessageMoveTrash *request = new RequestMessageMoveTrash(sequenceId);
	request->m_taskSequenceId = sequenceId;
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->SetMessageIds(messageIds, count);
	request->m_worker = g_env.m_worker;
	int ret = request->m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1218, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2364);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_D527E669(void *context, int sequenceId, int accountId,
						      int folderId)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1218, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2376);
	RequestMessageMoveTrash *request = new RequestMessageMoveTrash(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->m_worker = g_env.m_worker;
	int ret = request->m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1218, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2391);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_450ED2B6(void *context, int sequenceId, int accountId)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1218, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2403);
	RequestMessageMoveTrash *request = new RequestMessageMoveTrash(sequenceId);
	request->m_accountId = accountId;
	request->m_worker = g_env.m_worker;
	int ret = request->m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1218, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2417);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_8384E311(void *context, int sequenceId, int accountId,
						      int folderId, const int *messageIds, int count,
						      bool seen)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1302, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2175);
	RequestSwitchSeen *request = new RequestSwitchSeen(sequenceId);
	request->m_taskSequenceId = sequenceId;
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->SetMessageIds(messageIds, count);
	request->m_seen = seen;
	request->m_worker = g_env.m_worker;
	int ret = request->m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1302, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2193);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_DBFFA207(void *context, int sequenceId, int accountId, int folderId, int messageId, int offset, int length, int mode)
{
	RequestMessageBodyDivide *request = new RequestMessageBodyDivide(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->m_messageId = messageId;
	request->m_offset = offset;
	request->m_length = length;
	request->m_mode = mode;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_CFFF805F(void *context, int sequenceId, int accountId, int folderId, int messageId, int offset, int length)
{
	RequestMessageBodyLine *request = new RequestMessageBodyLine(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->m_messageId = messageId;
	request->m_offset = offset;
	request->m_length = length;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_19ADA491(void *context, int sequenceId, const SceDateTime *updateDate)
{
	RequestRecordUpdateDate *request = new RequestRecordUpdateDate(sequenceId);
	request->SetUpdateDate(updateDate);
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_23EE303F(void *context, int sequenceId, int accountId, const SceDateTime *updateDate)
{
	RequestRecordUpdateDate *request = new RequestRecordUpdateDate(sequenceId);
	request->m_accountId = accountId;
	request->SetUpdateDate(updateDate);
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_D5282EC4(void *context, int sequenceId, int accountId, int folderId, const SceDateTime *updateDate)
{
	RequestRecordUpdateDate *request = new RequestRecordUpdateDate(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->SetUpdateDate(updateDate);
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_F1ECC0C3(void *context, int sequenceId, int accountId,
						      int sentFolderId, int trashFolderId,
						      int draftFolderId)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 451, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2610);
	RequestSpecialFolderChange *request = new RequestSpecialFolderChange(sequenceId);
	request->m_accountId = accountId;
	request->m_sentFolderId = sentFolderId;
	request->m_multipleFolders = true;
	request->m_trashFolderId = trashFolderId;
	request->m_draftFolderId = draftFolderId;
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 451, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2625);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_F4152974(void *context, int sequenceId)
{
	RequestCheckClean *request = new RequestCheckClean(sequenceId);
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_A51A5C80(void *context, int sequenceId)
{
	RequestGetUpdateDate *request = new RequestGetUpdateDate(sequenceId);
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_D5692AEC(void *context, int sequenceId, int accountId)
{
	RequestGetUpdateDate *request = new RequestGetUpdateDate(sequenceId);
	request->m_accountId = accountId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_E3A03865(void *context, int sequenceId, int accountId, int folderId)
{
	RequestGetUpdateDate *request = new RequestGetUpdateDate(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_E5B16593(void *context, int sequenceId,
						   const EmailAccount *account)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 106, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 625);
	RequestCheckIncomingServer *request = new RequestCheckIncomingServer(sequenceId);
	if (account) {
		StringBase *hostName = account->hostName;
		request->m_type = account->type;
		if (hostName)
			request->SetHostName(hostName->GetString(), hostName->GetLength());
		request->m_port = account->port;
		if (account->userId)
			request->SetUserId(account->userId->GetString());
		if (account->password)
			request->SetPassword(account->password->GetString());
		if (account->address)
			request->SetAddress(account->address->GetString());
		request->m_useSSL = account->useSSL;
		request->m_authType = account->authType;
	}
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 106, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 658);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_5720A113(void *context, int sequenceId,
						   const EmailSmtpInfo *smtp, const EmailAccount *account)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 126, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 728);
	RequestCheckOutgoingServer *request = new RequestCheckOutgoingServer(sequenceId);
	if (smtp) {
		if (smtp->hostName)
			request->SetHostName(smtp->hostName->GetString());
		StringBase *userId = smtp->userId;
		request->m_port = smtp->port;
		if (userId)
			request->SetUserId(userId->GetString());
		if (smtp->password)
			request->SetPassword(smtp->password->GetString());
		request->m_useSSL = smtp->useSSL;
		request->m_authType = smtp->authType;
	}
	if (account) {
		StringBase *hostName = account->hostName;
		request->m_incomingType = account->type;
		if (hostName)
			request->SetIncomingHostName(hostName->GetString());
		StringBase *userId = account->userId;
		request->m_incomingPort = account->port;
		if (userId)
			request->SetIncomingUserId(userId->GetString());
		if (account->password)
			request->SetIncomingPassword(account->password->GetString());
		if (account->address)
			request->SetIncomingAddress(account->address->GetString());
		request->m_incomingUseSSL = account->useSSL;
		request->m_incomingAuthType = account->authType;
	}
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 126, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 777);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_88D5D621(void *context, int sequenceId, void *account,
						      int useSecurePort)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 116, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 678);
	RequestFindIncomingServer *request = new RequestFindIncomingServer(sequenceId);
	if (account) {
		request->m_type = SceEmailEngine_3C529DB1(account);
		if (SceEmailEngine_04BD344B(account))
			request->SetHostName(SceEmailEngine_350598E0(SceEmailEngine_04BD344B(account)));
		request->m_port = SceEmailEngine_8D7D8D85(account);
		if (SceEmailEngine_246C1BD5(account))
			request->SetUserId(SceEmailEngine_350598E0(SceEmailEngine_246C1BD5(account)));
		if (SceEmailEngine_4B69C62C(account))
			request->SetPassword(SceEmailEngine_350598E0(SceEmailEngine_4B69C62C(account)));
		if (SceEmailEngine_BD00A9F1(account))
			request->SetAddress(SceEmailEngine_350598E0(SceEmailEngine_BD00A9F1(account)));
		request->m_useSSL = SceEmailEngine_4F4F2193(account);
		request->m_authType = SceEmailEngine_2E77130B(account);
	}
	request->m_useSecurePort = useSecurePort;
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 116, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 708);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_6850D694(void *context, int sequenceId,
						   const EmailSmtpInfo *smtp, const EmailAccount *account,
						   int useSecurePort)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 126, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 797);
	RequestFindOutgoingServer *request = new RequestFindOutgoingServer(sequenceId);
	if (smtp) {
		if (smtp->hostName)
			request->SetHostName(smtp->hostName->GetString());
		if (smtp->userId)
			request->SetUserId(smtp->userId->GetString());
		if (smtp->password)
			request->SetPassword(smtp->password->GetString());
		request->m_useSecurePort = useSecurePort;
	}
	if (account) {
		StringBase *hostName = account->hostName;
		request->m_incomingType = account->type;
		if (hostName)
			request->SetIncomingHostName(hostName->GetString());
		StringBase *userId = account->userId;
		request->m_incomingPort = account->port;
		if (userId)
			request->SetIncomingUserId(userId->GetString());
		if (account->password)
			request->SetIncomingPassword(account->password->GetString());
		if (account->address)
			request->SetIncomingAddress(account->address->GetString());
		request->m_incomingUseSSL = account->useSSL;
		request->m_incomingAuthType = account->authType;
	}
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 137, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 840);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_27797A30(void *context, int sequenceId, void *account)
{
	RequestAccountRegist *request = new RequestAccountRegist(sequenceId);
	switch (SceEmailEngine_E1DC4A2F(account)) {
	case 0:
		request->m_enable = 0;
		break;
	case 1:
		request->m_enable = 1;
		break;
	case -1:
		request->m_enable = -1;
		break;
	}
	request->m_type = SceEmailEngine_3C529DB1(account);
	if (SceEmailEngine_972944A5(account))
		request->SetAccountName(SceEmailEngine_350598E0(SceEmailEngine_972944A5(account)));
	if (SceEmailEngine_B38BC5FB(account))
		request->SetName(SceEmailEngine_350598E0(SceEmailEngine_B38BC5FB(account)));
	if (SceEmailEngine_BD00A9F1(account))
		request->SetAddress(SceEmailEngine_350598E0(SceEmailEngine_BD00A9F1(account)));
	if (SceEmailEngine_04BD344B(account))
		request->SetHostName(SceEmailEngine_350598E0(SceEmailEngine_04BD344B(account)));
	request->m_port = SceEmailEngine_8D7D8D85(account);
	if (SceEmailEngine_246C1BD5(account))
		request->SetUserId(SceEmailEngine_350598E0(SceEmailEngine_246C1BD5(account)));
	if (SceEmailEngine_4B69C62C(account))
		request->SetPassword(SceEmailEngine_350598E0(SceEmailEngine_4B69C62C(account)));
	request->m_useSSL = SceEmailEngine_4F4F2193(account);
	request->m_authType = SceEmailEngine_2E77130B(account);
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_F4420BD1(void *context, int sequenceId, int accountId)
{
	RequestAccountInfo *request = new RequestAccountInfo(sequenceId);
	request->m_accountId = accountId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_7CA1A435(void *context, int sequenceId, int messageId)
{
	RequestMessageEditCancel *request = new RequestMessageEditCancel(sequenceId);
	request->m_messageId = messageId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" SceEmailEngineInitParam *SceEmailEngine_D9BEFA1E(SceEmailEngineInitParam *param)
{
	param->taskEnabled = 0;
	param->receiveEnabled = 0;
	param->requestEnabled = 0;
	param->workerEnabled = 0;
	param->allocator = NULL;
	param->workDir = "";
	param->startupSettings[0] = 20000;
	param->startupSettings[1] = 20000;
	param->syncMessageCount = 50;
	param->moreMessageCount = 50;
	param->maxMessageCount = 1000;
	param->maxListMessageCount = 1000;
	param->maxFolderPathLength = 1024;
	param->maxFolderCount = 100;
	param->maxFormattedMessageLength = 10000;
	param->maxAttachmentSize = 0x200000;
	param->maxCacheSize = 0xa00000;
	param->defaultThreadName = "SceEmailThread";
	param->defaultThreadStackSize = 0x50000;
	param->defaultThreadPriority = SCE_KERNEL_DEFAULT_PRIORITY;
	param->defaultThreadCpuMask = 0;
	param->workerThreadName = "SceEmailThread";
	param->workerThreadStackSize = 0x50000;
	param->workerThreadPriority = SCE_KERNEL_DEFAULT_PRIORITY;
	param->workerThreadCpuMask = 0;
	param->requestThreadName = "SceEmailThread";
	param->requestThreadStackSize = 0x50000;
	param->requestThreadPriority = SCE_KERNEL_DEFAULT_PRIORITY;
	param->requestThreadCpuMask = 0;
	param->receiveThreadName = "SceEmailThread";
	param->receiveThreadStackSize = 0x50000;
	param->receiveThreadPriority = SCE_KERNEL_DEFAULT_PRIORITY;
	param->receiveThreadCpuMask = 0;
	param->taskThreadName = "SceEmailThread";
	param->taskThreadStackSize = 0x50000;
	param->taskThreadPriority = SCE_KERNEL_DEFAULT_PRIORITY;
	param->taskThreadCpuMask = 0;
	return param;
}

extern "C" SceEmailEngineInitParam *SceEmailEngine_97BD03BB(SceEmailEngineInitParam *param)
{
	return SceEmailEngine_D9BEFA1E(param);
}

extern "C" EmailAccount *SceEmailEngine_ECBBF5F2()
{
	return new EmailAccount;
}

extern "C" EmailAttachment *SceEmailEngine_C61CD202()
{
	return new EmailAttachment;
}

StringBase *g_emailWorkDir = NULL;

extern "C" IbisList *SceEmailEngine_6E5EB135()
{
	IbisVector *vector = new IbisVector();
	return new IbisList(vector);
}

extern "C" EmailDraftMessage *SceEmailEngine_8988D476()
{
	return new EmailDraftMessage();
}

extern "C" EmailSmtpInfo *SceEmailEngine_C9D460A2()
{
	return new EmailSmtpInfo();
}

extern "C" EmailBaseSetting *SceEmailEngine_35DD41BB()
{
	return new EmailBaseSetting();
}

extern "C" EventResultBase *SceEmailEngine_4772C441(void *context, int sequenceId,
						   const EmailSmtpInfo *info, int accountId)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 230, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2054);
	RequestSmtpRegist *request = new RequestSmtpRegist(sequenceId);
	if (info) {
		if (SceEmailEngine_3C5B6EDE(info))
			request->SetHostName(SceEmailEngine_350598E0(SceEmailEngine_3C5B6EDE(info)));
		request->m_port = SceEmailEngine_C322E3E1(info);
		if (SceEmailEngine_9A5052AB(info))
			request->SetUserId(SceEmailEngine_350598E0(SceEmailEngine_9A5052AB(info)));
		if (SceEmailEngine_64D0F044(info))
			request->SetPassword(SceEmailEngine_350598E0(SceEmailEngine_64D0F044(info)));
		request->m_useSSL = SceEmailEngine_A377D285(info);
		request->m_authType = SceEmailEngine_A502374C(info);
	}
	request->m_accountId = accountId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_692DE1F7(void *context, int sequenceId, int accountId,
						 int folderId, int sortType)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1091, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1382);

	RequestMessageListInit *request = new RequestMessageListInit(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->m_sortType = sortType;
	request->m_worker = g_env.m_worker;
	int ret = request->m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1091, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1398);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_BF317049(void *context, int sequenceId, int listId,
						  int index)
{
	RequestMessageList *request = new RequestMessageList(sequenceId);
	request->m_listId = listId;
	request->m_index = index;
	request->m_worker = g_env.m_worker;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_2657D93F(void *context, int sequenceId, int accountId,
						  int folderId, int searchFlags, const char *keyword)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1662, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1589);
	RequestMessageListSearch2 *request = new RequestMessageListSearch2(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->m_searchFlags = searchFlags;
	email_strncpy(request->m_keyword, keyword, SEARCH_KEYWORD_SIZE);
	request->m_worker = g_env.m_worker;
	int ret = request->m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1662, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1606);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_C607AA19(void *context, int sequenceId)
{
	if (g_env.m_worker == NULL || g_env.m_worker->m_listSearchKeyword == NULL)
		return new EventResultBase(sequenceId, 1672, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1619);
	RequestMoreMessageListSearch2 *request = new RequestMoreMessageListSearch2(sequenceId);
	request->m_accountId = g_env.m_worker->m_listAccountId;
	request->m_folderId = g_env.m_worker->m_listFolderId;
	request->m_searchFlags = g_env.m_worker->m_listSearchType;
	email_strncpy(request->m_keyword, g_env.m_worker->m_listSearchKeyword->GetString(),
		      SEARCH_KEYWORD_SIZE);
	request->m_worker = g_env.m_worker;
	int ret = request->m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1672, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1636);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_480C79A1(void *context, int sequenceId, int listId)
{
	RequestMessageBufferIDList *request = new RequestMessageBufferIDList(sequenceId);
	request->m_listId = listId;
	request->m_worker = g_env.m_worker;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_F69EB05A(void *context, int sequenceId)
{
	RequestMessageListReset *request = new RequestMessageListReset(sequenceId);
	request->m_worker = g_env.m_worker;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_572322F2(void *context, int sequenceId, int messageId,
						   EmailAttachment *attachment)
{
	RequestAttachmentAdd *request = new RequestAttachmentAdd(sequenceId);
	request->m_messageId = messageId;
	request->m_attachment = attachment;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_C061ED3C(void *context, int sequenceId, int messageId,
						   int attachmentIndex)
{
	RequestAttachmentDelete *request = new RequestAttachmentDelete(sequenceId);
	request->m_messageId = messageId;
	request->m_attachmentIndex = attachmentIndex;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_CC9FBA67(void *context, int sequenceId, int accountId,
						   int folderId, int messageId, int partIndex)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1267, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2635);
	RequestMessagePartFileDownloadImap *request = new RequestMessagePartFileDownloadImap(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->m_messageId = messageId;
	request->m_partIndex = partIndex;
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1267, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 2651);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_31E1EB7E(void *context, int sequenceId, int accountId,
						   int folderId, int messageId)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1107, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1965);
	RequestMessageRetry *request = new RequestMessageRetry(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->m_messageId = messageId;
	request->m_worker = g_env.m_worker;
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1107, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1981);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_7D21729E(void *context, int sequenceId, int accountId,
						   int folderId)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1107, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1494);
	RequestNewMessageList *request = new RequestNewMessageList(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->m_worker = g_env.m_worker;
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1107, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1509);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_03569354(void *context, int sequenceId, int accountId,
						   int folderId, bool active)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1107, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1525);
	RequestNewMessageList *request = new RequestNewMessageList(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->m_worker = g_env.m_worker;
	request->SetActive(active);
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1107, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1541);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_DF7A6D44(void *context, int sequenceId, int accountId,
						   int folderId)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 1117, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1556);
	RequestMoreMessageList *request = new RequestMoreMessageList(sequenceId);
	request->m_accountId = accountId;
	request->m_folderId = folderId;
	request->m_worker = g_env.m_worker;
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 1117, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1571);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_9B7497D2(void *context, int sequenceId, int accountId,
						   int mode, const char *imapPathPrefix,
						   bool autoAssignSpecial, bool resetFolders)
{
	if (g_env.m_worker == NULL)
		return new EventResultBase(sequenceId, 446, 0x80106A81, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1003);
	RequestFolderListUpdate *request = new RequestFolderListUpdate(sequenceId);
	request->m_accountId = accountId;
	request->m_mode = mode;
	if (request->m_imapPathPrefix != NULL) {
		delete request->m_imapPathPrefix;
		request->m_imapPathPrefix = NULL;
	}
	if (imapPathPrefix != NULL)
		request->m_imapPathPrefix = new StringBase(imapPathPrefix, -1);
	request->m_autoAssignSpecial = autoAssignSpecial;
	request->m_resetFolders = resetFolders;
	int ret = g_env.m_worker->AddRequest(request);
	if (ret != 0)
		return new EventResultBase(sequenceId, 446, ret, 0, NULL,
					   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1019);
	return NULL;
}

extern "C" EventResultBase *SceEmailEngine_315EA608(void *context, int sequenceId, int accountId,
						   EmailAttachment *attachment)
{
	(void)context;
	RequestNewMessageEdit *request = new RequestNewMessageEdit(sequenceId);
	request->m_attachment = attachment;
	request->m_accountId = accountId;
	if (attachment != NULL) {
		if (SceEmailEngine_CB4B2DDC(attachment) != NULL) {
			const char *mime = SceEmailEngine_350598E0(SceEmailEngine_CB4B2DDC(attachment));
			if (request->m_mimeType != NULL) {
				delete request->m_mimeType;
				request->m_mimeType = NULL;
			}
			request->m_mimeType = new StringBase(mime, -1);
		}
		if (SceEmailEngine_B2F60098(attachment) != NULL) {
			const char *name = SceEmailEngine_350598E0(SceEmailEngine_B2F60098(attachment));
			if (request->m_fileName != NULL) {
				delete request->m_fileName;
				request->m_fileName = NULL;
			}
			request->m_fileName = new StringBase(name, -1);
		}
		if (SceEmailEngine_56C70B77(attachment) != NULL) {
			const char *path = SceEmailEngine_350598E0(SceEmailEngine_56C70B77(attachment));
			if (request->m_filePath != NULL) {
				delete request->m_filePath;
				request->m_filePath = NULL;
			}
			request->m_filePath = new StringBase(path, -1);
		}
		request->m_partIndexParam = SceEmailEngine_C3F0A31F(attachment);
	}
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_7EF99AC1(void *context, int sequenceId,
						   EmailDraftMessage *draft, int charsetType)
{
	(void)context;
	RequestMessageSave *request = new RequestMessageSave(sequenceId);
	request->m_draft = draft;
	request->m_charsetType = charsetType;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_891AAE26(void *context, int sequenceId,
						   EmailDraftMessage *draft, int charsetType)
{
	(void)context;
	RequestMessageDraft *request = new RequestMessageDraft(sequenceId);
	request->m_draft = draft;
	request->m_charsetType = charsetType;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_389EFB83(void *context, int sequenceId, int messageId)
{
	(void)context;
	RequestMessageEdit *request = new RequestMessageEdit(sequenceId);
	request->m_messageId = messageId;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_FCFA821C(void *context, int sequenceId, int messageId,
						   int editType, int maxAttachments)
{
	(void)context;
	RequestReplyMessageEdit *request = new RequestReplyMessageEdit(sequenceId);
	request->m_messageId = messageId;
	request->m_editType = editType;
	request->m_maxAttachments = maxAttachments;
	SyncEventListener *listener = new SyncEventListener();
	request->Execute(listener);
	EventResultBase *result = listener->GetResult();
	delete listener;
	delete request;
	return result;
}

extern "C" EventResultBase *SceEmailEngine_893DE2FB(void *context, int sequenceId, int accountId)
{
	(void)context;
	RequestMessageSend *request = new RequestMessageSend(sequenceId);
	request->m_accountId = accountId;
	int reqId = g_env.m_worker->AddRequest(request);
	if (reqId == 0)
		return NULL;
	return new EventResultBase(sequenceId, 1639, reqId, 0, NULL,
				   EMAIL_ENGINE_SOURCE("PRXMain.cpp"), 1908);
}
