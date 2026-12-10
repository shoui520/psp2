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
