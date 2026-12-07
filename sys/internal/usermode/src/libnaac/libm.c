/*
 * The encoder's platform layer: the libm names the core calls, mapped onto the fast single-precision math, and the
 * SceLibKernel memory routines.
 */
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <kernel/libkernel.h>
#include "naac_math.h"

/* naac_round.S: float to int with the rounding mode set for the conversion */
SceInt32 naacCeilToInt(float x);
SceInt32 naacFloorToInt(float x);

float naacSqrtf(float x);

enum { NAAC_TRIG_SIN, NAAC_TRIG_COS };
enum { NAAC_LOG_E, NAAC_LOG_10, NAAC_LOG_2 };

void *memcpy(void *dst, const void *src, SceSize size)
{
	return sceClibMemcpy_safe(dst, src, size);
}

void *memset(void *dst, int value, SceSize size)
{
	return sceClibMemset(dst, value, size);
}

void *memmove(void *dst, const void *src, SceSize size)
{
	return sceClibMemmove(dst, src, size);
}

float powf(float x, float y)
{
	return naacFastPowf(x, y);
}

float expf(float x)
{
	return naacFastExpf(x);
}

float asinf(float x)
{
	return naacFastAsinf(x);
}

float atanf(float x)
{
	return naacFastAtanf(x);
}

float naacTrigf(int function, float x)
{
	if (function == NAAC_TRIG_SIN)
		return naacFastSinf(x);
	return naacFastCosf(x);
}

float naacLogf(int base, float x)
{
	switch (base) {
	case NAAC_LOG_E:
		return naacFastLogf(x);
	case NAAC_LOG_10:
		return naacFastLog10f(x);
	default:
		return naacFastLog2f(x);
	}
}

float floorf(float x)
{
	return (float)naacFloorToInt(x);
}

float ceilf(float x)
{
	return (float)naacCeilToInt(x);
}

float sqrtf(float x)
{
	return naacSqrtf(x);
}
