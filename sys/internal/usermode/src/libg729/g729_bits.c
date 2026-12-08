#include "g729_internal.h"

/* Bit allocation tables per frame type (Sony exact ITU-T G.729C+ tables) */
const int32_t g_g729BitsNo8k[11] = { 8, 10, 8, 1, 13, 4, 7, 5, 13, 4, 7 };
const int32_t g_g729BitsNo64k[10] = { 8, 10, 8, 9, 2, 6, 4, 9, 2, 6 };
const int32_t g_g729BitsNo118kFwd[17] = { 8, 10, 8, 1, 7, 7, 7, 7, 7, 7, 5, 7, 7, 7, 7, 7, 7 };
const int32_t g_g729BitsNo118kBwd[15] = { 8, 1, 13, 10, 7, 7, 7, 7, 5, 13, 10, 7, 7, 7, 7 };
const int32_t g_g729BitsNoSid[4] = { 1, 5, 4, 5 };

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

void g729InitDecBitState(G729CngCommonState *cng)
{
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		cng->sidLsp[i] = g729Cosf(g_g729FreqPrevReset[i]);
	cng->sidGain = g_g729TabSidGain[0];
}

void g729SidLspDecode(const int32_t *index, float *lspq, float freqPrev[G729_MA_NP][G729_LPC_ORDER], G729CngCommonState *cng)
{
	float lsfq[G729_LPC_ORDER];
	float lspEle[G729_LPC_ORDER];
	int32_t cb1Idx = g_g729PtrTab1[index[1]];
	int32_t cb2Low = g_g729PtrTab2[0][index[2]];
	int32_t cb2High = g_g729PtrTab2[1][index[2]];

	for (int32_t i = 0; i < G729_NC_ORDER; i++)
		lspEle[i] = g_g729LspCb1[cb1Idx][i] + g_g729LspCb2[cb2Low][i];
	for (int32_t i = G729_NC_ORDER; i < G729_LPC_ORDER; i++)
		lspEle[i] = g_g729LspCb1[cb1Idx][i] + g_g729LspCb2[cb2High][i];

	g729LspExpand12(lspEle, 0.0012f);
	g729LspPrevCompose(lspEle, lsfq, g_g729MaPredSid[index[0]], freqPrev, g_g729MaPredSumSid[index[0]]);
	g729LspPrevUpdate(lspEle, freqPrev);
	g729LspStability(lsfq, cng);

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspq[i] = g729Cosf(lsfq[i]);
}

static inline int16_t g729RandomCng(uint16_t *seed)
{
	uint16_t next = (uint16_t)((uint32_t)(*seed) * 31821U + 13849U);
	*seed = next;
	return (int16_t)next;
}

G729_VFP void g729CalcExcRand(float curGain, float *exc, uint16_t *seed, int32_t flagCod, G729CngCommonState *cng)
{
	if (curGain == 0.0f) {
		for (int32_t i = 0; i < G729_FRAME_LEN; i++)
			exc[i] = 0.0f;
		if (flagCod != 0) {
			g729UpdateExcErr(41, cng, 0.0f);
			g729UpdateExcErr(41, cng, 0.0f);
		} else {
			g729UpdateBfiGain(cng, 0.0f, 0.0f);
			g729UpdateBfiGain(cng, 0.0f, 0.0f);
		}
		return;
	}

	float enerSubfr = curGain * curGain * 40.0f;
	float scaleGauss = curGain * 3.1622777f;

	for (int32_t iSubfr = 0; iSubfr < G729_FRAME_LEN; iSubfr += G729_SUBFRAME_LEN) {
		float *excSubfr = &exc[iSubfr];
		float excG[G729_SUBFRAME_LEN];
		int32_t pos[4];
		float sign[4];

		int16_t rand1 = g729RandomCng(seed);
		int32_t frac = (rand1 & 3) - 1;
		if (frac == 2)
			frac = 0;
		int16_t tmp = (int16_t)(rand1 >> 2);
		int32_t lag = (tmp & 63) + 40;
		tmp = (int16_t)(tmp >> 6);
		pos[0] = 5 * (tmp & 7);
		tmp = (int16_t)(tmp >> 3);
		sign[0] = 2.0f * (float)(tmp & 1) - 1.0f;
		tmp = (int16_t)(tmp >> 1);
		pos[1] = 5 * (tmp & 7) + 1;
		sign[1] = 2.0f * (float)((tmp >> 3) & 1) - 1.0f;

		int16_t rand2 = g729RandomCng(seed);
		pos[2] = 5 * (rand2 & 7) + 1;
		tmp = (int16_t)(rand2 >> 3);
		sign[2] = 2.0f * (float)(tmp & 1) - 1.0f;
		tmp = (int16_t)(tmp >> 1);
		pos[3] = 5 * ((tmp & 15) >> 1) + (tmp & 1) + 3;
		sign[3] = 2.0f * (float)((tmp >> 4) & 1) - 1.0f;

		int16_t rand3 = g729RandomCng(seed);
		float gp = (float)(rand3 & 0x1FFF) * 0.00006103515625f;

		float gaussEner = 0.0f;
		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
			int32_t sum = 0;
			for (int32_t k = 0; k < 12; k++)
				sum += (int32_t)g729RandomCng(seed);
			float sample = (float)(int16_t)(sum >> 7) * 0.001953125f;
			excG[i] = sample;
			gaussEner += sample * sample;
		}
		float normFactor = scaleGauss / __builtin_sqrtf(gaussEner);
		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			excG[i] *= normFactor;

		g729PredLt3(excSubfr, lag, frac, G729_SUBFRAME_LEN);

		float curEner = 0.0f;
		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
			float val = excG[i] + excSubfr[i] * gp;
			excSubfr[i] = val;
			curEner += val * val;
		}

		float b = excSubfr[pos[1]] * sign[1] + excSubfr[pos[2]] * sign[2]
		        + excSubfr[pos[0]] * sign[0] + excSubfr[pos[3]] * sign[3];
		float disc = b * b + (enerSubfr - curEner) * 4.0f;
		if (disc < 0.0f) {
			for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
				excSubfr[i] = excG[i];
			b = excSubfr[pos[1]] * sign[1] + excSubfr[pos[0]] * sign[0]
			  + excSubfr[pos[2]] * sign[2] + excSubfr[pos[3]] * sign[3];
			disc = enerSubfr * 3.0f + b * b;
		}

		float sq = __builtin_sqrtf(disc);
		float root1 = (sq - b) * 0.25f;
		float root2 = -(sq + b) * 0.25f;
		float gain = (g729Fabsf(root1) < g729Fabsf(root2)) ? root1 : root2;
		if (gain < 0.0f) {
			if (gain < -5000.0f)
				gain = -5000.0f;
		} else {
			if (gain > 5000.0f)
				gain = 5000.0f;
		}

		for (int32_t i = 0; i < 4; i++)
			excSubfr[pos[i]] += gain * sign[i];

		if (flagCod != 0)
			g729UpdateExcErr(lag, cng, gp);
		else
			g729UpdateBfiGain(cng, gp, g729Fabsf(gain));
	}
}

void g729QuaSidGain(const float *energy, int32_t nbEner, float *enerq, int32_t *idx)
{
	float avgEner;

	if (nbEner == 0) {
		avgEner = energy[0] * g_g729SidFact[0];
	} else if (nbEner > 0) {
		float sum = energy[0];
		for (int32_t i = 1; i < nbEner; i++)
			sum += energy[i];
		avgEner = sum * g_g729SidFact[nbEner];
	} else {
		avgEner = 0.0f;
	}

	float quantized;
	int32_t qIdx;

	if (avgEner <= 0.15884893f) {
		quantized = -12.0f;
		qIdx = 0;
	} else {
		float enerDb = 10.0f * g729Log10f(avgEner);

		if (enerDb <= -8.0f) {
			quantized = -12.0f;
			qIdx = 0;
		} else if (enerDb >= 65.0f) {
			quantized = 66.0f;
			qIdx = 31;
		} else if (enerDb <= 14.0f) {
			qIdx = (int32_t)((enerDb + 10.0f) * 0.25f);
			if (qIdx <= 0) {
				qIdx = 1;
				quantized = -4.0f;
			} else {
				quantized = (float)qIdx * 4.0f - 8.0f;
			}
		} else {
			qIdx = (int32_t)((enerDb - 3.0f) * 0.5f);
			if (qIdx <= 5) {
				qIdx = 6;
				quantized = 16.0f;
			} else {
				quantized = (float)qIdx * 2.0f + 4.0f;
			}
		}
	}
	*enerq = quantized;
	*idx = qIdx;
}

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
