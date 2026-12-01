
/*
 * The GNU C library's character classes and tables, which libsonyc has beside NetBSD's
 * (__ctype_b, __ctype_tolower, __ctype_toupper) and libsonystdc++ is built with.
 */
#ifndef _ISbit
#define	_ISbit(bit)	((bit) < 8 ? ((1 << (bit)) << 8) : ((1 << (bit)) >> 8))
enum {
	_ISupper = _ISbit(0),
	_ISlower = _ISbit(1),
	_ISalpha = _ISbit(2),
	_ISdigit = _ISbit(3),
	_ISxdigit = _ISbit(4),
	_ISspace = _ISbit(5),
	_ISprint = _ISbit(6),
	_ISgraph = _ISbit(7),
	_ISblank = _ISbit(8),
	_IScntrl = _ISbit(9),
	_ISpunct = _ISbit(10),
	_ISalnum = _ISbit(11)
};
__BEGIN_DECLS
extern const unsigned short *__ctype_b;
extern const int *__ctype_tolower;
extern const int *__ctype_toupper;
__END_DECLS
#endif
