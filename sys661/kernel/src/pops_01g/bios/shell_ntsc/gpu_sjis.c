/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003D920..0x8003DD80)
 * PS-X SDK Shift-JIS ROM index lookup (_sjis2index).
 */

#include "psx_shell.h"

extern void bcopy(const void *src, void *dst, int len);

struct sjis_range {
	u_short base;
	u_short offset;
};

static struct sjis_range g_nonKanjiTbl[19] = {
	{ 0x8140, 0x0000 }, { 0x8180, 0x003f }, { 0x81b8, 0x006c }, { 0x81c8, 0x0074 },
	{ 0x81da, 0x007b }, { 0x81f0, 0x008a }, { 0x81fc, 0x0092 }, { 0x824f, 0x0093 },
	{ 0x8260, 0x009d }, { 0x8281, 0x00b7 }, { 0x829f, 0x00d1 }, { 0x8340, 0x0124 },
	{ 0x8380, 0x0163 }, { 0x839f, 0x017a }, { 0x83bf, 0x0192 }, { 0x8440, 0x01aa },
	{ 0x8470, 0x01cb }, { 0x8480, 0x01da }, { 0x849f, 0x01ec },
};

static struct sjis_range g_kanjiTbl[32] = {
	{ 0x889f, 0x0000 }, { 0x8940, 0x005e }, { 0x899f, 0x00bc }, { 0x8a40, 0x011a },
	{ 0x8a9f, 0x0178 }, { 0x8b40, 0x01d6 }, { 0x8b9f, 0x0234 }, { 0x8c40, 0x0292 },
	{ 0x8c9f, 0x02f0 }, { 0x8d40, 0x034e }, { 0x8d9f, 0x03ac }, { 0x8e40, 0x040a },
	{ 0x8e9f, 0x0468 }, { 0x8f40, 0x04c6 }, { 0x8f9f, 0x0524 }, { 0x9040, 0x0582 },
	{ 0x909f, 0x05e0 }, { 0x9140, 0x063e }, { 0x919f, 0x069c }, { 0x9240, 0x06fa },
	{ 0x929f, 0x0758 }, { 0x9340, 0x07b6 }, { 0x939f, 0x0814 }, { 0x9440, 0x0872 },
	{ 0x949f, 0x08d0 }, { 0x9540, 0x092e }, { 0x959f, 0x098c }, { 0x9640, 0x09ea },
	{ 0x969f, 0x0a48 }, { 0x9740, 0x0aa6 }, { 0x979f, 0x0b04 }, { 0x9840, 0x0b62 },
};

static struct sjis_range g_extTbl[19] = {
	{ 0x8540, 0x0000 }, { 0x8546, 0x0005 }, { 0x8548, 0x0006 }, { 0x854b, 0x0008 },
	{ 0x8550, 0x0009 }, { 0x85a0, 0x0015 }, { 0x85b0, 0x0022 }, { 0x8640, 0x002f },
	{ 0x8643, 0x0031 }, { 0x8645, 0x0032 }, { 0x8647, 0x0033 }, { 0x864a, 0x0035 },
	{ 0x864e, 0x0038 }, { 0x8660, 0x003a }, { 0x869f, 0x004a }, { 0x86b8, 0x0062 },
	{ 0x8740, 0x00a0 }, { 0x875c, 0x00bb }, { 0x8764, 0x00c2 },
};

int
_sjis2index(u_short code)
{
	u_short tmp = code;
	u_char b[2];
#ifdef PAL_SHELL
	u_char idx;
	int ret;
#else
	int idx;
#endif

	bcopy(&tmp, b, 2);
	switch (b[1]) {
	case 0x81:
		if (b[0] >= 0x40 && b[0] <= 0x7e)
			idx = 0;
		else if (b[0] >= 0x80 && b[0] <= 0xac)
			idx = 1;
		else if (b[0] >= 0xb8 && b[0] <= 0xbf)
			idx = 2;
		else if (b[0] >= 0xc8 && b[0] <= 0xce)
			idx = 3;
		else if (b[0] >= 0xda && b[0] <= 0xe8)
			idx = 4;
		else if (b[0] >= 0xf0 && b[0] <= 0xf7)
			idx = 5;
		else if (b[0] == 0xfc)
			idx = 6;
		else
			return -1;
#ifdef PAL_SHELL
		ret = tmp - g_nonKanjiTbl[idx].base + g_nonKanjiTbl[idx].offset;
		break;
#else
		return tmp - g_nonKanjiTbl[idx].base + g_nonKanjiTbl[idx].offset;
#endif
	case 0x82:
		if (b[0] >= 0x4f && b[0] <= 0x58)
			idx = 7;
		else if (b[0] >= 0x60 && b[0] <= 0x79)
			idx = 8;
		else if (b[0] >= 0x81 && b[0] <= 0x9a)
			idx = 9;
		else if (b[0] >= 0x9f && b[0] <= 0xf1)
			idx = 10;
		else
			return -1;
#ifdef PAL_SHELL
		ret = tmp - g_nonKanjiTbl[idx].base + g_nonKanjiTbl[idx].offset;
		break;
#else
		return tmp - g_nonKanjiTbl[idx].base + g_nonKanjiTbl[idx].offset;
#endif
	case 0x83:
		if (b[0] >= 0x40 && b[0] <= 0x7e)
			idx = 11;
		else if (b[0] >= 0x80 && b[0] <= 0x96)
			idx = 12;
		else if (b[0] >= 0x9f && b[0] <= 0xb6)
			idx = 13;
		else if (b[0] >= 0xbf && b[0] <= 0xd6)
			idx = 14;
		else
			return -1;
#ifdef PAL_SHELL
		ret = tmp - g_nonKanjiTbl[idx].base + g_nonKanjiTbl[idx].offset;
		break;
#else
		return tmp - g_nonKanjiTbl[idx].base + g_nonKanjiTbl[idx].offset;
#endif
	case 0x84:
		if (b[0] >= 0x40 && b[0] <= 0x60)
			idx = 15;
		else if (b[0] >= 0x70 && b[0] <= 0x7e)
			idx = 16;
		else if (b[0] >= 0x80 && b[0] <= 0x91)
			idx = 17;
		else if (b[0] >= 0x9f && b[0] <= 0xbe)
			idx = 18;
		else
			return -1;
#ifdef PAL_SHELL
		ret = tmp - g_nonKanjiTbl[idx].base + g_nonKanjiTbl[idx].offset;
		break;
#else
		return tmp - g_nonKanjiTbl[idx].base + g_nonKanjiTbl[idx].offset;
#endif
	case 0x85:
		if (b[0] >= 0x40 && b[0] <= 0x44)
			idx = 0;
		else if (b[0] == 0x46)
			idx = 1;
		else if (b[0] >= 0x48 && b[0] <= 0x49)
			idx = 2;
		else if (b[0] == 0x4b)
			idx = 3;
		else if (b[0] >= 0x50 && b[0] <= 0x5b)
			idx = 4;
		else if (b[0] >= 0xa0 && b[0] <= 0xac)
			idx = 5;
		else if (b[0] >= 0xb0 && b[0] <= 0xbc)
			idx = 6;
		else
			return -1;
#ifdef PAL_SHELL
		ret = tmp - g_extTbl[idx].base + g_extTbl[idx].offset;
		break;
#else
		return tmp - g_extTbl[idx].base + g_extTbl[idx].offset;
#endif
	case 0x86:
		if (b[0] >= 0x40 && b[0] <= 0x41)
			idx = 7;
		else if (b[0] == 0x43)
			idx = 8;
		else if (b[0] == 0x45)
			idx = 9;
		else if (b[0] >= 0x47 && b[0] <= 0x48)
			idx = 10;
		else if (b[0] >= 0x4a && b[0] <= 0x4c)
			idx = 11;
		else if (b[0] >= 0x4e && b[0] <= 0x4f)
			idx = 12;
		else if (b[0] >= 0x60 && b[0] <= 0x6f)
			idx = 13;
		else if (b[0] >= 0x9f && b[0] <= 0xb6)
			idx = 14;
		else if (b[0] >= 0xb8 && b[0] <= 0xf5)
			idx = 15;
		else
			return -1;
#ifdef PAL_SHELL
		ret = tmp - g_extTbl[idx].base + g_extTbl[idx].offset;
		break;
#else
		return tmp - g_extTbl[idx].base + g_extTbl[idx].offset;
#endif
	case 0x87:
		if (b[0] >= 0x40 && b[0] <= 0x5a)
			idx = 16;
		else if (b[0] >= 0x5c && b[0] <= 0x62)
			idx = 17;
		else if (b[0] >= 0x64 && b[0] <= 0x96)
			idx = 18;
		else
			return -1;
#ifdef PAL_SHELL
		ret = tmp - g_extTbl[idx].base + g_extTbl[idx].offset;
		break;
#else
		return tmp - g_extTbl[idx].base + g_extTbl[idx].offset;
#endif
	default:
#ifdef PAL_SHELL
		if (b[1] > 0x98 || (b[1] == 0x98 && b[0] > 0x72) ||
		    b[1] < 0x88 || (b[1] == 0x88 && b[0] < 0x9f) ||
		    b[0] > 0xfc)
			return -1;
		if (b[0] < 0x40 || b[0] == 0x7f)
			return -1;
		{
			int t = (b[1] - 0x88) * 2;
			int d = (b[0] < 0x7f);
			idx = t - d;
		}
		ret = tmp - g_kanjiTbl[idx].base + g_kanjiTbl[idx].offset;
		break;
#else
		if (b[1] > 0x98 || (b[1] == 0x98 && b[0] > 0x72) ||
		    b[1] < 0x88 || (b[1] == 0x88 && b[0] < 0x9f) ||
		    b[0] > 0xfc || b[0] < 0x40 || b[0] == 0x7f)
			return -1;
		idx = (b[1] - 0x88) * 2;
		if (b[0] < 0x7f)
			idx = (u_char)(idx - 1);
		else
			idx = (u_char)idx;
		return tmp - g_kanjiTbl[idx].base + g_kanjiTbl[idx].offset;
#endif
	}
#ifdef PAL_SHELL
	return ret;
#endif
}
