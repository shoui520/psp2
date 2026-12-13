/*
 * SceLibFflMp4: the table cache shared by the sample tables.
 *
 * Each sample table (stts, ctts, stsc, stsz, stco/co64, stss) is read through a FflMp4TableCache:
 * runs of up to 1000 entries are read from the file, decoded and kept in a ring buffer, and the
 * lookups move the cached window forwards or backwards over the table.
 */

#include "fflmp4_internal.h"

/* where `index` lies against the cached entries [first, end) of a table of limit-1 entries */
int fflmp4_cache_plan(uint64_t index, uint64_t first, uint64_t end, uint64_t limit, int *out_mode)
{
	int ret = VUMP4_OK;
	int mode;

	if (out_mode == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (index >= limit)
		return VUMP4_ERR_NOT_FOUND;

	if (end == 0) {
		mode = FFLMP4_CACHE_RELOAD;
		if (limit - index < index)
			mode = FFLMP4_CACHE_RELOAD_BACK;
	} else if (first <= index && index < end) {
		mode = FFLMP4_CACHE_HIT;
	} else if (first <= index) {
		mode = FFLMP4_CACHE_NEXT;
		if (limit - index < index - end)
			mode = FFLMP4_CACHE_RELOAD_BACK;
	} else {
		mode = FFLMP4_CACHE_PREV;
		if (index <= first - index)
			mode = FFLMP4_CACHE_RELOAD;
	}
	*out_mode = mode;
	return ret;
}

/* which way to scan the cached entries [first, end) from `cur` to reach `index` */
int fflmp4_cache_scan_plan(uint64_t index, uint64_t first, uint64_t cur, uint64_t end, int *out_mode)
{
	int ret = VUMP4_OK;
	int mode;

	if (out_mode == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (index < first || index >= end)
		return VUMP4_ERR_NOT_FOUND;

	if (cur <= index) {
		mode = FFLMP4_CACHE_NEXT;
		if (end != cur) {
			mode = FFLMP4_CACHE_UP;
			if (end - index < index - cur)
				mode = FFLMP4_CACHE_NEXT;
		}
	} else {
		mode = FFLMP4_CACHE_PREV;
		if (cur != first) {
			mode = FFLMP4_CACHE_DOWN;
			if (index - first < cur - index)
				mode = FFLMP4_CACHE_PREV;
		}
	}
	*out_mode = mode;
	ret = VUMP4_OK;
	return ret;
}

int fflmp4_cache_seek(VuMp4Context *ctx, void *io, FflMp4TableCache *cache, uint32_t index)
{
	if (ctx == NULL || io == NULL || cache == NULL)
		return VUMP4_ERR_INVALID_ARG;
	return vump4_io_seek(ctx, io, (int64_t)(cache->offset + index * cache->raw_size), 0);
}

__attribute__((noinline)) int fflmp4_cache_read_raw(VuMp4Context *ctx, void *io, uint32_t count, uint64_t avail,
			  FflMp4TableCache *cache, uint8_t *dst)
{
	uint64_t size;
	uint64_t bytes_read;
	int ret;

	if (ctx == NULL || io == NULL || count == 0 || cache == NULL || dst == NULL)
		return VUMP4_ERR_INVALID_ARG;

	size = (uint64_t)cache->raw_size * count;
	bytes_read = 0;
	if (avail < size)
		return VUMP4_ERR_INVALID_ARG;

	ret = vump4_io_read(ctx, io, dst, size, &bytes_read);
	if (ret == VUMP4_OK && bytes_read != size)
		ret = VUMP4_ERR_IO;
	return ret;
}

/* read the next `count` entries after the cached ones */
int fflmp4_cache_load_next(VuMp4Context *ctx, void *io, uint32_t count, FflMp4TableCache *cache)
{
	uint32_t capacity;
	uint32_t head;
	uint32_t tail;
	uint32_t first;
	uint32_t end;
	uint32_t entry_size;
	uint32_t drop;
	uint32_t keep;
	uint8_t *buf;
	uint8_t *raw;
	int ret;

	if (ctx == NULL || io == NULL || count == 0 || cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	capacity = cache->capacity;
	if (capacity < count)
		return VUMP4_ERR_INVALID_ARG;

	head = cache->head;
	tail = cache->tail;
	first = cache->first;
	buf = cache->buf;
	end = cache->end;
	entry_size = cache->entry_size;
	if (first == 0) {
		first = 1;
		end = 1;
		head = 0;
		tail = 0;
	}

	if (capacity < tail + count) {
		drop = tail + count - capacity;
		keep = tail - head - drop;
		if (keep != 0) {
			ff4_memmove(ctx, buf, (uint64_t)(keep * entry_size),
				      buf + (tail - keep) * entry_size, (uint64_t)(keep * entry_size));
			entry_size = cache->entry_size;
		}
		tail = keep;
		cache->tail = tail;
		head = 0;
		cache->head = 0;
		first += drop;
		cache->first = first;
	}

	raw = buf + capacity * entry_size - count * cache->raw_size;
	ret = fflmp4_cache_read_raw(ctx, io, count, (uint64_t)(capacity - tail) * entry_size, cache,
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

/* read the `count` entries before the cached ones */
int fflmp4_cache_load_prev(VuMp4Context *ctx, void *io, uint32_t count, FflMp4TableCache *cache)
{
	uint32_t capacity;
	uint32_t head;
	uint32_t tail;
	uint32_t first;
	uint32_t end;
	uint32_t entry_size;
	uint32_t start;
	uint32_t keep;
	uint32_t moved;
	uint32_t slot;
	uint8_t *buf;
	uint8_t *dst;
	uint8_t *raw;
	int ret;

	if (ctx == NULL || io == NULL || count == 0 || cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	capacity = cache->capacity;
	if (capacity < count)
		return VUMP4_ERR_INVALID_ARG;

	head = cache->head;
	tail = cache->tail;
	first = cache->first;
	buf = cache->buf;
	end = cache->end;
	if (first == 0) {
		start = cache->entry_count - count;
	} else {
		if (first < count + 1)
			return VUMP4_ERR_FORMAT;
		start = first - count - 1;
	}

	ret = vump4_io_seek(ctx, io, (int64_t)(cache->offset + start * cache->raw_size), 0);
	if (ret != VUMP4_OK)
		return ret;

	entry_size = cache->entry_size;
	if (first == 0) {
		head = capacity;
		first = cache->entry_count + 1;
		tail = capacity;
		end = first;
	}

	if (count > head) {
		keep = tail - count;
		moved = capacity + count - tail;
		if (keep != 0) {
			ff4_memmove(ctx, buf + moved * entry_size, (uint64_t)(keep * entry_size),
				      buf + head * entry_size, (uint64_t)(keep * entry_size));
			entry_size = cache->entry_size;
		}
		head = moved;
		cache->head = head;
		cache->tail = capacity;
		tail = capacity;
		end = first + keep;
		cache->end = end;
	}

	slot = head - count;
	dst = buf + slot * entry_size;
	raw = dst + count * (entry_size - cache->raw_size);
	ret = fflmp4_cache_read_raw(ctx, io, count, (uint64_t)head * entry_size, cache, raw);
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

/* entries to read after entry `from` */
int fflmp4_cache_next_count(FflMp4TableCache *cache, uint32_t from, uint32_t *out_count)
{
	uint32_t count = FFLMP4_CACHE_RUN;
	int ret = VUMP4_OK;
	uint32_t entry_count;
	uint32_t capacity;

	if (cache == NULL || from == 0 || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;

	entry_count = cache->entry_count;
	capacity = cache->capacity;
	if (capacity < FFLMP4_CACHE_RUN)
		count = capacity;
	if (entry_count < from + count - 1)
		count = entry_count - from + 1;
	*out_count = count;
	return ret;
}

/* entries to read before entry `from` */
int fflmp4_cache_prev_count(FflMp4TableCache *cache, uint32_t from, uint32_t *out_count)
{
	uint32_t count = FFLMP4_CACHE_RUN;
	int ret = VUMP4_OK;
	uint32_t capacity;

	if (cache == NULL || from == 0 || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;

	capacity = cache->capacity;
	if (capacity < FFLMP4_CACHE_RUN)
		count = capacity;
	if (from < count)
		count = from;
	*out_count = count;
	return ret;
}

int fflmp4_cache_get_entry(FflMp4TableCache *cache, uint32_t index, void **out_entry)
{
	int ret = VUMP4_OK;
	uint32_t first;

	if (cache == NULL || index == 0 || out_entry == NULL)
		return VUMP4_ERR_INVALID_ARG;

	first = cache->first;
	if (index < first || cache->end <= index)
		return VUMP4_ERR_NOT_FOUND;
	*out_entry = cache->buf + cache->entry_size * (index - first + cache->head);
	return ret;
}
