/*
 * libFflMp4 - box tree parser (file, moov, trak, mdia, minf, stbl, mfra)
 */

#include "fflmp4_internal.h"

int fflmp4_parse_file(VuMp4Context *ctx, void *io, const FflMp4ParseOpts *opts, uint64_t offset,
		      uint64_t size, FflMp4FileInfo *info)
{
	int ret = VUMP4_OK;
	FflMp4MoofNode *moof = NULL;
	uint64_t pos = 0;
	int is_sony = 0;
	VuMp4BoxHeader hdr;
	VuMp4UuidRaw uuid;
	VuMp4ElstHdrRaw prof;

	if (ctx == NULL || io == NULL || opts == NULL || info == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
		goto cleanup;
	}

	while (size - pos >= 8) {
		ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
		if (ret != VUMP4_OK)
			goto cleanup;

		switch (hdr.type) {
		case FFLMP4_BOX_FTYP:
			if (info->ftyp.offset == 0)
				vump4_memcpy(ctx, &info->ftyp, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			break;

		case FFLMP4_BOX_UUID:
			ret = vump4_parse_uuid_io(ctx, io, hdr.payload_offset, hdr.payload_size, &is_sony,
						  &uuid);
			if (ret != VUMP4_OK)
				goto cleanup;

			switch (uuid.usertype[0]) {
			case FFLMP4_UUID_PROF:
				if (is_sony != 0 && info->prof.payload.offset == 0) {
					ret = fflmp4_parse_prof_hdr(ctx, io, uuid.payload_offset,
								    uuid.payload_size, &prof);
					if (ret != VUMP4_OK)
						goto cleanup;
					ret = fflmp4_parse_uuid_children(ctx, io, prof.entries_offset,
									 prof.entries_size,
									 prof.entry_count, &info->prof);
					if (ret != VUMP4_OK)
						goto cleanup;
					vump4_memcpy(ctx, &info->prof.box, sizeof(VuMp4Range),
						     &hdr.box_offset, sizeof(VuMp4Range));
					vump4_memcpy(ctx, &info->prof.payload, sizeof(VuMp4Range),
						     &uuid.payload_offset, sizeof(VuMp4Range));
				}
				break;

			case FFLMP4_UUID_MTSD:
				if (is_sony != 0 && info->mtsd.payload.offset == 0) {
					vump4_memcpy(ctx, &info->mtsd.box, sizeof(VuMp4Range),
						     &hdr.box_offset, sizeof(VuMp4Range));
					vump4_memcpy(ctx, &info->mtsd.payload, sizeof(VuMp4Range),
						     &uuid.payload_offset, sizeof(VuMp4Range));
				}
				break;

			case FFLMP4_UUID_LICI:
				if (is_sony != 0 && info->lici.payload.offset == 0) {
					ret = fflmp4_parse_uuid_children(ctx, io, uuid.payload_offset,
									 uuid.payload_size, 0xFFFFFFFFu,
									 &info->lici);
					if (ret != VUMP4_OK)
						goto cleanup;
					vump4_memcpy(ctx, &info->lici.box, sizeof(VuMp4Range),
						     &hdr.box_offset, sizeof(VuMp4Range));
					vump4_memcpy(ctx, &info->lici.payload, sizeof(VuMp4Range),
						     &uuid.payload_offset, sizeof(VuMp4Range));
				}
				break;

			case FFLMP4_UUID_XMP_0:
				if (uuid.usertype[1] == FFLMP4_UUID_XMP_1 && uuid.usertype[2] == FFLMP4_UUID_XMP_2 &&
				    uuid.usertype[3] == FFLMP4_UUID_XMP_3 && info->xmp.payload.offset == 0) {
					vump4_memcpy(ctx, &info->xmp.box, sizeof(VuMp4Range),
						     &hdr.box_offset, sizeof(VuMp4Range));
					vump4_memcpy(ctx, &info->xmp.payload, sizeof(VuMp4Range),
						     &uuid.payload_offset, sizeof(VuMp4Range));
				}
				break;
			}
			break;

		case FFLMP4_BOX_MOOV:
			if (info->moov.payload.offset == 0) {
				ret = fflmp4_parse_moov(ctx, io, hdr.payload_offset, hdr.payload_size,
							&info->moov);
				if (ret != VUMP4_OK)
					goto cleanup;
				vump4_memcpy(ctx, &info->moov.box, sizeof(VuMp4Range), &hdr.box_offset,
					     sizeof(VuMp4Range));
				vump4_memcpy(ctx, &info->moov.payload, sizeof(VuMp4Range),
					     &hdr.payload_offset, sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_MOOF:
			if (opts->all_moofs != 0 || info->moof_head == NULL) {
				FflMp4MoofNode *node;

				node = (FflMp4MoofNode *)vump4_pool_alloc(ctx, 1, sizeof(FflMp4MoofNode));
				if (node == NULL) {
					ret = VUMP4_ERR_NO_MEMORY;
					goto cleanup;
				}
				vump4_memcpy(ctx, &node->box, sizeof(VuMp4Range), &hdr.box_offset,
					     sizeof(VuMp4Range));
				node->next = NULL;
				if (info->moof_head != NULL) {
					info->moof_tail->next = node;
					info->moof_tail = info->moof_tail->next;
				} else {
					info->moof_head = node;
					info->moof_tail = node;
				}
			}
			break;

		case FFLMP4_BOX_MFRA:
			if (info->mfra.payload.offset == 0) {
				ret = fflmp4_parse_mfra(ctx, io, hdr.payload_offset, hdr.payload_size,
							&info->mfra);
				if (ret != VUMP4_OK)
					goto cleanup;
				vump4_memcpy(ctx, &info->mfra.box, sizeof(VuMp4Range), &hdr.box_offset,
					     sizeof(VuMp4Range));
				vump4_memcpy(ctx, &info->mfra.payload, sizeof(VuMp4Range),
					     &hdr.payload_offset, sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_MDRI:
			if (info->mdri.offset == 0) {
				vump4_memcpy(ctx, &info->mdri_box, sizeof(VuMp4Range), &hdr.box_offset,
					     sizeof(VuMp4Range));
				vump4_memcpy(ctx, &info->mdri, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;
		}

		/* without scan_all the walk stops at the first fragment */
		if (opts->scan_all == 0 && info->moof_head != NULL)
			break;

		pos += hdr.box_size;
	}

	if (info->moof_head != NULL && info->mfra.payload.offset == 0)
		ret = fflmp4_locate_mfra(ctx, io, size, &info->mfra);

cleanup:
	fflmp4_free_moof_list(ctx, moof);
	return ret;
}

int fflmp4_parse_edts(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4TrackBoxes *boxes)
{
	int ret = VUMP4_OK;
	uint64_t pos = 0;
	VuMp4BoxHeader hdr;
	VuMp4ElstHdrRaw elst;

	if (ctx == NULL || io == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		while (size - pos >= 8) {
			ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
			if (ret != VUMP4_OK)
				break;

			if (hdr.type == FFLMP4_BOX_ELST && boxes->elst.offset == 0) {
				ret = vump4_parse_elst_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							 &elst);
				if (ret != VUMP4_OK)
					break;
				boxes->elst_version_flags = elst.version_flags;
				boxes->elst_count = elst.entry_count;
				vump4_memcpy(ctx, &boxes->elst, sizeof(VuMp4Range), &elst.entries_offset,
					     sizeof(VuMp4Range));
			}

			pos += hdr.box_size;
		}
	}

	return ret;
}

int fflmp4_parse_trak(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4Track *track, FflMp4TrackBoxes *boxes)
{
	int ret = VUMP4_OK;
	uint64_t pos = 0;
	uint64_t mdia_seen = 0;
	uint64_t edts_seen = 0;
	int is_sony = 0;
	VuMp4BoxHeader hdr;
	VuMp4TkhdRaw tkhd;
	VuMp4UuidRaw uuid;

	if (ctx == NULL || io == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		while (size - pos >= 8) {
			ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
			if (ret != VUMP4_OK)
				break;

			switch (hdr.type) {
			case FFLMP4_BOX_TKHD:
				if (track != NULL && track->tkhd.offset == 0) {
					ret = vump4_parse_tkhd(ctx, io, hdr.payload_offset, hdr.payload_size,
							       &tkhd);
					if (ret == VUMP4_OK) {
						track->track_id = tkhd.track_id;
						vump4_memcpy(ctx, &track->tkhd, sizeof(VuMp4Range),
							     &hdr.payload_offset, sizeof(VuMp4Range));
					}
				}
				break;

			case FFLMP4_BOX_UUID:
				if (track != NULL && track->usmt.payload.offset == 0) {
					ret = vump4_parse_uuid_io(ctx, io, hdr.payload_offset, hdr.payload_size,
								  &is_sony, &uuid);
					if (ret == VUMP4_OK && is_sony != 0 && uuid.usertype[0] == FFLMP4_UUID_USMT) {
						ret = fflmp4_parse_uuid_children(ctx, io, uuid.payload_offset,
										 uuid.payload_size, 0xFFFFFFFFu,
										 &track->usmt);
						if (ret == VUMP4_OK)
							vump4_memcpy(ctx, &track->usmt.payload, sizeof(VuMp4Range),
								     &uuid.payload_offset, sizeof(VuMp4Range));
					}
				}
				break;

			case FFLMP4_BOX_MDIA:
				if (mdia_seen == 0) {
					ret = fflmp4_parse_mdia(ctx, io, hdr.payload_offset, hdr.payload_size,
								track, boxes);
					if (ret == VUMP4_OK)
						mdia_seen = hdr.payload_offset;
				}
				break;

			case FFLMP4_BOX_EDTS:
				if (boxes != NULL && edts_seen == 0) {
					ret = fflmp4_parse_edts(ctx, io, hdr.payload_offset, hdr.payload_size,
								boxes);
					if (ret == VUMP4_OK)
						edts_seen = hdr.payload_offset;
				}
				break;

			case FFLMP4_BOX_TREF:
				if (boxes != NULL && boxes->tref.offset == 0)
					vump4_memcpy(ctx, &boxes->tref, sizeof(VuMp4Range), &hdr.payload_offset,
						     sizeof(VuMp4Range));
				break;
			}
			if (ret != VUMP4_OK)
				break;

			pos += hdr.box_size;
		}
	}

	return ret;
}

int fflmp4_parse_uuid_children(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			       uint32_t count, FflMp4UuidBox *uuid)
{
	int ret = VUMP4_OK;
	FflMp4UuidChild *child = NULL;
	uint64_t pos = 0;
	uint32_t i;
	VuMp4BoxHeader hdr;
	FflMp4MtdtHdrRaw mtdt;
	FflMp4MtdtHdrRaw mtdf;

	if (ctx == NULL || io == NULL || uuid == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
		goto cleanup;
	}

	for (i = 0; i < count; i++) {
		if (size - pos < 8)
			break;

		ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
		if (ret != VUMP4_OK)
			goto cleanup;

		child = (FflMp4UuidChild *)vump4_pool_alloc(ctx, 1, sizeof(FflMp4UuidChild));
		if (child == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
			goto cleanup;
		}
		child->entry_count = 0xFFFFFFFFu;

		switch (hdr.type) {
		case FFLMP4_BOX_MTDT:
			ret = fflmp4_parse_mtdt_hdr(ctx, io, hdr.payload_offset, hdr.payload_size, &mtdt);
			if (ret != VUMP4_OK)
				goto cleanup;
			child->entry_count = mtdt.entry_count;
			vump4_memcpy(ctx, &child->data, sizeof(VuMp4Range), &mtdt.entries_offset,
				     sizeof(VuMp4Range));
			break;

		case FFLMP4_BOX_MTDF:
			ret = fflmp4_parse_mtdf_hdr(ctx, io, hdr.payload_offset, hdr.payload_size, &mtdf);
			if (ret != VUMP4_OK)
				goto cleanup;
			child->entry_count = mtdf.entry_count;
			vump4_memcpy(ctx, &child->data, sizeof(VuMp4Range), &mtdf.entries_offset,
				     sizeof(VuMp4Range));
			break;

		case FFLMP4_BOX_UASI:
		case FFLMP4_BOX_MVPL:
		case FFLMP4_BOX_MTSM:
			vump4_memcpy(ctx, &child->data, sizeof(VuMp4Range), &hdr.payload_offset,
				     sizeof(VuMp4Range));
			break;
		}

		child->type = hdr.type;
		vump4_memcpy(ctx, &child->box, sizeof(VuMp4Range), &hdr.box_offset, sizeof(VuMp4Range));
		vump4_memcpy(ctx, &child->payload, sizeof(VuMp4Range), &hdr.payload_offset,
			     sizeof(VuMp4Range));
		child->next = NULL;
		if (uuid->head == NULL)
			uuid->head = child;
		else
			uuid->tail->next = child;
		uuid->tail = child;
		child = NULL;

		pos += hdr.box_size;
	}

cleanup:
	fflmp4_free_uuid_children(ctx, child);
	return ret;
}

int fflmp4_parse_mdia(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4Track *track, FflMp4TrackBoxes *boxes)
{
	int ret = VUMP4_OK;
	uint64_t pos = 0;
	uint64_t minf_seen = 0;
	VuMp4BoxHeader hdr;
	VuMp4MdhdRaw mdhd;
	VuMp4HdlrRaw hdlr;

	if (ctx == NULL || io == NULL)
		return VUMP4_ERR_INVALID_ARG;

	while (size - pos >= 8) {
		ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
		if (ret != VUMP4_OK)
			return ret;

		switch (hdr.type) {
		case FFLMP4_BOX_MDHD:
			if (track != NULL && track->mdhd.offset == 0) {
				ret = vump4_parse_mdhd(ctx, io, hdr.payload_offset, hdr.payload_size, &mdhd);
				if (ret != VUMP4_OK)
					return ret;
				track->timescale = mdhd.timescale;
				track->duration = mdhd.duration;
				vump4_memcpy(ctx, &track->mdhd, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_HDLR:
			if (track != NULL && track->hdlr.offset == 0) {
				ret = vump4_parse_hdlr(ctx, io, hdr.payload_offset, hdr.payload_size, &hdlr);
				if (ret != VUMP4_OK)
					return ret;
				track->handler_type = hdlr.handler_type;
				vump4_memcpy(ctx, &track->hdlr_name, sizeof(VuMp4Range), &hdlr.name_offset,
					     sizeof(VuMp4Range));
				vump4_memcpy(ctx, &track->hdlr, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_MINF:
			if (boxes != NULL && minf_seen == 0) {
				ret = fflmp4_parse_minf(ctx, io, hdr.payload_offset, hdr.payload_size, boxes);
				if (ret != VUMP4_OK)
					return ret;
				minf_seen = hdr.payload_offset;
			}
			break;
		}

		pos += hdr.box_size;
	}

	return ret;
}

int fflmp4_parse_mfra(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4Mfra *mfra)
{
	int ret = VUMP4_OK;
	FflMp4TfraNode *tfra = NULL;
	uint64_t pos = 0;
	uint32_t entry_size = 0;
	VuMp4BoxHeader hdr;
	FflMp4TfraRaw raw;

	if (ctx == NULL || io == NULL || mfra == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
		goto cleanup;
	}

	while (size - pos >= 8) {
		ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
		if (ret != VUMP4_OK)
			goto cleanup;

		switch (hdr.type) {
		case FFLMP4_BOX_TFRA:
			tfra = (FflMp4TfraNode *)vump4_pool_alloc(ctx, 1, sizeof(FflMp4TfraNode));
			if (tfra == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
				goto cleanup;
			}
			ret = fflmp4_parse_tfra_hdr(ctx, io, hdr.payload_offset, hdr.payload_size, &raw);
			if (ret != VUMP4_OK)
				goto cleanup;
			tfra->version_flags = raw.version_flags;
			tfra->track_id = raw.track_id;
			tfra->length_sizes = raw.length_sizes;
			vump4_memcpy(ctx, &tfra->entries, sizeof(VuMp4Range), &raw.entries_offset,
				     sizeof(VuMp4Range));
			ret = fflmp4_calc_tfra_entry_size(raw.version_flags, raw.length_sizes, &entry_size);
			if (ret != VUMP4_OK)
				goto cleanup;
			ret = vump4_clamp_count(raw.entries_size, entry_size, raw.entry_count,
						&tfra->entry_count);
			if (ret != VUMP4_OK)
				goto cleanup;
			vump4_memcpy(ctx, &tfra->payload, sizeof(VuMp4Range), &hdr.payload_offset,
				     sizeof(VuMp4Range));
			tfra->next = NULL;
			if (mfra->head == NULL) {
				mfra->head = tfra;
				mfra->tail = tfra;
			} else {
				mfra->tail->next = tfra;
				mfra->tail = mfra->tail->next;
			}
			tfra = NULL;
			pos += hdr.box_size;
			break;

		case FFLMP4_BOX_MFRO:
			pos += hdr.box_size;
			break;

		default:
			pos += hdr.box_size;
			break;
		}
	}

cleanup:
	fflmp4_free_tfra_list(ctx, tfra);
	return ret;
}

int fflmp4_find_mfro(VuMp4Context *ctx, void *io, uint64_t file_size, int *out_found,
		     VuMp4BoxHeader *out_hdr)
{
	int ret = VUMP4_OK;
	int found = 0;
	VuMp4BoxHeader hdr;

	if (ctx == NULL || io == NULL || out_found == NULL || out_hdr == NULL)
		return VUMP4_ERR_INVALID_ARG;

	if (file_size >= 16) {
		/* mfro is the last box of the file: 16 bytes, or 24 with a large size */
		ret = vump4_parse_box_io(ctx, io, file_size - 16, 16, &hdr);
		if (ret != VUMP4_OK)
			return ret;
		if (hdr.type == FFLMP4_BOX_MFRO) {
			found = 1;
		} else if (file_size >= 24) {
			ret = vump4_parse_box_io(ctx, io, file_size - 24, 24, &hdr);
			if (ret != VUMP4_OK)
				return ret;
			if (hdr.type == FFLMP4_BOX_MFRO)
				found = 1;
		}
	}

	*out_found = found;
	if (found != 0)
		vump4_memcpy(ctx, out_hdr, sizeof(VuMp4BoxHeader), &hdr, sizeof(VuMp4BoxHeader));
	return ret;
}

int fflmp4_locate_mfra(VuMp4Context *ctx, void *io, uint64_t file_size, FflMp4Mfra *mfra)
{
	int ret;
	int found;
	VuMp4BoxHeader hdr;
	FflMp4MfroRaw mfro;

	if (ctx == NULL || io == NULL || mfra == NULL)
		return VUMP4_ERR_INVALID_ARG;

	found = 0;
	ret = fflmp4_find_mfro(ctx, io, file_size, &found, &hdr);
	if (ret != VUMP4_OK || found == 0)
		return ret;

	ret = fflmp4_parse_mfro(ctx, io, hdr.payload_offset, hdr.payload_size, &mfro);
	if (ret != VUMP4_OK || file_size < mfro.mfra_size)
		return ret;

	ret = vump4_parse_box_io(ctx, io, file_size - mfro.mfra_size, mfro.mfra_size, &hdr);
	if (ret != VUMP4_OK || hdr.type != FFLMP4_BOX_MFRA || mfra->payload.offset != 0)
		return ret;

	ret = fflmp4_parse_mfra(ctx, io, hdr.payload_offset, hdr.payload_size, mfra);
	if (ret != VUMP4_OK)
		return ret;
	vump4_memcpy(ctx, &mfra->box, sizeof(VuMp4Range), &hdr.box_offset, sizeof(VuMp4Range));
	vump4_memcpy(ctx, &mfra->payload, sizeof(VuMp4Range), &hdr.payload_offset, sizeof(VuMp4Range));
	return ret;
}

int fflmp4_parse_dinf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4TrackBoxes *boxes)
{
	int ret = VUMP4_OK;
	uint64_t pos = 0;
	VuMp4BoxHeader hdr;
	VuMp4ElstHdrRaw dref;

	if (ctx == NULL || io == NULL || boxes == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		while (size - pos >= 8) {
			ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
			if (ret != VUMP4_OK)
				break;

			if (hdr.type == FFLMP4_BOX_DREF && boxes->dref.offset == 0) {
				ret = vump4_parse_dref_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							 &dref);
				if (ret != VUMP4_OK)
					break;
				boxes->dref_count = dref.entry_count;
				vump4_memcpy(ctx, &boxes->dref, sizeof(VuMp4Range), &dref.entries_offset,
					     sizeof(VuMp4Range));
			}

			pos += hdr.box_size;
		}
	}

	return ret;
}

int fflmp4_parse_minf(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4TrackBoxes *boxes)
{
	int ret = VUMP4_OK;
	uint64_t pos = 0;
	uint64_t dinf_seen = 0;
	uint64_t stbl_seen = 0;
	uint32_t sthd_vf;
	VuMp4BoxHeader hdr;

	if (ctx == NULL || io == NULL || boxes == NULL)
		return VUMP4_ERR_INVALID_ARG;

	while (size - pos >= 8) {
		ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
		if (ret != VUMP4_OK)
			return ret;

		switch (hdr.type) {
		case FFLMP4_BOX_VMHD:
		case FFLMP4_BOX_SMHD:
		case FFLMP4_BOX_NMHD:
		case FFLMP4_BOX_HMHD:
			if (boxes->media_header.offset == 0) {
				boxes->media_header_type = hdr.type;
				if (hdr.type == FFLMP4_BOX_NMHD) {
					/* the subtitle track's null media header carries sthd */
					ret = vump4_parse_sthd(ctx, io, hdr.payload_offset, hdr.payload_size,
							       &sthd_vf);
					if (ret != VUMP4_OK)
						return ret;
				}
				vump4_memcpy(ctx, &boxes->media_header, sizeof(VuMp4Range),
					     &hdr.payload_offset, sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_DINF:
			if (dinf_seen == 0) {
				ret = fflmp4_parse_dinf(ctx, io, hdr.payload_offset, hdr.payload_size, boxes);
				if (ret != VUMP4_OK)
					return ret;
				dinf_seen = hdr.payload_offset;
			}
			break;

		case FFLMP4_BOX_STBL:
			if (stbl_seen == 0) {
				ret = fflmp4_parse_stbl(ctx, io, hdr.payload_offset, hdr.payload_size, boxes);
				if (ret != VUMP4_OK)
					return ret;
				stbl_seen = hdr.payload_offset;
			}
			break;
		}

		pos += hdr.box_size;
	}

	return ret;
}

int fflmp4_parse_moov(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4Moov *moov)
{
	int ret = VUMP4_OK;
	FflMp4Track *pending = NULL;
	uint64_t pos = 0;
	uint64_t mvex_seen = 0;
	int is_sony = 0;
	VuMp4BoxHeader hdr;
	VuMp4MvhdRaw mvhd;
	VuMp4UuidRaw uuid;
	FflMp4IodsRaw iods;

	if (ctx == NULL || io == NULL || moov == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
		goto cleanup;
	}

	while (size - pos >= 8) {
		ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
		if (ret != VUMP4_OK)
			goto cleanup;

		switch (hdr.type) {
		case FFLMP4_BOX_MVHD:
			if (moov->mvhd.offset == 0) {
				ret = vump4_parse_mvhd(ctx, io, hdr.payload_offset, hdr.payload_size, &mvhd);
				if (ret != VUMP4_OK)
					goto cleanup;
				moov->timescale = mvhd.timescale;
				vump4_memcpy(ctx, &moov->mvhd, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_UUID:
			if (moov->usmt.payload.offset == 0) {
				ret = vump4_parse_uuid_io(ctx, io, hdr.payload_offset, hdr.payload_size,
							  &is_sony, &uuid);
				if (ret != VUMP4_OK)
					goto cleanup;
				if (is_sony != 0 && uuid.usertype[0] == FFLMP4_UUID_USMT) {
					ret = fflmp4_parse_uuid_children(ctx, io, uuid.payload_offset,
									 uuid.payload_size, 0xFFFFFFFFu,
									 &moov->usmt);
					if (ret != VUMP4_OK)
						goto cleanup;
					vump4_memcpy(ctx, &moov->usmt.box, sizeof(VuMp4Range),
						     &hdr.box_offset, sizeof(VuMp4Range));
					vump4_memcpy(ctx, &moov->usmt.payload, sizeof(VuMp4Range),
						     &uuid.payload_offset, sizeof(VuMp4Range));
				}
			}
			break;

		case FFLMP4_BOX_TRAK: {
			FflMp4Track *track;

			track = (FflMp4Track *)vump4_pool_alloc(ctx, 1, sizeof(FflMp4Track));
			if (track == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
				goto cleanup;
			}
			ret = fflmp4_parse_trak(ctx, io, hdr.payload_offset, hdr.payload_size, track, NULL);
			if (ret != VUMP4_OK)
				goto cleanup;
			vump4_memcpy(ctx, &track->box, sizeof(VuMp4Range), &hdr.box_offset,
				     sizeof(VuMp4Range));
			vump4_memcpy(ctx, &track->payload, sizeof(VuMp4Range), &hdr.payload_offset,
				     sizeof(VuMp4Range));
			track->next = NULL;
			if (moov->trak_head != NULL) {
				moov->trak_tail->next = track;
				moov->trak_tail = moov->trak_tail->next;
			} else {
				moov->trak_head = track;
				moov->trak_tail = track;
			}
			break;
		}

		case FFLMP4_BOX_MVEX:
			if (mvex_seen == 0) {
				ret = fflmp4_parse_mvex(ctx, io, hdr.payload_offset, hdr.payload_size, moov);
				if (ret != VUMP4_OK)
					goto cleanup;
				mvex_seen = hdr.payload_offset;
			}
			break;

		case FFLMP4_BOX_IODS:
			if (moov->iods.offset == 0) {
				ret = fflmp4_parse_iods(ctx, io, hdr.payload_offset, hdr.payload_size, &iods);
				if (ret != VUMP4_OK)
					goto cleanup;
				vump4_memcpy(ctx, &moov->iods_desc, sizeof(VuMp4Range), &iods.desc_offset,
					     sizeof(VuMp4Range));
				vump4_memcpy(ctx, &moov->iods, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;
		}

		pos += hdr.box_size;
	}

cleanup:
	fflmp4_free_track_list(ctx, pending);
	return ret;
}

int fflmp4_parse_mvex(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4Moov *moov)
{
	int ret = VUMP4_OK;
	VuMp4TrexNode *pending = NULL;
	uint64_t pos = 0;
	VuMp4BoxHeader hdr;
	VuMp4MehdRaw mehd;
	VuMp4TrexRaw trex_raw;

	if (ctx == NULL || io == NULL || moov == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
		goto cleanup;
	}

	while (size - pos >= 8) {
		ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
		if (ret != VUMP4_OK)
			goto cleanup;

		switch (hdr.type) {
		case FFLMP4_BOX_MEHD:
			if (moov->mehd.offset == 0) {
				ret = vump4_parse_mehd(ctx, io, hdr.payload_offset, hdr.payload_size, &mehd);
				if (ret != VUMP4_OK)
					goto cleanup;
				moov->fragment_duration = mehd.fragment_duration;
				vump4_memcpy(ctx, &moov->mehd, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_TREX: {
			VuMp4TrexNode *trex;

			trex = (VuMp4TrexNode *)vump4_pool_alloc(ctx, 1, sizeof(VuMp4TrexNode));
			if (trex == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
				goto cleanup;
			}
			ret = vump4_parse_trex(ctx, io, hdr.payload_offset, hdr.payload_size, &trex_raw);
			if (ret != VUMP4_OK)
				goto cleanup;
			trex->track_id = trex_raw.track_id;
			trex->default_sample_desc_index = trex_raw.default_sample_desc_index;
			trex->default_sample_duration = trex_raw.default_sample_duration;
			trex->default_sample_size = trex_raw.default_sample_size;
			trex->default_sample_flags = trex_raw.default_sample_flags;
			vump4_memcpy(ctx, &trex->range, sizeof(VuMp4Range), &hdr.payload_offset,
				     sizeof(VuMp4Range));
			trex->next = NULL;
			if (moov->trex_head != NULL) {
				moov->trex_tail->next = trex;
				moov->trex_tail = moov->trex_tail->next;
			} else {
				moov->trex_head = trex;
				moov->trex_tail = trex;
			}
			break;
		}
		}

		pos += hdr.box_size;
	}

cleanup:
	vump4_free_trex_list(ctx, pending);
	return ret;
}

int fflmp4_parse_stbl(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
		      FflMp4TrackBoxes *boxes)
{
	int ret = VUMP4_OK;
	uint64_t pos = 0;
	VuMp4BoxHeader hdr;
	VuMp4ElstHdrRaw list;
	FflMp4StszRaw stsz;
	uint64_t entries_size;
	uint32_t field_size;

	if (ctx == NULL || io == NULL || boxes == NULL)
		return VUMP4_ERR_INVALID_ARG;

	while (size - pos >= 8) {
		ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
		if (ret != VUMP4_OK)
			return ret;

		switch (hdr.type) {
		case FFLMP4_BOX_STSD:
			if (boxes->stsd.offset == 0) {
				ret = vump4_parse_stsd_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							   &list);
				if (ret != VUMP4_OK)
					return ret;
				boxes->stsd_count = list.entry_count;
				vump4_memcpy(ctx, &boxes->stsd, sizeof(VuMp4Range), &list.entries_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_STTS:
			if (boxes->stts_box.offset == 0) {
				ret = fflmp4_parse_stts_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							    &list);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stts, sizeof(VuMp4Range), &list.entries_offset,
					     sizeof(VuMp4Range));
				ret = vump4_clamp_count(list.entries_size, 8, list.entry_count,
							&boxes->stts_count);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stts_box, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_CTTS:
			if (boxes->ctts_box.offset == 0) {
				ret = fflmp4_parse_ctts_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							    &list);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->ctts, sizeof(VuMp4Range), &list.entries_offset,
					     sizeof(VuMp4Range));
				boxes->ctts_version = list.version_flags >> 24;
				ret = vump4_clamp_count(list.entries_size, 8, list.entry_count,
							&boxes->ctts_count);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->ctts_box, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_STSC:
			if (boxes->stsc_box.offset == 0) {
				ret = fflmp4_parse_stsc_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							    &list);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stsc, sizeof(VuMp4Range), &list.entries_offset,
					     sizeof(VuMp4Range));
				ret = vump4_clamp_count(list.entries_size, 12, list.entry_count,
							&boxes->stsc_count);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stsc_box, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_STSZ:
			if (boxes->stsz_box.offset == 0) {
				boxes->stsz_type = hdr.type;
				ret = fflmp4_parse_stsz_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							    &stsz);
				if (ret != VUMP4_OK)
					return ret;
				boxes->sample_size = stsz.sample_size;
				boxes->field_size = stsz.field_size;
				if (stsz.sample_size == 0) {
					ret = vump4_clamp_count(stsz.entries_size, 4, stsz.sample_count,
								&boxes->sample_count);
					if (ret != VUMP4_OK)
						return ret;
				} else {
					boxes->sample_count = stsz.sample_count;
				}
				vump4_memcpy(ctx, &boxes->stsz, sizeof(VuMp4Range), &stsz.entries_offset,
					     sizeof(VuMp4Range));
				vump4_memcpy(ctx, &boxes->stsz_box, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_STZ2:
			if (boxes->stsz_box.offset == 0) {
				boxes->stsz_type = hdr.type;
				ret = fflmp4_parse_stz2_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							    &stsz);
				if (ret != VUMP4_OK)
					return ret;
				boxes->sample_size = stsz.sample_size;
				boxes->field_size = stsz.field_size;
				entries_size = stsz.entries_size;
				field_size = stsz.field_size;
				if (field_size == 4) {
					/* two samples per byte: count in nibbles */
					entries_size <<= 1;
					field_size <<= 1;
				}
				ret = vump4_clamp_count(entries_size, field_size >> 3, stsz.sample_count,
							&boxes->sample_count);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stsz, sizeof(VuMp4Range), &stsz.entries_offset,
					     sizeof(VuMp4Range));
				vump4_memcpy(ctx, &boxes->stsz_box, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_STCO:
			if (boxes->stco_box.offset == 0) {
				boxes->stco_type = hdr.type;
				ret = fflmp4_parse_stco_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							    &list);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stco, sizeof(VuMp4Range), &list.entries_offset,
					     sizeof(VuMp4Range));
				ret = vump4_clamp_count(list.entries_size, 4, list.entry_count,
							&boxes->chunk_count);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stco_box, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_CO64:
			if (boxes->stco_box.offset == 0) {
				boxes->stco_type = hdr.type;
				ret = fflmp4_parse_stco_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							    &list);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stco, sizeof(VuMp4Range), &list.entries_offset,
					     sizeof(VuMp4Range));
				ret = vump4_clamp_count(list.entries_size, 8, list.entry_count,
							&boxes->chunk_count);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stco_box, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;

		case FFLMP4_BOX_STSS:
			if (boxes->stss_box.offset == 0) {
				ret = fflmp4_parse_stss_hdr(ctx, io, hdr.payload_offset, hdr.payload_size,
							    &list);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stss, sizeof(VuMp4Range), &list.entries_offset,
					     sizeof(VuMp4Range));
				ret = vump4_clamp_count(list.entries_size, 4, list.entry_count,
							&boxes->stss_count);
				if (ret != VUMP4_OK)
					return ret;
				vump4_memcpy(ctx, &boxes->stss_box, sizeof(VuMp4Range), &hdr.payload_offset,
					     sizeof(VuMp4Range));
			}
			break;
		}

		pos += hdr.box_size;
	}

	return ret;
}

/* MTDT entry: 16-bit size, fourcc, then the body */
int fflmp4_parse_mtdt_entry_box_io(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t avail,
				   VuMp4BoxHeader *out)
{
	uint32_t type = 0;
	uint32_t hdr_len = 0;
	uint64_t size = 0;
	int ret;

	if (ctx == NULL || io == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (avail < 6)
		return VUMP4_ERR_FORMAT;

	ret = fflmp4_read_mtdt_entry_hdr_io(ctx, io, offset, avail, &type, &size, &hdr_len);
	if (ret != VUMP4_OK)
		return ret;
	if (size < hdr_len)
		return VUMP4_ERR_FORMAT;
	if (size > avail)
		size = avail;

	vump4_memset(ctx, out, 0, sizeof(VuMp4BoxHeader));
	out->box_offset = offset;
	out->type = type;
	out->box_size = size;
	out->payload_offset = offset + hdr_len;
	out->payload_size = size - hdr_len;
	return ret;
}

int fflmp4_parse_mtdt_entry_box_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				    uint64_t avail, VuMp4BoxHeader *out)
{
	uint32_t type = 0;
	uint32_t hdr_len = 0;
	uint64_t size = 0;
	int ret;

	if (ctx == NULL || buf == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (avail < 6)
		return VUMP4_ERR_FORMAT;

	ret = fflmp4_read_mtdt_entry_hdr_mem(ctx, buf, offset, avail, &type, &size, &hdr_len);
	if (ret != VUMP4_OK)
		return ret;
	if (size < hdr_len)
		return VUMP4_ERR_FORMAT;
	if (size > avail)
		size = avail;

	vump4_memset(ctx, out, 0, sizeof(VuMp4BoxHeader));
	out->box_offset = offset;
	out->type = type;
	out->box_size = size;
	out->payload_offset = offset + hdr_len;
	out->payload_size = size - hdr_len;
	return ret;
}

/* which of the optional top-level boxes the file has */
int fflmp4_get_box_flags(const FflMp4FileInfo *info, uint32_t *out_flags)
{
	uint32_t flags;
	int ret = VUMP4_OK;

	if (info == NULL || out_flags == NULL)
		return VUMP4_ERR_INVALID_ARG;

	flags = info->moov.mehd.offset != 0;
	if (info->moov.trex_head != NULL)
		flags |= FFLMP4_HAS_MVEX;
	if (info->moof_head != NULL)
		flags |= FFLMP4_HAS_MOOF;
	if (info->mfra.payload.offset != 0)
		flags |= FFLMP4_HAS_MFRA;
	if (info->ftyp.offset != 0)
		flags |= FFLMP4_HAS_FTYP;
	if (info->prof.payload.offset != 0)
		flags |= FFLMP4_HAS_PROF;
	if (info->moov.payload.offset != 0)
		flags |= FFLMP4_HAS_MOOV;
	if (info->moov.iods.offset != 0)
		flags |= FFLMP4_HAS_IODS;
	if (info->lici.payload.offset != 0)
		flags |= FFLMP4_HAS_LICI;
	if (info->mtsd.payload.offset != 0)
		flags |= FFLMP4_HAS_MTSD;
	if (info->xmp.payload.offset != 0)
		flags |= FFLMP4_HAS_XMP;
	if (info->mdri.offset != 0)
		flags |= FFLMP4_HAS_MDRI;
	*out_flags = flags;
	return ret;
}

/* the entries of an MTDT box; values up to `max_loaded` bytes are read into memory */
int fflmp4_parse_mtdf_entries(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      uint32_t count, FflMp4MtdfList *list)
{
	FflMp4MtdfEntry *entry = NULL;
	VuMp4BoxHeader box;
	FflMp4MtdtEntryRaw raw;
	uint64_t pos = 0;
	uint32_t i;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		for (i = 0; i < count; i++) {
			if (size - pos < 6)
				break;
			ret = fflmp4_parse_mtdt_entry_box_mem(ctx, buf, offset + pos, size - pos, &box);
			if (ret != VUMP4_OK)
				break;
			entry = vump4_pool_alloc(ctx, 1, sizeof(FflMp4MtdfEntry));
			if (entry == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
				break;
			}
			ret = fflmp4_parse_mtdt_entry_mem(ctx, buf, box.payload_offset, box.payload_size,
							  &raw);
			if (ret != VUMP4_OK)
				break;
			entry->language = raw.language & 0x7FFF;
			entry->encoding = raw.encoding;
			ret = vump4_mem_dup_slice(ctx, buf, raw.data_offset, raw.data_size, 0, &entry->value);
			if (ret != VUMP4_OK)
				break;
			entry->type = box.type;
			entry->next = NULL;
			if (list->head != NULL)
				list->tail->next = entry;
			else
				list->head = entry;
			list->tail = entry;
			pos += box.box_size;
			entry = NULL;
		}
	}
	ff4_free_meta_item_list(ctx, (Ff4MetaItemNode *)entry);
	return ret;
}

int fflmp4_read_mtdf_entries(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			     uint32_t count, FflMp4MtdfList *list)
{
	uint8_t *buf = NULL;
	uint64_t read = 0;
	int ret;

	if (ctx == NULL || io == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		buf = vump4_pool_alloc(ctx, 1, size);
		if (buf == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			ret = vump4_io_seek(ctx, io, offset, 0);
			if (ret == VUMP4_OK) {
				ret = vump4_io_read(ctx, io, buf, size, &read);
				if (ret == VUMP4_OK) {
					if (read != size)
						ret = VUMP4_ERR_IO;
					else
						ret = fflmp4_parse_mtdf_entries(ctx, buf, 0, size, count, list);
				}
			}
		}
	}
	vump4_pool_free(ctx, buf);
	return ret;
}

int fflmp4_parse_mdst_entries(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      uint32_t count, FflMp4MdstList *list)
{
	Ff4NodeTriple *node = NULL;
	const uint8_t *p;
	const uint8_t *end;
	uint32_t i;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		p = buf + (uintptr_t)offset;
		end = p + (uintptr_t)size;
		for (i = 0; i < count; i++) {
			if (end - p < 20)
				break;
			node = vump4_pool_alloc(ctx, 1, sizeof(Ff4NodeTriple));
			if (node == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
				break;
			}
			node->a = vump4_be32(p);
			node->b = vump4_be32(p + 4);
			node->c = vump4_be32(p + 8);
			node->next = NULL;
			p += 20;
			if (list->head != NULL)
				list->tail->next = node;
			else
				list->head = node;
			list->tail = node;
			node = NULL;
		}
	}
	ff4_free_triple_list(ctx, node);
	return ret;
}

/* the dref header inside a dinf box */
int fflmp4_parse_dinf_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  VuMp4ElstHdrRaw *out)
{
	VuMp4BoxHeader box;
	VuMp4ElstHdrRaw hdr;
	uint64_t pos = 0;
	int found = 0;
	int ret;

	if (ctx == NULL || buf == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size < 8)
		return VUMP4_ERR_NOT_FOUND;
	for (;;) {
		ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &box);
		if (ret != VUMP4_OK)
			break;
		if (box.type == FOURCC_DREF && !found) {
			ret = fflmp4_parse_dref_hdr_mem(ctx, buf, box.payload_offset, box.payload_size, &hdr);
			if (ret != VUMP4_OK)
				break;
			vump4_memcpy(ctx, out, sizeof(*out), &hdr, sizeof(hdr));
			found = 1;
		}
		pos += box.box_size;
		if (size - pos < 8) {
			if (!found)
				ret = VUMP4_ERR_NOT_FOUND;
			break;
		}
	}
	return ret;
}

int fflmp4_parse_mtsm_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  FflMp4MtsmList *list)
{
	FflMp4MtsmEntry *entry = NULL;
	FflMp4MtsmHeader *mthd = NULL;
	VuMp4DrefList *dref = NULL;
	FflMp4SampleDescList *stsd = NULL;
	FflMp4MdstList *mdst = NULL;
	VuMp4BoxHeader box;
	VuMp4ElstHdrRaw hdr;
	FflMp4TimeHdrRaw time;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		entry = vump4_pool_alloc(ctx, 1, sizeof(FflMp4MtsmEntry));
		if (entry == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			while (size - pos >= 6) {
				ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &box);
				if (ret != VUMP4_OK)
					break;
				switch (box.type) {
				case FOURCC_STSD:
					if (entry->stsd != NULL)
						break;
					ret = fflmp4_parse_stsd_hdr_mem(ctx, buf, box.payload_offset,
									box.payload_size, &hdr);
					if (ret != VUMP4_OK)
						break;
					stsd = vump4_pool_alloc(ctx, 1, sizeof(FflMp4SampleDescList));
					if (stsd == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
						break;
					}
					ret = fflmp4_parse_sample_entries_mem(ctx, buf, hdr.entries_offset,
									      hdr.entries_size,
									      FFLMP4_HANDLER_MTSM,
									      hdr.entry_count, stsd);
					if (ret != VUMP4_OK)
						break;
					entry->stsd = stsd;
					stsd = NULL;
					break;
				case FOURCC_DINF:
					if (entry->dref != NULL)
						break;
					ret = fflmp4_parse_dinf_mem(ctx, buf, box.payload_offset, box.payload_size,
								    &hdr);
					if (ret != VUMP4_OK && ret != VUMP4_ERR_NOT_FOUND)
						break;
					if (ret != VUMP4_OK) {
						ret = VUMP4_OK;
						break;
					}
					dref = vump4_pool_alloc(ctx, 1, sizeof(VuMp4DrefList));
					if (dref == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
						break;
					}
					ret = vump4_parse_dref_entries_mem(ctx, buf, hdr.entries_offset,
									   hdr.entries_size, hdr.entry_count,
									   dref);
					if (ret != VUMP4_OK)
						break;
					entry->dref = dref;
					dref = NULL;
					break;
				case FFLMP4_BOX_MTHD:
					if (entry->mthd != NULL)
						break;
					mthd = vump4_pool_alloc(ctx, 1, sizeof(FflMp4MtsmHeader));
					if (mthd == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
						break;
					}
					ret = fflmp4_parse_time_hdr_mem(ctx, buf, box.payload_offset,
									box.payload_size, &time);
					if (ret != VUMP4_OK)
						break;
					mthd->creation_time = time.creation_time;
					mthd->modification_time = time.modification_time;
					mthd->mtsm_id = time.timescale;
					entry->mthd = mthd;
					mthd = NULL;
					break;
				case FFLMP4_BOX_MDST:
					if (entry->mdst != NULL)
						break;
					mdst = vump4_pool_alloc(ctx, 1, sizeof(FflMp4MdstList));
					if (mdst == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
						break;
					}
					ret = fflmp4_parse_list_hdr_mem(ctx, buf, box.payload_offset,
									box.payload_size, &hdr);
					if (ret != VUMP4_OK)
						break;
					ret = fflmp4_parse_mdst_entries(ctx, buf, hdr.entries_offset,
									hdr.entries_size, hdr.entry_count, mdst);
					if (ret != VUMP4_OK)
						break;
					entry->mdst = mdst;
					mdst = NULL;
					break;
				default:
					break;
				}
				if (ret != VUMP4_OK)
					break;
				pos += box.box_size;
			}
			if (ret == VUMP4_OK) {
				entry->next = NULL;
				if (list->head != NULL)
					list->tail->next = entry;
				else
					list->head = entry;
				list->tail = entry;
				entry = NULL;
			}
		}
	}
	vump4_free_dref_list_box(ctx, dref);
	fflmp4_free_sample_desc_list(ctx, stsd);
	fflmp4_free_mtsm_header(ctx, mthd);
	fflmp4_free_mdst(ctx, mdst);
	fflmp4_free_mtsm_entries(ctx, entry);
	return ret;
}

int fflmp4_read_mtsm(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, FflMp4MtsmList *list)
{
	uint8_t *buf = NULL;
	uint64_t read = 0;
	int ret;

	if (ctx == NULL || io == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		buf = vump4_pool_alloc(ctx, 1, size);
		if (buf == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			ret = vump4_io_seek(ctx, io, offset, 0);
			if (ret == VUMP4_OK) {
				ret = vump4_io_read(ctx, io, buf, size, &read);
				if (ret == VUMP4_OK) {
					if (read != size)
						ret = VUMP4_ERR_IO;
					else
						ret = fflmp4_parse_mtsm_mem(ctx, buf, 0, size, list);
				}
			}
		}
	}
	vump4_pool_free(ctx, buf);
	return ret;
}

/* IPMP descriptors of an IPMP_DescriptorUpdate command */
int fflmp4_parse_ipmp_update_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
				 Ff4MetaDataList *list)
{
	Ff4MetaItemNode *node = NULL;
	FflMp4IpmpRaw raw;
	VuMp4BoxHeader desc;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size >= 2) {
		for (;;) {
			ret = vump4_parse_desc_mem(ctx, buf, offset + pos, size - pos, &desc);
			if (ret != VUMP4_OK)
				break;
			if (desc.type == FFLMP4_OD_TAG_IPMP) {
				node = vump4_pool_alloc(ctx, 1, sizeof(Ff4MetaItemNode));
				if (node == NULL) {
					ret = VUMP4_ERR_NO_MEMORY;
					break;
				}
				ret = fflmp4_parse_ipmp_desc(ctx, buf, desc.payload_offset, desc.payload_size, &raw);
				if (ret != VUMP4_OK)
					break;
				node->tag = raw.id;
				node->flags = raw.type;
				vump4_memcpy(ctx, &node->data, sizeof(VuMp4BufSlice), &raw.data, sizeof(raw.data));
				raw.data.data = NULL;
				node->next = NULL;
				if (list->dataHead != NULL) {
					list->dataTail->next = node;
					list->dataTail = node;
				} else {
					list->dataHead = node;
					list->dataTail = node;
				}
				node = NULL;
			}
			pos += desc.box_size;
			if (size - pos < 2)
				break;
		}
	}
	ff4_free_meta_list(ctx, node);
	return ret;
}

/* ES_ID_Ref and IPMP_DescriptorPointer children of an object descriptor */
int fflmp4_parse_od_children_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
				 Ff4TrefEntry *od)
{
	Ff4NodeU32 *ref = NULL;
	Ff4NodeU8 *ptr = NULL;
	VuMp4BoxHeader desc;
	uint16_t es_id;
	uint8_t ipmp_id;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || od == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size >= 2) {
		for (;;) {
			ret = vump4_parse_desc_mem(ctx, buf, offset + pos, size - pos, &desc);
			if (ret != VUMP4_OK)
				break;
			if (desc.type == FFLMP4_OD_TAG_ES_ID_REF) {
				ref = vump4_pool_alloc(ctx, 1, sizeof(Ff4NodeU32));
				if (ref == NULL) {
					ret = VUMP4_ERR_NO_MEMORY;
					break;
				}
				ret = fflmp4_parse_es_id_ref(ctx, buf, desc.payload_offset, desc.payload_size, &es_id);
				if (ret != VUMP4_OK)
					break;
				ref->next = NULL;
				ref->value = es_id;
				if (od->trackIds != NULL) {
					od->trackIdsTail->next = ref;
					od->trackIdsTail = ref;
				} else {
					od->trackIds = ref;
					od->trackIdsTail = ref;
				}
				ref = NULL;
			} else if (desc.type == FFLMP4_OD_TAG_IPMP_PTR) {
				ptr = vump4_pool_alloc(ctx, 1, sizeof(Ff4NodeU8));
				if (ptr == NULL) {
					ret = VUMP4_ERR_NO_MEMORY;
					break;
				}
				ret = fflmp4_parse_ipmp_ptr(ctx, buf, desc.payload_offset, desc.payload_size, &ipmp_id);
				if (ret != VUMP4_OK)
					break;
				ptr->value = ipmp_id;
				ptr->next = NULL;
				if (od->extraIds != NULL) {
					od->extraIdsTail->next = ptr;
					od->extraIdsTail = ptr;
				} else {
					od->extraIds = ptr;
					od->extraIdsTail = ptr;
				}
				ptr = NULL;
			}
			pos += desc.box_size;
			if (size - pos < 2)
				break;
		}
	}
	ff4_free_track_id_list(ctx, ref);
	ff4_free_id_list(ctx, ptr);
	return ret;
}

/* object descriptors of an ObjectDescriptorUpdate command */
int fflmp4_parse_od_update_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			       Ff4MetaDataList *list)
{
	Ff4TrefEntry *od = NULL;
	FflMp4OdRaw raw;
	VuMp4BoxHeader desc;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size >= 2) {
		for (;;) {
			ret = vump4_parse_desc_mem(ctx, buf, offset + pos, size - pos, &desc);
			if (ret != VUMP4_OK)
				break;
			if (desc.type == FFLMP4_OD_TAG_MP4_OD) {
				od = vump4_pool_alloc(ctx, 1, sizeof(Ff4TrefEntry));
				if (od == NULL) {
					ret = VUMP4_ERR_NO_MEMORY;
					break;
				}
				ret = fflmp4_parse_od_hdr(ctx, buf, desc.payload_offset, desc.payload_size, &raw);
				if (ret != VUMP4_OK)
					break;
				od->type = (raw.header >> 6) & 0x3FF;
				ret = fflmp4_parse_od_children_mem(ctx, buf, raw.child_offset, raw.child_size, od);
				if (ret != VUMP4_OK)
					break;
				od->next = NULL;
				if (list->trefHead != NULL) {
					list->trefTail->next = od;
					list->trefTail = od;
				} else {
					list->trefHead = od;
					list->trefTail = od;
				}
				od = NULL;
			}
			pos += desc.box_size;
			if (size - pos < 2)
				break;
		}
	}
	ff4_free_tref_list(ctx, od);
	return ret;
}

/* the commands of an OD stream sample: the first OD update and the first IPMP update */
int fflmp4_parse_od_cmds_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			     Ff4MetaDataList *list)
{
	VuMp4BoxHeader cmd;
	uint32_t od_update = 0;
	uint32_t ipmp_update = 0;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || list == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (size >= 2) {
		do {
			ret = vump4_parse_desc_mem(ctx, buf, offset + pos, size - pos, &cmd);
			if (ret != VUMP4_OK)
				break;
			if (cmd.type > FFLMP4_OD_CMD_OD_UPDATE) {
				if (cmd.type == FFLMP4_OD_CMD_IPMP_UPDATE && ipmp_update == 0) {
					ret = fflmp4_parse_ipmp_update_mem(ctx, buf, cmd.payload_offset, cmd.payload_size,
									   list);
					if (ret != VUMP4_OK)
						break;
					ipmp_update = (uint32_t)cmd.payload_offset;
				}
			} else if (cmd.type != 0 && od_update == 0) {
				ret = fflmp4_parse_od_update_mem(ctx, buf, cmd.payload_offset, cmd.payload_size, list);
				if (ret != VUMP4_OK)
					break;
				od_update = (uint32_t)cmd.payload_offset;
			}
			pos += cmd.box_size;
		} while (size - pos >= 2);
	}
	return ret;
}

int fflmp4_read_od_cmds(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, Ff4MetaDataList *list)
{
	uint8_t *buf = NULL;
	uint64_t read = 0;
	int ret;

	if (ctx == NULL || io == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		buf = vump4_pool_alloc(ctx, 1, size);
		if (buf == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			ret = vump4_io_seek(ctx, io, offset, 0);
			if (ret == VUMP4_OK) {
				ret = vump4_io_read(ctx, io, buf, size, &read);
				if (ret == VUMP4_OK) {
					if (read != size)
						ret = VUMP4_ERR_IO;
					else
						ret = fflmp4_parse_od_cmds_mem(ctx, buf, 0, size, list);
				}
			}
		}
	}
	vump4_pool_free(ctx, buf);
	return ret;
}

/* every uuid box in [offset, offset + size) */
int fflmp4_read_uuid_list(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, FflMp4UuidList *list)
{
	FflMp4UuidNode *node = NULL;
	VuMp4BoxHeader hdr;
	VuMp4UuidRaw uuid;
	int is_dece = 0;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || io == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size >= 8) {
		for (;;) {
			ret = vump4_parse_box_io(ctx, io, offset + pos, size - pos, &hdr);
			if (ret != VUMP4_OK)
				break;
			if (hdr.type == FFLMP4_BOX_UUID) {
				ret = vump4_parse_uuid_io(ctx, io, hdr.payload_offset, hdr.payload_size, &is_dece,
							  &uuid);
				if (ret != VUMP4_OK)
					break;
				if (is_dece == 0) {
					node = vump4_pool_alloc(ctx, 1, sizeof(FflMp4UuidNode));
					if (node == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
						break;
					}
					vump4_memcpy(ctx, &node->box, sizeof(VuMp4Range), &hdr.box_offset, sizeof(VuMp4Range));
					vump4_memcpy(ctx, node->usertype, sizeof(node->usertype), uuid.usertype,
						     sizeof(uuid.usertype));
					vump4_memcpy(ctx, &node->payload, sizeof(VuMp4Range), &uuid.payload_offset,
						     sizeof(VuMp4Range));
					node->next = NULL;
					if (list->head == NULL) {
						list->head = node;
						list->tail = node;
					} else {
						list->tail->next = node;
						list->tail = node;
					}
					node = NULL;
				}
			}
			pos += hdr.box_size;
			if (size - pos < 8)
				break;
		}
	}
	fflmp4_free_uuid_nodes(ctx, node);
	return ret;
}

int fflmp4_parse_sinf_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  FflMp4SinfNode *sinf)
{
	uint32_t *frma = NULL;
	VuMp4BoxHeader box;
	uint32_t format;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || sinf == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		while (size - pos >= 8) {
			ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &box);
			if (ret != VUMP4_OK)
				break;
			if (box.type == FOURCC_FRMA && sinf->frma == NULL) {
				ret = fflmp4_parse_frma_raw(ctx, buf, box.payload_offset, box.payload_size,
							    &format);
				if (ret != VUMP4_OK)
					break;
				frma = vump4_pool_alloc(ctx, 1, sizeof(uint32_t));
				if (frma == NULL) {
					ret = VUMP4_ERR_NO_MEMORY;
					break;
				}
				*frma = format;
				sinf->frma = frma;
				frma = NULL;
			}
			pos += box.box_size;
		}
	}
	vump4_pool_free(ctx, frma);
	return ret;
}

int fflmp4_parse_sample_entry_children(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				       uint64_t size, uint32_t handler, FflMp4SampleEntry *entry)
{
	VuMp4EsdsInfo *esds_slot = NULL;
	FflMp4AvcConfig *avcc_slot = NULL;
	VuMp4BufSlice **uuid_slot = NULL;
	FflMp4SinfNode **sinf_head_slot = NULL;
	FflMp4SinfNode **sinf_tail_slot = NULL;
	FflMp4Stp3 *stp3_slot = NULL;
	VuMp4BufSlice *uuid = NULL;
	FflMp4SinfNode *sinf = NULL;
	VuMp4BoxHeader box;
	VuMp4UuidRaw uraw;
	VuMp4EsdsRaw eraw;
	FflMp4AvccRaw araw;
	VuMp4Stp3Raw sraw;
	uint64_t pos = 0;
	int is_dece = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || entry == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		while (size - pos >= 8) {
			ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &box);
			if (ret != VUMP4_OK)
				break;
			switch (box.type) {
			case FOURCC_UUID:
				if (handler != FOURCC_VIDE || uuid_slot != NULL)
					break;
				ret = vump4_parse_uuid_mem(ctx, buf, box.payload_offset, box.payload_size,
							   &is_dece, &uraw);
				if (ret != VUMP4_OK)
					break;
				if (is_dece && uraw.usertype[0] == FOURCC_3DDS) {
					uuid = vump4_pool_alloc(ctx, 1, sizeof(VuMp4BufSlice));
					uuid_slot = &entry->u.video.uuid_3dds;
					if (uuid == NULL) {
						ret = VUMP4_ERR_NO_MEMORY;
						break;
					}
					ret = vump4_mem_dup_slice(ctx, buf, uraw.payload_offset, uraw.payload_size,
								  0, uuid);
					if (ret != VUMP4_OK)
						break;
					entry->u.video.uuid_3dds = uuid;
					uuid = NULL;
				}
				break;
			case FOURCC_SINF:
				if (handler != FOURCC_VIDE && handler != FOURCC_SOUN && handler != FOURCC_META)
					break;
				if (handler == FOURCC_VIDE) {
					sinf_head_slot = &entry->u.video.sinf_head;
					sinf_tail_slot = &entry->u.video.sinf_tail;
				} else if (handler == FOURCC_SOUN) {
					sinf_head_slot = &entry->u.audio.sinf_head;
					sinf_tail_slot = &entry->u.audio.sinf_tail;
				} else {
					sinf_head_slot = &entry->u.meta.sinf_head;
					sinf_tail_slot = &entry->u.meta.sinf_tail;
				}
				sinf = vump4_pool_alloc(ctx, 1, sizeof(FflMp4SinfNode));
				if (sinf == NULL) {
					ret = VUMP4_ERR_NO_MEMORY;
					break;
				}
				ret = fflmp4_parse_sinf_mem(ctx, buf, box.payload_offset, box.payload_size, sinf);
				if (ret != VUMP4_OK)
					break;
				ret = vump4_mem_dup_slice(ctx, buf, box.payload_offset, box.payload_size, 0,
							  &sinf->raw);
				if (ret != VUMP4_OK)
					break;
				sinf->next = NULL;
				if (sinf_head_slot != NULL) {
					if (*sinf_head_slot != NULL) {
						if (sinf_tail_slot != NULL) {
							(*sinf_tail_slot)->next = sinf;
							*sinf_tail_slot = (*sinf_tail_slot)->next;
							sinf = NULL;
						}
					} else {
						*sinf_head_slot = sinf;
						if (sinf_tail_slot != NULL)
							*sinf_tail_slot = sinf;
						sinf = NULL;
					}
				}
				break;
			case FOURCC_ESDS:
				if (esds_slot != NULL || avcc_slot != NULL)
					break;
				if (handler != FOURCC_VIDE && handler != FOURCC_SOUN && handler != FOURCC_ODSM)
					break;
				if (handler == FOURCC_VIDE)
					entry->u.video.config_type = box.type;
				ret = vump4_parse_esds_hdr(ctx, buf, box.payload_offset, box.payload_size, &eraw);
				if (ret != VUMP4_OK)
					break;
				switch (handler) {
				case FOURCC_VIDE:
					esds_slot = &entry->u.video.config.esds;
					break;
				case FOURCC_SOUN:
					esds_slot = &entry->u.audio.esds;
					break;
				case FOURCC_ODSM:
					esds_slot = &entry->u.odsm.esds;
					break;
				default:
					break;
				}
				if (esds_slot != NULL) {
					ret = vump4_parse_es_desc(ctx, buf, eraw.desc_offset, eraw.desc_size,
								  esds_slot);
					if (ret != VUMP4_OK)
						break;
					ret = vump4_mem_dup_slice(ctx, buf, eraw.desc_offset, eraw.desc_size, 0,
								  (VuMp4BufSlice *)esds_slot);
				}
				break;
			case FOURCC_AVCC:
				if (avcc_slot != NULL || esds_slot != NULL || handler != FOURCC_VIDE)
					break;
				entry->u.video.config_type = box.type;
				ret = fflmp4_parse_avcc_raw(ctx, buf, box.payload_offset, box.payload_size, &araw);
				if (ret != VUMP4_OK)
					break;
				avcc_slot = &entry->u.video.config.avcc;
				vump4_memset(ctx, avcc_slot, 0, sizeof(*avcc_slot));
				avcc_slot->configuration_version = araw.configuration_version;
				avcc_slot->profile_indication = araw.profile_indication;
				avcc_slot->profile_compatibility = araw.profile_compatibility;
				avcc_slot->level_indication = araw.level_indication;
				avcc_slot->length_size_minus_one = araw.length_size_byte & 3;
				vump4_memcpy(ctx, &avcc_slot->sps_head, 8, &araw.sps_head, 8);
				vump4_memcpy(ctx, &avcc_slot->pps_head, 8, &araw.pps_head, 8);
				break;
			default:
				if (box.type != FOURCC_3STP || stp3_slot != NULL || handler != FOURCC_GRAP)
					break;
				entry->u.grap.config_type = box.type;
				ret = vump4_parse_3stp_raw(ctx, buf, box.payload_offset, box.payload_size, &sraw);
				if (ret != VUMP4_OK)
					break;
				stp3_slot = &entry->u.grap.stp3;
				vump4_memset(ctx, stp3_slot, 0, sizeof(*stp3_slot));
				*stp3_slot = *(const FflMp4Stp3 *)&sraw;
				break;
			}
			if (ret != VUMP4_OK)
				break;
			pos += box.box_size;
		}
	}
	if (ret != VUMP4_OK) {
		fflmp4_free_esds(ctx, esds_slot);
		if (avcc_slot != NULL) {
			ff4_free_buf_list(ctx, avcc_slot->sps_head);
			ff4_free_buf_list(ctx, avcc_slot->pps_head);
		}
		if (uuid_slot != NULL)
			ff4_free_buf_node(ctx, (Ff4NodeBuf *)*uuid_slot);
		if (sinf_head_slot != NULL)
			fflmp4_free_sinf_list(ctx, *sinf_head_slot);
	}
	ff4_free_buf_node(ctx, (Ff4NodeBuf *)uuid);
	fflmp4_free_sinf_list(ctx, sinf);
	return ret;
}

int fflmp4_parse_sample_entries_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset,
				    uint64_t size, uint64_t handler_type, uint32_t count,
				    FflMp4SampleDescList *list)
{
	FflMp4SampleEntry *entry = NULL;
	VuMp4BoxHeader box;
	VuMp4VisualRaw vraw;
	VuMp4AudioRaw araw;
	VuMp4SimpleEntryRaw sraw;
	FflMp4GrapRaw graw;
	uint64_t pos = 0;
	uint32_t handler;
	uint32_t i;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		handler = (uint32_t)handler_type;
		for (i = 0; i < count; i++) {
			if (size - pos < 8)
				break;
			ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &box);
			if (ret != VUMP4_OK)
				break;
			if (handler_type == FFLMP4_HANDLER_MTSM) {
				switch (box.type) {
				case FOURCC_MP4V:
				case FOURCC_ENCV:
				case FOURCC_PNG:
					handler = FOURCC_VIDE;
					break;
				case FOURCC_ENCM:
				case FOURCC_LBIN:
					handler = FOURCC_META;
					break;
				default:
					handler = 0;
					break;
				}
			}
			entry = vump4_pool_alloc(ctx, 1, sizeof(FflMp4SampleEntry));
			if (entry == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
				break;
			}
			entry->format = box.type;
			switch (handler) {
			case FOURCC_VIDE:
				ret = vump4_parse_visual_entry(ctx, buf, box.payload_offset, box.payload_size,
							       &vraw);
				if (ret != VUMP4_OK)
					break;
				entry->u.video.data_ref_index = vraw.data_ref_index;
				entry->u.video.width = vraw.width;
				entry->u.video.height = vraw.height;
				entry->u.video.horiz_res = vraw.horiz_res;
				entry->u.video.vert_res = vraw.vert_res;
				entry->u.video.frame_count = vraw.frame_count;
				vump4_memcpy(ctx, entry->u.video.compressor_name,
					     sizeof(entry->u.video.compressor_name), vraw.compressor_name,
					     sizeof(vraw.compressor_name));
				entry->u.video.depth = vraw.depth;
				ret = fflmp4_parse_sample_entry_children(ctx, buf, vraw.child_offset,
									 vraw.child_size, handler, entry);
				if (ret != VUMP4_OK)
					break;
				if (entry->u.video.config_type == FOURCC_AVCC)
					entry->kind = FFLMP4_ENTRY_AVC;
				else
					entry->kind = FFLMP4_ENTRY_VISUAL;
				break;
			case FOURCC_SOUN:
				ret = vump4_parse_audio_entry(ctx, buf, box.payload_offset, box.payload_size,
							      &araw);
				if (ret != VUMP4_OK)
					break;
				entry->u.audio.data_ref_index = araw.data_ref_index;
				entry->u.audio.channel_count = araw.channel_count;
				entry->u.audio.sample_size = araw.sample_size;
				entry->u.audio.sample_rate = araw.sample_rate;
				ret = fflmp4_parse_sample_entry_children(ctx, buf, araw.child_offset,
									 araw.child_size, FOURCC_SOUN, entry);
				if (ret != VUMP4_OK)
					break;
				entry->kind = FFLMP4_ENTRY_AUDIO;
				break;
			case FOURCC_ODSM:
				ret = vump4_parse_odsm_entry(ctx, buf, box.payload_offset, box.payload_size,
							     &sraw);
				if (ret != VUMP4_OK)
					break;
				entry->u.odsm.data_ref_index = sraw.data_ref_index;
				ret = fflmp4_parse_sample_entry_children(ctx, buf, sraw.child_offset,
									 sraw.child_size, FOURCC_ODSM, entry);
				if (ret != VUMP4_OK)
					break;
				entry->kind = FFLMP4_ENTRY_ODSM;
				break;
			case FOURCC_META:
				ret = vump4_parse_meta_entry(ctx, buf, box.payload_offset, box.payload_size,
							     &sraw);
				if (ret != VUMP4_OK)
					break;
				entry->u.meta.data_ref_index = sraw.data_ref_index;
				ret = fflmp4_parse_sample_entry_children(ctx, buf, sraw.child_offset,
									 sraw.child_size, FOURCC_META, entry);
				if (ret != VUMP4_OK)
					break;
				entry->kind = FFLMP4_ENTRY_META;
				break;
			case FOURCC_PKDT:
				ret = vump4_parse_pkdt_entry(ctx, buf, box.payload_offset, box.payload_size,
							     &sraw);
				if (ret != VUMP4_OK)
					break;
				entry->u.simple.data_ref_index = sraw.data_ref_index;
				entry->kind = FFLMP4_ENTRY_PKDT;
				break;
			case FOURCC_GRAP:
				ret = fflmp4_parse_grap_entry(ctx, buf, box.payload_offset, box.payload_size,
							      &graw);
				if (ret != VUMP4_OK)
					break;
				entry->u.grap.data_ref_index = graw.data_ref_index;
				entry->u.grap.graphics_type = graw.graphics_type;
				entry->u.grap.width = graw.width;
				entry->u.grap.height = graw.height;
				entry->u.grap.horiz_res = graw.horiz_res;
				entry->u.grap.vert_res = graw.vert_res;
				entry->u.grap.frame_count = graw.frame_count;
				entry->u.grap.depth = graw.depth;
				entry->u.grap.flags = graw.flags;
				ret = fflmp4_parse_sample_entry_children(ctx, buf, graw.child_offset,
									 graw.child_size, FOURCC_GRAP, entry);
				if (ret != VUMP4_OK)
					break;
				if (entry->u.grap.config_type == FOURCC_3STP)
					entry->kind = FFLMP4_ENTRY_GRAP_3STP;
				else
					entry->kind = FFLMP4_ENTRY_GRAP;
				break;
			case FOURCC_BKDT:
				ret = vump4_parse_bkdt_entry(ctx, buf, box.payload_offset, box.payload_size,
							     &sraw);
				if (ret != VUMP4_OK)
					break;
				entry->u.simple.data_ref_index = sraw.data_ref_index;
				entry->kind = FFLMP4_ENTRY_BKDT;
				break;
			default:
				break;
			}
			if (ret != VUMP4_OK)
				break;
			entry->next = NULL;
			if (list->head != NULL)
				list->tail->next = entry;
			else
				list->head = entry;
			list->tail = entry;
			pos += box.box_size;
			entry = NULL;
		}
	}
	fflmp4_free_sample_entries(ctx, entry);
	return ret;
}

int fflmp4_read_sample_entries(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			       uint32_t handler_type, uint32_t count, FflMp4SampleDescList *list)
{
	uint8_t *buf = NULL;
	uint64_t read = 0;
	int ret;

	if (ctx == NULL || io == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		buf = vump4_pool_alloc(ctx, 1, size);
		if (buf == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			ret = vump4_io_seek(ctx, io, offset, 0);
			if (ret == VUMP4_OK) {
				ret = vump4_io_read(ctx, io, buf, size, &read);
				if (ret == VUMP4_OK) {
					if (read != size)
						ret = VUMP4_ERR_IO;
					else
						ret = fflmp4_parse_sample_entries_mem(ctx, buf, 0, size, handler_type,
										      count, list);
				}
			}
		}
	}
	vump4_pool_free(ctx, buf);
	return ret;
}

/* the track IDs of one reference type box */
int fflmp4_parse_tref_ids_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      Ff4NodeGroup *group)
{
	Ff4NodeU32 *node = NULL;
	const uint8_t *p;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || group == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size >= 4) {
		p = buf + offset;
		do {
			node = vump4_pool_alloc(ctx, 1, sizeof(Ff4NodeU32));
			if (node == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
				break;
			}
			node->next = NULL;
			node->value = vump4_be32(p + pos);
			pos += 4;
			if (group->children != NULL)
				group->childrenTail->next = node;
			else
				group->children = node;
			group->childrenTail = node;
			node = NULL;
		} while (size - pos >= 4);
	}
	ff4_free_u32_list(ctx, node);
	return ret;
}

/* reference type boxes of a tref box; `type` -1 takes them all */
int fflmp4_parse_tref_mem(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  int64_t type, FflMp4TrefList *list)
{
	Ff4NodeGroup *group = NULL;
	VuMp4BoxHeader box;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (size >= 8) {
		for (;;) {
			ret = vump4_parse_box_mem(ctx, buf, offset + pos, size - pos, &box);
			if (ret != VUMP4_OK)
				break;
			if (type == -1 || type == box.type) {
				group = vump4_pool_alloc(ctx, 1, sizeof(Ff4NodeGroup));
				if (group == NULL) {
					ret = VUMP4_ERR_NO_MEMORY;
					break;
				}
				ret = fflmp4_parse_tref_ids_mem(ctx, buf, box.payload_offset, box.payload_size,
								group);
				if (ret != VUMP4_OK)
					break;
				group->tag = box.type;
				if (list->head != NULL)
					list->tail->next = group;
				else
					list->head = group;
				list->tail = group;
				group = NULL;
				if (type != -1)
					break;
			}
			pos += box.box_size;
			if (size - pos < 8)
				break;
		}
	}
	ff4_free_group_list(ctx, group);
	return ret;
}

int fflmp4_read_tref(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, int64_t type,
		     FflMp4TrefList *list)
{
	uint8_t *buf = NULL;
	uint64_t read = 0;
	int ret;

	if (ctx == NULL || io == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		buf = vump4_pool_alloc(ctx, 1, size);
		if (buf == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			ret = vump4_io_seek(ctx, io, offset, 0);
			if (ret == VUMP4_OK) {
				ret = vump4_io_read(ctx, io, buf, size, &read);
				if (ret == VUMP4_OK) {
					if (read != size)
						ret = VUMP4_ERR_IO;
					else
						ret = fflmp4_parse_tref_mem(ctx, buf, 0, size, type, list);
				}
			}
		}
	}
	vump4_pool_free(ctx, buf);
	return ret;
}

int fflmp4_parse_mtdt_entries(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size,
			      uint32_t count, uint32_t max_loaded, FflMp4MtdtList *list)
{
	FflMp4MtdtEntry *entry = NULL;
	VuMp4BoxHeader box;
	FflMp4MtdtEntryRaw raw;
	uint64_t pos = 0;
	uint32_t i;
	int ret = VUMP4_OK;

	if (ctx == NULL || io == NULL || list == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		for (i = 0; i < count; i++) {
			if (size - pos < 6)
				break;
			ret = fflmp4_parse_mtdt_entry_box_io(ctx, io, offset + pos, size - pos, &box);
			if (ret != VUMP4_OK)
				break;
			entry = vump4_pool_alloc(ctx, 1, sizeof(FflMp4MtdtEntry));
			if (entry == NULL) {
				ret = VUMP4_ERR_NO_MEMORY;
				break;
			}
			ret = fflmp4_parse_mtdt_entry_io(ctx, io, box.payload_offset, box.payload_size,
							 &raw);
			if (ret != VUMP4_OK)
				break;
			entry->utf16 = (raw.language >> 15) & 1;
			entry->language = raw.language & 0x7FFF;
			entry->encoding = raw.encoding;
			if (raw.data_size > max_loaded) {
				entry->loaded = 0;
				vump4_memcpy(ctx, &entry->value.file, sizeof(VuMp4Range), &raw.data_offset,
					     sizeof(VuMp4Range));
			} else {
				entry->loaded = 1;
				entry->value.mem.size = raw.data_size;
				ret = vump4_io_read_alloc(ctx, io, raw.data_offset, raw.data_size,
							  (void **)&entry->value.mem.data);
				if (ret != VUMP4_OK)
					break;
			}
			entry->type = box.type;
			entry->next = NULL;
			if (list->head != NULL)
				list->tail->next = entry;
			else
				list->head = entry;
			list->tail = entry;
			pos += box.box_size;
			entry = NULL;
		}
	}
	fflmp4_free_mtdt_entries(ctx, entry);
	return ret;
}

/* the zpck header held in an MTDT box */
int fflmp4_read_zpck(VuMp4Context *ctx, void *io, const FflMp4UuidChild *mtdt, Ff4ZpckHeader *out)
{
	FflMp4MtdtList *list = NULL;
	FflMp4MtdtEntry *entry;
	Ff4ZpckHeader hdr;
	int ret;

	if (ctx == NULL || io == NULL || mtdt == NULL || out == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (mtdt->data.offset == 0) {
		ret = VUMP4_ERR_NOT_FOUND;
	} else {
		list = vump4_pool_alloc(ctx, 1, sizeof(FflMp4MtdtList));
		if (list == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			ret = fflmp4_parse_mtdt_entries(ctx, io, mtdt->data.offset, mtdt->data.size,
							mtdt->entry_count, 8, list);
			if (ret == VUMP4_OK) {
				for (entry = list->head; entry != NULL; entry = entry->next) {
					if (!entry->loaded) {
						ret = VUMP4_ERR_INTERNAL;
						break;
					}
					if (entry->type == FFLMP4_MTDT_ZPCK)
						break;
				}
				if (ret == VUMP4_OK && entry != NULL) {
					ret = ff4_parse_zpck_header(ctx, entry->value.mem.data, 0,
								    entry->value.mem.size, &hdr);
					if (ret == VUMP4_OK) {
						out->fourcc = hdr.fourcc;
						out->version = hdr.version;
						out->flags = hdr.flags;
					}
				}
			}
		}
	}
	fflmp4_free_mtdt_list(ctx, list);
	return ret;
}

/* the ES_ID_Inc among the sub-descriptors of an MP4_IOD */
int fflmp4_parse_iod_children(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			      FflMp4Iod *iod)
{
	VuMp4BoxHeader desc;
	uint32_t *track_id = NULL;
	uint32_t value;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || iod == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (iod->es_track_id != NULL) {
		ret = VUMP4_ERR_INTERNAL;
	} else {
		while (size - pos >= 2) {
			ret = vump4_parse_desc_mem(ctx, buf, offset + pos, size - pos, &desc);
			if (ret != VUMP4_OK)
				break;
			if (desc.type == FFLMP4_DESC_ES_ID_INC && iod->es_track_id == NULL) {
				track_id = vump4_pool_alloc(ctx, 1, sizeof(uint32_t));
				if (track_id == NULL) {
					ret = VUMP4_ERR_NO_MEMORY;
					break;
				}
				ret = fflmp4_parse_es_id_inc_mem(ctx, buf, desc.payload_offset,
								 desc.payload_size, &value);
				if (ret != VUMP4_OK)
					break;
				*track_id = value;
				iod->es_track_id = track_id;
				track_id = NULL;
			}
			pos += desc.box_size;
		}
	}
	fflmp4_free_es_track_id(ctx, track_id);
	return ret;
}

/* the MP4_IOD in the payload of an iods box */
int fflmp4_parse_iod_desc(VuMp4Context *ctx, const uint8_t *buf, uint64_t offset, uint64_t size,
			  FflMp4Iod **out_iod)
{
	VuMp4BoxHeader desc;
	FflMp4IodRaw raw;
	FflMp4Iod *iod = NULL;
	uint64_t pos = 0;
	int ret = VUMP4_OK;

	if (ctx == NULL || buf == NULL || out_iod == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else if (*out_iod != NULL) {
		ret = VUMP4_ERR_INTERNAL;
	} else {
		while (size - pos >= 2) {
			ret = vump4_parse_desc_mem(ctx, buf, offset + pos, size - pos, &desc);
			if (ret != VUMP4_OK)
				break;
			if (desc.type == FFLMP4_DESC_MP4_IOD && *out_iod == NULL) {
				iod = vump4_pool_alloc(ctx, 1, sizeof(FflMp4Iod));
				if (iod == NULL) {
					ret = VUMP4_ERR_NO_MEMORY;
					break;
				}
				ret = fflmp4_parse_iod_mem(ctx, buf, desc.payload_offset, desc.payload_size,
							   &raw);
				if (ret != VUMP4_OK)
					break;
				iod->od_id = (raw.bits >> 6) & 0x3FF;
				iod->inline_profiles = (raw.bits >> 4) & 1;
				iod->od_profile = raw.od_profile;
				iod->scene_profile = raw.scene_profile;
				iod->audio_profile = raw.audio_profile;
				iod->visual_profile = raw.visual_profile;
				iod->graphics_profile = raw.graphics_profile;
				ret = fflmp4_parse_iod_children(ctx, buf, raw.desc_offset, raw.desc_size, iod);
				if (ret != VUMP4_OK)
					break;
				*out_iod = iod;
				iod = NULL;
			}
			pos += desc.box_size;
		}
	}
	fflmp4_free_iod(ctx, iod);
	return ret;
}

/* read the descriptor of an iods box and parse its MP4_IOD */
int fflmp4_read_iod(VuMp4Context *ctx, void *io, uint64_t offset, uint64_t size, FflMp4Iod **out_iod)
{
	uint8_t *buf = NULL;
	uint64_t bytes_read = 0;
	int ret;

	if (ctx == NULL || io == NULL || out_iod == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		buf = vump4_pool_alloc(ctx, 1, size);
		if (buf == NULL) {
			ret = VUMP4_ERR_NO_MEMORY;
		} else {
			ret = vump4_io_seek(ctx, io, offset, 0);
			if (ret == VUMP4_OK)
				ret = vump4_io_read(ctx, io, buf, size, &bytes_read);
			if (ret == VUMP4_OK) {
				if (bytes_read != size)
					ret = VUMP4_ERR_IO;
				else
					ret = fflmp4_parse_iod_desc(ctx, buf, 0, size, out_iod);
			}
		}
	}
	vump4_pool_free(ctx, buf);
	return ret;
}
