#include "vump4_internal.h"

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
