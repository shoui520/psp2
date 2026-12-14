#include "vump4_internal.h"

#ifndef VUMP4_FF4_SESSION
/* =========================================================================
 * Memory callback wrappers
 * ========================================================================= */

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
    const uint8_t *p = (const uint8_t *)s;
    uint64_t n = 0;
    while (maxlen > n && p[n] != '\0')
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
