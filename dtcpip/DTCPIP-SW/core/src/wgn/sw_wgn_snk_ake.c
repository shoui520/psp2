/*
 * sw_wgn_snk_ake.c: sink AKE commands.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

int swCmdGenSnkKauth(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSnkCdev *cdev;
	unsigned char sharedX[40];

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GEN_SNK_KAUTH: cdev_id=%d ake_id=%d\n", arg[0], arg[1]);
	cdev = swSnkGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: snk_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	if (cdev->akeState == 0) {
		arg[2] = 15;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GEN_SNK_KAUTH: ERROR, ake-stat is invalid\n");
		return 0;
	}
	if (cdev->akeId != arg[1]) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GEN_SNK_KAUTH: ERROR, ake_id is not in agreement. cdev->ake_id=%d\n", cdev->akeId);
		return 0;
	}
	if (swDepEccEcdhPhase2(sharedX, arg + 4, arg + 24) != 0) {
		arg[2] = 1;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: gen_ecdh_parm: ERROR, creating of a ec-dh-phase2 failed.\n");
		return 0;
	}
	memcpy(cdev->kauth, sharedX + 8, 12);
	arg[2] = 0;
	return 0;
}

int swCmdSttSnkAke(struct SwWgnCtx *ctx, unsigned char *arg)
{
	unsigned char cdevId = arg[0];
	struct SwSnkCdev *cdev;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: STT_SNK_AKE: cdev_id=%d\n", cdevId);
	cdev = swSnkGetCdev(ctx, cdevId);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: snk_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	if (cdev->akeState != 0) {
		arg[2] = 14;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: ake stat: ERROR, already other ake-process started.\n");
		return 0;
	}
	cdev->akeState = 1;
	if (cdev->isMove != 0)
		cdev->akeId = cdevId;
	else
		cdev->akeId = ++ctx->snkAkeSeq;
	arg[1] = cdev->akeId;
	arg[2] = 0;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: STT_SNK_AKE: success ake_id=%d\n", arg[1]);
	return 0;
}

int swCmdFinSnkAke(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSnkCdev *cdev;
	unsigned char doubleKauth[24];
	unsigned char digest[20];
	const unsigned char *mask;
	int i;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: FIN_SNK_AKE: cdev_id=%d ake_id=%d\n", arg[0], arg[1]);
	cdev = swSnkGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: snk_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	if (cdev->akeState == 0) {
		arg[2] = 15;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: FIN_SNK_AKE: ERROR, ake-stat is invalid\n");
		return 0;
	}
	if (cdev->akeId != arg[1]) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: FIN_SNK_AKE: ERROR, ake_id is not in agreement. cdev->ake_id=%d\n", cdev->akeId);
		return 0;
	}
	if (cdev->isMove != 0) {
		memcpy(doubleKauth, cdev->kauth, 12);
		memcpy(doubleKauth + 12, cdev->kauth, 12);
		swDepSha1Digest(doubleKauth, 24, digest);
		memset(doubleKauth, 0, sizeof(doubleKauth));
		mask = digest + 8;
	} else {
		mask = cdev->kauth;
	}
	swDepMutexLock(&ctx->semCdev);
	for (i = 0; i < 12; i++)
		cdev->shm->kx[i] = cdev->ksx[i] ^ mask[i];
	cdev->shm->kxLabel = cdev->kxLabel;
	cdev->shm->cipherAlgo = 1;
	cdev->shm->lifetime = 119;
	cdev->shm->expired = 0;
	cdev->shm->alarm = 0;
	cdev->akeState = 0;
	swDepMutexUnlock(&ctx->semCdev);
	arg[2] = 0;
	return 0;
}

int swCmdCclSnkAke(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSnkCdev *cdev;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: CCL_SNK_AKE: cdev_id=%d ake_id=%d\n", arg[0], arg[1]);
	cdev = swSnkGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: snk_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	if (cdev->akeState == 0) {
		arg[2] = 15;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: CCL_SNK_AKE: ERROR, ake-stat is invalid\n");
		return 0;
	}
	if (cdev->akeId != arg[1]) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: CCL_SNK_AKE: ERROR, ake_id is not in agreement. cdev->ake_id=%d\n", cdev->akeId);
		return 0;
	}
	cdev->akeState = 0;
	arg[2] = 0;
	return 0;
}

int swCmdSetSnkKsx(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSnkCdev *cdev;

	if ((g_swWgnLogMask & 4u) != 0) {
		swMwTrace("sw: SET_SNK_KSX: cdev_id=%d ake_id=%d cipher_algo=0x%x kx_label=0x%x\n",
			  arg[0], arg[1], arg[17], arg[16]);
	}
	cdev = swSnkGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: snk_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	if (cdev->akeState == 0) {
		arg[2] = 15;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: SET_SNK_KSX: ERROR, ake-stat is invalid\n");
		return 0;
	}
	if (cdev->akeId != arg[1]) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: SET_SNK_KSX: ERROR, ake_id is not in agreement. cdev->ake_id=%d\n", cdev->akeId);
		return 0;
	}
	memcpy(cdev->ksx, arg + 4, 12);
	cdev->kxLabel = arg[16];
	arg[2] = 0;
	return 0;
}

int swCmdChkSnkKx(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSnkCdev *cdev;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: CHK_SNK_KX: cdev_id=%d kx_label=0x%x\n", arg[0], arg[4]);
	cdev = swSnkGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: snk_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	if (cdev->shm->kxLabel == arg[4] && cdev->shm->expired == 0) {
		arg[2] = 0;
		return 0;
	}
	arg[2] = 2;
	if ((g_swWgnLogMask & 1u) != 0)
		swMwTrace("sw: CHK_SNK_KX: ERROR, kx_label(0x%x) is different or kx expired\n", cdev->shm->kxLabel);
	return 0;
}

int swCmdChkSnkAuth(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSnkCdev *cdev;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: CHK_SNK_AUTH: cdev_id=%d\n", arg[0]);
	cdev = swSnkGetCdev(ctx, arg[0]);
	if (cdev == NULL) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: snk_get_cdev: ERROR, invalid cdev_id\n");
		return 0;
	}
	if (cdev->shm->expired != 0) {
		arg[2] = 1;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: CHK_SNK_AUTH: ERROR, ake-process is not ended.\n");
	} else {
		arg[2] = 0;
	}
	return 0;
}

int swCmdGetSnkKxLifetime(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSnkCdev *cdev = swSnkGetCdev(ctx, arg[0]);

	if (cdev != NULL) {
		arg[2] = cdev->shm->lifetime;
		arg[1] = 0;
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: GET_SNK_KXLIFETIME: cdev_id=%d, kx_lifetime=%d\n", arg[0], arg[2]);
	} else {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GET_SNK_KXLIFETIME: ERROR, invalid cdev_id=%d\n", arg[0]);
		arg[1] = 2;
	}
	return 0;
}

