#ifndef VUMP4_INTERNAL_H
#define VUMP4_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

/* Return / error codes */
#define VUMP4_OK                  0
#define VUMP4_ERR_INVALID_ARG     1
#define VUMP4_ERR_UNSUPPORTED     2
#define VUMP4_ERR_NO_MEMORY       0x100
#define VUMP4_ERR_IO              0x101
#define VUMP4_ERR_NOT_FOUND       0x200
#define VUMP4_ERR_OVERFLOW        0x201
#define VUMP4_ERR_FORMAT          0x1000
#define VUMP4_ERR_INTERNAL        0x10000000

/* FourCC constants */
#define VUMP4_FOURCC(a, b, c, d) \
    (((uint32_t)(uint8_t)(a) << 24) | ((uint32_t)(uint8_t)(b) << 16) | \
     ((uint32_t)(uint8_t)(c) << 8)  | ((uint32_t)(uint8_t)(d)))

#define FOURCC_FTYP VUMP4_FOURCC('f','t','y','p')
#define FOURCC_MOOV VUMP4_FOURCC('m','o','o','v')
#define FOURCC_MVHD VUMP4_FOURCC('m','v','h','d')
#define FOURCC_MVEX VUMP4_FOURCC('m','v','e','x')
#define FOURCC_MEHD VUMP4_FOURCC('m','e','h','d')
#define FOURCC_TREX VUMP4_FOURCC('t','r','e','x')
#define FOURCC_LEVA VUMP4_FOURCC('l','e','v','a')
#define FOURCC_PSSH VUMP4_FOURCC('p','s','s','h')
#define FOURCC_FREE VUMP4_FOURCC('f','r','e','e')
#define FOURCC_TRAK VUMP4_FOURCC('t','r','a','k')
#define FOURCC_TKHD VUMP4_FOURCC('t','k','h','d')
#define FOURCC_EDTS VUMP4_FOURCC('e','d','t','s')
#define FOURCC_ELST VUMP4_FOURCC('e','l','s','t')
#define FOURCC_MDIA VUMP4_FOURCC('m','d','i','a')
#define FOURCC_MDHD VUMP4_FOURCC('m','d','h','d')
#define FOURCC_HDLR VUMP4_FOURCC('h','d','l','r')
#define FOURCC_MINF VUMP4_FOURCC('m','i','n','f')
#define FOURCC_VMHD VUMP4_FOURCC('v','m','h','d')
#define FOURCC_SMHD VUMP4_FOURCC('s','m','h','d')
#define FOURCC_STHD VUMP4_FOURCC('s','t','h','d')
#define FOURCC_DINF VUMP4_FOURCC('d','i','n','f')
#define FOURCC_DREF VUMP4_FOURCC('d','r','e','f')
#define FOURCC_URL  VUMP4_FOURCC('u','r','l',' ')
#define FOURCC_URN  VUMP4_FOURCC('u','r','n',' ')
#define FOURCC_STBL VUMP4_FOURCC('s','t','b','l')
#define FOURCC_STSD VUMP4_FOURCC('s','t','s','d')
#define FOURCC_SBGP VUMP4_FOURCC('s','b','g','p')
#define FOURCC_SGPD VUMP4_FOURCC('s','g','p','d')
#define FOURCC_STYP VUMP4_FOURCC('s','t','y','p')
#define FOURCC_SIDX VUMP4_FOURCC('s','i','d','x')
#define FOURCC_SSIX VUMP4_FOURCC('s','s','i','x')
#define FOURCC_MOOF VUMP4_FOURCC('m','o','o','f')
#define FOURCC_TRAF VUMP4_FOURCC('t','r','a','f')
#define FOURCC_TFHD VUMP4_FOURCC('t','f','h','d')
#define FOURCC_TFDT VUMP4_FOURCC('t','f','d','t')
#define FOURCC_TRUN VUMP4_FOURCC('t','r','u','n')
#define FOURCC_SENC VUMP4_FOURCC('s','e','n','c')
#define FOURCC_SAIZ VUMP4_FOURCC('s','a','i','z')
#define FOURCC_SAIO VUMP4_FOURCC('s','a','i','o')
#define FOURCC_SUBS VUMP4_FOURCC('s','u','b','s')
#define FOURCC_UUID VUMP4_FOURCC('u','u','i','d')
#define FOURCC_SINF VUMP4_FOURCC('s','i','n','f')
#define FOURCC_RINF VUMP4_FOURCC('r','i','n','f')
#define FOURCC_FRMA VUMP4_FOURCC('f','r','m','a')
#define FOURCC_SCHI VUMP4_FOURCC('s','c','h','i')
#define FOURCC_TENC VUMP4_FOURCC('t','e','n','c')
#define FOURCC_STVI VUMP4_FOURCC('s','t','v','i')
#define FOURCC_ESDS VUMP4_FOURCC('e','s','d','s')
#define FOURCC_AVCC VUMP4_FOURCC('a','v','c','C')
#define FOURCC_AVCN VUMP4_FOURCC('a','v','c','n')
#define FOURCC_BTRT VUMP4_FOURCC('b','t','r','t')
#define FOURCC_DDTS VUMP4_FOURCC('d','d','t','s')
#define FOURCC_DAC3 VUMP4_FOURCC('d','a','c','3')
#define FOURCC_DEC3 VUMP4_FOURCC('d','e','c','3')
#define FOURCC_3DDS VUMP4_FOURCC('3','D','D','S')
#define FOURCC_3STP VUMP4_FOURCC('3','S','T','P')
#define FOURCC_VIDE VUMP4_FOURCC('v','i','d','e')
#define FOURCC_SOUN VUMP4_FOURCC('s','o','u','n')
#define FOURCC_SUBT VUMP4_FOURCC('s','u','b','t')
#define FOURCC_ODSM VUMP4_FOURCC('o','d','s','m')
#define FOURCC_META VUMP4_FOURCC('m','e','t','a')
#define FOURCC_GRAP VUMP4_FOURCC('G','R','A','P')
#define FOURCC_BKDT VUMP4_FOURCC('B','K','D','T')
#define FOURCC_PKDT VUMP4_FOURCC('P','K','D','T')
#define FOURCC_SEIG VUMP4_FOURCC('s','e','i','g')
#define FOURCC_TELE VUMP4_FOURCC('t','e','l','e')
#define FOURCC_MP4V VUMP4_FOURCC('m','p','4','v')
#define FOURCC_ENCV VUMP4_FOURCC('e','n','c','v')
#define FOURCC_ENCM VUMP4_FOURCC('e','n','c','m')
#define FOURCC_PNG  VUMP4_FOURCC('P','N','G',' ')
#define FOURCC_LBIN VUMP4_FOURCC('L','B','I','N')

/* Sample entry kind enums */
#define VUMP4_ENTRY_VIDEO_BASIC    1
#define VUMP4_ENTRY_VIDEO_AVC      2
#define VUMP4_ENTRY_AUDIO_ESDS     3
#define VUMP4_ENTRY_AUDIO_DDTS     4
#define VUMP4_ENTRY_AUDIO_DAC3     5
#define VUMP4_ENTRY_AUDIO_DEC3     6
#define VUMP4_ENTRY_ODSM           7
#define VUMP4_ENTRY_BKDT           8
#define VUMP4_ENTRY_META           9
#define VUMP4_ENTRY_PKDT           10
#define VUMP4_ENTRY_GRAP_BASIC     11
#define VUMP4_ENTRY_GRAP_3STP      12
#define VUMP4_ENTRY_SUBT           13

/* Big-endian read helpers */
static inline uint16_t vump4_be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static inline uint32_t vump4_be24(const uint8_t *p)
{
    return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
}

static inline uint32_t vump4_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}

static inline uint64_t vump4_be64(const uint8_t *p)
{
    return ((uint64_t)vump4_be32(p) << 32) | (uint64_t)vump4_be32(p + 4);
}

/* =========================================================================
 * Context and parser core structures
 * ========================================================================= */

#ifdef VUMP4_FF4_SESSION
/* the parser's context is the FF4 session (same 0x60-byte layout) */
#include "ff4_internal.h"
typedef struct Ff4SessionImpl VuMp4Context;
#else
typedef struct VuMp4Context {
    void *user_ctx;                                                             /* +0x00 */
    int (*read_fn)(void *io, void *buf, uint64_t size, uint64_t *out_read);     /* +0x04 */
    void *reserved_08;                                                          /* +0x08 */
    int (*seek_fn)(void *io, int64_t offset, int whence);                       /* +0x0C */
    void *reserved_10;                                                          /* +0x10 */
    void *reserved_14;                                                          /* +0x14 */
    void *(*malloc_fn)(void *user_ctx, uint64_t size);                          /* +0x18 */
    void (*free_fn)(void *user_ctx, void *ptr);                                 /* +0x1C */
    void *reserved_20;                                                          /* +0x20 */
    void *reserved_24;                                                          /* +0x24 */
    int (*memcmp_fn)(void *user_ctx, const void *a, const void *b, uint64_t n); /* +0x28 */
    void *(*memcpy_fn)(void *user_ctx, void *dst, uint64_t dst_sz,
                       const void *src, uint64_t src_sz);                       /* +0x2C */
    void *reserved_30;                                                          /* +0x30 */
    void *(*memset_fn)(void *user_ctx, void *dst, int val, uint64_t n);         /* +0x34 */
    uint32_t pool_limit_enabled;                                                /* +0x38 */
    uint32_t pad_3c;                                                            /* +0x3C */
    uint64_t pool1_limit;                                                       /* +0x40 */
    uint64_t pool2_limit;                                                       /* +0x48 */
    uint64_t pool1_used;                                                        /* +0x50 */
    uint64_t pool2_used;                                                        /* +0x58 */
} VuMp4Context; /* 0x60 */
#endif

typedef struct VuMp4Range {
    uint64_t offset;                                                            /* +0x00 */
    uint64_t size;                                                              /* +0x08 */
} VuMp4Range; /* 0x10 */

typedef struct VuMp4BufSlice {
    void    *data;                                                              /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t size;                                                              /* +0x08 */
} VuMp4BufSlice; /* 0x10 */

typedef struct VuMp4BoxHeader {
    uint32_t type;                                                              /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t box_offset;                                                        /* +0x08 */
    uint64_t box_size;                                                          /* +0x10 */
    uint64_t payload_offset;                                                    /* +0x18 */
    uint64_t payload_size;                                                      /* +0x20 */
} VuMp4BoxHeader; /* 0x28 */

typedef struct VuMp4PoolHeader {
    uint8_t  magic[3];                                                          /* +0x00 "FF4" */
    uint8_t  pool_id;                                                           /* +0x03 1 or 2 */
    uint32_t total_size;                                                        /* +0x04 */
} VuMp4PoolHeader; /* 0x08 */

/* =========================================================================
 * Init segment (ftyp / moov) structures
 * ========================================================================= */

typedef struct VuMp4ElstEntry {
    uint64_t segment_duration;                                                  /* +0x00 */
    int64_t  media_time;                                                        /* +0x08 */
    int16_t  media_rate_integer;                                                /* +0x10 */
    int16_t  media_rate_fraction;                                               /* +0x12 */
    struct VuMp4ElstEntry *next;                                                /* +0x14 */
} VuMp4ElstEntry; /* 0x18 */

typedef struct VuMp4ElstList {
    uint32_t track_index;                                                       /* +0x00 */
    VuMp4ElstEntry *head;                                                       /* +0x04 */
    VuMp4ElstEntry *tail;                                                       /* +0x08 */
} VuMp4ElstList; /* 0x0C */

typedef struct VuMp4DrefEntry {
    uint32_t type;                                                              /* +0x00 'url ' or 'urn ' */
    uint32_t pad_04;                                                            /* +0x04 */
    VuMp4BufSlice str1;                                                         /* +0x08 (url location or urn name) */
    VuMp4BufSlice str2;                                                         /* +0x18 (urn location) */
    struct VuMp4DrefEntry *next;                                                /* +0x28 */
    uint32_t pad_2c;                                                            /* +0x2C */
} VuMp4DrefEntry; /* 0x30 */

typedef struct VuMp4DrefList {
    VuMp4DrefEntry *head;                                                       /* +0x00 */
    VuMp4DrefEntry *tail;                                                       /* +0x04 */
} VuMp4DrefList; /* 0x08 */

typedef struct VuMp4NaluNode {
    void    *data;                                                              /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t size;                                                              /* +0x08 */
    struct VuMp4NaluNode *next;                                                 /* +0x10 */
    uint32_t pad_14;                                                            /* +0x14 */
} VuMp4NaluNode; /* 0x18 */

typedef struct VuMp4AvcConfig {
    uint8_t  configuration_version;                                             /* +0x00 */
    uint8_t  profile_indication;                                                /* +0x01 */
    uint8_t  profile_compatibility;                                             /* +0x02 */
    uint8_t  level_indication;                                                  /* +0x03 */
    uint8_t  length_size_minus_one;                                             /* +0x04 */
    uint8_t  pad_05[3];                                                         /* +0x05 */
    VuMp4NaluNode *sps_head;                                                    /* +0x08 */
    VuMp4NaluNode *sps_tail;                                                    /* +0x0C */
    VuMp4NaluNode *pps_head;                                                    /* +0x10 */
    VuMp4NaluNode *pps_tail;                                                    /* +0x14 */
    uint32_t has_ext;                                                           /* +0x18 */
    uint8_t  chroma_format;                                                     /* +0x1C */
    uint8_t  bit_depth_luma_minus8;                                             /* +0x1D */
    uint8_t  bit_depth_chroma_minus8;                                           /* +0x1E */
    uint8_t  pad_1f;                                                            /* +0x1F */
    VuMp4NaluNode *sps_ext_head;                                                /* +0x20 */
    VuMp4NaluNode *sps_ext_tail;                                                /* +0x24 */
} VuMp4AvcConfig; /* 0x28 */

typedef struct VuMp4DecoderConfig {
    uint8_t  object_type_indication;                                            /* +0x00 */
    uint8_t  stream_type;                                                       /* +0x01 */
    uint8_t  up_stream;                                                         /* +0x02 */
    uint8_t  pad_03;                                                            /* +0x03 */
    uint32_t buffer_size_db;                                                    /* +0x04 */
    uint32_t max_bitrate;                                                       /* +0x08 */
    uint32_t avg_bitrate;                                                       /* +0x0C */
} VuMp4DecoderConfig; /* 0x10 */

typedef struct VuMp4EsdsInfo {
    void    *raw_data;                                                          /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t raw_size;                                                          /* +0x08 */
    VuMp4DecoderConfig *dec_cfg;                                                /* +0x10 */
    uint32_t pad_14;                                                            /* +0x14 */
    void    *dsi_data;                                                          /* +0x18 */
    uint32_t pad_1c;                                                            /* +0x1C */
    uint64_t dsi_size;                                                          /* +0x20 */
} VuMp4EsdsInfo; /* 0x28 */

typedef struct VuMp4TencInfo {
    uint32_t is_encrypted;                                                      /* +0x00 */
    uint8_t  iv_size;                                                           /* +0x04 */
    uint8_t  kid[16];                                                           /* +0x05 */
    uint8_t  pad_15[3];                                                         /* +0x15 */
} VuMp4TencInfo; /* 0x18 */

typedef struct VuMp4SinfNode {
    VuMp4Range box_range;                                                       /* +0x00 */
    VuMp4Range payload_range;                                                   /* +0x10 */
    VuMp4BufSlice raw_payload;                                                  /* +0x20 */
    uint32_t  *frma;                                                            /* +0x30 */
    VuMp4TencInfo *tenc;                                                        /* +0x34 */
    struct VuMp4SinfNode *next;                                                 /* +0x38 */
    uint32_t pad_3c;                                                            /* +0x3C */
} VuMp4SinfNode; /* 0x40 */

typedef struct VuMp4StviInfo {
    uint8_t  single_view_allowed;                                               /* +0x00 */
    uint8_t  pad_01[3];                                                         /* +0x01 */
    uint32_t stereo_scheme;                                                     /* +0x04 */
    void    *ext_data;                                                          /* +0x08 */
    uint32_t pad_0c;                                                            /* +0x0C */
    uint64_t ext_size;                                                          /* +0x10 */
} VuMp4StviInfo; /* 0x18 */

typedef struct VuMp4RinfInfo {
    void    *raw_data;                                                          /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t raw_size;                                                          /* +0x08 */
    uint32_t *frma;                                                             /* +0x10 */
    VuMp4StviInfo *stvi;                                                        /* +0x14 */
} VuMp4RinfInfo; /* 0x18 */

typedef struct VuMp4BtrtInfo {
    uint32_t buffer_size_db;                                                    /* +0x00 */
    uint32_t max_bitrate;                                                       /* +0x04 */
    uint32_t avg_bitrate;                                                       /* +0x08 */
} VuMp4BtrtInfo; /* 0x0C */

typedef struct VuMp4DdtsInfo {
    uint32_t sampling_frequency;                                                /* +0x00 */
    uint32_t max_bitrate;                                                       /* +0x04 */
    uint32_t avg_bitrate;                                                       /* +0x08 */
    uint8_t  pcm_sample_depth;                                                  /* +0x0C */
    uint8_t  frame_duration;                                                    /* +0x0D */
    uint8_t  stream_construction;                                               /* +0x0E */
    uint8_t  core_lfe_present;                                                  /* +0x0F */
    uint8_t  core_layout;                                                       /* +0x10 */
    uint8_t  pad_11;                                                            /* +0x11 */
    uint16_t core_size;                                                         /* +0x12 */
    uint8_t  stereo_downmix;                                                    /* +0x14 */
    uint8_t  representation_type;                                               /* +0x15 */
    uint16_t channel_layout;                                                    /* +0x16 */
} VuMp4DdtsInfo; /* 0x18 */

typedef struct VuMp4Dac3Info {
    uint8_t fscod;                                                              /* +0x00 */
    uint8_t bsid;                                                               /* +0x01 */
    uint8_t bsmod;                                                              /* +0x02 */
    uint8_t acmod;                                                              /* +0x03 */
    uint8_t lfeon;                                                              /* +0x04 */
    uint8_t bit_rate_code;                                                      /* +0x05 */
} VuMp4Dac3Info; /* 0x06 */

typedef struct VuMp4Dec3Info {
    uint16_t data_rate;                                                         /* +0x00 */
    uint8_t  num_ind_sub;                                                       /* +0x02 */
    uint8_t  fscod;                                                             /* +0x03 */
    uint8_t  bsid;                                                              /* +0x04 */
    uint8_t  bsmod;                                                             /* +0x05 */
    uint8_t  acmod;                                                             /* +0x06 */
    uint8_t  lfeon;                                                             /* +0x07 */
    uint8_t  num_dep_sub;                                                       /* +0x08 */
    uint8_t  pad_09;                                                            /* +0x09 */
    uint16_t chan_loc;                                                          /* +0x0A */
} VuMp4Dec3Info; /* 0x0C */

typedef struct VuMp4SampleEntry {
    uint32_t kind;                                                              /* +0x00 */
    uint32_t format;                                                            /* +0x04 */
    union {
        struct {
            uint16_t data_ref_index;                                            /* +0x08 */
            uint16_t width;                                                     /* +0x0A */
            uint16_t height;                                                    /* +0x0C */
            uint16_t pad_0e;                                                    /* +0x0E */
            uint32_t horiz_res;                                                 /* +0x10 */
            uint32_t vert_res;                                                  /* +0x14 */
            uint16_t frame_count;                                               /* +0x18 */
            uint8_t  compressor_name[32];                                       /* +0x1A */
            uint16_t depth;                                                     /* +0x3A */
            VuMp4EsdsInfo  *esds;                                               /* +0x3C */
            VuMp4AvcConfig *avcc;                                               /* +0x40 */
            VuMp4BufSlice  *uuid_3dds;                                          /* +0x44 */
            VuMp4RinfInfo  *rinf;                                               /* +0x48 */
            VuMp4SinfNode  *sinf_head;                                          /* +0x4C */
            VuMp4SinfNode  *sinf_tail;                                          /* +0x50 */
        } video;
        struct {
            uint16_t data_ref_index;                                            /* +0x08 */
            uint16_t channel_count;                                             /* +0x0A */
            uint16_t sample_size;                                               /* +0x0C */
            uint16_t pad_0e;                                                    /* +0x0E */
            uint32_t sample_rate;                                               /* +0x10 */
            VuMp4EsdsInfo *esds;                                                /* +0x14 */
            VuMp4DdtsInfo *ddts;                                                /* +0x18 */
            VuMp4Dac3Info *dac3;                                                /* +0x1C */
            VuMp4Dec3Info *dec3;                                                /* +0x20 */
            VuMp4SinfNode *sinf_head;                                           /* +0x24 */
            VuMp4SinfNode *sinf_tail;                                           /* +0x28 */
        } audio;
        struct {
            uint16_t data_ref_index;                                            /* +0x08 */
            uint16_t pad_0a;                                                    /* +0x0A */
            VuMp4EsdsInfo *esds;                                                /* +0x0C */
        } odsm;
        struct {
            uint16_t data_ref_index;                                            /* +0x08 */
            uint16_t pad_0a;                                                    /* +0x0A */
            VuMp4SinfNode *sinf_head;                                           /* +0x0C */
            VuMp4SinfNode *sinf_tail;                                           /* +0x10 */
        } meta;
        struct {
            uint16_t data_ref_index;                                            /* +0x08 */
            uint16_t field_0a;                                                  /* +0x0A */
            uint16_t width;                                                     /* +0x0C */
            uint16_t height;                                                    /* +0x0E */
            uint32_t horiz_res;                                                 /* +0x10 */
            uint32_t vert_res;                                                  /* +0x14 */
            uint16_t field_18;                                                  /* +0x18 */
            uint16_t field_1a;                                                  /* +0x1A */
            uint8_t  field_1c;                                                  /* +0x1C */
            uint8_t  pad_1d[3];                                                 /* +0x1D */
            uint16_t *stp3;                                                     /* +0x20 */
        } grap;
        struct {
            uint16_t data_ref_index;                                            /* +0x08 */
            uint16_t pad_0a[3];                                                 /* +0x0A */
            VuMp4BufSlice xml_ns;                                               /* +0x10 */
            VuMp4BufSlice schema_loc;                                           /* +0x20 */
            VuMp4BufSlice image_mime;                                           /* +0x30 */
            VuMp4BtrtInfo *btrt;                                                /* +0x40 */
            VuMp4SinfNode *sinf_head;                                           /* +0x44 */
            VuMp4SinfNode *sinf_tail;                                           /* +0x48 */
        } subt;
        uint8_t raw[0x50];
    } u;
    struct VuMp4SampleEntry *next;                                              /* +0x58 */
    uint32_t pad_5c;                                                            /* +0x5C */
} VuMp4SampleEntry; /* 0x60 */

typedef struct VuMp4StsdList {
    uint32_t pad_00;                                                            /* +0x00 */
    VuMp4SampleEntry *head;                                                     /* +0x04 */
    VuMp4SampleEntry *tail;                                                     /* +0x08 */
} VuMp4StsdList; /* 0x0C */

typedef struct VuMp4SbgpEntry {
    uint32_t start_sample;                                                      /* +0x00 (1-based) */
    uint32_t sample_count;                                                      /* +0x04 */
    uint32_t group_desc_index;                                                  /* +0x08 */
} VuMp4SbgpEntry; /* 0x0C */

typedef struct VuMp4SbgpNode {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t grouping_type;                                                     /* +0x04 */
    uint32_t grouping_type_param;                                               /* +0x08 */
    uint32_t pad_0c;                                                            /* +0x0C */
    uint32_t entry_count;                                                       /* +0x10 */
    VuMp4SbgpEntry *entries;                                                    /* +0x14 */
    struct VuMp4SbgpNode *next;                                                 /* +0x18 */
} VuMp4SbgpNode; /* 0x1C */

typedef struct VuMp4SgpdEntry {
    uint32_t size;                                                              /* +0x00 */
    uint8_t *data;                                                              /* +0x04 */
} VuMp4SgpdEntry; /* 0x08 */

typedef struct VuMp4SgpdNode {
    uint32_t grouping_type;                                                     /* +0x00 */
    uint32_t alloc_count;                                                       /* +0x04 */
    uint32_t entry_count;                                                       /* +0x08 */
    VuMp4SgpdEntry *entries;                                                    /* +0x0C */
    struct VuMp4SgpdNode *next;                                                 /* +0x10 */
} VuMp4SgpdNode; /* 0x14 */

typedef struct VuMp4Track {
    VuMp4Range box_range;                                                       /* +0x00 */
    VuMp4Range payload_range;                                                   /* +0x10 */
    VuMp4Range tkhd_range;                                                      /* +0x20 */
    uint32_t   tkhd_version_flags;                                              /* +0x30 */
    uint32_t   pad_34;                                                          /* +0x34 */
    uint64_t   tkhd_creation_time;                                              /* +0x38 */
    uint64_t   tkhd_modification_time;                                          /* +0x40 */
    uint32_t   track_id;                                                        /* +0x48 */
    uint32_t   pad_4c;                                                          /* +0x4C */
    uint64_t   tkhd_duration;                                                   /* +0x50 */
    int16_t    layer;                                                           /* +0x58 */
    int16_t    alternate_group;                                                 /* +0x5A */
    int16_t    volume;                                                          /* +0x5C */
    uint16_t   pad_5e;                                                          /* +0x5E */
    uint32_t   matrix[9];                                                       /* +0x60 */
    uint32_t   width;                                                           /* +0x84 */
    uint32_t   height;                                                          /* +0x88 */
    uint32_t   pad_8c;                                                          /* +0x8C */
    VuMp4Range mdhd_range;                                                      /* +0x90 */
    uint64_t   mdhd_creation_time;                                              /* +0xA0 */
    uint64_t   mdhd_modification_time;                                          /* +0xA8 */
    uint32_t   mdhd_timescale;                                                  /* +0xB0 */
    uint32_t   pad_b4;                                                          /* +0xB4 */
    uint64_t   mdhd_duration;                                                   /* +0xB8 */
    uint16_t   language;                                                        /* +0xC0 */
    uint16_t   pad_c2[3];                                                       /* +0xC2 */
    VuMp4Range hdlr_range;                                                      /* +0xC8 */
    uint32_t   handler_type;                                                    /* +0xD8 */
    uint32_t   pad_dc;                                                          /* +0xDC */
    VuMp4Range hdlr_name_range;                                                 /* +0xE0 */
    VuMp4Range media_hdr_range;                                                 /* +0xF0 */
    uint32_t   media_hdr_type;                                                  /* +0x100 */
    uint16_t   vmhd_graphicsmode_or_smhd_balance;                               /* +0x104 */
    uint16_t   vmhd_opcolor[3];                                                 /* +0x106 */
    uint32_t   pad_10c;                                                         /* +0x10C */
    VuMp4ElstEntry   *elst_head;                                                /* +0x110 */
    VuMp4ElstEntry   *elst_tail;                                                /* +0x114 */
    VuMp4DrefEntry   *dref_head;                                                /* +0x118 */
    VuMp4DrefEntry   *dref_tail;                                                /* +0x11C */
    VuMp4SampleEntry *stsd_head;                                                /* +0x120 */
    VuMp4SampleEntry *stsd_tail;                                                /* +0x124 */
    VuMp4SgpdNode    *sgpd_head;                                                /* +0x128 */
    VuMp4SgpdNode    *sgpd_tail;                                                /* +0x12C */
    VuMp4SbgpNode    *sbgp_head;                                                /* +0x130 */
    VuMp4SbgpNode    *sbgp_tail;                                                /* +0x134 */
    struct VuMp4Track *next;                                                    /* +0x138 */
    uint32_t   pad_13c;                                                         /* +0x13C */
} VuMp4Track; /* 0x140 */

typedef struct VuMp4TrexNode {
    VuMp4Range range;                                                           /* +0x00 */
    uint32_t   track_id;                                                        /* +0x10 */
    uint32_t   default_sample_desc_index;                                       /* +0x14 */
    uint32_t   default_sample_duration;                                         /* +0x18 */
    uint32_t   default_sample_size;                                             /* +0x1C */
    uint32_t   default_sample_flags;                                            /* +0x20 */
    struct VuMp4TrexNode *next;                                                 /* +0x24 */
} VuMp4TrexNode; /* 0x28 */

typedef struct VuMp4LevaLevel {
    uint32_t track_id;                                                          /* +0x00 */
    uint8_t  padding_flag;                                                      /* +0x04 */
    uint8_t  assignment_type;                                                   /* +0x05 */
    uint16_t pad_06;                                                            /* +0x06 */
    uint32_t grouping_type;                                                     /* +0x08 */
    uint32_t grouping_type_param;                                               /* +0x0C */
    uint32_t sub_track_id;                                                      /* +0x10 */
    struct VuMp4LevaLevel *next;                                                /* +0x14 */
} VuMp4LevaLevel; /* 0x18 */

typedef struct VuMp4LevaBox {
    uint32_t version_flags;                                                     /* +0x00 */
    uint8_t  level_count;                                                       /* +0x04 */
    uint8_t  pad_05[3];                                                         /* +0x05 */
    VuMp4LevaLevel *head;                                                       /* +0x08 */
    VuMp4LevaLevel *tail;                                                       /* +0x0C */
} VuMp4LevaBox; /* 0x10 */

typedef struct VuMp4PsshNode {
    VuMp4Range box_range;                                                       /* +0x00 */
    VuMp4Range payload_range;                                                   /* +0x10 */
    uint8_t    system_id[16];                                                   /* +0x20 */
    VuMp4Range data_range;                                                      /* +0x30 */
    struct VuMp4PsshNode *next;                                                 /* +0x40 */
    uint32_t   pad_44;                                                          /* +0x44 */
} VuMp4PsshNode; /* 0x48 */

typedef struct VuMp4MoovInfo {
    VuMp4Range     box_range;                                                   /* +0x00 (init+0x30) */
    VuMp4Range     payload_range;                                               /* +0x10 (init+0x40) */
    VuMp4Range     mvhd_range;                                                  /* +0x20 (init+0x50) */
    uint64_t       mvhd_creation_time;                                          /* +0x30 (init+0x60) */
    uint64_t       mvhd_modification_time;                                      /* +0x38 (init+0x68) */
    uint32_t       mvhd_timescale;                                              /* +0x40 (init+0x70) */
    uint32_t       pad_44;                                                      /* +0x44 */
    uint64_t       mvhd_duration;                                               /* +0x48 (init+0x78) */
    uint32_t       mvhd_rate;                                                   /* +0x50 (init+0x80) */
    uint16_t       mvhd_volume;                                                 /* +0x54 (init+0x84) */
    uint16_t       pad_56;                                                      /* +0x56 */
    uint32_t       mvhd_matrix[9];                                              /* +0x58 (init+0x88) */
    uint32_t       mvhd_next_track_id;                                          /* +0x7C (init+0xAC) */
    VuMp4Track    *trak_head;                                                   /* +0x80 (init+0xB0) */
    VuMp4Track    *trak_tail;                                                   /* +0x84 (init+0xB4) */
    VuMp4Range     mehd_range;                                                  /* +0x88 (init+0xB8) */
    uint64_t       mehd_duration;                                               /* +0x98 (init+0xC8) */
    VuMp4TrexNode *trex_head;                                                   /* +0xA0 (init+0xD0) */
    VuMp4TrexNode *trex_tail;                                                   /* +0xA4 (init+0xD4) */
    VuMp4LevaLevel *leva_head;                                                  /* +0xA8 (init+0xD8) */
    VuMp4LevaLevel *leva_tail;                                                  /* +0xAC (init+0xDC) */
    VuMp4PsshNode *pssh_head;                                                   /* +0xB0 (init+0xE0) */
    VuMp4PsshNode *pssh_tail;                                                   /* +0xB4 (init+0xE4) */
    VuMp4Range     free_box_range;                                              /* +0xB8 (init+0xE8) */
    VuMp4Range     free_payload_range;                                          /* +0xC8 (init+0xF8) */
} VuMp4MoovInfo; /* 0xD8 */

typedef struct VuMp4InitBody {
    VuMp4Range     ftyp_range;                                                  /* +0x00 (init+0x08) */
    uint32_t       major_brand;                                                 /* +0x10 (init+0x18) */
    uint32_t       minor_version;                                               /* +0x14 (init+0x1C) */
    uint32_t      *compat_brands;                                               /* +0x18 (init+0x20) */
    uint32_t       pad_1c;                                                      /* +0x1C */
    uint64_t       compat_brands_size;                                          /* +0x20 (init+0x28) */
    VuMp4MoovInfo  moov;                                                        /* +0x28 (init+0x30) */
} VuMp4InitBody; /* 0x100 */

typedef struct VuMp4InitSeg {
    void          *io_handle;                                                   /* +0x00 */
    uint32_t       pad_04;                                                      /* +0x04 */
    VuMp4InitBody  body;                                                        /* +0x08 */
    uint32_t       id;                                                          /* +0x108 */
    struct VuMp4InitSeg *next;                                                  /* +0x10C */
} VuMp4InitSeg; /* 0x110 (272 bytes) */

/* =========================================================================
 * Media segment (styp / sidx / ssix / moof / traf / trun) structures
 * ========================================================================= */

typedef struct VuMp4SidxRef {
    uint32_t type_and_size;                                                     /* +0x00 */
    uint32_t subsegment_duration;                                               /* +0x04 */
    uint32_t sap_word;                                                          /* +0x08 */
} VuMp4SidxRef; /* 0x0C */

typedef struct VuMp4SidxNode {
    VuMp4Range     box_range;                                                   /* +0x00 */
    VuMp4Range     payload_range;                                               /* +0x10 */
    uint32_t       reference_id;                                                /* +0x20 */
    uint32_t       timescale;                                                   /* +0x24 */
    uint64_t       earliest_presentation_time;                                  /* +0x28 */
    uint64_t       first_offset;                                                /* +0x30 */
    uint16_t       reference_count;                                             /* +0x38 */
    uint16_t       pad_3a;                                                      /* +0x3A */
    VuMp4SidxRef  *references;                                                  /* +0x3C */
    struct VuMp4SidxNode *next;                                                 /* +0x40 */
    uint32_t       pad_44;                                                      /* +0x44 */
} VuMp4SidxNode; /* 0x48 */

typedef struct VuMp4SsixSubseg {
    uint32_t  range_count;                                                      /* +0x00 */
    uint32_t *ranges;                                                           /* +0x04 */
} VuMp4SsixSubseg; /* 0x08 */

typedef struct VuMp4SsixNode {
    uint32_t         ssix_index;                                                /* +0x00 */
    uint32_t         sidx_index;                                                /* +0x04 */
    uint32_t         alloc_count;                                               /* +0x08 */
    uint32_t         subsegment_count;                                          /* +0x0C */
    VuMp4SsixSubseg *subsegments;                                               /* +0x10 */
    struct VuMp4SsixNode *next;                                                 /* +0x14 */
} VuMp4SsixNode; /* 0x18 */

typedef struct VuMp4Tfhd {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t track_id;                                                          /* +0x04 */
    uint64_t base_data_offset;                                                  /* +0x08 */
    uint32_t sample_desc_index;                                                 /* +0x10 */
    uint32_t default_sample_duration;                                           /* +0x14 */
    uint32_t default_sample_size;                                               /* +0x18 */
    uint32_t default_sample_flags;                                              /* +0x1C */
} VuMp4Tfhd; /* 0x20 */

typedef struct VuMp4Tfdt {
    uint64_t base_media_decode_time;                                            /* +0x00 */
} VuMp4Tfdt; /* 0x08 */

typedef struct VuMp4TrunNode {
    uint32_t trun_index;                                                        /* +0x00 (1-based) */
    uint32_t version_flags;                                                     /* +0x04 */
    uint32_t sample_count;                                                      /* +0x08 */
    int32_t  data_offset;                                                       /* +0x0C */
    uint32_t first_sample_flags;                                                /* +0x10 */
    uint32_t row_bytes;                                                         /* +0x14 */
    uint32_t start_sample_idx;                                                  /* +0x18 (1-based) */
    uint32_t pad_1c;                                                            /* +0x1C */
    uint64_t start_data_offset;                                                 /* +0x20 */
    uint64_t start_decode_time;                                                 /* +0x28 */
    uint32_t end_sample_idx;                                                    /* +0x30 */
    uint32_t pad_34;                                                            /* +0x34 */
    uint64_t end_data_offset;                                                   /* +0x38 */
    uint64_t end_decode_time;                                                   /* +0x40 */
    uint32_t cur_sample_idx;                                                    /* +0x48 */
    uint32_t pad_4c;                                                            /* +0x4C */
    uint64_t cur_data_offset;                                                   /* +0x50 */
    uint64_t cur_decode_time;                                                   /* +0x58 */
    uint32_t *entries;                                                          /* +0x60 */
    struct VuMp4TrunNode *next;                                                 /* +0x64 */
} VuMp4TrunNode; /* 0x68 */

typedef struct VuMp4SaioNode {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t aux_info_type;                                                     /* +0x04 */
    uint32_t aux_info_type_param;                                               /* +0x08 */
    uint32_t entry_count;                                                       /* +0x0C */
    uint64_t *offsets;                                                          /* +0x10 */
    struct VuMp4SaioNode *next;                                                 /* +0x14 */
} VuMp4SaioNode; /* 0x18 */

typedef struct VuMp4SaizNode {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t aux_info_type;                                                     /* +0x04 */
    uint32_t aux_info_type_param;                                               /* +0x08 */
    uint8_t  default_sample_info_size;                                          /* +0x0C */
    uint8_t  pad_0d[3];                                                         /* +0x0D */
    uint32_t sample_count;                                                      /* +0x10 */
    uint8_t *sample_info_sizes;                                                 /* +0x14 */
    VuMp4SaioNode *matched_saio;                                                /* +0x18 */
    struct VuMp4SaizNode *next;                                                 /* +0x1C */
} VuMp4SaizNode; /* 0x20 */

typedef struct VuMp4SubsSubsample {
    uint32_t subsample_size;                                                    /* +0x00 */
    uint8_t  subsample_priority;                                                /* +0x04 */
    uint8_t  discardable;                                                       /* +0x05 */
    uint16_t pad_06;                                                            /* +0x06 */
} VuMp4SubsSubsample; /* 0x08 */

typedef struct VuMp4SubsEntry {
    uint32_t sample_delta;                                                      /* +0x00 */
    uint16_t subsample_count;                                                   /* +0x04 */
    uint16_t pad_06;                                                            /* +0x06 */
    VuMp4SubsSubsample *subsamples;                                             /* +0x08 */
} VuMp4SubsEntry; /* 0x0C */

typedef struct VuMp4SubsBox {
    uint32_t alloc_count;                                                       /* +0x00 */
    uint32_t entry_count;                                                       /* +0x04 */
    VuMp4SubsEntry *entries;                                                    /* +0x08 */
} VuMp4SubsBox; /* 0x0C */

typedef struct VuMp4TrafNode {
    VuMp4Range     box_range;                                                   /* +0x00 */
    VuMp4Range     payload_range;                                               /* +0x10 */
    VuMp4Tfhd     *tfhd;                                                        /* +0x20 */
    VuMp4Tfdt     *tfdt;                                                        /* +0x24 */
    VuMp4TrunNode *trun_head;                                                   /* +0x28 */
    VuMp4SbgpNode *sbgp_head;                                                   /* +0x2C */
    VuMp4SgpdNode *sgpd_head;                                                   /* +0x30 */
    VuMp4SaizNode *saiz_head;                                                   /* +0x34 */
    VuMp4SaioNode *saio_head;                                                   /* +0x38 */
    uint32_t      *senc_version_flags;                                          /* +0x3C */
    VuMp4SubsBox  *subs;                                                        /* +0x40 */
    VuMp4TrunNode *cur_trun;                                                    /* +0x44 */
    struct VuMp4TrafNode *next;                                                 /* +0x48 */
    uint32_t       pad_4c;                                                      /* +0x4C */
} VuMp4TrafNode; /* 0x50 */

typedef struct VuMp4MoofNode {
    VuMp4Range     box_range;                                                   /* +0x00 */
    VuMp4Range     payload_range;                                               /* +0x10 */
    VuMp4TrafNode *traf;                                                        /* +0x20 */
    struct VuMp4MoofNode *next;                                                 /* +0x24 */
} VuMp4MoofNode; /* 0x28 */

typedef struct VuMp4MediaSeg {
    void          *io_handle;                                                   /* +0x00 */
    uint32_t       pad_04;                                                      /* +0x04 */
    VuMp4Range     styp_range;                                                  /* +0x08 */
    uint32_t       major_brand;                                                 /* +0x18 */
    uint32_t       minor_version;                                               /* +0x1C */
    uint32_t      *compat_brands;                                               /* +0x20 */
    uint32_t       pad_24;                                                      /* +0x24 */
    uint64_t       compat_brands_size;                                          /* +0x28 */
    VuMp4SidxNode *sidx_head;                                                   /* +0x30 */
    VuMp4SsixNode *ssix_head;                                                   /* +0x34 */
    VuMp4MoofNode *moof_head;                                                   /* +0x38 */
    VuMp4MoofNode *cur_moof;                                                    /* +0x3C */
    uint32_t       track_id;                                                    /* +0x40 */
    uint32_t       handler_type;                                                /* +0x44 */
    uint32_t       id;                                                          /* +0x48 */
    struct VuMp4MediaSeg *next;                                                 /* +0x4C */
} VuMp4MediaSeg; /* 0x50 */

typedef struct VuMp4BoxListNode {
    uint32_t   type;                                                            /* +0x00 */
    uint32_t   pad_04;                                                          /* +0x04 */
    VuMp4Range box_range;                                                       /* +0x08 */
    VuMp4Range payload_range;                                                   /* +0x18 */
    struct VuMp4BoxListNode *next;                                              /* +0x28 */
    uint32_t   pad_2c;                                                          /* +0x2C */
} VuMp4BoxListNode; /* 0x30 */

typedef struct VuMp4BoxList {
    VuMp4BoxListNode *head;                                                     /* +0x00 */
    VuMp4BoxListNode *tail;                                                     /* +0x04 */
} VuMp4BoxList; /* 0x08 */

typedef struct VuMp4Parser {
    VuMp4Context  *ctx;                                                         /* +0x00 */
    uint32_t       next_init_id;                                                /* +0x04 */
    VuMp4InitSeg  *init_head;                                                   /* +0x08 */
    VuMp4InitSeg  *init_tail;                                                   /* +0x0C */
    uint32_t       next_media_id;                                               /* +0x10 */
    VuMp4MediaSeg *media_head;                                                  /* +0x14 */
    VuMp4MediaSeg *media_tail;                                                  /* +0x18 */
} VuMp4Parser; /* 0x1C */

/* =========================================================================
 * Helper structs for box parsing & public API outputs
 * ========================================================================= */

typedef struct VuMp4TrunSampleInfo {
    uint32_t size;                                                              /* +0x00 */
    uint32_t duration;                                                          /* +0x04 */
    uint32_t is_sync;                                                           /* +0x08 */
    int32_t  composition_time_offset;                                           /* +0x0C */
    uint32_t is_signed_cto;                                                     /* +0x10 */
    uint32_t sample_desc_index;                                                 /* +0x14 */
} VuMp4TrunSampleInfo; /* 0x18 */

typedef struct VuMp4SampleOut {
    uint32_t size;                                                              /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t data_offset;                                                       /* +0x08 */
    uint32_t duration;                                                          /* +0x10 */
    uint32_t is_sync;                                                           /* +0x14 */
    int32_t  composition_time_offset;                                           /* +0x18 */
    uint32_t is_signed_cto;                                                     /* +0x1C */
    uint32_t sample_desc_index;                                                 /* +0x20 */
    uint32_t pad_24;                                                            /* +0x24 */
    uint64_t remaining_bytes;                                                   /* +0x28 */
    uint64_t remaining_duration;                                                /* +0x30 */
    uint32_t remaining_samples;                                                 /* +0x38 */
    uint32_t pad_3c;                                                            /* +0x3C */
    uint64_t moof_payload_offset;                                               /* +0x40 */
    uint32_t aux_flags;                                                         /* +0x48 */
    uint32_t senc_flags;                                                        /* +0x4C */
    uint32_t saiz_flags;                                                        /* +0x50 */
    uint32_t saiz_aux_type;                                                     /* +0x54 */
    uint32_t saiz_aux_param;                                                    /* +0x58 */
    uint8_t  saiz_entry_size;                                                   /* +0x5C */
    uint8_t  pad_5d[3];                                                         /* +0x5D */
    uint64_t saio_offset;                                                       /* +0x60 */
    uint64_t saiz_remaining_bytes;                                              /* +0x68 */
} VuMp4SampleOut; /* 0x70 */

typedef struct VuMp4SeigEntry {
    uint32_t is_encrypted;                                                      /* +0x00 */
    uint8_t  iv_size;                                                           /* +0x04 */
    uint8_t  kid[16];                                                           /* +0x05 */
    uint8_t  pad_15[3];                                                         /* +0x15 */
} VuMp4SeigEntry; /* 0x18 */

typedef struct VuMp4SgpdEntryOut {
    uint32_t grouping_type;                                                     /* +0x00 */
    VuMp4SeigEntry seig;                                                        /* +0x04 */
    uint8_t  tele_level_independently_decodable;                                /* +0x1C */
    uint8_t  pad_1d[3];                                                         /* +0x1D */
} VuMp4SgpdEntryOut; /* 0x20 */

typedef struct VuMp4SbgpOut {
    uint32_t version;                                                           /* +0x00 */
    uint32_t grouping_type;                                                     /* +0x04 */
    uint32_t grouping_type_param;                                               /* +0x08 */
    uint32_t group_desc_index;                                                  /* +0x0C */
} VuMp4SbgpOut; /* 0x10 */

typedef struct VuMp4SubsampleOut {
    uint32_t subsample_size;                                                    /* +0x00 */
    uint8_t  subsample_priority;                                                /* +0x04 */
    uint8_t  discardable;                                                       /* +0x05 */
    uint16_t pad_06;                                                            /* +0x06 */
} VuMp4SubsampleOut; /* 0x08 */

/* Raw parsed box structs (stack temporaries) */
typedef struct VuMp4FtypRaw {
    uint32_t major_brand;                                                       /* +0x00 */
    uint32_t minor_version;                                                     /* +0x04 */
    uint64_t compat_offset;                                                     /* +0x08 */
    uint64_t compat_size;                                                       /* +0x10 */
} VuMp4FtypRaw; /* 0x18 */

typedef struct VuMp4MvhdRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t creation_time;                                                     /* +0x08 */
    uint64_t modification_time;                                                 /* +0x10 */
    uint32_t timescale;                                                         /* +0x18 */
    uint32_t pad_1c;                                                            /* +0x1C */
    uint64_t duration;                                                          /* +0x20 */
    uint32_t rate;                                                              /* +0x28 */
    uint16_t volume;                                                            /* +0x2C */
    uint16_t pad_2e;                                                            /* +0x2E */
    uint32_t matrix[9];                                                         /* +0x30 */
    uint32_t next_track_id;                                                     /* +0x54 */
} VuMp4MvhdRaw; /* 0x58 */

typedef struct VuMp4TkhdRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t creation_time;                                                     /* +0x08 */
    uint64_t modification_time;                                                 /* +0x10 */
    uint32_t track_id;                                                          /* +0x18 */
    uint32_t pad_1c;                                                            /* +0x1C */
    uint64_t duration;                                                          /* +0x20 */
    uint16_t layer;                                                             /* +0x28 */
    uint16_t alternate_group;                                                   /* +0x2A */
    uint16_t volume;                                                            /* +0x2C */
    uint16_t pad_2e;                                                            /* +0x2E */
    uint32_t matrix[9];                                                         /* +0x30 */
    uint32_t width;                                                             /* +0x54 */
    uint32_t height;                                                            /* +0x58 */
    uint32_t pad_5c;                                                            /* +0x5C */
} VuMp4TkhdRaw; /* 0x60 */

typedef struct VuMp4PsshRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint8_t  system_id[16];                                                     /* +0x04 */
    uint32_t pad_14;                                                            /* +0x14 */
    uint64_t data_offset;                                                       /* +0x18 */
    uint64_t data_size;                                                         /* +0x20 */
} VuMp4PsshRaw; /* 0x28 */

typedef struct VuMp4MehdRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t fragment_duration;                                                 /* +0x08 */
} VuMp4MehdRaw; /* 0x10 */

typedef struct VuMp4TrexRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t track_id;                                                          /* +0x04 */
    uint32_t default_sample_desc_index;                                         /* +0x08 */
    uint32_t default_sample_duration;                                           /* +0x0C */
    uint32_t default_sample_size;                                               /* +0x10 */
    uint32_t default_sample_flags;                                              /* +0x14 */
} VuMp4TrexRaw; /* 0x18 */

typedef struct VuMp4ElstHdrRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t entry_count;                                                       /* +0x04 */
    uint64_t entries_offset;                                                    /* +0x08 */
    uint64_t entries_size;                                                      /* +0x10 */
} VuMp4ElstHdrRaw; /* 0x18 */

typedef struct VuMp4UuidRaw {
    uint32_t usertype[4];                                                       /* +0x00 extended type (uuid) */
    uint64_t payload_offset;                                                    /* +0x10 */
    uint64_t payload_size;                                                      /* +0x18 */
} VuMp4UuidRaw; /* 0x20 */

typedef struct VuMp4MdhdRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t creation_time;                                                     /* +0x08 */
    uint64_t modification_time;                                                 /* +0x10 */
    uint32_t timescale;                                                         /* +0x18 */
    uint32_t pad_1c;                                                            /* +0x1C */
    uint64_t duration;                                                          /* +0x20 */
    uint16_t language;                                                          /* +0x28 */
    uint16_t pad_2a[3];                                                         /* +0x2A */
} VuMp4MdhdRaw; /* 0x30 */

typedef struct VuMp4HdlrRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t handler_type;                                                      /* +0x04 */
    uint64_t name_offset;                                                       /* +0x08 */
    uint64_t name_size;                                                         /* +0x10 */
} VuMp4HdlrRaw; /* 0x18 */

typedef struct VuMp4VmhdRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint16_t graphicsmode;                                                      /* +0x04 */
    uint16_t opcolor[3];                                                        /* +0x06 */
} VuMp4VmhdRaw; /* 0x0C */

typedef struct VuMp4SmhdRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint16_t balance;                                                           /* +0x04 */
    uint16_t pad_06;                                                            /* +0x06 */
} VuMp4SmhdRaw; /* 0x08 */

typedef struct VuMp4UrlRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t location_offset;                                                   /* +0x08 */
    uint64_t location_size;                                                     /* +0x10 */
} VuMp4UrlRaw; /* 0x18 */

typedef struct VuMp4UrnRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t name_offset;                                                       /* +0x08 */
    uint64_t name_size;                                                         /* +0x10 */
    uint64_t location_offset;                                                   /* +0x18 */
    uint64_t location_size;                                                     /* +0x20 */
} VuMp4UrnRaw; /* 0x28 */

typedef struct VuMp4VisualRaw {
    uint16_t data_ref_index;                                                    /* +0x00 */
    uint16_t width;                                                             /* +0x02 */
    uint16_t height;                                                            /* +0x04 */
    uint16_t pad_06;                                                            /* +0x06 */
    uint32_t horiz_res;                                                         /* +0x08 */
    uint32_t vert_res;                                                          /* +0x0C */
    uint16_t frame_count;                                                       /* +0x10 */
    uint8_t  compressor_name[32];                                               /* +0x12 */
    uint16_t depth;                                                             /* +0x32 */
    uint32_t pad_34;                                                            /* +0x34 */
    uint64_t child_offset;                                                      /* +0x38 */
    uint64_t child_size;                                                        /* +0x40 */
} VuMp4VisualRaw; /* 0x48 */

typedef struct VuMp4AudioRaw {
    uint16_t data_ref_index;                                                    /* +0x00 */
    uint16_t channel_count;                                                     /* +0x02 */
    uint16_t sample_size;                                                       /* +0x04 */
    uint16_t pad_06;                                                            /* +0x06 */
    uint32_t sample_rate;                                                       /* +0x08 */
    uint32_t pad_0c;                                                            /* +0x0C */
    uint64_t child_offset;                                                      /* +0x10 */
    uint64_t child_size;                                                        /* +0x18 */
} VuMp4AudioRaw; /* 0x20 */

typedef struct VuMp4GrapRaw {
    uint16_t data_ref_index;                                                    /* +0x00 */
    uint16_t field_02;                                                          /* +0x02 */
    uint16_t width;                                                             /* +0x04 */
    uint16_t height;                                                            /* +0x06 */
    uint32_t horiz_res;                                                         /* +0x08 */
    uint32_t vert_res;                                                          /* +0x0C */
    uint16_t field_10;                                                          /* +0x10 */
    uint16_t field_12;                                                          /* +0x12 */
    uint8_t  field_14;                                                          /* +0x14 */
    uint8_t  pad_15[3];                                                         /* +0x15 */
    uint64_t child_offset;                                                      /* +0x18 */
    uint64_t child_size;                                                        /* +0x20 */
} VuMp4GrapRaw; /* 0x28 */

typedef struct VuMp4SimpleEntryRaw {
    uint16_t data_ref_index;                                                    /* +0x00 */
    uint16_t pad_02[3];                                                         /* +0x02 */
    uint64_t child_offset;                                                      /* +0x08 */
    uint64_t child_size;                                                        /* +0x10 */
} VuMp4SimpleEntryRaw; /* 0x18 */

typedef struct VuMp4SubtRaw {
    uint16_t data_ref_index;                                                    /* +0x00 */
    uint16_t pad_02[3];                                                         /* +0x02 */
    uint64_t ns_offset;                                                         /* +0x08 */
    uint64_t ns_size;                                                           /* +0x10 */
    uint64_t schema_offset;                                                     /* +0x18 */
    uint64_t schema_size;                                                       /* +0x20 */
    uint64_t mime_offset;                                                       /* +0x28 */
    uint64_t mime_size;                                                         /* +0x30 */
    uint64_t child_offset;                                                      /* +0x38 */
    uint64_t child_size;                                                        /* +0x40 */
} VuMp4SubtRaw; /* 0x48 */

typedef struct VuMp4EsdsRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t desc_offset;                                                       /* +0x08 */
    uint64_t desc_size;                                                         /* +0x10 */
} VuMp4EsdsRaw; /* 0x18 */

typedef struct VuMp4EsDescRaw {
    uint16_t es_id;                                                             /* +0x00 */
    uint8_t  flags;                                                             /* +0x02 */
    uint8_t  pad_03;                                                            /* +0x03 */
    uint16_t depends_on_es_id;                                                  /* +0x04 */
    uint16_t pad_06;                                                            /* +0x06 */
    void    *url_data;                                                          /* +0x08 */
    uint32_t pad_0c;                                                            /* +0x0C */
    uint64_t url_len;                                                           /* +0x10 */
    uint16_t ocr_es_id;                                                         /* +0x18 */
    uint16_t pad_1a[3];                                                         /* +0x1A */
    uint64_t child_offset;                                                      /* +0x20 */
    uint64_t child_size;                                                        /* +0x28 */
} VuMp4EsDescRaw; /* 0x30 */

typedef struct VuMp4DecCfgRaw {
    uint8_t  object_type_indication;                                            /* +0x00 */
    uint8_t  stream_type_byte;                                                  /* +0x01 */
    uint16_t pad_02;                                                            /* +0x02 */
    uint32_t buffer_size_db;                                                    /* +0x04 */
    uint32_t max_bitrate;                                                       /* +0x08 */
    uint32_t avg_bitrate;                                                       /* +0x0C */
    uint64_t child_offset;                                                      /* +0x10 */
    uint64_t child_size;                                                        /* +0x18 */
} VuMp4DecCfgRaw; /* 0x20 */

typedef struct VuMp4NaluListRaw {
    VuMp4NaluNode *head;                                                        /* +0x00 */
    VuMp4NaluNode *tail;                                                        /* +0x04 */
    uint64_t next_offset;                                                       /* +0x08 */
    uint64_t remaining_size;                                                    /* +0x10 */
} VuMp4NaluListRaw; /* 0x18 */

typedef struct VuMp4AvccRaw {
    uint8_t  configuration_version;                                             /* +0x00 */
    uint8_t  profile_indication;                                                /* +0x01 */
    uint8_t  profile_compatibility;                                             /* +0x02 */
    uint8_t  level_indication;                                                  /* +0x03 */
    uint8_t  length_size_byte;                                                  /* +0x04 */
    uint8_t  num_sps_byte;                                                      /* +0x05 */
    uint16_t pad_06;                                                            /* +0x06 */
    VuMp4NaluNode *sps_head;                                                    /* +0x08 */
    VuMp4NaluNode *sps_tail;                                                    /* +0x0C */
    uint8_t  num_pps;                                                           /* +0x10 */
    uint8_t  pad_11[3];                                                         /* +0x11 */
    VuMp4NaluNode *pps_head;                                                    /* +0x14 */
    VuMp4NaluNode *pps_tail;                                                    /* +0x18 */
    uint32_t has_ext;                                                           /* +0x1C */
    uint8_t  chroma_format_byte;                                                /* +0x20 */
    uint8_t  bit_depth_luma_byte;                                               /* +0x21 */
    uint8_t  bit_depth_chroma_byte;                                             /* +0x22 */
    uint8_t  num_sps_ext;                                                       /* +0x23 */
    VuMp4NaluNode *sps_ext_head;                                                /* +0x24 */
    VuMp4NaluNode *sps_ext_tail;                                                /* +0x28 */
} VuMp4AvccRaw; /* 0x2C */

typedef struct VuMp4Stp3Raw {
    uint8_t  field_00;                                                          /* +0x00 */
    uint8_t  field_01;                                                          /* +0x01 */
    uint16_t field_02;                                                          /* +0x02 */
    uint16_t field_04;                                                          /* +0x04 */
    uint16_t field_06;                                                          /* +0x06 */
    uint64_t next_offset;                                                       /* +0x08 */
    uint64_t remaining_size;                                                    /* +0x10 */
} VuMp4Stp3Raw; /* 0x18 */

typedef struct VuMp4FrmaRaw {
    uint32_t data_format;                                                       /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t next_offset;                                                       /* +0x08 */
    uint64_t remaining_size;                                                    /* +0x10 */
} VuMp4FrmaRaw; /* 0x18 */

typedef struct VuMp4TencRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t is_encrypted;                                                      /* +0x04 */
    uint8_t  iv_size;                                                           /* +0x08 */
    uint8_t  kid[16];                                                           /* +0x09 */
    uint8_t  pad_19[7];                                                         /* +0x19 */
    uint64_t next_offset;                                                       /* +0x20 */
    uint64_t remaining_size;                                                    /* +0x28 */
} VuMp4TencRaw; /* 0x30 */

typedef struct VuMp4StviRaw {
    uint32_t version_flags;                                                     /* +0x00 */
    uint32_t single_view_allowed;                                               /* +0x04 */
    uint32_t stereo_scheme;                                                     /* +0x08 */
    uint32_t pad_0c;                                                            /* +0x0C */
    void    *ext_data;                                                          /* +0x10 */
    uint32_t pad_14;                                                            /* +0x14 */
    uint64_t ext_size;                                                          /* +0x18 */
    uint64_t next_offset;                                                       /* +0x20 */
    uint64_t remaining_size;                                                    /* +0x28 */
} VuMp4StviRaw; /* 0x30 */

typedef struct VuMp4BtrtRaw {
    uint32_t buffer_size_db;                                                    /* +0x00 */
    uint32_t max_bitrate;                                                       /* +0x04 */
    uint32_t avg_bitrate;                                                       /* +0x08 */
    uint32_t pad_0c;                                                            /* +0x0C */
    uint64_t next_offset;                                                       /* +0x10 */
    uint64_t remaining_size;                                                    /* +0x18 */
} VuMp4BtrtRaw; /* 0x20 */

typedef struct VuMp4DdtsRaw {
    uint32_t sampling_frequency;                                                /* +0x00 */
    uint32_t max_bitrate;                                                       /* +0x04 */
    uint32_t avg_bitrate;                                                       /* +0x08 */
    uint8_t  pcm_sample_depth;                                                  /* +0x0C */
    uint8_t  frame_stream_byte;                                                 /* +0x0D */
    uint16_t pad_0e;                                                            /* +0x0E */
    uint32_t layout_word;                                                       /* +0x10 */
    uint16_t channel_layout;                                                    /* +0x14 */
    uint16_t pad_16;                                                            /* +0x16 */
    uint64_t next_offset;                                                       /* +0x18 */
    uint64_t remaining_size;                                                    /* +0x20 */
} VuMp4DdtsRaw; /* 0x28 */

typedef struct VuMp4Dac3Raw {
    uint32_t bits24;                                                            /* +0x00 */
    uint32_t pad_04;                                                            /* +0x04 */
    uint64_t next_offset;                                                       /* +0x08 */
    uint64_t remaining_size;                                                    /* +0x10 */
} VuMp4Dac3Raw; /* 0x18 */

typedef struct VuMp4Dec3Raw {
    uint16_t w0;                                                                /* +0x00 */
    uint16_t w1;                                                                /* +0x02 */
    uint16_t w2;                                                                /* +0x04 */
    uint16_t pad_06;                                                            /* +0x06 */
    uint64_t next_offset;                                                       /* +0x08 */
    uint64_t remaining_size;                                                    /* +0x10 */
} VuMp4Dec3Raw; /* 0x18 */

/* =========================================================================
 * Internal function prototypes across translation units
 * ========================================================================= */

/*
 * The parser is the FF4 library's: libFflMp4 links it beside the FF4 muxer, and both use the one
 * set of FF4 session helpers (128-bit arithmetic, memory pools, I/O and memory callbacks).
 */
#ifdef VUMP4_FF4_SESSION
#define vump4_u64_mul_128	ff4_u64_mul128
#define vump4_u64_shl_128	ff4_u64_shl128
#define vump4_u128_div_u64	ff4_u128_div64
#define vump4_pool_alloc	ff4_pool_alloc
#define vump4_pool_read_hdr	ff4_pool_parse_header
#define vump4_pool_free		ff4_pool_free
#define vump4_pool_set_limits	ff4_pool_init
#define vump4_io_read		ff4_io_read
#define vump4_io_read_be32	ff4_io_read_be32
#define vump4_io_read_be64	ff4_io_read_be64
#define vump4_io_seek		ff4_io_seek
#define vump4_memset		ff4_memset
#define vump4_calloc		ff4_calloc
#define vump4_free		ff4_free
#define vump4_strnlen		ff4_strnlen
#define vump4_memcmp		ff4_memcmp
#define vump4_memcpy		ff4_memcpy
#else

/* vump4_util.c */
int  vump4_u64_mul_128(uint64_t a, uint64_t b, uint64_t *out_hi, uint64_t *out_lo);
int  vump4_u64_shl_128(uint64_t a, uint32_t shift, uint64_t *out_hi, uint64_t *out_lo);
int  vump4_u128_div_u64(uint64_t hi, uint64_t lo, uint64_t divisor,
                        uint64_t *out_q_hi, uint64_t *out_q_lo, uint64_t *out_rem);


void *vump4_pool_alloc(VuMp4Context *ctx, int pool_id, uint64_t size);
int   vump4_pool_read_hdr(VuMp4Context *ctx, void *ptr, VuMp4PoolHeader *out_hdr);
void  vump4_pool_free(VuMp4Context *ctx, void *ptr);
int   vump4_pool_set_limits(VuMp4Context *ctx, int use_default, uint64_t total_limit,
                            uint32_t pool2_pct, uint64_t min_pool1);

int   vump4_io_read(VuMp4Context *ctx, void *io, void *buf, uint64_t size, uint64_t *out_read);
int   vump4_io_read_be32(VuMp4Context *ctx, void *io, uint32_t *out_val);
int   vump4_io_read_be64(VuMp4Context *ctx, void *io, uint64_t *out_val);
int   vump4_io_seek(VuMp4Context *ctx, void *io, int64_t offset, int whence);
void *vump4_memset(VuMp4Context *ctx, void *dst, int val, uint64_t size);
void *vump4_calloc(VuMp4Context *ctx, uint64_t size);
void  vump4_free(VuMp4Context *ctx, void *ptr);
uint64_t vump4_strnlen(const char *s, uint64_t maxlen);
int   vump4_memcmp(VuMp4Context *ctx, const void *a, const void *b, uint64_t size);
void *vump4_memcpy(VuMp4Context *ctx, void *dst, uint64_t dst_size,
                   const void *src, uint64_t src_size);
#endif

int  vump4_count_elst(VuMp4ElstEntry *head, uint32_t *out_count);
int  vump4_count_dref(VuMp4DrefEntry *head, uint32_t *out_count);
int  vump4_count_nalu(VuMp4NaluNode *head, uint32_t *out_count);
int  vump4_get_dref_nth(VuMp4DrefEntry *head, uint32_t index, VuMp4DrefEntry **out);

int  vump4_get_sgpd_info(VuMp4Context *ctx, VuMp4SgpdNode *head, uint32_t index, uint32_t *out_pair);
int  vump4_parse_tele_entry(VuMp4Context *ctx, VuMp4SgpdEntry *entry, uint8_t *out_flag);
int  vump4_parse_seig_entry(VuMp4Context *ctx, VuMp4SgpdEntry *entry, VuMp4SeigEntry *out);
int  vump4_get_sgpd_entry_vide(VuMp4Context *ctx, VuMp4SgpdNode *head, uint32_t sgpd_idx,
                               uint32_t entry_idx, VuMp4SgpdEntryOut *out);
int  vump4_get_sgpd_entry_soun(VuMp4Context *ctx, VuMp4SgpdNode *head, uint32_t sgpd_idx,
                               uint32_t entry_idx, VuMp4SgpdEntryOut *out);
int  vump4_get_sgpd_entry_subt(VuMp4Context *ctx, VuMp4SgpdNode *head, uint32_t sgpd_idx,
                               uint32_t entry_idx, VuMp4SgpdEntryOut *out);

int  vump4_free_pssh_list(VuMp4Context *ctx, VuMp4PsshNode *head);
int  vump4_free_trex_list(VuMp4Context *ctx, VuMp4TrexNode *head);
int  vump4_free_sinf_list(VuMp4Context *ctx, VuMp4SinfNode *head);
int  vump4_free_subt_slices(VuMp4Context *ctx, void **subt_entry);
int  vump4_free_esds(VuMp4Context *ctx, VuMp4EsdsInfo *esds);
int  vump4_free_stvi(VuMp4Context *ctx, VuMp4StviInfo *stvi);
int  vump4_free_rinf(VuMp4Context *ctx, VuMp4RinfInfo *rinf);
int  vump4_free_sample_entry_list(VuMp4Context *ctx, VuMp4SampleEntry *head);
int  vump4_free_stsd_list(VuMp4Context *ctx, VuMp4StsdList *list);
int  vump4_free_dref_list_box(VuMp4Context *ctx, VuMp4DrefList *list);
int  vump4_free_elst_list_box(VuMp4Context *ctx, VuMp4ElstList *list);
int  vump4_free_nalu_list_raw(VuMp4Context *ctx, VuMp4NaluListRaw *raw);
int  vump4_free_avcc_raw(VuMp4Context *ctx, VuMp4AvccRaw *raw);
int  vump4_free_es_desc_raw(VuMp4Context *ctx, VuMp4EsDescRaw *raw);
int  vump4_free_stvi_raw(VuMp4Context *ctx, VuMp4StviRaw *raw);
int  vump4_free_box_list_nodes(VuMp4Context *ctx, VuMp4BoxListNode *head);
int  vump4_free_box_list(VuMp4Context *ctx, VuMp4BoxList *list);

int  vump4_count_stsd(VuMp4SampleEntry *head, uint32_t *out_count);
int  vump4_count_box_list(VuMp4BoxListNode *head, uint32_t *out_count);
int  vump4_count_sinf(VuMp4SinfNode *head, uint32_t *out_count);
int  vump4_count_sgpd(VuMp4SgpdNode *head, uint32_t *out_count);
int  vump4_find_trex_by_track_id(VuMp4TrexNode *head, uint32_t track_id, VuMp4TrexNode **out);
int  vump4_get_elst_nth(VuMp4ElstEntry *head, uint32_t index, VuMp4ElstEntry **out);
int  vump4_get_stsd_nth(VuMp4SampleEntry *head, uint32_t index, VuMp4SampleEntry **out);
int  vump4_get_nalu_nth(VuMp4NaluNode *head, uint32_t index, VuMp4NaluNode **out);
int  vump4_get_box_list_nth(VuMp4BoxListNode *head, uint32_t index, VuMp4BoxListNode **out);
int  vump4_get_sinf_nth(VuMp4SinfNode *head, uint32_t index, VuMp4SinfNode **out);
int  vump4_get_pssh_nth(VuMp4PsshNode *head, uint32_t index, VuMp4PsshNode **out);
int  vump4_get_sgpd_nth(VuMp4SgpdNode *head, uint32_t index, VuMp4SgpdNode **out);
int  vump4_free_sgpd_list(VuMp4Context *ctx, VuMp4SgpdNode *head);

int  vump4_free_leva_list(VuMp4Context *ctx, VuMp4LevaLevel *head);
int  vump4_free_sbgp_list(VuMp4Context *ctx, VuMp4SbgpNode *head);
int  vump4_free_track_list(VuMp4Context *ctx, VuMp4Track *head);
int  vump4_free_moov_info(VuMp4Context *ctx, VuMp4MoovInfo *moov);
int  vump4_free_init_seg_list(VuMp4Context *ctx, VuMp4InitSeg *head);
int  vump4_free_leva_box(VuMp4Context *ctx, VuMp4LevaBox *leva);
int  vump4_free_ssix_list(VuMp4Context *ctx, VuMp4SsixNode *head);
int  vump4_free_sidx_list(VuMp4Context *ctx, VuMp4SidxNode *head);
int  vump4_free_subs_box(VuMp4Context *ctx, VuMp4SubsBox *subs);
int  vump4_free_saio_list(VuMp4Context *ctx, VuMp4SaioNode *head);
int  vump4_free_saiz_list(VuMp4Context *ctx, VuMp4SaizNode *head);
int  vump4_free_trun_list(VuMp4Context *ctx, VuMp4TrunNode *head);
int  vump4_free_traf_body(VuMp4Context *ctx, VuMp4TrafNode *traf);
int  vump4_free_traf_list(VuMp4Context *ctx, VuMp4TrafNode *head);
int  vump4_free_moof_list(VuMp4Context *ctx, VuMp4MoofNode *head);
int  vump4_free_media_seg_list(VuMp4Context *ctx, VuMp4MediaSeg *head);

int  vump4_count_leva(VuMp4LevaLevel *head, uint32_t *out_count);
int  vump4_count_pssh(VuMp4PsshNode *head, uint32_t *out_count);
int  vump4_count_sbgp(VuMp4SbgpNode *head, uint32_t *out_count);
int  vump4_count_sidx(VuMp4SidxNode *head, uint32_t *out_count);
int  vump4_count_ssix(VuMp4SsixNode *head, uint32_t *out_count);
int  vump4_find_init_seg(VuMp4InitSeg *head, uint32_t id, VuMp4InitSeg **out);
int  vump4_get_leva_nth(VuMp4LevaLevel *head, uint32_t index, VuMp4LevaLevel **out);
int  vump4_find_media_seg(VuMp4MediaSeg *head, uint32_t id, VuMp4MediaSeg **out);
int  vump4_find_matching_saio(VuMp4SaioNode *head, VuMp4SaizNode *saiz, VuMp4SaioNode **out);
int  vump4_get_sbgp_nth(VuMp4SbgpNode *head, uint32_t index, VuMp4SbgpNode **out);
int  vump4_get_sidx_nth(VuMp4SidxNode *head, uint32_t index, VuMp4SidxNode **out);
int  vump4_get_ssix_nth(VuMp4SsixNode *head, uint32_t index, VuMp4SsixNode **out);
int  vump4_find_ssix_by_sidx(VuMp4SsixNode *head, uint32_t sidx_index, VuMp4SsixNode **out);

#ifdef VUMP4_FF4_SESSION
/* the FF4 session build frees these lists with the FF4 destructors */
#define vump4_free_elst_list(ctx, head)	ff4_free_edit_entry_list((ctx), (Ff4EditEntryNode *)(head))
#define vump4_free_dref_list(ctx, head)	ff4_free_dref_list((ctx), (Ff4DrefEntry *)(head))
#else
int  vump4_free_elst_list(VuMp4Context *ctx, VuMp4ElstEntry *head);
int  vump4_free_dref_list(VuMp4Context *ctx, VuMp4DrefEntry *head);
#endif
int  vump4_free_nalu_list(VuMp4Context *ctx, VuMp4NaluNode *head);
int  vump4_free_avcc(VuMp4Context *ctx, VuMp4AvcConfig *avcc);
int  vump4_free_buf_slice_box(VuMp4Context *ctx, VuMp4BufSlice *slice);

/* vump4_parse_top.c */
int  vump4_parse_sgpd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SgpdNode *out);
int  vump4_scan_boxes(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4BoxList *out);
int  vump4_get_dref_info(VuMp4Context *ctx, VuMp4DrefEntry *dref, uint32_t *out_info);
int  vump4_get_dref_location(VuMp4Context *ctx, VuMp4DrefEntry *dref, uint32_t buf_size, void *buf);
int  vump4_get_subt_strings(VuMp4Context *ctx, VuMp4SampleEntry *entry, uint32_t *in_out);
int  vump4_get_sbgp_entry_for_sample(VuMp4Context *ctx, VuMp4SbgpNode *head, uint32_t sbgp_idx,
                                     uint32_t sample_in_trun, VuMp4SbgpOut *out);
int  vump4_get_sbgp_header(VuMp4Context *ctx, VuMp4SbgpNode *head, uint32_t sbgp_idx, VuMp4SbgpOut *out);
int  vump4_get_subs_entry_count(VuMp4Context *ctx, VuMp4SubsBox *subs, uint32_t *out_count);
int  vump4_get_subs_entry_info(VuMp4Context *ctx, VuMp4SubsBox *subs, uint32_t index, uint32_t *out_pair);
int  vump4_get_subs_subsample_info(VuMp4Context *ctx, VuMp4SubsBox *subs, uint32_t entry_idx,
                                   uint16_t sub_idx, VuMp4SubsampleOut *out);
int  vump4_calc_saio_offset(VuMp4Context *ctx, VuMp4Tfhd *tfhd, VuMp4TrunNode *trun_head,
                            VuMp4TrunNode *cur_trun, VuMp4SaizNode *saiz, VuMp4SaioNode *saio,
                            uint32_t sample_idx, uint64_t *out_offset);
int  vump4_find_sample_by_time(VuMp4Context *ctx, VuMp4MediaSeg *seg, uint64_t target_time,
                               int inclusive, int calc_remaining, uint64_t *out_dts, VuMp4SampleOut *out_sample);
int  vump4_find_sync_sample_time(VuMp4Context *ctx, VuMp4MediaSeg *seg, uint64_t target_time,
                                 int inclusive, int forward, uint64_t *out_dts);
int  vump4_check_cur_sample_state(VuMp4MediaSeg *seg);
int  vump4_remove_init_seg(VuMp4Parser *parser, uint32_t id);
int  vump4_remove_media_seg(VuMp4Parser *parser, uint32_t id);
int  vump4_parse_init_seg(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4InitBody *out);
int  vump4_parse_moov(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4MoovInfo *out);
int  vump4_parse_media_seg(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                           uint32_t track_id, uint32_t init_id, VuMp4TrexNode *trex_head, VuMp4MediaSeg *out);
int  vump4_parse_mvex(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4MoovInfo *moov);
int  vump4_parse_sidx(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SidxNode *out);
int  vump4_parse_ssix(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SsixNode *out);
int  vump4_parse_tfhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Tfhd *out);
int  vump4_parse_traf_header(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4TrafNode *out);
int  vump4_parse_subs(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SubsBox *out);
int  vump4_parse_saio(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SaioNode *out);
int  vump4_parse_saiz(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SaizNode *out);
int  vump4_parse_sbgp(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SbgpNode *out);
int  vump4_parse_traf_body(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4TrafNode *io_traf);
int  vump4_calc_prev_traf_end_offset(VuMp4Context *ctx, void *io, VuMp4TrexNode *trex,
                                     VuMp4TrafNode *prev_traf, uint64_t *out_end_offset);
int  vump4_resolve_tfhd_defaults(VuMp4Context *ctx, void *io, uint64_t moof_offset,
                                 VuMp4TrexNode *trex, VuMp4TrafNode *prev_traf, VuMp4Tfhd *tfhd);
int  vump4_parse_trak(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *out);
int  vump4_parse_trun(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4TrunNode *out);
int  vump4_get_trun_sample(VuMp4Context *ctx, VuMp4Tfhd *tfhd, VuMp4TrunNode *trun,
                           uint32_t sample_idx_1based, VuMp4TrunSampleInfo *out);
int  vump4_calc_trun_data_offset(VuMp4Context *ctx, VuMp4Tfhd *tfhd, VuMp4TrunNode *trun, uint64_t *out_offset);
int  vump4_calc_trun_bounds(VuMp4Context *ctx, VuMp4Tfhd *tfhd, VuMp4Tfdt *tfdt, VuMp4TrunNode *trun);

/* vump4_parse_media.c */
int  vump4_read_box_hdr_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t avail,
                           uint32_t *out_type, uint64_t *out_size, uint32_t *out_hdr_len);
int  vump4_read_box_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t avail,
                            uint32_t *out_type, uint64_t *out_size, uint32_t *out_hdr_len);
int  vump4_read_desc_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t avail,
                             uint8_t *out_tag, uint64_t *out_total_size, uint32_t *out_hdr_len);
int  vump4_io_read_alloc(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, void **out_buf);
int  vump4_mem_dup_slice(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                         int is_cstr, VuMp4BufSlice *out);
int  vump4_clamp_count(uint64_t avail_bytes, uint32_t item_size, uint32_t count, uint32_t *out_count);

int  vump4_parse_mvhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4MvhdRaw *out);
int  vump4_parse_pssh(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4PsshRaw *out);
int  vump4_parse_mehd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4MehdRaw *out);
int  vump4_parse_trex(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4TrexRaw *out);
int  vump4_parse_ftyp(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4FtypRaw *out);
int  vump4_parse_tkhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4TkhdRaw *out);
int  vump4_parse_elst_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out);
int  vump4_parse_uuid_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                         int *out_is_dece, VuMp4UuidRaw *out);
int  vump4_parse_uuid_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                          int *out_is_dece, VuMp4UuidRaw *out);
int  vump4_parse_senc(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, uint32_t *out_vf);
int  vump4_parse_tfdt(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Tfdt *out);
int  vump4_parse_box_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t avail, VuMp4BoxHeader *out);
int  vump4_parse_box_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t avail, VuMp4BoxHeader *out);
int  vump4_parse_desc_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t avail, VuMp4BoxHeader *out);
int  vump4_parse_leva(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4LevaBox *out);
int  vump4_parse_edts(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *trak);
int  vump4_parse_mdia(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *trak);
int  vump4_parse_minf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *trak);
int  vump4_parse_moof(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                      uint32_t track_id, uint64_t moof_box_offset, VuMp4TrexNode *trex_head, VuMp4MoofNode *out);
int  vump4_parse_stbl(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *trak);
int  vump4_parse_mdhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4MdhdRaw *out);
int  vump4_parse_hdlr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4HdlrRaw *out);
int  vump4_parse_vmhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4VmhdRaw *out);
int  vump4_parse_smhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SmhdRaw *out);
int  vump4_parse_sthd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, uint32_t *out_vf);
int  vump4_parse_dref_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out);
int  vump4_parse_url_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4UrlRaw *out);
int  vump4_parse_urn_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4UrnRaw *out);
int  vump4_parse_stsd_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out);
int  vump4_parse_elst_entries_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                                  uint32_t version, uint32_t count, VuMp4ElstList *out);
int  vump4_parse_elst_entries_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                                 uint32_t version, uint32_t count, VuMp4ElstList *out);
int  vump4_parse_schi(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                      uint32_t mode, VuMp4SinfNode *sinf, VuMp4RinfInfo *rinf);
int  vump4_parse_sinf_or_rinf(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                              uint32_t mode, VuMp4SinfNode *sinf, VuMp4RinfInfo *rinf);
int  vump4_parse_dsi_desc(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4EsdsInfo *esds);
int  vump4_parse_dec_cfg_desc(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4EsdsInfo *esds);
int  vump4_parse_es_desc(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4EsdsInfo *esds);

/* vump4_parse_sample.c */
int  vump4_parse_sample_entry_children(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                                       uint32_t handler_type, VuMp4SampleEntry *entry, uint64_t stsd_file_base);
int  vump4_parse_stsd_entries_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                                  uint32_t handler_type, uint32_t entry_count, VuMp4StsdList *out,
                                  uint64_t stsd_file_base);
int  vump4_parse_stsd_entries_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                                 uint32_t handler_type, uint32_t entry_count, VuMp4StsdList *out);
int  vump4_parse_dinf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *trak);
int  vump4_parse_visual_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4VisualRaw *out);
int  vump4_parse_audio_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4AudioRaw *out);
int  vump4_parse_grap_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4GrapRaw *out);
int  vump4_parse_odsm_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4SimpleEntryRaw *out);
int  vump4_parse_bkdt_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4SimpleEntryRaw *out);
int  vump4_parse_meta_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4SimpleEntryRaw *out);
int  vump4_parse_pkdt_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4SimpleEntryRaw *out);
int  vump4_parse_subt_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4SubtRaw *out);
int  vump4_parse_esds_hdr(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4EsdsRaw *out);
int  vump4_parse_es_desc_hdr(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4EsDescRaw *out);
int  vump4_parse_dec_cfg_hdr(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4DecCfgRaw *out);
int  vump4_parse_nalu_array(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                            uint32_t count, VuMp4NaluListRaw *out);
int  vump4_parse_avcc_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4AvccRaw *out);
int  vump4_parse_3stp_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4Stp3Raw *out);
int  vump4_parse_frma_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4FrmaRaw *out);
int  vump4_parse_tenc_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4TencRaw *out);
int  vump4_parse_stvi_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4StviRaw *out);
int  vump4_parse_btrt_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4BtrtRaw *out);
int  vump4_parse_ddts_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4DdtsRaw *out);
int  vump4_parse_dac3_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4Dac3Raw *out);
int  vump4_parse_dec3_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4Dec3Raw *out);
int  vump4_parse_dref_entries_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                                  uint32_t entry_count, VuMp4DrefList *out);
int  vump4_parse_dref_entries_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                                 uint32_t entry_count, VuMp4DrefList *out);

#endif /* VUMP4_INTERNAL_H */
