/*
 * sw_wgn_param.c: common key lifetime, random numbers, parameter load/save.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

static int64_t swGetSecureTime(int64_t *outTime)
{
	int64_t now = swDepGetSecureTimeSec();

	*outTime = now;
	return now;
}

static int64_t swElapsedSec(int64_t nowSec, int64_t baseSec)
{
	return swDepElapsedSec(nowSec, baseSec);
}

static uint32_t swCommonKeyRemainSec(const void *startTimePtr)
{
	uint64_t validPeriod;
	int64_t nowSec;
	int64_t startSec;
	uint64_t elapsed;

	memcpy(&startSec, startTimePtr, sizeof(startSec));
	validPeriod = SwMwKeyBinGetDeviceId();
	swGetSecureTime(&nowSec);
	nowSec += SwMwKeyBinGetSeed();
	elapsed = swElapsedSec(nowSec, startSec);
	if (elapsed >= validPeriod)
		return 0u;
	return (uint32_t)(validPeriod - elapsed);
}

int swWgnIsCommonKeyExpired(struct SwWgnCtx *ctx)
{
	return ctx->shmTbl->commonKeyExpired;
}

int swWgnCheckCommonKeyExpired(struct SwWgnCtx *ctx)
{
	struct SwNvpTable *nvp = ctx->shmNvp;
	struct SwShmTable *tbl = ctx->shmTbl;

	if ((nvp->commonKeyFlags & 1u) == 0)
		return 0;
	if (ctx->isPrimary != 0 && tbl->commonKeyExpired == 0) {
		uint32_t remain = swCommonKeyRemainSec(&nvp->startTime);

		if (remain < 60u) {
			tbl->commonKeyExpired = 1;
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: commonkey is expired: remain time=%d(s)\n", (int)remain);
		}
	}
	return tbl->commonKeyExpired;
}

void swWgnGenRandom20(struct SwWgnCtx *ctx, unsigned char *out20)
{
	swDepMutexLockRaw(&ctx->randMutex);
	swDepGetRandom(ctx->prngXkey, out20);
	swDepMutexUnlockRaw(&ctx->randMutex);
}

static int swLoadParamA(struct SwWgnCtx *ctx, unsigned char *buf, uint32_t len)
{
	struct SwNvpTable *nvp = ctx->shmNvp;
	struct SwShmTable *tbl = ctx->shmTbl;
	uint16_t blkType;
	uint16_t blkLen;
	uint32_t remain;
	unsigned char *cur;
	unsigned char aesKey[20];
	unsigned char hmacKey[20];
	unsigned char randBuf[20];

	memset(hmacKey, 0, sizeof(hmacKey));

	memcpy(&blkLen, buf + 2, sizeof(blkLen));
	if (blkLen < 0x20u) {
		swMwTrace("sw: loadParamA: ERROR, invalid block length %d\n", blkLen);
		return 2;
	}
	if (len < (uint32_t)blkLen + 4u) {
		swMwTrace("sw: loadParamA: ERROR, invalid param length %d\n", blkLen);
		return 2;
	}
	remain = len - blkLen - 4u;
	cur = buf + blkLen + 4u;

	memcpy(nvp->keyId, buf + 4, 16);
	SwMwReadKeyBinExtra(buf + 4, 16, aesKey, 16);
	memcpy(&tbl->ownerId, buf + 20, sizeof(tbl->ownerId));
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: loadParamA ownerid 0x%04x\n", tbl->ownerId);

	memcpy(&nvp->version, buf + 22, sizeof(nvp->version));
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: loadParamA: version 0x%04x\n", nvp->version);
	if (nvp->version > 0u) {
		swMwTrace("sw: loadParamA: ERROR, f/w version is old %04x\n", 0);
		return 2;
	}
	if (nvp->version != 0u) {
		uint16_t zeroVer = 0;

		swMwTrace("sw: loadParamA: new version=%04x\n", 0);
		memcpy(buf + 22, &zeroVer, sizeof(zeroVer));
		swDepHmacSha1(buf + 4, 20, hmacKey, 20, buf + 24, 12);
	}
	memcpy(nvp->meta, buf + 24, 12);

	memcpy(&blkType, cur, sizeof(blkType));
	memcpy(&blkLen, cur + 2, sizeof(blkLen));
	if (remain < (uint32_t)blkLen + 4u) {
		swMwTrace("sw: loadParamA: ERROR, invalid param length %d\n", blkLen);
		return 2;
	}
	remain -= blkLen + 4u;

	if (blkType == 0x0701u) {
		if (blkLen < 0x30u) {
			swMwTrace("sw: loadParamA: ERROR, invalid block length %d\n", blkLen);
			return 2;
		}
	} else if (blkType == 0x0702u) {
		uint32_t remainSec;

		if (blkLen < 0x38u) {
			swMwTrace("sw: loadParamA: ERROR, invalid block length %d\n", blkLen);
			return 2;
		}
		nvp->commonKeyFlags = cur[36];
		memcpy(&nvp->keyPeriod, cur + 37, sizeof(nvp->keyPeriod));
		if (cur[39] == 0) {
			int64_t nowSec;

			cur[39] = 1;
			swGetSecureTime(&nowSec);
			memcpy(cur + 40, &nowSec, sizeof(nowSec));
			swDepHmacSha1(cur + 4, 44, hmacKey, 20, cur + 48, 12);
		}
		memcpy(&nvp->startTime, cur + 40, sizeof(nvp->startTime));
		remainSec = swCommonKeyRemainSec(&nvp->startTime);
		if (remainSec < 60u) {
			swMwTrace("sw: loadParamA: ERROR, key expired. remain time=%d(s)\n", (int)remainSec);
			return 27;
		}
	} else {
		swMwTrace("sw: loadParamA: ERROR, invalid param type %04x\n", blkType);
		return 2;
	}
	memcpy(nvp->privKeyEnc, cur + 4, 32);

	cur += blkLen + 4u;
	memcpy(&blkLen, cur + 2, sizeof(blkLen));
	if (blkLen < 0x58u) {
		swMwTrace("sw: loadParamA: ERROR, invalid cert length %d\n", blkLen);
		return 2;
	}
	if (remain < (uint32_t)blkLen + 4u) {
		swMwTrace("sw: loadParamA: ERROR, invalid param length %d\n", blkLen);
		return 2;
	}
	remain -= blkLen + 4u;
	nvp->certLen = blkLen;
	memcpy(nvp->cert, cur + 4, blkLen);
	if ((g_swWgnLogMask & 4u) != 0)
		swWgnDumpHex("loadParamA: dev cert\n", nvp->cert, blkLen);

	cur += blkLen + 4u;
	memcpy(&blkType, cur, sizeof(blkType));
	memcpy(&blkLen, cur + 2, sizeof(blkLen));
	if (remain < (uint32_t)blkLen + 4u) {
		swMwTrace("sw: loadParamA: ERROR, invalid param length %d\n", blkLen);
		return 2;
	}

	if (blkType == 0x0704u) {
		if (blkLen < 0x2Cu) {
			swMwTrace("sw: loadParamA: ERROR, invalid block length %d\n", blkLen);
			return 2;
		}
		SwMwReadKeyBinExtra(nvp->keyId, 16, aesKey, 16);
		swDepAes128Ecb(cur + 4, 32, ctx->prngXkey, 32, aesKey, 1);
		memset(ctx->prngTail, 0, sizeof(ctx->prngTail));
		swWgnGenRandom20(ctx, randBuf);
		memcpy(tbl->prngSeed, ctx->prngXkey, sizeof(ctx->prngXkey));
		swDepAes128Ecb(ctx->prngXkey, 32, cur + 4, 32, aesKey, 0);
		swDepHmacSha1(cur + 4, 32, hmacKey, 20, cur + 36, 12);
		memcpy(aesKey, randBuf, sizeof(aesKey));
	} else if (blkType == 0x0705u) {
		if (blkLen < 0x34u) {
			swMwTrace("sw: loadParamA: ERROR, invalid block length %d\n", blkLen);
			return 2;
		}
		SwMwReadKeyBinExtra(nvp->keyId, 16, aesKey, 16);
		swDepAes128Ecb(cur + 12, 32, ctx->prngXkey, 32, aesKey, 1);
		memset(ctx->prngTail, 0, sizeof(ctx->prngTail));
		swWgnGenRandom20(ctx, randBuf);
		if (cur[4] == 0) {
			cur[4] = 1;
			if (swGetDeviceIduWrap(ctx, randBuf) < 0) {
				swMwTrace("sw: loadParamA: ERROR, get_idu\n");
				memcpy(aesKey, randBuf, sizeof(aesKey));
				return 2;
			}
			memcpy(cur + 7, randBuf, 5);
		}
		memcpy(nvp->idu, cur + 7, 5);
		memcpy(tbl->prngSeed, ctx->prngXkey, sizeof(ctx->prngXkey));
		swDepAes128Ecb(ctx->prngXkey, 32, cur + 12, 32, aesKey, 0);
		swDepHmacSha1(cur + 4, 40, hmacKey, 20, cur + 44, 12);
		memcpy(aesKey, randBuf, sizeof(aesKey));
	} else {
		swMwTrace("sw: loadParamA: ERROR, invalid param type %04x\n", blkType);
		return 2;
	}
	return 0;
}

static int swLoadParamB(struct SwWgnCtx *ctx, unsigned char *buf, uint32_t len)
{
	struct SwNvpTable *nvp = ctx->shmNvp;
	struct SwShmTable *tbl = ctx->shmTbl;
	uint16_t blkLen;
	uint32_t remain;
	unsigned char *cur;
	unsigned char aesKey[20];
	unsigned char randBuf[20];

	memcpy(&blkLen, buf + 2, sizeof(blkLen));
	if (blkLen < 0x40u) {
		swMwTrace("sw: loadParamB: ERROR, invalid block length %d\n", blkLen);
		return 2;
	}
	if (len < (uint32_t)blkLen + 4u) {
		swMwTrace("sw: loadParamB: ERROR, invalid param length %d\n", blkLen);
		return 2;
	}
	remain = len - blkLen - 4u;
	cur = buf + blkLen + 4u;

	SwMwReadKeyBinExtra(nvp->keyId, 16, aesKey, 16);
	if (buf[52] > 34u) {
		swMwTrace("sw: loadParamB: ERROR, sink limit=%d\n", buf[52]);
		return 2;
	}
	nvp->sinkLimit = buf[52];
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: loadParamB: sink_limit %d\n", nvp->sinkLimit);

	swWgnGenRandom20(ctx, randBuf);
	nvp->kxLabel = (buf[54] != 0) ? buf[55] : randBuf[10];
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: loadParamB: kx_label %02x\n", nvp->kxLabel);

	swDepAes128Ecb(buf + 4, 48, nvp->dtlaPubKey, 48, aesKey, 1);
	memcpy(aesKey, randBuf, sizeof(aesKey));

	if (swDepEccEcdsaVerify(nvp->cert, nvp->certLen - 40u,
				nvp->cert + nvp->certLen - 40u, nvp->dtlaPubKey) != 0) {
		swMwTrace("sw: loadParamB: ERROR, verify dev cert\n");
		return 2;
	}
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: loadParamB: verify dev cert ok\n");

	memcpy(&blkLen, cur + 2, sizeof(blkLen));
	if (remain < (uint32_t)blkLen + 4u) {
		swMwTrace("sw: loadParamB: ERROR, invalid param length %d\n", blkLen);
		return 2;
	}
	if (blkLen > SW_MAX_SRM_SIZE ||
	    (blkLen != 0 && swVerifySrmSignature(cur + 4, blkLen, nvp->dtlaPubKey) != 0)) {
		swMwTrace("sw: loadParamB: ERROR, srm (size=%d)\n", blkLen);
		return 2;
	}

	tbl->srmSize = blkLen;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: loadParamB: srm ok (size=%d)\n", blkLen);
	if (blkLen != 0) {
		memcpy(tbl->srm, cur + 4, blkLen);
		if ((g_swWgnLogMask & 4u) != 0)
			swWgnDumpHex("", tbl->srm, blkLen);
	}
	return 0;
}

int swCmdLoadWgnParam(struct SwWgnCtx *ctx, unsigned char *buf, uint32_t len)
{
	struct SwShmTable *tbl = ctx->shmTbl;
	uint32_t headerWord;
	uint16_t type;
	int ret;

	if (len == 0) {
		swMwTrace("sw: lod_wgn_parm: command buffer length is 0\n");
		return 2;
	}
	memcpy(&headerWord, buf, sizeof(headerWord));
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: LOD_WGN_PARAM: type=%d buff=%d\n", (int)headerWord, (int)len);

	type = (uint16_t)headerWord;
	if (type == 0x0700u) {
		if (tbl->paramState != 0) {
			swMwTrace("sw: loadParamA: ERROR, invalid status\n");
			return 1;
		}
		ret = swLoadParamA(ctx, buf, len);
		if (ret == 0)
			tbl->paramState = 2;
		return ret;
	}
	if (type == 0x0800u) {
		if (tbl->paramState != 2) {
			swMwTrace("sw: loadParamB: ERROR, invalid status\n");
			return 1;
		}
		ret = swLoadParamB(ctx, buf, len);
		if (ret == 0) {
			tbl->paramState = 4;
			swWgnStartTimer(ctx);
		}
		return ret;
	}

	swMwTrace("sw: loadParam: ERROR, unknown parameter type\n");
	return 2;
}

int swCmdSaveWgnParam(struct SwWgnCtx *ctx, unsigned char *buf, uint32_t len)
{
	struct SwNvpTable *nvp = ctx->shmNvp;
	struct SwShmTable *tbl = ctx->shmTbl;
	uint32_t saveType;
	uint16_t tag;
	uint16_t fieldLen;
	uint32_t srmLen;
	uint32_t totalLen;
	unsigned char aesKey[20];
	unsigned char hmacKey[20];

	memset(hmacKey, 0, sizeof(hmacKey));
	memcpy(&saveType, buf, sizeof(saveType));
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: SAV_WGN_PARAM: type=%d buff=%d\n", (int)saveType, (int)len);

	if (saveType != 8u)
		return 2;
	if (len < 0x850u) {
		swMwTrace("sw: SAV_PARAMB: insufficient buffer\n");
		return 1;
	}

	SwMwReadKeyBinExtra(nvp->keyId, 16, aesKey, 16);
	tag = 0x0800u;
	fieldLen = 64u;
	memcpy(buf + 8, &tag, sizeof(tag));
	memcpy(buf + 10, &fieldLen, sizeof(fieldLen));
	swDepAes128Ecb(nvp->dtlaPubKey, 48, buf + 12, 48, aesKey, 0);
	memcpy(aesKey, ctx->prngXkey, sizeof(aesKey));
	buf[60] = nvp->sinkLimit;
	buf[61] = 0;
	buf[62] = 1;
	buf[63] = nvp->kxLabel;
	swDepHmacSha1(buf + 12, 52, hmacKey, 20, buf + 64, 12);

	tag = 0x0801u;
	memcpy(buf + 76, &tag, sizeof(tag));
	swDepMutexLock(&ctx->semSrm);
	srmLen = tbl->srmSize;
	if (srmLen != 0) {
		if (srmLen > SW_MAX_SRM_SIZE)
			srmLen = 0;
		else
			memcpy(buf + 80, tbl->srm, srmLen);
	}
	swDepMutexUnlock(&ctx->semSrm);
	fieldLen = (uint16_t)srmLen;
	memcpy(buf + 78, &fieldLen, sizeof(fieldLen));
	totalLen = srmLen + 72u;
	memcpy(buf + 4, &totalLen, sizeof(totalLen));
	return 0;
}

int swCmdGetCommonKeyInfo(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwNvpTable *nvp = ctx->shmNvp;

	arg[2] = 0;
	arg[4] = nvp->commonKeyFlags;
	if ((nvp->commonKeyFlags & 1u) != 0) {
		uint32_t remain = swCommonKeyRemainSec(&nvp->startTime);

		memcpy(arg + 8, nvp->idu, 5);
		memcpy(arg + 16, &remain, sizeof(remain));
		if (remain < 60u) {
			arg[2] = 27;
			ctx->shmTbl->commonKeyExpired = 1;
		}
		if ((g_swWgnLogMask & 4u) != 0) {
			swMwTrace("sw: GET_COMMONKEY_INFO: %d flags=%02x idu=%02x%02x%02x%02x%02x remain_time=%d\n",
				  arg[2], arg[4], arg[8], arg[9], arg[10], arg[11], arg[12], (int)remain);
		}
	} else {
		memset(arg + 8, 0, 5);
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: GET_COMMONKEY_INFO: flags=%02x\n", arg[4]);
	}
	return 0;
}

void swNvpClear(struct SwNvpTable *nvp)
{
	memset(nvp, 0, sizeof(*nvp));
}

