/*
 * SceSaveDataDialogPlugin: Sony's file_list visualizer, segment source, cell source, and image job.
 */
#include <string.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/string.h>
#include <plugin.h>
#include <timer/timer.h>
#include <file/localfile.h>
#include <file/memfile.h>
#include <file/httpfile.h>
#include <graphics/surface/surface.h>
#include <widget/w_check_box.h>
#include <widget/core/event.h>
#include <widget/core/focus.h>
#include <widget/core/environment.h>
#include "filelist_view.h"

using namespace paf;

static const char kBasicVisualizerTypeName[] = "basic_visualizer";
static const char kNullCellSourceTypeName[] = "null_cell_source";
static const char kBasicSegmentSourceTypeName[] = "basic_segment_source";

static const IDParam kTemplateCommonShadow("filelist_template_common_shadow");
static const IDParam kWidgetCommonShadow("filelist_widget_common_shadow");
static const IDParam kWidgetCommonShadowBody("filelist_widget_common_shadow_body");
static const IDParam kTemplateCommonCheckBox("filelist_template_common_check_box");
static const IDParam kWidgetCommonCheckBox("filelist_widget_common_check_box");
static const IDParam kWidgetCommonCheckBoxBody("filelist_widget_common_check_box_body");

static const SceInt32 kEventTouchDown = 0x10001;
static const SceInt32 kEventTouchUp = 0x10002;
static const SceInt32 kEventDragStart = 0x2000D;
static const SceInt32 kEventDragEnd = 0x2000F;
static const SceInt32 kEventCheckBoxDecide = 0x1000000B;
static const SceInt32 kSurfaceRetryBusyError = -2135994332;

class CommonShadowLayouter : public ui::Layouter {
public:
	explicit CommonShadowLayouter(ui::Widget *bodyWidget)
		: ui::Layouter(NULL, NULL)
		, m_bodyWidget(bodyWidget)
	{
	}

	virtual ~CommonShadowLayouter()
	{
	}

	virtual int32_t OnUpdate_core()
	{
		if (m_dirty != 0 && m_bodyWidget != NULL && m_widget != NULL) {
			math::v4 size = *m_widget->GetSize(0) + math::v4(32.0f, 32.0f, 0.0f, 0.0f);
			m_bodyWidget->SetSize(size);
			m_dirty = 0;
		}
		return 0;
	}

private:
	ui::Widget *m_bodyWidget;
};

class CommonCheckBoxLayouter : public ui::Layouter {
public:
	CommonCheckBoxLayouter(FileListVisualizer *visualizer, ui::Widget *checkBoxWidget)
		: ui::Layouter(NULL, NULL)
		, m_visualizer(visualizer)
		, m_checkBoxWidget(checkBoxWidget)
	{
	}

	virtual ~CommonCheckBoxLayouter()
	{
	}

	virtual int32_t OnUpdate_core()
	{
		if (m_dirty != 0 && m_visualizer != NULL && m_widget != NULL) {
			m_visualizer->SyncOverlayTransform(m_widget);
			m_dirty = 0;
		}
		return 0;
	}

private:
	FileListVisualizer *m_visualizer;
	ui::Widget *m_checkBoxWidget;
};

static void OnShadowFadeOutEnd(Timer *timer, ui::AnimListener *listener,
	void *shadowPtr, void *unusedA, void *unusedB)
{
	(void)timer;
	(void)listener;
	(void)unusedA;
	(void)unusedB;
	ui::Widget *shadow = (ui::Widget *)shadowPtr;
	if (shadow != NULL)
		shadow->DestroyWidget();
}

FileListVisualizer::FileListVisualizer()
	: m_listItem(NULL)
	, m_plugin(NULL)
	, m_surfacePool(NULL)
{
}

FileListVisualizer::FileListVisualizer(ui::Widget *parent, Plugin *plugin,
	const IDParam &templateId, const IDParam &itemId)
	: m_listItem(NULL)
	, m_plugin(plugin)
	, m_surfacePool((plugin != NULL) ? plugin->m_surface_pool : NULL)
{
	ui::ListItem *item = CreateItemWidget(parent, templateId, itemId);
	AttachEventListeners(item);
}

FileListVisualizer::~FileListVisualizer()
{
	Stop();
}

const char *FileListVisualizer::TypeName(void)
{
	return kBasicVisualizerTypeName;
}

bool FileListVisualizer::IsInherit(const char *typeName) const
{
	if (typeName == kBasicVisualizerTypeName ||
	    (typeName != NULL && sce_paf_strcmp(typeName, kBasicVisualizerTypeName) == 0))
		return true;
	return ui::filelist::Visualizer::IsInherit(typeName);
}

const char *FileListVisualizer::GetTypeName(void) const
{
	return kBasicVisualizerTypeName;
}

ui::ListItem *FileListVisualizer::CreateItemWidget(ui::Widget *parent,
	const IDParam &templateId, const IDParam &itemId)
{
	if (m_plugin == NULL || parent == NULL || templateId.GetIDHash() == 0)
		return NULL;

	Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(parent, templateId, openParam);
	ui::Widget *child = parent->FindChild(itemId, 0);
	if (child == NULL)
		return NULL;

	if (!child->IsInherit(ui::ListItem::TypeName())) {
		child->DestroyWidget();
		return NULL;
	}

	child->SetName("");
	return (ui::ListItem *)child;
}

void FileListVisualizer::AttachEventListeners(ui::ListItem *item)
{
	if (item == NULL)
		return;
	m_listItem = item;
	item->AddEventListener(kEventDragStart,
		new ui::EventCBListener(OnDragStartStatic, this), true);
	item->AddEventListener(kEventDragEnd,
		new ui::EventCBListener(OnDragEndStatic, this), true);
	item->AddEventListener(kEventTouchDown,
		new ui::EventCBListener(OnTouchDownStatic, this), true);
	item->AddEventListener(kEventTouchUp,
		new ui::EventCBListener(OnTouchUpStatic, this), true);
}

ui::ListItem *FileListVisualizer::DetachWidget(void)
{
	ui::ListItem *detached = m_listItem;
	if (detached != NULL) {
		FileListCheckBoxOption opt;
		SetCheckBoxState(-1, opt);
		detached->DeleteEventCallback(kEventDragStart, OnDragStartStatic, this);
		detached->DeleteEventCallback(kEventDragEnd, OnDragEndStatic, this);
		detached->DeleteEventCallback(kEventTouchDown, OnTouchDownStatic, this);
		detached->DeleteEventCallback(kEventTouchUp, OnTouchUpStatic, this);
		m_listItem = NULL;
	}
	return detached;
}

void FileListVisualizer::Stop(void)
{
	m_jobSlots.CancelAll();
	ui::ListItem *detached = DetachWidget();
	if (detached != NULL)
		detached->DestroyWidget();
}

ui::ListItem *FileListVisualizer::GetListItem(void)
{
	return m_listItem;
}

void FileListVisualizer::SetItemText(const IDParam &partId, const wstring &text,
	SceInt32 partIndex)
{
	if (m_listItem == NULL)
		return;
	ui::Widget *child = m_listItem->FindChild(partId, 0);
	if (child != NULL) {
		if (partIndex >= 0)
			child->SetString(text, partIndex);
		else
			child->SetString(text);
	}
}

void FileListVisualizer::SetItemTexture(const IDParam &partId,
	const intrusive_ptr<graph::Surface> &surface, SceInt32 partIndex)
{
	if (m_listItem == NULL)
		return;
	ui::Widget *child = m_listItem->FindChild(partId, 0);
	if (child != NULL) {
		if (partIndex >= 0)
			child->SetTexture(surface, partIndex, 0);
		else
			child->SetTexture(surface);
	}
}

void FileListVisualizer::RequestImage(const IDParam &partId, const string &path,
	SceUInt32 openFlags, graph::SurfacePool *pool,
	const graph::Surface::LoadOption *loadOption, SceInt32 partIndex,
	const intrusive_ptr<graph::Surface> &fallbackSurface,
	void *rawBuf, SceSize rawBufSize)
{
	if (m_listItem == NULL)
		return;
	ui::Widget *child = m_listItem->FindChild(partId, 0);
	if (child == NULL)
		return;

	graph::SurfacePool *usePool = (pool != NULL) ? pool : m_surfacePool;
	common::SharedPtr<job::JobItem> jobItem(
		new BasicImageJob(this, child, path, openFlags, usePool, loadOption,
			partIndex, fallbackSurface, rawBuf, rawBufSize));
	uint32_t slotIndex = m_jobSlots.FreeIndex();
	job::JobQueue *queue = ui::filelist::Manager::GetJobQueue(
		ui::filelist::Manager::QUEUE_TYPE_SLOW);
	m_jobSlots.Enqueue(slotIndex, queue, jobItem);
}

void FileListVisualizer::RequestImageDefault(const IDParam &partId, const string &path,
	graph::SurfacePool *pool, const graph::Surface::LoadOption *loadOption,
	SceInt32 partIndex, const intrusive_ptr<graph::Surface> &fallbackSurface,
	void *rawBuf, SceSize rawBufSize)
{
	RequestImage(partId, path, SCE_O_RDONLY, pool, loadOption, partIndex,
		fallbackSurface, rawBuf, rawBufSize);
}

void FileListVisualizer::SetItemEventCallback(const IDParam &partId, SceInt32 eventType,
	ui::HandlerCB callback, void *userData)
{
	if (m_listItem == NULL)
		return;
	ui::Widget *child = m_listItem->FindChild(partId, 0);
	if (child != NULL) {
		child->AddEventListener(eventType,
			new ui::EventCBListener(callback, userData), true);
	}
}

void FileListVisualizer::SetCommonShadowVisible(bool visible)
{
	if (m_listItem == NULL || m_plugin == NULL)
		return;

	ui::Widget *shadow = m_listItem->FindChild(kWidgetCommonShadow, 2);
	if (visible) {
		if (shadow == NULL) {
			Plugin::TemplateOpenParam openParam;
			m_plugin->TemplateOpen(m_listItem, kTemplateCommonShadow, openParam);
			shadow = m_listItem->FindChild(kWidgetCommonShadow, 2);
			if (shadow == NULL)
				return;
			shadow->SetParent(shadow->m_parent, NULL, 5);
			shadow->SetMetaAlpha(0.0f);
			shadow->SetAdjust(3, 3, 1);
			ui::Widget *body = shadow->FindChild(kWidgetCommonShadowBody, 2);
			if (body != NULL) {
				shadow->SetLayouter(new CommonShadowLayouter(body));
				math::v4 size = *shadow->GetSize(0) + math::v4(32.0f, 32.0f, 0.0f, 0.0f);
				body->SetSize(size);
			}
		}
		shadow->KillAnim(ui::Widget::ANIM_META_ALPHA);
		Timer *timer = new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		shadow->SetMetaAlpha(1.0f, timer);
	} else if (shadow != NULL) {
		shadow->KillAnim(ui::Widget::ANIM_META_ALPHA);
		Timer *timer = new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		shadow->SetMetaAlpha(0.0f, timer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
			OnShadowFadeOutEnd, shadow);
	}
}

void FileListVisualizer::SetCheckBoxState(SceInt32 state,
	const FileListCheckBoxOption &option)
{
	if (m_listItem == NULL || m_plugin == NULL)
		return;

	ui::Widget *box = m_listItem->FindChild(kWidgetCommonCheckBox, 0);
	if (state == -1) {
		if (box != NULL)
			box->DestroyWidget();
		return;
	}

	if (box == NULL) {
		ui::Widget *parent = (option.parent != NULL) ? option.parent : (ui::Widget *)m_listItem;
		const IDParam &useTemplate =
			(option.templateId.GetIDHash() != 0) ? option.templateId : kTemplateCommonCheckBox;
		Plugin::TemplateOpenParam openParam;
		m_plugin->TemplateOpen(parent, useTemplate, openParam);
		box = m_listItem->FindChild(kWidgetCommonCheckBox, 0);
		if (box == NULL)
			return;
		box->SetAdjust(3, 3, 0);

		ui::Widget *checkBox = box->FindChild(kWidgetCommonCheckBoxBody, 2);
		if (checkBox != NULL && !checkBox->IsInherit(ui::CheckBox::TypeName()))
			checkBox = NULL;
		if (checkBox != NULL) {
			checkBox->AddEventListener(kEventCheckBoxDecide,
				new ui::EventCBListener(OnCheckBoxDecideStatic, this), true);
		}
		box->SetLayouter(new CommonCheckBoxLayouter(this, checkBox));
		OnCheckBoxCreated(checkBox);
	}

	ui::Widget *body = box->FindChild(kWidgetCommonCheckBoxBody, 2);
	if (body != NULL && body->IsInherit(ui::CheckBox::TypeName())) {
		ui::CheckBox *cb = (ui::CheckBox *)body;
		cb->SetCheck(state == 1, 0.0f, option.animate);
	}
}

void FileListVisualizer::SyncOverlayTransform(ui::Widget *overlay)
{
	if (overlay == NULL || m_listItem == NULL)
		return;
	ui::Widget *parent = overlay->m_parent;
	if (parent != NULL && parent->m_parent == m_listItem)
		return;

	overlay->SetAdjust(0, 0, 0);
	math::v4 size = *m_listItem->GetSize(0);
	overlay->SetSize(size);
	math::v4 worldPos(m_listItem->GetWorldMatrix().getImpl().getCol3());
	overlay->SetPos(worldPos);
}

void FileListVisualizer::OnCheckBoxCreated(ui::Widget *checkBox)
{
	(void)checkBox;
}

void FileListVisualizer::OnImageLoaded(ui::Widget *targetWidget,
	const intrusive_ptr<graph::Surface> &surface, SceInt32 partIndex)
{
	if (targetWidget == NULL)
		return;
	if (partIndex >= 0)
		targetWidget->SetTexture(surface, partIndex, 0);
	else
		targetWidget->SetTexture(surface);
}

void FileListVisualizer::OnDragStartEvent(SceInt32 type, ui::Handler *handler,
	ui::Event *ev)
{
	(void)type;
	(void)handler;
	(void)ev;
	SetCommonShadowVisible(true);
}

void FileListVisualizer::OnDragEndEvent(SceInt32 type, ui::Handler *handler,
	ui::Event *ev)
{
	(void)type;
	(void)handler;
	(void)ev;
	SetCommonShadowVisible(false);
}

void FileListVisualizer::OnTouchDownEvent(SceInt32 type, ui::Handler *handler,
	ui::Event *ev)
{
	(void)type;
	(void)handler;
	if (ev == NULL || m_listItem == NULL)
		return;
	if ((ev->m_type & ui::Event::ROUTE_TERM) != 0) {
		ui::Widget::FocusSearchInfo searchInfo(255);
		ui::Widget *target = m_listItem->SetFocusOption(&searchInfo, 1);
		if (target != NULL && m_listItem->m_env != NULL) {
			ui::Event forwarded(*ev);
			forwarded.m_type = (forwarded.m_type & 0xFF00FFFFu) |
				ui::Event::MODE_DISPATCH | ui::Event::ROUTE_TERM;
			forwarded.m_target = target;
			m_listItem->m_env->m_ev_queue.PushFront(forwarded);
			ev->Consume();
		}
	}
}

void FileListVisualizer::OnTouchUpEvent(SceInt32 type, ui::Handler *handler,
	ui::Event *ev)
{
	(void)type;
	(void)handler;
	if (ev == NULL || m_listItem == NULL)
		return;
	if ((ev->m_type & ui::Event::ROUTE_TERM) != 0) {
		ui::Widget::FocusSearchInfo searchInfo(255);
		ui::Widget *target = m_listItem->SetFocusOption(&searchInfo, 1);
		if (target != NULL && m_listItem->m_env != NULL) {
			ui::Event forwarded(*ev);
			forwarded.m_type = (forwarded.m_type & 0xFF00FFFFu) |
				ui::Event::MODE_DISPATCH | ui::Event::ROUTE_TERM;
			forwarded.m_target = target;
			m_listItem->m_env->m_ev_queue.PushFront(forwarded);
			ev->Consume();
		}
	}
}

void FileListVisualizer::OnDragStartStatic(SceInt32 type, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	FileListVisualizer *self = (FileListVisualizer *)userData;
	if (self != NULL)
		self->OnDragStartEvent(type, handler, ev);
}

void FileListVisualizer::OnDragEndStatic(SceInt32 type, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	FileListVisualizer *self = (FileListVisualizer *)userData;
	if (self != NULL)
		self->OnDragEndEvent(type, handler, ev);
}

void FileListVisualizer::OnTouchDownStatic(SceInt32 type, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	FileListVisualizer *self = (FileListVisualizer *)userData;
	if (self != NULL)
		self->OnTouchDownEvent(type, handler, ev);
}

void FileListVisualizer::OnTouchUpStatic(SceInt32 type, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	FileListVisualizer *self = (FileListVisualizer *)userData;
	if (self != NULL)
		self->OnTouchUpEvent(type, handler, ev);
}

void FileListVisualizer::OnCheckBoxDecideStatic(SceInt32 type, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)type;
	(void)handler;
	(void)ev;
	(void)userData;
}

BasicCellSource::BasicCellSource()
	: m_cellCount(0)
	, m_displayMode(0)
	, m_dirty(false)
{
}

BasicCellSource::~BasicCellSource()
{
}

const char *BasicCellSource::TypeName(void)
{
	return kNullCellSourceTypeName;
}

bool BasicCellSource::IsInherit(const char *typeName) const
{
	if (typeName == kNullCellSourceTypeName ||
	    (typeName != NULL && sce_paf_strcmp(typeName, kNullCellSourceTypeName) == 0))
		return true;
	return ui::filelist::CellSource::IsInherit(typeName);
}

const char *BasicCellSource::GetTypeName(void) const
{
	return kNullCellSourceTypeName;
}

bool BasicCellSource::IsDirty(void)
{
	return m_dirty;
}

void BasicCellSource::Update(ui::filelist::CellListAccessor &accessor)
{
	uint32_t current = accessor.GetNum();
	if (current > 0)
		accessor.Delete(0, current);
	if (m_cellCount > 0)
		accessor.Insert(0, m_cellCount);
}

int64_t BasicCellSource::GetID(int32_t index)
{
	return (int64_t)index;
}

void BasicCellSource::OnUpdated(void)
{
	m_dirty = false;
}

void BasicCellSource::SetCellCount(SceUInt32 count, SceInt32 mode)
{
	m_cellCount = count;
	m_displayMode = mode;
	m_dirty = true;
}

BasicSegmentSource::BasicSegmentSource()
	: m_dirty(false)
{
}

BasicSegmentSource::~BasicSegmentSource()
{
	m_segments.clear();
}

const char *BasicSegmentSource::TypeName(void)
{
	return kBasicSegmentSourceTypeName;
}

bool BasicSegmentSource::IsInherit(const char *typeName) const
{
	if (typeName == kBasicSegmentSourceTypeName ||
	    (typeName != NULL && sce_paf_strcmp(typeName, kBasicSegmentSourceTypeName) == 0))
		return true;
	return ui::filelist::SegmentSource::IsInherit(typeName);
}

const char *BasicSegmentSource::GetTypeName(void) const
{
	return kBasicSegmentSourceTypeName;
}

bool BasicSegmentSource::IsDirty(void)
{
	return m_dirty;
}

void BasicSegmentSource::Update(ui::filelist::SegmentListAccessor &accessor)
{
	uint32_t current = accessor.GetNum();
	if (current > 0)
		accessor.Delete(0, current);
	if (!m_segments.empty())
		accessor.Insert(0, (uint32_t)m_segments.size());
}

int64_t BasicSegmentSource::GetID(int32_t index)
{
	return (int64_t)index;
}

intrusive_ptr<ui::filelist::CellSource> BasicSegmentSource::GetCellSource(
	int32_t index, int64_t id)
{
	(void)id;
	if (index < 0 || (SceSize)index >= m_segments.size())
		return intrusive_ptr<ui::filelist::CellSource>();
	return m_segments[(SceSize)index];
}

void BasicSegmentSource::OnUpdated(void)
{
	m_dirty = false;
}

void BasicSegmentSource::SetSegment(SceInt32 segmentIndex,
	const intrusive_ptr<ui::filelist::CellSource> &source)
{
	if (segmentIndex < 0)
		return;
	SceSize needed = (SceSize)segmentIndex + 1;
	while (m_segments.size() < needed)
		m_segments.push_back(intrusive_ptr<ui::filelist::CellSource>());
	m_segments[(SceSize)segmentIndex] = source;
	m_dirty = true;
}

SceUInt32 BasicSegmentSource::GetSegmentCount(void) const
{
	return (SceUInt32)m_segments.size();
}

BasicImageJob::BasicImageJob(FileListVisualizer *visualizer, ui::Widget *targetWidget,
	const string &path, SceUInt32 openFlags, graph::SurfacePool *pool,
	const graph::Surface::LoadOption *loadOption, SceInt32 partIndex,
	const intrusive_ptr<graph::Surface> &fallbackSurface,
	void *rawBuf, SceSize rawBufSize)
	: common::SlotJobItem("BasicImageJob", NULL)
	, m_visualizer(visualizer)
	, m_targetWidget(targetWidget)
	, m_openArg(NULL)
	, m_openUrl(NULL)
	, m_path(path)
	, m_openFlags(openFlags)
	, m_surfacePool(pool)
	, m_partIndex(partIndex)
	, m_fallbackSurface(fallbackSurface)
	, m_rawBuf(rawBuf)
	, m_rawBufSize(rawBufSize)
{
	if (loadOption != NULL)
		m_loadOption = *loadOption;
	m_loadOption.cancel = IsJobCanceled;
	m_loadOption.cancel_userdata = this;
}

BasicImageJob::~BasicImageJob()
{
}

bool BasicImageJob::IsJobCanceled(void *userData)
{
	BasicImageJob *self = (BasicImageJob *)userData;
	return (self != NULL && self->IsCanceled());
}

int BasicImageJob::Run(void)
{
	SceInt32 retries = 30;
	for (;;) {
		common::SharedPtr<File> file;
		int32_t openErr = SCE_OK;

		if (m_openArg != NULL) {
			if (m_openArg->file_type == File::Type_Local)
				file = common::SharedPtr<File>(new LocalFile());
			else if (m_openArg->file_type == File::Type_Mem)
				file = common::SharedPtr<File>(new MemFile());
			else if (m_openArg->file_type == File::Type_Http)
				file = common::SharedPtr<File>(new HttpFile());

			if (file.get() != NULL) {
				openErr = file->Open(m_openArg);
				if (openErr < 0)
					file = common::SharedPtr<File>();
			}
		} else if (m_openUrl != NULL) {
			file = m_openUrl->Open(m_path.c_str(), m_openFlags, 0, &openErr);
		} else if ((m_rawBuf == NULL || m_rawBufSize == 0) && !m_path.empty()) {
			file = LocalFile::Open(m_path.c_str(), m_openFlags, 0, &openErr);
		}

		if (m_rawBuf != NULL && m_rawBufSize != 0) {
			m_surface = graph::Surface::Load(m_surfacePool, m_rawBuf,
				(int64_t)m_rawBufSize, &m_loadOption);
			if (m_loadOption.error != kSurfaceRetryBusyError)
				break;
		} else {
			if (file.get() == NULL)
				break;
			m_surface = graph::Surface::Load(m_surfacePool, file, &m_loadOption);
			file->Close();
			if (m_loadOption.error != kSurfaceRetryBusyError)
				break;
		}

		--retries;
		if (retries < 0)
			break;
	}

	if (m_surface.get() == NULL || m_surface->GetMemory() == NULL)
		m_surface = m_fallbackSurface;
	return SCE_OK;
}

void BasicImageJob::Finish(int result)
{
	common::SlotJobItem::Finish(result);
	if (!IsCanceled() && m_surface.get() != NULL && m_surface->GetMemory() != NULL &&
	    m_visualizer != NULL) {
		m_visualizer->OnImageLoaded(m_targetWidget, m_surface, m_partIndex);
	}
}
