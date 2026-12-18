#include "PRXMain.h"
#include "EventResultBase.h"
#include "EventResult.h"
#include "EventRequest.h"
#include "RequestAutoFetchUpdate.h"
#include "RequestBaseSetting.h"
#include "RequestBccMeUpdate.h"
#include "RequestLeaveMessageFlagUpdate.h"
#include "RequestLocalFolderList.h"
#include "RequestSettingInit.h"
#include "RequestSignature.h"
#include "RequestSignatureUpdate.h"
#include "../Data/Account.h"
#include "../Data/Attachment.h"
#include "../Data/BaseSetting.h"
#include "../Data/DraftMessage.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessageBody.h"
#include "../Data/MessagePart.h"
#include "../Data/MessagePartInfo.h"
#include "../Data/MessageStatus.h"
#include "../Data/ServerCheckResult.h"
#include "../Data/SmtpInfo.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/Object.h"
#include "../../../../common/email_engine_init.h"
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <allocator/heap_allocator.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <scetypes.h>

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

void *email_memcpy(void *dst, const void *src, size_t size)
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

char *email_strncpy(char *dst, const char *src, size_t size)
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

extern "C" int SceEmailEngine_D4476660(void *account)
{
	return static_cast<EmailAccount *>(account)->accountId;
}

extern "C" void SceEmailEngine_85220BD4(EmailAccount *account, int value)
{
	account->accountId = value;
}

extern "C" int SceEmailEngine_E1DC4A2F(void *account)
{
	return static_cast<EmailAccount *>(account)->enable;
}

extern "C" void SceEmailEngine_4221F6AF(EmailAccount *account, int value)
{
	switch (value) {
	case 0:
		account->enable = 0;
		break;
	case 1:
		account->enable = 1;
		break;
	default:
		account->enable = -1;
		break;
	}
}

extern "C" int SceEmailEngine_3C529DB1(void *account)
{
	return static_cast<EmailAccount *>(account)->type;
}

extern "C" void SceEmailEngine_6B4FD48B(EmailAccount *account, int value)
{
	switch (value) {
	case 0:
	case 1:
		account->type = value;
		break;
	default:
		account->type = -1;
		break;
	}
}

extern "C" void *SceEmailEngine_972944A5(void *account)
{
	return static_cast<EmailAccount *>(account)->accountName;
}

extern "C" void *SceEmailEngine_B38BC5FB(void *account)
{
	return static_cast<EmailAccount *>(account)->name;
}

extern "C" void *SceEmailEngine_BD00A9F1(void *account)
{
	return static_cast<EmailAccount *>(account)->address;
}

extern "C" void *SceEmailEngine_04BD344B(void *account)
{
	return static_cast<EmailAccount *>(account)->hostName;
}

extern "C" int SceEmailEngine_8D7D8D85(void *account)
{
	return static_cast<EmailAccount *>(account)->port;
}

extern "C" void SceEmailEngine_0C32AA66(EmailAccount *account, int value)
{
	account->port = value;
}

extern "C" void *SceEmailEngine_246C1BD5(void *account)
{
	return static_cast<EmailAccount *>(account)->userId;
}

extern "C" void *SceEmailEngine_4B69C62C(void *account)
{
	return static_cast<EmailAccount *>(account)->password;
}

extern "C" int SceEmailEngine_4F4F2193(void *account)
{
	return static_cast<EmailAccount *>(account)->useSSL;
}

extern "C" void SceEmailEngine_1E92D1EA(EmailAccount *account, int value)
{
	switch (value) {
	case 0:
	case 1:
	case 2:
		account->useSSL = value;
		break;
	default:
		account->useSSL = -1;
		break;
	}
}

extern "C" int SceEmailEngine_2E77130B(void *account)
{
	return static_cast<EmailAccount *>(account)->authType;
}

extern "C" void SceEmailEngine_7FBE4D9B(EmailAccount *account, int value)
{
	switch (value) {
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
		account->authType = value;
		break;
	default:
		account->authType = -1;
		break;
	}
}

extern "C" int SceEmailEngine_01C6A0FE(void *account)
{
	return static_cast<EmailAccount *>(account)->viewOrder;
}

extern "C" void SceEmailEngine_832426CF(EmailAccount *account, int value)
{
	account->viewOrder = value;
}

extern "C" int SceEmailEngine_4B3D6CEC(void *account)
{
	return static_cast<EmailAccount *>(account)->unreadCount;
}

extern "C" void SceEmailEngine_59C58A43(EmailAccount *account, int value)
{
	account->unreadCount = value;
}

extern "C" int SceEmailEngine_32FC88E4(void *account)
{
	return static_cast<EmailAccount *>(account)->primarySmtpId;
}

extern "C" void SceEmailEngine_48F0095D(EmailAccount *account, int value)
{
	account->primarySmtpId = value;
}

extern "C" int SceEmailEngine_5D97FFED(void *account)
{
	return static_cast<EmailAccount *>(account)->leaveMessageFlag;
}

extern "C" void SceEmailEngine_6A2FE369(EmailAccount *account, int value)
{
	account->leaveMessageFlag = value;
}

extern "C" void *SceEmailEngine_FE3B8BA8(void *account)
{
	return static_cast<EmailAccount *>(account)->imapPathPrefix;
}

extern "C" void SceEmailEngine_F56D417E(EmailAccount *account, const char *value)
{
	if (account->accountName) {
		delete account->accountName;
		account->accountName = NULL;
	}
	account->accountName = new StringBase(value);
}

extern "C" void SceEmailEngine_6ABA9AA4(EmailAccount *account, const char *value)
{
	if (account->name) {
		delete account->name;
		account->name = NULL;
	}
	account->name = new StringBase(value);
}

extern "C" void SceEmailEngine_08BC3363(EmailAccount *account, const char *value)
{
	if (account->address) {
		delete account->address;
		account->address = NULL;
	}
	account->address = new StringBase(value);
}

extern "C" void SceEmailEngine_6F69965F(EmailAccount *account, const char *value)
{
	if (account->hostName) {
		delete account->hostName;
		account->hostName = NULL;
	}
	account->hostName = new StringBase(value);
}

extern "C" void SceEmailEngine_1C1DC6D1(EmailAccount *account, const char *value)
{
	if (account->userId) {
		delete account->userId;
		account->userId = NULL;
	}
	account->userId = new StringBase(value);
}

extern "C" void SceEmailEngine_DDE26C8B(EmailAccount *account, const char *value)
{
	if (account->password) {
		delete account->password;
		account->password = NULL;
	}
	account->password = new StringBase(value);
}

extern "C" void SceEmailEngine_7E1B659F(EmailAccount *account, const char *value)
{
	if (account->imapPathPrefix) {
		delete account->imapPathPrefix;
		account->imapPathPrefix = NULL;
	}
	account->imapPathPrefix = new StringBase(value);
}

extern "C" const char *SceEmailEngine_350598E0(void *strObj)
{
	return static_cast<StringBase *>(strObj)->GetString();
}

extern "C" EmailAttachment *SceEmailEngine_C61CD202()
{
	return new EmailAttachment;
}

extern "C" StringBase *SceEmailEngine_CB4B2DDC(const EmailAttachment *attachment)
{
	return attachment->mimeType;
}

extern "C" void SceEmailEngine_EF520A00(EmailAttachment *attachment, const char *value)
{
	if (attachment->mimeType) {
		delete attachment->mimeType;
		attachment->mimeType = NULL;
	}
	if (!value)
		attachment->mimeType = new StringBase("application/octetstream");
	else
		attachment->mimeType = new StringBase(value);
}

extern "C" StringBase *SceEmailEngine_B2F60098(const EmailAttachment *attachment)
{
	return attachment->fileName;
}

extern "C" void SceEmailEngine_6D9F320E(EmailAttachment *attachment, const char *value)
{
	if (attachment->fileName) {
		delete attachment->fileName;
		attachment->fileName = NULL;
	}
	attachment->fileName = new StringBase(value);
}

extern "C" StringBase *SceEmailEngine_56C70B77(const EmailAttachment *attachment)
{
	return attachment->filePath;
}

extern "C" void SceEmailEngine_F26C97C5(EmailAttachment *attachment, const char *value)
{
	if (attachment->filePath) {
		delete attachment->filePath;
		attachment->filePath = NULL;
	}
	attachment->filePath = new StringBase(value);
}

extern "C" int SceEmailEngine_C3F0A31F(const EmailAttachment *attachment)
{
	return attachment->partIndex;
}

extern "C" void SceEmailEngine_5FCE13FC(EmailAttachment *attachment, int index)
{
	attachment->partIndex = index;
}

extern "C" const char *SceEmailEngine_7E9080E8(const MessageBody *body)
{
	return body->GetText();
}

extern "C" int SceEmailEngine_FB3DA39D(const MessageBody *body)
{
	return body->GetLength();
}

extern "C" const char *SceEmailEngine_878BE522(const MessageBody *body)
{
	return body->GetCharset();
}

extern "C" int SceEmailEngine_E496AA91(const EventResultBase *event)
{
	return event->sequenceId;
}

extern "C" int SceEmailEngine_FA5D426F(const EventResultBase *event)
{
	return event->eventId;
}

extern "C" bool SceEmailEngine_56D2822B(const EventResultBase *event)
{
	return event->IsError();
}

extern "C" int SceEmailEngine_41E65FEE(const EventResultBase *event)
{
	return event->error;
}

extern "C" int SceEmailEngine_69B5CF08(const EventResultBase *event)
{
	return event->errorDetail;
}

extern "C" const char *SceEmailEngine_CB66C2F0(const EventResultBase *event)
{
	return event->errorMessage ? event->errorMessage->GetString() : NULL;
}

extern "C" IbisObject *SceEmailEngine_D4411D62(const EventResultBase *event)
{
	return event->result;
}

extern "C" bool SceEmailEngine_504F4211(const EventResultBase *event)
{
	return event->consoleInfo != NULL;
}

extern "C" EmailConsoleInfo *SceEmailEngine_6D662F64(const EventResultBase *event)
{
	return event->consoleInfo;
}

extern "C" int SceEmailEngine_8991108E(const MessageListInitResult *result)
{
	return result->GetCount();
}

extern "C" int SceEmailEngine_E7BA9D0D(const MessageListInitResult *result)
{
	return result->GetListID();
}

extern "C" int *SceEmailEngine_5CD803CD(const MessageBufferIDList *result)
{
	return result->GetIDs();
}

extern "C" int SceEmailEngine_BDAD05B0(const MessageBufferIDList *result)
{
	return result->GetCount();
}

extern "C" SceDateTime *SceEmailEngine_19E78D50(const UpdateDateResult *result)
{
	return result->GetDate();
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

extern "C" int SceEmailEngine_7610EB81(const ReceiveProgressResult *result)
{
	return result->GetCurrent();
}

extern "C" int SceEmailEngine_244648E1(const ReceiveProgressResult *result)
{
	return result->GetTotal();
}

extern "C" int SceEmailEngine_4B98CC5D(const ReceiveProgressResult *result)
{
	return result->GetPhase();
}

extern "C" int SceEmailEngine_4B6743CB(const SendProgressResult *result)
{
	return result->GetCurrent();
}

extern "C" int SceEmailEngine_14609790(const SendProgressResult *result)
{
	return result->GetTotal();
}

extern "C" int SceEmailEngine_03F8512B(const SendProgressResult *result)
{
	return result->GetPhase();
}

extern "C" int SceEmailEngine_74D6828B(const EmailFolder *folder)
{
	return folder->accountId;
}

extern "C" int SceEmailEngine_1C311182(const EmailFolder *folder)
{
	return folder->folderId;
}

extern "C" const char *SceEmailEngine_8B356843(const EmailFolder *folder)
{
	return folder->folderUid ? folder->folderUid->GetString() : NULL;
}

extern "C" const char *SceEmailEngine_47F9CB99(const EmailFolder *folder)
{
	return folder->folderName ? folder->folderName->GetString() : NULL;
}

extern "C" int SceEmailEngine_D5465A42(const EmailFolder *folder)
{
	return folder->parentId;
}

extern "C" const char *SceEmailEngine_AADA1832(const EmailFolder *folder)
{
	return folder->folderPath ? folder->folderPath->GetString() : NULL;
}

extern "C" int SceEmailEngine_590B41AF(const EmailFolder *folder)
{
	return folder->unreadCount;
}

extern "C" int SceEmailEngine_43EFFE97(const EmailFolder *folder)
{
	return folder->unreadCountDisplayFlag;
}

extern "C" int SceEmailEngine_0B1CF007(const EmailFolder *folder)
{
	return folder->flags;
}

extern "C" int SceEmailEngine_6E23D0F6(const EmailFolder *folder)
{
	return folder->flags & 1;
}

extern "C" bool SceEmailEngine_400DEE9A(const EmailFolder *folder)
{
	return (folder->flags & 2) != 0;
}

extern "C" int SceEmailEngine_17D538BC(const IbisInteger *integer)
{
	return integer->value;
}

extern "C" int SceEmailEngine_0E3C96C1(const IbisList *list)
{
	return list->GetCount();
}

extern "C" IbisObject *SceEmailEngine_4C3B10C4(const IbisList *list, int index)
{
	return list->GetAt(index);
}

extern "C" void SceEmailEngine_68114F8C(IbisList *list, IbisObject *item)
{
	list->Add(item);
}

extern "C" void SceEmailEngine_24109EF5(IbisList *list, int index)
{
	list->RemoveAt(index);
}

extern "C" int SceEmailEngine_ECCBBB02(const EmailMessagePartInfo *info)
{
	return info->updateType;
}

extern "C" int SceEmailEngine_75307546(const EmailMessagePartInfo *info)
{
	return info->index;
}

extern "C" int SceEmailEngine_45F97ED8(const EmailMessagePartInfo *info)
{
	return info->count;
}

extern "C" int SceEmailEngine_0A5163BD(const EmailMessagePartInfo *info)
{
	return info->version;
}

extern "C" IbisObject *SceEmailEngine_DAD41171(const EmailMessagePartInfo *info)
{
	return info->data;
}

extern "C" int SceEmailEngine_1F29019A(const EmailMessageStatus *status)
{
	return status->accountId;
}

extern "C" int SceEmailEngine_B1DEA7C2(const EmailMessageStatus *status)
{
	return status->folderId;
}

extern "C" int SceEmailEngine_5272681C(const EmailMessageStatus *status)
{
	return status->messageId;
}

extern "C" bool SceEmailEngine_84BC6B35(const EmailMessageStatus *status)
{
	return (status->flags & 1) ? true : false;
}

extern "C" StringBase *SceEmailEngine_4429D098(const EmailDraftMessage *draft)
{
	return draft->to;
}

extern "C" void SceEmailEngine_AEF70163(EmailDraftMessage *draft, const char *value)
{
	if (draft->to) {
		delete draft->to;
		draft->to = NULL;
	}
	draft->to = new StringBase(value);
}

extern "C" StringBase *SceEmailEngine_3B89D1F3(const EmailDraftMessage *draft)
{
	return draft->cc;
}

extern "C" void SceEmailEngine_D81F5612(EmailDraftMessage *draft, const char *value)
{
	if (draft->cc) {
		delete draft->cc;
		draft->cc = NULL;
	}
	draft->cc = new StringBase(value);
}

extern "C" StringBase *SceEmailEngine_43E6D761(const EmailDraftMessage *draft)
{
	return draft->bcc;
}

extern "C" void SceEmailEngine_626D8CE9(EmailDraftMessage *draft, const char *value)
{
	if (draft->bcc) {
		delete draft->bcc;
		draft->bcc = NULL;
	}
	draft->bcc = new StringBase(value);
}

extern "C" StringBase *SceEmailEngine_482CB854(const EmailDraftMessage *draft)
{
	return draft->subject;
}

extern "C" void SceEmailEngine_006B1246(EmailDraftMessage *draft, const char *value)
{
	if (draft->subject) {
		delete draft->subject;
		draft->subject = NULL;
	}
	draft->subject = new StringBase(value);
}

extern "C" StringBase *SceEmailEngine_FB742FE1(const EmailDraftMessage *draft)
{
	return draft->body;
}

extern "C" void SceEmailEngine_561A3905(EmailDraftMessage *draft, const char *value)
{
	if (draft->body) {
		delete draft->body;
		draft->body = NULL;
	}
	draft->body = new StringBase(value);
}

extern "C" IbisList *SceEmailEngine_8054EA5E(const EmailDraftMessage *draft)
{
	return draft->accounts;
}

extern "C" void SceEmailEngine_76695D5B(EmailDraftMessage *draft, const IbisList *accounts)
{
	draft->SetAccounts(accounts);
}

extern "C" int SceEmailEngine_B629A66C(const EmailDraftMessage *draft)
{
	return draft->flags;
}

extern "C" void SceEmailEngine_337910A0(EmailDraftMessage *draft, int value)
{
	draft->flags = value;
}

extern "C" IbisList *SceEmailEngine_6438F4A9(const EmailDraftMessage *draft)
{
	return draft->attachments;
}

extern "C" void SceEmailEngine_B9983E8D(EmailDraftMessage *draft, const IbisList *attachments)
{
	draft->SetAttachments(attachments);
}

extern "C" int SceEmailEngine_C75ACB68(const EmailDraftMessage *draft)
{
	return draft->accountId;
}

extern "C" void SceEmailEngine_FACC67AC(EmailDraftMessage *draft, int value)
{
	draft->accountId = value;
}

extern "C" int SceEmailEngine_B2EBD24A(const EmailDraftMessage *draft)
{
	return draft->messageId;
}

extern "C" void SceEmailEngine_6BD44F0D(EmailDraftMessage *draft, int value)
{
	draft->messageId = value;
}

extern "C" int SceEmailEngine_C7112777(const EmailMessage *message)
{
	return message->accountId;
}

extern "C" int SceEmailEngine_87E99CEC(const EmailMessage *message)
{
	return message->folderId;
}

extern "C" int SceEmailEngine_6F257A67(const EmailMessage *message)
{
	return message->messageId;
}

extern "C" const char *SceEmailEngine_8C99B5D3(const EmailMessage *message)
{
	return message->fromAddress ? message->fromAddress->GetString() : NULL;
}

extern "C" const char *SceEmailEngine_FD3513E8(const EmailMessage *message)
{
	return message->toAddress ? message->toAddress->GetString() : NULL;
}

extern "C" const char *SceEmailEngine_984F5FC0(const EmailMessage *message)
{
	return message->ccAddress ? message->ccAddress->GetString() : NULL;
}

extern "C" const char *SceEmailEngine_A8830CAC(const EmailMessage *message)
{
	return message->bccAddress ? message->bccAddress->GetString() : NULL;
}

extern "C" const char *SceEmailEngine_C407D626(const EmailMessage *message)
{
	return message->replyToAddress ? message->replyToAddress->GetString() : NULL;
}

extern "C" const char *SceEmailEngine_FF9A39CB(const EmailMessage *message)
{
	return message->subject ? message->subject->GetString() : NULL;
}

extern "C" const char *SceEmailEngine_B5B97F93(const EmailMessage *message)
{
	return message->dateHeader ? message->dateHeader->GetString() : NULL;
}

extern "C" const char *SceEmailEngine_D22628E2(const EmailMessage *message)
{
	return message->receivedDate ? message->receivedDate->GetString() : NULL;
}

extern "C" const char *SceEmailEngine_E7B63B4C(const EmailMessage *message)
{
	return message->references ? message->references->GetString() : NULL;
}

extern "C" const char *SceEmailEngine_5A661B26(const EmailMessage *message)
{
	return message->preview ? message->preview->GetString() : NULL;
}

extern "C" int SceEmailEngine_8767E9A4(const EmailMessage *message)
{
	return message->size;
}

extern "C" const char *SceEmailEngine_66AB6F74(const EmailMessage *message)
{
	return message->charset ? message->charset->GetString() : NULL;
}

extern "C" int SceEmailEngine_D9C993DF(const EmailMessage *message)
{
	return message->attachCount;
}

extern "C" int SceEmailEngine_7FFCAF41(const EmailMessage *message)
{
	return message->flags;
}

extern "C" int SceEmailEngine_257F6E66(const EmailMessage *message)
{
	return message->flags & 1;
}

extern "C" bool SceEmailEngine_A9C5470B(const EmailMessage *message)
{
	return (message->flags & 2) != 0;
}

extern "C" bool SceEmailEngine_B436B4DB(const EmailMessage *message)
{
	return (message->flags & 4) != 0;
}

extern "C" bool SceEmailEngine_4FDE1EE2(const EmailMessage *message)
{
	return (message->flags & 8) != 0;
}

extern "C" bool SceEmailEngine_FAE8BE07(const EmailMessage *message)
{
	return (message->flags & 0x10) != 0;
}

extern "C" bool SceEmailEngine_85852D44(const EmailMessage *message)
{
	return (message->flags & 0x20) != 0;
}

extern "C" bool SceEmailEngine_49A5BBB1(const EmailMessage *message)
{
	return (message->flags & 0x40) != 0;
}

extern "C" bool SceEmailEngine_4FC17C22(const EmailMessage *message)
{
	return (message->flags & 0x80) != 0;
}

extern "C" bool SceEmailEngine_004CABC9(const EmailMessage *message)
{
	return (message->flags & 0x100) != 0;
}

extern "C" int SceEmailEngine_5CE160BC(const EmailMessage *message)
{
	switch (message->receiveStatus) {
	case 1:
		return 1;
	case -1:
		return -1;
	case -3:
		return -3;
	default:
		return 1;
	}
}

extern "C" const char *SceEmailEngine_54E2677C(EmailMessage *message)
{
	message->EnsureMhtmlPath();
	return message->mhtmlPath ? message->mhtmlPath->GetString() : NULL;
}

extern "C" int SceEmailEngine_00EB5866(const EmailMessage *message)
{
	return message->extraFlag;
}

extern "C" int SceEmailEngine_104D7544(const EmailMessagePart *part)
{
	return part->accountId;
}

extern "C" int SceEmailEngine_69DB5835(const EmailMessagePart *part)
{
	return part->folderId;
}

extern "C" int SceEmailEngine_10A83AAB(const EmailMessagePart *part)
{
	return part->messageId;
}

extern "C" int SceEmailEngine_8D5DEFCC(const EmailMessagePart *part)
{
	return part->partId;
}

extern "C" int SceEmailEngine_E3DDA3D6(const EmailMessagePart *part)
{
	return part->type;
}

extern "C" const char *SceEmailEngine_D4EAEDFE(const EmailMessagePart *part)
{
	return part->contentType->GetString();
}

extern "C" const char *SceEmailEngine_544C4FC1(const EmailMessagePart *part)
{
	return part->fileName->GetString();
}

extern "C" const char *SceEmailEngine_B9670DE6(const EmailMessagePart *part)
{
	return part->contentId->GetString();
}

extern "C" const char *SceEmailEngine_5FC7300D(const EmailMessagePart *part)
{
	return part->filePath->GetString();
}

extern "C" int SceEmailEngine_44FBCC00(const EmailMessagePart *part)
{
	switch (part->downloadStatus) {
	case 1:
		return 1;
	case -1:
		return -1;
	case -2:
		return -2;
	case -3:
		return -3;
	default:
		return 0;
	}
}

extern "C" const char *SceEmailEngine_7E33F351(const EmailMessagePart *part)
{
	return part->charset->GetString();
}

extern "C" int SceEmailEngine_BDE3C3C6(const EmailServerCheckResult *result)
{
	return result->sslType;
}

extern "C" int SceEmailEngine_E35461B2(const EmailServerCheckResult *result)
{
	return result->authType;
}

extern "C" int SceEmailEngine_A1CE5306(const EmailBaseSetting *setting)
{
	return setting->autoFetchInterval;
}

extern "C" int SceEmailEngine_2CAB4860(const EmailBaseSetting *setting)
{
	return setting->bccMe;
}

extern "C" int SceEmailEngine_63D5F9A1(const EmailBaseSetting *setting)
{
	return setting->viewOrder;
}

extern "C" int SceEmailEngine_214CBCE8(const EmailBaseSetting *setting)
{
	return setting->unreadCountDisplay;
}

extern "C" int SceEmailEngine_5FFB10EA(const EmailSmtpInfo *info)
{
	return info->smtpId;
}

extern "C" void SceEmailEngine_62BB1463(EmailSmtpInfo *info, int value)
{
	info->smtpId = value;
}

extern "C" StringBase *SceEmailEngine_3C5B6EDE(const EmailSmtpInfo *info)
{
	return info->hostName;
}

extern "C" void SceEmailEngine_AD85D1D6(EmailSmtpInfo *info, const char *value)
{
	if (info->hostName) {
		delete info->hostName;
		info->hostName = NULL;
	}
	info->hostName = new StringBase(value);
}

extern "C" StringBase *SceEmailEngine_9A5052AB(const EmailSmtpInfo *info)
{
	return info->userId;
}

extern "C" void SceEmailEngine_82E55FDC(EmailSmtpInfo *info, const char *value)
{
	if (info->userId) {
		delete info->userId;
		info->userId = NULL;
	}
	info->userId = new StringBase(value);
}

extern "C" StringBase *SceEmailEngine_64D0F044(const EmailSmtpInfo *info)
{
	return info->password;
}

extern "C" void SceEmailEngine_8E928334(EmailSmtpInfo *info, const char *value)
{
	if (info->password) {
		delete info->password;
		info->password = NULL;
	}
	info->password = new StringBase(value);
}

extern "C" int SceEmailEngine_C322E3E1(const EmailSmtpInfo *info)
{
	return info->port;
}

extern "C" void SceEmailEngine_121374D2(EmailSmtpInfo *info, int value)
{
	info->port = value;
}

extern "C" int SceEmailEngine_A377D285(const EmailSmtpInfo *info)
{
	return info->useSSL;
}

extern "C" void SceEmailEngine_C37EBA8D(EmailSmtpInfo *info, int value)
{
	switch (value) {
	case 0:
	case 1:
	case 2:
		info->useSSL = value;
		break;
	default:
		info->useSSL = -1;
		break;
	}
}

extern "C" int SceEmailEngine_A502374C(const EmailSmtpInfo *info)
{
	return info->authType;
}

extern "C" void SceEmailEngine_8F7E0375(EmailSmtpInfo *info, int value)
{
	switch (value) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 5:
		info->authType = value;
		break;
	default:
		info->authType = -1;
		break;
	}
}

extern "C" int SceEmailEngine_812E7ADA(const StringBase *strObj)
{
	return strObj->GetLength();
}
