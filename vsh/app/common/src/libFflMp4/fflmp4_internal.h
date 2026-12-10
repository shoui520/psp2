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

/* MP4_IOD descriptor: ID and flags, the profile levels, then its sub-descriptors */
typedef struct FflMp4IodRaw {
	uint16_t bits;			/* +0x00 ID, URL flag, inline profiles flag */
	uint8_t od_profile;		/* +0x02 */
	uint8_t scene_profile;		/* +0x03 */
	uint8_t audio_profile;		/* +0x04 */
	uint8_t visual_profile;		/* +0x05 */
	uint8_t graphics_profile;	/* +0x06 */
	uint64_t desc_offset;		/* +0x08 */
	uint64_t desc_size;		/* +0x10 */
} FflMp4IodRaw; /* 0x18 */

#define FFLMP4_DESC_ES_ID_INC	0x0E
#define FFLMP4_DESC_MP4_IOD	0x10

/* the initial object descriptor, as read */
typedef struct FflMp4Iod {
	uint16_t od_id;			/* +0x00 */
	uint8_t inline_profiles;	/* +0x02 */
	uint8_t od_profile;		/* +0x03 */
	uint8_t scene_profile;		/* +0x04 */
	uint8_t audio_profile;		/* +0x05 */
	uint8_t visual_profile;		/* +0x06 */
	uint8_t graphics_profile;	/* +0x07 */
	uint32_t *es_track_id;		/* +0x08 ES_ID_Inc */
} FflMp4Iod; /* 0x0C */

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

#define FFLMP4_HANDLER_VIDE	0x76696465u
#define FFLMP4_HANDLER_ODSM	0x6F64736Du
#define FFLMP4_HANDLER_SOUN	0x736F756Eu
#define FFLMP4_HANDLER_GRAP	0x47524150u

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
#define FFLMP4_BOX_MTHD	0x4D544844u
#define FFLMP4_BOX_MDST	0x4D445354u

/* handler for the sample entries of an MTSM: chosen per entry by its format */
#define FFLMP4_HANDLER_MTSM	0xFFFFFFFF7F6D7465ULL

/* FflMp4SampleEntry kinds */
#define FFLMP4_ENTRY_VISUAL	1
#define FFLMP4_ENTRY_AVC	2
#define FFLMP4_ENTRY_AUDIO	3
#define FFLMP4_ENTRY_ODSM	4
#define FFLMP4_ENTRY_BKDT	5
#define FFLMP4_ENTRY_META	6
#define FFLMP4_ENTRY_PKDT	7
#define FFLMP4_ENTRY_GRAP	8
#define FFLMP4_ENTRY_GRAP_3STP	9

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

/* a uuid box found by a caller-driven scan */
typedef struct FflMp4UuidNode {
	VuMp4Range box;			/* +0x00 */
	VuMp4Range payload;		/* +0x10 */
	uint32_t usertype[4];		/* +0x20 */
	struct FflMp4UuidNode *next;	/* +0x30 */
} FflMp4UuidNode; /* 0x38 */

typedef struct FflMp4UuidList {
	FflMp4UuidNode *head;		/* +0x00 */
	FflMp4UuidNode *tail;		/* +0x04 */
} FflMp4UuidList; /* 0x08 */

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
	uint32_t track_index;		/* +0x000 1-based */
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
	uint32_t track_index;		/* +0x000 1-based */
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

typedef struct FflMp4ReaderList {
	FflMp4TrackReader *head;	/* +0x00 */
	FflMp4TrackReader *tail;	/* +0x04 */
} FflMp4ReaderList; /* 0x08 */

/* one table's share of the reader memory, while it is being planned */
typedef struct FflMp4TablePlan {
	int pending;			/* +0x00 not yet given its capacity */
	uint32_t raw_size;		/* +0x04 */
	uint32_t entry_size;		/* +0x08 */
	uint32_t entry_count;		/* +0x0C */
	uint32_t capacity;		/* +0x10 */
	FflMp4DecodeFn decode;		/* +0x14 */
} FflMp4TablePlan; /* 0x18 */

/* fragmented files: one tfra entry, sorted by time */
typedef struct FflMp4RandomAccess {
	uint64_t time;			/* +0x00 */
	uint64_t moof_offset;		/* +0x08 */
	uint32_t trun_number;		/* +0x10 */
	uint32_t sample_number;		/* +0x14 */
} FflMp4RandomAccess; /* 0x18 */

typedef struct FflMp4RandomAccessTable {
	uint32_t count;			/* +0x00 */
	FflMp4RandomAccess *entries;	/* +0x04 */
} FflMp4RandomAccessTable; /* 0x08 */

/* fragmented files: a trun box and the window of its samples read into memory */
typedef struct FflMp4FragRun {
	uint64_t offset;		/* +0x00 */
	uint64_t end;			/* +0x08 */
	uint64_t pos;			/* +0x10 next entry to read */
	uint64_t entries_offset;	/* +0x18 */
	uint32_t index;			/* +0x20 run number in the traf */
	uint32_t flags;			/* +0x24 */
	uint32_t sample_count;		/* +0x28 */
	uint32_t first_sample_flags;	/* +0x2C */
	uint32_t entry_size;		/* +0x30 */
	uint64_t data_offset;		/* +0x38 */
	uint64_t base_time;		/* +0x40 */
	uint32_t capacity;		/* +0x48 */
	uint32_t first;			/* +0x4C first sample in memory */
	uint64_t first_data;		/* +0x50 */
	uint64_t first_time;		/* +0x58 */
	uint32_t end_sample;		/* +0x60 sample after the last in memory */
	uint64_t end_data;		/* +0x68 */
	uint64_t end_time;		/* +0x70 */
	uint32_t *entries;		/* +0x78 */
	struct FflMp4FragRun *next;	/* +0x7C */
} FflMp4FragRun; /* 0x80 */

/* fragmented files: a traf box with its tfhd and its runs */
typedef struct FflMp4FragTraf {
	uint64_t offset;		/* +0x00 */
	uint64_t end;			/* +0x08 */
	uint64_t pos;			/* +0x10 next child box */
	uint64_t first_child;		/* +0x18 */
	uint32_t index;			/* +0x20 traf number in the moof */
	uint32_t tfhd_flags;		/* +0x24 */
	uint32_t tfhd_track_id;		/* +0x28 */
	uint32_t track_index;		/* +0x2C */
	uint64_t base_data_offset;	/* +0x30 */
	uint32_t sample_desc_index;	/* +0x38 */
	uint32_t default_duration;	/* +0x3C */
	uint32_t default_size;		/* +0x40 */
	uint32_t default_flags;		/* +0x44 */
	uint64_t base_time;		/* +0x48 */
	uint64_t data_end;		/* +0x50 */
	uint64_t time_end;		/* +0x58 */
	FflMp4FragRun *runs_head;	/* +0x60 */
	FflMp4FragRun *runs_tail;	/* +0x64 */
} FflMp4FragTraf; /* 0x68 */

/* fragmented files: a moof box and its trafs */
typedef struct FflMp4FragMoof {
	uint64_t offset;		/* +0x00 */
	uint64_t end;			/* +0x08 */
	uint64_t pos;			/* +0x10 */
	uint64_t first_child;		/* +0x18 */
	uint32_t traf_count;		/* +0x20 */
	FflMp4FragTraf *trafs;		/* +0x24 */
} FflMp4FragMoof; /* 0x28 */

/* fragmented files: the two moofs being read */
typedef struct FflMp4FragState {
	uint32_t cache_percent;		/* +0x00 */
	uint64_t first_moof;		/* +0x08 */
	uint64_t file_size;		/* +0x10 */
	FflMp4FragMoof moofs[2];	/* +0x18 */
} FflMp4FragState; /* 0x68 */

/* one sample of a run */
typedef struct FflMp4FragSample {
	uint32_t size;			/* +0x00 */
	uint32_t duration;		/* +0x04 */
	uint32_t sync;			/* +0x08 */
	uint32_t composition_offset;	/* +0x0C */
	uint32_t sample_desc_index;	/* +0x10 */
} FflMp4FragSample; /* 0x14 */

/* a sample as the sample lookups report it */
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

/* trun tr_flags */
#define FFLMP4_TRUN_DATA_OFFSET		0x001
#define FFLMP4_TRUN_FIRST_FLAGS		0x004
#define FFLMP4_TRUN_DURATION		0x100
#define FFLMP4_TRUN_SIZE		0x200
#define FFLMP4_TRUN_FLAGS		0x400
#define FFLMP4_TRUN_COMPOSITION		0x800

/* tfhd tf_flags */
#define FFLMP4_TFHD_BASE_DATA_OFFSET	0x01
#define FFLMP4_TFHD_SAMPLE_DESC		0x02
#define FFLMP4_TFHD_DURATION		0x08
#define FFLMP4_TFHD_SIZE		0x10
#define FFLMP4_TFHD_FLAGS		0x20

/* sample_is_non_sync_sample */
#define FFLMP4_SAMPLE_NON_SYNC		0x10000

/* how much of a track reader's memory its fragment runs may take */
typedef struct FflMp4ReadQuota {
	uint64_t reserve;		/* +0x00 */
	uint64_t size;			/* +0x08 */
	uint64_t used;			/* +0x10 */
} FflMp4ReadQuota; /* 0x18 */

/* the memory a track reader reads its samples' metadata into */
typedef struct FflMp4ReadBuffer {
	FflMp4ReadQuota quota;		/* +0x00 */
	FflMp4RandomAccessTable random_access; /* +0x18 */
	FflMp4FragTraf *traf;		/* +0x20 */
	FflMp4FragRun *run;		/* +0x24 */
	uint32_t run_sample;		/* +0x28 */
	uint64_t run_data;		/* +0x30 */
	uint64_t run_time;		/* +0x38 */
} FflMp4ReadBuffer; /* 0x40 */

typedef struct FflMp4ParseOpts {
	int scan_all;			/* +0x00 keep scanning past the first moof */
	int all_moofs;			/* +0x04 list every moof */
} FflMp4ParseOpts;

/* fflmp4_get_box_flags() */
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

/* an MTDT entry: small values are read into memory, larger ones are left in the file */
typedef struct FflMp4MtdtEntry {
	uint32_t type;			/* +0x00 */
	uint8_t utf16;			/* +0x04 */
	uint16_t language;		/* +0x06 */
	uint16_t encoding;		/* +0x08 */
	int loaded;			/* +0x0C */
	union {
		struct {
			uint8_t *data;	/* +0x10 */
			uint64_t size;	/* +0x18 */
		} mem;
		VuMp4Range file;	/* +0x10 */
	} value;
	struct FflMp4MtdtEntry *next;	/* +0x20 */
} FflMp4MtdtEntry; /* 0x28 */

typedef struct FflMp4MtdtList {
	FflMp4MtdtEntry *head;		/* +0x00 */
	FflMp4MtdtEntry *tail;		/* +0x04 */
} FflMp4MtdtList; /* 0x08 */

/* MTDF entry: metadata always held in memory; freed as an FF4 meta item list */
typedef struct FflMp4MtdfEntry {
	uint32_t type;			/* +0x00 */
	uint16_t language;		/* +0x04 */
	uint16_t encoding;		/* +0x06 */
	VuMp4BufSlice value;		/* +0x08 */
	struct FflMp4MtdfEntry *next;	/* +0x18 */
} FflMp4MtdfEntry; /* 0x20 */

typedef struct FflMp4MtdfList {
	FflMp4MtdfEntry *head;		/* +0x00 */
	FflMp4MtdfEntry *tail;		/* +0x04 */
} FflMp4MtdfList; /* 0x08 */

/* protection scheme of a sample entry */
typedef struct FflMp4SinfNode {
	VuMp4BufSlice raw;		/* +0x00 */
	uint32_t *frma;			/* +0x10 original format */
	struct FflMp4SinfNode *next;	/* +0x14 */
} FflMp4SinfNode; /* 0x18 */

typedef struct FflMp4AvccRaw {
	uint8_t configuration_version;	/* +0x00 */
	uint8_t profile_indication;	/* +0x01 */
	uint8_t profile_compatibility;	/* +0x02 */
	uint8_t level_indication;	/* +0x03 */
	uint8_t length_size_byte;	/* +0x04 */
	uint8_t num_sps_byte;		/* +0x05 */
	Ff4NodeBuf *sps_head;		/* +0x08 */
	Ff4NodeBuf *sps_tail;		/* +0x0C */
	uint8_t num_pps;		/* +0x10 */
	Ff4NodeBuf *pps_head;		/* +0x14 */
	Ff4NodeBuf *pps_tail;		/* +0x18 */
} FflMp4AvccRaw; /* 0x1C */

typedef struct FflMp4AvcConfig {
	uint8_t configuration_version;	/* +0x00 */
	uint8_t profile_indication;	/* +0x01 */
	uint8_t profile_compatibility;	/* +0x02 */
	uint8_t level_indication;	/* +0x03 */
	uint8_t length_size_minus_one;	/* +0x04 */
	Ff4NodeBuf *sps_head;		/* +0x08 */
	Ff4NodeBuf *sps_tail;		/* +0x0C */
	Ff4NodeBuf *pps_head;		/* +0x10 */
	Ff4NodeBuf *pps_tail;		/* +0x14 */
} FflMp4AvcConfig; /* 0x18 */

/* GRAP (graphics) sample entry as read from the box */
typedef struct FflMp4GrapRaw {
	uint32_t data_ref_index;	/* +0x00 */
	uint16_t graphics_type;		/* +0x04 */
	uint16_t width;			/* +0x06 */
	uint16_t height;		/* +0x08 */
	uint32_t horiz_res;		/* +0x0C */
	uint32_t vert_res;		/* +0x10 */
	uint16_t frame_count;		/* +0x14 */
	uint16_t depth;			/* +0x16 */
	uint8_t flags;			/* +0x18 */
	uint64_t child_offset;		/* +0x20 */
	uint64_t child_size;		/* +0x28 */
} FflMp4GrapRaw; /* 0x30 */

/* the leading part of a 3STP box */
typedef struct FflMp4Stp3 {
	uint8_t version;		/* +0x00 */
	uint8_t flags;			/* +0x01 */
	uint16_t value[3];		/* +0x02 */
} FflMp4Stp3; /* 0x08 */

typedef struct FflMp4SampleEntry {
	uint32_t kind;			/* +0x00 FFLMP4_ENTRY_* */
	uint32_t format;		/* +0x04 */
	union {
		struct {
			uint32_t data_ref_index;	/* +0x08 */
			uint16_t width;			/* +0x0C */
			uint16_t height;		/* +0x0E */
			uint32_t horiz_res;		/* +0x10 */
			uint32_t vert_res;		/* +0x14 */
			uint16_t frame_count;		/* +0x18 */
			uint8_t compressor_name[32];	/* +0x1A */
			uint16_t depth;			/* +0x3A */
			uint32_t config_type;		/* +0x3C esds or avcC */
			union {
				VuMp4EsdsInfo esds;
				FflMp4AvcConfig avcc;
			} config;			/* +0x40 */
			VuMp4BufSlice *uuid_3dds;	/* +0x68 */
			FflMp4SinfNode *sinf_head;	/* +0x6C */
			FflMp4SinfNode *sinf_tail;	/* +0x70 */
		} video;
		struct {
			uint32_t data_ref_index;	/* +0x08 */
			uint16_t channel_count;		/* +0x0C */
			uint16_t sample_size;		/* +0x0E */
			uint32_t sample_rate;		/* +0x10 */
			VuMp4EsdsInfo esds;		/* +0x18 */
			FflMp4SinfNode *sinf_head;	/* +0x40 */
			FflMp4SinfNode *sinf_tail;	/* +0x44 */
		} audio;
		struct {
			uint32_t data_ref_index;	/* +0x08 */
			VuMp4EsdsInfo esds;		/* +0x10 */
		} odsm;
		struct {
			uint32_t data_ref_index;	/* +0x08 */
			FflMp4SinfNode *sinf_head;	/* +0x0C */
			FflMp4SinfNode *sinf_tail;	/* +0x10 */
		} meta;
		struct {
			uint32_t data_ref_index;	/* +0x08 */
			uint16_t graphics_type;		/* +0x0C */
			uint16_t width;			/* +0x0E */
			uint16_t height;		/* +0x10 */
			uint32_t horiz_res;		/* +0x14 */
			uint32_t vert_res;		/* +0x18 */
			uint16_t frame_count;		/* +0x1C */
			uint16_t depth;			/* +0x1E */
			uint8_t flags;			/* +0x20 */
			uint32_t config_type;		/* +0x24 3STP */
			FflMp4Stp3 stp3;		/* +0x28 */
		} grap;
		struct {
			uint32_t data_ref_index;	/* +0x08 */
		} simple;
	} u;
	struct FflMp4SampleEntry *next;	/* +0x78 */
} FflMp4SampleEntry; /* 0x80 */

typedef struct FflMp4SampleDescList {
	uint32_t track_index;		/* +0x00 */
	FflMp4SampleEntry *head;	/* +0x04 */
	FflMp4SampleEntry *tail;	/* +0x08 */
} FflMp4SampleDescList; /* 0x0C */

/* object descriptor (MP4_OD) header */
typedef struct FflMp4OdRaw {
	uint16_t header;		/* +0x00 ObjectDescriptorID:10 URL_Flag:1 */
	uint64_t child_offset;		/* +0x08 */
	uint64_t child_size;		/* +0x10 */
} FflMp4OdRaw; /* 0x18 */

/* IPMP descriptor */
typedef struct FflMp4IpmpRaw {
	uint8_t id;			/* +0x00 IPMP_DescriptorID */
	uint16_t type;			/* +0x02 IPMPS_Type */
	VuMp4BufSlice data;		/* +0x08 */
} FflMp4IpmpRaw; /* 0x18 */

#define FFLMP4_OD_TAG_IPMP_PTR		0x0A
#define FFLMP4_OD_TAG_IPMP		0x0B
#define FFLMP4_OD_TAG_ES_ID_REF		0x0F
#define FFLMP4_OD_TAG_MP4_OD		0x11
#define FFLMP4_OD_CMD_OD_UPDATE		0x01
#define FFLMP4_OD_CMD_IPMP_UPDATE	0x05

/* track references: one group per reference type */
typedef struct FflMp4TrefList {
	Ff4NodeGroup *head;		/* +0x00 */
	Ff4NodeGroup *tail;		/* +0x04 */
} FflMp4TrefList; /* 0x08 */

/* MTSM header (MTHD) */
typedef struct FflMp4MtsmHeader {
	uint64_t creation_time;		/* +0x00 */
	uint64_t modification_time;	/* +0x08 */
	uint32_t mtsm_id;		/* +0x10 */
} FflMp4MtsmHeader; /* 0x18 */

typedef struct FflMp4MdstList {
	Ff4NodeTriple *head;		/* +0x00 */
	Ff4NodeTriple *tail;		/* +0x04 */
} FflMp4MdstList; /* 0x08 */

/* one MTSM (meta sample) box */
typedef struct FflMp4MtsmEntry {
	FflMp4MtsmHeader *mthd;		/* +0x00 */
	VuMp4DrefList *dref;		/* +0x04 */
	FflMp4SampleDescList *stsd;	/* +0x08 */
	FflMp4MdstList *mdst;		/* +0x0C */
	struct FflMp4MtsmEntry *next;	/* +0x10 */
} FflMp4MtsmEntry; /* 0x14 */

typedef struct FflMp4MtsmList {
	FflMp4MtsmEntry *head;		/* +0x00 */
	FflMp4MtsmEntry *tail;		/* +0x04 */
} FflMp4MtsmList; /* 0x08 */

#define FFLMP4_MTDT_ZPCK	10	/* MTDT entry type of the zpck header */

/* a track's media duration, as set by the caller */
typedef struct FflMp4TrackDuration {
	uint32_t track_index;		/* +0x00 */
	uint64_t duration;		/* +0x08 */
} FflMp4TrackDuration; /* 0x10 */

/* durations of one track, worked out on demand */
typedef struct FflMp4TrackTimes {
	uint32_t track_index;		/* +0x00 */
	uint64_t duration;		/* +0x08 */
	uint64_t frag_duration;		/* +0x10 with the fragments */
	struct FflMp4TrackTimes *next;	/* +0x18 */
} FflMp4TrackTimes; /* 0x20 */

typedef struct FflMp4TimesList {
	FflMp4TrackTimes *head;		/* +0x00 */
	FflMp4TrackTimes *tail;		/* +0x04 */
} FflMp4TimesList; /* 0x08 */

typedef struct FflMp4MovieTimes {
	uint64_t duration;		/* +0x00 */
	uint64_t frag_duration;		/* +0x08 */
	uint64_t longest;		/* +0x10 longest track */
	uint64_t frag_longest;		/* +0x18 */
	FflMp4TimesList list;		/* +0x20 */
} FflMp4MovieTimes; /* 0x28 */

/* an opened file */
typedef struct FflMp4File {
	VuMp4Context *ctx;		/* +0x000 */
	void *io;			/* +0x004 */
	FflMp4ParseOpts opts;		/* +0x008 */
	FflMp4FileInfo info;		/* +0x010 */
	FflMp4MovieTimes times;		/* +0x1C0 */
	FflMp4ReaderList readers;	/* +0x1E8 */
	FflMp4FragState *frag;		/* +0x1F0 */
} FflMp4File; /* 0x1F8 */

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

#define FFLMP4_CACHE_RUN	1000	/* entries a cache reads at most at once */

int fflmp4_free_track_list(VuMp4Context *ctx, FflMp4Track *head);

/* fflmp4_box.c */
int fflmp4_read_mtdt_entry_hdr_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t avail,
				  uint32_t *out_type, uint64_t *out_size, uint32_t *out_hdr_len);
int fflmp4_read_mtdt_entry_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				   uint64_t avail, uint32_t *out_type, uint64_t *out_size,
				   uint32_t *out_hdr_len);
int fflmp4_calc_tfra_entry_size(uint32_t version_flags, uint32_t length_sizes, uint32_t *out_size);
int fflmp4_parse_dref_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      VuMp4ElstHdrRaw *out);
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
int fflmp4_parse_time_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      FflMp4TimeHdrRaw *out);
int fflmp4_parse_list_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      VuMp4ElstHdrRaw *out);
int fflmp4_parse_prof_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  VuMp4ElstHdrRaw *out);
int fflmp4_parse_iods(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4IodsRaw *out);
int fflmp4_parse_iod_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			 FflMp4IodRaw *out);
int fflmp4_parse_es_id_inc_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
			       uint64_t size, uint32_t *out_track_id);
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
int fflmp4_parse_od_hdr(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			FflMp4OdRaw *out);
int fflmp4_parse_es_id_ref(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			   uint16_t *out_es_id);
int fflmp4_parse_ipmp_ptr(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  uint8_t *out_id);
int fflmp4_parse_ipmp_desc(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			   FflMp4IpmpRaw *out);
int fflmp4_parse_stsd_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      VuMp4ElstHdrRaw *out);
int fflmp4_parse_grap_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			    FflMp4GrapRaw *out);
int fflmp4_parse_avcc_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  FflMp4AvccRaw *out);
int fflmp4_parse_frma_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  uint32_t *out_format);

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
int fflmp4_parse_mtdt_entry_box_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t avail,
				   VuMp4BoxHeader *out);
int fflmp4_parse_mtdt_entry_box_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				    uint64_t avail, VuMp4BoxHeader *out);
int fflmp4_get_box_flags(const FflMp4FileInfo *info, uint32_t *out_flags);
int fflmp4_parse_mtdf_entries(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      uint32_t count, FflMp4MtdfList *list);
int fflmp4_read_mtdf_entries(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			     uint32_t count, FflMp4MtdfList *list);
int fflmp4_parse_mdst_entries(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      uint32_t count, FflMp4MdstList *list);
int fflmp4_parse_dinf_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  VuMp4ElstHdrRaw *out);
int fflmp4_parse_mtsm_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  FflMp4MtsmList *list);
int fflmp4_read_mtsm(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		     FflMp4MtsmList *list);
int fflmp4_parse_ipmp_update_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				 uint64_t size, Ff4MetaDataList *list);
int fflmp4_parse_od_children_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				 uint64_t size, Ff4TrefEntry *od);
int fflmp4_parse_od_update_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
			       uint64_t size, Ff4MetaDataList *list);
int fflmp4_parse_od_cmds_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			     Ff4MetaDataList *list);
int fflmp4_read_od_cmds(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			Ff4MetaDataList *list);
int fflmp4_read_uuid_list(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  FflMp4UuidList *list);
int fflmp4_parse_sinf_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  FflMp4SinfNode *sinf);
int fflmp4_parse_sample_entry_children(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				       uint64_t size, uint32_t handler, FflMp4SampleEntry *entry);
int fflmp4_parse_sample_entries_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				    uint64_t size, uint64_t handler_type, uint32_t count,
				    FflMp4SampleDescList *list);
int fflmp4_read_sample_entries(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			       uint32_t handler_type, uint32_t count, FflMp4SampleDescList *list);
int fflmp4_parse_tref_ids_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      Ff4NodeGroup *group);
int fflmp4_parse_tref_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  int64_t type, FflMp4TrefList *list);
int fflmp4_read_tref(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, int64_t type,
		     FflMp4TrefList *list);
int fflmp4_parse_mtdt_entries(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			      uint32_t count, uint32_t max_loaded, FflMp4MtdtList *list);
int fflmp4_read_zpck(VuMp4Context *ctx, void *io, const FflMp4UuidChild *mtdt, Ff4ZpckHeader *out);
int fflmp4_parse_iod_children(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      FflMp4Iod *iod);
int fflmp4_parse_iod_desc(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  FflMp4Iod **out_iod);
int fflmp4_read_iod(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		    FflMp4Iod **out_iod);

/* fflmp4_list.c */
int fflmp4_free_uuid_children(VuMp4Context *ctx, FflMp4UuidChild *head);
int fflmp4_free_moof_list(VuMp4Context *ctx, FflMp4MoofNode *head);
int fflmp4_free_tfra_list(VuMp4Context *ctx, FflMp4TfraNode *head);
int vump4_free_trex_list(VuMp4Context *ctx, VuMp4TrexNode *head);
int fflmp4_free_moov(VuMp4Context *ctx, FflMp4Moov *moov);
int fflmp4_free_file_info(VuMp4Context *ctx, FflMp4FileInfo *info);
int fflmp4_free_track_boxes(VuMp4Context *ctx, uint32_t track_index, FflMp4FileInfo *info);
int fflmp4_count_tracks(FflMp4Track *head, uint32_t *out_count);
int fflmp4_count_track_boxes(FflMp4TrackBoxes *head, uint32_t *out_count);
int fflmp4_count_uuid_children(FflMp4UuidChild *head, uint32_t type, uint32_t *out_count);
int fflmp4_get_track(FflMp4Track *head, uint32_t track_index, FflMp4Track **out_track);
int fflmp4_find_track_boxes(FflMp4TrackBoxes *head, uint32_t track_index,
			    FflMp4TrackBoxes **out_boxes);
int fflmp4_find_track_index(FflMp4Track *head, uint32_t track_id, uint32_t *out_index);
int fflmp4_get_uuid_child_nth(FflMp4UuidChild *head, uint32_t index, FflMp4UuidChild **out_child);
int fflmp4_get_uuid_child(FflMp4UuidChild *head, uint32_t type, uint32_t index,
			  FflMp4UuidChild **out_child);
int fflmp4_get_usmt_child(FflMp4Moov *moov, uint32_t track_index, uint32_t type, uint32_t index,
			  FflMp4UuidChild **out_child);
int fflmp4_get_mtdt_entry(FflMp4MtdtEntry *head, uint32_t index, FflMp4MtdtEntry **out_entry);
int fflmp4_find_mtdt_entry(FflMp4MtdtEntry *head, uint32_t index, uint32_t type, int language,
			   int encoding, uint32_t *out_index, FflMp4MtdtEntry **out_entry);
int fflmp4_find_mtsm_entry(FflMp4MtsmEntry *head, uint32_t id, FflMp4MtsmEntry **out_entry,
			   uint32_t *out_index);
int fflmp4_get_zpck_pair(Ff4NodePair *head, uint32_t index, Ff4NodePair **out_pair);
int fflmp4_get_mtsm_entry(FflMp4MtsmEntry *head, uint32_t index, FflMp4MtsmEntry **out_entry);
int fflmp4_find_elst_entry(VuMp4ElstEntry *head, uint64_t time, VuMp4ElstEntry **out_entry,
			   uint64_t *out_start);
int fflmp4_get_sample_entry(FflMp4SampleEntry *head, uint32_t index, FflMp4SampleEntry **out_entry);
int fflmp4_find_mtdf_entry(FflMp4MtdfEntry *head, uint32_t index, uint32_t type, int language,
			   int encoding, uint32_t *out_index, FflMp4MtdfEntry **out_entry);
int fflmp4_free_mtdt_entries(VuMp4Context *ctx, FflMp4MtdtEntry *head);
int fflmp4_free_mdst(VuMp4Context *ctx, FflMp4MdstList *mdst);
int fflmp4_free_sinf_list(VuMp4Context *ctx, FflMp4SinfNode *head);
int fflmp4_free_esds(VuMp4Context *ctx, VuMp4EsdsInfo *esds);
int fflmp4_free_sample_entries(VuMp4Context *ctx, FflMp4SampleEntry *head);
int fflmp4_free_mtdt_list(VuMp4Context *ctx, FflMp4MtdtList *list);
int fflmp4_free_sample_desc_list(VuMp4Context *ctx, FflMp4SampleDescList *list);
int fflmp4_free_mtsm_header(VuMp4Context *ctx, FflMp4MtsmHeader *mthd);
int fflmp4_free_mtsm_entries(VuMp4Context *ctx, FflMp4MtsmEntry *head);
int fflmp4_free_mtsm_list(VuMp4Context *ctx, FflMp4MtsmList *list);
int fflmp4_free_mtdf_list(VuMp4Context *ctx, FflMp4MtdfList *list);
int fflmp4_free_tref_list(VuMp4Context *ctx, FflMp4TrefList *list);
int fflmp4_free_avcc_raw(VuMp4Context *ctx, FflMp4AvccRaw *raw);
int fflmp4_free_es_track_id(VuMp4Context *ctx, uint32_t *track_id);
int fflmp4_free_iod(VuMp4Context *ctx, FflMp4Iod *iod);
int fflmp4_free_iod_ref(VuMp4Context *ctx, FflMp4Iod **ref);
int fflmp4_free_od_list(VuMp4Context *ctx, Ff4MetaDataList *list);
int fflmp4_count_mtdt_entries(FflMp4MtdtEntry *head, uint32_t *out_count);
int fflmp4_count_mtsm_entries(FflMp4MtsmEntry *head, uint32_t *out_count);
int fflmp4_count_sample_entries(FflMp4SampleEntry *head, uint32_t *out_count);
int fflmp4_count_od_entries(Ff4TrefEntry *head, uint32_t *out_count);
int fflmp4_count_ipmp_ptrs(Ff4NodeU8 *head, uint32_t *out_count);
int fflmp4_count_ipmp_descs(Ff4MetaItemNode *head, uint32_t *out_count);
int fflmp4_get_sinf_entry(FflMp4SinfNode *head, uint32_t index, FflMp4SinfNode **out_entry);
int fflmp4_get_es_id_ref(Ff4NodeU32 *head, uint32_t index, Ff4NodeU32 **out_ref);
int fflmp4_get_od_entry(Ff4TrefEntry *head, uint32_t index, Ff4TrefEntry **out_entry);
int fflmp4_get_ipmp_ptr(Ff4NodeU8 *head, uint32_t index, Ff4NodeU8 **out_ptr);
int fflmp4_get_ipmp_desc(Ff4MetaItemNode *head, uint32_t index, Ff4MetaItemNode **out_desc);
int fflmp4_free_uuid_nodes(VuMp4Context *ctx, FflMp4UuidNode *node);
int fflmp4_free_uuid_list(VuMp4Context *ctx, FflMp4UuidList *list);
int fflmp4_count_uuid_nodes(FflMp4UuidNode *head, uint32_t *out_count);
int fflmp4_get_uuid_nth(FflMp4UuidNode *head, uint32_t index, FflMp4UuidNode **out_node);
int fflmp4_find_uuid(FflMp4UuidNode *head, uint32_t start, const uint32_t *usertype,
		     FflMp4UuidNode **out_node, uint32_t *out_index);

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
int fflmp4_set_track_duration(const FflMp4TrackDuration *param, FflMp4File *file);
int fflmp4_get_edit_duration(FflMp4File *file, uint32_t track_index, uint64_t *out_duration);
int fflmp4_get_track_duration(FflMp4File *file, uint32_t track_index, uint64_t *out_duration);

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
int fflmp4_find_reader(FflMp4TrackReader *head, uint32_t track_index,
		       FflMp4TrackReader **out_reader);
int fflmp4_free_readers(int all, FflMp4File *file);
int fflmp4_plan_tables(VuMp4Context *ctx, const FflMp4FragState *frag,
		       const FflMp4TrackBoxes *boxes, uint64_t size, FflMp4TrackReader *reader);
int fflmp4_replan_readers(FflMp4File *file);
int fflmp4_add_reader(FflMp4File *file, uint32_t track_index);
int fflmp4_remove_reader(FflMp4File *file, uint32_t track_index);
int fflmp4_get_reader(FflMp4File *file, uint32_t track_index, FflMp4TrackReader **out_reader);
int fflmp4_find_track_times(FflMp4TrackTimes *head, uint32_t track_index,
			    FflMp4TrackTimes **out_times);
int fflmp4_add_track_times(VuMp4Context *ctx, uint32_t track_index, FflMp4MovieTimes *times);
int fflmp4_is_all_sync(FflMp4File *file, const FflMp4Track *track, int *out_all_sync);
int fflmp4_free_read_buffer(VuMp4Context *ctx, int all, FflMp4TrackReader *reader);
int fflmp4_is_in_fragments(FflMp4File *file, uint32_t track_index, uint64_t time, int inclusive,
			   int *out_in_fragments);
int fflmp4_release_runs(FflMp4File *file, uint32_t track_index);
int fflmp4_release_tables(FflMp4File *file, uint32_t track_index);
int fflmp4_get_frag_span(FflMp4FragMoof *moofs, uint32_t track_index, uint32_t *out_first,
			 uint32_t *out_second, uint64_t *out_start, uint64_t *out_end);
int fflmp4_alloc_frag_state(VuMp4Context *ctx, FflMp4Track *trak_head, FflMp4FragState **out_frag);
int fflmp4_free_frag_state(VuMp4Context *ctx, FflMp4FragState **pfrag);

/* fflmp4_frag.c */
int fflmp4_set_cache_percent(const uint32_t *percent, FflMp4File *file);
int fflmp4_order_moofs(const FflMp4FragMoof *moofs, uint32_t *out_first, uint32_t *out_second);
int fflmp4_find_run(FflMp4FragRun *head, uint64_t time, FflMp4FragRun **out_run);
int fflmp4_free_runs(VuMp4Context *ctx, FflMp4FragRun **phead);
int fflmp4_get_runs_size(FflMp4FragRun *head, int all, uint64_t *out_size);
int fflmp4_get_run_sample(const FflMp4FragTraf *traf, const FflMp4FragRun *run, uint32_t sample,
			  FflMp4FragSample *out);
int fflmp4_find_tfra(FflMp4TfraNode *head, uint32_t track_id, FflMp4TfraNode **out_tfra);
int fflmp4_search_random_access(const FflMp4RandomAccessTable *table, uint32_t reserved,
				uint64_t time, FflMp4RandomAccess **out_entry);
int fflmp4_get_traf(FflMp4FragMoof *moof, uint32_t track_index, FflMp4FragTraf **out_traf);
int fflmp4_append_run(FflMp4FragRun *run, FflMp4FragTraf *traf);
int fflmp4_remove_run(VuMp4Context *ctx, FflMp4FragRun *run, FflMp4FragTraf *traf);
int fflmp4_copy_run(VuMp4Context *ctx, const FflMp4FragRun *src, FflMp4ReadQuota *read,
		    FflMp4FragRun **out_run);
int fflmp4_copy_traf(VuMp4Context *ctx, const FflMp4FragTraf *src, FflMp4ReadQuota *read,
		     FflMp4FragTraf *dst);
int fflmp4_drop_runs(VuMp4Context *ctx, int all, FflMp4ReadQuota *read, FflMp4FragTraf *traf);
int fflmp4_clear_moof(VuMp4Context *ctx, FflMp4TrackReader *readers, FflMp4FragMoof *moof);
int fflmp4_read_traf_header(VuMp4Context *ctx, void *io, const FflMp4Moov *moov,
			    FflMp4FragTraf *traf);
int fflmp4_read_trun(VuMp4Context *ctx, void *io, uint32_t index, uint64_t data_offset,
		     uint64_t base_time, uint64_t base_data_offset, const VuMp4BoxHeader *box,
		     FflMp4FragRun *run);
int fflmp4_load_run_entries(VuMp4Context *ctx, void *io, const FflMp4FragTraf *traf);
int fflmp4_read_next_run(VuMp4Context *ctx, void *io, const VuMp4BoxHeader *box,
			 FflMp4ReadQuota *read, FflMp4FragTraf *traf);
int fflmp4_init_moof_trafs(FflMp4File *file, uint32_t index);
int fflmp4_sort_random_access(VuMp4Context *ctx, FflMp4RandomAccessTable *table);
int fflmp4_read_tfra_entry(VuMp4Context *ctx, Ff4BufStream *stream, const FflMp4TfraNode *tfra,
			   uint32_t entry_size, FflMp4RandomAccess *out);
int fflmp4_load_random_access(VuMp4Context *ctx, void *io, const FflMp4FileInfo *info,
			      uint32_t track_index, FflMp4ReadBuffer *read);
int fflmp4_scan_traf(VuMp4Context *ctx, void *io, int skip_offset_runs, uint64_t moof_offset,
		     uint32_t track_index, const FflMp4RandomAccess *entry, uint64_t time,
		     FflMp4ReadQuota *read, FflMp4FragTraf *traf);
int fflmp4_get_frag_sample(FflMp4File *file, uint32_t track_index, uint64_t time, int inclusive,
			   int with_chunk, uint64_t *out_time, FflMp4SampleInfo *out);
int fflmp4_find_frag_end(FflMp4File *file, uint32_t track_index, uint64_t time, uint64_t *out_end);
int fflmp4_read_moof(FflMp4File *file, uint32_t track_index, const FflMp4RandomAccess *entry,
		     uint64_t time, FflMp4FragMoof *moof);
int fflmp4_seek_frag(FflMp4File *file, uint32_t track_index, uint64_t time);

#endif /* FFLMP4_INTERNAL_H */
