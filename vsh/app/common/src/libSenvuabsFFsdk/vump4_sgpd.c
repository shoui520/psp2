#include "vump4_internal.h"

/* =========================================================================
 * Sample group description (sgpd: seig / tele) query helpers
 * ========================================================================= */

int vump4_get_sgpd_info(VuMp4Context *ctx, VuMp4SgpdNode *head, uint32_t index, uint32_t *out_pair)
{
    VuMp4SgpdNode *node = NULL;
    uint32_t tmp[2];
    int ret;

    if (!ctx || !head || index == 0 || !out_pair) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_get_sgpd_nth(head, index, &node);
        if (ret == VUMP4_OK) {
            if (!node) {
                ret = VUMP4_ERR_INTERNAL;
            } else {
                vump4_memset(ctx, tmp, 0, sizeof(tmp));
                tmp[0] = node->grouping_type;
                tmp[1] = node->entry_count;
                out_pair[0] = tmp[0];
                out_pair[1] = tmp[1];
            }
        }
    }
    return ret;
}

int vump4_parse_tele_entry(VuMp4Context *ctx, VuMp4SgpdEntry *entry, uint8_t *out_flag)
{
    uint8_t tmp;
    int ret = VUMP4_OK;

    if (!ctx || !entry || !out_flag) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (!entry->data) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (entry->size == 0) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp = entry->data[0] >> 7;
        *out_flag = tmp;
    }
    return ret;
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

    if (!ctx || !head || sgpd_idx == 0 || entry_idx == 0 || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_get_sgpd_nth(head, sgpd_idx, &node);
        if (ret == VUMP4_OK) {
            if (!node) {
                ret = VUMP4_ERR_INTERNAL;
            } else if (node->entry_count < entry_idx) {
                ret = VUMP4_ERR_NOT_FOUND;
            } else {
                vump4_memset(ctx, &tmp, 0, sizeof(tmp));
                tmp.grouping_type = node->grouping_type;
                ent = &node->entries[entry_idx - 1];
                switch (node->grouping_type) {
                case FOURCC_SEIG:
                    ret = vump4_parse_seig_entry(ctx, ent, &tmp.seig);
                    break;
                case FOURCC_TELE:
                    ret = vump4_parse_tele_entry(ctx, ent, &tmp.tele_level_independently_decodable);
                    break;
                default:
                    ret = VUMP4_ERR_FORMAT;
                    break;
                }
                if (ret == VUMP4_OK)
                    *out = tmp;
            }
        }
    }
    return ret;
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
