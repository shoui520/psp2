/*
 * SceLibFflMp4: the sync sample table (stss).
 */

#include "fflmp4_internal.h"

int fflmp4_stss_cache_reset(FflMp4TrackReader *reader)
{
	if (reader != NULL) {
		reader->stss.table.first = 0;
		reader->stss.table.end = 0;
		reader->stss.table.cur = 0;
		reader->stss.table.head = 0;
		reader->stss.table.tail = 0;
		reader->stss.range_first = 0;
		reader->stss.range_end = 0;
		reader->stss.range_cur = 0;
	}
	return VUMP4_OK;
}

static int fflmp4_stss_load_next(VuMp4Context *ctx, void *io, int mode, uint32_t sample,
				 FflMp4RangeCache *cache)
{
	uint32_t *entry = NULL;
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
			return ret;
		if (cache->table.first != 0) {
			capacity = cache->table.capacity;
			if (capacity != 1 && capacity <= count && capacity != cache->table.entry_count)
				count = capacity - 1;
		}
		if (count == 0)
			return VUMP4_ERR_NOT_FOUND;
		ret = fflmp4_cache_load_next(ctx, io, count, &cache->table);
		if (ret != VUMP4_OK)
			return ret;
		ret = fflmp4_cache_get_entry(&cache->table, cache->table.first, (void **)&entry);
		if (ret != VUMP4_OK)
			return ret;
		if (entry == NULL)
			return VUMP4_ERR_INTERNAL;
		range_first = *entry;
		ret = fflmp4_cache_get_entry(&cache->table, cache->table.end - 1, (void **)&entry);
		if (ret != VUMP4_OK)
			return ret;
		if (entry == NULL)
			return VUMP4_ERR_INTERNAL;
		range_end = *entry + 1;
		if (range_end <= sample) {
			from += count;
			if (cache->table.entry_count >= from)
				continue;
		}
		cache->range_first = range_first;
		cache->range_end = range_end;
		cache->range_cur = range_first;
		if (sample < range_first || range_end <= sample)
			ret = VUMP4_ERR_NOT_FOUND;
		return ret;
	}
}

static int fflmp4_stss_load_prev(VuMp4Context *ctx, void *io, int mode, uint32_t sample,
				 FflMp4RangeCache *cache)
{
	uint32_t *entry = NULL;
	uint32_t count = 0;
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
	if (from == 0)
		return VUMP4_ERR_NOT_FOUND;

	for (;;) {
		ret = fflmp4_cache_prev_count(&cache->table, from, &count);
		if (ret != VUMP4_OK)
			return ret;
		if (cache->table.first != 0) {
			capacity = cache->table.capacity;
			if (capacity != 1 && capacity <= count && capacity != cache->table.entry_count)
				count = capacity - 1;
		}
		if (count == 0)
			return VUMP4_ERR_NOT_FOUND;
		ret = fflmp4_cache_load_prev(ctx, io, count, &cache->table);
		if (ret != VUMP4_OK)
			return ret;
		ret = fflmp4_cache_get_entry(&cache->table, cache->table.first, (void **)&entry);
		if (ret != VUMP4_OK)
			return ret;
		if (entry == NULL)
			return VUMP4_ERR_INTERNAL;
		range_first = *entry;
		ret = fflmp4_cache_get_entry(&cache->table, cache->table.end - 1, (void **)&entry);
		if (ret != VUMP4_OK)
			return ret;
		range_end = *entry + 1;
		if (sample >= range_first || from <= count) {
			cache->range_first = range_first;
			cache->range_end = range_end;
			cache->range_cur = range_first;
			if (sample < range_first || range_end <= sample)
				ret = VUMP4_ERR_NOT_FOUND;
			return ret;
		}
		from -= count;
	}
}

/* bring the sync samples around `sample` into the stss cache */
int fflmp4_stss_cache_seek(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			   FflMp4TrackReader *reader)
{
	uint32_t *entry;
	int mode;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || sample == 0 || reader == NULL)
		return VUMP4_ERR_INVALID_ARG;

	entry = NULL;
	mode = FFLMP4_CACHE_NONE;
	ret = VUMP4_OK;
	if (reader->stss.table.first == 1) {
		ret = fflmp4_cache_get_entry(&reader->stss.table, 1, (void **)&entry);
		if (ret == VUMP4_OK) {
			if (entry == NULL)
				return VUMP4_ERR_INTERNAL;
			if (sample < *entry)
				return VUMP4_ERR_NOT_FOUND;
		}
	}
	if (ret == VUMP4_OK && reader->stss.table.end > reader->stss.table.entry_count) {
		ret = fflmp4_cache_get_entry(&reader->stss.table, reader->stss.table.end - 1,
					     (void **)&entry);
		if (ret == VUMP4_OK) {
			if (entry == NULL)
				return VUMP4_ERR_INTERNAL;
			if (*entry < sample)
				return VUMP4_ERR_NOT_FOUND;
		}
	}

	if (ret == VUMP4_OK)
		ret = fflmp4_cache_plan(sample, reader->stss.range_first, reader->stss.range_end,
					reader->stsz.entry_count + 1, &mode);
	if (ret == VUMP4_OK) {
		switch (mode) {
		case FFLMP4_CACHE_RELOAD:
		case FFLMP4_CACHE_NEXT:
			ret = fflmp4_stss_load_next(ctx, io, mode, sample, &reader->stss);
			break;
		case FFLMP4_CACHE_PREV:
		case FFLMP4_CACHE_RELOAD_BACK:
			ret = fflmp4_stss_load_prev(ctx, io, mode, sample, &reader->stss);
			break;
		default:
			break;
		}
	}
	if (ret == VUMP4_ERR_FORMAT)
		fflmp4_stss_cache_reset(reader);
	return ret;
}

/* where to start scanning the cached sync samples for `sample` */
int fflmp4_stss_scan_plan(uint32_t sample, FflMp4TrackReader *reader, int *out_mode,
			  uint32_t *out_index)
{
	int mode;
	uint32_t index;
	int ret;

	if (sample == 0 || reader == NULL || out_mode == NULL || out_index == NULL)
		return VUMP4_ERR_INVALID_ARG;

	mode = FFLMP4_CACHE_NONE;
	ret = fflmp4_cache_scan_plan(sample, reader->stss.range_first, reader->stss.range_cur,
				     reader->stss.range_end, &mode);
	if (ret != VUMP4_OK)
		return ret;

	switch (mode) {
	case FFLMP4_CACHE_DOWN:
	case FFLMP4_CACHE_UP:
		index = reader->stss.table.cur;
		break;
	case FFLMP4_CACHE_NEXT:
		index = reader->stss.table.end - 1;
		break;
	case FFLMP4_CACHE_PREV:
		index = reader->stss.table.first;
		break;
	default:
		return VUMP4_ERR_NOT_FOUND;
	}
	*out_mode = mode;
	*out_index = index;
	return ret;
}

int fflmp4_is_sync_sample(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			  FflMp4TrackReader *reader, int *out_sync)
{
	int mode = FFLMP4_CACHE_NONE;
	uint32_t index = 0;
	uint32_t at;
	uint32_t *entry = NULL;
	int scanned = 0;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || sample == 0 || reader == NULL ||
	    out_sync == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (boxes->stss_box.offset == 0 || boxes->stsz_box.offset == 0) {
		ret = VUMP4_ERR_FORMAT;
		fflmp4_stss_cache_reset(reader);
		return ret;
	}

	if (boxes->stss_count != 0 && boxes->sample_count != 0) {
		ret = fflmp4_stss_cache_seek(ctx, io, boxes, sample, reader);
		if (ret == VUMP4_OK)
			ret = fflmp4_stss_scan_plan(sample, reader, &mode, &index);
		if (ret == VUMP4_OK) {
			if (mode != FFLMP4_CACHE_PREV && mode != FFLMP4_CACHE_UP) {
				for (;;) {
					ret = fflmp4_cache_get_entry(&reader->stss.table, index,
								     (void **)&entry);
					at = index;
					if (ret != VUMP4_OK)
						break;
					if (entry == NULL)
						return VUMP4_ERR_INTERNAL;
					if (sample == *entry) {
						scanned = 1;
						break;
					}
					if (sample > *entry) {
						ret = VUMP4_ERR_NOT_FOUND;
						scanned = 1;
						break;
					}
					if (index == 0 || index - 1 < reader->stss.table.first) {
						ret = VUMP4_ERR_NOT_FOUND;
						scanned = 1;
						break;
					}
					index--;
				}
			} else {
				for (;;) {
					ret = fflmp4_cache_get_entry(&reader->stss.table, index,
								     (void **)&entry);
					if (ret != VUMP4_OK)
						break;
					at = index;
					if (sample == *entry) {
						scanned = 1;
						break;
					}
					if (sample < *entry) {
						ret = VUMP4_ERR_NOT_FOUND;
						scanned = 1;
						break;
					}
					if (index + 1 >= reader->stss.table.end) {
						ret = VUMP4_ERR_NOT_FOUND;
						scanned = 1;
						break;
					}
					index++;
				}
			}
			if (scanned) {
				reader->stss.table.cur = at;
				reader->stss.range_cur = *entry;
				if (ret == VUMP4_OK) {
					*out_sync = 1;
					return ret;
				}
			}
		}
		if (ret != VUMP4_ERR_NOT_FOUND) {
			if (ret == VUMP4_ERR_FORMAT)
				fflmp4_stss_cache_reset(reader);
			return ret;
		}
	}
	ret = VUMP4_OK;
	*out_sync = 0;
	return ret;
}

/* nearest sync sample after (forward) or before `sample` */
int fflmp4_find_sync_sample(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			    int forward, FflMp4TrackReader *reader, uint32_t *out_sample)
{
	uint32_t found = 0;
	uint32_t target;
	uint32_t index = 0;
	uint32_t at;
	uint32_t near;
	uint32_t value;
	uint32_t *entry = NULL;
	int mode = FFLMP4_CACHE_NONE;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || sample == 0 || reader == NULL ||
	    out_sample == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (!forward && sample == 1)
		return VUMP4_ERR_INVALID_ARG;

	if (boxes->stss_box.offset == 0 || boxes->stsz_box.offset == 0) {
		ret = VUMP4_ERR_FORMAT;
	} else {
		if (boxes->stss_count == 0 || boxes->sample_count == 0)
			return VUMP4_ERR_NOT_FOUND;

		target = sample + 1;
		if (!forward)
			target = sample - 1;
		ret = fflmp4_stss_cache_seek(ctx, io, boxes, target, reader);
		if (ret == VUMP4_ERR_NOT_FOUND) {
			/* outside the table: the first or the last sync sample */
			if (forward) {
				ret = fflmp4_cache_get_entry(&reader->stss.table,
							     reader->stss.table.first, (void **)&entry);
				if (ret == VUMP4_OK) {
					if (entry == NULL)
						ret = VUMP4_ERR_INTERNAL;
					else if (target <= *entry)
						found = *entry;
					else
						ret = VUMP4_ERR_NOT_FOUND;
				}
			} else {
				ret = fflmp4_cache_get_entry(&reader->stss.table,
							     reader->stss.table.end - 1, (void **)&entry);
				if (ret == VUMP4_OK) {
					if (entry == NULL)
						ret = VUMP4_ERR_INTERNAL;
					else if (target >= *entry)
						found = *entry;
					else
						ret = VUMP4_ERR_NOT_FOUND;
				}
			}
		} else if (ret == VUMP4_OK) {
			ret = fflmp4_stss_scan_plan(target, reader, &mode, &index);
			if (ret == VUMP4_OK) {
				if (mode == FFLMP4_CACHE_PREV || mode == FFLMP4_CACHE_UP) {
					value = 0;
					for (;;) {
						near = value;
						ret = fflmp4_cache_get_entry(&reader->stss.table, index,
									     (void **)&entry);
						if (ret != VUMP4_OK)
							break;
						value = *entry;
						at = index;
						if (target <= *entry)
							break;
						if (index + 1 > reader->stss.table.end) {
							ret = VUMP4_ERR_NOT_FOUND;
							break;
						}
						index++;
					}
					if (ret == VUMP4_OK) {
						reader->stss.table.cur = at;
						reader->stss.range_cur = *entry;
						if (target == near || target == value)
							found = target;
						else if (forward)
							found = value;
						else
							found = near;
					}
				} else {
					value = 0;
					for (;;) {
						near = value;
						ret = fflmp4_cache_get_entry(&reader->stss.table, index,
									     (void **)&entry);
						if (ret != VUMP4_OK)
							break;
						if (entry == NULL) {
							ret = VUMP4_ERR_INTERNAL;
							break;
						}
						value = *entry;
						at = index;
						if (target >= *entry)
							break;
						if (index - 1 < reader->stss.table.first || index == 0) {
							ret = VUMP4_ERR_NOT_FOUND;
							break;
						}
						index--;
					}
					if (ret == VUMP4_OK) {
						reader->stss.table.cur = at;
						reader->stss.range_cur = *entry;
						if (target == value || target == near)
							found = target;
						else if (forward)
							found = near;
						else
							found = value;
					}
				}
			}
		}
		if (ret == VUMP4_OK)
			*out_sample = found;
		if (ret != VUMP4_ERR_FORMAT)
			return ret;
	}
	fflmp4_stss_cache_reset(reader);
	return ret;
}

int fflmp4_decode_stss(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst)
{
	uint32_t *out = dst;
	int ret = VUMP4_OK;

	if (cache == NULL || raw == NULL || count == 0 || dst == NULL)
		return VUMP4_ERR_INVALID_ARG;
	do {
		*out++ = vump4_be32(raw);
		raw += 4;
		count--;
	} while (count != 0);
	return ret;
}
