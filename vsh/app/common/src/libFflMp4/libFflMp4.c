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

typedef struct FflMp4DrefInfo {
	uint32_t type;			/* +0x00 'url ' or 'urn ' */
	uint32_t name_size;		/* +0x04 */
	uint32_t location_size;		/* +0x08 */
} FflMp4DrefInfo; /* 0x0C */

typedef struct FflMp4VisualEntryInfo {
	uint32_t kind;			/* +0x00 */
	uint32_t format;		/* +0x04 */
	uint32_t data_ref_index;	/* +0x08 */
	uint16_t width;			/* +0x0C */
	uint16_t height;		/* +0x0E */
	uint16_t horiz_res_int;		/* +0x10 */
	uint16_t horiz_res_frac;	/* +0x12 */
	uint16_t vert_res_int;		/* +0x14 */
	uint16_t vert_res_frac;		/* +0x16 */
	uint16_t frame_count;		/* +0x18 */
	uint8_t compressor_name[32];	/* +0x1A */
	uint16_t depth;			/* +0x3A */
} FflMp4VisualEntryInfo; /* 0x3C */

typedef struct FflMp4DecoderConfigInfo {
	uint8_t object_type_indication;	/* +0x00 */
	uint8_t stream_type;		/* +0x01 */
	uint8_t up_stream;		/* +0x02 */
	uint32_t buffer_size_db;	/* +0x04 */
	uint32_t max_bitrate;		/* +0x08 */
	uint32_t avg_bitrate;		/* +0x0C */
	uint32_t dsi_size;		/* +0x10 */
} FflMp4DecoderConfigInfo; /* 0x14 */

/* one MDST entry, as Ff4NodeTriple */
typedef struct FflMp4MdstInfo {
	uint32_t a;			/* +0x00 */
	uint32_t b;			/* +0x04 */
	uint32_t c;			/* +0x08 */
} FflMp4MdstInfo; /* 0x0C */

typedef struct FflMp4ElstInfo {
	uint64_t segment_duration;	/* +0x00 */
	int64_t media_time;		/* +0x08 */
	int16_t media_rate_integer;	/* +0x10 */
	int16_t media_rate_fraction;	/* +0x12 */
} FflMp4ElstInfo; /* 0x18 */

typedef struct FflMp4AudioEntryInfo {
	uint32_t kind;			/* +0x00 */
	uint32_t format;		/* +0x04 */
	uint32_t data_ref_index;	/* +0x08 */
	uint16_t channel_count;		/* +0x0C */
	uint16_t sample_size;		/* +0x0E */
	uint16_t sample_rate_int;	/* +0x10 */
	uint16_t sample_rate_frac;	/* +0x12 */
} FflMp4AudioEntryInfo; /* 0x14 */

typedef struct FflMp4GrapEntryInfo {
	uint32_t kind;			/* +0x00 */
	uint32_t format;		/* +0x04 */
	uint32_t data_ref_index;	/* +0x08 */
	uint16_t graphics_type;		/* +0x0C */
	uint16_t width;			/* +0x0E */
	uint16_t height;		/* +0x10 */
	uint16_t horiz_res_int;		/* +0x12 */
	uint16_t horiz_res_frac;	/* +0x14 */
	uint16_t vert_res_int;		/* +0x16 */
	uint16_t vert_res_frac;		/* +0x18 */
	uint16_t frame_count;		/* +0x1A */
	uint16_t depth;			/* +0x1C */
	uint8_t flags;			/* +0x1E */
} FflMp4GrapEntryInfo; /* 0x20 */

typedef struct FflMp4SimpleEntryInfo {
	uint32_t kind;			/* +0x00 */
	uint32_t format;		/* +0x04 */
	uint32_t data_ref_index;	/* +0x08 */
} FflMp4SimpleEntryInfo; /* 0x0C */

typedef struct FflMp4AvcConfigInfo {
	uint8_t configuration_version;	/* +0x00 */
	uint8_t profile_indication;	/* +0x01 */
	uint8_t profile_compatibility;	/* +0x02 */
	uint8_t level_indication;	/* +0x03 */
	uint8_t length_size_minus_one;	/* +0x04 */
	uint32_t sps_count;		/* +0x08 */
	uint32_t pps_count;		/* +0x0C */
} FflMp4AvcConfigInfo; /* 0x10 */

/* one sample and the rest of its chunk */
typedef struct FflMp4OdInfo {
	uint16_t od_id;			/* +0x00 */
	uint32_t es_id;			/* +0x04 first ES_ID_Ref */
	uint32_t ipmp_ptr_count;	/* +0x08 */
} FflMp4OdInfo; /* 0x0C */

typedef struct FflMp4IpmpInfo {
	uint8_t id;			/* +0x00 */
	uint16_t type;			/* +0x02 */
	uint32_t data_size;		/* +0x04 */
} FflMp4IpmpInfo; /* 0x08 */

typedef struct FflMp4UuidChildInfo {
	uint32_t type;			/* +0x00 */
	VuMp4Range box;			/* +0x08 */
	VuMp4Range payload;		/* +0x18 */
} FflMp4UuidChildInfo; /* 0x28 */

typedef struct FflMp4BoxInfo {
	VuMp4Range box;			/* +0x00 */
	VuMp4Range payload;		/* +0x10 */
} FflMp4BoxInfo; /* 0x20 */

typedef struct FflMp4UuidInfo {
	VuMp4Range box;			/* +0x00 */
	VuMp4Range payload;		/* +0x10 */
	uint32_t usertype[4];		/* +0x20 */
} FflMp4UuidInfo; /* 0x30 */

#define FFLMP4_SET_TRACK_DURATION	1
#define FFLMP4_SET_CACHE_PERCENT	2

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

/* close a list of MTSM entries */
int SceLibFflMp4_48FF3DD2(FflMp4File *file, FflMp4MtsmList *list)
{
	if (file != NULL)
		fflmp4_free_mtsm_list(file->ctx, list);
	return VUMP4_OK;
}

/* read every MTSM box of the movie */
int SceLibFflMp4_7E7F4DB3(FflMp4File *file, FflMp4MtsmList **out_list)
{
	FflMp4UuidChild *mtsm = NULL;
	FflMp4MtsmList *list = NULL;
	uint32_t count = 0;
	uint32_t i;
	int ret;

	if (file == NULL || out_list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (file->info.moov.usmt.payload.offset == 0) {
		ret = VUMP4_ERR_NOT_FOUND;
	} else {
		ret = fflmp4_count_uuid_children(file->info.moov.usmt.head, FFLMP4_BOX_MTSM, &count);
		if (ret == VUMP4_OK) {
			list = vump4_pool_alloc(file->ctx, 1, sizeof(FflMp4MtsmList));
			if (list == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
			} else {
				for (i = 1; i <= count; i++) {
					ret = fflmp4_get_usmt_child(&file->info.moov, 0, FFLMP4_BOX_MTSM, i, &mtsm);
					if (ret != VUMP4_OK)
						break;
					if (mtsm == NULL) {
						ret = VUMP4_ERR_INTERNAL;
						break;
					}
					ret = fflmp4_read_mtsm(file->ctx, file->io, mtsm->data.offset,
							       mtsm->data.size, list);
					if (ret != VUMP4_OK)
						break;
				}
				if (ret == VUMP4_OK) {
					*out_list = list;
					list = NULL;
				}
			}
		}
	}
	if (file != NULL)
		fflmp4_free_mtsm_list(file->ctx, list);
	return ret;
}

/* number of entries in an MTSM list */
int SceLibFflMp4_7C960AAF(FflMp4File *file, FflMp4MtsmList *list, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = fflmp4_count_mtsm_entries(list->head, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* MTHD of MTSM entry `index` */
int SceLibFflMp4_42D28AD0(FflMp4File *file, FflMp4MtsmList *list, uint32_t index,
			  FflMp4MtsmHeader *out)
{
	FflMp4MtsmEntry *entry;
	FflMp4MtsmHeader *mthd;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			mthd = entry->mthd;
			if (mthd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				vump4_memset(file->ctx, out, 0, sizeof(*out));
				out->creation_time = mthd->creation_time;
				out->modification_time = mthd->modification_time;
				out->mtsm_id = mthd->mtsm_id;
			}
		}
	}
	return ret;
}

/* number of data references of MTSM entry `index` */
int SceLibFflMp4_1C8A64C5(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t *out_count)
{
	FflMp4MtsmEntry *entry;
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	count = 0;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (entry->dref == NULL) {
			ret = VUMP4_ERR_NOT_FOUND;
		} else {
			ret = ff4_count_dref_list((const Ff4DrefEntry *)entry->dref->head, &count);
			if (ret == VUMP4_OK)
				*out_count = count;
		}
	}
	return ret;
}

/* type and string sizes of data reference `dref_index` of MTSM entry `index` */
int SceLibFflMp4_676500FC(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t dref_index,
			  FflMp4DrefInfo *out)
{
	FflMp4MtsmEntry *entry;
	VuMp4DrefEntry *dref;
	uint32_t name_size;
	uint32_t location_size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || dref_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	dref = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret != VUMP4_OK)
		return ret;
	if (entry == NULL)
		return VUMP4_ERR_INTERNAL;
	if (entry->dref == NULL)
		return VUMP4_ERR_NOT_FOUND;
	ret = ff4_get_dref_at((Ff4DrefEntry *)entry->dref->head, dref_index, (Ff4DrefEntry **)&dref);
	if (ret != VUMP4_OK)
		return ret;
	if (dref == NULL)
		return VUMP4_ERR_NOT_FOUND;
	switch (dref->type) {
	case FOURCC_URL:
		name_size = 0;
		location_size = (uint32_t)dref->str1.size;
		break;
	case FOURCC_URN:
		name_size = (uint32_t)dref->str1.size;
		location_size = (uint32_t)dref->str2.size;
		break;
	default:
		location_size = 0;
		name_size = 0;
		break;
	}
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->type = dref->type;
	out->name_size = name_size;
	out->location_size = location_size;
	return ret;
}

/* name of urn data reference `dref_index` of MTSM entry `index` */
int SceLibFflMp4_79520F77(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t dref_index,
			  uint32_t buf_size, void *buf)
{
	FflMp4MtsmEntry *entry;
	VuMp4DrefEntry *dref;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || dref_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	dref = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (entry->dref == NULL) {
			ret = VUMP4_ERR_NOT_FOUND;
		} else {
			ret = ff4_get_dref_at((Ff4DrefEntry *)entry->dref->head, dref_index,
					      (Ff4DrefEntry **)&dref);
			if (ret == VUMP4_OK) {
				if (dref == NULL) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else if (dref->type != FOURCC_URN) {
					ret = VUMP4_ERR_UNSUPPORTED;
				} else {
					size = dref->str1.size;
					if (size == 0) {
						ret = VUMP4_ERR_NOT_FOUND;
					} else if (buf_size < size) {
						ret = VUMP4_ERR_INVALID_ARG;
					} else {
						vump4_memset(file->ctx, buf, 0, buf_size);
						vump4_memcpy(file->ctx, buf, buf_size, dref->str1.data, size);
					}
				}
			}
		}
	}
	return ret;
}

/* location of data reference `dref_index` of MTSM entry `index` */
int SceLibFflMp4_18B5EFEC(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t dref_index,
			  uint32_t buf_size, void *buf)
{
	FflMp4MtsmEntry *entry;
	VuMp4DrefEntry *dref;
	const void *location;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || dref_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	dref = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret != VUMP4_OK)
		return ret;
	if (entry == NULL)
		return VUMP4_ERR_INTERNAL;
	if (entry->dref == NULL)
		return VUMP4_ERR_NOT_FOUND;
	ret = ff4_get_dref_at((Ff4DrefEntry *)entry->dref->head, dref_index, (Ff4DrefEntry **)&dref);
	if (ret != VUMP4_OK)
		return ret;
	if (dref == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (dref->type != FOURCC_URN && dref->type != FOURCC_URL)
		return VUMP4_ERR_UNSUPPORTED;
	switch (dref->type) {
	case FOURCC_URL:
		location = dref->str1.data;
		size = dref->str1.size;
		break;
	case FOURCC_URN:
		location = dref->str2.data;
		size = dref->str2.size;
		break;
	default:
		location = NULL;
		size = 0;
		break;
	}
	if (size == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (buf_size < size)
		return VUMP4_ERR_INVALID_ARG;
	vump4_memset(file->ctx, buf, 0, buf_size);
	vump4_memcpy(file->ctx, buf, buf_size, location, size);
	return ret;
}

/* number of sample entries of MTSM entry `index` */
int SceLibFflMp4_1892B1CA(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t *out_count)
{
	FflMp4MtsmEntry *entry;
	FflMp4SampleDescList *stsd;
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	count = 0;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			stsd = entry->stsd;
			if (stsd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = fflmp4_count_sample_entries(stsd->head, &count);
				if (ret == VUMP4_OK)
					*out_count = count;
			}
		}
	}
	return ret;
}

/* visual sample entry `entry_index` of MTSM entry `index` */
int SceLibFflMp4_7C8751D6(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t entry_index,
			  FflMp4VisualEntryInfo *out)
{
	FflMp4MtsmEntry *entry;
	FflMp4SampleDescList *stsd;
	FflMp4SampleEntry *sample;
	int ret;

	if (file == NULL || list == NULL || index == 0 || entry_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	sample = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			stsd = entry->stsd;
			if (stsd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = fflmp4_get_sample_entry(stsd->head, entry_index, &sample);
				if (ret == VUMP4_OK) {
					if (sample->kind == FFLMP4_ENTRY_VISUAL || sample->kind == FFLMP4_ENTRY_AVC) {
						vump4_memset(file->ctx, out, 0, sizeof(*out));
						out->kind = sample->kind;
						out->format = sample->format;
						out->data_ref_index = sample->u.video.data_ref_index;
						out->width = sample->u.video.width;
						out->height = sample->u.video.height;
						out->horiz_res_int = (uint16_t)(sample->u.video.horiz_res >> 16);
						out->horiz_res_frac = (uint16_t)sample->u.video.horiz_res;
						out->vert_res_int = (uint16_t)(sample->u.video.vert_res >> 16);
						out->vert_res_frac = (uint16_t)sample->u.video.vert_res;
						out->frame_count = sample->u.video.frame_count;
						vump4_memcpy(file->ctx, out->compressor_name,
							     sizeof(out->compressor_name),
							     sample->u.video.compressor_name,
							     sizeof(sample->u.video.compressor_name));
						out->depth = sample->u.video.depth;
					} else {
						ret = VUMP4_ERR_UNSUPPORTED;
					}
				}
			}
		}
	}
	return ret;
}

/* size of the ES descriptor of visual sample entry `entry_index` of MTSM entry `index` */
int SceLibFflMp4_2730E30A(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t entry_index,
			  uint32_t *out_size)
{
	FflMp4MtsmEntry *entry;
	FflMp4SampleDescList *stsd;
	FflMp4SampleEntry *sample;
	int ret;

	if (file == NULL || list == NULL || index == 0 || entry_index == 0 || out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	sample = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			stsd = entry->stsd;
			if (stsd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = fflmp4_get_sample_entry(stsd->head, entry_index, &sample);
				if (ret == VUMP4_OK) {
					if (sample->kind == FFLMP4_ENTRY_VISUAL)
						*out_size = (uint32_t)sample->u.video.config.esds.raw_size;
					else
						ret = VUMP4_ERR_UNSUPPORTED;
				}
			}
		}
	}
	return ret;
}

/* ES descriptor of visual sample entry `entry_index` of MTSM entry `index` */
int SceLibFflMp4_5A496A19(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t entry_index,
			  uint32_t buf_size, void *buf)
{
	FflMp4MtsmEntry *entry;
	FflMp4SampleDescList *stsd;
	FflMp4SampleEntry *sample;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || entry_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	sample = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			stsd = entry->stsd;
			if (stsd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = fflmp4_get_sample_entry(stsd->head, entry_index, &sample);
				if (ret == VUMP4_OK) {
					if (sample->kind == FFLMP4_ENTRY_VISUAL) {
						size = sample->u.video.config.esds.raw_size;
						if (size == 0) {
							ret = VUMP4_ERR_NOT_FOUND;
						} else if (buf_size < size) {
							ret = VUMP4_ERR_INVALID_ARG;
						} else {
							vump4_memset(file->ctx, buf, 0, buf_size);
							vump4_memcpy(file->ctx, buf, buf_size,
								     sample->u.video.config.esds.raw_data, size);
						}
					} else {
						ret = VUMP4_ERR_UNSUPPORTED;
					}
				}
			}
		}
	}
	return ret;
}

/* decoder config of visual sample entry `entry_index` of MTSM entry `index` */
int SceLibFflMp4_9D5FC5DA(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t entry_index,
			  FflMp4DecoderConfigInfo *out)
{
	FflMp4MtsmEntry *entry;
	FflMp4SampleDescList *stsd;
	FflMp4SampleEntry *sample;
	VuMp4DecoderConfig *dec;
	uint64_t dsi_size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || entry_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	sample = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			stsd = entry->stsd;
			if (stsd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = fflmp4_get_sample_entry(stsd->head, entry_index, &sample);
				if (ret == VUMP4_OK) {
					if (sample->kind == FFLMP4_ENTRY_VISUAL) {
						dec = sample->u.video.config.esds.dec_cfg;
						if (dec == NULL) {
							ret = VUMP4_ERR_NOT_FOUND;
						} else {
							dsi_size = sample->u.video.config.esds.dsi_size;
							vump4_memset(file->ctx, out, 0, sizeof(*out));
							out->object_type_indication = dec->object_type_indication;
							out->stream_type = dec->stream_type;
							out->up_stream = dec->up_stream;
							out->buffer_size_db = dec->buffer_size_db;
							out->max_bitrate = dec->max_bitrate;
							out->avg_bitrate = dec->avg_bitrate;
							out->dsi_size = (uint32_t)dsi_size;
						}
					} else {
						ret = VUMP4_ERR_UNSUPPORTED;
					}
				}
			}
		}
	}
	return ret;
}

/* decoder specific info of visual sample entry `entry_index` of MTSM entry `index` */
int SceLibFflMp4_F0D67EDC(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t entry_index,
			  uint32_t buf_size, void *buf)
{
	FflMp4MtsmEntry *entry;
	FflMp4SampleDescList *stsd;
	FflMp4SampleEntry *sample;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || entry_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	sample = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			stsd = entry->stsd;
			if (stsd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = fflmp4_get_sample_entry(stsd->head, entry_index, &sample);
				if (ret == VUMP4_OK) {
					if (sample->kind == FFLMP4_ENTRY_VISUAL) {
						size = sample->u.video.config.esds.dsi_size;
						if (size == 0) {
							ret = VUMP4_ERR_NOT_FOUND;
						} else if (buf_size < size) {
							ret = VUMP4_ERR_INVALID_ARG;
						} else {
							vump4_memset(file->ctx, buf, 0, buf_size);
							vump4_memcpy(file->ctx, buf, buf_size,
								     sample->u.video.config.esds.dsi_data, size);
						}
					} else {
						ret = VUMP4_ERR_UNSUPPORTED;
					}
				}
			}
		}
	}
	return ret;
}

/* number of protection schemes of sample entry `entry_index` of MTSM entry `index` */
int SceLibFflMp4_72A98D71(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t entry_index,
			  uint32_t *out_count)
{
	FflMp4MtsmEntry *entry;
	FflMp4SampleDescList *stsd;
	FflMp4SampleEntry *sample;
	FflMp4SinfNode *sinf_head;
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || index == 0 || entry_index == 0 || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	sample = NULL;
	count = 0;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			stsd = entry->stsd;
			if (stsd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = fflmp4_get_sample_entry(stsd->head, entry_index, &sample);
				if (ret == VUMP4_OK) {
					if (sample->kind == FFLMP4_ENTRY_VISUAL || sample->kind == FFLMP4_ENTRY_META) {
						if (sample->kind == FFLMP4_ENTRY_VISUAL)
							sinf_head = sample->u.video.sinf_head;
						else
							sinf_head = sample->u.meta.sinf_head;
						ret = vump4_count_elst((VuMp4ElstEntry *)sinf_head, &count);
						if (ret == VUMP4_OK)
							*out_count = count;
					} else {
						ret = VUMP4_ERR_UNSUPPORTED;
					}
				}
			}
		}
	}
	return ret;
}

/* size of protection scheme `sinf_index` of sample entry `entry_index` of MTSM entry `index` */
int SceLibFflMp4_F71B1B43(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t entry_index,
			  uint32_t sinf_index, uint32_t *out_size)
{
	FflMp4MtsmEntry *entry;
	FflMp4SampleDescList *stsd;
	FflMp4SampleEntry *sample;
	FflMp4SinfNode *sinf_head;
	FflMp4SinfNode *sinf;
	int ret;

	if (file == NULL || list == NULL || index == 0 || entry_index == 0 || sinf_index == 0 || out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	sample = NULL;
	sinf = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			stsd = entry->stsd;
			if (stsd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = fflmp4_get_sample_entry(stsd->head, entry_index, &sample);
				if (ret == VUMP4_OK) {
					if (sample->kind == FFLMP4_ENTRY_VISUAL || sample->kind == FFLMP4_ENTRY_META) {
						if (sample->kind == FFLMP4_ENTRY_VISUAL)
							sinf_head = sample->u.video.sinf_head;
						else
							sinf_head = sample->u.meta.sinf_head;
						ret = fflmp4_get_sinf_entry(sinf_head, sinf_index, &sinf);
						if (ret == VUMP4_OK) {
							if (sinf == NULL)
								ret = VUMP4_ERR_INTERNAL;
							else
								*out_size = (uint32_t)sinf->raw.size;
						}
					} else {
						ret = VUMP4_ERR_UNSUPPORTED;
					}
				}
			}
		}
	}
	return ret;
}

/* protection scheme `sinf_index` of sample entry `entry_index` of MTSM entry `index` */
int SceLibFflMp4_774BD938(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t entry_index,
			  uint32_t sinf_index, uint32_t buf_size, void *buf)
{
	FflMp4MtsmEntry *entry;
	FflMp4SampleDescList *stsd;
	FflMp4SampleEntry *sample;
	FflMp4SinfNode *sinf_head;
	FflMp4SinfNode *sinf;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || entry_index == 0 || sinf_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	sample = NULL;
	sinf = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			stsd = entry->stsd;
			if (stsd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = fflmp4_get_sample_entry(stsd->head, entry_index, &sample);
				if (ret == VUMP4_OK) {
					if (sample->kind == FFLMP4_ENTRY_VISUAL || sample->kind == FFLMP4_ENTRY_META) {
						if (sample->kind == FFLMP4_ENTRY_VISUAL)
							sinf_head = sample->u.video.sinf_head;
						else
							sinf_head = sample->u.meta.sinf_head;
						ret = fflmp4_get_sinf_entry(sinf_head, sinf_index, &sinf);
						if (ret == VUMP4_OK) {
							if (sinf == NULL) {
								ret = VUMP4_ERR_INTERNAL;
							} else {
								size = sinf->raw.size;
								if (size == 0) {
									ret = VUMP4_ERR_NOT_FOUND;
								} else if (buf_size < size) {
									ret = VUMP4_ERR_INVALID_ARG;
								} else {
									vump4_memset(file->ctx, buf, 0, buf_size);
									vump4_memcpy(file->ctx, buf, buf_size, sinf->raw.data, sinf->raw.size);
								}
							}
						}
					} else {
						ret = VUMP4_ERR_UNSUPPORTED;
					}
				}
			}
		}
	}
	return ret;
}

/* original format of protection scheme `sinf_index` of sample entry `entry_index` of MTSM entry `index` */
int SceLibFflMp4_EE02284D(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t entry_index,
			  uint32_t sinf_index, uint32_t *out_format)
{
	FflMp4MtsmEntry *entry;
	FflMp4SampleDescList *stsd;
	FflMp4SampleEntry *sample;
	FflMp4SinfNode *sinf_head;
	FflMp4SinfNode *sinf;
	uint32_t *frma;
	int ret;

	if (file == NULL || list == NULL || index == 0 || entry_index == 0 || sinf_index == 0 || out_format == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	sample = NULL;
	sinf = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			stsd = entry->stsd;
			if (stsd == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = fflmp4_get_sample_entry(stsd->head, entry_index, &sample);
				if (ret == VUMP4_OK) {
					if (sample->kind == FFLMP4_ENTRY_VISUAL || sample->kind == FFLMP4_ENTRY_META) {
						if (sample->kind == FFLMP4_ENTRY_VISUAL)
							sinf_head = sample->u.video.sinf_head;
						else
							sinf_head = sample->u.meta.sinf_head;
						ret = fflmp4_get_sinf_entry(sinf_head, sinf_index, &sinf);
						if (ret == VUMP4_OK) {
							if (sinf == NULL) {
								ret = VUMP4_ERR_INTERNAL;
							} else {
								frma = sinf->frma;
								if (frma == NULL) {
									ret = VUMP4_ERR_NOT_FOUND;
								} else {
									vump4_memset(file->ctx, out_format, 0, sizeof(*out_format));
									*out_format = *frma;
								}
							}
						}
					} else {
						ret = VUMP4_ERR_UNSUPPORTED;
					}
				}
			}
		}
	}
	return ret;
}

/* number of MDST entries of MTSM entry `index` */
int SceLibFflMp4_77576B2A(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t *out_count)
{
	FflMp4MtsmEntry *entry;
	FflMp4MdstList *mdst;
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	count = 0;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			mdst = entry->mdst;
			if (mdst == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = ff4_count_triple_list(mdst->head, &count);
				if (ret == VUMP4_OK)
					*out_count = count;
			}
		}
	}
	return ret;
}

/* MDST entry `mdst_index` of MTSM entry `index` */
int SceLibFflMp4_84406D01(FflMp4File *file, FflMp4MtsmList *list, uint32_t index, uint32_t mdst_index,
			  FflMp4MdstInfo *out)
{
	FflMp4MtsmEntry *entry;
	FflMp4MdstList *mdst;
	Ff4NodeTriple *node;
	int ret;

	if (file == NULL || list == NULL || index == 0 || mdst_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	entry = NULL;
	node = NULL;
	ret = fflmp4_get_mtsm_entry(list->head, index, &entry);
	if (ret == VUMP4_OK) {
		if (entry == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			mdst = entry->mdst;
			if (mdst == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else {
				ret = ff4_get_triple_at(mdst->head, mdst_index, &node);
				if (ret == VUMP4_OK) {
					if (node == NULL) {
						ret = VUMP4_ERR_NOT_FOUND;
					} else {
						vump4_memset(file->ctx, out, 0, sizeof(*out));
						out->a = node->a;
						out->b = node->b;
						out->c = node->c;
					}
				}
			}
		}
	}
	return ret;
}

/* MDST entry named by pair `pair_index` of the ZPCK table in MTDT entry `index` */
int SceLibFflMp4_7BEFDFBF(FflMp4File *file, FflMp4MtdtList *list, uint32_t index, uint32_t pair_index,
			  FflMp4MtsmList *mtsm, uint32_t *out_mtsm_index, FflMp4MdstInfo *out)
{
	FflMp4MtsmEntry *entry;
	FflMp4MdstList *mdst;
	Ff4NodeTriple *node;
	FflMp4ZpckPair pair;
	uint32_t mtsm_index;
	int ret;

	if (file == NULL || mtsm == NULL || out_mtsm_index == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	node = NULL;
	mtsm_index = 0;
	entry = NULL;
	ret = SceLibFflMp4_6D981B93(file, list, index, pair_index, &pair);
	if (ret == VUMP4_OK) {
		ret = fflmp4_find_mtsm_entry(mtsm->head, pair.first, &entry, &mtsm_index);
		if (ret == VUMP4_OK) {
			if (entry == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				mdst = entry->mdst;
				if (mdst == NULL) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else {
					ret = ff4_get_triple_at(mdst->head, pair.second, &node);
					if (ret == VUMP4_OK) {
						if (node == NULL) {
							ret = VUMP4_ERR_NOT_FOUND;
						} else {
							vump4_memset(file->ctx, out, 0, sizeof(*out));
							out->a = node->a;
							out->b = node->b;
							out->c = node->c;
							*out_mtsm_index = mtsm_index;
						}
					}
				}
			}
		}
	}
	return ret;
}

int SceLibFflMp4_B9807A53(FflMp4File *file, FflMp4TrefList *list)
{
	if (file != NULL)
		fflmp4_free_tref_list(file->ctx, list);
	return VUMP4_OK;
}

/* track references of type `type` of track `track_index` */
int SceLibFflMp4_8E78A238(FflMp4File *file, uint32_t track_index, uint32_t type, FflMp4TrefList **out_list)
{
	FflMp4TrackBoxes *boxes = NULL;
	FflMp4TrefList *list = NULL;
	uint64_t offset;
	uint64_t size;
	int ret;

	if (file == NULL || track_index == 0 || out_list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
		if (ret == VUMP4_OK) {
			if (boxes == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				offset = boxes->tref.offset;
				size = boxes->tref.size;
				if (offset == 0) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else {
					list = vump4_pool_alloc(file->ctx, 1, sizeof(FflMp4TrefList));
					if (list == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
					} else {
						ret = fflmp4_read_tref(file->ctx, file->io, offset, size, type, list);
						if (ret == VUMP4_OK) {
							if (list->head == NULL) {
								ret = VUMP4_ERR_NOT_FOUND;
							} else {
								*out_list = list;
								list = NULL;
							}
						}
					}
				}
			}
		}
	}
	if (file != NULL)
		fflmp4_free_tref_list(file->ctx, list);
	return ret;
}

/* number of track IDs in a track reference list */
int SceLibFflMp4_EB3B02C1(FflMp4File *file, FflMp4TrefList *list, uint32_t *out_count)
{
	Ff4NodeGroup *group;
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	group = list->head;
	if (group == NULL)
		return VUMP4_ERR_INTERNAL;
	count = 0;
	ret = ff4_count_u32_list(group->children, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* track ID `id_index` of a track reference list */
int SceLibFflMp4_22A7E98B(FflMp4File *file, FflMp4TrefList *list, uint32_t id_index, uint32_t *out_id)
{
	Ff4NodeGroup *group;
	Ff4NodeU32 *node;
	int ret;

	if (file == NULL || list == NULL || id_index == 0 || out_id == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		group = list->head;
		if (group == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			node = NULL;
			ret = ff4_get_u32_at(group->children, id_index, &node);
			if (ret == VUMP4_OK) {
				if (node == NULL) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else {
					vump4_memset(file->ctx, out_id, 0, sizeof(*out_id));
					*out_id = node->value;
				}
			}
		}
	}
	return ret;
}

int SceLibFflMp4_0109864F(FflMp4File *file, VuMp4ElstList *list)
{
	if (file != NULL)
		vump4_free_elst_list_box(file->ctx, list);
	return VUMP4_OK;
}

/* edit list of track `track_index` */
int SceLibFflMp4_F0EB0865(FflMp4File *file, uint32_t track_index, VuMp4ElstList **out_list)
{
	FflMp4TrackBoxes *boxes = NULL;
	VuMp4ElstList *list = NULL;
	uint64_t offset;
	uint64_t size;
	uint32_t version;
	uint32_t count;
	int ret;

	if (file == NULL || track_index == 0 || out_list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
		if (ret == VUMP4_OK) {
			if (boxes == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				offset = boxes->elst.offset;
				version = boxes->elst_version_flags >> 24;
				count = boxes->elst_count;
				size = boxes->elst.size;
				if (offset == 0) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else {
					list = vump4_pool_alloc(file->ctx, 1, sizeof(VuMp4ElstList));
					if (list == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
					} else {
						ret = vump4_parse_elst_entries_io(file->ctx, file->io, offset, size,
										  version, count, list);
						if (ret == VUMP4_OK) {
							list->track_index = track_index;
							*out_list = list;
							list = NULL;
						}
					}
				}
			}
		}
	}
	if (file != NULL)
		vump4_free_elst_list_box(file->ctx, list);
	return ret;
}

/* number of edit list entries */
int SceLibFflMp4_9839C02A(FflMp4File *file, VuMp4ElstList *list, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = ff4_count_edit_entry_list((const Ff4EditEntryNode *)list->head, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* edit list entry `elst_index` */
int SceLibFflMp4_9E2BD5AD(FflMp4File *file, VuMp4ElstList *list, uint32_t elst_index, FflMp4ElstInfo *out)
{
	VuMp4ElstEntry *entry;
	int ret;

	if (file == NULL || list == NULL || elst_index == 0 || out == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		entry = NULL;
		ret = vump4_get_elst_nth(list->head, elst_index, &entry);
		if (ret == VUMP4_OK) {
			if (entry == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				vump4_memset(file->ctx, out, 0, sizeof(*out));
				out->segment_duration = entry->segment_duration;
				out->media_time = entry->media_time;
				out->media_rate_integer = entry->media_rate_integer;
				out->media_rate_fraction = entry->media_rate_fraction;
			}
		}
	}
	return ret;
}

int SceLibFflMp4_5D840AE1(FflMp4File *file, VuMp4DrefList *list)
{
	if (file != NULL)
		vump4_free_dref_list_box(file->ctx, list);
	return VUMP4_OK;
}

/* data references of track `track_index` */
int SceLibFflMp4_54EE5D5E(FflMp4File *file, uint32_t track_index, VuMp4DrefList **out_list)
{
	FflMp4TrackBoxes *boxes = NULL;
	VuMp4DrefList *list = NULL;
	uint64_t offset;
	uint64_t size;
	uint32_t count;
	int ret;

	if (file == NULL || track_index == 0 || out_list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
		if (ret == VUMP4_OK) {
			if (boxes == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				offset = boxes->dref.offset;
				size = boxes->dref.size;
				count = boxes->dref_count;
				if (offset == 0) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else {
					list = vump4_pool_alloc(file->ctx, 1, sizeof(VuMp4DrefList));
					if (list == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
					} else {
						ret = vump4_parse_dref_entries_io(file->ctx, file->io, offset, size,
										  count, list);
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
		vump4_free_dref_list_box(file->ctx, list);
	return ret;
}

/* number of data references */
int SceLibFflMp4_4BFF4D4E(FflMp4File *file, VuMp4DrefList *list, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = ff4_count_dref_list((const Ff4DrefEntry *)list->head, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* type and string sizes of data reference `dref_index` */
int SceLibFflMp4_3312CD88(FflMp4File *file, VuMp4DrefList *list, uint32_t dref_index, FflMp4DrefInfo *out)
{
	VuMp4DrefEntry *dref;
	uint32_t name_size;
	uint32_t location_size;
	int ret;

	if (file == NULL || list == NULL || dref_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	dref = NULL;
	ret = ff4_get_dref_at((Ff4DrefEntry *)list->head, dref_index, (Ff4DrefEntry **)&dref);
	if (ret != VUMP4_OK)
		return ret;
	if (dref == NULL)
		return VUMP4_ERR_NOT_FOUND;
	switch (dref->type) {
	case FOURCC_URL:
		name_size = 0;
		location_size = (uint32_t)dref->str1.size;
		break;
	case FOURCC_URN:
		name_size = (uint32_t)dref->str1.size;
		location_size = (uint32_t)dref->str2.size;
		break;
	default:
		location_size = 0;
		name_size = 0;
		break;
	}
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->type = dref->type;
	out->name_size = name_size;
	out->location_size = location_size;
	return ret;
}

/* name of urn data reference `dref_index` */
int SceLibFflMp4_FB5E01A5(FflMp4File *file, VuMp4DrefList *list, uint32_t dref_index, uint32_t buf_size,
			  void *buf)
{
	VuMp4DrefEntry *dref;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || dref_index == 0 || buf == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		dref = NULL;
		ret = ff4_get_dref_at((Ff4DrefEntry *)list->head, dref_index, (Ff4DrefEntry **)&dref);
		if (ret == VUMP4_OK) {
			if (dref == NULL) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else if (dref->type != FOURCC_URN) {
				ret = VUMP4_ERR_UNSUPPORTED;
			} else {
				size = dref->str1.size;
				if (size == 0) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else if (buf_size < size) {
					ret = VUMP4_ERR_INVALID_ARG;
				} else {
					vump4_memset(file->ctx, buf, 0, buf_size);
					vump4_memcpy(file->ctx, buf, buf_size, dref->str1.data, size);
				}
			}
		}
	}
	return ret;
}

/* location of data reference `dref_index` */
int SceLibFflMp4_9F4E9564(FflMp4File *file, VuMp4DrefList *list, uint32_t dref_index, uint32_t buf_size,
			  void *buf)
{
	VuMp4DrefEntry *dref;
	const void *location;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || dref_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	dref = NULL;
	ret = ff4_get_dref_at((Ff4DrefEntry *)list->head, dref_index, (Ff4DrefEntry **)&dref);
	if (ret != VUMP4_OK)
		return ret;
	if (dref == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (dref->type != FOURCC_URN && dref->type != FOURCC_URL)
		return VUMP4_ERR_UNSUPPORTED;
	switch (dref->type) {
	case FOURCC_URL:
		location = dref->str1.data;
		size = dref->str1.size;
		break;
	case FOURCC_URN:
		location = dref->str2.data;
		size = dref->str2.size;
		break;
	default:
		location = NULL;
		size = 0;
		break;
	}
	if (size == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (buf_size < size)
		return VUMP4_ERR_INVALID_ARG;
	vump4_memset(file->ctx, buf, 0, buf_size);
	vump4_memcpy(file->ctx, buf, buf_size, location, size);
	return ret;
}

int SceLibFflMp4_9BB8AC98(FflMp4File *file, FflMp4SampleDescList *list)
{
	if (file != NULL)
		fflmp4_free_sample_desc_list(file->ctx, list);
	return VUMP4_OK;
}

/* sample descriptions of track `track_index` */
int SceLibFflMp4_B01C79BD(FflMp4File *file, uint32_t track_index, FflMp4SampleDescList **out_list)
{
	FflMp4Track *track = NULL;
	FflMp4TrackBoxes *boxes = NULL;
	FflMp4SampleDescList *list = NULL;
	uint64_t offset;
	uint64_t size;
	uint32_t count;
	uint32_t handler_type;
	int ret;

	if (file == NULL || track_index == 0 || out_list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
		if (ret == VUMP4_OK) {
			if (boxes == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				offset = boxes->stsd.offset;
				size = boxes->stsd.size;
				count = boxes->stsd_count;
				if (offset == 0) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else {
					ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
					if (ret == VUMP4_OK) {
						if (track == NULL) {
							ret = VUMP4_ERR_INTERNAL;
						} else {
							handler_type = track->handler_type;
							list = vump4_pool_alloc(file->ctx, 1, sizeof(FflMp4SampleDescList));
							if (list == NULL) {
								ret = VUMP4_ERR_NO_MEMORY;
							} else {
								ret = fflmp4_read_sample_entries(file->ctx, file->io, offset, size,
												 handler_type, count, list);
								if (ret == VUMP4_OK) {
									list->track_index = track_index;
									*out_list = list;
									list = NULL;
								}
							}
						}
					}
				}
			}
		}
	}
	if (file != NULL)
		fflmp4_free_sample_desc_list(file->ctx, list);
	return ret;
}

/* number of sample descriptions */
int SceLibFflMp4_A2217072(FflMp4File *file, FflMp4SampleDescList *list, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = fflmp4_count_sample_entries(list->head, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* visual sample description `entry_index` */
int SceLibFflMp4_C511A702(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index, FflMp4VisualEntryInfo *out)
{
	FflMp4Track *track;
	FflMp4SampleEntry *sample;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	track = NULL;
	sample = NULL;
	ret = fflmp4_get_track(file->info.moov.trak_head, list->track_index, &track);
	if (ret != VUMP4_OK)
		return ret;
	if (track == NULL)
		return VUMP4_ERR_INTERNAL;
	if (track->handler_type != FFLMP4_HANDLER_VIDE)
		return VUMP4_ERR_UNSUPPORTED;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret != VUMP4_OK)
		return ret;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->kind = sample->kind;
	out->format = sample->format;
	out->data_ref_index = sample->u.video.data_ref_index;
	out->width = sample->u.video.width;
	out->height = sample->u.video.height;
	out->horiz_res_int = (uint16_t)(sample->u.video.horiz_res >> 16);
	out->horiz_res_frac = (uint16_t)sample->u.video.horiz_res;
	out->vert_res_int = (uint16_t)(sample->u.video.vert_res >> 16);
	out->vert_res_frac = (uint16_t)sample->u.video.vert_res;
	out->frame_count = sample->u.video.frame_count;
	vump4_memcpy(file->ctx, out->compressor_name, sizeof(out->compressor_name),
		     sample->u.video.compressor_name, sizeof(sample->u.video.compressor_name));
	out->depth = sample->u.video.depth;
	return ret;
}

/* audio sample description `entry_index` */
int SceLibFflMp4_B5D78F05(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index, FflMp4AudioEntryInfo *out)
{
	FflMp4Track *track;
	FflMp4SampleEntry *sample;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	track = NULL;
	sample = NULL;
	ret = fflmp4_get_track(file->info.moov.trak_head, list->track_index, &track);
	if (ret != VUMP4_OK)
		return ret;
	if (track == NULL)
		return VUMP4_ERR_INTERNAL;
	if (track->handler_type != FFLMP4_HANDLER_SOUN)
		return VUMP4_ERR_UNSUPPORTED;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret != VUMP4_OK)
		return ret;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->kind = sample->kind;
	out->format = sample->format;
	out->data_ref_index = sample->u.audio.data_ref_index;
	out->channel_count = sample->u.audio.channel_count;
	out->sample_size = sample->u.audio.sample_size;
	out->sample_rate_int = (uint16_t)(sample->u.audio.sample_rate >> 16);
	out->sample_rate_frac = (uint16_t)sample->u.audio.sample_rate;
	return ret;
}

/* graphics sample description `entry_index` */
int SceLibFflMp4_0DB59A35(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index, FflMp4GrapEntryInfo *out)
{
	FflMp4Track *track;
	FflMp4SampleEntry *sample;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	track = NULL;
	sample = NULL;
	ret = fflmp4_get_track(file->info.moov.trak_head, list->track_index, &track);
	if (ret != VUMP4_OK)
		return ret;
	if (track == NULL)
		return VUMP4_ERR_INTERNAL;
	if (track->handler_type != FFLMP4_HANDLER_GRAP)
		return VUMP4_ERR_UNSUPPORTED;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret != VUMP4_OK)
		return ret;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->kind = sample->kind;
	out->format = sample->format;
	out->data_ref_index = sample->u.grap.data_ref_index;
	out->graphics_type = sample->u.grap.graphics_type;
	out->width = sample->u.grap.width;
	out->height = sample->u.grap.height;
	out->horiz_res_int = (uint16_t)(sample->u.grap.horiz_res >> 16);
	out->horiz_res_frac = (uint16_t)sample->u.grap.horiz_res;
	out->vert_res_int = (uint16_t)(sample->u.grap.vert_res >> 16);
	out->vert_res_frac = (uint16_t)sample->u.grap.vert_res;
	out->frame_count = sample->u.grap.frame_count;
	out->depth = sample->u.grap.depth;
	out->flags = sample->u.grap.flags;
	return ret;
}

/* ES sample description `entry_index` */
int SceLibFflMp4_0CC481D9(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index,
			  FflMp4SimpleEntryInfo *out)
{
	FflMp4Track *track;
	FflMp4SampleEntry *sample;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	track = NULL;
	sample = NULL;
	ret = fflmp4_get_track(file->info.moov.trak_head, list->track_index, &track);
	if (ret != VUMP4_OK)
		return ret;
	if (track == NULL)
		return VUMP4_ERR_INTERNAL;
	if (track->handler_type != FFLMP4_HANDLER_ODSM)
		return VUMP4_ERR_UNSUPPORTED;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret != VUMP4_OK)
		return ret;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->kind = sample->kind;
	out->format = sample->format;
	out->data_ref_index = sample->u.simple.data_ref_index;
	return ret;
}

/* size of the ES descriptor of sample description `entry_index` */
int SceLibFflMp4_A00798C9(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index,
			  uint32_t *out_size)
{
	FflMp4SampleEntry *sample;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret != VUMP4_OK)
		return ret;
	if (sample == NULL)
		return VUMP4_ERR_INTERNAL;
	if (sample->kind != FFLMP4_ENTRY_VISUAL && sample->kind != FFLMP4_ENTRY_AUDIO &&
	    sample->kind != FFLMP4_ENTRY_ODSM)
		return VUMP4_ERR_UNSUPPORTED;
	switch (sample->kind) {
	case FFLMP4_ENTRY_VISUAL:
		size = sample->u.video.config.esds.raw_size;
		break;
	case FFLMP4_ENTRY_AUDIO:
		size = sample->u.audio.esds.raw_size;
		break;
	case FFLMP4_ENTRY_ODSM:
		size = sample->u.odsm.esds.raw_size;
		break;
	default:
		size = 0;
		break;
	}
	*out_size = (uint32_t)size;
	return ret;
}

/* ES descriptor of sample description `entry_index` */
int SceLibFflMp4_C9EE214F(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index,
			  uint32_t buf_size, void *buf)
{
	FflMp4SampleEntry *sample;
	const void *data;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret != VUMP4_OK)
		return ret;
	if (sample == NULL)
		return VUMP4_ERR_INTERNAL;
	if (sample->kind != FFLMP4_ENTRY_VISUAL && sample->kind != FFLMP4_ENTRY_AUDIO &&
	    sample->kind != FFLMP4_ENTRY_ODSM)
		return VUMP4_ERR_UNSUPPORTED;
	switch (sample->kind) {
	case FFLMP4_ENTRY_VISUAL:
		data = sample->u.video.config.esds.raw_data;
		size = sample->u.video.config.esds.raw_size;
		break;
	case FFLMP4_ENTRY_AUDIO:
		data = sample->u.audio.esds.raw_data;
		size = sample->u.audio.esds.raw_size;
		break;
	case FFLMP4_ENTRY_ODSM:
		data = sample->u.odsm.esds.raw_data;
		size = sample->u.odsm.esds.raw_size;
		break;
	default:
		data = NULL;
		size = 0;
		break;
	}
	if (size == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (buf_size < size)
		return VUMP4_ERR_INVALID_ARG;
	vump4_memset(file->ctx, buf, 0, buf_size);
	vump4_memcpy(file->ctx, buf, buf_size, data, size);
	return ret;
}

/* decoder config of sample description `entry_index` */
int SceLibFflMp4_0881EF5C(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index,
			  FflMp4DecoderConfigInfo *out)
{
	FflMp4SampleEntry *sample;
	VuMp4DecoderConfig *dec;
	uint64_t dsi_size;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret != VUMP4_OK)
		return ret;
	if (sample == NULL)
		return VUMP4_ERR_INTERNAL;
	if (sample->kind != FFLMP4_ENTRY_VISUAL && sample->kind != FFLMP4_ENTRY_AUDIO &&
	    sample->kind != FFLMP4_ENTRY_ODSM)
		return VUMP4_ERR_UNSUPPORTED;
	switch (sample->kind) {
	case FFLMP4_ENTRY_VISUAL:
		dsi_size = sample->u.video.config.esds.dsi_size;
		dec = sample->u.video.config.esds.dec_cfg;
		break;
	case FFLMP4_ENTRY_AUDIO:
		dsi_size = sample->u.audio.esds.dsi_size;
		dec = sample->u.audio.esds.dec_cfg;
		break;
	case FFLMP4_ENTRY_ODSM:
		dsi_size = sample->u.odsm.esds.dsi_size;
		dec = sample->u.odsm.esds.dec_cfg;
		break;
	default:
		dsi_size = 0;
		dec = NULL;
		break;
	}
	if (dec == NULL)
		return VUMP4_ERR_NOT_FOUND;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->object_type_indication = dec->object_type_indication;
	out->stream_type = dec->stream_type;
	out->up_stream = dec->up_stream;
	out->buffer_size_db = dec->buffer_size_db;
	out->max_bitrate = dec->max_bitrate;
	out->avg_bitrate = dec->avg_bitrate;
	out->dsi_size = (uint32_t)dsi_size;
	return ret;
}

/* decoder specific info of sample description `entry_index` */
int SceLibFflMp4_B7C8338D(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index,
			  uint32_t buf_size, void *buf)
{
	FflMp4SampleEntry *sample;
	const void *data;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret != VUMP4_OK)
		return ret;
	if (sample == NULL)
		return VUMP4_ERR_INTERNAL;
	if (sample->kind != FFLMP4_ENTRY_VISUAL && sample->kind != FFLMP4_ENTRY_AUDIO &&
	    sample->kind != FFLMP4_ENTRY_ODSM)
		return VUMP4_ERR_UNSUPPORTED;
	switch (sample->kind) {
	case FFLMP4_ENTRY_VISUAL:
		data = sample->u.video.config.esds.dsi_data;
		size = sample->u.video.config.esds.dsi_size;
		break;
	case FFLMP4_ENTRY_AUDIO:
		data = sample->u.audio.esds.dsi_data;
		size = sample->u.audio.esds.dsi_size;
		break;
	case FFLMP4_ENTRY_ODSM:
		data = sample->u.odsm.esds.dsi_data;
		size = sample->u.odsm.esds.dsi_size;
		break;
	default:
		data = NULL;
		size = 0;
		break;
	}
	if (size == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (buf_size < size)
		return VUMP4_ERR_INVALID_ARG;
	vump4_memset(file->ctx, buf, 0, buf_size);
	vump4_memcpy(file->ctx, buf, buf_size, data, size);
	return ret;
}

/* AVC decoder configuration of sample description `entry_index` */
int SceLibFflMp4_1981C193(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index, FflMp4AvcConfigInfo *out)
{
	FflMp4SampleEntry *sample;
	FflMp4AvcConfig *avcc;
	uint32_t sps_count;
	uint32_t pps_count;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	sps_count = 0;
	pps_count = 0;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret == VUMP4_OK) {
		if (sample == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (sample->kind == FFLMP4_ENTRY_AVC) {
			ret = ff4_count_buf_list(sample->u.video.config.avcc.sps_head, &sps_count);
			if (ret == VUMP4_OK) {
				ret = ff4_count_buf_list(sample->u.video.config.avcc.pps_head, &pps_count);
				if (ret == VUMP4_OK) {
					vump4_memset(file->ctx, out, 0, sizeof(*out));
					avcc = &sample->u.video.config.avcc;
					out->configuration_version = avcc->configuration_version;
					out->profile_indication = avcc->profile_indication;
					out->profile_compatibility = avcc->profile_compatibility;
					out->level_indication = avcc->level_indication;
					out->length_size_minus_one = avcc->length_size_minus_one;
					out->sps_count = sps_count;
					out->pps_count = pps_count;
				}
			}
		} else {
			ret = VUMP4_ERR_UNSUPPORTED;
		}
	}
	return ret;
}

/* size of SPS `param_index` of AVC sample description `entry_index` */
int SceLibFflMp4_E555CACB(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index, uint32_t param_index, uint32_t *out_size)
{
	FflMp4SampleEntry *sample;
	VuMp4NaluNode *node;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || param_index == 0 || out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	node = NULL;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret == VUMP4_OK) {
		if (sample == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (sample->kind == FFLMP4_ENTRY_AVC) {
			ret = vump4_get_nalu_nth((VuMp4NaluNode *)sample->u.video.config.avcc.sps_head, param_index, &node);
			if (ret == VUMP4_OK) {
				if (node == NULL)
					ret = VUMP4_ERR_INTERNAL;
				else
					*out_size = (uint32_t)node->size;
			}
		} else {
			ret = VUMP4_ERR_UNSUPPORTED;
		}
	}
	return ret;
}

/* size of PPS `param_index` of AVC sample description `entry_index` */
int SceLibFflMp4_2DB26DE3(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index, uint32_t param_index, uint32_t *out_size)
{
	FflMp4SampleEntry *sample;
	VuMp4NaluNode *node;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || param_index == 0 || out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	node = NULL;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret == VUMP4_OK) {
		if (sample == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (sample->kind == FFLMP4_ENTRY_AVC) {
			ret = vump4_get_nalu_nth((VuMp4NaluNode *)sample->u.video.config.avcc.pps_head, param_index, &node);
			if (ret == VUMP4_OK) {
				if (node == NULL)
					ret = VUMP4_ERR_INTERNAL;
				else
					*out_size = (uint32_t)node->size;
			}
		} else {
			ret = VUMP4_ERR_UNSUPPORTED;
		}
	}
	return ret;
}

/* SPS `param_index` of AVC sample description `entry_index` */
int SceLibFflMp4_098F049C(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index, uint32_t param_index,
			  uint32_t buf_size, void *buf)
{
	FflMp4SampleEntry *sample;
	VuMp4NaluNode *node;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || param_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	node = NULL;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret == VUMP4_OK) {
		if (sample == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (sample->kind == FFLMP4_ENTRY_AVC) {
			ret = vump4_get_nalu_nth((VuMp4NaluNode *)sample->u.video.config.avcc.sps_head, param_index, &node);
			if (ret == VUMP4_OK) {
				if (node == NULL) {
					ret = VUMP4_ERR_INTERNAL;
				} else {
					size = node->size;
					if (size == 0) {
						ret = VUMP4_ERR_NOT_FOUND;
					} else if (buf_size < size) {
						ret = VUMP4_ERR_INVALID_ARG;
					} else {
						vump4_memset(file->ctx, buf, 0, buf_size);
						vump4_memcpy(file->ctx, buf, buf_size, node->data, node->size);
					}
				}
			}
		} else {
			ret = VUMP4_ERR_UNSUPPORTED;
		}
	}
	return ret;
}

/* PPS `param_index` of AVC sample description `entry_index` */
int SceLibFflMp4_46FBC6C6(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index, uint32_t param_index,
			  uint32_t buf_size, void *buf)
{
	FflMp4SampleEntry *sample;
	VuMp4NaluNode *node;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || param_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	node = NULL;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret == VUMP4_OK) {
		if (sample == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (sample->kind == FFLMP4_ENTRY_AVC) {
			ret = vump4_get_nalu_nth((VuMp4NaluNode *)sample->u.video.config.avcc.pps_head, param_index, &node);
			if (ret == VUMP4_OK) {
				if (node == NULL) {
					ret = VUMP4_ERR_INTERNAL;
				} else {
					size = node->size;
					if (size == 0) {
						ret = VUMP4_ERR_NOT_FOUND;
					} else if (buf_size < size) {
						ret = VUMP4_ERR_INVALID_ARG;
					} else {
						vump4_memset(file->ctx, buf, 0, buf_size);
						vump4_memcpy(file->ctx, buf, buf_size, node->data, node->size);
					}
				}
			}
		} else {
			ret = VUMP4_ERR_UNSUPPORTED;
		}
	}
	return ret;
}

/* size of the 3D descriptor of AVC sample description `entry_index` */
int SceLibFflMp4_775F315D(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index, uint32_t *out_size)
{
	FflMp4SampleEntry *sample;
	VuMp4BufSlice *uuid;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret == VUMP4_OK) {
		if (sample == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (sample->kind == FFLMP4_ENTRY_AVC) {
			uuid = sample->u.video.uuid_3dds;
			if (uuid != NULL)
				*out_size = (uint32_t)uuid->size;
			else
				ret = VUMP4_ERR_NOT_FOUND;
		} else {
			ret = VUMP4_ERR_UNSUPPORTED;
		}
	}
	return ret;
}

/* 3D descriptor of AVC sample description `entry_index` */
int SceLibFflMp4_871C4DC4(FflMp4File *file, FflMp4SampleDescList *list, uint32_t entry_index,
			  uint32_t buf_size, void *buf)
{
	FflMp4SampleEntry *sample;
	VuMp4BufSlice *uuid;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || entry_index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sample = NULL;
	ret = fflmp4_get_sample_entry(list->head, entry_index, &sample);
	if (ret == VUMP4_OK) {
		if (sample == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else if (sample->kind == FFLMP4_ENTRY_AVC) {
			uuid = sample->u.video.uuid_3dds;
			if (uuid != NULL) {
				size = uuid->size;
				if (size == 0) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else if (buf_size < size) {
					ret = VUMP4_ERR_INVALID_ARG;
				} else {
					vump4_memset(file->ctx, buf, 0, buf_size);
					vump4_memcpy(file->ctx, buf, buf_size, uuid->data, uuid->size);
				}
			} else {
				ret = VUMP4_ERR_NOT_FOUND;
			}
		} else {
			ret = VUMP4_ERR_UNSUPPORTED;
		}
	}
	return ret;
}

/* media time of movie time `time` of track `track_index`, through its edit list */
int SceLibFflMp4_DD258273(FflMp4File *file, uint32_t track_index, VuMp4ElstList *elst, int inclusive,
			  uint64_t time, int *out_empty, uint64_t *out_time)
{
	FflMp4Track *track;
	VuMp4ElstEntry *entry;
	uint64_t start;
	uint64_t media_time;
	uint64_t lookup;
	int empty;
	int ret;

	if (file == NULL || track_index == 0 || out_empty == NULL || out_time == NULL)
		return VUMP4_ERR_INVALID_ARG;
	start = 0;
	media_time = 0;
	entry = NULL;
	track = NULL;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, NULL);
	if (ret != VUMP4_OK)
		return ret;
	if (elst == NULL) {
		ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
		if (ret != VUMP4_OK)
			return ret;
		if (track == NULL)
			return VUMP4_ERR_INTERNAL;
		if (track->mdhd.offset == 0)
			return VUMP4_ERR_FORMAT;
		ret = ff4_rescale_u64(time, file->info.moov.timescale, track->timescale, &media_time);
		if (ret != VUMP4_OK)
			return ret;
		empty = 0;
	} else {
		if (track_index != elst->track_index)
			return VUMP4_ERR_INVALID_ARG;
		lookup = time;
		if (!inclusive) {
			if (time == 0)
				return VUMP4_ERR_NOT_FOUND;
			lookup = time - 1;
		}
		ret = fflmp4_find_elst_entry(elst->head, lookup, &entry, &start);
		if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
			return ret;
		if (entry != NULL && entry->media_time == -1) {
			media_time = 0;
			empty = 1;
		} else {
			ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
			if (ret != VUMP4_OK)
				return ret;
			if (track == NULL)
				return VUMP4_ERR_INTERNAL;
			if (track->mdhd.offset == 0)
				return VUMP4_ERR_FORMAT;
			ret = ff4_rescale_u64(time - start, file->info.moov.timescale, track->timescale,
					      &media_time);
			if (ret != VUMP4_OK)
				return ret;
			if (entry != NULL)
				media_time += entry->media_time;
			empty = 0;
		}
	}
	*out_empty = empty;
	*out_time = media_time;
	return ret;
}

/* sample `sample` of track `track_index`; with `chunk_rest` also the rest of its chunk */
int SceLibFflMp4_3D8699A0(FflMp4File *file, uint32_t track_index, uint32_t sample, int chunk_rest,
			  FflMp4SampleInfo *out)
{
	FflMp4TrackBoxes *boxes;
	FflMp4TrackReader *reader;
	int sync;
	uint32_t stsc_first;
	uint32_t chunks;
	uint32_t stts_first;
	uint32_t last_first;
	uint32_t size;
	uint64_t stts_time;
	uint64_t last_time;
	uint64_t prefix_size;
	uint64_t rest_size;
	FflMp4SampleRun last_run;
	FflMp4SampleRun stts_run;
	FflMp4SampleRun ctts_run;
	uint64_t chunk_offset;
	FflMp4ChunkRun stsc_run;
	uint32_t rest_count;
	uint32_t chunk;
	uint32_t skip;
	uint32_t end;
	uint32_t last;
	uint64_t offset;
	uint64_t rest_duration = 0;
	int ret;

	if (file == NULL || track_index == 0 || sample == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	rest_size = 0;
	prefix_size = 0;
	last_time = 0;
	stts_time = 0;
	last_first = 0;
	chunks = 0;
	stts_first = 0;
	sync = 0;
	stsc_first = 0;
	boxes = NULL;
	reader = NULL;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
	if (ret != VUMP4_OK)
		return ret;
	if (boxes == NULL)
		return VUMP4_ERR_INTERNAL;
	if (boxes->stsz_box.offset == 0)
		return VUMP4_ERR_FORMAT;
	if (boxes->sample_count < sample)
		return VUMP4_ERR_NOT_FOUND;
	ret = fflmp4_get_reader(file, track_index, &reader);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_get_sample_size(file->ctx, file->io, boxes, sample, reader, &size);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_get_stts_run(file->ctx, file->io, boxes, sample, reader, &stts_run, &stts_first,
				  &stts_time);
	if (ret != VUMP4_OK)
		return ret;
	if (boxes->ctts_box.offset != 0) {
		ret = fflmp4_get_ctts_run(file->ctx, file->io, boxes, sample, reader, &ctts_run);
		if (ret != VUMP4_OK)
			return ret;
	} else {
		ctts_run.value = 0;
	}
	if (boxes->stss_box.offset == 0) {
		sync = 1;
	} else if (boxes->stss_count == 0) {
		sync = 0;
	} else {
		ret = fflmp4_is_sync_sample(file->ctx, file->io, boxes, sample, reader, &sync);
		if (ret != VUMP4_OK)
			return ret;
	}
	ret = fflmp4_get_stsc_run(file->ctx, file->io, boxes, sample, reader, &stsc_run, &stsc_first, &chunks);
	if (ret != VUMP4_OK)
		return ret;
	if (stsc_run.first_chunk == 0)
		return VUMP4_ERR_FORMAT;
	chunk = stsc_run.first_chunk;
	if (sample > stsc_first) {
		if (stsc_run.samples_per_chunk == 0)
			return VUMP4_ERR_FORMAT;
		skip = (sample - stsc_first) / stsc_run.samples_per_chunk;
		chunk += skip;
		stsc_first += skip * stsc_run.samples_per_chunk;
	}
	ret = fflmp4_get_chunk_offset(file->ctx, file->io, boxes, chunk, reader, &chunk_offset);
	if (ret != VUMP4_OK)
		return ret;
	offset = chunk_offset;
	if (sample > stsc_first) {
		ret = fflmp4_get_samples_size(file->ctx, file->io, boxes, stsc_first, sample - stsc_first, reader,
					      &prefix_size);
		if (ret != VUMP4_OK)
			return ret;
		offset += prefix_size;
	}
	rest_count = 0;
	if (chunk_rest) {
		rest_count = 0;
		end = stsc_run.samples_per_chunk + stsc_first;
		if (sample < end) {
			ret = fflmp4_get_samples_size(file->ctx, file->io, boxes, sample, end - sample, reader,
						      &rest_size);
			if (ret != VUMP4_OK)
				return ret;
			last = sample + (end - sample);
			rest_count = end - sample;
			if (sample > stts_first)
				stts_time += (sample - stts_first) * stts_run.value;
			ret = fflmp4_get_stts_run(file->ctx, file->io, boxes, last - 1, reader, &last_run,
						  &last_first, &last_time);
			if (ret != VUMP4_OK)
				return ret;
			if (last_first < last)
				last_time += (last - last_first) * last_run.value;
			if (last_time > stts_time)
				rest_duration = last_time - stts_time;
		}
	}
	out->size = size;
	out->offset = offset;
	out->duration = stts_run.value;
	out->sync = sync;
	out->composition_offset = ctts_run.value;
	out->signed_composition = boxes->ctts_box.offset != 0 && boxes->ctts_version == 1;
	out->sample_desc_index = stsc_run.sample_desc_index;
	out->chunk_rest_size = rest_size;
	out->chunk_rest_duration = rest_duration;
	out->chunk_rest_count = rest_count;
	return ret;
}

/* sample of track `track_index` at media time `time` */
int SceLibFflMp4_A1733005(FflMp4File *file, uint32_t track_index, uint64_t time, int inclusive,
			  int *out_sync, uint32_t *out_sample, uint64_t *out_time)
{
	FflMp4TrackBoxes *boxes;
	FflMp4TrackReader *reader;
	uint32_t sample;
	int sync;
	int in_fragments;
	FflMp4SampleRun run;
	uint64_t first_time;
	uint64_t skip;
	int ret;

	if (file == NULL || track_index == 0 || out_sync == NULL || out_sample == NULL || out_time == NULL)
		return VUMP4_ERR_INVALID_ARG;
	sync = 0;
	first_time = 0;
	sample = 0;
	reader = NULL;
	boxes = NULL;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
	if (ret != VUMP4_OK)
		return ret;
	if (boxes == NULL)
		return VUMP4_ERR_INTERNAL;
	ret = fflmp4_is_in_fragments(file, track_index, time, inclusive, &in_fragments);
	if (ret != VUMP4_OK)
		return ret;
	if (in_fragments)
		return VUMP4_ERR_NOT_FOUND;
	ret = fflmp4_get_reader(file, track_index, &reader);
	if (ret != VUMP4_OK)
		return ret;
	if (!inclusive) {
		if (time == 0)
			return VUMP4_ERR_INVALID_ARG;
		time--;
	}
	if (reader->stts.range.table.duration <= time)
		return VUMP4_ERR_NOT_FOUND;
	ret = fflmp4_get_stts_run_at(file->ctx, file->io, boxes, time, reader, &run, &sample, &first_time);
	if (ret != VUMP4_OK)
		return ret;
	if (first_time < time) {
		if (run.value == 0)
			return VUMP4_ERR_FORMAT;
		skip = (time - first_time) / run.value;
		sample += (uint32_t)skip;
		first_time += run.value * (uint32_t)skip;
	}
	if (boxes->stss_box.offset == 0) {
		sync = 1;
	} else if (boxes->stss_count == 0) {
		sync = 0;
	} else {
		ret = fflmp4_is_sync_sample(file->ctx, file->io, boxes, sample, reader, &sync);
		if (ret != VUMP4_OK)
			return ret;
	}
	*out_sync = sync;
	*out_sample = sample;
	*out_time = first_time;
	return ret;
}

/* nearest sync sample after (`forward`) or before sample `sample` of track `track_index` */
int SceLibFflMp4_D8280218(FflMp4File *file, uint32_t track_index, uint32_t sample, int forward,
			  uint32_t *out_sample, uint64_t *out_time)
{
	FflMp4TrackBoxes *boxes;
	FflMp4TrackReader *reader;
	uint32_t first;
	uint32_t target;
	FflMp4SampleRun run;
	uint64_t time;
	int ret;

	if (file == NULL || track_index == 0 || sample == 0 || out_sample == NULL || out_time == NULL)
		return VUMP4_ERR_INVALID_ARG;
	first = 0;
	target = 0;
	time = 0;
	boxes = NULL;
	reader = NULL;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
	if (ret != VUMP4_OK)
		return ret;
	if (boxes == NULL)
		return VUMP4_ERR_INTERNAL;
	if (boxes->stsz_box.offset == 0)
		return VUMP4_ERR_FORMAT;
	if (!forward && sample == 1)
		return VUMP4_ERR_INVALID_ARG;
	if (forward && boxes->sample_count <= sample)
		return VUMP4_ERR_NOT_FOUND;
	if (!forward && boxes->sample_count < sample)
		return VUMP4_ERR_NOT_FOUND;
	ret = fflmp4_get_reader(file, track_index, &reader);
	if (ret != VUMP4_OK)
		return ret;
	if (boxes->stss_box.offset == 0) {
		target = sample - 1;
		if (forward)
			target = sample + 1;
	} else if (boxes->stss_count != 0) {
		ret = fflmp4_find_sync_sample(file->ctx, file->io, boxes, sample, forward, reader, &target);
		if (ret != VUMP4_OK)
			return ret;
	}
	if (target == 0 || target > boxes->sample_count)
		return VUMP4_ERR_NOT_FOUND;
	ret = fflmp4_get_stts_run(file->ctx, file->io, boxes, target, reader, &run, &first, &time);
	if (ret != VUMP4_OK)
		return ret;
	if (first < target)
		time += (target - first) * run.value;
	*out_sample = target;
	*out_time = time;
	return ret;
}

/* number of samples of track `track_index` */
int SceLibFflMp4_9288DD60(FflMp4File *file, uint32_t track_index, uint32_t *out_count)
{
	FflMp4TrackBoxes *boxes;
	int ret;

	if (file == NULL || track_index == 0 || out_count == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		boxes = NULL;
		ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
		if (ret == VUMP4_OK) {
			if (boxes == NULL)
				ret = VUMP4_ERR_INTERNAL;
			else if (boxes->stsz_box.offset == 0)
				ret = VUMP4_ERR_FORMAT;
			else
				*out_count = boxes->sample_count;
		}
	}
	return ret;
}

/* decode time and duration of sample `sample` of track `track_index` */
int SceLibFflMp4_0C1133F9(FflMp4File *file, uint32_t track_index, uint32_t sample, uint64_t *out_time,
			  uint32_t *out_duration)
{
	FflMp4TrackBoxes *boxes;
	FflMp4TrackReader *reader;
	FflMp4SampleRun run;
	uint32_t first;
	uint64_t time;
	int ret;

	if (file == NULL || track_index == 0 || sample == 0 || out_time == NULL || out_duration == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		time = 0;
		reader = NULL;
		first = 0;
		boxes = NULL;
		ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
		if (ret == VUMP4_OK) {
			if (boxes == NULL) {
				ret = VUMP4_ERR_INTERNAL;
			} else {
				ret = fflmp4_get_reader(file, track_index, &reader);
				if (ret == VUMP4_OK) {
					if (boxes->stsz_box.offset == 0) {
						ret = VUMP4_ERR_FORMAT;
					} else if (boxes->sample_count < sample) {
						ret = VUMP4_ERR_NOT_FOUND;
					} else {
						ret = fflmp4_get_stts_run(file->ctx, file->io, boxes, sample, reader, &run,
									  &first, &time);
						if (ret == VUMP4_OK) {
							if (sample > first)
								time += (sample - first) * run.value;
							*out_time = time;
							*out_duration = run.value;
						}
					}
				}
			}
		}
	}
	return ret;
}

int SceLibFflMp4_70A704DE(FflMp4File *file, Ff4MetaDataList *list)
{
	if (file != NULL)
		fflmp4_free_od_list(file->ctx, list);
	return VUMP4_OK;
}

/* object and IPMP descriptors in OD stream sample `sample` of track `track_index` */
int SceLibFflMp4_472CA39C(FflMp4File *file, uint32_t track_index, uint32_t sample, Ff4MetaDataList **out_list)
{
	Ff4MetaDataList *list = NULL;
	FflMp4SampleInfo info;
	int ret;

	if (file == NULL || track_index == 0 || sample == 0 || out_list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		ret = SceLibFflMp4_3D8699A0(file, track_index, sample, 0, &info);
		if (ret == VUMP4_OK) {
			list = vump4_pool_alloc(file->ctx, 1, sizeof(Ff4MetaDataList));
			if (list == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
			} else {
				ret = fflmp4_read_od_cmds(file->ctx, file->io, info.offset, info.size, list);
				if (ret == VUMP4_OK) {
					*out_list = list;
					list = NULL;
				}
			}
		}
	}
	if (file != NULL)
		fflmp4_free_od_list(file->ctx, list);
	return ret;
}

/* number of object descriptors */
int SceLibFflMp4_A07F0052(FflMp4File *file, Ff4MetaDataList *list, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = fflmp4_count_od_entries(list->trefHead, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* object descriptor `od_index` */
int SceLibFflMp4_EF8CAEEE(FflMp4File *file, Ff4MetaDataList *list, uint32_t od_index, FflMp4OdInfo *out)
{
	Ff4TrefEntry *od;
	Ff4NodeU32 *ref;
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || od_index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ref = NULL;
	count = 0;
	od = NULL;
	ret = fflmp4_get_od_entry(list->trefHead, od_index, &od);
	if (ret == VUMP4_OK) {
		if (od == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			ret = fflmp4_get_es_id_ref(od->trackIds, 1, &ref);
			if (ret == VUMP4_OK) {
				if (ref == NULL) {
					ret = VUMP4_ERR_NOT_FOUND;
				} else {
					ret = fflmp4_count_ipmp_ptrs(od->extraIds, &count);
					if (ret == VUMP4_OK) {
						vump4_memset(file->ctx, out, 0, sizeof(*out));
						out->od_id = od->type;
						out->es_id = ref->value;
						out->ipmp_ptr_count = count;
					}
				}
			}
		}
	}
	return ret;
}

/* IPMP descriptor pointer `ptr_index` of object descriptor `od_index` */
int SceLibFflMp4_D23AFBF8(FflMp4File *file, Ff4MetaDataList *list, uint32_t od_index, uint32_t ptr_index,
			  uint8_t *out_id)
{
	Ff4TrefEntry *od;
	Ff4NodeU8 *ptr;
	int ret;

	if (file == NULL || list == NULL || od_index == 0 || ptr_index == 0 || out_id == NULL)
		return VUMP4_ERR_INVALID_ARG;
	od = NULL;
	ptr = NULL;
	ret = fflmp4_get_od_entry(list->trefHead, od_index, &od);
	if (ret == VUMP4_OK) {
		if (od == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			ret = fflmp4_get_ipmp_ptr(od->extraIds, ptr_index, &ptr);
			if (ret == VUMP4_OK) {
				if (ptr == NULL) {
					ret = VUMP4_ERR_INTERNAL;
				} else {
					vump4_memset(file->ctx, out_id, 0, sizeof(*out_id));
					*out_id = ptr->value;
				}
			}
		}
	}
	return ret;
}

/* number of IPMP descriptors */
int SceLibFflMp4_CC11CF8F(FflMp4File *file, Ff4MetaDataList *list, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = fflmp4_count_ipmp_descs(list->dataHead, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* IPMP descriptor `index` */
int SceLibFflMp4_CAE72A8B(FflMp4File *file, Ff4MetaDataList *list, uint32_t index, FflMp4IpmpInfo *out)
{
	Ff4MetaItemNode *desc;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	desc = NULL;
	ret = fflmp4_get_ipmp_desc(list->dataHead, index, &desc);
	if (ret == VUMP4_OK) {
		if (desc == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			vump4_memset(file->ctx, out, 0, sizeof(*out));
			out->id = desc->tag;
			out->type = desc->flags;
			out->data_size = (uint32_t)desc->size;
		}
	}
	return ret;
}

/* data of IPMP descriptor `index` */
int SceLibFflMp4_42C873A9(FflMp4File *file, Ff4MetaDataList *list, uint32_t index, uint32_t buf_size, void *buf)
{
	Ff4MetaItemNode *desc;
	uint64_t size;
	int ret;

	if (file == NULL || list == NULL || index == 0 || buf == NULL)
		return VUMP4_ERR_INVALID_ARG;
	desc = NULL;
	ret = fflmp4_get_ipmp_desc(list->dataHead, index, &desc);
	if (ret == VUMP4_OK) {
		if (desc == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			size = desc->size;
			if (size == 0) {
				ret = VUMP4_ERR_NOT_FOUND;
			} else if (buf_size < size) {
				ret = VUMP4_ERR_INVALID_ARG;
			} else {
				vump4_memset(file->ctx, buf, 0, buf_size);
				vump4_memcpy(file->ctx, buf, buf_size, desc->data, size);
			}
		}
	}
	return ret;
}

/* set a reader option */
int SceLibFflMp4_7DED4377(FflMp4File *file, uint32_t option, const void *param)
{
	if (file == NULL || option == 0 || param == NULL)
		return VUMP4_ERR_INVALID_ARG;
	switch (option) {
	case FFLMP4_SET_TRACK_DURATION:
		return fflmp4_set_track_duration((const FflMp4TrackDuration *)param, file);
	case FFLMP4_SET_CACHE_PERCENT:
		return fflmp4_set_cache_percent((const uint32_t *)param, file);
	default:
		return VUMP4_ERR_INVALID_ARG;
	}
}

/* number of LICI children */
int SceLibFflMp4_2C58D50B(FflMp4File *file, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (file->info.lici.payload.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	count = 0;
	ret = vump4_count_sinf((VuMp4SinfNode *)file->info.lici.head, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* LICI child `index` */
int SceLibFflMp4_29441994(FflMp4File *file, uint32_t index, FflMp4UuidChildInfo *out)
{
	FflMp4UuidChild *child;
	int ret;

	if (file == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (file->info.lici.payload.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	child = NULL;
	ret = fflmp4_get_uuid_child_nth(file->info.lici.head, index, &child);
	if (ret != VUMP4_OK)
		return ret;
	if (child == NULL)
		return VUMP4_ERR_INTERNAL;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->type = child->type;
	out->box = child->box;
	out->payload = child->payload;
	return ret;
}

/* IPMP descriptor that IPMP pointer `ptr_index` of object descriptor `od_index` names */
int SceLibFflMp4_A80BA97D(FflMp4File *file, Ff4MetaDataList *list, uint32_t od_index, uint32_t ptr_index,
			  FflMp4IpmpInfo *out, uint32_t *out_index)
{
	Ff4TrefEntry *od;
	Ff4NodeU8 *ptr;
	Ff4MetaItemNode *desc;
	uint32_t index;
	int ret;

	if (file == NULL || list == NULL || od_index == 0 || ptr_index == 0 || out == NULL || out_index == NULL)
		return VUMP4_ERR_INVALID_ARG;
	desc = NULL;
	index = 0;
	od = NULL;
	ptr = NULL;
	ret = fflmp4_get_od_entry(list->trefHead, od_index, &od);
	if (ret == VUMP4_OK) {
		if (od == NULL) {
			ret = VUMP4_ERR_INTERNAL;
		} else {
			ret = fflmp4_get_ipmp_ptr(od->extraIds, ptr_index, &ptr);
			if (ret == VUMP4_OK) {
				if (ptr == NULL) {
					ret = VUMP4_ERR_INTERNAL;
				} else {
					ret = ff4_find_meta_item_by_tag(list->dataHead, ptr->value, &desc, &index);
					if (ret == VUMP4_OK) {
						if (desc == NULL) {
							ret = VUMP4_ERR_NOT_FOUND;
						} else {
							vump4_memset(file->ctx, out, 0, sizeof(*out));
							out->id = desc->tag;
							out->type = desc->flags;
							out->data_size = (uint32_t)desc->size;
							*out_index = index;
						}
					}
				}
			}
		}
	}
	return ret;
}

int SceLibFflMp4_F88C3AEB(FflMp4File *file, FflMp4UuidList *list)
{
	if (file != NULL)
		fflmp4_free_uuid_list(file->ctx, list);
	return VUMP4_OK;
}

/* scan [offset, offset + size) for uuid boxes */
int SceLibFflMp4_EE5A519C(FflMp4File *file, uint32_t reserved, uint64_t offset, uint64_t size,
			  FflMp4UuidList **out_list)
{
	FflMp4UuidList *list = NULL;
	int ret;

	if (file == NULL || size < 0x18 || out_list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		list = vump4_pool_alloc(file->ctx, 1, sizeof(FflMp4UuidList));
		if (list == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			ret = fflmp4_read_uuid_list(file->ctx, file->io, offset, size, list);
			if (ret == VUMP4_OK) {
				*out_list = list;
				list = NULL;
			}
		}
	}
	if (file != NULL)
		fflmp4_free_uuid_list(file->ctx, list);
	return ret;
}

int SceLibFflMp4_335353AC(FflMp4File *file, FflMp4UuidList *list, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = fflmp4_count_uuid_nodes(list->head, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

int SceLibFflMp4_2CDC6F39(FflMp4File *file, FflMp4UuidList *list, uint32_t index, FflMp4UuidInfo *out)
{
	FflMp4UuidNode *node;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	node = NULL;
	ret = fflmp4_get_uuid_nth(list->head, index, &node);
	if (ret != VUMP4_OK)
		return ret;
	if (node == NULL)
		return VUMP4_ERR_INTERNAL;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->box = node->box;
	out->payload = node->payload;
	vump4_memcpy(file->ctx, out->usertype, sizeof(out->usertype), node->usertype, sizeof(node->usertype));
	return ret;
}

/* the first uuid box of type `usertype` at or after `start` */
int SceLibFflMp4_F95B7303(FflMp4File *file, FflMp4UuidList *list, uint32_t start, const uint32_t *usertype,
			  FflMp4UuidInfo *out, uint32_t *out_index)
{
	FflMp4UuidNode *node;
	uint32_t index;
	int ret;

	if (file == NULL || list == NULL || start == 0 || usertype == NULL || out == NULL || out_index == NULL)
		return VUMP4_ERR_INVALID_ARG;
	node = NULL;
	index = 0;
	ret = fflmp4_find_uuid(list->head, start, usertype, &node, &index);
	if (ret != VUMP4_OK)
		return ret;
	if (node == NULL)
		return VUMP4_ERR_INTERNAL;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->box = node->box;
	out->payload = node->payload;
	vump4_memcpy(file->ctx, out->usertype, sizeof(out->usertype), node->usertype, sizeof(node->usertype));
	*out_index = index;
	return ret;
}

/* moov box */
int SceLibFflMp4_328755FF(FflMp4File *file, FflMp4BoxInfo *out)
{
	int ret = VUMP4_OK;

	if (file == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (file->info.moov.payload.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->box = file->info.moov.box;
	out->payload = file->info.moov.payload;
	return ret;
}

/* trak box of track `track_index` */
int SceLibFflMp4_9034A933(FflMp4File *file, uint32_t track_index, FflMp4BoxInfo *out)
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
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->box = track->box;
	out->payload = track->payload;
	return ret;
}

/* MTSD box */
int SceLibFflMp4_58086C89(FflMp4File *file, FflMp4BoxInfo *out)
{
	int ret = VUMP4_OK;

	if (file == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (file->info.mtsd.payload.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->box = file->info.mtsd.box;
	out->payload = file->info.mtsd.payload;
	return ret;
}

int SceLibFflMp4_1A3C7F0D(FflMp4File *file, VuMp4BoxList *list)
{
	if (file != NULL)
		vump4_free_box_list(file->ctx, list);
	return VUMP4_OK;
}

/* scan [offset, offset + size) for boxes */
int SceLibFflMp4_E09A441F(FflMp4File *file, uint32_t reserved, uint64_t offset, uint64_t size,
			  VuMp4BoxList **out_list)
{
	VuMp4BoxList *list = NULL;
	int ret;

	if (file == NULL || size < 8 || out_list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		list = vump4_pool_alloc(file->ctx, 1, sizeof(VuMp4BoxList));
		if (list == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			ret = vump4_scan_boxes(file->ctx, file->io, offset, size, list);
			if (ret == VUMP4_OK) {
				*out_list = list;
				list = NULL;
			}
		}
	}
	if (file != NULL)
		vump4_free_box_list(file->ctx, list);
	return ret;
}

int SceLibFflMp4_0C4D612A(FflMp4File *file, VuMp4BoxList *list, uint32_t *out_count)
{
	uint32_t count;
	int ret;

	if (file == NULL || list == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	count = 0;
	ret = vump4_count_dref((VuMp4DrefEntry *)list->head, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

int SceLibFflMp4_572D6583(FflMp4File *file, VuMp4BoxList *list, uint32_t index, VuMp4BoxHeader *out)
{
	VuMp4BoxListNode *node;
	int ret;

	if (file == NULL || list == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	node = NULL;
	ret = vump4_get_box_list_nth(list->head, index, &node);
	if (ret != VUMP4_OK)
		return ret;
	if (node == NULL)
		return VUMP4_ERR_INTERNAL;
	vump4_memset(file->ctx, out, 0, sizeof(*out));
	out->type = node->type;
	out->box_offset = node->box_range.offset;
	out->box_size = node->box_range.size;
	out->payload_offset = node->payload_range.offset;
	out->payload_size = node->payload_range.size;
	return ret;
}

/* the sample at `time`, from the moov's sample tables or from the fragments */
int SceLibFflMp4_81059EC0(FflMp4File *file, uint32_t track_index, uint64_t time, int inclusive, int chunk_rest,
			  uint64_t *out_time, FflMp4SampleInfo *out)
{
	FflMp4SampleInfo info;
	uint64_t start = 0;
	uint32_t sample = 0;
	int sync = 0;
	int in_fragments = 0;
	int ret;

	if (file == NULL || track_index == 0 || out_time == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, NULL);
	if (ret != VUMP4_OK)
		return ret;
	ret = fflmp4_is_in_fragments(file, track_index, time, inclusive, &in_fragments);
	if (ret != VUMP4_OK)
		return ret;
	if (in_fragments) {
		ret = fflmp4_release_tables(file, track_index);
		if (ret != VUMP4_OK)
			return ret;
		ret = fflmp4_get_frag_sample(file, track_index, time, inclusive, chunk_rest, &start, &info);
		if (ret != VUMP4_OK)
			return ret;
	} else {
		ret = fflmp4_release_runs(file, track_index);
		if (ret != VUMP4_OK)
			return ret;
		ret = SceLibFflMp4_A1733005(file, track_index, time, inclusive, &sync, &sample, &start);
		if (ret != VUMP4_OK)
			return ret;
		ret = SceLibFflMp4_3D8699A0(file, track_index, sample, chunk_rest, &info);
		if (ret != VUMP4_OK)
			return ret;
	}
	vump4_memcpy(file->ctx, out, sizeof(*out), &info, sizeof(info));
	*out_time = start;
	return ret;
}

/* the time of the sync sample after `time` (`forward`) or before it */
int SceLibFflMp4_06BF5971(FflMp4File *file, uint32_t track_index, uint64_t time, int inclusive, int forward,
			  uint64_t *out_time)
{
	FflMp4TrackBoxes *boxes = NULL;
	FflMp4TrackReader *reader = NULL;
	FflMp4SampleInfo info;
	uint64_t start = 0;
	uint64_t t = 0;
	uint32_t sample = 0;
	int sync = 0;
	int ret;

	if (file == NULL || track_index == 0 || out_time == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
	if (ret != VUMP4_OK)
		return ret;
	if (boxes == NULL)
		return VUMP4_ERR_INTERNAL;
	ret = fflmp4_find_reader(file->readers.head, track_index, &reader);
	if (ret != VUMP4_OK)
		return ret;
	if (reader == NULL)
		return VUMP4_ERR_INTERNAL;
	if (inclusive == 0) {
		if (time == 0)
			return VUMP4_ERR_INVALID_ARG;
		time--;
	}
	if (forward) {
		if (file->info.moov.trex_head == NULL && reader->stts.range.table.duration <= time)
			return VUMP4_ERR_NOT_FOUND;
		ret = SceLibFflMp4_A1733005(file, track_index, time, 1, &sync, &sample, &start);
		if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
			return ret;
		if (ret == VUMP4_OK) {
			if (file->info.moov.trex_head == NULL && boxes->sample_count <= sample)
				return VUMP4_ERR_NOT_FOUND;
			ret = SceLibFflMp4_D8280218(file, track_index, sample, forward, &sample, &t);
			if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
				return ret;
		}
		if (ret == VUMP4_ERR_NOT_FOUND) {
			if (reader->stts.range.table.duration > time) {
				t = reader->stts.range.table.duration;
			} else {
				ret = SceLibFflMp4_81059EC0(file, track_index, time, 1, 0, &t, &info);
				if (ret != VUMP4_OK)
					return ret;
				t += info.duration;
			}
			for (;;) {
				ret = SceLibFflMp4_81059EC0(file, track_index, t, 1, 0, &t, &info);
				if (ret != VUMP4_OK)
					return ret;
				if (info.sync)
					break;
				t += info.duration;
			}
		}
		*out_time = t;
		return ret;
	}
	if (time == 0)
		return VUMP4_ERR_INVALID_ARG;
	if (reader->stts.range.table.duration <= time) {
		if (file->info.moov.trex_head == NULL)
			return VUMP4_ERR_NOT_FOUND;
		ret = SceLibFflMp4_81059EC0(file, track_index, time, 1, 0, &t, &info);
		if (ret != VUMP4_OK)
			return ret;
		for (t--; reader->stts.range.table.duration <= t; t--) {
			ret = SceLibFflMp4_81059EC0(file, track_index, t, 1, 0, &t, &info);
			if (ret != VUMP4_OK)
				return ret;
			if (info.sync) {
				*out_time = t;
				return ret;
			}
		}
	}
	if (reader->stts.range.table.duration <= time) {
		sample = boxes->sample_count;
	} else {
		ret = SceLibFflMp4_A1733005(file, track_index, time, 1, &sync, &sample, &start);
		if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
			return ret;
	}
	if (sample <= 1)
		return VUMP4_ERR_NOT_FOUND;
	ret = SceLibFflMp4_D8280218(file, track_index, sample, forward, &sample, &t);
	if (ret == VUMP4_OK)
		*out_time = t;
	return ret;
}

/* work out a track's duration (`with_frags` 1: up to the end of its fragments) and remember it */
int SceLibFflMp4_36B0CDAA(FflMp4File *file, uint32_t track_index, int with_frags, uint64_t *out_duration)
{
	FflMp4TrackTimes *times = NULL;
	FflMp4TrackBoxes *boxes = NULL;
	FflMp4TrackReader *reader = NULL;
	FflMp4Track *track = NULL;
	FflMp4TfraNode *tfra = NULL;
	uint64_t duration = 0;
	uint64_t frag_duration = 0;
	uint64_t moov_duration = 0;
	uint64_t end = 0;
	int ret;

	if (file == NULL || track_index == 0 || out_duration == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_find_track_times(file->times.list.head, track_index, &times);
	if (ret != VUMP4_OK)
		return ret;
	if (times != NULL) {
		duration = times->duration;
		frag_duration = times->frag_duration;
	} else {
		ret = fflmp4_add_track_times(file->ctx, track_index, &file->times);
		if (ret != VUMP4_OK)
			return ret;
		times = file->times.list.tail;
	}
	ret = fflmp4_find_track_boxes(file->info.moov.boxes_head, track_index, &boxes);
	if (ret != VUMP4_OK)
		return ret;
	if (boxes == NULL)
		return VUMP4_ERR_INTERNAL;
	if (with_frags == 1 && file->info.moov.trex_head != NULL) {
		if (file->info.mfra.head != NULL) {
			ret = fflmp4_get_track(file->info.moov.trak_head, track_index, &track);
			if (ret != VUMP4_OK)
				return ret;
			if (track == NULL)
				return VUMP4_ERR_INTERNAL;
			ret = fflmp4_find_tfra(file->info.mfra.head, track->track_id, &tfra);
			if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
				return ret;
		}
		if (file->info.mfra.head == NULL || (ret == VUMP4_OK && tfra != NULL && tfra->entry_count == 0) ||
		    ret == VUMP4_ERR_NOT_FOUND) {
			ret = fflmp4_release_runs(file, track_index);
			if (ret != VUMP4_OK)
				return ret;
			ret = fflmp4_get_reader(file, track_index, &reader);
			if (ret != VUMP4_OK)
				return ret;
			ret = fflmp4_calc_stts_duration(file->ctx, file->io, boxes, reader, &moov_duration);
			if (ret != VUMP4_OK)
				return ret;
			duration = moov_duration;
		}
		ret = fflmp4_release_tables(file, track_index);
		if (ret != VUMP4_OK)
			return ret;
		ret = fflmp4_find_frag_end(file, track_index, moov_duration, &end);
		if (ret != VUMP4_OK)
			return ret;
		frag_duration = end;
	} else {
		ret = fflmp4_release_runs(file, track_index);
		if (ret != VUMP4_OK)
			return ret;
		ret = fflmp4_get_reader(file, track_index, &reader);
		if (ret != VUMP4_OK)
			return ret;
		ret = fflmp4_calc_stts_duration(file->ctx, file->io, boxes, reader, &end);
		if (ret != VUMP4_OK)
			return ret;
		duration = end;
	}
	*out_duration = end;
	times->duration = duration;
	times->frag_duration = frag_duration;
	return ret;
}

/* a track's duration (`with_frags` 1: up to the end of its fragments), worked out on first use */
int SceLibFflMp4_C3B2C306(FflMp4File *file, uint32_t track_index, int with_frags, uint64_t *out_duration)
{
	FflMp4TrackTimes *times = NULL;
	uint64_t duration = 0;
	uint64_t frag_duration = 0;
	uint64_t value;
	int ret;

	if (file == NULL || track_index == 0 || out_duration == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_find_track_times(file->times.list.head, track_index, &times);
	if (ret != VUMP4_OK)
		return ret;
	if (times != NULL) {
		duration = times->duration;
		frag_duration = times->frag_duration;
	}
	value = duration;
	if (with_frags == 1 && file->info.moov.trex_head != NULL)
		value = frag_duration;
	if (value == 0) {
		ret = SceLibFflMp4_36B0CDAA(file, track_index, with_frags, &value);
		if (ret != VUMP4_OK)
			return ret;
	}
	*out_duration = value;
	return ret;
}

/* the movie's duration in its timescale: its longest counted track, with the fragments when `with_frags` */
int SceLibFflMp4_5CB3D6CE(FflMp4File *file, int with_frags, uint64_t *out_duration)
{
	FflMp4Track *track = NULL;
	FflMp4TrackReader *reader = NULL;
	FflMp4TrackTimes *times = NULL;
	uint64_t track_duration = 0;
	uint64_t duration = 0;
	uint64_t longest = 0;
	uint32_t count = 0;
	uint32_t opened = 0;
	uint32_t index;
	int counted = 0;
	int ret = VUMP4_OK;

	if (file == NULL || out_duration == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (with_frags != 0 && file->info.moov.trex_head != NULL) {
		if (file->times.frag_longest != 0) {
			longest = file->times.frag_longest;
		} else {
			ret = fflmp4_count_tracks(file->info.moov.trak_head, &count);
			if (ret != VUMP4_OK)
				return ret;
			for (index = 1; index <= count; index++) {
				ret = fflmp4_get_track(file->info.moov.trak_head, index, &track);
				if (ret != VUMP4_OK)
					break;
				if (track == NULL) {
					ret = VUMP4_ERR_INTERNAL;
					break;
				}
				ret = fflmp4_is_all_sync(file, track, &counted);
				if (ret != VUMP4_OK)
					break;
				if (counted == 0)
					continue;
				if (track->mdhd.offset == 0) {
					ret = VUMP4_ERR_FORMAT;
					break;
				}
				ret = fflmp4_find_track_times(file->times.list.head, index, &times);
				if (ret != VUMP4_OK)
					break;
				if (times != NULL && times->frag_duration != 0) {
					track_duration = times->frag_duration;
				} else {
					ret = fflmp4_find_reader(file->readers.head, index, &reader);
					if (ret != VUMP4_OK)
						break;
					if (reader == NULL) {
						ret = SceLibFflMp4_B835995F(file, index);
						if (ret != VUMP4_OK)
							break;
						opened = index;
					}
					ret = SceLibFflMp4_36B0CDAA(file, index, with_frags, &track_duration);
					if (ret != VUMP4_OK)
						break;
					if (reader == NULL) {
						ret = SceLibFflMp4_25A5C555(file, index);
						opened = 0;
						if (ret != VUMP4_OK)
							break;
					}
				}
				ret = ff4_rescale_u64(track_duration, track->timescale, file->info.moov.timescale, &duration);
				if (ret != VUMP4_OK)
					break;
				if (longest < duration)
					longest = duration;
			}
			if (ret == VUMP4_OK)
				file->times.frag_longest = longest;
		}
		if (ret == VUMP4_OK)
			*out_duration = longest;
		if (opened != 0)
			SceLibFflMp4_25A5C555(file, opened);
		return ret;
	}
	if (file->times.longest != 0) {
		*out_duration = file->times.longest;
		return ret;
	}
	ret = fflmp4_count_tracks(file->info.moov.trak_head, &count);
	if (ret != VUMP4_OK)
		return ret;
	for (index = 1; index <= count; index++) {
		ret = fflmp4_get_track(file->info.moov.trak_head, index, &track);
		if (ret != VUMP4_OK)
			return ret;
		if (track == NULL)
			return VUMP4_ERR_INTERNAL;
		ret = fflmp4_is_all_sync(file, track, &counted);
		if (ret != VUMP4_OK)
			return ret;
		if (counted == 0)
			continue;
		if (track->mdhd.offset == 0)
			return VUMP4_ERR_FORMAT;
		ret = ff4_rescale_u64(track->duration, track->timescale, file->info.moov.timescale, &duration);
		if (ret != VUMP4_OK)
			return ret;
		if (longest < duration)
			longest = duration;
	}
	file->times.longest = longest;
	*out_duration = longest;
	return ret;
}

/*
 * The movie's duration: its longest counted track, or with `with_frags` the longest track plus its
 * fragments (mehd's fragment duration when there is one).
 */
int SceLibFflMp4_2A4165C0(FflMp4File *file, int with_frags, uint64_t *out_duration)
{
	FflMp4Track *track = NULL;
	FflMp4TrackReader *reader = NULL;
	FflMp4TrackTimes *times = NULL;
	uint64_t track_duration = 0;
	uint64_t moov_duration = 0;
	uint64_t total = 0;
	uint64_t longest = 0;
	uint32_t count = 0;
	uint32_t opened = 0;
	uint32_t index;
	int counted = 0;
	int ret = VUMP4_OK;

	if (file == NULL || out_duration == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (with_frags != 0 && file->info.moov.trex_head != NULL) {
		if (file->times.frag_duration != 0) {
			longest = file->times.frag_duration;
		} else if (file->info.moov.mehd.offset != 0) {
			longest = file->info.moov.fragment_duration;
		} else {
			ret = fflmp4_count_tracks(file->info.moov.trak_head, &count);
			if (ret != VUMP4_OK)
				return ret;
			for (index = 1; index <= count; index++) {
				ret = fflmp4_get_track(file->info.moov.trak_head, index, &track);
				if (ret != VUMP4_OK)
					break;
				if (track == NULL) {
					ret = VUMP4_ERR_INTERNAL;
					break;
				}
				ret = fflmp4_is_all_sync(file, track, &counted);
				if (ret != VUMP4_OK)
					break;
				if (counted == 0)
					continue;
				if (track->mdhd.offset == 0) {
					ret = VUMP4_ERR_FORMAT;
					break;
				}
				ret = fflmp4_find_reader(file->readers.head, index, &reader);
				if (ret != VUMP4_OK)
					break;
				if (reader == NULL) {
					ret = SceLibFflMp4_B835995F(file, index);
					if (ret != VUMP4_OK)
						break;
					opened = index;
				}
				ret = fflmp4_find_track_times(file->times.list.head, index, &times);
				if (ret != VUMP4_OK)
					break;
				if (times != NULL && times->frag_duration != 0) {
					track_duration = times->frag_duration;
				} else {
					ret = SceLibFflMp4_36B0CDAA(file, index, with_frags, &track_duration);
					if (ret != VUMP4_OK)
						break;
				}
				if (track_duration < track->duration) {
					ret = VUMP4_ERR_FORMAT;
					break;
				}
				track_duration -= track->duration;
				ret = ff4_rescale_u64(track_duration, track->timescale, file->info.moov.timescale, &total);
				if (ret != VUMP4_OK)
					break;
				ret = fflmp4_get_track_duration(file, index, &moov_duration);
				if (ret != VUMP4_OK)
					break;
				if (reader == NULL) {
					ret = SceLibFflMp4_25A5C555(file, index);
					opened = 0;
					if (ret != VUMP4_OK)
						break;
				}
				total += moov_duration;
				if (longest < total)
					longest = total;
			}
			if (ret == VUMP4_OK)
				file->times.frag_duration = longest;
		}
	} else if (file->times.duration != 0) {
		longest = file->times.duration;
	} else {
		ret = fflmp4_count_tracks(file->info.moov.trak_head, &count);
		if (ret != VUMP4_OK)
			return ret;
		for (index = 1; index <= count; index++) {
			ret = fflmp4_get_track(file->info.moov.trak_head, index, &track);
			if (ret != VUMP4_OK)
				break;
			if (track == NULL) {
				ret = VUMP4_ERR_INTERNAL;
				break;
			}
			ret = fflmp4_is_all_sync(file, track, &counted);
			if (ret != VUMP4_OK)
				break;
			if (counted == 0)
				continue;
			ret = fflmp4_find_reader(file->readers.head, index, &reader);
			if (ret != VUMP4_OK)
				break;
			if (reader == NULL) {
				ret = SceLibFflMp4_B835995F(file, index);
				if (ret != VUMP4_OK)
					break;
				opened = index;
			}
			ret = fflmp4_get_track_duration(file, index, &moov_duration);
			if (ret != VUMP4_OK)
				break;
			if (reader == NULL) {
				ret = SceLibFflMp4_25A5C555(file, index);
				opened = 0;
				if (ret != VUMP4_OK)
					break;
			}
			if (longest < moov_duration)
				longest = moov_duration;
		}
		if (ret == VUMP4_OK)
			file->times.duration = longest;
	}
	if (ret == VUMP4_OK)
		*out_duration = longest;
	if (opened != 0)
		SceLibFflMp4_25A5C555(file, opened);
	return ret;
}
