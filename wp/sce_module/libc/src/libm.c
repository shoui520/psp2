#include <stdint.h>
#include <stddef.h>

/* Dinkumware floating-point constant unions (little-endian IEEE 754; on ARM long double == double) */
typedef union WpDconst {
	uint16_t words[4];
	double value;
} WpDconst;

typedef union WpFconst {
	uint16_t words[2];
	float value;
} WpFconst;

const WpDconst _Denorm  = {{ 0x0001, 0x0000, 0x0000, 0x0000 }};
const WpDconst _Inf     = {{ 0x0000, 0x0000, 0x0000, 0x7FF0 }};
const WpDconst _Nan     = {{ 0x0000, 0x0000, 0x0000, 0x7FF8 }};
const WpDconst _Snan    = {{ 0x0001, 0x0000, 0x0000, 0x7FF0 }};
const WpDconst _Dbl     = {{ 0x0000, 0x0000, 0x0000, 0x0000 }};

const WpFconst _FDenorm = {{ 0x0001, 0x0000 }};
const WpFconst _FInf    = {{ 0x0000, 0x7F80 }};
const WpFconst _FNan    = {{ 0x0000, 0x7FC0 }};
const WpFconst _FSnan   = {{ 0x0001, 0x7F80 }};
const WpFconst _Flt     = {{ 0x0000, 0x0000 }};

const WpDconst _LDenorm = {{ 0x0001, 0x0000, 0x0000, 0x0000 }};
const WpDconst _LInf    = {{ 0x0000, 0x0000, 0x0000, 0x7FF0 }};
const WpDconst _LNan    = {{ 0x0000, 0x0000, 0x0000, 0x7FF8 }};
const WpDconst _LSnan   = {{ 0x0001, 0x0000, 0x0000, 0x7FF0 }};
const WpDconst _Ldbl    = {{ 0x0000, 0x0000, 0x0000, 0x0000 }};

static const double kPi       = 3.14159265358979323846;
static const double kHalfPi   = 1.57079632679489661923;
static const double kTwoPi    = 6.28318530717958647692;
static const double kLn2      = 0.69314718055994530942;
static const double kLn10     = 2.30258509299404568402;
static const double kInvLn2   = 1.44269504088896340736;
static const double kSqrtPi   = 1.77245385090551602730;

static inline uint64_t doubleToBits(double x) { union { double d; uint64_t u; } v; v.d = x; return v.u; }
static inline double bitsToDouble(uint64_t u) { union { double d; uint64_t u; } v; v.u = u; return v.d; }
static inline uint32_t floatToBits(float x)   { union { float f; uint32_t u; } v; v.f = x; return v.u; }
static inline float bitsToFloat(uint32_t u)   { union { float f; uint32_t u; } v; v.u = u; return v.f; }

static inline int isNanD(double x) {
	uint64_t u = doubleToBits(x) & 0x7FFFFFFFFFFFFFFFULL;
	return u > 0x7FF0000000000000ULL;
}

static inline int isInfD(double x) {
	uint64_t u = doubleToBits(x) & 0x7FFFFFFFFFFFFFFFULL;
	return u == 0x7FF0000000000000ULL;
}

static inline int isNanF(float x) {
	uint32_t u = floatToBits(x) & 0x7FFFFFFFU;
	return u > 0x7F800000U;
}

static inline int isInfF(float x) {
	uint32_t u = floatToBits(x) & 0x7FFFFFFFU;
	return u == 0x7F800000U;
}

/* Dinkumware classification helpers */
short _Dtest(double *px) {
	uint64_t u = doubleToBits(*px) & 0x7FFFFFFFFFFFFFFFULL;
	if (u == 0ULL) return 0;
	if (u < 0x0010000000000000ULL) return -2;
	if (u < 0x7FF0000000000000ULL) return -1;
	if (u == 0x7FF0000000000000ULL) return 1;
	return 2;
}
short _Dclass(double x) { return _Dtest(&x); }
int _Dsign(double x) { return (int)(doubleToBits(x) >> 63); }
short _Fpcomp(double x, double y) {
	if (isNanD(x) || isNanD(y)) return 0;
	if (x < y) return 1;
	if (x == y) return 2;
	return 4;
}

short _FDtest(float *px) {
	uint32_t u = floatToBits(*px) & 0x7FFFFFFFU;
	if (u == 0U) return 0;
	if (u < 0x00800000U) return -2;
	if (u < 0x7F800000U) return -1;
	if (u == 0x7F800000U) return 1;
	return 2;
}
short _FDclass(float x) { return _FDtest(&x); }
int _FDsign(float x) { return (int)(floatToBits(x) >> 31); }
short _FFpcomp(float x, float y) { return _Fpcomp((double)x, (double)y); }

short _LDtest(long double *px) { double d = (double)*px; return _Dtest(&d); }
short _LDclass(long double x) { return _Dclass((double)x); }
int _LDsign(long double x) { return _Dsign((double)x); }
short _LFpcomp(long double x, long double y) { return _Fpcomp((double)x, (double)y); }

/* Basic operations */
double fabs(double x) { return bitsToDouble(doubleToBits(x) & 0x7FFFFFFFFFFFFFFFULL); }
float fabsf(float x) { return bitsToFloat(floatToBits(x) & 0x7FFFFFFFU); }
long double fabsl(long double x) { return (long double)fabs((double)x); }

double copysign(double x, double y) {
	return bitsToDouble((doubleToBits(x) & 0x7FFFFFFFFFFFFFFFULL) | (doubleToBits(y) & 0x8000000000000000ULL));
}
float copysignf(float x, float y) {
	return bitsToFloat((floatToBits(x) & 0x7FFFFFFFU) | (floatToBits(y) & 0x80000000U));
}
long double copysignl(long double x, long double y) { return (long double)copysign((double)x, (double)y); }

double nan(const char *tag) { (void)tag; return _Nan.value; }
float nanf(const char *tag) { (void)tag; return _FNan.value; }
long double nanl(const char *tag) { (void)tag; return (long double)_LNan.value; }

double trunc(double x) {
	if (isNanD(x) || isInfD(x) || fabs(x) >= 4503599627370496.0) return x;
	return (double)(int64_t)x;
}
float truncf(float x) { return (float)trunc((double)x); }
long double truncl(long double x) { return (long double)trunc((double)x); }

double floor(double x) {
	if (isNanD(x) || isInfD(x) || fabs(x) >= 4503599627370496.0) return x;
	double t = trunc(x);
	return (t > x) ? (t - 1.0) : t;
}
float floorf(float x) { return (float)floor((double)x); }
long double floorl(long double x) { return (long double)floor((double)x); }

double ceil(double x) {
	if (isNanD(x) || isInfD(x) || fabs(x) >= 4503599627370496.0) return x;
	double t = trunc(x);
	return (t < x) ? (t + 1.0) : t;
}
float ceilf(float x) { return (float)ceil((double)x); }
long double ceill(long double x) { return (long double)ceil((double)x); }

double round(double x) {
	if (isNanD(x) || isInfD(x)) return x;
	return x >= 0.0 ? floor(x + 0.5) : ceil(x - 0.5);
}
float roundf(float x) { return (float)round((double)x); }
long double roundl(long double x) { return (long double)round((double)x); }

double rint(double x) { return round(x); }
float rintf(float x) { return roundf(x); }
long double rintl(long double x) { return roundl(x); }
double nearbyint(double x) { return round(x); }
float nearbyintf(float x) { return roundf(x); }
long double nearbyintl(long double x) { return roundl(x); }

long lrint(double x) { return (long)round(x); }
long lrintf(float x) { return (long)roundf(x); }
long lrintl(long double x) { return (long)roundl(x); }
long long llrint(double x) { return (long long)round(x); }
long long llrintf(float x) { return (long long)roundf(x); }
long long llrintl(long double x) { return (long long)roundl(x); }
long lround(double x) { return (long)round(x); }
long lroundf(float x) { return (long)roundf(x); }
long lroundl(long double x) { return (long)roundl(x); }
long long llround(double x) { return (long long)round(x); }
long long llroundf(float x) { return (long long)roundf(x); }
long long llroundl(long double x) { return (long long)roundl(x); }

double fmax(double x, double y) { if (isNanD(x)) return y; if (isNanD(y)) return x; return x >= y ? x : y; }
float fmaxf(float x, float y) { if (isNanF(x)) return y; if (isNanF(y)) return x; return x >= y ? x : y; }
long double fmaxl(long double x, long double y) { return (long double)fmax((double)x, (double)y); }

double fmin(double x, double y) { if (isNanD(x)) return y; if (isNanD(y)) return x; return x <= y ? x : y; }
float fminf(float x, float y) { if (isNanF(x)) return y; if (isNanF(y)) return x; return x <= y ? x : y; }
long double fminl(long double x, long double y) { return (long double)fmin((double)x, (double)y); }

double fdim(double x, double y) { if (isNanD(x) || isNanD(y)) return _Nan.value; return x > y ? (x - y) : 0.0; }
float fdimf(float x, float y) { return (float)fdim((double)x, (double)y); }
long double fdiml(long double x, long double y) { return (long double)fdim((double)x, (double)y); }

double fma(double x, double y, double z) { return x * y + z; }
float fmaf(float x, float y, float z) { return x * y + z; }
long double fmal(long double x, long double y, long double z) { return x * y + z; }

double modf(double x, double *iptr) {
	double whole = trunc(x);
	if (iptr) *iptr = whole;
	return x - whole;
}
float modff(float x, float *iptr) {
	float whole = truncf(x);
	if (iptr) *iptr = whole;
	return x - whole;
}
long double modfl(long double x, long double *iptr) {
	double w = 0.0;
	double f = modf((double)x, &w);
	if (iptr) *iptr = (long double)w;
	return (long double)f;
}

double frexp(double x, int *expOut) {
	uint64_t u = doubleToBits(x);
	uint64_t mag = u & 0x7FFFFFFFFFFFFFFFULL;
	if (mag == 0ULL || mag >= 0x7FF0000000000000ULL) {
		if (expOut) *expOut = 0;
		return x;
	}
	int e = (int)(mag >> 52) - 1022;
	if (expOut) *expOut = e;
	uint64_t mant = (u & 0x800FFFFFFFFFFFFFULL) | 0x3FE0000000000000ULL;
	return bitsToDouble(mant);
}
float frexpf(float x, int *expOut) { return (float)frexp((double)x, expOut); }
long double frexpl(long double x, int *expOut) { return (long double)frexp((double)x, expOut); }

double ldexp(double x, int expVal) {
	if (x == 0.0 || isNanD(x) || isInfD(x) || expVal == 0) return x;
	while (expVal > 512) { x *= bitsToDouble(0x5FF0000000000000ULL); expVal -= 512; }
	while (expVal < -512) { x *= bitsToDouble(0x1FF0000000000000ULL); expVal += 512; }
	uint64_t scale = ((uint64_t)(expVal + 1023) & 0x7FFULL) << 52;
	return x * bitsToDouble(scale);
}
float ldexpf(float x, int expVal) { return (float)ldexp((double)x, expVal); }
long double ldexpl(long double x, int expVal) { return (long double)ldexp((double)x, expVal); }

double scalbn(double x, int n) { return ldexp(x, n); }
float scalbnf(float x, int n) { return ldexpf(x, n); }
long double scalbnl(long double x, int n) { return ldexpl(x, n); }
double scalbln(double x, long n) { return ldexp(x, (int)n); }
float scalblnf(float x, long n) { return ldexpf(x, (int)n); }
long double scalblnl(long double x, long n) { return ldexpl(x, (int)n); }

int ilogb(double x) { int e = 0; frexp(x, &e); return e - 1; }
int ilogbf(float x) { return ilogb((double)x); }
int ilogbl(long double x) { return ilogb((double)x); }
double logb(double x) { return (double)ilogb(x); }
float logbf(float x) { return (float)ilogb((double)x); }
long double logbl(long double x) { return (long double)ilogb((double)x); }

double fmod(double x, double y) {
	if (y == 0.0 || isNanD(x) || isNanD(y) || isInfD(x)) return _Nan.value;
	if (isInfD(y)) return x;
	double q = trunc(x / y);
	return x - q * y;
}
float fmodf(float x, float y) { return (float)fmod((double)x, (double)y); }
long double fmodl(long double x, long double y) { return (long double)fmod((double)x, (double)y); }

double remquo(double x, double y, int *quo) {
	if (y == 0.0 || isNanD(x) || isNanD(y) || isInfD(x)) { if (quo) *quo = 0; return _Nan.value; }
	double q = round(x / y);
	if (quo) *quo = (int)q;
	return x - q * y;
}
float remquof(float x, float y, int *quo) { return (float)remquo((double)x, (double)y, quo); }
long double remquol(long double x, long double y, int *quo) { return (long double)remquo((double)x, (double)y, quo); }
double remainder(double x, double y) { return remquo(x, y, NULL); }
float remainderf(float x, float y) { return remquof(x, y, NULL); }
long double remainderl(long double x, long double y) { return remquol(x, y, NULL); }

double nextafter(double x, double y) {
	if (isNanD(x) || isNanD(y)) return x + y;
	if (x == y) return y;
	if (x == 0.0) return copysign(_Denorm.value, y);
	uint64_t u = doubleToBits(x);
	if ((x > 0.0) == (y > x)) ++u;
	else --u;
	return bitsToDouble(u);
}
float nextafterf(float x, float y) {
	if (isNanF(x) || isNanF(y)) return x + y;
	if (x == y) return y;
	if (x == 0.0f) return copysignf(_FDenorm.value, y);
	uint32_t u = floatToBits(x);
	if ((x > 0.0f) == (y > x)) ++u;
	else --u;
	return bitsToFloat(u);
}
long double nextafterl(long double x, long double y) { return (long double)nextafter((double)x, (double)y); }
double nexttoward(double x, long double y) { return nextafter(x, (double)y); }
float nexttowardf(float x, long double y) { return nextafterf(x, (float)y); }
long double nexttowardl(long double x, long double y) { return nextafterl(x, y); }

/* Square root & cube root */
double sqrt(double x) {
	if (x < 0.0 || isNanD(x)) return _Nan.value;
	if (x == 0.0 || isInfD(x)) return x;
	int e = 0;
	double m = frexp(x, &e);
	if (e & 1) { m *= 2.0; --e; }
	double y = 0.5 * (m + 1.0);
	for (int i = 0; i < 6; ++i)
		y = 0.5 * (y + m / y);
	return ldexp(y, e / 2);
}
float sqrtf(float x) { return (float)sqrt((double)x); }
long double sqrtl(long double x) { return (long double)sqrt((double)x); }

double cbrt(double x) {
	if (x == 0.0 || isNanD(x) || isInfD(x)) return x;
	double ax = fabs(x);
	int e = 0;
	double m = frexp(ax, &e);
	int r = e % 3;
	if (r < 0) r += 3;
	while (r > 0) { m *= 2.0; --e; --r; }
	double y = 0.6 + 0.4 * m;
	for (int i = 0; i < 7; ++i)
		y = (2.0 * y + m / (y * y)) / 3.0;
	return copysign(ldexp(y, e / 3), x);
}
float cbrtf(float x) { return (float)cbrt((double)x); }
long double cbrtl(long double x) { return (long double)cbrt((double)x); }

double hypot(double x, double y) {
	double ax = fabs(x), ay = fabs(y);
	if (ax < ay) { double t = ax; ax = ay; ay = t; }
	if (ax == 0.0) return 0.0;
	double r = ay / ax;
	return ax * sqrt(1.0 + r * r);
}
float hypotf(float x, float y) { return (float)hypot((double)x, (double)y); }
long double hypotl(long double x, long double y) { return (long double)hypot((double)x, (double)y); }

/* Exponential & Logarithm */
double exp(double x) {
	if (isNanD(x)) return x;
	if (x > 709.78) return _Inf.value;
	if (x < -745.13) return 0.0;
	double kf = round(x * kInvLn2);
	int k = (int)kf;
	double r = x - kf * kLn2;
	double sum = 1.0;
	double term = 1.0;
	for (int i = 1; i <= 14; ++i) {
		term *= r / (double)i;
		sum += term;
	}
	return ldexp(sum, k);
}
float expf(float x) { return (float)exp((double)x); }
long double expl(long double x) { return (long double)exp((double)x); }
double exp2(double x) { return exp(x * kLn2); }
float exp2f(float x) { return (float)exp2((double)x); }
long double exp2l(long double x) { return (long double)exp2((double)x); }
double expm1(double x) {
	if (fabs(x) < 1e-4) return x * (1.0 + x * (0.5 + x * (1.0 / 6.0 + x / 24.0)));
	return exp(x) - 1.0;
}
float expm1f(float x) { return (float)expm1((double)x); }
long double expm1l(long double x) { return (long double)expm1((double)x); }

short _Exp(double *px, double y, short eoff) {
	double v = exp(*px) * y;
	*px = ldexp(v, eoff);
	return _Dtest(px);
}
short _FExp(float *px, float y, short eoff) { double d = *px; short r = _Exp(&d, (double)y, eoff); *px = (float)d; return r; }
short _LExp(long double *px, long double y, short eoff) { double d = (double)*px; short r = _Exp(&d, (double)y, eoff); *px = (long double)d; return r; }

double log(double x) {
	if (x < 0.0 || isNanD(x)) return _Nan.value;
	if (x == 0.0) return -_Inf.value;
	if (isInfD(x)) return _Inf.value;
	int e = 0;
	double m = frexp(x, &e);
	if (m < 0.7071067811865475) { m *= 2.0; --e; }
	double y = (m - 1.0) / (m + 1.0);
	double y2 = y * y;
	double sum = y;
	double term = y;
	for (int k = 3; k <= 21; k += 2) {
		term *= y2;
		sum += term / (double)k;
	}
	return 2.0 * sum + (double)e * kLn2;
}
float logf(float x) { return (float)log((double)x); }
long double logl(long double x) { return (long double)log((double)x); }
double log10(double x) { return log(x) / kLn10; }
float log10f(float x) { return (float)log10((double)x); }
long double log10l(long double x) { return (long double)log10((double)x); }
double log2(double x) { return log(x) * kInvLn2; }
float log2f(float x) { return (float)log2((double)x); }
long double log2l(long double x) { return (long double)log2((double)x); }
double log1p(double x) {
	if (fabs(x) < 1e-4) return x * (1.0 - x * (0.5 - x * (1.0 / 3.0 - 0.25 * x)));
	return log(1.0 + x);
}
float log1pf(float x) { return (float)log1p((double)x); }
long double log1pl(long double x) { return (long double)log1p((double)x); }

double _Log(double x, int baseflag) { return baseflag ? log10(x) : log(x); }
float _FLog(float x, int baseflag) { return (float)_Log((double)x, baseflag); }
long double _LLog(long double x, int baseflag) { return (long double)_Log((double)x, baseflag); }

double pow(double x, double y) {
	if (y == 0.0) return 1.0;
	if (x == 1.0) return 1.0;
	if (isNanD(x) || isNanD(y)) return _Nan.value;
	if (x == 0.0) return y > 0.0 ? 0.0 : _Inf.value;
	if (x < 0.0) {
		double yi = trunc(y);
		if (yi != y) return _Nan.value;
		double res = exp(y * log(-x));
		return (((int64_t)yi) & 1) ? -res : res;
	}
	return exp(y * log(x));
}
float powf(float x, float y) { return (float)pow((double)x, (double)y); }
long double powl(long double x, long double y) { return (long double)pow((double)x, (double)y); }

/* Trigonometric functions */
static double sinReduced(double x) {
	double x2 = x * x;
	double term = x;
	double sum = x;
	for (int i = 1; i <= 9; ++i) {
		term *= -x2 / (double)((2 * i) * (2 * i + 1));
		sum += term;
	}
	return sum;
}

static double cosReduced(double x) {
	double x2 = x * x;
	double term = 1.0;
	double sum = 1.0;
	for (int i = 1; i <= 9; ++i) {
		term *= -x2 / (double)((2 * i - 1) * (2 * i));
		sum += term;
	}
	return sum;
}

double sin(double x) {
	if (isNanD(x) || isInfD(x)) return _Nan.value;
	double k = round(x / kHalfPi);
	int q = ((int)(int64_t)k) & 3;
	double r = x - k * kHalfPi;
	switch (q) {
	case 0: return sinReduced(r);
	case 1: return cosReduced(r);
	case 2: return -sinReduced(r);
	default: return -cosReduced(r);
	}
}
float sinf(float x) { return (float)sin((double)x); }
long double sinl(long double x) { return (long double)sin((double)x); }

double cos(double x) {
	if (isNanD(x) || isInfD(x)) return _Nan.value;
	return sin(x + kHalfPi);
}
float cosf(float x) { return (float)cos((double)x); }
long double cosl(long double x) { return (long double)cos((double)x); }

double _Sin(double x, unsigned int qoff) { return qoff ? cos(x) : sin(x); }
float _FSin(float x, unsigned int qoff) { return (float)_Sin((double)x, qoff); }
long double _LSin(long double x, unsigned int qoff) { return (long double)_Sin((double)x, qoff); }

double tan(double x) { return sin(x) / cos(x); }
float tanf(float x) { return (float)tan((double)x); }
long double tanl(long double x) { return (long double)tan((double)x); }

double atan(double x) {
	if (isNanD(x)) return x;
	int neg = x < 0.0;
	double ax = neg ? -x : x;
	int inv = 0;
	if (ax > 1.0) { ax = 1.0 / ax; inv = 1; }
	int shift = 0;
	if (ax > 0.2679491924311227) {
		ax = (ax * 1.7320508075688772 - 1.0) / (1.7320508075688772 + ax);
		shift = 1;
	}
	double axSq = ax * ax;
	double sum = ax;
	double term = ax;
	for (int k = 3; k <= 21; k += 2) {
		term *= -axSq;
		sum += term / (double)k;
	}
	if (shift) sum += kPi / 6.0;
	if (inv) sum = kHalfPi - sum;
	return neg ? -sum : sum;
}
float atanf(float x) { return (float)atan((double)x); }
long double atanl(long double x) { return (long double)atan((double)x); }

double atan2(double y, double x) {
	if (isNanD(x) || isNanD(y)) return _Nan.value;
	if (x > 0.0) return atan(y / x);
	if (x < 0.0) return y >= 0.0 ? atan(y / x) + kPi : atan(y / x) - kPi;
	if (y > 0.0) return kHalfPi;
	if (y < 0.0) return -kHalfPi;
	return 0.0;
}
float atan2f(float y, float x) { return (float)atan2((double)y, (double)x); }
long double atan2l(long double y, long double x) { return (long double)atan2((double)y, (double)x); }

double asin(double x) {
	if (fabs(x) > 1.0 || isNanD(x)) return _Nan.value;
	return atan2(x, sqrt(1.0 - x * x));
}
float asinf(float x) { return (float)asin((double)x); }
long double asinl(long double x) { return (long double)asin((double)x); }

double acos(double x) {
	if (fabs(x) > 1.0 || isNanD(x)) return _Nan.value;
	return atan2(sqrt(1.0 - x * x), x);
}
float acosf(float x) { return (float)acos((double)x); }
long double acosl(long double x) { return (long double)acos((double)x); }

/* Hyperbolic functions */
double sinh(double x) { return 0.5 * (exp(x) - exp(-x)); }
float sinhf(float x) { return (float)sinh((double)x); }
long double sinhl(long double x) { return (long double)sinh((double)x); }
double _Sinh(double x, double y) { return sinh(x) * y; }
float _FSinh(float x, float y) { return (float)_Sinh((double)x, (double)y); }
long double _LSinh(long double x, long double y) { return (long double)_Sinh((double)x, (double)y); }

double cosh(double x) { return 0.5 * (exp(x) + exp(-x)); }
float coshf(float x) { return (float)cosh((double)x); }
long double coshl(long double x) { return (long double)cosh((double)x); }
double _Cosh(double x, double y) { return cosh(x) * y; }
float _FCosh(float x, float y) { return (float)_Cosh((double)x, (double)y); }
long double _LCosh(long double x, long double y) { return (long double)_Cosh((double)x, (double)y); }

double tanh(double x) {
	if (x > 20.0) return 1.0;
	if (x < -20.0) return -1.0;
	double e2 = exp(2.0 * x);
	return (e2 - 1.0) / (e2 + 1.0);
}
float tanhf(float x) { return (float)tanh((double)x); }
long double tanhl(long double x) { return (long double)tanh((double)x); }

double asinh(double x) { return log(x + sqrt(x * x + 1.0)); }
float asinhf(float x) { return (float)asinh((double)x); }
long double asinhl(long double x) { return (long double)asinh((double)x); }

double acosh(double x) { return x < 1.0 ? _Nan.value : log(x + sqrt(x * x - 1.0)); }
float acoshf(float x) { return (float)acosh((double)x); }
long double acoshl(long double x) { return (long double)acosh((double)x); }

double atanh(double x) { return fabs(x) >= 1.0 ? _Nan.value : 0.5 * log((1.0 + x) / (1.0 - x)); }
float atanhf(float x) { return (float)atanh((double)x); }
long double atanhl(long double x) { return (long double)atanh((double)x); }

/* Error & Gamma functions */
double erf(double x) {
	int neg = x < 0.0;
	double ax = neg ? -x : x;
	double t = 1.0 / (1.0 + 0.3275911 * ax);
	double poly = t * (0.254829592 + t * (-0.284496736 + t * (1.421413741 + t * (-1.453152027 + t * 1.061405429))));
	double res = 1.0 - poly * exp(-ax * ax);
	return neg ? -res : res;
}
float erff(float x) { return (float)erf((double)x); }
long double erfl(long double x) { return (long double)erf((double)x); }
double erfc(double x) { return 1.0 - erf(x); }
float erfcf(float x) { return (float)erfc((double)x); }
long double erfcl(long double x) { return (long double)erfc((double)x); }

double lgamma(double x) {
	static const double cof[6] = {
		76.18009172947146, -86.50532032941677, 24.01409824083091,
		-1.231739572450155, 0.001208650973866179, -0.000005395239384953
	};
	double tmp = x + 5.5;
	tmp -= (x + 0.5) * log(tmp);
	double ser = 1.000000000190015;
	for (int j = 0; j < 6; ++j)
		ser += cof[j] / (x + (double)(j + 1));
	return -tmp + log(2.5066282746310005 * ser / x);
}
float lgammaf(float x) { return (float)lgamma((double)x); }
long double lgammal(long double x) { return (long double)lgamma((double)x); }
double tgamma(double x) { return exp(lgamma(x)); }
float tgammaf(float x) { return (float)tgamma((double)x); }
long double tgammal(long double x) { return (long double)tgamma((double)x); }
