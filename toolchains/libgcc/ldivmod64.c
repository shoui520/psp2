/*
 * The signed BPABI 64-bit divide helper, from GCC's
 * libgcc/config/arm/bpabi.c (Copyright (C) 2003-2013 Free Software Foundation,
 * Inc.; GCC Runtime Library Exception 3.1). For modules that carry only the
 * signed helper without __gnu_uldivmod_helper.
 */

long long __divdi3(long long dividend, long long divisor);

long long __gnu_ldivmod_helper(long long dividend, long long divisor,
			       long long *remainder)
{
	long long quotient = __divdi3(dividend, divisor);

	*remainder = dividend - divisor * quotient;
	return quotient;
}
