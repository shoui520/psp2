#include "ucln_in.h"
#include <stdint.h>

cleanupFunc *gEmailIcuCleanupFunctions[UCLN_I18N_COUNT];

static inline uint32_t emailFloatToBits(float f)
{
	union { float f; uint32_t u; } v;
	v.f = f;
	return v.u;
}

static inline float emailBitsToFloat(uint32_t u)
{
	union { float f; uint32_t u; } v;
	v.u = u;
	return v.f;
}

__attribute__((noinline)) float logf(float x)
{
	int32_t bits = (int32_t)emailFloatToBits(x);
	if (bits <= 0) {
		bits = (bits | (bits >> 8)) | (int32_t)0xff000000U;
		return emailBitsToFloat((uint32_t)bits | 0x800000U);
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

__attribute__((noinline)) float log2f(float x)
{
	int32_t bits = (int32_t)emailFloatToBits(x);
	if (bits <= 0) {
		bits = (bits | (bits >> 8)) | (int32_t)0xff000000U;
		return emailBitsToFloat((uint32_t)bits | 0x800000U);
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
	return poly * z + (float)((bits >> 23) - 126);
}

__attribute__((noinline)) float log10f(float x)
{
	int32_t bits = (int32_t)emailFloatToBits(x);
	if (bits <= 0) {
		bits = (bits | (bits >> 8)) | (int32_t)0xff000000U;
		return emailBitsToFloat((uint32_t)bits | 0x800000U);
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

double log10(double x)
{
	return (double)log10f((float)x);
}
