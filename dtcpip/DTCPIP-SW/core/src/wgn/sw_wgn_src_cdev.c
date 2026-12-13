/*
 * sw_wgn_src_cdev.c: source content devices, sinks and their timers.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

static struct SwSrcCdev *swSrcAllocMoveCdev(struct SwWgnCtx *ctx);

static int swAllocKxmLabel(unsigned char *table, uint32_t start)
{
	uint32_t i;

	for (i = start; i < 256u; i++) {
		if (table[i] == 0) {
			table[i] = 3;
			return (int)i;
		}
	}
	for (i = 0; i < start; i++) {
		if (table[i] == 0) {
			table[i] = 3;
			return (int)i;
		}
	}
	return -1;
}

int swCmdGenSrcCdev(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSrcCdev *cdev;
	int kxmLabel = 0;
	unsigned char randBuf[20];

	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: GEN_SRC_CDEV: fmt_cognizant=0x%x, CA=0x%x, move=%d\n",
			  arg[4], arg[5], arg[6]);
	}
	if (arg[5] != 1u) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GEN_SRC_CDEV: ERROR, unsupported CA=0x%x\n", arg[5]);
		return 0;
	}

	if (arg[6] == 0) {
		cdev = &ctx->srcCdev[0];
		swDepMutexLockRaw(&ctx->srcMutex);
		if (cdev->shm != NULL) {
			swDepMutexUnlockRaw(&ctx->srcMutex);
			if ((g_swWgnLogMask & 4u) != 0) {
				swMwTrace("sw: GEN_SRC_CDEV: success: id=%d kx_label=0x%x num=%d\n",
					  cdev->cdevId, cdev->shm->kxLabel, ctx->srcActiveCount);
			}
			arg[0] = cdev->cdevId;
			arg[7] = cdev->shm->kxLabel;
			arg[2] = 0;
			return 0;
		}
		cdev->shm = &ctx->shmTbl->cdev[0];
		cdev->shm->lifetime = 119;
		cdev->shm->expired = 0;
		ctx->srcActiveCount++;
		swDepMutexUnlockRaw(&ctx->srcMutex);
	} else {
		uint32_t start = ctx->kxmNextLabel++;

		if (ctx->kxmNextLabel >= 0xFFu)
			ctx->kxmNextLabel = 0;
		kxmLabel = swAllocKxmLabel(ctx->kxmLabels, start);
		if (kxmLabel < 0) {
			arg[2] = 26;
			if ((g_swWgnLogMask & 1u) != 0)
				swMwTrace("sw: GEN_SRC_CDEV: ERROR, can't alloc kxm_label.\n");
			return 0;
		}
		cdev = swSrcAllocMoveCdev(ctx);
		if (cdev == NULL) {
			ctx->kxmLabels[kxmLabel] = 0;
			arg[2] = 3;
			if ((g_swWgnLogMask & 1u) != 0)
				swMwTrace("sw: GEN_SRC_CDEV: ERROR, can't creatre cdev, resource full.\n");
			return 0;
		}
	}

	swDepMutexLock(&ctx->semCdev);
	cdev->shm->cipherAlgo = arg[5];
	if (arg[6] != 0) {
		cdev->shm->kxLabel = (unsigned char)kxmLabel;
		cdev->shm->cognizant = 0;
		cdev->isMove = 1;
	} else {
		cdev->shm->kxLabel = ++ctx->shmNvp->kxLabel;
		cdev->shm->cognizant = (arg[4] != 0) ? 1u : 0u;
		cdev->isMove = 0;
	}
	swWgnGenRandom20(ctx, randBuf);
	memcpy(cdev->shm->kx, randBuf + 4, 12);
	swDepMutexUnlock(&ctx->semCdev);

	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: GEN_SRC_CDEV: success: id=%d kx_label=0x%x num=%d\n",
			  cdev->cdevId, cdev->shm->kxLabel, ctx->srcActiveCount);
	}
	arg[0] = cdev->cdevId;
	arg[7] = cdev->shm->kxLabel;
	arg[2] = 0;
	return 0;
}

int swCmdGenSrcCkc(struct SwWgnCtx *ctx, unsigned char *arg)
{
	int i;
	unsigned char curNc[8];
	unsigned char mac[20];

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GEN_SRC_CKC: cdev_id=%d\n", arg[0]);
	if (arg[0] >= SW_MAX_SRC_CDEVS) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GEN_SRC_CKC: ERROR, invalid cdev_id\n");
		arg[1] = 2;
		return 0;
	}

	for (i = 0; i < SW_MAX_STREAMS; i++) {
		struct SwShmStream *ss = &ctx->shmTbl->stream[i];

		swDepMutexLock(&ctx->semStrm);
		if (ss->inUse != 0 && ss->cdevId == arg[0]) {
			memcpy(curNc, ss->nc, 8);
			swDepMutexUnlock(&ctx->semStrm);
			if ((g_swWgnLogMask & 4u) != 0)
				swWgnDumpHex("GEN_SRC_CKC: current Nc ", curNc, 8);
			if ((uint32_t)swSubBigEndian8(curNc, arg + 12) > 5u) {
				swMwTrace("sw: GEN_SRC_CKC: (source Nc - NcT) > 5!\n");
			} else {
				swComputeCkcMac(ctx->shmTbl->cdev[arg[0]].kx, arg + 12, arg + 4, mac);
				if (memcmp(arg + 20, mac, 10) == 0) {
					memcpy(arg + 30, mac + 10, 10);
					arg[1] = 0;
					return 0;
				}
				swMwTrace("sw: GEN_SRC_CKC: WARN, mac3A!=mac3B\n");
			}
		} else {
			swDepMutexUnlock(&ctx->semStrm);
		}
	}

	if ((g_swWgnLogMask & 4u) != 0)
		swWgnDumpHex("GEN_SRC_CKC: ERROR, valid Nc not found for NcT ", arg + 12, 8);
	arg[1] = 1;
	return 0;
}

/* ---- Source content-device & AKE state machine ---- */

static void swSrcResetSink(struct SwSrcSinkEntry *sink, unsigned char akeId)
{
	memset(sink, 0, sizeof(*sink));
	sink->akeId = akeId;
}

struct SwSrcSinkEntry *swSrcAllocSink(struct SwWgnCtx *ctx)
{
	struct SwSrcSinkEntry *sink = NULL;

	swDepMutexLockRaw(&ctx->srcMutex);
	if (ctx->srcSinkFreeList.next != &ctx->srcSinkFreeList) {
		struct SwListNode *node = ctx->srcSinkFreeList.next;

		SW_LIST_DEL(node);
		sink = (struct SwSrcSinkEntry *)node;
	}
	swDepMutexUnlockRaw(&ctx->srcMutex);
	return sink;
}

struct SwSrcSinkEntry *swSrcGetSink(struct SwWgnCtx *ctx, unsigned char akeId)
{
	if (akeId >= SW_MAX_SINKS)
		return NULL;
	return &ctx->srcSinks[akeId];
}

void swSrcFreeSinkLocked(struct SwWgnCtx *ctx, struct SwSrcSinkEntry *sink)
{
	unsigned char akeId = sink->akeId;

	SW_LIST_DEL(&sink->link);
	swSrcResetSink(sink, akeId);
	SW_LIST_ADD_TAIL(&sink->link, &ctx->srcSinkFreeList);
}

static void swSrcResetCdevFields(struct SwSrcCdev *cdev)
{
	cdev->shm = NULL;
	cdev->sinkCount = 0;
}

struct SwSrcCdev *swSrcGetCdev(struct SwWgnCtx *ctx, int cdevId)
{
	if (cdevId >= 0 && cdevId < SW_MAX_SRC_CDEVS) {
		struct SwSrcCdev *cdev = &ctx->srcCdev[cdevId];

		if (cdev->shm != NULL)
			return cdev;
	}
	return NULL;
}

void swSrcFreeCdev(struct SwWgnCtx *ctx, struct SwSrcCdev *cdev)
{
	if (cdev->shm == NULL) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: src_free_cdev: not allocated\n");
		return;
	}
	if (cdev->shm->streamRef > 0)
		swMwTrace("sw: src_free_cdev: WARN, cdev is still used by a stream.\n");

	swDepMutexLockRaw(&ctx->srcMutex);
	if (cdev->isMove != 0) {
		SW_LIST_DEL(&cdev->link);
		ctx->kxmLabels[cdev->shm->kxLabel] = 1;
		SW_LIST_ADD_TAIL(&cdev->link, &ctx->srcFreeList);
	}
	if (cdev->shm->expired == 0) {
		ctx->srcActiveCount--;
		if (ctx->srcActiveCount == 0) {
			while (ctx->srcSinkUsedList.next != &ctx->srcSinkUsedList)
				swSrcFreeSinkLocked(ctx, (struct SwSrcSinkEntry *)ctx->srcSinkUsedList.next);
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: src_free_cdev: reset sink counter\n");
		}
	}
	swDepMutexLock(&ctx->semCdev);
	memset(cdev->shm, 0, sizeof(*cdev->shm));
	cdev->shm->expired = 1;
	swDepMutexUnlock(&ctx->semCdev);
	swSrcResetCdevFields(cdev);
	swDepMutexUnlockRaw(&ctx->srcMutex);

	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: src_free_cdev: kx/kxm discarded. cdev_id=%d num=%d\n",
			  cdev->cdevId, ctx->srcActiveCount);
	}
}

void swSrcAttachSink(struct SwWgnCtx *ctx, struct SwSrcCdev *cdev, struct SwSrcSinkEntry *sink)
{
	swDepMutexLockRaw(&ctx->srcMutex);
	SW_LIST_ADD_TAIL(&sink->link, &ctx->srcSinkUsedList);
	swDepMutexUnlockRaw(&ctx->srcMutex);
	cdev->sinkCount++;
}

void swSrcInitAll(struct SwWgnCtx *ctx)
{
	int i;

	for (i = 0; i < SW_MAX_SINKS; i++)
		swSrcResetSink(&ctx->srcSinks[i], (unsigned char)i);
	ctx->srcSinkFreeList.next = &ctx->srcSinkFreeList;
	ctx->srcSinkFreeList.prev = &ctx->srcSinkFreeList;
	ctx->srcSinkUsedList.next = &ctx->srcSinkUsedList;
	ctx->srcSinkUsedList.prev = &ctx->srcSinkUsedList;

	swDepMutexCreateRaw(&ctx->srcMutex);
	ctx->srcUsedList.next = &ctx->srcUsedList;
	ctx->srcUsedList.prev = &ctx->srcUsedList;
	ctx->srcFreeList.next = &ctx->srcFreeList;
	ctx->srcFreeList.prev = &ctx->srcFreeList;

	ctx->srcCdev[0].cdevId = 0;
	swSrcResetCdevFields(&ctx->srcCdev[0]);
	for (i = 1; i < SW_MAX_SRC_CDEVS; i++) {
		ctx->srcCdev[i].cdevId = (unsigned char)i;
		swSrcResetCdevFields(&ctx->srcCdev[i]);
		SW_LIST_ADD_TAIL(&ctx->srcCdev[i].link, &ctx->srcFreeList);
	}
	memset(ctx->kxmLabels, 0, sizeof(ctx->kxmLabels));
	ctx->kxmNextLabel = 0;
	ctx->srcActiveCount = 0;
}

void swSrcInitSinkList(struct SwWgnCtx *ctx)
{
	unsigned int i;

	ctx->srcSinkFreeList.next = &ctx->srcSinkFreeList;
	ctx->srcSinkFreeList.prev = &ctx->srcSinkFreeList;
	for (i = 0; i < ctx->shmNvp->sinkLimit; i++)
		SW_LIST_ADD_TAIL(&ctx->srcSinks[i].link, &ctx->srcSinkFreeList);
	ctx->srcSinkUsedList.next = &ctx->srcSinkUsedList;
	ctx->srcSinkUsedList.prev = &ctx->srcSinkUsedList;
}

void swSrcExpireKxm(struct SwWgnCtx *ctx, struct SwSrcCdev *cdev)
{
	if (cdev->shm->expired != 0) {
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: src_expire_kxm: already expired. cdev_id=%d\n", cdev->cdevId);
		return;
	}
	cdev->sinkCount = 0;
	ctx->srcActiveCount--;
	if (ctx->srcActiveCount == 1 && (g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: src_expire_kxm: all kxm expired\n");
	cdev->shm->expired = 1;
	cdev->shm->lifetime = 0;
	cdev->shm->kxLabel = 0;
	memset(cdev->shm->kx, 0, sizeof(cdev->shm->kx));
	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: src_expire_kxm: kxm discarded. cdev_id=%d num=%d\n",
			  cdev->cdevId, ctx->srcActiveCount);
	}
}

void swSrcExpireKx(struct SwWgnCtx *ctx, struct SwSrcCdev *cdev)
{
	unsigned char randBuf[20];

	if (cdev->shm->expired != 0 && (g_swWgnLogMask & 1u) != 0)
		swMwTrace("sw: src_expire_kx: already expired. cdev_id=%d\n", cdev->cdevId);
	cdev->sinkCount = 0;
	if (ctx->srcActiveCount == 1) {
		while (ctx->srcSinkUsedList.next != &ctx->srcSinkUsedList)
			swSrcFreeSinkLocked(ctx, (struct SwSrcSinkEntry *)ctx->srcSinkUsedList.next);
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: src_expire_kx: reset sink counter\n");
	}
	swWgnGenRandom20(ctx, randBuf);
	memcpy(cdev->shm->kx, randBuf + 4, 12);
	cdev->shm->kxLabel = ++ctx->shmNvp->kxLabel;
	cdev->shm->lifetime = 119;
	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: src_expire_kx: kx regenerated. cdev_id=%d num=%d\n",
			  cdev->cdevId, ctx->srcActiveCount);
	}
}

void swSrcTimerTick(struct SwWgnCtx *ctx)
{
	struct SwListNode *node;
	struct SwSrcCdev *base;

	swDepMutexLockRaw(&ctx->srcMutex);
	for (node = ctx->srcUsedList.next; node != &ctx->srcUsedList; node = node->next) {
		struct SwSrcCdev *cdev = (struct SwSrcCdev *)node;

		swDepMutexLock(&ctx->semCdev);
		if (cdev->shm->streamRef == 0 && cdev->shm->lifetime != 0) {
			if (--cdev->shm->lifetime == 0)
				swSrcExpireKxm(ctx, cdev);
		}
		swDepMutexUnlock(&ctx->semCdev);
	}
	base = swSrcGetCdev(ctx, 0);
	if (base != NULL) {
		swDepMutexLock(&ctx->semCdev);
		if (base->shm->streamRef == 0 && base->shm->lifetime != 0) {
			if (--base->shm->lifetime == 0)
				swSrcExpireKx(ctx, base);
		}
		swDepMutexUnlock(&ctx->semCdev);
	}
	swDepMutexUnlockRaw(&ctx->srcMutex);
}

static struct SwSrcCdev *swSrcAllocMoveCdev(struct SwWgnCtx *ctx)
{
	struct SwSrcCdev *cdev = NULL;

	swDepMutexLockRaw(&ctx->srcMutex);
	if (ctx->srcFreeList.next != &ctx->srcFreeList) {
		struct SwListNode *node = ctx->srcFreeList.next;

		SW_LIST_DEL(node);
		SW_LIST_ADD_TAIL(node, &ctx->srcUsedList);
		cdev = (struct SwSrcCdev *)node;
		cdev->shm = &ctx->shmTbl->cdev[cdev->cdevId];
		cdev->shm->lifetime = 119;
		cdev->shm->expired = 0;
		ctx->srcActiveCount++;
	}
	swDepMutexUnlockRaw(&ctx->srcMutex);
	return cdev;
}

