#include "g729_internal.h"

/* Bit allocation tables per frame type (Sony exact ITU-T G.729C+ tables) */
const int32_t g_g729BitsNo8k[11] = { 8, 10, 8, 1, 13, 4, 7, 5, 13, 4, 7 };

const int32_t g_g729BitsNo64k[10] = { 8, 10, 8, 9, 2, 6, 4, 9, 2, 6 };

const int32_t g_g729BitsNo118kFwd[17] = { 8, 10, 8, 1, 7, 7, 7, 7, 7, 7, 5, 7, 7, 7, 7, 7, 7 };

const int32_t g_g729BitsNo118kBwd[15] = { 8, 1, 13, 10, 7, 7, 7, 7, 5, 13, 10, 7, 7, 7, 7 };

const int32_t g_g729BitsNoSid[4] = { 1, 5, 4, 5 };

static inline void g729PackBits(uint8_t *outBytes, uint32_t bitPos, int32_t value, int32_t numBits)
{
	uint32_t byteIdx = bitPos >> 3;
	uint32_t bitOff = bitPos & 7U;
	uint32_t shift = 8U - bitOff;
	uint32_t shifted = ((uint32_t)(uint16_t)(value << (16 - numBits))) << shift;
	uint32_t prev = ((uint32_t)((((int32_t)(int8_t)outBytes[byteIdx]) >> shift) << shift)) << 16;
	uint32_t combined = shifted | prev;
	uint8_t tmp[3];
	int32_t endBit = numBits + (int32_t)bitOff;

	tmp[0] = (uint8_t)(combined >> 16);
	tmp[1] = (uint8_t)(combined >> 8);
	tmp[2] = (uint8_t)shifted;
	if (endBit > 0) {
		uint32_t lastByte = (uint32_t)(endBit - 1) >> 3;
		for (uint32_t j = 0; j <= lastByte; j++)
			outBytes[byteIdx + j] = tmp[j];
	}
}

static inline int32_t g729UnpackBits(const uint8_t *inBytes, uint32_t bitPos, int32_t numBits)
{
	uint32_t byteIdx = bitPos >> 3;
	uint32_t bitOff = bitPos & 7U;
	uint32_t endBit = (uint32_t)numBits + bitOff;
	uint32_t word;

	if (endBit <= 8U) {
		word = (uint32_t)inBytes[byteIdx] << 16;
	} else if (endBit <= 16U) {
		word = ((uint32_t)inBytes[byteIdx] << 16)
		     | ((uint32_t)inBytes[byteIdx + 1] << 8);
	} else {
		word = ((uint32_t)inBytes[byteIdx] << 16)
		     | ((uint32_t)inBytes[byteIdx + 1] << 8)
		     | (uint32_t)inBytes[byteIdx + 2];
	}
	return (int32_t)(((word << bitOff) & 0xFFFFFFU) >> (24 - numBits));
}

int32_t g729Prm2BitsLd8c(const int32_t *prm, uint8_t *bitstreamOut, int32_t *numBits, G729CngCommonState *cng)
{
	uint32_t bitPos;

	switch (prm[0]) {
	case 0:
		*numBits = 0;
		return 0;
	case 1:
		*numBits = (int32_t)G729_BITS_SID;
		bitPos = 0;
		for (int32_t i = 0; i < 4; i++) {
			g729PackBits(bitstreamOut, bitPos, prm[i + 1], g_g729BitsNoSid[i]);
			bitPos += (uint32_t)g_g729BitsNoSid[i];
		}
		return 0;
	case 2:
		*numBits = (int32_t)G729_BITS_6400;
		bitPos = 0;
		for (int32_t i = 0; i < 10; i++) {
			g729PackBits(bitstreamOut, bitPos, prm[i + 1], g_g729BitsNo64k[i]);
			bitPos += (uint32_t)g_g729BitsNo64k[i];
		}
		return 0;
	case 3:
		*numBits = (int32_t)G729_BITS_8000;
		bitPos = 0;
		for (int32_t i = 0; i < 11; i++) {
			g729PackBits(bitstreamOut, bitPos, prm[i + 1], g_g729BitsNo8k[i]);
			bitPos += (uint32_t)g_g729BitsNo8k[i];
		}
		return 0;
	case 4:
		*numBits = (int32_t)G729_BITS_11800;
		if (prm[1] == 0) {
			bitstreamOut[0] = 0x00U;
			bitPos = 2;
			for (int32_t i = 0; i < 17; i++) {
				g729PackBits(bitstreamOut, bitPos, prm[i + 2], g_g729BitsNo118kFwd[i]);
				bitPos += (uint32_t)g_g729BitsNo118kFwd[i];
			}
		} else {
			bitstreamOut[0] = 0xC0U;
			bitPos = 2;
			for (int32_t i = 0; i < 15; i++) {
				g729PackBits(bitstreamOut, bitPos, prm[i + 2], g_g729BitsNo118kBwd[i]);
				bitPos += (uint32_t)g_g729BitsNo118kBwd[i];
			}
		}
		return 0;
	default:
		cng->internalError = 257;
		return -1;
	}
}

int32_t g729Bits2PrmLd8c(uint8_t *bitstreamIn, int32_t *prm, uint32_t bitLength, int32_t *bfi, G729CngCommonState *cng)
{
	uint32_t bitPos;

	switch (bitLength) {
	case G729_BITS_DTX:
		prm[1] = 0;
		return 0;
	case G729_BITS_SID:
		prm[1] = 1;
		bitPos = 0;
		for (int32_t i = 0; i < 4; i++) {
			prm[i + 2] = g729UnpackBits(bitstreamIn, bitPos, g_g729BitsNoSid[i]);
			bitPos += (uint32_t)g_g729BitsNoSid[i];
		}
		return 0;
	case G729_BITS_6400:
		prm[1] = 2;
		bitPos = 0;
		for (int32_t i = 0; i < 10; i++) {
			prm[i + 2] = g729UnpackBits(bitstreamIn, bitPos, g_g729BitsNo64k[i]);
			bitPos += (uint32_t)g_g729BitsNo64k[i];
		}
		return 0;
	case G729_BITS_8000:
		prm[1] = 3;
		bitPos = 0;
		for (int32_t i = 0; i < 11; i++) {
			prm[i + 2] = g729UnpackBits(bitstreamIn, bitPos, g_g729BitsNo8k[i]);
			bitPos += (uint32_t)g_g729BitsNo8k[i];
		}
		return 0;
	case G729_BITS_11800: {
		prm[1] = 4;
		uint32_t firstByte = bitstreamIn[0];
		int32_t bit0 = (int32_t)(firstByte >> 7);
		int32_t bit1 = (int32_t)((firstByte & 0x40U) != 0U);
		if (bit0 != bit1) {
			*bfi = 1;
			bitstreamIn[0] &= 0xC0U;
			for (int32_t i = 1; i < 15; i++)
				bitstreamIn[i] = 0;
		}
		prm[2] = bit0;
		bitPos = 2;
		if (bit0 != 0) {
			for (int32_t i = 0; i < 15; i++) {
				prm[i + 3] = g729UnpackBits(bitstreamIn, bitPos, g_g729BitsNo118kBwd[i]);
				bitPos += (uint32_t)g_g729BitsNo118kBwd[i];
			}
		} else {
			for (int32_t i = 0; i < 17; i++) {
				prm[i + 3] = g729UnpackBits(bitstreamIn, bitPos, g_g729BitsNo118kFwd[i]);
				bitPos += (uint32_t)g_g729BitsNo118kFwd[i];
			}
		}
		return 0;
	}
	default:
		cng->internalError = 258;
		return -1;
	}
}
