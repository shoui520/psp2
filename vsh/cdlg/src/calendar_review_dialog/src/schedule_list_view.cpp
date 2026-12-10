/*
 * ScheduleListView (0x810119a8..0x810122f4): multi-event schedule list subview
 * backed by paf::ui::FileList and ScheduleListVisualizer.
 */
#include "calendar_review_dialog_plugin.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

namespace {

static const char kEmptyName[] = "";
static const char kFileListScheduleListName[] = "file_list_schedule_list";

static const uint32_t kHashTemplateScheduleListView = 0xCFDD3F98u;
static const uint32_t kHashRootScheduleListView     = 0x13FB155Fu;
static const uint32_t kHashItemPlaneButton          = 0xD02A895Au;

static const int32_t kEventWidgetReady       = 0x00100008;
static const int32_t kEventButtonDecide      = 0x10000008;

static const paf::math::v4 kScheduleListItemSize(0.0f, 70.0f, 0.0f, 0.0f);

static inline paf::ui::FileList *FindFileListChild(paf::ui::Widget *parent, const char *name)
{
	paf::ui::Widget *w = parent->FindChild(paf::IDParam(name), 2);
	if (w != NULL && w->IsInherit(paf::ui::FileList::TypeName()))
		return static_cast<paf::ui::FileList *>(w);
	return NULL;
}

} /* anonymous namespace */

/* 0x810119a8 */
ScheduleListView::ScheduleListView(paf::Plugin *plugin)
	: CalendarViewBase(plugin)
{
}

/* 0x810119c0 / 0x810119dc */
ScheduleListView::~ScheduleListView()
{
}

/* 0x810119fc */
int ScheduleListView::Create(paf::ui::Widget *parent)
{
	return OpenTemplate(parent,
			    paf::IDParam(kEmptyName, kHashTemplateScheduleListView),
			    paf::IDParam(kEmptyName, kHashRootScheduleListView));
}

/* 0x81011ad8 */
int ScheduleListView::Destroy()
{
	return CloseTemplate();
}

/* 0x81011ae0 */
paf::intrusive_ptr<paf::ui::filelist::SegmentSource> ScheduleListView::CreateSegmentSource()
{
	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model == NULL)
		return paf::intrusive_ptr<paf::ui::filelist::SegmentSource>();

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());

	paf::ui::filelist::SegmentListAccessor::OptionParam opt;
	opt.m_layout_type = paf::ui::ListView::LAYOUT_TYPE_LIST;
	opt.m_header = NULL;
	opt.m_header_size = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	opt.m_header_floating = false;
	opt.m_header_disappearance = true;
	opt.m_column_num = 0;
	opt.m_min_size = paf::math::v2(0.0f, 0.0f);
	opt.m_joined = false;

	int count = model->GetScheduleCount();
	paf::common::SharedPtr<filelist::NullVisualizerFactory> factory(
		new ScheduleListVisualizerFactory(m_plugin, 0, &ScheduleListView::VisualizerBindCB,
						  this));
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cellSource(
		new filelist::NullCellSource(factory, count));

	segSource->InsertSegment(0, cellSource, opt);
	return paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSource.get());
}

/* 0x81011d00 */
paf::ui::FileList *ScheduleListView::CreateFileList(paf::ui::Widget *parent)
{
	if (parent == NULL)
		return NULL;

	paf::ui::FileList *fileList = FindFileListChild(parent, kFileListScheduleListName);
	if (fileList == NULL) {
		paf::ui::Widget *w = m_plugin->CreateWidget(
			parent, "file_list",
			paf::IDParam(kFileListScheduleListName),
			paf::IDParam(kEmptyName, 0));
		fileList = static_cast<paf::ui::FileList *>(w);
	}

	if (fileList != NULL) {
		fileList->Clear();
		fileList->Hide(0.0f, 0.0f);
		fileList->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
				   NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		fileList->m_clip_children = true;
		fileList->SetAlign(0, 0, 0, NULL);
		fileList->SetAdjust(1, 1, 1);

		paf::math::v2 axisPad(0.0f, 84.0f);
		fileList->ScePafWidget_5B94F2B4(axisPad, NULL);
		fileList->SetHorizontalScrollBar(NULL);
		fileList->SetScrollType(paf::ui::ListView::SCROLL_TYPE_VERTICAL);
		fileList->EnableOverScroll(false);
		fileList->SetCellSizeDefault(0, kScheduleListItemSize);
		fileList->AddEventListener(
			kEventWidgetReady,
			new paf::ui::EventCBListener(&ScheduleListView::FileListReadyCB, this),
			true);
	}

	return fileList;
}

/* 0x810120e8 */
int ScheduleListView::Update()
{
	paf::ui::FileList *fileList = CreateFileList(m_root);
	if (fileList != NULL) {
		paf::intrusive_ptr<paf::ui::filelist::SegmentSource> segSource =
			CreateSegmentSource();
		fileList->SetSegmentSource(segSource);
	}
	return 0;
}

/* 0x81012140 */
void ScheduleListView::OnVisualizerBind(ScheduleListVisualizer *visualizer)
{
	if (visualizer == NULL)
		return;

	visualizer->AddChildEventListener(
		paf::IDParam(kEmptyName, kHashItemPlaneButton),
		kEventButtonDecide,
		&ScheduleListView::ItemButtonDecideCB,
		this);

	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model != NULL) {
		ScheduleVisualizerPos pos = visualizer->GetPosition();
		const CalendarSchedule *sched = model->GetSchedule(pos.cell);
		if (sched != NULL)
			visualizer->BindSchedule(sched);
	}
}

/* 0x81012202 */
void ScheduleListView::VisualizerBindCB(ScheduleListVisualizer *visualizer, void *userdata)
{
	ScheduleListView *self = static_cast<ScheduleListView *>(userdata);
	self->OnVisualizerBind(visualizer);
}

/* 0x81012212 */
void ScheduleListView::ItemButtonDecideCB(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	if (self == NULL)
		return;

	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(self));
	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model != NULL && item != NULL) {
		model->SetSelectedScheduleIndex(item->GetCellIndex());
		ScheduleListView *view = static_cast<ScheduleListView *>(userdata);
		view->Notify(0, NULL);
	}
}

/* 0x81012240 */
void ScheduleListView::OnFileListReady(int32_t type, paf::ui::Handler *self)
{
	(void)type;
	if (self != NULL) {
		paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(self);
		widget->Show(0xff, new paf::Timer(300.0f), NULL, 0.0f);
	}
}

/* 0x810122e2 */
void ScheduleListView::FileListReadyCB(int32_t type, paf::ui::Handler *self,
				       paf::ui::Event *e, void *userdata)
{
	(void)e;
	ScheduleListView *view = static_cast<ScheduleListView *>(userdata);
	view->OnFileListReady(type, self);
}
