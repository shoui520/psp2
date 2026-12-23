/*
 * wps_dh.c - 1536-bit Diffie-Hellman bignum helpers for WPS static library
 * (0x8119ab8c..0x8119b088, 0x8119b4c0..0x8119b5b0).
 */

#include "wps_internal.h"
#include <driver/rsa.h>
#include <driver/rsa_arithmetic.h>

static void wpsBnGenRandomBelow(SceUInt32 *dst, const SceUInt32 *upper, SceInt32 words)
{
	SceInt32 i;
	SceUInt32 zeroBits;
	SceInt32 effWords;
	SceUInt32 bitRem;

	if (MarlinRsaHasRandomGenerator() == 0)
		return;

	zeroBits = 0;
	i = words - 1;
	{
		SceUInt32 lz = 32;
		while (i >= 0 && lz == 32) {
			SceUInt32 w = upper[i];
			SceUInt32 shift16 = (SceUInt32)((SceInt32)(-(SceInt32)(w >> 16)) >> 16) & 16U;
			SceUInt32 shifted = w >> shift16;
			SceUInt32 shift8 = (SceUInt32)((SceInt32)(shifted - 256U) >> 16) & 8U;
			shifted <<= shift8;
			SceUInt32 acc = (16U - shift16) + shift8;
			SceUInt32 shift4 = (SceUInt32)((SceInt32)(shifted - 4096U) >> 16) & 4U;
			shifted <<= shift4;
			acc += shift4;
			SceUInt32 shift2 = (SceUInt32)((SceInt32)(shifted - 16384U) >> 16) & 2U;
			shifted <<= shift2;
			acc += shift2;
			SceUInt32 bit = (shifted >> 14) & ~(shifted >> 15);
			lz = acc - bit + 2U;
			zeroBits += lz;
			i--;
		}
	}

	effWords = words - (SceInt32)(zeroBits >> 5);
	bitRem = zeroBits & 31U;
	if (effWords <= 0)
		return;

	MarlinRsaGenerateRandom((unsigned char *)dst, effWords * 4);
	dst[effWords - 1] &= (0xFFFFFFFFU >> bitRem);
	if (MarlinIntegerWordsGreater(upper, dst, effWords) == 0)
		MarlinSubtractIntegerWords(dst, dst, upper, effWords, 0);

	for (i = words - 1; i >= effWords; i--)
		dst[i] = 0;
}

SceInt32 wpsBnFromBigEndian(SceUInt32 *dst, SceUInt32 dstWords, const SceUInt8 *src, SceUInt32 srcBytes)
{
	SceUInt32 capBytes = dstWords * 4U;
	const SceUInt8 *start = src;
	const SceUInt8 *end = src + srcBytes;
	SceUInt32 *dstEnd = dst + dstWords;
	SceUInt32 *cur = dst - 1;
	SceUInt32 shift = 32;

	if ((SceInt32)srcBytes > (SceInt32)capBytes)
		start = end - capBytes;

	while (end > start) {
		if (shift == 32) {
			cur = dst;
			*dst++ = 0;
			shift = 0;
		}
		end--;
		*cur |= ((SceUInt32)*end) << shift;
		shift += 8;
	}

	while (dst < dstEnd)
		*dst++ = 0;

	return 0;
}

SceInt32 wpsDhGenKeysBn(SceUInt32 *pubOut, SceUInt32 *privOut, const WpsDhParams *params)
{
	SceUInt32 pMinus1[48];
	SceUInt32 privTmp[48];
	SceUInt32 baseBuf[96];
	SceInt32 i;
	SceUInt32 inv;
	SceUInt32 mask;

	if (MarlinRsaHasRandomGenerator() == 0)
		return -1;
	if ((SceInt32)params->prime[47] >= 0)
		return -1;
	if ((params->prime[0] & 1U) == 0)
		return -1;

	for (i = 1; i < 48; i++) {
		baseBuf[i] = 0;
		baseBuf[48 + i] = 0;
	}
	baseBuf[0] = 1;
	baseBuf[48] = 2;

	if (MarlinIntegerWordsGreater(&baseBuf[48], params->generator, 48) == 1)
		return -1;
	if (MarlinIntegerWordsGreater(&baseBuf[48], params->q, 48) == 1)
		return -1;

	for (i = 1; i < 48; i++)
		pMinus1[i] = params->prime[i];
	pMinus1[0] = params->prime[0] & 0xFFFFFFFEU;

	MarlinSubtractIntegerWords(baseBuf, pMinus1, baseBuf, 48, 0);
	if (MarlinIntegerWordsGreater(params->generator, baseBuf, 48) == 1)
		return -1;
	if (MarlinIntegerWordsGreater(params->q, pMinus1, 48) == 1)
		return -1;

	for (i = 0; i < 48; i++) {
		baseBuf[i] = 0;
		baseBuf[48 + i] = params->generator[i];
	}

	inv = 1;
	for (mask = 2; mask != 0; mask <<= 1) {
		inv |= (inv * (0U - params->prime[0])) & mask;
	}

	MarlinRemainderIntegerWords(baseBuf, baseBuf, 96, params->prime, 48);

	for (;;) {
		SceInt32 idx;
		SceUInt32 badSmall;
		SceUInt32 badLarge;

		do {
			wpsBnGenRandomBelow(privTmp, params->q, 48);
			idx = 47;
			while (idx >= 0 && privTmp[idx] == 0)
				idx--;
		} while (idx < 0);

		MarlinMontgomeryPower(&baseBuf[48], baseBuf, privTmp, params->prime, 48, inv);
		MarlinMontgomeryReduce(&baseBuf[48], &baseBuf[48], 48, params->prime, 48, inv);

		idx = 47;
		while (idx > 0 && baseBuf[48 + idx] == 0)
			idx--;
		badSmall = ((baseBuf[48] <= 1U) ? 1U : 0U) & (SceUInt32)((idx <= 0) ? 1 : 0);
		badLarge = (MarlinIntegerWordsGreater(pMinus1, &baseBuf[48], 48) == 0) ? 1U : 0U;
		if ((badSmall | badLarge) == 0)
			break;
	}

	for (i = 0; i < 48; i++) {
		pubOut[i] = baseBuf[48 + i];
		privOut[i] = privTmp[i];
	}
	return 0;
}

SceInt32 wpsDhComputeBn(SceUInt32 *outSecret, const SceUInt32 *peerPub,
                        const SceUInt32 *privKey, const WpsDhParams *params)
{
	SceUInt32 work[96];
	SceInt32 i;
	SceUInt32 inv;
	SceUInt32 mask;

	if ((SceInt32)params->prime[47] >= 0)
		return -1;
	if ((params->prime[0] & 1U) == 0)
		return -1;

	for (i = 1; i < 48; i++) {
		work[i] = 0;
		work[48 + i] = 0;
	}
	work[0] = 1;
	work[48] = 2;

	if (MarlinIntegerWordsGreater(&work[48], params->q, 48) == 1)
		return -1;
	if (MarlinIntegerWordsGreater(&work[48], peerPub, 48) == 1)
		return -1;
	if (MarlinIntegerWordsGreater(work, privKey, 48) == 1)
		return -1;

	for (i = 1; i < 48; i++)
		work[48 + i] = params->prime[i];
	work[48] = params->prime[0] & 0xFFFFFFFEU;

	if (MarlinIntegerWordsGreater(params->q, &work[48], 48) == 1)
		return -1;

	MarlinSubtractIntegerWords(&work[48], &work[48], work, 48, 0);
	MarlinSubtractIntegerWords(work, params->q, work, 48, 0);

	if (MarlinIntegerWordsGreater(peerPub, &work[48], 48) == 1)
		return -1;
	if (MarlinIntegerWordsGreater(privKey, work, 48) == 1)
		return -1;

	for (i = 0; i < 48; i++) {
		work[i] = 0;
		work[48 + i] = peerPub[i];
	}

	inv = 1;
	for (mask = 2; mask != 0; mask <<= 1) {
		inv |= (inv * (0U - params->prime[0])) & mask;
	}

	MarlinRemainderIntegerWords(work, work, 96, params->prime, 48);
	MarlinMontgomeryPower(work, work, privKey, params->prime, 48, inv);
	MarlinMontgomeryReduce(outSecret, work, 48, params->prime, 48, inv);
	return 0;
}

SceInt32 wpsBnToBigEndian(SceUInt8 *dst, SceUInt32 dstBytes, const SceUInt32 *src, SceUInt32 srcWords)
{
	SceUInt32 totalBytes = srcWords * 4U;
	const SceUInt32 *ptr = src + srcWords;
	SceUInt8 *end;
	SceUInt32 shift = 0;

	if ((SceInt32)dstBytes > (SceInt32)totalBytes)
		dstBytes = totalBytes;

	end = dst + dstBytes;
	while (dst < end) {
		if (shift == 0) {
			shift = 32;
			ptr--;
		}
		shift -= 8;
		*dst++ = (SceUInt8)(*ptr >> shift);
	}
	return 0;
}
