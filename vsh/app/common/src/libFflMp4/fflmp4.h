/*
 * SceLibFflMp4: the FFL MP4 reader. The library exports no names, so its calls keep their
 * NIDs.
 */
#ifndef _FFLMP4_H
#define _FFLMP4_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* an opened file */
typedef struct FflMp4File FflMp4File;

struct Ff4SessionImpl;
struct Ff4MetaDataList;
struct FflMp4TrefList;
struct FflMp4MtdtList;
struct FflMp4MtdfList;
struct FflMp4MtsmList;
struct FflMp4SampleDescList;
struct FflMp4UuidList;
struct VuMp4ElstList;
struct VuMp4DrefList;
struct VuMp4BoxList;

/* the boxes SceLibFflMp4_B087B0FA found (fflmp4_get_box_flags()) */
#define FFLMP4_HAS_MEHD		0x001
#define FFLMP4_HAS_MVEX		0x002
#define FFLMP4_HAS_MOOF		0x004
#define FFLMP4_HAS_MFRA		0x008
#define FFLMP4_HAS_FTYP		0x010
#define FFLMP4_HAS_PROF		0x020
#define FFLMP4_HAS_MOOV		0x040
#define FFLMP4_HAS_IODS		0x080
#define FFLMP4_HAS_LICI		0x100
#define FFLMP4_HAS_MTSD		0x200
#define FFLMP4_HAS_XMP		0x400
#define FFLMP4_HAS_MDRI		0x800

/* SceLibFflMp4_7DED4377 options */
#define FFLMP4_SET_TRACK_DURATION	1
#define FFLMP4_SET_CACHE_PERCENT	2

typedef struct FflMp4OpenParam {
	uint64_t memory_size;		/* +0x00 */
	uint32_t cache_percent;		/* +0x08 */
	int scan_all;			/* +0x0C */
} FflMp4OpenParam;

/* a track's media duration, as set by the caller */
typedef struct FflMp4TrackDuration {
	uint32_t track_index;		/* +0x00 */
	uint64_t duration;		/* +0x08 */
} FflMp4TrackDuration; /* 0x10 */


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

typedef struct FflMp4MetadataInfo {
	uint32_t type;			/* +0x00 */
	uint8_t utf16;			/* +0x04 */
	uint16_t language;		/* +0x06 */
	uint16_t encoding;		/* +0x08 */
	uint32_t size;			/* +0x0C */
} FflMp4MetadataInfo; /* 0x10 */

/* a range of the file */
typedef struct VuMp4Range {
	uint64_t offset;		/* +0x00 */
	uint64_t size;			/* +0x08 */
} VuMp4Range; /* 0x10 */

/* where a box and its payload are in the file */
typedef struct FflMp4BoxInfo {
	VuMp4Range box;			/* +0x00 */
	VuMp4Range payload;		/* +0x10 */
} FflMp4BoxInfo; /* 0x20 */

/* one MDST entry, as Ff4NodeTriple */
typedef struct FflMp4MdstInfo {
	uint32_t a;			/* +0x00 */
	uint32_t b;			/* +0x04 */
	uint32_t c;			/* +0x08 */
} FflMp4MdstInfo; /* 0x0C */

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

/* one DREF entry; a zero location_size means the data is in this file */
typedef struct FflMp4DrefInfo {
	uint32_t type;			/* +0x00 'url ' or 'urn ' */
	uint32_t name_size;		/* +0x04 */
	uint32_t location_size;		/* +0x08 */
} FflMp4DrefInfo; /* 0x0C */

typedef struct FflMp4ZpckInfo {
	uint32_t fourcc;		/* +0x00 */
	uint8_t version;		/* +0x04 */
	uint16_t flags;			/* +0x06 */
} FflMp4ZpckInfo; /* 0x08 */

/* a sample entry's kind (FflMp4VisualEntryInfo.kind, FflMp4AudioEntryInfo.kind) */
#define FFLMP4_ENTRY_VISUAL	1
#define FFLMP4_ENTRY_AVC	2
#define FFLMP4_ENTRY_AUDIO	3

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

typedef struct FflMp4AudioEntryInfo {
	uint32_t kind;			/* +0x00 */
	uint32_t format;		/* +0x04 */
	uint32_t data_ref_index;	/* +0x08 */
	uint16_t channel_count;		/* +0x0C */
	uint16_t sample_size;		/* +0x0E */
	uint16_t sample_rate_int;	/* +0x10 */
	uint16_t sample_rate_frac;	/* +0x12 */
} FflMp4AudioEntryInfo; /* 0x14 */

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
typedef struct FflMp4SampleInfo {
	uint32_t size;			/* +0x00 */
	uint64_t offset;		/* +0x08 */
	uint32_t duration;		/* +0x10 */
	int sync;			/* +0x14 */
	uint32_t composition_offset;	/* +0x18 */
	int signed_composition;		/* +0x1C ctts version 1 */
	uint32_t sample_desc_index;	/* +0x20 */
	uint64_t chunk_rest_size;	/* +0x28 */
	uint64_t chunk_rest_duration;	/* +0x30 */
	uint32_t chunk_rest_count;	/* +0x38 */
} FflMp4SampleInfo; /* 0x40 */

/* libSceMp4Rec's (ff4_api.h) */
struct Ff4FtypParam;
struct Ff4ProfVideoParam;
struct Ff4ProfAudioParam;

int SceLibFflMp4_884A6E85(FflMp4File *file, uint32_t *out_count);
int SceLibFflMp4_9EC15646(FflMp4File *file, struct FflMp4MtdtList *list, uint32_t *out_count);
int SceLibFflMp4_A8C64E59(FflMp4File *file, struct FflMp4MtdtList *list, uint32_t index,
			  FflMp4MetadataInfo *out);
int SceLibFflMp4_93606451(FflMp4File *file, struct FflMp4MtdtList *list, uint32_t index,
			  uint32_t buf_size, void *buf);
int SceLibFflMp4_099C8D77(FflMp4File *file, FflMp4ObjectDescriptor *out);
int SceLibFflMp4_99C7BEB8(FflMp4File *file, uint32_t track_id, uint32_t *out_index);
int SceLibFflMp4_14900E0E(FflMp4File *file, uint32_t track_index, FflMp4TrackHeader *out);
int SceLibFflMp4_B835995F(FflMp4File *file, uint32_t track_index);
int SceLibFflMp4_22A7E98B(FflMp4File *file, struct FflMp4TrefList *list, uint32_t id_index,
			  uint32_t *out_id);
int SceLibFflMp4_9288DD60(FflMp4File *file, uint32_t track_index, uint32_t *out_count);
int SceLibFflMp4_A07F0052(FflMp4File *file, struct Ff4MetaDataList *list, uint32_t *out_count);
int SceLibFflMp4_EF8CAEEE(FflMp4File *file, struct Ff4MetaDataList *list, uint32_t od_index,
			  FflMp4OdInfo *out);
int SceLibFflMp4_D23AFBF8(FflMp4File *file, struct Ff4MetaDataList *list, uint32_t od_index,
			  uint32_t ptr_index, uint8_t *out_id);
int SceLibFflMp4_CC11CF8F(FflMp4File *file, struct Ff4MetaDataList *list, uint32_t *out_count);
int SceLibFflMp4_CAE72A8B(FflMp4File *file, struct Ff4MetaDataList *list, uint32_t index,
			  FflMp4IpmpInfo *out);
int SceLibFflMp4_42C873A9(FflMp4File *file, struct Ff4MetaDataList *list, uint32_t index,
			  uint32_t buf_size, void *buf);

int SceLibFflMp4_B087B0FA(struct Ff4SessionImpl *ctx, void *io, const FflMp4OpenParam *param,
			  FflMp4File **out_file, uint32_t *out_boxes);
int SceLibFflMp4_BFEEF435(FflMp4File *file);
int SceLibFflMp4_7E7F4DB3(FflMp4File *file, struct FflMp4MtsmList **out_list);
int SceLibFflMp4_48FF3DD2(FflMp4File *file, struct FflMp4MtsmList *list);
int SceLibFflMp4_3F6DA4A5(FflMp4File *file, uint32_t track_index, uint32_t max_loaded,
			  struct FflMp4MtdtList **out_list);
int SceLibFflMp4_CB87C83D(FflMp4File *file, struct FflMp4MtdtList *list);
int SceLibFflMp4_72F2680A(FflMp4File *file, uint32_t track_index, struct FflMp4MtdfList **out_list);
int SceLibFflMp4_9EAF433C(FflMp4File *file, struct FflMp4MtdfList *list);
int SceLibFflMp4_8E78A238(FflMp4File *file, uint32_t track_index, uint32_t type,
			  struct FflMp4TrefList **out_list);
int SceLibFflMp4_B9807A53(FflMp4File *file, struct FflMp4TrefList *list);
int SceLibFflMp4_F0EB0865(FflMp4File *file, uint32_t track_index, struct VuMp4ElstList **out_list);
int SceLibFflMp4_0109864F(FflMp4File *file, struct VuMp4ElstList *list);
int SceLibFflMp4_54EE5D5E(FflMp4File *file, uint32_t track_index, struct VuMp4DrefList **out_list);
int SceLibFflMp4_5D840AE1(FflMp4File *file, struct VuMp4DrefList *list);
int SceLibFflMp4_3312CD88(FflMp4File *file, struct VuMp4DrefList *list, uint32_t dref_index,
			  FflMp4DrefInfo *out);
int SceLibFflMp4_B01C79BD(FflMp4File *file, uint32_t track_index,
			  struct FflMp4SampleDescList **out_list);
int SceLibFflMp4_9BB8AC98(FflMp4File *file, struct FflMp4SampleDescList *list);
int SceLibFflMp4_A2217072(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t *out_count);
int SceLibFflMp4_472CA39C(FflMp4File *file, uint32_t track_index, uint32_t sample,
			  struct Ff4MetaDataList **out_list);
int SceLibFflMp4_70A704DE(FflMp4File *file, struct Ff4MetaDataList *list);
int SceLibFflMp4_EE5A519C(FflMp4File *file, uint32_t reserved, uint64_t offset, uint64_t size,
			  struct FflMp4UuidList **out_list);
int SceLibFflMp4_F88C3AEB(FflMp4File *file, struct FflMp4UuidList *list);
int SceLibFflMp4_E09A441F(FflMp4File *file, uint32_t reserved, uint64_t offset, uint64_t size,
			  struct VuMp4BoxList **out_list);
int SceLibFflMp4_1A3C7F0D(FflMp4File *file, struct VuMp4BoxList *list);
int SceLibFflMp4_C3B2C306(FflMp4File *file, uint32_t track_index, int with_frags,
			  uint64_t *out_duration);
int SceLibFflMp4_7DED4377(FflMp4File *file, uint32_t option, const void *param);
int SceLibFflMp4_25A5C555(FflMp4File *file, uint32_t track_index);

int SceLibFflMp4_374CFD09(FflMp4File *file, struct Ff4FtypParam *out);
int SceLibFflMp4_FF1253C6(FflMp4File *file, uint32_t brand, int *out_found);
int SceLibFflMp4_E21A2982(FflMp4File *file, uint32_t index, uint32_t *out_profile);
int SceLibFflMp4_07401E96(FflMp4File *file, uint32_t index, struct Ff4ProfVideoParam *out);
int SceLibFflMp4_945C6E81(FflMp4File *file, uint32_t index, struct Ff4ProfAudioParam *out);
int SceLibFflMp4_6E3172D8(FflMp4File *file, FflMp4MovieHeader *out);
int SceLibFflMp4_98512D91(FflMp4File *file, uint64_t *out_duration);
int SceLibFflMp4_6DAD9DD1(FflMp4File *file, uint32_t track_index, FflMp4MediaHeader *out);
int SceLibFflMp4_83560726(FflMp4File *file, uint32_t track_index, FflMp4Handler *out);
int SceLibFflMp4_D3C6FF96(FflMp4File *file, struct FflMp4MtdtList *list, uint32_t *out_index,
			  FflMp4MetadataInfo *out_info, FflMp4ZpckInfo *out);
int SceLibFflMp4_58086C89(FflMp4File *file, FflMp4BoxInfo *out);
int SceLibFflMp4_7BEFDFBF(FflMp4File *file, struct FflMp4MtdtList *list, uint32_t index,
			  uint32_t pair_index, struct FflMp4MtsmList *mtsm, uint32_t *out_mtsm_index,
			  FflMp4MdstInfo *out);
int SceLibFflMp4_7C8751D6(FflMp4File *file, struct FflMp4MtsmList *list, uint32_t index,
			  uint32_t entry_index, FflMp4VisualEntryInfo *out);
int SceLibFflMp4_EB3B02C1(FflMp4File *file, struct FflMp4TrefList *list, uint32_t *out_count);
int SceLibFflMp4_C511A702(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, FflMp4VisualEntryInfo *out);
int SceLibFflMp4_B5D78F05(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, FflMp4AudioEntryInfo *out);
int SceLibFflMp4_0881EF5C(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, FflMp4DecoderConfigInfo *out);
int SceLibFflMp4_B7C8338D(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, uint32_t buf_size, void *buf);
int SceLibFflMp4_1981C193(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, FflMp4AvcConfigInfo *out);
int SceLibFflMp4_E555CACB(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, uint32_t param_index, uint32_t *out_size);
int SceLibFflMp4_098F049C(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, uint32_t param_index, uint32_t buf_size, void *buf);
int SceLibFflMp4_2DB26DE3(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, uint32_t param_index, uint32_t *out_size);
int SceLibFflMp4_46FBC6C6(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, uint32_t param_index, uint32_t buf_size, void *buf);
int SceLibFflMp4_775F315D(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, uint32_t *out_size);
int SceLibFflMp4_871C4DC4(FflMp4File *file, struct FflMp4SampleDescList *list,
			  uint32_t entry_index, uint32_t buf_size, void *buf);
int SceLibFflMp4_3D8699A0(FflMp4File *file, uint32_t track_index, uint32_t sample,
			  int chunk_rest, FflMp4SampleInfo *out);
int SceLibFflMp4_81059EC0(FflMp4File *file, uint32_t track_index, uint64_t time, int inclusive,
			  int chunk_rest, uint64_t *out_time, FflMp4SampleInfo *out);

#ifdef __cplusplus
}
#endif

#endif /* _FFLMP4_H */
