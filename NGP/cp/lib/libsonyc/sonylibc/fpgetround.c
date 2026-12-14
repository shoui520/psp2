/*
 * fpgetround() for FLT_ROUNDS (__flt_rounds): the library has no floating-point
 * environment of its own, and the rounding mode it reports is always to nearest.
 */

#include <sys/types.h>

#include <ieeefp.h>

fp_rnd
fpgetround(void)
{

	return FP_RN;
}
