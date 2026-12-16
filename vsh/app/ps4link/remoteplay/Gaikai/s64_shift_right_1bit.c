/*
 * Signed 64-bit arithmetic right shift by 1 bit (__s64_shift_right_1bit),
 * matching SNC's libsnc i64ops helper.
 */

#ifdef __SNC__
#pragma control autoinlinesize=0
#endif

typedef union {
	long long v;
	struct {
		unsigned int lo;
		int hi;
	} w;
} s64parts;

long long __s64_shift_right_1bit(long long value)
{
	s64parts a;

	a.v = value;
	a.w.lo = (a.w.lo >> 1) | ((unsigned int)a.w.hi << 31);
	a.w.hi >>= 1;
	return a.v;
}
