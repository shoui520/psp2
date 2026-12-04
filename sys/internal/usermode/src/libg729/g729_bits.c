#include "g729_internal.h"

int32_t g729ParityPitch(int32_t pitchIndex)
{
	int32_t shifted = pitchIndex >> 1;
	int32_t sum = 1;
	for (int i = 0; i <= 5; i++) {
		shifted >>= 1;
		sum += (shifted & 1);
	}
	return sum & 1;
}

int32_t g729CheckParityPitch(int32_t pitchIndex, int32_t parityBit)
{
	int32_t shifted = pitchIndex >> 1;
	int32_t sum = 1;
	for (int i = 0; i <= 5; i++) {
		shifted >>= 1;
		sum += (shifted & 1);
	}
	sum += parityBit;
	return sum & 1;
}

static const float s_decBitCosAngles[G729_LPC_ORDER] = {
	0.2856000065803528f,
	0.5712000131607056f,
	0.8568000197410583f,
	1.1424000263214111f,
	1.4279999732971191f,
	1.7136000394821167f,
	1.9992001056671143f,
	2.2848000526428223f,
	2.5703999996185303f,
	2.8559999465942383f,
};

static const float s_decBitSidScale = 0.5020000338554382f;

void g729InitDecBitState(G729BitDecState *bitDec)
{
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		bitDec->cosTable[i] = g729Cosf(s_decBitCosAngles[i]);
	bitDec->sidScale = s_decBitSidScale;
}

static inline void g729WriteBits(uint8_t *outBytes, int32_t *bitPos, int32_t value, int32_t numBits)
{
	for (int32_t bit = numBits - 1; bit >= 0; bit--) {
		int32_t pos = *bitPos;
		if (((value >> bit) & 1) != 0)
			outBytes[pos >> 3] |= (uint8_t)(0x80U >> (pos & 7));
		(*bitPos)++;
	}
}

static inline int32_t g729ReadBits(const uint8_t *inBytes, int32_t *bitPos, int32_t numBits)
{
	int32_t accum = 0;
	for (int32_t bit = 0; bit < numBits; bit++) {
		int32_t pos = *bitPos;
		int32_t curBit = (inBytes[pos >> 3] >> (7 - (pos & 7))) & 1;
		accum = (accum << 1) | curBit;
		(*bitPos)++;
	}
	return accum;
}

int32_t g729Prm2BitsLd8c(const int32_t *prm, uint8_t *bitstreamOut, int32_t *numBits, G729BitEncState *bitState)
{
	int32_t frameType = prm[0];
	int32_t bitPos = 0;

	(void)bitState;
	if (frameType == 0) {
		*numBits = 0;
		return 0;
	}
	if (frameType == 1) {
		sceClibMemset(bitstreamOut, 0, 2);
		for (int i = 0; i < 4; i++)
			g729WriteBits(bitstreamOut, &bitPos, prm[i + 1], g_g729BitsNoSid[i]);
		*numBits = 15;
		return 0;
	}
	if (frameType == 2) {
		sceClibMemset(bitstreamOut, 0, 8);
		for (int i = 0; i < 11; i++) {
			if (g_g729BitsNo64k[i] > 0)
				g729WriteBits(bitstreamOut, &bitPos, prm[i + 1], g_g729BitsNo64k[i]);
		}
		*numBits = (int32_t)G729_BITS_6400;
		return 0;
	}
	if (frameType == 4) {
		sceClibMemset(bitstreamOut, 0, 15);
		int32_t isBwd = prm[1];
		if (isBwd != 0) {
			for (int i = 0; i < 12; i++)
				g729WriteBits(bitstreamOut, &bitPos, prm[i + 1], g_g729BitsNo118kBwd[i]);
		} else {
			for (int i = 0; i < 14; i++)
				g729WriteBits(bitstreamOut, &bitPos, prm[i + 1], g_g729BitsNo118kFwd[i]);
		}
		*numBits = (int32_t)G729_BITS_11800;
		return 0;
	}
	sceClibMemset(bitstreamOut, 0, 10);
	for (int i = 0; i < 11; i++)
		g729WriteBits(bitstreamOut, &bitPos, prm[i + 1], g_g729BitsNo8k[i]);
	*numBits = (int32_t)G729_BITS_8000;
	return 0;
}

int32_t g729Bits2PrmLd8c(const uint8_t *bitstreamIn, int32_t *prm, uint32_t bitLength, int32_t *bfi, G729BitDecState *bitDec)
{
	int32_t bitPos = 0;

	(void)bitDec;
	if (bitLength == G729_BITS_DTX) {
		prm[0] = *bfi;
		prm[1] = 0;
		return 0;
	}
	if (bitLength == G729_BITS_SID || bitLength == G729_BITS_SID_ALT) {
		prm[0] = *bfi;
		prm[1] = 1;
		for (int i = 0; i < 4; i++)
			prm[i + 2] = g729ReadBits(bitstreamIn, &bitPos, g_g729BitsNoSid[i]);
		return 0;
	}
	if (bitLength == G729_BITS_6400) {
		prm[0] = *bfi;
		prm[1] = 2;
		for (int i = 0; i < 11; i++) {
			if (g_g729BitsNo64k[i] > 0)
				prm[i + 2] = g729ReadBits(bitstreamIn, &bitPos, g_g729BitsNo64k[i]);
			else
				prm[i + 2] = 0;
		}
		return 0;
	}
	if (bitLength == G729_BITS_11800) {
		prm[0] = *bfi;
		prm[1] = 4;
		int32_t modeBits = g729ReadBits(bitstreamIn, &bitPos, 2);
		int32_t isBwd = (modeBits == 3) ? 1 : 0;
		prm[2] = isBwd;
		if (isBwd != 0) {
			for (int i = 1; i < 12; i++)
				prm[i + 2] = g729ReadBits(bitstreamIn, &bitPos, g_g729BitsNo118kBwd[i]);
		} else {
			for (int i = 1; i < 14; i++)
				prm[i + 2] = g729ReadBits(bitstreamIn, &bitPos, g_g729BitsNo118kFwd[i]);
		}
		return 0;
	}
	if (bitLength == G729_BITS_8000) {
		prm[0] = *bfi;
		prm[1] = 3;
		for (int i = 0; i < 11; i++)
			prm[i + 2] = g729ReadBits(bitstreamIn, &bitPos, g_g729BitsNo8k[i]);
		return 0;
	}
	return -1;
}
