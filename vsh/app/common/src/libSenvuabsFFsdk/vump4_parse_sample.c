#include "vump4_internal.h"

/* =========================================================================
 * Sample entry child box dispatcher (0x8100e920)
 * ========================================================================= */

int vump4_parse_sample_entry_children(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                                      uint32_t handler_type, VuMp4SampleEntry *entry, uint64_t stsd_file_base)
{
    uint64_t pos = 0;
    int ret = VUMP4_OK;

    VuMp4EsdsInfo **esds_slot = NULL;
    VuMp4AvcConfig **avcc_slot = NULL;
    VuMp4BufSlice **uuid_slot = NULL;
    VuMp4RinfInfo **rinf_slot = NULL;
    VuMp4SinfNode **sinf_head_slot = NULL;
    VuMp4SinfNode **sinf_tail_slot = NULL;
    uint16_t **stp3_slot = NULL;
    VuMp4BtrtInfo **btrt_slot = NULL;
    VuMp4DdtsInfo **ddts_slot = NULL;
    VuMp4Dac3Info **dac3_slot = NULL;
    VuMp4Dec3Info **dec3_slot = NULL;

    VuMp4EsdsInfo *cur_esds = NULL;
    VuMp4AvcConfig *cur_avcc = NULL;
    VuMp4BufSlice *cur_uuid = NULL;
    VuMp4RinfInfo *cur_rinf = NULL;
    VuMp4SinfNode *cur_sinf = NULL;
    uint16_t *cur_stp3 = NULL;
    VuMp4BtrtInfo *cur_btrt = NULL;
    VuMp4DdtsInfo *cur_ddts = NULL;
    VuMp4Dac3Info *cur_dac3 = NULL;
    VuMp4Dec3Info *cur_dec3 = NULL;

    if (!ctx || !buf || !entry)
        return VUMP4_ERR_INVALID_ARG;

    while (size - pos >= 8) {
        VuMp4BoxHeader hdr;
        ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            goto fail;

        switch (hdr.type) {
        case FOURCC_UUID:
            if (!uuid_slot && handler_type == FOURCC_VIDE) {
                int is_dece = 0;
                VuMp4UuidRaw u;
                ret = vump4_parse_uuid_mem(ctx, buf, hdr.payload_offset, hdr.payload_size, &is_dece, &u);
                if (ret != VUMP4_OK)
                    goto fail;
                if (is_dece && u.usertype[0] == FOURCC_3DDS) {
                    uuid_slot = &entry->u.video.uuid_3dds;
                    cur_uuid = (VuMp4BufSlice *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4BufSlice));
                    if (!cur_uuid) {
                        ret = VUMP4_ERR_NO_MEMORY;
                        goto fail;
                    }
                    ret = vump4_mem_dup_slice(ctx, buf, u.payload_offset, u.payload_size, 0, cur_uuid);
                    if (ret != VUMP4_OK)
                        goto fail;
                    entry->u.video.uuid_3dds = cur_uuid;
                    cur_uuid = NULL;
                }
            }
            break;

        case FOURCC_SINF:
            if (handler_type == FOURCC_VIDE || handler_type == FOURCC_SOUN ||
                handler_type == FOURCC_META || handler_type == FOURCC_SUBT) {
                if (handler_type == FOURCC_VIDE) {
                    sinf_head_slot = &entry->u.video.sinf_head;
                    sinf_tail_slot = &entry->u.video.sinf_tail;
                } else if (handler_type == FOURCC_SUBT) {
                    sinf_head_slot = &entry->u.subt.sinf_head;
                    sinf_tail_slot = &entry->u.subt.sinf_tail;
                } else if (handler_type == FOURCC_SOUN) {
                    sinf_head_slot = &entry->u.audio.sinf_head;
                    sinf_tail_slot = &entry->u.audio.sinf_tail;
                } else {
                    sinf_head_slot = &entry->u.meta.sinf_head;
                    sinf_tail_slot = &entry->u.meta.sinf_tail;
                }

                cur_sinf = (VuMp4SinfNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SinfNode));
                if (!cur_sinf) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto fail;
                }
                ret = vump4_parse_sinf_or_rinf(ctx, buf, hdr.payload_offset, hdr.payload_size, 0, cur_sinf, NULL);
                if (ret != VUMP4_OK)
                    goto fail;
                ret = vump4_mem_dup_slice(ctx, buf, hdr.payload_offset, hdr.payload_size, 0, &cur_sinf->raw_payload);
                if (ret != VUMP4_OK)
                    goto fail;
                cur_sinf->box_range.offset = hdr.box_offset + stsd_file_base;
                cur_sinf->box_range.size = hdr.box_size;
                cur_sinf->payload_range.offset = hdr.payload_offset + stsd_file_base;
                cur_sinf->payload_range.size = hdr.payload_size;
                cur_sinf->next = NULL;
                if (*sinf_head_slot)
                    (*sinf_tail_slot)->next = cur_sinf;
                else
                    *sinf_head_slot = cur_sinf;
                *sinf_tail_slot = cur_sinf;
                cur_sinf = NULL;
            }
            break;

        case FOURCC_RINF:
            if (!rinf_slot && handler_type == FOURCC_VIDE) {
                rinf_slot = &entry->u.video.rinf;
                cur_rinf = (VuMp4RinfInfo *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4RinfInfo));
                if (!cur_rinf) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto fail;
                }
                ret = vump4_parse_sinf_or_rinf(ctx, buf, hdr.payload_offset, hdr.payload_size, 1, NULL, cur_rinf);
                if (ret != VUMP4_OK)
                    goto fail;
                ret = vump4_mem_dup_slice(ctx, buf, hdr.payload_offset, hdr.payload_size, 0,
                                          (VuMp4BufSlice *)cur_rinf);
                if (ret != VUMP4_OK)
                    goto fail;
                entry->u.video.rinf = cur_rinf;
                cur_rinf = NULL;
            }
            break;

        case FOURCC_ESDS:
            if (!avcc_slot && !esds_slot && !dec3_slot && !ddts_slot && !dac3_slot &&
                (handler_type == FOURCC_VIDE || handler_type == FOURCC_SOUN || handler_type == FOURCC_ODSM)) {
                VuMp4EsdsRaw eraw;
                if (handler_type == FOURCC_VIDE)
                    esds_slot = &entry->u.video.esds;
                else if (handler_type == FOURCC_SOUN)
                    esds_slot = &entry->u.audio.esds;
                else
                    esds_slot = &entry->u.odsm.esds;

                ret = vump4_parse_esds_hdr(ctx, buf, hdr.payload_offset, hdr.payload_size, &eraw);
                if (ret != VUMP4_OK)
                    goto fail;
                cur_esds = (VuMp4EsdsInfo *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4EsdsInfo));
                if (!cur_esds) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto fail;
                }
                ret = vump4_parse_es_desc(ctx, buf, eraw.desc_offset, eraw.desc_size, cur_esds);
                if (ret != VUMP4_OK)
                    goto fail;
                ret = vump4_mem_dup_slice(ctx, buf, eraw.desc_offset, eraw.desc_size, 0,
                                          (VuMp4BufSlice *)cur_esds);
                if (ret != VUMP4_OK)
                    goto fail;
                *esds_slot = cur_esds;
                cur_esds = NULL;
            }
            break;

        case FOURCC_DEC3:
            if (!dec3_slot && !dac3_slot && !ddts_slot && !esds_slot && handler_type == FOURCC_SOUN) {
                VuMp4Dec3Raw draw;
                dec3_slot = &entry->u.audio.dec3;
                ret = vump4_parse_dec3_raw(ctx, buf, hdr.payload_offset, hdr.payload_size, &draw);
                if (ret != VUMP4_OK)
                    goto fail;
                cur_dec3 = (VuMp4Dec3Info *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4Dec3Info));
                if (!cur_dec3) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto fail;
                }
                cur_dec3->data_rate = draw.data_rate_info >> 3;
                cur_dec3->num_ind_sub = (uint8_t)(draw.data_rate_info & 7);
                cur_dec3->fscod = (uint8_t)(draw.substream_info >> 14);
                cur_dec3->bsid = (uint8_t)((draw.substream_info >> 9) & 0x1F);
                cur_dec3->bsmod = (uint8_t)((draw.substream_info >> 4) & 0x1F);
                cur_dec3->acmod = (uint8_t)((draw.substream_info >> 1) & 7);
                cur_dec3->lfeon = (uint8_t)(draw.substream_info & 1);
                cur_dec3->num_dep_sub = (uint8_t)((draw.dep_substream_info >> 9) & 0xF);
                cur_dec3->chan_loc = draw.dep_substream_info & 0x1FF;
                entry->u.audio.dec3 = cur_dec3;
                cur_dec3 = NULL;
            }
            break;

        case FOURCC_DDTS:
            if (!dec3_slot && !dac3_slot && !esds_slot && !ddts_slot && handler_type == FOURCC_SOUN) {
                VuMp4DdtsRaw draw;
                ddts_slot = &entry->u.audio.ddts;
                ret = vump4_parse_ddts_raw(ctx, buf, hdr.payload_offset, hdr.payload_size, &draw);
                if (ret != VUMP4_OK)
                    goto fail;
                cur_ddts = (VuMp4DdtsInfo *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4DdtsInfo));
                if (!cur_ddts) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto fail;
                }
                cur_ddts->sampling_frequency = draw.sampling_frequency;
                cur_ddts->max_bitrate = draw.max_bitrate;
                cur_ddts->avg_bitrate = draw.avg_bitrate;
                cur_ddts->pcm_sample_depth = draw.pcm_sample_depth;
                cur_ddts->frame_duration = draw.frame_stream_byte >> 6;
                cur_ddts->stream_construction = (draw.frame_stream_byte >> 1) & 0x1F;
                cur_ddts->core_lfe_present = draw.frame_stream_byte & 1;
                cur_ddts->core_layout = (uint8_t)((draw.layout_word >> 18) & 0x3F);
                cur_ddts->core_size = (uint16_t)((draw.layout_word >> 4) & 0x3FFF);
                cur_ddts->stereo_downmix = (draw.layout_word & 8) != 0;
                cur_ddts->representation_type = (uint8_t)(draw.layout_word & 7);
                cur_ddts->channel_layout = draw.channel_layout;
                entry->u.audio.ddts = cur_ddts;
                cur_ddts = NULL;
            }
            break;

        case FOURCC_DAC3:
            if (!dec3_slot && !dac3_slot && !ddts_slot && !esds_slot && handler_type == FOURCC_SOUN) {
                VuMp4Dac3Raw draw;
                dac3_slot = &entry->u.audio.dac3;
                ret = vump4_parse_dac3_raw(ctx, buf, hdr.payload_offset, hdr.payload_size, &draw);
                if (ret != VUMP4_OK)
                    goto fail;
                cur_dac3 = (VuMp4Dac3Info *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4Dac3Info));
                if (!cur_dac3) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto fail;
                }
                cur_dac3->fscod = (uint8_t)((draw.bits24 >> 22) & 3);
                cur_dac3->bsid = (uint8_t)((draw.bits24 >> 17) & 0x1F);
                cur_dac3->bsmod = (uint8_t)((draw.bits24 >> 14) & 7);
                cur_dac3->acmod = (uint8_t)((draw.bits24 >> 11) & 7);
                cur_dac3->lfeon = (draw.bits24 & 0x400) != 0;
                cur_dac3->bit_rate_code = (uint8_t)((draw.bits24 >> 5) & 0x1F);
                entry->u.audio.dac3 = cur_dac3;
                cur_dac3 = NULL;
            }
            break;

        case FOURCC_BTRT:
            if (!btrt_slot && handler_type == FOURCC_SUBT) {
                VuMp4BtrtRaw braw;
                btrt_slot = &entry->u.subt.btrt;
                ret = vump4_parse_btrt_raw(ctx, buf, hdr.payload_offset, hdr.payload_size, &braw);
                if (ret != VUMP4_OK)
                    goto fail;
                cur_btrt = (VuMp4BtrtInfo *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4BtrtInfo));
                if (!cur_btrt) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto fail;
                }
                cur_btrt->buffer_size_db = braw.buffer_size_db;
                cur_btrt->max_bitrate = braw.max_bitrate;
                cur_btrt->avg_bitrate = braw.avg_bitrate;
                entry->u.subt.btrt = cur_btrt;
                cur_btrt = NULL;
            }
            break;

        case FOURCC_AVCC:
        case FOURCC_AVCN:
            if (!avcc_slot && !esds_slot && handler_type == FOURCC_VIDE) {
                VuMp4AvccRaw araw;
                avcc_slot = &entry->u.video.avcc;
                cur_avcc = (VuMp4AvcConfig *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4AvcConfig));
                if (!cur_avcc) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto fail;
                }
                ret = vump4_parse_avcc_raw(ctx, buf, hdr.payload_offset, hdr.payload_size, &araw);
                if (ret != VUMP4_OK)
                    goto fail;
                cur_avcc->configuration_version = araw.configuration_version;
                cur_avcc->profile_indication = araw.profile_indication;
                cur_avcc->profile_compatibility = araw.profile_compatibility;
                cur_avcc->level_indication = araw.level_indication;
                cur_avcc->length_size_minus_one = araw.length_size_byte & 3;
                cur_avcc->sps_head = araw.sps_head;
                cur_avcc->sps_tail = araw.sps_tail;
                cur_avcc->pps_head = araw.pps_head;
                cur_avcc->pps_tail = araw.pps_tail;
                cur_avcc->has_ext = araw.has_ext;
                cur_avcc->chroma_format = araw.chroma_format_byte & 3;
                cur_avcc->bit_depth_luma_minus8 = araw.bit_depth_luma_byte & 7;
                cur_avcc->bit_depth_chroma_minus8 = araw.bit_depth_chroma_byte & 7;
                cur_avcc->sps_ext_head = araw.sps_ext_head;
                cur_avcc->sps_ext_tail = araw.sps_ext_tail;
                entry->u.video.avcc = cur_avcc;
                cur_avcc = NULL;
            }
            break;

        case FOURCC_3STP:
            if (!stp3_slot && handler_type == FOURCC_GRAP) {
                VuMp4Stp3Raw sraw;
                stp3_slot = &entry->u.grap.stp3;
                ret = vump4_parse_3stp_raw(ctx, buf, hdr.payload_offset, hdr.payload_size, &sraw);
                if (ret != VUMP4_OK)
                    goto fail;
                cur_stp3 = (uint16_t *)vump4_pool_alloc(ctx, 1, 8);
                if (!cur_stp3) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto fail;
                }
                cur_stp3[0] = (uint16_t)((uint16_t)sraw.version | ((uint16_t)sraw.flags << 8));
                cur_stp3[1] = sraw.value[0];
                cur_stp3[2] = sraw.value[1];
                cur_stp3[3] = sraw.value[2];
                entry->u.grap.stp3 = cur_stp3;
                cur_stp3 = NULL;
            }
            break;

        default:
            break;
        }

        pos += hdr.box_size;
    }

    return VUMP4_OK;

fail:
    if (esds_slot)
        vump4_free_esds(ctx, *esds_slot);
    if (avcc_slot)
        vump4_free_avcc(ctx, *avcc_slot);
    if (uuid_slot)
        vump4_free_buf_slice_box(ctx, *uuid_slot);
    if (sinf_head_slot)
        vump4_free_sinf_list(ctx, *sinf_head_slot);
    if (rinf_slot)
        vump4_free_rinf(ctx, *rinf_slot);
    if (stp3_slot)
        vump4_pool_free(ctx, *stp3_slot);
    if (btrt_slot)
        vump4_pool_free(ctx, *btrt_slot);
    if (ddts_slot)
        vump4_pool_free(ctx, *ddts_slot);
    if (dac3_slot)
        vump4_pool_free(ctx, *dac3_slot);
    if (dec3_slot)
        vump4_pool_free(ctx, *dec3_slot);

    vump4_free_esds(ctx, cur_esds);
    vump4_free_avcc(ctx, cur_avcc);
    vump4_free_buf_slice_box(ctx, cur_uuid);
    vump4_free_sinf_list(ctx, cur_sinf);
    vump4_free_rinf(ctx, cur_rinf);
    vump4_pool_free(ctx, cur_stp3);
    vump4_pool_free(ctx, cur_btrt);
    vump4_pool_free(ctx, cur_ddts);
    vump4_pool_free(ctx, cur_dac3);
    vump4_pool_free(ctx, cur_dec3);
    return ret;
}

/* =========================================================================
 * stsd entry list parser (0x8100f528, 0x8100fb10)
 * ========================================================================= */

int vump4_parse_stsd_entries_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                                 uint32_t handler_type, uint32_t entry_count, VuMp4StsdList *out,
                                 uint64_t stsd_file_base)
{
    uint64_t pos = 0;
    uint32_t idx = 0;
    uint32_t eff_handler = handler_type;
    VuMp4SampleEntry *node = NULL;
    void **subt_cleanup = NULL;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out)
        return VUMP4_ERR_INVALID_ARG;

    while (idx < entry_count && (size - pos) >= 8) {
        VuMp4BoxHeader hdr;
        ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            goto fail;

        if ((uint32_t)handler_type == 0x7F6D6E65U) {
            if (hdr.type == FOURCC_MP4V || hdr.type == FOURCC_ENCV || hdr.type == FOURCC_PNG)
                eff_handler = FOURCC_VIDE;
            else if (hdr.type == FOURCC_ENCM || hdr.type == FOURCC_LBIN)
                eff_handler = FOURCC_META;
            else
                eff_handler = 0;
        }

        node = (VuMp4SampleEntry *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SampleEntry));
        if (!node) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto fail;
        }
        node->format = hdr.type;

        switch (eff_handler) {
        case FOURCC_VIDE: {
            VuMp4VisualRaw vraw;
            ret = vump4_parse_visual_entry(ctx, buf, hdr.payload_offset, hdr.payload_size, &vraw);
            if (ret != VUMP4_OK)
                goto fail;
            node->u.video.data_ref_index = vraw.data_ref_index;
            node->u.video.width = vraw.width;
            node->u.video.height = vraw.height;
            node->u.video.horiz_res = vraw.horiz_res;
            node->u.video.vert_res = vraw.vert_res;
            node->u.video.frame_count = vraw.frame_count;
            vump4_memcpy(ctx, node->u.video.compressor_name, 32, vraw.compressor_name, 32);
            node->u.video.depth = vraw.depth;
            ret = vump4_parse_sample_entry_children(ctx, buf, vraw.child_offset, vraw.child_size,
                                                    FOURCC_VIDE, node, stsd_file_base);
            if (ret != VUMP4_OK)
                goto fail;
            node->kind = node->u.video.avcc ? VUMP4_ENTRY_VIDEO_AVC : VUMP4_ENTRY_VIDEO_BASIC;
            break;
        }
        case FOURCC_SUBT: {
            VuMp4SubtRaw sraw;
            ret = vump4_parse_subt_entry(ctx, buf, hdr.payload_offset, hdr.payload_size, &sraw);
            if (ret != VUMP4_OK)
                goto fail;
            node->u.subt.data_ref_index = sraw.data_ref_index;
            subt_cleanup = (void **)&node->u.subt;
            ret = vump4_mem_dup_slice(ctx, buf, sraw.ns_offset, sraw.ns_size, 1, &node->u.subt.xml_ns);
            if (ret != VUMP4_OK)
                goto fail;
            ret = vump4_mem_dup_slice(ctx, buf, sraw.schema_offset, sraw.schema_size, 1, &node->u.subt.schema_loc);
            if (ret != VUMP4_OK)
                goto fail;
            ret = vump4_mem_dup_slice(ctx, buf, sraw.mime_offset, sraw.mime_size, 1, &node->u.subt.image_mime);
            if (ret != VUMP4_OK)
                goto fail;
            ret = vump4_parse_sample_entry_children(ctx, buf, sraw.child_offset, sraw.child_size,
                                                    FOURCC_SUBT, node, stsd_file_base);
            if (ret != VUMP4_OK)
                goto fail;
            node->kind = VUMP4_ENTRY_SUBT;
            subt_cleanup = NULL;
            break;
        }
        case FOURCC_SOUN: {
            VuMp4AudioRaw araw;
            ret = vump4_parse_audio_entry(ctx, buf, hdr.payload_offset, hdr.payload_size, &araw);
            if (ret != VUMP4_OK)
                goto fail;
            node->u.audio.data_ref_index = araw.data_ref_index;
            node->u.audio.channel_count = araw.channel_count;
            node->u.audio.sample_size = araw.sample_size;
            node->u.audio.sample_rate = araw.sample_rate;
            ret = vump4_parse_sample_entry_children(ctx, buf, araw.child_offset, araw.child_size,
                                                    FOURCC_SOUN, node, stsd_file_base);
            if (ret != VUMP4_OK)
                goto fail;
            if (node->u.audio.ddts)
                node->kind = VUMP4_ENTRY_AUDIO_DDTS;
            else if (node->u.audio.dac3)
                node->kind = VUMP4_ENTRY_AUDIO_DAC3;
            else if (node->u.audio.dec3)
                node->kind = VUMP4_ENTRY_AUDIO_DEC3;
            else
                node->kind = VUMP4_ENTRY_AUDIO_ESDS;
            break;
        }
        case FOURCC_ODSM: {
            VuMp4SimpleEntryRaw oraw;
            ret = vump4_parse_odsm_entry(ctx, buf, hdr.payload_offset, hdr.payload_size, &oraw);
            if (ret != VUMP4_OK)
                goto fail;
            node->u.odsm.data_ref_index = oraw.data_ref_index;
            ret = vump4_parse_sample_entry_children(ctx, buf, oraw.child_offset, oraw.child_size,
                                                    FOURCC_ODSM, node, stsd_file_base);
            if (ret != VUMP4_OK)
                goto fail;
            node->kind = VUMP4_ENTRY_ODSM;
            break;
        }
        case FOURCC_META: {
            VuMp4SimpleEntryRaw mraw;
            ret = vump4_parse_meta_entry(ctx, buf, hdr.payload_offset, hdr.payload_size, &mraw);
            if (ret != VUMP4_OK)
                goto fail;
            node->u.meta.data_ref_index = mraw.data_ref_index;
            ret = vump4_parse_sample_entry_children(ctx, buf, mraw.child_offset, mraw.child_size,
                                                    FOURCC_META, node, stsd_file_base);
            if (ret != VUMP4_OK)
                goto fail;
            node->kind = VUMP4_ENTRY_META;
            break;
        }
        case FOURCC_PKDT: {
            VuMp4SimpleEntryRaw praw;
            ret = vump4_parse_pkdt_entry(ctx, buf, hdr.payload_offset, hdr.payload_size, &praw);
            if (ret != VUMP4_OK)
                goto fail;
            node->u.odsm.data_ref_index = praw.data_ref_index;
            node->kind = VUMP4_ENTRY_PKDT;
            break;
        }
        case FOURCC_GRAP: {
            VuMp4GrapRaw graw;
            ret = vump4_parse_grap_entry(ctx, buf, hdr.payload_offset, hdr.payload_size, &graw);
            if (ret != VUMP4_OK)
                goto fail;
            node->u.grap.data_ref_index = graw.data_ref_index;
            node->u.grap.graphics_type = graw.graphics_type;
            node->u.grap.width = graw.width;
            node->u.grap.height = graw.height;
            node->u.grap.horiz_res = graw.horiz_res;
            node->u.grap.vert_res = graw.vert_res;
            node->u.grap.frame_count = graw.frame_count;
            node->u.grap.depth = graw.depth;
            node->u.grap.flags = graw.flags;
            ret = vump4_parse_sample_entry_children(ctx, buf, graw.child_offset, graw.child_size,
                                                    FOURCC_GRAP, node, stsd_file_base);
            if (ret != VUMP4_OK)
                goto fail;
            node->kind = node->u.grap.stp3 ? VUMP4_ENTRY_GRAP_3STP : VUMP4_ENTRY_GRAP_BASIC;
            break;
        }
        case FOURCC_BKDT: {
            VuMp4SimpleEntryRaw braw;
            ret = vump4_parse_bkdt_entry(ctx, buf, hdr.payload_offset, hdr.payload_size, &braw);
            if (ret != VUMP4_OK)
                goto fail;
            node->u.odsm.data_ref_index = braw.data_ref_index;
            node->kind = VUMP4_ENTRY_BKDT;
            break;
        }
        default:
            break;
        }

        node->next = NULL;
        if (out->head)
            out->tail->next = node;
        else
            out->head = node;
        out->tail = node;
        node = NULL;

        pos += hdr.box_size;
        idx++;
    }
    return VUMP4_OK;

fail:
    vump4_free_subt_slices(ctx, subt_cleanup);
    vump4_free_sample_entry_list(ctx, node);
    return ret;
}

int vump4_parse_stsd_entries_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                                uint32_t handler_type, uint32_t entry_count, VuMp4StsdList *out)
{
    uint8_t *buf = NULL;
    uint64_t got = 0;
    int ret;

    if (!ctx || !io || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        buf = (uint8_t *)vump4_pool_alloc(ctx, 1, size);
        if (!buf) {
            ret = VUMP4_ERR_NO_MEMORY;
        } else {
            ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
            if (ret == VUMP4_OK) {
                ret = vump4_io_read(ctx, io, buf, size, &got);
                if (ret == VUMP4_OK) {
                    if (got == size)
                        ret = vump4_parse_stsd_entries_mem(ctx, buf, 0, size, handler_type, entry_count, out, offset);
                    else
                        ret = VUMP4_ERR_IO;
                }
            }
        }
    }
    vump4_pool_free(ctx, buf);
    return ret;
}

/* =========================================================================
 * dinf box parser (0x8100fc00)
 * ========================================================================= */

int vump4_parse_dinf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *trak)
{
    uint64_t pos = 0;
    VuMp4DrefList *dlist = NULL;
    int ret = VUMP4_OK;

    if (!ctx || !io || !trak) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        while (size - pos >= 8) {
            VuMp4BoxHeader hdr;
            ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
            if (ret != VUMP4_OK)
                break;
            if (hdr.type == FOURCC_DREF && !dlist) {
                VuMp4ElstHdrRaw dhdr;
                ret = vump4_parse_dref_hdr(ctx, io, hdr.payload_offset, hdr.payload_size, &dhdr);
                if (ret != VUMP4_OK)
                    break;
                dlist = (VuMp4DrefList *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4DrefList));
                if (!dlist) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    break;
                }
                ret = vump4_parse_dref_entries_io(ctx, io, dhdr.entries_offset, dhdr.entries_size,
                                                  dhdr.entry_count, dlist);
                if (ret != VUMP4_OK)
                    break;
                trak->dref_head = dlist->head;
                trak->dref_tail = dlist->tail;
                dlist->head = NULL;
                dlist->tail = NULL;
            }
            pos += hdr.box_size;
        }
    }

    vump4_free_dref_list_box(ctx, dlist);
    return ret;
}

/* =========================================================================
 * Sample entry & codec configuration raw parsers (0x8100fd70..0x81011892)
 * ========================================================================= */

int vump4_parse_visual_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4VisualRaw *out)
{
    VuMp4VisualRaw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 78) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.data_ref_index = vump4_be16(p + 6);
        tmp.width = vump4_be16(p + 24);
        tmp.height = vump4_be16(p + 26);
        tmp.horiz_res = vump4_be32(p + 28);
        tmp.vert_res = vump4_be32(p + 32);
        tmp.frame_count = vump4_be16(p + 40);
        vump4_memcpy(ctx, tmp.compressor_name, 32, p + 42, 32);
        tmp.depth = vump4_be16(p + 74);
        tmp.child_offset = offset + 78;
        tmp.child_size = size - 78;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_audio_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4AudioRaw *out)
{
    VuMp4AudioRaw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 28) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.data_ref_index = vump4_be16(p + 6);
        tmp.channel_count = vump4_be16(p + 16);
        tmp.sample_size = vump4_be16(p + 18);
        tmp.sample_rate = vump4_be32(p + 24);
        tmp.child_offset = offset + 28;
        tmp.child_size = size - 28;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_grap_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4GrapRaw *out)
{
    VuMp4GrapRaw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 32) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.data_ref_index = vump4_be16(p + 6);
        tmp.graphics_type = vump4_be16(p + 8);
        tmp.width = vump4_be16(p + 12);
        tmp.height = vump4_be16(p + 14);
        tmp.horiz_res = vump4_be32(p + 16);
        tmp.vert_res = vump4_be32(p + 20);
        tmp.frame_count = vump4_be16(p + 24);
        tmp.depth = vump4_be16(p + 26);
        tmp.flags = p[28];
        tmp.child_offset = offset + 32;
        tmp.child_size = size - 32;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_odsm_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4SimpleEntryRaw *out)
{
    VuMp4SimpleEntryRaw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.data_ref_index = vump4_be16(p + 6);
        tmp.child_offset = offset + 8;
        tmp.child_size = size - 8;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_bkdt_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4SimpleEntryRaw *out)
{
    VuMp4SimpleEntryRaw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 12) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.data_ref_index = vump4_be16(p + 6);
        tmp.child_offset = offset + 12;
        tmp.child_size = size - 12;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_meta_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4SimpleEntryRaw *out)
{
    VuMp4SimpleEntryRaw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.data_ref_index = vump4_be16(p + 6);
        tmp.child_offset = offset + 8;
        tmp.child_size = size - 8;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_pkdt_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4SimpleEntryRaw *out)
{
    VuMp4SimpleEntryRaw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 12) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.data_ref_index = vump4_be16(p + 6);
        tmp.child_offset = offset + 12;
        tmp.child_size = size - 12;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_subt_entry(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4SubtRaw *out)
{
    VuMp4SubtRaw tmp;
    const uint8_t *base;
    const uint8_t *end;
    const uint8_t *cur;
    int64_t rem;

    if (!ctx || !buf || !out)
        return VUMP4_ERR_INVALID_ARG;
    if (size < 8)
        return VUMP4_ERR_FORMAT;

    base = buf + (size_t)offset;
    end = base + (size_t)size;
    vump4_memset(ctx, &tmp, 0, sizeof(tmp));
    tmp.data_ref_index = vump4_be16(base + 6);

    cur = base + 8;
    rem = (int64_t)(end - cur);
    if (rem > 0) {
        uint64_t len1 = vump4_strnlen((const char *)cur, (uint64_t)rem);
        tmp.ns_offset = (uint64_t)(cur - buf);
        tmp.ns_size = (len1 == 0) ? 1ULL : len1;
        cur += (size_t)len1 + 1;
        rem = (int64_t)(end - cur);
        if (rem > 0) {
            uint64_t len2 = vump4_strnlen((const char *)cur, (uint64_t)rem);
            tmp.schema_offset = (uint64_t)(cur - buf);
            tmp.schema_size = (len2 == 0) ? 1ULL : len2;
            cur += (size_t)len2 + 1;
            rem = (int64_t)(end - cur);
            if (rem > 0) {
                uint64_t len3 = vump4_strnlen((const char *)cur, (uint64_t)rem);
                tmp.mime_offset = (uint64_t)(cur - buf);
                tmp.mime_size = (len3 == 0) ? 1ULL : len3;
                cur += (size_t)len3 + 1;
                rem = (int64_t)(end - cur);
            }
        }
    }
    tmp.child_offset = (uint64_t)(cur - buf);
    tmp.child_size = (uint64_t)rem;
    vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    return VUMP4_OK;
}

int vump4_parse_esds_hdr(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4EsdsRaw *out)
{
    VuMp4EsdsRaw tmp;
    uint32_t vf;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        vf = vump4_be32(buf + (size_t)offset);
        if ((vf >> 24) != 0) {
            ret = VUMP4_ERR_FORMAT;
        } else {
            tmp.version_flags = vf;
            tmp.desc_offset = offset + 4;
            tmp.desc_size = size - 4;
            vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
        }
    }
    return ret;
}

int vump4_parse_es_desc_hdr(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4EsDescRaw *out)
{
    VuMp4EsDescRaw *tmp = NULL;
    void *url_buf = NULL;
    const uint8_t *cur;
    const uint8_t *end;
    int32_t rem;
    uint8_t flags;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (size < 3) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    cur = buf + (size_t)offset;
    end = cur + (size_t)size;
    tmp = (VuMp4EsDescRaw *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4EsDescRaw));
    if (!tmp) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    tmp->es_id = vump4_be16(cur);
    flags = cur[2];
    tmp->flags = flags;
    cur += 3;
    rem = (int32_t)(end - cur);

    if ((flags & 0x80) != 0) {
        if (rem < 2) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        tmp->depends_on_es_id = vump4_be16(cur);
        cur += 2;
        rem = (int32_t)(end - cur);
    }
    if ((flags & 0x40) != 0) {
        uint8_t ulen;
        if (rem <= 0) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ulen = *cur++;
        tmp->url_len = ulen;
        if ((int32_t)ulen > (int32_t)(end - cur)) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        url_buf = vump4_pool_alloc(ctx, 1, ulen);
        if (!url_buf) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto cleanup;
        }
        vump4_memcpy(ctx, url_buf, ulen, cur, ulen);
        tmp->url_data = url_buf;
        url_buf = NULL;
        cur += ulen;
        rem = (int32_t)(end - cur);
    }
    if ((flags & 0x20) != 0) {
        if (rem < 2) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        tmp->ocr_es_id = vump4_be16(cur);
        cur += 2;
        rem = (int32_t)(end - cur);
    }

    tmp->child_offset = (uint64_t)(cur - buf);
    tmp->child_size = (uint64_t)rem;
    vump4_memcpy(ctx, out, sizeof(VuMp4EsDescRaw), tmp, sizeof(VuMp4EsDescRaw));
    tmp->url_data = NULL;

cleanup:
    vump4_pool_free(ctx, url_buf);
    vump4_free_es_desc_raw(ctx, tmp);
    return ret;
}

int vump4_parse_dec_cfg_hdr(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4DecCfgRaw *out)
{
    VuMp4DecCfgRaw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 13) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.object_type_indication = p[0];
        tmp.stream_type_byte = p[1];
        tmp.buffer_size_db = vump4_be24(p + 2);
        tmp.max_bitrate = vump4_be32(p + 5);
        tmp.avg_bitrate = vump4_be32(p + 9);
        tmp.child_offset = offset + 13;
        tmp.child_size = size - 13;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_nalu_array(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                           uint32_t count, VuMp4NaluListRaw *out)
{
    VuMp4NaluListRaw *list = NULL;
    VuMp4NaluNode *node = NULL;
    void *data = NULL;
    const uint8_t *cur;
    const uint8_t *end;
    int32_t rem;
    uint32_t i;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    cur = buf + (size_t)offset;
    end = cur + (size_t)size;
    list = (VuMp4NaluListRaw *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4NaluListRaw));
    if (!list) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    rem = (int32_t)(end - cur);
    for (i = 0; i < count; i++) {
        uint16_t nalu_len;
        if (rem < 2) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        node = (VuMp4NaluNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4NaluNode));
        if (!node) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto cleanup;
        }
        nalu_len = vump4_be16(cur);
        cur += 2;
        node->size = nalu_len;
        if ((int32_t)(end - cur) < 0 || (uint64_t)(end - cur) < nalu_len) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        data = vump4_pool_alloc(ctx, 1, nalu_len);
        if (!data) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto cleanup;
        }
        vump4_memcpy(ctx, data, nalu_len, cur, nalu_len);
        cur += nalu_len;
        node->data = data;
        data = NULL;
        node->next = NULL;
        rem = (int32_t)(end - cur);
        if (list->head) {
            list->tail->next = node;
            list->tail = list->tail->next;
        } else {
            list->head = node;
            list->tail = node;
        }
        node = NULL;
    }

    list->next_offset = (uint64_t)(cur - buf);
    list->remaining_size = (uint64_t)rem;
    vump4_memcpy(ctx, out, sizeof(VuMp4NaluListRaw), list, sizeof(VuMp4NaluListRaw));
    list->head = NULL;
    list->tail = NULL;

cleanup:
    vump4_free_nalu_list_raw(ctx, list);
    vump4_pool_free(ctx, node);
    vump4_pool_free(ctx, data);
    return ret;
}

int vump4_parse_avcc_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4AvccRaw *out)
{
    VuMp4AvccRaw *tmp = NULL;
    VuMp4NaluListRaw nlist;
    const uint8_t *base;
    const uint8_t *end;
    const uint8_t *cur;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (size < 6) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    base = buf + (size_t)offset;
    end = base + (size_t)size;
    tmp = (VuMp4AvccRaw *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4AvccRaw));
    if (!tmp) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    tmp->configuration_version = base[0];
    tmp->profile_indication = base[1];
    tmp->profile_compatibility = base[2];
    tmp->level_indication = base[3];
    tmp->length_size_byte = base[4];
    tmp->num_sps_byte = base[5];

    ret = vump4_parse_nalu_array(ctx, buf, (uint64_t)(base + 6 - buf), (uint64_t)(end - (base + 6)),
                                 tmp->num_sps_byte & 0x1F, &nlist);
    if (ret != VUMP4_OK)
        goto cleanup;

    tmp->sps_head = nlist.head;
    tmp->sps_tail = nlist.tail;
    cur = buf + (size_t)nlist.next_offset;
    if ((int32_t)(end - cur) <= 0) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    tmp->num_pps = *cur++;
    ret = vump4_parse_nalu_array(ctx, buf, (uint64_t)(cur - buf), (uint64_t)(end - cur),
                                 tmp->num_pps, &nlist);
    if (ret != VUMP4_OK)
        goto cleanup;

    tmp->pps_head = nlist.head;
    tmp->pps_tail = nlist.tail;
    cur = buf + (size_t)nlist.next_offset;
    if ((int32_t)(end - cur) > 0) {
        uint8_t prof = tmp->profile_indication;
        if ((prof == 100 || prof == 110 || prof == 122 || prof == 144) && (int32_t)(end - cur) >= 4) {
            tmp->chroma_format_byte = cur[0];
            tmp->bit_depth_luma_byte = cur[1];
            tmp->bit_depth_chroma_byte = cur[2];
            tmp->num_sps_ext = cur[3];
            ret = vump4_parse_nalu_array(ctx, buf, (uint64_t)(cur + 4 - buf), (uint64_t)(end - (cur + 4)),
                                         tmp->num_sps_ext, &nlist);
            if (ret != VUMP4_OK)
                goto cleanup;
            tmp->sps_ext_head = nlist.head;
            tmp->sps_ext_tail = nlist.tail;
            tmp->has_ext = 1;
        }
    }

    vump4_memcpy(ctx, out, sizeof(VuMp4AvccRaw), tmp, sizeof(VuMp4AvccRaw));
    tmp->sps_head = NULL;
    tmp->sps_tail = NULL;
    tmp->pps_head = NULL;
    tmp->pps_tail = NULL;
    tmp->sps_ext_head = NULL;
    tmp->sps_ext_tail = NULL;

cleanup:
    vump4_free_avcc_raw(ctx, tmp);
    return ret;
}

int vump4_parse_3stp_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4Stp3Raw *out)
{
    VuMp4Stp3Raw tmp;
    const uint8_t *p;
    const uint8_t *end;
    const uint8_t *cur;
    uint8_t header;
    uint8_t mode;
    int32_t rem;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 1) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        end = p + (size_t)size;
        header = p[0];
        cur = p + 1;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        mode = (header >> 5) & 7;
        tmp.version = mode;
        tmp.flags = header & 0x1F;
        rem = (int32_t)(end - cur);
        if (mode == 1 || mode == 2) {
            if (rem < 6) {
                ret = VUMP4_ERR_FORMAT;
            } else {
                tmp.value[0] = vump4_be16(p + 1);
                tmp.value[1] = vump4_be16(p + 3);
                tmp.value[2] = vump4_be16(p + 5);
                cur = p + 7;
                rem = (int32_t)(end - cur);
            }
        }
        if (ret == VUMP4_OK) {
            tmp.next_offset = (uint64_t)(cur - buf);
            tmp.remaining_size = (uint64_t)rem;
            vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
        }
    }
    return ret;
}

int vump4_parse_frma_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4FrmaRaw *out)
{
    VuMp4FrmaRaw tmp;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.data_format = vump4_be32(buf + (size_t)offset);
        tmp.next_offset = offset + 4;
        tmp.remaining_size = size - 4;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_tenc_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4TencRaw *out)
{
    VuMp4TencRaw tmp;
    const uint8_t *p;
    uint32_t vf;
    int i;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 24) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        vf = vump4_be32(p);
        tmp.version_flags = vf;
        tmp.is_encrypted = vump4_be24(p + 4);
        tmp.iv_size = p[7];
        for (i = 0; i < 16; i++)
            tmp.kid[i] = p[8 + i];
        if ((vf >> 24) != 0) {
            ret = VUMP4_ERR_FORMAT;
        } else {
            tmp.next_offset = offset + 24;
            tmp.remaining_size = size - 24;
            vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
        }
    }
    return ret;
}

int vump4_parse_stvi_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4StviRaw *out)
{
    VuMp4StviRaw *tmp = NULL;
    void *ext = NULL;
    const uint8_t *p;
    const uint8_t *end;
    const uint8_t *cur;
    uint32_t vf, ext_len;
    int32_t rem;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (size < 16) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    p = buf + (size_t)offset;
    end = p + (size_t)size;
    tmp = (VuMp4StviRaw *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4StviRaw));
    if (!tmp) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    vf = vump4_be32(p);
    tmp->version_flags = vf;
    tmp->single_view_allowed = vump4_be32(p + 4);
    tmp->stereo_scheme = vump4_be32(p + 8);
    ext_len = vump4_be32(p + 12);
    cur = p + 16;
    if ((vf >> 24) != 0) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    rem = (int32_t)(end - cur);
    if (ext_len != 0) {
        if ((int32_t)ext_len != rem) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ext = vump4_pool_alloc(ctx, 1, ext_len);
        if (!ext) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto cleanup;
        }
        vump4_memcpy(ctx, ext, ext_len, cur, ext_len);
        cur += ext_len;
        tmp->ext.data = ext;
        ext = NULL;
        tmp->ext.size = ext_len;
        rem = (int32_t)(end - cur);
    }

    tmp->next_offset = (uint64_t)(cur - buf);
    tmp->remaining_size = (uint64_t)rem;
    vump4_memcpy(ctx, out, sizeof(VuMp4StviRaw), tmp, sizeof(VuMp4StviRaw));
    tmp->ext.data = NULL;

cleanup:
    vump4_pool_free(ctx, ext);
    vump4_free_stvi_raw(ctx, tmp);
    return ret;
}

int vump4_parse_btrt_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4BtrtRaw *out)
{
    VuMp4BtrtRaw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 12) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.buffer_size_db = vump4_be32(p);
        tmp.max_bitrate = vump4_be32(p + 4);
        tmp.avg_bitrate = vump4_be32(p + 8);
        tmp.next_offset = offset + 12;
        tmp.remaining_size = size - 12;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_ddts_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4DdtsRaw *out)
{
    VuMp4DdtsRaw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 20) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.sampling_frequency = vump4_be32(p);
        tmp.max_bitrate = vump4_be32(p + 4);
        tmp.avg_bitrate = vump4_be32(p + 8);
        tmp.pcm_sample_depth = p[12];
        tmp.frame_stream_byte = p[13];
        tmp.layout_word = vump4_be24(p + 14);
        tmp.channel_layout = vump4_be16(p + 17);
        tmp.next_offset = offset + 20;
        tmp.remaining_size = size - 20;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_dac3_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4Dac3Raw *out)
{
    VuMp4Dac3Raw tmp;
    const uint8_t *p;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 3) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.bits24 = vump4_be24(p);
        tmp.next_offset = offset + 3;
        tmp.remaining_size = size - 3;
        vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
    }
    return ret;
}

int vump4_parse_dec3_raw(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4Dec3Raw *out)
{
    VuMp4Dec3Raw tmp;
    const uint8_t *p;
    int32_t consumed;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 5) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (size_t)offset;
        vump4_memset(ctx, &tmp, 0, sizeof(tmp));
        tmp.data_rate_info = vump4_be16(p);
        tmp.substream_info = vump4_be16(p + 2);
        if (((p[4] >> 1) & 0xF) != 0) {
            if (size < 6) {
                ret = VUMP4_ERR_FORMAT;
            } else {
                tmp.dep_substream_info = vump4_be16(p + 4);
                consumed = (int32_t)((p + 6) - buf);
            }
        } else {
            tmp.dep_substream_info = p[4];
            consumed = (int32_t)((p + 5) - buf);
        }
        if (ret == VUMP4_OK) {
            tmp.next_offset = offset + (int64_t)consumed;
            tmp.remaining_size = size - (int64_t)consumed;
            vump4_memcpy(ctx, out, sizeof(tmp), &tmp, sizeof(tmp));
        }
    }
    return ret;
}

int vump4_parse_dref_entries_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                                 uint32_t entry_count, VuMp4DrefList *out)
{
    uint64_t pos = 0;
    uint32_t idx = 0;
    VuMp4DrefEntry *node = NULL;
    int ret = VUMP4_OK;

    if (!ctx || !buf || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        while (idx < entry_count && (size - pos) >= 8) {
            VuMp4BoxHeader hdr;
            ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &hdr);
            if (ret != VUMP4_OK)
                break;

            node = (VuMp4DrefEntry *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4DrefEntry));
            if (!node) {
                ret = VUMP4_ERR_NO_MEMORY;
                break;
            }
            switch (hdr.type) {
            case FOURCC_URN: {
                VuMp4UrnRaw uraw;
                ret = vump4_parse_urn_mem(ctx, buf, hdr.payload_offset, hdr.payload_size, &uraw);
                if (ret == VUMP4_OK) {
                    ret = vump4_mem_dup_slice(ctx, buf, uraw.name_offset, uraw.name_size, 1, &node->str1);
                    if (ret == VUMP4_OK)
                        ret = vump4_mem_dup_slice(ctx, buf, uraw.location_offset, uraw.location_size, 1, &node->str2);
                }
                break;
            }
            case FOURCC_URL: {
                VuMp4UrlRaw lraw;
                ret = vump4_parse_url_mem(ctx, buf, hdr.payload_offset, hdr.payload_size, &lraw);
                if (ret == VUMP4_OK)
                    ret = vump4_mem_dup_slice(ctx, buf, lraw.location_offset, lraw.location_size, 1, &node->str1);
                break;
            }
            default:
                break;
            }
            if (ret != VUMP4_OK)
                break;

            node->type = hdr.type;
            node->next = NULL;
            if (out->head) {
                out->tail->next = node;
                out->tail = out->tail->next;
            } else {
                out->head = node;
                out->tail = node;
            }
            node = NULL;

            pos += hdr.box_size;
            idx++;
        }
    }

    if (ctx)
        vump4_free_dref_list(ctx, node);
    return ret;
}

int vump4_parse_dref_entries_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                                uint32_t entry_count, VuMp4DrefList *out)
{
    uint8_t *buf = NULL;
    uint64_t got = 0;
    int ret;

    if (!ctx || !io || !out) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        buf = (uint8_t *)vump4_pool_alloc(ctx, 1, size);
        if (!buf) {
            ret = VUMP4_ERR_NO_MEMORY;
        } else {
            ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
            if (ret == VUMP4_OK) {
                ret = vump4_io_read(ctx, io, buf, size, &got);
                if (ret == VUMP4_OK) {
                    if (got == size)
                        ret = vump4_parse_dref_entries_mem(ctx, buf, 0, size, entry_count, out);
                    else
                        ret = VUMP4_ERR_IO;
                }
            }
        }
    }
    vump4_pool_free(ctx, buf);
    return ret;
}
