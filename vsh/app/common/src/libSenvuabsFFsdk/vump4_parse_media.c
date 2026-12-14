#include "vump4_internal.h"

/* 0x8100a04c */
int vump4_read_box_hdr_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t avail,
                          uint32_t *out_type, uint64_t *out_size, uint32_t *out_hdr_len)
{
    uint8_t hdr8[8];
    uint64_t bytes_read = 0;
    uint64_t box_size = 0;
    uint32_t box_type;
    uint32_t hdr_len;
    int ret;

    if (ctx == NULL || io == NULL || out_type == NULL || out_size == NULL || out_hdr_len == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (avail < 8)
        return VUMP4_ERR_FORMAT;

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        return ret;

    ret = vump4_io_read(ctx, io, hdr8, 8, &bytes_read);
    if (ret != VUMP4_OK)
        return ret;
    if (bytes_read != 8)
        return VUMP4_ERR_IO;

    box_size = vump4_be32(hdr8);
    box_type = vump4_be32(hdr8 + 4);
    hdr_len = 8;
    if (box_size == 1) {
        if (avail < 16)
            return VUMP4_ERR_FORMAT;
        ret = vump4_io_read_be64(ctx, io, &box_size);
        if (ret != VUMP4_OK)
            return ret;
        hdr_len = 16;
    }

    *out_type = box_type;
    *out_size = box_size;
    *out_hdr_len = hdr_len;
    return VUMP4_OK;
}

/* 0x8100a1ac */
int vump4_read_box_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t avail,
                           uint32_t *out_type, uint64_t *out_size, uint32_t *out_hdr_len)
{
    const uint8_t *p;
    uint64_t box_size;
    uint32_t box_type;
    uint32_t hdr_len = 8;

    if (ctx == NULL || buf == NULL || out_type == NULL || out_size == NULL || out_hdr_len == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (avail < 8)
        return VUMP4_ERR_FORMAT;

    p = buf + (uintptr_t)offset;
    box_size = vump4_be32(p);
    box_type = vump4_be32(p + 4);
    if (box_size == 1) {
        if (avail < 16)
            return VUMP4_ERR_FORMAT;
        box_size = vump4_be64(p + 8);
        hdr_len = 16;
    }

    *out_type = box_type;
    *out_size = box_size;
    *out_hdr_len = hdr_len;
    return VUMP4_OK;
}

/* 0x8100a350 */
int vump4_read_desc_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t avail,
                            uint8_t *out_tag, uint64_t *out_total_size, uint32_t *out_hdr_len)
{
    const uint8_t *base;
    const uint8_t *p;
    uint32_t max_bytes;
    uint32_t max_len_bytes;
    uint32_t i;
    uint64_t payload_len = 0;
    uint8_t cont = 1;
    int32_t hdr_len;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || out_tag == NULL || out_total_size == NULL || out_hdr_len == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (avail < 2) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        max_bytes = (avail > 5) ? 5 : (uint32_t)avail;
        max_len_bytes = max_bytes - 1;
        base = buf + (uintptr_t)offset;
        p = base + 1;
        for (i = 0; i < max_len_bytes; i++) {
            uint8_t b = *p++;
            cont = (uint8_t)(b >> 7);
            payload_len = (payload_len << 7) + (b & 0x7F);
            if (cont == 0)
                break;
        }
        if (cont != 0) {
            ret = VUMP4_ERR_FORMAT;
        } else {
            hdr_len = (int32_t)(p - base);
            *out_tag = base[0];
            *out_total_size = (uint64_t)(int64_t)hdr_len + payload_len;
            *out_hdr_len = (uint32_t)hdr_len;
        }
    }
    return ret;
}

/* 0x8100a446 */
int vump4_io_read_alloc(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, void **out_buf)
{
    void *buf = NULL;
    uint64_t bytes_read = 0;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out_buf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size == 0) {
        *out_buf = NULL;
    } else {
        buf = vump4_pool_alloc(ctx, 1, size);
        if (buf == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
        } else {
            ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
            if (ret == VUMP4_OK) {
                ret = vump4_io_read(ctx, io, buf, size, &bytes_read);
                if (ret == VUMP4_OK) {
                    if (bytes_read == size) {
                        *out_buf = buf;
                        buf = NULL;
                    } else {
                        ret = VUMP4_ERR_IO;
                    }
                }
            }
        }
    }

    vump4_pool_free(ctx, buf);
    return ret;
}

/* 0x8100a52e */
int vump4_mem_dup_slice(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                        int is_cstr, VuMp4BufSlice *out)
{
    void *dst = NULL;
    uint64_t alloc_size = 0;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        if (size != 0) {
            const uint8_t *src = buf + (uintptr_t)offset;
            alloc_size = size;
            if (is_cstr != 0)
                alloc_size = vump4_strnlen((const char *)src, size) + 1;
            dst = vump4_pool_alloc(ctx, 1, alloc_size);
            if (dst == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
            } else {
                vump4_memcpy(ctx, dst, alloc_size, src, size);
            }
        }
        if (ret == VUMP4_OK) {
            vump4_memset(ctx, out, 0, sizeof(VuMp4BufSlice));
            out->data = dst;
            dst = NULL;
            out->size = alloc_size;
        }
    }

    vump4_pool_free(ctx, dst);
    return ret;
}

/* 0x8100a612 */
int vump4_clamp_count(uint64_t avail_bytes, uint32_t item_size, uint32_t count, uint32_t *out_count)
{
    uint64_t max_items;

    if (item_size == 0 || out_count == NULL)
        return VUMP4_ERR_INVALID_ARG;

    max_items = avail_bytes / item_size;
    if (max_items > count)
        max_items = count;

    *out_count = (uint32_t)max_items;
    return VUMP4_OK;
}

/* 0x8100a670 */
int vump4_parse_mvhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4MvhdRaw *out)
{
    uint8_t *buf = NULL;
    uint64_t bytes_read = 0;
    VuMp4MvhdRaw raw;
    uint32_t version;
    const uint8_t *p;
    const uint8_t *end;
    int i;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (size < 100)
        return VUMP4_ERR_FORMAT;

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    buf = (uint8_t *)vump4_pool_alloc(ctx, 1, size);
    if (buf == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_read(ctx, io, buf, size, &bytes_read);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (bytes_read != size) {
        ret = VUMP4_ERR_IO;
        goto cleanup;
    }

    vump4_memset(ctx, &raw, 0, sizeof(raw));
    end = buf + (uintptr_t)size;
    if (end - buf < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    raw.version_flags = vump4_be32(buf);
    version = (raw.version_flags >> 24) & 0xFF;
    if (version >= 2) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    p = buf + 4;
    if (version == 1) {
        if (end - p < 28) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        raw.creation_time = vump4_be64(p);
        raw.modification_time = vump4_be64(p + 8);
        raw.timescale = vump4_be32(p + 16);
        raw.duration = vump4_be64(p + 20);
        p += 28;
    } else {
        if (end - p < 16) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        raw.creation_time = vump4_be32(p);
        raw.modification_time = vump4_be32(p + 4);
        raw.timescale = vump4_be32(p + 8);
        raw.duration = vump4_be32(p + 12);
        p += 16;
    }

    if (end - p < 80) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    raw.rate = vump4_be32(p);
    raw.volume = vump4_be16(p + 4);
    for (i = 0; i < 9; i++)
        raw.matrix[i] = vump4_be32(p + 16 + i * 4);
    raw.next_track_id = vump4_be32(p + 76);

    vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));

cleanup:
    vump4_pool_free(ctx, buf);
    return ret;
}

/* 0x8100ab58 */
int vump4_parse_pssh(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4PsshRaw *out)
{
    uint8_t hdr[24];
    uint64_t bytes_read = 0;
    VuMp4PsshRaw raw;
    uint32_t data_size;
    int i;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 24) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
        if (ret == VUMP4_OK) {
            ret = vump4_io_read(ctx, io, hdr, 24, &bytes_read);
            if (ret == VUMP4_OK) {
                if (bytes_read != 24) {
                    ret = VUMP4_ERR_IO;
                } else {
                    vump4_memset(ctx, &raw, 0, sizeof(raw));
                    raw.version_flags = vump4_be32(hdr);
                    for (i = 0; i < 16; i++)
                        raw.system_id[i] = hdr[4 + i];
                    data_size = vump4_be32(hdr + 20);

                    if (((raw.version_flags >> 24) & 0xFF) != 0) {
                        ret = VUMP4_ERR_FORMAT;
                    } else {
                        if ((uint64_t)data_size > size - 24)
                            data_size = (uint32_t)(size - 24);

                        raw.data_offset = offset + 24;
                        raw.data_size = data_size;
                        vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x8100ad10 */
int vump4_parse_mehd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4MehdRaw *out)
{
    uint8_t *buf = NULL;
    uint64_t bytes_read = 0;
    VuMp4MehdRaw raw;
    uint32_t version;
    const uint8_t *end;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (size < 8)
        return VUMP4_ERR_FORMAT;

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    buf = (uint8_t *)vump4_pool_alloc(ctx, 1, size);
    if (buf == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_read(ctx, io, buf, size, &bytes_read);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (bytes_read != size) {
        ret = VUMP4_ERR_IO;
        goto cleanup;
    }

    vump4_memset(ctx, &raw, 0, sizeof(raw));
    end = buf + (uintptr_t)size;
    if (end - buf < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    raw.version_flags = vump4_be32(buf);
    version = (raw.version_flags >> 24) & 0xFF;
    if (version >= 2) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    if (version == 1) {
        if (end - (buf + 4) < 8) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        raw.fragment_duration = vump4_be64(buf + 4);
    } else {
        if (end - (buf + 4) < 4) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        raw.fragment_duration = vump4_be32(buf + 4);
    }

    vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));

cleanup:
    vump4_pool_free(ctx, buf);
    return ret;
}

/* 0x8100af48 */
int vump4_parse_trex(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4TrexRaw *out)
{
    uint8_t hdr[24];
    uint64_t bytes_read = 0;
    VuMp4TrexRaw raw;
    int ret;

    if (ctx == NULL || io == NULL || out == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (size < 24)
        return VUMP4_ERR_FORMAT;

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        return ret;

    ret = vump4_io_read(ctx, io, hdr, 24, &bytes_read);
    if (ret != VUMP4_OK)
        return ret;
    if (bytes_read != 24)
        return VUMP4_ERR_IO;

    vump4_memset(ctx, &raw, 0, sizeof(raw));
    raw.version_flags = vump4_be32(hdr);
    if (((raw.version_flags >> 24) & 0xFF) != 0)
        return VUMP4_ERR_FORMAT;

    raw.track_id = vump4_be32(hdr + 4);
    raw.default_sample_desc_index = vump4_be32(hdr + 8);
    raw.default_sample_duration = vump4_be32(hdr + 12);
    raw.default_sample_size = vump4_be32(hdr + 16);
    raw.default_sample_flags = vump4_be32(hdr + 20);

    vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
    return VUMP4_OK;
}

/* 0x8100b0e8 */
int vump4_parse_ftyp(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4FtypRaw *out)
{
    uint8_t hdr[8];
    uint64_t bytes_read = 0;
    VuMp4FtypRaw raw;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
        if (ret == VUMP4_OK) {
            ret = vump4_io_read(ctx, io, hdr, 8, &bytes_read);
            if (ret == VUMP4_OK) {
                if (bytes_read != 8) {
                    ret = VUMP4_ERR_IO;
                } else {
                    vump4_memset(ctx, &raw, 0, sizeof(raw));
                    raw.major_brand = vump4_be32(hdr);
                    raw.minor_version = vump4_be32(hdr + 4);
                    raw.compat_offset = offset + 8;
                    raw.compat_size = size - 8;

                    vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
                }
            }
        }
    }
    return ret;
}

/* 0x8100b22c */
int vump4_parse_tkhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4TkhdRaw *out)
{
    uint8_t *buf = NULL;
    uint64_t bytes_read = 0;
    VuMp4TkhdRaw raw;
    uint32_t version;
    const uint8_t *p;
    const uint8_t *end;
    int i;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (size < 84)
        return VUMP4_ERR_FORMAT;

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    buf = (uint8_t *)vump4_pool_alloc(ctx, 1, size);
    if (buf == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_read(ctx, io, buf, size, &bytes_read);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (bytes_read != size) {
        ret = VUMP4_ERR_IO;
        goto cleanup;
    }

    vump4_memset(ctx, &raw, 0, sizeof(raw));
    end = buf + (uintptr_t)size;
    if (end - buf < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    raw.version_flags = vump4_be32(buf);
    version = (raw.version_flags >> 24) & 0xFF;
    if (version >= 2) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    p = buf + 4;
    if (version == 1) {
        if (end - p < 32) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        raw.creation_time = vump4_be64(p);
        raw.modification_time = vump4_be64(p + 8);
        raw.track_id = vump4_be32(p + 16);
        raw.duration = vump4_be64(p + 24);
        p += 32;
    } else {
        if (end - p < 20) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        raw.creation_time = vump4_be32(p);
        raw.modification_time = vump4_be32(p + 4);
        raw.track_id = vump4_be32(p + 8);
        raw.duration = vump4_be32(p + 16);
        p += 20;
    }

    if (end - p < 60) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    raw.layer = vump4_be16(p + 8);
    raw.alternate_group = vump4_be16(p + 10);
    raw.volume = vump4_be16(p + 12);
    for (i = 0; i < 9; i++)
        raw.matrix[i] = vump4_be32(p + 16 + i * 4);
    raw.width = vump4_be32(p + 52);
    raw.height = vump4_be32(p + 56);

    vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));

cleanup:
    vump4_pool_free(ctx, buf);
    return ret;
}

/* 0x8100b738 */
int vump4_parse_elst_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out)
{
    uint8_t hdr[8];
    uint64_t bytes_read = 0;
    VuMp4ElstHdrRaw raw;
    uint32_t version;
    int ret;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
        if (ret == VUMP4_OK) {
            ret = vump4_io_read(ctx, io, hdr, 8, &bytes_read);
            if (ret == VUMP4_OK) {
                if (bytes_read != 8) {
                    ret = VUMP4_ERR_IO;
                } else {
                    vump4_memset(ctx, &raw, 0, sizeof(raw));
                    raw.version_flags = vump4_be32(hdr);
                    version = (raw.version_flags >> 24) & 0xFF;
                    if (version != 0 && version != 1) {
                        ret = VUMP4_ERR_FORMAT;
                    } else {
                        raw.entry_count = vump4_be32(hdr + 4);
                        raw.entries_offset = offset + 8;
                        raw.entries_size = size - 8;
                        vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x8100b888 */
int vump4_parse_uuid_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                        int *out_is_dece, VuMp4UuidRaw *out)
{
    uint8_t hdr[16];
    uint64_t bytes_read = 0;
    VuMp4UuidRaw raw;
    int is_dece = 1;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out_is_dece == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 16) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
        if (ret == VUMP4_OK) {
            ret = vump4_io_read(ctx, io, hdr, 16, &bytes_read);
            if (ret == VUMP4_OK) {
                if (bytes_read != 16) {
                    ret = VUMP4_ERR_IO;
                } else {
                    vump4_memset(ctx, &raw, 0, sizeof(raw));
                    raw.usertype[0] = vump4_be32(hdr);
                    raw.usertype[1] = vump4_be32(hdr + 4);
                    raw.usertype[2] = vump4_be32(hdr + 8);
                    raw.usertype[3] = vump4_be32(hdr + 12);
                    raw.payload_offset = offset + 16;
                    raw.payload_size = size - 16;

                    if (raw.usertype[1] != 0x21D24FCEu || raw.usertype[2] != 0xBB88695Cu || raw.usertype[3] != 0xFAC9C740u)
                        is_dece = 0;

                    vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
                    *out_is_dece = is_dece;
                }
            }
        }
    }
    return ret;
}

/* 0x8100ba52 */
int vump4_parse_uuid_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                         int *out_is_dece, VuMp4UuidRaw *out)
{
    const uint8_t *p;
    VuMp4UuidRaw raw;
    int is_dece = 1;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || out_is_dece == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 16) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (uintptr_t)offset;
        vump4_memset(ctx, &raw, 0, sizeof(raw));
        raw.usertype[0] = vump4_be32(p);
        raw.usertype[1] = vump4_be32(p + 4);
        raw.usertype[2] = vump4_be32(p + 8);
        raw.usertype[3] = vump4_be32(p + 12);
        raw.payload_offset = offset + 16;
        raw.payload_size = size - 16;

        if (raw.usertype[1] != 0x21D24FCEu || raw.usertype[2] != 0xBB88695Cu || raw.usertype[3] != 0xFAC9C740u)
            is_dece = 0;

        vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
        *out_is_dece = is_dece;
    }
    return ret;
}

/* 0x8100bbb8 */
int vump4_parse_senc(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, uint32_t *out_vf)
{
    uint32_t vf;
    int ret;

    if (ctx == NULL || io == NULL || out_vf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        vump4_memset(ctx, &vf, 0, sizeof(vf));
        ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
        if (ret == VUMP4_OK) {
            if (size < 4) {
                ret = VUMP4_ERR_FORMAT;
            } else {
                ret = vump4_io_read_be32(ctx, io, &vf);
                if (ret == VUMP4_OK) {
                    if (((vf >> 24) & 0xFF) != 0)
                        ret = VUMP4_ERR_FORMAT;
                    else
                        *out_vf = vf;
                }
            }
        }
    }
    return ret;
}

/* 0x8100bc60 */
int vump4_parse_tfdt(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Tfdt *out)
{
    VuMp4Tfdt *node = NULL;
    uint32_t vf = 0;
    uint32_t dts32 = 0;
    uint32_t version;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    node = (VuMp4Tfdt *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4Tfdt));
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

    ret = vump4_io_read_be32(ctx, io, &vf);
    if (ret != VUMP4_OK)
        goto cleanup;

    version = (vf >> 24) & 0xFF;
    if (version != 0 && version != 1) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    if (version == 1) {
        if (size < 12) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be64(ctx, io, &node->base_media_decode_time);
        if (ret != VUMP4_OK)
            goto cleanup;
    } else {
        if (size < 8) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        ret = vump4_io_read_be32(ctx, io, &dts32);
        if (ret != VUMP4_OK)
            goto cleanup;
        node->base_media_decode_time = dts32;
    }

    *out = *node;
    vump4_pool_free(ctx, node);
    node = NULL;

cleanup:
    if (ctx != NULL)
        vump4_pool_free(ctx, node);
    return ret;
}

/* 0x8100bda8 */
int vump4_parse_box_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t avail, VuMp4BoxHeader *out)
{
    uint32_t box_type = 0;
    uint32_t hdr_len = 0;
    uint64_t box_size = 0;
    int ret;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (avail < 8) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_read_box_hdr_io(ctx, io, offset, avail, &box_type, &box_size, &hdr_len);
        if (ret == VUMP4_OK) {
            if (box_size > 0 && box_size < 8) {
                ret = VUMP4_ERR_FORMAT;
            } else {
                if (box_size == 0)
                    box_size = avail;
                if (box_size < hdr_len) {
                    ret = VUMP4_ERR_FORMAT;
                } else {
                    if (box_size <= avail) {
                        /* within available bounds */
                    } else {
                        box_size = avail;
                    }
                    vump4_memset(ctx, out, 0, sizeof(VuMp4BoxHeader));
                    out->type = box_type;
                    out->box_offset = offset;
                    out->box_size = box_size;
                    out->payload_offset = offset + hdr_len;
                    out->payload_size = box_size - hdr_len;
                }
            }
        }
    }
    return ret;
}

/* 0x8100bef4 */
int vump4_parse_box_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t avail, VuMp4BoxHeader *out)
{
    uint32_t box_type = 0;
    uint32_t hdr_len = 0;
    uint64_t box_size = 0;
    int ret;

    if (ctx == NULL || buf == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (avail < 8) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_read_box_hdr_mem(ctx, buf, offset, avail, &box_type, &box_size, &hdr_len);
        if (ret == VUMP4_OK) {
            if (box_size > 0 && box_size < 8) {
                ret = VUMP4_ERR_FORMAT;
            } else {
                if (box_size == 0)
                    box_size = avail;
                if (box_size < hdr_len) {
                    ret = VUMP4_ERR_FORMAT;
                } else {
                    if (box_size <= avail) {
                        /* within available bounds */
                    } else {
                        box_size = avail;
                    }
                    vump4_memset(ctx, out, 0, sizeof(VuMp4BoxHeader));
                    out->type = box_type;
                    out->box_offset = offset;
                    out->box_size = box_size;
                    out->payload_offset = offset + hdr_len;
                    out->payload_size = box_size - hdr_len;
                }
            }
        }
    }
    return ret;
}

/* 0x8100c040 */
int vump4_parse_desc_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t avail, VuMp4BoxHeader *out)
{
    uint8_t tag = 0;
    uint32_t hdr_len = 0;
    uint64_t desc_size = 0;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (avail < 2) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_read_desc_hdr_mem(ctx, buf, offset, avail, &tag, &desc_size, &hdr_len);
        if (ret == VUMP4_OK) {
            if (desc_size > avail)
                desc_size = avail;
            if (hdr_len > 5 || desc_size < hdr_len) {
                ret = VUMP4_ERR_FORMAT;
            } else {
                vump4_memset(ctx, out, 0, sizeof(VuMp4BoxHeader));
                out->type = tag;
                out->box_offset = offset;
                out->box_size = desc_size;
                out->payload_offset = offset + hdr_len;
                out->payload_size = desc_size - hdr_len;
            }
        }
    }
    return ret;
}

/* 0x8100c154 */
int vump4_parse_leva(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4LevaBox *out)
{
    uint8_t *buf = NULL;
    VuMp4LevaBox *box = NULL;
    VuMp4LevaLevel *lvl = NULL;
    uint64_t bytes_read = 0;
    const uint8_t *p;
    const uint8_t *end;
    uint32_t i;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }
    if (size < 5) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    buf = (uint8_t *)vump4_pool_alloc(ctx, 1, size);
    if (buf == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_read(ctx, io, buf, size, &bytes_read);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (bytes_read != size) {
        ret = VUMP4_ERR_IO;
        goto cleanup;
    }

    box = (VuMp4LevaBox *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4LevaBox));
    if (box == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    box->version_flags = vump4_be32(buf);
    box->level_count = buf[4];
    if (((box->version_flags >> 24) & 0xFF) != 0) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    p = buf + 5;
    end = buf + (uintptr_t)size;
    for (i = 0; i < box->level_count; i++) {
        uint8_t flags_byte;
        uint8_t assign_type;

        if (end - p < 5) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        lvl = (VuMp4LevaLevel *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4LevaLevel));
        if (lvl == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto cleanup;
        }
        lvl->track_id = vump4_be32(p);
        flags_byte = p[4];
        p += 5;
        lvl->padding_flag = (flags_byte >> 7) & 1;
        assign_type = flags_byte & 0x7F;
        lvl->assignment_type = assign_type;

        if (assign_type == 0) {
            if (end - p < 4) {
                ret = VUMP4_ERR_FORMAT;
                goto cleanup;
            }
            lvl->grouping_type = vump4_be32(p);
            p += 4;
        } else if (assign_type == 1) {
            if (end - p < 8) {
                ret = VUMP4_ERR_FORMAT;
                goto cleanup;
            }
            lvl->grouping_type = vump4_be32(p);
            lvl->grouping_type_param = vump4_be32(p + 4);
            p += 8;
        } else if (assign_type == 4) {
            if (end - p < 4) {
                ret = VUMP4_ERR_FORMAT;
                goto cleanup;
            }
            lvl->sub_track_id = vump4_be32(p);
            p += 4;
        }

        lvl->next = NULL;
        if (box->head != NULL) {
            box->tail->next = lvl;
            box->tail = box->tail->next;
        } else {
            box->head = lvl;
            box->tail = lvl;
        }
        lvl = NULL;
    }

    vump4_memcpy(ctx, out, sizeof(VuMp4LevaBox), box, sizeof(VuMp4LevaBox));
    box->head = NULL;
    box->tail = NULL;

cleanup:
    vump4_free_leva_box(ctx, box);
    vump4_free_leva_list(ctx, lvl);
    vump4_pool_free(ctx, buf);
    return ret;
}

/* 0x8100c438 */
int vump4_parse_edts(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *trak)
{
    VuMp4ElstList *list = NULL;
    uint64_t pos = 0;
    VuMp4BoxHeader hdr;
    VuMp4ElstHdrRaw elst_hdr;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || trak == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            break;

        if (hdr.type == FOURCC_ELST && list == NULL) {
            ret = vump4_parse_elst_hdr(ctx, io, hdr.payload_offset, hdr.payload_size, &elst_hdr);
            if (ret != VUMP4_OK)
                break;

            list = (VuMp4ElstList *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4ElstList));
            if (list == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                break;
            }
            ret = vump4_parse_elst_entries_io(ctx, io, elst_hdr.entries_offset, elst_hdr.entries_size,
                                              (elst_hdr.version_flags >> 24) & 0xFF, elst_hdr.entry_count, list);
            if (ret != VUMP4_OK)
                break;

            trak->elst.head = list->head;
            trak->elst.tail = list->tail;
            list->head = NULL;
            list->tail = NULL;
        }

        pos += hdr.box_size;
    }

cleanup:
    vump4_free_elst_list_box(ctx, list);
    return ret;
}

/* 0x8100c5ac */
int vump4_parse_mdia(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *trak)
{
    uint64_t pos = 0;
    uint64_t minf_seen = 0;
    VuMp4BoxHeader hdr;
    VuMp4HdlrRaw hdlr_raw;
    VuMp4MdhdRaw mdhd_raw;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL)
        return VUMP4_ERR_INVALID_ARG;

    /* Pass 1: locate hdlr first so handler_type is known before minf/stbl/stsd */
    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            return ret;

        if (hdr.type == FOURCC_HDLR && trak->hdlr_range.offset == 0) {
            ret = vump4_parse_hdlr(ctx, io, hdr.payload_offset, hdr.payload_size, &hdlr_raw);
            if (ret != VUMP4_OK)
                return ret;
            trak->handler_type = hdlr_raw.handler_type;
            vump4_memcpy(ctx, &trak->hdlr_name_range, sizeof(VuMp4Range), &hdlr_raw.name_offset, sizeof(VuMp4Range));
            vump4_memcpy(ctx, &trak->hdlr_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
        }

        if (trak->hdlr_range.offset != 0)
            break;
        pos += hdr.box_size;
    }

    /* Pass 2: parse mdhd and minf */
    pos = 0;
    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            return ret;

        if (hdr.type == FOURCC_MDHD) {
            if (trak->mdhd_range.offset == 0) {
                ret = vump4_parse_mdhd(ctx, io, hdr.payload_offset, hdr.payload_size, &mdhd_raw);
                if (ret != VUMP4_OK)
                    return ret;
                trak->mdhd_creation_time = mdhd_raw.creation_time;
                trak->mdhd_modification_time = mdhd_raw.modification_time;
                trak->mdhd_timescale = mdhd_raw.timescale;
                trak->mdhd_duration = mdhd_raw.duration;
                trak->language = mdhd_raw.language;
                vump4_memcpy(ctx, &trak->mdhd_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
            }
        } else if (hdr.type == FOURCC_MINF) {
            if (minf_seen == 0) {
                ret = vump4_parse_minf(ctx, io, hdr.payload_offset, hdr.payload_size, trak);
                if (ret != VUMP4_OK)
                    return ret;
                minf_seen = hdr.payload_offset;
            }
        }

        pos += hdr.box_size;
    }

    return VUMP4_OK;
}

/* 0x8100c860 */
int vump4_parse_minf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *trak)
{
    uint64_t pos = 0;
    uint64_t stbl_seen = 0;
    uint64_t dinf_seen = 0;
    VuMp4BoxHeader hdr;
    VuMp4VmhdRaw vmhd_raw;
    VuMp4SmhdRaw smhd_raw;
    uint32_t sthd_vf;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || trak == NULL)
        return VUMP4_ERR_INVALID_ARG;

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            return ret;

        switch (hdr.type) {
        case FOURCC_VMHD:
        case FOURCC_SMHD:
        case FOURCC_STHD:
            if (trak->media_hdr_range.offset == 0) {
                trak->media_hdr_type = hdr.type;
                if (hdr.type == FOURCC_VMHD) {
                    ret = vump4_parse_vmhd(ctx, io, hdr.payload_offset, hdr.payload_size, &vmhd_raw);
                    if (ret != VUMP4_OK)
                        return ret;
                    trak->vmhd_graphicsmode_or_smhd_balance = vmhd_raw.graphicsmode;
                    vump4_memcpy(ctx, trak->vmhd_opcolor, sizeof(trak->vmhd_opcolor),
                                 vmhd_raw.opcolor, sizeof(vmhd_raw.opcolor));
                } else if (hdr.type == FOURCC_SMHD) {
                    ret = vump4_parse_smhd(ctx, io, hdr.payload_offset, hdr.payload_size, &smhd_raw);
                    if (ret != VUMP4_OK)
                        return ret;
                    trak->vmhd_graphicsmode_or_smhd_balance = smhd_raw.balance;
                } else if (hdr.type == FOURCC_STHD) {
                    ret = vump4_parse_sthd(ctx, io, hdr.payload_offset, hdr.payload_size, &sthd_vf);
                    if (ret != VUMP4_OK)
                        return ret;
                }
                vump4_memcpy(ctx, &trak->media_hdr_range, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
            }
            break;

        case FOURCC_STBL:
            if (stbl_seen == 0) {
                ret = vump4_parse_stbl(ctx, io, hdr.payload_offset, hdr.payload_size, trak);
                if (ret != VUMP4_OK)
                    return ret;
                stbl_seen = hdr.payload_offset;
            }
            break;

        case FOURCC_DINF:
            if (dinf_seen == 0) {
                ret = vump4_parse_dinf(ctx, io, hdr.payload_offset, hdr.payload_size, trak);
                if (ret != VUMP4_OK)
                    return ret;
                dinf_seen = hdr.payload_offset;
            }
            break;

        default:
            break;
        }

        pos += hdr.box_size;
    }

    return VUMP4_OK;
}

/* 0x8100cacc */
int vump4_parse_moof(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                     uint32_t track_id, uint64_t moof_box_offset, VuMp4TrexNode *trex_head, VuMp4MoofNode *out)
{
    VuMp4MoofNode *moof = NULL;
    VuMp4TrafNode *traf = NULL;
    VuMp4TrafNode *prev_traf = NULL;
    VuMp4TrexNode *trex = trex_head;
    uint64_t pos = 0;
    VuMp4BoxHeader hdr;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || trex_head == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    moof = (VuMp4MoofNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4MoofNode));
    if (moof == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            goto cleanup;

        if (hdr.type == FOURCC_TRAF && moof->traf == NULL) {
            traf = (VuMp4TrafNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4TrafNode));
            if (traf == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_traf_header(ctx, io, hdr.payload_offset, hdr.payload_size, traf);
            if (ret != VUMP4_OK)
                goto cleanup;

            traf->box_range.offset = hdr.box_offset;
            traf->box_range.size = hdr.box_size;
            traf->payload_range.offset = hdr.payload_offset;
            traf->payload_range.size = hdr.payload_size;
            if (traf->tfhd == NULL || traf->tfdt == NULL) {
                ret = VUMP4_ERR_FORMAT;
                goto cleanup;
            }

            ret = vump4_find_trex_by_track_id(trex_head, track_id, &trex);
            if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
                goto cleanup;

            ret = vump4_resolve_tfhd_defaults(ctx, io, moof_box_offset, trex, prev_traf, traf->tfhd);
            if (ret != VUMP4_OK)
                goto cleanup;

            if (traf->tfhd->track_id == track_id) {
                moof->traf = traf;
                traf = NULL;
            } else {
                if (prev_traf != NULL)
                    vump4_free_traf_list(ctx, prev_traf);
                prev_traf = traf;
                traf = NULL;
            }
        }

        pos += hdr.box_size;
    }

    *out = *moof;
    vump4_pool_free(ctx, moof);
    moof = NULL;

cleanup:
    if (ctx != NULL) {
        vump4_free_traf_list(ctx, traf);
        vump4_free_traf_list(ctx, prev_traf);
        vump4_free_moof_list(ctx, moof);
    }
    return ret;
}

/* 0x8100cd84 */
int vump4_parse_stbl(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4Track *trak)
{
    VuMp4StsdList *stsd = NULL;
    uint32_t handler_type;
    uint64_t pos = 0;
    VuMp4BoxHeader hdr;
    VuMp4ElstHdrRaw stsd_hdr;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || trak == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
        goto cleanup;
    }

    handler_type = trak->handler_type;
    while (size - pos >= 8) {
        ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
        if (ret != VUMP4_OK)
            break;

        switch (hdr.type) {
        case FOURCC_STSD:
            if (stsd == NULL) {
                ret = vump4_parse_stsd_hdr(ctx, io, hdr.payload_offset, hdr.payload_size, &stsd_hdr);
                if (ret != VUMP4_OK)
                    goto cleanup;
                stsd = (VuMp4StsdList *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4StsdList));
                if (stsd == NULL) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    goto cleanup;
                }
                ret = vump4_parse_stsd_entries_io(ctx, io, stsd_hdr.entries_offset, stsd_hdr.entries_size,
                                                  handler_type, stsd_hdr.entry_count, stsd);
                if (ret != VUMP4_OK)
                    goto cleanup;
                trak->stsd_head = stsd->head;
                trak->stsd_tail = stsd->tail;
                stsd->head = NULL;
                stsd->tail = NULL;
            }
            break;

        case FOURCC_SGPD: {
            VuMp4SgpdNode *sgpd = (VuMp4SgpdNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SgpdNode));
            if (sgpd == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_sgpd(ctx, io, hdr.payload_offset, hdr.payload_size, sgpd);
            if (ret != VUMP4_OK) {
                vump4_pool_free(ctx, sgpd);
                goto cleanup;
            }
            sgpd->next = NULL;
            if (trak->sgpd_head != NULL)
                trak->sgpd_tail->next = sgpd;
            else
                trak->sgpd_head = sgpd;
            trak->sgpd_tail = sgpd;
            break;
        }

        case FOURCC_SBGP: {
            VuMp4SbgpNode *sbgp = (VuMp4SbgpNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4SbgpNode));
            if (sbgp == NULL) {
                ret = VUMP4_ERR_NO_MEMORY;
                goto cleanup;
            }
            ret = vump4_parse_sbgp(ctx, io, hdr.payload_offset, hdr.payload_size, sbgp);
            if (ret != VUMP4_OK) {
                vump4_pool_free(ctx, sbgp);
                goto cleanup;
            }
            sbgp->next = NULL;
            if (trak->sbgp_head != NULL)
                trak->sbgp_tail->next = sbgp;
            else
                trak->sbgp_head = sbgp;
            trak->sbgp_tail = sbgp;
            break;
        }

        default:
            break;
        }

        pos += hdr.box_size;
    }

cleanup:
    vump4_free_stsd_list(ctx, stsd);
    return ret;
}

/* 0x8100cfd8 */
int vump4_parse_mdhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4MdhdRaw *out)
{
    uint8_t *buf = NULL;
    uint64_t bytes_read = 0;
    VuMp4MdhdRaw raw;
    uint32_t version;
    const uint8_t *p;
    const uint8_t *end;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (size < 24)
        return VUMP4_ERR_FORMAT;

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        goto cleanup;

    buf = (uint8_t *)vump4_pool_alloc(ctx, 1, size);
    if (buf == NULL) {
        ret = VUMP4_ERR_NO_MEMORY;
        goto cleanup;
    }

    ret = vump4_io_read(ctx, io, buf, size, &bytes_read);
    if (ret != VUMP4_OK)
        goto cleanup;
    if (bytes_read != size) {
        ret = VUMP4_ERR_IO;
        goto cleanup;
    }

    vump4_memset(ctx, &raw, 0, sizeof(raw));
    end = buf + (uintptr_t)size;
    if (end - buf < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    raw.version_flags = vump4_be32(buf);
    version = (raw.version_flags >> 24) & 0xFF;
    if (version >= 2) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    p = buf + 4;
    if (version == 1) {
        if (end - p < 28) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        raw.creation_time = vump4_be64(p);
        raw.modification_time = vump4_be64(p + 8);
        raw.timescale = vump4_be32(p + 16);
        raw.duration = vump4_be64(p + 20);
        p += 28;
    } else {
        if (end - p < 16) {
            ret = VUMP4_ERR_FORMAT;
            goto cleanup;
        }
        raw.creation_time = vump4_be32(p);
        raw.modification_time = vump4_be32(p + 4);
        raw.timescale = vump4_be32(p + 8);
        raw.duration = vump4_be32(p + 12);
        p += 16;
    }

    if (end - p < 4) {
        ret = VUMP4_ERR_FORMAT;
        goto cleanup;
    }

    raw.language = (uint16_t)(vump4_be16(p) & 0x7FFF);
    vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));

cleanup:
    vump4_pool_free(ctx, buf);
    return ret;
}

/* 0x8100d3fa */
int vump4_parse_hdlr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4HdlrRaw *out)
{
    uint8_t hdr[24];
    uint64_t bytes_read = 0;
    VuMp4HdlrRaw raw;
    int ret;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 24) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
        if (ret == VUMP4_OK) {
            ret = vump4_io_read(ctx, io, hdr, 24, &bytes_read);
            if (ret == VUMP4_OK) {
                if (bytes_read != 24) {
                    ret = VUMP4_ERR_IO;
                } else {
                    vump4_memset(ctx, &raw, 0, sizeof(raw));
                    raw.version_flags = vump4_be32(hdr);
                    if (((raw.version_flags >> 24) & 0xFF) != 0) {
                        ret = VUMP4_ERR_FORMAT;
                    } else {
                        raw.handler_type = vump4_be32(hdr + 8);
                        raw.name_offset = offset + 24;
                        raw.name_size = size - 24;
                        vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x8100d548 */
int vump4_parse_vmhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4VmhdRaw *out)
{
    uint8_t hdr[12];
    uint64_t bytes_read = 0;
    VuMp4VmhdRaw raw;
    int i;
    int ret;

    if (ctx == NULL || io == NULL || out == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (size < 12)
        return VUMP4_ERR_FORMAT;

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        return ret;

    ret = vump4_io_read(ctx, io, hdr, 12, &bytes_read);
    if (ret != VUMP4_OK)
        return ret;
    if (bytes_read != 12)
        return VUMP4_ERR_IO;

    vump4_memset(ctx, &raw, 0, sizeof(raw));
    raw.version_flags = vump4_be32(hdr);
    raw.graphicsmode = vump4_be16(hdr + 4);
    for (i = 0; i < 3; i++)
        raw.opcolor[i] = vump4_be16(hdr + 6 + i * 2);

    if (((raw.version_flags >> 24) & 0xFF) != 0)
        return VUMP4_ERR_FORMAT;

    vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
    return VUMP4_OK;
}

/* 0x8100d66e */
int vump4_parse_smhd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4SmhdRaw *out)
{
    uint8_t hdr[8];
    uint64_t bytes_read = 0;
    VuMp4SmhdRaw raw;
    int ret;

    if (ctx == NULL || io == NULL || out == NULL)
        return VUMP4_ERR_INVALID_ARG;
    if (size < 8)
        return VUMP4_ERR_FORMAT;

    ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
    if (ret != VUMP4_OK)
        return ret;

    ret = vump4_io_read(ctx, io, hdr, 8, &bytes_read);
    if (ret != VUMP4_OK)
        return ret;
    if (bytes_read != 8)
        return VUMP4_ERR_IO;

    vump4_memset(ctx, &raw, 0, sizeof(raw));
    raw.version_flags = vump4_be32(hdr);
    raw.balance = vump4_be16(hdr + 4);
    if (((raw.version_flags >> 24) & 0xFF) != 0)
        return VUMP4_ERR_FORMAT;

    vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
    return VUMP4_OK;
}

/* 0x8100d774 */
int vump4_parse_sthd(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, uint32_t *out_vf)
{
    uint8_t hdr[4];
    uint64_t bytes_read = 0;
    uint32_t vf = 0;
    int ret;

    if (ctx == NULL || io == NULL || out_vf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
        if (ret == VUMP4_OK) {
            ret = vump4_io_read(ctx, io, hdr, 4, &bytes_read);
            if (ret == VUMP4_OK) {
                if (bytes_read != 4) {
                    ret = VUMP4_ERR_IO;
                } else {
                    vump4_memset(ctx, &vf, 0, sizeof(vf));
                    vf = vump4_be32(hdr);
                    if (((vf >> 24) & 0xFF) != 0)
                        ret = VUMP4_ERR_FORMAT;
                    else
                        vump4_memcpy(ctx, out_vf, sizeof(vf), &vf, sizeof(vf));
                }
            }
        }
    }
    return ret;
}

/* 0x8100d868 */
int vump4_parse_dref_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out)
{
    uint8_t hdr[8];
    uint64_t bytes_read = 0;
    VuMp4ElstHdrRaw raw;
    int ret;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
        if (ret == VUMP4_OK) {
            ret = vump4_io_read(ctx, io, hdr, 8, &bytes_read);
            if (ret == VUMP4_OK) {
                if (bytes_read != 8) {
                    ret = VUMP4_ERR_IO;
                } else {
                    vump4_memset(ctx, &raw, 0, sizeof(raw));
                    raw.version_flags = vump4_be32(hdr);
                    if (((raw.version_flags >> 24) & 0xFF) != 0) {
                        ret = VUMP4_ERR_FORMAT;
                    } else {
                        raw.entry_count = vump4_be32(hdr + 4);
                        raw.entries_offset = offset + 8;
                        raw.entries_size = size - 8;
                        vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x8100d9b6 */
int vump4_parse_url_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4UrlRaw *out)
{
    const uint8_t *p;
    const uint8_t *end;
    VuMp4UrlRaw raw;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 4) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (uintptr_t)offset;
        end = p + (uintptr_t)size;
        vump4_memset(ctx, &raw, 0, sizeof(raw));
        raw.version_flags = vump4_be32(p);
        p += 4;
        if (((raw.version_flags >> 24) & 0xFF) != 0) {
            ret = VUMP4_ERR_FORMAT;
        } else {
            if ((raw.version_flags & 0xFFFFFF) != 1 && end - p > 0) {
                uint64_t len = vump4_strnlen((const char *)p, (uint64_t)(end - p));
                raw.location_offset = (uint64_t)(p - buf);
                raw.location_size = (len == 0) ? 1 : len;
            }
            vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
        }
    }
    return ret;
}

/* 0x8100dab0 */
int vump4_parse_urn_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4UrnRaw *out)
{
    const uint8_t *p;
    const uint8_t *end;
    VuMp4UrnRaw raw;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 5) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        p = buf + (uintptr_t)offset;
        end = p + (uintptr_t)size;
        vump4_memset(ctx, &raw, 0, sizeof(raw));
        raw.version_flags = vump4_be32(p);
        p += 4;
        if (((raw.version_flags >> 24) & 0xFF) != 0) {
            ret = VUMP4_ERR_FORMAT;
        } else {
            if (end - p > 0) {
                uint64_t nlen = vump4_strnlen((const char *)p, (uint64_t)(end - p));
                raw.name_offset = (uint64_t)(p - buf);
                raw.name_size = (nlen == 0) ? 1 : nlen;
                p += (uintptr_t)nlen + 1;
                if (end - p > 0) {
                    uint64_t llen = vump4_strnlen((const char *)p, (uint64_t)(end - p));
                    raw.location_offset = (uint64_t)(p - buf);
                    raw.location_size = (llen == 0) ? 1 : llen;
                }
            }
            vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
        }
    }
    return ret;
}

/* 0x8100dbd8 */
int vump4_parse_stsd_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out)
{
    uint8_t hdr[8];
    uint64_t bytes_read = 0;
    VuMp4ElstHdrRaw raw;
    int ret;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (size < 8) {
        ret = VUMP4_ERR_FORMAT;
    } else {
        ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
        if (ret == VUMP4_OK) {
            ret = vump4_io_read(ctx, io, hdr, 8, &bytes_read);
            if (ret == VUMP4_OK) {
                if (bytes_read != 8) {
                    ret = VUMP4_ERR_IO;
                } else {
                    vump4_memset(ctx, &raw, 0, sizeof(raw));
                    raw.version_flags = vump4_be32(hdr);
                    if (((raw.version_flags >> 24) & 0xFF) != 0) {
                        ret = VUMP4_ERR_FORMAT;
                    } else {
                        raw.entry_count = vump4_be32(hdr + 4);
                        raw.entries_offset = offset + 8;
                        raw.entries_size = size - 8;
                        vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
                    }
                }
            }
        }
    }
    return ret;
}

/* 0x8100dd28 */
int vump4_parse_elst_entries_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                                 uint32_t version, uint32_t count, VuMp4ElstList *out)
{
    VuMp4ElstEntry *node = NULL;
    const uint8_t *p;
    const uint8_t *end;
    uint32_t entry_size;
    uint32_t i;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || out == NULL || version >= 2)
        return VUMP4_ERR_INVALID_ARG;

    p = buf + (uintptr_t)offset;
    end = p + (uintptr_t)size;
    entry_size = (version == 1) ? 20 : 12;

    for (i = 0; i < count; i++) {
        if ((uint64_t)(end - p) < entry_size)
            break;

        node = (VuMp4ElstEntry *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4ElstEntry));
        if (node == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
            goto cleanup;
        }

        if (version == 1) {
            node->segment_duration = vump4_be64(p);
            node->media_time = (int64_t)vump4_be64(p + 8);
            node->media_rate_integer = (int16_t)vump4_be16(p + 16);
            node->media_rate_fraction = (int16_t)vump4_be16(p + 18);
            p += 20;
        } else {
            node->segment_duration = vump4_be32(p);
            node->media_time = (int64_t)(int32_t)vump4_be32(p + 4);
            node->media_rate_integer = (int16_t)vump4_be16(p + 8);
            node->media_rate_fraction = (int16_t)vump4_be16(p + 10);
            p += 12;
        }

        node->next = NULL;
        if (out->head != NULL)
            out->tail->next = node;
        else
            out->head = node;
        out->tail = node;
        node = NULL;
    }

cleanup:
    vump4_free_elst_list(ctx, node);
    return ret;
}

/* 0x8100e03a */
int vump4_parse_elst_entries_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
                                uint32_t version, uint32_t count, VuMp4ElstList *out)
{
    uint8_t *buf = NULL;
    uint64_t bytes_read = 0;
    int ret = VUMP4_OK;

    if (ctx == NULL || io == NULL || out == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        buf = (uint8_t *)vump4_pool_alloc(ctx, 1, size);
        if (buf == NULL) {
            ret = VUMP4_ERR_NO_MEMORY;
        } else {
            ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
            if (ret == VUMP4_OK) {
                ret = vump4_io_read(ctx, io, buf, size, &bytes_read);
                if (ret == VUMP4_OK) {
                    if (bytes_read == size)
                        ret = vump4_parse_elst_entries_mem(ctx, buf, 0, size, version, count, out);
                    else
                        ret = VUMP4_ERR_IO;
                }
            }
        }
    }

    vump4_pool_free(ctx, buf);
    return ret;
}

/* 0x8100e120 */
int vump4_parse_schi(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                     uint32_t mode, VuMp4SinfNode *sinf, VuMp4RinfInfo *rinf)
{
    uint64_t pos = 0;
    VuMp4TencInfo *tenc = NULL;
    VuMp4StviInfo *stvi = NULL;
    VuMp4BoxHeader hdr;
    VuMp4TencRaw tenc_raw;
    VuMp4StviRaw stvi_raw;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (mode != 0 && mode != 1) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (mode == 0 && sinf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else if (mode == 1 && rinf == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        while (size - pos >= 8) {
            ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &hdr);
            if (ret != VUMP4_OK)
                break;

            switch (hdr.type) {
            case FOURCC_TENC:
                if (mode == 0 && sinf->tenc == NULL) {
                    ret = vump4_parse_tenc_raw(ctx, buf, hdr.payload_offset, hdr.payload_size, &tenc_raw);
                    if (ret != VUMP4_OK)
                        goto cleanup;
                    tenc = (VuMp4TencInfo *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4TencInfo));
                    if (tenc == NULL) {
                        ret = VUMP4_ERR_NO_MEMORY;
                        goto cleanup;
                    }
                    tenc->is_encrypted = tenc_raw.is_encrypted;
                    tenc->iv_size = tenc_raw.iv_size;
                    vump4_memcpy(ctx, tenc->kid, 16, tenc_raw.kid, 16);
                    sinf->tenc = tenc;
                    tenc = NULL;
                }
                break;
            case FOURCC_STVI:
                if (mode == 1 && rinf->stvi == NULL) {
                    stvi = (VuMp4StviInfo *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4StviInfo));
                    if (stvi == NULL) {
                        ret = VUMP4_ERR_NO_MEMORY;
                        goto cleanup;
                    }
                    ret = vump4_parse_stvi_raw(ctx, buf, hdr.payload_offset, hdr.payload_size, &stvi_raw);
                    if (ret != VUMP4_OK)
                        goto cleanup;
                    stvi->single_view_allowed = (uint8_t)(stvi_raw.single_view_allowed & 3);
                    stvi->stereo_scheme = stvi_raw.stereo_scheme;
                    stvi->ext_data = stvi_raw.ext.data;
                    stvi->ext_size = stvi_raw.ext.size;
                    rinf->stvi = stvi;
                    stvi = NULL;
                }
                break;
            default:
                break;
            }

            pos += hdr.box_size;
        }
    }

cleanup:
    vump4_pool_free(ctx, tenc);
    vump4_free_stvi(ctx, stvi);
    return ret;
}

/* 0x8100e36a */
int vump4_parse_sinf_or_rinf(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
                             uint32_t mode, VuMp4SinfNode *sinf, VuMp4RinfInfo *rinf)
{
    uint32_t *frma = NULL;
    uint64_t pos = 0;
    uint64_t schi_seen = 0;
    VuMp4BoxHeader hdr;
    VuMp4FrmaRaw frma_raw;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || mode >= 2 || (mode == 0 && sinf == NULL) ||
        (mode == 1 && rinf == NULL)) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        while (size - pos >= 8) {
            ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &hdr);
            if (ret != VUMP4_OK)
                break;

            if (hdr.type == FOURCC_SCHI) {
                if (schi_seen == 0) {
                    ret = vump4_parse_schi(ctx, buf, hdr.payload_offset, hdr.payload_size, mode, sinf, rinf);
                    if (ret != VUMP4_OK)
                        break;
                    schi_seen = hdr.payload_offset;
                }
            } else if (hdr.type == FOURCC_FRMA) {
                int already = (mode != 0) ? (rinf->frma != NULL) : (sinf->frma != NULL);
                if (!already) {
                    ret = vump4_parse_frma_raw(ctx, buf, hdr.payload_offset, hdr.payload_size, &frma_raw);
                    if (ret != VUMP4_OK)
                        break;
                    frma = (uint32_t *)vump4_pool_alloc(ctx, 1, sizeof(uint32_t));
                    if (frma == NULL) {
                        ret = VUMP4_ERR_NO_MEMORY;
                        break;
                    }
                    *frma = frma_raw.data_format;
                    if (mode != 0)
                        rinf->frma = frma;
                    else
                        sinf->frma = frma;
                    frma = NULL;
                }
            }

            pos += hdr.box_size;
        }
    }

    vump4_pool_free(ctx, frma);
    return ret;
}

/* 0x8100e556 */
int vump4_parse_dsi_desc(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4EsdsInfo *esds)
{
    uint64_t pos = 0;
    uint64_t dsi_seen = 0;
    VuMp4BoxHeader hdr;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || esds == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        while (size - pos >= 2) {
            ret = vump4_parse_desc_mem(ctx, buf, offset + pos, size - pos, &hdr);
            if (ret != VUMP4_OK)
                break;

            if (hdr.type == 5 && dsi_seen == 0) {
                ret = vump4_mem_dup_slice(ctx, buf, hdr.payload_offset, hdr.payload_size, 0, &esds->dsi);
                if (ret != VUMP4_OK)
                    break;
                dsi_seen = hdr.payload_offset;
            }

            pos += hdr.box_size;
        }
    }

    return ret;
}

/* 0x8100e65e */
int vump4_parse_dec_cfg_desc(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4EsdsInfo *esds)
{
    VuMp4DecoderConfig *cfg = NULL;
    uint64_t pos = 0;
    VuMp4BoxHeader hdr;
    VuMp4DecCfgRaw raw;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || esds == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        while (size - pos >= 2) {
            ret = vump4_parse_desc_mem(ctx, buf, offset + pos, size - pos, &hdr);
            if (ret != VUMP4_OK)
                break;

            if (hdr.type == 4 && esds->dec_cfg == NULL) {
                ret = vump4_parse_dec_cfg_hdr(ctx, buf, hdr.payload_offset, hdr.payload_size, &raw);
                if (ret != VUMP4_OK)
                    break;
                cfg = (VuMp4DecoderConfig *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4DecoderConfig));
                if (cfg == NULL) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    break;
                }
                cfg->object_type_indication = raw.object_type_indication;
                cfg->stream_type = (uint8_t)(raw.stream_type_byte >> 2);
                cfg->up_stream = (uint8_t)((raw.stream_type_byte >> 1) & 1);
                cfg->buffer_size_db = raw.buffer_size_db & 0xFFFFFF;
                cfg->max_bitrate = raw.max_bitrate;
                cfg->avg_bitrate = raw.avg_bitrate;
                esds->dec_cfg = cfg;
                cfg = NULL;

                ret = vump4_parse_dsi_desc(ctx, buf, raw.child_offset, raw.child_size, esds);
                if (ret != VUMP4_OK)
                    break;
            }

            pos += hdr.box_size;
        }
    }

    vump4_pool_free(ctx, cfg);
    return ret;
}

/* 0x8100e7e4 */
int vump4_parse_es_desc(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size, VuMp4EsdsInfo *esds)
{
    VuMp4EsDescRaw *raw = NULL;
    uint64_t pos = 0;
    VuMp4BoxHeader hdr;
    int ret = VUMP4_OK;

    if (ctx == NULL || buf == NULL || esds == NULL) {
        ret = VUMP4_ERR_INVALID_ARG;
    } else {
        while (size - pos >= 2) {
            ret = vump4_parse_desc_mem(ctx, buf, offset + pos, size - pos, &hdr);
            if (ret != VUMP4_OK)
                break;

            if (hdr.type == 3 && raw == NULL) {
                raw = (VuMp4EsDescRaw *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4EsDescRaw));
                if (raw == NULL) {
                    ret = VUMP4_ERR_NO_MEMORY;
                    break;
                }
                ret = vump4_parse_es_desc_hdr(ctx, buf, hdr.payload_offset, hdr.payload_size, raw);
                if (ret != VUMP4_OK)
                    break;
                ret = vump4_parse_dec_cfg_desc(ctx, buf, raw->child_offset, raw->child_size, esds);
                if (ret != VUMP4_OK)
                    break;
            }

            pos += hdr.box_size;
        }
    }

    vump4_free_es_desc_raw(ctx, raw);
    return ret;
}
