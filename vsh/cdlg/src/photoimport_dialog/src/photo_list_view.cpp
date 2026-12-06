/*
 * ScePhotoImportDialogPlugin: PhotoListView (0x8100A7DC..0x8100B8A3) and subclasses
 * PhotoMonthView, PhotoPlaylistView, PhotoScreenshotView, PhotoTopView, PhotoYearView.
 */
#include <stddef.h>
#include <scetypes.h>
#include <widget/w_button.h>
#include <widget/w_list_item.h>
#include "filelist/db_manager.h"
#include "photo_icon_list_visualizer.h"
#include "photo_list_view.h"

using namespace paf;
using namespace filelist;
using namespace photoimport;

static const char kPhotoListViewTypeName[] = "photo_list_view";
static const char kPhotoMonthViewTypeName[] = "photo_month_view";
static const char kPhotoPlaylistViewTypeName[] = "photo_playlist_view";
static const char kPhotoScreenshotViewTypeName[] = "photo_screenshot_view";
static const char kPhotoTopViewTypeName[] = "photo_top_view";
static const char kPhotoYearViewTypeName[] = "photo_year_view";

static const int32_t kEventButtonDecide = 0x10000008;
static const int32_t kEventButtonLongPress = 0x10000007;

const math::v4 PhotoListView::s_cellSize(0.0f, 90.0f, 0.0f, 0.0f);
const math::v4 PhotoTopView::s_topCellSize(80.0f, 80.0f, 0.0f, 0.0f);

/* ===== PhotoListView ===== */

const char *PhotoListView::TypeName()
{
	return kPhotoListViewTypeName;
}

/* 0x8100A7DC */
bool PhotoListView::IsInherit(const char *type) const
{
	if (type == kPhotoListViewTypeName)
		return true;
	return PhotoListBase::IsInherit(type);
}

/* 0x8100A7F4 */
const char *PhotoListView::GetTypeName() const
{
	return kPhotoListViewTypeName;
}

/* 0x8100A800 */
__attribute__((noinline))
PhotoListView::PhotoListView(Plugin *plugin)
	: PhotoListBase(plugin),
	  m_queryParam(0, 0)
{
}

/* 0x8100A824 / 0x8100A92A / 0x8100A93A */
__attribute__((noinline))
PhotoListView::~PhotoListView()
{
}

/* 0x8100A942 */
void PhotoListView::NotifyListEvent(int32_t event, void *arg)
{
	Notify(event, arg);
}

/* 0x8100A94A */
void PhotoListView::SetQueryType(SceInt32 queryType, SceInt32 sortOrder)
{
	m_queryParam.m_queryType = queryType;
	m_queryParam.m_sortOrder = sortOrder;
}

/* 0x8100A954 */
void PhotoListView::FocusCell(SceInt32 segmentIndex, SceInt32 cellIndex)
{
	ui::FileList *fileList = GetFileList();
	if (fileList == NULL)
		return;

	fileList->SetFocus(segmentIndex, cellIndex, ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
	ui::ListItem *item = fileList->GetListItem(segmentIndex, cellIndex);
	if (item == NULL)
		return;

	IDParam btnId(string("filelist_widget_photo_list_button"));
	ui::Widget *btn = item->FindChild(btnId, 0);
	if (btn != NULL && btn->IsInherit(ui::Button::TypeName()))
		ScePafWidget_EC6175D6(btn, true);
}

/* 0x8100AB46 */
intrusive_ptr<ui::filelist::SegmentSource> PhotoListView::CreateSegmentSource(ui::Widget *parent)
{
	(void)parent;
	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));
	intrusive_ptr<BasicSegmentSource> segSource(new BasicSegmentSource());

	PhotoListVisualizerParam visParam(
		m_plugin, m_queryParam.m_queryType, string(""),
		VisualizerUpdatedCB, this, NULL, NULL);
	visParam.cellSize = s_cellSize;
	visParam.thumbCache = m_thumbCache;

	common::SharedPtr<DBVisualizerFactory> factory(new PhotoListVisualizerFactory(visParam));
	intrusive_ptr<PhotoCellSource> cellSource(
		new PhotoCellSource(factory, CountChangedCB, NULL, this));

	ui::filelist::SegmentListAccessor::OptionParam opt;
	opt.m_layout_type = ui::ListView::LAYOUT_TYPE_LIST;
	opt.m_header = NULL;
	opt.m_header_size = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	opt.m_header_floating = false;
	opt.m_header_disappearance = true;
	opt.m_column_num = 0;
	opt.m_min_size = math::v2(0.0f, 0.0f);
	opt.m_joined = false;
	segSource->InsertSegment(0, intrusive_ptr<ui::filelist::CellSource>(cellSource.get()), opt);

	PhotoCellSourceParam queryCopy = m_queryParam;
	cellSource->SetPhotoQuery(connHolder, queryCopy);

	return intrusive_ptr<ui::filelist::SegmentSource>(segSource.get());
}

/* 0x8100AFE8 */
void PhotoListView::UpdateCheckBoxes(ui::FileList *fileList)
{
	intrusive_ptr<BasicSelectionManager> sel = m_selection;
	bool selecting = (sel.get() != NULL && sel->IsSelecting());
	SceInt32 num = fileList->GetGeneratedNum();

	for (SceInt32 i = 0; i < num; ++i) {
		ui::listview::ListPos pos = fileList->GetGeneratedPos(i);
		ui::ListItem *item = fileList->GetListItem(pos.m_segment, pos.m_cell);
		intrusive_ptr<ui::filelist::Visualizer> baseVis = ui::filelist::GetVisualizer(item);
		DBVisualizer *vis = NULL;
		if (baseVis.get() != NULL && baseVis->IsInherit(DBVisualizer::TypeName()))
			vis = static_cast<DBVisualizer *>(baseVis.get());

		SceInt32 state = -1;
		intrusive_ptr<DBRecordAccessor> acc = (vis != NULL) ? vis->m_recordAccessor : intrusive_ptr<DBRecordAccessor>();
		if (acc.get() != NULL && selecting)
			state = sel->GetSelectState(acc->m_id);

		if (vis != NULL) {
			CheckBoxStateParam cbParam;
			vis->SetCheckBoxState(state, cbParam);
		}
	}
}

/* 0x8100B15C */
void PhotoListView::VisualizerUpdatedCB(DBVisualizer *visualizer, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListView *>(userdata)->OnVisualizerUpdated(visualizer);
}

/* 0x8100B170 */
void PhotoListView::ItemDecideCB(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListView *>(userdata)->OnItemDecide(type, handler, event);
}

/* 0x8100B18C */
void PhotoListView::ListVisualizerUpdatedCB(PhotoListVisualizer *visualizer, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListView *>(userdata)->OnListVisualizerUpdated(visualizer);
}

/* 0x8100B1A0 */
void PhotoListView::ItemLongPressCB(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListView *>(userdata)->OnItemLongPress(type, handler, event);
}

/* 0x8100B1BC */
void PhotoListView::CountChangedCB(DBCellSource *source, SceInt32 count, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListView *>(userdata)->OnCountChanged(source, count);
}

/* 0x8100B1D2 */
void PhotoListView::OnVisualizerUpdated(DBVisualizer *visualizer)
{
	PhotoListVisualizer *listVis = NULL;
	if (visualizer != NULL && visualizer->IsInherit(PhotoListVisualizer::TypeName()))
		listVis = static_cast<PhotoListVisualizer *>(visualizer);

	if (listVis != NULL)
		listVis->SetUpdateCallback(ListVisualizerUpdatedCB, this);

	IDParam btnId(string("filelist_widget_photo_list_button"));
	visualizer->AddChildEventCallback(btnId, kEventButtonDecide, ItemDecideCB, this);

	ui::ListItem *listItem = visualizer->GetListItem();
	if (listItem != NULL) {
		ui::Widget *btn = listItem->FindChild(btnId, 0);
		if (btn != NULL && btn->IsInherit(ui::Button::TypeName())) {
			ui::ButtonBase *btnBase = static_cast<ui::ButtonBase *>(btn);
			btnBase->m_enable_long_press = true;
			btnBase->m_long_press_flag = true;
			btnBase->m_long_press_msec = 5000;
			btnBase->SetGestureMask(btnBase->m_touch_gesture_mask | 4u, false);
		}
	}

	visualizer->AddChildEventCallback(btnId, kEventButtonLongPress, ItemLongPressCB, this);

	intrusive_ptr<BasicSelectionManager> sel = m_selection;
	if (sel.get() != NULL && sel->IsSelecting()) {
		intrusive_ptr<DBRecordAccessor> acc = visualizer->m_recordAccessor;
		if (acc.get() != NULL) {
			SceInt32 state = sel->GetSelectState(acc->m_id);
			CheckBoxStateParam cbParam;
			visualizer->SetCheckBoxState(state, cbParam);
		}
	}
}

/* 0x8100B5C4 */
void PhotoListView::OnItemDecide(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	intrusive_ptr<ui::filelist::Visualizer> baseVis = ui::filelist::GetVisualizer(item);
	PhotoListVisualizer *vis = NULL;
	if (baseVis.get() != NULL && baseVis->IsInherit(PhotoListVisualizer::TypeName()))
		vis = static_cast<PhotoListVisualizer *>(baseVis.get());

	intrusive_ptr<DBRecordAccessor> acc = (vis != NULL) ? vis->m_recordAccessor : intrusive_ptr<DBRecordAccessor>();
	ui::filelist::GetCellID(item);
	SceInt32 segIndex = item->GetSegmentIndex();
	SceInt32 cellIndex = item->GetCellIndex();

	intrusive_ptr<BasicSelectionManager> sel = m_selection;
	if (!IsMultiSelect()) {
		PhotoListEvent ev;
		ev.segmentIndex = segIndex;
		ev.cellIndex = cellIndex;
		ev.visualizer = vis;
		ev.count = 0;
		ev.flags = 0;
		Notify(0, &ev);
	} else if (sel.get() != NULL && sel->IsSelecting() && acc.get() != NULL) {
		SceInt32 newState = (sel->GetSelectState(acc->m_id) == 0) ? 1 : 0;
		CheckBoxStateParam cbParam;
		vis->SetCheckBoxState(newState, cbParam);
	}
}

/* 0x8100B75C */
void PhotoListView::OnListVisualizerUpdated(PhotoListVisualizer *visualizer)
{
	(void)visualizer;
}

/* 0x8100B75E */
void PhotoListView::OnItemLongPress(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	ui::filelist::GetCellID(item);
	item->GetSegmentIndex();
	item->GetCellIndex();
	Notify(2, NULL);
}

/* 0x8100B786 */
void PhotoListView::OnCheckChanged(PhotoListVisualizer *visualizer, bool checked)
{
	PhotoListVisualizer *vis = NULL;
	if (visualizer != NULL && visualizer->IsInherit(PhotoListVisualizer::TypeName()))
		vis = visualizer;

	intrusive_ptr<DBRecordAccessor> acc = (visualizer != NULL) ? visualizer->m_recordAccessor : intrusive_ptr<DBRecordAccessor>();
	if (acc.get() != NULL) {
		intrusive_ptr<BasicSelectionManager> sel = m_selection;
		if (sel.get() != NULL) {
			if (checked)
				sel->Select(acc->m_id);
			else
				sel->Deselect(acc->m_id);
		}
		PhotoListEvent ev;
		ev.segmentIndex = -1;
		ev.cellIndex = -1;
		ev.visualizer = vis;
		ev.count = 0;
		ev.flags = 0;
		Notify(1, &ev);
	}
}

/* 0x8100B836 */
void PhotoListView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	(void)source;
	if (count != 0)
		HideEmptyInfo();
	else
		ShowEmptyInfo();

	PhotoListEvent ev;
	ev.segmentIndex = -1;
	ev.cellIndex = -1;
	ev.visualizer = NULL;
	ev.count = count;
	ev.flags = 0;
	Notify(3, &ev);
}

/* ===== PhotoMonthView ===== */

const char *PhotoMonthView::TypeName()
{
	return kPhotoMonthViewTypeName;
}

/* 0x81007D8C */
bool PhotoMonthView::IsInherit(const char *type) const
{
	if (type == kPhotoMonthViewTypeName)
		return true;
	return PhotoListView::IsInherit(type);
}

/* 0x81007DA4 */
const char *PhotoMonthView::GetTypeName() const
{
	return kPhotoMonthViewTypeName;
}

/* 0x81007DB0 */
PhotoMonthView::PhotoMonthView(Plugin *plugin)
	: PhotoListView(plugin)
{
	SetQueryType(PHOTO_QUERY_MONTHS, PHOTO_SORT_CREATED_TIME_ASC);
}

/* 0x81007DD4 / 0x81007DF0 */
PhotoMonthView::~PhotoMonthView()
{
}

/* 0x81007E10 */
void PhotoMonthView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	if (count > 0)
		FocusCell(0, count - 1);
	PhotoListView::OnCountChanged(source, count);
}

/* ===== PhotoPlaylistView ===== */

const char *PhotoPlaylistView::TypeName()
{
	return kPhotoPlaylistViewTypeName;
}

/* 0x81008128 */
bool PhotoPlaylistView::IsInherit(const char *type) const
{
	if (type == kPhotoPlaylistViewTypeName)
		return true;
	return PhotoListView::IsInherit(type);
}

/* 0x81008140 */
const char *PhotoPlaylistView::GetTypeName() const
{
	return kPhotoPlaylistViewTypeName;
}

/* 0x8100814C */
PhotoPlaylistView::PhotoPlaylistView(Plugin *plugin)
	: PhotoListView(plugin)
{
	SetQueryType(PHOTO_QUERY_ALBUMS, PHOTO_SORT_TITLE_ASC);
}

/* 0x81008170 / 0x8100818C */
PhotoPlaylistView::~PhotoPlaylistView()
{
}

/* ===== PhotoScreenshotView ===== */

const char *PhotoScreenshotView::TypeName()
{
	return kPhotoScreenshotViewTypeName;
}

/* 0x810081AC */
bool PhotoScreenshotView::IsInherit(const char *type) const
{
	if (type == kPhotoScreenshotViewTypeName)
		return true;
	return PhotoListView::IsInherit(type);
}

/* 0x810081C4 */
const char *PhotoScreenshotView::GetTypeName() const
{
	return kPhotoScreenshotViewTypeName;
}

/* 0x810081D0 */
PhotoScreenshotView::PhotoScreenshotView(Plugin *plugin)
	: PhotoListView(plugin)
{
	SetQueryType(PHOTO_QUERY_SCREENSHOT_GROUPS, PHOTO_SORT_APPLI_TITLE_ASC);
}

/* 0x810081F4 / 0x81008210 */
PhotoScreenshotView::~PhotoScreenshotView()
{
}

/* ===== PhotoTopView ===== */

const char *PhotoTopView::TypeName()
{
	return kPhotoTopViewTypeName;
}

/* 0x81008230 */
bool PhotoTopView::IsInherit(const char *type) const
{
	if (type == kPhotoTopViewTypeName)
		return true;
	return PhotoListView::IsInherit(type);
}

/* 0x81008248 */
const char *PhotoTopView::GetTypeName() const
{
	return kPhotoTopViewTypeName;
}

/* 0x81008254 */
PhotoTopView::PhotoTopView(Plugin *plugin)
	: PhotoListView(plugin),
	  m_pendingSegments(0),
	  m_totalCount(0),
	  m_categoryMask(0)
{
}

/* 0x8100827C / 0x81008298 */
PhotoTopView::~PhotoTopView()
{
}

/* 0x810082B8 */
void PhotoTopView::EnableCategory(SceInt32 categoryIndex)
{
	m_categoryMask |= (1u << categoryIndex);
}

struct TopCategoryDesc {
	SceInt32 categoryBit;
	SceInt32 queryType;
	IDParam msgId;
	SceInt32 sortOrder;
	IDParam iconId;
};

/* 0x810082CC */
intrusive_ptr<ui::filelist::SegmentSource> PhotoTopView::CreateSegmentSource(ui::Widget *parent)
{
	(void)parent;
	intrusive_ptr<DBConnectionHolder> connHolder(
		new DBConnectionHolder(DBManager::GetConnection(0)));
	intrusive_ptr<BasicSegmentSource> segSource(new BasicSegmentSource());

	TopCategoryDesc categories[6] = {
		{ 0, PHOTO_QUERY_ALL, IDParam((uint32_t)0x30272B9Du), PHOTO_SORT_CREATED_TIME_DESC,
		  IDParam((uint32_t)0x28E537A8u) },
		{ 1, PHOTO_QUERY_ALL, IDParam(string("msg_by_year")), PHOTO_SORT_CREATED_TIME_DESC,
		  IDParam(string("filelist_texture_photo_default")) },
		{ 2, PHOTO_QUERY_ALL, IDParam((uint32_t)0x6D110058u), PHOTO_SORT_CREATED_TIME_DESC,
		  IDParam((uint32_t)0xBC199D73u) },
		{ 3, PHOTO_QUERY_CAMERA_ALL, IDParam((uint32_t)0x98955B30u), PHOTO_SORT_CREATED_TIME_DESC,
		  IDParam((uint32_t)0x6456611Eu) },
		{ 4, PHOTO_QUERY_SCREENSHOT_ITEMS, IDParam((uint32_t)0x7189B694u), PHOTO_SORT_CREATED_TIME_DESC,
		  IDParam((uint32_t)0x6FE4D2C4u) },
		{ 5, PHOTO_QUERY_ALBUMS, IDParam((uint32_t)0x63E80E43u), PHOTO_SORT_NONE,
		  IDParam((uint32_t)0x4521E095u) }
	};

	for (SceUInt32 i = 0; i < 6; ++i) {
		if (((1u << categories[i].categoryBit) & m_categoryMask) != 0) {
			IDParam iconId = categories[i].iconId;
			PhotoListVisualizerParam visParam(
				m_plugin, categories[i].queryType, string(""),
				VisualizerUpdatedCB, this, NULL, NULL);
			visParam.fallbackMsgId = categories[i].msgId;
			visParam.templateId = IDParam(string("filelist_template_photo_list_small"));
			visParam.cellSize = s_topCellSize;

			common::SharedPtr<DBVisualizerFactory> factory(
				new PhotoIconListVisualizerFactory(visParam, iconId));
			intrusive_ptr<PhotoCellSource> cellSource(
				new PhotoCellSource(factory, CountChangedCB, NULL, this));

			ui::filelist::SegmentListAccessor::OptionParam opt;
			opt.m_layout_type = ui::ListView::LAYOUT_TYPE_LIST;
			opt.m_header = NULL;
			opt.m_header_size = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
			opt.m_header_floating = false;
			opt.m_header_disappearance = true;
			opt.m_column_num = 0;
			opt.m_min_size = math::v2(0.0f, 0.0f);
			opt.m_joined = false;
			segSource->InsertSegment(i, intrusive_ptr<ui::filelist::CellSource>(cellSource.get()), opt);

			PhotoCellSourceParam qparam(categories[i].queryType, categories[i].sortOrder);
			qparam.m_limit = 1;
			qparam.m_offset = 0;
			cellSource->SetRefreshMode(3);
			cellSource->SetPhotoQuery(connHolder, qparam);
			++m_pendingSegments;
		} else {
			intrusive_ptr<ui::filelist::CellSource> emptySource(new ui::filelist::CellSource());
			ui::filelist::SegmentListAccessor::OptionParam opt;
			opt.m_layout_type = ui::ListView::LAYOUT_TYPE_LIST;
			opt.m_header = NULL;
			opt.m_header_size = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
			opt.m_header_floating = false;
			opt.m_header_disappearance = true;
			opt.m_column_num = 0;
			opt.m_min_size = math::v2(0.0f, 0.0f);
			opt.m_joined = false;
			segSource->InsertSegment(i, emptySource, opt);
		}
	}

	return intrusive_ptr<ui::filelist::SegmentSource>(segSource.get());
}

/* 0x81008B2E */
void PhotoTopView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	(void)source;
	--m_pendingSegments;
	m_totalCount += count;
	if (m_pendingSegments <= 0) {
		PhotoTopListEvent ev;
		ev.segmentIndex = -1;
		ev.cellIndex = -1;
		ev.visualizer = NULL;
		ev.count = m_totalCount;
		ev.flags = 0;
		ev.reserved = -1;
		NotifyListEvent(3, &ev);

		if (m_totalCount != 0)
			HideEmptyInfo();
		else
			ShowEmptyInfo();
	}
}

/* ===== PhotoYearView ===== */

const char *PhotoYearView::TypeName()
{
	return kPhotoYearViewTypeName;
}

/* 0x81008B9C */
bool PhotoYearView::IsInherit(const char *type) const
{
	if (type == kPhotoYearViewTypeName)
		return true;
	return PhotoListView::IsInherit(type);
}

/* 0x81008BB4 */
const char *PhotoYearView::GetTypeName() const
{
	return kPhotoYearViewTypeName;
}

/* 0x81008BC0 */
PhotoYearView::PhotoYearView(Plugin *plugin)
	: PhotoListView(plugin)
{
	SetQueryType(PHOTO_QUERY_YEARS, PHOTO_SORT_CREATED_TIME_ASC);
}

/* 0x81008BE4 / 0x81008C00 */
PhotoYearView::~PhotoYearView()
{
}

/* 0x81008C20 */
void PhotoYearView::OnCountChanged(DBCellSource *source, SceInt32 count)
{
	if (count > 0)
		FocusCell(0, count - 1);
	PhotoListView::OnCountChanged(source, count);
}
