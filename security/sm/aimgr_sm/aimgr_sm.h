/*
 * aimgr_sm.h: Internal types and cross-unit declarations for PlayStation Vita
 * SceSblAIMgr secure module (os0:sm/aimgr_sm.self).
 *
 * Internal function, structure, and constant names (except sm_main) are ours.
 */

#ifndef AIMGR_SM_H
#define AIMGR_SM_H

#include "sm_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SCE_SBL_ERROR_AIMGR_INVALID_ARG		((int)0x800f0c16u)
#define SCE_SBL_ERROR_AIMGR_BAD_DIGEST		((int)0x800f0c27u)
#define SCE_SBL_ERROR_AIMGR_FAILED		((int)0x800f0c28u)
#define SCE_SBL_ERROR_AIMGR_KEY_NOT_READY	((int)0x800f0c29u)

#define AIMGR_CMD_GET_CONSOLE_ID		1u
#define AIMGR_CMD_GET_OPEN_PSID			2u
#define AIMGR_CMD_GET_FACTORY_KEY		3u
#define AIMGR_CMD_EXTRACT_CERT_INFO		4u
#define AIMGR_CMD_GENERATE_TOKEN		5u

typedef struct SceAimgrTokenReq {
	uint32_t timestampLow;			/* 0x00 */
	uint32_t timestampHigh;			/* 0x04 */
	uint32_t reqPad[2];			/* 0x08..0x0f */
	uint8_t nonce[16];			/* 0x10..0x1f */
	uint8_t certAndToken[0x200];		/* 0x20..0x21f */
} SceAimgrTokenReq;

typedef struct SceAimgrTokenPacket {
	uint8_t headerAndCid[128];		/* 0x00..0x7f */
	uint32_t timestampLow;			/* 0x80 */
	uint32_t timestampHigh;			/* 0x84 */
	uint8_t nonce[16];			/* 0x88..0x97 */
	uint8_t body[512 - 152];		/* 0x98..0x1ff */
} SceAimgrTokenPacket;

typedef struct SceAimgrCertHeader {
	uint16_t flags;				/* 0x00 */
	uint16_t companyCode;			/* 0x02 */
	uint16_t productCode;			/* 0x04 */
	uint16_t productSubCode;		/* 0x06 */
	uint32_t factoryWord;			/* 0x08 */
	uint32_t serialWord;			/* 0x0c */
} SceAimgrCertHeader;

/* Mailbox communication packet at 0x80c300 (size up to 0x260) */
typedef struct SceAimgrCommPacket {
	uint32_t size;				/* 0x00 */
	uint32_t cmdId;				/* 0x04: 1..5 */
	int32_t result;				/* 0x08 */
	uint32_t packetPad[13];			/* 0x0c..0x3f */
	union {
		uint8_t payload[0x220];		/* 0x40..0x25f */
		SceAimgrTokenReq tokenReq;
	};
} SceAimgrCommPacket;

_Static_assert(sizeof(SceAimgrCommPacket) == 0x260, "SceAimgrCommPacket size");

int aimgrSmAddHook(SmServiceContext *srvCtx, uint32_t cmdId, void *mgr,
		const SmMemberFnPtr *fnPtr, SmServiceHookNode **outNode);
void aimgrSmReadKeyringSlot(uint32_t slotIndex, uint32_t *outWords);
void aimgrCmdGenerateSignedToken(void *mgr, void *packetBuf);
void aimgrCmdGetConsoleId(void *mgr, void *packetBuf);
void aimgrCmdGetOpenPsId(void *mgr, void *packetBuf);
void aimgrCmdGetFactoryKey(void *mgr, void *packetBuf);
void aimgrCmdExtractCertTargetInfo(void *mgr, void *packetBuf);
int aimgrBuildAndSignToken(uint8_t *tokenBuf);
int aimgrVerifyCertAndExtractHeader(uint8_t outLen, void *outHeader,
		const uint8_t *certBuf, uint32_t certSize);
int aimgrVerifyCertAndExtractPayload(const uint8_t *certBuf, void *outPayload,
		uint32_t outSize);
int aimgrSetupCertKeyring(void);
int aimgrComputeCertCmac(void *outMac, const void *src, uint32_t size);
int aimgrDecryptCertTag(void *outTag, const void *inTag, uint32_t size);
int aimgrDecryptAndVerifyCertBlock(const uint8_t *certBlock, uint32_t size,
		uint32_t unused);
int16_t aimgrExtractSubCodeBe(uint32_t factoryWord);
int aimgrFillRandomBytes(uint8_t *dst, uint32_t size);

int bigmacHmacSha256Sync(void *outMac, const void *src, uint32_t size,
		const void *key, uint32_t keyLen);
int bigmacStartHmacSha256(void *outMac, const void *src, uint32_t size,
		const void *key, uint32_t keyLen, uint32_t flags,
		const uint32_t *bmCtrl);

#ifdef __cplusplus
}
#endif

#endif /* AIMGR_SM_H */
