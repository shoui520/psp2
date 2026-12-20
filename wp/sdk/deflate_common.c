#include "deflate_i.h"

const uint16_t _sceDeflateFixhuffcodes[64] = {
	0x0809, 0x0800, 0x0808, 0x0810, 0x0818, 0x0820, 0x0828, 0x0830,
	0x0838, 0x0841, 0x0851, 0x0861, 0x0871, 0x0882, 0x08a2, 0x08c2,
	0x08e2, 0x0903, 0x0943, 0x0983, 0x09c3, 0x0a04, 0x0a84, 0x0b04,
	0x0b84, 0x0c05, 0x0d05, 0x0e05, 0x0f05, 0x0ff8, 0x0807, 0x0807,
	0x0000, 0x0001, 0x0002, 0x0003, 0x0004, 0x0006, 0x0008, 0x000c,
	0x0010, 0x0018, 0x0020, 0x0030, 0x0040, 0x0060, 0x0080, 0x00c0,
	0x0100, 0x0180, 0x0200, 0x0300, 0x0400, 0x0600, 0x0800, 0x0c00,
	0x1000, 0x1800, 0x2000, 0x3000, 0x4000, 0x6000, 0xfffb, 0xfffb
};

const uint8_t _sceDeflateLengthOrder[19] = {
	16, 19, 23, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};


int _sceDeflateMakeHuffmanTableLength(deflateInternalData_t *pW)
{
	int code = 0;
	int i;

	for (i = 1; i != 8; ++i) {
		unsigned int flags = pW->u.s.flags[i];

		if (flags != 0) {
			pW->u.s.flags[i] = 0;
			do {
				int sym = __builtin_clz(flags);
				int pos;
				int entry = i + sym * 8;

				flags -= 0x80000000u >> sym;
				pos = code;
				code += 128 >> i;
				do {
					unsigned int index;
					__asm__("rbit %0, %1" : "=r"(index) : "r"((unsigned int)pos << 25));
					pW->tail.s.sym.len[index] = entry;
				} while (++pos < code);
			} while (flags != 0);
		}
	}
	return code - 128;
}

int _sceDeflateMakeHuffmanTable(deflateInternalData_t *pW)
{
	count_t *count = pW->u.s.count;
	unsigned char *pLen = pW->u.s.len;
	int pos = 0;
	int code = 0;
	int minlen = 0;
	int bitLen;
	int i;

	for (bitLen = 1; bitLen < 16; bitLen++) {
		int c = count[bitLen - 1].i;

		count[bitLen - 1].p = &pW->tail.s.sym.lit[pos];
		if (c != 0) {
			pos += c;
			if (minlen == 0)
				minlen = bitLen;
			code += c << (15 - bitLen);
		}
		if (bitLen <= 8) {
			pW->tail.s.litmaxcode[bitLen - 1] = (uint16_t)code;
		} else {
			pW->litmaxinfo[bitLen - 9] =
				(uint16_t)((code >> (15 - bitLen)) - pos - 330) |
				(((unsigned int)code << 17) - 0x10000u);
		}
	}
	if (code != 0x8000)
		return -1;
	for (i = 0; i < 256; i++) {
		int len = pLen[i];

		if (len != 0) {
			len--;
			*count[len].p++ = (int16_t)i;
		}
	}
	for (; i < 286; i++) {
		int len = pLen[i];

		if (len != 0) {
			len--;
			*count[len].p++ = _sceDeflateFixhuffcodes[i - 256];
		}
	}
	pW->dist.d.distsym[1] = -1;
	pW->dist.d.distsym[0] = -1;
	int distMinLen = 0;
	int distCode = 0;
	int distPos = 0;

	for (bitLen = 1; bitLen < 16; bitLen++) {
		unsigned int flags = pW->u.s.flags[bitLen];
		int diff = distCode - (distPos << (15 - bitLen));

		if (flags != 0) {
			uint16_t *pDistsym;

			if (diff == 0)
				distMinLen = bitLen;
			pDistsym = &pW->dist.d.distsym[distPos];
			do {
				int sym = __builtin_clz(flags);

				flags -= 0x80000000u >> sym;
				distPos++;
				distCode += 1 << (15 - bitLen);
				*pDistsym++ = _sceDeflateFixhuffcodes[32 + sym];
			} while (flags != 0);
		}
		if (distMinLen != 0) {
			pW->dist.d.distmaxinfo[14 + distMinLen - bitLen] =
				((distCode << 17) - 0x10000) | diff;
		}
	}
	if (distMinLen > 1)
		pW->dist.d.distmaxinfo[distMinLen - 2] = -1;
	uint32_t topInfo;

	if (distPos <= 1) {
		topInfo = 0xffff0001u;
	} else {
		topInfo = distMinLen | pW->dist.d.distmaxinfo[14];
		distPos = 2;
	}
	if (distCode != (distPos << 14))
		return -1;
	pW->dist.d.distmaxinfo[14] = topInfo;
	return minlen;
}

int _sceDeflateMakeHuffmanFixcode(deflateInternalData_t *pW)
{
	const uint32_t *src = (const uint32_t *)(const void *)_sceDeflateFixhuffcodes;
	uint32_t *dst;
	unsigned int idx;

	dst = (uint32_t *)(void *)pW->tail.lit_fix;
	for (idx = 0; idx < 12; idx++)
		dst[idx] = src[idx];
	for (idx = 0; idx < 144; idx++) {
		pW->tail.lit_fix[144 + idx] = (uint16_t)(112 + idx);
		pW->tail.lit_fix[24 + idx] = (uint16_t)idx;
	}
	dst = (uint32_t *)(void *)&pW->tail.lit_fix[168];
	for (idx = 0; idx < 4; idx++)
		dst[idx] = src[12 + idx];
	dst = (uint32_t *)(void *)pW->dist.distsym_fix;
	for (idx = 0; idx < 16; idx++)
		dst[idx] = src[16 + idx];
	pW->tail.s.litmaxcode[6] = 6144;
	pW->tail.s.litmaxcode[7] = 25600;
	pW->litmaxinfo[0] = (uint32_t)-106;
	pW->dist.d.distmaxinfo[14] = (uint32_t)-65531;
	return 7;
}
