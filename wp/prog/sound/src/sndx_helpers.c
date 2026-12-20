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
