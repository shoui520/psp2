/*
 * SceLibFflMp4 internals: the FF4 MP4 reader.
 *
 * The reader shares the FF4 session (Ff4SessionImpl, seen by the parser
 * as VuMp4Context) and the low-level box parsers with libSenvuabsFFsdk.
 */

#ifndef FFLMP4_INTERNAL_H
#define FFLMP4_INTERNAL_H

#include "vump4_internal.h"

/* Big-endian 64-bit read, assembled byte by byte */
static inline uint64_t fflmp4_be64(const uint8_t *p)
{
	return ((uint64_t)p[0] << 56) | ((uint64_t)p[1] << 48) |
	       ((uint64_t)p[2] << 40) | ((uint64_t)p[3] << 32) |
	       ((uint64_t)p[4] << 24) | ((uint64_t)p[5] << 16) |
	       ((uint64_t)p[6] << 8) | (uint64_t)p[7];
}

/* FPRF: file profile (Sony PROF uuid) */
typedef struct FflMp4FprfRaw {
	uint32_t version_flags;		/* +0x00 */
	uint32_t file_profile;		/* +0x04 */
} FflMp4FprfRaw; /* 0x08 */

/* VPRF: video stream profile */
typedef struct FflMp4VprfRaw {
	uint32_t version_flags;		/* +0x00 */
	uint32_t params[10];		/* +0x04 */
} FflMp4VprfRaw; /* 0x2C */

/* APRF: audio stream profile */
typedef struct FflMp4AprfRaw {
	uint32_t version_flags;		/* +0x00 */
	uint32_t params[8];		/* +0x04 */
} FflMp4AprfRaw; /* 0x24 */

/* MTDT / MTDF box header: entry count, then the entries */
typedef struct FflMp4MtdtHdrRaw {
	uint16_t entry_count;		/* +0x00 */
	uint64_t entries_offset;	/* +0x08 */
	uint64_t entries_size;		/* +0x10 */
} FflMp4MtdtHdrRaw; /* 0x18 */

/* MTDT entry body: language, encoding, then the value */
typedef struct FflMp4MtdtEntryRaw {
	uint16_t language;		/* +0x00 */
	uint16_t encoding;		/* +0x02 */
	uint64_t data_offset;		/* +0x08 */
	uint64_t data_size;		/* +0x10 */
} FflMp4MtdtEntryRaw; /* 0x18 */

/* full box with creation/modification time and a time scale */
typedef struct FflMp4TimeHdrRaw {
	uint32_t version_flags;		/* +0x00 */
	uint64_t creation_time;		/* +0x08 */
	uint64_t modification_time;	/* +0x10 */
	uint32_t timescale;		/* +0x18 */
} FflMp4TimeHdrRaw; /* 0x20 */

/* iods: version/flags, then the object descriptor */
typedef struct FflMp4IodsRaw {
	uint32_t version_flags;		/* +0x00 */
	uint64_t desc_offset;		/* +0x08 */
	uint64_t desc_size;		/* +0x10 */
} FflMp4IodsRaw; /* 0x18 */

/* stsz / stz2 */
typedef struct FflMp4StszRaw {
	uint32_t version_flags;		/* +0x00 */
	uint32_t sample_size;		/* +0x04 stsz only */
	uint32_t field_size;		/* +0x08 stz2 only */
	uint32_t sample_count;		/* +0x0C */
	uint64_t entries_offset;	/* +0x10 */
	uint64_t entries_size;		/* +0x18 */
} FflMp4StszRaw; /* 0x20 */

typedef struct FflMp4TfraRaw {
	uint32_t version_flags;		/* +0x00 */
	uint32_t track_id;		/* +0x04 */
	uint32_t length_sizes;		/* +0x08 */
	uint32_t entry_count;		/* +0x0C */
	uint64_t entries_offset;	/* +0x10 */
	uint64_t entries_size;		/* +0x18 */
} FflMp4TfraRaw; /* 0x20 */

typedef struct FflMp4MfroRaw {
	uint32_t version_flags;		/* +0x00 */
	uint32_t mfra_size;		/* +0x04 */
} FflMp4MfroRaw; /* 0x08 */

#define FFLMP4_BOX_FTYP	0x66747970u
#define FFLMP4_BOX_MOOV	0x6D6F6F76u
#define FFLMP4_BOX_MOOF	0x6D6F6F66u
#define FFLMP4_BOX_MFRA	0x6D667261u
#define FFLMP4_BOX_MFRO	0x6D66726Fu
#define FFLMP4_BOX_TFRA	0x74667261u
#define FFLMP4_BOX_MDRI	0x6D647269u
#define FFLMP4_BOX_UUID	0x75756964u
#define FFLMP4_BOX_MVHD	0x6D766864u
#define FFLMP4_BOX_TRAK	0x7472616Bu
#define FFLMP4_BOX_MVEX	0x6D766578u
#define FFLMP4_BOX_MEHD	0x6D656864u
#define FFLMP4_BOX_TREX	0x74726578u
#define FFLMP4_BOX_IODS	0x696F6473u
#define FFLMP4_BOX_TKHD	0x746B6864u
#define FFLMP4_BOX_TREF	0x74726566u
#define FFLMP4_BOX_EDTS	0x65647473u
#define FFLMP4_BOX_ELST	0x656C7374u
#define FFLMP4_BOX_MDIA	0x6D646961u
#define FFLMP4_BOX_MDHD	0x6D646864u
#define FFLMP4_BOX_HDLR	0x68646C72u
#define FFLMP4_BOX_MINF	0x6D696E66u
#define FFLMP4_BOX_VMHD	0x766D6864u
#define FFLMP4_BOX_SMHD	0x736D6864u
#define FFLMP4_BOX_NMHD	0x6E6D6864u
#define FFLMP4_BOX_HMHD	0x686D6864u
#define FFLMP4_BOX_DINF	0x64696E66u
#define FFLMP4_BOX_DREF	0x64726566u
#define FFLMP4_BOX_STBL	0x7374626Cu
#define FFLMP4_BOX_STSD	0x73747364u
#define FFLMP4_BOX_STTS	0x73747473u
#define FFLMP4_BOX_CTTS	0x63747473u
#define FFLMP4_BOX_STSC	0x73747363u
#define FFLMP4_BOX_STSZ	0x7374737Au
#define FFLMP4_BOX_STZ2	0x73747A32u
#define FFLMP4_BOX_STCO	0x7374636Fu
#define FFLMP4_BOX_CO64	0x636F3634u
#define FFLMP4_BOX_STSS	0x73747373u

/* uuid boxes: Sony base uuid, first word names the box */
#define FFLMP4_UUID_PROF	0x50524F46u
#define FFLMP4_UUID_MTSD	0x4D545344u
#define FFLMP4_UUID_LICI	0x4C494349u
#define FFLMP4_UUID_USMT	0x55534D54u
#define FFLMP4_UUID_XMP_0	0x508E0CF1u
#define FFLMP4_UUID_XMP_1	0x21864CCFu
#define FFLMP4_UUID_XMP_2	0xAAB26344u
#define FFLMP4_UUID_XMP_3	0xD2498006u

/* USMT children */
#define FFLMP4_BOX_UASI	0x55415349u
#define FFLMP4_BOX_MVPL	0x4D56504Cu
#define FFLMP4_BOX_MTSM	0x4D54534Du
#define FFLMP4_BOX_MTDT	0x4D544454u
#define FFLMP4_BOX_MTDF	0x4D544446u

/* child box of a Sony uuid box */
typedef struct FflMp4UuidChild {
	uint32_t type;			/* +0x00 */
	uint32_t entry_count;		/* +0x04 MTDT/MTDF entries, else ~0 */
	VuMp4Range box;			/* +0x08 */
	VuMp4Range payload;		/* +0x18 */
	VuMp4Range data;		/* +0x28 */
	struct FflMp4UuidChild *next;	/* +0x38 */
} FflMp4UuidChild; /* 0x40 */

typedef struct FflMp4UuidBox {
	VuMp4Range box;			/* +0x00 */
	VuMp4Range payload;		/* +0x10 */
	FflMp4UuidChild *head;		/* +0x20 */
	FflMp4UuidChild *tail;		/* +0x24 */
} FflMp4UuidBox; /* 0x28 */

typedef struct FflMp4Track {
	VuMp4Range box;			/* +0x00 */
	VuMp4Range payload;		/* +0x10 */
	VuMp4Range tkhd;		/* +0x20 */
	uint32_t track_id;		/* +0x30 */
	VuMp4Range mdhd;		/* +0x38 */
	uint32_t timescale;		/* +0x48 */
	uint64_t duration;		/* +0x50 */
	VuMp4Range hdlr;		/* +0x58 */
	uint32_t handler_type;		/* +0x68 */
	VuMp4Range hdlr_name;		/* +0x70 */
	FflMp4UuidBox usmt;		/* +0x80 */
	struct FflMp4Track *next;	/* +0xA8 */
} FflMp4Track; /* 0xB0 */

/* the boxes of one track that the sample reader needs */
typedef struct FflMp4TrackBoxes {
	uint32_t track_id;		/* +0x000 */
	VuMp4Range tref;		/* +0x008 */
	uint32_t elst_version_flags;	/* +0x018 */
	uint32_t elst_count;		/* +0x01C */
	VuMp4Range elst;		/* +0x020 */
	uint32_t media_header_type;	/* +0x030 */
	VuMp4Range media_header;	/* +0x038 */
	uint32_t dref_count;		/* +0x048 */
	VuMp4Range dref;		/* +0x050 */
	uint32_t stsd_count;		/* +0x060 */
	VuMp4Range stsd;		/* +0x068 */
	VuMp4Range stts_box;		/* +0x078 */
	uint32_t stts_count;		/* +0x088 */
	VuMp4Range stts;		/* +0x090 */
	VuMp4Range ctts_box;		/* +0x0A0 */
	uint32_t ctts_version;		/* +0x0B0 */
	uint32_t ctts_count;		/* +0x0B4 */
	VuMp4Range ctts;		/* +0x0B8 */
	VuMp4Range stsc_box;		/* +0x0C8 */
	uint32_t stsc_count;		/* +0x0D8 */
	VuMp4Range stsc;		/* +0x0E0 */
	uint32_t stsz_type;		/* +0x0F0 stsz or stz2 */
	VuMp4Range stsz_box;		/* +0x0F8 */
	uint32_t sample_size;		/* +0x108 */
	uint32_t field_size;		/* +0x10C */
	uint32_t sample_count;		/* +0x110 */
	VuMp4Range stsz;		/* +0x118 */
	uint32_t stco_type;		/* +0x128 stco or co64 */
	VuMp4Range stco_box;		/* +0x130 */
	uint32_t chunk_count;		/* +0x140 */
	VuMp4Range stco;		/* +0x148 */
	VuMp4Range stss_box;		/* +0x158 */
	uint32_t stss_count;		/* +0x168 */
	VuMp4Range stss;		/* +0x170 */
	struct FflMp4TrackBoxes *next;	/* +0x180 */
} FflMp4TrackBoxes; /* 0x188 */

typedef struct FflMp4Moov {
	VuMp4Range box;			/* +0x00 */
	VuMp4Range payload;		/* +0x10 */
	VuMp4Range mvhd;		/* +0x20 */
	uint32_t timescale;		/* +0x30 */
	VuMp4Range iods;		/* +0x38 */
	VuMp4Range iods_desc;		/* +0x48 */
	FflMp4Track *trak_head;		/* +0x58 */
	FflMp4Track *trak_tail;		/* +0x5C */
	FflMp4UuidBox usmt;		/* +0x60 */
	VuMp4Range mehd;		/* +0x88 */
	uint64_t fragment_duration;	/* +0x98 */
	VuMp4TrexNode *trex_head;	/* +0xA0 */
	VuMp4TrexNode *trex_tail;	/* +0xA4 */
	FflMp4TrackBoxes *boxes_head;	/* +0xA8 sample tables per track, built on demand */
	FflMp4TrackBoxes *boxes_tail;	/* +0xAC */
} FflMp4Moov; /* 0xB0 */

typedef struct FflMp4TfraNode {
	VuMp4Range payload;		/* +0x00 */
	uint32_t version_flags;		/* +0x10 */
	uint32_t track_id;		/* +0x14 */
	uint32_t length_sizes;		/* +0x18 */
	uint32_t entry_count;		/* +0x1C */
	VuMp4Range entries;		/* +0x20 */
	struct FflMp4TfraNode *next;	/* +0x30 */
} FflMp4TfraNode; /* 0x38 */

typedef struct FflMp4Mfra {
	VuMp4Range box;			/* +0x00 */
	VuMp4Range payload;		/* +0x10 */
	FflMp4TfraNode *head;		/* +0x20 */
	FflMp4TfraNode *tail;		/* +0x24 */
} FflMp4Mfra; /* 0x28 */

typedef struct FflMp4MoofNode {
	VuMp4Range box;			/* +0x00 */
	struct FflMp4MoofNode *next;	/* +0x10 */
} FflMp4MoofNode; /* 0x18 */

typedef struct FflMp4FileInfo {
	VuMp4Range ftyp;		/* +0x000 */
	FflMp4UuidBox prof;		/* +0x010 */
	FflMp4Moov moov;		/* +0x038 */
	FflMp4Mfra mfra;		/* +0x0E8 */
	FflMp4MoofNode *moof_head;	/* +0x110 */
	FflMp4MoofNode *moof_tail;	/* +0x114 */
	FflMp4UuidBox mtsd;		/* +0x118 */
	FflMp4UuidBox lici;		/* +0x140 */
	FflMp4UuidBox xmp;		/* +0x168 */
	VuMp4Range mdri_box;		/* +0x190 */
	VuMp4Range mdri;		/* +0x1A0 */
} FflMp4FileInfo; /* 0x1B0 */

/*
 * The sample reader keeps a window of each sample table in memory: entries are read from the
 * file in runs, decoded into fixed-size records and kept in a ring of `capacity` slots.
 */
typedef struct FflMp4TableCache FflMp4TableCache;
typedef int (*FflMp4DecodeFn)(FflMp4TableCache *cache, int forward, const uint8_t *raw,
			      uint32_t count, void *dst);

struct FflMp4TableCache {
	uint64_t offset;		/* +0x00 file offset of entry 1 */
	uint32_t raw_size;		/* +0x08 bytes per entry in the file */
	uint32_t entry_size;		/* +0x0C bytes per decoded entry */
	uint32_t entry_count;		/* +0x10 */
	uint32_t capacity;		/* +0x14 decoded entries the buffer holds */
	FflMp4DecodeFn decode;		/* +0x18 */
	uint8_t *buf;			/* +0x1C */
	uint32_t first;			/* +0x20 first cached entry (1-based), 0 when empty */
	uint32_t end;			/* +0x24 one past the last cached entry */
	uint32_t cur;			/* +0x28 entry of the last lookup */
	uint32_t head;			/* +0x2C buffer slot of `first` */
	uint32_t tail;			/* +0x30 buffer slot after the last cached entry */
	uint64_t duration;		/* +0x38 stts: media duration */
	uint32_t sample_count;		/* +0x40 */
	uint32_t chunk_count;		/* +0x44 stsc */
};

/* table cache whose entries cover sample ranges (stts, ctts, stsc, stss) */
typedef struct FflMp4RangeCache {
	FflMp4TableCache table;		/* +0x00 */
	uint32_t range_first;		/* +0x48 first sample the cached entries cover */
	uint32_t range_end;		/* +0x4C one past the last */
	uint32_t range_cur;		/* +0x50 first sample of entry `table.cur` */
} FflMp4RangeCache; /* 0x58 */

typedef struct FflMp4SttsCache {
	FflMp4RangeCache range;		/* +0x00 */
	uint64_t time_first;		/* +0x58 decode time of `range_first` */
	uint64_t time_end;		/* +0x60 */
	uint64_t time_cur;		/* +0x68 */
} FflMp4SttsCache; /* 0x70 */

/* decoded table entries */
typedef struct FflMp4SttsEntry {
	uint32_t first_sample;		/* +0x00 */
	uint64_t first_time;		/* +0x08 */
	uint32_t sample_count;		/* +0x10 */
	uint32_t sample_delta;		/* +0x14 */
} FflMp4SttsEntry; /* 0x18 */

typedef struct FflMp4CttsEntry {
	uint32_t first_sample;		/* +0x00 */
	uint32_t sample_count;		/* +0x04 */
	uint32_t sample_offset;		/* +0x08 */
} FflMp4CttsEntry; /* 0x0C */

typedef struct FflMp4StscEntry {
	uint32_t first_sample;		/* +0x00 */
	uint32_t first_chunk;		/* +0x04 */
	uint32_t samples_per_chunk;	/* +0x08 */
	uint32_t sample_desc_index;	/* +0x0C */
} FflMp4StscEntry; /* 0x10 */

/* a run of samples sharing one table value (stts delta, ctts offset) */
typedef struct FflMp4SampleRun {
	uint32_t sample_count;		/* +0x00 */
	uint32_t value;			/* +0x04 */
} FflMp4SampleRun;

/* the chunk run a sample lies in (stsc) */
typedef struct FflMp4ChunkRun {
	uint32_t first_chunk;		/* +0x00 */
	uint32_t samples_per_chunk;	/* +0x04 */
	uint32_t sample_desc_index;	/* +0x08 */
} FflMp4ChunkRun;

/* sample reader of one track */
typedef struct FflMp4TrackReader {
	uint32_t track_id;		/* +0x000 */
	int ready;			/* +0x004 table buffers allocated */
	FflMp4SttsCache stts;		/* +0x008 */
	FflMp4RangeCache ctts;		/* +0x078 */
	FflMp4RangeCache stsc;		/* +0x0D0 */
	FflMp4TableCache stsz;		/* +0x128 stsz or stz2 */
	FflMp4TableCache stco;		/* +0x170 stco or co64 */
	FflMp4RangeCache stss;		/* +0x1B8 */
	struct FflMp4ReadBuffer *read;	/* +0x210 */
	struct FflMp4TrackReader *next;	/* +0x214 */
} FflMp4TrackReader; /* 0x218 */

/* cache plan: where a lookup finds its entry */
enum {
	FFLMP4_CACHE_HIT = 0,		/* in the cached entries */
	FFLMP4_CACHE_RELOAD = 1,	/* reload forwards from the first entry */
	FFLMP4_CACHE_PREV = 2,		/* before the cached entries; or scan up from the first */
	FFLMP4_CACHE_DOWN = 3,		/* scan down from the current entry */
	FFLMP4_CACHE_UP = 4,		/* scan up from the current entry */
	FFLMP4_CACHE_NEXT = 5,		/* after the cached entries; or scan down from the last */
	FFLMP4_CACHE_RELOAD_BACK = 6,	/* reload backwards from the last entry */
	FFLMP4_CACHE_NONE = 7
};

typedef struct FflMp4ParseOpts {
	int scan_all;			/* +0x00 keep scanning past the first moof */
	int all_moofs;			/* +0x04 list every moof */
} FflMp4ParseOpts;

/* fflmp4_box.c */
int fflmp4_read_mtdt_entry_hdr_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t avail,
				  uint32_t *out_type, uint64_t *out_size, uint32_t *out_hdr_len);
int fflmp4_read_mtdt_entry_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				   uint64_t avail, uint32_t *out_type, uint64_t *out_size,
				   uint32_t *out_hdr_len);
int fflmp4_calc_tfra_entry_size(uint32_t version_flags, uint32_t length_sizes, uint32_t *out_size);
int fflmp4_parse_dref_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
			      uint64_t size, VuMp4ElstHdrRaw *out);
int fflmp4_ftyp_has_brand(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  uint32_t brand, int *out_found);
int fflmp4_get_ftyp_brand(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  uint32_t index, uint32_t *out_brand);
int fflmp4_parse_fprf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4FprfRaw *out);
int fflmp4_parse_vprf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4VprfRaw *out);
int fflmp4_parse_aprf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4AprfRaw *out);
int fflmp4_parse_mtdt_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  FflMp4MtdtHdrRaw *out);
int fflmp4_parse_mtdf_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  FflMp4MtdtHdrRaw *out);
int fflmp4_parse_mtdt_entry_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			       FflMp4MtdtEntryRaw *out);
int fflmp4_parse_mtdt_entry_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				uint64_t size, FflMp4MtdtEntryRaw *out);
int fflmp4_parse_time_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
			      uint64_t size, FflMp4TimeHdrRaw *out);
int fflmp4_parse_list_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
			      uint64_t size, VuMp4ElstHdrRaw *out);
int fflmp4_parse_prof_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  VuMp4ElstHdrRaw *out);
int fflmp4_parse_iods(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4IodsRaw *out);
int fflmp4_parse_stts_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  VuMp4ElstHdrRaw *out);
int fflmp4_parse_ctts_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  VuMp4ElstHdrRaw *out);
int fflmp4_parse_stsc_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  VuMp4ElstHdrRaw *out);
int fflmp4_parse_stsz_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  FflMp4StszRaw *out);
int fflmp4_parse_stz2_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  FflMp4StszRaw *out);
int fflmp4_parse_stco_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  VuMp4ElstHdrRaw *out);
int fflmp4_parse_stss_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  VuMp4ElstHdrRaw *out);
int fflmp4_parse_tfra_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  FflMp4TfraRaw *out);
int fflmp4_parse_mfro(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4MfroRaw *out);


/* fflmp4_parse.c */
int fflmp4_parse_file(VuMp4Context *ctx, void *io, const FflMp4ParseOpts *opts, uint64_t offset,
		      uint64_t size, FflMp4FileInfo *info);
int fflmp4_parse_edts(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4TrackBoxes *boxes);
int fflmp4_parse_trak(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4Track *track, FflMp4TrackBoxes *boxes);
int fflmp4_parse_uuid_children(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			       uint32_t count, FflMp4UuidBox *uuid);
int fflmp4_parse_mdia(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4Track *track, FflMp4TrackBoxes *boxes);
int fflmp4_parse_mfra(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4Mfra *mfra);
int fflmp4_find_mfro(VuMp4Context *ctx, void *io, uint64_t file_size, int *out_found,
		     VuMp4BoxHeader *out_hdr);
int fflmp4_locate_mfra(VuMp4Context *ctx, void *io, uint64_t file_size, FflMp4Mfra *mfra);
int fflmp4_parse_dinf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4TrackBoxes *boxes);
int fflmp4_parse_minf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4TrackBoxes *boxes);
int fflmp4_parse_moov(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4Moov *moov);
int fflmp4_parse_mvex(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4Moov *moov);
int fflmp4_parse_stbl(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4TrackBoxes *boxes);

/* fflmp4_list.c */
int fflmp4_free_uuid_children(VuMp4Context *ctx, FflMp4UuidChild *head);
int fflmp4_free_moof_list(VuMp4Context *ctx, FflMp4MoofNode *head);
int fflmp4_free_tfra_list(VuMp4Context *ctx, FflMp4TfraNode *head);
int fflmp4_free_track_list(VuMp4Context *ctx, FflMp4Track *head);
int fflmp4_free_moov(VuMp4Context *ctx, FflMp4Moov *moov);
int fflmp4_free_file_info(VuMp4Context *ctx, FflMp4FileInfo *info);

#define FFLMP4_CACHE_RUN	1000

/* fflmp4_stco.c */
int fflmp4_stco_cache_reset(FflMp4TrackReader *reader);
int fflmp4_get_chunk_offset(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t chunk,
			    FflMp4TrackReader *reader, uint64_t *out_offset);
int fflmp4_decode_stco(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst);
int fflmp4_decode_co64(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst);

/* fflmp4_cache.c */
int fflmp4_cache_plan(uint64_t index, uint64_t first, uint64_t end, uint64_t limit, int *out_mode);
int fflmp4_cache_scan_plan(uint64_t index, uint64_t first, uint64_t cur, uint64_t end,
			   int *out_mode);
int fflmp4_cache_seek(VuMp4Context *ctx, void *io, FflMp4TableCache *cache, uint32_t index);
int fflmp4_cache_read_raw(VuMp4Context *ctx, void *io, uint32_t count, uint64_t avail,
			  FflMp4TableCache *cache, uint8_t *dst);
int fflmp4_cache_load_next(VuMp4Context *ctx, void *io, uint32_t count, FflMp4TableCache *cache);
int fflmp4_cache_load_prev(VuMp4Context *ctx, void *io, uint32_t count, FflMp4TableCache *cache);
int fflmp4_cache_next_count(FflMp4TableCache *cache, uint32_t from, uint32_t *out_count);
int fflmp4_cache_prev_count(FflMp4TableCache *cache, uint32_t from, uint32_t *out_count);
int fflmp4_cache_get_entry(FflMp4TableCache *cache, uint32_t index, void **out_entry);

/* fflmp4_ctts.c */
int fflmp4_ctts_cache_reset(FflMp4TrackReader *reader);
int fflmp4_get_ctts_run(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			FflMp4TrackReader *reader, FflMp4SampleRun *out_run);
int fflmp4_decode_ctts(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst);

/* fflmp4_stsc.c */
int fflmp4_stsc_cache_reset(FflMp4TrackReader *reader);
int fflmp4_stsc_get_entry(FflMp4TrackBoxes *boxes, FflMp4TableCache *cache, uint32_t index,
			  FflMp4StscEntry *out_entry, uint32_t *out_chunks);
int fflmp4_get_stsc_run(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			FflMp4TrackReader *reader, FflMp4ChunkRun *out_run,
			uint32_t *out_first_sample, uint32_t *out_chunks);
int fflmp4_decode_stsc(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst);

/* fflmp4_stss.c */
int fflmp4_stss_cache_reset(FflMp4TrackReader *reader);
int fflmp4_stss_cache_seek(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			   FflMp4TrackReader *reader);
int fflmp4_stss_scan_plan(uint32_t sample, FflMp4TrackReader *reader, int *out_mode,
			  uint32_t *out_index);
int fflmp4_is_sync_sample(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			  FflMp4TrackReader *reader, int *out_sync);
int fflmp4_find_sync_sample(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			    int forward, FflMp4TrackReader *reader, uint32_t *out_sample);
int fflmp4_decode_stss(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst);

/* fflmp4_stsz.c */
int fflmp4_stsz_cache_reset(FflMp4TrackReader *reader);
int fflmp4_decode_stsz(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst);
int fflmp4_stsz_load_next(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			  int mode, FflMp4TableCache *cache);
int fflmp4_stsz_cache_seek(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			   FflMp4TrackReader *reader);
int fflmp4_get_samples_size(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			    uint32_t count, FflMp4TrackReader *reader, uint64_t *out_size);
int fflmp4_get_sample_size(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			   FflMp4TrackReader *reader, uint32_t *out_size);

/* fflmp4_stts.c */
int fflmp4_stts_cache_reset(FflMp4TrackReader *reader);
int fflmp4_stts_load_next(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, int by_time,
			  uint32_t sample, uint64_t time, int mode, FflMp4SttsCache *cache);
int fflmp4_stts_load_prev(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, int by_time,
			  uint32_t sample, uint64_t time, int mode, FflMp4SttsCache *cache);
int fflmp4_stts_scan_up(VuMp4Context *ctx, FflMp4TrackBoxes *boxes, int mode, int by_time,
			uint32_t sample, uint64_t time, FflMp4SttsCache *cache, uint32_t *out_index,
			uint32_t *out_first_sample, uint64_t *out_first_time);
int fflmp4_stts_scan_down(VuMp4Context *ctx, FflMp4TrackBoxes *boxes, int mode, int by_time,
			  uint32_t sample, uint64_t time, FflMp4SttsCache *cache,
			  uint32_t *out_index, uint32_t *out_first_sample,
			  uint64_t *out_first_time);
int fflmp4_get_stts_run(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			FflMp4TrackReader *reader, FflMp4SampleRun *out_run,
			uint32_t *out_first_sample, uint64_t *out_first_time);
int fflmp4_get_stts_run_at(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint64_t time,
			   FflMp4TrackReader *reader, FflMp4SampleRun *out_run,
			   uint32_t *out_first_sample, uint64_t *out_first_time);
int fflmp4_calc_stts_duration(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes,
			      FflMp4TrackReader *reader, uint64_t *out_duration);
int fflmp4_decode_stts(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst);

/* fflmp4_stz2.c */
int fflmp4_stz2_read_raw(VuMp4Context *ctx, void *io, uint32_t count, uint64_t avail,
			 FflMp4TableCache *cache, uint8_t *dst);
int fflmp4_stz2_cache_load_next(VuMp4Context *ctx, void *io, uint32_t count,
				FflMp4TableCache *cache);
int fflmp4_stz2_load_next(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			  int mode, FflMp4TableCache *cache);
int fflmp4_stz2_cache_load_prev(VuMp4Context *ctx, void *io, uint32_t count,
				FflMp4TableCache *cache);
int fflmp4_stz2_cache_seek(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes, uint32_t sample,
			   FflMp4TrackReader *reader);
int fflmp4_get_stz2_sample_size(VuMp4Context *ctx, void *io, FflMp4TrackBoxes *boxes,
				uint32_t sample, FflMp4TrackReader *reader, uint32_t *out_size);
int fflmp4_decode_stz2(FflMp4TableCache *cache, int forward, const uint8_t *raw, uint32_t count,
		       void *dst);

/* fflmp4_track.c */
int fflmp4_free_table_buffers(VuMp4Context *ctx, int free_reader, FflMp4TrackReader *reader);

#endif /* FFLMP4_INTERNAL_H */
