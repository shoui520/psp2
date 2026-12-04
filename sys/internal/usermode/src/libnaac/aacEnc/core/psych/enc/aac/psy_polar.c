#include "../../../../../naac_internal.h"

/* Standard ISO/IEC 13818-7 Bark critical-band partition tables (48 kHz / 44.1 kHz / 32 kHz / 24 kHz) */
static const float g_naacBarkEdgesLong[64] = {
	0.00f, 0.35f, 0.70f, 1.05f, 1.40f, 1.75f, 2.10f, 2.45f,
	2.80f, 3.15f, 3.50f, 3.85f, 4.20f, 4.55f, 4.90f, 5.25f,
	5.60f, 5.95f, 6.30f, 6.65f, 7.00f, 7.35f, 7.70f, 8.05f,
	8.40f, 8.75f, 9.10f, 9.45f, 9.80f, 10.15f, 10.50f, 10.85f,
	11.20f, 11.55f, 11.90f, 12.25f, 12.60f, 12.95f, 13.30f, 13.65f,
	14.00f, 14.35f, 14.70f, 15.05f, 15.40f, 15.75f, 16.10f, 16.45f,
	16.80f, 17.15f, 17.50f, 17.85f, 18.20f, 18.55f, 18.90f, 19.25f,
	19.60f, 19.95f, 20.30f, 20.65f, 21.00f, 21.50f, 22.00f, 23.00f
};

static const float g_naacAthDbTable[64] = {
	38.0f, 28.0f, 20.0f, 14.5f, 10.5f, 8.0f, 6.0f, 4.5f,
	3.2f, 2.2f, 1.4f, 0.7f, 0.1f, -0.4f, -0.8f, -1.2f,
	-1.5f, -1.8f, -2.0f, -2.2f, -2.4f, -2.6f, -2.8f, -3.0f,
	-3.2f, -3.5f, -3.8f, -4.1f, -4.4f, -4.7f, -5.0f, -5.2f,
	-5.3f, -5.2f, -4.8f, -4.1f, -3.0f, -1.5f, 0.5f, 3.0f,
	6.0f, 9.5f, 13.5f, 18.0f, 23.0f, 28.5f, 34.5f, 41.0f,
	48.0f, 55.0f, 61.0f, 66.0f, 70.0f, 73.0f, 76.0f, 78.5f,
	80.5f, 82.0f, 83.5f, 85.0f, 86.0f, 87.0f, 88.0f, 89.0f
};

/* Two-frame polar magnitude/phase history per channel for ISO/IEC 13818-7 Model 2 */
static float g_naacPrevMagA[NAAC_MAX_CHANNELS][256];
static float g_naacPrevMagB[NAAC_MAX_CHANNELS][256];
static float g_naacPrevPhaseA[NAAC_MAX_CHANNELS][256];
static float g_naacPrevPhaseB[NAAC_MAX_CHANNELS][256];

static float naacAtan2Approx(float yVal, float xVal)
{
	const float pi = 3.141592653589793f;
	const float halfPi = 1.5707963267948966f;
	if (xVal > 1e-6f)
		return naacAtanf(yVal / xVal);
	if (xVal < -1e-6f) {
		float base = naacAtanf(yVal / xVal);
		return (yVal >= 0.0f) ? (base + pi) : (base - pi);
	}
	if (yVal > 0.0f)
		return halfPi;
	if (yVal < 0.0f)
		return -halfPi;
	return 0.0f;
}

/* Compute Hann-windowed 512-point real FFT for polar spectral unpredictability */
static void naacPolarFft512(const float *timeSamples, float *outMag, float *outPhase)
{
	float realBuf[256];
	float imagBuf[256];
	const float twoPi = 6.283185307179586f;
	const float invLen = 1.0f / 512.0f;

	/* Pack 512 real samples into 256 complex samples (even -> real, odd -> imag) */
	for (int32_t i = 0; i < 256; i++) {
		float winEven = 0.5f * (1.0f - naacCosf(twoPi * (float)(2 * i) * invLen));
		float winOdd = 0.5f * (1.0f - naacCosf(twoPi * (float)(2 * i + 1) * invLen));
		realBuf[i] = timeSamples[2 * i] * winEven;
		imagBuf[i] = timeSamples[2 * i + 1] * winOdd;
	}

	/* In-place radix-2 256-point FFT */
	int32_t revIdx = 0;
	for (int32_t idx = 0; idx < 256; idx++) {
		if (idx < revIdx) {
			float tr = realBuf[idx];
			float ti = imagBuf[idx];
			realBuf[idx] = realBuf[revIdx];
			imagBuf[idx] = imagBuf[revIdx];
			realBuf[revIdx] = tr;
			imagBuf[revIdx] = ti;
		}
		int32_t bit = 128;
		while (bit > 0 && (revIdx & bit) != 0) {
			revIdx ^= bit;
			bit >>= 1;
		}
		revIdx |= bit;
	}

	for (int32_t stage = 2; stage <= 256; stage <<= 1) {
		int32_t half = stage >> 1;
		float theta = -twoPi / (float)stage;
		float stepCos = naacCosf(theta);
		float stepSin = naacSinf(theta);
		for (int32_t blk = 0; blk < 256; blk += stage) {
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

	/* Unpack 256-bin real-input spectrum to polar magnitude and phase */
	outMag[0] = naacFabsf(realBuf[0] + imagBuf[0]);
	outPhase[0] = 0.0f;
	for (int32_t k = 1; k < 256; k++) {
		int32_t conjIdx = 256 - k;
		float evenR = 0.5f * (realBuf[k] + realBuf[conjIdx]);
		float evenI = 0.5f * (imagBuf[k] - imagBuf[conjIdx]);
		float oddR = 0.5f * (imagBuf[k] + imagBuf[conjIdx]);
		float oddI = -0.5f * (realBuf[k] - realBuf[conjIdx]);

		float angle = -twoPi * (float)k * invLen;
		float cosA = naacCosf(angle);
		float sinA = naacSinf(angle);

		float specR = evenR + (oddR * cosA - oddI * sinA);
		float specI = evenI + (oddR * sinA + oddI * cosA);
		outMag[k] = naacSqrtf(specR * specR + specI * specI);
		outPhase[k] = naacAtan2Approx(specI, specR);
	}
}

/* Full ISO/IEC 13818-7 Psychoacoustic Model 2 Polar Unpredictability & Bark Spreading */
void naacComputePolarModel2(int32_t chanIdx, const float *timeSignal,
                            NaacThrChannel *thrChan, const NaacPsyParam *param)
{
	if (timeSignal == NULL || thrChan == NULL || param == NULL)
		return;
	if (chanIdx < 0 || chanIdx >= NAAC_MAX_CHANNELS)
		chanIdx = 0;

	float curMag[256];
	float curPhase[256];
	float unpred[256];
	naacPolarFft512(&timeSignal[512], curMag, curPhase);

	/* Compute linear polar prediction error c(w) from previous two frames */
	for (int32_t k = 0; k < 256; k++) {
		float predMag = 2.0f * g_naacPrevMagA[chanIdx][k] - g_naacPrevMagB[chanIdx][k];
		float predPhase = 2.0f * g_naacPrevPhaseA[chanIdx][k] - g_naacPrevPhaseB[chanIdx][k];

		float curR = curMag[k] * naacCosf(curPhase[k]);
		float curI = curMag[k] * naacSinf(curPhase[k]);
		float predR = predMag * naacCosf(predPhase);
		float predI = predMag * naacSinf(predPhase);

		float diffR = curR - predR;
		float diffI = curI - predI;
		float errDist = naacSqrtf(diffR * diffR + diffI * diffI);
		float denom = curMag[k] + naacFabsf(predMag) + 1e-5f;
		float cVal = errDist / denom;
		if (cVal > 1.0f)
			cVal = 1.0f;
		unpred[k] = cVal;

		g_naacPrevMagB[chanIdx][k] = g_naacPrevMagA[chanIdx][k];
		g_naacPrevMagA[chanIdx][k] = curMag[k];
		g_naacPrevPhaseB[chanIdx][k] = g_naacPrevPhaseA[chanIdx][k];
		g_naacPrevPhaseA[chanIdx][k] = curPhase[k];
	}

	/* Accumulate energy and unpredictability-weighted energy per Bark partition */
	float partEnergy[64];
	float partUnpred[64];
	int32_t partCount[64];
	for (int32_t p = 0; p < 64; p++) {
		partEnergy[p] = 0.0f;
		partUnpred[p] = 0.0f;
		partCount[p] = 0;
	}

	float binHz = (float)param->sampleRate * (1.0f / 512.0f);
	for (int32_t k = 0; k < 256; k++) {
		float freqHz = (float)k * binHz;
		float fKhz = freqHz * 0.001f;
		float hiRatio = freqHz * (1.0f / 7500.0f);
		float bark = 13.0f * naacAtanf(0.76f * fKhz) + 3.5f * naacAtanf(hiRatio * hiRatio);

		int32_t pIdx = 0;
		while (pIdx < 63 && bark > g_naacBarkEdgesLong[pIdx + 1])
			pIdx++;
		float energy = curMag[k] * curMag[k];
		partEnergy[pIdx] += energy;
		partUnpred[pIdx] += energy * unpred[k];
		partCount[pIdx]++;
	}

	/* 2D Bark-domain spreading convolution and tonality-weighted threshold */
	float spreadPartThr[64];
	for (int32_t dst = 0; dst < 64; dst++) {
		float accE = 0.0f;
		float accC = 0.0f;
		float normSum = 1e-6f;
		for (int32_t src = 0; src < 64; src++) {
			float dBark = g_naacBarkEdgesLong[dst] - g_naacBarkEdgesLong[src];
			if (dBark < -3.0f || dBark > 8.0f)
				continue;
			float tmpx = (dBark >= 0.0f) ? (1.05f * dBark) : (2.5f * dBark);
			float spreadDb = 15.811389f + 7.5f * (tmpx + 0.474f)
			                 - 17.5f * naacSqrtf(1.0f + (tmpx + 0.474f) * (tmpx + 0.474f));
			if (spreadDb < -55.0f)
				continue;
			float w = naacPowf(10.0f, 0.1f * spreadDb);
			accE += partEnergy[src] * w;
			accC += partUnpred[src] * w;
			normSum += w;
		}
		float eb = accE / normSum;
		float cb = (accE > 1e-6f) ? (accC / accE) : 0.5f;
		if (cb < 0.05f)
			cb = 0.05f;
		/* Tonality index tb = -0.299 - 0.43 * ln(cb) */
		float logCb = naacLog10f(cb) * 2.302585f;
		float tb = -0.299f - 0.43f * logCb;
		if (tb < 0.0f)
			tb = 0.0f;
		if (tb > 1.0f)
			tb = 1.0f;

		float snrDb = tb * 18.0f + (1.0f - tb) * 6.0f;
		float thrVal = eb * naacPowf(10.0f, -0.1f * snrDb);
		float athVal = naacPowf(10.0f, 0.1f * (g_naacAthDbTable[dst] - 40.0f));
		if (thrVal < athVal)
			thrVal = athVal;
		spreadPartThr[dst] = thrVal;
	}

	/* Blend polar Model-2 partition thresholds into per-SFB thresholds */
	int32_t numSfb = param->numSfbLong;
	if (numSfb > NAAC_MAX_SFB_LONG)
		numSfb = NAAC_MAX_SFB_LONG;
	float sfbBinHz = (float)param->sampleRate * (1.0f / 2048.0f);

	for (int32_t sfb = 0; sfb < numSfb; sfb++) {
		int32_t start = param->sfbOffsetLong[sfb];
		int32_t end = param->sfbOffsetLong[sfb + 1];
		float centerHz = 0.5f * (float)(start + end) * sfbBinHz;
		float fKhz = centerHz * 0.001f;
		float hiRatio = centerHz * (1.0f / 7500.0f);
		float bark = 13.0f * naacAtanf(0.76f * fKhz) + 3.5f * naacAtanf(hiRatio * hiRatio);
		int32_t pIdx = 0;
		while (pIdx < 63 && bark > g_naacBarkEdgesLong[pIdx + 1])
			pIdx++;

		float modelThr = spreadPartThr[pIdx] * (float)(end - start);
		float blended = 0.5f * thrChan->thr.threshold[sfb] + 0.5f * modelThr;
		if (blended < 1e-4f)
			blended = 1e-4f;
		thrChan->thr.threshold[sfb] = blended;
	}
}
