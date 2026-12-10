/*
 * SceLibFflMp4: sample reading in fragmented files.
 *
 * Two moofs are held at a time.  Their trafs keep the tfhd defaults and a list of the truns
 * read so far, each with a window of its sample entries in memory.
 */

#include "fflmp4_internal.h"

/* set the share of the reader memory kept for fragments */
int fflmp4_set_cache_percent(const uint32_t *percent, FflMp4File *file)
{
	FflMp4FragState *frag;
	int ret = VUMP4_OK;

	if (percent == NULL || file == NULL)
		return VUMP4_ERR_INVALID_ARG;
	frag = file->frag;
	if (frag == NULL)
		return VUMP4_ERR_UNSUPPORTED;
	if (*percent > 100)
		return VUMP4_ERR_INVALID_ARG;
	frag->cache_percent = *percent;
	return ret;
}

/* which moof comes first in the file, and which second */
int fflmp4_order_moofs(const FflMp4FragMoof *moofs, uint32_t *out_first, uint32_t *out_second)
{
	uint32_t first;
	uint32_t second = 0;
	int ret = VUMP4_OK;

	if (moofs == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (moofs[0].offset != 0 && moofs[1].offset != 0) {
		if (moofs[0].offset >= moofs[1].offset) {
			first = 1;
			second = 0;
		} else {
			second = 1;
			first = 0;
		}
	} else {
		first = 0;
		if (moofs[0].offset != 0) {
			second = 0;
		} else if (moofs[1].offset != 0) {
			second = 1;
			first = 1;
		}
	}
	if (out_first != NULL)
		*out_first = first;
	if (out_second != NULL)
		*out_second = second;
	return ret;
}

/* the run whose samples in memory include `sample` */
int fflmp4_find_run(FflMp4FragRun *head, uint64_t time, FflMp4FragRun **out_run)
{
	int ret = VUMP4_OK;

	if (out_run == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (head->first_time <= time && head->end_time > time)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	*out_run = head;
	return ret;
}

int fflmp4_free_runs(VuMp4Context *ctx, FflMp4FragRun **phead)
{
	FflMp4FragRun *run;
	FflMp4FragRun *next;
	int ret = VUMP4_OK;

	if (ctx == NULL || phead == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (run = *phead; run != NULL; run = next) {
		next = run->next;
		if (run->entries != NULL)
			vump4_pool_free(ctx, run->entries);
		vump4_pool_free(ctx, run);
	}
	*phead = NULL;
	return ret;
}

/* memory the runs take, all of them or only the first */
int fflmp4_get_runs_size(FflMp4FragRun *head, int all, uint64_t *out_size)
{
	uint64_t size = 0;
	int ret = VUMP4_OK;

	if (out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		size += (uint64_t)(head->entry_size * head->capacity) + 0x90;
		if (!all)
			break;
	}
	*out_size = size;
	return ret;
}

/* sample `sample` of a run, from the run's entries or the traf's defaults */
int fflmp4_get_run_sample(const FflMp4FragTraf *traf, const FflMp4FragRun *run, uint32_t sample,
			  FflMp4FragSample *out)
{
	const uint32_t *entry;
	uint32_t flags;
	int ret = VUMP4_OK;

	if (traf == NULL || run == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (sample < run->first || sample >= run->end_sample)
		return VUMP4_ERR_INVALID_ARG;
	out->size = traf->default_size;
	out->duration = traf->default_duration;
	out->composition_offset = 0;
	out->sample_desc_index = traf->sample_desc_index;
	out->sync = (traf->default_flags & FFLMP4_SAMPLE_NON_SYNC) == 0;
	flags = run->flags;
	entry = &run->entries[(run->entry_size >> 2) * (sample - run->first)];
	if (flags & FFLMP4_TRUN_DURATION)
		out->duration = *entry++;
	if (flags & FFLMP4_TRUN_SIZE)
		out->size = *entry++;
	if (flags & FFLMP4_TRUN_FLAGS)
		out->sync = (*entry++ & FFLMP4_SAMPLE_NON_SYNC) == 0;
	if (sample == 1 && (flags & FFLMP4_TRUN_FIRST_FLAGS))
		out->sync = (run->first_sample_flags & FFLMP4_SAMPLE_NON_SYNC) == 0;
	if (flags & FFLMP4_TRUN_COMPOSITION)
		out->composition_offset = *entry;
	return ret;
}

/* the tfra box of track `track_id` */
int fflmp4_find_tfra(FflMp4TfraNode *head, uint32_t track_id, FflMp4TfraNode **out_tfra)
{
	int ret = VUMP4_OK;

	if (head == NULL || out_tfra == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (head->track_id == track_id)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	*out_tfra = head;
	return ret;
}

/* the random access entry at `time`, or the last one before it */
int fflmp4_search_random_access(const FflMp4RandomAccessTable *table, uint32_t reserved, uint64_t time,
				FflMp4RandomAccess **out_entry)
{
	FflMp4RandomAccess *entry = NULL;
	uint32_t lo = 0;
	uint32_t hi;
	uint32_t mid;
	int ret = VUMP4_OK;

	if (table == NULL || out_entry == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (table->entries != NULL) {
		hi = table->count;
		mid = hi >> 1;
		for (;;) {
			entry = &table->entries[mid];
			if (entry == NULL)
				return VUMP4_ERR_INTERNAL;
			if (hi - lo <= 1 || entry->time == time)
				break;
			if (entry->time >= time) {
				hi = mid;
				mid = (mid + lo) >> 1;
			} else {
				lo = mid;
				mid = (hi + mid) >> 1;
			}
		}
		if (entry->time > time)
			entry = NULL;
	}
	*out_entry = entry;
	return ret;
}

/* the traf of track `track_index` in a moof */
int fflmp4_get_traf(FflMp4FragMoof *moof, uint32_t track_index, FflMp4FragTraf **out_traf)
{
	FflMp4FragTraf *traf;
	uint32_t i;
	int ret = VUMP4_OK;

	if (moof == NULL || track_index == 0 || out_traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	traf = moof->trafs;
	if (traf == NULL)
		return VUMP4_ERR_INTERNAL;
	for (i = 0; i < moof->traf_count; traf++) {
		if (traf->track_index == track_index)
			break;
		i++;
	}
	if (i >= moof->traf_count || traf->track_index != track_index)
		traf = NULL;
	*out_traf = traf;
	return ret;
}

int fflmp4_append_run(FflMp4FragRun *run, FflMp4FragTraf *traf)
{
	FflMp4FragRun *tail;
	int ret = VUMP4_OK;

	if (run == NULL || traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	tail = traf->runs_tail;
	if (traf->runs_head == NULL)
		traf->runs_head = run;
	if (tail != NULL)
		tail->next = run;
	traf->runs_tail = run;
	return ret;
}

int fflmp4_remove_run(VuMp4Context *ctx, FflMp4FragRun *run, FflMp4FragTraf *traf)
{
	FflMp4FragRun **link;
	FflMp4FragRun *cur;
	FflMp4FragRun *next;
	int ret = VUMP4_OK;

	if (ctx == NULL || run == NULL || traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	link = &traf->runs_head;
	if (traf->runs_head != NULL) {
		cur = traf->runs_head;
		for (;;) {
			next = cur->next;
			if (cur == run)
				break;
			cur = next;
			link = &(*link)->next;
			if (next == NULL)
				goto out;
		}
		if (cur->entries != NULL)
			vump4_pool_free(ctx, cur->entries);
		vump4_pool_free(ctx, cur);
		*link = next;
	}
out:
	if (traf->runs_head == NULL)
		traf->runs_tail = NULL;
	return ret;
}

/* a copy of a run and its entries, charged to `read` */
int fflmp4_copy_run(VuMp4Context *ctx, const FflMp4FragRun *src, FflMp4ReadBuffer *read, FflMp4FragRun **out_run)
{
	FflMp4FragRun *run;
	FflMp4FragRun *next;
	uint64_t size;
	int ret;

	if (ctx == NULL || src == NULL || read == NULL || out_run == NULL)
		return VUMP4_ERR_INVALID_ARG;
	run = vump4_pool_alloc(ctx, 2, sizeof(FflMp4FragRun));
	if (run != NULL) {
		*run = *src;
		size = (uint64_t)run->capacity * run->entry_size;
		run->entries = vump4_pool_alloc(ctx, 2, size);
		if (run->entries != NULL) {
			vump4_memcpy(ctx, run->entries, size, src->entries, size);
			run->next = NULL;
			ret = VUMP4_OK;
			*out_run = run;
			read->used += (uint64_t)(src->entry_size * src->capacity) + 0x90;
			return ret;
		}
	}
	ret = VUMP4_ERR_NO_MEMORY;
	if (run != NULL) {
		do {
			next = run->next;
			if (run->entries != NULL)
				vump4_pool_free(ctx, run->entries);
			vump4_pool_free(ctx, run);
			run = next;
		} while (next != NULL);
	}
	return ret;
}

/* a copy of a traf and its runs */
int fflmp4_copy_traf(VuMp4Context *ctx, const FflMp4FragTraf *src, FflMp4ReadBuffer *read, FflMp4FragTraf *dst)
{
	FflMp4FragRun *run;
	FflMp4FragRun *copy = NULL;
	int ret;

	if (ctx == NULL || src == NULL || read == NULL || dst == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = VUMP4_OK;
	*dst = *src;
	dst->runs_head = NULL;
	dst->runs_tail = NULL;
	for (run = src->runs_head; run != NULL; run = run->next) {
		ret = fflmp4_copy_run(ctx, run, read, &copy);
		if (ret != VUMP4_OK)
			break;
		ret = fflmp4_append_run(copy, dst);
		if (ret != VUMP4_OK)
			break;
	}
	return ret;
}

/* drop the runs of a traf, all of them or all but the first */
int fflmp4_drop_runs(VuMp4Context *ctx, int all, FflMp4ReadBuffer *read, FflMp4FragTraf *traf)
{
	FflMp4FragRun *head;
	uint64_t used;
	uint64_t size = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || read == NULL || traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	used = read->used;
	head = traf->runs_head;
	if (all) {
		traf->pos = traf->first_child;
		ret = fflmp4_get_runs_size(head, 1, &size);
		if (ret != VUMP4_OK)
			return ret;
		used = size > used ? 0 : used - size;
		fflmp4_free_runs(ctx, &traf->runs_head);
		traf->runs_tail = NULL;
	} else {
		if (head == NULL)
			return VUMP4_ERR_INTERNAL;
		traf->pos = head->entries_offset;
		head->first = 0;
		head->end_sample = 0;
		if (head->next != NULL) {
			ret = fflmp4_get_runs_size(head->next, 1, &size);
			if (ret != VUMP4_OK)
				return ret;
			used = size > used ? 0 : used - size;
			fflmp4_free_runs(ctx, &traf->runs_head->next);
			traf->runs_tail = traf->runs_head;
		}
	}
	read->used = used;
	return ret;
}

/* forget a moof: free its trafs' runs and give their memory back to the readers */
int fflmp4_clear_moof(VuMp4Context *ctx, FflMp4TrackReader *readers, FflMp4FragMoof *moof)
{
	FflMp4FragTraf *traf;
	FflMp4TrackReader *reader;
	uint64_t used = 0;
	uint64_t size = 0;
	uint32_t i;
	int ret;

	if (ctx == NULL || readers == NULL || moof == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = VUMP4_OK;
	traf = moof->trafs;
	moof->offset = 0;
	moof->end = 0;
	if (traf != NULL) {
		for (i = 0; i < moof->traf_count; i++, traf++) {
			if (traf->runs_head == NULL)
				continue;
			reader = NULL;
			ret = fflmp4_find_reader(readers, traf->track_index, &reader);
			if (ret != VUMP4_OK)
				return ret;
			if (reader != NULL) {
				if (reader->read == NULL)
					return VUMP4_ERR_INTERNAL;
				used = reader->read->used;
				ret = fflmp4_get_runs_size(traf->runs_head, 1, &size);
				if (ret != VUMP4_OK)
					return ret;
			}
			fflmp4_free_runs(ctx, &traf->runs_head);
			traf->runs_tail = NULL;
			if (reader != NULL) {
				if (reader->read == NULL)
					return VUMP4_ERR_INTERNAL;
				used = size > used ? 0 : used - size;
				reader->read->used = used;
				reader->read->traf = NULL;
			}
		}
		vump4_memset(ctx, moof->trafs, 0, sizeof(FflMp4FragTraf) * moof->traf_count);
	}
	return ret;
}

static inline __attribute__((always_inline)) int fflmp4_read_tfhd(VuMp4Context *ctx, void *io, const FflMp4Moov *moov, uint64_t offset,
			    FflMp4FragTraf *traf)
{
	VuMp4TrexNode *trex = NULL;
	uint64_t base_data_offset;
	uint32_t flags = 0;
	uint32_t track_id = 0;
	uint32_t track_index = 0;
	uint32_t sample_desc_index = 0;
	uint32_t duration = 0;
	uint32_t size = 0;
	uint32_t sample_flags = 0;
	int ret;

	if (ctx == NULL || io == NULL || moov == NULL || traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	base_data_offset = 0;
	ret = vump4_io_seek(ctx, io, offset, 0);
	if (ret != VUMP4_OK)
		return ret;
	ret = vump4_io_read_be32(ctx, io, &flags);
	if (ret != VUMP4_OK)
		return ret;
	ret = vump4_io_read_be32(ctx, io, &track_id);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_find_track_index(moov->trak_head, track_id, &track_index);
	if (ret == VUMP4_ERR_NOT_FOUND)
		return VUMP4_ERR_FORMAT;
	if (ret != VUMP4_OK)
		return ret;
	ret = vump4_find_trex_by_track_id(moov->trex_head, track_id, &trex);
	if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
		return ret;
	ret = VUMP4_OK;
	if (trex != NULL) {
		sample_desc_index = trex->default_sample_desc_index;
		duration = trex->default_sample_duration;
		size = trex->default_sample_size;
		sample_flags = trex->default_sample_flags;
	}
	if (flags & FFLMP4_TFHD_BASE_DATA_OFFSET) {
		ret = vump4_io_read_be64(ctx, io, &base_data_offset);
		if (ret != VUMP4_OK)
			return ret;
	}
	if (flags & FFLMP4_TFHD_SAMPLE_DESC) {
		ret = vump4_io_read_be32(ctx, io, &sample_desc_index);
		if (ret != VUMP4_OK)
			return ret;
	}
	if (flags & FFLMP4_TFHD_DURATION) {
		ret = vump4_io_read_be32(ctx, io, &duration);
		if (ret != VUMP4_OK)
			return ret;
	}
	if (flags & FFLMP4_TFHD_SIZE) {
		ret = vump4_io_read_be32(ctx, io, &size);
		if (ret != VUMP4_OK)
			return ret;
	}
	if (flags & FFLMP4_TFHD_FLAGS) {
		ret = vump4_io_read_be32(ctx, io, &sample_flags);
		if (ret != VUMP4_OK)
			return ret;
	}
	traf->tfhd_flags = flags;
	traf->tfhd_track_id = track_id;
	traf->track_index = track_index;
	traf->base_data_offset = base_data_offset;
	traf->sample_desc_index = sample_desc_index;
	traf->default_duration = duration;
	traf->default_size = size;
	traf->default_flags = sample_flags;
	return ret;
}

/* the tfhd of a traf */
int fflmp4_read_traf_header(VuMp4Context *ctx, void *io, const FflMp4Moov *moov, FflMp4FragTraf *traf)
{
	VuMp4BoxHeader hdr;
	uint64_t pos;
	int ret = VUMP4_OK;

	if (ctx == NULL || io == NULL || moov == NULL || traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	pos = traf->pos;
	while (traf->pos + 8 < traf->end) {
		ret = vump4_parse_box_io(ctx, io, pos, traf->end - pos, &hdr);
		if (ret != VUMP4_OK)
			break;
		pos += hdr.box_size;
		if (hdr.type == FOURCC_TFHD) {
			ret = fflmp4_read_tfhd(ctx, io, moov, hdr.payload_offset, traf);
			break;
		}
	}
	return ret;
}

/* the header of a trun box */
int fflmp4_read_trun(VuMp4Context *ctx, void *io, uint32_t index, uint64_t data_offset, uint64_t base_time,
		     uint64_t base_data_offset, const VuMp4BoxHeader *box, FflMp4FragRun *run)
{
	uint32_t raw[2];
	uint64_t read = 0;
	uint64_t data;
	uint32_t flags;
	uint32_t sample_count = 0;
	uint32_t first_flags = 0;
	int32_t offset = 0;
	uint32_t hdr_size;
	uint32_t entry_size;
	int ret;

	if (ctx == NULL || io == NULL || box == NULL || run == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = vump4_io_seek(ctx, io, box->payload_offset, 0);
	if (ret != VUMP4_OK)
		return ret;
	ret = vump4_io_read(ctx, io, raw, sizeof(raw), &read);
	if (ret != VUMP4_OK)
		return ret;
	if (read != sizeof(raw))
		return VUMP4_ERR_IO;
	flags = __builtin_rev(raw[0]);
	sample_count = __builtin_rev(raw[1]);
	data = data_offset;
	hdr_size = 8;
	if (flags & FFLMP4_TRUN_DATA_OFFSET) {
		ret = vump4_io_read_be32(ctx, io, (uint32_t *)&offset);
		if (ret != VUMP4_OK)
			return ret;
		hdr_size = 12;
		if (offset >= 0) {
			if (~base_data_offset < (uint32_t)offset)
				return VUMP4_ERR_OVERFLOW;
			data = base_data_offset + (uint32_t)offset;
		} else {
			if (base_data_offset < (uint32_t)-offset)
				return VUMP4_ERR_OVERFLOW;
			data = base_data_offset - (uint32_t)-offset;
		}
	}
	if (flags & FFLMP4_TRUN_FIRST_FLAGS) {
		ret = vump4_io_read_be32(ctx, io, &first_flags);
		if (ret != VUMP4_OK)
			return ret;
		hdr_size += 4;
	}
	entry_size = ((flags & FFLMP4_TRUN_DURATION) ? 4 : 0) + ((flags & FFLMP4_TRUN_SIZE) ? 4 : 0) +
		     ((flags & FFLMP4_TRUN_FLAGS) ? 4 : 0) + ((flags & FFLMP4_TRUN_COMPOSITION) ? 4 : 0);
	if (entry_size != 0) {
		ret = vump4_clamp_count(box->payload_size - hdr_size, entry_size, sample_count, &sample_count);
		if (ret != VUMP4_OK)
			return ret;
	}
	run->offset = box->box_offset;
	run->index = index;
	run->flags = flags;
	run->end = box->box_offset + box->box_size;
	run->pos = box->payload_offset + hdr_size;
	run->entries_offset = run->pos;
	run->sample_count = sample_count;
	run->first_sample_flags = first_flags;
	run->entry_size = entry_size;
	run->data_offset = data;
	run->base_time = base_time;
	return ret;
}

/* read the next window of entries of the traf's last run */
int fflmp4_load_run_entries(VuMp4Context *ctx, void *io, const FflMp4FragTraf *traf)
{
	FflMp4FragRun *run;
	uint32_t *entries;
	uint32_t *entry;
	uint32_t *dst;
	uint64_t pos;
	uint64_t read = 0;
	uint32_t entry_size;
	uint32_t words;
	uint32_t count = FFLMP4_CACHE_RUN;
	uint32_t first;
	uint32_t end;
	uint32_t capacity;
	uint32_t kept = 0;
	uint32_t drop = 0;
	uint32_t keep;
	uint32_t flags;
	uint32_t i;
	uint32_t n;
	int ret;

	if (ctx == NULL || io == NULL || traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	run = traf->runs_tail;
	first = run->first;
	capacity = run->capacity;
	pos = run->pos;
	entry_size = run->entry_size;
	words = entry_size >> 2;
	entries = run->entries;
	end = run->end_sample;
	flags = run->flags;
	if (first == 0) {
		end = 1;
		run->first = 1;
		run->first_data = run->data_offset;
		run->end_data = run->data_offset;
		first = 1;
		run->end_sample = 1;
		run->first_time = run->base_time;
		run->end_time = run->base_time;
	}
	if (end > first)
		kept = end - first;
	if (capacity < FFLMP4_CACHE_RUN || entry_size == 0)
		count = capacity;
	if (run->sample_count + 1 < count + end)
		count = run->sample_count - end + 1;
	keep = capacity;
	if (capacity < count + kept)
		drop = count + kept - capacity;
	entry = entries;
	if (flags & (FFLMP4_TRUN_DURATION | FFLMP4_TRUN_SIZE)) {
		for (i = 0; i < drop; i++) {
			const uint32_t *field = entry;

			run->first = ++first;
			if (flags & FFLMP4_TRUN_DURATION)
				run->first_time += *field++;
			else
				run->first_time += traf->default_duration;
			if (flags & FFLMP4_TRUN_SIZE)
				run->first_data += *field;
			else
				run->first_data += traf->default_size;
			entry += words;
		}
	} else {
		first += drop;
		run->first = first;
		run->first_time += drop * traf->default_duration;
		run->first_data += drop * traf->default_size;
	}
	if (drop != 0 && drop != keep) {
		ff4_memmove(ctx, entries, (keep - drop) * entry_size, entries + drop * words,
			      (keep - drop) * entry_size);
		first = run->first;
		entries = run->entries;
		end = run->end_sample;
	}
	dst = entries;
	if (first < end)
		dst = &entries[(end - first) * words];
	ret = vump4_io_seek(ctx, io, pos, 0);
	if (ret != VUMP4_OK)
		return ret;
	if (run->entry_size != 0 && count != 0) {
		ret = vump4_io_read(ctx, io, dst, (uint64_t)count * run->entry_size, &read);
		if (ret != VUMP4_OK)
			return ret;
		pos += read;
		if ((uint64_t)count * run->entry_size != read)
			return VUMP4_ERR_IO;
		entry = dst;
		for (n = words * count; n != 0; n--) {
			*entry = vump4_be32((const uint8_t *)entry);
			entry++;
		}
	}
	end = run->end_sample;
	if (run->flags & (FFLMP4_TRUN_DURATION | FFLMP4_TRUN_SIZE)) {
		for (i = 0; i < count; i++) {
			const uint32_t *field = dst;

			run->end_sample = ++end;
			if (run->flags & FFLMP4_TRUN_DURATION)
				run->end_time += *field++;
			else
				run->end_time += traf->default_duration;
			if (run->flags & FFLMP4_TRUN_SIZE)
				run->end_data += *field;
			else
				run->end_data += traf->default_size;
			dst += words;
		}
	} else {
		end += count;
		run->end_sample = end;
		run->end_time += count * traf->default_duration;
		run->end_data += count * traf->default_size;
	}
	if (end > run->sample_count || pos + run->entry_size > run->end)
		run->pos = run->end;
	else
		run->pos = pos;
	return ret;
}

/* read the next trun of a traf into a new run, making room in `read` */
int fflmp4_read_next_run(VuMp4Context *ctx, void *io, const VuMp4BoxHeader *box, FflMp4ReadBuffer *read,
			 FflMp4FragTraf *traf)
{
	FflMp4FragRun *run = NULL;
	FflMp4FragRun *head;
	FflMp4FragRun *next;
	FflMp4FragRun *tail;
	uint64_t used;
	uint64_t time;
	uint64_t data;
	uint64_t need;
	uint64_t size;
	uint32_t index;
	uint32_t capacity;
	int ret;

	if (ctx == NULL || io == NULL || box == NULL || read == NULL || traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	tail = traf->runs_tail;
	used = read->used;
	if (tail != NULL) {
		time = tail->end_time;
		index = tail->index + 1;
		data = tail->end_data;
	} else {
		time = traf->base_time;
		index = 1;
		data = traf->base_data_offset;
	}
	if (read->size < used + 0x88) {
		head = traf->runs_head;
		if (head == NULL)
			return VUMP4_ERR_NO_MEMORY;
		used -= (uint64_t)(head->entry_size * head->capacity) + 0x90;
		ret = fflmp4_remove_run(ctx, head, traf);
		if (ret != VUMP4_OK)
			return ret;
	}
	run = vump4_pool_alloc(ctx, 2, sizeof(FflMp4FragRun));
	if (run == NULL) {
		ret = VUMP4_ERR_NO_MEMORY;
		goto error;
	}
	used += 0x88;
	ret = fflmp4_read_trun(ctx, io, index, data, time, traf->base_data_offset, box, run);
	if (ret != VUMP4_OK)
		goto error;
	need = (uint64_t)run->entry_size * run->sample_count + 8;
	while (read->size < need + used) {
		head = traf->runs_head;
		if (head == NULL)
			break;
		size = (uint64_t)(head->entry_size * head->capacity) + 0x90;
		ret = fflmp4_remove_run(ctx, head, traf);
		if (ret != VUMP4_OK)
			goto error;
		used -= size;
	}
	if (read->size < used + 8) {
		ret = VUMP4_ERR_NO_MEMORY;
		goto error;
	}
	if (read->size >= need + used) {
		capacity = run->sample_count;
	} else if (run->entry_size == 0) {
		capacity = 1;
	} else {
		capacity = (uint32_t)((read->size - used - 8) / run->entry_size);
	}
	run->capacity = capacity;
	if (capacity == 0 && run->sample_count != 0) {
		ret = VUMP4_ERR_NO_MEMORY;
		goto error;
	}
	run->entries = NULL;
	if (capacity != 0) {
		run->entries = vump4_pool_alloc(ctx, 2, capacity * run->entry_size);
		if (run->entries == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
			goto error;
		}
	}
	ret = VUMP4_OK;
	used += run->capacity * run->entry_size + 8;
	tail = traf->runs_tail;
	if (traf->runs_head == NULL)
		traf->runs_head = run;
	if (tail != NULL)
		tail->next = run;
	traf->runs_tail = run;
	read->used = used;
	return ret;

error:
	if (run != NULL && ctx != NULL) {
		do {
			next = run->next;
			if (run->entries != NULL)
				vump4_pool_free(ctx, run->entries);
			vump4_pool_free(ctx, run);
			run = next;
		} while (next != NULL);
	}
	return ret;
}
