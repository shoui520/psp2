/*
 * aeabi_rt.c - Freestanding ARMv6-M (Cortex-M0) EABI & memory runtime helpers.
 *
 * Mirrors the compiler runtime section at 0xD5D0..0xD970 in the original
 * Cypress TrueTouch Gen5 firmware so NGP/touch/cypress builds completely
 * self-contained without an external ARMv6-M libgcc/libc.
 */

#include <stddef.h>
#include <stdint.h>

void *memcpy(void *dst, const void *src, size_t n)
{
	uint8_t *d = (uint8_t *)dst;
	const uint8_t *s = (const uint8_t *)src;
	while (n-- != 0U)
		*d++ = *s++;
	return dst;
}

void *memmove(void *dst, const void *src, size_t n)
{
	uint8_t *d = (uint8_t *)dst;
	const uint8_t *s = (const uint8_t *)src;
	if (d < s) {
		while (n-- != 0U)
			*d++ = *s++;
	} else if (d > s) {
		d += n;
		s += n;
		while (n-- != 0U)
			*--d = *--s;
	}
	return dst;
}

void *memset(void *dst, int c, size_t n)
{
	uint8_t *d = (uint8_t *)dst;
	uint8_t v = (uint8_t)c;
	while (n-- != 0U)
		*d++ = v;
	return dst;
}

static uint32_t udivmod32(uint32_t n, uint32_t d, uint32_t *rem_out)
{
	uint32_t q = 0U;
	uint32_t r = 0U;
	int i;

	if (d == 0U) {
		if (rem_out != NULL)
			*rem_out = 0U;
		return 0U;
	}

	for (i = 31; i >= 0; i--) {
		r = (r << 1) | ((n >> (uint32_t)i) & 1U);
		if (r >= d) {
			r -= d;
			q |= (1U << (uint32_t)i);
		}
	}

	if (rem_out != NULL)
		*rem_out = r;
	return q;
}

uint32_t __aeabi_uidiv(uint32_t n, uint32_t d)
{
	return udivmod32(n, d, NULL);
}

/* ARM EABI: returns quotient in r0, remainder in r1 (little-endian uint64_t). */
uint64_t __aeabi_uidivmod(uint32_t n, uint32_t d)
{
	uint32_t rem = 0U;
	uint32_t q = udivmod32(n, d, &rem);
	return ((uint64_t)rem << 32) | (uint64_t)q;
}

int32_t __aeabi_idiv(int32_t n, int32_t d)
{
	int neg = 0;
	uint32_t un, ud, q;

	if (d == 0)
		return 0;

	if (n < 0) {
		neg ^= 1;
		un = (uint32_t)(-(int64_t)n);
	} else {
		un = (uint32_t)n;
	}

	if (d < 0) {
		neg ^= 1;
		ud = (uint32_t)(-(int64_t)d);
	} else {
		ud = (uint32_t)d;
	}

	q = udivmod32(un, ud, NULL);
	return neg ? (int32_t)(0U - q) : (int32_t)q;
}

/* ARM EABI: returns signed quotient in r0, signed remainder in r1. */
uint64_t __aeabi_idivmod(int32_t n, int32_t d)
{
	int qneg = 0;
	int rneg = 0;
	uint32_t un, ud, q, rem = 0U;
	int32_t sq, sr;

	if (d == 0)
		return 0ULL;

	if (n < 0) {
		qneg ^= 1;
		rneg = 1;
		un = (uint32_t)(-(int64_t)n);
	} else {
		un = (uint32_t)n;
	}

	if (d < 0) {
		qneg ^= 1;
		ud = (uint32_t)(-(int64_t)d);
	} else {
		ud = (uint32_t)d;
	}

	q = udivmod32(un, ud, &rem);
	sq = qneg ? (int32_t)(0U - q) : (int32_t)q;
	sr = rneg ? (int32_t)(0U - rem) : (int32_t)rem;
	return ((uint64_t)(uint32_t)sr << 32) | (uint64_t)(uint32_t)sq;
}

/* 64-bit multiply using only 32x32->32 Cortex-M0 MULS instructions. */
uint64_t __aeabi_lmul(uint64_t a, uint64_t b)
{
	uint32_t a_lo = (uint32_t)a;
	uint32_t a_hi = (uint32_t)(a >> 32);
	uint32_t b_lo = (uint32_t)b;
	uint32_t b_hi = (uint32_t)(b >> 32);
	uint32_t a0 = a_lo & 0xFFFFU;
	uint32_t a1 = a_lo >> 16;
	uint32_t b0 = b_lo & 0xFFFFU;
	uint32_t b1 = b_lo >> 16;
	uint32_t p00 = a0 * b0;
	uint32_t p01 = a0 * b1;
	uint32_t p10 = a1 * b0;
	uint32_t p11 = a1 * b1;
	uint32_t mid = (p00 >> 16) + (p01 & 0xFFFFU) + (p10 & 0xFFFFU);
	uint32_t lo = (p00 & 0xFFFFU) | (mid << 16);
	uint32_t hi = p11 + (p01 >> 16) + (p10 >> 16) + (mid >> 16)
	              + (a_lo * b_hi) + (a_hi * b_lo);
	return ((uint64_t)hi << 32) | (uint64_t)lo;
}

/* 64-bit shifts using only 32-bit Cortex-M0 shift instructions. */
uint64_t __aeabi_llsl(uint64_t v, int shift)
{
	uint32_t lo = (uint32_t)v;
	uint32_t hi = (uint32_t)(v >> 32);
	uint32_t s = (uint32_t)shift;
	if (s == 0U)
		return v;
	if (s >= 64U)
		return 0ULL;
	if (s >= 32U) {
		hi = lo << (s - 32U);
		lo = 0U;
	} else {
		hi = (hi << s) | (lo >> (32U - s));
		lo = lo << s;
	}
	return ((uint64_t)hi << 32) | (uint64_t)lo;
}

uint64_t __aeabi_llsr(uint64_t v, int shift)
{
	uint32_t lo = (uint32_t)v;
	uint32_t hi = (uint32_t)(v >> 32);
	uint32_t s = (uint32_t)shift;
	if (s == 0U)
		return v;
	if (s >= 64U)
		return 0ULL;
	if (s >= 32U) {
		lo = hi >> (s - 32U);
		hi = 0U;
	} else {
		lo = (lo >> s) | (hi << (32U - s));
		hi = hi >> s;
	}
	return ((uint64_t)hi << 32) | (uint64_t)lo;
}

/* Helper invoked by startup.S::__aeabi_uldivmod trampoline. */
uint64_t aeabi_udivmod64(uint64_t n, uint64_t d, uint64_t *rem_out)
{
	uint64_t q = 0ULL;
	uint64_t r = 0ULL;
	int i;

	if (d == 0ULL) {
		if (rem_out != NULL)
			*rem_out = 0ULL;
		return 0ULL;
	}

	for (i = 0; i < 64; i++) {
		r = (r << 1) | (n >> 63);
		n <<= 1;
		q <<= 1;
		if (r >= d) {
			r -= d;
			q |= 1ULL;
		}
	}

	if (rem_out != NULL)
		*rem_out = r;
	return q;
}
