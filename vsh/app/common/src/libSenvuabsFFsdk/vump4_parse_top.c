#include "vump4_internal.h"

/* 0x81004dbe */
int vump4_parse_sgpd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SgpdNode *out)
{
    VuMp4SgpdNode *node = NULL;
    int ret = VUMP4_OK;
    uint32_t version_flags = 0;
    uint32_t default_len = 0;
    uint32_t version = 0;
    uint64_t consumed = 0;
    uint32_t parsed = 0;
    uint64_t bytes_read = 0;

    if (ctx == NULL || io == NULL || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    node = (VuMp4SgpdNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SgpdNode));
    if (node == NULL)
        return VUMP4_ERR_NO_MEMORY;

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &version_flags);
    if (ret != VUMP4_OK)
        goto cleanup;

    version = (version_flags >> 24) & 0xFF;
    if (version >= 2) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &node->grouping_type);
    if (ret != VUMP4_OK)
        goto cleanup;

    consumed = 12;
    if (version == 1) {
        if (size < 12) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be32(ctx, io, &default_len);
        if (ret != VUMP4_OK)
            goto cleanup;
        consumed = 16;
    }

    if (size < consumed) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &node->entry_count);
    if (ret != VUMP4_OK)
        goto cleanup;

    node->alloc_count = node->entry_count;
    node->entries = (VuMp4SgpdEntry *)vump4_pool_alloc(ctx, 1, (uint64_t)node->entry_count * sizeof(VuMp4SgpdEntry));
    if (node->entries == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    for (parsed = 0; parsed < node->entry_count; parsed++) {
        VuMp4SgpdEntry *ent = &node->entries[parsed];
        uint32_t entry_len = 0;

        if (version == 1) {
            if (default_len != 0) {
                ent->size = default_len;
                entry_len = default_len;
            } else {
                if (size < consumed + 4)
                    break;
                ret = vump4_io_read_be32(ctx, io, &ent->size);
                if (ret != VUMP4_OK)
                    goto cleanup;
                entry_len = ent->size;
                consumed += 4;
            }
        } else {
            if (node->grouping_type == FOURCC_SEIG) {
                entry_len = 20;
            } else if (node->grouping_type == FOURCC_TELE) {
                entry_len = 1;
            } else {
                entry_len = 0;
            }
            ent->size = entry_len;
        }

        if (size < consumed + (uint64_t)entry_len)
            break;

        if (entry_len != 0) {
            ent->data = (uint8_t *)vump4_pool_alloc(ctx, 1, (uint64_t)entry_len);
            if (ent->data == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_io_read(ctx, io, ent->data, (uint64_t)ent->size, &bytes_read);
            if (ret != VUMP4_OK)
                goto cleanup;
            if (bytes_read != ent->size) {
                ret = VUMP4_ERR_IO;
                goto cleanup;
            }
            consumed += bytes_read;
        }
    }

    node->entry_count = parsed;
    *out = *node;
    vump4_pool_free(ctx, node);
    node = NULL;

cleanup:
    if (ctx != NULL)
        vump4_free_sgpd_list(ctx, node);
    return ret;
}

/* 0x8100513c */
int vump4_scan_boxes(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4BoxList *out)
{
    int ret = VUMP4_OK;
    VuMp4BoxListNode *node = NULL;
    uint64_t pos = 0;
    VuMp4BoxHeader hdr;
    VuMp4UuidRaw uuid_raw;
    int is_dece = 0;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            break;

        node = (VuMp4BoxListNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4BoxListNode));
        if (node == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
            break;
        }

        node->type = hdr.type;
        vump4_memcpy(ctx, &node->box_range, sizeof(VuMp4Range), &hdr.box_offset, sizeof(VuMp4Range));
        if (hdr.type == FOURCC_UUID) {
            ret = vump4_parse_uuid_io(ctx, io, hdr.payload_offset, hdr.payload_size, &is_dece, &uuid_raw);
            if (ret != VUMP4_OK)
                break;
            vump4_memcpy(ctx, &node->payload_range, sizeof(VuMp4Range), &uuid_raw.payload_offset, sizeof(VuMp4Range));
        } else {
            vump4_memcpy(ctx, &node->payload_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
        }

        node->next = NULL;
        if (out->head != NULL)
            out->tail->next = node;
        else
            out->head = node;
        out->tail = node;
        node = NULL;

        pos += hdr.box_size;
    }

cleanup:
    vump4_free_box_list_nodes(ctx, node);
    return ret;
}

/* 0x810052e4 */
int vump4_get_dref_info(VuMp4Context *ctx, VuMp4DrefEntry *dref, uint32_t *out_info)
{
    int ret = VUMP4_OK;
    uint32_t name_len = 0;
    uint32_t loc_len = 0;

    if (ctx == NULL || dref == NULL || out_info == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        switch (dref->type) {
        case FOURCC_URL:
            name_len = 0;
            loc_len = (uint32_t)dref->str1.size;
            break;
        case FOURCC_URN:
            name_len = (uint32_t)dref->str1.size;
            loc_len = (uint32_t)dref->str2.size;
            break;
        default:
            name_len = 0;
            loc_len = 0;
            break;
        }

        vump4_memset(ctx, out_info, 0, 12);
        out_info[0] = dref->type;
        out_info[1] = name_len;
        out_info[2] = loc_len;
    }
    return ret;
}

/* 0x81005368 */
int vump4_get_dref_location(VuMp4Context *ctx, VuMp4DrefEntry *dref, uint32_t buf_size, void *buf)
{
    const void *src = NULL;
    uint64_t src_size = 0;

    if (ctx == NULL || dref == NULL || buf == NULL)
        return VUMP4_ERR_INVALID_ARG;

    if (dref->type != FOURCC_URN && dref->type != FOURCC_URL)
        return VUMP4_ERR_UNSUPPORTED;

    if (dref->type == FOURCC_URL) {
        src = dref->str1.data;
        src_size = dref->str1.size;
    } else if (dref->type == FOURCC_URN) {
        src = dref->str2.data;
        src_size = dref->str2.size;
    } else {
        return VUMP4_ERR_NOT_FOUND;
    }

    if (src_size == 0)
        return VUMP4_ERR_NOT_FOUND;
    if ((uint64_t)buf_size < src_size)
        return VUMP4_ERR_INVALID_ARG;

    vump4_memset(ctx, buf, 0, (uint64_t)buf_size);
    vump4_memcpy(ctx, buf, (uint64_t)buf_size, src, src_size);
    return VUMP4_OK;
}

/* 0x8100542c */
int vump4_get_subt_strings(VuMp4Context *ctx, VuMp4SampleEntry *entry, uint32_t *in_out)
{
    uint32_t local[6];

    if (ctx == NULL || entry == NULL || in_out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    if ((in_out[0] != 0 && in_out[1] == 0) ||
        (in_out[2] != 0 && in_out[3] == 0) ||
        (in_out[4] != 0 && in_out[5] == 0))
        return VUMP4_ERR_INVALID_ARG;

    vump4_memcpy(ctx, local, sizeof(local), in_out, sizeof(local));

    if (in_out[0] != 0) {
        if (entry->u.subt.xml_ns.size == 0)
            return VUMP4_ERR_NOT_FOUND;
        if ((uint64_t)in_out[0] < entry->u.subt.xml_ns.size)
            return VUMP4_ERR_INVALID_ARG;
        vump4_memset(ctx, (void *)(uintptr_t)local[1], 0, (uint64_t)local[0]);
        vump4_memcpy(ctx, (void *)(uintptr_t)local[1], (uint64_t)local[0],
                     entry->u.subt.xml_ns.data, entry->u.subt.xml_ns.size);
    }

    if (in_out[2] != 0) {
        if (entry->u.subt.schema_loc.size == 0)
            return VUMP4_ERR_NOT_FOUND;
        if ((uint64_t)in_out[2] < entry->u.subt.schema_loc.size)
            return VUMP4_ERR_INVALID_ARG;
        vump4_memset(ctx, (void *)(uintptr_t)local[3], 0, (uint64_t)local[2]);
        vump4_memcpy(ctx, (void *)(uintptr_t)local[3], (uint64_t)local[2],
                     entry->u.subt.schema_loc.data, entry->u.subt.schema_loc.size);
    }

    if (in_out[4] != 0) {
        if (entry->u.subt.image_mime.size == 0)
            return VUMP4_ERR_NOT_FOUND;
        if ((uint64_t)in_out[4] < entry->u.subt.image_mime.size)
            return VUMP4_ERR_INVALID_ARG;
        vump4_memset(ctx, (void *)(uintptr_t)local[5], 0, (uint64_t)local[4]);
        vump4_memcpy(ctx, (void *)(uintptr_t)local[5], (uint64_t)local[4],
                     entry->u.subt.image_mime.data, entry->u.subt.image_mime.size);
    }

    vump4_memcpy(ctx, in_out, sizeof(local), local, sizeof(local));
    return VUMP4_OK;
}

/* 0x810055f4 */
int vump4_get_sbgp_entry_for_sample(VuMp4Context *ctx, VuMp4SbgpNode *head, uint32_t sbgp_idx,
                                    uint32_t sample_in_trun, VuMp4SbgpOut *out)
{
    VuMp4SbgpNode *node = NULL;
    VuMp4SbgpOut tmp;
    uint32_t i;
    int ret;

    if (ctx == NULL || head == NULL || sbgp_idx == 0 || sample_in_trun == 0 || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        ret = vump4_get_sbgp_nth(head, sbgp_idx, &node);
        if (ret == VUMP4_OK) {
            if (node == NULL) {
                ret = VUMP4_ERR_INTERNAL;
            } else if (node->entries == NULL || node->entry_count == 0) {
                ret = VUMP4_ERR_NOT_FOUND;
            } else {
                VuMp4SbgpEntry *ent;
                vump4_memset(ctx, &tmp, 0, sizeof(tmp));
                tmp.version = (node->version_flags >> 24) & 0xFF;
                tmp.grouping_type = node->grouping_type;
                tmp.grouping_type_param = node->grouping_type_param;

                ent = node->entries;
                for (i = 0; i < node->entry_count; i++, ent++) {
                    if (ent->start_sample <= sample_in_trun && sample_in_trun < ent->start_sample + ent->sample_count)
                        break;
                }

                if (i == node->entry_count) {
                    ret = VUMP4_ERR_NOT_FOUND;
                } else {
                    tmp.group_desc_index = ent->group_desc_index;
                    *out = tmp;
                }
            }
        }
    }
    return ret;
}

/* 0x810056ca */
int vump4_get_sbgp_header(VuMp4Context *ctx, VuMp4SbgpNode *head, uint32_t sbgp_idx, VuMp4SbgpOut *out)
{
    VuMp4SbgpNode *node = NULL;
    VuMp4SbgpOut tmp;
    int ret;

    if (ctx == NULL || head == NULL || sbgp_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    ret = vump4_get_sbgp_nth(head, sbgp_idx, &node);
    if (ret != VUMP4_OK)
        return ret;
    if (node == NULL)
        return VUMP4_ERR_INTERNAL;

    vump4_memset(ctx, &tmp, 0, sizeof(tmp));
    out->version = (node->version_flags >> 24) & 0xFF;
    out->grouping_type = node->grouping_type;
    out->grouping_type_param = node->grouping_type_param;
    out->group_desc_index = 0;
    return VUMP4_OK;
}

/* 0x81005744 */
int vump4_get_subs_entry_count(VuMp4Context *ctx, VuMp4SubsBox *subs, uint32_t *out_count)
{
    uint32_t tmp;

    if (ctx == NULL || out_count == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (subs == NULL)
        return VUMP4_ERR_NOT_FOUND;

    vump4_memset(ctx, &tmp, 0, sizeof(tmp));
    *out_count = subs->entry_count;
    return VUMP4_OK;
}

/* 0x8100579a */
int vump4_get_subs_entry_info(VuMp4Context *ctx, VuMp4SubsBox *subs, uint32_t index, uint32_t *out_pair)
{
    int ret = VUMP4_OK;
    uint32_t tmp[2];

    if (ctx == NULL || subs == NULL || index == 0 || out_pair == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (subs->entries == NULL || index > subs->entry_count) {
        ret = VUMP4_ERR_NOT_FOUND;
    } else {
        VuMp4SubsEntry *ent = &subs->entries[index - 1];
        vump4_memset(ctx, tmp, 0, sizeof(tmp));
        out_pair[0] = ent->sample_delta;
        out_pair[1] = ent->subsample_count;
    }
    return ret;
}

/* 0x81005810 */
int vump4_get_subs_subsample_info(VuMp4Context *ctx, VuMp4SubsBox *subs, uint32_t entry_idx,
                                  uint16_t sub_idx, VuMp4SubsampleOut *out)
{
    VuMp4SubsampleOut tmp;
    VuMp4SubsEntry *ent;
    VuMp4SubsSubsample *sub;

    if (ctx == NULL || subs == NULL || entry_idx == 0 || sub_idx == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    if (subs->entries == NULL || entry_idx > subs->entry_count)
        return VUMP4_ERR_NOT_FOUND;

    ent = &subs->entries[entry_idx - 1];
    if (ent->subsamples == NULL || sub_idx > ent->subsample_count)
        return VUMP4_ERR_NOT_FOUND;

    sub = &ent->subsamples[sub_idx - 1];
    vump4_memset(ctx, &tmp, 0, sizeof(tmp));
    tmp.subsample_size = sub->subsample_size;
    tmp.subsample_priority = sub->subsample_priority;
    tmp.discardable = sub->discardable;
    out->subsample_size = tmp.subsample_size;
    out->subsample_priority = tmp.subsample_priority;
    out->discardable = tmp.discardable;
    return VUMP4_OK;
}

/* 0x810058c4 */
int vump4_calc_saio_offset(VuMp4Context *ctx, VuMp4Tfhd *tfhd, VuMp4TrunNode *trun_head,
                           VuMp4TrunNode *cur_trun, VuMp4SaizNode *saiz, VuMp4SaioNode *saio,
                           uint32_t sample_idx, uint64_t *out_offset)
{
    uint32_t entry_count;
    uint32_t trun_index;
    uint32_t start_sample;
    uint64_t rel_offset;
    uint64_t base_offset;

    if (ctx == NULL || tfhd == NULL || trun_head == NULL || cur_trun == NULL ||
        saiz == NULL || saio == NULL || sample_idx == 0 || out_offset == NULL)
        return VUMP4_ERR_INVALID_ARG;

    entry_count = saio->entry_count;
    if (entry_count == 0)
        return VUMP4_ERR_FORMAT;

    trun_index = cur_trun->trun_index;
    if (trun_index == 0)
        return VUMP4_ERR_INTERNAL;

    if (trun_index > entry_count) {
        VuMp4TrunNode *t = trun_head;
        rel_offset = saio->offsets[entry_count - 1];
        start_sample = 1;
        while (t != NULL && t->trun_index < entry_count) {
            start_sample += t->sample_count;
            t = t->next;
        }
    } else {
        rel_offset = saio->offsets[trun_index - 1];
        start_sample = cur_trun->start_sample_idx;
    }

    while (start_sample < sample_idx) {
        uint8_t sz = 0;
        if (start_sample == 0)
            return VUMP4_ERR_INVALID_ARG;
        if (start_sample <= saiz->sample_count) {
            sz = saiz->default_sample_info_size;
            if (sz == 0)
                sz = saiz->sample_info_sizes[start_sample - 1];
        }
        rel_offset += sz;
        start_sample++;
    }

    base_offset = tfhd->base_data_offset;
    if (~base_offset < rel_offset)
        return VUMP4_ERR_OVERFLOW;

    *out_offset = base_offset + rel_offset;
    return VUMP4_OK;
}

/* 0x810059ca */
int vump4_find_sample_by_time(VuMp4Context *ctx, VuMp4MediaSeg *seg, uint64_t target_time,
                              int inclusive, int calc_remaining, uint64_t *out_dts, VuMp4SampleOut *out_sample)
{
    VuMp4SampleOut tmp;
    VuMp4TrunSampleInfo sinfo;
    VuMp4MoofNode *prev_moof;
    VuMp4MoofNode *m;
    VuMp4MoofNode *found_moof = NULL;
    VuMp4TrafNode *traf;
    VuMp4TrunNode *trun;
    uint32_t cur_idx;
    uint64_t cur_off;
    uint64_t cur_dts;
    uint32_t sample_in_trun;
    int ret = VUMP4_OK;

    if (ctx == NULL || seg == NULL || out_dts == NULL || out_sample == NULL)
        return VUMP4_ERR_INVALID_ARG;

    if (inclusive == 0) {
        if (target_time == 0)
            return VUMP4_ERR_INVALID_ARG;
        target_time--;
    }

    vump4_memset(ctx, &tmp, 0, sizeof(tmp));

    prev_moof = seg->cur_moof;
    if (prev_moof != NULL && prev_moof->traf != NULL && prev_moof->traf->tfdt != NULL &&
        prev_moof->traf->tfdt->base_media_decode_time < target_time) {
        m = prev_moof;
    } else {
        m = seg->moof_head;
    }

    while (m != NULL) {
        if (m->traf == NULL || m->traf->tfdt == NULL)
            return VUMP4_ERR_FORMAT;
        if (target_time < m->traf->tfdt->base_media_decode_time)
            break;
        found_moof = m;
        m = m->next;
    }

    if (found_moof == NULL)
        return VUMP4_ERR_NOT_FOUND;

    if (prev_moof != NULL && prev_moof != found_moof)
        vump4_free_traf_body(ctx, prev_moof->traf);

    seg->cur_moof = found_moof;
    traf = found_moof->traf;

    if (traf->trun_head == NULL) {
        ret = vump4_parse_traf_body(ctx, seg->io_handle, traf->payload_range.offset, traf->payload_range.size, traf);
        if (ret != VUMP4_OK)
            return ret;
    }

    trun = traf->cur_trun;
    if (trun == NULL || trun->start_decode_time >= target_time)
        trun = traf->trun_head;

    while (trun != NULL) {
        if (trun->start_sample_idx == 0 || trun->end_sample_idx == 0) {
            ret = vump4_calc_trun_bounds(ctx, traf->tfhd, traf->tfdt, trun);
            if (ret != VUMP4_OK)
                return ret;
            if (trun->next != NULL) {
                trun->next->start_sample_idx = trun->end_sample_idx;
                trun->next->start_data_offset = trun->end_data_offset;
                trun->next->start_decode_time = trun->end_decode_time;
            }
        }
        if (target_time < trun->end_decode_time)
            break;
        trun = trun->next;
    }

    if (trun == NULL)
        return VUMP4_ERR_NOT_FOUND;

    traf->cur_trun = trun;

    if (trun->cur_sample_idx != 0 && target_time >= trun->cur_decode_time) {
        cur_idx = trun->cur_sample_idx;
        cur_off = trun->cur_data_offset;
        cur_dts = trun->cur_decode_time;
    } else {
        cur_idx = trun->start_sample_idx;
        cur_off = trun->start_data_offset;
        cur_dts = trun->start_decode_time;
    }

    if (cur_idx < trun->start_sample_idx)
        return VUMP4_ERR_INTERNAL;

    sample_in_trun = cur_idx - trun->start_sample_idx + 1;
    while (cur_idx < trun->end_sample_idx) {
        ret = vump4_get_trun_sample(ctx, traf->tfhd, trun, sample_in_trun, &sinfo);
        if (ret != VUMP4_OK)
            return ret;
        if (target_time < cur_dts + sinfo.duration)
            break;
        sample_in_trun++;
        cur_dts += sinfo.duration;
        cur_idx++;
        cur_off += sinfo.size;
    }

    trun->cur_sample_idx = cur_idx;
    trun->cur_data_offset = cur_off;
    trun->cur_decode_time = cur_dts;

    ret = vump4_get_trun_sample(ctx, traf->tfhd, trun, sample_in_trun, &sinfo);
    if (ret != VUMP4_OK)
        return ret;

    tmp.size = sinfo.size;
    tmp.data_offset = cur_off;
    tmp.duration = sinfo.duration;
    tmp.is_sync = sinfo.is_sync;
    tmp.composition_time_offset = sinfo.composition_time_offset;
    tmp.is_signed_cto = sinfo.is_signed_cto;
    tmp.sample_desc_index = sinfo.sample_desc_index;

    if (calc_remaining != 0) {
        if (trun->end_data_offset < cur_off || trun->end_decode_time < cur_dts || trun->end_sample_idx < cur_idx)
            return VUMP4_ERR_INTERNAL;
        tmp.remaining_bytes = trun->end_data_offset - cur_off;
        tmp.remaining_duration = trun->end_decode_time - cur_dts;
        tmp.remaining_samples = trun->end_sample_idx - cur_idx;
    }

    tmp.moof_payload_offset = found_moof->payload_range.offset;

    if (traf->senc_version_flags != NULL) {
        tmp.aux_flags |= 2;
        tmp.senc_flags = (*traf->senc_version_flags) & 0xFFFFFF;
    }

    if (traf->saiz_head != NULL) {
        VuMp4SaizNode *saiz = traf->saiz_head;
        uint8_t entry_sz = 0;

        if (trun->trun_index == 0)
            return VUMP4_ERR_INTERNAL;

        tmp.aux_flags |= 1;
        tmp.saiz_flags = saiz->version_flags & 0xFFFFFF;
        tmp.saiz_aux_type = saiz->aux_info_type;
        tmp.saiz_aux_param = saiz->aux_info_type_param;

        if (cur_idx == 0)
            return VUMP4_ERR_INTERNAL;

        if (cur_idx <= saiz->sample_count) {
            entry_sz = saiz->default_sample_info_size;
            if (entry_sz == 0)
                entry_sz = saiz->sample_info_sizes[cur_idx - 1];
        }
        tmp.saiz_entry_size = entry_sz;

        if (saiz->matched_saio == NULL) {
            ret = vump4_find_matching_saio(traf->saio_head, saiz, &saiz->matched_saio);
            if (ret == VUMP4_ERR_NOT_FOUND)
                return VUMP4_ERR_FORMAT;
            if (ret != VUMP4_OK)
                return ret;
            if (saiz->matched_saio == NULL)
                return VUMP4_ERR_INTERNAL;
        }

        ret = vump4_calc_saio_offset(ctx, traf->tfhd, traf->trun_head, trun,
                                     saiz, saiz->matched_saio, cur_idx, &tmp.saio_offset);
        if (ret != VUMP4_OK)
            return ret;

        if (calc_remaining != 0) {
            uint32_t idx;
            for (idx = cur_idx; idx < trun->end_sample_idx; idx++) {
                uint8_t sz = 0;
                if (idx == 0)
                    return VUMP4_ERR_INVALID_ARG;
                if (idx <= saiz->sample_count) {
                    sz = saiz->default_sample_info_size;
                    if (sz == 0)
                        sz = saiz->sample_info_sizes[idx - 1];
                }
                tmp.saiz_remaining_bytes += sz;
            }
        }
    }

    *out_dts = cur_dts;
    *out_sample = tmp;
    return VUMP4_OK;
}

/* 0x81005ef8 */
int vump4_find_sync_sample_time(VuMp4Context *ctx, VuMp4MediaSeg *seg, uint64_t target_time,
                                int inclusive, int forward, uint64_t *out_dts)
{
    uint64_t dts = target_time;
    VuMp4SampleOut sample;
    int ret;

    if (ctx == NULL || seg == NULL || out_dts == NULL)
        return VUMP4_ERR_INVALID_ARG;

    if (inclusive == 0) {
        if (target_time == 0)
            return VUMP4_ERR_INVALID_ARG;
        dts = target_time - 1;
    }

    while (1) {
        ret = vump4_find_sample_by_time(ctx, seg, dts, 1, 0, &dts, &sample);
        if (ret != VUMP4_OK)
            return ret;
        if (sample.is_sync != 0) {
            *out_dts = dts;
            return VUMP4_OK;
        }
        if (forward != 0)
            dts += sample.duration;
        else
            dts -= 1;
    }
}

/* 0x81005fc2 */
int vump4_check_cur_sample_state(VuMp4MediaSeg *seg)
{
    VuMp4TrunNode *trun;

    if (seg == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (seg->cur_moof == NULL)
        return VUMP4_ERR_UNSUPPORTED;
    if (seg->cur_moof->traf == NULL)
        return VUMP4_ERR_UNSUPPORTED;
    trun = seg->cur_moof->traf->cur_trun;
    if (trun == NULL)
        return VUMP4_ERR_UNSUPPORTED;
    if (trun->start_sample_idx == 0)
        return VUMP4_ERR_UNSUPPORTED;
    if (trun->end_sample_idx == 0)
        return VUMP4_ERR_UNSUPPORTED;
    if (trun->cur_sample_idx == 0)
        return VUMP4_ERR_UNSUPPORTED;
    if (trun->cur_sample_idx < trun->start_sample_idx)
        return VUMP4_ERR_INTERNAL;
    return VUMP4_OK;
}

/* 0x81005ff8 */
int vump4_remove_init_seg(VuMp4Parser *parser, uint32_t id)
{
    VuMp4InitSeg *head;
    VuMp4InitSeg *tail;

    if (parser == NULL)
        return VUMP4_ERR_INVALID_ARG;

    head = parser->init_head;
    tail = parser->init_tail;

    if (id != 0) {
        VuMp4InitSeg *prev = NULL;
        VuMp4InitSeg *cur = head;
        while (cur != NULL && cur->id != id) {
            prev = cur;
            cur = cur->next;
        }
        if (cur != NULL) {
            if (cur == head) {
                head = cur->next;
                if (head == NULL)
                    tail = NULL;
            } else {
                if (cur == tail)
                    tail = prev;
                if (prev == NULL)
                    return VUMP4_ERR_INTERNAL;
                prev->next = cur->next;
            }
            cur->next = NULL;
            vump4_free_init_seg_list(parser->ctx, cur);
        }
    } else {
        vump4_free_init_seg_list(parser->ctx, head);
        head = NULL;
        tail = NULL;
    }

    parser->init_head = head;
    parser->init_tail = tail;
    return VUMP4_OK;
}

/* 0x81006080 */
int vump4_remove_media_seg(VuMp4Parser *parser, uint32_t id)
{
    VuMp4MediaSeg *head;
    VuMp4MediaSeg *tail;

    if (parser == NULL)
        return VUMP4_ERR_INVALID_ARG;

    head = parser->media_head;
    tail = parser->media_tail;

    if (id != 0) {
        VuMp4MediaSeg *prev = NULL;
        VuMp4MediaSeg *cur = head;
        while (cur != NULL && cur->id != id) {
            prev = cur;
            cur = cur->next;
        }
        if (cur != NULL) {
            if (cur == head) {
                head = cur->next;
                if (head == NULL)
                    tail = NULL;
            } else {
                if (cur == tail)
                    tail = prev;
                if (prev == NULL)
                    return VUMP4_ERR_INTERNAL;
                prev->next = cur->next;
            }
            cur->next = NULL;
            vump4_free_media_seg_list(parser->ctx, cur);
        }
    } else {
        vump4_free_media_seg_list(parser->ctx, head);
        head = NULL;
        tail = NULL;
    }

    parser->media_head = head;
    parser->media_tail = tail;
    return VUMP4_OK;
}

/* 0x810068b4 */
int vump4_parse_init_seg(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4InitBody *out)
{
    int ret = VUMP4_OK;
    void *compat_buf = NULL;
    uint64_t pos = 0;
    VuMp4BoxHeader hdr;
    VuMp4FtypRaw ftyp_raw;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            break;

        if (hdr.type == FOURCC_FTYP) {
            if (out->ftyp_range.offset == 0) {
                ret = vump4_parse_ftyp(ctx, io, hdr.payload_offset, hdr.payload_size, &ftyp_raw);
                if (ret != VUMP4_OK)
                    break;
                ret = vump4_io_read_alloc(ctx, io, ftyp_raw.compat_offset, ftyp_raw.compat_size, &compat_buf);
                if (ret != VUMP4_OK)
                    break;
                out->major_brand = ftyp_raw.major_brand;
                out->minor_version = ftyp_raw.minor_version;
                out->compat_brands = (uint32_t *)compat_buf;
                compat_buf = NULL;
                out->compat_brands_size = ftyp_raw.compat_size;
                vump4_memcpy(ctx, &out->ftyp_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
            }
        } else if (hdr.type == FOURCC_MOOV) {
            if (out->moov.payload_range.offset == 0) {
                ret = vump4_parse_moov(ctx, io, hdr.payload_offset, hdr.payload_size, &out->moov);
                if (ret != VUMP4_OK)
                    break;
                vump4_memcpy(ctx, &out->moov.box_range, sizeof(VuMp4Range), &hdr.box_offset, sizeof(VuMp4Range));
                vump4_memcpy(ctx, &out->moov.payload_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
            }
        }

        pos += hdr.box_size;
    }

cleanup:
    vump4_pool_free(ctx, compat_buf);
    return ret;
}

/* 0x81006ab8 */
int vump4_parse_moov(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4MoovInfo *out)
{
    int ret = VUMP4_OK;
    VuMp4Track *trak = NULL;
    VuMp4PsshNode *pssh = NULL;
    uint64_t pos = 0;
    uint64_t mvex_seen = 0;
    int box_idx = 0;
    int last_free_idx = 0;
    VuMp4Range free_ranges[2];
    VuMp4BoxHeader hdr;
    VuMp4MvhdRaw mvhd_raw;
    VuMp4PsshRaw pssh_raw;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            goto cleanup;

        box_idx++;
        switch (hdr.type) {
        case FOURCC_TRAK:
            if (out->trak_head == NULL) {
                trak = (VuMp4Track *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4Track));
                if (trak == NULL) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto cleanup;
                }
                ret = vump4_parse_trak(ctx, io, hdr.payload_offset, hdr.payload_size, trak);
                if (ret != VUMP4_OK)
                    goto cleanup;
                vump4_memcpy(ctx, &trak->box_range, sizeof(VuMp4Range), &hdr.box_offset, sizeof(VuMp4Range));
                vump4_memcpy(ctx, &trak->payload_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
                trak->next = NULL;
                if (out->trak_head != NULL) {
                    out->trak_tail->next = trak;
                    out->trak_tail = out->trak_tail->next;
                } else {
                    out->trak_head = trak;
                    out->trak_tail = trak;
                }
                trak = NULL;
            }
            break;

        case FOURCC_PSSH:
            pssh = (VuMp4PsshNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4PsshNode));
            if (pssh == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_pssh(ctx, io, hdr.payload_offset, hdr.payload_size, &pssh_raw);
            if (ret != VUMP4_OK)
                goto cleanup;
            vump4_memcpy(ctx, pssh->system_id, 16, pssh_raw.system_id, 16);
            vump4_memcpy(ctx, &pssh->data_range, sizeof(VuMp4Range), &pssh_raw.data_offset, sizeof(VuMp4Range));
            vump4_memcpy(ctx, &pssh->box_range, sizeof(VuMp4Range), &hdr.box_offset, sizeof(VuMp4Range));
            vump4_memcpy(ctx, &pssh->payload_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
            pssh->next = NULL;
            if (out->pssh_head != NULL) {
                out->pssh_tail->next = pssh;
                out->pssh_tail = out->pssh_tail->next;
            } else {
                out->pssh_head = pssh;
                out->pssh_tail = pssh;
            }
            pssh = NULL;
            break;

        case FOURCC_MVHD:
            if (out->mvhd_range.offset == 0) {
                ret = vump4_parse_mvhd(ctx, io, hdr.payload_offset, hdr.payload_size, &mvhd_raw);
                if (ret != VUMP4_OK)
                    goto cleanup;
                out->mvhd_creation_time = mvhd_raw.creation_time;
                out->mvhd_modification_time = mvhd_raw.modification_time;
                out->mvhd_timescale = mvhd_raw.timescale;
                out->mvhd_duration = mvhd_raw.duration;
                out->mvhd_rate = mvhd_raw.rate;
                out->mvhd_volume = mvhd_raw.volume;
                vump4_memcpy(ctx, out->mvhd_matrix, sizeof(out->mvhd_matrix), mvhd_raw.matrix, sizeof(mvhd_raw.matrix));
                out->mvhd_next_track_id = mvhd_raw.next_track_id;
                vump4_memcpy(ctx, &out->mvhd_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
            }
            break;

        case FOURCC_MVEX:
            if (mvex_seen == 0) {
                ret = vump4_parse_mvex(ctx, io, hdr.payload_offset, hdr.payload_size, out);
                if (ret != VUMP4_OK)
                    goto cleanup;
                mvex_seen = hdr.payload_offset;
            }
            break;

        case FOURCC_FREE:
            vump4_memset(ctx, free_ranges, 0, sizeof(free_ranges));
            vump4_memcpy(ctx, &free_ranges[0], sizeof(VuMp4Range), &hdr.box_offset, sizeof(VuMp4Range));
            vump4_memcpy(ctx, &free_ranges[1], sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
            last_free_idx = box_idx;
            break;

        default:
            break;
        }

        pos += hdr.box_size;
    }

    if (last_free_idx != 0 && box_idx == last_free_idx) {
        vump4_memcpy(ctx, &out->free_box_range, sizeof(free_ranges), free_ranges, sizeof(free_ranges));
    }

cleanup:
    vump4_free_track_list(ctx, trak);
    vump4_free_pssh_list(ctx, pssh);
    return ret;
}

/* 0x81006ee4 */
int vump4_parse_media_seg(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                          uint32_t track_id, uint32_t init_id, VuMp4TrexNode *trex_head, VuMp4MediaSeg *out)
{
    int ret = VUMP4_OK;
    VuMp4MediaSeg *seg = NULL;
    void *compat_buf = NULL;
    VuMp4SidxNode *sidx = NULL;
    VuMp4SsixNode *ssix = NULL;
    VuMp4MoofNode *moof = NULL;
    VuMp4SidxNode **sidx_tail;
    VuMp4SsixNode **ssix_tail;
    VuMp4MoofNode **moof_tail;
    uint32_t sidx_cnt = 0;
    uint32_t ssix_cnt = 0;
    uint64_t pos = 0;
    VuMp4BoxHeader hdr;
    VuMp4FtypRaw styp_raw;

    if (ctx == NULL || io == NULL || track_id == 0 || init_id == 0 || trex_head == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    seg = (VuMp4MediaSeg *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4MediaSeg));
    if (seg == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    sidx_tail = &seg->sidx_head;
    ssix_tail = &seg->ssix_head;
    moof_tail = &seg->moof_head;

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            goto cleanup;

        switch (hdr.type) {
        case FOURCC_STYP:
            if (seg->styp_range.offset == 0) {
                ret = vump4_parse_ftyp(ctx, io, hdr.payload_offset, hdr.payload_size, &styp_raw);
                if (ret != VUMP4_OK)
                    goto cleanup;
                ret = vump4_io_read_alloc(ctx, io, styp_raw.compat_offset, styp_raw.compat_size, &compat_buf);
                if (ret != VUMP4_OK)
                    goto cleanup;
                seg->major_brand = styp_raw.major_brand;
                seg->minor_version = styp_raw.minor_version;
                seg->compat_brands = (uint32_t *)compat_buf;
                compat_buf = NULL;
                seg->compat_brands_size = styp_raw.compat_size;
                seg->styp_range.offset = hdr.payload_offset;
                seg->styp_range.size = hdr.payload_size;
            }
            break;

        case FOURCC_SIDX:
            sidx_cnt++;
            sidx = (VuMp4SidxNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SidxNode));
            if (sidx == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_sidx(ctx, io, hdr.payload_offset, hdr.payload_size, sidx);
            if (ret != VUMP4_OK)
                goto cleanup;
            sidx->box_range.offset = hdr.box_offset;
            sidx->box_range.size = hdr.box_size;
            sidx->payload_range.offset = hdr.payload_offset;
            sidx->payload_range.size = hdr.payload_size;
            if (*sidx_tail == NULL) {
                *sidx_tail = sidx;
            } else {
                (*sidx_tail)->next = sidx;
                sidx_tail = &(*sidx_tail)->next;
            }
            sidx = NULL;
            break;

        case FOURCC_SSIX:
            ssix_cnt++;
            ssix = (VuMp4SsixNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SsixNode));
            if (ssix == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_ssix(ctx, io, hdr.payload_offset, hdr.payload_size, ssix);
            if (ret != VUMP4_OK)
                goto cleanup;
            ssix->ssix_index = ssix_cnt;
            ssix->sidx_index = sidx_cnt;
            if (*ssix_tail == NULL) {
                *ssix_tail = ssix;
            } else {
                (*ssix_tail)->next = ssix;
                ssix_tail = &(*ssix_tail)->next;
            }
            ssix = NULL;
            break;

        case FOURCC_MOOF:
            moof = (VuMp4MoofNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4MoofNode));
            if (moof == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_moof(ctx, io, hdr.payload_offset, hdr.payload_size,
                                   track_id, hdr.box_offset, trex_head, moof);
            if (ret != VUMP4_OK)
                goto cleanup;
            moof->box_range.offset = hdr.box_offset;
            moof->box_range.size = hdr.box_size;
            moof->payload_range.offset = hdr.payload_offset;
            moof->payload_range.size = hdr.payload_size;
            if (*moof_tail == NULL) {
                *moof_tail = moof;
            } else {
                (*moof_tail)->next = moof;
                moof_tail = &(*moof_tail)->next;
            }
            moof = NULL;
            break;

        default:
            break;
        }

        pos += hdr.box_size;
    }

    *out = *seg;
    vump4_pool_free(ctx, seg);
    seg = NULL;

cleanup:
    if (ctx != NULL) {
        vump4_pool_free(ctx, compat_buf);
        vump4_free_sidx_list(ctx, sidx);
        vump4_free_ssix_list(ctx, ssix);
        vump4_free_moof_list(ctx, moof);
        vump4_free_media_seg_list(ctx, seg);
    }
    return ret;
}

/* 0x81007308 */
int vump4_parse_mvex(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4MoovInfo *moov)
{
    int ret = VUMP4_OK;
    VuMp4TrexNode *trex = NULL;
    uint64_t pos = 0;
    uint64_t leva_seen = 0;
    VuMp4BoxHeader hdr;
    VuMp4MehdRaw mehd_raw;
    VuMp4TrexRaw trex_raw;
    VuMp4LevaBox leva_box;

    if (ctx == NULL || io == NULL || moov == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            break;

        if (hdr.type == FOURCC_TREX) {
            trex = (VuMp4TrexNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4TrexNode));
            if (trex == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                break;
            }
            ret = vump4_parse_trex(ctx, io, hdr.payload_offset, hdr.payload_size, &trex_raw);
            if (ret != VUMP4_OK)
                break;
            trex->track_id = trex_raw.track_id;
            trex->default_sample_desc_index = trex_raw.default_sample_desc_index;
            trex->default_sample_duration = trex_raw.default_sample_duration;
            trex->default_sample_size = trex_raw.default_sample_size;
            trex->default_sample_flags = trex_raw.default_sample_flags;
            vump4_memcpy(ctx, &trex->range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
            trex->next = NULL;
            if (moov->trex_head != NULL) {
                moov->trex_tail->next = trex;
                moov->trex_tail = moov->trex_tail->next;
            } else {
                moov->trex_head = trex;
                moov->trex_tail = trex;
            }
            trex = NULL;
        } else if (hdr.type == FOURCC_MEHD) {
            if (moov->mehd_range.offset == 0) {
                ret = vump4_parse_mehd(ctx, io, hdr.payload_offset, hdr.payload_size, &mehd_raw);
                if (ret != VUMP4_OK)
                    break;
                moov->mehd_duration = mehd_raw.fragment_duration;
                vump4_memcpy(ctx, &moov->mehd_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
            }
        } else if (hdr.type == FOURCC_LEVA) {
            if (leva_seen == 0) {
                ret = vump4_parse_leva(ctx, io, hdr.payload_offset, hdr.payload_size, &leva_box);
                if (ret != VUMP4_OK)
                    break;
                moov->leva_head = leva_box.head;
                moov->leva_tail = leva_box.tail;
                leva_seen = hdr.payload_offset;
            }
        }

        pos += hdr.box_size;
    }

cleanup:
    vump4_free_trex_list(ctx, trex);
    return ret;
}

/* 0x8100756c */
int vump4_parse_sidx(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SidxNode *out)
{
    int ret = VUMP4_OK;
    VuMp4SidxNode *node = NULL;
    uint8_t *hdr_buf = NULL;
    uint32_t version_flags = 0;
    uint32_t version = 0;
    uint32_t hdr_len;
    uint64_t bytes_read = 0;
    uint64_t consumed;
    uint16_t parsed = 0;
    uint8_t ref_buf[12];

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    node = (VuMp4SidxNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SidxNode));
    if (node == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &version_flags);
    if (ret != VUMP4_OK)
        goto cleanup;

    version = (version_flags >> 24) & 0xFF;
    if (version >= 2) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    hdr_len = (version == 0) ? 20 : 28;
    if (size < (uint64_t)hdr_len + 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    hdr_buf = (uint8_t *)vump4_pool_alloc(ctx, 1, (uint64_t)hdr_len);
    if (hdr_buf == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_read(ctx, io, hdr_buf, (uint64_t)hdr_len, &bytes_read);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (bytes_read != hdr_len) {
        ret = VUMP4_ERR_IO;
        goto cleanup;
    }

    consumed = bytes_read + 4;
    node->reference_id = vump4_be32(hdr_buf);
    node->timescale = vump4_be32(hdr_buf + 4);
    if (version != 0) {
        node->earliest_presentation_time = vump4_be64(hdr_buf + 8);
        node->first_offset = vump4_be64(hdr_buf + 16);
        node->reference_count = vump4_be16(hdr_buf + 26);
    } else {
        node->earliest_presentation_time = vump4_be32(hdr_buf + 8);
        node->first_offset = vump4_be32(hdr_buf + 12);
        node->reference_count = vump4_be16(hdr_buf + 18);
    }

    node->references = (VuMp4SidxRef *)vump4_pool_alloc(ctx, 1, (uint64_t)node->reference_count * sizeof(VuMp4SidxRef));
    if (node->references == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    for (parsed = 0; parsed < node->reference_count; parsed++) {
        if (size < consumed + 12)
            break;
        ret = vump4_io_read(ctx, io, ref_buf, 12, &bytes_read);
        if (ret != VUMP4_OK)
            goto cleanup;
        if (bytes_read != 12) {
            ret = VUMP4_ERR_IO;
            goto cleanup;
        }
        node->references[parsed].type_and_size = vump4_be32(ref_buf);
        node->references[parsed].subsegment_duration = vump4_be32(ref_buf + 4);
        node->references[parsed].sap_word = vump4_be32(ref_buf + 8);
        consumed += 12;
    }

    node->reference_count = parsed;
    *out = *node;
    vump4_pool_free(ctx, node);
    node = NULL;

cleanup:
    if (ctx != NULL) {
        vump4_free_sidx_list(ctx, node);
        vump4_pool_free(ctx, hdr_buf);
    }
    return ret;
}

/* 0x81007ab8 */
int vump4_parse_ssix(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SsixNode *out)
{
    int ret = VUMP4_OK;
    VuMp4SsixNode *node = NULL;
    uint32_t version_flags = 0;
    uint64_t consumed = 8;
    uint64_t bytes_read = 0;
    uint32_t i;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    node = (VuMp4SsixNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SsixNode));
    if (node == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &version_flags);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (((version_flags >> 24) & 0xFF) != 0) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &node->subsegment_count);
    if (ret != VUMP4_OK)
        goto cleanup;

    node->alloc_count = node->subsegment_count;
    node->subsegments = (VuMp4SsixSubseg *)vump4_pool_alloc(ctx, 1, node->subsegment_count * sizeof(VuMp4SsixSubseg));

    for (i = 0; i < node->subsegment_count; i++) {
        VuMp4SsixSubseg *sub = &node->subsegments[i];
        if (size < consumed + 4) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be32(ctx, io, &sub->range_count);
        if (ret != VUMP4_OK)
            goto cleanup;
        consumed += 4;

        ret = vump4_clamp_count(size - consumed, 4, sub->range_count, &sub->range_count);
        if (ret != VUMP4_OK)
            goto cleanup;

        if (sub->range_count != 0) {
            uint64_t byte_len = (uint64_t)sub->range_count * 4;
            uint32_t *range;
            uint64_t pos;
            sub->ranges = (uint32_t *)vump4_pool_alloc(ctx, 1, byte_len);
            if (sub->ranges == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_io_read(ctx, io, sub->ranges, byte_len, &bytes_read);
            if (ret != VUMP4_OK)
                goto cleanup;
            if (bytes_read != byte_len) {
                ret = VUMP4_ERR_IO;
                goto cleanup;
            }
            consumed += bytes_read;
            range = sub->ranges;
            for (pos = 0; pos < bytes_read; pos += 4) {
                *range = __builtin_rev(*range);
                range++;
            }
        }
    }

    node->subsegment_count = i;
    *out = *node;
    vump4_pool_free(ctx, node);
    node = NULL;

cleanup:
    if (ctx != NULL)
        vump4_free_ssix_list(ctx, node);
    return ret;
}

/* 0x81007d44 */
int vump4_parse_tfhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Tfhd *out)
{
    int ret = VUMP4_OK;
    VuMp4Tfhd *tfhd = NULL;
    uint64_t consumed = 8;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    tfhd = (VuMp4Tfhd *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4Tfhd));
    if (tfhd == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &tfhd->version_flags);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (((tfhd->version_flags >> 24) & 0xFF) != 0) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &tfhd->track_id);
    if (ret != VUMP4_OK)
        goto cleanup;

    if ((tfhd->version_flags & 0x01) != 0) {
        if (size < 16) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be64(ctx, io, &tfhd->base_data_offset);
        if (ret != VUMP4_OK)
            goto cleanup;
        consumed = 16;
    }

    if ((tfhd->version_flags & 0x02) != 0) {
        if (size < consumed + 4) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be32(ctx, io, &tfhd->sample_desc_index);
        if (ret != VUMP4_OK)
            goto cleanup;
        consumed += 4;
    }

    if ((tfhd->version_flags & 0x08) != 0) {
        if (size < consumed + 4) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be32(ctx, io, &tfhd->default_sample_duration);
        if (ret != VUMP4_OK)
            goto cleanup;
        consumed += 4;
    }

    if ((tfhd->version_flags & 0x10) != 0) {
        if (size < consumed + 4) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be32(ctx, io, &tfhd->default_sample_size);
        if (ret != VUMP4_OK)
            goto cleanup;
        consumed += 4;
    }

    if ((tfhd->version_flags & 0x20) != 0) {
        if (size < consumed + 4) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be32(ctx, io, &tfhd->default_sample_flags);
        if (ret != VUMP4_OK)
            goto cleanup;
    }

    *out = *tfhd;
    vump4_pool_free(ctx, tfhd);
    tfhd = NULL;

cleanup:
    if (ctx != NULL)
        vump4_pool_free(ctx, tfhd);
    return ret;
}

/* 0x81007fca */
int vump4_parse_traf_header(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4TrafNode *out)
{
    int ret = VUMP4_OK;
    VuMp4TrafNode *traf = NULL;
    VuMp4Tfhd *tfhd = NULL;
    VuMp4Tfdt *tfdt = NULL;
    int got_tfhd = 0;
    int got_tfdt = 0;
    uint64_t pos = 0;
    VuMp4BoxHeader hdr;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    traf = (VuMp4TrafNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4TrafNode));
    if (traf == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            goto cleanup;

        switch (hdr.type) {
        case FOURCC_TFHD:
            if (traf->tfhd == NULL) {
                tfhd = (VuMp4Tfhd *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4Tfhd));
                if (tfhd == NULL) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto cleanup;
                }
                ret = vump4_parse_tfhd(ctx, io, hdr.payload_offset, hdr.payload_size, tfhd);
                if (ret != VUMP4_OK)
                    goto cleanup;
                traf->tfhd = tfhd;
                tfhd = NULL;
                got_tfhd = 1;
            }
            break;
        case FOURCC_TFDT:
            if (traf->tfdt == NULL) {
                tfdt = (VuMp4Tfdt *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4Tfdt));
                if (tfdt == NULL) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto cleanup;
                }
                ret = vump4_parse_tfdt(ctx, io, hdr.payload_offset, hdr.payload_size, tfdt);
                if (ret != VUMP4_OK)
                    goto cleanup;
                traf->tfdt = tfdt;
                tfdt = NULL;
                got_tfdt = 1;
            }
            break;
        default:
            break;
        }

        pos += hdr.box_size;
        if (got_tfhd != 0 && got_tfdt != 0)
            break;
    }

    *out = *traf;
    vump4_pool_free(ctx, traf);
    traf = NULL;

cleanup:
    if (ctx != NULL) {
        vump4_pool_free(ctx, tfhd);
        vump4_pool_free(ctx, tfdt);
        vump4_free_traf_list(ctx, traf);
    }
    return ret;
}

/* 0x8100822c */
int vump4_parse_subs(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SubsBox *out)
{
    int ret = VUMP4_OK;
    VuMp4SubsBox *box = NULL;
    uint32_t version_flags = 0;
    uint32_t version = 0;
    uint32_t sub_item_bytes;
    uint64_t consumed = 8;
    uint64_t bytes_read = 0;
    uint32_t parsed = 0;
    uint8_t entry_hdr[6];
    uint8_t sub_raw[10];

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    box = (VuMp4SubsBox *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SubsBox));
    if (box == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &version_flags);
    if (ret != VUMP4_OK)
        goto cleanup;

    version = (version_flags >> 24) & 0xFF;
    if (version >= 2) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    sub_item_bytes = (version == 1) ? 10 : 8;
    if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &box->entry_count);
    if (ret != VUMP4_OK)
        goto cleanup;

    box->alloc_count = box->entry_count;
    box->entries = (VuMp4SubsEntry *)vump4_pool_alloc(ctx, 1, (uint64_t)box->entry_count * sizeof(VuMp4SubsEntry));
    if (box->entries == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    for (parsed = 0; parsed < box->entry_count; parsed++) {
        VuMp4SubsEntry *ent = &box->entries[parsed];
        uint32_t sub_cnt;
        uint32_t j;

        if (size < consumed + 6)
            break;

        ret = vump4_io_read(ctx, io, entry_hdr, 6, &bytes_read);
        if (ret != VUMP4_OK)
            goto cleanup;
        if (bytes_read != 6) {
            ret = VUMP4_ERR_IO;
            goto cleanup;
        }
        consumed += 6;

        ent->sample_delta = vump4_be32(entry_hdr);
        sub_cnt = vump4_be16(entry_hdr + 4);
        ret = vump4_clamp_count(size - consumed, sub_item_bytes, sub_cnt, &sub_cnt);
        if (ret != VUMP4_OK)
            goto cleanup;

        ent->subsample_count = (uint16_t)sub_cnt;
        if (ent->subsample_count != 0) {
            ent->subsamples = (VuMp4SubsSubsample *)vump4_pool_alloc(
                ctx, 1, (uint64_t)ent->subsample_count * sizeof(VuMp4SubsSubsample));
            if (ent->subsamples == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            for (j = 0; j < ent->subsample_count; j++) {
                ret = vump4_io_read(ctx, io, sub_raw, (uint64_t)sub_item_bytes, &bytes_read);
                if (ret != VUMP4_OK)
                    goto cleanup;
                if (bytes_read != sub_item_bytes) {
                    ret = VUMP4_ERR_IO;
                    goto cleanup;
                }
                consumed += bytes_read;
                if (version == 1) {
                    ent->subsamples[j].subsample_size = vump4_be32(sub_raw);
                    ent->subsamples[j].subsample_priority = sub_raw[4];
                    ent->subsamples[j].discardable = sub_raw[5];
                } else {
                    ent->subsamples[j].subsample_size = vump4_be16(sub_raw);
                    ent->subsamples[j].subsample_priority = sub_raw[2];
                    ent->subsamples[j].discardable = sub_raw[3];
                }
            }
        }
    }

    box->entry_count = parsed;
    *out = *box;
    vump4_pool_free(ctx, box);
    box = NULL;

cleanup:
    if (ctx != NULL)
        vump4_free_subs_box(ctx, box);
    return ret;
}

/* 0x81008560 */
int vump4_parse_saio(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SaioNode *out)
{
    int ret = VUMP4_OK;
    VuMp4SaioNode *node = NULL;
    uint32_t version;
    uint32_t item_size;
    uint64_t consumed = 4;
    uint64_t bytes_read = 0;
    uint8_t aux_buf[8];

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    node = (VuMp4SaioNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SaioNode));
    if (node == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &node->version_flags);
    if (ret != VUMP4_OK)
        goto cleanup;

    version = (node->version_flags >> 24) & 0xFF;
    if (version >= 2) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    item_size = (version == 0) ? 4 : 8;
    if ((node->version_flags & 1) != 0) {
        if (size < 12) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read(ctx, io, aux_buf, 8, &bytes_read);
        if (ret != VUMP4_OK)
            goto cleanup;
        if (bytes_read != 8) {
            ret = VUMP4_ERR_IO;
            goto cleanup;
        }
        node->aux_info_type = vump4_be32(aux_buf);
        node->aux_info_type_param = vump4_be32(aux_buf + 4);
        consumed = 12;
    }

    if (size < consumed + 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &node->entry_count);
    if (ret != VUMP4_OK)
        goto cleanup;
    consumed += 4;

    ret = vump4_clamp_count(size - consumed, item_size, node->entry_count, &node->entry_count);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (node->entry_count != 0) {
        uint32_t i;
        node->offsets = (uint64_t *)vump4_pool_alloc(ctx, 1, (uint64_t)node->entry_count * sizeof(uint64_t));
        if (node->offsets == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto cleanup;
        }
        for (i = 0; i < node->entry_count; i++) {
            if (version != 0) {
                ret = vump4_io_read_be64(ctx, io, &node->offsets[i]);
                if (ret != VUMP4_OK)
                    goto cleanup;
            } else {
                uint32_t short_offset = 0;
                ret = vump4_io_read_be32(ctx, io, &short_offset);
                if (ret != VUMP4_OK)
                    goto cleanup;
                node->offsets[i] = short_offset;
            }
        }
    }

    *out = *node;
    vump4_pool_free(ctx, node);
    node = NULL;

cleanup:
    if (ctx != NULL)
        vump4_free_saio_list(ctx, node);
    return ret;
}

/* 0x810087fc */
int vump4_parse_saiz(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SaizNode *out)
{
    int ret = VUMP4_OK;
    VuMp4SaizNode *node = NULL;
    uint64_t consumed = 4;
    uint64_t bytes_read = 0;
    uint32_t clamped_tmp = 0;
    uint8_t aux_buf[8];

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    node = (VuMp4SaizNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SaizNode));
    if (node == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &node->version_flags);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (((node->version_flags >> 24) & 0xFF) != 0) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    if ((node->version_flags & 1) != 0) {
        if (size < 12) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read(ctx, io, aux_buf, 8, &bytes_read);
        if (ret != VUMP4_OK)
            goto cleanup;
        if (bytes_read != 8) {
            ret = VUMP4_ERR_IO;
            goto cleanup;
        }
        node->aux_info_type = vump4_be32(aux_buf);
        node->aux_info_type_param = vump4_be32(aux_buf + 4);
        consumed = 12;
    }

    if (size < consumed + 1) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read(ctx, io, &node->default_sample_info_size, 1, &bytes_read);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (bytes_read != 1) {
        ret = VUMP4_ERR_IO;
        goto cleanup;
    }

    if (size < consumed + 5) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &node->sample_count);
    if (ret != VUMP4_OK)
        goto cleanup;
    consumed += 5;

    if (node->default_sample_info_size == 0) {
        ret = vump4_clamp_count(size - consumed, 1, node->sample_count, &clamped_tmp);
        if (ret != VUMP4_OK)
            goto cleanup;
    }

    if (node->default_sample_info_size == 0 && node->sample_count != 0) {
        node->sample_info_sizes = (uint8_t *)vump4_pool_alloc(ctx, 1, (uint64_t)node->sample_count);
        if (node->sample_info_sizes == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto cleanup;
        }
        ret = vump4_io_read(ctx, io, node->sample_info_sizes, (uint64_t)node->sample_count, &bytes_read);
        if (ret != VUMP4_OK)
            goto cleanup;
        if (bytes_read != node->sample_count) {
            ret = VUMP4_ERR_IO;
            goto cleanup;
        }
    }

    *out = *node;
    vump4_pool_free(ctx, node);
    node = NULL;

cleanup:
    if (ctx != NULL)
        vump4_free_saiz_list(ctx, node);
    return ret;
}

/* 0x81008aec */
int vump4_parse_sbgp(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SbgpNode *out)
{
    int ret = VUMP4_OK;
    VuMp4SbgpNode *node = NULL;
    uint32_t version;
    uint64_t consumed = 12;
    uint64_t bytes_read = 0;
    uint32_t next_start = 1;
    uint32_t i;
    uint8_t ent_buf[8];

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    node = (VuMp4SbgpNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SbgpNode));
    if (node == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &node->version_flags);
    if (ret != VUMP4_OK)
        goto cleanup;

    version = (node->version_flags >> 24) & 0xFF;
    if (version >= 2) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &node->grouping_type);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (version == 1) {
        if (size < 12) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be32(ctx, io, &node->grouping_type_param);
        if (ret != VUMP4_OK)
            goto cleanup;
        consumed = 16;
    }

    if (size < consumed) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &node->entry_count);
    if (ret != VUMP4_OK)
        goto cleanup;

    ret = vump4_clamp_count(size - consumed, 8, node->entry_count, &node->entry_count);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (node->entry_count != 0) {
        node->entries = (VuMp4SbgpEntry *)vump4_pool_alloc(ctx, 1, (uint64_t)node->entry_count * sizeof(VuMp4SbgpEntry));
        if (node->entries == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto cleanup;
        }
        for (i = 0; i < node->entry_count; i++) {
            if (size < consumed + 8) {
                ret = VUMP4_ERR_FORMAT;
                goto cleanup;
            }
            ret = vump4_io_read(ctx, io, ent_buf, 8, &bytes_read);
            if (ret != VUMP4_OK)
                goto cleanup;
            if (bytes_read != 8) {
                ret = VUMP4_ERR_IO;
                goto cleanup;
            }
            node->entries[i].start_sample = next_start;
            node->entries[i].sample_count = vump4_be32(ent_buf);
            node->entries[i].group_desc_index = vump4_be32(ent_buf + 4);
            next_start += node->entries[i].sample_count;
            consumed += 8;
        }
    }

    *out = *node;
    vump4_pool_free(ctx, node);
    node = NULL;

cleanup:
    if (ctx != NULL)
        vump4_free_sbgp_list(ctx, node);
    return ret;
}

/* 0x81008db8 */
int vump4_parse_traf_body(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4TrafNode *io_traf)
{
    int ret = VUMP4_OK;
    VuMp4TrafNode *traf = NULL;
    VuMp4TrunNode *trun = NULL;
    VuMp4SbgpNode *sbgp = NULL;
    VuMp4SgpdNode *sgpd = NULL;
    VuMp4SaizNode *saiz = NULL;
    VuMp4SaioNode *saio = NULL;
    uint32_t *senc = NULL;
    VuMp4SubsBox *subs = NULL;
    VuMp4TrunNode **trun_tail;
    VuMp4SbgpNode **sbgp_tail;
    VuMp4SgpdNode **sgpd_tail;
    VuMp4SaizNode **saiz_tail;
    VuMp4SaioNode **saio_tail;
    uint32_t next_trun_idx = 1;
    uint64_t pos = 0;
    VuMp4BoxHeader hdr;

    if (ctx == NULL || io == NULL || io_traf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    traf = (VuMp4TrafNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4TrafNode));
    if (traf == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    *traf = *io_traf;
    trun_tail = &traf->trun_head;
    sbgp_tail = &traf->sbgp_head;
    sgpd_tail = &traf->sgpd_head;
    saiz_tail = &traf->saiz_head;
    saio_tail = &traf->saio_head;

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            goto cleanup;

        switch (hdr.type) {
        case FOURCC_TRUN:
            trun = (VuMp4TrunNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4TrunNode));
            if (trun == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_trun(ctx, io, hdr.payload_offset, hdr.payload_size, trun);
            if (ret != VUMP4_OK)
                goto cleanup;
            trun->trun_index = next_trun_idx++;
            if (*trun_tail == NULL) {
                *trun_tail = trun;
            } else {
                (*trun_tail)->next = trun;
                trun_tail = &(*trun_tail)->next;
            }
            trun = NULL;
            break;

        case FOURCC_SBGP:
            sbgp = (VuMp4SbgpNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SbgpNode));
            if (sbgp == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_sbgp(ctx, io, hdr.payload_offset, hdr.payload_size, sbgp);
            if (ret != VUMP4_OK)
                goto cleanup;
            if (*sbgp_tail == NULL) {
                *sbgp_tail = sbgp;
            } else {
                (*sbgp_tail)->next = sbgp;
                sbgp_tail = &(*sbgp_tail)->next;
            }
            sbgp = NULL;
            break;

        case FOURCC_SGPD:
            sgpd = (VuMp4SgpdNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SgpdNode));
            if (sgpd == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_sgpd(ctx, io, hdr.payload_offset, hdr.payload_size, sgpd);
            if (ret != VUMP4_OK)
                goto cleanup;
            if (*sgpd_tail == NULL) {
                *sgpd_tail = sgpd;
            } else {
                (*sgpd_tail)->next = sgpd;
                sgpd_tail = &(*sgpd_tail)->next;
            }
            sgpd = NULL;
            break;

        case FOURCC_SAIZ:
            saiz = (VuMp4SaizNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SaizNode));
            if (saiz == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_saiz(ctx, io, hdr.payload_offset, hdr.payload_size, saiz);
            if (ret != VUMP4_OK)
                goto cleanup;
            if (*saiz_tail == NULL) {
                *saiz_tail = saiz;
            } else {
                (*saiz_tail)->next = saiz;
                saiz_tail = &(*saiz_tail)->next;
            }
            saiz = NULL;
            break;

        case FOURCC_SAIO:
            saio = (VuMp4SaioNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SaioNode));
            if (saio == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_saio(ctx, io, hdr.payload_offset, hdr.payload_size, saio);
            if (ret != VUMP4_OK)
                goto cleanup;
            if (*saio_tail == NULL) {
                *saio_tail = saio;
            } else {
                (*saio_tail)->next = saio;
                saio_tail = &(*saio_tail)->next;
            }
            saio = NULL;
            break;

        case FOURCC_SENC:
            if (traf->senc_version_flags == NULL) {
                senc = (uint32_t *)vump4_pool_alloc(ctx, 1, sizeof(uint32_t));
                if (senc == NULL) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto cleanup;
                }
                ret = vump4_parse_senc(ctx, io, hdr.payload_offset, hdr.payload_size, senc);
                if (ret != VUMP4_OK)
                    goto cleanup;
                traf->senc_version_flags = senc;
                senc = NULL;
            }
            break;

        case FOURCC_SUBS:
            if (traf->subs == NULL) {
                subs = (VuMp4SubsBox *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SubsBox));
                if (subs == NULL) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto cleanup;
                }
                ret = vump4_parse_subs(ctx, io, hdr.payload_offset, hdr.payload_size, subs);
                if (ret != VUMP4_OK)
                    goto cleanup;
                traf->subs = subs;
                subs = NULL;
            }
            break;

        default:
            break;
        }

        pos += hdr.box_size;
    }

    *io_traf = *traf;
    vump4_pool_free(ctx, traf);
    traf = NULL;

cleanup:
    if (ctx != NULL) {
        vump4_free_trun_list(ctx, trun);
        vump4_free_sbgp_list(ctx, sbgp);
        vump4_free_sgpd_list(ctx, sgpd);
        vump4_free_saiz_list(ctx, saiz);
        vump4_free_saio_list(ctx, saio);
        vump4_pool_free(ctx, senc);
        vump4_free_subs_box(ctx, subs);
        vump4_free_traf_list(ctx, traf);
    }
    return ret;
}

/* 0x8100937e */
int vump4_calc_prev_traf_end_offset(VuMp4Context *ctx, void *io, VuMp4TrexNode *trex,
                                    VuMp4TrafNode *prev_traf, uint64_t *out_end_offset)
{
    int ret = VUMP4_OK;
    VuMp4TrafNode *tmp_traf = NULL;
    VuMp4Tfhd *tmp_tfhd = NULL;
    VuMp4Tfdt *tmp_tfdt = NULL;
    VuMp4TrunNode *trun;
    uint64_t end_offset = 0;

    if (ctx == NULL || trex == NULL || prev_traf == NULL || out_end_offset == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    tmp_traf = (VuMp4TrafNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4TrafNode));
    if (tmp_traf == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    tmp_tfhd = (VuMp4Tfhd *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4Tfhd));
    if (tmp_tfhd == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    tmp_tfdt = (VuMp4Tfdt *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4Tfdt));
    if (tmp_tfdt == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    *tmp_tfhd = *prev_traf->tfhd;
    *tmp_tfdt = *prev_traf->tfdt;
    tmp_traf->box_range = prev_traf->box_range;
    tmp_traf->payload_range = prev_traf->payload_range;
    tmp_traf->tfhd = tmp_tfhd;
    tmp_traf->tfdt = tmp_tfdt;
    tmp_tfhd = NULL;
    tmp_tfdt = NULL;

    ret = vump4_parse_traf_body(ctx, io, tmp_traf->payload_range.offset, tmp_traf->payload_range.size, tmp_traf);
    if (ret != VUMP4_OK)
        goto cleanup;

    trun = tmp_traf->trun_head;
    while (trun != NULL) {
        ret = vump4_calc_trun_bounds(ctx, tmp_traf->tfhd, tmp_traf->tfdt, trun);
        if (ret != VUMP4_OK)
            goto cleanup;
        if (trun->next == NULL) {
            end_offset = trun->end_data_offset;
            break;
        }
        trun->next->start_sample_idx = trun->end_sample_idx;
        trun->next->start_data_offset = trun->end_data_offset;
        trun->next->start_decode_time = trun->end_decode_time;
        trun = trun->next;
    }

    *out_end_offset = end_offset;

cleanup:
    if (ctx != NULL) {
        vump4_pool_free(ctx, tmp_tfhd);
        vump4_pool_free(ctx, tmp_tfdt);
        vump4_free_traf_list(ctx, tmp_traf);
    }
    return ret;
}

/* 0x810094b8 */
int vump4_resolve_tfhd_defaults(VuMp4Context *ctx, void *io, uint64_t moof_offset,
                                VuMp4TrexNode *trex, VuMp4TrafNode *prev_traf, VuMp4Tfhd *tfhd)
{
    VuMp4Tfhd local;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || trex == NULL || tfhd == NULL)
        return VUMP4_ERR_INVALID_ARG;

    local = *tfhd;

    if ((local.version_flags & 0x01) == 0) {
        if (prev_traf != NULL && (local.version_flags & 0x20000) == 0) {
            uint64_t prev_end = 0;
            ret = vump4_calc_prev_traf_end_offset(ctx, io, trex, prev_traf, &prev_end);
            if (ret != VUMP4_OK)
                return ret;
            local.base_data_offset = prev_end;
        } else {
            local.base_data_offset = moof_offset;
        }
        local.version_flags |= 0x01;
    }

    if ((local.version_flags & 0x02) == 0) {
        local.version_flags |= 0x02;
        local.sample_desc_index = trex->default_sample_desc_index;
    }
    if ((local.version_flags & 0x08) == 0) {
        local.version_flags |= 0x08;
        local.default_sample_duration = trex->default_sample_duration;
    }
    if ((local.version_flags & 0x10) == 0) {
        local.version_flags |= 0x10;
        local.default_sample_size = trex->default_sample_size;
    }
    if ((local.version_flags & 0x20) == 0) {
        local.version_flags |= 0x20;
        local.default_sample_flags = trex->default_sample_flags;
    }

    *tfhd = local;
    return ret;
}

/* 0x810095e8 */
int vump4_parse_trak(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *out)
{
    int ret = VUMP4_OK;
    uint64_t pos = 0;
    uint64_t mdia_seen = 0;
    uint64_t edts_seen = 0;
    VuMp4BoxHeader hdr;
    VuMp4TkhdRaw tkhd_raw;

    if (ctx == NULL || io == NULL)
        return VUMP4_ERR_INVALID_ARG;

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            break;

        if (hdr.type == FOURCC_TKHD) {
            if (out->tkhd_range.offset == 0) {
                ret = vump4_parse_tkhd(ctx, io, hdr.payload_offset, hdr.payload_size, &tkhd_raw);
                if (ret != VUMP4_OK)
                    break;
                out->tkhd_version_flags = tkhd_raw.version_flags;
                out->tkhd_creation_time = tkhd_raw.creation_time;
                out->tkhd_modification_time = tkhd_raw.modification_time;
                out->track_id = tkhd_raw.track_id;
                out->tkhd_duration = tkhd_raw.duration;
                out->layer = (int16_t)tkhd_raw.layer;
                out->alternate_group = (int16_t)tkhd_raw.alternate_group;
                out->volume = (int16_t)tkhd_raw.volume;
                vump4_memcpy(ctx, out->matrix, sizeof(out->matrix), tkhd_raw.matrix, sizeof(tkhd_raw.matrix));
                out->width = tkhd_raw.width;
                out->height = tkhd_raw.height;
                vump4_memcpy(ctx, &out->tkhd_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
            }
        } else if (hdr.type == FOURCC_MDIA) {
            if (mdia_seen == 0) {
                ret = vump4_parse_mdia(ctx, io, hdr.payload_offset, hdr.payload_size, out);
                if (ret != VUMP4_OK)
                    break;
                mdia_seen = hdr.payload_offset;
            }
        } else if (hdr.type == FOURCC_EDTS) {
            if (edts_seen == 0) {
                ret = vump4_parse_edts(ctx, io, hdr.payload_offset, hdr.payload_size, out);
                if (ret != VUMP4_OK)
                    break;
                edts_seen = hdr.payload_offset;
            }
        }

        pos += hdr.box_size;
    }

    return ret;
}

/* 0x81009818 */
int vump4_parse_trun(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4TrunNode *out)
{
    int ret = VUMP4_OK;
    VuMp4TrunNode *trun = NULL;
    uint64_t consumed = 8;
    uint32_t row_bytes = 0;
    uint64_t bytes_read = 0;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    trun = (VuMp4TrunNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4TrunNode));
    if (trun == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &trun->version_flags);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (((trun->version_flags >> 24) & 0xFF) >= 2) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }
    ret = vump4_io_read_be32(ctx, io, &trun->sample_count);
    if (ret != VUMP4_OK)
        goto cleanup;

    if ((trun->version_flags & 0x01) != 0) {
        uint32_t data_offset32 = 0;
        if (size < 12) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be32(ctx, io, &data_offset32);
        if (ret != VUMP4_OK)
            goto cleanup;
        trun->data_offset = (int32_t)data_offset32;
        consumed = 12;
    }

    if ((trun->version_flags & 0x04) != 0) {
        if (size < consumed + 4) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be32(ctx, io, &trun->first_sample_flags);
        if (ret != VUMP4_OK)
            goto cleanup;
        consumed += 4;
    }

    if ((trun->version_flags & 0x100) != 0)
        row_bytes += 4;
    if ((trun->version_flags & 0x200) != 0)
        row_bytes += 4;
    if ((trun->version_flags & 0x400) != 0)
        row_bytes += 4;
    if ((trun->version_flags & 0x800) != 0)
        row_bytes += 4;

    trun->row_bytes = row_bytes;
    if (row_bytes != 0) {
        ret = vump4_clamp_count(size - consumed, row_bytes, trun->sample_count, &trun->sample_count);
        if (ret != VUMP4_OK)
            goto cleanup;

        if (trun->sample_count != 0) {
            uint64_t total_bytes = (uint64_t)trun->sample_count * (uint64_t)row_bytes;
            uint32_t i, word_count;
            trun->entries = (uint32_t *)vump4_pool_alloc(ctx, 1, total_bytes);
            if (trun->entries == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_io_read(ctx, io, trun->entries, total_bytes, &bytes_read);
            if (ret != VUMP4_OK)
                goto cleanup;
            if (bytes_read != total_bytes) {
                ret = VUMP4_ERR_IO;
                goto cleanup;
            }
            word_count = (uint32_t)(bytes_read / 4);
            for (i = 0; i < word_count; i++) {
                uint8_t *p = (uint8_t *)&trun->entries[i];
                trun->entries[i] = vump4_be32(p);
            }
        }
    }

    *out = *trun;
    vump4_pool_free(ctx, trun);
    trun = NULL;

cleanup:
    if (ctx != NULL)
        vump4_free_trun_list(ctx, trun);
    return ret;
}

/* 0x81009b50 */
int vump4_get_trun_sample(VuMp4Context *ctx, VuMp4Tfhd *tfhd, VuMp4TrunNode *trun,
                          uint32_t sample_idx_1based, VuMp4TrunSampleInfo *out)
{
    VuMp4TrunSampleInfo tmp;
    uint32_t flags;
    uint32_t *row;

    if (ctx == NULL || tfhd == NULL || trun == NULL || sample_idx_1based == 0 || out == NULL)
        return VUMP4_ERR_INVALID_ARG;

    if (sample_idx_1based > trun->sample_count)
        return VUMP4_ERR_INVALID_ARG;

    vump4_memset(ctx, &tmp, 0, sizeof(tmp));
    flags = trun->version_flags;
    tmp.size = tfhd->default_sample_size;
    tmp.duration = tfhd->default_sample_duration;
    tmp.is_sync = ((tfhd->default_sample_flags & 0x10000) == 0) ? 1 : 0;
    tmp.composition_time_offset = 0;
    tmp.is_signed_cto = (((flags >> 24) & 0xFF) != 0) ? 1 : 0;
    tmp.sample_desc_index = tfhd->sample_desc_index;

    row = trun->entries + (trun->row_bytes >> 2) * (sample_idx_1based - 1);
    if ((flags & 0x100) != 0)
        tmp.duration = *row++;
    if ((flags & 0x200) != 0)
        tmp.size = *row++;
    if ((flags & 0x400) != 0)
        tmp.is_sync = ((*row++ & 0x10000) == 0) ? 1 : 0;
    if (sample_idx_1based == 1 && (flags & 0x04) != 0)
        tmp.is_sync = ((trun->first_sample_flags & 0x10000) == 0) ? 1 : 0;
    if ((flags & 0x800) != 0)
        tmp.composition_time_offset = (int32_t)*row;

    *out = tmp;
    return VUMP4_OK;
}

/* 0x81009c8c */
int vump4_calc_trun_data_offset(VuMp4Context *ctx, VuMp4Tfhd *tfhd, VuMp4TrunNode *trun, uint64_t *out_offset)
{
    uint64_t base;

    if (ctx == NULL || tfhd == NULL || trun == NULL || out_offset == NULL)
        return VUMP4_ERR_INVALID_ARG;

    base = tfhd->base_data_offset;
    if ((trun->version_flags & 0x01) != 0) {
        if (trun->data_offset >= 0) {
            uint64_t delta = (uint32_t)trun->data_offset;
            if (~base < delta)
                return VUMP4_ERR_OVERFLOW;
            base += delta;
        } else {
            uint64_t delta = (uint32_t)(-trun->data_offset);
            if (base < delta)
                return VUMP4_ERR_OVERFLOW;
            base -= delta;
        }
    }

    *out_offset = base;
    return VUMP4_OK;
}

/* 0x81009d00 */
int vump4_calc_trun_bounds(VuMp4Context *ctx, VuMp4Tfhd *tfhd, VuMp4Tfdt *tfdt, VuMp4TrunNode *trun)
{
    VuMp4TrunNode local;
    VuMp4TrunSampleInfo sinfo;
    uint32_t i;
    uint32_t end_idx;
    uint64_t end_off;
    uint64_t end_dts;
    int ret = VUMP4_OK;

    if (ctx == NULL || tfhd == NULL || tfdt == NULL || trun == NULL)
        return VUMP4_ERR_INVALID_ARG;

    local = *trun;
    if (local.trun_index == 1) {
        local.start_sample_idx = 1;
        ret = vump4_calc_trun_data_offset(ctx, tfhd, &local, &local.start_data_offset);
        if (ret != VUMP4_OK)
            return ret;
        local.start_decode_time = tfdt->base_media_decode_time;
    } else if ((local.version_flags & 0x01) != 0) {
        ret = vump4_calc_trun_data_offset(ctx, tfhd, &local, &local.start_data_offset);
        if (ret != VUMP4_OK)
            return ret;
    }

    end_idx = local.start_sample_idx;
    end_off = local.start_data_offset;
    end_dts = local.start_decode_time;

    for (i = 1; i <= local.sample_count; i++) {
        ret = vump4_get_trun_sample(ctx, tfhd, &local, i, &sinfo);
        if (ret != VUMP4_OK)
            return ret;
        end_idx++;
        end_off += sinfo.size;
        end_dts += sinfo.duration;
    }

    local.end_sample_idx = end_idx;
    local.end_data_offset = end_off;
    local.end_decode_time = end_dts;
    *trun = local;
    return VUMP4_OK;
}
