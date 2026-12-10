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
	for (cur = traf->runs_head; cur != NULL; cur = next) {
		next = cur->next;
		if (cur == run) {
			if (cur->entries != NULL)
				vump4_pool_free(ctx, cur->entries);
			vump4_pool_free(ctx, cur);
			*link = next;
			break;
		}
		link = &(*link)->next;
	}
	if (traf->runs_head == NULL)
		traf->runs_tail = NULL;
	return ret;
}

/* a copy of a run and its entries, charged to `read` */
int fflmp4_copy_run(VuMp4Context *ctx, const FflMp4FragRun *src, FflMp4ReadQuota *read, FflMp4FragRun **out_run)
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
int fflmp4_copy_traf(VuMp4Context *ctx, const FflMp4FragTraf *src, FflMp4ReadQuota *read, FflMp4FragTraf *dst)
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
int fflmp4_drop_runs(VuMp4Context *ctx, int all, FflMp4ReadQuota *read, FflMp4FragTraf *traf)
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
				used = reader->read->quota.used;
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
				reader->read->quota.used = used;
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

static inline void fflmp4_free_run_chain(VuMp4Context *ctx, FflMp4FragRun *run)
{
	FflMp4FragRun *next;

	if (run != NULL && ctx != NULL) {
		do {
			next = run->next;
			if (run->entries != NULL)
				vump4_pool_free(ctx, run->entries);
			vump4_pool_free(ctx, run);
			run = next;
		} while (next != NULL);
	}
}

/* read the next trun of a traf into a new run, making room in `read` */
int fflmp4_read_next_run(VuMp4Context *ctx, void *io, const VuMp4BoxHeader *box, FflMp4ReadQuota *read,
			 FflMp4FragTraf *traf)
{
	FflMp4FragRun *run = NULL;
	FflMp4FragRun *head;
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
	} else {
		used += 0x88;
		ret = fflmp4_read_trun(ctx, io, index, data, time, traf->base_data_offset, box, run);
	}
	if (ret == VUMP4_OK) {
		need = (uint64_t)run->entry_size * run->sample_count + 8;
		while (read->size < need + used) {
			head = traf->runs_head;
			if (head == NULL)
				break;
			size = (uint64_t)(head->entry_size * head->capacity) + 0x90;
			ret = fflmp4_remove_run(ctx, head, traf);
			if (ret != VUMP4_OK)
				break;
			used -= size;
		}
	}
	if (ret == VUMP4_OK && read->size < used + 8)
		ret = VUMP4_ERR_NO_MEMORY;
	if (ret == VUMP4_OK) {
		if (read->size >= need + used)
			capacity = run->sample_count;
		else if (run->entry_size == 0)
			capacity = 1;
		else
			capacity = (uint32_t)((read->size - used - 8) / run->entry_size);
		run->capacity = capacity;
		if (capacity == 0 && run->sample_count != 0)
			ret = VUMP4_ERR_NO_MEMORY;
	}
	if (ret == VUMP4_OK) {
		run->entries = NULL;
		if (capacity != 0) {
			run->entries = vump4_pool_alloc(ctx, 2, capacity * run->entry_size);
			if (run->entries == NULL)
				ret = VUMP4_ERR_NO_MEMORY;
		}
	}
	if (ret != VUMP4_OK) {
		fflmp4_free_run_chain(ctx, run);
		return ret;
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
}

/* give the empty trafs of moof `index` the tracks they lack: carried over from the other moof, or new */
int fflmp4_init_moof_trafs(FflMp4File *file, uint32_t index)
{
	FflMp4FragState *frag;
	FflMp4FragMoof *moof;
	FflMp4FragMoof *other;
	FflMp4FragTraf *traf;
	FflMp4FragTraf *src;
	FflMp4Track *track;
	FflMp4TrackReader *reader;
	uint64_t end = 0;
	uint32_t count;
	uint32_t other_count;
	uint32_t track_index;
	uint32_t i;
	uint32_t j;
	int ret = VUMP4_OK;

	if (file == NULL)
		return VUMP4_ERR_INVALID_ARG;
	frag = file->frag;
	if (frag == NULL)
		return VUMP4_ERR_INTERNAL;
	moof = &frag->moofs[index];
	other = &frag->moofs[(index + 1) & 1];
	if (moof->trafs == NULL)
		return VUMP4_ERR_INTERNAL;
	count = moof->traf_count;
	traf = moof->trafs;
	for (i = 0; i < count; i++) {
		if (traf->track_index == 0)
			break;
		if (end < traf->end)
			end = traf->end;
		traf++;
	}
	if (moof->offset != frag->first_moof && other->trafs != NULL) {
		other_count = other->traf_count;
		src = other->trafs;
		for (j = 0; j < other_count; j++, src++) {
			if (src->tfhd_track_id == 0)
				break;
			traf = moof->trafs;
			for (i = 0; i < count; i++) {
				if (traf->tfhd_track_id == 0 || traf->tfhd_track_id == src->tfhd_track_id)
					break;
				traf++;
			}
			if (i < count && traf->tfhd_track_id == 0) {
				*traf = *src;
				traf->offset = end;
				traf->end = end;
				traf->pos = end;
				traf->first_child = end;
				traf->base_time = src->time_end;
				traf->time_end = src->time_end;
				traf->runs_head = NULL;
				traf->runs_tail = NULL;
			}
		}
	} else if (count != 0) {
		track_index = 0;
		do {
			track_index++;
			traf = moof->trafs;
			for (i = 0; i < count; i++) {
				if (traf->track_index == 0 || traf->track_index == track_index)
					break;
				traf++;
			}
			if (i < count && traf->track_index == 0) {
				vump4_memset(file->ctx, traf, 0, sizeof(*traf));
				traf->track_index = track_index;
				traf->offset = end;
				traf->end = end;
				traf->pos = end;
				traf->first_child = end;
				track = NULL;
				ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
				if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
					break;
				if (ret == VUMP4_OK && track != NULL)
					traf->tfhd_track_id = track->track_id;
				reader = NULL;
				ret = fflmp4_find_reader(file->readers.head, track_index, &reader);
				if (ret != VUMP4_OK)
					break;
				count = moof->traf_count;
				if (reader != NULL) {
					traf->base_time = reader->stts.range.table.duration;
					traf->time_end = reader->stts.range.table.duration;
				}
				traf->runs_head = NULL;
				traf->runs_tail = NULL;
			}
		} while (track_index < count);
	}
	return ret;
}

/* sort random access entries by time: quicksort down to runs of 10, then one insertion sort */
int fflmp4_sort_random_access(VuMp4Context *ctx, FflMp4RandomAccessTable *table)
{
	uint32_t lo_stack[32];
	uint32_t hi_stack[32];
	FflMp4RandomAccess *entries;
	FflMp4RandomAccess tmp;
	uint64_t pivot;
	uint32_t count;
	uint32_t sp = 0;
	uint32_t lo;
	uint32_t hi;
	uint32_t i;
	uint32_t j;
	int32_t k;
	int ret;

	if (ctx == NULL || table == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = VUMP4_OK;
	vump4_memset(ctx, lo_stack, 0, sizeof(lo_stack));
	vump4_memset(ctx, hi_stack, 0, sizeof(hi_stack));
	count = table->count;
	entries = table->entries;
	if (count == 0)
		return ret;
	if (entries == NULL)
		return VUMP4_ERR_INTERNAL;
	lo = 0;
	hi = count - 1;
	for (;;) {
		if (hi - lo <= 10) {
			if (sp == 0) {
				for (i = 1; i < count; i++) {
					tmp = entries[i];
					for (k = (int32_t)i - 1; k >= 0; k--) {
						if (entries[k].time <= tmp.time)
							break;
						entries[k + 1] = entries[k];
					}
					entries[k + 1] = tmp;
				}
				break;
			}
			sp--;
			hi = hi_stack[sp];
			lo = lo_stack[sp];
		}
		pivot = entries[(lo + hi) >> 1].time;
		i = lo;
		j = hi;
		for (;;) {
			while (entries[i].time < pivot)
				i++;
			while (pivot < entries[j].time)
				j--;
			if (i >= j)
				break;
			tmp = entries[i];
			entries[i] = entries[j];
			entries[j] = tmp;
			i++;
			j--;
		}
		if (i - lo <= hi - j) {
			if (hi - j > 10) {
				if (sp > 32)
					return VUMP4_ERR_INTERNAL;
				lo_stack[sp] = j + 1;
				hi_stack[sp] = hi;
				sp++;
			}
			hi = i - 1;
		} else {
			if (i - lo > 10) {
				if (sp > 32)
					return VUMP4_ERR_INTERNAL;
				lo_stack[sp] = lo;
				hi_stack[sp] = i - 1;
				sp++;
			}
			lo = j + 1;
		}
	}
	return ret;
}

static inline uint32_t fflmp4_read_tfra_number(const uint8_t **pp, uint32_t length_size)
{
	const uint8_t *p = *pp;
	uint32_t value;

	switch (length_size) {
	case 0:
		value = p[0];
		p += 1;
		break;
	case 1:
		value = vump4_be16(p);
		p += 2;
		break;
	case 2:
		value = vump4_be24(p);
		p += 3;
		break;
	default:
		value = vump4_be32(p);
		p += 4;
		break;
	}
	*pp = p;
	return value;
}

/* one tfra entry */
int fflmp4_read_tfra_entry(VuMp4Context *ctx, Ff4BufStream *stream, const FflMp4TfraNode *tfra, uint32_t entry_size,
			   FflMp4RandomAccess *out)
{
	uint8_t buf[28];
	const uint8_t *p;
	uint64_t read = 0;
	uint64_t time;
	uint64_t moof_offset;
	uint32_t version;
	uint32_t trun_number;
	uint32_t sample_number;
	uint8_t traf_len;
	uint8_t trun_len;
	uint8_t sample_len;
	int ret;

	if (ctx == NULL || stream == NULL || tfra == NULL || entry_size == 0 || entry_size > sizeof(buf) ||
	    out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	traf_len = (tfra->length_sizes >> 4) & 3;
	trun_len = (tfra->length_sizes >> 2) & 3;
	sample_len = tfra->length_sizes & 3;
	version = tfra->version_flags >> 24;
	ret = ff4_stream_read(ctx, stream, buf, entry_size, &read);
	if (ret != VUMP4_OK)
		return ret;
	if (read != entry_size)
		return VUMP4_ERR_IO;
	if (version == 1) {
		time = vump4_be64(buf);
		moof_offset = vump4_be64(buf + 8);
		p = buf + 16;
	} else {
		time = vump4_be32(buf);
		moof_offset = vump4_be32(buf + 4);
		p = buf + 8;
	}
	p += traf_len + 1;
	trun_number = fflmp4_read_tfra_number(&p, trun_len);
	sample_number = fflmp4_read_tfra_number(&p, sample_len);
	out->time = time;
	out->moof_offset = moof_offset;
	out->trun_number = trun_number;
	out->sample_number = sample_number;
	return ret;
}

/* read up to as many tfra entries of a track as `read` has room for, spread over the whole table */
int fflmp4_load_random_access(VuMp4Context *ctx, void *io, const FflMp4FileInfo *info, uint32_t track_index,
			      FflMp4ReadBuffer *read)
{
	Ff4BufStream *stream = NULL;
	uint8_t *buf = NULL;
	FflMp4RandomAccessTable *table = NULL;
	FflMp4RandomAccess *dst;
	FflMp4TfraNode *tfra;
	FflMp4TfraNode *node;
	FflMp4Track *track = NULL;
	uint64_t total;
	uint64_t avail;
	uint32_t entry_size = 0;
	uint32_t last;
	uint32_t i;
	uint32_t acc;
	uint32_t pick;
	int ret = VUMP4_OK;

	if (ctx == NULL || io == NULL || info == NULL || track_index == 0 || read == NULL)
		return VUMP4_ERR_INVALID_ARG;
	total = read->quota.reserve + read->quota.size;
	if (total <= 0x38) {
		ret = VUMP4_ERR_NO_MEMORY;
	} else if ((stream = vump4_pool_alloc(ctx, 2, sizeof(Ff4BufStream))) == NULL) {
		ret = VUMP4_ERR_NO_MEMORY;
	} else if ((buf = vump4_pool_alloc(ctx, 2, total - 0x38)) == NULL) {
		ret = VUMP4_ERR_NO_MEMORY;
	} else if (read->quota.reserve < 0x30) {
		read->random_access.count = 0;
		read->random_access.entries = NULL;
	} else if ((table = vump4_pool_alloc(ctx, 2, sizeof(FflMp4RandomAccessTable))) == NULL) {
		ret = VUMP4_ERR_NO_MEMORY;
	} else {
		avail = read->quota.reserve - 0x18;
		tfra = info->mfra.head;
		if (tfra == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			ret = fflmp4_get_track(info->moov.trak_head, track_index, &track);
			if (ret == VUMP4_OK && track == NULL)
				ret = VUMP4_ERR_INTERNAL;
			if (ret == VUMP4_OK)
				ret = fflmp4_find_tfra(info->mfra.head, track->track_id, &tfra);
			if (ret == VUMP4_OK)
				ret = ff4_stream_open(ctx, io, tfra->entries.offset, buf, total - 0x38, stream);
			if (ret == VUMP4_OK) {
				table->count = (uint32_t)avail / sizeof(FflMp4RandomAccess);
				if (tfra->entry_count < table->count)
					table->count = tfra->entry_count;
				if (table->count != 0) {
					dst = vump4_pool_alloc(ctx, 2, sizeof(FflMp4RandomAccess) * table->count);
					table->entries = dst;
					if (dst == NULL)
						ret = VUMP4_ERR_NO_MEMORY;
					else
						ret = fflmp4_calc_tfra_entry_size(tfra->version_flags, tfra->length_sizes,
										  &entry_size);
					if (ret == VUMP4_OK) {
						last = 0;
						acc = 0;
						for (i = 0; i < tfra->entry_count; i++) {
							acc += table->count;
							pick = acc / tfra->entry_count;
							if (pick == last) {
								ret = ff4_stream_seek(ctx, stream, entry_size, 1);
							} else {
								last = pick;
								ret = fflmp4_read_tfra_entry(ctx, stream, tfra, entry_size,
											     dst);
								dst++;
							}
							if (ret != VUMP4_OK)
								break;
						}
					}
				}
				if (ret == VUMP4_OK) {
					read->random_access.count = table->count;
					read->random_access.entries = table->entries;
					table->entries = NULL;
				}
			}
		}
	}
	vump4_pool_free(ctx, stream);
	vump4_pool_free(ctx, buf);
	if (table != NULL)
		vump4_pool_free(ctx, table->entries);
	vump4_pool_free(ctx, table);
	return ret;
}

/* whether the trun after the traf's last run sets its own data offset */
static inline int fflmp4_next_run_has_offset(VuMp4Context *ctx, void *io, const FflMp4FragTraf *traf,
					     int *out_has_offset)
{
	VuMp4BoxHeader hdr;
	uint64_t pos;
	uint32_t flags = 0;
	int has_offset = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || io == NULL || traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (traf->runs_tail == NULL)
		return VUMP4_ERR_INTERNAL;
	for (pos = traf->runs_tail->end; pos + 8 < traf->end; pos += hdr.box_size) {
		ret = vump4_parse_box_io(ctx, io, pos, traf->end - pos, &hdr);
		if (ret != VUMP4_OK)
			return ret;
		if (hdr.type == FOURCC_TRUN) {
			ret = vump4_io_seek(ctx, io, hdr.payload_offset, 0);
			if (ret != VUMP4_OK)
				return ret;
			ret = vump4_io_read_be32(ctx, io, &flags);
			if (ret != VUMP4_OK)
				return ret;
			if (flags & FFLMP4_TRUN_DATA_OFFSET)
				has_offset = 1;
			break;
		}
	}
	*out_has_offset = has_offset;
	return ret;
}

/* the end of the data the traf's runs cover */
static inline int fflmp4_update_data_end(VuMp4Context *ctx, FflMp4FragTraf *traf)
{
	FflMp4FragRun *run;
	uint64_t end;

	if (ctx == NULL || traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	end = traf->data_end;
	for (run = traf->runs_head; run != NULL; run = run->next) {
		if (end < run->end_data)
			end = run->end_data;
	}
	traf->data_end = end;
	return VUMP4_OK;
}

/*
 * Read the truns of a traf until the run holding the wanted sample is in memory: the sample a
 * random access entry names, or the sample at `time`.
 */
int fflmp4_scan_traf(VuMp4Context *ctx, void *io, int skip_offset_runs, uint64_t moof_offset, uint32_t track_index,
		     const FflMp4RandomAccess *entry, uint64_t time, FflMp4ReadQuota *read, FflMp4FragTraf *traf)
{
	VuMp4BoxHeader hdr;
	FflMp4FragRun *tail;
	FflMp4FragRun *head;
	uint32_t sample;
	int has_offset = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || io == NULL || read == NULL || traf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	tail = traf->runs_tail;
	while (traf->pos + 8 < traf->end) {
		if (tail == NULL || tail->end <= tail->pos) {
			ret = vump4_parse_box_io(ctx, io, traf->pos, traf->end - traf->pos, &hdr);
			if (ret != VUMP4_OK)
				return ret;
			if (hdr.type != FOURCC_TRUN) {
				tail = traf->runs_tail;
				traf->pos += hdr.box_size;
				continue;
			}
			ret = fflmp4_read_next_run(ctx, io, &hdr, read, traf);
			if (ret != VUMP4_OK)
				return ret;
			if (skip_offset_runs) {
				ret = fflmp4_next_run_has_offset(ctx, io, traf, &has_offset);
				if (ret != VUMP4_OK)
					return ret;
				if (has_offset) {
					tail = traf->runs_tail;
					if (tail == NULL)
						return VUMP4_ERR_INTERNAL;
					tail->pos = tail->end;
					traf->pos = tail->end;
					continue;
				}
			}
		}
		ret = fflmp4_load_run_entries(ctx, io, traf);
		if (ret != VUMP4_OK)
			return ret;
		tail = traf->runs_tail;
		head = traf->runs_head;
		if (tail->end <= tail->pos)
			traf->pos = tail->pos;
		if (head != NULL && traf->track_index == track_index) {
			if (entry != NULL) {
				if (moof_offset == entry->moof_offset && tail->index == entry->trun_number) {
					sample = entry->sample_number;
					if (tail->first <= sample && tail->end_sample > sample)
						break;
				}
			} else if (head->first_time <= time && tail->end_time > time) {
				break;
			}
		}
	}
	if (tail != NULL) {
		ret = fflmp4_update_data_end(ctx, traf);
		if (ret == VUMP4_OK && traf->time_end < tail->end_time)
			traf->time_end = tail->end_time;
	}
	if (ret == VUMP4_OK && traf->pos + 8 >= traf->end)
		traf->pos = traf->end;
	return ret;
}

/*
 * The fragment sample at `time` (or just before it when `inclusive` is 0); with `with_chunk`,
 * also what is left of its run from it on.
 */
int fflmp4_get_frag_sample(FflMp4File *file, uint32_t track_index, uint64_t time, int inclusive, int with_chunk,
			   uint64_t *out_time, FflMp4SampleInfo *out)
{
	FflMp4TrackReader *reader = NULL;
	FflMp4ReadBuffer *read;
	FflMp4FragTraf *traf;
	FflMp4FragRun *run = NULL;
	FflMp4FragSample sample;
	FflMp4FragSample next;
	uint64_t data_offset = 0;
	uint64_t start;
	uint64_t t;
	uint64_t data;
	uint64_t rest_size = 0;
	uint64_t rest_duration = 0;
	uint64_t prev;
	uint32_t number;
	uint32_t s;
	uint32_t rest_count;
	int ret;

	if (file == NULL || track_index == 0 || out_time == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (inclusive == 0) {
		if (time == 0)
			return VUMP4_ERR_INVALID_ARG;
		time--;
	}
	ret = fflmp4_find_reader(file->readers.head, track_index, &reader);
	if (ret != VUMP4_OK)
		return ret;
	if (reader == NULL)
		return VUMP4_ERR_NOT_FOUND;
	read = reader->read;
	if (read == NULL)
		return VUMP4_ERR_INTERNAL;
	traf = read->traf;
	if (traf == NULL || traf->runs_head == NULL || traf->runs_tail == NULL ||
	    time < traf->runs_head->first_time || time >= traf->runs_tail->end_time) {
		ret = fflmp4_seek_frag(file, track_index, time);
		if (ret != VUMP4_OK)
			return ret;
		read->run = NULL;
		read->run_sample = 0;
		read->run_data = 0;
		read->run_time = 0;
	}
	run = read->traf->runs_head;
	if (read->run != NULL && read->run->first_time <= time)
		run = read->run;
	if (read->run == NULL || read->run_time > time || read->run->end_time <= time || read->run_sample == 0) {
		ret = fflmp4_find_run(run, time, &run);
		if (ret != VUMP4_OK)
			return ret;
		number = run->first;
		data = run->first_data;
		t = run->first_time;
	} else {
		number = read->run_sample;
		data = read->run_data;
		t = read->run_time;
	}
	vump4_memset(file->ctx, &sample, 0, sizeof(sample));
	for (; number < run->end_sample; number++) {
		ret = fflmp4_get_run_sample(read->traf, run, number, &sample);
		if (ret != VUMP4_OK)
			return ret;
		if (t <= time && time < t + sample.duration) {
			data_offset = data;
			break;
		}
		t += sample.duration;
		data += sample.size;
	}
	if (number >= run->end_sample)
		return VUMP4_ERR_NOT_FOUND;
	start = t;
	rest_count = 0;
	if (with_chunk) {
		traf = read->traf;
		if (traf == NULL || traf->runs_head == NULL || traf->runs_tail == NULL)
			return VUMP4_ERR_INTERNAL;
		vump4_memset(file->ctx, &next, 0, sizeof(next));
		for (s = number; s <= run->sample_count; s++) {
			traf = read->traf;
			if (t < traf->runs_head->first_time || t >= traf->runs_tail->end_time) {
				prev = run->offset;
				ret = fflmp4_seek_frag(file, track_index, run->end_time);
				if (ret != VUMP4_OK)
					return ret;
				run = read->traf->runs_head;
				ret = fflmp4_find_run(run, t, &run);
				if (ret != VUMP4_OK)
					return ret;
				if (run == NULL)
					return VUMP4_ERR_NOT_FOUND;
				if (run->offset != prev)
					return VUMP4_ERR_FORMAT;
			}
			ret = fflmp4_get_run_sample(read->traf, run, s, &next);
			if (ret != VUMP4_OK)
				return ret;
			data += next.size;
			t += next.duration;
			rest_count++;
			number++;
			rest_size += next.size;
			rest_duration += next.duration;
		}
	}
	read->run = run;
	read->run_sample = number;
	read->run_data = data;
	read->run_time = t;
	out->offset = data_offset;
	out->size = sample.size;
	out->duration = sample.duration;
	out->sync = sample.sync;
	out->composition_offset = sample.composition_offset;
	out->signed_composition = 0;
	out->sample_desc_index = sample.sample_desc_index;
	out->chunk_rest_size = rest_size;
	out->chunk_rest_duration = rest_duration;
	out->chunk_rest_count = rest_count;
	*out_time = start;
	return VUMP4_OK;
}

/* the end of a fragmented track: walk its samples from the last random access point */
int fflmp4_find_frag_end(FflMp4File *file, uint32_t track_index, uint64_t time, uint64_t *out_end)
{
	FflMp4TrackReader *reader = NULL;
	FflMp4ReadBuffer *read;
	FflMp4SampleInfo info;
	uint64_t start = 0;
	uint64_t t;
	int ret;

	if (file == NULL || track_index == 0 || out_end == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, NULL);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_find_reader(file->readers.head, track_index, &reader);
	if (ret != VUMP4_OK)
		return ret;
	if (reader == NULL)
		return VUMP4_ERR_NOT_FOUND;
	read = reader->read;
	if (read == NULL)
		return VUMP4_ERR_INTERNAL;
	if (file->info.mfra.head != NULL && read->random_access.entries == NULL) {
		ret = fflmp4_load_random_access(file->ctx, file->io, &file->info, track_index, read);
		if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
			return ret;
		if (ret == VUMP4_OK) {
			ret = fflmp4_sort_random_access(file->ctx, &reader->read->random_access);
			if (ret != VUMP4_OK)
				return ret;
		}
	}
	if (reader->read->random_access.count != 0)
		time = reader->read->random_access.entries[reader->read->random_access.count - 1].time;
	for (t = time;; t = start + info.duration) {
		ret = fflmp4_get_frag_sample(file, track_index, t, 1, 0, &start, &info);
		if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
			break;
		if (ret == VUMP4_ERR_NOT_FOUND) {
			if (reader->read->random_access.count != 0 && t == time) {
				ret = VUMP4_ERR_FORMAT;
			} else {
				ret = VUMP4_OK;
				*out_end = t;
			}
			break;
		}
	}
	return ret;
}

/* the end of the data of the traf before the one being read, for a tfhd without a base data offset */
static inline int fflmp4_prev_traf_data_end(VuMp4Context *ctx, void *io, const FflMp4FileInfo *info,
					    const FflMp4TrackReader *reader, const FflMp4FragMoof *moof,
					    const FflMp4FragTraf *prev, uint64_t *out_end)
{
	FflMp4ReadQuota quota;
	FflMp4FragTraf copy;
	uint64_t end;
	int ret;

	if (ctx == NULL || io == NULL || info == NULL || reader == NULL || moof == NULL || prev == NULL ||
	    out_end == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (reader->read == NULL)
		return VUMP4_ERR_INTERNAL;
	vump4_memset(ctx, &quota, 0, sizeof(quota));
	quota.size = reader->read->quota.size;
	ret = fflmp4_copy_traf(ctx, prev, &quota, &copy);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_scan_traf(ctx, io, 0, moof->offset, 0, NULL, 0, &quota, &copy);
	if (ret != VUMP4_OK)
		return ret;
	end = copy.data_end;
	ret = fflmp4_drop_runs(ctx, 1, &quota, &copy);
	if (ret != VUMP4_OK)
		return ret;
	*out_end = end;
	return ret;
}

/* give back the runs a scan read into a temporary quota */
static inline void fflmp4_release_scan(VuMp4Context *ctx, FflMp4ReadQuota *quota, FflMp4ReadQuota *temp,
				       FflMp4FragTraf *traf)
{
	if (quota != NULL && traf != NULL && quota == temp)
		fflmp4_drop_runs(ctx, 1, quota, traf);
}

/*
 * Read the trafs of a moof up to the one of `track_index` that holds the sample at `time` (or the
 * sample a random access entry names, whose time then corrects the traf's times).
 */
int fflmp4_read_moof(FflMp4File *file, uint32_t track_index, const FflMp4RandomAccess *entry, uint64_t time,
		     FflMp4FragMoof *moof)
{
	FflMp4TrackReader *reader = NULL;
	FflMp4TrackReader *owner = NULL;
	FflMp4TrackReader *readers;
	FflMp4FragTraf *traf;
	FflMp4FragTraf *prev;
	FflMp4FragTraf *next;
	FflMp4FragTraf *scan;
	FflMp4FragTraf copy;
	FflMp4ReadQuota quota;
	FflMp4ReadQuota *scan_quota;
	FflMp4FragRun *run;
	FflMp4FragSample sample;
	VuMp4BoxHeader hdr;
	uint64_t pos;
	uint64_t data_end = 0;
	uint64_t saved_pos = 0;
	uint64_t span_end = 0;
	uint64_t t;
	uint64_t delta;
	uint32_t index = 1;
	uint32_t number;
	int skip;
	int ret;

	if (file == NULL || track_index == 0 || moof == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_find_reader(file->readers.head, track_index, &reader);
	readers = file->readers.head;
	if (ret != VUMP4_OK)
		return ret;
	if (reader == NULL)
		return VUMP4_ERR_NOT_FOUND;
	traf = moof->trafs;
	if (traf == NULL || file->frag == NULL)
		return VUMP4_ERR_INTERNAL;
	moof->pos = 0;
	prev = traf;
	pos = moof->first_child;
	while (pos + 8 < moof->end) {
		if (traf == NULL) {
			ret = VUMP4_ERR_INTERNAL;
			break;
		}
		if (traf->offset == 0) {
			ret = vump4_parse_box_io(file->ctx, file->io, pos, moof->end - pos, &hdr);
			if (ret != VUMP4_OK)
				break;
			if (hdr.type != FOURCC_TRAF) {
				pos += hdr.box_size;
				continue;
			}
			if (moof->traf_count < index) {
				ret = VUMP4_ERR_FORMAT;
				break;
			}
			vump4_memset(file->ctx, traf, 0, sizeof(*traf));
			traf->index = index;
			traf->offset = hdr.box_offset;
			traf->end = hdr.box_offset + hdr.box_size;
			traf->pos = hdr.payload_offset;
			traf->first_child = hdr.payload_offset;
			ret = fflmp4_read_traf_header(file->ctx, file->io, &file->info.moov, traf);
			if (ret != VUMP4_OK)
				break;
			if ((traf->tfhd_flags & FFLMP4_TFHD_BASE_DATA_OFFSET) == 0) {
				if (traf->index == 1) {
					traf->base_data_offset = moof->offset;
				} else {
					ret = fflmp4_prev_traf_data_end(file->ctx, file->io, &file->info, reader, moof, prev,
									&data_end);
					if (ret != VUMP4_OK)
						break;
					traf->base_data_offset = data_end;
				}
				traf->tfhd_flags |= FFLMP4_TFHD_BASE_DATA_OFFSET;
			}
			if (moof->offset == file->frag->first_moof) {
				owner = NULL;
				ret = fflmp4_find_reader(readers, traf->track_index, &owner);
				if (ret != VUMP4_OK)
					break;
				if (owner != NULL) {
					traf->base_time = owner->stts.range.table.duration;
					traf->time_end = owner->stts.range.table.duration;
				} else {
					traf->base_time = 0;
					traf->time_end = 0;
				}
			} else {
				ret = fflmp4_get_frag_span(file->frag->moofs, traf->track_index, NULL, NULL, NULL, &span_end);
				if (ret != VUMP4_OK)
					break;
				traf->base_time = span_end;
				traf->time_end = span_end;
			}
		}
		next = traf + 1;
		if (traf->track_index != track_index && next != NULL && next->offset != 0) {
			prev = traf;
			traf = next;
			index++;
			continue;
		}
		if (traf->track_index == track_index) {
			run = traf->runs_tail;
			if (run != NULL && run->pos < traf->pos) {
				owner = NULL;
				ret = fflmp4_find_reader(readers, track_index, &owner);
				if (ret != VUMP4_OK)
					break;
				if (owner == NULL || owner->read == NULL) {
					ret = VUMP4_ERR_INTERNAL;
					break;
				}
				ret = fflmp4_drop_runs(file->ctx, 1, &owner->read->quota, owner->read->traf);
				if (ret != VUMP4_OK)
					break;
			}
		}
		if (traf->pos >= traf->end) {
			pos = traf->end;
		} else {
			if (traf->runs_head == NULL)
				traf->pos = traf->first_child;
			owner = NULL;
			ret = fflmp4_find_reader(readers, traf->track_index, &owner);
			if (ret != VUMP4_OK)
				break;
			vump4_memset(file->ctx, &quota, 0, sizeof(quota));
			quota.size = reader->read->quota.size;
			skip = 0;
			if (owner == NULL) {
				scan_quota = &quota;
				scan = traf;
				skip = 1;
			} else if (traf->track_index == track_index) {
				if (owner->read == NULL) {
					ret = VUMP4_ERR_INTERNAL;
					break;
				}
				if (owner->read->traf != NULL && owner->read->traf != traf) {
					ret = fflmp4_drop_runs(file->ctx, 1, &owner->read->quota, owner->read->traf);
					if (ret != VUMP4_OK)
						break;
				}
				scan_quota = &owner->read->quota;
				scan = traf;
			} else if (owner->read->traf != NULL) {
				scan_quota = &quota;
				scan = &copy;
				ret = fflmp4_copy_traf(file->ctx, traf, &quota, &copy);
				if (ret != VUMP4_OK) {
					fflmp4_release_scan(file->ctx, scan_quota, &quota, scan);
					break;
				}
			} else if (owner->read == NULL) {
				ret = VUMP4_ERR_INTERNAL;
				break;
			} else {
				scan_quota = &quota;
				scan = traf;
			}
			ret = fflmp4_scan_traf(file->ctx, file->io, skip, moof->offset, track_index, entry, time, scan_quota,
					       scan);
			if (ret != VUMP4_OK) {
				fflmp4_release_scan(file->ctx, scan_quota, &quota, scan);
				break;
			}
			if (scan->end <= scan->pos)
				pos = scan->end;
			if (scan_quota == &quota) {
				if (traf->offset == scan->offset) {
					traf->pos = scan->pos;
					traf->data_end = scan->data_end;
					traf->base_time = scan->base_time;
					traf->time_end = scan->time_end;
				}
				if (skip)
					saved_pos = traf->pos;
				ret = fflmp4_drop_runs(file->ctx, 1, scan_quota, scan);
				if (ret != VUMP4_OK) {
					fflmp4_release_scan(file->ctx, scan_quota, &quota, scan);
					break;
				}
				if (skip)
					traf->pos = saved_pos;
			}
		}
		if (traf->track_index == track_index) {
			if (entry != NULL && moof->offset == entry->moof_offset) {
				run = traf->runs_tail;
				if (run != NULL && run->index == entry->trun_number && run->first <= entry->sample_number &&
				    run->end_sample > entry->sample_number) {
					t = run->first_time;
					for (number = run->first; number < entry->sample_number; number++) {
						ret = fflmp4_get_run_sample(traf, run, number, &sample);
						if (ret != VUMP4_OK)
							break;
						t += sample.duration;
					}
					if (ret == VUMP4_OK) {
						if (entry->time >= t) {
							delta = entry->time - t;
							traf->base_time += delta;
							traf->time_end += delta;
							for (run = traf->runs_head; run != NULL; run = run->next) {
								run->first_time += delta;
								run->end_time += delta;
							}
						} else {
							ret = VUMP4_ERR_FORMAT;
						}
					}
					if (ret != VUMP4_OK)
						break;
					entry = NULL;
				}
			}
			if (traf->runs_head != NULL && traf->runs_head->first_time <= time &&
			    traf->runs_tail->end_time > time)
				break;
		}
		if (traf->end <= pos) {
			prev = traf;
			traf = next;
			index++;
		}
	}
	if (ret != VUMP4_OK)
		return ret;
	if (pos + 8 >= moof->end)
		moof->pos = moof->end;
	if (entry != NULL)
		ret = VUMP4_ERR_FORMAT;
	return ret;
}

/* forget both moofs */
static inline int fflmp4_reset_moofs(FflMp4File *file, FflMp4FragState *frag)
{
	int ret;

	ret = fflmp4_clear_moof(file->ctx, file->readers.head, &frag->moofs[0]);
	if (ret != VUMP4_OK)
		return ret;
	return fflmp4_clear_moof(file->ctx, file->readers.head, &frag->moofs[1]);
}

/* bring the moof that holds the track's sample at `time` into the fragment state */
int fflmp4_seek_frag(FflMp4File *file, uint32_t track_index, uint64_t time)
{
	FflMp4TrackReader *reader = NULL;
	FflMp4TrackReader *owner;
	FflMp4FragState *frag;
	FflMp4FragMoof *moof;
	FflMp4FragMoof *next;
	FflMp4FragTraf *traf = NULL;
	FflMp4FragTraf *other_traf = NULL;
	FflMp4FragTraf *found = NULL;
	FflMp4FragRun *run;
	FflMp4RandomAccess *entry = NULL;
	VuMp4BoxHeader hdr;
	uint64_t size = 0;
	uint64_t pos = 0;
	uint32_t cur = 0;
	uint32_t other = 0;
	int moof_ret;
	int ret;

	if (file == NULL || track_index == 0)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_find_reader(file->readers.head, track_index, &reader);
	if (ret != VUMP4_OK)
		return ret;
	if (reader == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (reader->read == NULL)
		return VUMP4_ERR_INTERNAL;
	if (file->info.moof_head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	frag = file->frag;
	if (frag->first_moof == 0) {
		frag->first_moof = file->info.moof_head->box.offset;
		if (frag->file_size == 0) {
			ret = ff4_io_getsize(file->ctx, file->io, &size);
			if (ret != VUMP4_OK)
				return ret;
			frag->file_size = size;
		}
	}
	ret = fflmp4_order_moofs(frag->moofs, &cur, &other);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_get_traf(&frag->moofs[cur], track_index, &traf);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_get_traf(&frag->moofs[other], track_index, &other_traf);
	if (ret != VUMP4_OK)
		return ret;
	if (other_traf == NULL) {
		other_traf = traf;
		other = cur;
	}
	if (file->info.mfra.head != NULL && reader->read->random_access.entries == NULL) {
		ret = fflmp4_load_random_access(file->ctx, file->io, &file->info, track_index, reader->read);
		if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
			return ret;
		if (ret == VUMP4_OK && reader->read->random_access.count != 0) {
			ret = fflmp4_sort_random_access(file->ctx, &reader->read->random_access);
			if (ret != VUMP4_OK)
				return ret;
		}
	}
	ret = fflmp4_search_random_access(&reader->read->random_access, 0, time, &entry);
	if (ret != VUMP4_OK)
		return ret;
	if (traf != NULL && traf->base_time == 0 && entry != NULL && frag->moofs[cur].offset == entry->moof_offset) {
		other_traf = traf;
		other = cur;
	} else if (traf == NULL || traf->base_time == 0 || time < traf->base_time) {
		ret = fflmp4_reset_moofs(file, frag);
		if (ret != VUMP4_OK)
			return ret;
		pos = frag->first_moof;
		cur = 0;
		other = 0;
	} else if (other_traf->time_end <= time) {
		pos = frag->moofs[other].offset;
	} else {
		if (time < other_traf->base_time) {
			other = cur;
			other_traf = traf;
		}
		run = other_traf->runs_tail;
		if (run == NULL || time < run->end_time) {
			owner = NULL;
			ret = fflmp4_find_reader(file->readers.head, other_traf->track_index, &owner);
			if (ret != VUMP4_OK)
				return ret;
			if (owner != NULL) {
				ret = fflmp4_drop_runs(file->ctx, 1, &owner->read->quota, other_traf);
				if (ret != VUMP4_OK)
					return ret;
			}
		}
	}
	if (entry != NULL) {
		ret = fflmp4_get_traf(&frag->moofs[other], track_index, &other_traf);
		if (ret != VUMP4_OK)
			return ret;
		if (other_traf != NULL && other_traf->time_end >= entry->time) {
			entry = NULL;
		} else if (frag->moofs[0].offset == entry->moof_offset || frag->moofs[1].offset == entry->moof_offset) {
			other = frag->moofs[0].offset != entry->moof_offset;
		} else {
			ret = fflmp4_reset_moofs(file, frag);
			if (ret != VUMP4_OK)
				return ret;
			pos = entry->moof_offset;
			cur = 0;
			other = 0;
		}
	}
	while (frag->file_size > pos + 8) {
		moof = &frag->moofs[other];
		if (moof->offset == 0) {
			ret = vump4_parse_box_io(file->ctx, file->io, pos, frag->file_size - pos, &hdr);
			if (ret != VUMP4_OK)
				return ret;
			if (hdr.type != FOURCC_MOOF) {
				pos += hdr.box_size;
				continue;
			}
			moof->offset = hdr.box_offset;
			moof->end = hdr.box_offset + hdr.box_size;
			moof->first_child = hdr.payload_offset;
		}
		moof_ret = fflmp4_read_moof(file, track_index, entry, time, moof);
		entry = NULL;
		if (moof_ret == VUMP4_OK && moof->end <= moof->pos &&
		    frag->moofs[(other + 1) & 1].offset < frag->moofs[other].offset) {
			ret = fflmp4_init_moof_trafs(file, other);
			if (ret != VUMP4_OK)
				return ret;
		}
		ret = fflmp4_get_traf(moof, track_index, &found);
		if (ret != VUMP4_OK)
			return ret;
		if (found != NULL)
			reader->read->traf = found;
		if (moof_ret != VUMP4_OK)
			return moof_ret;
		if (found == NULL)
			return VUMP4_ERR_NOT_FOUND;
		if (found->runs_head != NULL && found->runs_tail != NULL && found->runs_head->first_time <= time &&
		    found->runs_tail->end_time > time)
			break;
		other = (other + 1) & 1;
		next = &frag->moofs[other];
		if (moof->end != next->offset) {
			pos = moof->end;
			ret = fflmp4_clear_moof(file->ctx, file->readers.head, next);
			if (ret != VUMP4_OK)
				return ret;
		}
	}
	if (entry != NULL)
		return VUMP4_ERR_FORMAT;
	traf = reader->read->traf;
	if (traf == NULL || traf->runs_head == NULL || traf->runs_head->first_time > time ||
	    traf->runs_tail->end_time <= time)
		return VUMP4_ERR_NOT_FOUND;
	return VUMP4_OK;
}
