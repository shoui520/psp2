/*
 * ScePhotoImportDialogPlugin: PhotoListBase implementation (0x81007068..0x81007D8B).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <timer/timer.h>
#include "photo_list_base.h"

using namespace paf;

static const char kPhotoListBaseTypeName[] = "photo_list_base";

const math::v4 PhotoListBase::s_defaultSize(960.0f, 448.0f, 0.0f, 0.0f);
const math::v4 PhotoListBase::s_defaultPos(0.0f, 224.0f, 0.0f, 0.0f);
const math::v2 PhotoListBase::s_defaultAxisPadding(0.0f, 0.0f);
const math::v4 PhotoListBase::s_defaultVbarMargin(6.0f, 6.0f, 12.0f, 0.0f);
const math::v4 PhotoListBase::s_multiSelectVbarMargin(6.0f, 84.0f, 12.0f, 0.0f);

const char *PhotoListBase::TypeName()
{
	return kPhotoListBaseTypeName;
}

/* 0x81007068 */
bool PhotoListBase::IsInherit(const char *type) const
{
	return type == kPhotoListBaseTypeName;
}

/* 0x8100707C */
const char *PhotoListBase::GetTypeName() const
{
	return kPhotoListBaseTypeName;
}

/* 0x81007086 / 0x810071D2 */
PhotoListBase::PhotoListBase(Plugin *plugin)
	: EventDispatcher(),
	  m_plugin(plugin),
	  m_parentWidget(NULL),
	  m_selection(),
	  m_multiSelect(false),
	  m_fileList(NULL),
	  m_layout(),
	  m_emptyTemplateId(string("template_empty_info")),
	  m_heap(NULL),
	  m_thumbCache(NULL),
	  m_emptyInfoCallback(NULL),
	  m_emptyInfoCallbackArg(NULL),
	  m_jobSlots()
{
	m_layout.size = s_defaultSize;
	m_layout.pos = s_defaultPos;
	m_layout.axisPadding = s_defaultAxisPadding;
	m_layout.generateMargin = math::v2(0.0f, 0.0f);
	m_layout.vbarMargin = s_defaultVbarMargin;
	m_layout.color = math::v4(1.0f, 1.0f, 1.0f, 1.0f);

	m_jobSlots.Grow(1);
	m_jobSlots.SetRemovedFunction(JobRemovedCB, this);
}

/* 0x810071DA / 0x81007226 / 0x81007276 */
PhotoListBase::~PhotoListBase()
{
}

/* 0x810072C2 */
PhotoListLayoutParam &PhotoListBase::GetLayoutParam()
{
	return m_layout;
}

/* 0x810072C6 */
void PhotoListBase::SetLayoutParam(const PhotoListLayoutParam &param)
{
	m_layout = param;
}

/* 0x81007314 */
ui::FileList *PhotoListBase::CreateFileListWidget(ui::Widget *parent, const string &name)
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

/* 0x810074BE */
ui::FileList *PhotoListBase::Create(ui::Widget *parent)
{
	intrusive_ptr<ui::filelist::SegmentSource> segSource = CreateSegmentSource(parent);
	ui::FileList *fileList = CreateFileListWidget(parent, string("PHOTOFILELIST"));
	fileList->SetSegmentSource(segSource);

	void *heap = m_heap != NULL ? m_heap : static_cast<void *>(GetGlobalHeapAllocator());
	dbutil::Allocator<pair<const SceInt64, SceInt32> > alloc(
		static_cast<paf::memory::HeapAllocator *>(heap));
	m_selection = intrusive_ptr<filelist::BasicSelectionManager>(
		new filelist::BasicSelectionManager(alloc));

	m_fileList = fileList;
	m_parentWidget = parent;
	m_multiSelect = false;
	return fileList;
}

/* 0x810075BC */
void PhotoListBase::Destroy()
{
	m_fileList = NULL;
	m_selection = NULL;
	m_parentWidget = NULL;
	m_multiSelect = false;
	m_jobSlots.CancelAll();
}

/* 0x810075E6 */
void PhotoListBase::OnDestroy()
{
}

/* 0x810075E8 */
ui::FileList *PhotoListBase::GetFileList() const
{
	return m_fileList;
}

/* 0x810075EC */
void PhotoListBase::SetEmptyTemplateId(const IDParam &templateId)
{
	m_emptyTemplateId = templateId;
}

/* 0x81007602 */
void PhotoListBase::SetEmptyInfoCallback(EmptyInfoCallback callback, void *userdata)
{
	m_emptyInfoCallback = callback;
	m_emptyInfoCallbackArg = userdata;
}

/* 0x8100760C */
void PhotoListBase::SetHeap(void *heap)
{
	m_heap = heap;
}

void PhotoListBase::SetThumbCache(photoimport::PhotoThumbCache *cache)
{
	m_thumbCache = cache;
}

/* 0x81007614 */
bool PhotoListBase::IsMultiSelect() const
{
	return m_multiSelect;
}

/* 0x8100761A */
void PhotoListBase::BeginMultiSelect(ui::FileList *fileList)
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

/* 0x810077A0 */
void PhotoListBase::EndMultiSelect(ui::FileList *fileList)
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

/* 0x810078D6 */
void PhotoListBase::UpdateCheckBoxes(ui::FileList *fileList)
{
	(void)fileList;
}

/* 0x810078D8 */
intrusive_ptr<filelist::BasicSelectionManager> PhotoListBase::GetSelectionManager()
{
	return m_selection;
}

/* 0x8101E248 */
void PhotoListBase::OnSuspend()
{
}

/* 0x8101E24C */
void PhotoListBase::OnResume()
{
}

/* 0x81007D04 */
void PhotoListBase::OnJobRemoved(uint32_t slotIndex, common::SharedPtr<job::JobItem> job)
{
	(void)slotIndex;
	(void)job;
}

/* 0x810078E8 */
void PhotoListBase::ShowEmptyInfo()
{
	if (m_parentWidget == NULL)
		return;

	IDParam tmplId = m_emptyTemplateId;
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

/* 0x81007B30 */
void PhotoListBase::HideEmptyInfo()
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

/* 0x81007C54 */
void PhotoListBase::EmptyInfoHiddenCallback(paf::Timer *timer, ui::AnimListener *listener,
					    void *argA, void *userdata, void *argC)
{
	(void)timer;
	(void)argA;
	(void)userdata;
	(void)argC;
	if (listener != NULL && listener->m_widget != NULL)
		listener->m_widget->DestroyWidget();
}

/* 0x81007C60 */
void PhotoListBase::JobRemovedCB(uint32_t slotIndex, common::SharedPtr<job::JobItem> job,
				 void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoListBase *>(userdata)->OnJobRemoved(slotIndex, job);
}
