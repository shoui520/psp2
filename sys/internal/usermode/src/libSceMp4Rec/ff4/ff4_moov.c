/*
 * Sony FF4 MP4 muxer: Movie Box (moov), Movie Header (mvhd), Initial Object
 * Descriptor (iods), Movie Extends (mvex, mehd, trex), and metadata descriptors.
 */
#include "ff4_internal.h"

typedef struct Ff4MvhdModelLocal {
	uint32_t mask;
	uint32_t padB;
	uint64_t creationTime;
	uint64_t modTime;
	uint32_t timescale;
	uint32_t padC;
	uint64_t duration;
	uint32_t rate;
	uint16_t volume;
	uint16_t padD;
	int32_t matrix[9];
	uint32_t nextTrackId;
} Ff4MvhdModelLocal;

typedef struct Ff4MvhdPlanLocal {
	uint8_t version;
	uint8_t padA[7];
	Ff4MvhdModelLocal model;
} Ff4MvhdPlanLocal;

int32_t ff4_init_iods(Ff4SessionImpl *sess, Ff4MovieModel *moov, const Ff4OdsmTrackInit *param,
		      uint32_t esId)
{
	Ff4IodsModel *iods = NULL;
	int32_t ret = FF4_OK;

	if (sess == NULL || moov == NULL || param == NULL) {
		ret = FF4_ERR_INVALID_ARG;
	} else if (moov->iods != NULL) {
		ret = FF4_ERR_INTERNAL;
	} else {
		iods = (Ff4IodsModel *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*iods));
		if (iods != NULL) {
			iods->objectDescrId = 1022u;
			iods->includeInline = 0xFEu;
			iods->odProfile = 0xFFu;
			iods->sceneProfile = param->sceneProfile;
			iods->audioProfile = param->audioProfile;
			iods->visualProfile = 0xFFu;
			iods->esId = esId;
			moov->iods = iods;
			iods = NULL;
		} else {
			ret = FF4_ERR_NO_MEM;
		}
	}
	ff4_pool_free(sess, iods);
	return ret;
}

int32_t ff4_set_mvhd_params(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, Ff4MovieModel *moov,
			    uint32_t mask, const uint32_t *params)
{
	uint8_t tmpBuf[88];
	Ff4MovieModel *tmp = (Ff4MovieModel *)tmpBuf;
	const Ff4MvhdParamInput *in = (const Ff4MvhdParamInput *)params;

	if (sess == NULL || opts == NULL || moov == NULL || params == NULL)
		return FF4_ERR_INVALID_ARG;

	ff4_memcpy(sess, tmpBuf, sizeof(tmpBuf), moov, sizeof(tmpBuf));

	if ((mask & 1u) != 0) {
		if ((opts->boxVerMode == 0 || opts->boxVerMode == 2) &&
		    (in->creationTime >> 32) != 0)
			return FF4_ERR_INVALID_STATE;
		tmp->creationTime = in->creationTime;
	}
	if ((mask & 2u) != 0) {
		if ((opts->boxVerMode == 0 || opts->boxVerMode == 2) &&
		    (in->modTime >> 32) != 0)
			return FF4_ERR_INVALID_STATE;
		tmp->modTime = in->modTime;
	}
	if ((mask & 4u) != 0) {
		if (in->timescale == 0)
			return FF4_ERR_INVALID_ARG;
		tmp->timescale = in->timescale;
	}
	if ((mask & 8u) != 0) {
		if ((opts->boxVerMode == 0 || opts->boxVerMode == 2) &&
		    (in->duration >> 32) != 0)
			return FF4_ERR_INVALID_STATE;
		tmp->duration = in->duration;
	}
	if ((mask & 0x10u) != 0)
		tmp->rate = (tmp->rate & 0x0000FFFFu) | ((uint32_t)in->rateHi << 16);
	if ((mask & 0x20u) != 0)
		tmp->rate = (tmp->rate & 0xFFFF0000u) | (uint32_t)in->rateLo;
	if ((mask & 0x40u) != 0)
		tmp->volume = (uint16_t)((tmp->volume & 0x00FFu) | ((uint16_t)in->volHi << 8));
	if ((mask & 0x80u) != 0)
		tmp->volume = (uint16_t)((tmp->volume & 0xFF00u) | (uint16_t)in->volLo);
	if ((mask & 0x100u) != 0)
		ff4_memcpy(sess, tmp->matrix, sizeof(tmp->matrix), in->matrix, sizeof(tmp->matrix));
	if ((mask & 0x200u) != 0)
		tmp->nextTrackId = in->nextTrackId;

	tmp->mvhdMask |= mask;
	ff4_memcpy(sess, moov, sizeof(tmpBuf), tmpBuf, sizeof(tmpBuf));
	return FF4_OK;
}

int32_t ff4_set_mvhd_timestamps(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, Ff4MovieModel *moov,
				uint8_t flags, uint64_t creationTime, uint64_t modTime)
{
	Ff4MvhdParamInput in;
	uint32_t mask = 0;

	if (sess == NULL || opts == NULL || moov == NULL)
		return FF4_ERR_INVALID_ARG;

	ff4_memset(sess, &in, 0, sizeof(in));
	if ((flags & 1u) != 0) {
		mask |= 1u;
		in.creationTime = creationTime;
	}
	if ((flags & 2u) != 0) {
		mask |= 2u;
		in.modTime = modTime;
	}
	return ff4_set_mvhd_params(sess, opts, moov, mask, (const uint32_t *)&in);
}

int32_t ff4_set_iods_params(Ff4SessionImpl *sess, Ff4IodsModel *iods, uint32_t mask,
			    const uint16_t *params)
{
	Ff4IodsModel tmp;
	const uint8_t *bytes = (const uint8_t *)params;

	if (sess == NULL || iods == NULL || params == NULL)
		return FF4_ERR_INVALID_ARG;

	ff4_memcpy(sess, &tmp, sizeof(tmp), iods, sizeof(tmp));
	if ((mask & 1u) != 0) {
		if ((params[0] & 0xFC00u) != 0)
			return FF4_ERR_INVALID_ARG;
		tmp.objectDescrId = params[0];
	}
	if ((mask & 2u) != 0) {
		if ((bytes[2] & 0xFEu) != 0)
			return FF4_ERR_INVALID_ARG;
		tmp.urlFlag = bytes[2];
	}
	if ((mask & 4u) != 0)
		tmp.includeInline = bytes[3];
	if ((mask & 8u) != 0)
		tmp.odProfile = bytes[4];
	if ((mask & 0x10u) != 0)
		tmp.sceneProfile = bytes[5];
	if ((mask & 0x20u) != 0)
		tmp.audioProfile = bytes[6];
	if ((mask & 0x40u) != 0)
		tmp.visualProfile = bytes[7];

	ff4_memcpy(sess, iods, sizeof(*iods), &tmp, sizeof(tmp));
	return FF4_OK;
}

int32_t ff4_write_es_id_inc_payload(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
				    const uint32_t *esIdPtr, uint64_t *outWritten, uint64_t *accumWritten)
{
	uint8_t buf[4];
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || esIdPtr == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_box_seek(sess, fileCtx, pos, 0);
	if (ret != FF4_OK)
		return ret;

	ff4_memset(sess, buf, 0, sizeof(buf));
	ff4_put_be32(buf, esIdPtr[2]);

	ret = ff4_box_write(sess, fileCtx, buf, sizeof(buf), NULL, &total);
	if (ret == FF4_OK) {
		if (outWritten != NULL)
			*outWritten = total;
		if (accumWritten != NULL)
			*accumWritten += total;
	}
	return ret;
}

__attribute__((noinline)) int32_t ff4_write_es_id_inc_descr(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
				  const Ff4EsIdIncPlan *plan, uint64_t *outWritten, uint64_t *accumWritten)
{
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_write_descr_header(sess, fileCtx, pos, plan->size, 14u, NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_write_es_id_inc_payload(sess, fileCtx, pos + total,
						  (const uint32_t *)plan, NULL, &total);
		if (ret == FF4_OK) {
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}

int32_t ff4_write_iod_payload(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
			      const Ff4IodPlan *plan, uint64_t *outWritten, uint64_t *accumWritten)
{
	Ff4IodsModel model;
	uint8_t buf[7];
	uint8_t *p;
	uint16_t packedId;
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_box_seek(sess, fileCtx, pos, 0);
	if (ret != FF4_OK)
		return ret;

	ff4_memcpy(sess, &model, sizeof(model), &plan->model, sizeof(model));
	packedId = (uint16_t)(((model.objectDescrId & 0x3FFu) << 6) |
			      ((model.urlFlag & 1u) << 4) | 0x0Fu);
	ff4_memset(sess, buf, 0, sizeof(buf));
	p = buf;
	ff4_put_be16(p, packedId);
	p += 2;
	*p++ = model.includeInline;
	*p++ = model.odProfile;
	*p++ = model.sceneProfile;
	*p++ = model.audioProfile;
	*p++ = model.visualProfile;

	ret = ff4_box_write(sess, fileCtx, buf, (int32_t)(p - buf), NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_write_es_id_inc_descr(sess, fileCtx, pos + total, &plan->esIdInc,
						NULL, &total);
		if (ret == FF4_OK) {
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}

__attribute__((noinline)) int32_t ff4_write_iod_descr(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
			    const Ff4IodPlan *plan, uint64_t *outWritten, uint64_t *accumWritten)
{
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_write_descr_header(sess, fileCtx, pos, plan->size, 16u, NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_write_iod_payload(sess, fileCtx, pos + total, plan, NULL, &total);
		if (ret == FF4_OK) {
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}

int32_t ff4_write_iods_payload(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
			       const Ff4IodsPlan *plan, uint64_t *outWritten, uint64_t *accumWritten)
{
	uint8_t hdr[4];
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_box_seek(sess, fileCtx, pos, 0);
	if (ret != FF4_OK)
		return ret;

	ff4_memset(sess, hdr, 0, sizeof(hdr));
	ret = ff4_box_write(sess, fileCtx, hdr, sizeof(hdr), NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_write_iod_descr(sess, fileCtx, pos + total, &plan->iod, NULL, &total);
		if (ret == FF4_OK) {
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}

__attribute__((noinline)) int32_t ff4_write_iods_box(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, void *fileCtx,
			   uint64_t pos, const Ff4IodsPlan *plan,
			   uint64_t *outWritten, uint64_t *accumWritten)
{
	uint64_t total = 0;
	int32_t ret = FF4_OK;

	if (sess == NULL || opts == NULL)
		return FF4_ERR_INVALID_ARG;

	if (plan != NULL) {
		ret = ff4_write_box_header(sess, opts, fileCtx, pos, plan->boxSize, FF4_BOX_IODS,
					   NULL, &total);
		if (ret == FF4_OK)
			ret = ff4_write_iods_payload(sess, fileCtx, pos + total, plan, NULL, &total);
	}
	if (ret == FF4_OK) {
		if (outWritten != NULL)
			*outWritten = total;
		if (accumWritten != NULL)
			*accumWritten += total;
	}
	return ret;
}

int32_t ff4_write_mvhd_payload(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
			       const Ff4MoovPlan *moovMvhd, uint64_t *outWritten, uint64_t *accumWritten)
{
	const Ff4MvhdPlanLocal *plan = (const Ff4MvhdPlanLocal *)moovMvhd;
	Ff4MvhdModelLocal model;
	uint8_t buf[112];
	uint64_t total = 0;
	uint8_t *p;
	int32_t i;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_box_seek(sess, fileCtx, pos, 0);
	if (ret != FF4_OK)
		return ret;

	ff4_memcpy(sess, &model, sizeof(model), &plan->model, sizeof(model));
	ff4_memset(sess, buf, 0, sizeof(buf));
	p = buf;
	ff4_put_be32(p, (uint32_t)plan->version << 24);
	p += 4;
	if (plan->version == 1) {
		ff4_put_be64(p, model.creationTime);
		p += 8;
		ff4_put_be64(p, model.modTime);
		p += 8;
		ff4_put_be32(p, model.timescale);
		p += 4;
		ff4_put_be64(p, model.duration);
		p += 8;
	} else {
		ff4_put_be32(p, (uint32_t)model.creationTime);
		p += 4;
		ff4_put_be32(p, (uint32_t)model.modTime);
		p += 4;
		ff4_put_be32(p, model.timescale);
		p += 4;
		ff4_put_be32(p, (uint32_t)model.duration);
		p += 4;
	}

	ff4_put_be32(p, model.rate);
	p += 4;
	ff4_put_be16(p, model.volume);
	p += 2;
	p += 10; /* reserved */

	for (i = 0; i < 9; i++) {
		ff4_put_be32(p, (uint32_t)model.matrix[i]);
		p += 4;
	}
	p += 24; /* pre_defined[6] */
	ff4_put_be32(p, model.nextTrackId);
	p += 4;

	ret = ff4_box_write(sess, fileCtx, buf, (int32_t)(p - buf), NULL, &total);
	if (ret == FF4_OK) {
		if (outWritten != NULL)
			*outWritten = total;
		if (accumWritten != NULL)
			*accumWritten += total;
	}
	return ret;
}

__attribute__((noinline)) int32_t ff4_write_mvhd_box(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, void *fileCtx,
			   uint64_t pos, const Ff4MoovPlan *moovMvhd,
			   uint64_t *outWritten, uint64_t *accumWritten)
{
	const Ff4MvhdPlanLocal *plan = (const Ff4MvhdPlanLocal *)moovMvhd;
	uint64_t boxSize = 0;
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || opts == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_calc_box_size(sess, opts, (plan->version == 1) ? 112u : 100u, &boxSize);
	if (ret != FF4_OK)
		return ret;

	ret = ff4_write_box_header(sess, opts, fileCtx, pos, boxSize, FF4_BOX_MVHD, NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_write_mvhd_payload(sess, fileCtx, pos + total, moovMvhd, NULL, &total);
		if (ret == FF4_OK) {
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}

int32_t ff4_write_moov_payload(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, void *fileCtx,
			       uint64_t pos, const Ff4MoovPlan *plan,
			       uint64_t *outWritten, uint64_t *accumWritten)
{
	const Ff4TrakPlan *trak;
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || opts == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_write_mvhd_box(sess, opts, fileCtx, pos,
				 (const Ff4MoovPlan *)&plan->mvhdVersion, NULL, &total);
	if (ret == FF4_OK)
		ret = ff4_write_iods_box(sess, opts, fileCtx, pos + total,
					 (const Ff4IodsPlan *)plan->iodsPlan, NULL, &total);
	if (ret == FF4_OK) {
		for (trak = plan->trakHead; trak != NULL; trak = trak->next) {
			ret = ff4_write_trak_box(sess, opts, fileCtx, pos + total, trak,
						 NULL, &total);
			if (ret != FF4_OK)
				return ret;
		}
		ret = ff4_write_mvex_box(sess, opts, fileCtx, pos + total,
					 (const Ff4MvexPlan *)plan->mvexPlan, NULL, &total);
		if (ret == FF4_OK) {
			ret = ff4_write_usmt_box(sess, opts, fileCtx, pos + total, plan->uuidPlan,
						 NULL, &total);
			if (ret == FF4_OK) {
				if (outWritten != NULL)
					*outWritten = total;
				if (accumWritten != NULL)
					*accumWritten += total;
			}
		}
	}
	return ret;
}

int32_t ff4_plan_es_id_inc(Ff4SessionImpl *sess, const Ff4IodsModel *model, Ff4EsIdIncPlan *outPlan)
{
	if (sess == NULL || model == NULL || outPlan == NULL)
		return FF4_ERR_INVALID_ARG;
	outPlan->esId = model->esId;
	/* the payload writer is handed the plan as its words; the id is the third */
	return ff4_write_es_id_inc_payload(sess, NULL, 0, (const uint32_t *)outPlan,
					   &outPlan->size, NULL);
}

int32_t ff4_plan_iod_descr(Ff4SessionImpl *sess, const Ff4IodsModel *model, Ff4IodPlan *outPlan)
{
	int32_t ret;

	if (sess == NULL || model == NULL || outPlan == NULL)
		return FF4_ERR_INVALID_ARG;

	ff4_memcpy(sess, &outPlan->model, sizeof(outPlan->model), model, sizeof(*model));
	ret = ff4_plan_es_id_inc(sess, model, &outPlan->esIdInc);
	if (ret == FF4_OK)
		ret = ff4_write_iod_payload(sess, NULL, 0, outPlan, &outPlan->size, NULL);
	return ret;
}

__attribute__((noinline)) int32_t ff4_plan_iods(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, const Ff4IodsModel *model,
		      Ff4IodsPlan *outPlan)
{
	uint64_t payloadSize = 0;
	int32_t ret;

	if (sess == NULL || opts == NULL || model == NULL || outPlan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_plan_iod_descr(sess, model, &outPlan->iod);
	if (ret == FF4_OK) {
		ret = ff4_write_iods_payload(sess, NULL, 0, outPlan, &payloadSize, NULL);
		if (ret == FF4_OK)
			ret = ff4_calc_box_size(sess, opts, payloadSize, &outPlan->boxSize);
	}
	return ret;
}

__attribute__((noinline)) int32_t ff4_calc_next_track_id(Ff4SessionImpl *sess, const Ff4TrackModel *head, uint32_t *outNextId)
{
	uint32_t maxId = 0;
	uint32_t nextId;
	const Ff4TrackModel *cur = head;

	if (sess == NULL || outNextId == NULL)
		return FF4_ERR_INVALID_ARG;

	while (cur != NULL) {
		if (maxId < cur->trackId)
			maxId = cur->trackId;
		cur = cur->next;
	}

	if (maxId < 0x7Fu)
		nextId = maxId + 1u;
	else if (maxId < 0x400u)
		nextId = 0x400u;
	else if (maxId < 0xF7FFu)
		nextId = maxId + 1u;
	else
		nextId = 0xFFFFFFFFu;

	*outNextId = nextId;
	return FF4_OK;
}

int32_t ff4_calc_movie_duration(Ff4SessionImpl *sess, uint32_t movieTimescale,
				const Ff4TrackModel *head, uint64_t *outDur)
{
	const Ff4TrackModel *cur = head;
	uint64_t maxDur = 0;
	int32_t ret = FF4_OK;

	if (sess == NULL || outDur == NULL)
		return FF4_ERR_INVALID_ARG;

	while (cur != NULL) {
		uint64_t dur = 0;
		if ((cur->tkhdMask & 0x10u) != 0) {
			dur = cur->duration;
		} else {
			ret = ff4_calc_track_duration(sess, movieTimescale, cur, &dur);
			if (ret != FF4_OK)
				return ret;
		}
		if (maxDur < dur)
			maxDur = dur;
		cur = cur->next;
	}

	*outDur = maxDur;
	return FF4_OK;
}

int32_t ff4_plan_mvhd(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, const Ff4MovieModel *moov,
		      void *outMvhdPlan)
{
	Ff4MvhdPlanLocal *plan = (Ff4MvhdPlanLocal *)outMvhdPlan;
	int32_t ret = FF4_OK;

	if (sess == NULL || opts == NULL || moov == NULL || outMvhdPlan == NULL)
		return FF4_ERR_INVALID_ARG;

	ff4_memcpy(sess, &plan->model, sizeof(plan->model), moov, sizeof(plan->model));
	if ((plan->model.mask & 8u) == 0)
		ret = ff4_calc_movie_duration(sess, moov->timescale, moov->trackHead,
					      &plan->model.duration);
	if (ret == FF4_OK && (plan->model.mask & 0x200u) == 0)
		ret = ff4_calc_next_track_id(sess, moov->trackHead, &plan->model.nextTrackId);
	if (ret == FF4_OK)
		ret = ff4_choose_box_version(opts, plan->model.creationTime, plan->model.modTime,
					     plan->model.duration, &plan->version);
	return ret;
}

int32_t ff4_plan_moov(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, Ff4MovieModel *moov,
		      Ff4MoovPlan *outPlan)
{
	Ff4TrackModel *track;
	Ff4TrakPlan *trakPlan = NULL;
	Ff4IodsPlan *iodsPlan = NULL;
	Ff4MvexPlan *mvexPlan = NULL;
	Ff4UuidPlan *uuidPlan = NULL;
	uint32_t fragCount = 0;
	uint64_t payloadSize = 0;
	int32_t ret = FF4_OK;

	if (sess == NULL || opts == NULL || moov == NULL || outPlan == NULL) {
		ret = FF4_ERR_INVALID_ARG;
	} else {
		for (track = moov->trackHead; track != NULL; track = track->next) {
			trakPlan = (Ff4TrakPlan *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*trakPlan));
			if (trakPlan == NULL) {
				ret = FF4_ERR_NO_MEM;
				break;
			}
			ret = ff4_plan_trak(sess, opts, moov->timescale, track, trakPlan);
			if (ret != FF4_OK)
				break;
			if (outPlan->trakHead != NULL)
				outPlan->trakTail->next = trakPlan;
			else
				outPlan->trakHead = trakPlan;
			outPlan->trakTail = trakPlan;
			trakPlan = NULL;
		}

		if (ret == FF4_OK)
			ret = ff4_plan_mvhd(sess, opts, moov, &outPlan->mvhdVersion);

		if (ret == FF4_OK && moov->iods != NULL) {
			iodsPlan = (Ff4IodsPlan *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*iodsPlan));
			if (iodsPlan == NULL) {
				ret = FF4_ERR_NO_MEM;
			} else {
				ret = ff4_plan_iods(sess, opts, moov->iods, iodsPlan);
				if (ret == FF4_OK) {
					outPlan->iodsPlan = iodsPlan;
					iodsPlan = NULL;
				}
			}
		}

		if (ret == FF4_OK)
			ret = ff4_get_fragment_count(moov, &fragCount);

		if (ret == FF4_OK && fragCount != 0) {
			mvexPlan = (Ff4MvexPlan *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*mvexPlan));
			if (mvexPlan == NULL) {
				ret = FF4_ERR_NO_MEM;
			} else {
				ret = ff4_plan_mvex(sess, opts, moov, mvexPlan);
				if (ret == FF4_OK) {
					outPlan->mvexPlan = mvexPlan;
					mvexPlan = NULL;
				}
			}
		}

		if (ret == FF4_OK && (moov->mtdtHead != NULL || moov->mtdfHead != NULL ||
				      moov->mtsmHead != NULL)) {
			uuidPlan = (Ff4UuidPlan *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*uuidPlan));
			if (uuidPlan == NULL) {
				ret = FF4_ERR_NO_MEM;
			} else {
				ret = ff4_plan_usmt(sess, opts, &moov->mtdtHead, uuidPlan);
				if (ret == FF4_OK) {
					outPlan->uuidPlan = uuidPlan;
					uuidPlan = NULL;
				}
			}
		}

		if (ret == FF4_OK)
			ret = ff4_write_moov_payload(sess, opts, NULL, 0, outPlan, &payloadSize, NULL);
		if (ret == FF4_OK)
			ret = ff4_calc_box_size(sess, opts, payloadSize, &outPlan->boxSize);
	}
	ff4_pool_free(sess, iodsPlan);
	ff4_free_trak_plan_list(sess, trakPlan);
	ff4_free_mvex_plan(sess, mvexPlan);
	ff4_free_uuid_plan(sess, uuidPlan);
	return ret;
}

int32_t ff4_write_moov_box(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, void *fileCtx,
			   uint64_t pos, const Ff4MoovPlan *plan,
			   uint64_t *outWritten, uint64_t *accumWritten)
{
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || opts == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_write_box_header(sess, opts, fileCtx, pos, plan->boxSize, FF4_BOX_MOOV,
				   NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_write_moov_payload(sess, opts, fileCtx, pos + total, plan, NULL, &total);
		if (ret == FF4_OK) {
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}

int32_t ff4_plan_mehd(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, const Ff4MovieModel *moov,
		      Ff4MehdPlan *outPlan)
{
	Ff4MehdPlan tmp;
	const Ff4TrackModel *track;
	uint64_t maxDur = 0;
	int32_t ret = FF4_OK;

	if (sess == NULL || opts == NULL || moov == NULL || outPlan == NULL)
		return FF4_ERR_INVALID_ARG;

	ff4_memset(sess, &tmp, 0, sizeof(tmp));
	for (track = moov->trackHead; track != NULL; track = track->next) {
		if (track->fragTail != NULL) {
			uint64_t baseTime = track->fragTail->baseDecodeTime;
			uint64_t duration = track->fragTail->totalDuration;
			uint64_t scaled = 0;
			if (~baseTime < duration)
				return FF4_ERR_OVERFLOW;
			ret = ff4_rescale_u64(baseTime + duration, track->mdhdTimescale, moov->timescale,
					      &scaled);
			if (ret != FF4_OK)
				return ret;
			if (maxDur < scaled)
				maxDur = scaled;
		}
	}

	if (opts->mehdMode == 2 && (maxDur >> 32) != 0)
		return FF4_ERR_INVALID_STATE;

	tmp.version = (uint8_t)((opts->mehdMode == 3 || (maxDur >> 32) != 0) ? 1 : 0);
	tmp.fragDuration = maxDur;
	ff4_memcpy(sess, outPlan, sizeof(*outPlan), &tmp, sizeof(tmp));
	return FF4_OK;
}

int32_t ff4_plan_trex(Ff4SessionImpl *sess, const Ff4TrackModel *track, Ff4TrexPlan *outPlan)
{
	Ff4TrexPlan tmp;

	if (sess == NULL || track == NULL || outPlan == NULL)
		return FF4_ERR_INVALID_ARG;

	ff4_memset(sess, &tmp, 0, sizeof(tmp));
	tmp.trackId = track->trackId;
	tmp.descIdx = track->trexDescIdx;
	tmp.sampleDur = track->trexSampleDur;
	tmp.sampleSize = track->trexSampleSize;
	tmp.sampleFlags = track->trexSampleFlags;
	ff4_memcpy(sess, outPlan, sizeof(*outPlan), &tmp, sizeof(tmp));
	return FF4_OK;
}

__attribute__((noinline)) int32_t ff4_free_mvex_plan(Ff4SessionImpl *sess, void *plan)
{
	Ff4MvexPlan *mp = (Ff4MvexPlan *)plan;

	if (sess == NULL)
		return FF4_ERR_INVALID_ARG;
	if (mp != NULL) {
		Ff4TrexPlan *cur;
		if (mp->mehd != NULL)
			ff4_pool_free(sess, mp->mehd);
		cur = mp->trexHead;
		while (cur != NULL) {
			Ff4TrexPlan *next = cur->next;
			ff4_pool_free(sess, cur);
			cur = next;
		}
		ff4_pool_free(sess, mp);
	}
	return FF4_OK;
}

int32_t ff4_write_trex_payload(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
			       const Ff4TrexPlan *plan, uint64_t *outWritten, uint64_t *accumWritten)
{
	uint8_t buf[24];
	uint8_t *p;
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_box_seek(sess, fileCtx, pos, 0);
	if (ret != FF4_OK)
		return ret;

	ff4_memset(sess, buf, 0, sizeof(buf));
	p = buf;
	ff4_put_be32(p, 0);
	p += 4;
	ff4_put_be32(p, plan->trackId);
	p += 4;
	ff4_put_be32(p, plan->descIdx);
	p += 4;
	ff4_put_be32(p, plan->sampleDur);
	p += 4;
	ff4_put_be32(p, plan->sampleSize);
	p += 4;
	ff4_put_be32(p, plan->sampleFlags);
	p += 4;

	ret = ff4_box_write(sess, fileCtx, buf, (int32_t)(p - buf), NULL, &total);
	if (ret == FF4_OK) {
		if (outWritten != NULL)
			*outWritten = total;
		if (accumWritten != NULL)
			*accumWritten += total;
	}
	return ret;
}

__attribute__((noinline)) int32_t ff4_write_trex_box(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, void *fileCtx,
			   uint64_t pos, const Ff4TrexPlan *plan,
			   uint64_t *outWritten, uint64_t *accumWritten)
{
	uint64_t boxSize = 0;
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || opts == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_calc_box_size(sess, opts, 24u, &boxSize);
	if (ret != FF4_OK)
		return ret;

	ret = ff4_write_box_header(sess, opts, fileCtx, pos, boxSize, FF4_BOX_TREX, NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_write_trex_payload(sess, fileCtx, pos + total, plan, NULL, &total);
		if (ret == FF4_OK) {
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}

int32_t ff4_write_mehd_payload(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
			       const Ff4MehdPlan *plan, uint64_t *outWritten, uint64_t *accumWritten)
{
	uint8_t buf[12];
	uint64_t total = 0;
	uint8_t *p;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_box_seek(sess, fileCtx, pos, 0);
	if (ret != FF4_OK)
		return ret;

	ff4_memset(sess, buf, 0, sizeof(buf));
	p = buf;
	ff4_put_be32(p, (uint32_t)plan->version << 24);
	p += 4;
	if (plan->version == 1) {
		ff4_put_be64(p, plan->fragDuration);
		p += 8;
	} else {
		ff4_put_be32(p, (uint32_t)plan->fragDuration);
		p += 4;
	}

	ret = ff4_box_write(sess, fileCtx, buf, (int32_t)(p - buf), NULL, &total);
	if (ret == FF4_OK) {
		if (outWritten != NULL)
			*outWritten = total;
		if (accumWritten != NULL)
			*accumWritten += total;
	}
	return ret;
}

__attribute__((noinline)) int32_t ff4_write_mehd_box(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, void *fileCtx,
			   uint64_t pos, const Ff4MehdPlan *plan,
			   uint64_t *outWritten, uint64_t *accumWritten)
{
	uint64_t boxSize = 0;
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || opts == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_calc_box_size(sess, opts, (plan->version == 1) ? 12u : 8u, &boxSize);
	if (ret != FF4_OK)
		return ret;

	ret = ff4_write_box_header(sess, opts, fileCtx, pos, boxSize, FF4_BOX_MEHD, NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_write_mehd_payload(sess, fileCtx, pos + total, plan, NULL, &total);
		if (ret == FF4_OK) {
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}

__attribute__((noinline)) int32_t ff4_write_mvex_payload(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, void *fileCtx,
			       uint64_t pos, const Ff4MvexPlan *plan,
			       uint64_t *outWritten, uint64_t *accumWritten)
{
	const Ff4TrexPlan *trex;
	uint64_t total = 0;
	int32_t ret = FF4_OK;

	if (sess == NULL || opts == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	if (plan->mehd != NULL)
		ret = ff4_write_mehd_box(sess, opts, fileCtx, pos, plan->mehd, NULL, &total);
	if (ret == FF4_OK) {
		for (trex = plan->trexHead; trex != NULL; trex = trex->next) {
			ret = ff4_write_trex_box(sess, opts, fileCtx, pos + total, trex,
						 NULL, &total);
			if (ret != FF4_OK)
				return ret;
		}
		if (outWritten != NULL)
			*outWritten = total;
		if (accumWritten != NULL)
			*accumWritten += total;
	}
	return ret;
}

int32_t ff4_plan_mvex(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, const Ff4MovieModel *moov,
		      Ff4MvexPlan *outPlan)
{
	Ff4MvexPlan *plan = NULL;
	Ff4MehdPlan *mehd = NULL;
	Ff4TrexPlan *trex = NULL;
	const Ff4TrackModel *track;
	uint64_t payloadSize = 0;
	int32_t ret = FF4_OK;

	if (sess == NULL || opts == NULL || moov == NULL || outPlan == NULL) {
		ret = FF4_ERR_INVALID_ARG;
	} else {
		plan = (Ff4MvexPlan *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*plan));
		if (plan == NULL) {
			ret = FF4_ERR_NO_MEM;
		} else {
			if (opts->mehdMode != 0) {
				mehd = (Ff4MehdPlan *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*mehd));
				if (mehd == NULL) {
					ret = FF4_ERR_NO_MEM;
				} else {
					ret = ff4_plan_mehd(sess, opts, moov, mehd);
					if (ret == FF4_OK) {
						plan->mehd = mehd;
						mehd = NULL;
					}
				}
			}

			if (ret == FF4_OK) {
				for (track = moov->trackHead; track != NULL; track = track->next) {
					trex = (Ff4TrexPlan *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*trex));
					if (trex == NULL) {
						ret = FF4_ERR_NO_MEM;
						break;
					}
					ret = ff4_plan_trex(sess, track, trex);
					if (ret != FF4_OK)
						break;
					if (plan->trexHead != NULL)
						plan->trexTail->next = trex;
					else
						plan->trexHead = trex;
					plan->trexTail = trex;
					trex = NULL;
				}
			}

			if (ret == FF4_OK)
				ret = ff4_write_mvex_payload(sess, opts, NULL, 0, plan, &payloadSize, NULL);
			if (ret == FF4_OK)
				ret = ff4_calc_box_size(sess, opts, payloadSize, &plan->boxSize);
			if (ret == FF4_OK) {
				ff4_memcpy(sess, outPlan, sizeof(*outPlan), plan, sizeof(*plan));
				plan->mehd = NULL;
				plan->trexHead = NULL;
				plan->trexTail = NULL;
			}
		}
	}

	ff4_pool_free(sess, mehd);
	ff4_pool_free(sess, trex);
	ff4_free_mvex_plan(sess, plan);
	return ret;
}

__attribute__((noinline)) int32_t ff4_write_mvex_box(Ff4SessionImpl *sess, const Ff4FormatOpts *opts, void *fileCtx,
			   uint64_t pos, const Ff4MvexPlan *plan,
			   uint64_t *outWritten, uint64_t *accumWritten)
{
	uint64_t total = 0;
	int32_t ret = FF4_OK;

	if (sess == NULL || opts == NULL)
		return FF4_ERR_INVALID_ARG;

	if (plan != NULL) {
		ret = ff4_write_box_header(sess, opts, fileCtx, pos, plan->boxSize, FF4_BOX_MVEX,
					   NULL, &total);
		if (ret == FF4_OK)
			ret = ff4_write_mvex_payload(sess, opts, fileCtx, pos + total, plan,
						     NULL, &total);
	}
	if (ret == FF4_OK) {
		if (outWritten != NULL)
			*outWritten = total;
		if (accumWritten != NULL)
			*accumWritten += total;
	}
	return ret;
}

int32_t ff4_set_trex_defaults(Ff4WriterModels *models, uint32_t trackIdx, uint32_t mask,
			      const uint32_t *params)
{
	Ff4TrackModel *track = NULL;
	int32_t ret;

	if (models == NULL || trackIdx == 0 || params == NULL)
		return FF4_ERR_INVALID_ARG;
	if (models->moov == NULL)
		return FF4_ERR_INVALID_STATE;

	ret = ff4_get_track_at(models->moov->trackHead, trackIdx, &track);
	if (ret != FF4_OK)
		return ret;
	if (track == NULL)
		return FF4_ERR_INVALID_STATE;

	if ((mask & 1u) != 0) {
		track->trexMask |= 1u;
		track->trexDescIdx = params[0];
	}
	if ((mask & 2u) != 0) {
		track->trexMask |= 2u;
		track->trexSampleDur = params[1];
	}
	if ((mask & 4u) != 0) {
		track->trexMask |= 4u;
		track->trexSampleSize = params[2];
	}
	if ((mask & 8u) != 0) {
		track->trexMask |= 8u;
		track->trexSampleFlags = params[3];
	}
	return FF4_OK;
}

int32_t ff4_finalize_trex_defaults(Ff4WriterModels *models)
{
	Ff4TrackModel *track;

	if (models == NULL)
		return FF4_ERR_INVALID_ARG;
	if (models->moov == NULL)
		return FF4_ERR_INVALID_STATE;

	for (track = models->moov->trackHead; track != NULL; track = track->next) {
		Ff4SampleTableModel *frag = track->fragHead;
		if ((track->trexMask & 1u) == 0) {
			if (frag != NULL && frag->stscHead != NULL && frag->stscHead->entries != NULL)
				track->trexDescIdx = ((const uint32_t *)frag->stscHead->entries)[2];
			else
				track->trexDescIdx = 1u;
		}
		if ((track->trexMask & 2u) == 0) {
			if (frag != NULL && frag->sttsHead != NULL && frag->sttsHead->entries != NULL)
				track->trexSampleDur = ((const uint32_t *)frag->sttsHead->entries)[1];
			else
				track->trexSampleDur = 0u;
		}
		if ((track->trexMask & 4u) == 0) {
			uint32_t sz = 0;
			if (frag != NULL) {
				if (frag->fixedSampleSize != 0)
					sz = frag->fixedSampleSize;
				else if (frag->stszHead != NULL && frag->stszHead->entries != NULL)
					sz = ((const uint32_t *)frag->stszHead->entries)[0];
			}
			track->trexSampleSize = sz;
		}
		if ((track->trexMask & 8u) == 0) {
			uint32_t flags = 0x10000u;
			if (frag != NULL && frag->stssHead == NULL && frag->hasSyncSample != 0)
				flags = 0u;
			track->trexSampleFlags = flags;
		}
	}
	return FF4_OK;
}

int32_t ff4_is_valid_tref_id_hi(uint32_t id, int32_t *outValid)
{
	if (outValid == NULL)
		return FF4_ERR_INVALID_ARG;
	*outValid = (id >= 0x100u && id <= 0x3FDu) ? 1 : 0;
	return FF4_OK;
}

int32_t ff4_is_valid_tref_id_lo(uint32_t id, int32_t *outValid)
{
	if (outValid == NULL)
		return FF4_ERR_INVALID_ARG;
	*outValid = (id >= 0x80u && id <= 0xFFu) ? 1 : 0;
	return FF4_OK;
}

__attribute__((noinline)) int32_t ff4_add_tref_tag(Ff4SessionImpl *sess, Ff4TrefEntry *entry, const void *tagParam)
{
	const uint8_t *bytes = (const uint8_t *)tagParam;
	Ff4NodeU8 *found = NULL;
	Ff4NodeU8 *node = NULL;
	int32_t ret;

	if (sess == NULL || entry == NULL || tagParam == NULL) {
		ret = FF4_ERR_INVALID_ARG;
	} else {
		ret = ff4_find_u8_node(entry->extraIds, bytes[8], &found);
		if (ret == FF4_OK) {
			if (found == NULL) {
				uint8_t tag;

				node = (Ff4NodeU8 *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*node));
				tag = bytes[8];
				if (node == NULL) {
					ret = FF4_ERR_NO_MEM;
				} else {
					node->value = tag;
					if (entry->extraIds != NULL)
						entry->extraIdsTail->next = node;
					else
						entry->extraIds = node;
					entry->extraIdsTail = node;
					node = NULL;
				}
			}
		}
	}
	ff4_free_id_list(sess, node);
	return ret;
}

__attribute__((noinline)) int32_t ff4_set_tref_value(Ff4SessionImpl *sess, Ff4TrefEntry *entry, const void *valParam)
{
	const uint32_t *words = (const uint32_t *)valParam;
	Ff4NodeU32 *node = NULL;
	int32_t ret = FF4_OK;

	if (sess == NULL || entry == NULL || valParam == NULL) {
		ret = FF4_ERR_INVALID_ARG;
	} else if (entry->trackIds != NULL) {
		entry->trackIds->value = words[1];
	} else {
		node = (Ff4NodeU32 *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*node));
		if (node == NULL) {
			ret = FF4_ERR_NO_MEM;
		} else {
			node->value = words[1];
			if (entry->trackIds != NULL)
				entry->trackIdsTail->next = node;
			else
				entry->trackIds = node;
			entry->trackIdsTail = node;
			node = NULL;
		}
	}
	ff4_free_track_id_list(sess, node);
	return ret;
}

int32_t ff4_add_meta_tref(Ff4SessionImpl *sess, Ff4TrefEntry **headTail, const uint16_t *param)
{
	Ff4TrefEntry *found = NULL;
	Ff4TrefEntry *node = NULL;
	int32_t ret;

	if (sess == NULL || headTail == NULL || param == NULL) {
		ret = FF4_ERR_INVALID_ARG;
	} else {
		ret = ff4_find_tref_by_id(headTail[0], param[0], &found);
		if (ret == FF4_OK) {
			if (found != NULL) {
				ret = ff4_set_tref_value(sess, found, param);
				if (ret == FF4_OK)
					ret = ff4_add_tref_tag(sess, found, param);
			} else {
				uint16_t type;

				node = (Ff4TrefEntry *)ff4_pool_alloc(sess, FF4_POOL_META, sizeof(*node));
				type = param[0];
				if (node == NULL) {
					ret = FF4_ERR_NO_MEM;
				} else {
					node->type = type;
					ret = ff4_set_tref_value(sess, node, param);
					if (ret == FF4_OK)
						ret = ff4_add_tref_tag(sess, node, param);
					if (ret == FF4_OK) {
						if (headTail[0] != NULL)
							headTail[1]->next = node;
						else
							headTail[0] = node;
						headTail[1] = node;
						node = NULL;
					}
				}
			}
		}
	}
	ff4_free_tref_list(sess, node);
	return ret;
}

int32_t ff4_add_meta_item(Ff4SessionImpl *sess, Ff4MetaDataList *meta, const void *param)
{
	const Ff4MetaItemInput *in = (const Ff4MetaItemInput *)param;
	Ff4MetaItemNode *found = NULL;
	Ff4MetaItemNode *node = NULL;
	int32_t ret;

	if (sess == NULL || meta == NULL || param == NULL) {
		ret = FF4_ERR_INVALID_ARG;
	} else {
		ret = ff4_find_meta_item_by_tag(meta->dataHead, in->tag, &found, NULL);
		if (ret == FF4_OK) {
			if (found != NULL) {
				found->flags = in->flags;
				ret = ff4_copy_data_buf(sess, 0, (Ff4BoxDataBuf *)&found->data,
							in->data, in->size);
			} else {
				node = (Ff4MetaItemNode *)ff4_pool_alloc(sess, FF4_POOL_META,
									 sizeof(*node));
				if (node == NULL) {
					ret = FF4_ERR_NO_MEM;
				} else {
					node->tag = in->tag;
					node->flags = in->flags;
					ret = ff4_copy_data_buf(sess, 0,
								(Ff4BoxDataBuf *)&node->data,
								in->data, in->size);
					if (ret == FF4_OK) {
						if (meta->dataHead == NULL) {
							meta->dataHead = node;
							meta->dataTail = node;
							node = NULL;
						} else {
							meta->dataTail->next = node;
							meta->dataTail = node;
							node = NULL;
						}
					}
				}
			}
		}
	}

	ff4_free_meta_list(sess, node);
	return ret;
}

int32_t ff4_write_meta_item_payload(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
				    const Ff4MetaItemPlan *plan, uint64_t *outWritten, uint64_t *accumWritten)
{
	Ff4MetaItemNode item;
	uint8_t hdr[3];
	uint8_t *p;
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_box_seek(sess, fileCtx, pos, 0);
	if (ret != FF4_OK)
		return ret;

	ff4_memcpy(sess, &item, sizeof(item), plan->item, sizeof(item));
	ff4_memset(sess, hdr, 0, sizeof(hdr));
	p = hdr;
	*p++ = item.tag;
	ff4_put_be16(p, item.flags);
	p += 2;

	ret = ff4_box_write(sess, fileCtx, hdr, (int32_t)(p - hdr), NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_box_write(sess, fileCtx, item.data, item.size, NULL, &total);
		if (ret == FF4_OK) {
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}

int32_t ff4_write_meta_item_descr(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
				  const Ff4MetaItemPlan *plan, uint64_t *outWritten, uint64_t *accumWritten)
{
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_write_descr_header(sess, fileCtx, pos, plan->boxSize, 11u, NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_write_meta_item_payload(sess, fileCtx, pos + total, plan, NULL, &total);
		if (ret == FF4_OK) {
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}

__attribute__((noinline)) int32_t ff4_write_meta_list_payload(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
				    const Ff4MetaBoxPlan *plan, uint64_t *outWritten, uint64_t *accumWritten)
{
	const Ff4MetaItemPlan *cur;
	uint64_t total = 0;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	for (cur = plan->head; cur != NULL; cur = cur->next) {
		ret = ff4_write_meta_item_descr(sess, fileCtx, pos + total, cur, NULL, &total);
		if (ret != FF4_OK)
			return ret;
	}
	if (outWritten != NULL)
		*outWritten = total;
	if (accumWritten != NULL)
		*accumWritten += total;
	return FF4_OK;
}

int32_t ff4_write_meta_list_descr(Ff4SessionImpl *sess, void *fileCtx, uint64_t pos,
				  const Ff4MetaBoxPlan *plan, uint64_t *outWritten, uint64_t *accumWritten)
{
	uint64_t total = 0;
	uint64_t bodyTotal = 0;
	int32_t ret;

	if (sess == NULL || plan == NULL)
		return FF4_ERR_INVALID_ARG;

	ret = ff4_write_descr_header(sess, fileCtx, pos, plan->boxSize, 5u, NULL, &total);
	if (ret == FF4_OK) {
		ret = ff4_write_meta_list_payload(sess, fileCtx, pos + total, plan,
						  &bodyTotal, NULL);
		if (ret == FF4_OK) {
			total += bodyTotal;
			if (outWritten != NULL)
				*outWritten = total;
			if (accumWritten != NULL)
				*accumWritten += total;
		}
	}
	return ret;
}
