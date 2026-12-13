#include "iwnn_internal.h"

#define IWNN_EXT_SECTIONS		11
#define IWNN_EXT_HEADER_MAX_BYTES	0x70u
#define IWNN_EXT_INLINE_THRESHOLD	0x4B000u

#define IWNN_CACHE3_SIZE		16416u
#define IWNN_CACHE5_SIZE		16416u
#define IWNN_CACHE9_SIZE		40992u
#define IWNN_CACHE_HASH(v)		((uint8_t)(((v) >> 8) ^ (v) ^ ((v) >> 16) ^ ((v) >> 24)))

int IwnnExtDicParseHeader(void *work, uint32_t dicType, struct ImeIwnnFileHandle *fh,
			  uint32_t *outSizes, uint32_t *outOffsets, uint32_t *outTotalSize)
{
	uint32_t hdr[28];
	const uint8_t *hdrBytesPtr = (const uint8_t *)(const void *)hdr;
	uint32_t hdrBytes;
	uint32_t i;
	uint8_t inlineMask;
	uint32_t totalBytes;
	uint32_t sum = 0;
	uint32_t secStart;
	uint32_t secSize;
	uint32_t secEnd;

	(void)work;
	for (i = 0; i < IWNN_EXT_SECTIONS; ++i) {
		outSizes[i] = 0;
		outOffsets[i] = 0;
	}
	*outTotalSize = 0;

	if (ImeIwnnFileSeek(fh, 16, 0) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9D);
	if (ImeIwnnFileRead(fh, hdr, 4) == 0)
		return IWNN_MAKE_ERR(0x3D, 0x9D);

	hdrBytes = IwnnSwap32(hdr[0]) + 28u;
	outSizes[0] = hdrBytes;
	outOffsets[0] = 0;
	if (hdrBytes > IWNN_EXT_HEADER_MAX_BYTES)
		return IWNN_MAKE_ERR(0x10, 0x9D);
	if (ImeIwnnFileSeek(fh, 0, 0) != 0)
		return IWNN_MAKE_ERR(0x3C, 0x9D);
	if (ImeIwnnFileRead(fh, hdr, (int)hdrBytes) == 0)
		return IWNN_MAKE_ERR(0x3D, 0x9D);

	totalBytes = outSizes[0] + IwnnSwap32(hdr[3]);
	*outTotalSize = totalBytes;
	inlineMask = (totalBytes <= IWNN_EXT_INLINE_THRESHOLD) ? 7u : 1u;

	secStart = 0;
	secSize = 0;
	if ((int32_t)IwnnSwap32(hdr[22]) > 0) {
		secStart = IwnnSwap32(hdr[12]);
		secEnd = IwnnSwap32(hdr[13]);
		if (secEnd == 0) {
			secEnd = IwnnSwap32(hdr[14]);
			if (secEnd == 0)
				secEnd = IwnnSwap32(hdr[17]);
		}
		if (secEnd <= secStart)
			return IWNN_MAKE_ERR(0x10, 0x9D);
		secSize = secEnd - secStart;
	}
	outSizes[1] = secSize;
	outOffsets[1] = secStart;

	secStart = 0;
	secSize = 0;
	if ((int32_t)IwnnSwap32(hdr[23]) > 0) {
		secStart = IwnnSwap32(hdr[13]);
		if (secStart != 0) {
			secEnd = IwnnSwap32(hdr[14]);
			if (secEnd == 0)
				secEnd = IwnnSwap32(hdr[17]);
			if (secEnd <= secStart)
				return IWNN_MAKE_ERR(0x10, 0x9D);
			secSize = secEnd - secStart;
		}
	}
	outSizes[2] = secSize;
	outOffsets[2] = secStart;

	if ((inlineMask & 1u) != 0) {
		secStart = 0;
		secSize = 0;
		if ((int32_t)IwnnSwap32(hdr[24]) > 0) {
			secStart = IwnnSwap32(hdr[14]);
			if (secStart != 0) {
				secEnd = IwnnSwap32(hdr[17]);
				if (secEnd <= secStart)
					return IWNN_MAKE_ERR(0x10, 0x9D);
				secSize = (secEnd - secStart) + 4u;
			}
		}
		outSizes[3] = secSize;
		outOffsets[3] = secStart;
	} else {
		outSizes[3] = IWNN_CACHE3_SIZE;
		outOffsets[3] = 0;
	}

	secStart = 0;
	secSize = 0;
	if ((int16_t)IwnnReadBe16(&hdrBytesPtr[72]) > 0 &&
	    (int16_t)IwnnReadBe16(&hdrBytesPtr[76]) > 0) {
		secStart = IwnnSwap32(hdr[17]);
		secEnd = IwnnSwap32(hdr[8]);
		if (secEnd <= secStart)
			return IWNN_MAKE_ERR(0x10, 0x9D);
		secSize = secEnd - secStart;
	}
	outSizes[4] = secSize;
	outOffsets[4] = secStart;

	if ((inlineMask & 2u) != 0) {
		secStart = 0;
		secSize = 0;
		if (IwnnSwap32(hdr[20]) != 0) {
			secStart = IwnnSwap32(hdr[8]);
			if (secStart != 0) {
				if (dicType != 327680u ||
				    ((secEnd = IwnnSwap32(hdr[25])) == 0 &&
				     (secEnd = IwnnSwap32(hdr[15])) == 0)) {
					secEnd = IwnnSwap32(hdr[11]);
					if (secEnd == 0)
						secEnd = IwnnSwap32(hdr[9]);
				}
				if (secEnd <= secStart)
					return IWNN_MAKE_ERR(0x10, 0x9D);
				secSize = (secEnd - secStart) + 4u;
			}
		}
	} else {
		secSize = IWNN_CACHE5_SIZE;
		secStart = 0;
	}
	outSizes[5] = secSize;
	outOffsets[5] = secStart;

	if (dicType == 327680u) {
		secStart = 0;
		secSize = 0;
		if ((int32_t)IwnnSwap32(hdr[26]) > 0) {
			secStart = IwnnSwap32(hdr[25]);
			if (secStart != 0) {
				secEnd = IwnnSwap32(hdr[15]);
				if (secEnd <= secStart)
					return IWNN_MAKE_ERR(0x10, 0x9D);
				secSize = secEnd - secStart;
			}
		}
		outSizes[6] = secSize;
		outOffsets[6] = secStart;

		secStart = 0;
		secSize = 0;
		if (IwnnSwap32(hdr[20]) != 0) {
			secStart = IwnnSwap32(hdr[15]);
			if (secStart != 0) {
				secEnd = IwnnSwap32(hdr[11]);
				if (secEnd == 0)
					secEnd = IwnnSwap32(hdr[9]);
				if (secEnd <= secStart)
					return IWNN_MAKE_ERR(0x10, 0x9D);
				secSize = secEnd - secStart;
			}
		}
		outSizes[7] = secSize;
		outOffsets[7] = secStart;
	} else {
		outSizes[6] = 0;
		outSizes[7] = 0;
		outOffsets[6] = 0;
		outOffsets[7] = 0;
	}

	secStart = 0;
	secSize = 0;
	if (IwnnSwap32(hdr[21]) != 0) {
		secStart = IwnnSwap32(hdr[11]);
		if (secStart != 0) {
			secEnd = IwnnSwap32(hdr[9]);
			if (secEnd <= secStart)
				return IWNN_MAKE_ERR(0x10, 0x9D);
			secSize = secEnd - secStart;
		}
	}
	outSizes[8] = secSize;
	outOffsets[8] = secStart;

	if ((inlineMask & 4u) != 0) {
		secStart = 0;
		secSize = 0;
		if (IwnnSwap32(hdr[20]) != 0) {
			secStart = IwnnSwap32(hdr[9]);
			if (secStart != 0) {
				secEnd = IwnnSwap32(hdr[10]);
				if (secEnd <= secStart)
					return IWNN_MAKE_ERR(0x10, 0x9D);
				secSize = (secEnd - secStart) + 4u;
			}
		}
		outSizes[9] = secSize;
		outOffsets[9] = secStart;
	} else {
		outSizes[9] = IWNN_CACHE9_SIZE;
		outOffsets[9] = 0;
	}

	secStart = 0;
	secSize = 0;
	if (IwnnSwap32(hdr[20]) != 0) {
		secStart = IwnnSwap32(hdr[10]);
		secEnd = IwnnSwap32(hdr[3]) + IwnnSwap32(hdr[4]) + 24u;
		if (secEnd <= secStart)
			return IWNN_MAKE_ERR(0x10, 0x9D);
		secSize = secEnd - secStart;
	}
	outSizes[10] = secSize;
	outOffsets[10] = secStart;

	for (i = 0; i < IWNN_EXT_SECTIONS; ++i)
		sum += outSizes[i];
	return (int)sum;
}

int IwnnExtDicMeasureHeader(void *work, uint32_t dicType, struct ImeIwnnFileHandle *fh)
{
	uint32_t sizes[IWNN_EXT_SECTIONS];
	uint32_t offsets[IWNN_EXT_SECTIONS];
	uint32_t totalSize;

	return IwnnExtDicParseHeader(work, dicType, fh, sizes, offsets, &totalSize);
}

int IwnnExtDicLoadSections(void *work, struct IwnnDicFileHandle *handle,
			   uint32_t dicType, struct ImeIwnnFileHandle *fh,
			   void *buf, uint32_t bufSize)
{
	uint32_t sizes[IWNN_EXT_SECTIONS];
	uint32_t offsets[IWNN_EXT_SECTIONS];
	uint8_t *cursor = (uint8_t *)buf;
	int i;
	int needed;

	handle->dicType = dicType;
	handle->file = fh;
	needed = IwnnExtDicParseHeader(work, dicType, fh, sizes, offsets, &handle->totalSize);
	if (needed < 0)
		return needed;
	if ((uint32_t)needed > bufSize)
		return IWNN_MAKE_ERR(0x10, 0x9E);

	handle->loadFlags = (handle->totalSize <= IWNN_EXT_INLINE_THRESHOLD) ? 7u : 1u;

	for (i = 0; i < IWNN_EXT_SECTIONS; ++i) {
		if (sizes[i] == 0) {
			handle->sections[i] = NULL;
			continue;
		}
		switch (i) {
		case 0:
		case 1:
		case 2:
		case 4:
		case 6:
		case 7:
		case 8:
		case 10:
			if (IwnnExtDicReadRaw(handle, offsets[i], sizes[i], cursor) < 0)
				return IWNN_MAKE_ERR(0x3D, 0x9E);
			handle->sections[i] = cursor;
			cursor += sizes[i];
			break;
		case 9:
			if ((handle->loadFlags & 4u) != 0) {
				uint32_t *wordPtr = (uint32_t *)(void *)cursor;
				*wordPtr = IwnnSwap32(offsets[i]);
				if (IwnnExtDicReadRaw(handle, offsets[i], sizes[i] - 4u, wordPtr + 1) < 0)
					return IWNN_MAKE_ERR(0x3D, 0x9E);
				handle->sections[i] = wordPtr;
			} else {
				uint8_t *aligned = cursor;
				uint32_t *cache;
				uint32_t bucket;
				while (((uintptr_t)aligned & 0x1Fu) != 0)
					++aligned;
				cache = (uint32_t *)(void *)aligned;
				for (bucket = 0; bucket < 256u; ++bucket)
					cache[bucket * 40u] = 0;
				handle->sections[i] = cache;
			}
			cursor += sizes[i];
			break;
		case 5:
			if ((handle->loadFlags & 2u) != 0) {
				uint32_t *wordPtr = (uint32_t *)(void *)cursor;
				*wordPtr = IwnnSwap32(offsets[i]);
				if (IwnnExtDicReadRaw(handle, offsets[i], sizes[i] - 4u, wordPtr + 1) < 0)
					return IWNN_MAKE_ERR(0x3D, 0x9E);
				handle->sections[i] = wordPtr;
			} else {
				uint8_t *aligned = cursor;
				uint32_t *cache;
				uint32_t bucket;
				while (((uintptr_t)aligned & 0x1Fu) != 0)
					++aligned;
				cache = (uint32_t *)(void *)aligned;
				for (bucket = 0; bucket < 256u; ++bucket)
					cache[bucket * 16u] = 0;
				handle->sections[i] = cache;
			}
			cursor += sizes[i];
			break;
		case 3:
			if ((handle->loadFlags & 1u) != 0) {
				uint32_t *wordPtr = (uint32_t *)(void *)cursor;
				*wordPtr = IwnnSwap32(offsets[i]);
				if (IwnnExtDicReadRaw(handle, offsets[i], sizes[i] - 4u, wordPtr + 1) < 0)
					return IWNN_MAKE_ERR(0x3D, 0x9E);
				handle->sections[i] = wordPtr;
			} else {
				uint8_t *aligned = cursor;
				uint32_t *cache;
				uint32_t bucket;
				while (((uintptr_t)aligned & 0x1Fu) != 0)
					++aligned;
				cache = (uint32_t *)(void *)aligned;
				for (bucket = 0; bucket < 256u; ++bucket)
					cache[bucket * 16u] = 0;
				handle->sections[i] = cache;
			}
			cursor += sizes[i];
			break;
		default:
			return IWNN_MAKE_ERR(0x10, 0x9E);
		}
	}
	return 0;
}

__attribute__((noinline)) int IwnnExtDicReadRaw(struct IwnnDicFileHandle *handle, uint32_t offset,
						uint32_t size, void *dst)
{
	if (ImeIwnnFileSeek(handle->file, (int)offset, 0) != 0)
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
	if (ImeIwnnFileSeek(handle->file, (int)alignedOff, 0) != 0)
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
			  uint32_t offset, uint32_t size, void **outPtr, int cacheSlot)
{
	uint32_t *cache;
	uint32_t alignDelta = 0;
	uint32_t alignedOff = offset;
	uint32_t bucketIdx;
	uint32_t *bucket;
	uint32_t toRead;
	(void)cacheSlot;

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
		if (ImeIwnnFileSeek(handle->file, (int)alignedOff, 0) != 0)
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
