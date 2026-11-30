/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003DD80..0x8003DE60)
 * PS-X SDK ASCII-to-Shift-JIS conversion (_ascii2sjis).
 */

#include "psx_shell.h"

extern int printf(const char *fmt, ...);

struct ascii_range {
	u_short sjis_base;
	u_short ascii_base;
};

static struct ascii_range g_asciiRangeTbl[3] = {
	{ 0x824f, 0x0030 }, { 0x8260, 0x0041 }, { 0x8281, 0x0061 },
};

static u_short g_asciiPunctTbl[33] = {
	0x8140, 0x8149, 0x8168, 0x8194, 0x8190, 0x8193, 0x8195, 0x8166,
	0x8169, 0x816a, 0x8196, 0x817b, 0x8143, 0x817c, 0x8144, 0x815e,
	0x8146, 0x8147, 0x8171, 0x8181, 0x8172, 0x8148, 0x8197, 0x816d,
	0x818f, 0x816e, 0x814f, 0x8151, 0x8165, 0x816f, 0x8162, 0x8170,
	0x8150,
};

int
_ascii2sjis(u_char c)
{
#ifdef PAL_SHELL
	u_char sub = 0;
	u_char range;
#else
	int range;
	int sub = 0;
#endif

	if (c >= 0x20 && c <= 0x2f) {
		sub = 1;
	} else if (c >= 0x30 && c <= 0x39) {
		range = 0;
	} else if (c >= 0x3a && c <= 0x40) {
		sub = 11;
	} else if (c >= 0x41 && c <= 0x5a) {
		range = 1;
	} else if (c >= 0x5b && c <= 0x60) {
		sub = 37;
	} else if (c >= 0x61 && c <= 0x7a) {
		range = 2;
	} else if (c >= 0x7b && c <= 0x7e) {
		sub = 63;
	} else {
		printf("bad hankaku code 0x%x\n", c);
		return 0;
	}

#ifdef PAL_SHELL
	if (sub == 0) {
		return g_asciiRangeTbl[range].sjis_base + c - g_asciiRangeTbl[range].ascii_base;
	} else {
		int ch = c;
		int off = sub + 0x1f;
		return g_asciiPunctTbl[ch - off];
	}
#else
	if (sub != 0)
		return g_asciiPunctTbl[c - 0x20 - sub + 1];
	return g_asciiRangeTbl[range].sjis_base + c - g_asciiRangeTbl[range].ascii_base;
#endif
}
