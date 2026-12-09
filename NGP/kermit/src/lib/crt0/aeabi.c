/*
 * NGP/kermit/src/lib/crt0/aeabi.c
 *
 * Self-contained ARM EABI arithmetic helpers (__aeabi_uidiv, __aeabi_idiv,
 * __aeabi_uidivmod, __aeabi_idivmod, __aeabi_uldivmod, __aeabi_ul2f) so
 * NGP/kermit builds cleanly with -nostdlib and zero external libgcc dependency.
 */

#include "kermit_types.h"

extern int __aeabi_idiv0(int val);
extern SceInt64 __aeabi_ldiv0(SceInt64 val);

static SceUInt32 udivmod32(SceUInt32 num, SceUInt32 den, SceUInt32 *outRem)
{
	SceUInt32 q = 0, r = 0;
	int i;

	if (den == 0) {
		if (outRem != SCE_NULL)
			*outRem = 0;
		return (SceUInt32)__aeabi_idiv0(0);
	}

	for (i = 31; i >= 0; i--) {
		r = (r << 1) | ((num >> i) & 1u);
		if (r >= den) {
			r -= den;
			q |= (1u << i);
		}
	}
	if (outRem != SCE_NULL)
		*outRem = r;
	return q;
}

SceUInt64 __kermit_udivmod64(SceUInt64 num, SceUInt64 den, SceUInt64 *outRem)
{
	SceUInt64 q = 0, r = 0;
	int i;

	if (den == 0) {
		if (outRem != SCE_NULL)
			*outRem = 0;
		return (SceUInt64)__aeabi_ldiv0(0);
	}

	for (i = 63; i >= 0; i--) {
		r = (r << 1) | ((num >> i) & 1ull);
		if (r >= den) {
			r -= den;
			q |= (1ull << i);
		}
	}
	if (outRem != SCE_NULL)
		*outRem = r;
	return q;
}

SceInt64 __kermit_sdivmod64(SceInt64 num, SceInt64 den, SceInt64 *outRem)
{
	int qneg = 0, rneg = 0;
	SceUInt64 un, ud, uq, ur = 0;
	SceInt64 sq, sr;

	if (den == 0) {
		if (outRem != SCE_NULL)
			*outRem = 0;
		return __aeabi_ldiv0(num < 0 ? (SceInt64)0x8000000000000000ll : 0x7FFFFFFFFFFFFFFFll);
	}

	if (num < 0) {
		qneg ^= 1;
		rneg = 1;
		un = (SceUInt64)(-(num + 1)) + 1ull;
	} else {
		un = (SceUInt64)num;
	}

	if (den < 0) {
		qneg ^= 1;
		ud = (SceUInt64)(-(den + 1)) + 1ull;
	} else {
		ud = (SceUInt64)den;
	}

	uq = __kermit_udivmod64(un, ud, &ur);
	sq = qneg ? -(SceInt64)uq : (SceInt64)uq;
	sr = rneg ? -(SceInt64)ur : (SceInt64)ur;
	if (outRem != SCE_NULL)
		*outRem = sr;
	return sq;
}

SceUInt32 __aeabi_uidiv(SceUInt32 num, SceUInt32 den)
{
	return udivmod32(num, den, SCE_NULL);
}

SceUInt64 __aeabi_uidivmod(SceUInt32 num, SceUInt32 den)
{
	SceUInt32 rem = 0;
	SceUInt32 quo = udivmod32(num, den, &rem);
	return ((SceUInt64)rem << 32) | (SceUInt64)quo;
}

SceInt32 __aeabi_idiv(SceInt32 num, SceInt32 den)
{
	int neg = 0;
	SceUInt32 un, ud, q;

	if (den == 0)
		return __aeabi_idiv0(num < 0 ? (SceInt32)0x80000000 : 0x7FFFFFFF);
	if (num < 0) {
		neg ^= 1;
		un = (SceUInt32)(-(SceInt64)num);
	} else {
		un = (SceUInt32)num;
	}
	if (den < 0) {
		neg ^= 1;
		ud = (SceUInt32)(-(SceInt64)den);
	} else {
		ud = (SceUInt32)den;
	}
	q = udivmod32(un, ud, SCE_NULL);
	return neg ? -(SceInt32)q : (SceInt32)q;
}

SceInt64 __aeabi_idivmod(SceInt32 num, SceInt32 den)
{
	int qneg = 0, rneg = 0;
	SceUInt32 un, ud, rem = 0, quo;
	SceInt32 sq, sr;

	if (den == 0)
		return (SceInt64)__aeabi_idiv0(num < 0 ? (SceInt32)0x80000000 : 0x7FFFFFFF);
	if (num < 0) {
		qneg ^= 1;
		rneg = 1;
		un = (SceUInt32)(-(SceInt64)num);
	} else {
		un = (SceUInt32)num;
	}
	if (den < 0) {
		qneg ^= 1;
		ud = (SceUInt32)(-(SceInt64)den);
	} else {
		ud = (SceUInt32)den;
	}
	quo = udivmod32(un, ud, &rem);
	sq = qneg ? -(SceInt32)quo : (SceInt32)quo;
	sr = rneg ? -(SceInt32)rem : (SceInt32)rem;
	return ((SceInt64)(SceUInt32)sr << 32) | (SceUInt64)(SceUInt32)sq;
}

__attribute__((weak)) int __aeabi_idiv0(int val)
{
	return val;
}

__attribute__((weak)) SceInt64 __aeabi_ldiv0(SceInt64 val)
{
	return val;
}

float __aeabi_ul2f(SceUInt64 val)
{
	SceUInt32 hi = (SceUInt32)(val >> 32);
	SceUInt32 lo = (SceUInt32)(val & 0xFFFFFFFFu);
	return (float)hi * 4294967296.0f + (float)lo;
}

double __aeabi_ul2d(SceUInt64 val)
{
	SceUInt32 hi = (SceUInt32)(val >> 32);
	SceUInt32 lo = (SceUInt32)(val & 0xFFFFFFFFu);
	return (double)hi * 4294967296.0 + (double)lo;
}

SceUInt64 __aeabi_f2ulz(float x)
{
	union { float f; SceUInt32 u; } bits;
	SceInt32 exp;
	SceUInt64 mant;

	bits.f = x;
	if ((bits.u & 0x80000000u) != 0)
		return 0;
	exp = (SceInt32)((bits.u >> 23) & 0xFFu) - 127;
	if (exp < 0)
		return 0;
	if (exp >= 64)
		return 0xFFFFFFFFFFFFFFFFull;
	mant = (SceUInt64)((bits.u & 0x007FFFFFu) | 0x00800000u);
	if (exp >= 23)
		return mant << (exp - 23);
	return mant >> (23 - exp);
}

SceInt64 __aeabi_f2lz(float x)
{
	union { float f; SceUInt32 u; } bits;
	SceInt32 exp;
	SceUInt64 mant;
	SceUInt64 mag;
	int neg;

	bits.f = x;
	neg = (bits.u >> 31) != 0;
	exp = (SceInt32)((bits.u >> 23) & 0xFFu) - 127;
	if (exp < 0)
		return 0;
	if (exp >= 63)
		return neg ? (SceInt64)0x8000000000000000ll : 0x7FFFFFFFFFFFFFFFll;
	mant = (SceUInt64)((bits.u & 0x007FFFFFu) | 0x00800000u);
	mag = (exp >= 23) ? (mant << (exp - 23)) : (mant >> (23 - exp));
	return neg ? -(SceInt64)mag : (SceInt64)mag;
}

SceUInt64 __aeabi_d2ulz(double x)
{
	union { double d; SceUInt64 u; } bits;
	SceInt32 exp;
	SceUInt64 mant;

	bits.d = x;
	if ((bits.u & 0x8000000000000000ull) != 0)
		return 0;
	exp = (SceInt32)((bits.u >> 52) & 0x7FFu) - 1023;
	if (exp < 0)
		return 0;
	if (exp >= 64)
		return 0xFFFFFFFFFFFFFFFFull;
	mant = (bits.u & 0x000FFFFFFFFFFFFFull) | 0x0010000000000000ull;
	if (exp >= 52)
		return mant << (exp - 52);
	return mant >> (52 - exp);
}
