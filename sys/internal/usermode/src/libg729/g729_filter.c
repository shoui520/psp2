#include "g729_internal.h"

void g729Convolve(const float *vecA, const float *vecB, float *out, uint32_t length)
{
	for (uint32_t n = 0; n < length; n++) {
		float accEven = 0.0f;
		float accOdd = 0.0f;
		uint32_t limit = n & ~1U;
		uint32_t i;

		for (i = 0; i < limit; i += 2) {
			accEven += vecA[i] * vecB[n - i];
			accOdd += vecA[i + 1] * vecB[n - i - 1];
		}
		for (; i <= n; i++)
			accEven += vecA[i] * vecB[n - i];
		out[n] = accEven + accOdd;
	}
}

void g729SynFilt(uint32_t order, const float *lpc, const float *exc, float *synth, uint32_t length, float *mem)
{
	float work[G729_SUBFRAME_LEN + G729_LPC_ORDER_BWD];

	for (uint32_t i = 0; i < order; i++)
		work[i] = mem[i];

	for (uint32_t i = 0; i < length; i++) {
		float accEven = exc[i];
		float accOdd = 0.0f;

		for (uint32_t j = 0; j < order; j += 2) {
			accEven -= lpc[j + 1] * work[order + i - j - 1];
			accOdd -= lpc[j + 2] * work[order + i - j - 2];
		}
		float sample = accOdd + accEven;
		work[order + i] = sample;
		synth[i] = sample;
	}

}

void g729Residu40(uint32_t order, const float *lpc, const float *speech, float *residual)
{
	uint32_t quadCount = order >> 2;
	uint32_t tailCount = order & 3U;

	for (int32_t i = 0; i < 10; i++) {
		float acc0 = speech[i];
		float acc1 = speech[i + 10];
		float acc2 = speech[i + 20];
		float acc3 = speech[i + 30];
		const float *coef = &lpc[1];
		const float *sp0 = &speech[i - 1];
		const float *sp1 = &speech[i + 9];
		const float *sp2 = &speech[i + 19];
		const float *sp3 = &speech[i + 29];

		for (uint32_t q = quadCount; q != 0; q--) {
			float tap0 = coef[0];
			float tap1 = coef[1];
			float tap2 = coef[2];
			float tap3 = coef[3];
			acc0 += tap0 * sp0[0] + tap1 * sp0[-1];
			acc0 += tap2 * sp0[-2];
			acc0 += tap3 * sp0[-3];
			acc1 += tap0 * sp1[0] + tap1 * sp1[-1];
			acc1 += tap2 * sp1[-2];
			acc1 += tap3 * sp1[-3];
			acc2 += tap0 * sp2[0] + tap1 * sp2[-1];
			acc2 += tap2 * sp2[-2];
			acc2 += tap3 * sp2[-3];
			acc3 += tap0 * sp3[0] + tap1 * sp3[-1];
			acc3 += tap2 * sp3[-2];
			acc3 += tap3 * sp3[-3];
			coef += 4;
			sp0 -= 4;
			sp1 -= 4;
			sp2 -= 4;
			sp3 -= 4;
		}
		for (uint32_t r = tailCount; r != 0; r--) {
			float c = *coef++;
			acc0 += c * *sp0--;
			acc1 += c * *sp1--;
			acc2 += c * *sp2--;
			acc3 += c * *sp3--;
		}
		residual[i] = acc0;
		residual[i + 10] = acc1;
		residual[i + 20] = acc2;
		residual[i + 30] = acc3;
	}
}

void g729Residu80(uint32_t order, const float *lpc, const float *speech, float *residual)
{
	uint32_t quadCount = order >> 2;
	uint32_t tailCount = order & 3U;

	for (int32_t i = 0; i < 20; i++) {
		float acc0 = speech[i];
		float acc1 = speech[i + 20];
		float acc2 = speech[i + 40];
		float acc3 = speech[i + 60];
		const float *coef = &lpc[1];
		const float *sp0 = &speech[i - 1];
		const float *sp1 = &speech[i + 19];
		const float *sp2 = &speech[i + 39];
		const float *sp3 = &speech[i + 59];

		for (uint32_t q = quadCount; q != 0; q--) {
			float tap0 = coef[0];
			float tap1 = coef[1];
			float tap2 = coef[2];
			float tap3 = coef[3];
			acc0 += tap0 * sp0[0] + tap1 * sp0[-1];
			acc0 += tap2 * sp0[-2];
			acc0 += tap3 * sp0[-3];
			acc1 += tap0 * sp1[0] + tap1 * sp1[-1];
			acc1 += tap2 * sp1[-2];
			acc1 += tap3 * sp1[-3];
			acc2 += tap0 * sp2[0] + tap1 * sp2[-1];
			acc2 += tap2 * sp2[-2];
			acc2 += tap3 * sp2[-3];
			acc3 += tap0 * sp3[0] + tap1 * sp3[-1];
			acc3 += tap2 * sp3[-2];
			acc3 += tap3 * sp3[-3];
			coef += 4;
			sp0 -= 4;
			sp1 -= 4;
			sp2 -= 4;
			sp3 -= 4;
		}
		for (uint32_t r = tailCount; r != 0; r--) {
			float c = *coef++;
			acc0 += c * *sp0--;
			acc1 += c * *sp1--;
			acc2 += c * *sp2--;
			acc3 += c * *sp3--;
		}
		residual[i] = acc0;
		residual[i + 20] = acc1;
		residual[i + 40] = acc2;
		residual[i + 60] = acc3;
	}
}
