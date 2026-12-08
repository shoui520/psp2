/*
 * SceLibG729: Sony single-precision VFP math routines (aapcs-vfp).
 */
#include "g729_internal.h"

#define G729_PI_F      3.14159274f
#define G729_HALF_PI_F 1.57079637f
#define G729_TWO_PI_F  6.28318548f

typedef union G729FloatBits {
	float f;
	uint32_t u;
	struct {
		uint32_t magnitude : 31;
		uint32_t sign : 1;
	} parts;
} G729FloatBits;

static inline uint32_t g729FloatToBits(float value)
{
	G729FloatBits bits = { .f = value };
	return bits.u;
}

static inline float g729BitsToFloat(uint32_t value)
{
	G729FloatBits bits = { .u = value };
	return bits.f;
}

static inline float g729WithSign(float value, uint32_t sign)
{
	G729FloatBits in = { .f = value };
	G729FloatBits out = { .u = sign };

	out.parts.magnitude = in.parts.magnitude;
	return out.f;
}

static inline float g729ReduceTwoPi(float angle)
{
	float turns;

	if (angle > G729_TWO_PI_F) {
		turns = angle / G729_TWO_PI_F;
		if ((g729FloatToBits(turns) << 1) < 0x98000000U)
			turns = (float)(int32_t)turns;
		angle -= G729_TWO_PI_F * turns;
	}
	return angle;
}

static inline float g729AtanPoly(float t)
{
	float tSq = t * t;
	float p = 0.2f + tSq * -0.14f;

	p = tSq * p - 0.333333313f;
	return t * (1.0f + tSq * p);
}

G729_VFP float g729AtanPositive(float x)
{
	float t;

	if (x <= 0.2f)
		return g729AtanPoly(x);
	if (x < 0.65f) {
		t = (x - 0.414213568f) / (1.0f + x * 0.414213568f);
		return 0.392699093f + g729AtanPoly(t);
	}
	t = (x - 1.0f) / (x + 1.0f);
	return 0.785398185f + g729AtanPoly(t);
}

G729_VFP float g729Sinf(float angle)
{
	uint32_t sign = g729FloatToBits(angle);
	float a = g729ReduceTwoPi(g729BitsToFloat(sign & 0x7fffffffU));
	float angleSq, value;

	if (a > G729_PI_F) {
		a -= G729_PI_F;
		sign = -sign;
	}
	if (a > G729_HALF_PI_F)
		a = G729_PI_F - a;
	if (a > 0.917345047f) {
		a = G729_HALF_PI_F - a;
		angleSq = a * a;
		value = 0.0416631512f + angleSq * -0.00137198542f;
		value = angleSq * value - 0.499999791f;
		value = 1.0f + angleSq * value;
	} else {
		angleSq = a * a;
		value = 0.00833132491f + angleSq * -0.000194188775f;
		value = angleSq * value - 0.166666389f;
		value = a * (1.0f + angleSq * value);
	}
	if (g729FloatToBits(value) == 0)
		return 0.0f;
	return g729WithSign(value, sign);
}

G729_VFP float g729Cosf(float angle)
{
	float a = g729ReduceTwoPi(__builtin_fabsf(angle));
	float angleSq, value;
	int32_t sign;

	if (a > G729_PI_F) {
		a -= G729_PI_F;
		sign = -1;
	} else {
		sign = 1;
	}
	if (a > G729_HALF_PI_F) {
		sign = -sign;
		a = G729_PI_F - a;
	}
	if (a > 0.653451264f) {
		a = G729_HALF_PI_F - a;
		angleSq = a * a;
		value = 0.00833132491f + angleSq * -0.000194188775f;
		value = angleSq * value - 0.166666389f;
		value = a * (1.0f + angleSq * value);
	} else {
		angleSq = a * a;
		value = 0.0416631512f + angleSq * -0.00137198542f;
		value = angleSq * value - 0.499999791f;
		value = 1.0f + angleSq * value;
	}
	if (g729FloatToBits(value) == 0)
		return 0.0f;
	return g729WithSign(value, (uint32_t)sign);
}

G729_VFP float g729Atanf(float x)
{
	uint32_t sign = g729FloatToBits(x);
	uint32_t magnitude = sign & 0x7fffffffU;
	float a = g729BitsToFloat(magnitude);

	if (magnitude <= 0x3fd30000U)
		return g729WithSign(g729AtanPositive(a), sign);
	return g729WithSign(G729_HALF_PI_F - g729AtanPositive(1.0f / a), sign);
}

G729_VFP float g729Atan2f(float y, float x)
{
	uint32_t yBits = g729FloatToBits(y);
	uint32_t xBits = g729FloatToBits(x);
	float ay = g729BitsToFloat(yBits & 0x7fffffffU);
	float ax = g729BitsToFloat(xBits & 0x7fffffffU);
	float angle;

	if ((xBits & 0x7fffffffU) > (yBits & 0x7fffffffU))
		angle = g729AtanPositive(ay / ax);
	else
		angle = G729_HALF_PI_F - g729AtanPositive(ax / ay);
	if ((int32_t)xBits < 0)
		angle = G729_PI_F - angle;
	return g729WithSign(angle, yBits);
}

G729_VFP float g729Asinf(float x)
{
	return g729Atan2f(x, __builtin_sqrtf(1.0f - x * x));
}

G729_VFP float g729Acosf(float x)
{
	return g729Atan2f(__builtin_sqrtf(1.0f - x * x), x);
}

G729_VFP float g729Tanf(float angle)
{
	return g729Sinf(angle) / g729Cosf(angle);
}

__attribute__((noinline))
G729_VFP float g729Logf(float x)
{
	int32_t bits = (int32_t)g729FloatToBits(x);

	if (bits <= 0) {
		bits = (bits | (bits >> 8)) | (int32_t)0xff000000U;
		return g729BitsToFloat((uint32_t)bits | 0x800000U);
	}
	int32_t mant = bits & (int32_t)0x807fffffU;
	int32_t num = mant - 0x800000;
	int32_t den = mant;

	if (mant <= 0x3504f3) {
		num = mant;
		den = mant - 0x800000;
		bits -= 0x800000;
	}
	float z = (float)num / (float)(den + 0x1800000);
	float zSq = z * z;
	float poly = 0.6664773225784302f + zSq * 0.41397473216056824f;
	poly = 2.000000476837158f + poly * zSq;
	return poly * z + (float)((bits >> 23) - 126) * 0.6931471824645996f;
}

G729_VFP float g729Log2f(float x)
{
	int32_t bits = (int32_t)g729FloatToBits(x);

	if (bits <= 0) {
		bits = (bits | (bits >> 8)) | (int32_t)0xff000000U;
		return g729BitsToFloat((uint32_t)bits | 0x800000U);
	}
	int32_t mant = bits & (int32_t)0x807fffffU;
	int32_t num = mant - 0x800000;
	int32_t den = mant;

	if (mant <= 0x3504f3) {
		num = mant;
		den = mant - 0x800000;
		bits -= 0x800000;
	}
	float z = (float)num / (float)(den + 0x1800000);
	float zSq = z * z;
	float poly = 0.9615235328674316f + zSq * 0.5972392559051514f;
	poly = 2.8853907585144043f + poly * zSq;
	return (float)((bits >> 23) - 126) + poly * z;
}

G729_VFP float g729Log10f(float x)
{
	int32_t bits = (int32_t)g729FloatToBits(x);

	if (bits <= 0) {
		bits = (bits | (bits >> 8)) | (int32_t)0xff000000U;
		return g729BitsToFloat((uint32_t)bits | 0x800000U);
	}
	int32_t mant = bits & (int32_t)0x807fffffU;
	int32_t num = mant - 0x800000;
	int32_t den = mant;

	if (mant <= 0x3504f3) {
		num = mant;
		den = mant - 0x800000;
		bits -= 0x800000;
	}
	float z = (float)num / (float)(den + 0x1800000);
	float zSq = z * z;
	float poly = 0.2894474267959595f + zSq * 0.17978693544864655f;
	poly = 0.8685891628265381f + poly * zSq;
	return poly * z + (float)((bits >> 23) - 126) * 0.3010299801826477f;
}

G729_VFP float g729Expf(float x)
{
	float scaled = x * 1.4426950216293335f;
	float rounded = scaled + 12583039.0f;
	uint32_t expBits = g729FloatToBits(rounded) << 23;
	float frac = scaled - (rounded - 12583039.0f);
	float p = frac + 8.660933494567871f;
	float q = frac - 8.660933494567871f;
	float r = (24.94892692565918f + p * p) / (24.94892692565918f + q * q);

	if ((g729FloatToBits(x) << 1) <= 0x85601e67U)
		return (r * r) * g729BitsToFloat(expBits);
	if (x != x)
		return r;
	return ((int32_t)g729FloatToBits(x) >= 0) ? g729BitsToFloat(0x7f800000U) : g729BitsToFloat(0U);
}

G729_VFP float g729Exp2f(float x)
{
	if (x == 0.0f)
		return 1.0f;
	return g729Expf(x * g729Logf(2.0f));
}

G729_VFP float g729Exp10f(float x)
{
	if (x == 0.0f)
		return 1.0f;
	return g729Expf(x * g729Logf(10.0f));
}

G729_VFP float g729Powf(float base, float exponent)
{
	float res;

	if (exponent == 0.0f)
		return 1.0f;
	if (base == 0.0f)
		return 0.0f;
	res = __builtin_fabsf(base);
	if (res != 1.0f)
		res = g729Expf(exponent * g729Logf(res));
	if (base < 0.0f) {
		int32_t iexp = (int32_t)exponent;
		if (exponent != (float)iexp)
			return g729BitsToFloat(0xff80ffffU);
		if ((iexp & 1) != 0)
			res = -res;
	}
	return res;
}
