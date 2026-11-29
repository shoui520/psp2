/*
 * PlayStation 1 System ROM (NTSC Shell 0x80031750..0x80032460)
 * Kanji ROM to 4bpp TIM renderer with proportional Latin glyph kerning and bold option.
 */

#include "psx_shell.h"

extern u_short _ascii2sjis(int c);
extern int _sjis2index(u_short sjis);
extern int printf(const char *fmt, ...);

static void bcopy_local(const u_char *src, u_char *dst, int n);
static void bzero_local(u_char *dst, int n);

struct glyph_metric {
	u_short shift;
	u_short width;
};

static struct glyph_metric g_glyphMetrics[63] = {
	{ 0, 16 }, { 2,  8 }, { 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 },
	{ 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 },
	{ 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 },
	{ 5,  8 }, { 1, 12 }, { 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 },
	{ 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 },
	{ 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 }, { 0, 16 },
	{ 2, 12 }, { 2, 12 }, { 2, 12 }, { 1, 12 }, { 2, 12 }, { 2, 12 },
	{ 1, 12 }, { 2, 12 }, { 4,  8 }, { 3,  8 }, { 2, 12 }, { 5,  8 },
	{ 0, 16 }, { 2, 12 }, { 1, 12 }, { 2, 12 }, { 1, 12 }, { 4,  8 },
	{ 2, 12 }, { 2, 12 }, { 2, 12 }, { 0, 16 }, { 0, 16 }, { 2, 12 },
	{ 2, 12 }, { 2, 12 }, { 5,  4 },
};

int
Krom2Tim(u_char *sjis, u_long *taddr, int dx, int dy, int cdx, int cdy,
         u_int fg, u_int bg, int bold)
{
	u_short font_buf[256][16];
	u_short tim_buf[32768];
	u_char widths[256];
	int count;
	int out_idx;
	int row;
	int col;
	int line;
	int pad;
	int words;
	u_short code;
	u_long rom_base;
	int idx;
	const u_char *rom_ptr;

	bzero_local((u_char *)font_buf, sizeof(font_buf));
	bzero_local((u_char *)tim_buf, sizeof(tim_buf));

	count = 0;
	out_idx = 0;
	while (*sjis != 0 && count < 256) {
		if (*sjis == '\n') {
			sjis++;
			count = (count / 16) * 16 + 16;
			continue;
		}
		if (*sjis >= 0x81 && *sjis <= 0x98) {
			code = ((u_short)sjis[0] << 8) | sjis[1];
			sjis += 2;
		} else {
			code = _ascii2sjis(*sjis);
			if (code == 0)
				return -1;
			sjis++;
		}

		if (code >= 0x8140 && code <= 0x84be) {
			rom_base = 0xbfc66000;
		} else if (code >= 0x889f && code <= 0x9872) {
			rom_base = 0xbfc69d68;
		} else {
			printf("bad sjis code 0x%x\n", code);
			return -1;
		}

		idx = _sjis2index(code);
		rom_ptr = (const u_char *)(rom_base + idx * 30);

		if (rom_base == 0xbfc66000 && idx >= 147 && idx < 209) {
			u_short *dst = font_buf[count];
			u_short shift = g_glyphMetrics[idx - 147].shift;

			widths[count] = (u_char)g_glyphMetrics[idx - 147].width;
			bcopy_local(rom_ptr, (u_char *)dst, 30);
			for (row = 0; row < 15; row++) {
				u_short w = ((dst[row] & 0xff) << 8) | (dst[row] >> 8);
				w <<= shift;
				dst[row] = ((w & 0xff) << 8) | (w >> 8);
			}
		} else if (rom_base == 0xbfc66000 && idx == 0) {
			u_short *dst = font_buf[count];
			u_short shift = g_glyphMetrics[62].shift;

			widths[count] = (u_char)g_glyphMetrics[62].width;
			bcopy_local(rom_ptr, (u_char *)dst, 30);
			for (row = 0; row < 15; row++) {
				u_short w = ((dst[row] & 0xff) << 8) | (dst[row] >> 8);
				w <<= shift;
				dst[row] = ((w & 0xff) << 8) | (w >> 8);
			}
		} else {
			widths[count] = 16;
			bcopy_local(rom_ptr, (u_char *)font_buf[count], 30);
		}
		count++;
	}

	for (line = 0; line < 16; line++) {
		int in_bounds = 0;

		for (row = 0; row < 16; row++) {
			pad = 0;
			for (col = 0; col < 16; col++) {
				in_bounds = (line * 16 + col < count);
				if (!in_bounds) {
					out_idx += 4;
				} else {
					if (bold != 0) {
						u_short w = font_buf[line * 16 + col][row];

						tim_buf[out_idx + 0] = ((w >> 7) & 1) | ((w >> 8) & 1)
						   | (((w >> 6) & 1) << 4) | (((w >> 7) & 1) << 4)
						   | (((w >> 5) & 1) << 8) | (((w >> 6) & 1) << 8)
						   | (((w >> 4) & 1) << 12) | (((w >> 5) & 1) << 12);
						tim_buf[out_idx + 1] = ((w >> 3) & 1) | ((w >> 4) & 1)
						   | (((w >> 2) & 1) << 4) | (((w >> 3) & 1) << 4)
						   | (((w >> 1) & 1) << 8) | (((w >> 2) & 1) << 8)
						   | ((w & 1) << 12) | (((w >> 1) & 1) << 12);
						tim_buf[out_idx + 2] = ((w >> 15) & 1) | (w & 1)
						   | (((w >> 14) & 1) << 4) | (((w >> 15) & 1) << 4)
						   | (((w >> 13) & 1) << 8) | (((w >> 14) & 1) << 8)
						   | (w & 0x1000) | (((w >> 13) & 1) << 12);
						tim_buf[out_idx + 3] = ((w >> 11) & 1) | ((w >> 12) & 1)
						   | (((w >> 10) & 1) << 4) | (((w >> 11) & 1) << 4)
						   | (((w >> 9) & 1) << 8) | (((w >> 10) & 1) << 8)
						   | (((w >> 8) & 1) << 12) | (((w >> 9) & 1) << 12);
					} else {
						u_short w = font_buf[line * 16 + col][row];

						tim_buf[out_idx + 0] = ((w & 0x0080) >> 7)
						   | ((w & 0x0040) >> 2)
						   | ((w & 0x0020) << 3)
						   | ((w & 0x0010) << 8);
						tim_buf[out_idx + 1] = ((w & 0x0008) >> 3)
						   | ((w & 0x0004) << 2)
						   | ((w & 0x0002) << 7)
						   | ((w & 0x0001) << 12);
						tim_buf[out_idx + 2] = ((w & 0x8000) >> 15)
						   | ((w & 0x4000) >> 10)
						   | ((w & 0x2000) >> 5)
						   | (w & 0x1000);
						tim_buf[out_idx + 3] = ((w & 0x0800) >> 11)
						   | ((w & 0x0400) >> 6)
						   | ((w & 0x0200) >> 1)
						   | ((w & 0x0100) << 4);
					}
					{
						int adv = widths[line * 16 + col] >> 2;
						pad += 4 - adv;
						out_idx += adv;
					}
				}
			}
			out_idx += pad;
		}
		if (!in_bounds)
			break;
	}

	if (count >= 16)
		words = (((count - 1) / 16) + 1) * 512;
	else
		words = count * 32;

	bzero_local((u_char *)taddr, (words + 16) * 4);
	taddr[0] = 0x10;
	taddr[1] = 0x08;
	taddr[2] = 0x2c;
	taddr[3] = (cdy << 16) | cdx;
	taddr[4] = 0x00010010;
	taddr[5] = (fg << 16) | bg;
	taddr[13] = words * 4 + 12;
	taddr[14] = (dy << 16) | dx;
	{
		int lines = (count - 1) / 16;
		u_long hpart = ((lines + 1) * 16) << 16;

		if (count < 17)
			taddr[15] = hpart | (((count - 1) - lines * 16 + 1) * 4);
		else
			taddr[15] = hpart | 64;
	}

	if (count < 16) {
		int src_idx = 0;
		int src_row = 0;
		int row_lim = count * 4;

		for (row = 0; row < words; row++) {
			if (src_idx % 64 >= row_lim) {
				src_row++;
				src_idx = src_row * 64;
			}
			taddr[16 + row] = tim_buf[src_idx] | ((u_long)tim_buf[src_idx + 1] << 16);
			src_idx += 2;
		}
	} else {
		for (row = 0; row < words * 2; row += 2)
			taddr[16 + row / 2] = tim_buf[row] | ((u_long)tim_buf[row + 1] << 16);
	}

	return 0;
}

static void
bcopy_local(const u_char *src, u_char *dst, int n)
{
	while (n--)
		*dst++ = *src++;
}

static void
bzero_local(u_char *dst, int n)
{
	while (n--)
		*dst++ = 0;
}
