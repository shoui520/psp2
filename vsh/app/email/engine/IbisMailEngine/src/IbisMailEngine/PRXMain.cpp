#include "PRXMain.h"
#include "EventResultBase.h"
#include "EventResult.h"
#include "../Data/Account.h"
#include "../Data/Attachment.h"
#include "../Data/MessageBody.h"
#include "../Utility/Object.h"
#include "../../../../common/email_engine_init.h"
#include <kernel/threadmgr.h>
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
