/*
 * SceVideoImportDialogPlugin: Full 19-column video content detail view
 * (video_content_view, 0x81006CFE), VideoContentInfoCellSource, locale
 * date/rental formatters, and parental-control verification.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <widget/w_file_list.h>
#include <widget/w_text.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/value.h>
#include "video_content_view.h"
#include "video_views.h"

using namespace paf;

static SceInt64 ReadDetailInt(const dbutil::Value &v)
{
	if (v.type == SQLITE_INTEGER)
		return v.data.integer;
	return 0;
}

static string ReadDetailText(const dbutil::Value &v)
{
	if (v.type == SQLITE_TEXT && v.data.text != NULL)
		return string(v.data.text);
	return string();
}

static wstring LoadDetailString(Plugin *plugin, const char *key, const char *fallback)
{
	if (plugin != NULL && key != NULL) {
		const wchar_t *res = plugin->GetString(IDParam(key));
		if (res != NULL && res[0] != 0)
			return wstring(res, sce_paf_wcslen(res));
	}
	wstring out;
	if (fallback != NULL)
		common::Utf8ToUtf16(string(fallback), &out, 8);
	return out;
}

static void UnixSecondsToYMDHMS(SceInt64 unixSeconds, SceInt32 &outYear,
				SceInt32 &outMonth, SceInt32 &outDay,
				SceInt32 &outHour, SceInt32 &outMin, SceInt32 &outSec)
{
	if (unixSeconds < 0)
		unixSeconds = 0;
	SceUInt32 sec32 = (SceUInt32)unixSeconds;
	SceUInt32 days = sec32 / 86400u;
	SceUInt32 rem = sec32 % 86400u;
	outHour = (SceInt32)(rem / 3600u);
	rem %= 3600u;
	outMin = (SceInt32)(rem / 60u);
	outSec = (SceInt32)(rem % 60u);

	SceInt32 year = 1970;
	while (true) {
		bool leap = ((year % 4) == 0 && ((year % 100) != 0 || (year % 400) == 0));
		SceUInt32 yearDays = leap ? 366u : 365u;
		if (days < yearDays)
			break;
		days -= yearDays;
		++year;
	}
	static const SceUInt8 kMonthDays[12] = {
		31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
	};
	bool isLeap = ((year % 4) == 0 && ((year % 100) != 0 || (year % 400) == 0));
	SceInt32 month = 1;
	for (SceInt32 m = 0; m < 12; ++m) {
		SceUInt32 md = kMonthDays[m] + ((m == 1 && isLeap) ? 1u : 0u);
		if (days < md) {
			month = m + 1;
			break;
		}
		days -= md;
	}
	outYear = year;
	outMonth = month;
	outDay = (SceInt32)(days + 1u);
}

SceInt32 VideoContentDetailLoader::LoadFullRecord(VideoDBManager *dbManager,
						  SceInt64 mrid,
						  VideoExtendedRecord &outRecord)
{
	outRecord = VideoExtendedRecord();
	if (dbManager == NULL || dbManager->GetConnection() == NULL || mrid <= 0)
		return -1;

	char idBuf[32];
	sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", (long long)mrid);
	string sql =
		"SELECT title,released_date,last_updated_time,size,duration,"
		"start_time,expire_time,icon_offset,icon_path,icon_protect,"
		"icon_size,icon_width,icon_height,parental_level,status,"
		"description,width,height,copyright,content_path,drm_string,appli_title_id "
		"FROM tbl_vpcontent WHERE mrid=";
	sql += idBuf;

	dbutil::RefPtr<dbutil::Statement> stmt;
	if (dbManager->GetConnection()->Prepare(sql.c_str(), &stmt) != 0 ||
	    stmt.m_ptr == NULL) {
		return -1;
	}
	if (stmt->Step(1) != SQLITE_ROW)
		return -1;

	outRecord.mrid = mrid;
	dbutil::Value val;
	if (stmt->GetValue(0, &val) == 0)
		outRecord.title = ReadDetailText(val);
	if (stmt->GetValue(1, &val) == 0)
		outRecord.releasedDate = ReadDetailInt(val);
	if (stmt->GetValue(2, &val) == 0)
		outRecord.lastUpdatedTime = ReadDetailInt(val);
	if (stmt->GetValue(3, &val) == 0)
		outRecord.fileSize = (SceUInt64)ReadDetailInt(val);
	if (stmt->GetValue(4, &val) == 0)
		outRecord.duration = (SceUInt32)ReadDetailInt(val);
	if (stmt->GetValue(5, &val) == 0)
		outRecord.startTime = ReadDetailInt(val);
	if (stmt->GetValue(6, &val) == 0)
		outRecord.expireTime = ReadDetailInt(val);
	if (stmt->GetValue(7, &val) == 0)
		outRecord.iconOffset = (SceInt32)ReadDetailInt(val);
	if (stmt->GetValue(8, &val) == 0)
		outRecord.iconPath = ReadDetailText(val);
	if (stmt->GetValue(9, &val) == 0)
		outRecord.iconProtect = (SceInt32)ReadDetailInt(val);
	if (stmt->GetValue(10, &val) == 0)
		outRecord.iconSize = (SceInt32)ReadDetailInt(val);
	if (stmt->GetValue(11, &val) == 0)
		outRecord.iconWidth = (SceInt32)ReadDetailInt(val);
	if (stmt->GetValue(12, &val) == 0)
		outRecord.iconHeight = (SceInt32)ReadDetailInt(val);
	if (stmt->GetValue(13, &val) == 0)
		outRecord.parentalLevel = (SceInt32)ReadDetailInt(val);
	if (stmt->GetValue(14, &val) == 0)
		outRecord.status = (SceInt32)ReadDetailInt(val);
	if (stmt->GetValue(15, &val) == 0)
		outRecord.description = ReadDetailText(val);
	if (stmt->GetValue(16, &val) == 0)
		outRecord.width = (SceUInt32)ReadDetailInt(val);
	if (stmt->GetValue(17, &val) == 0)
		outRecord.height = (SceUInt32)ReadDetailInt(val);
	if (stmt->GetValue(18, &val) == 0)
		outRecord.copyright = ReadDetailText(val);
	if (stmt->GetValue(19, &val) == 0)
		outRecord.contentPath = ReadDetailText(val);
	if (stmt->GetValue(20, &val) == 0)
		outRecord.drmString = ReadDetailText(val);
	if (stmt->GetValue(21, &val) == 0)
		outRecord.appliTitleId = ReadDetailText(val);
	return SCE_OK;
}

wstring VideoContentDetailLoader::FormatCalendarDate(SceInt64 unixSeconds,
						     bool yearMonthOnly,
						     bool monthFirst)
{
	SceInt32 y = 1970, mo = 1, d = 1, h = 0, mi = 0, s = 0;
	UnixSecondsToYMDHMS(unixSeconds, y, mo, d, h, mi, s);
	char buf[48];
	if (yearMonthOnly) {
		if (monthFirst)
			sce_paf_snprintf(buf, sizeof(buf), "%02d/%04d", (int)mo, (int)y);
		else
			sce_paf_snprintf(buf, sizeof(buf), "%04d/%02d", (int)y, (int)mo);
	} else {
		if (monthFirst) {
			sce_paf_snprintf(buf, sizeof(buf), "%02d/%02d/%04d",
					 (int)mo, (int)d, (int)y);
		} else {
			sce_paf_snprintf(buf, sizeof(buf), "%04d/%02d/%02d",
					 (int)y, (int)mo, (int)d);
		}
	}
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoContentDetailLoader::FormatDateTimeStamp(SceInt64 unixSeconds)
{
	SceInt32 y = 1970, mo = 1, d = 1, h = 0, mi = 0, s = 0;
	UnixSecondsToYMDHMS(unixSeconds, y, mo, d, h, mi, s);
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%04d/%02d/%02d %02d:%02d",
			 (int)y, (int)mo, (int)d, (int)h, (int)mi);
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoContentDetailLoader::FormatCompactDuration(SceUInt32 durationSec)
{
	SceUInt32 hours = durationSec / 3600u;
	SceUInt32 mins = (durationSec % 3600u) / 60u;
	SceUInt32 secs = durationSec % 60u;
	char buf[48];
	if (hours > 0) {
		sce_paf_snprintf(buf, sizeof(buf), "%d:%02d'%02d\"",
				 (int)hours, (int)mins, (int)secs);
	} else {
		sce_paf_snprintf(buf, sizeof(buf), "%0d'%02d\"",
				 (int)mins, (int)secs);
	}
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoContentDetailLoader::FormatRentalWindow(Plugin *plugin,
						     SceInt64 startTime,
						     SceInt64 expireTime,
						     SceInt64 currentTime,
						     bool &outIsExpired)
{
	(void)startTime;
	outIsExpired = false;
	if (expireTime <= 0)
		return LoadDetailString(plugin, "msg_no_time_limit", "No time limit");
	if (currentTime > 0 && expireTime <= currentTime) {
		outIsExpired = true;
		return LoadDetailString(plugin, "msg_expired", "Expired");
	}
	wstring prefix = LoadDetailString(plugin, "msg_expires", "Expires");
	prefix.append(L" ");
	prefix.append(FormatDateTimeStamp(expireTime));
	return prefix;
}

bool VideoContentDetailLoader::IsParentalRestricted(const VideoExtendedRecord &record,
						    SceInt32 systemParentalLevel)
{
	return (systemParentalLevel > 0 && record.parentalLevel > systemParentalLevel);
}

bool VideoContentDetailLoader::IsMgvProtected(const VideoExtendedRecord &record)
{
	if (record.iconProtect != 0)
		return true;
	size_t len = record.contentPath.size();
	if (len >= 4) {
		const char *ext = record.contentPath.c_str() + (len - 4);
		if (sce_paf_strcmp(ext, ".mgv") == 0 || sce_paf_strcmp(ext, ".MGV") == 0)
			return true;
	}
	return false;
}

SceInt32 VideoContentDetailLoader::BuildDisplayRows(
	Plugin *plugin, const VideoExtendedRecord &record,
	SceInt64 currentTimeSec, SceInt32 systemParentalLevel,
	vector<VideoInfoFieldRow> &outRows)
{
	outRows.clear();

	VideoInfoFieldRow thumbRow;
	thumbRow.fieldKind = 0;
	thumbRow.isThumbnailRow = true;
	thumbRow.isExpireWarning = false;
	outRows.push_back(thumbRow);

	VideoInfoFieldRow titleRow;
	titleRow.fieldKind = 1;
	titleRow.headerLabel = LoadDetailString(plugin, "title", "Title");
	common::Utf8ToUtf16(record.title, &titleRow.valueText, 8);
	titleRow.isThumbnailRow = false;
	titleRow.isExpireWarning = false;
	outRows.push_back(titleRow);

	if (record.releasedDate > 0) {
		VideoInfoFieldRow relRow;
		relRow.fieldKind = 2;
		relRow.headerLabel = LoadDetailString(plugin, "released_date", "Release Date");
		relRow.valueText = FormatCalendarDate(record.releasedDate, true, false);
		relRow.isThumbnailRow = false;
		relRow.isExpireWarning = false;
		outRows.push_back(relRow);
	}

	if (record.lastUpdatedTime > 0) {
		VideoInfoFieldRow updRow;
		updRow.fieldKind = 3;
		updRow.headerLabel = LoadDetailString(plugin, "last_updated_time", "Updated");
		updRow.valueText = FormatDateTimeStamp(record.lastUpdatedTime);
		updRow.isThumbnailRow = false;
		updRow.isExpireWarning = false;
		outRows.push_back(updRow);
	}

	VideoInfoFieldRow durRow;
	durRow.fieldKind = 4;
	durRow.headerLabel = LoadDetailString(plugin, "duration", "Duration");
	durRow.valueText = FormatCompactDuration(record.duration);
	durRow.isThumbnailRow = false;
	durRow.isExpireWarning = false;
	outRows.push_back(durRow);

	VideoInfoFieldRow sizeRow;
	sizeRow.fieldKind = 5;
	sizeRow.headerLabel = LoadDetailString(plugin, "size", "Size");
	sizeRow.valueText = VideoMetadataFormatter::FormatFileSize(record.fileSize);
	sizeRow.isThumbnailRow = false;
	sizeRow.isExpireWarning = false;
	outRows.push_back(sizeRow);

	if (record.width > 0 && record.height > 0) {
		VideoInfoFieldRow resRow;
		resRow.fieldKind = 6;
		resRow.headerLabel = LoadDetailString(plugin, "width", "Resolution");
		resRow.valueText = VideoMetadataFormatter::FormatResolution(
			record.width, record.height);
		resRow.isThumbnailRow = false;
		resRow.isExpireWarning = false;
		outRows.push_back(resRow);
	}

	if (record.expireTime > 0 || !record.drmString.empty()) {
		bool expired = false;
		VideoInfoFieldRow expRow;
		expRow.fieldKind = 7;
		expRow.headerLabel = LoadDetailString(plugin, "filelist_expire_time",
						      "Expiration");
		expRow.valueText = FormatRentalWindow(plugin, record.startTime,
						      record.expireTime,
						      currentTimeSec, expired);
		expRow.isThumbnailRow = false;
		expRow.isExpireWarning = expired;
		outRows.push_back(expRow);
	}

	if (record.parentalLevel > 0 || IsParentalRestricted(record, systemParentalLevel)) {
		VideoInfoFieldRow parRow;
		parRow.fieldKind = 8;
		parRow.headerLabel = LoadDetailString(plugin, "parental_level",
						      "Parental Control");
		parRow.valueText = VideoMetadataFormatter::FormatParentalLevel(
			record.parentalLevel);
		parRow.isThumbnailRow = false;
		parRow.isExpireWarning = IsParentalRestricted(record, systemParentalLevel);
		outRows.push_back(parRow);
	}

	if (!record.description.empty()) {
		VideoInfoFieldRow descRow;
		descRow.fieldKind = 9;
		descRow.headerLabel = LoadDetailString(plugin, "description", "Description");
		common::Utf8ToUtf16(record.description, &descRow.valueText, 8);
		descRow.isThumbnailRow = false;
		descRow.isExpireWarning = false;
		outRows.push_back(descRow);
	}

	if (!record.copyright.empty()) {
		VideoInfoFieldRow copyRow;
		copyRow.fieldKind = 10;
		copyRow.headerLabel = LoadDetailString(plugin, "copyright", "Copyright");
		common::Utf8ToUtf16(record.copyright, &copyRow.valueText, 8);
		copyRow.isThumbnailRow = false;
		copyRow.isExpireWarning = false;
		outRows.push_back(copyRow);
	}

	return SCE_OK;
}

VideoContentInfoCellSource::VideoContentInfoCellSource(Plugin *plugin,
						       VideoDBManager *dbManager,
						       common::JobSlots *thumbSlots)
	: BasicCellSource()
	, m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_record()
	, m_rows()
	, m_visualSize(960.0f, 84.0f, 0.0f, 0.0f)
{
}

VideoContentInfoCellSource::~VideoContentInfoCellSource()
{
}

bool VideoContentInfoCellSource::IsInherit(const char *typeName) const
{
	if (typeName != NULL && sce_paf_strcmp(typeName, TypeName()) == 0)
		return true;
	return BasicCellSource::IsInherit(typeName);
}

const char *VideoContentInfoCellSource::GetTypeName(void) const
{
	return TypeName();
}

SceInt32 VideoContentInfoCellSource::BindRecord(const VideoExtendedRecord &record,
						SceInt64 nowSec,
						SceInt32 parentalLevel)
{
	m_record = record;
	VideoContentDetailLoader::BuildDisplayRows(m_plugin, m_record, nowSec,
						   parentalLevel, m_rows);
	SetCellCount((SceUInt32)m_rows.size(), 0);
	return SCE_OK;
}

const VideoInfoFieldRow *VideoContentInfoCellSource::GetFieldRow(SceInt32 index) const
{
	if (index < 0 || (size_t)index >= m_rows.size())
		return NULL;
	return &m_rows[index];
}

void VideoContentInfoCellSource::Update(ui::filelist::CellListAccessor &accessor)
{
	BasicCellSource::Update(accessor);
}

int64_t VideoContentInfoCellSource::GetID(int32_t index)
{
	if (index >= 0 && (size_t)index < m_rows.size())
		return (int64_t)m_rows[index].fieldKind + 1;
	return BasicCellSource::GetID(index);
}

intrusive_ptr<ui::filelist::Visualizer> VideoContentInfoCellSource::GetVisualizer(
	ui::filelist::VisualizerBindParam &param)
{
	VideoContentInfoVisualizer *vis = new VideoContentInfoVisualizer(
		m_plugin, m_dbManager, m_thumbSlots);
	if (vis != NULL && param.m_parent != NULL) {
		const VideoInfoFieldRow *row = GetFieldRow(param.m_index);
		if (row != NULL) {
			if (row->isThumbnailRow) {
				VideoRecordInfo baseRec;
				baseRec.mrid = m_record.mrid;
				baseRec.title = m_record.title;
				baseRec.duration = m_record.duration;
				baseRec.fileSize = m_record.fileSize;
				baseRec.width = m_record.width;
				baseRec.height = m_record.height;
				vis->BuildInfoPanel(param.m_parent, baseRec);
			} else {
				vis->AppendInfoRow(param.m_parent, row->headerLabel,
						   row->valueText);
			}
		}
	}
	return intrusive_ptr<ui::filelist::Visualizer>(vis);
}

math::v4 VideoContentInfoCellSource::GetVisualSize()
{
	return m_visualSize;
}

VideoContentInfoView::VideoContentInfoView(Plugin *plugin, VideoDBManager *dbManager,
					   common::JobSlots *thumbSlots)
	: m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_thumbSlots(thumbSlots)
	, m_hostWidget(NULL)
	, m_thumbWidget(NULL)
	, m_segSource()
	, m_cellSource()
	, m_record()
	, m_loaded(false)
{
}

VideoContentInfoView::~VideoContentInfoView()
{
	CloseView();
}

SceInt32 VideoContentInfoView::OpenForMrid(ui::Widget *hostListWidget, SceInt64 mrid,
					   SceInt32 systemParentalLevel)
{
	CloseView();
	m_hostWidget = hostListWidget;
	if (m_dbManager == NULL || mrid <= 0)
		return -1;
	if (VideoContentDetailLoader::LoadFullRecord(m_dbManager, mrid, m_record) < 0)
		return -1;

	m_cellSource = intrusive_ptr<VideoContentInfoCellSource>(
		new VideoContentInfoCellSource(m_plugin, m_dbManager, m_thumbSlots));
	m_segSource = intrusive_ptr<BasicSegmentSource>(new BasicSegmentSource());

	if (m_cellSource.get() != NULL)
		m_cellSource->BindRecord(m_record, 0, systemParentalLevel);

	if (m_hostWidget != NULL && m_segSource.get() != NULL &&
	    m_cellSource.get() != NULL) {
		intrusive_ptr<ui::filelist::CellSource> cptr(m_cellSource.get());
		m_segSource->SetSegment(0, cptr);
		if (m_hostWidget->IsInherit(ui::FileList::TypeName())) {
			ui::FileList *fl = (ui::FileList *)m_hostWidget;
			intrusive_ptr<ui::filelist::SegmentSource> sptr(m_segSource.get());
			fl->SetSegmentSource(sptr);
		}
		m_thumbWidget = m_hostWidget->FindChild(IDParam("image_thumbnail"), 0);
	}

	if (m_thumbSlots != NULL && !m_record.iconPath.empty()) {
		bool isMgv = VideoContentDetailLoader::IsMgvProtected(m_record);
		CreateThumbnailJob *job = new CreateThumbnailJob(
			m_dbManager, m_record.mrid, m_record.iconPath,
			m_record.iconOffset, m_record.iconSize, isMgv,
			OnCoverThumbReady, this);
		if (job != NULL) {
			common::SharedPtr<job::JobItem> jobRef(job);
			m_thumbSlots->Enqueue(0, job::JobQueue::default_queue, jobRef);
		}
	}

	m_loaded = true;
	return SCE_OK;
}

void VideoContentInfoView::CloseView()
{
	m_segSource = intrusive_ptr<BasicSegmentSource>();
	m_cellSource = intrusive_ptr<VideoContentInfoCellSource>();
	m_hostWidget = NULL;
	m_thumbWidget = NULL;
	m_loaded = false;
}

void VideoContentInfoView::OnCoverThumbReady(SceInt64 mrid,
					     intrusive_ptr<graph::Surface> surface,
					     SceInt32 status, void *userData)
{
	(void)mrid;
	VideoContentInfoView *view = (VideoContentInfoView *)userData;
	if (view == NULL || view->m_thumbWidget == NULL)
		return;
	if (surface.get() != NULL) {
		view->m_thumbWidget->SetTexture(surface);
	} else if (view->m_plugin != NULL) {
		const char *fbKey = (status == 2)
			? "videoplayer_texture_video_item_broken"
			: "videoplayer_texture_video_item_unknown";
		intrusive_ptr<graph::Surface> fb = view->m_plugin->GetTexture(IDParam(fbKey));
		if (fb.get() != NULL)
			view->m_thumbWidget->SetTexture(fb);
	}
}
