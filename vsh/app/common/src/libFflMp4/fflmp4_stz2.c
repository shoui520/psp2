/*
 * SceLibFflMp4: the compact sample size table (stz2).
 */

#include "fflmp4_internal.h"

/* stz2: a raw_size of 0 means 4-bit entries, two per byte */
int fflmp4_stz2_read_raw(VuMp4Context *ctx, void *io, uint32_t count, uint64_t avail,
			 FflMp4TableCache *cache, uint8_t *dst)
{
	uint64_t size;
	uint64_t bytes_read;
	uint32_t raw_size;
	int ret;

	if (ctx == NULL || io == NULL || count == 0 || cache == NULL || dst == NULL)
		return VUMP4_ERR_INVALID_ARG;

	raw_size = cache->raw_size;
	bytes_read = 0;
	if (raw_size != 0)
		size = (uint64_t)raw_size * count;
	else
		size = (count + 1) >> 1;
	if (avail < size)
		return VUMP4_ERR_INVALID_ARG;

	ret = vump4_io_read(ctx, io, dst, size, &bytes_read);
	if (ret == VUMP4_OK && bytes_read != size)
		ret = VUMP4_ERR_IO;
	return ret;
}

int fflmp4_stz2_cache_load_next(VuMp4Context *ctx, void *io, uint32_t count, FflMp4TableCache *cache)
{
	uint32_t capacity;
	uint32_t head;
	uint32_t tail;
	uint32_t first;
	uint32_t end;
	uint32_t entry_size;
	uint32_t raw_size;
	uint32_t pos;
	uint32_t drop;
	uint32_t keep;
	uint8_t *buf;
	uint8_t *top;
	uint8_t *raw;
	int ret;

	if (ctx == NULL || io == NULL || count == 0 || cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	capacity = cache->capacity;
	if (capacity < count)
		return VUMP4_ERR_INVALID_ARG;

	head = cache->head;
	tail = cache->tail;
	end = cache->end;
	buf = cache->buf;
	first = cache->first;
	if (first == 0) {
		end = 1;
		first = 1;
		head = 0;
		tail = 0;
	}
	raw_size = cache->raw_size;
	pos = end >> 1;
	if (raw_size != 0)
		pos = end * raw_size - raw_size;

	ret = vump4_io_seek(ctx, io, (int64_t)(pos + cache->offset), 0);
	if (ret != VUMP4_OK)
		return ret;

	entry_size = cache->entry_size;
	if (capacity < tail + count) {
		drop = tail + count - capacity;
		keep = tail - head - drop;
		if (keep != 0) {
			ff4_memmove(ctx, buf, (uint64_t)(keep * entry_size),
				    buf + (tail - keep) * entry_size, (uint64_t)(keep * entry_size));
			entry_size = cache->entry_size;
		}
		tail = keep;
		cache->tail = keep;
		head = 0;
		cache->head = 0;
		cache->first = first + drop;
		first += drop;
	}

	top = buf + capacity * entry_size;
	raw = top - count * cache->raw_size;
	if (cache->raw_size == 0)
		raw = top - ((count + 1) >> 1);
	ret = fflmp4_stz2_read_raw(ctx, io, count, (uint64_t)(capacity - tail) * entry_size, cache,
				   raw);
	if (ret == VUMP4_OK) {
		ret = cache->decode(cache, 1, raw, count, buf + tail * cache->entry_size);
		if (ret == VUMP4_OK) {
			cache->cur = first;
			cache->head = head;
			cache->tail = tail + count;
			cache->first = first;
			cache->end = end + count;
		}
	}
	return ret;
}

int fflmp4_stz2_load_next(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			  int mode, FflMp4TableCache *cache)
{
	uint32_t count = 0;
	uint32_t from;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (mode == FFLMP4_CACHE_RELOAD) {
		cache->head = 0;
		cache->tail = 0;
		cache->first = 0;
		cache->end = 0;
		from = 1;
	} else {
		from = cache->end;
	}

	for (;;) {
		ret = fflmp4_cache_next_count(cache, from, &count);
		if (ret != VUMP4_OK)
			break;
		if (count == 0) {
			ret = VUMP4_ERR_FORMAT;
			break;
		}
		ret = fflmp4_stz2_cache_load_next(ctx, io, count, cache);
		if (ret != VUMP4_OK)
			break;
		if (cache->first <= sample && sample < cache->end)
			break;
		from += count;
		if (cache->entry_count < from) {
			ret = VUMP4_ERR_NOT_FOUND;
			break;
		}
	}
	return ret;
}

int fflmp4_stz2_cache_load_prev(VuMp4Context *ctx, void *io, uint32_t count, FflMp4TableCache *cache)
{
	uint32_t capacity;
	uint32_t head;
	uint32_t tail;
	uint32_t first;
	uint32_t end;
	uint32_t entry_size;
	uint32_t raw_size;
	uint32_t start;
	uint32_t pos;
	uint32_t keep;
	uint32_t moved;
	uint32_t slot;
	uint8_t *buf;
	uint8_t *dst;
	uint8_t *raw;
	int ret;

	if (ctx == NULL || io == NULL || count == 0 || cache == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (cache->capacity < count)
		return VUMP4_ERR_INVALID_ARG;

	head = cache->head;
	first = cache->first;
	buf = cache->buf;
	tail = cache->tail;
	end = cache->end;
	if (first != 0) {
		if (first < count + 1)
			return VUMP4_ERR_FORMAT;
		start = first - count - 1;
	} else {
		start = cache->entry_count - count;
	}
	raw_size = cache->raw_size;
	capacity = cache->capacity;
	if (raw_size != 0)
		pos = start * raw_size;
	else
		pos = (start + 1) >> 1;

	ret = vump4_io_seek(ctx, io, (int64_t)(pos + cache->offset), 0);
	if (ret != VUMP4_OK)
		return ret;

	entry_size = cache->entry_size;
	if (first == 0) {
		if (cache->raw_size != 0 || (cache->entry_count & 1) == 0)
			first = cache->entry_count + 1;
		else
			first = cache->entry_count + 2;
		head = capacity;
		tail = capacity;
		end = first;
	}

	if (count > head) {
		keep = tail - count;
		moved = count + capacity - tail;
		if (keep != 0) {
			ff4_memmove(ctx, buf + moved * entry_size, (uint64_t)(keep * entry_size),
				    buf + head * entry_size, (uint64_t)(keep * entry_size));
			entry_size = cache->entry_size;
		}
		head = moved;
		cache->head = moved;
		cache->tail = capacity;
		tail = capacity;
		cache->end = keep + first;
		end = keep + first;
	}

	slot = head - count;
	dst = buf + slot * entry_size;
	if (cache->raw_size != 0)
		raw = dst + count * (entry_size - cache->raw_size);
	else
		raw = dst + count * entry_size - ((count + 1) >> 1);
	ret = fflmp4_stz2_read_raw(ctx, io, count, (uint64_t)head * entry_size, cache, raw);
	if (ret == VUMP4_OK) {
		ret = cache->decode(cache, 0, raw, count, dst);
		if (ret == VUMP4_OK) {
			cache->first = first - count;
			cache->tail = tail;
			cache->end = end;
			cache->cur = first - count;
			cache->head = slot;
		}
	}
	return ret;
}

int fflmp4_stz2_cache_seek(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			   FflMp4TrackReader *reader)
{
	FflMp4TableCache *cache;
	uint32_t count;
	uint32_t from;
	int mode;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || sample == 0 || reader == NULL)
		return VUMP4_ERR_INVALID_ARG;

	mode = FFLMP4_CACHE_NONE;
	ret = fflmp4_cache_plan(sample, reader->stsz.first, reader->stsz.end,
				reader->stsz.entry_count + 1, &mode);
	if (ret == VUMP4_OK) {
		switch (mode) {
		case FFLMP4_CACHE_RELOAD_BACK:
		case FFLMP4_CACHE_PREV:
			cache = &reader->stsz;
			count = 0;
			if (mode == FFLMP4_CACHE_PREV) {
				from = cache->first - 1;
			} else {
				cache->head = 0;
				cache->tail = 0;
				cache->first = 0;
				cache->end = 0;
				from = cache->entry_count;
			}
			for (;;) {
				ret = fflmp4_cache_prev_count(cache, from, &count);
				if (ret != VUMP4_OK)
					break;
				ret = fflmp4_stz2_cache_load_prev(ctx, io, count, cache);
				if (ret != VUMP4_OK)
					break;
				if ((cache->first <= sample && sample < cache->end) || from <= count) {
					if (cache->first > sample || cache->end <= sample)
						ret = VUMP4_ERR_NOT_FOUND;
					break;
				}
				from -= count;
			}
			break;
		case FFLMP4_CACHE_NEXT:
		case FFLMP4_CACHE_RELOAD:
			ret = fflmp4_stz2_load_next(ctx, io, boxes, sample, mode, &reader->stsz);
			break;
		}
	}
	if (ret == VUMP4_ERR_FORMAT)
		fflmp4_stsz_cache_reset(reader);
	return ret;
}

int fflmp4_get_stz2_sample_size(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes,
				uint32_t sample, FflMp4TrackReader *reader, uint32_t *out_size)
{
	uint32_t *entry;
	uint32_t sample_size;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || sample == 0 || reader == NULL ||
	    out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;

	ret = VUMP4_OK;
	if (boxes->stsz_box.offset == 0)
		return VUMP4_ERR_FORMAT;
	if (boxes->sample_count == 0)
		return VUMP4_ERR_NOT_FOUND;
	sample_size = boxes->sample_size;
	if (sample_size == 0) {
		entry = NULL;
		ret = fflmp4_stz2_cache_seek(ctx, io, boxes, sample, reader);
		if (ret != VUMP4_OK)
			return ret;
		ret = fflmp4_cache_get_entry(&reader->stsz, sample, (void **)&entry);
		if (ret != VUMP4_OK)
			return ret;
		if (entry == NULL)
			return VUMP4_ERR_INTERNAL;
		sample_size = *entry;
	}
	*out_size = sample_size;
	return ret;
}

int fflmp4_decode_stz2(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst)
{
	uint32_t *out = dst;
	uint32_t phase = 0;
	uint32_t done = 0;
	uint32_t byte = 0;
	uint32_t value;
	int ret = VUMP4_OK;

	if (cache == NULL || raw == NULL || count == 0 || dst == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (cache->raw_size != 0) {
		if (cache->raw_size == 1) {
			do {
				count--;
				*out++ = *raw;
				raw += cache->raw_size;
			} while (count != 0);
		} else {
			do {
				count--;
				*out++ = vump4_be16(raw);
				raw += cache->raw_size;
			} while (count != 0);
		}
		return ret;
	}

	/* an even `end` starts in the low nibble of the first byte */
	if (cache->end != 0 && (cache->end & 1) == 0) {
		byte = *raw++;
		phase = 1;
	}
	do {
		value = byte & 0xF;
		if ((phase & 1) == 0) {
			byte = *raw++;
			value = byte >> 4;
		}
		done++;
		*out++ = value;
		phase++;
	} while (done < count);
	return ret;
}
