/*
 * sw_wgn_crypto.c: certificate, SRM, ECC and hash commands; semaphores and shared memory.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "sw_wgn_inline.h"

static int swRoutineChkRevoked(const unsigned char *srm, uint32_t srmSize,
			       unsigned char devHi, uint32_t devLo);
static void swComputeRttHash(const unsigned char kauth[12], uint16_t nBe, unsigned char outHash[20]);

/* command block shared by the Wagner commands: cdev, status, 32-bit value, payload */
struct SwWgnCmdPbuf {
	uint8_t cdevId;		/* +0x00 */
	uint8_t param;		/* +0x01 */
	uint8_t status;		/* +0x02 */
	uint8_t reserved;	/* +0x03 */
	uint32_t value;		/* +0x04 */
	unsigned char data[];	/* +0x08 */
} __attribute__((packed));

/* DTCP 160-bit prime-field ECC parameters */
static const struct SwEccCurveTable g_swEccCurveTable = {
	0,
	{
		0x94, 0xa8, 0xe1, 0x6a, 0xad, 0x4f, 0x50, 0xef, 0xe2, 0x9b,
		0x9d, 0x5c, 0x0c, 0x0b, 0x6d, 0x48, 0x1b, 0x27, 0xde, 0x53,
		0x00, 0x00, 0x00, 0x00,
	},
	{
		0x94, 0xa8, 0xe1, 0x6a, 0xad, 0x4f, 0x50, 0xef, 0xe2, 0x9b,
		0x9d, 0x5c, 0x0c, 0x0b, 0x6d, 0x48, 0x1b, 0x27, 0xde, 0x50,
		0x00, 0x00, 0x00, 0x00,
	},
	{
		0x4f, 0xd9, 0x18, 0xe5, 0xb0, 0xc4, 0x51, 0x3f, 0xa3, 0xef,
		0x30, 0x33, 0xfe, 0x08, 0xf0, 0x7c, 0x3b, 0x08, 0xc7, 0x6d,
		0x00, 0x00, 0x00, 0x00,
	},
	{
		0x02, 0x27, 0x8c, 0x8a, 0xd2, 0x47, 0xa4, 0x6b, 0x5c, 0x53,
		0xde, 0x4c, 0xc9, 0xa0, 0x07, 0x24, 0x88, 0xf0, 0x28, 0xa3,
		0x00, 0x00, 0x00, 0x00,
	},
	{
		0x78, 0x66, 0x89, 0x13, 0xde, 0xab, 0x22, 0x75, 0x9e, 0x58,
		0x7e, 0xb3, 0x93, 0xd7, 0xda, 0x46, 0xce, 0x24, 0xb1, 0x96,
		0x00, 0x00, 0x00, 0x00,
	},
	{
		0x4d, 0x2b, 0xa9, 0x96, 0xa7, 0xe3, 0xd9, 0xaf, 0x4d, 0x26,
		0x6a, 0xfe, 0x00, 0x44, 0x3b, 0x95, 0xd6, 0x87, 0x06, 0x06,
		0x00, 0x00, 0x00, 0x00,
	},
};

#define readBe16(p) ((uint16_t)(((uint16_t)(p)[0] << 8) | (p)[1]))

/* GET_CERT command handler */
int swCmdGetCert(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwNvpTable *nvp = ctx->shmNvp;

	memcpy(((struct SwWgnCmdPbuf *)arg)->data, nvp->cert, nvp->certLen);
	((struct SwWgnCmdPbuf *)arg)->value = nvp->certLen;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GET_CERT: cdev_id=%d cert_size=%d\n", arg[0], nvp->certLen);
	arg[2] = 0;
	if (swWgnIsCommonKeyExpired(ctx) != 0)
		arg[2] = 27;
	return 0;
}

/* GET_SRM command handler */
int swCmdGetSrm(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwShmTable *tbl = ctx->shmTbl;
	uint32_t srmSize;

	swDepMutexLock(&ctx->semSrm);
	srmSize = tbl->srmSize;
	if (srmSize != 0) {
		if (srmSize > SW_MAX_SRM_SIZE)
			srmSize = 0;
		else
			memcpy(((struct SwWgnCmdPbuf *)arg)->data, tbl->srm, srmSize);
	}
	swDepMutexUnlock(&ctx->semSrm);
	((struct SwWgnCmdPbuf *)arg)->value = srmSize;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GET_SRM: cdev_id=%d srm_size=%d\n", arg[0], srmSize);
	arg[2] = 0;
	return 0;
}

/* parse SRM CRL chain, returning total length and generation count (xsrmc) */
static int swGetXsrmc(const unsigned char *srm, uint32_t size, unsigned char *outCount)
{
	uint32_t pos = 4;
	int count = -1;

	if (size > 4u) {
		while (pos < size) {
			uint16_t crlLen = readBe16(srm + pos);

			if (crlLen < 44u) {
				if ((g_swWgnLogMask & 1u) != 0)
					swMwTrace("sw: get_xsrmc: ERROR, invalid SRM, nCRLLength < 44\n");
				break;
			}
			if (pos + crlLen > size) {
				if ((g_swWgnLogMask & 1u) != 0)
					swMwTrace("sw: get_xsrmc: ERROR, invalid SRM, nCurrentSrmLen > nSrmSize\n");
				break;
			}
			pos += crlLen;
			++count;
		}
	}
	if (count < 0)
		return -1;
	*outCount = (unsigned char)count;
	return (int)pos;
}

/* UPD_SRM command handler */
int swCmdUpdSrm(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwShmTable *tbl = ctx->shmTbl;
	unsigned char ownXsrmg = (unsigned char)(ctx->shmNvp->cert[1] >> 4);
	struct SwWgnCmdPbuf *cmd = (struct SwWgnCmdPbuf *)arg;
	unsigned char *srmData = cmd->data;
	int srmLen = (int)cmd->value;
	uint32_t maxKeep;
	uint16_t targetVer, ownVer;
	unsigned char targetCnt = 0;
	unsigned char ownCnt = 0;
	int parsedLen;
	int ownSize;
	int doUpdate = 0;
	uint32_t updateSize = 0;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: UPD_SRM: srm_size=%d\n", srmLen);

	if (ownXsrmg == 0) {
		maxKeep = 128;
	} else if (ownXsrmg == 1) {
		maxKeep = 1024;
	} else {
		arg[2] = 13;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: upd_srm: ERROR, Own [Xsrmg] is strange.(= %d)\n", ownXsrmg);
		return 0;
	}

	if (srmLen < 48 || srmLen > SW_MAX_SRM_SIZE) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: upd_srm: ERROR, The size of SRM to be updated is strange.(= %d)\n",
				  srmLen);
		return 0;
	}

	if ((g_swWgnLogMask & 4u) != 0)
		swWgnDumpHex("upd_srm:\n", srmData, (uint32_t)srmLen);

	targetVer = readBe16(srmData + 2);
	parsedLen = swGetXsrmc(srmData, (uint32_t)srmLen, &targetCnt);
	if (parsedLen == -1) {
		arg[2] = 2;
		return 0;
	}

	swDepMutexLock(&ctx->semSrm);
	ownSize = (int)tbl->srmSize;
	if (ownSize == 0) {
		ownVer = 0;
		ownCnt = 0;
	} else if (ownSize < 48) {
		swDepMutexUnlock(&ctx->semSrm);
		arg[2] = 13;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: upd_srm: ERROR, The size of own SRM is strange.(= %d)\n",
				  ownSize);
		return 0;
	} else {
		ownVer = readBe16(tbl->srm + 2);
		if (swGetXsrmc(tbl->srm, (uint32_t)ownSize, &ownCnt) == -1) {
			swDepMutexUnlock(&ctx->semSrm);
			arg[2] = 13;
			return 0;
		}
	}

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: upd_srm: TargetXsrmv %x, OwnXsrmv %x, TargetXsrmc %d, OwnXsrmc %d, OwnXsrmgInOwnCert %x\n",
			  targetVer, ownVer, targetCnt, ownCnt, ownXsrmg);

	if (targetVer > ownVer) {
		doUpdate = 1;
		updateSize = (targetCnt > ownXsrmg) ? maxKeep : (uint32_t)parsedLen;
	} else if (targetVer == ownVer && targetCnt > ownCnt && ownXsrmg != ownCnt) {
		doUpdate = 1;
		updateSize = (targetCnt > ownXsrmg) ? maxKeep : (uint32_t)parsedLen;
	}

	if (doUpdate) {
		int vfy = swVerifySrmSignature(srmData, (int)updateSize, ctx->shmNvp->dtlaPubKey);

		if (vfy != 0) {
			arg[2] = 12;
		} else {
			uint32_t clearLen = (tbl->srmSize < SW_MAX_SRM_SIZE) ?
					    tbl->srmSize : SW_MAX_SRM_SIZE;

			memset(tbl->srm, 0, clearLen);
			tbl->srmSize = 0;
			memcpy(tbl->srm, srmData, updateSize);
			tbl->srmSize = updateSize;
			arg[2] = 0;
			if ((g_swWgnLogMask & 4u) != 0)
				swMwTrace("sw: upd_srm: updated. size=%d\n", updateSize);
		}
	} else {
		arg[2] = 17;
		if ((g_swWgnLogMask & 4u) != 0)
			swMwTrace("sw: upd_srm: no update. currnet size=%d\n", tbl->srmSize);
	}
	swDepMutexUnlock(&ctx->semSrm);
	return 0;
}

/* CHK_REVOKED command handler */
int swCmdChkRevoked(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwShmTable *tbl = ctx->shmTbl;
	unsigned char devHi;
	uint32_t devLo;

	if ((g_swWgnLogMask & 4u) != 0)
		swWgnDumpHex("CHK_REVOKED: device_id ", arg + 4, 5u);
	devHi = arg[4];
	devLo = readBe32(arg + 5);
	swDepMutexLock(&ctx->semSrm);
	arg[2] = (unsigned char)swRoutineChkRevoked(tbl->srm, tbl->srmSize, devHi, devLo);
	swDepMutexUnlock(&ctx->semSrm);
	return 0;
}

/* scan SRM entries to check whether 5-byte device ID (devHi:devLo) is revoked */
static int swRoutineChkRevoked(const unsigned char *srm, uint32_t srmSize,
			       unsigned char devHi, uint32_t devLo)
{
	const unsigned char *crl;
	uint32_t totalRead = 4;
	int found = 0;
	unsigned char status = 0;

	if (srm == NULL) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: routine_chk_revoked: ERROR, The pointer of SRM data is NULL.\n");
		return 13;
	}
	if (srmSize == 0)
		return 0;
	if (srmSize < 48u) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: routine_chk_revoked: ERROR, The size of SRM is strange.(0x%x)\n",
				  srmSize);
		return 13;
	}

	crl = srm + 4;
	while (totalRead < srmSize && !found) {
		uint16_t crlLen = readBe16(crl);
		const unsigned char *p;
		uint16_t consumed = 0;
		uint16_t bodyLen;

		if (crlLen < 44u) {
			if ((g_swWgnLogMask & 1u) != 0)
				swMwTrace("sw: routine_chk_revoked: ERROR, The value of [CRL Length] is strange.(0x%x)\n",
					  crlLen);
			return 13;
		}
		totalRead += crlLen;
		bodyLen = (uint16_t)(crlLen - 42u);
		p = crl + 2;

		while (consumed != bodyLen && !found) {
			unsigned char hdr = *p++;
			unsigned char entryType = hdr & 0xE0u;
			unsigned char numEntries = hdr & 0x1Fu;
			unsigned int idx;

			++consumed;
			if (entryType == 0) {
				for (idx = 0; idx < numEntries; ++idx) {
					unsigned char hi = p[0];
					uint32_t lo = readBe32(p + 1);

					p += 5;
					consumed = (uint16_t)(consumed + 5u);
					if (hi == devHi && lo == devLo) {
						found = 1;
						status = 11;
						if ((g_swWgnLogMask & 1u) != 0)
							swMwTrace("sw: routine_chk_revoked: ERROR, The target device is to be revoked (single), means target's DevID is on SRM.\n");
						break;
					}
				}
			} else if (entryType == 0x20u) {
				for (idx = 0; idx < numEntries; ++idx) {
					unsigned char startHi = p[0];
					uint32_t startLo = readBe32(p + 1);
					uint16_t span = readBe16(p + 5);
					uint32_t endLo = startLo + span;
					unsigned char endHi;

					p += 7;
					consumed = (uint16_t)(consumed + 7u);
					if (endLo >= startLo) {
						endHi = startHi;
					} else if (startHi == 0xFFu) {
						swMwTrace("sw: routine_chk_revoked: WARN, The SRM is strange, because [number] is too wide.\n");
						endLo = 0xFFFFFFFFu;
						endHi = startHi;
					} else {
						endHi = (unsigned char)(startHi + 1u);
					}

					if (startHi == endHi) {
						if (startHi == devHi && devLo >= startLo && devLo <= endLo) {
							found = 1;
							status = 11;
							if ((g_swWgnLogMask & 1u) != 0)
								swMwTrace("sw: routine_chk_revoked: ERROR, The target device is to be revoked (series1), means target's DevID is on SRM.\n");
							break;
						}
					} else if (startHi == devHi) {
						if (devLo >= startLo) {
							found = 1;
							status = 11;
							if ((g_swWgnLogMask & 1u) != 0)
								swMwTrace("sw: routine_chk_revoked: ERROR, The target device is to be revoked (series2), means target's DevID is on SRM.\n");
							break;
						}
					} else if (endHi == devHi && devLo <= endLo) {
						found = 1;
						status = 11;
						if ((g_swWgnLogMask & 1u) != 0)
							swMwTrace("sw: routine_chk_revoked: ERROR, The target device is to be revoked (series3), means target's DevID is on SRM.\n");
						break;
					}
				}
			} else if (numEntries != 0) {
				swMwTrace("sw: routine_chk_revoked: WARN, The value of [EntryType] is strange (= 0x%x) and [NumberOfEntries] is not zero.\n",
					  entryType);
				break;
			}
		}
		crl += crlLen;
	}
	return status;
}

/* EXP_KX command handler */
int swCmdExpKx(struct SwWgnCtx *ctx, unsigned char *arg)
{
	unsigned char cdevId = arg[0];

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: EXP_KX: cdev_id=%d\n", cdevId);

	swDepMutexLockRaw(&ctx->srcMutex);
	if (cdevId == 0xFFu) {
		struct SwListNode *node;
		struct SwSrcCdev *src0;

		for (node = ctx->srcUsedList.next; node != &ctx->srcUsedList; node = node->next) {
			struct SwSrcCdev *src = (struct SwSrcCdev *)node;

			swDepMutexLock(&ctx->semCdev);
			if (src->shm->streamRef <= 0)
				swSrcExpireKxm(ctx, src);
			else
				swMwTrace("sw: EXP_KX(Source): WARN, cannot expire in streaming\n");
			swDepMutexUnlockRaw(&ctx->semCdev);
		}
		src0 = swSrcGetCdev(ctx, 0);
		if (src0 != NULL) {
			swDepMutexLock(&ctx->semCdev);
			if (src0->shm->streamRef <= 0)
				swSrcExpireKx(ctx, src0);
			else
				swMwTrace("sw: EXP_KX(Source): WARN, cannot expire in streaming\n");
			swDepMutexUnlockRaw(&ctx->semCdev);
		}
	} else {
		struct SwSrcCdev *src = swSrcGetCdev(ctx, cdevId);

		if (src != NULL) {
			if (src->shm->streamRef <= 0) {
				swDepMutexLock(&ctx->semCdev);
				if (src->isMove != 0)
					swSrcExpireKxm(ctx, src);
				else
					swSrcExpireKx(ctx, src);
				swDepMutexUnlockRaw(&ctx->semCdev);
			} else {
				swMwTrace("sw: EXP_KX(Source): WARN, cannot expire in streaming\n");
			}
			swDepMutexUnlockRaw(&ctx->srcMutex);
			arg[2] = 0;
			return 0;
		}
	}
	swDepMutexUnlockRaw(&ctx->srcMutex);

	swDepMutexLockRaw(&ctx->snkMutex);
	if (cdevId == 0xFFu) {
		struct SwListNode *node;

		for (node = ctx->snkUsedList.next; node != &ctx->snkUsedList; node = node->next) {
			struct SwSnkCdev *snk = (struct SwSnkCdev *)node;

			swDepMutexLock(&ctx->semCdev);
			if (snk->akeState == 0)
				swSnkExpireKx(snk);
			swDepMutexUnlockRaw(&ctx->semCdev);
		}
		swDepMutexUnlockRaw(&ctx->snkMutex);
		arg[2] = 0;
		return 0;
	}

	{
		struct SwSnkCdev *snk = swSnkGetCdev(ctx, cdevId);

		if (snk != NULL) {
			swDepMutexLock(&ctx->semCdev);
			if (snk->akeState == 0)
				swSnkExpireKx(snk);
			swDepMutexUnlockRaw(&ctx->semCdev);
			swDepMutexUnlockRaw(&ctx->snkMutex);
			arg[2] = 0;
			return 0;
		}
	}
	swDepMutexUnlockRaw(&ctx->snkMutex);

	arg[2] = 2;
	if ((g_swWgnLogMask & 1u) != 0)
		swMwTrace("sw: EXP_KX: ERROR, invalid cdev_id\n");
	return 0;
}

/* ECDSA_VFY command handler */
int swCmdEcdsaVerify(struct SwWgnCtx *ctx, unsigned char *arg)
{
	uint32_t msgLen = ((struct SwWgnCmdPbuf *)arg)->value;
	unsigned char which = arg[3096];
	const unsigned char *pubKey;
	int ret;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: ECDSA_VFY:\n");
	if (msgLen > 0xC10u) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: ECDSA_VFY: ERROR, invalid msg_len %d\n", msgLen);
		return 0;
	}
	if (which == 0) {
		pubKey = ctx->shmNvp->dtlaPubKey;
	} else if (which == 1) {
		pubKey = arg + 3140;
	} else {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: ECDSA_VFY: ERROR, pub_key_id(means [which])=0x%x is invalid\n",
				  which);
		return 0;
	}

	ret = swDepEccEcdsaVerify(arg + 8, msgLen, arg + 3100, pubKey);
	if (ret == 0) {
		arg[2] = 0;
	} else if (ret == 1) {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: ECDSA_VFY: ERROR, verify failed\n");
		arg[2] = 1;
	} else {
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: ECDSA_VFY: ERROR, param is invalid on Crypto_ECC_EcDsaVerify\n");
		arg[2] = 2;
	}
	return 0;
}

/* generate 40 random bytes (two 20-byte PRNG calls) */
static void swGenRandom40(struct SwWgnCtx *ctx, unsigned char out40[40])
{
	swWgnGenRandom20(ctx, out40);
	swWgnGenRandom20(ctx, out40 + 20);
}

/* ECDSA_SIG command handler */
int swCmdEcdsaSign(struct SwWgnCtx *ctx, unsigned char *arg)
{
	uint32_t msgLen = ((struct SwWgnCmdPbuf *)arg)->value;
	unsigned char privKey[32];
	unsigned char scratch[40];

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: ECDSA_SIG:\n");
	if (msgLen > 0xC10u) {
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: ECDSA_SIG: ERROR, invalid msg_len %d\n", msgLen);
		return 0;
	}

	SwMwReadKeyBinExtra(ctx->shmNvp->keyId, 16, scratch, 16);
	swDepAes128Ecb(ctx->shmNvp->privKeyEnc, 32, privKey, 32, scratch, 1);
	swGenRandom40(ctx, scratch);
	if (swDepEccEcdsaSign(arg + 8, msgLen, privKey, scratch, arg + 3096) != 0) {
		arg[2] = 1;
		swMwTrace("sw: ECDSA_SIG: ERROR, sign failed\n");
	} else {
		arg[2] = 0;
	}
	memcpy(privKey, scratch, sizeof(privKey));
	return 0;
}

/* GEN_ECDH_PARM command handler */
int swCmdGenEcdhParm(struct SwWgnCtx *ctx, unsigned char *arg)
{
	unsigned char rnd[40];

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GEN_ECDH_PARM:\n");
	swGenRandom40(ctx, rnd);
	if (swDepEccEcdhPhase1(arg + 4, arg + 24, rnd) != 0) {
		arg[2] = 1;
		swMwTrace("sw: gen_ecdh_parm: ERROR, phase1 failed\n");
	} else {
		arg[2] = 0;
	}
	return 0;
}

/* GEN_RAND command handler */
int swCmdGenRand(struct SwWgnCtx *ctx, unsigned char *arg)
{
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GEN_RAND:\n");
	swWgnGenRandom20(ctx, ((struct SwWgnCmdPbuf *)arg)->data);
	((struct SwWgnCmdPbuf *)arg)->value = 20;
	arg[2] = 0;
	return 0;
}

/* GET_RTT_HASH command handler */
int swCmdGetRttHash(struct SwWgnCtx *ctx, unsigned char *arg)
{
	uint16_t nSwapped;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GET_RTT_HASH: cdev_id=%d ake_id=%d\n", arg[0], arg[1]);

	nSwapped = (uint16_t)(((uint16_t)arg[4] << 8) | arg[5]);
	if (arg[6] == 0) {
		struct SwSrcCdev *src = swSrcGetCdev(ctx, arg[0]);
		struct SwSrcSinkEntry *sink = swSrcGetSink(ctx, arg[1]);

		if (src != NULL && sink != NULL) {
			swComputeRttHash(sink->kauth, nSwapped, arg + 8);
			arg[2] = 0;
			return 0;
		}
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GET_RTT_HASH: ERROR, invalid cdev_id or ake_id\n");
		return 0;
	}
	if (arg[6] == 1) {
		struct SwSnkCdev *snk = swSnkGetCdev(ctx, arg[0]);

		if (snk != NULL && snk->akeId == arg[1]) {
			swComputeRttHash(snk->kauth, nSwapped, arg + 8);
			arg[2] = 0;
			return 0;
		}
		arg[2] = 2;
		if ((g_swWgnLogMask & 1u) != 0)
			swMwTrace("sw: GET_RTT_HASH: ERROR, invalid cdev_id or ake_id\n");
		return 0;
	}
	arg[2] = 2;
	if ((g_swWgnLogMask & 1u) != 0)
		swMwTrace("sw: GET_RTT_HASH: ERROR, which=0x%x is invalid\n", arg[6]);
	return 0;
}

/* compute RTT MAC: SHA-1((SHA-1(Kauth||Kauth) + N) mod 2^160) */
static void swComputeRttHash(const unsigned char kauth[12], uint16_t nBe, unsigned char outHash[20])
{
	unsigned char nBytes[2];
	unsigned char hash[20];
	unsigned char keyBuf[24];

	nBytes[0] = (unsigned char)(nBe & 0xFFu);
	nBytes[1] = (unsigned char)(nBe >> 8);
	memcpy(keyBuf, kauth, 12);
	memcpy(keyBuf + 12, kauth, 12);
	swDepSha1Digest(keyBuf, 24, hash);
	memset(keyBuf, 0, sizeof(keyBuf));
	swWgnAddBigEndian(hash, 20, nBytes, 2, hash);
	swDepSha1Digest(hash, 20, outHash);
	memset(hash, 0, sizeof(hash));
}

/* compute CKC MAC: SHA-1((SHA-1(Kx||Kx) + Nc + nonce) mod 2^160) */
void swComputeCkcMac(const unsigned char *kx, const unsigned char *nc,
		     const unsigned char *nonce, unsigned char *outMac)
{
	unsigned char hash[20];
	unsigned char keyBuf[24];

	memcpy(keyBuf, kx, 12);
	memcpy(keyBuf + 12, kx, 12);
	swDepSha1Digest(keyBuf, 24, hash);
	memset(keyBuf, 0, sizeof(keyBuf));
	swWgnAddBigEndian(hash, 20, nc, 8, hash);
	swWgnAddBigEndian(hash, 20, nonce, 8, hash);
	swDepSha1Digest(hash, 20, outMac);
	memset(hash, 0, sizeof(hash));
}

/* verify trailing 40-byte ECDSA signature on an SRM */
int swVerifySrmSignature(const unsigned char *srm, int srmLen, const unsigned char *pubKey)
{
	int ret = swDepEccEcdsaVerify(srm, (uint32_t)(srmLen - 40), srm + srmLen - 40, pubKey);

	if (ret != 0 && (g_swWgnLogMask & 1u) != 0)
		swMwTrace("sw: verify_srm: ERROR, EcDsaVerify() %d\n", ret);
	return ret;
}

/* compute DTCP Move MAC: SHA-1((SHA-1(Kxm||Kxm) + nonce) mod 2^160) */
static void swComputeMoveHash(const unsigned char kx[12], const unsigned char nonce[8],
			      unsigned char outMac[20])
{
	unsigned char hash[20];
	unsigned char keyBuf[24];

	memcpy(keyBuf, kx, 12);
	memcpy(keyBuf + 12, kx, 12);
	swDepSha1Digest(keyBuf, 24, hash);
	memset(keyBuf, 0, sizeof(keyBuf));
	swWgnAddBigEndian(hash, 20, nonce, 8, hash);
	swDepSha1Digest(hash, 20, outMac);
	memset(hash, 0, sizeof(hash));
}

/* GET_MOVE_HASH command handler */
int swCmdGetMoveHash(struct SwWgnCtx *ctx, unsigned char *arg)
{
	struct SwSrcCdev *src;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: GET_MOVE_HASH: cdev_id=%d\n", arg[0]);
	src = swSrcGetCdev(ctx, arg[0]);
	if (src != NULL) {
		swComputeMoveHash(src->shm->kx, arg + 4, arg + 12);
	} else {
		struct SwSnkCdev *snk = swSnkGetCdev(ctx, arg[0]);

		if (snk == NULL) {
			arg[2] = 2;
			return 0;
		}
		swComputeMoveHash(snk->shm->kx, arg + 4, arg + 12);
	}
	arg[2] = 0;
	return 0;
}

/* DEL_CDEV command handler */
int swCmdDelCdev(struct SwWgnCtx *ctx, int cdevId)
{
	struct SwSrcCdev *src;
	struct SwSnkCdev *snk;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: DEL_CDEV: cdev_id=%d\n", cdevId);
	src = swSrcGetCdev(ctx, cdevId);
	if (src != NULL) {
		swSrcFreeCdev(ctx, src);
		return 0;
	}
	snk = swSnkGetCdev(ctx, cdevId);
	if (snk != NULL) {
		swSnkFreeCdev(ctx, snk);
		return 0;
	}
	return 2;
}

/* query cognizant flag for source or sink cdev */
int swGetCdevCognizant(struct SwWgnCtx *ctx, unsigned char cdevId)
{
	struct SwSrcCdev *src = swSrcGetCdev(ctx, cdevId);

	if (src != NULL)
		return src->shm->cognizant;
	{
		struct SwSnkCdev *snk = swSnkGetCdev(ctx, cdevId);

		if (snk != NULL)
			return snk->shm->cognizant;
	}
	return 0;
}

int swCryptoSelfTestWrap(void)
{
	return swDepCryptoNoop(NULL);
}

const struct SwEccCurveTable *swGetEccCurveTableRaw(void)
{
	return &g_swEccCurveTable;
}

int swEemiToKeyIdx(unsigned char eemi)
{
	switch (eemi) {
	case 0x0Cu:
		return 0;
	case 0x0Au:
		return 1;
	case 0x08u:
		return 2;
	case 0x06u:
		return 3;
	case 0x04u:
		return 4;
	case 0x02u:
		return 5;
	default:
		return -1;
	}
}

int swGetDeviceIduWrap(struct SwWgnCtx *ctx, unsigned char *outIdu)
{
	return swDepGetDeviceIdu((void *)(uintptr_t)ctx->magic, outIdu);
}

/* platform semaphore: a lightweight mutex on this target */
static int swDepSemGet(const char *name, int index, SceKernelLwMutexWork *mtx)
{
	(void)name;
	(void)index;
	swDepMutexCreateRaw(mtx);
	return 0;
}

int swWgnSemGet(struct SwInfo *swInfo, const char *name, SceKernelLwMutexWork *mtx)
{
	struct SwInfo *info = swInfo;
	struct SwWgnInfo *wgnInfo = info->wgnInfo;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: wgn_semget: %s%d\n", name, wgnInfo->devIndex);
	return swDepSemGet(name, wgnInfo->devIndex, mtx);
}

void swWgnSemFree(struct SwInfo *swInfo, SceKernelLwMutexWork *mtx)
{
	(void)swInfo;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: wgn_semfree:\n");
	swDepMutexDelete(mtx);
}

/* platform shared memory: plain heap memory on this target */
static void *swDepShmGet(const char *name, int index, size_t size, int create, uint32_t *outHandle)
{
	(void)name;
	(void)index;
	(void)create;
	(void)outHandle;
	return malloc(size);
}

void *swWgnShmGet(struct SwInfo *swInfo, const char *name, size_t size, int create,
		  uint32_t *outHandle)
{
	struct SwWgnInfo *wgnInfo = swInfo->wgnInfo;

	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: wgn_shmget: %s%d size=%d\n", name, wgnInfo->devIndex, (int)size);
	return swDepShmGet(name, wgnInfo->devIndex, size, create, outHandle);
}

static void swDepShmFree(uint32_t *handle, void *ptr)
{
	(void)handle;
	free(ptr);
}

void swWgnShmFree(struct SwInfo *swInfo, uint32_t *handle, void *ptr, int size)
{
	(void)swInfo;
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: wgn_shmfree: size=%d\n", size);
	swDepShmFree(handle, ptr);
}

void *swWgnAllocTbl(struct SwInfo *swInfo, uint32_t magicId, int size)
{
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: wgn_alloc_tbl: id=%x size=%d\n", magicId, size);
	return swAllocMem(swInfo->wgnInfo, (size_t)size, 0);
}

void swWgnFreeTbl(struct SwInfo *swInfo, void *ptr, int size)
{
	if ((g_swWgnLogMask & 4u) != 0)
		swMwTrace("sw: wgn_free_tbl: size=%d\n", size);
	swFreeMem(swInfo->wgnInfo, ptr, size);
}

