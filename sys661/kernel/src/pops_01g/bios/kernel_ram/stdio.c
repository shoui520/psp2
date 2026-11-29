/*
 * PlayStation 1 System ROM (Kernel RAM 0x00003E80..0x00004390)
 * Console device scanning/input and stdio character/line I/O:
 * _cdevscan, _cdevinput, std_in_getchar, FileGetc, std_out_putchar,
 * FilePutc, std_in_gets, std_out_puts, exp2_post
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern int FileIoctl();
extern int FileRead();
extern int FileWrite();
extern void _circputc();
extern void ioabort_raw();
extern void kram_wbflush();
extern char _ctype_[];

struct fcb {
	int flags;
	int pad[10];
};

struct circ_buf {
	int flags;
	int pad[10];
};

extern struct fcb g_fcbs[16];
extern int g_ttyNoFlowCtrl;
extern int g_ttyColumn;

#define isprint_c(c) ((_ctype_ + 1)[(unsigned char)(c)] & 0x97)

void
_cdevscan()
{
	struct fcb *fcb;

	for (fcb = g_fcbs; fcb < &g_fcbs[16]; fcb++) {
		if (fcb->flags & 0x1000)
			FileIoctl(fcb - g_fcbs, 0x6602, 0);
	}
}

void
_cdevinput(cb, ch)
	struct circ_buf *cb;
	char ch;
{
	if (ch != 0 && !(cb->flags & 0x01)) {
		if ((ch & 0xff) == 0x03 && (cb->flags & 0x04))
			ioabort_raw(1);
		if ((ch & 0x7f) == 0x13) {
			if (g_ttyNoFlowCtrl)
				return;
			cb->flags |= 0x02;
			return;
		}
		if ((ch & 0x7f) == 0x11) {
			cb->flags &= ~0x02;
			return;
		}
	}
	if (!(cb->flags & 0x02))
		_circputc(ch, cb);
}

char
std_in_getchar()
{
	char ch;

	FileRead(0, &ch, 1);
	return ch & 0x7f;
}

int
FileGetc(fd)
	int fd;
{
	char ch;
	int n;
	int unused;

	n = FileRead(fd, &ch, 1);
	if (n <= 0)
		return -1;
	return (char)(ch & 0xff);
}

void
std_out_putchar(ch)
	char ch;
{
	switch (ch) {
	case '\n':
		std_out_putchar('\r');
		g_ttyColumn = 0;
		break;
	case '\t':
		do {
			std_out_putchar(' ');
		} while (g_ttyColumn % 8 != 0);
		return;
	default:
		if (isprint_c(ch))
			g_ttyColumn++;
		break;
	}
	FileWrite(1, &ch, 1);
}

void
FilePutc(ch, fd)
	char ch;
	int fd;
{
	FileWrite(fd, &ch, 1);
}

char *
std_in_gets(buf)
	char *buf;
{
	char *p;
	char ch;

	p = buf;
	while (1) {
		ch = std_in_getchar();
		switch (ch) {
		case '\026':
			ch = std_in_getchar();
			if (p < buf + 125) {
				*p++ = ch;
				std_out_putchar(ch);
			} else {
				std_out_putchar('\007');
			}
			break;
		case '\n':
		case '\r':
			std_out_putchar('\n');
			*p = '\0';
			return buf;
		case '\b':
		case '\177':
			if (p > buf) {
				p--;
				std_out_putchar('\b');
				std_out_putchar(' ');
				std_out_putchar('\b');
			}
			break;
		case '\t':
			ch = ' ';
		default:
			if (isprint_c(ch) && p < buf + 125) {
				*p++ = ch;
				std_out_putchar(ch);
			} else {
				std_out_putchar('\007');
			}
			break;
		}
	}
}

void
std_out_puts(s)
	char *s;
{
	char ch;

	if (s == 0)
		s = "<NULL>";
	while ((ch = *s++) != 0)
		std_out_putchar(ch);
}

void
exp2_post(val)
	unsigned char val;
{
	*(volatile unsigned char *)0x1f802041 = val;
	kram_wbflush();
}
