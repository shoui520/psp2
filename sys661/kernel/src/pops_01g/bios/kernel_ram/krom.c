/*
 * PlayStation 1 System ROM (Kernel RAM 0x000065E0..0x00006A50)
 * Shift-JIS to ROM font address/offset conversion: Krom2RawAdd, Krom2Offset
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void kram_bcopy();

struct krom_range {
	unsigned short base_sjis;
	unsigned short base_idx;
};

static struct krom_range g_kromNonKanji[19] = {
	{ 0x8140, 0x0000 },
	{ 0x8180, 0x003f },
	{ 0x81b8, 0x006c },
	{ 0x81c8, 0x0074 },
	{ 0x81da, 0x007b },
	{ 0x81f0, 0x008a },
	{ 0x81fc, 0x0092 },
	{ 0x824f, 0x0093 },
	{ 0x8260, 0x009d },
	{ 0x8281, 0x00b7 },
	{ 0x829f, 0x00d1 },
	{ 0x8340, 0x0124 },
	{ 0x8380, 0x0163 },
	{ 0x839f, 0x017a },
	{ 0x83bf, 0x0192 },
	{ 0x8440, 0x01aa },
	{ 0x8470, 0x01cb },
	{ 0x8480, 0x01da },
	{ 0x849f, 0x01ec },
};

static struct krom_range g_kromKanji[32] = {
	{ 0x889f, 0x0000 },
	{ 0x8940, 0x005e },
	{ 0x899f, 0x00bc },
	{ 0x8a40, 0x011a },
	{ 0x8a9f, 0x0178 },
	{ 0x8b40, 0x01d6 },
	{ 0x8b9f, 0x0234 },
	{ 0x8c40, 0x0292 },
	{ 0x8c9f, 0x02f0 },
	{ 0x8d40, 0x034e },
	{ 0x8d9f, 0x03ac },
	{ 0x8e40, 0x040a },
	{ 0x8e9f, 0x0468 },
	{ 0x8f40, 0x04c6 },
	{ 0x8f9f, 0x0524 },
	{ 0x9040, 0x0582 },
	{ 0x909f, 0x05e0 },
	{ 0x9140, 0x063e },
	{ 0x919f, 0x069c },
	{ 0x9240, 0x06fa },
	{ 0x929f, 0x0758 },
	{ 0x9340, 0x07b6 },
	{ 0x939f, 0x0814 },
	{ 0x9440, 0x0872 },
	{ 0x949f, 0x08d0 },
	{ 0x9540, 0x092e },
	{ 0x959f, 0x098c },
	{ 0x9640, 0x09ea },
	{ 0x969f, 0x0a48 },
	{ 0x9740, 0x0aa6 },
	{ 0x979f, 0x0b04 },
	{ 0x9840, 0x0b62 },
};

int
Krom2Offset();

int
Krom2RawAdd(sjis)
	unsigned short sjis;
{
	int unused;
	unsigned int base;

	if (sjis >= 0x8140 && sjis < 0x84bf) {
		base = 0xbfc66000;
	} else if (sjis >= 0x889f && sjis < 0x9873) {
		base = 0xbfc69d68;
	} else {
		return -1;
	}
	return base + Krom2Offset(sjis) * 30;
}

int
Krom2Offset(sjis)
	unsigned short sjis;
{
	int offset;
	unsigned char bytes[2];
	unsigned char idx;

	kram_bcopy(&sjis, bytes, 2);
	switch (bytes[1]) {
	case 0x81:
		if (bytes[0] >= 0x40 && bytes[0] < 0x7f)
			idx = 0;
		else if (bytes[0] >= 0x80 && bytes[0] < 0xad)
			idx = 1;
		else if (bytes[0] >= 0xb8 && bytes[0] < 0xc0)
			idx = 2;
		else if (bytes[0] >= 0xc8 && bytes[0] < 0xcf)
			idx = 3;
		else if (bytes[0] >= 0xda && bytes[0] < 0xe9)
			idx = 4;
		else if (bytes[0] >= 0xf0 && bytes[0] < 0xf8)
			idx = 5;
		else if (bytes[0] == 0xfc)
			idx = 6;
		offset = sjis - g_kromNonKanji[idx].base_sjis + g_kromNonKanji[idx].base_idx;
		break;
	case 0x82:
		if (bytes[0] >= 0x4f && bytes[0] < 0x59)
			idx = 7;
		else if (bytes[0] >= 0x60 && bytes[0] < 0x7a)
			idx = 8;
		else if (bytes[0] >= 0x81 && bytes[0] < 0x9b)
			idx = 9;
		else if (bytes[0] >= 0x9f && bytes[0] < 0xf2)
			idx = 10;
		offset = sjis - g_kromNonKanji[idx].base_sjis + g_kromNonKanji[idx].base_idx;
		break;
	case 0x83:
		if (bytes[0] >= 0x40 && bytes[0] < 0x7f)
			idx = 11;
		else if (bytes[0] >= 0x80 && bytes[0] < 0x97)
			idx = 12;
		else if (bytes[0] >= 0x9f && bytes[0] < 0xb7)
			idx = 13;
		else if (bytes[0] >= 0xbf && bytes[0] < 0xd7)
			idx = 14;
		offset = sjis - g_kromNonKanji[idx].base_sjis + g_kromNonKanji[idx].base_idx;
		break;
	case 0x84:
		if (bytes[0] >= 0x40 && bytes[0] < 0x61)
			idx = 15;
		else if (bytes[0] >= 0x70 && bytes[0] < 0x7f)
			idx = 16;
		else if (bytes[0] >= 0x80 && bytes[0] < 0x92)
			idx = 17;
		else if (bytes[0] >= 0x9f && bytes[0] < 0xbf)
			idx = 18;
		offset = sjis - g_kromNonKanji[idx].base_sjis + g_kromNonKanji[idx].base_idx;
		break;
	default:
		if (bytes[0] < 0x7f)
			idx = 0;
		else
			idx = 1;
		offset = sjis - g_kromKanji[(unsigned char)((bytes[1] - 0x88) * 2 + idx - 1)].base_sjis
		       + g_kromKanji[(unsigned char)((bytes[1] - 0x88) * 2 + idx - 1)].base_idx;
		break;
	}
	return offset;
}
