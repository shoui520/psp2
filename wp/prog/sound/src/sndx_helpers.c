#include "sndx_helpers.h"

#include <stdarg.h>
#include <stdlib.h>

extern void sndxMemZero(void *dst, unsigned int size);
extern int sndxAtoi(const char *str);
extern void sndxLogOutput(int level, int kind, int err, const char *file, int line, const char *fmt,
			  va_list args);

extern unsigned int g_sndxApiFlags;
extern int g_sndxLogErrState;

static const char *s_emptyParamStr = "";

static int sndxLogLocal(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(0, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

static int sndxIsDelim(char ch)
{
	return ch == ' ' || ch == '\t' || ch == ';' || ch == ',' || ch == '\r' || ch == '\n';
}

static void sndxCopyStrN(char *dst, const char *src, int size)
{
	int remain;

	if (dst != NULL && size != 0)
		dst[size - 1] = '\0';
	remain = size - 1;
	while (*src != '\0') {
		if (remain == 0)
			return;
		*dst++ = *src++;
		remain--;
	}
	if (remain != 0)
		*dst = '\0';
}

static const SndxParamNode *sndxFindParam(const SndxParamList *list, const char *name)
{
	SndxParamNode *node;

	if (list == NULL)
		return NULL;
	for (node = list->m_head; node != NULL; node = node->m_next) {
		const char *a = node->m_name;
		const char *b = name;
		while (*a != '\0' && *b != '\0' && *a == *b) {
			a++;
			b++;
		}
		if (*a == *b) {
			node->m_refCount++;
			return node;
		}
	}
	return NULL;
}

static const char *sndxScanToken(const char *src, char *out, unsigned int outSize,
				 unsigned int *outLen)
{
	unsigned int len = 0;

	while (*src != '\0' && sndxIsDelim(*src))
		src++;

	switch (*src) {
	case '=':
		len = 1;
		if (outSize > 1)
			*out = '=';
		src++;
		break;
	case '\'':
		src++;
		while (*src != '\0' && *src != '\'') {
			if (++len < outSize)
				out[len - 1] = *src;
			src++;
		}
		if (*src == '\'')
			src++;
		break;
	case '"':
		src++;
		while (*src != '\0' && *src != '"') {
			if (++len < outSize)
				out[len - 1] = *src;
			src++;
		}
		if (*src == '"')
			src++;
		break;
	default:
		if ((*src >= '0' && *src <= '9') || *src == '+' || *src == '-') {
			if (*src == '+' || *src == '-') {
				len = 1;
				if (outSize > 1)
					*out = *src;
				src++;
			}
			while (*src != '\0' && *src >= '0' && *src <= '9') {
				if (++len < outSize)
					out[len - 1] = *src;
				src++;
			}
			if (*src == '.') {
				if (len + 1 < outSize)
					out[len] = '.';
				len++;
				src++;
			}
			while (*src != '\0' && *src >= '0' && *src <= '9') {
				if (++len < outSize)
					out[len - 1] = *src;
				src++;
			}
		} else {
			while (*src != '\0' && !sndxIsDelim(*src) && *src != '=') {
				if (++len < outSize)
					out[len - 1] = *src;
				src++;
			}
		}
		break;
	}

	while (*src != '\0' && sndxIsDelim(*src))
		src++;

	if (out != NULL && outSize != 0)
		out[outSize - 1] = '\0';
	if (outLen != NULL)
		*outLen = len + 1;
	return src;
}

SndxArena *sndxArenaInit(SndxArena *arena, void *buffer)
{
	if (arena != NULL) {
		arena->m_base = (uint8_t *)buffer;
		arena->m_cursor = (uint8_t *)buffer;
		arena->m_used = 0;
		arena->m_maxAlign = 0;
	}
	return arena;
}

__attribute__((noinline)) void *sndxArenaAllocAligned(SndxArena *arena, unsigned int size,
						      unsigned int align, unsigned char zero)
{
	unsigned int mask;
	unsigned int alignedUsed;
	uint8_t *result;

	if (arena == NULL)
		return NULL;

	if (align != 0) {
		mask = (unsigned int)(-(int)align);
		if (align != (align & mask))
			return NULL;
	} else {
		align = 8;
		mask = (unsigned int)-8;
	}

	alignedUsed = (arena->m_used + align - 1) & mask;
	if (arena->m_cursor != NULL) {
		uintptr_t ptr = ((uintptr_t)arena->m_cursor + align - 1) & mask;
		result = (uint8_t *)ptr;
		arena->m_cursor = result + size;
		if (zero != 0)
			sndxMemZero(result, size);
	} else {
		result = NULL;
	}

	arena->m_used = alignedUsed + size;
	if (arena->m_maxAlign < align)
		arena->m_maxAlign = align;
	return result;
}

void *sndxArenaAlloc(SndxArena *arena, unsigned int size, unsigned char zero)
{
	return sndxArenaAllocAligned(arena, size, 0, zero);
}

char *sndxArenaStrdup(SndxArena *arena, const char *str)
{
	unsigned int size;
	char *dst;

	if (arena == NULL)
		return NULL;
	if (str != NULL) {
		const char *p = str;
		unsigned int len = 0;
		while (*p != '\0') {
			len++;
			p++;
		}
		size = len + 1;
	} else {
		size = 1;
	}

	dst = (char *)sndxArenaAllocAligned(arena, size, 1u, 0);
	if (dst != NULL)
		sndxCopyStrN(dst, str, (int)size);
	return dst;
}

void *sndxArenaBase(const SndxArena *arena)
{
	if (arena != NULL)
		return arena->m_base;
	return NULL;
}

unsigned int sndxArenaAlignedDiff(const SndxArena *arena, unsigned int base)
{
	if (arena == NULL && arena->m_cursor == NULL)
		return 0;
	return (((unsigned int)(uintptr_t)arena->m_cursor + 3u) & ~3u) - base;
}

unsigned int sndxArenaTotalSize(const SndxArena *arena)
{
	if (arena != NULL)
		return arena->m_used + arena->m_maxAlign;
	return 0;
}

int sndxParseParams(SndxArena *arena, const char *text, SndxParamList **outList)
{
	SndxParamList *list;
	const char *p;

	list = (SndxParamList *)sndxArenaAllocAligned(arena, sizeof(SndxParamList), 0, 0);
	if (list != NULL)
		list->m_head = NULL;

	p = (text != NULL) ? text : s_emptyParamStr;
	while (*p != '\0' && sndxIsDelim(*p))
		p++;

	while (*p != '\0') {
		unsigned int tokenSize = 0;
		char *nameBuf;
		char *nameStr;
		char *valBuf;
		char *valStr;
		SndxParamNode *node;

		sndxScanToken(p, NULL, 0, &tokenSize);
		nameBuf = (char *)alloca((tokenSize + 7u) & ~7u);
		p = sndxScanToken(p, nameBuf, tokenSize, NULL);
		nameStr = sndxArenaStrdup(arena, nameBuf);

		if (*p != '=')
			return -8;
		p++;

		sndxScanToken(p, NULL, 0, &tokenSize);
		valBuf = (char *)alloca((tokenSize + 7u) & ~7u);
		p = sndxScanToken(p, valBuf, tokenSize, NULL);
		valStr = sndxArenaStrdup(arena, valBuf);

		node = (SndxParamNode *)sndxArenaAllocAligned(arena, sizeof(SndxParamNode), 0, 0);
		if (node != NULL) {
			node->m_name = nameStr;
			node->m_value = valStr;
			node->m_refCount = 0;
			node->m_next = list->m_head;
			list->m_head = node;
		}
	}

	if (outList != NULL)
		*outList = list;
	return 0;
}

int sndxMeasureParamsSize(const char *text, unsigned int *outSize)
{
	SndxArena arena;
	int err;

	if (outSize != NULL)
		*outSize = 0;
	arena.m_base = NULL;
	arena.m_cursor = NULL;
	arena.m_used = 0;
	arena.m_maxAlign = 0;
	err = sndxParseParams(&arena, text, NULL);
	if (err < 0)
		return err;
	if (outSize != NULL)
		*outSize = arena.m_used + arena.m_maxAlign;
	return 0;
}

int sndxParseParamsIntoBuffer(const char *text, void *buffer, unsigned int expectedSize,
			      SndxParamList **outList)
{
	SndxArena arena;
	unsigned int needed = 0;
	int err;

	err = sndxMeasureParamsSize(text, &needed);
	if (err < 0)
		return err;
	if (needed != expectedSize)
		return -7;

	arena.m_base = (uint8_t *)buffer;
	arena.m_cursor = (uint8_t *)buffer;
	arena.m_used = 0;
	arena.m_maxAlign = 0;
	err = sndxParseParams(&arena, text, outList);
	if (err < 0)
		return err;
	return 0;
}

static int sndxParseIntValue(const char *val, int *out)
{
	const char *p = val;

	if (*p == '\0')
		return -8;
	if (*p == '-' || *p == '+')
		p++;
	while (*p != '\0' && *p >= '0' && *p <= '9')
		p++;
	if (*p != '\0')
		return -8;
	if (out != NULL)
		*out = sndxAtoi(val);
	return 0;
}

int sndxParamGetIntRequired(const SndxParamList *list, const char *name, int defaultVal, int *out)
{
	const SndxParamNode *node = sndxFindParam(list, name);
	if (node != NULL)
		return sndxParseIntValue(node->m_value, out);
	if (out != NULL)
		*out = defaultVal;
	return 0;
}

int sndxParamGetInt(const SndxParamList *list, const char *name, int defaultVal, int *out)
{
	const SndxParamNode *node = sndxFindParam(list, name);
	if (node != NULL)
		return sndxParseIntValue(node->m_value, out);
	if (out != NULL)
		*out = defaultVal;
	return 0;
}

int sndxParamGetString(const SndxParamList *list, const char *name, const char *defaultVal,
		       char *out, int outSize)
{
	const SndxParamNode *node = sndxFindParam(list, name);
	if (node != NULL)
		sndxCopyStrN(out, node->m_value, outSize);
	else
		sndxCopyStrN(out, defaultVal, outSize);
	return 0;
}

int sndxParamCheckUnknown(const SndxParamList *list)
{
	const SndxParamNode *node;
	int ret = 0;

	if (list == NULL)
		return 0;
	for (node = list->m_head; node != NULL; node = node->m_next) {
		if (node->m_refCount <= 0)
			ret = sndxLogLocal(-7, "c:/projects/sndx_systems/source/sndx/sndx_helpers.c",
					   1763, "Unknown string parameter name (%s=%s)\n",
					   node->m_name, node->m_value);
	}
	return ret;
}

/* 0x81238cb0..0x812390b4 (257 x float bits) */
static const uint32_t s_sndxSineTableBits[257] = {
	0x00000000, 0x3bc90f88, 0x3c490e90, 0x3c96c9b6,
	0x3cc90ab0, 0x3cfb49ba, 0x3d16c32c, 0x3d2fe007,
	0x3d48fb30, 0x3d621469, 0x3d7b2b74, 0x3d8a200a,
	0x3d96a905, 0x3da3308c, 0x3dafb680, 0x3dbc3ac3,
	0x3dc8bd36, 0x3dd53db9, 0x3de1bc2e, 0x3dee3876,
	0x3dfab273, 0x3e039502, 0x3e09cf86, 0x3e1008b7,
	0x3e164083, 0x3e1c76de, 0x3e22abb6, 0x3e28defc,
	0x3e2f10a2, 0x3e354098, 0x3e3b6ecf, 0x3e419b37,
	0x3e47c5c2, 0x3e4dee60, 0x3e541501, 0x3e5a3997,
	0x3e605c13, 0x3e667c66, 0x3e6c9a7f, 0x3e72b651,
	0x3e78cfcc, 0x3e7ee6e1, 0x3e827dc0, 0x3e8586ce,
	0x3e888e93, 0x3e8b9507, 0x3e8e9a22, 0x3e919ddd,
	0x3e94a031, 0x3e97a117, 0x3e9aa086, 0x3e9d9e78,
	0x3ea09ae5, 0x3ea395c5, 0x3ea68f12, 0x3ea986c4,
	0x3eac7cd4, 0x3eaf713a, 0x3eb263ef, 0x3eb554ec,
	0x3eb8442a, 0x3ebb31a0, 0x3ebe1d4a, 0x3ec1071e,
	0x3ec3ef15, 0x3ec6d529, 0x3ec9b953, 0x3ecc9b8b,
	0x3ecf7bca, 0x3ed25a09, 0x3ed53641, 0x3ed8106b,
	0x3edae880, 0x3eddbe79, 0x3ee0924f, 0x3ee363fa,
	0x3ee63375, 0x3ee900b7, 0x3eebcbbb, 0x3eee9479,
	0x3ef15aea, 0x3ef41f07, 0x3ef6e0cb, 0x3ef9a02d,
	0x3efc5d27, 0x3eff17b2, 0x3f00e7e4, 0x3f0242b1,
	0x3f039c3d, 0x3f04f484, 0x3f064b82, 0x3f07a136,
	0x3f08f59b, 0x3f0a48ad, 0x3f0b9a6b, 0x3f0cead0,
	0x3f0e39da, 0x3f0f8784, 0x3f10d3cd, 0x3f121eb0,
	0x3f13682a, 0x3f14b039, 0x3f15f6d9, 0x3f173c07,
	0x3f187fc0, 0x3f19c200, 0x3f1b02c6, 0x3f1c420c,
	0x3f1d7fd1, 0x3f1ebc12, 0x3f1ff6cb, 0x3f212ff9,
	0x3f226799, 0x3f239da9, 0x3f24d225, 0x3f26050a,
	0x3f273656, 0x3f286605, 0x3f299415, 0x3f2ac082,
	0x3f2beb4a, 0x3f2d1469, 0x3f2e3bde, 0x3f2f61a5,
	0x3f3085bb, 0x3f31a81d, 0x3f32c8c9, 0x3f33e7bc,
	0x3f3504f3, 0x3f36206c, 0x3f373a23, 0x3f385216,
	0x3f396842, 0x3f3a7ca4, 0x3f3b8f3b, 0x3f3ca003,
	0x3f3daef9, 0x3f3ebc1b, 0x3f3fc767, 0x3f40d0da,
	0x3f41d870, 0x3f42de29, 0x3f43e200, 0x3f44e3f5,
	0x3f45e403, 0x3f46e22a, 0x3f47de65, 0x3f48d8b3,
	0x3f49d112, 0x3f4ac77f, 0x3f4bbbf8, 0x3f4cae79,
	0x3f4d9f02, 0x3f4e8d90, 0x3f4f7a1f, 0x3f5064af,
	0x3f514d3d, 0x3f5233c6, 0x3f531849, 0x3f53fac3,
	0x3f54db31, 0x3f55b993, 0x3f5695e5, 0x3f577026,
	0x3f584853, 0x3f591e6a, 0x3f59f26a, 0x3f5ac450,
	0x3f5b941a, 0x3f5c61c7, 0x3f5d2d53, 0x3f5df6be,
	0x3f5ebe05, 0x3f5f8327, 0x3f604621, 0x3f6106f2,
	0x3f61c598, 0x3f628210, 0x3f633c5a, 0x3f63f473,
	0x3f64aa59, 0x3f655e0b, 0x3f660f88, 0x3f66becc,
	0x3f676bd8, 0x3f6816a8, 0x3f68bf3c, 0x3f696591,
	0x3f6a09a7, 0x3f6aab7b, 0x3f6b4b0c, 0x3f6be858,
	0x3f6c835e, 0x3f6d1c1d, 0x3f6db293, 0x3f6e46be,
	0x3f6ed89e, 0x3f6f6830, 0x3f6ff573, 0x3f708066,
	0x3f710908, 0x3f718f57, 0x3f721352, 0x3f7294f8,
	0x3f731447, 0x3f73913f, 0x3f740bdd, 0x3f748422,
	0x3f74fa0b, 0x3f756d97, 0x3f75dec6, 0x3f764d97,
	0x3f76ba07, 0x3f772417, 0x3f778bc5, 0x3f77f110,
	0x3f7853f8, 0x3f78b47b, 0x3f791298, 0x3f796e4e,
	0x3f79c79d, 0x3f7a1e84, 0x3f7a7302, 0x3f7ac516,
	0x3f7b14be, 0x3f7b61fc, 0x3f7baccd, 0x3f7bf531,
	0x3f7c3b28, 0x3f7c7eb0, 0x3f7cbfc9, 0x3f7cfe73,
	0x3f7d3aac, 0x3f7d7474, 0x3f7dabcc, 0x3f7de0b1,
	0x3f7e1324, 0x3f7e4323, 0x3f7e70b0, 0x3f7e9bc9,
	0x3f7ec46d, 0x3f7eea9d, 0x3f7f0e58, 0x3f7f2f9d,
	0x3f7f4e6d, 0x3f7f6ac7, 0x3f7f84ab, 0x3f7f9c18,
	0x3f7fb10f, 0x3f7fc38f, 0x3f7fd397, 0x3f7fe129,
	0x3f7fec43, 0x3f7ff4e6, 0x3f7ffb11, 0x3f7ffec4,
	0x3f800000
};

/* 0x812387ac..0x81238ab0 (193 x float bits) */
static const uint32_t s_sndxGainCoarseBits[193] = {
	0x39800000, 0x39879c7d, 0x398facd6, 0x399837f0,
	0x39a14518, 0x39aadc08, 0x39b504f3, 0x39bfc887,
	0x39cb2ff5, 0x39d744fd, 0x39e411f0, 0x39f1a1bf,
	0x3a000000, 0x3a079c7d, 0x3a0facd6, 0x3a1837f0,
	0x3a214518, 0x3a2adc08, 0x3a3504f3, 0x3a3fc887,
	0x3a4b2ff5, 0x3a5744fd, 0x3a6411f0, 0x3a71a1bf,
	0x3a800000, 0x3a879c7d, 0x3a8facd6, 0x3a9837f0,
	0x3aa14518, 0x3aaadc08, 0x3ab504f3, 0x3abfc887,
	0x3acb2ff5, 0x3ad744fd, 0x3ae411f0, 0x3af1a1bf,
	0x3b000000, 0x3b079c7d, 0x3b0facd6, 0x3b1837f0,
	0x3b214518, 0x3b2adc08, 0x3b3504f3, 0x3b3fc887,
	0x3b4b2ff5, 0x3b5744fd, 0x3b6411f0, 0x3b71a1bf,
	0x3b800000, 0x3b879c7d, 0x3b8facd6, 0x3b9837f0,
	0x3ba14518, 0x3baadc08, 0x3bb504f3, 0x3bbfc887,
	0x3bcb2ff5, 0x3bd744fd, 0x3be411f0, 0x3bf1a1bf,
	0x3c000000, 0x3c079c7d, 0x3c0facd6, 0x3c1837f0,
	0x3c214518, 0x3c2adc08, 0x3c3504f3, 0x3c3fc887,
	0x3c4b2ff5, 0x3c5744fd, 0x3c6411f0, 0x3c71a1bf,
	0x3c800000, 0x3c879c7d, 0x3c8facd6, 0x3c9837f0,
	0x3ca14518, 0x3caadc08, 0x3cb504f3, 0x3cbfc887,
	0x3ccb2ff5, 0x3cd744fd, 0x3ce411f0, 0x3cf1a1bf,
	0x3d000000, 0x3d079c7d, 0x3d0facd6, 0x3d1837f0,
	0x3d214518, 0x3d2adc08, 0x3d3504f3, 0x3d3fc887,
	0x3d4b2ff5, 0x3d5744fd, 0x3d6411f0, 0x3d71a1bf,
	0x3d800000, 0x3d879c7d, 0x3d8facd6, 0x3d9837f0,
	0x3da14518, 0x3daadc08, 0x3db504f3, 0x3dbfc887,
	0x3dcb2ff5, 0x3dd744fd, 0x3de411f0, 0x3df1a1bf,
	0x3e000000, 0x3e079c7d, 0x3e0facd6, 0x3e1837f0,
	0x3e214518, 0x3e2adc08, 0x3e3504f3, 0x3e3fc887,
	0x3e4b2ff5, 0x3e5744fd, 0x3e6411f0, 0x3e71a1bf,
	0x3e800000, 0x3e879c7d, 0x3e8facd6, 0x3e9837f0,
	0x3ea14518, 0x3eaadc08, 0x3eb504f3, 0x3ebfc887,
	0x3ecb2ff5, 0x3ed744fd, 0x3ee411f0, 0x3ef1a1bf,
	0x3f000000, 0x3f079c7d, 0x3f0facd6, 0x3f1837f0,
	0x3f214518, 0x3f2adc08, 0x3f3504f3, 0x3f3fc887,
	0x3f4b2ff5, 0x3f5744fd, 0x3f6411f0, 0x3f71a1bf,
	0x3f800000, 0x3f879c7d, 0x3f8facd6, 0x3f9837f0,
	0x3fa14518, 0x3faadc08, 0x3fb504f3, 0x3fbfc887,
	0x3fcb2ff5, 0x3fd744fd, 0x3fe411f0, 0x3ff1a1bf,
	0x40000000, 0x40079c7d, 0x400facd6, 0x401837f0,
	0x40214518, 0x402adc08, 0x403504f3, 0x403fc887,
	0x404b2ff5, 0x405744fd, 0x406411f0, 0x4071a1bf,
	0x40800000, 0x40879c7d, 0x408facd6, 0x409837f0,
	0x40a14518, 0x40aadc08, 0x40b504f3, 0x40bfc887,
	0x40cb2ff5, 0x40d744fd, 0x40e411f0, 0x40f1a1bf,
	0x41000000, 0x41079c7d, 0x410facd6, 0x411837f0,
	0x41214518, 0x412adc08, 0x413504f3, 0x413fc887,
	0x414b2ff5, 0x415744fd, 0x416411f0, 0x4171a1bf,
	0x41800000
};

/* 0x81238ab0..0x81238cb0 (128 x float bits) */
static const uint32_t s_sndxGainFineBits[128] = {
	0x3f800000, 0x3f800eca, 0x3f801d96, 0x3f802c64,
	0x3f803b34, 0x3f804a05, 0x3f8058d8, 0x3f8067ac,
	0x3f807683, 0x3f80855b, 0x3f809435, 0x3f80a310,
	0x3f80b1ed, 0x3f80c0cc, 0x3f80cfad, 0x3f80de8f,
	0x3f80ed73, 0x3f80fc59, 0x3f810b41, 0x3f811a2a,
	0x3f812915, 0x3f813802, 0x3f8146f0, 0x3f8155e0,
	0x3f8164d2, 0x3f8173c6, 0x3f8182bb, 0x3f8191b2,
	0x3f81a0ab, 0x3f81afa5, 0x3f81bea1, 0x3f81cd9f,
	0x3f81dc9f, 0x3f81eba1, 0x3f81faa4, 0x3f8209a9,
	0x3f8218af, 0x3f8227b8, 0x3f8236c2, 0x3f8245ce,
	0x3f8254db, 0x3f8263eb, 0x3f8272fc, 0x3f82820e,
	0x3f829123, 0x3f82a039, 0x3f82af51, 0x3f82be6b,
	0x3f82cd87, 0x3f82dca4, 0x3f82ebc3, 0x3f82fae4,
	0x3f830a06, 0x3f83192a, 0x3f832850, 0x3f833778,
	0x3f8346a2, 0x3f8355cd, 0x3f8364fa, 0x3f837429,
	0x3f838359, 0x3f83928c, 0x3f83a1c0, 0x3f83b0f5,
	0x3f83c02d, 0x3f83cf66, 0x3f83dea1, 0x3f83edde,
	0x3f83fd1d, 0x3f840c5d, 0x3f841b9f, 0x3f842ae3,
	0x3f843a29, 0x3f844970, 0x3f8458b9, 0x3f846804,
	0x3f847751, 0x3f84869f, 0x3f8495f0, 0x3f84a542,
	0x3f84b495, 0x3f84c3eb, 0x3f84d342, 0x3f84e29b,
	0x3f84f1f6, 0x3f850153, 0x3f8510b1, 0x3f852012,
	0x3f852f74, 0x3f853ed7, 0x3f854e3d, 0x3f855da4,
	0x3f856d0d, 0x3f857c78, 0x3f858be5, 0x3f859b53,
	0x3f85aac3, 0x3f85ba35, 0x3f85c9a9, 0x3f85d91f,
	0x3f85e896, 0x3f85f80f, 0x3f86078a, 0x3f861707,
	0x3f862685, 0x3f863606, 0x3f864588, 0x3f86550c,
	0x3f866491, 0x3f867419, 0x3f8683a2, 0x3f86932d,
	0x3f86a2ba, 0x3f86b249, 0x3f86c1d9, 0x3f86d16b,
	0x3f86e0ff, 0x3f86f095, 0x3f87002d, 0x3f870fc6,
	0x3f871f62, 0x3f872eff, 0x3f873e9e, 0x3f874e3e,
	0x3f875de1, 0x3f876d85, 0x3f877d2b, 0x3f878cd3
};

/* 0x8108b470 */
float sndxCalcSine(float phase)
{
	float frac = phase - (float)(int)phase;
	float sign = 1.0f;
	float scaled;
	int idx;
	float lerp;
	const float *table = (const float *)s_sndxSineTableBits;

	if (frac < 0.0f)
		frac += 1.0f;
	if (frac >= 0.25f) {
		if (frac < 0.5f) {
			frac = 0.5f - frac;
		} else if (frac < 0.75f) {
			frac = frac - 0.5f;
			sign = -1.0f;
		} else {
			frac = 1.0f - frac;
			sign = -1.0f;
		}
	}
	scaled = frac * 1024.0f;
	idx = (int)scaled;
	lerp = scaled - (float)idx;
	return sign * (table[idx] * (1.0f - lerp) + table[idx + 1] * lerp);
}

/* 0x8108b544 */
float sndxCalcSineQ14(unsigned int angle)
{
	const float *table = (const float *)s_sndxSineTableBits;
	unsigned int fracBits = angle & 0xFFu;
	float frac = (float)fracBits * (1.0f / 256.0f);
	float invFrac = (float)(256u - fracBits) * (1.0f / 256.0f);
	unsigned int idx = angle >> 6;

	return table[idx + 1u] * frac + table[idx] * invFrac;
}

/* 0x8108b596 */
float sndxCalcGainScale(int value)
{
	const float *coarseTable = (const float *)s_sndxGainCoarseBits;
	const float *fineTable = (const float *)s_sndxGainFineBits;
	int clamped;

	if (value < -0x4800)
		clamped = -0x4800;
	else if (value > 0x1800)
		clamped = 0x1800;
	else
		clamped = value;
	clamped += 0x4800;
	return coarseTable[clamped >> 7] * fineTable[clamped & 0x7F];
}

/* 0x8108b5dc */
int sndxRandNext(unsigned int *state)
{
	unsigned int oldVal;
	unsigned int newVal;
	unsigned int cur;

	do {
		oldVal = *state;
		newVal = oldVal * 0x0019660Du + 1u;
		do {
			cur = __ldrex(state);
		} while (cur == oldVal && __strex(newVal, state) != 0);
	} while (cur != oldVal);
	return (int)((newVal >> 12) & 0x7FFFu);
}
