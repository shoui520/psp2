/* vecutil.c: float vector helpers (Sony file name unknown, 0x8100c384..0x8100ce44) */
#include "naac_front.h"

void naacCopyFloat(const float *src, float *dst, SceInt32 count)
{
	memcpy(dst, src, count * sizeof(float));
}

void naacCopyFloatStride(const float *src, SceInt32 srcStride, float *dst, SceInt32 dstStride, SceInt32 count)
{
	SceInt32 i = 0, s = 0, d = 0;

	if (count & 1) {
		dst[0] = src[0];
		i = 1;
		s = srcStride;
		d = dstStride;
	}
	for (; i < count; i += 2) {
		dst[d] = src[s];
		dst[d + dstStride] = src[s + srcStride];
		s += 2 * srcStride;
		d += 2 * dstStride;
	}
}

void naacMulInt(const SceInt32 *a, const SceInt32 *b, SceInt32 *out, SceInt32 count)
{
	SceInt32 i = count & 1;

	if (i)
		out[0] = b[0] * a[0];
	for (; i < count; i += 2) {
		out[i] = b[i] * a[i];
		out[i + 1] = b[i + 1] * a[i + 1];
	}
}

void naacMinFloat(const float *a, const float *b, float *out, SceInt32 count)
{
	SceInt32 i = count & 1;

	if (i) {
		float value = a[0];

		if (value > b[0])
			value = b[0];
		out[0] = value;
	}
	for (; i < count; i += 2) {
		float value = a[i];
		float next = a[i + 1];

		if (value > b[i])
			value = b[i];
		if (next > b[i + 1])
			next = b[i + 1];
		out[i] = value;
		out[i + 1] = next;
	}
}

void naacScaleToInt(const float *src, SceInt32 *dst, SceInt32 count, float offset, float scale)
{
	int i;

	for (i = 0; i < count; i++)
		dst[i] = (SceUInt32)(offset + scale * src[i]);
}

void naacSetFloat(float *dst, SceInt32 count, float value)
{
	int i;

	for (i = 0; i < count; i++)
		dst[i] = value;
}
