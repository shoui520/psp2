#include "vump4_internal.h"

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
    int ret = VUMP4_OK;
    if (!ctx) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        while (head) {
            VuMp4SgpdNode *next = head->next;
            if (head->entries) {
                VuMp4SgpdEntry *entry = head->entries;
                uint32_t i;
                for (i = 0; i < head->alloc_count; i++, entry++)
                    vump4_pool_free(ctx, entry->data);
                vump4_pool_free(ctx, head->entries);
                head->entries = NULL;
            }
            vump4_pool_free(ctx, head);
            head = next;
        }
    }
    return ret;
}
