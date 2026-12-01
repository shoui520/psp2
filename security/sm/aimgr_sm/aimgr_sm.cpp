/*
 * aimgr_sm.cpp: PlayStation Vita SceSblAIMgr secure module (os0:sm/aimgr_sm.self)
 * service entry point, Console ID / OpenPSID / certificate verification, and
 * signed token generation handlers (0x80b09c..0x80b9c6, .rodata 0x80c258..0x80c2dc).
 *
 * Internal function, structure, and table names (except sm_main) are ours.
 */

#include "aimgr_sm.h"

__attribute__((always_inline)) inline void *operator new(size_t, void *ptr) throw()
{
	return ptr;
}

struct AimgrManager {
};

typedef void (AimgrManager::*AimgrCmdMethod)(void *);

struct AimgrHookBase {
	__attribute__((always_inline)) inline AimgrHookBase() {}
	virtual void invoke(void *packetBuf) = 0;
};

struct AimgrHookImpl : public AimgrHookBase {
	AimgrManager *mgr;
	AimgrCmdMethod method;

	__attribute__((always_inline)) inline AimgrHookImpl(AimgrManager *m, AimgrCmdMethod fn)
		: mgr(m), method(fn) {}

	virtual void invoke(void *packetBuf)
	{
		(mgr->*method)(packetBuf);
	}
};

#if FW_DEBUG
#define AIMGR_TOKEN_KEY_REVISION 1u
#else
#define AIMGR_TOKEN_KEY_REVISION 2u
#endif

/* ============================================================================
 * .rodata (0x80c278..0x80c2dc)
 * ============================================================================ */

/* 0x80c278..0x80c288: 16-byte AES-128-CBC key for token encryption */
static const uint8_t s_aimgrTokenAesKey[16] = {
#if FW_DEBUG
	0xeau, 0x35u, 0xfau, 0x34u, 0xb7u, 0x47u, 0x92u, 0x9au,
	0x54u, 0x02u, 0x19u, 0xdbu, 0xa2u, 0xdau, 0x00u, 0x1fu
#else
	0x88u, 0x60u, 0x73u, 0xdeu, 0x05u, 0x11u, 0xf0u, 0x58u,
	0x17u, 0x92u, 0xdcu, 0x66u, 0xfdu, 0x6cu, 0xa6u, 0xafu
#endif
};

/* 0x80c288..0x80c2c8: 64-byte HMAC-SHA-256 key for token authentication */
static const uint8_t s_aimgrTokenHmacKey[64] = {
#if FW_DEBUG
	0x12u, 0x7eu, 0x48u, 0x02u, 0x31u, 0x34u, 0x6au, 0x26u,
	0x05u, 0x2fu, 0xfcu, 0xf9u, 0xb5u, 0xf5u, 0x5fu, 0x45u,
	0xe9u, 0xe2u, 0xbfu, 0xaeu, 0x7cu, 0x9bu, 0xafu, 0xb2u,
	0x65u, 0x4du, 0x8eu, 0xfeu, 0x47u, 0x1du, 0x49u, 0x0eu,
	0x71u, 0x74u, 0x2fu, 0x19u, 0xd1u, 0x7cu, 0x3eu, 0x10u,
	0x8fu, 0x52u, 0xe1u, 0xa0u, 0x0eu, 0xf6u, 0xc0u, 0xb9u,
	0x02u, 0x7du, 0x77u, 0x90u, 0x29u, 0x61u, 0x8cu, 0x38u,
	0x9cu, 0xc9u, 0x45u, 0x97u, 0x25u, 0x47u, 0x83u, 0xc8u
#else
	0x4du, 0x3eu, 0x17u, 0x1cu, 0xfbu, 0x60u, 0xdfu, 0x96u,
	0xd1u, 0xafu, 0xa6u, 0xe7u, 0x6fu, 0xebu, 0xfbu, 0x5cu,
	0x07u, 0x9au, 0x5du, 0x17u, 0x79u, 0x19u, 0xc3u, 0xefu,
	0x41u, 0x7bu, 0xafu, 0xa2u, 0x3au, 0x0bu, 0x0du, 0xe2u,
	0x03u, 0x66u, 0x24u, 0xf0u, 0xc8u, 0x7au, 0x8du, 0x36u,
	0x59u, 0xdau, 0xe1u, 0x9eu, 0x77u, 0x19u, 0x51u, 0x46u,
	0xb1u, 0x1au, 0x76u, 0x7du, 0x8au, 0x35u, 0xa8u, 0x61u,
	0x0du, 0x30u, 0x1au, 0x79u, 0xbbu, 0xa9u, 0x34u, 0x2du
#endif
};

/* 0x80c2c8: Token header magic ("NPpp") */
static const uint32_t s_aimgrTokenMagic = 0x7070504eu;

/* 0x80c2cc..0x80c2dc: 16-byte encrypted certificate verification key seed */
static const uint8_t s_aimgrCertKeySeed[16] = {
	0x82u, 0x1cu, 0x57u, 0x14u, 0x41u, 0x5eu, 0x98u, 0x04u,
	0xd6u, 0xaau, 0xe3u, 0x24u, 0xebu, 0x3du, 0xddu, 0xfeu
};

/* ============================================================================
 * Service Entry & Command Handlers (0x80b09c..0x80b9c6)
 * ============================================================================ */

extern "C" {

/* 0x80b09c */
int sm_main(void)
{
	SmServiceContext srvCtx;
	SmMemberFnPtr fnPtr;
	SmServiceHookNode *outNode;
	uint8_t mgrInstance;
	int ret;

	smSrvInit(&srvCtx);

	fnPtr.fn = (SmCmdMethod)aimgrCmdGetConsoleId;
	fnPtr.adj = 0;
	ret = SCE_SBL_ERROR_AIMGR_FAILED;
	if (aimgrSmAddHook(&srvCtx, AIMGR_CMD_GET_CONSOLE_ID, &mgrInstance, &fnPtr, &outNode) == 0) {
		fnPtr.fn = (SmCmdMethod)aimgrCmdGetOpenPsId;
		fnPtr.adj = 0;
		if (aimgrSmAddHook(&srvCtx, AIMGR_CMD_GET_OPEN_PSID, &mgrInstance, &fnPtr, &outNode) == 0) {
			fnPtr.fn = (SmCmdMethod)aimgrCmdGetFactoryKey;
			fnPtr.adj = 0;
			if (aimgrSmAddHook(&srvCtx, AIMGR_CMD_GET_FACTORY_KEY, &mgrInstance, &fnPtr, &outNode) == 0) {
				fnPtr.fn = (SmCmdMethod)aimgrCmdExtractCertTargetInfo;
				fnPtr.adj = 0;
				if (aimgrSmAddHook(&srvCtx, AIMGR_CMD_EXTRACT_CERT_INFO, &mgrInstance, &fnPtr, &outNode) == 0) {
					fnPtr.fn = (SmCmdMethod)aimgrCmdGenerateSignedToken;
					fnPtr.adj = 0;
					if (aimgrSmAddHook(&srvCtx, AIMGR_CMD_GENERATE_TOKEN, &mgrInstance, &fnPtr, &outNode) == 0) {
						smSrvRunLoop(&srvCtx);
						ret = 0;
					}
				}
			}
		}
	}

	smSrvTeardown(&srvCtx);
	return ret;
}

/* 0x80b1c6 (name ours) */
int aimgrSmAddHook(SmServiceContext *srvCtx, uint32_t cmdId, void *mgr,
		const SmMemberFnPtr *fnPtr, SmServiceHookNode **outNode)
{
	SmServiceHookNode *node;
	union {
		SmMemberFnPtr raw;
		AimgrCmdMethod pmf;
	} methodConv;

	*outNode = NULL;
	node = smSrvAllocNode(srvCtx);
	if (node == NULL)
		return SCE_SBL_ERROR_NO_MEMORY;

	node->cmdId = cmdId;
	node->next = NULL;
	methodConv.raw = *fnPtr;
	new ((void *)((uintptr_t)node + offsetof(SmServiceHookNode, vtable)))
		AimgrHookImpl((AimgrManager *)mgr, methodConv.pmf);
	*outNode = node;
	node->next = srvCtx->head;
	srvCtx->head = node;
	return 0;
}

/* 0x80b240 (name ours) */
void aimgrSmReadKeyringSlot(uint32_t slotIndex, uint32_t *outWords)
{
	uint32_t byteOffset = slotIndex * 0x20u;

	outWords[0] = REG32(0xe0058000u + byteOffset);
	outWords[1] = REG32(0xe0058004u + byteOffset);
	outWords[2] = REG32(0xe0058008u + byteOffset);
	outWords[3] = REG32(0xe005800cu + byteOffset);
	outWords[4] = REG32(0xe0058010u + byteOffset);
	outWords[5] = REG32(0xe0058014u + byteOffset);
	outWords[6] = REG32(0xe0058018u + byteOffset);
	outWords[7] = REG32(0xe005801cu + byteOffset);
}

/* 0x80b28a (name ours; mailbox command 5) */
void aimgrCmdGenerateSignedToken(void *mgr, void *packetBuf)
{
	SceAimgrCommPacket *pkt = (SceAimgrCommPacket *)packetBuf;
	uint32_t keyringBuf[8];
	union {
		uint8_t raw[512];
		SceAimgrTokenPacket fields;
	} tokenBuf;
	int ret;

	(void)mgr;
	memset(tokenBuf.raw, 0, sizeof(tokenBuf.raw));
	aimgrSmReadKeyringSlot(0x509u, keyringBuf);
	memcpy(tokenBuf.raw + 32u, keyringBuf, 16u);

	ret = aimgrVerifyCertAndExtractPayload(pkt->tokenReq.certAndToken,
			tokenBuf.raw + 48u, 80u);
	if (ret != 0) {
		pkt->result = ret;
		return;
	}

	memcpy(tokenBuf.fields.nonce, pkt->tokenReq.nonce, sizeof(tokenBuf.fields.nonce));
	tokenBuf.fields.timestampLow = pkt->tokenReq.timestampLow;
	tokenBuf.fields.timestampHigh = pkt->tokenReq.timestampHigh;

	ret = aimgrBuildAndSignToken(tokenBuf.raw);
	if (ret == 0)
		memcpy(pkt->tokenReq.certAndToken, tokenBuf.raw, sizeof(tokenBuf.raw));

	pkt->result = ret;
}

/* 0x80b342 (name ours; mailbox command 1) */
void aimgrCmdGetConsoleId(void *mgr, void *packetBuf)
{
	SceAimgrCommPacket *pkt = (SceAimgrCommPacket *)packetBuf;
	uint32_t keyringBuf[8];

	(void)mgr;
	aimgrSmReadKeyringSlot(0x509u, keyringBuf);
	memcpy(pkt->payload, keyringBuf, 16u);
	pkt->result = 0;
}

/* 0x80b374 (name ours; mailbox command 2) */
void aimgrCmdGetOpenPsId(void *mgr, void *packetBuf)
{
	SceAimgrCommPacket *pkt = (SceAimgrCommPacket *)packetBuf;
	uint32_t keyringBuf[8];

	(void)mgr;
	aimgrSmReadKeyringSlot(0x50du, keyringBuf);
	memcpy(pkt->payload, keyringBuf, 16u);
	pkt->result = 0;
}

/* 0x80b3a6 (name ours; mailbox command 3) */
void aimgrCmdGetFactoryKey(void *mgr, void *packetBuf)
{
	SceAimgrCommPacket *pkt = (SceAimgrCommPacket *)packetBuf;
	uint32_t keyringBuf[8];

	(void)mgr;
	aimgrSmReadKeyringSlot(0x600u, keyringBuf);
	memcpy(pkt->payload, keyringBuf, 32u);
	pkt->result = 0;
}

/* 0x80b3d8 (name ours; mailbox command 4) */
void aimgrCmdExtractCertTargetInfo(void *mgr, void *packetBuf)
{
	SceAimgrCommPacket *pkt = (SceAimgrCommPacket *)packetBuf;
	SceAimgrCertHeader certHdr;
	uint16_t outWords[4];
	int ret;

	(void)mgr;
	ret = aimgrVerifyCertAndExtractHeader(16u, &certHdr, pkt->payload, 512u);
	if (ret == 0) {
		outWords[0] = certHdr.companyCode;
		outWords[1] = certHdr.productCode;
		outWords[2] = certHdr.productSubCode;
		outWords[3] = (uint16_t)aimgrExtractSubCodeBe(certHdr.factoryWord);
		memcpy(pkt->payload, outWords, sizeof(outWords));
	}
	pkt->result = ret;
}

/* 0x80b43a (name ours) */
int aimgrBuildAndSignToken(uint8_t *tokenBuf)
{
	uint32_t magic = s_aimgrTokenMagic;
	uint8_t zeroIv[16];
	uint64_t tsIn;
	uint64_t tsSwapped;
	uint32_t beWord;
	uint16_t beLen;

	memcpy(tokenBuf, &magic, sizeof(magic));

	beWord = bswap32Sm(1u);
	tokenBuf[4] = (uint8_t)beWord;
	tokenBuf[5] = (uint8_t)(beWord >> 8);
	tokenBuf[6] = (uint8_t)(beWord >> 16);
	tokenBuf[7] = (uint8_t)(beWord >> 24);

	beLen = (uint16_t)bswap16Sm(0x200u);
	tokenBuf[8] = (uint8_t)beLen;
	tokenBuf[9] = (uint8_t)(beLen >> 8);

	beWord = bswap32Sm(AIMGR_TOKEN_KEY_REVISION);
	tokenBuf[12] = (uint8_t)beWord;
	tokenBuf[13] = (uint8_t)(beWord >> 8);
	tokenBuf[14] = (uint8_t)(beWord >> 16);
	tokenBuf[15] = (uint8_t)(beWord >> 24);

	tsIn = ((uint64_t)tokenBuf[128]) |
	       ((uint64_t)tokenBuf[129] << 8) |
	       ((uint64_t)tokenBuf[130] << 16) |
	       ((uint64_t)tokenBuf[131] << 24) |
	       ((uint64_t)tokenBuf[132] << 32) |
	       ((uint64_t)tokenBuf[133] << 40) |
	       ((uint64_t)tokenBuf[134] << 48) |
	       ((uint64_t)tokenBuf[135] << 56);
	bswap64Sm(&tsSwapped, &tsIn);
	tokenBuf[128] = (uint8_t)tsSwapped;
	tokenBuf[129] = (uint8_t)(tsSwapped >> 8);
	tokenBuf[130] = (uint8_t)(tsSwapped >> 16);
	tokenBuf[131] = (uint8_t)(tsSwapped >> 24);
	tokenBuf[132] = (uint8_t)(tsSwapped >> 32);
	tokenBuf[133] = (uint8_t)(tsSwapped >> 40);
	tokenBuf[134] = (uint8_t)(tsSwapped >> 48);
	tokenBuf[135] = (uint8_t)(tsSwapped >> 56);

	if (aimgrFillRandomBytes(tokenBuf + 16u, 16u) != 0)
		return SCE_SBL_ERROR_AIMGR_FAILED;

	memset(zeroIv, 0, sizeof(zeroIv));
	if (bigmacAes128CbcEncryptSync(tokenBuf + 16u, tokenBuf + 16u, 0x1d0u,
			s_aimgrTokenAesKey, zeroIv) != 0) {
		return SCE_SBL_ERROR_AIMGR_FAILED;
	}

	if (bigmacHmacSha256Sync(tokenBuf + 0x1e0u, tokenBuf, 0x1e0u,
			s_aimgrTokenHmacKey, sizeof(s_aimgrTokenHmacKey)) != 0) {
		return SCE_SBL_ERROR_AIMGR_FAILED;
	}
	return 0;
}

/* 0x80b59e (name ours) */
int aimgrVerifyCertAndExtractHeader(uint8_t outLen, void *outHeader,
		const uint8_t *certBuf, uint32_t certSize)
{
	uint8_t block[256];
	int ret;

	if (outLen != 16u || outHeader == NULL || certSize != 512u || certBuf == NULL)
		return SCE_SBL_ERROR_AIMGR_INVALID_ARG;

	memcpy(block, certBuf + 160u, sizeof(block));
	ret = aimgrDecryptAndVerifyCertBlock(block, sizeof(block), 0u);
	if (ret == 0)
		memcpy(outHeader, block, 16u);
	return ret;
}

/* 0x80b620 (name ours) */
int aimgrVerifyCertAndExtractPayload(const uint8_t *certBuf, void *outPayload,
		uint32_t outSize)
{
	uint8_t block[256];
	int ret;

	if (outSize < 80u)
		return SCE_SBL_ERROR_AIMGR_INVALID_ARG;

	memcpy(block, certBuf + 160u, sizeof(block));
	ret = aimgrDecryptAndVerifyCertBlock(block, sizeof(block), 0u);
	if (ret == 0)
		memcpy(outPayload, certBuf + 176u, 80u);
	return ret;
}

/* 0x80b698 (name ours) */
int aimgrSetupCertKeyring(void)
{
	uint32_t status;

	REG32(0xe0050000u) = (uint32_t)(uintptr_t)s_aimgrCertKeySeed;
	REG32(0xe0050004u) = 0u;
	REG32(0xe0050008u) = 16u;
	REG32(0xe005000cu) = 0x10000001u;
	REG32(0xe0050010u) = 0x204u;
	REG32(0xe005001cu) = 1u;

	do {
		status = REG32(0xe0050024u);
	} while ((status & 1u) != 0u);

	REG32(0xe0030028u) = 0u;
	if ((REG32(0xe003002cu) & 2u) == 0u)
		return SCE_SBL_ERROR_AIMGR_KEY_NOT_READY;
	return (int)status;
}

/* 0x80b71a (name ours) */
int aimgrComputeCertCmac(void *outMac, const void *src, uint32_t size)
{
	uint32_t status;

	REG32(0xe0050000u) = (uint32_t)(uintptr_t)src;
	REG32(0xe0050004u) = (uint32_t)(uintptr_t)outMac;
	REG32(0xe0050008u) = size & 0x00ffffffu;
	REG32(0xe005000cu) = 0x33bu;
	REG32(0xe0050010u) = 0x212u;
	REG32(0xe005001cu) = 1u;

	do {
		status = REG32(0xe0050024u);
	} while ((status & 1u) != 0u);
	return (int)status;
}

/* 0x80b760 (name ours) */
int aimgrDecryptCertTag(void *outTag, const void *inTag, uint32_t size)
{
	uint32_t status;

	if (inTag == NULL || outTag == NULL || size != 16u)
		return SCE_SBL_ERROR_AIMGR_INVALID_ARG;

	REG32(0xe0030028u) = 0u;
	if (((REG32(0xe003002cu) & 2u) >> 1) != 1u)
		return SCE_SBL_ERROR_AIMGR_KEY_NOT_READY;

	REG32(0xe0050000u) = (uint32_t)(uintptr_t)inTag;
	REG32(0xe0050004u) = (uint32_t)(uintptr_t)outTag;
	REG32(0xe0050008u) = size;
	REG32(0xe005000cu) = 0x102u;
	REG32(0xe0050010u) = 0u;
	REG32(0xe005001cu) = 1u;

	do {
		status = REG32(0xe0050024u);
	} while ((status & 1u) != 0u);
	return (int)status;
}

/* 0x80b7d4 (name ours) */
int aimgrDecryptAndVerifyCertBlock(const uint8_t *certBlock, uint32_t size,
		uint32_t unused)
{
	uint8_t decryptedTag[16];
	uint8_t computedMac[16];
	int ret;

	(void)unused;
	if (size != 256u)
		return SCE_SBL_ERROR_AIMGR_INVALID_ARG;

	memset(computedMac, 0, sizeof(computedMac));
	memset(decryptedTag, 0, sizeof(decryptedTag));

	ret = aimgrSetupCertKeyring();
	if (ret != 0)
		return ret;

	ret = aimgrComputeCertCmac(computedMac, certBlock, 216u);
	if (ret != 0)
		return ret;

	ret = aimgrDecryptCertTag(decryptedTag, certBlock + 216u, 16u);
	if (ret != 0)
		return ret;

	if (timingsafeBcmp(computedMac, decryptedTag, 16u) != 0)
		return SCE_SBL_ERROR_AIMGR_BAD_DIGEST;
	return 0;
}

/* 0x80b852 (name ours) */
int16_t aimgrExtractSubCodeBe(uint32_t factoryWord)
{
	return bswap16Sm((uint16_t)(bswap32Sm(factoryWord) >> 26));
}

/* 0x80b86a (name ours) */
uint32_t htole16Sm(uint32_t val)
{
	return val & 0xffffu;
}

/* 0x80b870 (name ours) */
uint32_t le16tohSm(uint32_t val)
{
	return val & 0xffffu;
}

/* 0x80b876 (name ours) */
uint32_t htole32Sm(uint32_t val)
{
	return val;
}

/* 0x80b87a (name ours) */
uint32_t le32tohSm(uint32_t val)
{
	return val;
}

/* 0x80b87e (name ours) */
uint64_t *htole64Sm(uint64_t *out, const uint64_t *in)
{
	*out = *in;
	return out;
}

/* 0x80b88e (name ours) */
uint64_t *le64tohSm(uint64_t *out, const uint64_t *in)
{
	*out = *in;
	return out;
}

/* 0x80b89e (name ours) */
int16_t bswap16Sm(uint32_t val)
{
	volatile union {
		uint8_t bytes[2];
		int16_t s;
	} conv;
	uint16_t half = (uint16_t)val;

	conv.bytes[0] = (uint8_t)(half >> 8);
	conv.bytes[1] = (uint8_t)half;
	return conv.s;
}

/* 0x80b8b6 (name ours) */
int16_t htobe16Sm(uint32_t val)
{
	return bswap16Sm(val);
}

/* 0x80b8ba (name ours) */
int16_t be16tohSm(uint32_t val)
{
	return bswap16Sm(val);
}

/* 0x80b8be (name ours) */
uint32_t bswap32Sm(uint32_t val)
{
	volatile union {
		uint8_t bytes[4];
		uint32_t w;
	} conv;

	conv.bytes[0] = (uint8_t)(val >> 24);
	conv.bytes[1] = (uint8_t)(val >> 16);
	conv.bytes[2] = (uint8_t)(val >> 8);
	conv.bytes[3] = (uint8_t)val;
	return conv.w;
}

/* 0x80b8e0 (name ours) */
uint32_t htobe32Sm(uint32_t val)
{
	return bswap32Sm(val);
}

/* 0x80b8e4 (name ours) */
uint32_t be32tohSm(uint32_t val)
{
	return bswap32Sm(val);
}

/* 0x80b8e8 (name ours) */
uint64_t *bswap64Sm(uint64_t *out, const uint64_t *in)
{
	uint8_t *bytes = (uint8_t *)out;
	uint32_t i;

	*out = *in;
	for (i = 0u; i < 4u; i++) {
		uint8_t saved = bytes[i];

		bytes[i] = bytes[7u - i];
		bytes[7u - i] = saved;
	}
	return out;
}

/* 0x80b912 (name ours) */
uint64_t *htobe64Sm(uint64_t *out, const uint64_t *in)
{
	uint64_t val = *in;
	uint64_t res;

	bswap64Sm(&res, &val);
	*out = res;
	return out;
}

/* 0x80b940 (name ours) */
uint64_t *be64tohSm(uint64_t *out, const uint64_t *in)
{
	uint64_t val = *in;
	uint64_t res;

	bswap64Sm(&res, &val);
	*out = res;
	return out;
}

/* 0x80b96e (name ours) */
int aimgrFillRandomBytes(uint8_t *dst, uint32_t size)
{
	uint32_t offset = 0u;

	while (size != 0u) {
		uint32_t chunk = (size < 5u) ? size : 4u;
		uint32_t rndWord = REG32(0xe005003cu);

		memcpy(dst + offset, &rndWord, chunk);
		size -= chunk;
		offset += chunk;
	}
	return 0;
}

} /* extern "C" */
