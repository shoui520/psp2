/*
 * SceLibFflMp4: the chunk offset table (stco/co64).
 */

#include "fflmp4_internal.h"

int fflmp4_stco_cache_reset(FflMp4TrackReader *reader)
{
	if (reader != NULL) {
		reader->stco.first = 0;
		reader->stco.end = 0;
		reader->stco.cur = 0;
		reader->stco.head = 0;
		reader->stco.tail = 0;
	}
	return VUMP4_OK;
}

static int fflmp4_stco_load_next(VuMp4Context *ctx, void *io, int mode, uint32_t chunk,
				 FflMp4TableCache *cache)
{
	uint32_t from;
	uint32_t count = 0;
	int ret;

	if (cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (mode == FFLMP4_CACHE_RELOAD) {
		cache->head = 0;
		from = 1;
		cache->tail = 0;
		cache->first = 0;
		cache->end = 0;
	} else {
		from = cache->end;
	}

	ret = fflmp4_cache_seek(ctx, io, cache, from - 1);
	if (ret != VUMP4_OK)
		return ret;

	for (;;) {
		ret = fflmp4_cache_next_count(cache, from, &count);
		if (ret != VUMP4_OK)
			break;
		if (count == 0) {
			ret = VUMP4_ERR_FORMAT;
			break;
		}
		ret = fflmp4_cache_load_next(ctx, io, count, cache);
		if (ret != VUMP4_OK)
			break;
		if (cache->first <= chunk && chunk < cache->end)
			break;
		from += count;
		if (cache->entry_count < from) {
			ret = VUMP4_ERR_NOT_FOUND;
			break;
		}
	}
	return ret;
}

static int fflmp4_stco_load_prev(VuMp4Context *ctx, void *io, int mode, uint32_t chunk,
				 FflMp4TableCache *cache)
{
	uint32_t from;
	uint32_t count = 0;
	int ret;

	if (cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (mode == FFLMP4_CACHE_PREV) {
		from = cache->first - 1;
	} else {
		from = cache->entry_count;
		cache->head = 0;
		cache->tail = 0;
		cache->first = 0;
		cache->end = 0;
	}

	for (;;) {
		ret = fflmp4_cache_prev_count(cache, from, &count);
		if (ret != VUMP4_OK)
			break;
		ret = fflmp4_cache_load_prev(ctx, io, count, cache);
		if (ret != VUMP4_OK)
			break;
		if ((cache->first <= chunk && chunk < cache->end) || from <= count) {
			if (cache->first > chunk || cache->end <= chunk)
				ret = VUMP4_ERR_NOT_FOUND;
			break;
		}
		from -= count;
	}
	return ret;
}

/* chunk offset of `chunk` (stco or co64) */
int fflmp4_get_chunk_offset(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t chunk,
			    FflMp4TrackReader *reader, uint64_t *out_offset)
{
	int mode = FFLMP4_CACHE_NONE;
	uint64_t *entry = NULL;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || chunk == 0 || reader == NULL ||
	    out_offset == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (boxes->stco_box.offset == 0) {
		ret = VUMP4_ERR_FORMAT;
	} else {
		if (boxes->chunk_count == 0)
			return VUMP4_ERR_NOT_FOUND;

		ret = fflmp4_cache_plan(chunk, reader->stco.first, reader->stco.end,
					reader->stco.entry_count + 1, &mode);
		if (ret == VUMP4_OK) {
			switch (mode) {
			case FFLMP4_CACHE_RELOAD_BACK:
			case FFLMP4_CACHE_PREV:
				ret = fflmp4_stco_load_prev(ctx, io, mode, chunk, &reader->stco);
				break;
			case FFLMP4_CACHE_NEXT:
			case FFLMP4_CACHE_RELOAD:
				ret = fflmp4_stco_load_next(ctx, io, mode, chunk, &reader->stco);
				break;
			}
			if (ret == VUMP4_OK) {
				ret = fflmp4_cache_get_entry(&reader->stco, chunk, (void **)&entry);
				if (ret == VUMP4_OK) {
					if (entry == NULL)
						return VUMP4_ERR_INTERNAL;
					*out_offset = *entry;
				}
			}
		}
		if (ret != VUMP4_ERR_FORMAT)
			return ret;
	}
	fflmp4_stco_cache_reset(reader);
	return ret;
}

int fflmp4_decode_stco(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst)
{
	uint64_t *out = dst;
	int ret = VUMP4_OK;

	if (cache == NULL || raw == NULL || count == 0 || dst == NULL)
		return VUMP4_ERR_INVALID_ARG;
	do {
		*out = vump4_be32(raw);
		raw += 4;
		count--;
		out++;
	} while (count != 0);
	return ret;
}

int fflmp4_decode_co64(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst)
{
	uint64_t *out = dst;
	int ret = VUMP4_OK;

	if (cache == NULL || raw == NULL || count == 0 || dst == NULL)
		return VUMP4_ERR_INVALID_ARG;
	do {
		*out = ((uint64_t)raw[0] << 56) | ((uint64_t)raw[1] << 48) | ((uint64_t)raw[2] << 40) |
		       ((uint64_t)raw[3] << 32) | ((uint64_t)raw[4] << 24) | ((uint64_t)raw[5] << 16) |
		       ((uint64_t)raw[6] << 8) | (uint64_t)raw[7];
		count--;
		raw += 8;
		out++;
	} while (count != 0);
	return ret;
}
