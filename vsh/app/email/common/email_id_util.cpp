/*
 * Email account/PSID persistence checks (ux0:email/app/email_id.dat,
 * Email_PSN_Account, and SHA-1(OpenPSID) Email_PSID).
 */
#include "email_id_util.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <libsha1.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>

extern "C" {
typedef struct SceKernelOpenPsId {
	SceUInt8 id[16];
} SceKernelOpenPsId;
int sceKernelGetOpenPsId(SceKernelOpenPsId *id);
unsigned long long sce_paf_strtoull(const char *nptr, char **endptr, int base);
int sceRegMgrGetKeyBin(const char *category, const char *name, void *buf, SceSize size);
}

#define EMAIL_ID_FILE_PATH	"ux0:email/app/email_id.dat"

static void *emailIniAlloc(SceSize size, void *context)
{
	(void)context;
	return sce_paf_malloc(size);
}

static void emailIniFree(void *ptr, void *context)
{
	(void)context;
	sce_paf_free(ptr);
}

int emailIdIniInit(EmailIdIniFile *ctx, const char *path)
{
	sce_paf_printf_dummy();
	IniConfig dummyCfg;
	(void)dummyCfg;

	sce_paf_strncpy(ctx->path, path, sizeof(ctx->path));
	ctx->path[sizeof(ctx->path) - 1] = '\0';

	ctx->processor = new IniFileProcessor();
	if (ctx->processor == NULL) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return -3;
	}

	IniConfig cfg;
	cfg.poolSize = 1000;
	ctx->allocator = new IniAllocatorOps();
	if (ctx->allocator == NULL) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return -3;
	}

	ctx->allocator->alloc = emailIniAlloc;
	ctx->allocator->free = emailIniFree;
	cfg.ops = ctx->allocator;
	cfg.context = ctx;
	ctx->processor->initialize(&cfg);
	return 0;
}

static void emailIdIniCleanup(EmailIdIniFile *ctx)
{
	if (ctx->processor != NULL) {
		ctx->processor->terminate();
		delete ctx->processor;
		ctx->processor = NULL;
	}
	if (ctx->allocator != NULL) {
		delete ctx->allocator;
		ctx->allocator = NULL;
	}
}

__attribute__((noinline))
int emailGetOpenPsIdHash(paf::string *outHex)
{
	static const char kHex[] = "0123456789abcdef";
	SceKernelOpenPsId psid;
	SceUChar8 digest[SCE_SHA1_DIGEST_SIZE];

	sce_paf_printf_dummy();
	int ret = sceKernelGetOpenPsId(&psid);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	sce_paf_memset(digest, 0, sizeof(digest));
	ret = sceSha1Digest(&psid, sizeof(psid), digest);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	for (int i = 0; i < (int)SCE_SHA1_DIGEST_SIZE; ++i) {
		outHex->append(1, kHex[digest[i] >> 4]);
		outHex->append(1, kHex[digest[i] & 0x0F]);
	}
	return 0;
}

bool emailIsMemoryCardMounted(void)
{
	SceIoStat stat;
	sce_paf_printf_dummy();
	if (sceIoGetstat("ux0:", &stat) != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return false;
	}
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	return true;
}

bool emailExistsFile(const char *path)
{
	SceIoStat stat;
	sce_paf_printf_dummy();
	if (sceIoGetstat(path, &stat) != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return false;
	}
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	return true;
}

int emailReadPsnAccountId(SceUInt64 *outAccountId)
{
	EmailIdIniFile ctx;
	ctx.isOpen = false;
	ctx.processor = NULL;
	ctx.allocator = NULL;

	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	int ret = emailIdIniInit(&ctx, EMAIL_ID_FILE_PATH);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	sce_paf_printf_dummy();
	if (ctx.processor != NULL && (ctx.isOpen || (ctx.path[0] != '\0' &&
	    ctx.processor->open(ctx.path, "rw", 0x00200006) == 0 && (ctx.isOpen = true)))) {
		char valBuf[256];
		sce_paf_memset(valBuf, 0, sizeof(valBuf));
		sce_paf_printf_dummy();
		if (ctx.processor != NULL && sce_paf_strlen("Email_PSN_Account") != 0) {
			valBuf[0] = '\0';
			int findRet = ctx.processor->get("Email_PSN_Account", valBuf,
							 sizeof(valBuf), 0);
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
			if (findRet == 0) {
				char *endp = NULL;
				*outAccountId = sce_paf_strtoull(valBuf, &endp, 16);
			} else {
				sce_paf_printf_dummy();
				sce_paf_printf_dummy();
			}
		} else {
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
		}
		sce_paf_printf_dummy();
		if (ctx.processor != NULL && ctx.isOpen) {
			ctx.processor->close();
			ctx.isOpen = false;
		}
		sce_paf_printf_dummy();
		emailIdIniCleanup(&ctx);
		sce_paf_printf_dummy();
		return 0;
	}

	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	emailIdIniCleanup(&ctx);
	sce_paf_printf_dummy();
	return 0;
}

int emailCheckPsnAccountId(int *outStatus)
{
	SceUInt64 fileAccountId = 0;
	SceUInt64 regAccountId = 0;

	sce_paf_printf_dummy();
	int ret = emailReadPsnAccountId(&fileAccountId);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	ret = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", &regAccountId,
				 sizeof(regAccountId));
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	if (fileAccountId != 0)
		*outStatus = (fileAccountId != regAccountId) ? 1 : 0;
	else
		*outStatus = 2;
	return 0;
}

int emailReadPsId(paf::string *outPsId)
{
	EmailIdIniFile ctx;
	ctx.isOpen = false;
	ctx.processor = NULL;
	ctx.allocator = NULL;

	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	int ret = emailIdIniInit(&ctx, EMAIL_ID_FILE_PATH);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	sce_paf_printf_dummy();
	if (ctx.processor != NULL && (ctx.isOpen || (ctx.path[0] != '\0' &&
	    ctx.processor->open(ctx.path, "rw", 0x00200006) == 0 && (ctx.isOpen = true)))) {
		char valBuf[256];
		sce_paf_memset(valBuf, 0, sizeof(valBuf));
		sce_paf_printf_dummy();
		if (ctx.processor != NULL && sce_paf_strlen("Email_PSID") != 0) {
			valBuf[0] = '\0';
			int findRet = ctx.processor->get("Email_PSID", valBuf,
							 sizeof(valBuf), 0);
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
			if (findRet == 0) {
				outPsId->assign(valBuf, sce_paf_strlen(valBuf));
			} else {
				sce_paf_printf_dummy();
				sce_paf_printf_dummy();
			}
		} else {
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
		}
		sce_paf_printf_dummy();
		if (ctx.processor != NULL && ctx.isOpen) {
			ctx.processor->close();
			ctx.isOpen = false;
		}
		sce_paf_printf_dummy();
		emailIdIniCleanup(&ctx);
		sce_paf_printf_dummy();
		return 0;
	}

	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	emailIdIniCleanup(&ctx);
	sce_paf_printf_dummy();
	return 0;
}

int emailCheckPsId(int *outStatus)
{
	paf::string filePsId;
	paf::string currentPsId;

	sce_paf_printf_dummy();
	int ret = emailReadPsId(&filePsId);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	ret = emailGetOpenPsIdHash(&currentPsId);
	if (ret != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return ret;
	}

	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	*outStatus = (sce_paf_strcmp(filePsId.c_str(), currentPsId.c_str()) == 0) ? 0 : 1;
	return 0;
}
