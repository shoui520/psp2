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
