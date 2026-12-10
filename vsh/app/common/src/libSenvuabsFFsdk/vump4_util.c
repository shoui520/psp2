#include "vump4_internal.h"

#ifndef VUMP4_FF4_SESSION
/* =========================================================================
 * 128-bit unsigned arithmetic
 * ========================================================================= */

int vump4_u64_mul_128(uint64_t a, uint64_t b, uint64_t *out_hi, uint64_t *out_lo)
{
    uint32_t a_lo = (uint32_t)a;
    uint32_t a_hi = (uint32_t)(a >> 32);
    uint32_t b_lo = (uint32_t)b;
    uint32_t b_hi = (uint32_t)(b >> 32);
    uint64_t lo, hi;

    if (!out_hi || !out_lo)
        return VUMP4_ERR_INVALID_ARG;

    lo = (uint64_t)a_lo * (uint64_t)b_lo;
    hi = 0;
    if ((a_hi | b_hi) != 0) {
        uint64_t mid1 = (uint64_t)a_hi * (uint64_t)b_lo;
        uint64_t mid2 = (uint64_t)a_lo * (uint64_t)b_hi;
        uint64_t mid = (uint64_t)(uint32_t)mid1 + (uint64_t)(uint32_t)mid2 + (lo >> 32);
        hi = (uint64_t)a_hi * (uint64_t)b_hi + (mid1 >> 32) + (mid2 >> 32) + (mid >> 32);
        lo = (mid << 32) + (uint32_t)lo;
    }
    *out_hi = hi;
    *out_lo = lo;
    return VUMP4_OK;
}

int vump4_u64_shl_128(uint64_t a, uint32_t shift, uint64_t *out_hi, uint64_t *out_lo)
{
    uint64_t hi = 0;
    uint64_t lo = 0;

    if (!out_hi || !out_lo || shift > 127)
        return VUMP4_ERR_INVALID_ARG;

    if (shift == 0) {
        lo = a;
    } else if (shift >= 64) {
        hi = a << (shift - 64);
    } else {
        hi = a >> (64 - shift);
        lo = a << shift;
    }
    *out_hi = hi;
    *out_lo = lo;
    return VUMP4_OK;
}

int vump4_u128_div_u64(uint64_t hi, uint64_t lo, uint64_t divisor,
                       uint64_t *out_q_hi, uint64_t *out_q_lo, uint64_t *out_rem)
{
    int ret;
    uint64_t d_hi = 0, d_lo = 0;
    uint64_t bit_hi = 0, bit_lo = 0;
    uint64_t q_hi = 0, q_lo = 0;
    uint64_t rem_hi, rem_lo;
    int shift;

    if (!out_q_hi || !out_q_lo || !out_rem || divisor == 0)
        return VUMP4_ERR_INVALID_ARG;

    if (hi == 0) {
        *out_q_hi = 0;
        *out_q_lo = lo / divisor;
        *out_rem = lo % divisor;
        return VUMP4_OK;
    }

    rem_hi = hi;
    rem_lo = lo;
    shift = 0;
    for (;;) {
        ret = vump4_u64_shl_128(divisor, (uint32_t)shift, &d_hi, &d_lo);
        if (ret != VUMP4_OK)
            return ret;
        if ((d_hi & 0x8000000000000000ULL) != 0)
            break;
        if (rem_hi < d_hi || (rem_hi == d_hi && rem_lo <= d_lo))
            break;
        shift++;
        if (shift >= 128)
            break;
    }

    while (shift >= 0) {
        ret = vump4_u64_shl_128(divisor, (uint32_t)shift, &d_hi, &d_lo);
        if (ret != VUMP4_OK)
            return ret;
        if (rem_hi > d_hi || (rem_hi == d_hi && rem_lo >= d_lo)) {
            uint64_t borrow = (rem_lo < d_lo) ? 1ULL : 0ULL;
            rem_lo -= d_lo;
            rem_hi = rem_hi - d_hi - borrow;
            ret = vump4_u64_shl_128(1ULL, (uint32_t)shift, &bit_hi, &bit_lo);
            if (ret != VUMP4_OK)
                return ret;
            {
                uint64_t new_q_lo = q_lo + bit_lo;
                uint64_t carry = (bit_lo > new_q_lo) ? 1ULL : 0ULL;
                q_lo = new_q_lo;
                q_hi += bit_hi + carry;
            }
        }
        if (rem_hi == 0 && rem_lo < divisor)
            break;
        shift--;
    }

    *out_q_hi = q_hi;
    *out_q_lo = q_lo;
    *out_rem = rem_lo;
    return VUMP4_OK;
}

#endif
/* =========================================================================
 * Linked-list count / nth helpers (part 1)
 * ========================================================================= */

int vump4_count_elst(VuMp4ElstEntry *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_count_dref(VuMp4DrefEntry *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_count_nalu(VuMp4NaluNode *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_get_dref_nth(VuMp4DrefEntry *head, uint32_t index, VuMp4DrefEntry **out)
{
    uint32_t i = 0;
    if (index == 0 || !out)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    *out = head;
    return VUMP4_OK;
}

#ifndef VUMP4_FF4_SESSION
/* =========================================================================
 * Tracked memory pool allocator
 * ========================================================================= */

void *vump4_pool_alloc(VuMp4Context *ctx, int pool_id, uint64_t size)
{
    uint64_t total_size;
    uint8_t *raw;
    uint8_t hdr[8];

    if (!ctx || (pool_id != 1 && pool_id != 2))
        return NULL;

    total_size = size + 8;
    if ((total_size >> 32) != 0)
        return NULL;

    if (ctx->pool_limit_enabled) {
        if (pool_id == 1) {
            if (ctx->pool1_limit < ctx->pool1_used + total_size)
                return NULL;
        } else {
            if (ctx->pool2_limit < ctx->pool2_used + total_size)
                return NULL;
        }
    }

    raw = (uint8_t *)vump4_calloc(ctx, total_size);
    if (!raw)
        return NULL;

    vump4_memset(ctx, hdr, 0, sizeof(hdr));
    vump4_memcpy(ctx, hdr, 3, "FF4", 3);
    hdr[3] = (uint8_t)pool_id;
    hdr[4] = (uint8_t)(total_size >> 24);
    hdr[5] = (uint8_t)(total_size >> 16);
    hdr[6] = (uint8_t)(total_size >> 8);
    hdr[7] = (uint8_t)(total_size);
    vump4_memcpy(ctx, raw, sizeof(hdr), hdr, sizeof(hdr));

    if (ctx->pool_limit_enabled) {
        if (pool_id == 1)
            ctx->pool1_used += total_size;
        else
            ctx->pool2_used += total_size;
    }
    return raw + 8;
}

int vump4_pool_read_hdr(VuMp4Context *ctx, void *ptr, VuMp4PoolHeader *out_hdr)
{
    VuMp4PoolHeader hdr;
    const uint8_t *base;

    if (!ctx || !out_hdr)
        return VUMP4_ERR_INVALID_ARG;
    if ((uintptr_t)ptr < 8)
        return VUMP4_ERR_INVALID_ARG;

    base = (const uint8_t *)ptr - 8;
    vump4_memset(ctx, &hdr, 0, sizeof(hdr));
    vump4_memcpy(ctx, hdr.magic, 3, base, 3);
    hdr.pool_id = base[3];
    hdr.total_size = vump4_be32(base + 4);

    if (vump4_memcmp(ctx, hdr.magic, "FF4", 3) != 0)
        return VUMP4_ERR_INTERNAL;
    if (hdr.pool_id != 1 && hdr.pool_id != 2)
        return VUMP4_ERR_INTERNAL;
    if (hdr.total_size < 8)
        return VUMP4_ERR_INTERNAL;

    vump4_memcpy(ctx, out_hdr, sizeof(hdr), &hdr, sizeof(hdr));
    return VUMP4_OK;
}

void vump4_pool_free(VuMp4Context *ctx, void *ptr)
{
    VuMp4PoolHeader hdr;
    uint8_t *base;

    if (!ctx || !ptr)
        return;
    if (vump4_pool_read_hdr(ctx, ptr, &hdr) != VUMP4_OK)
        return;
    if ((uintptr_t)ptr < 8)
        return;

    base = (uint8_t *)ptr - 8;
    vump4_memset(ctx, base, 0, 8);
    vump4_free(ctx, base);
    if (ctx->pool_limit_enabled) {
        if (hdr.pool_id == 1)
            ctx->pool1_used -= hdr.total_size;
        else
            ctx->pool2_used -= hdr.total_size;
    }
}

int vump4_pool_set_limits(VuMp4Context *ctx, int use_default, uint64_t total_limit,
                          uint32_t pool2_pct, uint64_t min_pool1)
{
    int ret;
    uint32_t enabled;
    uint64_t p1_limit = 0;
    uint64_t p2_limit = 0;
    uint64_t mul_hi = 0, mul_lo = 0, rem = 0;

    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;

    if (total_limit != 0) {
        if (pool2_pct > 100)
            return VUMP4_ERR_INVALID_ARG;
        enabled = 1;
        ret = vump4_u64_mul_128(total_limit, (uint64_t)pool2_pct, &mul_hi, &mul_lo);
        if (ret != VUMP4_OK)
            return ret;
        ret = vump4_u128_div_u64(mul_hi, mul_lo, 100ULL, &mul_hi, &mul_lo, &rem);
        if (ret != VUMP4_OK)
            return ret;
        p2_limit = mul_lo;
        if (p2_limit > total_limit)
            return VUMP4_ERR_INTERNAL;
        p1_limit = total_limit - p2_limit;
        if (min_pool1 > p1_limit)
            return VUMP4_ERR_INVALID_ARG;
    } else {
        enabled = 0;
        p1_limit = 0;
        if (use_default != 0)
            p2_limit = 0x20000ULL;
    }

    vump4_memset(ctx, &ctx->pool_limit_enabled, 0, 40);
    ctx->pool_limit_enabled = enabled;
    ctx->pool1_limit = p1_limit;
    ctx->pool2_limit = p2_limit;
    ctx->pool1_used = 0;
    ctx->pool2_used = 0;
    return VUMP4_OK;
}

/* =========================================================================
 * IO & memory callback wrappers
 * ========================================================================= */

int vump4_io_read(VuMp4Context *ctx, void *io, void *buf, uint64_t size, uint64_t *out_read)
{
    if (ctx->read_fn(io, buf, size, out_read) != 0)
        return VUMP4_ERR_IO;
    return VUMP4_OK;
}

int vump4_io_read_be32(VuMp4Context *ctx, void *io, uint32_t *out_val)
{
    uint8_t buf[4] = {0, 0, 0, 0};
    uint64_t got = 0;

    if (ctx->read_fn(io, buf, 4ULL, &got) != 0)
        return VUMP4_ERR_IO;
    if (got != 4ULL)
        return VUMP4_ERR_IO;
    *out_val = vump4_be32(buf);
    return VUMP4_OK;
}

int vump4_io_read_be64(VuMp4Context *ctx, void *io, uint64_t *out_val)
{
    uint8_t buf[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    uint64_t got = 0;

    if (ctx->read_fn(io, buf, 8ULL, &got) != 0)
        return VUMP4_ERR_IO;
    if (got != 8ULL)
        return VUMP4_ERR_IO;
    *out_val = vump4_be64(buf);
    return VUMP4_OK;
}

int vump4_io_seek(VuMp4Context *ctx, void *io, int64_t offset, int whence)
{
    if (ctx->seek_fn(io, offset, whence) != 0)
        return VUMP4_ERR_IO;
    return VUMP4_OK;
}

void *vump4_memset(VuMp4Context *ctx, void *dst, int val, uint64_t size)
{
    return ctx->memset_fn(ctx->user_ctx, dst, val, size);
}

void *vump4_calloc(VuMp4Context *ctx, uint64_t size)
{
    void *p = ctx->malloc_fn(ctx->user_ctx, size);
    if (p)
        ctx->memset_fn(ctx->user_ctx, p, 0, size);
    return p;
}

void vump4_free(VuMp4Context *ctx, void *ptr)
{
    ctx->free_fn(ctx->user_ctx, ptr);
}

uint64_t vump4_strnlen(const char *s, uint64_t maxlen)
{
    uint64_t n = 0;
    while (n < maxlen && s[n] != '\0')
        n++;
    return n;
}

int vump4_memcmp(VuMp4Context *ctx, const void *a, const void *b, uint64_t size)
{
    return ctx->memcmp_fn(ctx->user_ctx, a, b, size);
}

void *vump4_memcpy(VuMp4Context *ctx, void *dst, uint64_t dst_size,
                   const void *src, uint64_t src_size)
{
    return ctx->memcpy_fn(ctx->user_ctx, dst, dst_size, src, src_size);
}

#endif
/* =========================================================================
 * Sample group description (sgpd: seig / tele) query helpers
 * ========================================================================= */

int vump4_get_sgpd_info(VuMp4Context *ctx, VuMp4SgpdNode *head, uint32_t index, uint32_t *out_pair)
{
    VuMp4SgpdNode *node = NULL;
    uint32_t tmp[2];
    int ret;

    if (!ctx || !head || index == 0 || !out_pair)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_get_sgpd_nth(head, index, &node);
    if (ret != VUMP4_OK)
        return ret;
    if (!node)
        return VUMP4_ERR_INTERNAL;

    vump4_memset(ctx, tmp, 0, sizeof(tmp));
    out_pair[0] = node->grouping_type;
    out_pair[1] = node->entry_count;
    return VUMP4_OK;
}

int vump4_parse_tele_entry(VuMp4Context *ctx, VuMp4SgpdEntry *entry, uint8_t *out_flag)
{
    uint8_t tmp = 0;

    if (!ctx || !entry || !out_flag)
        return VUMP4_ERR_INVALID_ARG;
    if (!entry->data)
        return VUMP4_ERR_INVALID_ARG;
    if (entry->size == 0)
        return VUMP4_ERR_FORMAT;

    vump4_memset(ctx, &tmp, 0, sizeof(tmp));
    *out_flag = entry->data[0] >> 7;
    return VUMP4_OK;
}

int vump4_parse_seig_entry(VuMp4Context *ctx, VuMp4SgpdEntry *entry, VuMp4SeigEntry *out)
{
    VuMp4SeigEntry tmp;

    if (!ctx || !entry || !out)
        return VUMP4_ERR_INVALID_ARG;
    if (!entry->data)
        return VUMP4_ERR_INVALID_ARG;
    if (entry->size < 20)
        return VUMP4_ERR_FORMAT;

    vump4_memset(ctx, &tmp, 0, sizeof(tmp));
    tmp.is_encrypted = vump4_be24(entry->data);
    tmp.iv_size = entry->data[3];
    vump4_memcpy(ctx, tmp.kid, 16, entry->data + 4, 16);
    *out = tmp;
    return VUMP4_OK;
}

static inline int vump4_get_sgpd_entry_common(VuMp4Context *ctx, VuMp4SgpdNode *head, uint32_t sgpd_idx,
                                              uint32_t entry_idx, VuMp4SgpdEntryOut *out)
{
    VuMp4SgpdNode *node = NULL;
    VuMp4SgpdEntryOut tmp;
    VuMp4SgpdEntry *ent;
    int ret;

    if (!ctx || !head || sgpd_idx == 0 || entry_idx == 0 || !out)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_get_sgpd_nth(head, sgpd_idx, &node);
    if (ret != VUMP4_OK)
        return ret;
    if (!node)
        return VUMP4_ERR_INTERNAL;
    if (node->entry_count < entry_idx)
        return VUMP4_ERR_NOT_FOUND;

    vump4_memset(ctx, &tmp, 0, sizeof(tmp));
    tmp.grouping_type = node->grouping_type;
    ent = &node->entries[entry_idx - 1];
    if (node->grouping_type == FOURCC_SEIG) {
        ret = vump4_parse_seig_entry(ctx, ent, &tmp.seig);
        if (ret != VUMP4_OK)
            return ret;
    } else if (node->grouping_type == FOURCC_TELE) {
        ret = vump4_parse_tele_entry(ctx, ent, &tmp.tele_level_independently_decodable);
        if (ret != VUMP4_OK)
            return ret;
    } else {
        return VUMP4_ERR_FORMAT;
    }

    *out = tmp;
    return VUMP4_OK;
}

int vump4_get_sgpd_entry_vide(VuMp4Context *ctx, VuMp4SgpdNode *head, uint32_t sgpd_idx,
                              uint32_t entry_idx, VuMp4SgpdEntryOut *out)
{
    return vump4_get_sgpd_entry_common(ctx, head, sgpd_idx, entry_idx, out);
}

int vump4_get_sgpd_entry_soun(VuMp4Context *ctx, VuMp4SgpdNode *head, uint32_t sgpd_idx,
                              uint32_t entry_idx, VuMp4SgpdEntryOut *out)
{
    return vump4_get_sgpd_entry_common(ctx, head, sgpd_idx, entry_idx, out);
}

int vump4_get_sgpd_entry_subt(VuMp4Context *ctx, VuMp4SgpdNode *head, uint32_t sgpd_idx,
                              uint32_t entry_idx, VuMp4SgpdEntryOut *out)
{
    return vump4_get_sgpd_entry_common(ctx, head, sgpd_idx, entry_idx, out);
}

/* =========================================================================
 * Destructors (part 1: init / sample entry / box list)
 * ========================================================================= */

int vump4_free_pssh_list(VuMp4Context *ctx, VuMp4PsshNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4PsshNode *next = head->next;
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

#ifndef VUMP4_FF4_SESSION
/* FF4 keeps it with its own list destructors */
int vump4_free_trex_list(VuMp4Context *ctx, VuMp4TrexNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4TrexNode *next = head->next;
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}
#endif

int vump4_free_sinf_list(VuMp4Context *ctx, VuMp4SinfNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4SinfNode *next = head->next;
        vump4_pool_free(ctx, head->raw_payload.data);
        vump4_pool_free(ctx, head->frma);
        vump4_pool_free(ctx, head->tenc);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_subt_slices(VuMp4Context *ctx, void **subt_entry)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (subt_entry) {
        vump4_pool_free(ctx, subt_entry[2]);
        vump4_pool_free(ctx, subt_entry[6]);
        vump4_pool_free(ctx, subt_entry[10]);
    }
    return VUMP4_OK;
}

int vump4_free_esds(VuMp4Context *ctx, VuMp4EsdsInfo *esds)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (esds) {
        vump4_pool_free(ctx, esds->raw_data);
        vump4_pool_free(ctx, esds->dsi_data);
        vump4_pool_free(ctx, esds->dec_cfg);
        vump4_pool_free(ctx, esds);
    }
    return VUMP4_OK;
}

int vump4_free_stvi(VuMp4Context *ctx, VuMp4StviInfo *stvi)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (stvi) {
        vump4_pool_free(ctx, stvi->ext_data);
        vump4_pool_free(ctx, stvi);
    }
    return VUMP4_OK;
}

int vump4_free_rinf(VuMp4Context *ctx, VuMp4RinfInfo *rinf)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (rinf) {
        vump4_pool_free(ctx, rinf->raw_data);
        vump4_pool_free(ctx, rinf->frma);
        vump4_free_stvi(ctx, rinf->stvi);
        vump4_pool_free(ctx, rinf);
    }
    return VUMP4_OK;
}

int vump4_free_sample_entry_list(VuMp4Context *ctx, VuMp4SampleEntry *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4SampleEntry *next = head->next;
        switch (head->kind) {
        case VUMP4_ENTRY_VIDEO_BASIC:
        case VUMP4_ENTRY_VIDEO_AVC:
            vump4_free_esds(ctx, head->u.video.esds);
            vump4_free_avcc(ctx, head->u.video.avcc);
            vump4_free_buf_slice_box(ctx, head->u.video.uuid_3dds);
            vump4_free_sinf_list(ctx, head->u.video.sinf_head);
            vump4_free_rinf(ctx, head->u.video.rinf);
            break;
        case VUMP4_ENTRY_AUDIO_ESDS:
        case VUMP4_ENTRY_AUDIO_DDTS:
        case VUMP4_ENTRY_AUDIO_DAC3:
        case VUMP4_ENTRY_AUDIO_DEC3:
            vump4_free_esds(ctx, head->u.audio.esds);
            vump4_pool_free(ctx, head->u.audio.ddts);
            vump4_pool_free(ctx, head->u.audio.dac3);
            vump4_pool_free(ctx, head->u.audio.dec3);
            vump4_free_sinf_list(ctx, head->u.audio.sinf_head);
            break;
        case VUMP4_ENTRY_ODSM:
            vump4_free_esds(ctx, head->u.odsm.esds);
            break;
        case VUMP4_ENTRY_META:
            vump4_free_sinf_list(ctx, head->u.meta.sinf_head);
            break;
        case VUMP4_ENTRY_GRAP_BASIC:
        case VUMP4_ENTRY_GRAP_3STP:
            vump4_pool_free(ctx, head->u.grap.stp3);
            break;
        case VUMP4_ENTRY_SUBT:
            vump4_free_subt_slices(ctx, (void **)&head->u.subt);
            vump4_pool_free(ctx, head->u.subt.btrt);
            vump4_free_sinf_list(ctx, head->u.subt.sinf_head);
            break;
        default:
            break;
        }
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_stsd_list(VuMp4Context *ctx, VuMp4StsdList *list)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (list) {
        vump4_free_sample_entry_list(ctx, list->head);
        vump4_pool_free(ctx, list);
    }
    return VUMP4_OK;
}

int vump4_free_dref_list_box(VuMp4Context *ctx, VuMp4DrefList *list)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (list) {
        vump4_free_dref_list(ctx, list->head);
        vump4_pool_free(ctx, list);
    }
    return VUMP4_OK;
}

int vump4_free_elst_list_box(VuMp4Context *ctx, VuMp4ElstList *list)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (list) {
        vump4_free_elst_list(ctx, list->head);
        vump4_pool_free(ctx, list);
    }
    return VUMP4_OK;
}

int vump4_free_nalu_list_raw(VuMp4Context *ctx, VuMp4NaluListRaw *raw)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (raw) {
        vump4_free_nalu_list(ctx, raw->head);
        vump4_pool_free(ctx, raw);
    }
    return VUMP4_OK;
}

int vump4_free_avcc_raw(VuMp4Context *ctx, VuMp4AvccRaw *raw)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (raw) {
        vump4_free_nalu_list(ctx, raw->sps_head);
        vump4_free_nalu_list(ctx, raw->pps_head);
        vump4_free_nalu_list(ctx, raw->sps_ext_head);
        vump4_pool_free(ctx, raw);
    }
    return VUMP4_OK;
}

int vump4_free_es_desc_raw(VuMp4Context *ctx, VuMp4EsDescRaw *raw)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (raw) {
        vump4_pool_free(ctx, raw->url_data);
        vump4_pool_free(ctx, raw);
    }
    return VUMP4_OK;
}

int vump4_free_stvi_raw(VuMp4Context *ctx, VuMp4StviRaw *raw)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (raw) {
        vump4_pool_free(ctx, raw->ext_data);
        vump4_pool_free(ctx, raw);
    }
    return VUMP4_OK;
}

int vump4_free_box_list_nodes(VuMp4Context *ctx, VuMp4BoxListNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4BoxListNode *next = head->next;
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_box_list(VuMp4Context *ctx, VuMp4BoxList *list)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (list) {
        vump4_free_box_list_nodes(ctx, list->head);
        vump4_pool_free(ctx, list);
    }
    return VUMP4_OK;
}

/* =========================================================================
 * Linked-list count / nth / find helpers (part 2)
 * ========================================================================= */

int vump4_count_stsd(VuMp4SampleEntry *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_count_box_list(VuMp4BoxListNode *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_count_sinf(VuMp4SinfNode *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_count_sgpd(VuMp4SgpdNode *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_find_trex_by_track_id(VuMp4TrexNode *head, uint32_t track_id, VuMp4TrexNode **out)
{
    for (; head; head = head->next) {
        if (head->track_id == track_id)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_get_elst_nth(VuMp4ElstEntry *head, uint32_t index, VuMp4ElstEntry **out)
{
    uint32_t i = 0;
    if (index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_get_stsd_nth(VuMp4SampleEntry *head, uint32_t index, VuMp4SampleEntry **out)
{
    uint32_t i = 0;
    if (index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_get_nalu_nth(VuMp4NaluNode *head, uint32_t index, VuMp4NaluNode **out)
{
    uint32_t i = 0;
    if (index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_get_box_list_nth(VuMp4BoxListNode *head, uint32_t index, VuMp4BoxListNode **out)
{
    uint32_t i = 0;
    if (index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_get_sinf_nth(VuMp4SinfNode *head, uint32_t index, VuMp4SinfNode **out)
{
    uint32_t i = 0;
    if (index == 0 || !out)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    *out = head;
    return VUMP4_OK;
}

int vump4_get_pssh_nth(VuMp4PsshNode *head, uint32_t index, VuMp4PsshNode **out)
{
    uint32_t i = 0;
    if (index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_get_sgpd_nth(VuMp4SgpdNode *head, uint32_t index, VuMp4SgpdNode **out)
{
    uint32_t i = 0;
    if (index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_free_sgpd_list(VuMp4Context *ctx, VuMp4SgpdNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4SgpdNode *next = head->next;
        if (head->entries) {
            uint32_t i;
            for (i = 0; i < head->alloc_count; i++)
                vump4_pool_free(ctx, head->entries[i].data);
            vump4_pool_free(ctx, head->entries);
            head->entries = NULL;
        }
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

/* =========================================================================
 * Destructors (part 2: track / moov / init seg / media seg / traf)
 * ========================================================================= */

int vump4_free_leva_list(VuMp4Context *ctx, VuMp4LevaLevel *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4LevaLevel *next = head->next;
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_sbgp_list(VuMp4Context *ctx, VuMp4SbgpNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4SbgpNode *next = head->next;
        vump4_pool_free(ctx, head->entries);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_track_list(VuMp4Context *ctx, VuMp4Track *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4Track *next = head->next;
        vump4_free_elst_list(ctx, head->elst_head);
        vump4_free_dref_list(ctx, head->dref_head);
        vump4_free_sample_entry_list(ctx, head->stsd_head);
        vump4_free_sbgp_list(ctx, head->sbgp_head);
        vump4_free_sgpd_list(ctx, head->sgpd_head);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_moov_info(VuMp4Context *ctx, VuMp4MoovInfo *moov)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (moov) {
        vump4_free_track_list(ctx, moov->trak_head);
        moov->trak_head = NULL;
        moov->trak_tail = NULL;
        vump4_free_trex_list(ctx, moov->trex_head);
        moov->trex_head = NULL;
        moov->trex_tail = NULL;
        vump4_free_leva_list(ctx, moov->leva_head);
        moov->leva_head = NULL;
        moov->leva_tail = NULL;
        vump4_free_pssh_list(ctx, moov->pssh_head);
        moov->pssh_head = NULL;
        moov->pssh_tail = NULL;
    }
    return VUMP4_OK;
}

int vump4_free_init_seg_list(VuMp4Context *ctx, VuMp4InitSeg *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4InitSeg *next = head->next;
        vump4_pool_free(ctx, head->body.compat_brands);
        head->body.compat_brands = NULL;
        vump4_free_moov_info(ctx, &head->body.moov);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_leva_box(VuMp4Context *ctx, VuMp4LevaBox *leva)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (leva) {
        vump4_free_leva_list(ctx, leva->head);
        vump4_pool_free(ctx, leva);
    }
    return VUMP4_OK;
}

int vump4_free_ssix_list(VuMp4Context *ctx, VuMp4SsixNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4SsixNode *next = head->next;
        if (head->subsegments) {
            uint32_t i;
            for (i = 0; i < head->alloc_count; i++)
                vump4_pool_free(ctx, head->subsegments[i].ranges);
            vump4_pool_free(ctx, head->subsegments);
            head->subsegments = NULL;
        }
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_sidx_list(VuMp4Context *ctx, VuMp4SidxNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4SidxNode *next = head->next;
        vump4_pool_free(ctx, head->references);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_subs_box(VuMp4Context *ctx, VuMp4SubsBox *subs)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (subs) {
        if (subs->entries) {
            uint32_t i;
            for (i = 0; i < subs->alloc_count; i++)
                vump4_pool_free(ctx, subs->entries[i].subsamples);
            vump4_pool_free(ctx, subs->entries);
            subs->entries = NULL;
        }
        vump4_pool_free(ctx, subs);
    }
    return VUMP4_OK;
}

int vump4_free_saio_list(VuMp4Context *ctx, VuMp4SaioNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4SaioNode *next = head->next;
        vump4_pool_free(ctx, head->offsets);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_saiz_list(VuMp4Context *ctx, VuMp4SaizNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4SaizNode *next = head->next;
        vump4_pool_free(ctx, head->sample_info_sizes);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_trun_list(VuMp4Context *ctx, VuMp4TrunNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4TrunNode *next = head->next;
        vump4_pool_free(ctx, head->entries);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_traf_body(VuMp4Context *ctx, VuMp4TrafNode *traf)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (traf) {
        if (traf->trun_head) {
            vump4_free_trun_list(ctx, traf->trun_head);
            traf->trun_head = NULL;
        }
        if (traf->sbgp_head) {
            vump4_free_sbgp_list(ctx, traf->sbgp_head);
            traf->sbgp_head = NULL;
        }
        if (traf->sgpd_head) {
            vump4_free_sgpd_list(ctx, traf->sgpd_head);
            traf->sgpd_head = NULL;
        }
        if (traf->saiz_head) {
            vump4_free_saiz_list(ctx, traf->saiz_head);
            traf->saiz_head = NULL;
        }
        if (traf->saio_head) {
            vump4_free_saio_list(ctx, traf->saio_head);
            traf->saio_head = NULL;
        }
        if (traf->senc_version_flags) {
            vump4_pool_free(ctx, traf->senc_version_flags);
            traf->senc_version_flags = NULL;
        }
        if (traf->subs) {
            vump4_free_subs_box(ctx, traf->subs);
            traf->subs = NULL;
        }
        traf->cur_trun = NULL;
    }
    return VUMP4_OK;
}

int vump4_free_traf_list(VuMp4Context *ctx, VuMp4TrafNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4TrafNode *next = head->next;
        if (head->tfhd)
            vump4_pool_free(ctx, head->tfhd);
        if (head->tfdt)
            vump4_pool_free(ctx, head->tfdt);
        vump4_free_traf_body(ctx, head);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_moof_list(VuMp4Context *ctx, VuMp4MoofNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4MoofNode *next = head->next;
        vump4_free_traf_list(ctx, head->traf);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_media_seg_list(VuMp4Context *ctx, VuMp4MediaSeg *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4MediaSeg *next = head->next;
        vump4_pool_free(ctx, head->compat_brands);
        head->compat_brands = NULL;
        vump4_free_moof_list(ctx, head->moof_head);
        vump4_free_sidx_list(ctx, head->sidx_head);
        vump4_free_ssix_list(ctx, head->ssix_head);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

/* =========================================================================
 * Linked-list count / nth / find helpers (part 3)
 * ========================================================================= */

int vump4_count_leva(VuMp4LevaLevel *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_count_pssh(VuMp4PsshNode *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_count_sbgp(VuMp4SbgpNode *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_count_sidx(VuMp4SidxNode *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_count_ssix(VuMp4SsixNode *head, uint32_t *out_count)
{
    uint32_t n = 0;
    if (!out_count)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next)
        n++;
    *out_count = n;
    return VUMP4_OK;
}

int vump4_find_init_seg(VuMp4InitSeg *head, uint32_t id, VuMp4InitSeg **out)
{
    if (id == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (head->id == id)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_get_leva_nth(VuMp4LevaLevel *head, uint32_t index, VuMp4LevaLevel **out)
{
    uint32_t i = 0;
    if (index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_find_media_seg(VuMp4MediaSeg *head, uint32_t id, VuMp4MediaSeg **out)
{
    if (id == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (head->id == id)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_find_matching_saio(VuMp4SaioNode *head, VuMp4SaizNode *saiz, VuMp4SaioNode **out)
{
    if (!saiz)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        int saio_has_type = (head->version_flags & 1) != 0;
        if ((saiz->version_flags & 1) != 0) {
            if (saio_has_type &&
                saiz->aux_info_type == head->aux_info_type &&
                saiz->aux_info_type_param == head->aux_info_type_param)
                break;
        } else {
            if (!saio_has_type)
                break;
        }
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_get_sbgp_nth(VuMp4SbgpNode *head, uint32_t index, VuMp4SbgpNode **out)
{
    uint32_t i = 0;
    if (index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_get_sidx_nth(VuMp4SidxNode *head, uint32_t index, VuMp4SidxNode **out)
{
    uint32_t i = 0;
    if (index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_get_ssix_nth(VuMp4SsixNode *head, uint32_t index, VuMp4SsixNode **out)
{
    uint32_t i = 0;
    if (index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (++i == index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

int vump4_find_ssix_by_sidx(VuMp4SsixNode *head, uint32_t sidx_index, VuMp4SsixNode **out)
{
    if (sidx_index == 0)
        return VUMP4_ERR_INVALID_ARG;
    for (; head; head = head->next) {
        if (head->sidx_index == sidx_index)
            break;
    }
    if (!head)
        return VUMP4_ERR_NOT_FOUND;
    if (out)
        *out = head;
    return VUMP4_OK;
}

/* =========================================================================
 * Destructors (part 3: elst / dref / nalu / avcc / slice box)
 * ========================================================================= */

#ifndef VUMP4_FF4_SESSION
int vump4_free_elst_list(VuMp4Context *ctx, VuMp4ElstEntry *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4ElstEntry *next = head->next;
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_dref_list(VuMp4Context *ctx, VuMp4DrefEntry *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4DrefEntry *next = head->next;
        if (head->type == FOURCC_URN) {
            vump4_pool_free(ctx, head->str1.data);
            vump4_pool_free(ctx, head->str2.data);
        } else if (head->type == FOURCC_URL) {
            vump4_pool_free(ctx, head->str1.data);
        }
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}
#endif

int vump4_free_nalu_list(VuMp4Context *ctx, VuMp4NaluNode *head)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    while (head) {
        VuMp4NaluNode *next = head->next;
        vump4_pool_free(ctx, head->data);
        vump4_pool_free(ctx, head);
        head = next;
    }
    return VUMP4_OK;
}

int vump4_free_avcc(VuMp4Context *ctx, VuMp4AvcConfig *avcc)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (avcc) {
        vump4_free_nalu_list(ctx, avcc->sps_head);
        vump4_free_nalu_list(ctx, avcc->pps_head);
        vump4_free_nalu_list(ctx, avcc->sps_ext_head);
        vump4_pool_free(ctx, avcc);
    }
    return VUMP4_OK;
}

int vump4_free_buf_slice_box(VuMp4Context *ctx, VuMp4BufSlice *slice)
{
    if (!ctx)
        return VUMP4_ERR_INVALID_ARG;
    if (slice) {
        vump4_pool_free(ctx, slice->data);
        vump4_pool_free(ctx, slice);
    }
    return VUMP4_OK;
}
