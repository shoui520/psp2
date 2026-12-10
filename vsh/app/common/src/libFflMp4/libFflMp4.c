/*
 * SceLibFflMp4: the FFL MP4 reader API.
 *
 * A file is opened into a FflMp4File: the box tree is parsed up front, the sample tables of a
 * track are located when the track is first used, and the samples are then read through the
 * per-track readers.  The exports keep their NIDs as names.
 */

#include <skeleton.h>
#include "fflmp4_internal.h"

typedef struct FflMp4OpenParam {
	uint64_t memory_size;		/* +0x00 */
	uint32_t cache_percent;		/* +0x08 */
	int scan_all;			/* +0x0C */
} FflMp4OpenParam;

/* number of each PROF child */
typedef struct FflMp4ProfCount {
	uint32_t fprf;			/* +0x00 */
	uint32_t vprf;			/* +0x04 */
	uint32_t aprf;			/* +0x08 */
	uint32_t bprf;			/* +0x0C */
	uint32_t pprf;			/* +0x10 */
} FflMp4ProfCount;

typedef struct FflMp4MovieHeader {
	uint64_t creation_time;		/* +0x00 */
	uint64_t modification_time;	/* +0x08 */
	uint32_t timescale;		/* +0x10 */
	uint64_t duration;		/* +0x18 */
	uint16_t rate_int;		/* +0x20 */
	uint16_t rate_frac;		/* +0x22 */
	uint8_t volume_int;		/* +0x24 */
	uint8_t volume_frac;		/* +0x25 */
	uint32_t matrix[9];		/* +0x28 */
	uint32_t next_track_id;		/* +0x4C */
} FflMp4MovieHeader; /* 0x50 */

typedef struct FflMp4TrackHeader {
	uint32_t flags;			/* +0x00 */
	uint64_t creation_time;		/* +0x08 */
	uint64_t modification_time;	/* +0x10 */
	uint32_t track_id;		/* +0x18 */
	uint64_t duration;		/* +0x20 */
	int16_t layer;			/* +0x28 */
	int16_t alternate_group;	/* +0x2A */
	uint8_t volume_int;		/* +0x2C */
	uint8_t volume_frac;		/* +0x2D */
	uint32_t matrix[9];		/* +0x30 */
	uint16_t width_int;		/* +0x54 */
	uint16_t width_frac;		/* +0x56 */
	uint16_t height_int;		/* +0x58 */
	uint16_t height_frac;		/* +0x5A */
} FflMp4TrackHeader; /* 0x60 */

typedef struct FflMp4TrackExtends {
	uint32_t track_id;		/* +0x00 */
	uint32_t default_sample_desc_index; /* +0x04 */
	uint32_t default_sample_duration; /* +0x08 */
	uint32_t default_sample_size;	/* +0x0C */
	uint32_t default_sample_flags;	/* +0x10 */
} FflMp4TrackExtends; /* 0x14 */

typedef struct FflMp4ObjectDescriptor {
	uint16_t od_id;			/* +0x00 */
	uint8_t inline_profiles;	/* +0x02 */
	uint8_t od_profile;		/* +0x03 */
	uint8_t scene_profile;		/* +0x04 */
	uint8_t audio_profile;		/* +0x05 */
	uint8_t visual_profile;		/* +0x06 */
	uint8_t graphics_profile;	/* +0x07 */
	uint32_t es_track_id;		/* +0x08 */
} FflMp4ObjectDescriptor; /* 0x0C */

typedef struct FflMp4MediaHeader {
	uint64_t creation_time;		/* +0x00 */
	uint64_t modification_time;	/* +0x08 */
	uint32_t timescale;		/* +0x10 */
	uint64_t duration;		/* +0x18 */
	uint16_t language;		/* +0x20 */
} FflMp4MediaHeader; /* 0x28 */

typedef struct FflMp4Handler {
	uint32_t handler_type;		/* +0x00 */
	VuMp4Range name;		/* +0x08 */
} FflMp4Handler; /* 0x18 */

typedef struct FflMp4VideoMediaHeader {
	uint16_t graphicsmode;		/* +0x00 */
	uint16_t opcolor[3];		/* +0x02 */
} FflMp4VideoMediaHeader; /* 0x08 */

typedef struct FflMp4SoundMediaHeader {
	uint8_t balance_int;		/* +0x00 */
	uint8_t balance_frac;		/* +0x01 */
} FflMp4SoundMediaHeader; /* 0x02 */

typedef struct FflMp4MetadataInfo {
	uint32_t type;			/* +0x00 */
	uint8_t utf16;			/* +0x04 */
	uint16_t language;		/* +0x06 */
	uint16_t encoding;		/* +0x08 */
	uint32_t size;			/* +0x0C */
} FflMp4MetadataInfo; /* 0x10 */

typedef struct FflMp4ZpckInfo {
	uint32_t fourcc;		/* +0x00 */
	uint8_t version;		/* +0x04 */
	uint16_t flags;			/* +0x06 */
} FflMp4ZpckInfo; /* 0x08 */

typedef struct FflMp4ZpckTableInfo {
	uint32_t version;		/* +0x00 */
	uint32_t pair_count;		/* +0x04 */
} FflMp4ZpckTableInfo; /* 0x08 */

typedef struct FflMp4ZpckPair {
	uint32_t first;			/* +0x00 */
	uint32_t second;		/* +0x04 */
} FflMp4ZpckPair; /* 0x08 */

typedef struct FflMp4MtdfInfo {
	uint32_t type;			/* +0x00 */
	uint16_t language;		/* +0x04 */
	uint16_t encoding;		/* +0x06 */
	uint32_t size;			/* +0x08 */
} FflMp4MtdfInfo; /* 0x0C */

#define FFLMP4_LANGUAGE_UND		0x55C4	/* ISO 639-2 "und" */
#define FFLMP4_MTDT_ENCODING_BINARY	0x101

#define FFLMP4_BOX_FPRF	0x46505246u
#define FFLMP4_BOX_VPRF	0x56505246u
#define FFLMP4_BOX_APRF	0x41505246u
#define FFLMP4_BOX_BPRF	0x42505246u
#define FFLMP4_BOX_PPRF	0x50505246u

int module_start(size_t arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

int module_stop(size_t arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

void *memcpy(void *dst, const void *src, size_t n)
{
	return sceClibMemcpy_safe(dst, src, n);
}

/* close */
int SceLibFflMp4_BFEEF435(FflMp4File *file)
{
	if (file != NULL) {
		fflmp4_free_file_info(file->ctx, &file->info);
		fflmp4_free_track_boxes(file->ctx, 0, &file->info);
		fflmp4_free_readers(1, file);
		vump4_pool_free(file->ctx, file);
	}
	return VUMP4_OK;
}

/* open: parse the file's box tree */
int SceLibFflMp4_B087B0FA(VuMp4Context *ctx, void *io, const FflMp4OpenParam *param,
			  FflMp4File **out_file, uint32_t *out_boxes)
{
	FflMp4File *file;
	uint32_t boxes = 0;
	uint64_t file_size = 0;
	int ret;

	if (ctx == NULL || io == NULL || param == NULL || out_file == NULL || out_boxes == NULL)
		return VUMP4_ERR_INVALID_ARG;

	ret = vump4_pool_set_limits(ctx, 1, param->memory_size, param->cache_percent,
				    sizeof(FflMp4File));
	if (ret != VUMP4_OK)
		return ret;

	file = vump4_pool_alloc(ctx, 1, sizeof(FflMp4File));
	if (file == NULL) {
		ret = VUMP4_ERR_NO_MEMORY;
	} else {
		file->ctx = ctx;
		file->io = io;
		file->opts.scan_all = param->scan_all;
		ret = ff4_io_getsize(ctx, io, &file_size);
		if (ret == VUMP4_OK) {
			ret = fflmp4_parse_file(file->ctx, file->io, &file->opts, 0, file_size,
						&file->info);
			if (ret == VUMP4_OK) {
				ret = fflmp4_get_box_flags(&file->info, &boxes);
				if (ret == VUMP4_OK &&
				    (file->info.moov.trex_head == NULL || file->frag != NULL ||
				     (ret = fflmp4_alloc_frag_state(file->ctx, file->info.moov.trak_head,
								    &file->frag)) == VUMP4_OK)) {
					*out_file = file;
					*out_boxes = boxes;
					return ret;
				}
			}
		}
	}
	if (file != NULL) {
		fflmp4_free_file_info(file->ctx, &file->info);
		fflmp4_free_track_boxes(file->ctx, 0, &file->info);
		fflmp4_free_readers(1, file);
		vump4_pool_free(file->ctx, file);
	}
	return ret;
}

/* ftyp major brand and minor version */
int SceLibFflMp4_374CFD09(FflMp4File *file, Ff4FtypParam *out)
{
	VuMp4FtypRaw raw;
	int ret;

	if (file == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (file->info.ftyp.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	ret = vump4_parse_ftyp(file->ctx, file->io, file->info.ftyp.offset, file->info.ftyp.size,
			       &raw);
	if (ret == VUMP4_OK) {
		vump4_memset(file->ctx, out, 0, sizeof(*out));
		out->majorBrand = raw.major_brand;
		out->minorVersion = raw.minor_version;
	}
	return ret;
}

/* whether the ftyp lists `brand` */
int SceLibFflMp4_FF1253C6(FflMp4File *file, uint32_t brand, int *out_found)
{
	uint64_t offset;
	uint64_t size;
	int found;
	int ret;

	if (file == NULL || out_found == NULL)
		return VUMP4_ERR_INVALID_ARG;
	offset = file->info.ftyp.offset;
	size = file->info.ftyp.size;
	if (offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (size < 8)
		return VUMP4_ERR_FORMAT;
	found = 0;
	ret = fflmp4_ftyp_has_brand(file->ctx, file->io, offset + 8, size - 8, brand, &found);
	if (ret == VUMP4_OK)
		*out_found = found;
	return ret;
}

/* number of compatible brands */
int SceLibFflMp4_6A1D6EBC(FflMp4File *file, uint32_t *out_count)
{
	uint64_t size;
	uint32_t count;
	int ret;

	if (file == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	size = file->info.ftyp.size;
	if (file->info.ftyp.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (size < 8)
		return VUMP4_ERR_FORMAT;
	count = 0;
	ret = vump4_clamp_count(size - 8, 4, 0xFFFFFFFFu, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* compatible brand `index` (1-based) */
int SceLibFflMp4_0391701B(FflMp4File *file, uint32_t index, uint32_t *out_brand)
{
	uint64_t offset;
	uint64_t size;
	uint32_t brand;
	int ret;

	if (file == NULL || index == 0 || out_brand == NULL)
		return VUMP4_ERR_INVALID_ARG;
	offset = file->info.ftyp.offset;
	size = file->info.ftyp.size;
	if (offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (size < 8)
		return VUMP4_ERR_FORMAT;
	brand = 0;
	ret = fflmp4_get_ftyp_brand(file->ctx, file->io, offset + 8, size - 8, index, &brand);
	if (ret == VUMP4_OK)
		*out_brand = brand;
	return ret;
}

/* number of each PROF child */
int SceLibFflMp4_266CA4A7(FflMp4File *file, FflMp4ProfCount *out)
{
	uint32_t fprf = 0;
	uint32_t vprf = 0;
	uint32_t aprf = 0;
	uint32_t bprf = 0;
	uint32_t pprf = 0;
	int ret;

	if (file == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (file->info.prof.payload.offset == 0)
		return VUMP4_ERR_NOT_FOUND;

	ret = fflmp4_count_uuid_children(file->info.prof.head, FFLMP4_BOX_FPRF, &fprf);
	if (ret == VUMP4_OK)
		ret = fflmp4_count_uuid_children(file->info.prof.head, FFLMP4_BOX_VPRF, &vprf);
	if (ret == VUMP4_OK)
		ret = fflmp4_count_uuid_children(file->info.prof.head, FFLMP4_BOX_APRF, &aprf);
	if (ret == VUMP4_OK)
		ret = fflmp4_count_uuid_children(file->info.prof.head, FFLMP4_BOX_BPRF, &bprf);
	if (ret == VUMP4_OK)
		ret = fflmp4_count_uuid_children(file->info.prof.head, FFLMP4_BOX_PPRF, &pprf);
	if (ret == VUMP4_OK) {
		vump4_memset(file->ctx, out, 0, sizeof(*out));
		out->fprf = fprf;
		out->vprf = vprf;
		out->aprf = aprf;
		out->bprf = bprf;
		out->pprf = pprf;
	}
	return ret;
}

/* FPRF `index`: the file profile */
int SceLibFflMp4_E21A2982(FflMp4File *file, uint32_t index, uint32_t *out_profile)
{
	FflMp4UuidChild *child;
	FflMp4FprfRaw raw;
	int ret;

	if (file == NULL || index == 0 || out_profile == NULL)
		return VUMP4_ERR_INVALID_ARG;
	child = NULL;
	ret = fflmp4_get_uuid_child(file->info.prof.head, FFLMP4_BOX_FPRF, index, &child);
	if (ret == VUMP4_OK) {
		if (child == NULL)
			return VUMP4_ERR_INTERNAL;
		ret = fflmp4_parse_fprf(file->ctx, file->io, child->payload.offset,
					child->payload.size, &raw);
		if (ret == VUMP4_OK) {
			vump4_memset(file->ctx, out_profile, 0, sizeof(*out_profile));
			*out_profile = raw.file_profile;
		}
	}
	return ret;
}

/* VPRF `index`: a video stream profile */
int SceLibFflMp4_07401E96(FflMp4File *file, uint32_t index, Ff4ProfVideoParam *out)
{
	FflMp4UuidChild *child;
	FflMp4VprfRaw raw;
	int ret;

	if (file == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	child = NULL;
	ret = fflmp4_get_uuid_child(file->info.prof.head, FFLMP4_BOX_VPRF, index, &child);
	if (ret == VUMP4_OK) {
		if (child == NULL)
			return VUMP4_ERR_INTERNAL;
		ret = fflmp4_parse_vprf(file->ctx, file->io, child->payload.offset,
					child->payload.size, &raw);
		if (ret == VUMP4_OK) {
			vump4_memset(file->ctx, out, 0, sizeof(*out));
			out->trackIndex = raw.params[0];
			out->codecFourcc = raw.params[1];
			out->profileLevel = raw.params[2];
			out->reserved = raw.params[3];
			out->avgBitrateKbps = raw.params[4];
			out->maxBitrateKbps = raw.params[5];
			out->fpsInt = (uint16_t)(raw.params[6] >> 16);
			out->fpsFrac = (uint16_t)raw.params[6];
			out->fpsInt2 = (uint16_t)(raw.params[7] >> 16);
			out->fpsFrac2 = (uint16_t)raw.params[7];
			out->width = (uint16_t)(raw.params[8] >> 16);
			out->height = (uint16_t)raw.params[8];
			out->aspectWidth = (uint16_t)(raw.params[9] >> 16);
			out->aspectHeight = (uint16_t)raw.params[9];
		}
	}
	return ret;
}

/* APRF `index`: an audio stream profile */
int SceLibFflMp4_945C6E81(FflMp4File *file, uint32_t index, Ff4ProfAudioParam *out)
{
	FflMp4UuidChild *child;
	FflMp4AprfRaw raw;
	int ret;

	if (file == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	child = NULL;
	ret = fflmp4_get_uuid_child(file->info.prof.head, FFLMP4_BOX_APRF, index, &child);
	if (ret == VUMP4_OK) {
		if (child == NULL)
			return VUMP4_ERR_INTERNAL;
		ret = fflmp4_parse_aprf(file->ctx, file->io, child->payload.offset,
					child->payload.size, &raw);
		if (ret == VUMP4_OK) {
			vump4_memset(file->ctx, out, 0, sizeof(*out));
			out->trackIndex = raw.params[0];
			out->codecFourcc = raw.params[1];
			out->profileLevel = raw.params[2];
			out->reserved = raw.params[3];
			out->avgBitrateKbps = raw.params[4];
			out->maxBitrateKbps = raw.params[5];
			out->sampleRate = raw.params[6];
			out->channels = raw.params[7];
		}
	}
	return ret;
}


/* mvhd */
int SceLibFflMp4_6E3172D8(FflMp4File *file, FflMp4MovieHeader *out)
{
	VuMp4MvhdRaw raw;
	int ret;

	if (file == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (file->info.moov.mvhd.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	ret = vump4_parse_mvhd(file->ctx, file->io, file->info.moov.mvhd.offset,
			       file->info.moov.mvhd.size, &raw);
	if (ret == VUMP4_OK) {
		vump4_memset(file->ctx, out, 0, sizeof(*out));
		out->creation_time = raw.creation_time;
		out->modification_time = raw.modification_time;
		out->timescale = raw.timescale;
		out->duration = raw.duration;
		out->volume_frac = (uint8_t)raw.volume;
		out->rate_int = (uint16_t)(raw.rate >> 16);
		out->volume_int = (uint8_t)(raw.volume >> 8);
		out->rate_frac = (uint16_t)raw.rate;
		vump4_memcpy(file->ctx, out->matrix, sizeof(out->matrix), raw.matrix, sizeof(raw.matrix));
		out->next_track_id = raw.next_track_id;
	}
	return ret;
}

/* mehd: duration of the fragmented movie */
int SceLibFflMp4_98512D91(FflMp4File *file, uint64_t *out_duration)
{
	int ret = VUMP4_OK;

	if (file == NULL || out_duration == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (file->info.moov.mehd.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	vump4_memset(file->ctx, out_duration, 0, sizeof(*out_duration));
	*out_duration = file->info.moov.fragment_duration;
	return ret;
}

/* trex of track `track_index` */
int SceLibFflMp4_549D2A50(FflMp4File *file, uint32_t track_index, FflMp4TrackExtends *out)
{
	FflMp4Track *track;
	VuMp4TrexNode *trex;
	int ret;

	if (file == NULL || track_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	track = NULL;
	trex = NULL;
	ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
	if (ret != VUMP4_OK)
		return ret;
	if (track == NULL)
		return VUMP4_ERR_INTERNAL;
	ret = vump4_find_trex_by_track_id(file->info.moov.trex_head, track->track_id, &trex);
	if (ret != VUMP4_OK)
		return ret;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->track_id = trex->track_id;
	out->default_sample_desc_index = trex->default_sample_desc_index;
	out->default_sample_duration = trex->default_sample_duration;
	out->default_sample_size = trex->default_sample_size;
	out->default_sample_flags = trex->default_sample_flags;
	return ret;
}

/* iods: the initial object descriptor */
int SceLibFflMp4_099C8D77(FflMp4File *file, FflMp4ObjectDescriptor *out)
{
	FflMp4Iod **ref = NULL;
	FflMp4Iod *iod;
	int ret;

	if (file == NULL || out == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (file->info.moov.iods.offset == 0) {
		ret = VUMP4_ERR_NOT_FOUND;
	} else {
		ref = vump4_pool_alloc(file->ctx, 1, sizeof(FflMp4Iod *));
		if (ref == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			ret = fflmp4_read_iod(file->ctx, file->io, file->info.moov.iods_desc.offset,
					      file->info.moov.iods_desc.size, ref);
			if (ret == VUMP4_OK) {
				iod = *ref;
				if (iod == NULL) {
					ret = VUMP4_ERR_FORMAT;
				} else if (iod->es_track_id == NULL) {
					ret = VUMP4_ERR_FORMAT;
				} else {
					vump4_memset(file->ctx, out, 0, sizeof(*out));
					out->od_id = iod->od_id;
					out->inline_profiles = iod->inline_profiles;
					out->od_profile = iod->od_profile;
					out->scene_profile = iod->scene_profile;
					out->audio_profile = iod->audio_profile;
					out->visual_profile = iod->visual_profile;
					out->graphics_profile = iod->graphics_profile;
					out->es_track_id = *iod->es_track_id;
				}
			}
		}
	}
	if (file != NULL)
		fflmp4_free_iod_ref(file->ctx, ref);
	return ret;
}

/* number of tracks */
int SceLibFflMp4_884A6E85(FflMp4File *file, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = fflmp4_count_tracks(file->info.moov.trak_head, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* number of the track with ID `track_id` */
int SceLibFflMp4_99C7BEB8(FflMp4File *file, uint32_t track_id, uint32_t *out_index)
{
	uint32_t index;
	int ret;

	if (file == NULL || out_index == NULL)
		return VUMP4_ERR_INVALID_ARG;
	index = 0;
	ret = fflmp4_find_track_index(file->info.moov.trak_head, track_id, &index);
	if (ret == VUMP4_OK)
		*out_index = index;
	return ret;
}

/* tkhd of track `track_index` */
int SceLibFflMp4_14900E0E(FflMp4File *file, uint32_t track_index, FflMp4TrackHeader *out)
{
	FflMp4Track *track;
	VuMp4TkhdRaw raw;
	int ret;

	if (file == NULL || track_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	track = NULL;
	ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
	if (ret != VUMP4_OK)
		return ret;
	if (track == NULL)
		return VUMP4_ERR_INTERNAL;
	if (track->tkhd.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	ret = vump4_parse_tkhd(file->ctx, file->io, track->tkhd.offset, track->tkhd.size, &raw);
	if (ret == VUMP4_OK) {
		vump4_memset(file->ctx, out, 0, sizeof(*out));
		out->creation_time = raw.creation_time;
		out->modification_time = raw.modification_time;
		out->flags = raw.version_flags & 0xFFFFFF;
		out->track_id = raw.track_id;
		out->duration = raw.duration;
		out->volume_frac = (uint8_t)raw.volume;
		out->layer = (int16_t)raw.layer;
		out->volume_int = (uint8_t)(raw.volume >> 8);
		out->alternate_group = (int16_t)raw.alternate_group;
		vump4_memcpy(file->ctx, out->matrix, sizeof(out->matrix), raw.matrix, sizeof(raw.matrix));
		out->width_int = (uint16_t)(raw.width >> 16);
		out->width_frac = (uint16_t)raw.width;
		out->height_int = (uint16_t)(raw.height >> 16);
		out->height_frac = (uint16_t)raw.height;
	}
	return ret;
}

/* mdhd of track `track_index` */
int SceLibFflMp4_6DAD9DD1(FflMp4File *file, uint32_t track_index, FflMp4MediaHeader *out)
{
	FflMp4Track *track;
	VuMp4MdhdRaw raw;
	int ret;

	if (file == NULL || track_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	track = NULL;
	ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
	if (ret != VUMP4_OK)
		return ret;
	if (track == NULL)
		return VUMP4_ERR_INTERNAL;
	if (track->mdhd.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	ret = vump4_parse_mdhd(file->ctx, file->io, track->mdhd.offset, track->mdhd.size, &raw);
	if (ret == VUMP4_OK) {
		vump4_memset(file->ctx, out, 0, sizeof(*out));
		out->creation_time = raw.creation_time;
		out->modification_time = raw.modification_time;
		out->timescale = raw.timescale;
		out->duration = raw.duration;
		out->language = raw.language;
	}
	return ret;
}

/* hdlr of track `track_index` */
int SceLibFflMp4_83560726(FflMp4File *file, uint32_t track_index, FflMp4Handler *out)
{
	FflMp4Track *track;
	int ret;

	if (file == NULL || track_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	track = NULL;
	ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
	if (ret != VUMP4_OK)
		return ret;
	if (track == NULL)
		return VUMP4_ERR_INTERNAL;
	if (track->hdlr.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->handler_type = track->handler_type;
	out->name = track->hdlr_name;
	return ret;
}

/* open track `track_index`: read its sample table boxes and add a reader */
int SceLibFflMp4_B835995F(FflMp4File *file, uint32_t track_index)
{
	FflMp4TrackBoxes *boxes = NULL;
	FflMp4Track *track = NULL;
	VuMp4Range payload;
	int ret;

	if (file == NULL || track_index == 0) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, NULL);
		if (ret == VUMP4_ERR_UNSUPPORTED) {
			ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
			if (ret == VUMP4_OK) {
				if (track == NULL) {
					ret = VUMP4_ERR_INTERNAL;
				} else {
					payload = track->payload;
					boxes = vump4_pool_alloc(file->ctx, 1, sizeof(FflMp4TrackBoxes));
					if (boxes == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
					} else {
						ret = fflmp4_parse_trak(file->ctx, file->io, payload.offset,
									payload.size, NULL, boxes);
						if (ret == VUMP4_OK) {
							boxes->track_index = track_index;
							boxes->next = NULL;
							if (file->info.moov.boxes_head != NULL) {
								file->info.moov.boxes_tail->next = boxes;
								file->info.moov.boxes_tail =
									file->info.moov.boxes_tail->next;
							} else {
								file->info.moov.boxes_head = boxes;
								file->info.moov.boxes_tail = boxes;
							}
							ret = fflmp4_add_reader(file, track_index);
							boxes = NULL;
						}
					}
				}
			}
		}
		if (ret == VUMP4_OK)
			return ret;
	}
	if (file != NULL) {
		fflmp4_free_track_boxes(file->ctx, track_index, &file->info);
		fflmp4_free_readers(1, file);
		vump4_pool_free(file->ctx, boxes);
	}
	return ret;
}

/* close track `track_index` */
int SceLibFflMp4_25A5C555(FflMp4File *file, uint32_t track_index)
{
	int ret;

	if (file == NULL || track_index == 0)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, NULL);
	if (ret == VUMP4_OK) {
		fflmp4_free_track_boxes(file->ctx, track_index, &file->info);
		fflmp4_remove_reader(file, track_index);
	}
	return ret;
}

/* type of the media header of an open track */
int SceLibFflMp4_8F19F58C(FflMp4File *file, uint32_t track_index, uint32_t *out_type)
{
	FflMp4TrackBoxes *boxes;
	int ret;

	if (file == NULL || track_index == 0 || out_type == NULL)
		return VUMP4_ERR_INVALID_ARG;
	boxes = NULL;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
	if (ret == VUMP4_OK) {
		if (boxes == NULL)
			ret = VUMP4_ERR_INTERNAL;
		else if (boxes->media_header.offset == 0)
			ret = VUMP4_ERR_NOT_FOUND;
		else
			*out_type = boxes->media_header_type;
	}
	return ret;
}

/* vmhd of an open track */
int SceLibFflMp4_0D16E24E(FflMp4File *file, uint32_t track_index, FflMp4VideoMediaHeader *out)
{
	FflMp4TrackBoxes *boxes;
	VuMp4VmhdRaw raw;
	int ret;

	if (file == NULL || track_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	boxes = NULL;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
	if (ret == VUMP4_OK) {
		if (boxes == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (boxes->media_header_type != FFLMP4_BOX_VMHD) {
			ret = VUMP4_ERR_NOT_FOUND;
		} else {
			ret = vump4_parse_vmhd(file->ctx, file->io, boxes->media_header.offset,
					       boxes->media_header.size, &raw);
			if (ret == VUMP4_OK) {
				vump4_memset(file->ctx, out, 0, sizeof(*out));
				out->graphicsmode = raw.graphicsmode;
				vump4_memcpy(file->ctx, out->opcolor, sizeof(out->opcolor), raw.opcolor,
					     sizeof(raw.opcolor));
			}
		}
	}
	return ret;
}

/* smhd of an open track */
int SceLibFflMp4_03AC241E(FflMp4File *file, uint32_t track_index, FflMp4SoundMediaHeader *out)
{
	FflMp4TrackBoxes *boxes;
	VuMp4SmhdRaw raw;
	int ret;

	if (file == NULL || track_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	boxes = NULL;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
	if (ret == VUMP4_OK) {
		if (boxes == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (boxes->media_header_type != FFLMP4_BOX_SMHD) {
			ret = VUMP4_ERR_NOT_FOUND;
		} else {
			ret = vump4_parse_smhd(file->ctx, file->io, boxes->media_header.offset,
					       boxes->media_header.size, &raw);
			if (ret == VUMP4_OK) {
				vump4_memset(file->ctx, out, 0, sizeof(*out));
				out->balance_frac = (uint8_t)raw.balance;
				out->balance_int = (uint8_t)(raw.balance >> 8);
			}
		}
	}
	return ret;
}

/* close a list of MTDT entries */
int SceLibFflMp4_CB87C83D(FflMp4File *file, FflMp4MtdtList *list)
{
	if (file != NULL)
		fflmp4_free_mtdt_list(file->ctx, list);
	return VUMP4_OK;
}

/* read the MTDT entries of the movie (track 0) or of a track */
int SceLibFflMp4_3F6DA4A5(FflMp4File *file, uint32_t track_index, uint32_t max_loaded,
			  FflMp4MtdtList **out_list)
{
	FflMp4UuidChild *mtdt = NULL;
	FflMp4MtdtList *list = NULL;
	VuMp4Range data;
	uint32_t count;
	int ret;

	if (file == NULL || out_list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_get_usmt_child(&file->info.moov, track_index, FFLMP4_BOX_MTDT, 1, &mtdt);
		if (ret == VUMP4_OK) {
			if (mtdt == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				data.offset = mtdt->data.offset;
				count = mtdt->entry_count;
				data.size = mtdt->data.size;
				if (data.offset == 0) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else {
					list = vump4_pool_alloc(file->ctx, 1, sizeof(FflMp4MtdtList));
					if (list == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
					} else {
						ret = fflmp4_parse_mtdt_entries(file->ctx, file->io, data.offset,
										data.size, count, max_loaded,
										list);
						if (ret == VUMP4_OK) {
							*out_list = list;
							list = NULL;
						}
					}
				}
			}
		}
	}
	if (file != NULL)
		fflmp4_free_mtdt_list(file->ctx, list);
	return ret;
}

/* number of entries in an MTDT list */
int SceLibFflMp4_9EC15646(FflMp4File *file, FflMp4MtdtList *list, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = fflmp4_count_mtdt_entries(list->head, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* type, language, encoding and size of MTDT entry `index` */
int SceLibFflMp4_A8C64E59(FflMp4File *file, FflMp4MtdtList *list, uint32_t index,
			  FflMp4MetadataInfo *out)
{
	FflMp4MtdtEntry *entry;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	ret = fflmp4_get_mtdt_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			size = entry->loaded ? entry->value.mem.size : entry->value.file.size;
			vump4_memset(file->ctx, out, 0, sizeof(*out));
			out->type = entry->type;
			out->utf16 = entry->utf16;
			out->language = entry->language;
			out->encoding = entry->encoding;
			out->size = (uint32_t)size;
		}
	}
	return ret;
}

/* value of MTDT entry `index` */
int SceLibFflMp4_93606451(FflMp4File *file, FflMp4MtdtList *list, uint32_t index, uint32_t buf_size,
			  void *buf)
{
	FflMp4MtdtEntry *entry = NULL;
	uint8_t *data = NULL;
	uint32_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || buf == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_get_mtdt_entry(list->head, index, &entry);
		if (ret == VUMP4_OK) {
			if (entry == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				if (!entry->loaded) {
					size = (uint32_t)entry->value.file.size;
					ret = vump4_io_read_alloc(file->ctx, file->io, entry->value.file.offset,
								  size, (void **)&data);
				} else {
					size = (uint32_t)entry->value.mem.size;
					data = entry->value.mem.data;
				}
				if (ret == VUMP4_OK) {
					if (size == 0) {
						ret = VUMP4_ERR_NOT_FOUND;
					} else if (buf_size < size) {
						ret = VUMP4_ERR_INVALID_ARG;
					} else {
						vump4_memset(file->ctx, buf, 0, buf_size);
						vump4_memcpy(file->ctx, buf, buf_size, data, size);
						if (entry->loaded)
							data = NULL;
					}
				}
			}
		}
	}
	if (file != NULL)
		vump4_pool_free(file->ctx, data);
	return ret;
}

/* first MTDT entry from `index` on that matches type, language and encoding */
int SceLibFflMp4_8A14B6AC(FflMp4File *file, FflMp4MtdtList *list, uint32_t index, uint32_t type,
			  int language, int encoding, uint32_t *out_index, FflMp4MetadataInfo *out)
{
	FflMp4MtdtEntry *entry;
	uint32_t found;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out_index == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	found = 0;
	ret = fflmp4_find_mtdt_entry(list->head, index, type, language, encoding, &found, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			size = entry->loaded ? entry->value.mem.size : entry->value.file.size;
			vump4_memset(file->ctx, out, 0, sizeof(*out));
			out->type = entry->type;
			out->utf16 = entry->utf16;
			out->language = entry->language;
			out->encoding = entry->encoding;
			out->size = (uint32_t)size;
			*out_index = found;
		}
	}
	return ret;
}

/* the ZPCK entry: its MTDT info and its header */
int SceLibFflMp4_D3C6FF96(FflMp4File *file, FflMp4MtdtList *list, uint32_t *out_index,
			  FflMp4MetadataInfo *out_info, FflMp4ZpckInfo *out)
{
	FflMp4MtdtEntry *entry = NULL;
	uint32_t found = 0;
	uint8_t *data = NULL;
	Ff4ZpckHeader hdr;
	uint32_t size;
	int ret;

	if (file == NULL || list == NULL || out_index == NULL || out_info == NULL || out == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_find_mtdt_entry(list->head, 1, FFLMP4_MTDT_ZPCK, FFLMP4_LANGUAGE_UND, 0,
					     &found, &entry);
		if (ret == VUMP4_OK) {
			if (entry == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				if (!entry->loaded) {
					size = (uint32_t)entry->value.file.size;
					ret = vump4_io_read_alloc(file->ctx, file->io, entry->value.file.offset,
								  size, (void **)&data);
				} else {
					size = (uint32_t)entry->value.mem.size;
					data = entry->value.mem.data;
				}
				if (ret == VUMP4_OK) {
					if (size == 0) {
						ret = VUMP4_ERR_FORMAT;
					} else {
						ret = ff4_parse_zpck_header(file->ctx, data, 0, size, &hdr);
						if (ret == VUMP4_OK) {
							vump4_memset(file->ctx, out_info, 0, sizeof(*out_info));
							vump4_memset(file->ctx, out, 0, sizeof(*out));
							out_info->type = entry->type;
							out_info->utf16 = entry->utf16;
							out_info->language = entry->language;
							out_info->encoding = entry->encoding;
							out_info->size = size;
							out->fourcc = hdr.fourcc;
							out->version = hdr.version;
							out->flags = hdr.flags;
							*out_index = found;
							if (entry->loaded)
								data = NULL;
						}
					}
				}
			}
		}
	}
	if (file != NULL)
		vump4_pool_free(file->ctx, data);
	return ret;
}

/* version and pair count of the ZPCK table in MTDT entry `index` */
int SceLibFflMp4_B8304A91(FflMp4File *file, FflMp4MtdtList *list, uint32_t index,
			  FflMp4ZpckTableInfo *out)
{
	FflMp4MtdtEntry *entry = NULL;
	uint8_t *data = NULL;
	uint32_t count = 0;
	Ff4ZpckTable *table = NULL;
	uint32_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_get_mtdt_entry(list->head, index, &entry);
		if (ret == VUMP4_OK) {
			if (entry == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else if (entry->encoding != FFLMP4_MTDT_ENCODING_BINARY) {
				ret = VUMP4_ERR_INVALID_ARG;
			} else {
				if (!entry->loaded) {
					size = (uint32_t)entry->value.file.size;
					ret = vump4_io_read_alloc(file->ctx, file->io, entry->value.file.offset,
								  size, (void **)&data);
				} else {
					size = (uint32_t)entry->value.mem.size;
					data = entry->value.mem.data;
				}
				if (ret == VUMP4_OK) {
					if (size == 0) {
						ret = VUMP4_ERR_FORMAT;
					} else {
						table = vump4_pool_alloc(file->ctx, 1, sizeof(Ff4ZpckTable));
						if (table == NULL) {
							ret = VUMP4_ERR_NO_MEMORY;
						} else {
							ret = ff4_parse_zpck_table(file->ctx, data, 0, size, table);
							if (ret == VUMP4_OK)
								ret = ff4_count_pair_list(table->head, &count);
							if (ret == VUMP4_OK) {
								vump4_memset(file->ctx, out, 0, sizeof(*out));
								out->version = table->version;
								out->pair_count = count;
								if (entry->loaded)
									data = NULL;
							}
						}
					}
				}
			}
		}
	}
	if (file != NULL) {
		ff4_free_zpck_table(file->ctx, table);
		vump4_pool_free(file->ctx, data);
	}
	return ret;
}

/* pair `pair_index` of the ZPCK table in MTDT entry `index` */
int SceLibFflMp4_6D981B93(FflMp4File *file, FflMp4MtdtList *list, uint32_t index,
			  uint32_t pair_index, FflMp4ZpckPair *out)
{
	FflMp4MtdtEntry *entry = NULL;
	uint8_t *data = NULL;
	Ff4NodePair *pair = NULL;
	Ff4ZpckTable *table = NULL;
	uint32_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || pair_index == 0 || out == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_get_mtdt_entry(list->head, index, &entry);
		if (ret == VUMP4_OK) {
			if (entry == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else if (entry->encoding != FFLMP4_MTDT_ENCODING_BINARY) {
				ret = VUMP4_ERR_INVALID_ARG;
			} else {
				if (!entry->loaded) {
					size = (uint32_t)entry->value.file.size;
					ret = vump4_io_read_alloc(file->ctx, file->io, entry->value.file.offset,
								  size, (void **)&data);
				} else {
					size = (uint32_t)entry->value.mem.size;
					data = entry->value.mem.data;
				}
				if (ret == VUMP4_OK) {
					if (size == 0) {
						ret = VUMP4_ERR_FORMAT;
					} else {
						table = vump4_pool_alloc(file->ctx, 1, sizeof(Ff4ZpckTable));
						if (table == NULL) {
							ret = VUMP4_ERR_NO_MEMORY;
						} else {
							ret = ff4_parse_zpck_table(file->ctx, data, 0, size, table);
							if (ret == VUMP4_OK)
								ret = fflmp4_get_zpck_pair(table->head, pair_index,
											   &pair);
							if (ret == VUMP4_OK) {
								vump4_memset(file->ctx, out, 0, sizeof(*out));
								out->first = pair->a;
								out->second = pair->b;
								if (entry->loaded)
									data = NULL;
							}
						}
					}
				}
			}
		}
	}
	if (file != NULL) {
		ff4_free_zpck_table(file->ctx, table);
		vump4_pool_free(file->ctx, data);
	}
	return ret;
}

/* close a list of MTDF entries */
int SceLibFflMp4_9EAF433C(FflMp4File *file, FflMp4MtdfList *list)
{
	if (file != NULL)
		fflmp4_free_mtdf_list(file->ctx, list);
	return VUMP4_OK;
}

/* read the MTDF entries of the movie (track 0) or of a track */
int SceLibFflMp4_72F2680A(FflMp4File *file, uint32_t track_index, FflMp4MtdfList **out_list)
{
	FflMp4UuidChild *mtdf = NULL;
	FflMp4MtdfList *list = NULL;
	VuMp4Range data;
	uint32_t count;
	int ret;

	if (file == NULL || out_list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_get_usmt_child(&file->info.moov, track_index, FFLMP4_BOX_MTDF, 1, &mtdf);
		if (ret == VUMP4_OK) {
			if (mtdf == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				data.offset = mtdf->data.offset;
				count = mtdf->entry_count;
				data.size = mtdf->data.size;
				if (data.offset == 0) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else {
					list = vump4_pool_alloc(file->ctx, 1, sizeof(FflMp4MtdfList));
					if (list == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
					} else {
						ret = fflmp4_read_mtdf_entries(file->ctx, file->io, data.offset,
									       data.size, count, list);
						if (ret == VUMP4_OK) {
							*out_list = list;
							list = NULL;
						}
					}
				}
			}
		}
	}
	if (file != NULL)
		fflmp4_free_mtdf_list(file->ctx, list);
	return ret;
}

/* number of entries in an MTDF list */
int SceLibFflMp4_9212C9BF(FflMp4File *file, FflMp4MtdfList *list, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = ff4_count_meta_item_list((const Ff4MetaItemNode *)list->head, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* type, language, encoding and size of MTDF entry `index` */
int SceLibFflMp4_5FB67BFF(FflMp4File *file, FflMp4MtdfList *list, uint32_t index,
			  FflMp4MtdfInfo *out)
{
	FflMp4MtdfEntry *entry;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	ret = vump4_get_sbgp_nth((VuMp4SbgpNode *)list->head, index, (VuMp4SbgpNode **)&entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			vump4_memset(file->ctx, out, 0, sizeof(*out));
			out->type = entry->type;
			out->language = entry->language;
			out->encoding = entry->encoding;
			out->size = (uint32_t)entry->value.size;
		}
	}
	return ret;
}

/* value of MTDF entry `index` */
int SceLibFflMp4_0F87C13E(FflMp4File *file, FflMp4MtdfList *list, uint32_t index, uint32_t buf_size,
			  void *buf)
{
	FflMp4MtdfEntry *entry;
	uint32_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	ret = vump4_get_sbgp_nth((VuMp4SbgpNode *)list->head, index, (VuMp4SbgpNode **)&entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			size = (uint32_t)entry->value.size;
			if (size == 0) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else if (buf_size < size) {
				ret = VUMP4_ERR_INVALID_ARG;
			} else {
				vump4_memset(file->ctx, buf, 0, buf_size);
				vump4_memcpy(file->ctx, buf, buf_size, entry->value.data, size);
			}
		}
	}
	return ret;
}

/* first MTDF entry from `index` on that matches type, language and encoding */
int SceLibFflMp4_AF7AD954(FflMp4File *file, FflMp4MtdfList *list, uint32_t index, uint32_t type,
			  int language, int encoding, uint32_t *out_index, FflMp4MtdfInfo *out)
{
	FflMp4MtdfEntry *entry;
	uint32_t found;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out_index == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	found = 0;
	ret = fflmp4_find_mtdf_entry(list->head, index, type, language, encoding, &found, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			vump4_memset(file->ctx, out, 0, sizeof(*out));
			out->type = entry->type;
			out->language = entry->language;
			out->encoding = entry->encoding;
			out->size = (uint32_t)entry->value.size;
			*out_index = found;
		}
	}
	return ret;
}

STUB(SceLibFflMp4_0109864F)
STUB(SceLibFflMp4_06BF5971)
STUB(SceLibFflMp4_0881EF5C)
STUB(SceLibFflMp4_098F049C)
STUB(SceLibFflMp4_0C1133F9)
STUB(SceLibFflMp4_0C4D612A)
STUB(SceLibFflMp4_0CC481D9)
STUB(SceLibFflMp4_0DB59A35)
STUB(SceLibFflMp4_1892B1CA)
STUB(SceLibFflMp4_18B5EFEC)
STUB(SceLibFflMp4_1981C193)
STUB(SceLibFflMp4_1A3C7F0D)
STUB(SceLibFflMp4_1C8A64C5)
STUB(SceLibFflMp4_22A7E98B)
STUB(SceLibFflMp4_2730E30A)
STUB(SceLibFflMp4_29441994)
STUB(SceLibFflMp4_2A4165C0)
STUB(SceLibFflMp4_2C58D50B)
STUB(SceLibFflMp4_2CDC6F39)
STUB(SceLibFflMp4_2DB26DE3)
STUB(SceLibFflMp4_328755FF)
STUB(SceLibFflMp4_3312CD88)
STUB(SceLibFflMp4_335353AC)
STUB(SceLibFflMp4_36B0CDAA)
STUB(SceLibFflMp4_3D8699A0)
STUB(SceLibFflMp4_40B4C22D)
STUB(SceLibFflMp4_42C873A9)
STUB(SceLibFflMp4_42D28AD0)
STUB(SceLibFflMp4_46FBC6C6)
STUB(SceLibFflMp4_472CA39C)
STUB(SceLibFflMp4_48FF3DD2)
STUB(SceLibFflMp4_4BFF4D4E)
STUB(SceLibFflMp4_54EE5D5E)
STUB(SceLibFflMp4_572D6583)
STUB(SceLibFflMp4_58086C89)
STUB(SceLibFflMp4_5A496A19)
STUB(SceLibFflMp4_5CB3D6CE)
STUB(SceLibFflMp4_5D840AE1)
STUB(SceLibFflMp4_676500FC)
STUB(SceLibFflMp4_70A704DE)
STUB(SceLibFflMp4_72A98D71)
STUB(SceLibFflMp4_774BD938)
STUB(SceLibFflMp4_77576B2A)
STUB(SceLibFflMp4_775F315D)
STUB(SceLibFflMp4_79520F77)
STUB(SceLibFflMp4_7BEFDFBF)
STUB(SceLibFflMp4_7C8751D6)
STUB(SceLibFflMp4_7C960AAF)
STUB(SceLibFflMp4_7DED4377)
STUB(SceLibFflMp4_7E7F4DB3)
STUB(SceLibFflMp4_81059EC0)
STUB(SceLibFflMp4_84406D01)
STUB(SceLibFflMp4_871C4DC4)
STUB(SceLibFflMp4_8E78A238)
STUB(SceLibFflMp4_9034A933)
STUB(SceLibFflMp4_9288DD60)
STUB(SceLibFflMp4_9839C02A)
STUB(SceLibFflMp4_9BB8AC98)
STUB(SceLibFflMp4_9D5FC5DA)
STUB(SceLibFflMp4_9E2BD5AD)
STUB(SceLibFflMp4_9F4E9564)
STUB(SceLibFflMp4_A00798C9)
STUB(SceLibFflMp4_A07F0052)
STUB(SceLibFflMp4_A1733005)
STUB(SceLibFflMp4_A2217072)
STUB(SceLibFflMp4_A80BA97D)
STUB(SceLibFflMp4_B01C79BD)
STUB(SceLibFflMp4_B04E1C63)
STUB(SceLibFflMp4_B5D78F05)
STUB(SceLibFflMp4_B7C8338D)
STUB(SceLibFflMp4_B9807A53)
STUB(SceLibFflMp4_C3B2C306)
STUB(SceLibFflMp4_C511A702)
STUB(SceLibFflMp4_C9EE214F)
STUB(SceLibFflMp4_CAE72A8B)
STUB(SceLibFflMp4_CC11CF8F)
STUB(SceLibFflMp4_CE386C64)
STUB(SceLibFflMp4_D23AFBF8)
STUB(SceLibFflMp4_D8280218)
STUB(SceLibFflMp4_DD258273)
STUB(SceLibFflMp4_E09A441F)
STUB(SceLibFflMp4_E555CACB)
STUB(SceLibFflMp4_EB3B02C1)
STUB(SceLibFflMp4_EE02284D)
STUB(SceLibFflMp4_EE5A519C)
STUB(SceLibFflMp4_EF8CAEEE)
STUB(SceLibFflMp4_F0D67EDC)
STUB(SceLibFflMp4_F0EB0865)
STUB(SceLibFflMp4_F21FB3F6)
STUB(SceLibFflMp4_F2EBD648)
STUB(SceLibFflMp4_F71B1B43)
STUB(SceLibFflMp4_F88C3AEB)
STUB(SceLibFflMp4_F95B7303)
STUB(SceLibFflMp4_FB5E01A5)
STUB(SceLibFflMp4_FEF63A80)
