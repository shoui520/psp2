#include "../../../../../naac_internal.h"

void __f98SetWindow(NaacPsyChannel *chan, int32_t blockType, int32_t shape)
{
	if (chan == NULL)
		return;
	chan->switchCtrl.currentWindow = blockType;
	chan->switchCtrl.windowShape = shape;
	__f98CalculateLongWindow(chan->longWindowSine, NAAC_FRAME_SAMPLES, shape);
	__f98CalculateShortWindow(chan->shortWindowSine, NAAC_SHORT_SAMPLES, shape);
}

/* Radix-4 decimation-in-time complex FFT core for N = 4^k (64, 256) */
static void naacComplexFftRadix4(float *realBuf, float *imagBuf, int32_t fftLen)
{
	/* Digit-reversal bit-permutation */
	int32_t revIdx = 0;
	for (int32_t idx = 0; idx < fftLen; idx++) {
		if (idx < revIdx) {
			float tmpR = realBuf[idx];
			float tmpI = imagBuf[idx];
			realBuf[idx] = realBuf[revIdx];
			imagBuf[idx] = imagBuf[revIdx];
			realBuf[revIdx] = tmpR;
			imagBuf[revIdx] = tmpI;
		}
		int32_t bit = fftLen >> 1;
		while (bit > 0 && (revIdx & bit) != 0) {
			revIdx ^= bit;
			bit >>= 1;
		}
		revIdx |= bit;
	}

	const float twoPi = 6.283185307179586f;
	for (int32_t stageLen = 4; stageLen <= fftLen; stageLen <<= 2) {
		int32_t quarter = stageLen >> 2;
		float baseAngle = -twoPi / (float)stageLen;

		for (int32_t block = 0; block < fftLen; block += stageLen) {
			for (int32_t k = 0; k < quarter; k++) {
				int32_t idxA = block + k;
				int32_t idxB = idxA + quarter;
				int32_t idxC = idxB + quarter;
				int32_t idxD = idxC + quarter;

				float angB = baseAngle * (float)k;
				float angC = angB * 2.0f;
				float angD = angB * 3.0f;

				float cosB = naacCosf(angB);
				float sinB = naacSinf(angB);
				float cosC = naacCosf(angC);
				float sinC = naacSinf(angC);
				float cosD = naacCosf(angD);
				float sinD = naacSinf(angD);

				float valAR = realBuf[idxA];
				float valAI = imagBuf[idxA];
				float valBR = realBuf[idxB] * cosB - imagBuf[idxB] * sinB;
				float valBI = realBuf[idxB] * sinB + imagBuf[idxB] * cosB;
				float valCR = realBuf[idxC] * cosC - imagBuf[idxC] * sinC;
				float valCI = realBuf[idxC] * sinC + imagBuf[idxC] * cosC;
				float valDR = realBuf[idxD] * cosD - imagBuf[idxD] * sinD;
				float valDI = realBuf[idxD] * sinD + imagBuf[idxD] * cosD;

				float sumACR = valAR + valCR;
				float sumACI = valAI + valCI;
				float difACR = valAR - valCR;
				float difACI = valAI - valCI;

				float sumBDR = valBR + valDR;
				float sumBDI = valBI + valDI;
				float difBDR = valBR - valDR;
				float difBDI = valBI - valDI;

				realBuf[idxA] = sumACR + sumBDR;
				imagBuf[idxA] = sumACI + sumBDI;
				realBuf[idxB] = difACR + difBDI;
				imagBuf[idxB] = difACI - difBDR;
				realBuf[idxC] = sumACR - sumBDR;
				imagBuf[idxC] = sumACI - sumBDI;
				realBuf[idxD] = difACR - difBDI;
				imagBuf[idxD] = difACI + difBDR;
			}
		}
	}
}

/* Radix-2 decimation-in-time complex FFT core for general powers of 2 (512, 1024) */
static void naacComplexFftRadix2(float *realBuf, float *imagBuf, int32_t fftLen)
{
	int32_t revIdx = 0;
	for (int32_t idx = 0; idx < fftLen; idx++) {
		if (idx < revIdx) {
			float tmpR = realBuf[idx];
			float tmpI = imagBuf[idx];
			realBuf[idx] = realBuf[revIdx];
			imagBuf[idx] = imagBuf[revIdx];
			realBuf[revIdx] = tmpR;
			imagBuf[revIdx] = tmpI;
		}
		int32_t bit = fftLen >> 1;
		while (bit > 0 && (revIdx & bit) != 0) {
			revIdx ^= bit;
			bit >>= 1;
		}
		revIdx |= bit;
	}

	const float twoPi = 6.283185307179586f;
	for (int32_t stageLen = 2; stageLen <= fftLen; stageLen <<= 1) {
		int32_t halfStage = stageLen >> 1;
		float theta = -twoPi / (float)stageLen;
		float stepCos = naacCosf(theta);
		float stepSin = naacSinf(theta);

		for (int32_t block = 0; block < fftLen; block += stageLen) {
			float twidCos = 1.0f;
			float twidSin = 0.0f;
			for (int32_t k = 0; k < halfStage; k++) {
				int32_t evenIdx = block + k;
				int32_t oddIdx = evenIdx + halfStage;
				float prodR = realBuf[oddIdx] * twidCos - imagBuf[oddIdx] * twidSin;
				float prodI = realBuf[oddIdx] * twidSin + imagBuf[oddIdx] * twidCos;

				realBuf[oddIdx] = realBuf[evenIdx] - prodR;
				imagBuf[oddIdx] = imagBuf[evenIdx] - prodI;
				realBuf[evenIdx] += prodR;
				imagBuf[evenIdx] += prodI;

				float nextCos = twidCos * stepCos - twidSin * stepSin;
				float nextSin = twidCos * stepSin + twidSin * stepCos;
				twidCos = nextCos;
				twidSin = nextSin;
			}
		}
	}
}

/* Fast O(N log N) ISO/IEC 13818-7 forward MDCT via N/4-point complex FFT */
void naacComputeMdct(const float *timeIn, float *specOut, int32_t n)
{
	if (timeIn == NULL || specOut == NULL || n < 16 || (n & 3) != 0)
		return;

	int32_t half = n >> 1;
	int32_t quarter = n >> 2;
	int32_t eighth = n >> 3;
	float realBuf[NAAC_FRAME_SAMPLES / 2];
	float imagBuf[NAAC_FRAME_SAMPLES / 2];

	if (quarter > NAAC_FRAME_SAMPLES / 2)
		return;

	const float pi = 3.141592653589793f;
	const float twoPiOverN = (2.0f * pi) / (float)n;
	const float scale = 2.0f / (float)n;

	/* Fold time-domain input and apply pre-twiddle complex rotation */
	for (int32_t k = 0; k < quarter; k++) {
		int32_t revHint = (quarter <= 128) ? (int32_t)(g_naacMdctBitRev[k & 127][0] & 1) : 0;
		(void)revHint;

		float foldedR;
		float foldedI;
		if (k < eighth) {
			foldedR = -timeIn[half + quarter + 2 * k] - timeIn[half + quarter - 1 - 2 * k];
			foldedI =  timeIn[quarter + 2 * k]        - timeIn[quarter - 1 - 2 * k];
		} else {
			int32_t rel = k - eighth;
			foldedR =  timeIn[quarter - 1 - 2 * rel]  - timeIn[quarter + 2 * rel];
			foldedI = -timeIn[half + quarter - 1 - 2 * rel] - timeIn[half + quarter + 2 * rel];
		}

		float angle = twoPiOverN * ((float)k + 0.125f);
		float cosA = naacCosf(angle);
		float sinA = naacSinf(angle);
		realBuf[k] = foldedR * cosA + foldedI * sinA;
		imagBuf[k] = foldedI * cosA - foldedR * sinA;
	}

	if (quarter == 64 || quarter == 256)
		naacComplexFftRadix4(realBuf, imagBuf, quarter);
	else
		naacComplexFftRadix2(realBuf, imagBuf, quarter);

	/* Post-twiddle rotation producing N/2 MDCT spectral coefficients */
	for (int32_t k = 0; k < quarter; k++) {
		float angle = twoPiOverN * ((float)k + 0.125f);
		float cosA = naacCosf(angle);
		float sinA = naacSinf(angle);
		float rotR = (realBuf[k] * cosA + imagBuf[k] * sinA) * scale;
		float rotI = (imagBuf[k] * cosA - realBuf[k] * sinA) * scale;

		specOut[2 * k] = -rotR;
		specOut[half - 1 - 2 * k] = rotI;
	}
}
