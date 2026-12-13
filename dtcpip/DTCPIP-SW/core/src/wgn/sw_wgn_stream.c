/*
 * sw_wgn_stream.c: stream table, transfer commands, the core timer tick and base init/exit.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

/* ---- Stream table & transfer commands ---- */

int swCmdSetEemi(struct SwWgnCtx *ctx, unsigned char *arg)
{
	unsigned char sid = arg[0];

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: SET_EEMI: stream_id=%d, E-EMI=0x%x\n", sid, arg[1]);
	if (sid != 0) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: SET_EEMI: ERROR, invalid stream_id\n");
		arg[2] = 2;
		return 0;
	}
	switch (arg[1]) {
	case 0:
	case 2:
	case 4:
	case 6:
	case 8:
	case 10:
	case 12:
		if (ctx->strmTbl[0].active == 0) {
			if ((g_swWgnLogMask & 1u) != 0)
				swMwTrace("sw: SET_EEMI: ERROR, stream is already stopped.\n");
			arg[2] = 1;
			return 0;
		}
		if ((ctx->strmTbl[0].route & 2u) != 0) {
			swSetStreamEemi(ctx->swInfo, 0, arg[1]);
			arg[2] = 0;
		}
		return 0;
	default:
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: SET_EEMI: ERROR, invalid eemi\n");
		arg[2] = 2;
		return 0;
	}
}

void swWgnGetEncParam(struct SwWgnCtx *ctx, unsigned char streamId, unsigned char eemi,
		      int changeNc, void *outKey, void *outIv, void *outNc,
		      unsigned char *outKxLabel, uint32_t *outPcpCl)
{
	struct SwWgnStreamTbl *st = &ctx->strmTbl[streamId];
	void *ncPtr = NULL;
	void *keyPtr = NULL;
	void *ivPtr = NULL;

	if (eemi != 0) {
		if (changeNc != 0) {
			swKmGetNextKey(st->keyPool, eemi, &ncPtr, &keyPtr, &ivPtr);
			st->ncDirty = 1;
		} else {
			swKmGetCurrentKey(st->keyPool, eemi, &ncPtr, &keyPtr, &ivPtr);
		}
		memcpy(outKey, keyPtr, 16);
		memcpy(outIv, ivPtr, 16);
		memcpy(outNc, ncPtr, 8);
	} else if (changeNc != 0) {
		swKmGetNextNc(st->keyPool, (unsigned char *)outNc);
		st->ncDirty = 1;
	} else {
		swKmGetCurrentNc(st->keyPool, (unsigned char *)outNc);
	}
	*outKxLabel = st->kxLabel;
	*outPcpCl = st->pcpCl;
}

static void swUpdateShmNc(struct SwWgnCtx *ctx)
{
	int i;
	unsigned char nc[8];

	for (i = 0; i < SW_MAX_STREAMS; i++) {
		struct SwWgnStreamTbl *st = &ctx->strmTbl[i];

		if ((st->route & 2u) != 0 && st->active != 0 && st->ncDirty != 0) {
			st->ncDirty = 0;
			swKmGetCurrentNc(st->keyPool, nc);
			memcpy(ctx->shmTbl->stream[i].nc, nc, 8);
			if ((g_swWgnLogMask & 4u) != 0) {
				swMwTrace("sw: nc_update: stream_id %d nc=%02x%02x....%02x%02x\n",
					  i, nc[0], nc[1], nc[6], nc[7]);
			}
		}
	}
}

void swStrmInitAll(struct SwWgnCtx *ctx)
{
	memset(ctx->strmTbl, 0, sizeof(ctx->strmTbl));
}

void swStrmClearEntry(struct SwWgnCtx *ctx, struct SwWgnStreamTbl *entry)
{
	if (entry->keyPool != NULL)
		swKmFreePool(ctx, entry->keyPool);
	memset(entry, 0, sizeof(*entry));
}

static int swInitStreamTable(struct SwWgnCtx *ctx, unsigned char *arg)
{
	uint32_t route;
	uint32_t pcpCl;
	uint16_t ownerId = ctx->shmTbl->ownerId;
	struct SwShmCdev *shmCdev = NULL;
	int isMove = 0;
	unsigned char *initNc = NULL;
	unsigned char ncBuf[20];
	struct SwKeyPool *pool = NULL;
	unsigned char lifetime = 0;
	unsigned char kxLabel = 0;
	unsigned char cognizant = 0;
	unsigned char cipherAlgo = 0;
	int expired = 0;
	int i;

	memcpy(&route, arg + 12, sizeof(route));
	memcpy(&pcpCl, arg + 16, sizeof(pcpCl));

	if ((route & 1u) != 0) {
		int ok = 0;
		unsigned char encMode = arg[20];

		switch (encMode) {
		case 0:
			if ((ownerId & 0x200u) != 0 && (route & 0x03FE0000u) != 0)
				ok = 1;
			break;
		case 'D':
			if ((ownerId & 0x400u) != 0 && (route & 0x03FC0000u) != 0)
				ok = 1;
			break;
		case 'E':
			if ((route & 0x10000u) != 0)
				ok = 1;
			break;
		case 'L':
			if ((ownerId & 0x400u) != 0 && (route & 0x10000u) != 0)
				ok = 1;
			break;
		case 'S':
			ok = 1;
			break;
		case 'W':
			if ((ownerId & 0x400u) != 0 && (route & 0x20000u) != 0)
				ok = 1;
			break;
		default:
			break;
		}
		if (ok == 0) {
			swMwTrace("sw: init_strm_tbl: ERROR, route not supported\n");
			return 2;
		}
	}

	if ((route & 2u) != 0) {
		struct SwSrcCdev *src;

		if (arg[0] >= SW_MAX_SRC_CDEVS) {
			swMwTrace("sw: init_strm_tbl: ERROR, invalid cdev_id %d\n", arg[0]);
			return 2;
		}
		if (arg[2] == 1u)
			swIncrementNc(arg + 4, ncBuf);
		else
			swWgnGenRandom20(ctx, ncBuf);
		initNc = ncBuf;
		src = swSrcGetCdev(ctx, arg[0]);
		isMove = src->isMove;
		shmCdev = src->shm;
	} else if ((route & 0x20000u) != 0) {
		struct SwSnkCdev *snk;

		if (arg[0] < SW_MAX_SRC_CDEVS || arg[0] >= SW_MAX_CDEVS) {
			swMwTrace("sw: init_strm_tbl: ERROR, invalid cdev_id %d\n", arg[0]);
			return 2;
		}
		snk = swSnkGetCdev(ctx, arg[0]);
		isMove = snk->isMove;
		shmCdev = snk->shm;
	}

	swDepMutexLock(&ctx->semStrm);
	for (i = 0; i < SW_MAX_STREAMS; i++) {
		if (ctx->shmTbl->stream[i].inUse == 0)
			break;
	}
	if (i >= SW_MAX_STREAMS) {
		swDepMutexUnlock(&ctx->semStrm);
		swMwTrace("sw: init_strm_tbl: ERROR, max stream exceeded\n");
		return 3;
	}
	ctx->shmTbl->stream[0].inUse = 1;
	if (shmCdev != NULL) {
		ctx->shmTbl->stream[0].cdevId = arg[0];
		if (initNc != NULL)
			memcpy(ctx->shmTbl->stream[0].nc, initNc, 8);
	}
	swDepMutexUnlock(&ctx->semStrm);

	if (shmCdev != NULL) {
		swDepMutexLock(&ctx->semCdev);
		if (isMove == 0 && shmCdev->cognizant == 0 && (ownerId & 0x100u) == 0) {
			swMwTrace("sw: init_strm_tbl: ERROR, route not allowed\n");
			swDepMutexUnlock(&ctx->semCdev);
			swDepMutexLock(&ctx->semStrm);
			memset(&ctx->shmTbl->stream[0], 0, sizeof(ctx->shmTbl->stream[0]));
			swDepMutexUnlock(&ctx->semStrm);
			return 2;
		}
		pool = swKmAllocPool(ctx, shmCdev->kx);
		if (pool == NULL) {
			swMwTrace("sw: init_strm_tbl: ERROR, alloc_pool\n");
			swDepMutexUnlock(&ctx->semCdev);
			swDepMutexLock(&ctx->semStrm);
			memset(&ctx->shmTbl->stream[0], 0, sizeof(ctx->shmTbl->stream[0]));
			swDepMutexUnlock(&ctx->semStrm);
			return 4;
		}
		if (initNc != NULL) {
			if (isMove != 0 && shmCdev->expired != 0) {
				swMwTrace("sw: init_strm_tbl: ERROR, expired\n");
				swDepMutexUnlock(&ctx->semCdev);
				swDepMutexLock(&ctx->semStrm);
				memset(&ctx->shmTbl->stream[0], 0, sizeof(ctx->shmTbl->stream[0]));
				swDepMutexUnlock(&ctx->semStrm);
				return 19;
			}
			shmCdev->streamRef++;
		}
		lifetime = shmCdev->lifetime;
		kxLabel = shmCdev->kxLabel;
		cognizant = shmCdev->cognizant;
		cipherAlgo = shmCdev->cipherAlgo;
		expired = shmCdev->expired;
		swDepMutexUnlock(&ctx->semCdev);
	}

	swStrmClearEntry(ctx, &ctx->strmTbl[0]);
	ctx->strmTbl[0].route = route;
	if (shmCdev != NULL) {
		ctx->strmTbl[0].pcpCl = pcpCl;
		ctx->strmTbl[0].cdevId = arg[0];
		ctx->strmTbl[0].kxLabel = kxLabel;
		ctx->strmTbl[0].cognizant = cognizant;
		ctx->strmTbl[0].cipherAlgo = cipherAlgo;
		ctx->strmTbl[0].keyPool = pool;
		ctx->strmTbl[0].expired = expired;
		swKmSetStreamId(pool, 0);
		if (initNc != NULL)
			swKmPrepareKeys(pool, 2, initNc);
	}
	ctx->strmTbl[0].active = 1;
	arg[1] = 0;
	arg[3] = lifetime;
	return 0;
}

int swCmdPreTrans(struct SwWgnCtx *ctx, unsigned char *arg)
{
	uint32_t route;
	uint32_t pcpCl;

	memcpy(&route, arg + 12, sizeof(route));
	memcpy(&pcpCl, arg + 16, sizeof(pcpCl));
	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: PRE_TRANS: cdev_id=%d init_nc_en=%d(%02x%02x%02x%02x) \n",
			  arg[0], arg[2], arg[4], arg[5], arg[10], arg[11]);
		swMwTrace("sw: PRE_TRANS: route=%08x pcp_cl=%08x local_enc_mode=%02x\n",
			  route, pcpCl, arg[20]);
	}
	return swInitStreamTable(ctx, arg);
}

int swCmdStpTrans(struct SwWgnCtx *ctx, unsigned char *arg)
{
	unsigned char sid = arg[0];
	struct SwWgnStreamTbl *st = &ctx->strmTbl[sid];

	if (st->active == 0) {
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: STP_TRANS: %d stream is already stopped\n", sid);
		return 0;
	}

	st->active = 0;
	if ((st->route & 2u) != 0) {
		struct SwShmCdev *shm = &ctx->shmTbl->cdev[st->cdevId];

		swDepMutexLock(&ctx->semCdev);
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: STP_TRANS: %d cdev_id=%d, referred=%d\n", sid, st->cdevId, shm->streamRef);
		if (shm->streamRef > 0)
			shm->streamRef--;
		if (shm->streamRef == 0)
			shm->lifetime = 119;
		swDepMutexUnlock(&ctx->semCdev);
	} else if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: STP_TRANS: %d cdev_id=%d\n", sid, st->cdevId);
	}

	swDepMutexLock(&ctx->semStrm);
	memset(&ctx->shmTbl->stream[sid], 0, sizeof(ctx->shmTbl->stream[sid]));
	swDepMutexUnlock(&ctx->semStrm);
	return 0;
}

int swCmdGetNc(struct SwWgnCtx *ctx, unsigned char *arg)
{
	unsigned char sid = arg[0];

	if ((g_swWgnLogMask & 0x80u) != 0)
		swMwTrace("sw: GET_NC: stream_id=%d\n", sid);
	if (sid != 0) {
		swMwTrace("sw: GET_NC: invalid stream_id\n");
		return 2;
	}
	if ((ctx->strmTbl[sid].route & 0x20002u) != 0) {
		swKmGetCurrentNc(ctx->strmTbl[sid].keyPool, arg + 4);
		return 0;
	}
	return 1;
}

void swWgnTimerTick(void *arg)
{
	struct SwWgnCtx *ctx = (struct SwWgnCtx *)arg;

	if ((ctx->timer.ticks % 120u) == 0) {
		swSrcTimerTick(ctx);
		swSnkTimerTick(ctx);
		if (swWgnCheckCommonKeyExpired(ctx) != 0) {
			int i;

			for (i = 0; i < SW_MAX_STREAMS; i++) {
				if (ctx->strmTbl[i].active != 0) {
					if ((g_swWgnLogMask & 4u) != 0)
						swMwTrace("sw: set_status: stream_id=%d, sts=%08x\n", i, 0x800000u);
					swSetStreamStatus(ctx->swInfo, (unsigned char)i, 0x800000u);
				}
			}
		}
	}
	swUpdateShmNc(ctx);
	swKmSched(ctx);
}

void swWgnCheckKxAlarm(struct SwWgnCtx *ctx, unsigned char streamId)
{
	struct SwShmCdev *shm = &ctx->shmTbl->cdev[ctx->strmTbl[streamId].cdevId];

	if (shm->alarm != 0) {
		shm->alarm = 0;
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: set_status: stream_id=%d, sts=%08x\n", streamId, 0x400000u);
		swSetStreamStatus(ctx->swInfo, streamId, 0x400000u);
	}
}

int swCmdGetExEvent(struct SwWgnCtx *ctx, unsigned char *arg)
{
	unsigned char sid = arg[0];
	uint32_t zero = 0;

	if ((g_swWgnLogMask & 0x80u) != 0)
		swMwTrace("sw: GET_EXEVENT: stream_id=%d\n", sid);
	memcpy(arg + 4, &zero, sizeof(zero));
	if (sid != 0) {
		swMwTrace("sw: GET_EXEVENT: invalid stream_id\n");
		return 2;
	}
	{
		struct SwShmCdev *shm = &ctx->shmTbl->cdev[ctx->strmTbl[sid].cdevId];

		if (shm->alarm != 0) {
			uint32_t ev = 0x400000u;

			shm->alarm = 0;
			memcpy(arg + 4, &ev, sizeof(ev));
		}
	}
	return 0;
}

void swWgnDumpHex(const char *prefix, const unsigned char *data, uint32_t len)
{
	uint32_t i;

	if (prefix != NULL)
		swMwTrace("%s", prefix);
	for (i = 0; i < len; i++) {
		swMwTrace("%02x", data[i]);
		if ((i & 3u) == 3u)
			swMwTrace(" ");
		if ((i & 15u) == 15u)
			swMwTrace("\n");
	}
	if ((len & 15u) != 0)
		swMwTrace("\n");
}

void swWgnAddBigEndian(const unsigned char *a, int aLen, const unsigned char *b,
		       int bLen, unsigned char *out)
{
	unsigned int carry = 0;
	int ai = aLen - 1;
	int bi = bLen - 1;

	while (ai >= 0) {
		unsigned int sum = carry + a[ai];

		if (bi >= 0)
			sum += b[bi--];
		out[ai] = (unsigned char)sum;
		carry = sum >> 8;
		ai--;
	}
}

int swSubBigEndian8(const unsigned char *a, const unsigned char *b)
{
	unsigned char diff[8];
	int borrow = 0;
	int i;

	for (i = 7; i >= 0; i--) {
		int v = (int)a[i] - (int)b[i] - borrow;

		diff[i] = (unsigned char)v;
		borrow = (v >> 8) & 1;
	}
	if (diff[0] != 0 || diff[1] != 0 || diff[2] != 0 || diff[3] != 0)
		return -1;
	return (int)(((uint32_t)diff[4] << 24) | ((uint32_t)diff[5] << 16) |
		     ((uint32_t)diff[6] << 8) | (uint32_t)diff[7]);
}

static void swRecordBuildOptions(void)
{
	char optBuf[36];

	memcpy(optBuf, "options: SW_DEBUG ENABLE_DBGLOG ", 33);
	(void)optBuf;
}

void swBaseExit(struct SwInfo *swInfo)
{
	struct SwWgnInfo *info = swInfo->wgnInfo;
	int i;
	int j;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: base_exit:\n");
	swWgnExit(swInfo->wgnCtx);
	swInfo->wgnCtx = NULL;
	for (i = 0; i < SW_MAX_STREAMS; i++) {
		for (j = 0; j < 2; j++)
			swResetDmaPort(info, &info->stream[i].port[j]);
	}
	swFiniWgnInfo(info);
	swFreeMem(info, swInfo, (int)sizeof(*swInfo));
	info->swInfo = NULL;
	swFreeMem(info, info, (int)sizeof(*info));
}

int swBaseInit(struct SwDepCore *depCore, struct SwInfo **outInfo)
{
	struct SwWgnInfo *info;
	struct SwInfo *swInfo;
	struct SwWgnCtx *ctx;

	info = (struct SwWgnInfo *)swAllocMem(NULL, sizeof(*info), 0);
	if (info == NULL) {
		swMwTrace("sw: alloc wagner_info fail\n");
		return 7;
	}
	swInfo = (struct SwInfo *)swAllocMem(info, sizeof(*swInfo), 0);
	info->swInfo = swInfo;
	if (swInfo == NULL) {
		swMwTrace("sw: alloc sw_info fail\n");
		swFreeMem(info, info, (int)sizeof(*info));
		return 7;
	}
	swInfo->depCore = depCore;
	swInfo->wgnInfo = info;
	swInitWgnInfo(info);
	ctx = swWgnInit(swInfo);
	swInfo->wgnCtx = ctx;
	info->wgnCtx = ctx;
	if (ctx == NULL) {
		swMwTrace("sw: wgn_init fail\n");
		swFreeMem(info, swInfo, (int)sizeof(*swInfo));
		swFreeMem(info, info, (int)sizeof(*info));
		return 7;
	}
	*outInfo = swInfo;
	swRecordBuildOptions();
	return 0;
}

int swDepCoreResetWrap(struct SwInfo *swInfo)
{
	return swDepCoreReset(swInfo->depCore);
}

const struct SwEccCurveTable *swGetEccCurveTable(void)
{
	return swGetEccCurveTableRaw();
}

