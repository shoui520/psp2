/*
 * libFflMp4 - destructors of the parsed box tree
 */

#include "fflmp4_internal.h"

int fflmp4_free_uuid_children(VuMp4Context *ctx, FflMp4UuidChild *head)
{
	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	while (head != NULL) {
		FflMp4UuidChild *next = head->next;
		vump4_pool_free(ctx, head);
		head = next;
	}
	return VUMP4_OK;
}

int fflmp4_free_moof_list(VuMp4Context *ctx, FflMp4MoofNode *head)
{
	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	while (head != NULL) {
		FflMp4MoofNode *next = head->next;
		vump4_pool_free(ctx, head);
		head = next;
	}
	return VUMP4_OK;
}

int fflmp4_free_tfra_list(VuMp4Context *ctx, FflMp4TfraNode *head)
{
	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	while (head != NULL) {
		FflMp4TfraNode *next = head->next;
		vump4_pool_free(ctx, head);
		head = next;
	}
	return VUMP4_OK;
}

int vump4_free_trex_list(VuMp4Context *ctx, VuMp4TrexNode *head)
{
	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	while (head != NULL) {
		VuMp4TrexNode *next = head->next;
		vump4_pool_free(ctx, head);
		head = next;
	}
	return VUMP4_OK;
}

static int fflmp4_free_uuid_box(VuMp4Context *ctx, FflMp4UuidBox *uuid)
{
	int ret = VUMP4_OK;

	if (ctx == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		if (uuid != NULL) {
			fflmp4_free_uuid_children(ctx, uuid->head);
			uuid->head = NULL;
			uuid->tail = NULL;
		}
	}
	return ret;
}

static int fflmp4_free_mfra(VuMp4Context *ctx, FflMp4Mfra *mfra)
{
	int ret = VUMP4_OK;

	if (ctx == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		if (mfra != NULL) {
			fflmp4_free_tfra_list(ctx, mfra->head);
			mfra->head = NULL;
			mfra->tail = NULL;
		}
	}
	return ret;
}

int fflmp4_free_moov(VuMp4Context *ctx, FflMp4Moov *moov)
{
	int ret = VUMP4_OK;

	if (ctx == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		if (moov != NULL) {
			fflmp4_free_uuid_box(ctx, &moov->usmt);
			fflmp4_free_track_list(ctx, moov->trak_head);
			moov->trak_head = NULL;
			moov->trak_tail = NULL;
			vump4_free_trex_list(ctx, moov->trex_head);
			moov->trex_head = NULL;
			moov->trex_tail = NULL;
		}
	}
	return ret;
}

__attribute__((noinline)) int fflmp4_free_track_list(VuMp4Context *ctx, FflMp4Track *head)
{
	int ret = VUMP4_OK;

	if (ctx == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		while (head != NULL) {
			FflMp4Track *next = head->next;
			fflmp4_free_uuid_box(ctx, &head->usmt);
			vump4_pool_free(ctx, head);
			head = next;
		}
	}
	return ret;
}

int fflmp4_free_file_info(VuMp4Context *ctx, FflMp4FileInfo *info)
{
	int ret = VUMP4_OK;

	if (ctx == NULL) {
		ret = VUMP4_ERR_INVALID_ARG;
	} else {
		if (info != NULL) {
			fflmp4_free_uuid_box(ctx, &info->prof);
			fflmp4_free_moov(ctx, &info->moov);
			fflmp4_free_mfra(ctx, &info->mfra);
			fflmp4_free_moof_list(ctx, info->moof_head);
			info->moof_head = NULL;
			info->moof_tail = NULL;
			fflmp4_free_uuid_box(ctx, &info->mtsd);
			fflmp4_free_uuid_box(ctx, &info->lici);
			fflmp4_free_uuid_box(ctx, &info->xmp);
		}
	}
	return ret;
}

/* free the sample table boxes of track `track_index`, or of every track when it is 0 */
int fflmp4_free_track_boxes(VuMp4Context *ctx, uint32_t track_index, FflMp4FileInfo *info)
{
	FflMp4TrackBoxes *head;
	FflMp4TrackBoxes *tail;
	FflMp4TrackBoxes *prev = NULL;
	FflMp4TrackBoxes *boxes;
	FflMp4TrackBoxes *next;

	if (ctx == NULL || info == NULL)
		return VUMP4_ERR_INVALID_ARG;

	head = info->moov.boxes_head;
	tail = info->moov.boxes_tail;
	if (track_index != 0) {
		for (boxes = head; boxes != NULL; boxes = boxes->next) {
			if (track_index == boxes->track_index)
				break;
			prev = boxes;
		}
		if (boxes != NULL) {
			if (boxes == head) {
				head = boxes->next;
			} else {
				if (boxes == tail)
					tail = prev;
				if (prev == NULL)
					return VUMP4_ERR_INTERNAL;
				prev->next = boxes->next;
			}
			vump4_pool_free(ctx, boxes);
		}
	} else {
		for (boxes = head; boxes != NULL; boxes = next) {
			next = boxes->next;
			vump4_pool_free(ctx, boxes);
		}
		head = NULL;
		tail = NULL;
	}
	info->moov.boxes_head = head;
	info->moov.boxes_tail = tail;
	return VUMP4_OK;
}

int fflmp4_count_tracks(FflMp4Track *head, uint32_t *out_count)
{
	uint32_t count = 0;
	int ret = VUMP4_OK;

	if (out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next)
		count++;
	*out_count = count;
	return ret;
}

int fflmp4_count_track_boxes(FflMp4TrackBoxes *head, uint32_t *out_count)
{
	uint32_t count = 0;
	int ret = VUMP4_OK;

	if (out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next)
		count++;
	*out_count = count;
	return ret;
}

/* number of uuid children of type `type` */
int fflmp4_count_uuid_children(FflMp4UuidChild *head, uint32_t type, uint32_t *out_count)
{
	uint32_t count = 0;
	int ret = VUMP4_OK;

	if (out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (type == head->type)
			count++;
	}
	*out_count = count;
	return ret;
}

/* track `track_index` (1-based) */
int fflmp4_get_track(FflMp4Track *head, uint32_t track_index, FflMp4Track **out_track)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (track_index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == track_index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_track != NULL)
		*out_track = head;
	return ret;
}

/* the sample table boxes of track `track_index`, if they were read */
int fflmp4_find_track_boxes(FflMp4TrackBoxes *head, uint32_t track_index, FflMp4TrackBoxes **out_boxes)
{
	int ret = VUMP4_OK;

	if (track_index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (head->track_index == track_index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_UNSUPPORTED;
	if (out_boxes != NULL)
		*out_boxes = head;
	return ret;
}

/* number (1-based) of the track whose ID is `track_id` */
int fflmp4_find_track_index(FflMp4Track *head, uint32_t track_id, uint32_t *out_index)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	for (; head != NULL; head = head->next) {
		i++;
		if (head->track_id == track_id)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_index != NULL)
		*out_index = i;
	return ret;
}

/* uuid child `index` (1-based) */
int fflmp4_get_uuid_child_nth(FflMp4UuidChild *head, uint32_t index, FflMp4UuidChild **out_child)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_child != NULL)
		*out_child = head;
	return ret;
}

/* uuid child `index` (1-based) of type `type` */
int fflmp4_get_uuid_child(FflMp4UuidChild *head, uint32_t type, uint32_t index, FflMp4UuidChild **out_child)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (head->type == type && ++i == index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_child != NULL)
		*out_child = head;
	return ret;
}

/* USMT child `index` of type `type`: of the movie when `track_index` is 0, else of the track */
int fflmp4_get_usmt_child(FflMp4Moov *moov, uint32_t track_index, uint32_t type, uint32_t index,
			  FflMp4UuidChild **out_child)
{
	FflMp4Track *track = NULL;
	FflMp4UuidChild *head;
	FflMp4UuidChild *child = NULL;
	int ret;

	if (moov == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (track_index == 0) {
		head = moov->usmt.head;
	} else {
		ret = fflmp4_get_track(moov->trak_head, track_index, &track);
		if (ret != VUMP4_OK)
			return ret;
		if (track == NULL)
			return VUMP4_ERR_INTERNAL;
		head = track->usmt.head;
	}
	ret = fflmp4_get_uuid_child(head, type, index, &child);
	if (ret == VUMP4_OK) {
		if (child == NULL)
			return VUMP4_ERR_INTERNAL;
		if (out_child != NULL)
			*out_child = child;
	}
	return ret;
}

/* MTDT entry `index` (1-based) */
int fflmp4_get_mtdt_entry(FflMp4MtdtEntry *head, uint32_t index, FflMp4MtdtEntry **out_entry)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_entry != NULL)
		*out_entry = head;
	return ret;
}

/*
 * First MTDT entry from entry `index` (1-based) on with type `type`, language
 * `language` and encoding `encoding` (-1 matches any); returns its number too.
 */
int fflmp4_find_mtdt_entry(FflMp4MtdtEntry *head, uint32_t index, uint32_t type, int language,
			   int encoding, uint32_t *out_index, FflMp4MtdtEntry **out_entry)
{
	FflMp4MtdtEntry *entry = NULL;
	int ret;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_get_mtdt_entry(head, index, &entry);
	if (ret != VUMP4_OK)
		return ret;
	if (entry == NULL)
		return VUMP4_ERR_INTERNAL;
	while (entry->type != type || (language != -1 && language != entry->language) ||
	       (encoding != -1 && encoding != entry->encoding)) {
		entry = entry->next;
		index++;
		if (entry == NULL)
			return VUMP4_ERR_NOT_FOUND;
	}
	if (out_index != NULL)
		*out_index = index;
	if (out_entry != NULL)
		*out_entry = entry;
	return ret;
}

/* ZPCK table pair `index` (1-based) */
/* MTSM entry whose header carries `id`, and its 1-based index */
int fflmp4_find_mtsm_entry(FflMp4MtsmEntry *head, uint32_t id, FflMp4MtsmEntry **out_entry,
			   uint32_t *out_index)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	for (; head != NULL; head = head->next) {
		i++;
		if (head->mthd != NULL && head->mthd->mtsm_id == id)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_entry != NULL)
		*out_entry = head;
	if (out_index != NULL)
		*out_index = i;
	return ret;
}

int fflmp4_get_zpck_pair(Ff4NodePair *head, uint32_t index, Ff4NodePair **out_pair)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_pair != NULL)
		*out_pair = head;
	return ret;
}

/* MTSM entry `index` (1-based) */
int fflmp4_get_mtsm_entry(FflMp4MtsmEntry *head, uint32_t index, FflMp4MtsmEntry **out_entry)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_entry != NULL)
		*out_entry = head;
	return ret;
}

/*
 * First MTDF entry from entry `index` (1-based) on with type `type`, language
 * `language` and encoding `encoding` (-1 matches any); returns its number too.
 */
/* sample entry `index` (1-based) */
/* edit list entry whose segment covers movie time `time`, and the segment's start */
int fflmp4_find_elst_entry(VuMp4ElstEntry *head, uint64_t time, VuMp4ElstEntry **out_entry,
			   uint64_t *out_start)
{
	uint64_t start = 0;
	uint64_t end;
	int ret = VUMP4_OK;

	for (; head != NULL; head = head->next) {
		end = start + head->segment_duration;
		if (time < end)
			break;
		start = end;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_entry != NULL)
		*out_entry = head;
	if (out_start != NULL)
		*out_start = start;
	return ret;
}

int fflmp4_get_sample_entry(FflMp4SampleEntry *head, uint32_t index, FflMp4SampleEntry **out_entry)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_entry != NULL)
		*out_entry = head;
	return ret;
}

int fflmp4_find_mtdf_entry(FflMp4MtdfEntry *head, uint32_t index, uint32_t type, int language,
			   int encoding, uint32_t *out_index, FflMp4MtdfEntry **out_entry)
{
	FflMp4MtdfEntry *entry = NULL;
	FflMp4MtdfEntry *node;
	uint32_t i;
	int ret;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	node = head;
	i = 0;
	ret = VUMP4_OK;
	for (; node != NULL; node = node->next) {
		if (++i == index)
			break;
	}
	if (node == NULL)
		ret = VUMP4_ERR_NOT_FOUND;
	else
		entry = node;
	if (ret != VUMP4_OK)
		return ret;
	while (entry != NULL) {
		if (entry->type == type && (language == -1 || language == entry->language) &&
		    (encoding == -1 || encoding == entry->encoding))
			break;
		entry = entry->next;
		index++;
	}
	if (entry == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_index != NULL)
		*out_index = index;
	if (out_entry != NULL)
		*out_entry = entry;
	return ret;
}

int fflmp4_free_mtdt_entries(VuMp4Context *ctx, FflMp4MtdtEntry *head)
{
	FflMp4MtdtEntry *next;
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = next) {
		next = head->next;
		if (head->loaded)
			vump4_pool_free(ctx, head->value.mem.data);
		vump4_pool_free(ctx, head);
	}
	return ret;
}

int fflmp4_free_mdst(VuMp4Context *ctx, FflMp4MdstList *mdst)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (mdst != NULL) {
		ff4_free_triple_list(ctx, mdst->head);
		vump4_pool_free(ctx, mdst);
	}
	return ret;
}

int fflmp4_free_sinf_list(VuMp4Context *ctx, FflMp4SinfNode *head)
{
	FflMp4SinfNode *next;
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (head != NULL) {
		do {
			next = head->next;
			vump4_pool_free(ctx, head->raw.data);
			vump4_pool_free(ctx, head->frma);
			vump4_pool_free(ctx, head);
			head = next;
		} while (next != NULL);
	}
	return ret;
}

int fflmp4_free_esds(VuMp4Context *ctx, VuMp4EsdsInfo *esds)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (esds != NULL) {
		vump4_pool_free(ctx, esds->raw_data);
		esds->raw_data = NULL;
		vump4_pool_free(ctx, esds->dsi_data);
		esds->dsi_data = NULL;
		vump4_pool_free(ctx, esds->dec_cfg);
		esds->dec_cfg = NULL;
	}
	return ret;
}

int fflmp4_free_sample_entries(VuMp4Context *ctx, FflMp4SampleEntry *head)
{
	FflMp4SampleEntry *next;
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (head != NULL) {
		do {
			next = head->next;
			switch (head->kind) {
			case FFLMP4_ENTRY_VISUAL:
				fflmp4_free_esds(ctx, &head->u.video.config.esds);
				ff4_free_buf_node(ctx, (Ff4NodeBuf *)head->u.video.uuid_3dds);
				fflmp4_free_sinf_list(ctx, head->u.video.sinf_head);
				break;
			case FFLMP4_ENTRY_AVC:
				ff4_free_buf_list(ctx, head->u.video.config.avcc.sps_head);
				ff4_free_buf_list(ctx, head->u.video.config.avcc.pps_head);
				ff4_free_buf_node(ctx, (Ff4NodeBuf *)head->u.video.uuid_3dds);
				fflmp4_free_sinf_list(ctx, head->u.video.sinf_head);
				break;
			case FFLMP4_ENTRY_AUDIO:
				fflmp4_free_esds(ctx, &head->u.audio.esds);
				fflmp4_free_sinf_list(ctx, head->u.audio.sinf_head);
				break;
			case FFLMP4_ENTRY_ODSM:
				fflmp4_free_esds(ctx, &head->u.odsm.esds);
				break;
			case FFLMP4_ENTRY_META:
				fflmp4_free_sinf_list(ctx, head->u.meta.sinf_head);
				break;
			case FFLMP4_ENTRY_GRAP_3STP:
				break;
			default:
				break;
			}
			vump4_pool_free(ctx, head);
			head = next;
		} while (next != NULL);
	}
	return ret;
}

int fflmp4_free_mtdt_list(VuMp4Context *ctx, FflMp4MtdtList *list)
{
	FflMp4MtdtEntry *entry;
	FflMp4MtdtEntry *next;
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (list != NULL) {
		for (entry = list->head; entry != NULL; entry = next) {
			next = entry->next;
			if (entry->loaded)
				vump4_pool_free(ctx, entry->value.mem.data);
			vump4_pool_free(ctx, entry);
		}
		vump4_pool_free(ctx, list);
	}
	return ret;
}

int fflmp4_free_sample_desc_list(VuMp4Context *ctx, FflMp4SampleDescList *list)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (list != NULL) {
		fflmp4_free_sample_entries(ctx, list->head);
		vump4_pool_free(ctx, list);
	}
	return ret;
}

int fflmp4_free_mtsm_header(VuMp4Context *ctx, FflMp4MtsmHeader *mthd)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (mthd != NULL)
		vump4_pool_free(ctx, mthd);
	return ret;
}

int fflmp4_free_mtsm_entries(VuMp4Context *ctx, FflMp4MtsmEntry *head)
{
	FflMp4MtsmEntry *next;
	VuMp4DrefList *dref;
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (head != NULL) {
		do {
			next = head->next;
			fflmp4_free_mtsm_header(ctx, head->mthd);
			dref = head->dref;
			if (dref != NULL) {
				ff4_free_dref_list(ctx, (Ff4DrefEntry *)dref->head);
				vump4_pool_free(ctx, dref);
			}
			fflmp4_free_sample_desc_list(ctx, head->stsd);
			fflmp4_free_mdst(ctx, head->mdst);
			vump4_pool_free(ctx, head);
			head = next;
		} while (next != NULL);
	}
	return ret;
}

int fflmp4_free_mtsm_list(VuMp4Context *ctx, FflMp4MtsmList *list)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (list != NULL) {
		fflmp4_free_mtsm_entries(ctx, list->head);
		vump4_pool_free(ctx, list);
	}
	return ret;
}

int fflmp4_free_mtdf_list(VuMp4Context *ctx, FflMp4MtdfList *list)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (list != NULL) {
		ff4_free_meta_item_list(ctx, (Ff4MetaItemNode *)list->head);
		vump4_pool_free(ctx, list);
	}
	return ret;
}

int fflmp4_free_tref_list(VuMp4Context *ctx, FflMp4TrefList *list)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (list != NULL) {
		ff4_free_group_list(ctx, list->head);
		vump4_pool_free(ctx, list);
	}
	return ret;
}

int fflmp4_free_avcc_raw(VuMp4Context *ctx, FflMp4AvccRaw *raw)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (raw != NULL) {
		ff4_free_buf_list(ctx, raw->sps_head);
		ff4_free_buf_list(ctx, raw->pps_head);
		vump4_pool_free(ctx, raw);
	}
	return ret;
}

int fflmp4_free_es_track_id(VuMp4Context *ctx, uint32_t *track_id)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (track_id != NULL)
		vump4_pool_free(ctx, track_id);
	return ret;
}

int fflmp4_free_iod(VuMp4Context *ctx, FflMp4Iod *iod)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (iod != NULL) {
		if (iod->es_track_id != NULL)
			vump4_pool_free(ctx, iod->es_track_id);
		vump4_pool_free(ctx, iod);
	}
	return ret;
}

int fflmp4_free_iod_ref(VuMp4Context *ctx, FflMp4Iod **ref)
{
	FflMp4Iod *iod;
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (ref != NULL) {
		iod = *ref;
		if (iod != NULL) {
			if (iod->es_track_id != NULL)
				vump4_pool_free(ctx, iod->es_track_id);
			vump4_pool_free(ctx, iod);
		}
		vump4_pool_free(ctx, ref);
	}
	return ret;
}

int fflmp4_free_od_list(VuMp4Context *ctx, Ff4MetaDataList *list)
{
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (list != NULL) {
		ff4_free_tref_list(ctx, list->trefHead);
		ff4_free_meta_list(ctx, list->dataHead);
		vump4_pool_free(ctx, list);
	}
	return ret;
}

int fflmp4_count_mtdt_entries(FflMp4MtdtEntry *head, uint32_t *out_count)
{
	uint32_t count = 0;
	int ret = VUMP4_OK;

	if (out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next)
		count++;
	*out_count = count;
	return ret;
}

int fflmp4_count_mtsm_entries(FflMp4MtsmEntry *head, uint32_t *out_count)
{
	uint32_t count = 0;
	int ret = VUMP4_OK;

	if (out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next)
		count++;
	*out_count = count;
	return ret;
}

int fflmp4_count_sample_entries(FflMp4SampleEntry *head, uint32_t *out_count)
{
	uint32_t count = 0;
	int ret = VUMP4_OK;

	if (out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next)
		count++;
	*out_count = count;
	return ret;
}

int fflmp4_count_od_entries(Ff4TrefEntry *head, uint32_t *out_count)
{
	uint32_t count = 0;
	int ret = VUMP4_OK;

	if (out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next)
		count++;
	*out_count = count;
	return ret;
}

int fflmp4_count_ipmp_ptrs(Ff4NodeU8 *head, uint32_t *out_count)
{
	uint32_t count = 0;
	int ret = VUMP4_OK;

	if (out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next)
		count++;
	*out_count = count;
	return ret;
}

int fflmp4_count_ipmp_descs(Ff4MetaItemNode *head, uint32_t *out_count)
{
	uint32_t count = 0;
	int ret = VUMP4_OK;

	if (out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next)
		count++;
	*out_count = count;
	return ret;
}

int fflmp4_get_sinf_entry(FflMp4SinfNode *head, uint32_t index, FflMp4SinfNode **out_entry)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0 || out_entry == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	*out_entry = head;
	return ret;
}

/* ES_ID_Ref `index` (1-based); NULL past the end */
int fflmp4_get_es_id_ref(Ff4NodeU32 *head, uint32_t index, Ff4NodeU32 **out_ref)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0 || out_ref == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	*out_ref = head;
	return ret;
}

int fflmp4_get_od_entry(Ff4TrefEntry *head, uint32_t index, Ff4TrefEntry **out_entry)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_entry != NULL)
		*out_entry = head;
	return ret;
}

int fflmp4_get_ipmp_ptr(Ff4NodeU8 *head, uint32_t index, Ff4NodeU8 **out_ptr)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_ptr != NULL)
		*out_ptr = head;
	return ret;
}

int fflmp4_get_ipmp_desc(Ff4MetaItemNode *head, uint32_t index, Ff4MetaItemNode **out_desc)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	if (head == NULL)
		return VUMP4_ERR_NOT_FOUND;
	if (out_desc != NULL)
		*out_desc = head;
	return ret;
}

int fflmp4_free_uuid_nodes(VuMp4Context *ctx, FflMp4UuidNode *node)
{
	FflMp4UuidNode *next;
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (node != NULL) {
		do {
			next = node->next;
			vump4_pool_free(ctx, node);
			node = next;
		} while (node != NULL);
	}
	return ret;
}

int fflmp4_free_uuid_list(VuMp4Context *ctx, FflMp4UuidList *list)
{
	FflMp4UuidNode *node;
	FflMp4UuidNode *next;
	int ret = VUMP4_OK;

	if (ctx == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (list != NULL) {
		node = list->head;
		if (node != NULL) {
			do {
				next = node->next;
				vump4_pool_free(ctx, node);
				node = next;
			} while (node != NULL);
		}
		vump4_pool_free(ctx, list);
	}
	return ret;
}

int fflmp4_count_uuid_nodes(FflMp4UuidNode *head, uint32_t *out_count)
{
	uint32_t count = 0;
	int ret = VUMP4_OK;

	if (out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next)
		count++;
	*out_count = count;
	return ret;
}

int fflmp4_get_uuid_nth(FflMp4UuidNode *head, uint32_t index, FflMp4UuidNode **out_node)
{
	uint32_t i = 0;
	int ret = VUMP4_OK;

	if (index == 0)
		return VUMP4_ERR_INVALID_ARG;
	for (; head != NULL; head = head->next) {
		if (++i == index)
			break;
	}
	if (head == NULL)
		ret = VUMP4_ERR_NOT_FOUND;
	else if (out_node != NULL)
		*out_node = head;
	return ret;
}

/* the first uuid box of type `usertype` at or after `start` (1-based) */
int fflmp4_find_uuid(FflMp4UuidNode *head, uint32_t start, const uint32_t *usertype, FflMp4UuidNode **out_node,
		     uint32_t *out_index)
{
	FflMp4UuidNode *node = NULL;
	int ret;

	if (start == 0 || usertype == NULL)
		return VUMP4_ERR_INVALID_ARG;
	ret = fflmp4_get_uuid_nth(head, start, &node);
	if (ret == VUMP4_OK) {
		if (node != NULL) {
			while (node->usertype[0] != usertype[0] || node->usertype[1] != usertype[1] ||
			       node->usertype[2] != usertype[2] || node->usertype[3] != usertype[3]) {
				node = node->next;
				start++;
				if (node == NULL)
					return VUMP4_ERR_NOT_FOUND;
			}
		}
		if (node != NULL) {
			if (out_node != NULL)
				*out_node = node;
			if (out_index != NULL)
				*out_index = start;
		} else {
			return VUMP4_ERR_NOT_FOUND;
		}
	}
	return ret;
}
