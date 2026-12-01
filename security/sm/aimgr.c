/*
 * aimgr.c: Shared Console ID (keyring slot 0x509) and OpenPSID (keyring slot
 * 0x50d) accessors, product/sub-product target classification (SceSblAIMgr),
 * and big/little-endian byte-swap helpers for os0:sm secure modules.
 *
 * Internal function names are ours.
 */

#include "sm_common.h"

typedef struct SceAimgrConsoleId {
	uint8_t headerBytes[2];		/* 0x00..0x01 */
	uint8_t companyCode[2];		/* 0x02..0x03 (big-endian) */
	uint8_t productCode[2];		/* 0x04..0x05 (big-endian) */
	uint8_t productSubCode[2];	/* 0x06..0x07 (big-endian) */
	uint32_t factoryWord;		/* 0x08..0x0b */
	uint32_t serialWord;		/* 0x0c..0x0f */
} SceAimgrConsoleId;

_Static_assert(sizeof(SceAimgrConsoleId) == 16, "SceAimgrConsoleId size");

static __attribute__((always_inline)) inline uint16_t readPairU16(const uint8_t pair[2])
{
	return (uint16_t)((uint16_t)pair[0] | ((uint16_t)pair[1] << 8));
}

static __attribute__((always_inline)) inline void writePairU16(uint8_t pair[2], uint16_t val)
{
	pair[0] = (uint8_t)val;
	pair[1] = (uint8_t)(val >> 8);
}

/* (name ours) */
void aimgrReadKeyringSlot(uint32_t slotIndex, uint32_t *outWords)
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

/* (name ours) */
void aimgrClearConsoleId(void *cidBuf)
{
	memset(cidBuf, 0, 16u);
}

/* (name ours) */
void aimgrClearConsoleId2(void *cidBuf)
{
	memset(cidBuf, 0, 16u);
}

/* (name ours) */
void aimgrReadConsoleId(void *outCid)
{
	uint32_t keyringBuf[8];

	aimgrReadKeyringSlot(0x509u, keyringBuf);
	memcpy(outCid, keyringBuf, 16u);
}

/* (name ours) */
void aimgrReadConsoleIdAlias1(void *outCid)
{
	aimgrReadConsoleId(outCid);
}

/* (name ours) */
void aimgrReadConsoleIdAlias2(void *outCid)
{
	aimgrReadConsoleId(outCid);
}

/* (name ours) */
int aimgrIsTool(const uint8_t *cid)
{
	const SceAimgrConsoleId *id = (const SceAimgrConsoleId *)cid;
	uint16_t prodCode = (uint16_t)bswap16Sm(readPairU16(id->productCode));

	return (prodCode == 0x0100u);
}

/* (name ours) */
int aimgrIsTest(const uint8_t *cid)
{
	const SceAimgrConsoleId *id = (const SceAimgrConsoleId *)cid;
	uint16_t prodCode = (uint16_t)bswap16Sm(readPairU16(id->productCode));

	return (prodCode == 0x0101u);
}

/* (name ours) */
int aimgrIsDex(const uint8_t *cid)
{
	const SceAimgrConsoleId *id = (const SceAimgrConsoleId *)cid;
	uint16_t prodCode = (uint16_t)bswap16Sm(readPairU16(id->productCode));

	return (prodCode == 0x0102u);
}

/* (name ours) */
int aimgrIsTestSubcodeFour(const uint8_t *cid)
{
	const SceAimgrConsoleId *id = (const SceAimgrConsoleId *)cid;
	uint16_t prodCode = (uint16_t)bswap16Sm(readPairU16(id->productCode));

	if (prodCode == 0x0101u) {
		uint16_t subCode = (uint16_t)bswap16Sm(readPairU16(id->productSubCode));

		return (subCode == 4u);
	}
	return 0;
}

/* (name ours) */
int aimgrIsCexSubcodeTwo(const uint8_t *cid)
{
	const SceAimgrConsoleId *id = (const SceAimgrConsoleId *)cid;
	uint16_t prodCode = (uint16_t)bswap16Sm(readPairU16(id->productCode));

	if (prodCode == 0x0103u) {
		uint16_t subCode = (uint16_t)bswap16Sm(readPairU16(id->productSubCode));

		return (subCode == 2u);
	}
	return 0;
}

/* (name ours) */
int16_t aimgrExtractProductSubCode(const uint8_t *cid, uint32_t factoryWord)
{
	(void)cid;
	return bswap16Sm((uint16_t)(bswap32Sm(factoryWord) >> 26));
}

/* (name ours) */
int aimgrIsCexSub16Factory36(const uint8_t *cid)
{
	const SceAimgrConsoleId *id = (const SceAimgrConsoleId *)cid;
	uint32_t extraCode = (uint16_t)aimgrExtractProductSubCode(cid, id->factoryWord);
	uint16_t prodCode = (uint16_t)bswap16Sm(readPairU16(id->productCode));

	if (prodCode == 0x0103u &&
	    (uint16_t)bswap16Sm(readPairU16(id->productSubCode)) == 0x0010u) {
		return ((uint16_t)bswap16Sm((uint16_t)extraCode) == 0x0024u);
	}
	return 0;
}

/* (name ours) */
int aimgrIsRetailOrChord(const uint8_t *cid)
{
	const SceAimgrConsoleId *id = (const SceAimgrConsoleId *)cid;

	if ((uint16_t)bswap16Sm(readPairU16(id->productCode)) < 0x0103u ||
	    (uint16_t)bswap16Sm(readPairU16(id->productCode)) > 0x0111u)
		return 0;
	return (aimgrIsCexSub16Factory36(cid) == 0);
}

/* (name ours) */
int aimgrGetConsoleId(const uint8_t *rawCid, uint8_t *outCid)
{
	const SceAimgrConsoleId *src = (const SceAimgrConsoleId *)rawCid;
	SceAimgrConsoleId *dst = (SceAimgrConsoleId *)outCid;
	uint8_t facA, facB, facC, facD;
	uint8_t serA, serB, serC, serD;

	dst->headerBytes[0] = src->headerBytes[0];
	dst->headerBytes[1] = src->headerBytes[1];
	writePairU16(dst->companyCode, (uint16_t)bswap16Sm(readPairU16(src->companyCode)));
	writePairU16(dst->productCode, (uint16_t)bswap16Sm(readPairU16(src->productCode)));
	writePairU16(dst->productSubCode, (uint16_t)bswap16Sm(readPairU16(src->productSubCode)));
	facA = rawCid[8];
	facB = rawCid[9];
	facC = rawCid[10];
	facD = rawCid[11];
	outCid[8] = facA;
	outCid[9] = facB;
	outCid[10] = facC;
	outCid[11] = facD;
	serA = rawCid[12];
	serB = rawCid[13];
	serC = rawCid[14];
	serD = rawCid[15];
	outCid[12] = serA;
	outCid[13] = serB;
	outCid[14] = serC;
	outCid[15] = serD;
	return 0;
}

/* (name ours) */
int aimgrGetOpenPsId(uint32_t unused, void *outOpenPsId)
{
	uint32_t keyringBuf[8];

	(void)unused;
	aimgrReadKeyringSlot(0x50du, keyringBuf);
	memcpy(outOpenPsId, keyringBuf, 16u);
	return 0;
}

/* (name ours) */
int aimgrIsDolceHardware(void)
{
	union {
		uint8_t bytes[4];
		uint32_t word;
	} hwInfo;
	uint32_t hwClass;

	hwInfo.word = 0u;
	hwInfo.bytes[0] = REG8(0xe0062360u);
	hwInfo.bytes[1] = REG8(0xe0062361u);
	hwInfo.bytes[2] = REG8(0xe0062362u);
	hwInfo.bytes[3] = REG8(0xe0062363u);

	hwClass = hwInfo.word & 0x00ff0000u;
	if (hwClass == 0x00700000u || hwClass == 0x00720000u || hwClass == 0x00510000u)
		return 1;
	return 0;
}

/* (name ours) */
int aimgrIsNotDolceHardware(void)
{
	return (aimgrIsDolceHardware() == 0);
}

/* (name ours) */
int aimgrIsGenuineVshTarget(const uint8_t *cid)
{
	const SceAimgrConsoleId *id = (const SceAimgrConsoleId *)cid;
	uint16_t prodCode = (uint16_t)bswap16Sm(readPairU16(id->productCode));

	if ((prodCode == 0x0100u &&
	     (uint16_t)bswap16Sm(readPairU16(id->productSubCode)) == 0x0408u) ||
	    ((uint16_t)bswap16Sm(readPairU16(id->productSubCode)) & 0x0200u) != 0u) {
		return 1;
	}
	if (aimgrIsCexSub16Factory36(cid) == 0)
		return 0;
	return (aimgrIsDolceHardware() != 0);
}

/* (name ours) */
int aimgrIsValidProductTarget(const uint8_t *cid)
{
	const SceAimgrConsoleId *id = (const SceAimgrConsoleId *)cid;

	if ((uint16_t)bswap16Sm(readPairU16(id->productCode)) < 0x0100u ||
	    (uint16_t)bswap16Sm(readPairU16(id->productCode)) > 0x0111u ||
	    aimgrIsGenuineVshTarget(cid) != 0) {
		if (aimgrIsCexSub16Factory36(cid) == 0)
			return 0;
		return (aimgrIsNotDolceHardware() != 0);
	}
	return 1;
}

/* (name ours) */
uint32_t htole16Sm(uint32_t val)
{
	return val & 0xffffu;
}

/* (name ours) */
uint32_t le16tohSm(uint32_t val)
{
	return val & 0xffffu;
}

/* (name ours) */
uint32_t htole32Sm(uint32_t val)
{
	return val;
}

/* (name ours) */
uint32_t le32tohSm(uint32_t val)
{
	return val;
}

/* (name ours) */
uint64_t *htole64Sm(uint64_t *out, const uint64_t *in)
{
	*out = *in;
	return out;
}

/* (name ours) */
uint64_t *le64tohSm(uint64_t *out, const uint64_t *in)
{
	*out = *in;
	return out;
}

/* (name ours) */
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

/* (name ours) */
int16_t htobe16Sm(uint32_t val)
{
	return bswap16Sm(val);
}

/* (name ours) */
int16_t be16tohSm(uint32_t val)
{
	return bswap16Sm(val);
}

/* (name ours) */
uint32_t bswap32Sm(uint32_t val)
{
	union {
		uint8_t bytes[4];
		uint32_t w;
	} conv;

	conv.bytes[0] = (uint8_t)(val >> 24);
	conv.bytes[1] = (uint8_t)(val >> 16);
	conv.bytes[2] = (uint8_t)(val >> 8);
	conv.bytes[3] = (uint8_t)val;
	return conv.w;
}

/* (name ours) */
uint32_t htobe32Sm(uint32_t val)
{
	return bswap32Sm(val);
}

/* (name ours) */
uint32_t be32tohSm(uint32_t val)
{
	return bswap32Sm(val);
}

/* (name ours) */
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

/* (name ours) */
uint64_t *htobe64Sm(uint64_t *out, const uint64_t *in)
{
	uint64_t val = *in;
	uint64_t res;

	bswap64Sm(&res, &val);
	*out = res;
	return out;
}

/* (name ours) */
uint64_t *be64tohSm(uint64_t *out, const uint64_t *in)
{
	uint64_t val = *in;
	uint64_t res;

	bswap64Sm(&res, &val);
	*out = res;
	return out;
}
