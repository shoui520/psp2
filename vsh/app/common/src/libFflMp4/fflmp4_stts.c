/*
 * SceLibFflMp4: the decoding time table (stts).
 */

#include "fflmp4_internal.h"

int fflmp4_stts_cache_reset(FflMp4TrackReader *reader)
{
	if (reader != NULL) {
		reader->stts.range.table.first = 0;
		reader->stts.range.table.end = 0;
		reader->stts.range.table.cur = 0;
		reader->stts.range.table.head = 0;
		reader->stts.range.table.tail = 0;
		reader->stts.range.range_first = 0;
		reader->stts.range.range_end = 0;
		reader->stts.range.range_cur = 0;
		reader->stts.time_first = 0;
		reader->stts.time_end = 0;
		reader->stts.time_cur = 0;
	}
	return VUMP4_OK;
}

/* samples and decode times covered by the cached stts entries */
static int fflmp4_stts_cached_range(FflMp4SttsCache *cache, uint32_t *out_first, uint32_t *out_end,
				    uint64_t *out_time_first, uint64_t *out_time_end)
{
	FflMp4SttsEntry *entry = NULL;
	int ret;

	ret = fflmp4_cache_get_entry(&cache->range.table, cache->range.table.first, (void **)&entry);
	if (ret != VUMP4_OK)
		return ret;
	if (entry == NULL)
		return VUMP4_ERR_INTERNAL;
	*out_first = entry->first_sample;
	*out_time_first = entry->first_time;
	ret = fflmp4_cache_get_entry(&cache->range.table, cache->range.table.end - 1,
				     (void **)&entry);
	if (ret != VUMP4_OK)
		return ret;
	*out_end = entry->first_sample + entry->sample_count;
	*out_time_end = entry->first_time + (uint32_t)(entry->sample_count * entry->sample_delta);
	return ret;
}

static void fflmp4_stts_set_range(FflMp4SttsCache *cache, uint32_t first, uint32_t end,
				  uint64_t time_first, uint64_t time_end)
{
	cache->range.range_first = first;
	cache->range.range_end = end;
	cache->range.range_cur = first;
	cache->time_first = time_first;
	cache->time_end = time_end;
	cache->time_cur = time_first;
}

int fflmp4_stts_load_next(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, int by_time,
			  uint32_t sample, uint64_t time, int mode, FflMp4SttsCache *cache)
{
	uint32_t count = 0;
	uint32_t from;
	uint32_t seek;
	uint32_t capacity;
	uint32_t range_first;
	uint32_t range_end;
	uint64_t time_first;
	uint64_t time_end;
	int found;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (mode == FFLMP4_CACHE_RELOAD) {
		seek = 0;
		cache->range.table.head = 0;
		from = 1;
		cache->range.table.tail = 0;
		cache->range.table.first = 0;
		cache->range.table.end = 0;
	} else {
		from = cache->range.table.end;
		seek = from - 1;
	}

	ret = fflmp4_cache_seek(ctx, io, &cache->range.table, seek);
	if (ret != VUMP4_OK)
		return ret;

	for (;;) {
		ret = fflmp4_cache_next_count(&cache->range.table, from, &count);
		if (ret != VUMP4_OK)
			break;
		if (count == 0) {
			ret = VUMP4_ERR_FORMAT;
			break;
		}
		if (cache->range.table.first != 0) {
			capacity = cache->range.table.capacity;
			if (capacity != 1 && capacity <= count &&
			    capacity != cache->range.table.entry_count)
				count = capacity - 1;
		}
		ret = fflmp4_cache_load_next(ctx, io, count, &cache->range.table);
		if (ret != VUMP4_OK)
			break;
		ret = fflmp4_stts_cached_range(cache, &range_first, &range_end, &time_first, &time_end);
		if (ret != VUMP4_OK)
			break;
		if (by_time)
			found = time >= time_first && time_end > time;
		else
			found = sample >= range_first && range_end > sample;
		if (!found) {
			from += count;
			if (cache->range.table.entry_count >= from)
				continue;
		}
		fflmp4_stts_set_range(cache, range_first, range_end, time_first, time_end);
		if (by_time) {
			if (time < time_first || time_end <= time)
				ret = VUMP4_ERR_NOT_FOUND;
		} else if (sample < range_first || range_end <= sample) {
			ret = VUMP4_ERR_NOT_FOUND;
		}
		break;
	}
	return ret;
}

int fflmp4_stts_load_prev(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, int by_time,
			  uint32_t sample, uint64_t time, int mode, FflMp4SttsCache *cache)
{
	uint32_t count = 0;
	uint32_t from;
	uint32_t capacity;
	uint32_t range_first;
	uint32_t range_end;
	uint64_t time_first;
	uint64_t time_end;
	int found;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (mode == FFLMP4_CACHE_PREV) {
		from = cache->range.table.first - 1;
	} else {
		cache->range.table.head = 0;
		cache->range.table.tail = 0;
		from = cache->range.table.entry_count;
		cache->range.table.first = 0;
		cache->range.table.end = 0;
	}
	if (from == 0)
		return VUMP4_ERR_FORMAT;

	for (count = 0;; from -= count) {
		ret = fflmp4_cache_prev_count(&cache->range.table, from, &count);
		if (ret != VUMP4_OK)
			break;
		if (cache->range.table.first != 0) {
			capacity = cache->range.table.capacity;
			if (capacity != 1 && capacity <= count &&
			    capacity != cache->range.table.entry_count)
				count = capacity - 1;
		}
		ret = fflmp4_cache_load_prev(ctx, io, count, &cache->range.table);
		if (ret != VUMP4_OK)
			break;
		ret = fflmp4_stts_cached_range(cache, &range_first, &range_end, &time_first, &time_end);
		if (ret != VUMP4_OK)
			break;
		if (by_time)
			found = time >= time_first && time_end > time;
		else
			found = sample >= range_first && range_end > sample;
		if (found || from <= count) {
			fflmp4_stts_set_range(cache, range_first, range_end, time_first, time_end);
			if (by_time) {
				if (time < time_first || time_end <= time)
					ret = VUMP4_ERR_NOT_FOUND;
			} else if (sample < range_first || range_end <= sample) {
				ret = VUMP4_ERR_NOT_FOUND;
			}
			break;
		}
	}
	return ret;
}

int fflmp4_stts_scan_up(VuMp4Context *ctx, FflMp4TrackBoxes *boxes, int mode, int by_time,
			uint32_t sample, uint64_t time, FflMp4SttsCache *cache, uint32_t *out_index,
			uint32_t *out_first_sample, uint64_t *out_first_time)
{
	FflMp4SttsEntry *entry = NULL;
	uint32_t index;
	uint32_t first_sample = 0;
	uint64_t first_time = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || boxes == NULL || cache == NULL || out_index == NULL ||
	    out_first_sample == NULL || out_first_time == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (mode == FFLMP4_CACHE_PREV)
		index = cache->range.table.first;
	else
		index = cache->range.table.cur;
	for (; index <= cache->range.table.end; index++) {
		ret = fflmp4_cache_get_entry(&cache->range.table, index, (void **)&entry);
		if (ret != VUMP4_OK)
			return ret;
		if (entry == NULL)
			return VUMP4_ERR_INTERNAL;
		first_sample = entry->first_sample;
		first_time = entry->first_time;
		if (by_time) {
			if (time >= first_time &&
			    first_time + (uint32_t)(entry->sample_count * entry->sample_delta) > time)
				break;
		} else if (sample >= first_sample && first_sample + entry->sample_count > sample) {
			break;
		}
	}
	cache->range.table.cur = index;
	cache->range.range_cur = first_sample;
	cache->time_cur = first_time;
	*out_index = index;
	*out_first_sample = first_sample;
	*out_first_time = first_time;
	return ret;
}

int fflmp4_stts_scan_down(VuMp4Context *ctx, FflMp4TrackBoxes *boxes, int mode, int by_time,
			  uint32_t sample, uint64_t time, FflMp4SttsCache *cache, uint32_t *out_index,
			  uint32_t *out_first_sample, uint64_t *out_first_time)
{
	FflMp4SttsEntry *entry = NULL;
	uint32_t index;
	uint32_t first_sample = 0;
	uint64_t first_time = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || boxes == NULL || cache == NULL || out_index == NULL ||
	    out_first_sample == NULL || out_first_time == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (mode == FFLMP4_CACHE_NEXT)
		index = cache->range.table.end - 1;
	else
		index = cache->range.table.cur;
	for (; index >= cache->range.table.first; index--) {
		ret = fflmp4_cache_get_entry(&cache->range.table, index, (void **)&entry);
		if (ret != VUMP4_OK)
			return ret;
		if (entry == NULL)
			return VUMP4_ERR_INTERNAL;
		first_sample = entry->first_sample;
		first_time = entry->first_time;
		if (by_time) {
			if (time >= first_time &&
			    first_time + (uint32_t)(entry->sample_count * entry->sample_delta) > time)
				break;
		} else if (sample >= first_sample && first_sample + entry->sample_count > sample) {
			break;
		}
	}
	cache->range.table.cur = index;
	cache->range.range_cur = first_sample;
	cache->time_cur = first_time;
	*out_index = index;
	*out_first_sample = first_sample;
	*out_first_time = first_time;
	return ret;
}

/* stts run (count and delta) of `sample`, with the run's first sample and decode time */
int fflmp4_get_stts_run(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			FflMp4TrackReader *reader, FflMp4SampleRun *out_run,
			uint32_t *out_first_sample, uint64_t *out_first_time)
{
	int mode = FFLMP4_CACHE_NONE;
	uint32_t index = 0;
	uint32_t first_sample = 0;
	uint64_t first_time = 0;
	FflMp4SttsEntry *entry = NULL;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || sample == 0 || reader == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (boxes->stts_box.offset == 0 || boxes->stsz_box.offset == 0) {
		ret = VUMP4_ERR_FORMAT;
	} else {
		if (boxes->stts_count == 0 || boxes->sample_count == 0)
			return VUMP4_ERR_NOT_FOUND;

		ret = fflmp4_cache_plan(sample, reader->stts.range.range_first,
					reader->stts.range.range_end,
					boxes->sample_count + 1, &mode);
		if (ret == VUMP4_OK) {
			switch (mode) {
			case FFLMP4_CACHE_RELOAD_BACK:
			case FFLMP4_CACHE_PREV:
				ret = fflmp4_stts_load_prev(ctx, io, boxes, 0, sample, 0, mode,
							    &reader->stts);
				break;
			case FFLMP4_CACHE_NEXT:
			case FFLMP4_CACHE_RELOAD:
				ret = fflmp4_stts_load_next(ctx, io, boxes, 0, sample, 0, mode,
							    &reader->stts);
				break;
			}
		}
		if (ret == VUMP4_OK)
			ret = fflmp4_cache_scan_plan(sample, reader->stts.range.range_first,
						     reader->stts.range.range_cur,
						     reader->stts.range.range_end, &mode);
		if (ret == VUMP4_OK) {
			switch (mode) {
			case FFLMP4_CACHE_UP:
			case FFLMP4_CACHE_PREV:
				ret = fflmp4_stts_scan_up(ctx, boxes, mode, 0, sample, 0, &reader->stts,
							  &index, &first_sample, &first_time);
				break;
			case FFLMP4_CACHE_NEXT:
			case FFLMP4_CACHE_DOWN:
				ret = fflmp4_stts_scan_down(ctx, boxes, mode, 0, sample, 0,
							    &reader->stts, &index, &first_sample,
							    &first_time);
				break;
			}
		}
		if (ret == VUMP4_OK && out_run != NULL) {
			ret = fflmp4_cache_get_entry(&reader->stts.range.table, index, (void **)&entry);
			if (ret == VUMP4_OK) {
				if (entry == NULL)
					return VUMP4_ERR_INTERNAL;
				out_run->sample_count = entry->sample_count;
				out_run->value = entry->sample_delta;
			}
		}
		if (ret == VUMP4_OK) {
			if (out_first_sample != NULL)
				*out_first_sample = first_sample;
			if (out_first_time != NULL)
				*out_first_time = first_time;
		}
		if (ret != VUMP4_ERR_FORMAT)
			return ret;
	}
	fflmp4_stts_cache_reset(reader);
	return ret;
}

/* stts run holding decode time `time` */
int fflmp4_get_stts_run_at(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint64_t time,
			   FflMp4TrackReader *reader, FflMp4SampleRun *out_run,
			   uint32_t *out_first_sample, uint64_t *out_first_time)
{
	int mode = FFLMP4_CACHE_NONE;
	uint32_t index = 0;
	uint32_t first_sample = 0;
	uint64_t first_time = 0;
	FflMp4SttsEntry *entry = NULL;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || reader == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (boxes->stts_box.offset == 0 || boxes->stsz_box.offset == 0) {
		ret = VUMP4_ERR_FORMAT;
	} else {
		if (boxes->stts_count == 0 || boxes->sample_count == 0)
			return VUMP4_ERR_NOT_FOUND;

		ret = fflmp4_cache_plan(time, reader->stts.time_first, reader->stts.time_end,
					reader->stts.range.table.duration, &mode);
		if (ret == VUMP4_OK) {
			switch (mode) {
			case FFLMP4_CACHE_RELOAD_BACK:
			case FFLMP4_CACHE_PREV:
				ret = fflmp4_stts_load_prev(ctx, io, boxes, 1, 0, time, mode,
							    &reader->stts);
				break;
			case FFLMP4_CACHE_NEXT:
			case FFLMP4_CACHE_RELOAD:
				ret = fflmp4_stts_load_next(ctx, io, boxes, 1, 0, time, mode,
							    &reader->stts);
				break;
			}
		}
		if (ret == VUMP4_OK)
			ret = fflmp4_cache_scan_plan(time, reader->stts.time_first,
						     reader->stts.time_cur, reader->stts.time_end,
						     &mode);
		if (ret == VUMP4_OK) {
			switch (mode) {
			case FFLMP4_CACHE_UP:
			case FFLMP4_CACHE_PREV:
				ret = fflmp4_stts_scan_up(ctx, boxes, mode, 1, 0, time, &reader->stts,
							  &index, &first_sample, &first_time);
				break;
			case FFLMP4_CACHE_NEXT:
			case FFLMP4_CACHE_DOWN:
				ret = fflmp4_stts_scan_down(ctx, boxes, mode, 1, 0, time,
							    &reader->stts, &index, &first_sample,
							    &first_time);
				break;
			}
		}
		if (ret == VUMP4_OK && out_run != NULL) {
			ret = fflmp4_cache_get_entry(&reader->stts.range.table, index, (void **)&entry);
			if (ret == VUMP4_OK) {
				if (entry == NULL)
					return VUMP4_ERR_INTERNAL;
				out_run->sample_count = entry->sample_count;
				out_run->value = entry->sample_delta;
			}
		}
		if (ret == VUMP4_OK) {
			if (out_first_sample != NULL)
				*out_first_sample = first_sample;
			if (out_first_time != NULL)
				*out_first_time = first_time;
		}
		if (ret != VUMP4_ERR_FORMAT)
			return ret;
	}
	fflmp4_stts_cache_reset(reader);
	return ret;
}

/* media duration: the sum of the stts runs */
int fflmp4_calc_stts_duration(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes,
			      FflMp4TrackReader *reader, uint64_t *out_duration)
{
	FflMp4SampleRun run;
	uint64_t duration = 0;
	uint32_t sample;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || reader == NULL || out_duration == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (boxes->stsz_box.offset == 0)
		return VUMP4_ERR_FORMAT;
	if (boxes->sample_count == 0)
		return VUMP4_ERR_NOT_FOUND;

	fflmp4_stts_cache_reset(reader);
	sample = 1;
	for (;;) {
		ret = fflmp4_get_stts_run(ctx, io, boxes, sample, reader, &run, NULL, NULL);
		if (ret != VUMP4_OK)
			break;
		sample += run.sample_count;
		duration += (uint32_t)(run.sample_count * run.value);
		if (sample > boxes->sample_count) {
			*out_duration = duration;
			break;
		}
	}
	return ret;
}

int fflmp4_decode_stts(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst)
{
	FflMp4SttsEntry *entries = dst;
	FflMp4SttsEntry *entry;
	uint32_t sample;
	uint64_t time;
	uint64_t span;
	uint32_t n;
	uint32_t i;
	int ret = VUMP4_OK;

	if (cache == NULL || raw == NULL || count == 0 || dst == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (forward) {
		if (cache->head == cache->tail) {
			sample = 1;
			time = 0;
		} else {
			entry = (FflMp4SttsEntry *)cache->buf + (cache->tail - 1);
			sample = entry->first_sample + entry->sample_count;
			time = entry->first_time + (uint32_t)(entry->sample_count * entry->sample_delta);
		}
	} else if (cache->head == cache->tail) {
		time = cache->duration;
		sample = cache->sample_count + 1;
	} else {
		entry = (FflMp4SttsEntry *)cache->buf + cache->head;
		time = entry->first_time;
		sample = entry->first_sample;
	}

	entry = entries;
	n = count;
	do {
		entry->sample_count = vump4_be32(raw);
		entry->sample_delta = vump4_be32(raw + 4);
		n--;
		raw += 8;
		entry++;
	} while (n != 0);

	if (forward) {
		entry = entries;
		n = count;
		do {
			entry->first_sample = sample;
			n--;
			entry->first_time = time;
			sample += entry->sample_count;
			time += (uint64_t)entry->sample_count * entry->sample_delta;
			entry++;
		} while (n != 0);
		return ret;
	}

	entry = &entries[count - 1];
	for (i = 0;;) {
		n = entry->sample_count;
		if (sample < n)
			return VUMP4_ERR_FORMAT;
		span = (uint64_t)n * entry->sample_delta;
		if (time < span)
			return VUMP4_ERR_FORMAT;
		time -= span;
		entry->first_time = time;
		entry->first_sample = sample - n;
		entry--;
		sample -= n;
		if (++i >= count)
			break;
	}
	return ret;
}

/* set the media duration a track's stts is read against */
int fflmp4_set_track_duration(const FflMp4TrackDuration *param, FflMp4File *file)
{
	FflMp4TrackReader *reader;
	int ret;

	if (param == NULL || file == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (param->track_index == 0)
		return VUMP4_ERR_INVALID_ARG;

	reader = NULL;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, param->track_index, NULL);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_get_reader(file, param->track_index, &reader);
	if (ret != VUMP4_OK)
		return ret;
	if (reader == NULL)
		return VUMP4_ERR_INTERNAL;
	reader->stts.range.table.duration = param->duration;
	fflmp4_stts_cache_reset(reader);
	return VUMP4_OK;
}

/* sum of the segment durations of a track's edit list */
int fflmp4_get_edit_duration(FflMp4File *file, uint32_t track_index, uint64_t *out_duration)
{
	FflMp4TrackBoxes *boxes = NULL;
	uint8_t *buf = NULL;
	uint64_t read_size = 0;
	uint64_t total = 0;
	uint64_t offset;
	uint64_t size;
	uint64_t entry_size;
	uint32_t count;
	uint32_t version;
	const uint8_t *cur;
	const uint8_t *end;
	uint32_t i;
	int ret;

	if (file == NULL || track_index == 0 || out_duration == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
		if (ret == VUMP4_OK) {
			if (boxes == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				offset = boxes->elst.offset;
				count = boxes->elst_count;
				size = boxes->elst.size;
				version = boxes->elst_version_flags >> 24;
				if (version >= 2) {
					ret = VUMP4_ERR_FORMAT;
				} else if (offset == total) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else {
					buf = vump4_pool_alloc(file->ctx, 1, size);
					if (buf == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
					} else {
						ret = vump4_io_seek(file->ctx, file->io, offset, 0);
						if (ret == VUMP4_OK)
							ret = vump4_io_read(file->ctx, file->io, buf, size,
									    &read_size);
						if (ret == VUMP4_OK) {
							if (read_size != size) {
								ret = VUMP4_ERR_IO;
							} else {
								entry_size = 12;
								cur = buf;
								end = buf + size;
								if (version == 1)
									entry_size = 20;
								for (i = 0; i < count; i++) {
									if ((uint64_t)(end - cur) < entry_size)
										break;
									if (version == 1) {
										total += fflmp4_be64(cur);
										cur += 20;
									} else {
										total += vump4_be32(cur);
										cur += 12;
									}
								}
								*out_duration = total;
							}
						}
					}
				}
			}
		}
	}
	if (file != NULL)
		vump4_pool_free(file->ctx, buf);
	return ret;
}

/* duration of a track in the movie timescale: its edit list, else its media duration */
int fflmp4_get_track_duration(FflMp4File *file, uint32_t track_index, uint64_t *out_duration)
{
	FflMp4Track *track;
	uint64_t duration;
	int ret;

	if (file == NULL || track_index == 0 || out_duration == NULL)
		return VUMP4_ERR_INVALID_ARG;
	track = NULL;
	duration = 0;
	ret = fflmp4_get_edit_duration(file, track_index, &duration);
	if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
		return ret;
	if (ret == VUMP4_ERR_NOT_FOUND) {
		ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
		if (ret != VUMP4_OK)
			return ret;
		if (track == NULL)
			return VUMP4_ERR_INTERNAL;
		if (track->mdhd.offset == 0)
			return VUMP4_ERR_FORMAT;
		ret = ff4_rescale_u64(track->duration, track->timescale, file->info.moov.timescale,
				      &duration);
		if (ret != VUMP4_OK)
			return ret;
	}
	*out_duration = duration;
	return ret;
}
