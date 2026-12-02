/*
 * Self-contained ARM EABI 64-bit arithmetic and unwind/EH runtime helpers
 * for Welcome Park (wp/).
 */
#include <stddef.h>
#include <stdint.h>

typedef struct WpUdivMod64 {
	uint64_t quot;
	uint64_t rem;
} WpUdivMod64;

static WpUdivMod64 udivmod64(uint64_t num, uint64_t den)
{
	WpUdivMod64 res = { 0ULL, 0ULL };
	if (den == 0ULL)
		return res;
	uint64_t quot = 0ULL;
	uint64_t rem = 0ULL;
	for (int bit = 63; bit >= 0; --bit) {
		rem = (rem << 1) | ((num >> bit) & 1ULL);
		if (rem >= den) {
			rem -= den;
			quot |= (1ULL << bit);
		}
	}
	res.quot = quot;
	res.rem = rem;
	return res;
}

uint64_t __udivdi3(uint64_t num, uint64_t den)
{
	return udivmod64(num, den).quot;
}

uint64_t __umoddi3(uint64_t num, uint64_t den)
{
	return udivmod64(num, den).rem;
}

int64_t __divdi3(int64_t num, int64_t den)
{
	int neg = (num < 0) ^ (den < 0);
	uint64_t un = num < 0 ? (uint64_t)(-num) : (uint64_t)num;
	uint64_t ud = den < 0 ? (uint64_t)(-den) : (uint64_t)den;
	uint64_t q = udivmod64(un, ud).quot;
	return neg ? -(int64_t)q : (int64_t)q;
}

int64_t __moddi3(int64_t num, int64_t den)
{
	int neg = num < 0;
	uint64_t un = num < 0 ? (uint64_t)(-num) : (uint64_t)num;
	uint64_t ud = den < 0 ? (uint64_t)(-den) : (uint64_t)den;
	uint64_t r = udivmod64(un, ud).rem;
	return neg ? -(int64_t)r : (int64_t)r;
}

uint32_t __udivsi3(uint32_t num, uint32_t den)
{
	if (den == 0U)
		return 0U;
	uint32_t quot = 0U;
	uint32_t rem = 0U;
	for (int bit = 31; bit >= 0; --bit) {
		rem = (rem << 1) | ((num >> bit) & 1U);
		if (rem >= den) {
			rem -= den;
			quot |= (1U << bit);
		}
	}
	return quot;
}

uint32_t __umodsi3(uint32_t num, uint32_t den)
{
	if (den == 0U)
		return 0U;
	uint32_t rem = 0U;
	for (int bit = 31; bit >= 0; --bit) {
		rem = (rem << 1) | ((num >> bit) & 1U);
		if (rem >= den)
			rem -= den;
	}
	return rem;
}

int32_t __divsi3(int32_t num, int32_t den)
{
	int neg = (num < 0) ^ (den < 0);
	uint32_t un = num < 0 ? (uint32_t)(-num) : (uint32_t)num;
	uint32_t ud = den < 0 ? (uint32_t)(-den) : (uint32_t)den;
	uint32_t q = __udivsi3(un, ud);
	return neg ? -(int32_t)q : (int32_t)q;
}

int32_t __modsi3(int32_t num, int32_t den)
{
	int neg = num < 0;
	uint32_t un = num < 0 ? (uint32_t)(-num) : (uint32_t)num;
	uint32_t ud = den < 0 ? (uint32_t)(-den) : (uint32_t)den;
	uint32_t r = __umodsi3(un, ud);
	return neg ? -(int32_t)r : (int32_t)r;
}

uint64_t __lshrdi3(uint64_t val, int shift)
{
	if (shift <= 0)
		return val;
	if (shift >= 64)
		return 0ULL;
	uint32_t lo = (uint32_t)val;
	uint32_t hi = (uint32_t)(val >> 32);
	if (shift >= 32)
		return (uint64_t)(hi >> (shift - 32));
	uint32_t newLo = (lo >> shift) | (hi << (32 - shift));
	uint32_t newHi = hi >> shift;
	return ((uint64_t)newHi << 32) | (uint64_t)newLo;
}

uint64_t __ashldi3(uint64_t val, int shift)
{
	if (shift <= 0)
		return val;
	if (shift >= 64)
		return 0ULL;
	uint32_t lo = (uint32_t)val;
	uint32_t hi = (uint32_t)(val >> 32);
	if (shift >= 32)
		return ((uint64_t)(lo << (shift - 32))) << 32;
	uint32_t newHi = (hi << shift) | (lo >> (32 - shift));
	uint32_t newLo = lo << shift;
	return ((uint64_t)newHi << 32) | (uint64_t)newLo;
}

int64_t __ashrdi3(int64_t val, int shift)
{
	if (shift <= 0)
		return val;
	if (shift >= 64)
		return val < 0 ? -1LL : 0LL;
	uint32_t lo = (uint32_t)(uint64_t)val;
	int32_t hi = (int32_t)((uint64_t)val >> 32);
	if (shift >= 32) {
		uint32_t newLo = (uint32_t)(hi >> (shift - 32));
		uint32_t newHi = hi < 0 ? 0xFFFFFFFFU : 0U;
		return (int64_t)(((uint64_t)newHi << 32) | (uint64_t)newLo);
	}
	uint32_t newLo = (lo >> shift) | ((uint32_t)hi << (32 - shift));
	uint32_t newHi = (uint32_t)(hi >> shift);
	return (int64_t)(((uint64_t)newHi << 32) | (uint64_t)newLo);
}

uintptr_t __stack_chk_guard = (uintptr_t)0x595E9FBDUL;

void __stack_chk_fail(void)
{
	for (;;) {
	}
}

int __snc_personality_v0(int state, void *uecb, void *context)
{
	(void)state;
	(void)uecb;
	(void)context;
	return 9; /* _URC_FAILURE */
}

void _Unwind_Resume(void *uecb)
{
	(void)uecb;
	for (;;) {
	}
}
