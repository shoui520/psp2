#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <string.h>
#include "pixman-private.h"
#include "pixman-arm-common.h"

/* Sony PSP2 Thumb-2 PLDW fill and blt routines (pixman-arm-neon-psp2.S) */
void
pixman_composite_src_8888_8888_asm_psp2 (int32_t   w,
                                         int32_t   h,
                                         uint32_t *dst,
                                         int32_t   dst_stride,
                                         uint32_t *src,
                                         int32_t   src_stride);

void
pixman_composite_src_n_8888_asm_psp2 (int32_t   w,
                                      int32_t   h,
                                      uint32_t *dst,
                                      int32_t   dst_stride,
                                      uint32_t  src);

/* Sony PSP2 scaled nearest a8-mask 8888_8_8888 fast paths */
PIXMAN_ARM_BIND_SCALED_NEAREST_SRC_A8_DST (SKIP_ZERO_SRC, neon, 8888_8_8888,
                                           OVER, uint32_t, uint32_t)
PIXMAN_ARM_BIND_SCALED_NEAREST_SRC_A8_DST (SKIP_ZERO_SRC, neon, 8888_8_8888,
                                           ADD, uint32_t, uint32_t)
PIXMAN_ARM_BIND_SCALED_NEAREST_SRC_A8_DST (SKIP_ZERO_SRC, neon, 8888_8_8888,
                                           SRC, uint32_t, uint32_t)

#define pixman_composite_src_8888_8888_asm_neon pixman_composite_src_8888_8888_asm_psp2
#define pixman_composite_src_n_8888_asm_neon pixman_composite_src_n_8888_asm_psp2

#define PIXMAN_OP_NONE \
    PIXMAN_OP_OVER, PIXMAN_a8r8g8b8, SCALED_NEAREST_FLAGS | FAST_PATH_SAMPLES_COVER_CLIP_NEAREST, \
    PIXMAN_a8, FAST_PATH_STANDARD_FLAGS | FAST_PATH_ID_TRANSFORM | FAST_PATH_NEAREST_FILTER | FAST_PATH_SAMPLES_COVER_CLIP_NEAREST | FAST_PATH_UNIFIED_ALPHA, \
    PIXMAN_a8r8g8b8, FAST_PATH_STD_DEST_FLAGS, fast_composite_scaled_nearest_neon_8888_8_8888_cover_OVER }, \
    SIMPLE_NEAREST_A8_MASK_FAST_PATH_NONE (OVER, a8r8g8b8, a8r8g8b8, neon_8888_8_8888), \
    SIMPLE_NEAREST_A8_MASK_FAST_PATH_PAD (OVER, a8r8g8b8, a8r8g8b8, neon_8888_8_8888), \
    SIMPLE_NEAREST_A8_MASK_FAST_PATH_NORMAL (OVER, a8r8g8b8, a8r8g8b8, neon_8888_8_8888), \
    PIXMAN_ARM_SIMPLE_NEAREST_A8_MASK_FAST_PATH (ADD, a8r8g8b8, a8r8g8b8, neon_8888_8_8888), \
    PIXMAN_ARM_SIMPLE_NEAREST_A8_MASK_FAST_PATH (SRC, a8r8g8b8, a8r8g8b8, neon_8888_8_8888), \
    { 0

#include "../../../../../contrib/pixman-0.28.2/pixman/pixman-arm-neon.c"
