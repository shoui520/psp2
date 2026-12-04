#include "../../../../../naac_internal.h"

/* Short-block 256-point Hann-windowed real FFT for 8-subblock psychoacoustic analysis */
static void naacShortBlockFft256(const float *samples, float *outPower)
{
	float realBuf[128];
	float imagBuf[128];
	const float twoPi = 6.283185307179586f;
	const float invLen = 1.0f / 256.0f;

	for (int32_t i = 0; i < 128; i++) {
		float wEven = 0.5f * (1.0f - naacCosf(twoPi * (float)(2 * i) * invLen));
		float wOdd = 0.5f * (1.0f - naacCosf(twoPi * (float)(2 * i + 1) * invLen));
		realBuf[i] = samples[2 * i] * wEven;
		imagBuf[i] = samples[2 * i + 1] * wOdd;
	}

	int32_t revIdx = 0;
	for (int32_t idx = 0; idx < 128; idx++) {
		if (idx < revIdx) {
			float tr = realBuf[idx];
			float ti = imagBuf[idx];
			realBuf[idx] = realBuf[revIdx];
			imagBuf[idx] = imagBuf[revIdx];
			realBuf[revIdx] = tr;
			imagBuf[revIdx] = ti;
		}
		int32_t bit = 64;
		while (bit > 0 && (revIdx & bit) != 0) {
			revIdx ^= bit;
			bit >>= 1;
		}
		revIdx |= bit;
	}

	for (int32_t stage = 2; stage <= 128; stage <<= 1) {
		int32_t half = stage >> 1;
		float theta = -twoPi / (float)stage;
		float stepCos = naacCosf(theta);
		float stepSin = naacSinf(theta);
		for (int32_t blk = 0; blk < 128; blk += stage) {
			float wc = 1.0f;
			float ws = 0.0f;
			for (int32_t k = 0; k < half; k++) {
				int32_t evenIdx = blk + k;
				int32_t oddIdx = evenIdx + half;
				float pr = realBuf[oddIdx] * wc - imagBuf[oddIdx] * ws;
				float pi = realBuf[oddIdx] * ws + imagBuf[oddIdx] * wc;
				realBuf[oddIdx] = realBuf[evenIdx] - pr;
				imagBuf[oddIdx] = imagBuf[evenIdx] - pi;
				realBuf[evenIdx] += pr;
				imagBuf[evenIdx] += pi;
				float nc = wc * stepCos - ws * stepSin;
				float ns = wc * stepSin + ws * stepCos;
				wc = nc;
				ws = ns;
			}
		}
	}

	outPower[0] = (realBuf[0] + imagBuf[0]) * (realBuf[0] + imagBuf[0]);
	for (int32_t k = 1; k < 128; k++) {
		int32_t conjIdx = 128 - k;
		float evenR = 0.5f * (realBuf[k] + realBuf[conjIdx]);
		float evenI = 0.5f * (imagBuf[k] - imagBuf[conjIdx]);
		float oddR = 0.5f * (imagBuf[k] + imagBuf[conjIdx]);
		float oddI = -0.5f * (realBuf[k] - realBuf[conjIdx]);
		float angle = -twoPi * (float)k * invLen;
		float cosA = naacCosf(angle);
		float sinA = naacSinf(angle);
		float specR = evenR + (oddR * cosA - oddI * sinA);
		float specI = evenI + (oddR * sinA + oddI * cosA);
		outPower[k] = specR * specR + specI * specI;
	}
}

/* Full ISO/IEC 13818-7 short-block psychoacoustic model across all 8 sub-blocks */
void naacComputeShortBlockPsy(NaacCodChannel *cod, const float *timeSignal, const NaacPsyParam *param)
{
	if (cod == NULL || timeSignal == NULL || param == NULL)
		return;
	if (cod->blockType != NAAC_SHORT_WINDOW)
		return;

	int32_t numSfb = param->numSfbShort;
	if (numSfb > NAAC_MAX_SFB_SHORT)
		numSfb = NAAC_MAX_SFB_SHORT;

	float barkPos[NAAC_MAX_SFB_SHORT];
	float binHz = (float)param->sampleRate * (1.0f / 256.0f);
	for (int32_t sfb = 0; sfb < numSfb; sfb++) {
		float centerHz = 0.5f * (float)(param->sfbOffsetShort[sfb] + param->sfbOffsetShort[sfb + 1]) * binHz;
		float fKhz = centerHz * 0.001f;
		float hiRatio = centerHz * (1.0f / 7500.0f);
		barkPos[sfb] = 13.0f * naacAtanf(0.76f * fKhz) + 3.5f * naacAtanf(hiRatio * hiRatio);
	}

	float minBandThr[NAAC_MAX_SFB_SHORT];
	float prevSubEnergy[NAAC_MAX_SFB_SHORT];
	for (int32_t sfb = 0; sfb < numSfb; sfb++) {
		minBandThr[sfb] = 1e30f;
		prevSubEnergy[sfb] = 0.0f;
	}

	for (int32_t blk = 0; blk < 8; blk++) {
		float power[128];
		float bandEng[NAAC_MAX_SFB_SHORT];
		naacShortBlockFft256(&timeSignal[448 + blk * NAAC_SHORT_SAMPLES], power);

		for (int32_t sfb = 0; sfb < numSfb; sfb++) {
			int32_t start = param->sfbOffsetShort[sfb];
			int32_t end = param->sfbOffsetShort[sfb + 1];
			float sum = 0.0f;
			for (int32_t k = start; k < end; k++)
				sum += power[k];
			bandEng[sfb] = sum;
		}

		for (int32_t dst = 0; dst < numSfb; dst++) {
			float acc = 0.0f;
			float norm = 1e-6f;
			for (int32_t src = 0; src < numSfb; src++) {
				float dBark = barkPos[dst] - barkPos[src];
				float slope = (dBark >= 0.0f) ? (-1.5f * dBark) : (3.0f * dBark);
				if (slope < -5.0f)
					continue;
				float w = naacPowf(10.0f, slope);
				acc += bandEng[src] * w;
				norm += w;
			}
			float thr = (acc / norm) * 0.125f;
			if (blk > 0 && prevSubEnergy[dst] > 0.0f && thr > prevSubEnergy[dst] * 2.0f)
				thr = prevSubEnergy[dst] * 2.0f;
			if (thr < 1.0f)
				thr = 1.0f;
			if (thr < minBandThr[dst])
				minBandThr[dst] = thr;
			prevSubEnergy[dst] = bandEng[dst];
		}
	}

	for (int32_t sfb = 0; sfb < numSfb; sfb++)
		cod->threshold[sfb] = 0.5f * cod->threshold[sfb] + 0.5f * minBandThr[sfb];
}
