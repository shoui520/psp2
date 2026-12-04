#include "../../../../../naac_internal.h"

/* Zeroth-order modified Bessel function of the first kind I0(x) for KBD window */
static float naacBesselI0(float val)
{
	float sum = 1.0f;
	float halfVal = 0.5f * val;
	float term = 1.0f;
	for (int32_t k = 1; k <= 24; k++) {
		float ratio = halfVal / (float)k;
		term *= ratio * ratio;
		sum += term;
		if (term < 1e-7f * sum)
			break;
	}
	return sum;
}

/* Generate ISO/IEC 13818-7 Kaiser-Bessel Derived (KBD) half-window of length halfLen */
static void naacBuildKbdHalfWindow(float *window, int32_t halfLen, float alpha)
{
	const float pi = 3.141592653589793f;
	float piAlpha = pi * alpha;
	float invDenom = 1.0f / naacBesselI0(piAlpha);
	float accum = 0.0f;
	float halfFloat = 0.5f * (float)halfLen;

	for (int32_t n = 0; n < halfLen; n++) {
		float norm = ((float)n - halfFloat) / halfFloat;
		float radSq = 1.0f - norm * norm;
		if (radSq < 0.0f)
			radSq = 0.0f;
		accum += naacBesselI0(piAlpha * naacSqrtf(radSq)) * invDenom;
		window[n] = accum;
	}
	/* Denominator includes central sample (halfLen) */
	float totalSum = accum + naacBesselI0(piAlpha * naacSqrtf(1.0f)) * invDenom;
	if (totalSum < 1e-6f)
		totalSum = 1.0f;
	float invTotal = 1.0f / totalSum;

	for (int32_t n = 0; n < halfLen; n++)
		window[n] = naacSqrtf(window[n] * invTotal);
}

int32_t __f98CalculateLongWindow(float *window, int32_t length, int32_t shape)
{
	if (window == NULL || length <= 0)
		return NAAC_ERR_INVALID_PARAM;

	if (length == NAAC_FRAME_SAMPLES) {
		const float *lut = (shape == NAAC_SHAPE_KBD) ? g_naacKbdWinLong : g_naacSineWinLong;
		sceClibMemcpy_safe(window, lut, (size_t)length * sizeof(float));
		return NAAC_OK;
	}

	if (shape == NAAC_SHAPE_KBD) {
		naacBuildKbdHalfWindow(window, length, 4.0f);
		return NAAC_OK;
	}

	const float pi = 3.141592653589793f;
	float invTwoLen = pi / (float)(2 * length);
	for (int32_t n = 0; n < length; n++)
		window[n] = naacSinf(((float)n + 0.5f) * invTwoLen);
	return NAAC_OK;
}

int32_t __f98CalculateShortWindow(float *window, int32_t length, int32_t shape)
{
	if (window == NULL || length <= 0)
		return NAAC_ERR_INVALID_PARAM;

	if (length == NAAC_SHORT_SAMPLES) {
		const float *lut = (shape == NAAC_SHAPE_KBD) ? g_naacKbdWinShort : g_naacSineWinShort;
		sceClibMemcpy_safe(window, lut, (size_t)length * sizeof(float));
		return NAAC_OK;
	}

	if (shape == NAAC_SHAPE_KBD) {
		naacBuildKbdHalfWindow(window, length, 6.0f);
		return NAAC_OK;
	}

	const float pi = 3.141592653589793f;
	float invTwoLen = pi / (float)(2 * length);
	for (int32_t n = 0; n < length; n++)
		window[n] = naacSinf(((float)n + 0.5f) * invTwoLen);
	return NAAC_OK;
}
