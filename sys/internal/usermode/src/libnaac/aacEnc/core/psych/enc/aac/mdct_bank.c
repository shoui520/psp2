#include "../../../../../naac_internal.h"

/* Precomputed 32-tap symmetric linear-phase FIR lowpass prototypes for bandwidth limiting */
static const float g_naacFirProtoWide[32] = {
	-0.00124f, -0.00215f,  0.00182f,  0.00541f, -0.00294f, -0.01128f,  0.00412f,  0.02095f,
	-0.00521f, -0.03684f,  0.00609f,  0.06412f, -0.00674f, -0.12358f,  0.00718f,  0.44891f,
	 0.44891f,  0.00718f, -0.12358f, -0.00674f,  0.06412f,  0.00609f, -0.03684f, -0.00521f,
	 0.02095f,  0.00412f, -0.01128f, -0.00294f,  0.00541f,  0.00182f, -0.00215f, -0.00124f
};

static const float g_naacFirProtoNarrow[32] = {
	 0.00241f,  0.00418f,  0.00312f, -0.00285f, -0.01142f, -0.01684f, -0.01215f,  0.00492f,
	 0.02841f,  0.04628f,  0.04412f,  0.01584f, -0.03125f, -0.07241f, -0.06182f,  0.25891f,
	 0.25891f, -0.06182f, -0.07241f, -0.03125f,  0.01584f,  0.04412f,  0.04628f,  0.02841f,
	 0.00492f, -0.01215f, -0.01684f, -0.01142f, -0.00285f,  0.00312f,  0.00418f,  0.00241f
};

/* Cached cosine/sine twiddle tables for 2048-point and 256-point MDCT */
static float g_naacLongTwidCos[512];
static float g_naacLongTwidSin[512];
static float g_naacShortTwidCos[64];
static float g_naacShortTwidSin[64];
static int32_t g_naacMdctTablesReady = 0;

void naacInitMdctTables(void)
{
	if (g_naacMdctTablesReady != 0)
		return;

	const float twoPi = 6.283185307179586f;
	for (int32_t k = 0; k < 512; k++) {
		float angle = twoPi * ((float)k + 0.125f) * (1.0f / 2048.0f);
		g_naacLongTwidCos[k] = naacCosf(angle);
		g_naacLongTwidSin[k] = naacSinf(angle);
	}
	for (int32_t k = 0; k < 64; k++) {
		float angle = twoPi * ((float)k + 0.125f) * (1.0f / 256.0f);
		g_naacShortTwidCos[k] = naacCosf(angle);
		g_naacShortTwidSin[k] = naacSinf(angle);
	}
	g_naacMdctTablesReady = 1;
}

/* Split-radix/radix-2 fast complex FFT using precomputed trigonometric progression */
static void naacFftBankCore(float *realBuf, float *imagBuf, int32_t fftLen)
{
	int32_t revIdx = 0;
	for (int32_t idx = 0; idx < fftLen; idx++) {
		if (idx < revIdx) {
			float tr = realBuf[idx];
			float ti = imagBuf[idx];
			realBuf[idx] = realBuf[revIdx];
			imagBuf[idx] = imagBuf[revIdx];
			realBuf[revIdx] = tr;
			imagBuf[revIdx] = ti;
		}
		int32_t bit = fftLen >> 1;
		while (bit > 0 && (revIdx & bit) != 0) {
			revIdx ^= bit;
			bit >>= 1;
		}
		revIdx |= bit;
	}

	/* First two stages unrolled (length 2 and length 4) with trivial +/-1, +/-j twiddles */
	for (int32_t blk = 0; blk < fftLen; blk += 4) {
		float aR = realBuf[blk];
		float aI = imagBuf[blk];
		float bR = realBuf[blk + 1];
		float bI = imagBuf[blk + 1];
		float cR = realBuf[blk + 2];
		float cI = imagBuf[blk + 2];
		float dR = realBuf[blk + 3];
		float dI = imagBuf[blk + 3];

		float s0R = aR + bR;
		float s0I = aI + bI;
		float d0R = aR - bR;
		float d0I = aI - bI;
		float s1R = cR + dR;
		float s1I = cI + dI;
		float d1R = cR - dR;
		float d1I = cI - dI;

		realBuf[blk]     = s0R + s1R;
		imagBuf[blk]     = s0I + s1I;
		realBuf[blk + 1] = d0R + d1I;
		imagBuf[blk + 1] = d0I - d1R;
		realBuf[blk + 2] = s0R - s1R;
		imagBuf[blk + 2] = s0I - s1I;
		realBuf[blk + 3] = d0R - d1I;
		imagBuf[blk + 3] = d0I + d1R;
	}

	const float twoPi = 6.283185307179586f;
	for (int32_t stage = 8; stage <= fftLen; stage <<= 1) {
		int32_t half = stage >> 1;
		float theta = -twoPi / (float)stage;
		float stepCos = naacCosf(theta);
		float stepSin = naacSinf(theta);

		for (int32_t blk = 0; blk < fftLen; blk += stage) {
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
}

/* Dedicated cached-twiddle 2048-point long MDCT */
void naacMdct2048Fast(const float *windowed, float *specOut)
{
	naacInitMdctTables();
	float realBuf[512];
	float imagBuf[512];

	for (int32_t k = 0; k < 256; k++) {
		float fR = -windowed[1536 + 2 * k] - windowed[1535 - 2 * k];
		float fI =  windowed[512 + 2 * k]  - windowed[511 - 2 * k];
		float c = g_naacMdctCosLong[k];
		float s = g_naacMdctSinLong[k];
		realBuf[k] = fR * c + fI * s;
		imagBuf[k] = fI * c - fR * s;
	}
	for (int32_t k = 256; k < 512; k++) {
		int32_t rel = k - 256;
		float fR =  windowed[511 - 2 * rel]  - windowed[512 + 2 * rel];
		float fI = -windowed[1535 - 2 * rel] - windowed[1536 + 2 * rel];
		float c = g_naacMdctCosLong[k];
		float s = g_naacMdctSinLong[k];
		realBuf[k] = fR * c + fI * s;
		imagBuf[k] = fI * c - fR * s;
	}

	naacFftBankCore(realBuf, imagBuf, 512);

	const float scale = 2.0f / 2048.0f;
	for (int32_t k = 0; k < 512; k++) {
		float c = g_naacMdctCosLong[k];
		float s = g_naacMdctSinLong[k];
		float rR = (realBuf[k] * c + imagBuf[k] * s) * scale;
		float rI = (imagBuf[k] * c - realBuf[k] * s) * scale;
		specOut[2 * k] = -rR;
		specOut[1023 - 2 * k] = rI;
	}
}

/* Dedicated cached-twiddle 256-point short MDCT */
void naacMdct256Fast(const float *windowed, float *specOut)
{
	naacInitMdctTables();
	float realBuf[64];
	float imagBuf[64];

	for (int32_t k = 0; k < 32; k++) {
		float fR = -windowed[192 + 2 * k] - windowed[191 - 2 * k];
		float fI =  windowed[64 + 2 * k]  - windowed[63 - 2 * k];
		float c = g_naacShortTwidCos[k];
		float s = g_naacShortTwidSin[k];
		realBuf[k] = fR * c + fI * s;
		imagBuf[k] = fI * c - fR * s;
	}
	for (int32_t k = 32; k < 64; k++) {
		int32_t rel = k - 32;
		float fR =  windowed[63 - 2 * rel]  - windowed[64 + 2 * rel];
		float fI = -windowed[191 - 2 * rel] - windowed[192 + 2 * rel];
		float c = g_naacShortTwidCos[k];
		float s = g_naacShortTwidSin[k];
		realBuf[k] = fR * c + fI * s;
		imagBuf[k] = fI * c - fR * s;
	}

	naacFftBankCore(realBuf, imagBuf, 64);

	const float scale = 2.0f / 256.0f;
	for (int32_t k = 0; k < 64; k++) {
		float c = g_naacShortTwidCos[k];
		float s = g_naacShortTwidSin[k];
		float rR = (realBuf[k] * c + imagBuf[k] * s) * scale;
		float rI = (imagBuf[k] * c - realBuf[k] * s) * scale;
		specOut[2 * k] = -rR;
		specOut[127 - 2 * k] = rI;
	}
}

/* Linear-phase 32-tap FIR lowpass anti-aliasing pre-filter for low-bitrate AAC */
void naacApplyFirLowpass(const float *inPcm, float *outPcm, int32_t length, float normCutoff)
{
	if (inPcm == NULL || outPcm == NULL || length <= 0)
		return;
	if (normCutoff >= 0.92f) {
		sceClibMemcpy_safe(outPcm, inPcm, (size_t)length * sizeof(float));
		return;
	}

	const float *taps = (normCutoff < 0.65f) ? g_naacFirProtoNarrow : g_naacFirProtoWide;
	for (int32_t n = 0; n < length; n++) {
		float acc = 0.0f;
		for (int32_t k = 0; k < 32; k++) {
			int32_t srcIdx = n - k + 16;
			if (srcIdx < 0)
				srcIdx = 0;
			if (srcIdx >= length)
				srcIdx = length - 1;
			acc += inPcm[srcIdx] * taps[k];
		}
		outPcm[n] = acc;
	}
}
