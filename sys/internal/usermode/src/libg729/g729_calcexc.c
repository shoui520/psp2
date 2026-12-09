#include "g729_internal.h"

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
