/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC00DA0..0xBFC01920)
 * Formatted console output: doprnt, printf (4.3BSD-derived, no FP,
 * compiled with cc2.11 -EL -O2 -G 0).
 */

extern void putchar();
extern char *memchr();
extern int strlen();
extern char _ctype_[];

#define IS_ASCII(c) ((unsigned int)(c) <= 0x7f)
#define IS_DIGIT(c) ((_ctype_ + 1)[c] & 0x04)

#define BUF_SIZE  348

#define LONGINT   0x01
#define LONGDBL   0x02
#define SHORTINT  0x04
#define ALT       0x08
#define LADJUST   0x10
#define ZEROPAD   0x20
#define HEXPREFIX 0x40

#define ARG(type) \
	((flags & LONGINT) ? (type)(*argp++) : \
	 (flags & SHORTINT) ? (type)(short)(*argp++) : (type)(*argp++))

int
doprnt(fd, fmt0, argp)
	int fd;
	unsigned char *fmt0;
	int *argp;
{
	register unsigned char *fmt;
	register unsigned int ch;
	register int cnt;
	register int n;
	register char *t;
	unsigned long ul;
	int base;
	int fp_hi;
	int fp_lo;
	int softsign;
	int dprec;
	int fieldsz;
	int flags;
	int fpprec;
	int prec;
	int realsz;
	int size;
	int width;
	char sign;
	int expt;
	char *digs;
	char buf[BUF_SIZE];
	int expsize;
	char *cp;

	if (fmt0 == 0)
		return 0;

	digs = "0123456789abcdef";
	fmt = fmt0;
	for (cnt = 0; ; ++fmt) {
		if ((ch = *fmt) == 0)
			return cnt;
		if (ch != '%') {
			putchar(ch);
			continue;
		}
		flags = 0;
		dprec = 0;
		fpprec = 0;
		width = 0;
		prec = -1;
		sign = 0;

rflag:
		switch (*++fmt) {
		case ' ':
			if (!sign)
				sign = ' ';
			goto rflag;
		case '#':
			flags |= ALT;
			goto rflag;
		case '*':
			if ((width = *argp++) >= 0)
				goto rflag;
			width = -width;
			/* FALLTHROUGH */
		case '-':
			flags |= LADJUST;
			goto rflag;
		case '+':
			sign = '+';
			goto rflag;
		case '.':
			if (*++fmt == '*') {
				n = *argp++;
			} else {
				n = 0;
				while (IS_ASCII(*fmt) && IS_DIGIT(*fmt)) {
					n = 10 * n + (*fmt - '0');
					++fmt;
				}
				--fmt;
			}
			prec = (n < 0) ? -1 : n;
			goto rflag;
		case '0':
			flags |= ZEROPAD;
			goto rflag;
		case '1':
		case '2':
		case '3':
		case '4':
		case '5':
		case '6':
		case '7':
		case '8':
		case '9':
			n = 0;
			do {
				n = 10 * n + (*fmt - '0');
				++fmt;
			} while (IS_ASCII(*fmt) && IS_DIGIT(*fmt));
			width = n;
			--fmt;
			goto rflag;
		case 'L':
			flags |= LONGDBL;
			goto rflag;
		case 'h':
			flags |= SHORTINT;
			goto rflag;
		case 'l':
			flags |= LONGINT;
			goto rflag;
		case 'c':
			*(t = buf) = (char)(*argp++);
			size = 1;
			sign = 0;
			goto pforw;
		case 'D':
			flags |= LONGINT;
			/* FALLTHROUGH */
		case 'd':
		case 'i':
			ul = ARG(long);
			if ((long)ul < 0) {
				ul = -(long)ul;
				sign = '-';
			}
			base = 10;
			goto number;
		case 'n':
			if (flags & LONGINT)
				*(long *)(*argp++) = cnt;
			else if (flags & SHORTINT)
				*(short *)(*argp++) = cnt;
			else
				*(int *)(*argp++) = cnt;
			break;
		case 'O':
			flags |= LONGINT;
			/* FALLTHROUGH */
		case 'o':
			ul = ARG(unsigned long);
			base = 8;
			goto nosign;
		case 'p':
			ul = (unsigned long)(*argp++);
			base = 16;
			goto nosign;
		case 's':
			if ((t = (char *)(*argp++)) == 0)
				t = "(null)";
			if (prec >= 0) {
				char *p;

				p = memchr(t, 0, prec);
				if (p != 0) {
					size = p - t;
					if (size > prec)
						size = prec;
				} else {
					size = prec;
				}
			} else {
				size = strlen(t);
			}
			sign = 0;
			goto pforw;
		case 'U':
			flags |= LONGINT;
			/* FALLTHROUGH */
		case 'u':
			ul = ARG(unsigned long);
			base = 10;
			goto nosign;
		case 'X':
			digs = "0123456789ABCDEF";
			/* FALLTHROUGH */
		case 'x':
			ul = ARG(unsigned long);
			base = 16;
			if ((flags & ALT) && ul != 0)
				flags |= HEXPREFIX;
nosign:
			sign = 0;
number:
			if ((dprec = prec) >= 0)
				flags &= ~ZEROPAD;
			t = buf + BUF_SIZE;
			if (ul != 0 || prec != 0) {
				do {
					*--t = digs[ul % base];
					ul /= base;
				} while (ul);
				digs = "0123456789abcdef";
				if ((flags & ALT) && base == 8 && *t != '0')
					*--t = '0';
			}
			size = buf + BUF_SIZE - t;
pforw:
			fieldsz = size + fpprec;
			if (sign)
				fieldsz++;
			if (flags & HEXPREFIX)
				fieldsz += 2;
			realsz = (dprec > fieldsz) ? dprec : fieldsz;

			if ((flags & (LADJUST | ZEROPAD)) == 0 && width) {
				for (n = realsz; n < width; n++)
					putchar(' ');
			}
			if (sign)
				putchar(sign);
			if (flags & HEXPREFIX) {
				putchar('0');
				putchar((char)*fmt);
			}
			if ((flags & (LADJUST | ZEROPAD)) == ZEROPAD) {
				for (n = realsz; n < width; n++)
					putchar('0');
			}
			for (n = fieldsz; n < dprec; n++)
				putchar('0');
			for (n = size; --n >= 0; )
				putchar(*t++);
			while (--fpprec >= 0)
				putchar('0');
			if (flags & LADJUST) {
				for (n = realsz; n < width; n++)
					putchar(' ');
			}
			cnt += (width > realsz) ? width : realsz;
			break;
		case '\0':
			return cnt;
		default:
			putchar((char)*fmt);
			cnt++;
			break;
		}
	}
}

int
printf(fmt, a1, a2, a3)
	char *fmt;
	int a1;
	int a2;
	int a3;
{
	int *ap = (int *)&fmt + 1;

	ap[0] = a1;
	ap[1] = a2;
	ap[2] = a3;
	return doprnt(1, fmt, ap);
}
