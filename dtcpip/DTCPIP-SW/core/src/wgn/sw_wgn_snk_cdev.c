/*
 * sw_wgn_snk_cdev.c: sink content devices, their timers and PCP detection.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

int swCmdGenSnkCdev(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSnkCdev *cdev = NULL;

	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: GEN_SNK_CDEV: fmt_cognizant=%d, kx_alarmtime=%d move=%d\n",
			  arg[3], arg[24], arg[25]);
	}
	swDepMutexLockRaw(&ctx->snkMutex);
	if (arg[25] == 0) {
		struct SwListNode *node;

		if ((g_swWgnLogMask & 4u) != 0)
			swWgnDumpHex("GEN_SNK_CDEV: auth_loc_id ", arg + 4, 20);
		for (node = ctx->snkUsedList.next; node != &ctx->snkUsedList; node = node->next) {
			struct SwSnkCdev *existing = (struct SwSnkCdev *)node;

			if (existing->isMove == 0 && memcmp(existing->authLocId, arg + 4, 20) == 0) {
				arg[0] = existing->cdevId;
				arg[2] = 0;
				swMwTrace("sw:  cdev_id=%d\n", arg[0]);
				swDepMutexUnlockRaw(&ctx->snkMutex);
				return 0;
			}
		}
	}

	if (ctx->snkFreeList.next != &ctx->snkFreeList) {
		struct SwListNode *node = ctx->snkFreeList.next;

		SW_LIST_DEL(node);
		cdev = (struct SwSnkCdev *)node;
		cdev->shm = &ctx->shmTbl->cdev[cdev->cdevId];
		SW_LIST_ADD_TAIL(&cdev->link, &ctx->snkUsedList);
	}
	swDepMutexUnlockRaw(&ctx->snkMutex);

	if (cdev == NULL) {
		arg[2] = 3;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GEN_SNK_CDEV: ERROR, resource full.\n");
		return 0;
	}

	swDepMutexLock(&ctx->semCdev);
	memcpy(cdev->authLocId, arg + 4, 20);
	cdev->alarmTime = (arg[24] >= 118u) ? 118 : (int)arg[24];
	cdev->isMove = (arg[25] != 0) ? 1 : 0;
	cdev->shm->cognizant = (arg[3] != 0) ? 1u : 0u;
	swDepMutexUnlock(&ctx->semCdev);

	arg[0] = cdev->cdevId;
	arg[2] = 0;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GEN_SNK_CDEV: success: cdev_id=%d\n", arg[0]);
	return 0;
}

/* ---- Sink content-device & AKE state machine ---- */

static void swSnkResetCdevFields(struct SwSnkCdev *cdev)
{
	cdev->shm = NULL;
	cdev->alarmTime = 0;
	cdev->akeId = 0;
	cdev->kxLabel = 0;
	memset(cdev->ksx, 0, sizeof(cdev->ksx));
	memset(cdev->kauth, 0, sizeof(cdev->kauth));
}

struct SwSnkCdev *swSnkGetCdev(struct SwWgnCtx *ctx, int cdevId)
{
	if (cdevId >= SW_MAX_SRC_CDEVS && cdevId < SW_MAX_CDEVS) {
		struct SwSnkCdev *cdev = &ctx->snkCdev[cdevId - SW_MAX_SRC_CDEVS];

		if (cdev->shm != NULL)
			return cdev;
	}
	return NULL;
}

void swSnkFreeCdev(struct SwWgnCtx *ctx, struct SwSnkCdev *cdev)
{
	if (cdev->shm == NULL) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: snk_free_cdev: not allocated\n");
		return;
	}
	swDepMutexLockRaw(&ctx->snkMutex);
	SW_LIST_DEL(&cdev->link);
	swDepMutexLock(&ctx->semCdev);
	memset(cdev->shm, 0, sizeof(*cdev->shm));
	cdev->shm->expired = 1;
	swDepMutexUnlock(&ctx->semCdev);
	swSnkResetCdevFields(cdev);
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: snk_free_cdev: kx discarded. cdev_id=%d\n", cdev->cdevId);
	SW_LIST_ADD_TAIL(&cdev->link, &ctx->snkFreeList);
	swDepMutexUnlockRaw(&ctx->snkMutex);
}

void swSnkInitAll(struct SwWgnCtx *ctx)
{
	int i;

	ctx->snkAkeSeq = 0;
	swDepMutexCreateRaw(&ctx->snkMutex);
	ctx->snkUsedList.next = &ctx->snkUsedList;
	ctx->snkUsedList.prev = &ctx->snkUsedList;
	ctx->snkFreeList.next = &ctx->snkFreeList;
	ctx->snkFreeList.prev = &ctx->snkFreeList;

	for (i = 0; i < SW_MAX_SNK_CDEVS; i++) {
		struct SwSnkCdev *cdev = &ctx->snkCdev[i];

		cdev->cdevId = (unsigned char)(SW_MAX_SRC_CDEVS + i);
		swSnkResetCdevFields(cdev);
		SW_LIST_ADD_TAIL(&cdev->link, &ctx->snkFreeList);
	}
}

void swSnkExpireKx(struct SwSnkCdev *cdev)
{
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: snk_expire_kx: kx discarded. cdev_id=%d\n", cdev->cdevId);
	cdev->shm->expired = 1;
	cdev->shm->alarm = 0;
	cdev->shm->lifetime = 0;
	cdev->shm->kxLabel = 0;
	memset(cdev->shm->kx, 0, sizeof(cdev->shm->kx));
}

void swSnkTimerTick(struct SwWgnCtx *ctx)
{
	struct SwListNode *node;

	swDepMutexLockRaw(&ctx->snkMutex);
	for (node = ctx->snkUsedList.next; node != &ctx->snkUsedList; node = node->next) {
		struct SwSnkCdev *cdev = (struct SwSnkCdev *)node;

		if (cdev->shm->streamRef != 0) {
			cdev->shm->streamRef = 0;
			swDepMutexLock(&ctx->semCdev);
			cdev->shm->lifetime = 119;
			swDepMutexUnlock(&ctx->semCdev);
		} else if (cdev->shm->lifetime != 0) {
			unsigned char rem;

			swDepMutexLock(&ctx->semCdev);
			rem = (unsigned char)(cdev->shm->lifetime - 1u);
			cdev->shm->lifetime = rem;
			if (rem == 0)
				swSnkExpireKx(cdev);
			swDepMutexUnlock(&ctx->semCdev);
			if ((int)rem == cdev->alarmTime)
				cdev->shm->alarm = 1;
		}
	}
	swDepMutexUnlockRaw(&ctx->snkMutex);
}

void swSnkPcpDetect(struct SwWgnCtx *ctx, int streamId, const unsigned char *pcpHdr,
		    uint32_t contentLen)
{
	unsigned char sid = (unsigned char)streamId;
	struct SwWgnStreamTbl *st = &ctx->strmTbl[sid];
	struct SwShmCdev *shm = &ctx->shmTbl->cdev[st->cdevId];
	unsigned char caEemi = pcpHdr[0];
	unsigned char kxLabel = pcpHdr[1];
	const unsigned char *nc = pcpHdr + 2;
	unsigned char eemi = caEemi & 0x0Fu;
	uint32_t errBits = 0;
	int keyStatus = 0;
	void *keyPtr = NULL;
	void *ivPtr = NULL;

	if (st->expired != shm->expired) {
		if (st->expired != 0) {
			swKmResetKx(st->keyPool, shm->kx);
			st->kxLabel = shm->kxLabel;
			st->expired = 0;
		} else {
			st->expired = 1;
			st->kxLabel = 0;
			swKmResetKx(st->keyPool, NULL);
		}
	}

	switch (eemi) {
	case 0:
		if (contentLen > 0x08000000u)
			errBits = 0x10000u;
		break;
	case 2:
	case 4:
	case 6:
	case 8:
	case 10:
	case 12:
		if ((caEemi & 0x10u) != 0)
			errBits = 0x4000u;
		else if (st->expired != 0)
			errBits = 0x40000u;
		else if (kxLabel != st->kxLabel)
			errBits = 0x8000u;
		else if (contentLen > 0x08000000u)
			errBits = 0x10000u;
		break;
	default:
		errBits = 0x2000u;
		break;
	}

	if (errBits != 0) {
		eemi = 0;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: set_error: ERROR, stream_id=%d, err=%08x\n", sid, errBits);
		swSetStreamStatus(ctx->swInfo, sid, errBits);
		if ((g_swWgnLogMask & 1u) != 0) {
			swMwTrace("sw: pcp_detect: ERROR, cannot decrypto PCP. cause=0x%x ca_e_emi=0x%x kx_label=0x%x nc=%02x%02x....%02x%02x cl=0x%x\n",
				  errBits, caEemi, kxLabel, nc[0], nc[1], nc[6], nc[7], contentLen);
		}
	} else {
		if ((g_swWgnLogMask & 0x100u) != 0)
			swMwTrace("sw: pcp_detect: %d E-EMI=0x%x\n", sid, eemi);
		keyStatus = swKmGetThisKey(st->keyPool, eemi, nc, &keyPtr, &ivPtr);
		if (keyStatus == 5 &&
		    ((st->ncInitMode != 1 && eemi != 0) ||
		     (st->ncInitMode == 1 && memcmp(st->initNc, nc, 8) != 0))) {
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: set_status: stream_id=%d, sts=%08x\n", sid, 0x200000u);
			swSetStreamStatus(ctx->swInfo, sid, 0x200000u);
		}
	}

	if (eemi != 0) {
		shm->streamRef = 1;
		if (keyStatus == 3) {
			if ((g_swWgnLogMask & 1u) != 0)
				swMwTrace("sw: set_error: ERROR, stream_id=%d, err=%08x\n", sid, 0x100000u);
			swSetStreamStatus(ctx->swInfo, sid, 0x100000u);
		} else if (keyStatus == 4 && st->ncInitMode != 1) {
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: set_status: stream_id=%d, sts=%08x\n", sid, 0x200000u);
			swSetStreamStatus(ctx->swInfo, sid, 0x200000u);
		}
		if (contentLen != 0)
			swSendKeyChange(ctx->swInfo, sid, contentLen, keyPtr, ivPtr, pcpHdr);
	} else if (contentLen != 0) {
		swSendKeyChange(ctx->swInfo, sid, contentLen, NULL, NULL, pcpHdr);
	}

	if (st->cognizant == 0)
		swSetCciBasic(ctx->swInfo, sid, 0xFFu, eemi);
}

int swCmdGenSnkCkc(struct SwWgnCtx *ctx, unsigned char *arg)
{
	unsigned char sid = arg[0];
	unsigned char kx[12];
	unsigned char mac[20];

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GEN_SNK_CKC: stream_id=%d\n", sid);
	if (sid != 0) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GEN_SNK_CKC: ERROR, invalid stream_id\n");
		arg[1] = 2;
		return 0;
	}
	swKmGetKx(ctx->strmTbl[0].keyPool, kx);
	swKmGetCurrentNc(ctx->strmTbl[0].keyPool, arg + 12);
	swComputeCkcMac(kx, arg + 12, arg + 4, mac);
	memcpy(arg + 20, mac, 10);
	memcpy(kx, mac, 12);
	memset(mac, 0, sizeof(mac));
	arg[1] = 0;
	return 0;
}

int swCmdChkSnkCkc(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSnkCdev *cdev;
	unsigned char mac[20];

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: CHK_SNK_CKC: cdev_id=%d\n", arg[0]);
	cdev = swSnkGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[1] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: CHK_SNK_CKC: ERROR, invalid cdev_id\n");
		return 0;
	}
	swComputeCkcMac(cdev->shm->kx, arg + 12, arg + 4, mac);
	arg[1] = (memcmp(mac + 10, arg + 20, 10) != 0) ? 1u : 0u;
	memset(mac, 0, sizeof(mac));
	return 0;
}

