/*
 * PlayStation 1 System ROM (NTSC Shell 0x80031750..0x80032460)
 * Kanji ROM to 4bpp TIM renderer with proportional Latin glyph kerning and bold option.
 */

#include "psx_shell.h"

#ifdef PAL_SHELL
extern int _ascii2sjis(u_char c);
#else
extern int _ascii2sjis(int c);
#endif
extern int _sjis2index(u_short sjis);
extern int printf(const char *fmt, ...);

static void bcopy_local(const u_char *src, u_char *dst, int n);
static void bzero_local(u_char *dst, int n);

u_short g_glyphMetrics[63][2] = {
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
	int src_idx;
	u_short code;
	u_long rom_base;
	int idx;
	const u_char *rom_ptr;

#ifdef PAL_SHELL
	count = 0;
	bzero_local((u_char *)font_buf, sizeof(font_buf));
	bzero_local((u_char *)tim_buf, sizeof(tim_buf));

	out_idx = 0;
#else
	bzero_local((u_char *)font_buf, sizeof(font_buf));
	bzero_local((u_char *)tim_buf, sizeof(tim_buf));

	count = 0;
	out_idx = 0;
#endif
	while (*sjis != 0 && count < 256) {
		if (*sjis == '\n') {
#ifdef PAL_SHELL
			count = (count / 16 + 1) * 16;
#else
			count = (count / 16) * 16 + 16;
#endif
			sjis++;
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

		if (rom_base == 0xbfc66000 && (idx >= 147 && idx < 209)) {
			widths[count] = (u_char)g_glyphMetrics[idx - 147][1];
			bcopy_local(rom_ptr, (u_char *)font_buf[count], 30);
			for (row = 0; row < 15; row++) {
				u_short w = ((font_buf[count][row] & 0xff) << 8) | (font_buf[count][row] >> 8);
				w <<= g_glyphMetrics[idx - 147][0];
				font_buf[count][row] = ((w & 0xff) << 8) | (w >> 8);
			}
		} else if (rom_base == 0xbfc66000 && idx == 0) {
			widths[count] = (u_char)g_glyphMetrics[62][1];
			bcopy_local(rom_ptr, (u_char *)font_buf[count], 30);
			for (row = 0; row < 15; row++) {
				u_short w = ((font_buf[count][row] & 0xff) << 8) | (font_buf[count][row] >> 8);
				w <<= g_glyphMetrics[62][0];
				font_buf[count][row] = ((w & 0xff) << 8) | (w >> 8);
			}
		} else {
			widths[count] = 16;
			bcopy_local(rom_ptr, (u_char *)font_buf[count], 30);
		}
		count++;
	}

	for (line = 0; line < 16; line++) {
#ifndef PAL_SHELL
		int in_bounds;
#endif

		for (row = 0; row < 16; row++) {
			pad = 0;
			for (col = 0; col < 16; col++) {
				src_idx = line * 16 + col;
#ifdef PAL_SHELL
				if (src_idx >= count) {
					out_idx += 4;
				} else {
#else
				in_bounds = (src_idx < count);
				if (!in_bounds) {
					out_idx += 4;
				} else {
#endif
					if (bold != 0) {
						tim_buf[out_idx + 0] = ((font_buf[src_idx][row] >> 7) & 1) | ((font_buf[src_idx][row] >> 8) & 1)
						   | (((font_buf[src_idx][row] >> 6) & 1) << 4) | (((font_buf[src_idx][row] >> 7) & 1) << 4)
						   | (((font_buf[src_idx][row] >> 5) & 1) << 8) | (((font_buf[src_idx][row] >> 6) & 1) << 8)
						   | (((font_buf[src_idx][row] >> 4) & 1) << 12) | (((font_buf[src_idx][row] >> 5) & 1) << 12);
						tim_buf[out_idx + 1] = ((font_buf[src_idx][row] >> 3) & 1) | ((font_buf[src_idx][row] >> 4) & 1)
						   | (((font_buf[src_idx][row] >> 2) & 1) << 4) | (((font_buf[src_idx][row] >> 3) & 1) << 4)
						   | (((font_buf[src_idx][row] >> 1) & 1) << 8) | (((font_buf[src_idx][row] >> 2) & 1) << 8)
						   | ((font_buf[src_idx][row] & 1) << 12) | (((font_buf[src_idx][row] >> 1) & 1) << 12);
						tim_buf[out_idx + 2] = ((font_buf[src_idx][row] >> 15) & 1) | (font_buf[src_idx][row] & 1)
						   | (((font_buf[src_idx][row] >> 14) & 1) << 4) | (((font_buf[src_idx][row] >> 15) & 1) << 4)
						   | (((font_buf[src_idx][row] >> 13) & 1) << 8) | (((font_buf[src_idx][row] >> 14) & 1) << 8)
						   | (((font_buf[src_idx][row] >> 12) & 1) << 12) | (((font_buf[src_idx][row] >> 13) & 1) << 12);
						tim_buf[out_idx + 3] = ((font_buf[src_idx][row] >> 11) & 1) | ((font_buf[src_idx][row] >> 12) & 1)
						   | (((font_buf[src_idx][row] >> 10) & 1) << 4) | (((font_buf[src_idx][row] >> 11) & 1) << 4)
						   | (((font_buf[src_idx][row] >> 9) & 1) << 8) | (((font_buf[src_idx][row] >> 10) & 1) << 8)
						   | (((font_buf[src_idx][row] >> 8) & 1) << 12) | (((font_buf[src_idx][row] >> 9) & 1) << 12);
					} else {
						tim_buf[out_idx + 0] = ((font_buf[src_idx][row] >> 7) & 1)
						   | (((font_buf[src_idx][row] >> 6) & 1) << 4)
						   | (((font_buf[src_idx][row] >> 5) & 1) << 8)
						   | (((font_buf[src_idx][row] >> 4) & 1) << 12);
						tim_buf[out_idx + 1] = ((font_buf[src_idx][row] >> 3) & 1)
						   | (((font_buf[src_idx][row] >> 2) & 1) << 4)
						   | (((font_buf[src_idx][row] >> 1) & 1) << 8)
						   | ((font_buf[src_idx][row] & 1) << 12);
						tim_buf[out_idx + 2] = ((font_buf[src_idx][row] >> 15) & 1)
						   | (((font_buf[src_idx][row] >> 14) & 1) << 4)
						   | (((font_buf[src_idx][row] >> 13) & 1) << 8)
						   | (((font_buf[src_idx][row] >> 12) & 1) << 12);
						tim_buf[out_idx + 3] = ((font_buf[src_idx][row] >> 11) & 1)
						   | (((font_buf[src_idx][row] >> 10) & 1) << 4)
						   | (((font_buf[src_idx][row] >> 9) & 1) << 8)
						   | (((font_buf[src_idx][row] >> 8) & 1) << 12);
					}
#ifdef PAL_SHELL
					pad += 4 - (widths[src_idx] / 4);
					out_idx += widths[src_idx] / 4;
#else
					{
						int adv = widths[src_idx] >> 2;
						pad += 4 - adv;
						out_idx += adv;
					}
#endif
				}
			}
			out_idx += pad;
		}
#ifdef PAL_SHELL
		if (src_idx >= count)
			break;
#else
		if (!in_bounds)
			break;
#endif
	}

	if (count < 16)
		words = count * 32;
	else
#ifdef PAL_SHELL
		words = ((count - 1) / 16 + 1) * 512;
#else
		words = ((count - 1) / 16) * 512 + 512;
#endif

#ifdef PAL_SHELL
	bzero_local((u_char *)taddr, (words + 16) * 4);
#else
	bzero_local((u_char *)taddr, words * 4 + 64);
#endif
	taddr[0] = 0x10;
	taddr[1] = 0x08;
	taddr[2] = 0x2c;
	taddr[3] = (cdy << 16) | cdx;
	taddr[4] = 0x00010010;
	taddr[5] = (fg << 16) | bg;
#ifdef PAL_SHELL
	taddr[13] = (words + 3) * 4;
#else
	taddr[13] = words * 4 + 12;
#endif
	taddr[14] = (dy << 16) | dx;
	{
		int lines = (count - 1) / 16;
#ifdef PAL_SHELL
		u_long hpart = ((lines + 1) * 16) << 16;

		taddr[15] = hpart | (count < 17 ? ((count - 1) % 16 + 1) * 4 : 64);
#else
		u_long hpart = (lines * 16 + 16) << 16;

		taddr[15] = hpart | (count < 17 ? ((count - 1) % 16) * 4 + 4 : 64);
#endif
	}

	if (count < 16) {
		int src_row;

		src_idx = 0;
		src_row = 0;
#ifdef PAL_SHELL
		row = 0;
		while (row < words) {
			if (src_idx % 64 >= count * 4) {
				src_row++;
				src_idx = src_row * 64;
			}
			taddr[16 + row++] = tim_buf[src_idx] | ((u_long)tim_buf[src_idx + 1] << 16);
			src_idx += 2;
		}
#else
		for (row = 0; row < words; row++) {
			if (src_idx % 64 >= count * 4) {
				src_row++;
				src_idx = src_row * 64;
			}
			taddr[16 + row] = tim_buf[src_idx] | ((u_long)tim_buf[src_idx + 1] << 16);
			src_idx += 2;
		}
#endif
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
