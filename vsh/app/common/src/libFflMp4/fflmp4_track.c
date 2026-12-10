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
