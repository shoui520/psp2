/*
 * sw_wgn_core.c: Wagner core init/exit/reset and the command dispatcher.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

void swWgnStartTimer(struct SwWgnCtx *ctx)
{
	swSrcInitSinkList(ctx);
	swTimerStart(&ctx->timer, 500, swWgnTimerTick, ctx);
}

static void swShmInitTable(struct SwShmTable *tbl)
{
	int i;

	memset(tbl, 0, sizeof(*tbl));
	for (i = 0; i < SW_MAX_SNK_CDEVS; i++)
		tbl->cdev[SW_MAX_SRC_CDEVS + i].expired = 1;
	for (i = 0; i < SW_MAX_SRC_CDEVS; i++)
		tbl->cdev[i].expired = 1;
}

struct SwWgnCtx *swWgnInit(struct SwInfo *swInfo)
{
	struct SwWgnCtx *ctx;
	struct SwShmTable *shmTbl = NULL;
	struct SwNvpTable *shmNvp = NULL;

	g_swWgnLogMask = 7u;
	ctx = (struct SwWgnCtx *)swWgnAllocTbl(swInfo, 0x30303030u, (int)sizeof(*ctx));
	if (ctx == NULL)
		return NULL;

	ctx->magic = 0x30303030u;
	ctx->swInfo = swInfo;

	if (swWgnSemGet(swInfo, "swgcdev", &ctx->semCdev) < 0) {
		swWgnFreeTbl(swInfo, ctx, (int)sizeof(*ctx));
		return NULL;
	}
	swDepMutexLock(&ctx->semCdev);

	if (swWgnSemGet(swInfo, "swgstrm", &ctx->semStrm) < 0) {
		swWgnSemFree(swInfo, &ctx->semCdev);
		swWgnFreeTbl(swInfo, ctx, (int)sizeof(*ctx));
		return NULL;
	}
	if (swWgnSemGet(swInfo, "swgnsrm", &ctx->semSrm) < 0) {
		swWgnSemFree(swInfo, &ctx->semStrm);
		swWgnSemFree(swInfo, &ctx->semCdev);
		swWgnFreeTbl(swInfo, ctx, (int)sizeof(*ctx));
		return NULL;
	}

	shmTbl = (struct SwShmTable *)swWgnShmGet(swInfo, "swgntbl", sizeof(*shmTbl), 1, &ctx->shmTblHandle);
	if (shmTbl != NULL) {
		shmNvp = (struct SwNvpTable *)swWgnShmGet(swInfo, "swgnnvp", sizeof(*shmNvp), 1, &ctx->shmNvpHandle);
		if (shmNvp != NULL) {
			swShmInitTable(shmTbl);
			swNvpClear(shmNvp);
			ctx->isPrimary = 1;
		} else {
			swWgnShmFree(swInfo, &ctx->shmTblHandle, shmTbl, (int)sizeof(*shmTbl));
			shmTbl = NULL;
		}
	} else {
		shmTbl = (struct SwShmTable *)swWgnShmGet(swInfo, "swgntbl", sizeof(*shmTbl), 0, &ctx->shmTblHandle);
		if (shmTbl != NULL) {
			if (shmTbl->paramState == 4) {
				ctx->isPrimary = 0;
				shmNvp = (struct SwNvpTable *)swWgnShmGet(swInfo, "swgnnvp", sizeof(*shmNvp), 16, &ctx->shmNvpHandle);
			}
			if (shmNvp == NULL) {
				swWgnShmFree(swInfo, &ctx->shmTblHandle, shmTbl, (int)sizeof(*shmTbl));
				shmTbl = NULL;
			}
		}
	}

	if (shmTbl == NULL) {
		swMwTrace("sw: wgn_init: fail to alloc shm\n");
		swWgnSemFree(swInfo, &ctx->semSrm);
		swWgnSemFree(swInfo, &ctx->semStrm);
		swWgnSemFree(swInfo, &ctx->semCdev);
		swWgnFreeTbl(swInfo, ctx, (int)sizeof(*ctx));
		return NULL;
	}

	shmTbl->refCount++;
	swDepMutexUnlock(&ctx->semCdev);

	ctx->shmTbl = shmTbl;
	ctx->shmNvp = shmNvp;
	swDepMutexCreateRaw(&ctx->randMutex);
	swCryptoSelfTestWrap();
	swStrmInitAll(ctx);
	swSnkInitAll(ctx);
	swSrcInitAll(ctx);
	swTimerInit(&ctx->timer, 0);
	if (ctx->isPrimary == 0) {
		memcpy(ctx->prngXkey, shmTbl->prngSeed, sizeof(ctx->prngXkey));
		swWgnStartTimer(ctx);
	}
	return ctx;
}

void swWgnExit(struct SwWgnCtx *ctx)
{
	int i;

	if (ctx == NULL)
		return;
	swTimerStop(&ctx->timer);
	for (i = 0; i < SW_MAX_STREAMS; i++)
		swStrmClearEntry(ctx, &ctx->strmTbl[i]);

	if (ctx->shmTbl != NULL) {
		if (ctx->shmTbl->refCount > 0)
			ctx->shmTbl->refCount--;
		if (ctx->shmTbl->refCount == 0) {
			swWgnSemFree(ctx->swInfo, &ctx->semSrm);
			swWgnSemFree(ctx->swInfo, &ctx->semStrm);
			swWgnSemFree(ctx->swInfo, &ctx->semCdev);
			swWgnShmFree(ctx->swInfo, &ctx->shmTblHandle, ctx->shmTbl, (int)sizeof(*ctx->shmTbl));
			swWgnShmFree(ctx->swInfo, &ctx->shmNvpHandle, ctx->shmNvp, (int)sizeof(*ctx->shmNvp));
		}
	}
	ctx->shmTbl = NULL;
	ctx->shmNvp = NULL;
	swDepMutexDeleteRaw(&ctx->randMutex);
	swDepMutexDeleteRaw(&ctx->snkMutex);
	swDepMutexDeleteRaw(&ctx->srcMutex);
	swWgnFreeTbl(ctx->swInfo, ctx, (int)sizeof(*ctx));
}

int swWgnReset(struct SwWgnCtx *ctx)
{
	int i;

	swTimerStop(&ctx->timer);
	for (i = 0; i < SW_MAX_STREAMS; i++)
		swStrmClearEntry(ctx, &ctx->strmTbl[i]);
	swDepMutexDeleteRaw(&ctx->snkMutex);
	swDepMutexDeleteRaw(&ctx->srcMutex);

	if (ctx->isPrimary != 0 && ctx->shmTbl->refCount == 1) {
		swShmInitTable(ctx->shmTbl);
		ctx->shmTbl->refCount = 1;
		swNvpClear(ctx->shmNvp);
	}
	swCryptoSelfTestWrap();
	swStrmInitAll(ctx);
	swSnkInitAll(ctx);
	swSrcInitAll(ctx);
	swTimerInit(&ctx->timer, 0);
	ctx->isPrimary = 1;
	return 1;
}

int swWgnCommand(struct SwWgnCtx *ctx, uint32_t cmd, void *arg, uint32_t argLen)
{
	unsigned char *buf = (unsigned char *)arg;

	if (ctx->shmTbl->paramState != 4) {
		if (cmd == 0xC007F205u)
			return swCmdLoadWgnParam(ctx, buf, argLen);
		swMwTrace("sw: parameter is not loaded yet\n");
		return 22;
	}

	switch (cmd) {
	case 0x4007F229u:
		return swCmdGetCert(ctx, buf);
	case 0x4007F22Au:
		return swCmdGenEcdhParm(ctx, buf);
	case 0x4007F22Du:
		return swCmdGetSrm(ctx, buf);
	case 0x4007F22Fu:
		return swCmdGenRand(ctx, buf);
	case 0x8004F233u: {
		int cdevId = 0;

		memcpy(&cdevId, buf, sizeof(cdevId));
		return swCmdDelCdev(ctx, cdevId);
	}
	case 0xC000F216u:
		return swCmdStpTrans(ctx, buf);
	case 0xC007F206u:
		return swCmdSaveWgnParam(ctx, buf, argLen);
	case 0xC007F228u:
		return swCmdEcdsaVerify(ctx, buf);
	case 0xC007F22Bu:
		return swCmdEcdsaSign(ctx, buf);
	case 0xC007F22Cu:
		return swCmdExpKx(ctx, buf);
	case 0xC007F22Eu:
		return swCmdUpdSrm(ctx, buf);
	case 0xC007F230u:
		return swCmdChkRevoked(ctx, buf);
	case 0xC007F232u:
		return swCmdGetRttHash(ctx, buf);
	case 0xC007F234u:
		return swCmdGetMoveHash(ctx, buf);
	case 0xC007F235u:
		return swCmdGetExEvent(ctx, buf);
	case 0xC007F23Cu:
		return swCmdGenSrcCdev(ctx, buf);
	case 0xC007F23Du:
		return swCmdSttSrcAke(ctx, buf);
	case 0xC007F23Eu:
		return swCmdFinSrcAke(ctx, buf);
	case 0xC007F23Fu:
		return swCmdCclSrcAke(ctx, buf);
	case 0xC007F240u:
		return swCmdGenSrcKauth(ctx, buf);
	case 0xC007F241u:
		return swCmdGetSrcKsx(ctx, buf);
	case 0xC007F242u:
		return swCmdGetCkrParm(ctx, buf);
	case 0xC007F243u:
		return swCmdGenSrcCkc(ctx, buf);
	case 0xC007F244u:
		return swCmdSetEemi(ctx, buf);
	case 0xC007F245u:
		return swCmdResKxmLabel(ctx, buf);
	case 0xC007F246u:
		return swCmdDelKxmLabel(ctx, buf);
	case 0xC007F250u:
		return swCmdGenSnkCdev(ctx, buf);
	case 0xC007F251u:
		return swCmdSttSnkAke(ctx, buf);
	case 0xC007F252u:
		return swCmdFinSnkAke(ctx, buf);
	case 0xC007F253u:
		return swCmdCclSnkAke(ctx, buf);
	case 0xC007F254u:
		return swCmdGenSnkKauth(ctx, buf);
	case 0xC007F255u:
		return swCmdSetSnkKsx(ctx, buf);
	case 0xC007F256u:
		return swCmdChkSnkKx(ctx, buf);
	case 0xC007F257u:
		return swCmdChkSnkAuth(ctx, buf);
	case 0xC007F258u:
		return swCmdGenSnkCkc(ctx, buf);
	case 0xC007F259u:
		return swCmdChkSnkCkc(ctx, buf);
	case 0xC007F25Au:
		return swCmdGetSnkKxLifetime(ctx, buf);
	case 0xC007F25Bu:
		return swCmdGetCommonKeyInfo(ctx, buf);
	case 0xC007F264u:
		return 22;
	case 0xC04FF217u:
		return swCmdGetNc(ctx, buf);
	case 0xC4AFF214u:
		return swCmdPreTrans(ctx, buf);
	default:
		swMwTrace("sw: ERROR, unknown command 0x%x\n", cmd);
		return 22;
	}
}

