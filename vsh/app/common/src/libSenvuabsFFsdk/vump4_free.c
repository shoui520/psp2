#include "vump4_internal.h"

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
        vump4_pool_free(ctx, esds->dsi.data);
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
        vump4_pool_free(ctx, raw->ext.data);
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
