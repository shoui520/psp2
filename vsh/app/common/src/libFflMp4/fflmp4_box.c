/*
 * SceLibFflMp4: box readers for the boxes the VuMp4 parser does not know
 * (Sony PROF/USMT contents, tfra sizing, ftyp brand lookups).
 */

#include "fflmp4_internal.h"

/* MTDT entry header: 16-bit size and a fourcc */
int fflmp4_read_mtdt_entry_hdr_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t avail,
				  uint32_t *out_type, uint64_t *out_size, uint32_t *out_hdr_len)
{
	uint8_t hdr[6];
	uint64_t bytes_read = 0;
	int ret;

	if (ctx == NULL || io == NULL || out_type == NULL || out_size == NULL || out_hdr_len == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (avail < 6)
		return VUMP4_ERR_FORMAT;

	ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
	if (ret != VUMP4_OK)
		return ret;

	ret = vump4_io_read(ctx, io, hdr, 6, &bytes_read);
	if (ret != VUMP4_OK)
		return ret;
	if (bytes_read != 6)
		return VUMP4_ERR_IO;

	*out_size = vump4_be16(hdr);
	*out_type = vump4_be32(hdr + 2);
	*out_hdr_len = 6;
	return VUMP4_OK;
}

int fflmp4_read_mtdt_entry_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				   uint64_t avail, uint32_t *out_type, uint64_t *out_size,
				   uint32_t *out_hdr_len)
{
	uint8_t hdr[6];
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || out_type == NULL || out_size == NULL || out_hdr_len == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (avail < 6)
		return VUMP4_ERR_FORMAT;

	vump4_memcpy(ctx, hdr, 6, buf + (uintptr_t)offset, 6);
	*out_size = vump4_be16(hdr);
	*out_type = vump4_be32(hdr + 2);
	*out_hdr_len = 6;
	return ret;
}

/* tfra entry: time and moof offset (32 or 64 bits each), then the three numbers */
int fflmp4_calc_tfra_entry_size(uint32_t version_flags, uint32_t length_sizes, uint32_t *out_size)
{
	uint32_t version;
	uint32_t fixed_size;
	int ret = VUMP4_OK;

	if (out_size == NULL)
		return VUMP4_ERR_INVALID_ARG;

	version = version_flags >> 24;
	if (version != 0 && version != 1)
		return VUMP4_ERR_INVALID_ARG;

	fixed_size = (version == 1) ? 16 : 8;
	*out_size = fixed_size + (((length_sizes >> 4) & 3) + ((length_sizes >> 2) & 3) +
				  (length_sizes & 3) + 3);
	return ret;
}

int fflmp4_parse_dref_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
			      uint64_t size, VuMp4ElstHdrRaw *out)
{
	const uint8_t *p;
	VuMp4ElstHdrRaw raw;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size < 8)
		return VUMP4_ERR_FORMAT;

	p = buf + (uintptr_t)offset;
	vump4_memset(ctx, &raw, 0, sizeof(raw));
	raw.version_flags = vump4_be32(p);
	raw.entry_count = vump4_be32(p + 4);
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.entries_offset = offset + 8;
	raw.entries_size = size - 8;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return ret;
}

int fflmp4_ftyp_has_brand(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  uint32_t brand, int *out_found)
{
	uint64_t bytes_read = 0;
	int found = 0;
	uint8_t *buf = NULL;
	const uint8_t *p;
	const uint8_t *end;
	int ret;

	if (ctx == NULL || io == NULL || out_found == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size < 4) {
		ret = VUMP4_ERR_NOT_FOUND;
	} else {
		ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
		if (ret == VUMP4_OK) {
			buf = (uint8_t *)vump4_pool_alloc(ctx, 1, size);
			if (buf == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
			} else {
				ret = vump4_io_read(ctx, io, buf, size, &bytes_read);
				if (ret == VUMP4_OK) {
					if (bytes_read != size) {
						ret = VUMP4_ERR_IO;
					} else {
						p = buf;
						end = buf + (uintptr_t)size;
						while (end - p >= 4) {
							if (vump4_be32(p) == brand) {
								found = 1;
								break;
							}
							p += 4;
						}
						*out_found = found;
					}
				}
			}
		}
	}

	vump4_pool_free(ctx, buf);
	return ret;
}

/* index counts from 1 */
int fflmp4_get_ftyp_brand(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  uint32_t index, uint32_t *out_brand)
{
	uint64_t bytes_read = 0;
	uint32_t brand = 0;
	uint32_t n = 0;
	uint8_t *buf = NULL;
	const uint8_t *p;
	const uint8_t *end;
	int ret;

	if (ctx == NULL || io == NULL || index == 0 || out_brand == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size < 4) {
		ret = VUMP4_ERR_NOT_FOUND;
	} else {
		ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
		if (ret == VUMP4_OK) {
			buf = (uint8_t *)vump4_pool_alloc(ctx, 1, size);
			if (buf == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
			} else {
				ret = vump4_io_read(ctx, io, buf, size, &bytes_read);
				if (ret == VUMP4_OK) {
					if (bytes_read != size) {
						ret = VUMP4_ERR_IO;
					} else {
						p = buf;
						end = buf + (uintptr_t)size;
						while (end - p >= 4) {
							brand = vump4_be32(p);
							p += 4;
							n++;
							if (n == index)
								break;
						}
						if (n != index)
							ret = VUMP4_ERR_NOT_FOUND;
						else
							*out_brand = brand;
					}
				}
			}
		}
	}

	vump4_pool_free(ctx, buf);
	return ret;
}

int fflmp4_parse_fprf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4FprfRaw *out)
{
	uint8_t hdr[12];
	uint64_t bytes_read = 0;
	FflMp4FprfRaw raw;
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
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.file_profile = vump4_be32(hdr + 4);
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_vprf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4VprfRaw *out)
{
	uint8_t hdr[44];
	uint64_t bytes_read = 0;
	FflMp4VprfRaw raw;
	int ret;

	if (ctx == NULL || io == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size < 44)
		return VUMP4_ERR_FORMAT;

	ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
	if (ret != VUMP4_OK)
		return ret;

	ret = vump4_io_read(ctx, io, hdr, 44, &bytes_read);
	if (ret != VUMP4_OK)
		return ret;
	if (bytes_read != 44)
		return VUMP4_ERR_IO;

	vump4_memset(ctx, &raw, 0, sizeof(raw));
	raw.version_flags = vump4_be32(hdr);
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.params[0] = vump4_be32(hdr + 4);
	raw.params[1] = vump4_be32(hdr + 8);
	raw.params[2] = vump4_be32(hdr + 12);
	raw.params[3] = vump4_be32(hdr + 16);
	raw.params[4] = vump4_be32(hdr + 20);
	raw.params[5] = vump4_be32(hdr + 24);
	raw.params[6] = vump4_be32(hdr + 28);
	raw.params[7] = vump4_be32(hdr + 32);
	raw.params[8] = vump4_be32(hdr + 36);
	raw.params[9] = vump4_be32(hdr + 40);
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_aprf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4AprfRaw *out)
{
	uint8_t hdr[36];
	uint64_t bytes_read = 0;
	FflMp4AprfRaw raw;
	int ret;

	if (ctx == NULL || io == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size < 36)
		return VUMP4_ERR_FORMAT;

	ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
	if (ret != VUMP4_OK)
		return ret;

	ret = vump4_io_read(ctx, io, hdr, 36, &bytes_read);
	if (ret != VUMP4_OK)
		return ret;
	if (bytes_read != 36)
		return VUMP4_ERR_IO;

	vump4_memset(ctx, &raw, 0, sizeof(raw));
	raw.version_flags = vump4_be32(hdr);
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.params[0] = vump4_be32(hdr + 4);
	raw.params[1] = vump4_be32(hdr + 8);
	raw.params[2] = vump4_be32(hdr + 12);
	raw.params[3] = vump4_be32(hdr + 16);
	raw.params[4] = vump4_be32(hdr + 20);
	raw.params[5] = vump4_be32(hdr + 24);
	raw.params[6] = vump4_be32(hdr + 28);
	raw.params[7] = vump4_be32(hdr + 32);
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_mtdt_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  FflMp4MtdtHdrRaw *out)
{
	uint8_t hdr[2];
	uint64_t bytes_read = 0;
	FflMp4MtdtHdrRaw raw;
	int ret;

	if (ctx == NULL || io == NULL || out == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size < 2) {
		ret = VUMP4_ERR_FORMAT;
	} else {
		ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
		if (ret == VUMP4_OK) {
			ret = vump4_io_read(ctx, io, hdr, 2, &bytes_read);
			if (ret == VUMP4_OK) {
				if (bytes_read != 2) {
					ret = VUMP4_ERR_IO;
				} else {
					vump4_memset(ctx, &raw, 0, sizeof(raw));
					raw.entry_count = vump4_be16(hdr);
					raw.entries_offset = offset + 2;
					raw.entries_size = size - 2;
					vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
				}
			}
		}
	}
	return ret;
}

int fflmp4_parse_mtdf_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			  FflMp4MtdtHdrRaw *out)
{
	uint8_t hdr[2];
	uint64_t bytes_read = 0;
	FflMp4MtdtHdrRaw raw;
	int ret;

	if (ctx == NULL || io == NULL || out == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size < 2) {
		ret = VUMP4_ERR_FORMAT;
	} else {
		ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
		if (ret == VUMP4_OK) {
			ret = vump4_io_read(ctx, io, hdr, 2, &bytes_read);
			if (ret == VUMP4_OK) {
				if (bytes_read != 2) {
					ret = VUMP4_ERR_IO;
				} else {
					vump4_memset(ctx, &raw, 0, sizeof(raw));
					raw.entry_count = vump4_be16(hdr);
					raw.entries_offset = offset + 2;
					raw.entries_size = size - 2;
					vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
				}
			}
		}
	}
	return ret;
}

int fflmp4_parse_mtdt_entry_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			       FflMp4MtdtEntryRaw *out)
{
	uint8_t hdr[4];
	uint64_t bytes_read = 0;
	FflMp4MtdtEntryRaw raw;
	int ret;

	if (ctx == NULL || io == NULL || out == NULL) {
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
					vump4_memset(ctx, &raw, 0, sizeof(raw));
					raw.language = vump4_be16(hdr);
					raw.encoding = vump4_be16(hdr + 2);
					raw.data_offset = offset + 4;
					raw.data_size = size - 4;
					vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
				}
			}
		}
	}
	return ret;
}

int fflmp4_parse_mtdt_entry_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				uint64_t size, FflMp4MtdtEntryRaw *out)
{
	const uint8_t *p;
	FflMp4MtdtEntryRaw raw;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size < 4)
		return VUMP4_ERR_FORMAT;

	p = buf + (uintptr_t)offset;
	vump4_memset(ctx, &raw, 0, sizeof(raw));
	raw.language = vump4_be16(p);
	raw.encoding = vump4_be16(p + 2);
	raw.data_offset = offset + 4;
	raw.data_size = size - 4;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return ret;
}

int fflmp4_parse_time_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
			      uint64_t size, FflMp4TimeHdrRaw *out)
{
	const uint8_t *p;
	const uint8_t *end;
	FflMp4TimeHdrRaw raw;
	uint32_t version;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size < 24)
		return VUMP4_ERR_FORMAT;

	p = buf + (uintptr_t)offset;
	end = p + (uintptr_t)size;
	if (end - p < 4)
		return VUMP4_ERR_FORMAT;

	raw.version_flags = vump4_be32(p);
	version = raw.version_flags >> 24;
	p += 4;
	if (version != 0 && version != 1)
		return VUMP4_ERR_FORMAT;

	if (version == 1) {
		if (end - p < 16)
			return VUMP4_ERR_FORMAT;
		raw.creation_time = fflmp4_be64(p);
		raw.modification_time = fflmp4_be64(p + 8);
		p += 16;
	} else {
		if (end - p < 8)
			return VUMP4_ERR_FORMAT;
		raw.creation_time = vump4_be32(p);
		raw.modification_time = vump4_be32(p + 4);
		p += 8;
	}

	if (end - p < 12)
		return VUMP4_ERR_FORMAT;

	raw.timescale = vump4_be32(p);
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return ret;
}

int fflmp4_parse_list_hdr_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
			      uint64_t size, VuMp4ElstHdrRaw *out)
{
	const uint8_t *p;
	VuMp4ElstHdrRaw raw;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size < 8)
		return VUMP4_ERR_FORMAT;

	p = buf + (uintptr_t)offset;
	vump4_memset(ctx, &raw, 0, sizeof(raw));
	raw.version_flags = vump4_be32(p);
	raw.entry_count = vump4_be32(p + 4);
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.entries_offset = offset + 8;
	raw.entries_size = size - 8;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return ret;
}

int fflmp4_parse_prof_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out)
{
	uint8_t hdr[8];
	uint64_t bytes_read = 0;
	VuMp4ElstHdrRaw raw;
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
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.entry_count = vump4_be32(hdr + 4);
	raw.entries_offset = offset + 8;
	raw.entries_size = size - 8;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_iods(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, FflMp4IodsRaw *out)
{
	uint8_t hdr[4];
	uint64_t bytes_read = 0;
	FflMp4IodsRaw raw;
	int ret;

	if (ctx == NULL || io == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size < 4)
		return VUMP4_ERR_FORMAT;

	ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
	if (ret != VUMP4_OK)
		return ret;

	ret = vump4_io_read(ctx, io, hdr, 4, &bytes_read);
	if (ret != VUMP4_OK)
		return ret;
	if (bytes_read != 4)
		return VUMP4_ERR_IO;

	vump4_memset(ctx, &raw, 0, sizeof(raw));
	raw.version_flags = vump4_be32(hdr);
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.desc_offset = offset + 4;
	raw.desc_size = size - 4;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

/* MP4_IOD descriptor body; URL descriptors are not supported */
int fflmp4_parse_iod_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			 FflMp4IodRaw *out)
{
	const uint8_t *p;
	FflMp4IodRaw raw;
	uint16_t bits;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size < 7)
		return VUMP4_ERR_FORMAT;

	p = buf + (uintptr_t)offset;
	vump4_memset(ctx, &raw, 0, sizeof(raw));
	bits = vump4_be16(p);
	if (bits & 0x20)
		return VUMP4_ERR_FORMAT;
	raw.od_profile = p[2];
	raw.scene_profile = p[3];
	raw.audio_profile = p[4];
	raw.visual_profile = p[5];
	raw.graphics_profile = p[6];
	raw.desc_offset = offset + 7;
	raw.desc_size = size - 7;
	raw.bits = bits;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return ret;
}

/* ES_ID_Inc descriptor: the ID of a track */
int fflmp4_parse_es_id_inc_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			       uint32_t *out_track_id)
{
	uint32_t track_id;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || out_track_id == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size < 4) {
		ret = VUMP4_ERR_FORMAT;
	} else {
		vump4_memset(ctx, &track_id, 0, sizeof(track_id));
		track_id = vump4_be32(buf + (uintptr_t)offset);
		vump4_memcpy(ctx, out_track_id, sizeof(track_id), &track_id, sizeof(track_id));
	}
	return ret;
}

int fflmp4_parse_stts_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out)
{
	uint8_t hdr[8];
	uint64_t bytes_read = 0;
	VuMp4ElstHdrRaw raw;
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
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.entry_count = vump4_be32(hdr + 4);
	raw.entries_offset = offset + 8;
	raw.entries_size = size - 8;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_ctts_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out)
{
	uint8_t hdr[8];
	uint64_t bytes_read = 0;
	VuMp4ElstHdrRaw raw;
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
	raw.entry_count = vump4_be32(hdr + 4);
	if ((raw.version_flags >> 24) != 0 && (raw.version_flags >> 24) != 1)
		return VUMP4_ERR_FORMAT;

	raw.entries_offset = offset + 8;
	raw.entries_size = size - 8;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_stsc_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out)
{
	uint8_t hdr[8];
	uint64_t bytes_read = 0;
	VuMp4ElstHdrRaw raw;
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
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.entry_count = vump4_be32(hdr + 4);
	raw.entries_offset = offset + 8;
	raw.entries_size = size - 8;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_stsz_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, FflMp4StszRaw *out)
{
	uint8_t hdr[12];
	uint64_t bytes_read = 0;
	FflMp4StszRaw raw;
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
	raw.sample_size = vump4_be32(hdr + 4);
	raw.sample_count = vump4_be32(hdr + 8);
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.entries_offset = offset + 12;
	raw.entries_size = size - 12;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_stz2_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, FflMp4StszRaw *out)
{
	uint8_t hdr[12];
	uint64_t bytes_read = 0;
	FflMp4StszRaw raw;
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
	raw.field_size = hdr[7];
	raw.sample_count = vump4_be32(hdr + 8);
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;
	if (raw.field_size != 4 && raw.field_size != 8 && raw.field_size != 16)
		return VUMP4_ERR_FORMAT;

	raw.entries_offset = offset + 12;
	raw.entries_size = size - 12;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_stco_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out)
{
	uint8_t hdr[8];
	uint64_t bytes_read = 0;
	VuMp4ElstHdrRaw raw;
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
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.entry_count = vump4_be32(hdr + 4);
	raw.entries_offset = offset + 8;
	raw.entries_size = size - 8;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_stss_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, VuMp4ElstHdrRaw *out)
{
	uint8_t hdr[8];
	uint64_t bytes_read = 0;
	VuMp4ElstHdrRaw raw;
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
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.entry_count = vump4_be32(hdr + 4);
	raw.entries_offset = offset + 8;
	raw.entries_size = size - 8;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_tfra_hdr(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, FflMp4TfraRaw *out)
{
	uint8_t hdr[16];
	uint64_t bytes_read = 0;
	FflMp4TfraRaw raw;
	int ret;

	if (ctx == NULL || io == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size < 16)
		return VUMP4_ERR_FORMAT;

	ret = vump4_io_seek(ctx, io, (int64_t)offset, 0);
	if (ret != VUMP4_OK)
		return ret;

	ret = vump4_io_read(ctx, io, hdr, 16, &bytes_read);
	if (ret != VUMP4_OK)
		return ret;
	if (bytes_read != 16)
		return VUMP4_ERR_IO;

	vump4_memset(ctx, &raw, 0, sizeof(raw));
	raw.version_flags = vump4_be32(hdr);
	raw.track_id = vump4_be32(hdr + 4);
	raw.length_sizes = vump4_be32(hdr + 8);
	raw.entry_count = vump4_be32(hdr + 12);
	if ((raw.version_flags >> 24) != 0 && (raw.version_flags >> 24) != 1)
		return VUMP4_ERR_FORMAT;

	raw.entries_offset = offset + 16;
	raw.entries_size = size - 16;
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}

int fflmp4_parse_mfro(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, FflMp4MfroRaw *out)
{
	uint8_t hdr[8];
	uint64_t bytes_read = 0;
	FflMp4MfroRaw raw;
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
	if ((raw.version_flags >> 24) != 0)
		return VUMP4_ERR_FORMAT;

	raw.mfra_size = vump4_be32(hdr + 4);
	vump4_memcpy(ctx, out, sizeof(raw), &raw, sizeof(raw));
	return VUMP4_OK;
}
