/*
 * SceShell 64-bit integer arithmetic helpers (__ashldi3, __divdi3, __udivdi3,
 * __umoddi3) matching libgcc's Knuth 16-bit half-word __udivmoddi4 layout
 * (3.650.011-CEX: 0x8137d680, 0x8137d698, 0x8137d9f0, 0x8137dce8).
 */

#include <stdint.h>

extern unsigned int __udivsi3(unsigned int dividend, unsigned int divisor);
extern unsigned int __umodsi3(unsigned int dividend, unsigned int divisor);

typedef union {
	uint64_t full;
	struct {
		uint32_t low;
		uint32_t high;
	} parts;
} ShellUInt64Parts;

static inline __attribute__((always_inline)) uint32_t
udivqrnnd(uint32_t *remOut, uint32_t numHi, uint32_t numLo, uint32_t denom)
{
	uint32_t denHi = denom >> 16;
	uint32_t denLo = denom & 0xFFFFU;
	uint32_t quotHi = __udivsi3(numHi, denHi);
	uint32_t remHi = __umodsi3(numHi, denHi);
	uint32_t prod = quotHi * denLo;
	uint32_t rem = (remHi << 16) | (numLo >> 16);

	if (rem < prod) {
		quotHi--;
		rem += denom;
		if (rem >= denom && rem < prod) {
			quotHi--;
			rem += denom;
		}
	}
	rem -= prod;

	uint32_t quotLo = __udivsi3(rem, denHi);
	uint32_t remLo = __umodsi3(rem, denHi);
	prod = quotLo * denLo;
	rem = (remLo << 16) | (numLo & 0xFFFFU);

	if (rem < prod) {
		quotLo--;
		rem += denom;
		if (rem >= denom && rem < prod) {
			quotLo--;
			rem += denom;
		}
	}
	rem -= prod;

	if (remOut != 0)
		*remOut = rem;
	return (quotHi << 16) | quotLo;
}

static inline __attribute__((always_inline)) uint64_t
shellUdivmoddi4(uint64_t dividend, uint64_t divisor, uint64_t *remOut)
{
	ShellUInt64Parts numParts, denParts, remParts;
	uint32_t quotLo, quotHi;
	uint32_t numLo, numHi, denLo, denHi;

	numParts.full = dividend;
	denParts.full = divisor;
	numLo = numParts.parts.low;
	numHi = numParts.parts.high;
	denLo = denParts.parts.low;
	denHi = denParts.parts.high;

	if (denHi == 0U) {
		if (denLo > numHi) {
			uint32_t shift = (uint32_t)__builtin_clz(denLo);
			if (shift != 0U) {
				denLo <<= shift;
				numHi = (numHi << shift) | (numLo >> (32U - shift));
				numLo <<= shift;
			}
			uint32_t rem;
			quotLo = udivqrnnd(&rem, numHi, numLo, denLo);
			numLo = rem >> shift;
			quotHi = 0U;
			numHi = 0U;
		} else {
			if (denLo == 0U)
				denLo = __udivsi3(1U, denLo);
			uint32_t shift = (uint32_t)__builtin_clz(denLo);
			if (shift == 0U) {
				numHi -= denLo;
				quotHi = 1U;
			} else {
				uint32_t invShift = 32U - shift;
				denLo <<= shift;
				uint32_t numTop = numHi >> invShift;
				numHi = (numHi << shift) | (numLo >> invShift);
				numLo <<= shift;
				uint32_t rem;
				quotHi = udivqrnnd(&rem, numTop, numHi, denLo);
				numHi = rem;
			}
			uint32_t rem;
			quotLo = udivqrnnd(&rem, numHi, numLo, denLo);
			numLo = rem >> shift;
			numHi = 0U;
		}
	} else {
		if (denHi > numHi) {
			quotLo = 0U;
			quotHi = 0U;
		} else {
			uint32_t shift = (uint32_t)__builtin_clz(denHi);
			if (shift == 0U) {
				if (numHi > denHi || numLo >= denLo) {
					quotLo = 1U;
					uint32_t borrow = (numLo < denLo) ? 1U : 0U;
					numLo -= denLo;
					numHi -= denHi + borrow;
				} else {
					quotLo = 0U;
				}
				quotHi = 0U;
			} else {
				uint32_t invShift = 32U - shift;
				denHi = (denHi << shift) | (denLo >> invShift);
				denLo <<= shift;
				uint32_t numTop = numHi >> invShift;
				numHi = (numHi << shift) | (numLo >> invShift);
				numLo <<= shift;

				uint32_t rem;
				quotLo = udivqrnnd(&rem, numTop, numHi, denHi);
				uint64_t prod = (uint64_t)quotLo * (uint64_t)denLo;
				uint32_t prodHi = (uint32_t)(prod >> 32);
				uint32_t prodLo = (uint32_t)prod;
				if (prodHi > rem || (prodHi == rem && prodLo > numLo)) {
					quotLo--;
					uint64_t prodFull = ((uint64_t)prodHi << 32) | prodLo;
					prodFull -= ((uint64_t)denHi << 32) | denLo;
					prodHi = (uint32_t)(prodFull >> 32);
					prodLo = (uint32_t)prodFull;
				}
				uint64_t remShift = ((uint64_t)rem << 32) | numLo;
				remShift -= ((uint64_t)prodHi << 32) | prodLo;
				uint32_t remShiftHi = (uint32_t)(remShift >> 32);
				uint32_t remShiftLo = (uint32_t)remShift;
				numHi = remShiftHi >> shift;
				numLo = (remShiftLo >> shift) | (remShiftHi << invShift);
				quotHi = 0U;
			}
		}
	}

	if (remOut != 0) {
		remParts.parts.low = numLo;
		remParts.parts.high = numHi;
		*remOut = remParts.full;
	}

	ShellUInt64Parts quotParts;
	quotParts.parts.low = quotLo;
	quotParts.parts.high = quotHi;
	return quotParts.full;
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
	return shellUdivmoddi4(dividend, divisor, 0);
}

long long __divdi3(long long dividend, long long divisor)
{
	int neg = 0;
	uint64_t udividend = (uint64_t)dividend;
	uint64_t udivisor = (uint64_t)divisor;

	if (dividend < 0) {
		udividend = 0ULL - udividend;
		neg = ~neg;
	}
	if (divisor < 0) {
		udivisor = 0ULL - udivisor;
		neg = ~neg;
	}

	uint64_t quot = shellUdivmoddi4(udividend, udivisor, 0);
	if (neg != 0)
		quot = 0ULL - quot;
	return (long long)quot;
}

unsigned long long __umoddi3(unsigned long long dividend, unsigned long long divisor)
{
	uint64_t rem = 0ULL;
	shellUdivmoddi4(dividend, divisor, &rem);
	return rem;
}
