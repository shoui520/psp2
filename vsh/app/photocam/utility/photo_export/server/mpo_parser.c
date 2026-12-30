/*
 * MPO (Multi-Picture Format) and JPEG APP1/APP2 TIFF/IFD parser linked into ScePhotoExport.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "mpo_parser.h"

extern void *sce_paf_memset(void *dst, int c, size_t n);
extern void *sce_paf_memcpy(void *dst, const void *src, size_t n);
extern int sce_paf_memcmp(const void *lhs, const void *rhs, size_t n);
extern SceUID sceIoOpen(const char *file, int flags, int mode);
extern int sceIoClose(SceUID fd);
extern int sceIoLseek32(SceUID fd, int offset, int whence);
extern SceSSize sceIoRead(SceUID fd, void *data, SceSize size);

#define MPO_ERR_OK		0
#define MPO_ERR_EOF		((int)0x80000001)
#define MPO_ERR_PARSE		((int)0x80000002)
#define MPO_ERR_MEMORY		((int)0x80000003)
#define MPO_ERR_INVALID_ARG	((int)0x80000004)
#define MPO_ERR_OUT_OF_RANGE	((int)0x80000005)
#define MPO_ERR_OPEN_FAILED	((int)0x80000006)
#define MPO_ERR_CLOSE_FAILED	((int)0x80000007)
#define MPO_ERR_NOT_JPEG	((int)0x80000008)
#define MPO_ERR_BAD_MARKER	((int)0x80000009)
#define MPO_ERR_BAD_TIFF	((int)0x8000000A)
#define MPO_ERR_NO_MPF		((int)0x8000000D)

#define MPO_MAX_SEGMENTS	64
#define MPO_READ_BUF_SIZE	0x10004
#define MPO_SEG_BUF_SIZE	0x10000

#define JPEG_MARKER_SOF0	0xFFC0
#define JPEG_MARKER_SOF2	0xFFC2
#define JPEG_MARKER_RST0	0xFFD0
#define JPEG_MARKER_EOI		0xFFD9
#define JPEG_MARKER_SOS		0xFFDA
#define JPEG_MARKER_APP1	0xFFE1
#define JPEG_MARKER_APP2	0xFFE2

typedef struct MpoTagRule {
	uint32_t context;
	uint32_t tag;
	uint32_t type;
	uint32_t count;
} MpoTagRule;

typedef struct MpoTagTable {
	int count;
	const MpoTagRule *rules;
} MpoTagTable;

typedef struct MpoTagValue {
	uint16_t tag;
	uint16_t type;
	uint32_t count;
	union {
		uint32_t value32;
		uint32_t scalar;
		uint16_t values16[2];
		uint8_t bytes[4];
	} val;
} MpoTagValue;

typedef struct MpoSegment {
	uint32_t marker;
	uint32_t fileOffset;
	uint32_t length;
	uint8_t *data;
	uint32_t idOffset;
	uint8_t *idPtr;
	uint32_t idLen;
	uint8_t *tiffBase;
	uint32_t tiffSize;
	int endian;
	uint8_t *tiffHeader;
	int ifdCount;
	uint8_t *ifdPtrs[4];
	uint8_t *curBase;
	uint8_t *curIfd;
	uint8_t parsed;
	uint8_t pad[3];
} MpoSegment;

typedef struct MpoImageInfo {
	uint32_t size;
	uint32_t offset;
} MpoImageInfo;

typedef struct MpoMpEntry {
	uint32_t attribute;
	uint32_t size;
	uint32_t offset;
	uint16_t dep1;
	uint16_t dep2;
} MpoMpEntry;

typedef struct MpoSegmentTable {
	int count;
	MpoSegment segments[MPO_MAX_SEGMENTS];
} MpoSegmentTable;

struct MpoParser {
	MpoCallbacks cb;
	int useReadCallback;
	SceUID fd;
	uint8_t *readBuf;
	int imageCount;
	int currentImageIndex;
	MpoSegmentTable segmentTable;
	MpoSegment *curSegment;
	uint32_t searchMarker;
	int searchIndex;
	int curIfdIndex;
	uint32_t curSubIfdTag;
	int curIfdLevel;
	int imageWidth;
	int imageHeight;
	uint8_t hasExif;
	uint8_t hasMpf;
	uint8_t reservedAfterFlags[2];
	MpoImageInfo *imageInfos;
	MpoMpEntry *mpEntries;
	uint8_t hasMpfIndex;
	uint8_t reservedTail[3];
};

typedef char MpoParserSizeCheck[sizeof(struct MpoParser) == 4960 ? 1 : -1];

static const MpoTagRule s_rootTagRules[18] = {
	{ 0x01010000, 0x0100, 11, 1 },
	{ 0x01010000, 0x0101, 11, 1 },
	{ 0x01010000, 0x010F,  2, 0 },
	{ 0x01010000, 0x0110,  2, 0 },
	{ 0x01010000, 0x0112,  3, 1 },
	{ 0x01010000, 0x0132,  2, 20 },
	{ 0x01010000, 0x8769,  4, 1 },
	{ 0x02010000, 0xB000,  7, 4 },
	{ 0x02010000, 0xB001,  4, 1 },
	{ 0x02010000, 0xB002,  7, 0 },
	{ 0x02010000, 0xB003,  7, 0 },
	{ 0x02010000, 0xB004,  4, 1 },
	{ 0x02020000, 0xB000,  7, 4 },
	{ 0x02020000, 0xB101,  4, 1 },
	{ 0x02020000, 0xB204,  4, 1 },
	{ 0x02020000, 0xB205, 10, 1 },
	{ 0x02020000, 0xB206,  5, 1 },
	{ 0x02020000, 0xB207, 10, 1 },
};

static const MpoTagRule s_exifTagRules[21] = {
	{ 0x01010100, 0x829A,  5, 1 },
	{ 0x01010100, 0x829D,  5, 1 },
	{ 0x01010100, 0x8822,  3, 1 },
	{ 0x01010100, 0x8827,  3, 0 },
	{ 0x01010100, 0x9000,  7, 4 },
	{ 0x01010100, 0x9003,  2, 20 },
	{ 0x01010100, 0x9201, 10, 1 },
	{ 0x01010100, 0x9202,  5, 1 },
	{ 0x01010100, 0x9204, 10, 1 },
	{ 0x01010100, 0x9205,  5, 1 },
	{ 0x01010100, 0x9207,  3, 1 },
	{ 0x01010100, 0x9208,  3, 1 },
	{ 0x01010100, 0x9209,  3, 1 },
	{ 0x01010100, 0x920A,  5, 1 },
	{ 0x01010100, 0x927C,  7, 0 },
	{ 0x01010100, 0xA001,  3, 1 },
	{ 0x01010100, 0xA002, 11, 1 },
	{ 0x01010100, 0xA003, 11, 1 },
	{ 0x01010100, 0xA402,  3, 1 },
	{ 0x01010100, 0xA403,  3, 1 },
	{ 0x01010100, 0xA405,  3, 1 },
};

static const MpoTagRule s_makerTagRules[2] = {
	{ 0x01010101, 0x1003, 4, 16 },
	{ 0x01010102, 0x1003, 4, 16 },
};

static MpoTagTable s_tagTables[3] = {
	{ 18, s_rootTagRules },
	{ 21, s_exifTagRules },
	{  2, s_makerTagRules },
};

static const uint8_t s_endianLittle[2] = { 'I', 'I' };
static const uint8_t s_endianBig[2] = { 'M', 'M' };
static const uint8_t s_mpfSignature[4] = { 'M', 'P', 'F', '\0' };
static const uint8_t s_exifSignature[6] = { 'E', 'x', 'i', 'f', '\0', '\0' };

static __attribute__((noinline)) unsigned int mpoReadU16(const uint8_t *p, int endian)
{
	if (endian == 0)
		return (unsigned int)*(const uint16_t *)p;
	if (endian == 1)
		return ((unsigned int)p[0] << 8) | (unsigned int)p[1];
	return ((unsigned int)p[1] << 8) | (unsigned int)p[0];
}

static __attribute__((noinline)) uint32_t mpoReadU32(const uint8_t *p, int endian)
{
	if (endian == 0)
		return *(const uint32_t *)p;
	if (endian == 1)
		return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
		       ((uint32_t)p[2] << 8) | (uint32_t)p[3];
	return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) |
	       ((uint32_t)p[1] << 8) | (uint32_t)p[0];
}

static __attribute__((noinline)) SceUID mpoFileOpen(const char *path, int16_t mode)
{
	int flags = 0;
	if (mode & 0x0002)
		flags |= 2;
	if (mode & 0x0001)
		flags |= 1;
	if (mode & 0x0004)
		flags |= 3;
	if (mode & 0x0400)
		flags |= 0x100;
	if (mode & 0x0040)
		flags |= 0x200;
	if (mode & 0x0200)
		flags |= 0x400;
	if (mode & 0x0080)
		flags |= 0x800;

	SceUID fd = sceIoOpen(path, flags, 0);
	if (fd < 0)
		return -1;
	return fd;
}

static __attribute__((noinline)) int mpoFileClose(SceUID fd)
{
	if (sceIoClose(fd) != 0)
		return -1;
	return 0;
}

static __attribute__((noinline)) int mpoFileSeek(SceUID fd, int offset, int whence)
{
	int w;
	switch (whence) {
	case 0:
		w = 0;
		break;
	case 1:
		w = 1;
		break;
	case 2:
		w = 2;
		break;
	default:
		return -1;
	}

	int ret = sceIoLseek32(fd, offset, w);
	if (ret < 0)
		return -1;
	return ret;
}

static __attribute__((noinline)) void *mpoAlloc(MpoParser *parser, SceSize size)
{
	return parser->cb.alloc(size, parser->cb.allocUserData);
}

static __attribute__((noinline)) int mpoFree(MpoParser *parser, void *ptr)
{
	if (parser->cb.free(ptr, parser->cb.freeUserData) == 0)
		return 0;
	return -1;
}

static __attribute__((noinline)) SceSSize mpoReadBytes(MpoParser *parser, int offset, int size, void *buf)
{
	if (size == 0)
		return 0;
	if (parser->useReadCallback == 0) {
		SceSSize ret = sceIoRead(parser->fd, buf, (SceSize)size);
		if (ret < 0)
			return -1;
		return ret;
	}
	if (parser->useReadCallback == 1) {
		int ret = parser->cb.read((int64_t)offset, (int64_t)size, buf,
					  parser->cb.readUserData);
		if (ret < 0)
			return -1;
		return ret;
	}
	return -1;
}

static __attribute__((noinline)) int mpoGetImageCountInternal(MpoParser *parser)
{
	return parser->imageCount;
}

static __attribute__((noinline)) int mpoGetImageOffsetInternal(MpoParser *parser, int index)
{
	if (parser->imageInfos == NULL)
		return -10;
	return (int)parser->imageInfos[index].offset;
}

static __attribute__((noinline)) int mpoGetImageSizeInternal(MpoParser *parser, int index)
{
	if (parser->imageInfos == NULL)
		return -10;
	return (int)parser->imageInfos[index].size;
}

static __attribute__((noinline)) int mpoIsPrimaryImageInternal(MpoParser *parser, int index)
{
	if (parser->mpEntries == NULL)
		return -10;
	if (((parser->mpEntries[index].attribute >> 29) & 1u) == 1u)
		return 1;
	return 0;
}

static __attribute__((noinline)) int mpoGetImageTypeInternal(MpoParser *parser, int index)
{
	if (parser->mpEntries == NULL)
		return 0;
	switch (parser->mpEntries[index].attribute & 0x00FFFFFFu) {
	case 0x000000:
		return 0x000000;
	case 0x010001:
		return 0x010001;
	case 0x010002:
		return 0x010002;
	case 0x020001:
		return 0x200001;
	case 0x020002:
		return 0x200002;
	case 0x020003:
		return 0x200003;
	case 0x030000:
		return 0x030000;
	default:
		return -10;
	}
}

static int mpoValidateTag(MpoParser *parser, const MpoTagValue *val)
{
	int level = parser->curIfdLevel;
	uint32_t ctx = 0;
	int count;

	switch (level) {
	case 0:
		if (parser->curSegment->parsed == 0 ||
		    sce_paf_memcmp(parser->curSegment->idPtr, s_exifSignature, 6) != 0) {
			if (parser->curSegment->parsed == 0 ||
			    sce_paf_memcmp(parser->curSegment->idPtr, s_mpfSignature, 4) != 0)
				return -3;
			count = s_tagTables[level].count;
			if (parser->currentImageIndex != 0) {
				if (parser->curIfdIndex == 0)
					ctx = 0x02020000u;
			} else if (parser->curIfdIndex == 0) {
				ctx = 0x02010000u;
			} else {
				ctx = 0x02020000u;
			}
		} else {
			count = s_tagTables[level].count;
			ctx = (parser->curIfdIndex == 0) ? 0x01010000u : 0x01020000u;
		}
		break;
	case 1:
		if (parser->curSegment->parsed == 0 ||
		    sce_paf_memcmp(parser->curSegment->idPtr, s_exifSignature, 6) != 0 ||
		    parser->curIfdIndex != 0)
			return -3;
		count = s_tagTables[level].count;
		ctx = 0x01010100u;
		break;
	case 2:
		if (parser->curSegment->parsed == 0 ||
		    sce_paf_memcmp(parser->curSegment->idPtr, s_exifSignature, 6) != 0 ||
		    parser->curIfdIndex != 0)
			return -3;
		if (parser->curSubIfdTag == 0x01010101u) {
			count = s_tagTables[level].count;
			ctx = 0x01010101u;
		} else if (parser->curSubIfdTag == 0x01010102u) {
			count = s_tagTables[level].count;
			ctx = 0x01010102u;
		} else {
			return -3;
		}
		break;
	default:
		return -3;
	}

	const MpoTagRule *rules = s_tagTables[level].rules;
	int i;
	for (i = 0; i < count; i++) {
		if (rules[i].context == ctx && rules[i].tag == val->tag)
			break;
	}
	if (i >= count)
		return -14;

	uint32_t expectedType = rules[i].type;
	if (expectedType != val->type &&
	    (expectedType != 11 || (val->type != 3 && val->type != 4)))
		return -15;

	if (rules[i].count != 0 && rules[i].count != val->count)
		return -16;

	return 0;
}

static int mpoReadTagEntry(MpoParser *parser, int entryIndex, MpoTagValue *outTag,
			   void *outBuf, int outBufSize)
{
	int typeSizes[10];
	MpoSegment *seg = parser->curSegment;
	const uint8_t *entry = seg->curIfd + 12 * entryIndex;

	outTag->tag = (uint16_t)mpoReadU16(entry + 2, seg->endian);
	outTag->type = (uint16_t)mpoReadU16(entry + 4, seg->endian);
	outTag->count = mpoReadU32(entry + 6, seg->endian);
	sce_paf_memset(&outTag->val, 0, 4);

	if (outTag->type == 0 || outTag->type > 10)
		return -15;

	int err = mpoValidateTag(parser, outTag);
	if (err < 0)
		return err;

	typeSizes[0] = 1;
	typeSizes[1] = 1;
	typeSizes[2] = 2;
	typeSizes[3] = 4;
	typeSizes[4] = 8;
	typeSizes[5] = 1;
	typeSizes[6] = 1;
	typeSizes[7] = 2;
	typeSizes[8] = 4;
	typeSizes[9] = 8;

	int totalSize = (int)outTag->count * typeSizes[outTag->type - 1];
	if (totalSize <= 4) {
		if (outTag->type == 4) {
			outTag->val.value32 = mpoReadU32(entry + 10, seg->endian);
		} else if (outTag->type == 3) {
			outTag->val.values16[0] = (uint16_t)mpoReadU16(entry + 10, seg->endian);
			outTag->val.values16[1] = (uint16_t)mpoReadU16(entry + 12, seg->endian);
		} else if (outTag->type == 2 || outTag->type == 7) {
			sce_paf_memcpy(outTag->val.bytes, entry + 10, 4);
		} else {
			return -3;
		}
		return totalSize;
	}

	if (outBuf == NULL) {
		if (outTag->tag == 0x927C && outTag->type == 7) {
			uint32_t off = mpoReadU32(entry + 10, seg->endian);
			outTag->val.value32 = off;
			if ((int)(off + (uint32_t)totalSize) > (int)parser->curSegment->tiffSize)
				return -17;
		}
		return totalSize;
	}

	int copySize = (outBufSize < totalSize) ? outBufSize : totalSize;
	uint32_t off = mpoReadU32(entry + 10, seg->endian);
	outTag->val.value32 = off;
	if ((int)((uint32_t)copySize + off) > (int)parser->curSegment->tiffSize)
		return -17;

	switch (outTag->type) {
	case 2:
	case 7:
		sce_paf_memcpy(outBuf, seg->curBase + off, (size_t)copySize);
		return totalSize;
	case 3: {
		uint16_t *dst = (uint16_t *)outBuf;
		for (int i = 0; i < (int)outTag->count; i++) {
			*dst++ = (uint16_t)mpoReadU16(seg->curBase + off, seg->endian);
			off += (uint32_t)typeSizes[outTag->type - 1];
		}
		return totalSize;
	}
	case 4: {
		uint32_t *dst = (uint32_t *)outBuf;
		for (int i = 0; i < (int)outTag->count; i++) {
			*dst++ = mpoReadU32(seg->curBase + off, seg->endian);
			off += (uint32_t)typeSizes[outTag->type - 1];
		}
		return totalSize;
	}
	case 5: {
		uint32_t *dst = (uint32_t *)outBuf;
		for (int i = 0; i < (int)outTag->count; i++) {
			dst[0] = mpoReadU32(seg->curBase + off, seg->endian);
			dst[1] = mpoReadU32(seg->curBase + off + 4, seg->endian);
			dst += 2;
			off += (uint32_t)typeSizes[outTag->type - 1];
		}
		return totalSize;
	}
	case 10: {
		uint32_t *dst = (uint32_t *)outBuf;
		for (int i = 0; i < (int)outTag->count; i++) {
			dst[0] = mpoReadU32(seg->curBase + off, seg->endian);
			dst[1] = mpoReadU32(seg->curBase + off + 4, seg->endian);
			dst += 2;
			off += (uint32_t)typeSizes[outTag->type - 1];
		}
		return totalSize;
	}
	default:
		return -3;
	}
}

static __attribute__((noinline)) int mpoFindTag(MpoParser *parser, uint16_t tag,
						MpoTagValue *outTag, void *outBuf, int outBufSize)
{
	MpoSegment *seg = parser->curSegment;
	if (seg->parsed == 0)
		return -8;

	int numEntries = (int)mpoReadU16(seg->curIfd, seg->endian);
	if ((int)(seg->curIfd - parser->curSegment->tiffBase) +
	    12 * numEntries + 2 >= (int)parser->curSegment->tiffSize)
		return -17;

	for (int i = 0; i < numEntries; i++) {
		if (mpoReadU16(seg->curIfd + 12 * i + 2, seg->endian) == tag)
			return mpoReadTagEntry(parser, i, outTag, outBuf, outBufSize);
	}
	return -13;
}

static int mpoParseAppSegment(MpoParser *parser, const uint8_t *buf)
{
	MpoSegment *seg = parser->curSegment;
	if (seg->marker != JPEG_MARKER_APP1 && seg->marker != JPEG_MARKER_APP2)
		return 0;

	int isExif = 0;
	if (sce_paf_memcmp(buf + 4, s_exifSignature, 6) == 0) {
		isExif = 1;
		if (parser->hasExif != 0)
			return 0;
	} else if (sce_paf_memcmp(buf + 4, s_mpfSignature, 4) == 0) {
		if (parser->hasMpf != 0)
			return 0;
	} else {
		return 0;
	}

	if (seg->data == NULL) {
		seg->data = (uint8_t *)mpoAlloc(parser, MPO_SEG_BUF_SIZE);
		if (seg->data == NULL)
			return -4;
	}
	sce_paf_memset(seg->data, 0, MPO_SEG_BUF_SIZE);
	sce_paf_memcpy(seg->data, buf, seg->length);

	seg->idOffset = 4;
	seg->idPtr = seg->data + 4;
	if (isExif) {
		seg->idLen = 6;
		seg->tiffBase = seg->data + 10;
		seg->tiffSize = seg->length - 10;
	} else {
		seg->idLen = 4;
		seg->tiffBase = seg->data + 8;
		seg->tiffSize = seg->length - 8;
	}

	MpoSegment *tseg = parser->curSegment;
	tseg->tiffHeader = tseg->tiffBase;
	if (sce_paf_memcmp(tseg->tiffHeader, s_endianLittle, 2) == 0) {
		tseg->endian = 0;
	} else if (sce_paf_memcmp(tseg->tiffHeader, s_endianBig, 2) == 0) {
		tseg->endian = 1;
	} else {
		mpoFree(parser, seg->data);
		seg->data = NULL;
		return -7;
	}

	if (mpoReadU16(tseg->tiffHeader + 2, tseg->endian) != 42) {
		mpoFree(parser, seg->data);
		seg->data = NULL;
		return -7;
	}

	uint32_t ifdOff = mpoReadU32(tseg->tiffHeader + 4, tseg->endian);
	uint32_t prevOff = ifdOff;
	tseg->ifdCount = 0;
	while (ifdOff != 0 && tseg->ifdCount < 4) {
		if (ifdOff > parser->curSegment->tiffSize - 2)
			break;
		tseg->ifdPtrs[tseg->ifdCount] = tseg->tiffHeader + ifdOff;
		uint32_t numEntries = mpoReadU16(tseg->tiffHeader + ifdOff, tseg->endian);
		if (numEntries == 0)
			break;
		uint32_t nextPos = ifdOff + 12u * numEntries + 2u;
		if (nextPos > parser->curSegment->tiffSize - 4)
			break;
		uint32_t nextOff = mpoReadU32(tseg->tiffHeader + nextPos, tseg->endian);
		if (nextOff != 0 && nextOff <= prevOff)
			ifdOff = 0;
		else {
			ifdOff = nextOff;
			prevOff = nextOff;
		}
		tseg->ifdCount++;
	}

	tseg->curBase = tseg->tiffHeader;
	tseg->curIfd = tseg->ifdPtrs[0];
	if (isExif)
		parser->hasExif = 1;
	else
		parser->hasMpf = 1;
	seg->parsed = 1;
	return 0;
}

static int mpoScanJpegSegments(MpoParser *parser)
{
	int filePos = 0;
	if (parser->currentImageIndex != 0) {
		if (parser->imageInfos != NULL)
			filePos = (int)parser->imageInfos[parser->currentImageIndex].offset;
		else
			filePos = -10;
	}

	if (parser->useReadCallback == 0 && mpoFileSeek(parser->fd, filePos, 0) < 0)
		return -2;

	int segOffset = 0;
	MpoSegmentTable *table = &parser->segmentTable;
	table->count = 0;
	for (;;) {
		int n = mpoReadBytes(parser, filePos, 2, parser->readBuf);
		if (n < 2)
			return -2;
		int marker = (int)mpoReadU16(parser->readBuf, 1);
		int segLen = n;
		filePos += n;

		if ((marker & 0xFF00) != 0xFF00)
			return -5;

		if (marker < JPEG_MARKER_RST0 || marker > JPEG_MARKER_EOI) {
			int lenRead = mpoReadBytes(parser, filePos, 2, parser->readBuf + segLen);
			if (lenRead < 2)
				return -2;
			int payloadLen = (int)mpoReadU16(parser->readBuf + segLen, 1);
			if (payloadLen > 0x10000 || payloadLen < 2)
				return -6;
			segLen += lenRead;
			filePos += lenRead;

			int bodyLen = payloadLen - 2;
			int bodyRead = mpoReadBytes(parser, filePos, bodyLen, parser->readBuf + segLen);
			if (bodyRead < bodyLen)
				return -2;

			if ((marker == JPEG_MARKER_SOF0 || marker == JPEG_MARKER_SOF2) &&
			    parser->readBuf[segLen] == 8) {
				parser->imageHeight = (int)mpoReadU16(parser->readBuf + segLen + 1, 1);
				parser->imageWidth = (int)mpoReadU16(parser->readBuf + segLen + 3, 1);
			}
			segLen += bodyRead;
			filePos += bodyRead;
		}

		MpoSegment *seg = &table->segments[table->count];
		seg->marker = marker;
		seg->fileOffset = (uint32_t)segOffset;
		seg->length = (uint32_t)segLen;
		seg->parsed = 0;
		parser->curSegment = seg;

		int err = mpoParseAppSegment(parser, parser->readBuf);
		if (err < 0)
			return err;

		table->count++;
		if (table->count >= MPO_MAX_SEGMENTS && marker != JPEG_MARKER_SOS)
			return -6;

		segOffset += segLen;
		if (marker == JPEG_MARKER_SOS)
			return 0;
	}
}

static int mpoFindMpfSegment(MpoParser *parser)
{
	MpoSegmentTable *table = &parser->segmentTable;
	parser->searchMarker = JPEG_MARKER_APP2;
	parser->searchIndex = 0;

	int idx = -11;
	for (int i = 0; i < table->count; i++) {
		if (table->segments[i].marker == JPEG_MARKER_APP2) {
			idx = i;
			break;
		}
		parser->searchIndex = i + 1;
	}

	while (idx >= 0) {
		if (idx >= table->count)
			return -3;
		MpoSegment *seg = &table->segments[idx];
		parser->curSegment = seg;
		if (seg->parsed != 0 && sce_paf_memcmp(seg->idPtr, s_mpfSignature, 4) == 0)
			return idx;

		parser->searchIndex++;
		idx = -11;
		for (int i = parser->searchIndex; i < table->count; i++) {
			if (parser->searchMarker == 0 ||
			    table->segments[i].marker == parser->searchMarker) {
				idx = i;
				break;
			}
			parser->searchIndex = i + 1;
		}
	}
	return -10;
}

static __attribute__((noinline)) int mpoParseMpfIndex(MpoParser *parser)
{
	if (mpoFindMpfSegment(parser) < 0)
		return 1;

	MpoSegment *seg = parser->curSegment;
	if (seg->parsed == 0 || seg->ifdCount <= 0) {
		seg->parsed = 0;
		return 1;
	}

	seg->curBase = seg->tiffHeader;
	seg->curIfd = seg->ifdPtrs[0];
	parser->curIfdIndex = 0;
	parser->curSubIfdTag = 0;
	parser->curIfdLevel = 0;

	MpoTagValue tag;
	if (mpoFindTag(parser, 0xB001, &tag, NULL, 0) < 0) {
		parser->curSegment->parsed = 0;
		return 1;
	}

	int numImages = (int)tag.val.value32;
	if (numImages <= 0) {
		parser->curSegment->parsed = 0;
		return 1;
	}

	MpoMpEntry *entries = (MpoMpEntry *)mpoAlloc(parser, (SceSize)(16 * numImages));
	parser->mpEntries = entries;
	if (entries == NULL)
		return 0;

	if (mpoFindTag(parser, 0xB002, &tag, entries, 16 * numImages) <= 0 ||
	    tag.count != (uint32_t)(16 * numImages)) {
		mpoFree(parser, parser->mpEntries);
		parser->mpEntries = NULL;
		parser->curSegment->parsed = 0;
		return 1;
	}

	MpoImageInfo *infos = (MpoImageInfo *)mpoAlloc(parser, (SceSize)(8 * numImages));
	parser->imageInfos = infos;
	if (infos == NULL) {
		mpoFree(parser, parser->mpEntries);
		parser->mpEntries = NULL;
		return 0;
	}

	for (int i = 0; i < numImages; i++) {
		MpoMpEntry *e = &parser->mpEntries[i];
		e->attribute = mpoReadU32((const uint8_t *)&e->attribute, parser->curSegment->endian);
		e->size = mpoReadU32((const uint8_t *)&e->size, parser->curSegment->endian);
		e->offset = mpoReadU32((const uint8_t *)&e->offset, parser->curSegment->endian);
		e->dep1 = (uint16_t)mpoReadU16((const uint8_t *)&e->dep1, parser->curSegment->endian);
		e->dep2 = (uint16_t)mpoReadU16((const uint8_t *)&e->dep2, parser->curSegment->endian);

		uint32_t absOffset = 0;
		if (i != 0)
			absOffset = e->offset + parser->curSegment->fileOffset +
				    parser->curSegment->idOffset + parser->curSegment->idLen;
		parser->imageInfos[i].offset = absOffset;
		parser->imageInfos[i].size = e->size;
	}

	parser->imageCount = numImages;
	parser->hasMpfIndex = 1;
	return 1;
}

static __attribute__((noinline)) int mpoCheckMpfImage(MpoParser *parser, int index)
{
	int type = mpoGetImageTypeInternal(parser, index);
	if (type < 0)
		return -10;

	int mpfIdx = mpoFindMpfSegment(parser);
	if (type > 0x010000 && type <= 0x010002) {
		if (index == 0 && mpfIdx <= 0)
			return -10;
		if (index != 0 && mpfIdx <= 0)
			return 0;
		MpoSegment *seg = parser->curSegment;
		if (seg->parsed == 0 || seg->ifdCount < 0)
			return -10;
		if (seg->ifdCount > 0)
			seg->ifdCount = 0;
	} else {
		if (index == 0 && mpfIdx <= 0)
			return -10;
		if (index != 0 && mpfIdx <= 0)
			return 0;
		MpoSegment *seg = parser->curSegment;
		if (seg->parsed == 0 || seg->ifdCount < 0)
			return -10;
		if (type == 0x030000) {
			if (seg->ifdCount > 1)
				seg->ifdCount = 1;
		} else if ((index == 0 && seg->ifdCount > 2) ||
			   (index != 0 && seg->ifdCount > 1)) {
			if (index != 0)
				seg->ifdCount = 1;
			else
				seg->ifdCount = 2;
		}
	}
	return 0;
}

static int mpoInitParse(MpoParser *parser)
{
	MpoSegmentTable *table = &parser->segmentTable;
	parser->imageCount = 1;
	parser->currentImageIndex = 0;

	int err = mpoScanJpegSegments(parser);
	if (err < 0) {
		parser->imageCount = 0;
		return err;
	}

	if (mpoParseMpfIndex(parser) == 0)
		return -4;

	if (parser->hasMpfIndex != 0) {
		err = mpoCheckMpfImage(parser, 0);
		if (err < 0)
			return err;
	}

	parser->searchMarker = JPEG_MARKER_APP1;
	parser->searchIndex = 0;
	int idx = -1;
	for (int i = 0; i < table->count; i++) {
		if (table->segments[i].marker == JPEG_MARKER_APP1) {
			idx = i;
			break;
		}
		parser->searchIndex = i + 1;
	}

	if (idx < 0) {
		if (mpoFindMpfSegment(parser) >= 0)
			return -10;
		return 0;
	}

	if (idx < table->count) {
		MpoSegment *seg = &table->segments[idx];
		parser->curSegment = seg;
		if (seg->parsed == 0)
			return 0;
		int cmp = sce_paf_memcmp(seg->idPtr, s_exifSignature, 6);
		seg = parser->curSegment;
		if (cmp != 0)
			return 0;
		if (seg->parsed != 0 && seg->ifdCount >= 0) {
			if (seg->ifdCount != 0) {
				seg->curBase = seg->tiffHeader;
				seg->curIfd = seg->ifdPtrs[0];
				parser->curIfdIndex = 0;
				parser->curSubIfdTag = 0;
				parser->curIfdLevel = 0;
			}
			return 0;
		}
	}
	return -3;
}

int mpoClose(MpoParser *parser)
{
	if (parser == NULL)
		return MPO_ERR_INVALID_ARG;

	if (parser->imageInfos != NULL && mpoFree(parser, parser->imageInfos) < 0)
		return MPO_ERR_MEMORY;
	if (parser->mpEntries != NULL && mpoFree(parser, parser->mpEntries) < 0)
		return MPO_ERR_MEMORY;
	if (parser->readBuf != NULL && mpoFree(parser, parser->readBuf) < 0)
		return MPO_ERR_MEMORY;

	for (int i = 0; i < parser->segmentTable.count; i++) {
		if (parser->segmentTable.segments[i].data != NULL &&
		    mpoFree(parser, parser->segmentTable.segments[i].data) < 0)
			return MPO_ERR_MEMORY;
	}

	if (parser->useReadCallback == 0 && parser->fd >= 0 && mpoFileClose(parser->fd) < 0)
		return MPO_ERR_CLOSE_FAILED;

	if (mpoFree(parser, parser) < 0)
		return MPO_ERR_MEMORY;
	return MPO_ERR_OK;
}

int mpoOpen(MpoParser **outParser, const MpoCallbacks *callbacks, const char *path)
{
	if (outParser == NULL || callbacks == NULL)
		return MPO_ERR_INVALID_ARG;
	if (callbacks->alloc == NULL || callbacks->free == NULL)
		return MPO_ERR_INVALID_ARG;
	if (path == NULL && callbacks->read == NULL)
		return MPO_ERR_INVALID_ARG;

	MpoParser *parser = (MpoParser *)callbacks->alloc(sizeof(MpoParser), callbacks->allocUserData);
	*outParser = parser;
	if (parser == NULL)
		return MPO_ERR_MEMORY;

	sce_paf_memset(parser, 0, sizeof(MpoParser));
	parser->cb = *callbacks;

	if (path != NULL) {
		SceUID fd = mpoFileOpen(path, 1);
		parser->fd = fd;
		if (fd < 0) {
			mpoClose(*outParser);
			return MPO_ERR_OPEN_FAILED;
		}
		parser->useReadCallback = 0;
	} else {
		parser->useReadCallback = 1;
	}

	parser->readBuf = (uint8_t *)mpoAlloc(parser, MPO_READ_BUF_SIZE);
	if (parser->readBuf == NULL) {
		mpoClose(*outParser);
		return MPO_ERR_MEMORY;
	}

	int err = mpoInitParse(parser);
	if (err >= 0)
		return MPO_ERR_OK;

	int mapped;
	switch (err) {
	case -10:
		mapped = MPO_ERR_NO_MPF;
		break;
	case -7:
		mapped = MPO_ERR_BAD_TIFF;
		break;
	case -6:
		mapped = MPO_ERR_BAD_MARKER;
		break;
	case -5:
		mapped = MPO_ERR_NOT_JPEG;
		break;
	case -4:
		mapped = MPO_ERR_MEMORY;
		break;
	case -2:
		mapped = MPO_ERR_EOF;
		break;
	default:
		mapped = MPO_ERR_PARSE;
		break;
	}
	mpoClose(*outParser);
	return mapped;
}

int mpoGetImageOffset(MpoParser *parser, int index)
{
	if (parser == NULL)
		return MPO_ERR_INVALID_ARG;
	if (index < 0 || index >= mpoGetImageCountInternal(parser))
		return MPO_ERR_OUT_OF_RANGE;
	int ret = mpoGetImageOffsetInternal(parser, index);
	if (ret < 0)
		return MPO_ERR_NO_MPF;
	return ret;
}

int mpoGetImageSize(MpoParser *parser, int index)
{
	if (parser == NULL)
		return MPO_ERR_INVALID_ARG;
	if (index < 0 || index >= mpoGetImageCountInternal(parser))
		return MPO_ERR_OUT_OF_RANGE;
	int ret = mpoGetImageSizeInternal(parser, index);
	if (ret < 0)
		return MPO_ERR_NO_MPF;
	return ret;
}

int mpoFindPrimaryImage(MpoParser *parser)
{
	if (parser == NULL)
		return MPO_ERR_INVALID_ARG;

	int count = mpoGetImageCountInternal(parser);
	int found = -1;
	for (int i = 0; i < count; i++) {
		int isPrimary = mpoIsPrimaryImageInternal(parser, i);
		if (isPrimary < 0)
			return MPO_ERR_NO_MPF;
		if (isPrimary == 1) {
			found = i;
			break;
		}
	}
	if (found < 0)
		return MPO_ERR_NO_MPF;
	return found;
}

#ifdef MPO_PARSER_EXIF_EXTRA
int mpoGetImageCount(MpoParser *parser)
{
	if (parser == NULL)
		return MPO_ERR_INVALID_ARG;
	return mpoGetImageCountInternal(parser);
}

int mpoGetImageType(MpoParser *parser, int index)
{
	if (parser == NULL)
		return MPO_ERR_INVALID_ARG;
	if (index < 0 || index >= mpoGetImageCountInternal(parser))
		return MPO_ERR_OUT_OF_RANGE;
	int ret = mpoGetImageTypeInternal(parser, index);
	if (ret < 0)
		return MPO_ERR_NO_MPF;
	return ret;
}

static int mpoSelectImageInternal(MpoParser *parser, int index)
{
	MpoSegmentTable *table = &parser->segmentTable;
	parser->currentImageIndex = index;
	int err = mpoScanJpegSegments(parser);
	if (err < 0)
		return err;

	int mpf = mpoFindMpfSegment(parser);
	if (mpf >= 0 && parser->hasMpfIndex == 0)
		parser->curSegment->parsed = 0;

	if (parser->hasMpfIndex != 0) {
		err = mpoCheckMpfImage(parser, index);
		if (err < 0)
			return err;
	}

	parser->searchMarker = JPEG_MARKER_APP1;
	parser->searchIndex = 0;
	int found = -1;
	for (int i = 0; i < table->count; i++) {
		if (table->segments[i].marker == JPEG_MARKER_APP1) {
			found = i;
			break;
		}
		parser->searchIndex = i + 1;
	}
	if (found < 0)
		return (mpoFindMpfSegment(parser) >= 0) ? -10 : 0;

	if (found < table->count) {
		MpoSegment *seg = &table->segments[found];
		parser->curSegment = seg;
		if (seg->parsed == 0)
			return 0;
		if (sce_paf_memcmp(seg->idPtr, s_exifSignature, 6) != 0)
			return 0;
		if (seg->parsed != 0 && seg->ifdCount >= 0) {
			if (seg->ifdCount != 0) {
				seg->curBase = seg->tiffHeader;
				seg->curIfd = seg->ifdPtrs[0];
				parser->curIfdIndex = 0;
				parser->curSubIfdTag = 0;
				parser->curIfdLevel = 0;
			}
			return 0;
		}
	}
	return -3;
}

static int mpoFindSegmentInternal(MpoParser *parser, uint32_t marker)
{
	parser->searchMarker = marker;
	parser->searchIndex = 0;
	int count = parser->segmentTable.count;
	if (count <= 0)
		return -11;
	for (int i = 0; i < count; ) {
		if (marker == 0 || parser->segmentTable.segments[i].marker == marker)
			return i;
		i++;
		parser->searchIndex = i;
	}
	return -11;
}

static int mpoSelectSegmentInternal(MpoParser *parser, int index)
{
	if (index >= parser->segmentTable.count)
		return -8;
	parser->curSegment = &parser->segmentTable.segments[index];
	return 0;
}

static int mpoSelectIfdInternal(MpoParser *parser, int ifdIndex)
{
	MpoSegment *seg = parser->curSegment;
	if (seg->parsed == 0)
		return -8;
	if (ifdIndex >= seg->ifdCount)
		return -8;
	seg->curBase = seg->tiffHeader;
	seg->curIfd = seg->ifdPtrs[ifdIndex];
	parser->curIfdIndex = ifdIndex;
	parser->curSubIfdTag = 0;
	parser->curIfdLevel = 0;
	return 0;
}

int mpoSelectImage(MpoParser *parser, int index)
{
	if (parser == NULL)
		return MPO_ERR_INVALID_ARG;
	if (index < 0 || index >= mpoGetImageCountInternal(parser))
		return MPO_ERR_OUT_OF_RANGE;

	for (int i = 0; i < parser->segmentTable.count; i++) {
		if (parser->segmentTable.segments[i].data != NULL) {
			if (mpoFree(parser, parser->segmentTable.segments[i].data) < 0)
				return MPO_ERR_MEMORY;
			parser->segmentTable.segments[i].data = NULL;
		}
	}
	sce_paf_memset(&parser->segmentTable.count, 0,
		       offsetof(MpoParser, imageInfos) -
		       offsetof(MpoParser, segmentTable.count));
	int err = mpoSelectImageInternal(parser, index);
	if (err >= 0)
		return MPO_ERR_OK;
	switch (err) {
	case -10: return MPO_ERR_NO_MPF;
	case -7:  return MPO_ERR_BAD_TIFF;
	case -6:  return MPO_ERR_BAD_MARKER;
	case -5:  return MPO_ERR_NOT_JPEG;
	case -4:  return MPO_ERR_MEMORY;
	case -2:  return MPO_ERR_EOF;
	default:  return MPO_ERR_PARSE;
	}
}

int mpoFindSegment(MpoParser *parser, uint32_t marker)
{
	if (parser == NULL)
		return MPO_ERR_INVALID_ARG;
	if ((marker & 0xFF00u) != 0xFF00u)
		return MPO_ERR_OUT_OF_RANGE;
	int idx = mpoFindSegmentInternal(parser, marker);
	if (idx < 0)
		return (int)0x8000000E;
	if (mpoSelectSegmentInternal(parser, idx) >= 0)
		return idx;
	return MPO_ERR_PARSE;
}

int mpoSelectIfd(MpoParser *parser, int ifdIndex)
{
	if (parser == NULL)
		return MPO_ERR_INVALID_ARG;
	if (ifdIndex < 0 || ifdIndex >= 4)
		return MPO_ERR_OUT_OF_RANGE;
	if (mpoSelectIfdInternal(parser, ifdIndex) < 0)
		return (int)0x8000000B;
	return MPO_ERR_OK;
}

static int mpoSetIfdOffsetInternal(MpoParser *parser, int offset)
{
	MpoSegment *seg = parser->curSegment;
	if (seg->parsed == 0)
		return -8;
	if (offset > (int)seg->tiffSize - 2)
		return -17;
	uint8_t *base = seg->tiffHeader;
	seg->curBase = base;
	seg->curIfd = base + offset;
	parser->curSubIfdTag = 0;
	parser->curIfdLevel = 1;
	return 0;
}

int mpoSetIfdOffset(MpoParser *parser, int offset)
{
	if (parser == NULL)
		return MPO_ERR_INVALID_ARG;
	if (offset < 0)
		return MPO_ERR_OUT_OF_RANGE;
	int ret = mpoSetIfdOffsetInternal(parser, offset);
	if (ret >= 0)
		return MPO_ERR_OK;
	return (ret == -17) ? (int)0x80000014 : (int)0x8000000B;
}

int mpoGetTagValue(MpoParser *parser, uint16_t tag, MpoTagInfo *outInfo, void *buf, int bufSize)
{
	if (parser == NULL || outInfo == NULL)
		return MPO_ERR_INVALID_ARG;
	if (bufSize < 0)
		return MPO_ERR_OUT_OF_RANGE;
	int ret = mpoFindTag(parser, tag, (MpoTagValue *)outInfo, buf, bufSize);
	if (ret < 0) {
		switch (ret) {
		case -17: return (int)0x80000014;
		case -16: return (int)0x80000013;
		case -15: return (int)0x80000012;
		case -14: return (int)0x80000011;
		case -13: return (int)0x80000010;
		case -8:  return (int)0x8000000B;
		default:  return MPO_ERR_PARSE;
		}
	}
	return ret;
}
#endif
