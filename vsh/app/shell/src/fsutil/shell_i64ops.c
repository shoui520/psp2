/*
 * SceShell 64-bit integer arithmetic helpers (__ashldi3, __divdi3, __udivdi3,
 * __umoddi3).  Sony's SceShell links only these four 64-bit runtime routines
 * (3.650.011-CEX: 0x8137d680, 0x8137d698, 0x8137d9f0, 0x8137dce8) without separate
 * __lshrdi3 or __u64_shift_right_1bit entry points, so shift helpers are kept
 * strictly inline here.
 */

#include <stdint.h>

extern unsigned int __udivsi3(unsigned int dividend, unsigned int divisor);
extern int __divsi3(int dividend, int divisor);
extern long long __aeabi_ldiv0(long long returnValue);

typedef union {
	uint64_t full;
	struct {
		uint32_t low;
		uint32_t high;
	} parts;
} ShellUInt64Parts;

static inline __attribute__((always_inline)) uint64_t
shiftRightLogicalUInt64(uint64_t value, unsigned int shiftAmount)
{
	ShellUInt64Parts src, dst;

	if (shiftAmount > 63U)
		return 0ULL;
	if (shiftAmount == 0U)
		return value;
	src.full = value;
	if (shiftAmount < 32U) {
		dst.parts.low = (src.parts.low >> shiftAmount) |
				(src.parts.high << (32U - shiftAmount));
		dst.parts.high = src.parts.high >> shiftAmount;
	} else {
		dst.parts.high = 0U;
		dst.parts.low = src.parts.high >> (shiftAmount - 32U);
	}
	return dst.full;
}

static inline __attribute__((always_inline)) uint64_t
shiftRightOneUInt64(uint64_t value)
{
	ShellUInt64Parts src;

	src.full = value;
	src.parts.low = (src.parts.low >> 1) | (src.parts.high << 31);
	src.parts.high >>= 1;
	return src.full;
}

static inline __attribute__((always_inline)) int
countLeadingZerosUInt64(ShellUInt64Parts value)
{
	return value.parts.high != 0U
		? __builtin_clz(value.parts.high)
		: (__builtin_clz(value.parts.low) + 32);
}

long long __ashldi3(long long value, long long count)
{
	ShellUInt64Parts src, dst;
	uint64_t shiftAmount = (uint64_t)count;

	if (shiftAmount > 63ULL)
		return 0LL;
	if (shiftAmount == 0ULL)
		return value;
	src.full = (uint64_t)value;
	if (shiftAmount < 32ULL) {
		unsigned int shift = (unsigned int)shiftAmount;
		dst.parts.high = (src.parts.high << shift) |
				 (src.parts.low >> (32U - shift));
		dst.parts.low = src.parts.low << shift;
	} else {
		unsigned int shift = (unsigned int)(shiftAmount - 32ULL);
		dst.parts.high = src.parts.low << shift;
		dst.parts.low = 0U;
	}
	return (long long)dst.full;
}

unsigned long long __udivdi3(unsigned long long dividend, unsigned long long divisor)
{
	ShellUInt64Parts num, den, remainder, trial, quotient;
	int shiftAmount, remainingBits, fits;

	num.full = dividend;
	den.full = divisor;
	if (den.parts.high == 0U) {
		if (num.parts.high == 0U)
			return __udivsi3(num.parts.low, den.parts.low);
		if (den.parts.low == 1U)
			return dividend;
		if (den.parts.low == 0U)
			return (unsigned long long)__aeabi_ldiv0((long long)dividend);
		if ((den.parts.low & (0U - den.parts.low)) == den.parts.low)
			return shiftRightLogicalUInt64(
				dividend, (unsigned int)(31 - __builtin_clz(den.parts.low)));
	}
	if (divisor > dividend)
		return 0ULL;
	if (num.parts.high == den.parts.high && num.parts.low == den.parts.low)
		return 1ULL;

	shiftAmount = countLeadingZerosUInt64(den) - countLeadingZerosUInt64(num);
	remainingBits = shiftAmount + 1;
	if (shiftAmount != 0)
		den.full = (uint64_t)__ashldi3((long long)den.full, (long long)shiftAmount);
	quotient.full = 0ULL;
	remainder.full = dividend;
	for (;;) {
		trial.full = remainder.full - den.full;
		remainingBits--;
		fits = (int)trial.parts.high >= 0;
		quotient.parts.high = (quotient.parts.high << 1) | (quotient.parts.low >> 31);
		quotient.parts.low <<= 1;
		if (fits) {
			quotient.parts.low |= 1U;
			if (remainingBits == 0)
				break;
			remainder.full = trial.full;
		} else if (remainingBits == 0) {
			break;
		}
		den.full = shiftRightOneUInt64(den.full);
	}
	return quotient.full;
}

long long __divdi3(long long dividend, long long divisor)
{
	ShellUInt64Parts num, den;
	uint32_t dividendNeg, divisorNeg;
	long long quotient;

	num.full = (uint64_t)dividend;
	den.full = (uint64_t)divisor;
	if ((int)den.parts.low < 0 ? den.parts.high == 0xffffffffU : den.parts.high == 0U) {
		if ((int)num.parts.low < 0 ? num.parts.high == 0xffffffffU : num.parts.high == 0U)
			return __divsi3((int)num.parts.low, (int)den.parts.low);
		if ((int)den.parts.low == 1)
			return dividend;
		if ((int)den.parts.low == -1)
			return -dividend;
		if (den.parts.low == 0U)
			return __aeabi_ldiv0(dividend);
	}
	if (den.parts.high == num.parts.high && den.parts.low == num.parts.low)
		return 1LL;
	dividendNeg = num.parts.high >> 31;
	divisorNeg = den.parts.high >> 31;
	if (dividendNeg)
		dividend = -dividend;
	if (divisorNeg)
		divisor = -divisor;
	quotient = (long long)__udivdi3((unsigned long long)dividend,
					(unsigned long long)divisor);
	if (dividendNeg ^ divisorNeg)
		quotient = -quotient;
	return quotient;
}

unsigned long long __umoddi3(unsigned long long dividend, unsigned long long divisor)
{
	return dividend - __udivdi3(dividend, divisor) * divisor;
}
