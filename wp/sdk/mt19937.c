#include "wp_mt19937.h"

#define MT_N          624U
#define MT_M          397U
#define MT_MATRIX_A   0x9908B0DFU
#define MT_UPPER_MASK 0x80000000U
#define MT_LOWER_MASK 0x7FFFFFFFU

int32_t sceMt19937Init(WpMt19937Context *ctx, uint32_t seed)
{
	if (!ctx)
		return -1;
	ctx->state[0] = seed;
	for (uint32_t i = 1U; i < MT_N; ++i) {
		uint32_t prev = ctx->state[i - 1U];
		ctx->state[i] = 1812433253U * (prev ^ (prev >> 30)) + i;
	}
	ctx->count = MT_N;
	return 0;
}

uint32_t sceMt19937UInt(WpMt19937Context *ctx)
{
	if (!ctx)
		return 0U;
	static const uint32_t mag01[2] = { 0U, MT_MATRIX_A };
	if (ctx->count >= MT_N) {
		for (uint32_t kk = 0U; kk < MT_N - MT_M; ++kk) {
			uint32_t y = (ctx->state[kk] & MT_UPPER_MASK) | (ctx->state[kk + 1U] & MT_LOWER_MASK);
			ctx->state[kk] = ctx->state[kk + MT_M] ^ (y >> 1) ^ mag01[y & 1U];
		}
		for (uint32_t kk = MT_N - MT_M; kk < MT_N - 1U; ++kk) {
			uint32_t y = (ctx->state[kk] & MT_UPPER_MASK) | (ctx->state[kk + 1U] & MT_LOWER_MASK);
			ctx->state[kk] = ctx->state[kk - (MT_N - MT_M)] ^ (y >> 1) ^ mag01[y & 1U];
		}
		uint32_t y = (ctx->state[MT_N - 1U] & MT_UPPER_MASK) | (ctx->state[0] & MT_LOWER_MASK);
		ctx->state[MT_N - 1U] = ctx->state[MT_M - 1U] ^ (y >> 1) ^ mag01[y & 1U];
		ctx->count = 0U;
	}
	uint32_t val = ctx->state[ctx->count++];
	val ^= (val >> 11);
	val ^= (val << 7) & 0x9D2C5680U;
	val ^= (val << 15) & 0xEFC60000U;
	val ^= (val >> 18);
	return val;
}
