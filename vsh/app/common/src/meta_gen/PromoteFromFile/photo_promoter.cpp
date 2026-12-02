/*
 * PhotoPromoter: shared base class for image metadata promoters (GIF, BMP,
 * TIFF, PNG, JPEG/MPO). Handles common stat/path fields, sort keys, thumbnail
 * generation via paf::image::Image, and DB row emission.
 */
#define PAF_SHARED_PTR_NOINLINE_ASSIGN
#include "photo_promoter.h"
#include <image/image.h>
#include <rtc/rtc.h>
#include <dbutil/collator.h>

namespace metagen {

static const int32_t kPhotoTableCapacities[PHOTO_TABLE_COUNT] = {
	26, 8, 8, 11
};

const char *g_photoColumnNames[PHOTO_TABLE_COUNT][PHOTO_TABLE_MAX_COLS] = {
	{
		"title",
		"genre_type",
		"duration",
		"description",
		"created_time",
		"last_updated_time",
		"imported_time",
		"size",
		"content_type",
		"container_type",
		"content_path",
		"content_path_ext",
		"appli_title",
		"appli_title_id",
		"appli_content_id",
		"appli_description",
		"copyright",
		"status",
		"permission_type",
		"width",
		"height",
		"orientation_type",
		"image_source_type",
		"appli_title_for_sort",
		"created_local_time_month",
		"supported_version"
	},
	{
		"codec_type",
		"pixel_aspect_ratio",
		"gps_id",
		"base_id",
		"exif_version",
		"mpo_type",
		"rep_image_offset",
		"rep_image_size",
		NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
		NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL
	},
	{
		"content_id",
		"latitude",
		"longitude",
		"altitude",
		"accuracy",
		"img_direction",
		"img_direction_ref",
		"map_datum",
		NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
		NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL
	},
	{
		"content_id",
		"content_table_type",
		"path",
		"width",
		"height",
		"data_type",
		"offset",
		"size",
		"codec_type",
		"data",
		"aspect_ratio",
		NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
		NULL, NULL, NULL, NULL, NULL
	}
};

PhotoPromoter::PhotoPromoter()
	: m_reader(NULL),
	  m_fields(NULL),
	  m_tables(NULL),
	  m_altThumbPath(),
	  m_thumbOffset(0),
	  m_thumbSize(0),
	  m_width(0),
	  m_height(0),
	  m_genreType(0),
	  m_allocator(NULL),
	  m_updateOnly(0),
	  m_codecType(0),
	  m_filePath(""),
	  m_dbConn(NULL)
{
	m_tables = (PhotoTable *)sce_paf_malloc(sizeof(PhotoTable) * PHOTO_TABLE_COUNT);
	if (m_tables != NULL) {
		for (int i = 0; i < PHOTO_TABLE_COUNT; ++i) {
			m_tables[i].count = 0;
			m_tables[i].fields = new MetadataField[kPhotoTableCapacities[i]];
			for (int j = 0; j < kPhotoTableCapacities[i]; ++j) {
				m_tables[i].fields[j].isKey = false;
				m_tables[i].fields[j].name.assign((const char *)NULL, 0);
				m_tables[i].fields[j].data = NULL;
				m_tables[i].fields[j].size = 0;
			}
		}
	}
}

int PhotoPromoter::ResetFields()
{
	if (m_fields != NULL) {
		delete[] m_fields;
		m_fields = NULL;
	}
	for (int i = 0; i < PHOTO_TABLE_COUNT; ++i)
		m_tables[i].count = 0;
	return 0;
}

PhotoPromoter::~PhotoPromoter()
{
	ResetFields();
	for (int i = 0; i < PHOTO_TABLE_COUNT; ++i) {
		for (int j = 0; j < kPhotoTableCapacities[i]; ++j) {
			if (m_tables[i].fields[j].data != NULL) {
				sce_paf_free(m_tables[i].fields[j].data);
				m_tables[i].fields[j].data = NULL;
			}
		}
		delete[] m_tables[i].fields;
	}
	sce_paf_free(m_tables);
}

int PhotoPromoter::AllocFields(PromoterFileContext *fileCtx, int count, int codecType)
{
	(void)fileCtx;
	m_fields = new PhotoField[count];
	m_codecType = codecType;
	return 0;
}

int PhotoPromoter::SetBlobField(int fieldId, const void *data, SceSize size)
{
	m_fields[fieldId].FreeBuffer();
	if (!m_fields[fieldId].AllocBuffer(size))
		return SCE_METAGEN_ERROR_NO_MEMORY;

	sce_paf_memcpy(m_fields[fieldId].allocBuf, data, size);
	m_fields[fieldId].blobPtr = m_fields[fieldId].allocBuf;
	m_fields[fieldId].useAltStr = false;
	m_fields[fieldId].valid = true;
	m_fields[fieldId].flag01 = false;
	m_fields[fieldId].type = PHOTO_FIELD_BLOB;
	m_fields[fieldId].count = 1;
	return 0;
}

int PhotoPromoter::SetStringField(int fieldId, const char *str)
{
	m_fields[fieldId].FreeBuffer();
	SceSize allocLen = sce_paf_strlen(str) + 1;
	if (!m_fields[fieldId].AllocBuffer(allocLen))
		return SCE_METAGEN_ERROR_NO_MEMORY;

	sce_paf_strncpy((char *)m_fields[fieldId].allocBuf, str, sce_paf_strlen(str));
	SceSize len = sce_paf_strlen(str);
	m_fields[fieldId].strPtr = (char *)m_fields[fieldId].allocBuf;
	m_fields[fieldId].strLen = len;
	m_fields[fieldId].useAltStr = false;
	m_fields[fieldId].valid = true;
	m_fields[fieldId].flag01 = false;
	m_fields[fieldId].type = PHOTO_FIELD_STRING;
	m_fields[fieldId].count = 1;
	return 0;
}

int PhotoPromoter::BuildSortKeyField(const paf::string &text, int fieldId)
{
	Collator *coll = CreateCollator(1);
	if (coll == NULL)
		return SCE_METAGEN_ERROR_NO_MEMORY;

	int ret = 0;
	int keyLen = 0;
	coll->SetAttribute(COLLATOR_ATTR_NUMERIC, true);
	if (coll->GetSortKey(text.c_str(), (int)text.size(), NULL, 0, &keyLen) != 0) {
		ret = SCE_METAGEN_ERROR_NO_LOADER;
	} else {
		SceSize sz = (SceSize)keyLen;
		SceUInt8 *buf = (SceUInt8 *)sce_paf_malloc(sz);
		if (buf != NULL) {
			if (coll->GetSortKey(text.c_str(), (int)text.size(), buf, (int)sz, &keyLen) != 0)
				ret = SCE_METAGEN_ERROR_NO_LOADER;
			else
				SetBlobField(fieldId, buf, sz);
		} else {
			ret = SCE_METAGEN_ERROR_NO_MEMORY;
		}
		if (buf != NULL)
			sce_paf_free(buf);
	}
	DestroyCollator(coll);
	return ret;
}

int PhotoPromoter::SetLocalMonthField(const paf::string &utcStr, int fieldId)
{
	paf::rtc::Tick utcTick = 0;
	if (paf::rtc::ParseSQLiteDateTime(&utcTick, utcStr.c_str()) != 0)
		return SCE_METAGEN_ERROR_NO_LOADER;

	paf::rtc::Tick localTick = 0;
	if (paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick) != 0)
		return SCE_METAGEN_ERROR_NO_LOADER;

	char buf[20];
	if (paf::rtc::FormatSQLiteDateTime(buf, sizeof(buf), &localTick, 'T') != 0)
		return SCE_METAGEN_ERROR_NO_LOADER;

	buf[8] = '0';
	buf[9] = '1';
	buf[10] = '\0';
	return SetStringField(fieldId, buf);
}

int PhotoPromoter::ConvertFieldToDbField(const char *colName, const PhotoField *src,
					 int *outErr, MetadataField *dst, bool isKey)
{
	*outErr = 0;
	if (dst->data != NULL) {
		sce_paf_free(dst->data);
		dst->data = NULL;
	}
	dst->isKey = isKey;
	dst->name = colName;

	switch (src->type) {
	case PHOTO_FIELD_INT32: {
		dst->size = 4;
		dst->type = 1;
		int32_t *p = (int32_t *)sce_paf_malloc(4);
		dst->data = p;
		*p = src->i32;
		break;
	}
	case PHOTO_FIELD_INT64: {
		dst->size = 8;
		dst->type = 1;
		int64_t *p = (int64_t *)sce_paf_malloc(8);
		dst->data = p;
		*p = src->i64;
		break;
	}
	case PHOTO_FIELD_STRING: {
		const char *sPtr = src->useAltStr ? src->altStrPtr : src->strPtr;
		SceSize sLen = src->useAltStr ? src->altStrLen : src->strLen;
		dst->size = sLen;
		dst->type = 2;
		void *p = sce_paf_malloc(sLen);
		dst->data = p;
		sce_paf_memcpy(p, sPtr, sLen);
		break;
	}
	case PHOTO_FIELD_FLOAT: {
		dst->size = 4;
		dst->type = 5;
		float *p = (float *)sce_paf_malloc(4);
		dst->data = p;
		*p = src->f32;
		break;
	}
	case PHOTO_FIELD_DOUBLE: {
		dst->size = 8;
		dst->type = 5;
		double *p = (double *)sce_paf_malloc(8);
		dst->data = p;
		*p = src->f64;
		break;
	}
	case PHOTO_FIELD_BLOB: {
		dst->size = src->allocSize;
		dst->type = 3;
		void *p = sce_paf_malloc(src->allocSize);
		dst->data = p;
		sce_paf_memcpy(p, src->blobPtr, src->allocSize);
		break;
	}
	default:
		return 1;
	}
	return 1;
}

int PhotoPromoter::GenerateThumbFromTempFile(void *dstBuf, float *outAspect)
{
	if (dstBuf == NULL)
		return SCE_PHOTO_ERROR_THUMB;

	*outAspect = 1.0f;
	int ret = 0;

	do {
		paf::common::SharedPtr<paf::image::Image> img =
			paf::image::Image::Open(m_altThumbPath.c_str(), m_allocator,
						paf::image::ImageFormat_None, 0, 0);
		if (img.get() == NULL) {
			ret = SCE_PHOTO_ERROR_THUMB;
			break;
		}

		paf::image::ImageExtent ext(128, 128);
		paf::image::ImageRotateType rotType = paf::image::ImageRotateType_None;
		paf::image::ImageFlipType flipType = paf::image::ImageFlipType_None;
		float wf = (float)m_width;
		float hf = (float)m_height;

		if (m_fields[PHOTO_F_ORIENTATION_TYPE].valid) {
			switch (m_fields[PHOTO_F_ORIENTATION_TYPE].i32) {
			case 2:
				flipType = paf::image::ImageFlipType_LeftRight;
				*outAspect = wf / hf;
				break;
			case 3:
				rotType = paf::image::ImageRotateType_Degree180;
				*outAspect = wf / hf;
				break;
			case 4:
				rotType = paf::image::ImageRotateType_Degree180;
				flipType = paf::image::ImageFlipType_LeftRight;
				*outAspect = wf / hf;
				break;
			case 5:
				rotType = paf::image::ImageRotateType_Degree90;
				flipType = paf::image::ImageFlipType_LeftRight;
				*outAspect = hf / wf;
				break;
			case 6:
				rotType = paf::image::ImageRotateType_Degree90;
				*outAspect = hf / wf;
				break;
			case 7:
				rotType = paf::image::ImageRotateType_Degree270;
				flipType = paf::image::ImageFlipType_LeftRight;
				*outAspect = hf / wf;
				break;
			case 8:
				rotType = paf::image::ImageRotateType_Degree270;
				*outAspect = hf / wf;
				break;
			default:
				*outAspect = wf / hf;
				break;
			}
		} else {
			*outAspect = wf / hf;
		}

		paf::common::SharedPtr<paf::image::Image> rotImg;
		if (rotType != paf::image::ImageRotateType_None)
			rotImg = img->Rotate(rotType);
		else
			rotImg = img;
		if (rotImg.get() == NULL) {
			ret = SCE_PHOTO_ERROR_THUMB;
			break;
		}

		paf::common::SharedPtr<paf::image::Image> flipImg;
		if (flipType != paf::image::ImageFlipType_None)
			flipImg = rotImg->Flip(flipType);
		else
			flipImg = rotImg;
		if (flipImg.get() == NULL) {
			ret = SCE_PHOTO_ERROR_THUMB;
			break;
		}

		paf::common::SharedPtr<paf::image::Image> resizedImg =
			flipImg->Resize(ext, paf::image::ImageResizeType_Lanczos3Filter);
		if (resizedImg.get() == NULL) {
			ret = SCE_PHOTO_ERROR_THUMB;
			break;
		}

		paf::common::SharedPtr<paf::image::Image> dxtImg =
			resizedImg->ConvertMode(ImageMode_DXT1,
						paf::image::ImageConvertModeType_Default);
		if (dxtImg.get() == NULL) {
			ret = SCE_PHOTO_ERROR_THUMB;
			break;
		}

		paf::image::ImageBuffer buf = dxtImg->ToBuffer(true);
		if (buf.buff == NULL) {
			ret = SCE_PHOTO_ERROR_THUMB;
			break;
		}

		if (paf::image::Image::SaveAsDds(dstBuf, 0x2080, buf.buff,
						 ext.w, ext, ImageMode_DXT1, 0) == 0) {
			ret = SCE_PHOTO_ERROR_THUMB;
			break;
		}
	} while (0);

	paf::LocalFile::RemoveFile(m_altThumbPath.c_str());
	return ret;
}

int PhotoPromoter::GenerateThumbFromImage(const char *srcPath, void *dstBuf, float *outAspect)
{
	if (srcPath == NULL || dstBuf == NULL || srcPath[0] == '\0')
		return SCE_PHOTO_ERROR_THUMB;

	*outAspect = 1.0f;
	int ret = 0;

	paf::common::SharedPtr<paf::image::Image> img =
		paf::image::Image::Open(srcPath, m_allocator,
					paf::image::ImageFormat_None,
					m_thumbOffset, m_thumbSize);
	if (img.get() == NULL)
		return SCE_PHOTO_ERROR_THUMB;

	paf::image::ImageExtent origExt = img->GetOriginalExtent();
	ImageMode mode = img->GetMode();
	paf::image::ImageExtent dstExt(128, 128);
	paf::image::ImageExtent decExt(128, 128);
	paf::image::ImageRotateType rotType = paf::image::ImageRotateType_None;
	paf::image::ImageFlipType flipType = paf::image::ImageFlipType_None;
	float aspect = 1.0f;

	if (m_fields[PHOTO_F_ORIENTATION_TYPE].valid) {
		switch (m_fields[PHOTO_F_ORIENTATION_TYPE].i32) {
		case 2:
			flipType = paf::image::ImageFlipType_LeftRight;
			aspect = (float)origExt.w / (float)origExt.h;
			*outAspect = aspect;
			break;
		case 3:
			rotType = paf::image::ImageRotateType_Degree180;
			aspect = (float)origExt.w / (float)origExt.h;
			*outAspect = aspect;
			break;
		case 4:
			rotType = paf::image::ImageRotateType_Degree180;
			flipType = paf::image::ImageFlipType_LeftRight;
			aspect = (float)origExt.w / (float)origExt.h;
			*outAspect = aspect;
			break;
		case 5:
			rotType = paf::image::ImageRotateType_Degree90;
			flipType = paf::image::ImageFlipType_LeftRight;
			aspect = (float)origExt.h / (float)origExt.w;
			*outAspect = aspect;
			break;
		case 6:
			rotType = paf::image::ImageRotateType_Degree90;
			aspect = (float)origExt.h / (float)origExt.w;
			*outAspect = aspect;
			break;
		case 7:
			rotType = paf::image::ImageRotateType_Degree270;
			flipType = paf::image::ImageFlipType_LeftRight;
			aspect = (float)origExt.h / (float)origExt.w;
			*outAspect = aspect;
			break;
		case 8:
			rotType = paf::image::ImageRotateType_Degree270;
			aspect = (float)origExt.h / (float)origExt.w;
			*outAspect = aspect;
			break;
		default:
			aspect = (float)origExt.w / (float)origExt.h;
			*outAspect = aspect;
			break;
		}
	} else {
		aspect = (float)origExt.w / (float)origExt.h;
		*outAspect = aspect;
	}

	if (aspect >= 2.5) {
		decExt.w = 256;
		decExt.h = 64;
		dstExt.w = 256;
		dstExt.h = 64;
	} else if (aspect <= 0.4) {
		decExt.w = 64;
		decExt.h = 256;
		dstExt.w = 64;
		dstExt.h = 256;
	}

	paf::common::SharedPtr<paf::image::Image> rgbaImg;
	paf::common::SharedPtr<paf::image::Image> resizedImg;

	if (mode == ImageMode_RGBA8888) {
		if (!img->SetDecExtent(decExt, paf::image::ImageResizeType_Lanczos3Filter))
			return SCE_PHOTO_ERROR_THUMB;
		resizedImg = img;
	} else {
		rgbaImg = img->ConvertMode(ImageMode_RGBA8888,
					   paf::image::ImageConvertModeType_Default);
		if (rgbaImg.get() == NULL)
			return SCE_PHOTO_ERROR_THUMB;
		resizedImg = rgbaImg->Resize(decExt,
					     paf::image::ImageResizeType_Lanczos3Filter);
		if (resizedImg.get() == NULL)
			return SCE_PHOTO_ERROR_THUMB;
	}

	paf::common::SharedPtr<paf::image::Image> rotImg;
	if (rotType != paf::image::ImageRotateType_None)
		rotImg = resizedImg->Rotate(rotType);
	else
		rotImg = resizedImg;
	if (rotImg.get() == NULL)
		return SCE_PHOTO_ERROR_THUMB;

	paf::common::SharedPtr<paf::image::Image> flipImg;
	if (flipType != paf::image::ImageFlipType_None)
		flipImg = rotImg->Flip(flipType);
	else
		flipImg = rotImg;
	if (flipImg.get() == NULL)
		return SCE_PHOTO_ERROR_THUMB;

	paf::common::SharedPtr<paf::image::Image> dxtImg =
		flipImg->ConvertMode(ImageMode_DXT1,
				     paf::image::ImageConvertModeType_LowQuality);
	if (dxtImg.get() == NULL)
		return SCE_PHOTO_ERROR_THUMB;

	paf::image::ImageBuffer buf = dxtImg->ToBuffer(true);
	if (buf.buff == NULL)
		return SCE_PHOTO_ERROR_THUMB;

	if (paf::image::Image::SaveAsDds(dstBuf, 0x2080, buf.buff,
					 dstExt.w, dstExt, ImageMode_DXT1, 0) == 0)
		return SCE_PHOTO_ERROR_THUMB;

	return ret;
}

int PhotoPromoter::WriteToDb(DbContext *dbCtx, const DbCallbacks *callbacks)
{
	SceInt64 contentId = 0;
	SceInt64 gpsId = 0;

	if (callbacks == NULL || callbacks->upsertRow == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	if (m_updateOnly == 1) {
		int err = 0;
		int colErr = 0;
		if (m_fields[PHOTO_F_APPLI_TITLE].valid) {
			BuildSortKeyField(paf::string(m_fields[PHOTO_F_APPLI_TITLE].strPtr),
					  PHOTO_F_APPLI_TITLE_FOR_SORT);
			EmitColumn(PHOTO_F_APPLI_TITLE_FOR_SORT, &colErr, false);
		} else {
			BuildSortKeyField(paf::string(""), PHOTO_F_APPLI_TITLE_FOR_SORT);
			EmitColumn(PHOTO_F_APPLI_TITLE_FOR_SORT, &colErr, false);
		}
		paf::string tbl("tbl_VPContent");
		err = callbacks->upsertRow(dbCtx, &tbl,
					   m_tables[PHOTO_TABLE_VPCONTENT].fields,
					   m_tables[PHOTO_TABLE_VPCONTENT].count,
					   &contentId);
		if (err != 0)
			err = SCE_PHOTO_ERROR_DB_WRITE;
		return err;
	}

	int err = 0;
	int colErr = 0;
	if (m_fields[PHOTO_F_STATUS].valid && m_fields[PHOTO_F_STATUS].i32 == 2) {
		void *thumbBuf = sce_paf_malloc(0x2080);
		if (thumbBuf != NULL) {
			float aspect = 1.0f;
			float ratio = (float)m_width / (float)m_height;
			if (ratio < 2.5 && ratio > 0.4 && !m_altThumbPath.empty())
				err = GenerateThumbFromTempFile(thumbBuf, &aspect);
			else
				err = GenerateThumbFromImage(m_filePath.c_str(), thumbBuf, &aspect);

			if (err != 0) {
				aspect = 1.0f;
			} else {
				SetBlobField(PHOTO_F_ICON_DATA, thumbBuf, 0x2080);
				EmitColumn(PHOTO_F_ICON_DATA, &colErr, false);
				m_fields[PHOTO_F_ICON_SIZE].SetInt32(0x2080);
				EmitColumn(PHOTO_F_ICON_SIZE, &colErr, false);
			}
			sce_paf_free(thumbBuf);

			m_fields[PHOTO_F_ICON_ASPECT_RATIO].SetFloat(aspect);
			EmitColumn(PHOTO_F_ICON_ASPECT_RATIO, &colErr, false);

			if (err == SCE_METAGEN_ERROR_NO_MEMORY) {
				m_fields[PHOTO_F_STATUS].SetInt32(7);
			} else if (err != 0) {
				int32_t imgErr = paf::image::Image::GetErrorType();
				switch (imgErr) {
				case (int32_t)0x80AF5001:
				case (int32_t)0x80AF5002:
				case (int32_t)0x80AF5003:
				case (int32_t)0x80AF5004:
				case (int32_t)0x80AF5005:
					m_fields[PHOTO_F_STATUS].SetInt32(1);
					break;
				default:
					m_fields[PHOTO_F_STATUS].SetInt32(7);
					break;
				}
			}
		} else {
			err = SCE_METAGEN_ERROR_NO_MEMORY;
			m_fields[PHOTO_F_STATUS].SetInt32(7);
		}
	}

	EmitColumn(PHOTO_F_STATUS, &colErr, false);

	if (m_fields[PHOTO_F_APPLI_TITLE].valid) {
		BuildSortKeyField(paf::string(m_fields[PHOTO_F_APPLI_TITLE].strPtr),
				  PHOTO_F_APPLI_TITLE_FOR_SORT);
		EmitColumn(PHOTO_F_APPLI_TITLE_FOR_SORT, &colErr, false);
	} else {
		BuildSortKeyField(paf::string(""), PHOTO_F_APPLI_TITLE_FOR_SORT);
		EmitColumn(PHOTO_F_APPLI_TITLE_FOR_SORT, &colErr, false);
	}

	paf::string tblContent("tbl_VPContent");
	err = callbacks->upsertRow(dbCtx, &tblContent,
				   m_tables[PHOTO_TABLE_VPCONTENT].fields,
				   m_tables[PHOTO_TABLE_VPCONTENT].count,
				   &contentId);
	if (err != 0)
		return SCE_PHOTO_ERROR_DB_WRITE;

	if (m_codecType == PHOTO_CODEC_JPEG &&
	    m_fields[PHOTO_F_LATITUDE].valid &&
	    m_fields[PHOTO_F_LONGITUDE].valid) {
		m_fields[PHOTO_F_GPS_CONTENT_ID].SetInt64(contentId);
		EmitColumn(PHOTO_F_GPS_CONTENT_ID, &err, true);
		paf::string tblGps("tbl_Gps");
		err = callbacks->upsertRow(dbCtx, &tblGps,
					   m_tables[PHOTO_TABLE_GPS].fields,
					   m_tables[PHOTO_TABLE_GPS].count,
					   &gpsId);
		if (err != 0)
			return SCE_PHOTO_ERROR_DB_WRITE;
	}

	if (err == 0) {
		m_fields[PHOTO_F_PHOTO_BASE_ID].SetInt64(contentId);
		EmitColumn(PHOTO_F_PHOTO_BASE_ID, &err, true);
		if (gpsId != 0) {
			m_fields[PHOTO_F_PHOTO_GPS_ID].SetInt64(gpsId);
			EmitColumn(PHOTO_F_PHOTO_GPS_ID, &err, false);
		}
		paf::string tblPhoto("tbl_Photo");
		SceInt64 photoRowId = 0;
		err = callbacks->upsertRow(dbCtx, &tblPhoto,
					   m_tables[PHOTO_TABLE_PHOTO].fields,
					   m_tables[PHOTO_TABLE_PHOTO].count,
					   &photoRowId);
		if (err != 0)
			return SCE_PHOTO_ERROR_DB_WRITE;

		if (err == 0) {
			m_fields[PHOTO_F_ICON_WIDTH].SetInt32(128);
			EmitColumn(PHOTO_F_ICON_WIDTH, &err, false);
			m_fields[PHOTO_F_ICON_HEIGHT].SetInt32(128);
			EmitColumn(PHOTO_F_ICON_HEIGHT, &err, false);
			m_fields[PHOTO_F_ICON_CONTENT_TABLE_TYPE].SetInt32(4);
			EmitColumn(PHOTO_F_ICON_CONTENT_TABLE_TYPE, &err, false);
			m_fields[PHOTO_F_ICON_DATA_TYPE].SetInt32(1);
			EmitColumn(PHOTO_F_ICON_DATA_TYPE, &err, false);
			m_fields[PHOTO_F_ICON_CODEC_TYPE].SetInt32(25);
			EmitColumn(PHOTO_F_ICON_CODEC_TYPE, &err, false);
			m_fields[PHOTO_F_ICON_CONTENT_ID].SetInt64(contentId);
			EmitColumn(PHOTO_F_ICON_CONTENT_ID, &err, true);

			paf::string tblIcon("tbl_Icon");
			SceInt64 iconRowId = 0;
			err = callbacks->upsertRow(dbCtx, &tblIcon,
						   m_tables[PHOTO_TABLE_ICON].fields,
						   m_tables[PHOTO_TABLE_ICON].count,
						   &iconRowId);
			if (err != 0)
				return SCE_PHOTO_ERROR_DB_WRITE;
		}
	}

	return err;
}

int PhotoPromoter::PopulateCommonFields(PromoterFileContext *fileCtx)
{
	PhotoPromoteOptions *opts = NULL;
	if (fileCtx == NULL || fileCtx->cancelCtx == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	PhotoUserData *userData = (PhotoUserData *)fileCtx->cancelCtx->userData;
	if (userData != NULL && userData->kind == 0) {
		opts = userData->options;
		if (opts != NULL)
			m_updateOnly = opts->updateOnly;
	}

	if (m_updateOnly == 1 && m_codecType != PHOTO_CODEC_JPEG)
		return SCE_METAGEN_ERROR_SKIPPED;

	paf::string title;
	if (opts != NULL && !opts->title.empty()) {
		title = opts->title;
	} else {
		paf::string pathStr(fileCtx->filePath);
		size_t slashPos = pathStr.rfind("/", paf::string::npos, sce_paf_strlen("/")) + 1;
		size_t dotPos = pathStr.rfind(".", paf::string::npos, sce_paf_strlen("."));
		title = pathStr.substr(slashPos, dotPos - slashPos);
	}

	if (!m_fields[PHOTO_F_TITLE].AllocBuffer(title.size() + 1))
		return SCE_METAGEN_ERROR_NO_MEMORY;
	sce_paf_strncpy((char *)m_fields[PHOTO_F_TITLE].allocBuf, title.c_str(), title.size());
	m_fields[PHOTO_F_TITLE].strPtr = (char *)m_fields[PHOTO_F_TITLE].allocBuf;
	m_fields[PHOTO_F_TITLE].strLen = title.size();
	m_fields[PHOTO_F_TITLE].useAltStr = false;
	m_fields[PHOTO_F_TITLE].valid = true;
	m_fields[PHOTO_F_TITLE].flag01 = false;
	m_fields[PHOTO_F_TITLE].type = PHOTO_FIELD_STRING;
	m_fields[PHOTO_F_TITLE].count = 1;

	int32_t genreVal;
	if (m_genreType == 1)
		genreVal = 1;
	else if (m_genreType == 2)
		genreVal = 2;
	else
		genreVal = 0;
	m_fields[PHOTO_F_GENRE_TYPE].SetInt32(genreVal);
	m_fields[PHOTO_F_DURATION].SetInt32(0);

	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(fileCtx->filePath, &st) != 0)
		return SCE_METAGEN_ERROR_NO_LOADER;

	char timeBuf[20];
	sce_paf_snprintf(timeBuf, sizeof(timeBuf), "%04d-%02d-%02dT%02d:%02d:%02d",
			 st.st_ctime.m_year, st.st_ctime.m_month, st.st_ctime.m_day,
			 st.st_ctime.m_hour, st.st_ctime.m_minute, st.st_ctime.m_second);
	if (!m_fields[PHOTO_F_CREATED_TIME].AllocBuffer(sce_paf_strlen(timeBuf) + 1))
		return SCE_METAGEN_ERROR_NO_MEMORY;
	sce_paf_strncpy((char *)m_fields[PHOTO_F_CREATED_TIME].allocBuf, timeBuf, sce_paf_strlen(timeBuf));
	m_fields[PHOTO_F_CREATED_TIME].strPtr = (char *)m_fields[PHOTO_F_CREATED_TIME].allocBuf;
	m_fields[PHOTO_F_CREATED_TIME].strLen = sce_paf_strlen(timeBuf);
	m_fields[PHOTO_F_CREATED_TIME].useAltStr = false;
	m_fields[PHOTO_F_CREATED_TIME].valid = true;
	m_fields[PHOTO_F_CREATED_TIME].flag01 = false;
	m_fields[PHOTO_F_CREATED_TIME].type = PHOTO_FIELD_STRING;
	m_fields[PHOTO_F_CREATED_TIME].count = 1;

	sce_paf_snprintf(timeBuf, sizeof(timeBuf), "%04d-%02d-%02dT%02d:%02d:%02d",
			 st.st_mtime.m_year, st.st_mtime.m_month, st.st_mtime.m_day,
			 st.st_mtime.m_hour, st.st_mtime.m_minute, st.st_mtime.m_second);
	if (!m_fields[PHOTO_F_LAST_UPDATED_TIME].AllocBuffer(sce_paf_strlen(timeBuf) + 1))
		return SCE_METAGEN_ERROR_NO_MEMORY;
	sce_paf_strncpy((char *)m_fields[PHOTO_F_LAST_UPDATED_TIME].allocBuf, timeBuf, sce_paf_strlen(timeBuf));
	m_fields[PHOTO_F_LAST_UPDATED_TIME].strPtr = (char *)m_fields[PHOTO_F_LAST_UPDATED_TIME].allocBuf;
	m_fields[PHOTO_F_LAST_UPDATED_TIME].strLen = sce_paf_strlen(timeBuf);
	m_fields[PHOTO_F_LAST_UPDATED_TIME].useAltStr = false;
	m_fields[PHOTO_F_LAST_UPDATED_TIME].valid = true;
	m_fields[PHOTO_F_LAST_UPDATED_TIME].flag01 = false;
	m_fields[PHOTO_F_LAST_UPDATED_TIME].type = PHOTO_FIELD_STRING;
	m_fields[PHOTO_F_LAST_UPDATED_TIME].count = 1;

	sce_paf_snprintf(timeBuf, sizeof(timeBuf), "%04d-%02d-%02dT%02d:%02d:%02d",
			 st.st_ctime.m_year, st.st_ctime.m_month, st.st_ctime.m_day,
			 st.st_ctime.m_hour, st.st_ctime.m_minute, st.st_ctime.m_second);
	if (!m_fields[PHOTO_F_IMPORTED_TIME].AllocBuffer(sce_paf_strlen(timeBuf) + 1))
		return SCE_METAGEN_ERROR_NO_MEMORY;
	sce_paf_strncpy((char *)m_fields[PHOTO_F_IMPORTED_TIME].allocBuf, timeBuf, sce_paf_strlen(timeBuf));
	m_fields[PHOTO_F_IMPORTED_TIME].strPtr = (char *)m_fields[PHOTO_F_IMPORTED_TIME].allocBuf;
	m_fields[PHOTO_F_IMPORTED_TIME].strLen = sce_paf_strlen(timeBuf);
	m_fields[PHOTO_F_IMPORTED_TIME].useAltStr = false;
	m_fields[PHOTO_F_IMPORTED_TIME].valid = true;
	m_fields[PHOTO_F_IMPORTED_TIME].flag01 = false;
	m_fields[PHOTO_F_IMPORTED_TIME].type = PHOTO_FIELD_STRING;
	m_fields[PHOTO_F_IMPORTED_TIME].count = 1;

	m_fields[PHOTO_F_SIZE].SetInt32((int32_t)st.st_size);
	m_fields[PHOTO_F_CONTENT_TYPE].SetInt32(4);
	m_fields[PHOTO_F_CONTAINER_TYPE].SetInt32(0);

	paf::string origPath(fileCtx->filePath);
	paf::string contentPath;
	size_t prefixLen = sce_paf_strlen("ux0:/picture/");
	if (origPath.substr(0, prefixLen) == paf::string("ux0:/picture/")) {
		paf::string rel = origPath.substr(prefixLen, paf::string::npos);
		if (!rel.empty() && rel[0] == '/')
			rel.erase(0, 1);
		contentPath = paf::string("photo0:/") + rel;
	} else {
		contentPath = fileCtx->filePath;
	}

	if (!m_fields[PHOTO_F_CONTENT_PATH].AllocBuffer(contentPath.size() + 1))
		return SCE_METAGEN_ERROR_NO_MEMORY;
	sce_paf_strncpy((char *)m_fields[PHOTO_F_CONTENT_PATH].allocBuf, contentPath.c_str(), contentPath.size());
	m_fields[PHOTO_F_CONTENT_PATH].strPtr = (char *)m_fields[PHOTO_F_CONTENT_PATH].allocBuf;
	m_fields[PHOTO_F_CONTENT_PATH].strLen = contentPath.size();
	m_fields[PHOTO_F_CONTENT_PATH].useAltStr = false;
	m_fields[PHOTO_F_CONTENT_PATH].valid = true;
	m_fields[PHOTO_F_CONTENT_PATH].flag01 = false;
	m_fields[PHOTO_F_CONTENT_PATH].type = PHOTO_FIELD_STRING;
	m_fields[PHOTO_F_CONTENT_PATH].count = 1;

	m_filePath = origPath;

	size_t extPos = contentPath.rfind(".", paf::string::npos, sce_paf_strlen(".")) + 1;
	if (!m_fields[PHOTO_F_CONTENT_PATH_EXT].AllocBuffer(
		    contentPath.substr(extPos, paf::string::npos).size() + 1))
		return SCE_METAGEN_ERROR_NO_MEMORY;
	sce_paf_strncpy((char *)m_fields[PHOTO_F_CONTENT_PATH_EXT].allocBuf,
			contentPath.substr(extPos, paf::string::npos).c_str(),
			contentPath.substr(extPos, paf::string::npos).size());
	m_fields[PHOTO_F_CONTENT_PATH_EXT].strLen = contentPath.substr(extPos, paf::string::npos).size();
	m_fields[PHOTO_F_CONTENT_PATH_EXT].strPtr = (char *)m_fields[PHOTO_F_CONTENT_PATH_EXT].allocBuf;
	m_fields[PHOTO_F_CONTENT_PATH_EXT].useAltStr = false;
	m_fields[PHOTO_F_CONTENT_PATH_EXT].valid = true;
	m_fields[PHOTO_F_CONTENT_PATH_EXT].flag01 = false;
	m_fields[PHOTO_F_CONTENT_PATH_EXT].type = PHOTO_FIELD_STRING;
	m_fields[PHOTO_F_CONTENT_PATH_EXT].count = 1;

	m_fields[PHOTO_F_STATUS].SetInt32(2);

	if (opts != NULL) {
		if (!opts->appliTitle.empty()) {
			paf::string appliTitle = opts->appliTitle;
			if (!m_fields[PHOTO_F_APPLI_TITLE].AllocBuffer(appliTitle.size() + 1))
				return SCE_METAGEN_ERROR_NO_MEMORY;
			sce_paf_strncpy((char *)m_fields[PHOTO_F_APPLI_TITLE].allocBuf,
					appliTitle.c_str(), appliTitle.size());
			m_fields[PHOTO_F_APPLI_TITLE].strPtr = (char *)m_fields[PHOTO_F_APPLI_TITLE].allocBuf;
			m_fields[PHOTO_F_APPLI_TITLE].strLen = appliTitle.size();
			m_fields[PHOTO_F_APPLI_TITLE].useAltStr = false;
			m_fields[PHOTO_F_APPLI_TITLE].valid = true;
			m_fields[PHOTO_F_APPLI_TITLE].flag01 = false;
			m_fields[PHOTO_F_APPLI_TITLE].type = PHOTO_FIELD_STRING;
			m_fields[PHOTO_F_APPLI_TITLE].count = 1;
		}
		if (!opts->appliDescription.empty()) {
			paf::string appliDesc = opts->appliDescription;
			if (!m_fields[PHOTO_F_APPLI_DESCRIPTION].AllocBuffer(appliDesc.size() + 1))
				return SCE_METAGEN_ERROR_NO_MEMORY;
			sce_paf_strncpy((char *)m_fields[PHOTO_F_APPLI_DESCRIPTION].allocBuf,
					appliDesc.c_str(), appliDesc.size());
			m_fields[PHOTO_F_APPLI_DESCRIPTION].strPtr = (char *)m_fields[PHOTO_F_APPLI_DESCRIPTION].allocBuf;
			m_fields[PHOTO_F_APPLI_DESCRIPTION].strLen = appliDesc.size();
			m_fields[PHOTO_F_APPLI_DESCRIPTION].useAltStr = false;
			m_fields[PHOTO_F_APPLI_DESCRIPTION].valid = true;
			m_fields[PHOTO_F_APPLI_DESCRIPTION].flag01 = false;
			m_fields[PHOTO_F_APPLI_DESCRIPTION].type = PHOTO_FIELD_STRING;
			m_fields[PHOTO_F_APPLI_DESCRIPTION].count = 1;
		}
	}

	m_fields[PHOTO_F_SUPPORTED_VERSION].SetInt32((m_codecType == PHOTO_CODEC_MPO) ? 1800 : 1000);
	m_fields[PHOTO_F_CODEC_TYPE].SetInt32(m_codecType);

	if (opts != NULL && !opts->altThumbPath.empty() &&
	    paf::LocalFile::IsFile(opts->altThumbPath.c_str())) {
		m_altThumbPath = opts->altThumbPath;
	}

	return 0;
}

int PhotoPromoter::Execute(DbContext *dbCtx, int (*const *checkCancel)(DbContext *),
			   const DbCallbacks *callbacks, PromoterFileContext *fileCtx)
{
	if (dbCtx != NULL)
		m_dbConn = *dbCtx->connPtr;

	if (checkCancel == NULL || *checkCancel == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;
	if (fileCtx == NULL || fileCtx->filePath == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	m_allocator = (paf::memory::HeapAllocator *)fileCtx->extraFlags;
	if ((*checkCancel)(dbCtx) != 0)
		return SCE_METAGEN_ERROR_CANCELED;

	paf::string pathStr(fileCtx->filePath);
	char pfx1[] = "ux0:/picture/";
	char pfx2[] = "ux0:picture/";
	char pfx3[] = "photo0:/";
	char pfx4[] = "photo0:";
	char dirCam[] = "CAMERA/";
	char dirShot[] = "SCREENSHOT/";

	size_t off = 0;
	if (pathStr.substr(0, sce_paf_strlen(pfx1)) == paf::string(pfx1))
		off = sce_paf_strlen(pfx1);
	else if (pathStr.substr(0, sce_paf_strlen(pfx2)) == paf::string(pfx2))
		off = sce_paf_strlen(pfx2);
	else if (pathStr.substr(0, sce_paf_strlen(pfx3)) == paf::string(pfx3))
		off = sce_paf_strlen(pfx3);
	else if (pathStr.substr(0, sce_paf_strlen(pfx4)) == paf::string(pfx4))
		off = sce_paf_strlen(pfx4);

	if (off != 0) {
		if (pathStr[off] == '/')
			++off;
		if (pathStr.substr(off, sce_paf_strlen(dirCam)) == paf::string(dirCam))
			m_genreType = 1;
		else if (pathStr.substr(off, sce_paf_strlen(dirShot)) == paf::string(dirShot))
			m_genreType = 2;
	}

	int ret = PopulateCommonFields(fileCtx);
	if (ret != 0) {
		if (ret == SCE_METAGEN_ERROR_SKIPPED)
			return 0;
		return ret;
	}

	if ((*checkCancel)(dbCtx) != 0)
		return SCE_METAGEN_ERROR_CANCELED;

	if (m_reader != NULL) {
		delete m_reader;
		m_reader = NULL;
	}
	m_reader = new PhotoFileReader(fileCtx->filePath);
	int parseRet = ParseHeader();
	if (m_reader != NULL) {
		delete m_reader;
		m_reader = NULL;
	}

	if (parseRet != 0) {
		if (parseRet == SCE_PHOTO_ERROR_UNSUPPORTED) {
			m_fields[PHOTO_F_STATUS].SetInt32(7);
		} else {
			m_fields[PHOTO_F_STATUS].SetInt32(1);
			m_fields[PHOTO_F_CODEC_TYPE].SetInt32(0);
		}
	} else if (!ValidateDimensions()) {
		m_fields[PHOTO_F_STATUS].SetInt32(7);
	}

	if ((*checkCancel)(dbCtx) != 0)
		return SCE_METAGEN_ERROR_CANCELED;

	ret = FillTableFields();
	if (ret != 0)
		return ret;

	if ((*checkCancel)(dbCtx) != 0)
		return SCE_METAGEN_ERROR_CANCELED;

	return WriteToDb(dbCtx, callbacks);
}

#ifdef PHOTO_PROMOTER_EXTRA_SETTERS
int PhotoPromoter::SetIntField(int fieldId, int32_t val)
{
	m_fields[fieldId].SetInt32(val);
	return 0;
}

int PhotoPromoter::SetDoubleField(int fieldId, double val)
{
	m_fields[fieldId].SetDouble(val);
	return 0;
}
#endif

} /* namespace metagen */
