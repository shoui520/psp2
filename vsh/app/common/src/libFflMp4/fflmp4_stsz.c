/*
 * SceLibFflMp4: the sample size table (stsz).
 */

#include "fflmp4_internal.h"

int fflmp4_stsz_cache_reset(FflMp4TrackReader *reader)
{
	if (reader != NULL) {
		reader->stsz.first = 0;
		reader->stsz.end = 0;
		reader->stsz.cur = 0;
		reader->stsz.head = 0;
		reader->stsz.tail = 0;
	}
	return VUMP4_OK;
}

int fflmp4_decode_stsz(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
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

int fflmp4_stsz_load_next(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			  int mode, FflMp4TableCache *cache)
{
	uint32_t count = 0;
	uint32_t from;
	uint32_t seek;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (mode == FFLMP4_CACHE_RELOAD) {
		cache->head = 0;
		from = 1;
		cache->tail = 0;
		seek = 0;
		cache->first = 0;
		cache->end = 0;
	} else {
		from = cache->end;
		seek = from - 1;
	}

	ret = fflmp4_cache_seek(ctx, io, cache, seek);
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

static int fflmp4_stsz_load_prev(VuMp4Context *ctx, void *io, int mode, uint32_t sample,
				 FflMp4TableCache *cache)
{
	uint32_t count = 0;
	uint32_t from;
	int ret;

	if (cache == NULL)
		return VUMP4_ERR_INVALID_ARG;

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
		ret = fflmp4_cache_load_prev(ctx, io, count, cache);
		if (ret != VUMP4_OK)
			break;
		if ((cache->first <= sample && sample < cache->end) || from <= count) {
			if (cache->first > sample || cache->end <= sample)
				ret = VUMP4_ERR_NOT_FOUND;
			break;
		}
		from -= count;
	}
	return ret;
}

/* bring `sample` into the stsz cache */
int fflmp4_stsz_cache_seek(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			   FflMp4TrackReader *reader)
{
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
			ret = fflmp4_stsz_load_prev(ctx, io, mode, sample, &reader->stsz);
			break;
		case FFLMP4_CACHE_NEXT:
		case FFLMP4_CACHE_RELOAD:
			ret = fflmp4_stsz_load_next(ctx, io, boxes, sample, mode, &reader->stsz);
			break;
		}
	}
	if (ret == VUMP4_ERR_FORMAT)
		fflmp4_stsz_cache_reset(reader);
	return ret;
}

/* total size of `count` samples from `sample` */
int fflmp4_get_samples_size(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			    uint32_t count, FflMp4TrackReader *reader, uint64_t *out_size)
{
	uint64_t total = 0;
	uint32_t *entry = NULL;
	uint32_t sample_size;
	uint32_t index;
	uint32_t done;
	uint32_t at;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || sample == 0 || count == 0 ||
	    reader == NULL || out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (boxes->stsz_box.offset == 0)
		return VUMP4_ERR_FORMAT;
	if (boxes->sample_count == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (boxes->sample_count < sample + count - 1)
		return VUMP4_ERR_FORMAT;

	sample_size = boxes->sample_size;
	if (sample_size != 0) {
		total = (uint64_t)sample_size * count;
		*out_size = total;
		return VUMP4_OK;
	}

	if (boxes->stsz_type == FFLMP4_BOX_STSZ)
		ret = fflmp4_stsz_cache_seek(ctx, io, boxes, sample, reader);
	else
		ret = fflmp4_stz2_cache_seek(ctx, io, boxes, sample, reader);
	if (ret != VUMP4_OK)
		return ret;

	index = sample;
	done = 0;
	for (;;) {
		ret = fflmp4_cache_get_entry(&reader->stsz, index, (void **)&entry);
		if (ret != VUMP4_OK)
			break;
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
			break;
		}
		for (at = sample + done; done < count && at < reader->stsz.end; at++) {
			total += *entry++;
			done++;
		}
		if (done >= count) {
			*out_size = total;
			break;
		}
		index = done + sample;
		if (boxes->stsz_type == FFLMP4_BOX_STSZ)
			ret = fflmp4_stsz_load_next(ctx, io, boxes, index, FFLMP4_CACHE_NEXT,
						    &reader->stsz);
		else
			ret = fflmp4_stz2_load_next(ctx, io, boxes, index, FFLMP4_CACHE_NEXT,
						    &reader->stsz);
		if (ret != VUMP4_OK)
			break;
	}
	return ret;
}

int fflmp4_get_sample_size(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			   FflMp4TrackReader *reader, uint32_t *out_size)
{
	uint32_t *entry;
	uint32_t sample_size;
	int ret;

	if (ctx == NULL || io == NULL || boxes == NULL || sample == 0 || reader == NULL ||
	    out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (boxes->stsz_type != FFLMP4_BOX_STSZ)
		return fflmp4_get_stz2_sample_size(ctx, io, boxes, sample, reader, out_size);

	ret = VUMP4_OK;
	if (boxes->stsz_box.offset == 0)
		return VUMP4_ERR_FORMAT;
	if (boxes->sample_count == 0)
		return VUMP4_ERR_NOT_FOUND;
	sample_size = boxes->sample_size;
	if (sample_size == 0) {
		entry = NULL;
		ret = fflmp4_stsz_cache_seek(ctx, io, boxes, sample, reader);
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
