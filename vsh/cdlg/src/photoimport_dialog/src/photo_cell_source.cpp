/*
 * ScePhotoImportDialogPlugin: photo_cell_source.cpp
 * PhotoCellSource, PhotoCellSourceParam, PhotoQueryStageProvider, and
 * UTC-to-local DateTime conversion.
 */
#include "photo_cell_source.h"
#include <std/stdio.h>
#include <std/string.h>
#include <rtc/rtc.h>

extern "C" {
SceUInt32 SceLibKernel_9F793F84(void);
}

namespace photoimport {

namespace {

static const char kPhotoCellSourceTypeName[] = "photo_cell_source";

static const SceUInt32 kSdkVersion180 = 0x01800000u;

static const char *const kOrderByClauses[15] = {
	"",
	" ORDER BY created_time ASC",
	" ORDER BY created_time DESC",
	" ORDER BY imported_time ASC",
	" ORDER BY imported_time DESC",
	" ORDER BY appli_title_for_sort ASC",
	" ORDER BY appli_title_for_sort DESC",
	" ORDER BY title ASC",
	" ORDER BY title DESC",
	" ORDER BY title_for_sort ASC",
	" ORDER BY title_for_sort DESC",
	" ORDER BY created_time,imported_time ASC",
	" ORDER BY created_time,imported_time DESC",
	" ORDER BY created_local_time_month ASC",
	" ORDER BY created_local_time_month DESC"
};

static SceInt32 s_filterPhotoOnly = 0;
static SceInt32 s_tzOffsetMinutes = 0;

static paf::string FormatInt64(SceInt64 value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", value);
	return paf::string(buf);
}

} /* anonymous namespace */

PhotoCellSourceParam::PhotoCellSourceParam(SceInt32 queryType, SceInt32 sortOrder)
	: m_queryType(queryType),
	  m_sortOrder(sortOrder),
	  m_extraColumn(""),
	  m_groupBy(""),
	  m_listId(),
	  m_extraWhere(),
	  m_bindValues(),
	  m_limit(-1),
	  m_offset(-1)
{
}

PhotoQueryStageProvider::PhotoQueryStageProvider(const PhotoCellSourceParam &param)
	: m_param(param)
{
}

SceInt32 PhotoQueryStageProvider::BuildStageQuery(filelist::DBStageQueryParam &outParam)
{
	if (outParam.stageIndex == 0) {
		BuildSql(outParam);
		sce_paf_printf_dummy();
	}
	return 0;
}

void PhotoQueryStageProvider::SetFilterPhotoOnly(SceInt32 enabled)
{
	s_filterPhotoOnly = enabled;
}

SceInt32 PhotoQueryStageProvider::GetFilterPhotoOnly()
{
	return s_filterPhotoOnly;
}

void PhotoQueryStageProvider::SetTzOffsetMinutes(SceInt32 minutes)
{
	s_tzOffsetMinutes = minutes;
}

SceInt32 PhotoQueryStageProvider::GetTzOffsetMinutes()
{
	return s_tzOffsetMinutes;
}

paf::string PhotoQueryStageProvider::FormatTzOffsetMinutes()
{
	return FormatInt64((SceInt64)s_tzOffsetMinutes) + " minutes";
}

SceInt32 PhotoQueryStageProvider::BuildSql(filelist::DBStageQueryParam &outParam)
{
	paf::string extraCols;
	paf::string sql;

	if (!m_param.m_extraColumn.empty())
		extraCols.append("," + m_param.m_extraColumn + ",count(*)");

	switch (m_param.m_queryType) {
	case PHOTO_QUERY_ALL:
		sql.append(paf::string() + "SELECT mrid" + extraCols + " FROM tbl_vpcontent");
		if (s_filterPhotoOnly != 0) {
			if (SceLibKernel_9F793F84() < kSdkVersion180) {
				sql.append(" WHERE content_type='" + FormatInt64(4) +
					   "' AND supported_version < '1800'");
			} else {
				sql.append(" WHERE content_type='" + FormatInt64(4) + "'");
			}
		}
		break;

	case PHOTO_QUERY_CAMERA_ALL:
		sql.append(paf::string() + "SELECT mrid" + extraCols + " FROM tbl_vpcontent");
		if (s_filterPhotoOnly != 0) {
			sql.append(" WHERE (genre_type='" + FormatInt64(1) + "' OR genre_type='" +
				   FormatInt64(5) + "') AND content_type='" + FormatInt64(4) + "'");
		} else {
			sql.append(" WHERE (genre_type='" + FormatInt64(1) + "' OR genre_type='" +
				   FormatInt64(5) + "')");
		}
		break;

	case PHOTO_QUERY_SCREENSHOT_GROUPS:
		sql.append(paf::string() + "SELECT mrid" + extraCols + " FROM tbl_vpcontent");
		sql.append(" WHERE genre_type='" + FormatInt64(2) + "'");
		m_param.m_groupBy = "appli_title_for_sort";
		break;

	case PHOTO_QUERY_SCREENSHOT_ITEMS:
		sql.append(paf::string() + "SELECT mrid" + extraCols + " FROM tbl_vpcontent");
		sql.append(" WHERE genre_type='" + FormatInt64(2) + "'");
		break;

	case PHOTO_QUERY_ALBUMS:
		sql.append(paf::string() + "SELECT mrid" + extraCols + " FROM tbl_avcontentlist");
		sql.append(" WHERE type='" + FormatInt64(3) + "'");
		break;

	case PHOTO_QUERY_ALBUM_ITEMS:
		sql.append(paf::string() + "SELECT item_id FROM tbl_avcontentitem");
		sql.append(" WHERE list_id=" + m_param.m_listId + " AND item_type=" + FormatInt64(1));
		break;

	case PHOTO_QUERY_YEARS:
		sql.append(paf::string() + "SELECT mrid" + extraCols + " FROM tbl_vpcontent");
		sql.append(" WHERE content_type='" + FormatInt64(4) + "'");
		m_param.m_groupBy = "strftime('%Y',created_time,'" + FormatTzOffsetMinutes() + "')";
		break;

	case PHOTO_QUERY_YEAR_ITEMS:
		sql.append(paf::string() + "SELECT mrid" + extraCols + " FROM tbl_vpcontent");
		sql.append(" WHERE content_type='" + FormatInt64(4) + "'");
		break;

	case PHOTO_QUERY_MONTHS:
		sql.append(paf::string() + "SELECT mrid" + extraCols + " FROM tbl_vpcontent");
		if (s_filterPhotoOnly != 0)
			sql.append(" WHERE content_type='" + FormatInt64(4) + "'");
		m_param.m_groupBy = "created_local_time_month";
		break;

	case PHOTO_QUERY_MONTH_ITEMS:
		sql.append(paf::string() + "SELECT mrid" + extraCols + " FROM tbl_vpcontent");
		if (s_filterPhotoOnly != 0)
			sql.append(" WHERE content_type='" + FormatInt64(4) + "'");
		else
			sql.append(" WHERE ");
		break;

	case PHOTO_QUERY_CAMERA_ONLY:
		sql.append(paf::string() + "SELECT mrid" + extraCols + " FROM tbl_vpcontent");
		if (s_filterPhotoOnly != 0) {
			sql.append(" WHERE (genre_type='" + FormatInt64(1) + "') AND content_type='" +
				   FormatInt64(4) + "'");
		} else {
			sql.append(" WHERE (genre_type='" + FormatInt64(1) + "')");
		}
		break;

	default:
		sql = "";
		return 0;
	}

	if (!m_param.m_extraWhere.empty()) {
		sql.append(m_param.m_extraWhere);
		outParam.bindValues = m_param.m_bindValues;
	}

	if (!m_param.m_groupBy.empty())
		sql.append(" GROUP BY " + m_param.m_groupBy);

	const char *orderBy = "";
	if (m_param.m_sortOrder >= 0 && m_param.m_sortOrder < 15)
		orderBy = kOrderByClauses[m_param.m_sortOrder];
	sql.append(orderBy);

	if (m_param.m_limit >= 0)
		sql.append(" LIMIT " + FormatInt64(m_param.m_limit));

	if (m_param.m_offset >= 0)
		sql.append(" OFFSET " + FormatInt64(m_param.m_offset));

	outParam.sql = sql;
	return 0;
}

bool PhotoCellSource::IsInherit(const char *type) const
{
	if (type == kPhotoCellSourceTypeName)
		return true;
	return filelist::DBCellSource::IsInherit(type);
}

const char *PhotoCellSource::GetTypeName() const
{
	return kPhotoCellSourceTypeName;
}

const char *PhotoCellSource::TypeName()
{
	return kPhotoCellSourceTypeName;
}

PhotoCellSource::PhotoCellSource(paf::common::SharedPtr<filelist::DBVisualizerFactory> factory,
				 CountCallback countCallback,
				 UpdatedCallback updatedCallback,
				 void *callbackArg)
	: filelist::DBCellSource(factory, paf::string(""), paf::string(""), 1),
	  m_heap(NULL),
	  m_reserveSize(0)
{
	SetCountCallback(countCallback, callbackArg);
	SetUpdatedCallback(updatedCallback, callbackArg);
}

void PhotoCellSource::SetPhotoQuery(
	const paf::intrusive_ptr<filelist::DBConnectionHolder> &connHolder,
	const PhotoCellSourceParam &param)
{
	paf::common::SharedPtr<filelist::DBQueryStageProvider> provider(
		new PhotoQueryStageProvider(param));
	filelist::DBMultistageIteratorFactory32 *factory =
		new filelist::DBMultistageIteratorFactory32(
			connHolder, provider, m_heap, m_reserveSize);
	paf::intrusive_ptr<filelist::DBIteratorFactory> factoryPtr(factory);
	SetIteratorFactory(factoryPtr);
}

void ConvertToLocalDateTime(const paf::datetime::DateTime &utc, paf::datetime::DateTime &local)
{
	paf::rtc::DateTime rtcUtc;
	paf::rtc::DateTime rtcLocal;
	paf::rtc::Tick tickUtc = 0;
	paf::rtc::Tick tickLocal = 0;

	sce_paf_memset(&rtcUtc, 0, sizeof(rtcUtc));
	sce_paf_memset(&rtcLocal, 0, sizeof(rtcLocal));

	local = utc;
	rtcUtc.year = utc.m_year;
	rtcUtc.month = utc.m_month;
	rtcUtc.day = utc.m_day;
	rtcUtc.hour = utc.m_hour;
	rtcUtc.minute = utc.m_minute;
	rtcUtc.second = utc.m_second;
	rtcUtc.microsecond = utc.m_microsecond;

	if (paf::rtc::ConvertDateTimeToTick(&rtcUtc, &tickUtc) == 0 &&
	    paf::rtc::TickAddMinutes(&tickLocal, &tickUtc, (int64_t)s_tzOffsetMinutes) == 0 &&
	    paf::rtc::ConvertTickToDateTime(&tickLocal, &rtcLocal, NULL) == 0) {
		local.m_year = rtcLocal.year;
		local.m_month = rtcLocal.month;
		local.m_day = rtcLocal.day;
		local.m_hour = rtcLocal.hour;
		local.m_minute = rtcLocal.minute;
		local.m_second = rtcLocal.second;
		local.m_microsecond = rtcLocal.microsecond;
	}
}

} /* namespace photoimport */
