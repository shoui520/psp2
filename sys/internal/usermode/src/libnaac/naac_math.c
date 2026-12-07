/*
 * SceAacenc: the Sony single-precision VFP math library linked into the encoder
 * (the same object libg729 links; hard-float, like the rest of the module).
 */
#include "naac_math.h"

#define NAAC_PI_F      3.14159274f
#define NAAC_HALF_PI_F 1.57079637f
#define NAAC_TWO_PI_F  6.28318548f

typedef union NaacFloatBits {
	float f;
	uint32_t u;
	struct {
		uint32_t magnitude : 31;
		uint32_t sign : 1;
	} parts;
} NaacFloatBits;

static inline uint32_t naacFastFloatToBits(float value)
{
	NaacFloatBits bits = { .f = value };
	return bits.u;
}

static inline float naacFastBitsToFloat(uint32_t value)
{
	NaacFloatBits bits = { .u = value };
	return bits.f;
}

static inline float naacFastInsertMagnitude(float value, uint32_t sign)
{
	NaacFloatBits in = { .f = value };
	NaacFloatBits out = { .u = sign };

	out.parts.magnitude = in.parts.magnitude;
	return out.f;
}

static inline float naacFastReduceTwoPi(float angle)
{
	float turns;

	if (angle > NAAC_TWO_PI_F) {
		turns = angle / NAAC_TWO_PI_F;
		if ((naacFastFloatToBits(turns) << 1) < 0x98000000U)
			turns = (float)(int32_t)turns;
		angle -= NAAC_TWO_PI_F * turns;
	}
	return angle;
}

static inline float naacFastAtanPoly(float t)
{
	float tSq = t * t;
	float p = 0.2f + tSq * -0.14f;

	p = tSq * p - 0.333333313f;
	return t * (1.0f + tSq * p);
}

float naacFastAtanPositive(float x)
{
	float t;

	if (x <= 0.2f)
		return naacFastAtanPoly(x);
	if (x < 0.65f) {
		t = (x - 0.414213568f) / (1.0f + x * 0.414213568f);
		return 0.392699093f + naacFastAtanPoly(t);
	}
	t = (x - 1.0f) / (x + 1.0f);
	return 0.785398185f + naacFastAtanPoly(t);
}

float naacFastSinf(float angle)
{
	uint32_t sign = naacFastFloatToBits(angle);
	float a = naacFastReduceTwoPi(naacFastBitsToFloat(sign & 0x7fffffffU));
	float angleSq, value;

	if (a > NAAC_PI_F) {
		a -= NAAC_PI_F;
		sign = -sign;
	}
	if (a > NAAC_HALF_PI_F)
		a = NAAC_PI_F - a;
	if (a > 0.917345047f) {
		a = NAAC_HALF_PI_F - a;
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
	if (naacFastFloatToBits(value) == 0)
		return 0.0f;
	return naacFastInsertMagnitude(value, sign);
}

float naacFastCosf(float angle)
{
	float a = naacFastReduceTwoPi(__builtin_fabsf(angle));
	float angleSq, value;
	int32_t sign;

	if (a > NAAC_PI_F) {
		a -= NAAC_PI_F;
		sign = -1;
	} else {
		sign = 1;
	}
	if (a > NAAC_HALF_PI_F) {
		sign = -sign;
		a = NAAC_PI_F - a;
	}
	if (a > 0.653451264f) {
		a = NAAC_HALF_PI_F - a;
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
	if (naacFastFloatToBits(value) == 0)
		return 0.0f;
	return naacFastInsertMagnitude(value, (uint32_t)sign);
}

float naacFastAtanf(float x)
{
	uint32_t sign = naacFastFloatToBits(x);
	uint32_t magnitude = sign & 0x7fffffffU;
	float a = naacFastBitsToFloat(magnitude);

	if (magnitude <= 0x3fd30000U)
		return naacFastInsertMagnitude(naacFastAtanPositive(a), sign);
	return naacFastInsertMagnitude(NAAC_HALF_PI_F - naacFastAtanPositive(1.0f / a), sign);
}

float naacFastAtan2f(float y, float x)
{
	uint32_t yBits = naacFastFloatToBits(y);
	uint32_t xBits = naacFastFloatToBits(x);
	float ay = naacFastBitsToFloat(yBits & 0x7fffffffU);
	float ax = naacFastBitsToFloat(xBits & 0x7fffffffU);
	float angle;

	if ((xBits & 0x7fffffffU) > (yBits & 0x7fffffffU))
		angle = naacFastAtanPositive(ay / ax);
	else
		angle = NAAC_HALF_PI_F - naacFastAtanPositive(ax / ay);
	if ((int32_t)xBits < 0)
		angle = NAAC_PI_F - angle;
	return naacFastInsertMagnitude(angle, yBits);
}

float naacFastAsinf(float x)
{
	return naacFastAtan2f(x, __builtin_sqrtf(1.0f - x * x));
}

float naacFastAcosf(float x)
{
	return naacFastAtan2f(__builtin_sqrtf(1.0f - x * x), x);
}

float naacFastTanf(float angle)
{
	return naacFastSinf(angle) / naacFastCosf(angle);
}

__attribute__((noinline))
float naacFastLogf(float x)
{
	int32_t bits = (int32_t)naacFastFloatToBits(x);

	if (bits <= 0) {
		bits = (bits | (bits >> 8)) | (int32_t)0xff000000U;
		return naacFastBitsToFloat((uint32_t)bits | 0x800000U);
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

float naacFastLog2f(float x)
{
	int32_t bits = (int32_t)naacFastFloatToBits(x);

	if (bits <= 0) {
		bits = (bits | (bits >> 8)) | (int32_t)0xff000000U;
		return naacFastBitsToFloat((uint32_t)bits | 0x800000U);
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

float naacFastLog10f(float x)
{
	int32_t bits = (int32_t)naacFastFloatToBits(x);

	if (bits <= 0) {
		bits = (bits | (bits >> 8)) | (int32_t)0xff000000U;
		return naacFastBitsToFloat((uint32_t)bits | 0x800000U);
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

float naacFastExpf(float x)
{
	float scaled = x * 1.4426950216293335f;
	float rounded = scaled + 12583039.0f;
	uint32_t expBits = naacFastFloatToBits(rounded) << 23;
	float frac = scaled - (rounded - 12583039.0f);
	float p = frac + 8.660933494567871f;
	float q = frac - 8.660933494567871f;
	float r = (24.94892692565918f + p * p) / (24.94892692565918f + q * q);

	if ((naacFastFloatToBits(x) << 1) <= 0x85601e67U)
		return (r * r) * naacFastBitsToFloat(expBits);
	if (x != x)
		return r;
	return ((int32_t)naacFastFloatToBits(x) >= 0) ? naacFastBitsToFloat(0x7f800000U) : naacFastBitsToFloat(0U);
}

float naacFastExp2f(float x)
{
	if (x == 0.0f)
		return 1.0f;
	return naacFastExpf(x * naacFastLogf(2.0f));
}

float naacFastExp10f(float x)
{
	if (x == 0.0f)
		return 1.0f;
	return naacFastExpf(x * naacFastLogf(10.0f));
}

float naacFastPowf(float base, float exponent)
{
	float res;

	if (exponent == 0.0f)
		return 1.0f;
	if (base == 0.0f)
		return 0.0f;
	res = __builtin_fabsf(base);
	if (res != 1.0f)
		res = naacFastExpf(exponent * naacFastLogf(res));
	if (base < 0.0f) {
		int32_t iexp = (int32_t)exponent;
		if (exponent != (float)iexp)
			return naacFastBitsToFloat(0xff80ffffU);
		if ((iexp & 1) != 0)
			res = -res;
	}
	return res;
}
