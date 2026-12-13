#include "iwnn_internal.h"

#define IWNN_EXT_SECTIONS		11
#define IWNN_EXT_HEADER_MAX_BYTES	0x70u
#define IWNN_EXT_INLINE_THRESHOLD	0x4B000u

#define IWNN_CACHE3_SIZE		16416u
#define IWNN_CACHE5_SIZE		16416u
#define IWNN_CACHE9_SIZE		40992u
#define IWNN_CACHE_HASH(v)		((uint8_t)(((v) >> 8) ^ (v) ^ ((v) >> 16) ^ ((v) >> 24)))

static int ReadExtHeader(struct ImeIwnnFileHandle *fh, uint32_t *hdrWords, uint32_t *outHdrBytes)
{
	uint32_t rawSize = 0;
	uint32_t hdrBytes;

	if (ImeIwnnFileSeek(fh, 16) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9D);
	if (ImeIwnnFileRead(fh, &rawSize, 4) == 0)
		return IWNN_MAKE_ERR(0x3D, 0x9D);

	hdrBytes = IwnnSwap32(rawSize) + 28u;
	*outHdrBytes = hdrBytes;
	if (hdrBytes > IWNN_EXT_HEADER_MAX_BYTES)
		return IWNN_MAKE_ERR(0x10, 0x9D);
	if (ImeIwnnFileSeek(fh, 0) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9D);
	if (ImeIwnnFileRead(fh, hdrWords, (int)hdrBytes) == 0)
		return IWNN_MAKE_ERR(0x3D, 0x9D);
	return 0;
}

static int ComputeSpan(uint32_t startOffset, uint32_t endOffset, uint32_t extraBytes,
		       uint32_t *outSize, uint32_t *outOffset)
{
	if (endOffset <= startOffset)
		return -1;
	*outOffset = startOffset;
	*outSize = (endOffset - startOffset) + extraBytes;
	return 0;
}

int IwnnExtDicParseHeader(int mode, uint32_t dicType, struct ImeIwnnFileHandle *fh,
			  uint32_t *outSizes, uint32_t *outOffsets, uint32_t *outTotalSize)
{
	uint32_t hdr[28];
	uint32_t hdrBytes;
	uint32_t i;
	uint32_t inlineMask;
	uint32_t totalBytes;
	uint32_t sum = 0;
	uint32_t secStart;
	uint32_t secEnd;
	const uint16_t *hdrU16;
	int err;

	(void)mode;
	for (i = 0; i < IWNN_EXT_SECTIONS; ++i) {
		outSizes[i] = 0;
		outOffsets[i] = 0;
	}
	*outTotalSize = 0;

	err = ReadExtHeader(fh, hdr, &hdrBytes);
	if (err < 0)
		return err;

	outSizes[0] = hdrBytes;
	outOffsets[0] = 0;

	totalBytes = hdrBytes + IwnnSwap32(hdr[3]);
	*outTotalSize = totalBytes;
	inlineMask = (totalBytes <= IWNN_EXT_INLINE_THRESHOLD) ? 7u : 1u;

	if ((int32_t)IwnnSwap32(hdr[22]) > 0) {
		secStart = IwnnSwap32(hdr[12]);
		secEnd = IwnnSwap32(hdr[13]);
		if (secEnd == 0) {
			secEnd = IwnnSwap32(hdr[14]);
			if (secEnd == 0)
				secEnd = IwnnSwap32(hdr[17]);
		}
		if (ComputeSpan(secStart, secEnd, 0, &outSizes[1], &outOffsets[1]) < 0)
			return IWNN_MAKE_ERR(0x10, 0x9D);
	}

	if ((int32_t)IwnnSwap32(hdr[23]) > 0) {
		secStart = IwnnSwap32(hdr[13]);
		if (secStart != 0) {
			secEnd = IwnnSwap32(hdr[14]);
			if (secEnd == 0)
				secEnd = IwnnSwap32(hdr[17]);
			if (ComputeSpan(secStart, secEnd, 0, &outSizes[2], &outOffsets[2]) < 0)
				return IWNN_MAKE_ERR(0x10, 0x9D);
		}
	}

	if ((int32_t)IwnnSwap32(hdr[24]) > 0) {
		secStart = IwnnSwap32(hdr[14]);
		if (secStart != 0) {
			secEnd = IwnnSwap32(hdr[17]);
			if (ComputeSpan(secStart, secEnd, 4u, &outSizes[3], &outOffsets[3]) < 0)
				return IWNN_MAKE_ERR(0x10, 0x9D);
		}
	}

	hdrU16 = (const uint16_t *)hdr;
	if ((int16_t)IwnnSwap16(hdrU16[36]) > 0 && (int16_t)IwnnSwap16(hdrU16[38]) > 0) {
		secStart = IwnnSwap32(hdr[17]);
		secEnd = IwnnSwap32(hdr[8]);
		if (ComputeSpan(secStart, secEnd, 0, &outSizes[4], &outOffsets[4]) < 0)
			return IWNN_MAKE_ERR(0x10, 0x9D);
	}

	if ((inlineMask & 2u) != 0) {
		if (IwnnSwap32(hdr[20]) != 0) {
			secStart = IwnnSwap32(hdr[8]);
			if (secStart != 0) {
				secEnd = 0;
				if (dicType == 327680u) {
					secEnd = IwnnSwap32(hdr[25]);
					if (secEnd == 0)
						secEnd = IwnnSwap32(hdr[15]);
				}
				if (secEnd == 0) {
					secEnd = IwnnSwap32(hdr[11]);
					if (secEnd == 0)
						secEnd = IwnnSwap32(hdr[9]);
				}
				if (ComputeSpan(secStart, secEnd, 4u, &outSizes[5], &outOffsets[5]) < 0)
					return IWNN_MAKE_ERR(0x10, 0x9D);
			}
		}
	} else {
		outSizes[5] = IWNN_CACHE5_SIZE;
		outOffsets[5] = 0;
	}

	if (dicType == 327680u) {
		if ((int32_t)IwnnSwap32(hdr[26]) > 0) {
			secStart = IwnnSwap32(hdr[25]);
			if (secStart != 0) {
				secEnd = IwnnSwap32(hdr[15]);
				if (ComputeSpan(secStart, secEnd, 0, &outSizes[6], &outOffsets[6]) < 0)
					return IWNN_MAKE_ERR(0x10, 0x9D);
			}
		}
		if (IwnnSwap32(hdr[20]) != 0) {
			secStart = IwnnSwap32(hdr[15]);
			if (secStart != 0) {
				secEnd = IwnnSwap32(hdr[11]);
				if (secEnd == 0)
					secEnd = IwnnSwap32(hdr[9]);
				if (ComputeSpan(secStart, secEnd, 0, &outSizes[7], &outOffsets[7]) < 0)
					return IWNN_MAKE_ERR(0x10, 0x9D);
			}
		}
	} else {
		outSizes[6] = 0;
		outSizes[7] = 0;
		outOffsets[6] = 0;
		outOffsets[7] = 0;
	}

	if (IwnnSwap32(hdr[21]) != 0) {
		secStart = IwnnSwap32(hdr[11]);
		if (secStart != 0) {
			secEnd = IwnnSwap32(hdr[9]);
			if (ComputeSpan(secStart, secEnd, 0, &outSizes[8], &outOffsets[8]) < 0)
				return IWNN_MAKE_ERR(0x10, 0x9D);
		}
	}

	if ((inlineMask & 4u) != 0) {
		if (IwnnSwap32(hdr[20]) != 0) {
			secStart = IwnnSwap32(hdr[9]);
			if (secStart != 0) {
				secEnd = IwnnSwap32(hdr[10]);
				if (ComputeSpan(secStart, secEnd, 4u, &outSizes[9], &outOffsets[9]) < 0)
					return IWNN_MAKE_ERR(0x10, 0x9D);
			}
		}
	} else {
		outSizes[9] = IWNN_CACHE9_SIZE;
		outOffsets[9] = 0;
	}

	if (IwnnSwap32(hdr[20]) != 0) {
		secStart = IwnnSwap32(hdr[10]);
		secEnd = IwnnSwap32(hdr[3]) + IwnnSwap32(hdr[4]) + 24u;
		if (secEnd <= secStart)
			return IWNN_MAKE_ERR(0x10, 0x9D);
		outSizes[10] = secEnd - secStart;
		outOffsets[10] = secStart;
	}

	for (i = 0; i < IWNN_EXT_SECTIONS; ++i)
		sum += outSizes[i];
	return (int)sum;
}

int IwnnExtDicMeasureHeader(int mode, uint32_t dicType, struct ImeIwnnFileHandle *fh)
{
	uint32_t sizes[IWNN_EXT_SECTIONS];
	uint32_t offsets[IWNN_EXT_SECTIONS];
	uint32_t totalSize = 0;

	return IwnnExtDicParseHeader(mode, dicType, fh, sizes, offsets, &totalSize);
}

static uint8_t *AlignCacheBuffer(uint8_t *p)
{
	while (((uintptr_t)p & 0x1Fu) != 0)
		++p;
	return p;
}

int IwnnExtDicLoadSections(int mode, struct IwnnDicFileHandle *handle,
			   struct ImeIwnnFileHandle *fh, uint32_t dicType,
			   void *buf, uint32_t bufSize)
{
	uint32_t sizes[IWNN_EXT_SECTIONS];
	uint32_t offsets[IWNN_EXT_SECTIONS];
	uint8_t *cursor = (uint8_t *)buf;
	uint32_t i;
	int needed;

	handle->dicType = dicType;
	handle->file = fh;
	needed = IwnnExtDicParseHeader(mode, dicType, fh, sizes, offsets, &handle->totalSize);
	if (needed < 0)
		return needed;
	if ((uint32_t)needed > bufSize)
		return IWNN_MAKE_ERR(0x2C, 0x9E);

	handle->loadFlags = (handle->totalSize <= IWNN_EXT_INLINE_THRESHOLD) ? 7u : 1u;

	for (i = 0; i < IWNN_EXT_SECTIONS; ++i) {
		uint32_t sz = sizes[i];
		uint32_t off = offsets[i];

		if (sz == 0) {
			handle->sections[i] = NULL;
			continue;
		}
		if (i == 3 || i == 5) {
			if ((handle->loadFlags & 1u) != 0 && i == 3) {
				uint32_t *wordPtr = (uint32_t *)cursor;
				*wordPtr = IwnnSwap32(off);
				if (IwnnExtDicReadRaw(handle, off, sz - 4u, wordPtr + 1) < 0)
					return IWNN_MAKE_ERR(0x3D, 0x9E);
				handle->sections[i] = wordPtr;
				cursor += sz;
				continue;
			}
			if ((handle->loadFlags & 2u) != 0 && i == 5) {
				uint32_t *wordPtr = (uint32_t *)cursor;
				*wordPtr = IwnnSwap32(off);
				if (IwnnExtDicReadRaw(handle, off, sz - 4u, wordPtr + 1) < 0)
					return IWNN_MAKE_ERR(0x3D, 0x9E);
				handle->sections[i] = wordPtr;
				cursor += sz;
				continue;
			}
			{
				uint32_t *cache = (uint32_t *)AlignCacheBuffer(cursor);
				uint32_t bucket;
				for (bucket = 0; bucket < 256u; ++bucket)
					cache[bucket * 16u] = 0;
				handle->sections[i] = cache;
				cursor += sz;
			}
			continue;
		}
		if (i == 9) {
			if ((handle->loadFlags & 4u) != 0) {
				uint32_t *wordPtr = (uint32_t *)cursor;
				*wordPtr = IwnnSwap32(off);
				if (IwnnExtDicReadRaw(handle, off, sz - 4u, wordPtr + 1) < 0)
					return IWNN_MAKE_ERR(0x3D, 0x9E);
				handle->sections[i] = wordPtr;
				cursor += sz;
			} else {
				uint32_t *cache = (uint32_t *)AlignCacheBuffer(cursor);
				uint32_t bucket;
				for (bucket = 0; bucket < 256u; ++bucket)
					cache[bucket * 40u] = 0;
				handle->sections[i] = cache;
				cursor += sz;
			}
			continue;
		}
		if (IwnnExtDicReadRaw(handle, off, sz, cursor) < 0)
			return IWNN_MAKE_ERR(0x3D, 0x9E);
		handle->sections[i] = cursor;
		cursor += sz;
	}
	return 0;
}

int IwnnExtDicReadRaw(struct IwnnDicFileHandle *handle, uint32_t offset,
		      uint32_t size, void *dst)
{
	if (ImeIwnnFileSeek(handle->file, (int)offset) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9F);
	if (ImeIwnnFileRead(handle->file, dst, (int)size) != 0)
		return 1;
	return IWNN_MAKE_ERR(0x3D, 0x9F);
}

static inline int LookupSmallCache(struct IwnnDicFileHandle *handle, uint32_t *cache,
			    uint32_t inlineFlag, uint32_t offset, uint32_t size,
			    void **outPtr)
{
	uint32_t alignDelta = 0;
	uint32_t alignedOff = offset;
	uint32_t bucketIdx;
	uint32_t *bucket;
	uint32_t toRead;

	if ((handle->loadFlags & inlineFlag) != 0) {
		uint32_t base = IwnnSwap32(cache[0]);
		*outPtr = (uint8_t *)(cache + 1) + (offset - base);
		return 1;
	}

	if (size < 16u) {
		alignDelta = offset & 0xFu;
		alignedOff = offset - alignDelta;
	}
	bucketIdx = (uint32_t)IWNN_CACHE_HASH(alignedOff) * 16u;
	bucket = &cache[bucketIdx];
	if (bucket[0] == alignedOff) {
		*outPtr = (uint8_t *)(bucket + 8) + alignDelta;
		return 1;
	}
	if (ImeIwnnFileSeek(handle->file, (int)alignedOff) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9F);
	toRead = 32u;
	if (alignedOff + 32u > handle->totalSize)
		toRead = handle->totalSize - alignedOff;
	if (ImeIwnnFileRead(handle->file, bucket + 8, (int)toRead) == 0) {
		bucket[0] = 0;
		return IWNN_MAKE_ERR(0x3D, 0x9F);
	}
	bucket[0] = alignedOff;
	*outPtr = (uint8_t *)(bucket + 8) + alignDelta;
	return 1;
}

int IwnnExtDicGetCachePtr(struct IwnnDicFileHandle *handle, uint32_t sectionIdx,
			  uint32_t offset, uint32_t size, void **outPtr)
{
	uint32_t *cache;
	uint32_t alignDelta = 0;
	uint32_t alignedOff = offset;
	uint32_t bucketIdx;
	uint32_t *bucket;
	uint32_t toRead;

	switch (sectionIdx) {
	case 3:
		cache = (uint32_t *)handle->sections[3];
		if (cache == NULL)
			return IWNN_MAKE_ERR(0x10, 0x9F);
		return LookupSmallCache(handle, cache, 1u, offset, size, outPtr);
	case 5:
		cache = (uint32_t *)handle->sections[5];
		return LookupSmallCache(handle, cache, 2u, offset, size, outPtr);
	case 9:
		cache = (uint32_t *)handle->sections[9];
		if ((handle->loadFlags & 4u) != 0) {
			uint32_t base = IwnnSwap32(cache[0]);
			*outPtr = (uint8_t *)(cache + 1) + (offset - base);
			return 1;
		}
		if (size < 64u) {
			alignDelta = offset & 0x3Fu;
			alignedOff = offset - alignDelta;
		}
		bucketIdx = (uint32_t)IWNN_CACHE_HASH(alignedOff) * 40u;
		bucket = &cache[bucketIdx];
		if (bucket[0] == alignedOff) {
			*outPtr = (uint8_t *)(bucket + 8) + alignDelta;
			return 1;
		}
		if (ImeIwnnFileSeek(handle->file, (int)alignedOff) != 0)
			return IWNN_MAKE_ERR(0x3C, 0x9F);
		toRead = 128u;
		if (alignedOff + 128u > handle->totalSize)
			toRead = handle->totalSize - alignedOff;
		if (ImeIwnnFileRead(handle->file, bucket + 8, (int)toRead) == 0) {
			bucket[0] = 0;
			return IWNN_MAKE_ERR(0x3D, 0x9F);
		}
		bucket[0] = alignedOff;
		*outPtr = (uint8_t *)(bucket + 8) + alignDelta;
		return 1;
	default:
		return IWNN_MAKE_ERR(0x37, 0x9F);
	}
}
