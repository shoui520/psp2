#include "wp_gui_audio.h"

#include "wp_neon_const.h"

/* 0x8113c680 */
uint32_t wpGuiSoundAdler32(uint32_t adler, const unsigned char *buf, int len)
{
	uint32_t sumA = adler & 0xFFFFu;
	uint32_t sumB = (adler >> 16) & 0xFFFFu;
	if (buf == NULL)
		return 1;
	while (len > 0) {
		int chunk = len < 5552 ? len : 5552;
		len -= chunk;
		while (chunk >= 16) {
			for (int i = 0; i < 16; ++i) {
				sumA += buf[i];
				sumB += sumA;
			}
			buf += 16;
			chunk -= 16;
		}
		while (chunk != 0) {
			sumA += *buf++;
			sumB += sumA;
			--chunk;
		}
		sumA %= 0xFFF1u;
		sumB %= 0xFFF1u;
	}
	return sumA | (sumB << 16);
}
