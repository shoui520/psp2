#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

extern char *sndxStrCopyN(char *dst, int dstSize, const char *src);
extern char *sndxStrCatN(char *dst, unsigned int dstSize, const char *src);
extern int sndxSnprintf(char *dst, unsigned int dstSize, const char *fmt, ...);
extern int sndxVsnprintfCat(char *dst, unsigned int dstSize, const char *fmt, va_list args);
extern int sndxSnprintfCat(char *dst, unsigned int dstSize, const char *fmt, ...);

static void sndxDefaultLogPrint(int channel, int err, const char *msg)
{
	(void)channel;
	(void)err;
	printf("%s", msg);
}

static void (*s_sndxLogHandler)(int channel, int err, const char *msg) = sndxDefaultLogPrint;
static void (*s_sndxLogCallbacks[16])(int level, const char *msg);
static void (*s_sndxTraceCallbacks[16])(int level, const char *msg);

extern unsigned int g_sndxApiFlags;

static const char s_emptyLogStr[] = "";

int sndxLogOutput(int channel, int level, int err, const char *file, int line, const char *fmt,
		  va_list args)
{
	char buf[256];
	void (*handler)(int, int, const char *) = s_sndxLogHandler;
	void (*callback)(int, const char *) = s_sndxLogCallbacks[channel];
	const unsigned int *flags = &g_sndxApiFlags;

	if (handler == NULL && callback == NULL)
		return 0;

	sndxStrCopyN(buf, sizeof(buf), s_emptyLogStr);
	if (file != NULL) {
		const char *prefix;
		const char *base = file;
		const char *p = file;

		if ((level & 1) != 0)
			prefix = "*** %s(%d): $%x: ";
		else if ((level & 2) != 0)
			prefix = "!!! %s(%d): $%x: ";
		else
			prefix = "%s(%d): $%x: ";

		while (*p != '\0') {
			if (*p == '/' || *p == '\\')
				base = p + 1;
			p++;
		}
		sndxSnprintfCat(buf, sizeof(buf), prefix, base, line, err);
	}

	sndxVsnprintfCat(buf, sizeof(buf), fmt, args);
	if ((flags[channel] & (unsigned int)level) != 0 && handler != NULL)
		handler(channel, err, buf);
	if (callback != NULL)
		callback(level, buf);
	return err;
}

int sndxLogPrintf(int channel, int level, int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;
	int ret;

	va_start(args, fmt);
	ret = sndxLogOutput(channel, level, err, file, line, fmt, args);
	va_end(args);
	return ret;
}

int wpSndxLog(int channel, const char *func, const char *fmt, int lr, int result, void *argsPtr)
{
	char buf[256];
	void (*handler)(int, int, const char *) = s_sndxLogHandler;
	void (*callback)(int, const char *) = s_sndxTraceCallbacks[channel];
	const unsigned int *flags = &g_sndxApiFlags;
	const uint8_t *args = (const uint8_t *)argsPtr;
	const char *p = fmt;

	if (handler == NULL && callback == NULL)
		return 0;

	sndxSnprintf(buf, sizeof(buf), "$%p:$%x=%s ", (const void *)(uintptr_t)lr, result, func);
	while (*p != '\0') {
		while (*p == ' ')
			p++;
		while (*p == '&')
			p++;
		switch (*p) {
		case 'B': {
			unsigned char v = *args;
			args += 4;
			sndxStrCatN(buf, sizeof(buf), v != 0 ? "true " : "false ");
			p++;
			break;
		}
		case 'F': {
			int bits = 0;
			double val;
			p++;
			while (*p >= '0' && *p <= '9') {
				bits = bits * 10 + (*p - '0');
				p++;
			}
			if (bits == 64) {
				args += ((uintptr_t)args & 7u);
				val = *(const double *)args;
				args += 8;
			} else {
				val = (double)*(const float *)args;
				args += 4;
			}
			sndxSnprintfCat(buf, sizeof(buf), "%f ", val);
			break;
		}
		case 'H':
		case 'P':
		case 'R':
		case 'S': {
			unsigned int v = *(const unsigned int *)args;
			args += 4;
			sndxSnprintfCat(buf, sizeof(buf), "$%x ", v);
			p++;
			break;
		}
		case 'I': {
			int bits = 0;
			int v;
			p++;
			while (*p >= '0' && *p <= '9') {
				bits = bits * 10 + (*p - '0');
				p++;
			}
			if (bits == 64) {
				long long int64Arg;
				args += ((uintptr_t)args & 7u);
				int64Arg = *(const long long *)args;
				args += 8;
				sndxSnprintfCat(buf, sizeof(buf), "%d ", (int)int64Arg);
			} else if (bits == 16) {
				v = (int)*(const unsigned short *)args;
				args += 4;
				sndxSnprintfCat(buf, sizeof(buf), "%d ", v);
			} else if (bits == 8) {
				v = (int)*(const unsigned char *)args;
				args += 4;
				sndxSnprintfCat(buf, sizeof(buf), "%d ", v);
			} else {
				v = *(const int *)args;
				args += 4;
				sndxSnprintfCat(buf, sizeof(buf), "%d ", v);
			}
			break;
		}
		case 'M': {
			int count = 0;
			const unsigned char *mem;
			p++;
			while (*p >= '0' && *p <= '9') {
				count = count * 10 + (*p - '0');
				p++;
			}
			mem = *(const unsigned char *const *)args;
			args += 4;
			if (mem == NULL) {
				sndxStrCatN(buf, sizeof(buf), "NULL ");
			} else {
				sndxStrCatN(buf, sizeof(buf), "$");
				while (count-- > 0)
					sndxSnprintfCat(buf, sizeof(buf), "%02X", *mem++);
				sndxStrCatN(buf, sizeof(buf), " ");
			}
			break;
		}
		case 'T': {
			const char *s = *(const char *const *)args;
			args += 4;
			if (s != NULL)
				sndxSnprintfCat(buf, sizeof(buf), "\"%s\" ", s);
			else
				sndxStrCatN(buf, sizeof(buf), "NULL ");
			p++;
			break;
		}
		case 'U': {
			int bits = 0;
			int v;
			p++;
			while (*p >= '0' && *p <= '9') {
				bits = bits * 10 + (*p - '0');
				p++;
			}
			if (bits == 64) {
				long long int64Arg;
				args += ((uintptr_t)args & 7u);
				int64Arg = *(const long long *)args;
				args += 8;
				sndxSnprintfCat(buf, sizeof(buf), "%d ", (int)int64Arg);
			} else if (bits == 16) {
				v = (int)*(const short *)args;
				args += 4;
				sndxSnprintfCat(buf, sizeof(buf), "%d ", v);
			} else if (bits == 8) {
				v = (int)*(const signed char *)args;
				args += 4;
				sndxSnprintfCat(buf, sizeof(buf), "%d ", v);
			} else {
				v = *(const int *)args;
				args += 4;
				sndxSnprintfCat(buf, sizeof(buf), "%d ", v);
			}
			break;
		}
		case 'X': {
			int bits = 0;
			int v;
			p++;
			while (*p >= '0' && *p <= '9') {
				bits = bits * 10 + (*p - '0');
				p++;
			}
			if (bits == 64) {
				long long int64Arg;
				args += ((uintptr_t)args & 7u);
				int64Arg = *(const long long *)args;
				args += 8;
				sndxSnprintfCat(buf, sizeof(buf), "$%x ", (int)int64Arg);
			} else if (bits == 16) {
				v = (int)*(const short *)args;
				args += 4;
				sndxSnprintfCat(buf, sizeof(buf), "$%x ", v);
			} else if (bits == 8) {
				v = (int)*(const signed char *)args;
				args += 4;
				sndxSnprintfCat(buf, sizeof(buf), "$%x ", v);
			} else {
				v = *(const int *)args;
				args += 4;
				sndxSnprintfCat(buf, sizeof(buf), "$%x ", v);
			}
			break;
		}
		default:
			return -8;
		}
	}

	sndxStrCatN(buf, sizeof(buf), "\n");
	if ((flags[channel] & 8u) != 0 && handler != NULL)
		handler(channel, result, buf);
	if (callback != NULL)
		callback(8, buf);
	return 0;
}
