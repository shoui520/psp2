/*
 * SceVideoImportDialogPlugin: VideoListBase implementation (0x810088C0..0x810095F3).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <framework.h>
#include <timer/timer.h>
#include "video_list_base.h"

using namespace paf;

static const char kVideoListBaseTypeName[] = "video_list_base";

const math::v4 VideoListBase::s_defaultVbarMargin(6.0f, 6.0f, 12.0f, 0.0f);
const math::v4 VideoListBase::s_multiSelectVbarMargin(6.0f, 84.0f, 12.0f, 0.0f);
const math::v4 VideoListBase::s_defaultPos(0.0f, 224.0f, 0.0f, 0.0f);
const math::v2 VideoListBase::s_defaultAxisPadding(0.0f, 0.0f);
const math::v4 VideoListBase::s_defaultSize(960.0f, 448.0f, 0.0f, 0.0f);

const char *VideoListBase::TypeName()
{
	return kVideoListBaseTypeName;
}

/* 0x810088C0 */
bool VideoListBase::IsInherit(const char *type) const
{
	return type == kVideoListBaseTypeName;
}

/* 0x810088D4 */
const char *VideoListBase::GetTypeName() const
{
	return kVideoListBaseTypeName;
}

/* 0x810088DE / 0x81008A26 */
VideoListBase::VideoListBase(Plugin *plugin)
	: EventDispatcher(),
	  m_plugin(plugin),
	  m_parentWidget(NULL),
	  m_selection(),
	  m_multiSelect(false),
	  m_fileList(NULL),
	  m_layout(),
	  m_emptyTemplateId(string("template_empty_info")),
	  m_heap(NULL),
	  m_emptyInfoCallback(NULL),
	  m_emptyInfoCallbackArg(NULL),
	  m_jobSlots()
{
	m_layout.size = s_defaultSize;
	m_layout.pos = s_defaultPos;
	m_layout.axisPadding = s_defaultAxisPadding;
	m_layout.generateMargin = math::v2(0.0f, 0.0f);
	m_layout.vbarMargin = s_defaultVbarMargin;
	m_layout.color = math::v4(1.0f, 1.0f, 1.0f, 0.0f);

	m_jobSlots.Grow(1);
	m_jobSlots.SetRemovedFunction(JobRemovedCB, this);
}

/* 0x81008A2E / 0x81008A7A / 0x81008ACA */
VideoListBase::~VideoListBase()
{
}

/* 0x81008B16 */
VideoListLayoutParam &VideoListBase::GetLayoutParam()
{
	return m_layout;
}

/* 0x81008B1A */
void VideoListBase::SetLayoutParam(const VideoListLayoutParam &param)
{
	m_layout = param;
}

/* 0x81008B68 */
ui::FileList *VideoListBase::CreateFileListWidget(ui::Widget *parent, const string &name)
{
	IDParam widgetId(name);
	IDParam styleId((uint32_t)0);
	ui::FileList *list = static_cast<ui::FileList *>(
		m_plugin->CreateWidget(parent, "file_list", widgetId, styleId));
	if (list != NULL) {
		list->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		list->SetAlign(0, 2, 0, NULL);
		list->SetSize(m_layout.size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		list->SetPos(m_layout.pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		list->SetColor(m_layout.color, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		list->ScePafWidget_5B94F2B4(m_layout.axisPadding, NULL);
		list->SetGenerateMargin(m_layout.generateMargin);
		list->SetVerticalBarMargin(m_layout.vbarMargin);
		list->EnableAnchor(true);
		list->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
	return list;
}

/* 0x81008D12 */
ui::FileList *VideoListBase::Create(ui::Widget *parent)
{
	intrusive_ptr<ui::filelist::SegmentSource> segSource = CreateSegmentSource(parent);
	ui::FileList *fileList = CreateFileListWidget(parent, string("VIDEOFILELIST"));
	fileList->SetSegmentSource(segSource);

	void *heap = m_heap != NULL ? m_heap : static_cast<void *>(GetGlobalHeapAllocator());
	dbutil::Allocator<pair<const SceInt64, SceInt32> > alloc(
		static_cast<paf::memory::HeapAllocator *>(heap));
	m_selection = intrusive_ptr<filelist::BasicSelectionManager>(
		new filelist::BasicSelectionManager(alloc));

	m_fileList = fileList;
	m_parentWidget = parent;
	m_multiSelect = false;
	OnCreated();
	return fileList;
}

/* 0x81008E18 */
void VideoListBase::Destroy()
{
	m_fileList = NULL;
	m_selection = NULL;
	m_parentWidget = NULL;
	m_multiSelect = false;
	m_jobSlots.CancelAll();
}

/* 0x81008E42 */
void VideoListBase::OnDestroy()
{
}

/* 0x81008E44 */
void VideoListBase::SetEmptyTemplateId(const IDParam &templateId)
{
	m_emptyTemplateId = templateId;
}

/* 0x81008E5A */
void VideoListBase::SetEmptyInfoCallback(EmptyInfoCallback callback, void *userdata)
{
	m_emptyInfoCallback = callback;
	m_emptyInfoCallbackArg = userdata;
}

/* 0x81008E64 */
void VideoListBase::SetHeap(void *heap)
{
	m_heap = heap;
}

/* 0x81008E6A */
bool VideoListBase::IsMultiSelect() const
{
	return m_multiSelect;
}

/* 0x81008E70 */
void VideoListBase::BeginMultiSelect(ui::FileList *fileList)
{
	intrusive_ptr<filelist::BasicSelectionManager> sel = m_selection;
	if (sel.get() != NULL && !sel->IsSelecting())
		sel->BeginSelect();

	math::v4 size = *fileList->GetSize(0);
	float newHeight = size.extract_y() - 64.0f;
	math::v4 targetSize(size.extract_x(), newHeight, size.extract_z(), size.extract_w());

	if (fileList->m_view_box_size.extract_y() > size.extract_y()) {
		paf::Timer *timer = new paf::Timer(200.0f, 0, false, -1, NULL);
		fileList->SetSize(targetSize, timer, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	} else {
		fileList->SetSnapTime(0.0f);
		fileList->SetSize(targetSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		fileList->SetSnapTime(-1.0f);
	}

	fileList->SetVerticalBarMargin(s_defaultVbarMargin);
	UpdateCheckBoxes(fileList);
	m_multiSelect = true;
}

/* 0x81008FF6 */
void VideoListBase::EndMultiSelect(ui::FileList *fileList)
{
	intrusive_ptr<filelist::BasicSelectionManager> sel = m_selection;
	if (sel.get() != NULL && sel->IsSelecting())
		sel->EndSelect();

	fileList->SetVerticalBarMargin(m_layout.vbarMargin);

	if (fileList->m_view_box_size.extract_y() > m_layout.size.extract_y()) {
		paf::Timer *timer = new paf::Timer(200.0f, 0, false, -1, NULL);
		fileList->SetSize(m_layout.size, timer, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		UpdateCheckBoxes(fileList);
	} else {
		fileList->SetSnapTime(0.0f);
		fileList->SetSize(m_layout.size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		fileList->SetSnapTime(-1.0f);
		UpdateCheckBoxes(fileList);
	}
	m_multiSelect = false;
}

/* 0x8100912C */
void VideoListBase::UpdateCheckBoxes(ui::FileList *fileList)
{
	(void)fileList;
}

/* 0x8100912E */
intrusive_ptr<filelist::BasicSelectionManager> VideoListBase::GetSelectionManager()
{
	return m_selection;
}

/* 0x810279EC */
void VideoListBase::OnSuspend()
{
}

/* 0x810279F0 */
void VideoListBase::OnResume()
{
}

/* 0x8100956E */
void VideoListBase::OnJobRemoved(uint32_t slotIndex, common::SharedPtr<job::JobItem> job)
{
	(void)slotIndex;
	(void)job;
}

/* 0x81027A08 */
void VideoListBase::OnCreated()
{
}

/* 0x8100913E */
void VideoListBase::ShowEmptyInfo()
{
	if (m_parentWidget == NULL)
		return;

	IDParam tmplId(m_emptyTemplateId);
	IDParam groupId(string("group_empty_info"));
	ui::Widget *existing = m_parentWidget->FindChild(groupId, 2);
	if (existing != NULL) {
		paf::Timer *timer = new paf::Timer(200.0f, 0, false, -1, NULL);
		existing->SetMetaAlpha(1.0f, timer, ui::Widget::ANIM_META_ALPHA, 1, 0.0f, NULL, NULL);
		return;
	}

	Plugin::TemplateOpenParam openParam;
	if (m_plugin->TemplateOpen(m_parentWidget, tmplId, openParam) == 0) {
		ui::Widget *group = m_parentWidget->FindChild(groupId, 2);
		if (group != NULL) {
			group->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			paf::Timer *timer = new paf::Timer(200.0f, 0, false, -1, NULL);
			group->SetMetaAlpha(1.0f, timer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			if (m_emptyInfoCallback != NULL)
				m_emptyInfoCallback(tmplId, group, m_emptyInfoCallbackArg);
		}
	}
}

/* 0x81009386 */
void VideoListBase::HideEmptyInfo()
{
	if (m_parentWidget == NULL)
		return;

	IDParam groupId(string("group_empty_info"));
	ui::Widget *group = m_parentWidget->FindChild(groupId, 2);
	if (group != NULL) {
		paf::Timer *timer = new paf::Timer(200.0f, 0, false, -1, NULL);
		group->SetMetaAlpha(0.0f, timer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
				    EmptyInfoHiddenCallback, NULL);
	}
}

/* 0x810094AA */
void VideoListBase::PlaySelectSE()
{
	Framework::Instance()->PlayCommonSE(1, 1.0f, 0);
}

/* 0x810094BE */
void VideoListBase::EmptyInfoHiddenCallback(paf::Timer *timer, ui::AnimListener *listener,
					    void *argA, void *userdata, void *argC)
{
	(void)timer;
	(void)argA;
	(void)userdata;
	(void)argC;
	if (listener != NULL && listener->m_widget != NULL)
		listener->m_widget->DestroyWidget();
}

/* 0x810094CA */
void VideoListBase::JobRemovedCB(uint32_t slotIndex, common::SharedPtr<job::JobItem> job,
				 void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoListBase *>(userdata)->OnJobRemoved(slotIndex, job);
}
