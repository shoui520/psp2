/*
 * ctype.h: the SDK's character classes, with Sony's declarations (SDK Release 03.570.011,
 * target/include/ctype.h). The macro forms, which read the user-mode C library's class tables,
 * come with the user-mode SDK headers; C++ gets the SDK's inline functions over the same
 * tables; the kernel classifies with SceSysclib's look_ctype_table (sysmem/ctype.h).
 */
#ifndef _CTYPE
#define _CTYPE

#ifndef EOF
#define EOF		(-1)
#endif

#if defined(__cplusplus) && !defined(_NO_CPP_INLINES)
/* the C++ inlines read the user-mode C library's class and case tables */
#define _XB		0x400	/* extra blank */
#define _XA		0x200	/* extra alphabetic */
#define _XS		0x100	/* extra space */
#define _BB		0x80	/* BEL, BS, etc. */
#define _CN		0x40	/* CR, FF, HT, NL, VT */
#define _DI		0x20	/* '0'-'9' */
#define _LO		0x10	/* 'a'-'z' */
#define _PU		0x08	/* punctuation */
#define _SP		0x04	/* space */
#define _UP		0x02	/* 'A'-'Z' */
#define _XD		0x01	/* '0'-'9', 'A'-'F', 'a'-'f' */

extern "C" {
typedef const short *_Ctype_t;

extern const _Ctype_t _Ctype;
extern const _Ctype_t _Tolotab;
extern const _Ctype_t _Touptab;

#define _Getchrtype(x)	_Ctype[(int)(x)]
#define _CTolower(x)	_Tolotab[(int)(x)]
#define _CToupper(x)	_Touptab[(int)(x)]

inline int isalnum(int c)
{
	return (_Getchrtype(c) & (_DI|_LO|_UP|_XA));
}

inline int isalpha(int c)
{
	return (_Getchrtype(c) & (_LO|_UP|_XA));
}

inline int iscntrl(int c)
{
	return (_Getchrtype(c) & _BB);
}

inline int isdigit(int c)
{
	return (_Getchrtype(c) & _DI);
}

inline int isgraph(int c)
{
	return (_Getchrtype(c) & (_DI|_LO|_PU|_UP|_XA));
}

inline int islower(int c)
{
	return (_Getchrtype(c) & _LO);
}

inline int isprint(int c)
{
	return (_Getchrtype(c) & (_DI|_LO|_PU|_SP|_UP|_XA));
}

inline int ispunct(int c)
{
	return (_Getchrtype(c) & _PU);
}

inline int _Isspace(int c)
{
	return (_Getchrtype(c) & (_CN|_SP|_XS));
}

inline int isspace(int c)
{
	return (_Isspace(c));
}

inline int isupper(int c)
{
	return (_Getchrtype(c) & _UP);
}

inline int isxdigit(int c)
{
	return (_Getchrtype(c) & _XD);
}

inline int isblank(int c)
{
	return (_Getchrtype(c) & (_SP|_XB));
}

inline int tolower(int c)
{
	return (c == EOF ? EOF : _CTolower((unsigned char)c));
}

inline int toupper(int c)
{
	return (c == EOF ? EOF : _CToupper((unsigned char)c));
}
}

#else /* C */

int isalnum(int c);
int isalpha(int c);
int isblank(int c);
int iscntrl(int c);
int isdigit(int c);
int isgraph(int c);
int islower(int c);
int isprint(int c);
int ispunct(int c);
int isspace(int c);
int isupper(int c);
int isxdigit(int c);
int tolower(int c);
int toupper(int c);

#endif /* C++ inlines */

#endif /* _CTYPE */
