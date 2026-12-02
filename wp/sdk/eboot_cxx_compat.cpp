/*
 * C++11 / 3.57 SNC Dinkumware STL -> 0.996 SceLibc/SceLibm/SceLibstdcxx
 * compatibility bridge for Welcome Park (pd0:app/NPXS10007/eboot.bin).
 */
#include "wp_sdk.h"

#include <stddef.h>
#include <stdint.h>

extern "C" {
extern void *malloc(size_t size);
extern void free(void *ptr);
extern void abort(void);
extern float _FSin(float x, unsigned int quadrant);
extern void _ZNSt13runtime_errorD2Ev(void *self);
}

void *operator new(size_t size)
{
	void *ptr = malloc(size ? size : 1U);
	if (!ptr)
		abort();
	return ptr;
}

void *operator new[](size_t size)
{
	return ::operator new(size);
}

void operator delete(void *ptr) throw()
{
	if (ptr)
		free(ptr);
}

void operator delete[](void *ptr) throw()
{
	if (ptr)
		free(ptr);
}

namespace std {

class exception {
public:
	exception() throw();
	exception(const exception &other) throw();
	virtual ~exception() throw();
	virtual const char *what() const throw();
protected:
	virtual void _Doraise() const;
	const char *mWhat;
};

exception::exception(const exception &other) throw()
	: mWhat(other.mWhat)
{
}

const char *exception::what() const throw()
{
	return mWhat ? mWhat : "std::exception";
}

void _Xlength_error(const char *msg)
{
	sceClibPrintf("wp std::_Xlength_error: %s\n", msg ? msg : "");
	abort();
}

void _Xout_of_range(const char *msg)
{
	sceClibPrintf("wp std::_Xout_of_range: %s\n", msg ? msg : "");
	abort();
}

} /* namespace std */

extern "C" {

void _ZNSt13runtime_errorD1Ev(void *self)
{
	_ZNSt13runtime_errorD2Ev(self);
}

/* Typeinfo & vtable for std::exception and std::runtime_error */
extern const void *_ZTVN10__cxxabiv117__class_type_infoE[];
extern const void *_ZTVN10__cxxabiv120__si_class_type_infoE[];
extern void _ZNSt9exceptionD2Ev(void *self);
extern void _ZNKSt9exception8_DoraiseEv(const void *self);

static void stdExceptionD1(void *self) { _ZNSt9exceptionD2Ev(self); }
static void stdExceptionD0(void *self) { _ZNSt9exceptionD2Ev(self); free(self); }
static const char *stdExceptionWhat(const void *self) { (void)self; return "std::exception"; }

const char _ZTSSt9exception[] = "St9exception";
const void *_ZTISt9exception[2] = {
	&_ZTVN10__cxxabiv117__class_type_infoE[2],
	_ZTSSt9exception
};

const void *_ZTVSt9exception[6] = {
	NULL,
	_ZTISt9exception,
	(const void *)stdExceptionD1,
	(const void *)stdExceptionD0,
	(const void *)stdExceptionWhat,
	(const void *)_ZNKSt9exception8_DoraiseEv
};

const char _ZTSSt13runtime_error[] = "St13runtime_error";
const void *_ZTISt13runtime_error[3] = {
	&_ZTVN10__cxxabiv120__si_class_type_infoE[2],
	_ZTSSt13runtime_error,
	_ZTISt9exception
};

void __cxa_guard_abort(uint64_t *guard)
{
	if (guard)
		*guard = 0ULL;
}

void _Assert(const char *msg, const char *file)
{
	sceClibPrintf("wp assert failed: %s (%s)\n", msg ? msg : "", file ? file : "");
	abort();
}

float _FSinx(float x, unsigned int quadrant, int unusedFlag)
{
	(void)unusedFlag;
	return _FSin(x, quadrant);
}

double sqrt(double x)
{
	if (x <= 0.0)
		return 0.0;
	double guess = x > 1.0 ? x * 0.5 : 1.0;
	for (int i = 0; i < 24; ++i)
		guess = 0.5 * (guess + x / guess);
	return guess;
}

} /* extern "C" */
