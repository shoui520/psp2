/*
 * NGP/kermit/src/lib/dbgfont/dbgfont.c
 *
 * Self-contained debug font renderer (sceDbgFont*) and VSH syscon/LED
 * syscall wrapper helpers matching factTest_3.50_sdk400_base.elf
 * (0x810b9cd8..0x810bb2b0).
 */

#include "libpd.h"

#define DBGFONT_MAX_ENTRIES  128
#define DBGFONT_MAX_TEXT     128

typedef struct DbgFontEntry {
	int       x;
	int       y;
	SceUInt32 color;
	char      text[DBGFONT_MAX_TEXT];
} DbgFontEntry;

static DbgFontEntry s_entries[DBGFONT_MAX_ENTRIES];
static int s_entryCount = 0;
static int s_dbgFontInited = 0;

int sceDbgFontInit(void *opt)
{
	(void)opt;
	s_entryCount = 0;
	s_dbgFontInited = 1;
	return 0;
}

int sceDbgFontTerm(void)
{
	s_entryCount = 0;
	s_dbgFontInited = 0;
	return 0;
}

int sceDbgFontPrint(int x, int y, SceUInt32 color, const char *str)
{
	DbgFontEntry *e;
	SceSize len;

	if (!s_dbgFontInited || str == SCE_NULL)
		return -1;
	if (s_entryCount >= DBGFONT_MAX_ENTRIES)
		return 0;

	e = &s_entries[s_entryCount++];
	e->x = x;
	e->y = y;
	e->color = color;
	len = strlen(str);
	if (len >= DBGFONT_MAX_TEXT)
		len = DBGFONT_MAX_TEXT - 1;
	memcpy(e->text, str, len);
	e->text[len] = '\0';
	return (int)len;
}

int sceDbgFontFlush(const void *fbInfo)
{
	const SceDisplayFrameBuf *fb = (const SceDisplayFrameBuf *)fbInfo;
	int i;

	if (!s_dbgFontInited)
		return -1;
	if (fb != SCE_NULL && fb->base != SCE_NULL && fb->pitch > 0) {
		for (i = 0; i < s_entryCount; i++) {
			pdLibFontDrawString(fb->base,
			                    s_entries[i].x, s_entries[i].y,
			                    s_entries[i].color,
			                    s_entries[i].text);
		}
	}
	s_entryCount = 0;
	return 0;
}

int vshLedSetModeWrapper(int led, int mode, const void *cfg)
{
	return _vshLedSetMode(led, mode, cfg);
}

int vshSysconGetHardwareInfoWrapper(SceUInt32 *outHwInfo)
{
	SceUInt32 buf[4];
	int ret;

	if (outHwInfo == SCE_NULL)
		return -1;
	memset(buf, 0, sizeof(buf));
	ret = _vshSysconGetHardwareInfo(buf);
	if (ret >= 0)
		*outHwInfo = buf[0];
	return ret;
}

int vshSysconGetHardwareInfo2Wrapper(void *outBuf)
{
	if (outBuf == SCE_NULL)
		return -1;
	return _vshSysconGetHardwareInfo2(outBuf, 16);
}
