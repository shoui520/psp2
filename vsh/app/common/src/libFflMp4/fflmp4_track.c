/*
 * SceLibFflMp4: the per-track sample readers.
 */

#include "fflmp4_internal.h"

int fflmp4_free_table_buffers(VuMp4Context *ctx, int free_reader, FflMp4TrackReader *reader)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (reader == NULL)
		return ret;

	if (reader->stts.range.table.buf != NULL) {
		vump4_pool_free(ctx, reader->stts.range.table.buf);
		reader->stts.range.table.buf = NULL;
	}
	if (reader->ctts.table.buf != NULL) {
		vump4_pool_free(ctx, reader->ctts.table.buf);
		reader->ctts.table.buf = NULL;
	}
	if (reader->stsz.buf != NULL) {
		vump4_pool_free(ctx, reader->stsz.buf);
		reader->stsz.buf = NULL;
	}
	if (reader->stsc.table.buf != NULL) {
		vump4_pool_free(ctx, reader->stsc.table.buf);
		reader->stsc.table.buf = NULL;
	}
	if (reader->stco.buf != NULL) {
		vump4_pool_free(ctx, reader->stco.buf);
		reader->stco.buf = NULL;
	}
	if (reader->stss.table.buf != NULL) {
		vump4_pool_free(ctx, reader->stss.table.buf);
		reader->stss.table.buf = NULL;
	}

	if (free_reader) {
		vump4_pool_free(ctx, reader);
	} else {
		fflmp4_stts_cache_reset(reader);
		fflmp4_ctts_cache_reset(reader);
		fflmp4_stsz_cache_reset(reader);
		fflmp4_stsc_cache_reset(reader);
		fflmp4_stco_cache_reset(reader);
		fflmp4_stss_cache_reset(reader);
		reader->ready = 0;
	}
	return ret;
}

static const FflMp4TablePlan fflmp4_table_plans[6] = {
	{ 1, 8, sizeof(FflMp4SttsEntry), 0, 0, fflmp4_decode_stts },
	{ 1, 8, sizeof(FflMp4CttsEntry), 0, 0, fflmp4_decode_ctts },
	{ 1, 4, sizeof(uint32_t), 0, 0, fflmp4_decode_stsz },
	{ 1, 12, sizeof(FflMp4StscEntry), 0, 0, fflmp4_decode_stsc },
	{ 1, 4, sizeof(uint64_t), 0, 0, fflmp4_decode_stco },
	{ 1, 4, sizeof(uint32_t), 0, 0, fflmp4_decode_stss },
};

int fflmp4_find_reader(FflMp4TrackReader *head, uint32_t track_index, FflMp4TrackReader **out_reader)
{
	int ret = VUMP4_OK;

	if (track_index == 0 || out_reader == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (head->track_index == track_index)
			break;
	}
	*out_reader = head;
	return ret;
}

static inline void fflmp4_free_reader_list(FflMp4File *file, int all, FflMp4ReaderList *list)
{
	FflMp4TrackReader *reader;
	FflMp4TrackReader *next;

	if (list == NULL)
		return;
	for (reader = list->head; reader != NULL; reader = next) {
		next = reader->next;
		fflmp4_free_read_buffer(file->ctx, all, reader);
		fflmp4_free_table_buffers(file->ctx, all, reader);
	}
	if (all) {
		list->head = NULL;
		list->tail = NULL;
	}
}

static inline void fflmp4_free_times_list(FflMp4File *file, FflMp4TimesList *list)
{
	FflMp4TrackTimes *times;
	FflMp4TrackTimes *next;

	for (times = list->head; times != NULL; times = next) {
		next = times->next;
		vump4_pool_free(file->ctx, times);
	}
	list->head = NULL;
	list->tail = NULL;
}

/* free the readers' buffers; with `all`, the readers, the fragment state and the times too */
int fflmp4_free_readers(int all, FflMp4File *file)
{
	int ret = VUMP4_OK;

	if (file == NULL)
		return VUMP4_ERR_INVALID_ARG;

	fflmp4_free_reader_list(file, all, &file->readers);
	if (all && file->frag != NULL) {
		ret = fflmp4_free_frag_state(file->ctx, &file->frag);
		if (ret != VUMP4_OK)
			return ret;
	}
	if (&file->times.list != NULL && all) {
		fflmp4_free_times_list(file, &file->times.list);
		file->times.duration = 0;
	}
	return ret;
}

/* share `size` bytes between the six table caches of a reader */
int fflmp4_plan_tables(VuMp4Context *ctx, const FflMp4FragState *frag, const FflMp4TrackBoxes *boxes,
		       uint64_t size, FflMp4TrackReader *reader)
{
	FflMp4TablePlan plans[6];
	FflMp4TablePlan init[6];
	FflMp4TableCache *caches[6];
	uint32_t counts[6];
	uint64_t offsets[6];
	uint64_t reserve = 0;
	uint64_t remain;
	uint64_t total;
	uint32_t per;
	uint32_t least;
	uint32_t best = 0;
	uint32_t round;
	uint32_t i;
	int ret = VUMP4_OK;

	if (ctx == NULL || boxes == NULL || reader == NULL)
		return VUMP4_ERR_INVALID_ARG;

	memcpy(init, fflmp4_table_plans, sizeof(init));
	init[0].entry_count = boxes->stts_count;
	init[1].entry_count = boxes->ctts_count;
	init[2].entry_count = boxes->sample_count;
	init[3].entry_count = boxes->stsc_count;
	init[4].entry_count = boxes->chunk_count;
	init[5].entry_count = boxes->stss_count;
	if (boxes->stsz_type == FFLMP4_BOX_STSZ) {
		if (boxes->sample_size != 0)
			init[2].entry_count = 0;
	} else {
		init[2].raw_size = boxes->field_size >> 3;
		init[2].decode = fflmp4_decode_stz2;
	}
	if (boxes->stco_type == FFLMP4_BOX_CO64) {
		init[4].raw_size = 8;
		init[4].decode = fflmp4_decode_co64;
	}
	vump4_memcpy(ctx, plans, sizeof(plans), init, sizeof(init));

	if (ret == VUMP4_OK) {
		if (frag != NULL) {
			reserve = size * frag->cache_percent / 100;
			size -= reserve;
		}
		if (size < 0x30) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			remain = size - 0x30;
			for (round = 0; round < 6; round++) {
				total = 0;
				least = 0xFFFFFFFFu;
				for (i = 0; i < 6; i++) {
					if (plans[i].pending) {
						if (plans[i].entry_count != 0) {
							if (plans[i].entry_count < least) {
								least = plans[i].entry_count;
								best = i;
							}
							total += plans[i].entry_size;
						} else {
							plans[i].pending = 0;
						}
					}
				}
				if (total == 0)
					break;
				per = (uint32_t)(remain / total);
				if (per < 2) {
					ret = VUMP4_ERR_NO_MEMORY;
					break;
				}
				if (per > plans[best].entry_count)
					per = plans[best].entry_count;
				plans[best].capacity = per;
				plans[best].pending = 0;
				remain -= per * plans[best].entry_size;
			}
		}
	}
	if (ret != VUMP4_OK)
		return ret;

	if (boxes->stsz_type == FFLMP4_BOX_STZ2 && plans[2].capacity > 2 && (plans[2].capacity & 1))
		plans[2].capacity--;

	counts[0] = boxes->stts_count;
	counts[1] = boxes->ctts_count;
	counts[2] = boxes->sample_count;
	counts[3] = boxes->stsc_count;
	counts[4] = boxes->chunk_count;
	counts[5] = boxes->stss_count;
	offsets[0] = boxes->stts.offset;
	offsets[1] = boxes->ctts.offset;
	offsets[2] = boxes->stsz.offset;
	offsets[3] = boxes->stsc.offset;
	offsets[4] = boxes->stco.offset;
	offsets[5] = boxes->stss.offset;
	caches[0] = &reader->stts.range.table;
	caches[1] = &reader->ctts.table;
	caches[2] = &reader->stsz;
	caches[3] = &reader->stsc.table;
	caches[4] = &reader->stco;
	caches[5] = &reader->stss.table;
	for (i = 0; i < 6; i++) {
		caches[i]->offset = offsets[i];
		caches[i]->raw_size = plans[i].raw_size;
		caches[i]->entry_size = plans[i].entry_size;
		caches[i]->entry_count = counts[i];
		caches[i]->capacity = plans[i].capacity;
		caches[i]->decode = plans[i].decode;
	}
	if (reader->read != NULL) {
		reader->read->quota.reserve = reserve;
		reader->read->quota.size = size - 24;
		reader->read->quota.used = 0;
	}
	reader->stts.range.table.sample_count = reader->stsz.entry_count;
	reader->ctts.table.sample_count = reader->stsz.entry_count;
	reader->stsc.table.sample_count = reader->stsz.entry_count;
	reader->stsc.table.chunk_count = reader->stco.entry_count;
	return ret;
}

/* share the second pool between the readers again */
int fflmp4_replan_readers(FflMp4File *file)
{
	FflMp4TrackReader *reader;
	FflMp4TrackBoxes *boxes;
	uint32_t count;
	uint64_t per;
	int ret;

	if (file == NULL)
		return VUMP4_ERR_INVALID_ARG;
	boxes = NULL;
	count = 0;
	ret = fflmp4_count_track_boxes(file->info.moov.boxes_head, &count);
	if (ret == VUMP4_OK && count != 0) {
		if (file->frag != NULL)
			count++;
		per = (file->ctx->pool2Limit - file->ctx->pool2Used) / count;
		for (reader = file->readers.head; reader != NULL; reader = reader->next) {
			ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, reader->track_index,
						      &boxes);
			if (ret != VUMP4_OK)
				break;
			if (boxes == NULL) {
				ret = VUMP4_ERR_INTERNAL;
				break;
			}
			ret = fflmp4_plan_tables(file->ctx, file->frag, boxes, per, reader);
			if (ret != VUMP4_OK)
				break;
		}
	}
	return ret;
}

static inline int fflmp4_new_reader(FflMp4File *file, uint32_t track_index)
{
	FflMp4TrackReader *reader;
	FflMp4Track *track = NULL;
	int ret;

	if (file == NULL || track_index == 0)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
	if (ret != VUMP4_OK)
		return ret;
	if (track == NULL)
		return VUMP4_ERR_INTERNAL;
	reader = vump4_pool_alloc(file->ctx, 2, sizeof(FflMp4TrackReader));
	if (reader != NULL) {
		if (file->info.moov.trex_head == NULL ||
		    (reader->read = vump4_pool_alloc(file->ctx, 2, sizeof(FflMp4ReadBuffer))) != NULL) {
			reader->track_index = track_index;
			reader->stts.range.table.duration = track->duration;
			reader->ready = 0;
			if (file->readers.head != NULL)
				file->readers.tail->next = reader;
			else
				file->readers.head = reader;
			file->readers.tail = reader;
			return VUMP4_OK;
		}
	}
	if (reader != NULL) {
		fflmp4_free_read_buffer(file->ctx, 1, reader);
		fflmp4_free_table_buffers(file->ctx, 1, reader);
	}
	return VUMP4_ERR_NO_MEMORY;
}

/* add a reader for track `track_index` */
int fflmp4_add_reader(FflMp4File *file, uint32_t track_index)
{
	FflMp4FragState *frag;
	FflMp4TrackReader *reader;
	int ret;

	if (file == NULL || track_index == 0)
		return VUMP4_ERR_INVALID_ARG;

	if (file->info.moov.trex_head != NULL) {
		if (file->frag == NULL) {
			ret = fflmp4_alloc_frag_state(file->ctx, file->info.moov.trak_head, &file->frag);
			if (ret != VUMP4_OK)
				return ret;
		}
		fflmp4_free_readers(0, file);
		frag = file->frag;
		if (frag->moofs[0].trafs != NULL)
			vump4_memset(file->ctx, frag->moofs[0].trafs, 0,
				     sizeof(FflMp4FragTraf) * frag->moofs[0].traf_count);
		if (frag->moofs[1].trafs != NULL)
			vump4_memset(file->ctx, frag->moofs[1].trafs, 0,
				     sizeof(FflMp4FragTraf) * frag->moofs[1].traf_count);
	}

	ret = VUMP4_OK;
	for (reader = file->readers.head; reader != NULL; reader = reader->next) {
		if (reader->track_index == track_index)
			break;
	}
	if (reader == NULL) {
		fflmp4_free_readers(0, file);
		ret = fflmp4_new_reader(file, track_index);
		if (ret == VUMP4_OK)
			ret = fflmp4_replan_readers(file);
	}
	return ret;
}

/* remove the reader of track `track_index` */
int fflmp4_remove_reader(FflMp4File *file, uint32_t track_index)
{
	FflMp4TrackReader *head;
	FflMp4TrackReader *tail;
	FflMp4TrackReader *prev = NULL;
	FflMp4TrackReader *reader;
	int ret = VUMP4_OK;

	if (file == NULL || track_index == 0)
		return VUMP4_ERR_INVALID_ARG;

	head = file->readers.head;
	tail = file->readers.tail;
	for (reader = head; reader != NULL; reader = reader->next) {
		if (track_index == reader->track_index)
			break;
		prev = reader;
	}
	if (reader != NULL) {
		if (reader == head) {
			head = reader->next;
		} else {
			if (reader == tail)
				tail = prev;
			if (prev == NULL)
				ret = VUMP4_ERR_INTERNAL;
			else
				prev->next = reader->next;
		}
		if (ret == VUMP4_OK) {
			fflmp4_free_read_buffer(file->ctx, 1, reader);
			fflmp4_free_table_buffers(file->ctx, 1, reader);
		}
	}
	if (ret == VUMP4_OK) {
		file->readers.head = head;
		file->readers.tail = tail;
		fflmp4_free_readers(0, file);
		ret = fflmp4_replan_readers(file);
	}
	return ret;
}

/* the reader of track `track_index`, with its table buffers allocated */
int fflmp4_get_reader(FflMp4File *file, uint32_t track_index, FflMp4TrackReader **out_reader)
{
	FflMp4TrackReader *reader;
	FflMp4TableCache *caches[6];
	VuMp4Context *ctx;
	uint8_t *buf;
	uint32_t i = 0;
	int ret;

	if (file == NULL || track_index == 0 || out_reader == NULL)
		return VUMP4_ERR_INVALID_ARG;

	for (reader = file->readers.head; reader != NULL; reader = reader->next) {
		if (reader->track_index == track_index)
			break;
	}
	if (reader == NULL)
		return VUMP4_ERR_NOT_FOUND;

	ret = VUMP4_OK;
	if (!reader->ready) {
		ctx = file->ctx;
		if (ctx == NULL) {
			ret = VUMP4_ERR_INVALID_ARG;
		} else {
			caches[0] = &reader->stts.range.table;
			caches[1] = &reader->ctts.table;
			caches[2] = &reader->stsz;
			caches[3] = &reader->stsc.table;
			caches[4] = &reader->stco;
			caches[5] = &reader->stss.table;
			for (i = 0; i < 6; i++) {
				if (caches[i]->capacity != 0) {
					buf = vump4_pool_alloc(ctx, 2, (uint64_t)caches[i]->capacity *
									   caches[i]->entry_size);
					if (buf == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
						break;
					}
					caches[i]->buf = buf;
				}
			}
			if (ret == VUMP4_OK)
				reader->ready = 1;
		}
		if (ret != VUMP4_OK) {
			fflmp4_free_read_buffer(ctx, 1, reader);
			fflmp4_free_table_buffers(ctx, 1, reader);
		}
	}
	if (ret == VUMP4_OK)
		*out_reader = reader;
	return ret;
}

int fflmp4_find_track_times(FflMp4TrackTimes *head, uint32_t track_index, FflMp4TrackTimes **out_times)
{
	int ret = VUMP4_OK;

	if (track_index == 0 || out_times == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (head->track_index == track_index)
			break;
	}
	*out_times = head;
	return ret;
}

int fflmp4_add_track_times(VuMp4Context *ctx, uint32_t track_index, FflMp4MovieTimes *times)
{
	FflMp4TrackTimes *node;
	int ret = VUMP4_OK;

	if (ctx == NULL || track_index == 0 || times == NULL)
		return VUMP4_ERR_INVALID_ARG;
	node = vump4_pool_alloc(ctx, 1, sizeof(FflMp4TrackTimes));
	if (node == NULL)
		return VUMP4_ERR_NO_MEMORY;
	node->track_index = track_index;
	if (times->list.head == NULL)
		times->list.head = node;
	if (times->list.tail != NULL)
		times->list.tail->next = node;
	times->list.tail = node;
	return ret;
}

/* whether a track's samples are all sync samples */
int fflmp4_is_all_sync(FflMp4File *file, const FflMp4Track *track, int *out_all_sync)
{
	FflMp4UuidChild *mtdt;
	Ff4ZpckHeader zpck;
	int all_sync;
	int ret;

	mtdt = NULL;
	if (file == NULL || track == NULL || out_all_sync == NULL)
		return VUMP4_ERR_INVALID_ARG;

	ret = VUMP4_OK;
	all_sync = track->handler_type != FFLMP4_HANDLER_ODSM;
	if (track->handler_type == FFLMP4_HANDLER_VIDE) {
		ret = fflmp4_get_uuid_child(track->usmt.head, FFLMP4_BOX_MTDT, 1, &mtdt);
		if (mtdt != NULL && ret == VUMP4_OK) {
			ret = fflmp4_read_zpck(file->ctx, file->io, mtdt, &zpck);
			if (ret == VUMP4_OK && zpck.fourcc != 1)
				all_sync = 0;
		}
		if (ret == VUMP4_ERR_NOT_FOUND)
			ret = VUMP4_OK;
		else if (ret != VUMP4_OK)
			return ret;
	}
	*out_all_sync = all_sync;
	return ret;
}

/* free the memory a reader read fragment runs into; with `all`, the read buffer too */
int fflmp4_free_read_buffer(VuMp4Context *ctx, int all, FflMp4TrackReader *reader)
{
	FflMp4ReadBuffer *read;
	FflMp4FragTraf *traf;
	uint64_t run_size;
	int ret = VUMP4_OK;

	if (ctx == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (reader != NULL && (read = reader->read) != NULL) {
		run_size = 0;
		traf = read->traf;
		if (traf != NULL) {
			ret = fflmp4_get_runs_size(traf->runs_head, 1, &run_size);
			if (ret != VUMP4_OK)
				return ret;
			fflmp4_free_runs(ctx, &reader->read->traf->runs_head);
			read = reader->read;
			read->traf->runs_tail = NULL;
			read->traf = NULL;
			if (read->quota.used < run_size)
				read->quota.used = 0;
			else
				read->quota.used -= run_size;
		}
		if (all) {
			if (read->random_access.entries != NULL) {
				vump4_pool_free(ctx, read->random_access.entries);
				reader->read->random_access.entries = NULL;
				read = reader->read;
			}
			vump4_pool_free(ctx, read);
			reader->read = NULL;
		}
	}
	return ret;
}

/* whether a time lies past the samples in the moov, in the fragments */
int fflmp4_is_in_fragments(FflMp4File *file, uint32_t track_index, uint64_t time, int inclusive,
			   int *out_in_fragments)
{
	FflMp4TrackReader *reader;
	int in_fragments;
	int ret;

	if (file == NULL || track_index == 0 || out_in_fragments == NULL)
		return VUMP4_ERR_INVALID_ARG;

	ret = VUMP4_OK;
	in_fragments = 0;
	if (file->info.moov.trex_head != NULL && file->info.moof_head != NULL) {
		reader = NULL;
		ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, NULL);
		if (ret != VUMP4_OK)
			return ret;
		ret = fflmp4_find_reader(file->readers.head, track_index, &reader);
		if (ret != VUMP4_OK)
			return ret;
		if (reader == NULL)
			return VUMP4_ERR_INTERNAL;
		if (!inclusive) {
			if (time == 0)
				return VUMP4_ERR_INVALID_ARG;
			time--;
		}
		in_fragments = reader->stts.range.table.duration <= time;
	}
	*out_in_fragments = in_fragments;
	return ret;
}

/* drop the fragment runs a reader read, unless its tables are in use */
int fflmp4_release_runs(FflMp4File *file, uint32_t track_index)
{
	FflMp4TrackReader *reader;
	int ret;

	if (file == NULL || track_index == 0)
		return VUMP4_ERR_INVALID_ARG;
	reader = NULL;
	ret = fflmp4_find_reader(file->readers.head, track_index, &reader);
	if (ret == VUMP4_OK && reader != NULL && !reader->ready)
		fflmp4_free_read_buffer(file->ctx, 0, reader);
	return ret;
}

/* drop the table buffers of a reader */
int fflmp4_release_tables(FflMp4File *file, uint32_t track_index)
{
	FflMp4TrackReader *reader;
	int ret;

	if (file == NULL || track_index == 0)
		return VUMP4_ERR_INVALID_ARG;
	reader = NULL;
	ret = fflmp4_find_reader(file->readers.head, track_index, &reader);
	if (ret == VUMP4_OK) {
		if (reader == NULL)
			ret = VUMP4_ERR_INTERNAL;
		else if (reader->ready)
			fflmp4_free_table_buffers(file->ctx, 0, reader);
	}
	return ret;
}

static inline int fflmp4_find_traf(FflMp4FragMoof *moof, uint32_t track_index, FflMp4FragTraf **out_traf)
{
	FflMp4FragTraf *traf;
	uint32_t i;

	*out_traf = NULL;
	if (moof == NULL)
		return VUMP4_OK;
	traf = moof->trafs;
	if (traf == NULL)
		return VUMP4_ERR_INTERNAL;
	for (i = 0; i < moof->traf_count; i++) {
		if (traf->track_index == track_index)
			break;
		traf++;
	}
	if (traf->track_index == track_index)
		*out_traf = traf;
	return VUMP4_OK;
}

/* time span of a track in the two moofs held */
int fflmp4_get_frag_span(FflMp4FragMoof *moofs, uint32_t track_index, uint32_t *out_first,
			 uint32_t *out_second, uint64_t *out_start, uint64_t *out_end)
{
	FflMp4FragTraf *first_traf;
	FflMp4FragTraf *second_traf;
	uint32_t first = 0;
	uint32_t second = 0;
	uint64_t start = 0;
	uint64_t end = 0;
	int ret;

	if (moofs == NULL || track_index == 0)
		return VUMP4_ERR_INVALID_ARG;

	ret = fflmp4_order_moofs(moofs, &first, &second);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_find_traf(&moofs[first], track_index, &first_traf);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_find_traf(&moofs[second], track_index, &second_traf);
	if (ret != VUMP4_OK)
		return ret;
	if (first_traf != NULL && first_traf->base_time == start)
		first_traf = NULL;
	if (second_traf != NULL && second_traf->base_time == start)
		second_traf = NULL;

	if (out_start != NULL) {
		if (first_traf != NULL) {
			if (second_traf != NULL)
				start = first_traf->base_time < second_traf->base_time ?
						first_traf->base_time : second_traf->base_time;
			else
				start = first_traf->base_time;
		} else if (second_traf != NULL) {
			start = second_traf->base_time;
		}
	}
	if (out_end != NULL) {
		if (first_traf != NULL) {
			if (second_traf != NULL)
				end = first_traf->time_end < second_traf->time_end ?
					      second_traf->time_end : first_traf->time_end;
			else
				end = first_traf->time_end;
		} else if (second_traf != NULL) {
			end = second_traf->time_end;
		}
	}
	if (out_first != NULL)
		*out_first = first;
	if (out_second != NULL)
		*out_second = second;
	if (out_start != NULL)
		*out_start = start;
	if (out_end != NULL)
		*out_end = end;
	return ret;
}

/* fragment state: two moofs, each with room for a traf per track */
int fflmp4_alloc_frag_state(VuMp4Context *ctx, FflMp4Track *trak_head, FflMp4FragState **out_frag)
{
	FflMp4FragState *frag = NULL;
	uint32_t count = 0;
	int ok;
	int ret;

	if (ctx == NULL || trak_head == NULL || out_frag == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_count_tracks(trak_head, &count);
		if (ret == VUMP4_OK) {
			frag = vump4_pool_alloc(ctx, 2, sizeof(FflMp4FragState));
			ok = frag != NULL;
			if (ok && count != 0) {
				frag->moofs[0].traf_count = count;
				frag->moofs[0].trafs = vump4_pool_alloc(ctx, 2,
					sizeof(FflMp4FragTraf) * count + sizeof(FflMp4FragTraf));
				ok = frag->moofs[0].trafs != NULL;
				if (ok) {
					frag->moofs[1].traf_count = count;
					frag->moofs[1].trafs = vump4_pool_alloc(ctx, 2,
						sizeof(FflMp4FragTraf) * count + sizeof(FflMp4FragTraf));
					ok = frag->moofs[1].trafs != NULL;
				}
			}
			if (ok) {
				*out_frag = frag;
				frag->cache_percent = 30;
				frag = NULL;
			} else {
				ret = VUMP4_ERR_NO_MEMORY;
				if (frag != NULL) {
					vump4_pool_free(ctx, frag->moofs[0].trafs);
					vump4_pool_free(ctx, frag->moofs[1].trafs);
				}
			}
		}
	}
	vump4_pool_free(ctx, frag);
	return ret;
}

static inline void fflmp4_free_moof_runs(VuMp4Context *ctx, FflMp4FragState **pfrag, int index)
{
	FflMp4FragTraf *traf;
	uint32_t i;

	traf = (*pfrag)->moofs[index].trafs;
	for (i = 0; i < (*pfrag)->moofs[index].traf_count; i++) {
		if (traf->runs_head != NULL) {
			fflmp4_free_runs(ctx, &traf->runs_head);
			traf->runs_tail = NULL;
		}
		traf++;
	}
	vump4_pool_free(ctx, (*pfrag)->moofs[index].trafs);
}

int fflmp4_free_frag_state(VuMp4Context *ctx, FflMp4FragState **pfrag)
{
	int ret = VUMP4_OK;

	if (ctx == NULL || pfrag == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (*pfrag != NULL) {
		if ((*pfrag)->moofs[0].trafs != NULL)
			fflmp4_free_moof_runs(ctx, pfrag, 0);
		if ((*pfrag)->moofs[1].trafs != NULL)
			fflmp4_free_moof_runs(ctx, pfrag, 1);
		vump4_pool_free(ctx, *pfrag);
		*pfrag = NULL;
	}
	return ret;
}
