#include "vump4_internal.h"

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
        vump4_free_elst_list(ctx, head->elst.head);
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

static int vump4_free_init_seg_info(VuMp4Context *ctx, VuMp4InitBody *info)
{
    int ret = VUMP4_OK;
    if (!ctx) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (info) {
        vump4_pool_free(ctx, info->compat_brands);
        info->compat_brands = NULL;
        vump4_free_moov_info(ctx, &info->moov);
    }
    return ret;
}

int vump4_free_init_seg_list(VuMp4Context *ctx, VuMp4InitSeg *head)
{
    int ret = VUMP4_OK;
    if (!ctx) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        while (head) {
            VuMp4InitSeg *next = head->next;
            vump4_free_init_seg_info(ctx, &head->body);
            vump4_pool_free(ctx, head);
            head = next;
        }
    }
    return ret;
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
    int ret = VUMP4_OK;
    if (!ctx) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        while (head) {
            VuMp4SsixNode *next = head->next;
            if (head->subsegments) {
                VuMp4SsixSubseg *sub = head->subsegments;
                uint32_t i;
                for (i = 0; i < head->alloc_count; i++, sub++)
                    vump4_pool_free(ctx, sub->ranges);
                vump4_pool_free(ctx, head->subsegments);
                head->subsegments = NULL;
            }
            vump4_pool_free(ctx, head);
            head = next;
        }
    }
    return ret;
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
    int ret = VUMP4_OK;
    if (!ctx) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (subs) {
        if (subs->entries) {
            VuMp4SubsEntry *entry = subs->entries;
            uint32_t i;
            for (i = 0; i < subs->alloc_count; i++, entry++)
                vump4_pool_free(ctx, entry->subsamples);
            vump4_pool_free(ctx, subs->entries);
            subs->entries = NULL;
        }
        vump4_pool_free(ctx, subs);
    }
    return ret;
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
    int ret = VUMP4_OK;
    if (!saiz) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        uint32_t saiz_has_type = saiz->version_flags & 1;
        for (; head; head = head->next) {
            uint32_t saio_has_type = head->version_flags & 1;
            if (saiz_has_type) {
                if (saio_has_type &&
                    saiz->aux_info_type == head->aux_info_type &&
                    saiz->aux_info_type_param == head->aux_info_type_param)
                    break;
            } else {
                if (!saio_has_type)
                    break;
            }
        }
        if (!head) {
            ret = VUMP4_ERR_NOT_FOUND;
        } else if (out) {
            *out = head;
        }
    }
    return ret;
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
