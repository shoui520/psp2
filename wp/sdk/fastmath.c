#include "fastmath.h"
#include <stdint.h>

static inline uint32_t floatToBits(float f)
{
	union { float f; uint32_t u; } v;
	v.f = f;
	return v.u;
}

static inline float bitsToFloat(uint32_t u)
{
	union { float f; uint32_t u; } v;
	v.u = u;
	return v.f;
}

/* 0x8113ce74 */
float wpFastAtanPolyf(float x)
{
	if (x >= 0.1989f) {
		if (x >= 0.668106f) {
			float t = (x - 1.0f) / (x + 1.0f);
			float sq = t * t;
			return 0.7853982f + t * (1.0f + sq * (-(0.3333333f - sq * (0.2f + sq * -0.14f))));
		}
		float t = (x - 0.41421357f) / (1.0f + x * 0.41421357f);
		float sq = t * t;
		return 0.3926991f + t * (1.0f + sq * (-(0.3333333f - sq * (0.2f + sq * -0.14f))));
	}
	float sq = x * x;
	return x * (1.0f + sq * (-(0.3333333f - sq * (0.2f + sq * -0.14f))));
}

/* 0x8113cf4c */
float wpFastSinf(float x)
{
	int32_t sign = (int32_t)floatToBits(x);
	float ax = bitsToFloat((uint32_t)sign & 0x7FFFFFFFu);
	if (ax > 6.2831855f) {
		int32_t n = (int32_t)(ax / 6.2831855f);
		ax -= (float)n * 6.2831855f;
	}
	if (ax > 3.1415927f) {
		ax -= 3.1415927f;
		sign = -sign;
	}
	if (ax > 1.5707964f) {
		ax = 3.1415927f - ax;
	}
	float res;
	if (ax <= 0.91734505f) {
		float sq = ax * ax;
		res = ax * (1.0f + sq * (-0.16666639f + sq * (0.008331325f + sq * -0.00019418877f)));
	} else {
		float t = 1.5707964f - ax;
		float sq = t * t;
		res = 1.0f + sq * (-0.4999998f + sq * (0.04166315f + sq * -0.0013719854f));
	}
	uint32_t rb = floatToBits(res);
	if (rb == 0u)
		return res;
	return bitsToFloat(rb | ((uint32_t)sign & 0x80000000u));
}

/* 0x8113d038 */
float wpFastCosf(float x)
{
	float ax = __builtin_fabsf(x);
	if (ax > 6.2831855f) {
		int32_t n = (int32_t)(ax / 6.2831855f);
		ax -= (float)n * 6.2831855f;
	}
	int32_t sign = 1;
	if (ax > 3.1415927f) {
		ax -= 3.1415927f;
		sign = -1;
	}
	if (ax > 1.5707964f) {
		ax = 3.1415927f - ax;
		sign = -sign;
	}
	float res;
	if (ax > 0.65345126f) {
		float t = 1.5707964f - ax;
		float sq = t * t;
		res = t * (1.0f + sq * (-0.16666639f + sq * (0.008331325f + sq * -0.00019418877f)));
	} else {
		float sq = ax * ax;
		res = 1.0f + sq * (-0.4999998f + sq * (0.04166315f + sq * -0.0013719854f));
	}
	uint32_t rb = floatToBits(res);
	if (rb == 0u)
		return res;
	return bitsToFloat(rb | ((uint32_t)sign & 0x80000000u));
}

/* 0x8113d120 */
float wpFastAtanf(float x)
{
	uint32_t bits = floatToBits(x);
	float ax = bitsToFloat(bits & 0x7FFFFFFFu);
	float r;
	if (ax < 1.0f) {
		r = wpFastAtanPolyf(ax);
	} else {
		r = 1.5707964f - wpFastAtanPolyf(1.0f / ax);
	}
	return bitsToFloat(floatToBits(r) | (bits & 0x80000000u));
}

/* 0x8113d178 */
float wpFastAtan2f(float y, float x)
{
	int32_t xbits = (int32_t)floatToBits(x);
	uint32_t ybits = floatToBits(y);
	uint32_t axbits = (uint32_t)xbits & 0x7FFFFFFFu;
	uint32_t aybits = ybits & 0x7FFFFFFFu;
	float ax = bitsToFloat(axbits);
	float ay = bitsToFloat(aybits);
	float r;
	if (axbits > aybits) {
		r = wpFastAtanPolyf(ay / ax);
	} else {
		r = 1.5707964f - wpFastAtanPolyf(ax / ay);
	}
	if (xbits < 0)
		r = 3.1415927f - r;
	return bitsToFloat(floatToBits(r) | (ybits & 0x80000000u));
}

/* 0x8113d1d8 */
float wpFastAcosf(float x)
{
	return wpFastAtan2f(__builtin_sqrtf(1.0f - x * x), x);
}

/* 0x8113d1f0 */
float wpFastAsinf(float x)
{
	return wpFastAtan2f(x, __builtin_sqrtf(1.0f - x * x));
}

/* 0x8113d204 */
float wpFastTanf(float x)
{
	return wpFastSinf(x) / wpFastCosf(x);
}
