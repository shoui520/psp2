/* naac_math.c: the Sony single-precision VFP math library (hard-float) */
#ifndef NAAC_MATH_H
#define NAAC_MATH_H

#include <stdint.h>
#include <scetypes.h>

float naacFastAtanPositive(float x);
float naacFastSinf(float angle);
float naacFastCosf(float angle);
float naacFastAtanf(float x);
float naacFastAtan2f(float y, float x);
float naacFastAsinf(float x);
float naacFastAcosf(float x);
float naacFastTanf(float angle);
float naacFastLogf(float x);
float naacFastLog2f(float x);
float naacFastLog10f(float x);
float naacFastExpf(float x);
float naacFastExp2f(float x);
float naacFastExp10f(float x);
float naacFastPowf(float base, float exponent);

#endif
