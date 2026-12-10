/*
 * SceLibFflMp4: the sample-to-chunk table (stsc).
 */

#include "fflmp4_internal.h"

int fflmp4_stsc_cache_reset(FflMp4TrackReader *reader)
{
	if (reader != NULL) {
		reader->stsc.table.first = 0;
		reader->stsc.table.end = 0;
		reader->stsc.table.cur = 0;
		reader->stsc.table.head = 0;
		reader->stsc.table.tail = 0;
		reader->stsc.range_first = 0;
		reader->stsc.range_end = 0;
		reader->stsc.range_cur = 0;
	}
	return VUMP4_OK;
}

/* stsc entry `index` and the number of chunks its run covers */
int fflmp4_stsc_get_entry(FflMp4TrackBoxes *boxes, FflMp4TableCache *cache, uint32_t index,
			  FflMp4StscEntry *out_entry, uint32_t *out_chunks)
{
	FflMp4StscEntry *entry;
	uint32_t first;
	uint32_t chunks;
	uint32_t first_sample;
	uint32_t first_chunk;
	uint32_t samples_per_chunk;
	uint32_t sample_desc_index;
	int ret = VUMP4_OK;

	if (boxes == NULL || cache == NULL || out_entry == NULL || out_chunks == NULL)
		return VUMP4_ERR_INVALID_ARG;

	first = cache->first;
	if (index < first || index >= cache->end)
		return VUMP4_ERR_NOT_FOUND;

	entry = (FflMp4StscEntry *)cache->buf + (cache->head + index - first);
	first_sample = entry->first_sample;
	first_chunk = entry->first_chunk;
	samples_per_chunk = entry->samples_per_chunk;
	sample_desc_index = entry->sample_desc_index;
	if (cache->entry_count == index) {
		if (boxes->chunk_count + 1 <= first_chunk)
			return VUMP4_ERR_FORMAT;
		chunks = boxes->chunk_count - first_chunk + 1;
	} else {
		if (entry[1].first_chunk < first_chunk)
			return VUMP4_ERR_FORMAT;
		chunks = entry[1].first_chunk - first_chunk;
	}
	out_entry->first_sample = first_sample;
	out_entry->first_chunk = first_chunk;
	out_entry->samples_per_chunk = samples_per_chunk;
	out_entry->sample_desc_index = sample_desc_index;
	*out_chunks = chunks;
	return ret;
}

/* samples covered by the cached stsc entries: the last entry's run needs the entry after it */
static int fflmp4_stsc_cached_range(FflMp4TrackBoxes *boxes, FflMp4RangeCache *cache,
				    uint32_t *out_first, uint32_t *out_end)
{
	FflMp4StscEntry entry;
	uint32_t chunks;
	uint32_t end;
	int ret;

	ret = fflmp4_stsc_get_entry(boxes, &cache->table, cache->table.first, &entry, &chunks);
	if (ret != VUMP4_OK)
		return ret;
	*out_first = entry.first_sample;
	end = cache->table.end;
	if (end >= cache->table.entry_count + 1)
		ret = fflmp4_stsc_get_entry(boxes, &cache->table, end - 1, &entry, &chunks);
	else
		ret = fflmp4_stsc_get_entry(boxes, &cache->table, end - 2, &entry, &chunks);
	if (ret != VUMP4_OK)
		return ret;
	*out_end = entry.first_sample + entry.samples_per_chunk * chunks;
	return ret;
}

static int fflmp4_stsc_load_next(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, int mode,
				 uint32_t sample, FflMp4RangeCache *cache)
{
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
		ret = fflmp4_stsc_cached_range(boxes, cache, &range_first, &range_end);
		if (ret != VUMP4_OK)
			break;
		if (sample < range_first || range_end <= sample) {
			from += count;
			if (cache->table.entry_count >= from)
				continue;
		}
		if (range_end >= range_first) {
			cache->range_first = range_first;
			cache->range_end = range_end;
			cache->range_cur = range_first;
			if (sample < range_first || range_end <= sample)
				ret = VUMP4_ERR_NOT_FOUND;
		} else {
			ret = VUMP4_ERR_FORMAT;
		}
		break;
	}
	return ret;
}

static int fflmp4_stsc_load_prev(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, int mode,
				 uint32_t sample, FflMp4RangeCache *cache)
{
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
		ret = fflmp4_stsc_cached_range(boxes, cache, &range_first, &range_end);
		if (ret != VUMP4_OK)
			break;
		if ((sample >= range_first && range_end > sample) || from <= count) {
			if (range_end >= range_first) {
				cache->range_first = range_first;
				cache->range_end = range_end;
				cache->range_cur = range_first;
				if (sample < range_first || range_end <= sample)
					ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = VUMP4_ERR_FORMAT;
			}
			break;
		}
	}
	return ret;
}

static int fflmp4_stsc_scan_up(VuMp4Context *ctx, FflMp4TrackBoxes *boxes, int mode,
			       uint32_t sample, FflMp4RangeCache *cache, uint32_t *out_index,
			       uint32_t *out_first_sample)
{
	FflMp4StscEntry entry;
	uint32_t chunks = 0;
	uint32_t index;
	uint32_t first_sample;
	int ret;

	if (ctx == NULL || boxes == NULL || cache == NULL || out_index == NULL ||
	    out_first_sample == NULL)
		return VUMP4_ERR_INVALID_ARG;

	ret = VUMP4_OK;
	if (mode == FFLMP4_CACHE_PREV)
		index = cache->table.first;
	else
		index = cache->table.cur;
	first_sample = 0;
	for (; index < cache->table.end; index++) {
		ret = fflmp4_stsc_get_entry(boxes, &cache->table, index, &entry, &chunks);
		if (ret != VUMP4_OK)
			return ret;
		first_sample = entry.first_sample;
		if (sample >= entry.first_sample &&
		    entry.first_sample + entry.samples_per_chunk * chunks > sample)
			break;
	}
	cache->table.cur = index;
	*out_index = index;
	cache->range_cur = first_sample;
	*out_first_sample = first_sample;
	return ret;
}

static int fflmp4_stsc_scan_down(VuMp4Context *ctx, FflMp4TrackBoxes *boxes, int mode,
				 uint32_t sample, FflMp4RangeCache *cache, uint32_t *out_index,
				 uint32_t *out_first_sample)
{
	FflMp4StscEntry entry;
	uint32_t chunks = 0;
	uint32_t index;
	uint32_t first_sample;
	int ret;

	if (ctx == NULL || boxes == NULL || cache == NULL || out_index == NULL ||
	    out_first_sample == NULL)
		return VUMP4_ERR_INVALID_ARG;

	ret = VUMP4_OK;
	if (mode == FFLMP4_CACHE_NEXT) {
		index = cache->table.end;
		if (index == cache->table.entry_count + 1)
			index = index - 1;
		else
			index = index - 2;
	} else {
		index = cache->table.cur;
	}
	first_sample = 0;
	for (; index >= cache->table.first; index--) {
		ret = fflmp4_stsc_get_entry(boxes, &cache->table, index, &entry, &chunks);
		if (ret != VUMP4_OK)
			return ret;
		first_sample = entry.first_sample;
		if (sample >= entry.first_sample &&
		    entry.first_sample + entry.samples_per_chunk * chunks > sample)
			break;
	}
	cache->table.cur = index;
	*out_index = index;
	cache->range_cur = first_sample;
	*out_first_sample = first_sample;
	return ret;
}

/* stsc run of `sample`: its chunk run, the first sample of the run and the run's chunk count */
int fflmp4_get_stsc_run(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			FflMp4TrackReader *reader, FflMp4ChunkRun *out_run,
			uint32_t *out_first_sample, uint32_t *out_chunks)
{
	int mode = FFLMP4_CACHE_NONE;
	FflMp4StscEntry entry;
	uint32_t chunks = 0;
	uint32_t index = 0;
	uint32_t first_sample = 0;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || sample == 0 || reader == NULL ||
	    out_run == NULL || out_first_sample == NULL || out_chunks == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (boxes->stsc_box.offset == 0 || boxes->stsz_box.offset == 0 ||
	    boxes->stco_box.offset == 0) {
		ret = VUMP4_ERR_FORMAT;
	} else {
		if (boxes->stsc_count == 0 || boxes->sample_count == 0 || boxes->chunk_count == 0)
			return VUMP4_ERR_NOT_FOUND;

		ret = fflmp4_cache_plan(sample, reader->stsc.range_first, reader->stsc.range_end,
					boxes->sample_count + 1, &mode);
		if (ret == VUMP4_OK) {
			switch (mode) {
			case FFLMP4_CACHE_RELOAD_BACK:
			case FFLMP4_CACHE_PREV:
				ret = fflmp4_stsc_load_prev(ctx, io, boxes, mode, sample, &reader->stsc);
				break;
			case FFLMP4_CACHE_NEXT:
			case FFLMP4_CACHE_RELOAD:
				ret = fflmp4_stsc_load_next(ctx, io, boxes, mode, sample, &reader->stsc);
				break;
			}
		}
		if (ret == VUMP4_OK)
			ret = fflmp4_cache_scan_plan(sample, reader->stsc.range_first,
						     reader->stsc.range_cur, reader->stsc.range_end,
						     &mode);
		if (ret == VUMP4_OK) {
			switch (mode) {
			case FFLMP4_CACHE_UP:
			case FFLMP4_CACHE_PREV:
				ret = fflmp4_stsc_scan_up(ctx, boxes, mode, sample, &reader->stsc, &index,
							  &first_sample);
				break;
			case FFLMP4_CACHE_NEXT:
			case FFLMP4_CACHE_DOWN:
				ret = fflmp4_stsc_scan_down(ctx, boxes, mode, sample, &reader->stsc,
							    &index, &first_sample);
				break;
			}
		}
		if (ret == VUMP4_OK) {
			ret = fflmp4_stsc_get_entry(boxes, &reader->stsc.table, index, &entry, &chunks);
			if (ret == VUMP4_OK) {
				out_run->first_chunk = entry.first_chunk;
				out_run->samples_per_chunk = entry.samples_per_chunk;
				out_run->sample_desc_index = entry.sample_desc_index;
				*out_first_sample = first_sample;
				*out_chunks = chunks;
			}
		}
		if (ret != VUMP4_ERR_FORMAT)
			return ret;
	}
	fflmp4_stsc_cache_reset(reader);
	return ret;
}

int fflmp4_decode_stsc(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst)
{
	FflMp4StscEntry *entries = dst;
	FflMp4StscEntry *entry;
	FflMp4StscEntry *near;
	uint32_t span;
	uint32_t first_sample;
	uint32_t i;
	uint32_t n;

	if (cache == NULL || raw == NULL || count == 0 || dst == NULL)
		return VUMP4_ERR_INVALID_ARG;

	entry = entries;
	n = count;
	do {
		entry->first_chunk = vump4_be32(raw);
		entry->samples_per_chunk = vump4_be32(raw + 4);
		entry->sample_desc_index = vump4_be32(raw + 8);
		n--;
		raw += 12;
		entry++;
	} while (n != 0);

	near = NULL;
	if (forward) {
		if (cache->head != cache->tail)
			near = (FflMp4StscEntry *)cache->buf + (cache->tail - 1);
		entry = entries;
		for (i = 0; i < count; i++) {
			if (near != NULL) {
				if (entry->first_chunk < near->first_chunk)
					return VUMP4_ERR_FORMAT;
				first_sample = near->first_sample +
					       (entry->first_chunk - near->first_chunk) *
						       near->samples_per_chunk;
			} else {
				first_sample = 1;
			}
			entry->first_sample = first_sample;
			near = entry;
			entry++;
		}
		return VUMP4_OK;
	}

	if (cache->head != cache->tail)
		near = (FflMp4StscEntry *)cache->buf + cache->head;
	entry = &entries[count - 1];
	for (i = 0; i < count; i++) {
		if (near != NULL) {
			if (near->first_chunk < entry->first_chunk)
				return VUMP4_ERR_FORMAT;
			span = (near->first_chunk - entry->first_chunk) * entry->samples_per_chunk;
			if (near->first_sample < span)
				return VUMP4_ERR_FORMAT;
			first_sample = near->first_sample - span;
		} else {
			if (cache->chunk_count + 1 < entry->first_chunk)
				return VUMP4_ERR_FORMAT;
			span = entry->samples_per_chunk +
			       (cache->chunk_count - entry->first_chunk) * entry->samples_per_chunk;
			if (cache->sample_count + 1 < span)
				return VUMP4_ERR_FORMAT;
			first_sample = cache->sample_count - span + 1;
		}
		if (first_sample == 0)
			return VUMP4_ERR_FORMAT;
		entry->first_sample = first_sample;
		near = entry;
		entry--;
	}
	return VUMP4_OK;
}
