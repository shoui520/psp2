/*
 * aimgr.c: Console ID (keyring slot 0x509) and OpenPSID (keyring slot 0x50d)
 * accessors, product/sub-product target classification (SceSblAIMgr), and
 * big/little-endian byte-swap helpers (0x805f2c..0x8064df).
 *
 * Internal function names are ours.
 */

#include "secure_kernel.h"

/* ============================================================================
 * Console ID / OpenPSID & Target Classification (0x805f2c..0x8063db)
 * ============================================================================ */

/* 0x805f2c (name ours) */
void aimgrReadKeyringSlot32(uint32_t slotIndex, uint32_t *outWords8)
{
	uint32_t off = slotIndex * 0x20u;

	outWords8[0] = REG32(0xe0058000u + off);
	outWords8[1] = REG32(0xe0058004u + off);
	outWords8[2] = REG32(0xe0058008u + off);
	outWords8[3] = REG32(0xe005800cu + off);
	outWords8[4] = REG32(0xe0058010u + off);
	outWords8[5] = REG32(0xe0058014u + off);
	outWords8[6] = REG32(0xe0058018u + off);
	outWords8[7] = REG32(0xe005801cu + off);
}

/* 0x805f76 (name ours) */
void clearConsoleIdBuffer16(void *buf16)
{
	memset(buf16, 0, 16u);
}

/* 0x805f7e (name ours) */
void wipeConsoleIdBuffer16(void *buf16)
{
	memset(buf16, 0, 16u);
}

/* 0x805f86 (name ours) */
void readConsoleIdRaw16(void *out16)
{
	uint32_t slot509[8];

	aimgrReadKeyringSlot32(0x509u, slot509);
	memcpy(out16, slot509, 16u);
}

/* 0x805fb0 (name ours) */
void readConsoleIdRaw16Alias1(void *out16)
{
	readConsoleIdRaw16(out16);
}

/* 0x805fb4 (name ours) */
void readConsoleIdRaw16Alias2(void *out16)
{
	readConsoleIdRaw16(out16);
}

static inline __attribute__((always_inline)) uint16_t aimgrReadLe16(const uint8_t *p)
{
	return (uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8));
}

/* 0x805fb8 (name ours) */
int aimgrIsTool(const uint8_t *cid)
{
	uint16_t prodCode = (uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u));

	return (prodCode == 0x0100u);
}

/* 0x805fdc (name ours) */
int aimgrIsTest(const uint8_t *cid)
{
	uint16_t prodCode = (uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u));

	return (prodCode == 0x0101u);
}

/* 0x806000 (name ours) */
int aimgrIsDex(const uint8_t *cid)
{
	uint16_t prodCode = (uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u));

	return (prodCode == 0x0102u);
}

/* 0x806024 (name ours) */
int aimgrIsTestSub4(const uint8_t *cid)
{
	uint16_t prodCode = (uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u));

	if (prodCode == 0x0101u) {
		uint16_t subCode = (uint16_t)bswap16Sk(aimgrReadLe16(cid + 6u));

		return (subCode == 4u);
	}
	return 0;
}

/* 0x80606a (name ours) */
int aimgrIsCexSub2(const uint8_t *cid)
{
	uint16_t prodCode = (uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u));

	if (prodCode == 0x0103u) {
		uint16_t subCode = (uint16_t)bswap16Sk(aimgrReadLe16(cid + 6u));

		return (subCode == 2u);
	}
	return 0;
}

/* 0x8060b0 (name ours) */
int32_t aimgrExtractProductSubCode(const uint8_t *cid, uint32_t rawWord2)
{
	(void)cid;
	return bswap16Sk(bswap32Sk(rawWord2) >> 26);
}

/* 0x8060ca (name ours) */
int aimgrIsCexSub16Factory36(const uint8_t *cid)
{
	uint32_t extraCode = (uint32_t)aimgrExtractProductSubCode(cid, *(const uint32_t *)(cid + 8u)) & 0xffffu;
	uint16_t prodCode = (uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u));

	if (prodCode == 0x0103u &&
	    (uint16_t)bswap16Sk(aimgrReadLe16(cid + 6u)) == 0x0010u) {
		return ((uint16_t)bswap16Sk(extraCode) == 0x0024u);
	}
	return 0;
}

/* 0x80612e (name ours) */
int aimgrIsRetailOrChord(const uint8_t *cid)
{
	if ((uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u)) < 0x0103u ||
	    (uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u)) > 0x0111u)
		return 0;
	return (aimgrIsCexSub16Factory36(cid) == 0);
}

/* 0x80617c (name ours) */
int aimgrGetConsoleId(const uint8_t *rawCid, uint8_t *outCid)
{
	uint16_t f2;
	uint16_t f4;
	uint16_t f6;
	uint8_t b8, b9, b10, b11;
	uint8_t b12, b13, b14, b15;

	outCid[0] = rawCid[0];
	outCid[1] = rawCid[1];

	f2 = (uint16_t)bswap16Sk(aimgrReadLe16(rawCid + 2u));
	outCid[2] = (uint8_t)f2;
	outCid[3] = (uint8_t)(f2 >> 8);

	f4 = (uint16_t)bswap16Sk(aimgrReadLe16(rawCid + 4u));
	outCid[4] = (uint8_t)f4;
	outCid[5] = (uint8_t)(f4 >> 8);

	f6 = (uint16_t)bswap16Sk(aimgrReadLe16(rawCid + 6u));
	outCid[6] = (uint8_t)f6;
	outCid[7] = (uint8_t)(f6 >> 8);

	b8 = rawCid[8];
	b9 = rawCid[9];
	b10 = rawCid[10];
	b11 = rawCid[11];
	outCid[8] = b8;
	outCid[9] = b9;
	outCid[10] = b10;
	outCid[11] = b11;

	b12 = rawCid[12];
	b13 = rawCid[13];
	b14 = rawCid[14];
	b15 = rawCid[15];
	outCid[12] = b12;
	outCid[13] = b13;
	outCid[14] = b14;
	outCid[15] = b15;
	return 0;
}

/* 0x806262 (name ours) */
int aimgrGetOpenPsId(uint32_t unused, void *outOpenPsId16)
{
	uint32_t slot50d[8];

	(void)unused;
	aimgrReadKeyringSlot32(0x50du, slot50d);
	memcpy(outOpenPsId16, slot50d, 16u);
	return 0;
}

/* 0x80628e (name ours) */
int aimgrIsDolceHardware(void)
{
	union {
		uint8_t b[4];
		uint32_t w;
	} hw;
	uint32_t m;

	hw.w = 0u;
	hw.b[0] = REG8(0xe0062360u);
	hw.b[1] = REG8(0xe0062361u);
	hw.b[2] = REG8(0xe0062362u);
	hw.b[3] = REG8(0xe0062363u);

	m = hw.w & 0x00ff0000u;
	return (m == 0x00700000u || m == 0x00720000u || m == 0x00510000u);
}

/* 0x8062f6 (name ours) */
int aimgrIsNotDolceHardware(void)
{
	return (aimgrIsDolceHardware() == 0);
}

/* 0x806306 (name ours) */
int aimgrIsGenuineVshTarget(const uint8_t *cid)
{
	uint16_t prodCode = (uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u));

	if ((prodCode == 0x0100u &&
	     (uint16_t)bswap16Sk(aimgrReadLe16(cid + 6u)) == 0x0408u) ||
	    ((uint16_t)bswap16Sk(aimgrReadLe16(cid + 6u)) & 0x0200u) != 0u) {
		return 1;
	}
	if (aimgrIsCexSub16Factory36(cid) == 0)
		return 0;
	return (aimgrIsDolceHardware() != 0);
}

/* 0x80637a (name ours) */
int aimgrIsValidProductTarget(const uint8_t *cid)
{
	if ((uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u)) < 0x0100u ||
	    (uint16_t)bswap16Sk(aimgrReadLe16(cid + 4u)) > 0x0111u ||
	    aimgrIsGenuineVshTarget(cid) != 0) {
		if (aimgrIsCexSub16Factory36(cid) == 0)
			return 0;
		return (aimgrIsNotDolceHardware() != 0);
	}
	return 1;
}

/* ============================================================================
 * Endian Conversion Helpers (0x8063dc..0x8064df)
 * ============================================================================ */

/* 0x8063dc (name ours) */
uint32_t htole16Sk(uint32_t v)
{
	return v & 0xffffu;
}

/* 0x8063e2 (name ours) */
uint32_t le16tohSk(uint32_t v)
{
	return v & 0xffffu;
}

/* 0x8063e8 (name ours) */
uint32_t htole32Sk(uint32_t v)
{
	return v;
}

/* 0x8063ec (name ours) */
uint32_t le32tohSk(uint32_t v)
{
	return v;
}

/* 0x8063f0 (name ours) */
uint64_t *htole64Sk(uint64_t *out, const uint64_t *in)
{
	*out = *in;
	return out;
}

/* 0x806400 (name ours) */
uint64_t *le64tohSk(uint64_t *out, const uint64_t *in)
{
	*out = *in;
	return out;
}

/* 0x806410 (name ours) */
int32_t bswap16Sk(uint32_t v)
{
	union {
		uint8_t b[2];
		int16_t s;
	} u;

	__asm__ volatile ("");
	u.b[0] = (uint8_t)(v >> 8);
	u.b[1] = (uint8_t)v;
	return (int32_t)u.s;
}

/* 0x806428 (name ours) */
int32_t htobe16Sk(uint32_t v)
{
	return bswap16Sk(v);
}

/* 0x80642c (name ours) */
int32_t be16tohSk(uint32_t v)
{
	return bswap16Sk(v);
}

/* 0x806430 (name ours) */
uint32_t bswap32Sk(uint32_t v)
{
	union {
		uint8_t b[4];
		uint32_t w;
	} u;

	u.b[0] = (uint8_t)(v >> 24);
	u.b[1] = (uint8_t)(v >> 16);
	u.b[2] = (uint8_t)(v >> 8);
	u.b[3] = (uint8_t)v;
	return u.w;
}

/* 0x806452 (name ours) */
uint32_t htobe32Sk(uint32_t v)
{
	return bswap32Sk(v);
}

/* 0x806456 (name ours) */
uint32_t be32tohSk(uint32_t v)
{
	return bswap32Sk(v);
}

/* 0x80645a (name ours) */
uint64_t *bswap64Sk(uint64_t *out, const uint64_t *in)
{
	uint8_t *b = (uint8_t *)out;
	uint32_t i;

	*out = *in;
	for (i = 0u; i < 4u; i++) {
		uint8_t tmp = b[i];

		b[i] = b[7u - i];
		b[7u - i] = tmp;
	}
	return out;
}

/* 0x806484 (name ours) */
uint64_t *htobe64Sk(uint64_t *out, const uint64_t *in)
{
	uint64_t val = *in;
	uint64_t res;

	bswap64Sk(&res, &val);
	*out = res;
	return out;
}

/* 0x8064b2 (name ours) */
uint64_t *be64tohSk(uint64_t *out, const uint64_t *in)
{
	uint64_t val = *in;
	uint64_t res;

	bswap64Sk(&res, &val);
	*out = res;
	return out;
}
