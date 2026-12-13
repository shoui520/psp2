/*
 * SceMsvPromoter: database query/sort-key helper and DDS thumbnail converter.
 */

#include "msv_promoter.h"
#include <std/stdio.h>
#include <std/string.h>

namespace metagen {

struct SelectColumn {
	paf::string name;
	uint32_t type;
};

/* 0x8100e188 */
int MsvDbHelper::GetTableKeyColumn(paf::string tableName, paf::string *outKeyCol)
{
	if (tableName == paf::string("tbl_VPContent")) {
		*outKeyCol = "mrid";
		return 0;
	}
	if (tableName == paf::string("tbl_Title")) {
		*outKeyCol = "id";
		return 0;
	}
	return SCE_MSV_ERROR_INVALID_PARAM;
}

/* 0x8100e2bc */
int MsvDbHelper::UpdateTableSortKey(const paf::string &tableName,
				    const paf::string &colName,
				    int64_t rowId,
				    const paf::string &srcText,
				    int langId)
{
	if (tableName.empty() || colName.empty())
		return SCE_MSV_ERROR_INVALID_PARAM;

	paf::string keyCol;
	paf::string sql;
	dbutil::SortKeyFunction sortFn(langId, paf::string("sortkey"));
	sortFn.SetAttribute(4, true);

	if (GetTableKeyColumn(tableName, &keyCol) != 0)
		return SCE_MSV_ERROR_FAILED;

	if (sortFn.Register(m_conn) != 0)
		return SCE_MSV_ERROR_FAILED;

	sql = paf::string() + " UPDATE " + tableName + " SET " + colName + " = "
	    + paf::string("sortkey") + "( ? ) " + " WHERE " + keyCol + " IS " + " ? ";

	dbutil::Value params[2];
	params[0].type = SQLITE_TEXT;
	params[0].data.text = srcText.c_str();
	params[0].size = (int)sce_paf_strlen(srcText.c_str());

	params[1].type = SQLITE_INTEGER;
	params[1].data.integer = rowId;

	if (m_conn->Execute(sql, 2, params, NULL, NULL, NULL) != 0)
		return SCE_MSV_ERROR_DB_ERROR;

	return 0;
}

/* 0x8100ec6e */
bool MsvDbHelper::HasMultipleDefaultIcons(int64_t contentId)
{
	paf::string sql = paf::string()
		+ " SELECT COUNT(content_id) FROM "
		+ " tbl_icon WHERE "
		+ " content_id = ? AND language_ext = ?";

	dbutil::RefPtr<dbutil::Statement> stmt;
	char defaultTag[8] = "DEFAULT";
	int64_t count = 0;
	bool result = true;

	if (m_conn->Prepare(sql, &stmt) != 0) {
		result = false;
	} else {
		dbutil::Value contentIdValue;
		contentIdValue.type = SQLITE_INTEGER;
		contentIdValue.data.integer = contentId;

		dbutil::Value languageExtValue;
		languageExtValue.type = SQLITE_TEXT;
		languageExtValue.data.text = defaultTag;
		languageExtValue.size = (int)sce_paf_strlen(defaultTag);

		if (stmt->Bind(1, &contentIdValue, true) == 0 &&
		    stmt->Bind(2, &languageExtValue, true) == 0 &&
		    stmt->Step(1) == 0) {
			dbutil::Value outVal;
			if (stmt->GetValue(0, &outVal) == 0) {
				if (outVal.type == SQLITE_INTEGER)
					count = outVal.data.integer;
				result = (count > 1);
			}
		}
	}

	return result;
}

/* 0x8100efde */
bool MsvDbHelper::CheckExistingContent(const paf::string &filePath,
				       uint8_t *outNeedDelete,
				       int64_t *outRowId,
				       uint32_t promoteMode)
{
	*outNeedDelete = 0;
	*outRowId = 0;

	paf::string sql;
	paf::LocalFileStat st;
	dbutil::RefPtr<dbutil::Statement> stmt;

	SelectColumn cols[3];
	cols[0].name = "size";
	cols[0].type = 1;
	cols[1].name = "last_updated_time";
	cols[1].type = 3;
	cols[2].name = "mrid";
	cols[2].type = 1;

	paf::string dbLastUpdated;
	paf::string strippedPath;
	paf::string colList;
	paf::string queryPath;
	int64_t dbSize = 0;
	int64_t dbMrid = 0;

	if (filePath.empty())
		return false;

	for (int i = 0; i < 3; ++i) {
		colList = colList + cols[i].name;
		if (i != 2)
			colList += ",";
	}

	sql = paf::string() + " SELECT " + colList + " FROM "
	    + " tbl_vpcontent WHERE " + " content_path = ? ";

	if (m_conn->Prepare(sql, &stmt) != 0)
		return false;

	const char *bindStr;
	if (promoteMode == 2) {
		size_t colonPos = filePath.find(":");
		strippedPath = filePath.substr(colonPos + 1, paf::string::npos);
		queryPath = paf::string() + "empr0:" + strippedPath;
		bindStr = queryPath.c_str();
	} else {
		bindStr = filePath.c_str();
	}

	dbutil::Value bindVal;
	bindVal.type = SQLITE_TEXT;
	bindVal.data.text = bindStr;
	bindVal.size = (int)sce_paf_strlen(bindStr);

	if (stmt->Bind(1, &bindVal, true) != 0)
		return false;

	uint32_t colCount = (uint32_t)stmt->m_columnCount;
	if (stmt->Step(1) != 0)
		return false;

	for (uint32_t i = 0; i < colCount; ++i) {
		dbutil::Value val;
		if (stmt->GetValue((int)i, &val) != 0)
			return false;
		if (sce_paf_strncmp(val.name, "size", sce_paf_strlen("size")) == 0 &&
		    val.type == SQLITE_INTEGER) {
			dbSize = val.data.integer;
		}
		if (sce_paf_strncmp(val.name, "mrid", sce_paf_strlen("mrid")) == 0 &&
		    val.type == SQLITE_INTEGER) {
			dbMrid = val.data.integer;
		}
		if (val.type == SQLITE_TEXT) {
			dbLastUpdated = paf::string() + val.data.text;
		}
	}

	paf::LocalFile::Getstat(filePath.c_str(), &st);
	if (promoteMode == 2) {
		paf::datetime::DateTime ct = st.st_ctime;
		paf::datetime::DateTime mt = st.st_mtime;
		paf::datetime::DateTime at = st.st_atime;
		paf::rtc::Tick cTick = paf::datetime::DateTime::ConvertDateTimeToRtcTick(ct);
		paf::rtc::Tick mTick = paf::datetime::DateTime::ConvertDateTimeToRtcTick(mt);
		paf::rtc::Tick aTick = paf::datetime::DateTime::ConvertDateTimeToRtcTick(at);
		paf::rtc::Tick cUtc, mUtc, aUtc;
		if (paf::rtc::ConvertLocalTimeToUtc(&cTick, &cUtc) != 0)
			return false;
		if (paf::rtc::ConvertLocalTimeToUtc(&mTick, &mUtc) != 0)
			return false;
		if (paf::rtc::ConvertLocalTimeToUtc(&aTick, &aUtc) != 0)
			return false;
		st.st_ctime = paf::datetime::DateTime::ConvertRtcTickToDateTime(&cUtc);
		st.st_mtime = paf::datetime::DateTime::ConvertRtcTickToDateTime(&mUtc);
		st.st_atime = paf::datetime::DateTime::ConvertRtcTickToDateTime(&aUtc);
	}

	char mtimeStr[24];
	sce_paf_snprintf(mtimeStr, sizeof(mtimeStr),
			 "%04d-%02d-%02d %02d:%02d:%02d",
			 st.st_mtime.m_year, st.st_mtime.m_month, st.st_mtime.m_day,
			 st.st_mtime.m_hour, st.st_mtime.m_minute, st.st_mtime.m_second);

	if (st.st_size != dbSize || sce_paf_strncmp(mtimeStr, dbLastUpdated.c_str(), sizeof(mtimeStr)) != 0) {
		*outNeedDelete = 1;
		*outRowId = dbMrid;
		return false;
	}

	if (HasMultipleDefaultIcons(dbMrid)) {
		*outNeedDelete = 1;
		*outRowId = dbMrid;
		return false;
	}

	return true;
}

/* 0x8100fd62 */
int MsvThumbnailConverter::ConvertImageToDds(paf::common::SharedPtr<paf::image::Image> image,
					     void *dstBuf, uint32_t dstSize,
					     uint32_t orientationType, float *outAspectRatio)
{
	(void)dstSize;
	ImageMode mode = image->GetMode();
	paf::image::ImageExtent origExt = image->GetOriginalExtent();
	paf::image::ImageExtent ddsExt(128, 128);
	paf::image::ImageExtent resizeExt(128, 128);

	paf::image::ImageRotateType rotType = paf::image::ImageRotateType_None;
	paf::image::ImageFlipType flipType = paf::image::ImageFlipType_None;
	int err = 0;

	if (image.get() == NULL)
		return 1;

	float aspect;
	switch (orientationType) {
	case 0:
		aspect = (float)origExt.w / (float)origExt.h;
		*outAspectRatio = aspect;
		break;
	case 2:
		resizeExt.w = 128;
		resizeExt.h = 128;
		flipType = paf::image::ImageFlipType_LeftRight;
		aspect = (float)origExt.w / (float)origExt.h;
		*outAspectRatio = aspect;
		break;
	case 3:
		resizeExt.w = 128;
		resizeExt.h = 128;
		rotType = paf::image::ImageRotateType_Degree180;
		aspect = (float)origExt.w / (float)origExt.h;
		*outAspectRatio = aspect;
		break;
	case 4:
		resizeExt.w = 128;
		resizeExt.h = 128;
		flipType = paf::image::ImageFlipType_LeftRight;
		rotType = paf::image::ImageRotateType_Degree180;
		aspect = (float)origExt.w / (float)origExt.h;
		*outAspectRatio = aspect;
		break;
	case 5:
		resizeExt.w = 128;
		resizeExt.h = 128;
		rotType = paf::image::ImageRotateType_Degree90;
		flipType = paf::image::ImageFlipType_LeftRight;
		aspect = (float)origExt.w / (float)origExt.w;
		*outAspectRatio = aspect;
		break;
	case 6:
		resizeExt.w = 128;
		resizeExt.h = 128;
		rotType = paf::image::ImageRotateType_Degree90;
		aspect = (float)origExt.h / (float)origExt.w;
		*outAspectRatio = aspect;
		break;
	case 7:
		resizeExt.w = 128;
		resizeExt.h = 128;
		flipType = paf::image::ImageFlipType_LeftRight;
		rotType = paf::image::ImageRotateType_Degree270;
		aspect = (float)origExt.h / (float)origExt.w;
		*outAspectRatio = aspect;
		break;
	case 8:
		resizeExt.w = 128;
		resizeExt.h = 128;
		rotType = paf::image::ImageRotateType_Degree270;
		aspect = (float)origExt.h / (float)origExt.w;
		*outAspectRatio = aspect;
		break;
	default:
		resizeExt.w = 128;
		resizeExt.h = 128;
		aspect = (float)origExt.w / (float)origExt.h;
		*outAspectRatio = aspect;
		break;
	}

	if (aspect >= 2.5) {
		resizeExt.w = 256;
		resizeExt.h = 64;
		ddsExt.w = 256;
		ddsExt.h = 64;
	} else if (aspect <= 0.4) {
		resizeExt.w = 64;
		resizeExt.h = 256;
		ddsExt.w = 64;
		ddsExt.h = 256;
	}

	paf::common::SharedPtr<paf::image::Image> rgbaImg;
	paf::common::SharedPtr<paf::image::Image> resizedImg;

	if (mode == ImageMode_RGBA8888) {
		if (!image->SetDecExtent(resizeExt, paf::image::ImageResizeType_Lanczos3Filter))
			return 1;
		resizedImg = image;
	} else {
		rgbaImg = image->ConvertMode(ImageMode_RGBA8888, paf::image::ImageConvertModeType_Default);
		if (rgbaImg.get() == NULL)
			return 1;
		resizedImg = rgbaImg->Resize(resizeExt, paf::image::ImageResizeType_Lanczos3Filter);
		if (resizedImg.get() == NULL)
			return 1;
	}

	paf::common::SharedPtr<paf::image::Image> rotImg;
	if (rotType != paf::image::ImageRotateType_None) {
		rotImg = resizedImg->Rotate(rotType);
	} else {
		rotImg = resizedImg;
	}
	if (rotImg.get() == NULL)
		return 1;

	paf::common::SharedPtr<paf::image::Image> flipImg;
	if (flipType != paf::image::ImageFlipType_None) {
		flipImg = rotImg->Flip(flipType);
	} else {
		flipImg = rotImg;
	}
	if (flipImg.get() == NULL)
		return 1;

	paf::common::SharedPtr<paf::image::Image> dxtImg =
		flipImg->ConvertMode(ImageMode_DXT1, paf::image::ImageConvertModeType_Default);
	if (dxtImg.get() == NULL)
		return 1;

	paf::image::ImageBuffer buf = dxtImg->ToBuffer(true);
	if (buf.buff == NULL)
		return 1;

	if (paf::image::Image::SaveAsDds(dstBuf, 8320, buf.buff, ddsExt.w,
					 ddsExt, ImageMode_DXT1, 0) == 0) {
		err = 1;
	}

	return err;
}

} /* namespace metagen */
