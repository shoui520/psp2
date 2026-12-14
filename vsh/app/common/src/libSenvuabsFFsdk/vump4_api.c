#include "vump4_internal.h"

extern void *sceClibMemcpy_safe(void *dst, const void *src, size_t n);

typedef struct VuMp4DateTime {
    uint16_t year;
    uint16_t month;
    uint16_t day;
    uint16_t hour;
    uint16_t minute;
    uint16_t second;
} VuMp4DateTime; /* 0x0C */

typedef struct VuMp4PoolStats {
    uint64_t pool1_limit;
    uint64_t pool1_used;
    uint64_t pool1_free;
    uint64_t pool2_limit;
    uint64_t pool2_used;
    uint64_t pool2_free;
} VuMp4PoolStats; /* 0x30 */

typedef struct VuMp4InitSegInfo {
    uint32_t flags;                     /* +0x00 */
    uint32_t ftyp_major_brand;          /* +0x04 */
    uint32_t ftyp_minor_version;        /* +0x08 */
    uint32_t ftyp_compat_count;         /* +0x0C */
    struct {
        uint64_t creation_time;         /* +0x00 */
        uint64_t modification_time;     /* +0x08 */
        uint32_t timescale;             /* +0x10 */
        uint64_t duration;              /* +0x18 */
        uint16_t rate_int;              /* +0x20 */
        uint16_t rate_frac;             /* +0x22 */
        uint8_t  volume_int;            /* +0x24 */
        uint8_t  volume_frac;           /* +0x25 */
        uint32_t matrix[9];             /* +0x28 */
        uint32_t next_track_id;         /* +0x4C */
    } mvhd;                             /* +0x10 */
    struct {
        uint32_t flags;                 /* +0x00 */
        uint64_t creation_time;         /* +0x08 */
        uint64_t modification_time;     /* +0x10 */
        uint32_t track_id;              /* +0x18 */
        uint64_t duration;              /* +0x20 */
        int16_t  layer;                 /* +0x28 */
        int16_t  alternate_group;       /* +0x2A */
        uint8_t  volume_int;            /* +0x2C */
        uint8_t  volume_frac;           /* +0x2D */
        uint32_t matrix[9];             /* +0x30 */
        uint16_t width_int;             /* +0x54 */
        uint16_t width_frac;            /* +0x56 */
        uint16_t height_int;            /* +0x58 */
        uint16_t height_frac;           /* +0x5A */
    } tkhd;                             /* +0x60 */
    uint32_t elst_count;                /* +0xC0 */
    struct {
        uint64_t creation_time;         /* +0x00 */
        uint64_t modification_time;     /* +0x08 */
        uint32_t timescale;             /* +0x10 */
        uint64_t duration;              /* +0x18 */
        uint16_t language;              /* +0x20 */
    } mdhd;                             /* +0xC8 */
    struct {
        uint32_t handler_type;          /* +0x00 */
        VuMp4Range name;                /* +0x08 */
    } hdlr;                             /* +0xF0 */
    struct {
        uint16_t graphicsmode;          /* +0x00 */
        uint16_t opcolor[3];            /* +0x02 */
    } vmhd;                             /* +0x108 */
    struct {
        uint8_t  balance_int;           /* +0x00 */
        uint8_t  balance_frac;          /* +0x01 */
    } smhd;                             /* +0x110 */
    uint32_t dref_count;                /* +0x114 */
    uint32_t stsd_count;                /* +0x118 */
    uint32_t sbgp_count;                /* +0x11C */
    uint32_t sgpd_count;                /* +0x120 */
    uint64_t mehd_duration;             /* +0x128 */
    uint32_t trex_track_id;             /* +0x130 */
    uint32_t trex_default_desc_idx;     /* +0x134 */
    uint32_t trex_default_duration;     /* +0x138 */
    uint32_t trex_default_size;         /* +0x13C */
    uint32_t trex_default_flags;        /* +0x140 */
    uint32_t leva_count;                /* +0x144 */
    uint32_t pssh_count;                /* +0x148 */
    uint64_t free_box_offset;           /* +0x150 */
    uint64_t free_box_size;             /* +0x158 */
    uint64_t free_payload_offset;       /* +0x160 */
    uint64_t free_payload_size;         /* +0x168 */
} VuMp4InitSegInfo; /* 0x170 */

typedef struct VuMp4ElstOut {
    uint64_t segment_duration;
    int64_t  media_time;
    int16_t  media_rate_integer;
    int16_t  media_rate_fraction;
} VuMp4ElstOut; /* 0x18 */

typedef struct VuMp4VideoEntryOut {
    uint32_t kind;                      /* +0x00 */
    uint32_t format;                    /* +0x04 */
    uint32_t data_ref_index;            /* +0x08 */
    uint16_t width;                     /* +0x0C */
    uint16_t height;                    /* +0x0E */
    uint16_t horiz_res_int;             /* +0x10 */
    uint16_t horiz_res_frac;            /* +0x12 */
    uint16_t vert_res_int;              /* +0x14 */
    uint16_t vert_res_frac;             /* +0x16 */
    uint16_t frame_count;               /* +0x18 */
    uint8_t  compressor_name[32];       /* +0x1A */
    uint16_t depth;                     /* +0x3A */
    uint32_t flags;                     /* +0x3C */
    uint8_t  avc_cfg_version;           /* +0x40 */
    uint8_t  avc_profile;               /* +0x41 */
    uint8_t  avc_profile_compat;        /* +0x42 */
    uint8_t  avc_level;                 /* +0x43 */
    uint8_t  avc_len_size_minus1;       /* +0x44 */
    uint32_t avc_sps_count;             /* +0x48 */
    uint32_t avc_pps_count;             /* +0x4C */
    uint32_t avc_has_ext;               /* +0x50 */
    uint8_t  avc_chroma_format;         /* +0x54 */
    uint8_t  avc_bit_depth_luma;        /* +0x55 */
    uint8_t  avc_bit_depth_chroma;      /* +0x56 */
    uint32_t avc_sps_ext_count;         /* +0x58 */
    uint32_t sinf_count;                /* +0x5C */
    uint32_t rinf_raw_size;             /* +0x60 */
} VuMp4VideoEntryOut; /* 0x64 */

typedef struct VuMp4AudioEntryOut {
    uint32_t kind;                      /* +0x00 */
    uint32_t format;                    /* +0x04 */
    uint32_t data_ref_index;            /* +0x08 */
    uint16_t channel_count;             /* +0x0C */
    uint16_t sample_size;               /* +0x0E */
    uint16_t sample_rate_int;           /* +0x10 */
    uint16_t sample_rate_frac;          /* +0x12 */
    uint32_t flags;                     /* +0x14 */
    uint8_t  object_type_indication;    /* +0x18 */
    uint8_t  stream_type;               /* +0x19 */
    uint8_t  up_stream;                 /* +0x1A */
    uint32_t buffer_size_db;            /* +0x1C */
    uint32_t max_bitrate;               /* +0x20 */
    uint32_t avg_bitrate;               /* +0x24 */
    uint32_t dsi_size;                  /* +0x28 */
    uint32_t esds_raw_size;             /* +0x2C */
    uint32_t sinf_count;                /* +0x30 */
} VuMp4AudioEntryOut; /* 0x34 */

typedef struct VuMp4SubtEntryOut {
    uint32_t kind;                      /* +0x00 */
    uint32_t format;                    /* +0x04 */
    uint32_t data_ref_index;            /* +0x08 */
    uint32_t xml_ns_size;               /* +0x0C */
    uint32_t schema_loc_size;           /* +0x10 */
    uint32_t image_mime_size;           /* +0x14 */
    uint32_t flags;                     /* +0x18 */
    uint32_t btrt_buffer_size_db;       /* +0x1C */
    uint32_t btrt_max_bitrate;          /* +0x20 */
    uint32_t btrt_avg_bitrate;          /* +0x24 */
    uint32_t sinf_count;                /* +0x28 */
} VuMp4SubtEntryOut; /* 0x2C */

typedef struct VuMp4SinfOut {
    uint32_t flags;                     /* +0x00 */
    uint32_t frma;                      /* +0x04 */
    uint32_t tenc_is_encrypted;         /* +0x08 */
    uint8_t  tenc_iv_size;              /* +0x0C */
    uint8_t  tenc_kid[16];              /* +0x0D */
    uint64_t box_offset;                /* +0x20 */
    uint64_t box_size;                  /* +0x28 */
} VuMp4SinfOut; /* 0x30 */

typedef struct VuMp4RinfOut {
    uint32_t flags;                     /* +0x00 */
    uint32_t frma;                      /* +0x04 */
    uint8_t  stvi_single_view_allowed;  /* +0x08 */
    uint32_t stvi_stereo_scheme;        /* +0x0C */
    uint32_t stvi_ext_size;             /* +0x10 */
} VuMp4RinfOut; /* 0x14 */

typedef struct VuMp4LevaOut {
    uint32_t track_id;                  /* +0x00 */
    uint8_t  padding_flag;              /* +0x04 */
    uint8_t  assignment_type;           /* +0x05 */
    uint32_t grouping_type;             /* +0x08 */
    uint32_t grouping_type_param;       /* +0x0C */
    uint32_t sub_track_id;              /* +0x10 */
} VuMp4LevaOut; /* 0x14 */

typedef struct VuMp4PsshOut {
    uint8_t  system_id[16];             /* +0x00 */
    uint64_t data_offset;               /* +0x10 */
    uint64_t data_size;                 /* +0x18 */
    uint64_t box_offset;                /* +0x20 */
    uint64_t box_size;                  /* +0x28 */
} VuMp4PsshOut; /* 0x30 */

typedef struct VuMp4MediaSegInfo {
    uint32_t flags;                     /* +0x00 */
    uint32_t styp_major_brand;          /* +0x04 */
    uint32_t styp_minor_version;        /* +0x08 */
    uint32_t styp_compat_count;         /* +0x0C */
    uint32_t sidx_count;                /* +0x10 */
    uint32_t ssix_count;                /* +0x14 */
    uint64_t first_moof_tfdt;           /* +0x18 */
} VuMp4MediaSegInfo; /* 0x20 */

typedef struct VuMp4SidxOut {
    uint64_t box_offset;                /* +0x00 */
    uint64_t box_size;                  /* +0x08 */
    uint32_t reference_id;              /* +0x10 */
    uint32_t timescale;                 /* +0x14 */
    uint64_t earliest_presentation_time;/* +0x18 */
    uint64_t first_offset;              /* +0x20 */
    uint16_t reference_count;           /* +0x28 */
    uint32_t has_ssix;                  /* +0x2C */
    uint32_t ssix_index;                /* +0x30 */
} VuMp4SidxOut; /* 0x38 */

typedef struct VuMp4SidxRefOut {
    uint8_t  reference_type;            /* +0x00 */
    uint32_t referenced_size;           /* +0x04 */
    uint32_t subsegment_duration;       /* +0x08 */
    uint8_t  starts_with_sap;           /* +0x0C */
    uint8_t  sap_type;                  /* +0x0D */
    uint32_t sap_delta_time;            /* +0x10 */
} VuMp4SidxRefOut; /* 0x14 */

typedef struct VuMp4SsixRangeOut {
    uint8_t  level;                     /* +0x00 */
    uint32_t range_size;                /* +0x04 */
} VuMp4SsixRangeOut; /* 0x08 */

/* 0x81000000 */
int module_start(size_t arglen, const void *argp)
{
    (void)arglen;
    (void)argp;
    return 0;
}

/* 0x81000004 */
int module_stop(size_t arglen, const void *argp)
{
    (void)arglen;
    (void)argp;
    return 0;
}

/* 0x81000008 */
void *memcpy(void *dst, const void *src, size_t n)
{
    return sceClibMemcpy_safe(dst, src, n);
}

/* 0x81000010 */
int SceLibFflVuMp4_2DD28439(const VuMp4Context *params, VuMp4Context **out_ctx)
{
    int ret = VUMP4_OK;
    VuMp4Context *ctx;

    if (params == NULL || out_ctx == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ctx = (VuMp4Context *)params->malloc_fn(params->user_ctx, sizeof(VuMp4Context));
        if (ctx == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
        } else {
            params->memset_fn(params->user_ctx, ctx, 0, sizeof(VuMp4Context));
            params->memcpy_fn(params->user_ctx, ctx, 0x38, params, 0x38);
            *out_ctx = ctx;
        }
    }
    return ret;
}

/* 0x8100006c */
int SceLibFflVuMp4_81BE7CA2(VuMp4Context *ctx)
{
    if (ctx != NULL)
        vump4_free(ctx, ctx);
    return VUMP4_OK;
}

/* 0x8100007a */
int SceLibFflVuMp4_51847BAC(VuMp4Context *ctx, uint64_t timestamp, VuMp4DateTime *out)
{
    uint8_t days_in_month[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    VuMp4DateTime dt;
    uint16_t sec, min, hour;
    uint64_t total_days, cycles_400, rem_days;
    uint32_t y_off;
    int is_leap = 0;
    uint64_t full_year;
    uint32_t m_idx;

    if (ctx == NULL || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    sec = (uint16_t)(timestamp % 60);
    timestamp /= 60;
    min = (uint16_t)(timestamp % 60);
    timestamp /= 60;
    hour = (uint16_t)(timestamp % 24);
    total_days = timestamp / 24;

    cycles_400 = total_days / 146097;
    rem_days = total_days % 146097;

    for (y_off = 0; y_off < 400; y_off++) {
        uint32_t yr = y_off + 1904;
        uint32_t ydays;
        if (yr % 400 == 0)
            is_leap = 1;
        else if (yr % 100 != 0 && (yr & 3) == 0)
            is_leap = 1;
        else
            is_leap = 0;

        ydays = is_leap ? 366 : 365;
        if (rem_days < ydays)
            break;
        rem_days -= ydays;
    }

    full_year = 400 * cycles_400 + y_off + 1904;
    if ((full_year & ~0xFFFFULL) != 0)
        return VUMP4_ERR_OVERFLOW;

    for (m_idx = 0; m_idx < 12; m_idx++) {
        uint64_t mdays = days_in_month[m_idx];
        if (m_idx == 1 && is_leap != 0)
            mdays++;
        if (rem_days < mdays)
            break;
        rem_days -= mdays;
    }

    vump4_memset(ctx, &dt, 0, sizeof(dt));
    dt.year = (uint16_t)full_year;
    dt.month = (uint16_t)(m_idx + 1);
    dt.day = (uint16_t)(rem_days + 1);
    dt.hour = hour;
    dt.minute = min;
    dt.second = sec;
    vump4_memcpy(ctx, out, sizeof(dt), &dt, sizeof(dt));
    return VUMP4_OK;
}

/* 0x810002d6 */
int SceLibFflVuMp4_CB181128(VuMp4Context *ctx, const VuMp4DateTime *in_dt, uint64_t *out_ts)
{
    uint8_t days_in_month[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    VuMp4DateTime dt;
    int yr_diff;
    uint64_t days;
    uint64_t y_rem, y_idx;
    int is_leap = 0;
    uint64_t max_day;
    uint64_t m_idx;

    if (ctx == NULL || in_dt == NULL || out_ts == NULL)
        return VUMP4_ERR_INVALID_ARG;

    if (in_dt->year < 1904)
        return VUMP4_ERR_INVALID_ARG;
    if (in_dt->month == 0 || in_dt->month > 12)
        return VUMP4_ERR_INVALID_ARG;
    if (in_dt->day == 0 || in_dt->day > 31)
        return VUMP4_ERR_INVALID_ARG;
    if (in_dt->hour > 23)
        return VUMP4_ERR_INVALID_ARG;
    if (in_dt->minute > 59)
        return VUMP4_ERR_INVALID_ARG;
    if (in_dt->second > 60)
        return VUMP4_ERR_INVALID_ARG;

    vump4_memcpy(ctx, &dt, sizeof(dt), in_dt, sizeof(dt));

    yr_diff = dt.year - 1904;
    days = (uint64_t)(yr_diff / 400) * 146097ULL;
    y_rem = (uint64_t)(yr_diff % 400);

    for (y_idx = 0; y_idx < y_rem; y_idx++) {
        uint64_t yr = y_idx + 1904;
        int lp = 0;
        if (yr % 400 == 0)
            lp = 1;
        else if (yr % 100 != 0 && (yr & 3) == 0)
            lp = 1;
        days += lp ? 366 : 365;
    }

    if (dt.year % 400 == 0)
        is_leap = 1;
    else if (dt.year % 100 != 0 && dt.year % 4 == 0)
        is_leap = 1;

    max_day = days_in_month[dt.month - 1];
    if (dt.month == 2 && is_leap != 0)
        max_day++;
    if (dt.day > max_day)
        return VUMP4_ERR_INVALID_ARG;

    for (m_idx = 0; m_idx < 12; m_idx++) {
        uint64_t mdays;
        if ((uint64_t)dt.month - m_idx < 2)
            break;
        mdays = days_in_month[m_idx];
        if ((uint32_t)m_idx == 1 && is_leap != 0)
            mdays++;
        days += mdays;
    }

    days += (uint64_t)dt.day - 1;
    *out_ts = days * 86400ULL + (uint64_t)dt.hour * 3600ULL + (uint64_t)dt.minute * 60ULL + (uint64_t)dt.second;
    return VUMP4_OK;
}

/* 0x8100062e */
int SceLibFflVuMp4_C1EEFC84(uint64_t value, uint32_t src_timescale, uint32_t dst_timescale, uint64_t *out)
{
    uint64_t prod_hi = 0, prod_lo = 0;
    uint64_t q_hi = 0, q_lo = 0, rem = 0;
    int ret;

    if (src_timescale == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_u64_mul_128(value, (uint64_t)dst_timescale, &prod_hi, &prod_lo);
    if (ret != VUMP4_OK)
        return ret;

    ret = vump4_u128_div_u64(prod_hi, prod_lo, (uint64_t)src_timescale, &q_hi, &q_lo, &rem);
    if (ret != VUMP4_OK)
        return ret;

    if (q_hi != 0)
        return VUMP4_ERR_OVERFLOW;

    *out = q_lo;
    return VUMP4_OK;
}

/* 0x810006e2 */
int SceLibFflVuMp4_03ED506A(VuMp4Context *ctx, VuMp4PoolStats *out)
{
    int ret = VUMP4_OK;

    if (ctx == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (ctx->pool1_limit < ctx->pool1_used || ctx->pool2_limit < ctx->pool2_used) {
        ret = VUMP4_ERR_INTERNAL;
    } else {
        vump4_memset(ctx, out, 0, sizeof(VuMp4PoolStats));
        out->pool1_limit = ctx->pool1_limit;
        out->pool1_used = ctx->pool1_used;
        out->pool1_free = ctx->pool1_limit - ctx->pool1_used;
        out->pool2_limit = ctx->pool2_limit;
        out->pool2_used = ctx->pool2_used;
        out->pool2_free = ctx->pool2_limit - ctx->pool2_used;
    }
    return ret;
}

/* 0x81000778 */
int SceLibFflVuMp4_3F40ABF3(VuMp4Parser *parser)
{
    if (parser != NULL) {
        vump4_free_init_seg_list(parser->ctx, parser->init_head);
        vump4_free_media_seg_list(parser->ctx, parser->media_head);
        vump4_pool_free(parser->ctx, parser);
    }
    return VUMP4_OK;
}

/* 0x8100079a */
int SceLibFflVuMp4_A10EBDA3(VuMp4Context *ctx, const uint64_t *mem_limit, VuMp4Parser **out_parser)
{
    VuMp4Parser *parser;
    int ret;

    if (ctx == NULL || mem_limit == NULL || out_parser == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_pool_set_limits(ctx, 0, *mem_limit, 0, sizeof(VuMp4Parser));
    if (ret != VUMP4_OK)
        return ret;

    parser = (VuMp4Parser *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4Parser));
    if (parser == NULL)
        return VUMP4_ERR_NO_MEMORY;

    parser->ctx = ctx;
    *out_parser = parser;
    return VUMP4_OK;
}

/* 0x810007ec */
int SceLibFflVuMp4_18AF7E91(VuMp4Parser *parser, void *io, uint64_t offset, uint64_t size, uint32_t *out_id)
{
    VuMp4InitSeg *seg = NULL;
    uint32_t new_id;
    int ret;

    if (parser == NULL || io == NULL || size < 8 || out_id == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        new_id = parser->next_init_id + 1;
        seg = (VuMp4InitSeg *)vump4_pool_alloc(parser->ctx, 1, sizeof(VuMp4InitSeg));
        if (seg == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
        } else {
            seg->io_handle = io;
            seg->id = new_id;
            seg->next = NULL;

            ret = vump4_parse_init_seg(parser->ctx, io, offset, size, &seg->body);
            if (ret == VUMP4_OK) {
                if (parser->init_head != NULL) {
                    parser->init_tail->next = seg;
                    parser->init_tail = parser->init_tail->next;
                } else {
                    parser->init_head = seg;
                    parser->init_tail = seg;
                }
                seg = NULL;
                parser->next_init_id++;
                *out_id = new_id;
            }
        }
    }

    if (parser != NULL)
        vump4_free_init_seg_list(parser->ctx, seg);
    return ret;
}

/* 0x810008ce */
int SceLibFflVuMp4_29BD5D63(VuMp4Parser *parser, uint32_t init_id)
{
    if (parser == NULL || init_id == 0)
        return VUMP4_ERR_INVALID_ARG;
    return vump4_remove_init_seg(parser, init_id);
}

/* 0x810008e2 */
int SceLibFflVuMp4_85737DF2(VuMp4Parser *parser, uint32_t init_id, VuMp4InitSegInfo *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4TrexNode *trex = NULL;
    VuMp4InitSegInfo info;
    uint32_t cnt = 0;
    int ret;

    if (parser == NULL || init_id == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    vump4_memset(parser->ctx, &info, 0, sizeof(info));

    if (seg->body.ftyp_range.offset != 0) {
        info.flags |= 0x01;
        info.ftyp_major_brand = seg->body.major_brand;
        info.ftyp_minor_version = seg->body.minor_version;
        info.ftyp_compat_count = (uint32_t)(seg->body.compat_brands_size >> 2);
    }

    if (seg->body.moov.payload_range.offset != 0) {
        VuMp4MoovInfo *moov = &seg->body.moov;

        if (moov->mvhd_range.offset != 0) {
            info.mvhd.creation_time = moov->mvhd_creation_time;
            info.mvhd.modification_time = moov->mvhd_modification_time;
            info.mvhd.timescale = moov->mvhd_timescale;
            info.mvhd.duration = moov->mvhd_duration;
            info.mvhd.rate_int = (uint16_t)(moov->mvhd_rate >> 16);
            info.mvhd.rate_frac = (uint16_t)(moov->mvhd_rate & 0xFFFF);
            info.mvhd.volume_int = (uint8_t)(moov->mvhd_volume >> 8);
            info.mvhd.volume_frac = (uint8_t)(moov->mvhd_volume & 0xFF);
            vump4_memcpy(parser->ctx, info.mvhd.matrix, sizeof(info.mvhd.matrix),
                         moov->mvhd_matrix, sizeof(moov->mvhd_matrix));
            info.mvhd.next_track_id = moov->mvhd_next_track_id;
            info.flags |= 0x02;
        }

        if (moov->trak_head != NULL) {
            VuMp4Track *trak = moov->trak_head;

            if (trak->tkhd_range.offset != 0) {
                info.tkhd.flags = trak->tkhd_version_flags & 0xFFFFFF;
                info.tkhd.creation_time = trak->tkhd_creation_time;
                info.tkhd.modification_time = trak->tkhd_modification_time;
                info.tkhd.track_id = trak->track_id;
                info.tkhd.duration = trak->tkhd_duration;
                info.tkhd.layer = trak->layer;
                info.tkhd.alternate_group = trak->alternate_group;
                info.tkhd.volume_int = (uint8_t)((uint16_t)trak->volume >> 8);
                info.tkhd.volume_frac = (uint8_t)((uint16_t)trak->volume & 0xFF);
                vump4_memcpy(parser->ctx, info.tkhd.matrix, sizeof(info.tkhd.matrix),
                             trak->matrix, sizeof(trak->matrix));
                info.tkhd.width_int = (uint16_t)(trak->width >> 16);
                info.tkhd.width_frac = (uint16_t)(trak->width & 0xFFFF);
                info.tkhd.height_int = (uint16_t)(trak->height >> 16);
                info.tkhd.height_frac = (uint16_t)(trak->height & 0xFFFF);
                info.flags |= 0x04;
            }

            if (trak->elst.head != NULL) {
                ret = vump4_count_elst(trak->elst.head, &cnt);
                if (ret != VUMP4_OK)
                    return ret;
                info.elst_count = cnt;
                info.flags |= 0x08;
            }

            if (trak->mdhd_range.offset != 0) {
                info.mdhd.creation_time = trak->mdhd_creation_time;
                info.mdhd.modification_time = trak->mdhd_modification_time;
                info.mdhd.timescale = trak->mdhd_timescale;
                info.mdhd.duration = trak->mdhd_duration;
                info.mdhd.language = trak->language;
                info.flags |= 0x10;
            }

            if (trak->hdlr_range.offset != 0) {
                info.hdlr.handler_type = trak->handler_type;
                info.hdlr.name.offset = trak->hdlr_name_range.offset;
                info.hdlr.name.size = trak->hdlr_name_range.size;
                info.flags |= 0x20;
            }

            if (trak->media_hdr_range.offset != 0) {
                if (trak->media_hdr_type == FOURCC_VMHD) {
                    info.vmhd.graphicsmode = trak->vmhd_graphicsmode_or_smhd_balance;
                    vump4_memcpy(parser->ctx, info.vmhd.opcolor, sizeof(info.vmhd.opcolor),
                                 trak->vmhd_opcolor, sizeof(trak->vmhd_opcolor));
                    info.flags |= 0x40;
                } else if (trak->media_hdr_type == FOURCC_SMHD) {
                    info.smhd.balance_int = (uint8_t)(trak->vmhd_graphicsmode_or_smhd_balance >> 8);
                    info.smhd.balance_frac = (uint8_t)(trak->vmhd_graphicsmode_or_smhd_balance & 0xFF);
                    info.flags |= 0x80;
                }
            }

            if (trak->dref_head != NULL) {
                ret = vump4_count_dref(trak->dref_head, &cnt);
                if (ret != VUMP4_OK)
                    return ret;
                info.dref_count = cnt;
                info.flags |= 0x100;
            }

            if (trak->stsd_head != NULL) {
                ret = vump4_count_stsd(trak->stsd_head, &cnt);
                if (ret != VUMP4_OK)
                    return ret;
                info.stsd_count = cnt;
                info.flags |= 0x200;
            }

            if (trak->sbgp_head != NULL) {
                ret = vump4_count_sbgp(trak->sbgp_head, &cnt);
                if (ret != VUMP4_OK)
                    return ret;
                info.sbgp_count = cnt;
                info.flags |= 0x400;
            }

            if (trak->sgpd_head != NULL) {
                ret = vump4_count_sgpd(trak->sgpd_head, &cnt);
                if (ret != VUMP4_OK)
                    return ret;
                info.sgpd_count = cnt;
                info.flags |= 0x800;
            }

            if (moov->trex_head != NULL) {
                ret = vump4_find_trex_by_track_id(moov->trex_head, trak->track_id, &trex);
                if (ret != VUMP4_OK)
                    return ret;
                info.trex_track_id = trex->track_id;
                info.trex_default_desc_idx = trex->default_sample_desc_index;
                info.trex_default_duration = trex->default_sample_duration;
                info.trex_default_size = trex->default_sample_size;
                info.trex_default_flags = trex->default_sample_flags;
                info.flags |= 0x2000;
            }
        }

        if (moov->mehd_range.offset != 0) {
            info.mehd_duration = moov->mehd_duration;
            info.flags |= 0x1000;
        }

        if (moov->leva_head != NULL) {
            ret = vump4_count_leva(moov->leva_head, &cnt);
            if (ret != VUMP4_OK)
                return ret;
            info.leva_count = cnt;
            info.flags |= 0x4000;
        }

        if (moov->pssh_head != NULL) {
            ret = vump4_count_pssh(moov->pssh_head, &cnt);
            if (ret != VUMP4_OK)
                return ret;
            info.pssh_count = cnt;
            info.flags |= 0x8000;
        }

        if (moov->free_payload_range.offset != 0) {
            info.free_box_offset = moov->free_box_range.offset;
            info.free_box_size = moov->free_box_range.size;
            info.free_payload_offset = moov->free_payload_range.offset;
            info.free_payload_size = moov->free_payload_range.size;
            info.flags |= 0x10000;
        }
    }

    vump4_memcpy(parser->ctx, out, sizeof(info), &info, sizeof(info));
    return VUMP4_OK;
}

/* 0x81000d4a */
int SceLibFflVuMp4_72C4BA21(VuMp4Parser *parser, uint32_t init_id, uint32_t brand_idx, uint32_t *out_brand)
{
    VuMp4InitSeg *seg = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || brand_idx == 0 || out_brand == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else if (seg->body.ftyp_range.offset == 0) {
                ret = VUMP4_ERR_NOT_FOUND;
            } else {
                const uint8_t *brands = (const uint8_t *)seg->body.compat_brands;
                uint64_t brands_size = seg->body.compat_brands_size;
                if (brands == NULL || (brands_size >> 2) < (uint64_t)brand_idx) {
                    ret = VUMP4_ERR_NOT_FOUND;
                } else {
                    *out_brand = vump4_be32(brands + brand_idx * 4 - 4);
                }
            }
        }
    }
    return ret;
}

/* 0x81000e10 */
int SceLibFflVuMp4_C9CC3A57(VuMp4Parser *parser, uint32_t init_id, uint32_t elst_idx, VuMp4ElstOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4ElstEntry *ent = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || elst_idx == 0 || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else if (seg->body.moov.trak_head == NULL) {
                ret = VUMP4_ERR_NOT_FOUND;
            } else {
                ret = vump4_get_elst_nth(seg->body.moov.trak_head->elst.head, elst_idx, &ent);
                if (ret == VUMP4_OK) {
                    if (ent == NULL) {
                        ret = VUMP4_ERR_NOT_FOUND;
                    } else {
                        vump4_memset(parser->ctx, out, 0, sizeof(VuMp4ElstOut));
                        out->segment_duration = ent->segment_duration;
                        out->media_time = ent->media_time;
                        out->media_rate_integer = ent->media_rate_integer;
                        out->media_rate_fraction = ent->media_rate_fraction;
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x81000ec4 */
int SceLibFflVuMp4_5480C4A6(VuMp4Parser *parser, uint32_t init_id, uint32_t dref_idx, uint32_t *out_info)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4DrefEntry *dref = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || dref_idx == 0 || out_info == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_dref_nth(seg->body.moov.trak_head->dref_head, dref_idx, &dref);
    if (ret != VUMP4_OK)
        return ret;
    if (dref == NULL)
        return VUMP4_ERR_NOT_FOUND;

    return vump4_get_dref_info(parser->ctx, dref, out_info);
}

/* 0x81000f46 */
int SceLibFflVuMp4_D6B39144(VuMp4Parser *parser, uint32_t init_id, uint32_t dref_idx, uint32_t buf_size, void *buf)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4DrefEntry *dref = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || dref_idx == 0 || buf == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_dref_nth(seg->body.moov.trak_head->dref_head, dref_idx, &dref);
    if (ret != VUMP4_OK)
        return ret;
    if (dref == NULL)
        return VUMP4_ERR_NOT_FOUND;

    return vump4_get_dref_location(parser->ctx, dref, buf_size, buf);
}

/* 0x81000fde */
int SceLibFflVuMp4_99EFE6F9(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx, VuMp4VideoEntryOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4VideoEntryOut info;
    uint32_t sps_cnt = 0, pps_cnt = 0, ext_cnt = 0, sinf_cnt = 0;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
    if (ret != VUMP4_OK)
        return ret;
    if (ent == NULL)
        return VUMP4_ERR_INTERNAL;
    if (ent->kind != VUMP4_ENTRY_VIDEO_AVC)
        return VUMP4_ERR_UNSUPPORTED;

    vump4_memset(parser->ctx, &info, 0, sizeof(info));
    info.kind = ent->kind;
    info.format = ent->format;
    info.data_ref_index = ent->u.video.data_ref_index;
    info.width = ent->u.video.width;
    info.height = ent->u.video.height;
    info.horiz_res_int = (uint16_t)(ent->u.video.horiz_res >> 16);
    info.horiz_res_frac = (uint16_t)(ent->u.video.horiz_res & 0xFFFF);
    info.vert_res_int = (uint16_t)(ent->u.video.vert_res >> 16);
    info.vert_res_frac = (uint16_t)(ent->u.video.vert_res & 0xFFFF);
    info.frame_count = ent->u.video.frame_count;
    vump4_memcpy(parser->ctx, info.compressor_name, 32, ent->u.video.compressor_name, 32);
    info.depth = ent->u.video.depth;

    if (ent->u.video.avcc != NULL) {
        VuMp4AvcConfig *avcc = ent->u.video.avcc;
        ret = vump4_count_nalu(avcc->sps_head, &sps_cnt);
        if (ret != VUMP4_OK)
            return ret;
        ret = vump4_count_nalu(avcc->pps_head, &pps_cnt);
        if (ret != VUMP4_OK)
            return ret;
        info.avc_cfg_version = avcc->configuration_version;
        info.avc_profile = avcc->profile_indication;
        info.avc_profile_compat = avcc->profile_compatibility;
        info.avc_level = avcc->level_indication;
        info.avc_len_size_minus1 = avcc->length_size_minus_one;
        info.avc_sps_count = sps_cnt;
        info.avc_pps_count = pps_cnt;
        info.avc_has_ext = avcc->has_ext;
        if (avcc->has_ext != 0) {
            ret = vump4_count_nalu(avcc->sps_ext_head, &ext_cnt);
            if (ret != VUMP4_OK)
                return ret;
            info.avc_chroma_format = avcc->chroma_format;
            info.avc_bit_depth_luma = avcc->bit_depth_luma_minus8;
            info.avc_bit_depth_chroma = avcc->bit_depth_chroma_minus8;
            info.avc_sps_ext_count = ext_cnt;
        }
        info.flags |= 1;
    }

    if (ent->u.video.sinf_head != NULL) {
        ret = vump4_count_sinf(ent->u.video.sinf_head, &sinf_cnt);
        if (ret != VUMP4_OK)
            return ret;
        info.sinf_count = sinf_cnt;
        info.flags |= 2;
    }

    if (ent->u.video.rinf != NULL) {
        info.rinf_raw_size = (uint32_t)ent->u.video.rinf->raw_size;
        info.flags |= 4;
    }

    vump4_memcpy(parser->ctx, out, sizeof(info), &info, sizeof(info));
    return VUMP4_OK;
}

/* 0x810011aa */
int SceLibFflVuMp4_9098F5CF(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx, VuMp4AudioEntryOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4AudioEntryOut info;
    uint32_t sinf_cnt = 0;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
    if (ret != VUMP4_OK)
        return ret;
    if (ent == NULL)
        return VUMP4_ERR_INTERNAL;
    if (ent->kind != VUMP4_ENTRY_AUDIO_ESDS)
        return VUMP4_ERR_UNSUPPORTED;

    vump4_memset(parser->ctx, &info, 0, sizeof(info));
    info.kind = ent->kind;
    info.format = ent->format;
    info.data_ref_index = ent->u.audio.data_ref_index;
    info.channel_count = ent->u.audio.channel_count;
    info.sample_size = ent->u.audio.sample_size;
    info.sample_rate_int = (uint16_t)(ent->u.audio.sample_rate >> 16);
    info.sample_rate_frac = (uint16_t)(ent->u.audio.sample_rate & 0xFFFF);

    if (ent->u.audio.esds != NULL) {
        VuMp4EsdsInfo *esds = ent->u.audio.esds;
        if (esds->raw_size != 0) {
            info.esds_raw_size = (uint32_t)esds->raw_size;
            info.flags |= 1;
        }
        if (esds->dec_cfg != NULL) {
            info.object_type_indication = esds->dec_cfg->object_type_indication;
            info.stream_type = esds->dec_cfg->stream_type;
            info.up_stream = esds->dec_cfg->up_stream;
            info.buffer_size_db = esds->dec_cfg->buffer_size_db;
            info.max_bitrate = esds->dec_cfg->max_bitrate;
            info.avg_bitrate = esds->dec_cfg->avg_bitrate;
            info.dsi_size = (uint32_t)esds->dsi.size;
            info.flags |= 2;
        }
    }

    if (ent->u.audio.sinf_head != NULL) {
        ret = vump4_count_sinf(ent->u.audio.sinf_head, &sinf_cnt);
        if (ret != VUMP4_OK)
            return ret;
        info.sinf_count = sinf_cnt;
        info.flags |= 4;
    }

    vump4_memcpy(parser->ctx, out, sizeof(info), &info, sizeof(info));
    return VUMP4_OK;
}

/* 0x81001324 */
int SceLibFflVuMp4_EE404088(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx, VuMp4SubtEntryOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4SubtEntryOut info;
    uint32_t sinf_cnt = 0;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
    if (ret != VUMP4_OK)
        return ret;
    if (ent == NULL)
        return VUMP4_ERR_INTERNAL;
    if (ent->kind != VUMP4_ENTRY_SUBT)
        return VUMP4_ERR_UNSUPPORTED;

    vump4_memset(parser->ctx, &info, 0, sizeof(info));
    info.kind = ent->kind;
    info.format = ent->format;
    info.data_ref_index = ent->u.subt.data_ref_index;
    info.xml_ns_size = (uint32_t)ent->u.subt.xml_ns.size;
    info.schema_loc_size = (uint32_t)ent->u.subt.schema_loc.size;
    info.image_mime_size = (uint32_t)ent->u.subt.image_mime.size;

    if (ent->u.subt.btrt != NULL) {
        info.btrt_buffer_size_db = ent->u.subt.btrt->buffer_size_db;
        info.btrt_max_bitrate = ent->u.subt.btrt->max_bitrate;
        info.btrt_avg_bitrate = ent->u.subt.btrt->avg_bitrate;
        info.flags |= 1;
    }

    if (ent->u.subt.sinf_head != NULL) {
        ret = vump4_count_sinf(ent->u.subt.sinf_head, &sinf_cnt);
        if (ret != VUMP4_OK)
            return ret;
        info.sinf_count = sinf_cnt;
        info.flags |= 2;
    }

    vump4_memcpy(parser->ctx, out, sizeof(info), &info, sizeof(info));
    return VUMP4_OK;
}

/* 0x8100142c */
int SceLibFflVuMp4_3277DA0D(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx, uint32_t *in_out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || in_out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
    if (ret != VUMP4_OK)
        return ret;
    if (ent == NULL)
        return VUMP4_ERR_INTERNAL;
    if (ent->kind != VUMP4_ENTRY_SUBT)
        return VUMP4_ERR_UNSUPPORTED;

    return vump4_get_subt_strings(parser->ctx, ent, in_out);
}

/* 0x810014b8 */
int SceLibFflVuMp4_C313011C(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx, uint32_t buf_size, void *buf)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4EsdsInfo *esds;
    void *raw_data;
    uint64_t raw_size;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || buf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else if (seg->body.moov.trak_head == NULL) {
                ret = VUMP4_ERR_NOT_FOUND;
            } else {
                ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
                if (ret == VUMP4_OK) {
                    if (ent == NULL) {
                        ret = VUMP4_ERR_INTERNAL;
                    } else if (ent->kind != VUMP4_ENTRY_AUDIO_ESDS) {
                        ret = VUMP4_ERR_UNSUPPORTED;
                    } else {
                        esds = ent->u.audio.esds;
                        if (esds == NULL) {
                            ret = VUMP4_ERR_NOT_FOUND;
                        } else {
                            raw_data = esds->raw_data;
                            raw_size = esds->raw_size;
                            if (raw_size == 0) {
                                ret = VUMP4_ERR_NOT_FOUND;
                            } else if ((uint64_t)buf_size < raw_size) {
                                ret = VUMP4_ERR_INVALID_ARG;
                            } else {
                                vump4_memset(parser->ctx, buf, 0, (uint64_t)buf_size);
                                vump4_memcpy(parser->ctx, buf, (uint64_t)buf_size, raw_data, raw_size);
                            }
                        }
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x810015c2 */
int SceLibFflVuMp4_CC958054(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx, uint32_t buf_size, void *buf)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4EsdsInfo *esds;
    void *dsi_data;
    uint64_t dsi_size;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || buf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else if (seg->body.moov.trak_head == NULL) {
                ret = VUMP4_ERR_NOT_FOUND;
            } else {
                ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
                if (ret == VUMP4_OK) {
                    if (ent == NULL) {
                        ret = VUMP4_ERR_INTERNAL;
                    } else if (ent->kind != VUMP4_ENTRY_AUDIO_ESDS) {
                        ret = VUMP4_ERR_UNSUPPORTED;
                    } else {
                        esds = ent->u.audio.esds;
                        if (esds == NULL) {
                            ret = VUMP4_ERR_NOT_FOUND;
                        } else {
                            dsi_data = esds->dsi.data;
                            dsi_size = esds->dsi.size;
                            if (dsi_size == 0) {
                                ret = VUMP4_ERR_NOT_FOUND;
                            } else if ((uint64_t)buf_size < dsi_size) {
                                ret = VUMP4_ERR_INVALID_ARG;
                            } else {
                                vump4_memset(parser->ctx, buf, 0, (uint64_t)buf_size);
                                vump4_memcpy(parser->ctx, buf, (uint64_t)buf_size, dsi_data, dsi_size);
                            }
                        }
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x810016cc */
int SceLibFflVuMp4_C43076CA(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx,
                            uint32_t nalu_kind, uint32_t nalu_idx, uint32_t *out_size)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4NaluNode *list = NULL;
    VuMp4NaluNode *nalu = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || nalu_idx == 0 || out_size == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (nalu_kind != 1 && nalu_kind != 2 && nalu_kind != 3)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
    if (ret != VUMP4_OK)
        return ret;
    if (ent == NULL)
        return VUMP4_ERR_INTERNAL;
    if (ent->kind != VUMP4_ENTRY_VIDEO_AVC)
        return VUMP4_ERR_UNSUPPORTED;
    if (ent->u.video.avcc == NULL)
        return VUMP4_ERR_INTERNAL;

    if (nalu_kind == 1)
        list = ent->u.video.avcc->sps_head;
    else if (nalu_kind == 2)
        list = ent->u.video.avcc->pps_head;
    else if (nalu_kind == 3)
        list = ent->u.video.avcc->sps_ext_head;

    ret = vump4_get_nalu_nth(list, nalu_idx, &nalu);
    if (ret != VUMP4_OK)
        return ret;
    if (nalu == NULL)
        return VUMP4_ERR_INTERNAL;

    *out_size = (uint32_t)nalu->size;
    return VUMP4_OK;
}

/* 0x810017c8 */
int SceLibFflVuMp4_5528C765(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx,
                            uint32_t nalu_kind, uint32_t nalu_idx, uint32_t buf_size, void *buf)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4NaluNode *list = NULL;
    VuMp4NaluNode *nalu = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || nalu_idx == 0 || buf == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (nalu_kind != 1 && nalu_kind != 2 && nalu_kind != 3)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
    if (ret != VUMP4_OK)
        return ret;
    if (ent == NULL)
        return VUMP4_ERR_INTERNAL;
    if (ent->kind != VUMP4_ENTRY_VIDEO_AVC)
        return VUMP4_ERR_UNSUPPORTED;
    if (ent->u.video.avcc == NULL)
        return VUMP4_ERR_INTERNAL;

    if (nalu_kind == 1)
        list = ent->u.video.avcc->sps_head;
    else if (nalu_kind == 2)
        list = ent->u.video.avcc->pps_head;
    else if (nalu_kind == 3)
        list = ent->u.video.avcc->sps_ext_head;

    ret = vump4_get_nalu_nth(list, nalu_idx, &nalu);
    if (ret != VUMP4_OK)
        return ret;
    if (nalu == NULL)
        return VUMP4_ERR_INTERNAL;
    if (nalu->size == 0)
        return VUMP4_ERR_NOT_FOUND;
    if ((uint64_t)buf_size < nalu->size)
        return VUMP4_ERR_INVALID_ARG;

    vump4_memset(parser->ctx, buf, 0, (uint64_t)buf_size);
    vump4_memcpy(parser->ctx, buf, (uint64_t)buf_size, nalu->data, nalu->size);
    return VUMP4_OK;
}

/* 0x81001934 */
int SceLibFflVuMp4_E427F430(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx,
                            uint32_t sinf_idx, uint32_t *out_size)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4SinfNode *list = NULL;
    VuMp4SinfNode *sinf = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || sinf_idx == 0 || out_size == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
    if (ret != VUMP4_OK)
        return ret;
    if (ent == NULL)
        return VUMP4_ERR_INTERNAL;
    if (ent->kind != VUMP4_ENTRY_VIDEO_AVC && ent->kind != VUMP4_ENTRY_AUDIO_ESDS && ent->kind != VUMP4_ENTRY_SUBT)
        return VUMP4_ERR_UNSUPPORTED;

    if (ent->kind == VUMP4_ENTRY_VIDEO_AVC)
        list = ent->u.video.sinf_head;
    else if (ent->kind == VUMP4_ENTRY_AUDIO_ESDS)
        list = ent->u.audio.sinf_head;
    else if (ent->kind == VUMP4_ENTRY_SUBT)
        list = ent->u.subt.sinf_head;

    ret = vump4_get_sinf_nth(list, sinf_idx, &sinf);
    if (ret != VUMP4_OK)
        return ret;
    if (sinf == NULL)
        return VUMP4_ERR_INTERNAL;

    *out_size = (uint32_t)sinf->raw_payload.size;
    return VUMP4_OK;
}

/* 0x81001a04 */
int SceLibFflVuMp4_1C9A416C(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx,
                            uint32_t sinf_idx, uint32_t buf_size, void *buf)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4SinfNode *list = NULL;
    VuMp4SinfNode *sinf = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || sinf_idx == 0 || buf == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
    if (ret != VUMP4_OK)
        return ret;
    if (ent == NULL)
        return VUMP4_ERR_INTERNAL;
    if (ent->kind != VUMP4_ENTRY_VIDEO_AVC && ent->kind != VUMP4_ENTRY_AUDIO_ESDS && ent->kind != VUMP4_ENTRY_SUBT)
        return VUMP4_ERR_UNSUPPORTED;

    if (ent->kind == VUMP4_ENTRY_VIDEO_AVC)
        list = ent->u.video.sinf_head;
    else if (ent->kind == VUMP4_ENTRY_AUDIO_ESDS)
        list = ent->u.audio.sinf_head;
    else if (ent->kind == VUMP4_ENTRY_SUBT)
        list = ent->u.subt.sinf_head;

    ret = vump4_get_sinf_nth(list, sinf_idx, &sinf);
    if (ret != VUMP4_OK)
        return ret;
    if (sinf == NULL)
        return VUMP4_ERR_INTERNAL;
    if (sinf->raw_payload.size == 0)
        return VUMP4_ERR_NOT_FOUND;
    if ((uint64_t)buf_size < sinf->raw_payload.size)
        return VUMP4_ERR_INVALID_ARG;

    vump4_memset(parser->ctx, buf, 0, (uint64_t)buf_size);
    vump4_memcpy(parser->ctx, buf, (uint64_t)buf_size, sinf->raw_payload.data, sinf->raw_payload.size);
    return VUMP4_OK;
}

/* 0x81001b50 */
int SceLibFflVuMp4_C4DEA34A(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx,
                            uint32_t sinf_idx, VuMp4SinfOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4SinfNode *list = NULL;
    VuMp4SinfNode *sinf = NULL;
    VuMp4SinfOut info;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || sinf_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_NOT_FOUND;

    ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
    if (ret != VUMP4_OK)
        return ret;
    if (ent == NULL)
        return VUMP4_ERR_INTERNAL;
    if (ent->kind != VUMP4_ENTRY_VIDEO_AVC && ent->kind != VUMP4_ENTRY_AUDIO_ESDS && ent->kind != VUMP4_ENTRY_SUBT)
        return VUMP4_ERR_UNSUPPORTED;

    if (ent->kind == VUMP4_ENTRY_VIDEO_AVC)
        list = ent->u.video.sinf_head;
    else if (ent->kind == VUMP4_ENTRY_AUDIO_ESDS)
        list = ent->u.audio.sinf_head;
    else if (ent->kind == VUMP4_ENTRY_SUBT)
        list = ent->u.subt.sinf_head;

    ret = vump4_get_sinf_nth(list, sinf_idx, &sinf);
    if (ret != VUMP4_OK)
        return ret;
    if (sinf == NULL)
        return VUMP4_ERR_INTERNAL;

    vump4_memset(parser->ctx, &info, 0, sizeof(info));
    if (sinf->frma != NULL) {
        info.frma = *sinf->frma;
        info.flags |= 1;
    }
    if (sinf->tenc != NULL) {
        info.tenc_is_encrypted = sinf->tenc->is_encrypted;
        info.tenc_iv_size = sinf->tenc->iv_size;
        vump4_memcpy(parser->ctx, info.tenc_kid, 16, sinf->tenc->kid, 16);
        info.flags |= 2;
    }
    info.box_offset = sinf->box_range.offset;
    info.box_size = sinf->box_range.size;
    vump4_memcpy(parser->ctx, out, sizeof(info), &info, sizeof(info));
    return VUMP4_OK;
}

/* 0x81001cac */
int SceLibFflVuMp4_E239B748(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx, uint32_t buf_size, void *buf)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4RinfInfo *rinf;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || buf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else if (seg->body.moov.trak_head == NULL) {
                ret = VUMP4_ERR_NOT_FOUND;
            } else {
                ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
                if (ret == VUMP4_OK) {
                    if (ent == NULL) {
                        ret = VUMP4_ERR_INTERNAL;
                    } else if (ent->kind != VUMP4_ENTRY_VIDEO_AVC) {
                        ret = VUMP4_ERR_UNSUPPORTED;
                    } else {
                        rinf = ent->u.video.rinf;
                        if (rinf->raw_size == 0) {
                            ret = VUMP4_ERR_NOT_FOUND;
                        } else if ((uint64_t)buf_size < rinf->raw_size) {
                            ret = VUMP4_ERR_INVALID_ARG;
                        } else {
                            vump4_memset(parser->ctx, buf, 0, (uint64_t)buf_size);
                            vump4_memcpy(parser->ctx, buf, (uint64_t)buf_size, rinf->raw_data, rinf->raw_size);
                        }
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x81001dba */
int SceLibFflVuMp4_621E3874(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx, VuMp4RinfOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4RinfInfo *rinf;
    VuMp4RinfOut info;
    int ret;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else if (seg->body.moov.trak_head == NULL) {
                ret = VUMP4_ERR_NOT_FOUND;
            } else {
                ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
                if (ret == VUMP4_OK) {
                    if (ent == NULL) {
                        ret = VUMP4_ERR_INTERNAL;
                    } else if (ent->kind != VUMP4_ENTRY_VIDEO_AVC) {
                        ret = VUMP4_ERR_UNSUPPORTED;
                    } else {
                        rinf = ent->u.video.rinf;
                        if (rinf == NULL) {
                            ret = VUMP4_ERR_NOT_FOUND;
                        } else {
                            vump4_memset(parser->ctx, &info, 0, sizeof(info));
                            if (rinf->frma != NULL) {
                                info.frma = *rinf->frma;
                                info.flags |= 1;
                            }
                            if (rinf->stvi != NULL) {
                                info.stvi_single_view_allowed = rinf->stvi->single_view_allowed;
                                info.stvi_stereo_scheme = rinf->stvi->stereo_scheme;
                                info.stvi_ext_size = (uint32_t)rinf->stvi->ext_size;
                                info.flags |= 2;
                            }
                            vump4_memcpy(parser->ctx, out, sizeof(info), &info, sizeof(info));
                        }
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x81001ea6 */
int SceLibFflVuMp4_53B969F1(VuMp4Parser *parser, uint32_t init_id, uint32_t stsd_idx, uint32_t buf_size, void *buf)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SampleEntry *ent = NULL;
    VuMp4RinfInfo *rinf;
    VuMp4StviInfo *stvi;
    int ret = VUMP4_OK;

    if (parser == NULL || init_id == 0 || stsd_idx == 0 || buf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else if (seg->body.moov.trak_head == NULL) {
                ret = VUMP4_ERR_NOT_FOUND;
            } else {
                ret = vump4_get_stsd_nth(seg->body.moov.trak_head->stsd_head, stsd_idx, &ent);
                if (ret == VUMP4_OK) {
                    if (ent == NULL) {
                        ret = VUMP4_ERR_INTERNAL;
                    } else if (ent->kind != VUMP4_ENTRY_VIDEO_AVC) {
                        ret = VUMP4_ERR_UNSUPPORTED;
                    } else {
                        rinf = ent->u.video.rinf;
                        if (rinf == NULL) {
                            ret = VUMP4_ERR_NOT_FOUND;
                        } else {
                            stvi = rinf->stvi;
                            if (stvi == NULL || stvi->ext_size == 0) {
                                ret = VUMP4_ERR_NOT_FOUND;
                            } else if ((uint64_t)buf_size < stvi->ext_size) {
                                ret = VUMP4_ERR_INVALID_ARG;
                            } else {
                                vump4_memset(parser->ctx, buf, 0, (uint64_t)buf_size);
                                vump4_memcpy(parser->ctx, buf, (uint64_t)buf_size, stvi->ext_data, stvi->ext_size);
                            }
                        }
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x81001fd0 */
int SceLibFflVuMp4_2D1E938F(VuMp4Parser *parser, uint32_t init_id, uint32_t leva_idx, VuMp4LevaOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4LevaLevel *lvl = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || leva_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    ret = vump4_get_leva_nth(seg->body.moov.leva_head, leva_idx, &lvl);
    if (ret != VUMP4_OK)
        return ret;
    if (lvl == NULL)
        return VUMP4_ERR_INTERNAL;

    vump4_memset(parser->ctx, out, 0, sizeof(VuMp4LevaOut));
    out->track_id = lvl->track_id;
    out->padding_flag = lvl->padding_flag;
    out->assignment_type = lvl->assignment_type;
    out->grouping_type = lvl->grouping_type;
    out->grouping_type_param = lvl->grouping_type_param;
    out->sub_track_id = lvl->sub_track_id;
    return VUMP4_OK;
}

/* 0x81002074 */
int SceLibFflVuMp4_09CDCB0A(VuMp4Parser *parser, uint32_t init_id, uint32_t pssh_idx, VuMp4PsshOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4PsshNode *pssh = NULL;
    int ret;

    if (parser == NULL || init_id == 0 || pssh_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    ret = vump4_get_pssh_nth(seg->body.moov.pssh_head, pssh_idx, &pssh);
    if (ret != VUMP4_OK)
        return ret;
    if (pssh == NULL)
        return VUMP4_ERR_INTERNAL;

    vump4_memset(parser->ctx, out, 0, sizeof(VuMp4PsshOut));
    vump4_memcpy(parser->ctx, out->system_id, 16, pssh->system_id, 16);
    out->data_offset = pssh->data_range.offset;
    out->data_size = pssh->data_range.size;
    out->box_offset = pssh->box_range.offset;
    out->box_size = pssh->box_range.size;
    return VUMP4_OK;
}

/* 0x81002136 */
int SceLibFflVuMp4_C8DE25E9(VuMp4Parser *parser, VuMp4BoxList *list)
{
    if (parser != NULL)
        vump4_free_box_list(parser->ctx, list);
    return VUMP4_OK;
}

/* 0x81002144 */
int SceLibFflVuMp4_76DBE453(VuMp4Parser *parser, void *io, uint64_t offset, uint64_t size, VuMp4BoxList **out_list)
{
    VuMp4BoxList *list = NULL;
    int ret;

    if (parser == NULL || io == NULL || size < 8 || out_list == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        list = (VuMp4BoxList *)vump4_pool_alloc(parser->ctx, 1, sizeof(VuMp4BoxList));
        if (list == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
        } else {
            ret = vump4_scan_boxes(parser->ctx, io, offset, size, list);
            if (ret == VUMP4_OK) {
                *out_list = list;
                list = NULL;
            }
        }
    }

    if (parser != NULL)
        vump4_free_box_list(parser->ctx, list);
    return ret;
}

/* 0x810021e8 */
int SceLibFflVuMp4_919C4934(VuMp4Parser *parser, VuMp4BoxList *list, uint32_t *out_count)
{
    uint32_t cnt = 0;
    int ret;

    if (parser == NULL || list == NULL || out_count == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_count_box_list(list->head, &cnt);
    if (ret == VUMP4_OK)
        *out_count = cnt;
    return ret;
}

/* 0x81002232 */
int SceLibFflVuMp4_E79C8D7B(VuMp4Parser *parser, VuMp4BoxList *list, uint32_t box_idx, VuMp4BoxHeader *out)
{
    VuMp4BoxListNode *node = NULL;
    int ret;

    if (parser == NULL || list == NULL || box_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_get_box_list_nth(list->head, box_idx, &node);
    if (ret != VUMP4_OK)
        return ret;
    if (node == NULL)
        return VUMP4_ERR_INTERNAL;

    vump4_memset(parser->ctx, out, 0, sizeof(VuMp4BoxHeader));
    out->type = node->type;
    out->box_offset = node->box_range.offset;
    out->box_size = node->box_range.size;
    out->payload_offset = node->payload_range.offset;
    out->payload_size = node->payload_range.size;
    return VUMP4_OK;
}

/* 0x810022c2 */
int SceLibFflVuMp4_C2067EA9(VuMp4Parser *parser, void *io, uint64_t offset, uint64_t size,
                            uint32_t init_id, uint32_t *out_media_id)
{
    VuMp4InitSeg *init_seg = NULL;
    VuMp4MediaSeg *mseg = NULL;
    int ret;

    if (parser == NULL || io == NULL || size < 8 || init_id == 0 || out_media_id == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    ret = vump4_find_init_seg(parser->init_head, init_id, &init_seg);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (init_seg == NULL) {
        ret = VUMP4_ERR_NOT_FOUND;
        goto cleanup;
    }

    if (init_seg->body.moov.payload_range.offset == 0 ||
        init_seg->body.moov.trak_head == NULL ||
        init_seg->body.moov.trak_head->tkhd_range.offset == 0 ||
        init_seg->body.moov.trex_head == NULL ||
        init_seg->body.moov.trak_head->hdlr_range.offset == 0) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    {
        uint32_t track_id = init_seg->body.moov.trak_head->track_id;
        uint32_t handler_type = init_seg->body.moov.trak_head->handler_type;
        uint32_t new_id = parser->next_media_id + 1;

        mseg = (VuMp4MediaSeg *)vump4_pool_alloc(parser->ctx, 1, sizeof(VuMp4MediaSeg));
        if (mseg == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto cleanup;
        }

        ret = vump4_parse_media_seg(parser->ctx, io, offset, size, track_id, init_id,
                                    init_seg->body.moov.trex_head, mseg);
        if (ret == VUMP4_OK) {
            mseg->io_handle = io;
            mseg->track_id = track_id;
            mseg->handler_type = handler_type;
            mseg->id = new_id;
            mseg->next = NULL;

            if (parser->media_head != NULL) {
                parser->media_tail->next = mseg;
                parser->media_tail = parser->media_tail->next;
            } else {
                parser->media_head = mseg;
                parser->media_tail = mseg;
            }
            mseg = NULL;
            *out_media_id = new_id;
            if (parser->next_media_id < new_id)
                parser->next_media_id = new_id;
        }
    }

cleanup:
    if (parser != NULL)
        vump4_free_media_seg_list(parser->ctx, mseg);
    return ret;
}

/* 0x81002450 */
int SceLibFflVuMp4_C1C622EC(VuMp4Parser *parser, uint32_t media_id)
{
    if (parser == NULL || media_id == 0)
        return VUMP4_ERR_INVALID_ARG;
    return vump4_remove_media_seg(parser, media_id);
}

/* 0x81002464 */
int SceLibFflVuMp4_8A7EE21B(VuMp4Parser *parser, uint32_t media_id, VuMp4MediaSegInfo *out)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4MediaSegInfo info;
    int ret;

    if (parser == NULL || media_id == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    vump4_memset(parser->ctx, &info, 0, sizeof(info));

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    if (seg->styp_range.offset != 0) {
        info.styp_major_brand = seg->major_brand;
        info.styp_minor_version = seg->minor_version;
        info.styp_compat_count = (uint32_t)(seg->compat_brands_size >> 2);
        info.flags |= 1;
    }

    if (seg->sidx_head != NULL) {
        ret = vump4_count_sidx(seg->sidx_head, &info.sidx_count);
        if (ret != VUMP4_OK)
            return ret;
        info.flags |= 2;
    }

    if (seg->ssix_head != NULL) {
        ret = vump4_count_ssix(seg->ssix_head, &info.ssix_count);
        if (ret != VUMP4_OK)
            return ret;
        info.flags |= 4;
    }

    if (seg->moof_head != NULL && seg->moof_head->traf != NULL && seg->moof_head->traf->tfdt != NULL) {
        info.first_moof_tfdt = seg->moof_head->traf->tfdt->base_media_decode_time;
        info.flags |= 8;
    }

    *out = info;
    return VUMP4_OK;
}

/* 0x8100257a */
int SceLibFflVuMp4_36F6C278(VuMp4Parser *parser, uint32_t media_id, uint32_t brand_idx, uint32_t *out_brand)
{
    VuMp4MediaSeg *seg = NULL;
    int ret;

    if (parser == NULL || media_id == 0 || brand_idx == 0 || out_brand == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else if (seg->styp_range.offset == 0) {
                ret = VUMP4_ERR_NOT_FOUND;
            } else {
                const uint8_t *brands = (const uint8_t *)seg->compat_brands;
                uint64_t brands_size = seg->compat_brands_size;
                if (brands == NULL || (brands_size >> 2) < (uint64_t)brand_idx) {
                    ret = VUMP4_ERR_NOT_FOUND;
                } else {
                    *out_brand = vump4_be32(brands + brand_idx * 4 - 4);
                }
            }
        }
    }
    return ret;
}

/* 0x81002640 */
int SceLibFflVuMp4_BDE7E438(VuMp4Parser *parser, uint32_t media_id, uint32_t sidx_idx, VuMp4SidxOut *out)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SidxNode *sidx = NULL;
    VuMp4SsixNode *ssix = NULL;
    uint32_t has_ssix = 0;
    uint32_t ssix_index = 0;
    int ret;

    if (parser == NULL || media_id == 0 || sidx_idx == 0 || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else {
                ret = vump4_get_sidx_nth(seg->sidx_head, sidx_idx, &sidx);
                if (ret == VUMP4_OK) {
                    if (sidx == NULL) {
                        ret = VUMP4_ERR_INTERNAL;
                    } else {
                        ret = vump4_find_ssix_by_sidx(seg->ssix_head, sidx_idx, &ssix);
                        if (ret == VUMP4_OK) {
                            if (ssix == NULL) {
                                ret = VUMP4_ERR_INTERNAL;
                            } else {
                                has_ssix = 1;
                                ssix_index = ssix->ssix_index;
                            }
                        } else if (ret == VUMP4_ERR_NOT_FOUND) {
                            ret = VUMP4_OK;
                        }
                        if (ret == VUMP4_OK) {
                            out->box_offset = sidx->box_range.offset;
                            out->box_size = sidx->box_range.size;
                            out->reference_id = sidx->reference_id;
                            out->timescale = sidx->timescale;
                            out->earliest_presentation_time = sidx->earliest_presentation_time;
                            out->first_offset = sidx->first_offset;
                            out->reference_count = sidx->reference_count;
                            out->has_ssix = has_ssix;
                            out->ssix_index = ssix_index;
                        }
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x81002716 */
int SceLibFflVuMp4_8E4BE7AD(VuMp4Parser *parser, uint32_t media_id, uint32_t sidx_idx,
                            uint32_t ref_idx, VuMp4SidxRefOut *out)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SidxNode *sidx = NULL;
    int ret;

    if (parser == NULL || media_id == 0 || sidx_idx == 0 || ref_idx == 0 || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else {
                ret = vump4_get_sidx_nth(seg->sidx_head, sidx_idx, &sidx);
                if (ret == VUMP4_OK) {
                    if (sidx == NULL) {
                        ret = VUMP4_ERR_INTERNAL;
                    } else if (sidx->reference_count < ref_idx) {
                        ret = VUMP4_ERR_NOT_FOUND;
                    } else {
                        VuMp4SidxRef *ref = &sidx->references[ref_idx - 1];
                        out->reference_type = (uint8_t)((ref->type_and_size >> 31) & 1);
                        out->referenced_size = ref->type_and_size & 0x7FFFFFFF;
                        out->subsegment_duration = ref->subsegment_duration;
                        out->starts_with_sap = (uint8_t)((ref->sap_word >> 31) & 1);
                        out->sap_type = (uint8_t)((ref->sap_word >> 28) & 7);
                        out->sap_delta_time = ref->sap_word & 0x0FFFFFFF;
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x810027c4 */
int SceLibFflVuMp4_4EC38681(VuMp4Parser *parser, uint32_t media_id, uint32_t ssix_idx, uint32_t *out_count)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SsixNode *ssix = NULL;
    int ret;

    if (parser == NULL || media_id == 0 || ssix_idx == 0 || out_count == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    ret = vump4_get_ssix_nth(seg->ssix_head, ssix_idx, &ssix);
    if (ret != VUMP4_OK)
        return ret;
    if (ssix == NULL)
        return VUMP4_ERR_INTERNAL;

    *out_count = ssix->subsegment_count;
    return VUMP4_OK;
}

/* 0x81002834 */
int SceLibFflVuMp4_EF58C610(VuMp4Parser *parser, uint32_t media_id, uint32_t ssix_idx,
                            uint32_t subseg_idx, uint32_t *out_range_count)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SsixNode *ssix = NULL;
    int ret;

    if (parser == NULL || media_id == 0 || ssix_idx == 0 || subseg_idx == 0 || out_range_count == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    ret = vump4_get_ssix_nth(seg->ssix_head, ssix_idx, &ssix);
    if (ret != VUMP4_OK)
        return ret;
    if (ssix == NULL)
        return VUMP4_ERR_INTERNAL;
    if (subseg_idx > ssix->subsegment_count)
        return VUMP4_ERR_NOT_FOUND;

    *out_range_count = ssix->subsegments[subseg_idx - 1].range_count;
    return VUMP4_OK;
}

/* 0x810028bc */
int SceLibFflVuMp4_84E1EA8F(VuMp4Parser *parser, uint32_t media_id, uint32_t ssix_idx,
                            uint32_t subseg_idx, uint32_t range_idx, VuMp4SsixRangeOut *out)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SsixNode *ssix = NULL;
    int ret;

    if (parser == NULL || media_id == 0 || ssix_idx == 0 || subseg_idx == 0 || range_idx == 0 || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else {
                ret = vump4_get_ssix_nth(seg->ssix_head, ssix_idx, &ssix);
                if (ret == VUMP4_OK) {
                    if (ssix == NULL) {
                        ret = VUMP4_ERR_INTERNAL;
                    } else if (ssix->subsegment_count < subseg_idx) {
                        ret = VUMP4_ERR_NOT_FOUND;
                    } else if (ssix->subsegments[subseg_idx - 1].range_count < range_idx) {
                        ret = VUMP4_ERR_NOT_FOUND;
                    } else {
                        out->level = (uint8_t)((ssix->subsegments[subseg_idx - 1].ranges[range_idx - 1] >> 24) & 0xFF);
                        out->range_size = ssix->subsegments[subseg_idx - 1].ranges[range_idx - 1] & 0xFFFFFF;
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x81002974 */
int SceLibFflVuMp4_BB5BDFF8(VuMp4Parser *parser, uint32_t media_id, uint64_t target_time,
                            int inclusive, int calc_remaining, uint64_t *out_dts, VuMp4SampleOut *out_sample)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SampleOut tmp;
    uint64_t dts = 0;
    int ret;

    if (parser == NULL || media_id == 0 || out_dts == NULL || out_sample == NULL)
        return VUMP4_ERR_INVALID_ARG;

    vump4_memset(parser->ctx, &tmp, 0, sizeof(tmp));

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    ret = vump4_find_sample_by_time(parser->ctx, seg, target_time, inclusive, calc_remaining, &dts, &tmp);
    if (ret == VUMP4_OK) {
        *out_dts = dts;
        *out_sample = tmp;
    }
    return ret;
}

/* 0x81002aa0 */
int SceLibFflVuMp4_E722201B(VuMp4Parser *parser, uint32_t media_id, uint64_t target_time,
                            int inclusive, int forward, uint64_t *out_dts)
{
    VuMp4MediaSeg *seg = NULL;
    uint64_t dts = 0;
    int ret;

    if (parser == NULL || media_id == 0 || out_dts == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    ret = vump4_find_sync_sample_time(parser->ctx, seg, target_time, inclusive, forward, &dts);
    if (ret == VUMP4_OK)
        *out_dts = dts;
    return ret;
}

/* 0x81002b38 */
int SceLibFflVuMp4_482CF4B6(VuMp4Parser *parser, uint32_t init_id, uint32_t sbgp_idx, VuMp4SbgpOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SbgpOut tmp;
    int ret;

    if (parser == NULL || init_id == 0 || sbgp_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.payload_range.offset == 0 || seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_FORMAT;

    vump4_memset(parser->ctx, &tmp, 0, sizeof(tmp));
    ret = vump4_get_sbgp_header(parser->ctx, seg->body.moov.trak_head->sbgp_head, sbgp_idx, &tmp);
    if (ret == VUMP4_OK)
        *out = tmp;
    return ret;
}

/* 0x81002bec */
int SceLibFflVuMp4_6E3B3CB7(VuMp4Parser *parser, uint32_t init_id, uint32_t sgpd_idx, uint32_t *out_pair)
{
    VuMp4InitSeg *seg = NULL;
    uint32_t tmp[2];
    int ret;

    if (parser == NULL || init_id == 0 || sgpd_idx == 0 || out_pair == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.payload_range.offset == 0 || seg->body.moov.trak_head == NULL)
        return VUMP4_ERR_FORMAT;

    vump4_memset(parser->ctx, tmp, 0, sizeof(tmp));
    ret = vump4_get_sgpd_info(parser->ctx, seg->body.moov.trak_head->sgpd_head, sgpd_idx, tmp);
    if (ret == VUMP4_OK) {
        out_pair[0] = tmp[0];
        out_pair[1] = tmp[1];
    }
    return ret;
}

/* 0x81002c98 */
int SceLibFflVuMp4_55949A9C(VuMp4Parser *parser, uint32_t init_id, uint32_t sgpd_idx,
                            uint32_t entry_idx, VuMp4SgpdEntryOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SgpdEntryOut tmp;
    int ret;

    if (parser == NULL || init_id == 0 || sgpd_idx == 0 || entry_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.payload_range.offset == 0 ||
        seg->body.moov.trak_head == NULL ||
        seg->body.moov.trak_head->hdlr_range.offset == 0)
        return VUMP4_ERR_FORMAT;
    if (seg->body.moov.trak_head->handler_type != FOURCC_VIDE)
        return VUMP4_ERR_UNSUPPORTED;

    vump4_memset(parser->ctx, &tmp, 0, sizeof(tmp));
    ret = vump4_get_sgpd_entry_vide(parser->ctx, seg->body.moov.trak_head->sgpd_head, sgpd_idx, entry_idx, &tmp);
    if (ret == VUMP4_OK)
        *out = tmp;
    return ret;
}

/* 0x81002da4 */
int SceLibFflVuMp4_0640386D(VuMp4Parser *parser, uint32_t init_id, uint32_t sgpd_idx,
                            uint32_t entry_idx, VuMp4SgpdEntryOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SgpdEntryOut tmp;
    int ret;

    if (parser == NULL || init_id == 0 || sgpd_idx == 0 || entry_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.payload_range.offset == 0 ||
        seg->body.moov.trak_head == NULL ||
        seg->body.moov.trak_head->hdlr_range.offset == 0)
        return VUMP4_ERR_FORMAT;
    if (seg->body.moov.trak_head->handler_type != FOURCC_SOUN)
        return VUMP4_ERR_UNSUPPORTED;

    vump4_memset(parser->ctx, &tmp, 0, sizeof(tmp));
    ret = vump4_get_sgpd_entry_soun(parser->ctx, seg->body.moov.trak_head->sgpd_head, sgpd_idx, entry_idx, &tmp);
    if (ret == VUMP4_OK)
        *out = tmp;
    return ret;
}

/* 0x81002eb0 */
int SceLibFflVuMp4_275245E1(VuMp4Parser *parser, uint32_t init_id, uint32_t sgpd_idx,
                            uint32_t entry_idx, VuMp4SgpdEntryOut *out)
{
    VuMp4InitSeg *seg = NULL;
    VuMp4SgpdEntryOut tmp;
    int ret;

    if (parser == NULL || init_id == 0 || sgpd_idx == 0 || entry_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_init_seg(parser->init_head, init_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->body.moov.payload_range.offset == 0 ||
        seg->body.moov.trak_head == NULL ||
        seg->body.moov.trak_head->hdlr_range.offset == 0)
        return VUMP4_ERR_FORMAT;
    if (seg->body.moov.trak_head->handler_type != FOURCC_SUBT)
        return VUMP4_ERR_UNSUPPORTED;

    vump4_memset(parser->ctx, &tmp, 0, sizeof(tmp));
    ret = vump4_get_sgpd_entry_subt(parser->ctx, seg->body.moov.trak_head->sgpd_head, sgpd_idx, entry_idx, &tmp);
    if (ret == VUMP4_OK)
        *out = tmp;
    return ret;
}

/* 0x81002fbc */
int SceLibFflVuMp4_02624B55(VuMp4Parser *parser, uint32_t media_id, uint32_t *out_count)
{
    VuMp4MediaSeg *seg = NULL;
    uint32_t cnt = 0;
    int ret;

    if (parser == NULL || media_id == 0 || out_count == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->cur_moof == NULL || seg->cur_moof->traf == NULL)
        return VUMP4_ERR_UNSUPPORTED;

    ret = vump4_count_sbgp(seg->cur_moof->traf->sbgp_head, &cnt);
    if (ret == VUMP4_OK)
        *out_count = cnt;
    return ret;
}

/* 0x81003028 */
int SceLibFflVuMp4_600B4D3C(VuMp4Parser *parser, uint32_t media_id, uint32_t sbgp_idx, VuMp4SbgpOut *out)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SbgpOut tmp;
    VuMp4TrunNode *trun;
    int ret;

    if (parser == NULL || media_id == 0 || sbgp_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    ret = vump4_check_cur_sample_state(seg);
    if (ret != VUMP4_OK)
        return ret;

    vump4_memset(parser->ctx, &tmp, 0, sizeof(tmp));
    trun = seg->cur_moof->traf->cur_trun;
    ret = vump4_get_sbgp_entry_for_sample(parser->ctx, seg->cur_moof->traf->sbgp_head, sbgp_idx,
                                          trun->cur_sample_idx - trun->start_sample_idx + 1, &tmp);
    if (ret == VUMP4_OK)
        *out = tmp;
    return ret;
}

/* 0x810030d0 */
int SceLibFflVuMp4_436386BA(VuMp4Parser *parser, uint32_t media_id, uint32_t *out_count)
{
    VuMp4MediaSeg *seg = NULL;
    uint32_t cnt = 0;
    int ret;

    if (parser == NULL || media_id == 0 || out_count == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->cur_moof == NULL || seg->cur_moof->traf == NULL)
        return VUMP4_ERR_UNSUPPORTED;

    ret = vump4_count_sgpd(seg->cur_moof->traf->sgpd_head, &cnt);
    if (ret == VUMP4_OK)
        *out_count = cnt;
    return ret;
}

/* 0x8100313c */
int SceLibFflVuMp4_FAC2B158(VuMp4Parser *parser, uint32_t media_id, uint32_t sgpd_idx, uint32_t *out_pair)
{
    VuMp4MediaSeg *seg = NULL;
    uint32_t tmp[2];
    int ret;

    if (parser == NULL || media_id == 0 || sgpd_idx == 0 || out_pair == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->cur_moof == NULL || seg->cur_moof->traf == NULL)
        return VUMP4_ERR_UNSUPPORTED;

    vump4_memset(parser->ctx, tmp, 0, sizeof(tmp));
    ret = vump4_get_sgpd_info(parser->ctx, seg->cur_moof->traf->sgpd_head, sgpd_idx, tmp);
    if (ret == VUMP4_OK) {
        out_pair[0] = tmp[0];
        out_pair[1] = tmp[1];
    }
    return ret;
}

/* 0x810031d6 */
int SceLibFflVuMp4_036E794E(VuMp4Parser *parser, uint32_t media_id, uint32_t sgpd_idx,
                            uint32_t entry_idx, VuMp4SgpdEntryOut *out)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SgpdEntryOut tmp;
    int ret;

    if (parser == NULL || media_id == 0 || sgpd_idx == 0 || entry_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->cur_moof == NULL || seg->cur_moof->traf == NULL)
        return VUMP4_ERR_UNSUPPORTED;
    if (seg->handler_type != FOURCC_VIDE)
        return VUMP4_ERR_UNSUPPORTED;

    vump4_memset(parser->ctx, &tmp, 0, sizeof(tmp));
    ret = vump4_get_sgpd_entry_vide(parser->ctx, seg->cur_moof->traf->sgpd_head, sgpd_idx, entry_idx, &tmp);
    if (ret == VUMP4_OK)
        *out = tmp;
    return ret;
}

/* 0x810032ae */
int SceLibFflVuMp4_34920790(VuMp4Parser *parser, uint32_t media_id, uint32_t sgpd_idx,
                            uint32_t entry_idx, VuMp4SgpdEntryOut *out)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SgpdEntryOut tmp;
    int ret;

    if (parser == NULL || media_id == 0 || sgpd_idx == 0 || entry_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->cur_moof == NULL || seg->cur_moof->traf == NULL)
        return VUMP4_ERR_UNSUPPORTED;
    if (seg->handler_type != FOURCC_SOUN)
        return VUMP4_ERR_UNSUPPORTED;

    vump4_memset(parser->ctx, &tmp, 0, sizeof(tmp));
    ret = vump4_get_sgpd_entry_soun(parser->ctx, seg->cur_moof->traf->sgpd_head, sgpd_idx, entry_idx, &tmp);
    if (ret == VUMP4_OK)
        *out = tmp;
    return ret;
}

/* 0x81003386 */
int SceLibFflVuMp4_988706C8(VuMp4Parser *parser, uint32_t media_id, uint32_t sgpd_idx,
                            uint32_t entry_idx, VuMp4SgpdEntryOut *out)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SgpdEntryOut tmp;
    int ret;

    if (parser == NULL || media_id == 0 || sgpd_idx == 0 || entry_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;
    if (seg->cur_moof == NULL || seg->cur_moof->traf == NULL)
        return VUMP4_ERR_UNSUPPORTED;
    if (seg->handler_type != FOURCC_SUBT)
        return VUMP4_ERR_UNSUPPORTED;

    vump4_memset(parser->ctx, &tmp, 0, sizeof(tmp));
    ret = vump4_get_sgpd_entry_subt(parser->ctx, seg->cur_moof->traf->sgpd_head, sgpd_idx, entry_idx, &tmp);
    if (ret == VUMP4_OK)
        *out = tmp;
    return ret;
}

/* 0x8100345e */
int SceLibFflVuMp4_298165CD(VuMp4Parser *parser, uint32_t media_id, uint32_t *out_count)
{
    VuMp4MediaSeg *seg = NULL;
    uint32_t cnt;
    int ret;

    if (parser == NULL || media_id == 0 || out_count == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
        if (ret == VUMP4_OK) {
            if (seg == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else {
                ret = vump4_check_cur_sample_state(seg);
                if (ret == VUMP4_OK) {
                    vump4_memset(parser->ctx, &cnt, 0, sizeof(cnt));
                    ret = vump4_get_subs_entry_count(parser->ctx, seg->cur_moof->traf->subs, &cnt);
                    if (ret == VUMP4_OK)
                        *out_count = cnt;
                }
            }
        }
    }
    return ret;
}

/* 0x810034e2 */
int SceLibFflVuMp4_E3710497(VuMp4Parser *parser, uint32_t media_id, uint32_t entry_idx, uint32_t *out_pair)
{
    VuMp4MediaSeg *seg = NULL;
    uint32_t tmp[2];
    int ret;

    if (parser == NULL || media_id == 0 || entry_idx == 0 || out_pair == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    ret = vump4_check_cur_sample_state(seg);
    if (ret != VUMP4_OK)
        return ret;

    vump4_memset(parser->ctx, tmp, 0, sizeof(tmp));
    ret = vump4_get_subs_entry_info(parser->ctx, seg->cur_moof->traf->subs, entry_idx, tmp);
    if (ret == VUMP4_OK) {
        out_pair[0] = tmp[0];
        out_pair[1] = tmp[1];
    }
    return ret;
}

/* 0x81003578 */
int SceLibFflVuMp4_845E0AAD(VuMp4Parser *parser, uint32_t media_id, uint32_t entry_idx,
                            uint32_t sub_idx, VuMp4SubsampleOut *out)
{
    VuMp4MediaSeg *seg = NULL;
    VuMp4SubsampleOut tmp;
    int ret;

    if (parser == NULL || media_id == 0 || entry_idx == 0 || sub_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_find_media_seg(parser->media_head, media_id, &seg);
    if (ret != VUMP4_OK)
        return ret;
    if (seg == NULL)
        return VUMP4_ERR_INTERNAL;

    ret = vump4_check_cur_sample_state(seg);
    if (ret != VUMP4_OK)
        return ret;

    vump4_memset(parser->ctx, &tmp, 0, sizeof(tmp));
    ret = vump4_get_subs_subsample_info(parser->ctx, seg->cur_moof->traf->subs, entry_idx, (uint16_t)sub_idx, &tmp);
    if (ret == VUMP4_OK) {
        out->subsample_size = tmp.subsample_size;
        out->subsample_priority = tmp.subsample_priority;
        out->discardable = tmp.discardable;
    }
    return ret;
}
