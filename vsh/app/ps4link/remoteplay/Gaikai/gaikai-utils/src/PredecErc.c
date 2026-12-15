#include "PredecErc.h"
#include "heap.h"

#include <stdio.h>
#include <string.h>

typedef struct Bitstream {
	uint8_t *start;
	uint8_t *cur;
	uint8_t byte;
	int bitPos;
} Bitstream;

typedef struct NalUnit {
	int nalUnitType;
	int nalRefIdc;
	int longStartcode;
	uint8_t *data;
} NalUnit;

typedef struct SliceHeader {
	int firstMbInSlice;
	int sliceType;
	int frameNum;
	int idrPicId;
	int picOrderCntLsb;
} SliceHeader;

typedef struct CabacEncoder {
	int low;
	int range;
	int firstBitFlag;
	int bitsOutstanding;
	Bitstream *bs;
	uint8_t state[89];
	uint8_t mps[89];
} CabacEncoder;

static const int8_t s_cabacCtxInit[2][89][2] = {
	{
		{20, -15}, {2, 54}, {3, 74}, {20, -15}, {2, 54}, {3, 74}, {-28, 127}, {-23, 104},
		{-6, 53}, {-1, 54}, {7, 51}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
		{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
		{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
		{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
		{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
		{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
		{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 41}, {0, 63}, {0, 63}, {0, 63},
		{-9, 83}, {4, 86}, {0, 97}, {-7, 72}, {13, 41}, {3, 62}, {0, 11}, {1, 55},
		{0, 69}, {-17, 127}, {-13, 102}, {0, 82}, {-7, 74}, {-21, 107}, {-27, 127}, {-31, 127},
		{-24, 127}, {-18, 95}, {-27, 127}, {-21, 114}, {-30, 127}, {-17, 123}, {-12, 115}, {-16, 122},
		{-11, 115}
	},
	{
		{20, -15}, {2, 54}, {3, 74}, {20, -15}, {2, 54}, {3, 74}, {-28, 127}, {-23, 104},
		{-6, 53}, {-1, 54}, {7, 51}, {23, 33}, {23, 2}, {21, 0}, {1, 9}, {0, 49},
		{-37, 118}, {5, 57}, {-13, 78}, {-11, 65}, {1, 62}, {12, 49}, {-4, 73}, {17, 50},
		{18, 64}, {9, 43}, {29, 0}, {26, 67}, {16, 90}, {9, 104}, {-46, 127}, {-20, 104},
		{1, 67}, {-13, 78}, {-11, 65}, {1, 62}, {-6, 86}, {-17, 95}, {-6, 61}, {9, 45},
		{-3, 69}, {-6, 81}, {-11, 96}, {6, 55}, {7, 67}, {-5, 86}, {2, 88}, {0, 58},
		{-3, 76}, {-10, 94}, {5, 54}, {4, 69}, {-3, 81}, {0, 88}, {-7, 67}, {-5, 74},
		{-4, 74}, {-5, 80}, {-7, 72}, {1, 58}, {0, 41}, {0, 63}, {0, 63}, {0, 63},
		{-9, 83}, {4, 86}, {0, 97}, {-7, 72}, {13, 41}, {3, 62}, {0, 45}, {-4, 78},
		{-3, 96}, {-27, 126}, {-28, 98}, {-25, 101}, {-23, 67}, {-28, 82}, {-20, 94}, {-16, 83},
		{-22, 110}, {-21, 91}, {-18, 102}, {-13, 93}, {-29, 127}, {-7, 92}, {-5, 89}, {-7, 96},
		{-13, 108}
	}
};

static const uint8_t s_rangeTabLps[64][4] = {
	{128, 176, 208, 240}, {128, 167, 197, 227}, {128, 158, 187, 216}, {123, 150, 178, 205},
	{116, 142, 169, 195}, {111, 135, 160, 185}, {105, 128, 152, 175}, {100, 122, 144, 166},
	{95, 116, 137, 158}, {90, 110, 130, 150}, {85, 104, 123, 142}, {81, 99, 117, 135},
	{77, 94, 111, 128}, {73, 89, 105, 122}, {69, 85, 100, 116}, {66, 80, 95, 110},
	{62, 76, 90, 104}, {59, 72, 86, 99}, {56, 69, 81, 94}, {53, 65, 77, 89},
	{51, 62, 73, 85}, {48, 59, 69, 80}, {46, 56, 66, 76}, {43, 53, 63, 72},
	{41, 50, 59, 69}, {39, 48, 56, 65}, {37, 45, 54, 62}, {35, 43, 51, 59},
	{33, 41, 48, 56}, {32, 39, 46, 53}, {30, 37, 43, 50}, {29, 35, 41, 48},
	{27, 33, 39, 45}, {26, 31, 37, 43}, {24, 30, 35, 41}, {23, 28, 33, 39},
	{22, 27, 32, 37}, {21, 26, 30, 35}, {20, 24, 29, 33}, {19, 23, 27, 31},
	{18, 22, 26, 30}, {17, 21, 25, 28}, {16, 20, 23, 27}, {15, 19, 22, 25},
	{14, 18, 21, 24}, {14, 17, 20, 23}, {13, 16, 19, 22}, {12, 15, 18, 21},
	{12, 14, 17, 20}, {11, 14, 16, 19}, {11, 13, 15, 18}, {10, 12, 15, 17},
	{10, 12, 14, 16}, {9, 11, 13, 15}, {9, 11, 12, 14}, {8, 10, 12, 14},
	{8, 9, 11, 13}, {7, 9, 11, 12}, {7, 9, 10, 12}, {7, 8, 10, 11},
	{6, 8, 9, 11}, {6, 7, 9, 10}, {6, 7, 8, 9}, {2, 2, 2, 2}
};

static const uint8_t s_transIdxMps[64] = {
	1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
	17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32,
	33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48,
	49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 62, 63
};

static const uint8_t s_transIdxLps[64] = {
	0, 0, 1, 2, 2, 4, 4, 5, 6, 7, 8, 9, 9, 11, 11, 12,
	13, 13, 15, 15, 16, 16, 18, 18, 19, 19, 21, 21, 22, 22, 23, 24,
	24, 25, 26, 26, 27, 27, 28, 29, 29, 30, 30, 30, 31, 32, 32, 33,
	33, 33, 34, 34, 35, 35, 35, 36, 36, 36, 37, 37, 37, 38, 38, 63
};

static inline __attribute__((always_inline)) int bs_read_bit(Bitstream *bs)
{
	int bit = (bs->byte >> bs->bitPos) & 1;
	if (bs->bitPos == 0) {
		bs->cur++;
		if (bs->cur > bs->start + 2 && bs->cur[-2] == 0 && bs->cur[-1] == 0 && bs->cur[0] == 3) {
			bs->cur[-1] = 0;
			bs->cur[0] = 0;
			bs->cur++;
		}
		bs->byte = *bs->cur;
		bs->bitPos = 8;
	}
	bs->bitPos--;
	return bit;
}

static inline __attribute__((always_inline)) int bs_read_bits(Bitstream *bs, int count)
{
	int val = 0;
	while (count > 0) {
		val = (val << 1) | bs_read_bit(bs);
		count--;
	}
	return val;
}

static inline __attribute__((always_inline)) void bs_write_bit(Bitstream *bs, int bit)
{
	bs->byte = (uint8_t)((bs->byte << 1) | bit);
	if (bs->bitPos == 0) {
		if (bs->cur >= bs->start + 2 && bs->byte <= 3 && bs->cur[-1] == 0 && bs->cur[-2] == 0) {
			*bs->cur++ = 3;
		}
		*bs->cur++ = bs->byte;
		bs->byte = 0;
		bs->bitPos = 8;
	}
	bs->bitPos--;
}

static inline __attribute__((always_inline)) void bs_write_bits(Bitstream *bs, int val, int count)
{
	while (count > 0) {
		count--;
		bs_write_bit(bs, (val >> count) & 1);
	}
}

static inline __attribute__((always_inline)) void bs_write_ue(Bitstream *bs, int val)
{
	int codeNum = val + 1;
	int len = 2 * (31 - __builtin_clz((unsigned int)(codeNum | 1))) + 1;
	bs_write_bits(bs, codeNum, len);
}

static inline __attribute__((always_inline)) int read_nal_header(uint8_t *data, NalUnit *nal, Bitstream *bs)
{
	uint8_t *p = data;
	if (p[0] == 0 && p[1] == 0 && p[2] == 0 && p[3] == 1) {
		nal->nalUnitType = p[4] & 0x1F;
		nal->nalRefIdc = p[4] >> 5;
		nal->data = p + 5;
	} else if (p[0] == 0 && p[1] == 0 && p[2] == 1) {
		nal->nalUnitType = p[3] & 0x1F;
		nal->nalRefIdc = p[3] >> 5;
		nal->data = p + 4;
	} else {
		fprintf(stderr, "Startcode missing from packet!\n");
		return -1;
	}
	bs->start = nal->data;
	bs->cur = nal->data;
	bs->byte = *nal->data;
	bs->bitPos = 7;
	return 0;
}

static inline __attribute__((always_inline)) int init_write_nal(NalUnit *nal, Bitstream *bs, uint8_t *buf, int longStartcode)
{
	bs->start = buf;
	bs->cur = buf;
	bs->byte = 0;
	bs->bitPos = 7;
	nal->longStartcode = longStartcode;
	nal->data = buf;
	*bs->cur++ = 0;
	*bs->cur++ = 0;
	if (nal->longStartcode)
		*bs->cur++ = 0;
	*bs->cur++ = 1;
	*bs->cur++ = (uint8_t)(nal->nalUnitType + (nal->nalRefIdc << 5));
	return 0;
}

__attribute__((noinline)) static int read_ue(Bitstream *bs)
{
	int leadingZeros = -1;
	int bit;
	do {
		if (leadingZeros > 16)
			break;
		bit = bs_read_bit(bs);
		leadingZeros++;
	} while (bit == 0);

	int val = 0;
	int i;
	for (i = leadingZeros; i != 0; --i) {
		val = (val << 1) | bs_read_bit(bs);
	}
	return (1 << leadingZeros) + val - 1;
}

__attribute__((noinline)) static int parse_sps(PredecErcSps *sps, Bitstream *bs)
{
	int profileIdc = bs_read_bits(bs, 8);
	bs_read_bit(bs);
	bs_read_bit(bs);
	bs_read_bit(bs);
	bs_read_bit(bs);
	bs_read_bits(bs, 4);
	bs_read_bits(bs, 8);
	read_ue(bs);

	if (profileIdc >= 100) {
		sps->chromaFormatIdc = read_ue(bs);
		if (sps->chromaFormatIdc != 1) {
			fprintf(stderr, "chroma_format_idc != 1 (%d) not supported.\n", sps->chromaFormatIdc);
			return -1;
		}
		int bitDepthLuma = read_ue(bs);
		if (bitDepthLuma != 0) {
			fprintf(stderr, "bit_depth_luma != 8 (%d) not supported.\n", bitDepthLuma + 8);
			return -1;
		}
		int bitDepthChroma = read_ue(bs);
		if (bitDepthChroma != 0) {
			fprintf(stderr, "bit_depth_chroma != 8 (%d) not supported.\n", bitDepthChroma + 8);
			return -1;
		}
		bs_read_bit(bs);
		int seqScalingMatrixPresent = bs_read_bit(bs);
		if (seqScalingMatrixPresent != 0) {
			fprintf(stderr, "Custom quantization matrices not supported.\n");
			return -1;
		}
	}

	sps->log2MaxFrameNum = read_ue(bs) + 4;
	if (sps->log2MaxFrameNum < 4 || sps->log2MaxFrameNum > 16) {
		fprintf(stderr, "log2_max_frame_num invalid (%d)\n", sps->log2MaxFrameNum);
		return -1;
	}

	sps->pocType = read_ue(bs);
	if (sps->pocType != 0 && sps->pocType != 2) {
		fprintf(stderr, "poc_type != 0,2 (%d) not supported.\n", sps->pocType);
		return -1;
	}

	int log2MaxPocLsbMinus4 = 0;
	if (sps->pocType == 0)
		log2MaxPocLsbMinus4 = read_ue(bs);
	sps->log2MaxPocLsb = log2MaxPocLsbMinus4 + 4;
	if (sps->log2MaxPocLsb < 4 || sps->log2MaxPocLsb > 16) {
		fprintf(stderr, "log2_max_poc_lsb invalid (%d)\n", sps->log2MaxPocLsb);
		return -1;
	}

	read_ue(bs);
	bs_read_bit(bs);
	sps->widthInMbs = read_ue(bs) + 1;
	sps->heightInMbs = read_ue(bs) + 1;
	if (sps->widthInMbs <= 0 || sps->heightInMbs <= 0 || sps->widthInMbs >= 256 || sps->heightInMbs >= 256) {
		fprintf(stderr, "macroblock resolution invalid (%d mbs x %d mbs)\n", sps->widthInMbs, sps->heightInMbs);
		return -1;
	}

	int frameMbsOnlyFlag = bs_read_bit(bs);
	if (!frameMbsOnlyFlag) {
		fprintf(stderr, "Interlaced mode not supported.\n");
		return -1;
	}
	return 0;
}

__attribute__((noinline)) static void cabac_put_bit(CabacEncoder *cabac, int bit)
{
	if (cabac->firstBitFlag) {
		cabac->firstBitFlag = 0;
	} else {
		bs_write_bit(cabac->bs, bit);
	}
	while (cabac->bitsOutstanding > 0) {
		bs_write_bit(cabac->bs, 1 - bit);
		cabac->bitsOutstanding--;
	}
}

static inline __attribute__((always_inline)) void cabac_renorm(CabacEncoder *cabac)
{
	while (cabac->range < 256) {
		if (cabac->low < 256) {
			cabac_put_bit(cabac, 0);
		} else if (cabac->low >= 512) {
			cabac->low -= 512;
			cabac_put_bit(cabac, 1);
		} else {
			cabac->low -= 256;
			cabac->bitsOutstanding++;
		}
		cabac->range <<= 1;
		cabac->low <<= 1;
	}
}

static inline __attribute__((always_inline)) void cabac_init(CabacEncoder *cabac, Bitstream *bs, int sliceQp, int isPSlice)
{
	cabac->low = 0;
	cabac->range = 510;
	cabac->firstBitFlag = 1;
	cabac->bitsOutstanding = 0;
	cabac->bs = bs;

	int i;
	for (i = 0; i < 89; ++i) {
		int preCtxState = ((s_cabacCtxInit[isPSlice][i][0] * sliceQp) >> 4) + s_cabacCtxInit[isPSlice][i][1];
		if (preCtxState < 1)
			preCtxState = 1;
		else if (preCtxState > 126)
			preCtxState = 126;

		if (preCtxState <= 63) {
			cabac->state[i] = (uint8_t)(63 - preCtxState);
			cabac->mps[i] = 0;
		} else {
			cabac->state[i] = (uint8_t)(preCtxState - 64);
			cabac->mps[i] = 1;
		}
	}
}

static inline __attribute__((always_inline)) void cabac_encode_bin(CabacEncoder *cabac, int ctxIdx, int binVal)
{
	int rangeLps = s_rangeTabLps[cabac->state[ctxIdx]][(cabac->range >> 6) & 3];
	cabac->range -= rangeLps;
	if (binVal != cabac->mps[ctxIdx]) {
		cabac->low += cabac->range;
		cabac->range = rangeLps;
		if (cabac->state[ctxIdx] == 0)
			cabac->mps[ctxIdx] = (uint8_t)(1 - cabac->mps[ctxIdx]);
		cabac->state[ctxIdx] = s_transIdxLps[cabac->state[ctxIdx]];
	} else {
		cabac->state[ctxIdx] = s_transIdxMps[cabac->state[ctxIdx]];
	}
	cabac_renorm(cabac);
}

static inline __attribute__((always_inline)) void cabac_encode_terminate(CabacEncoder *cabac, int binVal)
{
	cabac->range -= 2;
	if (binVal) {
		cabac->low += cabac->range;
		cabac->range = 2;
	}
	cabac_renorm(cabac);
}

__attribute__((noinline)) static void cabac_flush(CabacEncoder *cabac)
{
	cabac->range -= 2;
	cabac->low += cabac->range;
	cabac->range = 2;
	cabac_renorm(cabac);
	cabac_put_bit(cabac, (cabac->low >> 9) & 1);
	bs_write_bits(cabac->bs, ((cabac->low >> 7) & 2) | 1, 2);
	while (cabac->bs->bitPos != 7) {
		bs_write_bit(cabac->bs, 0);
	}
	cabac->bs->cur[0] = 0;
	cabac->bs->cur[1] = 0;
	cabac->bs->cur[2] = 1;
}

PredecErc *predec_erc_init(uint8_t *spsData, uint8_t *ppsData)
{
	PredecErc *erc = (PredecErc *)gk_malloc(sizeof(PredecErc));
	if (!erc) {
		fprintf(stderr, "Allocating predec_erc failed!\n");
		return 0;
	}
	erc->cachedSkipFrame = 0;

	NalUnit nal;
	Bitstream bs;
	if (read_nal_header(spsData, &nal, &bs) < 0) {
		fprintf(stderr, "Error reading input SPS!\n");
		predec_erc_free(erc);
		return 0;
	}
	if (nal.nalUnitType != 7) {
		fprintf(stderr, "SPS packet does not contain an SPS!\n");
		predec_erc_free(erc);
		return 0;
	}
	if (parse_sps(&erc->sps, &bs) < 0) {
		fprintf(stderr, "Error parsing input SPS!\n");
		predec_erc_free(erc);
		return 0;
	}

	if (read_nal_header(ppsData, &nal, &bs) < 0) {
		fprintf(stderr, "Error reading input PPS!\n");
		predec_erc_free(erc);
		return 0;
	}
	if (nal.nalUnitType != 8) {
		fprintf(stderr, "PPS packet does not contain a PPS!\n");
		predec_erc_free(erc);
		return 0;
	}

	read_ue(&bs);
	read_ue(&bs);
	erc->pps.entropyCodingModeFlag = bs_read_bit(&bs);
	if (bs_read_bit(&bs) != 0) {
		fprintf(stderr, "Pic order not supported.\n");
		fprintf(stderr, "Error parsing input PPS!\n");
		predec_erc_free(erc);
		return 0;
	}
	if (read_ue(&bs) != 0) {
		fprintf(stderr, "Slice groups not supported.\n");
		fprintf(stderr, "Error parsing input PPS!\n");
		predec_erc_free(erc);
		return 0;
	}
	read_ue(&bs);
	read_ue(&bs);
	erc->pps.weightedPredFlag = bs_read_bit(&bs);
	bs_read_bits(&bs, 2);

	int qpCode = read_ue(&bs);
	int qpDelta = qpCode >> 1;
	if ((qpCode & 1) == 0)
		qpDelta = -qpDelta;
	erc->pps.initQp = qpDelta + 26;
	if (erc->pps.initQp < 0 || erc->pps.initQp > 51) {
		fprintf(stderr, "init_qp invalid (%d)\n", erc->pps.initQp);
		fprintf(stderr, "Error parsing input PPS!\n");
		predec_erc_free(erc);
		return 0;
	}
	read_ue(&bs);
	read_ue(&bs);
	erc->pps.deblockingFilterControlPresentFlag = bs_read_bit(&bs);

	int totalMbs = erc->sps.widthInMbs * erc->sps.heightInMbs;
	erc->cachedSkipFrame = (uint8_t *)gk_malloc((totalMbs >> 4) + 100);
	if (!erc->cachedSkipFrame) {
		fprintf(stderr, "Allocating cached skip frame failed!\n");
		predec_erc_free(erc);
		return 0;
	}

	if (erc->pps.entropyCodingModeFlag) {
		Bitstream skipBs;
		skipBs.start = erc->cachedSkipFrame;
		skipBs.cur = erc->cachedSkipFrame;
		skipBs.byte = *erc->cachedSkipFrame;
		skipBs.bitPos = 7;

		CabacEncoder cabac;
		cabac_init(&cabac, &skipBs, erc->pps.initQp, 1);
		cabac_encode_bin(&cabac, 11, 1);
		int i;
		for (i = 1; i < totalMbs; ++i) {
			cabac_encode_terminate(&cabac, 0);
			cabac_encode_bin(&cabac, 11, 1);
		}
		cabac_flush(&cabac);
		erc->cachedSkipFrameSize = (int)(skipBs.cur - skipBs.start);
	}
	return erc;
}

void predec_erc_free(PredecErc *erc)
{
	if (erc->cachedSkipFrame)
		gk_free(erc->cachedSkipFrame);
	gk_free(erc);
}

__attribute__((noinline)) static int parse_slice_header(SliceHeader *sh, const NalUnit *nal, const PredecErcSps *sps, Bitstream *bs)
{
	sh->firstMbInSlice = read_ue(bs);
	sh->sliceType = read_ue(bs);
	if (sh->sliceType < 0 || sh->sliceType > 9) {
		fprintf(stderr, "slice_type invalid (%d)\n", sh->sliceType);
		return -1;
	}
	if (sh->sliceType > 4)
		sh->sliceType -= 5;
	read_ue(bs);
	sh->frameNum = bs_read_bits(bs, sps->log2MaxFrameNum);
	if (nal->nalUnitType == 5)
		sh->idrPicId = read_ue(bs);
	if (sps->pocType == 0)
		sh->picOrderCntLsb = bs_read_bits(bs, sps->log2MaxPocLsb);
	return 0;
}

__attribute__((noinline)) static void write_conceal_slice(const PredecErc *erc, const SliceHeader *sh,
	const PredecErcSps *sps, const PredecErcPps *pps, const NalUnit *nal, Bitstream *bs, int mbCount)
{
	bs_write_ue(bs, sh->firstMbInSlice);
	bs_write_ue(bs, sh->sliceType + 5);
	bs_write_ue(bs, 0);
	bs_write_bits(bs, sh->frameNum, sps->log2MaxFrameNum);
	if (nal->nalUnitType == 5)
		bs_write_ue(bs, sh->idrPicId);
	if (sps->pocType == 0)
		bs_write_bits(bs, sh->picOrderCntLsb, sps->log2MaxPocLsb);
	if (sh->sliceType == 0) {
		bs_write_bit(bs, 1);
		bs_write_ue(bs, 0);
	}
	if (sh->sliceType != 2)
		bs_write_bit(bs, 0);
	if (pps->weightedPredFlag && sh->sliceType == 0) {
		bs_write_ue(bs, 0);
		bs_write_ue(bs, 0);
		bs_write_bit(bs, 0);
		bs_write_bit(bs, 0);
	}
	if (nal->nalUnitType == 5) {
		bs_write_bit(bs, 0);
		bs_write_bit(bs, 0);
	} else if (nal->nalRefIdc != 0) {
		bs_write_bit(bs, 0);
	}
	if (pps->entropyCodingModeFlag && sh->sliceType != 2)
		bs_write_ue(bs, 0);
	bs_write_ue(bs, 0);
	if (pps->deblockingFilterControlPresentFlag)
		bs_write_ue(bs, 1);

	if (pps->entropyCodingModeFlag) {
		while (bs->bitPos != 7)
			bs_write_bit(bs, 1);

		int totalMbs = sps->widthInMbs * sps->heightInMbs;
		if (mbCount == totalMbs && sh->sliceType == 0) {
			memcpy(bs->cur, erc->cachedSkipFrame, (size_t)erc->cachedSkipFrameSize);
			bs->cur += erc->cachedSkipFrameSize;
			return;
		}

		CabacEncoder cabac;
		cabac_init(&cabac, bs, pps->initQp, sh->sliceType == 0 ? 1 : 0);
		if (sh->sliceType == 2) {
			int curMb = sh->firstMbInSlice;
			int mbX = curMb % sps->widthInMbs;
			int i;
			for (i = 0; i < mbCount; ++i) {
				int leftAvail = (mbX > 0) && (curMb != sh->firstMbInSlice);
				int topAvail = curMb >= sh->firstMbInSlice + sps->widthInMbs;
				if (curMb != sh->firstMbInSlice)
					cabac_encode_terminate(&cabac, 0);
				cabac_encode_bin(&cabac, 3 + leftAvail + topAvail, 1);
				cabac_encode_terminate(&cabac, 0);
				cabac_encode_bin(&cabac, 6, 0);
				cabac_encode_bin(&cabac, 7, 0);
				cabac_encode_bin(&cabac, 9, 1);
				cabac_encode_bin(&cabac, 10, 0);
				cabac_encode_bin(&cabac, 64, 0);
				cabac_encode_bin(&cabac, 60, 0);
				cabac_encode_bin(&cabac, 85 + (!leftAvail) + 2 * (!topAvail), 0);
				curMb++;
				mbX++;
				if (mbX == sps->widthInMbs)
					mbX = 0;
			}
		} else {
			cabac_encode_bin(&cabac, 11, 1);
			int i;
			for (i = 1; i < mbCount; ++i) {
				cabac_encode_terminate(&cabac, 0);
				cabac_encode_bin(&cabac, 11, 1);
			}
		}
		cabac_flush(&cabac);
	} else {
		if (sh->sliceType == 2) {
			int i;
			for (i = 0; i < mbCount; ++i) {
				bs_write_ue(bs, 3);
				bs_write_ue(bs, 0);
				bs_write_ue(bs, 0);
				bs_write_bit(bs, 1);
			}
		} else {
			bs_write_ue(bs, mbCount);
		}
		bs_write_bit(bs, 1);
		while (bs->bitPos != 7)
			bs_write_bit(bs, 0);
		bs->cur[0] = 0;
		bs->cur[1] = 0;
		bs->cur[2] = 1;
	}
}

int predec_erc_conceal(PredecErc *erc, uint8_t **packets, int *packetSizes, int *mbCounts, int packetCount)
{
	NalUnit nal;
	nal.nalUnitType = 0;
	nal.nalRefIdc = 0;
	nal.longStartcode = 0;
	nal.data = 0;

	if (packetCount <= 0) {
		fprintf(stderr, "predec_erc_conceal requires at least one packet!\n");
		return -1;
	}

	int lastMb = -1;
	SliceHeader sh;
	int i;
	for (i = 0; i < packetCount; ++i) {
		if (packetSizes[i] == 0) {
			if (i < packetCount - 1)
				continue;
			if (lastMb == -1) {
				fprintf(stderr, "Predec_erc does not support concealing whole lost frames!\n");
				return -1;
			}
			int totalMbs = erc->sps.widthInMbs * erc->sps.heightInMbs;
			int missingMbs = totalMbs - (lastMb + 1);
			NalUnit outNal = nal;
			SliceHeader outSh = sh;
			outSh.firstMbInSlice = lastMb + 1;
			uint8_t *buf = (uint8_t *)gk_malloc((size_t)(missingMbs + 500));
			if (!buf) {
				fprintf(stderr, "Allocation of packet failed!\n");
				fprintf(stderr, "Concealing lost packet failed!\n");
				return -1;
			}
			Bitstream outBs;
			init_write_nal(&outNal, &outBs, buf, 0);
			write_conceal_slice(erc, &outSh, &erc->sps, &erc->pps, &outNal, &outBs, missingMbs);
			packets[i] = outBs.start;
			packetSizes[i] = (int)(outBs.cur - outBs.start);
			mbCounts[i] = missingMbs;
		}

		Bitstream bs;
		if (read_nal_header(packets[i], &nal, &bs) < 0) {
			fprintf(stderr, "Reading packet data failed!\n");
			return -1;
		}
		if (nal.nalUnitType != 1 && nal.nalUnitType != 5) {
			fprintf(stderr, "Packet does not contain a slice!\n");
			return -1;
		}
		parse_slice_header(&sh, &nal, &erc->sps, &bs);
		if (lastMb != sh.firstMbInSlice - 1) {
			if (i == 0 || packetSizes[i - 1] != 0) {
				fprintf(stderr, "Macroblocks missing, but no missing packet!\n");
				return -1;
			}
			int missingMbs = sh.firstMbInSlice - (lastMb + 1);
			NalUnit outNal = nal;
			SliceHeader outSh = sh;
			outSh.firstMbInSlice = lastMb + 1;
			uint8_t *buf = (uint8_t *)gk_malloc((size_t)(missingMbs + 500));
			if (!buf) {
				fprintf(stderr, "Allocation of packet failed!\n");
				fprintf(stderr, "Concealing lost packet failed!\n");
				return -1;
			}
			Bitstream outBs;
			init_write_nal(&outNal, &outBs, buf, lastMb == -1);
			write_conceal_slice(erc, &outSh, &erc->sps, &erc->pps, &outNal, &outBs, missingMbs);
			packets[i - 1] = outBs.start;
			packetSizes[i - 1] = (int)(outBs.cur - outBs.start);
			mbCounts[i - 1] = missingMbs;
		}
		lastMb = sh.firstMbInSlice + mbCounts[i] - 1;
	}
	return 0;
}

int predec_erc_get_log2_max_frame_num(const PredecErc *erc)
{
	return erc->sps.log2MaxFrameNum;
}

int predec_erc_get_frame_num(const PredecErc *erc, uint8_t *packet, int *outNalUnitType)
{
	NalUnit nal;
	Bitstream bs;
	if (read_nal_header(packet, &nal, &bs) < 0) {
		fprintf(stderr, "Reading packet data failed!\n");
		return -1;
	}
	if (nal.nalUnitType == 1 || nal.nalUnitType == 5) {
		SliceHeader sh;
		parse_slice_header(&sh, &nal, &erc->sps, &bs);
		*outNalUnitType = nal.nalUnitType;
		return sh.frameNum;
	}
	return -1;
}

int predec_erc_conceal_frame(PredecErc *erc, int frameNum, uint8_t **outPacket, int *outSize, int *outMbCount, int isNonRef)
{
	if (erc->sps.pocType == 0 && erc->sps.log2MaxFrameNum < erc->sps.log2MaxPocLsb) {
		fprintf(stderr, "Warning: max poc lsb exceeds max frame num, concealing may be incorrect");
		return -1;
	}

	int pocLsb = (2 * frameNum) % (1 << erc->sps.log2MaxPocLsb);
	int totalMbs = erc->sps.widthInMbs * erc->sps.heightInMbs;

	NalUnit nal;
	nal.nalUnitType = 1;
	nal.nalRefIdc = isNonRef ? 0 : 2;
	nal.longStartcode = 1;
	nal.data = 0;

	SliceHeader sh;
	sh.firstMbInSlice = 0;
	sh.sliceType = 0;
	sh.frameNum = frameNum;
	sh.idrPicId = 0;
	sh.picOrderCntLsb = pocLsb;

	uint8_t *buf = (uint8_t *)gk_malloc((size_t)(totalMbs + 500));
	if (!buf) {
		fprintf(stderr, "Allocation of packet failed!\n");
		fprintf(stderr, "Concealing lost frame failed!\n");
		return -1;
	}
	Bitstream bs;
	init_write_nal(&nal, &bs, buf, 1);
	write_conceal_slice(erc, &sh, &erc->sps, &erc->pps, &nal, &bs, totalMbs);
	*outPacket = bs.start;
	*outSize = (int)(bs.cur - bs.start);
	*outMbCount = totalMbs;
	return 0;
}
