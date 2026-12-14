#include "vump4_internal.h"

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
        switch (head->type) {
        case FOURCC_URL:
            vump4_pool_free(ctx, head->str1.data);
            break;
        case FOURCC_URN:
            vump4_pool_free(ctx, head->str1.data);
            vump4_pool_free(ctx, head->str2.data);
            break;
        default:
            break;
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
