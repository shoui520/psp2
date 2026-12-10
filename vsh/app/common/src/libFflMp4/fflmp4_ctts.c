/*
 * SceLibFflMp4: the composition offset table (ctts).
 */

#include "fflmp4_internal.h"

int fflmp4_ctts_cache_reset(FflMp4TrackReader *reader)
{
	if (reader != NULL) {
		reader->ctts.table.first = 0;
		reader->ctts.table.end = 0;
		reader->ctts.table.cur = 0;
		reader->ctts.table.head = 0;
		reader->ctts.table.tail = 0;
		reader->ctts.range_first = 0;
		reader->ctts.range_end = 0;
		reader->ctts.range_cur = 0;
	}
	return VUMP4_OK;
}

static int fflmp4_ctts_load_next(VuMp4Context *ctx, void *io, int mode, uint32_t sample,
				 FflMp4RangeCache *cache)
{
	FflMp4CttsEntry *entry = NULL;
	uint32_t count = 0;
	uint32_t from;
	uint32_t seek;
	uint32_t capacity;
	uint32_t range_first;
	uint32_t range_end;
	int ret;

	if (cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (mode == FFLMP4_CACHE_RELOAD) {
		seek = 0;
		cache->table.head = 0;
		from = 1;
		cache->table.tail = 0;
		cache->table.first = 0;
		cache->table.end = 0;
	} else {
		from = cache->table.end;
		seek = from - 1;
	}

	ret = fflmp4_cache_seek(ctx, io, &cache->table, seek);
	if (ret != VUMP4_OK)
		return ret;

	for (;;) {
		ret = fflmp4_cache_next_count(&cache->table, from, &count);
		if (ret != VUMP4_OK)
			break;
		if (count == 0) {
			ret = VUMP4_ERR_FORMAT;
			break;
		}
		if (cache->table.first != 0) {
			capacity = cache->table.capacity;
			if (capacity != 1 && capacity <= count && capacity != cache->table.entry_count)
				count = capacity - 1;
		}
		ret = fflmp4_cache_load_next(ctx, io, count, &cache->table);
		if (ret != VUMP4_OK)
			break;
		ret = fflmp4_cache_get_entry(&cache->table, cache->table.first, (void **)&entry);
		if (ret != VUMP4_OK)
			break;
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
			break;
		}
		range_first = entry->first_sample;
		ret = fflmp4_cache_get_entry(&cache->table, cache->table.end - 1, (void **)&entry);
		if (ret != VUMP4_OK)
			break;
		range_end = entry->first_sample + entry->sample_count;
		if (sample < range_first || range_end <= sample) {
			from += count;
			if (cache->table.entry_count >= from)
				continue;
		}
		cache->range_first = range_first;
		cache->range_end = range_end;
		cache->range_cur = range_first;
		if (sample < range_first || range_end <= sample)
			ret = VUMP4_ERR_NOT_FOUND;
		break;
	}
	return ret;
}

static int fflmp4_ctts_load_prev(VuMp4Context *ctx, void *io, int mode, uint32_t sample,
				 FflMp4RangeCache *cache)
{
	FflMp4CttsEntry *entry = NULL;
	uint32_t count;
	uint32_t from;
	uint32_t capacity;
	uint32_t range_first;
	uint32_t range_end;
	int ret;

	if (cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (mode == FFLMP4_CACHE_PREV) {
		from = cache->table.first - 1;
	} else {
		from = cache->table.entry_count;
		cache->table.head = 0;
		cache->table.tail = 0;
		cache->table.first = 0;
		cache->table.end = 0;
	}

	for (count = 0;; from -= count) {
		ret = fflmp4_cache_prev_count(&cache->table, from, &count);
		if (ret != VUMP4_OK)
			break;
		if (cache->table.first != 0) {
			capacity = cache->table.capacity;
			if (capacity != 1 && capacity <= count && capacity != cache->table.entry_count)
				count = capacity - 1;
		}
		ret = fflmp4_cache_load_prev(ctx, io, count, &cache->table);
		if (ret != VUMP4_OK)
			break;
		ret = fflmp4_cache_get_entry(&cache->table, cache->table.first, (void **)&entry);
		if (ret != VUMP4_OK)
			break;
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
			break;
		}
		range_first = entry->first_sample;
		ret = fflmp4_cache_get_entry(&cache->table, cache->table.end - 1, (void **)&entry);
		if (ret != VUMP4_OK)
			break;
		range_end = entry->first_sample + entry->sample_count;
		if ((sample >= range_first && range_end > sample) || from < count) {
			cache->range_first = range_first;
			cache->range_end = range_end;
			cache->range_cur = range_first;
			if (sample < range_first || range_end <= sample)
				ret = VUMP4_ERR_NOT_FOUND;
			break;
		}
	}
	return ret;
}

static int fflmp4_ctts_scan_up(VuMp4Context *ctx, FflMp4TrackBoxes *boxes, int mode,
			       uint32_t sample, FflMp4RangeCache *cache, uint32_t *out_index)
{
	FflMp4CttsEntry *entry = NULL;
	uint32_t index;
	uint32_t first_sample;
	int ret;

	if (ctx == NULL || boxes == NULL || cache == NULL || out_index == NULL)
		return VUMP4_ERR_INVALID_ARG;

	ret = VUMP4_OK;
	if (mode == FFLMP4_CACHE_PREV)
		index = cache->table.first;
	else
		index = cache->table.cur;
	first_sample = 0;
	for (; index < cache->table.end; index++) {
		ret = fflmp4_cache_get_entry(&cache->table, index, (void **)&entry);
		if (ret != VUMP4_OK)
			return ret;
		if (entry == NULL)
			return VUMP4_ERR_INTERNAL;
		first_sample = entry->first_sample;
		if (sample >= entry->first_sample &&
		    entry->sample_count + entry->first_sample > sample)
			break;
	}
	cache->table.cur = index;
	cache->range_cur = first_sample;
	*out_index = index;
	return ret;
}

static int fflmp4_ctts_scan_down(VuMp4Context *ctx, FflMp4TrackBoxes *boxes, int mode,
				 uint32_t sample, FflMp4RangeCache *cache, uint32_t *out_index)
{
	FflMp4CttsEntry *entry = NULL;
	uint32_t index;
	uint32_t first_sample;
	int ret;

	if (ctx == NULL || boxes == NULL || cache == NULL || out_index == NULL)
		return VUMP4_ERR_INVALID_ARG;

	ret = VUMP4_OK;
	if (mode == FFLMP4_CACHE_NEXT)
		index = cache->table.end - 1;
	else
		index = cache->table.cur;
	first_sample = 0;
	for (; index >= cache->table.first; index--) {
		ret = fflmp4_cache_get_entry(&cache->table, index, (void **)&entry);
		if (ret != VUMP4_OK)
			return ret;
		if (entry == NULL)
			return VUMP4_ERR_INTERNAL;
		first_sample = entry->first_sample;
		if (sample >= entry->first_sample &&
		    entry->sample_count + entry->first_sample > sample)
			break;
	}
	cache->table.cur = index;
	cache->range_cur = first_sample;
	*out_index = index;
	return ret;
}

/* composition offset run (ctts) of `sample` */
int fflmp4_get_ctts_run(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			FflMp4TrackReader *reader, FflMp4SampleRun *out_run)
{
	int mode = FFLMP4_CACHE_NONE;
	FflMp4CttsEntry *entry = NULL;
	uint32_t index = 0;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || sample == 0 || reader == NULL ||
	    out_run == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (boxes->ctts_box.offset == 0 || boxes->stsz_box.offset == 0) {
		ret = VUMP4_ERR_FORMAT;
	} else {
		if (boxes->ctts_count == 0 || boxes->sample_count == 0)
			return VUMP4_ERR_NOT_FOUND;

		ret = fflmp4_cache_plan(sample, reader->ctts.range_first, reader->ctts.range_end,
					boxes->sample_count + 1, &mode);
		if (ret == VUMP4_OK) {
			switch (mode) {
			case FFLMP4_CACHE_RELOAD_BACK:
			case FFLMP4_CACHE_PREV:
				ret = fflmp4_ctts_load_prev(ctx, io, mode, sample, &reader->ctts);
				break;
			case FFLMP4_CACHE_NEXT:
			case FFLMP4_CACHE_RELOAD:
				ret = fflmp4_ctts_load_next(ctx, io, mode, sample, &reader->ctts);
				break;
			}
		}
		if (ret == VUMP4_OK)
			ret = fflmp4_cache_scan_plan(sample, reader->ctts.range_first,
						     reader->ctts.range_cur, reader->ctts.range_end,
						     &mode);
		if (ret == VUMP4_OK) {
			switch (mode) {
			case FFLMP4_CACHE_UP:
			case FFLMP4_CACHE_PREV:
				ret = fflmp4_ctts_scan_up(ctx, boxes, mode, sample, &reader->ctts, &index);
				break;
			case FFLMP4_CACHE_NEXT:
			case FFLMP4_CACHE_DOWN:
				ret = fflmp4_ctts_scan_down(ctx, boxes, mode, sample, &reader->ctts,
							    &index);
				break;
			}
		}
		if (ret == VUMP4_OK) {
			ret = fflmp4_cache_get_entry(&reader->ctts.table, index, (void **)&entry);
			if (ret == VUMP4_OK) {
				if (entry == NULL)
					return VUMP4_ERR_INTERNAL;
				out_run->sample_count = entry->sample_count;
				out_run->value = entry->sample_offset;
			}
		}
		if (ret != VUMP4_ERR_FORMAT)
			return ret;
	}
	fflmp4_ctts_cache_reset(reader);
	return ret;
}

int fflmp4_decode_ctts(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst)
{
	FflMp4CttsEntry *entries = dst;
	FflMp4CttsEntry *entry;
	FflMp4CttsEntry *last;
	uint32_t sample;
	uint32_t n;
	uint32_t i;
	int ret = VUMP4_OK;

	if (cache == NULL || raw == NULL || count == 0 || dst == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (forward) {
		if (cache->head == cache->tail) {
			sample = 1;
		} else {
			last = (FflMp4CttsEntry *)cache->buf + (cache->tail - 1);
			sample = last->first_sample + last->sample_count;
		}
	} else if (cache->head == cache->tail) {
		sample = cache->sample_count + 1;
	} else {
		sample = ((FflMp4CttsEntry *)cache->buf)[cache->head].first_sample;
	}

	entry = entries;
	for (n = count; n != 0; n--) {
		entry->sample_count = vump4_be32(raw);
		entry->sample_offset = vump4_be32(raw + 4);
		raw += 8;
		entry++;
	}

	if (forward) {
		entry = entries;
		do {
			n = entry->sample_count;
			count--;
			entry->first_sample = sample;
			entry++;
			sample += n;
		} while (count != 0);
	} else {
		entry = &entries[count - 1];
		for (i = 0;;) {
			n = entry->sample_count;
			if (sample < n)
				return VUMP4_ERR_FORMAT;
			sample -= n;
			entry->first_sample = sample;
			entry--;
			if (++i >= count)
				break;
		}
	}
	return ret;
}
