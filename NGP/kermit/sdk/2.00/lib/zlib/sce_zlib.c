/*
 * NGP/kermit/src/lib/zlib/sce_zlib.c
 *
 * Self-contained Sony sceZlib / sceDeflate inflate implementation
 * (0x81000950..0x810010f4 in manu_updater_peri1.elf).
 */

#include "sce_kernel.h"
#include "sce_zlib.h"

#define DEFLATE_ERR_CORRUPT   (-1)
#define DEFLATE_ERR_OVERFLOW  (-2)
#define MAX_BITS              15
#define MAX_LITLEN_CODES      286
#define MAX_DIST_CODES        30

typedef struct DeflateBitReader {
	const SceUInt8 *ptr;
	SceUInt32       buf;
	int             bits;
} DeflateBitReader;

typedef struct DeflateHuffTree {
	SceUInt16 count[MAX_BITS + 1];
	SceUInt16 symbols[288];
} DeflateHuffTree;

/* RFC 1951 code-length alphabet permutation order (0x8101bbe8) */
static const SceUInt8 kCodeLenOrder[19] = {
	16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

/* RFC 1951 length base & extra bits (symbols 257..285) */
static const SceUInt16 kLenBase[29] = {
	3, 4, 5, 6, 7, 8, 9, 10,
	11, 13, 15, 17, 19, 23, 27, 31,
	35, 43, 51, 59, 67, 83, 99, 115,
	131, 163, 195, 227, 258
};

static const SceUInt8 kLenExtra[29] = {
	0, 0, 0, 0, 0, 0, 0, 0,
	1, 1, 1, 1, 2, 2, 2, 2,
	3, 3, 3, 3, 4, 4, 4, 4,
	5, 5, 5, 5, 0
};

/* RFC 1951 distance base & extra bits (0x8101bba8) */
static const SceUInt16 kDistBase[30] = {
	1, 2, 3, 4, 5, 7, 9, 13,
	17, 25, 33, 49, 65, 97, 129, 193,
	257, 385, 513, 769, 1025, 1537, 2049, 3073,
	4097, 6145, 8193, 12289, 16385, 24577
};

static const SceUInt8 kDistExtra[30] = {
	0, 0, 0, 0, 1, 1, 2, 2,
	3, 3, 4, 4, 5, 5, 6, 6,
	7, 7, 8, 8, 9, 9, 10, 10,
	11, 11, 12, 12, 13, 13
};

static SceUInt32 read_be32(const SceUInt8 *p)
{
	return ((SceUInt32)p[0] << 24) |
	       ((SceUInt32)p[1] << 16) |
	       ((SceUInt32)p[2] << 8) |
	       (SceUInt32)p[3];
}

static SceUInt32 read_bits(DeflateBitReader *br, int n)
{
	SceUInt32 val;

	while (br->bits < n) {
		br->buf |= ((SceUInt32)(*br->ptr++)) << br->bits;
		br->bits += 8;
	}
	val = br->buf & ((1u << n) - 1u);
	br->buf >>= n;
	br->bits -= n;
	return val;
}

static void align_byte(DeflateBitReader *br)
{
	int drop = br->bits & 7;
	br->buf >>= drop;
	br->bits -= drop;
}

static SceUInt8 read_aligned_byte(DeflateBitReader *br)
{
	if (br->bits >= 8) {
		SceUInt8 b = (SceUInt8)(br->buf & 0xFFu);
		br->buf >>= 8;
		br->bits -= 8;
		return b;
	}
	return *br->ptr++;
}

/* 0x81000ea8 / 0x81000ef8: build canonical Huffman decoding tree */
static int build_huffman_tree(DeflateHuffTree *tree, const SceUInt8 *lengths, int numSyms)
{
	SceUInt16 offsets[MAX_BITS + 1];
	int left;
	int i;

	for (i = 0; i <= MAX_BITS; i++)
		tree->count[i] = 0;

	for (i = 0; i < numSyms; i++) {
		if (lengths[i] > MAX_BITS)
			return DEFLATE_ERR_CORRUPT;
		tree->count[lengths[i]]++;
	}

	if (tree->count[0] == numSyms)
		return 0;

	left = 1;
	for (i = 1; i <= MAX_BITS; i++) {
		left <<= 1;
		left -= tree->count[i];
		if (left < 0)
			return DEFLATE_ERR_CORRUPT;
	}

	offsets[1] = 0;
	for (i = 1; i < MAX_BITS; i++)
		offsets[i + 1] = (SceUInt16)(offsets[i] + tree->count[i]);

	for (i = 0; i < numSyms; i++) {
		if (lengths[i] != 0)
			tree->symbols[offsets[lengths[i]]++] = (SceUInt16)i;
	}
	return 0;
}

/* 0x8100108c: build RFC 1951 fixed literal/length and distance trees */
static void build_fixed_trees(DeflateHuffTree *litTree, DeflateHuffTree *distTree)
{
	SceUInt8 lengths[288];
	int i;

	for (i = 0; i < 144; i++)
		lengths[i] = 8;
	for (; i < 256; i++)
		lengths[i] = 9;
	for (; i < 280; i++)
		lengths[i] = 7;
	for (; i < 288; i++)
		lengths[i] = 8;
	(void)build_huffman_tree(litTree, lengths, 288);

	for (i = 0; i < 30; i++)
		lengths[i] = 5;
	(void)build_huffman_tree(distTree, lengths, 30);
}

static int decode_symbol(DeflateBitReader *br, const DeflateHuffTree *tree)
{
	int code = 0;
	int first = 0;
	int index = 0;
	int len;

	for (len = 1; len <= MAX_BITS; len++) {
		int cnt;

		code |= (int)read_bits(br, 1);
		cnt = tree->count[len];
		if (code - cnt < first)
			return tree->symbols[index + (code - first)];
		index += cnt;
		first = (first + cnt) << 1;
		code <<= 1;
	}
	return DEFLATE_ERR_CORRUPT;
}

/* 0x81000950 */
int sceZlibIsValid(const void *src)
{
	const SceUInt8 *p = (const SceUInt8 *)src;
	SceUInt32 hdr = ((SceUInt32)p[0] << 8) | (SceUInt32)p[1];

	return (hdr % 31u) == 0u;
}

/* 0x81000978 */
int sceZlibGetInfo(const void *src, SceUInt8 *outCm, SceUInt8 *outCinfo,
                   SceUInt8 *outFdict, SceUInt32 *outDictId, const void **outData)
{
	const SceUInt8 *p = (const SceUInt8 *)src;
	SceUInt8 cmf = p[0];
	SceUInt8 flg = p[1];
	const SceUInt8 *dataPtr;

	if ((((SceUInt32)cmf << 8) + (SceUInt32)flg) % 31u != 0u)
		return SCE_ZLIB_ERROR_INVALID_FORMAT;

	if (outCm != SCE_NULL)
		*outCm = cmf;
	if (outCinfo != SCE_NULL)
		*outCinfo = flg;

	if ((flg & 0x20u) != 0u) {
		if (outFdict != SCE_NULL)
			*outFdict = 1;
		if (outDictId != SCE_NULL)
			*outDictId = read_be32(p + 2);
		dataPtr = p + 6;
	} else {
		if (outFdict != SCE_NULL)
			*outFdict = 0;
		dataPtr = p + 2;
	}

	if (outData != SCE_NULL)
		*outData = dataPtr;

	return 0;
}

/* 0x81000a42 */
const void *sceZlibGetCompressedData(const void *src)
{
	const void *dataPtr = SCE_NULL;

	if (sceZlibGetInfo(src, SCE_NULL, SCE_NULL, SCE_NULL, SCE_NULL, &dataPtr) < 0)
		return SCE_NULL;
	return dataPtr;
}

/* 0x81000a60 */
int sceDeflateDecompress(void *dst, SceSize dstSize, const void *src, const void **outNext)
{
	DeflateBitReader br;
	DeflateHuffTree litTree;
	DeflateHuffTree distTree;
	DeflateHuffTree codeLenTree;
	SceUInt8 *out = (SceUInt8 *)dst;
	SceUInt8 *outCur = out;
	SceUInt8 *outEnd = out + dstSize;
	int bfinal;

	br.ptr = (const SceUInt8 *)src;
	br.buf = 0;
	br.bits = 0;

	do {
		SceUInt32 btype;

		bfinal = (int)read_bits(&br, 1);
		btype = read_bits(&br, 2);

		if (btype == 0u) {
			SceUInt16 len;
			SceUInt16 nlen;

			align_byte(&br);
			len = (SceUInt16)read_aligned_byte(&br);
			len |= (SceUInt16)((SceUInt16)read_aligned_byte(&br) << 8);
			nlen = (SceUInt16)read_aligned_byte(&br);
			nlen |= (SceUInt16)((SceUInt16)read_aligned_byte(&br) << 8);
			if ((SceUInt16)(len ^ nlen) != 0xFFFFu)
				return DEFLATE_ERR_CORRUPT;
			if ((SceSize)(outEnd - outCur) < (SceSize)len)
				return DEFLATE_ERR_OVERFLOW;
			while (len-- > 0)
				*outCur++ = read_aligned_byte(&br);
		} else if (btype == 1u || btype == 2u) {
			if (btype == 1u) {
				build_fixed_trees(&litTree, &distTree);
			} else {
				int hlit = (int)read_bits(&br, 5) + 257;
				int hdist = (int)read_bits(&br, 5) + 1;
				int hclen = (int)read_bits(&br, 4) + 4;
				SceUInt8 codeLens[19];
				SceUInt8 lengths[MAX_LITLEN_CODES + MAX_DIST_CODES];
				int idx;

				if (hlit > MAX_LITLEN_CODES || hdist > MAX_DIST_CODES)
					return DEFLATE_ERR_CORRUPT;

				sceClibMemset(codeLens, 0, sizeof(codeLens));
				for (idx = 0; idx < hclen; idx++)
					codeLens[kCodeLenOrder[idx]] = (SceUInt8)read_bits(&br, 3);

				if (build_huffman_tree(&codeLenTree, codeLens, 19) < 0)
					return DEFLATE_ERR_CORRUPT;

				idx = 0;
				while (idx < hlit + hdist) {
					int sym = decode_symbol(&br, &codeLenTree);
					int repeat;
					SceUInt8 val;

					if (sym < 0)
						return DEFLATE_ERR_CORRUPT;
					if (sym < 16) {
						lengths[idx++] = (SceUInt8)sym;
					} else {
						if (sym == 16) {
							if (idx == 0)
								return DEFLATE_ERR_CORRUPT;
							val = lengths[idx - 1];
							repeat = (int)read_bits(&br, 2) + 3;
						} else if (sym == 17) {
							val = 0;
							repeat = (int)read_bits(&br, 3) + 3;
						} else {
							val = 0;
							repeat = (int)read_bits(&br, 7) + 11;
						}
						if (idx + repeat > hlit + hdist)
							return DEFLATE_ERR_CORRUPT;
						while (repeat-- > 0)
							lengths[idx++] = val;
					}
				}

				if (lengths[256] == 0)
					return DEFLATE_ERR_CORRUPT;
				if (build_huffman_tree(&litTree, lengths, hlit) < 0)
					return DEFLATE_ERR_CORRUPT;
				if (build_huffman_tree(&distTree, lengths + hlit, hdist) < 0)
					return DEFLATE_ERR_CORRUPT;
			}

			for (;;) {
				int sym = decode_symbol(&br, &litTree);

				if (sym < 0)
					return DEFLATE_ERR_CORRUPT;
				if (sym < 256) {
					if (outCur >= outEnd)
						return DEFLATE_ERR_OVERFLOW;
					*outCur++ = (SceUInt8)sym;
				} else if (sym == 256) {
					break;
				} else {
					int lenIdx = sym - 257;
					int distSym;
					SceUInt32 length;
					SceUInt32 dist;
					const SceUInt8 *copySrc;

					if (lenIdx >= 29)
						return DEFLATE_ERR_CORRUPT;
					length = (SceUInt32)kLenBase[lenIdx];
					if (kLenExtra[lenIdx] != 0)
						length += read_bits(&br, kLenExtra[lenIdx]);

					distSym = decode_symbol(&br, &distTree);
					if (distSym < 0 || distSym >= 30)
						return DEFLATE_ERR_CORRUPT;
					dist = (SceUInt32)kDistBase[distSym];
					if (kDistExtra[distSym] != 0)
						dist += read_bits(&br, kDistExtra[distSym]);

					if (dist > (SceUInt32)(outCur - out))
						return DEFLATE_ERR_CORRUPT;
					if ((SceUInt32)(outEnd - outCur) < length)
						return DEFLATE_ERR_OVERFLOW;

					copySrc = outCur - dist;
					while (length-- > 0)
						*outCur++ = *copySrc++;
				}
			}
		} else {
			return DEFLATE_ERR_CORRUPT;
		}
	} while (!bfinal);

	if (outNext != SCE_NULL) {
		align_byte(&br);
		*outNext = br.ptr - (br.bits >> 3);
	}
	return (int)(outCur - out);
}

/* 0x810009e4 */
int sceZlibDecompressToBuffer(void *dst, SceSize dstSize, const void *src, SceUInt32 *outAdler)
{
	SceUInt8 cmf = 0;
	SceUInt8 flg = 0;
	const void *compData = SCE_NULL;
	const void *afterData = SCE_NULL;
	int ret;

	ret = sceZlibGetInfo(src, &cmf, &flg, SCE_NULL, SCE_NULL, &compData);
	if (ret < 0)
		return ret;

	if ((cmf & 0x0Fu) != 8u || (flg & 0x20u) != 0u)
		return SCE_ZLIB_ERROR_INVALID_HEADER;

	ret = sceDeflateDecompress(dst, dstSize, compData, &afterData);
	if (ret >= 0 && outAdler != SCE_NULL && afterData != SCE_NULL)
		*outAdler = read_be32((const SceUInt8 *)afterData);

	return ret;
}
