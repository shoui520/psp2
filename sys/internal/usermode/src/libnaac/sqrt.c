/* the square root behind sqrtf: the VFP instruction, with the library call kept for a NaN result */

float naacSqrtf(float x)
{
	return __builtin_sqrtf(x);
}
