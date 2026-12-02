#include "wp_libc_internal.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

extern void *malloc(size_t size);
extern void free(void *ptr);
extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *dst, int c, size_t n);
extern size_t strlen(const char *s);
extern int isspace(int c);
extern int isdigit(int c);
extern long long strtoll(const char *s, char **endptr, int base);
extern unsigned long long strtoull(const char *s, char **endptr, int base);
extern double strtod(const char *s, char **endptr);

#define WP_MAX_FILES 64
#define WP_EOF       (-1)

typedef unsigned short wp_wchar_t;
typedef int wp_wint_t;

typedef struct WpFile {
	int inUse;
	int isFios;
	SceUID fd;
	WpFiosFH fh;
	int eofFlag;
	int errFlag;
	int ungetChar;
	int orientation;
	WpKernelLwMutexWork lock;
} WpFile;

static WpFile sFiles[WP_MAX_FILES];
WpFile _Stdin;
WpFile _Stdout;
WpFile _Stderr;

void wpLibcStdioInit(SceUID stdinFd, SceUID stdoutFd, SceUID stderrFd)
{
	memset(sFiles, 0, sizeof(sFiles));
	memset(&_Stdin, 0, sizeof(_Stdin));
	memset(&_Stdout, 0, sizeof(_Stdout));
	memset(&_Stderr, 0, sizeof(_Stderr));
	_Stdin.inUse = 1;  _Stdin.fd = stdinFd;   _Stdin.fh = -1; _Stdin.ungetChar = WP_EOF;
	_Stdout.inUse = 1; _Stdout.fd = stdoutFd; _Stdout.fh = -1; _Stdout.ungetChar = WP_EOF;
	_Stderr.inUse = 1; _Stderr.fd = stderrFd; _Stderr.fh = -1; _Stderr.ungetChar = WP_EOF;
	sceKernelCreateLwMutex(&_Stdin.lock, "SceLibcStdin", 2U, 0, NULL);
	sceKernelCreateLwMutex(&_Stdout.lock, "SceLibcStdout", 2U, 0, NULL);
	sceKernelCreateLwMutex(&_Stderr.lock, "SceLibcStderr", 2U, 0, NULL);
}

void _Lockfilelock(WpFile *stream)
{
	if (stream)
		sceKernelLockLwMutex(&stream->lock, 1, NULL);
}

void _Unlockfilelock(WpFile *stream)
{
	if (stream)
		sceKernelUnlockLwMutex(&stream->lock, 1);
}

void wpLibcFlushAllStreams(void)
{
	/* Direct unbuffered SceLibFios2/SceIo writes; nothing pending */
}

static uint16_t parseFiosOpenFlags(const char *mode)
{
	if (!mode || !*mode)
		return 0x0001U; /* RDONLY */
	int plus = 0;
	for (const char *p = mode; *p; ++p) {
		if (*p == '+') plus = 1;
	}
	if (mode[0] == 'r')
		return plus ? 0x0003U : 0x0001U;
	if (mode[0] == 'w')
		return (uint16_t)((plus ? 0x0003U : 0x0002U) | 0x0008U | 0x0010U); /* CREAT | TRUNC */
	if (mode[0] == 'a')
		return (uint16_t)((plus ? 0x0003U : 0x0002U) | 0x0008U | 0x0004U); /* CREAT | APPEND */
	return 0x0001U;
}

static WpFile *allocFileSlot(int isFios, SceUID fd, WpFiosFH fh)
{
	for (int i = 0; i < WP_MAX_FILES; ++i) {
		if (!sFiles[i].inUse) {
			memset(&sFiles[i], 0, sizeof(WpFile));
			sFiles[i].inUse = 1;
			sFiles[i].isFios = isFios;
			sFiles[i].fd = fd;
			sFiles[i].fh = fh;
			sFiles[i].ungetChar = WP_EOF;
			sceKernelCreateLwMutex(&sFiles[i].lock, "SceLibcFile", 2U, 0, NULL);
			return &sFiles[i];
		}
	}
	return NULL;
}

WpFile *fopen(const char *path, const char *mode)
{
	if (!path || !mode)
		return NULL;
	WpFiosOpenParams openParams;
	memset(&openParams, 0, sizeof(openParams));
	openParams.openFlags = parseFiosOpenFlags(mode);
	WpFiosFH fh = -1;
	if (sceFiosFHOpenWithModeSync(NULL, &fh, path, &openParams, 0666) < 0)
		return NULL;
	WpFile *stream = allocFileSlot(1, -1, fh);
	if (!stream)
		sceFiosFHCloseSync(NULL, fh);
	return stream;
}

WpFile *fdopen(int fd, const char *mode)
{
	(void)mode;
	if (fd < 0)
		return NULL;
	return allocFileSlot(0, fd, -1);
}

WpFile *freopen(const char *path, const char *mode, WpFile *stream)
{
	if (!stream || !path || !mode)
		return NULL;
	if (stream->isFios && stream->fh >= 0)
		sceFiosFHCloseSync(NULL, stream->fh);
	else if (!stream->isFios && stream->fd >= 0)
		sceIoClose(stream->fd);
	WpFiosOpenParams openParams;
	memset(&openParams, 0, sizeof(openParams));
	openParams.openFlags = parseFiosOpenFlags(mode);
	WpFiosFH fh = -1;
	stream->isFios = 1;
	stream->fd = -1;
	stream->fh = (sceFiosFHOpenWithModeSync(NULL, &fh, path, &openParams, 0666) >= 0) ? fh : -1;
	stream->eofFlag = 0;
	stream->errFlag = 0;
	stream->ungetChar = WP_EOF;
	return stream->fh >= 0 ? stream : NULL;
}

int fclose(WpFile *stream)
{
	if (!stream)
		return WP_EOF;
	int res = 0;
	if (stream->isFios && stream->fh >= 0)
		res = sceFiosFHCloseSync(NULL, stream->fh);
	else if (!stream->isFios && stream->fd >= 0)
		res = sceIoClose(stream->fd);
	stream->fd = -1;
	stream->fh = -1;
	if (stream != &_Stdin && stream != &_Stdout && stream != &_Stderr) {
		sceKernelDeleteLwMutex(&stream->lock);
		stream->inUse = 0;
	}
	return res < 0 ? WP_EOF : 0;
}

int fflush(WpFile *stream)
{
	(void)stream;
	return 0;
}

size_t fread(void *ptr, size_t size, size_t nmemb, WpFile *stream)
{
	if (!ptr || !stream || size == 0 || nmemb == 0)
		return 0;
	size_t total = size * nmemb;
	uint8_t *dst = (uint8_t *)ptr;
	size_t got = 0;
	if (stream->ungetChar != WP_EOF && total > 0) {
		dst[0] = (uint8_t)stream->ungetChar;
		stream->ungetChar = WP_EOF;
		got = 1;
	}
	while (got < total) {
		int64_t n = stream->isFios
			? sceFiosFHReadSync(NULL, stream->fh, dst + got, (int64_t)(total - got))
			: (int64_t)sceIoRead(stream->fd, dst + got, (SceSize)(total - got));
		if (n < 0) {
			stream->errFlag = 1;
			break;
		}
		if (n == 0) {
			stream->eofFlag = 1;
			break;
		}
		got += (size_t)n;
	}
	return got / size;
}

size_t fwrite(const void *ptr, size_t size, size_t nmemb, WpFile *stream)
{
	if (!ptr || !stream || size == 0 || nmemb == 0)
		return 0;
	size_t total = size * nmemb;
	int64_t n = stream->isFios
		? sceFiosFHWriteSync(NULL, stream->fh, ptr, (int64_t)total)
		: (int64_t)sceIoWrite(stream->fd, ptr, (SceSize)total);
	if (n < 0) {
		stream->errFlag = 1;
		return 0;
	}
	return (size_t)n / size;
}

int fseek(WpFile *stream, long offset, int whence)
{
	if (!stream || !stream->isFios)
		return -1;
	stream->ungetChar = WP_EOF;
	stream->eofFlag = 0;
	int64_t res = sceFiosFHSeek(stream->fh, (int64_t)offset, whence);
	return res < 0 ? -1 : 0;
}

long ftell(WpFile *stream)
{
	if (!stream || !stream->isFios)
		return -1L;
	int64_t pos = sceFiosFHSeek(stream->fh, 0, 1);
	if (pos < 0)
		return -1L;
	if (stream->ungetChar != WP_EOF && pos > 0)
		--pos;
	return (long)pos;
}

void rewind(WpFile *stream)
{
	if (!stream) return;
	fseek(stream, 0L, 0);
	stream->errFlag = 0;
}

int fgetpos(WpFile *stream, int64_t *pos)
{
	if (!stream || !pos) return -1;
	long cur = ftell(stream);
	if (cur < 0) return -1;
	*pos = cur;
	return 0;
}

int fsetpos(WpFile *stream, const int64_t *pos)
{
	if (!stream || !pos) return -1;
	return fseek(stream, (long)(*pos), 0);
}

int feof(WpFile *stream) { return stream ? stream->eofFlag : 0; }
int ferror(WpFile *stream) { return stream ? stream->errFlag : 0; }
void clearerr(WpFile *stream) { if (stream) { stream->eofFlag = 0; stream->errFlag = 0; } }
int fileno(WpFile *stream) { return stream ? stream->fd : -1; }
int setvbuf(WpFile *stream, char *buf, int mode, size_t size) { (void)stream; (void)buf; (void)mode; (void)size; return 0; }
void setbuf(WpFile *stream, char *buf) { setvbuf(stream, buf, buf ? 0 : 2, 1024); }
int fwide(WpFile *stream, int mode) {
	if (!stream) return 0;
	if (stream->orientation == 0 && mode != 0)
		stream->orientation = mode > 0 ? 1 : -1;
	return stream->orientation;
}

int fgetc(WpFile *stream)
{
	uint8_t ch = 0;
	if (fread(&ch, 1, 1, stream) != 1)
		return WP_EOF;
	return (int)ch;
}

int getc(WpFile *stream) { return fgetc(stream); }
int getchar(void) { return fgetc(&_Stdin); }

int ungetc(int c, WpFile *stream)
{
	if (!stream || c == WP_EOF)
		return WP_EOF;
	stream->ungetChar = (unsigned char)c;
	stream->eofFlag = 0;
	return (unsigned char)c;
}

char *fgets(char *s, int size, WpFile *stream)
{
	if (!s || size <= 0 || !stream)
		return NULL;
	int i = 0;
	while (i + 1 < size) {
		int ch = fgetc(stream);
		if (ch == WP_EOF) {
			if (i == 0) return NULL;
			break;
		}
		s[i++] = (char)ch;
		if (ch == '\n')
			break;
	}
	s[i] = '\0';
	return s;
}

char *gets(char *s)
{
	if (!s) return NULL;
	int i = 0;
	for (;;) {
		int ch = getchar();
		if (ch == WP_EOF) {
			if (i == 0) return NULL;
			break;
		}
		if (ch == '\n') break;
		s[i++] = (char)ch;
	}
	s[i] = '\0';
	return s;
}

int fputc(int c, WpFile *stream)
{
	uint8_t ch = (uint8_t)c;
	if (fwrite(&ch, 1, 1, stream) != 1)
		return WP_EOF;
	return (int)ch;
}

int putc(int c, WpFile *stream) { return fputc(c, stream); }
int putchar(int c) { return fputc(c, &_Stdout); }

int fputs(const char *s, WpFile *stream)
{
	if (!s || !stream) return WP_EOF;
	size_t len = strlen(s);
	return fwrite(s, 1, len, stream) == len ? 0 : WP_EOF;
}

int puts(const char *s)
{
	if (fputs(s, &_Stdout) == WP_EOF) return WP_EOF;
	return fputc('\n', &_Stdout) == WP_EOF ? WP_EOF : 0;
}

wp_wint_t fgetwc(WpFile *stream) { int c = fgetc(stream); return c == WP_EOF ? WP_EOF : (wp_wint_t)c; }
wp_wint_t getwc(WpFile *stream) { return fgetwc(stream); }
wp_wint_t getwchar(void) { return fgetwc(&_Stdin); }
wp_wint_t ungetwc(wp_wint_t wc, WpFile *stream) { return ungetc((int)wc, stream); }
wp_wint_t fputwc(wp_wchar_t wc, WpFile *stream) { return fputc((int)(wc & 0xFF), stream); }
wp_wint_t putwc(wp_wchar_t wc, WpFile *stream) { return fputwc(wc, stream); }
wp_wint_t putwchar(wp_wchar_t wc) { return fputwc(wc, &_Stdout); }

wp_wchar_t *fgetws(wp_wchar_t *ws, int n, WpFile *stream)
{
	if (!ws || n <= 0 || !stream) return NULL;
	int i = 0;
	while (i + 1 < n) {
		wp_wint_t wc = fgetwc(stream);
		if (wc == WP_EOF) { if (i == 0) return NULL; break; }
		ws[i++] = (wp_wchar_t)wc;
		if (wc == '\n') break;
	}
	ws[i] = 0;
	return ws;
}

int fputws(const wp_wchar_t *ws, WpFile *stream)
{
	if (!ws || !stream) return WP_EOF;
	while (*ws) {
		if (fputwc(*ws++, stream) == WP_EOF) return WP_EOF;
	}
	return 0;
}

void perror(const char *s)
{
	if (s && *s) {
		fputs(s, &_Stderr);
		fputs(": ", &_Stderr);
	}
	fputs("error\n", &_Stderr);
}

int remove(const char *path) { return sceFiosDeleteSync(NULL, path) < 0 ? -1 : 0; }
int rename(const char *oldPath, const char *newPath) { return sceFiosRenameSync(NULL, oldPath, newPath) < 0 ? -1 : 0; }

/* Lightweight C99 printf formatter */
typedef struct WpOutBuf {
	char *buf;
	size_t cap;
	size_t len;
} WpOutBuf;

static void outPutChar(WpOutBuf *ob, char ch)
{
	if (ob->buf && ob->len + 1 < ob->cap)
		ob->buf[ob->len] = ch;
	++ob->len;
}

static void outPutStr(WpOutBuf *ob, const char *s, int width, int leftAlign, char padChar, int precision)
{
	size_t slen = strlen(s);
	if (precision >= 0 && (size_t)precision < slen)
		slen = (size_t)precision;
	int pad = width > (int)slen ? width - (int)slen : 0;
	if (!leftAlign) {
		while (pad-- > 0) outPutChar(ob, padChar);
	}
	for (size_t i = 0; i < slen; ++i)
		outPutChar(ob, s[i]);
	if (leftAlign) {
		while (pad-- > 0) outPutChar(ob, ' ');
	}
}

static void formatUnsigned(WpOutBuf *ob, unsigned long long val, int base, int upper, int neg,
	int width, int leftAlign, int zeroPad, int precision)
{
	const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
	char tmp[64];
	int pos = 0;
	if (val == 0ULL) {
		tmp[pos++] = '0';
	} else {
		while (val > 0ULL && pos < 60) {
			tmp[pos++] = digits[val % (unsigned long long)base];
			val /= (unsigned long long)base;
		}
	}
	while (pos < precision && pos < 60)
		tmp[pos++] = '0';
	if (neg)
		tmp[pos++] = '-';
	int pad = width > pos ? width - pos : 0;
	if (!leftAlign) {
		char pc = (zeroPad && precision < 0) ? '0' : ' ';
		if (pc == '0' && neg) {
			outPutChar(ob, '-');
			--pos;
		}
		while (pad-- > 0) outPutChar(ob, pc);
	}
	while (pos > 0) outPutChar(ob, tmp[--pos]);
	if (leftAlign) {
		while (pad-- > 0) outPutChar(ob, ' ');
	}
}

static void formatFloat(WpOutBuf *ob, double val, int precision, int width, int leftAlign, int zeroPad)
{
	if (precision < 0) precision = 6;
	int neg = 0;
	if (val < 0.0) { neg = 1; val = -val; }
	unsigned long long whole = (unsigned long long)val;
	double frac = val - (double)whole;
	char buf[96];
	WpOutBuf local = { buf, sizeof(buf), 0 };
	formatUnsigned(&local, whole, 10, 0, neg, 0, 0, 0, -1);
	if (precision > 0) {
		outPutChar(&local, '.');
		for (int i = 0; i < precision && i < 12; ++i) {
			frac *= 10.0;
			int digit = (int)frac;
			if (digit < 0) digit = 0;
			if (digit > 9) digit = 9;
			outPutChar(&local, (char)('0' + digit));
			frac -= (double)digit;
		}
	}
	buf[local.len < sizeof(buf) ? local.len : sizeof(buf) - 1] = '\0';
	outPutStr(ob, buf, width, leftAlign, zeroPad ? '0' : ' ', -1);
}

int vsnprintf(char *str, size_t size, const char *fmt, va_list ap)
{
	WpOutBuf ob = { str, size, 0 };
	if (!fmt) return 0;

	for (const char *p = fmt; *p; ++p) {
		if (*p != '%') {
			outPutChar(&ob, *p);
			continue;
		}
		++p;
		int leftAlign = 0, zeroPad = 0, width = 0, precision = -1, longCount = 0;
		for (;;) {
			if (*p == '-') { leftAlign = 1; ++p; }
			else if (*p == '0') { zeroPad = 1; ++p; }
			else if (*p == '+' || *p == ' ' || *p == '#') { ++p; }
			else break;
		}
		if (*p == '*') { width = va_arg(ap, int); ++p; }
		else while (isdigit((unsigned char)*p)) { width = width * 10 + (*p++ - '0'); }
		if (*p == '.') {
			++p;
			precision = 0;
			if (*p == '*') { precision = va_arg(ap, int); ++p; }
			else while (isdigit((unsigned char)*p)) { precision = precision * 10 + (*p++ - '0'); }
		}
		while (*p == 'l' || *p == 'h' || *p == 'z' || *p == 'j') {
			if (*p == 'l') ++longCount;
			++p;
		}
		switch (*p) {
		case '%': outPutChar(&ob, '%'); break;
		case 'c': outPutChar(&ob, (char)va_arg(ap, int)); break;
		case 's': {
			const char *s = va_arg(ap, const char *);
			outPutStr(&ob, s ? s : "(null)", width, leftAlign, ' ', precision);
			break;
		}
		case 'd':
		case 'i': {
			long long v = (longCount >= 2) ? va_arg(ap, long long) : (long long)va_arg(ap, int);
			unsigned long long uv = v < 0 ? (unsigned long long)(-v) : (unsigned long long)v;
			formatUnsigned(&ob, uv, 10, 0, v < 0, width, leftAlign, zeroPad, precision);
			break;
		}
		case 'u': {
			unsigned long long uv = (longCount >= 2) ? va_arg(ap, unsigned long long) : (unsigned long long)va_arg(ap, unsigned int);
			formatUnsigned(&ob, uv, 10, 0, 0, width, leftAlign, zeroPad, precision);
			break;
		}
		case 'x':
		case 'X': {
			unsigned long long uv = (longCount >= 2) ? va_arg(ap, unsigned long long) : (unsigned long long)va_arg(ap, unsigned int);
			formatUnsigned(&ob, uv, 16, *p == 'X', 0, width, leftAlign, zeroPad, precision);
			break;
		}
		case 'o': {
			unsigned long long uv = (longCount >= 2) ? va_arg(ap, unsigned long long) : (unsigned long long)va_arg(ap, unsigned int);
			formatUnsigned(&ob, uv, 8, 0, 0, width, leftAlign, zeroPad, precision);
			break;
		}
		case 'p': {
			uintptr_t pv = (uintptr_t)va_arg(ap, void *);
			outPutChar(&ob, '0');
			outPutChar(&ob, 'x');
			formatUnsigned(&ob, (unsigned long long)pv, 16, 0, 0, width, leftAlign, 1, -1);
			break;
		}
		case 'f':
		case 'F':
		case 'g':
		case 'G':
		case 'e':
		case 'E': {
			double dv = va_arg(ap, double);
			formatFloat(&ob, dv, precision, width, leftAlign, zeroPad);
			break;
		}
		default:
			if (*p) outPutChar(&ob, *p);
			break;
		}
	}
	if (str && size > 0)
		str[ob.len < size ? ob.len : size - 1] = '\0';
	return (int)ob.len;
}

int snprintf(char *str, size_t size, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int ret = vsnprintf(str, size, fmt, ap);
	va_end(ap);
	return ret;
}

int vsprintf(char *str, const char *fmt, va_list ap) { return vsnprintf(str, 0x7FFFFFFFU, fmt, ap); }

int sprintf(char *str, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int ret = vsprintf(str, fmt, ap);
	va_end(ap);
	return ret;
}

int vfprintf(WpFile *stream, const char *fmt, va_list ap)
{
	char stackBuf[1024];
	int len = vsnprintf(stackBuf, sizeof(stackBuf), fmt, ap);
	if (len > 0 && stream)
		fwrite(stackBuf, 1, (size_t)(len < (int)sizeof(stackBuf) ? len : (int)sizeof(stackBuf) - 1), stream);
	return len;
}

int fprintf(WpFile *stream, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int ret = vfprintf(stream, fmt, ap);
	va_end(ap);
	return ret;
}

int vprintf(const char *fmt, va_list ap) { return vfprintf(&_Stdout, fmt, ap); }

int printf(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int ret = vprintf(fmt, ap);
	va_end(ap);
	return ret;
}

/* Narrow scanf */
int vsscanf(const char *str, const char *fmt, va_list ap)
{
	if (!str || !fmt) return WP_EOF;
	const char *s = str;
	int matched = 0;
	for (const char *f = fmt; *f; ++f) {
		if (isspace((unsigned char)*f)) {
			while (isspace((unsigned char)*s)) ++s;
			continue;
		}
		if (*f != '%') {
			if (*s != *f) break;
			++s;
			continue;
		}
		++f;
		int suppress = 0, longCount = 0;
		if (*f == '*') { suppress = 1; ++f; }
		while (isdigit((unsigned char)*f)) ++f;
		while (*f == 'l' || *f == 'h') { if (*f == 'l') ++longCount; ++f; }
		if (*f == 'd' || *f == 'i') {
			while (isspace((unsigned char)*s)) ++s;
			char *end = NULL;
			long long v = strtoll(s, &end, *f == 'd' ? 10 : 0);
			if (end == s) break;
			s = end;
			if (!suppress) {
				if (longCount >= 2) *va_arg(ap, long long *) = v;
				else *va_arg(ap, int *) = (int)v;
				++matched;
			}
		} else if (*f == 'u' || *f == 'x' || *f == 'X') {
			while (isspace((unsigned char)*s)) ++s;
			char *end = NULL;
			unsigned long long v = strtoull(s, &end, (*f == 'u') ? 10 : 16);
			if (end == s) break;
			s = end;
			if (!suppress) {
				if (longCount >= 2) *va_arg(ap, unsigned long long *) = v;
				else *va_arg(ap, unsigned int *) = (unsigned int)v;
				++matched;
			}
		} else if (*f == 'f' || *f == 'g' || *f == 'e') {
			while (isspace((unsigned char)*s)) ++s;
			char *end = NULL;
			double v = strtod(s, &end);
			if (end == s) break;
			s = end;
			if (!suppress) {
				if (longCount >= 1) *va_arg(ap, double *) = v;
				else *va_arg(ap, float *) = (float)v;
				++matched;
			}
		} else if (*f == 's') {
			while (isspace((unsigned char)*s)) ++s;
			if (!*s) break;
			char *dst = suppress ? NULL : va_arg(ap, char *);
			while (*s && !isspace((unsigned char)*s)) {
				if (dst) *dst++ = *s;
				++s;
			}
			if (dst) { *dst = '\0'; ++matched; }
		} else if (*f == 'c') {
			if (!*s) break;
			if (!suppress) { *va_arg(ap, char *) = *s; ++matched; }
			++s;
		}
	}
	return matched;
}

int sscanf(const char *str, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int ret = vsscanf(str, fmt, ap);
	va_end(ap);
	return ret;
}

int vfscanf(WpFile *stream, const char *fmt, va_list ap)
{
	char line[512];
	if (!fgets(line, sizeof(line), stream))
		return WP_EOF;
	return vsscanf(line, fmt, ap);
}

int fscanf(WpFile *stream, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int ret = vfscanf(stream, fmt, ap);
	va_end(ap);
	return ret;
}

int vscanf(const char *fmt, va_list ap) { return vfscanf(&_Stdin, fmt, ap); }

int scanf(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int ret = vscanf(fmt, ap);
	va_end(ap);
	return ret;
}

/* Wide printf/scanf wrappers */
int vswprintf(wp_wchar_t *ws, size_t len, const wp_wchar_t *fmt, va_list ap)
{
	char nfmt[256];
	size_t i = 0;
	for (; i + 1 < sizeof(nfmt) && fmt[i]; ++i)
		nfmt[i] = (char)(fmt[i] & 0xFF);
	nfmt[i] = '\0';
	char out[512];
	int n = vsnprintf(out, sizeof(out), nfmt, ap);
	if (ws && len > 0) {
		size_t copy = (n > 0 && (size_t)n < len - 1) ? (size_t)n : (len - 1);
		for (size_t k = 0; k < copy; ++k) ws[k] = (wp_wchar_t)(unsigned char)out[k];
		ws[copy] = 0;
	}
	return n;
}

int swprintf(wp_wchar_t *ws, size_t len, const wp_wchar_t *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int ret = vswprintf(ws, len, fmt, ap);
	va_end(ap);
	return ret;
}

int vfwprintf(WpFile *stream, const wp_wchar_t *fmt, va_list ap)
{
	wp_wchar_t buf[512];
	int n = vswprintf(buf, 512, fmt, ap);
	if (n > 0 && stream) fputws(buf, stream);
	return n;
}

int fwprintf(WpFile *stream, const wp_wchar_t *fmt, ...)
{
	va_list ap; va_start(ap, fmt); int ret = vfwprintf(stream, fmt, ap); va_end(ap); return ret;
}

int vwprintf(const wp_wchar_t *fmt, va_list ap) { return vfwprintf(&_Stdout, fmt, ap); }
int wprintf(const wp_wchar_t *fmt, ...) { va_list ap; va_start(ap, fmt); int ret = vwprintf(fmt, ap); va_end(ap); return ret; }

int vswscanf(const wp_wchar_t *ws, const wp_wchar_t *fmt, va_list ap)
{
	char nstr[512], nfmt[256];
	size_t i = 0; for (; i + 1 < sizeof(nstr) && ws[i]; ++i) nstr[i] = (char)(ws[i] & 0xFF); nstr[i] = '\0';
	i = 0; for (; i + 1 < sizeof(nfmt) && fmt[i]; ++i) nfmt[i] = (char)(fmt[i] & 0xFF); nfmt[i] = '\0';
	return vsscanf(nstr, nfmt, ap);
}

int swscanf(const wp_wchar_t *ws, const wp_wchar_t *fmt, ...)
{
	va_list ap; va_start(ap, fmt); int ret = vswscanf(ws, fmt, ap); va_end(ap); return ret;
}

int vfwscanf(WpFile *stream, const wp_wchar_t *fmt, va_list ap)
{
	wp_wchar_t line[512];
	if (!fgetws(line, 512, stream)) return WP_EOF;
	return vswscanf(line, fmt, ap);
}

int fwscanf(WpFile *stream, const wp_wchar_t *fmt, ...)
{
	va_list ap; va_start(ap, fmt); int ret = vfwscanf(stream, fmt, ap); va_end(ap); return ret;
}

int vwscanf(const wp_wchar_t *fmt, va_list ap) { return vfwscanf(&_Stdin, fmt, ap); }
int wscanf(const wp_wchar_t *fmt, ...) { va_list ap; va_start(ap, fmt); int ret = vwscanf(fmt, ap); va_end(ap); return ret; }

/* Time functions */
typedef int64_t wp_time_t;
typedef uint32_t wp_clock_t;

struct wp_tm {
	int tm_sec;
	int tm_min;
	int tm_hour;
	int tm_mday;
	int tm_mon;
	int tm_year;
	int tm_wday;
	int tm_yday;
	int tm_isdst;
};

static struct wp_tm sStaticTm;
static char sAsctimeBuf[32];

wp_clock_t clock(void)
{
	return (wp_clock_t)sceKernelLibcClock();
}

wp_time_t time(wp_time_t *timer)
{
	int64_t now = sceKernelLibcTime(NULL);
	if (timer) *timer = (wp_time_t)now;
	return (wp_time_t)now;
}

double difftime(wp_time_t tEnd, wp_time_t tBeg)
{
	return (double)(tEnd - tBeg);
}

struct wp_tm *gmtime(const wp_time_t *timer)
{
	wp_time_t secs = timer ? *timer : 0;
	memset(&sStaticTm, 0, sizeof(sStaticTm));
	sStaticTm.tm_sec = (int)(secs % 60);
	sStaticTm.tm_min = (int)((secs / 60) % 60);
	sStaticTm.tm_hour = (int)((secs / 3600) % 24);
	sStaticTm.tm_mday = 1 + (int)((secs / 86400) % 28);
	sStaticTm.tm_mon = 0;
	sStaticTm.tm_year = 70;
	return &sStaticTm;
}

struct wp_tm *localtime(const wp_time_t *timer) { return gmtime(timer); }

wp_time_t mktime(struct wp_tm *tm)
{
	if (!tm) return -1;
	return (wp_time_t)tm->tm_sec + (wp_time_t)tm->tm_min * 60 + (wp_time_t)tm->tm_hour * 3600;
}

char *asctime(const struct wp_tm *tm)
{
	if (!tm) return NULL;
	snprintf(sAsctimeBuf, sizeof(sAsctimeBuf), "Thu Jan %2d %02d:%02d:%02d %04d\n",
		tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec, tm->tm_year + 1900);
	return sAsctimeBuf;
}

char *ctime(const wp_time_t *timer) { return asctime(localtime(timer)); }

size_t strftime(char *s, size_t maxSize, const char *fmt, const struct wp_tm *tm)
{
	(void)fmt;
	if (!s || maxSize == 0 || !tm) return 0;
	int n = snprintf(s, maxSize, "%04d-%02d-%02d %02d:%02d:%02d",
		tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec);
	return n > 0 ? (size_t)n : 0;
}

size_t wcsftime(wp_wchar_t *ws, size_t maxSize, const wp_wchar_t *fmt, const struct wp_tm *tm)
{
	(void)fmt;
	char tmp[64];
	size_t n = strftime(tmp, sizeof(tmp), "", tm);
	if (!ws || maxSize == 0) return 0;
	size_t copy = n < maxSize - 1 ? n : maxSize - 1;
	for (size_t i = 0; i < copy; ++i) ws[i] = (wp_wchar_t)(unsigned char)tmp[i];
	ws[copy] = 0;
	return copy;
}
