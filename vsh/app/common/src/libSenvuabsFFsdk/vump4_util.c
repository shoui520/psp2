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
    int ret = VUMP4_OK;
    uint64_t hi = 0;
    uint64_t lo = 0;

    if (!out_hi || !out_lo) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (shift > 127) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        if (shift == 0) {
            lo = a;
        } else if (shift < 64) {
            hi = a >> (64 - shift);
            lo = a << shift;
        } else {
            hi = a << (shift - 64);
        }
        *out_hi = hi;
        *out_lo = lo;
    }
    return ret;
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

#endif
