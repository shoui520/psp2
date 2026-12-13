/*
 * sw_wgn_src_ake.c: source AKE commands and Kxm labels.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

int swCmdGenSrcKauth(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSrcSinkEntry *sink;
	unsigned char sharedX[40];

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GEN_SRC_KAUTH: cdev_id=%d ake_id=%d\n", arg[0], arg[1]);
	sink = swSrcGetSink(ctx, arg[1]);
	if (sink == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GEN_SRC_KAUTH: ERROR, ake_id is not in agreement\n");
		return 0;
	}
	if (swSrcGetCdev(ctx, arg[0]) == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: src_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	if (swDepEccEcdhPhase2(sharedX, arg + 4, arg + 24) != 0) {
		arg[2] = 1;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: gen_ecdh_parm: ERROR, creating of a ec-dh-phase2 failed.\n");
		return 0;
	}
	memcpy(sink->kauth, sharedX + 8, 12);
	sink->state = 1;
	arg[2] = 0;
	return 0;
}

int swCmdSttSrcAke(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSrcCdev *cdev;
	struct SwSrcSinkEntry *sink;

	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: STT_SRC_AKE: cdev_id=%d ap=%d ", arg[0], arg[9]);
		swWgnDumpHex(" device_id ", arg + 4, 5);
	}
	cdev = swSrcGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: src_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	if (cdev->isMove != 0 && cdev->shm->expired != 0) {
		arg[2] = 19;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: src_get_cdev: ERROR, kxm is expired\n");
		return 0;
	}
	if (arg[9] == 0) {
		struct SwListNode *node;

		for (node = ctx->srcSinkUsedList.next; node != &ctx->srcSinkUsedList; node = node->next) {
			struct SwSrcSinkEntry *existing = (struct SwSrcSinkEntry *)node;

			if (existing->isAp == 0 && memcmp(existing->deviceId, arg + 4, 5) == 0) {
				arg[1] = existing->akeId;
				arg[2] = 0;
				return 0;
			}
		}
	}

	sink = swSrcAllocSink(ctx);
	if (sink == NULL) {
		arg[2] = 10;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: STT_SRC_AKE: ERROR, sink limitation\n");
		return 0;
	}
	if (arg[9] != 0)
		sink->isAp = 1;
	else
		memcpy(sink->deviceId, arg + 4, 5);
	sink->state = 0;
	swSrcAttachSink(ctx, cdev, sink);
	arg[1] = sink->akeId;
	arg[2] = 0;
	return 0;
}

int swCmdFinSrcAke(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSrcCdev *cdev;
	struct SwSrcSinkEntry *sink;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: FIN_SRC_AKE: cdev_id=%d ake_id=%d\n", arg[0], arg[1]);
	cdev = swSrcGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: src_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	sink = swSrcGetSink(ctx, arg[1]);
	if (sink == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: FIN_SRC_AKE: ERROR, ake_id is not in agreement\n");
		return 0;
	}
	sink->state = 2;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: FIN_SRC_AKE: snk_cnt=%d\n", cdev->sinkCount);
	arg[2] = 0;
	return 0;
}

int swCmdCclSrcAke(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSrcCdev *cdev;
	struct SwSrcSinkEntry *sink;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: CCL_SRC_AKE: cdev_id=%d ake_id=%d\n", arg[0], arg[1]);
	cdev = swSrcGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: src_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	sink = swSrcGetSink(ctx, arg[1]);
	if (sink == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: CCL_SRC_AKE: ERROR, ake_id is not in agreement\n");
		return 0;
	}
	if (sink->state == 2) {
		arg[2] = 1;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: ake stat: ERROR, already ake-process finished.\n");
		return 0;
	}
	swDepMutexLockRaw(&ctx->srcMutex);
	swSrcFreeSinkLocked(ctx, sink);
	swDepMutexUnlockRaw(&ctx->srcMutex);
	cdev->sinkCount--;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: CCL_SRC_AKE: snk_cnt=%d\n", cdev->sinkCount);
	arg[2] = 0;
	return 0;
}

int swCmdGetSrcKsx(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSrcSinkEntry *sink;
	struct SwSrcCdev *cdev;
	unsigned char doubleKauth[24];
	unsigned char digest[20];
	const unsigned char *mask;
	int i;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GET_SRC_KSX: cdev_id=%d ake_id=%d\n", arg[0], arg[1]);
	sink = swSrcGetSink(ctx, arg[1]);
	if (sink == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GET_SRC_KSX: ERROR, ake_id is not in agreement\n");
		return 0;
	}
	cdev = swSrcGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: src_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	if (sink->state == 0) {
		arg[2] = 15;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: src_get_cdev: ERROR, no kauth exist\n");
		return 0;
	}
	if (cdev->isMove != 0) {
		memcpy(doubleKauth, sink->kauth, 12);
		memcpy(doubleKauth + 12, sink->kauth, 12);
		swDepSha1Digest(doubleKauth, 24, digest);
		memset(doubleKauth, 0, sizeof(doubleKauth));
		mask = digest + 8;
	} else {
		mask = sink->kauth;
	}
	for (i = 0; i < 12; i++)
		arg[4 + i] = cdev->shm->kx[i] ^ mask[i];
	arg[16] = cdev->shm->kxLabel;
	arg[17] = cdev->shm->cipherAlgo;
	arg[2] = 0;
	if ((g_swWgnLogMask & 4u) != 0)
		swWgnDumpHex("GET_SRC_KSX: ksx ", arg + 4, 12);
	return 0;
}

int swCmdGetCkrParm(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSrcCdev *cdev;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GET_CKR_PARM: cdev_id=%d ake_id=%d\n", arg[0], arg[1]);
	cdev = swSrcGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: src_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	arg[12] = cdev->shm->kxLabel;
	arg[13] = cdev->shm->cipherAlgo;
	arg[14] = 0;
	memset(arg + 4, 0, 8);
	arg[2] = 0;
	return 0;
}

int swCmdResKxmLabel(struct SwWgnCtx *ctx, unsigned char *arg)
{
	uint32_t count;
	uint32_t i;

	memcpy(&count, arg + 4, sizeof(count));
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: RES_KXM_LABEL: num=%d\n", (int)count);
	if (count > 256u) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: RES_KXM_LABEL: ERROR, label_num=%d\n", (int)count);
		arg[2] = 2;
		return 0;
	}
	for (i = 0; i < count; i++) {
		unsigned char label = arg[8 + i];

		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: RES_KXM_LABEL: label=%d\n", label);
		ctx->kxmLabels[label] = 1;
	}
	arg[2] = 0;
	return 0;
}

static int swFreeKxmLabel(unsigned char *table, unsigned char label)
{
	if ((table[label] & 2u) != 0)
		return -1;
	table[label] = 0;
	return 0;
}

int swCmdDelKxmLabel(struct SwWgnCtx *ctx, unsigned char *arg)
{
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: DEL_KXM_LABEL: label=%d\n", arg[4]);
	if (swFreeKxmLabel(ctx->kxmLabels, arg[4]) != 0) {
		arg[2] = 25;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: DEL_KXM_LABEL: ERROR, kxm label is still used\n");
		return 0;
	}
	arg[2] = 0;
	return 0;
}

