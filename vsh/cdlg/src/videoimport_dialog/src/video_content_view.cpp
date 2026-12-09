/*
 * SceVideoImportDialogPlugin: VideoContentInfoVisualizer, VideoContentInfoVisualizerFactory,
 * and VideoContentView implementation (0x81004DD0..0x81007847).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/string_util.h>
#include <graphics/surface/surface.h>
#include <widget/w_text.h>
#include <widget/w_list_item.h>
#ifndef DBUTIL_IMPORT_ADDREF
#define DBUTIL_IMPORT_ADDREF
#endif
#include "dbutil/connection.h"
#include "dbutil/rowid_result.h"
#include "dbutil/record.h"
#include "dbutil/value.h"
#include "filelist/db_manager.h"
#include "../../near_dialog/near_dialog_plugin.h"
#include "video_icon_list_visualizer.h"
#include "video_content_view.h"

using namespace paf;
using namespace filelist;
using namespace videoimport;

static const char kVideoContentInfoVisualizerTypeName[] = "video_content_info_visualizer";
static const char kVideoContentViewTypeName[] = "video_content_view";

static const int32_t kEventLayoutUpdated = 0x00100004;
static const uint32_t kParentalLockTexHash = 0x56B94555u;
static const uint32_t kDefaultVideoTexHash = 0xAF79F8D8u;

static const uint32_t kLabelParentalHash = 0x672AAF09u;
static const uint32_t kFormatParentalHash = 0x3C165504u;
static const uint32_t kLabelUpdatedHash = 0xBCD53A45u;
static const uint32_t kLabelDescriptionHash = 0x5409B2F6u;
static const uint32_t kLabelSizeHash = 0x29C686ECu;
static const uint32_t kLabelDurationHash = 0x5A9F5B89u;
static const uint32_t kLabelResolutionHash = 0x750DF758u;
static const uint32_t kLabelCopyrightHash = 0x61A83968u;

struct ContentInfoColumnDesc {
	SceInt32 index;
	char name[32];
	SceInt32 valueType;
};

static const ContentInfoColumnDesc kContentInfoColumns[9] = {
	{ 0, "title", SQLITE_TEXT },
	{ 1, "parental_level", SQLITE_INTEGER },
	{ 2, "last_updated_time", SQLITE_TEXT },
	{ 3, "description", SQLITE_TEXT },
	{ 4, "size", SQLITE_INTEGER },
	{ 5, "duration", SQLITE_INTEGER },
	{ 6, "width", SQLITE_INTEGER },
	{ 7, "height", SQLITE_INTEGER },
	{ 8, "copyright", SQLITE_TEXT }
};

struct RevealTimerContext {
	SceUInt32 timerId;
	VideoContentInfoVisualizer *visualizer;
};

SceInt32 VideoContentInfoVisualizer::s_parentalLevel = 0;
const math::v4 VideoContentView::s_defaultRowSize(80.0f, 80.0f, 80.0f, 80.0f);

/* ===== VideoContentInfoVisualizer ===== */

__attribute__((noinline))
__attribute__((noinline))
const char *VideoContentInfoVisualizer::TypeName()
{
	return kVideoContentInfoVisualizerTypeName;
}

/* 0x81004DD0 */
bool VideoContentInfoVisualizer::IsInherit(const char *type) const
{
	if (type == kVideoContentInfoVisualizerTypeName)
		return true;
	return VideoListVisualizer::IsInherit(type);
}

/* 0x81004DE8 / 0x81004DF2 */
const char *VideoContentInfoVisualizer::GetTypeName() const
{
	return kVideoContentInfoVisualizerTypeName;
}

/* 0x81004DFC */
VideoContentInfoVisualizer::VideoContentInfoVisualizer(
	ui::Widget *parent,
	Plugin *plugin,
	const IDParam &templateId,
	const IDParam &itemId,
	intrusive_ptr<DBRecordAccessor> accessor,
	SceInt32 infoType,
	SceInt32 queryType)
	: VideoListVisualizer(parent, plugin, templateId, itemId, accessor, queryType, 1),
	  m_infoType(infoType),
	  m_unusedId1(),
	  m_unusedId2(),
	  m_parentWidget(parent),
	  m_readyCb(NULL),
	  m_readyCbArg(NULL),
	  m_decodeHeap(NULL),
	  m_fileList(NULL),
	  m_timerSeq(0)
{
}

/* 0x81004F10 */
void VideoContentInfoVisualizer::RequestUpdateEx(
	const string &columns,
	const common::SharedPtr<DBSubQueryProvider> &subQuery)
{
	GetListItem()->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	VideoListVisualizer::RequestUpdateEx(columns, subQuery);
}

/* 0x81004F44 */
void VideoContentInfoVisualizer::ResizeAndReveal()
{
	ui::ListItem *item = GetListItem();
	ui::Widget *infoText = item->FindChild(IDParam(string("text_content_info")), 0);
	if (infoText == NULL)
		return;

	math::v4 textSize = *infoText->GetSize(0);
	SceInt32 segIdx = item->GetSegmentIndex();
	SceInt32 cellIdx = item->GetCellIndex();
	if (m_fileList != NULL) {
		math::v4 cellSize = m_fileList->GetCellSize(segIdx, cellIdx);
		if (cellSize.extract_y() < textSize.extract_y()) {
			math::v4 newSize(cellSize.extract_x(), textSize.extract_y() + 24.0f, 0.0f, 0.0f);
			m_fileList->SetCellSize(segIdx, cellIdx, newSize);
			item->SetSize(newSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		}
	}

	RevealTimerContext *ctx = new RevealTimerContext();
	ctx->timerId = m_timerSeq;
	ctx->visualizer = this;

	item->SetTimeoutEvent(m_timerSeq, 400.0f, RevealTimerCB, ctx);
	++m_timerSeq;
}

/* 0x81005154 */
void VideoContentInfoVisualizer::LayoutUpdatedCB(int32_t type, ui::Handler *handler,
						 ui::Event *event, void *userdata)
{
	(void)type;
	(void)handler;
	(void)event;
	if (userdata != NULL)
		static_cast<VideoContentInfoVisualizer *>(userdata)->ResizeAndReveal();
}

/* 0x81005164 */
void VideoContentInfoVisualizer::RevealTimerCB(int32_t type, ui::Handler *handler,
					       ui::Event *event, void *userdata)
{
	(void)type;
	(void)handler;
	(void)event;
	RevealTimerContext *ctx = static_cast<RevealTimerContext *>(userdata);
	if (ctx == NULL || ctx->visualizer == NULL)
		return;

	ui::ListItem *item = ctx->visualizer->GetListItem();
	item->KillTimeoutEvent(ctx->timerId);
	item->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	delete ctx;
}

/* 0x810051AA */
void VideoContentInfoVisualizer::UpdateText()
{
	ui::ListItem *item = GetListItem();
	ui::Widget *thumbWidget = item->FindChild(IDParam(string("image_thumbnail")), 0);
	if (thumbWidget != NULL && m_infoType == 0) {
		const char *rawIconPath = m_recordAccessor->GetString("icon_path", "");
		string iconPath(rawIconPath != NULL ? rawIconPath : "");

		char *pathBuf = static_cast<char *>(sce_paf_malloc(1024));
		if (pathBuf != NULL) {
			sce_paf_memset(pathBuf, 0, 1024);
			if (iconPath.size() < 1024) {
				sce_paf_strncpy(pathBuf, iconPath.c_str(), iconPath.size());
				ConvertVideoPathToMount(pathBuf, 1024);
				iconPath = pathBuf;
			}
			sce_paf_free(pathBuf);
		}

		(void)m_recordAccessor->GetInt64("icon_width", 0);
		(void)m_recordAccessor->GetInt64("icon_height", 0);
		SceInt32 iconSize = static_cast<SceInt32>(m_recordAccessor->GetInt64("icon_size", 0));
		SceInt32 iconOffset = static_cast<SceInt32>(m_recordAccessor->GetInt64("icon_offset", 0));
		SceInt32 parentalLvl = static_cast<SceInt32>(m_recordAccessor->GetInt64("parental_level", 0));

		if (s_parentalLevel != 0 && s_parentalLevel < parentalLvl) {
			intrusive_ptr<graph::Surface> lockTex =
				m_plugin->GetTexture(IDParam(kParentalLockTexHash));
			thumbWidget->SetTexture(lockTex, 0, 0);
		} else {
			graph::Surface::LoadOption loadOpt;
			loadOpt.decode_heap = m_decodeHeap;
			loadOpt.data_load_heap = m_decodeHeap;
			loadOpt.scale.w = 160;
			loadOpt.scale.h = 90;
			loadOpt.keep_aspect = true;
			loadOpt.resize_type = image::ImageResizeType_NearestNeighbor;
			loadOpt.read_size = static_cast<size_t>(iconSize);
			loadOpt.read_offset = static_cast<size_t>(iconOffset);
			loadOpt.direct_load = true;

			thumbWidget->Hide(0.0f, 0.0f);
			intrusive_ptr<graph::Surface> fallbackTex =
				m_plugin->GetTexture(IDParam(kDefaultVideoTexHash));
			SetImageFromPath(IDParam(string("image_thumbnail")), iconPath, NULL,
					 &loadOpt, 0, fallbackTex, NULL, 0);
			thumbWidget->Show(0xFFu, NULL, NULL, 0.0f);
		}

		thumbWidget->AddEventCallback(kEventLayoutUpdated, LayoutUpdatedCB, this);

		const char *titleUtf8 = m_recordAccessor->GetString("title", "-");
		string titleStr(titleUtf8 != NULL ? titleUtf8 : "-");
		wstring titleWide;
		common::Utf8ToUtf16(titleStr, &titleWide, 0);

		ui::Widget *infoWidget = item->FindChild(IDParam(string("text_content_info")), 0);
		if (infoWidget != NULL) {
			infoWidget->SetString(titleWide);
			static_cast<ui::Text *>(infoWidget)->SetLayoutAttribute(
				static_cast<graph::TextLayoutAttribute>(0xD), true);
			infoWidget->AddEventCallback(kEventLayoutUpdated, LayoutUpdatedCB, this);
		}
		return;
	}

	ui::Widget *titleWidget = item->FindChild(IDParam(string("text_content_info_title")), 0);
	if (titleWidget == NULL)
		return;

	wstring labelWide;
	wstring valueWide;
	bool valid = false;

	switch (m_infoType) {
	case 1: {
		const wchar_t *lbl = m_plugin->GetString(IDParam(kLabelParentalHash));
		labelWide.assign(lbl != NULL ? lbl : L"");
		SceInt64 lvl = m_recordAccessor->GetInt64("parental_level", 0);
		if (lvl > 0) {
			char numBuf[64];
			sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", lvl);
			string numStr(numBuf);
			wstring numWide;
			common::Utf8ToUtf16(numStr, &numWide, 0);
			const wchar_t *fmt = m_plugin->GetString(IDParam(kFormatParentalHash));
			valueWide = NearDialogFormat(fmt != NULL ? fmt : L"", numWide.c_str(),
						     NULL, NULL, NULL, NULL, NULL, NULL,
						     NULL, NULL, NULL, NULL);
			valid = true;
		}
		break;
	}
	case 2: {
		const wchar_t *lbl = m_plugin->GetString(IDParam(kLabelUpdatedHash));
		labelWide.assign(lbl != NULL ? lbl : L"");
		const char *dateUtf8 = m_recordAccessor->GetString("last_updated_time", "");
		string dateStr(dateUtf8 != NULL ? dateUtf8 : "");
		if (dateStr.size() != 0) {
			rtc::Tick tick = ParseSqlDateTime(dateStr.c_str(), NULL, 0);
			valueWide = FormatVideoDate(tick, rtc::DATE_HOUR_MINUTE_SECOND);
			valid = true;
		}
		break;
	}
	case 3: {
		const wchar_t *lbl = m_plugin->GetString(IDParam(kLabelDescriptionHash));
		labelWide.assign(lbl != NULL ? lbl : L"");
		const char *descUtf8 = m_recordAccessor->GetString("description", "");
		string descStr(descUtf8 != NULL ? descUtf8 : "");
		common::Utf8ToUtf16(descStr, &valueWide, 0);
		valid = true;
		break;
	}
	case 4: {
		const wchar_t *lbl = m_plugin->GetString(IDParam(kLabelSizeHash));
		labelWide.assign(lbl != NULL ? lbl : L"");
		SceUInt64 bytes = static_cast<SceUInt64>(m_recordAccessor->GetInt64("size", 0));
		FormatFileSize(valueWide, bytes);
		valid = true;
		break;
	}
	case 5: {
		const wchar_t *lbl = m_plugin->GetString(IDParam(kLabelDurationHash));
		labelWide.assign(lbl != NULL ? lbl : L"");
		SceInt32 totalSec = static_cast<SceInt32>(m_recordAccessor->GetInt64("duration", 0)) / 1000;
		SceInt32 totalMin = totalSec / 60;
		SceInt32 secs = totalSec % 60;
		char durBuf[64];
		if (totalSec >= 3600) {
			SceInt32 hours = totalMin / 60;
			SceInt32 mins = totalMin % 60;
			sce_paf_snprintf(durBuf, 12, "%d:%02d'%02d\"", hours, mins, secs);
		} else {
			sce_paf_snprintf(durBuf, 12, "%0d'%02d\"", totalMin, secs);
		}
		string durStr(durBuf);
		common::Utf8ToUtf16(durStr, &valueWide, 0);
		valid = true;
		break;
	}
	case 6: {
		const wchar_t *lbl = m_plugin->GetString(IDParam(kLabelResolutionHash));
		labelWide.assign(lbl != NULL ? lbl : L"");
		SceInt64 w = m_recordAccessor->GetInt64("width", 0);
		SceInt64 h = m_recordAccessor->GetInt64("height", 0);
		char wBuf[64];
		char hBuf[64];
		sce_paf_snprintf(wBuf, sizeof(wBuf), "%lld", w);
		sce_paf_snprintf(hBuf, sizeof(hBuf), "%lld", h);
		string resStr = string(wBuf) + string(" x ") + string(hBuf);
		common::Utf8ToUtf16(resStr, &valueWide, 0);
		valid = true;
		break;
	}
	case 7: {
		const wchar_t *lbl = m_plugin->GetString(IDParam(kLabelCopyrightHash));
		labelWide.assign(lbl != NULL ? lbl : L"");
		const char *copyUtf8 = m_recordAccessor->GetString("copyright", "");
		string copyStr(copyUtf8 != NULL ? copyUtf8 : "");
		common::Utf8ToUtf16(copyStr, &valueWide, 0);
		valid = true;
		break;
	}
	default:
		break;
	}

	if (valid) {
		ui::Widget *lblWidget = item->FindChild(IDParam(string("text_content_info_title")), 0);
		if (lblWidget != NULL) {
			lblWidget->SetString(labelWide);
			static_cast<ui::Text *>(lblWidget)->SetLayoutAttribute(
				static_cast<graph::TextLayoutAttribute>(0xD), true);
		}
		ui::Widget *valWidget = item->FindChild(IDParam(string("text_content_info")), 0);
		if (valWidget != NULL) {
			valWidget->SetString(valueWide);
			static_cast<ui::Text *>(valWidget)->SetLayoutAttribute(
				static_cast<graph::TextLayoutAttribute>(0xD), true);
			valWidget->AddEventCallback(kEventLayoutUpdated, LayoutUpdatedCB, this);
		}
	} else {
		ui::Widget *lblWidget = item->FindChild(IDParam(string("text_content_info_title")), 0);
		if (lblWidget != NULL && lblWidget->m_parent != NULL) {
			math::v4 zeroHeight(820.0f, 0.0f, 0.0f, 0.0f);
			lblWidget->m_parent->SetSize(zeroHeight, NULL, ui::Widget::ANIM_SIZE,
						     0, 0.0f, NULL, NULL);
		}
	}
}

/* ===== VideoContentInfoVisualizerFactory ===== */

/* 0x8100659C */
__attribute__((noinline))
VideoContentInfoVisualizerFactory::VideoContentInfoVisualizerFactory(
	const VideoListVisualizerFactoryParam &param,
	SceInt32 infoType,
	VideoContentInfoVisualizer::InfoReadyCallback readyCb,
	void *readyCbArg,
	memory::HeapAllocator *decodeHeap)
	: VideoListVisualizerFactory(param),
	  m_infoType(infoType),
	  m_readyCb(readyCb),
	  m_readyCbArg(readyCbArg),
	  m_decodeHeap(decodeHeap),
	  m_fileList(NULL)
{
}

/* 0x810065D4 */
intrusive_ptr<ui::filelist::Visualizer> VideoContentInfoVisualizerFactory::CreateVisualizer(
	ui::Widget *parent,
	intrusive_ptr<DBRecordAccessor> accessor)
{
	intrusive_ptr<VideoContentInfoVisualizer> vis(new VideoContentInfoVisualizer(
		parent, m_param.plugin, m_param.templateId, m_param.itemId,
		accessor, m_infoType, m_param.queryType));
	if (vis.get() != NULL) {
		vis->SetUpdatedCallback(m_param.updatedCb, m_param.updatedCbArg);
		vis->SetCountUpdatedCallback(m_param.countCb, m_param.countCbArg);
		vis->m_readyCb = m_readyCb;
		vis->m_readyCbArg = m_readyCbArg;
		vis->RequestUpdateEx(m_param.extraColumns,
				     common::SharedPtr<DBSubQueryProvider>());
		if (m_decodeHeap != NULL)
			vis->m_decodeHeap = m_decodeHeap;
		if (m_fileList != NULL)
			vis->m_fileList = m_fileList;
		(void)vis->GetListItem();
	}
	return intrusive_ptr<ui::filelist::Visualizer>(vis.get());
}

/* ===== VideoContentView ===== */

const char *VideoContentView::TypeName()
{
	return kVideoContentViewTypeName;
}

/* 0x810066DC */
bool VideoContentView::IsInherit(const char *type) const
{
	if (type == kVideoContentViewTypeName)
		return true;
	return VideoListView::IsInherit(type);
}

/* 0x810066F4 */
const char *VideoContentView::GetTypeName() const
{
	return kVideoContentViewTypeName;
}

/* 0x81006700 */
VideoContentView::VideoContentView(Plugin *plugin)
	: VideoListView(plugin),
	  m_pendingSegments(0),
	  m_totalCount(0),
	  m_targetMrid(0),
	  m_segmentCount(0)
{
}

/* 0x81006730 / 0x8100674C */
VideoContentView::~VideoContentView()
{
}

/* 0x8100676C */
bool VideoContentView::HasRowData(SceInt32 infoType, const VideoContentMetadata &meta) const
{
	switch (infoType) {
	case 0:
		return meta.title.size() != 0;
	case 1:
		return meta.parentalLevel != 0;
	case 2:
		return meta.lastUpdatedTime.size() != 0;
	case 3:
		return meta.description.size() != 0;
	case 4:
		return meta.size != 0;
	case 5:
		return meta.duration != 0;
	case 6:
		return meta.width != 0;
	case 7:
		return meta.copyright.size() != 0;
	default:
		return false;
	}
}

/* 0x810067FE */
SceInt32 VideoContentView::LoadContentMetadata(SceInt64 mrid, VideoContentMetadata &outMeta)
{
	ContentInfoColumnDesc cols[9];
	sce_paf_memcpy(cols, kContentInfoColumns, sizeof(cols));

	dbutil::Connection *conn = DBManager::GetConnection(0);
	char typeBuf[64];
	char mridBuf[64];
	sce_paf_snprintf(typeBuf, sizeof(typeBuf), "%lld", static_cast<SceInt64>(5));
	sce_paf_snprintf(mridBuf, sizeof(mridBuf), "%lld", mrid);

	string sql = string("SELECT tbl_vpcontent.mrid FROM tbl_vpcontent WHERE content_type='")
		   + string(typeBuf)
		   + string("' AND mrid=")
		   + string(mridBuf);

	dbutil::RowidResult res;
	SceInt32 ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0 && res.m_rowids.size() > 0) {
		SceInt64 rowid = res.GetRowid(0);
		for (SceInt32 i = 0; i < 9; ++i) {
			dbutil::RefPtr<dbutil::Record> rec;
			string strVal("");
			ret = res.OpenRecord(rowid, string("tbl_vpcontent.*"), &rec);
			dbutil::Value val;
			SceInt32 getRet = rec.m_ptr->GetValue(string(cols[i].name), &val);
			SceInt64 intVal = 0;
			if (getRet == 0 && val.type == cols[i].valueType) {
				if (cols[i].valueType == SQLITE_TEXT)
					strVal = (val.data.text != NULL) ? val.data.text : "";
				else if (cols[i].valueType == SQLITE_INTEGER)
					intVal = val.data.integer;
			}

			switch (cols[i].index) {
			case 0:
				outMeta.title = strVal;
				break;
			case 1:
				outMeta.parentalLevel = intVal;
				break;
			case 2:
				outMeta.lastUpdatedTime = strVal;
				break;
			case 3:
				outMeta.description = strVal;
				break;
			case 4:
				outMeta.size = intVal;
				break;
			case 5:
				outMeta.duration = intVal;
				break;
			case 6:
				outMeta.width = intVal;
				break;
			case 7:
				outMeta.height = intVal;
				break;
			case 8:
				outMeta.copyright = strVal;
				break;
			default:
				break;
			}
		}
	}
	return ret;
}

struct ContentRowSpec {
	SceInt32 infoType;
	IDParam templateId;
	IDParam itemId;
};

/* 0x81006CFE */
intrusive_ptr<ui::filelist::SegmentSource> VideoContentView::CreateSegmentSource(ui::Widget *parent)
{
	(void)parent;
	VideoCellSourceParam qparam;
	qparam.m_queryType = VIDEO_QUERY_SINGLE_VIDEO;
	qparam.m_sortOrder = 0;
	qparam.m_listId = m_targetMrid;
	qparam.m_limit = 1;
	qparam.m_titleIdFilters = NULL;

	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));

	ContentRowSpec rows[8] = {
		{ 0, IDParam(string("template_content_info_list_item_thumbnail")),
		  IDParam(string("list_item_content_info")) },
		{ 1, IDParam(string("template_content_info_list_item")),
		  IDParam(string("list_item_content_info")) },
		{ 2, IDParam(string("template_content_info_list_item")),
		  IDParam(string("list_item_content_info")) },
		{ 3, IDParam(string("template_content_info_list_item")),
		  IDParam(string("list_item_content_info")) },
		{ 4, IDParam(string("template_content_info_list_item")),
		  IDParam(string("list_item_content_info")) },
		{ 5, IDParam(string("template_content_info_list_item")),
		  IDParam(string("list_item_content_info")) },
		{ 6, IDParam(string("template_content_info_list_item")),
		  IDParam(string("list_item_content_info")) },
		{ 7, IDParam(string("template_content_info_list_item")),
		  IDParam(string("list_item_content_info")) }
	};

	intrusive_ptr<BasicSegmentSource> segSource(new BasicSegmentSource());

	VideoContentMetadata meta;
	LoadContentMetadata(m_targetMrid, meta);

	m_pendingSegments = 0;
	for (SceInt32 i = 0; i < 8; ++i) {
		if (!HasRowData(rows[i].infoType, meta))
			continue;

		VideoListVisualizerFactoryParam visParam(
			m_plugin, qparam.m_queryType, 999, string(""),
			VisualizerUpdatedCB, this, CountUpdatedCB, this);
		visParam.templateId = rows[i].templateId;
		visParam.itemId = rows[i].itemId;
		visParam.cellSize = s_defaultRowSize;
		visParam.extraColumns = string(
			"title,released_date,last_updated_time,size,duration,start_time,expire_time,"
			"icon_offset,icon_path,icon_protect,icon_size,icon_width,icon_height,"
			"parental_level,status,description,width,height,copyright");

		common::SharedPtr<DBVisualizerFactory> factory(new VideoContentInfoVisualizerFactory(
			visParam, rows[i].infoType, InfoReadyCB, this,
			static_cast<memory::HeapAllocator *>(m_heap)));
		intrusive_ptr<VideoCellSource> cellSource(new VideoCellSource(factory));

		ui::filelist::SegmentListAccessor::OptionParam opt;
		opt.m_layout_type = ui::ListView::LAYOUT_TYPE_LIST_VARIABLE;
		opt.m_header = NULL;
		opt.m_header_size = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
		opt.m_header_floating = false;
		opt.m_header_disappearance = true;
		opt.m_column_num = 0;
		opt.m_min_size = math::v2(0.0f, 0.0f);
		opt.m_joined = false;
		segSource->InsertSegment(m_pendingSegments,
					 intrusive_ptr<ui::filelist::CellSource>(cellSource.get()), opt);

		cellSource->SetCountCallback(CountChangedCB, this);
		cellSource->SetRefreshMode(3);
		cellSource->SetQuery(connHolder, qparam);
		++m_pendingSegments;
	}

	m_segmentCount = m_pendingSegments;
	return intrusive_ptr<ui::filelist::SegmentSource>(segSource.get());
}

/* 0x810076A2 */
void VideoContentView::OnCreated()
{
	intrusive_ptr<ui::filelist::SegmentSource> baseSrc = m_fileList->m_segment_source;
	BasicSegmentSource *segSrc = static_cast<BasicSegmentSource *>(baseSrc.get());
	for (SceInt32 i = 0; i < m_segmentCount; ++i) {
		if (segSrc == NULL)
			break;
		intrusive_ptr<ui::filelist::CellSource> cellSrc = segSrc->GetSegmentCellSource(i);
		if (cellSrc.get() != NULL) {
			VideoCellSource *videoSrc = static_cast<VideoCellSource *>(cellSrc.get());
			common::SharedPtr<DBVisualizerFactory> fac = videoSrc->GetVisualizerFactory();
			VideoContentInfoVisualizerFactory *infoFac =
				static_cast<VideoContentInfoVisualizerFactory *>(fac.get());
			infoFac->m_fileList = m_fileList;
		}
	}
}

/* 0x81007760 */
void VideoContentView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	(void)source;
	--m_pendingSegments;
	m_totalCount += count;
	if (m_pendingSegments <= 0) {
		if (m_fileList != NULL) {
			m_fileList->SetScrollType(ui::ListView::SCROLL_TYPE_VERTICAL);
			SceInt32 segNum = m_fileList->GetSegmentNum();
			for (SceInt32 i = 0; i < segNum; ++i)
				m_fileList->SetSegmentLayoutType(i, ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
		}

		VideoListEvent ev;
		ev.segmentIndex = -1;
		ev.cellIndex = -1;
		ev.visualizer = NULL;
		ev.count = m_totalCount;
		ev.flags = 0;
		NotifyListEvent(3, &ev);
	}
}

/* 0x810077E2 */
void VideoContentView::OnVisualizerUpdated(DBVisualizer *visualizer, void *userdata)
{
	VideoContentInfoVisualizer *infoVis = NULL;
	if (visualizer != NULL && visualizer->IsInherit(VideoContentInfoVisualizer::TypeName()))
		infoVis = static_cast<VideoContentInfoVisualizer *>(visualizer);
	infoVis->m_fileList = m_fileList;
	VideoListView::OnVisualizerUpdated(visualizer, userdata);
}

/* 0x8100781A */
void VideoContentView::OnCountUpdated(VideoListVisualizer *visualizer)
{
	if (visualizer != NULL)
		(void)visualizer->IsInherit(VideoContentInfoVisualizer::TypeName());
}

/* 0x81007830 */
void VideoContentView::InfoReadyCB(VideoContentInfoVisualizer *visualizer, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoContentView *>(userdata)->OnInfoReady(visualizer);
}

/* 0x81007844 */
void VideoContentView::OnInfoReady(VideoContentInfoVisualizer *visualizer)
{
	(void)visualizer;
}
